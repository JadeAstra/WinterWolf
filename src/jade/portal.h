// Jade's native layer on Linux: the desktop portal (xdg-desktop-portal), over D-Bus.
//
// What a desktop says of itself and shows on a program's behalf, the same way under KDE and
// GNOME: whether it is dark, its accent colour, and its file dialog. libdbus is opened when
// first needed (dlopen), so that ww runs where it is missing; there each answer is "cannot
// be told", and the dialog an error. Elsewhere than Linux, the same.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "platform.h"

namespace ww::jade::portal {

// org.freedesktop.appearance's color-scheme: 1 dark, 2 light, 0 no preference; -1 where it
// cannot be told (no D-Bus, no portal, or one too old to say).
int colorScheme();

// org.freedesktop.appearance's accent-color, as 0xRRGGBB; false where the desktop has none.
bool accentColor(uint32_t& rgb);

// Another of the portal's settings that is a string (`org.gnome.desktop.wm.preferences`,
// `button-layout`); false where there is none.
bool textSetting(const std::string& group, const std::string& key, std::string& value);

// Calls `changed` (on a thread of its own) each time the desktop says it has been made light or
// dark, or given another accent colour (the portal's SettingChanged); listened for from the first
// call on, for as long as the program runs.
void watchAppearance(std::function<void()> changed);

// The desktop's dialog for a file to open (kind 0), to save to (1), or a folder (2), as
// Platform::chooseFile asks for it, waited for on the calling thread. `parent` is the window
// it is in front of, as the portal names one ("wayland:<handle>"), or empty.
bool chooseFile(int kind, const std::string& title, const std::vector<std::pair<std::string, std::string>>& filters, const std::string& startDir,
                const std::string& name, const std::string& parent, std::string& path, std::string& error);

// ---- The tray and notifications (o-snips-tray), as Platform's tray calls have them ----
// A tray icon is a StatusNotifierItem (KDE's, which GNOME shows with its AppIndicator extension)
// with a com.canonical.dbusmenu for its menu, served on a connection and a thread of its own; a
// notification is the desktop's (org.freedesktop.Notifications). What the user does goes to
// `events` on that thread: kind 0 the icon clicked, 1 an entry of its menu chosen, 2 a
// notification clicked. trayStart is called before the rest (again, it gives what it gave):
// false with `error` where there is no session bus.
bool trayStart(std::function<void(int tray, int kind, int item)> events, std::string& error);
// An icon, its number; `shown` whether the desktop has a tray (a StatusNotifierWatcher) now.
int trayAdd(const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip, bool& shown);
void traySet(int tray, const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip);
void trayMenu(int tray, const std::vector<TrayMenuItem>& menu);
void trayRemove(int tray);
// A notification with the icon's picture, its number (what a click on it says).
int notify(int tray, const std::string& title, const std::string& message);

}  // namespace ww::jade::portal
