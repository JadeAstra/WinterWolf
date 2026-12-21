#pragma once

// The debugger's side in the program debugged (Frostfang part E1; plans/jadegate-plan.html,
// question 8): `ww debug --connect <socket> <file>` runs the file with every instruction going by
// VM::debugStep, which stops the thread where a breakpoint is, where a step ends, or where a pause
// is asked for. What drives it is `ww dap` (lib/Debugger), the Debug Adapter Protocol's side an
// editor talks to, connected here by a Unix domain socket: one JSON object a line each way.
//
// Asked of it (each with an "id", answered with the same "id"):
//   {"cmd":"breakpoints","source":path,"lines":[...]}   the source's breakpoints, all of them
//   {"cmd":"run"}                                         the program starts (it waits until then)
//   {"cmd":"pause"}                                       the threads stop where they are next
// and of a thread stopped:
//   {"cmd":"continue"} {"cmd":"next"} {"cmd":"stepIn"} {"cmd":"stepOut"}
//   {"cmd":"stack"}                                      its frames, innermost first
//   {"cmd":"variables","frame":n}                        a frame's locals
//   {"cmd":"globals","frame":n}                          the vals and vars of the frame's file
//   {"cmd":"children","ref":n}                           a value's fields, items or entries
//   {"cmd":"evaluate","frame":n,"expression":text}       a local or one of the file's, or a field
//                                                        of one (a.b.c)
// It tells, unasked: {"event":"stopped","reason":"breakpoint"|"step"|"pause","thread":n} and
// {"event":"exited","code":n}.

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <string>

namespace ww {

class VM;
struct CallFrame;
struct FunctionProto;
struct Value;

namespace debug {

// What a byte of FunctionProto::debugMarks says of the instruction starting there.
constexpr uint8_t kLineStart = 1;   // its line is not the line of the instruction before it
constexpr uint8_t kBreakpoint = 2;  // and a breakpoint is on that line
constexpr uint8_t kAny = 0x80;      // an instruction starts here (every one has it)

// The marks VM::debugStep stops at now, against each instruction's own: kBreakpoint always, the
// starts of lines while a step is under way, any instruction while a pause is asked for.
extern std::atomic<uint8_t> want;
// Counted up each time the breakpoints change: a function whose marks were made for another is
// marked again before it goes on.
extern std::atomic<uint32_t> version;

// Connects to the adapter at the socket's file and waits for its "run" (its breakpoints set first).
// False, with why, where it cannot.
bool connect(const std::string& socketPath, std::string& why);
// A function's marks made (as its run code is addressed), or made again for the breakpoints now.
void marksMade(FunctionProto& f);
// The instruction at `at` of the frame's run code is marked for what is wanted: the debugger
// looks, and stops the thread there if it is to (VM::debugStep).
void at(VM& vm, CallFrame* frame, size_t at);
// The program has ended, with this exit code: the adapter is told.
void ended(int code);
// A val or var at the top of a file, kept in that global slot: shown with the file's frames (by
// the compiler, under the debugger).
void noteGlobal(const std::string& file, const std::string& name, int slot);

// For a host's step hook (onStep, src/std/script.ww), read on the thread of the code stepped, from
// its frames (those of FunctionProto::stepped functions): the module of the innermost (-1 for
// none); how deep its calls go, its top level 0 (a Snippy module's function, f0__module_, is its
// top level), the calls a generator is resumed from counted; `labelled`, only its functions of the
// name a translator gives the code's own (f12_name: Lykos's, whose other lambdas are its
// translator's); and its variables, as [name, value, name, value, ...]: the innermost's locals
// where one is under way, what it uses of the functions around it, then the vals and vars of
// `module`'s unit, each given a value so far.
int stepModule(VM& vm);
int64_t stepDepth(VM& vm, bool labelled);
// Whether a call of the stepped code of `module` is under way on this thread.
bool stepping(const VM& vm, int module);
Value stepVariables(VM& vm, int module);

}  // namespace debug
}  // namespace ww
