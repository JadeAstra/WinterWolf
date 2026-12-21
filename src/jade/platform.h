// Jade's native layer: the part written once for each system.
//
// A window with an OpenGL context to draw in, the events the system sends it, the pointer's
// shape, the clipboard, and waiting. Everything above this file (drawing, text, the toolkit
// itself) is the same code everywhere, so running on another system means writing this
// interface again for it and nothing else. platform_win.cpp is the one for Windows.
//
// Sizes and positions here are in device pixels, the screen's own. A window says how many
// of them make one of the layout's units (its scale: 1, 1.25, 1.5, 2).
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ww::jade {

// The physical keys, in the order of the toolkit's KeyCode. The names are in keyName().
enum class Key : int {
    A, B, C, D, E, F, G, H, I, J, K, L, M, N, O, P, Q, R, S, T, U, V, W, X, Y, Z,
    Digit0, Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9,
    F1, F2, F3, F4, F5, F6, F7, F8, F9, F10, F11, F12, F13, F14, F15, F16, F17, F18, F19, F20, F21, F22, F23, F24, F25,
    Space, Apostrophe, Comma, Minus, Period, Slash, Semicolon, Equal, LeftBracket, Backslash, RightBracket, GraveAccent,
    Escape, Enter, Tab, Backspace, Insert, Delete, Right, Left, Down, Up, PageUp, PageDown, Home, End,
    CapsLock, ScrollLock, NumLock, PrintScreen, Pause, Menu,
    Numpad0, Numpad1, Numpad2, Numpad3, Numpad4, Numpad5, Numpad6, Numpad7, Numpad8, Numpad9,
    NumpadDecimal, NumpadDivide, NumpadMultiply, NumpadSubtract, NumpadAdd, NumpadEnter, NumpadEqual,
    ShiftLeft, ControlLeft, AltLeft, MetaLeft, ShiftRight, ControlRight, AltRight, MetaRight,
    Unknown,
};

// The name a key has in the toolkit: "a", "digit0", "pageUp", "shiftLeft", "unknown".
const char* keyName(Key key);
// The key of that name; Unknown if there is none.
Key keyNamed(const std::string& name);

enum Modifier : int { kShift = 1, kControl = 2, kAlt = 4, kMeta = 8 };

// What the system reports about a window, as it happens and with nothing decided: which
// widget a press belongs to, what a double click is and when a key repeats are the
// toolkit's business.
struct RawEvent {
    enum Kind {
        PointerMove,   // x, y; buttons (bit 0 left, 1 right, 2 middle, 3 back, 4 forward); modifiers
        PointerDown,   // x, y; button (0 left, 1 right, 2 middle, 3 back, 4 forward); modifiers
        PointerUp,
        PointerLeave,  // the pointer has left the window
        Wheel,         // x, y; dx, dy in notches (one click of a wheel is 1; up and left are positive)
        KeyDown,       // key; letter (what the key types in the keyboard's layout, upper case, or 0); modifiers; repeat
        KeyUp,
        Text,          // text: what was typed, after the layout and any composing
        // An input method's text, not typed yet (only while showsComposing): text, all it now is,
        // empty when it is done or given up (what it became comes as Text, before or after);
        // caret, and the part it is choosing for (from, to; the same where there is none), counted
        // in characters.
        Compose,
        Focus,         // on: the window has the keyboard, or has lost it
        Resize,        // width, height of what can be drawn on
        Scale,         // scale: the window is now on a screen of another density
        Close,         // the user asked for the window to close; nothing has been closed
        FilesDropped,  // files; x, y
        // Over a title bar the program draws itself (PlatformWindow::clientFrame), in device pixels
        // from the outer corner of all it draws: x, y; button; buttons; modifiers.
        FrameMove,
        FrameDown,
        FrameUp,
        FrameLeave,
        State,         // state: what the window now is (kMaximized and the rest)
    };
    Kind kind = PointerMove;
    int x = 0, y = 0;
    int button = 0, buttons = 0, modifiers = 0;
    double dx = 0, dy = 0;
    Key key = Key::Unknown;
    uint32_t letter = 0;
    bool repeat = false, on = false;
    int width = 0, height = 0;
    double scale = 1;
    std::string text;
    int caret = 0, from = 0, to = 0;
    std::vector<std::string> files;
    int state = 0;
    // PointerDown: the count a made-up press says it is (a test's double click, 2); the system's
    // say 0, and the toolkit counts them by time.
    int clicks = 0;
};

// A window's state as the system says it (RawEvent::State, PlatformWindow::frameState).
const int kMaximized = 1, kFullscreen = 2, kTiled = 4, kActivated = 8;
// What a title bar the program draws itself asks of the system (PlatformWindow::frameAction).
enum class FrameAction : int { Move = 1, ToggleMaximized = 2, Minimize = 3, Menu = 4 };

// One entry of a tray icon's menu (Platform::trayMenu), in the order shown: `id` what choosing it
// says, 1 and on; `parent` the id of the submenu it is in, 0 for the menu itself; kind 0 an item,
// 1 an item with a tick, 2 a line between, 3 a submenu.
struct TrayMenuItem {
    int id = 0;
    int parent = 0;
    int kind = 0;
    std::string label;
    bool enabled = true;
    bool checked = false;
};

// The shapes a pointer can take, in the order of the toolkit's CursorKind.
enum class Cursor : int { Default, ResizeH, ResizeV, Text, Hand, Move, ResizeNwse, ResizeNesw, Crosshair };
enum class PointerMode : int { Normal, Hidden, Locked };

struct WindowSettings {
    std::string title;
    int width = 900, height = 640;  // of what can be drawn on, in layout units
    bool resizable = true;
    bool dialog = false;            // no minimise or maximise buttons
    double scale = 0;               // 0: the screen's own. Anything else is for tests.
    // Served to browsers (Frostfang, plans/browser-plan.html, part W1): the viewer whose canvas the
    // window is; 0 for the one the program was started for. Nothing elsewhere.
    int viewer = 0;
};

class PlatformWindow {
public:
    virtual ~PlatformWindow() = default;

    // Where events go. Called on the thread that pumps events, and for a resize from inside
    // the system's own loop while an edge is being dragged.
    std::function<void(const RawEvent&)> onEvent;
    // Asked when the system wants the window's picture again (it was uncovered, or resized).
    std::function<void()> onExpose;

    virtual void show() = 0;
    virtual void hide() = 0;
    virtual bool visible() const = 0;
    virtual void setTitle(const std::string& title) = 0;
    // What can be drawn on, in device pixels.
    virtual int width() const = 0;
    virtual int height() const = 0;
    virtual void setSize(int width, int height) = 0;
    // The window's outer corner on the screen.
    virtual void position(int& x, int& y) const = 0;
    virtual void setPosition(int x, int y) = 0;
    // Limits on what can be drawn on; 0 for none.
    virtual void setLimits(int minWidth, int minHeight, int maxWidth, int maxHeight) = 0;
    virtual void setResizable(bool resizable) = 0;
    virtual void toFront() = 0;
    virtual void requestAttention() = 0;
    // Gives the window to another owner (null for none): the system destroys owned windows with
    // their owner, so those of a window closing are handed on first.
    virtual void setOwner(PlatformWindow* owner) = 0;
    virtual double scale() const = 0;
    virtual bool focused() const = 0;
    // Pictures for the title bar and the task bar: red, green, blue, alpha, four bytes a pixel.
    virtual void setIcon(const std::vector<uint8_t>& rgba, int width, int height) = 0;

    // Input methods (Chinese, Japanese, Korean and others, made of several keys to a character).
    // `shows`: something that shows the text being composed itself has the keyboard, so it comes as
    // Compose events and the system shows none of its own; else the system's way, as it is for a
    // window told nothing (Windows: a small window of the method's; Wayland: no input method). The
    // place is the caret's, in device pixels of what can be drawn on: the list to choose from opens
    // beside it. stopComposing gives up what is being composed; it types nothing.
    virtual void setComposing(bool shows, int x, int y, int height) { (void)shows; (void)x; (void)y; (void)height; }
    virtual void stopComposing() {}

    virtual void setCursor(Cursor cursor) = 0;
    virtual void setPointerMode(PointerMode mode) = 0;

    // For tests: puts a message in the window's queue as the system would, to be handled
    // when events are next pumped. "moveBegan" and "moveEnded" are what the system says
    // around a drag of the title bar or an edge; "close" is a request to close. "compose:" and
    // "commit:" are an input method's text and "methodKey" a key it took, as its messages bring
    // them (Windows alone).
    virtual void postForTest(const std::string& what) = 0;

    // Drawing: the one OpenGL context made current on this window, and its picture shown.
    virtual bool makeCurrent() = 0;
    virtual void swapBuffers() = 0;

    // Where the system draws no title bar or edges for the window (GNOME, and WSLg): the program
    // draws them, around what can be drawn on, as a frame of `bar` units above it and `shadow`
    // units of shadow around (the edges dragged to resize it, gone while it is maximised or
    // tiled). The window is then outerWidth() by outerHeight() device pixels, what can be drawn
    // on at contentOffset() in it; pointer events over the bar come as Frame events, over the
    // shadow they resize the window. Nothing of this where the system decorates the window.
    virtual bool clientFrame() const { return false; }
    // The title bar the system draws, dark or light, to go with the program's own theme (Windows).
    virtual void setDarkFrame(bool dark) { (void)dark; }
    virtual void setFrame(int bar, int shadow) { (void)bar; (void)shadow; }
    virtual int outerWidth() const { return width(); }
    virtual int outerHeight() const { return height(); }
    virtual void contentOffset(int& x, int& y) const { x = y = 0; }
    virtual int frameState() const { return 0; }
    // `x`, `y` (for Menu): device pixels from the outer corner.
    virtual void frameAction(FrameAction action, int x, int y) { (void)action; (void)x; (void)y; }

    // For a game's frame (Frostfang, part E1). Full screen: the window over the whole of the
    // screen it is on, with nothing of a frame, or back as it was. How often that screen shows a
    // new picture, in times a second; 0 where it cannot be told. Whether swapBuffers() waits for
    // that (Windows: yes; Wayland: no, a hidden window would wait for ever there), so that a game
    // paces itself where it does not.
    virtual void setFullscreen(bool on) { (void)on; }
    virtual double refreshRate() const { return 0; }
    virtual bool swapWaits() const { return false; }

    // Served to browsers (Frostfang, plans/browser-plan.html, part W1), and nothing elsewhere: the
    // surface the window's picture is drawn on (Jade's, given once it is made), so that drawing on it
    // goes to the window's viewer alone; whether the viewer's page is ready for another frame (it has
    // fewer than two still to draw); and which viewer the window is (0 for a window of the system's).
    // tellPage: a line of JSON for the viewer's page alone (a game's own word to it: back to the lobby,
    // the touch buttons it shows); false for a window of the system's, which has no page.
    virtual void setSurface(int surface) { (void)surface; }
    virtual bool readyForFrame() const { return true; }
    virtual int viewerNumber() const { return 0; }
    virtual bool tellPage(const std::string& json) { (void)json; return false; }
};

class Platform {
public:
    // The system this program runs on. Null, with `error`, if it has no windows to offer
    // (no display, or OpenGL 3.3 is missing).
    static Platform* get(std::string& error);

    virtual ~Platform() = default;

    // A window, hidden until shown. `owner` (may be null) is the window it belongs to and
    // stays in front of. Null, with `error`, if it cannot be made.
    virtual std::unique_ptr<PlatformWindow> createWindow(const WindowSettings& settings, PlatformWindow* owner, std::string& error) = 0;

    // The OpenGL context made current with no window, for drawing into pictures.
    virtual bool makeCurrentOffscreen() = 0;

    // Handles every event that is waiting, calling the windows' onEvent.
    virtual void pumpEvents() = 0;
    // Waits for an event, or wake(), for at most `millis` (-1: for as long as it takes).
    virtual void waitEvents(int64_t millis) = 0;
    // Ends a waitEvents() going on in the pumping thread. May be called from any thread.
    virtual void wake() = 0;
    // Waits for an event, or wake(), until the steady clock (std::chrono::steady_clock) reads
    // `nanos`: to the fraction of a millisecond, as a game's frame is paced (Frostfang).
    virtual void waitUntil(int64_t nanos) = 0;
    // While the system runs a loop of its own (an edge or the title bar being dragged), it
    // calls this now and then so that the program's timers go on.
    std::function<void()> onIdle;
    // Called, on the thread that pumps events, when the user has made the system light or dark,
    // or chosen another accent colour.
    std::function<void()> onAppearanceChanged;

    // The clipboard, in MIME types on every system (o-snips-clipboard): "text/plain;charset=utf-8"
    // (UTF-8, as every program's text is turned into), "text/html" (a fragment of HTML, UTF-8),
    // "image/png", "image/bmp" (a whole BMP file), and any other the system names, by that name
    // ("text/rtf", or on Windows a registered format's name), its bytes as they are. Windows'
    // own formats are turned into these and back: CF_UNICODETEXT, CF_HTML with its header,
    // "PNG", and CF_DIB with a BMP file's header. What it holds now, in the order the program that
    // put it there gave; one of them, false where it holds no such; and several put there at once,
    // in place of what it held.
    // An icon in the system's tray with a tooltip and a menu for a right click, and the
    // notifications a program shows (o-snips-tray). Windows: the notification area
    // (Shell_NotifyIcon), its notifications a balloon from the icon, which Windows 10 and 11 show
    // as a toast. Linux: a StatusNotifierItem over D-Bus, shown by KDE, and by GNOME with its
    // AppIndicator extension; its notifications the desktop's (org.freedesktop.Notifications),
    // which every desktop shows. The picture is red, green, blue and alpha, four bytes a pixel,
    // rows top first. trayCreate gives the icon's number, `shown` false where the system has no
    // tray to show it in (its notifications still shown), or 0 with `error`. traySet with a width
    // of 0 keeps the picture. trayNotify gives the notification's number, or 0 with `error`.
    virtual int trayCreate(const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip, bool& shown, std::string& error) = 0;
    virtual void traySet(int tray, const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip) = 0;
    virtual void trayMenu(int tray, const std::vector<TrayMenuItem>& menu) = 0;
    virtual int trayNotify(int tray, const std::string& title, const std::string& message, std::string& error) = 0;
    virtual void trayRemove(int tray) = 0;
    // The size in pixels a tray's picture is shown at, which a program's is best made at.
    virtual int trayIconSize() = 0;
    // What the user did, on the thread that pumps events: kind 0 the icon clicked, 1 an entry of
    // its menu chosen (`item` its id), 2 a notification clicked (`item` its number).
    std::function<void(int tray, int kind, int item)> onTray;

    virtual std::vector<std::string> clipboardTypes() = 0;
    virtual bool readClipboard(const std::string& type, std::string& data) = 0;
    virtual void writeClipboard(const std::vector<std::pair<std::string, std::string>>& items) = 0;

    // The system's dialog for a file to open (kind 0), to save to (1), or a folder (2), shown
    // and waited for on the calling thread, which need not be the one pumping events; in front
    // of `owner` (may be null). `filters` are (what they are, "*.txt;*.md") pairs; `startDir` and
    // `name` may be empty. True with `path` set when something was chosen, false when the
    // dialog was cancelled; false with `error` set when it could not be shown (M8).
    virtual bool chooseFile(int kind, const std::string& title, const std::vector<std::pair<std::string, std::string>>& filters,
                            const std::string& startDir, const std::string& name, PlatformWindow* owner, std::string& path, std::string& error) = 0;

    // How long, in milliseconds, two presses may be apart and still be a double click.
    virtual int doubleClickTime() = 0;
    // The scale of the main screen.
    virtual double screenScale() = 0;

    // Served to browsers (Frostfang, plans/browser-plan.html, part W1): in place of the system's, the
    // window system `make` gives, from the first get() on; ff sets it before any window is asked for.
    // remote() says it is so. drawingInto: the surface drawing goes onto now (Renderer::setTarget),
    // so that what is drawn on a window's surface goes to its viewer alone. shareViewers: the program
    // takes every browser that opens the page (Game.served); onViewer, a viewer come (true) or gone,
    // on the thread that pumps events, but for the one the program was started for.
    static void setOverride(Platform* (*make)(std::string& error));
    virtual bool remote() const { return false; }
    virtual void drawingInto(int surface) { (void)surface; }
    // `alone`: whether one viewer can play by itself (a lobby offers it a game of its own).
    virtual void shareViewers(bool alone) { (void)alone; }
    std::function<void(int viewer, bool joined)> onViewer;
};

}  // namespace ww::jade
