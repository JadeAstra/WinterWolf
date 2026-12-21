// Jade's native layer on Windows: see platform.h.
//
// A plain Win32 window class, a window procedure that turns Windows' messages into raw
// events, and one OpenGL 3.3 context that is made current on whichever window is being
// drawn. No library between this and the system.

#ifdef _WIN32

#include "gl.h"  // brings in windows.h

#include <delayimp.h>
#include <imm.h>
#include <objbase.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <windowsx.h>

#include <cstdlib>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <map>

#include "platform.h"

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::jade {

namespace {

std::wstring widen(const std::string& utf8) {
    if (utf8.empty()) return std::wstring();
    const int size = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(size), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), wide.data(), size);
    return wide;
}

std::string narrow(const wchar_t* wide, int length) {
    if (length <= 0) return std::string();
    const int size = WideCharToMultiByte(CP_UTF8, 0, wide, length, nullptr, 0, nullptr, nullptr);
    std::string utf8(static_cast<size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, wide, length, utf8.data(), size, nullptr, nullptr);
    return utf8;
}

const wchar_t* const kWindowClass = L"WinterWolfJadeWindow";
const UINT_PTR kIdleTimer = 1;

// ---- Keys ----

// Which key a message is about, by where the key is on the keyboard (its scan code), so
// that it is the same key whatever the layout: on a French keyboard the key that types "a"
// is Key::Q, and the letter that goes with the event says "A".
Key keyOf(WPARAM vk, LPARAM lParam) {
    const int scan = (lParam >> 16) & 0xFF;
    const bool extended = (lParam & (1 << 24)) != 0;

    // A few keys are told apart best by what Windows calls them.
    switch (vk) {
        case VK_PAUSE: return Key::Pause;
        case VK_NUMLOCK: return Key::NumLock;
        case VK_SNAPSHOT: return Key::PrintScreen;
        case VK_APPS: return Key::Menu;
        case VK_LWIN: return Key::MetaLeft;
        case VK_RWIN: return Key::MetaRight;
        default: break;
    }
    if (vk >= VK_F1 && vk <= VK_F24) return static_cast<Key>(static_cast<int>(Key::F1) + static_cast<int>(vk - VK_F1));

    if (extended) {
        switch (scan) {
            case 0x1C: return Key::NumpadEnter;
            case 0x1D: return Key::ControlRight;
            case 0x38: return Key::AltRight;
            case 0x35: return Key::NumpadDivide;
            case 0x52: return Key::Insert;
            case 0x53: return Key::Delete;
            case 0x4D: return Key::Right;
            case 0x4B: return Key::Left;
            case 0x50: return Key::Down;
            case 0x48: return Key::Up;
            case 0x49: return Key::PageUp;
            case 0x51: return Key::PageDown;
            case 0x47: return Key::Home;
            case 0x4F: return Key::End;
            default: break;
        }
    } else {
        static const struct {
            int scan;
            Key key;
        } table[] = {
            {0x1E, Key::A}, {0x30, Key::B}, {0x2E, Key::C}, {0x20, Key::D}, {0x12, Key::E}, {0x21, Key::F}, {0x22, Key::G}, {0x23, Key::H},
            {0x17, Key::I}, {0x24, Key::J}, {0x25, Key::K}, {0x26, Key::L}, {0x32, Key::M}, {0x31, Key::N}, {0x18, Key::O}, {0x19, Key::P},
            {0x10, Key::Q}, {0x13, Key::R}, {0x1F, Key::S}, {0x14, Key::T}, {0x16, Key::U}, {0x2F, Key::V}, {0x11, Key::W}, {0x2D, Key::X},
            {0x15, Key::Y}, {0x2C, Key::Z},
            {0x0B, Key::Digit0}, {0x02, Key::Digit1}, {0x03, Key::Digit2}, {0x04, Key::Digit3}, {0x05, Key::Digit4}, {0x06, Key::Digit5},
            {0x07, Key::Digit6}, {0x08, Key::Digit7}, {0x09, Key::Digit8}, {0x0A, Key::Digit9},
            {0x39, Key::Space}, {0x28, Key::Apostrophe}, {0x33, Key::Comma}, {0x0C, Key::Minus}, {0x34, Key::Period}, {0x35, Key::Slash},
            {0x27, Key::Semicolon}, {0x0D, Key::Equal}, {0x1A, Key::LeftBracket}, {0x2B, Key::Backslash}, {0x1B, Key::RightBracket},
            {0x29, Key::GraveAccent}, {0x01, Key::Escape}, {0x1C, Key::Enter}, {0x0F, Key::Tab}, {0x0E, Key::Backspace},
            {0x3A, Key::CapsLock}, {0x46, Key::ScrollLock},
            {0x52, Key::Numpad0}, {0x4F, Key::Numpad1}, {0x50, Key::Numpad2}, {0x51, Key::Numpad3}, {0x4B, Key::Numpad4}, {0x4C, Key::Numpad5},
            {0x4D, Key::Numpad6}, {0x47, Key::Numpad7}, {0x48, Key::Numpad8}, {0x49, Key::Numpad9}, {0x53, Key::NumpadDecimal},
            {0x37, Key::NumpadMultiply}, {0x4A, Key::NumpadSubtract}, {0x4E, Key::NumpadAdd},
            {0x2A, Key::ShiftLeft}, {0x36, Key::ShiftRight}, {0x1D, Key::ControlLeft}, {0x38, Key::AltLeft},
        };
        for (const auto& entry : table)
            if (entry.scan == scan) return entry.key;
    }

    // A message with no scan code (one a program made up): by Windows' name for the key.
    if (vk >= 'A' && vk <= 'Z') return static_cast<Key>(static_cast<int>(Key::A) + static_cast<int>(vk - 'A'));
    if (vk >= '0' && vk <= '9') return static_cast<Key>(static_cast<int>(Key::Digit0) + static_cast<int>(vk - '0'));
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return static_cast<Key>(static_cast<int>(Key::Numpad0) + static_cast<int>(vk - VK_NUMPAD0));
    switch (vk) {
        case VK_SPACE: return Key::Space;
        case VK_ESCAPE: return Key::Escape;
        case VK_RETURN: return Key::Enter;
        case VK_TAB: return Key::Tab;
        case VK_BACK: return Key::Backspace;
        case VK_INSERT: return Key::Insert;
        case VK_DELETE: return Key::Delete;
        case VK_RIGHT: return Key::Right;
        case VK_LEFT: return Key::Left;
        case VK_DOWN: return Key::Down;
        case VK_UP: return Key::Up;
        case VK_PRIOR: return Key::PageUp;
        case VK_NEXT: return Key::PageDown;
        case VK_HOME: return Key::Home;
        case VK_END: return Key::End;
        case VK_CAPITAL: return Key::CapsLock;
        case VK_SCROLL: return Key::ScrollLock;
        case VK_SHIFT: case VK_LSHIFT: return Key::ShiftLeft;
        case VK_RSHIFT: return Key::ShiftRight;
        case VK_CONTROL: case VK_LCONTROL: return Key::ControlLeft;
        case VK_RCONTROL: return Key::ControlRight;
        case VK_MENU: case VK_LMENU: return Key::AltLeft;
        case VK_RMENU: return Key::AltRight;
        case VK_DECIMAL: return Key::NumpadDecimal;
        case VK_DIVIDE: return Key::NumpadDivide;
        case VK_MULTIPLY: return Key::NumpadMultiply;
        case VK_SUBTRACT: return Key::NumpadSubtract;
        case VK_ADD: return Key::NumpadAdd;
        case VK_OEM_COMMA: return Key::Comma;
        case VK_OEM_MINUS: return Key::Minus;
        case VK_OEM_PERIOD: return Key::Period;
        case VK_OEM_PLUS: return Key::Equal;
        default: return Key::Unknown;
    }
}

// The letter or digit a key types in the layout in use, in upper case; 0 for any other key.
uint32_t letterOf(WPARAM vk) {
    const UINT typed = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_CHAR) & 0x7FFFFFFF;  // the top bit marks a dead key
    if (typed == 0) return 0;
    wchar_t upper = static_cast<wchar_t>(typed);
    CharUpperBuffW(&upper, 1);
    return IsCharAlphaNumericW(upper) ? static_cast<uint32_t>(upper) : 0;
}

int modifiersNow() {
    int bits = 0;
    if (GetKeyState(VK_SHIFT) < 0) bits |= kShift;
    if (GetKeyState(VK_CONTROL) < 0) bits |= kControl;
    if (GetKeyState(VK_MENU) < 0) bits |= kAlt;
    if (GetKeyState(VK_LWIN) < 0 || GetKeyState(VK_RWIN) < 0) bits |= kMeta;
    return bits;
}

int buttonsOf(WPARAM wParam) {
    int bits = 0;
    if (wParam & MK_LBUTTON) bits |= 1;
    if (wParam & MK_RBUTTON) bits |= 2;
    if (wParam & MK_MBUTTON) bits |= 4;
    if (wParam & MK_XBUTTON1) bits |= 8;
    if (wParam & MK_XBUTTON2) bits |= 16;
    return bits;
}

// An icon of a picture (red, green, blue, alpha, rows top first): a window's, or a tray's. Null
// for one too small for its size, or one Windows cannot make.
HICON iconOf(const std::vector<uint8_t>& rgba, int width, int height) {
    if (width <= 0 || height <= 0 || rgba.size() < static_cast<size_t>(width) * static_cast<size_t>(height) * 4) return nullptr;
    BITMAPV5HEADER header = {};
    header.bV5Size = sizeof header;
    header.bV5Width = width;
    header.bV5Height = -height;
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000;
    header.bV5GreenMask = 0x0000FF00;
    header.bV5BlueMask = 0x000000FF;
    header.bV5AlphaMask = 0xFF000000;
    uint8_t* bits = nullptr;
    HDC screen = GetDC(nullptr);
    HBITMAP color = CreateDIBSection(screen, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS, reinterpret_cast<void**>(&bits), nullptr, 0);
    ReleaseDC(nullptr, screen);
    if (color == nullptr) return nullptr;
    for (size_t i = 0; i < static_cast<size_t>(width) * static_cast<size_t>(height); i++) {
        bits[i * 4] = rgba[i * 4 + 2];
        bits[i * 4 + 1] = rgba[i * 4 + 1];
        bits[i * 4 + 2] = rgba[i * 4];
        bits[i * 4 + 3] = rgba[i * 4 + 3];
    }
    HBITMAP mask = CreateBitmap(width, height, 1, 1, nullptr);
    ICONINFO info = {};
    info.fIcon = TRUE;
    info.hbmColor = color;
    info.hbmMask = mask;
    HICON made = CreateIconIndirect(&info);
    DeleteObject(color);
    DeleteObject(mask);
    return made;
}

// Text into a fixed array of a Windows structure, cut to fit with its nought.
template <size_t N>
void copyWide(wchar_t (&to)[N], const std::string& text) {
    const std::wstring wide = widen(text);
    const size_t n = std::min(wide.size(), N - 1);
    std::copy(wide.begin(), wide.begin() + static_cast<std::ptrdiff_t>(n), to);
    to[n] = 0;
}

// How many characters the first `units` of a text of 16-bit units are (two are one, outside the
// basic plane).
int charactersIn(const std::wstring& text, size_t units) {
    int n = 0;
    for (size_t i = 0; i < std::min(units, text.size()); i++)
        if (!(text[i] >= 0xDC00 && text[i] < 0xE000 && i > 0 && text[i - 1] >= 0xD800 && text[i - 1] < 0xDC00)) n++;
    return n;
}

class WinPlatform;

class WinWindow final : public PlatformWindow {
public:
    WinPlatform& platform;
    HWND hwnd = nullptr;
    HDC dc = nullptr;
    DWORD style = 0, exStyle = 0;
    double fixedScale = 0;  // a scale given by a test, in place of the screen's
    int minWidth = 0, minHeight = 0, maxWidth = 0, maxHeight = 0;
    Cursor cursor = Cursor::Default;
    PointerMode pointerMode = PointerMode::Normal;
    bool tracking = false;      // asked to be told when the pointer leaves
    bool inside = false;
    int lastX = 0, lastY = 0;
    bool haveLast = false;
    wchar_t highSurrogate = 0;
    HICON icon = nullptr;

    explicit WinWindow(WinPlatform& p) : platform(p) {}
    ~WinWindow() override;

    void emit(const RawEvent& event) {
        if (onEvent) onEvent(event);
    }

    // Under the test runner (WW_QUIET_WINDOWS=1, which it sets for what it starts), a window
    // is shown and brought up without taking the focus: the window the user is working in keeps
    // it, and does not flash as tests open and close theirs.
    static bool quiet() {
        static const bool asked = [] {
            const char* v = std::getenv("WW_QUIET_WINDOWS");
            return v != nullptr && v[0] == '1';
        }();
        return asked;
    }
    void show() override {
        ShowWindow(hwnd, quiet() ? SW_SHOWNOACTIVATE : SW_SHOW);
        UpdateWindow(hwnd);
    }
    void hide() override { ShowWindow(hwnd, SW_HIDE); }
    bool visible() const override { return IsWindowVisible(hwnd) != 0; }
    void setTitle(const std::string& title) override { SetWindowTextW(hwnd, widen(title).c_str()); }
    int width() const override {
        RECT r;
        GetClientRect(hwnd, &r);
        return r.right;
    }
    int height() const override {
        RECT r;
        GetClientRect(hwnd, &r);
        return r.bottom;
    }
    // From the size of what can be drawn on to the size of the whole window.
    SIZE outerSize(int width, int height) const {
        RECT r = {0, 0, width, height};
        AdjustWindowRectExForDpi(&r, style, FALSE, exStyle, GetDpiForWindow(hwnd));
        return SIZE{r.right - r.left, r.bottom - r.top};
    }
    void setSize(int width, int height) override {
        const SIZE outer = outerSize(std::max(width, 1), std::max(height, 1));
        SetWindowPos(hwnd, nullptr, 0, 0, outer.cx, outer.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    void position(int& x, int& y) const override {
        RECT r;
        GetWindowRect(hwnd, &r);
        x = r.left;
        y = r.top;
    }
    void setPosition(int x, int y) override { SetWindowPos(hwnd, nullptr, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); }
    void setLimits(int minW, int minH, int maxW, int maxH) override {
        minWidth = minW;
        minHeight = minH;
        maxWidth = maxW;
        maxHeight = maxH;
    }
    void setResizable(bool resizable) override {
        const DWORD sizing = WS_THICKFRAME | WS_MAXIMIZEBOX;
        style = resizable ? (style | sizing) : (style & ~sizing);
        SetWindowLongPtrW(hwnd, GWL_STYLE, static_cast<LONG_PTR>(style | (visible() ? WS_VISIBLE : 0)));
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    void toFront() override {
        if (quiet()) {
            if (IsIconic(hwnd)) ShowWindow(hwnd, SW_SHOWNOACTIVATE);
            SetWindowPos(hwnd, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
            return;
        }
        if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
        SetForegroundWindow(hwnd);
    }
    void requestAttention() override { FlashWindow(hwnd, TRUE); }
    // Windows 11's dark title bar (DWMWA_USE_IMMERSIVE_DARK_MODE), from dwmapi found as it runs;
    // the frame drawn again at once.
    void setDarkFrame(bool dark) override {
        using SetAttribute = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        static const SetAttribute set = [] {
            HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
            return dwm != nullptr ? reinterpret_cast<SetAttribute>(reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute"))) : nullptr;
        }();
        if (set == nullptr) return;
        const BOOL on = dark ? TRUE : FALSE;
        if (SUCCEEDED(set(hwnd, 20, &on, sizeof on)))
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    void setOwner(PlatformWindow* owner) override {
        // The owner of a top-level window is kept where a child keeps its parent.
        HWND to = owner != nullptr ? static_cast<WinWindow*>(owner)->hwnd : nullptr;
        SetWindowLongPtrW(hwnd, GWLP_HWNDPARENT, reinterpret_cast<LONG_PTR>(to));
    }
    double scale() const override { return fixedScale > 0 ? fixedScale : GetDpiForWindow(hwnd) / 96.0; }
    bool focused() const override { return GetFocus() == hwnd; }

    void setIcon(const std::vector<uint8_t>& rgba, int width, int height) override {
        HICON made = iconOf(rgba, width, height);
        if (made == nullptr) return;
        SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(made));
        SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(made));
        if (icon != nullptr) DestroyIcon(icon);
        icon = made;
    }

    HCURSOR systemCursor() const {
        if (pointerMode != PointerMode::Normal) return nullptr;
        switch (cursor) {
            case Cursor::ResizeH: return LoadCursorW(nullptr, IDC_SIZEWE);
            case Cursor::ResizeV: return LoadCursorW(nullptr, IDC_SIZENS);
            case Cursor::Text: return LoadCursorW(nullptr, IDC_IBEAM);
            case Cursor::Hand: return LoadCursorW(nullptr, IDC_HAND);
            case Cursor::Move: return LoadCursorW(nullptr, IDC_SIZEALL);
            case Cursor::ResizeNwse: return LoadCursorW(nullptr, IDC_SIZENWSE);
            case Cursor::ResizeNesw: return LoadCursorW(nullptr, IDC_SIZENESW);
            case Cursor::Crosshair: return LoadCursorW(nullptr, IDC_CROSS);
            default: return LoadCursorW(nullptr, IDC_ARROW);
        }
    }
    bool pointerOverClient() const {
        POINT p;
        if (!GetCursorPos(&p) || WindowFromPoint(p) != hwnd) return false;
        ScreenToClient(hwnd, &p);
        RECT r;
        GetClientRect(hwnd, &r);
        return PtInRect(&r, p) != 0;
    }
    // ---- Input methods ----
    // While `shows` the text being composed is the program's to draw: the method's own small
    // window is kept away, its text read from its messages (compose, below), and a key it takes
    // is no key of the program's.
    bool shows = false;
    POINT caretAt = {0, 0};
    int caretHeight = 0;
    // A test's text, in place of what an input method holds (postForTest).
    struct Composed {
        std::wstring text;
        size_t caret = 0, from = 0, to = 0;
    };
    std::unique_ptr<Composed> forTest;

    void setComposing(bool on, int x, int y, int height) override {
        shows = on;
        caretAt = {x, y};
        caretHeight = height;
        placeMethod();
    }
    // Tells the method where the caret is, for the list it opens (and its own window, where the
    // program shows nothing).
    void placeMethod() {
        if (caretHeight <= 0) return;
        HIMC method = ImmGetContext(hwnd);
        if (method == nullptr) return;
        COMPOSITIONFORM text = {};
        text.dwStyle = CFS_POINT;
        text.ptCurrentPos = caretAt;
        ImmSetCompositionWindow(method, &text);
        CANDIDATEFORM list = {};
        list.dwStyle = CFS_EXCLUDE;  // beside the caret's line, never over it
        list.ptCurrentPos = caretAt;
        list.rcArea = {caretAt.x, caretAt.y, caretAt.x + 1, caretAt.y + caretHeight};
        ImmSetCandidateWindow(method, &list);
        ImmReleaseContext(hwnd, method);
    }
    void stopComposing() override {
        HIMC method = ImmGetContext(hwnd);
        if (method == nullptr) return;
        ImmNotifyIME(method, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
        ImmReleaseContext(hwnd, method);
    }
    // One of the method's texts: what is being composed (GCS_COMPSTR) or was chosen (GCS_RESULTSTR).
    std::wstring methodText(HIMC method, DWORD which) const {
        if (forTest != nullptr) return forTest->text;
        const LONG bytes = method == nullptr ? 0 : ImmGetCompositionStringW(method, which, nullptr, 0);
        if (bytes <= 0) return {};
        std::wstring text(static_cast<size_t>(bytes) / sizeof(wchar_t), 0);
        ImmGetCompositionStringW(method, which, text.data(), static_cast<DWORD>(bytes));
        return text;
    }
    void typeText(const std::wstring& text) {
        if (text.empty()) return;
        RawEvent e;
        e.kind = RawEvent::Text;
        e.text = narrow(text.data(), static_cast<int>(text.size()));
        emit(e);
    }
    // WM_IME_COMPOSITION: what was chosen is typed, then what is still being composed is told (a
    // Korean syllable is done and the next begun in one message).
    void composed(LPARAM what) {
        HIMC method = ImmGetContext(hwnd);
        if ((what & GCS_RESULTSTR) != 0) typeText(methodText(method, GCS_RESULTSTR));
        // (With what was chosen and nothing more, WM_IME_ENDCOMPOSITION says the rest.)
        if ((what & GCS_RESULTSTR) == 0 || (what & GCS_COMPSTR) != 0) {
            RawEvent e;
            e.kind = RawEvent::Compose;
            const std::wstring text = methodText(method, GCS_COMPSTR);
            size_t caret = text.size(), from = 0, to = 0;
            if (forTest != nullptr) {
                caret = forTest->caret;
                from = forTest->from;
                to = forTest->to;
            } else if (method != nullptr && !text.empty()) {
                caret = static_cast<size_t>(std::max<LONG>(ImmGetCompositionStringW(method, GCS_CURSORPOS, nullptr, 0), 0));
                // What each unit is: the part the method is choosing for is marked as its target.
                std::vector<BYTE> marks(text.size(), ATTR_INPUT);
                const LONG got = ImmGetCompositionStringW(method, GCS_COMPATTR, marks.data(), static_cast<DWORD>(marks.size()));
                if (got > 0) {
                    auto target = [&](size_t i) { return marks[i] == ATTR_TARGET_CONVERTED || marks[i] == ATTR_TARGET_NOTCONVERTED; };
                    while (from < marks.size() && !target(from)) from++;
                    to = from;
                    while (to < marks.size() && target(to)) to++;
                    if (from == to) from = to = 0;
                }
            }
            e.text = narrow(text.data(), static_cast<int>(text.size()));
            e.caret = charactersIn(text, caret);
            e.from = charactersIn(text, from);
            e.to = charactersIn(text, to);
            emit(e);
        }
        if (method != nullptr) ImmReleaseContext(hwnd, method);
    }

    void setCursor(Cursor shape) override {
        cursor = shape;
        if (pointerOverClient()) SetCursor(systemCursor());
    }
    void centre(POINT& client) const {
        RECT r;
        GetClientRect(hwnd, &r);
        client.x = r.right / 2;
        client.y = r.bottom / 2;
    }
    void setPointerMode(PointerMode mode) override {
        if (mode == pointerMode) return;
        pointerMode = mode;
        if (mode == PointerMode::Locked) {
            // Held in the middle of the window: each movement is reported and the pointer put back.
            RECT r;
            GetClientRect(hwnd, &r);
            MapWindowPoints(hwnd, nullptr, reinterpret_cast<POINT*>(&r), 2);
            ClipCursor(&r);
            POINT middle;
            centre(middle);
            lastX = middle.x;
            lastY = middle.y;
            ClientToScreen(hwnd, &middle);
            SetCursorPos(middle.x, middle.y);
        } else {
            ClipCursor(nullptr);
        }
        if (pointerOverClient()) SetCursor(systemCursor());
    }

    void postForTest(const std::string& what) override {
        if (what == "moveBegan") PostMessageW(hwnd, WM_ENTERSIZEMOVE, 0, 0);
        else if (what == "moveEnded") PostMessageW(hwnd, WM_EXITSIZEMOVE, 0, 0);
        else if (what == "close") PostMessageW(hwnd, WM_CLOSE, 0, 0);
        // Backspace, taken by an input method.
        else if (what == "methodKey") SendMessageW(hwnd, WM_KEYDOWN, VK_PROCESSKEY, 0x0E << 16);
        // "compose:text" (with "|caret|from|to" after it, in 16-bit units) and "commit:text": the
        // messages an input method sends, handled now, its text given here as no method holds it.
        else if (what.rfind("compose:", 0) == 0 || what.rfind("commit:", 0) == 0) {
            const bool done = what[2] == 'm' && what[3] == 'm';
            std::vector<std::string> parts;
            std::string rest = what.substr(what.find(':') + 1);
            for (size_t bar; (bar = rest.find('|')) != std::string::npos; rest = rest.substr(bar + 1)) parts.push_back(rest.substr(0, bar));
            parts.push_back(rest);
            Composed given;
            given.text = widen(parts[0]);
            given.caret = parts.size() > 1 ? static_cast<size_t>(std::atoi(parts[1].c_str())) : given.text.size();
            if (parts.size() > 3) {
                given.from = static_cast<size_t>(std::atoi(parts[2].c_str()));
                given.to = static_cast<size_t>(std::atoi(parts[3].c_str()));
            }
            forTest = std::make_unique<Composed>(given);
            SendMessageW(hwnd, WM_IME_COMPOSITION, 0, done ? GCS_RESULTSTR : (GCS_COMPSTR | GCS_CURSORPOS));
            if (done) SendMessageW(hwnd, WM_IME_ENDCOMPOSITION, 0, 0);
            forTest.reset();
        }
    }

    bool makeCurrent() override;
    void swapBuffers() override { SwapBuffers(dc); }

    // Full screen: no frame, over the whole of the screen the window is on (its monitor's
    // rectangle, the task bar's place too), which Windows then shows without composing it with
    // anything else. Its place and style are kept, and given back when it ends.
    bool fullscreen = false;
    WINDOWPLACEMENT placement = {sizeof(WINDOWPLACEMENT)};
    void setFullscreen(bool on) override {
        if (on == fullscreen) return;
        const LONG_PTR shown = visible() ? WS_VISIBLE : 0;
        if (on) {
            MONITORINFO screen = {sizeof screen};
            if (!GetWindowPlacement(hwnd, &placement) || !GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &screen)) return;
            fullscreen = true;
            SetWindowLongPtrW(hwnd, GWL_STYLE, static_cast<LONG_PTR>(WS_POPUP | WS_CLIPCHILDREN | WS_CLIPSIBLINGS) | shown);
            const RECT& r = screen.rcMonitor;
            SetWindowPos(hwnd, HWND_TOP, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        } else {
            fullscreen = false;
            SetWindowLongPtrW(hwnd, GWL_STYLE, static_cast<LONG_PTR>(style) | shown);
            SetWindowPlacement(hwnd, &placement);
            SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    }
    int frameState() const override { return fullscreen ? kFullscreen : (IsZoomed(hwnd) ? kMaximized : 0); }
    // The rate the screen the window is mostly on is set to; Windows gives it in whole times a
    // second (59 for 59.94), and 0 or 1 for "the hardware's own", which is told as 0.
    double refreshRate() const override {
        MONITORINFOEXW screen = {};
        screen.cbSize = sizeof screen;
        if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &screen)) return 0;
        DEVMODEW mode = {};
        mode.dmSize = sizeof mode;
        if (!EnumDisplaySettingsW(screen.szDevice, ENUM_CURRENT_SETTINGS, &mode)) return 0;
        return mode.dmDisplayFrequency > 1 ? static_cast<double>(mode.dmDisplayFrequency) : 0;
    }
    // The context is made with wglSwapIntervalEXT(1): SwapBuffers waits for the screen.
    bool swapWaits() const override { return true; }

    LRESULT handle(UINT message, WPARAM wParam, LPARAM lParam);
};

class WinPlatform final : public Platform {
public:
    HINSTANCE instance = GetModuleHandleW(nullptr);
    DWORD thread = GetCurrentThreadId();
    HWND helper = nullptr;  // never shown: what the context is current on when no window is being drawn
    HDC helperDc = nullptr;
    HGLRC context = nullptr;
    int pixelFormat = 0;
    HDC currentDc = nullptr;
    std::map<HWND, WinWindow*> windows;
    // The tray's icons (o-snips-tray), by number: the icon shown, its tooltip, its menu, and its
    // last notification's number (what a click on the balloon says).
    struct Tray {
        HICON icon = nullptr;
        std::string tooltip;
        std::vector<TrayMenuItem> menu;
        int notification = 0;
    };
    std::map<int, Tray> trays;
    int nextTray = 1, nextNotification = 1;
    // The message Explorer sends when it starts again: the icons put back.
    UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    bool addTray(int id, const Tray& tray);
    LRESULT helperMessage(UINT message, WPARAM wParam, LPARAM lParam);
    void showTrayMenu(int id, int x, int y);

    bool start(std::string& error) {
        // opengl32.dll is delay-loaded (CMakeLists.txt): each of its functions is found the first
        // time it is called, through a stub the linker writes. lld-link's (LLD 19) gives the
        // loader none of the room a called function may use, and the loader's first stores land on
        // the saved second float argument: the process's first glClearColor(0, 0, 0, 0) set green
        // to whatever a register held, and a new surface came out green in about a third of the
        // runs of the Clang build (jade_canvas.ww). Every function is found here instead, before
        // any is called, whichever linker made the program. The name is as the import library
        // has it, which the look-up matches exactly. A program that does not delay-load it (the
        // proof build) has nothing to find; one that cannot load it is told so below, when the
        // first context is made.
        __HrLoadAllImportsForDll("OPENGL32.dll");

        // Sizes follow each screen's own density, and Windows tells us when a window moves
        // to a screen of another.
        if (!SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) SetProcessDPIAware();

        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof wc;
        wc.style = CS_OWNDC;
        wc.lpfnWndProc = &WinPlatform::windowProc;
        wc.hInstance = instance;
        wc.hCursor = nullptr;  // set as the pointer moves
        // A program built with --icon carries its icon as resource 1.
        wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
        if (wc.hIcon == nullptr) wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wc.lpszClassName = kWindowClass;
        if (!RegisterClassExW(&wc)) {
            error = "cannot register a window class";
            return false;
        }

        helper = CreateWindowExW(0, kWindowClass, L"", WS_OVERLAPPEDWINDOW, 0, 0, 16, 16, nullptr, nullptr, instance, nullptr);
        if (helper == nullptr) {
            error = "cannot create a window (is there a desktop to put it on?)";
            return false;
        }
        helperDc = GetDC(helper);
        PIXELFORMATDESCRIPTOR pfd = {};
        pfd.nSize = sizeof pfd;
        pfd.nVersion = 1;
        pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
        pfd.iPixelType = PFD_TYPE_RGBA;
        pfd.cColorBits = 32;
        pfd.cDepthBits = 24;
        pfd.cStencilBits = 8;
        pixelFormat = ChoosePixelFormat(helperDc, &pfd);
        if (pixelFormat == 0 || !SetPixelFormat(helperDc, pixelFormat, &pfd)) {
            error = "no pixel format that OpenGL can draw in";
            return false;
        }

        // A context of the old kind is needed first, only to ask for the function that makes a new one.
        HGLRC legacy = wglCreateContext(helperDc);
        if (legacy == nullptr || !wglMakeCurrent(helperDc, legacy)) {
            error = "cannot create an OpenGL context";
            return false;
        }
        using CreateContextAttribs = HGLRC(WINAPI*)(HDC, HGLRC, const int*);
        auto createContextAttribs = reinterpret_cast<CreateContextAttribs>(reinterpret_cast<void*>(wglGetProcAddress("wglCreateContextAttribsARB")));
        if (createContextAttribs != nullptr) {
            const int attributes[] = {0x2091, 3, 0x2092, 3, 0x9126, 0x00000001, 0};  // major, minor, core profile
            context = createContextAttribs(helperDc, nullptr, attributes);
        }
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(legacy);
        if (context == nullptr || !wglMakeCurrent(helperDc, context)) {
            error = "OpenGL 3.3 is not available on this machine";
            return false;
        }
        currentDc = helperDc;
        const char* missing = nullptr;
        if (!loadGl(
                [](const char* name) -> void* {
                    // OpenGL 1.1's functions are not the driver's to give: Windows' own library has them.
                    void* found = reinterpret_cast<void*>(wglGetProcAddress(name));
                    const auto n = reinterpret_cast<intptr_t>(found);
                    if (n == 0 || n == 1 || n == 2 || n == 3 || n == -1) found = reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name));
                    return found;
                },
                missing)) {
            error = std::string("the OpenGL driver lacks ") + missing;
            return false;
        }
        // Showing a picture waits for the screen's next refresh, which paces an animation.
        using SwapInterval = BOOL(WINAPI*)(int);
        if (auto swapInterval = reinterpret_cast<SwapInterval>(reinterpret_cast<void*>(wglGetProcAddress("wglSwapIntervalEXT")))) swapInterval(1);
        return true;
    }

    bool current(HDC dc) {
        if (currentDc == dc) return true;
        if (!wglMakeCurrent(dc, context)) return false;
        currentDc = dc;
        return true;
    }

    std::unique_ptr<PlatformWindow> createWindow(const WindowSettings& settings, PlatformWindow* owner, std::string& error) override {
        auto window = std::make_unique<WinWindow>(*this);
        WinWindow& w = *window;
        w.fixedScale = settings.scale;
        w.style = settings.dialog ? (WS_POPUP | WS_CAPTION | WS_SYSMENU) : WS_OVERLAPPEDWINDOW;
        if (!settings.resizable) w.style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
        else if (settings.dialog) w.style |= WS_THICKFRAME;
        w.exStyle = settings.dialog ? WS_EX_DLGMODALFRAME : 0;
        HWND parent = owner != nullptr ? static_cast<WinWindow*>(owner)->hwnd : nullptr;
        w.hwnd = CreateWindowExW(w.exStyle, kWindowClass, widen(settings.title).c_str(), w.style, CW_USEDEFAULT, CW_USEDEFAULT, 200, 200, parent, nullptr,
                                 instance, nullptr);
        if (w.hwnd == nullptr) {
            error = "cannot create a window";
            return nullptr;
        }
        w.dc = GetDC(w.hwnd);
        PIXELFORMATDESCRIPTOR pfd = {};
        DescribePixelFormat(w.dc, pixelFormat, sizeof pfd, &pfd);
        if (!SetPixelFormat(w.dc, pixelFormat, &pfd)) {
            error = "cannot prepare the window for OpenGL";
            return nullptr;  // the window is destroyed with the object
        }
        windows[w.hwnd] = &w;
        DragAcceptFiles(w.hwnd, TRUE);
        // The size asked for is of what can be drawn on, in layout units.
        const double scale = w.scale();
        w.setSize(static_cast<int>(std::lround(settings.width * scale)), static_cast<int>(std::lround(settings.height * scale)));
        return window;
    }

    bool makeCurrentOffscreen() override { return current(helperDc); }

    void pumpEvents() override {
        MSG message;
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
    }
    void waitEvents(int64_t millis) override {
        const DWORD limit = millis < 0 ? INFINITE : static_cast<DWORD>(std::min<int64_t>(millis, 0x7FFFFFFF));
        MsgWaitForMultipleObjectsEx(0, nullptr, limit, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }
    void wake() override { PostThreadMessageW(thread, WM_NULL, 0, 0); }
    // A waitable timer of high resolution (Windows 10 1803 on), which keeps to a fraction of a
    // millisecond where a plain wait keeps to the system's tick (15.6 ms unless a program has
    // asked for less); an ordinary one where it cannot be made.
    HANDLE frameTimer = nullptr;
    bool frameTimerMade = false;
    void waitUntil(int64_t nanos) override {
        const int64_t now = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        const int64_t left = nanos - now;
        if (left <= 0) return;
        if (!frameTimerMade) {
            frameTimerMade = true;
            frameTimer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
            if (frameTimer == nullptr) frameTimer = CreateWaitableTimerW(nullptr, TRUE, nullptr);
        }
        LARGE_INTEGER due;
        due.QuadPart = -std::max<int64_t>(left / 100, 1);  // from now, in 100 ns
        if (frameTimer == nullptr || !SetWaitableTimer(frameTimer, &due, 0, nullptr, nullptr, FALSE)) {
            waitEvents((left + 999999) / 1000000);
            return;
        }
        MsgWaitForMultipleObjectsEx(1, &frameTimer, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
    }

    bool chooseFile(int kind, const std::string& title, const std::vector<std::pair<std::string, std::string>>& filters, const std::string& startDir,
                    const std::string& name, PlatformWindow* owner, std::string& path, std::string& error) override;

    int trayCreate(const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip, bool& shown, std::string& error) override;
    void traySet(int tray, const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip) override;
    void trayMenu(int tray, const std::vector<TrayMenuItem>& menu) override;
    int trayNotify(int tray, const std::string& title, const std::string& message, std::string& error) override;
    void trayRemove(int tray) override;
    int trayIconSize() override { return GetSystemMetricsForDpi(SM_CXSMICON, GetDpiForSystem()); }

    std::vector<std::string> clipboardTypes() override;
    bool readClipboard(const std::string& type, std::string& data) override;
    void writeClipboard(const std::vector<std::pair<std::string, std::string>>& items) override;

    int doubleClickTime() override { return static_cast<int>(GetDoubleClickTime()); }
    double screenScale() override { return GetDpiForSystem() / 96.0; }

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam);
};

WinPlatform* thePlatform = nullptr;

WinWindow::~WinWindow() {
    if (hwnd == nullptr) return;
    if (pointerMode == PointerMode::Locked) ClipCursor(nullptr);
    if (platform.currentDc == dc) platform.current(platform.helperDc);
    platform.windows.erase(hwnd);
    ReleaseDC(hwnd, dc);
    DestroyWindow(hwnd);
    if (icon != nullptr) DestroyIcon(icon);
}

bool WinWindow::makeCurrent() { return platform.current(dc); }

// ---- The clipboard (o-snips-clipboard) ----

namespace {

const char* const kText = "text/plain;charset=utf-8";

// The clipboard formats programs put HTML and PNG in, by the names they register them under.
UINT htmlFormat() {
    static const UINT format = RegisterClipboardFormatW(L"HTML Format");
    return format;
}
UINT pngFormat() {
    static const UINT format = RegisterClipboardFormatW(L"PNG");
    return format;
}

// The clipboard opened by the helper window, a few times over a moment when another program
// has it open; closed when this goes.
struct OpenedClipboard {
    bool open = false;
    explicit OpenedClipboard(HWND owner) {
        for (int tries = 0; tries < 10 && !open; tries++) {
            open = OpenClipboard(owner) != 0;
            if (!open) Sleep(10);
        }
    }
    ~OpenedClipboard() {
        if (open) CloseClipboard();
    }
};

// The bytes a format holds now (the clipboard open), its block's whole size.
bool formatBytes(UINT format, std::string& out) {
    HANDLE data = GetClipboardData(format);
    if (data == nullptr) return false;
    const void* at = GlobalLock(data);
    if (at == nullptr) return false;
    out.assign(static_cast<const char*>(at), GlobalSize(data));
    GlobalUnlock(data);
    return true;
}

// Puts bytes in a format (the clipboard open and emptied); the system keeps the block.
void putFormat(UINT format, const void* bytes, size_t size) {
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, size == 0 ? 1 : size);
    if (block == nullptr) return;
    void* to = GlobalLock(block);
    if (to == nullptr) {
        GlobalFree(block);
        return;
    }
    if (size > 0) memcpy(to, bytes, size);
    GlobalUnlock(block);
    if (SetClipboardData(format, block) == nullptr) GlobalFree(block);
}

// A number after `key` in CF_HTML's header ("StartFragment:0000000123"); -1 where there is none.
long long htmlOffset(const std::string& html, const char* key) {
    const size_t at = html.find(key);
    if (at == std::string::npos) return -1;
    size_t i = at + strlen(key);
    long long n = 0;
    bool any = false;
    while (i < html.size() && html[i] >= '0' && html[i] <= '9') {
        n = n * 10 + (html[i++] - '0');
        any = true;
    }
    return any ? n : -1;
}

// CF_HTML's bytes for a fragment: the header whose offsets say where the document and the
// fragment are, around a document holding the fragment between its two comments.
std::string cfHtml(const std::string& fragment) {
    const std::string before = "<html><body>\r\n<!--StartFragment-->";
    const std::string after = "<!--EndFragment-->\r\n</body></html>";
    char header[200];
    const char* form = "Version:0.9\r\nStartHTML:%010zu\r\nEndHTML:%010zu\r\nStartFragment:%010zu\r\nEndFragment:%010zu\r\n";
    const size_t headerSize = static_cast<size_t>(snprintf(header, sizeof header, form, size_t(0), size_t(0), size_t(0), size_t(0)));
    const size_t start = headerSize, fragmentStart = start + before.size(), fragmentEnd = fragmentStart + fragment.size();
    const size_t end = fragmentEnd + after.size();
    snprintf(header, sizeof header, form, start, end, fragmentStart, fragmentEnd);
    return std::string(header) + before + fragment + after;
}

// CF_HTML's fragment, or its document where it marks none, or what follows the header.
std::string htmlFragment(const std::string& cf) {
    const std::string text = cf.substr(0, cf.find('\0'));
    long long from = htmlOffset(text, "StartFragment:"), to = htmlOffset(text, "EndFragment:");
    if (from < 0 || to < from || static_cast<size_t>(to) > text.size()) {
        from = htmlOffset(text, "StartHTML:");
        to = htmlOffset(text, "EndHTML:");
    }
    if (from < 0 || to < from || static_cast<size_t>(to) > text.size()) {
        const size_t tag = text.find('<');
        return tag == std::string::npos ? std::string() : text.substr(tag);
    }
    return text.substr(static_cast<size_t>(from), static_cast<size_t>(to - from));
}

uint32_t little32(const std::string& b, size_t at) {
    return static_cast<uint32_t>(static_cast<unsigned char>(b[at])) | static_cast<uint32_t>(static_cast<unsigned char>(b[at + 1])) << 8 |
           static_cast<uint32_t>(static_cast<unsigned char>(b[at + 2])) << 16 | static_cast<uint32_t>(static_cast<unsigned char>(b[at + 3])) << 24;
}
void putLittle32(std::string& b, uint32_t v) {
    for (int i = 0; i < 4; i++) b += static_cast<char>((v >> (8 * i)) & 0xFF);
}

// A BMP file from CF_DIB: its 14-byte file header put before, saying where the pixels start
// (past the info header, the colour masks a 40-byte header with BI_BITFIELDS has after it, and
// the colour table); empty for a DIB too short to be one.
std::string bmpOfDib(const std::string& dib) {
    if (dib.size() < 40) return std::string();
    const uint32_t headerSize = little32(dib, 0);
    if (headerSize < 12 || headerSize > dib.size()) return std::string();
    size_t offset = headerSize;
    if (headerSize >= 40) {
        const uint32_t bits = static_cast<uint16_t>(little32(dib, 14));
        const uint32_t compression = little32(dib, 16);
        uint32_t colours = little32(dib, 32);
        if (colours == 0 && bits <= 8) colours = 1u << bits;
        if (headerSize == 40 && compression == 3) offset += 12;  // BI_BITFIELDS
        if (headerSize == 40 && compression == 6) offset += 16;  // BI_ALPHABITFIELDS
        offset += static_cast<size_t>(colours) * 4;
    }
    std::string file = "BM";
    putLittle32(file, static_cast<uint32_t>(14 + dib.size()));
    putLittle32(file, 0);
    putLittle32(file, static_cast<uint32_t>(14 + offset));
    return file + dib;
}

// A clipboard format's name: a registered one's own, Windows' that have none by what they
// hold, empty for one with no name here.
std::string formatName(UINT format) {
    if (format == CF_UNICODETEXT) return kText;
    if (format == CF_DIB) return "image/bmp";
    if (format == htmlFormat()) return "text/html";
    if (format == pngFormat()) return "image/png";
    if (format < 0xC000) return std::string();
    wchar_t name[256];
    const int n = GetClipboardFormatNameW(format, name, 256);
    if (n <= 0) return std::string();
    const std::string named = narrow(name, n);
    if (named == "Rich Text Format") return "text/rtf";
    if (named == "image/png") return "image/png";
    return named;
}

// The format a name stands for (a name not Windows' own registered, as every program does).
UINT formatOf(const std::string& type) {
    if (type == kText || type == "text/plain") return CF_UNICODETEXT;
    if (type == "image/bmp") return CF_DIB;
    if (type == "text/html") return htmlFormat();
    if (type == "image/png") return pngFormat();
    const std::wstring name = widen(type == "text/rtf" ? std::string("Rich Text Format") : type);
    return RegisterClipboardFormatW(name.c_str());
}

}  // namespace

// Every format the clipboard holds with a name here, each once: the text Windows makes from
// another kind of text as text, a bitmap it makes a DIB of as image/bmp.
std::vector<std::string> WinPlatform::clipboardTypes() {
    std::vector<std::string> types;
    OpenedClipboard opened(helper);
    if (!opened.open) return types;
    auto add = [&](const std::string& type) {
        if (!type.empty() && std::find(types.begin(), types.end(), type) == types.end()) types.push_back(type);
    };
    for (UINT format = EnumClipboardFormats(0); format != 0; format = EnumClipboardFormats(format)) {
        if (format == CF_TEXT || format == CF_OEMTEXT) add(kText);
        else if (format == CF_BITMAP || format == CF_DIBV5) add("image/bmp");
        else add(formatName(format));
    }
    return types;
}

bool WinPlatform::readClipboard(const std::string& type, std::string& data) {
    const UINT format = formatOf(type);
    if (format == 0) return false;
    OpenedClipboard opened(helper);
    if (!opened.open || !IsClipboardFormatAvailable(format)) return false;
    std::string bytes;
    if (!formatBytes(format, bytes)) return false;
    if (format == CF_UNICODETEXT) {
        const wchar_t* wide = reinterpret_cast<const wchar_t*>(bytes.data());
        size_t length = 0;
        const size_t most = bytes.size() / sizeof(wchar_t);
        while (length < most && wide[length] != 0) length++;
        data = narrow(wide, static_cast<int>(length));
    } else if (format == htmlFormat()) {
        data = htmlFragment(bytes);
    } else if (format == CF_DIB) {
        data = bmpOfDib(bytes);
        if (data.empty()) return false;
    } else {
        data = std::move(bytes);
    }
    return true;
}

void WinPlatform::writeClipboard(const std::vector<std::pair<std::string, std::string>>& items) {
    OpenedClipboard opened(helper);
    if (!opened.open) return;
    EmptyClipboard();
    for (const auto& [type, bytes] : items) {
        const UINT format = formatOf(type);
        if (format == 0) continue;
        if (format == CF_UNICODETEXT) {
            const std::wstring wide = widen(bytes);
            putFormat(format, wide.c_str(), (wide.size() + 1) * sizeof(wchar_t));
        } else if (format == htmlFormat()) {
            const std::string cf = cfHtml(bytes);
            putFormat(format, cf.c_str(), cf.size() + 1);
        } else if (format == CF_DIB) {
            if (bytes.size() > 14 && bytes[0] == 'B' && bytes[1] == 'M') putFormat(format, bytes.data() + 14, bytes.size() - 14);
        } else {
            putFormat(format, bytes.data(), bytes.size());
        }
    }
}

// ---- The tray (o-snips-tray) ----

namespace {
const UINT kTrayMessage = WM_APP + 17;  // what the shell sends the helper window of a tray icon

NOTIFYICONDATAW trayData(HWND helper, int id) {
    NOTIFYICONDATAW data = {};
    data.cbSize = sizeof data;
    data.hWnd = helper;
    data.uID = static_cast<UINT>(id);
    return data;
}
}  // namespace

// Into the notification area, with version 4's messages (the icon's number in each, a left click
// as NIN_SELECT, a right one as WM_CONTEXTMENU with where it was).
bool WinPlatform::addTray(int id, const Tray& tray) {
    NOTIFYICONDATAW data = trayData(helper, id);
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP | NIF_SHOWTIP;
    data.uCallbackMessage = kTrayMessage;
    data.hIcon = tray.icon;
    copyWide(data.szTip, tray.tooltip);
    if (!Shell_NotifyIconW(NIM_ADD, &data)) return false;
    data.uVersion = NOTIFYICON_VERSION_4;
    Shell_NotifyIconW(NIM_SETVERSION, &data);
    return true;
}

int WinPlatform::trayCreate(const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip, bool& shown, std::string& error) {
    Tray tray;
    tray.icon = iconOf(rgba, width, height);
    tray.tooltip = tooltip;
    if (tray.icon == nullptr) {
        error = "Windows cannot make an icon of the picture";
        return 0;
    }
    // Taken out as the program ends, so that no icon is left behind until the pointer passes over it.
    static const bool hooked = [] {
        atexit([] {
            if (thePlatform == nullptr) return;
            for (auto& entry : thePlatform->trays) {
                NOTIFYICONDATAW data = trayData(thePlatform->helper, entry.first);
                Shell_NotifyIconW(NIM_DELETE, &data);
            }
        });
        return true;
    }();
    (void)hooked;
    const int id = nextTray++;
    shown = addTray(id, tray);
    trays[id] = tray;
    return id;
}

void WinPlatform::traySet(int id, const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip) {
    auto found = trays.find(id);
    if (found == trays.end()) return;
    Tray& tray = found->second;
    NOTIFYICONDATAW data = trayData(helper, id);
    data.uFlags = NIF_TIP | NIF_SHOWTIP;
    tray.tooltip = tooltip;
    copyWide(data.szTip, tooltip);
    HICON old = nullptr;
    if (width > 0) {
        if (HICON made = iconOf(rgba, width, height)) {
            old = tray.icon;
            tray.icon = made;
            data.uFlags |= NIF_ICON;
            data.hIcon = made;
        }
    }
    Shell_NotifyIconW(NIM_MODIFY, &data);
    if (old != nullptr) DestroyIcon(old);
}

void WinPlatform::trayMenu(int id, const std::vector<TrayMenuItem>& menu) {
    auto found = trays.find(id);
    if (found != trays.end()) found->second.menu = menu;
}

// A balloon from the icon, its picture the icon's: Windows 10 and 11 show it as a toast, and keep
// it in the notification centre for a while.
int WinPlatform::trayNotify(int id, const std::string& title, const std::string& message, std::string& error) {
    auto found = trays.find(id);
    if (found == trays.end()) {
        error = "the tray icon has been closed";
        return 0;
    }
    NOTIFYICONDATAW data = trayData(helper, id);
    data.uFlags = NIF_INFO;
    copyWide(data.szInfoTitle, title);
    copyWide(data.szInfo, message.empty() ? std::string(" ") : message);
    data.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON;
    data.hBalloonIcon = found->second.icon;
    if (!Shell_NotifyIconW(NIM_MODIFY, &data)) {
        // Some shells take no picture of the program's own for a balloon: the system's instead.
        data.dwInfoFlags = NIIF_INFO;
        data.hBalloonIcon = nullptr;
        if (!Shell_NotifyIconW(NIM_MODIFY, &data)) {
            error = "Windows did not take the notification (error " + std::to_string(GetLastError()) + ")";
            return 0;
        }
    }
    found->second.notification = nextNotification++;
    return found->second.notification;
}

void WinPlatform::trayRemove(int id) {
    auto found = trays.find(id);
    if (found == trays.end()) return;
    NOTIFYICONDATAW data = trayData(helper, id);
    Shell_NotifyIconW(NIM_DELETE, &data);
    if (found->second.icon != nullptr) DestroyIcon(found->second.icon);
    trays.erase(found);
}

// The icon's menu at (x, y) on the screen, made from its entries each time, the helper window in
// front so that a click elsewhere closes it; what was chosen told to the program.
void WinPlatform::showTrayMenu(int id, int x, int y) {
    auto found = trays.find(id);
    if (found == trays.end() || found->second.menu.empty()) return;
    const std::vector<TrayMenuItem> entries = found->second.menu;
    std::map<int, HMENU> menus;
    HMENU top = CreatePopupMenu();
    menus[0] = top;
    for (const TrayMenuItem& entry : entries) {
        auto in = menus.find(entry.parent);
        if (in == menus.end()) continue;
        const std::wstring label = widen(entry.label);
        UINT flags = entry.enabled ? MF_ENABLED : MF_GRAYED;
        if (entry.kind == 2) {
            AppendMenuW(in->second, MF_SEPARATOR, 0, nullptr);
        } else if (entry.kind == 3) {
            HMENU sub = CreatePopupMenu();
            menus[entry.id] = sub;
            AppendMenuW(in->second, flags | MF_POPUP, reinterpret_cast<UINT_PTR>(sub), label.c_str());
        } else {
            if (entry.kind == 1 && entry.checked) flags |= MF_CHECKED;
            AppendMenuW(in->second, flags | MF_STRING, static_cast<UINT_PTR>(entry.id), label.c_str());
        }
    }
    SetForegroundWindow(helper);
    const UINT align = GetSystemMetrics(SM_MENUDROPALIGNMENT) != 0 ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    const int chosen = static_cast<int>(TrackPopupMenuEx(top, align | TPM_BOTTOMALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, x, y, helper, nullptr));
    PostMessageW(helper, WM_NULL, 0, 0);
    DestroyMenu(top);  // and the submenus in it
    if (chosen > 0 && onTray) onTray(id, 1, chosen);
}

// What the helper window is sent: the tray's messages, and Explorer starting again.
LRESULT WinPlatform::helperMessage(UINT message, WPARAM wParam, LPARAM lParam) {
    if (message == kTrayMessage) {
        const int id = HIWORD(lParam);
        switch (LOWORD(lParam)) {
            case NIN_SELECT:
            case NIN_KEYSELECT:
                if (trays.count(id) != 0 && onTray) onTray(id, 0, 0);
                return 0;
            case WM_CONTEXTMENU:
                showTrayMenu(id, GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam));
                return 0;
            case NIN_BALLOONUSERCLICK: {
                auto found = trays.find(id);
                if (found != trays.end() && onTray) onTray(id, 2, found->second.notification);
                return 0;
            }
            default:
                return 0;
        }
    }
    if (message == taskbarCreated && taskbarCreated != 0) {
        for (auto& [id, tray] : trays) addTray(id, tray);
        return 0;
    }
    return DefWindowProcW(helper, message, wParam, lParam);
}

// The system's file dialog (IFileOpenDialog, IFileSaveDialog), on this thread: COM is set up
// for it here, as the thread may be any (M8).
bool WinPlatform::chooseFile(int kind, const std::string& title, const std::vector<std::pair<std::string, std::string>>& filters, const std::string& startDir,
                             const std::string& name, PlatformWindow* owner, std::string& path, std::string& error) {
    const HRESULT started = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    const bool ours = SUCCEEDED(started);  // S_FALSE too: set up before, and counted again
    auto fail = [&](const char* what, HRESULT hr) {
        char code[16];
        std::snprintf(code, sizeof code, "0x%08lX", static_cast<unsigned long>(hr));
        error = std::string(what) + " (" + code + ")";
        return false;
    };
    bool chosen = false;
    {
        IFileDialog* dialog = nullptr;
        const HRESULT made = kind == 1 ? CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(reinterpret_cast<IFileSaveDialog**>(&dialog)))
                                       : CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(reinterpret_cast<IFileOpenDialog**>(&dialog)));
        if (FAILED(made)) {
            if (ours) CoUninitialize();
            return fail("cannot make the system's file dialog", made);
        }
        FILEOPENDIALOGOPTIONS options = 0;
        dialog->GetOptions(&options);
        options |= FOS_FORCEFILESYSTEM;
        if (kind == 0) options |= FOS_FILEMUSTEXIST | FOS_PATHMUSTEXIST;
        if (kind == 1) options |= FOS_OVERWRITEPROMPT | FOS_PATHMUSTEXIST;
        if (kind == 2) options |= FOS_PICKFOLDERS;
        dialog->SetOptions(options);
        if (!title.empty()) dialog->SetTitle(widen(title).c_str());
        // The filters, kept while the dialog is up.
        std::vector<std::wstring> texts;
        texts.reserve(filters.size() * 2);
        std::vector<COMDLG_FILTERSPEC> specs;
        for (const auto& [what, pattern] : filters) {
            texts.push_back(widen(what));
            texts.push_back(widen(pattern));
        }
        for (size_t i = 0; i < filters.size(); i++) specs.push_back(COMDLG_FILTERSPEC{texts[2 * i].c_str(), texts[2 * i + 1].c_str()});
        if (kind != 2 && !specs.empty()) {
            dialog->SetFileTypes(static_cast<UINT>(specs.size()), specs.data());
            dialog->SetFileTypeIndex(1);
            // A name typed without an extension gets the first filter's first one, when saving.
            const std::string& first = filters[0].second;
            const size_t dot = first.find("*.");
            if (kind == 1 && dot != std::string::npos) {
                std::string ext = first.substr(dot + 2, first.find(';') == std::string::npos ? std::string::npos : first.find(';') - dot - 2);
                if (!ext.empty() && ext.find('*') == std::string::npos) dialog->SetDefaultExtension(widen(ext).c_str());
            }
        }
        if (!startDir.empty()) {
            IShellItem* folder = nullptr;
            if (SUCCEEDED(SHCreateItemFromParsingName(widen(startDir).c_str(), nullptr, IID_PPV_ARGS(&folder)))) {
                dialog->SetFolder(folder);
                folder->Release();
            }
        }
        if (kind == 1 && !name.empty()) dialog->SetFileName(widen(name).c_str());
        HWND parent = nullptr;
        if (owner != nullptr) parent = static_cast<WinWindow*>(owner)->hwnd;
        const HRESULT shown = dialog->Show(parent);
        if (SUCCEEDED(shown)) {
            IShellItem* item = nullptr;
            if (SUCCEEDED(dialog->GetResult(&item))) {
                PWSTR chosenPath = nullptr;
                if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &chosenPath))) {
                    path = narrow(chosenPath, static_cast<int>(wcslen(chosenPath)));
                    CoTaskMemFree(chosenPath);
                    chosen = true;
                }
                item->Release();
            }
        } else if (shown != HRESULT_FROM_WIN32(ERROR_CANCELLED)) {
            dialog->Release();
            if (ours) CoUninitialize();
            return fail("the system's file dialog failed", shown);
        }
        dialog->Release();
    }
    if (ours) CoUninitialize();
    return chosen;
}

LRESULT CALLBACK WinPlatform::windowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    if (thePlatform != nullptr) {
        if (hwnd == thePlatform->helper) return thePlatform->helperMessage(message, wParam, lParam);
        auto found = thePlatform->windows.find(hwnd);
        if (found != thePlatform->windows.end()) return found->second->handle(message, wParam, lParam);
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

LRESULT WinWindow::handle(UINT message, WPARAM wParam, LPARAM lParam) {
    RawEvent e;
    switch (message) {
        case WM_PAINT:
            ValidateRect(hwnd, nullptr);
            if (onExpose) onExpose();
            return 0;
        case WM_ERASEBKGND:
            return 1;

        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            e.kind = RawEvent::Resize;
            e.width = LOWORD(lParam);
            e.height = HIWORD(lParam);
            emit(e);
            return 0;
        case WM_GETMINMAXINFO: {
            auto* info = reinterpret_cast<MINMAXINFO*>(lParam);
            if (minWidth > 0 || minHeight > 0) {
                const SIZE least = outerSize(std::max(minWidth, 1), std::max(minHeight, 1));
                info->ptMinTrackSize.x = least.cx;
                info->ptMinTrackSize.y = least.cy;
            }
            if (maxWidth > 0 && maxHeight > 0) {
                const SIZE most = outerSize(maxWidth, maxHeight);
                info->ptMaxTrackSize.x = most.cx;
                info->ptMaxTrackSize.y = most.cy;
            }
            return 0;
        }
        case WM_DPICHANGED: {
            // The window has moved to a screen of another density: Windows says where it
            // should now be, and the size event that follows says how large.
            const RECT* suggested = reinterpret_cast<const RECT*>(lParam);
            e.kind = RawEvent::Scale;
            e.scale = scale();
            emit(e);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left, suggested->bottom - suggested->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        // While an edge or the title bar is dragged Windows runs a loop of its own and ours
        // gets no turn: a timer keeps the program's own timers and tasks going meanwhile.
        case WM_ENTERSIZEMOVE:
            SetTimer(hwnd, kIdleTimer, 10, nullptr);
            return 0;
        case WM_EXITSIZEMOVE:
            KillTimer(hwnd, kIdleTimer);
            return 0;
        case WM_TIMER:
            if (wParam == kIdleTimer && platform.onIdle) platform.onIdle();
            return 0;

        case WM_MOUSEMOVE: {
            const int x = GET_X_LPARAM(lParam), y = GET_Y_LPARAM(lParam);
            if (!tracking) {
                TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, hwnd, 0};
                TrackMouseEvent(&track);
                tracking = true;
            }
            if (!inside) {
                inside = true;
                SetCursor(systemCursor());
            }
            e.kind = RawEvent::PointerMove;
            e.x = x;
            e.y = y;
            e.dx = haveLast ? x - lastX : 0;
            e.dy = haveLast ? y - lastY : 0;
            e.buttons = buttonsOf(wParam);
            e.modifiers = modifiersNow();
            haveLast = true;
            lastX = x;
            lastY = y;
            if (pointerMode == PointerMode::Locked) {
                POINT middle;
                centre(middle);
                if (x == middle.x && y == middle.y) return 0;  // our own putting it back
                lastX = middle.x;
                lastY = middle.y;
                ClientToScreen(hwnd, &middle);
                SetCursorPos(middle.x, middle.y);
            }
            emit(e);
            return 0;
        }
        case WM_MOUSELEAVE:
            tracking = false;
            inside = false;
            haveLast = false;
            e.kind = RawEvent::PointerLeave;
            emit(e);
            return 0;
        case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN: case WM_XBUTTONDOWN:
        case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP: case WM_XBUTTONUP: {
            const bool down = message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_MBUTTONDOWN || message == WM_XBUTTONDOWN;
            e.kind = down ? RawEvent::PointerDown : RawEvent::PointerUp;
            e.x = GET_X_LPARAM(lParam);
            e.y = GET_Y_LPARAM(lParam);
            if (message == WM_LBUTTONDOWN || message == WM_LBUTTONUP) e.button = 0;
            else if (message == WM_RBUTTONDOWN || message == WM_RBUTTONUP) e.button = 1;
            else if (message == WM_MBUTTONDOWN || message == WM_MBUTTONUP) e.button = 2;
            else e.button = GET_XBUTTON_WPARAM(wParam) == XBUTTON1 ? 3 : 4;
            e.buttons = buttonsOf(wParam);
            e.modifiers = modifiersNow();
            // A press holds the pointer to this window until every button is up again, so a
            // drag that leaves the window is still followed.
            if (down) SetCapture(hwnd);
            else if (e.buttons == 0 && GetCapture() == hwnd) ReleaseCapture();
            emit(e);
            return message == WM_XBUTTONDOWN || message == WM_XBUTTONUP ? TRUE : 0;
        }
        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL: {
            POINT at = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};  // on the screen
            ScreenToClient(hwnd, &at);
            const double notches = GET_WHEEL_DELTA_WPARAM(wParam) / static_cast<double>(WHEEL_DELTA);
            e.kind = RawEvent::Wheel;
            e.x = at.x;
            e.y = at.y;
            if (message == WM_MOUSEWHEEL) e.dy = notches;
            else e.dx = -notches;  // Windows counts a tilt to the right as positive
            e.modifiers = modifiersNow();
            emit(e);
            return 0;
        }

        case WM_KEYDOWN: case WM_SYSKEYDOWN: case WM_KEYUP: case WM_SYSKEYUP: {
            const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
            e.kind = down ? RawEvent::KeyDown : RawEvent::KeyUp;
            // A key the input method took is its own, where the program shows what is composed (where
            // it does not, it comes as always: a game goes on being steered with a method on).
            if (shows && wParam == VK_PROCESSKEY) return 0;
            e.key = keyOf(wParam, lParam);
            e.letter = letterOf(wParam);
            e.modifiers = modifiersNow();
            // With Num Lock on, Shift and a number-pad digit is Windows' End, Down, ... and it lets
            // go of Shift for that key (a made-up Shift up before, a Shift down after). Num Lock on
            // and the key not a digit can only mean Shift is held.
            if (((e.key >= Key::Numpad0 && e.key <= Key::Numpad9) || e.key == Key::NumpadDecimal)
                && !(wParam >= VK_NUMPAD0 && wParam <= VK_NUMPAD9) && wParam != VK_DECIMAL
                && (GetKeyState(VK_NUMLOCK) & 1) != 0)
                e.modifiers |= kShift;
            e.repeat = down && (lParam & (1 << 30)) != 0;
            emit(e);
            // Alt with a key is also Windows' own (Alt+F4 closes, Alt+Space opens the window's menu).
            if (message == WM_SYSKEYDOWN || message == WM_SYSKEYUP) return DefWindowProcW(hwnd, message, wParam, lParam);
            return 0;
        }
        case WM_SYSCOMMAND:
            // Alt or F10 on its own would put the window into a menu it does not have.
            if ((wParam & 0xFFF0) == SC_KEYMENU && lParam == 0) return 0;
            return DefWindowProcW(hwnd, message, wParam, lParam);
        case WM_CHAR: {
            const wchar_t unit = static_cast<wchar_t>(wParam);
            if (unit >= 0xD800 && unit < 0xDC00) {
                highSurrogate = unit;  // the first half of a character outside the basic plane
                return 0;
            }
            wchar_t units[2] = {unit, 0};
            int count = 1;
            if (unit >= 0xDC00 && unit < 0xE000) {
                if (highSurrogate == 0) return 0;
                units[0] = highSurrogate;
                units[1] = unit;
                count = 2;
            }
            highSurrogate = 0;
            if (count == 1 && (unit < 32 || unit == 127)) return 0;  // Enter, Backspace and the like come as keys
            e.kind = RawEvent::Text;
            e.text = narrow(units, count);
            emit(e);
            return 0;
        }

        // An input method's text, where the program shows it: none of the method's own window, and no
        // WM_CHAR for what was chosen, which DefWindowProc would make of these.
        case WM_IME_SETCONTEXT:
            if (shows) lParam &= ~static_cast<LPARAM>(ISC_SHOWUICOMPOSITIONWINDOW);
            return DefWindowProcW(hwnd, message, wParam, lParam);
        case WM_IME_STARTCOMPOSITION:
            if (!shows) return DefWindowProcW(hwnd, message, wParam, lParam);
            placeMethod();
            return 0;
        case WM_IME_COMPOSITION:
            if (!shows) return DefWindowProcW(hwnd, message, wParam, lParam);
            composed(lParam);
            return 0;
        case WM_IME_ENDCOMPOSITION:
            if (!shows) return DefWindowProcW(hwnd, message, wParam, lParam);
            e.kind = RawEvent::Compose;  // its text empty: done, or given up
            emit(e);
            return 0;

        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            e.kind = RawEvent::Focus;
            e.on = message == WM_SETFOCUS;
            if (!e.on && pointerMode == PointerMode::Locked) ClipCursor(nullptr);
            emit(e);
            return 0;
        case WM_SETCURSOR:
            if (LOWORD(lParam) == HTCLIENT) {
                SetCursor(systemCursor());
                return TRUE;
            }
            return DefWindowProcW(hwnd, message, wParam, lParam);

        case WM_DROPFILES: {
            HDROP drop = reinterpret_cast<HDROP>(wParam);
            POINT at = {0, 0};
            DragQueryPoint(drop, &at);
            e.kind = RawEvent::FilesDropped;
            e.x = at.x;
            e.y = at.y;
            const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
            for (UINT i = 0; i < count; i++) {
                const UINT length = DragQueryFileW(drop, i, nullptr, 0);
                std::wstring path(length + 1, L'\0');
                DragQueryFileW(drop, i, path.data(), length + 1);
                e.files.push_back(narrow(path.c_str(), static_cast<int>(length)));
            }
            DragFinish(drop);
            emit(e);
            return 0;
        }

        case WM_CLOSE:
            e.kind = RawEvent::Close;
            emit(e);
            return 0;  // closing is the program's to do

        // Apps made light or dark, or another accent chosen, in Settings (each window is told).
        case WM_SETTINGCHANGE:
            if (lParam != 0 && wcscmp(reinterpret_cast<const wchar_t*>(lParam), L"ImmersiveColorSet") == 0 && platform.onAppearanceChanged)
                platform.onAppearanceChanged();
            return DefWindowProcW(hwnd, message, wParam, lParam);
        case 0x0320:  // WM_DWMCOLORIZATIONCOLORCHANGED: the accent
            if (platform.onAppearanceChanged) platform.onAppearanceChanged();
            return DefWindowProcW(hwnd, message, wParam, lParam);
        default:
            return DefWindowProcW(hwnd, message, wParam, lParam);
    }
}

}  // namespace

Platform* Platform::get(std::string& error) {
    Platform* other = nullptr;
    if (overriddenPlatform(other, error)) return other;
    static std::string failure;
    static bool tried = false;
    if (!tried) {
        tried = true;
        auto* platform = new WinPlatform();  // lives as long as the program
        if (platform->start(failure)) thePlatform = platform;
    }
    if (thePlatform == nullptr) error = failure;
    return thePlatform;
}

}  // namespace ww::jade

#elif !defined(WW_WAYLAND)  // on Linux with Wayland: platform_linux.cpp

#include "platform.h"

namespace ww::jade {

Platform* Platform::get(std::string& error) {
    Platform* other = nullptr;
    if (overriddenPlatform(other, error)) return other;
    error = "windows are there on Windows only so far";
    return nullptr;
}

}  // namespace ww::jade

#endif
