// Time zones (TimeZone in src/std/localtime.ww): what only the system can give, and the copy of
// IANA's database ww.exe carries. On Linux and the other Unixes the system's zone database is a
// folder of TZif files (/usr/share/zoneinfo, or $TZDIR), which WinterWolf itself reads; here are
// only the file's bytes, the names of the zones there, and the system's own zone. Windows has no
// such files: its one copy is the ICU in Windows (icu.dll, Windows 10 1903 and later), asked for
// the offset at a moment and for the transitions next to one. That copy can be years old (2022g
// on a Windows 11 updated in December 2026), so ww.exe carries IANA's tzdata.zi (src/tzdata.inc,
// 26 KB deflated), used on Windows unless ICU's release is as new, and on a Unix with no folder.
//
// Each is harmless in a sandbox: the zone database is the system's or ww.exe's, the same for
// everyone, and says nothing of the machine but its version. The sandbox's own zone is UTC.
#include "builtins.h"
#include "host.h"
#include "codec.h"
#include "vm.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace ww {

#include "tzdata.inc"

namespace {

// A Bytes holding `data`.
Value bytesValue(VM& vm, std::vector<uint8_t>&& data) {
    vm.checkRoomFor(data.size());
    ObjBytes* made = vm.alloc<ObjBytes>();
    made->data = std::move(data);
    vm.account(made->data.size());
    return Value::object(made);
}

// Whether `id` can name a zone: letters, digits and _ + - / ., no part of it . or .., not
// starting with /, so that nothing outside the zone database is read.
bool zoneNameAllowed(const std::string& id) {
    if (id.empty() || id.size() > 255 || id[0] == '/') return false;
    for (char c : id) {
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '+' || c == '-' || c == '/' || c == '.')) return false;
    }
    size_t start = 0;
    while (start <= id.size()) {
        size_t end = id.find('/', start);
        if (end == std::string::npos) end = id.size();
        const std::string part = id.substr(start, end - start);
        if (part.empty() || part == "." || part == "..") return false;
        start = end + 1;
    }
    return true;
}

#ifndef _WIN32

// The folder of the zone database: $TZDIR, else /usr/share/zoneinfo.
std::string zoneFolder() {
    const char* given = std::getenv("TZDIR");
    return given != nullptr && *given != '\0' ? std::string(given) : std::string("/usr/share/zoneinfo");
}

// Whether the file at `path` is a TZif file (its first four bytes "TZif").
bool isTzif(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    char magic[4] = {};
    return in.read(magic, 4) && std::memcmp(magic, "TZif", 4) == 0;
}

// The system's own zone: $TZ where it names a zone of the database (":Europe/Oslo" too), else
// where /etc/localtime points into the database, else /etc/timezone. Empty where none says.
std::string systemZoneName() {
    const std::string folder = zoneFolder();
    if (const char* tz = std::getenv("TZ"); tz != nullptr && *tz != '\0') {
        std::string name = tz[0] == ':' ? std::string(tz + 1) : std::string(tz);
        if (zoneNameAllowed(name) && isTzif(folder + "/" + name)) return name;
    }
    std::error_code error;
    const auto target = std::filesystem::read_symlink("/etc/localtime", error);
    if (!error) {
        const std::string text = target.lexically_normal().string();
        for (const std::string& marker : {folder + "/", std::string("/zoneinfo/")}) {
            const size_t at = text.find(marker);
            if (at != std::string::npos) {
                const std::string name = text.substr(at + marker.size());
                if (zoneNameAllowed(name)) return name;
            }
        }
    }
    std::ifstream file("/etc/timezone");
    std::string name;
    if (file && std::getline(file, name)) {
        while (!name.empty() && (name.back() == ' ' || name.back() == '\r' || name.back() == '\t')) name.pop_back();
        if (zoneNameAllowed(name) && isTzif(folder + "/" + name)) return name;
    }
    return "";
}

#else

// ---- The ICU in Windows ----
// Its C functions, found in icu.dll by name (Windows' ICU has no version in its names).
using UChar = wchar_t;
using UErrorCode = int;
using UDate = double;
struct UCalendar;
struct UEnumeration;
using OpenFn = UCalendar* (*)(const UChar*, int32_t, const char*, int, UErrorCode*);
using CloseFn = void (*)(UCalendar*);
using SetMillisFn = void (*)(UCalendar*, UDate, UErrorCode*);
using GetFn = int32_t (*)(const UCalendar*, int, UErrorCode*);
using TransitionFn = int8_t (*)(const UCalendar*, int, UDate*, UErrorCode*);
using OpenZonesFn = UEnumeration* (*)(UErrorCode*);
using UnextFn = const UChar* (*)(UEnumeration*, int32_t*, UErrorCode*);
using CloseEnumFn = void (*)(UEnumeration*);
using VersionFn = const char* (*)(UErrorCode*);
using DefaultZoneFn = int32_t (*)(UChar*, int32_t, UErrorCode*);
using CanonicalFn = int32_t (*)(const UChar*, int32_t, UChar*, int32_t, int8_t*, UErrorCode*);
constexpr int kZoneOffset = 15, kDstOffset = 16;            // UCAL_ZONE_OFFSET, UCAL_DST_OFFSET
constexpr int kGregorian = 1;                               // UCAL_GREGORIAN
constexpr int kNextTransition = 0, kPreviousTransition = 2;  // UCAL_TZ_TRANSITION_NEXT, _PREVIOUS
bool failed(UErrorCode code) { return code > 0; }

struct Icu {
    bool present = false;
    OpenFn open = nullptr;
    CloseFn close = nullptr;
    SetMillisFn setMillis = nullptr;
    GetFn get = nullptr;
    TransitionFn transition = nullptr;
    OpenZonesFn openZones = nullptr;
    UnextFn unext = nullptr;
    CloseEnumFn closeEnum = nullptr;
    VersionFn version = nullptr;
    DefaultZoneFn defaultZone = nullptr;
    CanonicalFn canonical = nullptr;
    // A calendar for each zone asked for, kept (ICU's calendars are not to be shared between
    // threads at once: the lock).
    std::mutex lock;
    std::unordered_map<std::string, UCalendar*> calendars;
};

Icu& icu() {
    static Icu* made = [] {
        auto* i = new Icu();
        HMODULE dll = LoadLibraryExW(L"icu.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (dll == nullptr) return i;
        auto find = [&](const char* name) { return reinterpret_cast<void*>(GetProcAddress(dll, name)); };
        i->open = reinterpret_cast<OpenFn>(find("ucal_open"));
        i->close = reinterpret_cast<CloseFn>(find("ucal_close"));
        i->setMillis = reinterpret_cast<SetMillisFn>(find("ucal_setMillis"));
        i->get = reinterpret_cast<GetFn>(find("ucal_get"));
        i->transition = reinterpret_cast<TransitionFn>(find("ucal_getTimeZoneTransitionDate"));
        i->openZones = reinterpret_cast<OpenZonesFn>(find("ucal_openTimeZones"));
        i->unext = reinterpret_cast<UnextFn>(find("uenum_unext"));
        i->closeEnum = reinterpret_cast<CloseEnumFn>(find("uenum_close"));
        i->version = reinterpret_cast<VersionFn>(find("ucal_getTZDataVersion"));
        i->defaultZone = reinterpret_cast<DefaultZoneFn>(find("ucal_getDefaultTimeZone"));
        i->canonical = reinterpret_cast<CanonicalFn>(find("ucal_getCanonicalTimeZoneID"));
        i->present = i->open && i->close && i->setMillis && i->get && i->transition && i->openZones && i->unext &&
                     i->closeEnum && i->version && i->defaultZone && i->canonical;
        return i;
    }();
    return *made;
}

std::wstring wide(const std::string& ascii) { return std::wstring(ascii.begin(), ascii.end()); }
std::string narrow(const UChar* text, int32_t length) {
    std::string out;
    for (int32_t i = 0; i < length; i++) out.push_back(text[i] < 128 ? static_cast<char>(text[i]) : '?');
    return out;
}

// The zone's calendar, made the first time (the lock held); null for a name ICU does not know.
UCalendar* calendarOf(Icu& i, const std::string& id) {
    auto known = i.calendars.find(id);
    if (known != i.calendars.end()) return known->second;
    const std::wstring name = wide(id);
    UChar canonical[128];
    int8_t isSystem = 0;
    UErrorCode code = 0;
    i.canonical(name.c_str(), static_cast<int32_t>(name.size()), canonical, 128, &isSystem, &code);
    UCalendar* made = nullptr;
    if (!failed(code) && isSystem) {
        code = 0;
        made = i.open(name.c_str(), static_cast<int32_t>(name.size()), "en_US", kGregorian, &code);
        if (failed(code)) made = nullptr;
    }
    i.calendars[id] = made;
    return made;
}

// ICU's own names that are not the zone database's: Java's three-letter ones and SystemV's.
bool icuOnlyName(const std::string& id) {
    static const char* const javaNames[] = {"ACT", "AET", "AGT", "ART", "AST", "BET", "BST", "CAT", "CNT", "CST", "CTT", "EAT", "ECT",
                                            "IET", "IST", "JST", "MIT", "NET", "NST", "PLT", "PNT", "PRT", "PST", "SST", "VST"};
    for (const char* n : javaNames) {
        if (id == n) return true;
    }
    return id.rfind("SystemV/", 0) == 0;
}

#endif

}  // namespace

void registerTimeZones(VM& vm) {
    // The copy of IANA's database ww.exe carries (src/tzdata.inc, tools/tzdata/make.ww): its
    // tzdata.zi as text, expanded each time asked (TimeZone reads it once).
    vm.defineNative("__zoneDataCarried", 0, 0, [](VM& vm, int, Value*) -> Value {
        std::vector<uint8_t> text;
        std::string error;
        if (!codec::inflate(kZoneData, sizeof kZoneData, text, kZoneDataSize, error) || text.size() != kZoneDataSize) {
            return Value::null();
        }
        return vm.str(std::string(text.begin(), text.end()));
    });

    // Where the system keeps its own copy: "files" (a zoneinfo folder), "icu" (Windows' ICU),
    // or null where it has none.
    vm.defineNative("__zoneSystemKind", 0, 0, [](VM& vm, int, Value*) -> Value {
#ifdef _WIN32
        return icu().present ? vm.str("icu") : Value::null();
#else
        std::error_code error;
        return std::filesystem::is_directory(zoneFolder(), error) && isTzif(zoneFolder() + "/UTC") ? vm.str("files") : Value::null();
#endif
    });

    // The TZif file of the zone `id` in the system's zone database, or null where there is none
    // (and always on Windows, whose zones are ICU's).
    vm.defineNative("__zoneFile", 1, 1, [](VM& vm, int, Value* args) -> Value {
#ifdef _WIN32
        (void)vm;
        (void)args;
        return Value::null();
#else
        const std::string id = vm.toText(args[0], "zone")->utf8();
        if (!zoneNameAllowed(id)) return Value::null();
        const std::filesystem::path path = zoneFolder() + "/" + id;
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) return Value::null();
        std::ifstream in(path, std::ios::binary);
        std::vector<uint8_t> data((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        if (data.size() < 44 || std::memcmp(data.data(), "TZif", 4) != 0) return Value::null();
        return bytesValue(vm, std::move(data));
#endif
    });

    // The name of the system's own zone in the zone database, or null where the system does not
    // say one; "UTC" in a sandbox.
    vm.defineNative("__systemZone", 0, 0, [](VM& vm, int, Value*) -> Value {
        if (vm.currentHost().isSandbox()) return vm.str("UTC");
#ifdef _WIN32
        Icu& i = icu();
        if (!i.present) return Value::null();
        UChar name[128];
        UErrorCode code = 0;
        const int32_t length = i.defaultZone(name, 128, &code);
        if (failed(code) || length <= 0) return Value::null();
        return vm.str(narrow(name, length));
#else
        const std::string name = systemZoneName();
        return name.empty() ? Value::null() : vm.str(name);
#endif
    });

    // The names of every zone the system knows, sorted.
    vm.defineNative("__zoneNames", 0, 0, [](VM& vm, int, Value*) -> Value {
        std::vector<std::string> names;
#ifdef _WIN32
        Icu& i = icu();
        if (i.present) {
            UErrorCode code = 0;
            UEnumeration* all = i.openZones(&code);
            if (!failed(code) && all != nullptr) {
                while (true) {
                    int32_t length = 0;
                    code = 0;
                    const UChar* name = i.unext(all, &length, &code);
                    if (failed(code) || name == nullptr) break;
                    std::string id = narrow(name, length);
                    if (!icuOnlyName(id)) names.push_back(std::move(id));
                }
                i.closeEnum(all);
            }
        }
#else
        const std::string folder = zoneFolder();
        std::error_code error;
        for (auto it = std::filesystem::recursive_directory_iterator(folder, error); !error && it != std::filesystem::recursive_directory_iterator();
             it.increment(error)) {
            const std::string relative = std::filesystem::path(it->path()).lexically_relative(folder).generic_string();
            // posix/ and right/ are the database again (right/ with leap seconds); localtime,
            // posixrules and Factory are not zones.
            if (it->is_directory(error)) {
                if (relative == "posix" || relative == "right") it.disable_recursion_pending();
                continue;
            }
            if (relative == "localtime" || relative == "posixrules" || relative == "Factory" || !zoneNameAllowed(relative)) continue;
            if (isTzif(it->path())) names.push_back(relative);
        }
#endif
        std::sort(names.begin(), names.end());
        names.erase(std::unique(names.begin(), names.end()), names.end());
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (std::string& n : names) vm.listAdd(list, vm.str(std::move(n)));
        return Value::object(list);
    });

    // The zone database's version ("2026f"), or null where it is not known.
    vm.defineNative("__zoneDataVersion", 0, 0, [](VM& vm, int, Value*) -> Value {
#ifdef _WIN32
        Icu& i = icu();
        if (!i.present) return Value::null();
        UErrorCode code = 0;
        const char* version = i.version(&code);
        return failed(code) || version == nullptr ? Value::null() : vm.str(std::string(version));
#else
        std::ifstream in(zoneFolder() + "/tzdata.zi");
        std::string line;
        if (in && std::getline(in, line) && line.rfind("# version ", 0) == 0) return vm.str(line.substr(10));
        return Value::null();
#endif
    });

    // Windows: [offset, summer-time part] in seconds of the zone `id` at `milliseconds` from 1970,
    // or null for a zone ICU does not know (or no ICU). Elsewhere always null.
    vm.defineNative("__icuZoneOffset", 2, 2, [](VM& vm, int, Value* args) -> Value {
#ifdef _WIN32
        Icu& i = icu();
        if (!i.present) return Value::null();
        const std::string id = vm.toText(args[0], "zone")->utf8();
        const double at = static_cast<double>(vm.toInt(args[1], "milliseconds"));
        int32_t offset = 0, summer = 0;
        {
            std::lock_guard<std::mutex> held(i.lock);
            UCalendar* calendar = calendarOf(i, id);
            if (calendar == nullptr) return Value::null();
            UErrorCode code = 0;
            i.setMillis(calendar, at, &code);
            offset = i.get(calendar, kZoneOffset, &code);
            summer = i.get(calendar, kDstOffset, &code);
            if (failed(code)) return Value::null();
        }
        return Value::object(newList(vm, {Value::integer((offset + summer) / 1000), Value::integer(summer / 1000)}));
#else
        (void)vm;
        (void)args;
        return Value::null();
#endif
    });

    // Windows: the milliseconds from 1970 of the zone's first transition after `milliseconds`
    // (`next` true) or its last before, or null where there is none (or no ICU).
    vm.defineNative("__icuZoneTransition", 3, 3, [](VM& vm, int, Value* args) -> Value {
#ifdef _WIN32
        Icu& i = icu();
        if (!i.present) return Value::null();
        const std::string id = vm.toText(args[0], "zone")->utf8();
        const double at = static_cast<double>(vm.toInt(args[1], "milliseconds"));
        const bool next = args[2].truthy();
        UDate found = 0;
        {
            std::lock_guard<std::mutex> held(i.lock);
            UCalendar* calendar = calendarOf(i, id);
            if (calendar == nullptr) return Value::null();
            UErrorCode code = 0;
            i.setMillis(calendar, at, &code);
            if (failed(code) || !i.transition(calendar, next ? kNextTransition : kPreviousTransition, &found, &code) || failed(code)) {
                return Value::null();
            }
        }
        return Value::integer(static_cast<int64_t>(found));
#else
        (void)vm;
        (void)args;
        return Value::null();
#endif
    });
}

}  // namespace ww
