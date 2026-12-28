#pragma once

// Running a compiled program to its end: all of the ww executable a built program uses
// (M6.5 part 5). The ww command itself is in command.cpp, in a part of the executable
// that `ww build` leaves out of what it writes.

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "bytecode.h"
#include "vm.h"

namespace ww {

// Exit codes, after BSD sysexits.
constexpr int kExitUsage = 64;
constexpr int kExitCompileError = 65;
constexpr int kExitNoInput = 66;
constexpr int kExitRuntimeError = 70;
constexpr int kExitCannotWrite = 73;

// Set when this executable is a built program rather than the ww command.
extern bool runningBundledProgram;

// The file this process was started from; empty if it cannot be found out.
std::filesystem::path executablePath();

// Reports a problem that ends the program. A program built with --windowed has no console,
// so there the message goes in a box instead of being lost.
void reportFatal(const std::string& report);
// Reports an error nothing caught, with where it was thrown.
void reportUncaught(VM& vm, WwThrow& thrown);

// Runs a loaded program to its end: the script itself, then the event loop for as long as
// there is something for it to wait for. Returns the exit code.
int runProgram(VM& vm, Program& program, int entry);

// ---- Programs built into an executable ----
//
// `ww build --exe` makes a copy of this executable with the compiled program attached to
// the end, followed by the program's size and a marker. A copy that finds such a program on
// itself runs it instead of acting as the ww command.

extern const char kBundleMarker[8];
constexpr size_t kBundleTrailer = 8 + sizeof kBundleMarker;  // program size, then the marker

// The size of the program attached to `image`, or -1 if there is none.
int64_t bundledProgramSize(const std::string& image);
// Whether a program is attached to the file; reads only its last bytes.
bool hasBundledProgram(const std::filesystem::path& exe);
// Runs the program attached to this executable. Every command-line argument is the program's.
int runBundled(const std::filesystem::path& exe, std::vector<std::string> scriptArgs);

// When this executable began its work (main's first line).
extern std::chrono::steady_clock::time_point executableStarted;

// What main does (main.cpp): runs the program built into this executable if there is one, and
// otherwise `command`, the ww command (command.cpp), or with none says so. A built program
// has no command: what it is made of is left out of its file, and it is never called there.
int startExecutable(int argc, char** argv, int (*command)(const std::vector<std::string>& args));

// The ww command, given the command line's arguments (command.cpp).
int wwCommandMain(const std::vector<std::string>& args);

// Whether the part of this executable with Jade's window, drawing and the text engine is in
// its file: a built program that reaches neither has it left out (M6.5 part 5).
bool windowCodePresent();
// Whether Tensor's code, WebP's and the names of characters are (__tensor, __webp, charNamed and
// its like), and Crypto's: a built program that names none of them has them left out.
bool tensorCodePresent();
bool webpCodePresent();
bool characterNamesPresent();
#if defined(__linux__)
// Where the part of that name starts in this ww (cmake/left_out.ld; ".wwt" and the rest), and
// where they all end; null in a ww linked without that script. Whether an address's bytes were
// read from the program's file (not cut from it by ww build).
const char* partStart(const std::string& name);
const char* partsEnd();
bool addressInFile(const void* at);
#endif
bool cryptoCodePresent();  // __crypto, import Crypto's primitives
// cmake/notices.txt and LICENSE-Unicode.txt (cmake/embed_text.cmake), ended by a 0: in the core, so that every
// program with Unicode's data in it has Unicode's licence in it too. Its first line is what ww --licenses <program>
// finds it by (0.10.00048). Program.licenses, ww --licenses, and a built program started with WW_LICENSES=1.
extern const unsigned char kNotices[];
// Frostfang (plans/frostfang-plan.html, part F0): linked into ff.exe alone, true there and false in
// ww.exe (src/frostfang/linked.cpp, src/frostfang_absent.cpp); and whether its part (.wwq) is in
// this file, which it is not in ww.exe, nor in a program ff builds that names none of it.
extern const bool kFrostfangLinked;
bool frostfangCodePresent();
// Frostfang's sound (.wwa; jadegate-plan.html, part E6), likewise: a game that plays none is without it.
bool frostfangSoundPresent();
// Its serving to browsers (.wwr; plans/browser-plan.html, part W1): in ff.exe, and in no program it builds.
bool frostfangServePresent();
// The libraries ww carries beyond lib/'s own (embed_lib.cmake): in ff.exe, Frostfang's; none in ww.exe.
struct LibraryPack {
    const unsigned char* source = nullptr;
    const size_t* ends = nullptr;
    const char* const* names = nullptr;
    size_t count = 0;
    const char* hash = "";
};
bool extraLibrary(LibraryPack& pack);
// How many ForeignCallback slots this executable has: 1,024 in ww, and in a built program those its
// ForeignCallback.slots asked for (256, 512 or 1,024), or none where it makes no callback.
int foreignCallbackSlotsPresent();
// Whether the compiler side (and the standard library's source) is in its file: a built
// program keeps it only where it uses Script, which compiles as the program runs (D161).
bool compilerCodePresent();
// Waits for the cache's writer (cache.cpp, waitForKeeping), which the cache sets as it starts one:
// null in a program where none was started, or which has no compiler side to start one. A built
// program that compiles as it runs calls it before the code the writer reads is taken apart.
extern void (*waitForCacheWriter)();
// ww's compiler side, for scripts compiled as a program runs (script.cpp): what main sets
// registerScripts to.
void registerScriptsHere(VM& vm);

}  // namespace ww
