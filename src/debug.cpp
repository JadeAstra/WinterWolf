// The debugger's side in the program debugged (Frostfang part E1): see debug.h.
//
// Each instruction of a program run under `ww debug` goes by VM::debugStep, which compares the
// instruction's marks (FunctionProto::debugMarks, made here) with what is wanted now (`want`);
// only where they meet does it call at(), which decides whether the thread stops. A thread stops
// in at() itself, at an instruction's start, its frames and stack as they are: it waits there for
// what the adapter asks, and answers it on its own thread, which may run the program's code (a
// toString) to show a value, then goes on when told to. The adapter's lines are read by a thread
// of their own, which hands a stopped thread what is for it.

#include "debug.h"

#include "builtins.h"
#include "bytecode.h"
#include "vm.h"

#include <algorithm>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <set>
#include <thread>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <afunix.h>
#else
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

namespace ww {

// What the debugger reads of the VM: a stopped thread's frames, and values through the VM's own
// ways (a field, an item, a value as text), on that thread.
struct DebugAccess {
    static int frameCount(const VM& vm) { return vm.frameCount_; }
    static const Value* top(const VM& vm) { return vm.sp_; }
    static CallFrame* frame(VM& vm, int i) { return &vm.frames_[i]; }
    // The function of each call under way on this thread, those that resumed the generator or task
    // it is in too, innermost first.
    template <typename F>
    static void eachFunction(const VM& vm, F&& f) {
        for (int i = vm.frameCount_ - 1; i >= 0; i--) f(vm.frames_[i].closure->proto);
        for (const Context* c = vm.context_->parent; c != nullptr; c = c->parent)
            for (int i = c->frameCount - 1; i >= 0; i--) f(c->frames[i].closure->proto);
    }
    static std::string repr(VM& vm, Value v) { return vm.repr(v); }
    static std::string typeName(const VM& vm, Value v) { return vm.typeName(v); }
    static Value property(VM& vm, Value v, const std::string& name) { return vm.getProperty(v, vm.intern(name)); }
    static Value index(VM& vm, Value v, int64_t i) { return vm.getIndex(v, Value::integer(i)); }
    // While a thread is stopped nothing is collected, as inside a key's == (VM::keyCalls_): what a
    // toString it runs makes would otherwise be collected with the registers above the stack's top,
    // which the program's code still holds where it stopped, not marked. No thread is switched to
    // either.
    static void holdCollections(VM& vm, bool on) { vm.keyCalls_ += on ? 1 : -1; }
    static Value global(const VM& vm, int slot) {
        return slot >= 0 && static_cast<size_t>(slot) < vm.globals_.size() ? vm.globals_[static_cast<size_t>(slot)] : Value::undefined();
    }
};

namespace debug {

std::atomic<uint8_t> want{kBreakpoint};
std::atomic<uint32_t> version{1};

namespace {

// ---- JSON, as little of it as the lines each way need ----

void quote(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char hex[8];
                    std::snprintf(hex, sizeof hex, "\\u%04x", c);
                    out += hex;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += '"';
}

// A value of a line read: a string, a number, true, false, null, or a list of numbers; an object
// only at the top, its fields by name.
struct Field {
    std::string text;
    double number = 0;
    bool isNumber = false;
    std::vector<double> numbers;
};
using Line = std::map<std::string, Field>;

void skipSpace(const std::string& s, size_t& i) {
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) i++;
}
bool readString(const std::string& s, size_t& i, std::string& out) {
    if (i >= s.size() || s[i] != '"') return false;
    i++;
    while (i < s.size() && s[i] != '"') {
        char c = s[i++];
        if (c != '\\') {
            out += c;
            continue;
        }
        if (i >= s.size()) return false;
        c = s[i++];
        switch (c) {
            case 'n': out += '\n'; break;
            case 'r': out += '\r'; break;
            case 't': out += '\t'; break;
            case 'b': out += '\b'; break;
            case 'f': out += '\f'; break;
            case 'u': {
                if (i + 4 > s.size()) return false;
                unsigned code = static_cast<unsigned>(std::strtoul(s.substr(i, 4).c_str(), nullptr, 16));
                i += 4;
                if (code >= 0xD800 && code < 0xDC00 && i + 6 <= s.size() && s[i] == '\\' && s[i + 1] == 'u') {
                    const unsigned low = static_cast<unsigned>(std::strtoul(s.substr(i + 2, 4).c_str(), nullptr, 16));
                    if (low >= 0xDC00 && low < 0xE000) {
                        code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
                        i += 6;
                    }
                }
                if (code < 0x80) {
                    out += static_cast<char>(code);
                } else if (code < 0x800) {
                    out += static_cast<char>(0xC0 | (code >> 6));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                } else if (code < 0x10000) {
                    out += static_cast<char>(0xE0 | (code >> 12));
                    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                } else {
                    out += static_cast<char>(0xF0 | (code >> 18));
                    out += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
                    out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                    out += static_cast<char>(0x80 | (code & 0x3F));
                }
                break;
            }
            default: out += c;
        }
    }
    if (i >= s.size()) return false;
    i++;
    return true;
}
bool readField(const std::string& s, size_t& i, Field& out) {
    skipSpace(s, i);
    if (i >= s.size()) return false;
    if (s[i] == '"') return readString(s, i, out.text);
    if (s[i] == '[') {
        i++;
        for (;;) {
            skipSpace(s, i);
            if (i < s.size() && s[i] == ']') {
                i++;
                return true;
            }
            char* end = nullptr;
            const double d = std::strtod(s.c_str() + i, &end);
            if (end == s.c_str() + i) return false;
            out.numbers.push_back(d);
            i = static_cast<size_t>(end - s.c_str());
            skipSpace(s, i);
            if (i < s.size() && s[i] == ',') i++;
        }
    }
    for (const char* word : {"true", "false", "null"}) {
        if (s.compare(i, std::strlen(word), word) == 0) {
            out.text = word;
            i += std::strlen(word);
            return true;
        }
    }
    char* end = nullptr;
    out.number = std::strtod(s.c_str() + i, &end);
    if (end == s.c_str() + i) return false;
    out.isNumber = true;
    i = static_cast<size_t>(end - s.c_str());
    return true;
}
bool readLine(const std::string& s, Line& out) {
    size_t i = 0;
    skipSpace(s, i);
    if (i >= s.size() || s[i] != '{') return false;
    i++;
    for (;;) {
        skipSpace(s, i);
        if (i < s.size() && s[i] == '}') return true;
        std::string name;
        if (!readString(s, i, name)) return false;
        skipSpace(s, i);
        if (i >= s.size() || s[i] != ':') return false;
        i++;
        if (!readField(s, i, out[name])) return false;
        skipSpace(s, i);
        if (i < s.size() && s[i] == ',') i++;
    }
}
int64_t numberOf(const Line& line, const char* name, int64_t otherwise = -1) {
    auto it = line.find(name);
    return it == line.end() || !it->second.isNumber ? otherwise : static_cast<int64_t>(it->second.number);
}
std::string textOf(const Line& line, const char* name) {
    auto it = line.find(name);
    return it == line.end() ? std::string() : it->second.text;
}

// ---- The adapter's socket ----

#ifdef _WIN32
using Socket = SOCKET;
const Socket kNoSocket = INVALID_SOCKET;
void closeSocket(Socket s) { closesocket(s); }
#else
using Socket = int;
const Socket kNoSocket = -1;
void closeSocket(Socket s) { ::close(s); }
#endif

// Where a source is, as breakpoints and functions are compared: on Windows, '\' as '/' and no
// capitals, as its paths are.
std::string sourceKey(std::string path) {
#ifdef _WIN32
    for (char& c : path) {
        if (c == '\\') c = '/';
        else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
#endif
    return path;
}

struct Step {
    enum Kind { None, In, Over, Out } kind = None;
    std::thread::id thread;
    int depth = 0;
    const FunctionProto* proto = nullptr;
    int line = 0;
    size_t at = 0;  // the instruction it was at (run code): one at or before it again is the line come to again, round a loop
};

struct State {
    std::mutex mutex;  // everything below
    std::condition_variable changed;
    Socket socket = kNoSocket;
    std::mutex writing;
    bool started = false;
    bool connected = false;
    // The breakpoints, by source (sourceKey), each a line of it.
    std::map<std::string, std::set<int>> breakpoints;
    // A pause asked for: the next instruction of any thread stops.
    bool pause = false;
    // A step under way, on one thread.
    Step step;
    // Where a thread went on from: it does not stop there again (a breakpoint of the same line,
    // met again by the line's other instructions) until a line of another starts.
    Step from;
    bool fromOn = false;
    // The thread stopped, if any, and what was asked of it, waiting.
    bool stopped = false;
    std::thread::id stoppedThread;
    std::deque<Line> asked;
    // Each thread's number, as the adapter has them: the first (the main thread) 1.
    std::unordered_map<std::thread::id, int> threadNumbers;
};
State& state() {
    static State* s = new State();  // never freed: other threads may still look as the process ends
    return *s;
}

int threadNumber(State& s, std::thread::id id) {
    auto it = s.threadNumbers.find(id);
    if (it != s.threadNumbers.end()) return it->second;
    const int n = static_cast<int>(s.threadNumbers.size()) + 1;
    s.threadNumbers[id] = n;
    return n;
}

void send(const std::string& line) {
    State& s = state();
    std::lock_guard<std::mutex> hold(s.writing);
    if (s.socket == kNoSocket) return;
    const std::string out = line + "\n";
    size_t done = 0;
    while (done < out.size()) {
        const int n = ::send(s.socket, out.data() + done, static_cast<int>(out.size() - done), 0);
        if (n <= 0) return;
        done += static_cast<size_t>(n);
    }
}
void answer(int64_t id, const std::string& body) {
    send("{\"id\":" + std::to_string(id) + (body.empty() ? "" : "," + body) + "}");
}
void refuse(int64_t id, const std::string& why) {
    std::string body = "\"error\":";
    quote(body, why);
    answer(id, body);
}

// The breakpoints of a function's source: by its whole path; or, for a source named by its file's
// name alone (a library's, put back from what was kept), of the one file of that name that has any.
const std::set<int>* breakpointsOf(State& s, const std::string& source) {
    const std::string key = sourceKey(source);
    if (auto it = s.breakpoints.find(key); it != s.breakpoints.end()) return &it->second;
    if (key.find('/') != std::string::npos || key.empty() || key[0] == '<') return nullptr;
    const std::set<int>* found = nullptr;
    for (const auto& [path, lines] : s.breakpoints) {
        if (path.size() > key.size() && path.compare(path.size() - key.size(), key.size(), key) == 0 && path[path.size() - key.size() - 1] == '/') {
            if (found != nullptr) return nullptr;  // two of that name: neither
            found = &lines;
        }
    }
    return found;
}

// A pause asked for (State::pause), as at() reads it without the lock.
std::atomic<bool> pausing{false};
// A thread stopped (State::stopped), as at() reads it without the lock: any other that runs an
// instruction meanwhile (in a parallel section, or a worker's) waits there.
std::atomic<bool> holding{false};
// On the thread a step is under way on, how many frames it had as it went on (-1 none): fewer, and
// it has returned from the function the step began in.
thread_local int stepFrames = -1;

// What is wanted of every instruction now, from the state (its mutex held): while a step is under
// way every instruction, for the first after a return.
void wantNow(State& s) {
    uint8_t w = kBreakpoint;
    if (s.step.kind != Step::None || s.fromOn) w |= kLineStart;
    if (s.pause || s.step.kind != Step::None || s.stopped) w |= kAny;
    pausing.store(s.pause, std::memory_order_relaxed);
    holding.store(s.stopped, std::memory_order_relaxed);
    want.store(w, std::memory_order_relaxed);
}

// Takes the adapter's lines: what is for a stopped thread handed to it, the rest done here.
void readAdapter() {
    State& s = state();
    std::string pending;
    char buffer[4096];
    for (;;) {
        const int n = ::recv(s.socket, buffer, sizeof buffer, 0);
        if (n <= 0) break;
        pending.append(buffer, static_cast<size_t>(n));
        size_t end;
        while ((end = pending.find('\n')) != std::string::npos) {
            const std::string text = pending.substr(0, end);
            pending.erase(0, end + 1);
            Line line;
            if (!readLine(text, line)) continue;
            const std::string cmd = textOf(line, "cmd");
            const int64_t id = numberOf(line, "id");
            std::unique_lock<std::mutex> hold(s.mutex);
            if (cmd == "breakpoints") {
                std::set<int> lines;
                for (double d : line["lines"].numbers) lines.insert(static_cast<int>(d));
                const std::string key = sourceKey(textOf(line, "source"));
                if (lines.empty()) s.breakpoints.erase(key);
                else s.breakpoints[key] = lines;
                version.fetch_add(1, std::memory_order_relaxed);
                hold.unlock();
                answer(id, "");
            } else if (cmd == "run") {
                s.started = true;
                s.changed.notify_all();
                hold.unlock();
                answer(id, "");
            } else if (cmd == "pause") {
                s.pause = true;
                wantNow(s);
                hold.unlock();
                answer(id, "");
            } else if (s.stopped) {
                s.asked.push_back(std::move(line));
                s.changed.notify_all();
            } else {
                hold.unlock();
                refuse(id, "no thread is stopped");
            }
        }
    }
    // The adapter gone: nothing stops the program again, and a thread stopped goes on.
    std::lock_guard<std::mutex> hold(s.mutex);
    s.connected = false;
    s.started = true;
    s.breakpoints.clear();
    s.pause = false;
    s.step = Step();
    s.fromOn = false;
    version.fetch_add(1, std::memory_order_relaxed);
    want.store(0, std::memory_order_relaxed);
    pausing.store(false, std::memory_order_relaxed);
    holding.store(false, std::memory_order_relaxed);
    s.changed.notify_all();
}

// ---- What a stopped thread shows ----

// The source and line an instruction's line is at: of the function itself, or of one whose body
// the compiler put in place of a call (FunctionProto::inlined).
struct Place {
    std::string name, source;
    int line = 0;
};
std::vector<Place> placesOf(const FunctionProto& f, int line) {
    std::vector<Place> places;
    while (line >= kInlinedLine && static_cast<size_t>(line - kInlinedLine) < f.inlined.size()) {
        const FunctionProto::InlinedCall& call = f.inlined[static_cast<size_t>(line - kInlinedLine)];
        places.push_back(Place{call.name, call.source, call.line});
        line = call.callLine;
    }
    places.push_back(Place{f.name, f.source, line});
    return places;
}

// A frame of the stack as shown: a function's frame, or a call put in place inside one.
struct Shown {
    int frame;      // its index among the VM's frames
    size_t at;      // the offset in its run code it is at
    Place place;
};

// The offset of run code a frame is at: the instruction stopped at for the innermost, the call
// for the rest (their ip is past its opcode).
size_t offsetOf(const CallFrame* frame, bool innermost, size_t stoppedAt) {
    if (innermost) return stoppedAt;
    const FunctionProto& f = *frame->closure->proto;
    const ptrdiff_t off = frame->ip - f.run.data();
    if (off <= 0) return 0;
    return std::min(static_cast<size_t>(off - 1), f.run.size() == 0 ? 0 : f.run.size() - 1);
}

struct Stop {
    VM& vm;
    size_t at;
    std::vector<Shown> shown;
    std::vector<Value> handles;  // the values whose insides were offered, by number - 1
};

// The locals of a frame at `at` of its run code, by name, the innermost of a name kept.
std::vector<std::pair<std::string, Value>> localsOf(VM& vm, int frameIndex, size_t at) {
    CallFrame* frame = DebugAccess::frame(vm, frameIndex);
    const FunctionProto& f = *frame->closure->proto;
    std::vector<std::pair<std::string, Value>> out;
    if (f.debugLocals.empty()) return out;
    // Where in the stack code the instruction comes from.
    uint32_t origin = UINT32_MAX;
    if (!f.runLiveAt.empty() && f.runOrigins.size() == f.runLiveAt.size()) {
        auto it = std::upper_bound(f.runLiveAt.begin(), f.runLiveAt.end(), static_cast<uint32_t>(at));
        if (it != f.runLiveAt.begin()) origin = f.runOrigins[static_cast<size_t>(it - f.runLiveAt.begin()) - 1];
    }
    // A frame's slots, under the debugger as the stack code has them (registers.cpp's translate):
    // those of a frame with another inside it end at that one's callee, the innermost's at the
    // stack's top. Only values under it are the collector's, and a local's slot is read only where
    // its name is in scope (by origin), so where it was written.
    const Value* const limit = frameIndex + 1 < DebugAccess::frameCount(vm) ? DebugAccess::frame(vm, frameIndex + 1)->base : DebugAccess::top(vm);
    std::map<std::string, size_t> seen;
    for (const FunctionProto::DebugLocal& local : f.debugLocals) {
        if (origin != UINT32_MAX && (origin < local.start || origin >= local.end)) continue;
        if (frame->base + local.slot >= limit) continue;
        const Value v = frame->base[local.slot];
        if (v.kind == ValueKind::Undefined) continue;
        auto was = seen.find(local.name);
        if (was != seen.end()) {
            out[was->second].second = v;
        } else {
            seen[local.name] = out.size();
            out.emplace_back(local.name, v);
        }
    }
    return out;
}

// The vals and vars at the top of each file, by its key (sourceKey), with their global slots, in
// the order they are written (the compiler's, noteGlobal). One table for the program.
std::mutex globalsMutex;
std::map<std::string, std::vector<std::pair<std::string, int>>> globalsByFile;

// Those of a file, by name: the ones given a value so far.
std::vector<std::pair<std::string, Value>> globalsOf(VM& vm, const std::string& source) {
    std::vector<std::pair<std::string, int>> named;
    {
        std::lock_guard<std::mutex> hold(globalsMutex);
        auto it = globalsByFile.find(sourceKey(source));
        if (it != globalsByFile.end()) named = it->second;
    }
    std::vector<std::pair<std::string, Value>> out;
    for (const auto& [name, slot] : named) {
        const Value v = DebugAccess::global(vm, slot);
        if (v.kind != ValueKind::Undefined) out.emplace_back(name, v);  // (not yet, or lazy and not yet asked for)
    }
    return out;
}

// Whether a value has insides to show: fields, items or entries.
bool hasInsides(const Value& v) {
    if (classOf(v) != nullptr) return !classOf(v)->declared.empty();
    if (!v.isObj()) return false;
    const ObjType t = v.as.obj->type;
    return t == ObjType::List || t == ObjType::Map || t == ObjType::Set;
}

// A value as shown: its text, its type, and the number its insides are asked for by (0 none).
std::string shownValue(Stop& stop, const std::string& name, Value v) {
    std::string text;
    try {
        text = DebugAccess::repr(stop.vm, v);
    } catch (...) {
        text = "(could not be shown)";
    }
    if (text.size() > 400) text = text.substr(0, 400) + "...";
    std::string type;
    try {
        type = DebugAccess::typeName(stop.vm, v);
    } catch (...) {
    }
    size_t ref = 0;
    if (hasInsides(v)) {
        stop.handles.push_back(v);
        ref = stop.handles.size();
    }
    std::string out = "{\"name\":";
    quote(out, name);
    out += ",\"value\":";
    quote(out, text);
    out += ",\"type\":";
    quote(out, type);
    out += ",\"ref\":" + std::to_string(ref) + "}";
    return out;
}

std::string insidesOf(Stop& stop, Value v) {
    std::string out = "\"variables\":[";
    bool first = true;
    auto add = [&](const std::string& name, Value item) {
        if (!first) out += ',';
        first = false;
        out += shownValue(stop, name, item);
    };
    try {
        if (const ObjClass* cls = classOf(v)) {
            for (const FieldDecl& field : cls->declared) {
                if (field.nested || field.name == nullptr) continue;
                const std::string name = field.name->utf8();
                Value item;
                try {
                    item = DebugAccess::property(stop.vm, v, name);
                } catch (...) {
                    continue;
                }
                add(name, item);
            }
        } else if (v.isObj() && v.as.obj->type == ObjType::List) {
            const Value size = DebugAccess::property(stop.vm, v, "size");
            const int64_t n = size.kind == ValueKind::Int ? size.as.i : 0;
            for (int64_t i = 0; i < n && i < 500; i++) add("[" + std::to_string(i) + "]", DebugAccess::index(stop.vm, v, i));
        } else if (v.isObj() && v.as.obj->type == ObjType::Map) {
            const auto* map = static_cast<const ObjMap*>(v.as.obj);
            int count = 0;
            for (const ValueMap::Entry& e : map->map.entries()) {
                if (!e.live) continue;
                if (++count > 500) break;
                std::string key;
                try {
                    key = DebugAccess::repr(stop.vm, e.key);
                } catch (...) {
                    key = "?";
                }
                add(key, e.value);
            }
        } else if (v.isObj() && v.as.obj->type == ObjType::Set) {
            const auto* set = static_cast<const ObjSet*>(v.as.obj);
            if (!set->view()) {
                int i = 0;
                for (const ValueMap::Entry& e : set->items.entries()) {
                    if (!e.live) continue;
                    if (i >= 500) break;
                    add("[" + std::to_string(i++) + "]", e.key);
                }
            }
        }
    } catch (...) {
    }
    out += "]";
    return out;
}

// A local of the frame by name (or a field of `this`, or one of the file's vals and vars), then
// its fields by name after it: `ship.pos.x`.
bool evaluate(Stop& stop, int shownIndex, const std::string& expression, Value& out) {
    if (shownIndex < 0 || static_cast<size_t>(shownIndex) >= stop.shown.size()) return false;
    const Shown& shown = stop.shown[static_cast<size_t>(shownIndex)];
    std::vector<std::string> parts;
    size_t from = 0;
    for (;;) {
        const size_t dot = expression.find('.', from);
        std::string part = expression.substr(from, dot == std::string::npos ? std::string::npos : dot - from);
        while (!part.empty() && part.front() == ' ') part.erase(part.begin());
        while (!part.empty() && part.back() == ' ') part.pop_back();
        if (part.empty()) return false;
        parts.push_back(part);
        if (dot == std::string::npos) break;
        from = dot + 1;
    }
    bool found = false;
    for (auto& [name, value] : localsOf(stop.vm, shown.frame, shown.at)) {
        if (name == parts[0]) {
            out = value;
            found = true;
        }
    }
    if (!found) {
        // A field of `this`, where the function has one.
        for (auto& [name, value] : localsOf(stop.vm, shown.frame, shown.at)) {
            if (name != "this" || classOf(value) == nullptr || classOf(value)->declaredIndex.find(stop.vm.intern(parts[0])) == nullptr) continue;
            try {
                out = DebugAccess::property(stop.vm, value, parts[0]);
                found = true;
            } catch (...) {
            }
        }
    }
    if (!found) {
        // One of the file's own vals and vars.
        for (auto& [name, value] : globalsOf(stop.vm, shown.place.source)) {
            if (name == parts[0]) {
                out = value;
                found = true;
            }
        }
    }
    if (!found) return false;
    for (size_t i = 1; i < parts.size(); i++) {
        try {
            out = DebugAccess::property(stop.vm, out, parts[i]);
        } catch (...) {
            return false;
        }
    }
    return true;
}

// The stack as shown, innermost first.
std::string stackOf(Stop& stop) {
    std::string out = "\"frames\":[";
    for (size_t i = 0; i < stop.shown.size(); i++) {
        if (i > 0) out += ',';
        const Shown& s = stop.shown[i];
        out += "{\"id\":" + std::to_string(i) + ",\"name\":";
        quote(out, s.place.name.empty() ? std::string("(script)") : s.place.name);
        out += ",\"source\":";
        quote(out, s.place.source);
        out += ",\"line\":" + std::to_string(s.place.line) + "}";
    }
    out += "]";
    return out;
}

// The debugger's work on a thread at all: none of what it runs (a toString) stops it again.
thread_local bool inDebugger = false;

// Stops the thread here, for `reason`: tells the adapter, answers what it asks until it says to
// go on. `s.mutex` is held, in `hold`.
void stopHere(VM& vm, CallFrame* frame, size_t at, const char* reason, std::unique_lock<std::mutex>& hold) {
    State& s = state();
    const std::thread::id me = std::this_thread::get_id();
    // Another thread stopped: this one waits for it to go on first.
    s.changed.wait(hold, [&] { return !s.stopped || !s.connected; });
    if (!s.connected) return;
    s.stopped = true;
    stepFrames = -1;
    s.stoppedThread = me;
    s.step = Step();
    s.pause = false;
    s.asked.clear();
    wantNow(s);
    const int thread = threadNumber(s, me);
    const int depth = DebugAccess::frameCount(vm);
    const FunctionProto* proto = frame->closure->proto;
    const int line = proto->runLines[at];

    Stop stop{vm, at, {}, {}};
    TempVector rooted(vm, stop.handles);
    for (int i = depth - 1; i >= 0; i--) {
        const CallFrame* fr = DebugAccess::frame(vm, i);
        if (fr->closure == nullptr || fr->closure->proto == nullptr) continue;
        const size_t off = offsetOf(fr, i == depth - 1, at);
        const FunctionProto& f = *fr->closure->proto;
        const int raw = off < f.runLines.size() ? f.runLines[off] : 0;
        for (const Place& p : placesOf(f, raw)) stop.shown.push_back(Shown{i, off, p});
    }
    hold.unlock();
    {
        std::string event = "{\"event\":\"stopped\",\"reason\":";
        quote(event, reason);
        event += ",\"thread\":" + std::to_string(thread) + "}";
        send(event);
    }
    Step next;
    struct Held {
        VM& vm;
        explicit Held(VM& v) : vm(v) { DebugAccess::holdCollections(vm, true); }
        ~Held() { DebugAccess::holdCollections(vm, false); }
    } held(vm);
    inDebugger = true;
    for (;;) {
        hold.lock();
        s.changed.wait(hold, [&] { return !s.asked.empty() || !s.connected; });
        if (!s.connected) break;
        Line asked = std::move(s.asked.front());
        s.asked.pop_front();
        hold.unlock();
        const std::string cmd = textOf(asked, "cmd");
        const int64_t id = numberOf(asked, "id");
        if (cmd == "continue" || cmd == "next" || cmd == "stepIn" || cmd == "stepOut") {
            if (cmd != "continue") {
                next.kind = cmd == "next" ? Step::Over : cmd == "stepIn" ? Step::In : Step::Out;
                next.thread = me;
                next.depth = depth;
                next.proto = proto;
                next.line = line;
                next.at = at;
            }
            answer(id, "");
            hold.lock();
            break;
        } else if (cmd == "stack") {
            answer(id, stackOf(stop));
        } else if (cmd == "variables") {
            const int64_t n = numberOf(asked, "frame");
            if (n < 0 || static_cast<size_t>(n) >= stop.shown.size()) {
                refuse(id, "no such frame");
                continue;
            }
            const Shown& sh = stop.shown[static_cast<size_t>(n)];
            std::string body = "\"variables\":[";
            bool first = true;
            for (auto& [name, value] : localsOf(vm, sh.frame, sh.at)) {
                if (!first) body += ',';
                first = false;
                body += shownValue(stop, name, value);
            }
            body += "]";
            answer(id, body);
        } else if (cmd == "globals") {
            const int64_t n = numberOf(asked, "frame");
            if (n < 0 || static_cast<size_t>(n) >= stop.shown.size()) {
                refuse(id, "no such frame");
                continue;
            }
            std::string body = "\"variables\":[";
            bool first = true;
            for (auto& [name, value] : globalsOf(vm, stop.shown[static_cast<size_t>(n)].place.source)) {
                if (!first) body += ',';
                first = false;
                body += shownValue(stop, name, value);
            }
            body += "]";
            answer(id, body);
        } else if (cmd == "children") {
            const int64_t ref = numberOf(asked, "ref");
            if (ref < 1 || static_cast<size_t>(ref) > stop.handles.size()) {
                refuse(id, "no such value");
                continue;
            }
            answer(id, insidesOf(stop, stop.handles[static_cast<size_t>(ref - 1)]));
        } else if (cmd == "evaluate") {
            Value v;
            if (!evaluate(stop, static_cast<int>(numberOf(asked, "frame", 0)), textOf(asked, "expression"), v)) {
                refuse(id, "not a variable here");
                continue;
            }
            const std::string shown = shownValue(stop, textOf(asked, "expression"), v);
            answer(id, "\"result\":" + shown);
        } else {
            refuse(id, "not known: " + cmd);
        }
    }
    inDebugger = false;
    // (Locked again here.)
    s.stopped = false;
    s.step = next;
    stepFrames = next.kind == Step::None ? -1 : depth;
    s.from = Step{Step::None, me, depth, proto, line, at};
    s.fromOn = s.connected;
    wantNow(s);
    s.changed.notify_all();
}

}  // namespace

bool connect(const std::string& socketPath, std::string& why) {
    State& s = state();
#ifdef _WIN32
    WSADATA data;
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
        why = "the system's sockets could not be started";
        return false;
    }
#endif
    sockaddr_un address{};
    address.sun_family = AF_UNIX;
    if (socketPath.size() >= sizeof(address.sun_path)) {
        why = "the socket's path is too long";
        return false;
    }
    std::memcpy(address.sun_path, socketPath.data(), socketPath.size());
    const Socket sock = ::socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock == kNoSocket) {
        why = "no Unix domain socket could be made";
        return false;
    }
    if (::connect(sock, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0) {
        closeSocket(sock);
        why = "cannot connect to " + socketPath;
        return false;
    }
    {
        std::lock_guard<std::mutex> hold(s.mutex);
        s.socket = sock;
        s.connected = true;
        threadNumber(s, std::this_thread::get_id());  // the main thread, 1
    }
    std::thread(readAdapter).detach();
    std::unique_lock<std::mutex> hold(s.mutex);
    s.changed.wait(hold, [&] { return s.started; });
    return true;
}

void marksMade(FunctionProto& f) {
    State& s = state();
    std::lock_guard<std::mutex> hold(s.mutex);
    const uint32_t now = version.load(std::memory_order_relaxed);
    const bool fresh = f.debugMarks.size() != f.run.size();
    if (fresh) f.debugMarks.assign(f.run.size(), 0);
    const std::set<int>* own = breakpointsOf(s, f.source);
    int last = -1;
    for (size_t at = 0; at < f.run.size();) {
        const char* name = nullptr;
        const size_t size = runSize(f.run, at + kThreaded, name);
        uint8_t mark = kAny;
        const int raw = at < f.runLines.size() ? f.runLines[at] : 0;
        if (raw != last) {
            mark |= kLineStart;
            last = raw;
            // On a breakpoint's line: of this function's source, or of the function put in place here.
            if (raw >= kInlinedLine) {
                const std::vector<Place> places = placesOf(f, raw);
                const std::set<int>* lines = breakpointsOf(s, places.front().source);
                if (lines != nullptr && lines->count(places.front().line) != 0) mark |= kBreakpoint;
            } else if (own != nullptr && own->count(raw) != 0) {
                mark |= kBreakpoint;
            }
        }
        if (fresh) f.debugMarks[at] = mark;
        else std::atomic_ref<uint8_t>(f.debugMarks[at]).store(mark, std::memory_order_relaxed);
        at += kThreaded + size;
    }
    std::atomic_ref<uint32_t>(f.debugVersion).store(now, std::memory_order_relaxed);
}

void at(VM& vm, CallFrame* frame, size_t at) {
    if (inDebugger) return;
    State& s = state();
    const FunctionProto& f = *frame->closure->proto;
    const uint8_t mark = std::atomic_ref<uint8_t>(const_cast<FunctionProto&>(f).debugMarks[at]).load(std::memory_order_relaxed);
    const int depth = DebugAccess::frameCount(vm);
    const bool lineStart = (mark & kLineStart) != 0;
    // While a step is under way every instruction comes here, for the one after a return: on any
    // other thread, and on this one where it has not returned, nothing to do but a line's start.
    if (!lineStart && !pausing.load(std::memory_order_relaxed) && !holding.load(std::memory_order_relaxed) &&
        !(stepFrames >= 0 && depth < stepFrames))
        return;
    const std::thread::id me = std::this_thread::get_id();
    const int line = at < f.runLines.size() ? f.runLines[at] : 0;
    std::unique_lock<std::mutex> hold(s.mutex);
    if (!s.connected) return;
    // Another thread is stopped: this one waits for it to go on.
    if (s.stopped && s.stoppedThread != me) {
        s.changed.wait(hold, [&] { return !s.stopped || !s.connected; });
        if (!s.connected) return;
    }
    // Where the thread went on from, a line it does not stop at again until it leaves it.
    bool stillThere = false;
    if (s.fromOn && s.from.thread == me) {
        stillThere = depth == s.from.depth && &f == s.from.proto && line == s.from.line && at > s.from.at;
        if (lineStart && !stillThere) {
            s.fromOn = false;
            wantNow(s);
        }
    }
    // A pause or a step stops only in code with a file to show: not the standard library's own
    // ("<std>"), which it goes on through to the program's code it calls or returns to.
    const bool shown = f.source.empty() || f.source[0] != '<';
    const char* reason = nullptr;
    if (s.pause && shown) {
        reason = "pause";
    } else if ((mark & kBreakpoint) != 0 && lineStart && !stillThere) {
        reason = "breakpoint";
    } else if (s.step.kind != Step::None && s.step.thread == me && shown) {
        if (depth < s.step.depth) {
            // Returned from the function the step began in: in its caller at once, the rest of
            // the line that called it still to run.
            reason = "step";
        } else if (lineStart) {
            const bool moved = !(depth == s.step.depth && &f == s.step.proto && line == s.step.line && at > s.step.at);
            if (moved && (s.step.kind == Step::In || (s.step.kind == Step::Over && depth == s.step.depth))) reason = "step";
        }
    }
    if (reason == nullptr) return;
    stopHere(vm, frame, at, reason, hold);
}

void noteGlobal(const std::string& file, const std::string& name, int slot) {
    std::lock_guard<std::mutex> hold(globalsMutex);
    auto& named = globalsByFile[sourceKey(file)];
    for (auto& [was, wasSlot] : named) {
        if (was == name) {
            wasSlot = slot;
            return;
        }
    }
    named.emplace_back(name, slot);
}

// ---- A host's step hook (onStep) ----

namespace {

// The innermost frame of stepped code, -1 for none.
int steppedFrame(VM& vm) {
    for (int i = DebugAccess::frameCount(vm) - 1; i >= 0; i--) {
        const FunctionProto* p = DebugAccess::frame(vm, i)->closure->proto;
        if (p != nullptr && p->stepped) return i;
    }
    return -1;
}

}  // namespace

int stepModule(VM& vm) {
    const int i = steppedFrame(vm);
    return i < 0 ? -1 : DebugAccess::frame(vm, i)->closure->proto->stepModule;
}

int64_t stepDepth(VM& vm, bool labelled) {
    // f12_name: f, digits, _.
    auto isLabel = [](const std::string& name) {
        size_t i = 1;
        while (i < name.size() && name[i] >= '0' && name[i] <= '9') i++;
        return i > 1 && i < name.size() && name[0] == 'f' && name[i] == '_';
    };
    int64_t depth = 0;
    DebugAccess::eachFunction(vm, [&](const FunctionProto* p) {
        if (p == nullptr || !p->stepped || p->name == "<script>" || p->name == "f0__module_") return;
        if (!labelled || isLabel(p->name)) depth++;
    });
    return depth;
}

bool stepping(const VM& vm, int module) {
    bool found = false;
    if (module >= 0) DebugAccess::eachFunction(vm, [&](const FunctionProto* p) { found = found || (p != nullptr && p->stepped && p->stepModule == module); });
    return found;
}

Value stepVariables(VM& vm, int module) {
    ObjList* out = newList(vm);
    TempRoot keep(vm, Value::object(out));
    auto add = [&](const std::string& name, Value v) {
        TempRoot keepValue(vm, v);
        const Value named = vm.str(name);
        TempRoot keepName(vm, named);
        vm.listAdd(out, named);
        vm.listAdd(out, v);
    };
    // Its frame is never the innermost: it is in the middle of a call (the hook's).
    if (const int i = steppedFrame(vm); i >= 0 && i + 1 < DebugAccess::frameCount(vm)) {
        for (const auto& [name, v] : localsOf(vm, i, offsetOf(DebugAccess::frame(vm, i), false, 0))) add(name, v);
        const ObjClosure* closure = DebugAccess::frame(vm, i)->closure;
        const std::vector<std::string>& names = closure->proto->stepUpvalues;
        for (size_t k = 0; k < names.size() && k < closure->upvalues.size(); k++)
            if (!names[k].empty() && closure->upvalues[k] != nullptr && closure->upvalues[k]->location->kind != ValueKind::Undefined)
                add(names[k], *closure->upvalues[k]->location);
    }
    const Program* program = vm.currentProgram();
    if (program != nullptr && module >= 0 && static_cast<size_t>(module) < program->modules.size() && program->modules[static_cast<size_t>(module)] != nullptr)
        for (const auto& [name, slot] : program->modules[static_cast<size_t>(module)]->stepGlobals) {
            const Value v = DebugAccess::global(vm, slot);
            if (v.kind != ValueKind::Undefined) add(name, v);
        }
    return Value::object(out);
}

void ended(int code) {
    State& s = state();
    {
        std::lock_guard<std::mutex> hold(s.mutex);
        if (!s.connected) return;
    }
    send("{\"event\":\"exited\",\"code\":" + std::to_string(code) + "}");
}

}  // namespace debug
}  // namespace ww
