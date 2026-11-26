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

#include <algorithm>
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

namespace {

// ---- The system's memory ----

constexpr size_t kPage = 4096;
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
    // The CIE: augmentation "zR", code alignment 1, data alignment -8, the return address column
    // 16 (rip), FDEs' addresses absolute; the frame address rsp + 8, the return address at it - 8.
    out.assign(4, 0);
    word32(out, 0, 0);
    for (uint8_t x : {uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{0}, uint8_t{1}, uint8_t{'z'}, uint8_t{'R'}, uint8_t{0}}) out.push_back(x);
    uleb(out, 1);
    out.push_back(0x78);  // -8
    uleb(out, 16);
    uleb(out, 1);
    out.push_back(0x00);  // DW_EH_PE_absptr
    out.push_back(0x0C), out.push_back(7), out.push_back(8);  // DW_CFA_def_cfa rsp, 8
    out.push_back(0x90), out.push_back(1);                     // DW_CFA_offset rip, cfa - 8
    while ((out.size() % 8) != 0) out.push_back(0);
    word32(out, 0, static_cast<uint32_t>(out.size() - 4));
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
// reads to name what it samples there.
void tellPerf(const Block* b) {
#if WW_NATIVE && !defined(_WIN32)
    static const bool asked = [] {
        const char* v = std::getenv("WW_PERF_MAP");
        return v != nullptr && *v != 0 && std::string(v) != "0";
    }();
    if (!asked || b->placed.empty()) return;
    static FILE* map = [] {
        char path[64];
        std::snprintf(path, sizeof path, "/tmp/perf-%d.map", static_cast<int>(getpid()));
        return std::fopen(path, "a");
    }();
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
    blocks_.clear();
    reclaimLocked();
}
uint8_t* CodeBatch::take(size_t bytes, const std::string& name) {
    std::lock_guard<std::mutex> hold(codeLock);
    Block* b = blocks_.empty() ? nullptr : static_cast<Block*>(blocks_.back());
    const size_t start = b == nullptr ? 0 : (b->used + 63) & ~size_t{63};
    if (b == nullptr || start + bytes > b->reserved) {
        b = new Block;
        b->reserved = std::max(kBlockReserve, (kBlockHead + bytes + kPage - 1) & ~(kPage - 1));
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

}  // namespace ww::native
