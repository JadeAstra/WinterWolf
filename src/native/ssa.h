// The SSA tier (emitter plan part S, plans/emitter-plan.html): a region made again as a graph of
// blocks whose values each have one definition, from what the first tier (regions.cpp) made of it.
//
// The first tier reads the run code, follows what each slot holds, and turns each instruction into
// steps, each naming the values it reads and writes as registers of its own (a slot's value as an
// int or a float); then it gives those registers the processor's, and lays the steps out. This tier
// takes the region as the first tier has it just before its registers are given: the steps final,
// the ways in and out and what each way out writes back known. It makes of them a graph, gives its
// values registers its own way, and lays them out with the same steps (both encoders).
//
// Its input is a plain description of the region (Region below), which regions.cpp fills, so that
// nothing here depends on how the first tier works things out.
#pragma once

#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace ww::native {

// Memory of 512 bytes and more, which operator new leaves to the system's heap, kept to be used again (0.10.00002): the making of a long loop's region
// takes and gives back some hundred thousand such blocks, a state or a list of steps each, an eighth of its time. By size, a power of two, up to
// 64 KB; each thread its own, given back to the system as it ends or has no more to make (letBlocksGo). None under a sanitizer.
class KeptBlocks {
#if defined(__SANITIZE_ADDRESS__) || defined(__SANITIZE_THREAD__)
    static constexpr bool kKeeps = false;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer) || __has_feature(thread_sanitizer)
    static constexpr bool kKeeps = false;
#else
    static constexpr bool kKeeps = true;
#endif
#else
    static constexpr bool kKeeps = true;
#endif
    static constexpr int kFrom = 10, kTo = 16;  // (powers of two)
    static constexpr size_t kMost = size_t{4} << 20;  // (of each size)
    struct Block {
        Block* next;
    };
    Block* free_[kTo + 1] = {};
    size_t held_[kTo + 1] = {};
    static int sizeOf(size_t bytes) { return std::max(kFrom, static_cast<int>(std::bit_width(bytes - 1))); }
    static KeptBlocks& mine() {
        thread_local KeptBlocks one;
        return one;
    }

public:
    ~KeptBlocks() { letGo(); }
    void letGo() noexcept {
        for (Block*& first : free_)
            while (first != nullptr) ::operator delete(std::exchange(first, first->next));
        std::fill(std::begin(held_), std::end(held_), size_t{0});
    }
    static void letMineGo() noexcept { mine().letGo(); }
    static void* take(size_t bytes) {
        if (!kKeeps || bytes <= 512 || bytes > size_t{1} << kTo) return ::operator new(bytes);
        KeptBlocks& k = mine();
        const int s = sizeOf(bytes);
        Block* const b = k.free_[s];
        if (b == nullptr) return ::operator new(size_t{1} << s);
        k.free_[s] = b->next;
        k.held_[s] -= size_t{1} << s;
        return b;
    }
    static void give(void* p, size_t bytes) noexcept {
        if (!kKeeps || bytes <= 512 || bytes > size_t{1} << kTo) return ::operator delete(p);
        KeptBlocks& k = mine();
        const int s = sizeOf(bytes);
        if (k.held_[s] >= kMost) return ::operator delete(p);
        auto* const b = static_cast<Block*>(p);
        b->next = k.free_[s];
        k.free_[s] = b;
        k.held_[s] += size_t{1} << s;
    }
};
template <class T>
struct Kept {
    using value_type = T;
    Kept() = default;
    template <class U>
    Kept(const Kept<U>&) {}
    T* allocate(size_t n) { return static_cast<T*>(KeptBlocks::take(n * sizeof(T))); }
    void deallocate(T* p, size_t n) noexcept { KeptBlocks::give(p, n * sizeof(T)); }
    bool operator==(const Kept&) const { return true; }
};
template <class T>
using Many = std::vector<T, Kept<T>>;

// A short list, the first four kept in it (0.9.50408): a step's registers, seldom more than three. Steps are copied by the
// hundred thousand as a region is made, and as vectors each was three allocations a copy.
template <class T>
class Few {
    static constexpr uint32_t kIn = 4;
    uint32_t n_ = 0, room_ = kIn;
    union {
        T in_[kIn];
        T* out_;
    };
    static_assert(std::is_trivially_copyable_v<T> && std::is_trivially_destructible_v<T>);
    void grow(size_t to) {
        const size_t room = std::max(to, static_cast<size_t>(room_) * 2);
        T* const got = static_cast<T*>(::operator new(room * sizeof(T)));
        std::memcpy(static_cast<void*>(got), data(), n_ * sizeof(T));
        if (room_ != kIn) ::operator delete(out_);
        out_ = got;
        room_ = static_cast<uint32_t>(room);
    }
    void take(const T* from, size_t n) {
        n_ = 0;
        if (n > room_) grow(n);
        if (n != 0) std::memcpy(static_cast<void*>(data()), from, n * sizeof(T));
        n_ = static_cast<uint32_t>(n);
    }

public:
    using value_type = T;
    using iterator = T*;
    using const_iterator = const T*;
    Few() {}
    Few(std::initializer_list<T> all) { take(all.begin(), all.size()); }
    Few(const std::vector<T>& all) { take(all.data(), all.size()); }
    Few(const Few& o) { take(o.data(), o.n_); }
    Few(Few&& o) noexcept : n_(o.n_), room_(o.room_) {
        std::memcpy(static_cast<void*>(in_), o.in_, sizeof in_);
        o.n_ = 0, o.room_ = kIn;
    }
    Few& operator=(const Few& o) {
        if (this != &o) take(o.data(), o.n_);
        return *this;
    }
    Few& operator=(Few&& o) noexcept {
        if (this == &o) return *this;
        if (room_ != kIn) ::operator delete(out_);
        n_ = o.n_, room_ = o.room_;
        std::memcpy(static_cast<void*>(in_), o.in_, sizeof in_);
        o.n_ = 0, o.room_ = kIn;
        return *this;
    }
    ~Few() {
        if (room_ != kIn) ::operator delete(out_);
    }
    T* data() { return room_ == kIn ? in_ : out_; }
    const T* data() const { return room_ == kIn ? in_ : out_; }
    T* begin() { return data(); }
    T* end() { return data() + n_; }
    const T* begin() const { return data(); }
    const T* end() const { return data() + n_; }
    size_t size() const { return n_; }
    bool empty() const { return n_ == 0; }
    T& operator[](size_t k) { return data()[k]; }
    const T& operator[](size_t k) const { return data()[k]; }
    T& front() { return data()[0]; }
    const T& front() const { return data()[0]; }
    T& back() { return data()[n_ - 1]; }
    const T& back() const { return data()[n_ - 1]; }
    void clear() { n_ = 0; }
    void push_back(T v) {
        if (n_ == room_) grow(n_ + 1);
        data()[n_++] = v;
    }
    T* erase(T* from, T* to) {
        std::memmove(static_cast<void*>(from), to, static_cast<size_t>(end() - to) * sizeof(T));
        n_ -= static_cast<uint32_t>(to - from);
        return from;
    }
    bool operator==(const Few& o) const { return n_ == o.n_ && std::equal(begin(), end(), o.begin()); }
};
}  // namespace ww::native

namespace ww::native::ssa {

// A register of the first tier's: a slot's value (slots below 0 are the first tier's own: an
// instruction's scratch, the flag, values it renamed), as an int (or a byte) or a float.
enum Cls : uint8_t { Int = 0, Float = 1 };
struct Reg {
    int slot = 0;
    uint8_t cls = Int;
    bool operator<(const Reg& o) const { return slot != o.slot ? slot < o.slot : cls < o.cls; }
    bool operator==(const Reg& o) const { return slot == o.slot && cls == o.cls; }
};

// A step, as the first tier made it: its family's stem, the registers its name gives (`named`, in
// order), what it reads and writes, and what fills the rest of it. A jump goes to an instruction of
// the region (`jumpTo`; past that instruction's first step where `pastTest`) or to one of its own
// instruction's ways out (`jumpExit`); `exit` is the way out it takes where it cannot do its part.
struct Step {
    std::string stem;
    Few<Reg> named, uses, defs;
    int64_t ki = 0;
    double kf = 0;
    int64_t slot = 0, slot2 = 0, ret = 0;
    int jumpTo = -1;
    int jumpExit = -1;
    int exit = -1;
    bool pastTest = false;
    bool proven = false;  // a held list's index proven within it (emitter plan part 10), or an addi's, subi's or muli's result to fit
    bool sure = false;    // the slot read holds what the step asks (a value kept in itself, of its type; an item of its list): nothing to check
    int making = 0;       // which value made here, where keepInRegisters numbered it (0 none)
};

// A way out: where the VM goes on (the instruction and the stack's top there), whether it is a
// miss (a quick way that could not), and what it writes back (steps reading the registers that
// hold each slot's value). Or, where `toEntry` is an instruction of the region, a way to it the VM
// would come back in at: written back, then what that instruction reads loaded, then on.
struct Exit {
    uint32_t at = 0;
    int top = 0;
    bool miss = false;
    Many<Step> stores;
    int toEntry = -1;
    // A whole function's return the VM's quick RETURN could make, its result on top (and checked to be of
    // the type the function returns): a call from native code takes it as the callee's return (part 6).
    bool returns = false;
    // In a body put in place at a call (emitter plan part 7): the call (native::CallInfo). Leaving here, the
    // callee's frame is kept for the VM as part 6's callee's that leaves is, and the caller leaves at its call.
    const void* leaves = nullptr;
    // A miss where a method call met a class its region had not (part 7.3; native::kOutClassMiss).
    bool classMiss = false;
    // Where one of its instruction's steps could not do its part, no miss (an addition past what an int holds): the VM does it (native::kOutAgain).
    bool again = false;
    // Of a body put in place, coming back into its caller having written a field the caller holds: looked at again there, as at a way in.
    bool relook = false;
};

// An instruction of the region: its steps, its ways out (by index), whether its last step goes on
// to the next instruction, and where that is by a way out (`fallExit`: written back, then loaded).
// `known`: reached from a way in (the rest have no code).
struct Instruction {
    uint32_t at = 0;
    bool known = false;
    Many<Step> steps;
    Many<Exit> exits;
    bool fallsThrough = true;
    int fallExit = -1;
    // A call the region makes itself where its first way out (what the VM reads written back) would
    // leave for the VM to make it (emitter plan part 6): its description (native::CallInfo), and the
    // instruction the caller goes on at once the callee has returned, a way in.
    const void* call = nullptr;
    int resumeIns = -1;
    // Or its callee's body put in place (emitter plan part 7): where it starts, the way in of its first
    // instruction (the call checked and its arguments put in its frame first, as part 6's call does).
    int inlineIns = -1;
    // A method call met by two to four classes (part 7.3): after `call` (chained), the calls of the other
    // classes in turn, each with its body's way in where it is put in place (-1: part 6's call).
    std::vector<std::pair<const void*, int>> more;
};

// What a way in loads: each register it reads before writing, from its slot, checked first to hold
// what the region takes it to (`check`, a step on the slot; "" none), where the region leaves at
// once, back to the VM at the instruction (`at`, with the stack's top `top`), where it does not.
struct Load {
    Reg reg;
    std::string check;
    // Where the region comes back in itself, its stores just made (a way out of its own on to this way in):
    // the check only where it takes the slot as entered (what it wrote there it knows).
    std::string within;
};
struct Entry {
    int ins = 0;
    uint32_t at = 0;
    int top = 0;
    std::vector<Load> loads;
    // Then, where the VM comes in here, more registers loaded, each step leaving at once as a check does (0.9.50408: a Float4 variable
    // changed in the loop, `sum = sum + x`, kept in a register: keepInRegisters).
    Many<Step> steps;
    bool way = true;  // one the VM goes in by (not only a way back in that a way out of the region takes)
    const void* leaves = nullptr;  // in a body put in place: as Exit::leaves, where a check leaves at once
};

struct Region {
    std::string name;          // its function and where it starts (the listing's, the profilers')
    int64_t contextSlot = -1;  // where the frame keeps the region's context
    Many<Instruction> ins;
    // The steps before anything else at the first way in, on slots alone (lists and fields looked
    // at once); at every other way in too where `relookAtWays`.
    Many<Step> prologue;
    bool relookAtWays = false;
    // Steps after the first way in's loads, before its first instruction (a loop template's).
    Many<Step> headOps;
    // The ways in: the first (instruction 0) first; and one for every instruction a way out comes
    // back in at (Exit::toEntry), whether the VM comes in there or not.
    Many<Entry> entries;
    // How often each instruction ran a time round, as the region made first counted; -1 not counted.
    std::vector<double> perRound;
    // The registers there are: whole numbers and floats; the flag's register, and the first tier's
    // register for the flag (its slot), whose values are always in that register.
    int intRegisters = 0, floatRegisters = 0;
    int flagRegister = 0, flagSlot = 0;
    // Of a whole function's: each way to a return goes on into a loop left to its own region (0.10.00002): called by its callers, never put
    // in place, as only a frame of its own can go on into that one (step link).
    bool onIntoLoops = false;
    // Whether it reads a variable its function captures: put in place, only of the very function it was described for.
    bool readsCaptured = false;
};

// The graph made of a region (ssa.cpp), checked, and listed.
struct Graph;
struct GraphDeleter {
    void operator()(Graph* g) const;
};
using GraphPtr = std::unique_ptr<Graph, GraphDeleter>;
// The graph of `r`, or null where it cannot be made (why, in `why`).
GraphPtr build(const Region& r, std::string& why);
// What is wrong with a graph: every use defined on every way to it, every way out with its frame
// state, each block's edges both ways; "" where nothing is.
std::string check(const Graph& g);
// The graph as text (WW_DUMP_SSA).
std::string list(const Graph& g);
// How many blocks, values and phis it has (the tally WW_SSA_STATS reports).
struct Size {
    size_t blocks = 0, values = 0, phis = 0, states = 0;
};
Size sizeOf(const Graph& g);

// What WW_SSA asks for: two tiers, the default (`on`, below); the first tier alone (`0` or `off`); the graph made of every region the first
// tier makes, checked and dropped (`graph`); and its registers given and its code laid out with
// them, checked and dropped (`registers`); or every region it makes but those that count (made first)
// made by the SSA tier too, where it can, and gone into first, the first tier's kept behind it (`on`);
// or by the SSA tier alone (`only`); or by both, compared as they run (`compare`, VM::nativeEnter).
// WW_SSA_CHECK=1: its graph, registers and code checked as they are made (always where compared).
enum class Mode : uint8_t { Off, Graph, Registers, On, Only, Compare };
Mode mode();
// Each region the first tier makes, given to the SSA tier as `mode()` says (regions.cpp, before its
// registers are given): its graph made and checked. A graph found wrong is said on stderr, with
// the region's name, and so is every refusal where WW_SSA_STATS is set.
void take(const Region& r, bool dumping);
// The region made by the SSA tier (WW_SSA=on): each way in the VM goes in by (the first first), with
// its address in the code; none where the tier refuses it (the first tier then makes it).
std::vector<std::pair<uint32_t, void*>> make(const Region& r, bool dumping, std::vector<std::string>* names);

// A callee's body put in place at a call (emitter plan part 7, ssa_inline.cpp): `body`, the callee's
// whole-function region as the first tier described it, joined to `r` after its instructions, its
// frame's slots `calleeAt` on (past the caller's context), its own registers given numbers of their
// own (from `ownFrom` down); its return the caller's way in after the call (`resumeIns`), its result in
// slots `s` and `a`; every other way out, and every check of a way in, leaving as part 6's callee
// that leaves does (`call`, native::CallInfo). `at`: the body's way in, which the call then goes into.
// False, `r` as it was, where the body has a step whose slots it cannot rename ("why").
bool putInPlace(Region& r, int callIns, int resumeIns, const Region& body, int64_t calleeAt, int s, int a, const void* call, int ownFrom, int& at,
                std::string& why, const Exit* flowFrom = nullptr, Many<Step>* checks = nullptr);
// Whether a body may be put in place as part of the caller's code itself (`flowFrom` above, emitter plan part
// 7.2): the caller's values going on in its registers through the body and back, the call's way out (`callIns`'s
// first, which writes back the caller's frame) written back only where the body leaves, which putInPlace
// then adds to each of the body's ways out. Not where the body writes its receiver or an argument, reads
// one in memory that the call's way out would write first, returns other than by a jump, or a bool lives
// in the flag across the call.
bool canFlow(const Region& r, int callIns, const Region& body, const void* call);
// Why canFlow last answered no.
extern thread_local std::string flowRefused;
// The objects the region makes and nothing keeps (emitter plan part 8, ssa_objects.cpp), their fields kept in
// registers and they made only where the region leaves with the VM to see them; how many. WW_ESCAPE=0: none.
int keepInRegisters(Region& r);
// What a step does with the frame's slots (ssa_objects.cpp): those it reads and those it writes; false where it may
// touch any.
bool slotsOf(const Step& s, std::vector<int>& reads, std::vector<int>& writes);
// Class checks and field reads that one before answers, and copies of slots nothing reads then (emitter plan
// part 9.2, ssa_clean.cpp): how many steps left out. WW_CLEAN=0: none.
int cleanUp(Region& r);
// WW_NATIVE_LEAVE=n (part 8.4): the region left at each of its ways out now and then, each n-th time any is come to.
void leaveNowAndThen(Region& r);
// A region's description as text (WW_DUMP_DESCRIPTION).
std::string describe(const Region& r);

}  // namespace ww::native::ssa
