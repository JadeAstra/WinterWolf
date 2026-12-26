#include "cache.h"
#include <mutex>

#include <algorithm>
#include <atomic>
#include <charconv>
#include <cstdio>
#include <cstring>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <system_error>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "compiler.h"
#include "run.h"  // kBundleMarker: a built program's trailer
#include "section_compiler.h"  // last: this file's own code goes in its section (D161)

namespace ww {

namespace fs = std::filesystem;

namespace {

constexpr const char* kMagic = "WW-PROGRAM-CACHE 4";
constexpr const char* kUnitMagic = "WW-UNIT-CACHE 3";
constexpr uintmax_t kMostBytes = 500ull * 1024 * 1024;

// The thread that writes the entries, one after another; made the first time it is needed (M6.5
// part 5: nothing of the compiler runs as a built program starts). One still writing as the
// process ends is waited for: a thread left joinable ends the process with 0xC0000409 (a built
// Snippy program that compiled itself again for exec, its translator compiled into a fresh cache,
// 2026-11-26). It is one for all the VMs of the process, and a ScriptVM ends on a thread of its
// own: two that ended at once both joined it, which ended the process with the same code
// (0.10.00022). So it is used under `lock`, held while it is waited for; its own work never takes it.
struct Writing {
    std::recursive_mutex lock;
    std::thread writer;
    ~Writing() {
        if (writer.joinable()) writer.join();
    }
};
Writing& writing() {
    static Writing made;
    return made;
}

// The entries to be written, of the compiles made on this thread: each is made from its session's
// code, which must not change meanwhile, so only the thread that compiled it sets it going.
struct Waiting {
    std::vector<std::function<void()>> jobs;
    // Something was written since the cache was last trimmed: only then can it have grown.
    bool wrote = false;
};
Waiting& waiting() {
    static thread_local Waiting made;
    return made;
}

// The entries read this run, to be marked as used (their time set to now, which is how trim
// tells the ones used longest ago): by the writer, once the program is ready, rather than as each
// is read. On Windows each mark opens its file to write, and for the 276 units of a program put
// back after a one-line change that was about 100 ms of its start (2026-11-09).
struct Used {
    std::mutex lock;
    std::vector<fs::path> entries;
};
Used& used() {
    static Used made;
    return made;
}
void markUsed(const fs::path& entry) {
    std::lock_guard<std::mutex> hold(used().lock);
    used().entries.push_back(entry);
}

fs::path cacheRoot() {
    if (const char* chosen = std::getenv("WW_CACHE"); chosen != nullptr && *chosen != '\0') return fs::path(chosen);
#ifdef _WIN32
    if (const char* local = std::getenv("LOCALAPPDATA"); local != nullptr && *local != '\0')
        return fs::path(local) / "WinterWolf" / "cache";
#else
    if (const char* xdg = std::getenv("XDG_CACHE_HOME"); xdg != nullptr && *xdg != '\0') return fs::path(xdg) / "ww";
    if (const char* home = std::getenv("HOME"); home != nullptr && *home != '\0') return fs::path(home) / ".cache" / "ww";
#endif
    return {};
}

// Where compiled programs are kept; those compiled to check what the C++ functions give
// (WW_CHECK_NATIVE_RESULTS), or to copy every read (WW_COPY_READS), apart from the others.
fs::path cacheDirectory() {
    fs::path root = cacheRoot();
    if (!root.empty() && checkingNativeResults()) root /= "checked";
    if (!root.empty() && copyingReads()) root /= "copies";
    return root;
}

fs::path executable() {
#ifdef _WIN32
    wchar_t buffer[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return n == 0 ? fs::path() : fs::path(std::wstring(buffer, n));
#else
    std::error_code ec;
    return fs::read_symlink("/proc/self/exe", ec);
#endif
}

std::string hex(uint64_t v) {
    char text[17];
    std::snprintf(text, sizeof text, "%016llx", static_cast<unsigned long long>(v));
    return text;
}

// A file's or a folder's size and time, as the entry keeps them, in one look at it. A
// folder's time changes when a file is added to it, taken away or renamed.
bool stamp(const fs::path& path, uintmax_t& size, long long& time) {
#ifdef _WIN32
    WIN32_FILE_ATTRIBUTE_DATA data;
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &data)) return false;
    const bool folder = (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
    size = folder ? 0 : (static_cast<uintmax_t>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
    time = static_cast<long long>((static_cast<unsigned long long>(data.ftLastWriteTime.dwHighDateTime) << 32) |
                                  data.ftLastWriteTime.dwLowDateTime);
    return true;
#else
    std::error_code ec;
    const fs::file_status status = fs::status(path, ec);
    if (ec) return false;
    size = fs::is_directory(status) ? 0 : fs::file_size(path, ec);
    if (ec) return false;
    const auto written = fs::last_write_time(path, ec);
    if (ec) return false;
    time = static_cast<long long>(written.time_since_epoch().count());
    return true;
#endif
}

// The .ww files directly in a folder, as one hash of their names.
uint64_t folderHash(const fs::path& folder) {
    std::error_code ec;
    std::vector<std::string> names;
    for (const fs::directory_entry& entry : fs::directory_iterator(folder, ec))
        if (entry.is_regular_file(ec) && entry.path().extension() == ".ww") names.push_back(entry.path().filename().string());
    return namesHash(std::move(names));
}

// What ww.exe is: a program kept by another build of it does not hold.
std::string executableStamp() {
    uintmax_t size = 0;
    long long time = 0;
    if (!stamp(executable(), size, time)) return "?";
    return std::to_string(size) + " " + std::to_string(time);
}

fs::path entryFor(const std::string& script) {
    const fs::path dir = cacheDirectory();
    if (dir.empty()) return {};
    std::error_code ec;
    fs::path full = fs::weakly_canonical(fs::absolute(script, ec), ec);
    return dir / (hex(textHash(full.string())) + ".program");
}

fs::path unitEntryFor(const std::string& unit) {
    const fs::path dir = cacheDirectory();
    return dir.empty() ? fs::path() : dir / (hex(textHash(unit)) + ".unit");
}

bool readAll(const fs::path& path, std::string& out) { return readWholeFile(path, out); }

// Past the cache's size, the entries used longest ago go, and any temporary file left by a
// run that ended while writing.
void trim(const fs::path& dir) {
    std::error_code ec;
    struct Entry {
        fs::path path;
        uintmax_t size;
        fs::file_time_type used;
    };
    std::vector<Entry> entries;
    uintmax_t total = 0;
    const auto now = fs::file_time_type::clock::now();
    // (increment(ec), not a range for: its ++ throws where the folder cannot be read further.)
    for (fs::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const fs::directory_entry& e = *it;
        std::error_code of;  // an entry gone since it was listed is passed over, the listing going on
        if (!e.is_regular_file(of) || of) continue;
        const auto used = e.last_write_time(of);
        if (of) continue;
        if (e.path().extension() == ".tmp") {
            if (now - used > std::chrono::hours(1)) fs::remove(e.path(), of);
            continue;
        }
        const uintmax_t size = e.file_size(of);
        if (of) continue;
        entries.push_back({e.path(), size, used});
        total += size;
    }
    if (total <= kMostBytes) return;
    std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) { return a.used < b.used; });
    for (const Entry& e : entries) {
        if (total <= kMostBytes) break;
        if (fs::remove(e.path, ec)) total -= e.size;
    }
}

void write(fs::path entry, std::string text) {
    std::error_code ec;
    fs::create_directories(entry.parent_path(), ec);
#ifdef _WIN32
    const unsigned long pid = GetCurrentProcessId();
#else
    const unsigned long pid = static_cast<unsigned long>(getpid());
#endif
    fs::path temporary = entry;
    temporary += "." + std::to_string(pid) + ".tmp";
    {
        std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
        if (!out) return;
        out.write(text.data(), static_cast<std::streamsize>(text.size()));
        if (!out) {
            out.close();
            fs::remove(temporary, ec);
            return;
        }
    }
    fs::rename(temporary, entry, ec);  // whole or not at all
    if (ec) fs::remove(temporary, ec);
}

// Sets the writer going on what is waiting, if anything is.
void startKeeping() {
    {
        std::lock_guard<std::mutex> hold(used().lock);
        if (!used().entries.empty()) {
            // An entry marked within the hour is not marked again: looking at its time is much
            // quicker than setting it (the Snippy speed plan, part 1).
            waiting().jobs.push_back([entries = std::move(used().entries)] {
                std::error_code ec;
                const auto now = fs::file_time_type::clock::now();
                for (const fs::path& e : entries) {
                    const auto at = fs::last_write_time(e, ec);
                    if (ec || now - at > std::chrono::hours(1)) fs::last_write_time(e, now, ec);
                }
            });
            used().entries.clear();
        }
    }
    if (waiting().jobs.empty()) return;
    std::lock_guard<std::recursive_mutex> hold(writing().lock);
    if (writing().writer.joinable()) writing().writer.join();
    waitForCacheWriter = &waitForKeeping;
    // Trimmed only after something was written, as nothing else makes the cache bigger: looking at
    // each of its files took a millisecond or two of every run (the Snippy speed plan, part 1).
    const bool trimming = waiting().wrote;
    waiting().wrote = false;
    writing().writer = std::thread([todo = std::move(waiting().jobs), trimming] {
        // An error here (no memory, a folder that cannot be read) is that entry not kept, never the program's end: gone out
        // of the thread it was std::terminate, signal 6, after all the program's output. WW_TRACE_KEEPING=1 says it.
        // (WW_FAIL_KEEPING=1, for tests/cache_writer_errors.ww: each fails.)
        const auto kept = [](const char* what, const auto& work) {
            try {
                static const bool fails = std::getenv("WW_FAIL_KEEPING") != nullptr;
                if (fails) throw std::runtime_error("made to fail (WW_FAIL_KEEPING)");
                work();
            } catch (const std::exception& e) {
                static const bool trace = std::getenv("WW_TRACE_KEEPING") != nullptr;
                if (trace) std::fprintf(stderr, "ww: %s the program cache: %s\n", what, e.what());
            }
        };
        for (const auto& job : todo) kept("writing", job);
        if (trimming)
            kept("trimming", [] {
                const fs::path dir = cacheDirectory();
                if (!dir.empty()) trim(dir);
            });
    });
    waiting().jobs.clear();
}

}  // namespace

bool fileStamp(const std::string& path, uintmax_t& size, long long& time) { return stamp(path, size, time); }

fs::path cacheRootFolder() { return cacheRoot(); }

namespace {
const char kPreludeMarker[8] = {'A', 'S', 'T', 'R', 'A', 'S', 'T', 'D'};
const size_t kPreludeTrailer = 8 + sizeof kPreludeMarker;  // the image's size, then the marker

uint64_t trailerSize(const char* trailer) {
    uint64_t size = 0;
    for (int i = 0; i < 8; i++) size |= static_cast<uint64_t>(static_cast<unsigned char>(trailer[i])) << (8 * i);
    return size;
}
}  // namespace

bool attachedPrelude(std::string& image) {
#ifdef _WIN32
    std::FILE* file = _wfopen(executable().c_str(), L"rb");
#else
    std::FILE* file = std::fopen(executable().c_str(), "rb");
#endif
    if (file == nullptr) return false;
    bool found = false;
    char trailer[kPreludeTrailer];
    if (std::fseek(file, 0, SEEK_END) == 0) {
        long size = std::ftell(file);
        // A built program that keeps the compiler (it uses Script) has its own program after the
        // standard library, with a trailer of its own: the library is before that.
        char bundle[kBundleTrailer];
        if (size > static_cast<long>(kBundleTrailer) && std::fseek(file, size - static_cast<long>(kBundleTrailer), SEEK_SET) == 0 &&
            std::fread(bundle, 1, sizeof bundle, file) == sizeof bundle &&
            std::memcmp(bundle + 8, kBundleMarker, sizeof kBundleMarker) == 0) {
            const uint64_t program = trailerSize(bundle);
            if (program <= static_cast<uint64_t>(size) - kBundleTrailer) size -= static_cast<long>(kBundleTrailer + program);
        }
        if (size > static_cast<long>(kPreludeTrailer) && std::fseek(file, size - static_cast<long>(kPreludeTrailer), SEEK_SET) == 0 &&
            std::fread(trailer, 1, sizeof trailer, file) == sizeof trailer &&
            std::memcmp(trailer + 8, kPreludeMarker, sizeof kPreludeMarker) == 0) {
            const uint64_t length = trailerSize(trailer);
            if (length <= static_cast<uint64_t>(size) - kPreludeTrailer &&
                std::fseek(file, size - static_cast<long>(kPreludeTrailer) - static_cast<long>(length), SEEK_SET) == 0) {
                image.resize(static_cast<size_t>(length));
                found = std::fread(image.data(), 1, image.size(), file) == image.size();
            }
        }
    }
    std::fclose(file);
    return found;
}

void stripPrelude(std::string& file) {
    if (file.size() < kPreludeTrailer) return;
    const char* trailer = file.data() + file.size() - kPreludeTrailer;
    if (std::memcmp(trailer + 8, kPreludeMarker, sizeof kPreludeMarker) != 0) return;
    const uint64_t length = trailerSize(trailer);
    if (length <= file.size() - kPreludeTrailer) file.resize(file.size() - kPreludeTrailer - static_cast<size_t>(length));
}

bool attachPrelude(const fs::path& copy, const std::string& image) {
    std::string file;
    if (!readWholeFile(executable(), file)) return false;
    stripPrelude(file);
    file += image;
    for (int i = 0; i < 8; i++) file.push_back(static_cast<char>((static_cast<uint64_t>(image.size()) >> (8 * i)) & 0xFF));
    file.append(kPreludeMarker, sizeof kPreludeMarker);
    {
        std::ofstream out(copy, std::ios::binary | std::ios::trunc);
        out.write(file.data(), static_cast<std::streamsize>(file.size()));
        if (!out) return false;
    }
    // Who may run it, as ww itself: on Linux and macOS a new file is not a program until it
    // is marked as one.
    std::error_code ec;
    const fs::perms own = fs::status(executable(), ec).permissions();
    if (!ec) fs::permissions(copy, own, fs::perm_options::replace, ec);
    return !ec;
}

bool readWholeFile(const fs::path& path, std::string& out) {
#ifdef _WIN32
    std::FILE* file = _wfopen(path.c_str(), L"rb");
#else
    std::FILE* file = std::fopen(path.c_str(), "rb");
#endif
    if (file == nullptr) return false;
    std::string text;
    if (std::fseek(file, 0, SEEK_END) == 0) {
        const long size = std::ftell(file);
        if (size > 0) {
            text.resize(static_cast<size_t>(size));
            std::fseek(file, 0, SEEK_SET);
            text.resize(std::fread(text.data(), 1, text.size(), file));
        }
    }
    // A file whose size cannot be told beforehand (a pipe) is read to its end in pieces.
    char piece[65536];
    for (size_t got; (got = std::fread(piece, 1, sizeof piece, file)) > 0;) text.append(piece, got);
    const bool failed = std::ferror(file) != 0;
    std::fclose(file);
    if (failed) return false;
    out = std::move(text);
    return true;
}

uint64_t namesHash(std::vector<std::string> names) {
    std::sort(names.begin(), names.end());
    std::string joined;
    for (const std::string& name : names) joined += name + "\n";
    return textHash(joined);
}

uint64_t textHash(const std::string& text) {
    uint64_t h = 1469598103934665603ull;
    for (unsigned char c : text) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

// One thing an entry was made from, as the entry records it.
struct Source {
    bool folder = false;
    bool racy = false;
    uintmax_t size = 0;
    long long time = 0;
    std::string hash, path;
};

// The next word of a line as a number, the line failing where it is not one. (A stream's own
// reading of a number makes a global as the program starts, which nothing here may, D161.)
template <typename T>
void readNumber(std::istringstream& line, T& number) {
    std::string word;
    if (!(line >> word)) return;
    const char* end = word.data() + word.size();
    if (std::from_chars(word.data(), end, number).ptr != end) line.setstate(std::ios::failbit);
}

void readTimes(std::istringstream& line, Source& s) {
    int racy = 0;
    readNumber(line, s.time);
    readNumber(line, racy);
    s.racy = racy != 0;
    line >> s.hash;
}

// A time stamp this close to when it was taken may be shared with a change made just after,
// within one tick of the file system's clock, so its file is told by its text each time.
bool racy(long long time) {
    const long long now = fs::file_time_type::clock::now().time_since_epoch().count();
    const long long margin = std::chrono::duration_cast<fs::file_time_type::duration>(std::chrono::seconds(2)).count();
    return now - time < margin;
}

// Whether it is as it was: by its size and time, or, where those differ or may not tell, by its
// text (a file) or the files in it (a folder).
bool unchanged(const Source& s) {
    uintmax_t size = 0;
    long long time = 0;
    if (!stamp(s.path, size, time)) return false;
    if (size == s.size && time == s.time && !s.racy) return true;
    if (s.folder) return hex(folderHash(s.path)) == s.hash;
    std::string text;
    return size == s.size && readAll(s.path, text) && hex(textHash(text)) == s.hash;
}

bool cachedProgram(const std::string& path, std::string& bytecode, const std::string& own, const std::string& libraries) {
    const fs::path entry = entryFor(path);
    if (entry.empty()) return false;
#ifdef _WIN32
    std::FILE* file = _wfopen(entry.c_str(), L"rb");
#else
    std::FILE* file = std::fopen(entry.c_str(), "rb");
#endif
    if (file == nullptr) return false;
    struct Closing {
        std::FILE* file;
        ~Closing() { std::fclose(file); }
    } closing{file};
    // Its lines first, read a piece at a time until the one that says how many bytes follow; the
    // bytes, most of it (7 MB for a Snippy program), only once what they were made from is found
    // unchanged, and read straight into place.
    std::string head;
    size_t lines = std::string::npos;  // where the bytes start, after the lines
    for (char piece[65536];;) {
        const size_t got = std::fread(piece, 1, sizeof piece, file);
        const size_t from = head.size() < 8 ? 0 : head.size() - 8;
        head.append(piece, got);
        if (const size_t last = head.find("\nbytes ", from); last != std::string::npos) {
            if (const size_t eol = head.find('\n', last + 1); eol != std::string::npos) {
                lines = eol + 1;
                break;
            }
        }
        if (got < sizeof piece) return false;
    }
    std::istringstream in(head.substr(0, lines));
    std::string line;
    if (!std::getline(in, line) || line != kMagic) return false;
    if (!std::getline(in, line) || line != "exe " + executableStamp()) return false;
    if (!std::getline(in, line) || line != "libraries " + libraries) return false;
    // The libraries this ww carries, written out by it into a folder named by their hash
    // (builtInLibraries): as unchanged as ww.exe itself, which the line above holds the entry to.
    // Not looked at: Snippy's runtime's 96 files took 5 ms of its start (the Snippy speed plan,
    // part 1). Found by the folder's name, as a path may be kept in another form than the one
    // the folder was asked for by (a packaged app's own folders, on Windows).
    const std::string ownName = own.empty() ? std::string() : fs::path(own).filename().string();
    auto carried = [&ownName](const std::string& at) {
        return !ownName.empty() && (at.find("\\" + ownName + "\\") != std::string::npos || at.find("/" + ownName + "/") != std::string::npos);
    };
    std::vector<Source> sources;
    size_t n = 0;
    bool counted = false;
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        std::string kind;
        fields >> kind;
        Source s;
        if (kind == "file") {
            readNumber(fields, s.size);
            readTimes(fields, s);
        } else if (kind == "folder") {
            s.folder = true;
            readTimes(fields, s);
        } else if (kind == "bytes") {
            readNumber(fields, n);
            counted = static_cast<bool>(fields);
            break;
        } else {
            return false;
        }
        std::getline(fields >> std::ws, s.path);
        if (!carried(s.path)) sources.push_back(std::move(s));
    }
    if (!counted) return false;

    // Looking at a file takes the system a while, so they are looked at a few at a time: eight
    // threads at most (measured 2026-11-19 on the start-up budgets' 850 files and folders: 14.5
    // ms with four, 12.5 with eight, 14.5 again with sixteen, the system's own locks between them).
    std::atomic<bool> holds{true};
    std::atomic<size_t> next{0};
    auto look = [&] {
        for (size_t i = next++; i < sources.size() && holds; i = next++)
            if (!unchanged(sources[i])) holds = false;
    };
    const size_t helpers = std::min<size_t>(sources.size() / 32, 7);
    std::vector<std::thread> threads;
    for (size_t i = 0; i < helpers; i++) threads.emplace_back(look);
    look();
    for (std::thread& t : threads) t.join();
    if (!holds) return false;

    // The bytes: those read with the lines, then the rest, and nothing after them.
    const size_t had = (std::min)(head.size() - lines, n);
    if (head.size() - lines > n) return false;
    bytecode.resize(n);
    std::memcpy(bytecode.data(), head.data() + lines, had);
    if (std::fread(bytecode.data() + had, 1, n - had, file) != n - had || std::fgetc(file) != EOF) {
        bytecode.clear();
        return false;
    }
    // Used now: the last to go when the cache is trimmed.
    markUsed(entry);
    return true;
}

void keepProgram(const std::string& path, std::vector<SourceRead> files, std::vector<FolderRead> folders,
                 std::function<std::string()> bytecode, const std::string& libraries) {
    const fs::path entry = entryFor(path);
    if (entry.empty()) return;
    waiting().jobs.push_back([entry, files = std::move(files), folders = std::move(folders), bytecode = std::move(bytecode), libraries] {
        std::string text = std::string(kMagic) + "\nexe " + executableStamp() + "\nlibraries " + libraries + "\n";
        for (const SourceRead& f : files)
            text += "file " + std::to_string(f.size) + " " + std::to_string(f.time) + " " + (racy(f.time) ? "1 " : "0 ") + hex(f.hash) +
                    " " + f.path + "\n";
        for (const FolderRead& f : folders)
            text += "folder " + std::to_string(f.time) + " " + (racy(f.time) ? "1 " : "0 ") + hex(f.hash) + " " + f.path + "\n";
        const std::string bytes = bytecode();
        text += "bytes " + std::to_string(bytes.size()) + "\n";
        text += bytes;
        write(entry, std::move(text));
    });
    waiting().wrote = true;
    startKeeping();
}

void finishKeeping() {
    std::lock_guard<std::recursive_mutex> hold(writing().lock);
    startKeeping();
    if (writing().writer.joinable()) writing().writer.join();
}

void waitForKeeping() {
    std::lock_guard<std::recursive_mutex> hold(writing().lock);
    if (writing().writer.joinable()) writing().writer.join();
}

bool keptUnit(const std::string& unit, KeptUnit& out) {
    const fs::path entry = unitEntryFor(unit);
    if (entry.empty()) return false;
    std::string text;
    if (!readAll(entry, text)) return false;
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line != kUnitMagic) return false;
    if (!std::getline(in, line) || line != "exe " + executableStamp()) return false;
    if (!std::getline(in, line) || line != "unit " + unit) return false;
    out.own.clear();
    out.uses.clear();
    while (std::getline(in, line)) {
        std::istringstream fields(line);
        std::string kind, ownText, summary;
        fields >> kind;
        if (kind == "own" || kind == "uses") {
            KeptFile f;
            if (kind == "own") fields >> ownText;
            fields >> summary;
            std::getline(fields >> std::ws, f.path);
            f.text = kind == "own" ? std::stoull(ownText, nullptr, 16) : 0;
            f.summary = std::stoull(summary, nullptr, 16);
            (kind == "own" ? out.own : out.uses).push_back(std::move(f));
        } else if (kind == "bytes") {
            size_t n = 0;
            readNumber(fields, n);
            const auto at = static_cast<size_t>(in.tellg());
            if (at == static_cast<size_t>(-1) || at + n != text.size()) return false;
            out.image = text.substr(at, n);
            markUsed(entry);
            return true;
        } else {
            return false;
        }
    }
    return false;
}

void keepUnit(const std::string& unit, KeptUnit kept, std::function<std::string()> image) {
    const fs::path entry = unitEntryFor(unit);
    if (entry.empty()) return;
    waiting().jobs.push_back([entry, unit, kept = std::move(kept), image = std::move(image)] {
        std::string text = std::string(kUnitMagic) + "\nexe " + executableStamp() + "\nunit " + unit + "\n";
        for (const KeptFile& f : kept.own) text += "own " + hex(f.text) + " " + hex(f.summary) + " " + f.path + "\n";
        for (const KeptFile& f : kept.uses) text += "uses " + hex(f.summary) + " " + f.path + "\n";
        const std::string bytes = image();
        text += "bytes " + std::to_string(bytes.size()) + "\n";
        text += bytes;
        write(entry, std::move(text));
    });
    waiting().wrote = true;
}

}  // namespace ww
