// Native code's regions (M9.5, plans/native-plan.html, steps 3 and 4): the loops of a function's
// run code made into machine code as the run code is finished. The VM goes into one at an
// instruction whose address in the code is VM::nativeEnter's, and the region gives back where
// the VM goes on.
//
// What a region does, it does as the VM would: the values it keeps in registers are written back
// to their slots at every way out, and anything the stencils do not do leaves for the VM at the
// instruction that needs it, which then does it as it always does, error and message alike.
// That is so of the instructions the stencils have no form for at all (a call, a field): such an
// instruction is an island in the region, which the VM runs, coming back in at the instruction
// after it, where the region knows only what memory holds (each way there within the region
// writes back and loads afresh, as leaving and coming back would). And of those whose stencils
// do only what the VM does at once (a list's item, a division), which leave where that is not so
// (an item out of range): the VM finishes the time round, and comes back in at the loop's start.
//
// Made in three passes. The analysis follows each slot's kind through the loop, from where the
// region is entered: an int, a float, a byte, a whole number read from a list (an int or a byte,
// as the list is), the comparison in the flag register, or a copy of another slot (an object
// pushed, which the region reads where it is). The lowering turns each instruction into steps,
// stencils with the registers they read and write. Then which registers are read before they are
// written, from each way in, says what that way in loads.

#include <algorithm>
#include <bit>
#include <chrono>
#include <source_location>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "../bytecode.h"
#include "../value.h"
#include "layout.h"
#include "native.h"
#include "ssa.h"

namespace ww::native {

namespace {

// ---- Reading the run code ----

struct Ins {
    uint32_t at;        // where it starts in `run`: its address in the code first (kThreaded bytes)
    Op op;
    const uint8_t* o;   // its operands
    uint32_t next;      // where the instruction after it starts
};

uint8_t u8(const Ins& i, int k) { return i.o[k]; }
// The three that keep a number within bounds, which a region works out itself (Region::coerced, 0.9.50381).
bool coerceVm() {
    static const bool vm = std::getenv("WW_COERCE_VM") != nullptr;
    return vm;
}
bool coerceName(const Value& name, int argc) {
    if (!name.isObjType(ObjType::String)) return false;
    const std::string& word = asString(name)->utf8();
    return (argc == 2 && word == "coerceIn") || (argc == 1 && (word == "coerceAtLeast" || word == "coerceAtMost"));
}
// The ObjType a parameter's declared type (CHECK_LOCAL's, its nullable bit with it) is the one value of, for a
// built-in type kept in an object whose check is that alone (a String, List, Map, Range or Bytes); -1 for any other
// (a frozen list, a set, a function: more than its ObjType to check).
int objTypeOfParam(uint8_t type) {
    switch (type & kTypeMask) {
        case kTypeString: return static_cast<int>(ObjType::String);
        case kTypeList: return static_cast<int>(ObjType::List);
        case kTypeMap: return static_cast<int>(ObjType::Map);
        case kTypeRange: return static_cast<int>(ObjType::Range);
        case kTypeBytes: return static_cast<int>(ObjType::Bytes);
        default: return -1;
    }
}
uint16_t u16(const Ins& i, int k) { return static_cast<uint16_t>(i.o[k] | (i.o[k + 1] << 8)); }
int32_t i32(const Ins& i, int k) {
    int32_t v;
    std::memcpy(&v, i.o + k, 4);
    return v;
}

[[noreturn]] void refuse(const std::string& why) { throw std::runtime_error(why); }
// An instruction the region leaves to the VM.
struct Island {};
// (The line of this file that made it, for WW_TRACE_ISLANDS, 0.9.50277.)
thread_local uint32_t islandLine = 0;
[[noreturn]] void island(std::source_location from = std::source_location::current()) {
    islandLine = from.line();
    throw Island{};
}
// WITH_FRAME_DESTINATION the VM's, as before 0.9.5234 (WW_FRAME_DESTINATION_VM=1), not left out.
bool frameDestinationVm() {
    static const bool vm = std::getenv("WW_FRAME_DESTINATION_VM") != nullptr;
    return vm;
}
// A value in a box made after WITH_FRAME_DESTINATION in native code all the same (WW_BOXED_TO_PLACE_NATIVE=1, a trial).
// The WITH_FRAME_DESTINATION before a value made in a box the VM's, which makes it in the function's place, not made there
// by native code (mkdest): WW_DEST_VALUES_VM=1, the trial before mkdest.
bool destValuesVm() {
    static const bool vm = std::getenv("WW_DEST_VALUES_VM") != nullptr;
    return vm;
}
// A native call right after a WITH_FRAME_DESTINATION left out, given the frame's place (CallInfo::passesDest, 0.9.5235:
// bench/bounce_moved.ww's replaceAll lambda calling Ball.moved, the call the VM's before). WW_PASS_DEST=0: the VM's.
bool passDestOn() {
    static const bool on = native::onUnlessZero("WW_PASS_DEST");
    return on;
}
// WITH_REF_RESULT left out of native code, the call after it a native call given an undefined dest (CallInfo::keptDest,
// 0.9.50277: a parallel map's `{ it.moved(780.0, 560.0).x }`, jade_layout's `sizes().pref`, whose regions ended there).
// WW_REF_RESULT_VM=1: the VM's, as before.
bool refResultVm() {
    static const bool vm = std::getenv("WW_REF_RESULT_VM") != nullptr;
    return vm;
}
// The undefined Value a call after a WITH_REF_RESULT gives its callee as its dest (CallInfo::keptDest).
const Value keptAsItIs = Value::undefined();
// GET_OWN_REF's and GET_PROP_REF's getpv leaving where the field holds a Ref (a value kept inside the object), as before
// 0.9.50277 (WW_GETPV_REF_VM=1); else it copies the Ref, as the VM does (getpv's kf 1).
bool getpvRefVm() {
    static const bool vm = std::getenv("WW_GETPV_REF_VM") != nullptr;
    return vm;
}
// A call right after a WITH_PLACE the VM's, as before 0.9.50277 (WW_PLACE_CALLS_VM=1); else planned as one after a WITH_REF_RESULT,
// given no place (CallInfo::keptDest), and the SET_PLACE after it copying what it gave into the place (setplacev).
bool placeCallsVm() {
    static const bool vm = std::getenv("WW_PLACE_CALLS_VM") != nullptr;
    return vm;
}
// GET_PROP_REF and GET_OWN_REF of a field that is a value, of a value of a class the region knows, the VM's, as before 0.9.50277
// (WW_REF_SUB_VM=1); else refsub.
bool refSubVm() {
    static const bool vm = std::getenv("WW_REF_SUB_VM") != nullptr;
    return vm;
}
// A value type with a field of another value type (Nested) made by the VM, as before 0.9.50277 (WW_NESTED_VALUES_VM=1).
bool nestedValuesVm() {
    static const bool vm = std::getenv("WW_NESTED_VALUES_VM") != nullptr;
    return vm;
}
// A class's static that is C++ (an ObjNative marked leaf) called by the VM, as before 0.9.50277 (WW_NATIVE_STATICS_VM=1).
bool nativeStaticsVm() {
    static const bool vm = std::getenv("WW_NATIVE_STATICS_VM") != nullptr;
    return vm;
}
// A function with a parameter of type Number not callable from native code, as before 0.9.50277 (WW_NUMBER_PARAMS_VM=1).
bool numberParamsVm() {
    static const bool vm = std::getenv("WW_NUMBER_PARAMS_VM") != nullptr;
    return vm;
}
// R_GET_PATH the VM's, as before 0.9.50277 (WW_GET_PATH_VM=1).
bool getPathVm() {
    static const bool vm = std::getenv("WW_GET_PATH_VM") != nullptr;
    return vm;
}
// ITER_INIT the VM's, as before (0.9.50277: native code makes a list's, a string's or bytes' iterator, iterinit).
bool iterInitVm() {
    static const bool vm = std::getenv("WW_ITER_INIT_VM") != nullptr;
    return vm;
}
// BUILD_LIST 0 with a TAG_COLLECTION the VM's, as before (0.9.50277: native code makes an empty list of a type, mklistt).
bool typedListsVm() {
    static const bool vm = std::getenv("WW_TYPED_LISTS_VM") != nullptr;
    return vm;
}
// `list.toList()` the VM's, as before (0.9.50277: native code copies it, copylist).
bool smallCallsVm() {
    static const bool vm = std::getenv("WW_SMALL_CALLS_VM") != nullptr;
    return vm;
}
bool toListVm() {
    static const bool vm = std::getenv("WW_TO_LIST_VM") != nullptr;
    return vm;
}
// A string's built-in methods the VM's calls, as before (0.9.50297: native code calls them, callnat's built-in form).
bool stringMethodsVm() {
    static const bool vm = std::getenv("WW_STRING_METHODS_VM") != nullptr;
    return vm;
}
// Text the VM's to make, as before (0.9.50297: native code makes a string constant's slot, `a + b` of text, BUILD_STRING and a slice of
// a string, callnat's text forms).
bool textOpsVm() {
    static const bool vm = std::getenv("WW_TEXT_OPS_VM") != nullptr;
    return vm;
}
// A loop's region worked out at once with its strings' and chars' constants native code's, with no first look as the VM's (WW_CONSTANTS_FIRST_VM=1).
bool constantsFirstVm() {
    static const bool vm = std::getenv("WW_CONSTANTS_FIRST_VM") != nullptr;
    return vm;
}
// A function with places (ENTER_PLACES of some) not callable from native code, as before 0.9.50277 (WW_CALLEE_PLACES_VM=1).
bool calleePlacesVm() {
    static const bool vm = std::getenv("WW_CALLEE_PLACES_VM") != nullptr;
    return vm;
}
// FIELD_DESTINATION, and a WITH_DESTINATION_AT before a method call that takes its place, the VM's, as before 0.9.50277 (WW_FIELD_DEST_VM=1).
bool fieldDestVm() {
    static const bool vm = std::getenv("WW_FIELD_DEST_VM") != nullptr;
    return vm;
}
// A method call on a value of a value type where it is kept the VM's, as before 2026-12-07 (WW_VALUE_CALLS_VM=1).
bool valueCallsVm() {
    static const bool vm = std::getenv("WW_VALUE_CALLS_VM") != nullptr;
    return vm;
}
bool nativeCallsOn();  // (below: whether the SSA tier makes calls itself, part 6)
bool bodiesOn();  // (below: whether it puts callees' bodies in place, part 7)
// FunctionProto::nativeBody's lock: set as a function's whole region is made, read as its callers' are.
std::mutex bodyLock;

// An instruction that ends the function (a return, or a throw), where a region leaves for the VM
// for good: what is left of the function is the VM's.
// (Not CHECK_RETURN, 2026-12-03: it goes on to the RETURN, or to the finally blocks before it, and a region may
// check a result itself.)
bool endsFunction(Op op) { return op == Op::Return || op == Op::ReturnInit || op == Op::Throw; }
// Whether an instruction may go anywhere but on to the next.
bool mayJump(Op op) {
    if (targetOperand(op) > 0 || op == Op::Loop) return true;
    const std::string_view name = opName(op);
    return name.find("JUMP") != std::string_view::npos;
}
// For each of `count` instructions (their ops by `opAt(i)`), whether it goes straight on, with no
// jump, to one that ends the function: a loop's way out by `return` or `throw`, its work (the
// message made, the exception) done once, not each time round.
template <typename OpAt>
std::vector<bool> endingRuns(int count, OpAt opAt) {
    std::vector<bool> ending(static_cast<size_t>(count), false);
    for (int i = count - 1; i >= 0; i--) {
        const Op op = opAt(i);
        ending[static_cast<size_t>(i)] = endsFunction(op) || (!mayJump(op) && i + 1 < count && ending[static_cast<size_t>(i) + 1]);
    }
    return ending;
}

// ---- Kinds ----

// What a slot may hold where the region is: bits. Entry: what it held as the region was entered
// (untouched on some way here), in memory, and in its register where the region reads it.
constexpr uint16_t kEntry = 1, kInt = 2, kFloat = 4, kBool = 8, kByte = 16;
constexpr uint16_t kWhole = 32;   // an int or a byte read from the list or bytes in slot `src`
constexpr uint16_t kCopy = 64;    // a copy of slot `src` as it was entered, read there
constexpr uint16_t kCopyI = 128;  // the same, its payload in an int register as well (a whole number)
constexpr uint16_t kCopyF = 256;  // the same, in a float register
constexpr uint16_t kMem = 512;    // in its slot, which the region wrote (an item, a field): read there
constexpr uint16_t kWholes = kInt | kByte | kWhole | kCopyI;
constexpr uint16_t kCopies = kCopy | kCopyI | kCopyF;

struct K {
    uint16_t bits = kEntry;
    int16_t src = -1;      // for kWhole and the copies; -2 where two meet
    bool known = false;    // an int whose value is known on every way here: `value`
    int64_t value = 0;
    int16_t fact = -1;     // what the region knows the slot holds on every way here (Region::facts)
    bool operator==(const K& o) const {
        return bits == o.bits && src == o.src && known == o.known && (!known || value == o.value) && fact == o.fact;
    }
};
K constantInt(int64_t v) {
    K k{kInt};
    k.known = true;
    k.value = v;
    return k;
}

// Slots and their kinds, in slot order: a sorted array, which a state is copied as often as the
// analysis goes on (a tree's nodes each made anew were most of its time).
class Kinds {
public:
    using Item = std::pair<int, K>;
    using iterator = std::vector<Item>::iterator;
    using const_iterator = std::vector<Item>::const_iterator;
    iterator begin() { return items_.begin(); }
    iterator end() { return items_.end(); }
    const_iterator begin() const { return items_.begin(); }
    const_iterator end() const { return items_.end(); }
    size_t size() const { return items_.size(); }
    const_iterator find(int slot) const {
        auto at = std::lower_bound(items_.begin(), items_.end(), slot, [](const Item& i, int s) { return i.first < s; });
        return at != items_.end() && at->first == slot ? at : items_.end();
    }
    K& operator[](int slot) {
        auto at = std::lower_bound(items_.begin(), items_.end(), slot, [](const Item& i, int s) { return i.first < s; });
        if (at == items_.end() || at->first != slot) at = items_.insert(at, Item{slot, K{}});
        return at->second;
    }
    iterator erase(iterator at) { return items_.erase(at); }
    void erase(int slot) {
        auto at = std::lower_bound(items_.begin(), items_.end(), slot, [](const Item& i, int s) { return i.first < s; });
        if (at != items_.end() && at->first == slot) items_.erase(at);
    }
    std::vector<Item>& items() { return items_; }
    const std::vector<Item>& items() const { return items_; }

private:
    std::vector<Item> items_;
};

struct State {
    bool known = false;
    int top = -1;
    Kinds kinds;  // slots the region has written on some way here; the rest kEntry
    int flag = -1;           // the slot whose bool the flag register holds, or -1
    K kind(int slot) const {
        auto f = kinds.find(slot);
        return f == kinds.end() ? K{} : f->second;
    }
};

State fresh(int top) {
    State s;
    s.known = true;
    s.top = top;
    return s;
}

// What the region analysed now knows of a value that may also be null (Region::facts): for
// each fact, the one that says the same of a value that may be null (what it holds a guess the
// steps check, null among what they leave to the VM); fact 0 is null itself.
thread_local const std::vector<int16_t>* maybeNullFacts = nullptr;
int16_t joinFacts(int16_t a, int16_t b) {
    if (a == b) return a;
    if (a < 0 || b < 0 || maybeNullFacts == nullptr) return -1;
    const auto& n = *maybeNullFacts;
    if (static_cast<size_t>(a) >= n.size() || static_cast<size_t>(b) >= n.size()) return -1;
    // Null on one way, something known on the other (`x < 0 ? null : cells[i]`): that, or null.
    if (a == 0) return n[static_cast<size_t>(b)];
    if (b == 0) return n[static_cast<size_t>(a)];
    return n[static_cast<size_t>(a)] == n[static_cast<size_t>(b)] ? n[static_cast<size_t>(a)] : static_cast<int16_t>(-1);
}

// Joining two ways into one place: the same top, every slot's kinds together.
bool join(State& into, const State& from) {
    if (!into.known) {
        into = from;
        into.known = true;
        return true;
    }
    if (into.top != from.top) refuse("two depths of the stack meet: " + std::to_string(into.top) + " and " + std::to_string(from.top));
    bool changed = false;
    // The two in slot order, merged.
    const auto& as = into.kinds.items();
    const auto& bs = from.kinds.items();
    std::vector<Kinds::Item> merged;
    merged.reserve(as.size() + bs.size());
    size_t i = 0, k = 0;
    while (i < as.size() || k < bs.size()) {
        int s;
        K a, b;
        if (k == bs.size() || (i < as.size() && as[i].first < bs[k].first)) {
            s = as[i].first, a = as[i++].second;
        } else if (i == as.size() || bs[k].first < as[i].first) {
            s = bs[k].first, b = bs[k++].second;
        } else {
            s = as[i].first, a = as[i++].second, b = bs[k++].second;
        }
        K j{static_cast<uint16_t>(a.bits | b.bits), a.src};
        const bool aSrc = (a.bits & (kWhole | kCopies | kMem)) != 0, bSrc = (b.bits & (kWhole | kCopies | kMem)) != 0;
        if (!aSrc) j.src = b.src;
        else if (bSrc && a.src != b.src) j.src = -2;
        j.known = a.known && b.known && a.value == b.value;
        j.value = j.known ? a.value : 0;
        j.fact = joinFacts(a.fact, b.fact);
        // A bool the flag register holds on both ways, whatever its slot holds on each (0.9.50381: `k < n and ok`, a compare's answer
        // one way and a copy of `ok` the other): the flag register's. (WW_FLAGS_MEET_VM=1: of two kinds, the VM's, as before.)
        static const bool flagsMeetVm = std::getenv("WW_FLAGS_MEET_VM") != nullptr;
        if (!flagsMeetVm && into.flag == s && from.flag == s && (j.bits & kBool) != 0) j = K{kBool};
        if (!(j == a)) changed = true;
        merged.push_back(Kinds::Item{s, j});
    }
    if (changed) into.kinds.items() = std::move(merged);
    const int flag = into.flag == from.flag ? into.flag : -1;
    if (flag != into.flag) {
        into.flag = flag;
        changed = true;
    }
    return changed;
}

bool sameState(const State& a, const State& b) {
    if (a.known != b.known || a.top != b.top || a.flag != b.flag) return false;
    const auto& as = a.kinds.items();
    const auto& bs = b.kinds.items();
    size_t i = 0, k = 0;
    const K none{};
    while (i < as.size() || k < bs.size()) {
        if (k == bs.size() || (i < as.size() && as[i].first < bs[k].first)) {
            if (!(as[i++].second == none)) return false;
        } else if (i == as.size() || bs[k].first < as[i].first) {
            if (!(bs[k++].second == none)) return false;
        } else if (!(as[i++].second == bs[k++].second)) {
            return false;
        }
    }
    return true;
}

// A state as memory holds it, once everything the region wrote is written back: ints, floats
// and bytes as they were (their registers loaded afresh where they are read); a copy, a whole
// number of a list and a bool known only as memory holds them.
State asInMemory(const State& st) {
    State m = st;
    m.flag = -1;
    for (auto& [slot, k] : m.kinds) {
        const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
        if (w == kInt || w == kFloat || w == kByte) continue;
        k = K{};
    }
    return m;
}

// Held in memory, as entered or as the region wrote it there: read from the slot.
bool inMemory(const K& k) { return (k.bits & kMem) != 0 && (k.bits & ~(kEntry | kMem)) == 0; }
// A number (or a bool) the region holds in a register on every way here, so never null
// (2026-11-16: an item read as an int from a list that held no null, tested `!= null`).
bool heldNumber(const K& k) {
    const uint16_t w = static_cast<uint16_t>(k.bits);
    return w != 0 && (w & ~(kInt | kFloat | kByte | kBool | kWhole | kCopyI | kCopyF)) == 0;
}

// The class a slot is read as where the region knows what it holds: an int (or a byte) or a
// float; -1 where it does not (as entered); -2 where two kinds meet.
int classOf(const K& k) {
    const uint16_t b = static_cast<uint16_t>(k.bits & ~kEntry);
    if (b == 0) return -1;
    if ((b & ~kWholes) == 0) return 0;
    if ((b & ~(kFloat | kCopyF)) == 0) return 1;
    return -2;
}

// The typed instructions, by what they are.
struct Typed {
    enum Kind { None, Arith, Compare, Jump } kind = None;
    bool isFloat = false;
    char op = 0;     // + - * / % for Arith; l (<) e (<=) g (>) G (>=) = (==) for the others
    int form = 0;    // 0: both slots, 1: B slot and C a constant, 2: B a constant and C a slot
};
Typed typed(Op op) {
    Typed t;
    const int o = static_cast<int>(op);
    auto in = [&](Op first, int count) { return o >= static_cast<int>(first) && o < static_cast<int>(first) + count; };
    if (in(Op::RAddISS, 9)) {
        t.kind = Typed::Arith;
        const int k = o - static_cast<int>(Op::RAddISS);
        t.op = "+-*"[k / 3], t.form = k % 3;
    } else if (in(Op::RAddFSS, 12)) {
        t.kind = Typed::Arith, t.isFloat = true;
        const int k = o - static_cast<int>(Op::RAddFSS);
        t.op = "+-*/"[k / 3], t.form = k % 3;
    } else if (in(Op::RLtISS, 10) || in(Op::RLtFSS, 10)) {
        t.kind = Typed::Compare;
        t.isFloat = in(Op::RLtFSS, 10);
        const int k = o - static_cast<int>(t.isFloat ? Op::RLtFSS : Op::RLtISS);
        t.op = "legG="[k / 2], t.form = k % 2;
    } else if (in(Op::RJumpLtISS, 10) || in(Op::RJumpLtFSS, 10)) {
        t.kind = Typed::Jump;
        t.isFloat = in(Op::RJumpLtFSS, 10);
        const int k = o - static_cast<int>(t.isFloat ? Op::RJumpLtFSS : Op::RJumpLtISS);
        t.op = "legG="[k / 2], t.form = k % 2;
    }
    return t;
}

// The untyped arithmetic, comparisons and jumps on slots, which the region does where it knows
// (or guesses, and checks) what the operands are: as Typed.
Typed untyped(Op op) {
    Typed t;
    auto set = [&](Typed::Kind k, char c, int form) { t.kind = k, t.op = c, t.form = form; };
    switch (op) {
        case Op::RAddSS: set(Typed::Arith, '+', 0); break;
        case Op::RAddSK: set(Typed::Arith, '+', 1); break;
        case Op::RAddKS: set(Typed::Arith, '+', 2); break;
        case Op::RSubSS: set(Typed::Arith, '-', 0); break;
        case Op::RSubSK: set(Typed::Arith, '-', 1); break;
        case Op::RSubKS: set(Typed::Arith, '-', 2); break;
        case Op::RMulSS: set(Typed::Arith, '*', 0); break;
        case Op::RMulSK: set(Typed::Arith, '*', 1); break;
        case Op::RMulKS: set(Typed::Arith, '*', 2); break;
        case Op::RDivSS: set(Typed::Arith, '/', 0); break;
        case Op::RDivSK: set(Typed::Arith, '/', 1); break;
        case Op::RDivKS: set(Typed::Arith, '/', 2); break;
        case Op::RModSS: set(Typed::Arith, '%', 0); break;
        case Op::RModSK: set(Typed::Arith, '%', 1); break;
        case Op::RLtSS: set(Typed::Compare, 'l', 0); break;
        case Op::RLtSK: set(Typed::Compare, 'l', 1); break;
        case Op::RLeSS: set(Typed::Compare, 'e', 0); break;
        case Op::RLeSK: set(Typed::Compare, 'e', 1); break;
        case Op::RGtSS: set(Typed::Compare, 'g', 0); break;
        case Op::RGtSK: set(Typed::Compare, 'g', 1); break;
        case Op::RGeSS: set(Typed::Compare, 'G', 0); break;
        case Op::RGeSK: set(Typed::Compare, 'G', 1); break;
        case Op::REqSS: set(Typed::Compare, '=', 0); break;
        case Op::REqSK: set(Typed::Compare, '=', 1); break;
        case Op::RJumpLtSS: set(Typed::Jump, 'l', 0); break;
        case Op::RJumpLtSK: set(Typed::Jump, 'l', 1); break;
        case Op::RJumpLeSS: set(Typed::Jump, 'e', 0); break;
        case Op::RJumpLeSK: set(Typed::Jump, 'e', 1); break;
        case Op::RJumpGtSS: set(Typed::Jump, 'g', 0); break;
        case Op::RJumpGtSK: set(Typed::Jump, 'g', 1); break;
        case Op::RJumpGeSS: set(Typed::Jump, 'G', 0); break;
        case Op::RJumpGeSK: set(Typed::Jump, 'G', 1); break;
        case Op::RJumpEqSS: set(Typed::Jump, '=', 0); break;
        case Op::RJumpEqSK: set(Typed::Jump, '=', 1); break;
        default: break;
    }
    return t;
}

const char* compareName(char op) {
    switch (op) {
        case 'l': return "lt";
        case 'e': return "le";
        case 'g': return "gt";
        case 'G': return "ge";
        default: return "eq";
    }
}

// ---- Steps ----

// A register: a slot's value as an int (or a byte) or as a float. Slots below 0 are scratch
// registers the steps of one instruction use.
enum Cls : uint8_t { CI, CF };
struct Reg {
    int slot;
    Cls cls;
    bool operator<(const Reg& o) const { return slot != o.slot ? slot < o.slot : cls < o.cls; }
    bool operator==(const Reg& o) const { return slot == o.slot && cls == o.cls; }
};
constexpr int kScratchF = -1, kScratchI = -2;
// The registers given out for whole numbers (stencils.cpp): i0 to i10 (2026-11-19: nine before, the
// context then taking one and the flag another). The flag, where a comparison puts its answer
// and the jumps after it read it, is always i9: a value of its own (kFlagSlot), which every step that
// writes or reads it names (Region::markFlag), given i9 before the rest are given registers, so
// that a value alive where an answer is wanted is given another, and any value i9 elsewhere.
constexpr int kIntRegisters = kIntRegisterCount, kFlagRegister = 9, kFlagSlot = -3;
// The float registers given out: each a whole XMM register (emitter plan part 4; two to each
// before, the halves).
constexpr int kFloatRegisters = kFloatRegisterCount;
constexpr int kAnyNumber = 2;  // an operand's class: an int or a float, read as a float

// A stencil to be copied: its name's stem and the registers that make the rest of its name,
// what it reads and writes, what fills its gaps, and where it may go.
struct LOp {
    std::string stem;
    std::vector<Reg> named;
    std::vector<Reg> uses, defs;
    int64_t ki = 0;
    double kf = 0;
    int64_t slot = 0, slot2 = 0;
    int64_t ret = 0;     // a third word for the step (mkplace: the place)
    int jumpTo = -1;     // an instruction of the region
    int jumpExit = -1;   // or a way out (an index into the instruction's exits)
    int exit = -1;       // where it leaves for the VM when it cannot do what it does (an exit's index)
    const ObjString* field = nullptr;  // the field a getp or setp step reads or writes, where its name is known
    // A loop step's (Region::rotateLoops): its jump goes past the first step of the instruction it
    // names, that instruction's test, which reads only (so jumpTo, the instruction, is what its
    // liveness and registers are found by).
    bool pastTest = false;
};

// A way out: where the VM goes on, and the state there, which says what is written back.
struct ExitPoint {
    uint32_t at;
    State state;
    std::vector<LOp> stores;
    std::string bad;  // what cannot be written back, where something cannot
    bool miss = false;  // a quick way that could not (counted by the VM: past a limit it stops going in)
    // Or a way to an instruction the VM comes back in at, within the region: what leaving would
    // write back, then what that instruction loads, then on to it.
    int toEntry = -1;
    // A miss past whose limit the loop's regions are made again (native::kOutClassMiss): a class a call had not met
    // (part 7.3), or a branch the counted rounds never took (part 9).
    bool remakes = false;
    // Steps run after what is written back (0.9.50277: dstv's way out, the class put back in the callee's slot mkdest wrote).
    std::vector<LOp> also;
};

// What an instruction does, from the state it starts in.
struct Edge {
    int to = -1;  // an instruction of the region
    State state;
};
struct Result {
    std::vector<Edge> edges;   // the instructions of the region it goes on to
    std::vector<LOp> ops;
    std::vector<ExitPoint> exits;
    bool island = false;       // the VM's: the region leaves for the VM here
    bool ends = false;         // one that ends the function (a return in the loop): the VM's, never back
    bool fallsThrough = true;  // whether its last step goes on to the next instruction
    int fallExit = -1;         // where it does, and that is a way in: the exit written on the way
    std::vector<int> resumes;  // where the VM, having done its part, comes back in
    State after;               // the state it leaves, going on to the next instruction
};

std::vector<Ins> readRun(const FunctionProto& f, std::unordered_map<uint32_t, int>* index);
// The global holding the value type every return of `p` is checked to be (CHECK_RETURN of a class type that takes no null, its
// class from R_GET_GLOBAL, the same global at each), from its code; UINT16_MAX for none (0.9.50277). Worked out where a caller is
// planned before `p` is marked callable (FunctionProto::nativeReturnGlobal), so that the caller knows the value type of what
// it gives back from its first region on (jade_layout's Component.prefSize, made before Component.sizes: its read of
// `sizes().pref` missed, its region was dropped, and so the native calls of GridPane.tracks into it, met with no code, and
// tracks' region with them). Kept by function and code, under a lock: regions are made on more than one thread.
// WW_RETURN_CHECKED_GUESS=0: none.
uint16_t checkedReturnGlobal(const FunctionProto& p) {
    static const bool on = native::onUnlessZero("WW_RETURN_CHECKED_GUESS");
    if (!on || p.run.empty()) return UINT16_MAX;
    static std::mutex lock;
    static std::map<std::pair<const FunctionProto*, const void*>, uint16_t> known;
    const auto key = std::make_pair(&p, static_cast<const void*>(p.run.data()));
    {
        std::lock_guard<std::mutex> hold(lock);
        if (const auto at = known.find(key); at != known.end()) return at->second;
    }
    const std::vector<Ins> all = readRun(p, nullptr);
    uint32_t global = UINT32_MAX;
    bool checked = true;
    for (size_t i = 0; i < all.size() && checked; i++) {
        if (all[i].op != Op::Return) continue;
        if (i < 2) {
            checked = false;
            break;
        }
        const Ins& check = all[i - 1];
        const Ins& g = all[i - 2];
        checked = check.op == Op::CheckReturn && check.o[0] == kTypeInstance && g.op == Op::RGetGlobal && (global == UINT32_MAX || global == u16(g, 3));
        global = u16(g, 3);
    }
    const uint16_t found = checked && global < UINT16_MAX ? static_cast<uint16_t>(global) : UINT16_MAX;
    std::lock_guard<std::mutex> hold(lock);
    known[key] = found;
    return found;
}

// ---- A region ----

struct Region {
    const FunctionProto& f;
    std::vector<Ins> ins;                      // the loop's instructions, in order
    std::unordered_map<uint32_t, int> index;   // where an instruction starts -> its place in `ins`
    std::unordered_map<uint32_t, int> tops;    // the VM's top where each run instruction starts (-1: not known)
    std::map<int, uint16_t> hints;             // what each slot is read and written as by the typed instructions
    std::map<int, uint16_t> ownHints;          // the same, but not across moves
    // Slots a field holding a list is read into in the loop, and what that list holds where the
    // region is made (-2: fields of two kinds into one slot): a guess, checked as the frame's.
    mutable std::map<int, int> fieldLists;
    std::vector<State> in;                     // the state each instruction starts in
    std::set<int> entries;                     // where the VM comes in
    std::set<int> resumed;                     // of them, those after an island: known only as memory holds them
    // Jumps to one of those, from where to where: a way out that writes the slots back and goes on at that way in, in
    // native code (Exit::toEntry). returnsWithoutLeaving follows them unless WW_FOLLOW_JUMPS_IN=0 (2026-12-05 trial, on since 2026-12-07,
    // toww's checkSmcBefore: the end of `lineList.mayHaveCode(addr)`'s body put in place jumps past its call, the VM's,
    // where the two ways meet, a way in).
    std::multimap<int, int> jumpsIn;
    std::map<int, int64_t> headConstants;      // slots known as the loop starts (a range's step)
    std::map<int, State> comeBack;             // what a way in after an island starts knowing, this round
    std::map<int, State> nextComeBack;         // and for the next round, from this round's islands and ways
    // Lists whose items are read as ints, each read checking the object is no bytes (chklist):
    // where such an item meets an int the region made in one variable, it is written back as an
    // int on every way (a byte is written back as a byte). Found when the stores at a way out
    // meet one (wantInts), and the region made again with them.
    std::set<int> intLists;
    mutable std::set<int> wantInts;
    mutable std::set<int> bytesRead;  // the lists seen to be bytes where the region was made: their items no ints
    // Every list whose items the region reads as whole numbers (kWhole): where items of two of them
    // meet in one variable (src -2), which ones is not known, so all are wanted as int lists.
    mutable std::set<int> wholeLists;
    void wantAllWholeLists() const {
        for (int list : wholeLists)
            if (!intLists.count(list)) wantInts.insert(list);
    }
    // Slots where a number the region holds in a register meets a value in memory (2026-11-16:
    // `out.add(i % 7 == 0 ? null : i)`, null one way, the int the other): the number written to its
    // slot on the way into each place a jump goes to (spilled), so that the two meet in memory.
    // Found as wantInts are (wantMemory), and the region made again with them.
    std::set<int> memorySlots;
    // The slots read where they hold a bool the flag register had on one way and what memory holds on another: a region made again
    // with those written as they are made (memorySlots) has none (0.9.50381: `while (k < h and ok) { ok = mask[...] == c; ... }`,
    // JadeGate's cube mesher's `merge`, `ok` before the loop and `ok` made in it). WW_BOOLS_MEET_VM=1: read by the VM, as before.
    mutable std::set<int> boolsMeet;
    void boolMeets(int slot, uint16_t bits) const {
        static const bool asBefore = std::getenv("WW_BOOLS_MEET_VM") != nullptr;
        if (!asBefore && (bits & kBool) != 0 && (bits & ~(kBool | kEntry | kMem | kCopies)) == 0 && !memorySlots.count(slot)) boolsMeet.insert(slot);
    }
    mutable std::set<int> wantMemory;
    std::vector<bool> jumpedTo_;  // the instructions a jump in the region goes to
    bool jumpedTo(int i) {
        if (jumpedTo_.size() != ins.size()) {
            jumpedTo_.assign(ins.size(), false);
            for (const Ins& x : ins) {
                // A stack instruction's target; the run code's jumps' in their operands, as
                // functionHeadOf finds them (2026-11-24: R_JUMP_LT_I_SS's was missed, and a number
                // was not written to its slot where it met a value there).
                int at = targetOperand(x.op) - 1;
                if (x.op == Op::RJumpIfFalse) at = 2;
                else if ((x.op >= Op::RJumpLtSS && x.op <= Op::RJumpEqSK) || (x.op >= Op::RJumpLtISS && x.op <= Op::RJumpEqFSK)) at = 3;
                if (at < 0) continue;
                if (auto to = index.find(static_cast<uint32_t>(i32(x, at))); to != index.end()) jumpedTo_[static_cast<size_t>(to->second)] = true;
            }
        }
        return i >= 0 && static_cast<size_t>(i) < jumpedTo_.size() && jumpedTo_[static_cast<size_t>(i)];
    }
    // A whole function's region (2026-11-15): its loops are left out (`outside`: a way there
    // leaves for the VM, which goes into the loop's own region as it would), and the region is
    // come back into where each loop ends (`seeds`, more ways in). Each loop keeps the region it
    // has (lists looked at once, fields held), which a region with other ways in cannot have.
    std::set<int> outside;
    std::set<int> seeds;
    bool function = false;  // a whole function's region
    bool constantsVm = false;  // its strings' and chars' constants the VM's, as before the strings round: the first look (makeRegionsTimed)
    bool constantsMet = false;  // whether the first look left a string or a char constant to the VM (and so the second is made)
    // A short inner loop kept in a whole function's region (2026-12-03) that the VM does some of: its start and
    // its Loop, by instruction, for the region to be made again with it left out.
    std::pair<int, int> vmLoop{-1, -1};
    // The calls the SSA tier may make itself (emitter plan part 6), by instruction: planCall's.
    std::map<int, native::CallInfo*> calls;
    // And of those, the ones whose callee's body is put in place (emitter plan part 7): its whole region's
    // description (FunctionProto::nativeBody), kept while this region is made.
    std::map<const native::CallInfo*, std::shared_ptr<const ssa::Region>> bodies;
    // A method call met by two to four classes (emitter plan part 7.3): the calls after the first, one
    // for each class, in the order of how often each was met (each one but the last chained: another
    // class goes on to the next).
    std::map<int, std::vector<native::CallInfo*>> chains;
    // And those likely to be, where nothing is known of the callee yet (planCall): weighed as calls are.
    std::set<int> likelyCalls;
    std::map<int, int> topsAfterCalls;  // the top just after each such call, by the instruction after it
    std::map<int, uint16_t> callResults;  // and the kind of its result there (its callee's return type), where known
    std::map<int, const ObjClass*> callValues;  // and the value type of its result there, a guess (FunctionProto::nativeReturnGlobal)
    // Registers plan part B (2026-11-17): a loop's region made first counts what it runs (each
    // instruction, and its times round: `counts`, made with its code); one made again from those
    // counts (NativeSeen::runs) chooses what to keep in memory by how often each value is used.
    bool counting = false;
    RegionCounts* counts = nullptr;
    // What a value's uses are weighed against as one is chosen to be kept in memory (clashes over
    // this plus its uses): 1 where each use counts one; where each counts how often it runs a time
    // round, a thousandth, so that a value used a few times a round outside the hot loop weighs
    // as little as it costs (a 1 drowned it: an outer loop's value weighed as much as an inner
    // one's).
    double spillFloor() const { return seen != nullptr && !seen->runs.empty() && seen->rounds > 0 ? 0.001 : 1.0; }
    // And a write against a read, where each counts how often it runs: a value written in a loop and
    // kept in memory is stored, then loaded again for its next use, on the way each time round
    // must wait for (the gaussian kernel, 2026-11-17: its middle loop's counter kept in memory to
    // spare its inner loop three loads of values it only reads cost 6%); one only read is loaded
    // beside the work. Eight times (4 kept the counter in memory; 8, 16 and 32 measured alike, 8
    // the gaussian kernel's best). 1 where each counts one, as before.
    double writeWeight() const { return seen != nullptr && !seen->runs.empty() && seen->rounds > 0 ? 8.0 : 1.0; }
    // How often instruction `i` ran each time round, as the region made first counted; -1 where
    // nothing was counted.
    double perRound(size_t i) const {
        if (seen == nullptr || seen->runs.empty() || seen->rounds == 0) return -1;
        auto found = seen->runs.find(ins[i].at);
        return found == seen->runs.end() ? 0 : static_cast<double>(found->second) / static_cast<double>(seen->rounds);
    }
    // Whether instruction i never ran in the region made first at the loop head `head` (0.9.50277), as it counted, gone into 16 times
    // or more: a whole function's region has no counts of its own, its loop's region has.
    bool neverRanInLoop(size_t i, uint32_t head) const {
        const auto* now = f.regionsNow.load(std::memory_order_acquire);
        if (now == nullptr) return false;
        for (const FunctionProto::NativeRegion& r : *now) {
            if (const char* d = std::getenv("WW_DUMP_NATIVE"); d != nullptr && f.name == d && r.head == head)
                std::fprintf(stderr, "== %s: never ran at %u? region at %u first %d counts %d entries %llu, %zu counted, %u among them %d\n", f.name.c_str(),
                             ins[i].at, r.head, r.first ? 1 : 0, r.counts != nullptr ? 1 : 0,
                             r.counts != nullptr ? static_cast<unsigned long long>(r.counts->entries) : 0ull, r.counts != nullptr ? r.counts->at.size() : 0,
                             ins[i].at, r.counts != nullptr && std::find(r.counts->at.begin(), r.counts->at.end(), ins[i].at) != r.counts->at.end() ? 1 : 0);
            if (r.head != head || !r.first || r.counts == nullptr || r.counts->entries < 16) continue;
            const auto& at = r.counts->at;
            const auto it = std::find(at.begin(), at.end(), ins[i].at);
            if (it != at.end()) return r.counts->runs[static_cast<size_t>(it - at.begin())] == 0;
        }
        return false;
    }
    std::vector<Result> results;              // each instruction's, in its state

    explicit Region(const FunctionProto& fn) : f(fn) {}

    // What the program held as the regions were asked for (VM::nativeFirst): the slots of the
    // call they are made in, its globals, and what the lists, objects and iterators held there
    // held. The list in a slot says what a list read from that slot is likely to hold: a guess
    // the steps check. Nothing of the program's own is read but through it (2026-11-17: the
    // making may run on another core as the program goes on, background-plan.html); its objects'
    // kinds (Obj::type, which never changes) are read, the collector keeping them meanwhile.
    const NativeSeen* seen = nullptr;
    // What place `cache`'s cache held as the build was asked for (NativeSeen::caches): the same
    // in every pass, as the VM fills the caches meanwhile (B84). 0, as an empty cache, where none.
    uint64_t cacheSeen(int cache) const {
        return seen != nullptr && cache >= 0 && static_cast<size_t>(cache) < seen->caches.size() ? seen->caches[static_cast<size_t>(cache)] : 0;
    }
    // The classes method call `cache` met (emitter plan part 7.1), the most often first; `many`: a fifth came.
    const std::vector<NativeSeen::CallClass>* callClassesSeen(int cache, bool& many) const {
        many = seen != nullptr && seen->manyClasses.count(static_cast<uint32_t>(cache)) != 0;
        if (seen == nullptr) return nullptr;
        auto c = seen->callClasses.find(static_cast<uint32_t>(cache));
        return c == seen->callClasses.end() ? nullptr : &c->second;
    }
    // The frame's slot, as it was; null where it is not known.
    const Value* frameAt(int slot) const {
        if (seen == nullptr || slot < 0 || static_cast<size_t>(slot) >= seen->frame.size() || slot >= f.maxStack) return nullptr;
        return &seen->frame[static_cast<size_t>(slot)];
    }
    // The list an object is, as it was (a Value holding it, or a Ref into it); null for any other.
    const NativeSeen::List* listAt(const Obj* o) const {
        if (seen == nullptr || o == nullptr) return nullptr;
        auto it = seen->lists.find(o);
        return it == seen->lists.end() ? nullptr : &it->second;
    }
    const NativeSeen::List* listOf(const Value& v) const { return v.isObjType(ObjType::List) ? listAt(v.as.obj) : nullptr; }
    const NativeSeen::List* listOf(const Value* v) const { return v != nullptr ? listOf(*v) : nullptr; }
    // The source of an iterator, as it was; null for any other.
    const Value* sourceOf(const Value& v) const {
        if (seen == nullptr || !v.isObjType(ObjType::Iterator)) return nullptr;
        auto it = seen->iterated.find(v.as.obj);
        return it == seen->iterated.end() ? nullptr : &it->second;
    }
    // What a number in the frame's slot is now, where the region is made: CI, CF, or -1.
    int numberClass(int slot) const {
        const Value* v = frameAt(slot);
        if (v == nullptr) return -1;
        return v->isInt() ? CI : v->isFloat() ? CF : -1;
    }
    // What a list (or bytes) holds: CI, CF, or -1 (not one, or of values).
    int listClass(const Value& v) const {
        if (v.isObjType(ObjType::Bytes)) return CI;
        const NativeSeen::List* l = listOf(v);
        if (l == nullptr || !l->packed) return -1;
        if (l->nullable) return -1;  // items that may be null: read by the VM (each step reading it would leave, 2026-11-16)
        if (l->store == ListStore::Narrow && l->narrow == Narrow::Byte) return CI;  // a List<byte>, read as bytes are
        // A list of two- or four-byte whole numbers (List<int16>, <int32>, <uint16>, <uint32>,
        // 2026-11-18), read as ints, each set checked to fit.
        if (l->store == ListStore::Narrow && (l->narrow == Narrow::Int16 || l->narrow == Narrow::Int32 || l->narrow == Narrow::Uint16 || l->narrow == Narrow::Uint32))
            return CI;
        if (float32List(l)) return CF;
        return l->store == ListStore::Floats ? CF : l->store == ListStore::Ints ? CI : -1;
    }
    // A List<float32> (0.9.50381), its items read as floats and set as the nearest 32-bit ones, by the steps for floats: JadeGate's
    // cube mesher rounds each number through one, `narrow[0] = x` and `narrow[0]` back, both the VM's before, 63% of its time left.
    // WW_FLOAT32_VM=1: as before.
    static bool float32List(const NativeSeen::List* l) {
        static const bool off = std::getenv("WW_FLOAT32_VM") != nullptr;
        return !off && l != nullptr && l->packed && !l->nullable && l->store == ListStore::Narrow && l->narrow == Narrow::Float32;
    }
    // What the list in a slot holds, in the call the region is made in: read by the region from a
    // field (fieldLists), what that field holds; otherwise the frame's slot.
    int frameClass(int slot) const {
        if (auto it = fieldLists.find(slot); it != fieldLists.end() && it->second >= 0) return it->second;
        const Value* v = frameAt(slot);
        return v == nullptr ? -1 : listClass(*v);
    }
    // Whether the frame's slot holds a list kept as values, or packed ints, floats or bools any of
    // which may be null, where the region is made: what idxv reads (2026-11-16).
    bool frameValues(int slot) const { return valuesList(frameAt(slot)); }
    bool valuesList(const Value* v) const {
        const NativeSeen::List* l = listOf(v);
        if (l == nullptr) return false;
        if (!l->packed) return true;
        return l->store == ListStore::Ints || l->store == ListStore::Floats || l->store == ListStore::Bools;
    }
    // Whether the frame's slot holds a map or a set, or an iterator through one, where the region is
    // made: no list step is made for it, which would miss each time (2026-11-16, sets-maps-plan
    // part 0: a for over a set by iteri, map[i] = x by hsetwi, 512 misses each).
    // The local a stack slot was pushed from (GET_LOCAL), going back from instruction `i` to what
    // pushed it; -1 where something else did, or none is found. A guess: a slot the region knows
    // only as memory holds it (after the VM did an instruction) was mostly pushed so.
    int pushedLocal(int i, int slot) const {
        for (int j = i - 1; j >= 0 && j >= i - 32; j--) {
            const int t = topAt(j);
            if (t < 0 || t > slot) continue;
            return t == slot && ins[static_cast<size_t>(j)].op == Op::GetLocal ? u16(ins[static_cast<size_t>(j)], 0) : -1;
        }
        return -1;
    }
    // So for a global (R_GET_GLOBAL into the slot): what the global holds as the region is made, or null (2026-12-07:
    // bench/colors_classes.ww's `pixels[i] = pixels[i].blend(...)`, its list a global read before the VM's call).
    const Value* pushedGlobal(int i, int slot) const {
        for (int j = i - 1; j >= 0 && j >= i - 32; j--) {
            const int t = topAt(j);
            if (t < 0 || t > slot) continue;
            const Ins& x = ins[static_cast<size_t>(j)];
            return t == slot && x.op == Op::RGetGlobal && u8(x, 0) == slot ? globalSeen(u16(x, 3)) : nullptr;
        }
        return nullptr;
    }
    // (What the region knows the slot holds first: a global read, 2026-11-16.)
    bool frameMapOrSet(const State& s, int slot) const {
        if (slot < 0) return false;
        const Value* v = knownValue(s, slot);
        if (v == nullptr) return false;
        if (v->isObjType(ObjType::Iterator)) v = sourceOf(*v);
        return v != nullptr && (v->isObjType(ObjType::Map) || v->isObjType(ObjType::Set));
    }
    // Whether the slot holds a List<bool> (packed, none null) as frameBools says, read where the region knows what it holds
    // first (a global read, 2026-12-04: toww's `PARITY[res & 0xFF]`, which left EFlags.updateZSP each call).
    bool knownBools(const State& s, int slot) const {
        if (slot < 0) return false;
        const Value* v = knownValue(s, slot);
        const NativeSeen::List* l = v != nullptr ? listOf(*v) : nullptr;
        return l != nullptr && l->packed && l->store == ListStore::Bools && !l->nullable;
    }
    // Whether the frame's slot holds packed ints, floats or bools that may be null (setnullat).
    bool frameNullable(int slot) const {
        if (!frameValues(slot)) return false;
        const NativeSeen::List* l = listOf(frameAt(slot));
        return l->packed && l->nullable;
    }
    // Whether the frame's slot holds a packed list whose items may be null, or an iterator through
    // one: never looked at once (its steps read the bits; a template would not).
    bool frameMayHoldNull(int slot) const {
        const Value* v = frameAt(slot);
        if (v != nullptr && v->isObjType(ObjType::Iterator)) v = sourceOf(*v);
        const NativeSeen::List* l = listOf(v);
        return l != nullptr && l->packed && l->nullable;
    }
    // Whether the frame's slot holds a List<bool> (packed, none null) where the region is made
    // (2026-11-15: its items read into the flag register and set from it; the steps check it).
    bool frameBools(int slot) const {
        const NativeSeen::List* l = listOf(frameAt(slot));
        return l != nullptr && l->packed && l->store == ListStore::Bools && !l->nullable;
    }
    // Whether the frame's slot holds a packed list of ints, floats or bools, none null and none narrowed (2026-12-07:
    // added to by pushv, which checks the list and the item each time).
    bool framePlainPacked(int slot) const {
        const NativeSeen::List* l = listOf(frameAt(slot));
        return l != nullptr && l->packed && !l->nullable && l->narrow == Narrow::None &&
               (l->store == ListStore::Ints || l->store == ListStore::Floats || l->store == ListStore::Bools);
    }
    // What the list in a field holds, where the region is made: the field of the object in slot
    // `objSlot` (as the frame holds it) where the place's cache says, if the cache saw that
    // object's layout and a field kept as a value.
    // Where the cache has seen nothing (the read not made yet: a loop inside that has not run),
    // the field named by the instruction's own way, at `slow` in the run code.
    // The name a GetProp or GetOwn uses, where an R instruction's own way (at `slow`) holds it;
    // with `sets`, a SetProp's or SetOwn's.
    const ObjString* slowName(int32_t slow, bool sets = false) const {
        if (slow < 0) return nullptr;
        for (size_t at = static_cast<size_t>(slow), n = 0; n < 4 && at + kThreaded + kOpBytes + 2 <= f.run.size(); n++) {
            const uint8_t* const p = f.run.data() + at + kThreaded;
            const Op o = opAt(p);
            if (sets ? (o == Op::SetProp || o == Op::SetOwn) : (o == Op::GetProp || o == Op::GetOwn)) {
                const size_t k = static_cast<size_t>(p[kOpBytes] | (p[kOpBytes + 1] << 8));
                if (k >= f.constants.size() || !f.constants[k].isObjType(ObjType::String)) return nullptr;
                return asString(f.constants[k]);
            }
            const char* name = nullptr;
            at += kThreaded + runSize(f.run, at + kThreaded, name);
        }
        return nullptr;
    }
    // The value type of the items of the list the frame's iterator in slot `itSlot` goes through,
    // where they are kept in the value itself (a Color) with no type of their own; null for any other.
    // With `where`, of a list of any value type's items (any of them null), read where they are.
    const ObjClass* iteratedClass(int itSlot, bool where = false) const {
        const Value* v = frameAt(itSlot);
        if (v == nullptr || !v->isObjType(ObjType::Iterator)) return nullptr;
        const NativeSeen::List* pack = listOf(sourceOf(*v));
        if (pack == nullptr || pack->store != ListStore::Items) return nullptr;
        const ObjClass* const cls = pack->itemClass;
        if (where) return cls;  // any of them null too (2026-11-16): null where it is, as the VM's IterNextRef gives it
        if (cls == nullptr || cls->smallId == 0 || pack->itemType != nullptr || pack->typeSlot != 0) return nullptr;
        const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
        return layout != nullptr && layout->size <= 8 ? cls : nullptr;
    }
    // Whether instruction `i` is on the straight way to a return or a throw (endingRuns).
    std::vector<bool> ending_;
    bool endingAt(int i) {
        if (ending_.size() != ins.size()) ending_ = endingRuns(static_cast<int>(ins.size()), [&](int k) { return ins[static_cast<size_t>(k)].op; });
        return i >= 0 && static_cast<size_t>(i) < ending_.size() && ending_[static_cast<size_t>(i)];
    }
    // What global `k` held as the regions were asked for (NativeSeen::globals); null where not known.
    const Value* globalSeen(int k) const {
        if (seen == nullptr || k < 0 || static_cast<size_t>(k) >= seen->globals.size()) return nullptr;
        return &seen->globals[static_cast<size_t>(k)];
    }
    // The class an RCall at `i` makes a value of from its header alone, as the VM's RCall does at
    // once, where slot `callee` holds it as the region is made: kept in the value itself, every
    // field of its header a byte; nothing of a type given right before. Null for anything else.
    // A call the SSA tier may make itself (emitter plan part 6), where the RCall or RInvoke at `i` is
    // the VM's otherwise: of the function slot F holds as the region is made (compared with what is
    // there at each call), or the method the class of the object in slot R has (that class compared),
    // whose whole region a call may enter past its prologue (FunctionProto::nativeCallable), each
    // argument of a kind its checks may take (the step checks each in its slot), nothing kept for the
    // call from the instructions before (a type, a place or a destination given). Kept in `calls`,
    // for forSsa; the first tier leaves for the VM there as before.
    // The kind a function's result is of, by the type its returns are checked to be (0: not known).
    static uint16_t returnedKind(const FunctionProto& p) {
        return p.nativeReturnType == kTypeInt ? kInt : p.nativeReturnType == kTypeFloat ? kFloat : p.nativeReturnType == kTypeBool ? kBool : 0;
    }
    // The value type a function gives back a value of that it has just made (FunctionProto::nativeReturnGlobal), as the
    // global holds it as the region is made; null where not known.
    const ObjClass* returnedValue(const FunctionProto& p) const {
        // (Or, where p is not marked yet, as its code says: checkedReturnGlobal, 0.9.50277.)
        const uint16_t global = p.nativeReturnGlobal != UINT16_MAX ? p.nativeReturnGlobal : checkedReturnGlobal(p);
        if (global == UINT16_MAX) return nullptr;
        const Value* const g = globalSeen(global);
        return g != nullptr && g->isObjType(ObjType::Class) && asClass(*g)->isValue ? asClass(*g) : nullptr;
    }
    bool planning(int i) {
        if (tracedPlace(i)) std::fprintf(stderr, "plan %s %u: decided afresh (had %d)\n", f.name.c_str(), ins[static_cast<size_t>(i)].at, static_cast<int>(calls.count(i)));
        calls.erase(i);  // (decided afresh each time the analysis comes here: by what it knows now)
        chains.erase(i);
        likelyCalls.erase(i);
        callResults.erase(i);
        callValues.erase(i);
        return nativeCallsOn();
    }
    // The top just after a call the VM makes (an island), where the translator gave the instruction after it none:
    // the call's own (T, its result at S below it), as for one the SSA tier makes (2026-12-03: toww's runFast, whose
    // `op.isCurrent(...)` inside a try, a method of many classes, ended its region there, its loop's second half
    // the VM's).
    void afterCall(const Ins& x, int i) {
        if (!topsAfterCalls.count(i + 1)) topsAfterCalls[i + 1] = u8(x, 2);
        // Its result as its callee returns it (int or float, as declared): the guess for an untyped step reading it after
        // (2026-12-04: toww's EFlags.aux setter, `cur | mask` of `val cur = current()`, an island, its whole region made
        // at a return and its frame there not holding cur; every way through it left, and it had no region). A guess,
        // checked where it is read; none where the typed instructions say another kind.
        if (const auto r = callResults.find(i); r != callResults.end() && (r->second == kInt || r->second == kFloat))
            for (const int slot : {static_cast<int>(u8(x, 0)), static_cast<int>(u8(x, 3))})
                if (const uint16_t had = hints[slot]; had == 0 || had == r->second) hints[slot] = r->second;
    }
    // A call's operands as the planning reads them: R_CALL's and R_INVOKE's (A, F, T, S, argc, flags, X1..X4, the place's
    // cache, where the VM goes on after it); or (2026-12-04) a stack-form INVOKE's, of five arguments or more, which
    // R_INVOKE does not hold (toww's `flags.setArith(...)`, six): its receiver and arguments the top's, its frame
    // starting at the receiver, where its result is left (A and S), T just past it, the VM going on just after it.
    struct CallOps {
        int a = 0, f = 0, t = 0, s = 0, argc = 0, flags = 0;
        uint8_t x[native::kNativeCallArgs] = {};  // each argument's slot, or its constant's number (flags)
        int cache = -1;     // R_INVOKE's place's cache; -1 for none
        bool open = false;  // a restricted name open here (R_INVOKE's flag 16, INVOKE_OWN)
        uint32_t resume = 0;  // where the VM goes on once the callee has returned, its result in S
    };
    // `size`: the instruction's operands (where the VM goes on after it); `resumeAt`: its resume's.
    CallOps registerCall(const Ins& x, int size, int resumeAt, bool invoke) const {
        CallOps c;
        c.a = u8(x, 0), c.f = u8(x, 1), c.t = u8(x, 2), c.s = u8(x, 3), c.argc = u8(x, 4), c.flags = u8(x, 5) & 15;
        for (int k = 0; k < c.argc && k < 4; k++) c.x[k] = u8(x, 6 + k);
        if (invoke) c.cache = u16(x, 12), c.open = (u8(x, 5) & 16) != 0;
        c.resume = c.a == c.s ? static_cast<uint32_t>(x.o - f.run.data()) + static_cast<uint32_t>(size) : static_cast<uint32_t>(i32(x, resumeAt));
        return c;
    }
    // (False where its slots are past a CallInfo's bytes, or its arguments more than one holds.)
    // (Or a stack-form CALL's, u8 argc, its callee where an INVOKE's receiver is: 2026-12-04, toww's performArith, seven.)
    // Math's functions, `Math.sin(x)` (0.9.50371), the VM's calls (WW_LEAF_MATH_VM=1), as before.
    static bool leafMathVm() {
        static const bool vm = std::getenv("WW_LEAF_MATH_VM") != nullptr;
        return vm;
    }
    bool stackCall(const State& s, const Ins& x, CallOps& c) const {
        const bool call = x.op == Op::Call;
        c.argc = call ? u8(x, 0) : u8(x, 2);
        c.f = c.s = c.a = s.top - c.argc - 1;
        c.t = c.f + 1;
        if (c.f < 0 || s.top - 1 > 255 || c.argc > native::kNativeCallArgs) return false;
        for (int k = 0; k < c.argc; k++) c.x[k] = static_cast<uint8_t>(c.f + 1 + k);
        c.open = x.op == Op::InvokeOwn;
        c.resume = static_cast<uint32_t>(x.o - f.run.data()) + (call ? 1u : 3u);  // (u16 name, u8 argc; or u8 argc)
        return true;
    }
    // The value a slot holds as the region is made: where it is a copy of another's (a stack-form call's receiver, pushed
    // by GET_LOCAL), that one's; the copy's own slot in the frame holds what was there before.
    const Value* valueSeen(const State& s, int slot) const {
        if (const int from = copiedFrom(s, slot); from >= 0 && factOf(s, slot) == nullptr) return knownValue(s, from);
        return knownValue(s, slot);
    }
    // valueSeen, where a guess of a string, a char or a list of strings rests on it (0.9.50297): in a whole function's region, whose frame
    // is the one at its return, a slot not a parameter's as entered held what the function left in it there, often another variable's
    // (Snippy's lexer's readNameOrString: `run`, a list or null, at `run != null`, and `name`, a string, at its end, in one slot;
    // compared as strings, a miss each time). There what the region itself knows of it (a fact), or nothing.
    const Value* textSeen(const State& s, int slot) const {
        if (function) {
            if (const Fact* const known = factOf(s, slot); known != nullptr && known->hasObject) return &known->object;
            const int from = copiedFrom(s, slot);
            if ((from >= 0 ? from : slot) > f.arity) return nullptr;
        }
        return valueSeen(s, slot);
    }
    // The slot as entered whose value `slot` holds, a copy of it (MOVE_S, GET_LOCAL: copied in a register, or in memory); -1
    // for none.
    static int copiedFrom(const State& s, int slot) {
        const K k = s.kind(slot);
        if (k.src < 0 || k.src == slot) return -1;
        return ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0) || inMemory(k) ? k.src : -1;
    }
    // The class a parameter of a class's type is declared of (FunctionProto::nativeClassParams), where `slot` is it or a
    // copy of it: the receiver's class guessed where nothing else tells it (2026-12-04, toww's `t.calculateCarry(...)` in
    // EFlags.lazyCarry, a whole function's region, which sees no frame, and a stack-form call, which keeps no classes). An
    // object of a child class is a miss at the call, the VM's.
    const ObjClass* paramClass(const State& s, int slot) const {
        if (const int from = copiedFrom(s, slot); from >= 0) slot = from;
        for (const FunctionProto::ClassParam& c : f.nativeClassParams)
            if (c.slot == slot && c.global != FunctionProto::ClassParam::kNoGlobal)
                if (const Value* g = paramClassValue(c)) return asClass(*g);
        return nullptr;
    }
    // The class value a class's parameter is checked against: the global's, or the class nested in it of the name (0.9.50277); null where
    // not known as the region is made.
    const Value* paramClassValue(const FunctionProto::ClassParam& c) const {
        const Value* g = globalSeen(c.global);
        if (g == nullptr || !g->isObjType(ObjType::Class)) return nullptr;
        if (c.nested == nullptr) return g;
        const Value* const inner = nestedVm() ? nullptr : nestedClass(asClass(*g), c.nested);
        return inner != nullptr && inner->isObjType(ObjType::Class) ? inner : nullptr;
    }
    bool plannedByProto = false;  // the call planCall plans is checked by its function's prototype (CallInfo::byProto)
    const ObjClass* staticPlanned = nullptr;  // the class planInvoke's call of a static is made through (CallInfo::staticOf)
    const ObjClass* constructPlanned = nullptr;  // the class planConstruct's call makes an object of (CallInfo::makes)
    // An R_CALL of a class whose object the region cannot make itself (objectMade: its initializer works something out, no plan of
    // fields; 0.9.50277: GridPane.tracks's `Tracks(nc, nr)`, its lists made by its initializer): the object made as VM::construct makes
    // it (mkblank) and its initializer called from native code on it, as a method's call (CallInfo::makes), where the slot held the
    // class as the region was made. Not a value type's, nor one whose objects need more than construct's quick way gives (a static
    // block, required fields, an enum's, an abstract class or an interface). (x86-64 alone: ARM64's ncall has no such call yet.)
    // WW_CONSTRUCT_CALLS_VM=1: the VM's call, as before.
    void planConstruct(const State& s, const Ins& x, int i) {
#if defined(__aarch64__) || defined(_M_ARM64)
        (void)s, (void)x, (void)i;
        return;
#else
        static const bool constructVm = std::getenv("WW_CONSTRUCT_CALLS_VM") != nullptr;
        // (After planCall, which decided this place afresh: not again, and not where it planned a call or weighed one: a function's call
        // whose result is in the callee's slot, Label.sizes's `metrics(font)`, was taken for a making of the result's class and its call lost.)
        if (constructVm || !nativeCallsOn() || calls.count(i) != 0 || likelyCalls.count(i) != 0) return;
        // (A whole function's region made at a return, where the call made its object into the very slot the class was in: the class
        // of the object there, a guess ncall checks, as objectMade guesses it.)
        const Value* const v = valueSeen(s, u8(x, 1));
        const ObjClass* cls = v != nullptr && v->isObjType(ObjType::Class) ? asClass(*v) : nullptr;
        if (cls == nullptr && (v == nullptr || !v->isObjType(ObjType::Closure)) && u8(x, 0) == u8(x, 1))
            if (const Value* const made = frameAt(u8(x, 1)); made != nullptr && made->isObjType(ObjType::Instance)) cls = asInstance(*made)->cls;
        if (cls == nullptr) return;
        if (tracedPlace(i))
            std::fprintf(stderr, "plan %s %u: makes %s? value %d init %d static %d super static %d abstract %d interface %d enum %d entry %d required %d\n",
                         f.name.c_str(), x.at, cls->name->utf8().c_str(), cls->isValue ? 1 : 0, cls->init != nullptr ? 1 : 0, cls->staticInit != nullptr ? 1 : 0,
                         cls->super != nullptr && cls->super->staticInit != nullptr ? 1 : 0, cls->isAbstract ? 1 : 0, cls->isInterface ? 1 : 0,
                         cls->enumSealed ? 1 : 0, cls->nextEntry != nullptr ? 1 : 0, cls->anyRequired ? 1 : 0);
        if (cls->isValue || cls->init == nullptr || cls->staticInit != nullptr || (cls->super != nullptr && cls->super->staticInit != nullptr) || cls->isAbstract ||
            cls->isInterface || cls->enumSealed || cls->nextEntry != nullptr || cls->anyRequired ||
            // (Nor one whose initializer has a plan, which the VM and objectMade make without a frame, faster than its call: Sizes and
            // Node in layout_classes, where objectMade made none, 0.040 s to 0.047.)
            cls->initPlanned)
            return;
        constructPlanned = cls;
        planFor(s, registerCall(x, 18, 14, false), x, i, cls->init, nullptr);
        constructPlanned = nullptr;
#endif
    }
    void planCall(const State& s, const Ins& x, int i) {
        if (!planning(i)) return;
        const Value* v = valueSeen(s, u8(x, 1));
        if (tracedPlace(i))
            std::fprintf(stderr, "plan %s %u: callee slot %d kind %x src %d, known %s\n", f.name.c_str(), x.at, u8(x, 1), static_cast<unsigned>(s.kind(u8(x, 1)).bits),
                         s.kind(u8(x, 1)).src, v == nullptr ? "none" : v->isObjType(ObjType::Closure) ? "a closure" : "another value");
        if (v == nullptr || !v->isObjType(ObjType::Closure)) return;
        // A function a variable of the frame held as the region was made, or one the function captures (2026-12-04):
        // a local function, made again each time its maker runs (Snippy's `def` inside a `def`), called as any of its
        // prototype. One a global or a field held: the very one, its body put in place where small.
        const Fact* const known = factOf(s, u8(x, 1));
        plannedByProto = known == nullptr || !known->hasObject || known->captured;
        planFor(s, registerCall(x, 18, 14, false), x, i, asClosure(*v), nullptr);
        plannedByProto = false;
    }
    void planInvoke(const State& s, const CallOps& ops, const Ins& x, int i, const Value& name) {
        if (!planning(i) || !name.isObjType(ObjType::String)) return;
        const ObjString* const method = asString(name);
        // A static function of a class called through it, the slot holding the class as the region was made (0.9.50277: GridPane.sizes's
        // `GridPane.numCols(e.cells)`, the VM's, so that GridPane.sizes was no function native code could call): called as a function's
        // is, the slot checked to hold that class (CallInfo::staticOf). Not before its statics are worked out, nor a lazy one, nor where
        // one was ever assigned over (native::staticFunReplaced). WW_STATIC_CALLS_VM=1: the VM's, as before.
        static const bool staticCallsVm = std::getenv("WW_STATIC_CALLS_VM") != nullptr;
        if (const Value* v = valueSeen(s, ops.f); v != nullptr && v->isObjType(ObjType::Class)) {
            const ObjClass* const k = asClass(*v);
            const Value* const member = k->findStatic(method);
            if (staticCallsVm || native::staticFunReplaced != 0 || k->staticInit != nullptr || (k->super != nullptr && k->super->staticInit != nullptr) ||
                member == nullptr || member->isLazy() || !member->isObjType(ObjType::Closure) || ((method->restricted & 1) != 0 && !ops.open))
                return;
            staticPlanned = k;
            planFor(s, ops, x, i, asClosure(*member), nullptr);
            staticPlanned = nullptr;
            return;
        }
        bool many = false;
        const auto* met = ops.cache >= 0 ? callClassesSeen(static_cast<uint16_t>(ops.cache), many) : nullptr;
        // The classes: those the call met where it kept them, the most often first (emitter plan parts
        // 7.1 and 7.3), else that of the object in the receiver's slot as the region is made.
        // (Met by more than four: none, the call the VM's; a guess from the frame would miss on most calls.)
        std::vector<const ObjClass*> classes;
        if (many) {
        } else if (met != nullptr && !met->empty()) {
            for (const NativeSeen::CallClass& c : *met) classes.push_back(c.cls);
        } else if (const Value* v = valueSeen(s, ops.f); v != nullptr && v->isObjType(ObjType::Instance)) {
            classes.push_back(asInstance(*v)->cls);
        } else if (const ObjClass* declared = paramClass(s, ops.f); declared != nullptr) {
            classes.push_back(declared);
        } else if (const ObjClass* const held = valueClass(s, ops.f); held != nullptr && held->isValue && (held->smallId == 0 || !smallCallsVm()) && !valueCallsVm()) {
            // (Or one kept in the value itself, 0.9.50277: colors_values's `pixels[i].blend(...)`, Rgba one int, the VM's call at
            // every pixel, 7.68 million ways into blend's code and out. WW_SMALL_CALLS_VM=1: the VM's, as before.)
            // A value of a value type where it is kept (2026-12-07: `for (p in ps) { p.step(...) }`, its variable the list's
            // item, a Ref): its type's method, called as an object's is (CallInfo::valueClass). Before, the VM's call, the
            // loop the VM's and each call a way into the method's native code and out. WW_VALUE_CALLS_VM=1: as before.
            classes.push_back(held);
        }
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        if (traceCalls) {
            std::string list;
            if (met != nullptr)
                for (const NativeSeen::CallClass& c : *met) list += " " + c.cls->name->utf8() + "x" + std::to_string(c.count);
            if (list.empty()) list = classes.empty() ? " none kept or in the frame" : " none kept; " + classes[0]->name->utf8() + " in the frame";
            std::fprintf(stderr, "classes at %s %u (.%s):%s%s\n", f.name.c_str(), x.at, method->utf8().c_str(), list.c_str(), many ? " and more" : "");
        }
        // (A name open to this code, as the VM's RInvoke finds it: InvokeOwn's, or one not restricted.)
        // (Or one no class met here restricts, whatever another does with the name, 0.9.50371: as the VM's openName.)
        if ((method->restricted & 1) != 0 && !ops.open) {
            static const bool closed = std::getenv("WW_NAMES_CLOSED") != nullptr;
            const auto restricts = [&](const ObjClass* k) { return ((k->accessBits >> (method->hash() & 63)) & 1) != 0; };
            if (closed || std::any_of(classes.begin(), classes.end(), restricts)) return;
            if (many)
                if (const auto all = seen->manyClassesMet.find(static_cast<uint16_t>(ops.cache));
                    all != seen->manyClassesMet.end() && std::any_of(all->second.begin(), all->second.end(), restricts))
                    return;
        }
        // Met by more than four classes (part 7.4): a call through a table of each class's method, where the
        // region is made again from its counts (in the one made first, weighed as such a call).
        if (many) {
            auto all = seen != nullptr ? seen->manyClassesMet.find(static_cast<uint16_t>(ops.cache)) : decltype(seen->manyClassesMet.end()){};
            if (seen == nullptr || all == seen->manyClassesMet.end()) {
                if (traceCalls) std::fprintf(stderr, "no table at %s %u: the classes met not kept\n", f.name.c_str(), x.at);
                return;
            }
            if (traceCalls) {
                std::string why;
                for (const ObjClass* cls : all->second) {
                    const Value* found = cls->callId != 0 ? cls->methods.find(method) : nullptr;
                    if (found == nullptr || !found->isObjType(ObjType::Closure)) {
                        why += " " + cls->name->utf8() + ":none";
                        continue;
                    }
                    const FunctionProto& p = *asClosure(*found)->proto;
                    why += " " + cls->name->utf8() + ":" + (p.nativeCallable ? "" : "notcallable,") + (p.arity == ops.argc ? "" : "arity,") +
                           (p.nativeContextSlot > 0 ? "" : "nocontext,") + (p.nativeCallDropped == 0 ? "" : "dropped,") +
                           (std::atomic_ref<void*>(const_cast<FunctionProto&>(p).nativeCallCode).load(std::memory_order_acquire) != nullptr ? "code" : "nocode");
                }
                std::fprintf(stderr, "table at %s %u, %zu classes:%s\n", f.name.c_str(), x.at, all->second.size(), why.c_str());
            }
            // (Weighed so only where some class's method has code of its own to call: where none has, a call
            // through the table would be the VM's every time, and a loop of it as quick left to the VM; toww's
            // VirtualMachine.runFast, 2026-11-29.)
            if (counting) {
                if (tableCallees(ops.argc, method, all->second, false) > 0) {
                    likelyCalls.insert(i);
                    topsAfterCalls[i + 1] = ops.t;
                }
            } else {
                planTable(s, ops, x, i, method, all->second);
            }
            return;
        }
        // Its loop's regions made again three times for the classes their calls met (7.3): the general form for
        // good, the classes met so far in its table (others a miss, which no longer makes it again).
        if (!counting && !classes.empty() && classesSettled()) {
            planTable(s, ops, x, i, method, classes);
            // (One class whose method no table takes, one given fewer arguments than it has, its defaults put in their
            // place, which only a call of its own does, 2026-12-07: toww's runFast, `afterInstruction(op, linearAddr,
            // isCall, isInt, isRet)` of six, planned until the loop's regions settled, then the VM's at each guest
            // instruction: as a call of its own. WW_SETTLED_TABLE_ONLY=1: as before.)
            static const bool tableOnly = std::getenv("WW_SETTLED_TABLE_ONLY") != nullptr;
            if (tableOnly || calls.count(i) != 0 || classes.size() != 1) return;
        }
        // (No class known yet, in the region made first, before the call has run: no call weighed. Weighed as
        // one, a loop whose call no class's code may take is made a region the VM leaves at each call: toww's
        // VirtualMachine.runFast 9% slower, 2026-11-29.)
        // (Whether a class the call met has a method no call was planned for: 0.9.50277, below.)
        bool unplanned = false;
        const auto plannedHere = [&] {
            const auto chain = chains.find(i);
            return (calls.count(i) != 0 ? 1 : 0) + (chain != chains.end() ? chain->second.size() : 0);
        };
        for (const ObjClass* cls : classes) {
            const Value* found = cls->methods.find(method);
            ObjClosure* callee = found != nullptr && found->isObjType(ObjType::Closure) ? asClosure(*found) : nullptr;
            // (None: an extension function of the class, where the place's cache held one for it, as the VM's R_INVOKE
            // finds it, 2026-12-04: toww's `vm.regs.readL(...)`. One a later extension comes before is dropped then.)
            if (callee == nullptr && found == nullptr && cls->callId != 0 && ops.cache >= 0) {
                const uint64_t word = cacheSeen(static_cast<uint16_t>(ops.cache));
                ObjClosure* const held = reinterpret_cast<ObjClosure*>(word & 0xFFFFFFFFFFFFull);
                if ((word >> 48) == (0x8000u | cls->callId) && held != nullptr && held->proto->nativeCachedExtension != 0) callee = held;
                if (traceCalls)
                    std::fprintf(stderr, "extension at %s %u of %s: word %llx id %u%s\n", f.name.c_str(), x.at, cls->name->utf8().c_str(),
                                 static_cast<unsigned long long>(word), static_cast<unsigned>(cls->callId), callee != nullptr ? " planned" : "");
            }
            if (callee == nullptr) {
                unplanned = true;
                continue;
            }
            const size_t before = plannedHere();
            planFor(s, ops, x, i, callee, cls);
            if (plannedHere() == before) unplanned = true;
            if (likelyCalls.count(i) != 0) break;  // (weighed as a call: no more to plan)
        }
        // Each call in the chain but the last goes on to the next where another class came (7.3).
        if (auto chain = chains.find(i); chain != chains.end() && !chain->second.empty()) {
            calls.at(i)->chained = true;
            for (size_t k = 0; k + 1 < chain->second.size(); k++) chain->second[k]->chained = true;
        }
        // And the last too, where a class the call met has a method none was planned for (one native code cannot call yet): that class
        // the VM's call, past the others' checks, not a miss (0.9.50277: Component.sizes's `content.sizes()`, a Label's planned once
        // Label.sizes was callable, a GridPane's a miss each time, till Component.sizes was dropped as a callee). Not where more classes
        // may come (many), whose misses make the region again for them. WW_UNPLANNED_MISS=1: a miss, as before.
        static const bool unplannedMiss = std::getenv("WW_UNPLANNED_MISS") != nullptr;
        if (!unplannedMiss && unplanned && !many && met != nullptr && !counting && calls.count(i) != 0) {
            const auto chain = chains.find(i);
            if (chain != chains.end() && !chain->second.empty()) chain->second.back()->chained = true;
            else calls.at(i)->chained = true;
            if (traceCalls) std::fprintf(stderr, "call at %s %u: another class the VM's, not a miss\n", f.name.c_str(), x.at);
        }
        // A call that met more than one class: each class's callee dropped the VM's call, not a miss (CallInfo::droppedNoMiss, 0.9.50277).
        // WW_DROPPED_MISS=1: a miss, as before.
        static const bool droppedMiss = std::getenv("WW_DROPPED_MISS") != nullptr;
        if (!droppedMiss && met != nullptr && met->size() > 1 && !counting && calls.count(i) != 0) {
            calls.at(i)->droppedNoMiss = true;
            if (const auto chain = chains.find(i); chain != chains.end())
                for (native::CallInfo* const other : chain->second) other->droppedNoMiss = true;
        }
    }
    // Whether this loop's regions were made again three times for the classes their method calls met (7.3):
    // FunctionProto::nativeClassRemakes, which the VM writes (read whole).
    bool classesSettled() const {
        if (function || ins.empty()) return false;
        auto& made = const_cast<std::vector<uint8_t>&>(f.nativeClassRemakes);
        for (size_t k = 0; k < f.nativeHeads.size() && k < made.size(); k++)
            if (f.nativeHeads[k] == ins[0].at) return std::atomic_ref<uint8_t>(made[k]).load(std::memory_order_relaxed) >= 3;
        return false;
    }
    // Whether a jump from instruction `from` to `to` is one the rounds the region made first counted never took
    // (emitter plan part 9): `from` ran at least 16 times, `to` never. Not in a whole function's region (which counts
    // nothing), nor where the loop's regions were made again three times for their misses (classesSettled: such a
    // branch taken now and then, the misses no longer pay). WW_UNTAKEN=0: none is.
    bool untaken(int from, int to) const {
        static const bool on = [] {
            const char* asked = std::getenv("WW_UNTAKEN");
            return asked == nullptr || std::string(asked) != "0";
        }();
        if (!on || function || seen == nullptr || seen->runs.empty() || seen->rounds == 0) return false;
        if (from < 0 || to < 0 || static_cast<size_t>(from) >= ins.size() || static_cast<size_t>(to) >= ins.size()) return false;
        auto ran = seen->runs.find(ins[static_cast<size_t>(from)].at);
        if (ran == seen->runs.end() || ran->second < 16) return false;
        auto there = seen->runs.find(ins[static_cast<size_t>(to)].at);
        if (there == seen->runs.end() || there->second != 0) return false;
        // (Nor one a region made before went after all, leaving to `to`: FunctionProto::nativeTaken, 0.9.50382.)
        if (std::find(seen->taken.begin(), seen->taken.end(), ins[static_cast<size_t>(to)].at) != seen->taken.end()) return false;
        return !classesSettled();
    }
    // A method call met by more than four classes (emitter plan part 7.4): part 6's call, its callee found by
    // the object's class's number in a table of each class the call met whose method native code may call,
    // made here and never changed (CallInfo::table); a class not in it a miss, the region made again past the
    // limit with the classes met by then.
    // How many of the classes `met` have a method `method` native code could call now: callable, of the call's
    // arguments, with code of its own published (FunctionProto::nativeCallCode).
    // (`withCode` false: those that may have code of their own yet, callable and not taken out for good.)
    int tableCallees(int argc, const ObjString* method, const std::vector<const ObjClass*>& met, bool withCode = true) const {
        int n = 0;
        for (const ObjClass* cls : met) {
            const Value* found = cls->callId != 0 ? cls->methods.find(method) : nullptr;
            if (found == nullptr || !found->isObjType(ObjType::Closure)) continue;
            FunctionProto& p = *const_cast<FunctionProto*>(asClosure(*found)->proto);
            if (p.nativeCallable && p.arity == argc && p.nativeContextSlot > 0 && p.nativeCallDropped == 0 && p.nativePlaceCount == 0 &&
                (!withCode || std::atomic_ref<void*>(p.nativeCallCode).load(std::memory_order_acquire) != nullptr))
                n++;
        }
        return n;
    }
    // The checks a call makes of its arguments for its callee's parameters of a class's type (CHECK_PARAM, 2026-12-03:
    // toww's `op.isCurrent(bus, linearAddr, modeBefore)`): each the very class, null too where the type allows it.
    // False where one can never pass (a constant of another class, a number) or the class is not known. A built-in
    // type kept in an object (a Bytes, ...): its ObjType.
    struct ArgChecks {
        const void* classes[native::kNativeCallArgs] = {};
        uint8_t objTypes[native::kNativeCallArgs] = {};
        uint32_t smalls[native::kNativeCallArgs] = {};
        uint8_t nullable = 0;
        uint8_t values = 0;  // (CallInfo::valueArgs)
        bool operator==(const ArgChecks& o) const {
            return std::equal(std::begin(classes), std::end(classes), std::begin(o.classes)) &&
                   std::equal(std::begin(objTypes), std::end(objTypes), std::begin(o.objTypes)) &&
                   std::equal(std::begin(smalls), std::end(smalls), std::begin(o.smalls)) && nullable == o.nullable &&
                   values == o.values;
        }
        void into(native::CallInfo& call) const {
            std::copy(std::begin(classes), std::end(classes), std::begin(call.classes));
            std::copy(std::begin(objTypes), std::end(objTypes), std::begin(call.objTypes));
            std::copy(std::begin(smalls), std::end(smalls), std::begin(call.smalls));
            call.nullable = nullable;
            call.valueArgs = values;
        }
    };
    bool classChecks(const State& s, const CallOps& ops, const Ins& x, const FunctionProto& p, ArgChecks& checks) const {
        const void* (&classes)[native::kNativeCallArgs] = checks.classes;
        uint8_t (&objTypes)[native::kNativeCallArgs] = checks.objTypes;
        uint8_t& nullable = checks.nullable;
        const int argc = ops.argc, flags = ops.flags;
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        auto no = [&](const char* why, int k) {
            if (traceCalls) std::fprintf(stderr, "no call planned at %s %u: %s's argument %d %s\n", f.name.c_str(), x.at, p.name.c_str(), k + 1, why);
            return false;
        };
        for (const FunctionProto::ClassParam& c : p.nativeClassParams) {
            if (c.slot < 1 || c.slot > argc) return no("not given", c.slot - 1);
            const int k = c.slot - 1, xk = ops.x[k];
            const bool mayNull = (c.type & kTypeNullable) != 0;
            // (A built-in type's: its ObjType.)
            if (c.global == FunctionProto::ClassParam::kNoGlobal) {
                const int t = objTypeOfParam(c.type);
                if (t < 0) return no("of a type not known", k);
                if ((flags & (1 << k)) != 0) {
                    const Value& cv = constant(xk);
                    if (cv.isNull() ? !mayNull : (cv.isLazy() || !cv.isObjType(static_cast<ObjType>(t)))) return no("a constant of another type", k);
                    continue;
                }
                if ((s.kind(xk).bits & (kInt | kFloat | kByte | kBool)) != 0) return no("may be a number", k);
                if (objTypes[k] != 0 && objTypes[k] != t + 1) return no("of two types", k);
                objTypes[k] = static_cast<uint8_t>(t + 1);
                if (mayNull) nullable = static_cast<uint8_t>(nullable | (1 << k));
                continue;
            }
            const Value* g = paramClassValue(c);
            if (g == nullptr) return no("of a class not known", k);
            if ((flags & (1 << k)) != 0) {
                const Value& cv = constant(xk);
                if (cv.isNull() ? !mayNull : (cv.isLazy() || !cv.isObjType(ObjType::Instance) || asInstance(cv)->cls != asClass(*g))) return no("a constant of another class", k);
                continue;
            }
            if ((s.kind(xk).bits & (kInt | kFloat | kByte | kBool)) != 0) return no("may be a number", k);
            // (A value type's kept in the value itself, 0.9.50277: its number checked, ArgChecks::smalls; before, an object of the
            // class was asked for, which no such value is, and every call was the VM's. WW_SMALL_CALLS_VM=1: as before.)
            if (const ObjClass* const vc = asClass(*g); vc->isValue && vc->smallId != 0 && !smallCallsVm()) {
                if (checks.smalls[k] != 0 && checks.smalls[k] != vc->smallId) return no("of two classes", k);
                checks.smalls[k] = vc->smallId;
                if (mayNull) nullable = static_cast<uint8_t>(nullable | (1 << k));
                continue;
            }
            if (classes[k] != nullptr && classes[k] != g->as.obj) return no("of two classes", k);
            classes[k] = g->as.obj;
            if (mayNull) nullable = static_cast<uint8_t>(nullable | (1 << k));
            // (A value type's in a box or a frame's place, 0.9.50277: CallInfo::valueArgs. WW_VALUE_ARGS_VM=1: an instance asked for, as
            // before, which no such value is: every call the VM's.)
            static const bool valueArgsVm = std::getenv("WW_VALUE_ARGS_VM") != nullptr;
            if (asClass(*g)->isValue && !valueArgsVm) checks.values = static_cast<uint8_t>(checks.values | (1 << k));
        }
        return true;
    }
    void planTable(const State& s, const CallOps& ops, const Ins& x, int i, const ObjString* method, const std::vector<const ObjClass*>& met) {
        if (f.nativeContextSlot <= 0 || tableCallees(ops.argc, method, met, false) == 0) return;
        const int argc = ops.argc, flags = ops.flags;
        for (int back = 1; back <= 2 && i - back >= 0; back++) {
            if (back == 2 && prefixOfArgument(i)) break;
            const Op before = ins[static_cast<size_t>(i - back)].op;
            if (before == Op::WithTypes || (before == Op::WithDestinationAt && !(back == 1 && destAtSlot(s, i) >= 0)) ||
                (before == Op::WithFrameDestination && !(back == 1 && passDestOn() && afterFrameDestination(i))) || (before == Op::WithPlace && !(back == 1 && afterPlace(i))) ||
                (before == Op::WithRefResult && !(back == 1 && afterRefResult(i))))
                return;
        }
        std::vector<native::CallTableEntry> entries;
        uint16_t returned = 0;
        bool sameReturn = true;
        ArgChecks tableChecks;
        bool tableClassesSet = false;
        const FunctionProto* checksFrom = nullptr;  // (whose class parameters gave tableChecks: fillCallTable)
        for (const ObjClass* cls : met) {
            const Value* found = cls->callId != 0 ? cls->methods.find(method) : nullptr;
            if (found == nullptr || !found->isObjType(ObjType::Closure)) continue;
            ObjClosure* const closure = asClosure(*found);
            FunctionProto& p = *const_cast<FunctionProto*>(closure->proto);
            if (!p.nativeCallable || p.arity != argc || p.nativeContextSlot <= 0 || p.nativeCallDropped != 0 || p.nativePlaceCount != 0) continue;  // (one with places: not in a table, 0.9.50277)
            native::CallTableEntry e;
            bool fits = true;
            for (const auto& [slot, type] : p.nativeParamChecks) {
                if (slot < 1 || slot > argc) {
                    fits = false;
                    break;
                }
                if (type == kTypeNumber) {  // (not in a table, 0.9.50277: its check ncall's alone)
                    fits = false;
                    break;
                }
                const int k = slot - 1;
                const uint8_t kind = static_cast<uint8_t>(type == kTypeInt ? ValueKind::Int : type == kTypeFloat ? ValueKind::Float : ValueKind::Bool);
                if ((flags & (1 << k)) != 0 && static_cast<uint8_t>(constant(ops.x[k]).kind) != kind) fits = false;
                e.kinds[k] = (flags & (1 << k)) != 0 ? 0 : kind;
            }
            if (!fits) continue;
            // (The classes its arguments must be of, checked at the call for all the table's callees: those of the
            // first that has any; one asking others left out, its calls the VM's.)
            ArgChecks ownChecks;
            if (!classChecks(s, ops, x, p, ownChecks)) continue;
            if (!p.nativeClassParams.empty()) {
                if (!tableClassesSet) {
                    tableChecks = ownChecks;
                    tableClassesSet = true;
                    checksFrom = &p;
                } else if (!(ownChecks == tableChecks)) {
                    continue;
                }
            }
            e.id = cls->callId;
            e.closure = closure;
            e.code = &p.nativeCallCode;
            e.made = &p.nativeCallsMade;
            e.dropped = &p.nativeCallDropped;
            e.upvalues = closure->upvalues.data();
            e.context = p.nativeContextSlot;
            e.end = p.nativeContextSlot + kNativeContextSlots;
            const uint16_t k = returnedKind(p);
            if (!entries.empty() && k != returned) sameReturn = false;
            returned = k;
            entries.push_back(e);
        }
        if (entries.empty()) return;
        // (At least 64 places where classes met later are given theirs while the program runs: fillCallTable.)
        uint32_t size = tableFixed() ? 16 : 64;
        while (size < 4 * entries.size() && size < 4096) size *= 2;
        // Larger till each class has a place of its own (2026-12-06: toww's executeOp's `op.op.execute(this)`, JccOp's
        // number 419 and ArithRegOp's 483 the same place in 32, 64; one of them missed at every call, the SSA tier's
        // region was dropped after 256 misses and the first tier's behind it left at the call for every guest
        // instruction). Up to 4096 places (72 bytes each); past that, the first class at a place as before.
        // WW_TABLE_COLLIDES=1: as before.
        static const bool collides = std::getenv("WW_TABLE_COLLIDES") != nullptr;
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        auto clash = [&] {
            std::vector<bool> taken(size, false);
            for (const native::CallTableEntry& e : entries) {
                if (taken[e.id & (size - 1)]) return true;
                taken[e.id & (size - 1)] = true;
            }
            return false;
        };
        while (!collides && size < 4096 && clash()) size *= 2;
        if (traceCalls && clash()) std::fprintf(stderr, "table at %s %u: two classes at one place of %u\n", f.name.c_str(), x.at, size);
        auto* table = new native::CallTableEntry[size];  // (kept as long as the region's code is, as its CallInfo)
        for (const native::CallTableEntry& e : entries)
            if (table[e.id & (size - 1)].id == 0) table[e.id & (size - 1)] = e;
        native::CallInfo* const call = new native::CallInfo;
        call->missed = static_cast<uint64_t>(x.at) | (static_cast<uint64_t>(s.top) << 32) | (uint64_t{1} << 48) | (uint64_t{1} << native::kOutClassMiss);
        call->f = ops.f, call->s = ops.s, call->a = ops.a, call->argc = argc;
        call->flags = static_cast<uint8_t>(flags);
        for (int k = 0; k < argc; k++) call->x[k] = ops.x[k];
        tableChecks.into(*call);
        call->constants = f.constants.data();
        call->calleeAt = f.nativeContextSlot + kNativeContextSlots;
        call->left = static_cast<uint64_t>(ops.resume) | (static_cast<uint64_t>(ops.t) << 32) | (uint64_t{1} << native::kOutLeft);
        call->table = table;
        call->tableMask = size - 1;
        if (traceCalls) std::fprintf(stderr, "call planned: %s at %u through a table of %zu methods\n", f.name.c_str(), x.at, entries.size());
        if (tracedPlace(i)) std::fprintf(stderr, "plan %s %u: through a table of %zu\n", f.name.c_str(), x.at, entries.size());
        topsAfterCalls[i + 1] = ops.t;
        if (sameReturn && returned != 0) callResults[i] = returned;
        call->method = method;
        call->returned = sameReturn ? returned : 0;
        call->checksFrom = checksFrom;
        call->passesDest = afterFrameDestination(i);
        call->destSlot = static_cast<int16_t>(destAtSlot(s, i));
        if (afterRefResult(i) || afterPlace(i)) call->keptDest = &keptAsItIs;
        calls[i] = call;
    }
    // A call of `p` planned before it had code or a body (FunctionProto::nativeCalledEarly, 0.9.50277). WW_CALLED_EARLY_VM=1: not noted.
    static void noteCalledEarly(FunctionProto& p) {
        static const bool vm = std::getenv("WW_CALLED_EARLY_VM") != nullptr;
        if (vm || p.nativeBody != nullptr ||
            std::atomic_ref<void*>(p.nativeCallCode).load(std::memory_order_acquire) != nullptr)
            return;
        std::atomic_ref<uint8_t>(p.nativeCalledEarly).store(1, std::memory_order_relaxed);
    }
    // Whether each parameter of `p` past the `argc` given has a default of a constant (FunctionProto::nativeDefaults),
    // and that default.
    static bool defaultsCover(const FunctionProto& p, int argc) {
        for (int slot = argc + 1; slot <= p.arity; slot++)
            if (std::none_of(p.nativeDefaults.begin(), p.nativeDefaults.end(), [&](const auto& d) { return d.first == slot; })) return false;
        return true;
    }
    static Value defaultOf(const FunctionProto& p, int slot) {
        for (const auto& [at, v] : p.nativeDefaults)
            if (at == slot) return v;
        return Value::null();
    }
    void planFor(const State& s, const CallOps& ops, const Ins& x, int i, ObjClosure* closure, const ObjClass* cls) {
        if (f.nativeContextSlot <= 0) return;
        const int argc = ops.argc, flags = ops.flags;
        FunctionProto& p = *const_cast<FunctionProto*>(closure->proto);
        if (p.nativeCallDropped != 0) {  // (no callee's any more: the VM's call, as before part 6)
            if (std::getenv("WW_TRACE_CALLS") != nullptr) std::fprintf(stderr, "no call planned at %s %u: %s dropped\n", f.name.c_str(), x.at, p.name.c_str());
            return;
        }
        // A function not yet run (its run code not made: a loop's region made first, as the loop starts,
        // before its first call), or this region the one made first (it counts, the first tier's, which
        // leaves at each call): the call likely one a region made again will make itself. Weighed as the
        // region's work, and come back in after; no call made here.
        // (Fewer arguments than its parameters where each left out has a default of a constant, nativeDefaults: those put
        // in their places, 2026-12-04, toww's `ctx.opWidth()`.)
        const int n = argc < p.arity && defaultsCover(p, argc) ? p.arity : argc;
        // (Or one never called yet, 0.9.50277: its run code the one instruction Translate until then (untranslated), as likely as one with
        // none. GridPane.tracks's `GridPane.distributeDeficit(...)` for a cell spanning several columns, in a grid with none: an island in
        // its second loop, which kept the loop out of the function's region and so every call of tracks a way out of its callers.
        // WW_UNCALLED_AS_BEFORE=1: the VM's.)
        static const bool uncalledAsBefore = std::getenv("WW_UNCALLED_AS_BEFORE") != nullptr;
        const bool notRun = p.run.empty() || (!uncalledAsBefore && p.untranslated != nullptr);
        if (counting || (notRun && argc == p.arity)) {
            if (n == p.arity && (notRun || p.nativeCallable)) {
                likelyCalls.insert(i);
                topsAfterCalls[i + 1] = ops.t;
                if (const uint16_t k = returnedKind(p); k != 0) callResults[i] = k;
                if (const ObjClass* const made = returnedValue(p)) callValues[i] = made;  // (as planCall's, 0.9.50277)
                else if (constructPlanned != nullptr) callValues[i] = constructPlanned;   // (the object made, 0.9.50277)
            }
            static const bool traceLikely = std::getenv("WW_TRACE_CALLS") != nullptr;
            if (traceLikely)
                std::fprintf(stderr, "likely call at %s %u of %s: %s (argc %d arity %d run %d callable %d)\n", f.name.c_str(), x.at, p.name.c_str(),
                             likelyCalls.count(i) != 0 ? "weighed" : "not", argc, p.arity, p.run.empty() ? 0 : 1, p.nativeCallable ? 1 : 0);
            return;
        }
        if (!p.nativeCallable || n != p.arity || n > native::kNativeCallArgs || p.nativeContextSlot <= 0) {
            if (std::getenv("WW_TRACE_CALLS") != nullptr)
                std::fprintf(stderr, "no call planned at %s %u: %s callable %d argc %d arity %d context %d (head %d, calls %u, body %d)\n", f.name.c_str(), x.at,
                             p.name.c_str(), p.nativeCallable ? 1 : 0, argc, p.arity, p.nativeContextSlot,
                             p.nativeCallHead == UINT32_MAX ? -1 : static_cast<int>(p.nativeCallHead), p.nativeCalls, p.nativeBody != nullptr ? 1 : 0);
            return;
        }
        for (int back = 1; back <= 2 && i - back >= 0; back++) {
            if (back == 2 && prefixOfArgument(i)) break;
            const Op before = ins[static_cast<size_t>(i - back)].op;
            if (before == Op::WithTypes || (before == Op::WithDestinationAt && !(back == 1 && destAtSlot(s, i) >= 0)) ||
                (before == Op::WithFrameDestination && !(back == 1 && passDestOn() && afterFrameDestination(i))) || (before == Op::WithPlace && !(back == 1 && afterPlace(i))) ||
                (before == Op::WithRefResult && !(back == 1 && afterRefResult(i)))) {
                if (tracedPlace(i))
                    std::fprintf(stderr, "plan %s %u: not, %s before it (back %d, its place's slot %d, top there %d)\n", f.name.c_str(), x.at, opName(before), back,
                                 destAtSlot(s, i), s.top);
                return;
            }
        }
        // Each parameter's check, made by the step on its argument in its slot (as CHECK_LOCAL's quick
        // way would, the call the VM's where it fails); a constant's here.
        uint8_t kinds[native::kNativeCallArgs] = {};
        bool byteGiven = false;
        for (const auto& [slot, type] : p.nativeParamChecks) {
            if (slot < 1 || slot > n) return;
            const int k = slot - 1, xk = k < argc ? ops.x[k] : 0;
            // (Number, 0.9.50277: an int or a float, native::kKindNumber.)
            const bool number = type == kTypeNumber;
            const uint8_t kind = number ? native::kKindNumber : static_cast<uint8_t>(type == kTypeInt ? ValueKind::Int : type == kTypeFloat ? ValueKind::Float : ValueKind::Bool);
            if (k >= argc) {
                if (number ? !defaultOf(p, slot).isNumber() : static_cast<uint8_t>(defaultOf(p, slot).kind) != kind) return;
            } else if ((flags & (1 << k)) != 0) {
                const Value& cv = constant(xk);
                if (number ? !cv.isNumber() : static_cast<uint8_t>(cv.kind) != kind) return;
            } else {
                // (Known to be another kind: never made, rather than always missed.)
                // (In memory, or a copy of a slot's, of no kind known: checked at the call as one of none known, 2026-12-04:
                // toww's `vm.regs.readL(ctx.is32BitOp, reg)`, a field read.)
                const uint16_t bits = static_cast<uint16_t>(s.kind(xk).bits & ~(kEntry | kMem | kCopy));
                // (A byte the region knows given to an int, 0.9.50371: `Color(tint.red, ...)`; the call widens it, as one of no kind known.
                // WW_BYTE_TO_INT_VM=1: the VM's.)
                static const bool byteVm = std::getenv("WW_BYTE_TO_INT_VM") != nullptr;
                if (bits != 0 && bits != (type == kTypeInt ? kInt : type == kTypeFloat ? kFloat : kBool) && !(number && (bits == kInt || bits == kFloat)) &&
                    !(!byteVm && type == kTypeInt && bits == kByte)) {
                    if (std::getenv("WW_TRACE_CALLS") != nullptr)
                        std::fprintf(stderr, "no call planned at %s %u: %s argument %d of kind %x\n", f.name.c_str(), x.at, p.name.c_str(), slot, bits);
                    return;
                }
                byteGiven = byteGiven || bits == kByte;
                kinds[k] = kind;
            }
        }
        ArgChecks checks;
        if (!classChecks(s, ops, x, p, checks)) {
            if (std::getenv("WW_TRACE_CALLS") != nullptr) std::fprintf(stderr, "no call planned at %s %u: %s class checks\n", f.name.c_str(), x.at, p.name.c_str());
            return;
        }
        // (Made in the analysis, for worthIt, and again in the lowering, by what each knows; kept as long as
        // the region's code is, as its steps' constants are, a few made in the analysis besides.)
        native::CallInfo* const call = new native::CallInfo;
        checks.into(*call);
        call->closure = closure;
        call->cls = cls;
        call->valueClass = cls != nullptr && cls->isValue;
        call->smallId = call->valueClass ? cls->smallId : 0;
        call->byProto = plannedByProto;
        call->proto = closure->proto;
        call->code = &p.nativeCallCode;
        call->made = &p.nativeCallsMade;
        noteCalledEarly(p);
        call->dropped = &p.nativeCallDropped;
        call->missed = static_cast<uint64_t>(x.at) | (static_cast<uint64_t>(s.top) << 32) | (uint64_t{1} << 48) | (uint64_t{1} << native::kOutClassMiss);
        call->upvalues = closure->upvalues.data();
        call->f = ops.f, call->s = ops.s, call->a = ops.a, call->argc = n;
        call->flags = static_cast<uint8_t>(flags);
        for (int k = 0; k < argc; k++) call->x[k] = ops.x[k];
        for (int k = 0; k < n; k++) call->kinds[k] = kinds[k];
        call->constants = f.constants.data();
        if (n > argc) {
            // (Its own constants, kept as long as the call is: those of the caller's it gives, then each default.)
            auto* own = new std::vector<Value>;
            for (int k = 0; k < argc; k++)
                if ((flags & (1 << k)) != 0) {
                    call->x[k] = static_cast<uint8_t>(own->size());
                    own->push_back(constant(ops.x[k]));
                }
            for (int k = argc; k < n; k++) {
                call->x[k] = static_cast<uint8_t>(own->size());
                call->flags = static_cast<uint8_t>(call->flags | (1 << k));
                own->push_back(defaultOf(p, k + 1));
            }
            call->constants = own->data();
        }
        call->calleeAt = f.nativeContextSlot + kNativeContextSlots;
        call->calleeContext = p.nativeContextSlot;
        call->calleeEnd = p.nativeContextSlot + kNativeContextSlots;
        // Where the VM goes on in the caller once the callee has returned (R_CALL_RETURN): the
        // instruction after, its result left in slot S (A being S); else the call's slow way just
        // after it, which puts it in A and comes back.
        call->left = static_cast<uint64_t>(ops.resume) | (static_cast<uint64_t>(ops.t) << 32) | (uint64_t{1} << native::kOutLeft);
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        if (traceCalls) std::fprintf(stderr, "call planned: %s at %u calls %s\n", f.name.c_str(), x.at, p.name.c_str());
        if (tracedPlace(i))
            std::fprintf(stderr, "plan %s %u: calls %s%s%s%s%s (return global %d)\n", f.name.c_str(), x.at, p.name.c_str(), plannedByProto ? " (any of its prototype)" : "",
                         bodiesOn() && !(plannedByProto && !p.upvalues.empty()) && p.nativeBody != nullptr ? ", its body put in place" : "",
                         returnedValue(p) != nullptr ? ", gives a " : "", returnedValue(p) != nullptr ? returnedValue(p)->name->utf8().c_str() : "",
                         p.nativeReturnGlobal == UINT16_MAX ? -1 : static_cast<int>(p.nativeReturnGlobal));
        topsAfterCalls[i + 1] = u8(x, 2);  // (T: the result at S, below it, whatever A is)
        if (const uint16_t k = returnedKind(p); k != 0) callResults[i] = k;
        call->passesDest = afterFrameDestination(i);
        call->destSlot = static_cast<int16_t>(destAtSlot(s, i));
        call->placeCount = p.nativePlaceCount;  // (0.9.50277: given its places, RegionContext::placesNext)
        call->staticOf = staticPlanned;
        if (staticPlanned != nullptr) call->byProto = false;
        call->makes = constructPlanned;  // (0.9.50277: an object made, its initializer called on it)
        if (constructPlanned != nullptr) call->byProto = false;
        if (afterRefResult(i) || afterPlace(i)) call->keptDest = &keptAsItIs;
        // (A value it has just made, of one class: its fields read after as of that class, a guess. Of a chain, none.)
        if (const ObjClass* const made = returnedValue(p); made != nullptr && calls.count(i) == 0) callValues[i] = made;
        else if (constructPlanned != nullptr && calls.count(i) == 0) callValues[i] = constructPlanned;  // (the object it made, 0.9.50277)
        else callValues.erase(i);
        if (calls.count(i) != 0) chains[i].push_back(call);  // (another class of a method call: 7.3)
        else calls[i] = call;
        // Its body put in place (emitter plan part 7), where the callee's whole region was taken by the
        // SSA tier: the call's check, then the body, in place of the call.
        // (Not a static's, whose check inl does not make: 0.9.50277.)
        // (Nor one that makes an object, 0.9.50277: inl makes none.)
        // (Nor where a byte is given to an int, 0.9.50371: the call's frame holds it widened, the caller's slot does not.)
        if (staticPlanned == nullptr && constructPlanned == nullptr && !byteGiven) bodyOf(p, call);
    }
    // A callee's body, kept for the call (emitter plan part 7); where it has neither that nor code of its own yet (its
    // build asked for after this one's, 2026-12-03, toww's executeOp and its getter `isFallthroughBlocked`, a body
    // alone: each call the VM's), this whole function noted as waiting, made again once its body is described.
    void bodyOf(FunctionProto& p, native::CallInfo* call) {
        // (Of a function called as any of its prototype, CallInfo::byProto, only one that captures nothing: the body
        // put in place reads no captured cells, which would be the very function's.)
        // (Nor an extension function's a place's cache held: a later extension may come before it, which drops it, and the
        // call's check is then a miss; a body put in place would run on.)
        if (!bodiesOn() || (call->byProto && !p.upvalues.empty()) || p.nativeCachedExtension != 0) return;
        std::lock_guard<std::mutex> hold(bodyLock);
        if (p.nativeBody != nullptr) {
            bodies[call] = p.nativeBody;
        } else if (function && &p != &f && std::atomic_ref<void*>(p.nativeCallCode).load(std::memory_order_acquire) == nullptr) {
            FunctionProto* const self = const_cast<FunctionProto*>(&f);
            if (std::find(p.nativeBodyWaiters.begin(), p.nativeBodyWaiters.end(), self) == p.nativeBodyWaiters.end()) p.nativeBodyWaiters.push_back(self);
        }
    }
    // A property read whose object's class has a getter of that name (2026-12-03, toww's `op.kind` and `flags.value`,
    // called by the VM each time, each a way out of the caller's native code): a call of the getter planned as a
    // method's of no arguments is (part 6), R_GET_PROP's A, B, T and S as R_INVOKE's A, F, T and S, its result left in
    // S, which must be A: a getter that leaves for the VM returns there, and the VM goes on just after (its slow way
    // would call the getter again).
    void planGetter(const State& s, const Ins& x, int i, const ObjClass* cls, const ObjString* name) {
        planGetterAt(s, x, i, cls, name, u8(x, 1), u8(x, 0), u8(x, 3), u8(x, 2), 10);
    }
    // The same of any form: the object in slot `b`, the result left in `sr` (which must be `a`), `t` the top after it,
    // the VM going on `size` bytes past the instruction's operands. (2026-12-07: a stack-form GET_PROP's too, its object
    // and result the top's, four bytes: toww's `regs.flags.interruptEnable` in an `and` chain.)
    void planGetterAt(const State& s, const Ins& x, int i, const ObjClass* cls, const ObjString* name, int b, int a, int sr, int t, uint32_t size) {
        static const bool on = [] {  // (WW_NATIVE_GETTERS=0: none)
            const char* asked = std::getenv("WW_NATIVE_GETTERS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        if (!on || cls == nullptr || name == nullptr || f.nativeContextSlot <= 0 || a != sr) return;
        // (A name some class keeps from some code (restricted, `kind` private in another class): open here where the
        // class itself keeps nothing of a name hashed alike, as the VM's CHECK_ACCESS finds; the call made for this class
        // alone. Else the VM's, which may refuse.)
        if ((name->restricted & 1) != 0 && ((cls->accessBits >> (name->hash() & 63)) & 1) != 0) return;
        const Value* found = cls->getters.find(name);
        if (found == nullptr || !found->isObjType(ObjType::Closure)) return;
        ObjClosure* const closure = asClosure(*found);
        FunctionProto& p = *const_cast<FunctionProto*>(closure->proto);
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        if (p.nativeCallDropped != 0 || p.arity != 0) return;
        if (counting || p.run.empty()) {
            if (p.run.empty() || p.nativeCallable) {
                likelyCalls.insert(i);
                topsAfterCalls[i + 1] = t;
                if (const uint16_t k = returnedKind(p); k != 0) callResults[i] = k;
            }
            if (traceCalls) std::fprintf(stderr, "likely getter call at %s %u of %s: %s\n", f.name.c_str(), x.at, p.name.c_str(), likelyCalls.count(i) != 0 ? "weighed" : "not");
            return;
        }
        if (!p.nativeCallable || p.nativeContextSlot <= 0 || !p.nativeParamChecks.empty() || !p.nativeClassParams.empty()) return;
        native::CallInfo* const call = new native::CallInfo;
        call->closure = closure;
        call->cls = cls;
        call->valueClass = cls->isValue;  // (a value's getter, 0.9.50371: `color.argb`)
        call->smallId = call->valueClass ? cls->smallId : 0;
        call->code = &p.nativeCallCode;
        call->made = &p.nativeCallsMade;
        noteCalledEarly(p);
        call->dropped = &p.nativeCallDropped;
        call->missed = static_cast<uint64_t>(x.at) | (static_cast<uint64_t>(s.top) << 32) | (uint64_t{1} << 48) | (uint64_t{1} << native::kOutClassMiss);
        call->upvalues = closure->upvalues.data();
        call->f = b, call->s = sr, call->a = a, call->argc = 0;
        call->flags = 0;
        call->constants = f.constants.data();
        call->calleeAt = f.nativeContextSlot + kNativeContextSlots;
        call->calleeContext = p.nativeContextSlot;
        call->calleeEnd = p.nativeContextSlot + kNativeContextSlots;
        // (R_GET_PROP: A, B, T, S, its cache, its slow way: ten bytes; GET_PROP: its name and cache, four. On just after it.)
        call->left = static_cast<uint64_t>(static_cast<uint32_t>(x.o - f.run.data()) + size) | (static_cast<uint64_t>(t) << 32) |
                     (uint64_t{1} << native::kOutLeft);
        if (traceCalls) std::fprintf(stderr, "getter call planned: %s at %u calls %s of %s%s\n", f.name.c_str(), x.at, p.name.c_str(), cls->name->utf8().c_str(), calls.count(i) != 0 ? " (chained)" : "");
        topsAfterCalls[i + 1] = t;
        // (Of each class the same kind, or none known: callResults.)
        if (const uint16_t k = returnedKind(p); k != 0 && (calls.count(i) == 0 || callResults.count(i) != 0)) {
            if (calls.count(i) != 0 && callResults.at(i) != k) callResults.erase(i);
            else callResults[i] = k;
        } else {
            callResults.erase(i);
        }
        if (calls.count(i) != 0) chains[i].push_back(call);  // (another class's getter: 7.3)
        else calls[i] = call;
        bodyOf(p, call);
    }
    // A property write whose object's class has a setter of that name (2026-12-04, toww's `flags.aux = ...`, called by the
    // VM each time, a way out of the caller's native code), as planGetter's read: a call of the setter planned as a method's
    // of one argument, R_SET_PROP_SS's B the object and C the value, its result (the setter's) left in S. Only where A and S
    // are past the top after it (T), which nothing reads: the VM's instruction would also have put C in A.
    void planSetter(const State& s, const Ins& x, int i, const ObjClass* cls, const ObjString* name) {
        static const bool on = [] {  // (WW_NATIVE_SETTERS=0: none)
            const char* asked = std::getenv("WW_NATIVE_SETTERS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        const int a = u8(x, 0), value = u8(x, 2), t = u8(x, 3), at = u8(x, 4);
        if (!on || cls == nullptr || name == nullptr || f.nativeContextSlot <= 0 || x.op != Op::RSetPropSS || a < t || at < t) return;
        if ((name->restricted & 1) != 0 && ((cls->accessBits >> (name->hash() & 63)) & 1) != 0) return;
        const Value* found = cls->setters.find(name);
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        if (traceCalls)
            std::fprintf(stderr, "setter at %s %u of %s.%s: %s\n", f.name.c_str(), x.at, cls->name->utf8().c_str(), name->utf8().c_str(),
                         found == nullptr ? "none" : found->isObjType(ObjType::Closure) ? asClosure(*found)->proto->name.c_str() : "not a function");
        if (found == nullptr || !found->isObjType(ObjType::Closure)) return;
        ObjClosure* const closure = asClosure(*found);
        FunctionProto& p = *const_cast<FunctionProto*>(closure->proto);
        if (p.nativeCallDropped != 0 || p.arity != 1) {
            if (traceCalls) std::fprintf(stderr, "no setter call: dropped %d arity %d\n", p.nativeCallDropped, p.arity);
            return;
        }
        if (counting || p.run.empty()) {
            if (p.run.empty() || p.nativeCallable) {
                likelyCalls.insert(i);
                topsAfterCalls[i + 1] = t;
            }
            if (traceCalls) std::fprintf(stderr, "likely setter call at %s %u of %s: %s\n", f.name.c_str(), x.at, p.name.c_str(), likelyCalls.count(i) != 0 ? "weighed" : "not");
            return;
        }
        if (!p.nativeCallable || p.nativeContextSlot <= 0 || !p.nativeClassParams.empty()) {
            if (traceCalls)
                std::fprintf(stderr, "no setter call: callable %d context %d class params %zu\n", p.nativeCallable ? 1 : 0, p.nativeContextSlot, p.nativeClassParams.size());
            return;
        }
        // (Its parameter's check, as planFor's: made by the step on the value in its slot.)
        uint8_t kind = 0;
        for (const auto& [slot, type] : p.nativeParamChecks) {
            if (slot != 1) return;
            const bool number = type == kTypeNumber;  // (an int or a float, 0.9.50277)
            kind = number ? native::kKindNumber : static_cast<uint8_t>(type == kTypeInt ? ValueKind::Int : type == kTypeFloat ? ValueKind::Float : ValueKind::Bool);
            const uint16_t bits = static_cast<uint16_t>(s.kind(value).bits & ~(kEntry | kMem | kCopy));
            if (bits != 0 && bits != (type == kTypeInt ? kInt : type == kTypeFloat ? kFloat : kBool) && !(number && (bits == kInt || bits == kFloat))) return;
        }
        native::CallInfo* const call = new native::CallInfo;
        call->closure = closure;
        call->cls = cls;
        call->proto = closure->proto;
        call->code = &p.nativeCallCode;
        call->made = &p.nativeCallsMade;
        noteCalledEarly(p);
        call->dropped = &p.nativeCallDropped;
        call->missed = static_cast<uint64_t>(x.at) | (static_cast<uint64_t>(s.top) << 32) | (uint64_t{1} << 48) | (uint64_t{1} << native::kOutClassMiss);
        call->upvalues = closure->upvalues.data();
        call->f = u8(x, 1), call->s = at, call->a = at, call->argc = 1;
        call->dropsResult = std::getenv("WW_SETTER_RESULT_KEPT") == nullptr;  // (WW_SETTER_RESULT_KEPT=1: as before)
        call->flags = 0;
        call->x[0] = static_cast<uint8_t>(value);
        call->kinds[0] = kind;
        call->constants = f.constants.data();
        call->calleeAt = f.nativeContextSlot + kNativeContextSlots;
        call->calleeContext = p.nativeContextSlot;
        call->calleeEnd = p.nativeContextSlot + kNativeContextSlots;
        // (R_SET_PROP_SS: A, B, C, T, S, its cache, its slow way: eleven bytes; on just after it.)
        call->left = static_cast<uint64_t>(static_cast<uint32_t>(x.o - f.run.data()) + 11u) | (static_cast<uint64_t>(t) << 32) |
                     (uint64_t{1} << native::kOutLeft);
        if (traceCalls) std::fprintf(stderr, "setter call planned: %s at %u calls %s of %s%s\n", f.name.c_str(), x.at, p.name.c_str(), cls->name->utf8().c_str(), calls.count(i) != 0 ? " (chained)" : "");
        topsAfterCalls[i + 1] = t;
        callResults.erase(i);
        if (calls.count(i) != 0) chains[i].push_back(call);  // (another class's setter: 7.3)
        else calls[i] = call;
        bodyOf(p, call);
    }
    const ObjClass* madeValue(const State& s, int callee, int argc, int i) const {
        const Value* v = knownValue(s, callee);
        if (v == nullptr || !v->isObjType(ObjType::Class)) return nullptr;
        const ObjClass* const cls = asClass(*v);
        if (!cls->isValue || !cls->madeFromHeader || cls->staticInit != nullptr || cls->fieldTypesMaker != nullptr || cls->smallId == 0 ||
            cls->components.size() != static_cast<size_t>(argc))
            return nullptr;
        const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
        if (layout == nullptr || layout->size > 8) return nullptr;
        if (!smallOfInt(cls, layout, argc))
            for (int k = 0; k < argc; k++) {
                const ValueField* field = headerFieldOf(cls, layout, k);
                if (field == nullptr || field->kind != ValueField::Narrow || field->narrow != Narrow::Byte) return nullptr;
            }
        for (int back = 1; back <= 2 && i - back >= 0; back++)
            if (ins[static_cast<size_t>(i - back)].op == Op::WithTypes) return nullptr;
        return cls;
    }
    // Whether a small value type is one int, its 8 bytes the value's own (2026-12-07: `Rgba(argb)` of
    // bench/colors_values.ww, made at each pixel's blend), made from it as a byte-field one is from its
    // bytes (mksm, addsm), unless WW_SMALL_INT_VM=1.
    bool smallOfInt(const ObjClass* cls, const ValueLayout* layout, int argc) const {
        static const bool vm = std::getenv("WW_SMALL_INT_VM") != nullptr;
        if (vm || argc != 1 || layout == nullptr || layout->size != 8) return false;
        const ValueField* field = headerFieldOf(cls, layout, 0);
        return field != nullptr && field->kind == ValueField::Int && field->offset == 0;
    }
    // The class an RCall at `i` makes a value of in a box from its header alone (2026-11-15:
    // `Rect(x, y, w, h)`), where slot `callee` holds it as the region is made: a value type kept
    // in a box (no Small one), made from its header, each of its fields an int, a float or a
    // byte, of no type given before and with no other place for it given (WithTypes or
    // WithDestinationAt since the call before, which the VM keeps for the call that follows:
    // made here, it would be left for the next). Where WithPlace gave it a variable's place
    // (`place`, its number), one kept in the value itself too, made there. Null for anything else.
    const ObjClass* boxedValue(const State& s, int callee, int argc, int i, int& place) const {
        const Value* v = knownValue(s, callee);
        return v != nullptr && v->isObjType(ObjType::Class) ? boxedClass(asClass(*v), argc, i, place) : (place = -1, nullptr);
    }
    // Whether what the call at `i` gives is written to a field next: SWAP, POP (the place dropped), the object pushed, SWAP, R_SET_PROP_SS.
    bool fieldStoredAfter(int i) const {
        static const bool vm = std::getenv("WW_DEST_BOX_VM") != nullptr;
        const auto op = [&](int k) { return static_cast<size_t>(i + k) < ins.size() ? ins[static_cast<size_t>(i + k)].op : Op::Count_; };
        // (Or the object pushed before the field's destination was asked for, 0.9.50277: GridPane.place's `comp.bounds = Rect(...)`, SWAP,
        // POP, R_SET_PROP_SS, the VM's, its region left there at every call. WW_DEST_BOX_PUSHED_VM=1: the VM's, as before.)
        static const bool pushedVm = std::getenv("WW_DEST_BOX_PUSHED_VM") != nullptr;
        if (!vm && !pushedVm && op(1) == Op::Swap && op(2) == Op::Pop && op(3) == Op::RSetPropSS) return true;
        return !vm && op(1) == Op::Swap && op(2) == Op::Pop && (op(3) == Op::GetLocal || op(3) == Op::MoveS) && op(4) == Op::Swap && op(5) == Op::RSetPropSS;
    }
    // WW_WIDE_VALUES_VM=1: a value of more than eight bytes read from a list, set into one or given to a variable, the VM's as before.
    static bool wideValuesVm() {
        static const bool vm = std::getenv("WW_WIDE_VALUES_VM") != nullptr;
        return vm;
    }
    // Whether what the call at `i` gives is an item set next (`items[i] = V3(..)`, 0.9.50381): SWAP, POP (the item's place dropped), SET_INDEX, POP.
    bool itemStoredAfter(int i) const {
        const auto op = [&](int k) { return static_cast<size_t>(i + k) < ins.size() ? ins[static_cast<size_t>(i + k)].op : Op::Count_; };
        return !wideValuesVm() && op(1) == Op::Swap && op(2) == Op::Pop && op(3) == Op::SetIndex && op(4) == Op::Pop;
    }
    // Whether the value a SET_INDEX at `i` sets is one the region made in a box or read from a list itself, not what a call gave:
    // the instruction before it (past SWAP, POP) made it.
    bool itemMadeBefore(int i) const {
        int k = i - 1;
        if (k >= 1 && ins[static_cast<size_t>(k)].op == Op::Pop && ins[static_cast<size_t>(k) - 1].op == Op::Swap) k -= 2;
        if (k < 0) return false;
        return !isCall(ins[static_cast<size_t>(k)].op) || wideMade.count(k) != 0;
    }
    const ObjClass* boxedClass(const ObjClass* cls, int argc, int i, int& place) const {
        place = -1;
        for (int back = i - 1; back >= 0 && back >= i - 64; back--) {
            const Op o = ins[static_cast<size_t>(back)].op;
            // (A WITH_DESTINATION_AT right before, the field it gives written by the R_SET_PROP after (SWAP, POP, the object, SWAP):
            // made in a box, which that copies in, 0.9.50277: Component.layout's `bounds = Rect(0, 0, width, height)`, the VM's, its
            // region left there at every call from native code. WW_DEST_BOX_VM=1: the VM's, as before.)
            if (o == Op::WithDestinationAt && back == i - 1 && (fieldStoredAfter(i) || itemStoredAfter(i))) break;
            if (o == Op::WithTypes || o == Op::WithDestinationAt) return nullptr;
            if (o == Op::WithPlace) {
                place = u8(ins[static_cast<size_t>(back)], 0);
                break;
            }
            if (isCall(o)) break;
        }
        if (!cls->isValue || !cls->madeFromHeader || cls->staticInit != nullptr || cls->fieldTypesMaker != nullptr || (cls->smallId != 0 && place < 0) ||
            cls->isAbstract || cls->isInterface || cls->enumSealed || cls->components.size() != static_cast<size_t>(argc) || argc == 0)
            return nullptr;
        const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
        if (layout == nullptr || (place >= 0 && layout->size > ObjPlace::kBytes)) return nullptr;
        for (int k = 0; k < argc; k++) {
            const ValueField* field = headerFieldOf(cls, layout, k);
            if (field == nullptr || !(field->kind == ValueField::Int || field->kind == ValueField::Float ||
                                      byteOrFloat32(*field) ||
                                      (field->kind == ValueField::Nested && !nestedValuesVm())))  // (0.9.50277: dstv)
                return nullptr;
        }
        return cls;
    }
    // The class an ADD_NEW of `argc` parts adds a value of at the end of a list where it is not small (addroom, 2026-12-07):
    // a value type in slot `callee` as the region is made, made from its header, each field an int, a float or a byte,
    // as boxedClass asks; null for anything else (and with WW_ADD_NEW_SMALL_ONLY=1).
    const ObjClass* addedValue(const State& s, int callee, int argc) const {
        static const bool smallOnly = std::getenv("WW_ADD_NEW_SMALL_ONLY") != nullptr;
        const Value* const v = smallOnly ? nullptr : knownValue(s, callee);
        if (v == nullptr || !v->isObjType(ObjType::Class)) return nullptr;
        const ObjClass* const cls = asClass(*v);
        if (!cls->isValue || !cls->madeFromHeader || cls->staticInit != nullptr || cls->fieldTypesMaker != nullptr || cls->isAbstract || cls->isInterface ||
            cls->enumSealed || cls->components.size() != static_cast<size_t>(argc) || argc == 0)
            return nullptr;
        const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
        if (layout == nullptr) return nullptr;
        for (int k = 0; k < argc; k++) {
            const ValueField* field = headerFieldOf(cls, layout, k);
            if (field == nullptr || !(field->kind == ValueField::Int || field->kind == ValueField::Float ||
                                      byteOrFloat32(*field)))
                return nullptr;
        }
        return cls;
    }
    // How an RCall at `i` of the class in slot `callee` makes an object where the region makes it itself
    // (emitter plan part 8): its initializer planned (ObjClass::initPlanned), given every argument, each an int
    // or a float kept as its payload alone, nothing kept for the call from the instructions before. Null
    // for any other; `later` where only an object of the class has to be made first (its fields laid out).
    const native::ObjectPlan* objectMade(const State& s, int callee, int argc, int i, bool& later) const {
        later = false;
        static const bool on = [] {
            const char* asked = std::getenv("WW_OBJECTS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        const Value* v = on ? knownValue(s, callee) : nullptr;
        // (A function's whole region, made at a return, where the call made its object into the very slot the class was in: the class
        // the object there is of, 0.9.50277, a guess the code checks (objcls) as it does any. A function that makes a typed list first,
        // `Layout([gap], e, gap, gap * 2)`, its region starting past TYPE_COLLECTION, saw the object and made none.
        // WW_MADE_CLASS_VM=1: none, as before.)
        static const bool madeClassVm = std::getenv("WW_MADE_CLASS_VM") != nullptr;
        const ObjClass* guessed = nullptr;
        if (on && !madeClassVm && (v == nullptr || !v->isObjType(ObjType::Class)) && ins[static_cast<size_t>(i)].op == Op::RCall &&
            u8(ins[static_cast<size_t>(i)], 0) == callee)
            if (const Value* const made = frameAt(callee); made != nullptr && made->isObjType(ObjType::Instance)) guessed = asInstance(*made)->cls;
        if (guessed == nullptr && (v == nullptr || !v->isObjType(ObjType::Class))) return nullptr;
        const ObjClass* const cls = guessed != nullptr ? guessed : asClass(*v);
        static const bool traced = std::getenv("WW_TRACE_OBJECTS") != nullptr;
        if (traced)
            std::fprintf(stderr, "making %s at %s %u:%s%s%s%s%s%s%s argc %d\n", cls->name->utf8().c_str(), f.name.c_str(), ins[static_cast<size_t>(i)].at, cls->isValue ? " a value" : "",
                         cls->initPlanned ? " planned" : " not planned", cls->anyRequired ? " required" : "", cls->fieldInits.size() > 1 ? " inherited fields" : "",
                         cls->fieldInits.size() == 1 && !cls->fieldsPlanned ? " fields not planned" : "", cls->fieldsLaid.load() ? "" : " not laid", cls->enumSealed ? " enum" : "", argc);
        if (cls->isValue || !cls->initPlanned || cls->init == nullptr || cls->staticInit != nullptr || cls->isAbstract || cls->isInterface || cls->enumSealed ||
            cls->nextEntry != nullptr || cls->init->proto->arity != argc || !(cls->fieldInits.empty() || cls->fieldsPlanned))
            return nullptr;
        for (int back = i - 1; back >= 0 && back >= i - 64; back--) {
            const Op o = ins[static_cast<size_t>(back)].op;
            if (o == Op::WithTypes || o == Op::WithDestinationAt || o == Op::WithPlace || o == Op::WithFrameDestination) return nullptr;
            if (isCall(o)) break;
        }
        if (!cls->fieldsLaid.load(std::memory_order_acquire) || !cls->inlineLaid.load(std::memory_order_acquire)) {
            later = true;
            return nullptr;
        }
        // (One with values of value types kept inside it, 0.9.50277: each given by an argument, boxiv. WW_INLINE_MAKING_VM=1: the VM's.)
        static const bool inlineVm = std::getenv("WW_INLINE_MAKING_VM") != nullptr;
        if (!cls->inlineFields.empty() && inlineVm) return nullptr;
        auto plan = std::make_unique<native::ObjectPlan>();
        plan->cls = cls;
        plan->shape = cls->shape;
        int cells = 0;
        auto give = [&](const ObjClass::PlannedField& planned) {
            if (planned.field >= cls->declared.size()) return false;
            const FieldDecl& d = cls->declared[planned.field];
            const bool payload = d.payload != FieldDecl::NoPayload;
            if (payload && d.tracked) plan->present.push_back(d.payloadBit);
            const uint32_t at = static_cast<uint32_t>(sizeof(ObjInstance) + static_cast<size_t>(payload ? d.payloadOffset : 0));
            if (planned.argument > 0 && !payload && d.inlineOffset >= 0) {
                const ObjClass::InlineField* const inl = cls->inlineFieldAt(static_cast<uint32_t>(d.inlineOffset));
                if (inl == nullptr || inl->cls == nullptr || d.slot < 0 || cells >= native::kRegionKeptMaking) return false;
                const ObjClass* checkedClass = planned.checkedClass;
                if (planned.checkedType != 0 && checkedClass == nullptr)
                    if (const Value* const g = globalSeen(planned.checkedGlobal); g != nullptr && g->isObjType(ObjType::Class)) checkedClass = asClass(*g);
                if (planned.checkedType != 0 && checkedClass != inl->cls) return false;
                native::ObjectPlan::Argument given;
                given.argument = planned.argument - 1;
                given.offset = static_cast<uint32_t>(sizeof(ObjInstance) + cls->payloadBytes + static_cast<size_t>(d.slot) * sizeof(Value));
                given.declared = &d;
                given.inlined = inl;
                given.checkType = planned.checkedType;
                given.checkClass = checkedClass;
                given.cell = cells++;
                plan->arguments.push_back(given);
                return true;
            }
            if (planned.checkedType != 0) {
                // (Checked first by CHECK_PARAM: the VM's, but where that is the field's own type, 0.9.50277, `Sizes(val min : Dimension, ...)` of
                // bench/layout_classes.ww, an object given objects: fitsv's check of the field's type is the same one, and a value it refuses a
                // miss, the VM's call then throwing as before. Before, the VM's: each leaf's `return Sizes(...)` a way out. WW_CHECKED_ARGS_VM=1.)
                static const bool checkedVm = std::getenv("WW_CHECKED_ARGS_VM") != nullptr;
                const ObjClass* checkedClass = planned.checkedClass;
                if (checkedClass == nullptr)
                    if (const Value* const g = globalSeen(planned.checkedGlobal); g != nullptr && g->isObjType(ObjType::Class)) checkedClass = asClass(*g);
                if (checkedVm || planned.argument <= 0 || payload || planned.checkedType != d.type || checkedClass == nullptr || checkedClass != d.typeClass)
                    return false;
            }
            if (planned.argument > 0) {
                native::ObjectPlan::Argument given;
                given.argument = planned.argument - 1;
                given.offset = at;
                given.isFloat = d.payload == FieldDecl::FloatPayload;
                if (!payload) {
                    if (d.slot < 0 || d.inlineOffset >= 0 || cells >= native::kRegionKeptMaking) return false;
                    given.offset = static_cast<uint32_t>(sizeof(ObjInstance) + cls->payloadBytes + static_cast<size_t>(d.slot) * sizeof(Value));
                    given.declared = &d;
                    const uint8_t type = static_cast<uint8_t>(d.type & kTypeMask);
                    given.quick = d.type == 0 ? 1 : type == kTypeString ? ((d.type & kTypeNullable) != 0 ? 3 : 2) : 0;
                    given.cell = cells++;
                } else if (d.payload != FieldDecl::IntPayload && d.payload != FieldDecl::FloatPayload) {
                    return false;
                }
                plan->arguments.push_back(given);
                return true;
            }
            native::ObjectPlan::Constant c;
            c.payload = payload;
            if (payload) {
                if (d.payload == FieldDecl::NarrowPayload || static_cast<uint8_t>(planned.constant.kind) != d.payloadValueKind()) return false;
                c.offset = at;
                c.number = d.payload == FieldDecl::IntPayload || d.payload == FieldDecl::FloatPayload;
                c.isFloat = d.payload == FieldDecl::FloatPayload;
                const int64_t bits = planned.constant.kind == ValueKind::Bool ? (planned.constant.as.b ? 1 : 0) : planned.constant.as.i;
                std::memcpy(c.words, &bits, 8);
            } else {
                // (A null where the field may be, or any constant of a field with no type.)
                if (d.slot < 0 || d.inlineOffset >= 0 || !(d.type == 0 || (planned.constant.isNull() && (d.type & kTypeNullable) != 0))) return false;
                c.offset = static_cast<uint32_t>(sizeof(ObjInstance) + cls->payloadBytes + static_cast<size_t>(d.slot) * sizeof(Value));
                std::memcpy(static_cast<void*>(c.words), static_cast<const void*>(&planned.constant), sizeof(Value));
            }
            plan->constants.push_back(c);
            return true;
        };
        if (!cls->fieldInits.empty())
            for (const ObjClass::PlannedField& planned : cls->fieldsPlan)
                if (!give(planned)) return nullptr;
        for (const ObjClass::PlannedField& planned : cls->initPlan)
            if (!give(planned)) return nullptr;
        readyObject(*plan, cls);
        return plan.release();  // (kept as the region's code is, as a call's CallInfo)
    }
    // A plan's object made in the code (emitter plan part 11, mkobjq): its block as the VM's maker (newInstance,
    // objectForRegion) leaves it, made here once by the class's own constructor outside the heap (never collected,
    // never freed: kept as the plan is), its constants and their bits written; where its block is one of the pools'
    // (objectMemory::kLargest). WW_QUICK_OBJECTS=0: none.
    static void readyObject(native::ObjectPlan& plan, const ObjClass* cls) {
        static const bool on = [] {
            const char* asked = std::getenv("WW_QUICK_OBJECTS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        if (!on || cls->slotCount > 4096 || !cls->inlineFields.empty()) return;  // (0.9.50277: one with values kept inside it made by the VM's maker)
        const uint32_t count = cls->slotCount, payload = cls->payloadBytes;
        const size_t bytes = sizeof(ObjInstance) + static_cast<size_t>(count) * sizeof(Value) + payload;
        if (bytes + 16 > objectMemory::kLargest) return;
        std::vector<uint64_t> words(((bytes + 16 + 15) / 16) * 2, 0);
        uint8_t* const raw = reinterpret_cast<uint8_t*>(words.data());
        std::memcpy(raw, &bytes, sizeof bytes);  // (as takeSized keeps it, in front of the object)
        ObjInstance* const made = ::new (raw + 16) ObjInstance(const_cast<ObjClass*>(cls), count, 0, false, 0, false, payload);
        uint8_t* const at = reinterpret_cast<uint8_t*>(made);
        for (const native::ObjectPlan::Constant& c : plan.constants) std::memcpy(at + c.offset, c.words, c.payload ? 8 : 16);
        for (const uint16_t bit : plan.present) made->payloadData()[bit / 8] |= static_cast<uint8_t>(1u << (bit % 8));
        made->next = nullptr;
        made->core = 0;
        plan.ready = std::move(words);
        plan.counted = static_cast<uint32_t>(bytes);
        plan.shapeAt = &cls->shape;
        plan.nextAt = static_cast<uint16_t>(reinterpret_cast<uint8_t*>(&made->next) - at);
        plan.coreAt = static_cast<uint16_t>(reinterpret_cast<uint8_t*>(&made->core) - at);
    }
    // The RCalls made in a variable's place, each with that place's number: the SetPlace after
    // one only holds what it made (Ctx::step's SetPlace).
    struct MadeInPlace {
        int place;
        const ObjClass* cls;
        int slot;  // where the Ref to it is
    };
    mutable std::map<int, MadeInPlace> madeInPlace;
    // The GetIndexRefs of the region (iref): the list's slot, for the SetPlace after one
    // (setplaceref, 2026-11-16).
    mutable std::map<int, int> refInto;
    std::set<int> wideMade;  // the calls whose value the region made in a box itself (itemMadeBefore)
    // The GET_PROPs and GET_OWNs of a value kept inside a value, read as a Ref to it (refsub) for the SET_PLACE right after, which
    // copies it (setplacev), 0.9.50277.
    mutable std::set<int> refSubPlaced;
    // The field of a value type's header's component `k`: the field of its name.
    static const ValueField* headerFieldOf(const ObjClass* cls, const ValueLayout* layout, int k) {
        if (layout == nullptr || k < 0 || static_cast<size_t>(k) >= cls->components.size()) return nullptr;
        const ObjString* const name = cls->components[static_cast<size_t>(k)];
        for (const ValueField& field : layout->fields)
            if (field.name == name || (field.name != nullptr && name != nullptr && field.name->utf8() == name->utf8())) return &field;
        return nullptr;
    }
    // Whether the region makes a closure, which may hold slots of the frame open.
    // Whether the region gives the VM objects to look in for a bare name first (ImplicitFirst,
    // a block run on another object), which its class alone does not say.
    bool hasImplicitFirst() const {
        for (const Ins& x : ins)
            if (x.op == Op::ImplicitFirst) return true;
        return false;
    }
    bool makesClosures() const {
        for (const Ins& x : ins)
            if (x.op == Op::Closure) return true;
        return false;
    }
    // Whether the frame's iterator in slot `itSlot` goes through a list of a value type's items.
    bool iteratesItems(int itSlot) const {
        const Value* v = frameAt(itSlot);
        if (v == nullptr || !v->isObjType(ObjType::Iterator)) return false;
        const NativeSeen::List* l = listOf(sourceOf(*v));
        return l != nullptr && l->store == ListStore::Items;
    }
    // The value type of the items of the list the frame holds in slot `listSlot`, where it holds a
    // list of a value type's items; null for anything else.
    const ObjClass* itemsClass(const State& s, int listSlot) const {
        if (const Fact* known = factOf(s, listSlot); known != nullptr && known->items != nullptr) return known->items;
        // (A copy of a slot as entered, GET_LOCAL's: that slot's list, as valueSeen takes it, 0.9.50277: GridPane.numCols's inlined
        // `cells.maxOfOrNull { ... }`, whose whole region is made at a return, where the copy's own slot holds another value by then,
        // its `cells[0]` the VM's at every call, and numCols dropped as a callee. WW_COPIED_ITEMS_VM=1: as before.)
        static const bool copiedVm = std::getenv("WW_COPIED_ITEMS_VM") != nullptr;
        if (const int from = copiedVm ? -1 : copiedFrom(s, listSlot); from >= 0)
            if (const NativeSeen::List* l = listOf(frameAt(from)); l != nullptr && l->store == ListStore::Items && l->itemClass != nullptr) return l->itemClass;
        // (Or what the region knows the slot holds, a global's list read into it, 0.9.50277: colors_values's `pixels[i] = pixels[i].blend(...)`, its
        // PLACE_INDEX the VM's, so the loop had no region and every blend call was the VM's. WW_KNOWN_ITEMS_VM=1: as before.)
        static const bool knownVm = std::getenv("WW_KNOWN_ITEMS_VM") != nullptr;
        if (!knownVm)
            if (const NativeSeen::List* l = listOf(knownValue(s, listSlot)); l != nullptr && l->store == ListStore::Items && l->itemClass != nullptr) return l->itemClass;
        const NativeSeen::List* l = listOf(frameAt(listSlot));
        if (l == nullptr || l->store != ListStore::Items) return nullptr;
        return l->itemClass;
    }
    // What the region knows a slot holds on the way to a step (K::fact): a value of a value type,
    // made or read there, of that type (an item read: a Ref or a Small value, B1); an object read
    // from a field or a global, as it was where the region is made (`image.cells.cells`, B2; the
    // class called to make a value, B3); a list of a value type's items, their type. Each kept
    // once, by what it says, so that two ways that know the same meet knowing it; two that know
    // otherwise meet knowing nothing, and the frame's slot is the guess again. Guesses all, which
    // the steps check. Before (to 2026-11-12) they were kept by the slot alone, for the whole
    // region, and a slot that held two things on two stretches (the image's pixels, then the image,
    // in `im[x, y] = Color(...)`) was known as neither.
    struct Fact {
        bool hasObject = false;
        Value object{};
        const ObjClass* items = nullptr;
        const ObjClass* value = nullptr;
        int from = -1;  // the instruction whose field read (getpv) put it there: one looked at once is held
        bool isNull = false;  // null itself (fact 0)
        const ObjClass* made = nullptr;  // an object of this class the region made itself (emitter plan part 8)
        bool captured = false;           // `object` what a variable the function captures held (RGetUpvalue, 2026-12-04)
        bool list = false;               // a list, as far as the region tells: one it made (mklistt, mklistn), or a map's value read with one as its default (0.9.50277)
        bool textItems = false;          // a list or its iterator whose items are strings, as its type says (a string's split, 0.9.50297)
        bool text = false;               // a string, as far as the region tells (an item of such a list, 0.9.50297): a string's method callable
        bool ofValues = false;           // a list that keeps its items as values: one the region made with no type, or of strings (0.9.50297)
        bool character = false;          // a char, as far as the region tells (a string's, by an index, 0.9.50297)
        bool operator==(const Fact& o) const {
            return hasObject == o.hasObject && (!hasObject || (object.kind == o.object.kind && object.as.i == o.object.as.i)) && items == o.items &&
                   value == o.value && from == o.from && isNull == o.isNull && made == o.made && captured == o.captured && list == o.list &&
                   textItems == o.textItems && text == o.text && ofValues == o.ofValues && character == o.character;
        }
    };
    static Fact nullFact() {
        Fact f;
        f.isNull = true;
        return f;
    }
    mutable std::vector<Fact> facts = std::vector<Fact>(1, nullFact());
    // For each fact, the one for a value that may be null as well (joinFacts): the same but for
    // `from`, as a slot that may be null is no field looked at once.
    mutable std::vector<int16_t> maybeNull = std::vector<int16_t>(1, 0);
    int16_t intern(const Fact& f) const {
        auto found = std::find(facts.begin(), facts.end(), f);
        if (found != facts.end()) return static_cast<int16_t>(found - facts.begin());
        if (facts.size() >= 32000) return -1;
        facts.push_back(f);
        const int16_t id = static_cast<int16_t>(facts.size() - 1);
        maybeNull.push_back(id);
        if (f.from >= 0) {
            Fact g = f;
            g.from = -1;
            const int16_t other = intern(g);
            maybeNull[static_cast<size_t>(id)] = other;
        }
        return id;
    }
    const Fact* factOf(const State& s, int slot) const {
        K k = s.kind(slot);
        // A copy of a slot as entered: what is known of that slot.
        if (k.fact < 0 && (k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) k = s.kind(k.src);
        return k.fact >= 0 && static_cast<size_t>(k.fact) < facts.size() ? &facts[static_cast<size_t>(k.fact)] : nullptr;
    }
    template <class Change>
    void noteFact(State& s, int slot, Change change) const {
        const K k = s.kind(slot);
        Fact f = k.fact >= 0 ? facts[static_cast<size_t>(k.fact)] : Fact{};
        f.isNull = false;
        change(f);
        const int16_t id = intern(f);
        if (id >= 0) s.kinds[slot].fact = id;
    }
    void noteValue(State& s, int slot, const ObjClass* cls) const {
        noteFact(s, slot, [&](Fact& f) { f.value = cls; });
    }
    void noteMade(State& s, int slot, const ObjClass* cls) const {
        noteFact(s, slot, [&](Fact& f) { f.made = cls; });
    }
    void noteItems(State& s, int slot, const ObjClass* items) const {
        noteFact(s, slot, [&](Fact& f) { f.items = items; });
    }
    const ObjClass* valueClass(const State& s, int slot) const {
        if (const Fact* known = factOf(s, slot); known != nullptr && known->value != nullptr) return known->value;
        const Value* at = frameAt(slot);
        if (at == nullptr) return nullptr;
        const Value& v = *at;
        if (v.isSmall()) return seen->frameSmall[static_cast<size_t>(slot)];
        // (Each by what was seen as the regions were asked for, the object not read here (0.9.50297): a place may be gone, its fiber ended,
        // as the builder makes the regions, and a place is no object the collector keeps: ASan's use-after-free, Snippy's glob_cases.)
        if (v.isRef() && v.refDepth == 0 && v.refOffset == 0)
            if (const NativeSeen::List* l = listAt(v.as.obj)) return l->store == ListStore::Items ? l->itemClass : nullptr;
        // A value in a place of a frame's (made where a call leaves it, 2026-11-13).
        if (v.isRef() && v.refDepth == 0 && v.refOffset == 0) {
            auto place = seen->places.find(v.as.obj);
            if (place != seen->places.end() && place->second.type == nullptr) return place->second.cls;
        }
        return nullptr;
    }
    // Whether a value's field is a float32, its four bytes a float in a register (0.9.50381: valps, hvalps, idxps, boxs, dsts,
    // setvps, itemf32: JadeGate's Vec3 of three, each field read and each `a + b` made the VM's: 12.5 ns a field where a float
    // field is 0.7). WW_FLOAT32_FIELDS_VM=1: the VM's, as before.
    static bool float32Field(const ValueField& f) {
        static const bool vm = std::getenv("WW_FLOAT32_FIELDS_VM") != nullptr;
        return !vm && f.kind == ValueField::Narrow && f.narrow == Narrow::Float32;
    }
    static bool byteOrFloat32(const ValueField& f) { return (f.kind == ValueField::Narrow && f.narrow == Narrow::Byte) || float32Field(f); }
    // The step of `family` ("valp", "idxp", ..) for a field: its bytes, a byte's, an int's, a float's or a float32's.
    static std::string fieldStep(const char* family, const ValueField& f) {
        return std::string(family) + (f.kind == ValueField::Float ? "f" : float32Field(f) ? "s" : f.kind == ValueField::Narrow ? "b" : "i");
    }
    // The field a GetProp (whose cache is `cache`) reads of a value of the type `cls`, where the
    // cache saw that type: a byte, an int, a float or a float32; null for any other.
    const ValueField* plainField(const ObjClass* cls, int cache, int32_t slow, const ObjString* named = nullptr) const {
        const ValueField* const found = fieldOf(cls, cache, slow, named);
        if (found == nullptr) return nullptr;
        const ValueField& field = *found;
        return byteOrFloat32(field) || field.kind == ValueField::Int || field.kind == ValueField::Float ? &field : nullptr;
    }
    // The field `items[i].x` reads (RGetIndexProp), where the frame holds a list of a value type's
    // items in slot `listSlot` and the place's cache knows the field: its class in `cls`. Null for
    // anything else.
    // (Or where the region knows what list the slot holds, 0.9.50381, as itemsClass tells it for `items[i]`: a heap's `items[at].cost`
    // of a List of values in a field of its own, the VM's each time round, so that the heap's loops had no region. WW_KNOWN_FIELDS_VM=1: as
    // before.)
    const ValueField* itemField(const State& s, int listSlot, int cache, int32_t slow, const ObjClass*& cls) const {
        static const bool knownVm = std::getenv("WW_KNOWN_FIELDS_VM") != nullptr;
        const NativeSeen::List* const list = listOf(frameAt(listSlot));
        const ObjClass* const c = !knownVm ? itemsClass(s, listSlot) : list != nullptr && list->store == ListStore::Items ? list->itemClass : nullptr;
        if (c == nullptr) return nullptr;
        const ValueField* const field = fieldOf(c, cache, slow);
        if (field != nullptr) cls = c;
        return field;
    }
    // The field of a value type `cls` a place reads: where its cache says, where the cache saw
    // that type; or, where the cache has seen nothing (a read the VM has not come to yet: the
    // second part of an `or`), the field named by the instruction's own way, at `slow`.
    const ValueField* fieldOf(const ObjClass* cls, int cache, int32_t slow, const ObjString* named = nullptr) const {
        if (cls == nullptr || f.caches == nullptr || cache < 0 || cache >= static_cast<int>(f.cacheCount)) return nullptr;
        const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
        if (layout == nullptr) return nullptr;
        const uint64_t seen = cacheSeen(cache);
        if (seen == 0) {
            const ObjString* const name = named != nullptr ? named : slowName(slow);
            if (name == nullptr) return nullptr;
            for (const ValueField& field : layout->fields)
                if (field.name != nullptr && field.name->utf8() == name->utf8()) return &field;
            return nullptr;
        }
        if (static_cast<uint32_t>(seen >> 32) != cls->shape) return nullptr;
        const size_t k = (seen >> 16) & 0xFFFF;
        return k < layout->fields.size() ? &layout->fields[k] : nullptr;
    }
    // Whether a GetProp reads `size` of a list or bytes the frame holds in slot `objSlot`.
    // A `size` read where nothing the region knows tells what the object is, but the place's cache saw no object's shape there (0.9.50297: Snippy's
    // lexer's `src.size`, a string read off `this` in a loop's region that the VM's code before had cut short, read as a field, hgetpv, a
    // miss each time round): a string's, a list's, bytes', a map's or a set's, as sizew reads them, which checks. An object the frame
    // holds there, a field's as before. WW_SIZE_UNSHAPED_VM=1: as before.
    bool sizeUnshaped(const State& s, int objSlot, int cache) const {
        static const bool off = std::getenv("WW_SIZE_UNSHAPED_VM") != nullptr;
        if (off || seen == nullptr || cacheSeen(cache) != 0) return false;
        const K k = s.kind(objSlot);
        if (!(k.bits == kEntry || inMemory(k))) return false;
        const Value* const v = knownValue(s, objSlot);
        return v == nullptr || !v->isObjType(ObjType::Instance);
    }
    bool sizeRead(const State& s, int objSlot, int32_t slow, int i = -1, int cache = -1) const {
        if (!sizedHere(s, objSlot, i) && !(cache >= 0 && sizeUnshaped(s, objSlot, cache))) return false;
        const ObjString* const name = slowName(slow);
        return name != nullptr && name->utf8() == "size";
    }
    // The value type the field `name` is declared, not nullable, of the object the slot held as the region was made, or else of the class whose
    // objects the place's cache saw (by its shape, among the objects NativeSeen kept; an object's class never changes); null for none (0.9.50277).
    const ObjClass* declaredValueClass(const State& s, int slot, const Value& name, int cache) const {
        static const bool off = std::getenv("WW_DECLARED_VALUES_VM") != nullptr;
        if (off || !name.isObjType(ObjType::String)) return nullptr;
        const ObjClass* k = nullptr;
        if (const Value* const o = knownValue(s, slot); o != nullptr && o->isObjType(ObjType::Instance)) k = asInstance(*o)->cls;
        if (k == nullptr && seen != nullptr) {
            const uint64_t word = cacheSeen(cache);
            const uint32_t shape = static_cast<uint32_t>(word >> 32);
            if (word != 0 && shape != 0)
                for (const auto& [obj, inst] : seen->instances)
                    if (inst.shape == shape && obj->type == ObjType::Instance) {
                        k = static_cast<const ObjInstance*>(obj)->cls;
                        break;
                    }
        }
        if (k == nullptr) return nullptr;
        const Value* const at = k->declaredIndex.find(asString(name));
        if (at == nullptr || !at->isInt() || at->as.i < 0 || static_cast<size_t>(at->as.i) >= k->declared.size()) return nullptr;
        const FieldDecl& d = k->declared[static_cast<size_t>(at->as.i)];
        if ((d.type & kTypeNullable) != 0 || d.typeClass == nullptr || !d.typeClass->isValue) return nullptr;
        return d.typeClass;
    }
    // The value class whose shape the place `cache`'s cache saw as the region was made, among the classes the globals hold; null for none
    // (0.9.50277: a guess where the region does not know what it reads a field of; the steps that read it check the class).
    const ObjClass* shapeValueClass(int cache) const {
        if (seen == nullptr) return nullptr;
        const uint32_t shape = static_cast<uint32_t>(cacheSeen(cache) >> 32);
        if (shape == 0) return nullptr;
        for (const Value& g : seen->globals)
            if (g.isObjType(ObjType::Class) && asClass(g)->isValue && asClass(g)->shape == shape) return asClass(g);
        return nullptr;
    }
    // Whether the region reads a field of a value whose class only the place's cache says as the VM's (WW_SHAPE_VALUE_GUESS_VM=1).
    static bool shapeGuessVm() {
        static const bool vm = std::getenv("WW_SHAPE_VALUE_GUESS_VM") != nullptr;
        return vm;
    }
    // The name of a field written, for a write that may meet objects of more than one class (RegionShared::fieldSet, 0.9.50371: Drift's
    // `s.vx = ...`, a miss at each of the other class before). WW_FIELD_SET_VM=1: none, as before.
    static int64_t writtenName(const ObjString* name) {
        static const bool vm = std::getenv("WW_FIELD_SET_VM") != nullptr;
        return vm ? 0 : static_cast<int64_t>(reinterpret_cast<intptr_t>(name));
    }
    // Whether dstv's way out puts the class back in the callee's slot (o-leave-sizes-amd; WW_DSTV_PUT_BACK=0 not).
    static bool dstvPutBack() {
        static const bool on = [] { const char* a = std::getenv("WW_DSTV_PUT_BACK"); return a == nullptr || std::string(a) != "0"; }();
        return on;
    }
    // Whether the slot likely holds a list, bytes or a string (what has a size sizew reads).
    bool sizedHere(const State& s, int objSlot, int i = -1) const {
        // (What the region knows the slot likely holds, or the frame: 2026-11-16, an item read by idxv.)
        // (Or a list or a string as far as the region tells, 0.9.50297: strings' `t.split(" ").size`, the list a string's method made, which
        // no frame held as the region was made; read as a field, a miss each time.)
        if (const Fact* const f = factOf(s, objSlot); f != nullptr && (f->list || f->text) && (s.kind(objSlot).bits == kEntry || inMemory(s.kind(objSlot))))
            return true;
        const Value* known = knownValue(s, objSlot);
        auto sized = [](const Value* v) { return v != nullptr && (v->isObjType(ObjType::List) || v->isObjType(ObjType::Bytes) || v->isString()); };  // (a string's, 2026-11-16)
        // (Or, where the region's kinds lost it, what the slot GET_LOCALs pushed it from held, 0.9.50277: pushedFrom.)
        if (!sized(known) && i >= 0 && (s.kind(objSlot).bits == kEntry || inMemory(s.kind(objSlot))))
            if (const int from = pushedFrom(i, objSlot); from >= 0) known = frameAt(from);
        return sized(known);
    }
    // The slot whose value GET_LOCALs pushed into `slot` before instruction `i`, followed back to the first, by the VM's tops; -1 for
    // none (0.9.50277). For a whole function's region, made at a return, where a copy's own slot holds another value by then and a copy
    // made in memory keeps no source once its source is written: GridPane.numCols's inlined `cells.maxOfOrNull { ... }`, its `this`
    // a copy of `cells`. A guess: the steps check what they read.
    int pushedFrom(int i, int slot) const {
        static const bool off = std::getenv("WW_PUSHED_FROM_VM") != nullptr;
        int from = -1;
        for (int hops = 0; hops < 4 && !off; hops++) {
            int j = i - 1;
            while (j >= 0 && j >= i - 32 && (topAt(j) < 0 || topAt(j) > slot)) j--;
            if (j < 0 || j < i - 32 || topAt(j) != slot || ins[static_cast<size_t>(j)].op != Op::GetLocal) break;
            slot = u16(ins[static_cast<size_t>(j)], 0);
            from = slot;
            i = j;
        }
        return from;
    }
    int fieldClass(const State& s, int objSlot, int cache, int32_t slow) const {
        Value field;
        return fieldValue(s, objSlot, cache, slow, field) ? listClass(field) : -1;
    }
    // The field itself, as the frame's object holds it where the region is made.
    bool fieldValue(const State& s, int objSlot, int cache, int32_t slow, Value& out) const {
        const Value* const known = knownValue(s, objSlot);
        if (known == nullptr) return false;
        const Value& v = *known;
        if (!v.isObjType(ObjType::Instance) || f.caches == nullptr || cache < 0 || cache >= static_cast<int>(f.cacheCount)) return false;
        const uint64_t cached = cacheSeen(cache);
        auto found = seen->instances.find(v.as.obj);
        if (found == seen->instances.end()) return false;
        const NativeSeen::Instance& inst = found->second;
        if (cached == 0) {
            // ObjInstance::field, as the object was.
            const ObjString* const name = slowName(slow);
            if (name == nullptr) return false;
            for (const auto& [named, slot] : inst.slots) {
                if (named != name) continue;
                const size_t at = inst.slotsStart + static_cast<size_t>(slot) * sizeof(Value);
                if (slot < 0 || at + sizeof(Value) > inst.bytes.size()) return false;
                std::memcpy(static_cast<void*>(&out), inst.bytes.data() + at, sizeof(Value));
                return out.kind != ValueKind::Undefined;
            }
            return false;
        }
        if ((cached & 0x80) != 0 || static_cast<uint32_t>(cached >> 32) != inst.shape) return false;
        const size_t at = static_cast<size_t>((cached >> 16) & 0xFFFF);
        if (at < sizeof(ObjInstance) || at + sizeof(Value) > inst.bytes.size()) return false;
        std::memcpy(static_cast<void*>(&out), inst.bytes.data() + at, sizeof(Value));
        return true;
    }
    // What a slot holds where the region is made: what a field or global read in the region held
    // then (a Fact), or the frame's slot. A guess the steps check.
    void noteFieldValue(State& s, int slot, const Value& v) const {
        noteFact(s, slot, [&](Fact& f) {
            f.hasObject = true;
            f.object = v;
        });
    }
    const Value* knownValue(const State& s, int slot) const {
        if (const Fact* known = factOf(s, slot); known != nullptr && known->hasObject) return &known->object;
        return frameAt(slot);
    }
    // The entry `name` of the enum `cls`, all of whose entries are made: an object its class keeps as long as the
    // program runs, never another (declared a `val`, as an entry is, not a `static var`); else null.
    static const Value* enumEntry(const ObjClass* cls, const ObjString* name) {
        if (!cls->isEnum || !cls->enumSealed) return nullptr;
        if (const Value* const at = cls->staticIndex.find(name)) {
            if (!at->isInt() || at->as.i < 0 || static_cast<size_t>(at->as.i) >= cls->staticDeclared.size() ||
                !cls->staticDeclared[static_cast<size_t>(at->as.i)].isVal)
                return nullptr;
        }
        const Value* const v = cls->statics.find(name);
        if (v == nullptr || v->isLazy() || !v->isObjType(ObjType::Instance) || !asInstance(*v)->cls->isSubclassOf(cls)) return nullptr;
        return v;
    }

    // A class nested in a class (`Tracks` in GridPane's `Tracks(nc, nr)`: R_GET_GLOBAL GridPane, GET_OWN Tracks), as the class holds it:
    // a class in its statics, not a static it declares or one it declares a val; null where not. (0.9.50277: read as a field, getpv,
    // it missed every time on the class, and GridPane.tracks was dropped as a callee after its misses.)
    static bool nestedVm() {  // (WW_NESTED_CLASS_VM=1: a nested class read off its class the VM's, as before)
        static const bool on = std::getenv("WW_NESTED_CLASS_VM") != nullptr;
        return on;
    }
    static const Value* nestedClass(const ObjClass* cls, const ObjString* name) {
        if (const Value* const at = cls->staticIndex.find(name)) {
            if (!at->isInt() || at->as.i < 0 || static_cast<size_t>(at->as.i) >= cls->staticDeclared.size() ||
                !cls->staticDeclared[static_cast<size_t>(at->as.i)].isVal)
                return nullptr;
        }
        const Value* const v = cls->statics.find(name);
        if (v == nullptr || v->isLazy() || !v->isObjType(ObjType::Class)) return nullptr;
        return v;
    }

    // A static val of the class `cls` as it was (NativeSeen::statics, 0.9.50371: `KeyCode.entries`, `Math.pi`, `Color.black`, read as a
    // field of an object before, a miss each time, which dropped every region with one): null where not one. WW_STATIC_VALS_VM=1: none.
    const Value* staticVal(const ObjClass* cls, const ObjString* name) const {
        static const bool vm = std::getenv("WW_STATIC_VALS_VM") != nullptr;
        if (vm || seen == nullptr || name == nullptr) return nullptr;
        for (const NativeSeen::Static& v : seen->statics)
            if (v.cls == cls && (v.name == name || v.name->utf8() == name->utf8())) return &v.value;
        return nullptr;
    }
    // The static `name` of the class slot `obj` holds, as the region is made, read into slot `to`: the class checked (objcls), the value
    // written, which never changes. False where it is none of those; the VM's (an island, no guess) where the region itself read the
    // class there and it is no static val.
    struct Ctx;
    bool readStatic(Ctx& c, State& s, int obj, int to, const ObjString* name) {
        const Value* const k = knownValue(s, obj);
        if (k == nullptr || !k->isObjType(ObjType::Class) || name == nullptr) return false;
        const ObjClass* const cls = asClass(*k);
        const Value* const held = staticVal(cls, name);
        if (held == nullptr) {
            static const bool vm = std::getenv("WW_STATIC_VALS_VM") != nullptr;
            const Fact* const fact = factOf(s, obj);
            if (!vm && fact != nullptr && fact->hasObject && enumEntry(cls, name) == nullptr && nestedClass(cls, name) == nullptr) island();
            return false;
        }
        const Value v = *held;
        const bool number = v.isFloat() || v.isInt() || v.isByte();
        if (!number && v.kind != ValueKind::Null && v.kind != ValueKind::Bool && v.kind != ValueKind::Obj && !v.isSmall() && !v.isChar()) return false;
        c.writeMemoryLater(to);  // the class, where the VM does the instruction again
        LOp& check = c.op("objcls");
        check.slot = obj;
        check.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
        c.leaves(check);
        if (v.isFloat()) {
            c.op("setfk", {Reg{to, CF}}, {}, {Reg{to, CF}}).kf = v.as.d;
            c.write(to, K{kFloat});
            return true;
        }
        if (number) {
            c.op("setik", {Reg{to, CI}}, {}, {Reg{to, CI}}).ki = v.as.i;
            c.write(to, K{static_cast<uint16_t>(v.isByte() ? kByte : kInt)});
            return true;
        }
        LOp& set = c.op(v.kind == ValueKind::Null ? "setnull" : v.kind == ValueKind::Bool ? (v.as.b ? "settrue" : "setfalse")
                        : v.isChar()             ? "setch"
                        : v.isSmall()            ? "setraw"
                                                 : "setobj");
        set.slot = to;
        if (v.isChar()) set.ki = static_cast<int64_t>(v.as.i);
        if (v.kind == ValueKind::Obj) set.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(v.as.obj));
        if (v.isSmall()) {
            std::memcpy(&set.ki, &v, 8);
            set.ret = v.as.i;
        }
        c.write(to, K{kMem});
        if (v.kind == ValueKind::Obj) noteFieldValue(s, to, v);
        if (v.isString()) noteFact(s, to, [](Fact& f) { f.text = true; });
        if (v.isChar()) noteFact(s, to, [](Fact& f) { f.character = true; });
        if (v.isSmall()) noteValue(s, to, smallClassOf(v));
        if (v.isObjType(ObjType::Value)) noteValue(s, to, asValue(v)->cls);
        return true;
    }
    // The class of the value in a box or inside an object the frame's slot held (NativeSeen::frameValue, 0.9.50371: `this` in Transform's
    // methods), a guess valp* check; null for any other. WW_FRAME_VALUES_VM=1: none.
    const ObjClass* frameValueClass(const State& s, int slot) const {
        static const bool vm = std::getenv("WW_FRAME_VALUES_VM") != nullptr;
        if (vm || seen == nullptr || frameAt(slot) == nullptr || static_cast<size_t>(slot) >= seen->frameValue.size()) return nullptr;
        if (const Fact* const known = factOf(s, slot); known != nullptr && (known->hasObject || known->made != nullptr || known->isNull)) return nullptr;
        return seen->frameValue[static_cast<size_t>(slot)];
    }

    // The address of a place's cache (GetProp's and the like), which the stencils read as the VM
    // fills it: there as long as the run code is.
    int64_t cacheAddress(int cache) const {
        if (f.caches == nullptr || cache < 0 || cache >= static_cast<int>(f.cacheCount)) island();
        return static_cast<int64_t>(reinterpret_cast<uintptr_t>(f.caches.get() + cache));
    }

    // A way to an instruction the VM comes back in at, with what is known there.
    void cameBy(int e, const State& st) {
        if (st.top != topAt(e)) refuse("a way in at two depths of the stack");
        join(nextComeBack[e], st);
    }

    // What is known after island `i`, which the VM ran, where it comes back in: what was known
    // before it, as memory holds it, but for the slots it may have written, its operands and its
    // results (and a local it sets), and anything above the stack's top there.
    State afterIsland(const State& before, int i, int top) const {
        State st = asInMemory(before);
        const Ins& x = ins[static_cast<size_t>(i)];
        const int low = std::min(before.top, top) - 1;
        for (auto k = st.kinds.begin(); k != st.kinds.end();) {
            if (k->first >= low) k = st.kinds.erase(k);
            else ++k;
        }
        if (static_cast<int>(x.op) > static_cast<int>(Op::Count_)) st.kinds.erase(u8(x, 0));  // the run code's: its result's slot first
        switch (x.op) {
            case Op::SetLocal:
            case Op::StoreLocal:
            case Op::OwnLocal:
            case Op::KeepLocal:
            case Op::SetPlace: st.kinds.erase(u16(x, 0)); break;
            default: break;
        }
        // A copy of a slot as entered (GET_LOCAL's push, made in memory as the region leaves for the island), the island
        // writing neither: still one, in memory (as copyInMemory's), so that what the slot holds is guessed as its source's
        // (valueSeen), not as the frame's slot (2026-12-04: toww's EFlags.aux setter, setBit put in place, its `this` pushed
        // to slot 2 before the island at `current()`; a whole function's frame, read at a return, held the result there).
        const auto written = [&](int slot) {
            if (slot >= low) return true;
            if (static_cast<int>(x.op) > static_cast<int>(Op::Count_) && slot == u8(x, 0)) return true;
            switch (x.op) {
                case Op::SetLocal:
                case Op::StoreLocal:
                case Op::OwnLocal:
                case Op::KeepLocal:
                case Op::SetPlace: return slot == u16(x, 0);
                default: return false;
            }
        };
        for (const auto& [slot, k] : before.kinds) {
            const int16_t root = ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0) || inMemory(k) ? k.src : static_cast<int16_t>(-1);
            if (root < 0 || root == slot || written(slot) || written(root)) continue;
            // (Only a copy of a slot held in memory, as `this` is: a copy of one the region holds as a number, which it
            // may write in a register (a loop's counter, 2026-12-04: the Snippy session's `v_i = i6`), kept so met an
            // int where the two ways joined, a meeting refused, and the loop had no region.)
            if (const K rk = before.kind(root); rk.bits != kEntry && !inMemory(rk)) continue;
            if (const K now = st.kind(slot); now.bits == kEntry && now.fact < 0) st.kinds[slot] = K{kMem, root};
        }
        // A class the region guessed a slot holds (a global read, R_GET_GLOBAL), the island writing neither the slot: still the guess
        // (0.9.50277: Label.sizes's `Size(fm.stringWidth(text) + 8, ...)`, its class read before the call of stringWidth, the VM's; then
        // guessed the frame's slot as a whole function's region saw it, `pref`'s Ref, and made by the VM, where Label.sizes left at every
        // call from native code, and was dropped as a callee). The steps that use it check it. WW_ISLAND_FACTS_VM=1: as before.
        static const bool islandFactsVm = std::getenv("WW_ISLAND_FACTS_VM") != nullptr;
        for (const auto& [slot, k] : before.kinds) {
            if (islandFactsVm || k.fact < 0 || static_cast<size_t>(k.fact) >= facts.size() || written(slot)) continue;
            const Fact& known = facts[static_cast<size_t>(k.fact)];
            // (Or the value type of a value in the slot, as a call's result put in a variable's place said, 0.9.50277: GridPane.tracks's
            // `val p = cell.component.prefSize()`, its `p.width` read after the calls of minSize and maxSize, guessed as the frame's
            // slot held it as the whole region was made at a return, another loop's, and read as a field: a miss each time, and
            // tracks dropped as a callee. valpi and the like check it. WW_ISLAND_VALUE_FACTS_VM=1: as before.)
            static const bool valueFactsVm = std::getenv("WW_ISLAND_VALUE_FACTS_VM") != nullptr;
            const bool valueOnly = !valueFactsVm && !known.hasObject && known.value != nullptr && known.items == nullptr && known.from < 0 &&
                                   known.made == nullptr && !known.isNull && !known.captured;
            if (!valueOnly && (!known.hasObject || !known.object.isObjType(ObjType::Class) || known.items != nullptr || known.value != nullptr ||
                               known.from >= 0 || known.made != nullptr || known.isNull || known.captured))
                continue;
            if (const K now = st.kind(slot); now.bits == kEntry && now.fact < 0 && now.src < 0) st.kinds[slot].fact = k.fact;
        }
        st.top = top;
        return st;
    }

    // The kind `slot` is next read as from instruction `e` on (kInt or kFloat), where on every way the first
    // instruction to read it is a typed one reading it so (none reading it at all, 0). A way ends where
    // the slot is written, or the stack's top is at or below it (nothing there then). Anything else
    // reading it first, or a way out of the loop, and it is 0. (2026-12-03: one slot is many variables
    // in turn; toww's runFast held int temporaries in slots 5-7 before `prev`, `op` and `modeBefore`,
    // and its way in after `currentMode()`, the slots guessed ints, missed every time.)
    uint16_t readNext(int e, int slot) const {
        const int n = static_cast<int>(ins.size());
        uint16_t kinds = 0;
        std::vector<bool> seen(static_cast<size_t>(n), false);
        std::vector<int> work{e};
        int steps = 0;
        while (!work.empty()) {
            const int j = work.back();
            work.pop_back();
            if (j < 0 || j >= n || outside.count(j)) return 0;
            if (seen[static_cast<size_t>(j)]) continue;
            seen[static_cast<size_t>(j)] = true;
            if (++steps > 4 * n + 64) return 0;
            if (j != e)
                if (const int top = topAt(j); top >= 0 && slot >= top) continue;
            const Ins& x = ins[static_cast<size_t>(j)];
            const Typed t = typed(x.op);
            const bool run = static_cast<int>(x.op) > static_cast<int>(Op::Count_);
            const int operands = static_cast<int>(x.next) - static_cast<int>(x.at) - static_cast<int>(kThreaded + kOpBytes);
            bool typedRead = false;
            if (t.kind == Typed::Arith || t.kind == Typed::Compare) typedRead = (t.form != 2 && u8(x, 1) == slot) || (t.form != 1 && u8(x, 2) == slot);
            if (t.kind == Typed::Compare && t.form != 0) typedRead = u8(x, 1) == slot;
            if (t.kind == Typed::Jump) typedRead = u8(x, 0) == slot || (t.form == 0 && u8(x, 1) == slot);
            if (typedRead) {
                kinds |= t.isFloat ? kFloat : kInt;
                continue;
            }
            if (t.kind == Typed::None) {
                // Read otherwise: a local pushed, a move's source, any other run instruction's operands.
                if ((x.op == Op::GetLocal && u16(x, 0) == slot) || (x.op == Op::MoveS && u8(x, 1) == slot)) return 0;
                if (run && x.op != Op::MoveS)
                    for (int o = 1; o < 4 && o < operands; o++)
                        if (u8(x, o) == slot) return 0;
            }
            // Written: the run code's result first, a local set.
            if (run && t.kind != Typed::Jump && operands > 0 && u8(x, 0) == slot) continue;
            if ((x.op == Op::SetLocal || x.op == Op::StoreLocal || x.op == Op::OwnLocal || x.op == Op::KeepLocal || x.op == Op::SetPlace) && u16(x, 0) == slot) continue;
            if (endsFunction(x.op)) continue;
            if (x.op != Op::Jump && x.op != Op::Loop) work.push_back(j + 1);
            int at = targetOperand(x.op) - 1;
            if (x.op == Op::RJumpIfFalse) at = 2;
            else if ((x.op >= Op::RJumpLtSS && x.op <= Op::RJumpEqSK) || (x.op >= Op::RJumpLtISS && x.op <= Op::RJumpEqFSK)) at = 3;
            if (at >= 0) {
                auto to = index.find(static_cast<uint32_t>(i32(x, at)));
                if (to == index.end()) return 0;  // on out of the loop
                work.push_back(to->second);
            }
        }
        return kinds == kInt || kinds == kFloat ? kinds : 0;
    }

    const Value& constant(int k) const {
        if (k < 0 || static_cast<size_t>(k) >= f.constants.size()) refuse("a constant out of range");
        return f.constants[static_cast<size_t>(k)];
    }
    int topAt(int i) const {
        auto t = tops.find(ins[static_cast<size_t>(i)].at);
        if (t != tops.end() && t->second >= 0) return t->second;
        // After a call the SSA tier makes itself, or likely will (part 6), where the translator gave the
        // instruction none: the call's own (its result left at S, the top just past it).
        auto after = topsAfterCalls.find(i);
        return after == topsAfterCalls.end() ? -1 : after->second;
    }

    // What each slot is read and written as by the typed instructions anywhere in the loop, and
    // across moves between slots: the guess, checked where it is made, for an untyped
    // instruction reading a slot the region has not written.
    void learnHints() {
        auto note = [&](int slot, uint16_t kind) { hints[slot] |= kind; };
        for (const Ins& x : ins) {
            const Typed t = typed(x.op);
            const uint16_t kind = t.isFloat ? kFloat : kInt;
            if (t.kind == Typed::Arith) {
                if (t.form != 2) note(u8(x, 1), kind);
                if (t.form != 1) note(u8(x, 2), kind);
                note(u8(x, 0), kind);
            } else if (t.kind == Typed::Compare) {
                note(u8(x, 1), kind);
                if (t.form == 0) note(u8(x, 2), kind);
            } else if (t.kind == Typed::Jump) {
                note(u8(x, 0), kind);
                if (t.form == 0) note(u8(x, 1), kind);
            }
        }
        ownHints = hints;
        for (bool changed = true; changed;) {
            changed = false;
            for (const Ins& x : ins) {
                if (x.op != Op::MoveS) continue;
                const int to = u8(x, 0), from = u8(x, 1);
                const uint16_t both = static_cast<uint16_t>(hints[to] | hints[from]);
                if (both != hints[to] || both != hints[from]) {
                    hints[to] = hints[from] = both;
                    changed = true;
                }
            }
        }
    }

    static bool mixedHintsVm() {
        static const bool vm = std::getenv("WW_MIXED_HINTS_VM") != nullptr;
        return vm;
    }
    // How the value written to `slot` at instruction `i` is read next on the way the code goes,
    // by a typed instruction: as an int or a float. Sound where it answers, the checker having
    // given the value that type; -1 where it does not know. `top` is the stack's top after `i`.
    // `guessing`: as well by an untyped instruction, from what it reads beside it or what it is
    // (Math.floor, an int's min): a guess, for a step that checks what it reads itself.
    int useClass(int i, int slot, int top, int depth = 0, bool guessing = false) const {
        int j = i + 1;
        for (int steps = 0; steps < 32 && depth < 4 && j >= 0 && j < static_cast<int>(ins.size()); steps++) {
            if (slot >= top) return -1;  // taken off the stack: read by nothing
            const Ins& x = ins[static_cast<size_t>(j)];
            const Typed t = typed(x.op);
            if (t.kind != Typed::None) {
                const int cls = t.isFloat ? CF : CI;
                if (t.kind == Typed::Arith) {
                    if ((t.form != 2 && u8(x, 1) == slot) || (t.form != 1 && u8(x, 2) == slot)) return cls;
                    if (u8(x, 0) == slot) return -1;
                    top = u8(x, 3);
                } else if (t.kind == Typed::Compare) {
                    if (u8(x, 1) == slot || (t.form == 0 && u8(x, 2) == slot)) return cls;
                    if (u8(x, 0) == slot) return -1;
                    top = u8(x, 3);
                } else {
                    if (u8(x, 0) == slot || (t.form == 0 && u8(x, 1) == slot)) return cls;
                    top = u8(x, 2);
                }
                j++;
                continue;
            }
            switch (x.op) {
                case Op::MoveS:
                    if (u8(x, 1) == slot) return useClass(j, u8(x, 0), top, depth + 1, guessing);
                    if (u8(x, 0) == slot) return -1;
                    j++;
                    continue;
                case Op::MoveK:
                    if (u8(x, 0) == slot) return -1;
                    j++;
                    continue;
                case Op::GetLocal:
                    if (top == slot) return -1;
                    if (u16(x, 0) == slot) {
                        // Pushed: how the copy is read; or, where that says nothing, the slot itself later.
                        const int copy = useClass(j, top, top + 1, depth + 1, guessing);
                        if (copy >= 0) return copy;
                    }
                    top++;
                    j++;
                    continue;
                case Op::Const:
                    if (top == slot) return -1;
                    top++;
                    j++;
                    continue;
                case Op::Dup2:
                    // The two on top copied (`items[i] += v`): how the copy is read; or, where that
                    // says nothing, the slot itself later.
                    if (slot == top - 2 || slot == top - 1) {
                        const int copy = useClass(j, slot + 2, top + 2, depth + 1, guessing);
                        if (copy >= 0) return copy;
                    }
                    top += 2;
                    j++;
                    continue;
                case Op::Pop:
                    top--;
                    j++;
                    continue;
                case Op::Jump: {
                    auto to = index.find(static_cast<uint32_t>(i32(x, 0)));
                    if (to == index.end()) return -1;
                    j = to->second;
                    continue;
                }
                case Op::GetIndexRef:
                    // list index -> item: reads the index as a whole number (a guess), the list as none.
                    if (slot == top - 1) return guessing ? CI : -1;
                    if (slot == top - 2) return -1;
                    top--;
                    j++;
                    continue;
                case Op::KeepLocal:
                case Op::OwnLocal:
                case Op::WithDestinationAt:
                case Op::WithRefResult:
                    j++;
                    continue;
                case Op::PlaceIndex:
                    if (slot == top - 1) return guessing ? CI : -1;
                    if (slot == top - 2) return -1;
                    top--;
                    j++;
                    continue;
                case Op::RGetGlobal:
                    if (u8(x, 0) == slot) return -1;
                    top = u8(x, 1);
                    j++;
                    continue;
                case Op::RNeg:
                    // u8 A, u8 B, u8 T: what it makes is of the kind it reads (0.9.50382).
                    if (mixedHintsVm()) return -1;
                    if (u8(x, 1) == slot) return useClass(j, u8(x, 0), u8(x, 2), depth + 1, guessing);
                    if (u8(x, 0) == slot) return -1;
                    top = u8(x, 2);
                    j++;
                    continue;
                case Op::RGetProp: {
                    // u8 A, u8 B, u8 T: another object's field read on the way to the use (0.9.50277: GridPane.tracks's
                    // `Math.max(t.colPref[c], p.width)`, the item read the VM's, as nothing said how it was used).
                    // WW_USE_PAST_PROP=0: no further, as before.
                    static const bool past = native::onUnlessZero("WW_USE_PAST_PROP");
                    if (!past || u8(x, 0) == slot || u8(x, 1) == slot) return -1;
                    top = u8(x, 2);
                    j++;
                    continue;
                }
                case Op::PopUnder: {
                    // The top moved down: how it is read there; anything else under it gone.
                    const int first = top - 1 - u16(x, 0);
                    if (slot == top - 1 && first != slot) return useClass(j, first, first + 1, depth + 1, guessing);
                    if (slot >= first) return -1;
                    top = first + 1;
                    j++;
                    continue;
                }
                case Op::RGetIndexSS:
                case Op::RGetIndexSK:
                case Op::RGetIndexPropSS:
                case Op::RGetIndexPropSK: {
                    // u8 A, u8 B, u8 C, u8 T: reads C as an index (a whole number, a guess the
                    // step reading it checks), B as no number.
                    const bool indexSlot = x.op == Op::RGetIndexSS || x.op == Op::RGetIndexPropSS;
                    if (guessing && indexSlot && u8(x, 2) == slot && u8(x, 1) != slot) return CI;
                    if (u8(x, 0) == slot || u8(x, 1) == slot || (indexSlot && u8(x, 2) == slot)) return -1;
                    top = u8(x, 3);
                    j++;
                    continue;
                }
                case Op::Numeric: {
                    const NumericOp w = static_cast<NumericOp>(u8(x, 0));
                    const bool two = w == NumericOp::MinInt || w == NumericOp::MaxInt || w == NumericOp::MinFloat || w == NumericOp::MaxFloat;
                    if (slot != top - 1 && !(two && slot == top - 2)) {
                        // Not of this slot: past it.
                        if (two) top--;
                        j++;
                        continue;
                    }
                    if (!guessing) return -1;
                    switch (w) {
                        case NumericOp::Sqrt:
                        case NumericOp::Floor:
                        case NumericOp::Ceil:
                        case NumericOp::Round:
                        case NumericOp::AbsFloat:
                        case NumericOp::MinFloat:
                        case NumericOp::MaxFloat: return CF;
                        case NumericOp::AbsInt:
                        case NumericOp::MinInt:
                        case NumericOp::MaxInt:
                        case NumericOp::ToByte:
                        case NumericOp::OneBits:
                        case NumericOp::LeadingZeros:
                        case NumericOp::TrailingZeros: return CI;
                        default: return -1;
                    }
                }
                case Op::Return:
                    // Returned by a function whose returns are all checked or proved an int or a float (FunctionProto::
                    // resultType, 2026-12-04: typed fib's `n < 2 ? n : ...`, its `n` as entered meeting the sum there).
                    if (slot == top - 1 && (f.resultType == kTypeInt || f.resultType == kTypeFloat)) return f.resultType == kTypeFloat ? CF : CI;
                    return -1;
                default: {
                    const Typed u = untyped(x.op);
                    if (u.kind == Typed::Arith || u.kind == Typed::Compare) {
                        const bool readsB = u.form != 2 && u8(x, 1) == slot, readsC = u.form != 1 && u8(x, 2) == slot;
                        if (guessing && (readsB || readsC)) {
                            // What the other operand is: a constant's kind, or a slot's guess.
                            const bool otherConst = readsB ? u.form == 1 : u.form == 2;
                            const int other = readsB ? u8(x, 2) : u8(x, 1);
                            if (otherConst) {
                                const Value& v = constant(other);
                                return v.isFloat() ? CF : (v.isInt() || v.isByte()) ? CI : -1;
                            }
                            (void)other;  // a slot's hints may be another variable's, where slots are shared
                            return -1;
                        }
                        if (u8(x, 0) == slot || readsB || readsC) return -1;
                        top = u8(x, 3);
                        j++;
                        continue;
                    }
                    return -1;
                }
            }
        }
        return -1;
    }

    // Written back at a way out: each slot below the top the region wrote, as what it holds, that
    // the VM may read again from where it goes on (FunctionProto::slotLiveAt, 2026-11-19: a value
    // never read again kept nowhere, its register free sooner). One the region wrote that is not is
    // given null (nullslot), a constant, no register: the collector looks at every slot under the
    // top, and its memory may hold what an older frame left there (a slot only native code wrote).
    // Copies and whole numbers first, which read slots the others may write. With WW_CHECK_LIVE=1,
    // each slot left so is given a value no instruction takes instead (poisonslot): where the VM
    // reads one after all, the program fails.
    std::vector<LOp> stores(const State& st, uint32_t at, std::string& bad) const {
        // What cannot be written back is noted, not refused at once: a way the analysis finds
        // on its first time round may be one it does not keep (Region::analyse).
        auto refuse = [&](const std::string& why) { if (bad.empty()) bad = why; };
        static const bool poisoning = [] {
            const char* asked = std::getenv("WW_CHECK_LIVE");
            return asked != nullptr && std::string(asked) == "1";
        }();
        std::vector<LOp> first, rest, poisoned;
        if (poisoning)
            for (int slot = 1; slot < st.top; slot++)
                if (!f.slotLiveAt(at, slot)) {
                    LOp l;
                    l.stem = "poisonslot";
                    l.slot = slot;
                    poisoned.push_back(l);
                }
        for (const auto& [slot, k] : st.kinds) {
            if (slot >= st.top || k.bits == kEntry) continue;
            if (!f.slotLiveAt(at, slot)) {
                if (!poisoning) {
                    LOp l;
                    l.stem = "nullslot";
                    l.slot = slot;
                    rest.push_back(l);
                }
                continue;
            }
            uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
            // A copy of a slot as entered, beside a value the region made in that slot on another
            // way: of the variable's type either way, in the register either way, so written as
            // what the region made.
            if ((w & kCopyI) && (w & ~kCopyI) != 0 && ((w & ~kCopyI) == kInt || (w & ~kCopyI) == kByte)) w = static_cast<uint16_t>(w & ~kCopyI);
            if ((w & kCopyF) && (w & ~kCopyF) == kFloat) w = kFloat;
            LOp l;
            l.slot = slot;
            if (w == kMem) continue;  // in its slot already
            if (w == kCopy || w == kCopyI || w == kCopyF) {
                // (A copy meeting the slot as entered (a call's result, 2026-12-03: toww's executeOp, `bus.paging ?
                // bus.peekTranslate(linearAddr) : linearAddr`): written to its slot where the two meet, memorySlots.)
                if ((k.bits & kEntry) && k.src >= 0 && !memorySlots.count(slot)) wantMemory.insert(slot);
                // (Copies of two slots meeting, 2026-12-07: toww's afterInstruction, `(isCall or isInt) and ...`, slot 10 a
                // copy of isCall one way and of isInt the other, its AND the VM's and the function refused: written to its
                // slot where they meet too. WW_COPIES_MEET_AS_BEFORE=1: as before.)
                static const bool copiesMeetAsBefore = std::getenv("WW_COPIES_MEET_AS_BEFORE") != nullptr;
                if (!copiesMeetAsBefore && k.src == -2 && !memorySlots.count(slot)) wantMemory.insert(slot);
                if ((k.bits & kEntry) || k.src < 0) refuse("slot " + std::to_string(slot) + ", a copy of " + std::to_string(k.src) + " (" + std::to_string(k.bits) + "), written back on some ways only, at " + std::to_string(at));
                l.stem = "copyslot";
                l.slot2 = k.src;
                first.push_back(l);
            } else if (w == kWhole) {
                if (k.src < 0) {
                    wantAllWholeLists();
                    refuse("a whole number of two lists");
                }
                if (k.bits & kEntry) {
                    // As entered on some ways (0.9.50371: Frostfang's BoxTree.refit, `while (m >= 0) { ...; m = above[m] }`, left before the
                    // first way round): what was entered is an int or a byte by itself, not as the list in slot `src` holds them, and that
                    // slot, above the stack's top there, may hold anything: it crashed, one run in 16, half an object left in it by a call.
                    // So the list's items read as ints; those of bytes written to their slot as they are read, where they meet.
                    if (bytesRead.count(k.src)) wantMemory.insert(slot);
                    else wantInts.insert(k.src);
                    refuse("a whole number of a list, as entered on some ways: slot " + std::to_string(slot) + " at " + std::to_string(at));
                }
                l.stem = "storew", l.named = {Reg{slot, CI}}, l.uses = l.named, l.slot2 = k.src;
                first.push_back(l);
            } else if (w == kInt || w == kByte) {
                l.stem = w == kInt ? "storei" : "storeby", l.named = {Reg{slot, CI}}, l.uses = l.named;
                rest.push_back(l);
            } else if (w == kFloat) {
                l.stem = "storef", l.named = {Reg{slot, CF}}, l.uses = l.named;
                rest.push_back(l);
            } else if (w == kBool) {
                if ((k.bits & kEntry) || st.flag != slot) {
                    // Meeting the slot as entered: written to its slot where they meet (memorySlots). One the flag
                    // register gave up for another's: written to its slot as it is made (Ctx::write).
                    if (!memorySlots.count(slot)) wantMemory.insert(slot);
                    refuse("a bool at a way out that the flag register does not hold" + std::string((k.bits & kEntry) ? " (as entered on some ways)" : "") + ": slot " +
                           std::to_string(slot) + " at " + std::to_string(at));
                }
                l.stem = "storeb";
                rest.push_back(l);
            } else {
                // An int the region made meeting an item read from the list in slot `src`, an int or
                // a byte: made again with that list's items read as ints (intLists).
                if (w == (kInt | kWhole) && k.src >= 0 && !intLists.count(k.src)) wantInts.insert(k.src);
                // Items of two lists meeting (2026-11-17, the GIF writer's nearest colours: `c =
                // cells[key]`, else `nearestOf[key]`, else an index found): every list read so.
                if ((w & kWhole) && k.src == -2) wantAllWholeLists();
                // A number in a register meeting a value in memory: written to its slot where they meet. So too an int
                // meeting a float (2026-12-04: Snippy's `v_n is int ? v_n - 1 : v_n is float ? v_n - 1.0 : ...`, fib's
                // argument, at its call's way out), and a copy of a slot meeting a value in memory (fib's `{ v_n }` beside
                // its sum, at its return, of two slots or one; spilled copies each way's). (Not a copy meeting an int alone:
                // `fun fib(n : int) : int => n < 2 ? n : ...`, whose region, so made, calls itself in native code slower
                // than the VM, 74 ms to 28 for fib(30): its return the VM's, so each call goes in and out. In a loop's region
                // it is, 2026-12-04: Snippy's `wo_s = pyIAdd(v_s == K ? wo_s : v_s, t)`, on a branch never taken, at the
                // call's way out; the loop had no region, 3.0 ms to 11.4.)
                // (Nor in a function's region away from a return, 0.9.50277: GridPane.distribute's `var last = start`, a copy of start
                // meeting `last = i` at a way out inside its loop; the whole region was refused, and distribute left from under its
                // callers each time. WW_COPY_MEETS_INT_AS_BEFORE=1: refused.)
                static const bool copyIntAsBefore = std::getenv("WW_COPY_MEETS_INT_AS_BEFORE") != nullptr;
                const bool awayFromReturn = function && !copyIntAsBefore && std::none_of(ins.begin(), ins.end(), [&](const Ins& y) {
                    return y.at == at && (endsFunction(y.op) || y.op == Op::CheckReturn);
                });
                // (A copy meeting a bool too, 0.9.50371: Drift's `if (alighting or o === r or o.gone) { continue }`, the local's bool or a
                // compare's at the way out, for every pair of raiders; the loop had no region. WW_COPY_MEETS_BOOL_VM=1: refused.)
                static const bool copyBoolVm = std::getenv("WW_COPY_MEETS_BOOL_VM") != nullptr;
                if (!copyBoolVm && (w & kCopies) != 0 && (w & kBool) != 0 && (w & ~(kCopies | kBool | kMem)) == 0 && !memorySlots.count(slot)) wantMemory.insert(slot);
                if ((w == (kInt | kMem) || w == (kFloat | kMem) || w == (kByte | kMem) || w == (kBool | kMem) || (w & ~(kInt | kFloat | kMem)) == 0 ||
                     ((w & kCopies) != 0 && ((w & kMem) != 0 || !function || awayFromReturn) && (w & ~(kCopies | kInt | kFloat | kMem)) == 0)) &&
                    !memorySlots.count(slot))
                    wantMemory.insert(slot);
                refuse("slot " + std::to_string(slot) + " of two kinds (" + std::to_string(k.bits) + (k.src != -1 ? ", of slot " + std::to_string(k.src) : std::string()) + (memorySlots.count(slot) ? ", written where they meet" : "") + ") at a way out, at " + std::to_string(at));
            }
        }
        first.insert(first.end(), rest.begin(), rest.end());
        first.insert(first.end(), poisoned.begin(), poisoned.end());
        if (!inParallel(first)) refuse("slots copied from each other at a way out, at " + std::to_string(at));
        return first;
    }
    // Writes of slots at once, as one move of them all: a copy of a slot reads what memory holds there (a slot
    // made a copy of another later is written only where it is made one in fact), so each step that reads a slot
    // (a copy, an item of the list there) goes before any that writes it (2026-12-04: Snippy's `aug[r] = [...]`,
    // pySetItemQ's slow way, whose way out wrote slot 22 with v_r before slot 23 with the new row, a copy of what
    // 22 held: `aug[r]` an int). False where slots are copied from each other.
    static bool inParallel(std::vector<LOp>& ops) {
        auto reads = [](const LOp& l) { return l.stem == "copyslot" || l.stem == "storew" ? l.slot2 : int64_t{-1}; };
        std::vector<LOp> done;
        done.reserve(ops.size());
        std::vector<bool> taken(ops.size(), false);
        while (done.size() < ops.size()) {
            bool any = false;
            for (size_t i = 0; i < ops.size(); i++) {
                if (taken[i]) continue;
                bool waits = false;
                for (size_t j = 0; j < ops.size() && !waits; j++) waits = j != i && !taken[j] && reads(ops[j]) == ops[i].slot;
                if (waits) continue;
                taken[i] = true;
                done.push_back(ops[i]);
                any = true;
            }
            if (!any) return false;
        }
        ops = std::move(done);
        return true;
    }

    // ---- What each instruction does ----

    struct Ctx {
        Region& r;
        int i;
        const Ins& x;
        State s;
        Result out;
        // Whether the steps are made: only once the analysis is done, which follows the states
        // alone (the steps of its every time round were most of its time).
        bool lowering = true;
        LOp scratch;

        // The region leaves for the VM at this instruction, where a step cannot do its part.
        int exitHere() { return exitTo(x.at, s); }
        int exitTo(uint32_t at, const State& st) {
            if (!lowering) return 0;
            out.exits.push_back(ExitPoint{at, st, {}, {}, false, -1});  // what it writes back, worked out once the analysis is done
            return static_cast<int>(out.exits.size()) - 1;
        }
        // A step that may leave for the VM, which then does the instruction (and the rest of the
        // time round).
        void leaves(LOp& l) {
            l.exit = exitHere();
            if (lowering) out.exits.back().miss = true;
        }
        LOp& op(std::string_view stem, std::initializer_list<Reg> named = {}, std::initializer_list<Reg> uses = {},
                std::initializer_list<Reg> defs = {}) {
            if (!lowering) {
                // What go() looks at, the analysis and the steps alike.
                scratch.stem = stem;
                scratch.defs = defs;
                return scratch;
            }
            out.ops.push_back(LOp{});
            LOp& l = out.ops.back();
            l.stem = stem;
            l.named = named;
            l.uses = uses;
            l.defs = defs;
            return l;
        }
        void go(uint32_t target, const State& given, LOp& jumpingOp) {
            auto found = r.index.find(target);
            LOp* at = &jumpingOp;
            State st = given;
            // A jump that may not be taken, to where a number in a register and the slot as memory holds
            // it meet (a slot of memorySlots): the number written to its slot before the jump, as a fall
            // and a jump do (2026-12-03: keepFew's `if (kept.size == 1000)` jumping on past the VM's
            // `clear()`, `i` in a register one way and as entered the other). Only a jump's step alone ("j..."),
            // its caller done with it: not a loop's jump back (its case spills before its step), nor a step that
            // makes a number as it jumps or leaves afterwards (an iteration's).
            if (found != r.index.end() && !jumpingOp.stem.empty() && jumpingOp.stem[0] == 'j' && spillsAt(found->second)) {
                bool made = false;
                for (const int slot : r.memorySlots)
                    for (const Reg& d : jumpingOp.defs) made = made || d.slot == slot;
                if (!made) {
                    const bool inOps = lowering && !out.ops.empty() && at >= out.ops.data() && at < out.ops.data() + out.ops.size();
                    const size_t where = inOps ? static_cast<size_t>(at - out.ops.data()) : 0;
                    const size_t before = out.ops.size();
                    st = spilled(found->second, given);
                    if (inOps && out.ops.size() > before) {
                        std::rotate(out.ops.begin() + static_cast<std::ptrdiff_t>(where), out.ops.begin() + static_cast<std::ptrdiff_t>(before), out.ops.end());
                        at = &out.ops[where + (out.ops.size() - before)];
                    }
                }
            }
            LOp& jumping = *at;
            if (found == r.index.end() || r.outside.count(found->second)) {
                jumping.jumpExit = exitTo(target, st);
            } else if (r.untaken(i, found->second)) {
                // A branch the counted rounds never took (emitter plan part 9): a miss, the code there the VM's; taken
                // often, the regions made again, which then count it.
                jumping.jumpExit = exitTo(target, st);
                if (lowering) out.exits.back().miss = out.exits.back().remakes = true;
            } else if (r.resumed.count(found->second)) {
                jumping.jumpExit = exitTo(target, st);
                if (lowering) out.exits.back().toEntry = found->second;
                r.jumpsIn.emplace(i, found->second);
                r.cameBy(found->second, asInMemory(st));
            } else {
                jumping.jumpTo = found->second;
                out.edges.push_back(Edge{found->second, st});
            }
        }
        // Whether a jump to instruction `to` goes on in the region (not out, nor to a way in), where a
        // number of memorySlots would be written to its slot (spilled).
        bool spillsAt(int to) {
            return !r.memorySlots.empty() && !r.outside.count(to) && !r.untaken(i, to) && !r.resumed.count(to) && r.jumpedTo(to);
        }
        // On the way into instruction `to`, where a jump goes too: a number the region holds in a
        // register, in a slot of memorySlots, written to its slot, which then holds it (2026-11-16).
        State spilled(int to, const State& st) {
            if (r.memorySlots.empty() || !r.jumpedTo(to)) return st;
            State t = st;
            // (Made as one move of them all, inParallel, as a way out's are; 2026-12-04.)
            std::vector<LOp> writes;
            std::set<int> written;
            auto add = [&](const char* stem, int slot, int64_t from, std::vector<Reg> regs) {
                LOp l;
                l.stem = stem;
                l.named = regs;
                l.uses = std::move(regs);
                l.slot = slot;
                l.slot2 = from;
                writes.push_back(std::move(l));
                written.insert(slot);
            };
            for (const int slot : r.memorySlots) {
                if (slot >= t.top) continue;
                const K k = t.kind(slot);
                const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
                const Reg reg{slot, w == kFloat ? CF : CI};
                if (w == kWhole && k.src >= 0) {
                    // An item read from the list in slot `src`, an int or a byte as that list holds them,
                    // written as a way out writes it (2026-12-03: the colour kernels' `c = cells[i]`).
                    add("storew", slot, k.src, {reg});
                    t.kinds[slot] = K{kMem};
                    continue;
                }
                if ((w == kCopy || w == kCopyI || w == kCopyF) && k.src >= 0 && k.src < t.top) {
                    // A copy of another slot (2026-12-03: toww's executeOp, meeting a call's result): copied, as a way out does.
                    add("copyslot", slot, k.src, {});
                    t.kinds[slot] = K{kMem};
                    continue;
                }
                if (w == kBool && t.flag == slot) {
                    // A bool the flag register holds (2026-12-03: toww's runFast, Snippy's pyBind).
                    add("storeb", slot, 0, {});
                    t.kinds[slot] = K{kMem};
                    t.flag = -1;
                    continue;
                }
                if (w != kInt && w != kFloat && w != kByte) continue;
                add(w == kInt ? "storei" : w == kFloat ? "storef" : "storeby", slot, 0, {reg});
                t.kinds[slot] = K{kMem};
            }
            // A copy elsewhere of a slot so written, of what memory held there: made a copy in fact first, as
            // writeMemory makes one.
            std::vector<std::pair<int, int>> copies;
            for (auto& [y, k] : t.kinds) {
                if (y >= t.top || written.count(y) || k.src < 0 || !written.count(k.src) || (k.bits & (kCopies | kWhole)) == 0) continue;
                if ((k.bits & ~kCopies) == 0) {
                    copies.emplace_back(y, k.src);
                    k = K{kMem};
                } else {
                    k.bits = static_cast<uint16_t>(k.bits | kInt | kFloat);  // two kinds: read by the VM
                }
            }
            for (const auto& [y, from] : copies) add("copyslot", y, from, {});
            if (!inParallel(writes)) refuse("slots copied from each other where a jump meets the region's way on");
            if (lowering)
                for (LOp& l : writes) out.ops.push_back(std::move(l));
            return t;
        }
        void fall(const State& given) {
            const State st = spilled(i + 1, given);
            if (!r.outside.count(i + 1) && r.untaken(i, i + 1)) {
                // On to an instruction the counted rounds never came to this way (part 9: the other side of a
                // branch the only one taken): a miss, as a jump never taken is.
                op("jump").jumpExit = exitTo(r.ins[static_cast<size_t>(i) + 1].at, st);
                if (lowering) out.exits.back().miss = out.exits.back().remakes = true;
                out.fallsThrough = false;
                return;
            }
            if (r.outside.count(i + 1)) {
                // On into a loop left out: a way out to the VM there.
                op("jump").jumpExit = exitTo(r.ins[static_cast<size_t>(i) + 1].at, st);
                out.fallsThrough = false;
                return;
            }
            if (r.resumed.count(i + 1)) {
                out.fallExit = exitTo(r.ins[static_cast<size_t>(i) + 1].at, st);
                if (lowering) out.exits.back().toEntry = i + 1;
                else out.fallExit = -1;
                r.cameBy(i + 1, asInMemory(st));
            } else {
                out.edges.push_back(Edge{i + 1, st});
            }
        }

        // A slot read as an int or a float: its register. Where the region has not written it
        // and only guesses what it holds (`checked`), the slot's kind is checked first, and the
        // VM does the instruction where the guess is wrong.
        Reg read(int slot, Cls cls, bool checked) {
            // A copy of a slot as entered: that slot's register; or as memory holds it.
            if (const K k = s.kind(slot); k.bits == kCopy && k.src >= 0 && (s.kind(k.src).bits == kEntry || inMemory(s.kind(k.src)))) slot = k.src;
            if (inMemory(s.kind(slot))) {
                if (checked) {
                    LOp& l = op(cls == CI ? "chki" : "chkf");
                    l.slot = slot;
                    leaves(l);
                }
                op(cls == CI ? "loadi" : "loadf", {Reg{slot, cls}}, {}, {Reg{slot, cls}}).slot = slot;
                return Reg{slot, cls};
            }
            const int known = classOf(s.kind(slot));
            if (known >= 0) {
                if (known != cls) island();
                return Reg{slot, cls};
            }
            if (known == -2) island();
            if (checked) {
                LOp& l = op(cls == CI ? "chki" : "chkf");
                l.slot = slot;
                leaves(l);
            }
            return Reg{slot, cls};
        }
        // The class an operand of an untyped instruction is read as: what the region knows, or
        // the typed instructions' guess.
        Cls guess(int slot) {
            if (const K k = s.kind(slot); k.bits == kCopy && k.src >= 0 && (s.kind(k.src).bits == kEntry || inMemory(s.kind(k.src)))) slot = k.src;
            const int known = inMemory(s.kind(slot)) ? -1 : classOf(s.kind(slot));
            if (known >= 0) return static_cast<Cls>(known);
            if (known == -2) island();
            auto h = r.hints.find(slot);
            // (Nor where they say both, 0.9.50382: slots are shared and hints go along with moves, so that `w = fastest`, where w's slot holds a
            // whole number elsewhere in the function, had `fastest` used as both, and `-fastest` the VM's each time round. Then what the
            // slot's own uses say, or as entered. WW_MIXED_HINTS_VM=1: as before.)
            const auto oneKind = [](uint16_t k) { return k == kInt || k == kFloat; };
            if (h != r.hints.end() && !mixedHintsVm() && !oneKind(h->second))
                if (const auto own = r.ownHints.find(slot); own != r.ownHints.end() && oneKind(own->second)) h = own;
            if (h == r.hints.end() || (!mixedHintsVm() && !oneKind(h->second))) {
                // No typed instruction says (a value only shifted, say): as entered, what the
                // frame holds now, where the region is made; checked where it is read, as a hint.
                if (s.kind(slot).bits == kEntry || inMemory(s.kind(slot))) {
                    const int now = r.numberClass(slot);
                    if (now >= 0) return static_cast<Cls>(now);
                }
                island();
            }
            if (h->second == kInt) return CI;
            if (h->second == kFloat) return CF;
            island();
        }
        void write(int slot, K k) {
            s.kinds[slot] = k;
            if (k.bits == kBool) s.flag = slot;
            else if (s.flag == slot) s.flag = -1;
            // A bool the flag register may give up before a way out needs it (memorySlots, 2026-12-03: toww's
            // runFast, refused for a bool at a way out the flag no longer held): written to its slot at once, and
            // read from there; the flag holds it still.
            // (A copy of what the slot held made in fact before it, as writeMemory's, 0.9.50371: Snippy's `xs + [-x for x in xs]`, the
            // list moved down from the slot the next test's bool was then written to, read there as the bool.)
            if (k.bits == kBool && r.memorySlots.count(slot)) {
                copiesMade(slot);
                op("storeb").slot = slot;
                s.kinds[slot] = K{kMem};
            }
        }
        // A slot about to be written in memory (an item, a field): a copy of it still wanted is
        // made a copy in fact first, in its own slot; a whole number read from the list there is
        // no longer told int or byte by it.
        void writeMemory(int slot) {
            copiesMade(slot);
            write(slot, K{kMem});
        }
        void copiesMade(int slot) {
            for (auto& [y, k] : s.kinds) {
                if (y == slot || y >= s.top) continue;
                if ((k.bits & (kCopies | kWhole)) == 0 || k.src != slot) continue;
                if ((k.bits & ~kCopies) == 0) {
                    LOp& l = op("copyslot");
                    l.slot = y;
                    l.slot2 = slot;
                    k = K{kMem};
                } else {
                    k.bits = static_cast<uint16_t>(k.bits | kInt | kFloat);  // two kinds: read by the VM
                }
            }
        }
        // For a step that writes `slot` after its ways out (2026-11-16: has, setadd, mapget, idxv):
        // the copies of it elsewhere made first, as writeMemory does, but the slot itself as it was
        // on the step's way out, where the VM, doing the instruction again, may read it (the call's
        // result slot, the set itself pushed there: GC stress found the VM reading a stale bool).
        void writeMemoryLater(int slot) {
            const K before = s.kind(slot);
            const bool had = s.kinds.find(slot) != s.kinds.end();
            const int flag = s.flag;
            writeMemory(slot);
            if (had) s.kinds[slot] = before;
            else s.kinds.erase(slot);
            s.flag = flag;
        }
        // Whether another slot below the top is a copy of `slot`, or a whole number read from the
        // list there: what a step writing the slot in place of writeMemory leaves out.
        bool copiedElsewhere(int slot) const {
            for (const auto& [y, k] : s.kinds)
                if (y != slot && y < s.top && (k.bits & (kCopies | kWhole)) != 0 && k.src == slot) return true;
            return false;
        }
        // The slot an object is read from: the slot itself, as entered, or the one it copies.
        int objectSlot(int slot) {
            const K k = s.kind(slot);
            if (k.bits == kEntry || inMemory(k)) return slot;
            if ((k.bits & ~kCopies) == 0 && k.src >= 0) return k.src;
            island();
        }
        // The flag register holding slot `slot`'s bool: as it is, or read from the slot. `kept`: a slot the step does not take from
        // the stack's top, a local of the program's maybe: it holds the bool still, and stays what it was (0.9.50381: `val inside =
        // ...` before a loop and `!inside` in it, held by the flag register from then on by its kind, met itself as entered as the loop
        // came round, and was the VM's: JadeGate's cube mesher's every hot loop. WW_FLAG_KEPT_VM=1: as before).
        void flagOf(int slot, bool kept = false) {
            const K k = s.kind(slot);
            if (k.bits == kBool && s.flag == slot) return;
            // A copy of a slot as entered (GET_LOCAL of a parameter, 2026-12-07: toww's `(isCall or isInt)` in
            // VirtualMachine.afterInstruction, where AND and OR were the VM's and the region, called from runFast, left
            // there on every call and was dropped): the flag loaded from where the copy reads, checked a bool there; the
            // copy stays one (its way out writes it from there). WW_FLAG_COPIES_VM=1: as before, the VM's.
            static const bool copiesVm = std::getenv("WW_FLAG_COPIES_VM") != nullptr;
            if (!copiesVm && k.bits == kCopy && k.src >= 0 && (s.kind(k.src).bits == kEntry || inMemory(s.kind(k.src)))) {
                LOp& l = op("loadflag");
                l.slot = k.src;
                leaves(l);
                s.flag = slot;
                return;
            }
            if (k.bits != kEntry && !inMemory(k)) {
                // (WW_TRACE_FLAGOF=1, 2026-12-07: why a bool's test was the VM's, toww's `(isCall or isInt)`.)
                static const bool traceFlag = std::getenv("WW_TRACE_FLAGOF") != nullptr;
                if (traceFlag)
                    std::fprintf(stderr, "flagOf %s %u: slot %d bits %d src %d flag %d (src bits %d)\n", r.f.name.c_str(), x.at, slot,
                                 static_cast<int>(k.bits), static_cast<int>(k.src), s.flag, k.src >= 0 ? static_cast<int>(s.kind(k.src).bits) : -1);
                r.boolMeets(slot, k.bits);
                island();
            }
            LOp& l = op("loadflag");
            l.slot = slot;
            leaves(l);
            s.flag = slot;
            static const bool keptVm = std::getenv("WW_FLAG_KEPT_VM") != nullptr;
            if (kept && !keptVm) return;
            // (One the flag register may give up before a way out needs it (memorySlots): its slot, which holds it, read
            // as a bool from now on: kMem.)
            s.kinds[slot] = r.memorySlots.count(slot) ? K{kMem} : K{kBool};
        }
        int64_t intConstant(int k) {
            const Value& v = r.constant(k);
            if (!(v.isInt() || v.isByte())) island();
            return v.as.i;
        }
        // A slot's value as a number of class `cls`, in a register: what the region made there,
        // or what memory holds as entered (the slot's own, or the one a copy is of), checked to be
        // that (`exact`: an int, not a byte, as the VM's quick ways ask).
        Reg number(int slot, Cls cls, bool exact) {
            const K k = s.kind(slot);
            int from = -1;
            if ((k.bits == kCopy || k.bits == kCopyI || k.bits == kCopyF) && k.src >= 0 && (s.kind(k.src).bits == kEntry || inMemory(s.kind(k.src))))
                from = k.src;
            else if (k.bits == kEntry || inMemory(k)) from = slot;
            if (from >= 0) {
                LOp& l = op(cls == CF ? "chkf" : exact ? "chkint" : "chki");
                l.slot = from;
                leaves(l);
                // Written in memory by the region: loaded here (as entered, its register is loaded
                // where the region is entered).
                if (inMemory(s.kind(from))) op(cls == CI ? "loadi" : "loadf", {Reg{from, cls}}, {}, {Reg{from, cls}}).slot = from;
                return Reg{from, cls};
            }
            if (classOf(k) != cls) island();
            if (exact && cls == CI && k.bits == kWhole && k.src >= 0) {
                // Read from a list or bytes: an int where the object is no bytes.
                LOp& l = op("chklist");
                l.slot = k.src;
                leaves(l);
                return Reg{slot, cls};
            }
            if (exact && cls == CI && (k.bits & ~kEntry) != kInt) island();
            return Reg{slot, cls};
        }
    };

    // What the table in a slot likely is, as the region is made (the frame's, a global read, or the
    // local it was pushed from): a map's or a set's ObjType; String for anything else (2026-11-16,
    // sets-maps-plan). A guess the steps check.
    ObjType tableKind(const State& s, int slot, int i) const {
        for (const int at : {slot, pushedLocal(i, slot)}) {
            if (at < 0) continue;
            const Value* const v = knownValue(s, at);
            if (v != nullptr && (v->isObjType(ObjType::Map) || v->isObjType(ObjType::Set))) return v->as.obj->type;
        }
        return ObjType::String;
    }
    // A step looking a key up (mapget, has: sets-maps-plan part 1): the key a constant (stem + "k",
    // the constant's address in ww_ki), a whole number the region holds in an int register (stem +
    // "i"), or a value in a slot (stem + "v", the slot in ww_ki).
    LOp& keyStep(Ctx& c, const char* stem, bool isConstant, int k) {
        if (isConstant) {
            LOp& l = c.op(std::string(stem) + "k");
            l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(&constant(k)));
            return l;
        }
        const K kk = c.s.kind(k);
        if (kk.bits != 0 && (kk.bits & ~(kInt | kCopyI | kWhole)) == 0) {
            const Reg key = c.read(k, CI, false);
            return c.op(std::string(stem) + "i", {key}, {key});
        }
        LOp& l = c.op(std::string(stem) + "v");
        l.ki = c.objectSlot(k);
        return l;
    }

    // The slot whose memory holds what slot `slot` holds, for a step that gives it to the VM's way
    // (mapset, setadd: sets-maps-plan part 2): the slot itself as entered or written there, the
    // one it copies, or, where the region holds it in a register (an int, a float, a bool in the
    // flag), the slot with it written there first.
    // The slot's value in memory in that very slot (0.9.50277, mklistn: the items a step reads one after the other): where memorySlot finds
    // it in another (a copy of a variable, as entered), copied there.
    void inOwnSlot(Ctx& c, int slot) {
        const int from = memorySlot(c, slot);
        if (from == slot) return;
        LOp& l = c.op("copyslot");
        l.slot = slot;
        l.slot2 = from;
        c.s.kinds[slot] = K{kMem};
    }
    int memorySlot(Ctx& c, int slot) {
        const K k = c.s.kind(slot);
        if (k.bits == kEntry || inMemory(k)) return slot;
        if ((k.bits & ~kCopies) == 0 && k.src >= 0 && (c.s.kind(k.src).bits == kEntry || inMemory(c.s.kind(k.src)))) return k.src;
        if (k.bits == kInt || k.bits == kFloat || k.bits == kByte || k.bits == kCopyI || k.bits == kCopyF) {
            const Cls cls = k.bits == kFloat || k.bits == kCopyF ? CF : CI;
            const Reg r = c.read(slot, cls, false);
            c.op(k.bits == kByte ? "storeby" : cls == CF ? "storef" : "storei", {r}, {r}).slot = slot;
            c.s.kinds[slot] = K{kMem};
            return slot;
        }
        if (k.bits == kBool && c.s.flag == slot) {
            c.op("storeb").slot = slot;
            c.s.kinds[slot] = K{kMem};
            return slot;
        }
        // (An int on one way here and the value as entered on another, 0.9.50297: strings' `t[j]` of a `while` loop's j: read as an int,
        // checked where it is the value entered, and stored.)
        if (k.bits == (kEntry | kInt)) {
            const Reg r = c.read(slot, CI, true);
            c.op("storei", {r}, {r}).slot = slot;
            c.s.kinds[slot] = K{kMem};
            return slot;
        }
        island();
    }

    Result transfer(int i, const State& start, bool lowering = true) {
        const Ins& x = ins[static_cast<size_t>(i)];
        Ctx c{*this, i, x, start, {}, true, {}};
        c.lowering = lowering;
        try {
            step(c);
        } catch (const Island&) {
            static const bool trace = std::getenv("WW_TRACE_ISLANDS") != nullptr;
            if (trace)
                std::fprintf(stderr, "  island: %s at %u (%s), first slots %d:%d %d:%d, regions.cpp:%u\n", opName(x.op), x.at, f.name.c_str(), x.o[0],
                             start.kind(x.o[0]).bits, x.o[1], start.kind(x.o[1]).bits, static_cast<unsigned>(islandLine));
            Result out;
            out.island = true;
            out.fallsThrough = false;
            // The VM's call right after a WITH_FRAME_DESTINATION the region left out (0.9.5234): the VM goes on from
            // that instead, so the call is given its place as before (bench/layout_values.ww's Node.sizes, which left at
            // its call of Sizes(...) and, given no place, made its value elsewhere: 7% slower). The step changes nothing
            // the region holds, so the state here is the state there.
            // So too after a WITH_DESTINATION_AT, which a region leaves out where its call is one (0.9.5235: std's
            // __parallelReplace, `items[index] = transform(item)`, the lambda given no place by the VM's call and its value
            // made in a box, which SET_INDEX then copied in). WW_DEST_AT_EXIT_AS_BEFORE=1: from the call, as before.
            // And after a WITH_REF_RESULT (0.9.50277), so that a Ref the VM's call gives back is kept where it is, not boxed.
            static const bool destAtAsBefore = std::getenv("WW_DEST_AT_EXIT_AS_BEFORE") != nullptr;
            uint32_t from = x.at;
            if (i > 0 && ins[static_cast<size_t>(i - 1)].next == x.at && !jumpedTo(i) &&
                ((!frameDestinationVm() && ins[static_cast<size_t>(i - 1)].op == Op::WithFrameDestination) ||
                 (!destAtAsBefore && ins[static_cast<size_t>(i - 1)].op == Op::WithDestinationAt) ||
                 (!refResultVm() && ins[static_cast<size_t>(i - 1)].op == Op::WithRefResult)))
                from = ins[static_cast<size_t>(i - 1)].at;
            out.exits.push_back(ExitPoint{from, start, {}, {}, false, -1});
            out.ops.push_back(LOp{});
            out.ops.back().stem = "jump";
            out.ops.back().jumpExit = 0;
            // A return or a throw, or on the straight way to one (the exception made, B2): the VM
            // goes on from here and never comes back into the loop.
            // (Not a call the SSA tier makes itself, part 6: there the region goes on after it.)
            if ((endsFunction(x.op) || endingAt(i)) && calls.count(i) == 0 && likelyCalls.count(i) == 0) {
                out.ends = true;
                return out;
            }
            // The VM comes back in after it, or where it jumps.
            out.resumes.push_back(i + 1);
            if (const int t = targetOperand(x.op); t > 0 && static_cast<int>(kOpBytes) + (t - 1) + 4 <= static_cast<int>(x.next - x.at - kThreaded)) {
                auto to = index.find(static_cast<uint32_t>(i32(x, t - 1)));
                if (to != index.end()) out.resumes.push_back(to->second);
            }
            return out;
        }
        if (lowering) c.out.after = c.s;
        return std::move(c.out);
    }

    // A value of the value type `boxed` made from its header (2026-11-15): in a box, or in the
    // frame's place `place` (WithPlace's) where it is not -1, into slot `a`, where slot `callee`
    // holds the class. `arg(k)` gives part k: its slot, or a constant's number where the second
    // is true. Each part read as its field's kind (checked where the region only guesses it),
    // the box made (mkbox: the VM's where a collection is due) or the place made ready (mkplace),
    // then each field written into it.
    // The bare name of constant `nameAt` no member of the object the function runs on, as the VM
    // finds it as the region is made (GlobalsSeen::noMember, by its class alone): the step that
    // checks it still is (nomember: the object of that class, no Table's keys changed since),
    // where the VM does the instruction otherwise. Anything else, the instruction the VM's.
    void noMemberHere(Ctx& c, int nameAt) {
        const Value& name = constant(nameAt);
        const Value* const held = frameAt(0);
        if (!name.isObjType(ObjType::String) || held == nullptr || c.s.kind(0).bits != kEntry || hasImplicitFirst()) island();
        const Value& self = *held;
        bool none = false;  // (as VM::noMemberForRegion found it, as the regions were asked for)
        for (const auto& [named, no] : seen->noMember) none = none || (named == asString(name) && no);
        if (!(self.isObjType(ObjType::Instance) || self.isObjType(ObjType::Value)) || !none) island();
        LOp& check = c.op("nomember");
        check.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(classOf(self)));
        check.ret = static_cast<int64_t>(tableKeysChanged.load(std::memory_order_relaxed));
        c.leaves(check);
    }
    // A small value's bytes (madeValue's class) in a register, from its parts (`arg(k)`: a slot, or a constant's number):
    // the one int itself, read as an int (checked where the region only guesses it), or the bytes put together.
    template <typename Arg>
    Reg smallBits(Ctx& c, const ObjClass* cls, int argc, Arg arg) {
        const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
        const Reg acc{kScratchI, CI};
        if (smallOfInt(cls, layout, argc)) {
            const auto [xk, isConstant] = arg(0);
            if (!isConstant) return c.number(xk, CI, true);
            const Value& v = constant(xk);
            if (!v.isInt()) island();
            c.op("setik", {acc}, {}, {acc}).ki = v.as.i;
            return acc;
        }
        uint64_t bits = 0;
        std::vector<std::pair<Reg, int>> parts;  // a byte's register, and its offset
        for (int k = 0; k < argc; k++) {
            const ValueField* field = headerFieldOf(cls, layout, k);
            if (field == nullptr) island();
            const auto [xk, isConstant] = arg(k);
            if (isConstant) {
                const int64_t v = c.intConstant(xk);
                if (v < 0 || v > 255) island();
                bits |= static_cast<uint64_t>(v) << (8 * field->offset);
            } else {
                // A byte; or a whole number of a list (an item of bytes, mapChannels' table
                // read, 2026-11-13), checked to be one first, the VM's where it is not.
                if (c.s.kind(xk).bits != kByte && c.s.kind(xk).bits != kWhole) island();
                const Reg part = c.read(xk, CI, false);
                if (c.s.kind(xk).bits == kWhole) c.leaves(c.op("chkbyte", {part}, {part}));
                parts.emplace_back(part, static_cast<int>(field->offset));
            }
        }
        c.op("setik", {acc}, {}, {acc}).ki = static_cast<int64_t>(bits);
        for (const auto& [reg, offset] : parts) c.op("packb", {acc, reg}, {acc, reg}, {acc}).ki = 8 * offset;
        return acc;
    }
    // The object made in slot `a` (emitter plan part 8): each argument read as its field's kind, the object
    // made (mkobj: the VM's where a collection is due), its arguments' fields written into it.
    template <typename Arg>
    void makeObject(Ctx& c, const native::ObjectPlan* plan, int a, int callee, Arg arg) {
        struct Given {
            const native::ObjectPlan::Argument* field;
            const Value* constant;
            int slot;
        };
        std::vector<Given> values;
        struct Part {
            uint32_t offset;
            bool isFloat;
            Reg reg;
            bool constant;
            Value value;
        };
        std::vector<Part> parts;
        for (const native::ObjectPlan::Argument& given : plan->arguments) {
            const auto [xk, isConstant] = arg(given.argument);
            if (given.declared != nullptr) {
                const Value* const at = isConstant ? &constant(xk) : nullptr;
                // (A constant checked here, by the plainest of its field's types; a slot's as the code runs.)
                if (at != nullptr) {
                    const FieldDecl& d = *static_cast<const FieldDecl*>(given.declared);
                    const bool fits = d.type == 0 ? !at->isNull() || true : at->isNull() ? (d.type & kTypeNullable) != 0
                                                                                        : (d.type & kTypeMask) == kTypeString && at->isString();
                    if (!fits) island();
                }
                values.push_back(Given{&given, at, isConstant ? -1 : c.objectSlot(xk)});
                continue;
            }
            if (isConstant) {
                const Value& v = constant(xk);
                if (given.isFloat ? !v.isFloat() : !v.isInt()) island();
                parts.push_back(Part{given.offset, given.isFloat, Reg{}, true, v});
            } else {
                parts.push_back(Part{given.offset, given.isFloat, c.number(xk, given.isFloat ? CF : CI, true), false, {}});
            }
        }
        c.writeMemoryLater(a);
        if (!values.empty()) {
            // (The class first: the fields' declarations are its.)
            LOp& cls = c.op("objcls");
            cls.slot = callee;
            cls.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(plan->cls));
            c.leaves(cls);
            for (const Given& g : values) {
                if (g.constant != nullptr) continue;
                LOp& fits = c.op("fitsv");
                fits.slot = g.slot;
                fits.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(g.field));
                c.leaves(fits);
            }
            // (Kept before the object is made: it may be made into the slot one is read from.)
            for (const Given& g : values) {
                LOp& keep = c.op(g.constant != nullptr ? "cellk" : "cellv");
                keep.slot = g.field->cell;
                if (g.constant != nullptr) keep.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(g.constant));
                else keep.slot2 = g.slot;
            }
        }
        LOp& made = c.op("mkobj");
        made.slot = callee;
        made.slot2 = a;
        made.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(plan));
        c.leaves(made);
        c.write(a, K{kMem});
        noteMade(c.s, a, static_cast<const ObjClass*>(plan->cls));
        for (const Part& p : parts) {
            Reg r = p.reg;
            if (p.constant) {
                r = p.isFloat ? Reg{kScratchF, CF} : Reg{kScratchI, CI};
                if (p.isFloat) c.op("setfk", {r}, {}, {r}).kf = p.value.as.d;
                else c.op("setik", {r}, {}, {r}).ki = p.value.as.i;
            }
            LOp& l = c.op(p.isFloat ? "boxf" : "boxi", {r}, {r});
            l.slot = a;
            l.ki = static_cast<int64_t>(p.offset) - static_cast<int64_t>(layout::kValueData);
        }
        for (const Given& g : values) {
            if (g.field->inlined != nullptr) {  // (a value kept inside it, 0.9.50277: its bytes copied in)
                LOp& l = c.op("boxiv");
                l.slot = a;
                l.slot2 = g.field->cell;
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(g.field));
                continue;
            }
            LOp& l = c.op("boxc");
            l.slot = a;
            l.slot2 = g.field->cell;
            l.ki = static_cast<int64_t>(g.field->offset) - static_cast<int64_t>(layout::kValueData);
        }
    }
    // Whether the call at `i` comes right after a WITH_FRAME_DESTINATION native code left out, in a function given a place
    // for its result (0.9.5234): what it makes, made in that place (mkdest), unless WW_DEST_VALUES_VM=1, where the
    // WITH_FRAME_DESTINATION before a value made in a box is the VM's (the trial before mkdest).
    bool afterFrameDestination(int i) const {
        return i > 0 && !frameDestinationVm() && !destValuesVm() && (f.typeArgs & kTakesDestination) != 0 &&
               ins[static_cast<size_t>(i - 1)].op == Op::WithFrameDestination && ins[static_cast<size_t>(i - 1)].next == ins[static_cast<size_t>(i)].at &&
               !const_cast<Region*>(this)->jumpedTo(i);
    }
    // Whether the call at `i` comes right after a WITH_REF_RESULT native code left out (0.9.50277): given an undefined dest
    // (CallInfo::keptDest), as the VM gives it.
    bool afterRefResult(int i) const {
        return i > 0 && !refResultVm() && ins[static_cast<size_t>(i - 1)].op == Op::WithRefResult &&
               ins[static_cast<size_t>(i - 1)].next == ins[static_cast<size_t>(i)].at && !const_cast<Region*>(this)->jumpedTo(i);
    }
    // The same right after a WITH_PLACE (0.9.50277): the call given no place, its result copied into the place by the SET_PLACE after.
    bool afterPlace(int i) const {
        return i > 0 && !placeCallsVm() && ins[static_cast<size_t>(i - 1)].op == Op::WithPlace &&
               ins[static_cast<size_t>(i - 1)].next == ins[static_cast<size_t>(i)].at && !const_cast<Region*>(this)->jumpedTo(i);
    }
    // The slot holding the place a WITH_DESTINATION_AT right before the call at `i` gives it for its result (0.9.5235: std's
    // __parallelReplace, `items[index] = transform(item)`, the item PLACE_INDEX made a place of), which a native call gives
    // the callee as its dest (CallInfo::destSlot); -1 for none, or with WW_PASS_DEST=0. (`s` the state at the call: the top
    // there is the top at WITH_DESTINATION_AT, which moves nothing, and which the translator gives none.)
    int destAtSlot(const State& s, int i) const {
        if (i <= 0 || !passDestOn()) return -1;
        const Ins& w = ins[static_cast<size_t>(i - 1)];
        if (w.op != Op::WithDestinationAt || w.next != ins[static_cast<size_t>(i)].at || const_cast<Region*>(this)->jumpedTo(i)) return -1;
        const int slot = s.top - u8(w, 0) - 1;
        return slot < 0 ? -1 : slot;
    }
    template <typename Arg>
    void makeValue(Ctx& c, const ObjClass* boxed, int place, int a, int callee, int argc, Arg arg) {
        State& s = c.s;
        const ValueLayout* const layout = boxed->layout.load(std::memory_order_acquire);
        struct Part {
            const ValueField* field;
            Reg reg;
            bool constant;
            Value value;
            int slot = -1;  // (a Nested field's: the slot its value is read from, in memory, 0.9.50277)
        };
        std::vector<Part> parts;
        for (int k = 0; k < argc; k++) {
            const ValueField* field = headerFieldOf(boxed, layout, k);
            const auto [xk, isConstant] = arg(k);
            // A field of another value type (0.9.50277: jade_layout's `Sizes(pref, pref, Size(...))` in Label.sizes, which left there at
            // every call from native code): its value read where it is (a Ref to a place, a box), in memory, and copied in by the VM's
            // code (dstv, RegionShared::writeField), which checks its class.
            if (field->kind == ValueField::Nested) {
                const int at = isConstant ? -1 : memorySlot(c, xk);
                if (at < 0) island();
                // (dstv's way out puts back the class; where the result's slot is another, one of the arguments, the VM's.)
                if (dstvPutBack() && a != callee) for (int j = 0; j < argc; j++) if (!arg(j).second && arg(j).first == a) island();
                parts.push_back(Part{field, Reg{}, false, {}, at});
                continue;
            }
            const bool isFloat = field->kind == ValueField::Float || float32Field(*field), isByte = field->kind == ValueField::Narrow && !isFloat;
            if (isConstant) {
                const Value& v = constant(xk);
                if (isFloat ? !v.isFloat() : !(v.isInt() || v.isByte())) island();
                if (isByte && (v.as.i < 0 || v.as.i > 255)) island();
                parts.push_back(Part{field, Reg{}, true, v});
            } else if (isByte) {
                if (s.kind(xk).bits != kByte && s.kind(xk).bits != kWhole) island();
                const Reg part = c.read(xk, CI, false);
                if (s.kind(xk).bits == kWhole) c.leaves(c.op("chkbyte", {part}, {part}));
                parts.push_back(Part{field, part, false, {}});
            } else {
                parts.push_back(Part{field, c.number(xk, isFloat ? CF : CI, !isFloat), false, {}});
            }
        }
        if (place >= 0) madeInPlace[c.i] = MadeInPlace{place, boxed, a};
        // The callee's slot (where the value goes) as it was on the step's way out, where the
        // VM, making it again, reads the class.
        c.writeMemoryLater(a);
        // Right after a WITH_FRAME_DESTINATION left out, in a function given a place for its result: made there (mkdest,
        // 0.9.5234), as the VM makes it, or in a box where the place cannot take it.
        const bool toDest = place < 0 && afterFrameDestination(c.i);
        LOp& made = c.op(toDest ? "mkdest" : place >= 0 ? "mkplace" : "mkbox");
        made.slot = callee;
        made.slot2 = a;
        made.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(boxed));
        made.ret = toDest ? static_cast<int64_t>(layout->size) : place;
        c.leaves(made);
        c.write(a, K{kMem});
        for (const Part& p : parts) {
            if (p.field->kind == ValueField::Nested) {
                LOp& l = c.op("dstv");
                l.slot = a;
                l.slot2 = p.slot;
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(p.field));
                l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(boxed));
                c.leaves(l);
                // Leaving here, the VM makes the call again, which reads the class where mkdest has written the value
                // (2026-12-10, o-leave-sizes-amd: "cannot call a value of type Sizes" under WW_NATIVE_LEAVE, and so wherever
                // writeField refuses): the class put back. WW_DSTV_PUT_BACK=0: as before.
                if (c.lowering && a == callee && dstvPutBack()) {
                    LOp put;
                    put.stem = "setobj";
                    put.slot = a;
                    put.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(boxed));
                    c.out.exits.back().also.push_back(put);
                }
                continue;
            }
            const bool isFloat = p.field->kind == ValueField::Float || float32Field(*p.field);
            Reg r = p.reg;
            if (p.constant) {
                r = isFloat ? Reg{kScratchF, CF} : Reg{kScratchI, CI};
                if (isFloat) c.op("setfk", {r}, {}, {r}).kf = p.value.as.d;
                else c.op("setik", {r}, {}, {r}).ki = p.value.as.i;
            }
            LOp& l = c.op(fieldStep(toDest ? "dst" : "box", *p.field), {r}, {r});
            l.slot = a;
            l.ki = static_cast<int64_t>(p.field->offset);
        }
        noteValue(s, a, boxed);
        if (place < 0) wideMade.insert(c.i);
    }
    // A field of a value type kept inside an object, as the object the region saw keeps it (0.9.50381): the value's class and layout,
    // and what its steps (inlp*, inls*) check and read: `ki` the object's words past `constructing` (its captures, whether typed,
    // where its slots are) over the field's slot's place, `at` its shape over where the value's bytes start. No class where the
    // region saw none such, or one with a type kept beside it, or with a field that is no number, or of more than six.
    struct InsideField {
        const ObjClass* cls = nullptr;
        const ValueLayout* layout = nullptr;
        int64_t ki = 0;
        uint64_t at = 0;
    };
    InsideField insideField(const State& s, int obj, int cache) const {
        InsideField r;
        const uint64_t cached = cacheSeen(cache);
        if (wideValuesVm() || cached < (uint64_t{1} << 32) || (cached >> 63) != 0 || (cached & 0x80) != 0) return r;
        const Value* const known = knownValue(s, obj);
        if (known == nullptr || !known->isObjType(ObjType::Instance)) return r;
        const auto found = seen->instances.find(known->as.obj);
        if (found == seen->instances.end()) return r;
        const NativeSeen::Instance& inst = found->second;
        const uint64_t slotAt = (cached >> 16) & 0xFFFF;
        if (static_cast<uint32_t>(cached >> 32) != inst.shape || slotAt < sizeof(ObjInstance) || slotAt + sizeof(Value) > inst.bytes.size()) return r;
        Value field;
        std::memcpy(static_cast<void*>(&field), inst.bytes.data() + slotAt, sizeof(Value));
        if (!field.isRef() || field.as.obj != known->as.obj || field.refDepth != 0) return r;
        uint64_t laid = 0;
        const ObjClass* cls = nullptr;
        std::memcpy(&laid, inst.bytes.data() + native::layout::kInstConstructing, 8);
        std::memcpy(&cls, inst.bytes.data() + native::layout::kInstClass, 8);
        const ObjClass::InlineField* const inside = cls->inlineLaid.load(std::memory_order_acquire) ? cls->inlineFieldAt(field.refOffset) : nullptr;
        if (inside == nullptr || inside->typeSlot != 0 || inside->offset != field.refOffset) return r;
        const ValueLayout* const layout = inside->cls->layout.load(std::memory_order_acquire);
        if (inside->cls->smallId != 0 || layout == nullptr || layout->fields.empty() || layout->fields.size() > 6) return r;
        for (const ValueField& f : layout->fields)
            if (!byteOrFloat32(f) && f.kind != ValueField::Int && f.kind != ValueField::Float) return r;
        const uint64_t captures = (laid >> 16) & 0xFFFF, typed = (laid >> 32) & 1;
        const uint64_t start = inst.bytes.size() + (captures + typed) * sizeof(Value) + inside->offset;  // (its bytes: to its slots' end)
        r.layout = layout;
        r.ki = static_cast<int64_t>((laid & ~uint64_t{0xFFFF}) | slotAt);
        r.at = static_cast<uint64_t>(inst.shape) << 32 | start;
        r.cls = inside->cls;
        return r;
    }
    // A value made in a box in slot `a` of the registers `parts`, its fields in order, no class called (a copy of an item or of a field).
    void boxOf(Ctx& c, int a, const ObjClass* cls, const ValueLayout* layout, const std::vector<Reg>& parts) {
        LOp& made = c.op("mkbox");
        made.slot = -1;
        made.slot2 = a;
        made.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
        made.ret = -1;
        c.leaves(made);
        for (size_t k = 0; k < parts.size(); k++) {
            LOp& l = c.op(fieldStep("box", layout->fields[k]), {parts[k]}, {parts[k]});
            l.slot = a;
            l.ki = static_cast<int64_t>(layout->fields[k].offset);
        }
    }
    static Reg partOf(size_t k, const ValueField& field) {
        return Reg{-100 - static_cast<int>(k), field.kind == ValueField::Float || float32Field(field) ? CF : CI};
    }
    static bool fewNumbers(const ValueLayout* layout) {
        static const bool byRef = std::getenv("WW_ITEMS_BY_REF") != nullptr;
        if (byRef || layout->fields.empty() || layout->fields.size() > 4) return false;
        for (const ValueField& f : layout->fields)
            if (!byteOrFloat32(f) && f.kind != ValueField::Int && f.kind != ValueField::Float) return false;
        return true;
    }
    // An item wider than eight bytes of a list of a value type's items (0.9.50381; before, the VM's): where the next instruction
    // copies it at once (`other[j] = items[i]`, `val a = items[i]`), a Ref to it, as GET_INDEX_REF gives one; else a copy, as the
    // VM makes: each field read and a box made of them, which the second tier mostly keeps in registers (`items[i] + v`). One with
    // a field that is no number, or more than six of them: the VM's.
    void wideItem(Ctx& c, const Ins& x, int a, int list, const ObjClass* cls, const ValueLayout* layout) {
        State& s = c.s;
        if (wideValuesVm()) island();
        const int next = c.i + 1;
        const auto op = [&](int k) { return static_cast<size_t>(k) < ins.size() ? ins[static_cast<size_t>(k)].op : Op::Count_; };
        const bool last = a == u8(x, 3) - 1 && op(next) != Op::Count_ && !jumpedTo(next);
        const bool toPlace = last && op(next) == Op::SetPlace, toItem = last && op(next) == Op::SetIndex && op(next + 1) == Op::Pop && !jumpedTo(next + 1);
        // (Given to a variable, 0.9.50381: a copy where its fields are few numbers, which the second tier keeps in registers where it can,
        // and writes into the variable's place where it cannot. WW_ITEMS_BY_REF=1: a Ref.)
        const bool asRef = toItem || (toPlace && !fewNumbers(layout));
        if (!asRef) {
            if (layout->fields.empty() || layout->fields.size() > 6) island();
            for (const ValueField& field : layout->fields)
                if (!byteOrFloat32(field) && field.kind != ValueField::Int && field.kind != ValueField::Float) island();
        }
        c.writeMemoryLater(a);
        Reg index{};
        if (x.op == Op::RGetIndexSK) {
            index = Reg{kScratchI, CI};
            c.op("setik", {index}, {}, {index}).ki = c.intConstant(u8(x, 2));
        } else {
            index = c.read(u8(x, 2), CI, true);
        }
        if (asRef) {
            LOp& l = c.op("iref", {index}, {index});
            l.slot = list;
            l.slot2 = a;
            l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
            c.leaves(l);
            if (toPlace) refInto[c.i] = list;
        } else {
            std::vector<Reg> parts;
            for (const ValueField& field : layout->fields) {
                const Reg part = partOf(parts.size(), field);
                LOp& l = c.op(fieldStep("idxp", field), {part, index}, {index}, {part});
                l.slot = list;
                l.slot2 = field.offset;
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                c.leaves(l);
                parts.push_back(part);
            }
            boxOf(c, a, cls, layout, parts);
        }
        c.write(a, K{kMem});
        noteValue(s, a, cls);
        s.top = u8(x, 3);
        c.fall(s);
    }

    // Whether slot `slot`'s value is of the built-in type `type` (a TypeId, kTypeNullable with it; neither a class's nor
    // null alone's), in the flag, the value left where it is: IS_TYPE's, and IS_FULL's of a type whose arguments take
    // anything. A value the region holds in a register as an int, a float or a bool and nothing else (2026-12-04,
    // Snippy's `s += i * 3 % 7` with `v_i` of any?, its `v_i is int` on the int just read, which left the loop's region
    // each time round once 0.9.5186 made it one): the answer known, written as a bool pushed is. Two kinds, a byte, a
    // type whose answer depends on the number (int16, index): the VM's.
    void isKind(Ctx& c, int slot, uint8_t type) {
        State& s = c.s;
        const uint8_t t = type & kTypeMask;
        if (const uint16_t b = s.kind(slot).bits; (b & (kInt | kFloat | kByte | kBool)) != 0) {
            int known = -1;
            if (objectTypeId(t)) known = (b == kInt || b == kFloat || b == kBool) ? 0 : -1;
            else if (b == kInt && t <= kTypeBool) known = t == kTypeInt || t == kTypeNumber;
            else if (b == kFloat && t <= kTypeBool) known = t == kTypeFloat || t == kTypeNumber;
            else if (b == kBool && t <= kTypeBool) known = t == kTypeBool;
            if (known < 0) island();
            c.writeMemory(slot);
            c.op(known != 0 ? "settrue" : "setfalse").slot = slot;
            return;
        }
        LOp& l = c.op("iskind");
        l.slot = c.objectSlot(slot);
        l.ki = type;
        s.flag = -1;
        c.write(slot, K{kBool});
    }
    // A built-in type no number, char or bool is of: a string, a collection, a range, bytes, a type, a function.
    static bool objectTypeId(uint8_t t) {
        return t == kTypeString || t == kTypeList || t == kTypeMap || t == kTypeSet || t == kTypeFrozenList || t == kTypeFrozenMap ||
               t == kTypeFrozenSet || t == kTypeValues || t == kTypeRange || t == kTypeBytes || t == kTypeType || t == kTypeFunction;
    }
    // For IS_FULL and CAST_FULL: the type a slot holds where the region is made (CACHED_TYPE's, a type with nothing in it
    // that changes, made once), where it is a built-in type but null alone, each of its arguments any? (`open List<any?>`):
    // its TypeId, kTypeNullable with it, which matchesType answers for as fitsType does (every type is any?'s subtype);
    // -1 for any other (a class's, `List<int>`, which asks what the list was made to hold).
    int plainTypeOf(const State& s, int slot) const {
        const Value* const v = knownValue(s, slot);
        if (v == nullptr || !v->isObjType(ObjType::TypeInfo)) return -1;
        const ObjTypeInfo* const type = static_cast<const ObjTypeInfo*>(v->as.obj);
        if (!isBuiltinTypeId(type->id) || type->id == kTypeNull) return -1;
        for (const ObjTypeInfo* arg : type->args)
            if (arg == nullptr || arg->id != 0 || !arg->nullable) return -1;
        return type->id | (type->nullable ? kTypeNullable : 0);
    }
    // A slot a step writes in memory (`as?`'s null): the slot itself, as entered or in memory, or made so from the one
    // it copies; and its copies elsewhere made first (writeMemoryLater: the slot as it was on the step's way out).
    void ownSlot(Ctx& c, int slot) {
        State& s = c.s;
        const K k = s.kind(slot);
        if (!(k.bits == kEntry || inMemory(k))) {
            if ((k.bits & ~kCopies) != 0 || k.src < 0) island();
            const K from = s.kind(k.src);
            if (!(from.bits == kEntry || inMemory(from))) island();
            // (Its copies elsewhere, of what memory holds there, made first: 2026-12-04.)
            c.writeMemoryLater(slot);
            LOp& l = c.op("copyslot");
            l.slot = slot;
            l.slot2 = k.src;
            s.kinds[slot] = K{kMem};
            return;
        }
        c.writeMemoryLater(slot);
    }
    // `x as T` (`safe` false) and `x as? T` of a built-in type, slot `slot`'s value (castk); a number in a register the
    // VM's.
    void castKind(Ctx& c, int slot, int type, bool safe) {
        State& s = c.s;
        // `k as int` (Snippy's pyGetItem, `var i = k as int`, then `i += l.size` on one way): an int in its register, the
        // VM's where it is not one (which throws), as a number read is; so the ways meet with an int there, not an int
        // one way and a copy of `k` the other.
        if (!safe && type == kTypeInt) {
            if (s.kind(slot).bits != kInt) {
                const Reg read = c.number(slot, CI, true), own{slot, CI};  // (a copy's: the register of the slot it copies)
                if (!(read == own)) c.op("movi", {own, read}, {read}, {own});
                c.write(slot, K{kInt});
            }
            return;
        }
        if ((s.kind(slot).bits & (kInt | kFloat | kByte | kBool)) != 0) island();
        if (safe) ownSlot(c, slot);
        LOp& l = c.op("castk");
        l.slot = safe ? slot : c.objectSlot(slot);
        l.ki = type;
        l.ret = safe ? 1 : 0;
        l.exit = c.exitHere();  // (no miss: a value in its box, the VM's each time)
        if (safe) c.write(slot, K{kMem});
    }

    void step(Ctx& c) {
        const Ins& x = c.x;
        State& s = c.s;
        const Typed t = typed(x.op);
        // `a + b` of a list (0.9.50277: simulation's `... += [e]`): where slot B held a list as the region was made, a new list made as the VM's
        // + makes it (listplus, RegionShared::listPlus), each operand in memory; no list there as it runs, a miss. WW_LIST_PLUS_VM=1: the VM's.
        if (x.op == Op::RAddSS) {
            static const bool listPlusVm = std::getenv("WW_LIST_PLUS_VM") != nullptr;
            const Value* const left = listPlusVm ? nullptr : knownValue(s, u8(x, 1));
            const Fact* const leftFact = factOf(s, u8(x, 1));
            if (!listPlusVm && ((left != nullptr && left->isObjType(ObjType::List)) || (leftFact != nullptr && leftFact->list))) {
                const int a = memorySlot(c, u8(x, 1)), b = memorySlot(c, u8(x, 2));
                c.writeMemoryLater(u8(x, 0));
                LOp& l = c.op("listplus");
                l.slot = a;
                l.slot2 = b;
                l.ki = u8(x, 0);
                c.leaves(l);
                c.write(u8(x, 0), K{kMem});
                s.top = u8(x, 3);
                c.fall(s);
                return;
            }
        }
        // `a + b` of text (0.9.50297: strings' `t + "/" + r + " " + t[4..<9]`, an island at each +): where either side is a string as far as
        // the region tells (one it saw there, a string's item, a string constant, text a step made), the two joined as the VM's + joins
        // them (callnat's text form 1, RegionShared::callNative: two strings, or a string and a number, a bool, a character or null
        // shown), each operand in memory; anything else there as it runs (an object, a class's operator), the VM's. WW_TEXT_OPS_VM=1.
        if ((x.op == Op::RAddSS || x.op == Op::RAddSK || x.op == Op::RAddKS) && !textOpsVm() && u8(x, 0) < 256) {
            const bool constB = x.op == Op::RAddKS, constC = x.op == Op::RAddSK;
            auto texty = [&](bool isConst, int operand) {
                if (isConst) return constant(operand).isString();
                const Value* const v = textSeen(s, operand);
                const Fact* const vf = factOf(s, operand);
                return (v != nullptr && v->isString()) || (vf != nullptr && vf->text);
            };
            if (texty(constB, u8(x, 1)) || texty(constC, u8(x, 2))) {
                auto* const call = new native::NativeStaticCall;
                call->textOp = 1;
                call->result = u8(x, 0);
                call->argc = 2;
                call->constants = f.constants.data();
                bool inPlace = true;
                for (int k = 0; k < 2 && inPlace; k++) {
                    const int operand = u8(x, 1 + k);
                    if (k == 0 ? constB : constC) {
                        call->flags |= static_cast<uint8_t>(1 << k);
                        call->x[k] = static_cast<uint8_t>(operand);
                    } else {
                        const int at = memorySlot(c, operand);
                        inPlace = at >= 0 && at < 256;
                        call->x[k] = static_cast<uint8_t>(at);
                    }
                }
                if (inPlace) {
                    c.writeMemoryLater(u8(x, 0));
                    LOp& l = c.op("callnat");
                    l.slot = 0;
                    l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                    c.leaves(l);
                    c.write(u8(x, 0), K{kMem});
                    noteFact(s, u8(x, 0), [](Fact& f) { f.text = true; });
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                delete call;
            }
        }
        if (t.kind != Typed::None) return arithmetic(c, t, false);
        const Typed u = untyped(x.op);
        if (u.kind != Typed::None) return arithmetic(c, u, true);
        switch (x.op) {
            case Op::MoveS:
            case Op::GetLocal: {
                const int from = x.op == Op::MoveS ? u8(x, 1) : u16(x, 0);
                const int to = x.op == Op::MoveS ? u8(x, 0) : s.top;
                move(c, from, to);
                if (x.op == Op::GetLocal) s.top++;
                c.fall(s);
                return;
            }
            case Op::PlaceLocal: {  // u16 slot -> [the slot's place]
                // A for loop's variable over a list of values (`for (p in ps) { p.step(...) }`), whose place is
                // the item itself, a Ref (2026-12-07): the Ref copied, as the VM's quick way; the step checks
                // it is one into a list or an object, else the VM's, which works out any other place. Before,
                // the VM's at each item: the whole loop left to the VM, its call into `step`'s native code a way
                // in and out each time. WW_PLACE_LOCAL_VM=1: the VM's, as before.
                static const bool placeLocalVm = std::getenv("WW_PLACE_LOCAL_VM") != nullptr;
                if (placeLocalVm) island();
                const int from = c.objectSlot(u16(x, 0));
                if (valueClass(s, from) == nullptr || !inMemory(s.kind(from)) && s.kind(from).bits != kEntry) island();
                LOp& l = c.op("isplace");
                l.slot = from;
                c.leaves(l);  // (a frame's variable's place, `var c = Cell(...); c.bump(1)`, is the VM's cold way: a miss)
                move(c, from, s.top);
                s.top++;
                c.fall(s);
                return;
            }
            case Op::Dup2: {  // the list and the index of `items[i] += v`, for the read and the write
                const int t = s.top;
                move(c, t - 2, t);
                s.top = t + 1;
                move(c, t - 1, t + 1);
                s.top = t + 2;
                c.fall(s);
                return;
            }
            case Op::MoveK:
            case Op::Const: {
                const int to = x.op == Op::MoveK ? u8(x, 0) : s.top;
                const Value& v = constant(x.op == Op::MoveK ? u8(x, 1) : u16(x, 0));
                if (v.isFloat()) {
                    c.op("setfk", {Reg{to, CF}}, {}, {Reg{to, CF}}).kf = v.as.d;
                    c.write(to, K{kFloat});
                } else if (v.isInt()) {
                    c.op("setik", {Reg{to, CI}}, {}, {Reg{to, CI}}).ki = v.as.i;
                    c.write(to, constantInt(v.as.i));
                } else if (v.isByte()) {
                    // A byte (a Color's part written as a number, B3): in a register, a byte.
                    c.op("setik", {Reg{to, CI}}, {}, {Reg{to, CI}}).ki = v.as.i;
                    c.write(to, K{kByte});
                } else if (v.isString() && !textOpsVm() && !constantsVm) {
                    // A string (0.9.50297: strings' `"${t}:${r}:${joined.size}"`, its ":" parts): the constant's object in the slot (setobj,
                    // kept alive by the function's constants), known to be it. Before, the VM's: no region went past one.
                    c.writeMemory(to);
                    LOp& set = c.op("setobj");
                    set.slot = to;
                    set.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(v.as.obj));
                    noteFieldValue(s, to, v);
                    noteFact(s, to, [](Fact& f) { f.text = true; });
                } else if (v.isChar() && !textOpsVm() && !constantsVm) {
                    // A char (0.9.50297: Snippy's lexer's peekChar, `pos < src.size ? src[pos] : NUL`, its arms joined with the char in memory
                    // either way): written to its slot in memory (setch), known to be a char. Before, the VM's: the arms' join a way out.
                    c.writeMemory(to);
                    LOp& set = c.op("setch");
                    set.slot = to;
                    set.ki = static_cast<int64_t>(v.as.i);
                    c.write(to, K{kMem});
                    noteFact(s, to, [](Fact& f) { f.character = true; });
                } else {
                    if (constantsVm && !textOpsVm() && (v.isString() || v.isChar())) constantsMet = true;
                    island();
                }
                if (x.op == Op::Const) s.top++;
                c.fall(s);
                return;
            }
            case Op::SetTop:
                s.top = u8(x, 0);
                c.fall(s);
                return;
            case Op::Pop:
                s.top--;
                c.fall(s);
                return;
            case Op::RNot: {  // u8 A, u8 B, u8 T, u8 S: the comparison's answer turned round
                c.flagOf(u8(x, 1), true);
                c.op("notflag");
                c.write(u8(x, 0), K{kBool});
                s.top = u8(x, 2);
                c.fall(s);
                return;
            }
            case Op::JumpIfNull:
            case Op::JumpIfNotNull: {  // i32 target: the top stays either way
                // `?:` and `?.` (2026-11-16: `ints[i] ?: 0`): whether the top holds null, as its
                // slot in memory says (as entered, written there, or a copy of such), in the flag.
                int from = s.top - 1;
                K k = s.kind(from);
                if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) from = k.src, k = s.kind(from);
                if (heldNumber(k)) {
                    // A number in a register, never null: `?:` goes on with it, `?.` too.
                    if (x.op == Op::JumpIfNotNull) {
                        c.go(static_cast<uint32_t>(i32(x, 0)), s, c.op("jump"));
                        c.out.fallsThrough = false;
                    } else {
                        c.fall(s);
                    }
                    return;
                }
                if (!(k.bits == kEntry || inMemory(k))) island();
                c.op("isnull").slot = from;
                s.flag = -1;
                // Where the way that is not null reads the value as a number next (`?: 0` adds it),
                // in its register there: so the two ways meet with a number in the register, where
                // the other has put one (the 0), not a number one way and a value the other.
                const auto target = index.find(static_cast<uint32_t>(i32(x, 0)));
                const int notNullAt = x.op == Op::JumpIfNull ? c.i + 1 : target == index.end() ? -1 : target->second;
                int cls = -1;
                if (from == s.top - 1 && notNullAt > 0 && c.i + 1 < static_cast<int>(ins.size())) {
                    cls = useClass(notNullAt - 1, from, s.top);
                    if (cls < 0) cls = useClass(notNullAt - 1, from, s.top, 0, true);
                }
                if (cls < 0) {
                    c.go(static_cast<uint32_t>(i32(x, 0)), s, c.op(x.op == Op::JumpIfNull ? "jtrue" : "jfalse"));
                    c.fall(s);
                    return;
                }
                const K number{static_cast<uint16_t>(cls == CF ? kFloat : kInt)};
                if (x.op == Op::JumpIfNull) {
                    c.go(static_cast<uint32_t>(i32(x, 0)), s, c.op("jtrue"));
                    c.number(from, static_cast<Cls>(cls), cls == CI);
                    c.write(from, number);
                    c.fall(s);
                    return;
                }
                c.go(ins[static_cast<size_t>(c.i) + 1].at, s, c.op("jtrue"));  // null: on, as memory holds it
                c.number(from, static_cast<Cls>(cls), cls == CI);
                c.write(from, number);
                c.go(static_cast<uint32_t>(i32(x, 0)), s, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::RJumpIfFalse: {  // u8 B, u8 T, i32 target, i32 slow
                c.flagOf(u8(x, 0), true);
                State after = s;
                after.top = u8(x, 1);
                c.go(static_cast<uint32_t>(i32(x, 2)), after, c.op("jfalse"));
                c.fall(after);
                return;
            }
            case Op::And:
            case Op::Or: {
                c.flagOf(s.top - 1);
                c.go(static_cast<uint32_t>(i32(x, 0)), s, c.op(x.op == Op::And ? "jfalse" : "jtrue"));  // keeping the value
                State popped = s;
                popped.top--;
                c.fall(popped);
                return;
            }
            case Op::AddNew: {  // u8 argc, i32 target: list class args... -> [true, at target]
                // `out.add(Color(...))` (2026-11-15): a value kept in the value itself, made of its
                // header's bytes (as RCall's mksm), added at the end of the list (addsm), true
                // where the list was, and on at the target; a list with no room left the VM's
                // (no miss: it makes room), anything else the VM's, the call and the add made.
                // (And, 2026-12-07, a small value of one int, `Rgba(argb)`; and any other value made from its header of
                // ints, floats and bytes, any width, `pts.add(Point(x, y))`, bench/points_values.ww's and particles.ww's
                // lists made a million times round: its parts read first, checked, then room at the end (addroom), each
                // field written there, the item counted (itemdone); WW_ADD_NEW_SMALL_ONLY=1, the VM's as before.)
                const int argc = u8(x, 0), top = s.top, at = top - argc - 2, callee = top - argc - 1;
                if (at < 0) island();
                const ObjClass* const cls = madeValue(s, callee, argc, c.i);
                const ObjClass* const wide = cls != nullptr ? nullptr : addedValue(s, callee, argc);
                if (cls == nullptr && wide == nullptr) island();
                const int list = c.objectSlot(at);
                // The list the frame holds as the region is made: one of another class's items
                // would leave every time (a miss each): the VM's at once. One that may hold null is added to, 2026-11-16.
                if (const Value* const held = frameAt(list)) {
                    const NativeSeen::List* const l = listOf(*held);
                    if (l == nullptr || l->store != ListStore::Items || l->itemClass != (cls != nullptr ? cls : wide)) island();
                }
                if (wide != nullptr) {
                    const ValueLayout* const layout = wide->layout.load(std::memory_order_acquire);
                    struct Part {
                        Reg reg;
                        const ValueField* field;
                    };
                    std::vector<Part> parts;
                    for (int k = 0; k < argc; k++) {
                        const ValueField* const field = headerFieldOf(wide, layout, k);
                        const int xk = callee + 1 + k;
                        if (field->kind == ValueField::Narrow && !float32Field(*field)) {
                            if (s.kind(xk).bits != kByte && s.kind(xk).bits != kWhole) island();
                            const Reg part = c.read(xk, CI, false);
                            if (s.kind(xk).bits == kWhole) c.leaves(c.op("chkbyte", {part}, {part}));
                            parts.push_back(Part{part, field});
                        } else {
                            const bool isFloat = field->kind != ValueField::Int;
                            parts.push_back(Part{c.number(xk, isFloat ? CF : CI, !isFloat), field});
                        }
                    }
                    LOp& room = c.op("addroom");
                    room.slot = list;
                    room.slot2 = c.objectSlot(callee);
                    room.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(wide));
                    room.jumpExit = c.exitHere();  // no room: the VM's, no miss
                    c.leaves(room);
                    for (const Part& p : parts) {
                        LOp& w = c.op(float32Field(*p.field) ? "itemf32" : fieldStep("item", *p.field), {p.reg}, {p.reg});
                        w.slot = list;
                        w.ki = static_cast<int64_t>(p.field->offset);
                    }
                    c.op("itemdone").slot = list;
                } else {
                    const Reg acc = smallBits(c, cls, argc, [&](int k) { return std::pair<int, bool>(callee + 1 + k, false); });
                    LOp& l = c.op("addsm", {acc}, {acc});
                    l.slot = list;
                    l.slot2 = c.objectSlot(callee);
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                    l.jumpExit = c.exitHere();  // no room: the VM's, no miss
                    c.leaves(l);
                }
                // True where the list was on the stack, as ADD_NEW leaves it (written after the
                // step's ways out, where the VM is given the list there, a copy made as it leaves).
                c.writeMemory(at);
                c.op("settrue").slot = at;
                s.kinds[at] = K{kMem};
                s.top = at + 1;
                c.go(static_cast<uint32_t>(i32(x, 1)), s, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::WithPlace:
                // A variable's place for the call after to make its value in (2026-11-15): the
                // RCall reads which from here (madeInPlace), and the VM, doing a call the region
                // does not, makes it elsewhere and SetPlace copies it in, the same value.
                c.fall(s);
                return;
            case Op::WithRefResult:
                // The call after may give back a Ref the caller keeps where it is (0.9.50277: jade_layout's `sizes().pref`, a
                // map's `{ it.moved(780.0, 560.0).x }`): left out. A native call after it gives its callee an undefined dest
                // (CallInfo::keptDest), as the VM's WITH_REF_RESULT gives its frame; where the call is the VM's, its way out
                // goes back to here (transfer's island); anything else the region does after it takes no dest, and a call
                // the VM makes past another way out is given none and boxes such a Ref: the same value. WW_REF_RESULT_VM=1:
                // the VM's, as before.
                if (refResultVm()) island();
                c.fall(s);
                return;
            case Op::FieldDestination: {  // u16 name: obj -> place
                // The place a field keeps a value in, for the call after to make its value in (0.9.50277: Component.sizes's `sizesCache =
                // content.sizes()`, the way its cache is made again, the VM's: 19% of jade_layout's calls of it left there, and it was
                // dropped as a callee, its callers left at it): found as the VM finds it (fielddst, RegionShared::fieldDestination).
                if (fieldDestVm()) island();
                const int top = s.top;
                const int obj = c.objectSlot(top - 1);
                const Value& name = constant(u16(x, 0));
                if (!name.isObjType(ObjType::String)) island();
                LOp& l = c.op("fielddst");
                l.slot = obj;
                l.slot2 = top - 1;
                l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(asString(name)));
                c.write(top - 1, K{kMem});
                c.fall(s);
                return;
            }
            case Op::WithFrameDestination: {
                // The frame's place for its result given on to the call after (2026-12-07: `return Rgba(...)` in
                // bench/colors_values.ww's Rgba.blend, which left here at each pixel): left out. A value the region makes
                // goes where it makes it and is given back from there, as the VM's own does for a function that takes no
                // place; a call the VM makes, here or past a way out, finds no place given (every call takes the one
                // pending and leaves none) and makes its value where it likes, which the caller then stores. The same
                // value either way. Where that call is the VM's, its way out goes back to here (transfer's island), so
                // the VM gives it the place. WW_FRAME_DESTINATION_VM=1: the VM's, as before.
                if (frameDestinationVm()) island();
                // A value kept in a box made by the call after, in a function given a place (bench/bounce_moved.ww's
                // `return Ball(nx, ny, ndx, ndy, radius)`, five floats, into the list's item replaceAll gives): made in
                // that place by native code (makeValue's mkdest), as the VM makes it; in a box, Ball.moved took twice as
                // long. With WW_DEST_VALUES_VM=1, this the VM's, which makes it there (a way out each call: slower than
                // the VM's whole function).
                if ((f.typeArgs & kTakesDestination) != 0 && static_cast<size_t>(c.i + 1) < ins.size() && destValuesVm()) {
                    const Ins& next = ins[static_cast<size_t>(c.i + 1)];
                    int place = -1;
                    CallOps ops;
                    if (next.op == Op::RCall && boxedValue(s, c.objectSlot(u8(next, 1)), u8(next, 4), c.i + 1, place) != nullptr) island();
                    if (next.op == Op::Call && stackCall(s, next, ops) && boxedValue(s, c.objectSlot(ops.f), ops.argc, c.i + 1, place) != nullptr) island();
                }
                c.fall(s);
                return;
            }
            case Op::SetPlace: {  // u16 slot, u8 place: the variable holds what was made in its place
                const int slot = u16(x, 0), top = s.top - 1;
                // Only right after a call the region made its value for in a place (mkplace,
                // which also makes sure the frame has places): copied into the variable's own,
                // where it was made in another (setplace).
                auto made = madeInPlace.find(c.i - 1);
                if (auto ref = refInto.find(c.i - 1); made == madeInPlace.end() && ref != refInto.end() && top >= 0) {
                    // An item of a list, where it is (2026-11-16: `val c = colors[i]` of a
                    // List<Color?>): copied into the variable's place as the VM's setPlace does (the
                    // step checks the list, as the frame shows it here); null as it is.
                    const int list = ref->second;
                    const ObjClass* const cls = itemsClass(s, list);
                    const NativeSeen::List* const held = listOf(frameAt(list));
                    const bool plain = cls != nullptr && held != nullptr && held->packed && held->itemClass == cls && held->itemType == nullptr &&
                                       held->typeSlot == 0 && held->width <= ObjPlace::kBytes;
                    // (Another list, or one the frame does not show: copied by the VM's own code, setplacev, 0.9.50381.)
                    if (!plain && (wideValuesVm() || cls == nullptr)) island();
                    if (slot != top) c.writeMemory(slot);
                    LOp& l = c.op(plain ? "setplaceref" : "setplacev");
                    l.slot = slot;
                    l.slot2 = top;
                    l.ret = u8(x, 2);
                    c.leaves(l);
                    noteValue(s, slot, cls);
                    c.fall(s);
                    return;
                }
                // After a call given no place (afterPlace, 0.9.50277: `val p = cell.component.prefSize()`), native or the VM's:
                // what it gave copied into the variable's place as the VM's setPlace copies it (setplacev, the VM's own code).
                // (Or after a value inside a value read as a Ref to it, refSubPlaced, 0.9.50277.)
                // (Or any value of a type the region knows, 0.9.50381: `t = t + x`, its call and the SET_PLACE with a POP_UNDER between
                // them, the VM's at each round: JadeGate's star generator's every sum of vectors.)
                const ObjClass* const wide = made == madeInPlace.end() && top >= 0 && !wideValuesVm() && callValues.count(c.i - 1) == 0 ? valueClass(s, top) : nullptr;
                if (const K k = top >= 0 ? s.kind(top) : K{}; made == madeInPlace.end() && top >= 0 && c.i > 0 &&
                                                               ((isCall(ins[static_cast<size_t>(c.i - 1)].op) && afterPlace(c.i - 1)) || refSubPlaced.count(c.i - 1) != 0 || wide) &&
                                                               (k.bits == kEntry || inMemory(k))) {
                    if (slot != top) c.writeMemory(slot);
                    LOp& l = c.op("setplacev");
                    l.slot = slot;
                    l.slot2 = top;
                    l.ret = u8(x, 2);
                    c.leaves(l);
                    if (const auto v = callValues.find(c.i - 1); v != callValues.end()) noteValue(s, slot, v->second);
                    else if (wide != nullptr) noteValue(s, slot, wide);
                    if (tracedPlace(c.i)) std::fprintf(stderr, "plan %s %u: set place %d from %d, call value %s\n", f.name.c_str(), x.at, slot, top, callValues.count(c.i - 1) != 0 ? callValues.at(c.i - 1)->name->utf8().c_str() : "none");
                    c.fall(s);
                    return;
                }
                if (made == madeInPlace.end() || made->second.slot != top || top < 0) island();
                if (slot != top) c.writeMemory(slot);
                LOp& l = c.op("setplace");
                l.slot = slot;
                l.slot2 = top;
                l.ret = u8(x, 2);
                noteValue(s, slot, made->second.cls);
                c.fall(s);
                return;
            }
            case Op::Jump: {
                const auto to = index.find(static_cast<uint32_t>(i32(x, 0)));
                const State there = to == index.end() ? s : c.spilled(to->second, s);
                c.go(static_cast<uint32_t>(i32(x, 0)), there, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::Loop: {
                // An inner loop's jump back (its head an instruction of the region, not a way in): spilled
                // as any jump (2026-12-03, __gradientTable).
                const auto to = index.find(static_cast<uint32_t>(i32(x, 0)));
                const State there = to != index.end() && c.spillsAt(to->second) ? c.spilled(to->second, s) : s;
                LOp& l = c.op("loopback");
                c.go(static_cast<uint32_t>(i32(x, 0)), there, l);
                // The VM's flag: the VM does the loop's end, and comes back in at its start.
                l.exit = c.exitHere();
                c.out.fallsThrough = false;
                return;
            }
            case Op::RangeNext: {  // u16 slot, i32 target: the next value, how many are left, the step
                const int next = u16(x, 0), left = next + 1, by = next + 2;
                const Reg n = c.read(next, CI, false), l = c.read(left, CI, false);
                const K step = s.kind(by);
                LOp& done = c.op("jngtik", {l}, {l});
                done.ki = 0;
                c.go(static_cast<uint32_t>(i32(x, 2)), s, done);
                c.op("deci", {l}, {l}, {l});
                const Reg pushed{s.top, CI};
                c.op("movi", {pushed, n}, {n}, {pushed});
                if (step.known) {
                    c.op("addwik", {n}, {n}, {n}).ki = step.value;
                } else {
                    const Reg b = c.read(by, CI, false);
                    c.op("addwi", {n, b}, {n, b}, {n});
                }
                c.write(left, K{kInt});
                c.write(next, K{kInt});
                c.write(s.top, K{kInt});
                s.top++;
                c.fall(s);
                return;
            }
            case Op::RangeLoop: {  // u8 flags: start end [step] -> start count step
                const int flags = u8(x, 0);
                if (flags & 4) island();  // a step given: the VM checks it
                const int top = s.top;
                // As the VM asks: two ints (not bytes), each in its own register (the end's becomes
                // the count).
                const Reg start{top - 2, CI}, end{top - 1, CI};
                for (const Reg& bound : {start, end}) {
                    const Reg from = c.number(bound.slot, CI, true);
                    if (!(from == bound)) c.op("movi", {bound, from}, {from}, {bound});
                }
                c.op(std::string("rcnt") + ((flags & 2) ? "d" : "a") + ((flags & 1) ? "i" : "e"), {end, start}, {end, start}, {end});
                const int64_t by = (flags & 2) ? -1 : 1;
                c.op("setik", {Reg{top, CI}}, {}, {Reg{top, CI}}).ki = by;
                c.write(top - 2, K{kInt});
                c.write(top - 1, K{kInt});
                c.write(top, constantInt(by));
                s.top = top + 1;
                c.fall(s);
                return;
            }
            case Op::RGetIndexSS:
            case Op::RGetIndexSK: {  // u8 A, u8 B, u8 C, u8 T, u8 S, i32 slow
                const int a = u8(x, 0);
                const int list = c.objectSlot(u8(x, 1));
                // A string's character by an int (0.9.50297: strings' read's `t[i]`): where the slot holds a string as far as the region tells,
                // in memory, the char as the VM's index gives it (callnat's text form 5: an int inside the string), slot A in memory, a char
                // as far as the region tells after; anything else there as it runs, the VM's. WW_TEXT_OPS_VM=1: as before.
                if (!textOpsVm() && a < 256 && list < 256) {
                    const Value* const seenText = textSeen(s, list);
                    const Fact* const tf = factOf(s, list);
                    const K tk = s.kind(list);
                    if (((seenText != nullptr && seenText->isString()) || (tf != nullptr && tf->text)) && (tk.bits == kEntry || inMemory(tk))) {
                        int at = -1;
                        if (x.op == Op::RGetIndexSS) at = memorySlot(c, u8(x, 2));
                        if (x.op == Op::RGetIndexSK || (at >= 0 && at < 256)) {
                            auto* const call = new native::NativeStaticCall;
                            call->textOp = 5;
                            call->receiver = list;
                            call->result = a;
                            call->argc = 1;
                            call->constants = f.constants.data();
                            if (x.op == Op::RGetIndexSK) {
                                call->flags = 1;
                                call->x[0] = static_cast<uint8_t>(u8(x, 2));
                            } else {
                                call->x[0] = static_cast<uint8_t>(at);
                            }
                            c.writeMemoryLater(a);
                            LOp& l = c.op("callnat");
                            l.slot = 0;
                            l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                            c.leaves(l);
                            c.write(a, K{kMem});
                            noteFact(s, a, [](Fact& f) { f.character = true; });
                            s.top = u8(x, 3);
                            c.fall(s);
                            return;
                        }
                    }
                }
                if (const ObjClass* const cls = itemsClass(s, list)) {
                    // An item of a list of a value type's items (M9.5 B1): a copy of it, where it
                    // is kept in the value itself (a Color), in memory; anything else the VM's.
                    const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
                    if (layout == nullptr || c.copiedElsewhere(a)) island();
                    if (cls->smallId == 0 || layout->size > 8) {
                        wideItem(c, x, a, list, cls, layout);
                        return;
                    }
                    Reg index{};
                    if (x.op == Op::RGetIndexSK) {
                        index = Reg{kScratchI, CI};
                        c.op("setik", {index}, {}, {index}).ki = c.intConstant(u8(x, 2));
                    } else {
                        index = c.read(u8(x, 2), CI, true);
                    }
                    LOp& l = c.op("idxsm", {index}, {index});
                    l.slot = list;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(cls->smallId) << 32) | (static_cast<uint64_t>(a) << 8) | layout->size);
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                    c.leaves(l);
                    c.write(a, K{kMem});
                    noteValue(s, a, cls);
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                // A List<bool>'s item into the flag register (2026-11-15), the list checked by the step.
                if (c.r.frameBools(list) || knownBools(s, list)) {
                    Reg index{};
                    if (x.op == Op::RGetIndexSK) {
                        index = Reg{kScratchI, CI};
                        c.op("setik", {index}, {}, {index}).ki = c.intConstant(u8(x, 2));
                    } else {
                        index = c.read(u8(x, 2), CI, true);
                    }
                    LOp& l = c.op("idxbool", {index}, {index});
                    l.slot = list;
                    c.leaves(l);
                    c.write(a, K{kBool});
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                // As read next; or a guess, which the step checks (an item of another kind leaves):
                // how it is used, or what the list holds in the call the region is made in.
                if (frameMapOrSet(s, list) || frameMapOrSet(s, pushedLocal(c.i, list))) {
                    // No list step on a map or a set (sets-maps-plan part 0); a map's value for a
                    // key looked up by the VM's way, the region going on (part 1, mapget): null
                    // where it has none, anything else the VM's.
                    if (tableKind(s, list, c.i) != ObjType::Map) island();
                    c.writeMemoryLater(a);
                    LOp& l = keyStep(c, "mapget", x.op == Op::RGetIndexSK, u8(x, 2));
                    l.slot = list;
                    l.slot2 = a;
                    l.ret = static_cast<int64_t>(ObjType::Map);
                    c.leaves(l);
                    c.write(a, K{kMem});
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                int cls = useClass(c.i, a, u8(x, 3));
                if (cls < 0) cls = useClass(c.i, a, u8(x, 3), 0, true);
                if (cls < 0) cls = frameClass(list);
                // (Or the list the region knows the slot holds, a global's or a field's, 0.9.50381: `return narrow[0]` of a global
                // List<float32>, nothing after it saying what it is used as, the VM's each time. WW_LIST_KNOWN_VM=1: as before.)
                static const bool listKnownVm = std::getenv("WW_LIST_KNOWN_VM") != nullptr;
                if (cls < 0 && !listKnownVm && fieldLists.count(list) == 0)
                    if (const Fact* const fact = factOf(s, list); fact != nullptr && fact->hasObject) cls = listClass(fact->object);
                if (static const bool traceIdxv = std::getenv("WW_TRACE_IDXV") != nullptr; traceIdxv)
                    std::fprintf(stderr, "geti %s at %u: cls %d use %d guess %d frame %d lowering %d\n", f.name.c_str(), x.at, cls, useClass(c.i, a, u8(x, 3)),
                                 useClass(c.i, a, u8(x, 3), 0, true), frameClass(list), c.lowering ? 1 : 0);
                if (cls < 0) {
                    // A list kept as values, or of ints, floats or bools any of which may be null,
                    // as the frame's is (2026-11-16: `val n = ints[i]` of a List<int?>): the item
                    // as a value, in memory (idxv; the step checks the list).
                    // (So too a list the region knows, as it was where the region was made: one read from a field
                    // of an object, or a global's, unless WW_IDXV_FRAME_ONLY, or WW_IDXV_GLOBALS=0 for a field's alone.
                    // 2026-12-07: toww's RanCode.startCovering, `pages[addr >>> 12] == null` of a List<Bytes?>, the VM's on
                    // every guest memory write that changes a byte. A global's, since setg and setv (the same day):
                    // bench/colors_classes.ww's top-level `pixels[i] = pixels[i].blend(palette[...], 64)` 0.493 s -> 0.249 s, points_classes'
                    // `sum += pts[i].x + pts[i].y` 11% faster; before setg that loop's region left at `sum`'s SET_GLOBAL
                    // each round, 5% slower than the VM.)
                    static const bool frameOnly = std::getenv("WW_IDXV_FRAME_ONLY") != nullptr;
                    const Fact* const known = factOf(s, list);
                    static const bool globalsToo = native::onUnlessZero("WW_IDXV_GLOBALS");
                    const bool fromField = known != nullptr && (known->from >= 0 || globalsToo) && known->hasObject && valuesList(&known->object);
                    // (Or a list the region knows keeps values, 0.9.50297: one it made with no type, strings' sorting's `words[0]`, or a list of strings.)
                    const bool madeValues = known != nullptr && known->ofValues;
                    if (!frameValues(list) && (frameOnly || !fromField) && !madeValues) island();
                    // (Not a slot a field's list of ints or floats is read into anywhere in the loop (fieldLists): the analysis,
                    // which fills fieldLists as it goes, may have read this item as a number in a register where the slot then held
                    // one kind only, and the lowering starts the next instruction from that. 2026-12-07: std's __colorScaled,
                    // `across.index[t]` and `across.weight[t]` into one slot, stored the item read before; tests/picture_ops.ww.)
                    if (fieldLists.count(list) != 0) island();
                    // (Worked out before slot A is written, which may be the list's own: `t = texts[i % texts.size]`.)
                    bool itemText = known != nullptr && known->textItems;
                    {
                        const Value* lv = textSeen(s, list);
                        if (lv == nullptr && known != nullptr && known->hasObject) lv = &known->object;
                        if (!itemText && lv != nullptr && lv->isObjType(ObjType::List)) {
                            const ObjTypeInfo* const lt = asList(*lv)->type;
                            itemText = lt != nullptr && lt->id == kTypeList && lt->args.size() == 1 && lt->args[0] != nullptr && lt->args[0]->id == kTypeString;
                        }
                    }
                    c.writeMemoryLater(a);
                    LOp* l;
                    if (x.op == Op::RGetIndexSK) {
                        l = &c.op("idxvk");
                        l->ki = c.intConstant(u8(x, 2));
                    } else {
                        const Reg index = c.read(u8(x, 2), CI, true);
                        l = &c.op("idxv", {index}, {index});
                    }
                    if (static const bool traceIdxv = std::getenv("WW_TRACE_IDXV") != nullptr; traceIdxv) {
                        const K lk = s.kind(list);
                        std::fprintf(stderr, "idxv %s at %u: list %d bits %x src %d frame %d from %d\n", f.name.c_str(), x.at, list, static_cast<unsigned>(lk.bits), lk.src, frameValues(list) ? 1 : 0, known != nullptr ? known->from : -9);
                    }
                    l->slot = list;
                    l->slot2 = a;
                    c.leaves(*l);
                    c.write(a, K{kMem});  // written by the step, after its way out
                    // What it likely holds: the frame's list's first item (a string, whose size is read next).
                    if (const NativeSeen::List* const held = listOf(frameAt(list)); held != nullptr && !held->packed && held->size > 0) noteFieldValue(s, a, held->first);
                    // (A string, 0.9.50297: an item of a list whose items the region knows are strings, or of one it knows whose own type says so,
                    // `texts[i % texts.size]` of a List<string> global.)
                    if (itemText) noteFact(s, a, [](Fact& f) { f.text = true; });
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                const Reg dst{a, static_cast<Cls>(cls)};
                LOp* l;
                if (x.op == Op::RGetIndexSK) {
                    const int64_t k = c.intConstant(u8(x, 2));
                    l = &c.op(cls == CF ? "idxfk" : "idxwk", {dst}, {}, {dst});
                    l->ki = k;
                } else {
                    const Reg index = c.read(u8(x, 2), CI, true);
                    l = &c.op(cls == CF ? "idxf" : "idxw", {dst, index}, {index}, {dst});
                }
                l->slot = list;
                c.leaves(*l);
                if (cls == CI && c.r.intLists.count(list)) {
                    // No bytes, so an int (a byte is left to the VM): kInt, written back as one.
                    LOp& chk = c.op("chklist");
                    chk.slot = list;
                    c.leaves(chk);
                    c.write(a, K{kInt});
                } else {
                    if (cls == CI) {
                        c.r.wholeLists.insert(list);
                        const Fact* const seen = factOf(s, list);
                        const Value* const held = seen != nullptr && seen->hasObject ? &seen->object : frameAt(list);
                        if (held != nullptr && held->isObjType(ObjType::Bytes)) c.r.bytesRead.insert(list);
                    }
                    c.write(a, cls == CF ? K{kFloat} : K{kWhole, static_cast<int16_t>(list)});
                }
                s.top = u8(x, 3);
                c.fall(s);
                return;
            }
            case Op::GetIndexRef: {  // list index -> item, where it is (M9.5 B1)
                // An item of a list of a value type's items, as the frame's list is where the
                // region is made: a Ref to it, in memory. Anything else the VM's.
                const int top = s.top;
                const int list = c.objectSlot(top - 2);
                const ObjClass* const cls = itemsClass(s, list);
                // (A list kept as values, the frame's or a copy's as entered, 0.9.50277: what the VM's GET_INDEX_REF does with it is GET_INDEX's,
                // the item itself (idxv, which checks the list): GridPane.numCols's `cells.maxOfOrNull { ... }` over objects, a generic inline
                // function's `this[0]`, the VM's at every call, numCols dropped as a callee for it. WW_INDEX_REF_VALUES_VM=1: as before.)
                static const bool valuesVm = std::getenv("WW_INDEX_REF_VALUES_VM") != nullptr;
                if (cls == nullptr && !valuesVm && !c.copiedElsewhere(top - 2) && fieldLists.count(list) == 0) {
                    int from = copiedFrom(s, list);
                    // (Where the region's kinds lost the copy (a copy made in memory, copyslot, keeps no source once its source is written): the
                    // slot GET_LOCALs pushed it from, as long as this slot is in memory: pushedFrom.)
                    if (from < 0 && (s.kind(list).bits == kEntry || inMemory(s.kind(list)))) from = pushedFrom(c.i, top - 2);
                    const NativeSeen::List* const held = listOf(frameAt(from >= 0 ? from : list));
                    if (held != nullptr && !held->packed && held->store == ListStore::Values) {
                        c.writeMemoryLater(top - 2);
                        const Reg index = c.read(top - 1, CI, true);
                        LOp& l = c.op("idxv", {index}, {index});
                        l.slot = list;
                        l.slot2 = top - 2;
                        c.leaves(l);
                        c.write(top - 2, K{kMem});
                        if (held->size > 0) noteFieldValue(s, top - 2, held->first);
                        s.top = top - 1;
                        c.fall(s);
                        return;
                    }
                }
                if (cls == nullptr || c.copiedElsewhere(top - 2)) island();
                const Reg index = c.read(top - 1, CI, true);
                // (Given to a variable next, 0.9.50381: a copy, as wideItem says.)
                if (const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
                    layout != nullptr && cls->smallId == 0 && !wideValuesVm() && fewNumbers(layout) && static_cast<size_t>(c.i) + 1 < ins.size() &&
                    ins[static_cast<size_t>(c.i) + 1].op == Op::SetPlace && !jumpedTo(c.i + 1)) {
                    c.writeMemoryLater(top - 2);
                    std::vector<Reg> parts;
                    for (const ValueField& field : layout->fields) {
                        const Reg part = partOf(parts.size(), field);
                        LOp& l = c.op(fieldStep("idxp", field), {part, index}, {index}, {part});
                        l.slot = list;
                        l.slot2 = field.offset;
                        l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                        c.leaves(l);
                        parts.push_back(part);
                    }
                    boxOf(c, top - 2, cls, layout, parts);
                    c.write(top - 2, K{kMem});
                    noteValue(s, top - 2, cls);
                    s.top = top - 1;
                    c.fall(s);
                    return;
                }
                LOp& l = c.op("iref", {index}, {index});
                l.slot = list;
                l.slot2 = top - 2;
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                c.leaves(l);
                refInto[c.i] = list;  // for a SetPlace after it (setplaceref)
                c.write(top - 2, K{kMem});
                noteValue(s, top - 2, cls);
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::KeepLocal: {  // u16 slot
                // Nothing to a number in a register; for one in memory, nothing unless it is a Ref
                // to a place of the frame's (the VM copies it).
                const int slot = u16(x, 0);
                const K k = s.kind(slot);
                if (k.bits == kEntry || inMemory(k)) {
                    LOp& l = c.op("keepl");
                    l.slot = slot;
                    c.leaves(l);
                } else if ((k.bits & (kInt | kFloat | kByte | kBool)) == 0 || (k.bits & ~(kInt | kFloat | kByte | kBool)) != 0) {
                    island();
                }
                c.fall(s);
                return;
            }
            case Op::RGetGlobal: {  // u8 A, u8 T, u8 S, u16 global, i32 slow: slot A = the global (B3)
                const int a = u8(x, 0);
                c.writeMemory(a);
                LOp& l = c.op("getg");
                l.ki = u16(x, 3);
                l.slot2 = a;
                c.leaves(l);
                if (const Value* g = globalSeen(u16(x, 3)); g != nullptr && g->kind == ValueKind::Obj) noteFieldValue(s, a, *g);
                s.top = u8(x, 1);
                c.fall(s);
                return;
            }
            case Op::GetImplicit: {  // u16 name, u16 global -> the global, where the name is no member
                // A bare name read in a method that the VM, as the region is made, finds no member
                // of the object the function runs on (2026-11-15: `Rect` for a result's check):
                // that checked (nomember), then the global read as RGetGlobal reads it.
                const int top = s.top;
                noMemberHere(c, u16(x, 0));
                c.writeMemory(top);
                LOp& l = c.op("getg");
                l.ki = u16(x, 2);
                l.slot2 = top;
                c.leaves(l);
                if (const Value* g = globalSeen(u16(x, 2)); g != nullptr && g->kind == ValueKind::Obj) noteFieldValue(s, top, *g);
                s.top = top + 1;
                c.fall(s);
                return;
            }
            case Op::InvokeImplicit: {  // u16 name, u16 global, u8 argc: receiver, arguments -> result
                // A bare name called in a method (2026-11-15: `Rect(...)` in Image.inkBox): where
                // the VM, as the region is made, finds the name no member of the class of the
                // object the function runs on, and the global is a value type a region makes (as
                // RCall's): the object checked to be of that class with no Table's keys changed
                // since (nomember), the global read into the receiver's slot (getg), and the value
                // made there. Anything else the VM's.
                madeInPlace.erase(c.i);
                const int argc = u8(x, 4), top = s.top, at = top - argc - 1;
                if (at < 1 || argc == 0) island();
                const Value* global = globalSeen(u16(x, 2));
                if (global == nullptr || !global->isObjType(ObjType::Class)) island();
                int place = -1;
                const ObjClass* const boxed = boxedClass(asClass(*global), argc, c.i, place);
                if (boxed == nullptr) island();
                noMemberHere(c, u16(x, 0));
                // The receiver's slot as it was on the step's way out, where the VM, doing the
                // instruction again, reads it (as GetOwn's, 2026-11-19).
                c.writeMemoryLater(at);
                LOp& read = c.op("getg");
                read.ki = u16(x, 2);
                read.slot2 = at;
                c.leaves(read);
                c.write(at, K{kMem});
                makeValue(c, boxed, place, at, at, argc, [&](int k) { return std::pair<int, bool>(top - argc + k, false); });
                s.top = at + 1;
                c.fall(s);
                return;
            }
            case Op::RCall: {  // u8 A, u8 F, u8 T, u8 S, u8 argc, u8 flags, u8 X1..X4, i32 slow, i32 resume
                // A value of a value type kept in the value itself, made from its header's byte
                // fields (`Color(r, g, b, a)`, B3), where slot F holds its class as the region is
                // made (the step checks it), nothing of a type given right before, and each part a
                // byte the region knows: its bytes put together. Any other call the VM's.
                madeInPlace.erase(c.i);
                const int a = u8(x, 0), argc = u8(x, 4), flags = u8(x, 5);
                const int callee = c.objectSlot(u8(x, 1));
                // A global function that is C++ native code may call itself (0.9.50277: std's maxOfOrNull's `compareValues(value, most)`, the
                // VM's at each item, so that its loop's region was refused and GridPane.numCols left at every call): marked leaf, or leafPlain
                // (no object but a string among its arguments, which RegionShared::callNative checks), where the slot held it as the region
                // was made; callnat, as a class's static's. WW_NATIVE_STATICS_VM=1: the VM's call, as before.
                if (!nativeStaticsVm() && argc <= 4) {
                    const Value* const seenThere = valueSeen(s, callee);
                    const K rk = s.kind(callee);
                    if (seenThere != nullptr && seenThere->isObjType(ObjType::Native) && (asNative(*seenThere)->leaf || asNative(*seenThere)->leafPlain) &&
                        (rk.bits == kEntry || inMemory(rk)) && callee < 256 && a < 256) {
                        auto* const call = new native::NativeStaticCall;
                        call->fn = seenThere->as.obj;
                        call->receiver = callee;
                        call->result = a;
                        call->argc = argc;
                        call->flags = static_cast<uint8_t>(flags & 0x0F);
                        call->constants = f.constants.data();
                        bool inPlace = true;
                        for (int k = 0; k < argc && inPlace; k++) {
                            const int xk = u8(x, 6 + k);
                            if ((flags & (1 << k)) != 0) {
                                call->x[k] = static_cast<uint8_t>(xk);
                            } else {
                                const int at = memorySlot(c, xk);
                                inPlace = at >= 0 && at < 256;
                                call->x[k] = static_cast<uint8_t>(at);
                            }
                        }
                        if (inPlace) {
                            c.writeMemoryLater(a);
                            LOp& l = c.op("callnat");
                            l.slot = 0;
                            l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                            c.leaves(l);
                            c.write(a, K{kMem});
                            s.top = u8(x, 2);
                            c.fall(s);
                            return;
                        }
                        delete call;
                    }
                }
                int place = -1;
                const ObjClass* const boxed = boxedValue(s, callee, argc, c.i, place);
                const ObjClass* const cls = place >= 0 ? nullptr : madeValue(s, callee, argc, c.i);
                if (cls == nullptr) {
                    // In a box, or in the variable's place WithPlace gave (2026-11-15): each part
                    // read as its field's kind (checked where the region only guesses it), the
                    // box made (mkbox: the VM's where a collection is due) or the place made
                    // ready (mkplace), then each field written into it.
                    if (boxed == nullptr) {
                        bool later = false;
                        if (const native::ObjectPlan* const plan = objectMade(s, callee, argc, c.i, later)) {
                            makeObject(c, plan, a, callee, [&](int k) { return std::pair<int, bool>(u8(x, 6 + k), (flags & (1 << k)) != 0); });
                            s.top = u8(x, 2);
                            c.fall(s);
                            return;
                        }
                        // (Made by the region once one of its class has been: the region made again makes it.)
                        if (later && planning(c.i)) {
                            likelyCalls.insert(c.i);
                            topsAfterCalls[c.i + 1] = u8(x, 2);
                            island();
                        }
                        planCall(s, x, c.i);
                        planConstruct(s, x, c.i);  // (0.9.50277: an object made, its initializer called from native code)
                        afterCall(x, c.i);
                        island();
                    }
                    makeValue(c, boxed, place, a, callee, argc, [&](int k) { return std::pair<int, bool>(u8(x, 6 + k), (flags & (1 << k)) != 0); });
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                const Reg acc = smallBits(c, cls, argc, [&](int k) { return std::pair<int, bool>(u8(x, 6 + k), (flags & (1 << k)) != 0); });
                c.writeMemoryLater(a);
                LOp& l = c.op("mksm", {acc}, {acc});
                l.slot = callee;
                l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(cls->smallId) << 32) | static_cast<uint64_t>(a));
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                c.leaves(l);
                c.write(a, K{kMem});
                noteValue(s, a, cls);
                s.top = u8(x, 2);
                c.fall(s);
                return;
            }
            case Op::RInvoke: {  // u8 A, u8 B, u8 T, u8 S, u8 argc, u8 flags, u8 X1..X4, u16 name, u16 cache, i32 slow, i32 resume
                // `list.add(x)` (2026-11-15): x written at the end of a packed list where its block
                // has room (pushi, pushb, pushf, pushsm), the step checking the list is one of x's
                // kind; anything else the VM's, the call made as before. Any other call the VM's.
                const int a = u8(x, 0), argc = u8(x, 4), flags = u8(x, 5);
                const Value& name = constant(u16(x, 10));
                // `list.toList()` (0.9.50277: GridPane.resolveSizes's `pref.toList()`, before its whole region's head, so the function not
                // callable and every GridPane.layout's call of it the VM's): the list's built-in toList called as the VM calls it (copylist,
                // RegionShared::copyList), and where TAG_COLLECTION follows with its type kept, typed as it types it, on at its target.
                // A slot seen holding anything else, the VM's. WW_TO_LIST_VM=1: the VM's, as before.
                if (!toListVm() && argc == 0 && name.isObjType(ObjType::String) && asString(name)->utf8() == "toList") {
                    const int list = c.objectSlot(u8(x, 1));
                    const Value* const seenThere = valueSeen(s, list);
                    const K lk = s.kind(list);
                    const size_t next = static_cast<size_t>(c.i) + 1;
                    const bool tagged = next < ins.size() && ins[next].op == Op::TagCollection;
                    uint64_t kept = 0;
                    if (tagged) {
                        const int cache = u16(ins[next], 0);
                        if (f.caches != nullptr && cache < static_cast<int>(f.cacheCount)) kept = f.caches[static_cast<size_t>(cache)].load(std::memory_order_acquire);
                        if (kept == 0 || !Value::object(reinterpret_cast<Obj*>(static_cast<uintptr_t>(kept))).isObjType(ObjType::TypeInfo)) island();
                    }
                    if ((seenThere != nullptr && !seenThere->isObjType(ObjType::List)) || !(lk.bits == kEntry || inMemory(lk))) island();
                    c.writeMemoryLater(a);
                    LOp& l = c.op("copylist");
                    l.slot = list;
                    l.slot2 = a;
                    l.ki = static_cast<int64_t>(kept);
                    l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(name.as.obj));
                    c.leaves(l);
                    c.write(a, K{kMem});
                    s.top = u8(x, 2);
                    if (!tagged) {
                        c.fall(s);
                        return;
                    }
                    c.go(static_cast<uint32_t>(i32(ins[next], 2)), s, c.op("jump"));
                    c.out.fallsThrough = false;
                    return;
                }
                if (coerced(c, name, a, argc, flags)) {
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                // A string's built-in method (0.9.50297: strings' `t.split(" ")`, `t.indexOf("a")`, `t.startsWith("on")`, the VM's call before,
                // which kept the loops around them out of their functions' regions): where the slot held a string as the region was made and
                // the VM has a built-in of the name for strings (the first any call on a string reaches), made by the VM's code (callnat's
                // built-in form, RegionShared::callNative), its arguments in memory, none an object but a string (it checks); a
                // TAG_COLLECTION right after, its type kept, typed as it types it and on at its target. A string's isEmpty, isNotEmpty and
                // hashCode are worked out below. Anything else in the slot as it runs, the VM's call. WW_STRING_METHODS_VM=1: as before.
                if (!stringMethodsVm() && argc <= 4 && name.isObjType(ObjType::String) && asString(name)->utf8() != "hashCode" &&
                    asString(name)->utf8() != "isEmpty" && asString(name)->utf8() != "isNotEmpty") {
                    const int receiver = c.objectSlot(u8(x, 1));
                    const Value* const seenThere = textSeen(s, receiver);
                    const K rk = s.kind(receiver);
                    const Fact* const rf = factOf(s, receiver);
                    const bool onText = (seenThere != nullptr && seenThere->isString()) || (rf != nullptr && rf->text);
                    // (Or a few of a list's that only compare or move its items, 0.9.50297: strings' sorting's `words.sort()`, where the
                    // slot held a list or the region made one; the call checks every item is a string, a number, a bool, a character or
                    // null, so that no compareTo or equals of WinterWolf's runs.)
                    const std::string& called = asString(name)->utf8();
                    const bool onList = !onText && ((seenThere != nullptr && seenThere->isObjType(ObjType::List)) || (rf != nullptr && rf->list)) &&
                                        (called == "sort" || called == "sorted" || called == "reverse" || called == "reversed" || called == "contains" ||
                                         called == "indexOf" || called == "lastIndexOf");
                    // (Or one of Bytes' number readers, 0.9.50321: JadeProbe's `bytes.uint32(i)`, the VM's call each time round before, which kept its
                    // scan's loop out of native code; on any core, a parallel section's too. WW_BYTES_READERS_VM=1: as before.)
                    static const bool bytesReadersVm = std::getenv("WW_BYTES_READERS_VM") != nullptr;
                    const bool onBytes = !onText && !onList && !bytesReadersVm && seenThere != nullptr && seenThere->isObjType(ObjType::Bytes) &&
                                         native::bytesReader(called);
                    if ((onText || onList || onBytes) && (rk.bits == kEntry || inMemory(rk)) && receiver < 256 && a < 256 &&
                        native::builtinMethodNamed(onText ? native::kBuiltinString : onList ? native::kBuiltinList : native::kBuiltinBytes, called)) {
                        const size_t next = static_cast<size_t>(c.i) + 1;
                        uint64_t kept = 0;
                        if (next < ins.size() && ins[next].op == Op::TagCollection) {
                            const int cache = u16(ins[next], 0);
                            if (f.caches != nullptr && cache < static_cast<int>(f.cacheCount)) kept = f.caches[static_cast<size_t>(cache)].load(std::memory_order_acquire);
                            if (kept != 0 && !Value::object(reinterpret_cast<Obj*>(static_cast<uintptr_t>(kept))).isObjType(ObjType::TypeInfo)) kept = 0;
                        }
                        // (A whole-number reader with its one argument, the position, an int (0.9.50321): the bytes read in place, rdbw, which checks
                        // the object is bytes and the number fits, anything else out to the VM's call, which throws past the end. By callnat before,
                        // C++ at each, which on JadeProbe's scan cost more than the VM's own loop. WW_BYTES_IN_PLACE_VM=1: callnat, as before.)
                        static const bool bytesInPlaceVm = std::getenv("WW_BYTES_IN_PLACE_VM") != nullptr;
                        const int width = called == "int16" || called == "uint16" ? 2 : called == "int32" || called == "uint32" ? 4 : called == "int64" ? 8 : 0;
                        if (onBytes && !bytesInPlaceVm && width != 0 && argc == 1 && (flags & 1) == 0) {
                            const Reg index = c.read(u8(x, 6), CI, true);
                            const Reg dst{a, CI};
                            LOp& l = c.op("rdbw", {dst, index}, {index}, {dst});
                            l.slot = receiver;
                            l.ki = width | (called[0] == 'i' ? 16 : 0);
                            c.leaves(l);
                            c.write(a, K{kInt});
                            s.top = u8(x, 2);
                            c.fall(s);
                            return;
                        }
                        auto* const call = new native::NativeStaticCall;
                        call->builtin = true;
                        call->bytesRead = onBytes;
                        call->name = name.as.obj;
                        call->type = reinterpret_cast<const void*>(static_cast<uintptr_t>(kept));
                        call->receiver = receiver;
                        call->result = a;
                        call->argc = argc;
                        call->flags = static_cast<uint8_t>(flags & 0x0F);
                        call->constants = f.constants.data();
                        bool inPlace = true;
                        for (int k = 0; k < argc && inPlace; k++) {
                            const int xk = u8(x, 6 + k);
                            if ((flags & (1 << k)) != 0) {
                                call->x[k] = static_cast<uint8_t>(xk);
                            } else {
                                const int at = memorySlot(c, xk);
                                inPlace = at >= 0 && at < 256;
                                call->x[k] = static_cast<uint8_t>(at);
                            }
                        }
                        if (inPlace) {
                            c.writeMemoryLater(a);
                            LOp& l = c.op("callnat");
                            l.slot = 0;
                            l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                            c.leaves(l);
                            c.write(a, K{kMem});
                            // (A list its type says holds strings, `t.split(" ")`'s List<string>: its iterator's items no numbers to guess.)
                            if (kept != 0) {
                                const auto* const t = reinterpret_cast<const ObjTypeInfo*>(static_cast<uintptr_t>(kept));
                                const bool texts = t->args.size() == 1 && t->args[0] != nullptr && t->args[0]->id == kTypeString && !t->args[0]->nullable;
                                if (t->id == kTypeList)
                                    noteFact(s, a, [texts](Fact& f) {
                                        f.list = true;
                                        f.textItems = texts;
                                        f.ofValues = texts;
                                    });
                            }
                            // (A string, where a string's method of these gives one: `t.upper().size`. A guess, which what reads it checks.)
                            if (onText && (called == "upper" || called == "lower" || called == "trim" || called == "trimIndent" || called == "trimMargin" ||
                                           called == "repeat"))
                                noteFact(s, a, [](Fact& f) { f.text = true; });
                            s.top = u8(x, 2);
                            if (kept == 0) {
                                c.fall(s);
                                return;
                            }
                            c.go(static_cast<uint32_t>(i32(ins[next], 2)), s, c.op("jump"));
                            c.out.fallsThrough = false;
                            return;
                        }
                        delete call;
                    }
                }
                // `set.contains(k)`, `map.containsKey(k)` (and `k in set`): the key looked up by the
                // VM's way, the region going on (2026-11-16, sets-maps-plan part 1), into the flag.
                if (argc == 1 && name.isObjType(ObjType::String) && (asString(name)->utf8() == "contains" || asString(name)->utf8() == "containsKey")) {
                    const int table = c.objectSlot(u8(x, 1));
                    const ObjType kind = tableKind(s, table, c.i);
                    if (kind != (asString(name)->utf8() == "contains" ? ObjType::Set : ObjType::Map)) island();
                    c.writeMemoryLater(a);
                    LOp& l = keyStep(c, "has", (flags & 1) != 0, u8(x, 6));
                    l.slot = table;
                    l.ret = static_cast<int64_t>(kind);
                    c.leaves(l);
                    c.write(a, K{kBool});
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                // A class's static that is C++ native code may call (an ObjNative marked leaf, 0.9.50277: TextFont.width's `__text.width(handle, s)`,
                // the VM's before, so TextFont.width no function native code could call, nor Font.width, Label.sizes, Component.sizes): where the
                // slot held the class as the region was made, made by the VM's code (callnat, RegionShared::callNative), its arguments in memory;
                // anything else there, or what the VM is to do, the VM's call.
                if (!nativeStaticsVm() && argc <= 4 && name.isObjType(ObjType::String)) {
                    const int receiver = c.objectSlot(u8(x, 1));
                    const Value* const seenThere = valueSeen(s, receiver);
                    const Value* const member = seenThere != nullptr && seenThere->isObjType(ObjType::Class) ? asClass(*seenThere)->findStatic(asString(name)) : nullptr;
                    const K rk = s.kind(receiver);
                    if (member != nullptr && member->isObjType(ObjType::Native) && (asNative(*member)->leaf || (asNative(*member)->leafPlain && !leafMathVm())) &&
                        (rk.bits == kEntry || inMemory(rk))) {
                        auto* const call = new native::NativeStaticCall;
                        call->cls = seenThere->as.obj;
                        call->name = asString(name);
                        call->receiver = receiver;
                        call->result = a;
                        call->argc = argc;
                        call->flags = static_cast<uint8_t>(flags & 0x0F);
                        call->constants = f.constants.data();
                        bool inPlace = true;
                        for (int k = 0; k < argc && inPlace; k++) {
                            const int xk = u8(x, 6 + k);
                            if ((flags & (1 << k)) != 0) {
                                call->x[k] = static_cast<uint8_t>(xk);
                            } else {
                                const int at = memorySlot(c, xk);
                                inPlace = at >= 0 && at < 256;
                                call->x[k] = static_cast<uint8_t>(at);
                            }
                        }
                        if (inPlace && receiver < 256 && a < 256) {
                            c.writeMemoryLater(a);
                            LOp& l = c.op("callnat");
                            l.slot = 0;
                            l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                            c.leaves(l);
                            c.write(a, K{kMem});
                            s.top = u8(x, 2);
                            c.fall(s);
                            return;
                        }
                        delete call;
                    }
                }
                // `s.hashCode()` of a string (emitter plan part 11.4): its built-in hashCode, which every call on a string
                // reaches before any extension, worked out here (hashstr: its hash where already worked out, else the
                // VM's); where the slot held a string as the region was made, a miss where it holds anything else then.
                if (argc == 0 && name.isObjType(ObjType::String) && asString(name)->utf8() == "hashCode") {
                    const int str = c.objectSlot(u8(x, 1));
                    const Value* seenThere = knownValue(s, str);
                    const K k = s.kind(str);
                    if (seenThere != nullptr && seenThere->isString() && (k.bits == kEntry || inMemory(k))) {
                        const Reg dst{a, CI};
                        LOp& l = c.op("hashstr", {dst}, {}, {dst});
                        l.slot = str;
                        c.leaves(l);
                        c.write(a, K{static_cast<uint16_t>(kInt)});
                        s.top = u8(x, 2);
                        c.fall(s);
                        return;
                    }
                }
                // `v.frozen()` where the checker found that nothing else holds the list and nothing looks at v after
                // (__frozenHere, the freeze-in-place plan): a list packed with plain items frozen here (frzh), the region
                // going on; anything else (a list of objects, another core's) the VM's call. Nothing the region holds is
                // the list: it is v's alone, and v is not read again. WW_FROZEN_HERE_VM=1: the VM's call, always.
                static const bool frozenHereVm = std::getenv("WW_FROZEN_HERE_VM") != nullptr;
                if (argc == 0 && !frozenHereVm && name.isObjType(ObjType::String) && asString(name)->utf8() == "__frozenHere") {
                    const int obj = c.objectSlot(u8(x, 1));
                    const K k = s.kind(obj);
                    if ((k.bits == kEntry || inMemory(k)) && a <= 0xFFFF && obj <= 0xFFFFFF) {
                        c.writeMemoryLater(a);
                        LOp& l = c.op("frzh");
                        l.slot = a;
                        l.slot2 = obj;
                        c.leaves(l);
                        c.write(a, K{kMem});
                        s.top = u8(x, 2);
                        c.fall(s);
                        return;
                    }
                }
                // `items.isEmpty()` and `isNotEmpty()` of a list or a string the slot held as the region was made
                // (2026-12-04): its size read (sizew, which checks it is one, a miss where it is not) against 0, no
                // longer the VM's call (a loop of the two, 69 ms to 9.4).
                if (argc == 0 && name.isObjType(ObjType::String) && (asString(name)->utf8() == "isEmpty" || asString(name)->utf8() == "isNotEmpty")) {
                    const int obj = c.objectSlot(u8(x, 1));
                    const Value* const seenThere = valueSeen(s, obj);
                    const K k = s.kind(obj);
                    // (Or a set's or a map's, its live entries, 2026-12-05.)
                    if (seenThere != nullptr &&
                        (seenThere->isObjType(ObjType::List) || seenThere->isString() || seenThere->isObjType(ObjType::Set) ||
                         seenThere->isObjType(ObjType::Map)) &&
                        (k.bits == kEntry || inMemory(k))) {
                        // (Not of bytes, which have neither: chklist, a miss there, the VM's call.)
                        LOp& chk = c.op("chklist");
                        chk.slot = obj;
                        c.leaves(chk);
                        const Reg dst{a, CI};
                        LOp& l = c.op("sizew", {dst}, {}, {dst});
                        l.slot = obj;
                        c.leaves(l);
                        c.write(a, K{static_cast<uint16_t>(kInt)});
                        c.op(asString(name)->utf8() == "isEmpty" ? "eqik" : "gtik", {dst}, {dst}).ki = 0;
                        c.write(a, K{kBool});
                        s.top = u8(x, 2);
                        c.fall(s);
                        return;
                    }
                }
                // (An object of a class's `add`, 0.9.50321, its own method, called as any other: JadeProbe's `hits.add(word)` of a SharedSet, which the
                // steps below took for a list's, a miss at each hit, the region dropped once those were many. WW_ADD_ON_OBJECTS_VM=1: as before.)
                static const bool addOnObjectsVm = std::getenv("WW_ADD_ON_OBJECTS_VM") != nullptr;
                const Value* const addedTo = addOnObjectsVm ? nullptr : valueSeen(s, c.objectSlot(u8(x, 1)));
                if (argc != 1 || !name.isObjType(ObjType::String) || asString(name)->utf8() != "add" || (addedTo != nullptr && addedTo->isObjType(ObjType::Instance))) {
                    planInvoke(s, registerCall(x, 22, 18, true), x, c.i, name);  // (a method the SSA tier may call itself: part 6)
                    afterCall(x, c.i);
                    island();
                }
                // (A list the region made empty with no type, its items strings as far as it tells, 0.9.50297: strings' sorting's `words.add(w)` of a
                // string, `words[0].size` after; anything else added, no longer. A guess: what reads its items checks them.)
                if (const Fact* const lf = factOf(s, c.objectSlot(u8(x, 1))); lf != nullptr && lf->textItems) {
                    const Fact* const vf = (flags & 1) ? nullptr : factOf(s, u8(x, 6));
                    const Value* const vv = (flags & 1) ? nullptr : textSeen(s, u8(x, 6));
                    const bool text = (flags & 1) ? constant(u8(x, 6)).isString() : (vf != nullptr && vf->text) || (vv != nullptr && vv->isString());
                    if (!text) noteFact(s, c.objectSlot(u8(x, 1)), [](Fact& f) { f.textItems = false; });
                }
                const int list = c.objectSlot(u8(x, 1));
                if (frameMapOrSet(s, list) || frameMapOrSet(s, pushedLocal(c.i, list))) {
                    // A set's add by the VM's way (sets-maps-plan parts 0 and 2, setadd): whether
                    // it was added, into the flag.
                    if (tableKind(s, list, c.i) != ObjType::Set) island();
                    const int keySlot = (flags & 1) ? -1 : memorySlot(c, u8(x, 6));
                    if (keySlot < 0) island();
                    c.writeMemoryLater(a);
                    LOp& l = c.op("setadd");
                    l.slot = list;
                    l.ki = keySlot;
                    l.ret = static_cast<int64_t>(ObjType::Set);
                    c.leaves(l);
                    c.write(a, K{kBool});
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                // A list that may hold null (2026-11-16): the steps add to it where its bits have
                // room (coverNulls keeps a word for each item its block has room for); a value
                // that may be null, to a list of ints, floats or bools, added from its slot (pushv).
                // (Or a packed list of ints, floats or bools none null, where the frame holds one, 2026-12-07: toww's
                // `List<bool>(1 << 20) { false }`, its `false` a slot the region holds in memory, added by pusho, which leaves
                // a packed list's add to the VM: a million ways out as toww starts. WW_PUSHV_NULLABLE_ONLY=1: as before.)
                static const bool pushvNullableOnly = std::getenv("WW_PUSHV_NULLABLE_ONLY") != nullptr;
                const int xk = u8(x, 6);
                if (const uint16_t w = static_cast<uint16_t>(s.kind(xk).bits & ~kEntry);
                    !(flags & 1) && (frameNullable(list) || (!pushvNullableOnly && framePlainPacked(list))) && w != kInt && w != kFloat && w != kByte && w != kWhole && valueClass(s, xk) == nullptr) {
                    const int valueSlot = c.objectSlot(xk);
                    if (a > 0xFFFF || valueSlot > 0xFFFFFF) island();
                    const K before = s.kind(a);
                    const bool had = s.kinds.find(a) != s.kinds.end();
                    const int flag = s.flag;
                    c.writeMemory(a);
                    if (had) s.kinds[a] = before;
                    else s.kinds.erase(a);
                    s.flag = flag;
                    LOp& l = c.op("pushv");
                    l.slot = list;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(a) << 24) | static_cast<uint64_t>(valueSlot));
                    l.jumpExit = c.exitHere();  // no room: the VM's, no miss
                    c.leaves(l);
                    c.write(a, K{kMem});
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                // An object (or anything else in memory, not a number nor a value type's value) added to a list that
                // keeps its items as values (emitter plan part 8: `kept.add(p)`): by the VM's add (pusho), the region going on.
                // (Not a whole number read from a list (2026-12-04, __colorFlood's `found.add(jx)`, `jx` read from `found`
                // itself: pusho to a list of ints left the region at each pixel found, three million times a floodOps run):
                // a number, as below.)
                if (const uint16_t w = static_cast<uint16_t>(s.kind(xk).bits & ~kEntry);
                    !(flags & 1) && w != kInt && w != kFloat && w != kByte && w != kWhole && w != kBool && valueClass(s, xk) == nullptr) {
                    const int valueSlot = c.objectSlot(xk);
                    if (a > 0xFFFF || valueSlot > 0xFFFFFF) island();
                    const K before = s.kind(a);
                    const bool had = s.kinds.find(a) != s.kinds.end();
                    const int flag = s.flag;
                    c.writeMemory(a);
                    if (had) s.kinds[a] = before;
                    else s.kinds.erase(a);
                    s.flag = flag;
                    LOp& l = c.op("pusho");
                    l.slot = list;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(a) << 24) | static_cast<uint64_t>(valueSlot));
                    l.jumpExit = c.exitHere();  // the VM's add, no miss
                    c.leaves(l);
                    c.write(a, K{kMem});
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                const char* stem = nullptr;
                Reg value{};
                if (flags & 1) {
                    const Value& v = constant(xk);
                    if (v.isFloat()) {
                        value = Reg{kScratchF, CF};
                        c.op("setfk", {value}, {}, {value}).kf = v.as.d;
                        stem = "pushf";
                    } else if (v.isInt() || v.isByte()) {
                        value = Reg{kScratchI, CI};
                        c.op("setik", {value}, {}, {value}).ki = v.as.i;
                        stem = v.isByte() ? "pushb" : "pushi";
                    } else {
                        island();
                    }
                } else if (const uint16_t w = static_cast<uint16_t>(s.kind(xk).bits & ~kEntry); w == kInt || w == kFloat || w == kByte) {
                    value = c.read(xk, w == kFloat ? CF : CI, false);
                    stem = w == kFloat ? "pushf" : w == kByte ? "pushb" : "pushi";
                } else if (const ObjClass* const cls = valueClass(s, xk); cls != nullptr && s.kind(xk).bits != kWhole) {
                    // A value of a value type: a Small one, or a Ref to an item (from[i]).
                    const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
                    if (cls->smallId == 0 || cls->smallId >= (1u << 24) || layout == nullptr || layout->size > 8 || a > 0xFFFF) island();
                    const int valueSlot = c.objectSlot(xk);
                    // Slot A written by the step: a copy of it wanted is made first; the way out
                    // keeps A as it was, which the VM's call reads (the list's own slot, maybe).
                    const K before = s.kind(a);
                    const bool had = s.kinds.find(a) != s.kinds.end();
                    const int flag = s.flag;
                    c.writeMemory(a);
                    if (had) s.kinds[a] = before;
                    else s.kinds.erase(a);
                    s.flag = flag;
                    LOp& l = c.op("pushsm");
                    l.slot = list;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(cls->smallId) << 40) | (static_cast<uint64_t>(a) << 24) |
                                                   static_cast<uint64_t>(valueSlot));
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                    l.jumpExit = c.exitHere();  // no room: the VM's, no miss
                    c.leaves(l);
                    c.write(a, K{kMem});
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                } else {
                    // Not typed in the region (a parameter): an int or a float as the typed
                    // instructions or the frame say, checked to be one.
                    const Cls guessed = c.guess(xk);
                    value = c.number(xk, guessed, true);
                    stem = guessed == CF ? "pushf" : "pushi";
                }
                const K before = s.kind(a);
                const bool had = s.kinds.find(a) != s.kinds.end();
                const int flag = s.flag;
                c.writeMemory(a);
                if (had) s.kinds[a] = before;
                else s.kinds.erase(a);
                s.flag = flag;
                LOp& l = c.op(stem, {value}, {value});
                l.slot = list;
                l.slot2 = a;
                // The true it gives dropped at once (`out.add(x)` written as a statement: a POP of it next): not written by
                // the emitted step (kf 1, 2026-12-08: four instructions of an add's eleven). Its C++, and the VM's add, write it.
                if (static_cast<size_t>(c.i) + 1 < ins.size() && ins[static_cast<size_t>(c.i) + 1].op == Op::Pop && a + 1 == u8(x, 2)) l.kf = 1;
                l.jumpExit = c.exitHere();  // no room: the VM's, no miss (2026-11-16: a list made afresh each call grows by the VM's add)
                c.leaves(l);
                c.write(a, K{kMem});
                s.top = u8(x, 2);
                c.fall(s);
                return;
            }
            case Op::WithDestinationAt:
                // The place the call after it makes its value in: the VM's way of making it where it
                // goes. A value the region makes (RCall) is put there by the SetIndex after; the VM,
                // given none, makes the same value as a value of its own.
                // So too before a method call given the place (destAtSlot, 0.9.50277: Component.sizes's `sizesCache = content.sizes()`): the
                // VM's call goes back to here (transfer's way out), and is given it.
                if (c.i + 1 >= static_cast<int>(ins.size())) island();
                if (const Op next = ins[static_cast<size_t>(c.i + 1)].op;
                    next != Op::RCall && !(next == Op::RInvoke && !fieldDestVm() && destAtSlot(s, c.i + 1) >= 0))
                    island();
                c.fall(s);
                return;
            case Op::PlaceIndex: {  // list index -> place: an item of a list of a value type's items, to be changed (B3)
                const int top = s.top;
                const int list = c.objectSlot(top - 2);
                const ObjClass* const cls = itemsClass(s, list);
                if (cls == nullptr || c.copiedElsewhere(top - 2)) island();
                const Reg index = c.read(top - 1, CI, true);
                LOp& l = c.op("placei", {index}, {index});
                l.slot = list;
                l.slot2 = top - 2;
                // Its items' class, as the list's other steps give theirs (lookAtListsOnce: one
                // class for every step, or the list is not looked at once).
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                c.leaves(l);
                c.write(top - 2, K{kMem});
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::Swap: {
                // The two on top changed round, where the next instruction pops the one on top
                // (`a[i] = V(...)`: the place under the value, dropped): the value moved down.
                const int top = s.top;
                // Two copies of other slots (2026-11-16: `k in set`, the key and the set pushed
                // and changed round for the call): which slot each copies, changed round.
                // (Or an int or a float in its register: moved to the other slot's.)
                auto copyOnly = [](const K& k) { return k.bits != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0; };
                auto number = [](const K& k) { return k.bits == kInt || k.bits == kFloat; };
                const K under = top >= 2 ? s.kind(top - 2) : K{}, over = top >= 2 ? s.kind(top - 1) : K{};
                if (top >= 2 && (copyOnly(under) || number(under)) && (copyOnly(over) || number(over)) && !(number(under) && number(over))) {
                    if (number(under)) {
                        const Cls cls = under.bits == kFloat ? CF : CI;
                        const Reg from{top - 2, cls}, to{top - 1, cls};
                        c.op(cls == CF ? "movf" : "movi", {to, from}, {from}, {to});
                    }
                    if (number(over)) {
                        const Cls cls = over.bits == kFloat ? CF : CI;
                        const Reg from{top - 1, cls}, to{top - 2, cls};
                        c.op(cls == CF ? "movf" : "movi", {to, from}, {from}, {to});
                    }
                    s.kinds[top - 2] = over;
                    s.kinds[top - 1] = under;
                    if (s.flag == top - 1 || s.flag == top - 2) s.flag = -1;
                    c.fall(s);
                    return;
                }
                // A value in memory under a copy of another slot (0.9.50277: Component.sizes's `sizesCache = content.sizes()`, the call's
                // result under `this` for the R_SET_PROP after, the VM's: its region left there at every call from native code once
                // Label.sizes was native, and was dropped as a callee): the value copied up (copyslot), the copy's kind moved down (read
                // from its source, as before). WW_SWAP_MEMORY_VM=1: the VM's, as before.
                static const bool swapMemoryVm = std::getenv("WW_SWAP_MEMORY_VM") != nullptr;
                if (!swapMemoryVm && top >= 2 && copyOnly(over) && over.src != top - 2 && over.src != top - 1 && (under.bits == kEntry || inMemory(under))) {
                    c.writeMemory(top - 1);
                    LOp& l = c.op("copyslot");
                    l.slot = top - 1;
                    l.slot2 = top - 2;
                    K moved{kMem};
                    moved.fact = under.fact;
                    s.kinds[top - 2] = over;
                    s.kinds[top - 1] = moved;
                    if (s.flag == top - 1 || s.flag == top - 2) s.flag = -1;
                    c.fall(s);
                    return;
                }
                // And the other way round (0.9.50321): a value in memory over a copy of another slot (`word in wanted` in a lambda, the set a
                // variable the lambda captures, R_GET_UPVALUE's, pushed over the key for the call; JadeProbe's scan): the value copied down,
                // the copy's kind moved up. WW_SWAP_MEMORY_VM=1: the VM's, as before.
                if (!swapMemoryVm && top >= 2 && copyOnly(under) && under.src != top - 2 && under.src != top - 1 && (over.bits == kEntry || inMemory(over))) {
                    c.writeMemory(top - 2);
                    LOp& l = c.op("copyslot");
                    l.slot = top - 2;
                    l.slot2 = top - 1;
                    K moved{kMem};
                    moved.fact = over.fact;
                    s.kinds[top - 1] = under;
                    s.kinds[top - 2] = moved;
                    if (s.flag == top - 1 || s.flag == top - 2) s.flag = -1;
                    c.fall(s);
                    return;
                }
                if (c.i + 1 >= static_cast<int>(ins.size()) || ins[static_cast<size_t>(c.i + 1)].op != Op::Pop || top < 2) island();
                move(c, top - 1, top - 2);
                c.fall(s);
                return;
            }
            case Op::GetOwnRef:
            case Op::GetPropRef:  // (where it is: for a number or an object, the same as a read)
            case Op::GetOwn:
            case Op::GetProp: {  // u16 name, u16 cache: obj -> value
                // A byte, int or float field of a value of a value type (B2: read off what an
                // inline op [] gave); anything else the VM's.
                const int top = s.top;
                const int obj = c.objectSlot(top - 1);
                const Value& name = constant(u16(x, 0));
                // A char's code, as RGetProp's (0.9.50297: Snippy's __pyDigitOf's `'0'.code`, a char constant setch writes): in memory, the
                // top's; any other property of a char the VM's. WW_TEXT_OPS_VM=1: as before.
                if (!textOpsVm()) {
                    const Fact* const cf = factOf(s, obj);
                    const Value* const cv = textSeen(s, obj);
                    if ((cf != nullptr && cf->character) || (cv != nullptr && cv->isChar())) {
                        const K ck = s.kind(obj);
                        if (!name.isObjType(ObjType::String) || asString(name)->utf8() != "code" || !(ck.bits == kEntry || inMemory(ck)) || top - 1 >= 256 ||
                            obj >= 256)
                            island();
                        auto* const call = new native::NativeStaticCall;
                        call->textOp = 6;
                        call->receiver = obj;
                        call->result = top - 1;
                        call->argc = 0;
                        call->constants = f.constants.data();
                        c.writeMemoryLater(top - 1);
                        LOp& l = c.op("callnat");
                        l.slot = 0;
                        l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                        c.leaves(l);
                        c.write(top - 1, K{kMem});
                        c.fall(s);
                        return;
                    }
                }
                // An entry of an enum the slot holds, as the region is made (2026-12-03: toww's `CpuMode.real`, read
                // off the class a global holds, missed each time and dropped VirtualMachine.currentMode's region): the
                // class checked (objcls), the entry written (setobj). Its class keeps it, and it is never another.
                if (const Value* const k = knownValue(s, obj); k != nullptr && k->isObjType(ObjType::Class) && name.isObjType(ObjType::String))
                    if (const Value* const entry = enumEntry(asClass(*k), asString(name)) != nullptr ? enumEntry(asClass(*k), asString(name))
                                                   : nestedVm() ? nullptr : nestedClass(asClass(*k), asString(name))) {
                        c.writeMemoryLater(top - 1);  // the class, where the VM does the instruction again
                        LOp& check = c.op("objcls");
                        check.slot = obj;
                        check.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(asClass(*k)));
                        c.leaves(check);
                        LOp& set = c.op("setobj");
                        set.slot = top - 1;
                        set.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(entry->as.obj));
                        c.write(top - 1, K{kMem});
                        noteFieldValue(s, top - 1, *entry);
                        c.fall(s);
                        return;
                    }
                if (name.isObjType(ObjType::String) && readStatic(c, s, obj, top - 1, asString(name))) {
                    c.fall(s);
                    return;
                }
                // A property with a getter, as RGetProp's (2026-12-07: toww's `regs.flags.interruptEnable` inside an `and`
                // chain, a stack-form GET_PROP, was read as a field, getpv, which missed every time it ran: the whole region of
                // VirtualMachine.afterInstruction was dropped after 256 misses, and with it the native calls of PitController.poll
                // and the rest, a trip each a guest instruction). Where the place's cache saw the VM call a getter, or the
                // object's class as the region is made has one of the name: the getter's call planned (planGetterAt, the object
                // and its result the top's), the instruction the VM's (an island, a way out but no miss) where it is not made.
                // WW_STACK_GETTERS_AS_FIELDS=1: as before.
                static const bool stackGettersAsFields = std::getenv("WW_STACK_GETTERS_AS_FIELDS") != nullptr;
                if (!stackGettersAsFields && name.isObjType(ObjType::String)) {
                    const ObjString* const pname = asString(name);
                    const Value* const v = knownValue(s, obj);
                    const bool seenGetter = cacheSeen(u16(x, 2)) == 2 ||
                                            (cacheSeen(u16(x, 2)) == 0 && v != nullptr && v->isObjType(ObjType::Instance) &&
                                             asInstance(*v)->cls->hasAccessors && asInstance(*v)->cls->getters.find(pname) != nullptr);
                    if (tracedPlace(c.i))
                        std::fprintf(stderr, "plan %s %u: field %s, cache seen %llu, known %s, getter seen %d\n", f.name.c_str(), x.at, pname->utf8().c_str(),
                                     static_cast<unsigned long long>(cacheSeen(u16(x, 2))), v == nullptr ? "none" : v->isObjType(ObjType::Instance) ? asInstance(*v)->cls->name->utf8().c_str() : "other",
                                     seenGetter ? 1 : 0);
                    if (seenGetter) {
                        bool many = false;
                        const auto* met = callClassesSeen(u16(x, 2), many);
                        if (many || !planning(c.i)) {
                        } else if (met != nullptr && !met->empty()) {
                            for (const NativeSeen::CallClass& k : *met)
                                if (k.cls->hasAccessors) planGetterAt(s, x, c.i, k.cls, pname, top - 1, top - 1, top - 1, top, 4);
                        } else if (v != nullptr && v->isObjType(ObjType::Instance) && asInstance(*v)->cls->hasAccessors) {
                            planGetterAt(s, x, c.i, asInstance(*v)->cls, pname, top - 1, top - 1, top - 1, top, 4);
                        }
                        if (auto chain = chains.find(c.i); chain != chains.end() && !chain->second.empty()) {
                            calls.at(c.i)->chained = true;
                            for (size_t k = 0; k + 1 < chain->second.size(); k++) chain->second[k]->chained = true;
                        }
                        // (As afterCall does for R_GET_PROP: the top after it, and its result's kind a guess for what reads it.)
                        if (!topsAfterCalls.count(c.i + 1)) topsAfterCalls[c.i + 1] = top;
                        if (const auto r = callResults.find(c.i); r != callResults.end() && (r->second == kInt || r->second == kFloat))
                            if (const uint16_t had = hints[top - 1]; had == 0 || had == r->second) hints[top - 1] = r->second;
                        island();
                    }
                }
                // A list's, bytes' or string's size read off the top, as RGetProp's (sizew; 0.9.50277: layout_cached_values's
                // `(children.size + columns - 1)` in Node.layout, a stack GET_PROP read as a field, getpv, which could not, so the
                // whole region of Node.layout left there each call and the rest was the VM's). The step checks what it reads; the
                // object kept where the VM does the instruction again. Off at first, measured slower (layout_cached_values
                // 1.02-1.06 against the build without it): more of Node.layout in its whole region, which a leaf node's call from the VM
                // entered only to return. On since 0.9.50277, Node.layout's recursive call now native: layout_classes 35,751 ways out to
                // 725 and 0.0273 s to 0.0258 (quiet, best of 7), layout_cached_values 0.0100 to 0.0099, jade_layout the same. WW_STACK_SIZE=0: off.
                // (A GET_PROP_REF too, 0.9.50371: `fun held() : int => boosts.size` in Drift, a miss each time, and with it every loop that
                // put held()'s body in place dropped after 256.)
                static const bool stackSizeVm = std::getenv("WW_STACK_SIZE") != nullptr && std::string(std::getenv("WW_STACK_SIZE")) == "0";
                if (!stackSizeVm && (x.op == Op::GetProp || x.op == Op::GetPropRef) && name.isObjType(ObjType::String) && asString(name)->utf8() == "size" && (sizedHere(s, obj, c.i) || sizeUnshaped(s, obj, u16(x, 2)))) {
                    c.writeMemoryLater(top - 1);
                    const Reg dst{top - 1, CI};
                    LOp& l = c.op("sizew", {dst}, {}, {dst});
                    l.slot = obj;
                    c.leaves(l);
                    c.write(top - 1, K{static_cast<uint16_t>(kInt)});
                    c.fall(s);
                    return;
                }
                // (A value type guessed from the frame alone, with no field of the name: a stale guess, the slot another's as the region
                // was made, and the object read as any object's field, 0.9.50277: GridPane.place's inlined `comp.prefSizeOverride`, its slot
                // a Size in the frame of the whole region made at a return, an island at every call. WW_STALE_VALUE_GUESS_VM=1: as before.)
                static const bool staleGuessVm = std::getenv("WW_STALE_VALUE_GUESS_VM") != nullptr;
                const ObjClass* vcls = valueClass(s, obj);
                if (const Fact* const vf = factOf(s, obj); !staleGuessVm && vcls != nullptr && (vf == nullptr || vf->value == nullptr) && name.isObjType(ObjType::String) &&
                                                           fieldOf(vcls, u16(x, 2), -1, asString(name)) == nullptr)
                    vcls = nullptr;
                // (Not known where two ways meet, one the VM's, or where a region starts after the value was made (0.9.50277: layout_cached_values's
                // `child.sizes().pref`, sizes() put in place at compile time, its call the VM's where the class differs; `inner.x` in the region
                // entered after the call of child.layout, read as an object's field, a miss each time): the value class whose shape the place's
                // cache saw, among those the globals hold, with a plain field of the name (valp*, which check the class), or a value of the
                // name inside it where a Ref to it is taken (refsub, which checks it too). WW_SHAPE_VALUE_GUESS_VM=1: as before.)
                if (vcls == nullptr && !shapeGuessVm() && seen != nullptr && name.isObjType(ObjType::String)) {
                    const bool refTaken = x.op == Op::GetPropRef || x.op == Op::GetOwnRef ||
                                          ((x.op == Op::GetProp || x.op == Op::GetOwn) && c.i + 1 < static_cast<int>(ins.size()) &&
                                           ins[static_cast<size_t>(c.i + 1)].op == Op::SetPlace && ins[static_cast<size_t>(c.i + 1)].at == x.next);
                    if (const ObjClass* const k = shapeValueClass(u16(x, 2))) {
                        const ValueField* const named = fieldOf(k, u16(x, 2), -1, asString(name));
                        if (plainField(k, u16(x, 2), -1, asString(name)) != nullptr || (refTaken && named != nullptr && named->kind == ValueField::Nested)) vcls = k;
                    }
                }
                if (vcls == nullptr && name.isObjType(ObjType::String))
                    if (const ObjClass* const k = frameValueClass(s, obj); k != nullptr && plainField(k, u16(x, 2), -1, asString(name)) != nullptr) vcls = k;
                if (tracedPlace(c.i)) {
                    const Fact* const kf = factOf(s, obj);
                    std::fprintf(stderr, "plan %s %u: object slot %d value class %s, fact value %s, kind %x src %d\n", f.name.c_str(), x.at, obj,
                                 vcls != nullptr ? vcls->name->utf8().c_str() : "none", kf != nullptr && kf->value != nullptr ? kf->value->name->utf8().c_str() : "-",
                                 static_cast<unsigned>(s.kind(obj).bits), s.kind(obj).src);
                }
                if (vcls == nullptr) {
                    // An object a field holds, read on through (`cells.cells`: the field of what a
                    // field holds, which the VM reads through for a value kept in the object):
                    // copied as RGetProp's getpv copies it, where the field held an object as the
                    // region was made (a copy of an object is the object), and known as RGetProp's
                    // is, to be looked at once. Anything else the VM's.
                    Value held;
                    if (!fieldValue(s, obj, u16(x, 2), -1, held) || held.kind != ValueKind::Obj) {
                        // Any other field, read as RGetProp reads one (objects plan part 1, 2026-11-20:
                        // a global's field, `g.eip`, and a chain's last, `r.flags.zero`, were the
                        // VM's, the region leaving and coming back each time round, twice the VM's
                        // own time): a number kept as its payload alone, as the place's cache saw
                        // it, into a register (getpi, getpf); anything else as it is, into the slot
                        // (getpv). Each checks the object's class against the cache as it runs, and
                        // leaves for the VM where it differs.
                        const uint64_t seen = cacheSeen(u16(x, 2));
                        int cls = -1;
                        if ((seen & 0x80) != 0 && (seen & 3) == static_cast<uint64_t>(ValueKind::Float)) cls = CF;
                        else if ((seen & 0x80) != 0 && (seen & 3) == static_cast<uint64_t>(ValueKind::Int)) cls = CI;
                        c.writeMemoryLater(top - 1);  // the object, where the VM does the instruction again
                        LOp* l;
                        K made{kMem};
                        if (cls >= 0) {
                            const Reg dst{top - 1, static_cast<Cls>(cls)};
                            l = &c.op(cls == CF ? "getpf" : "getpi", {dst}, {}, {dst});
                            made = K{static_cast<uint16_t>(cls == CF ? kFloat : kInt)};
                        } else {
                            l = &c.op("getpv");
                            l->slot2 = top - 1;
                            // (Of GET_OWN_REF and GET_PROP_REF, a value kept inside the object copied as the Ref to it the field holds, as the
                            // VM copies it, 0.9.50277: jade_layout's `return sizesCache` in Component.sizes missed each time, its region dropped
                            // after 256, and every minSize, prefSize and maxSize call the VM's. kf 1: a Ref taken. WW_GETPV_REF_VM=1: as before.)
                            if ((x.op == Op::GetOwnRef || x.op == Op::GetPropRef) && !getpvRefVm()) l->kf = 1;
                        }
                        l->slot = obj;
                        l->ki = cacheAddress(u16(x, 2));
                        l->field = name.isObjType(ObjType::String) ? asString(name) : nullptr;
                        l->ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(l->field));
                        c.leaves(*l);
                        c.write(top - 1, made);
                        if (cls < 0) noteFact(s, top - 1, [&](Fact& f) { f.from = c.i; });
                        // (A field declared a value type, 0.9.50277: its class a guess for what reads the value next, which checks it; layout_cached_values's
                        // inlined `sizes()`, `return cached`, read on as `.pref`, a miss each time. WW_DECLARED_VALUES_VM=1: as before.)
                        if (cls < 0)
                            if (const ObjClass* const declared = declaredValueClass(s, obj, name, u16(x, 2))) noteValue(s, top - 1, declared);
                        c.fall(s);
                        return;
                    }
                    // The object's slot as it was on the step's way out, where the VM, doing the
                    // instruction again, reads it (2026-11-19: a receiver pushed as a copy of
                    // `this`, never written, was taken as written where a read of a field missed,
                    // and the VM read what the slot held before; bench/snippy/inlined_receiver.ww).
                    c.writeMemoryLater(top - 1);
                    LOp& l = c.op("getpv");
                    l.slot = obj;
                    l.slot2 = top - 1;
                    l.ki = cacheAddress(u16(x, 2));
                    l.field = name.isObjType(ObjType::String) ? asString(name) : nullptr;
                    l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(l.field));
                    c.leaves(l);
                    c.write(top - 1, K{kMem});
                    noteFact(s, top - 1, [&](Fact& f) { f.from = c.i; });
                    noteFieldValue(s, top - 1, held);
                    if (const NativeSeen::List* const l = listOf(held); l != nullptr && l->store == ListStore::Items && l->itemClass != nullptr)
                        noteItems(s, top - 1, l->itemClass);
                    c.fall(s);
                    return;
                }
                const ValueField* const field = name.isObjType(ObjType::String) ? plainField(vcls, u16(x, 2), -1, asString(name)) : nullptr;
                // A field that is a value itself, where it is (0.9.50277: Component.maxSize's `sizes().max`, a Sizes kept inside the
                // component, the Ref sizes() gives back): a Ref one deeper (refsub, which checks the value is of the class), its
                // class noted for what reads it next. Of GET_PROP and GET_OWN, which copy it, the VM's as before.
                // (Of GET_PROP and GET_OWN right before a SET_PLACE, 0.9.50277: layout_values's `val pref = child.sizes().pref`, the
                // Sizes the call gave back, its Dimension copied into the variable's place: the same Ref, which the SET_PLACE after
                // copies from as the VM's setPlace does, the copy GET_PROP made never seen. Before, an island from the call on, Node.layout's
                // regions dropped and every child.sizes() the VM's. WW_REF_SUB_PLACE_VM=1: as before.)
                static const bool subPlaceVm = std::getenv("WW_REF_SUB_PLACE_VM") != nullptr;
                const bool placedNext = !subPlaceVm && (x.op == Op::GetProp || x.op == Op::GetOwn) && c.i + 1 < static_cast<int>(ins.size()) &&
                                        ins[static_cast<size_t>(c.i + 1)].op == Op::SetPlace && ins[static_cast<size_t>(c.i + 1)].at == x.next && !jumpedTo(c.i + 1);
                if (field == nullptr && (x.op == Op::GetPropRef || x.op == Op::GetOwnRef || placedNext) && !refSubVm() && name.isObjType(ObjType::String))
                    if (const ValueField* const nested = fieldOf(vcls, u16(x, 2), -1, asString(name));
                        nested != nullptr && nested->kind == ValueField::Nested && nested->cls != nullptr && nested->cls->isValue) {
                        c.writeMemoryLater(top - 1);  // (the value, where the VM does the instruction again)
                        LOp& l = c.op("refsub");
                        l.slot = obj;
                        l.slot2 = top - 1;
                        l.ki = static_cast<int64_t>(nested->offset);
                        l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(vcls));
                        c.leaves(l);
                        c.write(top - 1, K{kMem});
                        noteValue(s, top - 1, nested->cls);
                        if (placedNext) refSubPlaced.insert(c.i);
                        c.fall(s);
                        return;
                    }
                if (field == nullptr) island();
                const bool isFloat = field->kind == ValueField::Float || float32Field(*field), isByte = field->kind == ValueField::Narrow && !isFloat;
                const Reg dst{top - 1, isFloat ? CF : CI};
                LOp& l = c.op(fieldStep("valp", *field), {dst}, {}, {dst});
                l.slot = obj;
                l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(vcls->smallId) << 32) | field->offset);
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(vcls));
                c.leaves(l);
                c.write(top - 1, K{static_cast<uint16_t>(isFloat ? kFloat : isByte ? kByte : kInt)});
                c.fall(s);
                return;
            }
            case Op::PopUnder: {  // u16 count: the top moved down over the `count` below it, which go
                // (The end of a block that gives a value, an inline op [] put in place, B2.) The
                // VM closes what a closure has of those slots: none where the region makes none.
                const int count = u16(x, 0);
                const int top = s.top;
                const int first = top - 1 - count;
                if (makesClosures() || first < 0) island();
                for (const auto& [y, k] : s.kinds)
                    if (y < first && (k.bits & (kCopies | kWhole)) != 0 && k.src >= first && k.src < top) island();
                if (count > 0) move(c, top - 1, first);
                s.top = first + 1;
                c.fall(s);
                return;
            }
            case Op::OwnLocal: {  // u16 slot
                // A Ref to an item the region made (a value kept in the value itself, a Color):
                // a copy of it; a number in a register as it is. Anything else the VM's.
                const int slot = u16(x, 0);
                const K k = s.kind(slot);
                if (k.bits == kCopy && k.src >= 0) {
                    // A copy of a slot as entered, not made yet (an argument of an inline body
                    // that is a parameter passed on: `image[x, y] = c`, 2026-11-13): made now,
                    // then taken as its own as one in memory is.
                    const ObjClass* const cls = valueClass(s, k.src) != nullptr ? valueClass(s, k.src) : valueClass(s, slot);
                    const ValueLayout* const layout = cls != nullptr ? cls->layout.load(std::memory_order_acquire) : nullptr;
                    if (cls == nullptr || cls->smallId == 0 || layout == nullptr || layout->size > 8) island();
                    c.writeMemory(slot);
                    LOp& copy = c.op("copyslot");
                    copy.slot = slot;
                    copy.slot2 = k.src;
                    LOp& l = c.op("ownsm");
                    l.slot = slot;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(cls->smallId) << 32) | layout->size);
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                    c.leaves(l);
                    c.write(slot, K{kMem});
                    noteValue(s, slot, cls);
                } else if (k.bits == kEntry || inMemory(k)) {
                    const ObjClass* const cls = valueClass(s, slot);
                    const ValueLayout* const layout = cls != nullptr ? cls->layout.load(std::memory_order_acquire) : nullptr;
                    // (A Ref to a value not small, or to one of a class not known here, 0.9.50277: layout_cached_values's inlined `sizes()`, the
                    // Sizes kept in the node copied out of it, `return cached`; the VM's before, a miss each time and Node.layout dropped:
                    // made the variable's own as the VM makes it, ownref. WW_OWN_REF_VM=1: as before.)
                    static const bool ownRefVm = std::getenv("WW_OWN_REF_VM") != nullptr;
                    if (!ownRefVm && (cls == nullptr || cls->smallId == 0 || layout == nullptr || layout->size > 8)) {
                        LOp& l = c.op("ownref");
                        l.slot = slot;
                        c.leaves(l);
                        c.write(slot, K{kMem});
                        if (cls != nullptr) noteValue(s, slot, cls);
                        c.fall(s);
                        return;
                    }
                    if (cls == nullptr) {
                        // What the slot holds not known (null on one way, a value on another:
                        // `getOrNull`'s, 2026-11-13): anything but a Ref as it is, a Ref the VM's.
                        LOp& l = c.op("ownsm");
                        l.slot = slot;
                        c.leaves(l);
                        c.write(slot, K{kMem});
                        c.fall(s);
                        return;
                    }
                    if (cls->smallId == 0 || layout == nullptr || layout->size > 8) island();
                    LOp& l = c.op("ownsm");
                    l.slot = slot;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(cls->smallId) << 32) | layout->size);
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                    c.leaves(l);
                    c.write(slot, K{kMem});
                    noteValue(s, slot, cls);
                } else if ((k.bits & (kInt | kFloat | kByte | kBool)) == 0 || (k.bits & ~(kInt | kFloat | kByte | kBool)) != 0) {
                    island();
                }
                c.fall(s);
                return;
            }
            case Op::JumpIfNotClass: {  // u16 global, i32 target: value ->, on to the target unless of exactly that class
                const int top = s.top;
                LOp& l = c.op("clsflag");
                // (An object the region made itself, of the class the global holds as the region is made: never of
                // another, but where the global is given another class: a miss too.)
                bool madeHere = false;
                if (const Fact* known = factOf(s, c.objectSlot(top - 1)); known != nullptr && known->made != nullptr)
                    if (const Value* g = globalSeen(u16(x, 0)); g != nullptr && g->isObjType(ObjType::Class) && asClass(*g) == known->made) madeHere = true;
                l.slot = c.objectSlot(top - 1);
                // A copy of a slot as entered (`this`, pushed for the check): that slot, the same object.
                if (const K k = s.kind(static_cast<int>(l.slot)); k.bits == kCopy && k.src >= 0 && s.kind(k.src).bits == kEntry) l.slot = k.src;
                l.ki = u16(x, 0);
                State after = s;
                after.top = top - 1;
                after.flag = -1;  // the flag holds the answer, no slot's bool
                // An object as the region was entered (an extension's `this`: no step before it
                // writes the slot) is of the class every time round or none (2026-11-13): where it
                // is not, a way out, the VM's way left to the VM, not taken into the region as an
                // island (which would bar lists looked at once and loop templates).
                // A miss where it is not, as a guess that fails is: past the VM's limit of them the
                // region is left to the VM (whose own lookup of the call does as well).
                // (Not where the object the frame held as the region was made is of another class: a method of the class
                // put in place, called on a subclass's object, 2026-12-04, toww's `read32(r)` in `fun Wide.readL`, every
                // time the call; both ways then the region's.)
                bool otherSeen = false;
                if (const Value* held = frameAt(static_cast<int>(l.slot)); held != nullptr && held->isObjType(ObjType::Instance))
                    if (const Value* g = globalSeen(u16(x, 0)); g != nullptr && g->isObjType(ObjType::Class) && asInstance(*held)->cls != asClass(*g)) otherSeen = true;
                // (Nor before the region has counted what runs, nor where the counts saw the other way taken, 0.9.50371: a loop's variable
                // over raiders, `r.acceleration()` of a method of Ship put in place, written each time round by the loop's own region or
                // the VM and so as entered here: never exactly a Ship, a miss each time round. WW_CLASS_WAY_VM=1: as before.)
                static const bool classWayVm = std::getenv("WW_CLASS_WAY_VM") != nullptr;
                const bool otherRan = [&] {
                    if (classWayVm) return false;
                    if (seen == nullptr || seen->runs.empty()) return counting;
                    const auto ran = seen->runs.find(static_cast<uint32_t>(i32(x, 2)));
                    return ran != seen->runs.end() && ran->second != 0;
                }();
                const bool entered = (s.kind(static_cast<int>(l.slot)).bits == kEntry && !otherSeen && !otherRan) || madeHere;
                s = after;
                if (entered) {
                    LOp& j = c.op("jfalse");
                    j.jumpExit = c.exitTo(static_cast<uint32_t>(i32(x, 2)), after);
                    if (c.lowering) c.out.exits.back().miss = true;
                } else {
                    c.go(static_cast<uint32_t>(i32(x, 2)), after, c.op("jfalse"));
                }
                c.fall(after);
                return;
            }
            case Op::RGetUpvalue: {  // u8 A, u8 T, u16 upvalue: slot A = what the captured variable holds
                const int a = u8(x, 0);
                c.writeMemory(a);
                LOp& l = c.op("getuv");
                l.slot2 = a;
                l.ki = u16(x, 2);
                // A function the variable held as the region was made (2026-12-04: a captured local function called
                // in a loop, Snippy's module-level `def`s): a guess the call's check makes (CallInfo::byProto).
                // (And since 0.9.50321 a set, a map, a list, bytes, a string or an object of a class it held: what the steps on it guess, as of a local's
                // (`wanted.contains(word)`, `bytes[i]`, `hits.add(word)` of a SharedSet in JadeProbe's `bytes.parallelChunks { }`, the VM's each time round before, which kept the loop out of
                // native code). Each step on it checks what it holds as it runs. WW_CAPTURED_VALUES_VM=1: as before.)
                static const bool capturedValuesVm = std::getenv("WW_CAPTURED_VALUES_VM") != nullptr;
                if (seen != nullptr && u16(x, 2) < seen->upvalues.size())
                    if (const Value& held = seen->upvalues[u16(x, 2)];
                        held.isObjType(ObjType::Closure) ||
                        (!capturedValuesVm && (held.isObjType(ObjType::Set) || held.isObjType(ObjType::Map) || held.isObjType(ObjType::List) ||
                                               held.isObjType(ObjType::Bytes) || held.isString() || held.isObjType(ObjType::Instance))))
                        noteFact(s, a, [&](Fact& known) {
                            known = Fact{};
                            known.hasObject = true;
                            known.object = held;
                            known.captured = true;
                        });
                s.top = u8(x, 1);
                c.fall(s);
                return;
            }
            case Op::AssertNotNull: {  // value -> value, null thrown for by the VM
                const int top = s.top;
                const K k = s.kind(top - 1);
                if ((k.bits & (kInt | kFloat | kByte | kBool)) != 0 && (k.bits & ~(kInt | kFloat | kByte | kBool)) == 0) {
                    c.fall(s);  // a number in a register: never null
                    return;
                }
                LOp& l = c.op("notnull");
                l.slot = c.objectSlot(top - 1);
                c.leaves(l);
                c.fall(s);
                return;
            }
            case Op::CheckReturn:  // u8 type: value [class] -> value, the VM's throw where it does not fit
            case Op::CheckType: {  // u16 the variable's name, u8 type: value class -> value, the VM's throw where it does not fit
                // A class type's (2026-12-03, toww's `var op : Instruction? = ...`, which left its loop each time round,
                // and VirtualMachine.currentMode's result, whose way out at each return dropped calls to it): checked
                // by the step, null or an object of that class, a subclass's by the VM's check; anything else the
                // VM's, which throws. A result an int, a float or a bool where the region knows it is: nothing to
                // check. Other types stay the VM's.
                const uint8_t type = x.op == Op::CheckReturn ? u8(x, 0) : u8(x, 2);
                const int top = s.top;
                if (x.op == Op::CheckReturn && (type & kTypeMask) != kTypeInstance) {
                    const uint16_t bits = s.kind(top - 1).bits;
                    if ((type == kTypeInt && bits == kInt) || (type == kTypeFloat && bits == kFloat) || (type == kTypeBool && bits == kBool)) {
                        c.fall(s);
                        return;
                    }
                    // A bool as memory holds it, or as entered (a call's result, taken as of the kind its callee
                    // returns: 2026-12-03, toww's matches returning physMatches'): checked as it is loaded into the
                    // flag (the VM's where it is not one), as a jump on it does.
                    if (type == kTypeBool && (bits & (kEntry | kMem)) != 0 && (bits & ~(kEntry | kMem | kBool)) == 0) {
                        LOp& l = c.op("loadflag");
                        l.slot = top - 1;
                        c.leaves(l);
                        s.flag = top - 1;
                        s.kinds[top - 1] = memorySlots.count(top - 1) ? K{kMem} : K{kBool};
                        c.fall(s);
                        return;
                    }
                    // A byte (an item of a Bytes, 2026-12-03: toww's physReadByte, `return ram[addr]`) returned as an
                    // int: made one, as the VM's check does (widenedByte); the same whole number in its register.
                    if (type == kTypeInt && (bits & (kByte | kWhole)) != 0 && (bits & ~(kByte | kWhole | kInt)) == 0) {
                        c.read(top - 1, CI, false);
                        c.write(top - 1, K{kInt});
                        c.fall(s);
                        return;
                    }
                    // An int or a float in its register on one way and as entered (checked as it was loaded) on another (0.9.50277: Font.width's
                    // `engineAt(scale).width(text)`, a call native code makes on one way, the VM's on the other: its region left here at
                    // every return, from under its callers' native calls, and was dropped as a callee): one already, as a number read takes it.
                    // WW_RETURN_ENTRY_VM=1: the VM's, as before.)
                    static const bool returnEntryVm = std::getenv("WW_RETURN_ENTRY_VM") != nullptr;
                    if (!returnEntryVm && ((type == kTypeInt && (bits & ~kEntry) == kInt) || (type == kTypeFloat && (bits & ~kEntry) == kFloat))) {
                        c.number(top - 1, type == kTypeInt ? CI : CF, type == kTypeInt);
                        c.write(top - 1, K{type == kTypeInt ? kInt : kFloat});
                        c.fall(s);
                        return;
                    }
                    // An int or a float of no kind known (a field read, `return _value`, 2026-12-04: toww's EFlags.current,
                    // whose way out at that return, from under its callers' native calls, dropped them): read as one, as a
                    // number read is, the VM's where it is not one (which throws, or makes it one).
                    if ((type == kTypeInt || type == kTypeFloat) && (bits & (kInt | kFloat | kBool | kByte | kWhole | kCopyI | kCopyF)) == 0) {
                        const Cls cls = type == kTypeInt ? CI : CF;
                        const Reg read = c.number(top - 1, cls, true), own{top - 1, cls};
                        if (!(read == own)) c.op(type == kTypeInt ? "movi" : "movf", {own, read}, {read}, {own});
                        c.write(top - 1, K{type == kTypeInt ? kInt : kFloat});
                        c.fall(s);
                        return;
                    }
                    // A list, or a frozen one (the freeze-in-place plan: a function that builds a list and returns it
                    // frozen, `return v.frozen()`, left here at each return): checked by the step (chkretl), anything
                    // else the VM's, which throws where it does not fit. WW_RETURN_LISTS_VM=1: the VM's, as before.
                    static const bool returnListsVm = std::getenv("WW_RETURN_LISTS_VM") != nullptr;
                    if (!returnListsVm && ((type & kTypeMask) == kTypeList || (type & kTypeMask) == kTypeFrozenList) &&
                        (bits & (kInt | kFloat | kByte | kBool | kWhole | kCopyI | kCopyF)) == 0) {
                        const int at = c.objectSlot(top - 1);
                        LOp& l = c.op("chkretl");
                        l.slot = at;
                        l.ki = ((type & kTypeMask) == kTypeFrozenList ? 1 : 0) | ((type & kTypeNullable) != 0 ? 2 : 0);
                        c.leaves(l);
                        c.fall(s);
                        return;
                    }
                }
                // A String, List, Map, Range or Bytes returned (0.9.50277: GridPane.positions's `: List<int>`, its whole region left at the
                // return each time, and dropped as a callee): its ObjType checked (fitot), null where the type takes it; anything else the
                // VM's, which throws. WW_RETURN_BUILTIN_VM=1: the VM's, as before.
                static const bool builtinReturnVm = std::getenv("WW_RETURN_BUILTIN_VM") != nullptr;
                if (!builtinReturnVm && x.op == Op::CheckReturn && objTypeOfParam(type) >= 0 &&
                    (s.kind(top - 1).bits & (kInt | kFloat | kByte | kBool | kWhole | kCopyI | kCopyF)) == 0) {
                    LOp& l = c.op("fitot");
                    l.slot = c.objectSlot(top - 1);
                    l.ki = type;
                    l.ret = objTypeOfParam(type);
                    c.leaves(l);
                    c.fall(s);
                    return;
                }
                if ((type & kTypeMask) != kTypeInstance) island();
                const K k = s.kind(top - 2);
                if ((k.bits & (kInt | kFloat | kByte | kBool)) != 0) island();  // (a number: no object of a class)
                LOp& l = c.op("fitst");
                l.slot = c.objectSlot(top - 2);
                l.slot2 = c.objectSlot(top - 1);
                l.ki = type;
                // (The class, where known, for the SSA tier's objects kept in registers: one of that class, no check.)
                if (const Value* cv = knownValue(s, top - 1); cv != nullptr && cv->isObjType(ObjType::Class))
                    l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(cv->as.obj));
                c.leaves(l);
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::IsType: {  // u8 type: value class -> bool
                // `x is C` of a class (2026-12-03, toww's `when (op) { is CallNearOp, ... }` in Instruction.kind, whose 8 IS_TYPEs
                // kept the getter from native code, every caller's call of it the VM's): the flag = the value is an object of the
                // class in the slot above it, or of a class that class fits (RegionShared::fitsType, as the VM's matchesType);
                // null as the type takes it. Anything else (a number, a type not a class) the VM's.
                const int top = s.top;
                const uint8_t type = u8(x, 0);
                // `x is int`, float, number, string or bool (2026-12-03, Snippy's `v_a is int and v_b is int ? v_a + v_b :
                // ...`, which left its function's region at each, slower than the VM): the value's kind (iskind), no
                // class above it; one the region holds in a register the VM's, as before.
                // Any other built-in type but null alone too (2026-12-04, Snippy's `o is open List<any?>`, whose
                // FrozenList IS_TYPE left the region at each method call): as the VM's matchesType finds it.
                if (const uint8_t t = type & kTypeMask; isBuiltinTypeId(t) && t != kTypeNull) {
                    isKind(c, top - 1, type);
                    c.fall(s);
                    return;
                }
                if ((type & kTypeMask) != kTypeInstance) island();
                if ((s.kind(top - 2).bits & (kInt | kFloat | kByte | kBool)) != 0) island();
                LOp& l = c.op("istyp");
                l.slot = c.objectSlot(top - 2);
                l.slot2 = c.objectSlot(top - 1);
                l.ki = type;
                // (The class the global holds as the region is made, where no interface: a number or a string not of it.)
                if (const Value* cv = knownValue(s, top - 1); cv != nullptr && cv->isObjType(ObjType::Class) && !asClass(*cv)->isInterface)
                    l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(cv->as.obj));
                l.ki = type;
                // (Its way out no miss: an object of no class, a string in a list of `any`, is the VM's each time, no guess
                // that failed; as a miss, the region was dropped.)
                l.exit = c.exitHere();
                s.flag = -1;  // the flag register holds the answer, no slot's bool
                c.write(top - 2, K{kBool});
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::WithTypes: {  // type -> (the type arguments of the call after it)
                // `list.sum()`, std's generic List.sum (0.9.50277: GridPane.sizes's `t.colPref.sum()`, four a call, each its region's way out
                // here and the VM's call): where the list slot held a list as the region was made and the type argument is int or float,
                // its total made by sumlist (RegionShared::listSum, which checks the call still finds std's), on past the R_INVOKE; a miss
                // the VM's, here. Any other WITH_TYPES the VM's. WW_LIST_SUM_VM=1: the VM's, as before.
                static const bool sumVm = std::getenv("WW_LIST_SUM_VM") != nullptr;
                const size_t next = static_cast<size_t>(c.i) + 1;
                if (sumVm || next + 1 >= ins.size() || ins[next].op != Op::RInvoke || u8(ins[next], 4) != 0) island();
                const Ins& call = ins[next];
                const Value& name = constant(u16(call, 10));
                if (!name.isObjType(ObjType::String) || asString(name)->utf8() != "sum") island();
                const Value* const type = knownValue(s, s.top - 1);
                if (type == nullptr || !type->isObjType(ObjType::TypeInfo)) island();
                const ObjTypeInfo* const t = static_cast<const ObjTypeInfo*>(type->as.obj);
                if (t->args.size() != 1 || t->args[0] == nullptr || t->args[0]->nullable || (t->args[0]->id != kTypeInt && t->args[0]->id != kTypeFloat)) island();
                const int list = c.objectSlot(u8(call, 1));
                const Value* const seenThere = valueSeen(s, list);
                const K lk = s.kind(list);
                if ((seenThere != nullptr && !seenThere->isObjType(ObjType::List)) || !(lk.bits == kEntry || inMemory(lk))) island();  // (none seen: sumlist checks)
                const int a = u8(call, 0);
                c.writeMemoryLater(a);
                LOp& l = c.op("sumlist");
                l.slot = list;
                l.slot2 = a;
                l.ki = t->args[0]->id;
                l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(name.as.obj));
                c.leaves(l);
                c.write(a, K{kMem});
                s.top = u8(call, 2);
                c.go(ins[next + 1].at, s, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::CachedType: {  // u16 cache, i32 target: -> [type, at target]
                // A type with nothing in it that changes (`x is open List<any?>`, 2026-12-04), made the first time and
                // kept in the place's cache: the one kept where the region is made, which is never freed (a type is kept
                // as long as the VM), pushed, and on at the target; one not made yet the VM's.
                const int cache = u16(x, 0);
                if (f.caches == nullptr || cache >= static_cast<int>(f.cacheCount)) island();
                const uint64_t kept = f.caches[static_cast<size_t>(cache)].load(std::memory_order_acquire);
                if (kept == 0) island();
                const Value type = Value::object(reinterpret_cast<Obj*>(static_cast<uintptr_t>(kept)));
                if (!type.isObjType(ObjType::TypeInfo)) island();
                c.writeMemory(s.top);
                LOp& set = c.op("setobj");
                set.slot = s.top;
                set.ret = static_cast<int64_t>(kept);
                noteFieldValue(s, s.top, type);
                s.top++;
                c.go(static_cast<uint32_t>(i32(x, 2)), s, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::IsFull: {  // value type -> bool
                // `x is open List<any?>`'s (2026-12-04, Snippy's method calls): a type whose arguments take anything,
                // as IS_TYPE's (isKind); any other (`List<int>`, a class's) the VM's.
                const int top = s.top;
                const int type = plainTypeOf(s, top - 1);
                if (type < 0) island();
                isKind(c, top - 2, static_cast<uint8_t>(type));
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::CastFull: {  // u8 safe: value type -> value
                const int top = s.top;
                const int type = plainTypeOf(s, top - 1);
                if (type < 0) island();
                castKind(c, top - 2, type, u8(x, 0) != 0);
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::Cast:
            case Op::CastOrNull: {  // u8 type: value [class] -> value (Cast: the VM's throw where it does not fit; CastOrNull: null)
                // `x as C` and `x as? C` (2026-12-04, Snippy's pyCallM1 put in place: `o as? PyObject` at each method call,
                // which left its loop's region each time round): of a class, as CHECK_TYPE's (fitst), or null written for
                // `as?` (castnul); of a built-in type but null alone, castk. A number in a register, anything else the VM's.
                const int top = s.top;
                const uint8_t type = u8(x, 0);
                const uint8_t t = type & kTypeMask;
                if (t != kTypeInstance) {
                    if (!isBuiltinTypeId(t) || t == kTypeNull) island();
                    castKind(c, top - 1, type, x.op == Op::CastOrNull);
                    c.fall(s);
                    return;
                }
                if ((s.kind(top - 2).bits & (kInt | kFloat | kByte | kBool)) != 0) island();
                const Value* const cv = knownValue(s, top - 1);
                const int64_t known = cv != nullptr && cv->isObjType(ObjType::Class) ? static_cast<int64_t>(reinterpret_cast<intptr_t>(cv->as.obj)) : 0;
                if (x.op == Op::Cast) {
                    LOp& l = c.op("fitst");
                    l.slot = c.objectSlot(top - 2);
                    l.slot2 = c.objectSlot(top - 1);
                    l.ki = type;
                    l.ret = known;
                    c.leaves(l);
                } else {
                    const int cls = c.objectSlot(top - 1);
                    ownSlot(c, top - 2);
                    LOp& l = c.op("castnul");
                    l.slot = top - 2;
                    l.slot2 = cls;
                    l.ki = type;
                    // (No interface: a value of no class not of it, as istyp.)
                    l.ret = known != 0 && !asClass(*cv)->isInterface ? known : 0;
                    l.exit = c.exitHere();  // (no miss, as istyp's)
                    c.write(top - 2, K{kMem});
                }
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::MakeType:
            case Op::CacheType:  // (CACHED_TYPE's first time, which native code never comes to)
                island();
            case Op::TryBegin:  // i32 its catch block
            case Op::TryEnd: {
                // In a loop's region (2026-12-03, toww's runFast: `try { op.isCurrent(...) } catch`, which left its loop
                // each time round): the VM's catch block pushed for the region's frame, and taken off, by the VM
                // (RegionShared::tryBegin, tryEnd), the VM's own where its top frame is not the region's. What is thrown
                // inside is thrown by the VM, which every way out leaves to (a call's callee too: it leaves); the catch
                // block is the VM's. A whole function's region too (2026-12-03, toww's executeOp, left at each): run as a call
                // native code makes, with no frame of its own, the try blocks it is inside noted in its context, pushed by the
                // VM where it leaves (VM::pushLeftFrames). Never put in place in another function's (no step the body's).
                if (x.op == Op::TryBegin) {
                    if (s.top < 0 || s.top > 0xFFFF) island();
                    LOp& l = c.op("trybeg");
                    l.slot = s.top;
                    l.ki = i32(x, 0);
                    c.leaves(l);
                } else {
                    c.leaves(c.op("tryend"));
                }
                c.fall(s);
                return;
            }
            case Op::Identical: {  // a b -> a === b
                // Two objects, or null (2026-12-03, toww's `prev.succ !== op`, which left its loop each time round): the
                // very same, or both null, in the flag (sameobj); a string, a value in its box or anything else the VM's.
                const int top = s.top;
                auto inSlot = [&](int slot) {
                    K k = s.kind(slot);
                    if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) slot = k.src, k = s.kind(slot);
                    return k.bits == kEntry || inMemory(k) ? slot : -1;
                };
                const int a = inSlot(top - 2), b = inSlot(top - 1);
                if (a < 0 || b < 0) island();
                LOp& l = c.op("sameobj");
                l.slot = a;
                l.slot2 = b;
                c.leaves(l);
                s.flag = -1;  // the flag register holds the answer, no slot's bool
                c.write(top - 2, K{kBool});
                s.top = top - 1;
                c.fall(s);
                return;
            }
            case Op::RGetIndexPropSS:
            case Op::RGetIndexPropSK: {  // u8 A, u8 B, u8 C, u8 T, u8 S, u16 cache, i32 slow
                // `items[i].x`: a byte, an int or a float field of an item of a list of a value
                // type's items, read where it is, of the class the frame's list has as the region
                // is made (the step checks it); anything else the VM's.
                const int a = u8(x, 0);
                const int list = c.objectSlot(u8(x, 1));
                const ObjClass* cls = nullptr;
                const ValueField* field = itemField(s, list, u16(x, 5), i32(x, 7), cls);
                if (field == nullptr) island();
                if (!byteOrFloat32(*field) && field->kind != ValueField::Int && field->kind != ValueField::Float) island();
                const bool isFloat = field->kind == ValueField::Float || float32Field(*field), isByte = field->kind == ValueField::Narrow && !isFloat;
                Reg index{};
                if (x.op == Op::RGetIndexPropSK) {
                    index = Reg{kScratchI, CI};
                    c.op("setik", {index}, {}, {index}).ki = c.intConstant(u8(x, 2));
                } else {
                    index = c.read(u8(x, 2), CI, true);
                }
                const Reg dst{a, isFloat ? CF : CI};
                LOp& l = c.op(fieldStep("idxp", *field), {dst, index}, {index}, {dst});
                l.slot = list;
                l.slot2 = field->offset;
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                c.leaves(l);
                c.write(a, K{static_cast<uint16_t>(isFloat ? kFloat : isByte ? kByte : kInt)});
                s.top = u8(x, 3);
                c.fall(s);
                return;
            }
            case Op::GetIndexOr: {  // map key default -> value
                // `grid[key, default = []]` (0.9.50277): the map's value for the key, or the default where it has none (mapgetor, as
                // mapgetv looks it up); anything but a map the VM's. Before, the VM's always: simulation's grouping loop, its call of
                // Entity.step the VM's at each item. WW_INDEX_OR_VM=1: as before.
                static const bool indexOrVm = std::getenv("WW_INDEX_OR_VM") != nullptr;
                const int top = s.top;
                const int map = c.objectSlot(top - 3);
                if (indexOrVm || top < 3 || !(frameMapOrSet(s, map) || frameMapOrSet(s, pushedLocal(c.i, map))) || tableKind(s, map, c.i) != ObjType::Map) island();
                const int keySlot = memorySlot(c, top - 2), orSlot = memorySlot(c, top - 1);
                const Fact* const given = factOf(s, top - 1);
                const bool listOr = given != nullptr && given->list;
                // (The slot as it was on the way out, where the VM does the instruction again: DUP2's copy of the map. writeMemory left it
                // out, and the VM met the list the last round left there; 2026-12-10, WW_NATIVE_LEAVE.)
                c.writeMemoryLater(top - 3);
                LOp& l = c.op("mapgetor");
                l.slot = map;
                l.slot2 = orSlot;
                l.ki = keySlot;
                l.ret = static_cast<int64_t>(ObjType::Map);
                const int64_t to = top - 3;
                std::memcpy(&l.kf, &to, 8);
                c.leaves(l);
                c.write(top - 3, K{kMem});
                if (listOr) noteFact(s, top - 3, [](Fact& f) { f.list = true; });
                s.top = top - 2;
                c.fall(s);
                return;
            }
            case Op::SetIndex: {  // list index value -> value
                const int top = s.top;
                const int list = c.objectSlot(top - 3);
                if (frameMapOrSet(s, list) || frameMapOrSet(s, pushedLocal(c.i, list))) {
                    // No list step on a map or a set (sets-maps-plan part 0); a map's key given a
                    // value (part 2, mapset), the key and the value in memory for the VM's way.
                    if (tableKind(s, list, c.i) != ObjType::Map) island();
                    const int keySlot = memorySlot(c, top - 2), valueSlot = memorySlot(c, top - 1);
                    LOp& l = c.op("mapset");
                    l.slot = list;
                    l.slot2 = valueSlot;
                    l.ki = keySlot;
                    l.ret = static_cast<int64_t>(ObjType::Map);
                    c.leaves(l);
                    move(c, top - 1, top - 3);
                    s.top = top - 2;
                    c.fall(s);
                    return;
                }
                // The in-place form's (`items[i] = f(items[i])`: DUP2 PLACE_INDEX, the call given the item's place, SWAP POP
                // SET_INDEX), where nothing below takes it: its result mostly made in the item already, a Ref to it (setsame:
                // nothing to write; anything else the VM's). 0.9.5235: std's __parallelReplace, bench/bounce_moved.ww's
                // replaceAll, its loop the VM's here. WW_SETSAME_OFF=1: the VM's.
                auto setSame = [&]() {
                    static const bool sameOff = std::getenv("WW_SETSAME_OFF") != nullptr;
                    if (sameOff || c.i < 2 || ins[static_cast<size_t>(c.i) - 1].op != Op::Pop || ins[static_cast<size_t>(c.i) - 2].op != Op::Swap) return false;
                    // (The index read from its slot, not a register: the DUP2's copy of a variable, in memory on the way in
                    // after the VM's call and an int on the other, met at the way out, which refused the region.)
                    const int indexSlot = memorySlot(c, top - 2);
                    const int valueSlot = memorySlot(c, top - 1);
                    LOp& l = c.op("setsame");
                    l.slot = list;
                    l.slot2 = valueSlot;
                    l.ki = indexSlot;
                    c.leaves(l);
                    move(c, top - 1, top - 3);
                    s.top = top - 2;
                    c.fall(s);
                    return true;
                };
                if (const ObjClass* const cls = itemsClass(s, list)) {
                    // An item of a list of a value type's items kept in the value itself (B3): the
                    // value's bytes, where the region holds a value of the type in memory (or a
                    // copy of a slot as it was entered: a parameter, read there).
                    const ValueLayout* const layout = cls->layout.load(std::memory_order_acquire);
                    if (cls->smallId == 0 || layout == nullptr || layout->size > 8) {
                        const bool popped = static_cast<size_t>(c.i) + 1 < ins.size() && ins[static_cast<size_t>(c.i) + 1].op == Op::Pop && !jumpedTo(c.i + 1);
                        // (What the region made or read itself, of the list's type: its bytes copied into the item, 0.9.50381; what a
                        // call gave, mostly made in the item already: setsame, as before.)
                        if (wideValuesVm() || layout == nullptr || !popped || itemMadeBefore(c.i) == false) {
                            if (setSame()) return;
                            island();
                        }
                        const int from = c.objectSlot(top - 1);
                        const Reg index = c.read(top - 2, CI, true);
                        LOp& l = c.op("setitem", {index}, {index});
                        l.slot = list;
                        l.slot2 = from;
                        l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                        l.ret = static_cast<int64_t>(layout->size);
                        c.leaves(l);
                        move(c, top - 1, top - 3);
                        s.top = top - 2;
                        c.fall(s);
                        return;
                    }
                    const int valueSlot = c.objectSlot(top - 1);
                    const Reg index = c.read(top - 2, CI, true);
                    LOp& l = c.op("setsm", {index}, {index});
                    l.slot = list;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(cls->smallId) << 32) | (static_cast<uint64_t>(layout->size) << 24) |
                                                   static_cast<uint64_t>(valueSlot));
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                    c.leaves(l);
                    move(c, top - 1, top - 3);
                    s.top = top - 2;
                    c.fall(s);
                    return;
                }
                // (Or one the region knows the slot holds, 0.9.50371: Frostfang's `pressedNow[i] = presses[i] > 0`, a field's list, a miss each time.)
                if (c.r.frameBools(list) || knownBools(s, list)) {
                    // A List<bool>'s item set from the flag register (2026-11-15), the value made
                    // a bool there (as it is, or read from its slot, checked to be one).
                    const Reg index = c.read(top - 2, CI, true);
                    c.flagOf(top - 1);
                    LOp& l = c.op("setbool", {index}, {index});
                    l.slot = list;
                    c.leaves(l);
                    c.write(top - 3, K{kBool});
                    s.top = top - 2;
                    c.fall(s);
                    return;
                }
                if (const Fact* nf = factOf(s, top - 1); nf != nullptr && nf->isNull) {
                    // null into a list of ints, floats or bools that may hold null, as the frame's
                    // is (2026-11-16: `ints[i] = null`): the item's bit set (setnullat).
                    int root = list;
                    if (const K lk = s.kind(list); (lk.bits & ~kCopies) == 0 && lk.src >= 0) root = lk.src;
                    if (static const bool traceIdxv = std::getenv("WW_TRACE_IDXV") != nullptr; traceIdxv)
                        std::fprintf(stderr, "setnull %s at %u: value %d bits %x nullable %d values %d\n", f.name.c_str(), x.at, top - 1,
                                     static_cast<unsigned>(s.kind(top - 1).bits), frameNullable(root) ? 1 : 0, frameValues(root) ? 1 : 0);
                    if (!frameNullable(root)) island();
                    const Reg index = c.read(top - 2, CI, true);
                    LOp& l = c.op("setnullat", {index}, {index});
                    l.slot = list;
                    c.leaves(l);
                    move(c, top - 1, top - 3);
                    s.top = top - 2;
                    c.fall(s);
                    return;
                }
                const Reg index = c.read(top - 2, CI, true);
                const K v = s.kind(top - 1);
                if (static const bool traceIdxv = std::getenv("WW_TRACE_IDXV") != nullptr; traceIdxv)
                    std::fprintf(stderr, "seti %s at %u: value %d bits %x src %d lowering %d\n", f.name.c_str(), x.at, top - 1, static_cast<unsigned>(v.bits), v.src, c.lowering ? 1 : 0);
                // (A whole number read from a list, an int or a byte, goes as an int: into bytes
                // where it is from 0 to 255, into a list of ints as the int it is; so does an int on
                // one way and such a number on another, 2026-11-15: union-find's root, the pixel
                // itself or a parent read from the list.)
                const bool whole = v.bits == kInt || v.bits == kWhole || v.bits == (kInt | kWhole);
                const char* stem = (v.bits == kFloat || v.bits == kCopyF) ? "setf" : whole ? "setwi" : v.bits == kByte ? "setwb" : nullptr;
                Reg value{top - 1, stem != nullptr && stem[3] == 'f' ? CF : CI};
                K result = v;
                if (stem == nullptr) {
                    // A value the region did not make (a variable pushed): what the list holds in
                    // the call the region is made in says what it is taken to be, checked in memory.
                    int root = list;
                    if (const K lk = s.kind(list); (lk.bits & ~kCopies) == 0 && lk.src >= 0) root = lk.src;
                    const int cls = frameClass(root);
                    const K vk = s.kind(top - 1);
                    // (Into a list kept as values, as the frame's or one the region read held it, anything, written whole as the
                    // VM's listSet does (setv; the step checks the list is its core's own, not frozen, not the section's, the item
                    // in range, the value no Ref), unless WW_SETV_OFF=1. 2026-12-07: bench/colors_classes.ww's `pixels[i] =
                    // pixels[i].blend(...)`, the VM's, its loop's region left there each round. Not a slot a field's list of ints or
                    // floats is read into anywhere in the loop: the analysis may have planned it typed, as idxv's note says.)
                    static const bool setvOff = std::getenv("WW_SETV_OFF") != nullptr;
                    if (cls < 0 && !setvOff && fieldLists.count(root) == 0 && fieldLists.count(list) == 0 &&
                        (frameValues(root) || valuesList(knownValue(s, list)) || valuesList(pushedGlobal(c.i, list)))) {
                        const int valueSlot = memorySlot(c, top - 1);
                        LOp& l = c.op("setv", {index}, {index});
                        l.slot = list;
                        l.slot2 = valueSlot;
                        c.leaves(l);
                        move(c, top - 1, top - 3);
                        s.top = top - 2;
                        c.fall(s);
                        return;
                    }
                    if (cls < 0 || !(vk.bits == kEntry || inMemory(vk) || ((vk.bits & ~kCopies) == 0 && vk.src >= 0))) {
                        if (cls < 0 && setSame()) return;
                        island();
                    }
                    value = c.number(top - 1, static_cast<Cls>(cls), cls == CI);
                    stem = cls == CF ? "setf" : "setwi";
                    result = K{static_cast<uint16_t>(cls == CF ? kFloat : kInt)};
                }
                LOp& l = c.op(stem, {value, index}, {value, index});
                l.slot = list;
                c.leaves(l);
                const Reg resultReg{top - 3, value.cls};
                if (!(resultReg == value)) c.op(value.cls == CF ? "movf" : "movi", {resultReg, value}, {value}, {resultReg});
                c.write(top - 3, value.cls == CF ? K{kFloat} : result);
                s.top = top - 2;
                c.fall(s);
                return;
            }
            case Op::SetGlobal: {  // u16 global: the global = the value on top, which stays there
                // An int, a float or a bool written to a global declared none, int, float, Number or bool (setg: on core 0,
                // the global holding one of the same kind, so defined and of a type that takes it; anything else the VM's),
                // unless WW_SETG_OFF=1. 2026-12-07: bench/points_classes.ww's top-level `sum += pts[i].x + pts[i].y` and
                // `walked += p.x - p.y`, their loops' regions left at each round's SET_GLOBAL.
                static const bool off = std::getenv("WW_SETG_OFF") != nullptr;
                const int k = u16(x, 0);
                if (off || seen == nullptr || static_cast<size_t>(k) >= seen->globalTypes.size() || s.top < 1) island();
                const uint8_t type = seen->globalTypes[static_cast<size_t>(k)] & kTypeMask;
                if (!(type == 0 || type == kTypeInt || type == kTypeFloat || type == kTypeNumber || type == kTypeBool)) island();
                const int valueSlot = memorySlot(c, s.top - 1);
                LOp& l = c.op("setg");
                l.slot = valueSlot;
                l.ki = k;
                c.leaves(l);
                c.fall(s);
                return;
            }
            case Op::Numeric: numeric(c); return;
            case Op::Null:
            case Op::True:
            case Op::False: {  // pushed, in memory
                c.writeMemory(s.top);
                c.op(x.op == Op::Null ? "setnull" : x.op == Op::True ? "settrue" : "setfalse").slot = s.top;
                if (x.op == Op::Null) s.kinds[s.top].fact = 0;  // null itself (joinFacts)
                s.top++;
                c.fall(s);
                return;
            }
            case Op::IterNextPair: {  // u16 slot, i32 target: a map's next key and value pushed, or to the target
                // `for ((k, v) in map)` by the map's table (2026-11-16, sets-maps-plan part 3,
                // iterpair); anything else (a list of pairs) the VM's.
                const int it = c.objectSlot(u16(x, 0));
                const int top = s.top;
                const Value* const held = knownValue(s, it);
                if (held == nullptr || sourceOf(*held) == nullptr || !sourceOf(*held)->isObjType(ObjType::Map)) island();
                const State none = s;
                c.writeMemory(top);
                c.writeMemory(top + 1);
                LOp& l = c.op("iterpair");
                l.slot = it;
                l.slot2 = top;
                l.ki = top + 1;
                c.go(static_cast<uint32_t>(i32(x, 2)), none, l);
                c.leaves(l);
                s.top = top + 2;
                c.fall(s);
                return;
            }
            case Op::IterNextRef:
            case Op::IterNext: {  // u16 slot, i32 target: the next item pushed, or to the target
                const int it = c.objectSlot(u16(x, 0));
                const int top = s.top;
                if (frameMapOrSet(s, it)) {
                    // No list step on a map or a set (sets-maps-plan part 0); a for over a set, or
                    // a map's keys, by its table (part 3, iterkey); over a map itself (its entries,
                    // made) the VM's.
                    const Value* const held = knownValue(s, it);
                    if (held == nullptr || sourceOf(*held) == nullptr || !sourceOf(*held)->isObjType(ObjType::Set)) island();
                    const State none = s;
                    c.writeMemory(top);
                    LOp& l = c.op("iterkey");
                    l.slot = it;
                    l.slot2 = top;
                    c.go(static_cast<uint32_t>(i32(x, 2)), none, l);
                    c.leaves(l);
                    // (Over a map's values, 0.9.50277: what the item likely is, one the map held as the region was made, a guess the
                    // steps on it check: simulation's `here.size` of `for here in grid.values`, a field read that missed, the list's size.)
                    static const bool sampleVm = std::getenv("WW_MAP_VALUES_VM") != nullptr;
                    if (seen != nullptr && !sampleVm)
                        if (auto v = seen->iteratedValue.find(held->as.obj); v != seen->iteratedValue.end()) noteFieldValue(s, top, v->second);
                    s.top = top + 1;
                    c.fall(s);
                    return;
                }
                if (x.op == Op::IterNextRef) {
                    // A list of a value type's items: each item where it is, a Ref (M9.5 B1). Any
                    // other list as IterNext, which the VM's IterNextRef is for it.
                    if (const ObjClass* const cls = iteratedClass(it, true)) {
                        const State none = s;
                        c.writeMemory(top);
                        LOp& l = c.op("iterref");
                        l.slot = it;
                        l.slot2 = top;
                        l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                        c.go(static_cast<uint32_t>(i32(x, 2)), none, l);
                        c.leaves(l);
                        noteValue(s, top, cls);
                        s.top = top + 1;
                        c.fall(s);
                        return;
                    }
                    if (iteratesItems(it)) island();
                }
                if (const ObjClass* const cls = x.op == Op::IterNext ? iteratedClass(it) : nullptr) {
                    // A list of a value type's items kept in the value itself (a Color), as the
                    // frame's iterator goes through as the region is made (M9.5 B1): each item a
                    // copy, in memory.
                    const State none = s;
                    c.writeMemory(top);
                    LOp& l = c.op("itersm");
                    l.slot = it;
                    l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(cls->smallId) << 32) | (static_cast<uint64_t>(top) << 8) |
                                                   cls->layout.load(std::memory_order_acquire)->size);
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                    c.go(static_cast<uint32_t>(i32(x, 2)), none, l);
                    c.leaves(l);
                    noteValue(s, top, cls);
                    s.top = top + 1;
                    c.fall(s);
                    return;
                }
                int cls = useClass(c.i, top, top + 1);
                if (cls < 0) cls = useClass(c.i, top, top + 1, 0, true);
                // (A range's numbers, 0.9.50321: ints whatever is done with them, iteri going through the range as the VM does. JadeProbe's
                // `for i in positions` of a parallelChunks piece, `i` given to `bytes.uint32(i)`, guessed as nothing and iterv chosen, which
                // knows lists alone: out at once each time it was gone into. WW_RANGE_ITEMS_VM=1: as before.)
                static const bool rangeItemsVm = std::getenv("WW_RANGE_ITEMS_VM") != nullptr;
                if (const Value* const iter = frameAt(it); !rangeItemsVm && iter != nullptr && iter->isObjType(ObjType::Iterator)) {
                    const Value* const source = sourceOf(*iter);
                    if (source != nullptr && source->isObjType(ObjType::Range)) cls = CI;
                }
                // A list the frame's iterator goes through whose items are no such numbers (2026-11-16: a
                // List<string> whose items are used as keys): read as values (iterv), not guessed.
                if (const Value* const iter = frameAt(it); cls >= 0 && iter != nullptr && iter->isObjType(ObjType::Iterator)) {
                    const NativeSeen::List* const source = listOf(sourceOf(*iter));
                    if (source != nullptr && source->store != (cls == CF ? ListStore::Floats : ListStore::Ints)) cls = -1;
                }
                // (An iterator the region made over a list its type says holds strings, 0.9.50297: no numbers guessed, each item a string
                // as far as the region tells, its own methods callable: strings' `for (word in t.split(" "))`, guessed ints, a miss each time.)
                const Fact* const itf = factOf(s, it);
                const bool textItems = itf != nullptr && itf->textItems && !stringMethodsVm();
                if (textItems) cls = -1;
                const State none = s;  // no more: nothing pushed
                LOp* l;
                if (cls >= 0) {
                    const Reg dst{top, static_cast<Cls>(cls)};
                    l = &c.op(cls == CF ? "iterf" : "iteri", {dst}, {}, {dst});
                    l->slot = it;
                    c.go(static_cast<uint32_t>(i32(x, 2)), none, *l);
                    c.leaves(*l);
                    c.write(top, K{static_cast<uint16_t>(cls == CF ? kFloat : kInt)});
                } else {
                    c.writeMemory(top);
                    l = &c.op("iterv");
                    l->slot = it;
                    l->slot2 = top;
                    c.go(static_cast<uint32_t>(i32(x, 2)), none, *l);
                    c.leaves(*l);
                    // (A list of strings' item, 0.9.50297: the first the list held as the region was made, what its items likely are, a
                    // guess the steps on it check: strings' `t.split(" ")` in `for (t in texts)`, a string's method called natively.)
                    if (!stringMethodsVm())
                        if (const Value* const iter = frameAt(it); iter != nullptr && iter->isObjType(ObjType::Iterator))
                            if (const NativeSeen::List* const source = listOf(sourceOf(*iter)); source != nullptr && source->first.isString())
                                noteFieldValue(s, top, source->first);
                    if (textItems) noteFact(s, top, [](Fact& f) { f.text = true; });
                }
                s.top = top + 1;
                c.fall(s);
                return;
            }
            case Op::RGetProp: {  // u8 A, u8 B, u8 T, u8 S, u16 cache, i32 slow
                const int a = u8(x, 0);
                const int obj = c.objectSlot(u8(x, 1));
                const int64_t cache = cacheAddress(u16(x, 4));
                // A char's code (0.9.50297: Snippy's lexer's `c.code >= 0x80`, c a string's char native code now reads itself): where the slot
                // holds a char as far as the region tells, in memory, as an int (callnat's text form 6); any other property of a char the
                // VM's (an island, no guess of a field that misses each time). WW_TEXT_OPS_VM=1: as before.
                if (!textOpsVm()) {
                    const Fact* const cf = factOf(s, obj);
                    const Value* const cv = textSeen(s, obj);
                    if ((cf != nullptr && cf->character) || (cv != nullptr && cv->isChar())) {
                        const ObjString* const named = slowName(i32(x, 6));
                        const K ck = s.kind(obj);
                        if (named == nullptr || named->utf8() != "code" || !(ck.bits == kEntry || inMemory(ck)) || a >= 256 || obj >= 256) island();
                        auto* const call = new native::NativeStaticCall;
                        call->textOp = 6;
                        call->receiver = obj;
                        call->result = a;
                        call->argc = 0;
                        call->constants = f.constants.data();
                        c.writeMemoryLater(a);
                        LOp& l = c.op("callnat");
                        l.slot = 0;
                        l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                        c.leaves(l);
                        c.write(a, K{kMem});
                        s.top = u8(x, 2);
                        c.fall(s);
                        return;
                    }
                }
                // A list's or bytes' size (a while loop's `i < items.size`), where the frame holds
                // one as the region is made: read from the object, which the step checks.
                if (sizeRead(s, obj, i32(x, 6), c.i, u16(x, 4))) {
                    const Reg dst{a, CI};
                    LOp& l = c.op("sizew", {dst}, {}, {dst});
                    c.write(a, K{static_cast<uint16_t>(kInt)});
                    l.slot = obj;
                    c.leaves(l);
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                if (tracedPlace(c.i)) {
                    const Fact* const kf = factOf(s, obj);
                    std::fprintf(stderr, "plan %s %u: object slot %d fact %s value %s kind %x\n", f.name.c_str(), x.at, obj, kf != nullptr ? "yes" : "no",
                                 kf != nullptr && kf->value != nullptr ? kf->value->name->utf8().c_str() : "-", static_cast<unsigned>(s.kind(obj).bits));
                }
                // A field of a value of a value type (M9.5 B1): a Small value or a Ref to an item,
                // of the type the region or the frame says, the field the cache saw.
                // (Or, where neither says, the value class whose shape the place's cache saw, 0.9.50277: shapeValueClass; valp* check it.)
                if (readStatic(c, s, obj, a, slowName(i32(x, 6)))) {
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                const ObjClass* vcls = valueClass(s, obj);
                if (vcls == nullptr && !shapeGuessVm())
                    if (const ObjClass* const k = shapeValueClass(u16(x, 4)); k != nullptr && plainField(k, u16(x, 4), i32(x, 6)) != nullptr) vcls = k;
                if (vcls == nullptr) vcls = frameValueClass(s, obj);
                if (vcls != nullptr) {
                    if (const ValueField* const field = plainField(vcls, u16(x, 4), i32(x, 6))) {
                        const bool isFloat = field->kind == ValueField::Float || float32Field(*field), isByte = field->kind == ValueField::Narrow && !isFloat;
                        const Reg dst{a, isFloat ? CF : CI};
                        LOp& l = c.op(fieldStep("valp", *field), {dst}, {}, {dst});
                        l.slot = obj;
                        l.slot2 = static_cast<int64_t>((static_cast<uint64_t>(vcls->smallId) << 32) | field->offset);
                        l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(vcls));
                        c.leaves(l);
                        c.write(a, K{static_cast<uint16_t>(isFloat ? kFloat : isByte ? kByte : kInt)});
                        s.top = u8(x, 2);
                        c.fall(s);
                        return;
                    }
                }
                // A property with a getter of its own, which the VM calls (2026-12-03: toww's `op.kind`, worked out on
                // first use): not a field a step could read, but a miss each time; where the place's cache never saw a
                // field and the VM called a getter there (2, kSeenGetter in vm.cpp), or the object's class, as the
                // region is made, has a getter of that name.
                // (The getter called in native code where the object's class, as the region is made, has it: planGetter.)
                auto getterCall = [&](const ObjClass* valueHeld = nullptr) {
                    // (Its classes: those the place met, up to four, the most often first (the VM notes them as a
                    // method call's), each's getter chained to the next's as a method call's (7.3); else the object's
                    // in the frame as the region is made.)
                    bool many = false;
                    const auto* met = callClassesSeen(u16(x, 4), many);
                    if (many || !planning(c.i)) {
                    } else if (valueHeld != nullptr) {
                        planGetter(s, x, c.i, valueHeld, slowName(i32(x, 6)));
                    } else if (met != nullptr && !met->empty()) {
                        for (const NativeSeen::CallClass& k : *met)
                            if (k.cls->hasAccessors) planGetter(s, x, c.i, k.cls, slowName(i32(x, 6)));
                    } else if (const Value* v = knownValue(s, obj); v != nullptr && v->isObjType(ObjType::Instance)) {
                        if (const ObjClass* k = asInstance(*v)->cls; k->hasAccessors) planGetter(s, x, c.i, k, slowName(i32(x, 6)));
                    }
                    if (auto chain = chains.find(c.i); chain != chains.end() && !chain->second.empty()) {
                        calls.at(c.i)->chained = true;
                        for (size_t k = 0; k + 1 < chain->second.size(); k++) chain->second[k]->chained = true;
                    }
                    afterCall(x, c.i);
                    island();
                };
                if (cacheSeen(u16(x, 4)) == 2) getterCall();
                // (A value's getter, `color.argb` of a Color kept in the value itself, 0.9.50371: no field a step could read, a miss each time,
                // and the region dropped after 256: its call. WW_VALUE_GETTERS_MISS=1: as before.)
                if (static const bool missed = std::getenv("WW_VALUE_GETTERS_MISS") != nullptr; !missed && cacheSeen(u16(x, 4)) == 0) {
                    const ObjClass* held = vcls != nullptr ? vcls : valueClass(s, obj);
                    if (held == nullptr && seen != nullptr && obj >= 0 && static_cast<size_t>(obj) < seen->frameSmall.size()) held = seen->frameSmall[static_cast<size_t>(obj)];
                    const ObjString* const wanted = slowName(i32(x, 6));
                    if (held != nullptr && wanted != nullptr && held->hasAccessors && held->getters.find(wanted) != nullptr) getterCall(held);
                }
                if (cacheSeen(u16(x, 4)) == 0)
                    if (const Value* v = knownValue(s, obj); v != nullptr && v->isObjType(ObjType::Instance))
                        if (const ObjClass* k = asInstance(*v)->cls; k->hasAccessors && k->getters.find(slowName(i32(x, 6))) != nullptr) getterCall();
                // A narrow field (a char, a byte, a storage width: G20), where the place's cache saw one (VM::narrowEntry, the top bit), read
                // as the VM's narrowRead reads it (getpn), in memory; a char noted so (0.9.50297: Snippy's lexer's `c == f.quote`, read as a
                // field of any kind, getpv, which takes no narrow field: a miss each time round). WW_NARROW_FIELDS_VM=1: as before.
                static const bool narrowVm = std::getenv("WW_NARROW_FIELDS_VM") != nullptr;
                if (const uint64_t nseen = cacheSeen(u16(x, 4)); !narrowVm && (nseen >> 63) != 0 && (nseen & 7) != 0) {
                    c.writeMemoryLater(a);
                    LOp& l = c.op("getpn");
                    l.slot = obj;
                    l.slot2 = a;
                    l.ki = cache;
                    c.leaves(l);
                    c.write(a, K{kMem});
                    if (static_cast<Narrow>(nseen & 7) == Narrow::Char) noteFact(s, a, [](Fact& f) { f.character = true; });
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                // A field of a value type kept inside the object (0.9.50381: `pos + vel * dt`, a miss each time before): a copy of it, as
                // the VM gives: each of its fields read, and a box made of them, mostly kept in registers by the second tier.
                if (const InsideField in = insideField(s, obj, u16(x, 4)); in.cls != nullptr && !c.copiedElsewhere(a)) {
                    c.writeMemoryLater(a);
                    std::vector<Reg> parts;
                    for (const ValueField& field : in.layout->fields) {
                        const Reg part = partOf(parts.size(), field);
                        LOp& l = c.op(fieldStep("inlp", field), {part}, {}, {part});
                        l.slot = obj;
                        l.slot2 = static_cast<int64_t>(in.at + field.offset);
                        l.ki = in.ki;
                        c.leaves(l);
                        parts.push_back(part);
                    }
                    boxOf(c, a, in.cls, in.layout, parts);
                    c.write(a, K{kMem});
                    noteValue(s, a, in.cls);
                    s.top = u8(x, 2);
                    c.fall(s);
                    return;
                }
                int cls = useClass(c.i, a, u8(x, 2));
                if (cls < 0) {
                    // What the place's cache saw, where the VM has read the field before (the
                    // regions are made as a loop starts the second time): a field kept as its
                    // payload alone says its kind; one kept as a value may hold anything, and is
                    // read as it is. A guess the step checks; and where the cache saw nothing,
                    // how the value is used next.
                    const uint64_t seen = cacheSeen(u16(x, 4));
                    if ((seen & 0x80) != 0 && (seen & 3) == static_cast<uint64_t>(ValueKind::Float)) cls = CF;
                    else if ((seen & 0x80) != 0 && (seen & 3) == static_cast<uint64_t>(ValueKind::Int)) cls = CI;
                    else if (seen == 0) cls = useClass(c.i, a, u8(x, 2), 0, true);
                }
                LOp* l;
                // The destination as it was on the step's way out, where the VM, doing the
                // instruction again, may read it as the object (`x = x.field`), its kind set once
                // the way out is noted.
                c.writeMemoryLater(a);
                K made{kMem};
                if (cls >= 0) {
                    const Reg dst{a, static_cast<Cls>(cls)};
                    l = &c.op(cls == CF ? "getpf" : "getpi", {dst}, {}, {dst});
                    made = K{static_cast<uint16_t>(cls == CF ? kFloat : kInt)};
                } else {
                    l = &c.op("getpv");
                    l->slot2 = a;
                    // A list read from a field: what it holds, for the items read from it.
                    const int held = fieldClass(s, obj, u16(x, 4), i32(x, 6));
                    if (held >= 0) {
                        auto [it, added] = fieldLists.emplace(a, held);
                        if (!added && it->second != held) it->second = -2;
                    }
                }
                l->slot = obj;
                l->ki = cache;
                l->field = slowName(i32(x, 6));
                l->ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(l->field));  // (a read of another layout found by name: fieldAt)
                // What the field was seen to hold, for the object's own facts, read before the
                // destination is written (it may be the object's slot).
                Value field;
                const bool seenField = cls < 0 && fieldValue(s, obj, u16(x, 4), i32(x, 6), field);
                c.leaves(*l);
                c.write(a, made);
                if (cls < 0) {
                    noteFact(s, a, [&](Fact& f) { f.from = c.i; });
                    if (seenField) {
                        if (field.kind == ValueKind::Obj) noteFieldValue(s, a, field);
                        if (const NativeSeen::List* const fl = listOf(field); fl != nullptr && fl->store == ListStore::Items && fl->itemClass != nullptr)
                            noteItems(s, a, fl->itemClass);
                    }
                }
                s.top = u8(x, 2);
                c.fall(s);
                return;
            }
            case Op::IterInit: {  // iterable -> iterator, in the top slot
                // `for (child in children)` over a list, a string or bytes (0.9.50277): the iterator made by native code (iterinit,
                // RegionShared::iterInit), anything else the VM's. Before, the VM's always: a function with such a loop could not go
                // from its start to its return without leaving (layout_values's Node.sizes and Node.total, each call in and out).
                // WW_ITER_INIT_VM=1: the VM's, as before.
                if (iterInitVm()) island();
                const int slot = s.top - 1;  // (the slot itself, a copy made there first: objectSlot would give the copy's source)
                const int from = c.objectSlot(slot);
                const Fact* const sf = factOf(s, slot);
                const Fact* const ff = factOf(s, from);
                bool textItems = (sf != nullptr && sf->textItems) || (ff != nullptr && ff->textItems);
                // (Or a list the region knows whose own type says strings, `for (t in texts)` of a List<string> global: the list can hold
                // nothing else.)
                if (const Value* const lv = textSeen(s, from); !textItems && lv != nullptr && lv->isObjType(ObjType::List)) {
                    const ObjTypeInfo* const lt = asList(*lv)->type;
                    textItems = lt != nullptr && lt->id == kTypeList && lt->args.size() == 1 && lt->args[0] != nullptr && lt->args[0]->id == kTypeString &&
                                !lt->args[0]->nullable;
                }
                c.writeMemory(slot);
                if (from != slot) {
                    LOp& copy = c.op("copyslot");
                    copy.slot = slot;
                    copy.slot2 = from;
                }
                LOp& l = c.op("iterinit");
                l.slot = slot;
                c.leaves(l);
                c.write(slot, K{kMem});
                if (textItems) noteFact(s, slot, [](Fact& f) { f.textItems = true; });  // (its items strings, 0.9.50297)
                c.fall(s);
                return;
            }
            case Op::TagCollection: {  // u16 cache, i32 past the code that makes the type: list -> list
                // On a list a call gave (`return v.frozen()`, the freeze-in-place plan; the compiler tags a call's list with the
                // type the checker worked out, where the call gave it none): the list already of the type the place's cache
                // keeps (made the first time, never freed), nothing to do, on at the target (tagsame); any other, and a map or
                // a set, the VM's. One not made yet, the VM's. (BUILD_LIST 0 before it: the two as one, mklistt, below.)
                // WW_TAG_SAME_VM=1: the VM's, as before.
                static const bool tagSameVm = std::getenv("WW_TAG_SAME_VM") != nullptr;
                if (tagSameVm || typedListsVm() || s.top < 1) island();
                const int cache = u16(x, 0);
                if (f.caches == nullptr || cache >= static_cast<int>(f.cacheCount)) island();
                const uint64_t kept = f.caches[static_cast<size_t>(cache)].load(std::memory_order_acquire);
                if (kept == 0) island();
                const int at = c.objectSlot(s.top - 1);
                LOp& l = c.op("tagsame");
                l.slot = at;
                l.ki = static_cast<int64_t>(kept);
                c.leaves(l);
                c.go(static_cast<uint32_t>(i32(x, 2)), s, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::BuildList: {  // u16 count: -> list
                // An empty list of a type (`List(n) { 0 }`, `val made : List<Row> = []`, 0.9.50277): BUILD_LIST 0 and the TAG_COLLECTION
                // after it as one, the list made with the type the place's cache keeps (made the first time, never freed), as
                // TAG_COLLECTION gives it, then on at its target, past the code that makes the type (mklistt,
                // RegionShared::makeList). One not made yet, any other list, the VM's. Before, the VM's always: Jade's
                // GridPane.Tracks.init, eight such lists, eight regions a call and not callable (WW_TYPED_LISTS_VM=1: as before).
                const size_t next = static_cast<size_t>(c.i) + 1;
                const int count = u16(x, 0);
                // (Or of a few items, 0.9.50277: `[e]` of simulation's `grid[key, default = []] += [e]`, each item in its own slot in memory,
                // mklistn, RegionShared::makeListOf. WW_LIST_ITEMS_VM=1: the VM's, as before.)
                static const bool itemsVm = std::getenv("WW_LIST_ITEMS_VM") != nullptr;
                // (Or of no type, no TAG_COLLECTION after it, 0.9.50297: strings' sorting's `var words = []`, a list of any; mklistn of its
                // items with no type, as BuildList makes it.)
                if (!typedListsVm() && !itemsVm && !textOpsVm() && count <= 8 && count <= s.top &&
                    (next >= c.r.ins.size() || c.r.ins[next].op != Op::TagCollection)) {
                    const int first = s.top - count;
                    for (int k = first; k < s.top; k++) inOwnSlot(c, k);
                    c.writeMemory(first);
                    LOp& l = c.op("mklistn");
                    l.slot = first;
                    l.slot2 = count;
                    l.ki = 0;
                    c.leaves(l);
                    c.write(first, K{kMem});
                    noteFact(s, first, [count](Fact& f) {
                        f.list = true;
                        f.ofValues = true;
                        f.textItems = count == 0;  // (no items yet: strings, till something else is added, 0.9.50297)
                    });
                    s.top = first + 1;
                    c.fall(s);
                    return;
                }
                if (typedListsVm() || (count != 0 && (itemsVm || count > 8 || count > s.top)) || next >= c.r.ins.size() || c.r.ins[next].op != Op::TagCollection) island();
                const Ins& tag = c.r.ins[next];
                const int cache = u16(tag, 0);
                if (f.caches == nullptr || cache >= static_cast<int>(f.cacheCount)) island();
                const uint64_t kept = f.caches[static_cast<size_t>(cache)].load(std::memory_order_acquire);
                if (kept == 0) island();
                const Value type = Value::object(reinterpret_cast<Obj*>(static_cast<uintptr_t>(kept)));
                if (!type.isObjType(ObjType::TypeInfo)) island();
                if (count != 0) {
                    const int first = s.top - count;
                    for (int k = first; k < s.top; k++) inOwnSlot(c, k);
                    c.writeMemory(first);
                    LOp& l = c.op("mklistn");
                    l.slot = first;
                    l.slot2 = count;
                    l.ki = static_cast<int64_t>(kept);
                    c.leaves(l);
                    c.write(first, K{kMem});
                    noteFact(s, first, [](Fact& f) { f.list = true; });
                    s.top = first + 1;
                    c.go(static_cast<uint32_t>(i32(tag, 2)), s, c.op("jump"));
                    c.out.fallsThrough = false;
                    return;
                }
                const int slot = s.top;
                c.writeMemory(slot);
                LOp& l = c.op("mklistt");
                l.slot = slot;
                l.ki = static_cast<int64_t>(kept);
                c.leaves(l);
                c.write(slot, K{kMem});
                noteFact(s, slot, [](Fact& f) { f.list = true; });
                s.top++;
                c.go(static_cast<uint32_t>(i32(tag, 2)), s, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::RGetPath: {  // u8 A, u8 B, u8 T, u8 S, u16 cache, u8 hops, u16 name x3, i32 slow
                // `e.insets.left` (0.9.50277): a field of a value kept inside an object (or a value where it is kept) read as the VM's quick way
                // reads it, by its place's cache (getpath, RegionShared::readPath); anything else the VM's. Before, the VM's always: GridPane.sizes
                // five of them, its whole region refused as too little done between them. WW_GET_PATH_VM=1: as before.
                if (getPathVm()) island();
                const int a = u8(x, 0);
                const int obj = c.objectSlot(u8(x, 1));
                c.writeMemoryLater(a);
                LOp& l = c.op("getpath");
                l.slot = obj;
                l.slot2 = a;
                l.ki = cacheAddress(u16(x, 4));
                c.leaves(l);
                c.write(a, K{kMem});
                s.top = u8(x, 2);
                c.fall(s);
                return;
            }
            case Op::RSetPropSS:
            case Op::RSetPropSK: {  // u8 A, u8 B, u8 C, u8 T, u8 S, u16 cache, i32 slow: B's field = C, and A
                const int a = u8(x, 0);
                const int obj = c.objectSlot(u8(x, 1));
                const int64_t cache = cacheAddress(u16(x, 5));
                Reg value{};
                K kind;
                // A field of a value of a value type written through a Ref (0.9.5234: `x += dx` in bench/particles.ww's
                // mutating Particle.step, `this` a Ref to its list's item, planned as an object's field and so leaving
                // here at every call): an int, a float or a byte field, not a val, given a value of just that kind,
                // written in place (setvp{i,f,b}: a list's item its core may change, or of the band lent to it in a
                // parallel section, or a frame's place), as the VM's writeValueField writes it; anything else the
                // VM's. (Opt-in at first: a short mutating method made native so (Particle.step) was entered from the VM at
                // each call where its caller was the VM's, which cost more than the VM's running it (10 million calls 0.83 s to
                // 0.89). Since 2026-12-07 such callers are native too, a loop with PLACE_LOCAL, a list's forEach and a parallel
                // stream's (__parallelEach), and the calls native code's: on, 0.84 s to 0.29. WW_SET_VALUE_FIELDS_VM=1: the VM's.)
                static const bool setValueFields = std::getenv("WW_SET_VALUE_FIELDS_VM") == nullptr;
                if (const ObjClass* const vcls = !setValueFields ? nullptr : valueClass(s, obj)) {
                    if (const Value* const held = frameAt(obj); held != nullptr && held->isSmall()) island();  // (a copy: the VM's)
                    const ObjString* const name = slowName(i32(x, 7), true);
                    const ValueLayout* const layout = vcls->layout.load(std::memory_order_acquire);
                    if (name == nullptr || layout == nullptr) island();
                    size_t k = 0;
                    while (k < layout->fields.size() && !(layout->fields[k].name != nullptr && layout->fields[k].name->utf8() == name->utf8())) k++;
                    if (k >= layout->fields.size() || k >= vcls->declared.size() || vcls->declared[k].isVal) island();
                    const ValueField& field = layout->fields[k];
                    if (!byteOrFloat32(field) && field.kind != ValueField::Int && field.kind != ValueField::Float) island();
                    const uint16_t want = field.kind == ValueField::Float || float32Field(field) ? kFloat : field.kind == ValueField::Narrow ? kByte : kInt;
                    if (x.op == Op::RSetPropSK) {
                        const Value& v = constant(u8(x, 2));
                        if (want == kFloat && v.isFloat()) {
                            value = Reg{kScratchF, CF};
                            c.op("setfk", {value}, {}, {value}).kf = v.as.d;
                        } else if (want == kInt && v.isInt()) {
                            value = Reg{kScratchI, CI};
                            c.op("setik", {value}, {}, {value}).ki = v.as.i;
                        } else {
                            island();
                        }
                    } else {
                        if ((s.kind(u8(x, 2)).bits & ~kEntry) != want) island();
                        value = c.read(u8(x, 2), want == kFloat ? CF : CI, true);
                    }
                    LOp& l = c.op(fieldStep("setvp", field), {value}, {value});
                    l.slot = obj;
                    l.slot2 = static_cast<int64_t>(field.offset);
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(vcls));
                    c.leaves(l);
                    const Reg result{a, value.cls};
                    if (!(result == value)) c.op(value.cls == CF ? "movf" : "movi", {result, value}, {value}, {result});
                    c.write(a, K{want});
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                if (x.op == Op::RSetPropSK) {
                    const Value& v = constant(u8(x, 2));
                    if (v.isFloat()) {
                        value = Reg{kScratchF, CF};
                        c.op("setfk", {value}, {}, {value}).kf = v.as.d;
                        kind = K{kFloat};
                    } else if (v.isInt()) {
                        value = Reg{kScratchI, CI};
                        c.op("setik", {value}, {}, {value}).ki = v.as.i;
                        kind = constantInt(v.as.i);
                    } else {
                        island();
                    }
                } else {
                    // A field the VM writes the slow way each time (3, kSeenSlowWrite in vm.cpp: one of a class's type,
                    // 2026-12-03, toww's `prevOp = op`), or a narrow one (G20: an enum's entry kept as its ordinal, a
                    // narrow word, whose shape no step's check matches): the VM's.
                    const uint64_t seen = cacheSeen(u16(x, 5));
                    // A property with a setter (4, kSeenSetter in vm.cpp, 2026-12-04: toww's `flags.aux = ...`): the setter
                    // called in native code for each class the place met (planSetter), each chained to the next as a
                    // method call's (7.3); else the VM's.
                    static const bool traceSets = std::getenv("WW_TRACE_CALLS") != nullptr;
                    if (traceSets && seen != 0 && seen < 16) std::fprintf(stderr, "set at %s %u: cache %llu\n", f.name.c_str(), x.at, static_cast<unsigned long long>(seen));
                    // A value kept inside the object (an inline field of a value type, the cache's bit 2), given another of its type (0.9.50277:
                    // Component.sizes's `sizesCache = content.sizes()`, the VM's: its region left here at every call from native code once
                    // Label.sizes was native, and was dropped as a callee): copied in by the VM's own way (setinl, RegionShared::setInline), the
                    // value in memory; where the VM is to write it, its. WW_SET_INLINE_VM=1: the VM's, as before.
                    static const bool setInlineVm = std::getenv("WW_SET_INLINE_VM") != nullptr;
                    if (!setInlineVm && seen >= (uint64_t{1} << 32) && (seen >> 63) == 0 && (seen & 0x80) == 0 && (seen & 2) != 0) {
                        const int from = memorySlot(c, u8(x, 2));
                        if (from >= 0) {
                            // (A value of numbers the region knows the class of, 0.9.50381: its fields read, and each written into the
                            // object: nothing made where they are in registers. Not a parameter as it came, never in registers: layout_values'
                            // `bounds = area`, four fields read and four written where one step copies them, 4% slower.)
                            const bool asCame = from <= f.arity && s.kind(from).bits == kEntry;
                            if (const InsideField in = asCame ? InsideField{} : insideField(s, obj, u16(x, 5)); in.cls != nullptr && valueClass(s, from) == in.cls) {
                                std::vector<Reg> parts;
                                for (const ValueField& field : in.layout->fields) {
                                    const Reg part = partOf(parts.size(), field);
                                    LOp& l = c.op(fieldStep("valp", field), {part}, {}, {part});
                                    l.slot = from;
                                    l.slot2 = static_cast<int64_t>(field.offset);
                                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(in.cls));
                                    c.leaves(l);
                                    parts.push_back(part);
                                }
                                for (size_t k = 0; k < parts.size(); k++) {
                                    LOp& l = c.op(fieldStep("inls", in.layout->fields[k]), {parts[k]}, {parts[k]});
                                    l.slot = obj;
                                    l.slot2 = static_cast<int64_t>(in.at + in.layout->fields[k].offset);
                                    l.ki = in.ki;
                                    c.leaves(l);  // (only the first can: the others ask the same)
                                }
                            } else {
                                LOp& l = c.op("setinl");
                                l.slot = obj;
                                l.slot2 = from;
                                l.ki = cache;
                                c.leaves(l);
                            }
                            if (a != u8(x, 2)) copyInMemory(c, u8(x, 2), a);
                            s.top = u8(x, 3);
                            c.fall(s);
                            return;
                        }
                    }
                    if (seen == 4) {
                        bool many = false;
                        const auto* met = callClassesSeen(u16(x, 5), many);
                        if (traceSets) std::fprintf(stderr, "setter place at %s %u: many %d classes %zu\n", f.name.c_str(), x.at, many ? 1 : 0, met != nullptr ? met->size() : 0);
                        if (!many && planning(c.i) && met != nullptr)
                            for (const NativeSeen::CallClass& k : *met)
                                if (k.cls->hasAccessors) planSetter(s, x, c.i, k.cls, slowName(i32(x, 7), true));
                        if (auto chain = chains.find(c.i); chain != chains.end() && !chain->second.empty()) {
                            calls.at(c.i)->chained = true;
                            for (size_t k = 0; k + 1 < chain->second.size(); k++) chain->second[k]->chained = true;
                        }
                        if (!topsAfterCalls.count(c.i + 1)) topsAfterCalls[c.i + 1] = u8(x, 3);
                        island();
                    }
                    // One of a class's type in the object the region saw (2026-12-03, toww's `prevOp = op`), in a slot of
                    // its own, its class known, no setter: written whole (setpc) where the value is null (as the type
                    // allows) or an object of that class or a child of it (steps.cpp), the object of the layout seen; else the VM's.
                    if (seen == 3) {
                        const Value* const known = valueSeen(s, obj);
                        const ObjString* const name = slowName(i32(x, 7), true);
                        int from = u8(x, 2);
                        K vk = s.kind(from);
                        if ((vk.bits & kCopies) != 0 && (vk.bits & ~kCopies) == 0 && vk.src >= 0) from = vk.src, vk = s.kind(from);
                        const Fact* const valueFact = factOf(s, u8(x, 2));
                        if (known == nullptr || name == nullptr || !known->isObjType(ObjType::Instance) || !(vk.bits == kEntry || inMemory(vk)) ||
                            (valueFact != nullptr && (valueFact->made != nullptr || valueFact->value != nullptr)))
                            island();
                        const ObjInstance* const object = asInstance(*known);
                        const ObjClass* const cls = object->cls;
                        if (cls->hasAccessors && cls->setters.find(const_cast<ObjString*>(name)) != nullptr) island();
                        const Value* const index = cls->declaredIndex.find(const_cast<ObjString*>(name));
                        auto found = this->seen->instances.find(known->as.obj);
                        if (index == nullptr || found == this->seen->instances.end()) island();
                        const FieldDecl& decl = cls->declared[static_cast<size_t>(index->as.i)];
                        const ObjClass* const type = std::atomic_ref<ObjClass* const>(decl.typeClass).load(std::memory_order_acquire);
                        const NativeSeen::Instance& inst = found->second;
                        const uint64_t offset = inst.slotsStart + static_cast<uint64_t>(decl.slot) * sizeof(Value);
                        if (decl.payload != FieldDecl::NoPayload || decl.slot < 0 || decl.inlineOffset >= 0 || decl.isVal ||
                            (decl.type & kTypeMask) != kTypeInstance || type == nullptr || type->isInterface || offset + sizeof(Value) > 0xFFFF ||
                            offset + sizeof(Value) > inst.bytes.size())
                            island();
                        LOp& l = c.op("setpc");
                        l.slot = obj;
                        l.slot2 = from;
                        l.ki = static_cast<int64_t>(static_cast<uint64_t>(inst.shape) << 32 | offset << 16);
                        l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(type)) | ((decl.type & kTypeNullable) != 0 ? 1 : 0);
                        c.leaves(l);
                        if (a != u8(x, 2)) copyInMemory(c, u8(x, 2), a);
                        s.top = u8(x, 3);
                        c.fall(s);
                        return;
                    }
                    if ((seen >> 63) != 0) island();
                    // A field kept as a value with no type, no other bit in the cache's word (2026-12-03, `h.mode = m`,
                    // an enum's entry), given a value the region holds in memory, not an object it made itself nor a
                    // value of a value type: written whole (setpv), as the VM's quick way writes one.
                    // (Or a field typed Number, the value an int or a float, checked by the step: 0.9.50277, Component.sizes's `sizesScale = scale`,
                    // the VM's, where its region left at every call from native code. WW_NUMBER_FIELDS_VM=1: the VM's, as before.)
                    static const bool numberFieldsVm = std::getenv("WW_NUMBER_FIELDS_VM") != nullptr;
                    const bool numberField = !numberFieldsVm && (seen & 0xFFFE) == (uint64_t{kTypeNumber} << 8) && seen >= (uint64_t{1} << 32);
                    if (seen != 0 && ((seen & 0xFFFF) == 0 || numberField)) {
                        const Fact* const known = factOf(s, u8(x, 2));
                        int from = u8(x, 2);
                        K vk = s.kind(from);
                        if ((vk.bits & kCopies) != 0 && (vk.bits & ~kCopies) == 0 && vk.src >= 0) from = vk.src, vk = s.kind(from);
                        if ((vk.bits == kEntry || inMemory(vk)) && (known == nullptr || (known->made == nullptr && known->value == nullptr))) {
                            LOp& l = c.op("setpv");
                            l.slot = obj;
                            l.slot2 = from;
                            l.ki = cache;
                            l.field = slowName(i32(x, 7), true);
                            l.ret = (numberField ? 1 : 0) | writtenName(l.field);
                            c.leaves(l);
                            if (a != u8(x, 2)) copyInMemory(c, u8(x, 2), a);
                            s.top = u8(x, 3);
                            c.fall(s);
                            return;
                        }
                    }
                    // (A val with no type while it has no value yet, as the VM's quick way writes one, or a field typed a list, a map, bytes
                    // or a range, a val too while it has no value, which the VM writes the slow way each time, checking its value's type as
                    // matchesType does: setpv's third way (ww_ret 2), 0.9.50277. Jade's GridPane.Tracks' eight `val colPref = List(nc) { 0 }`,
                    // each the VM's, so that Tracks.init left eight times a call. WW_TYPED_FIELDS_VM=1: the VM's, as before.)
                    static const bool typedFieldsVm = std::getenv("WW_TYPED_FIELDS_VM") != nullptr;
                    const uint8_t fieldType = static_cast<uint8_t>((seen >> 8) & 0xFF);
                    const int fieldObjType = (fieldType & kTypeMask) == kTypeList    ? static_cast<int>(ObjType::List)
                                             : (fieldType & kTypeMask) == kTypeMap   ? static_cast<int>(ObjType::Map)
                                             : (fieldType & kTypeMask) == kTypeBytes ? static_cast<int>(ObjType::Bytes)
                                             : (fieldType & kTypeMask) == kTypeRange ? static_cast<int>(ObjType::Range)
                                             : fieldType == 0 && (seen & 1) != 0     ? 0xFF  // (any value: an untyped val)
                                                                                      : -1;
                    if (!typedFieldsVm && seen >= (uint64_t{1} << 32) && (seen >> 63) == 0 && (seen & 0xFE) == 0 && fieldObjType >= 0) {
                        const Fact* const known = factOf(s, u8(x, 2));
                        int from = u8(x, 2);
                        K vk = s.kind(from);
                        if ((vk.bits & kCopies) != 0 && (vk.bits & ~kCopies) == 0 && vk.src >= 0) from = vk.src, vk = s.kind(from);
                        if ((vk.bits == kEntry || inMemory(vk)) && (known == nullptr || (known->made == nullptr && known->value == nullptr))) {
                            LOp& l = c.op("setpv");
                            l.slot = obj;
                            l.slot2 = from;
                            l.ki = cache;
                            l.ret = static_cast<int64_t>(2 | (seen & 0xFFFF) << 8 | static_cast<uint64_t>(fieldObjType) << 24 |
                                                         ((fieldType & kTypeNullable) != 0 ? uint64_t{1} << 32 : 0));
                            l.field = slowName(i32(x, 7), true);
                            c.leaves(l);
                            if (a != u8(x, 2)) copyInMemory(c, u8(x, 2), a);
                            s.top = u8(x, 3);
                            c.fall(s);
                            return;
                        }
                    }
                    // A bool field (2026-12-03, toww's `jumped = false` in executeOp): its payload alone (kind 1, a
                    // bool's) or a value typed bool, as the cache's word says, given a value the region holds in
                    // memory, written as the VM's quick way writes it (setpb, its kind checked); as an int it missed
                    // each time.
                    if (seen != 0 && ((seen & 0x80) != 0 ? (seen & 3) == static_cast<uint64_t>(ValueKind::Bool)
                                                         : (seen & 3) == 0 && ((seen >> 8) & 0xFF) == kTypeBool)) {
                        int from = u8(x, 2);
                        K vk = s.kind(from);
                        if ((vk.bits & kCopies) != 0 && (vk.bits & ~kCopies) == 0 && vk.src >= 0) from = vk.src, vk = s.kind(from);
                        if (!(vk.bits == kEntry || inMemory(vk))) island();
                        LOp& l = c.op("setpb");
                        l.slot = obj;
                        l.slot2 = from;
                        l.ki = cache;
                        l.field = slowName(i32(x, 7), true);
                        l.ret = writtenName(l.field);
                        c.leaves(l);
                        if (a != u8(x, 2)) copyInMemory(c, u8(x, 2), a);
                        s.top = u8(x, 3);
                        c.fall(s);
                        return;
                    }
                    // A value the region knows is no number (an object it made, `h.last = P(i, j)`; null; one
                    // of a class): the VM's (as an int, checked, it missed each round, 2026-12-02).
                    if (const Fact* f = factOf(s, u8(x, 2));
                        f != nullptr && (f->made != nullptr || f->isNull || f->value != nullptr || f->items != nullptr ||
                                         (f->hasObject && !f->object.isInt() && !f->object.isFloat())))
                        island();
                    // As the VM's quick way: an int or a float (as entered, checked as the region is);
                    // one the region has not typed (a parameter of an inline body, copied) as the
                    // typed instructions or the frame say, checked.
                    const uint16_t w = static_cast<uint16_t>(s.kind(u8(x, 2)).bits & ~kEntry);
                    if (w == kFloat || w == kInt) {
                        kind = K{w};
                        value = Reg{u8(x, 2), w == kFloat ? CF : CI};
                    } else {
                        const Cls cls = c.guess(u8(x, 2));
                        value = c.read(u8(x, 2), cls, true);
                        kind = K{cls == CF ? kFloat : kInt};
                    }
                }
                LOp& l = c.op(value.cls == CF ? "setpf" : "setpi", {value}, {value});
                l.slot = obj;
                l.ki = cache;
                l.field = slowName(i32(x, 7), true);
                l.ret = writtenName(l.field);
                c.leaves(l);
                const Reg result{a, value.cls};
                if (!(result == value)) c.op(value.cls == CF ? "movf" : "movi", {result, value}, {value}, {result});
                c.write(a, kind);
                s.top = u8(x, 3);
                c.fall(s);
                return;
            }
            case Op::RNeg: {  // u8 A, u8 B, u8 T, u8 S, i32 slow
                const int a = u8(x, 0);
                // (Of a slot known only as entered: the kind what it makes is read as next, where that is told, 0.9.50382.)
                const uint16_t held = s.kind(u8(x, 1)).bits;
                const int used = !mixedHintsVm() && (held == kEntry || inMemory(s.kind(u8(x, 1)))) ? useClass(c.i, a, u8(x, 2)) : -1;
                const Cls cls = used >= 0 ? static_cast<Cls>(used) : c.guess(u8(x, 1));
                const Reg b = c.read(u8(x, 1), cls, true), dst{a, cls};
                LOp& l = c.op(cls == CF ? "negf" : "negi", {dst, b}, {b}, {dst});
                if (cls == CI) c.leaves(l);
                c.write(a, K{cls == CF ? kFloat : kInt});
                s.top = u8(x, 2);
                c.fall(s);
                return;
            }
            case Op::RShlSK:
            case Op::RShrSK:
            case Op::RBitAndSS:
            case Op::RBitAndSK:
            case Op::RBitOrSS:
            case Op::RBitOrSK:
            case Op::RShlSS:
            case Op::RShrSS:
            case Op::RBitXorSS:
            case Op::RBitXorSK:
            case Op::RUshrSK:
            case Op::RUshrSS:
            case Op::RAddWrapSS:
            case Op::RAddWrapSK:
            case Op::RSubWrapSS:
            case Op::RSubWrapSK:
            case Op::RMulWrapSS:
            case Op::RMulWrapSK: bitwise(c); return;
            case Op::Invoke:
            case Op::InvokeOwn: {  // u16 name, u8 argc: the receiver and arguments the top's (2026-12-04: a call R_INVOKE does not hold)
                // A class's static that is C++ native code may call, as R_INVOKE's (0.9.50371: Frostfang's `__frostfang.marksDraw(...)` of 13,
                // Jade's `__jade.target(...)` of 8): its arguments where they are, each in its own slot. WW_STACK_NATIVES_VM=1: the VM's.
                static const bool stackNativesVm = std::getenv("WW_STACK_NATIVES_VM") != nullptr;
                if (const int many = u8(x, 2), at = s.top - many - 1; !stackNativesVm && !nativeStaticsVm() && x.op == Op::Invoke && at >= 0 && s.top <= 256 &&
                                                                     constant(u16(x, 0)).isObjType(ObjType::String)) {
                    const int receiver = c.objectSlot(at);
                    const Value* const seenThere = valueSeen(s, receiver);
                    const Value* const member =
                        seenThere != nullptr && seenThere->isObjType(ObjType::Class) ? asClass(*seenThere)->findStatic(asString(constant(u16(x, 0)))) : nullptr;
                    if (member != nullptr && member->isObjType(ObjType::Native) && (asNative(*member)->leaf || asNative(*member)->leafPlain)) {
                        for (int k = 0; k <= many; k++) inOwnSlot(c, at + k);
                        auto* const call = new native::NativeStaticCall;
                        call->cls = seenThere->as.obj;
                        call->name = asString(constant(u16(x, 0)));
                        call->receiver = at;
                        call->result = at;
                        call->argc = many;
                        call->stack = true;
                        call->constants = f.constants.data();
                        c.writeMemoryLater(at);
                        LOp& l = c.op("callnat");
                        l.slot = 0;
                        l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                        c.leaves(l);
                        c.write(at, K{kMem});
                        s.top = at + 1;
                        c.fall(s);
                        return;
                    }
                }
                CallOps ops;
                if (stackCall(s, x, ops)) {
                    planInvoke(s, ops, x, c.i, constant(u16(x, 0)));  // (a method the SSA tier may call itself: part 6)
                    if (!topsAfterCalls.count(c.i + 1)) topsAfterCalls[c.i + 1] = ops.t;
                }
                island();
            }
            case Op::Call: {  // u8 argc: the callee and arguments the top's (2026-12-04: a call R_CALL does not hold, toww's performArith)
                CallOps ops;
                // An object of a class made as RCall makes one (2026-12-07: bench/bounce_classes.ww's `Ball(...)` of five
                // arguments, more than R_CALL holds, left for the VM at each of 200,000 rounds), into the callee's slot,
                // the top after it; WW_STACK_OBJECTS_VM=1, the VM's as before.
                static const bool stackObjectsVm = std::getenv("WW_STACK_OBJECTS_VM") != nullptr;
                if (!stackObjectsVm && stackCall(s, x, ops)) {
                    const int callee = c.objectSlot(ops.f);
                    bool later = false;
                    if (const native::ObjectPlan* const plan = objectMade(s, callee, ops.argc, c.i, later)) {
                        makeObject(c, plan, ops.f, callee, [&](int k) { return std::pair<int, bool>(ops.x[k], false); });
                        s.top = ops.f + 1;
                        c.fall(s);
                        return;
                    }
                    if (later && planning(c.i)) {
                        likelyCalls.insert(c.i);
                        topsAfterCalls[c.i + 1] = ops.t;
                        island();
                    }
                    // A value of a value type kept in a box (or a variable's place), made as RCall's makeValue makes one
                    // (bench/bounce_moved.ww's `return Ball(nx, ny, ndx, ndy, radius)`, five floats, which, once a
                    // parallel stream's band was read in native code, left Ball.moved at each call).
                    int place = -1;
                    if (const ObjClass* const boxed = boxedValue(s, callee, ops.argc, c.i, place)) {
                        makeValue(c, boxed, place, ops.f, callee, ops.argc, [&](int k) { return std::pair<int, bool>(ops.x[k], false); });
                        s.top = ops.f + 1;
                        c.fall(s);
                        return;
                    }
                }
                if (stackCall(s, x, ops)) {
                    if (planning(c.i))
                        if (const Value* v = valueSeen(s, ops.f); v != nullptr && v->isObjType(ObjType::Closure)) {
                            const Fact* const known = factOf(s, ops.f);
                            plannedByProto = known == nullptr || !known->hasObject || known->captured;
                            planFor(s, ops, x, c.i, asClosure(*v), nullptr);
                            plannedByProto = false;
                        }
                    if (!topsAfterCalls.count(c.i + 1)) topsAfterCalls[c.i + 1] = ops.t;
                }
                island();
            }
            case Op::Range: {  // u8 flags: start, end -> range
                // `t[4..<9]` (0.9.50297, strings' build): a RANGE right before an R_GET_INDEX_SS that takes it as the index of a string, as
                // far as the region tells: the part made as the VM's RANGE makes a slice (callnat's text forms 3 and 4: two ints inside
                // the string), the range never made, on past the index. Anything else there as it runs, the VM's RANGE again, and its
                // index. Any other RANGE (a step, a list's index, a loop's), the VM's. WW_TEXT_OPS_VM=1: the VM's.
                const int flags = u8(x, 0);
                const size_t next = static_cast<size_t>(c.i) + 1;
                if (textOpsVm() || (flags & 6) != 0 || s.top < 2 || next + 1 >= ins.size() || ins[next].op != Op::RGetIndexSS ||
                    u8(ins[next], 2) != s.top - 2)
                    island();
                const Ins& index = ins[next];
                const int text = c.objectSlot(u8(index, 1));
                const Value* const v = textSeen(s, text);
                const Fact* const vf = factOf(s, text);
                const K tk = s.kind(text);
                if (!((v != nullptr && v->isString()) || (vf != nullptr && vf->text)) || !(tk.bits == kEntry || inMemory(tk)) || text >= 256 ||
                    u8(index, 0) >= 256)
                    island();
                const int from = memorySlot(c, s.top - 2), to = memorySlot(c, s.top - 1);
                if (from < 0 || from >= 256 || to < 0 || to >= 256) island();
                auto* const call = new native::NativeStaticCall;
                call->textOp = (flags & 1) != 0 ? 4 : 3;
                call->receiver = text;
                call->result = u8(index, 0);
                call->argc = 2;
                call->x[0] = static_cast<uint8_t>(from);
                call->x[1] = static_cast<uint8_t>(to);
                call->constants = f.constants.data();
                c.writeMemoryLater(u8(index, 0));
                LOp& l = c.op("callnat");
                l.slot = 0;
                l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                c.leaves(l);
                c.write(u8(index, 0), K{kMem});
                noteFact(s, u8(index, 0), [](Fact& f) { f.text = true; });
                s.top = u8(index, 3);
                c.go(ins[next + 1].at, s, c.op("jump"));
                c.out.fallsThrough = false;
                return;
            }
            case Op::BuildString: {  // u16 count: parts -> string
                // `"${t}:${r}:${joined.size}"` (0.9.50297, strings' build): the parts joined as the VM's BUILD_STRING joins them (callnat's
                // text form 2), each in memory, at most eight; a part that is an object but a string as it runs, the VM's (its toString
                // is WinterWolf code). WW_TEXT_OPS_VM=1: the VM's.
                const int count = u16(x, 0);
                if (textOpsVm() || count < 1 || count > native::kNativeCallArgs || s.top < count || s.top - count >= 256) island();
                auto* const call = new native::NativeStaticCall;
                call->textOp = 2;
                call->result = s.top - count;
                call->argc = count;
                call->constants = f.constants.data();
                for (int k = 0; k < count; k++) {
                    const int at = memorySlot(c, s.top - count + k);
                    if (at < 0 || at >= 256) {
                        delete call;
                        island();
                    }
                    call->x[k] = static_cast<uint8_t>(at);
                }
                c.writeMemoryLater(s.top - count);
                LOp& l = c.op("callnat");
                l.slot = 0;
                l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(call));
                c.leaves(l);
                s.top = s.top - count + 1;
                c.write(s.top - 1, K{kMem});
                noteFact(s, s.top - 1, [](Fact& f) { f.text = true; });
                c.fall(s);
                return;
            }
            default: island();
        }
    }

    // A value whose kind the region does not know (an object, say), moved as memory holds it:
    // copied whole, slot to slot, the copy then held in memory as its source is.
    static void copyInMemory(Ctx& c, int from, int to) {
        if (from == to) return;
        // What it copies, as entered: the slot itself, or the one it was copied from.
        const K fk = c.s.kind(from);
        const int16_t root = fk.bits == kEntry ? static_cast<int16_t>(from) : inMemory(fk) && fk.src >= 0 ? fk.src : static_cast<int16_t>(-1);
        c.writeMemory(to);
        LOp& l = c.op("copyslot");
        l.slot = to;
        l.slot2 = from;
        c.write(to, K{kMem, root});
    }

    // A move of a slot, or its push: what it holds goes with it, and what the region knows of it
    // (a Fact).
    void move(Ctx& c, int from, int to) {
        const Fact* known = factOf(c.s, from);
        int16_t fact = known != nullptr ? static_cast<int16_t>(known - facts.data()) : static_cast<int16_t>(-1);
        // A value of a value type as entered, as the frame has it: the copy known as one too (its
        // own slot may hold another variable where the frame was read: a whole function's region
        // is made at a return, 2026-11-15). A guess the steps check.
        if (fact < 0 && (c.s.kind(from).bits == kEntry || inMemory(c.s.kind(from))))
            if (const ObjClass* const cls = valueClass(c.s, from)) {
                Fact v;
                v.value = cls;
                fact = intern(v);
            }
        moveSlot(c, from, to);
        if (fact >= 0) c.s.kinds[to].fact = fact;
    }
    void moveSlot(Ctx& c, int from, int to) {
        const K k = c.s.kind(from);
        if (inMemory(k)) {
            // Written in memory: a copy, read there; or, read next as a number, loaded and checked.
            int cls = useClass(c.i, to, to >= c.s.top ? to + 1 : c.s.top);
            if (cls < 0) {
                // Pushed for the SET_INDEX right after to set (`cells.cells[i] = color` in a body
                // put in place, its argument pushed): a copy of the slot, read there, and made in
                // fact only where the region leaves while it stands, as a slot as entered is.
                if (to >= c.s.top && c.i + 1 < static_cast<int>(ins.size()) && ins[static_cast<size_t>(c.i + 1)].op == Op::SetIndex) {
                    c.write(to, K{kCopy, static_cast<int16_t>(from)});
                    return;
                }
                return copyInMemory(c, from, to);
            }
            const Reg src = c.number(from, static_cast<Cls>(cls), cls == CI), dst{to, static_cast<Cls>(cls)};
            if (!(src == dst)) c.op(cls == CF ? "movf" : "movi", {dst, src}, {src}, {dst});
            c.write(to, K{static_cast<uint16_t>(cls == CF ? kFloat : kInt)});
            return;
        }
        if (k.bits == kEntry) {
            // As entered: a copy, read where it is, its payload in a register where it is read
            // next as a number.
            // An int or a float as read next by a typed instruction, or as the typed instructions
            // read and write the slot elsewhere (a guess): checked in memory to be one (an int,
            // not a byte), so that it is one here as it is once the region has written the slot.
            // (Not the slot's hints: where slots are shared, they may be another variable's.)
            const int cls = useClass(c.i, to, to >= c.s.top ? to + 1 : c.s.top);
            const bool sure = cls >= 0;
            if (cls < 0) {
                // Pushed (a list for its item to be set, say): a copy of the slot as entered,
                // read there, and made in fact only where the region leaves while it stands.
                if (to >= c.s.top) {
                    c.write(to, K{kCopy, static_cast<int16_t>(from)});
                    return;
                }
                return copyInMemory(c, from, to);
            }
            if (!(sure && cls == CF)) {
                LOp& l = c.op(cls == CF ? "chkf" : "chkint");
                l.slot = from;
                c.leaves(l);
            }
            const Reg src{from, static_cast<Cls>(cls)}, dst{to, static_cast<Cls>(cls)};
            if (!(src == dst)) c.op(cls == CF ? "movf" : "movi", {dst, src}, {src}, {dst});
            c.write(to, K{static_cast<uint16_t>(cls == CF ? kFloat : kInt)});
            return;
        }
        if ((k.bits & ~kCopies) == 0 && k.src == to) {
            // A slot's value as entered, back into it: as it was, where the region has not
            // written it since.
            if (c.s.kind(to).bits != kEntry) island();
            return;
        }
        if ((k.bits & ~kCopies) == 0 && k.src >= 0) {
            // A copy of a copy: of the same slot.
            if (k.bits == kCopyI || k.bits == kCopyF) {
                const Cls cls = k.bits == kCopyF ? CF : CI;
                c.op(cls == CF ? "movf" : "movi", {Reg{to, cls}, Reg{from, cls}}, {Reg{from, cls}}, {Reg{to, cls}});
            }
            c.write(to, k);
            return;
        }
        if (k.bits == kBool && c.s.flag == from && to != from) {
            // A bool the flag register holds (2026-12-03, toww's physReadByte: the answer of `plainRead`, put in
            // place by the compiler, moved down at the end of its block): written to its new slot and read there;
            // the flag holds it still for the old.
            c.writeMemory(to);
            c.op("storeb").slot = to;
            c.s.flag = from;
            return;
        }
        const int cls = classOf(k);
        if (cls < 0) {
            boolMeets(from, k.bits);
            island();
        }
        const Reg src{from, static_cast<Cls>(cls)}, dst{to, static_cast<Cls>(cls)};
        if (!(src == dst)) c.op(cls == CF ? "movf" : "movi", {dst, src}, {src}, {dst});
        K moved = k;
        moved.bits = static_cast<uint16_t>(k.bits & ~kEntry);
        c.write(to, moved);
    }

    // Whether == of two values of the value type `cls` is their bytes' alone, and how many: no ==
    // of its own, and every field an int, a bool or a narrow whole number, together covering the
    // value byte for byte (no float, whose == is not its bits'; no padding, whose bytes say
    // nothing; no object, which compares by more than where it is).
    static bool bytesCompared(const ObjClass* cls, uint32_t& size) {
        const Table::Entry* entries = cls->methods.entries();
        for (uint32_t k = 0; entries != nullptr && k < cls->methods.capacity(); k++)
            if (entries[k].key != nullptr && entries[k].key->utf8() == "==") return false;
        const ValueLayout* layout = cls->layout.load(std::memory_order_acquire);
        if (layout == nullptr || layout->size == 0 || layout->size > 64) return false;
        std::vector<bool> covered(layout->size, false);
        for (const ValueField& f : layout->fields) {
            const uint32_t width = f.kind == ValueField::Int ? 8 : f.kind == ValueField::Bool ? 1 : f.kind == ValueField::Narrow ? narrowSize(f.narrow) : 0;
            if (width == 0 || f.offset + width > layout->size) return false;
            for (uint32_t b = f.offset; b < f.offset + width; b++) {
                if (covered[b]) return false;
                covered[b] = true;
            }
        }
        for (bool b : covered)
            if (!b) return false;
        size = layout->size;
        return true;
    }

    // The typed instructions, and the untyped ones where the region knows (or guesses) their
    // operands: an int beside a float made a float, as the VM does.
    void arithmetic(Ctx& c, const Typed& t, bool untypedOp) {
        const Ins& x = c.x;
        State& s = c.s;
        const int at = t.kind == Typed::Jump ? 0 : 1;
        const bool bConst = t.form == 2, cConst = t.form == 1;
        const int bOp = u8(x, at), cOp = u8(x, at + 1);
        // == of two values of one value type whose == is their bytes' (2026-11-14: an Image's ==,
        // its pixels compared one by one): the bytes compared where they are, each a value in its
        // slot or an item a Ref there is to (eqsm).
        if (untypedOp && t.kind == Typed::Compare && t.op == '=' && t.form == 0) {
            // Where the slot's value is in memory: the slot, or the one it is a copy of as entered.
            auto inSlot = [&](int slot) {
                K k = s.kind(slot);
                if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) slot = k.src, k = s.kind(slot);
                return k.bits == kEntry || inMemory(k) ? slot : -1;
            };
            const ObjClass* const vb = valueClass(s, bOp);
            const int from = inSlot(bOp), to = inSlot(cOp);
            uint32_t size = 0;
            if (vb != nullptr && vb == valueClass(s, cOp) && from >= 0 && to >= 0 && bytesCompared(vb, size)) {
                LOp& l = c.op("eqsm");
                l.slot = from;
                l.slot2 = to;
                l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(vb));
                const uint64_t what = static_cast<uint64_t>(vb->smallId) << 32 | size;
                std::memcpy(&l.kf, &what, 8);
                c.leaves(l);
                c.write(u8(x, 0), K{kBool});
                s.top = u8(x, 3);
                c.fall(s);
                return;
            }
        }
        // A char against a constant char, or a string of one character (0.9.50297: strings' read's `t[i] == " "`, the VM's ==, which gives a
        // char and a string of it alone as equal): where the slot holds a char as far as the region tells (a string's by an index, or one
        // seen there), in memory, whether it is that char, in the flag (eqchk); anything but a char there as it runs, the VM's.
        // WW_TEXT_OPS_VM=1: as before.
        if (untypedOp && (t.kind == Typed::Compare || t.kind == Typed::Jump) && t.form == 1 && !textOpsVm() &&
            (t.op == '=' || t.op == 'l' || t.op == 'e' || t.op == 'g' || t.op == 'G')) {
            // (The order too against a char, 0.9.50297: Snippy's lexer's `c >= 'a' and c <= 'z'`, which the int guess missed every time;
            // a string of one character only for ==, as the VM's own comparison.)
            const Value& k = constant(cOp);
            int64_t code = -1;
            if (k.isChar()) code = k.as.i;
            else if (t.op == '=' && k.isString() && asString(k)->length == 1) code = static_cast<int64_t>(asString(k)->at(0));
            const Fact* const bf = factOf(s, bOp);
            const Value* const bv = textSeen(s, bOp);
            K bk = s.kind(bOp);
            int from = bOp;
            if ((bk.bits & kCopies) != 0 && (bk.bits & ~kCopies) == 0 && bk.src >= 0) from = bk.src, bk = s.kind(from);
            if (code >= 0 && ((bf != nullptr && bf->character) || (bv != nullptr && bv->isChar())) && (bk.bits == kEntry || inMemory(bk))) {
                LOp& l = c.op("eqchk");
                l.slot = from;
                l.ki = code;
                l.slot2 = t.op;
                c.leaves(l);
                s.flag = -1;
                if (t.kind == Typed::Compare) {
                    c.write(u8(x, 0), K{kBool});
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                State after = s;
                after.top = u8(x, 2);
                c.go(static_cast<uint32_t>(i32(x, 3)), after, c.op("jfalse"));
                c.fall(after);
                return;
            }
        }
        // A char against another slot's char (0.9.50297: Snippy's lexer's `c == f.quote`): where either slot holds a char as far as the region
        // tells, both in memory, the two compared as the VM's == and order compare two chars (eqchs), in the flag; anything but two chars
        // there as it runs, a miss. Any other untyped instruction on a slot known to hold a char, the VM's (an island): before, the int
        // guess, a miss each time (Snippy's lexer's regions dropped). WW_TEXT_OPS_VM=1: as before.
        if (untypedOp && !textOpsVm()) {
            auto charKnown = [&](int slot) {
                const Fact* const kf = factOf(s, slot);
                const Value* const kv = textSeen(s, slot);
                return (kf != nullptr && kf->character) || (kv != nullptr && kv->isChar());
            };
            const bool bChar = !bConst && charKnown(bOp), cChar = !cConst && charKnown(cOp);
            if (bChar || cChar) {
                auto inSlot = [&](int slot) {
                    K k = s.kind(slot);
                    if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) slot = k.src, k = s.kind(slot);
                    return k.bits == kEntry || inMemory(k) ? slot : -1;
                };
                const int from = bConst ? -1 : inSlot(bOp), to = cConst ? -1 : inSlot(cOp);
                if ((t.kind == Typed::Compare || t.kind == Typed::Jump) && t.form == 0 && from >= 0 && to >= 0 &&
                    (t.op == '=' || t.op == 'l' || t.op == 'e' || t.op == 'g' || t.op == 'G')) {
                    LOp& l = c.op("eqchs");
                    l.slot = from;
                    l.slot2 = to;
                    l.ki = t.op;
                    c.leaves(l);
                    s.flag = -1;
                    if (t.kind == Typed::Compare) {
                        c.write(u8(x, 0), K{kBool});
                        s.top = u8(x, 3);
                        c.fall(s);
                        return;
                    }
                    State after = s;
                    after.top = u8(x, 2);
                    c.go(static_cast<uint32_t>(i32(x, 3)), after, c.op("jfalse"));
                    c.fall(after);
                    return;
                }
                island();
            }
        }
        // Two strings compared (emitter plan part 11.4): where either slot held a string as the region was made (the other one often an item read in the loop, which
        // held nothing yet), each in memory (as entered, written there, or a copy of such), the VM's own comparison of them by a C++ step (cmpstr), its
        // answer in the flag; a slot that holds no string then, a miss. (Before, an island each time: a loop comparing
        // strings was slower with native code than without, 22 ms a million to the VM's 9.8.)
        if (untypedOp && (t.kind == Typed::Compare || t.kind == Typed::Jump) && t.form == 0) {
            auto inSlot = [&](int slot) {
                K k = s.kind(slot);
                if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) slot = k.src, k = s.kind(slot);
                return k.bits == kEntry || inMemory(k) ? slot : -1;
            };
            auto seenString = [&](int slot) {
                const Value* v = textSeen(s, slot);
                return v != nullptr && v->isString();
            };
            const int from = inSlot(bOp), to = inSlot(cOp);
            // (Not against null itself, 0.9.50297: `x == null` of a slot seen holding a string, Snippy's __globPieces and __pyFixedAttrs, a
            // miss each time it held anything else; isnull below.)
            auto nullItself = [&](int slot) {
                const Fact* const nf = factOf(s, slot);
                return nf != nullptr && nf->isNull;
            };
            if (from >= 0 && to >= 0 && !nullItself(bOp) && !nullItself(cOp) && (seenString(bOp) || seenString(cOp))) {  // (one seen: the other checked as it runs, a miss where it is no string)
                LOp& l = c.op("cmpstr");
                l.slot = from;
                l.slot2 = to;
                l.ki = t.op;
                c.leaves(l);
                s.flag = -1;  // the flag register holds the answer, no slot's bool
                if (t.kind == Typed::Compare) {
                    c.write(u8(x, 0), K{kBool});
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                State after = s;
                after.top = u8(x, 2);
                c.go(static_cast<uint32_t>(i32(x, 3)), after, c.op("jfalse"));
                c.fall(after);
                return;
            }
            // An entry of an enum with no == of its own on either side, as the region knows it (2026-12-03, toww's
            // `m == Mode.long`, the entry written by setobj): the other that very entry (isent), where it is null or of
            // the entry's class; the one known checked to be an entry of that class as it runs (not that entry: a
            // field's, toww's `mode != m` in isCurrent, is another in each object). Anything else the VM's.
            auto entryIn = [&](int slot) -> const Obj* {
                const Fact* const known = factOf(s, slot);
                if (known == nullptr || !known->hasObject || !known->object.isObjType(ObjType::Instance)) return nullptr;
                const ObjClass* const k = asInstance(known->object)->cls;
                if (!k->isEnum || !k->enumSealed || k->isData) return nullptr;
                for (uint32_t e = 0; e < k->methods.capacity(); e++)
                    if (const ObjString* key = k->methods.entries()[e].key; key != nullptr && key->utf8() == "==") return nullptr;
                return known->object.as.obj;
            };
            // (Not where the other side is the constant null: `t == null` is the == null below, whatever entry the
            // known side held as the region was made. 2026-12-04: toww's EFlags.current, `if t == null` on a field
            // null after every setBit, left at isent each time and was dropped.)
            const auto knownNull = [&](int slot) {
                const Fact* const f = factOf(s, slot);
                return f != nullptr && f->isNull;
            };
            if (t.op == '=' && from >= 0 && to >= 0 && !knownNull(bOp) && !knownNull(cOp)) {
                const Obj* const right = entryIn(cOp);
                const Obj* const entry = right != nullptr ? right : entryIn(bOp);
                if (entry != nullptr) {
                    LOp& l = c.op("isent");
                    l.slot = right != nullptr ? from : to;
                    l.slot2 = right != nullptr ? to : from;
                    l.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(entry));
                    l.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const ObjInstance*>(entry)->cls));
                    c.leaves(l);
                    s.flag = -1;  // the flag register holds the answer, no slot's bool
                    if (t.kind == Typed::Compare) {
                        c.write(u8(x, 0), K{kBool});
                        s.top = u8(x, 3);
                        c.fall(s);
                        return;
                    }
                    State after = s;
                    after.top = u8(x, 2);
                    c.go(static_cast<uint32_t>(i32(x, 3)), after, c.op("jfalse"));
                    c.fall(after);
                    return;
                }
            }
        }
        // A string against a constant string (`w == "gamma"`, a folded "gam" + "ma" too): cmpstrk, the constant's own
        // string (kept as long as the function's constants are) its second.
        if (untypedOp && (t.kind == Typed::Compare || t.kind == Typed::Jump) && t.form == 1 && constant(cOp).isString()) {
            K k = s.kind(bOp);
            int from = bOp;
            if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) from = k.src, k = s.kind(from);
            if (k.bits == kEntry || inMemory(k)) {
                LOp& l = c.op("cmpstrk");
                l.slot = from;
                l.slot2 = static_cast<int64_t>(reinterpret_cast<intptr_t>(constant(cOp).as.obj));
                l.ki = t.op;
                c.leaves(l);
                s.flag = -1;
                if (t.kind == Typed::Compare) {
                    c.write(u8(x, 0), K{kBool});
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                State after = s;
                after.top = u8(x, 2);
                c.go(static_cast<uint32_t>(i32(x, 3)), after, c.op("jfalse"));
                c.fall(after);
                return;
            }
        }
        // == null (2026-11-16: `if (c != null)`, == and a not, over a List<Color?>): whether the
        // other side holds null, as its slot in memory says (as entered, written there, or a copy
        // of such), in the flag; a number the region holds in a register is none.
        if (untypedOp && (t.kind == Typed::Compare || t.kind == Typed::Jump) && t.op == '=' && t.form == 0) {
            auto isNull = [&](int slot) {
                const Fact* f = factOf(s, slot);
                return f != nullptr && f->isNull;
            };
            const int other = isNull(cOp) ? bOp : isNull(bOp) ? cOp : -1;
            if (other >= 0) {
                int from = other;
                K k = s.kind(from);
                if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) from = k.src, k = s.kind(from);
                if (heldNumber(k)) {
                    c.op("noflag");  // a number in a register: not null
                } else {
                    if (!(k.bits == kEntry || inMemory(k)) && !isNull(from)) island();
                    c.op("isnull").slot = from;
                }
                s.flag = -1;  // the flag register now holds this answer, no slot's bool
                if (t.kind == Typed::Compare) {
                    c.write(u8(x, 0), K{kBool});
                    s.top = u8(x, 3);
                    c.fall(s);
                    return;
                }
                State after = s;
                after.top = u8(x, 2);
                c.go(static_cast<uint32_t>(i32(x, 3)), after, c.op("jfalse"));
                c.fall(after);
                return;
            }
        }
        int bCls, cCls;
        if (!untypedOp) {
            bCls = cCls = t.isFloat ? CF : CI;
        } else {
            // Each operand's class: a constant's, what the region knows, the typed instructions'
            // guess; and where only one is had, the other taken to be the same (checked, as any
            // guess is).
            auto clsOf = [&](bool isConst, int operand) -> int {
                if (isConst) {
                    const Value& v = constant(operand);
                    if (v.isFloat()) return CF;
                    if (v.isInt() || v.isByte()) return CI;
                    island();
                }
                try {
                    return c.guess(operand);
                } catch (const Island&) {
                    return -1;
                }
            };
            bCls = clsOf(bConst, bOp);
            cCls = clsOf(cConst, cOp);
            // == of two values in memory whose kinds nothing says, or says differ (0.9.50371: Font's `size == other.size`, an int or a float
            // each, Jade's `sentColor != color`, an island at each, so that Font.== and Font.width were left at every call): told by eqv as the
            // VM's == tells, what it must tell itself (a class's own ==) a way out, no miss. In a function's region made again, one whose guess
            // may have missed too. Not where a slot is known to hold an object: its class's ==, an island. WW_EQ_ANY_VM=1: as before.
            static const bool eqAnyVm = std::getenv("WW_EQ_ANY_VM") != nullptr;
            // (A parameter declared Number is either from call to call: no guess. Font.engineAt's `last.scale == scale`.)
            const auto numberParam = [&](bool isConst, int slot) {
                if (isConst) return false;
                if (const K k = s.kind(slot); (k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) slot = k.src;
                return s.kind(slot).bits == kEntry && std::any_of(f.nativeParamChecks.begin(), f.nativeParamChecks.end(),
                                                                  [&](const auto& p) { return p.first == slot && p.second == kTypeNumber; });
            };
            // (Or two bools, one held by the flag register, 0.9.50381: `if (inside(a) != inside(b))` of JadeGate's smooth mesher, the VM's each
            // time round: written to its slot, and told by eqv too. One held so on one way here only: the region made again with it written as
            // it is made, as in flagOf. WW_EQ_BOOLS_VM=1: as before.)
            static const bool eqBoolsVm = std::getenv("WW_EQ_BOOLS_VM") != nullptr;
            const auto heldBool = [&](bool isConst, int slot) { return !eqBoolsVm && !isConst && (s.kind(slot).bits & kBool) != 0; };
            const bool aBool = heldBool(bConst, bOp) || heldBool(cConst, cOp);
            if (!eqAnyVm && t.op == '=' && (t.kind == Typed::Compare || t.kind == Typed::Jump) && t.form == 0 &&
                (aBool || (bCls < 0 && cCls < 0) || (function && (numberParam(bConst, bOp) || numberParam(cConst, cOp))) || (bCls >= 0 && cCls >= 0 && bCls != cCls) || (function && f.nativeCallsAgain))) {
                auto inSlot = [&](int slot) {
                    K k = s.kind(slot);
                    if ((k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0) slot = k.src, k = s.kind(slot);
                    if (aBool && k.bits == kBool && s.flag == slot) return slot;
                    if (aBool) boolMeets(slot, k.bits);
                    return k.bits == kEntry || inMemory(k) ? slot : -1;
                };
                auto anObject = [&](int slot) {
                    const Value* const v = knownValue(s, slot);
                    return v != nullptr && v->kind == ValueKind::Obj && !v->isString();
                };
                const int from = inSlot(bOp), to = inSlot(cOp);
                if (from >= 0 && to >= 0 && !anObject(bOp) && !anObject(cOp)) {
                    if (aBool) memorySlot(c, from), memorySlot(c, to);
                    LOp& l = c.op("eqv");
                    l.slot = from;
                    l.slot2 = to;
                    l.exit = c.exitHere();
                    s.flag = -1;
                    if (t.kind == Typed::Compare) {
                        c.write(u8(x, 0), K{kBool});
                        s.top = u8(x, 3);
                        c.fall(s);
                        return;
                    }
                    State after = s;
                    after.top = u8(x, 2);
                    c.go(static_cast<uint32_t>(i32(x, 3)), after, c.op("jfalse"));
                    c.fall(after);
                    return;
                }
            }
            if (bCls < 0 && cCls < 0) island();
            // Beside a float in +, -, * or /, any number: the answer a float either way.
            if (t.kind == Typed::Arith && t.op != '%') {
                if (bCls < 0 && cCls == CF) bCls = kAnyNumber;
                if (cCls < 0 && bCls == CF) cCls = kAnyNumber;
            }
            if (bCls < 0) bCls = cCls;
            if (cCls < 0) cCls = bCls;
            // A float compared with a whole constant a float holds exactly (0.9.50371: Drift's `od < 160 * 160`, the VM's at each pair of
            // raiders): the constant as that float. WW_COMPARE_WHOLE_VM=1: the VM's, as before.
            static const bool compareWholeVm = std::getenv("WW_COMPARE_WHOLE_VM") != nullptr;
            if (!compareWholeVm && t.kind != Typed::Arith && (bConst ? cCls : cConst ? bCls : -1) == CF && (bConst ? bCls : cCls) == CI) {
                const int64_t whole = constant(bConst ? bOp : cOp).as.i;
                if (whole >= -(int64_t{1} << 53) && whole <= (int64_t{1} << 53)) (bConst ? bCls : cCls) = CF;
            }
        }
        const bool mixed = bCls != cCls && bCls != kAnyNumber && cCls != kAnyNumber;
        if (mixed && t.kind != Typed::Arith) island();
        const Cls work = (mixed || bCls == kAnyNumber || cCls == kAnyNumber) ? CF : static_cast<Cls>(bCls);
        // (fmod, 0.9.50381: `(v + pi) % (2.0 * pi)`, an angle brought within a turn, the VM's at each arm of JadeGate's galaxies.
        // WW_FLOAT_MOD_VM=1: the VM's, as before.)
        static const bool floatModVm = std::getenv("WW_FLOAT_MOD_VM") != nullptr;
        if (floatModVm && t.op == '%' && work == CF) island();
        const char* tk = work == CF ? "f" : "i";
        // A slot operand in the class worked on: its register, or an int made a float in the
        // scratch register.
        auto operand = [&](int slot, int cls) -> Reg {
            const Reg scratch{kScratchF, CF};
            if (cls == kAnyNumber) {
                // As memory holds it (the slot's own, or the one it copies), made a float.
                const K k = s.kind(slot);
                const int from = k.bits == kEntry ? slot : (k.bits & ~kCopies) == 0 && k.src >= 0 ? k.src : -1;
                if (from < 0) island();
                LOp& l = c.op("numf", {scratch}, {}, {scratch});
                l.slot = from;
                c.leaves(l);
                return scratch;
            }
            const Reg r = c.read(slot, static_cast<Cls>(cls), untypedOp);
            if (cls == work) return r;
            c.op("cvtif", {scratch, r}, {r}, {scratch});
            return scratch;
        };
        int64_t ki = 0;
        double kf = 0;
        if (bConst || cConst) {
            const Value& v = constant(bConst ? bOp : cOp);
            if (work == CF) kf = v.isFloat() ? v.as.d : static_cast<double>(v.as.i);
            else ki = v.as.i;
        }
        Reg b{}, cr{};
        if (!bConst) b = operand(bOp, bCls);
        if (!cConst) cr = operand(cOp, cCls);
        auto setK = [&](LOp& l) {
            if (work == CF) l.kf = kf;
            else l.ki = ki;
        };
        if (t.kind == Typed::Arith) {
            const int a = u8(x, 0);
            const Reg dst{a, work};
            if (work == CI && (t.op == '/' || t.op == '%')) {
                const char* stem = t.op == '/' ? "div" : "mod";
                if (cConst) {
                    if (ki == 0 || ki == -1) island();  // the VM's rules for them
                    c.op(std::string(stem) + "ik", {dst, b}, {b}, {dst}).ki = ki;
                } else {
                    // Through the scratch register: the divisor checked, then the division.
                    const Reg scratch{kScratchI, CI};
                    c.leaves(c.op("chkdivi", {cr}, {cr}));
                    if (bConst) c.op("setik", {scratch}, {}, {scratch}).ki = ki;
                    else c.op("movi", {scratch, b}, {b}, {scratch});
                    c.op(std::string(stem) + "i", {scratch, cr}, {scratch, cr}, {scratch});
                    c.op("movi", {dst, scratch}, {scratch}, {dst});
                }
                c.write(a, K{kInt});
            } else {
                const char* stem = t.op == '+' ? "add" : t.op == '-' ? "sub" : t.op == '*' ? "mul" : t.op == '%' ? "mod" : "div";
                const Reg src = bConst ? cr : b;
                LOp* l;
                if (!bConst && !cConst) {
                    l = &c.op(std::string(stem) + tk, {dst, b, cr}, {b, cr}, {dst});
                } else if (work == CI && t.op == '+' && dst == src && ki == 1) {
                    l = &c.op("inci", {dst}, {dst}, {dst});  // b + 1 into b: an increment
                } else {
                    const bool reversed = bConst && (t.op == '-' || t.op == '/' || t.op == '%');
                    l = &c.op(std::string(stem) + tk + (reversed ? "kr" : "k"), {dst, src}, {src}, {dst});
                    setK(*l);
                }
                if (work == CI) l->exit = c.exitHere();  // an overflow: the VM does the instruction, and says so
                c.write(a, K{work == CF ? kFloat : kInt});
            }
            s.top = u8(x, 3);
            c.fall(s);
            return;
        }
        if (t.kind == Typed::Compare) {
            LOp& l = cConst ? c.op(std::string(compareName(t.op)) + tk + "k", {b}, {b}) : c.op(std::string(compareName(t.op)) + tk + tk, {b, cr}, {b, cr});
            if (cConst) setK(l);
            c.write(u8(x, 0), K{kBool});
            s.top = u8(x, 3);
            c.fall(s);
            return;
        }
        // A jump where the comparison does not hold.
        State after = s;
        after.top = u8(x, 2);
        LOp& l = cConst ? c.op(std::string("jn") + compareName(t.op) + tk + "k", {b}, {b})
                        : c.op(std::string("jn") + compareName(t.op) + tk + tk, {b, cr}, {b, cr});
        if (cConst) setK(l);
        c.go(static_cast<uint32_t>(i32(x, 3)), after, l);
        c.fall(after);
    }

    // `n.coerceIn(low, high)`, `n.coerceAtLeast(low)` and `n.coerceAtMost(high)` of a float or an int (0.9.50381: JadeGate's
    // `((v - a) / (b - a)).coerceIn(0.0, 1.0)`, the VM's call before): the greater and the less, kept in registers, the number itself where
    // the two are equal or it is NaN, as the VM's. coerceIn's bounds constants, the first no greater than the second; all of one class,
    // as what comes back is one of them. Anything else, the VM's call. WW_COERCE_VM=1: as before.
    bool coerced(Ctx& c, const Value& name, int a, int argc, int flags) {
        if (coerceVm() || !coerceName(name, argc)) return false;
        const Ins& x = c.x;
        const std::string& word = asString(name)->utf8();
        const auto given = [&](int k) -> const Value* {
            const int at = u8(x, 6 + k);
            return (flags & (1 << k)) != 0 && static_cast<size_t>(at) < f.constants.size() ? &f.constants[static_cast<size_t>(at)] : nullptr;
        };
        const auto constClass = [](const Value& v) { return v.isFloat() ? static_cast<int>(CF) : v.isInt() ? static_cast<int>(CI) : -1; };
        int cls = -1;
        for (int k = 0; k < argc; k++) {
            const Value* const v = given(k);
            const int its = v != nullptr ? constClass(*v) : classOf(c.s.kind(u8(x, 6 + k)));
            if ((its != CI && its != CF) || (k > 0 && its != cls)) return false;
            if (argc == 2 && v == nullptr) return false;
            cls = its;
        }
        if (argc == 2) {
            const Value &low = *given(0), &high = *given(1);
            if (cls == CF ? !(low.as.d <= high.as.d) : low.as.i > high.as.i) return false;
        }
        const K own = c.s.kind(u8(x, 1));
        const int ownClass = classOf(own);
        const bool open = own.bits == kEntry || inMemory(own) ||
                          (own.bits == kCopy && own.src >= 0 && (c.s.kind(own.src).bits == kEntry || inMemory(c.s.kind(own.src))));
        if (!open && ownClass != cls) return false;
        const Cls cl = static_cast<Cls>(cls);
        const Reg held{-100, cl}, bound{-101, cl};
        const char* const tk = cl == CF ? "f" : "i";
        const Reg from = c.number(u8(x, 1), cl, true);
        c.op(std::string("mov") + tk, {held, from}, {from}, {held});
        for (int k = 0; k < argc; k++) {
            Reg other = bound;
            if (const Value* const v = given(k)) {
                LOp& l = c.op(cl == CF ? "setfk" : "setik", {bound}, {}, {bound});
                if (cl == CF) l.kf = v->as.d;
                else l.ki = v->as.i;
            } else {
                other = c.number(u8(x, 6 + k), cl, true);
            }
            const bool atLeast = argc == 2 ? k == 0 : word == "coerceAtLeast";
            c.op(std::string(atLeast ? "max" : "min") + tk, {held, other}, {held, other}, {held});
        }
        const Reg dst{a, cl};
        c.op(std::string("mov") + tk, {dst, held}, {held}, {dst});
        c.write(a, K{static_cast<uint16_t>(cl == CF ? kFloat : kInt)});
        return true;
    }

    // Shifts, and &, |, ^ of whole numbers; &+, &- and &* of ints (2026-11-14: ^, >>> and the
    // wrapping three, for a hash written in WinterWolf).
    void bitwise(Ctx& c) {
        const Ins& x = c.x;
        const int a = u8(x, 0);
        const Op o = x.op;
        const bool k = o == Op::RShlSK || o == Op::RShrSK || o == Op::RBitAndSK || o == Op::RBitOrSK || o == Op::RBitXorSK || o == Op::RUshrSK ||
                       o == Op::RAddWrapSK || o == Op::RSubWrapSK || o == Op::RMulWrapSK;
        // The wrapping three take ints alone (a byte is the VM's, which throws).
        const bool wrap = o == Op::RAddWrapSS || o == Op::RAddWrapSK || o == Op::RSubWrapSS || o == Op::RSubWrapSK || o == Op::RMulWrapSS ||
                          o == Op::RMulWrapSK;
        if (c.guess(u8(x, 1)) != CI) island();
        const Reg b = wrap ? c.number(u8(x, 1), CI, true) : c.read(u8(x, 1), CI, true), dst{a, CI};
        if (k) {
            const int64_t v = c.intConstant(u8(x, 2));
            const bool shift = o == Op::RShlSK || o == Op::RShrSK || o == Op::RUshrSK;
            if (shift && (v < 0 || v >= 64)) island();
            const char* stem = o == Op::RShlSK      ? "shlik"
                               : o == Op::RShrSK    ? "shrik"
                               : o == Op::RUshrSK   ? "ushrik"
                               : o == Op::RBitAndSK ? "andik"
                               : o == Op::RBitOrSK  ? "orik"
                               : o == Op::RBitXorSK ? "xorik"
                               : o == Op::RAddWrapSK ? "waddik"
                               : o == Op::RSubWrapSK ? "wsubik"
                                                     : "wmulik";
            if (o == Op::RUshrSK && v == 32) stem = "ushr32";  // its shift an immediate (stencils.cpp)
            c.op(stem, {dst, b}, {b}, {dst}).ki = v;
        } else if (o == Op::RShlSS || o == Op::RShrSS || o == Op::RUshrSS || o == Op::RSubWrapSS) {
            // A count from 0 to 63 (any other left to the VM), then the shift of b by it (or b less
            // the int): into dst from b, or through the scratch register where dst is the other.
            if (c.guess(u8(x, 2)) != CI) island();
            const Reg r = o == Op::RSubWrapSS ? c.number(u8(x, 2), CI, true) : c.read(u8(x, 2), CI, true);
            const char* stem = o == Op::RShlSS ? "shli" : o == Op::RShrSS ? "shri" : o == Op::RUshrSS ? "ushri" : "wsubi";
            if (o != Op::RSubWrapSS) c.leaves(c.op("chkshift", {r}, {r}));
            if (dst == b) {
                c.op(stem, {dst, r}, {dst, r}, {dst});
            } else if (dst != r) {
                c.op("movi", {dst, b}, {b}, {dst});
                c.op(stem, {dst, r}, {dst, r}, {dst});
            } else {
                const Reg scratch{kScratchI, CI};
                c.op("movi", {scratch, b}, {b}, {scratch});
                c.op(stem, {scratch, r}, {scratch, r}, {scratch});
                c.op("movi", {dst, scratch}, {scratch}, {dst});
            }
        } else {
            if (c.guess(u8(x, 2)) != CI) island();
            const Reg r = wrap ? c.number(u8(x, 2), CI, true) : c.read(u8(x, 2), CI, true);
            const char* stem = o == Op::RBitAndSS    ? "andi"
                               : o == Op::RBitOrSS   ? "ori"
                               : o == Op::RBitXorSS  ? "xori"
                               : o == Op::RAddWrapSS ? "waddi"
                                                     : "wmuli";
            // Two operands, the first changed: into dst from whichever it is already.
            if (dst == b || dst == r) {
                const Reg other = dst == b ? r : b;
                c.op(stem, {dst, other}, {dst, other}, {dst});
            } else {
                c.op("movi", {dst, b}, {b}, {dst});
                c.op(stem, {dst, r}, {dst, r}, {dst});
            }
        }
        c.write(a, K{kInt});
        c.s.top = u8(x, 3);
        c.fall(c.s);
    }

    // Math's functions and the conversions (NumericOp) on the stack's top, where the operands'
    // kinds are known (or checked): as the VM's own quick ways do them.
    void numeric(Ctx& c) {
        State& s = c.s;
        const int top = s.top - 1;
        const K k = s.kind(top);
        const int cls = classOf(k);
        const Reg asI{top, CI}, asF{top, CF};
        const NumericOp which = static_cast<NumericOp>(u8(c.x, 0));
        // The operand, as `cl`, in the top's own register (which the steps change in place).
        auto own = [&](Cls cl, bool exact) {
            const Reg from = c.number(top, cl, exact), to{top, cl};
            if (!(from == to)) c.op(cl == CF ? "movf" : "movi", {to, from}, {from}, {to});
            return to;
        };
        switch (which) {
            case NumericOp::ToInt:
                if (cls == CF) c.leaves(c.op("cvtfi", {asI, asF}, {asF}, {asI}));
                else if (k.bits == kEntry || inMemory(k)) own(CI, false);  // in memory: read, checked a whole number (2026-11-15)
                else if (cls != CI) island();
                c.write(top, K{kInt});
                break;
            case NumericOp::ToFloat:
                if (cls == CI) {
                    // (Or one as entered on another way here, 0.9.50371: `color.argb.toFloat()`, the getter's int, the VM's or native code's:
                    // read as an int, checked.)
                    if (k.bits == (kEntry | kInt)) own(CI, true);
                    else if (k.bits != kInt) island();  // as the VM's quick way: an int
                    c.op("cvtif", {asF, asI}, {asI}, {asF});
                } else if (cls != CF) {
                    // In memory, an int or a float as it runs (0.9.50371: `x.toFloat()` of a Number, Marks.add's and Transform's
                    // parameters, the VM's at each call): made a float as it is read (numf). WW_NUMBER_TO_FLOAT_VM=1: the VM's.
                    static const bool numberVm = std::getenv("WW_NUMBER_TO_FLOAT_VM") != nullptr;
                    const int from = k.bits == kEntry || inMemory(k) ? top : (k.bits & kCopies) != 0 && (k.bits & ~kCopies) == 0 && k.src >= 0 &&
                                     (s.kind(k.src).bits == kEntry || inMemory(s.kind(k.src))) ? k.src : -1;
                    if (numberVm || from < 0) island();
                    c.writeMemoryLater(top);
                    LOp& l = c.op("numf", {asF}, {}, {asF});
                    l.slot = from;
                    c.leaves(l);
                }
                c.write(top, K{kFloat});
                break;
            case NumericOp::ToByte: {
                const Reg v = own(CI, true);
                c.leaves(c.op("chkbyte", {v}, {v}));
                c.write(top, K{kByte});
                break;
            }
            case NumericOp::Sqrt:
            case NumericOp::AbsFloat: {
                const Reg from = c.number(top, CF, false);
                c.op(which == NumericOp::Sqrt ? "sqrtf" : "absf", {asF, from}, {from}, {asF});
                c.write(top, K{kFloat});
                break;
            }
            case NumericOp::OneBits:
            case NumericOp::LeadingZeros:
            case NumericOp::TrailingZeros: {
                // (Part 11.3: an int's bit counts, in its own register.)
                const Reg v = own(CI, true);
                c.op(which == NumericOp::OneBits ? "popcnti" : which == NumericOp::LeadingZeros ? "lzcnti" : "tzcnti", {v}, {v}, {v});
                c.write(top, K{kInt});
                break;
            }
            case NumericOp::AbsInt: {
                const Reg v = own(CI, true);
                c.leaves(c.op("absi", {v}, {v}, {v}));
                c.write(top, K{kInt});
                break;
            }
            case NumericOp::Floor:
            case NumericOp::Ceil:
            case NumericOp::Round: {
                const Reg from = c.number(top, CF, false);
                c.leaves(c.op(which == NumericOp::Floor ? "floori" : which == NumericOp::Ceil ? "ceili" : "roundi", {asI, from}, {from}, {asI}));
                c.write(top, K{kInt});
                break;
            }
            case NumericOp::MinInt:
            case NumericOp::MaxInt:
            case NumericOp::MinFloat:
            case NumericOp::MaxFloat: {
                // As the VM's quick way: two ints, or two floats; the first kept unless the
                // second is less (more).
                const bool min = which == NumericOp::MinInt || which == NumericOp::MinFloat;
                const Cls cl = which == NumericOp::MinFloat || which == NumericOp::MaxFloat ? CF : CI;
                const Reg second = c.number(top, cl, true);
                const Reg firstFrom = c.number(top - 1, cl, true), first{top - 1, cl};
                if (!(firstFrom == first)) c.op(cl == CF ? "movf" : "movi", {first, firstFrom}, {firstFrom}, {first});
                c.op(std::string(min ? "min" : "max") + (cl == CF ? "f" : "i"), {first, second}, {first, second}, {first});
                c.write(top - 1, K{cl == CF ? kFloat : kInt});
                s.top--;
                break;
            }
            default: island();
        }
        c.fall(s);
    }

    // ---- The analysis: each instruction's state, from each way in ----

    // Each instruction's state, from what each way in starts knowing and what the instructions
    // before it now give it (not all they ever gave: what one gave on its first time round, from
    // less known, is gone once it gives more). Each `start` is joined in where its way in is.
    // What flow() keeps from one of the analysis's rounds to the next (0.9.50306): what each instruction is given, by which (-1: a way
    // in), where each last gave something, and whether it has been stepped through.
    std::vector<std::map<int, State>> flowGiven;
    std::vector<std::set<int>> flowGaveTo;
    std::vector<bool> flowDone;
    // `again` null: from nothing known. Otherwise from what the last round found, the ways in given their states again and the
    // instructions in `again` stepped through again (those whose way on became a way in), each change carried on from there.
    void flow(const std::map<int, State>& start, const std::vector<int>* again = nullptr) {
        const size_t n = ins.size();
        const bool warm = again != nullptr && flowGiven.size() == n;
        if (!warm) {
            in.assign(n, State{});
            results.assign(n, Result{});
            flowGiven.assign(n, {});
            flowGaveTo.assign(n, {});
            flowDone.assign(n, false);
        }
        auto& given = flowGiven;
        auto& gaveTo = flowGaveTo;
        auto& done = flowDone;
        auto recompute = [&](int t) {
            State st;
            for (const auto& [from, g] : given[static_cast<size_t>(t)]) join(st, g);
            if (done[static_cast<size_t>(t)] && sameState(st, in[static_cast<size_t>(t)])) return false;
            in[static_cast<size_t>(t)] = st;
            return true;
        };
        std::vector<int> work;
        if (warm)
            for (const int i : *again)
                if (i >= 0 && static_cast<size_t>(i) < n) work.push_back(i);
        for (const auto& [e, st] : start) {
            given[static_cast<size_t>(e)][-1] = st;
            recompute(e);
            work.push_back(e);
        }
        for (long steps = 0; !work.empty(); steps++) {
            const long limit = 40 * static_cast<long>(n) + 2000;
            if (steps > limit + 4 * static_cast<long>(n)) refuse("the analysis takes too long");
            const int i = work.back();
            if (steps > limit) {
                // A bool meeting a value in memory or as entered, which the steps after it take now one way, now another,
                // so that what reaches the loop's head never settles (2026-12-04, Snippy's typed loops: `if (!w_s and
                // v_s <= K) { v_s += t } else { w_s = true }`, which had no region, 3.0 ms to 16): seen in the states
                // gone through once past the limit, written to its slot where it is made (memorySlots), and the region
                // made again.
                // (So too an int or a float, 0.9.50277: a step that reads its arguments in memory (callnat) put `most` there on the
                // way round std's maxOfOrNull's loop, an int on the way in: GridPane.numCols's whole region refused, the analysis
                // taking too long. WW_SETTLE_NUMBERS_VM=1: bools alone, as before.)
                static const bool boolsOnly = std::getenv("WW_SETTLE_NUMBERS_VM") != nullptr;
                const uint16_t kinds = boolsOnly ? kBool : static_cast<uint16_t>(kBool | kInt | kFloat);
                // (And a number meeting a copy of a slot as entered, 0.9.50277: GridPane.positions's `var x = start`, a copy of start on the
                // way in and an int round the loop, which never settled: its whole region refused, and every call of it the VM's.
                // WW_SETTLE_COPIES_VM=1: not, as before.)
                static const bool copiesVm = std::getenv("WW_SETTLE_COPIES_VM") != nullptr;
                const uint16_t others = copiesVm || boolsOnly ? static_cast<uint16_t>(kMem | kEntry) : static_cast<uint16_t>(kMem | kEntry | kCopies);
                for (const auto& [slot, k] : in[static_cast<size_t>(i)].kinds.items())
                    if ((k.bits & kinds) != 0 && (k.bits & ~kinds & others) != 0 && !memorySlots.count(slot)) wantMemory.insert(slot);
            }
            work.pop_back();
            done[static_cast<size_t>(i)] = true;
            // No longer given anything (the island before it, say): not reached, and so giving
            // nothing on (stepped through, its state's top unknown, it gave the next a top of -1).
            Result r = in[static_cast<size_t>(i)].known ? transfer(i, in[static_cast<size_t>(i)], false) : Result{};
            std::map<int, State> gives;
            for (const Edge& e : r.edges) {
                if (e.to < 0 || e.to >= static_cast<int>(n)) refuse("a way past the loop's end");
                join(gives[e.to], e.state);
            }
            std::set<int> touched;
            for (const auto& [t, st] : gives) {
                auto old = given[static_cast<size_t>(t)].find(i);
                if (old == given[static_cast<size_t>(t)].end() || !sameState(old->second, st)) {
                    given[static_cast<size_t>(t)][i] = st;
                    touched.insert(t);
                }
            }
            for (int t : gaveTo[static_cast<size_t>(i)])
                if (!gives.count(t)) {
                    given[static_cast<size_t>(t)].erase(i);
                    touched.insert(t);
                }
            gaveTo[static_cast<size_t>(i)].clear();
            for (const auto& [t, st] : gives) gaveTo[static_cast<size_t>(i)].insert(t);
            results[static_cast<size_t>(i)] = std::move(r);
            for (int t : touched)
                if (recompute(t) || !done[static_cast<size_t>(t)]) work.push_back(t);
        }
        // An instruction no longer given anything is not reached.
        for (size_t i = 0; i < n; i++)
            if (given[i].empty()) {
                in[i] = State{};
                results[i] = Result{};
            }
        // A slot as entered, unchecked, meeting a number the region made in a register (2026-11-24:
        // pathlib's glob, `part` a string as entered one way and `part + sep` guessed an int the
        // other, then read as that int, its register as loaded where the region was entered: a
        // string's bits). Where a way in holds the two together, it checks the slot (loads); here,
        // past the way in, nothing would. The number written to its slot where the two meet
        // (memorySlots), and read there checked; where it is already, the VM does it.
        for (size_t t = 0; t < n; t++) {
            if (given[t].size() < 2) continue;
            std::set<int> entered, numbers;
            for (const auto& [from, g] : given[t]) {
                for (const auto& [slot, k] : g.kinds) {
                    const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
                    if (from >= 0 && (k.bits & kEntry) && w == 0) entered.insert(slot);
                    if (w == kInt || w == kFloat || w == kByte || (w != 0 && (w & ~(kWholes | kFloat | kCopyF)) == 0)) numbers.insert(slot);
                }
                // A slot the giver does not list is as entered.
                for (const auto& [other, h] : given[t])
                    for (const auto& [slot, k] : h.kinds)
                        if (from >= 0 && g.kind(slot).bits == kEntry) entered.insert(slot);
            }
            const int top = in[t].top;
            for (int slot : entered) {
                if (!numbers.count(slot) || slot >= top) continue;   // above the top: nothing there
                // (Nor one the VM never reads again from there (2026-12-04, typed fib's `n` at its RETURN: written to its
                // slot for that, it was loaded and checked where the VM comes back after its second call, where native
                // code had nulled it as dead before the call: a miss there each time).)
                if (!f.slotLiveAt(ins[t].at, slot)) continue;
                if (!memorySlots.count(slot)) wantMemory.insert(slot);
                std::string kinds;
                for (const auto& [from, g] : given[t]) kinds += " " + std::to_string(from) + ":" + std::to_string(g.kind(slot).bits);
                refuse("slot " + std::to_string(slot) + " as entered meeting a number at " + std::to_string(t) + " (" + kinds + ")" + (memorySlots.count(slot) ? " spilled" : "") + (jumpedTo(static_cast<int>(t)) ? " jumped" : ""));
            }
        }
    }

    // From way in e, on its one path (a plain jump forward followed; a test, a jump back or anything not known ends
    // the look: more may be done), at most two steps of the region's own before it leaves for the VM: an island
    // (not a call the SSA tier makes itself, which stays in native code) or a jump out.
    bool littleBeforeLeaving(int e) const {
        int work = 0;
        size_t i = static_cast<size_t>(e);
        for (int seen = 0; seen < 16; seen++) {
            if (i >= ins.size() || !in[i].known) return false;
            const Result& r = results[i];
            if (r.island) return calls.count(static_cast<int>(i)) == 0 && likelyCalls.count(static_cast<int>(i)) == 0;
            int to = -1;
            for (const LOp& l : r.ops) {
                if (l.stem == "jump" && l.jumpExit >= 0) return work <= 2;
                if (l.jumpTo >= 0 || l.jumpExit >= 0) {
                    if (l.stem != "jump") return false;
                    to = l.jumpTo;
                } else if (l.stem != "movi" && l.stem != "movf") {
                    work++;
                }
            }
            if (work > 2) return false;
            if (to >= 0) {
                if (to <= static_cast<int>(i)) return false;
                i = static_cast<size_t>(to);
            } else if (!r.fallsThrough) {
                return false;
            } else {
                i++;
            }
        }
        return false;
    }

    void analyse(int headTop) {
        maybeNullFacts = &maybeNull;
        entries = {0};
        for (int e : seeds)
            if (e > 0 && e < static_cast<int>(ins.size()) && !outside.count(e) && topAt(e) >= 0) entries.insert(e);
        tops[ins[0].at] = headTop;
        // A round finds the ways in after the islands its states reach, often one more each round
        // (GIF's LZW writer takes 24): up to 32, the analysis's time held as everywhere else.
        constexpr int kRounds = 32;
        // A round after the first starts from what the last found (0.9.50306): only the ways in given their states again, and each
        // instruction whose way on has become a way in after an island (the one before it, and each jumping to it) stepped through
        // again; the rest kept, any change carried on. Once those rounds settle, one more from nothing known, as every round was
        // before: what it finds is what the region is made from, and where it differs the rounds go on. (Snippy's classes.py: 199
        // regions, 93,000 instructions stepped through over their rounds, three quarters of them in the regions of five rounds or
        // more.) WW_ANALYSIS_ROUNDS_COLD=1: every round from nothing known, as before.
        static const bool roundsCold = std::getenv("WW_ANALYSIS_ROUNDS_COLD") != nullptr;
        std::vector<std::vector<int>> jumpsTo;  // for each instruction, those jumping to it (made at the first warm round)
        bool coldNext = false;
        for (int round = 0; round < kRounds + 1; round++) {
            const std::set<int> wasResumed = resumed;
            const bool warm = round > 0 && !roundsCold && !coldNext;
            coldNext = false;
            if (round == kRounds && warm) break;  // (unreachable: a round past the last is only the check from nothing known)
            resumed = entries;
            resumed.erase(0);
            nextComeBack.clear();
            std::map<int, State> start;
            for (int e : entries) {
                if (e == 0) {
                    State st = fresh(headTop);
                    for (const auto& [slot, value] : headConstants) {
                        K k;
                        k.known = true;
                        k.value = value;
                        st.kinds[slot] = k;  // as entered, its value known
                    }
                    start[e] = st;
                } else if (auto known = comeBack.find(e); known != comeBack.end() && known->second.known) {
                    start[e] = known->second;
                } else {
                    start[e] = fresh(topAt(e));
                }
            }
            if (warm) {
                if (jumpsTo.empty()) {
                    jumpsTo.resize(ins.size());
                    for (size_t i = 0; i < ins.size(); i++) {
                        const Ins& x = ins[i];
                        if (const int t = targetOperand(x.op); t > 0 && static_cast<int>(kOpBytes) + (t - 1) + 4 <= static_cast<int>(x.next - x.at - kThreaded))
                            if (auto to = index.find(static_cast<uint32_t>(i32(x, t - 1))); to != index.end()) jumpsTo[static_cast<size_t>(to->second)].push_back(static_cast<int>(i));
                    }
                }
                std::vector<int> again;
                for (const int e : resumed) {
                    if (wasResumed.count(e)) continue;
                    again.push_back(e - 1);
                    for (const int from : jumpsTo[static_cast<size_t>(e)]) again.push_back(from);
                }
                flow(start, &again);
            } else {
                flow(start);
            }
            // Where the VM comes back in: after an island, where the region knows the top and does
            // the instruction itself; knowing there what is known after each island coming there,
            // and on each way within the region.
            // Growing only, so that the rounds end: ways in kept, what is known there joined.
            std::set<int> more = entries;
            for (size_t i = 0; i < ins.size(); i++) {
                if (!in[i].known || !results[i].island) continue;
                for (int e : results[i].resumes) {
                    if (e <= 0 || e >= static_cast<int>(ins.size()) || topAt(e) < 0 || outside.count(e)) continue;
                    if (in[static_cast<size_t>(e)].known && results[static_cast<size_t>(e)].island) continue;
                    more.insert(e);
                    State back = afterIsland(in[i], static_cast<int>(i), topAt(e));
                    // After a call the SSA tier makes itself, or likely will (part 6): its result (slot S)
                    // taken as of the kind its callee returns, or where that is not known yet (a region
                    // made first, before the callee has run), the one the typed instructions next read it as
                    // (readNext); as entered, so checked where it is loaded (the VM's there where it is not).
                    // And each other slot the region knew nothing of there (a copy is known only as memory
                    // holds it after an island) taken as the typed instructions next read it from here, as
                    // entered: not across moves (2026-11-29, tools/fuzz/fuzz.ww --calls: a list's slot copied
                    // to a temporary an int was held in elsewhere, guessed an int), nor as the slot is read
                    // anywhere else in the loop, by another variable in it (2026-12-03, toww's runFast).
                    if (e == static_cast<int>(i) + 1 && (calls.count(static_cast<int>(i)) != 0 || likelyCalls.count(static_cast<int>(i)) != 0)) {
                        // (S: R_INVOKE's and the like's fourth byte; a stack-form INVOKE's receiver's slot, below its arguments.)
                        const int result = ins[i].op == Op::Invoke || ins[i].op == Op::InvokeOwn ? in[i].top - u8(ins[i], 2) - 1
                                           : ins[i].op == Op::Call                                ? in[i].top - u8(ins[i], 0) - 1
                                                                                                  : u8(ins[i], 3);
                        // (A value its callee has just made: of that class, a guess its fields' reads check, not of the kind
                        // what is read next is read as, 0.9.50277: `b.moved(...).x` added to a float, the Ball taken as a float.)
                        const auto made = callValues.find(static_cast<int>(i));
                        uint16_t kind = callResults.count(static_cast<int>(i)) != 0 ? callResults.at(static_cast<int>(i))
                                        : made != callValues.end()                    ? 0
                                                                                      : readNext(e, result);
                        // (A bool left as entered: read into the flag, and checked, where it is used; a way in holds no
                        // bool in the flag, which a way out would then find in neither, 2026-12-03, toww's matches.)
                        if (kind != 0 && kind != kBool) back.kinds[result] = K{static_cast<uint16_t>(kEntry | kind)};
                        if (made != callValues.end() && back.kind(result).bits == kEntry) noteValue(back, result, made->second);
                        // (One the region held as a byte before the call, 0.9.50371: a byte still, not the int the next instruction would
                        // take it as: `d.alpha + d.argb % 7`, an int added to a byte read before the getter's call, a miss each time round,
                        // the loop's region dropped. WW_BYTE_OVER_CALL_VM=1: as before.)
                        static const bool byteOverVm = std::getenv("WW_BYTE_OVER_CALL_VM") != nullptr;
                        for (int slot = 0; slot < back.top && !byteOverVm; slot++)
                            if (slot != result && back.kind(slot).bits == kEntry && (in[i].kind(slot).bits & ~kEntry) == kByte) back.kinds[slot] = K{static_cast<uint16_t>(kEntry | kByte)};
                        for (int slot = 0; slot < back.top; slot++)
                            if (slot != result && back.kind(slot).bits == kEntry)
                                if (const uint16_t g = readNext(e, slot); g != 0) back.kinds[slot] = K{static_cast<uint16_t>(kEntry | g)};
                    }
                    join(nextComeBack[e], back);
                }
            }
            for (const auto& [e, st] : comeBack) join(nextComeBack[e], st);
            // A number in a register on one way and in its slot on another where the VM comes back in: every way there is a
            // way out first, which writes it to its slot, so read from there (0.9.5235: std's __parallelReplace, its DUP2's
            // copy of `index` held across the VM's call, in memory the first time round and an int after, which refused the
            // loop's region at the way out of SET_INDEX). WW_RESUME_MIXED_AS_BEFORE=1: as before.
            static const bool mixedAsBefore = std::getenv("WW_RESUME_MIXED_AS_BEFORE") != nullptr;
            if (!mixedAsBefore)
                for (auto& [e, st] : nextComeBack)
                    for (auto& [slot, k] : st.kinds) {
                        const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
                        if ((w & kMem) != 0 && w != kMem && (w & ~(kMem | kInt | kFloat | kByte)) == 0) k.bits = static_cast<uint16_t>((k.bits & kEntry) | kMem);
                    }
            for (auto c = nextComeBack.begin(); c != nextComeBack.end();) {
                if (!more.count(c->first)) c = nextComeBack.erase(c);
                else ++c;
            }
            bool same = more == entries && nextComeBack.size() == comeBack.size();
            for (const auto& [e, st] : nextComeBack) {
                auto old = comeBack.find(e);
                same = same && old != comeBack.end() && sameState(old->second, st);
            }
            if (same && !warm) break;
            if (same) coldNext = true;           // settled from what the last round found: checked from nothing known
            else if (round >= kRounds - 1) refuse("what is known where the VM comes back in does not settle");
            entries = std::move(more);
            comeBack = nextComeBack;
        }
        // The VM's work inside an inner loop: that loop's own region, made as it starts, leaves for
        // it with a few registers to load again; this one would load all of its own each time
        // round the inner loop (Path.flatten's whole loop, once it settled, 35 ms to 41).
        // (Not one the counts saw never run, 0.9.50277: a branch no way through has taken, which costs nothing until it is: GridPane.tracks's
        // `GridPane.distributeDeficit(...)` for a cell spanning several columns, in a grid with none, which kept the loop out of the
        // function's region, and so every call of the function a way out of its callers. WW_COLD_ISLANDS_REFUSE=1: refused, as before.)
        static const bool coldRefuse = std::getenv("WW_COLD_ISLANDS_REFUSE") != nullptr;
        for (size_t j = 0; j < ins.size(); j++) {
            if (ins[j].op != Op::Loop || !in[j].known) continue;
            const auto t = index.find(static_cast<uint32_t>(i32(ins[j], 0)));
            if (t == index.end() || t->second <= 0) continue;
            for (size_t k = static_cast<size_t>(t->second); k <= j; k++)
                if (in[k].known && results[k].island && !results[k].ends && (coldRefuse || (perRound(k) != 0 && !neverRanInLoop(k, ins[static_cast<size_t>(t->second)].at))) &&
                    !(function && (calls.count(static_cast<int>(k)) != 0 || likelyCalls.count(static_cast<int>(k)) != 0))) {
                    if (const char* d = std::getenv("WW_DUMP_NATIVE"); d != nullptr && f.name == d)
                        std::fprintf(stderr, "== %s: the VM's %s at %u inside the loop at %u (run %.3f a round)\n", f.name.c_str(), opName(ins[k].op), ins[k].at,
                                     ins[static_cast<size_t>(t->second)].at, perRound(k));
                    vmLoop = {t->second, static_cast<int>(j)};
                    refuse("the VM's work inside an inner loop, which has a region of its own");
                }
        }
        // No way in at an island: the VM runs it as it comes to it. (Its ways there within the
        // region, made as to a way in, still write back and load: so it may stay one.)
        for (auto e = entries.begin(); e != entries.end();) {
            if (*e != 0 && (!in[static_cast<size_t>(*e)].known || results[static_cast<size_t>(*e)].island)) e = entries.erase(e);
            else ++e;
        }
        // Nor where the region would do next to nothing before its next way out (2026-12-03: toww's runFast, a bool
        // set before a TRY_BEGIN, a field read before a call, each guest instruction): the VM does that little itself
        // and goes on into the region where it next comes back; a way in and out costs more than a step or two.
        for (auto e = entries.begin(); e != entries.end();) {
            if (*e != 0 && !seeds.count(*e) && littleBeforeLeaving(*e)) e = entries.erase(e);
            else ++e;
        }
        // (Not where it is a whole function's head that is a call the SSA tier makes itself, which functionHead takes as a
        // start: 2026-12-06, toww's performArith, `type.apply(...)` first. WW_HEAD_CALL_REFUSED=1: as before.)
        static const bool headCallRefused = std::getenv("WW_HEAD_CALL_REFUSED") != nullptr;
        if (results[0].island && (headCallRefused || !function || calls.count(0) == 0)) refuse("its first instruction is the VM's");
        // The steps, made once, from the states the analysis settled on.
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known) results[i] = transfer(static_cast<int>(i), in[i]);
        madeWhereMoved();
        bytesAtOnce();
        // What each way out writes back.
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known)
                for (ExitPoint& e : results[i].exits) {
                    e.stores = stores(e.state, e.at, e.bad);
                    e.stores.insert(e.stores.end(), e.also.begin(), e.also.end());
                    if (!e.bad.empty()) refuse(e.bad);
                }
    }

    // ---- Values made where they are moved to, and none written for nothing ----

    // A value made in memory, then moved down by one POP_UNDER or more (the end of a body put in
    // place: `val c = grid[x, y]` is an item copied out, then moved over the body's receiver and
    // indexes, and over Image's as well for `image[x, y]`; `image[x, y].red` a Ref to it, read
    // through), is made where it ends up: the step
    // that makes it, the last of its instruction, writes the slot the last move takes it to, and
    // the moves (a copyslot each, nothing else) go. Only where each POP_UNDER is come to from the
    // instruction before alone, so that nothing reads the slot in between; the slot moved from
    // is above the stack's top after, which nothing reads.
    static bool madeAt(const LOp& l, int64_t& slot) {
        if (l.stem == "idxsm") slot = (static_cast<uint64_t>(l.slot2) >> 8) & 0xFFFFFF;
        else if (l.stem == "mksm") slot = static_cast<int64_t>(static_cast<uint64_t>(l.slot2) & 0xFFFFFFFF);
        else if (l.stem == "getpv" || l.stem == "iref") slot = l.slot2;
        else return false;
        return true;
    }
    static void makeAt(LOp& l, int64_t slot) {
        const uint64_t was = static_cast<uint64_t>(l.slot2), to = static_cast<uint64_t>(slot);
        if (l.stem == "idxsm") l.slot2 = static_cast<int64_t>((was & ~(0xFFFFFFull << 8)) | to << 8);
        else if (l.stem == "mksm") l.slot2 = static_cast<int64_t>((was & ~0xFFFFFFFFull) | to);
        else l.slot2 = slot;
    }
    void madeWhereMoved() {
        std::vector<int> into(ins.size(), 0);
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known)
                for (const Edge& e : results[i].edges)
                    if (e.to >= 0 && static_cast<size_t>(e.to) < ins.size()) into[static_cast<size_t>(e.to)]++;
        for (size_t j = 0; j + 1 < ins.size(); j++) {
            const Result& made = results[j];
            if (!in[j].known || made.island || made.ops.empty() || !made.fallsThrough || made.fallExit >= 0) continue;
            int64_t at;
            if (!madeAt(made.ops.back(), at)) continue;
            std::vector<size_t> moves;
            int64_t to = at;
            for (size_t k = j + 1; k < ins.size(); k++) {
                const Result& r = results[k];
                if (ins[k].op != Op::PopUnder || !in[k].known || r.island || into[k] != 1 || entries.count(static_cast<int>(k)) ||
                    resumed.count(static_cast<int>(k)) || r.ops.size() != 1 || r.ops[0].stem != "copyslot" || r.ops[0].slot2 != to ||
                    !r.fallsThrough || r.fallExit >= 0)
                    break;
                to = r.ops[0].slot;
                moves.push_back(k);
            }
            if (moves.empty()) continue;
            makeAt(results[j].ops.back(), to);
            for (size_t m : moves) results[m].ops.clear();
        }
        // And a value written to a slot (a copy, a null) that the POP right after takes off, come
        // to from there alone: written for nothing (`a[i] = v`'s value, a body's null, as a
        // statement), so not written.
        for (size_t j = 0; j + 1 < ins.size(); j++) {
            Result& wrote = results[j];
            const size_t k = j + 1;
            if (!in[j].known || wrote.island || wrote.ops.empty() || !wrote.fallsThrough || wrote.fallExit >= 0) continue;
            const LOp& last = wrote.ops.back();
            const bool plain = last.stem == "copyslot" || last.stem == "setnull" || last.stem == "settrue" || last.stem == "setfalse" || last.stem == "setch" || last.stem == "setraw";
            if (!plain || last.exit >= 0 || last.jumpTo >= 0 || last.jumpExit >= 0) continue;
            if (ins[k].op != Op::Pop || !in[k].known || results[k].island || into[k] != 1 || entries.count(static_cast<int>(k)) ||
                resumed.count(static_cast<int>(k)) || !results[k].ops.empty() || in[k].top - 1 != last.slot)
                continue;
            wrote.ops.pop_back();
        }
    }

    // ---- A value's bytes read as one int ----

    // `c.red.toInt() | c.green.toInt() << 8 | c.blue.toInt() << 16 | c.alpha.toInt() << 24`
    // (2026-11-14, an Image's hashCode): byte fields of one value at offsets one after another,
    // each shifted 8 bits further, put together with |. Where steps do that one right after another
    // in a straight run of instructions, each run of bytes is read at once (valph, valpw, valpi: 2,
    // 4 or 8 bytes), shifted where it goes and |'d in: three steps or fewer for each run, where
    // each byte took three. The register they are put together in starts with the first byte (a
    // shift of it allowed); each further byte is read into another register, shifted, and |'d in,
    // and that other register holds nothing wanted after. A read that fails leaves at the first
    // read's way out, where the VM reads them all again (reading a field changes nothing).
    void bytesAtOnce() {
        std::vector<int> into(ins.size(), 0);
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known)
                for (const Edge& e : results[i].edges)
                    if (e.to >= 0 && static_cast<size_t>(e.to) < ins.size()) into[static_cast<size_t>(e.to)]++;
        auto plainSteps = [&](size_t k) {
            for (const LOp& l : results[k].ops)
                if (l.jumpTo >= 0 || l.jumpExit >= 0) return false;
            return true;
        };
        for (size_t j = 0; j < ins.size();) {
            if (!in[j].known || results[j].island || !plainSteps(j)) {
                j++;
                continue;
            }
            // A straight run: each instruction falling into the next, come to from there alone.
            size_t e = j;
            while (e + 1 < ins.size() && results[e].fallsThrough && results[e].fallExit < 0 && in[e + 1].known && !results[e + 1].island &&
                   into[e + 1] == 1 && !entries.count(static_cast<int>(e + 1)) && !resumed.count(static_cast<int>(e + 1)) && plainSteps(e + 1))
                e++;
            std::vector<std::pair<size_t, size_t>> flat;  // (instruction, step)
            for (size_t k = j; k <= e; k++)
                for (size_t o = 0; o < results[k].ops.size(); o++) flat.emplace_back(k, o);
            fuseBytes(flat);
            j = e + 1;
        }
    }
    struct ByteRun {
        int64_t value, cls, id, offset, count, shift;
    };
    void fuseBytes(const std::vector<std::pair<size_t, size_t>>& flat) {
        auto at = [&](size_t p) -> LOp& { return results[flat[p].first].ops[flat[p].second]; };
        auto byteRead = [&](const LOp& l) { return l.stem == "valpb" && l.named.size() == 1 && l.named[0].cls == CI; };
        std::set<std::pair<size_t, size_t>> gone;
        std::map<std::pair<size_t, size_t>, std::vector<LOp>> instead;
        for (size_t p = 0; p < flat.size();) {
            if (!byteRead(at(p))) {
                p++;
                continue;
            }
            const LOp first = at(p);
            const Reg into = first.named[0];
            auto runOf = [&](const LOp& l) {
                const uint64_t what = static_cast<uint64_t>(l.slot2);
                return ByteRun{l.slot, l.ki, static_cast<int64_t>(what >> 32), static_cast<int64_t>(what & 0xFFFFFFFF), 1, 0};
            };
            std::vector<ByteRun> runs{runOf(first)};
            size_t q = p + 1;
            if (q < flat.size() && at(q).stem == "shlik" && at(q).named.size() == 2 && at(q).named[0] == into && at(q).named[1] == into && at(q).ki > 0 &&
                at(q).ki < 64)
                runs[0].shift = at(q).ki, q++;
            Reg other{0, CI};
            bool otherSet = false;
            size_t pieces = 0;
            for (;;) {
                // A piece: a byte read into the other register, maybe shifted, then |'d in.
                size_t u = q;
                if (u >= flat.size() || !byteRead(at(u)) || at(u).named[0] == into || (otherSet && !(at(u).named[0] == other))) break;
                const Reg t = at(u).named[0];
                ByteRun piece = runOf(at(u));
                u++;
                if (u < flat.size() && at(u).stem == "shlik" && at(u).named.size() == 2 && at(u).named[0] == t && at(u).named[1] == t && at(u).ki > 0 &&
                    at(u).ki < 64)
                    piece.shift = at(u).ki, u++;
                if (u >= flat.size() || at(u).stem != "ori" || at(u).named.size() != 2 || !(at(u).named[0] == into) || !(at(u).named[1] == t)) break;
                u++;
                other = t, otherSet = true;
                ByteRun& last = runs.back();
                if (piece.value == last.value && piece.cls == last.cls && piece.id == last.id && piece.offset == last.offset + last.count &&
                    piece.shift == last.shift + 8 * last.count && last.count < 8)
                    last.count++;
                else
                    runs.push_back(piece);
                pieces++;
                q = u;
            }
            bool worth = false;
            for (const ByteRun& run : runs) worth = worth || run.count > 1;
            // The other register holds nothing wanted after: a slot of the stack above its top
            // once the last instruction of these is done.
            const size_t lastIns = flat[q - 1].first;
            if (!worth || pieces == 0 || lastIns + 1 >= ins.size() || other.slot < in[lastIns + 1].top) {
                p = q > p + 1 ? q : p + 1;
                continue;
            }
            // Each run as reads of 8, 4, 2 or 1 bytes.
            std::vector<LOp> made;
            bool firstRead = true;
            for (const ByteRun& run : runs) {
                int64_t offset = run.offset, left = run.count, shift = run.shift;
                while (left > 0) {
                    const int64_t n = left >= 8 ? 8 : left >= 4 ? 4 : left >= 2 ? 2 : 1;
                    const Reg reg = firstRead ? into : other;
                    LOp read = first;
                    read.stem = n == 8 ? "valpi" : n == 4 ? "valpw" : n == 2 ? "valph" : "valpb";
                    read.named = {reg}, read.uses = {}, read.defs = {reg};
                    read.slot = run.value, read.ki = run.cls;
                    read.slot2 = static_cast<int64_t>(static_cast<uint64_t>(run.id) << 32 | static_cast<uint64_t>(offset));
                    made.push_back(read);
                    if (shift != 0) {
                        LOp sh;
                        sh.stem = "shlik", sh.named = {reg, reg}, sh.uses = {reg}, sh.defs = {reg}, sh.ki = shift;
                        made.push_back(sh);
                    }
                    if (!firstRead) {
                        LOp o;
                        o.stem = "ori", o.named = {into, other}, o.uses = {into, other}, o.defs = {into};
                        made.push_back(o);
                    }
                    firstRead = false;
                    offset += n, left -= n, shift += 8 * n;
                }
            }
            for (size_t k = p; k < q; k++) gone.insert(flat[k]);
            instead[flat[p]] = made;
            p = q;
        }
        if (gone.empty()) return;
        // Each instruction's steps again: the reads where the first was, the rest gone.
        std::set<size_t> touched;
        for (const auto& g : gone) touched.insert(g.first);
        for (size_t k : touched) {
            std::vector<LOp> kept;
            for (size_t o = 0; o < results[k].ops.size(); o++) {
                const std::pair<size_t, size_t> here{k, o};
                if (auto put = instead.find(here); put != instead.end()) kept.insert(kept.end(), put->second.begin(), put->second.end());
                else if (!gone.count(here)) kept.push_back(results[k].ops[o]);
            }
            results[k].ops = std::move(kept);
        }
    }

    // ---- Neighbouring items read as one span ----

    // `val p = px[i]; val q = px[i + 1]` and then p's bytes and q's put together into one int,
    // q's above p's (2026-11-15, an Image's hashCode, two pixels a word): from a list looked at
    // once, item i a Ref in p's slot and item i + 1 one in q's, then (bytesAtOnce's) each read
    // whole, q's shifted up by its width and |'d in. Where items are 1, 2 or 4 bytes wide, that
    // is one read of 2, 4 or 8 bytes at item i (hidxp2h, hidxp2w, hidxp2i), both indexes checked
    // at once, made where p's Ref was; neither Ref is made. Only where nothing reads p's slot or
    // q's after: no step of the region but these names either, none is the VM's, and each way
    // out of the loop leaves both above the stack's top. Between the read and the last step it
    // stands for, nothing kept leaves for the VM (which would find p and q unmade): i + 1, made
    // for q's index, goes where nothing else reads it, and otherwise can no longer overflow (the
    // read found item i + 1). A read that fails leaves where p's Ref was made: the VM reads both.
    bool twoItemsAtOnce() {
        if (templates > 0) return false;
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known && (results[i].island || results[i].ends)) return false;
        std::vector<int> into(ins.size(), 0);
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known)
                for (const Edge& e : results[i].edges)
                    if (e.to >= 0 && static_cast<size_t>(e.to) < ins.size()) into[static_cast<size_t>(e.to)]++;
        auto plainSteps = [&](size_t k) {
            for (const LOp& l : results[k].ops)
                if (l.jumpTo >= 0 || l.jumpExit >= 0) return false;
            return true;
        };
        bool changed = false;
        for (size_t j = 0; j < ins.size();) {
            if (!in[j].known || !plainSteps(j)) {
                j++;
                continue;
            }
            size_t e = j;
            while (e + 1 < ins.size() && results[e].fallsThrough && results[e].fallExit < 0 && in[e + 1].known && into[e + 1] == 1 &&
                   !entries.count(static_cast<int>(e + 1)) && !resumed.count(static_cast<int>(e + 1)) && plainSteps(e + 1))
                e++;
            for (bool again = true; again;) {
                std::vector<std::pair<size_t, size_t>> flat;
                for (size_t k = j; k <= e; k++)
                    for (size_t o = 0; o < results[k].ops.size(); o++) flat.emplace_back(k, o);
                again = false;
                for (size_t p = 0; p < flat.size() && !again; p++)
                    if (twoItemsFrom(flat, p)) again = changed = true;
            }
            j = e + 1;
        }
        return changed;
    }
    // Whether step `l` may read or write slot `slot` in memory, in any of the ways a step names
    // one (a register is not its slot: loads and stores name the slot as `slot`).
    static bool names(const LOp& l, int slot) {
        const uint64_t w = static_cast<uint64_t>(l.slot2), s = static_cast<uint64_t>(slot);
        return l.slot == slot || l.slot2 == slot || (w & 0xFFFFFF) == s || ((w >> 8) & 0xFFFFFF) == s || (w & 0xFFFFFFFF) == s ||
               ((w >> 24) & 0xFFFF) == s;
    }
    // Whether step `l` reads or writes register `r`.
    static bool touches(const LOp& l, const Reg& r) {
        for (const auto* regs : {&l.named, &l.uses, &l.defs})
            if (std::find(regs->begin(), regs->end(), r) != regs->end()) return true;
        return false;
    }
    bool twoItemsFrom(const std::vector<std::pair<size_t, size_t>>& flat, size_t p) {
        auto at = [&](size_t x) -> LOp& { return results[flat[x].first].ops[flat[x].second]; };
        const LOp& first = at(p);
        if (first.stem != "hiref" || first.named.size() != 1 || first.named[0].cls != CI) return false;
        const Reg counter = first.named[0];
        const int64_t list = first.slot;
        const int pSlot = static_cast<int>(first.slot2);
        // The index may be a copy of the counter made just before (`px[i]` reads i pushed), and
        // i + 1 made from the counter itself.
        Reg alias = counter;
        for (size_t x = p; x-- > 0;) {
            const LOp& l = at(x);
            if (std::find(l.defs.begin(), l.defs.end(), counter) == l.defs.end()) continue;
            if (l.stem == "movi" && l.named.size() == 2 && l.named[0] == counter && l.named[1].cls == CI) {
                alias = l.named[1];
                for (size_t y = x + 1; y < p; y++)
                    if (std::find(at(y).defs.begin(), at(y).defs.end(), alias) != at(y).defs.end()) alias = counter;
            }
            break;
        }
        // i + 1 into another register, then item i + 1's Ref (its index that register, or a copy
        // of it made after: `val j = i + 1; val q = px[j]`). Neither i nor the index read for p
        // written before i + 1 is made (after, they may be: `px[j]` pushes j where i was).
        size_t plus = 0, second = 0;
        std::optional<Reg> plusCopy;
        for (size_t x = p + 1; x < flat.size() && second == 0; x++) {
            const LOp& l = at(x);
            if (plus == 0) {
                if (l.stem == "addik" && l.ki == 1 && l.named.size() == 2 && (l.named[1] == counter || l.named[1] == alias)) {
                    plus = x;
                    continue;
                }
                const bool recopied = l.stem == "movi" && l.named.size() == 2 && l.named[0] == counter && l.named[1] == alias && !(alias == counter);
                for (const Reg& d : l.defs)
                    if (d == alias || (d == counter && !recopied)) return false;
                continue;
            }
            const Reg plusReg = at(plus).named[0];
            if (l.stem == "hiref" && l.slot == list && l.named.size() == 1 && (l.named[0] == plusReg || (plusCopy && l.named[0] == *plusCopy)) &&
                l.slot2 != pSlot) {
                second = x;
                continue;
            }
            for (const Reg& d : l.defs) {
                if (d == plusReg) return false;
                if (plusCopy && d == *plusCopy) plusCopy.reset();
            }
            if (!plusCopy && l.stem == "movi" && l.named.size() == 2 && l.named[1] == plusReg && l.named[0].cls == CI) plusCopy = l.named[0];
        }
        if (second == 0) return false;
        const int qSlot = static_cast<int>(at(second).slot2);
        const Reg plusReg = at(plus).named[0];
        // p's bytes read whole, then q's, shifted up by the width, |'d in.
        size_t read = 0;
        for (size_t x = second + 1; x + 3 < flat.size() && read == 0; x++)
            if (at(x).stem.rfind("hvalp", 0) == 0 && at(x).slot == pSlot) read = x;
        if (read == 0) return false;
        const LOp &rp = at(read), &rq = at(read + 1), &sh = at(read + 2), &orr = at(read + 3);
        auto sizeOf = [](const std::string& s) { return s == "hvalpb" ? 1 : s == "hvalph" ? 2 : s == "hvalpw" ? 4 : 0; };
        const int size = sizeOf(rp.stem);
        if (size == 0 || rq.stem != rp.stem || rq.slot != qSlot || rp.ki != list || rq.ki != list || rp.slot2 != rq.slot2 || rp.named.size() != 1 ||
            rq.named.size() != 1 || rp.named[0].cls != CI || rq.named[0].cls != CI || rp.named[0] == rq.named[0])
            return false;
        const uint64_t what = static_cast<uint64_t>(rp.slot2);
        if ((what & 0xFFFF) != 0 || ((what >> 16) & 0xFFFF) != static_cast<uint64_t>(size)) return false;  // the whole item, from its start
        const Reg into = rp.named[0], other = rq.named[0];
        if (sh.stem != "shlik" || sh.named.size() != 2 || !(sh.named[0] == other) || !(sh.named[1] == other) || sh.ki != 8 * size) return false;
        if (orr.stem != "ori" || orr.named.size() != 2 || !(orr.named[0] == into) || !(orr.named[1] == other)) return false;
        // The other register holds nothing wanted after: above the stack's top once these are done.
        const size_t lastIns = flat[read + 3].first;
        if (lastIns + 1 >= ins.size() || other.slot < in[lastIns + 1].top) return false;
        // Nothing else names p's slot or q's, anywhere in the region, nor on any way out.
        std::set<std::pair<size_t, size_t>> ours{flat[p], flat[second], flat[read], flat[read + 1]};
        std::set<std::pair<size_t, size_t>> keeps;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (size_t o = 0; o < results[i].ops.size(); o++) {
                const LOp& l = results[i].ops[o];
                if (ours.count({i, o}) || (!names(l, pSlot) && !names(l, qSlot))) continue;
                if (l.stem == "keepl" && (l.slot == pSlot || l.slot == qSlot)) {
                    keeps.insert({i, o});
                    continue;
                }
                return false;
            }
            for (const ExitPoint& x : results[i].exits) {
                for (LOp l : x.stores) {  // what it writes (`slot`) is the VM's value; what it reads
                    l.slot = -1;
                    if (names(l, pSlot) || names(l, qSlot)) return false;
                }
                if (!index.count(x.at) && x.state.top > std::min(pSlot, qSlot)) return false;  // out of the loop, p or q still there
            }
        }
        for (const LOp& l : prologue)
            if (names(l, pSlot) || names(l, qSlot)) return false;
        for (const auto& k : keeps)
            if (k < flat[p] || k > flat[read + 3]) return false;
        // Between the read (where p's Ref was) and the last step it stands for: nothing kept
        // leaves for the VM or touches the register read into; i + 1 dropped where nothing reads
        // it before it is written again, otherwise one that cannot overflow.
        bool plusDropped = false;
        for (size_t x = plus + 1; x < flat.size(); x++) {
            const LOp& l = at(x);
            if (x == second || keeps.count(flat[x])) continue;
            if (x == read) {
                plusDropped = plusReg == into;
                break;
            }
            if (std::find(l.uses.begin(), l.uses.end(), plusReg) != l.uses.end() || l.exit >= 0) break;
            if (std::find(l.defs.begin(), l.defs.end(), plusReg) != l.defs.end()) {
                plusDropped = true;
                break;
            }
        }
        if (!plusDropped && plusReg == into) return false;
        // Where something kept between uses the register read into (a slot of the stack used
        // again: `val j = i + 1; val q = px[j]`), the read goes into the scratch register, moved
        // across where the last step it stands for was.
        const Reg scratch{kScratchI, CI};
        bool viaScratch = false;
        for (size_t x = p + 1; x <= read + 3; x++) {
            if ((x == plus && plusDropped) || x == second || (x >= read && x <= read + 3) || keeps.count(flat[x])) continue;
            const LOp& l = at(x);
            if (x != plus && (l.exit >= 0 || l.jumpTo >= 0 || l.jumpExit >= 0)) return false;
            if (touches(l, scratch)) return false;
            if (touches(l, into)) viaScratch = true;
        }
        // Made: the read where p's Ref was.
        const Reg to = viaScratch ? scratch : into;
        LOp two = first;
        two.stem = size == 4 ? "hidxp2i" : size == 2 ? "hidxp2w" : "hidxp2h";
        two.named = {to, counter}, two.uses = {counter}, two.defs = {to};
        two.slot = list, two.slot2 = size, two.ki = 0;
        LOp moved;
        moved.stem = "movi", moved.named = {into, scratch}, moved.uses = {scratch}, moved.defs = {into};
        std::set<std::pair<size_t, size_t>> gone{flat[second], flat[read], flat[read + 1], flat[read + 2], flat[read + 3]};
        gone.insert(keeps.begin(), keeps.end());
        if (plusDropped) gone.insert(flat[plus]);
        else {
            LOp& l = at(plus);
            l.stem = "waddik", l.exit = -1;
        }
        std::set<size_t> touched{flat[p].first};
        for (const auto& g : gone) touched.insert(g.first);
        for (size_t k : touched) {
            std::vector<LOp> kept;
            for (size_t o = 0; o < results[k].ops.size(); o++) {
                const std::pair<size_t, size_t> here{k, o};
                if (here == flat[p]) kept.push_back(two);
                else if (here == flat[read + 3] && viaScratch) kept.push_back(moved);
                else if (!gone.count(here)) kept.push_back(results[k].ops[o]);
            }
            results[k].ops = std::move(kept);
        }
        return true;
    }

    // ---- Lists and fields looked at once ----

    // In a region where nothing is the VM's, nothing can change where a list's items are or how
    // many there are, and it is entered afresh after each way out: each list read or written by
    // index is looked at once as it starts (its kind, its core, its items), and each read and
    // write then checks the index alone. A list as entered, never written in the region, its
    // slot's own or the one a copy of it is of, or one a field looked at once holds; at most
    // kRegionLists of them.
    std::vector<LOp> prologue;
    // Looked at where the VM's only work is the way to a return or a throw, which leaves the
    // region for good: no loop made ahead then.
    bool lookedBeforeEnds = false;
    // The VM does something in the loop and comes back: each way in runs the prologue too.
    bool relookAtWays = false;

    // Whether slot `root` is as entered everywhere in the region: never written in it, and on the stack at every way in.
    // (2026-12-07: SequenceMatcher.longestMatch's loop region, entered at its RANGE_NEXT with 13 slots and again past
    // the VM's BUILD_MAP of `next` into slot 14 and its ITER_INIT; slot 14 looked at once as a list (lookw) at every way
    // in, the first too, where it held what an earlier frame left there: a native context's stack address, read as an
    // object where its low byte was 4, and its null pointer followed. tests/diff.ww, 1 run in 15 once the VM's own
    // stack frame had moved.)
    bool untouched(int root) const {
        for (int e : entries)
            if (!in[static_cast<size_t>(e)].known || root >= in[static_cast<size_t>(e)].top) return false;
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known && !(in[i].kind(root).bits == kEntry && (!results[i].fallsThrough || results[i].after.kind(root).bits == kEntry)))
                return false;
        return true;
    }

    // In such a region, too, a field that no step writes (by its name, of any object: SET_PROP's
    // setpi and setpf, the only steps that write a field) of an object the region never changes
    // (a slot as entered, never written in it, or what another such field holds: `image.cells`,
    // then its `cells`) is the same each time round. Each is read once as the region starts
    // (lookp, lookph: as getpv reads it, into the context's `held`), and each read of it then
    // takes it from there with nothing checked but its kind (hgetpi, hgetpf, hgetpv). Another
    // thread changes nothing meanwhile: one waiting stops the loop at its end, and the region is
    // entered afresh.
    //
    // A field the region writes, where every step that reads or writes a field of that name does
    // so of the one object (2026-11-12: an image's changed rectangle, which `image[x, y] = c`
    // widens for each pixel), is held the same way, looked at as one that may be written as SET_PROP
    // writes it (lookpw, lookpwh: its object its core's own, the field a number of no other kind
    // or set once); each read and write of it is of what is held (hsetpi, hsetpf), and each way
    // out writes it back (putp) before the VM goes on. Nothing reads it meanwhile: no other step
    // reads a field of its name, the VM does nothing in the region, and another thread looks only
    // once the loop has stopped. So a loop that sets many pixels writes the rectangle once.
    //
    // At most kRegionFields of them. `heldBy`: each getpv's instruction looked at so, and where
    // its field is held.
    void lookAtFieldsOnce(std::map<int, int>& heldBy) {
        // (And those written whole, setpv and setpc, which no held field is put back by: none of their name held,
        // 2026-12-03, a test's `k.prevOp` read the field as it was before the loop.)
        std::vector<const ObjString*> written, writtenWhole;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops)
                if (l.stem == "setpi" || l.stem == "setpf" || l.stem == "setpv" || l.stem == "setpc" || l.stem == "setpb") {
                    if (l.field == nullptr) return;  // a field not known by its name: none looked at
                    (l.stem == "setpv" || l.stem == "setpc" || l.stem == "setpb" ? writtenWhole : written).push_back(l.field);
                }
        }
        auto among = [](const std::vector<const ObjString*>& names, const ObjString* name) {
            for (const ObjString* w : names)
                if (w == name || w->utf8() == name->utf8()) return true;
            return false;
        };
        auto writes = [&](const ObjString* name) { return among(written, name); };
        // (source, field) -> where it is held; a source >= 0 a slot, else -2 - k for held k.
        std::map<std::pair<int, std::string>, int> held;
        std::map<int, bool> asEntered;
        // A field written: each step of its name, and the object each is of (-1: not known).
        std::map<std::string, std::vector<std::pair<LOp*, int>>> changed;
        auto sourceOf = [&](size_t i, const LOp& l) -> int {
            const int slot = static_cast<int>(l.slot);
            const K k = in[i].kind(slot);
            int source = -1;
            if (k.bits == kEntry) {
                source = slot;
            } else if ((inMemory(k) || (k.bits & ~kCopies) == 0) && k.src >= 0) {
                source = k.src;
            } else if (const Fact* known = factOf(in[i], slot); known != nullptr && known->from >= 0) {
                if (auto h = heldBy.find(known->from); h != heldBy.end()) source = -2 - h->second;
            }
            if (source >= 0) {
                auto e = asEntered.find(source);
                if (e == asEntered.end()) e = asEntered.emplace(source, untouched(source)).first;
                if (!e->second) source = -1;
            }
            return source;
        };
        auto holding = [&](int source, const LOp& l, bool changes) -> int {
            const auto key = std::make_pair(source, l.field->utf8());
            auto found = held.find(key);
            if (found != held.end()) return found->second;
            if (static_cast<int>(held.size()) == kRegionFields) return -1;
            found = held.emplace(key, static_cast<int>(held.size())).first;
            LOp look;
            look.stem = std::string(changes ? "lookpw" : "lookp") + (source >= 0 ? "" : "h");
            look.slot = source >= 0 ? source : -2 - source;
            look.ki = l.ki;  // the place's cache: where the field is in an object of its layout
            if (!changes) look.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(l.field));  // (its name, for another layout: fieldAt)
            look.slot2 = found->second;
            prologue.push_back(look);
            return found->second;
        };
        // Where the VM comes back into the region (relookAtWays), each way in looks at every field held again: one
        // read fewer times than the region is come back into costs more than its reads would (2026-12-03: toww's
        // runFast, four ways in each guest instruction, thirteen fields held, 1.05 s to 1.43). There a field is held
        // only where that pays: read more often than the region has ways back in, or in a loop with no way out to
        // the VM in it, or one whose object a list step in such a loop reads, or that another held field is of.
        std::set<size_t> worth;
        size_t ways = 0;
        if (relookAtWays) {
            for (size_t i = 0; i < ins.size(); i++)
                if (in[i].known && results[i].island && !results[i].ends) ways++;
            std::vector<bool> calm(ins.size(), false);
            for (size_t e = 0; e < ins.size(); e++) {
                if (!in[e].known || ins[e].op != Op::Loop || results[e].ops.empty()) continue;
                const int h = results[e].ops.back().jumpTo;
                if (h < 0 || static_cast<size_t>(h) >= e) continue;
                bool none = true;
                for (size_t i = static_cast<size_t>(h); i <= e && none; i++) none = !(in[i].known && results[i].island);
                if (none)
                    for (size_t i = static_cast<size_t>(h); i <= e; i++) calm[i] = true;
            }
            auto listStep = [](const std::string& s) {
                return s.rfind("idx", 0) == 0 || s.rfind("push", 0) == 0 || s == "setf" || s == "setwi" || s == "setwb" || s == "setbool" ||
                       s == "setsm" || s == "iref" || s == "iterref" || s == "placei" || s == "setitem";
            };
            std::set<int> listsOf;  // getpv's instructions whose value a list step in a calm loop reads
            for (size_t i = 0; i < ins.size(); i++) {
                if (!in[i].known || !calm[i]) continue;
                for (const LOp& l : results[i].ops)
                    if (listStep(l.stem))
                        if (const Fact* known = factOf(in[i], static_cast<int>(l.slot)); known != nullptr && known->from >= 0) listsOf.insert(known->from);
            }
            // As the pass below holds them, each (source, field) and the instructions reading it, all held.
            std::map<std::pair<int, std::string>, int> index;
            std::vector<std::vector<size_t>> readers;
            std::vector<bool> pays;
            std::vector<int> of;  // the field held this one is of, or -1
            for (size_t i = 0; i < ins.size(); i++) {
                if (!in[i].known) continue;
                for (const LOp& l : results[i].ops) {
                    if (l.stem != "getpi" && l.stem != "getpf" && l.stem != "getpv") continue;
                    if (l.stem == "getpv" && l.kf != 0) continue;  // (a Ref taken, 0.9.50277: lookp holds none)
                    if (l.field == nullptr || writes(l.field)) continue;
                    const int source = sourceOf(i, l);
                    if (source == -1) continue;
                    const auto [at, added] = index.emplace(std::make_pair(source, l.field->utf8()), static_cast<int>(index.size()));
                    if (added) {
                        readers.emplace_back();
                        pays.push_back(false);
                        of.push_back(source <= -2 ? -2 - source : -1);
                    }
                    const int k = at->second;
                    readers[static_cast<size_t>(k)].push_back(i);
                    if (calm[i] || (l.stem == "getpv" && listsOf.count(static_cast<int>(i)))) pays[static_cast<size_t>(k)] = true;
                    if (l.stem == "getpv") heldBy[static_cast<int>(i)] = k;
                }
            }
            for (size_t k = readers.size(); k-- > 0;) {
                if (readers[k].size() > ways) pays[k] = true;
                if (pays[k] && of[k] >= 0) pays[static_cast<size_t>(of[k])] = true;
            }
            for (size_t k = 0; k < readers.size(); k++)
                if (pays[k]) worth.insert(readers[k].begin(), readers[k].end());
            heldBy.clear();
        }
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (LOp& l : results[i].ops) {
                const bool reads = l.stem == "getpi" || l.stem == "getpf" || l.stem == "getpv";
                if (l.stem == "getpv" && l.kf != 0) continue;  // (a Ref taken, 0.9.50277: lookp holds none)
                if (!reads && l.stem != "setpi" && l.stem != "setpf") continue;
                if (l.field == nullptr || among(writtenWhole, l.field)) continue;
                if (writes(l.field)) {
                    changed[l.field->utf8()].emplace_back(&l, sourceOf(i, l));
                    continue;
                }
                if (relookAtWays && !worth.count(i)) continue;
                const int source = sourceOf(i, l);
                if (source == -1) continue;
                const int k = holding(source, l, false);
                if (k < 0) continue;
                if (l.stem == "getpv") heldBy[static_cast<int>(i)] = k;
                l.stem = "h" + l.stem;
                l.slot = k;
            }
        }
        std::vector<int> putBack;
        for (auto& [name, steps] : changed) {
            const int source = steps[0].second;
            bool one = source != -1;
            for (const auto& [l, s] : steps) one = one && s == source;
            if (!one || (relookAtWays && steps.size() <= ways)) continue;
            const int k = holding(source, *steps[0].first, true);
            if (k < 0) continue;
            for (auto& [l, s] : steps) {
                l->stem = "h" + l->stem;
                l->slot = k;
            }
            putBack.push_back(k);
        }
        if (putBack.empty()) return;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (ExitPoint& e : results[i].exits)
                for (int k : putBack) {
                    LOp put;
                    put.stem = "putp";
                    put.slot = k;
                    e.stores.push_back(put);
                }
        }
    }

    // The steps adding to a list may have the VM make room in it (roomMade, 2026-11-16): ret 1 where
    // the region looks at no list once; 2 where it does (2026-12-05), room then made only in a list
    // whose block none of the looks keeps: a list looked at keeps its block's address in the
    // context, which the same list in another slot, grown, would leave behind. (Fields looked at
    // keep values, not blocks.)
    void allowRoom() {
        int64_t ret = 1;
        for (const LOp& look : prologue)
            if (look.stem.rfind("look", 0) == 0 && look.stem.rfind("lookp", 0) != 0 && look.stem != "lookadd") ret = 2;  // (lookadd keeps a pack, no block)
        for (Result& res : results)
            for (LOp& l : res.ops)
                if (l.stem.rfind("push", 0) == 0 || l.stem.rfind("hpush", 0) == 0 || l.stem == "addsm" || l.stem == "addroom") l.ret = ret;
    }

    // Whether the value step `at` of instruction `i` reads a field of was made there, not read from a list, as far back as the code
    // is one way alone (0.9.50381: `t + items[i] * 0.5`, the item's slot then the product's: read as an item of the list looked at
    // once, which it is not, the region left there every time round).
    bool madeBefore(size_t i, const LOp* at) {
        int64_t slot = at->slot;
        const std::vector<LOp>* ops = &results[i].ops;
        size_t k = static_cast<size_t>(at - ops->data());
        for (int back = 0; back < 64; back++) {
            while (k-- > 0) {
                const LOp& l = (*ops)[k];
                if (l.stem == "copyslot" && l.slot == slot) slot = l.slot2;
                else if ((l.stem == "mkbox" || l.stem == "mkplace" || l.stem == "mkdest") && l.slot2 == slot) return true;
                else if ((l.stem == "setplacev" || l.stem == "setplace" || l.stem == "setplaceref") && l.slot == slot) return true;
                else if ((l.stem == "iref" || l.stem == "iterref") && l.slot2 == slot) return false;
            }
            if (i == 0 || jumpedTo(static_cast<int>(i)) || !in[i - 1].known || results[i - 1].island || !results[i - 1].fallsThrough) return false;
            ops = &results[--i].ops;
            k = ops->size();
        }
        return false;
    }

    void lookAtListsOnce() {
        // A whole function's region, its loops left out (or gone round a few times each call): each of its reads made once a call, so
        // looking first only adds the prologue and the context set to nothing each time it is
        // entered (2026-11-16: Canvas.layering, drawPicture 6% slower where its null tests made
        // it look).
        if (function) return;
        // Where the VM does something in the loop and comes back (an island: a call, say), what it
        // did may have moved a list's items or set a field: every way back in then looks at them
        // again, as the start does (relookAtWays, 2026-11-17: the GIF writer's nearest colours,
        // whose loop calls out once a new cell, had each of its three tables looked up at each
        // read, 8.4 ms to 4.6 held).
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known || !results[i].island) continue;
            if (!results[i].ends) relookAtWays = true;
            else lookedBeforeEnds = true;
        }
        if (entries.size() != 1 && !relookAtWays) return;
        std::map<int, int> heldBy;
        lookAtFieldsOnce(heldBy);
        // The slot each list step reads, as entered; or -2 - k, where a field held as k holds it.
        auto rootOf = [&](size_t i, int slot) -> int {
            const K k = in[i].kind(slot);
            if (k.bits == kEntry) return slot;
            if ((inMemory(k) || (k.bits & ~kCopies) == 0) && k.src >= 0) return k.src;
            if (const Fact* known = factOf(in[i], slot); known != nullptr && known->from >= 0)
                if (auto h = heldBy.find(known->from); h != heldBy.end()) return -2 - h->second;
            return -1;
        };
        auto isRead = [](const std::string& stem) { return stem == "idxf" || stem == "idxfk" || stem == "idxw" || stem == "idxwk" || stem == "idxbool"; };
        auto isWrite = [](const std::string& stem) { return stem == "setf" || stem == "setwi" || stem == "setwb" || stem == "setbool"; };
        auto isFloat = [](const std::string& stem) { return stem == "idxf" || stem == "idxfk" || stem == "setf"; };
        // A list of a value type's items (M9.5 B1): its items' fields read, or a Ref to one made,
        // and the fields of the values those Refs are in read (valp); an item copied out, set to
        // a value, or a Ref to one made to be changed (B2 for op []=).
        auto isPlain = [](const std::string& stem) { return stem == "idxsm" || stem == "setsm" || stem == "placei"; };
        auto isItems = [&](const std::string& stem) { return stem.rfind("idxp", 0) == 0 || stem == "iref" || stem == "iterref" || isPlain(stem); };
        // root -> 1 floats, 2 whole numbers, 4 items, 8 an iterator through items; any two not looked at
        std::map<int, int> kindOf;
        std::map<int, const ObjClass*> itemClass;  // root -> its items' class (null for two)
        std::set<int> plain;                       // roots whose items are copied out or set: none of a type of its own
        std::map<int, int> valueRoot;              // a slot a Ref is made in -> the list's root (-1 for two)
        std::map<int, const NativeSeen::List*> fieldHolds;  // a field's root -> the list seen in it
        std::vector<LOp*> values;
        std::vector<std::pair<LOp*, int>> steps;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (LOp& l : results[i].ops) {
                if (isItems(l.stem)) {
                    const int root = rootOf(i, static_cast<int>(l.slot));
                    if (root == -1) continue;
                    kindOf[root] |= l.stem == "iterref" ? 8 : 4;
                    const auto* const cls = reinterpret_cast<const ObjClass*>(static_cast<intptr_t>(l.ki));
                    if (auto [it, added] = itemClass.emplace(root, cls); !added && it->second != cls) it->second = nullptr;
                    if (isPlain(l.stem)) plain.insert(root);
                    if (l.stem == "iterref") {
                        if (auto [it, added] = valueRoot.emplace(static_cast<int>(l.slot2), root); !added && it->second != root) it->second = -1;
                        continue;  // itself as it is: the iterator moves on
                    }
                    if (l.stem == "iref")
                        if (auto [it, added] = valueRoot.emplace(static_cast<int>(l.slot2), root); !added && it->second != root) it->second = -1;
                    steps.emplace_back(&l, root);
                    continue;
                }
                if (l.stem.rfind("valp", 0) == 0) {
                    if (!madeBefore(i, &l)) values.push_back(&l);
                    continue;
                }
                // (A list of values read by index, as it is: its items copied out, emitter plan part 11.4's lists of strings.)
                if (l.stem == "idxv") {
                    const int root = rootOf(i, static_cast<int>(l.slot));
                    if (root == -1) continue;
                    kindOf[root] |= 32;
                    steps.emplace_back(&l, root);
                    continue;
                }
                if (!isRead(l.stem) && !isWrite(l.stem)) continue;
                const int root = rootOf(i, static_cast<int>(l.slot));
                if (root == -1) continue;
                kindOf[root] |= l.stem == "idxbool" || l.stem == "setbool" ? 16 : isFloat(l.stem) ? 1 : 2;  // 16: bools (2026-11-15)
                if (root < 0)
                    if (const Fact* const fact = factOf(in[i], static_cast<int>(l.slot)); fact != nullptr && fact->hasObject)
                        if (const NativeSeen::List* const held = listOf(fact->object); held != nullptr) fieldHolds.emplace(root, held);
                steps.emplace_back(&l, root);
            }
        }
        // A list added to (push...) is not looked at once: its count changes as the region runs.
        // (Another slot holding the same list, looked at, sees fewer items than it has: those
        // added are read by the VM, as items out of range are; nothing moves them meanwhile, as
        // the region adds only where the list's block has room.)
        std::set<int> addedTo;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops)
                if (l.stem.rfind("push", 0) == 0) addedTo.insert(rootOf(i, static_cast<int>(l.slot)));
        }
        // Never written in the region: as entered everywhere (a field's, as it is held).
        std::map<int, int> index;
        for (const auto& [root, kind] : kindOf) {
            if ((kind != 1 && kind != 2 && kind != 4 && kind != 8 && kind != 16 && kind != 32) || ((kind == 16 || kind == 32) && root < 0) ||
                static_cast<int>(index.size()) == kRegionLists)
                continue;
            if (addedTo.count(root) != 0) continue;
            if (kind == 8 && root < 0) continue;
            // Items that may be null are read and set by their steps, which see the bits (2026-11-16):
            // looked at once, the steps through what was looked at would leave each time.
            if (root >= 0 && kind != 32 && frameMayHoldNull(root)) continue;  // (a list of values holds a null as any value)
            const bool items = kind == 4 || kind == 8;  // not 16, a list of bools
            const ObjClass* const cls = items ? itemClass[root] : nullptr;
            const ValueLayout* const layout = cls != nullptr ? cls->layout.load(std::memory_order_acquire) : nullptr;
            if (items && (layout == nullptr || layout->size == 0 || layout->size > 0xFFFF)) continue;
            if (root >= 0 && !untouched(root)) continue;
            const int k = static_cast<int>(index.size());
            index[root] = k;
            LOp look;
            look.stem = kind == 1 ? "lookf" : kind == 2 ? "lookw" : kind == 4 ? "looki" : kind == 16 ? "lookbool" : kind == 32 ? "lookv" : "lookit";
            if (root < 0) look.stem += "h";  // from a field held as -2 - root
            look.slot = root >= 0 ? root : -2 - root;
            look.ki = k;
            if (items) {
                look.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cls));
                look.slot2 = static_cast<int64_t>(static_cast<uint64_t>(layout->size) << 32 | (plain.count(root) ? 0x100u : 0u) | static_cast<uint64_t>(k));
            }
            prologue.push_back(look);
        }
        // A list added to (pushi, pushf alone), in a slot as entered everywhere: looked at once too (lookadd, 2026-12-08), its
        // pack kept in the context's word 4k, and each add then checks its room alone (hpushi, hpushf), not the slot, the
        // object, its core, its mark, the band and the pack each time (BigInt's digit loops: an add 3.8 ns, a read under 1).
        // Nothing in the region but its adds changes the pack's kind (the VM's add, an island, comes back through a way in,
        // which looks again); room made moves the block, never the pack. A look that finds no such list keeps 0, and each add
        // then checks all, as pushi does.
        {
            std::map<int, std::string> addKind;  // root -> "pushi" or "pushf"; "" where any other add (or both)
            for (size_t i = 0; i < ins.size(); i++) {
                if (!in[i].known) continue;
                for (const LOp& l : results[i].ops) {
                    if (l.stem.rfind("push", 0) != 0) continue;
                    const int root = rootOf(i, static_cast<int>(l.slot));
                    const std::string kind = l.stem == "pushi" || l.stem == "pushf" ? l.stem : "";
                    auto [it, added] = addKind.emplace(root, kind);
                    if (!added && it->second != kind) it->second = "";
                }
            }
            std::map<int, int> addIndex;
            std::set<int> addNarrow;
            for (const auto& [root, kind] : addKind) {
                if (root < 0 || kind.empty() || static_cast<int>(index.size() + addIndex.size()) >= kRegionLists || !untouched(root)) continue;
                const int k = static_cast<int>(index.size() + addIndex.size());
                addIndex[root] = k;
                LOp look;
                look.stem = "lookadd";
                look.slot = root;
                look.ki = k;
                look.slot2 = kind == "pushf" ? layout::kStoreFloats : layout::kStoreInts;
                if (kind == "pushf" && float32List(listOf(frameAt(root)))) {
                    look.slot2 = layout::kStoreNarrow;  // (a List<float32>: hpushn32f)
                    addNarrow.insert(root);
                }
                prologue.push_back(look);
            }
            if (!addIndex.empty())
                for (size_t i = 0; i < ins.size(); i++) {
                    if (!in[i].known) continue;
                    for (LOp& l : results[i].ops) {
                        if (l.stem != "pushi" && l.stem != "pushf") continue;
                        auto k = addIndex.find(rootOf(i, static_cast<int>(l.slot)));
                        if (k == addIndex.end()) continue;
                        l.stem = addNarrow.count(k->first) != 0 ? "hpushn32f" : "h" + l.stem;
                        l.ki = k->second;
                    }
                }
        }
        // The width of a root's items, where it is looked at as a list of items.
        auto widthOf = [&](int root) -> uint64_t { return itemClass[root]->layout.load(std::memory_order_acquire)->size; };
        for (auto& [l, root] : steps) {
            auto k = index.find(root);
            if (k == index.end()) continue;
            if (l->stem.rfind("idxp", 0) == 0) l->slot2 = static_cast<int64_t>(static_cast<uint64_t>(l->slot2) | widthOf(root) << 32);
            if (isPlain(l->stem)) l->ki = static_cast<int64_t>(widthOf(root));  // the class checked as it was looked at
            l->stem = "h" + l->stem;
            l->slot = k->second;
            // A list of two- or four-byte whole numbers in the frame (2026-11-18): read and set through
            // steps of their own (stencils.cpp's hidxn), the ones above left as they were.
            // (A field's list too, 0.9.50381: looked at through the steps for eight-byte items before, each read of a List<int16> or
            // a List<float32> in a field leaving until the region was dropped: JadeGate's cube mesher's `falloff[at]`.
            // WW_NARROW_FIELDS_VM=1: as before.)
            static const bool narrowFieldsVm = std::getenv("WW_NARROW_FIELDS_VM") != nullptr;
            const auto held = fieldHolds.find(root);
            if (root >= 0 || (!narrowFieldsVm && held != fieldHolds.end())) {
                const NativeSeen::List* narrow = root >= 0 ? listOf(frameAt(root)) : held->second;
                if (narrow != nullptr && narrow->packed && narrow->store == ListStore::Narrow &&
                    (narrow->narrow == Narrow::Int16 || narrow->narrow == Narrow::Int32 || narrow->narrow == Narrow::Uint16 || narrow->narrow == Narrow::Uint32)) {
                    // Each kind's own (hidxn16u for a List<uint16>): a list of another leaves.
                    static const std::map<std::string, std::string> asNarrow = {
                        {"hidxw", "hidxn"}, {"hidxwk", "hidxnk"}, {"hsetwi", "hsetni"}, {"hsetwb", "hsetnb"}};
                    const char* kind = narrow->narrow == Narrow::Int16 ? "16s" : narrow->narrow == Narrow::Uint16 ? "16u" : narrow->narrow == Narrow::Int32 ? "32s" : "32u";
                    if (auto n = asNarrow.find(l->stem); n != asNarrow.end()) l->stem = n->second + kind;
                }
                // (A List<float32>, 0.9.50381: hidxn32f, hidxnk32f and hsetn32f.)
                if (float32List(narrow)) l->stem = l->stem == "hidxf" ? "hidxn32f" : l->stem == "hidxfk" ? "hidxnk32f" : l->stem == "hsetf" ? "hsetn32f" : l->stem;
            }
        }
        // A field of a Ref made from a list looked at once: read through what was looked at, where
        // the field is within the first 64 KB of its item.
        for (LOp* l : values) {
            auto v = valueRoot.find(static_cast<int>(l->slot));
            if (v == valueRoot.end() || v->second == -1) continue;
            auto k = index.find(v->second);
            if (k == index.end() || reinterpret_cast<const ObjClass*>(static_cast<intptr_t>(l->ki)) != itemClass[v->second]) continue;
            const uint64_t what = static_cast<uint64_t>(l->slot2), offset = what & 0xFFFFFFFF;
            if (offset > 0xFFFF) continue;
            l->stem = "h" + l->stem;
            l->ki = k->second;
            l->slot2 = static_cast<int64_t>((what & 0xFFFFFFFF00000000ull) | widthOf(v->second) << 16 | offset);
        }
    }

    // ---- Whole loops made ahead (loop templates) ----

    // A loop's body followed through its steps, each register's value an expression of what the
    // loop starts with: the counter, a register it does not change, a constant, an item of a list
    // looked at once, and the arithmetic of them. Where a loop stores one such expression a time
    // round to a list, or adds one to a total, in one of the shapes stencils.cpp's runLoop knows,
    // the whole loop is run there, before its own steps (which then find nothing left, or do the
    // item it stopped at).
    struct Expr {
        // Held: the int field held for the region as ki, the same each time round. Field: a field of
        // an item of the list of items looked at once as `list`, the item at index b; ki the
        // field's width (high half), offset (bits 8 on) and size (1 a byte, 8 an int).
        // Unknown: a register set on one way through the body alone, which nothing may read after.
        // ToFloat, ToInt: an int as a float (cvtif), a float cut to a whole number (cvtfi).
        // Floor: a float floored to a whole number (floori), an int. Abs: an int's size (absi).
        enum Kind { Counter, Inv, KInt, KFloat, Load, Bin, Min, Max, ToByte, Held, Field, Unknown, ToFloat, ToInt, Floor, Abs } kind;
        Cls cls = CI;
        Reg reg{0, CI};  // Inv
        int64_t ki = 0;  // KInt
        double kf = 0;   // KFloat
        int list = -1;   // Load: which list looked at once
        char op = 0;     // Bin: + - * /
        const Expr* a = nullptr;
        const Expr* b = nullptr;  // Load: the index
    };
    std::deque<Expr> exprs;
    int loopTop = 0;  // the VM's top as the loop being recognised starts
    const Expr* mk(Expr e) {
        exprs.push_back(e);
        return &exprs.back();
    }
    const Expr* kfloatOf(double v) {
        Expr e{Expr::KFloat};
        e.cls = CF, e.kf = v;
        return mk(e);
    }
    const Expr* kintOf(int64_t v) {
        Expr e{Expr::KInt};
        e.ki = v;
        return mk(e);
    }
    static bool same(const Expr* x, const Expr* y) {
        if (x == y) return true;
        if (x == nullptr || y == nullptr || x->kind != y->kind || x->cls != y->cls) return false;
        switch (x->kind) {
            case Expr::Counter: return true;
            case Expr::Inv: return x->reg == y->reg;
            case Expr::KInt: return x->ki == y->ki;
            case Expr::Held: return x->ki == y->ki;
            case Expr::Field: return x->list == y->list && x->ki == y->ki && same(x->b, y->b);
            case Expr::KFloat: return std::memcmp(&x->kf, &y->kf, 8) == 0;
            case Expr::Load: return x->list == y->list && same(x->b, y->b);
            default: return x->op == y->op && same(x->a, y->a) && same(x->b, y->b);
        }
    }
    // Whether an expression is the same each time round: no counter, no item in it.
    static bool invariant(const Expr* e) {
        if (e == nullptr) return false;
        if (e->kind == Expr::Counter || e->kind == Expr::Load || e->kind == Expr::Field) return false;
        return (e->a == nullptr || invariant(e->a)) && (e->b == nullptr || invariant(e->b));
    }
    static bool usesReg(const Expr* e, const Reg& r) {
        if (e == nullptr) return false;
        if (e->kind == Expr::Inv && e->reg == r) return true;
        return usesReg(e->a, r) || usesReg(e->b, r);
    }
    static bool itemAtCounter(const Expr* e, Cls cls) { return e != nullptr && e->kind == Expr::Load && e->cls == cls && e->b != nullptr && e->b->kind == Expr::Counter; }
    // A guard's side: the counter plus a constant, a constant, a register the loop does not change
    // or an int field held for the region.
    static bool guardSide(const Expr* e) {
        if (e == nullptr || e->cls != CI) return false;
        if (e->kind == Expr::Counter || e->kind == Expr::KInt || e->kind == Expr::Inv || e->kind == Expr::Held) return true;
        if (e->kind != Expr::Bin || e->op != '+') return false;
        const Expr* k = e->a->kind == Expr::KInt ? e->a : e->b->kind == Expr::KInt ? e->b : nullptr;
        const Expr* x = k == e->a ? e->b : e->a;
        if (k == nullptr || k->ki < -(int64_t{1} << 40) || k->ki > (int64_t{1} << 40)) return false;
        return x->kind == Expr::Counter || x->kind == Expr::Inv || (x->kind == Expr::Held && x->op != 'b');
    }
    // An operand of a template's, the same each time round: a constant, a register the loop does
    // not change, or an int field held for the region.
    static bool fixedOperand(const Expr* e) {
        return e != nullptr && e->cls == CI && (e->kind == Expr::KInt || e->kind == Expr::Inv || e->kind == Expr::Held);
    }
    // An index of the counter times a constant of 1 or more, plus a constant of 0 or more: its
    // stride and offset.
    static bool strided(const Expr* e, int64_t& stride, int64_t& offset) {
        if (e == nullptr || e->cls != CI) return false;
        auto times = [&](const Expr* m) {
            if (m->kind == Expr::Counter) return stride = 1, true;
            if (m->kind != Expr::Bin || m->op != '*' || m->cls != CI) return false;
            const Expr* k = m->a->kind == Expr::KInt ? m->a : m->b;
            const Expr* c = m->a->kind == Expr::KInt ? m->b : m->a;
            if (k->kind != Expr::KInt || c->kind != Expr::Counter || k->ki < 1) return false;
            return stride = k->ki, true;
        };
        offset = 0;
        if (e->kind == Expr::Bin && e->op == '+') {
            const Expr* k = e->a->kind == Expr::KInt ? e->a : e->b;
            const Expr* m = e->a->kind == Expr::KInt ? e->b : e->a;
            if (k->kind != Expr::KInt || k->ki < 0 || !times(m)) return false;
            offset = k->ki;
            return true;
        }
        return times(e);
    }

    // The body's steps, followed: each register's value; the stores (list, index, value, the
    // step's stem); false where a step is one this does not follow.
    struct Followed {
        std::map<Reg, const Expr*> val;
        struct Store {
            int list;
            const Expr* index;
            const Expr* value;
            std::string stem;
            int64_t what = 0, width = 0, source = -1;  // hsetsm: what it is given, the items' width, the value's slot
            int64_t cls = 0;                           // pushsm: the items' class (`list` the slot of the list added to)
        };
        std::vector<Store> stores;
        int64_t trueAt = -1;  // the slot an addsm's settrue writes (2026-11-15)
        // A guard's comparison (2026-11-13): the last one followed, for a jump on its flag.
        struct Cmp {
            int op = 0;  // 1 <, 2 <=, 3 >, 4 >=, 5 ==, 6 !=; 7 and 8: itemCmp's two items the same, not
            const Expr* a = nullptr;
            const Expr* b = nullptr;
        };
        Cmp last;
        // The two items an eqsm compares (2026-11-14): each list looked at once and the index, and
        // how many bytes.
        struct ItemCmp {
            int listA = -1, listB = -1;
            const Expr* indexA = nullptr;
            const Expr* indexB = nullptr;
            int64_t size = 0;
        };
        ItemCmp itemCmp;
        // Items in slots: a Ref (hiref) or a copy (hidxsm, and copyslot of either), by the list,
        // the index and the item's width where known; and the slots the body writes values into,
        // beside its registers (each a temporary of the VM's stack, or a variable of the body's).
        struct Ref {
            int list;
            const Expr* index;
            int64_t width;
            int64_t what = 0;  // hidxsm: what it is given (the bytes read, the value's type number)
        };
        std::map<int64_t, Ref> refs;
        std::vector<int64_t> slots;
        // Slots holding a field held for the region (hgetpv), by the field; slots holding a value the
        // same each time round: a slot as the loop entered it (1) or a captured variable (2).
        std::map<int64_t, int64_t> heldCopies;
        struct Value {
            int kind;
            int64_t at;
            int64_t cls = 0;  // the class an ownsm on it was given (a value in a place of that class taken too)
        };
        std::map<int64_t, Value> values;
        // Held int fields the body writes (hsetpi), each the value it last writes.
        std::map<int64_t, const Expr*> heldWrites;
        // Slots a global was read into (getg), by the global; and values of a value type made
        // from their bytes into slots (mksm): the bytes, the type's number, the class and the
        // global it was checked against.
        std::map<int64_t, int64_t> globals;
        struct Made {
            const Expr* bytes;
            int64_t id, cls, global;
        };
        std::map<int64_t, Made> made;
        // Places made at items to be set (hplacei: `to[i] = Color(...)`, the value made where the
        // item is): the list and the index, each the item a store of the body's sets.
        std::vector<std::pair<int, const Expr*>> places;
    };
    const Expr* valueOf(Followed& fw, const Reg& r) {
        auto v = fw.val.find(r);
        if (v != fw.val.end()) return v->second;
        Expr e{Expr::Inv};
        e.cls = r.cls;
        e.reg = r;
        return mk(e);
    }
    bool follow(Followed& fw, const LOp& l) {
        const std::string& s = l.stem;
        auto set = [&](const Reg& d, const Expr* e) { fw.val[d] = e; };
        auto bin = [&](char op, Cls cls, const Expr* x, const Expr* y) {
            Expr e{Expr::Bin};
            e.cls = cls, e.op = op, e.a = x, e.b = y;
            return mk(e);
        };
        auto kint = [&](int64_t v) {
            Expr e{Expr::KInt};
            e.ki = v;
            return mk(e);
        };
        auto kfloat = [&](double v) {
            Expr e{Expr::KFloat};
            e.cls = CF, e.kf = v;
            return mk(e);
        };
        const auto& n = l.named;
        auto arith = [&](const std::string& stem, char& op) {
            if (stem.rfind("add", 0) == 0) op = '+';
            else if (stem.rfind("sub", 0) == 0) op = '-';
            else if (stem.rfind("mul", 0) == 0) op = '*';
            else if (stem.rfind("div", 0) == 0) op = '/';
            else return false;
            return true;
        };
        char op = 0;
        if (s == "setik") return set(n[0], kint(l.ki)), true;
        if (s == "setfk") return set(n[0], kfloat(l.kf)), true;
        if (s == "movi" || s == "movf") return set(n[0], valueOf(fw, n[1])), true;
        if (s == "inci") return set(n[0], bin('+', CI, valueOf(fw, n[0]), kint(1))), true;
        if ((s == "addi" || s == "subi" || s == "muli" || s == "addf" || s == "subf" || s == "mulf" || s == "divf") && arith(s, op))
            return set(n[0], bin(op, s.back() == 'f' ? CF : CI, valueOf(fw, n[1]), valueOf(fw, n[2]))), true;
        if ((s == "addik" || s == "subik" || s == "mulik") && arith(s, op)) return set(n[0], bin(op, CI, valueOf(fw, n[1]), kint(l.ki))), true;
        if ((s == "addikr" || s == "subikr" || s == "mulikr") && arith(s, op)) return set(n[0], bin(op, CI, kint(l.ki), valueOf(fw, n[1]))), true;
        if ((s == "addfk" || s == "subfk" || s == "mulfk" || s == "divfk") && arith(s, op)) return set(n[0], bin(op, CF, valueOf(fw, n[1]), kfloat(l.kf))), true;
        if ((s == "addfkr" || s == "subfkr" || s == "mulfkr" || s == "divfkr") && arith(s, op)) return set(n[0], bin(op, CF, kfloat(l.kf), valueOf(fw, n[1]))), true;
        if (s == "mini" || s == "maxi" || s == "minf" || s == "maxf") {
            Expr e{s[1] == 'i' ? Expr::Min : Expr::Max};
            e.cls = s.back() == 'f' ? CF : CI;
            e.a = valueOf(fw, n[0]), e.b = valueOf(fw, n[1]);
            return set(n[0], mk(e)), true;
        }
        if (s == "cvtif" || s == "cvtfi") {  // d = s as a float, or cut to a whole number
            Expr e{s == "cvtif" ? Expr::ToFloat : Expr::ToInt};
            e.cls = s == "cvtif" ? CF : CI;
            e.a = valueOf(fw, n[1]);
            return set(n[0], mk(e)), true;
        }
        if (s == "floori") {  // d = s floored, an int (2026-11-15: bilinear sampling's Math.floor)
            Expr e{Expr::Floor};
            e.a = valueOf(fw, n[1]);
            return set(n[0], mk(e)), true;
        }
        if (s == "absi") {  // an int's size, in place (2026-11-15: how far apart two pixels are)
            Expr e{Expr::Abs};
            e.a = valueOf(fw, n[0]);
            return set(n[0], mk(e)), true;
        }
        // A comparison of ints: its flag, for a guard's jump.
        if ((s.size() == 4 || s.size() == 5) && (s[2] == 'i')) {
            static const char* const ops[] = {"lt", "le", "gt", "ge", "eq", "ne"};
            for (int k = 0; k < 6; k++)
                if (s.compare(0, 2, ops[k]) == 0 && (s.substr(2) == "ii" || s.substr(2) == "ik")) {
                    fw.last.op = k + 1;
                    fw.last.a = valueOf(fw, n[0]);
                    fw.last.b = s.substr(2) == "ik" ? kint(l.ki) : valueOf(fw, n[1]);
                    return true;
                }
        }
        if (s == "hgetpi") {
            if (fw.heldWrites.count(l.slot) != 0) return false;  // read after the body wrote it
            Expr e{Expr::Held};
            e.ki = l.slot;
            return set(n[0], mk(e)), true;
        }
        if (s == "hgetpv") {
            fw.heldCopies[l.slot2] = l.slot;
            fw.slots.push_back(l.slot2);
            return true;
        }
        // A held bool field read into the flag (Grid's writable, say): a guard's comparison.
        if (s == "loadflag") {
            auto held = fw.heldCopies.find(l.slot);
            if (held == fw.heldCopies.end()) return false;
            Expr e{Expr::Held};
            e.ki = held->second;
            e.op = 'b';
            fw.last.op = 6;  // != 0
            fw.last.a = mk(e);
            fw.last.b = kint(0);
            return true;
        }
        if (s == "eqsm") {  // two items compared (kLoopWSameItems)
            auto x = fw.refs.find(l.slot), y = fw.refs.find(l.slot2);
            if (x == fw.refs.end() || y == fw.refs.end() || x->second.list < 0 || y->second.list < 0) return false;
            uint64_t what;
            std::memcpy(&what, &l.kf, 8);
            fw.itemCmp = Followed::ItemCmp{x->second.list, y->second.list, x->second.index, y->second.index, static_cast<int64_t>(what & 0xFF)};
            fw.last = Followed::Cmp{7, nullptr, nullptr};
            return true;
        }
        if (s == "notflag") {
            static const int turned[] = {0, 4, 3, 2, 1, 6, 5, 8, 7};  // < >=, <= >, > <=, >= <, == !=, != ==, same not
            if (fw.last.op == 0) return false;
            fw.last.op = turned[fw.last.op];
            return true;
        }
        if (s == "getuv") {
            fw.values[l.slot2] = Followed::Value{2, l.ki};
            fw.slots.push_back(l.slot2);
            return true;
        }
        if (s == "hsetpi") {
            fw.heldWrites[l.slot] = valueOf(fw, n[0]);
            return true;
        }
        if (s == "getg") {
            fw.globals[l.slot2] = l.ki;
            fw.slots.push_back(l.slot2);
            return true;
        }
        if (s == "packb") {  // a byte into a value's bytes, ki bits up
            Expr e{Expr::Bin};
            e.op = 'p';
            e.a = valueOf(fw, n[0]);
            e.b = valueOf(fw, n[1]);
            e.ki = l.ki;
            return set(n[0], mk(e)), true;
        }
        if (s == "mksm") {
            auto g = fw.globals.find(l.slot);
            if (g == fw.globals.end()) return false;
            const int64_t to = static_cast<int64_t>(static_cast<uint64_t>(l.slot2) & 0xFFFFFFFF);
            fw.made[to] = Followed::Made{valueOf(fw, n[0]), static_cast<int64_t>(static_cast<uint64_t>(l.slot2) >> 32), l.ki, g->second};
            fw.slots.push_back(to);
            return true;
        }
        if (s == "hsetsm") {
            const int64_t from = l.slot2 & 0xFFFFFF;
            // A slot as the loop entered it that nothing in the loop writes, read where it is (a
            // parameter: `grid[x, y] = c` in a function given c, 2026-11-15; a copy of one went
            // by copyslot, a captured one by getuv): the same each time round.
            if (fw.values.count(from) == 0 && fw.made.count(from) == 0 && fw.refs.count(from) == 0 && from < loopTop && untouched(static_cast<int>(from)))
                fw.values[from] = Followed::Value{1, from};
            if (fw.values.count(from) == 0 && fw.made.count(from) == 0 && fw.refs.count(from) == 0) return false;
            Followed::Store st{static_cast<int>(l.slot), valueOf(fw, n[0]), nullptr, s};
            st.what = l.slot2, st.width = l.ki, st.source = from;
            fw.stores.push_back(st);
            return true;
        }
        if (s == "addsm") {
            // A value made of its bytes (n[0]) added at the end of the list in slot l.slot (ADD_NEW,
            // 2026-11-15: `out.add(Color(g, g, g, c.alpha))`), the class read from a global into
            // slot l.slot2: followed as a value made (mksm) into a slot of its own, and a store.
            auto g = fw.globals.find(l.slot2);
            const auto* const cls = reinterpret_cast<const ObjClass*>(static_cast<intptr_t>(l.ki));
            const ValueLayout* const layout = cls != nullptr ? cls->layout.load(std::memory_order_acquire) : nullptr;
            if (g == fw.globals.end() || layout == nullptr || layout->size == 0 || layout->size > 8 || cls->smallId == 0) return false;
            const int64_t made = -1000 - static_cast<int64_t>(fw.stores.size());
            fw.made[made] = Followed::Made{valueOf(fw, n[0]), static_cast<int64_t>(cls->smallId), l.ki, g->second};
            Followed::Store st{static_cast<int>(l.slot), nullptr, nullptr, s};
            st.what = static_cast<int64_t>(static_cast<uint64_t>(cls->smallId) << 32 | static_cast<uint64_t>(layout->size) << 24);
            st.width = static_cast<int64_t>(layout->size), st.source = made, st.cls = l.ki;
            fw.stores.push_back(st);
            return true;
        }
        if (s == "settrue" && !fw.stores.empty() && fw.stores.back().stem == "addsm" && fw.trueAt < 0) {
            // The true ADD_NEW leaves where the list was on the stack: written by the template.
            fw.trueAt = l.slot;
            fw.slots.push_back(l.slot);
            return true;
        }
        if (s == "pushsm") {
            // An item of another list added at the end of the list in slot l.slot (2026-11-15:
            // to.add(from[i])); the true it gives written to a slot of the stack's.
            const int64_t from = l.slot2 & 0xFFFFFF;
            if (fw.refs.count(from) == 0) return false;
            Followed::Store st{static_cast<int>(l.slot), nullptr, nullptr, s};
            st.what = l.slot2, st.source = from, st.cls = l.ki;
            fw.stores.push_back(st);
            fw.slots.push_back((l.slot2 >> 24) & 0xFFFF);
            return true;
        }
        if (s == "hiref") {
            fw.refs[l.slot2] = Followed::Ref{static_cast<int>(l.slot), valueOf(fw, n[0]), 0};
            fw.slots.push_back(l.slot2);
            return true;
        }
        if (s == "hidxsm") {  // an item copied out into a slot: its fields as an item's (2026-11-13)
            const int64_t to = (l.slot2 >> 8) & 0xFFFFFF;
            fw.refs[to] = Followed::Ref{static_cast<int>(l.slot), valueOf(fw, n[0]), l.ki, l.slot2};
            fw.slots.push_back(to);
            return true;
        }
        if (s == "hplacei") {
            // Its check of the index is the store's at the same item, which recognise asks for.
            fw.places.emplace_back(static_cast<int>(l.slot), valueOf(fw, n[0]));
            fw.slots.push_back(l.slot2);
            return true;
        }
        if (s == "copyslot") {
            if (auto m = fw.made.find(l.slot2); m != fw.made.end()) {  // a value made, moved down
                const Followed::Made copied = m->second;
                fw.made[l.slot] = copied;
                fw.slots.push_back(l.slot);
                return true;
            }
            auto value = fw.values.find(l.slot2);
            if (value != fw.values.end()) {
                const Followed::Value v = value->second;
                fw.values[l.slot] = v;
                fw.slots.push_back(l.slot);
                return true;
            }
            if (fw.refs.count(l.slot2) == 0 && l.slot2 < loopTop) {  // a slot as the loop entered it
                fw.values[l.slot] = Followed::Value{1, l.slot2};
                fw.slots.push_back(l.slot);
                return true;
            }
            auto from = fw.refs.find(l.slot2);
            if (from == fw.refs.end()) return false;
            const Followed::Ref copied = from->second;
            fw.refs[l.slot] = copied;
            fw.slots.push_back(l.slot);
            return true;
        }
        // On an item in a slot: nothing to the item (it is no place of the frame's, never null).
        if (s == "ownsm") {
            auto value = fw.values.find(l.slot);
            if (value != fw.values.end()) value->second.cls = l.ki;
        }
        if (s == "keepl" || s == "ownsm" || s == "notnull") return fw.refs.count(l.slot) != 0 || fw.values.count(l.slot) != 0 || fw.made.count(l.slot) != 0;
        if (s == "hidxpb" || s == "hidxpi") {
            // `items[i].x` read where it is, a byte or an int field (2026-11-15: a histogram's
            // `px[p].red`): the field of item n[1] of the list looked at once as k, at
            // (slot2 & 0xFFFFFFFF) bytes into an item (slot2 >> 32) bytes wide.
            const uint64_t what = static_cast<uint64_t>(l.slot2);
            if ((what & 0xFFFFFFFF) > 0xFFFFFF || (what >> 32) > 0xFFFF) return false;
            Expr e{Expr::Field};
            e.list = static_cast<int>(l.slot);
            e.b = valueOf(fw, n[1]);
            e.ki = static_cast<int64_t>((what >> 32) << 32 | (what & 0xFFFFFFFF) << 8 | (s == "hidxpb" ? 1u : 8u));
            return set(n[0], mk(e)), true;
        }
        if (s == "hvalpb" || s == "hvalpi" || s == "hvalph" || s == "hvalpw") {
            auto ref = fw.refs.find(l.slot);
            if (ref == fw.refs.end()) return false;
            if (ref->second.list == -2) {
                // The iterated list, looked at once as k; every copy of the item too (an inline
                // body's parameter, `greyOf(c)`, 2026-11-15), the one iterator's.
                for (auto& [slot, r] : fw.refs)
                    if (r.list == -2 && same(r.index, ref->second.index)) r.list = static_cast<int>(l.ki);
            }
            if (ref->second.list != l.ki) return false;
            const uint64_t what = static_cast<uint64_t>(l.slot2);
            Expr e{Expr::Field};
            e.list = ref->second.list;
            e.b = ref->second.index;
            e.ki = static_cast<int64_t>(((what >> 16) & 0xFFFF) << 32 | (what & 0xFFFF) << 8 |
                                        (s == "hvalpb" ? 1u : s == "hvalph" ? 2u : s == "hvalpw" ? 4u : 8u));
            return set(n[0], mk(e)), true;
        }
        if (s == "valpb" || s == "valpi" || s == "valph" || s == "valpw") {
            auto ref = fw.refs.find(l.slot);
            // A copy of the iterator's item (its list resolved by an hvalp of the item): the
            // width its class's (2026-11-15).
            if (ref != fw.refs.end() && ref->second.width <= 0 && ref->second.list >= 0 && l.ki != 0)
                if (const ValueLayout* layout = reinterpret_cast<const ObjClass*>(static_cast<intptr_t>(l.ki))->layout.load(std::memory_order_acquire))
                    ref->second.width = static_cast<int64_t>(layout->size);
            const uint64_t offset = static_cast<uint64_t>(l.slot2) & 0xFFFFFFFF;
            if (ref == fw.refs.end() || ref->second.width <= 0 || ref->second.width > 0xFFFF || offset >= 0xFFFFFF) return false;
            Expr e{Expr::Field};
            e.list = ref->second.list;
            e.b = ref->second.index;
            e.ki = static_cast<int64_t>(static_cast<uint64_t>(ref->second.width) << 32 | offset << 8 |
                                        (s == "valpb" ? 1u : s == "valph" ? 2u : s == "valpw" ? 4u : 8u));
            return set(n[0], mk(e)), true;
        }
        if (s == "divik" && l.ki > 0) return set(n[0], bin('/', CI, valueOf(fw, n[1]), kint(l.ki))), true;
        if (s == "shrik") {
            Expr e{Expr::Bin};
            e.cls = CI, e.op = '>', e.a = valueOf(fw, n[1]), e.b = kint(l.ki);
            return set(n[0], mk(e)), true;
        }
        // A shift left by a constant ('<') and an or ('|') of two ints (2026-11-15: a palette's
        // key, (r >> 3) << 10 | (g >> 3) << 5 | b >> 3, for kLoopWCountItems alone).
        if (s == "shlik" && l.ki >= 0 && l.ki < 64) {
            Expr e{Expr::Bin};
            e.cls = CI, e.op = '<', e.a = valueOf(fw, n[1]), e.b = kint(l.ki);
            return set(n[0], mk(e)), true;
        }
        if (s == "ori") {
            Expr e{Expr::Bin};
            e.cls = CI, e.op = '|', e.a = valueOf(fw, n[0]), e.b = valueOf(fw, n[1]);
            return set(n[0], mk(e)), true;
        }
        if (s == "chkbyte") {
            Expr e{Expr::ToByte};
            e.a = valueOf(fw, n[0]);
            return set(n[0], mk(e)), true;
        }
        if (s == "hidxf" || s == "hidxw" || s == "hidxfk" || s == "hidxwk") {
            Expr e{Expr::Load};
            e.cls = s[4] == 'f' ? CF : CI;
            e.list = static_cast<int>(l.slot);
            e.b = s.back() == 'k' ? kint(l.ki) : valueOf(fw, n[1]);
            return set(n[0], mk(e)), true;
        }
        if (s == "hsetf" || s == "hsetwi" || s == "hsetwb") {
            fw.stores.push_back(Followed::Store{static_cast<int>(l.slot), valueOf(fw, n[1]), valueOf(fw, n[0]), s});
            return true;
        }
        return false;
    }

    // The template, its words and where it goes, for the loop from head h to its Loop e.
    struct Ahead {
        uint64_t shape = 0;
        int out = -1, a = -1, b = -1;
        const Expr* p1 = nullptr;  // parameters, worked out before the loop
        const Expr* p2 = nullptr;
        int64_t words[6] = {0, 0, 0, 0, 0, 0};  // 7 to 12, where they are constants
        bool bytesOut = false;
        Reg acc{0, CI};
        bool hasAcc = false;
        const Expr* addend = nullptr;
        int checkSlot = -1, checkKind = 0;  // a variable's kind the body checks each time round  // kLoopWMap: c where it is a register the loop does not change
        int checkSlot2 = -1, checkKind2 = 0;  // and a second's
        std::vector<Followed::Cmp> guards;  // conditions of ways to a throw or a return, none to hold
        int baseMode = 0;                   // kLoopWSumField: base + counter, base none (0), a (1), a * b (2)
        const Expr* baseA = nullptr;
        const Expr* baseB = nullptr;
        std::vector<Followed::Cmp> skips;  // kLoopWCountItems: an item skipped where its comparison holds (one at most)
        int outMode = 0;                    // kLoopWMixItems into another list: where it writes, as baseMode (words 56 to 60)
        int64_t addTo = -1, addTrue = -1;   // kLoopWMixItems added at the end of a list: its slot, and the slot its true goes to (words 240, 241)
        const Expr* outA = nullptr;
        const Expr* outB = nullptr;
        std::vector<int64_t> fields;  // kLoopWSumField: each field's width, offset and size
        int64_t iterSlot = -1;        // a for over a list of items: the iterator's slot
        struct Update {
            int64_t field = 0;
            int how = 0;  // 1 min, 2 max, 3 a constant added
            const Expr* with = nullptr;
            int64_t constant = 0;
        };
        std::vector<Update> updates;  // held int fields the loop changes
        std::vector<int64_t> fill;    // kLoopWFillItems: the items' width, where the value is (kind, which), what hsetsm is given
        std::vector<int64_t> mixWords;  // kLoopWMixItems: words 96 on
        int64_t mixDivisor = 1;         // kLoopWMix: words 61 and 62
        const Expr* fromBase = nullptr;  // kLoopWCopyItems: where the items read start (baseA: where those written do)
        int yMode = 0;                   // kLoopWSampleBilinear: where the y places are read, as baseMode (words 63 to 67)
        const Expr* yA = nullptr;
        const Expr* yB = nullptr;
        const Expr* sizeW = nullptr;     // kLoopWSampleBilinear: the picture's width and height (words 130 to 133)
        const Expr* sizeH = nullptr;
        // kLoopFMulAdd4: the four reads' bases and constants, and their weights.
        const Expr* fourBase[4] = {nullptr, nullptr, nullptr, nullptr};
        int64_t fourK[4] = {0, 0, 0, 0};
        const Expr* fourWeight[4] = {nullptr, nullptr, nullptr, nullptr};
        // kLoopWSameItems: the two items compared, the template stopping before the first that
        // differ (the loop's own steps go on from there, into the way out they fall into).
        Followed::ItemCmp stopAt;
        // kLoopWFindWord (2026-11-15): items, a word each, compared with one word until one is not
        // it; the list, the item's index and the word.
        int stopList = -1;
        const Expr* stopIndex = nullptr;
        const Expr* stopWord = nullptr;
        int64_t copyWhat[3] = {0, 0, 0};  // kLoopWCopyItems: the items' width, what hidxsm and hsetsm are given
        bool mixDivideFirst = false;
        // kLoopWMixItems' float mixes (kinds 0x60 + j): each lane's terms (the byte's offset and the
        // weight), its constant (or none), and the bounds it is held between; words 128 on.
        struct FloatLane {
            std::vector<std::pair<int64_t, const Expr*>> terms;
            const Expr* c = nullptr;
            double lo = 0, hi = 0;
        };
        std::vector<FloatLane> floatLanes;
        // Objects as the loop entered them, each to be of exactly a class (clsflag, the way where
        // it is not out of the region): the slot and the global holding the class; words 112 on.
        std::vector<std::pair<int64_t, int64_t>> classChecks;
    };
    // An index as base + coef * counter + k: base null or an operand the same each time round.
    struct Lin {
        const Expr* base = nullptr;
        int64_t coef = 0, k = 0;
    };
    template <typename Changed, typename Written>
    static bool linear(const Expr* e, Lin& out, int64_t scale, const Changed& changed, const Written& written) {
        if (e == nullptr || e->cls != CI || scale < -64 || scale > 64) return false;
        if (e->kind == Expr::Counter) return out.coef += scale, true;
        if (e->kind == Expr::KInt) {
            if (e->ki < -(int64_t{1} << 40) || e->ki > (int64_t{1} << 40)) return false;
            return out.k += e->ki * scale, true;
        }
        if (e->kind == Expr::Bin && e->op == '+') return linear(e->a, out, scale, changed, written) && linear(e->b, out, scale, changed, written);
        if (e->kind == Expr::Bin && e->op == '*') {
            if (e->a->kind == Expr::KInt && e->a->ki >= 1 && e->a->ki <= 64) return linear(e->b, out, scale * e->a->ki, changed, written);
            if (e->b->kind == Expr::KInt && e->b->ki >= 1 && e->b->ki <= 64) return linear(e->a, out, scale * e->b->ki, changed, written);
            return false;
        }
        if (scale == 1 && out.base == nullptr && fixedOperand(e) && !changed(e) && !written(e)) return out.base = e, true;
        return false;
    }
    static bool kf(const Expr* e, double v) { return e != nullptr && e->kind == Expr::KFloat && e->kf == v; }
    // `min(hi, max(lo, x))` as WinterWolf writes Math.min(hi, Math.max(lo, x)), either way round
    // each: x, or null.
    static const Expr* held(const Expr* e, double lo, double hi) {
        if (e == nullptr || e->kind != Expr::Min || e->cls != CF) return nullptr;
        const Expr* inner = kf(e->a, hi) ? e->b : kf(e->b, hi) ? e->a : nullptr;
        if (inner == nullptr || inner->kind != Expr::Max || inner->cls != CF) return nullptr;
        return kf(inner->a, lo) ? inner->b : kf(inner->b, lo) ? inner->a : nullptr;
    }
    // x + c (either way round): x, or null.
    static const Expr* plus(const Expr* e, double c) {
        if (e == nullptr || e->kind != Expr::Bin || e->cls != CF || e->op != '+') return nullptr;
        return kf(e->a, c) ? e->b : kf(e->b, c) ? e->a : nullptr;
    }
    // A colour's part as numeric.ww's __colorPart makes it from v: Math.min(255.0, Math.max(0.0,
    // v + 0.5)).toInt().toByte(): v, or null.
    static const Expr* colorPart(const Expr* e) {
        if (e == nullptr || e->kind != Expr::ToByte || e->a == nullptr || e->a->kind != Expr::ToInt) return nullptr;
        return plus(held(e->a->a, 0.0, 255.0), 0.5);
    }
    // Four floats a pixel each plus a gathered float times a weight (kLoopFGather4, 2026-11-15:
    // numeric.ww's __gatherMulAdd, scaling's across pass, a place of taps for every pixel):
    // `out[o + p] = out[o + p] + line[c + p] * w` for p from 0 to 3, o the out base plus four
    // times the counter, c four times the int at an index list's base plus the counter, w the
    // float at a weight list's same place. Words 50 to 52 the out base (50: 0 none, 1 an
    // operand), 63 to 65 the base of the index and the weight lists, 66 the constant added there,
    // 129 the weight list (looked at once).
    template <typename Changed, typename Written>
    bool gather4(const Followed& fw, Ahead& ah, const Changed& changed, const Written& written) {
        if (fw.stores.size() != 4) return false;
        int out = -1, line = -1, ilist = -1, wlist = -1;
        const Expr* c = nullptr;
        const Expr* w = nullptr;
        Lin outAt;
        for (int p = 0; p < 4; p++) {
            const Followed::Store& st = fw.stores[static_cast<size_t>(p)];
            if (st.stem != "hsetf" || st.index == nullptr || st.value == nullptr) return false;
            Lin o;
            if (!linear(st.index, o, 1, changed, written) || o.coef != 4 || o.k != p) return false;
            if (p == 0) out = st.list, outAt = o;
            else if (st.list != out || !same(o.base, outAt.base)) return false;
            const Expr* v = st.value;
            if (v->kind != Expr::Bin || v->op != '+' || v->cls != CF) return false;
            const Expr* old = v->a->kind == Expr::Load ? v->a : v->b;
            const Expr* mul = old == v->a ? v->b : v->a;
            if (old->kind != Expr::Load || old->list != out || old->cls != CF || !same(old->b, st.index)) return false;
            if (mul->kind != Expr::Bin || mul->op != '*' || mul->cls != CF) return false;
            const Expr* got = mul->a;
            const Expr* wt = mul->b;
            if (got->kind != Expr::Load || got->cls != CF || wt->kind != Expr::Load || wt->cls != CF) return false;
            if (p == 0) line = got->list, w = wt;
            else if (got->list != line || !same(wt, w)) return false;
            // The gathered index: c (four times the int read) for p = 0, c + p after.
            const Expr* at = got->b;
            if (p > 0) {
                if (at->kind != Expr::Bin || at->op != '+' || at->cls != CI) return false;
                const Expr* k = at->a->kind == Expr::KInt ? at->a : at->b;
                if (k->kind != Expr::KInt || k->ki != p) return false;
                at = k == at->a ? at->b : at->a;
            }
            if (p == 0) c = at;
            else if (!same(at, c)) return false;
        }
        // c = the int at the index list's place, times 4; w the float at the weight list's same place.
        if (c->kind != Expr::Bin || c->op != '*' || c->cls != CI) return false;
        const Expr* four = c->a->kind == Expr::KInt ? c->a : c->b;
        const Expr* idx = four == c->a ? c->b : c->a;
        if (four->kind != Expr::KInt || four->ki != 4 || idx->kind != Expr::Load || idx->cls != CI) return false;
        ilist = idx->list, wlist = w->list;
        Lin ii, wi;
        if (!linear(idx->b, ii, 1, changed, written) || !linear(w->b, wi, 1, changed, written) || ii.coef != 1 || wi.coef != 1 || ii.k != wi.k ||
            !same(ii.base, wi.base))
            return false;
        if (out < 0 || line < 0 || ilist < 0 || wlist < 0 || out == line || out == ilist || out == wlist) return false;
        ah.shape = 27;  // kLoopFGather4
        ah.out = out, ah.a = line, ah.b = ilist;
        ah.baseA = outAt.base, ah.fromBase = ii.base;
        ah.copyWhat[0] = ii.k, ah.copyWhat[1] = wlist;
        return true;
    }
    // Colours made four floats a pixel and back (2026-11-15: numeric.ww's __premultiplied and
    // __unpremultiplied, which blurred, scaled and a colour grid's convolve work through): each
    // matched to the expressions those loops are, every operation in the same order.
    //
    // kLoopWToFloats: items of four bytes (a colour) at a base plus the counter, into a list of
    // floats at a base plus four times the counter: the first three bytes each times the fourth
    // over 255.0, then the fourth. Words 50 to 53 the floats' base (50: 0 none, 1 an operand; 53 a
    // constant added), 63 to 66 the items'.
    //
    // kLoopWFromFloats: four floats a pixel into items of a value type of four bytes (a colour)
    // made from them: a = the fourth held from 0 to 255, m = min(1, (a + 0.5) cut) times 255.0
    // over max(a, 0.5), each of the first three bytes the part of a float times m, the fourth
    // the part of a (__colorPart). Words 50 to 53 the items' base, 63 to 66 the floats', 97 the
    // global holding the type and 98 the type (the class mksm checks).
    template <typename Changed, typename Written>
    bool colorFloats(const Followed& fw, Ahead& ah, const Changed& changed, const Written& written) {
        if (ah.iterSlot >= 0) return false;
        auto byteField = [&](const Expr* e, int64_t offset) {
            return e != nullptr && e->kind == Expr::Field && (e->ki & 0xFF) == 1 && ((e->ki >> 8) & 0xFFFFFF) == offset && (e->ki >> 32) == 4;
        };
        if (fw.stores.size() == 4) {
            const Followed::Store* by[4] = {nullptr, nullptr, nullptr, nullptr};
            Lin out[4];
            for (int q = 0; q < 4; q++) {
                const Followed::Store& st = fw.stores[static_cast<size_t>(q)];
                if (st.stem != "hsetf" || st.list != fw.stores[0].list || !linear(st.index, out[q], 1, changed, written) || out[q].coef != 4) return false;
            }
            int64_t k0 = out[0].k;
            for (int q = 1; q < 4; q++) k0 = std::min(k0, out[q].k);
            for (int q = 0; q < 4; q++) {
                const int64_t at = out[q].k - k0;
                if (at < 0 || at > 3 || by[at] != nullptr || !same(out[q].base, out[0].base)) return false;
                by[at] = &fw.stores[static_cast<size_t>(q)];
            }
            const Expr* alpha = by[3]->value;
            if (alpha == nullptr || alpha->kind != Expr::ToFloat || !byteField(alpha->a, 3)) return false;
            const Expr* f3 = alpha->a;
            for (int q = 0; q < 3; q++) {
                const Expr* v = by[q]->value;
                if (v == nullptr || v->kind != Expr::Bin || v->cls != CF || v->op != '*') return false;
                auto part = [&](const Expr* e) {
                    return e->kind == Expr::ToFloat && byteField(e->a, q) && e->a->list == f3->list && same(e->a->b, f3->b);
                };
                auto factor = [&](const Expr* e) {
                    return e->kind == Expr::Bin && e->cls == CF && e->op == '/' && kf(e->b, 255.0) && e->a->kind == Expr::ToFloat && same(e->a->a, f3);
                };
                if (!((part(v->a) && factor(v->b)) || (part(v->b) && factor(v->a)))) return false;
            }
            Lin from;
            if (!linear(f3->b, from, 1, changed, written) || from.coef != 1) return false;
            ah.shape = 24;  // kLoopWToFloats
            ah.out = fw.stores[0].list, ah.a = f3->list;
            ah.baseA = out[0].base, ah.fromBase = from.base;
            ah.copyWhat[0] = k0, ah.copyWhat[1] = from.k;
            return true;
        }
        if (fw.stores.size() != 1 || fw.stores[0].stem != "hsetsm" || fw.made.count(fw.stores[0].source) == 0) return false;
        const Followed::Store& st = fw.stores[0];
        const Followed::Made& made = fw.made.at(st.source);
        if ((static_cast<uint64_t>(st.what) >> 32) != static_cast<uint64_t>(made.id) || ((static_cast<uint64_t>(st.what) >> 24) & 0xFF) != 4 || st.width != 4)
            return false;
        Lin out;
        if (!linear(st.index, out, 1, changed, written) || out.coef != 1) return false;
        const Expr* lanes[4] = {nullptr, nullptr, nullptr, nullptr};
        const Expr* v = made.bytes;
        while (v->kind == Expr::Bin && v->op == 'p') {
            if (v->ki % 8 != 0 || v->ki < 0 || v->ki > 24 || lanes[v->ki / 8] != nullptr) return false;
            lanes[v->ki / 8] = v->b;
            v = v->a;
        }
        if (v->kind != Expr::KInt || v->ki != 0) return false;
        for (const Expr* lane : lanes)
            if (lane == nullptr) return false;
        // The fourth: the float at k + 3 held from 0 to 255, its part.
        const Expr* a = colorPart(lanes[3]);
        const Expr* load3 = held(a, 0.0, 255.0);
        if (load3 == nullptr || load3->kind != Expr::Load || load3->cls != CF) return false;
        Lin from;
        if (!linear(load3->b, from, 1, changed, written) || from.coef != 4) return false;
        const int64_t k0 = from.k - 3;
        // m = min(1, (a + 0.5) cut) as a float, times 255.0 over max(a, 0.5).
        const Expr* m = nullptr;
        auto isM = [&](const Expr* e) {
            if (e == nullptr || e->kind != Expr::Bin || e->cls != CF || e->op != '*') return false;
            auto gate = [&](const Expr* g) {
                if (g->kind != Expr::ToFloat || g->a == nullptr || g->a->kind != Expr::Min || g->a->cls != CI) return false;
                const Expr* x = g->a->a->kind == Expr::KInt && g->a->a->ki == 1 ? g->a->b : g->a->b->kind == Expr::KInt && g->a->b->ki == 1 ? g->a->a : nullptr;
                return x != nullptr && x->kind == Expr::ToInt && same(plus(x->a, 0.5), a);
            };
            auto over = [&](const Expr* d) {
                if (d->kind != Expr::Bin || d->cls != CF || d->op != '/' || !kf(d->a, 255.0) || d->b->kind != Expr::Max) return false;
                const Expr* x = kf(d->b->a, 0.5) ? d->b->b : kf(d->b->b, 0.5) ? d->b->a : nullptr;
                return same(x, a);
            };
            return (gate(e->a) && over(e->b)) || (gate(e->b) && over(e->a));
        };
        for (int q = 0; q < 3; q++) {
            const Expr* x = colorPart(lanes[q]);
            if (x == nullptr || x->kind != Expr::Bin || x->cls != CF || x->op != '*') return false;
            const Expr* load = x->a->kind == Expr::Load ? x->a : x->b->kind == Expr::Load ? x->b : nullptr;
            const Expr* other = load == x->a ? x->b : x->a;
            Lin at;
            if (load == nullptr || load->list != load3->list || !linear(load->b, at, 1, changed, written) || at.coef != 4 || at.k != k0 + q ||
                !same(at.base, from.base))
                return false;
            if (m == nullptr) {
                if (!isM(other)) return false;
                m = other;
            } else if (!same(other, m)) {
                return false;
            }
        }
        ah.shape = 25;  // kLoopWFromFloats
        ah.out = st.list, ah.a = load3->list;
        ah.baseA = out.base, ah.fromBase = from.base;
        ah.copyWhat[0] = out.k, ah.copyWhat[1] = k0;
        ah.mixWords = {0, made.global, made.cls};
        return true;
    }
    // The normal blend of a row (kLoopWBlendNormal, 2026-11-15: numeric.ww's __blendNormalRow):
    // each backdrop pixel d (items of four bytes at a base plus the counter) set from source pixel
    // s (another list's, the same way), skipped where sa = u[s.alpha] * opacity is at most 0;
    // with ba = u[d.alpha] and ao = sa + ba (1 - sa), each part c of the three
    // held((sa ((1 - ba) u[s.c] + ba u[s.c]) + ba (1 - sa) u[d.c]) / ao), alpha held(ao), held(v)
    // = (min(1, max(0, v)) 255 + 0.5) cut: u a list of floats (the bytes over 255). Matched by
    // its expressions written out with each leaf named by what it is, sums and products and min
    // and max with their two sides in one order (each the same either way round: neither side is
    // ever NaN, opacity checked as it runs), against the same written out for that formula.
    // Words: 50 to 54 where the source is read, 56 to 60 where the backdrop is, 97 and 98 the
    // class Color(...) calls, 129 the opacity, 130 the table.
    bool blendNormal(const Followed& fw, Ahead& ah) {
        if (fw.stores.size() != 1 || fw.stores[0].stem != "hsetsm" || ah.skips.size() != 1) return false;
        const Followed::Store& st = fw.stores[0];
        auto madeAt = fw.made.find(st.source);
        if (madeAt == fw.made.end()) return false;
        const Followed::Made& made = madeAt->second;
        if ((static_cast<uint64_t>(st.what) >> 32) != static_cast<uint64_t>(made.id) || ((static_cast<uint64_t>(st.what) >> 24) & 0xFF) != 4 || st.width != 4)
            return false;
        // The leaves by what they are: S0 to S3 the source's bytes, D0 to D3 the backdrop's, P the
        // opacity, u[...] the table's floats.
        int source = -1, table = -1;
        const Expr* sourceIndex = nullptr;
        const Expr* opacity = nullptr;
        bool bad = false;
        auto fmt = [](double v) {
            char text[40];
            std::snprintf(text, sizeof text, "%.17g", v);
            return std::string(text);
        };
        auto bin = [](char op, std::string a, std::string b) {
            if ((op == '+' || op == '*') && b < a) std::swap(a, b);
            return "(" + a + op + b + ")";
        };
        auto two = [](const char* name, std::string a, std::string b) {
            if (b < a) std::swap(a, b);
            return std::string(name) + "(" + a + "," + b + ")";
        };
        std::function<std::string(const Expr*)> show = [&](const Expr* e) -> std::string {
            if (e == nullptr || bad) return bad = true, "";
            switch (e->kind) {
                case Expr::KFloat: return fmt(e->kf);
                case Expr::KInt: return std::to_string(e->ki);
                case Expr::Field: {
                    if ((e->ki & 0xFF) != 1 || (e->ki >> 32) != 4) return bad = true, "";
                    const int64_t offset = (e->ki >> 8) & 0xFFFFFF;
                    if (e->list == st.list && same(e->b, st.index)) return "D" + std::to_string(offset);
                    if (source < 0 && e->list != st.list) source = e->list, sourceIndex = e->b;
                    if (e->list == source && same(e->b, sourceIndex)) return "S" + std::to_string(offset);
                    return bad = true, "";
                }
                case Expr::Load: {
                    if (e->cls != CF) return bad = true, "";
                    if (table < 0) table = e->list;
                    if (e->list != table) return bad = true, "";
                    return "u[" + show(e->b) + "]";
                }
                case Expr::Inv: {
                    if (e->cls != CF) return bad = true, "";
                    if (opacity == nullptr) opacity = e;
                    if (!same(e, opacity)) return bad = true, "";
                    return "P";
                }
                case Expr::Bin: return bin(e->op, show(e->a), show(e->b));
                case Expr::Min: return two("min", show(e->a), show(e->b));
                case Expr::Max: return two("max", show(e->a), show(e->b));
                case Expr::ToByte: return "byte(" + show(e->a) + ")";
                case Expr::ToInt: return "int(" + show(e->a) + ")";
                case Expr::ToFloat: return "float(" + show(e->a) + ")";
                default: return bad = true, "";
            }
        };
        // The formula, written out the same way.
        const std::string one = fmt(1.0), zero = fmt(0.0);
        auto u = [](const std::string& x) { return "u[" + x + "]"; };
        const std::string sa = bin('*', u("S3"), "P"), ba = u("D3");
        const std::string ao = bin('+', sa, bin('*', ba, bin('-', one, sa)));
        auto held = [&](const std::string& v) {
            return "byte(int(" + bin('+', bin('*', two("min", one, two("max", zero, v)), fmt(255.0)), fmt(0.5)) + "))";
        };
        auto part = [&](int c) {
            const std::string cs = u("S" + std::to_string(c)), cb = u("D" + std::to_string(c));
            const std::string cr = bin('+', bin('*', bin('-', one, ba), cs), bin('*', ba, cs));
            return held(bin('/', bin('+', bin('*', sa, cr), bin('*', bin('*', ba, bin('-', one, sa)), cb)), ao));
        };
        // The four bytes, down to nothing (a value made from them alone).
        const Expr* lanes[4] = {nullptr, nullptr, nullptr, nullptr};
        const Expr* v = made.bytes;
        while (v->kind == Expr::Bin && v->op == 'p') {
            if (v->ki % 8 != 0 || v->ki < 0 || v->ki > 24 || lanes[v->ki / 8] != nullptr) return false;
            lanes[v->ki / 8] = v->b;
            v = v->a;
        }
        if (v->kind != Expr::KInt || v->ki != 0) return false;
        for (int c = 0; c < 4; c++)
            if (lanes[c] == nullptr || show(lanes[c]) != (c < 3 ? part(c) : held(ao)) || bad) return false;
        // The skip: sa <= 0.
        const Followed::Cmp& g = ah.skips[0];
        if (g.op != 2 || show(g.a) != sa || g.b == nullptr || g.b->kind != Expr::KFloat || g.b->kf != 0.0 || bad) return false;
        if (source < 0 || table < 0 || opacity == nullptr || source == st.list) return false;
        // Each at a base plus the counter.
        Ahead out;
        if (!fieldIndex(sourceIndex, ah) || !fieldIndex(st.index, out)) return false;
        ah.outMode = out.baseMode, ah.outA = out.baseA, ah.outB = out.baseB;
        ah.shape = 28;  // kLoopWBlendNormal
        ah.a = source, ah.out = st.list, ah.p1 = opacity;
        ah.mixWords = {made.global, made.cls, table};
        return true;
    }
    // A formula to match an expression against (2026-11-15, bilinear sampling): a node of two
    // sides (+ - * / and m min, M max), or of one (f as a float, i cut to an int, b as a byte, F
    // floored, a an int's size); an int or a float constant; a byte field of an item four bytes wide of a list
    // named so, at an index matching its one side; or any expression named so, the same each
    // place it is named. Sums, products, min and max match either way round (the same either way
    // round where no side is NaN: a template using one checks that as it runs).
    struct Pat {
        enum Kind { Any, Node, Int, Float, Field, Load } kind = Node;
        char op = 0;
        std::string name;  // Any, Field: the expression's or the list's name
        int64_t ki = 0;    // Int; Field: the byte's offset
        double kf = 0;
        std::shared_ptr<const Pat> a, b;
    };
    using PatP = std::shared_ptr<const Pat>;
    static PatP patAny(const char* name) {
        Pat p;
        p.kind = Pat::Any, p.name = name;
        return std::make_shared<const Pat>(p);
    }
    static PatP patInt(int64_t v) {
        Pat p;
        p.kind = Pat::Int, p.ki = v;
        return std::make_shared<const Pat>(p);
    }
    static PatP patFloat(double v) {
        Pat p;
        p.kind = Pat::Float, p.kf = v;
        return std::make_shared<const Pat>(p);
    }
    static PatP patOp(char op, PatP a, PatP b = nullptr) {
        Pat p;
        p.op = op, p.a = std::move(a), p.b = std::move(b);
        return std::make_shared<const Pat>(p);
    }
    static PatP patField(const char* list, PatP index, int64_t offset) {
        Pat p;
        p.kind = Pat::Field, p.name = list, p.a = std::move(index), p.ki = offset;
        return std::make_shared<const Pat>(p);
    }
    // An item of a list of floats (float) or of ints (!float) named so, at an index matching `index`.
    static PatP patLoad(const char* list, PatP index, bool isFloat) {
        Pat p;
        p.kind = Pat::Load, p.name = list, p.a = std::move(index), p.ki = isFloat ? 1 : 0;
        return std::make_shared<const Pat>(p);
    }
    struct Bound {
        std::map<std::string, const Expr*> exprs;
        std::map<std::string, int> lists;
        int64_t budget = 1000000;  // steps it may take, trying sides both ways round
    };
    static bool matches(const Pat& p, const Expr* e, Bound& b) {
        if (e == nullptr || --b.budget < 0) return false;
        switch (p.kind) {
            case Pat::Any: {
                auto at = b.exprs.find(p.name);
                if (at != b.exprs.end()) return same(at->second, e);
                b.exprs[p.name] = e;
                return true;
            }
            case Pat::Int: return e->kind == Expr::KInt && e->ki == p.ki;
            case Pat::Float: return e->kind == Expr::KFloat && std::memcmp(&e->kf, &p.kf, 8) == 0;
            case Pat::Field: {
                if (e->kind != Expr::Field || (e->ki & 0xFF) != 1 || (e->ki >> 32) != 4 || ((e->ki >> 8) & 0xFFFFFF) != p.ki) return false;
                auto at = b.lists.find(p.name);
                if (at != b.lists.end() && at->second != e->list) return false;
                b.lists[p.name] = e->list;
                return matches(*p.a, e->b, b);
            }
            case Pat::Load: {
                if (e->kind != Expr::Load || e->cls != (p.ki == 1 ? CF : CI)) return false;
                auto at = b.lists.find(p.name);
                if (at != b.lists.end() && at->second != e->list) return false;
                b.lists[p.name] = e->list;
                return matches(*p.a, e->b, b);
            }
            case Pat::Node: break;
        }
        switch (p.op) {
            case 'f': return e->kind == Expr::ToFloat && matches(*p.a, e->a, b);
            case 'i': return e->kind == Expr::ToInt && matches(*p.a, e->a, b);
            case 'b': return e->kind == Expr::ToByte && matches(*p.a, e->a, b);
            case 'F': return e->kind == Expr::Floor && matches(*p.a, e->a, b);
            case 'a': return e->kind == Expr::Abs && matches(*p.a, e->a, b);
            default: break;
        }
        const bool minMax = p.op == 'm' || p.op == 'M';
        if (minMax ? e->kind != (p.op == 'm' ? Expr::Min : Expr::Max) : (e->kind != Expr::Bin || e->op != p.op)) return false;
        Bound before = b;
        if (matches(*p.a, e->a, b) && matches(*p.b, e->b, b)) return true;
        if (p.op == '-' || p.op == '/') return false;
        const int64_t budget = b.budget;
        b = std::move(before);
        b.budget = budget;
        return matches(*p.a, e->b, b) && matches(*p.b, e->a, b);
    }
    // Bilinear sampling of a row (kLoopWSampleBilinear, 2026-11-15: image.ww's __sampleBilinear,
    // a transformed picture's pixels): with x and y floats of a list at a base plus the counter
    // (the item skipped where x is less than a constant), the four pixels round (x, y) of a
    // picture w by h, each place held to it, mixed by x's and y's parts past their floors, each
    // part times alpha / 255, then as image.ww's __premultipliedColor makes a colour of them, set
    // at a base plus the counter of another list. Words: 50 to 54 where x is read, 56 to 60
    // where the colour is set, 63 to 67 where y is read, 97 and 98 the class Color(...) calls,
    // 7 the skip's constant, 130 and 131 w, 132 and 133 h.
    bool sampleBilinear(const Followed& fw, Ahead& ah) {
        if (fw.stores.size() != 1 || fw.stores[0].stem != "hsetsm" || ah.skips.size() != 1) return false;
        const Followed::Store& st = fw.stores[0];
        auto madeAt = fw.made.find(st.source);
        if (madeAt == fw.made.end()) return false;
        const Followed::Made& made = madeAt->second;
        if ((static_cast<uint64_t>(st.what) >> 32) != static_cast<uint64_t>(made.id) || ((static_cast<uint64_t>(st.what) >> 24) & 0xFF) != 4 || st.width != 4)
            return false;
        const Expr* lanes[4] = {nullptr, nullptr, nullptr, nullptr};
        const Expr* v = made.bytes;
        while (v->kind == Expr::Bin && v->op == 'p') {
            if (v->ki % 8 != 0 || v->ki < 0 || v->ki > 24 || lanes[v->ki / 8] != nullptr) return false;
            lanes[v->ki / 8] = v->b;
            v = v->a;
        }
        if (v->kind != Expr::KInt || v->ki != 0) return false;
        // The formula, as image.ww writes it.
        const PatP x = patAny("x"), y = patAny("y"), w = patAny("w"), h = patAny("h");
        const PatP fx = patOp('F', x), fy = patOp('F', y);
        const PatP u = patOp('-', x, patOp('f', fx)), t = patOp('-', y, patOp('f', fy));
        auto held = [&](PatP i, PatP top) { return patOp('m', patOp('M', std::move(i), patInt(0)), patOp('-', std::move(top), patInt(1))); };
        const PatP x0 = held(fx, w), x1 = held(patOp('+', fx, patInt(1)), w);
        const PatP y0 = patOp('*', held(fy, h), w), y1 = patOp('*', held(patOp('+', fy, patInt(1)), h), w);
        const PatP at[4] = {patOp('+', y0, x0), patOp('+', y0, x1), patOp('+', y1, x0), patOp('+', y1, x1)};
        PatP al[4], k[4];
        for (int q = 0; q < 4; q++) al[q] = patOp('f', patField("px", at[q], 3)), k[q] = patOp('/', al[q], patFloat(255.0));
        const PatP su = patOp('-', patFloat(1.0), u), st1 = patOp('-', patFloat(1.0), t);
        auto mixed = [&](PatP p0, PatP p1, PatP p2, PatP p3) {
            return patOp('+', patOp('*', patOp('+', patOp('*', p0, su), patOp('*', p1, u)), st1), patOp('*', patOp('+', patOp('*', p2, su), patOp('*', p3, u)), t));
        };
        auto part = [&](int c) {
            PatP p[4];
            for (int q = 0; q < 4; q++) p[q] = patOp('*', patOp('f', patField("px", at[q], c)), k[q]);
            return mixed(p[0], p[1], p[2], p[3]);
        };
        const PatP a = patOp('m', patFloat(255.0), patOp('M', patFloat(0.0), mixed(al[0], al[1], al[2], al[3])));
        const PatP ab = patOp('i', patOp('+', a, patFloat(0.5)));
        const PatP mul = patOp('*', patOp('f', patOp('m', patInt(1), ab)), patOp('/', patFloat(255.0), patOp('M', a, patFloat(1.0e-300))));
        auto byteOf = [&](PatP p) { return patOp('b', patOp('i', patOp('m', patFloat(255.0), patOp('M', patFloat(0.0), patOp('+', std::move(p), patFloat(0.5)))))); };
        Bound b;
        for (int c = 0; c < 4; c++)
            if (!matches(c < 3 ? *byteOf(patOp('*', part(c), mul)) : *patOp('b', ab), lanes[c], b)) return false;
        // The skip: x below a constant.
        const Followed::Cmp& g = ah.skips[0];
        if (g.op != 1 || !same(g.a, b.exprs["x"]) || g.b == nullptr || g.b->kind != Expr::KFloat) return false;
        // x and y floats of one list at a base plus the counter; w and h the same each time round;
        // the picture's list neither that nor the one set.
        const Expr* ex = b.exprs["x"];
        const Expr* ey = b.exprs["y"];
        const Expr* ew = b.exprs["w"];
        const Expr* eh = b.exprs["h"];
        const int px = b.lists.count("px") != 0 ? b.lists["px"] : -1;
        if (ex == nullptr || ey == nullptr || ex->kind != Expr::Load || ey->kind != Expr::Load || ex->cls != CF || ex->list != ey->list || !fixedOperand(ew) ||
            !fixedOperand(eh) || px < 0 || px == st.list || px == ex->list || ex->list == st.list)
            return false;
        Ahead out, ya;
        if (!fieldIndex(ex->b, ah) || !fieldIndex(ey->b, ya) || !fieldIndex(st.index, out)) return false;
        ah.outMode = out.baseMode, ah.outA = out.baseA, ah.outB = out.baseB;
        ah.yMode = ya.baseMode, ah.yA = ya.baseA, ah.yB = ya.baseB;
        ah.shape = 29;  // kLoopWSampleBilinear
        ah.a = ex->list, ah.b = px, ah.out = st.list, ah.sizeW = ew, ah.sizeH = eh;
        ah.mixWords = {made.global, made.cls};
        std::memcpy(&ah.words[0], &g.b->kf, 8);
        return true;
    }
    // Pixels gathered and made four floats as they are added (kLoopWGatherPixels, 2026-11-15:
    // numeric.ww's __gatherPixels, scaling's across pass reading the picture itself): for each
    // pixel c = px[from + idx[i + x]] (items four bytes wide), m = c[3] as a float over 255.0, w =
    // weight[i + x], `out[o + p] = out[o + p] + c[p] * m * w` for p from 0 to 2 and `out[o + 3] =
    // out[o + 3] + c[3] * w`, o the out base plus four times the counter. Words: 50 to 53 the out
    // base (50: 0 none, 1 an operand; 53 a constant), 63 to 66 the index and weight lists' base, 129
    // the weight list, 130 to 132 `from` (130: 0 none, 1 an operand); 7: 1 where each is 0.0 plus
    // the product, not the float there plus it (the first tap of a row's sums).
    template <typename Changed, typename Written>
    bool gatherPixels(const Followed& fw, Ahead& ah, const Changed& changed, const Written& written) {
        if (fw.stores.size() != 4 || ah.iterSlot >= 0 || !fw.made.empty()) return false;
        Bound b;
        Lin outAt;
        int first = -1;  // 0.0 plus each, not the float there (the first of a row's sums)
        for (int p = 0; p < 4; p++) {
            const Followed::Store& st = fw.stores[static_cast<size_t>(p)];
            if (st.stem != "hsetf" || st.index == nullptr || st.value == nullptr) return false;
            const std::string own = "o" + std::to_string(p);
            const PatP wt = patLoad("w", patAny("wi"), true);
            const PatP part = p < 3 ? patOp('*', patOp('*', patOp('f', patField("px", patAny("c"), p)),
                                                       patOp('/', patOp('f', patField("px", patAny("c"), 3)), patFloat(255.0))),
                                             wt)
                                    : patOp('*', patOp('f', patField("px", patAny("c"), 3)), wt);
            Bound tried = b;
            if (first != 1 && matches(*patOp('+', patLoad("out", patAny(own.c_str()), true), part), st.value, tried)) {
                first = 0;
                b = std::move(tried);
                if (b.lists["out"] != st.list || !same(b.exprs[own], st.index)) return false;
            } else if (first != 0 && matches(*patOp('+', patFloat(0.0), part), st.value, b)) {
                first = 1;
            } else {
                return false;
            }
            Lin o;
            if (!linear(st.index, o, 1, changed, written) || o.coef != 4) return false;
            if (p == 0) outAt = o;
            else if (o.k != outAt.k + p || !same(o.base, outAt.base)) return false;
        }
        // c = from + idx[i + x] (or idx[i + x] alone), the weight at the same place.
        const Expr* c = b.exprs["c"];
        const Expr* from = nullptr;
        const Expr* load = c;
        if (c != nullptr && c->kind == Expr::Bin && c->op == '+' && c->cls == CI) {
            load = c->a->kind == Expr::Load ? c->a : c->b;
            from = load == c->a ? c->b : c->a;
            if (!fixedOperand(from) || changed(from) || written(from)) return false;
        }
        if (load == nullptr || load->kind != Expr::Load || load->cls != CI) return false;
        Lin ii, wi;
        if (!linear(load->b, ii, 1, changed, written) || ii.coef != 1 || !linear(b.exprs["wi"], wi, 1, changed, written) || wi.coef != 1 || wi.k != ii.k ||
            !same(wi.base, ii.base))
            return false;
        const int out = fw.stores[0].list, px = b.lists["px"], wl = b.lists["w"];
        if (px == out || load->list == out || wl == out) return false;
        ah.shape = 31;  // kLoopWGatherPixels
        ah.out = out, ah.a = px, ah.b = load->list;
        ah.baseA = outAt.base, ah.fromBase = ii.base, ah.yA = from;
        ah.copyWhat[0] = outAt.k, ah.copyWhat[1] = ii.k, ah.copyWhat[2] = wl;
        ah.words[0] = first;
        return true;
    }
    // Four multiply-adds of a row in one pass (kLoopFMulAdd4, 2026-11-15: numeric.ww's
    // __mulAdd4, a blur's taps four at a time): out[o + j] = (((out[o + j] + a[b0 + j] * w0) + a[b1 +
    // j] * w1) + a[b2 + j] * w2) + a[b3 + j] * w3, or the first product in place of out's float to
    // start; each base the counter plus what is the same each time round, each weight a float the
    // same each time round, `out` not `a`. Words: 50 to 53 out's base (50: 0 none, 1 an operand; 53
    // a constant), from 130 four a read's (the same), 146 to 149 the weights, 7 1 to start.
    template <typename Changed, typename Written>
    bool mulAdd4(const Followed& fw, Ahead& ah, const Changed& changed, const Written& written) {
        if (fw.stores.size() != 1 || fw.stores[0].stem != "hsetf" || ah.iterSlot >= 0 || fw.stores[0].index == nullptr) return false;
        const Followed::Store& st = fw.stores[0];
        auto product = [](int q) {
            const std::string i = "i" + std::to_string(q), w = "w" + std::to_string(q);
            return patOp('*', patLoad("a", patAny(i.c_str()), true), patAny(w.c_str()));
        };
        auto sum = [&](PatP start) { return patOp('+', patOp('+', patOp('+', patOp('+', std::move(start), product(0)), product(1)), product(2)), product(3)); };
        const PatP firstForm = patOp('+', patOp('+', patOp('+', product(0), product(1)), product(2)), product(3));
        Bound b;
        int first = 0;
        if (matches(*sum(patLoad("out", patAny("o"), true)), st.value, b)) {
            if (b.lists["out"] != st.list || !same(b.exprs["o"], st.index)) return false;
        } else {
            b = Bound{};
            if (!matches(*firstForm, st.value, b)) return false;
            first = 1;
        }
        const int a = b.lists["a"];
        if (a == st.list) return false;
        Lin o;
        if (!linear(st.index, o, 1, changed, written) || o.coef != 1) return false;
        for (int q = 0; q < 4; q++) {
            const std::string i = "i" + std::to_string(q), w = "w" + std::to_string(q);
            Lin at;
            if (!linear(b.exprs[i], at, 1, changed, written) || at.coef != 1) return false;
            const Expr* wt = b.exprs[w];
            if (wt == nullptr || wt->cls != CF || !(wt->kind == Expr::KFloat || wt->kind == Expr::Inv) || changed(wt)) return false;
            ah.fourBase[q] = at.base, ah.fourK[q] = at.k, ah.fourWeight[q] = wt;
        }
        ah.shape = 32;  // kLoopFMulAdd4
        ah.out = st.list, ah.a = a;
        ah.baseA = o.base, ah.copyWhat[0] = o.k;
        ah.words[0] = first;
        return true;
    }
    // How far apart two pixels are (kLoopWApartItems, 2026-11-15: numeric.ww's __regionApart, a
    // row of regions' neighbours): out[o + j] = the most |p.c - q.c| of the four byte fields c, p
    // and q items four bytes wide at their bases plus the counter, `out` a list of ints. Words: 50
    // to 53 where it writes (50: 0 no operand, 1 one; 53 a constant added), 63 to 66 where p is,
    // 130 to 133 where q is.
    template <typename Changed, typename Written>
    bool apartItems(const Followed& fw, Ahead& ah, const Changed& changed, const Written& written) {
        if (fw.stores.size() != 1 || fw.stores[0].stem != "hsetwi" || ah.iterSlot >= 0 || !fw.made.empty() || fw.stores[0].index == nullptr) return false;
        const Followed::Store& st = fw.stores[0];
        auto apart = [](int c) {
            return patOp('a', patOp('-', patField("p", patAny("i"), c), patField("q", patAny("j"), c)));
        };
        Bound b;
        if (!matches(*patOp('M', patOp('M', apart(0), apart(1)), patOp('M', apart(2), apart(3))), st.value, b)) return false;
        Lin o, p, q;
        if (!linear(st.index, o, 1, changed, written) || o.coef != 1 || !linear(b.exprs["i"], p, 1, changed, written) || p.coef != 1 ||
            !linear(b.exprs["j"], q, 1, changed, written) || q.coef != 1)
            return false;
        const int lp = b.lists["p"], lq = b.lists["q"];
        if (lp == st.list || lq == st.list) return false;
        ah.shape = 30;  // kLoopWApartItems
        ah.out = st.list, ah.a = lp, ah.b = lq;
        ah.baseA = o.base, ah.fromBase = p.base, ah.yA = q.base;
        ah.copyWhat[0] = o.k, ah.copyWhat[1] = p.k, ah.copyWhat[2] = q.k;
        return true;
    }
    // Byte fields of each item counted into a list of ints (kLoopWCountItems, 2026-11-15: a
    // histogram, `levels[256 + px[p].green] += 1`; a palette's bins, `bins[32768 + key] += g` with
    // `key = (r >> 3) << 10 | (g >> 3) << 5 | b >> 3`, see-through pixels skipped): every store
    // `counts[K + key] = counts[K + key] + v`, K a constant, the key one byte field or the one
    // key the stores share (byte fields each shifted right and then left, or'd together), v a
    // constant or a byte field (`-=` a constant taken away); up to eight stores, all into one list
    // of ints, the fields of one item of a list of a value type's items at a base plus the
    // counter; an item skipped where a byte field compares so with a constant. The template does
    // them in order for each item, as the steps would. Words: 50 to 54 where the items are read
    // (fieldIndex); 128 how many stores, 129 the items' width; 130 how many terms the shared key
    // has, three each from 131 (the field's offset, the shifts right and left); 143 the skip's
    // comparison (0 none, else as a guard's), 144 its field's offset, 145 its constant; from 146
    // four a store: K, its own field's offset or -1 for the shared key, 0 for a constant v or 1
    // for a field, and v or the field's offset.
    bool countItems(const Followed& fw, Ahead& ah) {
        if (fw.stores.empty() || fw.stores.size() > 8 || !fw.made.empty() || !fw.places.empty() || ah.skips.size() > 1) return false;
        int out = -1, items = -1;
        const Expr* index = nullptr;
        int64_t width = 0;
        // A byte field of the one item every field is of: its offset, or -1.
        auto byteOf = [&](const Expr* f) -> int64_t {
            if (f == nullptr || f->kind != Expr::Field || (f->ki & 0xFF) != 1) return -1;
            if (items < 0) items = f->list, index = f->b, width = f->ki >> 32;
            else if (f->list != items || !same(f->b, index) || (f->ki >> 32) != width) return -1;
            const int64_t offset = (f->ki >> 8) & 0xFFFFFF;
            return offset < width ? offset : -1;
        };
        // The shared key: an or of terms, each a byte field shifted right, then left.
        const Expr* shared = nullptr;
        std::vector<int64_t> terms;
        std::function<bool(const Expr*)> keyTerms = [&](const Expr* e) -> bool {
            if (e->kind == Expr::Bin && e->op == '|' && e->cls == CI) return keyTerms(e->a) && keyTerms(e->b);
            int64_t shl = 0, shr = 0;
            if (e->kind == Expr::Bin && e->op == '<' && e->b->kind == Expr::KInt) shl = e->b->ki, e = e->a;
            if (e->kind == Expr::Bin && e->op == '>' && e->b->kind == Expr::KInt) shr = e->b->ki, e = e->a;
            const int64_t offset = byteOf(e);
            if (offset < 0 || shl < 0 || shl > 31 || shr < 0 || shr > 7 || terms.size() >= 12) return false;
            terms.push_back(offset), terms.push_back(shr), terms.push_back(shl);
            return true;
        };
        std::vector<int64_t> words;
        for (const Followed::Store& st : fw.stores) {
            if (st.stem != "hsetwi" || st.index == nullptr || st.value == nullptr) return false;
            if (out < 0) out = st.list;
            else if (st.list != out) return false;
            const Expr* f = st.index;
            int64_t K = 0;
            if (f->kind == Expr::Bin && f->op == '+' && f->cls == CI) {
                if (f->a->kind == Expr::KInt) K = f->a->ki, f = f->b;
                else if (f->b->kind == Expr::KInt) K = f->b->ki, f = f->a;
                else return false;
            }
            int64_t own = byteOf(f);
            if (own < 0) {
                if (shared == nullptr) {
                    if (!keyTerms(f)) return false;
                    shared = f;
                } else if (!same(shared, f)) {
                    return false;
                }
            }
            // The count plus a constant or a byte field, or (`-=`) less a constant.
            const Expr* v = st.value;
            if (v->kind != Expr::Bin || (v->op != '+' && v->op != '-') || v->cls != CI) return false;
            const Expr* load = v->op == '-' || v->a->kind == Expr::Load ? v->a : v->b;
            const Expr* c = load == v->a ? v->b : v->a;
            if (load->kind != Expr::Load || load->list != out || load->cls != CI || !same(load->b, st.index)) return false;
            int64_t kind, value;
            if (c->kind == Expr::KInt) {
                if (c->ki < -(1 << 20) || c->ki > (1 << 20)) return false;
                kind = 0, value = v->op == '-' ? -c->ki : c->ki;
            } else {
                if (v->op != '+' || (value = byteOf(c)) < 0) return false;
                kind = 1;
            }
            if (K < 0 || K > (int64_t{1} << 40)) return false;
            words.push_back(K), words.push_back(own), words.push_back(kind), words.push_back(value);
        }
        // The skip: a byte field of the item against a constant.
        int64_t skip[3] = {0, 0, 0};
        if (!ah.skips.empty()) {
            const Followed::Cmp& g = ah.skips[0];
            const int64_t offset = byteOf(g.a);
            if (offset < 0 || g.b == nullptr || g.b->kind != Expr::KInt || g.op < 1 || g.op > 6) return false;
            skip[0] = g.op, skip[1] = offset, skip[2] = g.b->ki;
        }
        if (items < 0 || items == out || width <= 0 || width > 0xFFFF || !fieldIndex(index, ah)) return false;
        ah.shape = 26;  // kLoopWCountItems
        ah.a = items, ah.out = out;
        ah.mixWords.assign(18, 0);
        ah.mixWords[0] = static_cast<int64_t>(fw.stores.size()), ah.mixWords[1] = width, ah.mixWords[2] = static_cast<int64_t>(terms.size() / 3);
        for (size_t k = 0; k < terms.size(); k++) ah.mixWords[3 + k] = terms[k];
        ah.mixWords[15] = skip[0], ah.mixWords[16] = skip[1], ah.mixWords[17] = skip[2];
        ah.mixWords.insert(ah.mixWords.end(), words.begin(), words.end());
        return true;
    }
    // How a mix ends (2026-11-13): `>> shift`, `/ divisor` (a constant of 1 or more, which truncates
    // toward zero as C++'s does), or both in either order; `v` the sum before them.
    static bool mixEnd(const Expr*& v, int64_t& shift, int64_t& divisor, bool& divideFirst) {
        shift = 0, divisor = 1, divideFirst = false;
        bool shifted = false, divided = false, shiftOutside = false;
        for (int k = 0; k < 2; k++) {
            if (!shifted && v->kind == Expr::Bin && v->op == '>' && v->b->kind == Expr::KInt) {
                shift = v->b->ki, shifted = true, shiftOutside = !divided;
                v = v->a;
            } else if (!divided && v->kind == Expr::Bin && v->op == '/' && v->cls == CI && v->b->kind == Expr::KInt) {
                divisor = v->b->ki, divided = true;
                v = v->a;
            } else {
                break;
            }
        }
        // Divided first where the division is inside the shift, or there is no shift.
        divideFirst = divided && (!shifted || shiftOutside);
        return shift >= 0 && shift <= 31 && divisor >= 1 && divisor <= (1 << 20);
    }
    // A guard, where it is not one already.
    void addGuard(Ahead& ah, const Followed::Cmp& g) {
        for (const Followed::Cmp& h : ah.guards)
            if (h.op == g.op && same(h.a, g.a) && same(h.b, g.b)) return;
        ah.guards.push_back(g);
    }
    // A value of a value type made from bytes, each one mix of byte fields of an item, a byte
    // field of that item, or a constant, stored into that item, or into another list's item at the
    // counter (kLoopWMixItems, 2026-11-13: a greyscale by image[x, y] = Color(v, v, v, c.alpha), in
    // editPixels, or by map). Words from 96: 96 how (bit 0: into another list), 97 the global the
    // value's class is and 98 that class, 99 the type's number, 100 the size stored (bytes) and the
    // items' widths read and written (bits 8 and 32 on), 101 the constant bits, 102 the bytes' kinds
    // (8 a byte: 0 the constant's, 1 the mix, 2 + the field's offset), 103 the mix's shift and
    // how many it reads, 104 its constant, 105 to 108 each read's weight (high half) and offset.
    bool mixItems(const Followed& fw, Ahead& ah) {
        const Followed::Store& st = fw.stores[0];
        const Followed::Made& made = fw.made.at(st.source);
        if ((static_cast<uint64_t>(st.what) >> 32) != static_cast<uint64_t>(made.id)) return false;
        const uint64_t size = (static_cast<uint64_t>(st.what) >> 24) & 0xFF;
        if (size == 0 || size > 8 || st.width <= 0 || st.width > 0xFFFF || static_cast<uint64_t>(st.width) < size) return false;
        // The bytes, down to the constant they start from.
        std::vector<std::pair<int64_t, const Expr*>> lanes;
        const Expr* v = made.bytes;
        while (v->kind == Expr::Bin && v->op == 'p') {
            lanes.push_back({v->ki, v->b});
            v = v->a;
        }
        if (v->kind != Expr::KInt || lanes.empty()) return false;
        const uint64_t constant = static_cast<uint64_t>(v->ki);
        // The item read: the one list and index every field is of.
        int list = -1;
        const Expr* index = nullptr;
        int64_t readWidth = 0;
        auto field = [&](const Expr* f) {
            if (f->kind != Expr::Field || (f->ki & 0xFF) != 1) return false;
            if (list < 0) list = f->list, index = f->b, readWidth = f->ki >> 32;
            return f->list == list && same(f->b, index) && (f->ki >> 32) == readWidth;
        };
        const Expr* theMix = nullptr;
        uint64_t kinds = 0;
        for (const auto& [shift, e] : lanes) {
            if (shift < 0 || shift % 8 != 0 || static_cast<uint64_t>(shift) / 8 >= size) return false;
            const uint64_t at = static_cast<uint64_t>(shift) / 8;
            if (((kinds >> (8 * at)) & 0xFF) != 0) return false;
            uint64_t kind;
            if (e->kind == Expr::Field) {
                if (!field(e)) return false;
                kind = 2 + ((static_cast<uint64_t>(e->ki) >> 8) & 0xFFFFFF);
                if (kind >= 0x60) return false;  // below the float mixes' kinds
            } else if (e->kind == Expr::ToByte && e->a->kind == Expr::ToInt) {
                // A float mix of byte fields of the item, held between two bounds and cut to a
                // whole number (2026-11-13: __mixColors, greyscale and saturation): 0x60 + its lane.
                Ahead::FloatLane lane;
                if (ah.floatLanes.size() >= 4 || !floatLane(e->a->a, lane, field)) return false;
                kind = 0x60 | ah.floatLanes.size();
                ah.floatLanes.push_back(lane);
            } else if (const Expr* t = e->kind == Expr::ToByte ? e->a : e;
                       t->kind == Expr::Load && t->cls == CI && t->b != nullptr && t->b->kind == Expr::Field && t->list >= 0 && t->list < 6) {
                // A table's byte at a byte of the item (2026-11-13: mapChannels): 0x80, the table's
                // list (as looked at once) times 8, plus the byte's offset. The template takes only
                // a table of bytes, every item a byte, so a check that it is one holds.
                if (!field(t->b)) return false;
                const uint64_t offset = (static_cast<uint64_t>(t->b->ki) >> 8) & 0xFFFFFF;
                if (offset > 7) return false;
                kind = 0x80 | static_cast<uint64_t>(t->list) << 3 | offset;
            } else if (e->kind == Expr::ToByte) {
                if (theMix != nullptr && !same(theMix, e)) return false;
                theMix = e;
                kind = 1;
            } else {
                return false;
            }
            if (kind < 0x80 && kind >= 0x7E) return false;  // a field's offset too far for its kind
            kinds |= kind << (8 * at);
        }
        // The mix: (a sum of byte fields of the item, each times a constant, plus a constant) >> a
        // constant, as a byte.
        int64_t shift = 0, c = 0, divisor = 1;
        bool divideFirst = false;
        std::vector<std::pair<int64_t, int64_t>> terms;  // weight, offset
        if (theMix != nullptr) {
            const Expr* m = theMix->a;
            if (!mixEnd(m, shift, divisor, divideFirst)) return false;
            // Terms added or taken away (2026-11-15: `a * 200 - b * 45 + k`), each with its sign.
            std::function<bool(const Expr*, int64_t)> sum = [&](const Expr* e, int64_t sign) -> bool {
                if (e->cls != CI) return false;
                if (e->kind == Expr::KInt) return e->ki >= -(1 << 28) && e->ki <= (1 << 28) && (c += sign * e->ki, true);
                if (e->kind == Expr::Bin && e->op == '+') return sum(e->a, sign) && sum(e->b, sign);
                if (e->kind == Expr::Bin && e->op == '-') return sum(e->a, sign) && sum(e->b, -sign);
                const Expr* f = e;
                int64_t w = 1;
                if (e->kind == Expr::Bin && e->op == '*') {
                    const Expr* k = e->a->kind == Expr::KInt ? e->a : e->b;
                    f = k == e->a ? e->b : e->a;
                    if (k->kind != Expr::KInt) return false;
                    w = k->ki;
                }
                if (!field(f) || w < -(1 << 20) || w > (1 << 20)) return false;
                terms.push_back({w * sign, (f->ki >> 8) & 0xFFFFFF});
                return true;
            };
            if (!sum(m, 1) || terms.empty() || terms.size() > 4 || c < -(1 << 28) || c > (1 << 28)) return false;
            for (const auto& t : terms)
                if (t.second >= readWidth) return false;
        }
        if (list < 0) return false;
        // Into the item read, or into another list's item at a base of its own plus the counter
        // (2026-11-15: `to[x, y] = ...` from `from[x, y]`, two grids, each y times its width
        // plus x), the item read at its base plus the counter.
        bool into = false;
        const bool add = st.stem == "addsm";
        if (add) {
            // Added at the end of the list in slot st.list (2026-11-15: out.add(Color(...)), the
            // item read by a for over another list, or at a base plus the counter).
            if (st.width != readWidth || fw.trueAt < 0) return false;
        } else if (st.list == list && same(st.index, index)) {
            if (st.width != readWidth) return false;
        } else if (st.list != list) {
            Ahead out;
            if (!fieldIndex(st.index, out)) return false;
            ah.outMode = out.baseMode, ah.outA = out.baseA, ah.outB = out.baseB;
            into = true;
        } else {
            return false;
        }
        if (!fieldIndex(index, ah)) return false;
        // A for over a list (its items one after another), and an add only in one: the runner cuts
        // the count to the list's room, which a counted loop would take back as its own.
        if (ah.iterSlot >= 0 ? (!add || ah.baseMode != 0) : add) return false;
        ah.shape = 19;  // kLoopWMixItems
        ah.a = list;
        ah.out = add ? -1 : st.list;
        if (add) ah.addTo = st.list, ah.addTrue = fw.trueAt;
        ah.mixWords = {(into ? 1 : 0) | (add ? 2 : 0), made.global, made.cls, made.id,
                       static_cast<int64_t>(size | static_cast<uint64_t>(readWidth) << 8 | static_cast<uint64_t>(st.width) << 32),
                       static_cast<int64_t>(constant), static_cast<int64_t>(kinds),
                       static_cast<int64_t>(static_cast<uint64_t>(shift) | static_cast<uint64_t>(terms.size()) << 8), c};
        for (const auto& t : terms) ah.mixWords.push_back(static_cast<int64_t>(static_cast<uint64_t>(t.first) << 32 | static_cast<uint64_t>(t.second)));
        while (ah.mixWords.size() < 13) ah.mixWords.push_back(0);
        ah.mixWords.push_back(divisor);              // 109
        ah.mixWords.push_back(divideFirst ? 1 : 0);  // 110
        return true;
    }

    // A float mix of byte fields, as kLoopWMixItems takes one (stencils.cpp, FloatMix): x held by
    // max and min with constants lo and hi (in either order: every sum is finite, and lo <= hi),
    // where x is a sum of terms added left to right, each a weight (a constant, or what is the same
    // each time round) times a byte field as a float, with a constant added last or not.
    template <typename F>
    bool floatLane(const Expr* x, Ahead::FloatLane& lane, F& field) {
        bool haveLo = false, haveHi = false;
        while ((x->kind == Expr::Min || x->kind == Expr::Max) && x->cls == CF) {
            const Expr* k = x->a->kind == Expr::KFloat ? x->a : x->b->kind == Expr::KFloat ? x->b : nullptr;
            if (k == nullptr) return false;
            bool& have = x->kind == Expr::Max ? haveLo : haveHi;
            if (have) return false;
            have = true;
            (x->kind == Expr::Max ? lane.lo : lane.hi) = k->kf;
            x = k == x->a ? x->b : x->a;
        }
        if (!haveLo || !haveHi || !(lane.lo > -1.0) || !(lane.hi < 256.0) || lane.lo > lane.hi) return false;
        auto isTerm = [&](const Expr* t) {
            if (t->kind != Expr::Bin || t->op != '*' || t->cls != CF) return false;
            const Expr* f = t->a->kind == Expr::ToFloat ? t->a : t->b->kind == Expr::ToFloat ? t->b : nullptr;
            if (f == nullptr) return false;
            const Expr* w = f == t->a ? t->b : t->a;
            return w->cls == CF && (w->kind == Expr::KFloat || w->kind == Expr::Inv) && f->a->kind == Expr::Field && field(f->a);
        };
        if (x->kind == Expr::Bin && x->op == '+' && x->cls == CF && (x->a->kind == Expr::KFloat || x->b->kind == Expr::KFloat)) {
            lane.c = x->a->kind == Expr::KFloat ? x->a : x->b;  // a + b is b + a, exactly
            x = lane.c == x->a ? x->b : x->a;
        }
        std::vector<const Expr*> terms;
        while (x->kind == Expr::Bin && x->op == '+' && x->cls == CF && isTerm(x->b)) {
            terms.push_back(x->b);
            x = x->a;
        }
        if (!isTerm(x)) return false;
        terms.push_back(x);
        if (terms.size() > 4) return false;
        for (auto it = terms.rbegin(); it != terms.rend(); ++it) {
            const Expr* t = *it;
            const Expr* f = t->a->kind == Expr::ToFloat ? t->a : t->b;
            const Expr* w = f == t->a ? t->b : t->a;
            const uint64_t offset = (static_cast<uint64_t>(f->a->ki) >> 8) & 0xFFFFFF;
            if (offset > 7) return false;
            lane.terms.emplace_back(static_cast<int64_t>(offset), w);
        }
        return true;
    }

    // An item's index of base + counter, base none, an operand, or one operand times another.
    static bool fieldIndex(const Expr* e, Ahead& ah) {
        if (e == nullptr || e->cls != CI) return false;
        if (e->kind == Expr::Counter) return ah.baseMode = 0, true;
        if (e->kind != Expr::Bin || e->op != '+') return false;
        const Expr* base = e->a->kind == Expr::Counter ? e->b : e->b->kind == Expr::Counter ? e->a : nullptr;
        if (base == nullptr) return false;
        if (fixedOperand(base)) return ah.baseMode = 1, ah.baseA = base, true;
        if (base->kind == Expr::Bin && base->op == '*' && base->cls == CI && fixedOperand(base->a) && fixedOperand(base->b))
            return ah.baseMode = 2, ah.baseA = base->a, ah.baseB = base->b, true;
        return false;
    }

    // Bytes of an item of K bytes, each set to one mix of bytes of it (kLoopWMix, 2026-11-13: a
    // greyscale of a picture's bytes in place): every store a byte's value into bytes, at counter
    // * K + an offset below K, of one value: (a sum of items of one list at counter * K + an
    // offset below K, each times a constant, plus a constant) >> a constant, as a byte. The
    // weights and the constant small, so that nothing it works out can overflow.
    bool mix(const Followed& fw, Ahead& ah) {
        if (fw.stores.empty() || fw.stores.size() > 4) return false;
        const Followed::Store& first = fw.stores[0];
        int64_t K = 0;
        uint64_t writes = 0;
        for (size_t m = 0; m < fw.stores.size(); m++) {
            const Followed::Store& st = fw.stores[m];
            int64_t stride = 0, offset = 0;
            // One value, worked out once before any of them is stored: every read before every write.
            if (st.stem != "hsetwb" || st.list != first.list || st.value != first.value || !strided(st.index, stride, offset)) return false;
            if (K == 0) K = stride;
            if (stride != K || K > 255 || offset >= K) return false;
            writes |= static_cast<uint64_t>(offset) << (8 * m);
        }
        const Expr* v = first.value;
        if (v->kind != Expr::ToByte) return false;
        v = v->a;
        int64_t shift = 0, divisor = 1;
        bool divideFirst = false;
        if (!mixEnd(v, shift, divisor, divideFirst)) return false;
        ah.mixDivisor = divisor, ah.mixDivideFirst = divideFirst;
        struct Term {
            int64_t weight, offset;
        };
        std::vector<Term> terms;
        int64_t c = 0;
        int list = -1;
        // Each term with its sign: what is taken away, its weight turned round.
        std::function<bool(const Expr*, int64_t)> sum = [&](const Expr* e, int64_t sign) -> bool {
            if (e->cls != CI) return false;
            if (e->kind == Expr::KInt) {
                if (e->ki < -(int64_t{1} << 40) || e->ki > (int64_t{1} << 40)) return false;
                return c += sign * e->ki, true;
            }
            if (e->kind == Expr::Bin && e->op == '+') return sum(e->a, sign) && sum(e->b, sign);
            if (e->kind == Expr::Bin && e->op == '-') return sum(e->a, sign) && sum(e->b, -sign);
            const Expr* load = e;
            int64_t w = sign;
            if (e->kind == Expr::Bin && e->op == '*') {
                const Expr* k = e->a->kind == Expr::KInt ? e->a : e->b;
                load = e->a->kind == Expr::KInt ? e->b : e->a;
                if (k->kind != Expr::KInt || k->ki < -(int64_t{1} << 40) || k->ki > (int64_t{1} << 40)) return false;
                w = sign * k->ki;
            }
            int64_t stride = 0, offset = 0;
            if (load->kind != Expr::Load || load->cls != CI || !strided(load->b, stride, offset) || stride != K || offset >= K) return false;
            if (list >= 0 && load->list != list) return false;
            list = load->list;
            terms.push_back(Term{w, offset});
            return true;
        };
        if (!sum(v, 1) || terms.empty() || terms.size() > 4 || list < 0) return false;
        for (const Term& t : terms)
            if (t.weight < -(1 << 20) || t.weight > (1 << 20)) return false;
        if (c < -(1 << 28) || c > (1 << 28)) return false;
        ah.shape = 14;  // kLoopWMix
        ah.out = first.list;
        ah.a = list;
        ah.bytesOut = true;
        ah.words[0] = static_cast<int64_t>(static_cast<uint64_t>(K) | static_cast<uint64_t>(shift) << 8 | static_cast<uint64_t>(terms.size()) << 16 |
                                           static_cast<uint64_t>(fw.stores.size()) << 24 | writes << 32);
        ah.words[1] = c;
        for (size_t k = 0; k < terms.size(); k++)
            ah.words[2 + k] = static_cast<int64_t>(static_cast<uint64_t>(terms[k].weight) << 32 | static_cast<uint64_t>(terms[k].offset));
        return true;
    }

    // The loop from head h (its RangeNext, the step 1) to its Loop e: a template where it fits.
    int templateHead = -1, templateEnd = -1;  // the loop recognise last looked at (templateSteps)
    bool recognise(int h, int e, Ahead& ah, Reg& next, Reg& left) {
        templateHead = h, templateEnd = e;
        const Result& head = results[static_cast<size_t>(h)];
        Followed fw;
        loopTop = in[static_cast<size_t>(h)].top;
        Reg counter{-101, CI};
        if (head.ops.size() == 1 && head.ops[0].stem == "iterref") {
            // A for over a list of items, each a Ref (2026-11-13): the counter the item's index,
            // which the template reads from the iterator and leaves it at.
            ah.iterSlot = head.ops[0].slot;
            next = left = Reg{-100, CI};
            Expr c{Expr::Counter};
            fw.refs[head.ops[0].slot2] = Followed::Ref{-2, mk(c), 0};
        } else {
            if (head.ops.size() != 4 || head.ops[0].stem != "jngtik" || head.ops[2].stem != "movi" || head.ops[3].stem != "addwik" || head.ops[3].ki != 1)
                return false;
            left = head.ops[0].named[0];
            counter = head.ops[2].named[0];
            next = head.ops[2].named[1];
            Expr c{Expr::Counter};
            fw.val[counter] = mk(c);
        }
        std::set<Reg> defined;
        std::vector<Followed::Cmp> pending;
        // A kind check of a variable the loop never writes: checked once, by the template.
        auto kindCheck = [&](const LOp& l) {
            const int slot = static_cast<int>(l.slot);
            for (int u = h; u <= e; u++)
                if (in[static_cast<size_t>(u)].kind(slot).bits != kEntry) return false;
            const int kind = l.stem == "chkf" ? 1 : l.stem == "chkint" ? 2 : 3;
            if (ah.checkSlot < 0 || (ah.checkSlot == slot && ah.checkKind == kind)) return ah.checkSlot = slot, ah.checkKind = kind, true;
            // A second (2026-11-15: a gather's `from` beside its out base), in words 47 and 48.
            if (ah.checkSlot2 < 0 || (ah.checkSlot2 == slot && ah.checkKind2 == kind)) return ah.checkSlot2 = slot, ah.checkKind2 = kind, true;
            return false;
        };
        for (int i = h + 1; i < e;) {
            const Result& r = results[static_cast<size_t>(i)];
            if (!in[static_cast<size_t>(i)].known || r.island || r.fallExit >= 0) return false;
            // An int chosen by a comparison with a constant: x > K ? K : x and the like.
            const LOp* last = r.ops.empty() ? nullptr : &r.ops.back();
            // A held int field set to a value where the value is below it (or above it): its min
            // (max) with that value, `if (x < m) { m = x }` (2026-11-13: an image's changed rectangle).
            if (last != nullptr && last->stem.size() == 6 && last->stem.rfind("jn", 0) == 0 && last->stem.substr(4) == "ii" && last->jumpExit < 0 &&
                last->jumpTo > i + 1 && last->jumpTo < e) {
                Followed tried = fw;
                bool fits = true;
                for (size_t k = 0; k + 1 < r.ops.size() && fits; k++) fits = r.ops[k].jumpTo < 0 && r.ops[k].jumpExit < 0 && follow(tried, r.ops[k]);
                const std::string cmp = last->stem.substr(2, 2);
                const Expr* a = fits ? valueOf(tried, last->named[0]) : nullptr;
                const Expr* b = fits ? valueOf(tried, last->named[1]) : nullptr;
                const bool heldB = b != nullptr && b->kind == Expr::Held && b->op != 'b';
                const bool heldA = a != nullptr && a->kind == Expr::Held && a->op != 'b';
                if (fits && (heldA != heldB) && (cmp == "lt" || cmp == "le" || cmp == "gt" || cmp == "ge")) {
                    const Expr* held = heldB ? b : a;
                    const Expr* other = heldB ? a : b;
                    // Stored where `a cmp b` holds: other below held (a min) or above it (a max).
                    const bool below = heldB ? (cmp == "lt" || cmp == "le") : (cmp == "gt" || cmp == "ge");
                    std::vector<Reg> set;
                    int stores = 0;
                    for (int u = i + 1; u < last->jumpTo && fits; u++) {
                        if (!in[static_cast<size_t>(u)].known || results[static_cast<size_t>(u)].island) fits = false;
                        for (const LOp& l : results[static_cast<size_t>(u)].ops) {
                            if (!fits) break;
                            if (l.jumpTo >= 0 || l.jumpExit >= 0) fits = false;
                            else if (l.stem == "chkf" || l.stem == "chkint" || l.stem == "chki") fits = kindCheck(l);
                            else if (l.stem == "hsetpi" && l.slot == held->ki && same(valueOf(tried, l.named[0]), other)) stores++;
                            else if (l.stem == "movi") set.push_back(l.named[0]);
                            else fits = false;
                        }
                    }
                    if (fits && stores == 1 && tried.heldWrites.count(held->ki) == 0) {
                        fw = tried;
                        for (const LOp& l : r.ops)
                            for (const Reg& d : l.defs) defined.insert(d);
                        Expr m{below ? Expr::Min : Expr::Max};
                        m.a = held;
                        m.b = other;
                        fw.heldWrites[held->ki] = mk(m);
                        Expr unknown{Expr::Unknown};
                        for (const Reg& d : set) {
                            fw.val[d] = mk(unknown);
                            defined.insert(d);
                        }
                        i = last->jumpTo;
                        continue;
                    }
                }
            }
            // A skip (2026-11-15): a jump on where a comparison does not hold, which falls into the
            // loop's way back to its head where it does (`if (c.alpha < 128) { continue }`): the
            // item left as it is, the rest of the body not done. kLoopWCountItems and
            // kLoopWBlendNormal take it.
            if (last != nullptr && last->stem.size() == 6 && last->stem.rfind("jn", 0) == 0 && (last->stem.substr(4) == "ii" || last->stem.substr(4) == "ik" || last->stem.substr(4) == "fk") &&
                last->jumpExit < 0 && last->jumpTo >= i + 2 && last->jumpTo < e) {
                // The way there: instructions with no steps (the body's variables let go), then
                // the way back alone.
                const int at = last->jumpTo - 1;
                const Result& back = results[static_cast<size_t>(at)];
                const Result& end = results[static_cast<size_t>(e)];
                bool loopsBack = in[static_cast<size_t>(at)].known && !back.island && back.ops.size() == 1 && back.ops[0].stem == "loopback" &&
                                 !end.ops.empty() && end.ops.back().stem == "loopback" && back.ops[0].jumpTo == end.ops.back().jumpTo;
                for (int u = i + 1; u < at && loopsBack; u++)
                    loopsBack = in[static_cast<size_t>(u)].known && !results[static_cast<size_t>(u)].island && results[static_cast<size_t>(u)].ops.empty() &&
                                results[static_cast<size_t>(u)].fallsThrough;
                static const char* const ops[] = {"lt", "le", "gt", "ge", "eq", "ne"};
                int op = 0;
                for (int k = 0; k < 6; k++)
                    if (last->stem.compare(2, 2, ops[k]) == 0) op = k + 1;
                if (loopsBack && op != 0 && ah.skips.empty() && fw.stores.empty()) {
                    for (size_t k = 0; k + 1 < r.ops.size(); k++) {
                        const LOp& l = r.ops[k];
                        if (l.jumpTo >= 0 || l.jumpExit >= 0 || !follow(fw, l)) return false;
                        for (const Reg& d : l.defs) defined.insert(d);
                    }
                    Followed::Cmp g;
                    g.op = op;
                    g.a = valueOf(fw, last->named[0]);
                    g.b = last->stem.substr(4) == "ik" ? kintOf(last->ki) : last->stem.substr(4) == "fk" ? kfloatOf(last->kf) : valueOf(fw, last->named[1]);  // fk: a float against a constant (2026-11-15: the blend's sa <= 0.0)
                    ah.skips.push_back(g);
                    i = last->jumpTo;
                    continue;
                }
            }
            // A guard as one step (2026-11-13): a jump on where a comparison does not hold, which
            // falls into a way to a throw or a return where it does (`if (i >= n) { throw ... }`).
            if (last != nullptr && last->stem.size() == 6 && last->stem.rfind("jn", 0) == 0 && (last->stem.substr(4) == "ii" || last->stem.substr(4) == "ik") &&
                last->jumpExit < 0 && last->jumpTo > i + 1 && last->jumpTo < e) {
                bool ends = true;
                for (int u = i + 1; u < last->jumpTo && ends; u++) ends = endingAt(u);
                static const char* const ops[] = {"lt", "le", "gt", "ge", "eq", "ne"};
                int op = 0;
                for (int k = 0; k < 6; k++)
                    if (last->stem.compare(2, 2, ops[k]) == 0) op = k + 1;
                if (ends && op != 0) {
                    for (size_t k = 0; k + 1 < r.ops.size(); k++) {
                        const LOp& l = r.ops[k];
                        if (l.jumpTo >= 0 || l.jumpExit >= 0 || !follow(fw, l)) return false;
                        for (const Reg& d : l.defs) defined.insert(d);
                    }
                    Followed::Cmp g;
                    g.op = op;
                    g.a = valueOf(fw, last->named[0]);
                    g.b = last->stem.substr(4) == "ik" ? kintOf(last->ki) : valueOf(fw, last->named[1]);
                    addGuard(ah, g);
                    i = last->jumpTo;
                    continue;
                }
            }
            if (last != nullptr && last->stem.size() == 6 && last->stem.rfind("jn", 0) == 0 && last->stem.substr(4) == "ik" && last->jumpTo > i && last->jumpTo < e) {
                for (size_t k = 0; k + 1 < r.ops.size(); k++)
                    if (!follow(fw, r.ops[k])) return false;
                for (const LOp& l : r.ops)
                    for (const Reg& d : l.defs) defined.insert(d);
                const int x = last->jumpTo;
                // The way it falls: to a jump past the other way.
                int t = i + 1, y = -1;
                Followed then = fw, other = fw;
                std::set<Reg> thenDefs, otherDefs;
                for (; t < x; t++) {
                    const Result& b = results[static_cast<size_t>(t)];
                    if (!in[static_cast<size_t>(t)].known || b.island) return false;
                    for (const LOp& l : b.ops) {
                        if (l.stem == "jump") {
                            if (t != x - 1 || l.jumpTo <= x || l.jumpTo >= e) return false;
                            y = l.jumpTo;
                            continue;
                        }
                        if (!follow(then, l)) return false;
                        for (const Reg& d : l.defs) thenDefs.insert(d);
                    }
                }
                if (y < 0) return false;
                for (int u = x; u < y; u++) {
                    const Result& b = results[static_cast<size_t>(u)];
                    if (!in[static_cast<size_t>(u)].known || b.island) return false;
                    for (const LOp& l : b.ops) {
                        if (l.jumpTo >= 0 || l.jumpExit >= 0) return false;
                        if (!follow(other, l)) return false;
                        for (const Reg& d : l.defs) otherDefs.insert(d);
                    }
                }
                if (thenDefs.size() != 1 || thenDefs != otherDefs || then.stores.size() != fw.stores.size() || other.stores.size() != fw.stores.size()) return false;
                const Reg d = *thenDefs.begin();
                const Expr* subject = valueOf(fw, last->named[0]);
                const Expr* vThen = then.val[d];
                const Expr* vOther = other.val[d];
                const std::string cmp = last->stem.substr(2, 2);
                // Falls where `subject cmp K` holds: then K, otherwise the subject.
                if (vThen->kind != Expr::KInt || vThen->ki != last->ki || !same(vOther, subject)) return false;
                Expr pick{cmp == "gt" || cmp == "ge" ? Expr::Min : cmp == "lt" || cmp == "le" ? Expr::Max : Expr::Bin};
                if (pick.kind == Expr::Bin) return false;
                pick.a = subject;
                pick.b = vThen;
                fw.val[d] = mk(pick);
                defined.insert(d);
                i = y;
                continue;
            }
            int skipTo = -1;
            const LOp* classCheck = nullptr;
            for (const LOp& l : r.ops) {
                // A class check of an object as the loop entered it, the way where it fails out of
                // the region: checked once, by the template (2026-11-13).
                if (l.stem == "clsflag") {
                    const int slot = static_cast<int>(l.slot);
                    for (int u = h; u <= e; u++)
                        if (in[static_cast<size_t>(u)].kind(slot).bits != kEntry) return false;
                    classCheck = &l;
                    continue;
                }
                if (classCheck != nullptr) {
                    if (l.stem != "jfalse" || l.jumpExit < 0) return false;
                    const std::pair<int64_t, int64_t> check{classCheck->slot, classCheck->ki};
                    if (std::find(ah.classChecks.begin(), ah.classChecks.end(), check) == ah.classChecks.end()) ah.classChecks.push_back(check);
                    if (ah.classChecks.size() > 2) return false;
                    classCheck = nullptr;
                    continue;
                }
                // A guard (2026-11-13): comparisons joined by `or`, each true one jumping on to the
                // next `or` (or to the last jump), the last jump going on where none holds and
                // falling into a way to a throw or a return otherwise. None may hold anywhere in
                // the range, which the template checks first.
                if (l.stem == "jtrue" || l.stem == "jfalse") {
                    if (fw.last.op == 0 || l.jumpExit >= 0 || l.jumpTo <= i || l.jumpTo >= e) return false;
                    pending.push_back(fw.last);
                    fw.last = Followed::Cmp{};
                    if (l.stem == "jtrue") {
                        const Result& to = results[static_cast<size_t>(l.jumpTo)];
                        if (to.ops.size() != 1 || (to.ops[0].stem != "jtrue" && to.ops[0].stem != "jfalse")) return false;
                        continue;
                    }
                    if (&l != &r.ops.back()) return false;
                    // What it falls into where a comparison holds (a way to a throw or a return, or
                    // getOrNull's null, joining later) is never run where the template runs: it
                    // runs only where none of them holds anywhere in the loop.
                    if (l.jumpTo == i + 1) return false;
                    for (const Followed::Cmp& g : pending) {
                        if (g.op == 7) return false;
                        if (g.op == 8) {
                            // Two items not the same falling into the way out: the template stops
                            // before the first such (2026-11-14, kLoopWSameItems).
                            if (ah.stopAt.listA >= 0) return false;
                            ah.stopAt = fw.itemCmp;
                            continue;
                        }
                        // An item's four bytes, one word (a pixel's fields put together), not a
                        // word the same each time round: the template stops before the first such
                        // (2026-11-15, kLoopWFindWord: inkBox's scans).
                        auto wholeWord = [](const Expr* f) {
                            return f != nullptr && f->kind == Expr::Field && (f->ki & 0xFF) == 4 && ((f->ki >> 8) & 0xFFFFFF) == 0 && (f->ki >> 32) == 4;
                        };
                        if (g.op == 6 && (wholeWord(g.a) || wholeWord(g.b))) {
                            const Expr* f = wholeWord(g.a) ? g.a : g.b;
                            const Expr* w = f == g.a ? g.b : g.a;
                            if (ah.stopList >= 0 || !fixedOperand(w)) return false;
                            ah.stopList = f->list, ah.stopIndex = f->b, ah.stopWord = w;
                            continue;
                        }
                        addGuard(ah, g);
                    }
                    pending.clear();
                    skipTo = l.jumpTo;
                    continue;
                }
                // A jump on over steps the region never reaches (the VM's way past a class check
                // that leaves the region where it fails).
                if (l.stem == "jump" && &l == &r.ops.back() && l.jumpExit < 0 && l.jumpTo > i + 1 && l.jumpTo < e) {
                    for (int u = i + 1; u < l.jumpTo; u++)
                        if (in[static_cast<size_t>(u)].known) return false;
                    skipTo = l.jumpTo;
                    continue;
                }
                // addsm's (a push step's, 2026-11-16) way to the VM where the list has no room left:
                // the template adds only what it has room for, and the steps then come to it (2026-11-15).
                if (l.jumpTo >= 0 || (l.jumpExit >= 0 && l.stem.rfind("addsm", 0) != 0 && l.stem.rfind("push", 0) != 0)) return false;
                if ((l.stem.rfind("hsetp", 0) == 0 && l.stem.rfind("hsetpi", 0) != 0) || l.stem == "putp") return false;
                if (l.stem == "chkf" || l.stem == "chkint" || l.stem == "chki") {
                    if (!kindCheck(l)) return false;
                    continue;
                }
                if (!follow(fw, l)) return false;
                for (const Reg& d : l.defs) defined.insert(d);
            }
            i = skipTo >= 0 ? skipTo : i + 1;
        }
        if (!pending.empty() || ah.guards.size() > 12) return false;
        // A guard's sides: the counter plus a constant, or what is the same each time round.
        auto changed = [&](const Expr* e) { return e != nullptr && e->kind == Expr::Inv && defined.count(e->reg) != 0; };
        for (const Followed::Cmp& g : ah.guards)
            if (!guardSide(g.a) || !guardSide(g.b) || changed(g.a) || changed(g.b)) return false;
        // A place made at an item: of an item a store sets, its index checked there.
        for (const auto& [list, index] : fw.places) {
            bool stored = false;
            for (const Followed::Store& st : fw.stores) stored = stored || (st.list == list && same(st.index, index));
            if (!stored) return false;
        }
        // The slots the body writes beside its registers: temporaries above the loop's own.
        for (int64_t slot : fw.slots)
            if (slot < in[static_cast<size_t>(h)].top) return false;
        // A value read from a slot as the loop entered it: one the body never writes.
        for (const auto& [slot, v] : fw.values)
            if (v.kind == 1 && std::find(fw.slots.begin(), fw.slots.end(), v.at) != fw.slots.end()) return false;
        // Held int fields the body writes: its min or max with what is the same each time round or
        // the counter plus a constant, or itself plus a constant; none of them read by a guard or an
        // index.
        auto written = [&](const Expr* x) { return x != nullptr && x->kind == Expr::Held && fw.heldWrites.count(x->ki) != 0; };
        auto plusOf = [&](const Expr* x) { return x != nullptr && x->kind == Expr::Bin && x->op == '+' ? (x->a->kind == Expr::KInt ? x->b : x->a) : x; };
        for (const Followed::Cmp& g : ah.guards)
            if (written(plusOf(g.a)) || written(plusOf(g.b))) return false;
        for (const auto& [k, v] : fw.heldWrites) {
            Ahead::Update u;
            u.field = k;
            const bool minmax = v->kind == Expr::Min || v->kind == Expr::Max;
            if (minmax) {
                const Expr* self = v->a->kind == Expr::Held && v->a->ki == k ? v->a : v->b->kind == Expr::Held && v->b->ki == k ? v->b : nullptr;
                const Expr* other = self == v->a ? v->b : v->a;
                if (self == nullptr || !guardSide(other) || changed(other) || written(plusOf(other))) return false;
                u.how = v->kind == Expr::Min ? 1 : 2;
                u.with = other;
            } else if (v->kind == Expr::Bin && v->op == '+' && v->cls == CI) {
                const Expr* self = v->a->kind == Expr::Held && v->a->ki == k ? v->a : v->b->kind == Expr::Held && v->b->ki == k ? v->b : nullptr;
                const Expr* c = self == v->a ? v->b : v->a;
                if (self == nullptr || c->kind != Expr::KInt) return false;
                u.how = 3;
                u.constant = c->ki;
            } else {
                return false;
            }
            ah.updates.push_back(u);
        }
        if (ah.updates.size() > 6) return false;
        if (defined.count(next) || defined.count(left) || defined.count(counter)) return false;
        // What goes on round the loop: at most one total.
        const std::set<Reg>& live = liveIn(static_cast<size_t>(h));
        for (const Reg& d : defined) {
            if (d == counter || !live.count(d)) continue;
            if (ah.hasAcc) return false;
            ah.acc = d;
            ah.hasAcc = true;
        }
        // A value of an earlier time round read: the total's alone, by itself.
        for (const auto& [r, v] : fw.val)
            for (const Reg& d : defined)
                if (!(ah.hasAcc && d == ah.acc) && usesReg(v, d)) return false;
        for (const auto& st : fw.stores)
            for (const Reg& d : defined)
                if (usesReg(st.value, d) || usesReg(st.index, d)) return false;
        // An item skipped: counting, the normal blend or bilinear sampling alone.
        if (!ah.skips.empty())
            return !ah.hasAcc && fw.heldWrites.empty() && ah.iterSlot < 0 && ah.guards.empty() && (countItems(fw, ah) || blendNormal(fw, ah) || sampleBilinear(fw, ah)) &&
                   !changed(ah.baseA) && !changed(ah.baseB) && !written(plusOf(ah.baseA)) && !written(plusOf(ah.baseB)) && !changed(ah.outA) &&
                   !changed(ah.outB) && !written(plusOf(ah.outA)) && !written(plusOf(ah.outB)) && !changed(ah.p1) && !changed(ah.yA) && !changed(ah.yB) &&
                   !written(plusOf(ah.yA)) && !written(plusOf(ah.yB)) && !changed(ah.sizeW) && !changed(ah.sizeH) && !written(ah.sizeW) && !written(ah.sizeH);
        // Items compared with one word until one is not it (2026-11-15: inkBox's scans), forward or
        // back, nothing else done: the template moves on past those that are.
        if (ah.stopList >= 0) {
            if (ah.hasAcc || !fw.stores.empty() || ah.iterSlot >= 0 || !fw.heldWrites.empty() || ah.stopAt.listA >= 0) return false;
            // A base the same each time round, plus or less a constant: the base and the constant.
            auto basePlus = [&](const Expr* x, const Expr*& base, int64_t& k) {
                base = nullptr, k = 0;
                if (x->kind == Expr::KInt) return k = x->ki, true;
                if (x->kind == Expr::Bin && (x->op == '+' || x->op == '-') && x->cls == CI && x->b->kind == Expr::KInt) {
                    k = x->op == '+' ? x->b->ki : -x->b->ki;
                    x = x->a;
                } else if (x->kind == Expr::Bin && x->op == '+' && x->cls == CI && x->a->kind == Expr::KInt) {
                    k = x->a->ki;
                    x = x->b;
                }
                if (k < -(int64_t{1} << 40) || k > (int64_t{1} << 40) || !fixedOperand(x) || changed(x) || written(x)) return false;
                return base = x, true;
            };
            const Expr* x = ah.stopIndex;
            const Expr* base = nullptr;
            int64_t k = 0, dir = 0;
            Lin at;
            if (linear(x, at, 1, changed, written) && at.coef == 1) {
                base = at.base, k = at.k, dir = 1;
            } else if (x->kind == Expr::Bin && x->op == '-' && x->cls == CI && x->b->kind == Expr::Counter && basePlus(x->a, base, k)) {
                dir = -1;
            } else {
                return false;
            }
            if (changed(ah.stopWord) || written(ah.stopWord)) return false;
            ah.shape = 33;  // kLoopWFindWord
            ah.a = ah.stopList;
            ah.baseA = base, ah.copyWhat[0] = k, ah.copyWhat[1] = dir;
            ah.yA = ah.stopWord;
            return true;
        }
        // Items compared until two differ (2026-11-14: an Image's ==), nothing else done: the
        // template moves on past those the same.
        if (ah.stopAt.listA >= 0) {
            if (ah.hasAcc || !fw.stores.empty() || ah.iterSlot >= 0 || !fw.heldWrites.empty()) return false;
            auto counterPlus = [&](const Expr* x, const Expr*& b) {
                if (x == nullptr || x->cls != CI) return false;
                if (x->kind == Expr::Counter) return b = nullptr, true;
                if (x->kind != Expr::Bin || x->op != '+') return false;
                const Expr* y = x->a->kind == Expr::Counter ? x->b : x->b->kind == Expr::Counter ? x->a : nullptr;
                if (y == nullptr) return false;
                const Expr* core = y;
                if (y->kind == Expr::Bin && y->op == '+' && y->cls == CI) {
                    const Expr* k = y->a->kind == Expr::KInt ? y->a : y->b->kind == Expr::KInt ? y->b : nullptr;
                    if (k == nullptr || k->ki < -(int64_t{1} << 40) || k->ki > (int64_t{1} << 40)) return false;
                    core = k == y->a ? y->b : y->a;
                }
                if (!fixedOperand(core) || changed(core) || written(core)) return false;
                return b = y, true;
            };
            const Expr* baseA = nullptr;
            const Expr* baseB = nullptr;
            if (!counterPlus(ah.stopAt.indexA, baseA) || !counterPlus(ah.stopAt.indexB, baseB) || ah.stopAt.size <= 0) return false;
            ah.shape = 21;  // kLoopWSameItems
            ah.a = ah.stopAt.listA, ah.b = ah.stopAt.listB;
            ah.baseA = baseA, ah.fromBase = baseB;
            ah.copyWhat[0] = ah.stopAt.size;
            return true;
        }
        if (ah.hasAcc) {
            if (!fw.stores.empty()) return false;
            const Expr* v = fw.val[ah.acc];
            if (v->kind != Expr::Bin || v->op != '+' || v->a->kind != Expr::Inv || !(v->a->reg == ah.acc)) return false;
            if (itemAtCounter(v->b, ah.acc.cls)) {
                ah.shape = ah.acc.cls == CF ? 8 /* kLoopFSum */ : 11 /* kLoopWSum */;
                ah.a = v->b->list;
                return true;
            }
            // Fields of items at base + counter (2026-11-13: image[x, y].red): one, or up to four
            // bytes of one item added together (a pixel's four parts).
            std::vector<const Expr*> parts;
            std::function<bool(const Expr*)> fields = [&](const Expr* f) -> bool {
                if (f->kind == Expr::Field) return parts.push_back(f), true;
                return f->kind == Expr::Bin && f->op == '+' && f->cls == CI && fields(f->a) && fields(f->b);
            };
            if (ah.acc.cls == CI && fields(v->b) && !parts.empty() && parts.size() <= 4) {
                bool fit = fieldIndex(parts[0]->b, ah) && !changed(ah.baseA) && !changed(ah.baseB);
                for (const Expr* p : parts)
                    fit = fit && p->list == parts[0]->list && same(p->b, parts[0]->b) && ((p->ki >> 32) == (parts[0]->ki >> 32)) &&
                          (parts.size() == 1 || (p->ki & 0xFF) == 1);
                if (fit && ah.iterSlot >= 0 && ah.baseMode != 0) fit = false;
                if (fit) {
                    ah.shape = ah.iterSlot >= 0 ? 16 /* kLoopWIterSumField */ : 15 /* kLoopWSumField */;
                    ah.a = parts[0]->list;
                    for (const Expr* p : parts) ah.fields.push_back(p->ki);
                    return true;
                }
            }
            // Whole numbers at counter * K + C (2026-11-13): one part of each pixel's four, say.
            int64_t stride = 0, offset = 0;
            if (ah.acc.cls != CI || v->b->kind != Expr::Load || v->b->cls != CI || !strided(v->b->b, stride, offset)) return false;
            ah.shape = 11 /* kLoopWSum */;
            ah.a = v->b->list;
            ah.words[0] = stride, ah.words[1] = offset;
            return true;
        }
        if (mix(fw, ah)) return true;
        if (countItems(fw, ah) && !changed(ah.baseA) && !changed(ah.baseB) && !written(plusOf(ah.baseA)) && !written(plusOf(ah.baseB))) return true;
        if (fw.stores.size() == 1 && fw.stores[0].stem == "hsetsm" && fw.made.count(fw.stores[0].source) != 0 && ah.iterSlot < 0 &&
            mixItems(fw, ah) && !changed(ah.baseA) && !changed(ah.baseB) && !written(plusOf(ah.baseA)) && !written(plusOf(ah.baseB)) &&
            !changed(ah.outA) && !changed(ah.outB) && !written(plusOf(ah.outA)) && !written(plusOf(ah.outB)))
            return true;
        // The same added at the end of a list (2026-11-15: `out.add(Color(g, g, g, c.alpha))` in a
        // for over another list), the list in a slot the loop never writes.
        if (fw.stores.size() == 1 && fw.stores[0].stem == "addsm" && fw.made.count(fw.stores[0].source) != 0 && untouched(fw.stores[0].list) &&
            mixItems(fw, ah) && !changed(ah.baseA) && !changed(ah.baseB) && !written(plusOf(ah.baseA)) && !written(plusOf(ah.baseB)))
            return true;
        // Items of a value type copied from one list to another (or along the same one), each at a
        // base plus the counter (2026-11-14: copy, crop and a grid's part, kLoopWCopyItems): moved at
        // once, the bytes the steps would move.
        // The counter, or the counter plus what is the same each time round (an operand, or one
        // plus a constant): the base, or null for none.
        auto counterPlus = [&](const Expr* e, const Expr*& b) {
            if (e == nullptr || e->cls != CI) return false;
            if (e->kind == Expr::Counter) return b = nullptr, true;
            if (e->kind != Expr::Bin || e->op != '+') return false;
            const Expr* x = e->a->kind == Expr::Counter ? e->b : e->b->kind == Expr::Counter ? e->a : nullptr;
            if (x == nullptr) return false;
            const Expr* core = x;
            if (x->kind == Expr::Bin && x->op == '+' && x->cls == CI) {
                const Expr* k = x->a->kind == Expr::KInt ? x->a : x->b->kind == Expr::KInt ? x->b : nullptr;
                if (k == nullptr || k->ki < -(int64_t{1} << 40) || k->ki > (int64_t{1} << 40)) return false;
                core = k == x->a ? x->b : x->a;
            }
            if (!fixedOperand(core) || changed(core) || written(core)) return false;
            return b = x, true;
        };
        if (fw.stores.size() == 1 && fw.stores[0].stem == "hsetsm" && ah.iterSlot < 0 && fw.refs.count(fw.stores[0].source) != 0) {
            const Followed::Store& st = fw.stores[0];
            const Followed::Ref from = fw.refs[st.source];
            const Expr* toBase = nullptr;
            const Expr* fromBase = nullptr;
            if (from.list >= 0 && from.width > 0 && from.width == st.width && counterPlus(st.index, toBase) && counterPlus(from.index, fromBase)) {
                ah.shape = 20;  // kLoopWCopyItems
                ah.out = st.list, ah.a = from.list;
                ah.baseA = toBase, ah.fromBase = fromBase;
                ah.copyWhat[0] = st.width, ah.copyWhat[1] = from.what, ah.copyWhat[2] = st.what;
                return true;
            }
        }
        // Items of a value type added one by one at the end of a list, from another list looked
        // at once, at a base plus the counter (2026-11-15: to.add(from[i]); a grid's part and copy,
        // its room made first): as many as the list has room for moved at once (kLoopWAddItems).
        // The list added to is in a slot the region never writes (pushsm's own check, that it is
        // a list of the class's items with room, made by the template for them all).
        if (fw.stores.size() == 1 && fw.stores[0].stem == "pushsm" && ah.iterSlot < 0 && fw.refs.count(fw.stores[0].source) != 0) {
            const Followed::Store& st = fw.stores[0];
            const Followed::Ref from = fw.refs[st.source];
            const Expr* fromBase = nullptr;
            if (from.list >= 0 && st.list >= 0 && untouched(st.list) && counterPlus(from.index, fromBase)) {
                ah.shape = 22;  // kLoopWAddItems
                ah.a = from.list;
                ah.fromBase = fromBase;
                ah.copyWhat[0] = st.list, ah.copyWhat[1] = st.cls, ah.copyWhat[2] = (st.what >> 24) & 0xFFFF;
                return true;
            }
        }
        // One value into items at base + counter (2026-11-13: image[x, y] = c, a grid's in editPixels).
        if (fw.stores.size() == 1 && fw.stores[0].stem == "hsetsm" && ah.iterSlot < 0 && fw.values.count(fw.stores[0].source) != 0 && fieldIndex(fw.stores[0].index, ah) &&
            !changed(ah.baseA) && !changed(ah.baseB) && !written(plusOf(ah.baseA)) && !written(plusOf(ah.baseB))) {
            const Followed::Store& st = fw.stores[0];
            const Followed::Value v = fw.values[st.source];
            ah.shape = 18;  // kLoopWFillItems
            ah.out = st.list;
            ah.fill = {st.width, v.kind, v.at, st.what, v.cls};
            return true;
        }
        // A tap of a convolution (2026-11-15: __mulAdd, which blurred, scaled and a colour grid's
        // convolve take a row at a time): out[ob + j] = a[ab + j] * c, or out[ob + j] plus that, c the
        // same each time round, each base the counter plus what is the same each time round
        // (kLoopFMulAdd).
        if (fw.stores.size() == 1 && fw.stores[0].stem == "hsetf" && ah.iterSlot < 0 && fw.stores[0].index != nullptr) {
            const Followed::Store& st = fw.stores[0];
            const Expr* v = st.value;
            auto mulOf = [&](const Expr* e, const Expr*& load, const Expr*& c) {
                if (e == nullptr || e->kind != Expr::Bin || e->cls != CF || e->op != '*') return false;
                if (e->a->kind == Expr::Load && e->a->cls == CF && invariant(e->b)) return load = e->a, c = e->b, true;
                if (e->b->kind == Expr::Load && e->b->cls == CF && invariant(e->a)) return load = e->b, c = e->a, true;
                return false;
            };
            const Expr* load = nullptr;
            const Expr* c = nullptr;
            bool add = false;
            if (!mulOf(v, load, c) && v->kind == Expr::Bin && v->cls == CF && v->op == '+') {
                auto self = [&](const Expr* e) { return e->kind == Expr::Load && e->cls == CF && e->list == st.list && same(e->b, st.index); };
                const Expr* m = self(v->a) ? v->b : self(v->b) ? v->a : nullptr;
                add = m != nullptr && mulOf(m, load, c);
                if (!add) load = nullptr;
            }
            const Expr* outBase = nullptr;
            const Expr* fromBase = nullptr;
            if (load != nullptr && counterPlus(st.index, outBase) && counterPlus(load->b, fromBase)) {
                ah.shape = 23;  // kLoopFMulAdd
                ah.out = st.list, ah.a = load->list;
                ah.baseA = outBase, ah.fromBase = fromBase;
                ah.p1 = c;
                ah.copyWhat[0] = add ? 1 : 0;
                return true;
            }
        }
        if (apartItems(fw, ah, changed, written)) return true;
        if (gatherPixels(fw, ah, changed, written)) return true;
        if (mulAdd4(fw, ah, changed, written)) return true;
        if (colorFloats(fw, ah, changed, written)) return true;
        if (gather4(fw, ah, changed, written)) return true;
        // Below, a store of a number (hsetf, hsetwi, hsetwb); a value of a value type's (hsetsm,
        // pushsm) has none.
        if (fw.stores.size() != 1 || fw.stores[0].value == nullptr) return false;
        const Followed::Store& st = fw.stores[0];
        if (st.index == nullptr || st.index->kind != Expr::Counter || ah.iterSlot >= 0) return false;  // (a pushsm has none)
        ah.out = st.list;
        const Expr* v = st.value;
        // A field of each item, a byte, into a list of bytes or ints at the same index (2026-11-13:
        // pixels.map { it.red }).
        if ((st.stem == "hsetwb" || st.stem == "hsetwi") && v->kind == Expr::Field && (v->ki & 0xFF) == 1 && fieldIndex(v->b, ah) && ah.baseMode == 0) {
            ah.shape = 17;  // kLoopWField
            ah.a = v->list;
            ah.fields = {v->ki};
            ah.bytesOut = st.stem == "hsetwb";
            return true;
        }
        if (st.stem == "hsetf") {
            auto bin = [&](const Expr* e, char op) { return e->kind == Expr::Bin && e->cls == CF && e->op == op; };
            if (itemAtCounter(v, CF)) {
                ah.shape = 1, ah.a = v->list;
            } else if (invariant(v)) {
                ah.shape = 2, ah.p1 = v;
            } else if (v->kind == Expr::Bin && itemAtCounter(v->a, CF) && invariant(v->b)) {
                ah.shape = 3, ah.a = v->a->list, ah.p1 = v->b, ah.words[2] = v->op;
            } else if (v->kind == Expr::Bin && invariant(v->a) && itemAtCounter(v->b, CF)) {
                ah.shape = 4, ah.a = v->b->list, ah.p1 = v->a, ah.words[2] = v->op;
            } else if (v->kind == Expr::Bin && itemAtCounter(v->a, CF) && itemAtCounter(v->b, CF)) {
                ah.shape = 5, ah.a = v->a->list, ah.b = v->b->list, ah.words[2] = v->op;
            } else if (bin(v, '+') && bin(v->a, '*') && itemAtCounter(v->a->a, CF) && invariant(v->a->b) && invariant(v->b)) {
                ah.shape = 6, ah.a = v->a->a->list, ah.p1 = v->a->b, ah.p2 = v->b;
            } else if (bin(v, '+') && bin(v->a, '*') && bin(v->b, '*') && itemAtCounter(v->a->a, CF) && invariant(v->a->b) && itemAtCounter(v->b->a, CF) &&
                       invariant(v->b->b)) {
                ah.shape = 7, ah.a = v->a->a->list, ah.b = v->b->a->list, ah.p1 = v->a->b, ah.p2 = v->b->b;
            } else {
                return false;
            }
            return true;
        }
        // Whole numbers: into bytes (a byte's value, setwb) or a list of ints or bytes (setwi).
        if (st.stem == "hsetwb") {
            if (v->kind != Expr::ToByte) return false;
            ah.bytesOut = true;
            v = v->a;
        }
        if (itemAtCounter(v, CI)) {
            ah.shape = 9, ah.a = v->list;
            return true;
        }
        if (v->kind == Expr::KInt) {
            ah.shape = 10, ah.words[0] = v->ki;
            return true;
        }
        if (v->kind == Expr::Load && v->cls == CI && itemAtCounter(v->b, CI)) {
            ah.shape = 13, ah.a = v->b->list, ah.b = v->list;
            return true;
        }
        // sign * item + c, then up to two of min and max with constants.
        std::vector<std::pair<int, int64_t>> clamps;
        while ((v->kind == Expr::Min || v->kind == Expr::Max) && v->b->kind == Expr::KInt && clamps.size() < 2) {
            clamps.insert(clamps.begin(), {v->kind == Expr::Min ? 1 : 2, v->b->ki});
            v = v->a;
        }
        int64_t sign = 1, c = 0;
        auto addend = [](const Expr* e) { return e->kind == Expr::Inv && e->cls == CI; };
        if (itemAtCounter(v, CI)) {
        } else if (v->kind == Expr::Bin && v->op == '+' && itemAtCounter(v->a, CI) && addend(v->b)) {
            ah.addend = v->b, v = v->a;
        } else if (v->kind == Expr::Bin && v->op == '+' && addend(v->a) && itemAtCounter(v->b, CI)) {
            ah.addend = v->a, v = v->b;
        } else if (v->kind == Expr::Bin && v->op == '-' && addend(v->a) && itemAtCounter(v->b, CI)) {
            sign = -1, ah.addend = v->a, v = v->b;
        } else if (v->kind == Expr::Bin && v->op == '+' && itemAtCounter(v->a, CI) && v->b->kind == Expr::KInt) {
            c = v->b->ki, v = v->a;
        } else if (v->kind == Expr::Bin && v->op == '+' && v->a->kind == Expr::KInt && itemAtCounter(v->b, CI)) {
            c = v->a->ki, v = v->b;
        } else if (v->kind == Expr::Bin && v->op == '-' && itemAtCounter(v->a, CI) && v->b->kind == Expr::KInt && v->b->ki != INT64_MIN) {
            c = -v->b->ki, v = v->a;
        } else if (v->kind == Expr::Bin && v->op == '-' && v->a->kind == Expr::KInt && itemAtCounter(v->b, CI)) {
            sign = -1, c = v->a->ki, v = v->b;
        } else {
            return false;
        }
        ah.shape = 12, ah.a = v->list;
        ah.words[0] = sign, ah.words[1] = c;
        for (size_t k = 0; k < clamps.size(); k++) ah.words[2 + 2 * k] = clamps[k].first, ah.words[3 + 2 * k] = clamps[k].second;
        return true;
    }

    // An invariant float worked out before the loop: a constant, or a register (its steps added
    // to `ops`, scratch registers below -200).
    bool workOut(const Expr* e, std::vector<LOp>& ops, bool& isConst, double& k, Reg& reg) {
        if (e->kind == Expr::KFloat) return isConst = true, k = e->kf, true;
        if (e->kind == Expr::Inv && e->cls == CF) return isConst = false, reg = e->reg, true;
        if (e->kind != Expr::Bin || e->cls != CF) return false;
        bool ca, cb;
        double ka = 0, kb = 0;
        Reg ra{0, CF}, rb{0, CF};
        if (!workOut(e->a, ops, ca, ka, ra) || !workOut(e->b, ops, cb, kb, rb)) return false;
        const char* stem = e->op == '+' ? "add" : e->op == '-' ? "sub" : e->op == '*' ? "mul" : "div";
        if (ca && cb) {
            k = e->op == '+' ? ka + kb : e->op == '-' ? ka - kb : e->op == '*' ? ka * kb : ka / kb;
            return isConst = true, true;
        }
        const Reg d{-200 - static_cast<int>(exprs.size()), CF};
        LOp l;
        l.defs = {d};
        if (!ca && !cb) {
            l.stem = std::string(stem) + "f", l.named = {d, ra, rb}, l.uses = {ra, rb};
        } else if (!ca) {
            l.stem = std::string(stem) + "fk", l.named = {d, ra}, l.uses = {ra}, l.kf = kb;
        } else {
            l.stem = std::string(stem) + "fkr", l.named = {d, rb}, l.uses = {rb}, l.kf = ka;
        }
        ops.push_back(l);
        return isConst = false, reg = d, true;
    }

    // The steps that run a recognised loop's template, before it: its words set, the template,
    // the counter and the total read back.
    bool templateSteps(const Ahead& ah, const Reg& next, const Reg& left, std::vector<LOp>& ops) {
        auto word = [&](int at, int64_t v) {
            LOp l;
            l.stem = "ctxk", l.slot = at, l.ki = v;
            ops.push_back(l);
        };
        auto store = [&](int at, const Reg& r) {
            LOp l;
            l.stem = r.cls == CF ? "ctxsf" : "ctxsi", l.named = {r}, l.uses = {r}, l.slot = at;
            ops.push_back(l);
        };
        auto load = [&](int at, const Reg& r) {
            LOp l;
            l.stem = r.cls == CF ? "ctxlf" : "ctxli", l.named = {r}, l.defs = {r}, l.slot = at;
            ops.push_back(l);
        };
        auto param = [&](int at, const Expr* e) {
            bool isConst;
            double k;
            Reg r{0, CF};
            if (!workOut(e, ops, isConst, k, r)) return false;
            if (isConst) {
                int64_t bits;
                std::memcpy(&bits, &k, 8);
                word(at, bits);
            } else {
                store(at, r);
            }
            return true;
        };
        // An operand in words at and at + 1 (stencils.cpp, operand).
        std::function<void(int, const Expr*, int64_t)> operandWords = [&](int at, const Expr* e, int64_t plus) {
            if (e->kind == Expr::KInt) return word(at, 0), word(at + 1, e->ki + plus);
            if (e->kind == Expr::Counter) return word(at, 1), word(at + 1, plus);
            if (e->kind == Expr::Bin) {  // something plus a constant
                const Expr* k = e->a->kind == Expr::KInt ? e->a : e->b;
                return operandWords(at, k == e->a ? e->b : e->a, plus + k->ki);
            }
            if (e->kind == Expr::Held) return word(at, (e->op == 'b' ? 4 : 3) | static_cast<int64_t>(static_cast<uint64_t>(plus) << 16)), word(at + 1, e->ki);
            word(at, 2 | static_cast<int64_t>(static_cast<uint64_t>(plus) << 16));
            // A register of a slot the loop never writes: read from there (2026-11-15), so that
            // the template's words keep no register from being kept in its slot (the loop's own
            // steps, which seldom run, may then hold more values than there are registers).
            bool entered = e->reg.slot >= 0 && templateHead >= 0;
            for (int u = templateHead; entered && u <= templateEnd; u++) entered = in[static_cast<size_t>(u)].kind(e->reg.slot).bits == kEntry;
            if (!entered) return store(at + 1, e->reg);
            LOp l;
            l.stem = "ctxsloti", l.slot = at + 1, l.slot2 = e->reg.slot;
            ops.push_back(l);
        };
        word(16, static_cast<int64_t>(ah.guards.size()));
        for (size_t g = 0; g < ah.guards.size(); g++) {
            const int at = g < 6 ? 17 + 5 * static_cast<int>(g) : 192 + 5 * static_cast<int>(g - 6);  // as stencils.cpp, guardsHold
            word(at, ah.guards[g].op);
            operandWords(at + 1, ah.guards[g].a, 0);
            operandWords(at + 3, ah.guards[g].b, 0);
        }
        word(112, static_cast<int64_t>(ah.classChecks.size()));
        for (size_t k = 0; k < ah.classChecks.size(); k++) word(113 + 2 * static_cast<int>(k), ah.classChecks[k].first), word(114 + 2 * static_cast<int>(k), ah.classChecks[k].second);
        word(70, static_cast<int64_t>(ah.updates.size()));
        for (size_t u = 0; u < ah.updates.size(); u++) {
            const int at = 71 + 4 * static_cast<int>(u);
            word(at, ah.updates[u].field);
            word(at + 1, ah.updates[u].how);
            if (ah.updates[u].how == 3) word(at + 3, ah.updates[u].constant);
            else operandWords(at + 2, ah.updates[u].with, 0);
        }
        if (ah.shape == 14) word(61, ah.mixDivisor), word(62, ah.mixDivideFirst ? 1 : 0);
        if (ah.shape == 19) {
            word(50, ah.baseMode);
            if (ah.baseMode >= 1) operandWords(51, ah.baseA, 0);
            if (ah.baseMode == 2) operandWords(53, ah.baseB, 0);
            word(56, ah.outMode);  // into another list: where it writes (always set: words outlive a template)
            if (ah.outMode >= 1) operandWords(57, ah.outA, 0);
            if (ah.outMode == 2) operandWords(59, ah.outB, 0);
            for (size_t k = 0; k < ah.mixWords.size(); k++) word(96 + static_cast<int>(k), ah.mixWords[k]);
            if ((ah.mixWords[0] & 2) != 0) word(240, ah.addTo), word(241, ah.addTrue);  // added at the end of a list (2026-11-15)
            word(111, static_cast<int64_t>(ah.floatLanes.size()));
            auto bitsOf = [](double d) {
                int64_t b;
                std::memcpy(&b, &d, 8);
                return b;
            };
            for (size_t j = 0; j < ah.floatLanes.size(); j++) {
                const Ahead::FloatLane& lane = ah.floatLanes[j];
                const int at = 128 + 16 * static_cast<int>(j);
                word(at, static_cast<int64_t>(lane.terms.size()) | (lane.c != nullptr ? 0x100 : 0));
                for (size_t k = 0; k < lane.terms.size(); k++) {
                    word(at + 1 + static_cast<int>(k), lane.terms[k].first);
                    // A weight in a slot the loop never writes, read from there (no register kept
                    // for it while the template runs: nine weights are more than there are).
                    const Expr* w = lane.terms[k].second;
                    bool entered = w->kind == Expr::Inv && w->reg.slot >= 0;
                    for (int u = templateHead; entered && u <= templateEnd; u++) entered = in[static_cast<size_t>(u)].kind(w->reg.slot).bits == kEntry;
                    if (entered) {
                        LOp l;
                        l.stem = "ctxslot", l.slot = at + 5 + static_cast<int>(k), l.slot2 = w->reg.slot;
                        ops.push_back(l);
                    } else if (!param(at + 5 + static_cast<int>(k), w)) {
                        return false;
                    }
                }
                word(at + 9, bitsOf(lane.c != nullptr ? lane.c->kf : 0.0));
                word(at + 10, bitsOf(lane.lo));
                word(at + 11, bitsOf(lane.hi));
            }
        }
        if (ah.shape == 26) {
            word(50, ah.baseMode);
            if (ah.baseMode >= 1) operandWords(51, ah.baseA, 0);
            if (ah.baseMode == 2) operandWords(53, ah.baseB, 0);
            for (size_t k = 0; k < ah.mixWords.size(); k++) word(128 + static_cast<int>(k), ah.mixWords[k]);
        }
        if (ah.shape == 21) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(55, ah.copyWhat[0]);
        }
        if (ah.shape == 33) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(53, ah.copyWhat[0]), word(54, ah.copyWhat[1]);
            operandWords(130, ah.yA, 0);
        }
        if (ah.shape == 32) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(53, ah.copyWhat[0]);
            for (int q = 0; q < 4; q++) {
                word(130 + 4 * q, ah.fourBase[q] != nullptr ? 1 : 0);
                if (ah.fourBase[q] != nullptr) operandWords(131 + 4 * q, ah.fourBase[q], 0);
                word(133 + 4 * q, ah.fourK[q]);
                if (!param(146 + q, ah.fourWeight[q])) return false;
            }
        }
        if (ah.shape == 31) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(53, ah.copyWhat[0]);
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(66, ah.copyWhat[1]);
            word(129, ah.copyWhat[2]);
            word(130, ah.yA != nullptr ? 1 : 0);
            if (ah.yA != nullptr) operandWords(131, ah.yA, 0);
        }
        if (ah.shape == 30) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(53, ah.copyWhat[0]);
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(66, ah.copyWhat[1]);
            word(130, ah.yA != nullptr ? 1 : 0);
            if (ah.yA != nullptr) operandWords(131, ah.yA, 0);
            word(133, ah.copyWhat[2]);
        }
        if (ah.shape == 29) {
            word(50, ah.baseMode);
            if (ah.baseMode >= 1) operandWords(51, ah.baseA, 0);
            if (ah.baseMode == 2) operandWords(53, ah.baseB, 0);
            word(56, ah.outMode);
            if (ah.outMode >= 1) operandWords(57, ah.outA, 0);
            if (ah.outMode == 2) operandWords(59, ah.outB, 0);
            word(63, ah.yMode);
            if (ah.yMode >= 1) operandWords(64, ah.yA, 0);
            if (ah.yMode == 2) operandWords(66, ah.yB, 0);
            word(97, ah.mixWords[0]), word(98, ah.mixWords[1]);
            operandWords(130, ah.sizeW, 0);
            operandWords(132, ah.sizeH, 0);
        }
        if (ah.shape == 28) {
            word(50, ah.baseMode);
            if (ah.baseMode >= 1) operandWords(51, ah.baseA, 0);
            if (ah.baseMode == 2) operandWords(53, ah.baseB, 0);
            word(56, ah.outMode);
            if (ah.outMode >= 1) operandWords(57, ah.outA, 0);
            if (ah.outMode == 2) operandWords(59, ah.outB, 0);
            word(97, ah.mixWords[0]), word(98, ah.mixWords[1]), word(130, ah.mixWords[2]);
            if (!param(129, ah.p1)) return false;
        }
        if (ah.shape == 27) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(66, ah.copyWhat[0]);
            word(129, ah.copyWhat[1]);
        }
        if (ah.shape == 24 || ah.shape == 25) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(53, ah.copyWhat[0]);
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(66, ah.copyWhat[1]);
            if (ah.shape == 25) word(97, ah.mixWords[1]), word(98, ah.mixWords[2]);
        }
        if (ah.shape == 23) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(55, ah.copyWhat[0]);
        }
        if (ah.shape == 22) {
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(55, ah.copyWhat[0]), word(56, ah.copyWhat[1]), word(57, ah.copyWhat[2]);
        }
        if (ah.shape == 20) {
            word(50, ah.baseA != nullptr ? 1 : 0);
            if (ah.baseA != nullptr) operandWords(51, ah.baseA, 0);
            word(63, ah.fromBase != nullptr ? 1 : 0);
            if (ah.fromBase != nullptr) operandWords(64, ah.fromBase, 0);
            word(55, ah.copyWhat[0]), word(56, ah.copyWhat[1]), word(57, ah.copyWhat[2]);
        }
        if (ah.shape == 18) {
            word(50, ah.baseMode);
            if (ah.baseMode >= 1) operandWords(51, ah.baseA, 0);
            if (ah.baseMode == 2) operandWords(53, ah.baseB, 0);
            word(55, ah.fill[0]), word(56, ah.fill[1]), word(57, ah.fill[2]), word(58, ah.fill[3]), word(59, ah.fill[4]);
        }
        if (ah.shape >= 15 && ah.shape <= 17) {
            word(50, ah.baseMode);
            if (ah.baseMode >= 1) operandWords(51, ah.baseA, 0);
            if (ah.baseMode == 2) operandWords(53, ah.baseB, 0);
            for (size_t k = 0; k < ah.fields.size(); k++) word(55 + static_cast<int>(k), ah.fields[k]);
            word(59, static_cast<int64_t>(ah.fields.size()));
        }
        word(0, static_cast<int64_t>(ah.shape));
        word(4, ah.out), word(5, ah.a), word(6, ah.b);
        for (int k = 0; k < 6; k++) word(7 + k, ah.words[k]);
        word(13, ah.bytesOut ? 1 : 0);
        word(14, ah.checkSlot), word(15, ah.checkKind);
        word(47, ah.checkSlot2), word(48, ah.checkKind2);
        if (ah.p1 != nullptr && !param(7, ah.p1)) return false;
        if (ah.p2 != nullptr && !param(8, ah.p2)) return false;
        if (ah.addend != nullptr) store(8, ah.addend->reg);
        word(242, ah.iterSlot >= 0 ? 1 : 0);  // a for over a list (2026-11-15: any shape that takes one, not only kLoopWIterSumField)
        if (ah.iterSlot >= 0) {
            word(60, ah.iterSlot);
        } else {
            store(1, next), store(2, left);
        }
        if (ah.hasAcc) store(3, ah.acc);
        LOp run;
        run.stem = "tloop";
        ops.push_back(run);
        if (ah.iterSlot < 0) load(1, next), load(2, left);
        if (ah.hasAcc) load(3, ah.acc);
        return true;
    }

    // Each loop of the region (a for over a range, step 1, nothing of the VM's in the region)
    // whose body fits a template: its template's steps put where the loop is entered, before its
    // first instruction (headOps, for the region's own loop; the end of the instruction before,
    // for a loop inside it, entered by falling into it alone).
    std::vector<LOp> headOps;
    int templates = 0;

    void makeAhead() {
        // Lists looked at once: none, no loop made ahead. Where the VM's only work is the way to a
        // return or a throw (lookedBeforeEnds), a loop is made ahead as anywhere (2026-11-13): its
        // body may hold no way out but a guard's, which the template checks never fires first.
        if (prologue.empty()) return;
        for (size_t e = 0; e < ins.size(); e++) {
            if (!in[e].known || ins[e].op != Op::Loop) continue;
            const LOp& back = results[e].ops.back();
            const int h = back.jumpTo;
            if (h < 0 || static_cast<size_t>(h) >= e || (ins[static_cast<size_t>(h)].op != Op::RangeNext && ins[static_cast<size_t>(h)].op != Op::IterNextRef)) continue;
            // Entered by falling in from the instruction before alone (or the region's start); a
            // `continue` inside the body goes back to it too (2026-11-15: recognise takes one as a
            // skip, and refuses any other).
            bool alone = true;
            for (size_t i = 0; i < ins.size() && alone; i++) {
                if (!in[i].known || i == e) continue;
                for (const LOp& l : results[i].ops)
                    if (l.jumpTo == h && !(l.stem == "loopback" && i > static_cast<size_t>(h) && i < e)) alone = false;
            }
            if (!alone) continue;
            if (h > 0) {
                const Result& pre = results[static_cast<size_t>(h) - 1];
                if (!in[static_cast<size_t>(h) - 1].known || pre.island || !pre.fallsThrough || pre.fallExit >= 0) continue;
            }
            Ahead ah;
            Reg next{0, CI}, left{0, CI};
            if (!recognise(h, static_cast<int>(e), ah, next, left)) continue;
            std::vector<LOp> ops;
            if (!templateSteps(ah, next, left, ops)) continue;
            // (Counting, 0.9.50277: a range's times round added up as the template starts, cntadd, for a whole function's region to
            // weigh it by; its word given as the code is made. WW_TEMPLATE_ROUNDS=0: not.)
            static const bool templateRounds = native::onUnlessZero("WW_TEMPLATE_ROUNDS");
            if (h == 0 && counting && templateRounds && ins[0].op == Op::RangeNext) {
                LOp add;
                add.stem = "cntadd";
                add.slot = u16(ins[0], 0) + 1;
                ops.insert(ops.begin(), add);
            }
            if (h == 0) headOps = ops;
            else results[static_cast<size_t>(h) - 1].ops.insert(results[static_cast<size_t>(h) - 1].ops.end(), ops.begin(), ops.end());
            templates++;
        }
    }

    // ---- Liveness: which registers each instruction reads before writing ----

    // Each instruction's values live as it starts, as a set made the first time it is asked for
    // (liveIn), from findLive's bits (2026-11-17: made for every instruction, they were most of
    // findLive's time; most are never asked for).
    mutable std::vector<std::set<Reg>> liveSets;
    mutable std::vector<char> liveSetMade;
    const std::set<Reg>& liveIn(size_t i) const {
        if (!liveSetMade[i]) {
            liveSets[i] = denseSet(liveBits[i]);
            liveSetMade[i] = 1;
        }
        return liveSets[i];
    }

    // What a way out reads: the registers it writes back. (A way to an instruction the VM comes
    // back in at loads what that reads after.)
    static void addUses(std::set<Reg>& live, const ExitPoint& e) {
        // Backwards, as a way out may load a value kept in a cell before writing it back
        // (spillHome): what it loads is no read of the way in to it.
        std::set<Reg> here;
        for (auto l = e.stores.rbegin(); l != e.stores.rend(); ++l) {
            for (const Reg& d : l->defs) here.erase(d);
            here.insert(l->uses.begin(), l->uses.end());
        }
        live.insert(here.begin(), here.end());
    }

    // Each value written to a slot and read only on the straight way after, before anything
    // else comes in, leaves or writes the slot again (the stack's slots, mostly, which every
    // expression of the loop shares), given a register name of its own: one slot's values then
    // no longer clash as one wherever any of them is wanted. A value a way out writes back, or
    // that is wanted where a jump goes, keeps the slot's name.
    int renamed = 0;
    // The flag named by every step that writes or reads it (stencils.cpp's i9, 2026-11-19): the
    // comparisons and the steps that find a bool (writers), the jumps on it and the steps that
    // keep it (readers), in the region's instructions, its ways out and the steps before it. So
    // its life is found as any value's is, and what is alive beside it is given another register.
    void markFlag() {
        static const std::set<std::string> writers = {"isnull", "hasi", "hasv", "hask", "setadd", "noflag", "loadflag", "idxbool",
                                                      "hidxbool", "clsflag", "eqsm", "notflag", "cmpstr", "eqv", "cmpstrk", "eqchk", "eqchs", "sameobj", "isent", "istyp", "iskind"};
        static const std::set<std::string> readers = {"jfalse", "jtrue", "notflag", "setbool", "hsetbool", "storeb"};
        const Reg flag{kFlagSlot, CI};
        auto mark = [&](LOp& l) {
            const std::string& s = l.stem;
            const bool compares = s.size() == 4 && (s.rfind("lt", 0) == 0 || s.rfind("le", 0) == 0 || s.rfind("gt", 0) == 0 || s.rfind("ge", 0) == 0 || s.rfind("eq", 0) == 0) &&
                                  (s.substr(2) == "ii" || s.substr(2) == "ik" || s.substr(2) == "ff" || s.substr(2) == "fk");
            if (readers.count(s) && std::find(l.uses.begin(), l.uses.end(), flag) == l.uses.end()) l.uses.push_back(flag);
            if ((compares || writers.count(s)) && std::find(l.defs.begin(), l.defs.end(), flag) == l.defs.end()) l.defs.push_back(flag);
        };
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (LOp& l : results[i].ops) mark(l);
            for (ExitPoint& e : results[i].exits)
                for (LOp& l : e.stores) mark(l);
        }
        for (LOp& l : headOps) mark(l);
    }
    // `a != b` jumped on (2026-11-18): `!=` is `==` and a not to the VM, so three steps, the
    // comparison into the flag, the flag turned round and a jump where it is false, made one jump
    // on the comparison itself, where it holds (on ints: `<` turned round, jumped on where false,
    // jumps where `<` holds, as jnge does; `==` so is jeq). The jump takes the comparison's place,
    // where its operands are as it read them (the VM's answer goes to the first operand's slot:
    // read again at the jump, that slot is the answer), the not and the jump left with no steps.
    // Only where nothing comes in at the not or the jump, nor leaves there, the jump goes to an
    // instruction of the region, and the answer is wanted nowhere else: its slot, and the not's,
    // above the top once the jump is done (the LZW loop's `found != 0`, each time round).
    void jumpsOnNot() {
        const size_t n = ins.size();
        std::vector<char> comesIn(n, 0);
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops)
                if (l.jumpTo >= 0 && static_cast<size_t>(l.jumpTo) < n) comesIn[static_cast<size_t>(l.jumpTo)] = 1;
            for (const int r : results[i].resumes)
                if (r >= 0 && static_cast<size_t>(r) < n) comesIn[static_cast<size_t>(r)] = 1;
            for (const ExitPoint& e : results[i].exits)
                if (e.toEntry >= 0 && static_cast<size_t>(e.toEntry) < n) comesIn[static_cast<size_t>(e.toEntry)] = 1;
        }
        for (const std::set<int>* s : {&entries, &resumed})
            for (const int e : *s)
                if (e >= 0 && static_cast<size_t>(e) < n) comesIn[static_cast<size_t>(e)] = 1;
        static const std::map<std::string, std::string> holds = {{"lt", "jnge"}, {"le", "jngt"}, {"gt", "jnle"}, {"ge", "jnlt"}, {"eq", "jeq"}};
        for (size_t i = 0; i + 2 < n; i++) {
            if (!in[i].known || !in[i + 1].known || !in[i + 2].known || comesIn[i + 1] || comesIn[i + 2]) continue;
            Result& a = results[i];
            Result& b = results[i + 1];
            Result& c = results[i + 2];
            if (a.island || b.island || c.island || a.ops.empty() || !a.fallsThrough || a.fallExit >= 0 || !b.fallsThrough || b.fallExit >= 0) continue;
            if (b.ops.size() != 1 || b.ops[0].stem != "notflag" || !b.exits.empty()) continue;
            if (c.ops.size() != 1 || c.ops[0].stem != "jfalse" || c.ops[0].exit >= 0 || c.ops[0].jumpExit >= 0 || c.ops[0].jumpTo < 0) continue;
            LOp& compare = a.ops.back();
            if (compare.stem.size() != 4 || compare.exit >= 0 || compare.jumpTo >= 0 || compare.jumpExit >= 0) continue;
            const std::string operands = compare.stem.substr(2);
            const auto turned = holds.find(compare.stem.substr(0, 2));
            if ((operands != "ii" && operands != "ik") || turned == holds.end()) continue;
            // The answer's slot (the comparison's and the not's, each its first operand) above the
            // top the jump leaves, on both its ways: wanted by nothing after.
            const Ins& isNot = ins[i + 1];
            const Ins& jumps = ins[i + 2];
            if (isNot.op != Op::RNot || jumps.op != Op::RJumpIfFalse || u8(isNot, 1) != u8(ins[i], 0) || u8(jumps, 0) != u8(isNot, 0)) continue;
            const int top = u8(jumps, 1);  // the top on both ways (RJumpIfFalse: u8 B, u8 T)
            if (u8(ins[i], 0) < top || u8(isNot, 0) < top) continue;
            compare.stem = turned->second + operands;
            compare.jumpTo = c.ops[0].jumpTo;
            b.ops.clear();
            c.ops.clear();
        }
    }
    // The comparisons of `a && b` and `a || b` (emitter plan part 4): a jump on the flag to an
    // instruction that only jumps on the flag again knows what it will find there (0 where jfalse
    // jumped, 1 where jtrue did), so it goes where that one would: on past it, or to its target.
    // Before the values are renamed, which then sees the jumps as they are.
    void threadFlagJumps() {
        const size_t n = ins.size();
        auto onlyAJump = [&](int t) -> const LOp* {
            if (t < 0 || static_cast<size_t>(t) >= n || !in[static_cast<size_t>(t)].known) return nullptr;
            const Result& r = results[static_cast<size_t>(t)];
            if (r.island || r.ops.size() != 1 || !r.exits.empty() || r.fallExit >= 0 || !r.fallsThrough) return nullptr;
            const LOp& l = r.ops[0];
            if ((l.stem != "jfalse" && l.stem != "jtrue") || l.exit >= 0 || l.jumpExit >= 0 || l.jumpTo < 0) return nullptr;
            return &l;
        };
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            for (LOp& l : results[i].ops) {
                if ((l.stem != "jfalse" && l.stem != "jtrue") || l.jumpTo < 0 || l.jumpExit >= 0) continue;
                const bool flag = l.stem == "jtrue";  // what the flag is where it jumps
                for (int hops = 0; hops < 8; hops++) {
                    const LOp* next = onlyAJump(l.jumpTo);
                    if (next == nullptr) break;
                    const int to = (next->stem == "jtrue") == flag ? next->jumpTo : l.jumpTo + 1;
                    if (to == l.jumpTo || static_cast<size_t>(to) >= n || !in[static_cast<size_t>(to)].known) break;
                    l.jumpTo = to;
                }
            }
        }
    }
    // A comparison and the jump on its answer just after it made one step on the processor's
    // flags (emitter plan part 4): ltik then jfalse is jnltik (jump where `<` does not hold), ltik
    // then jtrue is jngeik. Where nothing comes in at the jump and the answer, the flag, is
    // wanted on neither of the jump's ways. After findLive; true where any was made one (the
    // liveness then to be found again).
    bool fuseFlagJumps() {
        const size_t n = ins.size();
        if (n < 2) return false;
        std::vector<char> comesIn(n, 0);
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops)
                if (l.jumpTo >= 0 && static_cast<size_t>(l.jumpTo) < n) comesIn[static_cast<size_t>(l.jumpTo)] = 1;
            for (const int r : results[i].resumes)
                if (r >= 0 && static_cast<size_t>(r) < n) comesIn[static_cast<size_t>(r)] = 1;
            for (const ExitPoint& e : results[i].exits)
                if (e.toEntry >= 0 && static_cast<size_t>(e.toEntry) < n) comesIn[static_cast<size_t>(e.toEntry)] = 1;
        }
        for (const std::set<int>* s : {&entries, &resumed})
            for (const int e : *s)
                if (e >= 0 && static_cast<size_t>(e) < n) comesIn[static_cast<size_t>(e)] = 1;
        // Where it does not hold (jfalse after it), and where it does (jtrue): a comparison of
        // floats with a NaN holds for none, and jumps where it does not.
        static const std::map<std::string, std::string> fails = {{"ltii", "jnltii"}, {"leii", "jnleii"}, {"gtii", "jngtii"}, {"geii", "jngeii"}, {"eqii", "jneqii"},
                                                                 {"ltik", "jnltik"}, {"leik", "jnleik"}, {"gtik", "jngtik"}, {"geik", "jngeik"}, {"eqik", "jneqik"},
                                                                 {"ltff", "jnltff"}, {"leff", "jnleff"}, {"gtff", "jngtff"}, {"geff", "jngeff"}, {"eqff", "jneqff"},
                                                                 {"ltfk", "jnltfk"}, {"lefk", "jnlefk"}, {"gtfk", "jngtfk"}, {"gefk", "jngefk"}, {"eqfk", "jneqfk"}};
        static const std::map<std::string, std::string> holds = {{"ltii", "jngeii"}, {"leii", "jngtii"}, {"gtii", "jnleii"}, {"geii", "jnltii"}, {"eqii", "jeqii"},
                                                                 {"ltik", "jngeik"}, {"leik", "jngtik"}, {"gtik", "jnleik"}, {"geik", "jnltik"}, {"eqik", "jeqik"},
                                                                 {"gtfk", "jgtfk"}, {"lefk", "jlefk"}};
        const Reg flag{kFlagSlot, CI};
        bool changed = false;
        for (size_t i = 0; i + 1 < n; i++) {
            if (!in[i].known || !in[i + 1].known || comesIn[i + 1]) continue;
            Result& a = results[i];
            Result& b = results[i + 1];
            if (a.island || b.island || a.ops.empty() || !a.fallsThrough || a.fallExit >= 0 || !b.fallsThrough || b.fallExit >= 0 || !b.exits.empty()) continue;
            if (b.ops.size() != 1 || (b.ops[0].stem != "jfalse" && b.ops[0].stem != "jtrue")) continue;
            const LOp& jump = b.ops[0];
            if (jump.exit >= 0 || jump.jumpExit >= 0 || jump.jumpTo < 0) continue;
            LOp& compare = a.ops.back();
            if (compare.exit >= 0 || compare.jumpTo >= 0 || compare.jumpExit >= 0) continue;
            const auto& names = jump.stem == "jfalse" ? fails : holds;
            const auto made = names.find(compare.stem);
            if (made == names.end()) continue;
            if (i + 2 >= n || liveIn(static_cast<size_t>(jump.jumpTo)).count(flag) || liveIn(i + 2).count(flag)) continue;
            compare.stem = made->second;
            compare.jumpTo = jump.jumpTo;
            compare.defs.erase(std::remove(compare.defs.begin(), compare.defs.end(), flag), compare.defs.end());
            b.ops.clear();
            changed = true;
        }
        return changed;
    }
    // A loop whose head first tests whether to go on (jngtik to just past the loop's end) has that
    // test at its end too (part 4): the loopback, back to the head and its test each time round,
    // made a loop step (loopgtik) that tests at the end and goes back past the head's test, into
    // the rest of the loop, where it goes on, on past the end where not: one jump each time round
    // where there were two. The head keeps its test for the way in. Not in a region made first,
    // whose counts are at each instruction's start. True where any was.
    bool rotateLoops() {
        static const std::map<std::string, std::string> goesOn = {
            {"jngtik", "loopgtik"}, {"jnltik", "loopltik"}, {"jngeik", "loopgeik"}, {"jnleik", "loopleik"}, {"jneqik", "loopeqik"}, {"jeqik", "loopneik"},
            {"jngtii", "loopgtii"}, {"jnltii", "loopltii"}, {"jngeii", "loopgeii"}, {"jnleii", "loopleii"}, {"jneqii", "loopeqii"}, {"jeqii", "loopneii"}};
        if (counting) return false;
        const size_t n = ins.size();
        bool changed = false;
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            Result& r = results[i];
            if (r.island || r.ops.empty() || r.fallExit >= 0) continue;
            LOp& back = r.ops.back();
            if (back.stem != "loopback" || back.jumpTo < 0 || back.jumpExit >= 0) continue;
            const size_t h = static_cast<size_t>(back.jumpTo);
            if (h >= i || !in[h].known) continue;
            const Result& head = results[h];
            if (head.island || head.ops.empty() || (head.ops.size() == 1 && (head.fallExit >= 0 || !head.fallsThrough))) continue;
            const LOp& test = head.ops[0];
            const auto made = goesOn.find(test.stem);
            if (made == goesOn.end() || test.exit >= 0 || !test.defs.empty()) continue;
            // Where the loop ends: past its end, the next instruction the region has (those between,
            // which it never reaches, have no code); or out of the region, the head's way out, the
            // same values in the same registers here.
            LOp on;  // (a jump to what follows the loop step: nothing, once laid out, for the first)
            on.stem = "jump";
            if (test.jumpExit >= 0) {
                r.exits.push_back(head.exits[static_cast<size_t>(test.jumpExit)]);
                on.jumpExit = static_cast<int>(r.exits.size()) - 1;
            } else {
                size_t past = i + 1;
                while (past < n && !in[past].known) past++;
                if (past >= n || test.jumpTo != static_cast<int>(past)) continue;
                on.jumpTo = static_cast<int>(past);
            }
            LOp loop;
            loop.stem = made->second;
            loop.named = test.named;
            loop.uses = test.uses;
            loop.ki = test.ki;
            loop.jumpTo = static_cast<int>(h);
            loop.pastTest = true;
            loop.exit = back.exit;
            back = loop;
            r.ops.push_back(on);
            changed = true;
        }
        return changed;
    }
    // A whole number constant made a float (part 4: `40 + t * 200`, the 40 an int, so setik then
    // cvtif each time round) is the float itself (setfk), along each straight run of instructions
    // from where nothing else comes in. True where any was (the liveness then to be found again).
    bool foldConstants() {
        const size_t n = ins.size();
        std::vector<char> comesIn(n, 0);
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops)
                if (l.jumpTo >= 0 && static_cast<size_t>(l.jumpTo) < n) comesIn[static_cast<size_t>(l.jumpTo)] = 1;
            for (const int r : results[i].resumes)
                if (r >= 0 && static_cast<size_t>(r) < n) comesIn[static_cast<size_t>(r)] = 1;
            for (const ExitPoint& e : results[i].exits)
                if (e.toEntry >= 0 && static_cast<size_t>(e.toEntry) < n) comesIn[static_cast<size_t>(e.toEntry)] = 1;
        }
        for (const std::set<int>* s : {&entries, &resumed})
            for (const int e : *s)
                if (e >= 0 && static_cast<size_t>(e) < n) comesIn[static_cast<size_t>(e)] = 1;
        bool changed = false;
        std::map<Reg, int64_t> known;  // whole number values set to a constant, and not since changed
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known || comesIn[i] || (i > 0 && (!in[i - 1].known || !results[i - 1].fallsThrough || results[i - 1].island))) known.clear();
            if (!in[i].known) continue;
            if (results[i].island) {
                known.clear();
                continue;
            }
            for (LOp& l : results[i].ops) {
                if (l.stem == "cvtif" && l.named.size() == 2) {
                    auto k = known.find(l.named[1]);
                    if (k != known.end()) {
                        const Reg to = l.named[0];
                        LOp made;
                        made.stem = "setfk";
                        made.named = {to};
                        made.defs = {to};
                        made.kf = static_cast<double>(k->second);
                        made.exit = l.exit;
                        l = made;
                        changed = true;
                    }
                }
                for (const Reg& d : l.defs) known.erase(d);
                if (l.stem == "setik" && l.named.size() == 1) known[l.named[0]] = l.ki;
            }
        }
        return changed;
    }
    // A setik or setfk whose answer nothing wants after it left out (after foldConstants, and
    // findLive again): backwards through each instruction's steps, as findLive goes, what is
    // wanted after each. True where any was.
    bool dropUnwantedConstants() {
        const size_t n = ins.size();
        bool changed = false;
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            Result& r = results[i];
            std::set<Reg> live;
            if (r.fallExit >= 0) addUses(live, r.exits[static_cast<size_t>(r.fallExit)]);
            else if (r.fallsThrough && i + 1 < n) live = liveIn(i + 1);
            std::vector<bool> drop(r.ops.size(), false);
            for (size_t k = r.ops.size(); k-- > 0;) {
                LOp& l = r.ops[k];
                if (l.jumpTo >= 0) live.insert(liveIn(static_cast<size_t>(l.jumpTo)).begin(), liveIn(static_cast<size_t>(l.jumpTo)).end());
                if (l.jumpExit >= 0) addUses(live, r.exits[static_cast<size_t>(l.jumpExit)]);
                if ((l.stem == "setik" || l.stem == "setfk") && l.named.size() == 1 && l.exit < 0 && !live.count(l.named[0])) {
                    drop[k] = true;
                    changed = true;
                    continue;
                }
                for (const Reg& d : l.defs) live.erase(d);
                if (l.exit >= 0) addUses(live, r.exits[static_cast<size_t>(l.exit)]);
                live.insert(l.uses.begin(), l.uses.end());
            }
            size_t w = 0;
            for (size_t k = 0; k < r.ops.size(); k++)
                if (!drop[k]) r.ops[w++] = std::move(r.ops[k]);
            r.ops.resize(w);
        }
        return changed;
    }
    void renameValues() {
        std::vector<bool> joined(ins.size(), false);
        if (!joined.empty()) joined[0] = true;
        for (int e : entries)
            if (e >= 0 && static_cast<size_t>(e) < joined.size()) joined[static_cast<size_t>(e)] = true;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            const Result& r = results[i];
            for (const LOp& l : r.ops)
                if (l.jumpTo >= 0) joined[static_cast<size_t>(l.jumpTo)] = true;
            for (const ExitPoint& e : r.exits)
                if (e.toEntry >= 0) joined[static_cast<size_t>(e.toEntry)] = true;
            for (const Edge& e : r.edges)
                if (e.to >= 0 && static_cast<size_t>(e.to) != i + 1) joined[static_cast<size_t>(e.to)] = true;
        }
        auto has = [](const std::vector<Reg>& v, const Reg& d) { return std::find(v.begin(), v.end(), d) != v.end(); };
        auto exitReads = [&](const ExitPoint& e, const Reg& d) {
            for (const LOp& l : e.stores)
                if (has(l.uses, d)) return true;
            return false;
        };
        // The value written at (i, p): the steps reading it, the ways out writing it back, and
        // for each instruction it is in, the steps it is the slot's value at (`hi` past the last
        // step: on falling through, or out by the fall's way out). A way out that writes it back
        // is renamed with it where every step leaving by it is one of those.
        struct Web {
            std::vector<std::pair<size_t, size_t>> sites;
            std::set<std::pair<size_t, int>> outs;
            std::map<size_t, std::pair<size_t, size_t>> cover;
        };
        auto follow = [&](size_t i, size_t p, const Reg& d, Web& w) {
            size_t ii = i, pp = p + 1;
            for (;;) {
                const Result& r = results[ii];
                const size_t lo = pp;
                for (; pp < r.ops.size(); pp++) {
                    const LOp& l = r.ops[pp];
                    const bool reads = has(l.uses, d), writes = has(l.defs, d);
                    if (reads) w.sites.emplace_back(ii, pp);
                    if (l.exit >= 0 && exitReads(r.exits[static_cast<size_t>(l.exit)], d)) w.outs.emplace(ii, l.exit);
                    if (writes && !reads) {
                        w.cover[ii] = {lo, pp};  // its way out is before the write; its jump after
                        return true;
                    }
                    if (l.jumpTo >= 0 && liveIn(static_cast<size_t>(l.jumpTo)).count(d)) return false;
                    if (l.jumpExit >= 0 && exitReads(r.exits[static_cast<size_t>(l.jumpExit)], d)) w.outs.emplace(ii, l.jumpExit);
                }
                w.cover[ii] = {lo, r.ops.size()};
                if (r.fallExit >= 0) {
                    if (exitReads(r.exits[static_cast<size_t>(r.fallExit)], d)) w.outs.emplace(ii, r.fallExit);
                    return true;
                }
                if (!r.fallsThrough || ii + 1 >= ins.size()) return true;
                if (!liveIn(ii + 1).count(d)) return true;
                if (joined[ii + 1] || !in[ii + 1].known || results[ii + 1].island) return false;
                ii++;
                pp = 0;
            }
        };
        // Every step leaving by a way out the value is written back on is one it is the value at.
        auto outsHold = [&](const Web& w, const Reg& d) {
            for (const auto& [ii, k] : w.outs) {
                const Result& r = results[ii];
                if (r.exits[static_cast<size_t>(k)].toEntry >= 0) return false;
                const auto [lo, hi] = w.cover.at(ii);
                for (size_t q = 0; q < r.ops.size(); q++) {
                    const LOp& l = r.ops[q];
                    if (l.exit == k && (q < lo || q > hi)) return false;
                    // A jump goes after the step's writes: past the value where the step writes it.
                    if (l.jumpExit == k && (q < lo || q > hi || (q == hi && has(l.defs, d)))) return false;
                }
                if (r.fallExit == k && hi != r.ops.size()) return false;
            }
            return true;
        };
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known || results[i].island) continue;
            for (size_t p = 0; p < results[i].ops.size(); p++) {
                const std::vector<Reg> defs = results[i].ops[p].defs;
                for (const Reg& d : defs) {
                    if (d.slot < 0 || has(results[i].ops[p].uses, d)) continue;
                    Web w;
                    if (!follow(i, p, d, w) || w.sites.empty() || !outsHold(w, d)) continue;
                    const Reg to{-1000000 - renamed++, d.cls};
                    auto rename = [&](LOp& l) {
                        for (auto* list : {&l.named, &l.uses, &l.defs})
                            for (Reg& x : *list)
                                if (x == d) x = to;
                    };
                    // The write, each read (one that writes it again, as an increment does, keeps
                    // it the same value), and the ways out writing it back (to its slot, as before).
                    for (Reg& x : results[i].ops[p].named) if (x == d) x = to;
                    for (Reg& x : results[i].ops[p].defs) if (x == d) x = to;
                    for (const auto& [si, sp] : w.sites) rename(results[si].ops[sp]);
                    for (const auto& [ii, k] : w.outs)
                        for (LOp& l : results[ii].exits[static_cast<size_t>(k)].stores) rename(l);
                }
            }
        }
    }

    // The region's values numbered in Reg's own order, so that liveness and clashes are kept as
    // rows of bits (2026-11-17: as sets of values, made afresh for every instruction on every pass
    // and after every spill, they were most of the 21 ms the first GIF written spent making its
    // regions). Walking a row's bits from the lowest visits values as walking a set of them did.
    std::vector<Reg> denseRegs;
    std::map<Reg, int> denseIndex;
    size_t denseWords = 0;
    std::vector<std::vector<uint64_t>> liveBits;  // liveIn as bits
    std::vector<std::vector<std::vector<uint64_t>>> exitUseBits;  // each way out's uses, by instruction
    void numberValues() {
        std::vector<Reg> all;
        auto take = [&](const LOp& l) {
            all.insert(all.end(), l.uses.begin(), l.uses.end());
            all.insert(all.end(), l.defs.begin(), l.defs.end());
            all.insert(all.end(), l.named.begin(), l.named.end());
        };
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops) take(l);
            for (const ExitPoint& e : results[i].exits)
                for (const LOp& l : e.stores) take(l);
        }
        for (const LOp& l : headOps) take(l);
        std::sort(all.begin(), all.end());
        all.erase(std::unique(all.begin(), all.end()), all.end());
        denseRegs = std::move(all);
        denseIndex.clear();
        for (size_t k = 0; k < denseRegs.size(); k++) denseIndex.emplace_hint(denseIndex.end(), denseRegs[k], static_cast<int>(k));
        denseWords = (denseRegs.size() + 63) / 64;
    }
    std::set<Reg> denseSet(const std::vector<uint64_t>& bits) const {
        std::set<Reg> out;
        for (size_t w = 0; w < bits.size(); w++)
            for (uint64_t b = bits[w]; b != 0; b &= b - 1) out.emplace_hint(out.end(), denseRegs[w * 64 + static_cast<size_t>(std::countr_zero(b))]);
        return out;
    }

    void findLive() {
        numberValues();
        const size_t n = ins.size(), words = denseWords;
        auto bit = [&](std::vector<uint64_t>& bits, const Reg& r, bool on) {
            const size_t k = static_cast<size_t>(denseIndex.at(r));
            if (on) bits[k / 64] |= uint64_t{1} << (k % 64);
            else bits[k / 64] &= ~(uint64_t{1} << (k % 64));
        };
        // Each way out's uses (addUses), as bits, made once (and kept for giveRegisters).
        std::vector<std::vector<std::vector<uint64_t>>>& exitUses = exitUseBits;
        exitUses.assign(n, {});
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            for (const ExitPoint& e : results[i].exits) {
                // As addUses: backwards through its stores, what each writes no use of the way in.
                std::vector<uint64_t> bits(words, 0);
                for (auto l = e.stores.rbegin(); l != e.stores.rend(); ++l) {
                    for (const Reg& d : l->defs) bit(bits, d, false);
                    for (const Reg& u : l->uses) bit(bits, u, true);
                }
                exitUses[i].push_back(std::move(bits));
            }
        }
        auto orIn = [](std::vector<uint64_t>& to, const std::vector<uint64_t>& from) {
            for (size_t w = 0; w < to.size(); w++) to[w] |= from[w];
        };
        liveBits.assign(n, std::vector<uint64_t>(words, 0));
        std::vector<uint64_t> live(words, 0);
        for (bool changed = true; changed;) {
            changed = false;
            for (int i = static_cast<int>(n) - 1; i >= 0; i--) {
                if (!in[static_cast<size_t>(i)].known) continue;
                const Result& r = results[static_cast<size_t>(i)];
                const auto& ex = exitUses[static_cast<size_t>(i)];
                if (r.fallExit >= 0) live = ex[static_cast<size_t>(r.fallExit)];
                else if (r.fallsThrough && i + 1 < static_cast<int>(n)) live = liveBits[static_cast<size_t>(i) + 1];
                else std::fill(live.begin(), live.end(), 0);
                for (auto l = r.ops.rbegin(); l != r.ops.rend(); ++l) {
                    if (l->jumpTo >= 0) orIn(live, liveBits[static_cast<size_t>(l->jumpTo)]);
                    if (l->jumpExit >= 0) orIn(live, ex[static_cast<size_t>(l->jumpExit)]);
                    for (const Reg& d : l->defs) bit(live, d, false);
                    if (l->exit >= 0) orIn(live, ex[static_cast<size_t>(l->exit)]);
                    for (const Reg& u : l->uses) bit(live, u, true);
                }
                if (live != liveBits[static_cast<size_t>(i)]) {
                    liveBits[static_cast<size_t>(i)] = live;
                    changed = true;
                }
            }
        }
        liveSets.assign(n, {});
        liveSetMade.assign(n, 0);
        // Where the region starts, before its first instruction: the steps of its loop's template.
        liveStart = n == 0 ? std::set<Reg>{} : liveIn(0);
        for (auto l = headOps.rbegin(); l != headOps.rend(); ++l) {
            for (const Reg& d : l->defs) liveStart.erase(d);
            liveStart.insert(l->uses.begin(), l->uses.end());
        }
        for (int e : entries)
            for (const Reg& r : e == 0 ? liveStart : liveIn(static_cast<size_t>(e)))
                if (r.slot < 0) refuse("a scratch register read before it is written");
    }
    std::set<Reg> liveStart;
    const std::set<Reg>& liveAt(int entry) const { return entry == 0 ? liveStart : liveIn(static_cast<size_t>(entry)); }

    // ---- Registers ----

    // Each value its register: two that are wanted at once in two, and those never wanted at
    // once sharing one, as the processor has nine for ints and eight for floats.
    std::map<Reg, int> regs;

    std::map<Reg, std::set<Reg>> clash;

    bool giveRegisters() {
        regs.clear();
        clash.clear();
        std::map<Reg, std::set<Reg>> moves;
        // The clashes as rows of bits over findLive's numbering, made into `clash` at the end
        // (2026-11-17: inserted into sets one pair at a time, they were the most of the time
        // making a region took). A row's bits are only those of its own class.
        const size_t n = denseRegs.size(), words = denseWords;
        std::vector<std::vector<uint64_t>> rows(n, std::vector<uint64_t>(words, 0));
        std::vector<uint64_t> noted(words, 0), ints(words, 0);
        for (size_t k = 0; k < n; k++)
            if (denseRegs[k].cls == CI) ints[k / 64] |= uint64_t{1} << (k % 64);
        auto idx = [&](const Reg& r) { return static_cast<size_t>(denseIndex.at(r)); };
        auto has = [](const std::vector<uint64_t>& bits, size_t k) { return (bits[k / 64] >> (k % 64)) & 1; };
        auto put = [](std::vector<uint64_t>& bits, size_t k) { bits[k / 64] |= uint64_t{1} << (k % 64); };
        auto meet = [&](const Reg& a, const Reg& b) {
            if (a.cls != b.cls || a == b) return;
            put(rows[idx(a)], idx(b));
        };
        auto note = [&](const Reg& r) { put(noted, idx(r)); };
        // `d` meets every value in `live` of its class but itself.
        auto meetAll = [&](const Reg& d, const std::vector<uint64_t>& live) {
            const size_t k = idx(d);
            std::vector<uint64_t>& row = rows[k];
            const bool isInt = d.cls == CI;
            for (size_t w = 0; w < words; w++) row[w] |= live[w] & (isInt ? ints[w] : ~ints[w]);
            row[k / 64] &= ~(uint64_t{1} << (k % 64));
        };
        // Each value in `live` noted, and meeting all the others of its class.
        auto together = [&](const std::vector<uint64_t>& live) {
            for (size_t w = 0; w < words; w++)
                for (uint64_t b = live[w]; b != 0; b &= b - 1) {
                    const size_t a = w * 64 + static_cast<size_t>(std::countr_zero(b));
                    put(noted, a);
                    meetAll(denseRegs[a], live);
                }
        };
        // What each way in loads, at once; and the steps before the region's first instruction.
        for (int e : entries) {
            if (e != 0) {
                together(liveBits[static_cast<size_t>(e)]);
                continue;
            }
            std::vector<uint64_t> start(words, 0);
            for (const Reg& s : liveStart) put(start, idx(s));
            together(start);
        }
        {
            std::set<Reg> live = ins.empty() ? std::set<Reg>{} : liveIn(0);
            for (auto l = headOps.rbegin(); l != headOps.rend(); ++l) {
                for (const Reg& d : l->defs) {
                    note(d);
                    for (const Reg& x : live) meet(d, x);
                }
                for (const Reg& d : l->defs) live.erase(d);
                live.insert(l->uses.begin(), l->uses.end());
                for (const Reg& u : l->named) note(u);
            }
        }
        std::vector<uint64_t> live(words, 0);
        auto orIn = [](std::vector<uint64_t>& to, const std::vector<uint64_t>& from) {
            for (size_t w = 0; w < to.size(); w++) to[w] |= from[w];
        };
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            const Result& r = results[i];
            for (const ExitPoint& e : r.exits)
                if (e.toEntry >= 0) together(liveBits[static_cast<size_t>(e.toEntry)]);
            // Backwards through its steps, as findLive goes: what a step writes meets what is
            // wanted after it.
            const auto& exitBits = exitUseBits[i];
            if (r.fallExit >= 0) live = exitBits[static_cast<size_t>(r.fallExit)];
            else if (r.fallsThrough && i + 1 < ins.size()) live = liveBits[i + 1];
            else std::fill(live.begin(), live.end(), 0);
            for (auto l = r.ops.rbegin(); l != r.ops.rend(); ++l) {
                if (l->jumpTo >= 0) orIn(live, liveBits[static_cast<size_t>(l->jumpTo)]);
                if (l->jumpExit >= 0) orIn(live, exitBits[static_cast<size_t>(l->jumpExit)]);
                // A move's two ends do not clash for the move itself: they may share a register,
                // and the move is then nothing.
                const bool isMove = (l->stem == "movi" || l->stem == "movf") && l->named.size() == 2;
                if (isMove) {
                    moves[l->named[0]].insert(l->named[1]);
                    moves[l->named[1]].insert(l->named[0]);
                }
                // A step that writes its answer before it may leave (native::writesBeforeLeaving):
                // the answer meets what its way out reads too, which so keeps its register.
                std::vector<uint64_t> leaving;
                if (l->exit >= 0 && writesBeforeLeaving(l->stem)) {
                    leaving = live;
                    orIn(leaving, exitBits[static_cast<size_t>(l->exit)]);
                }
                for (const Reg& d : l->defs) {
                    note(d);
                    if (isMove) {
                        // Every value wanted after but the move's source.
                        std::vector<uint64_t> others = live;
                        const size_t s = idx(l->named[1]);
                        others[s / 64] &= ~(uint64_t{1} << (s % 64));
                        meetAll(d, others);
                    } else {
                        meetAll(d, leaving.empty() ? live : leaving);
                    }
                }
                for (const Reg& d : l->defs) {
                    const size_t k = idx(d);
                    live[k / 64] &= ~(uint64_t{1} << (k % 64));
                }
                if (l->exit >= 0) orIn(live, exitBits[static_cast<size_t>(l->exit)]);
                for (const Reg& u : l->uses) put(live, idx(u));
                for (const Reg& u : l->named) note(u);
            }
            // A way out's own steps, backwards too (2026-11-15): a value loaded from its cell
            // (spillHome) meets what the stores after it write back, or its register could be
            // one of theirs, overwritten before they store it (a NaN's floori leaving with the
            // stack's copy of x in the register y was loaded into: the VM floored y).
            for (const ExitPoint& e : r.exits) {
                std::set<Reg> wanted;
                for (auto l = e.stores.rbegin(); l != e.stores.rend(); ++l) {
                    for (const Reg& d : l->defs) {
                        note(d);
                        for (const Reg& x : wanted) meet(d, x);
                    }
                    for (const Reg& d : l->defs) wanted.erase(d);
                    wanted.insert(l->uses.begin(), l->uses.end());
                    for (const Reg& u : l->named) note(u);
                }
            }
        }
        // Each clash both ways, as meet made them; then as `clash` has them: every value noted or
        // met, each with those it meets.
        for (size_t a = 0; a < n; a++)
            for (size_t w = 0; w < words; w++)
                for (uint64_t b = rows[a][w]; b != 0; b &= b - 1) put(rows[w * 64 + static_cast<size_t>(std::countr_zero(b))], a);
        for (size_t a = 0; a < n; a++) {
            bool any = has(noted, a) != 0;
            for (size_t w = 0; w < words && !any; w++) any = rows[a][w] != 0;
            if (!any) continue;
            std::set<Reg>& s = clash.emplace_hint(clash.end(), denseRegs[a], std::set<Reg>{})->second;
            for (size_t w = 0; w < words; w++)
                for (uint64_t b = rows[a][w]; b != 0; b &= b - 1) s.emplace_hint(s.end(), denseRegs[w * 64 + static_cast<size_t>(std::countr_zero(b))]);
        }
        // The order (Chaitin's, as Briggs has it): one clashing with fewer than there are
        // registers set aside, those it meets then clashing with one fewer, and again; where
        // none is, the one clashing most set aside all the same, in hope. Registers given the
        // other way round, each the lowest none of those it meets has: one set aside with fewer
        // clashes than registers always finds one, and the hoped-for often do.
        // How often each value is read or written: of those that may wait, the one used least is
        // set aside first.
        // (Over findLive's numbering, in arrays, 2026-11-17: the same picks, in the same order of
        // values, as the maps and sets they were in, which made each pick a walk of map lookups.)
        std::vector<int> traffic(n, 0);
        for (size_t i = 0; i < ins.size(); i++)
            if (in[i].known)
                for (const LOp& l : results[i].ops) {
                    for (const Reg& u : l.uses) traffic[idx(u)]++;
                    for (const Reg& d : l.defs) traffic[idx(d)]++;
                }
        std::vector<Reg> order;
        {
            std::vector<int> degree(n, 0);
            std::vector<size_t> left;  // in the values' order
            for (const auto& [r, others] : clash) {
                degree[idx(r)] = static_cast<int>(others.size());
                left.push_back(idx(r));
            }
            std::vector<char> isLeft(n, 0);
            for (size_t k : left) isLeft[k] = 1;
            while (!left.empty()) {
                // Of those clashing with fewer than there are registers, the one used least: set
                // aside first, it is given its register last.
                size_t pick = left.size();
                for (size_t j = 0; j < left.size(); j++) {
                    const size_t k = left[j];
                    if (degree[k] < (denseRegs[k].cls == CI ? kIntRegisters : kFloatRegisters) && (pick == left.size() || traffic[k] < traffic[left[pick]])) pick = j;
                }
                if (pick == left.size())
                    for (size_t j = 0; j < left.size(); j++)
                        if (pick == left.size() || degree[left[j]] > degree[left[pick]]) pick = j;
                const size_t r = left[pick];
                left.erase(left.begin() + static_cast<std::ptrdiff_t>(pick));
                isLeft[r] = 0;
                order.push_back(denseRegs[r]);
                for (size_t w = 0; w < words; w++)
                    for (uint64_t b = rows[r][w]; b != 0; b &= b - 1) {
                        const size_t o = w * 64 + static_cast<size_t>(std::countr_zero(b));
                        if (isLeft[o]) degree[o]--;
                    }
            }
            std::reverse(order.begin(), order.end());
        }
        // The flag first, in its own register.
        const Reg flag{kFlagSlot, CI};
        if (clash.count(flag)) regs[flag] = kFlagRegister;
        for (const Reg& r : order) {
            if (r == flag) continue;
            const int limit = r.cls == CI ? kIntRegisters : kFloatRegisters;
            std::vector<bool> taken(static_cast<size_t>(limit), false);
            for (const Reg& o : clash[r]) {
                auto g = regs.find(o);
                if (g != regs.end()) taken[static_cast<size_t>(g->second)] = true;
            }
            int got = -1;
            // A register of what it is moved from or to, where it is free.
            for (const Reg& m : moves[r]) {
                auto g = regs.find(m);
                if (got < 0 && g != regs.end() && !taken[static_cast<size_t>(g->second)]) got = g->second;
            }
            for (int k = 0; k < limit && got < 0; k++)
                if (!taken[static_cast<size_t>(k)]) got = k;
            if (got < 0) return false;
            regs[r] = got;
        }
        return true;
    }

    // ---- Values kept in their slots, where there are too many for the registers ----

    std::set<Reg> spilled;
    int temps = 0;

    // What is written back of a slot as the state `st` has it: its step, or "" where that is not
    // one kind.
    static LOp storeOf(const State& st, const Reg& r) {
        LOp l;
        l.slot = r.slot;
        const K k = st.kind(r.slot);
        const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
        if (r.cls == CF) {
            if (w == kFloat) l.stem = "storef";
        } else if (w == kInt) {
            l.stem = "storei";
        } else if (w == kByte) {
            l.stem = "storeby";
        } else if (w == kWhole && k.src >= 0) {
            l.stem = "storew";
            l.slot2 = k.src;
        }
        return l;
    }

    // The slots some state takes another slot to be a copy of, as entered: their memory must
    // hold what was entered until a way out has copied it, so none of them is written there
    // early.
    std::set<int> copySources() const {
        std::set<int> from;
        auto add = [&](const State& st) {
            for (const auto& [slot, k] : st.kinds)
                if ((k.bits & kCopies) != 0 && k.src >= 0) from.insert(k.src);
        };
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            add(in[i]);
            add(results[i].after);
            for (const ExitPoint& e : results[i].exits) add(e.state);
        }
        return from;
    }

    // One more value kept in its slot: of those that can be (a slot's, one kind wherever it is
    // written, not changed in place by Math's functions, not one another is a copy of as
    // entered), the one clashing most for how often it is used. False where there is none.
    // `more`: another in the same round, before what clashes is found again: none but those in their slots.
    bool spillOne(bool more = false) {
        std::map<Reg, double> used;
        std::set<Reg> barred;
        for (const int slot : copySources()) {
            barred.insert(Reg{slot, CI});
            barred.insert(Reg{slot, CF});
        }
        // And a value written back as one kind at one place and another at another (2026-11-14: an
        // int made a byte in place by toByte(), which checks it and writes nothing): kept in its
        // slot, it would stay the first kind there, as each write leaves it, where a way out after
        // the change wants the second.
        std::map<Reg, std::string> writtenAs;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            const Result& res = results[i];
            // (Each use weighed by how often it runs a time round, where that was counted.)
            const double counted = perRound(i);
            const double weight = counted < 0 ? 1.0 : counted;
            for (const LOp& l : res.ops) {
                for (const Reg& u : l.uses) used[u] += weight;
                for (const Reg& d : l.defs) {
                    used[d] += weight * writeWeight();
                    if (ins[i].op == Op::Numeric || storeOf(res.after, d).stem.empty()) barred.insert(d);
                }
                for (const auto* list : {&l.uses, &l.defs})
                    for (const Reg& r : *list) {
                        if (r.slot < 0) continue;
                        const std::string as = storeOf(res.after, r).stem;
                        if (auto [seen, added] = writtenAs.emplace(r, as); !added && seen->second != as) barred.insert(r);
                    }
            }
        }
        // The steps before the region's first instruction are not rewritten: what they use stays.
        for (const LOp& l : headOps)
            for (const auto* list : {&l.named, &l.uses, &l.defs})
                for (const Reg& r : *list) barred.insert(r);
        const Reg* best = nullptr;
        double bestScore = -1;
        for (const auto& [r, others] : clash) {
            if (r.slot < 0 || spilled.count(r) || barred.count(r)) continue;
            const double score = static_cast<double>(others.size()) / (spillFloor() + used[r]);
            if (score > bestScore) {
                bestScore = score;
                best = &r;
            }
        }
        if (best == nullptr) return !more && spillHome();
        spillInSlot(*best);
        return true;
    }
    // What spilling did, in order ('S' a value kept in its slot, 'H' one in a cell), so that it can
    // be done again from the region as it was (allocate).
    std::vector<std::pair<char, Reg>> spillLog;
    bool judgingSplits = false;
    std::map<Reg, double> splitSavings;
    // `r` kept in its slot everywhere: each read loaded first, each write written back after.
    void spillInSlot(const Reg r) {
        // In the first way (allocate): what splitting it instead would save, judged now, while it is
        // still itself in the region; worth a try from a load or a store a time round.
        if (judgingSplits) {
            double saving = 0;
            if (coldUse(r) >= 0 && splitOne(r, &saving) && saving >= 1.0) splitSavings[r] = saving;
        }
        spillLog.emplace_back('S', r);
        spilled.insert(r);
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            Result& res = results[i];
            std::vector<LOp> out;
            for (LOp l : res.ops) {
                std::vector<LOp> after;
                const bool reads = std::find(l.uses.begin(), l.uses.end(), r) != l.uses.end();
                const bool writes = std::find(l.defs.begin(), l.defs.end(), r) != l.defs.end();
                if (reads || writes) {
                    const Reg t{-100 - temps++, r.cls};
                    madeBySpill.insert(t);
                    if (reads) {
                        LOp load;
                        load.stem = r.cls == CI ? "loadi" : "loadf";
                        load.named = {t};
                        load.defs = {t};
                        load.slot = r.slot;
                        out.push_back(load);
                    }
                    if (writes) {
                        LOp store = storeOf(res.after, r);
                        store.named = {t};
                        store.uses = {t};
                        after.push_back(store);
                    }
                    for (auto* list : {&l.named, &l.uses, &l.defs})
                        for (Reg& x : *list)
                            if (x == r) x = t;
                }
                out.push_back(l);
                out.insert(out.end(), after.begin(), after.end());
            }
            res.ops = std::move(out);
            // Kept in its slot: nothing of it written back at a way out.
            for (ExitPoint& e : res.exits)
                std::erase_if(e.stores, [&](const LOp& l) { return !l.named.empty() && l.named[0] == r; });
        }
    }

    // ---- Giving registers, spilling where too few (with part C's splits, 2026-11-18) ----
    //
    // Registers given as before: where there are too few, a value at a time kept in its slot (or a
    // cell) until all have one. Then, where what runs was counted and a value so kept is one the hot
    // path uses, the same done again from the region as it was, each such value split instead
    // (splitOne: in its register on the hot path, in its slot on the cold one) where that saves
    // work; kept where every value then has a register, and otherwise the first way done again, as
    // it was. So a split only ever takes the place of a value kept in memory everywhere: none is
    // split that the first way left in a register (2026-11-18: split as values were chosen, the
    // flood fill split two values it never had to keep in memory, and ran 10 to 20% slower).
    // `onSpill` is told of each step taken; false where values cannot all be given registers.
    // `split` false: none tried, as in one kept behind the SSA tier's (0.9.50382: each try is the whole done again, and the
    // physics' Touch2D.cut, a loop of 600 instructions, was 1.1 s of the builder's time each time it was made, all else waiting
    // for it, for a region gone into only once the SSA tier's is dropped). WW_SPLIT_BEHIND=1: tried there too, as before.
    template <class OnSpill>
    bool allocate(OnSpill&& onSpill, bool split = true) {
        struct Saved {
            std::vector<Result> results;
            int temps, homes;
            std::set<Reg> spilled, housed, madeBySpill, splitValues;
        };
        const Saved before{results, temps, homes, spilled, housed, madeBySpill, splitValues};
        auto restoreTo = [&](const Saved& s) {
            results = s.results;
            temps = s.temps, homes = s.homes;
            spilled = s.spilled, housed = s.housed, madeBySpill = s.madeBySpill, splitValues = s.splitValues;
            findLive();
        };
        auto restore = [&] { restoreTo(before); };
        spillLog.clear();
        splitSavings.clear();
        judgingSplits = split && !hotPath().empty();
        while (!giveRegisters()) {
            if (!spillOne()) {
                judgingSplits = false;
                return false;
            }
            // (Of a long region that only counts, or is kept behind the SSA tier's, four at a time, 0.9.50382: each round finds what is
            // live and what clashes anew, some 35 of them for the physics' Touch2D.cut, 4 ms each. WW_SPILL_ONE=1: one, as before.)
            static const bool oneOnly = std::getenv("WW_SPILL_ONE") != nullptr;
            if (!oneOnly && ins.size() > 200 && (counting || !split))
                for (int more = 0; more < 3 && spillOne(true);) more++;
            onSpill();
            findLive();
        }
        judgingSplits = false;
        // None worth splitting: the first way stands, nothing done again.
        if (splitSavings.empty()) return true;
        // The candidates: values kept in their slots that splitting would save work on (judged as
        // each was kept so, splitSavings), the one it would save most on first.
        const std::vector<std::pair<char, Reg>> logged = spillLog;
        // The first way's region kept, to go back to without doing it again where nothing is split.
        const Saved afterFirst{results, temps, homes, spilled, housed, madeBySpill, splitValues};
        auto backToFirst = [&] {
            restoreTo(afterFirst);
            spillLog = logged;
            return giveRegisters();
        };
        std::vector<std::pair<double, Reg>> candidates;
        for (const auto& [r, saving] : splitSavings) candidates.emplace_back(saving, r);
        const std::vector<std::pair<char, Reg>> first = logged;
        std::stable_sort(candidates.begin(), candidates.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        // The first way done again from the region as it was, the values in `split` split where
        // splitOne finds it saves work; whether every value then has a register.
        auto replay = [&](const std::set<Reg>& split) {
            restore();
            spillLog.clear();
            for (const auto& [kind, r] : first) {
                if (kind == 'H') spillHomeOf(r);
                else if (split.count(r) && splitOne(r)) splitValues.insert(r);
                else spillInSlot(r);
                findLive();
            }
            return giveRegisters();
        };
        // One candidate at a time: kept split where the rest still have registers (each try the
        // whole done again: a few at most, as only values the hot path uses are tried).
        std::set<Reg> kept;
        bool lastFits = false;  // the region as it now is: as it was before any spilling
        static const bool traceSplit = std::getenv("WW_TRACE_SPLIT") != nullptr;
        for (const auto& [use, r] : candidates) {
            std::set<Reg> trying = kept;
            trying.insert(r);
            lastFits = replay(trying);
            if (traceSplit) std::fprintf(stderr, "split try %d (saving %.2f): %s\n", r.slot, use, lastFits ? "fits" : "does not fit");
            if (lastFits) kept = std::move(trying);
        }
        // The region left as the last try made it: done again with what was kept, unless that was it.
        const bool fits = lastFits ? true : kept.empty() ? backToFirst() : replay(kept);
        onSpill();
        return fits;
    }
    // ---- A value's life split (registers-plan.html part C, 2026-11-18) ----
    //
    // The region's instructions in two: the hot path, those run at least half as often as the
    // busiest (as the region made first counted) and reached from the loop's start through others
    // so, and the cold path, the rest. A value to be kept
    // in its slot that the hot path uses is kept so only on the cold path, and keeps its register
    // on the hot one. On the cold path each read is loaded first and each write written back, as
    // spillOne does everywhere, and its ways out have it in its slot already. Where the hot path
    // goes into the cold one with it wanted, its register is written to its slot; where the cold
    // path comes back, it is loaded again. Each such step is put at the start of the instruction
    // gone into where every way into it is from the other path (and the VM does not come in there),
    // so that the path it comes from never runs it; on the way itself otherwise. Ways in are as
    // before: a value wanted where the VM comes in is loaded from its slot. Only where it saves work
    // as the counts weigh it (the cost check below), and only for a value allocate's first way kept
    // in its slot. (Splitting the other way, a value only passing through the hot path kept in
    // memory there, was tried on 2026-11-18 and was no better: the pressure is on the cold path.)
    // False where it cannot be (nothing counted; not used on the hot path, or neither used nor
    // wanted on the cold one; one kind of it not written back where it would be; saving nothing):
    // kept in its slot everywhere instead. WW_TRACE_SPLIT=1 says, for each region, each value tried
    // and whether the rest still had registers.
    std::set<Reg> splitValues;
    // The hot path: each instruction run at least half as often as the busiest, as counted; empty
    // where nothing was.
    std::vector<char> hotPath() const {
        const size_t n = ins.size();
        double top = 0;
        for (size_t i = 0; i < n; i++)
            if (in[i].known) top = std::max(top, perRound(i));
        std::vector<char> hot;
        if (top <= 0) return hot;
        std::vector<char> often(n, 0);
        for (size_t i = 0; i < n; i++) often[i] = in[i].known && !results[i].island && perRound(i) >= 0.5 * top;
        // Only those reached from the loop's start through others so: an inner loop's start the cold
        // path alone goes to is cold, however often it runs (the LZW loop's codes put out a byte at a
        // time, its `while` run about half as often as the loop, 2026-11-18).
        hot.assign(n, 0);
        std::vector<size_t> work;
        if (often[0]) hot[0] = 1, work.push_back(0);
        while (!work.empty()) {
            const size_t i = work.back();
            work.pop_back();
            const Result& res = results[i];
            auto reach = [&](size_t to) {
                if (to < n && often[to] && !hot[to]) hot[to] = 1, work.push_back(to);
            };
            for (const LOp& l : res.ops)
                if (l.jumpTo >= 0) reach(static_cast<size_t>(l.jumpTo));
            if (res.fallsThrough && res.fallExit < 0) reach(i + 1);
        }
        return hot;
    }
    // How much the cold path uses a value the hot path uses (each use weighed by how often it
    // runs a time round): what splitting it would cost; -1 where it is not one to split (nothing
    // counted, not used on the hot path, or neither used nor wanted on the cold one).
    double coldUse(const Reg& r) const {
        const std::vector<char> hot = hotPath();
        if (hot.empty()) return -1;
        bool usedHot = false, onCold = false;
        double cold = 0;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops) {
                const int k = static_cast<int>(std::count(l.uses.begin(), l.uses.end(), r) + std::count(l.defs.begin(), l.defs.end(), r));
                if (k == 0) continue;
                if (hot[i]) usedHot = true;
                else onCold = true, cold += k * std::max(0.0, perRound(i));
            }
            if (!hot[i] && liveIn(i).count(r)) onCold = true;
        }
        return usedHot && onCold ? cold : -1;
    }
    // `saving`, where given: what splitting would save (the cost check below), nothing changed.
    bool splitOne(const Reg& r, double* saving = nullptr) {
        const size_t n = ins.size();
        const std::vector<char> hot = hotPath();
        if (hot.empty() || coldUse(r) < 0) return false;
        // The cold path keeps it in memory.
        std::vector<char> memory(n, 0);
        for (size_t i = 0; i < n; i++) memory[i] = in[i].known && !hot[i];
        // The ways from one instruction to another within the region: by a step's jump, or falling
        // through after the last step (op -1).
        struct Way {
            size_t from;
            int op;
            size_t to;
        };
        std::vector<Way> ways;
        std::vector<std::vector<size_t>> preds(n);
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            const Result& res = results[i];
            for (size_t p = 0; p < res.ops.size(); p++)
                if (res.ops[p].jumpTo >= 0) ways.push_back(Way{i, static_cast<int>(p), static_cast<size_t>(res.ops[p].jumpTo)});
            if (res.fallsThrough && res.fallExit < 0 && i + 1 < n && in[i + 1].known) ways.push_back(Way{i, -1, i + 1});
        }
        for (const Way& w : ways) preds[w.to].push_back(w.from);
        // What goes where the two sides meet, made before anything is rewritten: steps at an
        // instruction's start, or on a way, keyed by which of its instruction's jumps the way is
        // (its place among them: rewriting only puts steps in, so the k-th jump stays the k-th),
        // -1 for falling through after the last step.
        auto jumpOrdinal = [&](size_t i, int op) {
            if (op < 0) return -1;
            int k = 0;
            for (int p = 0; p < op; p++)
                if (results[i].ops[static_cast<size_t>(p)].jumpTo >= 0) k++;
            return k;
        };
        std::map<size_t, std::vector<LOp>> atStart;
        std::map<std::pair<size_t, int>, std::vector<LOp>> onWay;
        std::set<size_t> startDone;
        for (const Way& w : ways) {
            if (memory[w.from] == memory[w.to] || !in[w.to].known || !liveIn(w.to).count(r)) continue;
            LOp step;
            if (!memory[w.from]) {  // into the side that keeps it in memory: written to its slot
                step = storeOf(in[w.to], r);
                if (step.stem.empty()) return false;
                step.named = {r};
                step.uses = {r};
            } else {  // back to the side with its register: loaded again
                step.stem = r.cls == CI ? "loadi" : "loadf";
                step.named = {r};
                step.defs = {r};
                step.slot = r.slot;
            }
            bool allFromOther = !entries.count(static_cast<int>(w.to));
            for (size_t p : preds[w.to]) allFromOther = allFromOther && memory[p] == memory[w.from];
            if (allFromOther) {
                if (startDone.insert(w.to).second) atStart[w.to].push_back(step);
            } else {
                onWay[{w.from, jumpOrdinal(w.from, w.op)}].push_back(step);
            }
        }
        // Split only where it saves work, as the counts weigh it (2026-11-18: split whatever the
        // cost, the first try slowed loops whose hot path is an inner loop by up to a fifth): kept
        // in its slot everywhere, each read loads it and each write stores it (a write weighed as
        // spillOne weighs one); split, only those on the cold path do, and the steps where the paths
        // meet, each as often as where it is put runs.
        {
            auto often = [&](size_t i) {
                const double p = perRound(i);
                return p < 0 ? 1.0 : p;
            };
            double everywhere = 0, split = 0;
            for (size_t i = 0; i < n; i++) {
                if (!in[i].known) continue;
                for (const LOp& l : results[i].ops) {
                    const double c = often(i) * (static_cast<double>(std::count(l.uses.begin(), l.uses.end(), r)) +
                                                 writeWeight() * static_cast<double>(std::count(l.defs.begin(), l.defs.end(), r)));
                    everywhere += c;
                    if (memory[i]) split += c;
                }
            }
            for (const auto& [at, steps] : atStart) split += often(at) * static_cast<double>(steps.size());
            for (const auto& [key, steps] : onWay) split += often(key.first) * static_cast<double>(steps.size());
            if (split >= everywhere) return false;
            if (saving != nullptr) {
                *saving = everywhere - split;
                return true;
            }
        }
        // Every write on the side that keeps it in memory written back as one kind.
        for (size_t i = 0; i < n; i++) {
            if (!memory[i]) continue;
            for (const LOp& l : results[i].ops)
                if (std::find(l.defs.begin(), l.defs.end(), r) != l.defs.end() && storeOf(results[i].after, r).stem.empty()) return false;
        }
        // That side: each read loaded first, each write written back after (as spillOne); its ways
        // out have it in its slot already.
        for (size_t i = 0; i < n; i++) {
            if (!memory[i]) continue;
            Result& res = results[i];
            std::vector<LOp> out;
            for (LOp l : res.ops) {
                std::vector<LOp> after;
                const bool reads = std::find(l.uses.begin(), l.uses.end(), r) != l.uses.end();
                const bool writes = std::find(l.defs.begin(), l.defs.end(), r) != l.defs.end();
                if (reads || writes) {
                    const Reg t{-100 - temps++, r.cls};
                    madeBySpill.insert(t);
                    if (reads) {
                        LOp load;
                        load.stem = r.cls == CI ? "loadi" : "loadf";
                        load.named = {t};
                        load.defs = {t};
                        load.slot = r.slot;
                        out.push_back(load);
                    }
                    if (writes) {
                        LOp store = storeOf(res.after, r);
                        store.named = {t};
                        store.uses = {t};
                        after.push_back(store);
                    }
                    for (auto* list : {&l.named, &l.uses, &l.defs})
                        for (Reg& x : *list)
                            if (x == r) x = t;
                }
                out.push_back(l);
                out.insert(out.end(), after.begin(), after.end());
            }
            res.ops = std::move(out);
            for (ExitPoint& e : res.exits)
                std::erase_if(e.stores, [&](const LOp& l) { return !l.named.empty() && l.named[0] == r; });
        }
        // Where the sides meet: the steps at an instruction's start, and each way's before its jump
        // (found again by its place among the jumps) or after the last step.
        for (size_t i = 0; i < n; i++) {
            if (!in[i].known) continue;
            Result& res = results[i];
            std::vector<LOp> out;
            if (auto s = atStart.find(i); s != atStart.end()) out.insert(out.end(), s->second.begin(), s->second.end());
            int k = 0;
            for (LOp& l : res.ops) {
                if (l.jumpTo >= 0) {
                    if (auto w = onWay.find({i, k}); w != onWay.end()) out.insert(out.end(), w->second.begin(), w->second.end());
                    k++;
                }
                out.push_back(std::move(l));
            }
            if (auto e = onWay.find({i, -1}); e != onWay.end()) out.insert(out.end(), e->second.begin(), e->second.end());
            res.ops = std::move(out);
        }
        return true;
    }

    // Where no value can be kept in its slot: one kept in a cell of the region's own instead
    // (2026-11-13, at the user's word: any value may be moved out to memory), loaded where it is
    // read and stored where it is written, a way out that writes it back loading it first. Of
    // those not wanted where the VM comes in (which loads only from slots) nor used by the steps
    // before the region's first instruction, the one clashing most for how often it is used.
    // False where there is none, or every cell is taken.
    int homes = 0;
    bool spillHome() {
        if (homes >= kRegionHomes) return false;
        std::set<Reg> barred;
        for (int e : entries)
            if (e >= 0 && static_cast<size_t>(e) < ins.size()) barred.insert(liveIn(static_cast<size_t>(e)).begin(), liveIn(static_cast<size_t>(e)).end());
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (const ExitPoint& e : results[i].exits)
                if (e.toEntry >= 0 && static_cast<size_t>(e.toEntry) < ins.size())
                    barred.insert(liveIn(static_cast<size_t>(e.toEntry)).begin(), liveIn(static_cast<size_t>(e.toEntry)).end());
        }
        for (const LOp& l : headOps)
            for (const auto* list : {&l.named, &l.uses, &l.defs})
                for (const Reg& r : *list) barred.insert(r);
        std::map<Reg, int> uses;
        std::map<Reg, double> used;  // (weighed by how often each runs a time round, where counted)
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            const double counted = perRound(i);
            const double weight = counted < 0 ? 1.0 : counted;
            for (const LOp& l : results[i].ops) {
                for (const Reg& u : l.uses) uses[u]++, used[u] += weight;
                for (const Reg& d : l.defs) uses[d]++, used[d] += weight * writeWeight();
            }
        }
        const Reg* best = nullptr;
        double bestScore = -1;
        for (const auto& [r, others] : clash) {
            if (madeBySpill.count(r) || housed.count(r) || barred.count(r) || uses[r] == 0 || r.slot == kFlagSlot) continue;  // (not a load of what is kept already)
            const double score = static_cast<double>(others.size()) / (spillFloor() + used[r]);
            if (score > bestScore) {
                bestScore = score;
                best = &r;
            }
        }
        if (best == nullptr) return false;
        spillHomeOf(*best);
        return true;
    }
    // `r` kept in a cell of the region's own: loaded where read, stored where written.
    void spillHomeOf(const Reg r) {
        spillLog.emplace_back('H', r);
        housed.insert(r);
        const int64_t cell = homes++;
        const char* load = r.cls == CI ? "homeli" : "homelf";
        const char* store = r.cls == CI ? "homesi" : "homesf";
        auto loadOf = [&](const Reg& t) {
            LOp l;
            l.stem = load, l.named = {t}, l.defs = {t}, l.slot = cell;
            return l;
        };
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            Result& res = results[i];
            std::vector<LOp> out;
            for (LOp l : res.ops) {
                std::vector<LOp> after;
                const bool reads = std::find(l.uses.begin(), l.uses.end(), r) != l.uses.end();
                const bool writes = std::find(l.defs.begin(), l.defs.end(), r) != l.defs.end();
                if (reads || writes) {
                    const Reg t{-100 - temps++, r.cls};
                    madeBySpill.insert(t);
                    if (reads) out.push_back(loadOf(t));
                    if (writes) {
                        LOp keep;
                        keep.stem = store, keep.named = {t}, keep.uses = {t}, keep.slot = cell;
                        after.push_back(keep);
                    }
                    for (auto* list : {&l.named, &l.uses, &l.defs})
                        for (Reg& x : *list)
                            if (x == r) x = t;
                }
                out.push_back(l);
                out.insert(out.end(), after.begin(), after.end());
            }
            res.ops = std::move(out);
            // A way out writing it back: loaded from its cell first.
            for (ExitPoint& e : res.exits) {
                std::vector<LOp> stores;
                for (LOp l : e.stores) {
                    if (std::find(l.uses.begin(), l.uses.end(), r) != l.uses.end()) {
                        const Reg t{-100 - temps++, r.cls};
                        madeBySpill.insert(t);
                        stores.push_back(loadOf(t));
                        for (auto* list : {&l.named, &l.uses, &l.defs})
                            for (Reg& x : *list)
                                if (x == r) x = t;
                    }
                    stores.push_back(l);
                }
                e.stores = std::move(stores);
            }
        }
    }
    std::set<Reg> housed, madeBySpill;  // kept in cells; the registers spilling made to load and store
    std::string name(const LOp& l) const {
        std::string s = l.stem;
        for (size_t k = 0; k < l.named.size(); k++) s += "_" + std::to_string(regs.at(l.named[k]));
        return s;
    }

    // How much the region does itself, beside what it leaves to the VM each time round: where it
    // would leave too often for what it does between, the VM alone is as quick. A call counts as
    // two (2026-11-13, plans/calls-plan.html): the VM's quick call keeps everything in the frame's
    // slots, where the region writes its registers back and loads them again around it; a loop of
    // a call by name and six steps of its own ran 35% slower as a region than in the VM alone.
    // But one as one alone: the call a small method put in place makes where its object is of
    // another class (behind JUMP_IF_NOT_CLASS), which is seldom made, if ever.
    // What the VM does is weighed by how often it runs (2026-12-04, Snippy's typed int loops: `if (v_s <= K) { v_s +=
    // t } else { wo_s = pyIAdd(v_s, t) }`, its call on a branch never taken weighed as if made each time round, so the
    // loop had no region: 3.0 ms to 12): the region made first, which counts, leaves out what a jump in the loop may
    // go past (it counts how often that runs); the one made from its counts weighs each by its times a round, at most
    // one (what never ran, nothing).
    std::vector<bool> mayBeSkipped() const {
        std::vector<bool> out(ins.size(), false);
        // (The run code's jumps too, as jumpedTo finds them (0.9.50321): R_JUMP_IF_FALSE's and the compares', missed before, so that a call
        // behind `if (word in wanted)` was weighed as made each round, JadeProbe's scan refused once its bytes were read in place.
        // WW_SKIPPED_STACK_ONLY=1: the stack instructions' alone, as before.)
        static const bool stackOnly = std::getenv("WW_SKIPPED_STACK_ONLY") != nullptr;
        for (size_t k = 0; k < ins.size(); k++) {
            const Ins& x = ins[k];
            int at = targetOperand(x.op) - 1;
            if (!stackOnly && x.op == Op::RJumpIfFalse) at = 2;
            else if (!stackOnly && ((x.op >= Op::RJumpLtSS && x.op <= Op::RJumpEqSK) || (x.op >= Op::RJumpLtISS && x.op <= Op::RJumpEqFSK))) at = 3;
            if (at < 0) continue;
            auto to = index.find(static_cast<uint32_t>(i32(x, at)));
            if (to == index.end() || to->second <= static_cast<int>(k) + 1) continue;
            for (int i = static_cast<int>(k) + 1; i < to->second; i++) out[static_cast<size_t>(i)] = true;
        }
        return out;
    }
    bool worthIt() const {
        int work = 0, endingCalls = 0;
        double islands = 0;
        const std::vector<bool> ending = endingRuns(static_cast<int>(ins.size()), [&](int i) { return ins[static_cast<size_t>(i)].op; });
        const std::vector<bool> otherClass = behindClassChecks();
        const std::vector<bool> skippable = counting ? mayBeSkipped() : std::vector<bool>{};
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            if (results[i].island && (calls.count(static_cast<int>(i)) != 0 || likelyCalls.count(static_cast<int>(i)) != 0)) {
                // A call the SSA tier makes itself (emitter plan part 6): its callee's region runs it in
                // native code, the region's own work, not the VM's (counted as a few steps).
                work += 4;
                continue;
            }
            if (results[i].island) {
                // On a way out of the loop by return or throw: not its work. In a function's region
                // (2026-11-15), a call where it leaves for good on the way to its return (the rest the
                // VM's) is weighed apart: each time it is entered the region pays a way in and out
                // for what it does before (fib(25), its compare and a subtraction, 2.55 ms to 3.28).
                const double often = counting ? (skippable[i] ? 0.0 : 1.0) : perRound(i) < 0 ? 1.0 : std::min(1.0, perRound(i));
                if (!ending[i]) islands += (isCall(ins[i].op) && !otherClass[i] ? 2 : 1) * often;
                else if (function && isCall(ins[i].op)) endingCalls++;
                continue;
            }
            for (const LOp& l : results[i].ops)
                if (l.stem != "jump" && l.stem != "movi" && l.stem != "movf") work++;
        }
        static const int ratio = [] {
            const char* given = std::getenv("WW_NATIVE_RATIO");
            return given != nullptr ? std::atoi(given) : 6;
        }();
        // WW_WORTH: what each loop does itself and leaves to the VM, as weighed here.
        static const bool show = std::getenv("WW_WORTH") != nullptr;
        if (show) std::fprintf(stderr, "worth %s at %u: work %d islands %.2f, calls it ends at %d%s\n", f.name.c_str(), ins[0].at, work, islands, endingCalls,
                                    counting ? " (counting)" : "");
        // At least four steps of its own for each such call (fib 3: slower; Canvas.fillTurned 6
        // and Image.of 4: quicker, by 8% and 5% of fillTurned and drawPicture).
        // A function a call from native code may enter (2026-12-03, toww's maybeLogModeSwitch: four steps, a log line
        // written on a branch seldom taken): with no region, each such call is a way out of its caller's native code
        // and back in; with one, only a call that takes the VM's branch is. Two steps of its own for each.
        // Only where some way from its start reaches a return with no way out (2026-12-04, Snippy's pyCallV: `f is
        // PyFunction ? (f as PyFunction).callV(...) : pyCallValue(...)`, a call the VM's on either way: its region, once
        // `as` was native code's, went in and out twice a call, keyword calls 8% slower); else as any region.
        // And a function whose every way leaves for the VM: a call it ends at weighed as any island too, the VM coming back
        // in after it for the return (pyCallV again: 10 steps for two ways in and out a call).
        const bool leavesEachTime = function && !returnsWithoutLeaving();
        const int asked = function && f.nativeCallable && !leavesEachTime ? 2 : ratio;
        const double weighed = islands + (leavesEachTime ? 2 * endingCalls : 0);  // (as any call's island: out, and in after)
        if (show && leavesEachTime) std::fprintf(stderr, "worth %s at %u: no return without leaving\n", f.name.c_str(), ins[0].at);
        return work >= 3 && work >= asked * weighed && work >= 4 * endingCalls;
    }
    // Whether the region can go from its first instruction to a return without leaving for the VM: past calls native
    // code makes itself (part 6), not past any other island.
    bool returnsWithoutLeaving() const {
        std::vector<bool> seen(ins.size(), false);
        std::vector<int> next{0};
        while (!next.empty()) {
            const int i = next.back();
            next.pop_back();
            if (i < 0 || i >= static_cast<int>(ins.size()) || seen[static_cast<size_t>(i)]) continue;
            seen[static_cast<size_t>(i)] = true;
            const Result& r = results[static_cast<size_t>(i)];
            // (WW_WORTH=2: each instruction the way meets, 2026-12-07.)
            if (static const char* const w = std::getenv("WW_WORTH"); w != nullptr && std::strcmp(w, "2") == 0)
                std::fprintf(stderr, "worth %s: way at %u %s known %d island %d edges %zu\n", f.name.c_str(), ins[static_cast<size_t>(i)].at,
                             opName(ins[static_cast<size_t>(i)].op), in[static_cast<size_t>(i)].known ? 1 : 0, r.island ? 1 : 0, r.edges.size());
            if (!in[static_cast<size_t>(i)].known) continue;
            // (A return is the region's way out with its result, which a native caller takes: no leaving.)
            if (ins[static_cast<size_t>(i)].op == Op::Return || ins[static_cast<size_t>(i)].op == Op::ReturnInit) return true;
            if (r.island) {
                // (A call planned where its callee, each class's, has code of its own as the region is made; one whose
                // callee has only a body described, for callers (pyCallV's `callv` of three classes), may well leave.)
                bool stays = likelyCalls.count(i) != 0;
                if (const auto call = calls.find(i); call != calls.end()) {
                    stays = call->second->code != nullptr && *call->second->code != nullptr;
                    // (Unless WW_BODY_STAYS=0, a call of one class whose callee's body is described, to be put in place: going
                    // on too. 2026-12-07: toww's MovMemOffsetRegOp.execute, its `vm.regs.read16(...)` a body only, refused.)
                    static const bool bodyStays = native::onUnlessZero("WW_BODY_STAYS");
                    if (bodyStays && !stays && chains.find(i) == chains.end() && bodies.count(call->second) != 0) stays = true;
                    if (const auto chain = chains.find(i); chain != chains.end())
                        for (const native::CallInfo* more : chain->second) stays = stays && more->code != nullptr && *more->code != nullptr;
                }
                // (WW_WORTH: each island met on the way, whether the way goes on past it, 2026-12-07.)
                static const bool show = std::getenv("WW_WORTH") != nullptr;
                if (show) {
                    const auto call = calls.find(i);
                    std::fprintf(stderr, "worth %s: on the way, %s at %u: %s (planned %d, code %d)\n", f.name.c_str(), opName(ins[static_cast<size_t>(i)].op),
                                 ins[static_cast<size_t>(i)].at, stays ? "goes on" : "leaves", call != calls.end() ? 1 : 0,
                                 call != calls.end() && call->second->code != nullptr && *call->second->code != nullptr ? 1 : 0);
                }
                if (stays) next.push_back(i + 1);
                continue;
            }
            for (const Edge& e : r.edges) next.push_back(e.to);
            static const bool followJumpsIn = native::onUnlessZero("WW_FOLLOW_JUMPS_IN");  // (on since 2026-12-07)
            if (followJumpsIn)
                for (auto [from, to] = jumpsIn.equal_range(i); from != to; ++from) next.push_back(from->second);
        }
        return false;
    }
    // A whole function's region refused while callees it plans calls of have no code yet: unless WW_WAIT_CALLEES=0 (on since 2026-12-07), noted
    // as waiting for them (bodyOf's waiters), made again once when one has code (takeBodyWaiters). 2026-12-05 trial:
    // toww's checkSmcBefore, made before RanCode.startCovering had code (a loop: code, never a body), every way to its
    // returns past that call, so refused and never made again. (Only a refused region: waiting on every such call made
    // toww 4% slower, a function made again using up its one remaking.)
    void waitForCallees() const {
        static const bool on = native::onUnlessZero("WW_WAIT_CALLEES");
        if (!on || !function) return;
        FunctionProto* const self = const_cast<FunctionProto*>(&f);
        std::lock_guard<std::mutex> hold(bodyLock);
        for (const auto& [i, call] : calls) {
            auto* const p = const_cast<FunctionProto*>(static_cast<const FunctionProto*>(call->proto));
            if (p == nullptr || p == self ||
                (call->code != nullptr && std::atomic_ref<void*>(*const_cast<void**>(call->code)).load(std::memory_order_acquire) != nullptr))
                continue;
            if (std::find(p->nativeBodyWaiters.begin(), p->nativeBodyWaiters.end(), self) == p->nativeBodyWaiters.end()) p->nativeBodyWaiters.push_back(self);
        }
    }
    // The instructions run only where a small method's object is of another class: from where a
    // JUMP_IF_NOT_CLASS jumps to, the call made as before, up to where the JUMP over them (the end
    // of the body put in place, just before) goes (ModuleCompiler::compileGuardedCall).
    std::vector<bool> behindClassChecks() const {
        std::vector<bool> out(ins.size(), false);
        auto targetOf = [&](size_t k) -> int {
            const Ins& x = ins[k];
            const int t = targetOperand(x.op);
            if (t <= 0) return -1;
            auto to = index.find(static_cast<uint32_t>(i32(x, t - 1)));
            return to == index.end() ? -1 : to->second;
        };
        for (size_t k = 0; k < ins.size(); k++) {
            // So too where a function is not the one a name held (2026-12-04, Snippy's direct calls: `g_f === k1 ?
            // f1_f(a, b) : pyCall2(pyG(g_f, "f"), a, b)`, whose calls on the other way weighed as the loop's own
            // left its loop to the VM), from where the jump on `===`'s answer goes.
            if (ins[k].op == Op::RJumpIfFalse && k > 0 && ins[k - 1].op == Op::Identical) {
                auto to = index.find(static_cast<uint32_t>(i32(ins[k], 2)));
                const int slow = to == index.end() ? -1 : to->second;
                if (slow <= static_cast<int>(k) + 1 || ins[static_cast<size_t>(slow) - 1].op != Op::Jump) continue;
                const int end = targetOf(static_cast<size_t>(slow) - 1);
                for (int i = slow; i < end; i++) out[static_cast<size_t>(i)] = true;
                continue;
            }
            if (ins[k].op != Op::JumpIfNotClass) continue;
            const int slow = targetOf(k);
            if (slow <= static_cast<int>(k) + 1 || ins[static_cast<size_t>(slow) - 1].op != Op::Jump) continue;
            const int end = targetOf(static_cast<size_t>(slow) - 1);
            for (int i = slow; i < end; i++) out[static_cast<size_t>(i)] = true;
        }
        return out;
    }
    // Whether every step the region may run writes nothing but the frame's slots, the region's
    // context and registers (WW_SSA=compare runs such a region by both tiers from the same frame):
    // arithmetic, comparisons and jumps, slots and cells loaded and stored, lists, fields and
    // globals read. A step not named here (a list set, a field set, an iterator moved on, a box
    // made, a loop template, a call of C++ that may do more) makes it not one.
    bool frameOnly() const {
        static const std::set<std::string> reads = {
            "setik", "deci", "movi", "addwi", "addwik", "addi", "subi", "muli", "addik", "addikr", "subik", "subikr", "mulik", "mulikr", "inci", "divi", "modi",
            "divik", "modik", "andi", "ori", "xori", "waddi", "wsubi", "wmuli", "shli", "shri", "ushri", "negi", "mini", "maxi", "andik", "orik", "xorik",
            "waddik", "wsubik", "wmulik", "shlik", "shrik", "ushrik", "ushr32", "chkdivi", "chkshift", "chkbyte", "absi", "rcntae", "rcntai", "rcntde", "rcntdi",
            "jgeii", "jneii", "jnltii", "jnleii", "jngtii", "jngeii", "jneqii", "jeqii", "jnltik", "jnleik", "jngtik", "jngeik", "jneqik", "jeqik",
            "loopltii", "loopleii", "loopgtii", "loopgeii", "loopeqii", "loopneii", "loopltik", "loopleik", "loopgtik", "loopgeik", "loopeqik", "loopneik",
            "ltii", "leii", "gtii", "geii", "eqii", "ltik", "leik", "gtik", "geik", "eqik", "jfalse", "jtrue", "notflag", "noflag", "isnull", "cmpstr", "eqv", "cmpstrk", "eqchk", "eqchs", "loadflag",
            "loadi", "storei", "storeby", "storeb", "nullslot", "poisonslot", "copyslot", "chki", "chkf", "chkint", "chkbyk", "chklist", "fitot", "sumlist", "homesi", "homeli",
            "jump", "safepoint", "loopback", "ret", "addf", "subf", "mulf", "divf", "addfk", "subfk", "mulfk", "divfk", "addfkr", "subfkr", "mulfkr", "divfkr",
            "modf", "modfk", "modfkr", "movf", "negf", "absf", "sqrtf", "minf", "maxf", "setfk", "cvtif", "cvtfi", "floori", "ceili", "roundi", "ltff", "leff", "gtff", "geff", "eqff",
            "ltfk", "lefk", "gtfk", "gefk", "eqfk", "jnltff", "jnleff", "jngtff", "jngeff", "jneqff", "jnltfk", "jnlefk", "jngtfk", "jngefk", "jneqfk", "jgtfk",
            "jlefk", "loadf", "storef", "homesf", "homelf", "ctxsf", "ctxlf", "ctxsi", "ctxli", "numf", "hidxf", "hidxfk", "hidxw", "hidxwk", "hidxbool",
            "hidxn16s", "hidxn16u", "hidxn32s", "hidxn32u", "hidxnk16s", "hidxnk16u", "hidxnk32s", "hidxnk32u", "hidxn32f", "hidxnk32f", "ctxk", "storew", "idxf", "idxfk", "idxw",
            "idxwk", "sizew", "getpi", "getpf", "notnull", "getg", "clsflag", "hgetpi", "hgetpf", "lookw", "lookf", "lookv", "hidxv", "hidxpb", "hidxpi", "hidxpf", "hidxps",
            "hidxp2i", "hidxp2w", "hidxp2h", "setnull", "settrue", "setfalse", "setch", "setraw"};
        auto pure = [&](const LOp& l) { return reads.count(l.stem) != 0; };
        if (!calls.empty()) return false;  // (a call the SSA tier makes itself runs another function: part 6)
        for (const LOp& l : prologue)
            if (!pure(l)) return false;
        for (const LOp& l : headOps)
            if (!pure(l)) return false;
        for (size_t i = 0; i < ins.size(); i++) {
            if (!in[i].known) continue;
            for (const LOp& l : results[i].ops)
                if (!pure(l)) return false;
            for (const ExitPoint& e : results[i].exits)
                for (const LOp& l : e.stores)
                    if (!pure(l)) return false;
        }
        return true;
    }

    // ---- The region as the SSA tier takes it (emitter plan part S, ssa.h) ----

    // The step a way in checks a slot with before it loads `reg` from it ("" none), as loads()
    // below; "?" where the slot is of two kinds there (the first tier refuses such a region). The
    // VM's way in (`fromVm`), or the region's own way back in, its stores just made.
    static std::string loadCheck(const State& st, const Reg& reg, bool fromVm) {
        const K k = st.kind(reg.slot);
        const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
        if (w == 0 || (!fromVm && !(k.bits & kEntry))) return "";
        const char* check = reg.cls == CF ? (w == kFloat ? "chkf" : nullptr)
                            : w == kInt   ? "chkint"
                            : w == kByte  ? "chkbyk"
                            : (w & ~kWholes) == 0 ? "chki"
                                                  : nullptr;
        return check != nullptr ? check : (k.bits & kEntry) ? "?" : "";
    }
    static ssa::Reg ssaReg(const Reg& r) { return ssa::Reg{r.slot, static_cast<uint8_t>(r.cls == CF ? ssa::Float : ssa::Int)}; }
    static ssa::Step ssaStep(const LOp& l) {
        ssa::Step s;
        s.stem = l.stem;
        for (const Reg& r : l.named) s.named.push_back(ssaReg(r));
        for (const Reg& r : l.uses) s.uses.push_back(ssaReg(r));
        for (const Reg& r : l.defs) s.defs.push_back(ssaReg(r));
        s.ki = l.ki;
        s.kf = l.kf;
        s.slot = l.slot;
        s.slot2 = l.slot2;
        s.ret = l.ret;
        s.jumpTo = l.jumpTo;
        s.jumpExit = l.jumpExit;
        s.exit = l.exit;
        s.pastTest = l.pastTest;
        return s;
    }
    // The region with its steps final, before its registers are given (makeRegionsTimed).
    // Whether way out `e` of a whole function's region is a return the VM's quick RETURN could make
    // (emitter plan part 6): at its RETURN, its result on top; or at the CHECK_RETURN before one,
    // the result of a kind the check takes as the region knows it, so that the check changes
    // nothing. A call from native code takes it as the callee's return.
    bool returnsHere(const ExitPoint& e) const {
        if (!function || e.state.top < 1) return false;
        auto at = index.find(e.at);
        if (at == index.end()) return false;
        const Ins& x = ins[static_cast<size_t>(at->second)];
        if (x.op == Op::Return) return true;
        // (An initializer's RETURN_INIT, 0.9.50277: its object on top; the one call from native code that makes it, CallInfo::makes,
        // leaves the object no longer being made as RETURN_INIT would, and none of its class needs required fields checked.
        // WW_INIT_RETURN_VM=1: the VM's, as before.)
        static const bool initReturnVm = std::getenv("WW_INIT_RETURN_VM") != nullptr;
        if (x.op == Op::ReturnInit) return !initReturnVm;
        if (x.op != Op::CheckReturn) return false;
        const uint16_t bits = e.state.kind(e.state.top - 1).bits;
        const uint8_t type = u8(x, 0);
        return (type == kTypeInt && bits == kInt) || (type == kTypeFloat && bits == kFloat) || (type == kTypeBool && bits == kBool);
    }
    // WW_TRACE_PLAN=Class.method:at (2026-12-06): what becomes of the call planned at that place, each time it is decided and
    // as the SSA tier is given the region (toww's runFast, its executeOp call planned and never made).
    bool tracedPlace(int i) const {
        static const std::string asked = std::getenv("WW_TRACE_PLAN") == nullptr ? "" : std::getenv("WW_TRACE_PLAN");
        return !asked.empty() && i >= 0 && static_cast<size_t>(i) < ins.size() && asked == f.name + ":" + std::to_string(ins[static_cast<size_t>(i)].at);
    }
    ssa::Region forSsa() const {
        ssa::Region out;
        for (size_t k = 0; k < ins.size(); k++)
            if (tracedPlace(static_cast<int>(k)))
                std::fprintf(stderr, "plan %s %u: given to the SSA tier, planned %d, island %d, ways out %zu, next known %d, counting %d, function %d\n", f.name.c_str(),
                             ins[k].at, static_cast<int>(calls.count(static_cast<int>(k))), results[k].island ? 1 : 0, results[k].exits.size(),
                             k + 1 < ins.size() && in[k + 1].known ? 1 : 0, counting ? 1 : 0, function ? 1 : 0);
        out.name = f.name + "@" + std::to_string(ins.empty() ? 0 : ins[0].at);
        out.contextSlot = f.nativeContextSlot > 0 ? f.nativeContextSlot : -1;
        std::set<int> ways(entries.begin(), entries.end());
        ways.insert(0);
        for (size_t i = 0; i < ins.size(); i++) {
            ssa::Instruction x;
            x.at = ins[i].at;
            x.known = in[i].known;
            out.perRound.push_back(perRound(i));
            if (x.known) {
                const Result& res = results[i];
                for (const LOp& l : res.ops) x.steps.push_back(ssaStep(l));
                for (const ExitPoint& e : res.exits) {
                    ssa::Exit ex;
                    ex.at = e.at;
                    ex.top = e.state.top;
                    ex.miss = e.miss;
                    ex.classMiss = e.miss && e.remakes;
                    ex.toEntry = e.toEntry;
                    ex.returns = !e.miss && e.toEntry < 0 && returnsHere(e);
                    for (const LOp& l : e.stores) ex.stores.push_back(ssaStep(l));
                    if (e.toEntry >= 0) ways.insert(e.toEntry);
                    x.exits.push_back(std::move(ex));
                }
                x.fallsThrough = res.fallsThrough;
                x.fallExit = res.fallExit;
                // (WW_TRACE_CALLS: a call planned but not made here, and why, 2026-12-06: toww's runFast, its executeOp call.)
                if (auto call = calls.find(static_cast<int>(i));
                    call != calls.end() && !(res.island && !res.exits.empty() && i + 1 < ins.size() && in[i + 1].known)) {
                    static const bool tracePlanned = std::getenv("WW_TRACE_CALLS") != nullptr;
                    if (tracePlanned)
                        std::fprintf(stderr, "planned call not made at %s %u: island %d, ways out %zu, the next instruction %s\n", f.name.c_str(), ins[i].at,
                                     res.island ? 1 : 0, res.exits.size(), i + 1 >= ins.size() ? "none" : in[i + 1].known ? "known" : "not known");
                }
                if (auto call = calls.find(static_cast<int>(i)); call != calls.end() && res.island && !res.exits.empty() && i + 1 < ins.size() &&
                    in[i + 1].known) {
                    x.call = call->second;
                    x.resumeIns = static_cast<int>(i) + 1;
                    ways.insert(x.resumeIns);
                    if (auto chain = chains.find(static_cast<int>(i)); chain != chains.end())
                        for (const native::CallInfo* more : chain->second) x.more.emplace_back(more, -1);
                }
            }
            out.ins.push_back(std::move(x));
        }
        for (const LOp& l : prologue) out.prologue.push_back(ssaStep(l));
        out.relookAtWays = relookAtWays;
        for (const LOp& l : headOps) out.headOps.push_back(ssaStep(l));
        for (int e : ways) {
            if (e < 0 || static_cast<size_t>(e) >= ins.size()) continue;
            ssa::Entry en;
            en.ins = e;
            en.at = ins[static_cast<size_t>(e)].at;
            en.top = in[static_cast<size_t>(e)].top;
            if (in[static_cast<size_t>(e)].known)
                for (const Reg& reg : liveAt(e))
                    en.loads.push_back(ssa::Load{ssaReg(reg), loadCheck(in[static_cast<size_t>(e)], reg, true), loadCheck(in[static_cast<size_t>(e)], reg, false)});
            en.way = e == 0 || entries.count(e) > 0;
            out.entries.push_back(std::move(en));
        }
        out.intRegisters = kIntRegisters;
        out.floatRegisters = kFloatRegisters;
        out.flagRegister = kFlagRegister;
        out.flagSlot = kFlagSlot;
        // The callees' bodies put in place (emitter plan part 7): each joined after the caller's
        // instructions, its own registers numbered from its own place below the caller's.
        int own = 0;
        const size_t callers = out.ins.size();
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        static const bool flowing = [] {
            const char* asked = std::getenv("WW_INLINE_FLOW");
            return asked == nullptr || std::string(asked) != "0";
        }();
        for (size_t i = 0; i < callers; i++) {
            if (out.ins[i].call == nullptr || out.ins[i].resumeIns < 0) continue;
            // (Each call of the chain in turn, the first's then the others': 7.3.)
            std::vector<const void*> chain{out.ins[i].call};
            for (const auto& more : out.ins[i].more) chain.push_back(more.first);
            // As the caller's code itself (7.2), where every call of the chain has a body that may be so; else
            // each body gone into from the call's way out, after it has written the caller's frame back.
            bool flow = flowing && !out.ins[i].exits.empty();
            for (const void* call : chain) {
                auto body = bodies.find(static_cast<const native::CallInfo*>(call));
                const bool can = flow && body != bodies.end() && ssa::canFlow(out, static_cast<int>(i), *body->second, call);
                if (flow && !can && traceCalls)
                    std::fprintf(stderr, "body not as its code at %s %u: %s\n", f.name.c_str(), ins[i].at, body == bodies.end() ? "a class with no body" : ssa::flowRefused.c_str());
                flow = can;
            }
            const ssa::Exit written = out.ins[i].exits.empty() ? ssa::Exit{} : out.ins[i].exits[0];
            std::vector<int> starts(chain.size(), -1);
            std::vector<ssa::Step> argChecks;
            for (size_t k = 0; k < chain.size(); k++) {
                const void* const call = chain[k];
                auto body = bodies.find(static_cast<const native::CallInfo*>(call));
                if (body == bodies.end()) continue;
                const native::CallInfo& c = *static_cast<const native::CallInfo*>(call);
                std::string why;
                // (Ten million apart, past the first tier's own, which reach -1000000 less as many as it renamed: a
                // body's -2 made -1000002 was the caller's own value, 2026-11-29, tools/fuzz/fuzz.ww --methods.)
                own -= 10000000;
                int at = -1;
                const bool put = ssa::putInPlace(out, static_cast<int>(i), out.ins[i].resumeIns, *body->second, c.calleeAt, c.s, c.a, call, own, at, why,
                                                 flow ? &written : nullptr, &argChecks);
                if (put) starts[k] = at;
                if (put && k == 0 && !flow) out.ins[i].inlineIns = at;
                if (put && k > 0 && !flow) out.ins[i].more[k - 1].second = at;
                if (traceCalls)
                    std::fprintf(stderr, "body %s at %s %u (%s)%s%s%s\n", put ? "put in place" : "not put in place", f.name.c_str(), ins[i].at,
                                 c.cls != nullptr ? static_cast<const ObjClass*>(c.cls)->name->utf8().c_str() : "function", put && flow ? ", as its code" : "",
                                 put ? "" : ": ", why.c_str());
            }
            if (!flow) continue;
            // The call made into steps of the caller's own: room for a callee's VM frame (else the VM's call by its
            // way out), then each class's check in turn, on into its body; another class still, a miss.
            int64_t room = 0;
            for (const void* call : chain) {
                const native::CallInfo& c = *static_cast<const native::CallInfo*>(call);
                room = std::max(room, c.calleeAt + c.calleeEnd);
            }
            ssa::Exit missed = written;
            missed.miss = true;
            missed.classMiss = true;
            const int checks = static_cast<int>(out.ins.size());  // (the second class's check on, an instruction each)
            const bool methods = std::all_of(chain.begin(), chain.end(), [](const void* call) { return static_cast<const native::CallInfo*>(call)->cls != nullptr; });
            // (A method of a value type's, 0.9.50277: its receiver a value where it is kept, no instance; checked by jnval alone.)
            const bool values = std::any_of(chain.begin(), chain.end(), [](const void* call) { return static_cast<const native::CallInfo*>(call)->valueClass; });
            std::vector<ssa::Instruction> more;
            for (size_t k = 0; k < chain.size(); k++) {
                ssa::Instruction made;
                ssa::Instruction& x = k == 0 ? out.ins[i] : made;
                if (k == 0) {
                    // What the call's way out writes back, written here first: the code after the call reads the
                    // frame as the VM's call would have left it, written back (a copy made in fact only there, a
                    // number loaded afresh where it is read; 2026-11-29, tools/fuzz/fuzz.ww --methods: `c` pushed
                    // for `c.n = h0(h0(..), ..)` never made, and c.n set on an int).
                    x.steps = written.stores;
                    ssa::Step inRoom;
                    inRoom.stem = "inroom";
                    inRoom.slot = room;
                    inRoom.exit = 0;
                    x.steps.push_back(inRoom);
                    // (The arguments the bodies load from the caller's slots, checked as their ways in would: else the VM's call.)
                    for (ssa::Step check : argChecks) {
                        check.exit = 0;
                        x.steps.push_back(check);
                    }
                    // (A method's: its receiver an object of a class this core may use, checked once; each class's
                    // check then compares its class alone.)
                    if (methods && !values) {
                        x.exits.push_back(missed);
                        ssa::Step instance;
                        instance.stem = "jninst";
                        instance.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(chain[0]));
                        instance.jumpExit = static_cast<int>(x.exits.size()) - 1;
                        x.steps.push_back(instance);
                    }
                } else {
                    x.at = out.ins[i].at;
                    x.known = true;
                }
                ssa::Step seen;
                seen.stem = static_cast<const native::CallInfo*>(chain[k])->valueClass ? "jnval" : "jnseen";
                seen.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(chain[k]));
                seen.slot2 = methods && !values ? 1 : 0;
                if (k + 1 < chain.size()) {
                    seen.jumpTo = checks + static_cast<int>(k);
                } else {
                    x.exits.push_back(missed);
                    seen.jumpExit = static_cast<int>(x.exits.size()) - 1;
                }
                x.steps.push_back(seen);
                ssa::Step on;
                on.stem = "jump";
                on.jumpTo = starts[k];
                x.steps.push_back(on);
                x.fallsThrough = false;
                if (k > 0) more.push_back(std::move(made));
            }
            out.ins[i].call = nullptr;
            out.ins[i].inlineIns = -1;
            out.ins[i].more.clear();
            for (ssa::Instruction& x : more) {
                out.ins.push_back(std::move(x));
                out.perRound.push_back(-1);
            }
        }
        ssa::keepInRegisters(out);  // (objects that never leave: part 8)
        ssa::cleanUp(out);  // (what one before answers: part 9.2)
        ssa::leaveNowAndThen(out);
        static const char* const describing = std::getenv("WW_DUMP_DESCRIPTION");
        if (describing != nullptr && (f.name == describing || std::strcmp(describing, "*") == 0)) std::fprintf(stderr, "%s", ssa::describe(out).c_str());
        return out;
    }

    // Whether what is two before the call at `i` is for the call just before it, which makes one of its arguments (a WITH_PLACE, a
    // WITH_TYPES of a constructor's), not this call's (0.9.50277: owned_calls's `k.keep(Box(i, i + 1))`, WITH_PLACE for the Box's R_CALL,
    // every keep the VM's). WW_PREFIX_OF_ARGUMENT_VM=1: taken as this call's, as before.
    bool prefixOfArgument(int i) const {
        static const bool vm = std::getenv("WW_PREFIX_OF_ARGUMENT_VM") != nullptr;
        return !vm && i >= 1 && isCall(ins[static_cast<size_t>(i) - 1].op);
    }
    static bool isCall(Op op) {
        switch (op) {
            case Op::Call:
            case Op::CallNamed:
            case Op::CallOn:
            case Op::CallSpread:
            case Op::Invoke:
            case Op::InvokeImplicit:
            case Op::InvokeOwn:
            case Op::InvokeOwnTrailing:
            case Op::InvokeTrailing:
            case Op::RCall:
            case Op::RInvoke:
            case Op::SuperInvoke:
            case Op::SuperInvokeTrailing: return true;
            default: return false;
        }
    }
};

// ---- Making the machine code ----

// What a way in loads: each register it reads before writing, from its slot. Where the region
// takes a slot to hold what it made there (an int, a float, a byte), the slot is checked to hold
// that first, and the region leaves at once where it does not (to `leave`): what it made may rest
// on a guess, which says nothing of what it is entered with. Also where the region alone made it
// so (2026-11-28, found by tools/fuzz/fuzz.ww): the VM takes a way in wherever it comes to it, not
// only from the island before it; where the region left at a guess that missed, the VM went its
// own way (an int divided where the region had divided floats) and may come to the way in with
// another kind in the slot.
void loads(Assembler& a, const Region& r, int entry, std::vector<std::string>* names, int leave, bool fromVm = true) {
    const State& st = r.in[static_cast<size_t>(entry)];
    for (const Reg& reg : r.liveAt(entry)) {
        const K k = st.kind(reg.slot);
        const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
        if (w == 0) continue;
        const char* check = reg.cls == CF ? (w == kFloat ? "chkf" : nullptr)
                            : w == kInt   ? "chkint"
                            : w == kByte  ? "chkbyk"
                            : (w & ~kWholes) == 0 ? "chki"
                                                  : nullptr;
        if (!(k.bits & kEntry) && (check == nullptr || !fromVm)) continue;  // (two kinds the region made, or its own way back in: unchecked)
        if (check == nullptr) throw std::runtime_error("a slot of two kinds at a way in: slot " + std::to_string(reg.slot) + " kinds " + std::to_string(k.bits));
        if (names != nullptr) names->push_back(check);
        Step& c = a.add(check);
        c.slot = reg.slot;
        c.exit = leave;
    }
    // A slot the region reads as a number from memory (its value kept in its slot, or on the side
    // of a split that keeps it there), as entered with a kind: checked here as a live register is,
    // its reads loading it unchecked (2026-11-29, found by tools/fuzz/fuzz.ww --calls: a kind
    // guessed where the VM comes back in after a call, a list's slot copied as an int).
    std::set<int> seen;
    for (const Reg& reg : r.liveAt(entry)) seen.insert(reg.slot);
    for (const Result& res : r.results)
        for (const LOp& l : res.ops) {
            if ((l.stem != "loadi" && l.stem != "loadf") || l.slot < 0 || l.slot >= st.top || !seen.insert(l.slot).second) continue;
            const K k = st.kind(l.slot);
            const uint16_t w = static_cast<uint16_t>(k.bits & ~kEntry);
            if (w == 0 || !(k.bits & kEntry)) continue;
            // (A slot kept in memory, entered with whatever the VM left there (2026-12-03: an int after a
            // call's island, its kind given only by the typed instruction reading it): checked for that.)
            const char* check = l.stem == "loadf" ? (w == kFloat || w == kMem ? "chkf" : nullptr)
                                : w == kMem     ? "chki"
                                : w == kInt     ? "chkint"
                                : w == kByte    ? "chkbyk"
                                : (w & ~kWholes) == 0 ? "chki"
                                                      : nullptr;
            if (check == nullptr) throw std::runtime_error("a slot of two kinds at a way in: slot " + std::to_string(l.slot) + " kinds " + std::to_string(k.bits) + " loaded at " + std::to_string(r.ins[static_cast<size_t>(&res - r.results.data())].at));
            if (names != nullptr) names->push_back(check);
            Step& c = a.add(check);
            c.slot = l.slot;
            c.exit = leave;
        }
    for (const Reg& reg : r.liveAt(entry)) {
        const int k = r.regs.at(reg);
        const std::string n = (reg.cls == CI ? "loadi_" : "loadf_") + std::to_string(k);
        if (names != nullptr) names->push_back(n);
        a.add(n).slot = reg.slot;
    }
}

// ---- A profile of the steps native code runs (WW_PROFILE_NATIVE, 2026-11-15) ----

// With WW_PROFILE_NATIVE set (to a function's name, or to anything else for every function),
// each step of a region is counted as it runs (a `count` step before it), and as the program
// ends the regions are told on stderr by how many steps each ran: what each spent most steps on,
// how many of those were values kept in memory loaded and stored (what registers too few cost),
// and its busiest steps in the order they come. What native code's choices are measured by.
struct StepProfile {
    std::string where;                // the function, and where its region starts
    std::vector<std::string> stems;   // each step's name
    std::vector<int> instruction;     // the instruction it does (-1: a way in or out)
    std::deque<uint64_t> counts;      // how often each ran (a deque: each count stays where it is)
};
std::mutex profileLock;
std::deque<StepProfile>* stepProfiles = nullptr;
std::string millions(uint64_t n) {
    char text[32];
    if (n >= 1000000) std::snprintf(text, sizeof text, "%.1f M", static_cast<double>(n) / 1e6);
    else if (n >= 1000) std::snprintf(text, sizeof text, "%.1f k", static_cast<double>(n) / 1e3);
    else std::snprintf(text, sizeof text, "%llu", static_cast<unsigned long long>(n));
    return text;
}
void reportStepProfiles() {
    std::lock_guard<std::mutex> hold(profileLock);
    if (stepProfiles == nullptr) return;
    std::vector<std::pair<uint64_t, const StepProfile*>> made;
    uint64_t all = 0;
    for (const StepProfile& p : *stepProfiles) {
        uint64_t total = 0;
        for (uint64_t c : p.counts) total += c;
        if (total > 0) made.emplace_back(total, &p), all += total;
    }
    std::sort(made.begin(), made.end(), [](const auto& x, const auto& y) { return x.first > y.first; });
    std::fprintf(stderr, "native profile: %s steps run in %zu regions\n", millions(all).c_str(), made.size());
    // A step's kind: its name without the registers it was made for (hidxpb_2_0: hidxpb).
    auto kindOf = [](const std::string& stem) {
        size_t cut = stem.size();
        for (size_t k = 1; k + 1 < stem.size(); k++)
            if (stem[k] == '_' && stem[k + 1] >= '0' && stem[k + 1] <= '9') {
                cut = k;
                break;
            }
        return stem.substr(0, cut);
    };
    auto memory = [](const std::string& kind) {
        return kind == "loadi" || kind == "loadf" || kind == "storei" || kind == "storef" || kind == "storeby" || kind == "homeli" || kind == "homelf" ||
               kind == "homesi" || kind == "homesf";
    };
    for (size_t m = 0; m < made.size() && m < 12; m++) {
        const auto& [total, p] = made[m];
        if (m > 0 && total * 100 < all) break;  // a region of under 1% of all
        std::map<std::string, uint64_t> kinds;
        uint64_t inMemory = 0;
        for (size_t s = 0; s < p->stems.size(); s++) {
            const std::string kind = kindOf(p->stems[s]);
            kinds[kind] += p->counts[s];
            if (memory(kind)) inMemory += p->counts[s];
        }
        std::fprintf(stderr, "== %s: %s steps (%.1f%%), %s of them values kept in memory loaded or stored\n", p->where.c_str(), millions(total).c_str(),
                     100.0 * static_cast<double>(total) / static_cast<double>(all), millions(inMemory).c_str());
        std::vector<std::pair<uint64_t, std::string>> byKind;
        for (const auto& [kind, n] : kinds) byKind.emplace_back(n, kind);
        std::sort(byKind.rbegin(), byKind.rend());
        std::string line = "   by kind:";
        for (size_t k = 0; k < byKind.size() && k < 14 && byKind[k].first > 0; k++) line += " " + byKind[k].second + " " + millions(byKind[k].first) + ",";
        line.pop_back();
        std::fprintf(stderr, "%s\n", line.c_str());
        // The busiest steps (each run at least a tenth as often as the busiest; WW_PROFILE_SHARE=n,
        // an n-th), in their order.
        static const uint64_t share = std::getenv("WW_PROFILE_SHARE") != nullptr ? std::max(1, std::atoi(std::getenv("WW_PROFILE_SHARE"))) : 10;
        uint64_t top = 0;
        for (uint64_t c : p->counts) top = std::max(top, c);
        line = "   in order:";
        for (size_t s = 0; s < p->stems.size(); s++)
            if (p->counts[s] > 0 && p->counts[s] * share >= top)
                line += " " + p->stems[s] + (p->instruction[s] >= 0 ? "@" + std::to_string(p->instruction[s]) : "") + " " + millions(p->counts[s]) + ",";
        line.pop_back();
        std::fprintf(stderr, "%s\n", line.c_str());
    }
}
StepProfile* newStepProfile(const Region& r) {
    static const char* const asked = std::getenv("WW_PROFILE_NATIVE");
    if (asked == nullptr || (std::strcmp(asked, r.f.name.c_str()) != 0 && std::strcmp(asked, "1") != 0 && std::strcmp(asked, "*") != 0)) return nullptr;
    std::lock_guard<std::mutex> hold(profileLock);
    if (stepProfiles == nullptr) {
        stepProfiles = new std::deque<StepProfile>();  // never freed: read as the program ends
        std::atexit(reportStepProfiles);
    }
    stepProfiles->emplace_back();
    stepProfiles->back().where = r.f.name + ", its loop at " + std::to_string(r.ins[0].at);
    return &stepProfiles->back();
}

// The region's code, and each way in: (the instruction, its address in the code).
std::vector<std::pair<uint32_t, void*>> make(Region& r, std::vector<std::string>* names) {
    Assembler a;
    // Where the VM keeps the region's context as it runs (none: the region refused as it is finished).
    a.contextSlot = r.f.nativeContextSlot > 0 ? r.f.nativeContextSlot : -1;
    // Its name (the listing's, and the profilers'): the function, and the instruction it starts at.
    a.name = r.f.name + "@" + std::to_string(r.ins[0].at);
    std::vector<int> labels(r.ins.size());
    for (int& l : labels) l = a.label();
    // With a profile, each step counted as it runs (a `count` step before it).
    StepProfile* const profile = newStepProfile(r);
    int doing = -1;  // the instruction the steps added are for (-1: a way in or out)
    auto add = [&](const std::string& n) -> Step& {
        if (profile != nullptr) {
            profile->counts.push_back(0);
            profile->stems.push_back(n);
            profile->instruction.push_back(doing);
            a.add("count").ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(&profile->counts.back()));
            if (names != nullptr) names->push_back("count");
        }
        if (names != nullptr) names->push_back(n);
        return a.add(n);
    };
    struct Out {
        int label;
        const ExitPoint* exit;
    };
    std::vector<Out> outs;
    // A region made first counts (registers-plan.html part B): each instruction as it starts,
    // and its times round at each loop's end (loopbackc), into counts kept with its code.
    if (r.counting) {
        r.counts = new RegionCounts();  // kept as the region's code is, for as long as the program runs
        for (const Ins& x : r.ins) r.counts->at.push_back(x.at);
        r.counts->runs = std::make_unique<uint64_t[]>(r.ins.size() + 2);  // (+ the times round, and loopbackc's word)
        r.counts->rounds = r.headOps.empty() || std::any_of(r.headOps.begin(), r.headOps.end(), [](const LOp& l) { return l.stem == "cntadd"; });
    }
    // Leaving at a way in, before anything is done: back to the VM at that instruction.
    std::map<int, int> leaving;
    auto leaveAt = [&](int e) {
        auto found = leaving.find(e);
        if (found != leaving.end()) return found->second;
        return leaving[e] = a.label();
    };
    const int start = a.label();
    a.at(start);
    for (const LOp& l : r.prologue) {
        Step& st = add(l.stem);
        st.slot = l.slot;
        st.ki = l.ki;
        st.slot2 = l.slot2;
        st.ret = l.ret;  // (a field's name: lookp in an object of another layout, fieldAt)
    }
    loads(a, r, 0, names, leaveAt(0));
    for (const LOp& l : r.headOps) {
        if ((l.stem == "movi" || l.stem == "movf") && l.named.size() == 2 && r.regs.at(l.named[0]) == r.regs.at(l.named[1])) continue;
        if (l.stem == "cntadd" && r.counts == nullptr) continue;
        Step& st = add(r.name(l));
        st.ki = l.stem == "cntadd" ? static_cast<int64_t>(reinterpret_cast<intptr_t>(&r.counts->runs[r.ins.size()])) : l.ki;
        st.kf = l.kf;
        st.slot = l.slot;
        st.slot2 = l.slot2;  // (ctxslot's slot: a loop template's word read from a slot)
    }
    // Each loop head a loop step goes back past the test of (Region::rotateLoops): a label after it.
    std::map<int, int> pastTests;
    for (size_t i = 0; i < r.ins.size(); i++)
        if (r.in[i].known)
            for (const LOp& l : r.results[i].ops)
                if (l.pastTest && !pastTests.count(l.jumpTo)) pastTests[l.jumpTo] = a.label();
    for (size_t i = 0; i < r.ins.size(); i++) {
        a.at(labels[i]);
        if (!r.in[i].known) continue;
        doing = static_cast<int>(i);
        if (r.counts != nullptr) {
            a.add("count").ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(&r.counts->runs[i]));
            if (names != nullptr) names->push_back("count");
        }
        const Result& res = r.results[i];
        std::vector<int> exitLabels;
        for (size_t e = 0; e < res.exits.size(); e++) {
            exitLabels.push_back(a.label());
            if (static_cast<int>(e) != res.fallExit) outs.push_back(Out{exitLabels.back(), &res.exits[e]});
        }
        for (size_t k = 0; k < res.ops.size(); k++) {
            const LOp& l = res.ops[k];
            // Past a loop's head's test, where its end goes back to (Region::rotateLoops).
            if (k == 1 && pastTests.count(static_cast<int>(i))) a.at(pastTests.at(static_cast<int>(i)));
            // A move to the register it is in: nothing.
            if ((l.stem == "movi" || l.stem == "movf") && l.named.size() == 2 && r.regs.at(l.named[0]) == r.regs.at(l.named[1])) continue;
            // (The region's own loop's end, back to its first instruction: loopbackc; an inner one's, loopbackn.)
            const bool countsRounds = r.counts != nullptr && l.stem == "loopback";
            Step& st = add(countsRounds ? std::string(l.jumpTo == 0 ? "loopbackc" : "loopbackn") : r.name(l));
            st.ki = countsRounds ? static_cast<int64_t>(reinterpret_cast<intptr_t>(&r.counts->runs[r.ins.size()])) : l.ki;
            st.kf = l.kf;
            st.slot = l.slot;
            st.slot2 = l.slot2;
            st.ret = l.ret;
            // (A dump shows the slot each value kept in memory is loaded from and stored to.)
            if (names != nullptr && (l.stem == "loadi" || l.stem == "storei" || l.stem == "loadf" || l.stem == "storef")) names->back() += "@" + std::to_string(l.slot);
            if (l.jumpTo >= 0) st.jump = l.pastTest ? pastTests.at(l.jumpTo) : labels[static_cast<size_t>(l.jumpTo)];
            if (l.jumpExit >= 0) st.jump = exitLabels[static_cast<size_t>(l.jumpExit)];
            if (l.exit >= 0) st.exit = exitLabels[static_cast<size_t>(l.exit)];
        }
        if (res.ops.size() == 1 && pastTests.count(static_cast<int>(i))) a.at(pastTests.at(static_cast<int>(i)));
        // Going on to an instruction the VM comes back in at: written back and loaded, here.
        if (res.fallExit >= 0) {
            const ExitPoint& e = res.exits[static_cast<size_t>(res.fallExit)];
            for (const LOp& l : e.stores) {
                Step& st = add(r.name(l));
                st.slot = l.slot;
                st.slot2 = l.slot2;
            }
            loads(a, r, e.toEntry, names, leaveAt(e.toEntry), false);
        }
    }
    doing = -1;
    // The ways out: what the region wrote that the VM may read written back, then where the VM
    // goes on and the stack's top there; or, to an instruction the VM comes back in at, what it
    // loads, and on to it.
    for (const Out& o : outs) {
        a.at(o.label);
        for (const LOp& l : o.exit->stores) {
            Step& st = add(r.name(l));
            // (A dump shows each store's slot, and where the VM goes on: the instruction and the top.)
            if (names != nullptr) names->back() += "@" + std::to_string(l.slot) + (l.slot2 ? ":" + std::to_string(l.slot2) : std::string());
            st.slot = l.slot;
            st.slot2 = l.slot2;
        }
        if (o.exit->toEntry >= 0) {
            loads(a, r, o.exit->toEntry, names, leaveAt(o.exit->toEntry), false);
            add("jump").jump = labels[static_cast<size_t>(o.exit->toEntry)];
        } else {
            if (names != nullptr) names->push_back("[to " + std::to_string(o.exit->at) + " top " + std::to_string(o.exit->state.top) + "]");
            add("ret").ret = static_cast<int64_t>(o.exit->at) | (static_cast<int64_t>(o.exit->state.top) << 32) |
                             (o.exit->miss ? (int64_t{1} << 48) : 0) | (o.exit->miss && o.exit->remakes ? (int64_t{1} << native::kOutClassMiss) : 0);
        }
    }
    // The other ways in: what each reads loaded, then on to its instruction.
    std::vector<std::pair<int, int>> ways;
    for (int e : r.entries) {
        if (e == 0) continue;
        const int label = a.label();
        a.at(label);
        // After the VM's work, the lists and fields looked at once looked at again.
        if (r.relookAtWays)
            for (const LOp& l : r.prologue) {
                Step& st = add(l.stem);
                st.slot = l.slot;
                st.ki = l.ki;
                st.slot2 = l.slot2;
                st.ret = l.ret;
            }
        loads(a, r, e, names, leaveAt(e));
        add("jump").jump = labels[static_cast<size_t>(e)];
        ways.emplace_back(e, label);
    }
    for (const auto& [e, label] : leaving) {
        a.at(label);
        const State& st = r.in[static_cast<size_t>(e)];
        add("ret").ret = static_cast<int64_t>(r.ins[static_cast<size_t>(e)].at) | (static_cast<int64_t>(st.top) << 32) | (int64_t{1} << 48);
    }
    void* code = a.finish({});
    if (code == nullptr) return {};
    std::vector<std::pair<uint32_t, void*>> out{{r.ins[0].at, a.address(start)}};
    for (const auto& [e, label] : ways) out.emplace_back(r.ins[static_cast<size_t>(e)].at, a.address(label));
    return out;
}

// Whether a region may do an instruction itself, as far as its kind says (it may still leave it
// to the VM, as the analysis finds what its operands are).
bool mayDo(Op op) {
    if (typed(op).kind != Typed::None || untyped(op).kind != Typed::None) return true;
    // The frame's place given on to the call after, which a region leaves out (0.9.5235): so that a function given a place
    // and passing it on (bench/bounce_moved.ww's replaceAll lambda, `{ it.moved(780.0, 560.0) }`) has its whole region
    // start before the call's arguments, not at the call. WW_HEAD_DEST_CALL=0: the VM's, as before.
    if (op == Op::WithFrameDestination) {
        static const bool doable = !frameDestinationVm() && native::onUnlessZero("WW_HEAD_DEST_CALL");
        return doable;
    }
    if (op == Op::WithRefResult) return !refResultVm();  // (left out, 0.9.50277)
    switch (op) {
        case Op::MoveS:
        case Op::GetLocal:
        case Op::MoveK:
        case Op::Const:
        case Op::Null:
        case Op::True:
        case Op::False:
        case Op::SetTop:
        case Op::Pop:
        case Op::Dup2:
        case Op::RNot:
        case Op::RJumpIfFalse:
        case Op::JumpIfNull:  // (`x ?: return`, toww's isCurrent: its whole region from there, 2026-12-03)
        case Op::JumpIfNotNull:
        case Op::And:
        case Op::Or:
        case Op::Jump:
        case Op::Loop:
        case Op::RangeNext:
        case Op::RangeLoop:
        case Op::RGetIndexSS:
        case Op::RGetIndexSK:
        case Op::RGetIndexPropSS:
        case Op::RGetIndexPropSK:
        case Op::GetIndexRef:
        case Op::KeepLocal:
        case Op::OwnLocal:
        case Op::PopUnder:
        case Op::GetProp:
        case Op::GetOwn:
        case Op::GetPropRef:
        case Op::GetOwnRef:
        case Op::AssertNotNull:
        case Op::CheckType:
        case Op::CheckReturn:
        case Op::Identical:
        case Op::IsType:
        case Op::Cast:        // (2026-12-04: `as`, `as?` and `is` of a type with type arguments)
        case Op::CastOrNull:
        case Op::CachedType:
        case Op::MakeType:    // (the VM's where reached; after a CACHED_TYPE, never)
        case Op::CacheType:
        case Op::IsFull:
        case Op::CastFull:
        case Op::TryBegin:
        case Op::TryEnd:
        case Op::RGetUpvalue:
        case Op::JumpIfNotClass:
        case Op::RGetGlobal:
        case Op::RCall:
        case Op::WithDestinationAt:
        case Op::PlaceIndex:
        case Op::WithPlace:
        case Op::FieldDestination:  // (0.9.50277)
        case Op::PlaceLocal:  // (a for loop's variable over a list of values, 2026-12-07)
        case Op::SetPlace:
        case Op::InvokeImplicit:
        case Op::GetImplicit:
        case Op::Swap:
        case Op::SetIndex:
        case Op::Numeric:
        case Op::RNeg:
        case Op::RShlSK:
        case Op::RShrSK:
        case Op::RBitAndSS:
        case Op::RBitAndSK:
        case Op::RBitOrSS:
        case Op::RBitOrSK:
        case Op::RShlSS:
        case Op::RShrSS:
        case Op::RBitXorSS:
        case Op::RBitXorSK:
        case Op::RUshrSK:
        case Op::RUshrSS:
        case Op::RAddWrapSS:
        case Op::RAddWrapSK:
        case Op::RSubWrapSS:
        case Op::RSubWrapSK:
        case Op::RMulWrapSS:
        case Op::RMulWrapSK:
        case Op::IterNext:
        case Op::IterNextRef:
        case Op::IterNextPair:  // a map's keys and values (2026-11-16)
        case Op::RGetProp:
        case Op::RSetPropSS:
        case Op::RSetPropSK: return true;
        case Op::RGetPath: return !getPathVm();  // (0.9.50277)
        case Op::IterInit: return !iterInitVm();  // (0.9.50277: a list's, a string's, bytes')
        // (A TAG_COLLECTION after an empty list, 0.9.50277: done with the BUILD_LIST 0 before it, mklistt, never reached alone.)
        case Op::TagCollection: return !typedListsVm();
        default: return false;
    }
}
// The same of an instruction: a call the region makes itself (`list.add(x)`, 2026-11-15) too.
// Whether the SSA tier makes calls itself (emitter plan part 6): where it is on; WW_NATIVE_CALLS=0 says not
// (the calls the VM's, as before part 6).
bool nativeCallsOn() {
    static const bool off = [] {
        const char* asked = std::getenv("WW_NATIVE_CALLS");
        return asked != nullptr && std::string(asked) == "0";
    }();
    return !off && (ssa::mode() == ssa::Mode::On || ssa::mode() == ssa::Mode::Only || ssa::mode() == ssa::Mode::Compare);
}
// Bodies put in place (emitter plan part 7): with native calls, unless WW_INLINE=0.
bool bodiesOn() {
    static const bool off = [] {
        const char* asked = std::getenv("WW_INLINE");
        return asked != nullptr && std::string(asked) == "0";
    }();
    return !off && nativeCallsOn();
}
// Whether a trial switch is on for the function: set to 1, for every one; otherwise to names, comma-separated
// (2026-12-07: WW_HEAD_ANY_CALL and WW_HEAD_IS_EMPTY for toww's memory write chain alone).
static bool switchFor(const char* value, const std::string& name) {
    if (value == nullptr) return false;
    if (std::strcmp(value, "1") == 0) return true;
    const std::string list = std::string(",") + value + ",";
    return list.find("," + name + ",") != std::string::npos;
}
bool mayDo(const FunctionProto& f, const Ins& x) {
    if (x.op == Op::RInvoke && !coerceVm() && u16(x, 10) < f.constants.size() && coerceName(f.constants[u16(x, 10)], u8(x, 4))) return true;
    if (x.op == Op::RInvoke && u8(x, 4) == 1 && u16(x, 10) < f.constants.size()) {
        const Value& name = f.constants[u16(x, 10)];
        if (name.isObjType(ObjType::String) && (asString(name)->utf8() == "add" || asString(name)->utf8() == "contains" || asString(name)->utf8() == "containsKey"))
            return true;  // (contains, containsKey: a set's or a map's, 2026-11-16)
    }
    // (toList, 0.9.50277: copylist.)
    if (x.op == Op::RInvoke && !toListVm() && u8(x, 4) == 0 && u16(x, 10) < f.constants.size()) {
        const Value& name = f.constants[u16(x, 10)];
        if (name.isObjType(ObjType::String) && asString(name)->utf8() == "toList") return true;
    }
    // (Under WW_HEAD_IS_EMPTY=1, isEmpty and isNotEmpty, a size against 0, so that a function's region may start at one:
    // 2026-12-05 trial, toww's onWatchedWrite, `if memWatches.isEmpty() { return }`; 1.2% slower on toww.)
    static const char* const isEmptyHead = std::getenv("WW_HEAD_IS_EMPTY");
    if (isEmptyHead != nullptr && switchFor(isEmptyHead, f.name) && x.op == Op::RInvoke && u8(x, 4) == 0 && u16(x, 10) < f.constants.size()) {
        const Value& name = f.constants[u16(x, 10)];
        if (name.isObjType(ObjType::String) && (asString(name)->utf8() == "isEmpty" || asString(name)->utf8() == "isNotEmpty")) return true;
    }
    // (An empty list, 0.9.50277: with a TAG_COLLECTION after it, an empty list of a type, mklistt.)
    if (x.op == Op::BuildList) return !typedListsVm() && (u16(x, 0) == 0 || (u16(x, 0) <= 8 && std::getenv("WW_LIST_ITEMS_VM") == nullptr));
    if (x.op == Op::GetIndexOr) return std::getenv("WW_INDEX_OR_VM") == nullptr;
    // (WITH_TYPES before `list.sum()`, 0.9.50277: sumlist. Every caller's x is one of the function's run code's instructions, all of them
    // in one vector, and a WITH_TYPES is never the last: a call follows it.)
    if (x.op == Op::WithTypes && std::getenv("WW_LIST_SUM_VM") == nullptr) {
        const Ins& call = *(&x + 1);
        if (call.op != Op::RInvoke || u8(call, 4) != 0 || u16(call, 10) >= f.constants.size()) return false;
        const Value& name = f.constants[u16(call, 10)];
        return name.isObjType(ObjType::String) && asString(name)->utf8() == "sum";
    }
    return mayDo(x.op);
}
// And as a loop's instructions are weighed before its region is made: a method's call too, which the SSA
// tier may make itself (emitter plan part 6), as a function's. (Not where a function's whole region is
// to start: there a method's call made a start of many short functions' regions, toww 7% slower.)
bool mayDoInLoop(const FunctionProto& f, const Ins& x) {
    // (And a stack-form INVOKE's, of more arguments than R_INVOKE holds, 2026-12-04.)
    // (And a stack-form CALL's, of more arguments than R_CALL holds: toww's performArith, seven.)
    return mayDo(f, x) || ((x.op == Op::RInvoke || ((x.op == Op::Invoke || x.op == Op::InvokeOwn) && u8(x, 2) <= native::kNativeCallArgs) ||
                            (x.op == Op::Call && u8(x, 0) <= native::kNativeCallArgs)) &&
                           nativeCallsOn());
}

// The loops of a function's run code: each Loop jumping back, with where it jumps.
struct Candidate {
    int first, last;  // instructions, the loop's start and its Loop
};

// Where a whole function's region starts (2026-11-15): the first instruction past its
// parameters' prologue (defaults given, parameters checked: the VM's) that every call comes to
// once, nothing before it jumping past it, from which a run of instructions a region does
// follows (four, or fewer on the way to a return); -1 where there is none, or where it is a
// loop's start. `mayDoAt(i)`, `endsAt(i)` and `targetOf(i)` (an instruction's jump target as an
// index, or -1) say what the instructions are.
template <typename MayDo, typename Ends, typename TargetOf>
int functionHead(int count, MayDo mayDoAt, Ends endsAt, TargetOf targetOf, const std::vector<int>& loopHeads) {
    int reach = 0;  // the furthest instruction any before jumps to
    for (int i = 0; i < count && i < 64; i++) {
        if (i >= reach && mayDoAt(i)) {
            int run = 0;
            int k = i;
            for (; k < count && run < 4 && mayDoAt(k); k++) run++;
            if (run >= 4 || k == count || endsAt(k)) {
                if (std::find(loopHeads.begin(), loopHeads.end(), i) != loopHeads.end()) return -1;
                return i;
            }
        }
        if (const int t = targetOf(i); t > reach) reach = t;
    }
    return -1;
}

void makeRegionsTimed(FunctionProto& f, const NativeSeen& seen, uint32_t head, std::vector<FunctionProto::NativeRegion>& made);

// A function's run code read as instructions, with where each starts -> its place.
std::vector<Ins> readRun(const FunctionProto& f, std::unordered_map<uint32_t, int>* index) {
    std::vector<Ins> all;
    for (size_t at = 0; at < f.run.size();) {
        const char* name = nullptr;
        const size_t size = runSize(f.run, at + kThreaded, name);
        Ins x;
        x.at = static_cast<uint32_t>(at);
        x.op = opAt(f.run.data() + at + kThreaded);
        x.o = f.run.data() + at + kThreaded + kOpBytes;
        x.next = static_cast<uint32_t>(at + kThreaded + size);
        if (index != nullptr) (*index)[x.at] = static_cast<int>(all.size());
        all.push_back(x);
        at += kThreaded + size;
    }
    return all;
}
// The last instruction of the function's own code, before the R instructions' slow ways: the
// last the translator gave a top (FunctionProto::runTops); -1 where none has one.
int lastOwn(const FunctionProto& f, const std::unordered_map<uint32_t, int>& index) {
    int last = -1;
    for (const auto& [at, top] : f.runTops)
        if (auto i = index.find(at); i != index.end()) last = std::max(last, i->second);
    return last;
}
// So too a RETURN just after it, which the translator gave no top: its own, as no slow way is a RETURN (2026-12-04,
// toww's setter EFlags.aux, `set(v) { setBit(AF, v) }`; and a function ending `return -1` after a loop, RanCode's
// startCovering, or an init's `GET_LOCAL 0, RETURN`: as the head was found with it, the region made without it, a way
// past its end, refused).
int lastOwnWithReturn(const FunctionProto& f, const std::vector<Ins>& all, const std::unordered_map<uint32_t, int>& index) {
    int last = lastOwn(f, index);
    while (last >= 0 && static_cast<size_t>(last) + 1 < all.size() &&
           (all[static_cast<size_t>(last) + 1].op == Op::Return || all[static_cast<size_t>(last) + 1].op == Op::ReturnInit))
        last++;
    return last;
}
// Its whole region's start (functionHead), as an index into `all`, or -1.
int functionHeadOf(const FunctionProto& f, const std::vector<Ins>& all, const std::unordered_map<uint32_t, int>& index) {
    std::vector<int> loopHeads;
    for (size_t i = 0; i < all.size(); i++)
        if (all[i].op == Op::Loop)
            if (auto h = index.find(static_cast<uint32_t>(i32(all[i], 0))); h != index.end()) loopHeads.push_back(h->second);
    // The parameters whose class the prologue checks (CHECK_PARAM n: slot n + 1), which a call from native code proves.
    std::vector<int> classChecked;
    for (const Ins& x : all)
        if (x.op == Op::CheckParam && (u8(x, 2) & kTypeMask) == kTypeInstance) classChecked.push_back(u8(x, 0) + 1);
    std::vector<int> sizedParams;
    for (const Ins& x : all)
        if (x.op == Op::CheckLocal && objTypeOfParam(x.o[4]) >= 0) sizedParams.push_back(u16(x, 0));
    return functionHead(
        // (A call of the object's own method too, which the region may make itself, where it makes calls: 2026-12-03,
        // toww's `bus.matches`, whose `if !paging { return physMatches(addr, bytes) }` was left out, its region starting
        // at its loop. Not another object's: `children.isEmpty()` the VM's, layout_values' Node.sizes 5% slower.)
        // (Nor one of a parameter's whose class is checked: 2026-12-04, toww's performArith, `type.apply(v1, v2, carryIn)`
        // first, its head past it, so that it was not callable.)
        static_cast<int>(all.size()),
        [&](int i) {
            const Ins& x = all[static_cast<size_t>(i)];
            // (WW_HEAD_ANY_CALL=1: any object's method too, 2026-12-05 trial, toww's writeChanged, `vm.checkSmcBefore(idx)`
            // on a field's object; 0.9.5218 measured it 1.4% slower, any call 4.6%.)
            static const char* const anyCall = std::getenv("WW_HEAD_ANY_CALL");
            // (A call on an object the instruction before read from a field of the function's own (R_GET_PROP of slot 0
            // into the receiver's slot), unless WW_HEAD_FIELD_CALL=0, 2026-12-07: toww's `vm.checkSmcBefore(idx)`,
            // `ranCode.startCovering(...)`, `memWatches.isEmpty()`, its memory write chain native, +8%. Not any call:
            // bench/bounce_moved.ww's `replaceAll { it.moved(...) }`, a parameter's, 4% slower, its lambda's region refused.)
            static const bool fieldCall = native::onUnlessZero("WW_HEAD_FIELD_CALL");
            auto onOwnField = [&] {
                if (!fieldCall || i == 0) return false;
                const Ins& before = all[static_cast<size_t>(i) - 1];
                return before.op == Op::RGetProp && u8(before, 1) == 0 && u8(before, 0) == u8(x, 1);
            };
            // (A method of a value where it is kept, its place pushed just before (PLACE_LOCAL), unless WW_HEAD_PLACE_CALL=0,
            // 2026-12-07: a parallel stream's `forEach { it.step(...) }`, its lambda no region of its own, a call into the VM
            // from __parallelEach's native loop at each item. Native code calls a value's method there: CallInfo::valueClass.)
            static const bool placeCall = native::onUnlessZero("WW_HEAD_PLACE_CALL");
            const bool onPlace = placeCall && !valueCallsVm() && i > 0 && all[static_cast<size_t>(i) - 1].op == Op::PlaceLocal;
            // (A call whose result is the function's, its destination passed on (WITH_FRAME_DESTINATION just before), unless
            // WW_HEAD_DEST_CALL=0, 2026-12-08: replaceAll's `{ it.moved(...) }`, which the VM ran at each item, entering
            // Ball.moved's native code from there; native code passes the destination on, RegionContext::dest.)
            static const bool destCall = native::onUnlessZero("WW_HEAD_DEST_CALL");
            const bool onDest = destCall && i > 0 && all[static_cast<size_t>(i) - 1].op == Op::WithFrameDestination;
            // (A lambda's call of a method of its one parameter, `it`, 0.9.50277: a parallel stream's `forEach { it.move(..) }` over a list
            // of objects (bounce_classes), its head past the call, so that the lambda had no region and __parallelEach's loop called it
            // in the VM at each item, and it called move into native code. WW_HEAD_IT_CALL=0: not.)
            static const bool itCall = native::onUnlessZero("WW_HEAD_IT_CALL");
            const bool onIt = itCall && x.op == Op::RInvoke && f.name == "<lambda>" && f.arity == 1 && u8(x, 1) == 1;  // (an R_INVOKE alone: another may have no byte 1, 0.9.50297)
            // (A static of a built-in class that native code calls itself, on a global read just before, 0.9.50277: TextFont.width's
            // `__text.width(handle, s)`, its head past it, so that it was not callable. WW_NATIVE_STATICS_VM=1: not.)
            auto onLeafStatic = [&] {
                if (nativeStaticsVm() || i == 0 || x.op != Op::RInvoke || u16(x, 10) >= f.constants.size()) return false;
                const Value& name = f.constants[u16(x, 10)];
                if (!name.isObjType(ObjType::String)) return false;
                // (The global read into the receiver's slot, perhaps with reads of others between: `__text.width(handle, s)`.)
                bool global = false;
                for (int j = i - 1; j >= 0 && j >= i - 4 && !global; j--) {
                    const Ins& y = all[static_cast<size_t>(j)];
                    if (y.op == Op::RGetGlobal && u8(y, 0) == u8(x, 1)) global = true;
                    else if ((y.op != Op::RGetProp && y.op != Op::MoveS && y.op != Op::MoveK && y.op != Op::RGetGlobal) || u8(y, 0) == u8(x, 1)) return false;
                }
                if (!global) return false;
                for (const char* leaf : kLeafStaticNames)
                    if (asString(name)->utf8() == leaf) return true;
                return false;
            };
            // (A static function called through its class, read by GET_IMPLICIT a few instructions before, 0.9.50277: GridPane.sizes's
            // `GridPane.numCols(e.cells)`, its head past it, so that it was not callable. A class's name is Title case, a global
            // variable's not (no globals are seen here). Native code calls it: CallInfo::staticOf. WW_STATIC_CALLS_VM=1: not.)
            auto onStatic = [&] {
                static const bool staticCallsVm = std::getenv("WW_STATIC_CALLS_VM") != nullptr;
                if (staticCallsVm || i == 0 || x.op != Op::RInvoke || !nativeCallsOn()) return false;
                for (int j = i - 1; j >= 0 && j >= i - 4; j--) {
                    const Ins& y = all[static_cast<size_t>(j)];
                    if (y.op == Op::GetImplicit) {
                        if (u16(y, 0) >= f.constants.size() || !f.constants[u16(y, 0)].isObjType(ObjType::String)) return false;
                        const std::string word = asString(f.constants[u16(y, 0)])->utf8();
                        return !word.empty() && word[0] >= 'A' && word[0] <= 'Z';
                    }
                    if ((y.op != Op::RGetProp && y.op != Op::MoveS && y.op != Op::MoveK && y.op != Op::RGetGlobal) || u8(y, 0) == u8(x, 1)) return false;
                }
                return false;
            };
            // (`t.isEmpty()` of a parameter its prologue checks to be a list, a set, a map or a string, 0.9.50381: JadeGate's `look(t : List<float32>,
            // u)`, its head past it, so that it was not callable; the region works it out (sizew). WW_HEAD_PARAM_EMPTY_VM=1: not.)
            auto paramEmpty = [&] {
                static const bool vm = std::getenv("WW_HEAD_PARAM_EMPTY_VM") != nullptr;
                if (vm || x.op != Op::RInvoke || u8(x, 4) != 0 || u16(x, 10) >= f.constants.size()) return false;
                const Value& name = f.constants[u16(x, 10)];
                if (!name.isObjType(ObjType::String) || (asString(name)->utf8() != "isEmpty" && asString(name)->utf8() != "isNotEmpty")) return false;
                return std::find(sizedParams.begin(), sizedParams.end(), static_cast<int>(u8(x, 1))) != sizedParams.end();
            };
            return mayDo(f, x) ||
                   onLeafStatic() || onStatic() || paramEmpty() ||
                   (x.op == Op::RInvoke && nativeCallsOn() &&
                    (switchFor(anyCall, f.name) || u8(x, 1) == 0 || onOwnField() || onPlace || onDest || onIt ||
                     std::find(classChecked.begin(), classChecked.end(), static_cast<int>(u8(x, 1))) != classChecked.end()));
        },
        [&](int i) { return endsFunction(all[static_cast<size_t>(i)].op); },
        [&](int i) -> int {
            // Where it may jump (not its slow way, which comes back): a stack instruction's
            // target; the run code's jumps', in their operands (registers.cpp, codeOffsets);
            // any other that may jump, past everything.
            const Ins& x = all[static_cast<size_t>(i)];
            int at = targetOperand(x.op) - 1;
            if (x.op == Op::RJumpIfFalse) at = 2;
            else if ((x.op >= Op::RJumpLtSS && x.op <= Op::RJumpEqSK) || (x.op >= Op::RJumpLtISS && x.op <= Op::RJumpEqFSK)) at = 3;
            if (at < 0) return mayJump(x.op) ? INT32_MAX : -1;
            auto to = index.find(static_cast<uint32_t>(i32(x, at)));
            return to == index.end() ? INT32_MAX : to->second;
        },
        loopHeads);
}

// How long making regions took, said as the program ends where WW_TIME_NATIVE is set.
double phaseTimes[4] = {};  // each phase's time, for WW_TIME_NATIVE
// Of the registers' phase: colouring, spilling, liveness found again; then the code made; and how
// many spills (2026-11-17).
double registerTimes[5] = {};  // (and the SSA tier's regions made, 4)
long spillCount = 0;
long refusals = 0;
double seenTime = 0;  // taking what the program holds (takeSeen), on the core running it
long seenObjects = 0;
double setupTime = 0;
struct NativeTimes {
    double seconds = 0;
    long functions = 0;
    ~NativeTimes() {
        if (std::getenv("WW_TIME_NATIVE") != nullptr) {
            std::fprintf(stderr, "  hints %.1f, analysis %.1f, liveness %.1f, registers %.1f ms; %ld refused; setup %.1f ms\n", phaseTimes[0] * 1000, phaseTimes[1] * 1000, phaseTimes[2] * 1000, phaseTimes[3] * 1000, refusals, setupTime * 1000);
            std::fprintf(stderr, "  of registers: colouring %.1f, spilling %.1f, liveness again %.1f ms (%ld spills); the code made %.1f ms\n", registerTimes[0] * 1000,
                         registerTimes[1] * 1000, registerTimes[2] * 1000, spillCount, registerTimes[3] * 1000);
            if (registerTimes[4] > 0) std::fprintf(stderr, "  the SSA tier's regions made: %.1f ms\n", registerTimes[4] * 1000);
        }
        if (std::getenv("WW_TIME_NATIVE") != nullptr) std::fprintf(stderr, "  what the program held, taken: %.2f ms, %ld objects\n", seenTime * 1000, seenObjects);
        if (std::getenv("WW_TIME_NATIVE") != nullptr) std::fprintf(stderr, "native code: %ld functions, %.1f ms making regions\n", functions, seconds * 1000);
    }
} nativeTimes;

void makeRegions(FunctionProto& f, const NativeSeen& seen, uint32_t head, std::vector<FunctionProto::NativeRegion>& out) {
    const auto start = std::chrono::steady_clock::now();
    makeRegionsTimed(f, seen, head, out);
    const double took = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    nativeTimes.seconds += took;
    static const bool each = std::getenv("WW_TIME_NATIVE") != nullptr && std::string(std::getenv("WW_TIME_NATIVE")) == "each";
    if (each && took > 0.0003) std::fprintf(stderr, "  %.1f ms %s (%zu bytes of run code)\n", took * 1000, f.name.c_str(), f.run.size());
    nativeTimes.functions++;
}

void makeRegionsTimed(FunctionProto& f, const NativeSeen& seen, uint32_t head, std::vector<FunctionProto::NativeRegion>& out) {
    if (!enabled()) return;
    const auto setupStart = std::chrono::steady_clock::now();
    std::unordered_map<uint32_t, int> index;
    const std::vector<Ins> all = readRun(f, &index);
    // The VM's top where each run instruction starts; where two places say two, not known.
    std::unordered_map<uint32_t, int> tops;
    for (const auto& [at, top] : f.runTops) {
        auto [it, added] = tops.emplace(at, top);
        if (!added && it->second != top) it->second = -1;
    }
    std::vector<Candidate> loops;
    for (size_t i = 0; i < all.size(); i++) {
        if (all[i].op != Op::Loop) continue;
        auto head = index.find(static_cast<uint32_t>(i32(all[i], 0)));
        if (head == index.end() || head->second > static_cast<int>(i)) continue;
        loops.push_back(Candidate{head->second, static_cast<int>(i)});
    }
    // The outermost first: a loop inside one made into a region is in it already.
    std::sort(loops.begin(), loops.end(), [](const Candidate& x, const Candidate& y) { return x.last - x.first > y.last - y.first; });
    // A whole function's region (2026-11-15): from its head to the end of its own code, its
    // loops (the outermost: their starts and their Loops) left out.
    std::set<std::pair<int, int>> leftOut;
    if (head == f.nativeCallHead) {
        auto h = index.find(head);
        const int last = lastOwnWithReturn(f, all, index);
        if (h == index.end() || last <= h->second) return;
        // A short loop with none inside it, every instruction one a loop's region does, kept in (2026-12-03,
        // WW_WHOLE_LOOPS=0: none): left out, a callee whose work is such a loop (toww's physMatches, comparing a
        // few bytes) left for the VM at it on every call, its caller's native code with it. Where the VM does some of
        // it after all (a call whose callee has no code yet), the region is made again with it left out.
        static const bool keepShort = [] {
            const char* asked = std::getenv("WW_WHOLE_LOOPS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        for (const Candidate& l : loops) {
            bool inner = false;
            for (const auto& [from, to] : leftOut) inner = inner || (l.first >= from && l.last <= to);
            if (inner || l.first <= h->second || l.last > last) continue;
            // (Longer than 40 instructions too, 0.9.50277, where it goes round few times each time it starts, as counted below: GridPane.tracks's
            // two loops over its cells, four times round each call, left out, so that the function had no return without leaving and every
            // caller left at its call. WW_WHOLE_LONG_LOOPS=0: short ones alone, as before.)
            static const bool longLoops = native::onUnlessZero("WW_WHOLE_LONG_LOOPS");
            bool keep = keepShort && (l.last - l.first <= 40 || longLoops);
            for (const Candidate& o : loops) keep = keep && !(o.first > l.first && o.last < l.last);
            for (int i = l.first; i <= l.last && keep; i++)
                keep = mayDoInLoop(f, all[static_cast<size_t>(i)]) || all[static_cast<size_t>(i)].op == Op::Return;  // (a return out of the loop: the call's)
            // And only one gone round a few times each time it starts, as its own region made first counted (its
            // times round, loopbackc's, by the times the VM went in at its head): kept in, a loop gone round often
            // has the region's lists and fields looked at as it is entered, which a call from native code cannot
            // (a prologue), and a long loop gains nothing (the kernels' __mulAdd, a row each, 9 times slower).
            // One not counted (not run yet, or made again) left out.
            if (keep) {
                bool few = false;
                // (Not counted enough yet, 0.9.50277: none at its head, or its region made first entered fewer times than the rule asks.)
                bool young = true;
                if (const auto* now = f.regionsNow.load(std::memory_order_acquire))
                    for (const FunctionProto::NativeRegion& r : *now)
                        if (r.head == all[static_cast<size_t>(l.first)].at && !(r.first && r.counts != nullptr)) {
                            young = false;  // (made again from its counts, or by another way: it has been counted)
                        } else if (r.head == all[static_cast<size_t>(l.first)].at) {
                            const uint64_t entered = r.counts->entries, round = r.counts->runs[r.counts->at.size()];
                            bool counted = false;  // (more than its first instruction: a template's loop counts nothing past it)
                            for (size_t k = 1; k < r.counts->at.size() && !counted; k++) counted = r.counts->runs[k] != 0;
                            // (Or a template's, its rounds counted as it starts: cntadd, 0.9.50277; from its second time in, as its rounds are
                            // its range's, not a guess, and the function's region is made after its 64th call, which may come before the loop's
                            // 16th time in: GridPane.spanSize's, 2 times in some runs and 60 in others.)
                            const bool byTemplate = !counted && round != 0;
                            // (Or gone into and never round, 0.9.50371: Drift's Ship.healths, `powers.count { it == 2 }` of a ship that has
                            // none, left out for good as if not counted, so that the function left for the VM at it on every call and no
                            // caller's region could call it. Not where it left at once instead, its misses many. WW_WHOLE_EMPTY=0: left out.)
                            static const bool emptyLoops = native::onUnlessZero("WW_WHOLE_EMPTY");
                            const bool neverRound = emptyLoops && !counted && round == 0 && r.counts->rounds && entered >= 16 && uint64_t{*r.misses} * 4 < entered;
                            // (A list's items gone over, more: its region looks at nothing first that a kept loop would do each time round, so a
                            // function that is such a loop loses nothing by it and may be called from native code. WW_WHOLE_ROUNDS: how many.)
                            static const uint64_t itemRounds = [] {
                                const char* asked = std::getenv("WW_WHOLE_ROUNDS");
                                return asked == nullptr ? uint64_t{1024} : std::strtoull(asked, nullptr, 10);
                            }();
                            const Op first = all[static_cast<size_t>(l.first)].op;
                            const uint64_t most = first == Op::IterNext || first == Op::IterNextRef ? itemRounds : 8;
                            few = neverRound || ((counted ? entered >= 16 : byTemplate && entered >= 2) && round <= entered * most);
                            young = young && !few && entered < (byTemplate ? 2u : 16u);
                            if (const char* d = std::getenv("WW_DUMP_NATIVE"); d != nullptr && f.name == d)
                                std::fprintf(stderr, "== %s: the loop at %u gone into %llu times, round %llu: %s\n", f.name.c_str(), r.head,
                                             static_cast<unsigned long long>(entered), static_cast<unsigned long long>(round), few ? "kept in" : "left out");
                        }
                keep = few;
                // Not counted enough yet: no region made now, the function's calls counted again a while first (publishFunction), at
                // most four times (0.9.50277: GridPane.spanSize's whole region made before its loop's had been entered twice, the loop
                // left out for good and three regions a call, 2 runs in 6, the builder behind). WW_WHOLE_WAIT=0: left out, as before.
                static const bool wait = native::onUnlessZero("WW_WHOLE_WAIT");
                if (!few && young && wait && f.nativeWholeWaits < 4) {
                    if (const char* d = std::getenv("WW_DUMP_NATIVE"); d != nullptr && f.name == d)
                        std::fprintf(stderr, "== %s: the loop at %u not counted yet: the function's region made later\n", f.name.c_str(),
                                     all[static_cast<size_t>(l.first)].at);
                    f.nativeWholeWaiting = true;
                    return;
                }
            }
            if (const char* d = std::getenv("WW_DUMP_NATIVE"); d != nullptr && f.name == d)
                std::fprintf(stderr, "== %s: the loop at %u %s the function's region\n", f.name.c_str(), all[static_cast<size_t>(l.first)].at,
                             keep ? "kept in" : "left out of");
            if (!keep) leftOut.emplace(l.first, l.last);
        }
        loops.assign(1, Candidate{h->second, last});
    }
    std::vector<Candidate> made;
    setupTime += std::chrono::duration<double>(std::chrono::steady_clock::now() - setupStart).count();
    static const char* const dump = std::getenv("WW_DUMP_NATIVE");
    const bool dumping = dump != nullptr && (f.name == dump || std::strcmp(dump, "*") == 0);
    for (Candidate c : loops) {
        bool inside = false;
        for (const Candidate& m : made) inside = inside || (c.first <= m.last && c.last >= m.first);
        if (inside) continue;
        if (all[static_cast<size_t>(c.first)].at != head) continue;  // another loop's: made as it starts
        auto headTop = tops.find(all[static_cast<size_t>(c.first)].at);
        if (headTop == tops.end() || headTop->second < 0) {
            if (dumping) std::fprintf(stderr, "== %s: no region for the loop at %u: the stack's top there not known\n", f.name.c_str(), head);
            continue;
        }
        // A loop too long for a region, the loops in it left out as a whole function's are (0.9.50371: `outside`): each keeps the region
        // it has, gone into from this one's code and back into it where that loop ends, and only the rest counts against the limit, twice
        // as long. Drift's moveRaiders, one loop over the raiders of 800 instructions with three short ones in it: only the first `continue`'s
        // way round had a region, 5 instructions, and each raider's step was the VM's. WW_LONG_LOOPS_VM=1: none, as before.
        static const bool longLoopsVm = std::getenv("WW_LONG_LOOPS_VM") != nullptr;
        int apart = 0;  // the instructions in loops left out
        const bool wholeHere = head == f.nativeCallHead;
        if (!wholeHere) {
            leftOut.clear();
            if (!longLoopsVm && c.last - c.first > 600)
                for (const Candidate& l : loops) {
                    if (l.first <= c.first || l.last >= c.last) continue;
                    bool within = false;
                    for (const Candidate& o : loops)
                        within = within || (o.first > c.first && o.last < c.last && (o.last - o.first > l.last - l.first) && o.first <= l.first && o.last >= l.last);
                    if (!within && leftOut.emplace(l.first, l.last).second) apart += l.last - l.first + 1;
                }
        }
        // At a glance, before the analysis: a loop that starts with an instruction no region does,
        // or has too many of them for what it would do itself (Region::worthIt), stays the VM's.
        // A whole function too small to be worth a region of its own, every instruction one a region
        // does, a call of which native code may make: no code of its own, but its region described all
        // the same, kept for callers' regions to put its body in place (emitter plan part 7).
        bool bodyOnly = false;
        {
            int can = 0, cannot = 0;
            const std::vector<bool> ending = endingRuns(c.last - c.first + 1, [&](int i) { return all[static_cast<size_t>(c.first + i)].op; });
            // (A whole function's: its instructions but its loops', those on the way to a return
            // counted where a region does them: a function's work is mostly on its way to one.)
            const bool function = head == f.nativeCallHead;
            // (Unless WW_FUNCTION_CALLS_WEIGHED=0 (a trial of 2026-12-06, on since 2026-12-07): a whole function's calls the SSA tier may make itself
            // weighed as a region's, as a loop's are: toww's MovMemOffsetRegOp.execute, five calls to 24 others, had no
            // region, and so no code for executeOp's table call to call.)
            static const bool callsWeighed = native::onUnlessZero("WW_FUNCTION_CALLS_WEIGHED");
            auto mayHere = [&](const Ins& x) { return function && !callsWeighed ? mayDo(f, x) : mayDoInLoop(f, x); };
            for (int i = c.first; i <= c.last; i++) {
                bool inLoop = false;
                for (const auto& [from, to] : leftOut) inLoop = inLoop || (i >= from && i <= to);
                const bool may = mayHere(all[static_cast<size_t>(i)]);
                if (inLoop || (ending[static_cast<size_t>(i - c.first)] && !(function && may))) continue;
                (may ? can : cannot)++;
            }
            // (A whole function's first instruction is its head, which functionHead took as one a region may start at, a
            // method's call too: not asked again here, where a call is the VM's (2026-12-06: toww's performArith, whose
            // first is `type.apply(...)`, had no region, so ArithRegOp.execute left at its call of it, was dropped as a
            // callee, and executeOp's table call was the VM's for every ArithRegOp. WW_FIRST_CHECKED_AGAIN=1: as before.)
            static const bool firstAgain = std::getenv("WW_FIRST_CHECKED_AGAIN") != nullptr;
            const bool firstMay = (function && !firstAgain) || mayDo(f, all[static_cast<size_t>(c.first)]);
            if (!firstMay || can < (function ? 8 : 3) || cannot * 6 > can) {
                // (Its first a call too, 0.9.50277: GridPane.layoutChildren, `=> layout(width, height)`, no region at all, so every native call of it
                // left there, and every Component.layout of a grid with it. WW_CALL_FIRST_VM=1: as before.)
                static const bool callFirstVm = std::getenv("WW_CALL_FIRST_VM") != nullptr;
                bodyOnly = function && bodiesOn() && f.nativeCallable && cannot == 0 && can >= 1 &&
                           (callFirstVm ? mayDo(f, all[static_cast<size_t>(c.first)]) : mayHere(all[static_cast<size_t>(c.first)]));
                // One that reads a variable it captures (2026-12-04: `fun add(a : int) : int => a + k`, made again each
                // time its maker runs): its body never put in place (whose captured cells would be the very function's),
                // so a region of its own, which callers call as any function of its prototype (CallInfo::byProto).
                bool captures = false;
                for (int i = c.first; i <= c.last; i++) captures = captures || all[static_cast<size_t>(i)].op == Op::RGetUpvalue;
                // One that makes a call (2026-12-07: a parallel stream's `forEach { it.step(...) }`, its lambda two instructions,
                // PLACE_LOCAL and the call): its body never put in place either, a body's calls not taken (ssa_inline.cpp), so a
                // region of its own, else each caller's call of it the VM's. WW_SMALL_CALLERS_BODY_ONLY=1: a body alone, as before.
                static const bool callersBodyOnly = std::getenv("WW_SMALL_CALLERS_BODY_ONLY") != nullptr;
                bool calls = false;
                for (int i = c.first; i <= c.last; i++) calls = calls || all[static_cast<size_t>(i)].op == Op::RInvoke || all[static_cast<size_t>(i)].op == Op::RCall;
                // (Or one a caller planned a call of before it had code or a body, 0.9.50277: Jade.invalidateRenderCaches, `renderGeneration
                // += 1`, from jade_layout's loop, whose region, made already, called it into no code and left there every round.)
                const bool calledEarly = std::atomic_ref<uint8_t>(const_cast<FunctionProto&>(f).nativeCalledEarly).load(std::memory_order_relaxed) != 0;
                const bool ownAfterAll = bodyOnly && (captures || calledEarly || (calls && !callersBodyOnly));
                if (ownAfterAll) bodyOnly = false;
                if (dumping && bodyOnly)
                    std::fprintf(stderr, "== %s: no region of its own for the function at %u (%d instructions): its body described, for callers\n", f.name.c_str(),
                                 all[static_cast<size_t>(c.first)].at, can);
                if (dumping && ownAfterAll)
                    std::fprintf(stderr, "== %s: a region of its own for the small function at %u (%d instructions): it %s\n", f.name.c_str(),
                                 all[static_cast<size_t>(c.first)].at, can, captures ? "reads what it captures" : "makes a call");
                if (!bodyOnly && !ownAfterAll) {
                    if (dumping) {
                        std::fprintf(stderr, "== %s: no region for the loop at %u: %d of its instructions the VM's, %d a region's; its first %s; the VM's:", f.name.c_str(),
                                     all[static_cast<size_t>(c.first)].at, cannot, can, mayDo(f, all[static_cast<size_t>(c.first)]) ? "a region's" : "the VM's");
                        // (Which, 2026-12-06.)
                        for (int i = c.first; i <= c.last; i++) {
                            const bool may = function ? mayDo(f, all[static_cast<size_t>(i)]) : mayDoInLoop(f, all[static_cast<size_t>(i)]);
                            if (!may) std::fprintf(stderr, " %s at %u", opName(all[static_cast<size_t>(i)].op), all[static_cast<size_t>(i)].at);
                        }
                        std::fprintf(stderr, "\n");
                    }
                    continue;
                }
            }
        }
        int cut = -1;
        static const int most = [] {  // (WW_REGION_MOST=n: how many instructions a region may have)
            const char* asked = std::getenv("WW_REGION_MOST");
            return asked == nullptr ? 600 : std::max(std::atoi(asked), 16);
        }();
        if (c.last - c.first > most && !(!wholeHere && !longLoopsVm && c.last - c.first - apart <= 2 * most)) {
            // A whole function's: its first 600 instructions, the rest the VM's, where a jump or the way on goes past them
            // (2026-12-04, Snippy's pyGetItem: `xs[i]` of a list on its first lines, its many other kinds after, no code
            // at all; each caller's loop left for the VM at its call, each time round).
            if (head != f.nativeCallHead) {
                if (dumping) std::fprintf(stderr, "== %s: no region for the loop at %u: more than 600 instructions\n", f.name.c_str(), all[static_cast<size_t>(c.first)].at);
                continue;
            }
            c.last = c.first + most;  // (the one after them kept, outside: the way on to it a way out to the VM)
            cut = most;
            if (dumping) std::fprintf(stderr, "== %s: the function at %u more than %d instructions: its first in its region\n", f.name.c_str(), head, most);
        }
        // Made again where it found lists whose items must be read as ints, or slots where a number
        // and a value meet (memorySlots): each time with something new, up to seven times more (2026-12-03: three were
        // too few for toww's runFast, each slot written to memory uncovering the next).
        std::set<int> intLists, memorySlots;
        // First worked out with its strings' and chars' constants the VM's, as before the strings round (0.9.50297), where it is weighed:
        // refused so, refused, at what it cost before; worth a region so, worked out again with them native code's. (Worked out at once
        // with them native, many a loop of Snippy's parser and translator went on far past where a constant had ended what was known, to
        // be refused after all, its calls all the VM's: ww build --exe of sixteen Snippy programs 13.0 s to 15.0 on the AMD, its regions'
        // making 80 ms to 190 each.) WW_CONSTANTS_FIRST_VM=1: at once.
        bool constantsLooked = constantsFirstVm() || textOpsVm() || bodyOnly;
        const int attempts = wholeHere || leftOut.empty() ? 8 : 32;  // (a long loop has more slots to find so: 0.9.50371)
        for (int attempt = 0; attempt < attempts; attempt++) {
        Region r(f);
        r.seen = &seen;
        r.tops = tops;
        r.intLists = intLists;
        r.memorySlots = memorySlots;
        r.function = head == f.nativeCallHead;
        r.constantsVm = !constantsLooked;
        // (A loop's, made first, counts what it runs; WW_NATIVE_COUNTS=0: none does.)
        static const bool counted = [] {
            const char* asked = std::getenv("WW_NATIVE_COUNTS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        r.counting = counted && !r.function && seen.runs.empty();
        for (const auto& [from, to] : leftOut) {
            for (int k = from; k <= to; k++) r.outside.insert(k - c.first);
            r.seeds.insert(to + 1 - c.first);
        }
        if (cut >= 0) r.outside.insert(cut);
        // A range counted through, made just before the loop: its step, where none is given, is 1
        // (or -1, going down), as the VM's RangeLoop sets it.
        if (all[static_cast<size_t>(c.first)].op == Op::RangeNext && c.first > 0 && all[static_cast<size_t>(c.first) - 1].op == Op::RangeLoop) {
            const int flags = u8(all[static_cast<size_t>(c.first) - 1], 0);
            if ((flags & 4) == 0) r.headConstants[u16(all[static_cast<size_t>(c.first)], 0) + 2] = (flags & 2) ? -1 : 1;
        }
        for (int i = c.first; i <= c.last; i++) {
            r.index[all[static_cast<size_t>(i)].at] = static_cast<int>(r.ins.size());
            r.ins.push_back(all[static_cast<size_t>(i)]);
        }
        try {
            auto t0 = std::chrono::steady_clock::now();
            auto lap = [&](int k) {
                const auto t1 = std::chrono::steady_clock::now();
                phaseTimes[k] += std::chrono::duration<double>(t1 - t0).count();
                t0 = t1;
            };
            r.learnHints();
            lap(0);
            r.analyse(headTop->second);
            lap(1);
            if (!r.boolsMeet.empty() && attempt < attempts - 1) {
                const size_t had = memorySlots.size();
                memorySlots.insert(r.boolsMeet.begin(), r.boolsMeet.end());
                if (memorySlots.size() > had) continue;
            }
            if (!bodyOnly && !r.worthIt()) {
                // (Where such constants are all it left to the VM of what the counts saw run, 0.9.50371: worked out again with them native
                // code's. Color's constructor of ints, `__colorPart(red, "red")` four times, its part's name asked for only as a part is out of
                // range: no code, and every colour made of numbers the VM's call. WW_CONSTANTS_ONLY_REFUSE=1: refused, as before.)
                static const bool constantsRefuse = std::getenv("WW_CONSTANTS_ONLY_REFUSE") != nullptr;
                if (r.constantsVm && r.constantsMet && !constantsRefuse) {
                    // (An error's making not counted among it, on to its Throw with no jump between: a whole function has no counts.)
                    auto throws = [&](size_t i) {
                        for (; i < r.ins.size(); i++) {
                            const Op op = r.ins[i].op;
                            if (op == Op::Throw) return true;
                            if (op == Op::Jump || op == Op::Loop || op == Op::Return || op == Op::JumpIfFalse || op == Op::RJumpIfFalse) return false;
                        }
                        return false;
                    };
                    bool only = true;
                    for (size_t i = 0; i < r.ins.size() && only; i++)
                        if (r.in[i].known && r.results[i].island && !r.results[i].ends && r.perRound(i) != 0 && r.ins[i].op != Op::Const &&
                            r.ins[i].op != Op::MoveK && !throws(i))
                            only = false;
                    if (only) {
                        constantsLooked = true;
                        continue;
                    }
                }
                // (Dumped: what it would leave to the VM, 2026-12-03.)
                if (dumping)
                    for (size_t i = 0; i < r.ins.size(); i++)
                        if (r.in[i].known && r.results[i].island) std::fprintf(stderr, "  the VM's: %s at %u\n", opName(r.ins[i].op), r.ins[i].at);
                r.waitForCallees();
                refuse("too little done between what the VM does");
            }
            // (Only where the first look left such a constant to the VM, 0.9.50297: a region with none is the same either way, and analysing
            // each twice made the layout benches 6 to 22% slower on intel, layout_cached_values's regions 3.0 ms of analysis to 5.3.)
            if (r.constantsVm && r.constantsMet) {
                constantsLooked = true;
                continue;
            }
            r.lookAtListsOnce();
            r.allowRoom();
            r.findLive();
            static const bool ahead = [] {
                const char* asked = std::getenv("WW_NATIVE_TEMPLATES");
                return asked == nullptr || std::string(asked) != "0";
            }();
            if (ahead) {
                r.makeAhead();
                if (r.templates > 0) r.findLive();
            }
            if (r.twoItemsAtOnce()) r.findLive();
            r.jumpsOnNot();
            r.markFlag();
            r.threadFlagJumps();
            r.renameValues();
            r.findLive();
            if (r.fuseFlagJumps()) r.findLive();
            if (r.rotateLoops()) r.findLive();
            if (r.foldConstants()) {
                r.findLive();
                if (r.dropUnwantedConstants()) r.findLive();
            }
            lap(2);
            // (Each part timed for WW_TIME_NATIVE: colouring, spilling, liveness again, the code made.)
            auto part = [&](int k, auto&& work) {
                const auto s0 = std::chrono::steady_clock::now();
                auto result = work();
                registerTimes[k] += std::chrono::duration<double>(std::chrono::steady_clock::now() - s0).count();
                return result;
            };
            // The SSA tier (emitter plan part S): given the region as it now is, where WW_SSA asks.
            // Made by it (a region that does not count what it runs), it is the one gone into, and
            // the first tier's is made too, kept behind it (WW_SSA=on): past its misses' limit, the
            // VM goes into that one (VM::nativeEnter). WW_SSA=only: the SSA tier's alone.
            std::vector<std::string> names;
            std::vector<std::pair<uint32_t, void*>> ways, behind;
            // A body described for callers alone (emitter plan part 7): kept, no code made.
            if (bodyOnly) {
                if (static const bool traceBodies = std::getenv("WW_TRACE_CALLS") != nullptr; traceBodies)
                    std::fprintf(stderr, "body only: %s (prologue %zu, bodies %zu, counting %d)\n", f.name.c_str(), r.prologue.size(), r.bodies.size(),
                                 r.counting ? 1 : 0);
                if (r.prologue.empty() && r.bodies.empty() && !r.counting && f.nativePlaceCount == 0) {  // (one with places: never in place, 0.9.50277)
                    auto described = std::make_shared<ssa::Region>(r.forSsa());
                    std::lock_guard<std::mutex> hold(bodyLock);
                    f.nativeBody = std::move(described);
                }
                break;
            }
            const bool bySsa = (ssa::mode() == ssa::Mode::On || ssa::mode() == ssa::Mode::Only || ssa::mode() == ssa::Mode::Compare) && !r.counting;
            const bool writesFrameOnly = r.frameOnly();
            std::shared_ptr<ssa::Region> described;
            if (bySsa) {
                described = std::make_shared<ssa::Region>(r.forSsa());
                ways = part(4, [&] { return ssa::make(*described, dumping, dumping ? &names : nullptr); });
            } else if (ssa::mode() != ssa::Mode::Off) {
                ssa::take(r.forSsa(), dumping);
            }
            const bool madeBySsa = !ways.empty();  // (else the first tier's, below)
            // A whole function's region that part 6's calls enter: its description kept, for callers' regions
            // to put the body in place (emitter plan part 7); none of its own put in place in it.
            if (madeBySsa && f.nativeCallable && ways[0].first == f.nativeCallHead && r.prologue.empty() && r.bodies.empty() && f.nativePlaceCount == 0) {
                std::lock_guard<std::mutex> hold(bodyLock);
                f.nativeBody = described;
            }
            static const bool splitBehind = std::getenv("WW_SPLIT_BEHIND") != nullptr;
            auto firstTier = [&] {
                // (Colouring, spilling and liveness again timed together, as part 0, for WW_TIME_NATIVE.)
                const bool given = part(0, [&] {
                    return r.allocate([&] {
                        spillCount++;
                        if (dumping) {
                            std::fprintf(stderr, "== %s: kept in their slots:", f.name.c_str());
                            for (const Reg& s : r.spilled) std::fprintf(stderr, " %d%s", s.slot, s.cls == CF ? "f" : "");
                            std::fprintf(stderr, "; in registers on the hot path only:");
                            for (const Reg& s : r.splitValues)
                                if (!r.spilled.count(s)) std::fprintf(stderr, " %d%s", s.slot, s.cls == CF ? "f" : "");
                            std::fprintf(stderr, "\n");
                        }
                    }, !madeBySsa || splitBehind);
                });
                if (!given) refuse("more values at once than registers, and none can be kept in its slot");
                lap(3);
                std::vector<std::string>* listed = dumping && ways.empty() ? &names : nullptr;
                if (listed != nullptr) names.clear();
                return part(3, [&] { return make(r, listed); });
            };
            if (ways.empty()) {
                ways = firstTier();
            } else if (ssa::mode() == ssa::Mode::On || ssa::mode() == ssa::Mode::Compare) {
                try {
                    behind = firstTier();
                } catch (const std::exception&) {  // (the first tier's refused: the SSA tier's alone)
                }
            }
            if (ways.empty()) break;
            uint32_t* misses = new uint32_t(0);  // kept as the region's code is, for as long as the program runs
            // (Its own: the VM goes into it once the SSA tier's are past their limit.)
            uint32_t* missesBehind = behind.empty() ? nullptr : new uint32_t(0);
            for (size_t w = 0; w < ways.size(); w++)
                out.push_back(FunctionProto::NativeRegion{ways[w].first, ways[w].second, misses, w == 0, !r.prologue.empty(), r.counts, writesFrameOnly, missesBehind, madeBySsa});
            if (!behind.empty()) {
                for (size_t w = 0; w < behind.size(); w++)
                    out.push_back(FunctionProto::NativeRegion{behind[w].first, behind[w].second, missesBehind, w == 0, !r.prologue.empty(), r.counts, writesFrameOnly});
            }
            made.push_back(c);
            if (dumping) {
                int islands = 0;
                for (size_t i = 0; i < r.ins.size(); i++) islands += r.in[i].known && r.results[i].island ? 1 : 0;
                std::fprintf(stderr, "== %s: a region of %zu instructions at %u, %zu ways in, %d the VM's, %zu steps%s:\n  ", f.name.c_str(),
                             r.ins.size(), r.ins[0].at, ways.size(), islands, names.size(),
                             r.counting ? ", counting" : !seen.runs.empty() ? (", made again from " + std::to_string(seen.rounds) + " times round").c_str() : "");
                for (const std::string& s : names) std::fprintf(stderr, "%s ", s.c_str());
                std::fprintf(stderr, "\n");
                for (size_t i = 0; i < r.ins.size(); i++)
                    if (r.in[i].known && r.results[i].island) std::fprintf(stderr, "  the VM's: %s at %u\n", opName(r.ins[i].op), r.ins[i].at);
                // Each instruction: where it is, the stack's top as it starts, and its steps (a
                // step's slots, and where it leaves or jumps).
                for (size_t i = 0; i < r.ins.size(); i++) {
                    std::fprintf(stderr, "  %4u %-16s top %d%s:", r.ins[i].at, opName(r.ins[i].op), r.in[i].known ? r.in[i].top : -1,
                                 r.in[i].known && r.results[i].island ? " (VM's)" : "");
                    if (r.in[i].known)
                        for (const LOp& l : r.results[i].ops)
                            std::fprintf(stderr, " %s[%lld,%lld%s%s]", l.stem.c_str(), static_cast<long long>(l.slot), static_cast<long long>(l.slot2),
                                         l.exit >= 0 ? (" exit" + std::to_string(l.exit)).c_str() : "", l.jumpExit >= 0 ? (" jexit" + std::to_string(l.jumpExit)).c_str() : "");
                    std::fprintf(stderr, "\n");
                }
                std::fprintf(stderr, "  lists read as ints:");
                for (int s : intLists) std::fprintf(stderr, " %d", s);
                std::fprintf(stderr, "; slots written where they meet memory:");
                for (int s : memorySlots) std::fprintf(stderr, " %d", s);
                std::fprintf(stderr, "\n");
            }
        } catch (const std::exception& e) {
            const size_t had = intLists.size() + memorySlots.size();
            intLists.insert(r.wantInts.begin(), r.wantInts.end());
            memorySlots.insert(r.wantMemory.begin(), r.wantMemory.end());
            memorySlots.insert(r.boolsMeet.begin(), r.boolsMeet.end());
            if (attempt < attempts - 1 && intLists.size() + memorySlots.size() > had) continue;
            // A short loop kept in a whole function's region that the VM does some of: left out after all.
            // (Or in a loop's, 0.9.50371, where that is long already.)
            if (attempt < attempts - 1 && (r.function || !leftOut.empty()) && r.vmLoop.first >= 0 &&
                leftOut.emplace(c.first + r.vmLoop.first, c.first + r.vmLoop.second).second) {
                if (dumping) std::fprintf(stderr, "== %s: the loop at %u left out of the function's region: %s\n", f.name.c_str(),
                                          all[static_cast<size_t>(c.first + r.vmLoop.first)].at, e.what());
                continue;
            }
            refusals++;
            if (dumping) {
                std::fprintf(stderr, "== %s: no region for the loop at %u: %s\n", f.name.c_str(), all[static_cast<size_t>(c.first)].at, e.what());
                for (size_t i = 0; i < r.results.size() && i < r.in.size(); i++)
                    if (r.in[i].known && r.results[i].island) std::fprintf(stderr, "  the VM's: %s at %u\n", opName(r.ins[i].op), r.ins[i].at);
            }
        }
        break;
        }
    }
}

// Where a function's loops start, found as its run code is finished: their regions are made the
// first time one of them starts (VM::nativeFirst).
bool findLoops(FunctionProto& f) {
    if (!enabled()) return false;
    {
        static const bool wholeFunctions = [] {
            const char* asked = std::getenv("WW_NATIVE_FUNCTIONS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        // WW_NATIVE_FUNCTIONS_ONLY=a,b: whole-function regions for those functions alone, to find
        // which one a fault is in.
        static const std::string only = [] {
            const char* asked = std::getenv("WW_NATIVE_FUNCTIONS_ONLY");
            return asked == nullptr ? std::string() : "," + std::string(asked) + ",";
        }();
        const bool chosen = only.empty() || only.find("," + f.name + ",") != std::string::npos;
        std::unordered_map<uint32_t, int> index;
        const std::vector<Ins> all = readRun(f, &index);
        int fh = wholeFunctions && chosen ? functionHeadOf(f, all, index) : -1;
        // Not at a parameter's MOVE_S back after its CHECK_PARAM (GET_LOCAL p, R_GET_GLOBAL, CHECK_PARAM, MOVE_S p),
        // which reads what the prologue left on the stack, where a call from native code leaves nothing: past it
        // (and its SET_TOP), 2026-12-03 (toww's isCurrent).
        // (Its GET_LOCAL p may be a MOVE_S t p, the register translator's for a second such parameter: 2026-12-04,
        // toww's carryInFor(type, flags).)
        const auto paramLoad = [](const Ins& l, const Ins& back) {
            return l.op == Op::GetLocal || (l.op == Op::MoveS && back.op == Op::MoveS && u8(l, 0) == u8(back, 1) && u8(l, 1) == u8(back, 0));
        };
        if (fh >= 3 && static_cast<size_t>(fh) + 1 < all.size() && all[static_cast<size_t>(fh)].op == Op::MoveS &&
            all[static_cast<size_t>(fh) - 1].op == Op::CheckParam && all[static_cast<size_t>(fh) - 2].op == Op::RGetGlobal &&
            paramLoad(all[static_cast<size_t>(fh) - 3], all[static_cast<size_t>(fh)])) {
            fh++;
            if (static_cast<size_t>(fh) + 1 < all.size() && all[static_cast<size_t>(fh)].op == Op::SetTop) fh++;
        }
        const int last = fh >= 0 ? lastOwnWithReturn(f, all, index) : -1;
        // WW_TRACE_HEADS=Class.method (or *): where its whole region would start, and its first instructions, each a region's
        // or not (2026-12-07: toww's LineList.mayHaveCode had none, never said why).
        if (static const char* const heads = std::getenv("WW_TRACE_HEADS"); heads != nullptr && (f.name == heads || std::strcmp(heads, "*") == 0)) {
            std::fprintf(stderr, "head of %s: %d, last own with a return %d:", f.name.c_str(), fh >= 0 ? static_cast<int>(all[static_cast<size_t>(fh)].at) : -1,
                         last >= 0 ? static_cast<int>(all[static_cast<size_t>(last)].at) : -1);
            for (size_t i = 0; i < all.size() && i < 12; i++) std::fprintf(stderr, " %s@%u%s", opName(all[i].op), all[i].at, mayDo(f, all[i]) ? "" : "(VM)");
            std::fprintf(stderr, "\n");
        }
        if (fh >= 0 && last > fh) {
            f.nativeCallHead = all[static_cast<size_t>(fh)].at;
            for (int i = fh; i <= last; i++)
                if (all[static_cast<size_t>(i)].op == Op::Return || all[static_cast<size_t>(i)].op == Op::ReturnInit)
                    f.nativeReturns.push_back(all[static_cast<size_t>(i)].at);
            if (f.nativeReturns.empty()) f.nativeCallHead = UINT32_MAX;
        }
        // Whether a call from native code may enter its whole region past its prologue itself
        // (emitter plan part 6): every argument given (no default to fill in), no type arguments,
        // and before its head nothing but checks of its parameters (of a type CHECK_LOCAL tells
        // quickly, which the caller proves its arguments pass, so that skipping it changes
        // nothing) and ENTER_PLACES of no places.
        // (2026-12-03, toww's runFast: a default argument's code skipped, as the caller gives them all; a parameter of
        // a class's type, its argument's class checked by the caller.)
        static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
        // (One given where its result goes too, a value type's (kTakesDestination), 2026-12-08: native code passes it on,
        // RegionContext::dest. WW_DEST_VM=1: not callable, as before.)
        static const bool destVm = std::getenv("WW_DEST_VM") != nullptr;
        // (And one with places, 0.9.50277: given them by its caller past its own, CallInfo::placeCount.)
        const uint8_t typeArgsLeft = calleePlacesVm() ? f.typeArgs : static_cast<uint8_t>(f.typeArgs & ~kHasPlaces);
        const bool plainTypeArgs = typeArgsLeft == 0 || (!destVm && typeArgsLeft == kTakesDestination);
        if (traceCalls && f.nativeCallHead == UINT32_MAX)
            std::fprintf(stderr, "not callable: %s: no head (%d, last %d)\n", f.name.c_str(), fh, last);
        else if (traceCalls && !(plainTypeArgs && f.quickArity == f.arity && f.quickFewest <= f.arity && f.arity <= native::kNativeCallArgs && f.varargIndex < 0))
            std::fprintf(stderr, "not callable: %s: type args %d, quick arity %d, fewest %d, arity %d, vararg %d\n", f.name.c_str(), static_cast<int>(f.typeArgs),
                         static_cast<int>(f.quickArity), static_cast<int>(f.quickFewest), static_cast<int>(f.arity), static_cast<int>(f.varargIndex));
        if (f.nativeCallHead != UINT32_MAX && plainTypeArgs && f.quickArity == f.arity && f.quickFewest <= f.arity && f.arity <= native::kNativeCallArgs &&
            f.varargIndex < 0) {
            bool plain = true;
            std::vector<std::pair<uint16_t, uint8_t>> checks;
            std::vector<FunctionProto::ClassParam> classes;
            std::vector<std::pair<uint16_t, Value>> defaults;
            uint8_t placeCount = 0;
            // A parameter the function takes as its own (OWN_LOCAL p: a Ref to a value kept elsewhere copied): nothing
            // to do where p is a parameter of a class's type, whose argument the caller checks to be an object of that
            // class or null (argClasses, in ncall, ncallv and inl alike), never a Ref (0.9.50277: layout_cached_values'
            // Node.layout(area : Rectangle), `bounds = area`, not callable, each leaf's call from the VM going into its
            // native code only to return). Once measured no faster (layout_cached_values 1.010 with it; owned_calls 0.998), as its
            // calls were the VM's still: a WITH_PLACE for the argument's own call taken as the call's (prefixOfArgument), and a value
            // type's argument checked to be an instance (CallInfo::valueArgs). With those, 0.9.50277: owned_calls 0.040 -> 0.016 s, its
            // 6M ways out ~2,000. On; WW_OWNED_PARAMS=0: off, as before.
            static const bool ownedVm = std::getenv("WW_OWNED_PARAMS") != nullptr && std::string(std::getenv("WW_OWNED_PARAMS")) == "0";
            std::vector<uint16_t> owned;
            for (int i = 0; i < fh && plain; i++) {
                const Ins& x = all[static_cast<size_t>(i)];
                if (x.op == Op::EnterPlaces && x.o[0] == 0) continue;
                if (x.op == Op::OwnLocal && !ownedVm && u16(x, 0) >= 1 && u16(x, 0) <= f.arity) {
                    owned.push_back(u16(x, 0));
                    continue;
                }
                if (x.op == Op::EnterPlaces && !calleePlacesVm()) {
                    placeCount = x.o[0];
                    continue;
                }
                const uint8_t type = x.op == Op::CheckLocal ? x.o[4] : 0;
                if (x.op == Op::CheckLocal && (type == kTypeInt || type == kTypeFloat || type == kTypeBool || (type == kTypeNumber && !numberParamsVm()))) {
                    checks.emplace_back(u16(x, 0), type);
                    continue;
                }
                // A parameter of a built-in type kept in an object (2026-12-03, toww's `bus.matches(addr, bytes)`):
                // its argument's ObjType checked by the caller, as a class's (no global: kNoGlobal).
                if (x.op == Op::CheckLocal && objTypeOfParam(type) >= 0) {
                    classes.push_back(FunctionProto::ClassParam{u16(x, 0), type, FunctionProto::ClassParam::kNoGlobal});
                    continue;
                }
                // A default argument's: its value worked out only where the argument is not given, which a call from
                // native code always gives (on to where DEFAULT_ARG goes then).
                if (x.op == Op::DefaultArg) {
                    const auto to = index.find(static_cast<uint32_t>(i32(x, 2)));
                    if (to != index.end() && to->second > i && to->second <= fh) {
                        // (One a constant of no object, its value put there, MOVE_S p and perhaps SET_TOP: kept for a call
                        // giving fewer arguments.)
                        if (to->second - i >= 3 && to->second - i <= 4) {
                            const Ins& v = all[static_cast<size_t>(i) + 1];
                            const Ins& m = all[static_cast<size_t>(i) + 2];
                            Value d;
                            bool simple = true;
                            if (v.op == Op::False || v.op == Op::True) d = Value::boolean(v.op == Op::True);
                            else if (v.op == Op::Null) d = Value::null();
                            else if (v.op == Op::Const && u16(v, 0) < f.constants.size() && !f.constants[u16(v, 0)].isObj()) d = f.constants[u16(v, 0)];
                            else simple = false;
                            if (simple && m.op == Op::MoveS && u8(m, 0) == u16(x, 0) &&
                                (to->second - i == 3 || all[static_cast<size_t>(i) + 3].op == Op::SetTop))
                                defaults.emplace_back(u16(x, 0), d);
                        }
                        // (Or the register form, MOVE_K p k, 0.9.50277: Font.width's `scale : Number = 1`, so that a call giving
                        // the text alone, `font.width(text)`, was the VM's. WW_DEFAULT_MOVEK_VM=1: as before.)
                        static const bool moveKVm = std::getenv("WW_DEFAULT_MOVEK_VM") != nullptr;
                        if (!moveKVm && to->second - i == 2) {
                            const Ins& m = all[static_cast<size_t>(i) + 1];
                            if (m.op == Op::MoveK && u8(m, 0) == u16(x, 0) && u8(m, 1) < f.constants.size() && !f.constants[u8(m, 1)].isObj())
                                defaults.emplace_back(u16(x, 0), f.constants[u8(m, 1)]);
                        }
                        i = to->second - 1;
                        continue;
                    }
                }
                // A parameter of a class's type: GET_LOCAL p, its class read from a global, CHECK_PARAM, MOVE_S p back
                // (and SET_TOP).
                if ((x.op == Op::GetLocal || x.op == Op::MoveS) && i + 3 < fh) {
                    const Ins& g = all[static_cast<size_t>(i) + 1];
                    const Ins& c = all[static_cast<size_t>(i) + 2];
                    const Ins& m = all[static_cast<size_t>(i) + 3];
                    const uint8_t t = c.op == Op::CheckParam ? u8(c, 2) : 0;
                    const uint16_t p = x.op == Op::GetLocal ? u16(x, 0) : u8(x, 1);
                    if (paramLoad(x, m) && g.op == Op::RGetGlobal && c.op == Op::CheckParam && (t & kTypeMask) == kTypeInstance &&
                        m.op == Op::MoveS && u8(m, 0) == p && u8(m, 1) + 1 == u8(g, 0)) {
                        classes.push_back(FunctionProto::ClassParam{p, t, u16(g, 3)});
                        i += 3;
                        if (i + 1 < fh && all[static_cast<size_t>(i) + 1].op == Op::SetTop) i++;
                        continue;
                    }
                }
                // (Or of a class nested in another, 0.9.50277: GET_LOCAL p, R_GET_GLOBAL the outer class, GET_OWN the name, CHECK_PARAM,
                // MOVE_S p: GridPane.place's `cell : Cell`, not callable, and every GridPane.layout's call of it the VM's.)
                if (!Region::nestedVm() && (x.op == Op::GetLocal || x.op == Op::MoveS) && i + 4 < fh) {
                    const Ins& g = all[static_cast<size_t>(i) + 1];
                    const Ins& o = all[static_cast<size_t>(i) + 2];
                    const Ins& c = all[static_cast<size_t>(i) + 3];
                    const Ins& m = all[static_cast<size_t>(i) + 4];
                    const uint8_t t = c.op == Op::CheckParam ? u8(c, 2) : 0;
                    const uint16_t p = x.op == Op::GetLocal ? u16(x, 0) : u8(x, 1);
                    const ObjString* const name = o.op == Op::GetOwn && u16(o, 0) < f.constants.size() && f.constants[u16(o, 0)].isObjType(ObjType::String)
                                                      ? asString(f.constants[u16(o, 0)])
                                                      : nullptr;
                    if (paramLoad(x, m) && g.op == Op::RGetGlobal && name != nullptr && c.op == Op::CheckParam && (t & kTypeMask) == kTypeInstance &&
                        m.op == Op::MoveS && u8(m, 0) == p && u8(m, 1) + 1 == u8(g, 0)) {
                        FunctionProto::ClassParam cp{p, t, u16(g, 3)};
                        cp.nested = name;
                        classes.push_back(cp);
                        i += 4;
                        if (i + 1 < fh && all[static_cast<size_t>(i) + 1].op == Op::SetTop) i++;
                        continue;
                    }
                }
                plain = false;
                if (traceCalls) std::fprintf(stderr, "not callable: %s: %s at %u in its prologue (its head at %u)\n", f.name.c_str(), opName(x.op), x.at, f.nativeCallHead);
            }
            for (const uint16_t p : owned) {
                if (!plain) break;
                const bool checked = std::any_of(classes.begin(), classes.end(), [&](const FunctionProto::ClassParam& c) {
                    return c.slot == p && c.global != FunctionProto::ClassParam::kNoGlobal;
                });
                if (!checked) {
                    plain = false;
                    if (traceCalls) std::fprintf(stderr, "not callable: %s: OWN_LOCAL of %u, a parameter whose class is not checked\n", f.name.c_str(), p);
                }
            }
            if (plain) {
                f.nativeCallable = true;
                f.nativePlaceCount = placeCount;
                f.nativeParamChecks = std::move(checks);
                f.nativeClassParams = std::move(classes);
                f.nativeDefaults = std::move(defaults);
                // The type its returns are checked to be, where each RETURN has a CHECK_RETURN of one type
                // just before it (int, float or bool).
                uint8_t returned = 0;
                bool same = true;
                for (int i = fh; i <= last && same; i++) {
                    if (all[static_cast<size_t>(i)].op != Op::Return) continue;
                    const Ins* before = i > 0 ? &all[static_cast<size_t>(i) - 1] : nullptr;
                    // (Or a bool written out, `return false`, which the compiler does not check: 2026-12-03, toww's
                    // physMatches, whose callers checked its answer as the VM's.)
                    const uint8_t type = before != nullptr && before->op == Op::CheckReturn                          ? before->o[0]
                                         : before != nullptr && (before->op == Op::True || before->op == Op::False) ? kTypeBool
                                                                                                                   : f.resultType;
                    // (Or none, where the compiler proved it of the type the function was declared to return: resultType,
                    // 2026-12-04, typed fib's.)
                    if ((type != kTypeInt && type != kTypeFloat && type != kTypeBool) || (returned != 0 && type != returned)) same = false;
                    returned = type;
                }
                if (same) f.nativeReturnType = returned;
                // A value it has just made at each return, of the class one global holds (0.9.50277: Ball.moved's `return
                // Ball(...)`, whose callers read its fields after the call as of a class not known, getpf, which missed on the
                // box each time): WITH_FRAME_DESTINATION, CALL or R_CALL, R_GET_GLOBAL, CHECK_RETURN, RETURN.
                // WW_RETURN_VALUE_GUESS=0: none.
                static const bool valueGuess = native::onUnlessZero("WW_RETURN_VALUE_GUESS");
                uint32_t global = UINT32_MAX;
                bool made = valueGuess;
                for (int i = fh; i <= last && made; i++) {
                    if (all[static_cast<size_t>(i)].op != Op::Return) continue;
                    if (i < 4) {
                        made = false;
                        break;
                    }
                    const Ins& check = all[static_cast<size_t>(i) - 1];
                    const Ins& g = all[static_cast<size_t>(i) - 2];
                    const Ins& call = all[static_cast<size_t>(i) - 3];
                    const Ins& dest = all[static_cast<size_t>(i) - 4];
                    // (Or any value of that class its CHECK_RETURN, a class type that takes no null, lets by, 0.9.50277: Component.sizes's
                    // `return sizesCache`, the Ref GET_OWN_REF gives; the callers' reads check it, valpf, refsub. WW_RETURN_CHECKED_GUESS=0: not.)
                    static const bool checkedGuess = native::onUnlessZero("WW_RETURN_CHECKED_GUESS");
                    made = check.op == Op::CheckReturn && g.op == Op::RGetGlobal &&
                           (((call.op == Op::Call || call.op == Op::RCall) && dest.op == Op::WithFrameDestination) || (checkedGuess && check.o[0] == kTypeInstance)) &&
                           (global == UINT32_MAX || global == u16(g, 3));
                    global = u16(g, 3);
                }
                if (made && global < UINT16_MAX) f.nativeReturnGlobal = static_cast<uint16_t>(global);
            }
        }
    }
    for (size_t at = 0; at < f.run.size();) {
        const char* name = nullptr;
        const size_t size = runSize(f.run, at + kThreaded, name);
        if (opAt(f.run.data() + at + kThreaded) == Op::Loop) {
            int32_t target;
            std::memcpy(&target, f.run.data() + at + kThreaded + kOpBytes, 4);
            if (target >= 0 && static_cast<size_t>(target) <= at &&
                std::find(f.nativeHeads.begin(), f.nativeHeads.end(), static_cast<uint32_t>(target)) == f.nativeHeads.end())
                f.nativeHeads.push_back(static_cast<uint32_t>(target));
        }
        at += kThreaded + size;
    }
    f.nativeArrivals.assign(f.nativeHeads.size(), 0);
    f.nativeClassRemakes.assign(f.nativeHeads.size(), 0);
    return !f.nativeHeads.empty() || f.nativeCallHead != UINT32_MAX;
}

// What the program holds, taken for `f`'s regions on the core running it, before they are made
// (2026-11-17, background-plan.html): the frame's live slots and the globals as they are, and
// what the making reads of the objects in them, followed as the function's code may follow
// them: a list's first item (a list of values), an iterator's source, an object's fields of
// the names among its constants. At most kSeenObjects objects are read so; one past that is
// known as nothing (its region guesses less).
constexpr size_t kSeenObjects = 4096;
constexpr int kSeenDepth = 12;

std::unique_ptr<NativeSeen> takeSeen(const FunctionProto& f, const Value* frame, int frameSlots, const Value* globals, size_t globalCount,
                                     NoMemberFn noMember, const void* vm, const Value* upvalues, size_t upvalueCount) {
    auto made = std::make_unique<NativeSeen>();
    const auto started = std::chrono::steady_clock::now();
    NativeSeen& s = *made;
    // The places' caches, once, for every pass of the making (B84).
    if (f.caches != nullptr) {
        s.caches.resize(f.cacheCount);
        for (size_t c = 0; c < f.cacheCount; c++) s.caches[c] = f.caches[c].load(std::memory_order_relaxed);
    }
    // The classes each method call met (emitter plan part 7.1), found by their numbers while the VM
    // waits (a class freed takes its number out), kept as roots while the making reads them.
    if (const FunctionProto::CallClasses* all = f.callClasses.at.load(std::memory_order_acquire); all != nullptr)
        for (uint32_t c = 0; c < f.cacheCount; c++) {
            const uint64_t ids = all[c].ids.load(std::memory_order_relaxed), counts = all[c].counts.load(std::memory_order_relaxed);
            if (ids == 0) continue;
            if ((ids >> 63) != 0) {
                s.manyClasses.insert(c);
                if (const std::atomic<uint16_t>* set = all[c].many.load(std::memory_order_acquire); set != nullptr) {
                    std::vector<const ObjClass*>& met = s.manyClassesMet[c];
                    for (uint32_t k = 0; k < FunctionProto::CallClasses::kManyClasses; k++) {
                        const uint16_t id = set[k].load(std::memory_order_relaxed);
                        ObjClass* const cls = id != 0 ? classesByCallId[id].load(std::memory_order_acquire) : nullptr;
                        if (cls == nullptr) continue;
                        met.push_back(cls);
                        s.roots.push_back(Value::object(cls));
                    }
                }
            }
            std::vector<NativeSeen::CallClass> met;
            for (int k = 0; k < 4; k++) {
                const uint32_t id = static_cast<uint32_t>((ids >> (16 * k)) & 0x7FFF);
                ObjClass* const cls = id != 0 ? classesByCallId[id].load(std::memory_order_acquire) : nullptr;
                if (cls == nullptr) continue;
                met.push_back(NativeSeen::CallClass{cls, static_cast<uint32_t>((counts >> (16 * k)) & 0xFFFF)});
                s.roots.push_back(Value::object(cls));
            }
            std::stable_sort(met.begin(), met.end(), [](const NativeSeen::CallClass& a, const NativeSeen::CallClass& b) { return a.count > b.count; });
            if (!met.empty()) s.callClasses[c] = std::move(met);
        }
    // What the function's code reads: fields by name (GetProp, GetOwn: the slow ways of the R
    // instructions too), globals, bare names (GetImplicit, InvokeImplicit).
    std::vector<const ObjString*> names, bare;
    std::vector<int> read;
    auto nameAt = [&](int k) -> const ObjString* {
        return k >= 0 && static_cast<size_t>(k) < f.constants.size() && f.constants[static_cast<size_t>(k)].isObjType(ObjType::String)
                   ? asString(f.constants[static_cast<size_t>(k)])
                   : nullptr;
    };
    auto add = [](std::vector<const ObjString*>& to, const ObjString* name) {
        if (name != nullptr && std::find(to.begin(), to.end(), name) == to.end()) to.push_back(name);
    };
    for (const Ins& x : readRun(f, nullptr)) {
        if (x.op == Op::GetProp || x.op == Op::GetOwn) add(names, nameAt(u16(x, 0)));
        if (x.op == Op::RGetGlobal) read.push_back(u16(x, 3));
        if (x.op == Op::GetImplicit || x.op == Op::InvokeImplicit) {
            read.push_back(u16(x, 2));
            add(bare, nameAt(u16(x, 0)));
        }
    }
    std::unordered_set<const Obj*> met;
    auto keep = [&](const Obj* o) {
        if (o != nullptr) s.roots.push_back(Value::object(const_cast<Obj*>(o)));
    };
    std::function<void(const Value&, int)> follow = [&](const Value& v, int depth) {
        const bool ref = v.kind == ValueKind::Ref && v.refDepth == 0 && v.refOffset == 0;
        if ((v.kind != ValueKind::Obj && !ref) || v.as.obj == nullptr) return;
        Obj* const o = v.as.obj;
        if (met.size() >= kSeenObjects || !met.insert(o).second) return;
        // (Not a frame's place (0.9.50297): no object the collector keeps, and gone with its fiber while the build may wait; its class
        // and type kept below, all the region reads of it. Marked as a root after its fiber ended: ASan's use-after-free, glob_cases.)
        if (o->type != ObjType::Places) s.roots.push_back(v);
        switch (o->type) {
            case ObjType::List: {
                const ObjList* const l = static_cast<const ObjList*>(o);
                NativeSeen::List& seen = s.lists[o];
                seen.store = l->store();
                seen.packed = l->packed();
                seen.size = l->size();
                if (l->packed()) {
                    const PackedItems& p = *l->pack;
                    seen.nullable = p.nullable;
                    seen.narrow = p.narrow;
                    seen.itemClass = p.itemClass;
                    seen.itemType = p.itemType;
                    seen.typeSlot = p.typeSlot;
                    seen.width = p.width;
                    keep(p.itemClass);
                    keep(p.itemType);
                } else if (seen.size > 0) {
                    seen.first = l->values()[0];
                    if (depth < kSeenDepth) follow(seen.first, depth + 1);
                }
                break;
            }
            case ObjType::Iterator: {
                if (ref) break;
                const Value source = static_cast<const ObjIterator*>(o)->source;
                s.iterated[o] = source;
                if (depth < kSeenDepth) follow(source, depth + 1);
                // (Over a map's values: the first it holds, 0.9.50277.)
                if (source.isObjType(ObjType::Set)) {
                    const ObjSet* const view = static_cast<const ObjSet*>(source.as.obj);
                    if (view->values && view->viewOf != nullptr)
                        for (const ValueMap::Entry& e : view->viewOf->map.entries())
                            if (e.live) {
                                s.iteratedValue[o] = e.value;
                                if (depth < kSeenDepth) follow(e.value, depth + 1);
                                break;
                            }
                }
                break;
            }
            case ObjType::Instance: {
                if (ref) break;
                const ObjInstance* const inst = static_cast<const ObjInstance*>(o);
                NativeSeen::Instance& seen = s.instances[o];
                seen.shape = inst->shape;
                seen.slotsStart = inst->slotsStart;
                const size_t end = inst->slotsStart + static_cast<size_t>(inst->fieldCount) * sizeof(Value);
                seen.bytes.assign(reinterpret_cast<const uint8_t*>(inst), reinterpret_cast<const uint8_t*>(inst) + end);
                keep(inst->cls);
                // Every field's object kept (a cache may say any is read), those named followed.
                for (uint32_t k = 0; k < inst->fieldCount; k++)
                    if (inst->fields()[k].kind == ValueKind::Obj || inst->fields()[k].kind == ValueKind::Ref) s.roots.push_back(inst->fields()[k]);
                for (const ObjString* name : names) {
                    const int64_t slot = inst->fieldIndex(name);
                    if (slot < 0) continue;
                    seen.slots.emplace_back(name, slot);
                    if (depth < kSeenDepth) follow(inst->fields()[slot], depth + 1);
                }
                break;
            }
            case ObjType::Places: {
                const ObjPlace* const p = static_cast<const ObjPlace*>(o);
                s.places[o] = NativeSeen::Place{p->type, p->cls};
                keep(p->cls);
                keep(p->type);
                break;
            }
            case ObjType::Value:
                if (!ref) keep(static_cast<const ObjValue*>(o)->cls);
                break;
            default:
                break;
        }
    };
    const int live = frame == nullptr ? 0 : std::max(0, std::min(frameSlots, f.nativeContextSlot > 0 ? f.nativeContextSlot : f.maxStack));
    s.frame.assign(frame, frame + live);
    s.frameSmall.assign(static_cast<size_t>(live), nullptr);
    s.frameValue.assign(static_cast<size_t>(live), nullptr);
    for (int k = 0; k < live; k++) {
        const Value& v = frame[k];
        if (v.isSmall()) {
            s.frameSmall[static_cast<size_t>(k)] = smallClassOf(v);
            keep(smallClassOf(v));
        } else if (v.isObjType(ObjType::Value) || (v.isRef() && v.as.obj != nullptr && v.as.obj->type == ObjType::Instance)) {
            const ObjClass* const held = classOf(v);
            s.frameValue[static_cast<size_t>(k)] = held;
            keep(held);
        }
        follow(v, 0);
    }
    // The globals all, as they are; those the function reads (RGetGlobal, GetImplicit,
    // InvokeImplicit) followed.
    s.globals.assign(globals, globals + globalCount);
    // Each kept while the build holds them (0.9.50297): the program goes on as the regions are made, a global changed and what it
    // held collected, and shapeValueClass (any global) and globalSeen (a callee's too) read them (the builder's use-after-free under
    // ASan, Snippy's glob_cases: about 1 run in 25 a crash, since 0.9.50275 or before).
    for (size_t k = 0; k < globalCount; k++) {
        const Value& v = globals[k];
        if (v.kind == ValueKind::Obj && v.as.obj != nullptr) s.roots.push_back(v);
    }
    for (const int k : read)
        if (static_cast<size_t>(k) < globalCount) follow(globals[k], 0);
    // The static vals of the classes among those, by the names the function reads (0.9.50371: staticVal): set for good, no lazy one still
    // to be worked out, none kept from some code, the class's statics made.
    for (const int k : read) {
        if (static_cast<size_t>(k) >= globalCount || !globals[k].isObjType(ObjType::Class)) continue;
        const ObjClass* const cls = asClass(globals[k]);
        if (std::any_of(s.statics.begin(), s.statics.end(), [&](const NativeSeen::Static& had) { return had.cls == cls; })) continue;
        bool made = true;
        for (const ObjClass* up = cls; up != nullptr; up = up->super) made = made && up->staticInit == nullptr;
        if (!made) continue;
        for (const ObjString* name : names) {
            const ObjClass* from = cls;
            while (from != nullptr && from->statics.find(name) == nullptr) from = from->super;
            if (from == nullptr) continue;
            const Value v = *from->statics.find(name);
            // (Another constructor of the class's, `Color(k, 2, 3)` of ints: kept as a static function under a name of the compiler's own,
            // `<constructor 1>`, which no program can assign over.)
            if (v.isObjType(ObjType::Closure) && from == cls && name->utf8().rfind("<constructor", 0) == 0) {
                s.statics.push_back(NativeSeen::Static{cls, name, v});
                s.roots.push_back(v);
                follow(v, 0);
                continue;
            }
            const Value* const at = from->staticIndex.find(name);
            if (at == nullptr || !at->isInt() || at->as.i < 0 || static_cast<size_t>(at->as.i) >= from->staticDeclared.size()) continue;
            if (!from->staticDeclared[static_cast<size_t>(at->as.i)].isVal || v.kind == ValueKind::Undefined || v.kind == ValueKind::Ref ||
                v.kind == ValueKind::EnumName || cls->staticAccessMarks.find(name) != nullptr || from->staticAccessMarks.find(name) != nullptr)
                continue;
            s.statics.push_back(NativeSeen::Static{cls, name, v});
            s.roots.push_back(v);
            if (v.isSmall()) keep(smallClassOf(v));
            follow(v, 0);
        }
    }
    // What the closure captures (0.9.50321), each kept and followed as a global the function reads is: a lambda's loop knows a captured
    // list, set or bytes as it knows a local (RGetUpvalue).
    s.upvalues.assign(upvalues, upvalues + upvalueCount);
    for (size_t k = 0; k < upvalueCount; k++) {
        const Value& v = upvalues[k];
        if (v.kind == ValueKind::Obj && v.as.obj != nullptr) s.roots.push_back(v);
        follow(v, 0);
    }
    // Whether each bare name is no member of the object the function runs on (noMemberHere).
    if (noMember != nullptr && live > 0 && (frame[0].isObjType(ObjType::Instance) || frame[0].isObjType(ObjType::Value))) {
        keep(frame[0].as.obj);
        for (const ObjString* name : bare) s.noMember.emplace_back(name, noMember(vm, f, name, frame[0]));
    }
    seenTime += std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
    seenObjects += static_cast<long>(met.size());
    return made;
}

// The functions whose whole regions were made calling `f` before it had a body (Region::bodyOf), taken where it has
// one now.
std::vector<FunctionProto*> takeBodyWaiters(FunctionProto& f) {
    std::vector<FunctionProto*> waiting;
    std::lock_guard<std::mutex> hold(bodyLock);
    // (Or, unless WW_WAIT_CALLEES=0, code of its own: a callee with a loop, which has no body, RanCode.startCovering;
    // 2026-12-05 trial.)
    static const bool codeWakes = native::onUnlessZero("WW_WAIT_CALLEES");
    if (f.nativeBody != nullptr || (codeWakes && std::atomic_ref<void*>(f.nativeCallCode).load(std::memory_order_acquire) != nullptr))
        waiting.swap(f.nativeBodyWaiters);
    return waiting;
}

// A class a table call (ncallv, CallInfo `info`) met with no place of its own in its table, given one while the program
// runs (2026-12-06: toww's executeOp's `op.op.execute(this)`, its table made from the six op classes met by then, met
// dozens more, and each of those the VM's call: executeOp left from under runFast's call on four calls in ten, was
// dropped as a callee, and runFast's call was the VM's at every guest instruction). Its method as planTable takes one:
// callable, of the call's arity, not dropped; its parameters' checks those the call's constants pass; its parameters
// of a class's type none, or those of the callee that gave the call its checks; its result of the kind the code after
// the call takes, where it takes one. Its place empty (two classes at one place: the first one's), written whole, its
// number last (released, read by native code with an acquire on ARM and in order on x86: no place read half made).
// Called by the VM that made the call as native code gives it control back (VM::nativeEnter), the code (and so its
// CallInfo) still held. False where it gave the class no place. WW_TABLE_FIXED=1: never asked.
bool fillCallTable(const void* info, uint16_t callId) {
    const CallInfo& c = *static_cast<const CallInfo*>(info);
    static const bool traceCalls = std::getenv("WW_TRACE_CALLS") != nullptr;
    if (callId == 0 || c.table == nullptr || c.method == nullptr) return false;
    const ObjClass* const cls = classesByCallId[callId].load(std::memory_order_acquire);
    if (cls == nullptr) return false;
    const Value* const found = cls->methods.find(static_cast<const ObjString*>(c.method));
    auto no = [&](const char* why) {
        if (traceCalls) std::fprintf(stderr, "table place not given: %s.%s, %s\n", cls->name->utf8().c_str(), static_cast<const ObjString*>(c.method)->utf8().c_str(), why);
        return false;
    };
    if (found == nullptr || !found->isObjType(ObjType::Closure)) return no("no such method");
    ObjClosure* const closure = asClosure(*found);
    FunctionProto& p = *const_cast<FunctionProto*>(closure->proto);
    if (!p.nativeCallable || p.arity != c.argc || p.nativeContextSlot <= 0 || p.nativeCallDropped != 0) return no("not callable from native code");
    if (p.nativePlaceCount != 0) return no("it has places (0.9.50277: a table call gives none)");
    CallTableEntry e;
    const Value* const constants = static_cast<const Value*>(c.constants);
    for (const auto& [slot, type] : p.nativeParamChecks) {
        if (slot < 1 || slot > c.argc) return no("a parameter's check not given");
        if (type == kTypeNumber) return no("a parameter of type Number (0.9.50277: checked by ncall alone)");
        const int k = slot - 1;
        const uint8_t kind = static_cast<uint8_t>(type == kTypeInt ? ValueKind::Int : type == kTypeFloat ? ValueKind::Float : ValueKind::Bool);
        const bool constant = (c.flags & (1 << k)) != 0;
        if (constant && static_cast<uint8_t>(constants[c.x[k]].kind) != kind) return no("a constant of another kind");
        e.kinds[k] = constant ? 0 : kind;
    }
    if (!p.nativeClassParams.empty()) {
        const auto* const from = static_cast<const FunctionProto*>(c.checksFrom);
        auto same = [](const FunctionProto::ClassParam& a, const FunctionProto::ClassParam& b) { return a.slot == b.slot && a.type == b.type && a.global == b.global && a.nested == b.nested; };
        if (from == nullptr || from->nativeClassParams.size() != p.nativeClassParams.size() ||
            !std::equal(p.nativeClassParams.begin(), p.nativeClassParams.end(), from->nativeClassParams.begin(), same))
            return no("other checks of its arguments' classes");
    }
    if (c.returned != 0) {
        const uint16_t k = p.nativeReturnType == kTypeInt ? kInt : p.nativeReturnType == kTypeFloat ? kFloat : p.nativeReturnType == kTypeBool ? kBool : 0;
        if (k != c.returned) return no("a result of another kind");
    }
    static std::mutex filling;
    std::lock_guard<std::mutex> hold(filling);
    CallTableEntry& place = const_cast<CallTableEntry&>(c.table[callId & c.tableMask]);
    if (std::atomic_ref<uint64_t>(place.id).load(std::memory_order_relaxed) != 0) return no("its place another class's");
    place.closure = closure;
    place.code = &p.nativeCallCode;
    place.made = &p.nativeCallsMade;
    place.dropped = &p.nativeCallDropped;
    place.upvalues = closure->upvalues.data();
    place.context = p.nativeContextSlot;
    place.end = p.nativeContextSlot + kNativeContextSlots;
    std::memcpy(place.kinds, e.kinds, sizeof place.kinds);
    std::atomic_ref<uint64_t>(place.id).store(callId, std::memory_order_release);
    if (traceCalls) std::fprintf(stderr, "table place given: %s.%s (number %u)\n", cls->name->utf8().c_str(), static_cast<const ObjString*>(c.method)->utf8().c_str(), callId);
    return true;
}

#if WW_NATIVE
const bool hooked = (findNativeLoops = &findLoops, makeNativeRegions = &makeRegions, takeNativeSeen = &takeSeen,
                     takeNativeBodyWaiters = &takeBodyWaiters, fillNativeCallTable = &fillCallTable, true);
#endif

}  // namespace

}  // namespace ww::native
