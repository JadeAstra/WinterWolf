// Game controllers (Frostfang, part E1): what each one connected is doing, asked for when the
// game wants it. XInput on Windows (the Xbox controllers, and the many made to look like one to
// Windows); evdev on Linux (/dev/input/event*: any the kernel takes for a gamepad, Xbox's and
// PlayStation's among them). The buttons are named by where they are, as on every maker's pad
// alike: south is Xbox's A and PlayStation's cross, east B and circle, west X and square, north Y
// and triangle.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ww::frostfang {

// The buttons, in the order of Frostfang's PadButton; a pad's `buttons` has bit 1 << the place for each held.
enum class PadButton : int {
    South, East, West, North, Back, Start, Guide, LeftStick, RightStick, LeftShoulder, RightShoulder, Up, Down, Left, Right,
};
// The axes, in the order of Jade's PadAxis: the sticks from -1 to 1, right and down positive; the
// triggers from 0 to 1.
enum class PadAxis : int { LeftX, LeftY, RightX, RightY, LeftTrigger, RightTrigger };
const int kPadAxes = 6;

struct PadState {
    bool connected = false;
    std::string name;
    uint32_t buttons = 0;
    float axes[kPadAxes] = {};
    bool canRumble = false;
};

// How many places there are for pads (a pad keeps its place while it stays connected; a new one
// takes the first free), and what each holds now: read afresh from the system by poll().
const int kPadPlaces = 8;
void padsPoll(std::vector<PadState>& pads);
// Shakes a pad: the low (left, heavy) and high (right, light) motors from 0 to 1, for `millis`
// (Linux; on Windows until told again: the caller stops it).
void padRumble(int place, float low, float high, int millis);
// In place of the system's, where set: the controllers of the browsers a game is served to (W1).
extern void (*padsSource)(std::vector<PadState>& pads);
inline void setPadsSource(void (*source)(std::vector<PadState>&)) { padsSource = source; }

}  // namespace ww::frostfang
