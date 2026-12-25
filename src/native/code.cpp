// Code memory (emitter plan part 2: code kept, freed and shown). See native.h.
//
// A region's code is written into a block: a reservation of address space whose pages are taken
// as regions are written into it, made runnable (and never written again) as the batch that wrote
// them closes, and given back once every region in it is retired and no thread can be in any of
// them. Regions made together (the builder's builds taken at once, or one made in place) share a
// block's pages; nothing is written into a block once it can run (the plan's rule).
//
// No thread can be in a retired region once every thread that was inside native code as it was
// retired has come out: each VM marks itself inside before it looks a region up (VM::nativeEnter),
// and the retirer, after taking the region out of the lists, makes every processor's stores seen
// (FlushProcessWriteBuffers, or membarrier on Linux) before it reads the marks. A thread not yet
// marked inside then finds only the lists without the region; one marked inside is waited for.
//
// Each block's regions are shown to what walks the stack (debuggers, crash dumps, profilers) as
// functions whose return address is on top of the stack, as it is between a region's steps
// (Windows: RtlAddFunctionTable; Linux: an .eh_frame given to __register_frame); and, with
// WW_PERF_MAP=1 on Linux, by name to perf (/tmp/perf-<pid>.map: a region's function and where in
// it the region starts).

#include "native.h"
#include "arm64.h"
#include "x64.h"

#include <atomic>
#include <random>
#include <algorithm>
#include <stdexcept>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <string>
#include <vector>

#if WW_NATIVE && defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif WW_NATIVE
#include <linux/membarrier.h>
#include <sys/mman.h>
#include <sys/syscall.h>
#include <unistd.h>
extern "C" void __register_frame(void*);
extern "C" void __deregister_frame(void*);
#endif

namespace ww::native {

void* lowMemory(size_t bytes) {
#if defined(_WIN32) && defined(_M_X64)
    // From a place not the same each time, on by sixteen megabytes until one is free.
    static std::atomic<uint32_t> from{static_cast<uint32_t>(std::random_device{}() % 1024)};
    const uint32_t first = from.fetch_add(1);
    for (uint32_t k = 0; k < 96; k++) {
        const uintptr_t at = 0x10000000u + ((first * 0x10000ull + k * 0x1000000ull) % 0x60000000ull);
        if (void* const p = VirtualAlloc(reinterpret_cast<void*>(at), bytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE); p != nullptr) return p;
    }
    return nullptr;
#elif defined(__linux__) && defined(__x86_64__)
    void* const p = mmap(nullptr, bytes, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_32BIT, -1, 0);
    return p == MAP_FAILED ? nullptr : p;
#else
    (void)bytes;
    return nullptr;
#endif
}

namespace {

// ---- The system's memory ----

// A page of the system's: 4 KB, or on ARM64 Linux maybe 16 or 64 (emitter plan part 5).
size_t systemPage() {
#if WW_NATIVE && !defined(_WIN32)
    const long p = sysconf(_SC_PAGESIZE);
    return p >= 4096 && (p & (p - 1)) == 0 ? static_cast<size_t>(p) : 4096;
#else
    return 4096;
#endif
}
const size_t kPage = systemPage();
constexpr size_t kBlockReserve = 256 * 1024;
constexpr size_t kBlockHead = 64;  // a block's first bytes: its unwind information (Windows)
constexpr size_t kUnwindAt = 16;

uint8_t* reserve(size_t bytes) {
#if WW_NATIVE && defined(_WIN32)
    return static_cast<uint8_t*>(VirtualAlloc(nullptr, bytes, MEM_RESERVE, PAGE_NOACCESS));
#elif WW_NATIVE
    void* at = mmap(nullptr, bytes, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    return at == MAP_FAILED ? nullptr : static_cast<uint8_t*>(at);
#else
    (void)bytes;
    return nullptr;
#endif
}
bool commit(uint8_t* at, size_t bytes) {
#if WW_NATIVE && defined(_WIN32)
    return VirtualAlloc(at, bytes, MEM_COMMIT, PAGE_READWRITE) != nullptr;
#elif WW_NATIVE
    return mprotect(at, bytes, PROT_READ | PROT_WRITE) == 0;
#else
    (void)at, (void)bytes;
    return false;
#endif
}
bool runnable(uint8_t* at, size_t bytes) {
#if WW_NATIVE && defined(_WIN32)
    DWORD old;
    if (!VirtualProtect(at, bytes, PAGE_EXECUTE_READ, &old)) return false;
    FlushInstructionCache(GetCurrentProcess(), at, bytes);
    return true;
#elif WW_NATIVE
    if (mprotect(at, bytes, PROT_READ | PROT_EXEC) != 0) return false;
    __builtin___clear_cache(reinterpret_cast<char*>(at), reinterpret_cast<char*>(at + bytes));
    return true;
#else
    (void)at, (void)bytes;
    return false;
#endif
}
void giveBack(uint8_t* at, size_t reserved) {
#if WW_NATIVE && defined(_WIN32)
    (void)reserved;
    VirtualFree(at, 0, MEM_RELEASE);
#elif WW_NATIVE
    munmap(at, reserved);
#else
    (void)at, (void)reserved;
#endif
}

// Every processor's stores made seen by this thread, and its loads after this made after theirs:
// what lets a thread mark itself inside with a plain store. False where the system has no way
// (then no code is ever given back).
bool barrierEverywhere() {
#if WW_NATIVE && defined(_WIN32)
    FlushProcessWriteBuffers();
    return true;
#elif WW_NATIVE
    static const bool registered = syscall(__NR_membarrier, MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED, 0, 0) == 0;
    return registered && syscall(__NR_membarrier, MEMBARRIER_CMD_PRIVATE_EXPEDITED, 0, 0) == 0;
#else
    return false;
#endif
}

// ARM64 (emitter plan part 5): code just made runnable seen by every core before any runs it. Its
// words reach every core's instruction cache as runnable() made them right (ic ivau reaches them
// all), but a core may hold what it fetched before in its pipeline: membarrier's SYNC_CORE has each
// thread of the process run a context-synchronizing event (as isb) before it goes on. Where the
// system has none (an older kernel, or QEMU's user mode), the way in runs isb itself before every
// region, which every region is run through (runRegion): coresSynced() says which.
#if WW_NATIVE && WW_ARM64 && !defined(_WIN32)
bool coresSyncedNow() {
#ifdef MEMBARRIER_CMD_PRIVATE_EXPEDITED_SYNC_CORE
    static const bool registered = syscall(__NR_membarrier, MEMBARRIER_CMD_REGISTER_PRIVATE_EXPEDITED_SYNC_CORE, 0, 0) == 0;
    return registered;
#else
    return false;
#endif
}
bool coresSynced() {
    static const bool can = coresSyncedNow();
    return can;
}
void syncCores() {
#ifdef MEMBARRIER_CMD_PRIVATE_EXPEDITED_SYNC_CORE
    if (coresSynced()) syscall(__NR_membarrier, MEMBARRIER_CMD_PRIVATE_EXPEDITED_SYNC_CORE, 0, 0);
#endif
}
#else
void syncCores() {}
[[maybe_unused]] bool coresSynced() { return false; }
#endif

// ---- Blocks ----

struct Block {
    uint8_t* base = nullptr;
    size_t reserved = 0;
    size_t committed = 0;
    size_t used = 0;
    int regions = 0;      // written into it and not yet retired
    bool open = true;     // still being written by its batch
    // Each region written into it: where it starts and ends, and its name.
    struct Placed {
        size_t start, end;
        std::string name;
    };
    std::vector<Placed> placed;
    // What walks the stack is told of its regions (registerUnwind), till it is given back.
#if WW_NATIVE && defined(_WIN32)
    std::vector<RUNTIME_FUNCTION> table;
#elif WW_NATIVE
    std::vector<uint8_t> frames;  // .eh_frame: a CIE, an FDE for each region, a 0 to end
#endif
    bool registered = false;
};
struct Waiting {
    Block* block;
    // The readers inside native code as the block was retired, and how many times each had gone in.
    std::vector<std::pair<const CodeReader*, uint64_t>> inside;
};

std::mutex codeLock;
std::map<uintptr_t, Block*>& blocks() {
    static auto* b = new std::map<uintptr_t, Block*>;  // never freed: blocks may be retired as the program ends
    return *b;
}
std::vector<Waiting>& waiting() {
    static auto* w = new std::vector<Waiting>;
    return *w;
}
std::vector<CodeReader*>& readers() {
    static auto* r = new std::vector<CodeReader*>;
    return *r;
}
size_t freedBlocks = 0;
bool neverFree = false;  // the system gave no barrier once: nothing is given back after

// ---- Shown to what walks the stack ----

#if WW_NATIVE && !defined(_WIN32)
void uleb(std::vector<uint8_t>& out, uint64_t v) {
    do {
        uint8_t b = v & 0x7F;
        v >>= 7;
        out.push_back(v != 0 ? (b | 0x80) : b);
    } while (v != 0);
}
void word32(std::vector<uint8_t>& out, size_t at, uint32_t v) {
    for (int i = 0; i < 4; i++) out[at + static_cast<size_t>(i)] = static_cast<uint8_t>(v >> (8 * i));
}
void word64(std::vector<uint8_t>& out, uint64_t v) {
    for (int i = 0; i < 8; i++) out.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
// The CIE every region's FDE points back to (`out` begun with it): augmentation "zR", FDEs'
// addresses absolute. x86-64: code alignment 1, data alignment -8, the return address column 16
// (rip); the frame address rsp + 8, the return address at it - 8. ARM64 (part 5): code alignment
// 4, the return address column 30 (lr); a region never moves sp, and the way in keeps where it
// goes back to at sp + kWayBackAt: the frame address sp, lr at it + kWayBackAt.
void regionCie(std::vector<uint8_t>& out) {
    out.assign(4, 0);
    for (uint8_t x : {uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{1}, uint8_t{'z'}, uint8_t{'R'}, uint8_t{0}}) out.push_back(x);
#if WW_ARM64
    uleb(out, 4);
    out.push_back(0x78);  // -8
    uleb(out, 30);
    uleb(out, 1);
    out.push_back(0x00);                                      // DW_EH_PE_absptr
    out.push_back(0x0C), out.push_back(31), out.push_back(0);  // DW_CFA_def_cfa sp, 0
    static_assert(kWayBackAt % 8 == 0 && kWayBackAt / 8 < 64, "the way back's place, one byte of sleb128");
    out.push_back(0x11), out.push_back(30), out.push_back(static_cast<uint8_t>(-(kWayBackAt / 8) & 0x7F));  // DW_CFA_offset_extended_sf lr
#else
    uleb(out, 1);
    out.push_back(0x78);  // -8
    uleb(out, 16);
    uleb(out, 1);
    out.push_back(0x00);  // DW_EH_PE_absptr
    out.push_back(0x0C), out.push_back(7), out.push_back(8);  // DW_CFA_def_cfa rsp, 8
    out.push_back(0x90), out.push_back(1);                     // DW_CFA_offset rip, cfa - 8
#endif
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, 0, static_cast<uint32_t>(out.size() - 4));
}
#endif

// Under codeLock, as the block is made runnable: its regions shown to what walks the stack, each a
// function whose return address is on top of the stack (rsp), the frame above it the caller's.
void registerUnwind(Block* b) {
    if (b->placed.empty()) return;
#if WW_NATIVE && defined(_WIN32)
    for (const Block::Placed& p : b->placed) {
        RUNTIME_FUNCTION f{};
        f.BeginAddress = static_cast<DWORD>(p.start);
        f.EndAddress = static_cast<DWORD>(p.end);
        f.UnwindData = kUnwindAt;  // the UNWIND_INFO in the block's head: no prologue, nothing saved
        b->table.push_back(f);
    }
    b->registered = RtlAddFunctionTable(b->table.data(), static_cast<DWORD>(b->table.size()), reinterpret_cast<DWORD64>(b->base)) != FALSE;
#elif WW_NATIVE
    std::vector<uint8_t>& out = b->frames;
    regionCie(out);
    for (const Block::Placed& p : b->placed) {
        const size_t at = out.size();
        out.resize(at + 8);
        word32(out, at + 4, static_cast<uint32_t>(at + 4));  // back to the CIE, from this field
        word64(out, reinterpret_cast<uint64_t>(b->base + p.start));
        word64(out, p.end - p.start);
        uleb(out, 0);
        while ((out.size() % 8) != 0) out.push_back(0);
        word32(out, at, static_cast<uint32_t>(out.size() - at - 4));
    }
    out.resize(out.size() + 4, 0);
    __register_frame(out.data());
    b->registered = true;
#endif
}
void deregisterUnwind(Block* b) {
    if (!b->registered) return;
#if WW_NATIVE && defined(_WIN32)
    RtlDeleteFunctionTable(b->table.data());
#elif WW_NATIVE
    __deregister_frame(b->frames.data());
#endif
    b->registered = false;
}

// WW_PERF_MAP=1 (Linux): each region, as it can run, a line of /tmp/perf-<pid>.map, which perf
// reads to name what it samples there. WW_PERF_MAP=<a file> (anywhere): written there, to see how many bytes each is.
FILE* perfMap() {
#if WW_NATIVE
    static FILE* const map = [] {
        const char* named = std::getenv("WW_PERF_MAP");
        if (named == nullptr || *named == 0 || std::string(named) == "0") return static_cast<FILE*>(nullptr);
        if (std::strlen(named) > 1) return std::fopen(named, "a");
#if defined(_WIN32)
        return static_cast<FILE*>(nullptr);
#else
        char path[64];
        std::snprintf(path, sizeof path, "/tmp/perf-%d.map", static_cast<int>(getpid()));
        return std::fopen(path, "a");
#endif
    }();
    return map;
#else
    return nullptr;
#endif
}
void tellPerf(const Block* b) {
#if WW_NATIVE
    FILE* const map = perfMap();
    if (map == nullptr) return;
    for (const Block::Placed& p : b->placed)
        std::fprintf(map, "%llx %llx ww %s\n", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(b->base + p.start)),
                     static_cast<unsigned long long>(p.end - p.start), p.name.empty() ? "region" : p.name.c_str());
    std::fflush(map);
#else
    (void)b;
#endif
}

void freeBlock(Block* b) {
    deregisterUnwind(b);
    blocks().erase(reinterpret_cast<uintptr_t>(b->base));
    giveBack(b->base, b->reserved);
    delete b;
    freedBlocks++;
}

Block* blockOf(const void* code) {
    auto& all = blocks();
    const uintptr_t at = reinterpret_cast<uintptr_t>(code);
    auto it = all.upper_bound(at);
    if (it == all.begin()) return nullptr;
    --it;
    Block* b = it->second;
    return at < it->first + b->reserved ? b : nullptr;
}

// Under codeLock: each waiting block whose readers have all come out (or gone) given back.
void reclaimLocked() {
    auto& w = waiting();
    for (size_t k = 0; k < w.size();) {
        bool out = true;
        for (const auto& [reader, entries] : w[k].inside)
            if (reader->inside.load(std::memory_order_acquire) != 0 && reader->entries.load(std::memory_order_relaxed) == entries) {
                out = false;
                break;
            }
        if (!out) {
            k++;
            continue;
        }
        freeBlock(w[k].block);
        w.erase(w.begin() + static_cast<std::ptrdiff_t>(k));
    }
}

thread_local CodeBatch* openBatch = nullptr;

}  // namespace

// ---- Readers ----

CodeReader::CodeReader() {
    std::lock_guard<std::mutex> hold(codeLock);
    readers().push_back(this);
}
CodeReader::~CodeReader() {
    std::lock_guard<std::mutex> hold(codeLock);
    std::erase(readers(), this);
    for (Waiting& w : waiting()) std::erase_if(w.inside, [&](const auto& p) { return p.first == this; });
    reclaimLocked();
}

// ---- Batches ----

CodeBatch::CodeBatch() : outer_(openBatch) { openBatch = this; }
CodeBatch::~CodeBatch() {
    close();
    openBatch = outer_;
}
void CodeBatch::close() {
    std::lock_guard<std::mutex> hold(codeLock);
    for (void* opened : blocks_) {
        Block* b = static_cast<Block*>(opened);
        b->open = false;
        if (b->regions == 0) {
            // Nothing in it (a region that could not be finished, or retired before it could run).
            freeBlock(b);
            continue;
        }
        runnable(b->base, b->committed);
        registerUnwind(b);
        tellPerf(b);
    }
    if (!blocks_.empty()) syncCores();
    blocks_.clear();
    reclaimLocked();
}
uint8_t* CodeBatch::take(size_t bytes, const std::string& name) {
    std::lock_guard<std::mutex> hold(codeLock);
    Block* b = blocks_.empty() ? nullptr : static_cast<Block*>(blocks_.back());
    const size_t start = b == nullptr ? 0 : (b->used + 63) & ~size_t{63};
    if (b == nullptr || start + bytes > b->reserved) {
        b = new Block;
        b->reserved = std::max((kBlockReserve + kPage - 1) & ~(kPage - 1), (kBlockHead + bytes + kPage - 1) & ~(kPage - 1));
        b->base = reserve(b->reserved);
        if (b->base == nullptr || !commit(b->base, kPage)) {
            if (b->base != nullptr) giveBack(b->base, b->reserved);
            delete b;
            return nullptr;
        }
        b->committed = kPage;
        // The block's head: on Windows the unwind information every region in it shares (version 1,
        // no prologue, nothing saved, no frame register: the return address on top of the stack).
        std::memset(b->base, 0xCC, kBlockHead);
        b->base[kUnwindAt] = 1, b->base[kUnwindAt + 1] = 0, b->base[kUnwindAt + 2] = 0, b->base[kUnwindAt + 3] = 0;
        b->used = kBlockHead;
        blocks()[reinterpret_cast<uintptr_t>(b->base)] = b;
        blocks_.push_back(b);
        return take(bytes, name, b, kBlockHead);
    }
    return take(bytes, name, b, start);
}
uint8_t* CodeBatch::take(size_t bytes, const std::string& name, void* block, size_t start) {
    Block* b = static_cast<Block*>(block);
    const size_t end = (start + bytes + kPage - 1) & ~(kPage - 1);
    if (end > b->committed) {
        if (!commit(b->base + b->committed, end - b->committed)) return nullptr;
        b->committed = end;
    }
    b->used = start + bytes;
    b->regions++;
    b->placed.push_back(Block::Placed{start, start + bytes, name});
    return b->base + start;
}
CodeBatch* CodeBatch::open() { return openBatch; }

// ---- Retiring ----

void retireCode(const void* region) {
    std::lock_guard<std::mutex> hold(codeLock);
    Block* b = blockOf(region);
    if (b == nullptr || b->regions <= 0) return;
    if (--b->regions > 0 || b->open) return;
    if (neverFree || !barrierEverywhere()) {
        neverFree = true;  // (kept: no thread could be shown out)
        return;
    }
    Waiting w{b, {}};
    for (const CodeReader* r : readers())
        if (r->inside.load(std::memory_order_relaxed) != 0) w.inside.emplace_back(r, r->entries.load(std::memory_order_relaxed));
    waiting().push_back(std::move(w));
    reclaimLocked();
}

void reclaimCode() {
    std::lock_guard<std::mutex> hold(codeLock);
    reclaimLocked();
}

CodeStats codeStats() {
    std::lock_guard<std::mutex> hold(codeLock);
    CodeStats s{};
    s.blocks = blocks().size();
    s.waiting = waiting().size();
    s.freed = freedBlocks;
    for (const auto& [at, b] : blocks()) s.bytes += b->committed;
    return s;
}

}  // namespace ww::native

namespace ww::native {

#if WW_NATIVE && !defined(_WIN32)
struct DwarfBases {
    void* tbase;
    void* dbase;
    void* func;
};
extern "C" const void* _Unwind_Find_FDE(void* pc, DwarfBases* bases);
#endif

bool unwindKnown(const void* pc) {
#if WW_NATIVE && defined(_WIN32)
    DWORD64 imageBase = 0;
    return RtlLookupFunctionEntry(reinterpret_cast<DWORD64>(pc), &imageBase, nullptr) != nullptr;
#elif WW_NATIVE
    DwarfBases bases{};
    return _Unwind_Find_FDE(const_cast<void*>(pc), &bases) != nullptr;
#else
    (void)pc;
    return false;
#endif
}

}  // namespace ww::native

namespace ww::native {

std::string regionNameAt(const void* code) {
    std::lock_guard<std::mutex> hold(codeLock);
    const Block* b = blockOf(code);
    if (b == nullptr) return {};
    const size_t at = static_cast<size_t>(static_cast<const uint8_t*>(code) - b->base);
    for (const Block::Placed& p : b->placed)
        if (at >= p.start && at < p.end) return p.name;
    return {};
}

bool inCode(const void* pc) {
    std::lock_guard<std::mutex> hold(codeLock);
    return blockOf(pc) != nullptr;
}

}  // namespace ww::native

// ---- The way in (emitter plan part 3) ----
//
// A region is run by a function of ww's own, written once by the encoder as native code starts:
// a function as the platform's C++ calls one (no compiler's convention of its own), which keeps
// the registers the platform's caller expects kept (Windows x64: rbx, rbp, rdi, rsi, r12 to r15,
// xmm6 to xmm15; System V: rbx, rbp, r12 to r15), lays the frame's slots in rbx, clears the
// region's registers (i0 to i11, the floats' XMM registers) and calls the region's code, whose
// return gives where the VM goes on. Its unwind information is its own: each push and the room it
// takes.
namespace ww::native {

namespace {

using EntryFn = int64_t (*)(void* code, void* slots);
// The way in, and the way a region calls a step's C++: a function of its own (the thunk) that
// region code calls with the C++ function in rax, which makes the room the platform's call wants
// (Windows x64: 32 bytes above the return; the stack on 16 at the call either way) and calls it.
// So the region's own code never moves the stack: at every instruction its return address is on
// top, as its unwind information says, and what walks the stack from inside the C++ finds the
// thunk, the region and the way in, each by its own information.
struct Entry {
    EntryFn in = nullptr;
    const void* thunk = nullptr;
};

#if WW_NATIVE
constexpr size_t kEntryAt = 256;  // its code, in its page: its unwind information before
constexpr size_t kThunkUnwindAt = 208;  // (Windows: the thunk's unwind information)
#if WW_ARM64
// ARM64 (emitter plan part 5), as AAPCS64 calls a function: a frame record (x29, x30) and the
// registers the caller expects kept (x19 to x28, d8 to d15) saved; the frame's slots in x28; the
// region's registers cleared; where the region goes back to (after the jump) kept at sp +
// kWayBackAt, which its ret reads, a call of C++ inside it having changed lr; then a jump into
// the region. No thunk: a region calls a step's C++ itself, sp on 16 throughout. Its unwind
// information (Linux: an FDE) follows each save; the frame address x29 + 176 after the frame record.
constexpr int32_t kEntryFrame = 176;
static_assert(kWayBackAt + 8 <= kEntryFrame && kWayBackAt >= 160, "the way back's place, past what the way in saves");
Entry makeEntry() {
    using namespace arm64;
    Encoder e;
    auto here = [&] { return e.flat().size(); };
    e.storePairPre(sp, -kEntryFrame, fp, lr);
    const size_t framed = here();
    e.movSp(fp, sp);
    const size_t fpSet = here();
    const Reg kept[] = {x19, x20, x21, x22, x23, x24, x25, x26, x27, x28};
    std::vector<size_t> savedAt;
    for (int k = 0; k < 5; k++) {
        e.storePair(at(sp, 16 + 16 * k), kept[2 * k], kept[2 * k + 1]);
        savedAt.push_back(here());
    }
    for (int k = 0; k < 4; k++) {
        e.storePairD(at(sp, 96 + 16 * k), v(8 + 2 * k), v(9 + 2 * k));
        savedAt.push_back(here());
    }
    e.mov(x16, x0);
    e.mov(x28, x1);
    for (const Reg r : {x19, x20, x21, x22, x23, x24, x25, x26, x27, x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14}) e.movz(r, 0, 0);
    for (int k = 0; k < 28; k++) e.zeroV(v(k));
    if (!coresSynced()) e.isb();
    e.adr(lr, 12);  // back, after the store and the jump
    e.store(at(sp, kWayBackAt), lr);
    e.br(x16);
    for (int k = 3; k >= 0; k--) e.loadPairD(v(8 + 2 * k), v(9 + 2 * k), at(sp, 96 + 16 * k));
    for (int k = 4; k >= 0; k--) e.loadPair(kept[2 * k], kept[2 * k + 1], at(sp, 16 + 16 * k));
    e.loadPairPost(fp, lr, sp, kEntryFrame);
    e.ret();
    const std::vector<uint8_t> code = e.flat();

    uint8_t* const page = reserve(kPage);
    if (page == nullptr || !commit(page, kPage) || kEntryAt + code.size() > kPage) return {};
    std::memcpy(page + kEntryAt, code.data(), code.size());
    if (!runnable(page, kPage)) return {};
#if !defined(_WIN32)
    // A CIE (code alignment 4, data alignment -8, the return address column 30; the frame address
    // sp as the way in starts), and an FDE: after the frame record, the frame address sp + 176 and
    // x29 and x30 at its start; after x29 is set, the frame address x29 + 176; each saved register
    // at its place. (DWARF numbers: x0 to x30 are 0 to 30, d0 to d31 64 to 95.)
    // (Never freed, 0.10.00006: registered to the end, and read by whatever is thrown as the program ends.)
    static std::vector<uint8_t>& out = *new std::vector<uint8_t>();
    out.assign(4, 0);
    for (uint8_t x : {uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{1}, uint8_t{'z'}, uint8_t{'R'}, uint8_t{0}}) out.push_back(x);
    uleb(out, 4);
    out.push_back(0x78);  // -8
    uleb(out, 30);
    uleb(out, 1);
    out.push_back(0x00);
    out.push_back(0x0C), out.push_back(31), out.push_back(0);  // DW_CFA_def_cfa sp, 0
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, 0, static_cast<uint32_t>(out.size() - 4));
    const size_t fde = out.size();
    out.resize(fde + 8);
    word32(out, fde + 4, static_cast<uint32_t>(fde + 4));
    word64(out, reinterpret_cast<uint64_t>(page + kEntryAt));
    word64(out, code.size());
    uleb(out, 0);
    size_t last = 0;
    auto advance = [&](size_t to) {
        const size_t d = (to - last) / 4;
        if (d < 64) out.push_back(static_cast<uint8_t>(0x40 | d));
        else out.push_back(0x02), out.push_back(static_cast<uint8_t>(d));
        last = to;
    };
    auto savedReg = [&](unsigned reg, int32_t at) {  // DW_CFA_offset reg, cfa - (176 - at)
        out.push_back(static_cast<uint8_t>(0x80 | reg));
        uleb(out, static_cast<uint64_t>((kEntryFrame - at) / 8));
    };
    advance(framed);
    out.push_back(0x0E), uleb(out, kEntryFrame);  // DW_CFA_def_cfa_offset 176
    savedReg(29, 0);
    savedReg(30, 8);
    advance(fpSet);
    out.push_back(0x0D), uleb(out, 29);  // DW_CFA_def_cfa_register x29
    for (int k = 0; k < 5; k++) {
        advance(savedAt[static_cast<size_t>(k)]);
        savedReg(19 + 2 * static_cast<unsigned>(k), 16 + 16 * k);
        savedReg(20 + 2 * static_cast<unsigned>(k), 24 + 16 * k);
    }
    for (int k = 0; k < 4; k++) {
        advance(savedAt[static_cast<size_t>(5 + k)]);
        // (d8 to d15 are 72 to 79: past 63, DW_CFA_offset_extended.)
        out.push_back(0x05), uleb(out, 72 + 2 * static_cast<unsigned>(k)), uleb(out, static_cast<uint64_t>((kEntryFrame - (96 + 16 * k)) / 8));
        out.push_back(0x05), uleb(out, 73 + 2 * static_cast<unsigned>(k)), uleb(out, static_cast<uint64_t>((kEntryFrame - (104 + 16 * k)) / 8));
    }
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, fde, static_cast<uint32_t>(out.size() - fde - 4));
    out.resize(out.size() + 4, 0);
    __register_frame(out.data());
#endif
    return Entry{reinterpret_cast<EntryFn>(page + kEntryAt), nullptr};
}
#else
Entry makeEntry() {
    using namespace x64;
    Encoder e;
    auto here = [&] { return e.flat().size(); };
#if defined(_WIN32)
    const Reg kept[] = {rbp, rbx, rdi, rsi, r12, r13, r14, r15};
    const Reg codeArg = rcx, slotsArg = rdx;
    constexpr int32_t room = 168;  // xmm6 to xmm15, and 8 more to put the stack on 16 at the call
#else
    const Reg kept[] = {rbp, rbx, r12, r13, r14, r15};
    const Reg codeArg = rdi, slotsArg = rsi;
    constexpr int32_t room = 8;
#endif
    std::vector<size_t> pushedAt;
    for (const Reg r : kept) {
        e.push(r);
        pushedAt.push_back(here());
    }
    e.aluImm(Encoder::Sub, rsp, room);
    const size_t roomAt = here();
#if defined(_WIN32)
    std::vector<size_t> savedAt;
    for (int k = 6; k < 16; k++) {
        e.storeupd(at(rsp, (k - 6) * 16), xmm(k));
        savedAt.push_back(here());
    }
#endif
    const size_t prolog = here();
    e.mov(r10, codeArg);
    e.lea(rbx, at(slotsArg, kBaseAhead));
    for (const Reg r : {r13, r14, r15, rdi, rsi, rdx, rcx, r8, r9, r11, rax, r12}) e.alu32(Encoder::Xor, r, r);
    for (int k = 0; k < kFloatRegisterCount; k++) e.pxor(xmm(k), xmm(k));
    e.callReg(r10);
#if defined(_WIN32)
    for (int k = 6; k < 16; k++) e.loadupd(xmm(k), at(rsp, (k - 6) * 16));
#endif
    e.aluImm(Encoder::Add, rsp, room);
    for (size_t i = std::size(kept); i-- > 0;) e.pop(kept[i]);
    e.ret();
    const std::vector<uint8_t> code = e.flat();
    Encoder t;
#if defined(_WIN32)
    t.aluImm(Encoder::Sub, rsp, 32);
    const size_t thunkProlog = t.flat().size();
    t.callReg(rax);
    t.aluImm(Encoder::Add, rsp, 32);
#else
    t.callReg(rax);
#endif
    t.ret();
    const std::vector<uint8_t> thunk = t.flat();
    const size_t thunkAt = (kEntryAt + code.size() + 15) / 16 * 16;

    // Its page: the unwind information first (Windows), the code from kEntryAt on, the thunk after.
    uint8_t* const page = reserve(kPage);
    if (page == nullptr || !commit(page, kPage) || thunkAt + thunk.size() > kPage) return {};
    std::memcpy(page + kEntryAt, code.data(), code.size());
    std::memcpy(page + thunkAt, thunk.data(), thunk.size());
#if defined(_WIN32)
    // UNWIND_INFO: version 1, the prolog's size, its codes last first: each xmm saved, the room
    // (ALLOC_LARGE, its size / 8 in the next slot), each push.
    std::vector<uint16_t> codes;
    auto op = [](size_t offset, uint8_t operation, uint8_t info) {
        return static_cast<uint16_t>(static_cast<uint8_t>(offset) | (operation | info << 4) << 8);
    };
    for (size_t k = savedAt.size(); k-- > 0;) {
        codes.push_back(op(savedAt[k], 8, static_cast<uint8_t>(6 + k)));  // UWOP_SAVE_XMM128
        codes.push_back(static_cast<uint16_t>(k));                          // at rsp + 16 k
    }
    codes.push_back(op(roomAt, 1, 0));  // UWOP_ALLOC_LARGE
    codes.push_back(static_cast<uint16_t>(room / 8));
    for (size_t k = std::size(kept); k-- > 0;) codes.push_back(op(pushedAt[k], 0, static_cast<uint8_t>(kept[k])));  // UWOP_PUSH_NONVOL
    const size_t used = codes.size();
    if (codes.size() % 2 != 0) codes.push_back(0);
    if (kUnwindAt + 4 + codes.size() * 2 > kThunkUnwindAt) return {};
    uint8_t* const info = page + kUnwindAt;
    info[0] = 1;
    info[1] = static_cast<uint8_t>(prolog);
    info[2] = static_cast<uint8_t>(used);
    info[3] = 0;
    std::memcpy(info + 4, codes.data(), codes.size() * 2);
    // The thunk's: its 32 bytes (ALLOC_SMALL, (32 - 8) / 8).
    uint8_t* const thunkInfo = page + kThunkUnwindAt;
    thunkInfo[0] = 1;
    thunkInfo[1] = static_cast<uint8_t>(thunkProlog);
    thunkInfo[2] = 1;
    thunkInfo[3] = 0;
    const uint16_t alloc = op(thunkProlog, 2, 3);
    std::memcpy(thunkInfo + 4, &alloc, 2);
    static RUNTIME_FUNCTION functions[2]{};
    functions[0].BeginAddress = static_cast<DWORD>(kEntryAt);
    functions[0].EndAddress = static_cast<DWORD>(kEntryAt + code.size());
    functions[0].UnwindData = static_cast<DWORD>(kUnwindAt);
    functions[1].BeginAddress = static_cast<DWORD>(thunkAt);
    functions[1].EndAddress = static_cast<DWORD>(thunkAt + thunk.size());
    functions[1].UnwindData = static_cast<DWORD>(kThunkUnwindAt);
    if (!runnable(page, kPage)) return {};
    if (RtlAddFunctionTable(functions, 2, reinterpret_cast<DWORD64>(page)) == FALSE) return {};
#else
    if (!runnable(page, kPage)) return {};
    // A CIE as the regions' (the frame address rsp + 8, the return address at it - 8), and an FDE:
    // after each push the frame address 8 further and the register at it - 8 (n + 1); after the
    // room, further still.
    // (Never freed, 0.10.00006: registered to the end, and read by whatever is thrown as the program ends.)
    static std::vector<uint8_t>& out = *new std::vector<uint8_t>();
    out.assign(4, 0);
    for (uint8_t x : {uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{1}, uint8_t{'z'}, uint8_t{'R'}, uint8_t{0}}) out.push_back(x);
    uleb(out, 1);
    out.push_back(0x78);  // -8
    uleb(out, 16);
    uleb(out, 1);
    out.push_back(0x00);
    out.push_back(0x0C), out.push_back(7), out.push_back(8);
    out.push_back(0x90), out.push_back(1);
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, 0, static_cast<uint32_t>(out.size() - 4));
    const size_t fde = out.size();
    out.resize(fde + 8);
    word32(out, fde + 4, static_cast<uint32_t>(fde + 4));
    word64(out, reinterpret_cast<uint64_t>(page + kEntryAt));
    word64(out, code.size());
    uleb(out, 0);
    auto dwarf = [](Reg r) -> uint8_t {
        switch (r) {
            case rbx: return 3;
            case rbp: return 6;
            default: return static_cast<uint8_t>(r);  // r12 to r15 are 12 to 15
        }
    };
    size_t last = 0;
    auto advance = [&](size_t to) {
        const size_t d = to - last;
        if (d < 64) out.push_back(static_cast<uint8_t>(0x40 | d));
        else out.push_back(0x02), out.push_back(static_cast<uint8_t>(d));
        last = to;
    };
    for (size_t k = 0; k < std::size(kept); k++) {
        advance(pushedAt[k]);
        out.push_back(0x0E), uleb(out, 8 * (k + 2));                  // DW_CFA_def_cfa_offset
        out.push_back(static_cast<uint8_t>(0x80 | dwarf(kept[k]))), uleb(out, k + 2);  // DW_CFA_offset
    }
    advance(roomAt);
    out.push_back(0x0E), uleb(out, 8 * (std::size(kept) + 1) + room);
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, fde, static_cast<uint32_t>(out.size() - fde - 4));
    // The thunk's: the CIE's rule throughout (it calls with its return on top).
    const size_t fde2 = out.size();
    out.resize(fde2 + 8);
    word32(out, fde2 + 4, static_cast<uint32_t>(fde2 + 4));
    word64(out, reinterpret_cast<uint64_t>(page + thunkAt));
    word64(out, thunk.size());
    uleb(out, 0);
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, fde2, static_cast<uint32_t>(out.size() - fde2 - 4));
    out.resize(out.size() + 4, 0);
    __register_frame(out.data());
#endif
    return Entry{reinterpret_cast<EntryFn>(page + kEntryAt), page + thunkAt};
}
#endif  // WW_ARM64
const Entry& entry() {
    static const Entry made = makeEntry();
    if (made.in == nullptr) throw std::runtime_error("native code: no memory for the way into regions");
    return made;
}
#endif

#if WW_NATIVE && !WW_ARM64
// The steps' shared code (native.h, Shared), on pages of its own, each on a whole 128. (Windows: with no unwind information, as a function
// that moves nothing: none calls C++.)
struct SharedPages {
    const uint8_t* at[12] = {};
    size_t bytes[12] = {};
};
SharedPages makeShared() {
    SharedPages r;
    if (const char* v = std::getenv("WW_SHARED_STEPS"); v != nullptr && std::string(v) == "0") return r;
    const std::vector<SharedCode> all = sharedCode();
    if (all.size() > std::size(r.at)) throw std::runtime_error("native code: more shared steps than there is room for");
    constexpr size_t kFirst = 128;
    size_t size = kFirst;
    for (const SharedCode& s : all) size = (size + 127) / 128 * 128 + s.code.size();
    size = (size + kPage - 1) & ~(kPage - 1);
    uint8_t* const page = reserve(size);
    if (page == nullptr || !commit(page, size)) return r;
    std::memset(page, x64::kFillByte, size);
    size_t next = kFirst;
    for (size_t k = 0; k < all.size(); k++) {
        const size_t at = (next + 127) / 128 * 128;
        next = at + all[k].code.size();
        std::memcpy(page + at, all[k].code.data(), all[k].code.size());
        r.at[k] = page + at;
        r.bytes[k] = all[k].code.size();
    }
    if (!runnable(page, size)) return {};
#if !defined(_WIN32)
    // One function throughout, its return on top of the stack (as a region's between its steps).
    // (Never freed, 0.10.00006: registered to the end, and read by whatever is thrown as the program ends.)
    static std::vector<uint8_t>& out = *new std::vector<uint8_t>();
    out.assign(4, 0);
    for (uint8_t x : {uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{1}, uint8_t{'z'}, uint8_t{'R'}, uint8_t{0}}) out.push_back(x);
    uleb(out, 1);
    out.push_back(0x78);  // -8
    uleb(out, 16);
    uleb(out, 1);
    out.push_back(0x00);
    out.push_back(0x0C), out.push_back(7), out.push_back(8);
    out.push_back(0x90), out.push_back(1);
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, 0, static_cast<uint32_t>(out.size() - 4));
    const size_t fde = out.size();
    out.resize(fde + 8);
    word32(out, fde + 4, static_cast<uint32_t>(fde + 4));
    word64(out, reinterpret_cast<uint64_t>(page));
    word64(out, size);
    uleb(out, 0);
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, fde, static_cast<uint32_t>(out.size() - fde - 4));
    out.resize(out.size() + 4, 0);
    __register_frame(out.data());
#endif
    if (FILE* const map = perfMap()) {
        for (size_t k = 0; k < all.size(); k++)
            std::fprintf(map, "%llx %llx ww %s\n", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(r.at[k])), static_cast<unsigned long long>(r.bytes[k]), all[k].name);
        std::fflush(map);
    }
    return r;
}
const SharedPages& sharedPages() {
    static const SharedPages made = makeShared();
    return made;
}
#endif

}  // namespace

const void* sharedStep(Shared which, int k) {
#if WW_NATIVE && !WW_ARM64
    const uint8_t* const at = sharedPages().at[static_cast<size_t>(which)];
    return at == nullptr ? nullptr : at + static_cast<size_t>(k) * kSharedEntry;
#else
    (void)which, (void)k;
    return nullptr;
#endif
}
bool inCallThunk(const void* pc) {
    const uint8_t* const at = static_cast<const uint8_t*>(pc);
    const uint8_t* const thunk = static_cast<const uint8_t*>(callThunk());
    return thunk != nullptr && at > thunk && at <= thunk + 16;
}

const void* callThunk() {
#if WW_NATIVE
    return entry().thunk;
#else
    return nullptr;
#endif
}

int64_t runRegion(void* code, void* slots) {
#if WW_NATIVE
    return entry().in(code, slots);
#else
    (void)code, (void)slots;
    throw std::runtime_error("native code: none in this build");
#endif
}

}  // namespace ww::native
