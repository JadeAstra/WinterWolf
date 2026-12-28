// Native code (M9.5, plans/native-plan.html; the emitter plan, plans/emitter-plan.html): machine code
// made as a program runs. Each step of a region is written by the encoder (steps_x64.cpp) or is a
// call of its function in C++ (steps.cpp), and this part puts them together into code memory.
// What a region is made of, and when, is the VM's (regions.cpp and vm.cpp).
#pragma once

#include <atomic>
#include <cstddef>
#include <functional>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace ww::native {

// Whether this ww.exe makes native code: built for x86-64, Windows or Linux.
bool available();

// A region being put together: steps, each written by the encoder (steps_x64.cpp) or a call of
// its C++ (steps.cpp), and labels jumps go to. Finished, it is machine code in code memory, run
// by runRegion.

// The encoder of the processor ww is built for (emitter plan part 5): x64.h's, or on ARM64
// arm64.h's. Both are built everywhere (the check tests each one's forms); a region is written
// by the one of the processor it runs on.
#if defined(__aarch64__) || defined(_M_ARM64)
#define WW_ARM64 1
namespace arm64 {
class Encoder;
}
using Encoder = arm64::Encoder;
#else
#define WW_ARM64 0
namespace x64 {
class Encoder;
}
using Encoder = x64::Encoder;
#endif
struct Step;
// What an emitted step is given besides itself: where the region keeps its context.
struct EmitPlace {
    int64_t contextSlot;
    bool wide = false;  // whether a float register may hold sixteen bytes that count (a Float4's four, 0.9.50408)
};
// An emitted step's instructions written; whether what follows them is ever reached (not after a
// jump of its own, or a return).
using StepEmitter = bool (*)(Encoder&, const Step&, const EmitPlace&);

// ---- Steps in C++ (emitter plan part 3: steps.cpp) ----

// The registers a region gives out. x86-64 (emitter plan part 4): whole numbers i0 to i11, floats
// f0 to f12, each float a whole XMM register of its own. ARM64 (part 5): i0 to i23, f0 to f27.
#if WW_ARM64
constexpr int kIntRegisterCount = 24;
constexpr int kFloatRegisterCount = 28;
constexpr int kRegisterRoom = 32;
#else
constexpr int kIntRegisterCount = 12;
// x86-64: how many bytes past a frame's first slot the register of the frame is (0.10.00002): 128, so that its first sixteen slots, and not
// eight, are a displacement of one byte away.
inline constexpr int kBaseAhead = 128;
constexpr int kFloatRegisterCount = 13;
constexpr int kRegisterRoom = 16;
#endif
// A region's registers as the code before a step's call lays them in its context, and reads them
// back after: the whole number registers, then the floats.
struct StepRegisters {
    int64_t i[kIntRegisterCount];
    int64_t pad[kRegisterRoom - kIntRegisterCount];
    double f[kFloatRegisterCount][2];  // (each whole, sixteen bytes: a Float4's, 0.9.50408)
    double fpad[(kRegisterRoom - kFloatRegisterCount) * 2];
};
// A called step's own constants, kept after the region's code: what its name and the region gave
// it, its registers by level (A, B, C, as steps.cpp names them), and where the frame keeps the
// region's context (bytes from the frame's first slot).
struct StepArgs {
    int64_t ki;
    double kf;
    int64_t slot;
    int64_t slot2;
    int64_t ret;
    int64_t context;
    uint8_t reg[3];
    uint8_t pad[13];
};
static_assert(sizeof(StepArgs) == 64, "a called step's constants are four of the region's 16-byte constants");
// A step's C++ function, called with the frame's slots and its constants: where the region goes on,
// 0 the next step, 1 the step's jump, 2 its way out.
using StepCall = int64_t (*)(void* slots, const StepArgs* args) noexcept;
// A family of steps in C++: its function, and its registers in the order its name gives them, each
// of a kind ('i' a whole number register; 'f' a float's; 'w' a float the step writes, a float's
// register as 'f' is since part 4) and a level (0 to 2, A to C).
struct CalledFamily {
    StepCall call;
    uint8_t count;
    char kind[3];
    uint8_t level[3];
};
const CalledFamily* calledFamily(std::string_view family);  // null where no family is so named
std::vector<std::string_view> calledFamilies();               // in name order
std::string checkCalledFamilies();                            // every name made as the macros make them, none twice

// ww_slot2 of a read or write of a list of whole numbers looked at once (hidxw, hidxwk, hidxow, hsetwi, hsetow), 0.10.00002: its items are ints of
// eight bytes, `lookints` after its look having seen to it, so that no read asks whether they are bytes.
constexpr int64_t kIntsAlone = int64_t{1} << 40;

struct Step {
    StepEmitter emit = nullptr;  // where set, the step is written by it, not copied from `code`
    StepCall call = nullptr;     // its C++ function (steps.cpp): what an emitted step calls where it
                                 // does not do the step itself, or (callOnly) all it does
    bool callOnly = false;
    uint8_t regs[4] = {};        // its registers, in the order its name gives them (the fourth: hchkall's)
    uint8_t levels[3] = {};      // and by level (A, B, C), as its C++ function takes them
    double kf = 0;
    int64_t ki = 0;
    int64_t slot = 0;
    int64_t slot2 = 0;
    int64_t ret = 0;
    int jump = -1;  // a label
    int exit = -1;  // the label of this step's own way out, or -1 for the region's
    bool proven = false;  // a held list's index proven within it before the loop (part 10), or an answer proven to fit (addi, subi, muli): not checked
    // The slot read holds what the step asks, known as the region was made, so not checked: valpb and its like, and hsetsm, a value kept in
    // itself of the step's type; hvalpb and its like, a Ref to an item of the list looked at.
    bool sure = false;
    // A read of a field (getpv, getpi, getpf), 0.10.00002: the cache's word as the region was written, its layout and place built into the
    // code; `readable`: a read just before found that slot to hold an object this core may read.
    uint64_t seen = 0;
    bool readable = false;
    // The items of the list looked at once as this step's slot are where the step before left them, in the step's own register (0.10.00002;
    // x86-64's alone uses it: ssa_code.cpp).
    bool based = false;
    // What this step does with that address (0.10.00002): loses it, reads a list's items by it and leaves it there, leaves it as it was, or leaves it
    // unless its own code names the register (Encoder::namesScratch, asked as the region is written). `based` of a Reads is set from it then.
    enum class Base : uint8_t { Lost, Reads, Kept, Passed };
    Base base = Base::Lost;
    bool fresh = false;  // come to from elsewhere too: nothing is there
    // The object in this step's slot is in the step's own register, a read of another of its fields just before (0.10.00002, x86-64's too).
    bool held = false;
    // The slot holds an object of a class for certain (a method's own object found one before a call), whoever may read it (0.10.00002).
    bool one = false;
    // That object is of the layout `seen` says for certain, a read before having found so (`pins`: this one makes sure of it, whichever way it
    // does what it does, for those after it). An object's layout never changes. (0.10.00002, x86-64's; WW_SHAPE_EACH=1: each looks itself.)
    bool shaped = false;
    bool pins = false;
    // The step before loads the last register this one's name gives, which nothing reads after it: read from that memory by the step's own
    // instruction, where the processor has a form for it (0.10.00002, x86-64's: finish).
    bool takes = false;
};
// The step named made an emitted one where steps_x64.cpp writes it, or a call of its C++ function
// (steps.cpp) where it does not (its emitter, function and registers set in `st`); only the call
// where `calledOnly`. False where there is no such step.
bool emittedStep(std::string_view name, Step& st, bool calledOnly = false);
// The families of steps that are emitted, and how many registers each one's name gives (-1: none
// of that name).
std::vector<std::string_view> emittedFamilies();
int emittedRegisters(std::string_view family);
// The families whose emitted steps write their first register before they may leave for the VM,
// where it is none of their operands' (part 4: mulik as imul into it, then the overflow's jump):
// the region gives that register to nothing the way out reads (regions.cpp), and the check does
// not compare it where the step left.
bool writesBeforeLeaving(std::string_view family);
// Whether steps are emitted where they can be (WW_EMIT=0 says not: every step a call of its C++,
// as the check takes them, which finds whether an emitted step is at fault).
bool emitting();
// Of the function whose regions are being made (on this thread): the cell a way out at an instruction reads, where another of its regions
// may have a way in there, a loop's start or end; else null (regions.cpp, step link).
inline thread_local std::function<const void*(uint32_t)> linkFor;

class Assembler {
public:
    // How a step is made: emitted where it can be, a call of its C++ function where not (as
    // `emitting()` says); always emitted, or always a call (the check of one against the other).
    enum class Make : uint8_t { Usual, Emitted, Called };
    // The step named; an InternalError (std::runtime_error) where there is no such step.
    Step& add(std::string_view stepName, Make make = Make::Usual);
    int label() { return nextLabel_++; }
    void at(int label);
    // The region's machine code, the way out being steps given by `exitSteps` (written after the
    // rest; the overflow and the flag go there). Null where the code memory could not be had.
    void* finish(const std::vector<Step>& exitSteps, size_t* bytes = nullptr);
    // Where a label is in the finished code (a region's other ways in).
    void* address(int label) const;
    // The frame's slot the region's context is kept in as it runs (FunctionProto::
    // nativeContextSlot), which every ww_ctxat gap is filled with the offset of.
    int64_t contextSlot = -1;
    // What the region is (its function and loop), for the listing (WW_NATIVE_LIST) and profilers.
    std::string name;
    // The steps' names, as added (the listing's).
    const std::vector<std::string>& names() const { return names_; }

private:
    std::vector<Step> steps_;
    std::vector<std::string> names_;
    std::vector<std::pair<int, size_t>> labels_;
    int nextLabel_ = 0;
    uint8_t* code_ = nullptr;
    std::vector<size_t> starts_;
};

constexpr int kRegionLists = 10;  // (6 before 0.10.00002)
constexpr int kRegionFields = 16;

// What a region is given besides the frame's slots: the VM's flag (a collection or another
// thread waiting), and for its reads and writes of objects, the core of a parallel section it
// runs on (0 outside one) and the object lent to that core, which only the VM reads. Laid in
// the frame itself, past the function's slots (FunctionProto::nativeContextSlot, 2026-11-19: a
// register held its address before), where the steps find its words at offsets built in.
// (64 since 0.9.50382, 32 before: the physics' Touch2D.cut wanted more, so that the SSA tier refused it, and the first tier alone
// took a second making it.)
constexpr int kRegionHomes = 64;
constexpr int kRegionKept = 16;  // values kept in a region's context (RegionContext::kept)
constexpr int kRegionTries = 4;  // try blocks a call native code makes notes as open (RegionContext::tryAt)
constexpr int kRegionKeptMaking = 4;  // of them, those an object's making uses as it is made
// A frame a call from native code to native code left in (emitter plan part 6): where a callee left
// for the VM, its caller leaves too, and each keeps here the frame the VM is to have for the one it
// called (its function, its first slot, and its way out: where it goes on, the stack's top there,
// whether it missed), for VM::nativeEnter to push, the outermost first.
struct NativeLeft {
    const void* closure;
    void* base;
    uint64_t out;
};
constexpr int kNativeCallLevels = 256;  // how deep calls from native code nest, on any thread
// How many parents up a call from native code looks for its argument's class (argClasses: the class a parameter's
// check asks, or one under it, as CHECK_PARAM takes); WW_EXACT_ARG_CLASSES=1, the very class alone, as before 2026-12-06.
constexpr int kArgClassLevels = 4;
// A trial switch made the default: on unless the variable is set to 0 (2026-12-07, toww's main loop: WW_WAIT_CALLEES,
// WW_WAKE_REFUSED, WW_FUNCTION_CALLS_WEIGHED, WW_BODY_STAYS).
inline bool onUnlessZero(const char* name) {
    const char* given = std::getenv(name);
    return given == nullptr || std::strcmp(given, "0") != 0;
}
inline bool exactArgClasses() {
    static const bool exact = std::getenv("WW_EXACT_ARG_CLASSES") != nullptr;
    return exact;
}
// Whether a table call (ncallv) whose class's callee was dropped (FunctionProto::nativeCallDropped) is a miss of its
// region, as a single callee's (ncall's) is: WW_TABLE_DROPPED_MISSES=1, as before 2026-12-06. Otherwise the VM's call for
// that class alone. (toww's executeOp: one of its six callees dropped, its SSA region was dropped after 256 misses and
// the first tier's behind it, which makes no calls, left to the VM at `op.op.execute(this)` on every guest instruction.)
inline bool tableDroppedMisses() {
    static const bool misses = std::getenv("WW_TABLE_DROPPED_MISSES") != nullptr;
    return misses;
}
// And one of a class not in its table: WW_TABLE_CLASS_MISSES=1, a miss as before 2026-12-06; otherwise the VM's call for
// that class. (toww's executeOp met a seventh of its many op classes, missed 256 times and was dropped as above.)
inline bool tableClassMisses() {
    static const bool misses = std::getenv("WW_TABLE_CLASS_MISSES") != nullptr;
    return misses;
}
// And such a class given a place of the table while the program runs (fillCallTable): WW_TABLE_FIXED=1, none, as
// before 2026-12-06 (the classes met as the region was made alone).
inline bool tableFixed() {
    static const bool fixed = std::getenv("WW_TABLE_FIXED") != nullptr;
    return fixed;
}
// WW_COUNT_SLOW_CALLS=1 (2026-12-06): a table call's (ncallv's) ways to the VM's call counted by why, printed at
// exit: 1 not an object, 2 not an instance, 3 another core's, 4 class number 0, 5 an argument's kind, 6 an
// argument's class, 7 no native levels left, 8 no stack room, 9 attention, 10 no code yet, 11 another class's
// place (a miss), 12 dropped (a miss).
inline std::atomic<uint64_t> slowCallWhy[13];
// (Also called before std::_Exit, where a program ends with threads still running: run.cpp.)
inline void printSlowCalls() {
    static std::atomic<bool> printed{false};
    if (std::getenv("WW_COUNT_SLOW_CALLS") == nullptr || printed.exchange(true)) return;
    static const char* const names[13] = {"", "not an object", "not an instance", "another core's", "class number 0", "argument kind",
                                          "argument class", "no levels left", "no stack room", "attention", "no code yet", "another class (miss)", "dropped (miss)"};
    for (int k = 1; k < 13; k++)
        if (slowCallWhy[k].load() != 0) std::fprintf(stderr, "slow table call: %-22s %llu\n", names[k], static_cast<unsigned long long>(slowCallWhy[k].load()));
}
inline bool countSlowCalls() {
    static const bool count = [] {
        if (std::getenv("WW_COUNT_SLOW_CALLS") == nullptr) return false;
        std::atexit(printSlowCalls);
        return true;
    }();
    return count;
}
struct RegionShared;
struct RegionContext {
    const volatile uint8_t* attention;
    uint64_t core;
    const void* band;
    // The lists a region looks at once as it starts (steps.cpp, lookAt): for each,
    // its items' address, how many may be read, how many changed, and what they are.
    // And past those four of each (from kRegionLists * 4 on), four more of each looked at for floats (0.10.00002): how many 32-bit floats of
    // a List<float32> may be read and how many changed, and each less three, where the first of four at a time may be; 0 for any other list.
    uint64_t lists[kRegionLists * 8];
    // A loop template's words (steps.cpp, runLoop): its shape, counter, lists and parameters;
    // from 16, the guards it checks first and what it reads items at (2026-11-13); from 128, the
    // float mixes of kLoopWMixItems; from 192, guards past the sixth (2026-11-15).
    uint64_t t[256];
    // The VM's globals, as a region reads one (B3: the class called to make a value).
    const void* globals;
    // The fields a region looks at once as it starts (steps.cpp, lookp): each a value, two words;
    // and of those it writes (lookpw), where each is written back as it leaves (0: nowhere).
    uint64_t held[kRegionFields * 2];
    uint64_t heldAt[kRegionFields];
    // Cells a region keeps values in where it has more at once than registers and a value has no
    // slot of its own to be kept in (regions.cpp, spillOne): never read before written.
    // (Sixteen bytes each, 0.9.50408: a float's register kept whole, a Float4's four numbers; a whole number or a float in the first eight.)
    uint64_t homes[kRegionHomes][2];
    // The cells of the variables the function the region runs in captures (its closure's
    // upvalues), as a region reads one (R_GET_UPVALUE, 2026-11-13).
    const void* upvalues;
    // The VM the region runs on.
    void* vm;
    // The running frame's first place (VM::placeOf(frame, 0)), where a value of a value type is
    // made for a variable (steps.cpp's mkplace; place k is k strides down); null where the
    // frame has none.
    uint8_t* places;
    // Calls from native code to native code (emitter plan part 6, the ncall step): how many more may
    // nest from here (from kNativeCallLevels, and never past the VM's frames left); the VM's stack's
    // end, past which no callee's frame and context go; and where a callee that leaves for the VM
    // keeps its frame (the VM's list, and how many it holds).
    int64_t callsLeft;
    const void* stackEnd;
    NativeLeft* left;
    uint64_t* leftCount;
    // What every region of the VM shares that only C++ steps and part 11's read (RegionShared, the VM's own, below):
    // one word, which a call native code makes itself copies (2026-12-02: part 11's eight words more, one by one,
    // made a million calls 1.5 ms slower; with these here a call copies 9 words, 16 before part 11).
    const RegionShared* shared;
    // The region's registers about a step done in C++ (steps.cpp): laid here before its call, read
    // back after. (Sixteen bytes off a whole sixteen reach over two cache lines, or two pages, tens of cycles about each such call: a
    // million values read from a list 19 ms, 38 so. An even number of words before them, checked below.)
    StepRegisters regs;
    // Emitter plan part 8: values (two words each) kept here: an object's fields that are no number, as it is
    // made, and of one kept in registers, as long as it lives (nothing collects meanwhile).
    uint64_t kept[kRegionKept * 2];
    // A whole function's region run as a call native code made (no VM frame of its own, 2026-12-03: toww's executeOp):
    // the try blocks it is inside, each its stack's top (high 32 bits) and its catch block in the run code (low 32), for
    // VM::pushLeftFrames to push as the VM's where it leaves; zero as each call starts (ncall, ncallv).
    uint64_t tries;
    uint64_t tryAt[kRegionTries];
    // Where the function's result is to be made (2026-12-08): its frame's destination (VM::frameDestination), a Value
    // that is a place, set as a region is entered from the VM for a function that takes one; for a callee native code
    // calls, the caller's own where the call came right after a WITH_FRAME_DESTINATION left out (CallInfo::passesDest),
    // else null. mkdest makes the value there, as the VM does; null, it asks the VM (RegionShared::destination).
    const void* dest;
    // Where the places of a callee with places (FunctionProto::nativePlaceCount) start in the line's PlaceArena (0.9.50277): past those
    // of the running frame, or of the nearest frame under it with places, as VM::placesStart finds a frame's; and the arena's end.
    // Copied to each callee (kSharedContextWords), one with places given its own past them. Null as a region is entered from the
    // VM: found the first time a call of a callee with places needs them (plcnext, RegionShared::placesNext).
    uint8_t* placesNext;
    const uint8_t* placesEnd;
    // The region last gone into from another of the function's, no VM between (step link, 0.10.00002: NativeLink::word()): a miss is
    // that one's. Null as the VM or a call goes into one.
    uint64_t linked;
    // What the head of a list the core may change is (type, core, frozen, outside: Obj, layout.h), compared at once (0.10.00002).
    uint64_t ownList;
};
// What every region of a VM reads through its context's `shared`, kept by the VM (VM::regionShared_), the pool set
// for the thread it runs on as a region starts. Each byte's value over 255.0, a / 255.0 as a double (unitTable),
// for loop templates that divide a byte by 255 (2026-11-15): the same number, read, not worked out each time. The
// VM's way of making a value of a value type in a box for a region (2026-11-15, steps.cpp's mkbox): the box, its
// bytes zero; null where a collection is due, where the region leaves the making to the VM. How many times a key
// has gone into or out of any Table (value.h's tableKeysChanged): a bare name found to be no member as the region
// was made is none while it is unchanged. The VM's way of making room in a packed list a region adds to
// (2026-11-16, steps.cpp's push steps): false where a collection is due or the list is not packed, where the
// region leaves the add to the VM. Of looking a key up in a map or a set (sets-maps-plan part 1, steps.cpp's
// mapget and has steps): 1 found (a map's value copied to `out`), 0 not, -1 where the VM looks it up instead. Of
// setting a map's key or adding to a set (part 2, mapset and setadd): 1 done (a set: added), 0 a set that had it,
// -1 where the VM does it instead. Emitter plan part 8: of making an object of a class (steps.cpp's mkobj): what
// `plan` (ObjectPlan) says given, the fields its arguments give to be written by the region; null where the class
// is not as the region saw it, and the VM makes the call; and of checking a value may be given to a field that is
// no number (`field`, an ObjectPlan::Argument). The VM's way of adding a value to a list that is not a packed one
// (steps.cpp's pusho): false where the VM's add would throw or does more (another core's, frozen; a packed list),
// and the VM adds it. Objects made in the code (emitter plan part 11): the thread's pool of blocks
// (objectMemory::Pool, null where the system makes every object), the VM's list of its objects, the bytes it has
// made and the count past which it collects, and whether an enum is being made (part 11.2: an add in the code only
// where none is). Two strings compared as the VM compares them (part 11.4): 1 where `a op b` holds (op '=', 'l' <,
// 'e' <=, 'g' >, 'G' >=); a string's hashCode() as the VM gives it (hashstr where its hash is not worked out yet).
struct RegionShared {
    const double* units;
    void* (*makeBox)(void* vm, const void* cls) noexcept;
    const uint64_t* keys;
    bool (*makeRoom)(void* vm, const void* list) noexcept;
    int (*findKey)(const void* table, const void* key, void* out) noexcept;
    int (*setKey)(void* vm, const void* table, const void* key, const void* value) noexcept;
    void* (*makeObject)(void* vm, const void* plan) noexcept;
    bool (*fitsField)(void* vm, const void* field, const void* value) noexcept;
    bool (*addToList)(void* vm, void* list, const void* value) noexcept;
    void* pool;
    void* objects;
    uint64_t* made;
    const uint64_t* collectAt;
    const int32_t* pendingEnums;
    int (*textOrder)(const void* a, const void* b, int64_t op) noexcept;
    int64_t (*textHash)(const void* s) noexcept;
    // A field read where the place's cache saw another layout (an object of another class, a subclass): the
    // cache made for this object's as the VM's read makes it (a plain field: a value in its slot, a number kept
    // as its payload alone) and its word given; 0 where the VM is to read it (2026-12-03, toww's Instructions).
    uint64_t (*fieldSeen)(void* vm, const void* object, const void* name, void* cache) noexcept;
    // A declared type's check (CHECK_TYPE) the step could not make itself, a subclass's object say: whether the
    // value fits the type (TypeId with kTypeNullable) and class; false where the VM is to check it, and throw.
    bool (*fitsType)(void* vm, const void* value, int64_t type, const void* cls) noexcept;
    // TRY_BEGIN and TRY_END in a loop's region (2026-12-03, toww's runFast: `try { op.isCurrent(...) } catch`): the
    // VM's catch block pushed for the frame the region runs on (its stack's top `top` slots past `base`, its code at
    // `target` in the function's run code), as the VM's TRY_BEGIN pushes it; and the last one taken off where it is
    // that frame's, as TRY_END. False where the VM's top frame is not the one at `base` (a region a call native code
    // makes itself runs with none of its own): the VM does it.
    bool (*tryBegin)(void* vm, const void* base, int64_t top, int64_t target) noexcept;
    bool (*tryEnd)(void* vm, const void* base) noexcept;
    // A table call (ncallv) that met a class with no place of its own in its table (2026-12-06): the call's CallInfo
    // (word 0) and the class's number (word 1), written there as the call goes on as the VM's; the VM gives the class
    // a place, where it may, as native code next gives it back control (VM::nativeEnter, native::fillCallTable), and
    // sets word 0 to 0. Two words of the VM's own.
    uint64_t* tableMissed;
    // The items of the list lent to this core in a parallel section (the context's band, VM::bandObject_) that it may read
    // and change: from bandFrom up to bandTo (0.9.5234: a parallel stream's `it.step(...)`, `this` a Ref into it). Set as
    // native code is entered, with the band.
    uint64_t bandFrom, bandTo;
    // The place given for the result of the function whose frame the region runs on (VM::destinationForRegion, 0.9.5234): its
    // frame's destination, a Value; null where it takes none or the top frame is not the region's.
    const void* (*destination)(void* vm, const void* base) noexcept;
    // SET_PLACE after a call native code made, given no place (0.9.50277: jade_layout's `val p = cell.component.prefSize()`,
    // the call after WITH_PLACE the VM's before): what the call gave (value) copied into the frame's place (an ObjPlace),
    // and the variable's slot (slot) a Ref to it, as VM::setPlace does; false where the VM is to do it.
    bool (*setPlace)(void* vm, const void* value, void* slot, void* place) noexcept;
    // Whether the Ref (value) points at a value of the class cls, as the VM's refClass finds it (0.9.50277, refsub: a Ref into an
    // object or one deeper than an item's, whose class the Ref does not say).
    bool (*refClassIs)(const void* value, const void* cls) noexcept;
    // FIELD_DESTINATION (0.9.50277: jade_layout's `sizesCache = content.sizes()` in Component.sizes, the way its cache is made again, the
    // VM's before): the place the field of the name (an ObjString) keeps a value in, inside the object (obj), into out; null where none.
    void (*fieldDestination)(const void* obj, const void* name, void* out) noexcept;
    // RegionContext::placesNext and placesEnd (0.9.50277, plcnext): found for the context (ctx), past the places of the VM's running frame
    // or the nearest under it with some, the line's arena made where it has none.
    void (*placesNext)(void* vm, void* ctx) noexcept;
    // A call of a class's static that is C++ the VM calls (an ObjNative marked leaf, 0.9.50277: `__text.width(handle, s)` in TextFont.width,
    // step callnat): made as the VM's invoke makes it, the frame at base its slots (call a NativeStaticCall), its result in its slot; false
    // where the VM is to make it (another value there, not one native code may call, an argument the VM boxes, anything thrown).
    bool (*callNative)(void* vm, const void* call, void* base) noexcept;
    // A field of another value type of a value a region makes (0.9.50277, dstv: `Sizes(pref, pref, Size(...))`): the value in `value` (a
    // Ref, a box) written into the one in `made` (a Ref or a box, as mkdest, mkbox, mkplace make it) at the field (a ValueField of
    // the class cls), as the VM's makeFromHeader writes it; false where the VM is to make it (its class not the field's, say).
    bool (*writeField)(void* vm, const void* made, const void* field, const void* cls, const void* value) noexcept;
    // R_SET_PROP of a field kept inside the object (an inline value, 0.9.50277, setinl: `sizesCache = content.sizes()`): the value in `given`
    // (a box or a Ref of the field's class) copied into the object in `obj` as the VM's quick way copies it, its place's cache at `cache`;
    // false where the VM is to write it.
    bool (*setInline)(void* vm, const void* obj, const void* cache, const void* given) noexcept;
    // ITER_NEXT or, `ref` 1, ITER_NEXT_REF of whatever the iterator in `slot` goes through (iternext: a list of a value type's items, bytes, a
    // string): the next item into `out`, 1; none left, 0; what the VM is to do itself (a map, an object, a section's band), -1.
    int (*iterNext)(void* vm, const void* slot, void* out, int64_t ref) noexcept;
    // R_GET_PROP or GET_PROP of a field kept inside the object (getinl: `near.f`, a Frame of an About): a copy of the value into `out`, as the
    // VM gives it; where the place's cache at `cache` has not seen the object's layout, or the field has no value yet, false: the VM's.
    bool (*readInline)(void* vm, const void* obj, const void* cache, void* out) noexcept;
    // R_GET_PATH (0.9.50277, getpath: `e.insets.left`, a field of a value kept inside an object): the field read from the object or Ref in
    // `obj` into `out`, as the VM's quick way reads it by its place's cache at `cache`; false where the VM is to read it.
    bool (*readPath)(void* vm, const void* obj, const void* cache, void* out) noexcept;
    // A value of a value type copied into the object a region made (boxiv, 0.9.50277): the object in `obj`, the field an
    // ObjectPlan::Argument with `inlined`, the value fitsField took.
    void (*writeInline)(void* vm, const void* obj, const void* field, const void* value) noexcept;
    // ITER_INIT of a list, a string or bytes (0.9.50277, iterinit): the iterator made in `slot` from what it holds, as makeIterator
    // makes it; false where the VM is to (anything else, a parallel section's band, another core's object).
    bool (*iterInit)(void* vm, void* slot) noexcept;
    // BUILD_LIST 0 with its TAG_COLLECTION (0.9.50277, mklistt): an empty list of `type` (an ObjTypeInfo) in `slot`, as the VM
    // makes and types it; false where the VM is to (another core).
    bool (*makeList)(void* vm, void* slot, const void* type) noexcept;
    // BUILD_LIST of `count` items with its TAG_COLLECTION (0.9.50277, mklistn: `[e]` of `grid[key, default = []] += [e]`): a list of `type`
    // (an ObjTypeInfo, or null for none) holding the values at `items`, as the VM makes, owns and types it, into `slot` (which may be the
    // first item's); false where the VM is to (another core).
    bool (*makeListOf)(void* vm, void* slot, const void* type, const void* items, int64_t count) noexcept;
    // `a + b` of a list `a` (0.9.50277, listplus): a new list as the VM's + makes it (VM::listPlus: the item, or the items of a collection,
    // after a's), into `out`; false where the VM is to (another core, or what the VM's would throw: an item of another type).
    bool (*listPlus)(void* vm, const void* a, const void* b, void* out) noexcept;
    // OWN_LOCAL of a Ref in `slot` (0.9.50277, ownref): made the variable's own value as the VM's OwnLocal makes it (a copy, in a box
    // where the value is not small); false where the VM is to (another core, a Ref it cannot read now).
    bool (*ownRef)(void* vm, void* slot) noexcept;
    // An object of class `cls` (an ObjClass) made for its initializer called from native code (0.9.50277, mkblank, CallInfo::makes): as
    // VM::construct makes one before the call, being made, into `slot`; false, null there, where the VM is to make it.
    bool (*makeBlank)(void* vm, const void* cls, void* slot) noexcept;
    // `list.sum()` of std's List.sum (0.9.50277, sumlist): the total of a packed List<int> (`want` kTypeInt) or List<float> (kTypeFloat) with
    // no nulls, into `out`, as __num.sum gives it, where `name` (the call's) still finds std's List.sum; false where the VM is to call it
    // (another sum of a program's, another kind of list, an overflow).
    bool (*listSum)(void* vm, const void* list, const void* name, int64_t want, void* out) noexcept;
    // `list.toList()` (0.9.50277, copylist): the list's own toList (the built-in method `name` finds) made into `out`, then typed as the
    // TAG_COLLECTION after it types it where `type` (an ObjTypeInfo) is not null; false (nothing written) where the VM is to call it.
    bool (*copyList)(void* vm, const void* list, const void* name, const void* type, void* out) noexcept;
    // A field written where the place's cache saw another layout (0.9.50371, Drift's `s.vx = ...` of a player's ship and a raider's in
    // turn): fieldSeen's for a write, the word as the VM's SetProp makes it; 0 where the VM is to write it (a setter's, a name kept from
    // some code, a field of a class's type).
    uint64_t (*fieldSet)(void* vm, const void* object, const void* name, void* cache) noexcept;
    // The bytes of a value of the class `cls` a Ref points at inside an object, a box or an item, however deep (0.9.50371: Jade's
    // `transform.after(m)`, its transform kept inside the canvas); null for anything else, or where this core may not read it.
    const uint8_t* (*valueInside)(void* vm, const void* value, const void* cls) noexcept;
    // Whether two values are equal as the VM's == tells (0.9.50371, step eqv): 1 or 0, or -1 where the VM is to tell (a class's own ==, a
    // list, a value in a place).
    int (*sameNow)(void* vm, const void* a, const void* b) noexcept;
    // Where the VM keeps the type arguments the next call is given (step mkobj, 0.10.00049: null as an object is made in the code).
    const void* const* pendingTypeArgs;
};
// What step callnat calls (RegionShared::callNative): kept as long as the region's code is.
struct NativeStaticCall {
    const void* cls = nullptr;   // the class seen in the receiver's slot as the region was made (an ObjClass)
    const void* name = nullptr;  // the static's name (an ObjString)
    // Or a global function called by R_CALL (0.9.50277: compareValues in std's maxOfOrNull): the very one (an ObjNative), slot `receiver`
    // the callee's; cls and name null.
    const void* fn = nullptr;
    int receiver = 0, result = 0, argc = 0;
    uint8_t flags = 0;                // bit k: argument k a constant
    uint8_t x[8] = {};                // each argument's slot, or its constant's number
    const void* constants = nullptr;  // the function's constants
    // Or a built-in method of a string (0.9.50297: strings' `t.split(" ")`, `t.indexOf("a")`, the VM's call before): `builtin` set, `name`
    // the method's, slot `receiver` the string; `type` the type TAG_COLLECTION right after keeps, where one does (the result typed as it
    // types it). cls and fn null.
    bool builtin = false;
    bool bytesRead = false;  // (one of Bytes' number readers, 0.9.50321, found as the region was made: no name compared at each call)
    bool shortens = false;   // (a list's clear or removeLast, 0.10.00002: any list's, its items not looked at)
    bool clears = false;     // (its clear: no name looked up)
    const void* type = nullptr;
    // Or text made as the VM makes it (0.9.50297, strings' build): 1 `x[0] + x[1]`, one of them a string (R_ADD's); 2 BUILD_STRING of the
    // argc parts; 3 and 4 a slice of the string in slot `receiver` by the ints x[0] and x[1], the end left out (3, `..<`) or in (4, `..`),
    // as RANGE right before an index makes it; 5 the character of the string in slot `receiver` at the int x[0]. 6 the code of the char in slot `receiver`. Anything but strings, numbers, bools, characters and null among them: the VM's.
    uint8_t textOp = 0;
    // Or a number worked out as the VM does, whether each is an int or a float (0.10.00006): '+', '-', '*' and '/' of x[0] and x[1], 'n'
    // x[0] negated, 'a' without its sign.
    char numberOp = 0;
    // Or what a list or a set is asked of a value (0.10.00006, VM::valueOpForRegion): 'c', 'i', 'r', 'R', 'A',
    // and std's 'u' union, 't' toSet, 'n' intersect, 's' subtract, 'C' containsAll of a set (the call's type arguments in slot x[1]); beside `builtin`.
    char valueOp = 0;
    // The arguments the slots after the receiver's (0.9.50371: INVOKE, a call of more than R_INVOKE holds, Frostfang's marksDraw of 13).
    bool stack = false;
};
// The context's words every frame shares, which a call native code makes itself (part 6's ncall) copies from the
// caller's context to the callee's: one list for both encoders and both kinds of call, so that a word added to the
// context is not left out of one (2026-12-02: part 11's were, and part 8's addToList; a called region's slow path
// read nothing there).
inline constexpr size_t kSharedContextWords[] = {
    offsetof(RegionContext, attention), offsetof(RegionContext, core),       offsetof(RegionContext, band),
    offsetof(RegionContext, globals),   offsetof(RegionContext, vm),         offsetof(RegionContext, stackEnd),
    offsetof(RegionContext, left),      offsetof(RegionContext, leftCount),  offsetof(RegionContext, shared),
    offsetof(RegionContext, placesNext), offsetof(RegionContext, placesEnd),  offsetof(RegionContext, ownList)};
static_assert(offsetof(RegionContext, regs) % 16 == 0 && offsetof(StepRegisters, f) % 16 == 0 && offsetof(RegionContext, homes) % 16 == 0,
              "a register kept whole lies within a cache line");
// An object a region makes itself (emitter plan part 8): of a class whose initializer only gives fields
// its arguments and constants (ObjClass::initPlan, fieldsPlan), laid out as the region saw it. Kept as
// long as the region's code is.
struct ObjectPlan {
    static constexpr int64_t kBoxData = 40;  // (layout::kValueData: what boxi and boxf count from)
    const void* cls = nullptr;  // (first: step mkobj compares it)
    uint32_t shape = 0;
    // What the maker gives: a payload's 8 bytes or a value (two words), so many bytes from the object's
    // start; and for each field that says whether it has a value yet, its bit of the payloads.
    struct Constant {
        uint32_t offset = 0;
        bool payload = false;
        uint64_t words[2] = {};
        bool number = false, isFloat = false;  // an int's payload, or a float's
    };
    std::vector<Constant> constants;
    std::vector<uint16_t> present;
    // The arguments' fields, in the initializer's order: each argument's number (from 0), where it is kept
    // (bytes from the object's start) and whether it is a float (else an int), as its payload alone.
    struct Argument {
        int argument = 0;
        uint32_t offset = 0;
        bool isFloat = false;
        // Or kept as a value, checked as the VM would check it (its FieldDecl), through this cell.
        const void* declared = nullptr;
        int cell = -1;
        // The check fitsv makes in the code itself, the rest by the VM (fitsField): 0 none; 1 any value (null, a
        // bool, a number, an object); 2 a string; 3 a string or null; 4 a bool.
        uint8_t quick = 0;
        bool asByte = false;  // (a bool's payload, `declared` its FieldDecl: one byte, 0.10.00047)
        // Or a value of a value type kept inside the object (0.9.50277: an ObjClass::InlineField, `declared` its FieldDecl): checked by fitsv
        // (as CHECK_PARAM checks it where the initializer does, checkType and checkClass), its bytes copied in after mkobj by boxiv, and
        // the field's slot, `offset` bytes from the object's start, given a Ref to them.
        const void* inlined = nullptr;
        uint8_t checkType = 0;
        const void* checkClass = nullptr;
    };
    std::vector<Argument> arguments;
    // Its object made in the code (emitter plan part 11, mkobjq): the words of its block as the VM's maker
    // leaves them (the size takeSized keeps, then the object, made by the class's own constructor with the
    // constants and their bits above), so many bytes in all (its pool's size); the bytes the VM counts for
    // it; and where its class keeps its shape, which must still be the plan's. Empty where it is not made so.
    std::vector<uint64_t> ready;
    uint32_t counted = 0;
    const uint32_t* shapeAt = nullptr;
    uint16_t nextAt = 0, coreAt = 0;  // (where the object's own words for its list and its core are)
};
// The most arguments a call native code makes may give (2026-12-04: eight, toww's `flags.setArith(...)` six; four before).
// CallInfo::flags and ::nullable hold a bit for each. (Sixteen, 0.10.00058: `Landscape.surfaceOn`'s call of twelve, the VM's at every corner.)
constexpr int kNativeCallArgs = 16;
// And one through a call's table (CallTableEntry, kept to 72 bytes) or of a C++ function (NativeStaticCall::x).
constexpr int kTableCallArgs = 8, kStaticCallArgs = 8;
// A call a region makes itself (emitter plan part 6): regions.cpp makes it at an RCall of a
// function the region saw, steps_x64.cpp's ncall writes it. Kept as long as the region's code is.
// (Its first 64 bytes read by the shared way into a call as it runs, Shared::Method: a line of their own.)
struct alignas(64) CallInfo {
    const void* closure = nullptr;        // the function seen in slot `f` as the region was made
    const void* cls = nullptr;            // a method's: the class the object in slot `f` is to be of (null: a function's)
    void* const* code = nullptr;          // its slot in the table (FunctionProto::nativeCalled)
    uint64_t* made = nullptr;             // and how many calls native code made of it (FunctionProto::nativeCalled)
    const void* upvalues = nullptr;       // its captured variables' cells
    // Bytes from the caller's first slot, said as the call's code is written: the slot `f`, where the callee's frame starts, the caller's
    // context and the callee's (0.10.00002; all 0: not said yet).
    mutable int32_t fAt = 0, toAt = 0, contextAt = 0, calleeContextAt = 0;
    const void* proto = nullptr;          // its prototype (checked where `byProto`)
    const uint8_t* dropped = nullptr;     // and whether it was taken out of its slot for good (FunctionProto::nativeCallDropped)
    uint64_t missed = 0;                  // the call's way out where it found another function or class, or its callee dropped: a miss
    // The function seen in a variable of the caller's or one it captures (2026-12-04: a local function, made again each
    // time its maker runs): any function of its prototype called, its own captured cells given to the callee (not
    // `upvalues`); another prototype a miss, as another function is. A body put in place only of one that captures nothing.
    // A method of a value type (2026-12-07: `for (p in ps) { p.step(...) }`): the receiver a value of class `cls` where it
    // is kept, a Ref to a list's item or a frame's place, or a box of it, not an object (steps_x64.cpp's valueReceiver).
    bool valueClass = false;
    // Its number where the class's values are kept in the value itself (ObjClass::smallId, ValueKind::Small, 0.9.50277):
    // the receiver may be such a value too, its slot's kind Small and its number in the slot's high 32 bits.
    uint32_t smallId = 0;
    bool byProto = false;
    int f = 0, s = 0, a = 0, argc = 0;    // the call's slots: the function, where its frame starts, its result
    // A setter's call (planSetter): its result not wanted. Where its callee leaves, the frame the VM is given drops it at its return
    // (kOutDropResult, kDropResult), as the VM's own call of a setter (memberSet) does; else its result is pushed where the caller's
    // top is to be, and the caller goes on with its stack one deeper (0.9.50277: jade_controls's ListBox.onEvent, `selected -= 1`, its
    // setter left at `owner?.invalidate()`, then `onSelect(selected)` called on that result, an int).
    bool dropsResult = false;
    uint16_t flags = 0;                   // bit k - 1: argument k a constant
    uint8_t x[kNativeCallArgs] = {};      // each argument's slot, or its constant's number
    uint8_t kinds[kNativeCallArgs] = {};  // the kind each argument in a slot must be (its parameter's check), 0 for any
    const void* constants = nullptr;      // the caller's constants, where an argument is one
    int64_t calleeAt = 0;                 // the callee's frame in native code, in the caller's slots: past its context
    int64_t calleeContext = 0;            // the callee's context, in slots from its frame's first
    int64_t calleeEnd = 0;                // the slots its frame takes, its context with them
    uint64_t left = 0;                    // the caller's way out where its callee left (bit 52 set)
    // Of a method call met by more than one class (part 7.3), one but the last: another class goes on to the
    // next call of the chain, where it is no miss.
    bool chained = false;
    // A body put in place (part 7): its receiver and arguments read where the caller has them (it writes none),
    // put in its frame only where it leaves (step nleft); else put there by the call's check (step inl).
    bool paramsInPlace = false;
    // Of a method call met by more than four (part 7.4, step ncallv): each class's method by the class's
    // number (ObjClass::callId) at (number & tableMask), made as the region is, never changed after; a
    // class not there (or another's place) a miss. Null for any other call.
    const struct CallTableEntry* table = nullptr;
    uint32_t tableMask = 0;
    // The class each argument in a slot must be of, the very class (a parameter of a class's type, CHECK_PARAM),
    // null for any; bit k - 1 of `nullable`: argument k may be null too. Else the call the VM's. (Read as the
    // call's code is emitted, never by native code.)
    const void* classes[kNativeCallArgs] = {};
    uint16_t nullable = 0;
    // For a parameter of a built-in type kept in an object (CHECK_LOCAL of a String, List, Map, Range or Bytes,
    // 2026-12-03: toww's `bus.matches(addr, bytes)`): the ObjType its argument must be, plus one; 0 for any. Null
    // too where `nullable` says. (Read as `classes`.)
    uint8_t objTypes[kNativeCallArgs] = {};
    // For a parameter of a value type kept in the value itself (0.9.50277: colors_values's `blend(over : Rgba, ..)`): the
    // type's number (ObjClass::smallId) its argument's slot must hold, its kind Small; 0 for none. (Read as `classes`.)
    uint32_t smalls[kNativeCallArgs] = {};
    // Its class, for one that came in a box all the same (0.10.00006: Canvas.color's `value`, of a list of colours made one by one).
    const void* smallOf[kNativeCallArgs] = {};
    // For a parameter of a value type kept in a box or a place (0.9.50277: owned_calls's `keep(b : Box)`, given `Box(i, i + 1)`
    // made in a frame's place): bit k set where `classes[k]` is such a type's class, its argument a Ref, none deep, to a frame's
    // place of the class, or a box of it (no instance, which the check of a class's asks for); anything else the VM's call.
    uint16_t valueArgs = 0;
    // Of a table call (ncallv), what a class met after the region was made needs to be given a place of the table
    // while the program runs (fillCallTable, 2026-12-06): the method's name (an ObjString), the kind every callee's
    // result is to be of where the code after the call takes it so (0: any), and the function whose parameters of a
    // class's type gave `classes` (null: none; a callee asking any other checks given no place).
    const void* method = nullptr;
    uint16_t returned = 0;
    const void* checksFrom = nullptr;
    // Right after a WITH_FRAME_DESTINATION left out (2026-12-08): the callee given the caller's RegionContext::dest, where its
    // result is made, as the VM passes its frame's destination on (`return it.moved(...)` in a lambda that replaceAll
    // calls: Ball.moved's `return Ball(...)` made in the list's item, not in a box). Else the callee's dest null.
    bool passesDest = false;
    // Right after a WITH_DESTINATION_AT (0.9.5235): the caller's slot that holds the place the call's result goes to (std's
    // __parallelReplace, `items[index] = transform(item)`: the item, PLACE_INDEX's Ref), given to the callee as its dest,
    // as the VM gives it; -1 for none.
    int16_t destSlot = -1;
    // Right after a WITH_REF_RESULT left out (0.9.50277): a Value that is undefined, given to the callee as its dest, as the
    // VM's WITH_REF_RESULT gives its frame (the caller keeps a Ref the callee gives back where it is: jade_layout's
    // `sizes().pref`, a lambda's `it.moved(...).x`); a Ref given back that is not to a frame's own place taken as it is
    // (refTaken, x86-64). Null for none.
    const void* keptDest = nullptr;
    // The places the callee keeps values of its variables in (FunctionProto::nativePlaceCount, 0.9.50277): given it past the caller's
    // (RegionContext::placesNext), as the VM's ENTER_PLACES gives them; no room, the VM's call. 0 for none.
    int placeCount = 0;
    // A static function of a class called through the class (0.9.50277: GridPane.sizes's `GridPane.numCols(e.cells)`): the class slot `f`
    // must hold, the very one, `closure` the function its statics held as the region was made; the callee given the closure in its slot
    // 0, as the VM's call gives it. Where a static function was ever assigned over (staticFunReplaced), the VM's call. Null for any other.
    const void* staticOf = nullptr;
    // Of a call that met more than one class (0.9.50277): its callee dropped is the VM's call, not a miss, as a table call's (tableDroppedMisses):
    // the caller goes on making the other classes' calls (Component.sizes's `content.sizes()`, GridPane.sizes dropped for leaving at
    // each call, Component.sizes then dropped for its misses, and its callers after it).
    bool droppedNoMiss = false;
    // An object made and its class's initializer called on it (0.9.50277: GridPane.tracks's `Tracks(nc, nr)`, whose initializer works its
    // lists out, no plan of fields: the VM's, so that the whole function was left to the VM, and each of its calls of prefSize, minSize and
    // maxSize a way into their native code and out): the class slot `f` must hold, the very one; `closure` its initializer. The object
    // made first (step mkblank, VM::blankForRegion) in the callee's slot 0, as VM::construct makes it; where it returns, the object no
    // longer being made (its RETURN_INIT's work, which the callee's return leaves out). Null for any other call. (x86-64 alone.)
    const void* makes = nullptr;
    const ObjectPlan* blank = nullptr;  // (that object as it is made, its fields' constants given, 0.10.00058: made in the code; null: by RegionShared::makeBlank)
};
// Set by the VM where a program assigns over a static function or a static holding one (`A.f = { 2 }`, VM::assignStatic): every call of a
// static through its class the VM's from then on (CallInfo::staticOf), as native code checks the class alone. Never cleared.
inline uint8_t staticFunReplaced = 0;
// The names of each BuiltinType's built-in methods (VM::defineMethod notes each, every VM's alike), so that a region knows a call on a
// string reaches C++ alone (0.9.50297, callnat's built-in form): under a lock (native.cpp), as a region may be made on another thread.
void noteBuiltinMethod(int type, std::string_view name);
bool builtinMethodNamed(int type, std::string_view name);
inline constexpr int kBuiltinString = 0, kBuiltinList = 1, kBuiltinBytes = 4;  // BuiltinType::String, ::List, ::Bytes (static_assert in vm.cpp)
// Whether `name` is one of Bytes' number readers (int16, uint16, int32, uint32, float32, int64, float64, 0.9.50321): no object made, no
// WinterWolf code run, an int or a float given, and so callable from native code on any core.
inline bool bytesReader(std::string_view name) {
    return name == "int16" || name == "uint16" || name == "int32" || name == "uint32" || name == "float32" || name == "int64" || name == "float64";
}
// The bytes one of Bytes' whole-number writers writes (putInt16 and its like, 0.10.00014), and 16 for a signed number's; 0 for any other name.
inline int bytesWriter(std::string_view name) {
    return name == "putInt64" ? 8 | 16 : name == "putInt32" ? 4 | 16 : name == "putUint32" ? 4 : name == "putInt16" ? 2 | 16 : name == "putUint16" ? 2 : 0;
}
// CallInfo::kinds of a parameter of type Number (0.9.50277: Font.width's and Font.engineAt's `scale`): an int or a float, no ValueKind.
inline constexpr uint8_t kKindNumber = 0xFE;
// A place of a call's table (CallInfo::table): what ncall's CallInfo holds of one callee.
struct CallTableEntry {
    uint64_t id = 0;               // the class's number; 0 for an empty place
    const void* closure = nullptr; // its method
    void* const* code = nullptr;   // its code's slot (FunctionProto::nativeCalled)
    uint64_t* made = nullptr;      // FunctionProto::nativeCalled
    const uint8_t* dropped = nullptr;
    const void* upvalues = nullptr;
    int64_t context = 0;           // the callee's context, in slots from its frame's first
    int64_t end = 0;               // the slots its frame takes, its context with them
    uint8_t kinds[kTableCallArgs] = {};   // each argument's kind its parameter's check takes, 0 for any
};
static_assert(sizeof(CallTableEntry) == 72, "a call's table's place: 72 bytes");
// A way out's bit: the VM does the instruction it goes to, which a step here could not, so that it is never gone on from into another region
// (step link), nor back into this one, which would leave there again, for good (tests/native_links_again.ww).
constexpr int kOutAgain = 50;
constexpr int kOutReturns = 51;  // a way out's bit: a callee's return, its result on top (part 6)
constexpr int kOutLeft = 52;     // a way out's bit: left under callees, their frames in the VM's list
constexpr int kOutCallSlot = 56; // and in a frame left (NativeLeft::out), from this bit, the slot S of the call it was called by
constexpr int kOutInlined = 53;  // and in a frame left, a mark: left from a body put in place (part 7), its misses the caller's region's
constexpr int kOutClassMiss = 54; // a way out's bit: a miss where a method call met a class its region had not (part 7.3)
constexpr int kOutDropResult = 55; // and in a frame left, a mark: its call's result not wanted (a setter's, CallInfo::dropsResult): kDropResult
// Every C++ function a region calls (the context's above): whatever it throws caught here, before
// the region's code, and answered `failed` (the region leaves, and the VM does the work again,
// throwing where it throws). No C++ exception goes through native code (emitter plan part 2: no
// unwind information makes that safe), and the context's pointers, noexcept, take no function
// that is not guarded so. Guarded<&f, failed>::call.
template <auto F, auto failed>
struct Guarded;
template <typename R, typename... A, R (*F)(A...), auto failed>
struct Guarded<F, failed> {
    static R call(A... a) noexcept {
        try {
            return F(a...);
        } catch (...) {
            return static_cast<R>(failed);
        }
    }
};
// The 256 numbers a region's `units` points at, made once.
const double* unitTable();

// A region's machine code, run (code.cpp's way in: the platform's kept registers kept, the frame's
// slots in rbx, the region's registers all 0 as it starts). It gives back where the VM goes on:
// the instruction, and the stack's top above it.
int64_t runRegion(void* code, void* slots);
// What a region calls a step's C++ through (code.cpp): the function in rax, the arguments as the
// platform passes them; the room its call wants made there, not by the region. ARM64 has none (a
// region calls a step's C++ itself, the stack as the call wants it already): null.
const void* callThunk();
// Whether an address in code is in the thunk a region calls a step's C++ through.
bool inCallThunk(const void* pc);
// What many steps do the same way, once for all of them, called from each (0.10.00002, x86-64): a list looked at, and the way from one region into another. Written out at each step they were a third of all the code
// one step of Frostfang's physics runs through once, more than a core's second cache holds (256 KB on Skylake). Null where there is none
// (ARM64, or WW_SHARED_STEPS=0): the step writes it out.
// Method: all a call of a function or a method asks before its arguments, and its callee's context filled (what `ncall` wrote out at each,
// 366 bytes of code a call, 56 calls a step of Frostfang's deck); Go: the callee's code run, its result found.
enum class Shared { LookInts, LookFloats, LookSingles, LookInt32s, Link, Enter, Method, Go };
const void* sharedStep(Shared which, int k = 0);
// (Not the way into a step's C++: by one shared copy it took some 4 cycles more a call, 0.10.00002, and a step of the physics makes few.)
// The code of each, as the emitter writes it (steps_x64.cpp).
struct SharedCode {
    const char* name;
    std::vector<uint8_t> code;
};
std::vector<SharedCode> sharedCode();
// How many slots a region's context takes (bytecode.h's kNativeContextSlots).
int64_t contextSlots();
constexpr size_t kSharedEntry = 8;  // a look's ways in, one a list: bytes apart, from a whole 128
// ARM64 (emitter plan part 5): where the way in keeps the address a region's return goes back to,
// in bytes above sp (a region never moves sp, and a call of C++ changes lr): ret loads it there.
constexpr int32_t kWayBackAt = 160;
// Its context is the frame's own, past the function's slots (FunctionProto::nativeContextSlot),
// laid there by the caller (contextAt): the steps find it at an offset from the frame built
// into them (2026-11-19: a register held its address before).
inline RegionContext& contextAt(void* slots, int64_t contextSlot) {
    return *reinterpret_cast<RegionContext*>(static_cast<uint8_t*>(slots) + contextSlot * 16);
}

// ---- Code memory (emitter plan part 2: kept, freed and shown; code.cpp) ----

// A thread that runs native code (each VM): marked inside as it goes in, before it looks a region
// up, and outside as it comes out. Plain stores: the thread retiring code makes every processor's
// stores seen before it reads the marks (code.cpp).
struct CodeReader {
    std::atomic<uint32_t> inside{0};
    std::atomic<uint64_t> entries{0};
    CodeReader();
    ~CodeReader();
    CodeReader(const CodeReader&) = delete;
    CodeReader& operator=(const CodeReader&) = delete;
    void enter() {
        entries.store(entries.load(std::memory_order_relaxed) + 1, std::memory_order_relaxed);
        inside.store(1, std::memory_order_relaxed);
        std::atomic_signal_fence(std::memory_order_seq_cst);
    }
    void leave() {
        std::atomic_signal_fence(std::memory_order_seq_cst);
        inside.store(0, std::memory_order_release);
    }
};
// Regions finished while a batch is open on this thread share pages (the builder's builds taken
// at once): written into its blocks, and made runnable as it closes, before any is published. A
// region finished with no batch open has one of its own.
class CodeBatch {
public:
    CodeBatch();
    ~CodeBatch();
    void close();
    // Room for a region of `bytes`, writable till the batch closes (null where none could be had).
    uint8_t* take(size_t bytes, const std::string& name = {});
    static CodeBatch* open();  // this thread's, or null

private:
    uint8_t* take(size_t bytes, const std::string& name, void* block, size_t start);
    CodeBatch* outer_;
    std::vector<void*> blocks_;
};
// A region's code (its first way in), taken out of every list: its pages given back once every
// region sharing them is retired and no thread can be in any.
void retireCode(const void* region);
// Blocks retired and waiting given back where no thread can be in them now.
void reclaimCode();
// The memory this thread keeps for making regions given back (KeptBlocks, ssa.h).
void letBlocksGo() noexcept;
// The program ending, the builds under way given up (0.10.00032): makeRegions asks as it goes, and makes none.
extern std::atomic<bool> givingUp;
struct GivenUp {};
// (Only a thread making regions: code read on another as the program ends, one still translating a function, has nobody to catch it.)
inline thread_local bool makingRegions = false;
inline void mayGiveUp() {
    if (givingUp.load(std::memory_order_relaxed) && makingRegions) [[unlikely]] throw GivenUp{};
}
struct CodeStats {
    size_t blocks;   // holding regions, or waiting
    size_t waiting;  // retired, a thread maybe in them yet
    size_t freed;    // given back
    size_t bytes;    // the pages blocks hold
};
CodeStats codeStats();
// Whether what walks the stack knows the code at `pc` (its unwind information registered).
bool unwindKnown(const void* pc);
// The name of the region whose code is at `code` (its function and where it starts), or "" (ww --profile).
std::string regionNameAt(const void* code);
// Whether `pc` is in native code's memory (ww --profile's samples taken where the program is).
bool inCode(const void* pc);

// What the processor has that emitted steps may use (emitter plan part 4), asked once: each step
// that would gain by one asks, and has a form every x86-64 has where it is missing. WW_CPU=baseline
// gives none of it, each step its plainest form.
struct Processor {
    bool sse41 = false;  // roundsd: floor and ceil in one instruction
    bool popcnt = false, lzcnt = false, bmi1 = false;  // an int's bit counts in one instruction (part 11.3; tzcnt is BMI1's)
    bool avx = false;  // float instructions of three registers (x64.cpp's three)
    bool operator==(const Processor&) const = default;
};
const Processor& processor();
// How many times processor() has been asked (the check: which families depend on it).
uint64_t processorAsked();
// The check's: steps emitted as `p` has it until the guard goes (no regions being made meanwhile).
struct ProcessorAs {
    explicit ProcessorAs(const Processor& p);
    ~ProcessorAs();
    ProcessorAs(const ProcessorAs&) = delete;
    ProcessorAs& operator=(const ProcessorAs&) = delete;
    Processor saved;
};

// Whether regions are made (ww --interpret, or WW_NATIVE=0, says not).
bool enabled();
void setEnabled(bool on);

// The build's check (ww --native-check): the encoder's forms, every emitted step beside its C++,
// and regions put together and run, their answers beside C++'s; what is wrong, or "".
std::string check();
// How many cases the last check ran of emitted steps beside their C++.
size_t emittedChecked();

}  // namespace ww::native
