// Running a compiled program to its end: all of the ww executable a built program uses
// (M6.5 part 5). See run.h.

#include "run.h"
#include "value.h"  // utf8Keeping
#include "profile.h"
#include "native/native.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <sstream>
#include <system_error>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif
#if defined(__linux__)
#include <link.h>

// Where each part a built program can be without starts, and where they end (cmake/left_out.ld);
// null in a ww linked without that script.
extern "C" {
extern const char __ww_part_wwt[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwp[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwq[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwa[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwr[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwy[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwm[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwn[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwf[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwg[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwh[] __attribute__((weak, visibility("hidden")));
extern const char __ww_part_wwc[] __attribute__((weak, visibility("hidden")));
extern const char __ww_parts_end[] __attribute__((weak, visibility("hidden")));
}
#endif

namespace ww {

#if defined(__linux__)
const char* partStart(const std::string& name) {
    if (name == ".wwt") return __ww_part_wwt;
    if (name == ".wwp") return __ww_part_wwp;
    if (name == ".wwq") return __ww_part_wwq;
    if (name == ".wwa") return __ww_part_wwa;
    if (name == ".wwr") return __ww_part_wwr;
    if (name == ".wwy") return __ww_part_wwy;
    if (name == ".wwm") return __ww_part_wwm;
    if (name == ".wwn") return __ww_part_wwn;
    if (name == ".wwf") return __ww_part_wwf;
    if (name == ".wwg") return __ww_part_wwg;
    if (name == ".wwh") return __ww_part_wwh;
    if (name == ".wwc") return __ww_part_wwc;
    return nullptr;
}
const char* partsEnd() { return __ww_parts_end; }

// Whether `at` is in this program's file: the segment it is in has it among the bytes read from
// the file, not past them (a part `ww build` cut is zeros, or nothing, there).
bool addressInFile(const void* at) {
    struct Asked {
        uintptr_t at;
        bool found = false, inFile = false;
    } asked{reinterpret_cast<uintptr_t>(at)};
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* data) -> int {
        auto& a = *static_cast<Asked*>(data);
        for (int i = 0; i < info->dlpi_phnum; i++) {
            const ElfW(Phdr)& p = info->dlpi_phdr[i];
            if (p.p_type != PT_LOAD) continue;
            const uintptr_t start = info->dlpi_addr + p.p_vaddr;
            if (a.at < start || a.at >= start + p.p_memsz) continue;
            a.found = true;
            a.inFile = a.at - start < p.p_filesz;
            return 1;
        }
        return 0;
    }, &asked);
    return !asked.found || asked.inFile;
}
#endif

bool runningBundledProgram = false;
void (*waitForCacheWriter)() = nullptr;
std::chrono::steady_clock::time_point executableStarted;

// The file this process was started from; empty if it cannot be found out.
std::filesystem::path executablePath() {
#ifdef _WIN32
    std::wstring buffer(1024, L'\0');
    for (;;) {
        DWORD length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) return {};
        if (length < buffer.size()) return std::filesystem::path(buffer.substr(0, length));
        buffer.resize(buffer.size() * 2);
    }
#else
    std::error_code ec;
    return std::filesystem::read_symlink("/proc/self/exe", ec);
#endif
}


// Reports a problem that ends the program. A program built with --windowed has no console,
// so there the message goes in a box instead of being lost.
void reportFatal(const std::string& report) {
    std::cout.flush();
    std::cerr << report;

#ifdef _WIN32
    if (runningBundledProgram && GetConsoleWindow() == nullptr && GetFileType(GetStdHandle(STD_ERROR_HANDLE)) == FILE_TYPE_UNKNOWN) {
        std::wstring title = executablePath().stem().wstring();
        int size = MultiByteToWideChar(CP_UTF8, 0, report.data(), static_cast<int>(report.size()), nullptr, 0);
        std::wstring wide(static_cast<size_t>(size), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, report.data(), static_cast<int>(report.size()), wide.data(), size);
        MessageBoxW(nullptr, wide.c_str(), title.c_str(), MB_OK | MB_ICONERROR);
    }
#endif
}

namespace {
// A built program started with WW_LICENSES=1 says what notices it carries, and does nothing else: for whoever has
// the program and no ww. One made with --windowed has no output of its own, so it says it in the console it was
// started from, or in a box where there is none.
void sayNotices() {
    // (Why it says them and does not run comes first, and how to have it run last, where it is still on the screen.)
#ifdef _WIN32
    const std::wstring file = executablePath().filename().wstring();
    const std::string name = utf8Keeping(reinterpret_cast<const char16_t*>(file.data()), file.size());
#else
    const std::string name = executablePath().filename().string();
#endif
    const std::string text = name + " was started with the environment variable WW_LICENSES set, which asks it to show the licences of\n"
                             "what it carries and do nothing else.\n\n" +
                             reinterpret_cast<const char*>(kNotices) + "\nTo run " + name + " as usual, start it with WW_LICENSES not set:\n"
#ifdef _WIN32
                             "  PowerShell:       Remove-Item Env:WW_LICENSES\n"
                             "  Command Prompt:   set WW_LICENSES=\n"
                             "If it was set for every program, take it out of the environment variables in Windows' settings.\n";
#else
                             "  unset WW_LICENSES\n"
                             "If it is set each time you log in, take it out of the file that sets it (~/.profile, say).\n";
#endif
#ifdef _WIN32
    if (GetFileType(GetStdHandle(STD_OUTPUT_HANDLE)) == FILE_TYPE_UNKNOWN) {
        std::wstring wide(static_cast<size_t>(MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0)), L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), wide.data(), static_cast<int>(wide.size()));
        if (AttachConsole(ATTACH_PARENT_PROCESS)) {
            const HANDLE console = CreateFileW(L"CONOUT$", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
            DWORD written = 0;
            const bool said = console != INVALID_HANDLE_VALUE && WriteConsoleW(console, (L"\n" + wide).c_str(), static_cast<DWORD>(wide.size() + 1), &written, nullptr);
            if (console != INVALID_HANDLE_VALUE) CloseHandle(console);
            if (said) return;
        }
        MessageBoxW(nullptr, wide.c_str(), executablePath().stem().wstring().c_str(), MB_OK);
        return;
    }
#endif
    std::cout << text;
}
}  // namespace

void reportUncaught(VM& vm, WwThrow& thrown) {
    std::cout.flush();

    std::string text;
    try {
        // Error objects describe themselves ("Error: message"); anything else thrown is shown as a value.
        text = thrown.value.isObjType(ObjType::Instance) ? vm.stringify(thrown.value)
                                                         : "exception: " + vm.stringify(thrown.value);
    } catch (const WwThrow&) {
        text = "exception (its toString() failed)";
    }

    std::string report = "Uncaught " + text + "\n";
    for (const std::string& line : thrown.trace) report += "  " + line + "\n";
    // The errors set aside for it on the way (G40), as Java shows them.
    try {
        for (const Value& aside : vm.setAsideOf(thrown.value)) report += "  Suppressed: " + vm.stringify(aside) + "\n";
    } catch (const WwThrow&) {
        report += "  Suppressed: (its toString() failed)\n";
    }
    reportFatal(report);
}

namespace {

void reportThreadError(VM& vm, WwThrow& thrown, const std::string& threadName) {
    thrown.trace.push_back("in thread " + threadName);
    reportUncaught(vm, thrown);
}

void reportUnaskedError(VM& vm, WwThrow& thrown) {
    thrown.trace.push_back("in a job that failed with nothing asking for its error");
    reportUncaught(vm, thrown);
}

}  // namespace

// Runs a loaded program to its end: the script itself, then the event loop for as long as
// there is something for it to wait for (a timer, work in progress, a thread that is not a
// daemon). Returns the exit code.
int runProgram(VM& vm, Program& program, int entry) {
    vm.onThreadError = reportThreadError;
    vm.onUnaskedError = reportUnaskedError;
    // A worker has a VM of its own, and loads its own copy of the program from these bytes.
    vm.programImage = [image = std::make_shared<ProgramImage>(vm)](int entry) { return image->of(entry); };
    vm.onThreadExit = [](int code) {
        profile::finish();  // ww --profile: written before the process ends here
        std::cout.flush();
        std::cerr.flush();
        std::_Exit(code);
    };

    // As it ends, the jobs that failed with nothing asking for their errors and are still held
    // (8.7a): each to Program.onUncaughtError, or reported as an error nobody caught. One so
    // reported, a thread's or a job's, makes the exit code 70.
    auto reportAtEnd = [&vm](int& code) {
        try {
            vm.deliverUnasked(true);
        } catch (WwThrow& thrown) {
            reportUncaught(vm, thrown);
            vm.uncaughtReported = true;
        } catch (const WwExit& exit) {
            code = exit.code;
            return;
        }
        if (code == 0 && vm.uncaughtReported) code = kExitRuntimeError;
    };

    int code = 0;
    try {
        vm.runModule(entry);
        vm.runEventLoop(true);
        code = vm.runExitHooks(code);
        reportAtEnd(code);
    } catch (WwThrow& thrown) {
        reportUncaught(vm, thrown);
        code = vm.runExitHooks(kExitRuntimeError);
    } catch (const WwExit& exit) {
        code = vm.runExitHooks(exit.code);
        reportAtEnd(code);
    }
    // A daemon thread, or a worker still waiting in a read, cannot be left running while the
    // VM is taken apart under it: the process ends here instead.
    if (vm.threadsAlive()) {
        profile::finish();  // ww --profile: written before the process ends here
        native::printSlowCalls();  // WW_COUNT_SLOW_CALLS (native.h)
        std::cout.flush();
        std::cerr.flush();
        std::_Exit(code);
    }
    return code;
}


// ---- Programs built into an executable ----

const char kBundleMarker[8] = {'A', 'S', 'T', 'R', 'A', 'E', 'X', 'E'};

namespace {

// The size of a program attached to a file that ends with `trailer`, or -1.
int64_t sizeFromTrailer(const char* trailer, uint64_t room) {
    if (std::memcmp(trailer + 8, kBundleMarker, sizeof kBundleMarker) != 0) return -1;
    uint64_t size = 0;
    for (int i = 0; i < 8; i++) size |= static_cast<uint64_t>(static_cast<unsigned char>(trailer[i])) << (8 * i);
    return size > room ? -1 : static_cast<int64_t>(size);
}

}  // namespace

int64_t bundledProgramSize(const std::string& image) {
    if (image.size() < kBundleTrailer) return -1;
    return sizeFromTrailer(image.data() + image.size() - kBundleTrailer, image.size() - kBundleTrailer);
}

bool hasBundledProgram(const std::filesystem::path& exe) {
    std::ifstream file(exe, std::ios::binary | std::ios::ate);
    if (!file) return false;
    std::streamoff size = file.tellg();
    if (size < static_cast<std::streamoff>(kBundleTrailer)) return false;
    char marker[sizeof kBundleMarker];
    file.seekg(size - static_cast<std::streamoff>(sizeof kBundleMarker));
    file.read(marker, sizeof marker);
    return file && std::memcmp(marker, kBundleMarker, sizeof marker) == 0;
}

int runBundled(const std::filesystem::path& exe, std::vector<std::string> scriptArgs) {
    runningBundledProgram = true;
    // Only the end of the file is read: the program and the trailer after it.
    std::string bytecode;
    {
        std::ifstream file(exe, std::ios::binary | std::ios::ate);
        const std::streamoff length = file ? static_cast<std::streamoff>(file.tellg()) : 0;
        char trailer[kBundleTrailer];
        int64_t size = -1;
        if (length >= static_cast<std::streamoff>(kBundleTrailer)) {
            file.seekg(length - static_cast<std::streamoff>(kBundleTrailer));
            if (file.read(trailer, sizeof trailer)) size = sizeFromTrailer(trailer, static_cast<uint64_t>(length) - kBundleTrailer);
        }
        if (size >= 0) {
            bytecode.resize(static_cast<size_t>(size));
            file.seekg(length - static_cast<std::streamoff>(kBundleTrailer) - static_cast<std::streamoff>(size));
            if (!file.read(bytecode.data(), static_cast<std::streamsize>(size))) size = -1;
        }
        if (size < 0) {
            reportFatal(exe.filename().string() + ": the program built into this file is damaged\n");
            return kExitRuntimeError;
        }
    }

    VM vm;
    vm.scriptArgs = std::move(scriptArgs);
    Program program;
    // The native-code builder stopped before any of these goes, however this returns. The code a program compiled as it ran (exec,
    // Compiler.compile) is another Program's, whose functions call this one's: ~Program waits for the builds of its own functions alone,
    // and a build of such a function under way read this one's as they were freed (found 2026-12-23: a crash after all the output,
    // 7 runs in 10 of a Snippy program that ended as its exec's functions were being built).
    struct BuildsDone {
        ~BuildsDone() { stopNativeBuilds(); }
    } buildsDone;
    try {
        readProgram(program, vm, bytecode);
    } catch (const std::runtime_error& e) {
        reportFatal(exe.filename().string() + ": the program built into this file is damaged (" + e.what() + ")\n");
        return kExitRuntimeError;
    }

    vm.load(program);
    setSelfCommand({exe.string()});
    const int code = runProgram(vm, program, program.entry);
    stopNativeBuilds();
    // What it compiled as it ran (Script, Snippy's exec) is being written to the cache from the
    // compiled code itself, so before that goes, as the other ways of running do (2026-12-01: a
    // built program could crash here, after all its output).
    if (waitForCacheWriter != nullptr) waitForCacheWriter();
    return code;
}

namespace {
// Whether the named section's bytes are in this executable's file.
bool sectionPresent(const char* name) {
#ifdef _WIN32
    // The section's header is still there when its bytes are left out, with none of them in the
    // file; the loaded image's headers are the file's.
    const auto* image = reinterpret_cast<const unsigned char*>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(image + dos->e_lfanew);
    const IMAGE_SECTION_HEADER* section = IMAGE_FIRST_SECTION(nt);
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++, section++)
        if (std::strncmp(reinterpret_cast<const char*>(section->Name), name, IMAGE_SIZEOF_SHORT_NAME) == 0) return section->SizeOfRawData != 0;
#elif defined(__linux__)
    const char* start = partStart(name);
    if (start != nullptr) return addressInFile(start);
#else
    (void)name;
#endif
    return true;
}
}  // namespace

bool windowCodePresent() { return sectionPresent(".wwt"); }
bool tensorCodePresent() { return sectionPresent(".wwm"); }
bool webpCodePresent() { return sectionPresent(".wwp"); }
bool characterNamesPresent() { return sectionPresent(".wwn"); }
bool cryptoCodePresent() { return sectionPresent(".wwy"); }
// (Asked of ww.exe too, which has no .wwq at all: a section a file lacks counts as present, as it
// does in a ww built without parts, so whether Frostfang is linked is asked first.)
bool frostfangCodePresent() { return kFrostfangLinked && sectionPresent(".wwq"); }
// Frostfang's sound (jadegate-plan.html, part E6), a part of its own: a game may play none.
bool frostfangSoundPresent() { return kFrostfangLinked && sectionPresent(".wwa"); }
// Its serving to browsers (plans/browser-plan.html, part W1): ff.exe has it; no built program does.
bool frostfangServePresent() { return kFrostfangLinked && sectionPresent(".wwr"); }
int foreignCallbackSlotsPresent() {
    if (!sectionPresent(".wwf")) return 0;
    if (!sectionPresent(".wwg")) return 256;
    return sectionPresent(".wwh") ? 1024 : 512;
}

bool compilerCodePresent() {
    // A built program without the compiler side has no ww command either; the window's proof
    // build (D161), linked with no compiler side at all, has none to look for.
    return registerScripts != nullptr && sectionPresent(".wwc");
}

#ifdef _WIN32
namespace {
// The program's arguments as Windows holds them, in UTF-16, split by the C runtime's rules and made
// UTF-8 with a lone surrogate kept (value.cpp): argv has them in the system's code page, where a
// character outside it is lost ("é" as U+FFFD, "😀" as "??"). Split here, not by
// CommandLineToArgvW, whose shell32 is loaded only when it is needed.
std::vector<std::string> wideArguments() {
    const wchar_t* p = GetCommandLineW();
    // The program's own name: to a space or tab outside quotes, no backslash rules.
    for (bool quoted = false; *p != 0 && (quoted || (*p != L' ' && *p != L'\t')); p++)
        if (*p == L'"') quoted = !quoted;
    std::vector<std::string> args;
    for (;;) {
        while (*p == L' ' || *p == L'\t') p++;
        if (*p == 0) break;
        std::u16string arg;
        bool quoted = false;
        for (;;) {
            // 2n backslashes before a quote are n and the quote opens or closes; 2n + 1 are n and a
            // quote; before anything else they are themselves. Two quotes inside quotes are one.
            size_t slashes = 0;
            while (*p == L'\\') {
                p++;
                slashes++;
            }
            bool literal = true;
            if (*p == L'"') {
                if (slashes % 2 == 0) {
                    if (quoted && p[1] == L'"') {
                        p++;
                    } else {
                        literal = false;
                        quoted = !quoted;
                    }
                }
                slashes /= 2;
            }
            arg.append(slashes, u'\\');
            if (*p == 0 || (!quoted && (*p == L' ' || *p == L'\t'))) break;
            if (literal) arg += static_cast<char16_t>(*p);
            p++;
        }
        args.push_back(utf8Keeping(arg.data(), arg.size()));
    }
    return args;
}
}  // namespace
#endif

int startExecutable(int argc, char** argv, int (*command)(const std::vector<std::string>& args)) {
    executableStarted = std::chrono::steady_clock::now();
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif
    static char outputBuffer[1 << 16];
    std::ios::sync_with_stdio(false);
    std::cout.rdbuf()->pubsetbuf(outputBuffer, sizeof outputBuffer);

    int code;
    try {
        std::vector<std::string> args(argv + 1, argv + argc);
#ifdef _WIN32
        if (std::vector<std::string> wide = wideArguments(); wide.size() == args.size()) args = std::move(wide);
#endif
        std::filesystem::path self = executablePath();
        if (!self.empty() && hasBundledProgram(self)) {
            if (const char* asked = std::getenv("WW_LICENSES"); asked != nullptr && *asked != '\0' && std::strcmp(asked, "0") != 0) {
                sayNotices();
                code = 0;
            } else {
                code = runBundled(self, std::move(args));
            }
        } else if (command != nullptr) {
            code = command(args);
        } else {
            reportFatal("ww: this executable holds no program and no ww command\n");
            code = kExitUsage;
        }
#ifdef _WIN32
    } catch (const std::system_error& e) {
        // A file or folder named by half a UTF-16 pair, which Windows allows and which is no text (0.10.00055).
        const bool noText = e.code().category() == std::system_category() && e.code().value() == ERROR_NO_UNICODE_TRANSLATION;
        reportFatal(noText ? std::string("ww: the name of a file or folder is no text (half of a UTF-16 pair alone), and ww cannot use it; name it otherwise\n")
                           : std::string("ww: internal error: ") + e.what() + "\n");
        code = noText ? kExitNoInput : kExitRuntimeError;
#endif
    } catch (const std::exception& e) {
        reportFatal(std::string("ww: internal error: ") + e.what() + "\n");
        code = kExitRuntimeError;
    }
    // The native-code builder stopped here, before exit() holds the C runtime's lock: a build
    // under way may need that lock (its thread's first use of a function's static registers the
    // static's destructor), and the builder's own handler among exit()'s waits for that build.
    // ww hung at its end, idle, as a long Lykos translation's builds were under way (2026-12-10).
    stopNativeBuilds();
    std::cout.flush();
    return code;
}

}  // namespace ww
