// Native code (M9.5, docs/native-plan.html): machine code made as a program runs, from the
// register stencils that tools/stencils read out of Clang's object file of src/native/stencils.cpp
// when ww.exe was built. This part knows the stencils and puts them together: a region's steps
// copied end to end into code memory, their gaps filled in. What a region is made of, and when,
// is the VM's (registers.cpp and vm.cpp, from step 3 on).
#pragma once

#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

namespace ww::native {

// What fills a stencil's gap (src/native/stencils.cpp names them ww_next and so on).
// HoleSlotAt and HoleSlot2At (ww_slotat, ww_slot2at, 2026-11-14) are the byte offset of the
// frame's slot ww_slot (ww_slot2) itself, built into the instruction that reads or writes it;
// HoleContextAt (ww_ctxat, 2026-11-19) so too: the offset of the region's context (from the
// Assembler's contextSlot), which the VM lays in the frame as the region runs; and HoleListAt
// (ww_listat) that of the context's words for the list ww_slot looks at once (lookAt). Every
// other gap is the distance to what fills it (a word placed after the code, or code).
enum HoleKind : uint8_t {
    HoleNext, HoleJump, HoleExit, HoleFloat, HoleInt, HoleSlot, HoleRet, HoleAttention, HoleSlot2, HoleData, HoleSlotAt, HoleSlot2At,
    HoleContextAt, HoleListAt
};
// A gap: where its 32 bits are in the stencil, and how many bytes of the instruction follow them
// (what its offset is counted from: REL32_1 to REL32_5); for HoleSlotAt and HoleSlot2At, what is
// added to the slot's offset instead (8: its payload).
struct Hole {
    uint32_t offset;
    HoleKind kind;
    uint32_t after;
    uint8_t size;  // HoleData: a constant of the stencil's own, placed beside the code
    uint8_t data[16];
};
struct StencilCode {
    const char* name;
    const uint8_t* code;
    uint32_t size;
    const Hole* holes;
    uint32_t holeCount;
};

// Whether this ww.exe has stencils: built with clang-cl on Windows (elsewhere, until the tool
// reads ELF, ww runs without native code).
bool available();
size_t stencilCount();
const StencilCode* stencil(std::string_view name);  // null where there is none of that name (the table is in name order)

// A region being put together: steps, each a stencil with what fills its gaps, or written by the
// encoder (emitter plan part 2: the steps of steps_x64.cpp), and labels jumps go to. Finished, it
// is machine code in code memory, run as `RegionFn`.
namespace x64 {
class Encoder;
}
struct Step;
// What an emitted step is given besides itself: where the region keeps its context.
struct EmitPlace {
    int64_t contextSlot;
};
// An emitted step's instructions written; whether what follows them is ever reached (not after a
// jump of its own, or a return).
using StepEmitter = bool (*)(x64::Encoder&, const Step&, const EmitPlace&);
struct Step {
    const StencilCode* code = nullptr;
    StepEmitter emit = nullptr;  // where set, the step is written by it, not copied from `code`
    uint8_t regs[3] = {};        // an emitted step's whole number registers, as its name gave them
    double kf = 0;
    int64_t ki = 0;
    int64_t slot = 0;
    int64_t slot2 = 0;
    int64_t ret = 0;
    int jump = -1;  // a label
    int exit = -1;  // the label of this step's own way out, or -1 for the region's
};
// The step named made an emitted one where steps_x64.cpp writes it (its emitter and registers set
// in `st`); false where it is still its stencil.
bool emittedStep(std::string_view name, Step& st);
// The families of steps that are emitted, and how many registers each one's name gives (-1: none
// of that name).
std::vector<std::string_view> emittedFamilies();
int emittedRegisters(std::string_view family);
// Whether steps are emitted where they can be (WW_EMIT=0 says not: every step its stencil).
bool emitting();

class Assembler {
public:
    // How a step is made: emitted where it can be (as `emitting()` says), always its stencil, or
    // always emitted (the check of one against the other).
    enum class Make : uint8_t { Usual, Stencil, Emitted };
    // The step named; an InternalError (std::runtime_error) where there is no such step.
    Step& add(std::string_view stencilName, Make make = Make::Usual);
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

constexpr int kRegionLists = 6;
constexpr int kRegionFields = 16;

// What a region is given besides the frame's slots: the VM's flag (a collection or another
// thread waiting), and for its reads and writes of objects, the core of a parallel section it
// runs on (0 outside one) and the object lent to that core, which only the VM reads. Laid in
// the frame itself, past the function's slots (FunctionProto::nativeContextSlot, 2026-11-19: a
// register held its address before), where the stencils find its words at offsets built in.
constexpr int kRegionHomes = 32;
struct RegionContext {
    const volatile uint8_t* attention;
    uint64_t core;
    const void* band;
    // The lists a region looks at once as it starts (src/native/stencils.cpp, lookAt): for each,
    // its items' address, how many may be read, how many changed, and what they are.
    uint64_t lists[kRegionLists * 4];
    // A loop template's words (stencils.cpp, runLoop): its shape, counter, lists and parameters;
    // from 16, the guards it checks first and what it reads items at (2026-11-13); from 128, the
    // float mixes of kLoopWMixItems; from 192, guards past the sixth (2026-11-15).
    uint64_t t[256];
    // The VM's globals, as a region reads one (B3: the class called to make a value).
    const void* globals;
    // The fields a region looks at once as it starts (stencils.cpp, lookp): each a value, two words;
    // and of those it writes (lookpw), where each is written back as it leaves (0: nowhere).
    uint64_t held[kRegionFields * 2];
    uint64_t heldAt[kRegionFields];
    // Cells a region keeps values in where it has more at once than registers and a value has no
    // slot of its own to be kept in (regions.cpp, spillOne): never read before written.
    uint64_t homes[kRegionHomes];
    // The cells of the variables the function the region runs in captures (its closure's
    // upvalues), as a region reads one (R_GET_UPVALUE, 2026-11-13).
    const void* upvalues;
    // Each byte's value over 255.0, a / 255.0 as a double (unitTable), for loop templates that
    // divide a byte by 255 (2026-11-15): the same number, read, not worked out each time.
    const double* units;
    // The VM the region runs on, and its way of making a value of a value type in a box for a
    // region (2026-11-15, stencils.cpp's mkbox): the box, its bytes zero; null where a collection
    // is due, where the region leaves the making to the VM.
    void* vm;
    void* (*makeBox)(void* vm, const void* cls) noexcept;
    // The running frame's first place (VM::placeOf(frame, 0)), where a value of a value type is
    // made for a variable (stencils.cpp's mkplace; place k is k strides down); null where the
    // frame has none.
    uint8_t* places;
    // How many times a key has gone into or out of any Table (value.h's tableKeysChanged): a
    // bare name found to be no member as the region was made is none while it is unchanged.
    const uint64_t* keys;
    // The VM's way of making room in a packed list a region adds to (2026-11-16, stencils.cpp's
    // push steps): false where a collection is due or the list is not packed, where the region
    // leaves the add to the VM.
    bool (*makeRoom)(void* vm, const void* list) noexcept;
    // The VM's way of looking a key up in a map or a set for a region (2026-11-16, sets-maps-plan
    // part 1, stencils.cpp's mapget and has steps): 1 found (a map's value copied to `out`), 0 not,
    // -1 where the VM looks it up instead.
    int (*findKey)(const void* table, const void* key, void* out) noexcept;
    // And of setting a map's key or adding to a set (part 2, mapset and setadd): 1 done (a set:
    // added), 0 a set that had it, -1 where the VM does it instead.
    int (*setKey)(void* vm, const void* table, const void* key, const void* value) noexcept;
};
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

// A region's machine code, run: the frame's slots, its context, then the registers (all 0 as it
// starts). It gives back where the VM goes on: the instruction, and the stack's top above it.
#if defined(__clang__)
#define WW_REGION_CALL __attribute__((preserve_none))
#else
#define WW_REGION_CALL
#endif
using Lanes = double __attribute__((vector_size(16)));  // two float registers (stencils.cpp)
using RegionFn = int64_t(WW_REGION_CALL *)(void* slots, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t, int64_t,
                                                          int64_t, int64_t, int64_t, Lanes, Lanes, Lanes, Lanes, Lanes, Lanes, Lanes, Lanes);
// Its context is the frame's own, past the function's slots (FunctionProto::nativeContextSlot),
// laid there by the caller (contextAt): the stencils find it at an offset from the frame built
// into them (2026-11-19: a register held its address before).
inline RegionContext& contextAt(void* slots, int64_t contextSlot) {
    return *reinterpret_cast<RegionContext*>(static_cast<uint8_t*>(slots) + contextSlot * 16);
}
inline int64_t runRegion(void* code, void* slots) {
    const Lanes z{0, 0};
    return reinterpret_cast<RegionFn>(code)(slots, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, z, z, z, z, z, z, z, z);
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

// Whether regions are made (ww --interpret, or WW_NATIVE=0, says not).
bool enabled();
void setEnabled(bool on);

// The build's check (ww --native-check): every stencil shaped as the copier shapes it, and
// regions put together and run, their answers beside C++'s; what is wrong, or "".
std::string check();
// How many cases the last check ran of emitted steps beside their stencils.
size_t emittedChecked();

}  // namespace ww::native
