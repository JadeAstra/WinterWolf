// Native code (M9.5, the emitter plan): putting a region's steps together into machine code, and its check.
// See native.h, and plans/native-plan.html.

#include "native.h"

#include <cmath>
#include <limits>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <memory>
#include <optional>
#include <set>
#include <thread>
#include <unordered_map>

#include <algorithm>
#include <cstddef>

#include "../value.h"  // Value's size, which the assembler uses with native code or without
#include "x64.h"
#include "arm64.h"

#include <mutex>
#include <string>

namespace ww::native {
namespace {
std::mutex builtinNamesLock;
std::set<std::pair<int, std::string>, std::less<>> builtinNames;
}  // namespace
void noteBuiltinMethod(int type, std::string_view name) {
    std::lock_guard<std::mutex> hold(builtinNamesLock);
    builtinNames.emplace(type, std::string(name));
}
bool builtinMethodNamed(int type, std::string_view name) {
    std::lock_guard<std::mutex> hold(builtinNamesLock);
    return builtinNames.count(std::pair<int, std::string>(type, std::string(name))) != 0;
}
}  // namespace ww::native

#if WW_NATIVE
#include <atomic>
#include <deque>
#include <mutex>

#include "../bytecode.h"
#include "layout.h"

#endif

#if WW_NATIVE && defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <intrin.h>
#elif WW_NATIVE
#if !WW_ARM64
#include <cpuid.h>
#endif
#include <dlfcn.h>
#include <execinfo.h>
#include <sys/mman.h>
#endif

namespace ww::native {

// The encoder whose code this processor runs (native.h's Encoder), as the assembler lays its
// pieces out.
#if WW_ARM64
namespace isa = arm64;
#else
namespace isa = x64;
#endif

#if WW_NATIVE
// A slot's kind as the steps write it: the VM's.
static_assert(static_cast<int>(ValueKind::Int) == 2 && static_cast<int>(ValueKind::Float) == 3, "the steps write these kinds");
static_assert(sizeof(Value) == 16, "a slot is 16 bytes");

// What the steps read of objects (layout.h), as the VM's structures have it.
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Winvalid-offsetof"
namespace L = layout;
static_assert(sizeof(Value) == L::kValueSize && offsetof(Value, as) == L::kValuePayload, "layout.h: a value");
static_assert(static_cast<int>(ValueKind::Bool) == L::kKindBool && static_cast<int>(ValueKind::Int) == L::kKindInt &&
                  static_cast<int>(ValueKind::Float) == L::kKindFloat && static_cast<int>(ValueKind::Obj) == L::kKindObj &&
                  static_cast<int>(ValueKind::Byte) == L::kKindByte,
              "layout.h: the kinds of value");
static_assert(offsetof(Obj, type) == L::kObjType && offsetof(Obj, core) == L::kObjCore && offsetof(Obj, frozen) == L::kObjFrozen && offsetof(Obj, outside) == L::kObjOutside,
              "layout.h: an object");
static_assert(sizeof(ObjType) == 1 && static_cast<int>(ObjType::List) == L::kTypeList && static_cast<int>(ObjType::Bytes) == L::kTypeBytes,
              "layout.h: the kinds of object");
static_assert(offsetof(ObjList, pack) == L::kListPack && offsetof(ObjList, type) == L::kListType && offsetof(ObjTypeInfo, cls) == L::kTypeInfoCls && offsetof(ObjTypeInfo, args) == L::kTypeInfoArgs && sizeof(std::unique_ptr<PackedItems>) == 8, "layout.h: a list");
static_assert(offsetof(PackedItems, store) == L::kPackStore && offsetof(PackedItems, nullable) == L::kPackNullable &&
                  offsetof(PackedItems, count) == L::kPackCount && offsetof(PackedItems, block) == L::kPackBlock && offsetof(PackedItems, nulls) == L::kPackNulls && sizeof(ListStore) == 1 &&
                  static_cast<int>(ListStore::Ints) == L::kStoreInts && static_cast<int>(ListStore::Floats) == L::kStoreFloats &&
                  static_cast<int>(ListStore::Bools) == L::kStoreBools,
              "layout.h: a list's packed items");
static_assert(offsetof(PackedItems, width) == L::kPackWidth && sizeof(PackedItems::width) == 4 && offsetof(PackedItems, itemClass) == L::kPackItemClass &&
                  static_cast<int>(ListStore::Items) == L::kStoreItems,
              "layout.h: a list of a value type's items");
static_assert(static_cast<int>(ValueKind::Small) == L::kKindSmall && offsetof(Value, refDepth) == L::kRefDepth &&
                  offsetof(Value, refOffset) == L::kRefOffset && offsetof(Value, refIndex) == L::kRefIndex &&
                  offsetof(PackedItems, itemType) == L::kPackItemType && offsetof(PackedItems, typeSlot) == L::kPackTypeSlot &&
                  sizeof(PackedItems::typeSlot) == 4 && static_cast<int>(ObjType::Places) == L::kTypePlaces,
              "layout.h: values of value types");
static_assert(offsetof(ObjBytes, data) == L::kBytesData, "layout.h: bytes");
static_assert(static_cast<int>(ObjType::Map) == L::kTypeMapObj && static_cast<int>(ObjType::Set) == L::kTypeSetObj, "layout.h: maps and sets");
static_assert(offsetof(ObjMap, map) == L::kTableAt && offsetof(ObjSet, items) == L::kTableAt && offsetof(ObjSet, viewOf) == L::kSetViewOf &&
                  ValueMap::partAt(0) == L::kTableEntries && ValueMap::partAt(1) == L::kTableSlots && ValueMap::partAt(2) == L::kTableLive &&
                  ValueMap::partAt(3) == L::kTableShift && sizeof(ValueMap::Entry) == L::kEntrySize && offsetof(ValueMap::Entry, value) == L::kEntryValue &&
                  offsetof(ValueMap::Entry, hash) == L::kEntryHash && offsetof(ValueMap::Entry, key) == 0 && offsetof(ValueMap::Entry, live) == L::kEntryLive &&
                  ValueMap::partAt(4) == L::kTableVersion && offsetof(ObjSet, entries) == L::kSetEntries && offsetof(ObjSet, values) == L::kSetValues &&
                  offsetof(ObjIterator, version) == L::kIterVersion,
              "layout.h: a map's or a set's table");
static_assert(static_cast<int>(ValueKind::Char) == L::kKindChar, "layout.h: a char");
static_assert(offsetof(ObjClass, smallId) == L::kClassSmallId && sizeof(ObjClass::smallId) == 4, "layout.h: a class's small number");
static_assert(offsetof(ObjClass, callId) == L::kClassCallId && sizeof(ObjClass::callId) == 2, "layout.h: a class's number in calls");
static_assert(ObjString::partAt(0) == L::kStringUnits && ObjString::partAt(1) == L::kStringHash && offsetof(ObjString, width) == L::kStringWidth && sizeof(std::string) == 32,
              "layout.h: a string's characters and hash");
static_assert(static_cast<int>(ObjType::String) == L::kTypeString && offsetof(ObjString, length) == L::kStringLength && sizeof(ObjString::length) == 8, "layout.h: a string");
static_assert(static_cast<int>(ValueKind::Null) == L::kKindNull, "layout.h: null");
static_assert(offsetof(ObjInstance, cls) == L::kInstClass, "layout.h: an object's class");
static_assert(offsetof(ObjInstance, constructing) == L::kInstConstructing, "layout.h: an object being made");
static_assert(offsetof(ObjClass, super) == L::kClassSuper, "layout.h: a class's parent");
static_assert(offsetof(ObjUpvalue, location) == L::kUpvalueLocation && sizeof(Value*) == 8, "layout.h: a captured variable's cell");
static_assert(static_cast<int>(ObjType::Closure) == L::kTypeClosure && offsetof(ObjClosure, proto) == L::kClosureProto &&
                  offsetof(ObjClosure, upvalues) == L::kClosureUpvalues,
              "layout.h: a function's prototype and captured cells");
static_assert(PlaceArena::kStride == L::kPlaceStride && ObjPlace::kBytes == L::kPlaceBytes && offsetof(ObjPlace, type) == L::kPlaceType, "layout.h: the places");
static_assert(sizeof(ObjValue) == L::kValueData && offsetof(ObjValue, cls) == L::kPlaceClass && static_cast<int>(ObjType::Value) == L::kTypeValue, "layout.h: a value in a box");
static_assert(offsetof(ObjPlace, cls) == L::kPlaceClass && offsetof(ObjPlace, type) == L::kPlaceType && sizeof(ObjPlace) == L::kPlaceData,
              "layout.h: a frame's place");
static_assert(static_cast<int>(Narrow::Int16) == L::kNarrowInt16 && static_cast<int>(Narrow::Int32) == L::kNarrowInt32 &&
                  static_cast<int>(Narrow::Uint16) == L::kNarrowUint16 && static_cast<int>(Narrow::Uint32) == L::kNarrowUint32 &&
                  static_cast<int>(Narrow::Float32) == L::kNarrowFloat32,
              "layout.h: the narrow whole numbers, and 32-bit floats");
static_assert(static_cast<int>(ListStore::Narrow) == L::kStoreNarrow && static_cast<int>(Narrow::Byte) == L::kNarrowByte &&
                  offsetof(PackedItems, narrow) == L::kPackNarrow && sizeof(Narrow) == 1,
              "layout.h: a list of narrow items");
static_assert(offsetof(ObjIterator, source) == L::kIterSource && offsetof(ObjIterator, index) == L::kIterIndex &&
                  offsetof(ObjIterator, end) == L::kIterEnd && offsetof(ObjIterator, stop) == L::kIterStop &&
                  sizeof(ObjIterator::index) == 8 && static_cast<int>(ObjType::Iterator) == L::kTypeIterator,
              "layout.h: an iterator");
static_assert(offsetof(ObjIterator, nextValue) == L::kIterNextValue && offsetof(ObjIterator, remaining) == L::kIterRemaining && offsetof(ObjRange, step) == L::kRangeStep &&
                  static_cast<int>(ObjType::Range) == L::kTypeRange,
              "layout.h: an iterator over a range");
static_assert(offsetof(ObjInstance, shape) == L::kInstShape && sizeof(ObjInstance) == L::kInstData &&
                  static_cast<int>(ObjType::Instance) == L::kTypeInstance,
              "layout.h: an object of a class");
static_assert(static_cast<int>(ValueKind::Undefined) == L::kKindUndefined && static_cast<int>(ValueKind::Ref) == L::kKindRef &&
                  kTypeInt == L::kTypeIdInt && kTypeFloat == L::kTypeIdFloat,
              "layout.h: kinds and types");
#pragma clang diagnostic pop

bool available() { return true; }
#else
bool available() { return false; }
#endif

namespace {
bool regionsOn = [] {
    const char* asked = std::getenv("WW_NATIVE");
    return asked == nullptr || std::string(asked) != "0";
}();
}  // namespace

// (None under the debugger, `ww debug`: every instruction there goes by VM::debugStep, which a
// region's way in written over an instruction's word would pass by.)
bool enabled() { return regionsOn && available() && !ww::debugging; }

namespace {
// WW_AVX=0: float instructions of two registers only, as before 0.10.00002 (for tests and timings).
[[maybe_unused]] bool avxOff() {
    const char* asked = std::getenv("WW_AVX");
    return asked != nullptr && std::string(asked) == "0";
}
// What this processor has past x86-64's least (SSE2), as cpuid says (as src/crypto/common.cpp
// asks it); WW_CPU=baseline says to use none of it.
Processor detectProcessor() {
    Processor found;
    const char* asked = std::getenv("WW_CPU");
    if (asked != nullptr && std::string(asked) == "baseline") return found;
#if WW_NATIVE && WW_ARM64
    // (ARM64: nothing past ARMv8.0 asked yet; emitter plan part 5.)
#elif WW_NATIVE && defined(_MSC_VER)
    int regs[4];
    __cpuid(regs, 1);
    found.sse41 = (static_cast<unsigned>(regs[2]) >> 19) & 1;
    found.popcnt = (static_cast<unsigned>(regs[2]) >> 23) & 1;
    // (AVX is the processor's and the system's, which must keep its registers: XGETBV's bits 1 and 2.)
    found.avx = (static_cast<unsigned>(regs[2]) >> 27 & 3) == 3 && (_xgetbv(0) & 6) == 6 && !avxOff();
    __cpuidex(regs, 7, 0);
    found.bmi1 = (static_cast<unsigned>(regs[1]) >> 3) & 1;
    __cpuid(regs, static_cast<int>(0x80000001u));
    found.lzcnt = (static_cast<unsigned>(regs[2]) >> 5) & 1;
#elif WW_NATIVE
    unsigned a = 0, b = 0, c = 0, d = 0;
    __cpuid(1, a, b, c, d);
    found.sse41 = (c >> 19) & 1;
    found.popcnt = (c >> 23) & 1;
    if ((c >> 27 & 3) == 3 && !avxOff()) {
        unsigned kept = 0, more = 0;
        __asm__ volatile("xgetbv" : "=a"(kept), "=d"(more) : "c"(0));
        found.avx = (kept & 6) == 6;
    }
    __cpuid_count(7, 0, a, b, c, d);
    found.bmi1 = (b >> 3) & 1;
    __cpuid(0x80000001u, a, b, c, d);
    found.lzcnt = (c >> 5) & 1;
#endif
    return found;
}
Processor& currentProcessor() {
    static Processor p = detectProcessor();
    return p;
}
std::atomic<uint64_t> processorAskedCount{0};
}  // namespace

const Processor& processor() {
    processorAskedCount.fetch_add(1, std::memory_order_relaxed);
    return currentProcessor();
}
uint64_t processorAsked() { return processorAskedCount.load(std::memory_order_relaxed); }
ProcessorAs::ProcessorAs(const Processor& p) : saved(currentProcessor()) { currentProcessor() = p; }
ProcessorAs::~ProcessorAs() { currentProcessor() = saved; }

const double* unitTable() {
    static const double* const made = [] {
        double* t = new double[256];  // never freed: regions read it for as long as the program runs
        for (int a = 0; a < 256; a++) t[a] = static_cast<double>(a) / 255.0;
        return t;
    }();
    return made;
}
void setEnabled(bool on) { regionsOn = on; }

// ---- Putting a region together ----

namespace {
bool emitOn = [] {
    const char* asked = std::getenv("WW_EMIT");
    return asked == nullptr || std::string(asked) != "0";
}();
bool listing = [] {
    const char* asked = std::getenv("WW_NATIVE_LIST");
    return asked != nullptr && *asked != 0 && std::string(asked) != "0";
}();
}  // namespace

bool emitting() { return emitOn; }

Step& Assembler::add(std::string_view stepName, Make make) {
    Step st;
    // (ret has no C++ function: what it gives is where the VM goes on. It is always written.)
    const bool calledOnly = make == Make::Called || (make == Make::Usual && !emitOn && stepName != "ret");
    bool made = emittedStep(stepName, st, calledOnly);
    if (made && make == Make::Emitted && st.callOnly) made = false;  // (a call, not emitted)
    if (!made) {
        const char* what = make == Make::Emitted ? "emitted " : make == Make::Called ? "called " : "";
        throw std::runtime_error(std::string("native code: no ") + what + "step " + std::string(stepName));
    }
    steps_.push_back(st);
    names_.emplace_back(stepName);
    return steps_.back();
}

void Assembler::at(int label) { labels_.emplace_back(label, steps_.size()); }

namespace {

// A run of a region's code with no jump of the encoder's in it, then (where `jumps`) a jump whose
// size is settled as the region is laid out: a piece of a step.
struct Chunk {
    std::vector<uint8_t> code;
    std::vector<isa::Piece::Constant> constants;
    std::vector<isa::Piece::Use> refs;
    bool jumps = false;
    isa::Jump jump;
    size_t target = 0;  // the chunk jumped to
    bool wide = false;  // its jump 32 bits (it does not reach in 8)
    size_t start = 0;
    size_t pad = 0;     // no-ops before it (a loop's head on 64 bytes)
    bool cold = false;  // laid after the rest (x64::Encoder::cold)
};
size_t jumpBytes(const Chunk& c, size_t self) {
    if (!c.jumps) return 0;
    if (isa::always(c.jump) && c.target == self + 1) return 0;  // to what follows: no jump at all
    return isa::jumpBytes(c.jump, c.wide);
}

// Whether a family's float registers are read or written whole (Float4, Float2 and their masks: wide_steps.inc).
bool wideFamily(std::string_view family) {
    if (family.empty() || (family[0] != 'v' && family[0] != 'm' && family[0] != 'b' && family[0] != 'd' && family[0] != 'h' && family[0] != 'i' && family[0] != 's')) return false;
    static const std::set<std::string_view> made = [] {
        std::set<std::string_view> s{"vand", "vandn", "vfirsts", "vlasts", "vnot", "vor", "m2bits", "m4bits"};
        for (const char* const n : {"valpq", "valpm", "valpn", "boxq", "boxm", "boxn", "dstq", "dstm", "dstn", "hidxv2", "hidxv4", "hsetv2", "hsetv4", "idxv2", "idxv4", "setv2", "setv4", "v4low", "v4high", "v4of"}) s.insert(n);
        for (const char* const n : {"v2abs", "v2add", "v2all", "v2div", "v2eq", "v2lane", "v2le", "v2lt", "v2max", "v2min", "v2mul", "v2neg", "v2sqrt", "v2sub", "v2sum", "v4abs", "v4add", "v4all",
                                    "v4div", "v4eq", "v4lane", "v4le", "v4lt", "v4max", "v4min", "v4mul", "v4neg", "v4sqrt", "v4sub", "v4sum"})
            s.insert(n);
        return s;
    }();
    return made.count(family) != 0;
}

}  // namespace

int64_t contextSlots() { return kNativeContextSlots; }

void* Assembler::finish(const std::vector<Step>& exitSteps, size_t* bytes) {
    std::vector<Step> all = steps_;
    const size_t exitAt = all.size();
    all.insert(all.end(), exitSteps.begin(), exitSteps.end());
    // (Each label's step by its number, 0.9.50408: looked for among them all for every jump before. The first placed counts.)
    std::vector<size_t> placed;
    for (const auto& [l, step] : labels_) {
        if (l < 0) continue;
        if (static_cast<size_t>(l) >= placed.size()) placed.resize(static_cast<size_t>(l) + 64, SIZE_MAX);
        if (placed[static_cast<size_t>(l)] == SIZE_MAX) placed[static_cast<size_t>(l)] = step;
    }
    auto labelled = [&](int label) {
        if (label >= 0 && static_cast<size_t>(label) < placed.size() && placed[static_cast<size_t>(label)] != SIZE_MAX) return placed[static_cast<size_t>(label)];
        throw std::runtime_error("native code: a jump to a label never placed");
    };
    // Where a loop goes back to starts on 64 bytes (part 4: on 32, lineEnds took 10% longer as the
    // code before its loop grew), as compilers place a loop: the time a loop
    // takes then does not change with the length of the code before it (the processor fetches
    // and caches its instructions by aligned blocks). The bytes before are no-ops, run once
    // each time the loop is come to from before.
    std::vector<bool> loopHead(all.size() + 1, false);
    for (size_t i = 0; i < names_.size(); i++)
        if (names_[i].rfind("loop", 0) == 0 && all[i].jump >= 0) loopHead[labelled(all[i].jump)] = true;  // (loopback, loopgtik...)
    // Each step as chunks, its pieces. A jump's target is a step, or a piece of its own step,
    // settled once every step has its chunks.
    std::vector<Chunk> chunks;
    chunks.reserve(all.size() * 2);
    std::vector<size_t> first(all.size() + 1);
    struct Pending {
        size_t chunk;
        size_t step;
        size_t localBase;
        std::vector<int> localPiece;  // each local label's piece
        Target target;
    };
    std::vector<Pending> pending;
    const EmitPlace place{contextSlot, std::any_of(names_.begin(), names_.end(), [](const std::string& n) { return wideFamily(std::string_view(n).substr(0, n.find('_'))); })};
#if !WW_ARM64
    int64_t baseOf = -1;  // the list whose items' address is in the steps' own register, or -1
    Encoder::Loaded lastLoad;  // (what the step before ends with, where it is a load, alone on the way to the next)
#endif
    for (size_t i = 0; i < all.size(); i++) {
        first[i] = chunks.size();
        // The last step of the code and of the way out goes on to nothing after it.
        const bool nextFollows = i + 1 < all.size() && i + 1 != exitAt;
        Step& st = all[i];
        if (st.emit == nullptr) throw std::runtime_error("native code: a step with no way of being written");
        Encoder e;
#if !WW_ARM64
        if (st.fresh || st.base == Step::Base::Lost) baseOf = -1;
        if (st.base == Step::Base::Reads) st.based = baseOf >= 0 && baseOf == st.slot;
        if (st.takes && lastLoad.n >= 0) e.give(lastLoad);
#endif
        bool through = st.emit(e, st, place);
#if !WW_ARM64
        if (st.base == Step::Base::Reads) baseOf = st.slot;
        else if (st.base == Step::Base::Passed && e.namesScratch()) baseOf = -1;
        if (e.took()) chunks.back().code.resize(lastLoad.start);  // (the load before, the last of its step's: read in place now)
        lastLoad.n = -1;
        if (const Encoder::Loaded* const l = through && nextFollows ? e.loadedLast() : nullptr;
            l != nullptr && std::none_of(e.pieces().begin(), e.pieces().end(), [](const isa::Piece& p) { return p.jumps && p.target.kind == Target::Next; }))
            lastLoad = *l;
        if (e.laid(through)) through = false;
#endif
        std::vector<isa::Piece>& pieces = e.pieces();
        const size_t base = chunks.size();
        std::vector<int> localPiece(static_cast<size_t>(e.labels()), -1);
        for (size_t k = 0; k < pieces.size(); k++)
            if (pieces[k].label >= 0) localPiece[static_cast<size_t>(pieces[k].label)] = static_cast<int>(k);
        for (size_t k = 0; k < pieces.size(); k++) {
            isa::Piece& p = pieces[k];
            Chunk& c = chunks.emplace_back();
            c.code = std::move(p.code);
            c.constants = std::move(p.constants);
            c.refs = std::move(p.refs);
            c.cold = p.cold;
            if (p.jumps) {
                c.jumps = true;
                c.jump = isa::jumpOf(p);
                pending.push_back(Pending{chunks.size() - 1, i, base, localPiece, p.target});
            }
        }
        // Going on to the next step where it does not follow.
        if (through && !nextFollows) {
            chunks.emplace_back().jumps = true;
            pending.push_back(Pending{chunks.size() - 1, i, base, {}, next()});
        }
    }
    first[all.size()] = chunks.size();
    for (const Pending& p : pending) {
        const Step& st = all[p.step];
        size_t to = 0;
        switch (p.target.kind) {
            case Target::Local: {
                const int piece = p.localPiece.at(static_cast<size_t>(p.target.label));
                if (piece < 0) throw std::runtime_error("native code: an emitted step's jump to a label it never placed");
                to = p.localBase + static_cast<size_t>(piece);
                break;
            }
            case Target::Next: to = first[p.step + 1]; break;
            case Target::Region: to = first[labelled(st.jump)]; break;
            case Target::Exit: to = first[st.exit >= 0 ? labelled(st.exit) : exitAt]; break;
        }
        chunks[p.chunk].target = to;
    }
    // The cold chunks (x64::Encoder::cold) moved after the rest, in their order, out of the way of
    // the code that runs: the jumps' targets and each step's first chunk renumbered. A jump to
    // what then follows it costs nothing (jumpBytes), so a step's code before its cold part, which
    // ends in a jump to the next step, goes straight on.
    {
        std::vector<size_t> order;
        for (size_t k = 0; k < chunks.size(); k++)
            if (!chunks[k].cold) order.push_back(k);
        if (order.size() < chunks.size()) {
            // (Each ends in a jump, or goes on to the next of its step's, cold too and so still after it.)
            std::vector<bool> begins(chunks.size() + 1, false);
            for (const size_t f : first) begins[f] = true;
            for (size_t k = 0; k < chunks.size(); k++) {
                if (!chunks[k].cold) continue;
                const bool goesOn = k + 1 < chunks.size() && chunks[k + 1].cold && !begins[k + 1];
                if (!chunks[k].code.empty() && !goesOn && !(chunks[k].jumps && isa::always(chunks[k].jump)))
                    throw std::runtime_error("native code: cold code that does not end in a jump");
                order.push_back(k);
            }
            for (size_t i = 0; i < all.size(); i++)
                if (first[i] < chunks.size() && chunks[first[i]].cold) throw std::runtime_error("native code: a step that starts cold");
            std::vector<size_t> to(chunks.size() + 1);
            for (size_t n = 0; n < order.size(); n++) to[order[n]] = n;
            to[chunks.size()] = chunks.size();
            std::vector<Chunk> laid;
            laid.reserve(chunks.size());
            for (const size_t k : order) laid.push_back(std::move(chunks[k]));
            chunks = std::move(laid);
            for (Chunk& c : chunks)
                if (c.jumps) c.target = to[c.target];
            for (size_t& f : first) f = to[f];
        }
    }
    // Laid out: every jump of the encoder's 8 bits at first, made 32 where it does not reach, and
    // laid out again until none grows (a jump only grows, so this ends).
    std::vector<bool> headChunk(chunks.size() + 1, false);
    for (size_t i = 0; i < all.size(); i++)
        if (loopHead[i]) headChunk[first[i]] = true;
    size_t at = 0;
    for (;;) {
        at = 0;
        for (size_t k = 0; k < chunks.size(); k++) {
            Chunk& c = chunks[k];
            c.pad = headChunk[k] && (at & 63) != 0 ? ((at + 63) & ~size_t{63}) - at : 0;
            at += c.pad;
            c.start = at;
            at += c.code.size();
            const size_t j = jumpBytes(c, k);
            at += j;
        }
        bool grew = false;
        for (size_t k = 0; k < chunks.size(); k++) {
            Chunk& c = chunks[k];
            if (!c.jumps || c.wide || jumpBytes(c, k) == 0) continue;
            const size_t to = c.target < chunks.size() ? chunks[c.target].start : at;
            if (!isa::reaches(c.jump, c.start + c.code.size(), to)) c.wide = true, grew = true;
        }
        if (!grew) break;
    }
    auto stepStart = [&](size_t i) { return first[i] < chunks.size() ? chunks[first[i]].start : at; };
    size_t constants = 0;
    for (const Chunk& c : chunks)
        for (const isa::Piece::Constant& kc : c.constants) constants += (kc.data.size() + 15) / 16;
    // After the code, the constants, each on 16 (as SSE reads a mask; a called step's are 64 bytes).
    const size_t codeSize = (at + 15) & ~size_t{15};
    const size_t total = codeSize + constants * 16;
    // Into the batch open on this thread (regions made together share pages), or one of its own,
    // made runnable as it closes (below, or as the open one does, before anything is published).
    std::optional<CodeBatch> own;
    CodeBatch* const batch = CodeBatch::open() != nullptr ? CodeBatch::open() : &own.emplace();
    uint8_t* mem = batch->take(total, name);
    if (mem == nullptr) return nullptr;
    std::memset(mem, isa::kFillByte, total);
    size_t constant = codeSize;
    for (size_t k = 0; k < chunks.size(); k++) {
        const Chunk& c = chunks[k];
        if (c.pad > 0) isa::fill(mem + c.start - c.pad, c.pad);
        std::memcpy(mem + c.start, c.code.data(), c.code.size());
        for (const isa::Piece::Constant& kc : c.constants) {
            std::memcpy(mem + constant, kc.data.data(), kc.data.size());
            isa::writeConstant(mem, c.start, kc, constant);
            constant += (kc.data.size() + 15) & ~size_t{15};
        }
        // A named reference made as the program runs: its number, written into the instruction.
        for (const isa::Piece::Use& u : c.refs) isa::writeRef(mem, c.start + u.at, u.ref.value);
        if (jumpBytes(c, k) > 0) {
            const size_t place = c.start + c.code.size();
            const size_t to = c.target < chunks.size() ? chunks[c.target].start : at;
            isa::writeJump(mem, place, c.jump, c.wide, to);
        }
    }
    // The listing (WW_NATIVE_LIST=1): each step, what it was made as, and the bytes it became.
    if (listing) {
        std::string out = "native region " + (name.empty() ? std::string("(unnamed)") : name) + ": " + std::to_string(at) + " bytes of code, " +
                          std::to_string(total) + " in all\n";
        char text[64];
        for (size_t i = 0; i < all.size(); i++) {
            for (const auto& [l, step] : labels_)
                if (step == i) out += "  L" + std::to_string(l) + ":\n";
            const size_t from = stepStart(i), to = stepStart(i + 1);
            std::snprintf(text, sizeof text, "  %5zu  %-8s ", from, all[i].callOnly ? "called" : "emitted");
            out += text;
            out += i < names_.size() ? names_[i] : std::string("(way out)");
            if (all[i].jump >= 0) out += " -> L" + std::to_string(all[i].jump);
            if (all[i].exit >= 0) out += " out L" + std::to_string(all[i].exit);
            out += "\n        ";
            for (size_t b = from; b < to; b++) {
                std::snprintf(text, sizeof text, "%02x", mem[b]);
                out += text;
                out += (b - from) % 32 == 31 && b + 1 < to ? "\n        " : " ";
            }
            out += "\n";
        }
        std::fputs(out.c_str(), stderr);
    }
    // WW_STEP_MAP=<a file>: where each step's code is, a line each, to say which steps the code that runs is of.
    static FILE* const stepMap = std::getenv("WW_STEP_MAP") != nullptr ? std::fopen(std::getenv("WW_STEP_MAP"), "a") : nullptr;
    if (stepMap != nullptr) {
        std::string out;
        char text[96];
        for (size_t i = 0; i < all.size(); i++) {
            const size_t from = stepStart(i), to = stepStart(i + 1);
            std::snprintf(text, sizeof text, "%llx %zx ", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(mem + from)), to - from);
            out += text + (i < names_.size() ? names_[i] : std::string("(way out)")) + "\n";
        }
        std::fputs(out.c_str(), stepMap);
        std::fflush(stepMap);
    }
    if (own) own->close();
    if (bytes != nullptr) *bytes = total;
    code_ = mem;
    starts_.clear();
    for (const auto& [label, step] : labels_) {
        if (starts_.size() <= static_cast<size_t>(label)) starts_.resize(static_cast<size_t>(label) + 1, SIZE_MAX);
        starts_[static_cast<size_t>(label)] = stepStart(step);
    }
    return mem;
}

void* Assembler::address(int label) const {
    if (code_ == nullptr || label < 0 || static_cast<size_t>(label) >= starts_.size() || starts_[static_cast<size_t>(label)] == SIZE_MAX)
        throw std::runtime_error("native code: the address of a label not placed");
    return code_ + starts_[static_cast<size_t>(label)];
}

// ---- The build's check ----

#if WW_NATIVE
namespace {

volatile uint8_t checkFlag = 0;
// The check's regions' context: past the slots they use (each frame given 32, then its room).
constexpr int64_t kCheckContextSlot = 31;
static_assert(ObjectPlan::kBoxData == layout::kValueData);
static_assert(objectMemory::kLargest == static_cast<size_t>(layout::kPoolLargest) && offsetof(objectMemory::Pool, free) == layout::kPoolFree &&
                  offsetof(objectMemory::Pool, cut) == layout::kPoolCut && offsetof(objectMemory::Pool, cutEnd) == layout::kPoolCutEnd,
              "layout.h: a thread's pool");
static_assert(sizeof(RegionContext) <= static_cast<size_t>(kNativeContextSlots) * 16 && alignof(RegionContext) <= 16,
              "a region's context fits the slots a frame keeps for it");

// The checks' regions share nothing of a VM's but the unit table (each other pointer null: the steps that
// read one take their slow ways).
RegionShared noShared() {
    RegionShared r{};
    r.units = unitTable();
    return r;
}
const RegionShared& checkShared() {
    static const RegionShared shared = noShared();
    return shared;
}
void checkContext(RegionContext& c, const RegionShared& shared) {
    c = RegionContext{};
    c.attention = &checkFlag;
    c.ownList = layout::kTypeList;
    c.shared = &shared;
}
int64_t run(void* code, Value* slots) {
    checkContext(contextAt(slots, kCheckContextSlot), checkShared());
    return runRegion(code, slots);
}

// std::string as the steps read it (layout.h's stringUnits, 2026-11-16): a string's characters,
// short and long, and an ObjString's own.
bool stringAsRead() {
    for (const size_t n : {0, 1, 7, 15, 16, 17, 40, 300}) {
        const std::string s(n, 'q');
        if (layout::stringUnits(reinterpret_cast<const uint8_t*>(&s)) != reinterpret_cast<const uint8_t*>(s.data())) return false;
        const ObjString text{std::string(n, 'r')};
        if (layout::stringUnits(reinterpret_cast<const uint8_t*>(&text) + layout::kStringUnits) != reinterpret_cast<const uint8_t*>(text.units().data()))
            return false;
    }
    return true;
}

// std::vector as the steps read it (layout.h): its first item's address, then the end's.
bool vectorAsRead() {
    ObjBytes bytes;
    bytes.data = {1, 2, 3};
    const uint8_t* words[2];
    std::memcpy(words, reinterpret_cast<const uint8_t*>(&bytes) + layout::kBytesData, sizeof words);
    if (words[0] != bytes.data.data() || words[1] != bytes.data.data() + 3) return false;
    // A packed list's block: its first item, its end, and the end of its room (a list's add in
    // native code writes there and moves the end on, 2026-11-15).
    PackedItems pack;
    pack.block.reserve(10);
    pack.block.resize(3);
    const uint8_t* block[3];
    std::memcpy(block, reinterpret_cast<const uint8_t*>(&pack) + layout::kPackBlock, sizeof block);
    if (block[0] != pack.block.data() || block[1] != pack.block.data() + 3 || block[2] != pack.block.data() + pack.block.capacity()) return false;
    // A function's captured cells (CallInfo::byProto): their first one's address.
    std::vector<ObjUpvalue*> cells(2);
    const void* first;
    std::memcpy(&first, &cells, sizeof first);
    if (first != cells.data()) return false;
    // A list's own items, where the list keeps them (a private member, so asked of the list).
    ObjList list;
    return reinterpret_cast<const uint8_t*>(&list.values()) - reinterpret_cast<const uint8_t*>(&list) == layout::kListItems;
}

// The way out the check's regions take: give back -1.
std::vector<Step> exitGiving(int64_t value) {
    Step ret;
    emittedStep("ret", ret);
    ret.ret = value;
    return {ret};
}

// numeric's mandelbrot(size, limit), as a region would be made of its run code: slots 1 and 2
// size and limit, slot 3 inside. See bench/spike/stencil/proof.cpp.
void* mandelbrot(Assembler& a) {
    const int outer = a.label(), done = a.label(), inner = a.label(), innerDone = a.label();
    const int loop = a.label(), loopDone = a.label(), notInside = a.label();
    a.add("loadi_0").slot = 1;
    a.add("loadi_1").slot = 2;
    a.add("setik_2").ki = 0;
    a.add("setik_3").ki = 0;
    a.add("cvtif_7_0");
    a.at(outer);
    a.add("jgeii_3_0").jump = done;
    a.add("cvtif_6_3");
    a.add("mulfk_6_6").kf = 2.0;
    a.add("divf_3_6_7");
    a.add("subfk_3_3").kf = 1.0;
    a.add("setik_4").ki = 0;
    a.at(inner);
    a.add("jgeii_4_0").jump = innerDone;
    a.add("cvtif_6_4");
    a.add("mulfk_6_6").kf = 2.0;
    a.add("divf_2_6_7");
    a.add("subfk_2_2").kf = 1.5;
    a.add("setfk_0").kf = 0.0;
    a.add("setfk_1").kf = 0.0;
    a.add("setik_5").ki = 0;
    a.at(loop);
    a.add("jgeii_5_1").jump = loopDone;
    a.add("mulf_4_0_0");
    a.add("mulf_5_1_1");
    a.add("addf_4_4_5");
    Step& escape = a.add("jgtfk_4");
    escape.jump = loopDone, escape.kf = 4.0;
    a.add("mulf_4_0_0");
    a.add("mulf_5_1_1");
    a.add("subf_4_4_5");
    a.add("addf_4_4_2");
    a.add("mulfkr_5_0").kf = 2.0;
    a.add("mulf_5_5_1");
    a.add("addf_1_5_3");
    a.add("movf_0_4");
    a.add("inci_5");
    a.add("loopback").jump = loop;
    a.at(loopDone);
    a.add("jneii_5_1").jump = notInside;
    a.add("inci_2");
    a.at(notInside);
    a.add("inci_4");
    a.add("loopback").jump = inner;
    a.at(innerDone);
    a.add("inci_3");
    a.add("loopback").jump = outer;
    a.at(done);
    a.add("storei_2").slot = 3;
    a.add("ret").ret = 0;
    return a.finish(exitGiving(-1));
}

int64_t mandelbrotInC(int64_t size, int64_t limit) {
    int64_t inside = 0;
    for (int64_t py = 0; py < size; py++) {
        const double ci = (py * 2.0) / static_cast<double>(size) - 1.0;
        for (int64_t px = 0; px < size; px++) {
            const double cr = (px * 2.0) / static_cast<double>(size) - 1.5;
            double zr = 0, zi = 0;
            int64_t n = 0;
            while (n < limit && zr * zr + zi * zi <= 4.0) {
                const double t = zr * zr - zi * zi + cr;
                zi = 2.0 * zr * zi + ci;
                zr = t;
                n++;
            }
            if (n == limit) inside++;
        }
    }
    return inside;
}

// ---- Emitted steps against their C++ (emitter plan parts 2 and 3) ----

size_t emittedCompared = 0;  // the cases the last check ran

// A region of one step between loads and stores of every register: the whole number registers from
// slots kIntIn on, the floats from kFloatIn on; the step, made
// as asked; then every register stored, from kIntOut and kFloatOut on, and the region gives back 0
// going on after the step, 1 where it jumped, 2 where it left (its way out), or what it gave.
#if WW_ARM64
constexpr int64_t kStepContextSlot = 150;
constexpr int64_t kIntIn = 1, kFloatIn = 27, kIntOut = 57, kFloatOut = 83, kStepSlot = 113, kStepSlot2 = 114, kStepSlots = 150;
#else
constexpr int64_t kStepContextSlot = 96;
constexpr int64_t kIntIn = 1, kFloatIn = 15, kIntOut = 30, kFloatOut = 44, kStepSlot = 60, kStepSlot2 = 61, kStepSlots = 96;
#endif
static_assert(kIntIn + kIntRegisterCount <= kFloatIn && kFloatIn + kFloatRegisterCount <= kIntOut && kIntOut + kIntRegisterCount <= kFloatOut &&
                  kFloatOut + kFloatRegisterCount <= kStepSlot,
              "the check's registers each have a slot of their own");

constexpr int64_t kWideIn = 0, kWideOut = 32;
static_assert(kWideIn + kFloatRegisterCount <= kWideOut && kWideOut + kFloatRegisterCount <= kRegionHomes);
// What the whole registers hold for a family of these, in run `input`: 32-bit floats, floats, or a mask's answers, each at its edges.
// (A number that is none only as the processor makes one: which of two such an answer is copied from, nothing says.)
int wideInput = -1, wideKind = 0;
void wideCell(int k, uint64_t (&cell)[2]) {
    using L4 = std::numeric_limits<float>;
    using L2 = std::numeric_limits<double>;
#if WW_ARM64
    constexpr float nan4 = L4::quiet_NaN();
    constexpr double nan2 = L2::quiet_NaN();
#else
    const float nan4 = -L4::quiet_NaN();
    const double nan2 = -L2::quiet_NaN();
#endif
    const float fours[] = {1.5f, -0.0f, 0.0f, nan4, 3.25f, L4::infinity(), -L4::infinity(), 1e-40f, -7.0f, 1.5f, 3e38f, 0.1f, -3e38f, 2.0f, 16777216.0f, -0.3f, 1e-20f};
    const double twos[] = {1.5, -0.0, 0.0, nan2, 3.25, L2::infinity(), -L2::infinity(), 1e-310, -7.0, 1.5, 1e308, 0.1, -1e308, 2.0, 9007199254740993.0, -0.3, 1e-160, 1e39, -1e-46};
    const size_t from = static_cast<size_t>(wideInput) * 7 + static_cast<size_t>(k) * 5;
    if (wideKind == 4) {
        float v[4];
        for (size_t i = 0; i < 4; i++) v[i] = fours[(from + i) % std::size(fours)];
        std::memcpy(cell, v, 16);
    } else if (wideKind == 2) {
        double v[2];
        for (size_t i = 0; i < 2; i++) v[i] = twos[(from + i) % std::size(twos)];
        std::memcpy(cell, v, 16);
    } else {
        uint32_t v[4];
        for (size_t i = 0; i < 4; i++) v[i] = ((from + from / 3 + (wideKind == 1 ? i : i / 2)) & 1) != 0 ? 0xFFFFFFFFu : 0;
        std::memcpy(cell, v, 16);
    }
}

void* stepRegion(Assembler& a, const std::string& name, Assembler::Make make, int64_t ki, int64_t ret, int64_t slot, size_t* bytes, double kf = 0,
                 int64_t slot2 = kStepSlot2, uint64_t seen = 0, bool sure = false) {
    using M = Assembler::Make;
    a.contextSlot = kStepContextSlot;
    const int jumped = a.label(), left = a.label();
    for (int k = 0; k < kIntRegisterCount; k++) a.add("loadi_" + std::to_string(k), M::Emitted).slot = kIntIn + k;
    for (int k = 0; k < kFloatRegisterCount; k++) a.add("loadf_" + std::to_string(k), M::Emitted).slot = kFloatIn + k;
    const bool wide = wideFamily(name.substr(0, name.find('_')));  // (a Float4's, 0.9.50408: each float register whole, from cells kWideIn on, to kWideOut on)
    if (wide)
        for (int k = 0; k < kFloatRegisterCount; k++) a.add("homelf_" + std::to_string(k), M::Emitted).slot = kWideIn + k;
    auto stores = [&](int64_t gave) {
        for (int k = 0; k < kIntRegisterCount; k++) a.add("storei_" + std::to_string(k), M::Emitted).slot = kIntOut + k;
        for (int k = 0; k < kFloatRegisterCount; k++) a.add("storef_" + std::to_string(k), M::Emitted).slot = kFloatOut + k;
        if (wide)
            for (int k = 0; k < kFloatRegisterCount; k++) a.add("homesf_" + std::to_string(k), M::Emitted).slot = kWideOut + k;
        a.add("ret", M::Emitted).ret = gave;
    };
    Step& s = a.add(name, make);
    s.ki = ki;
    s.kf = kf;
    s.slot = slot;
    s.slot2 = slot2;
    s.seen = seen;
    s.sure = sure;
    s.proven = sure && (name.rfind("divik", 0) == 0 || name.rfind("modik", 0) == 0 || name.rfind("hidxp", 0) == 0 || name.rfind("hldsm", 0) == 0 || name.rfind("hstsm", 0) == 0 || name.rfind("hplacei", 0) == 0 || name.rfind("hiref", 0) == 0 || name.rfind("hidxsm", 0) == 0);  // (a number from 0 to 2^31 - 1)
    s.jump = jumped;
    s.exit = left;
    s.ret = ret;
    stores(0);
    a.at(jumped);
    stores(1);
    a.at(left);
    stores(2);
    return a.finish({}, bytes);
}

// What a run left: what it gave, the frame's slots (kind and payload), its homes and the words a
// counting step counts in.
struct StepOutcome {
    int64_t gave = 0;
    std::vector<std::pair<uint64_t, uint64_t>> slots;
    uint64_t homes[kRegionHomes][2] = {};
    uint64_t words[2] = {};
    uint8_t held[64] = {};
    std::vector<uint8_t> objects;
    uint64_t lists[kRegionLists * 8] = {};  // the context's words for the lists looked at
    std::vector<std::pair<uint8_t, uint64_t>> fields;  // and the fields it holds (lookp, 0.10.00002)
};
// A list looked at once in the check's regions (the context's words for list 2): eight items of
// the shape `heldShape` says (ints, floats, bytes, bools, or two- and four-byte whole numbers), in
// heldItems, set afresh for each run.
alignas(16) uint8_t heldItems[64] = {};
int heldShape = 0;
// (The list looked at, where a step reads its fourth word as one: hsetsm, hplacei. Null: the shape's mark.)
const void* heldObject = nullptr;
// Objects the check's steps read and change, set afresh for each run: a list of eight floats, one
// of eight ints, one of eight ints that may be null, a list kept as values, eight bytes, and
// iterators over the first two.
struct CheckObjects {
    ObjList floats, ints, nullableInts, values, floats32, ints32;  // (floats32: a List<float32>'s, four bytes each, 0.9.50381; ints32: a List<int32>'s)
    ObjBytes bytes;
    ObjIterator overFloats{Value::object(&floats)}, overInts{Value::object(&ints)}, overValues{Value::object(&values)};
    // (And an iterator over a range, 0.9.50321: iteri's range form.)
    ObjRange range{-3, 40, 7, false};
    ObjIterator overRange{Value::object(&range)};
    CheckObjects() {
        for (ObjList* l : {&floats, &ints, &nullableInts, &floats32, &ints32}) {
            l->pack = std::make_unique<PackedItems>();
            l->pack->width = 8;
            l->pack->block.resize(64);
        }
        floats.pack->store = ListStore::Floats;
        floats32.pack->store = ListStore::Narrow;
        floats32.pack->narrow = Narrow::Float32;
        floats32.pack->width = 4;
        ints32.pack->store = ListStore::Narrow;
        ints32.pack->narrow = Narrow::Int32;
        ints32.pack->width = 4;
        ints.pack->store = ListStore::Ints;
        nullableInts.pack->store = ListStore::Ints;
        nullableInts.pack->nullable = true;
        nullableInts.pack->nulls.assign(1, 0);
        values.values().assign(8, Value());
        bytes.data.assign(8, 0);
    }
    void reset(int shape) {
        for (ObjList* l : {&floats, &ints, &nullableInts, &floats32, &ints32}) {
            l->pack->count = 8;
            for (int k = 0; k < 64; k++) l->pack->block.data()[k] = static_cast<uint8_t>(k * 29 + 3 + shape);
        }
        for (int k = 0; k < 8; k++) {
            double d = k * 1.5 - 2.0 + shape;
            std::memcpy(floats.pack->block.data() + 8 * k, &d, 8);
            values.values()[static_cast<size_t>(k)] = Value::integer(k * 3 - shape);
            bytes.data[static_cast<size_t>(k)] = static_cast<uint8_t>(k * 41 + shape);
        }
        nullableInts.pack->nulls[0] = 0x5A;
        overFloats.index = static_cast<size_t>(shape % 3 == 0 ? 0 : shape % 3 == 1 ? 7 : 8);
        overInts.index = static_cast<size_t>(shape % 2 == 0 ? 3 : 8);
        overValues.index = static_cast<size_t>(shape % 2 == 0 ? 5 : 8);
        overRange.nextValue = 4 + shape;
        overRange.remaining = shape % 3;  // (none left, one, two)
    }
    // What a step may have changed.
    std::vector<uint8_t> state() const {
        std::vector<uint8_t> out;
        for (const ObjList* l : {&floats, &ints, &nullableInts, &floats32, &ints32}) {
            out.insert(out.end(), l->pack->block.data(), l->pack->block.data() + 64);
            out.push_back(static_cast<uint8_t>(l->pack->count));
        }
        out.push_back(static_cast<uint8_t>(nullableInts.pack->nulls[0]));
        out.insert(out.end(), bytes.data.begin(), bytes.data.end());
        out.push_back(static_cast<uint8_t>(overFloats.index));
        out.push_back(static_cast<uint8_t>(overInts.index));
        out.push_back(static_cast<uint8_t>(overValues.index));
        out.push_back(static_cast<uint8_t>(overRange.nextValue));
        out.push_back(static_cast<uint8_t>(overRange.remaining));
        for (const Value& v : values.values()) out.push_back(static_cast<uint8_t>(v.as.i));
        return out;
    }
};
// An object of a class as a field step reads one (its type, core, shape, fields), and the cache
// words a GET_PROP's place keeps (the shape, where the field is, how it is kept): an int kept as
// its payload alone at 48, an int value at 64, a float value at 80 (typed), the shape another's,
// and one set once (bits the C++ step looks at).
alignas(16) uint8_t fakeObject[128] = {};
uint64_t cacheWords[8] = {};
void resetFakeObject(int shape) {
    std::memset(fakeObject, 0, sizeof fakeObject);
    fakeObject[layout::kObjType] = layout::kTypeInstance;
    const uint32_t shapeId = 0x1234;
    std::memcpy(fakeObject + layout::kInstShape, &shapeId, 4);
    const int64_t payload = 77 + shape, value = -99 + shape;
    const double d = 2.5 + shape;
    std::memcpy(fakeObject + 48, &payload, 8);
    fakeObject[64] = layout::kKindInt;
    std::memcpy(fakeObject + 72, &value, 8);
    fakeObject[80] = layout::kKindFloat;
    std::memcpy(fakeObject + 88, &d, 8);
    const uint64_t s = uint64_t{shapeId} << 32;
    cacheWords[0] = s | 48 << 16 | 0x80 | layout::kKindInt;
    cacheWords[1] = s | 64 << 16;
    cacheWords[2] = s | 80 << 16 | uint64_t{layout::kTypeIdFloat} << 8;
    cacheWords[3] = uint64_t{0x9999} << 32 | 48 << 16 | 0x80 | layout::kKindInt;
    cacheWords[4] = s | 112 << 16 | 0x80 | 0x20 | 0x40 | layout::kKindInt | 2 << 8;
    // (One set once that has its value; one with a bit alone, not set; and one kept as a value, set once, with none yet and with one, 0.10.00058.)
    fakeObject[layout::kInstData + 1] = 1 << 1;
    std::memcpy(fakeObject + 112, &payload, 8);
    fakeObject[96] = shape % 2 == 0 ? layout::kKindUndefined : layout::kKindInt;
    cacheWords[5] = s | 112 << 16 | 0x80 | 0x20 | 0x40 | layout::kKindInt | 9 << 8;
    cacheWords[6] = s | 112 << 16 | 0x80 | 0x20 | layout::kKindInt | 15 << 8;
    cacheWords[7] = s | 96 << 16 | 1 | uint64_t{layout::kTypeIdInt} << 8;
}
bool fieldFamily(const std::string& family) {
    return family == "getpi" || family == "getpf" || family == "getpv" || family == "setpi" || family == "setpf" || family == "setpv" || family == "setpb" || family == "lookp" || family == "lookpw";
}
// A value kept in the value itself (a Small value), of the type numbered 7.
Value smallValue(uint64_t bits) {
    Value v;
    uint64_t head = layout::kKindSmall | uint64_t{7} << 32;
    std::memcpy(&v, &head, 8);
    std::memcpy(reinterpret_cast<uint8_t*>(&v) + 8, &bits, 8);
    return v;
}
CheckObjects& checkObjects() {
    static CheckObjects* const made = new CheckObjects();  // (kept: the check's values point at it)
    return *made;
}
// What the step's slots hold, in turn: each kind a step reads (the first six), then objects.
std::vector<std::pair<Value, Value>> stepSlotKinds() {
    CheckObjects& o = checkObjects();
    return {{Value::integer(5), Value::integer(-9)},
            {Value::byte(200), Value::number(2.5)},
            {Value::number(-0.0), Value::boolean(true)},
            {Value::boolean(false), Value()},
            {Value::boolean(true), Value::byte(3)},
            {Value(), Value::integer(INT64_MIN)},
            {Value::object(&o.floats), Value::object(&o.bytes)},
            {Value::object(&o.ints), Value::object(&o.ints)},
            {Value::object(&o.floats32), Value::object(&o.floats32)},
            {Value::object(&o.bytes), Value::object(&o.bytes)},
            {Value::object(&o.overFloats), Value()},
            {Value::object(&o.overInts), Value::integer(1)},
            {Value::object(&o.nullableInts), Value::object(&o.floats)},
            {Value::object(&o.values), Value::number(1.0)},
            {Value::object(&o.overValues), Value::integer(2)},
            {Value::object(&o.ints32), Value::integer(1)},
            {Value::object(&o.overRange), Value::integer(4)},
            {Value::object(reinterpret_cast<Obj*>(fakeObject)), Value::integer(3)},
            {Value::ref(reinterpret_cast<Obj*>(fakeObject), 0, 0, 0), Value::integer(6)},  // (a value inside an object, 0.10.00037: insideFake)
            {smallValue(0x8877665544332211ull), Value::number(4.0)}};
}
void lookedAt(RegionContext& c) {
    if (heldShape < 0) return;  // (none: steps that take word 3 for the list of items itself)
    for (int k = 0; k < 64; k++) heldItems[k] = static_cast<uint8_t>(k * 37 + 11 + heldShape * 5);
    uint64_t* h = c.lists + 4 * 2;
    h[0] = reinterpret_cast<uint64_t>(heldItems);
    static const uint64_t shapes[9][3] = {{8, 8, 1},
                                          {8, 8, 2},
                                          {8, 4, 3},
                                          {8, 8, 4},
                                          {0, 0, (layout::kHeldNarrow + layout::kNarrowInt16) | 0x80 | 8 << 8},
                                          {0, 0, (layout::kHeldNarrow + layout::kNarrowUint16) | 8 << 8},
                                          {0, 0, (layout::kHeldNarrow + layout::kNarrowInt32) | 0x80 | 8 << 8},
                                          {0, 0, (layout::kHeldNarrow + layout::kNarrowUint32) | 0x80 | 8 << 8},
                                          {0, 0, (layout::kHeldNarrow + layout::kNarrowFloat32) | 0x80 | 8 << 8}};
    const uint64_t* const shape = shapes[heldShape % 9];
    h[1] = shape[0], h[2] = shape[1], h[3] = shape[2];
    if (heldObject != nullptr) h[1] = 8, h[2] = heldShape % 3 == 0 ? 4 : 8, h[3] = reinterpret_cast<uint64_t>(heldObject);
    uint64_t* const singles = c.lists + kRegionLists * 4 + 4 * 2;
    singles[0] = singles[1] = heldShape % 9 == 8 || heldShape % 9 == 6 ? 8 : 0;
    singles[2] = singles[3] = heldShape % 9 == 8 || heldShape % 9 == 6 ? 5 : 0;
    if (heldShape % 9 == 3)
        for (int k = 0; k < 64; k++) heldItems[k] &= 1;
}
// What a called step's context points at in the check: nothing it could change that matters, and
// every C++ function of the VM's answering "the VM's" (null, false, -1).
alignas(16) uint8_t zeroWords[64 * 16] = {};
alignas(16) uint8_t zeroBox[256] = {};
uint64_t zeroKeys = 0;
void* noBox(void*, const void*) noexcept { return nullptr; }
bool noFit(void*, const void*, const void*) noexcept { return false; }
bool noAdd(void*, void*, const void*) noexcept { return false; }
// The bytes of a value inside the object of a class made for the check, whatever class is asked for.
const uint8_t* insideFake(void*, const void* value, const void*) noexcept {
    const Value& v = *static_cast<const Value*>(value);
    return v.isRef() && v.as.obj == reinterpret_cast<const Obj*>(fakeObject) ? fakeObject + 48 : nullptr;
}
bool noRoom(void*, const void*) noexcept { return false; }
int noKey(const void*, const void*, void*) noexcept { return -1; }
int noSet(void*, const void*, const void*, const void*) noexcept { return -1; }
volatile uint8_t stepFlag = 0;
// Captured variables' cells for getuv (0.9.50321): four, each holding another int, so that the wrong one read shows.
const void* const* checkUpvalues() {
    static Value held[4] = {Value::integer(11), Value::integer(-22), Value::integer(33), Value::integer(1ll << 40)};
    alignas(16) static uint8_t cells[4][32] = {};
    static const void* table[4] = {};
    for (int k = 0; k < 4; k++) {
        Value* const at = &held[k];
        std::memcpy(cells[k] + layout::kUpvalueLocation, &at, sizeof at);
        table[k] = cells[k];
    }
    return table;
}

// The field a look through one held reads (lookwh, lookfh: as the step's slot is), and the one a look holds (lookp).
constexpr int64_t kStepField = 5, kStepField2 = 6;
// A slot's first word: whole for a value kept in itself and a Ref (the type's number, the item's index), the kind alone for the rest.
uint64_t headOf(const Value& v) {
    uint64_t head;
    std::memcpy(&head, &v, 8);
    const uint64_t kind = head & 0xFF;
    return kind == layout::kKindSmall || kind == layout::kKindRef ? head : kind;
}
StepOutcome runStep(void* code, const std::vector<Value>& frame, uint64_t* words, bool flag) {
    std::vector<Value> slots = frame;
    RegionContext& c = contextAt(slots.data(), kStepContextSlot);
    c = RegionContext{};
    c.attention = &stepFlag;
    c.ownList = layout::kTypeList;
    c.globals = zeroWords;
    c.upvalues = checkUpvalues();
    static const RegionShared shared = [] {
        RegionShared r = noShared();
        r.makeBox = &noBox;
        r.keys = &zeroKeys;
        r.makeRoom = &noRoom;
        r.findKey = &noKey;
        r.setKey = &noSet;
        r.makeObject = &noBox;
        r.fitsField = &noFit;
        r.addToList = &noAdd;
        r.valueInside = &insideFake;
        return r;
    }();
    c.shared = &shared;
    for (int k = 0; k < kRegionHomes; k++) {
        c.homes[k][0] = 0x1111111111111111ull * static_cast<uint64_t>(k % 15 + 1);
        c.homes[k][1] = ~c.homes[k][0];
        if (wideInput >= 0 && k >= kWideIn && k < kWideIn + kFloatRegisterCount) wideCell(k, c.homes[k]);
    }
    std::memset(zeroBox, 0, sizeof zeroBox);
    lookedAt(c);
    std::memcpy(c.held + kStepField * 2, &slots[kStepSlot], sizeof(Value));  // (a field held as the step's slot is: lookwh, lookfh)
    checkObjects().reset(heldShape);
    resetFakeObject(heldShape);
    stepFlag = flag ? 1 : 0;
    StepOutcome out;
    out.gave = runRegion(code, slots.data());
    stepFlag = 0;
    for (int64_t s = 0; s < kStepSlots; s++) out.slots.emplace_back(headOf(slots[static_cast<size_t>(s)]), static_cast<uint64_t>(slots[static_cast<size_t>(s)].as.i));
    std::memcpy(out.homes, contextAt(slots.data(), kStepContextSlot).homes, sizeof out.homes);
    std::memcpy(out.lists, contextAt(slots.data(), kStepContextSlot).lists, sizeof out.lists);
    for (int k = 0; k < kRegionFields; k++) {
        const uint64_t* const field = contextAt(slots.data(), kStepContextSlot).held + k * 2;
        out.fields.emplace_back(static_cast<uint8_t>(field[0]), field[1]);
    }
    std::memcpy(out.words, words, sizeof out.words);
    std::memcpy(out.held, heldItems, sizeof out.held);
    out.objects = checkObjects().state();
    out.objects.insert(out.objects.end(), fakeObject, fakeObject + sizeof fakeObject);
    out.objects.insert(out.objects.end(), zeroBox, zeroBox + sizeof zeroBox);  // (a box's fields, as a step wrote them: 0.9.50408)
    return out;
}

bool sameOutcome(const StepOutcome& x, const StepOutcome& y) {
    return x.gave == y.gave && x.slots == y.slots && std::memcmp(x.homes, y.homes, sizeof x.homes) == 0 && std::memcmp(x.words, y.words, sizeof x.words) == 0 &&
           std::memcmp(x.held, y.held, sizeof x.held) == 0 && x.objects == y.objects && x.fields == y.fields &&
           std::memcmp(x.lists, y.lists, sizeof x.lists) == 0;
}

// Every emitted family, for every choice of its registers, beside its C++ (steps.cpp): the same inputs
// (whole numbers at their edges, constants that do and do not fit an instruction, each kind of
// value in the step's slots, the VM's flag clear and set), the same outcome.
std::string checkEmittedSteps(size_t* compared) {
    static const int64_t ints[] = {0, 1, -1, 2, 7, 63, 64, 255, 256, INT64_MAX, INT64_MIN, 1234567, -7, 0x7FFFFFFF, 0x80000000ll, -0x80000000ll, 1000};
    constexpr size_t nInts = std::size(ints);
    static const int64_t constants[] = {0, 1, -1, 5, 127, 128, -129, 0x7FFFFFFF, -0x80000000ll, 0x80000000ll, 0x100000000ll, INT64_MAX, INT64_MIN, 1000};
    static const int64_t divisors[] = {3, -5, 1, 7, 0x100000000ll, INT64_MIN, 2, 4, 6, 8, 9, 10, 24, 52, 60, 641, 1000, 4096, 1000000007, 0x7FFFFFFF, 0x80000000ll, int64_t{1} << 62, 0x7FFFFFFFFFFFFFFFll, -8};
    static const int64_t shifts[] = {0, 1, 31, 32, 63};
    static const double floatKs[] = {2.5, -0.0, 1e300, std::numeric_limits<double>::quiet_NaN(), 9.2e18, -0.5, 4.0, 0.0, 2.0, -8.0, 0x1p700};
    static const double floatEdges[] = {std::numeric_limits<double>::quiet_NaN(), -0.0, 0.0, std::numeric_limits<double>::infinity(),
                                        -std::numeric_limits<double>::infinity(), 9.2e18, -9.2e18, 9.3e18, 2.5, -2.5, 0.49999999999999994,
                                        -1.5, 1e-310, 3.0, -3.7, 1e18, 4.0, -0.5, 0.5, 9.199999999999999e18, -9223372036854775808.0, 9223372036854774784.0};
    static const char* const withK[] = {"setik", "addwik", "addik", "addikr", "subik", "subikr", "mulik", "mulikr", "divik", "modik", "andik", "orik",
                                        "xorik", "shlik", "shrik", "ushrik", "waddik", "wsubik", "wmulik", "jnltik", "jnleik", "jngtik", "jngeik", "jneqik",
                                        "jeqik", "ltik", "leik", "gtik", "geik", "eqik", "homesi", "homeli", "loopltik", "loopleik",
                                        "loopgtik", "loopgeik", "loopeqik", "loopneik", "pickltk", "pickeqk"};
    const std::vector<std::pair<Value, Value>> slotKinds = stepSlotKinds();
    size_t cases = 0;
    // Each family as this processor has it, then again as WW_CPU=baseline has it where its emitted
    // code asked what the processor has (part 4): every form checked on this machine.
    std::set<std::string> asking;
    const Processor found = processor();
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 1 && (asking.empty() || found == Processor{})) break;
        const ProcessorAs as(pass == 0 ? found : Processor{});
        for (const std::string_view familyView : emittedFamilies()) {
            if (familyView == "ret" || familyView == "link") continue;  // (no C++: where the VM, or another region, goes on; every region, and tests/native_links.ww, check them)
            // (Written with each register all the same, where the step needs no more than its slots: one the processor has no form of is found here,
            // 0.10.00035, ARM64's hidxv, refused wherever it was asked for since 0.9.5163.)
            if (familyView == "hidxv" && pass == 0) {
                CodeBatch batch;
                for (int r = 0; r < kIntRegisterCount; r++) {
                    try {
                        Assembler one;
                        void* const code = stepRegion(one, "hidxv_" + std::to_string(r), Assembler::Make::Emitted, 0, 7, 2, nullptr, 0, kStepSlot2);
                        if (code == nullptr) return "no code memory";
                        retireCode(code);
                    } catch (const std::exception& e) {
                        return "hidxv_" + std::to_string(r) + " could not be written: " + e.what();
                    }
                }
            }
            if (familyView == "callnat" || familyView == "mkobj" || familyView == "mkblank" || familyView == "hchkall" || familyView == "plcat" || familyView == "plcnext" || familyView == "ncall" || familyView == "ncallv" || familyView == "inl" || familyView == "nleft" || familyView == "inroom" || familyView == "jnseen" || familyView == "jninst" || familyView == "jnval" || familyView == "objcls" || familyView == "clsis" || familyView == "leavenow" || familyView == "pusho" || familyView == "fitst" || familyView == "fitsv" || familyView == "cellv" || familyView == "cellk" || familyView == "cellc" || familyView == "vcell" || familyView == "boxc" || familyView == "slotk" || familyView == "mkobjq" || familyView == "cmpstr" || familyView == "cmpstrk" || familyView == "lookv" || familyView == "hidxv" || familyView == "hashstr") continue;  // (no C++: a call of another region, or its body put in place; tests/native_calls.ww and native_bodies.ww check them)
            if (familyView == "dsti" || familyView == "dstb" || familyView == "dstf" || familyView == "dsts" || familyView == "dstq" || familyView == "dstm" || familyView == "dstn") continue;  // (a value mkdest checked and made: no slot of the check's holds one; tests/native_value_fields_set.ww, value_in_place.ww check them)
            const std::string family(familyView);
            if (pass == 1 && !asking.count(family)) continue;
            const uint64_t askedBefore = processorAsked();
            const int nRegs = emittedRegisters(family);
            if (std::getenv("WW_CHECK_TRACE") != nullptr) std::fprintf(stderr, "emitted %s\n", family.c_str());
            static const CalledFamily none{};
            const CalledFamily& kinds = calledFamily(family) != nullptr ? *calledFamily(family) : none;
            auto range = [&](int r) { return kinds.kind[r] == 'i' ? kIntRegisterCount : kFloatRegisterCount; };
            // A float constant (fk, setfk): each of these in turn.
            const bool floatK = family.find("fk") != std::string::npos;
            bool usesK = false;
            for (const char* k : withK) usesK = usesK || family == k;
            const bool divides = family == "divi" || family == "modi";
            const bool counts = family == "count" || family == "loopbackc" || family == "loopbackn";
            const bool smallItems = family == "hidxsm" || family == "hsetsm" || family == "mksm" || family == "hplacei" || family == "hldsm" || family == "hstsm" || family == "putsm" || family == "chkcl";
            // The items' width and the value's bytes (three bytes: by the C++).
            const bool inItem = family == "hldsm" || family == "hstsm";  // (of no size but those a register is moved by: ssa_clean.cpp asks)
            static const int64_t smallKinds[6][2] = {{4, 4}, {8, 8}, {1, 1}, {2, 2}, {3, 3}, {6, 4}};
            std::vector<int64_t> ks{0};
            if (family == "getuv" || family == "setuv") ks = {0, 1, 2, 3};  // (checkUpvalues' four)
            else if (family == "rdbw" || family == "wrbw") ks = {2, 4, 8, 2 | 16, 4 | 16};  // (each reader: its width, and signed)
            else if (family == "divik" || family == "modik") ks.assign(std::begin(divisors), std::end(divisors));
            else if (family == "shlik" || family == "shrik" || family == "ushrik") ks.assign(std::begin(shifts), std::end(shifts));
            else if (family.rfind("home", 0) == 0) ks = {0, 5, 31};
            else if (usesK) ks.assign(std::begin(constants), std::end(constants));
            else if (family == "modfk") ks = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
            else if (floatK) ks = {0, 1, 2, 3, 4, 5, 6, 7};
            else if (family == "hidxof" || family == "hidxow" || family == "hsetof" || family == "hidxos" || family == "hsetos" || family == "hidxo32" || family == "hseto32" || family == "hsetow" || family == "hchkat") ks = {0, 3, 4, 5, 7, 8, -1, -2, 1 << 20};
            else if (family == "hidxv4" || family == "hidxv2" || family == "hsetv4" || family == "hsetv2" || family == "idxv4" || family == "idxv2" || family == "setv4" || family == "setv2") ks = {0, 3, 4, -1, 1 << 20};
            else if (family == "v4lane" || family == "v2lane") ks = {0, 1, 2, 3};
            else if (family == "hidxwk" || family.rfind("hidxnk", 0) == 0) ks = {0, 3, 7, 8, -1, 0x100000000ll};
            else if (fieldFamily(family)) ks = {0, 1, 2, 3, 4, 5, 6, 7};
            else if (family.rfind("valp", 0) == 0 || family.rfind("hvalp", 0) == 0 || family.rfind("hidxp", 0) == 0) ks = {0, 1, 2, 3, 4};
            else if (inItem) ks = {0, 1, 2, 3, 5};
            else if (smallItems) ks = {0, 1, 2, 3, 4, 5};  // (smallKinds)
            int combos = 1;
            for (int r = 0; r < nRegs; r++) combos *= range(r);
            // Every choice of registers where there are few (x86-64's twelve: 1,728 at most). Where
            // there are more (ARM64's 24 and 28: 21,952), each register in each place, beside other
            // registers and beside itself in the other places, and a spread of the rest: what a
            // choice tests is a register's place in an instruction, and two places named the same.
            std::vector<int> choices;
            auto choice = [&](int a, int b, int c) { return a % range(0) + range(0) * (b % range(1) + range(1) * (c % range(2))); };
            if (combos <= 2000 || nRegs != 3) {
                for (int c = 0; c < combos; c++) choices.push_back(c);
            } else {
                std::set<int> pick;
                for (int v = 0; v < 32; v++) {
                    pick.insert(choice(v, v + 1, v + 2)), pick.insert(choice(v + 3, v, v + 1)), pick.insert(choice(v + 5, v + 2, v));
                    pick.insert(choice(v, v, v)), pick.insert(choice(v, v, v + 5)), pick.insert(choice(v, v + 7, v)), pick.insert(choice(v + 3, v, v));
                }
                for (int k = 0; k < 256; k++) pick.insert(static_cast<int>((static_cast<int64_t>(k) * 7919 + 13) % combos));
                choices.assign(pick.begin(), pick.end());
            }
            // Every choice of registers made both ways, the family's regions in one batch (as the
            // builder's), run once it is closed, and all retired after (their blocks given back).
            struct Case {
                std::string name;
                int combo;
                int regs[3];
                int64_t k;
                void* emitted;
                void* copied;
                std::unique_ptr<uint64_t[]> words;  // the counting steps': two each way
                bool alone = false;
                bool known = false;
            };
            std::vector<Case> made;
            {
                CodeBatch batch;
                for (const int combo : choices) {
                    std::string name = family;
                    int regs[3] = {};
                    for (int r = 0, rest = combo; r < nRegs; rest /= range(r), r++) {
                        regs[r] = rest % range(r);
                        name += "_" + std::to_string(regs[r]);
                    }
                    // Each constant with the first choice of registers; a constant to each other choice in turn.
                    const std::vector<int64_t> theseKs = combo == 0 || family == "hchkat" ? ks : std::vector<int64_t>{ks[static_cast<size_t>(combo) % ks.size()]};
                    for (const bool seenToo : {false, true})
                    for (const int64_t k : theseKs) {
                        // (A field's read made knowing the layout the cache had seen, Step::seen, 0.10.00002.)
                        const uint64_t seen = seenToo ? cacheWords[static_cast<size_t>(k) % 8] : 0;
                        // (And a list's of ints of eight bytes alone, kIntsAlone: not beside a list of bytes, which `lookints` leaves none.)
                        const bool alone = seenToo && (family == "hidxw" || family == "hidxwk" || family == "hidxow" || family == "hsetwi");
                        // (And a value's field, or an item set, of a slot known to hold one kept in itself, Step::sure.)
                        const bool divided = (family == "divik" || family == "modik") && k >= 1 && k <= INT32_MAX;
                        const bool inRange = family == "hidxpb" || family == "hidxpi" || family == "hidxpf" || family == "hidxps" || inItem || family == "hplacei" || family == "hiref" || family == "hidxsm";  // (Step::proven)
                        const bool known = seenToo && (divided || inRange || family == "hsetsm" || family == "valpb" || family == "valph" || family == "valpw" || family == "valpi" || family == "valpf" || family == "valps" || family.rfind("hvalp", 0) == 0);
                        if (seenToo && !alone && !known && !(family == "getpi" || family == "getpf" || family == "getpv" || family == "lookp" || family == "setpi" || family == "setpf" || family == "setpb")) continue;
                        // homesi and homeli take their cell from ww_slot (the constant here), the counting
                        // steps their words' address from ww_ki.
                        Case c{name, combo, {regs[0], regs[1], regs[2]}, k, nullptr, nullptr, std::make_unique<uint64_t[]>(4)};
                        const bool homes = family.rfind("home", 0) == 0;
                        const double kf = floatKs[static_cast<size_t>(k) % std::size(floatKs)];
                        const int64_t* const kept = smallKinds[static_cast<size_t>(k) % 6];
                        const int64_t kiSmall = family == "mksm" || family == "chkcl" ? static_cast<int64_t>(reinterpret_cast<intptr_t>(k % 3 == 2 ? static_cast<const void*>(&checkObjects().ints) : fakeObject)) : kept[0];
                        const int64_t kiE = counts ? static_cast<int64_t>(reinterpret_cast<intptr_t>(&c.words[0])) : smallItems ? kiSmall : known && family.rfind("hvalp", 0) == 0 ? 2 : k;
                        const int64_t kiC = counts ? static_cast<int64_t>(reinterpret_cast<intptr_t>(&c.words[2])) : smallItems ? kiSmall : known && family.rfind("hvalp", 0) == 0 ? 2 : k;
                        Assembler emitted, copied;
                        const bool held = family.rfind("hidx", 0) == 0 || family.rfind("hset", 0) == 0 || family.rfind("hgetp", 0) == 0 || family == "hiref" || family == "hplacei" || inItem || family == "hsizew" || family == "hchkat";
                        const bool heldField = family == "lookwh" || family == "lookfh" || family == "lookfsh" || family == "looknsh";
                        const int64_t slot = homes ? k : held ? 2 : heldField ? kStepField : kStepSlot;
                        const bool field = fieldFamily(family);
                        const int64_t kiField = static_cast<int64_t>(reinterpret_cast<intptr_t>(&cacheWords[static_cast<size_t>(k) % 8]));
                        const int64_t slot2 = known && family.rfind("hvalp", 0) == 0 ? (int64_t{7} << 32 | (k % 2 == 0 ? 4 : 5) << 16 | k % 4)
                                              : family.rfind("valp", 0) == 0 || family.rfind("hvalp", 0) == 0 ? (int64_t{7} << 32 | (k % 4) * 2)
                                              : family.rfind("hidxp", 0) == 0               ? (int64_t{6} << 32 | (k % 4) * 2)
                                              : family == "lookp" || family == "lookpw"      ? kStepField2
                                              : family == "homecopy"                        ? (k + 7) % kRegionHomes
                                              : family == "hchkat"                          ? 1 + (std::abs(k) + combo) % 6
                                              : family == "hidxsm"                          ? (int64_t{40 + k} << 32 | kStepSlot2 << 8 | kept[1])
                                              : family == "hsetsm"                          ? (int64_t{7} << 32 | kept[1] << 24 | kStepSlot)
                                              : inItem                                      ? kept[1]
                                              : family == "mksm" || family == "putsm"                            ? (int64_t{40 + k} << 32 | kStepSlot2)
                                              : alone                                       ? kIntsAlone
                                              : family == "hsizew"                          ? 1 + k % 2  // (how many may be read, or changed)
                                                                                             : kStepSlot2;
                        c.emitted = stepRegion(emitted, name, Assembler::Make::Emitted, field ? kiField : kiE, 7, slot, nullptr, kf, slot2, seen, known);
                        c.copied = stepRegion(copied, name, Assembler::Make::Called, field ? kiField : kiC, 7, slot, nullptr, kf, slot2);
                        if (c.emitted == nullptr || c.copied == nullptr) return "no code memory";
                        c.alone = alone;
                        c.known = known;
                        made.push_back(std::move(c));
                    }
                }
            }
            struct Retired {
                std::vector<Case>& made;
                ~Retired() {
                    for (const Case& c : made) retireCode(c.emitted), retireCode(c.copied);
                }
            } retired{made};
            for (const Case& c : made) {
                const int combo = c.combo;
                const int* const regs = c.regs;
                const std::string& name = c.name;
                const int64_t k = c.k;
                uint64_t* const wordsE = &c.words[0];
                uint64_t* const wordsC = &c.words[2];
                for (int input = 0; input < static_cast<int>(slotKinds.size()); input++) {
                    std::vector<Value> frame(static_cast<size_t>(kStepContextSlot + kNativeContextSlots));
                    for (int r = 0; r < kIntRegisterCount; r++)
                        frame[static_cast<size_t>(kIntIn + r)] = Value::integer(ints[(static_cast<size_t>(input) * 5 + static_cast<size_t>(r) * 3 + static_cast<size_t>(combo)) % nInts]);
                    // Two registers the same where the input says, so that comparisons see equal ones.
                    if (input == 3 && nRegs >= 2) frame[static_cast<size_t>(kIntIn + regs[1])] = frame[static_cast<size_t>(kIntIn + regs[0])];
                    if (divides) {
                        Value& d = frame[static_cast<size_t>(kIntIn + regs[1])];
                        if (d.as.i == 0 || d.as.i == -1) d = Value::integer(7);
                    }
                    if (c.known && (family.rfind("hidxp", 0) == 0 || family == "hldsm" || family == "hstsm" || family == "hplacei" || family == "hiref" || family == "hidxsm"))  // (an index within the list, to change as to read)
                        frame[static_cast<size_t>(kIntIn + regs[family == "hplacei" || family == "hiref" || family == "hidxsm" ? 0 : 1])] = Value::integer((input + combo) % 4);
                    if (c.known && (family == "divik" || family == "modik")) {  // (0 to 2^31 - 1, Step::proven: its ends, and beside the last multiple)
                        const int64_t last = INT32_MAX / k * k;
                        const int64_t beside[] = {0, INT32_MAX, k - 1, k, last - 1, last, 65152, 0x55555555 % k + (INT32_MAX / k / 2) * k};
                        frame[static_cast<size_t>(kIntIn + regs[1])] = Value::integer(beside[static_cast<size_t>(input) % 8]);
                    }
                    for (int f = 0; f < kFloatRegisterCount; f++)
                        frame[static_cast<size_t>(kFloatIn + f)] =
                            Value::number(input >= 4 ? floatEdges[(static_cast<size_t>(input - 4) * 16 + static_cast<size_t>(f) + static_cast<size_t>(combo)) % std::size(floatEdges)]
                                                     : static_cast<double>(input * 16 + f) * 0.5 - 3.0);
                    // Two float registers the same, likewise.
                    auto floatSlot = [](int n) { return static_cast<size_t>(kFloatIn + n); };
                    if (input == 3 && nRegs >= 2 && kinds.kind[0] != 'i' && kinds.kind[1] != 'i') frame[floatSlot(regs[1])] = frame[floatSlot(regs[0])];
                    const auto& [s1, s2] = slotKinds[static_cast<size_t>(input) % slotKinds.size()];
                    frame[kStepSlot] = s1;
                    frame[kStepSlot2] = s2;
                    // A box's fields set: what the steps before made, an object of zeros.
                    if (family == "boxi" || family == "boxb" || family == "boxf" || family == "boxs" || family == "boxq" || family == "boxm" || family == "boxn") {
                        frame[kStepSlot].kind = ValueKind::Obj;
                        frame[kStepSlot].as.obj = reinterpret_cast<Obj*>(zeroBox);
                    }
                    // A value to be set in a list's item: of its type, of another, the item itself, another item, another list's.
                    heldObject = family == "hsetsm" || family == "hplacei" || (c.known && family.rfind("hvalp", 0) == 0) ? &checkObjects().ints : nullptr;
                    if (c.known && family.rfind("hvalp", 0) == 0) {
                        const uint64_t head = layout::kKindRef | static_cast<uint64_t>(input % 8) << 32;
                        std::memcpy(&frame[kStepSlot], &head, 8);
                        frame[kStepSlot].as.obj = &checkObjects().ints;
                    } else if (c.known) {
                        frame[kStepSlot] = smallValue(0x1122334455667788ull * static_cast<uint64_t>(input + 1));
                    } else if (family == "hsetsm" && input % 6 != 5) {
                        Value& v = frame[kStepSlot];
                        const uint64_t index = static_cast<uint64_t>(frame[static_cast<size_t>(kIntIn + regs[0])].as.i) & 0xFF;
                        v = smallValue(0x1122334455667788ull * static_cast<uint64_t>(input + 1));
                        if (input % 6 != 0) {
                            const uint64_t head = input % 6 == 1 ? layout::kKindSmall | uint64_t{9} << 32 : layout::kKindRef | (index + (input % 6 == 3 ? 1 : 0)) << 32;
                            const void* const of = input % 6 == 4 ? &checkObjects().floats : &checkObjects().ints;
                            std::memcpy(&v, &head, 8);
                            if (input % 6 != 1) std::memcpy(reinterpret_cast<uint8_t*>(&v) + 8, &of, 8);
                        }
                    }
                    for (const bool flag : {false, true}) {
                        if (flag && input != 0) continue;
                        wordsE[0] = wordsC[0] = 999;
                        wordsE[1] = wordsC[1] = static_cast<uint64_t>(input % 3 == 2 ? 3 : input & 1);  // (3: made again, 0.9.50321)
                        heldShape = input + combo;
                    if (c.known && (family.rfind("hidxp", 0) == 0 || family == "hldsm" || family == "hstsm" || family == "hiref" || family == "hidxsm")) heldShape %= 4;  // (a list with items there)
                        if (c.alone && heldShape % 9 == 2) heldShape++;
                        wideInput = wideFamily(family) ? input + combo % 5 : -1;
                        wideKind = family.rfind("v4", 0) == 0 ? 4 : family.rfind("v2", 0) == 0 ? 2 : family == "boxm" || family == "m4bits" ? 1 : 0;
                        StepOutcome e = runStep(c.emitted, frame, wordsE, flag);
                        StepOutcome s = runStep(c.copied, frame, wordsC, flag);
                        // A step that writes its answer before it leaves, into a register none of its
                        // operands has: that register as it falls where both left (the region gives
                        // it to nothing the way out reads). In an operand's register it is compared.
                        bool apart = writesBeforeLeaving(family) && nRegs > 0 && kinds.kind[0] == 'i';
                        for (int r = 1; r < nRegs; r++) apart = apart && !(kinds.kind[r] == 'i' && regs[r] == regs[0]);
                        if (e.gave == 2 && s.gave == 2 && apart)
                            e.slots[static_cast<size_t>(kIntOut + regs[0])] = s.slots[static_cast<size_t>(kIntOut + regs[0])] = {};
                        cases++;
                        if (!sameOutcome(e, s)) {
                            std::string why = name + " (K " + std::to_string(k) + ", input " + std::to_string(input) + (flag ? ", the flag set" : "") + (pass == 1 ? ", WW_CPU=baseline" : "") +
                                              "): emitted gave " + std::to_string(e.gave) + ", its C++ " + std::to_string(s.gave);
                            for (size_t n = 0; n < e.slots.size(); n++)
                                if (e.slots[n] != s.slots[n]) {
                                    why += "; slot " + std::to_string(n) + " " + std::to_string(e.slots[n].first) + ":" + std::to_string(static_cast<int64_t>(e.slots[n].second)) +
                                           " against " + std::to_string(s.slots[n].first) + ":" + std::to_string(static_cast<int64_t>(s.slots[n].second));
                                    break;
                                }
                            return why;
                        }
                    }
                }
            }
            if (pass == 0 && processorAsked() != askedBefore) asking.insert(family);
        }
    }
    if (compared != nullptr) *compared = cases;
    return "";
}

// ---- Code memory: kept while a thread may be in it, given back after (emitter plan part 2) ----

// A region that counts to `rounds` and gives back `gives`.
void* countingRegion(int64_t rounds, int64_t gives) {
    Assembler a;
    a.contextSlot = kCheckContextSlot;
    const int loop = a.label(), done = a.label();
    a.add("setik_0").ki = 0;
    a.add("setik_1").ki = rounds;
    a.at(loop);
    a.add("jngtii_1_0").jump = done;
    a.add("inci_0");
    a.add("loopback").jump = loop;
    a.at(done);
    a.add("ret").ret = gives;
    return a.finish(exitGiving(-1));
}

// A C++ function a step calls (mkbox's ctx->makeBox) that throws: caught by its guard before the
// region's code, which leaves as it does where the box could not be made (emitter plan part 2).
void* throwingBox(void*, const void*) { throw std::runtime_error("a box that could not be made"); }

std::string checkThrowCaught() {
    static const uint64_t notAClass = 0;
    const int64_t cls = static_cast<int64_t>(reinterpret_cast<intptr_t>(&notAClass));
    Assembler a;
    a.contextSlot = kCheckContextSlot;
    Step& box = a.add("mkbox");
    box.slot = 1, box.slot2 = 2, box.ki = cls;
    a.add("ret").ret = 0;
    void* const code = a.finish(exitGiving(-1));
    if (code == nullptr) return "no code memory";
    std::vector<Value> slots(32 + kNativeContextSlots);
    slots[1].kind = ValueKind::Obj;
    slots[1].as.obj = reinterpret_cast<Obj*>(const_cast<uint64_t*>(&notAClass));
    static const RegionShared shared = [] {
        RegionShared r = noShared();
        r.makeBox = &Guarded<&throwingBox, nullptr>::call;
        return r;
    }();
    checkContext(contextAt(slots.data(), kCheckContextSlot), shared);
    const int64_t gave = runRegion(code, slots.data());
    retireCode(code);
    return gave == -1 ? "" : "a region whose C++ call threw gave " + std::to_string(gave) + ", not its way out";
}

// The stack walked from a C++ function a region calls (emitter plan part 3): mkbox's call, through
// the thunk, the region, the way in, and on into ww's own code, each found by its unwind
// information (what a debugger, a profiler or ww's crash report walks).
void* walkedFrames[64];
int walkedCount = 0;
void* walkingBox(void*, const void*) {
#if defined(_WIN32)
    // As ww's crash report walks (main.cpp): each frame by its unwind information, RtlVirtualUnwind.
    CONTEXT context;
    RtlCaptureContext(&context);
    walkedCount = 0;
    while (walkedCount < 64 && context.Rip != 0) {
        walkedFrames[walkedCount++] = reinterpret_cast<void*>(context.Rip);
        DWORD64 imageBase = 0;
        PRUNTIME_FUNCTION function = RtlLookupFunctionEntry(context.Rip, &imageBase, nullptr);
        if (function == nullptr) {
            context.Rip = *reinterpret_cast<DWORD64*>(context.Rsp);
            context.Rsp += 8;
            continue;
        }
        void* handlerData = nullptr;
        DWORD64 establisher = 0;
        RtlVirtualUnwind(UNW_FLAG_NHANDLER, imageBase, context.Rip, function, &context, &handlerData, &establisher, nullptr);
    }
#else
    walkedCount = backtrace(walkedFrames, 64);
#endif
    return nullptr;
}
bool sameModule(const void* a, const void* b) {
#if defined(_WIN32)
    HMODULE ma = nullptr, mb = nullptr;
    const DWORD flags = GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT;
    return GetModuleHandleExA(flags, static_cast<LPCSTR>(a), &ma) && GetModuleHandleExA(flags, static_cast<LPCSTR>(b), &mb) && ma == mb;
#else
    Dl_info ia{}, ib{};
    return dladdr(a, &ia) != 0 && dladdr(b, &ib) != 0 && ia.dli_fbase == ib.dli_fbase;
#endif
}
std::string checkStackWalk() {
    static const uint64_t aClass = 0;
    const int64_t cls = static_cast<int64_t>(reinterpret_cast<intptr_t>(&aClass));
    Assembler a;
    a.contextSlot = kCheckContextSlot;
    Step& box = a.add("mkbox");
    box.slot = 1, box.slot2 = 2, box.ki = cls;
    a.add("ret").ret = 0;
    size_t bytes = 0;
    void* const code = a.finish(exitGiving(-1), &bytes);
    if (code == nullptr) return "no code memory";
    std::vector<Value> slots(32 + kNativeContextSlots);
    slots[1].kind = ValueKind::Obj;
    slots[1].as.obj = reinterpret_cast<Obj*>(const_cast<uint64_t*>(&aClass));
    static const RegionShared shared = [] {
        RegionShared r = noShared();
        r.makeBox = &Guarded<&walkingBox, nullptr>::call;
        return r;
    }();
    checkContext(contextAt(slots.data(), kCheckContextSlot), shared);
    walkedCount = 0;
    runRegion(code, slots.data());
    retireCode(code);
    const uint8_t* const thunk = static_cast<const uint8_t*>(callThunk());
    const uint8_t* const region = static_cast<const uint8_t*>(code);
    // (ARM64 has no thunk: the region calls the C++ itself.)
    int inThunk = thunk == nullptr ? 0 : -1, inRegion = -1, beyond = -1;
    for (int i = 0; i < walkedCount; i++) {
        const uint8_t* const pc = static_cast<const uint8_t*>(walkedFrames[i]);
        if (inThunk < 0 && inCallThunk(pc)) inThunk = i;
        else if (inThunk >= 0 && inRegion < 0 && pc > region && pc <= region + bytes) inRegion = i;
        else if (inRegion >= 0 && beyond < 0 && sameModule(pc, reinterpret_cast<const void*>(&checkStackWalk))) beyond = i;
    }
    if (walkedCount == 0) return "no stack walked from a region's call";
    if (inThunk < 0) return "the stack walked from a region's call did not find the thunk";
    if (inRegion < 0) return "the stack walked from a region's call did not find the region";
    if (beyond < 0) return "the stack walked from a region's call did not come back into ww past the way in";
    return "";
}

std::string checkCodeMemory() {
    {
        // One reader inside as its region is retired: kept, and still runs; out, given back.
        CodeReader reader;
        void* const code = countingRegion(100, 5);
        if (code == nullptr) return "no code memory";
        // What walks the stack knows it (its unwind information registered as it could run).
        if (!unwindKnown(static_cast<uint8_t*>(code) + 4)) return "a region's unwind information was not registered";
        const CodeStats before = codeStats();
        reader.enter();
        retireCode(code);
        const CodeStats held = codeStats();
        std::vector<Value> slots(32 + kNativeContextSlots);
        if (held.waiting != before.waiting + 1 || held.freed != before.freed) return "code retired with a thread inside was not kept";
        if (run(code, slots.data()) != 5) return "code kept for a thread inside did not run";
        reader.leave();
        reclaimCode();
        const CodeStats after = codeStats();
        if (after.waiting != before.waiting || after.freed != before.freed + 1) return "code retired was not given back once its thread came out";
    }
    {
        // A region made again many times while other threads run it: each answer one a region
        // gave, the old ones given back, never while a thread may be in them.
        constexpr int kThreads = 4, kRemakes = 300;
        std::atomic<void*> published{countingRegion(2000, 0)};
        std::atomic<bool> stop{false};
        std::atomic<int> wrong{0};
        std::atomic<uint64_t> runs{0};
        const CodeStats before = codeStats();
        std::vector<std::thread> threads;
        for (int t = 0; t < kThreads; t++)
            threads.emplace_back([&] {
                CodeReader reader;
                std::vector<Value> slots(32 + kNativeContextSlots);
                while (!stop.load(std::memory_order_relaxed)) {
                    reader.enter();
                    void* const code = published.load(std::memory_order_acquire);
                    const int64_t gave = run(code, slots.data());
                    reader.leave();
                    if (gave < 0 || gave > kRemakes) wrong++;
                    runs++;
                }
            });
        for (int k = 1; k <= kRemakes; k++) {
            void* made;
            {
                // Two regions in one batch, sharing a block, the second never published.
                CodeBatch batch;
                made = countingRegion(2000, k);
                void* const other = countingRegion(10, -7);
                if (made == nullptr || other == nullptr) {
                    stop = true;
                    for (std::thread& t : threads) t.join();
                    return "no code memory";
                }
                batch.close();
                retireCode(other);
            }
            void* const old = published.exchange(made, std::memory_order_acq_rel);
            retireCode(old);
        }
        // (A thread given its turn before they stop, up to two seconds: on a loaded machine none may have had
        // one by now, and the check said so though nothing was wrong, 2 runs in 6 of 0.9.5150's; 2026-12-01.)
        for (int waited = 0; runs.load() == 0 && waited < 2000; waited++) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        stop = true;
        for (std::thread& t : threads) t.join();
        retireCode(published.load());
        reclaimCode();
        const CodeStats after = codeStats();
        if (wrong.load() != 0) return std::to_string(wrong.load()) + " runs of a region made again gave what no region gave";
        if (after.freed - before.freed != kRemakes + 1 || after.waiting != before.waiting)
            return "of " + std::to_string(kRemakes + 1) + " blocks retired, " + std::to_string(after.freed - before.freed) + " given back, " +
                   std::to_string(after.waiting) + " waiting";
        if (runs.load() == 0) return "no thread ran a region made again";
    }
    return "";
}

}  // namespace

size_t emittedChecked() { return emittedCompared; }

std::string check() {
    // Every step's family found by its name, each once (steps.cpp).
    if (std::string wrong = checkCalledFamilies(); !wrong.empty()) return "the steps in C++: " + wrong;
    if (!vectorAsRead()) return "std::vector is not laid out as layout.h reads it";
    if (!stringAsRead()) return "std::string is not laid out as layout.h reads it";
    // A region's answer beside C++'s.
    std::vector<Value> slots(32 + kNativeContextSlots);
    {
        Assembler a;
        a.contextSlot = kCheckContextSlot;
        void* code = mandelbrot(a);
        if (code == nullptr) return "no code memory";
        slots[1] = Value::integer(60), slots[2] = Value::integer(80);
        const int64_t gave = run(code, slots.data());
        if (gave != 0 || slots[3].kind != ValueKind::Int || slots[3].as.i != mandelbrotInC(60, 80))
            return "mandelbrot(60, 80) from its steps gave " + std::to_string(slots[3].as.i) + ", C++ " + std::to_string(mandelbrotInC(60, 80));
        // The VM's flag set: the region leaves at the next loop's end.
        checkFlag = 1;
        const int64_t left = run(code, slots.data());
        checkFlag = 0;
        if (left != -1) return "the flag did not take the region out";
    }
    {
        // Each float register compared with a constant, for each comparison (2026-11-15: in
        // eqfk_8 to eqfk_15 the constant sat one byte off, the predicate after it uncounted).
        static const char* const ops[] = {"lt", "le", "gt", "ge", "eq"};
        static const double values[] = {1.25, 2.5, 3.75};
        std::vector<Value> out(32 + kNativeContextSlots);
        for (int r = 0; r < kFloatRegisterCount; r++) {
            Assembler a;
            a.contextSlot = kCheckContextSlot;
            int s = 0;
            for (double v : values)
                for (const char* op : ops) {
                    a.add("setfk_" + std::to_string(r)).kf = v;
                    a.add(std::string(op) + "fk_" + std::to_string(r)).kf = 2.5;
                    a.add("storeb").slot = s++;
                }
            a.add("ret").ret = 0;
            void* code = a.finish(exitGiving(-1));
            if (code == nullptr) return "no code memory";
            if (run(code, out.data()) != 0) return "a float comparison left the region";
            s = 0;
            for (double v : values)
                for (const char* op : ops) {
                    const std::string o = op;
                    const bool want = o == "lt" ? v < 2.5 : o == "le" ? v <= 2.5 : o == "gt" ? v > 2.5 : o == "ge" ? v >= 2.5 : v == 2.5;
                    const Value& got = out[static_cast<size_t>(s++)];
                    if (got.kind != ValueKind::Bool || got.as.b != want)
                        return o + "fk_" + std::to_string(r) + " of " + std::to_string(v) + " and 2.5 did not give " + (want ? "true" : "false");
                }
        }
    }
    {
        // An int's overflow leaves for the VM before the int is changed.
        Assembler a;
        a.contextSlot = kCheckContextSlot;
        a.add("loadi_0").slot = 1;
        a.add("inci_0");
        a.add("inci_0");
        a.add("storei_0").slot = 2;
        a.add("ret").ret = 0;
        std::vector<Step> out = exitGiving(-1);
        Step store;
        emittedStep("storei_0", store);
        store.slot = 3;
        out.insert(out.begin(), store);
        void* code = a.finish(out);
        if (code == nullptr) return "no code memory";
        slots[1] = Value::integer(INT64_MAX - 1);
        slots[2] = Value::integer(0);
        const int64_t gave = run(code, slots.data());
        if (gave != -1 || slots[3].as.i != INT64_MAX || slots[2].as.i != 0) return "an overflow did not leave as it should";
    }
    // Every emitted step beside its C++ (emitter plan parts 2 and 3).
    if (std::string wrong = checkEmittedSteps(&emittedCompared); !wrong.empty()) return "an emitted step against its C++: " + wrong;
    // Code memory kept while a thread may be in it, given back after.
    if (std::string wrong = checkCodeMemory(); !wrong.empty()) return "code memory: " + wrong;
    if (std::string wrong = checkThrowCaught(); !wrong.empty()) return wrong;
    if (std::string wrong = checkStackWalk(); !wrong.empty()) return wrong;
    return "";
}
#else
std::string check() { return available() ? "" : ""; }
size_t emittedChecked() { return 0; }
#endif

}  // namespace ww::native
