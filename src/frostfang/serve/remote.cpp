// Jade's window system for a game served to browsers (plans/browser-plan.html, part W1; serve.h):
// each window is a browser's canvas, its size the canvas's, its events the page's, its picture
// recorded (recorder.cpp) and sent when it is shown; the game's sound goes to the pages as its clips
// and what it asks of them, played there (SoundPages), and their controllers come back. Started in place of the system's own when FF_SERVED is set,
// which `ff serve` (lib/Frostfang/Serve.ww) sets for the process it starts for a game.

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
// Windows' headers make these words nothing; the mixer's header names fields so.
#undef near
#undef far
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "../../jade/gl.h"
#include "../../jade/platform.h"
#include "../../builtins.h"
#include "../../vm.h"
#include "../gamepad.h"
#include "../sound/mixer.h"
#include "serve.h"

#include "../../section_ffserve.h"  // last: this file's own code goes in its section (D161)

namespace ww::frostfang::serve {

namespace {

using jade::Platform;
using jade::PlatformWindow;
using jade::RawEvent;

#ifdef _WIN32
using Socket = SOCKET;
const Socket kNoSocket = INVALID_SOCKET;
void closeSocket(Socket s) { closesocket(s); }
#else
using Socket = int;
const Socket kNoSocket = -1;
void closeSocket(Socket s) { ::close(s); }
#endif

// Waits until the steady clock reads `nanos`, to a fraction of a millisecond: on Windows a waiting
// condition or a sleep is rounded up to the system's tick (15.6 ms), which would make a 60th of a
// second take two ticks; its high-resolution timer does not.
void waitPrecisely(int64_t nanos) {
    const int64_t left = nanos - std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (left <= 0) return;
#ifdef _WIN32
    thread_local HANDLE timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    LARGE_INTEGER due;
    due.QuadPart = -std::max<int64_t>(left / 100, 1);  // from now, in 100 ns
    if (timer != nullptr && SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE)) {
        WaitForSingleObject(timer, INFINITE);
        return;
    }
#endif
    std::this_thread::sleep_for(std::chrono::nanoseconds(left));
}

uint32_t readU32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
int32_t readI32(const uint8_t* p) { return static_cast<int32_t>(readU32(p)); }
float readF32(const uint8_t* p) {
    const uint32_t u = readU32(p);
    float f;
    std::memcpy(&f, &u, 4);
    return f;
}
double readF64(const uint8_t* p) {
    uint64_t u = readU32(p) | (static_cast<uint64_t>(readU32(p + 4)) << 32);
    double d;
    std::memcpy(&d, &u, 8);
    return d;
}

std::string jsonText(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') {
            out += '\\';
            out += static_cast<char>(c);
        } else if (c < 0x20) {
            char b[8];
            std::snprintf(b, sizeof b, "\\u%04x", c);
            out += b;
        } else {
            out += static_cast<char>(c);
        }
    }
    return out + "\"";
}

struct Message {
    int viewer = 0;
    uint8_t kind = 0;
    std::string body;
};

// The connection to the server, on this machine.
class Link {
public:
    bool open(int port, const std::string& token, std::string& error) {
#ifdef _WIN32
        WSADATA data;
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) {
            error = "networking is not available";
            return false;
        }
#endif
        socket_ = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (socket_ == kNoSocket) {
            error = "no socket for the server";
            return false;
        }
        sockaddr_in at = {};
        at.sin_family = AF_INET;
        at.sin_port = htons(static_cast<uint16_t>(port));
        at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        if (::connect(socket_, reinterpret_cast<sockaddr*>(&at), sizeof at) != 0) {
            error = "the server at port " + std::to_string(port) + " does not answer";
            return false;
        }
        int on = 1;
        setsockopt(socket_, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&on), sizeof on);
        send(0, kAuth, token);
        return true;
    }
    // Whole messages, from any thread.
    bool send(int viewer, uint8_t kind, const std::string& body) {
        std::string head(9, '\0');
        const uint32_t length = static_cast<uint32_t>(body.size() + 5);
        for (int i = 0; i < 4; i++) head[i] = static_cast<char>(length >> (8 * i));
        for (int i = 0; i < 4; i++) head[4 + i] = static_cast<char>(static_cast<uint32_t>(viewer) >> (8 * i));
        head[8] = static_cast<char>(kind);
        std::lock_guard<std::mutex> hold(writing_);
        return all(head.data(), head.size()) && all(body.data(), body.size());
    }
    // The next message; false once the server has gone.
    bool receive(Message& m) {
        uint8_t head[9];
        if (!read(head, 9)) return false;
        const uint32_t length = readU32(head);
        if (length < 5 || length > (64u << 20)) return false;
        m.viewer = static_cast<int>(readU32(head + 4));
        m.kind = head[8];
        m.body.resize(length - 5);
        return m.body.empty() || read(reinterpret_cast<uint8_t*>(m.body.data()), m.body.size());
    }

private:
    Socket socket_ = kNoSocket;
    std::mutex writing_;
    bool all(const char* p, size_t n) {
        while (n > 0) {
            const int sent = ::send(socket_, p, static_cast<int>(std::min<size_t>(n, 1 << 20)), 0);
            if (sent <= 0) return false;
            p += sent;
            n -= static_cast<size_t>(sent);
        }
        return true;
    }
    bool read(uint8_t* p, size_t n) {
        while (n > 0) {
            const int got = ::recv(socket_, reinterpret_cast<char*>(p), static_cast<int>(std::min<size_t>(n, 1 << 20)), 0);
            if (got <= 0) return false;
            p += got;
            n -= static_cast<size_t>(got);
        }
        return true;
    }
};

struct Viewer {
    int width = 1280, height = 720;
    double scale = 1, rate = 60;
    bool alive = true, focused = true;
    int state = 0;
    std::vector<PadState> pads;
};

class RemoteWindow;

// The frames on their way to one viewer's page and back. Far from the server a round trip takes
// many frames, so the game may have that many in flight, as a screen's refresh would let it draw:
// the round trip, the least of the last ten seconds (so a slow link cannot make it grow without
// end), times the page's rate, and one more. Near, that is two: one drawn, the next made.
struct Flight {
    using Clock = std::chrono::steady_clock;
    int count = 0;                                      // sent and not yet drawn
    std::deque<std::pair<uint32_t, Clock::time_point>> sent;
    double roundTrip = 0;                               // seconds; 0 until a frame comes back
    Clock::time_point roundTripAt;

    void sentFrame(uint32_t number) {
        count++;
        sent.emplace_back(number, Clock::now());
        if (sent.size() > 64) sent.pop_front();
    }
    void drawn(uint32_t number) {
        if (count > 0) count--;
        const auto now = Clock::now();
        while (!sent.empty() && sent.front().first <= number) {
            if (sent.front().first == number) {
                const double trip = std::chrono::duration<double>(now - sent.front().second).count();
                if (roundTrip == 0 || trip < roundTrip || now - roundTripAt > std::chrono::seconds(10)) {
                    roundTrip = trip;
                    roundTripAt = now;
                }
            }
            sent.pop_front();
        }
    }
    int most(double rate) const {
        const double ahead = std::ceil(roundTrip * rate) + 1;
        return ahead < 2 ? 2 : ahead > 32 ? 32 : static_cast<int>(ahead);
    }
};

class RemotePlatform : public Platform {
public:
    Link link;
    std::mutex lock;  // the queue, the frames in flight, waking
    std::condition_variable changed;
    std::deque<Message> queue;
    std::map<int, Flight> inFlight;  // frames sent to a viewer and not yet drawn
    bool shared = false;          // the game takes every viewer: it skips those not ready itself
    std::map<int, bool> gone;     // viewers whose page has gone (for the waits)
    bool woken = false, serverGone = false;
    // The main thread's alone.
    std::map<int, Viewer> viewers;
    std::vector<RemoteWindow*> windows;
    int first = 0;  // the viewer this process was started for
    std::map<std::string, std::string> clipboard;

    bool start(std::string& error);
    void reader();
    void take(const Message& m);
    RemoteWindow* windowOf(int viewer);

    std::unique_ptr<PlatformWindow> createWindow(const jade::WindowSettings& settings, PlatformWindow* owner, std::string& error) override;
    bool makeCurrentOffscreen() override { return true; }
    void pumpEvents() override {
        std::deque<Message> taken;
        {
            std::lock_guard<std::mutex> hold(lock);
            taken.swap(queue);
        }
        for (const Message& m : taken) take(m);
    }
    void waitEvents(int64_t millis) override {
        std::unique_lock<std::mutex> hold(lock);
        auto ready = [&] { return woken || !queue.empty(); };
        if (millis < 0)
            changed.wait(hold, ready);
        else
            changed.wait_for(hold, std::chrono::milliseconds(millis), ready);
        woken = false;
    }
    void wake() override {
        std::lock_guard<std::mutex> hold(lock);
        woken = true;
        changed.notify_all();
    }
    // Game's wait for its next frame: the time is waited out. A wake is not a reason to stop: the
    // event loop wakes itself as each frame sets its next timer, which would leave no wait at all,
    // and a game taking every browser would draw thousands of frames a second for nothing. What the
    // pages send meanwhile is taken at the next frame.
    void waitUntil(int64_t nanos) override { waitPrecisely(nanos); }
    int trayCreate(const std::vector<uint8_t>&, int, int, const std::string&, bool& shown, std::string& error) override {
        shown = false;
        error = "a program served to browsers has no tray";
        return 0;
    }
    void traySet(int, const std::vector<uint8_t>&, int, int, const std::string&) override {}
    void trayMenu(int, const std::vector<jade::TrayMenuItem>&) override {}
    int trayNotify(int, const std::string&, const std::string&, std::string& error) override {
        error = "a program served to browsers shows no notifications";
        return 0;
    }
    void trayRemove(int) override {}
    int trayIconSize() override { return 32; }
    // Its own, apart from the browser's (which a page reaches only when the user pastes).
    std::vector<std::string> clipboardTypes() override {
        std::vector<std::string> types;
        for (const auto& [type, data] : clipboard) types.push_back(type);
        return types;
    }
    bool readClipboard(const std::string& type, std::string& data) override {
        auto found = clipboard.find(type);
        if (found == clipboard.end()) return false;
        data = found->second;
        return true;
    }
    void writeClipboard(const std::vector<std::pair<std::string, std::string>>& items) override {
        clipboard.clear();
        for (const auto& [type, data] : items) clipboard[type] = data;
    }
    bool chooseFile(int, const std::string&, const std::vector<std::pair<std::string, std::string>>&, const std::string&, const std::string&, PlatformWindow*,
                    std::string&, std::string& error) override {
        error = "a program served to browsers shows no file dialogs";
        return false;
    }
    int doubleClickTime() override { return 500; }
    double screenScale() override {
        auto found = viewers.find(first);
        return found != viewers.end() ? found->second.scale : 1;
    }
    bool remote() const override { return true; }
    void drawingInto(int surface) override;
    void shareViewers(bool alone) override {
        {
            std::lock_guard<std::mutex> hold(lock);
            shared = true;
        }
        link.send(0, kShared, std::string(1, alone ? 1 : 0));
    }
};

RemotePlatform* thePlatform = nullptr;

// A page come, or gone: its sound (below).
void soundCame(int viewer);
void soundWent(int viewer);

class RemoteWindow : public PlatformWindow {
public:
    RemoteWindow(RemotePlatform& p, int viewer) : p_(p), viewer_(viewer) { p_.windows.push_back(this); }
    ~RemoteWindow() override { p_.windows.erase(std::remove(p_.windows.begin(), p_.windows.end(), this), p_.windows.end()); }

    // Shown, it is exposed, as a system's window is: a picture drawn before it showed (Jade draws a
    // window's first before showing it) was not sent, and is drawn again from what it has.
    void show() override {
        shown_ = true;
        control("{\"title\":" + jsonText(title_) + "}");
        Message m;
        m.viewer = viewer_;
        m.kind = 0xFD;  // exposed
        std::lock_guard<std::mutex> hold(p_.lock);
        p_.queue.push_back(m);
        p_.changed.notify_all();
    }
    void hide() override { shown_ = false; }
    bool visible() const override { return shown_ && viewer().alive; }
    void setTitle(const std::string& title) override {
        title_ = title;
        if (shown_) control("{\"title\":" + jsonText(title_) + "}");
    }
    // The canvas's: the browser's window decides it.
    int width() const override { return viewer().width; }
    int height() const override { return viewer().height; }
    void setSize(int, int) override {}
    void position(int& x, int& y) const override { x = y = 0; }
    void setPosition(int, int) override {}
    void setLimits(int, int, int, int) override {}
    void setResizable(bool) override {}
    void toFront() override {}
    void requestAttention() override {}
    void setOwner(PlatformWindow*) override {}
    double scale() const override { return viewer().scale; }
    bool focused() const override { return viewer().focused; }
    void setIcon(const std::vector<uint8_t>&, int, int) override {}
    void setCursor(jade::Cursor cursor) override {
        if (cursor != cursor_) control("{\"cursor\":" + std::to_string(static_cast<int>(cursor)) + "}");
        cursor_ = cursor;
    }
    void setPointerMode(jade::PointerMode mode) override { control("{\"pointer\":" + std::to_string(static_cast<int>(mode)) + "}"); }
    void postForTest(const std::string& what) override {
        if (what != "close") return;
        Message m;
        m.viewer = viewer_;
        m.kind = 0xFF;  // a close asked for here
        std::lock_guard<std::mutex> hold(p_.lock);
        p_.queue.push_back(m);
        p_.changed.notify_all();
    }
    bool makeCurrent() override {
        recorderDrawFor(viewer_);
        return true;
    }
    // The frame goes to the page; then, as a screen's refresh would, this waits while as many frames
    // as a round trip takes (Flight; one, near) are still to be drawn: the game makes the next while
    // the page draws, at the page's rate. A game that takes every viewer is never held by one: it
    // asks readyForFrame.
    void swapBuffers() override {
        if (!viewer().alive) return;
        const std::string frame = recorderTakeFrame(viewer_, ++frames_);
        p_.link.send(viewer_, kFrame, frame);
        std::unique_lock<std::mutex> hold(p_.lock);
        Flight& flight = p_.inFlight[viewer_];
        flight.sentFrame(frames_);
        if (p_.shared) return;
        const int most = flight.most(viewer().rate);
        p_.changed.wait_for(hold, std::chrono::seconds(1), [&] { return flight.count < most || p_.gone[viewer_] || p_.serverGone; });
    }
    bool readyForFrame() const override {
        std::lock_guard<std::mutex> hold(p_.lock);
        auto found = p_.inFlight.find(viewer_);
        return viewer().alive && (found == p_.inFlight.end() || found->second.count < found->second.most(viewer().rate));
    }
    int viewerNumber() const override { return viewer_; }
    bool tellPage(const std::string& json) override {
        if (!viewer().alive) return false;
        control(json);
        return true;
    }
    void setSurface(int surface) override { surface_ = surface; }
    int surface() const { return surface_; }
    int viewerId() const { return viewer_; }
    void setFullscreen(bool on) override { control(std::string("{\"fullscreen\":") + (on ? "true" : "false") + "}"); }
    double refreshRate() const override { return viewer().rate; }
    bool swapWaits() const override { return true; }
    int frameState() const override { return viewer().state; }

private:
    RemotePlatform& p_;
    int viewer_;
    int surface_ = 0;
    bool shown_ = false;
    std::string title_;
    jade::Cursor cursor_ = jade::Cursor::Default;
    uint32_t frames_ = 0;
    const Viewer& viewer() const {
        static const Viewer none = [] {
            Viewer v;
            v.alive = false;
            return v;
        }();
        auto found = p_.viewers.find(viewer_);
        return found != p_.viewers.end() ? found->second : none;
    }
    void control(const std::string& json) {
        if (viewer().alive) p_.link.send(viewer_, kControl, json);
    }
};

bool RemotePlatform::start(std::string& error) {
    const char* given = std::getenv("FF_SERVED");
    int port = 0;
    char token[128] = {0};
    if (given == nullptr || std::sscanf(given, "%d %127s", &port, token) != 2) {
        error = "FF_SERVED is not \"port token\"";
        return false;
    }
    if (!link.open(port, token, error)) return false;
    // The first viewer, whom the process is for: the size of the window the game opens.
    Message m;
    if (!link.receive(m) || m.kind != kJoin || m.body.size() < 24) {
        error = "the server sent no viewer";
        return false;
    }
    first = m.viewer;
    Viewer& v = viewers[first];
    v.width = std::max(1, readI32(reinterpret_cast<const uint8_t*>(m.body.data())));
    v.height = std::max(1, readI32(reinterpret_cast<const uint8_t*>(m.body.data()) + 4));
    v.scale = readF64(reinterpret_cast<const uint8_t*>(m.body.data()) + 8);
    v.rate = readF64(reinterpret_cast<const uint8_t*>(m.body.data()) + 16);
    if (!(v.scale > 0.25 && v.scale < 8)) v.scale = 1;
    if (!(v.rate >= 20 && v.rate <= 500)) v.rate = 60;
    installRecorder();
    recorderAddViewer(first);
    std::thread([this] { reader(); }).detach();
    return true;
}

void RemotePlatform::reader() {
    Message m;
    while (link.receive(m)) {
        std::lock_guard<std::mutex> hold(lock);
        if (m.kind == kDrawn) {
            const uint8_t* b = reinterpret_cast<const uint8_t*>(m.body.data());
            const uint32_t number = m.body.size() >= 4 ? uint32_t(b[0]) | uint32_t(b[1]) << 8 | uint32_t(b[2]) << 16 | uint32_t(b[3]) << 24 : 0;
            inFlight[m.viewer].drawn(number);
        } else {
            if (m.kind == kLeft) gone[m.viewer] = true;
            queue.push_back(std::move(m));
            m = Message();
        }
        changed.notify_all();
    }
    // The server has gone: every viewer with it.
    std::lock_guard<std::mutex> hold(lock);
    serverGone = true;
    Message all;
    all.kind = 0xFE;
    queue.push_back(all);
    changed.notify_all();
}

RemoteWindow* RemotePlatform::windowOf(int viewer) {
    for (RemoteWindow* w : windows)
        if (w->viewerId() == viewer) return w;
    return nullptr;
}

std::unique_ptr<PlatformWindow> RemotePlatform::createWindow(const jade::WindowSettings& settings, PlatformWindow*, std::string& error) {
    const int viewer = settings.viewer != 0 ? settings.viewer : first;
    if (viewers.count(viewer) == 0) {
        error = "there is no viewer " + std::to_string(viewer);
        return nullptr;
    }
    auto made = std::make_unique<RemoteWindow>(*this, viewer);
    made->setTitle(settings.title);
    return made;
}

void RemotePlatform::drawingInto(int surface) {
    for (RemoteWindow* w : windows)
        if (w->surface() == surface) {
            recorderDrawFor(w->viewerId());
            return;
        }
    recorderDrawFor(0);
}

// Jade's Key in the order of platform.h; the page sends the same numbers.
void deliverInput(RemotePlatform& p, int viewer, const std::string& body) {
    if (body.empty()) return;
    const auto* b = reinterpret_cast<const uint8_t*>(body.data());
    const size_t n = body.size();
    RawEvent e;
    Viewer& v = p.viewers[viewer];
    switch (b[0]) {
        case kMove:
            if (n < 11) return;
            e.kind = RawEvent::PointerMove;
            e.x = readI32(b + 1), e.y = readI32(b + 5), e.buttons = b[9], e.modifiers = b[10];
            break;
        case kDown:
        case kUp:
            if (n < 12) return;
            e.kind = b[0] == kDown ? RawEvent::PointerDown : RawEvent::PointerUp;
            e.x = readI32(b + 1), e.y = readI32(b + 5), e.button = b[9], e.buttons = b[10], e.modifiers = b[11];
            break;
        case kLeave:
            e.kind = RawEvent::PointerLeave;
            break;
        case kWheel:
            if (n < 18) return;
            e.kind = RawEvent::Wheel;
            e.x = readI32(b + 1), e.y = readI32(b + 5), e.dx = readF32(b + 9), e.dy = readF32(b + 13), e.modifiers = b[17];
            break;
        case kKeyDown:
        case kKeyUp:
            if (n < 8) return;
            e.kind = b[0] == kKeyDown ? RawEvent::KeyDown : RawEvent::KeyUp;
            e.key = static_cast<jade::Key>(std::min<int>(b[1], static_cast<int>(jade::Key::Unknown)));
            e.letter = readU32(b + 2), e.modifiers = b[6], e.repeat = b[7] != 0;
            break;
        case kText: {
            if (n < 3) return;
            const size_t length = std::min<size_t>(b[1] | (b[2] << 8), n - 3);
            e.kind = RawEvent::Text;
            e.text.assign(body.data() + 3, length);
            break;
        }
        case kFocus:
            if (n < 2) return;
            e.kind = RawEvent::Focus;
            e.on = b[1] != 0;
            v.focused = e.on;
            break;
        case kResize: {
            if (n < 17) return;
            const int w = std::max(1, readI32(b + 1)), h = std::max(1, readI32(b + 5));
            const double scale = readF64(b + 9);
            const bool rescaled = scale > 0.25 && scale < 8 && scale != v.scale;
            v.width = w, v.height = h;
            if (rescaled) v.scale = scale;
            RemoteWindow* window = p.windowOf(viewer);
            if (window == nullptr || !window->onEvent) return;
            if (rescaled) {
                RawEvent s;
                s.kind = RawEvent::Scale;
                s.scale = scale;
                window->onEvent(s);
            }
            e.kind = RawEvent::Resize;
            e.width = w, e.height = h;
            break;
        }
        case kState:
            if (n < 2) return;
            e.kind = RawEvent::State;
            e.state = b[1];
            v.state = b[1];
            break;
        case kRate: {
            // The screen's rate, measured by the page (the hello's is a guess): what Game paces by.
            if (n < 9) return;
            const double rate = readF64(b + 1);
            if (rate >= 20 && rate <= 500) v.rate = rate;
            return;
        }
        default:
            return;
    }
    RemoteWindow* window = p.windowOf(viewer);
    if (window != nullptr && window->onEvent) window->onEvent(e);
}

void closeViewer(RemotePlatform& p, int viewer) {
    auto found = p.viewers.find(viewer);
    if (found == p.viewers.end() || !found->second.alive) return;
    found->second.alive = false;
    recorderRemoveViewer(viewer);
    soundWent(viewer);
    if (viewer != p.first && p.onViewer) p.onViewer(viewer, false);
    // Its windows are asked to close, as the user's closing a window would.
    for (RemoteWindow* w : std::vector<RemoteWindow*>(p.windows))
        if (w->viewerId() == viewer && w->onEvent) {
            RawEvent e;
            e.kind = RawEvent::Close;
            w->onEvent(e);
        }
}

void RemotePlatform::take(const Message& m) {
    switch (m.kind) {
        case kJoin: {
            if (m.body.size() < 24 || viewers.count(m.viewer) != 0) return;
            const auto* b = reinterpret_cast<const uint8_t*>(m.body.data());
            Viewer& v = viewers[m.viewer];
            v.width = std::max(1, readI32(b)), v.height = std::max(1, readI32(b + 4));
            v.scale = readF64(b + 8), v.rate = readF64(b + 16);
            if (!(v.scale > 0.25 && v.scale < 8)) v.scale = 1;
            if (!(v.rate >= 20 && v.rate <= 500)) v.rate = 60;
            recorderAddViewer(m.viewer);
            soundCame(m.viewer);
            if (onViewer) onViewer(m.viewer, true);
            return;
        }
        case kLeft:
            closeViewer(*this, m.viewer);
            return;
        case kInput:
            deliverInput(*this, m.viewer, m.body);
            return;
        case kPads: {
            const auto* b = reinterpret_cast<const uint8_t*>(m.body.data());
            size_t at = 1;
            if (m.body.empty()) return;
            std::vector<PadState>& pads = viewers[m.viewer].pads;
            pads.assign(kPadPlaces, PadState());
            for (int i = 0; i < b[0]; i++) {
                if (at + 3 > m.body.size()) break;
                const int place = b[at];
                const bool connected = b[at + 1] != 0;
                const size_t nameLength = b[at + 2];
                at += 3;
                if (at + nameLength + 4 + 24 > m.body.size()) break;
                PadState s;
                s.connected = connected;
                s.name.assign(m.body.data() + at, nameLength);
                at += nameLength;
                s.buttons = readU32(b + at);
                at += 4;
                for (int a = 0; a < kPadAxes; a++, at += 4) s.axes[a] = readF32(b + at);
                if (place >= 0 && place < kPadPlaces) pads[static_cast<size_t>(place)] = s;
            }
            return;
        }
        case kPageError:
            std::fprintf(stderr, "ff serve: viewer %d's page: %s\n", m.viewer, m.body.c_str());
            return;
        case 0xFD:  // a window of the viewer's shown
            for (RemoteWindow* w : std::vector<RemoteWindow*>(windows))
                if (w->viewerId() == m.viewer && w->visible() && w->onExpose) w->onExpose();
            return;
        case 0xFF: {  // postForTest("close")
            RemoteWindow* w = windowOf(m.viewer);
            if (w != nullptr && w->onEvent) {
                RawEvent e;
                e.kind = RawEvent::Close;
                w->onEvent(e);
            }
            return;
        }
        case 0xFE: {  // the server has gone
            std::vector<int> all;
            for (const auto& [id, v] : viewers) all.push_back(id);
            for (int id : all) closeViewer(*this, id);
            return;
        }
        default:
            return;
    }
}

Platform* makeRemote(std::string& error) {
    auto* p = new RemotePlatform();  // lives as long as the program
    if (!p->start(error)) {
        delete p;
        return nullptr;
    }
    thePlatform = p;
    return p;
}

// ---- The game's sound, played by the pages ----
//
// The mixer here mixes as it would for a sound card, so that what the game reads of a voice (playing,
// where in its clip) stays right, but what it makes goes nowhere. Each thing the game asks of it is
// told to the pages (mixer.h, Told) with the time it was asked, and each clip goes to them once, a
// piece at a time, the smallest clip first: the pages play it all by WebAudio (Page.ww). Drift's
// sound went as samples, some 190 KB a second; so, its clips once (some 2 MB, mostly its music) and
// then some hundreds of bytes a second. A page that comes later is told all there is (soundCame).
using ::frostfang::sound::Clip;
using ::frostfang::sound::Told;
using ::frostfang::sound::VoiceStart;

constexpr size_t kClipPiece = 8192;  // a clip's bytes go in pieces of this, one every 10 ms

struct SoundPages {
    std::mutex lock;
    const std::chrono::steady_clock::time_point zero = std::chrono::steady_clock::now();
    std::string pending;  // ops for every page, sent at the next block
    struct KeptClip {
        std::weak_ptr<const Clip> clip;
        uint32_t id = 0;
        std::shared_ptr<const std::string> bytes;  // as the pages are sent them
        int channels = 1, rate = 48000;
        double frames = 0;
        uint8_t form = 0;
    };
    std::map<const Clip*, KeptClip> clips;
    uint32_t nextClip = 1;
    struct Upload {
        int viewer = 0;  // 0: every page
        uint32_t id = 0;
        std::shared_ptr<const std::string> bytes;
        size_t at = 0;
    };
    std::vector<Upload> uploads;
    struct KeptVoice {
        uint32_t clip = 0;
        VoiceStart start;
        double volume = 1, pan = 0, pitch = 1;
    };
    std::map<int64_t, KeptVoice> voices;
    struct KeptBus {
        bool used = false;
        int parent = 0;
        double volume = 1;
        bool paused = false;
    };
    KeptBus buses[::frostfang::sound::Mixer::kBuses];
    double listener[6] = {0, 0, 0, 1, 0, 0};
    std::map<int, std::array<double, 6>> listenerOf;  // a viewer's own, where the game gave one
    std::map<int, std::map<int, double>> heardOf;      // how loud a viewer hears each bus, where told
    std::map<int, std::string> pendingOf;              // ops for one page, sent at the next block
    int blocks = 0;
    SoundPages() {
        buses[0].used = buses[1].used = true;
        buses[1].volume = 0;
    }
    double now() const { return std::chrono::duration<double>(std::chrono::steady_clock::now() - zero).count(); }
};
SoundPages& soundPages() {
    static SoundPages* s = new SoundPages();  // lives as long as the program (the mixing thread outlives statics)
    return *s;
}

struct SoundOut {
    std::string& b;
    void u8(uint32_t v) { b.push_back(static_cast<char>(v & 0xFF)); }
    void u32(uint32_t v) {
        for (int i = 0; i < 4; i++) u8(v >> (8 * i));
    }
    void f32(double v) {
        const float f = static_cast<float>(v);
        uint32_t x;
        std::memcpy(&x, &f, 4);
        u32(x);
    }
    void f64(double v) {
        uint64_t x;
        std::memcpy(&x, &v, 8);
        for (int i = 0; i < 8; i++) u8(static_cast<uint32_t>(x >> (8 * i)));
    }
    // An op about a voice: its kind, the time, the voice (its place and generation).
    void voiceOp(SoundOp op, double time, int64_t voice) {
        u8(op);
        f64(time);
        u32(static_cast<uint32_t>(voice & 0xFFFF));
        u32(static_cast<uint32_t>(voice >> 16));
    }
    void clipBegin(const SoundPages::KeptClip& k) {
        u8(kSoundClip);
        u32(k.id);
        u8(static_cast<uint32_t>(k.channels));
        u32(static_cast<uint32_t>(k.rate));
        f64(k.frames);
        u8(k.form);
        u32(static_cast<uint32_t>(k.bytes->size()));
    }
    void play(double time, int64_t voice, const SoundPages::KeptVoice& v, double offset) {
        const VoiceStart& st = v.start;
        voiceOp(kSoundPlay, time, voice);
        u32(v.clip);
        u8(static_cast<uint32_t>(st.bus));
        f32(v.volume), f32(v.pan), f32(v.pitch);
        u8((st.loop ? 1u : 0u) | (st.paused ? 2u : 0u) | (st.placed ? 4u : 0u));
        f64(static_cast<double>(st.loopStart)), f64(static_cast<double>(st.loopEnd));
        f32(st.x), f32(st.y), f32(st.z), f32(st.near), f32(st.far);
        f64(offset);
    }
};

// The clip's number for the pages; a clip not sent yet is begun (in `o`) and its bytes queued.
uint32_t keepClip(SoundPages& s, SoundOut& o, const std::shared_ptr<const Clip>& clip) {
    auto found = s.clips.find(clip.get());
    if (found != s.clips.end() && !found->second.clip.expired()) return found->second.id;
    SoundPages::KeptClip k;
    k.clip = clip;
    k.id = s.nextClip++;
    k.channels = clip->channels;
    k.rate = clip->rate;
    k.frames = static_cast<double>(clip->frames);
    auto bytes = std::make_shared<std::string>();
    if (clip->streamed()) {
        k.form = kSoundOgg;  // Ogg Vorbis as it is; the page's browser decodes it
        bytes->assign(clip->ogg->begin(), clip->ogg->end());
    } else {
        k.form = kSoundSamples;  // 16-bit, interleaved
        bytes->resize(clip->samples.size() * 2);
        for (size_t i = 0; i < clip->samples.size(); i++) {
            const int16_t v = static_cast<int16_t>(std::lround(std::clamp(clip->samples[i], -1.0f, 1.0f) * 32767.0f));
            (*bytes)[2 * i] = static_cast<char>(v & 0xFF);
            (*bytes)[2 * i + 1] = static_cast<char>((v >> 8) & 0xFF);
        }
    }
    k.bytes = std::move(bytes);
    o.clipBegin(k);
    s.uploads.push_back(SoundPages::Upload{0, k.id, k.bytes, 0});
    s.clips[clip.get()] = k;
    return k.id;
}

// What the game asked of the mixer, told to every page; what changes nothing (a volume set to what it
// is, the listener where it is) is not.
void soundTold(const Told& t) {
    SoundPages& s = soundPages();
    std::lock_guard<std::mutex> hold(s.lock);
    SoundOut o{s.pending};
    const double time = s.now();
    auto kept = s.voices.find(t.voice);
    SoundPages::KeptVoice* v = kept != s.voices.end() ? &kept->second : nullptr;
    switch (t.kind) {
        case Told::Play: {
            if (t.clip == nullptr || !*t.clip || t.start == nullptr) return;
            SoundPages::KeptVoice nv;
            nv.clip = keepClip(s, o, *t.clip);
            nv.start = *t.start;
            nv.start.bus = std::clamp(nv.start.bus, 0, ::frostfang::sound::Mixer::kBuses - 1);
            nv.volume = std::max(0.0, nv.start.volume);
            nv.pan = std::clamp(nv.start.pan, -1.0, 1.0);
            nv.pitch = std::clamp(nv.start.pitch, 1.0 / 16, 16.0);
            nv.start.near = std::max(0.0, nv.start.near);
            nv.start.far = std::max(nv.start.near + 1e-9, nv.start.far);
            s.voices[t.voice] = nv;
            o.play(time, t.voice, nv, 0);
            return;
        }
        case Told::Volume:
            if (v != nullptr && t.b <= 0 && !t.flag && v->volume == t.a) return;
            if (v != nullptr) v->volume = t.a;
            o.voiceOp(kSoundVolume, time, t.voice);
            o.f32(t.a), o.f32(t.b), o.u8(t.flag ? 1 : 0);
            if (t.flag && t.b <= 0) s.voices.erase(t.voice);
            return;
        case Told::Pan:
            if (v != nullptr && v->pan == t.a) return;
            if (v != nullptr) v->pan = t.a;
            o.voiceOp(kSoundPan, time, t.voice);
            o.f32(t.a);
            return;
        case Told::Pitch:
            if (v != nullptr && v->pitch == t.a) return;
            if (v != nullptr) v->pitch = t.a;
            o.voiceOp(kSoundPitch, time, t.voice);
            o.f32(t.a);
            return;
        case Told::Place:
            if (v != nullptr && v->start.x == t.a && v->start.y == t.b && v->start.z == t.c) return;
            if (v != nullptr) v->start.x = t.a, v->start.y = t.b, v->start.z = t.c;
            o.voiceOp(kSoundPlace, time, t.voice);
            o.f32(t.a), o.f32(t.b), o.f32(t.c);
            return;
        case Told::Range:
            if (v != nullptr && v->start.near == t.a && v->start.far == t.b) return;
            if (v != nullptr) v->start.near = t.a, v->start.far = t.b;
            o.voiceOp(kSoundRange, time, t.voice);
            o.f32(t.a), o.f32(t.b);
            return;
        case Told::Pause:
            if (v != nullptr) v->start.paused = t.flag;
            o.voiceOp(kSoundPause, time, t.voice);
            o.u8(t.flag ? 1 : 0);
            return;
        case Told::Stop:
            s.voices.erase(t.voice);
            o.voiceOp(kSoundStop, time, t.voice);
            return;
        case Told::BusMake:
            if (t.bus < 0 || t.bus >= ::frostfang::sound::Mixer::kBuses) return;
            s.buses[t.bus] = SoundPages::KeptBus{true, static_cast<int>(t.a), 1, false};
            o.u8(kSoundBusMake), o.f64(time), o.u8(static_cast<uint32_t>(t.bus)), o.u8(static_cast<uint32_t>(t.a));
            return;
        case Told::BusVolume: {
            if (t.bus < 0 || t.bus >= ::frostfang::sound::Mixer::kBuses) return;
            SoundPages::KeptBus& b = s.buses[t.bus];
            if (t.b <= 0 && b.volume == t.a) return;
            b.volume = t.a;
            o.u8(kSoundBusVolume), o.f64(time), o.u8(static_cast<uint32_t>(t.bus)), o.f32(t.a), o.f32(t.b);
            return;
        }
        case Told::BusPause:
            if (t.bus < 0 || t.bus >= ::frostfang::sound::Mixer::kBuses) return;
            s.buses[t.bus].paused = t.flag;
            o.u8(kSoundBusPause), o.f64(time), o.u8(static_cast<uint32_t>(t.bus)), o.u8(t.flag ? 1 : 0);
            return;
        case Told::Listener: {
            const double l[6] = {t.a, t.b, t.c, t.d, t.e, t.f};
            if (std::equal(l, l + 6, s.listener)) return;
            std::copy(l, l + 6, s.listener);
            o.u8(kSoundListener), o.f64(time);
            for (double x : l) o.f32(x);
            return;
        }
        case Told::ListenerOf: {
            const int viewer = static_cast<int>(t.voice);
            const std::array<double, 6> l = {t.a, t.b, t.c, t.d, t.e, t.f};
            auto had = s.listenerOf.find(viewer);
            if (had != s.listenerOf.end() && had->second == l) return;
            s.listenerOf[viewer] = l;
            SoundOut mine{s.pendingOf[viewer]};
            mine.u8(kSoundListenerOwn), mine.f64(time);
            for (double x : l) mine.f32(x);
            return;
        }
        case Told::BusHeard:  // the one listener's, not served: never told
            return;
        case Told::BusHeardOf: {
            if (t.bus < 0 || t.bus >= ::frostfang::sound::Mixer::kBuses) return;
            const int viewer = static_cast<int>(t.voice);
            auto& heard = s.heardOf[viewer];
            auto had = heard.find(t.bus);
            if (had != heard.end() && had->second == t.a) return;
            heard[t.bus] = t.a;
            SoundOut mine{s.pendingOf[viewer]};
            mine.u8(kSoundBusHeard), mine.f64(time), mine.u8(static_cast<uint32_t>(t.bus)), mine.f32(t.a);
            return;
        }
    }
}

// Each block of 10 ms the mixer makes (it goes nowhere): what was asked since the last, to every
// page, and a piece of a clip, the smallest first.
void soundToPages(const float*, int) {
    SoundPages& s = soundPages();
    std::lock_guard<std::mutex> hold(s.lock);
    if (thePlatform == nullptr) return;
    if (++s.blocks % 100 == 0) {  // once a second: voices ended, clips let go of
        if (!s.voices.empty()) {
            ::frostfang::sound::Mixer& m = ::frostfang::sound::mixer();
            for (auto it = s.voices.begin(); it != s.voices.end();) it = m.state(it->first) == 0 ? s.voices.erase(it) : std::next(it);
        }
        SoundOut o{s.pending};
        for (auto it = s.clips.begin(); it != s.clips.end();) {
            if (!it->second.clip.expired()) {
                ++it;
                continue;
            }
            const uint32_t id = it->second.id;
            o.u8(kSoundForget), o.u32(id);
            s.uploads.erase(std::remove_if(s.uploads.begin(), s.uploads.end(), [&](const SoundPages::Upload& u) { return u.id == id; }), s.uploads.end());
            it = s.clips.erase(it);
        }
    }
    if (!s.pending.empty()) {
        thePlatform->link.send(0, kAudio, s.pending);
        s.pending.clear();
    }
    for (auto& [viewer, ops] : s.pendingOf) {
        if (ops.empty()) continue;
        thePlatform->link.send(viewer, kAudio, ops);
        ops.clear();
    }
    if (s.uploads.empty()) return;
    auto u = std::min_element(s.uploads.begin(), s.uploads.end(), [](const SoundPages::Upload& a, const SoundPages::Upload& b) { return a.bytes->size() < b.bytes->size(); });
    const size_t n = std::min(kClipPiece, u->bytes->size() - u->at);
    std::string piece;
    SoundOut o{piece};
    o.u8(kSoundClipBytes), o.u32(u->id), o.u32(static_cast<uint32_t>(u->at)), o.u32(static_cast<uint32_t>(n));
    piece.append(*u->bytes, u->at, n);
    thePlatform->link.send(u->viewer, kAudio, piece);
    u->at += n;
    if (u->at >= u->bytes->size()) s.uploads.erase(u);
}

// A page come: all there is, to it alone: the clips (their bytes to follow), the buses, the listener,
// and the voices playing, each from where it is.
void soundCame(int viewer) {
    SoundPages& s = soundPages();
    std::lock_guard<std::mutex> hold(s.lock);
    if (thePlatform == nullptr) return;
    if (!s.pending.empty()) {  // what every page has been told goes first
        thePlatform->link.send(0, kAudio, s.pending);
        s.pending.clear();
    }
    std::string b;
    SoundOut o{b};
    const double time = s.now();
    std::vector<const SoundPages::KeptClip*> live;
    for (const auto& [at, k] : s.clips)
        if (!k.clip.expired()) live.push_back(&k);
    std::sort(live.begin(), live.end(), [](auto* x, auto* y) { return x->bytes->size() < y->bytes->size(); });
    for (const SoundPages::KeptClip* k : live) {
        o.clipBegin(*k);
        s.uploads.push_back(SoundPages::Upload{viewer, k->id, k->bytes, 0});
    }
    for (int i = 0; i < ::frostfang::sound::Mixer::kBuses; i++) {
        const SoundPages::KeptBus& bus = s.buses[i];
        if (!bus.used) continue;
        if (i >= 2) o.u8(kSoundBusMake), o.f64(time), o.u8(static_cast<uint32_t>(i)), o.u8(static_cast<uint32_t>(bus.parent));
        o.u8(kSoundBusVolume), o.f64(time), o.u8(static_cast<uint32_t>(i)), o.f32(bus.volume), o.f32(0);
        if (bus.paused) o.u8(kSoundBusPause), o.f64(time), o.u8(static_cast<uint32_t>(i)), o.u8(1);
    }
    o.u8(kSoundListener), o.f64(time);
    for (double x : s.listener) o.f32(x);
    auto own = s.listenerOf.find(viewer);
    if (own != s.listenerOf.end()) {
        o.u8(kSoundListenerOwn), o.f64(time);
        for (double x : own->second) o.f32(x);
    }
    auto heard = s.heardOf.find(viewer);
    if (heard != s.heardOf.end())
        for (const auto& [bus, level] : heard->second) o.u8(kSoundBusHeard), o.f64(time), o.u8(static_cast<uint32_t>(bus)), o.f32(level);
    s.pendingOf.erase(viewer);  // all it was to be told is in this
    if (!s.voices.empty()) {
        ::frostfang::sound::Mixer& m = ::frostfang::sound::mixer();
        for (const auto& [voice, kv] : s.voices) {
            if (m.state(voice) == 0) continue;
            o.play(time, voice, kv, m.seconds(voice));
        }
    }
    thePlatform->link.send(viewer, kAudio, b);
}

void soundWent(int viewer) {
    SoundPages& s = soundPages();
    std::lock_guard<std::mutex> hold(s.lock);
    s.uploads.erase(std::remove_if(s.uploads.begin(), s.uploads.end(), [&](const SoundPages::Upload& u) { return u.viewer == viewer; }), s.uploads.end());
    s.listenerOf.erase(viewer);
    s.heardOf.erase(viewer);
    s.pendingOf.erase(viewer);
}

// The controllers of the pages: the first viewer's, then each other's in turn, in the places left.
void padsOfPages(std::vector<PadState>& pads) {
    pads.assign(kPadPlaces, PadState());
    if (thePlatform == nullptr) return;
    size_t place = 0;
    for (const auto& [id, v] : thePlatform->viewers) {
        if (!v.alive) continue;
        for (const PadState& s : v.pads)
            if (s.connected && place < pads.size()) pads[place++] = s;
    }
}

}  // namespace

bool servedHere() { return thePlatform != nullptr; }

}  // namespace ww::frostfang::serve

namespace ww {

// ff.exe alone, where its part .wwr is (src/run.cpp): when started by `ff serve`, Jade's windows are
// the browsers'. Nothing of it is a native of its own.
void registerFrostfangServe(VM&) {
    static bool done = false;
    if (done || std::getenv("FF_SERVED") == nullptr) return;
    done = true;
    jade::Platform::setOverride(frostfang::serve::makeRemote);
    ::frostfang::sound::setRemote(frostfang::serve::soundToPages);
    ::frostfang::sound::setTold(frostfang::serve::soundTold);
    frostfang::setPadsSource(frostfang::serve::padsOfPages);
}

}  // namespace ww
