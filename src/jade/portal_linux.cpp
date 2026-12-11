// Jade's native layer on Linux: the desktop portal over D-Bus; see portal.h.

#include "portal.h"

#if defined(__linux__)
#include <dlfcn.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <map>
#include <cstring>
#include <mutex>
#include <thread>
#endif

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::jade::portal {

#if defined(__linux__)

namespace {

// ---- libdbus, as far as it is used ----
// A connection and a message only through pointers; an error and an iterator laid out by the
// caller, as libdbus's headers lay them out (the iterator given more room than it takes), so
// that no header of libdbus is needed to build ww.

struct DBusConnection;
struct DBusMessage;
struct DBusError {
    const char* name;
    const char* message;
    unsigned int bits;
    void* padding;
};
struct DBusMessageIter {
    alignas(8) unsigned char room[128];
};
using dbool = uint32_t;
const int kSessionBus = 0;
const int kTypeByte = 'y', kTypeBoolean = 'b', kTypeInt32 = 'i', kTypeUint32 = 'u', kTypeDouble = 'd', kTypeString = 's', kTypeObjectPath = 'o',
          kTypeArray = 'a', kTypeVariant = 'v', kTypeStruct = 'r', kTypeDictEntry = 'e';

struct Dbus {
    dbool (*threads_init_default)() = nullptr;
    void (*error_init)(DBusError*) = nullptr;
    void (*error_free)(DBusError*) = nullptr;
    dbool (*error_is_set)(const DBusError*) = nullptr;
    DBusConnection* (*bus_get_private)(int, DBusError*) = nullptr;
    const char* (*bus_get_unique_name)(DBusConnection*) = nullptr;
    void (*bus_add_match)(DBusConnection*, const char*, DBusError*) = nullptr;
    void (*connection_set_exit_on_disconnect)(DBusConnection*, dbool) = nullptr;
    void (*connection_close)(DBusConnection*) = nullptr;
    void (*connection_unref)(DBusConnection*) = nullptr;
    DBusMessage* (*connection_send_with_reply_and_block)(DBusConnection*, DBusMessage*, int, DBusError*) = nullptr;
    dbool (*connection_read_write)(DBusConnection*, int) = nullptr;
    DBusMessage* (*connection_pop_message)(DBusConnection*) = nullptr;
    DBusMessage* (*message_new_method_call)(const char*, const char*, const char*, const char*) = nullptr;
    void (*message_unref)(DBusMessage*) = nullptr;
    dbool (*message_is_signal)(DBusMessage*, const char*, const char*) = nullptr;
    const char* (*message_get_path)(DBusMessage*) = nullptr;
    void (*message_iter_init_append)(DBusMessage*, DBusMessageIter*) = nullptr;
    dbool (*message_iter_append_basic)(DBusMessageIter*, int, const void*) = nullptr;
    dbool (*message_iter_append_fixed_array)(DBusMessageIter*, int, const void*, int) = nullptr;
    dbool (*message_iter_open_container)(DBusMessageIter*, int, const char*, DBusMessageIter*) = nullptr;
    dbool (*message_iter_close_container)(DBusMessageIter*, DBusMessageIter*) = nullptr;
    dbool (*message_iter_init)(DBusMessage*, DBusMessageIter*) = nullptr;
    int (*message_iter_get_arg_type)(DBusMessageIter*) = nullptr;
    void (*message_iter_recurse)(DBusMessageIter*, DBusMessageIter*) = nullptr;
    void (*message_iter_get_basic)(DBusMessageIter*, void*) = nullptr;
    dbool (*message_iter_next)(DBusMessageIter*) = nullptr;
    // For the tray, which serves calls as well as making them.
    dbool (*connection_send)(DBusConnection*, DBusMessage*, uint32_t*) = nullptr;
    DBusMessage* (*message_new_method_return)(DBusMessage*) = nullptr;
    DBusMessage* (*message_new_error)(DBusMessage*, const char*, const char*) = nullptr;
    DBusMessage* (*message_new_signal)(const char*, const char*, const char*) = nullptr;
    int (*message_get_type)(DBusMessage*) = nullptr;
    const char* (*message_get_member)(DBusMessage*) = nullptr;
    const char* (*message_get_interface)(DBusMessage*) = nullptr;
    const char* (*message_get_destination)(DBusMessage*) = nullptr;
    uint32_t (*message_get_reply_serial)(DBusMessage*) = nullptr;
};

// libdbus, opened the first time it is wanted; null where it is not installed.
const Dbus* dbus() {
    static const Dbus* const loaded = []() -> const Dbus* {
        void* lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
        if (lib == nullptr) return nullptr;
        static Dbus d;
        bool ok = true;
#define WW_DBUS(name) ok = ((d.name = reinterpret_cast<decltype(d.name)>(dlsym(lib, "dbus_" #name))) != nullptr) && ok
        WW_DBUS(threads_init_default);
        WW_DBUS(error_init);
        WW_DBUS(error_free);
        WW_DBUS(error_is_set);
        WW_DBUS(bus_get_private);
        WW_DBUS(bus_get_unique_name);
        WW_DBUS(bus_add_match);
        WW_DBUS(connection_set_exit_on_disconnect);
        WW_DBUS(connection_close);
        WW_DBUS(connection_unref);
        WW_DBUS(connection_send_with_reply_and_block);
        WW_DBUS(connection_read_write);
        WW_DBUS(connection_pop_message);
        WW_DBUS(message_new_method_call);
        WW_DBUS(message_unref);
        WW_DBUS(message_is_signal);
        WW_DBUS(message_get_path);
        WW_DBUS(message_iter_init_append);
        WW_DBUS(message_iter_append_basic);
        WW_DBUS(message_iter_append_fixed_array);
        WW_DBUS(message_iter_open_container);
        WW_DBUS(message_iter_close_container);
        WW_DBUS(message_iter_init);
        WW_DBUS(message_iter_get_arg_type);
        WW_DBUS(message_iter_recurse);
        WW_DBUS(message_iter_get_basic);
        WW_DBUS(message_iter_next);
        WW_DBUS(connection_send);
        WW_DBUS(message_new_method_return);
        WW_DBUS(message_new_error);
        WW_DBUS(message_new_signal);
        WW_DBUS(message_get_type);
        WW_DBUS(message_get_member);
        WW_DBUS(message_get_interface);
        WW_DBUS(message_get_destination);
        WW_DBUS(message_get_reply_serial);
#undef WW_DBUS
        if (!ok) return nullptr;
        d.threads_init_default();  // connections are used from more than one thread
        return &d;
    }();
    return loaded;
}

// An error of libdbus's, freed when done with.
struct Error {
    const Dbus& d;
    DBusError e;
    explicit Error(const Dbus& lib) : d(lib) { d.error_init(&e); }
    ~Error() { d.error_free(&e); }
    bool set() const { return d.error_is_set(&e) != 0; }
    std::string text() const { return std::string(e.name != nullptr ? e.name : "") + (e.message != nullptr ? std::string(": ") + e.message : ""); }
};

// A message, let go of when done with.
struct Message {
    const Dbus& d;
    DBusMessage* m;
    Message(const Dbus& lib, DBusMessage* message) : d(lib), m(message) {}
    ~Message() {
        if (m != nullptr) d.message_unref(m);
    }
    Message(const Message&) = delete;
    Message& operator=(const Message&) = delete;
};

// A connection of our own to the session's bus, closed when done with (one that is not shared:
// libdbus's shared one is the program's, and must not be closed).
struct Bus {
    const Dbus& d;
    DBusConnection* c = nullptr;
    Bus(const Dbus& lib, std::string& error) : d(lib) {
        Error e(d);
        c = d.bus_get_private(kSessionBus, &e.e);
        if (c == nullptr) {
            error = "cannot reach the desktop's session bus (D-Bus)" + (e.set() ? " (" + e.text() + ")" : std::string());
            return;
        }
        d.connection_set_exit_on_disconnect(c, 0);
    }
    ~Bus() {
        if (c != nullptr) {
            d.connection_close(c);
            d.connection_unref(c);
        }
    }
    Bus(const Bus&) = delete;
    Bus& operator=(const Bus&) = delete;
};

const char* const kDesktop = "org.freedesktop.portal.Desktop";
const char* const kDesktopPath = "/org/freedesktop/portal/desktop";

// ---- Settings ----

// The connection settings are read on, kept: a program may ask on each frame.
std::mutex settingsMutex;
Bus* settingsBus = nullptr;

// One of the portal's settings, read with ReadOne, or with Read where the portal is older (its
// value then in a variant of its own); `take` handed the iterator at the value. False where it
// cannot be read.
template <typename Take>
bool readSetting(const char* group, const char* key, Take take) {
    const Dbus* d = dbus();
    if (d == nullptr) return false;
    std::lock_guard<std::mutex> hold(settingsMutex);
    for (int attempt = 0; attempt < 2; attempt++) {
        if (settingsBus == nullptr) {
            std::string error;
            settingsBus = new Bus(*d, error);
            if (settingsBus->c == nullptr) {
                delete settingsBus;
                settingsBus = nullptr;
                return false;
            }
        }
        for (const char* method : {"ReadOne", "Read"}) {
            Message call(*d, d->message_new_method_call(kDesktop, kDesktopPath, "org.freedesktop.portal.Settings", method));
            if (call.m == nullptr) return false;
            DBusMessageIter args;
            d->message_iter_init_append(call.m, &args);
            d->message_iter_append_basic(&args, kTypeString, &group);
            d->message_iter_append_basic(&args, kTypeString, &key);
            Error e(*d);
            Message reply(*d, d->connection_send_with_reply_and_block(settingsBus->c, call.m, 1000, &e.e));
            if (reply.m == nullptr) {
                const std::string name = e.set() && e.e.name != nullptr ? e.e.name : "";
                if (name == "org.freedesktop.DBus.Error.UnknownMethod") continue;  // a portal older than ReadOne
                if (name == "org.freedesktop.DBus.Error.Disconnected" || name == "org.freedesktop.DBus.Error.NoReply") break;
                return false;  // no such setting, no portal
            }
            DBusMessageIter value;
            if (!d->message_iter_init(reply.m, &value)) return false;
            while (d->message_iter_get_arg_type(&value) == kTypeVariant) {
                DBusMessageIter inside;
                d->message_iter_recurse(&value, &inside);
                value = inside;
            }
            return take(*d, value);
        }
        // The connection gone (the bus restarted): made again, once.
        delete settingsBus;
        settingsBus = nullptr;
    }
    return false;
}

// %XX in a URI, as the byte it stands for.
std::string unescaped(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i++) {
        if (text[i] == '%' && i + 2 < text.size() && std::isxdigit(static_cast<unsigned char>(text[i + 1])) &&
            std::isxdigit(static_cast<unsigned char>(text[i + 2]))) {
            out += static_cast<char>(std::stoi(text.substr(i + 1, 2), nullptr, 16));
            i += 2;
        } else {
            out += text[i];
        }
    }
    return out;
}

// ---- The options of a portal's call (a{sv}) ----

struct Options {
    const Dbus& d;
    DBusMessageIter dict;
    Options(const Dbus& lib, DBusMessageIter& args) : d(lib) { d.message_iter_open_container(&args, kTypeArray, "{sv}", &dict); }
    void close(DBusMessageIter& args) { d.message_iter_close_container(&args, &dict); }
    // One entry, its value written by `write` into a variant of `signature`.
    template <typename Write>
    void add(const char* key, const char* signature, Write write) {
        DBusMessageIter entry, variant;
        d.message_iter_open_container(&dict, kTypeDictEntry, nullptr, &entry);
        d.message_iter_append_basic(&entry, kTypeString, &key);
        d.message_iter_open_container(&entry, kTypeVariant, signature, &variant);
        write(variant);
        d.message_iter_close_container(&entry, &variant);
        d.message_iter_close_container(&dict, &entry);
    }
    void addString(const char* key, const std::string& value) {
        add(key, "s", [&](DBusMessageIter& v) {
            const char* text = value.c_str();
            d.message_iter_append_basic(&v, kTypeString, &text);
        });
    }
    void addBool(const char* key, bool value) {
        add(key, "b", [&](DBusMessageIter& v) {
            const dbool on = value ? 1 : 0;
            d.message_iter_append_basic(&v, kTypeBoolean, &on);
        });
    }
    // A path as the portal takes one: its bytes, ending in 0.
    void addPath(const char* key, const std::string& path) {
        add(key, "ay", [&](DBusMessageIter& v) {
            DBusMessageIter bytes;
            d.message_iter_open_container(&v, kTypeArray, "y", &bytes);
            const unsigned char* start = reinterpret_cast<const unsigned char*>(path.c_str());
            d.message_iter_append_fixed_array(&bytes, kTypeByte, &start, static_cast<int>(path.size() + 1));
            d.message_iter_close_container(&v, &bytes);
        });
    }
};

std::atomic<unsigned> requests{0};

}  // namespace

int colorScheme() {
    uint32_t scheme = 0;
    const bool read = readSetting("org.freedesktop.appearance", "color-scheme", [&](const Dbus& d, DBusMessageIter& value) {
        if (d.message_iter_get_arg_type(&value) != kTypeUint32) return false;
        d.message_iter_get_basic(&value, &scheme);
        return true;
    });
    return read && scheme <= 2 ? static_cast<int>(scheme) : -1;
}

bool accentColor(uint32_t& rgb) {
    return readSetting("org.freedesktop.appearance", "accent-color", [&](const Dbus& d, DBusMessageIter& value) {
        if (d.message_iter_get_arg_type(&value) != kTypeStruct) return false;
        DBusMessageIter part;
        d.message_iter_recurse(&value, &part);
        uint32_t made = 0;
        for (int i = 0; i < 3; i++) {
            if (d.message_iter_get_arg_type(&part) != kTypeDouble) return false;
            double c = 0;
            d.message_iter_get_basic(&part, &c);
            if (!(c >= 0 && c <= 1)) return false;  // out of 0 to 1: none set (the portal's way of saying so)
            made = (made << 8) | static_cast<uint32_t>(c * 255 + 0.5);
            d.message_iter_next(&part);
        }
        rgb = made;
        return true;
    });
}

void watchAppearance(std::function<void()> changed) {
    const Dbus* d = dbus();
    if (d == nullptr) return;
    std::thread([d, changed] {
        std::string error;
        Bus bus(*d, error);
        if (bus.c == nullptr) return;
        Error e(*d);
        d->bus_add_match(bus.c, "type='signal',interface='org.freedesktop.portal.Settings',member='SettingChanged',arg0='org.freedesktop.appearance'", &e.e);
        if (e.set()) return;
        for (;;) {
            DBusMessage* next = d->connection_pop_message(bus.c);
            if (next == nullptr) {
                if (!d->connection_read_write(bus.c, -1)) return;  // the bus closed
                continue;
            }
            Message signal(*d, next);
            if (!d->message_is_signal(signal.m, "org.freedesktop.portal.Settings", "SettingChanged")) continue;
            DBusMessageIter it;
            if (!d->message_iter_init(signal.m, &it) || d->message_iter_get_arg_type(&it) != kTypeString) continue;
            const char* group = nullptr;
            d->message_iter_get_basic(&it, &group);
            if (group != nullptr && std::strcmp(group, "org.freedesktop.appearance") == 0) changed();
        }
    }).detach();
}

bool textSetting(const std::string& group, const std::string& key, std::string& value) {
    return readSetting(group.c_str(), key.c_str(), [&](const Dbus& d, DBusMessageIter& v) {
        if (d.message_iter_get_arg_type(&v) != kTypeString) return false;
        const char* text = nullptr;
        d.message_iter_get_basic(&v, &text);
        value = text != nullptr ? text : "";
        return true;
    });
}

bool chooseFile(int kind, const std::string& title, const std::vector<std::pair<std::string, std::string>>& filters, const std::string& startDir,
                const std::string& name, const std::string& parent, std::string& path, std::string& error) {
    const Dbus* d = dbus();
    if (d == nullptr) {
        error = "no file dialog: libdbus-1, which the desktop's dialogs are reached through, is not installed";
        return false;
    }
    Bus bus(*d, error);
    if (bus.c == nullptr) return false;
    // Where the portal will answer, worked out before asking, so that an answer cannot come
    // before it is listened for: its request path, from our name on the bus and a token.
    std::string sender = d->bus_get_unique_name(bus.c) != nullptr ? d->bus_get_unique_name(bus.c) : "";
    if (!sender.empty() && sender[0] == ':') sender.erase(0, 1);
    for (char& c : sender)
        if (c == '.') c = '_';
    const std::string token = "ww" + std::to_string(getpid()) + "_" + std::to_string(++requests);
    const std::string expected = std::string(kDesktopPath) + "/request/" + sender + "/" + token;
    auto listen = [&](const std::string& at) {
        Error e(*d);
        const std::string rule = "type='signal',sender='" + std::string(kDesktop) + "',interface='org.freedesktop.portal.Request',member='Response',path='" + at + "'";
        d->bus_add_match(bus.c, rule.c_str(), &e.e);
    };
    listen(expected);

    Message call(*d, d->message_new_method_call(kDesktop, kDesktopPath, "org.freedesktop.portal.FileChooser", kind == 1 ? "SaveFile" : "OpenFile"));
    if (call.m == nullptr) {
        error = "cannot ask for the desktop's file dialog";
        return false;
    }
    DBusMessageIter args;
    d->message_iter_init_append(call.m, &args);
    const char* parentText = parent.c_str();
    const char* titleText = title.c_str();
    d->message_iter_append_basic(&args, kTypeString, &parentText);
    d->message_iter_append_basic(&args, kTypeString, &titleText);
    Options options(*d, args);
    options.addString("handle_token", token);
    options.addBool("modal", true);
    if (kind == 2) options.addBool("directory", true);
    if (kind != 2 && !filters.empty()) {
        // a(sa(us)): each filter its name and its patterns ("*.txt;*.md"), 0 for a pattern.
        options.add("filters", "a(sa(us))", [&](DBusMessageIter& v) {
            DBusMessageIter list;
            d->message_iter_open_container(&v, kTypeArray, "(sa(us))", &list);
            for (const auto& [what, patterns] : filters) {
                DBusMessageIter filter, globs;
                d->message_iter_open_container(&list, kTypeStruct, nullptr, &filter);
                const char* label = what.c_str();
                d->message_iter_append_basic(&filter, kTypeString, &label);
                d->message_iter_open_container(&filter, kTypeArray, "(us)", &globs);
                size_t at = 0;
                while (at <= patterns.size()) {
                    size_t end = patterns.find(';', at);
                    if (end == std::string::npos) end = patterns.size();
                    std::string glob = patterns.substr(at, end - at);
                    while (!glob.empty() && glob.front() == ' ') glob.erase(0, 1);
                    while (!glob.empty() && glob.back() == ' ') glob.pop_back();
                    if (glob == "*.*") glob = "*";
                    if (!glob.empty()) {
                        DBusMessageIter one;
                        d->message_iter_open_container(&globs, kTypeStruct, nullptr, &one);
                        const uint32_t isGlob = 0;
                        const char* text = glob.c_str();
                        d->message_iter_append_basic(&one, kTypeUint32, &isGlob);
                        d->message_iter_append_basic(&one, kTypeString, &text);
                        d->message_iter_close_container(&globs, &one);
                    }
                    at = end + 1;
                }
                d->message_iter_close_container(&filter, &globs);
                d->message_iter_close_container(&list, &filter);
            }
            d->message_iter_close_container(&v, &list);
        });
    }
    if (!startDir.empty()) options.addPath("current_folder", startDir);
    if (kind == 1 && !name.empty()) options.addString("current_name", name);
    options.close(args);

    std::string handle;
    {
        Error e(*d);
        Message reply(*d, d->connection_send_with_reply_and_block(bus.c, call.m, 10000, &e.e));
        if (reply.m == nullptr) {
            const std::string why = e.set() ? e.text() : std::string("no answer");
            error = why.find("ServiceUnknown") != std::string::npos || why.find("UnknownMethod") != std::string::npos
                        ? "no file dialog: the desktop has no portal for it (xdg-desktop-portal)"
                        : "the desktop's file dialog could not be shown (" + why + ")";
            return false;
        }
        DBusMessageIter result;
        if (d->message_iter_init(reply.m, &result) && d->message_iter_get_arg_type(&result) == kTypeObjectPath) {
            const char* at = nullptr;
            d->message_iter_get_basic(&result, &at);
            if (at != nullptr) handle = at;
        }
    }
    if (!handle.empty() && handle != expected) listen(handle);  // a portal older than handle_token

    // Waited for, as long as the user takes: the request's Response, its code (0 chosen, 1
    // cancelled, 2 otherwise ended) and its results, the URIs chosen among them.
    for (;;) {
        DBusMessage* next = d->connection_pop_message(bus.c);
        if (next == nullptr) {
            if (!d->connection_read_write(bus.c, -1)) {
                error = "the desktop's file dialog went away (the session bus closed)";
                return false;
            }
            continue;
        }
        Message signal(*d, next);
        if (!d->message_is_signal(signal.m, "org.freedesktop.portal.Request", "Response")) continue;
        const char* at = d->message_get_path(signal.m);
        if (at == nullptr || (expected != at && handle != at)) continue;
        DBusMessageIter it;
        if (!d->message_iter_init(signal.m, &it) || d->message_iter_get_arg_type(&it) != kTypeUint32) {
            error = "the desktop's file dialog answered in a way not understood";
            return false;
        }
        uint32_t code = 2;
        d->message_iter_get_basic(&it, &code);
        if (code == 1) return false;  // cancelled
        if (code != 0) {
            error = "the desktop's file dialog ended without an answer";
            return false;
        }
        std::string uri;
        if (d->message_iter_next(&it) && d->message_iter_get_arg_type(&it) == kTypeArray) {
            DBusMessageIter entries;
            d->message_iter_recurse(&it, &entries);
            while (d->message_iter_get_arg_type(&entries) == kTypeDictEntry) {
                DBusMessageIter entry;
                d->message_iter_recurse(&entries, &entry);
                const char* key = nullptr;
                if (d->message_iter_get_arg_type(&entry) == kTypeString) d->message_iter_get_basic(&entry, &key);
                if (key != nullptr && std::strcmp(key, "uris") == 0 && d->message_iter_next(&entry) && d->message_iter_get_arg_type(&entry) == kTypeVariant) {
                    DBusMessageIter variant, uris;
                    d->message_iter_recurse(&entry, &variant);
                    if (d->message_iter_get_arg_type(&variant) == kTypeArray) {
                        d->message_iter_recurse(&variant, &uris);
                        if (d->message_iter_get_arg_type(&uris) == kTypeString) {
                            const char* first = nullptr;
                            d->message_iter_get_basic(&uris, &first);
                            if (first != nullptr) uri = first;
                        }
                    }
                }
                d->message_iter_next(&entries);
            }
        }
        if (uri.rfind("file://", 0) != 0) {
            error = uri.empty() ? "the desktop's file dialog chose nothing" : "the desktop's file dialog chose " + uri + ", which is not a file";
            return false;
        }
        const size_t slash = uri.find('/', 7);  // past file:// and any host
        path = unescaped(slash != std::string::npos ? uri.substr(slash) : std::string("/"));
        return true;
    }
}

// ---- The tray and notifications (o-snips-tray) ----

namespace {

const char* const kItemPath = "/StatusNotifierItem";
const char* const kMenuPath = "/MenuBar";
const char* const kItemInterface = "org.kde.StatusNotifierItem";
const char* const kMenuInterface = "com.canonical.dbusmenu";
const char* const kWatcher = "org.kde.StatusNotifierWatcher";
const char* const kNotifications = "org.freedesktop.Notifications";

const char* const kItemXml =
    "<node><interface name=\"org.kde.StatusNotifierItem\">"
    "<property name=\"Category\" type=\"s\" access=\"read\"/><property name=\"Id\" type=\"s\" access=\"read\"/>"
    "<property name=\"Title\" type=\"s\" access=\"read\"/><property name=\"Status\" type=\"s\" access=\"read\"/>"
    "<property name=\"WindowId\" type=\"i\" access=\"read\"/><property name=\"IconThemePath\" type=\"s\" access=\"read\"/>"
    "<property name=\"IconName\" type=\"s\" access=\"read\"/><property name=\"IconPixmap\" type=\"a(iiay)\" access=\"read\"/>"
    "<property name=\"OverlayIconName\" type=\"s\" access=\"read\"/><property name=\"OverlayIconPixmap\" type=\"a(iiay)\" access=\"read\"/>"
    "<property name=\"AttentionIconName\" type=\"s\" access=\"read\"/><property name=\"AttentionIconPixmap\" type=\"a(iiay)\" access=\"read\"/>"
    "<property name=\"AttentionMovieName\" type=\"s\" access=\"read\"/><property name=\"ToolTip\" type=\"(sa(iiay)ss)\" access=\"read\"/>"
    "<property name=\"ItemIsMenu\" type=\"b\" access=\"read\"/><property name=\"Menu\" type=\"o\" access=\"read\"/>"
    "<method name=\"ContextMenu\"><arg name=\"x\" type=\"i\" direction=\"in\"/><arg name=\"y\" type=\"i\" direction=\"in\"/></method>"
    "<method name=\"Activate\"><arg name=\"x\" type=\"i\" direction=\"in\"/><arg name=\"y\" type=\"i\" direction=\"in\"/></method>"
    "<method name=\"SecondaryActivate\"><arg name=\"x\" type=\"i\" direction=\"in\"/><arg name=\"y\" type=\"i\" direction=\"in\"/></method>"
    "<method name=\"Scroll\"><arg name=\"delta\" type=\"i\" direction=\"in\"/><arg name=\"orientation\" type=\"s\" direction=\"in\"/></method>"
    "<signal name=\"NewTitle\"/><signal name=\"NewIcon\"/><signal name=\"NewToolTip\"/><signal name=\"NewStatus\"><arg type=\"s\"/></signal>"
    "</interface></node>";

const char* const kMenuXml =
    "<node><interface name=\"com.canonical.dbusmenu\">"
    "<property name=\"Version\" type=\"u\" access=\"read\"/><property name=\"TextDirection\" type=\"s\" access=\"read\"/>"
    "<property name=\"Status\" type=\"s\" access=\"read\"/><property name=\"IconThemePath\" type=\"as\" access=\"read\"/>"
    "<method name=\"GetLayout\"><arg type=\"i\" direction=\"in\"/><arg type=\"i\" direction=\"in\"/><arg type=\"as\" direction=\"in\"/>"
    "<arg type=\"u\" direction=\"out\"/><arg type=\"(ia{sv}av)\" direction=\"out\"/></method>"
    "<method name=\"GetGroupProperties\"><arg type=\"ai\" direction=\"in\"/><arg type=\"as\" direction=\"in\"/><arg type=\"a(ia{sv})\" direction=\"out\"/></method>"
    "<method name=\"GetProperty\"><arg type=\"i\" direction=\"in\"/><arg type=\"s\" direction=\"in\"/><arg type=\"v\" direction=\"out\"/></method>"
    "<method name=\"Event\"><arg type=\"i\" direction=\"in\"/><arg type=\"s\" direction=\"in\"/><arg type=\"v\" direction=\"in\"/><arg type=\"u\" direction=\"in\"/></method>"
    "<method name=\"EventGroup\"><arg type=\"a(isvu)\" direction=\"in\"/><arg type=\"ai\" direction=\"out\"/></method>"
    "<method name=\"AboutToShow\"><arg type=\"i\" direction=\"in\"/><arg type=\"b\" direction=\"out\"/></method>"
    "<method name=\"AboutToShowGroup\"><arg type=\"ai\" direction=\"in\"/><arg type=\"ai\" direction=\"out\"/><arg type=\"ai\" direction=\"out\"/></method>"
    "<signal name=\"ItemsPropertiesUpdated\"><arg type=\"a(ia{sv})\"/><arg type=\"a(ias)\"/></signal>"
    "<signal name=\"LayoutUpdated\"><arg type=\"u\"/><arg type=\"i\"/></signal>"
    "<signal name=\"ItemActivationRequested\"><arg type=\"i\"/><arg type=\"u\"/></signal>"
    "</interface></node>";

// A tray icon as the desktop asks for it: its bus name, picture (ARGB, network order, as
// StatusNotifierItem has it, and RGBA for a notification's image-data), tooltip and menu.
struct TrayItem {
    std::string name;
    int width = 0, height = 0;
    std::vector<uint8_t> argb, rgba;
    std::string tooltip;
    std::vector<TrayMenuItem> menu;
    uint32_t revision = 1;
    bool named = false;  // the bus has given us its name
};

// What a call we made is waiting for, by its serial.
struct Waiting {
    int kind = 0;  // 0 RequestName, 1 RegisterStatusNotifierItem, 2 Notify
    int tray = 0, notification = 0;
};

struct TrayService {
    const Dbus& d;
    DBusConnection* c = nullptr;
    std::mutex mutex;  // the rest, which both threads touch
    std::map<int, TrayItem> items;
    std::map<uint32_t, Waiting> waiting;
    std::map<uint32_t, std::pair<int, int>> notifications;  // the server's number: the tray's and ours
    int nextTray = 1, nextNotification = 1;
    std::atomic<bool> watcher{false};
    std::function<void(int, int, int)> events;
    std::string program;
    explicit TrayService(const Dbus& lib) : d(lib) {}

    // A message sent; its serial, which a reply carries.
    uint32_t send(DBusMessage* m) {
        uint32_t serial = 0;
        if (m != nullptr) {
            d.connection_send(c, m, &serial);
            d.message_unref(m);
        }
        return serial;
    }
    void appendString(DBusMessageIter& it, const std::string& text) {
        const char* s = text.c_str();
        d.message_iter_append_basic(&it, kTypeString, &s);
    }
    void appendInt(DBusMessageIter& it, int32_t n) { d.message_iter_append_basic(&it, kTypeInt32, &n); }
    void appendUint(DBusMessageIter& it, uint32_t n) { d.message_iter_append_basic(&it, kTypeUint32, &n); }
    void appendBool(DBusMessageIter& it, bool b) {
        const dbool v = b ? 1 : 0;
        d.message_iter_append_basic(&it, kTypeBoolean, &v);
    }
    template <typename Write>
    void variant(DBusMessageIter& it, const char* signature, Write write) {
        DBusMessageIter v;
        d.message_iter_open_container(&it, kTypeVariant, signature, &v);
        write(v);
        d.message_iter_close_container(&it, &v);
    }
    template <typename Write>
    void entry(DBusMessageIter& dict, const char* key, const char* signature, Write write) {
        DBusMessageIter e;
        d.message_iter_open_container(&dict, kTypeDictEntry, nullptr, &e);
        appendString(e, key);
        variant(e, signature, write);
        d.message_iter_close_container(&dict, &e);
    }
    // a(iiay): the picture at its one size, or none.
    void pixmaps(DBusMessageIter& it, const TrayItem* item) {
        DBusMessageIter list;
        d.message_iter_open_container(&it, kTypeArray, "(iiay)", &list);
        if (item != nullptr && !item->argb.empty()) {
            DBusMessageIter one, bytes;
            d.message_iter_open_container(&list, kTypeStruct, nullptr, &one);
            appendInt(one, item->width);
            appendInt(one, item->height);
            d.message_iter_open_container(&one, kTypeArray, "y", &bytes);
            const uint8_t* data = item->argb.data();
            d.message_iter_append_fixed_array(&bytes, kTypeByte, &data, static_cast<int>(item->argb.size()));
            d.message_iter_close_container(&one, &bytes);
            d.message_iter_close_container(&list, &one);
        }
        d.message_iter_close_container(&it, &list);
    }
    // One of the item's properties into a variant; false for one it has not.
    bool itemProperty(DBusMessageIter& it, const TrayItem& item, const std::string& name) {
        auto text = [&](const std::string& value) { variant(it, "s", [&](DBusMessageIter& v) { appendString(v, value); }); };
        if (name == "Category") text("ApplicationStatus");
        else if (name == "Id") text(program);
        else if (name == "Title") text(item.tooltip.empty() ? program : item.tooltip);
        else if (name == "Status") text("Active");
        else if (name == "IconThemePath" || name == "IconName" || name == "OverlayIconName" || name == "AttentionIconName" || name == "AttentionMovieName") text("");
        else if (name == "WindowId") variant(it, "i", [&](DBusMessageIter& v) { appendInt(v, 0); });
        else if (name == "IconPixmap") variant(it, "a(iiay)", [&](DBusMessageIter& v) { pixmaps(v, &item); });
        else if (name == "OverlayIconPixmap" || name == "AttentionIconPixmap") variant(it, "a(iiay)", [&](DBusMessageIter& v) { pixmaps(v, nullptr); });
        else if (name == "ItemIsMenu") variant(it, "b", [&](DBusMessageIter& v) { appendBool(v, false); });
        else if (name == "Menu") {
            variant(it, "o", [&](DBusMessageIter& v) {
                const char* path = kMenuPath;
                d.message_iter_append_basic(&v, kTypeObjectPath, &path);
            });
        } else if (name == "ToolTip") {
            variant(it, "(sa(iiay)ss)", [&](DBusMessageIter& v) {
                DBusMessageIter tip;
                d.message_iter_open_container(&v, kTypeStruct, nullptr, &tip);
                appendString(tip, "");
                pixmaps(tip, nullptr);
                appendString(tip, item.tooltip);
                appendString(tip, "");
                d.message_iter_close_container(&v, &tip);
            });
        } else {
            return false;
        }
        return true;
    }
    bool menuProperty(DBusMessageIter& it, const std::string& name) {
        if (name == "Version") variant(it, "u", [&](DBusMessageIter& v) { appendUint(v, 3); });
        else if (name == "TextDirection") variant(it, "s", [&](DBusMessageIter& v) { appendString(v, "ltr"); });
        else if (name == "Status") variant(it, "s", [&](DBusMessageIter& v) { appendString(v, "normal"); });
        else if (name == "IconThemePath") {
            variant(it, "as", [&](DBusMessageIter& v) {
                DBusMessageIter none;
                d.message_iter_open_container(&v, kTypeArray, "s", &none);
                d.message_iter_close_container(&v, &none);
            });
        } else {
            return false;
        }
        return true;
    }
    // An entry's properties (a{sv}); the root's (id 0) says only that it has children.
    void entryProperties(DBusMessageIter& it, const TrayMenuItem* shown) {
        DBusMessageIter dict;
        d.message_iter_open_container(&it, kTypeArray, "{sv}", &dict);
        if (shown == nullptr || shown->kind == 3) {
            entry_(dict, "children-display", "submenu");
        }
        if (shown != nullptr) {
            if (shown->kind == 2) {
                entry_(dict, "type", "separator");
            } else {
                std::string label;  // dbusmenu takes _ for a mnemonic: written twice for one
                for (char ch : shown->label) label += ch == '_' ? std::string("__") : std::string(1, ch);
                entry_(dict, "label", label);
                entry(dict, "enabled", "b", [&](DBusMessageIter& v) { appendBool(v, shown->enabled); });
                if (shown->kind == 1) {
                    entry_(dict, "toggle-type", "checkmark");
                    entry(dict, "toggle-state", "i", [&](DBusMessageIter& v) { appendInt(v, shown->checked ? 1 : 0); });
                }
            }
        }
        d.message_iter_close_container(&it, &dict);
    }
    void entry_(DBusMessageIter& dict, const char* key, const std::string& value) {
        entry(dict, key, "s", [&](DBusMessageIter& v) { appendString(v, value); });
    }
    // (ia{sv}av): an entry and, `depth` levels down (-1 all), those in it.
    void layout(DBusMessageIter& it, const TrayItem& item, int id, int depth) {
        const TrayMenuItem* entry = nullptr;
        for (const TrayMenuItem& e : item.menu)
            if (e.id == id) entry = &e;
        DBusMessageIter node, children;
        d.message_iter_open_container(&it, kTypeStruct, nullptr, &node);
        appendInt(node, id);
        entryProperties(node, entry);
        d.message_iter_open_container(&node, kTypeArray, "v", &children);
        if (depth != 0)
            for (const TrayMenuItem& e : item.menu)
                if (e.parent == id) variant(children, "(ia{sv}av)", [&](DBusMessageIter& v) { layout(v, item, e.id, depth < 0 ? -1 : depth - 1); });
        d.message_iter_close_container(&node, &children);
        d.message_iter_close_container(&it, &node);
    }

    TrayItem* itemNamed(const char* destination) {
        if (destination == nullptr) return nullptr;
        for (auto& [id, item] : items)
            if (item.name == destination) return &item;
        return nullptr;
    }
    int idOf(const TrayItem* item) {
        for (auto& [id, it] : items)
            if (&it == item) return id;
        return 0;
    }

    void registerItem(int id, const TrayItem& item) {
        DBusMessage* call = d.message_new_method_call(kWatcher, "/StatusNotifierWatcher", kWatcher, "RegisterStatusNotifierItem");
        if (call == nullptr) return;
        DBusMessageIter args;
        d.message_iter_init_append(call, &args);
        appendString(args, item.name);
        waiting[send(call)] = Waiting{1, id, 0};
    }

    // A call of ours answered (or refused).
    void answered(DBusMessage* m, bool failed) {
        auto found = waiting.find(d.message_get_reply_serial(m));
        if (found == waiting.end()) return;
        const Waiting w = found->second;
        waiting.erase(found);
        if (failed) return;
        if (w.kind == 0) {
            auto item = items.find(w.tray);
            if (item == items.end()) return;
            item->second.named = true;
            if (watcher) registerItem(w.tray, item->second);
        } else if (w.kind == 2) {
            DBusMessageIter it;
            uint32_t server = 0;
            if (d.message_iter_init(m, &it) && d.message_iter_get_arg_type(&it) == kTypeUint32) d.message_iter_get_basic(&it, &server);
            if (server != 0) notifications[server] = {w.tray, w.notification};
        }
    }

    void signal(DBusMessage* m) {
        DBusMessageIter it;
        if (d.message_is_signal(m, "org.freedesktop.DBus", "NameOwnerChanged")) {
            const char *name = nullptr, *before = nullptr, *after = nullptr;
            if (!d.message_iter_init(m, &it)) return;
            d.message_iter_get_basic(&it, &name);
            d.message_iter_next(&it);
            d.message_iter_get_basic(&it, &before);
            d.message_iter_next(&it);
            d.message_iter_get_basic(&it, &after);
            if (name == nullptr || std::strcmp(name, kWatcher) != 0) return;
            watcher = after != nullptr && after[0] != 0;
            if (watcher)  // a tray come (or come again): every icon told to it
                for (auto& [id, item] : items)
                    if (item.named) registerItem(id, item);
        } else if (d.message_is_signal(m, kNotifications, "ActionInvoked")) {
            uint32_t server = 0;
            if (!d.message_iter_init(m, &it) || d.message_iter_get_arg_type(&it) != kTypeUint32) return;
            d.message_iter_get_basic(&it, &server);
            auto found = notifications.find(server);
            if (found != notifications.end() && events) events(found->second.first, 2, found->second.second);
        } else if (d.message_is_signal(m, kNotifications, "NotificationClosed")) {
            uint32_t server = 0;
            if (d.message_iter_init(m, &it) && d.message_iter_get_arg_type(&it) == kTypeUint32) d.message_iter_get_basic(&it, &server);
            notifications.erase(server);
        }
    }

    // A call of the desktop's, answered.
    void call(DBusMessage* m) {
        const std::string member = d.message_get_member(m) != nullptr ? d.message_get_member(m) : "";
        const std::string face = d.message_get_interface(m) != nullptr ? d.message_get_interface(m) : "";
        const std::string path = d.message_get_path(m) != nullptr ? d.message_get_path(m) : "";
        TrayItem* item = itemNamed(d.message_get_destination(m));
        const bool onItem = path == kItemPath, onMenu = path == kMenuPath;
        auto fail = [&](const char* name, const std::string& why) { send(d.message_new_error(m, name, why.c_str())); };
        if (item == nullptr || (!onItem && !onMenu)) {
            if (face == "org.freedesktop.DBus.Introspectable" && member == "Introspect") {
                DBusMessage* reply = d.message_new_method_return(m);
                DBusMessageIter out;
                d.message_iter_init_append(reply, &out);
                appendString(out, "<node><node name=\"StatusNotifierItem\"/><node name=\"MenuBar\"/></node>");
                send(reply);
                return;
            }
            fail("org.freedesktop.DBus.Error.UnknownObject", "no such object: " + path);
            return;
        }
        const int id = idOf(item);
        DBusMessageIter in;
        const bool hasArgs = d.message_iter_init(m, &in) != 0;
        auto readString = [&](DBusMessageIter& at) -> std::string {
            const char* s = nullptr;
            if (d.message_iter_get_arg_type(&at) == kTypeString) d.message_iter_get_basic(&at, &s);
            d.message_iter_next(&at);
            return s != nullptr ? s : "";
        };
        auto readInt = [&](DBusMessageIter& at) -> int32_t {
            int32_t n = 0;
            if (d.message_iter_get_arg_type(&at) == kTypeInt32) d.message_iter_get_basic(&at, &n);
            d.message_iter_next(&at);
            return n;
        };
        DBusMessage* reply = d.message_new_method_return(m);
        if (reply == nullptr) return;
        DBusMessageIter out;
        d.message_iter_init_append(reply, &out);
        if (face == "org.freedesktop.DBus.Introspectable" && member == "Introspect") {
            appendString(out, onItem ? kItemXml : kMenuXml);
        } else if (face == "org.freedesktop.DBus.Properties" && (member == "Get" || member == "GetAll")) {
            const std::string of = hasArgs ? readString(in) : "";
            if (member == "Get") {
                const std::string name = readString(in);
                if (!(onItem ? itemProperty(out, *item, name) : menuProperty(out, name))) {
                    d.message_unref(reply);
                    fail("org.freedesktop.DBus.Error.UnknownProperty", "no property " + name);
                    return;
                }
            } else {
                DBusMessageIter dict;
                d.message_iter_open_container(&out, kTypeArray, "{sv}", &dict);
                const std::vector<const char*> names =
                    onItem ? std::vector<const char*>{"Category", "Id", "Title", "Status", "WindowId", "IconThemePath", "IconName", "IconPixmap", "OverlayIconName",
                                                      "OverlayIconPixmap", "AttentionIconName", "AttentionIconPixmap", "AttentionMovieName", "ToolTip",
                                                      "ItemIsMenu", "Menu"}
                           : std::vector<const char*>{"Version", "TextDirection", "Status", "IconThemePath"};
                if (of.empty() || of == (onItem ? kItemInterface : kMenuInterface))
                    for (const char* name : names) {
                        DBusMessageIter e;
                        d.message_iter_open_container(&dict, kTypeDictEntry, nullptr, &e);
                        appendString(e, name);
                        if (onItem) itemProperty(e, *item, name);
                        else menuProperty(e, name);
                        d.message_iter_close_container(&dict, &e);
                    }
                d.message_iter_close_container(&out, &dict);
            }
        } else if (onItem && face == kItemInterface && (member == "Activate" || member == "SecondaryActivate" || member == "ContextMenu" || member == "Scroll" || member == "ProvideXdgActivationToken")) {
            if (member == "Activate" && events) events(id, 0, 0);
            // SecondaryActivate, ContextMenu (the menu is the dbusmenu's), Scroll and the token: nothing to do.
        } else if (onMenu && face == kMenuInterface) {
            if (member == "GetLayout") {
                const int parent = hasArgs ? readInt(in) : 0;
                const int depth = readInt(in);
                appendUint(out, item->revision);
                layout(out, *item, parent, depth);
            } else if (member == "GetGroupProperties") {
                std::vector<int32_t> ids;
                if (hasArgs && d.message_iter_get_arg_type(&in) == kTypeArray) {
                    DBusMessageIter list;
                    d.message_iter_recurse(&in, &list);
                    while (d.message_iter_get_arg_type(&list) == kTypeInt32) ids.push_back(readInt(list));
                }
                DBusMessageIter all;
                d.message_iter_open_container(&out, kTypeArray, "(ia{sv})", &all);
                for (const TrayMenuItem& e : item->menu) {
                    if (!ids.empty() && std::find(ids.begin(), ids.end(), e.id) == ids.end()) continue;
                    DBusMessageIter one;
                    d.message_iter_open_container(&all, kTypeStruct, nullptr, &one);
                    appendInt(one, e.id);
                    entryProperties(one, &e);
                    d.message_iter_close_container(&all, &one);
                }
                d.message_iter_close_container(&out, &all);
            } else if (member == "GetProperty") {
                const int which = hasArgs ? readInt(in) : 0;
                const std::string name = readString(in);
                const TrayMenuItem* entry = nullptr;
                for (const TrayMenuItem& e : item->menu)
                    if (e.id == which) entry = &e;
                if (name == "label" && entry != nullptr) variant(out, "s", [&](DBusMessageIter& v) { appendString(v, entry->label); });
                else if (name == "enabled" && entry != nullptr) variant(out, "b", [&](DBusMessageIter& v) { appendBool(v, entry->enabled); });
                else {
                    d.message_unref(reply);
                    fail("org.freedesktop.DBus.Error.InvalidArgs", "no property " + name);
                    return;
                }
            } else if (member == "Event" || member == "EventGroup") {
                // What was clicked: one event, or a group of them (a(isvu)).
                std::vector<std::pair<int, std::string>> happened;
                if (member == "Event") {
                    if (hasArgs) {
                        const int which = readInt(in);
                        happened.emplace_back(which, readString(in));
                    }
                } else if (hasArgs && d.message_iter_get_arg_type(&in) == kTypeArray) {
                    DBusMessageIter list;
                    d.message_iter_recurse(&in, &list);
                    while (d.message_iter_get_arg_type(&list) == kTypeStruct) {
                        DBusMessageIter one;
                        d.message_iter_recurse(&list, &one);
                        const int which = readInt(one);
                        happened.emplace_back(which, readString(one));
                        d.message_iter_next(&list);
                    }
                    DBusMessageIter none;
                    d.message_iter_open_container(&out, kTypeArray, "i", &none);
                    d.message_iter_close_container(&out, &none);
                }
                for (const auto& [which, what] : happened)
                    if (what == "clicked")
                        for (const TrayMenuItem& e : item->menu)
                            if (e.id == which && e.enabled && (e.kind == 0 || e.kind == 1) && events) events(id, 1, which);
            } else if (member == "AboutToShow") {
                appendBool(out, false);
            } else if (member == "AboutToShowGroup") {
                for (int k = 0; k < 2; k++) {
                    DBusMessageIter none;
                    d.message_iter_open_container(&out, kTypeArray, "i", &none);
                    d.message_iter_close_container(&out, &none);
                }
            } else {
                d.message_unref(reply);
                fail("org.freedesktop.DBus.Error.UnknownMethod", "no method " + member);
                return;
            }
        } else {
            d.message_unref(reply);
            fail("org.freedesktop.DBus.Error.UnknownMethod", "no method " + face + "." + member);
            return;
        }
        send(reply);
    }

    void serve() {
        for (;;) {
            if (!d.connection_read_write(c, 50)) return;  // the bus gone
            for (DBusMessage* next = d.connection_pop_message(c); next != nullptr; next = d.connection_pop_message(c)) {
                Message m(d, next);
                std::lock_guard<std::mutex> hold(mutex);
                switch (d.message_get_type(m.m)) {
                    case 1: call(m.m); break;
                    case 2: answered(m.m, false); break;
                    case 3: answered(m.m, true); break;
                    case 4: signal(m.m); break;
                    default: break;
                }
            }
        }
    }

    // A signal of the item's or its menu's.
    void emit(const char* path, const char* face, const char* name, std::function<void(DBusMessageIter&)> write = nullptr) {
        DBusMessage* m = d.message_new_signal(path, face, name);
        if (m == nullptr) return;
        if (write) {
            DBusMessageIter args;
            d.message_iter_init_append(m, &args);
            write(args);
        }
        send(m);
    }
};

std::mutex trayMutex;  // making the service
TrayService* tray = nullptr;
std::string trayError;

// The picture as StatusNotifierItem has it (ARGB in network order) and as a notification's
// image-data has it (RGBA).
void setPicture(TrayItem& item, const std::vector<uint8_t>& rgba, int width, int height) {
    const size_t count = static_cast<size_t>(std::max(width, 0)) * static_cast<size_t>(std::max(height, 0));
    if (count == 0 || rgba.size() < count * 4) return;
    item.width = width;
    item.height = height;
    item.rgba.assign(rgba.begin(), rgba.begin() + static_cast<std::ptrdiff_t>(count * 4));
    item.argb.resize(count * 4);
    for (size_t i = 0; i < count; i++) {
        item.argb[i * 4] = rgba[i * 4 + 3];
        item.argb[i * 4 + 1] = rgba[i * 4];
        item.argb[i * 4 + 2] = rgba[i * 4 + 1];
        item.argb[i * 4 + 3] = rgba[i * 4 + 2];
    }
}

}  // namespace

bool trayStart(std::function<void(int, int, int)> events, std::string& error) {
    std::lock_guard<std::mutex> hold(trayMutex);
    if (tray != nullptr) return true;
    if (!trayError.empty()) {
        error = trayError;
        return false;
    }
    const Dbus* d = dbus();
    if (d == nullptr) {
        error = trayError = "no tray: libdbus is not installed";
        return false;
    }
    Error e(*d);
    DBusConnection* c = d->bus_get_private(kSessionBus, &e.e);
    if (c == nullptr) {
        error = trayError = "no tray: cannot reach the desktop's session bus (D-Bus)" + (e.set() ? " (" + e.text() + ")" : std::string());
        return false;
    }
    d->connection_set_exit_on_disconnect(c, 0);
    auto* made = new TrayService(*d);
    made->c = c;
    made->events = std::move(events);
    char exe[4096];
    const ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    std::string program = n > 0 ? std::string(exe, static_cast<size_t>(n)) : std::string("ww");
    if (program.find('/') != std::string::npos) program = program.substr(program.rfind('/') + 1);
    made->program = program;
    // Told when a tray comes or goes, and when a notification is clicked or closed.
    Error ignored(*d);
    d->bus_add_match(c, "type='signal',sender='org.freedesktop.DBus',interface='org.freedesktop.DBus',member='NameOwnerChanged',arg0='org.kde.StatusNotifierWatcher'", &ignored.e);
    d->bus_add_match(c, "type='signal',interface='org.freedesktop.Notifications'", &ignored.e);
    {
        Message call(*d, d->message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "NameHasOwner"));
        if (call.m != nullptr) {
            DBusMessageIter args;
            d->message_iter_init_append(call.m, &args);
            const char* name = kWatcher;
            d->message_iter_append_basic(&args, kTypeString, &name);
            Error asked(*d);
            Message reply(*d, d->connection_send_with_reply_and_block(c, call.m, 2000, &asked.e));
            DBusMessageIter it;
            dbool has = 0;
            if (reply.m != nullptr && d->message_iter_init(reply.m, &it) && d->message_iter_get_arg_type(&it) == kTypeBoolean) d->message_iter_get_basic(&it, &has);
            made->watcher = has != 0;
        }
    }
    tray = made;
    std::thread([made] { made->serve(); }).detach();
    return true;
}

int trayAdd(const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip, bool& shown) {
    TrayService* s = tray;
    if (s == nullptr) return 0;
    std::lock_guard<std::mutex> hold(s->mutex);
    const int id = s->nextTray++;
    TrayItem& item = s->items[id];
    item.name = "org.kde.StatusNotifierItem-" + std::to_string(getpid()) + "-" + std::to_string(id);
    item.tooltip = tooltip;
    setPicture(item, rgba, width, height);
    // Its name asked for (the reply, on the service's thread, tells the tray of it).
    DBusMessage* call = s->d.message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName");
    if (call != nullptr) {
        DBusMessageIter args;
        s->d.message_iter_init_append(call, &args);
        s->appendString(args, item.name);
        s->appendUint(args, 4);  // DBUS_NAME_FLAG_DO_NOT_QUEUE
        s->waiting[s->send(call)] = Waiting{0, id, 0};
    }
    shown = s->watcher;
    return id;
}

void traySet(int id, const std::vector<uint8_t>& rgba, int width, int height, const std::string& tooltip) {
    TrayService* s = tray;
    if (s == nullptr) return;
    std::lock_guard<std::mutex> hold(s->mutex);
    auto found = s->items.find(id);
    if (found == s->items.end()) return;
    found->second.tooltip = tooltip;
    if (width > 0) {
        setPicture(found->second, rgba, width, height);
        s->emit(kItemPath, kItemInterface, "NewIcon");
    }
    s->emit(kItemPath, kItemInterface, "NewToolTip");
    s->emit(kItemPath, kItemInterface, "NewTitle");
}

void trayMenu(int id, const std::vector<TrayMenuItem>& menu) {
    TrayService* s = tray;
    if (s == nullptr) return;
    std::lock_guard<std::mutex> hold(s->mutex);
    auto found = s->items.find(id);
    if (found == s->items.end()) return;
    found->second.menu = menu;
    const uint32_t revision = ++found->second.revision;
    s->emit(kMenuPath, kMenuInterface, "LayoutUpdated", [&](DBusMessageIter& args) {
        s->appendUint(args, revision);
        s->appendInt(args, 0);
    });
}

void trayRemove(int id) {
    TrayService* s = tray;
    if (s == nullptr) return;
    std::lock_guard<std::mutex> hold(s->mutex);
    auto found = s->items.find(id);
    if (found == s->items.end()) return;
    // Its name let go of: the tray sees it go and takes the icon away.
    DBusMessage* call = s->d.message_new_method_call("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "ReleaseName");
    if (call != nullptr) {
        DBusMessageIter args;
        s->d.message_iter_init_append(call, &args);
        s->appendString(args, found->second.name);
        s->send(call);
    }
    s->items.erase(found);
}

int notify(int id, const std::string& title, const std::string& message) {
    TrayService* s = tray;
    if (s == nullptr) return 0;
    std::lock_guard<std::mutex> hold(s->mutex);
    const Dbus& d = s->d;
    DBusMessage* call = d.message_new_method_call(kNotifications, "/org/freedesktop/Notifications", kNotifications, "Notify");
    if (call == nullptr) return 0;
    DBusMessageIter args;
    d.message_iter_init_append(call, &args);
    s->appendString(args, s->program);
    s->appendUint(args, 0);
    s->appendString(args, "");
    s->appendString(args, title);
    s->appendString(args, message);
    DBusMessageIter actions;  // a click on it is its "default" action
    d.message_iter_open_container(&args, kTypeArray, "s", &actions);
    s->appendString(actions, "default");
    s->appendString(actions, "Open");
    d.message_iter_close_container(&args, &actions);
    DBusMessageIter hints;
    d.message_iter_open_container(&args, kTypeArray, "{sv}", &hints);
    auto found = s->items.find(id);
    if (found != s->items.end() && !found->second.rgba.empty()) {
        const TrayItem& item = found->second;
        s->entry(hints, "image-data", "(iiibiiay)", [&](DBusMessageIter& v) {
            DBusMessageIter image, bytes;
            d.message_iter_open_container(&v, kTypeStruct, nullptr, &image);
            s->appendInt(image, item.width);
            s->appendInt(image, item.height);
            s->appendInt(image, item.width * 4);
            s->appendBool(image, true);
            s->appendInt(image, 8);
            s->appendInt(image, 4);
            d.message_iter_open_container(&image, kTypeArray, "y", &bytes);
            const uint8_t* data = item.rgba.data();
            d.message_iter_append_fixed_array(&bytes, kTypeByte, &data, static_cast<int>(item.rgba.size()));
            d.message_iter_close_container(&image, &bytes);
            d.message_iter_close_container(&v, &image);
        });
    }
    d.message_iter_close_container(&args, &hints);
    const int32_t timeout = -1;
    d.message_iter_append_basic(&args, kTypeInt32, &timeout);
    const int number = s->nextNotification++;
    s->waiting[s->send(call)] = Waiting{2, id, number};
    return number;
}

#else


int colorScheme() { return -1; }
bool accentColor(uint32_t&) { return false; }
bool textSetting(const std::string&, const std::string&, std::string&) { return false; }
void watchAppearance(std::function<void()>) {}
bool chooseFile(int, const std::string&, const std::vector<std::pair<std::string, std::string>>&, const std::string&, const std::string&, const std::string&,
                std::string&, std::string& error) {
    error = "the desktop portal is Linux's";
    return false;
}
bool trayStart(std::function<void(int, int, int)>, std::string& error) {
    error = "the desktop's tray over D-Bus is Linux's";
    return false;
}
int trayAdd(const std::vector<uint8_t>&, int, int, const std::string&, bool&) { return 0; }
void traySet(int, const std::vector<uint8_t>&, int, int, const std::string&) {}
void trayMenu(int, const std::vector<TrayMenuItem>&) {}
void trayRemove(int) {}
int notify(int, const std::string&, const std::string&) { return 0; }

#endif

}  // namespace ww::jade::portal
