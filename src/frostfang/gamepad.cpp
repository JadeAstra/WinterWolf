// Game controllers: see gamepad.h.

#include "gamepad.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstring>

#if defined(_WIN32)
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <xinput.h>
#elif defined(__linux__)
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#include <cerrno>
#endif

#include "../section_frostfang.h"  // last: this file's own code goes in its section (D161)

namespace ww::frostfang {

namespace {

int64_t nowMillis() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void press(PadState& pad, PadButton button, bool down) {
    const uint32_t bit = 1u << static_cast<int>(button);
    pad.buttons = down ? (pad.buttons | bit) : (pad.buttons & ~bit);
}

}  // namespace

#if defined(_WIN32)

// ---- XInput ----
// xinput1_4.dll (Windows 8 on), found as it runs, so that ww asks for nothing at start. Asking a
// place with nothing in it takes a while (a millisecond and more, as XInput looks for a device),
// so the empty places are asked again only once a second: a pad plugged in is found within one.

namespace {

using GetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
using SetState = DWORD(WINAPI*)(DWORD, XINPUT_VIBRATION*);
GetState getState = nullptr;
SetState setState = nullptr;
bool loaded = false;
bool present[XUSER_MAX_COUNT] = {};
int64_t lookedAt[XUSER_MAX_COUNT] = {};

void load() {
    if (loaded) return;
    loaded = true;
    for (const wchar_t* name : {L"xinput1_4.dll", L"xinput9_1_0.dll"}) {
        HMODULE module = LoadLibraryW(name);
        if (module == nullptr) continue;
        getState = reinterpret_cast<GetState>(reinterpret_cast<void*>(GetProcAddress(module, "XInputGetState")));
        setState = reinterpret_cast<SetState>(reinterpret_cast<void*>(GetProcAddress(module, "XInputSetState")));
        if (getState != nullptr) return;
    }
}

float stick(SHORT v) { return std::clamp(v / 32767.0f, -1.0f, 1.0f); }

}  // namespace

void padsPoll(std::vector<PadState>& pads) {
    pads.assign(kPadPlaces, PadState());
    load();
    if (getState == nullptr) return;
    const int64_t now = nowMillis();
    for (DWORD i = 0; i < XUSER_MAX_COUNT; i++) {
        if (!present[i] && now - lookedAt[i] < 1000 && lookedAt[i] != 0) continue;
        lookedAt[i] = now;
        XINPUT_STATE s = {};
        present[i] = getState(i, &s) == ERROR_SUCCESS;
        if (!present[i]) continue;
        PadState& pad = pads[i];
        pad.connected = true;
        pad.name = "Xbox controller (XInput " + std::to_string(i + 1) + ")";
        pad.canRumble = setState != nullptr;
        const WORD b = s.Gamepad.wButtons;
        press(pad, PadButton::South, b & XINPUT_GAMEPAD_A);
        press(pad, PadButton::East, b & XINPUT_GAMEPAD_B);
        press(pad, PadButton::West, b & XINPUT_GAMEPAD_X);
        press(pad, PadButton::North, b & XINPUT_GAMEPAD_Y);
        press(pad, PadButton::Back, b & XINPUT_GAMEPAD_BACK);
        press(pad, PadButton::Start, b & XINPUT_GAMEPAD_START);
        press(pad, PadButton::LeftStick, b & XINPUT_GAMEPAD_LEFT_THUMB);
        press(pad, PadButton::RightStick, b & XINPUT_GAMEPAD_RIGHT_THUMB);
        press(pad, PadButton::LeftShoulder, b & XINPUT_GAMEPAD_LEFT_SHOULDER);
        press(pad, PadButton::RightShoulder, b & XINPUT_GAMEPAD_RIGHT_SHOULDER);
        press(pad, PadButton::Up, b & XINPUT_GAMEPAD_DPAD_UP);
        press(pad, PadButton::Down, b & XINPUT_GAMEPAD_DPAD_DOWN);
        press(pad, PadButton::Left, b & XINPUT_GAMEPAD_DPAD_LEFT);
        press(pad, PadButton::Right, b & XINPUT_GAMEPAD_DPAD_RIGHT);
        pad.axes[0] = stick(s.Gamepad.sThumbLX);
        pad.axes[1] = -stick(s.Gamepad.sThumbLY);  // XInput's up is positive
        pad.axes[2] = stick(s.Gamepad.sThumbRX);
        pad.axes[3] = -stick(s.Gamepad.sThumbRY);
        pad.axes[4] = s.Gamepad.bLeftTrigger / 255.0f;
        pad.axes[5] = s.Gamepad.bRightTrigger / 255.0f;
    }
}

void padRumble(int place, float low, float high, int) {
    load();
    if (setState == nullptr || place < 0 || place >= static_cast<int>(XUSER_MAX_COUNT) || !present[place]) return;
    XINPUT_VIBRATION v;
    v.wLeftMotorSpeed = static_cast<WORD>(std::clamp(low, 0.0f, 1.0f) * 65535);
    v.wRightMotorSpeed = static_cast<WORD>(std::clamp(high, 0.0f, 1.0f) * 65535);
    setState(static_cast<DWORD>(place), &v);
}

#elif defined(__linux__)

// ---- evdev ----
// Each /dev/input/event* the kernel says has a gamepad's buttons (BTN_GAMEPAD) and a stick
// (ABS_X), read without waiting; the folder looked through again once a second for pads plugged
// in. A desktop session may read them (systemd gives the user of the seat joysticks' device files);
// elsewhere the user has to be in the group `input`. The kernel's names for the four face buttons
// are by place (Documentation/input/gamepad.rst: BTN_NORTH the top one, BTN_WEST the left), except
// that its driver for Xbox controllers (xpad) sends BTN_X for X, the left one, and BTN_Y for Y,
// the top, where BTN_X is BTN_NORTH's number: those two are swapped back for it.

namespace {

struct Device {
    int fd = -1;
    std::string path;
    bool xpad = false;
    int place = -1;
    input_absinfo abs[ABS_CNT] = {};
    bool hasAbs[ABS_CNT] = {};
    PadState state;
    int effect = -1;
};
// Made at first use and never destroyed: a destructor run at exit is code of Frostfang's section,
// which a program ff builds without Frostfang leaves out (plans/frostfang-plan.html, part F0; on
// Linux a global vector's destructor crashed hello as it ended).
std::vector<Device*>& devices() {
    static auto* list = new std::vector<Device*>();
    return *list;
}
int64_t scannedAt = 0;
void key(Device& d, int code, bool down);
void axis(Device& d, int code, int value);

bool bit(const unsigned long* bits, int n) {
    const int per = static_cast<int>(sizeof(unsigned long) * 8);
    return (bits[n / per] >> (n % per)) & 1;
}

// From the device's range to -1..1 (a stick) or 0..1 (a trigger).
float scaled(const Device& d, int code, int value, bool trigger) {
    const input_absinfo& a = d.abs[code];
    if (a.maximum <= a.minimum) return 0;
    const float t = (value - a.minimum) / static_cast<float>(a.maximum - a.minimum);
    return trigger ? std::clamp(t, 0.0f, 1.0f) : std::clamp(t * 2 - 1, -1.0f, 1.0f);
}

void openPad(const std::string& path) {
    int fd = ::open(path.c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) return;
    unsigned long keys[(KEY_CNT + 63) / 64] = {}, axes[(ABS_CNT + 63) / 64] = {}, effects[(FF_CNT + 63) / 64] = {};
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof keys), keys) < 0 || ioctl(fd, EVIOCGBIT(EV_ABS, sizeof axes), axes) < 0 || !bit(keys, BTN_GAMEPAD) ||
        !bit(axes, ABS_X)) {
        close(fd);
        return;
    }
    auto* d = new Device();
    d->fd = fd;
    d->path = path;
    char name[256] = {};
    ioctl(fd, EVIOCGNAME(sizeof name - 1), name);
    d->state.name = name;
    input_id id = {};
    ioctl(fd, EVIOCGID, &id);
    std::string lower = d->state.name;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    d->xpad = id.vendor == 0x045e || lower.find("x-box") != std::string::npos || lower.find("xbox") != std::string::npos;
    for (int code = 0; code < ABS_CNT; code++) {
        if (!bit(axes, code)) continue;
        d->hasAbs[code] = ioctl(fd, EVIOCGABS(code), &d->abs[code]) >= 0;
    }
    d->state.canRumble = ioctl(fd, EVIOCGBIT(EV_FF, sizeof effects), effects) >= 0 && bit(effects, FF_RUMBLE);
    d->state.connected = true;
    // The first free place.
    bool taken[kPadPlaces] = {};
    for (Device* other : devices()) taken[other->place] = true;
    for (int i = 0; i < kPadPlaces && d->place < 0; i++)
        if (!taken[i]) d->place = i;
    if (d->place < 0) {
        close(fd);
        delete d;
        return;
    }
    // What is held already, and where the sticks are: events come only for changes.
    unsigned long held[(KEY_CNT + 63) / 64] = {};
    if (ioctl(fd, EVIOCGKEY(sizeof held), held) >= 0)
        for (int code = BTN_MISC; code < BTN_DIGI; code++)
            if (bit(held, code)) key(*d, code, true);
    for (int code = BTN_DPAD_UP; code <= BTN_DPAD_RIGHT; code++)
        if (bit(held, code)) key(*d, code, true);
    for (int code = 0; code < ABS_CNT; code++)
        if (d->hasAbs[code]) axis(*d, code, d->abs[code].value);
    devices().push_back(d);
}

void scan() {
    DIR* dir = opendir("/dev/input");
    if (dir == nullptr) return;
    while (dirent* entry = readdir(dir)) {
        if (std::strncmp(entry->d_name, "event", 5) != 0) continue;
        const std::string path = std::string("/dev/input/") + entry->d_name;
        bool known = false;
        for (Device* d : devices()) known = known || d->path == path;
        if (!known) openPad(path);
    }
    closedir(dir);
}

void key(Device& d, int code, bool down) {
    PadState& s = d.state;
    switch (code) {
        case BTN_SOUTH: press(s, PadButton::South, down); break;
        case BTN_EAST: press(s, PadButton::East, down); break;
        case BTN_NORTH: press(s, d.xpad ? PadButton::West : PadButton::North, down); break;  // BTN_X
        case BTN_WEST: press(s, d.xpad ? PadButton::North : PadButton::West, down); break;   // BTN_Y
        case BTN_SELECT: press(s, PadButton::Back, down); break;
        case BTN_START: press(s, PadButton::Start, down); break;
        case BTN_MODE: press(s, PadButton::Guide, down); break;
        case BTN_THUMBL: press(s, PadButton::LeftStick, down); break;
        case BTN_THUMBR: press(s, PadButton::RightStick, down); break;
        case BTN_TL: press(s, PadButton::LeftShoulder, down); break;
        case BTN_TR: press(s, PadButton::RightShoulder, down); break;
        case BTN_DPAD_UP: press(s, PadButton::Up, down); break;
        case BTN_DPAD_DOWN: press(s, PadButton::Down, down); break;
        case BTN_DPAD_LEFT: press(s, PadButton::Left, down); break;
        case BTN_DPAD_RIGHT: press(s, PadButton::Right, down); break;
        // Triggers that are only buttons (some pads send both): full or none, where there is no axis.
        case BTN_TL2: if (!d.hasAbs[ABS_Z]) s.axes[4] = down ? 1.0f : 0.0f; break;
        case BTN_TR2: if (!d.hasAbs[ABS_RZ]) s.axes[5] = down ? 1.0f : 0.0f; break;
        default: break;
    }
}

void axis(Device& d, int code, int value) {
    PadState& s = d.state;
    switch (code) {
        case ABS_X: s.axes[0] = scaled(d, code, value, false); break;
        case ABS_Y: s.axes[1] = scaled(d, code, value, false); break;
        case ABS_RX: s.axes[2] = scaled(d, code, value, false); break;
        case ABS_RY: s.axes[3] = scaled(d, code, value, false); break;
        case ABS_Z: s.axes[4] = scaled(d, code, value, true); break;
        case ABS_RZ: s.axes[5] = scaled(d, code, value, true); break;
        case ABS_HAT0X:
            press(s, PadButton::Left, value < 0);
            press(s, PadButton::Right, value > 0);
            break;
        case ABS_HAT0Y:
            press(s, PadButton::Up, value < 0);
            press(s, PadButton::Down, value > 0);
            break;
        default: break;
    }
}

}  // namespace

void padsPoll(std::vector<PadState>& pads) {
    pads.assign(kPadPlaces, PadState());
    const int64_t now = nowMillis();
    if (scannedAt == 0 || now - scannedAt >= 1000) {
        scannedAt = now;
        scan();
    }
    for (size_t i = 0; i < devices().size();) {
        Device& d = *devices()[i];
        input_event events[64];
        bool gone = false;
        for (;;) {
            const ssize_t got = read(d.fd, events, sizeof events);
            if (got <= 0) {
                gone = got == 0 || (errno != EAGAIN && errno != EINTR);
                break;
            }
            for (size_t e = 0; e < static_cast<size_t>(got) / sizeof(input_event); e++) {
                if (events[e].type == EV_KEY) key(d, events[e].code, events[e].value != 0);
                else if (events[e].type == EV_ABS) axis(d, events[e].code, events[e].value);
            }
        }
        if (gone) {
            close(d.fd);
            delete devices()[i];
            devices().erase(devices().begin() + static_cast<std::ptrdiff_t>(i));
            continue;
        }
        pads[d.place] = d.state;
        i++;
    }
}

void padRumble(int place, float low, float high, int millis) {
    for (Device* d : devices()) {
        if (d->place != place || !d->state.canRumble) continue;
        ff_effect effect = {};
        effect.type = FF_RUMBLE;
        effect.id = static_cast<short>(d->effect);
        effect.u.rumble.strong_magnitude = static_cast<uint16_t>(std::clamp(low, 0.0f, 1.0f) * 65535);
        effect.u.rumble.weak_magnitude = static_cast<uint16_t>(std::clamp(high, 0.0f, 1.0f) * 65535);
        effect.replay.length = static_cast<uint16_t>(std::clamp(millis, 0, 65535));
        if (ioctl(d->fd, EVIOCSFF, &effect) < 0) return;
        d->effect = effect.id;
        input_event play = {};
        play.type = EV_FF;
        play.code = static_cast<uint16_t>(d->effect);
        play.value = low > 0 || high > 0 ? 1 : 0;
        if (write(d->fd, &play, sizeof play) < 0) {
        }
    }
}

#else

void padsPoll(std::vector<PadState>& pads) { pads.assign(kPadPlaces, PadState()); }
void padRumble(int, float, float, int) {}

#endif

}  // namespace ww::frostfang
