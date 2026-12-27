// Scripts compiled and run as a program runs (plans/scripting-plan.html, parts 1 and 2): the
// built-in __script, which src/std/script.ww is written on.
//
// A script runs in a VM other than the program's, on a thread of its own, and shares nothing
// with the program. That VM is a host: either the script's own, made as it starts from the
// image its compile wrote (the standard library and the script), or a ScriptVM, which the
// program makes and gives several scripts, each compiled into it as it runs (by a compiler that
// lives on its thread, as the shell's does), so that they share one copy of the standard library
// and of what they import. Compiling needs the compiler, so this file is on the compiler side: a
// program built into an executable keeps that side where it uses Script (D161).
//
// The two sides talk by requests: the program calls a script's functions by name, asks for the
// object the script gives (its contract's interface), and calls the objects and functions the
// script has handed it; the script calls the program's `api` and the objects and functions
// handed to it. Each request goes to the side that owns what it calls, which serves it on its
// own thread: one waiting for an answer of its own serves what the other side asks meanwhile (a
// callback in the middle of a call), for every script of the host (one script's call may be
// served by calling another's), and one doing nothing hears of it on its event loop. What
// passes is copied as a worker's messages are (worker.cpp), frozen data shared; an object of an
// ordinary class, or a function, goes as a handle (HandleWays), which the other side makes into
// an object of the contract interface it implements (its __ScriptProxy_ class), or a function,
// each call of which comes back here.

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <iostream>
#include <ostream>
#include <streambuf>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>
#include <unordered_map>

#include "builtins.h"
#include "bytecode.h"
#include "cache.h"
#include "compiler.h"
#include "run.h"
#include "vm.h"

#include "section_compiler.h"

namespace ww {

std::vector<std::string> commandLibraryPaths();  // command.cpp: where `import Jade` and the like look

namespace {

struct ScriptHost;
struct HostKeeper;
struct RunHold;

// A script compiled: what a start runs. For one with a VM of its own, its program's image,
// which the start reads into that VM; for one compiled in a ScriptVM, its modules are that VM's
// already, and it starts once.
struct CompiledScript {
    std::string name;
    std::string image;                           // empty for one compiled in a ScriptVM
    std::shared_ptr<HostKeeper> in;              // the ScriptVM it was compiled in, if any, kept going
    std::vector<int> modules;                    // to run, in order: the contract's, the script's
    std::unordered_map<std::string, int> names;  // what it declares at its top level: global slots
    std::unordered_map<std::string, int> contractSlots;  // its contract's classes and proxies
    bool gives = false;                          // it gives its contract's interface
    mutable bool started = false;
    bool safe = true;                            // its VM reaches nothing outside the program (part 3)
    int entry = -1;                              // its own module, whose last expression it gives (5.4)
    int language = kLanguageWinterWolf;          // Snippy's: its functions are __py_name (5.4); Lykos's __js_name (J4)
};

enum Side : int { kProgram = 0, kScript = 1 };

struct ScriptRun;

// One thing one side asks of the other, for one script.
struct Request {
    enum Kind : uint8_t { TopLevel, Method, Property, Function, Gives } kind = TopLevel;
    std::shared_ptr<ScriptRun> run;
    int64_t target = 0;  // a handle's id, on the side that serves it
    std::string member;  // a function's or a member's name
    std::shared_ptr<Message> arguments;
    std::shared_ptr<Message> result;
    std::string failure;  // what was thrown, as text
    bool limited = false;  // what failed it was a limit of the script's (part 4)
    bool halted = false;   // or its host's step hook stopped it (onStep)
    bool done = false;
};

// What a script may take (the scripting plan, part 4): each call from the program its time, in
// nanoseconds, and its count of steps (-1: none); the VM its heap, in bytes, and its depth, in
// calls (0: none).
struct Limits {
    int64_t time = 0;
    int64_t steps = -1;
    int64_t memory = 0;
    int depth = 0;
};

// A VM scripts run in, and its thread. Everything in it is guarded by the mutex, so that either
// side may go away while the other still holds it.
struct ScriptHost {
    std::mutex mutex;
    std::condition_variable changed;
    VM* sides[2] = {nullptr, nullptr};  // the program's VM, and the scripts' own while it runs
    bool shared = false;                // a ScriptVM, which compiles what it runs
    bool up = false;                    // its VM is made and loaded
    bool ended = false;
    std::string failure;  // why it ended, where it failed
    std::deque<std::shared_ptr<Request>> asked[2];  // what each side has to do for the other
    CompilerSession* session = nullptr;             // a ScriptVM's compiler, on its own thread
    // Compiles and starts the program has asked of a ScriptVM, `nested` where a script of it is
    // waiting for the program meanwhile.
    std::deque<std::function<void(VM&, bool nested)>> jobs;
    bool safe = true;                               // a ScriptVM's: its scripts reach nothing outside
    bool compiles = false;  // a safe ScriptVM's scripts compile code as they run (eval, exec), safe still
    // Where its scripts' print goes, where the program gave a function for it: that function's
    // handle in the program's VM (-1 for none), and the stream that sends it each line.
    int64_t output = -1;
    std::unique_ptr<std::streambuf> outputBuffer;
    std::unique_ptr<std::ostream> outputStream;
    Limits limits;
    int calls = 0;  // the program's calls being served now, one inside another (the script's thread's)
    // The host the program made it under, which the program's side of each call from its scripts
    // runs with (its api, its function for their print), wherever the program serves it (the
    // sandbox plan, part 2).
    std::shared_ptr<Host> programHost;
};

// A script started, in a host.
struct ScriptRun {
    std::shared_ptr<ScriptHost> host;
    std::shared_ptr<const CompiledScript> compiled;
    bool ready = false;   // its top level has run: it takes calls
    bool ended = false;   // it, or its host, has ended (a ScriptVM's: it was stopped alone)
    std::string failure;  // why it ended, where it failed
    bool limited = false;  // its top level failed by a limit
    bool halted = false;   // or was stopped by its host's step hook
    std::shared_ptr<Message> api;  // the program's object for the script's `api`
    std::shared_ptr<Message> value;  // what its top level's last expression gave (RunningScript.value)
    std::string valueRefused;        // why that value could not be copied over (asked for, it says so)
    std::shared_ptr<Message> modules;  // the host's modules, by name (part 5.4, step 4)
    std::shared_ptr<Message> hook;     // the host's statement hook
    std::weak_ptr<RunHold> hold;       // what keeps it going for the program (RunHold)
};

// A handle: what one side's object or function stands for on the other side.
struct Handle {
    std::weak_ptr<ScriptRun> run;
    Side owner;
    int64_t id;
    std::shared_ptr<RunHold> hold;  // the program's handle of one of the script's objects keeps it going
};

// The script a host's VM is starting, for its `api` (__script.api), read as its top level runs.
std::mutex runsMutex;
// (Made on first use, as every global here is: D161.)
std::unordered_map<const VM*, std::weak_ptr<ScriptRun>>& starting() {
    static std::unordered_map<const VM*, std::weak_ptr<ScriptRun>> runs;
    return runs;
}

// One compile at a time, whatever thread asks: the compiler keeps a few things of its own for
// the whole process (the times of its parts, the facts it learns about paths).
std::mutex compiling;

struct Problem {
    std::string file;
    int line = 0;
    int col = 0;
    std::string message;
};

// A problem as CompileError::format writes the ones after the first: "file:line:col: error: what".
Problem problemOf(const std::string& text) {
    Problem p;
    const size_t mark = text.find(": error: ");
    if (mark == std::string::npos) {
        p.message = text;
        return p;
    }
    p.message = text.substr(mark + 9);
    const std::string where = text.substr(0, mark);
    const size_t colAt = where.rfind(':');
    const size_t lineAt = colAt == std::string::npos || colAt == 0 ? std::string::npos : where.rfind(':', colAt - 1);
    if (lineAt == std::string::npos) {
        p.file = where;
        return p;
    }
    p.file = where.substr(0, lineAt);
    p.line = std::atoi(where.substr(lineAt + 1, colAt - lineAt - 1).c_str());
    p.col = std::atoi(where.substr(colAt + 1).c_str());
    return p;
}

void addProblems(const CompileError& e, std::vector<Problem>& problems) {
    problems.push_back({e.file, e.line, e.col, e.what()});
    for (const std::string& more : e.more) problems.push_back(problemOf(more));
}

// The language a compile was given (std's __languageOf): an int, or a bool for Snippy's or not.
int languageOf(VM& vm, Value v) {
    if (v.isBool()) return v.truthy() ? kLanguageSnippy : kLanguageWinterWolf;
    const int64_t n = vm.toInt(v, "the source's language");
    if (n < kLanguageWinterWolf || n > kLanguageLykos) throw vm.runtimeError(Thrown::IllegalArgumentException, "not a source's language");
    return static_cast<int>(n);
}

// What an error thrown in a VM says, with where it was thrown.
std::string describe(VM& vm, WwThrow& thrown) {
    std::string text;
    try {
        text = thrown.value.isObjType(ObjType::Instance) ? vm.stringify(thrown.value) : "exception: " + vm.stringify(thrown.value);
    } catch (const WwThrow&) {
        text = "exception (its toString() failed)";
    }
    // A Snippy script's failure carries Python's traceback, which says where (part 5.4): the
    // runtime's own frames are not the script's.
    if (text.find("Traceback (most recent call last):") != std::string::npos) return text;
    // A Lykos script's carries its stack as V8 writes it ("\n    at f (app.js:2:9)", J4), or for
    // a value thrown that is not an Error, none, as Node has it ("Uncaught 7").
    if (text.find("\n    at ") != std::string::npos || text.substr(0, text.find('\n')).find("Uncaught ") != std::string::npos) return text;
    for (const std::string& line : thrown.trace) text += "\n  " + line;
    return text;
}

template <class T>
T* resourceOf(VM& vm, Value v, const char* kind, const char* what) {
    if (!v.isObjType(ObjType::Resource) || std::strcmp(static_cast<ObjResource*>(v.as.obj)->kind, kind) != 0)
        throw vm.runtimeError(Thrown::IllegalArgumentException, std::string("not ") + what);
    return reinterpret_cast<T*>(static_cast<ObjResource*>(v.as.obj)->id);
}

std::shared_ptr<const CompiledScript>& compiledOf(VM& vm, Value v) {
    return *resourceOf<std::shared_ptr<const CompiledScript>>(vm, v, "script", "a compiled script");
}
std::shared_ptr<ScriptRun>& runOf(VM& vm, Value v);  // below RunningResource

// What keeps a ScriptVM going: held by the program's ScriptVM, by each script compiled in it and
// so by each started there. As the last of them goes, nothing can give it a script or call one
// any more, and it is stopped. Its thread holds the host alone, not this.
struct HostKeeper {
    std::shared_ptr<ScriptHost> host;
    explicit HostKeeper(std::shared_ptr<ScriptHost> h) : host(std::move(h)) {}
    ~HostKeeper();
    HostKeeper(const HostKeeper&) = delete;
    HostKeeper& operator=(const HostKeeper&) = delete;
};

std::shared_ptr<HostKeeper>& keeperOf(VM& vm, Value v) { return *resourceOf<std::shared_ptr<HostKeeper>>(vm, v, "script vm", "a ScriptVM"); }
std::shared_ptr<ScriptHost>& hostOf(VM& vm, Value v) { return keeperOf(vm, v)->host; }

void releaseCompiled(int64_t id) { delete reinterpret_cast<std::shared_ptr<const CompiledScript>*>(id); }
void releaseHandle(int64_t id) { delete reinterpret_cast<Handle*>(id); }

// Stops a host's VM, whatever it is doing: waiting for the program, too (waitServing).
void stopHost(ScriptHost& host) {
    std::lock_guard<std::mutex> hold(host.mutex);
    if (host.sides[kScript] == nullptr) return;
    host.sides[kScript]->requestStop();
    host.changed.notify_all();
}

HostKeeper::~HostKeeper() { stopHost(*host); }

// A ScriptVM the program no longer reaches: let go of, stopped once no script of it is held either.
void releaseHost(int64_t id) { delete reinterpret_cast<std::shared_ptr<HostKeeper>*>(id); }

// What keeps a run going for the program: its RunningScript, and each handle the program holds
// of one of the script's objects (what it gives, a function it handed over). Once the program
// reaches none of them, nothing can call the script any more: it is stopped; in a ScriptVM, it
// alone, which ends it there (the VM going on for the others). Until 2026-11-25 the
// RunningScript alone kept it: `start().gives` kept, the RunningScript let go of, and the next
// collection ended the script under the object it gave (tests/scripts_snippy_edge.ww under GC
// stress). stop() still ends it at once.
struct RunHold {
    std::shared_ptr<ScriptRun> run;
    ~RunHold() {
        if (run == nullptr || run->host == nullptr) return;  // never started
        ScriptHost& host = *run->host;
        if (host.shared) {
            std::lock_guard<std::mutex> hold(host.mutex);
            run->ended = true;
        } else {
            stopHost(host);
        }
    }
};

// What a RunningScript holds: its run, and its share of keeping it going.
struct RunningResource {
    std::shared_ptr<ScriptRun> run;
    std::shared_ptr<RunHold> hold;
};

void releaseRun(int64_t id) { delete reinterpret_cast<RunningResource*>(id); }
std::shared_ptr<ScriptRun>& runOf(VM& vm, Value v) { return resourceOf<RunningResource>(vm, v, "running script", "a running script")->run; }

// The handles a side has given in a run, let go of as the run ends there.
void forgetHandles(VM& vm, const ScriptRun* run) {
    for (auto it = vm.scriptHandles.begin(); it != vm.scriptHandles.end();)
        it = it->second.run == run ? vm.scriptHandles.erase(it) : std::next(it);
    vm.scriptHandleIds.erase(run);
}

// Those of every run that is gone, whose program let go of it without a stop; and, given `host`, all
// that were handed to the scripts of that VM and the function for their print, once it is stopped.
void forgetEnded(VM& vm, const ScriptHost* host = nullptr) {
    for (auto it = vm.scriptHandles.begin(); it != vm.scriptHandles.end();) {
        const VM::ScriptHandle& h = it->second;
        if ((host != nullptr && h.host == host) || h.alive.expired()) {
            vm.scriptHandleIds.erase(h.run);
            it = vm.scriptHandles.erase(it);
        } else {
            ++it;
        }
    }
}
// Those of a VM stopped, once what its scripts had asked before that (a line printed) is served: each
// of those waits on the program's event loop, and this after them.
void forgetStopped(VM& vm, const std::shared_ptr<ScriptHost>& host) {
    vm.postNative([host](VM& own) { forgetEnded(own, host.get()); });
}

// ---- Handles ----

// What one side's messages do with objects and functions (worker.cpp's HandleWays), in a run.
struct Ways final : HandleWays {
    std::shared_ptr<ScriptRun> run;
    Side me;
    HandleWays* outer;
    Ways(std::shared_ptr<ScriptRun> r, Side side) : run(std::move(r)), me(side), outer(handleWays) { handleWays = this; }
    ~Ways() override { handleWays = outer; }
    Ways(const Ways&) = delete;
    Ways& operator=(const Ways&) = delete;

    // A script's own (its contract's), in a VM where each script has its own.
    ObjClass* classNamed(VM& vm, const std::string& name) override {
        if (me == kScript) {
            const auto& slots = run->compiled->contractSlots;
            if (auto found = slots.find(name); found != slots.end()) {
                const Value v = vm.globalAt(found->second);
                if (v.isObjType(ObjType::Class)) return asClass(v);
            }
        }
        return vm.classNamed(name);
    }

    bool give(VM& vm, Value v, int64_t& id, bool& home, bool& function, std::vector<std::string>& interfaces) override {
        if (!v.isObj()) return false;
        // What stands here for the other side's own goes home as that.
        if (const ObjClass* cls = classOf(v); cls != nullptr && v.isObjType(ObjType::Instance) && cls->name->utf8().rfind("__ScriptProxy_", 0) == 0) {
            Value inner;
            if (asInstance(v)->readText(vm.intern("__handle"), inner) && inner.isObjType(ObjType::Resource) &&
                std::strcmp(static_cast<ObjResource*>(inner.as.obj)->kind, "script handle") == 0) {
                const Handle& h = *reinterpret_cast<Handle*>(static_cast<ObjResource*>(inner.as.obj)->id);
                if (h.run.lock() == run && h.owner != me) {
                    id = h.id;
                    home = true;
                    return true;
                }
            }
        }
        if (v.isObjType(ObjType::BoundNative) && asBoundNative(v)->receiver.isObjType(ObjType::Resource) &&
            std::strcmp(static_cast<ObjResource*>(asBoundNative(v)->receiver.as.obj)->kind, "script handle") == 0) {
            const Handle& h = *reinterpret_cast<Handle*>(static_cast<ObjResource*>(asBoundNative(v)->receiver.as.obj)->id);
            if (h.run.lock() == run && h.owner != me) {
                id = h.id;
                home = true;
                function = true;
                return true;
            }
        }
        function = v.isObjType(ObjType::Closure) || v.isObjType(ObjType::Native) || v.isObjType(ObjType::BoundMethod) ||
                   v.isObjType(ObjType::BoundNative);
        const ObjClass* cls = classOf(v);
        if (!function) {
            if (!v.isObjType(ObjType::Instance) || cls == nullptr || cls->isEnum || cls->interfaces.empty()) return false;
            for (const ObjClass* face : cls->interfaces) interfaces.push_back(face->name->utf8());
        }
        // The same object, the same handle, for as long as the run lasts.
        auto& ids = vm.scriptHandleIds[run.get()];
        if (auto known = ids.find(v.as.obj); known != ids.end()) {
            id = known->second;
        } else {
            id = vm.nextScriptHandle++;
            ids[v.as.obj] = id;
            vm.scriptHandles[id] = VM::ScriptHandle{v, run.get(), run->host.get(), run};
        }
        return true;
    }

    Value take(VM& vm, int64_t id, bool home, bool function, const std::vector<std::string>& interfaces) override {
        if (home) {
            auto found = vm.scriptHandles.find(id);
            if (found == vm.scriptHandles.end()) throw vm.runtimeError(Thrown::IllegalStateException, "a handle came back for something no longer held");
            return found->second.value;
        }
        auto* handle = new Handle{run, me == kProgram ? kScript : kProgram, id, me == kProgram ? run->hold.lock() : nullptr};
        const Value resource = Value::object(vm.alloc<ObjResource>("script handle", reinterpret_cast<int64_t>(handle), &releaseHandle));
        TempRoot keep(vm, resource);
        if (function) {
            static const NativeMethod forward{"a script's function", 0, 255, [](VM& vm, Value self, int argc, Value* args) -> Value {
                                                  return forwardCall(vm, self, Request::Function, "", argc, args);
                                              }};
            return Value::object(vm.alloc<ObjBoundNative>(resource, &forward));
        }
        for (const std::string& face : interfaces)
            if (ObjClass* proxy = classNamed(vm, "__ScriptProxy_" + face)) {
                Value self = resource;
                return vm.call(Value::object(proxy), 1, &self);
            }
        std::string names;
        for (const std::string& face : interfaces) names += (names.empty() ? "" : ", ") + face;
        throw vm.runtimeError(Thrown::IllegalArgumentException,
                              "an object was handed over that implements no interface of the script's contract (" + (names.empty() ? std::string("none") : names) +
                                  "): what is not data goes as an object of a contract's interface");
    }

    static Value forwardCall(VM& vm, Value handle, Request::Kind kind, const std::string& member, int argc, Value* args);
};

std::shared_ptr<Message> write(VM& vm, const std::shared_ptr<ScriptRun>& run, Side side, Value v) {
    Ways ways(run, side);
    return messageFor(vm, v);
}

Value read(VM& vm, const std::shared_ptr<ScriptRun>& run, Side side, const Message& message) {
    Ways ways(run, side);
    return readMessage(vm, message);
}

// ---- Limits (the scripting plan, part 4) ----
//
// A call's time is kept by one thread for the whole process, which tells a script's VM when its
// limit has passed (VM::limitPassed). Its clock runs while the script works on the call, not
// while it waits for the program to answer it: the program's time is not the script's.

using Steady = std::chrono::steady_clock;

// A length of time as a limit says it: "20 ms", "1.5 ms", "300 µs".
std::string timeText(int64_t nanos) {
    if (nanos % 1000000 == 0) return std::to_string(nanos / 1000000) + " ms";
    if (nanos >= 1000000) {
        char text[32];
        std::snprintf(text, sizeof text, "%.3g ms", static_cast<double>(nanos) / 1e6);
        return text;
    }
    if (nanos % 1000 == 0) return std::to_string(nanos / 1000) + " \xC2\xB5s";
    return std::to_string(nanos) + " ns";
}

class Watchdog {
public:
    static Watchdog& the() {
        static Watchdog* const made = new Watchdog;  // never freed: its thread runs as long as the process
        return *made;
    }

    // The call `host` is serving now has `nanos` of its own time.
    void arm(const ScriptHost* host, VM* vm, int64_t nanos) {
        std::lock_guard<std::mutex> hold(mutex_);
        if (!started_) {
            started_ = true;
            std::thread([this] { run(); }).detach();
        }
        clocks_[host] = Clock{vm, nanos, nanos, Steady::now(), true, false};
        changed_.notify_all();
    }
    // The script waits for the program meanwhile: its clock stopped, and started again.
    void pause(const ScriptHost* host) {
        std::lock_guard<std::mutex> hold(mutex_);
        auto found = clocks_.find(host);
        if (found == clocks_.end() || !found->second.running) return;
        Clock& c = found->second;
        c.left -= std::chrono::duration_cast<std::chrono::nanoseconds>(Steady::now() - c.since).count();
        c.running = false;
    }
    void resume(const ScriptHost* host) {
        std::lock_guard<std::mutex> hold(mutex_);
        auto found = clocks_.find(host);
        if (found == clocks_.end() || found->second.running) return;
        found->second.since = Steady::now();
        found->second.running = true;
        changed_.notify_all();
    }
    // The call has ended: its VM is no longer told anything.
    void disarm(const ScriptHost* host) {
        std::lock_guard<std::mutex> hold(mutex_);
        clocks_.erase(host);
    }

private:
    struct Clock {
        VM* vm;
        int64_t given;
        int64_t left;
        Steady::time_point since;
        bool running;
        bool fired;
    };
    std::mutex mutex_;
    std::condition_variable changed_;
    std::unordered_map<const ScriptHost*, Clock> clocks_;
    bool started_ = false;

    void run() {
        std::unique_lock<std::mutex> hold(mutex_);
        for (;;) {
            const Steady::time_point now = Steady::now();
            Steady::time_point next = Steady::time_point::max();
            for (auto& [host, c] : clocks_) {
                if (!c.running || c.fired) continue;
                const Steady::time_point due = c.since + std::chrono::nanoseconds(c.left);
                if (due <= now) {
                    c.fired = true;
                    c.vm->limitPassed("the call ran past its time limit of " + timeText(c.given));
                } else {
                    next = std::min(next, due);
                }
            }
            if (next == Steady::time_point::max()) changed_.wait(hold);
            else changed_.wait_until(hold, next);
        }
    }
};

// The limits of a call from the program as the script serves it: of the outermost one (what the
// program asks while the script waits on it is within that call), its steps counted and its
// time kept; as it ends, its limit forgotten.
class CallLimits {
public:
    CallLimits(VM& vm, ScriptHost& host) : vm_(vm), host_(host) {
        if (host_.calls++ != 0) return;
        if (host_.limits.steps >= 0) vm_.countSteps(host_.limits.steps);
        if (host_.limits.time > 0) Watchdog::the().arm(&host_, &vm_, host_.limits.time);
    }
    ~CallLimits() {
        if (--host_.calls != 0) return;
        if (host_.limits.time > 0) Watchdog::the().disarm(&host_);
        vm_.clearLimit();
    }
    CallLimits(const CallLimits&) = delete;
    CallLimits& operator=(const CallLimits&) = delete;

private:
    VM& vm_;
    ScriptHost& host_;
};

// A script's clock stopped while it waits on the program (within a call that keeps time).
class ClockPaused {
public:
    explicit ClockPaused(const ScriptHost& host, bool on) : host_(host), on_(on && host.limits.time > 0 && host.calls > 0) {
        if (on_) Watchdog::the().pause(&host_);
    }
    ~ClockPaused() {
        if (on_) Watchdog::the().resume(&host_);
    }
    ClockPaused(const ClockPaused&) = delete;
    ClockPaused& operator=(const ClockPaused&) = delete;

private:
    const ScriptHost& host_;
    bool on_;
};

// What code compiled into the program does (__runHere, __callHere), where its host's step hook
// stopped it: unwound by no catch and no finally of the code's (WwThrow::stopped), here it is a
// ScriptStoppedException the program takes, its own catch and finally around the call running.
template <class Run>
Value stoppedHere(VM& vm, Run run) {
    VM::StopWatch watch;
    auto told = [&] {
        const std::string at = watch.stop()->first;
        watch.take();
        return vm.runtimeError(Thrown::ScriptStoppedException, at);
    };
    try {
        const Value given = run();
        if (watch.stop() == nullptr) return given;
    } catch (WwThrow&) {
        if (watch.stop() == nullptr) throw;
        throw told();
    }
    throw told();
}

// ---- Requests ----

// Does one request, on the side that owns what it calls (`me`), with that VM's lock held.
void serve(VM& vm, Side me, const std::shared_ptr<Request>& request) {
    const std::shared_ptr<ScriptRun>& run = request->run;
    std::shared_ptr<Message> result;
    std::string failure;
    bool stopped = false;
    bool limited = false;
    bool halted = false;
    std::optional<CallLimits> limits;
    if (me == kScript) limits.emplace(vm, *run->host);
    VM::HostScope under(vm, me == kProgram && run->host != nullptr ? run->host->programHost : nullptr);
    VM::StopWatch watch;
    try {
        const Value arguments = request->arguments != nullptr ? read(vm, run, me, *request->arguments) : Value::null();
        TempRoot keepArguments(vm, arguments);
        std::vector<Value> given;
        if (arguments.isObjType(ObjType::List))
            for (size_t i = 0; i < asList(arguments)->size(); i++) given.push_back(vm.listGet(asList(arguments), i));
        TempVector keepGiven(vm, given);
        Value answered = Value::null();
        Value target = Value::null();
        if (request->kind != Request::TopLevel && request->kind != Request::Gives) {
            auto found = vm.scriptHandles.find(request->target);
            if (found == vm.scriptHandles.end()) throw vm.runtimeError(Thrown::IllegalStateException, "a call came for something no longer held");
            target = found->second.value;
        }
        TempRoot keepTarget(vm, target);
        const auto& names = run->compiled->names;
        switch (request->kind) {
            case Request::TopLevel: {
                auto found = names.find(request->member);
                const int language = run->compiled->language;
                // (__stepVariables: the variables of code compiled with a step hook, RunningScript.variables.)
                const bool stepVariables = request->member == "__stepVariables";
                if (language != kLanguageWinterWolf && !stepVariables) found = names.find((language == kLanguageSnippy ? "__py_" : "__js_") + request->member);
                const Value function = found == names.end() || (language == kLanguageWinterWolf && !stepVariables && request->member.rfind("__", 0) == 0) ? Value::null() : vm.globalAt(found->second);
                if (!function.isObjType(ObjType::Closure)) {
                    failure = "the script has no function named '" + request->member + "'";
                    break;
                }
                answered = vm.call(function, static_cast<int>(given.size()), given.data());
                break;
            }
            case Request::Gives: {
                const auto found = names.find("__scriptGives");
                answered = found == names.end() ? Value::null() : vm.globalAt(found->second);
                break;
            }
            case Request::Method: {
                const Value method = vm.memberGet(target, vm.intern(request->member));
                TempRoot keepMethod(vm, method);
                answered = vm.call(method, static_cast<int>(given.size()), given.data());
                break;
            }
            case Request::Property: answered = vm.memberGet(target, vm.intern(request->member)); break;
            case Request::Function: answered = vm.call(target, static_cast<int>(given.size()), given.data()); break;
        }
        TempRoot keepAnswer(vm, answered);
        if (failure.empty()) result = write(vm, run, me, answered);
    } catch (WwThrow& thrown) {
        halted = watch.stop() != nullptr;
        limited = thrown.limit && !halted;
        failure = halted ? watch.stop()->first : limited ? vm.limitText() : describe(vm, thrown);
    } catch (const WorkerStop&) {
        failure = "the script was stopped";
        stopped = true;
    }
    if (failure.empty() && watch.stop() != nullptr) {
        halted = true;
        failure = watch.stop()->first;
    }
    watch.take();
    ScriptHost& host = *run->host;
    {
        std::lock_guard<std::mutex> hold(host.mutex);
        request->result = std::move(result);
        request->failure = std::move(failure);
        request->limited = limited;
        request->halted = halted;
        request->done = true;
    }
    host.changed.notify_all();
    if (stopped) throw WorkerStop{};
}

// Serves, in turn, what the other side has asked of `me` in this host, for any of its scripts: all
// of it as `me` waits, and one from the event loop, which is told of each (what a call posted goes
// before the calls asked after it).
void serveAsked(VM& vm, const std::shared_ptr<ScriptHost>& host, Side me, bool all) {
    for (;;) {
        std::shared_ptr<Request> next;
        {
            std::lock_guard<std::mutex> hold(host->mutex);
            if (host->asked[me].empty()) return;
            next = host->asked[me].front();
            host->asked[me].pop_front();
        }
        serve(vm, me, next);
        if (!all) return;
    }
}

// Does what the program has asked of a ScriptVM besides calls: what it compiles and starts; all of
// it as a script waits (`nested`), one from the event loop, as serveAsked.
void doJobs(VM& vm, const std::shared_ptr<ScriptHost>& host, bool nested) {
    for (;;) {
        std::function<void(VM&, bool)> next;
        {
            std::lock_guard<std::mutex> hold(host->mutex);
            if (host->jobs.empty()) return;
            next = std::move(host->jobs.front());
            host->jobs.pop_front();
        }
        next(vm, nested);
        if (!nested) return;
    }
}

// Asks a ScriptVM's thread to do `job`: on its event loop, or as a call of its script's waits for
// the program, whose answer may need this first (2026-12-23: a script compiled in the api a script
// of the same ScriptVM had called waited for that script for ever). False where it is not there.
bool giveJob(const std::shared_ptr<ScriptHost>& host, std::function<void(VM&, bool)> job) {
    std::lock_guard<std::mutex> hold(host->mutex);
    VM* there = host->ended ? nullptr : host->sides[kScript];
    if (there == nullptr) return false;
    host->jobs.push_back(std::move(job));
    there->postNative([host](VM& vm) { doJobs(vm, host, false); });
    host->changed.notify_all();
    return true;
}

// Asks the other side of `me` to do `request`: queued, and its event loop told, should its thread
// be doing nothing. False where that side, or the script, is not there to ask.
bool ask(Side me, const std::shared_ptr<Request>& request) {
    const Side other = me == kProgram ? kScript : kProgram;
    const std::shared_ptr<ScriptHost> host = request->run->host;
    std::lock_guard<std::mutex> hold(host->mutex);
    VM* there = host->sides[other];
    if (there == nullptr || host->ended || request->run->ended) return false;
    host->asked[other].push_back(request);
    there->postNative([host, other](VM& vm) { serveAsked(vm, host, other, false); });
    host->changed.notify_all();
    return true;
}

// Waits, with the VM's lock given up, until `finished` (read under the host's mutex), the host
// ends, or the other side asks something, which is then served here. A script told to stop
// waits no more: the program may be waiting for it to end (2026-12-23: each waited for the other
// for ever, where a script's own task had called the program as it was stopped).
template <class Finished>
void waitServing(VM& vm, const std::shared_ptr<ScriptHost>& host, Side me, Finished finished) {
    for (;;) {
        bool serveNow = false, jobsNow = false;
        const auto stopped = [&] { return me == kScript && vm.stopRequested(); };
        {
            ClockPaused paused(*host, me == kScript);  // the program's time is not the script's
            LockReleased released(vm);
            std::unique_lock<std::mutex> hold(host->mutex);
            host->changed.wait(hold, [&] { return finished() || host->ended || stopped() || !host->asked[me].empty() || (me == kScript && !host->jobs.empty()); });
            if (stopped()) throw WorkerStop{};
            // What the other side asked before its answer came is served first, so that a line a
            // script printed in a call is the program's before the call returns.
            serveNow = !host->asked[me].empty();
            jobsNow = me == kScript && !host->jobs.empty();
            if (!serveNow && !jobsNow && (finished() || host->ended)) return;
        }
        if (serveNow) serveAsked(vm, host, me, true);
        if (jobsNow) doJobs(vm, host, true);
    }
}

// A list of two: [true, the answer] or [false, what went wrong, as text].
Value answerPair(VM& vm, bool ok, Value v) {
    TempRoot keepValue(vm, v);
    ObjList* pair = newList(vm);
    TempRoot keep(vm, Value::object(pair));
    vm.listAdd(pair, Value::boolean(ok));
    vm.listAdd(pair, v);
    return Value::object(pair);
}

// What failed, as a list: [false, what went wrong, as text, whether a limit of the script's
// failed it, whether its host's step hook stopped it].
Value failurePair(VM& vm, const std::string& failure, bool limited, bool halted = false) {
    const Value pair = answerPair(vm, false, vm.str(failure));
    TempRoot keep(vm, pair);
    vm.listAdd(asList(pair), Value::boolean(limited));
    vm.listAdd(asList(pair), Value::boolean(halted));
    return pair;
}

// Why a run is not there to ask, as text.
std::string notThere(const ScriptRun& run, Side me) {
    std::string failure = !run.failure.empty() ? run.failure : run.host->failure;
    return std::string(me == kProgram ? "the script is not running" : "the program is not there to ask") +
           (failure.empty() ? std::string() : ": " + failure);
}

// Asks the other side and waits for the answer, as a pair.
Value request(VM& vm, Side me, const std::shared_ptr<Request>& asked) {
    const std::shared_ptr<ScriptRun>& run = asked->run;
    const std::shared_ptr<ScriptHost> host = run->host;
    if (!ask(me, asked)) {
        std::string failure;
        {
            std::lock_guard<std::mutex> hold(host->mutex);
            failure = notThere(*run, me);
        }
        return answerPair(vm, false, vm.str(failure));
    }
    try {
        waitServing(vm, host, me, [&] { return asked->done; });
    } catch (const WorkerStop&) {
        // A script stopped as it waits asks nothing any more: what is not begun is not done after its end.
        std::lock_guard<std::mutex> hold(host->mutex);
        auto& waiting = host->asked[me == kProgram ? kScript : kProgram];
        waiting.erase(std::remove(waiting.begin(), waiting.end(), asked), waiting.end());
        throw;
    }
    std::string failure;
    bool limited = false, halted = false;
    {
        std::lock_guard<std::mutex> hold(host->mutex);
        failure = asked->done ? asked->failure
                              : "the " + std::string(me == kProgram ? "script" : "program") + " ended before it answered" +
                                    (host->failure.empty() ? std::string() : ": " + host->failure);
        limited = asked->done && asked->limited;
        halted = asked->done && asked->halted;
    }
    if (!failure.empty()) return failurePair(vm, failure, limited, halted);
    // What this side cannot make again (a data class it has not) fails as the call.
    try {
        return answerPair(vm, true, asked->result != nullptr ? read(vm, run, me, *asked->result) : Value::null());
    } catch (WwThrow& thrown) {
        return answerPair(vm, false, vm.str(describe(vm, thrown)));
    }
}

Value Ways::forwardCall(VM& vm, Value handleValue, Request::Kind kind, const std::string& member, int argc, Value* args) {
    const Handle& handle = *resourceOf<Handle>(vm, handleValue, "script handle", "a script's handle");
    std::shared_ptr<ScriptRun> run = handle.run.lock();
    const Side me = handle.owner == kProgram ? kScript : kProgram;
    if (me == kScript) {
        // What a script that has ended (its start failed or was stopped) left waiting in the VM it
        // shares asks the program for something: it ends there, and the VM's other scripts go on
        // (VM::runJob).
        bool over = run == nullptr;
        if (!over) {
            std::lock_guard<std::mutex> hold(run->host->mutex);
            over = run->ended && !run->host->ended;
        }
        if (over) throw vm.scriptStop("the script has ended", -1);
    }
    if (run == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "a handle of a script that has ended");
    auto asked = std::make_shared<Request>();
    asked->kind = kind;
    asked->run = run;
    asked->target = handle.id;
    asked->member = member;
    ObjList* list = newList(vm);
    TempRoot keepList(vm, Value::object(list));
    for (int i = 0; i < argc; i++) vm.listAdd(list, args[i]);
    asked->arguments = write(vm, run, me, Value::object(list));
    const Value answer = request(vm, me, asked);
    // A function value's call answers itself, or throws where the other side threw.
    if (kind == Request::Function) {
        ObjList* pair = asList(answer);
        if (!vm.listGet(pair, 0).truthy()) {
            const bool limited = pair->size() > 2 && vm.listGet(pair, 2).truthy();  // a function of the script's, run past its limit
            const bool halted = pair->size() > 3 && vm.listGet(pair, 3).truthy();   // or stopped by its host's step hook
            throw vm.runtimeError(halted ? Thrown::ScriptStoppedException : limited ? Thrown::ScriptLimitException : Thrown::IllegalStateException,
                                  vm.stringify(vm.listGet(pair, 1)));
        }
        return vm.listGet(pair, 1);
    }
    return answer;
}

// ---- Safe scripts (the scripting plan, part 3) ----
//
// A safe script's VM reaches nothing outside the program: as it is made, every built-in that
// would (files, streams, sockets and processes, native libraries, threads and workers, parallel
// sections, sandboxes and scripts of its own, the system's fonts, standard input, the program's
// arguments, environment and machine) is replaced in that VM by one that throws a
// SecurityException; the program's own VM is not touched. What it prints goes to a function of
// the program's, or nowhere; exit ends it, not the program. It reaches the program only through
// its api.

#define WW_REFUSE(fnName, words) \
    Value fnName(VM& vm, int, Value*) { throw vm.errorOf("SecurityException", std::string("a safe script ") + (words)); }
WW_REFUSE(refuseFiles, "reaches no files: what it needs is given it through its api")
WW_REFUSE(refuseStreams, "reaches no streams, sockets or processes: what it needs is given it through its api")
WW_REFUSE(refuseForeign, "loads no native libraries")
WW_REFUSE(refuseThreads, "starts no threads, workers or parallel sections")
WW_REFUSE(refuseNesting, "makes no sandboxes and runs no scripts of its own")
WW_REFUSE(refuseFonts, "reads no fonts of the system's: Fonts.load(bytes) takes those it is given")
WW_REFUSE(refuseInput, "reads no standard input")
WW_REFUSE(refuseProgram, "sees nothing of the program's arguments, environment or machine")
WW_REFUSE(refuseCompile, "compiles no code as it runs")
WW_REFUSE(refuseBrowse, "opens nothing in the system's browser: what it needs is given it through its api")
#undef WW_REFUSE

// A native that refuses, standing in for `original`: of its name, its arguments' counts and
// names, so that a library compiled against it finds it as it was (the checker compares them).
Value refusing(VM& vm, Value original, NativeFn refusal) {
    const ObjNative* was = static_cast<const ObjNative*>(original.as.obj);
    ObjNative* made = vm.alloc<ObjNative>(was->name, was->minArgs, was->maxArgs, refusal);
    made->params = was->params;
    made->parallelSafe = was->parallelSafe;
    return Value::object(made);
}

// The natives of a built-in object refused, every one or those named in `only`, but those named
// in `keep`.
void refuseIn(VM& vm, const char* global, NativeFn refusal, std::initializer_list<const char*> only = {},
              std::initializer_list<const char*> keep = {}) {
    Value* holder = vm.builtinNamed(global);
    if (holder == nullptr || !holder->isObjType(ObjType::Class)) return;
    ObjClass* cls = asClass(*holder);
    std::vector<ObjString*> names;
    const Table::Entry* entries = cls->statics.entries();
    for (uint32_t i = 0; entries != nullptr && i < cls->statics.capacity(); i++) {
        if (entries[i].key == nullptr || !entries[i].value.isObjType(ObjType::Native)) continue;
        const std::string name = entries[i].key->utf8();
        const bool listed = only.size() == 0 || std::find_if(only.begin(), only.end(), [&](const char* n) { return name == n; }) != only.end();
        const bool kept = std::find_if(keep.begin(), keep.end(), [&](const char* n) { return name == n; }) != keep.end();
        if (listed && !kept) names.push_back(entries[i].key);
    }
    for (ObjString* name : names)
        cls->statics.set(name, refusing(vm, *cls->statics.find(name), refusal));
}

void refuseGlobal(VM& vm, const char* name, NativeFn refusal) {
    if (Value* original = vm.builtinNamed(name); original != nullptr && original->isObjType(ObjType::Native)) vm.defineGlobal(name, refusing(vm, *original, refusal));
}

// Makes a script's VM safe, before anything of the program is in it. `compiles`: its code may
// compile more as it runs (a ScriptVM's with compiles = true: a page's eval), which its compiler
// compiles as safe as the rest, importing only the libraries ww carries.
void makeSafe(VM& vm, bool compiles) {
    refuseIn(vm, "__file", refuseFiles, {}, {"separator"});
    refuseIn(vm, "__io", refuseStreams);
    refuseIn(vm, "__foreign", refuseForeign);
    refuseIn(vm, "__thread", refuseThreads, {"start"});
    refuseIn(vm, "__worker", refuseThreads, {"start"});
    refuseIn(vm, "__parallel", refuseThreads, {"run", "replace", "chunks", "functions", "gather"});
    refuseIn(vm, "__sandbox", refuseNesting, {"make", "enter"});
    refuseIn(vm, "__script", refuseNesting, {"vm", "compile", "start"});  // its own api and handles go on
    refuseIn(vm, "__text", refuseFonts, {"families", "hasFamily", "typefaces", "countIn", "load", "find", "fallback"});
    refuseGlobal(vm, "input", refuseInput);
    if (!compiles) refuseGlobal(vm, "__compileHere", refuseCompile);  // Snippy's exec, eval and compile (part 5.5)
    refuseGlobal(vm, "__browse", refuseBrowse);
    for (const char* name : {"__arguments", "__environment", "__setEnvironment", "__processId", "__hostName"}) refuseGlobal(vm, name, refuseProgram);
}

// Code compiled into the program (Compiler.compile) given an output: what this VM prints, while
// it starts or is called through its Script, each line a call of the program's function, on this
// thread; a line not ended is sent as the stream is flushed. One redirect at a time for each VM,
// the one before kept and put back (one compile's code may call another's).
class HereOut final : public std::streambuf {
public:
    // The function runs with the host it was given under (the sandbox plan, part 2): what the
    // whole VM prints goes to it while it is given, from any code.
    HereOut(VM& vm, Value function) : vm_(vm), function_(function), host_(vm.currentHostShared()) {}

protected:
    int overflow(int c) override {
        if (c == EOF) return 0;
        if (c == '\n') send();
        else line_ += static_cast<char>(c);
        return c;
    }
    std::streamsize xsputn(const char* text, std::streamsize n) override {
        for (std::streamsize i = 0; i < n; i++) overflow(static_cast<unsigned char>(text[i]));
        return n;
    }
    int sync() override {
        if (!line_.empty()) send();
        return 0;
    }

private:
    void send() {
        Value line = vm_.str(line_);
        line_.clear();
        TempRoot keep(vm_, line);
        VM::HostScope in(vm_, host_);
        vm_.call(function_, 1, &line);
    }
    VM& vm_;
    Value function_;  // kept alive by the program's Script, which holds it
    std::shared_ptr<Host> host_;
    std::string line_;
};

struct HereRedirect {
    std::unique_ptr<HereOut> buffer;
    std::unique_ptr<std::ostream> stream;
    std::ostream* before = nullptr;
};
std::mutex hereMutex;
std::unordered_map<const VM*, std::vector<HereRedirect>>& hereRedirects() {
    static std::unordered_map<const VM*, std::vector<HereRedirect>> redirects;
    return redirects;
}

void hereOutput(VM& vm, Value function) {
    std::lock_guard<std::mutex> hold(hereMutex);
    std::vector<HereRedirect>& stack = hereRedirects()[&vm];
    if (function.isNull()) {
        if (stack.empty()) return;
        stack.back().stream->flush();
        vm.output = stack.back().before;
        stack.pop_back();
        return;
    }
    HereRedirect r;
    r.buffer = std::make_unique<HereOut>(vm, function);
    r.stream = std::make_unique<std::ostream>(r.buffer.get());
    r.before = vm.output;
    vm.output->flush();
    vm.output = r.stream.get();
    stack.push_back(std::move(r));
}

// Where a script's print goes when the program gave a function for it: each line a call of that
// function, asked of the program as the script's api calls are, so that it comes in its place
// among them (served at once by a program waiting on the script, else on its event loop); a line
// not ended is sent as the stream is flushed. Written on the script's thread, by its VM.
class LineOut final : public std::streambuf {
public:
    LineOut(VM& vm, std::shared_ptr<ScriptRun> run, int64_t callback) : vm_(vm), run_(std::move(run)), callback_(callback) {}

protected:
    int overflow(int c) override {
        if (c == EOF) return 0;
        if (c == '\n') send();
        else line_ += static_cast<char>(c);
        return c;
    }
    std::streamsize xsputn(const char* text, std::streamsize n) override {
        for (std::streamsize i = 0; i < n; i++) overflow(static_cast<unsigned char>(text[i]));
        return n;
    }
    int sync() override {
        if (!line_.empty()) send();
        return 0;
    }

private:
    void send() {
        std::string text = std::move(line_);
        line_.clear();
        ObjList* list = newList(vm_);
        TempRoot keep(vm_, Value::object(list));
        vm_.listAdd(list, vm_.str(text));
        auto asked = std::make_shared<Request>();
        asked->kind = Request::Function;
        asked->run = run_;
        asked->target = callback_;
        asked->arguments = messageFor(vm_, Value::object(list));
        ask(kScript, asked);  // not waited for: printing goes on
    }
    VM& vm_;
    std::shared_ptr<ScriptRun> run_;  // the host's, standing for its scripts in these calls
    int64_t callback_;
    std::string line_;
};

// A script VM's print: to the program's function for it, or, with none, nowhere for a safe one
// and the program's own output for a trusted one.
void routeOutput(VM& vm, const std::shared_ptr<ScriptHost>& host, bool safe) {
    if (host->output >= 0) {
        auto run = std::make_shared<ScriptRun>();
        run->host = host;
        run->compiled = std::make_shared<CompiledScript>();
        host->outputBuffer = std::make_unique<LineOut>(vm, run, host->output);
        host->outputStream = std::make_unique<std::ostream>(host->outputBuffer.get());
    } else if (safe) {
        host->outputStream = std::make_unique<std::ostream>(nullptr);  // nowhere: a stream with no buffer writes nothing
    } else {
        return;
    }
    vm.output = host->outputStream.get();
    vm.errorOutput = host->outputStream.get();
}

// Program.onExit in a script, of either kind: its host ends it, not the system (the projects' needs
// plan, part 3).
Value refuseExitHooks(VM& vm, int, Value*) {
    throw vm.runtimeError(Thrown::IllegalStateException, "a script adds no exit hooks: the program that runs it ends it, and adds them itself");
}

// A script's VM as its kind of script has it: a safe one's refusing, its print where the program
// says. Neither kind has windows, the screen or the clipboard (Jade's __jade), as a worker has
// none: the program draws; a use of them says so.
void prepare(VM& vm, const std::shared_ptr<ScriptHost>& host, bool safe) {
    if (safe) makeSafe(vm, host->compiles);
    refuseIn(vm, "__exitHooks", refuseExitHooks);
    routeOutput(vm, host, safe);
    // Its limits that are the VM's; steps counted, the same on every machine, with no native code.
    const Limits& limits = host->limits;
    if (limits.memory > 0) vm.limitMemory(static_cast<size_t>(limits.memory));
    if (limits.depth > 0) vm.limitDepth(limits.depth);
    if (limits.steps >= 0) vm.nativeCodeOff();
    if (!vm.hasBuiltin("__jade"))
        vm.absentGlobals["__jade"] = safe ? VM::Absent{Thrown::SecurityException, "a safe script has no windows, screen or clipboard: it draws through what its api gives it"}
                                          : VM::Absent{Thrown::IllegalStateException, "a script has no windows, screen or clipboard, as a worker has none: the program draws"};
    // Nor Frostfang's game controllers (ff alone; plans/frostfang-plan.html, part F0).
    if (!vm.hasBuiltin("__frostfang"))
        vm.absentGlobals["__frostfang"] = safe ? VM::Absent{Thrown::SecurityException, "a safe script reads no game controllers: the program does"}
                                               : VM::Absent{Thrown::IllegalStateException, "a script reads no game controllers, as a worker reads none: the program does"};
}

// The program's function for a script's print, kept from the collector until that VM is stopped, or
// gone (in its handles, under the host).
int64_t keepOutput(VM& vm, Value function, const std::shared_ptr<ScriptHost>& host) {
    if (function.isNull()) return -1;
    const int64_t id = vm.nextScriptHandle++;
    vm.scriptHandles[id] = VM::ScriptHandle{function, host.get(), host.get(), host};
    return id;
}

// ---- Starting a script, on its host's thread ----

// Runs a script's top levels in its host's VM (the library's first, where none has run yet).
// What its top level threw, as text, or nothing. `nested`: as another script of its ScriptVM waits.
std::string runTopLevel(VM& vm, const std::shared_ptr<ScriptRun>& run, bool nested = false) {
    std::weak_ptr<ScriptRun> before;
    {
        std::lock_guard<std::mutex> hold(runsMutex);
        std::weak_ptr<ScriptRun>& now = starting()[&vm];
        before = now;
        now = run;
    }
    std::string failure;
    bool limited = false, halted = false;
    {
        CallLimits limits(vm, *run->host);  // the top level is the first call, and limited as one
        VM::StopWatch watch;
        try {
            Value given = Value::null();
            for (int module : run->compiled->modules) {
                const Value made = nested ? vm.runModuleNested(module) : vm.runModule(module);
                if (module == run->compiled->entry) given = made;
            }
            TempRoot keepGiven(vm, given);
            // A last value that cannot be copied over (an object of no contract, a Snippy module)
            // fails the start of nothing: the script ran; asked for, the value says why it is not there.
            try {
                run->value = write(vm, run, kScript, given);
            } catch (WwThrow& refused) {
                if (refused.limit) throw;
                std::string why = vm.stringify(refused.value);
                const std::string prefix = "IllegalArgumentException: ";
                if (why.rfind(prefix, 0) == 0) why = why.substr(prefix.size());
                run->valueRefused = why.empty() ? std::string("it could not be copied") : why;
            }
        } catch (WwThrow& thrown) {
            halted = watch.stop() != nullptr;
            limited = thrown.limit && !halted;
            failure = halted ? watch.stop()->first : limited ? vm.limitText() : describe(vm, thrown);
        }
        if (failure.empty() && watch.stop() != nullptr) {
            halted = true;
            failure = watch.stop()->first;
        }
        watch.take();
    }
    if (nested) {
        // The one waiting may be starting still, its `api` not read yet.
        std::lock_guard<std::mutex> hold(runsMutex);
        starting()[&vm] = before;
    }
    ScriptHost& host = *run->host;
    {
        std::lock_guard<std::mutex> hold(host.mutex);
        if (failure.empty()) run->ready = true;
        else {
            run->ended = true;
            run->failure = failure;
            run->limited = limited;
            run->halted = halted;
        }
    }
    host.changed.notify_all();
    return failure;
}

// Ends a host as its thread ends: every script in it ended with it.
void hostEnded(ScriptHost& host, const std::string& failure) {
    {
        std::lock_guard<std::mutex> hold(host.mutex);
        host.sides[kScript] = nullptr;
        host.ended = true;
        host.failure = failure;
        host.asked[kScript].clear();
        host.jobs.clear();
    }
    host.changed.notify_all();
}

// Where its scripts printed to, let go of once its VM is taken apart: what sends the lines on holds
// the host, which holds it, so that neither would ever go.
void endOutput(ScriptHost& host) {
    host.outputStream.reset();
    host.outputBuffer.reset();
}

// The thread of a script with a VM of its own, made from its compile's image. `parent` counts
// this thread among its own until the very end: while it does, the program ends its process at
// once rather than taking itself apart under the thread (run.cpp, runProgram).
void ownMain(std::shared_ptr<ScriptHost> host, std::shared_ptr<ScriptRun> run, std::shared_ptr<Host> files, VM* parent) {
    // Kept on the heap: if threads of its own are still running when it ends, the VM is left as
    // it is rather than taken apart under them (as a worker's is).
    VM* vm = new VM(true);
    prepare(*vm, host, run->compiled->safe);
    Program* program = new Program;
    std::shared_ptr<const CompiledScript> compiled = run->compiled;
    vm->host = std::move(files);  // in the sandbox of the code that started it, if any
    std::string failure;
    bool waiting = false;
    try {
        const std::shared_ptr<const std::string> bytes(compiled, &compiled->image);  // (not copied: its bodies are read from them later)
        readProgram(*program, *vm, bytes, true);
        vm->load(*program);
        vm->programImage = [image = std::make_shared<ProgramImage>(*vm, bytes)](int entry) { return image->of(entry); };
        vm->runModule(0);  // the standard library's top level, before the script's: not counted in its limits
        vm->jobStarted();  // it waits for calls until it is stopped
        waiting = true;
        {
            std::lock_guard<std::mutex> hold(host->mutex);
            host->sides[kScript] = vm;
            host->up = true;
        }
        if (runTopLevel(*vm, run).empty()) vm->runEventLoop(true);
    } catch (WwThrow& thrown) {
        failure = describe(*vm, thrown);
    } catch (const WwExit&) {
    } catch (const WorkerStop&) {
    } catch (const std::exception& problem) {
        failure = std::string("the script could not start: ") + problem.what();
    }
    {
        std::lock_guard<std::mutex> hold(host->mutex);
        run->ended = true;
        if (run->failure.empty()) run->failure = failure.empty() && !run->ready ? std::string("the script ended before its top level had run") : failure;
    }
    hostEnded(*host, failure);
    {
        std::lock_guard<std::mutex> hold(runsMutex);
        starting().erase(vm);
    }
    if (waiting) vm->jobFinished();
    if (!vm->threadsAlive()) {
        delete vm;
        delete program;
        endOutput(*host);
    }
    parent->scriptEnded();
}

// The thread of a ScriptVM: a VM with the standard library loaded and a compiler of its own,
// both on this thread, which compiles and runs the scripts the program gives it.
void sharedMain(std::shared_ptr<ScriptHost> host, std::shared_ptr<Host> files, VM* parent) {
    VM* vm = new VM(true);
    prepare(*vm, host, host->safe);
    vm->host = std::move(files);
    std::string failure;
    bool waiting = false;
    {
        parsePreludeAlone(true);  // see compiler.h
        CompilerSession* session = nullptr;
        try {
            session = new CompilerSession(*vm);  // within the try: making it may throw (a compile of the library)
            session->libraryPaths = commandLibraryPaths();
            session->alwaysLimited = host->safe;  // what its scripts compile as they run, too
            // Its scripts' code compiles more as it runs (compileHere) with this compiler, where it may.
            if (host->compiles) vm->liveSession = session;
            vm->load(session->program);
            // The standard library's top level, now: run by the first script's start it was counted
            // in that script's limits (a time limit of 50 ms passed under GC stress), which a
            // script with a VM of its own is not (ownMain).
            vm->runModule(0);
            vm->jobStarted();  // it waits for scripts and calls until it is stopped
            waiting = true;
            {
                std::lock_guard<std::mutex> hold(host->mutex);
                host->sides[kScript] = vm;
                host->session = session;
                host->up = true;
            }
            host->changed.notify_all();
            vm->runEventLoop(true);
        } catch (WwThrow& thrown) {
            failure = describe(*vm, thrown);
        } catch (const WwExit&) {
        } catch (const WorkerStop&) {
        } catch (const std::exception& problem) {
            failure = std::string("the ScriptVM could not start: ") + problem.what();
        }
        {
            std::lock_guard<std::mutex> hold(host->mutex);
            host->session = nullptr;
        }
        // What its compiles kept is written from the session's code, so before the session goes.
        finishKeeping();
        vm->liveSession = nullptr;
        // Its own job (jobStarted above) ended first: counted still, it kept threadsAlive() true,
        // and every ScriptVM stopped kept its session, the library compiled, some 45 MB, until the
        // program ended (a test of 57 pages, each a ScriptVM, reached 9 GB).
        if (waiting) {
            vm->jobFinished();
            waiting = false;
        }
        if (session != nullptr && !vm->threadsAlive()) delete session;
    }
    hostEnded(*host, failure);
    {
        std::lock_guard<std::mutex> hold(runsMutex);
        starting().erase(vm);
    }
    if (!vm->threadsAlive()) {
        delete vm;
        endOutput(*host);
    }
    parent->scriptEnded();
}

std::shared_ptr<ScriptRun> runStarting(VM& vm) {
    std::lock_guard<std::mutex> hold(runsMutex);
    auto found = starting().find(&vm);
    return found == starting().end() ? nullptr : found->second.lock();
}

// A list of the problems, each [file, line, column, message], as script.ww reads them; in the
// order of the text (the checker finds them in its own order).
Value problemList(VM& vm, std::vector<Problem> problems) {
    std::stable_sort(problems.begin(), problems.end(), [](const Problem& a, const Problem& b) {
        return a.file != b.file ? a.file < b.file : a.line != b.line ? a.line < b.line : a.col < b.col;
    });
    ObjList* list = newList(vm);
    TempRoot keep(vm, Value::object(list));
    for (const Problem& p : problems) {
        ObjList* item = newList(vm);
        TempRoot keepItem(vm, Value::object(item));
        vm.listAdd(item, vm.str(p.file));
        vm.listAdd(item, Value::integer(p.line));
        vm.listAdd(item, Value::integer(p.col));
        vm.listAdd(item, vm.str(p.message));
        vm.listAdd(list, Value::object(item));
    }
    return Value::object(list);
}

// What a script's compile is given.
struct CompileArgs {
    std::string source, name, directory, contractName, contractSource, api, gives;
    bool safe = true;
    int language = kLanguageWinterWolf;  // the source's (Script.compile(..., language = Language.snippy))
    // The host's hooks (part 5.4, step 4): files it may import by name, its modules' names, and
    // whether a statement hook is called.
    std::unordered_map<std::string, std::string> sources;
    std::unordered_set<std::string> modules;
    int hook = 0;  // the host's hook: 1 a statement hook (onStatement), 2 a step hook (onStep)
    std::string importRoot;  // a safe one's imports only from under it (and the libraries ww carries)
    // Compiled in a sandbox (the sandbox plan, part 2): its imports only the libraries ww carries
    // and the sources it was given, as the compiler reads the real system's files.
    bool inSandbox = false;
};

// The host's files and modules' names given to a compile (part 5.4, step 4): a map of names
// to source text, and a list of names, read into the compiler's own.
void hostOptions(VM& vm, Value sources, Value modules, std::unordered_map<std::string, std::string>& files,
                 std::unordered_set<std::string>& names) {
    if (sources.isObjType(ObjType::List)) {
        ObjList* pairs = asList(sources);
        for (size_t i = 0; i + 1 < pairs->size(); i += 2)
            files[vm.toStr(vm.listGet(pairs, i), "a source's name")] = vm.toStr(vm.listGet(pairs, i + 1), "a source");
    }
    if (modules.isObjType(ObjType::List))
        for (size_t i = 0; i < asList(modules)->size(); i++) names.insert(vm.toStr(vm.listGet(asList(modules), i), "a module's name"));
}

// Compiles a script into a program of its own, on a thread of its own with a VM of its own (a
// VM keeps things for its thread): its image, or what is wrong with it.
void compileAlone(const CompileArgs& a, std::shared_ptr<CompiledScript>& made, std::vector<Problem>& problems, std::string& broke) {
    std::thread([&] {
        std::lock_guard<std::mutex> one(compiling);
        try {
            // With WW_TIMES set, how long each part of a script's compile took, on standard error.
            using Clock = std::chrono::steady_clock;
            const auto began = Clock::now();
            auto since = [](Clock::time_point from) { return std::chrono::duration<double, std::milli>(Clock::now() - from).count(); };
            parsePreludeAlone(true);  // compiled again and again: see compiler.h
            VM own(true);
            const double vmMade = since(began);
            CompilerSession session(own);
            const double prelude = since(began) - vmMade;
            session.libraryPaths = commandLibraryPaths();
            auto compiled = std::make_shared<CompiledScript>();
            compiled->name = a.name;
            compiled->gives = !a.gives.empty();
            compiled->safe = a.safe;
            session.importsLimited = a.safe || a.inSandbox;
            if (!a.importRoot.empty() && !a.inSandbox) session.importRoots = {a.importRoot};
            session.providedSources = a.sources;
            session.hostModules = a.modules;
            session.statementHook = a.hook == 1;
            session.stepHook = a.hook == 2;
            compiled->language = a.language;
            compiled->entry = session.compileScript(a.source, a.name, a.directory, compiled->names, a.contractSource, a.contractName, a.api, a.gives,
                                                    compiled->modules, &compiled->contractSlots, a.language);
            const double compiledAt = since(began);
            std::ostringstream image;
            writeProgram(session.program, image);
            // What it kept compiled (a library it imports) is written from this session's code, so
            // before the session goes.
            finishKeeping();
            if (std::getenv("WW_TIMES") != nullptr)
                std::fprintf(stderr, "ww: script %s compiled in %.1f ms: a VM %.1f, the standard library %.1f, the script %.1f, its image (%zu bytes) and what was kept %.1f\n",
                             a.name.c_str(), since(began), vmMade, prelude, compiledAt - vmMade - prelude, image.str().size(), since(began) - compiledAt);
            compiled->image = image.str();
            made = std::move(compiled);
        } catch (const CompileError& e) {
            addProblems(e, problems);
        } catch (const std::exception& e) {
            broke = e.what();
        }
    }).join();
}

// A ScriptVM's compile, done on its own thread by its own compiler and loaded there.
struct SharedCompile {
    CompileArgs args;
    std::shared_ptr<CompiledScript> made;
    std::vector<Problem> problems;
    std::string broke;
    bool done = false;
};

void compileShared(VM& vm, const std::shared_ptr<ScriptHost>& host, const std::shared_ptr<SharedCompile>& job) {
    std::shared_ptr<CompiledScript> made;
    std::vector<Problem> problems;
    std::string broke;
    {
        std::lock_guard<std::mutex> one(compiling);
        CompilerSession* session = nullptr;
        {
            std::lock_guard<std::mutex> hold(host->mutex);
            session = host->session;
        }
        try {
            if (session == nullptr) throw std::runtime_error("the ScriptVM has ended");
            const auto began = std::chrono::steady_clock::now();
            const CompileArgs& a = job->args;
            auto compiled = std::make_shared<CompiledScript>();
            compiled->name = a.name;
            compiled->gives = !a.gives.empty();
            compiled->safe = host->safe;  // a ScriptVM's scripts are as it is
            const bool inSandbox = a.inSandbox || (host->programHost != nullptr && host->programHost->isSandbox());
            session->importsLimited = host->safe || inSandbox;
            session->importRoots.clear();
            if (!a.importRoot.empty() && !inSandbox) session->importRoots.push_back(a.importRoot);
            // The host's hooks, this script's alone: a ScriptVM's compiler keeps going.
            session->providedSources = a.sources;
            session->hostModules = a.modules;
            session->statementHook = a.hook == 1;
            session->stepHook = a.hook == 2;
            compiled->language = a.language;
            try {
                compiled->entry = session->compileScript(a.source, a.name, a.directory, compiled->names, a.contractSource, a.contractName, a.api, a.gives,
                                                         compiled->modules, &compiled->contractSlots, a.language);
            } catch (...) {
                session->providedSources.clear();
                session->hostModules.clear();
                session->statementHook = false;
                session->stepHook = false;
                throw;
            }
            session->providedSources.clear();
            session->hostModules.clear();
            session->statementHook = false;
            session->stepHook = false;
            vm.load(session->program);
            if (std::getenv("WW_TIMES") != nullptr)
                std::fprintf(stderr, "ww: script %s compiled in its ScriptVM in %.1f ms\n", a.name.c_str(),
                             std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - began).count());
            made = std::move(compiled);
        } catch (const CompileError& e) {
            addProblems(e, problems);
        } catch (const std::exception& e) {
            broke = e.what();
        }
    }
    {
        std::lock_guard<std::mutex> hold(host->mutex);
        job->made = std::move(made);
        job->problems = std::move(problems);
        job->broke = std::move(broke);
        job->done = true;
    }
    host->changed.notify_all();
}

// Waits for a host's thread to be up, its VM made; false where it ended first.
bool waitUp(VM& vm, const std::shared_ptr<ScriptHost>& host) {
    LockReleased released(vm);
    std::unique_lock<std::mutex> hold(host->mutex);
    host->changed.wait(hold, [&] { return host->up || host->ended; });
    return host->up && !host->ended;
}

// A script's Limits, as script.ww's Limits gives them: [time in nanoseconds, steps, memory in
// bytes, depth], each null for none; or null for none at all.
Limits limitsOf(VM& vm, Value v) {
    Limits limits;
    if (v.isNull()) return limits;
    if (!v.isObjType(ObjType::List) || asList(v)->size() != 4) throw vm.runtimeError(Thrown::IllegalArgumentException, "not a script's limits");
    auto at = [&](size_t i, const char* what) -> int64_t {
        const Value item = vm.listGet(asList(v), i);
        if (item.isNull()) return -1;
        const int64_t n = vm.toInt(item, what);
        if (n < 0) throw vm.runtimeError(Thrown::IllegalArgumentException, std::string("not a script's ") + what);  // Limits checks them
        return n;
    };
    limits.time = std::max<int64_t>(at(0, "time"), 0);
    limits.steps = at(1, "steps");
    limits.memory = std::max<int64_t>(at(2, "memory"), 0);
    const int64_t depth = at(3, "depth");
    limits.depth = depth > 0 ? static_cast<int>(std::min<int64_t>(depth, ObjFiber::kMaxFrames)) : 0;
    return limits;
}

}  // namespace

// The compiler's view of a program read from a bytecode file or built, made again for its first
// Compiler.compile from the sources it carries (Program::compiledFrom, kept by `ww build`): it
// is compiled again as it was, and must come out as the program running, global for global and
// module for module, so that the code compiled into it finds the program's own classes and
// objects. The VM then runs that program, the same code, and keeps the session.
static CompilerSession* compileProgramAgain(VM& vm) {
    const Program* running = vm.currentProgram();
    if (running == nullptr || running->compiledFrom.empty() || running->compiledMain.empty())
        throw vm.runtimeError(Thrown::IllegalStateException,
                              "Compiler.compile: this program does not carry the sources it was compiled from (bytecode "
                              "made by `ww build` carries them where the program names Compiler)");
    if (!vm.compileAgainFailed.empty()) throw vm.runtimeError(Thrown::IllegalStateException, vm.compileAgainFailed);
    // A part of ww itself missing is no error of the program's to catch and go on from, its output wrong: it ends the program.
    const auto wwIncomplete = [] {
        const std::string why = translatorFailure();
        if (why.empty()) return;
        std::cout.flush();
        reportFatal("ww: this program compiles code as it runs, and cannot: " + why + "\n");
        throw WwExit{kExitCompileError};
    };
    std::shared_ptr<CompilerSession> session;
    try {
        session = std::make_shared<CompilerSession>(vm);
        session->compileAgain(*running, wwIncomplete);
    } catch (const CompileError& e) {
        vm.compileAgainFailed = "Compiler.compile: the program could not be compiled again from the sources it carries: " + e.format();
        throw vm.runtimeError(Thrown::IllegalStateException, vm.compileAgainFailed);
    }
    const Program& again = session->program;
    if (again.globalNames != running->globalNames || again.modules.size() != running->modules.size()) {
        vm.compileAgainFailed = "Compiler.compile: the program compiled again from the sources it carries is not the one running "
                                "(was it built by another version of ww?)";
        throw vm.runtimeError(Thrown::IllegalStateException, vm.compileAgainFailed);
    }
    vm.ownedSession = session;
    vm.liveSession = session.get();
    return session.get();
}

void registerScriptsHere(VM& vm) {
    ObjClass* script = vm.alloc<ObjClass>(vm.intern("script"));
    auto def = [&](const char* name, int minArgs, int maxArgs, NativeFn fn) {
        script->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(std::string("script.") + name, minArgs, maxArgs, fn)));
    };

    // vm(safe, output, limits): a ScriptVM, its thread started and its VM made (safe or trusted, as
    // one), the standard library loaded; `output` the program's function for what its scripts
    // print, if any; `limits` its scripts' (limitsOf), each call's and the VM's.
    def("vm", 4, 4, [](VM& vm, int, Value* args) -> Value {
        auto host = std::make_shared<ScriptHost>();
        host->shared = true;
        host->safe = args[0].truthy();
        host->compiles = args[3].truthy();
        host->limits = limitsOf(vm, args[2]);
        forgetEnded(vm);
        host->output = keepOutput(vm, args[1], host);
        host->sides[kProgram] = &vm;
        host->programHost = vm.currentHostShared();
        vm.scriptStarted();
        std::thread(sharedMain, host, vm.currentHostShared(), &vm).detach();
        if (!waitUp(vm, host)) {
            std::string failure;
            {
                std::lock_guard<std::mutex> hold(host->mutex);
                failure = host->failure;
            }
            throw vm.runtimeError(Thrown::IllegalStateException, "a ScriptVM could not start" + (failure.empty() ? std::string() : ": " + failure));
        }
        auto* kept = new std::shared_ptr<HostKeeper>(std::make_shared<HostKeeper>(host));
        return Value::object(vm.alloc<ObjResource>("script vm", reinterpret_cast<int64_t>(kept), &releaseHost));
    });

    // compile(vm, source, name, directory, contractName, contractSource, api, gives, safe,
    // importRoot): the script compiled (in the ScriptVM `vm`, which says whether it is safe, or,
    // where it is null, as a program of its own, safe as `safe` says), or a list of what is wrong
    // with it. A safe one imports only from under `importRoot` and the libraries ww carries. This
    // thread lets the program's other threads go on meanwhile.
    def("compile", 14, 14, [](VM& vm, int, Value* args) -> Value {
        CompileArgs a{vm.toStr(args[1], "the script's source"), vm.toStr(args[2], "the script's name"), vm.toStr(args[3], "the script's folder"),
                      vm.toStr(args[4], "the contract's name"), vm.toStr(args[5], "the contract"), vm.toStr(args[6], "the api's interface"),
                      vm.toStr(args[7], "the interface it gives"), args[8].truthy(), languageOf(vm, args[10])};
        a.importRoot = args[9].isNull() ? std::string() : vm.toStr(args[9], "the folder of its imports");
        a.inSandbox = vm.currentHost().isSandbox();
        hostOptions(vm, args[11], args[12], a.sources, a.modules);
        a.hook = args[13].isInt() ? static_cast<int>(args[13].as.i) : args[13].truthy() ? 1 : 0;
        std::shared_ptr<CompiledScript> made;
        std::vector<Problem> problems;
        std::string broke;
        if (args[0].isNull()) {
            LockReleased released(vm);
            compileAlone(a, made, problems, broke);
        } else {
            std::shared_ptr<HostKeeper> keeper = keeperOf(vm, args[0]);
            std::shared_ptr<ScriptHost> host = keeper->host;
            auto job = std::make_shared<SharedCompile>();
            job->args = std::move(a);
            if (!giveJob(host, [host, job](VM& own, bool) { compileShared(own, host, job); }))
                throw vm.runtimeError(Thrown::IllegalStateException, "the ScriptVM has been stopped");
            // Waiting, what its scripts ask of the program is served: a task of one that calls the
            // program as the compile waits its turn would wait for the program as the program waited
            // for it.
            waitServing(vm, host, kProgram, [&] { return job->done; });
            {
                std::lock_guard<std::mutex> hold(host->mutex);
                if (!job->done) broke = "the ScriptVM ended" + (host->failure.empty() ? std::string() : ": " + host->failure);
            }
            made = job->made;
            if (made != nullptr) made->in = keeper;
            problems = job->problems;
            if (broke.empty()) broke = job->broke;
        }
        if (!broke.empty()) throw vm.runtimeError(Thrown::IllegalStateException, "the script could not be compiled: " + broke);
        if (made == nullptr) return problemList(vm, problems);
        // Its image counted as the heap's, so that one dropped is collected in time (foreign memory's is so).
        vm.account(made->image.size());
        auto* kept = new std::shared_ptr<const CompiledScript>(std::move(made));
        return Value::object(vm.alloc<ObjResource>("script", reinterpret_cast<int64_t>(kept), &releaseCompiled));
    });

    // The names a compiled script declares at its top level, sorted (not those the contract
    // brings, nor what the compiler adds).
    def("names", 1, 1, [](VM& vm, int, Value* args) -> Value {
        const auto& compiled = *compiledOf(vm, args[0]);
        std::vector<std::string> names;
        const char* prefix = compiled.language == kLanguageSnippy ? "__py_" : "__js_";
        for (const auto& [name, slot] : compiled.names)
            if (compiled.language != kLanguageWinterWolf ? name.rfind(prefix, 0) == 0 : name.rfind("__", 0) != 0 && name != "api")
                names.push_back(compiled.language != kLanguageWinterWolf ? name.substr(5) : name);
        std::sort(names.begin(), names.end());
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (const std::string& name : names) vm.listAdd(list, vm.str(name));
        return Value::object(list);
    });

    // start(script, api, output, limits): the script running, its top level run; or, where that
    // failed, [false, what it threw as text, whether a limit failed it]. `api` is what the
    // script's `api` stands for, if anything. A script of its own gets a VM of its own (with
    // `output` the program's function for what it prints, and `limits` what it may take, if
    // any); one compiled in a ScriptVM starts there, once, with the ScriptVM's.
    def("start", 6, 6, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<const CompiledScript> compiled = compiledOf(vm, args[0]);
        auto run = std::make_shared<ScriptRun>();
        run->compiled = compiled;
        // Made first: what its top level hands the program while it starts keeps it going too.
        auto keeping = std::make_shared<RunHold>();
        keeping->run = run;
        run->hold = keeping;
        std::shared_ptr<ScriptHost> host;
        if (compiled->image.empty()) {
            if (!args[3].isNull())
                throw vm.runtimeError(Thrown::IllegalArgumentException, compiled->name + " runs in a ScriptVM, whose limits are its scripts': give them to ScriptVM(limits = ...)");
            host = compiled->in->host;
            {
                std::lock_guard<std::mutex> hold(host->mutex);
                if (compiled->started) throw vm.runtimeError(Thrown::IllegalStateException, compiled->name + " has been started in its ScriptVM already: compile it again for another");
                compiled->started = true;
            }
            run->host = host;
            if (!args[1].isNull()) run->api = write(vm, run, kProgram, args[1]);
            if (!args[4].isNull()) run->modules = write(vm, run, kProgram, args[4]);
            if (!args[5].isNull()) run->hook = write(vm, run, kProgram, args[5]);
            if (!giveJob(host, [run](VM& own, bool nested) { runTopLevel(own, run, nested); }))
                throw vm.runtimeError(Thrown::IllegalStateException, "the ScriptVM has been stopped");
        } else {
            host = std::make_shared<ScriptHost>();
            host->limits = limitsOf(vm, args[3]);
            host->sides[kProgram] = &vm;
            host->programHost = vm.currentHostShared();
            forgetEnded(vm);
            host->output = keepOutput(vm, args[2], host);
            run->host = host;
            if (!args[1].isNull()) run->api = write(vm, run, kProgram, args[1]);
            if (!args[4].isNull()) run->modules = write(vm, run, kProgram, args[4]);
            if (!args[5].isNull()) run->hook = write(vm, run, kProgram, args[5]);
            vm.scriptStarted();
            std::thread(ownMain, host, run, vm.currentHostShared(), &vm).detach();
        }
        // Its top level may call the program's api: served here while this waits.
        waitServing(vm, host, kProgram, [&] { return run->ready || run->ended; });
        std::string failure;
        bool limited = false, halted = false;
        {
            std::lock_guard<std::mutex> hold(host->mutex);
            if (!run->ready) failure = !run->failure.empty() ? run->failure : host->failure.empty() ? "the script ended before its top level had run" : host->failure;
            limited = run->limited;
            halted = run->halted;
        }
        if (!failure.empty()) {
            forgetHandles(vm, run.get());
            return failurePair(vm, failure, limited, halted);
        }
        auto* kept = new RunningResource{run, keeping};
        return Value::object(vm.alloc<ObjResource>("running script", reinterpret_cast<int64_t>(kept), &releaseRun));
    });

    // call(running, name, arguments): [true, what the function gave] or [false, what it threw,
    // as text].
    def("call", 3, 3, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<ScriptRun> run = runOf(vm, args[0]);
        auto asked = std::make_shared<Request>();
        asked->kind = Request::TopLevel;
        asked->run = run;
        asked->member = vm.toStr(args[1], "the function's name");
        asked->arguments = write(vm, run, kProgram, args[2]);
        return request(vm, kProgram, asked);
    });

    // value(running): what the script's top level's last expression gave, copied over (null where
    // it ended with none).
    def("value", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<ScriptRun> run = runOf(vm, args[0]);
        if (!run->valueRefused.empty())
            throw vm.runtimeError(Thrown::IllegalArgumentException, run->compiled->name + "'s last value is not here: " + run->valueRefused);
        return run->value == nullptr ? Value::null() : read(vm, run, kProgram, *run->value);
    });

    // gives(running): [true, the script's object of the interface it gives] or [false, why not].
    def("gives", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<ScriptRun> run = runOf(vm, args[0]);
        if (!run->compiled->gives) return answerPair(vm, false, vm.str("the script was compiled with no gives = ...: it gives no object"));
        auto asked = std::make_shared<Request>();
        asked->kind = Request::Gives;
        asked->run = run;
        return request(vm, kProgram, asked);
    });

    // forward(handle, kind, member, arguments): a call of an object of the other side's, from its
    // proxy here (kind 1 a method, 2 a property): [true, the answer] or [false, what went wrong].
    def("forward", 4, 4, [](VM& vm, int, Value* args) -> Value {
        const Request::Kind kind = vm.toInt(args[1], "kind") == 2 ? Request::Property : Request::Method;
        std::vector<Value> given;
        if (args[3].isObjType(ObjType::List))
            for (size_t i = 0; i < asList(args[3])->size(); i++) given.push_back(vm.listGet(asList(args[3]), i));
        TempVector keep(vm, given);
        return Ways::forwardCall(vm, args[0], kind, vm.toStr(args[2], "the member's name"), static_cast<int>(given.size()), given.data());
    });

    // property(handle, member): forward's kind 2 alone, a val of the other side's object read
    // there by its getter, which only reads (D195): what a proxy's getter calls.
    def("property", 2, 2, [](VM& vm, int, Value* args) -> Value {
        return Ways::forwardCall(vm, args[0], Request::Property, vm.toStr(args[1], "the member's name"), 0, nullptr);
    });

    // In a script, as its top level runs: the object its `api` stands for, the program's own.
    def("api", 0, 0, [](VM& vm, int, Value*) -> Value {
        std::shared_ptr<ScriptRun> run = runStarting(vm);
        if (run == nullptr || run->api == nullptr) throw vm.runtimeError(Thrown::IllegalStateException, "this script was started with no api object");
        return read(vm, run, kScript, *run->api);
    });

    // modules() and hook(), in a script: what its host gave it at start, read as its top level runs
    // (its hooks unit): the modules by name, the hook; null for none.
    def("modules", 0, 0, [](VM& vm, int, Value*) -> Value {
        std::shared_ptr<ScriptRun> run = runStarting(vm);
        if (run == nullptr || run->modules == nullptr) return Value::null();
        return read(vm, run, kScript, *run->modules);
    });
    def("hook", 0, 0, [](VM& vm, int, Value*) -> Value {
        std::shared_ptr<ScriptRun> run = runStarting(vm);
        if (run == nullptr || run->hook == nullptr) return Value::null();
        return read(vm, run, kScript, *run->hook);
    });

    // Stops a script, whatever it is doing, and waits until it has ended. In a ScriptVM, the
    // script alone ends (no more calls, its handles let go), the VM going on for the others.
    def("stop", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<ScriptRun> run = runOf(vm, args[0]);
        std::shared_ptr<ScriptHost> host = run->host;
        if (host->shared) {
            VM* there = nullptr;
            {
                std::lock_guard<std::mutex> hold(host->mutex);
                run->ended = true;
                if (!host->ended) there = host->sides[kScript];
                if (there != nullptr) there->postNative([run](VM& own) { forgetHandles(own, run.get()); });
            }
            host->changed.notify_all();
        } else {
            stopHost(*host);
            {
                LockReleased released(vm);
                std::unique_lock<std::mutex> hold(host->mutex);
                host->changed.wait(hold, [&] { return host->ended; });
            }
            forgetStopped(vm, host);
        }
        forgetHandles(vm, run.get());
        return Value::null();
    });

    def("isRunning", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<ScriptRun> run = runOf(vm, args[0]);
        std::lock_guard<std::mutex> hold(run->host->mutex);
        return Value::boolean(!run->ended && !run->host->ended);
    });

    // A ScriptVM stopped, every script in it with it, waited for.
    def("stopVm", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<ScriptHost> host = hostOf(vm, args[0]);
        stopHost(*host);
        {
            LockReleased released(vm);
            std::unique_lock<std::mutex> hold(host->mutex);
            host->changed.wait(hold, [&] { return host->ended; });
        }
        forgetStopped(vm, host);
        return Value::null();
    });

    def("vmIsRunning", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<ScriptHost> host = hostOf(vm, args[0]);
        std::lock_guard<std::mutex> hold(host->mutex);
        return Value::boolean(!host->ended);
    });

    // Compiler.compile's (the Snippy plan, part 5.4): code compiled into this program, in this VM,
    // with names of its own (CompilerSession::compileHere). __compileHere(source, name, directory,
    // snippy, contract, api, gives, sources, modules, hooked, mode): [its own module, the names it
    // declares, their global slots, the modules to run in order], `mode` for code a Snippy program
    // compiles (exec, eval, compile: "exec", "eval" or "single"; part 5.5), else null;
    // __runHere(modules, own): each run, what its own module's last expression gave;
    // __globalHere(slot): a global's value (its __scriptGives); __callHere(slot,
    // arguments): the function in that global called; __hereOutput(function or null): what this VM
    // prints sent to the function, each line a call, until __hereOutput(null) puts it back.
    vm.defineGlobal("__compileHere", Value::object(vm.alloc<ObjNative>("__compileHere", 11, 11, [](VM& vm, int, Value* args) -> Value {
        const std::string source = vm.toStr(args[0], "the source");
        const std::string name = vm.toStr(args[1], "its name");
        std::string directory = vm.toStr(args[2], "its folder");
        const int language = languageOf(vm, args[3]);
        const std::string contract = vm.toStr(args[4], "its contract");
        const std::string api = vm.toStr(args[5], "the api's interface");
        const std::string gives = vm.toStr(args[6], "the interface it gives");
        auto* session = static_cast<CompilerSession*>(vm.liveSession);
        if (session == nullptr) session = compileProgramAgain(vm);
        // By default the folder of the program's own file, which its imports are looked for from.
        if (directory.empty()) directory = std::filesystem::path(session->mainFile()).parent_path().string();
        if (directory.empty()) directory = ".";
        int module = -1;
        std::unordered_map<std::string, int> declared;
        std::vector<int> modules;
        hostOptions(vm, args[7], args[8], session->providedSources, session->hostModules);
        const int hookKind = args[9].isInt() ? static_cast<int>(args[9].as.i) : args[9].truthy() ? 1 : 0;
        session->statementHook = hookKind == 1;
        session->stepHook = hookKind == 2;
        session->snippyCodeMode = args[10].isNull() ? std::string() : vm.toStr(args[10], "the Snippy code's mode");
        // Compiled in a sandbox (the sandbox plan, part 2): its imports only the libraries ww
        // carries and the sources it was given, as the compiler reads the real system's files.
        const bool wasLimited = session->importsLimited;
        const std::vector<std::string> wasRoots = session->importRoots;
        if (vm.currentHost().isSandbox() || session->alwaysLimited) {
            session->importsLimited = true;
            session->importRoots.clear();
        }
        auto forget = [&] {
            session->providedSources.clear();
            session->hostModules.clear();
            session->statementHook = false;
            session->stepHook = false;
            session->snippyCodeMode.clear();
            session->importsLimited = wasLimited;
            session->importRoots = wasRoots;
        };
        // The cache's writer may still be writing the program out (keepProgram, which takes it not
        // to change): what this compiles goes into that program, so the writer is waited for
        // first (2026-12-10: Lykos's evals, compiled one after another, crashed ww in writeProgram).
        waitForKeeping();
        try {
            module = session->compileHere(source, name, directory, declared, contract, api, gives, modules, language);
        } catch (const CompileError& e) {
            forget();
            // (A Snippy SyntaxError's end after the message: "\x01endLine\x01endCol".)
            std::string said = e.format();
            if (e.hasEnd) said += "\x01" + std::to_string(e.endLine) + "\x01" + std::to_string(e.endCol);
            throw vm.runtimeError(Thrown::IllegalArgumentException, said);
        } catch (...) {
            forget();
            throw;
        }
        forget();
        vm.load(session->program);
        std::vector<std::pair<std::string, int>> sorted(declared.begin(), declared.end());
        std::sort(sorted.begin(), sorted.end());
        ObjList* names = newList(vm);
        TempRoot keepNames(vm, Value::object(names));
        ObjList* slots = newList(vm);
        TempRoot keepSlots(vm, Value::object(slots));
        for (const auto& [n, slot] : sorted) {
            vm.listAdd(names, vm.str(n));
            vm.listAdd(slots, Value::integer(slot));
        }
        ObjList* order = newList(vm);
        TempRoot keepOrder(vm, Value::object(order));
        for (int m : modules) vm.listAdd(order, Value::integer(m));
        ObjList* made = newList(vm);
        TempRoot keepMade(vm, Value::object(made));
        vm.listAdd(made, Value::integer(module));
        vm.listAdd(made, Value::object(names));
        vm.listAdd(made, Value::object(slots));
        vm.listAdd(made, Value::object(order));
        return Value::object(made);
    })));
    vm.defineGlobal("__runHere", Value::object(vm.alloc<ObjNative>("__runHere", 2, 2, [](VM& vm, int, Value* args) -> Value {
        if (!args[0].isObjType(ObjType::List)) throw vm.runtimeError(Thrown::IllegalArgumentException, "not the modules");
        const int own = static_cast<int>(vm.toInt(args[1], "its own module"));
        Value given = Value::null();
        ObjList* order = asList(args[0]);
        for (size_t i = 0; i < order->size(); i++) {
            const int module = static_cast<int>(vm.toInt(vm.listGet(order, i), "a module"));
            const Value made = stoppedHere(vm, [&] { return vm.runModuleNested(module); });
            if (module == own) given = made;
        }
        return given;
    })));
    vm.defineGlobal("__globalHere", Value::object(vm.alloc<ObjNative>("__globalHere", 1, 1, [](VM& vm, int, Value* args) -> Value {
        return vm.globalAt(static_cast<int>(vm.toInt(args[0], "the global's slot")));
    })));
    vm.defineGlobal("__callHere", Value::object(vm.alloc<ObjNative>("__callHere", 2, 2, [](VM& vm, int, Value* args) -> Value {
        const Value function = vm.globalAt(static_cast<int>(vm.toInt(args[0], "the function's slot")));
        TempRoot keepFunction(vm, function);
        std::vector<Value> given;
        if (args[1].isObjType(ObjType::List))
            for (size_t i = 0; i < asList(args[1])->size(); i++) given.push_back(vm.listGet(asList(args[1]), i));
        TempVector keepGiven(vm, given);
        return stoppedHere(vm, [&] { return vm.call(function, static_cast<int>(given.size()), given.data()); });
    })));
    vm.defineGlobal("__hereOutput", Value::object(vm.alloc<ObjNative>("__hereOutput", 1, 1, [](VM& vm, int, Value* args) -> Value {
        hereOutput(vm, args[0]);
        return Value::null();
    })));

    vm.defineGlobal("__script", Value::object(script));
}

}  // namespace ww
