// The program's exit hooks (Program.onExit; the projects' needs plan, part 3): what the system
// says when it asks the program to end, waited for by a daemon thread of the program's
// (core.ww), which then runs the hooks and ends the program with exit().
//
// Linux: SIGTERM, SIGINT and SIGHUP are caught, and the handler writes the signal's number into a
// pipe that thread reads. (The plan had a thread waiting in sigwait; that needs the signals blocked
// in every thread, those started before the first hook was added too, or the system may hand one
// to a thread that is not waiting for it, and its default ends the program. A handler needs
// nothing of the other threads.)
//
// Windows: SetConsoleCtrlHandler, for Ctrl-C, Ctrl-Break and the console closed. Logoff and
// shutdown come to a console handler only in a program that has not loaded the window system
// (user32), as ww has: so a hidden window of the program's own, on a thread of its own, takes
// them as WM_ENDSESSION. For the console closed, logoff and shutdown the system gives the program
// about 5 seconds and then ends it, whatever its hooks are doing: the handler holds the system
// there (returning would let it end the program at once) until the hooks have ended it.
//
// Either way, Ctrl-C, Ctrl-Break, the console closed or a signal while the hooks run ends the
// program at once: with 128 + the signal on Linux, with STATUS_CONTROL_C_EXIT on Windows.
#include "run.h"
#include "vm.h"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <unistd.h>
#endif

namespace ww {

namespace {

// Whether the hooks are running: set as the first of them starts, whatever started them.
std::atomic<bool> hooksRunning{false};
std::once_flag installed;

#ifdef _WIN32

// What a program ended by Ctrl-C has as its exit code: STATUS_CONTROL_C_EXIT, Windows' own.
constexpr DWORD kControlCExit = 0xC000013A;

std::mutex eventsMutex;
std::condition_variable eventsChanged;
int eventsTaken = 0;

void tell() {
    {
        std::lock_guard<std::mutex> hold(eventsMutex);
        eventsTaken++;
    }
    eventsChanged.notify_all();
}

// Holds the system's thread until the hooks end the program, or the system does.
void hold() {
    for (;;) Sleep(INFINITE);
}

BOOL WINAPI onConsoleEvent(DWORD event) {
    const bool sessionEnds = event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT;
    // Logoff and shutdown may come both here and to the window: never ending the program at once.
    if (hooksRunning.load() && !sessionEnds) TerminateProcess(GetCurrentProcess(), kControlCExit);
    tell();
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) return TRUE;
    hold();
    return TRUE;
}

LRESULT CALLBACK onWindowMessage(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == WM_QUERYENDSESSION) return TRUE;
    if (message == WM_ENDSESSION && wParam != 0) {
        tell();
        hold();
    }
    return DefWindowProcW(window, message, wParam, lParam);
}

// The hidden window that hears of logoff and shutdown, and its thread's message loop.
void watchSessionEnd() {
    std::thread([] {
        WNDCLASSW kind{};
        kind.lpfnWndProc = onWindowMessage;
        kind.hInstance = GetModuleHandleW(nullptr);
        kind.lpszClassName = L"WinterWolf exit hooks";
        if (RegisterClassW(&kind) == 0) return;
        HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, kind.lpszClassName, L"", WS_OVERLAPPED, 0, 0, 0, 0, nullptr, nullptr, kind.hInstance, nullptr);
        if (window == nullptr) return;
        MSG message;
        while (GetMessageW(&message, nullptr, 0, 0) > 0) DispatchMessageW(&message);
    }).detach();
}

void install() {
    // A program started in a process group of its own (Process(stoppable = true)) has Ctrl-C
    // turned off: on again, for its hooks.
    SetConsoleCtrlHandler(nullptr, FALSE);
    SetConsoleCtrlHandler(onConsoleEvent, TRUE);
    watchSessionEnd();
}

// Waits for an event: the exit code it gives.
int waitForEnd() {
    std::unique_lock<std::mutex> lock(eventsMutex);
    eventsChanged.wait(lock, [] { return eventsTaken > 0; });
    return static_cast<int>(kControlCExit);
}

#else

int signalPipe[2] = {-1, -1};

void onSignal(int signal) {
    if (hooksRunning.load()) _exit(128 + signal);
    const unsigned char number = static_cast<unsigned char>(signal);
    const ssize_t written = ::write(signalPipe[1], &number, 1);
    (void)written;
}

void install() {
    if (::pipe(signalPipe) != 0) return;
    for (int end : signalPipe) ::fcntl(end, F_SETFD, FD_CLOEXEC);
    struct sigaction action {};
    action.sa_handler = onSignal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_RESTART;
    for (int signal : {SIGTERM, SIGINT, SIGHUP}) ::sigaction(signal, &action, nullptr);
}

int waitForEnd() {
    unsigned char number = 0;
    for (;;) {
        const ssize_t got = ::read(signalPipe[0], &number, 1);
        if (got == 1) return 128 + number;
        if (got < 0 && errno == EINTR) continue;
        // The pipe could not be made or read: nothing will come.
        for (;;) std::this_thread::sleep_for(std::chrono::hours(1));
    }
}

#endif

void define(VM& vm, ObjClass* on, const char* name, int minArgs, int maxArgs, NativeFn fn) {
    on->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(on->name->utf8() + "." + name, minArgs, maxArgs, fn)));
}

}  // namespace

void registerProgramExit(VM& vm) {
    ObjClass* hooks = vm.alloc<ObjClass>(vm.intern("exitHooks"));
    vm.defineGlobal("__exitHooks", Value::object(hooks));

    // The first hook added: what the system says is listened for from now on.
    define(vm, hooks, "install", 0, 0, [](VM& vm, int, Value*) -> Value {
        if (vm.isWorker()) throw vm.runtimeError(Thrown::IllegalStateException, "a worker adds no exit hooks: they are the program's, added by its own code");
        std::call_once(installed, install);
        return Value::null();
    });
    // Waits until the system asks the program to end; then the hooks are running, and this is the
    // exit code to end with: 128 + the signal's number (143 for SIGTERM, 130 for SIGINT), on
    // Windows STATUS_CONTROL_C_EXIT.
    define(vm, hooks, "wait", 0, 0, [](VM& vm, int, Value*) -> Value {
        int code;
        {
            LockReleased off(vm);
            code = waitForEnd();
        }
        hooksRunning = true;
        return Value::integer(code);
    });
    // The hooks start, unless they have already: whether this was the start.
    define(vm, hooks, "begin", 0, 0, [](VM&, int, Value*) -> Value {
        bool was = false;
        return Value::boolean(hooksRunning.compare_exchange_strong(was, true));
    });
    // Waits for ever: the thread that runs the hooks ends the program.
    define(vm, hooks, "park", 0, 0, [](VM& vm, int, Value*) -> Value {
        LockReleased off(vm);
        for (;;) std::this_thread::sleep_for(std::chrono::hours(1));
    });
    // What runs the hooks as the program's code ends, or ends by an error nothing caught (run.cpp):
    // given the exit code, it gives the one to end with.
    define(vm, hooks, "runner", 1, 1, [](VM& vm, int, Value* args) -> Value {
        vm.exitRunner = args[0];
        vm.exitRunnerHost = vm.currentHostShared();
        return Value::null();
    });
}

int VM::runExitHooks(int code) {
    if (exitRunner.isNull()) return code;
    try {
        HostScope in(*this, exitRunnerHost);
        Value given = Value::integer(code);
        const Value got = call(exitRunner, 1, &given);
        if (got.isInt()) code = static_cast<int>(got.as.i);
    } catch (WwThrow& thrown) {
        // What runs them failing, not a hook (each hook's error is reported as it ends): reported as an
        // error nobody caught.
        uncaughtReported = true;
        if (onThreadError) onThreadError(*this, thrown, "exit hooks");
        if (code == 0) code = kExitRuntimeError;
    } catch (const WwExit& exit) {
        code = exit.code;
    }
    return code;
}

}  // namespace ww
