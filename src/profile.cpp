// The sampling profiler: a clock thread asks the program's VM for a sample every so often; the
// VM takes it at its next safe point (VM::safePoint), where the calls under way are where they
// are, and hands them here. The report says how much of the samples each function and line
// had, itself (the code in it) and in all (with what it called), and keeps the stacks for a
// flame graph. Only code running counts: a thread asleep, or waiting on a lock, a file or the
// network, is not sampled.

#include "profile.h"

#include "vm.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dbghelp.h>  // the types of the functions loaded from it (ww --profile's names of C++ functions)
#else
#include <cxxabi.h>
#include <dlfcn.h>
#include <elf.h>
#include <errno.h>
#include <link.h>
#include <pthread.h>
#include <semaphore.h>
#include <signal.h>
#include <time.h>
#include <ucontext.h>
#endif
#include "native/native.h"  // inCode, regionNameAt

namespace ww::profile {

namespace {

struct State {
    std::string path;
    int microseconds = 1000;
    std::chrono::steady_clock::time_point began;

    std::mutex mutex;  // everything below
    VM* vm = nullptr;
    bool attached = false;  // a VM was given: later ones (workers, scripts) are not sampled
    uint64_t samples = 0;
    std::unordered_map<std::string, uint64_t> self, total, lines, threads;
    std::unordered_map<std::string, std::string> fileOf;  // a function's file, for the report
    std::unordered_map<std::string, uint64_t> folded;

    // Samples taken where the program is, not at its next safe point (the clock's thread stops the
    // program's a moment on Windows to read where it is; elsewhere it asks the thread, by a signal): how many, and
    // by where (kWhereNames), and the instructions the VM ran, the C++ functions the VM's instructions
    // called and the places that called them, the regions native code ran in, the C++ functions native
    // code called and the places whose native code called them.
    uint64_t placed = 0;
    uint64_t where[7] = {};  // by WhereKind
    std::unordered_map<std::string, uint64_t> vmAt, vmCppAt, vmCpp, nativeIn, cppFrom, nativeCpp;
    std::map<std::pair<const void*, std::string>, uint64_t> vmAtPc;  // the VM's samples by where the processor was and the place, named as the report is written
    std::unordered_map<const void*, uint64_t> nativeCppAt;
    double busiest = 0;  // the most processor time a moment of any thread's took, a share of the wall's
#ifdef _WIN32
    // The names of C++ functions, from ww's PDB where it has one (dbghelp, loaded only for this).
    HMODULE help = nullptr;
    bool helpTried = false;
#endif
    // Each thread that has run a VM (its ww threads, which take the VM's lock in turn, and the cores of
    // parallel sections; on Linux the first alone), sampled at every tick.
    struct Watched {
        VM* vm = nullptr;
        std::string name;
#ifdef _WIN32
        DWORD id = 0;
        HANDLE thread = nullptr;
#else
        pthread_t thread{};
#endif
        uint64_t lastTime = 0;  // its processor time at the last tick: cycles on Windows, nanoseconds elsewhere
        bool begun = false;
        std::chrono::steady_clock::time_point lastPlaced;
        double busiest = 0;  // the most processor time a moment of the thread's took, a share of the wall's
        uint64_t running = 0, waiting = 0;
    };
    std::vector<Watched> watched;
    std::unordered_map<std::string, uint64_t> threadsPlaced;  // the samples each thread was running in, by its name (kept as threads end)
    uint64_t generation = 1;  // counted up as a VM goes, so that a thread's note of having been seen is not trusted after

    std::thread clock;
    std::mutex wait;
    std::condition_variable woken;
    std::atomic<bool> stopping{false};
    bool finished = false;
};

std::atomic<bool> enabled{false};
State* state = nullptr;

std::string functionKey(const Call& c) { return c.name + "  (" + c.source + ")"; }

std::string percent(uint64_t part, uint64_t whole) {
    char text[16];
    std::snprintf(text, sizeof text, "%5.1f%%", whole == 0 ? 0.0 : 100.0 * static_cast<double>(part) / static_cast<double>(whole));
    return text;
}

std::string padded(uint64_t n, size_t width) {
    std::string s = std::to_string(n);
    return s.size() >= width ? s : std::string(width - s.size(), ' ') + s;
}

// The entries of a count, most first, at most `limit`.
std::vector<std::pair<std::string, uint64_t>> top(const std::unordered_map<std::string, uint64_t>& counts, size_t limit) {
    std::vector<std::pair<std::string, uint64_t>> list(counts.begin(), counts.end());
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.second != b.second ? a.second > b.second : a.first < b.first; });
    if (list.size() > limit) list.resize(limit);
    return list;
}

// The program's thread's processor time so far: cycles on Windows, nanoseconds elsewhere; 0 where
// it cannot be had.
uint64_t threadTime(const State::Watched& w) {
#ifdef _WIN32
    ULONG64 cycles = 0;
    return w.thread != nullptr && QueryThreadCycleTime(w.thread, &cycles) ? cycles : 0;
#else
    clockid_t id;
    timespec t{};
    if (pthread_getcpuclockid(w.thread, &id) != 0 || clock_gettime(id, &t) != 0) return 0;
    return static_cast<uint64_t>(t.tv_sec) * 1000000000ull + static_cast<uint64_t>(t.tv_nsec);
#endif
}

// The ways a sample can find the program (State::where).
enum WhereKind { kVm, kVmCpp, kNative, kNativeCpp, kCollecting, kWaiting, kNoCode, kWhereKinds };
const char* const kWhereNames[kWhereKinds] = {
    "the VM's instructions",
    "C++ the VM's instructions called (built-in and library functions, making objects, finding methods)",
    "native code",
    "C++ that native code called",
    "collecting",
    "waiting: the thread had the processor for less than half the moment",
    "no code of the program's under way (compiling it, loading, ending)",
};

#ifdef _WIN32
// The name of the C++ function at `pc`, from ww's PDB (dbghelp): "" where there is none.
using SymOptionsFn = DWORD(WINAPI*)(DWORD);
using SymInitializeFn = BOOL(WINAPI*)(HANDLE, PCSTR, BOOL);
using SymFromAddrFn = BOOL(WINAPI*)(HANDLE, DWORD64, PDWORD64, PSYMBOL_INFO);
SymFromAddrFn symFromAddr = nullptr;
void loadNames(State& s) {
    if (s.helpTried) return;
    s.helpTried = true;
    s.help = LoadLibraryW(L"dbghelp.dll");
    if (s.help == nullptr) return;
    const auto options = reinterpret_cast<SymOptionsFn>(reinterpret_cast<void*>(GetProcAddress(s.help, "SymSetOptions")));
    const auto initialize = reinterpret_cast<SymInitializeFn>(reinterpret_cast<void*>(GetProcAddress(s.help, "SymInitialize")));
    if (options == nullptr || initialize == nullptr) return;
    options(SYMOPT_UNDNAME);
    if (initialize(GetCurrentProcess(), nullptr, TRUE) == 0) return;
    symFromAddr = reinterpret_cast<SymFromAddrFn>(reinterpret_cast<void*>(GetProcAddress(s.help, "SymFromAddr")));
}
std::string nameAt(const void* pc) {
    if (symFromAddr == nullptr || pc == nullptr) return {};
    alignas(SYMBOL_INFO) char buffer[sizeof(SYMBOL_INFO) + 512] = {};
    SYMBOL_INFO* info = reinterpret_cast<SYMBOL_INFO*>(buffer);
    info->SizeOfStruct = sizeof(SYMBOL_INFO);
    info->MaxNameLen = 511;
    DWORD64 past = 0;
    if (symFromAddr(GetCurrentProcess(), reinterpret_cast<DWORD64>(pc), &past, info) == 0) return {};
    return std::string(info->Name, info->NameLen);
}
#else
// ww's own functions, by where they are: from the symbols its file is linked with (none in one stripped), read once.
struct Symbol {
    uintptr_t from, to;
    std::string name;
};
std::vector<Symbol> ownSymbols() {
    std::vector<Symbol> found;
    std::ifstream in("/proc/self/exe", std::ios::binary);
    std::string file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    ElfW(Ehdr) head{};
    if (file.size() < sizeof head) return found;
    std::memcpy(&head, file.data(), sizeof head);
    if (std::memcmp(head.e_ident, ELFMAG, SELFMAG) != 0 || head.e_shentsize != sizeof(ElfW(Shdr))) return found;
    uintptr_t base = 0;  // (the first told is the program itself)
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* out) -> int { *static_cast<uintptr_t*>(out) = info->dlpi_addr; return 1; }, &base);
    auto section = [&](size_t i, ElfW(Shdr)& out) {
        const size_t at = head.e_shoff + i * sizeof out;
        if (i >= head.e_shnum || at + sizeof out > file.size()) return false;
        std::memcpy(&out, file.data() + at, sizeof out);
        return out.sh_type == SHT_NOBITS || (out.sh_offset <= file.size() && out.sh_size <= file.size() - out.sh_offset);
    };
    for (size_t i = 0; i < head.e_shnum; i++) {
        ElfW(Shdr) table{}, names{};
        if (!section(i, table) || table.sh_type != SHT_SYMTAB || !section(table.sh_link, names)) continue;
        for (size_t at = 0; at + sizeof(ElfW(Sym)) <= table.sh_size; at += sizeof(ElfW(Sym))) {
            ElfW(Sym) symbol{};
            std::memcpy(&symbol, file.data() + table.sh_offset + at, sizeof symbol);
            if ((symbol.st_info & 15) != STT_FUNC || symbol.st_value == 0 || symbol.st_name >= names.sh_size) continue;
            const char* const text = file.data() + names.sh_offset + symbol.st_name;
            found.push_back({base + symbol.st_value, base + symbol.st_value + symbol.st_size, std::string(text, strnlen(text, names.sh_size - symbol.st_name))});
        }
    }
    std::sort(found.begin(), found.end(), [](const Symbol& a, const Symbol& b) { return a.from < b.from; });
    return found;
}
// A C++ function's name as its PDB has it on Windows: without what it gives and takes.
std::string readable(const std::string& mangled) {
    int status = 0;
    char* const text = abi::__cxa_demangle(mangled.c_str(), nullptr, nullptr, &status);
    std::string name = status == 0 && text != nullptr ? text : mangled;
    std::free(text);
    if (status != 0) return name;
    if (const size_t close = name.rfind(')'); close != std::string::npos) {
        int depth = 0;
        for (size_t i = close + 1; i-- > 0;) {
            if (name[i] == ')') depth++;
            else if (name[i] == '(' && --depth == 0) {
                if (i > 0) name.resize(i);
                break;
            }
        }
    }
    int depth = 0;
    for (size_t i = name.size(); i-- > 0;) {
        if (name[i] == '>' || name[i] == ')') depth++;
        else if (name[i] == '<' || name[i] == '(') depth--;
        else if (name[i] == ' ' && depth == 0 && i + 1 < name.size()) return name.substr(i + 1);
    }
    return name;
}
std::string nameAt(const void* pc) {
    static const std::vector<Symbol> own = ownSymbols();
    const uintptr_t at = reinterpret_cast<uintptr_t>(pc);
    auto after = std::upper_bound(own.begin(), own.end(), at, [](uintptr_t p, const Symbol& s) { return p < s.from; });
    if (after != own.begin())
        if (const Symbol& s = *(after - 1); at < s.to) return readable(s.name);
    Dl_info info{};
    if (pc == nullptr || dladdr(pc, &info) == 0) return {};
    // (One of a library without its symbols: the library's name. ww's own without: none.)
    if (info.dli_sname != nullptr) return readable(info.dli_sname);
    if (own.empty() || info.dli_fname == nullptr) return {};
    const std::string file = info.dli_fname;
    return "(in " + file.substr(file.rfind('/') + 1) + ")";
}

// Where the program's thread is, asked of the thread itself: a signal, whose handler notes it here (0.9.50371; before, only that it was
// in native code or was not). Asked for one thread at a time, by the clock's.
struct Asked {
    enum { kIdle, kWanted, kWriting };
    std::atomic<int> state{kIdle};
    VM* vm = nullptr;
    const void* pc = nullptr;
    VM::Where where{};
    VM::Place place{};
    bool known = false;
    bool asleep = false;  // in a call of the system's that waited, cut short by the signal
    sem_t done{};
} asked;
void tellPlace(int, siginfo_t*, void* context) {
    const int error = errno;
    int wanted = Asked::kWanted;
    if (asked.state.compare_exchange_strong(wanted, Asked::kWriting)) {
        const auto& c = static_cast<const ucontext_t*>(context)->uc_mcontext;
#if defined(__aarch64__)
        asked.pc = reinterpret_cast<const void*>(c.pc);
#else
        asked.pc = reinterpret_cast<const void*>(c.gregs[REG_RIP]);
#endif
        // (One the signal ended gives -EINTR just after its instruction; one to be begun again stands at it.)
#if defined(__aarch64__)
        const uint32_t* const at = reinterpret_cast<const uint32_t*>(c.pc);
        asked.asleep = at[0] == 0xD4000001u || (at[-1] == 0xD4000001u && static_cast<int64_t>(c.regs[0]) == -EINTR);
#else
        const uint8_t* const at = reinterpret_cast<const uint8_t*>(c.gregs[REG_RIP]);
        asked.asleep = (at[0] == 0x0F && at[1] == 0x05) || (at[-2] == 0x0F && at[-1] == 0x05 && c.gregs[REG_RAX] == -EINTR);
#endif
        asked.where = asked.vm->whereNow();
        asked.known = asked.vm->copyPlace(asked.place);
        sem_post(&asked.done);
    }
    errno = error;
}
void askReady() {
    VM::placesReady();
    sem_init(&asked.done, 0, 0);
    struct sigaction action {};
    action.sa_sigaction = tellPlace;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_SIGINFO | SA_RESTART | SA_ONSTACK;
    sigaction(SIGPROF, &action, nullptr);
}
// Whether `thread` said where it is, within 20 ms.
bool askPlace(pthread_t thread, VM& vm) {
    asked.vm = &vm;
    asked.state = Asked::kWanted;
    if (pthread_kill(thread, SIGPROF) != 0) {
        asked.state = Asked::kIdle;
        return false;
    }
    timespec until{};
    clock_gettime(CLOCK_REALTIME, &until);
    until.tv_nsec += 20000000;
    if (until.tv_nsec >= 1000000000) {
        until.tv_nsec -= 1000000000;
        until.tv_sec++;
    }
    while (sem_timedwait(&asked.done, &until) != 0) {
        if (errno == EINTR) continue;
        int wanted = Asked::kWanted;
        if (asked.state.compare_exchange_strong(wanted, Asked::kIdle)) return false;
        while (sem_wait(&asked.done) != 0) {}  // (writing it now)
        break;
    }
    asked.state = Asked::kIdle;
    return true;
}
#endif

// Whether the C++ function named is the VM's running of instructions itself (one of its
// instructions' functions, or run()), not what they call.
bool vmOwn(const std::string& name) {
    for (const char* own : {"ww::VM::tail<", "ww::VM::cold<", "ww::VM::slowTwo", "ww::VM::plainTwo", "ww::VM::native"})
        if (name.rfind(own, 0) == 0) return true;
    return name == "ww::VM::run" || name == "ww::VM::runHere";
}

// A sample of where thread `w` is now (under s.mutex). A moment in which its
// thread had the processor less than half as much as in its busiest is counted as waiting.
void takePlaced(State& s, State::Watched& w) {
    VM& vm = *w.vm;
    const auto now = std::chrono::steady_clock::now();
    const uint64_t time = threadTime(w);
    const double wall = std::chrono::duration<double, std::micro>(now - w.lastPlaced).count();
    const double used = static_cast<double>(time - w.lastTime);
    const bool begun = w.begun;
    w.lastPlaced = now;
    w.lastTime = time;
    w.begun = true;
    if (!begun || time == 0 || wall <= 0) return;
    // (Against the busiest of any thread: one that never runs has no busiest moment of its own.)
    const double rate = used / wall;
    w.busiest = std::max(w.busiest, rate);
    s.busiest = std::max(s.busiest, rate);
    if (rate < s.busiest * 0.5) {
        s.placed++;
        s.where[kWaiting]++;
        w.waiting++;
        return;
    }
    VM::Where where = vm.whereNow();
    const void* pc = nullptr;
    VM::Place place{};
    bool known = false;
#ifdef _WIN32
    // Stopped a moment: where it is read, and the instruction its innermost call is at copied (no
    // lock taken nor anything made while it is stopped: it may hold any lock).
    if (SuspendThread(w.thread) == static_cast<DWORD>(-1)) return;
    CONTEXT c{};
    c.ContextFlags = CONTEXT_CONTROL;
    if (GetThreadContext(w.thread, &c) != 0)
#if defined(_M_ARM64)
        pc = reinterpret_cast<const void*>(c.Pc);
#else
        pc = reinterpret_cast<const void*>(c.Rip);
#endif
    where = vm.whereNow();
    known = vm.copyPlace(place);
    ResumeThread(w.thread);
#else
    if (!askPlace(w.thread, vm)) return;
    pc = asked.pc;
    where = asked.where;
    known = asked.known;
    place = asked.place;
    if (asked.asleep) {
        s.placed++;
        s.where[kWaiting]++;
        w.waiting++;
        return;
    }
#endif
    s.placed++;
    w.running++;
    s.threadsPlaced[w.name]++;
    const std::string at = known ? std::string(place.source) + ":" + std::to_string(place.line) + "  " + place.name : std::string("(where not known)");
    const std::string instruction = known ? std::string(place.op < kOpCount ? opName(static_cast<Op>(place.op)) : "(an instruction not read)") : std::string();
    if (where == VM::Where::Collecting) {
        s.where[kCollecting]++;
    } else if (pc != nullptr && native::inCode(pc)) {
        s.where[kNative]++;
        const std::string region = native::regionNameAt(pc);
        s.nativeIn[region.empty() ? std::string("(ww's way into native code and out)") : region]++;
    } else if (where == VM::Where::Native) {
        if (pc == nullptr) {
            s.where[kNative]++;  // (not told apart from the C++ it calls here)
            return;
        }
        s.where[kNativeCpp]++;
        s.cppFrom[at]++;
        s.nativeCppAt[pc]++;
    } else if (!known) {
        s.where[kNoCode]++;
    } else {
        // Told apart from the C++ the instructions call by the function's name, as the report is written.
        s.where[kVm]++;
        s.vmAtPc[std::make_pair(pc, at + "  " + instruction + (place.hasRegions ? "" : "  [no native code in the function]"))]++;
    }
}

// The samples' C++ functions named (from ww's PDB, read in now): the VM's split into its instructions and the C++ they called.
void nameSamples(State& s) {
#ifdef _WIN32
    loadNames(s);
#endif
    // The system's ways of waiting (a thread spinning a moment before it sleeps counts as running).
    const auto waits = [](const std::string& name) {
        for (const char* wait : {"ZwWaitFor", "NtWaitFor", "RtlSleepConditionVariable", "ZwDelayExecution", "NtDelayExecution", "ZwRemoveIoCompletion",
                                 "NtRemoveIoCompletion", "ZwWaitForAlertByThreadId", "RtlWaitOnAddress", "ZwYieldExecution", "NtYieldExecution",
                                 "sched_yield", "__sched_yield"})
            if (name.rfind(wait, 0) == 0) return true;
        return false;
    };
    for (const auto& [key, n] : s.vmAtPc) {
        const std::string name = nameAt(key.first);
        if (waits(name)) {
            s.where[kVm] -= n;
            s.where[kWaiting] += n;
        } else if (name.empty() || vmOwn(name)) {
            s.vmAt[key.second] += n;  // (without a PDB, with the C++ the instructions call)
        } else {
            s.where[kVm] -= n;
            s.where[kVmCpp] += n;
            s.vmCpp[name] += n;
            s.vmCppAt[key.second] += n;
        }
    }
    for (const auto& [pc, n] : s.nativeCppAt) {
        const std::string name = nameAt(pc);
        if (waits(name)) {
            s.where[kNativeCpp] -= n;
            s.where[kWaiting] += n;
            continue;
        }
        s.nativeCpp[name.empty() ? std::string("(no name: ww built without its symbols)") : name] += n;
    }
    s.vmAtPc.clear();
    s.nativeCppAt.clear();
}

// A sample of each thread watched (under s.mutex); a thread that has ended is let go.
void placeAll(State& s) {
    for (auto w = s.watched.begin(); w != s.watched.end();) {
#ifdef _WIN32
        DWORD code = 0;
        if (GetExitCodeThread(w->thread, &code) == 0 || code != STILL_ACTIVE) {
            CloseHandle(w->thread);
            w = s.watched.erase(w);
            continue;
        }
#endif
        takePlaced(s, *w);
        ++w;
    }
}

void ticks() {
    State& s = *state;
#ifdef _WIN32
    // Windows wakes a plain wait every 15.6 ms: a high-resolution timer wakes at the time asked.
    HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (timer == nullptr) timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    LARGE_INTEGER due{};
    due.QuadPart = -10LL * s.microseconds;  // 100 ns units, negative: from now
    // Set again each time (a period is whole milliseconds; WW_PROFILE_INTERVAL may ask for less).
    while (!s.stopping) {
        SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE);
        WaitForSingleObject(timer, 100);
        if (s.stopping) break;
        std::lock_guard<std::mutex> vmHold(s.mutex);
        placeAll(s);  // first: asking for a sample makes native code leave
        if (s.vm != nullptr) s.vm->sampleWanted();
    }
    CloseHandle(timer);
#else
    std::unique_lock<std::mutex> hold(s.wait);
    while (!s.stopping) {
        s.woken.wait_for(hold, std::chrono::microseconds(s.microseconds));
        if (s.stopping) break;
        std::lock_guard<std::mutex> vmHold(s.mutex);
        placeAll(s);  // first: asking for a sample makes native code leave
        if (s.vm != nullptr) s.vm->sampleWanted();
    }
#endif
}

void write() {
    State& s = *state;
    std::lock_guard<std::mutex> hold(s.mutex);
    const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - s.began).count();
    nameSamples(s);
    std::ofstream out(s.path, std::ios::binary);
    if (!out) {
        std::cerr << "ww: cannot write the profile to " << s.path << "\n";
        return;
    }
    out << "WinterWolf profile: " << s.samples << " samples, one each " << s.microseconds << " us at most, over "
        << static_cast<int64_t>(seconds * 1000.0) << " ms\n";
    out << "A sample is taken at the program's next loop turn or call after the clock asks, so time in a short function\n"
           "that neither loops nor calls is mostly counted where its caller next calls or loops. Only code running is\n"
           "counted, not a thread asleep or waiting. Self: the code of the function itself; total: with what it calls.\n"
           "Functions put in place of their calls (inline) are counted as the calls they were.\n";
    if (s.placed > 0) {
        out << "\nWhere the time went: " << s.placed << " samples taken where the program was, not at its next safe point\n";
#ifdef _WIN32
        out << "(the thread stopped a moment for each), of each thread that ran the program's code\n";
#else
        out << "(the thread asked for each, by a signal), of the program's first thread alone\n";
#endif
        // Shares of what was run: a program's threads may wait nearly all the time, and every share of all of it be 0.
        const uint64_t ran = std::max<uint64_t>(1, s.placed - s.where[kWaiting]);
        for (int k = 0; k < kWhereKinds; k++) {
            if (k != kWaiting) out << "  " << percent(s.where[k], ran) << "  " << padded(s.where[k], 8) << "  " << kWhereNames[k] << "\n";
        }
        out << "          " << padded(s.where[kWaiting], 8) << "  " << kWhereNames[kWaiting] << " (in none of the shares)\n";
        if (nameAt(reinterpret_cast<const void*>(&ticks)).empty())
#ifdef _WIN32
            out << "(ww's PDB not found beside it: the VM's instructions counted with the C++ they call)\n";
#else
            out << "(ww has no symbols, stripped: the VM's instructions counted with the C++ they call)\n";
#endif
        const auto list = [&](const char* title, const char* what, const std::unordered_map<std::string, uint64_t>& counts, size_t most) {
            if (counts.empty()) return;
            out << "\n" << title << "\n    share  samples  " << what << "\n";
            for (const auto& [at, n] : top(counts, most)) out << "  " << percent(n, ran) << "  " << padded(n, 7) << "  " << at << "\n";
        };
        // (A place is "file:line  function  INSTRUCTION".)
        std::unordered_map<std::string, uint64_t> vmFunctions;
        for (const auto& [at, n] : s.vmAt) {
            const size_t from = at.find("  ");
            const size_t to = from == std::string::npos ? from : at.find("  ", from + 2);
            vmFunctions[to == std::string::npos ? at : at.substr(from + 2, to - from - 2) + "  (" + at.substr(0, at.rfind(':', from)) + ")"] += n;
        }
        list("The VM's instructions, by function", "function", vmFunctions, 60);
        list("The VM's instructions, by place and instruction", "place", s.vmAt, 60);
        list("C++ the VM's instructions called, by function", "function", s.vmCpp, 40);
        list("C++ the VM's instructions called, by the place and instruction that called it", "place", s.vmCppAt, 40);
        list("Native code, by region", "region", s.nativeIn, 40);
        list("C++ native code called, by function", "function", s.nativeCpp, 30);
        list("C++ native code called, by the place whose native code called it", "place", s.cppFrom, 30);
        std::unordered_map<std::string, uint64_t> running;
        for (const auto& [name, n] : s.threadsPlaced) running[name] += n;
        list("Threads, by the samples they were running in", "thread", running, 30);
    }
    if (s.threads.size() > 1) {
        out << "\nThreads\n";
        for (const auto& [name, n] : top(s.threads, 50)) out << "  " << percent(n, s.samples) << "  " << padded(n, 8) << "  " << name << "\n";
    }
    out << "\nFunctions, by their own time\n    self   total   samples  function\n";
    for (const auto& [name, n] : top(s.self, 60)) {
        auto t = s.total.find(name);
        out << "  " << percent(n, s.samples) << "  " << percent(t != s.total.end() ? t->second : n, s.samples) << "  " << padded(n, 8) << "  " << name << "\n";
    }
    out << "\nFunctions, by total time (with what they call)\n   total    self   samples  function\n";
    for (const auto& [name, n] : top(s.total, 60)) {
        auto own = s.self.find(name);
        out << "  " << percent(n, s.samples) << "  " << percent(own != s.self.end() ? own->second : 0, s.samples) << "  " << padded(n, 8) << "  " << name << "\n";
    }
    out << "\nLines, by their own time\n    self   samples  line\n";
    for (const auto& [line, n] : top(s.lines, 80)) out << "  " << percent(n, s.samples) << "  " << padded(n, 8) << "  " << line << "\n";
    out << "\nThe stacks, for a flame graph (speedscope.app, or flamegraph.pl), are in " << s.path << ".folded\n";

    std::ofstream stacks(s.path + ".folded", std::ios::binary);
    for (const auto& [stack, n] : s.folded) stacks << stack << " " << n << "\n";
    std::cerr << "ww: profile of " << s.samples << " samples written to " << s.path << "\n";
}

}  // namespace

void start(const std::string& path, int microseconds) {
    if (state != nullptr) return;
    state = new State;  // kept to the end: the clock and the report outlive every VM
    state->path = path;
    state->microseconds = std::max(50, microseconds);
    state->began = std::chrono::steady_clock::now();
    enabled = true;
#ifndef _WIN32
    askReady();
#endif
    state->clock = std::thread(ticks);
    std::atexit([] { finish(); });
}

bool on() { return enabled.load(std::memory_order_relaxed); }

void attach(VM& vm) {
    if (!on()) return;
    std::lock_guard<std::mutex> hold(state->mutex);
    if (state->attached) return;
    state->attached = true;
    state->vm = &vm;
}

void detach(VM& vm) {
    if (!on()) return;
    std::lock_guard<std::mutex> hold(state->mutex);
    if (state->vm == &vm) state->vm = nullptr;
    auto& watched = state->watched;
    for (auto w = watched.begin(); w != watched.end();) {
        if (w->vm != &vm) {
            ++w;
            continue;
        }
#ifdef _WIN32
        CloseHandle(w->thread);
#endif
        w = watched.erase(w);
    }
    state->generation++;
}

void runsHere(VM& vm, const std::string& thread) {
    // Seen already on this thread (a note per thread, so that the lock is taken once).
    thread_local const VM* seenVm = nullptr;
    thread_local uint64_t seenGeneration = 0;
    std::lock_guard<std::mutex> hold(state->mutex);
    if (seenVm == &vm && seenGeneration == state->generation) return;
    seenVm = &vm;
    seenGeneration = state->generation;
    State::Watched w;
    w.vm = &vm;
    w.name = thread.empty() ? std::string("main") : thread;
#ifdef _WIN32
    w.id = GetCurrentThreadId();
    for (const State::Watched& other : state->watched)
        if (other.vm == &vm && other.id == w.id) return;
    if (DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &w.thread,
                        THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, 0) == 0)
        return;
#else
    if (!state->watched.empty()) return;  // (the first thread alone: another's id may outlive it)
    w.thread = pthread_self();
#endif
    state->watched.push_back(std::move(w));
}

void record(const std::vector<Call>& calls, const std::string& thread) {
    if (!on() || calls.empty()) return;
    State& s = *state;
    std::lock_guard<std::mutex> hold(s.mutex);
    s.samples++;
    s.threads[thread.empty() ? std::string("main") : thread]++;
    const Call& innermost = calls.front();
    s.self[functionKey(innermost)]++;
    s.lines[innermost.source + ":" + std::to_string(innermost.line) + "  " + innermost.name]++;
    std::unordered_set<std::string> seen;  // a function called inside itself counts once
    std::string stack = thread.empty() ? std::string("main") : thread;
    for (size_t i = calls.size(); i-- > 0;) {
        const std::string key = functionKey(calls[i]);
        if (seen.insert(key).second) s.total[key]++;
        stack += ";" + calls[i].name;
    }
    s.folded[stack]++;
}

void finish() {
    if (state == nullptr) return;
    {
        std::lock_guard<std::mutex> hold(state->wait);
        if (state->finished) return;
        state->finished = true;
        state->stopping = true;
    }
    state->woken.notify_all();
    if (state->clock.joinable()) state->clock.join();
    enabled = false;
    write();
}

}  // namespace ww::profile
