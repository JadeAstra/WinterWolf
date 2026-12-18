// The real host (M6.6.2): files as the system has them. What was in the standard library's file
// functions (stdlib.cpp) until the host came, and does the same.
#include "host.h"
#include "value.h"    // utf16Keeping, utf8Keeping
#include "winpath.h"  // windowsFilePath, withoutLongPrefix

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <aclapi.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#endif

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <vector>

namespace ww {

#ifdef _WIN32
std::wstring windowsFilePath(const std::string& utf8, bool always) {
    const std::u16string units = utf16Keeping(utf8);
    std::wstring path(units.begin(), units.end());
    if ((!always && path.size() < 248) || path.empty() || path.rfind(L"\\\\?\\", 0) == 0) return path;
    // Made whole first, as the prefix turns off Windows' own handling of "/", "." and "..".
    const DWORD size = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (size == 0) return path;
    std::wstring full(size, L'\0');
    const DWORD length = GetFullPathNameW(path.c_str(), size, full.data(), nullptr);
    if (length == 0 || length >= size) return path;
    full.resize(length);
    if (full.rfind(L"\\\\", 0) == 0) return L"\\\\?\\UNC\\" + full.substr(2);
    return L"\\\\?\\" + full;
}

std::wstring withoutLongPrefix(const std::wstring& path) {
    if (path.rfind(L"\\\\?\\UNC\\", 0) == 0) return L"\\\\" + path.substr(8);
    if (path.rfind(L"\\\\?\\", 0) == 0) return path.substr(4);
    return path;
}
#endif

namespace {

namespace fs = std::filesystem;

// A path as the program wrote it is UTF-8, whatever the system's own encoding is. On Windows, a
// name holding half a UTF-16 pair alone (which Windows allows) comes back with the half kept
// (kKeptSurrogateBase), and goes out as that half again, so the file can be opened by it.
#ifdef _WIN32
// Past 260 characters only with the \\?\ prefix (winpath.h); taken off again on the way back, so
// the program never sees it (2026-12-11: a test server's copy of a deep worktree's test data).
fs::path toPath(const std::string& utf8) { return fs::path(windowsFilePath(utf8)); }

// A tree's top, prefixed however short, as the paths std::filesystem makes below it grow from it.
fs::path treePath(const std::string& utf8) { return fs::path(windowsFilePath(utf8, true)); }

std::string fromPath(const fs::path& path) {
    const std::wstring units = withoutLongPrefix(path.native());
    return utf8Keeping(reinterpret_cast<const char16_t*>(units.data()), units.size());
}
#else
// On Linux and macOS a name is bytes: one not UTF-8 comes back with each byte that is not part of a
// character kept as U+DC80 to U+DCFF, and goes out as those bytes again (value.cpp).
fs::path toPath(const std::string& utf8) { return fs::path(bytesKeeping(utf8)); }
fs::path treePath(const std::string& utf8) { return toPath(utf8); }

std::string fromPath(const fs::path& path) { return utf8KeepingBytes(path.native()); }
#endif

// Why a file could not be opened, where the stream says only that it failed: nothing there (or
// no directory for it), a directory there, or else not allowed.
std::error_code whyNotOpened(const fs::path& path, bool writing) {
    std::error_code ec;
    const fs::file_status status = fs::status(path, ec);
    if (fs::is_directory(status)) return std::make_error_code(std::errc::is_a_directory);
    if (!fs::exists(status)) {
        if (!writing) return std::make_error_code(std::errc::no_such_file_or_directory);
        const fs::path parent = path.has_parent_path() ? path.parent_path() : fs::path(".");
        const fs::file_status above = fs::status(parent, ec);
        if (!fs::exists(above)) return std::make_error_code(std::errc::no_such_file_or_directory);
        if (!fs::is_directory(above)) return std::make_error_code(std::errc::not_a_directory);
    }
    return std::make_error_code(std::errc::permission_denied);
}

#ifdef _WIN32
// A FILETIME (100 ns steps since 1601) in nanoseconds since 1970, and back.
int64_t nanosOf(uint64_t ticks) { return (static_cast<int64_t>(ticks) - 116444736000000000LL) * 100; }
int64_t nanosOf(const FILETIME& t) { return nanosOf((static_cast<uint64_t>(t.dwHighDateTime) << 32) | t.dwLowDateTime); }
int64_t ticksOf(int64_t nanos) {
    int64_t steps = nanos / 100;
    if (nanos % 100 < 0) steps--;
    return steps + 116444736000000000LL;
}
std::error_code lastError() { return std::error_code(static_cast<int>(GetLastError()), std::system_category()); }

// The permission bits Windows' attributes stand for, as CPython's os.stat gives them: read-only
// or not, and the run bits of a directory and of a program (by its extension).
int permissionsOf(DWORD attributes, const fs::path& path) {
    int bits = (attributes & FILE_ATTRIBUTE_READONLY) != 0 ? 0444 : 0666;
    if ((attributes & FILE_ATTRIBUTE_DIRECTORY) != 0) return bits | 0111;
    std::wstring ext = path.extension().wstring();
    for (wchar_t& c : ext) c = static_cast<wchar_t>(towlower(c));
    if (ext == L".exe" || ext == L".bat" || ext == L".cmd" || ext == L".com") bits |= 0111;
    return bits;
}

// A file opened for what is kept of it, not its bytes: through a link unless `followLinks` is false.
HANDLE openAttributes(const fs::path& path, bool followLinks, DWORD access) {
    return CreateFileW(path.c_str(), access, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
                       FILE_FLAG_BACKUP_SEMANTICS | (followLinks ? 0 : FILE_FLAG_OPEN_REPARSE_POINT), nullptr);
}

// Owner-only files (the projects' needs plan, part 4, question 6): bits that give the group and
// the others nothing.
bool ownerOnly(int permissions) { return (permissions & 077) == 0; }

// An access list giving the user this program runs as every right and no one else any, for a
// file (or a directory, whose files and directories made later take it too). False where the
// system would not say who the user is.
bool ownerOnlyList(bool directory, std::vector<BYTE>& user, std::vector<BYTE>& list) {
    HANDLE token = nullptr;
    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    user.assign(size, 0);
    const bool got = size > 0 && GetTokenInformation(token, TokenUser, user.data(), size, &size) != 0;
    CloseHandle(token);
    if (!got) return false;
    PSID sid = reinterpret_cast<TOKEN_USER*>(user.data())->User.Sid;
    const DWORD listSize = sizeof(ACL) + sizeof(ACCESS_ALLOWED_ACE) - sizeof(DWORD) + GetLengthSid(sid);
    list.assign(listSize, 0);
    PACL acl = reinterpret_cast<PACL>(list.data());
    return InitializeAcl(acl, listSize, ACL_REVISION) != 0 &&
           AddAccessAllowedAceEx(acl, ACL_REVISION, directory ? (OBJECT_INHERIT_ACE | CONTAINER_INHERIT_ACE) : 0, FILE_ALL_ACCESS, sid) != 0;
}

// The access list of an open file (WRITE_DAC and READ_CONTROL) made by the bits: its owner's
// alone where they give the group and the others nothing; otherwise, where it was made its
// owner's alone (its list kept from its folder's), its folder's inherited again.
std::error_code setAccessList(HANDLE h, int permissions, bool directory) {
    if (ownerOnly(permissions)) {
        std::vector<BYTE> user, list;
        if (!ownerOnlyList(directory, user, list)) return lastError();
        const DWORD r = SetSecurityInfo(h, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr,
                                        reinterpret_cast<PACL>(list.data()), nullptr);
        return r == ERROR_SUCCESS ? std::error_code() : std::error_code(static_cast<int>(r), std::system_category());
    }
    PACL dacl = nullptr;
    PSECURITY_DESCRIPTOR described = nullptr;
    DWORD r = GetSecurityInfo(h, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &dacl, nullptr, &described);
    if (r != ERROR_SUCCESS) return std::error_code(static_cast<int>(r), std::system_category());
    SECURITY_DESCRIPTOR_CONTROL control = 0;
    DWORD revision = 0;
    if (GetSecurityDescriptorControl(described, &control, &revision) && (control & SE_DACL_PROTECTED) != 0)
        r = SetSecurityInfo(h, SE_FILE_OBJECT, DACL_SECURITY_INFORMATION | UNPROTECTED_DACL_SECURITY_INFORMATION, nullptr, nullptr, dacl, nullptr);
    LocalFree(described);
    return r == ERROR_SUCCESS ? std::error_code() : std::error_code(static_cast<int>(r), std::system_category());
}

// The read-only flag set or cleared by the owner's write bit, 0200, on an open file.
bool setReadOnly(HANDLE h, int permissions) {
    FILE_BASIC_INFO basic{};
    if (!GetFileInformationByHandleEx(h, FileBasicInfo, &basic, sizeof basic)) return false;
    DWORD attributes = basic.FileAttributes;
    if ((permissions & 0200) != 0) attributes &= ~static_cast<DWORD>(FILE_ATTRIBUTE_READONLY);
    else attributes |= FILE_ATTRIBUTE_READONLY;
    if (attributes == basic.FileAttributes) return true;
    FILE_BASIC_INFO change{};  // times of 0 are left as they are
    change.FileAttributes = attributes == 0 ? FILE_ATTRIBUTE_NORMAL : attributes;
    return SetFileInformationByHandle(h, FileBasicInfo, &change, sizeof change) != 0;
}
#else
int64_t nanosOf(const struct timespec& t) { return static_cast<int64_t>(t.tv_sec) * 1000000000LL + t.tv_nsec; }
std::error_code lastError() { return std::error_code(errno, std::generic_category()); }
#endif

class RealHost final : public Host {
public:
    // The stream says no more than that it failed: why is worked out from what is there.
    std::error_code readWhole(const std::string& path, std::string& data) override {
        // Linux opens a directory as a stream, which then throws as it is read (libstdc++'s
        // underflow error): a directory is refused first.
        std::error_code ec;
        if (fs::is_directory(toPath(path), ec)) return std::make_error_code(std::errc::is_a_directory);
        std::ifstream in(toPath(path), std::ios::binary);
        if (!in) return whyNotOpened(toPath(path), false);
        try {
            // Read at its size in one go, then on to its end in pieces: one whose size cannot be told (a pipe), or that grows, still read
            // whole (0.9.50321: a character at a time through istreambuf_iterator before, JadeProbe's scan of 250 driver images half of
            // its main thread's time in it).
            data.clear();
            std::streamoff size = -1;
            if (in.seekg(0, std::ios::end)) {
                size = in.tellg();
                in.seekg(0, std::ios::beg);
            }
            if (!in) {
                in.clear();
                size = -1;
            }
            if (size > 0) {
                data.resize(static_cast<size_t>(size));
                in.read(data.data(), static_cast<std::streamsize>(size));
                data.resize(static_cast<size_t>(in.gcount()));
            }
            char piece[65536];
            while (in && (in.read(piece, sizeof piece), in.gcount() > 0)) data.append(piece, static_cast<size_t>(in.gcount()));
            if (in.bad()) return std::make_error_code(std::errc::io_error);
        } catch (const std::exception&) {
            return std::make_error_code(std::errc::io_error);
        }
        return {};
    }

    std::error_code writeWhole(const std::string& path, const std::string& data, bool append) override {
        std::ofstream out(toPath(path), std::ios::binary | (append ? std::ios::app : std::ios::trunc));
        if (!out) return whyNotOpened(toPath(path), true);
        if (out.write(data.data(), static_cast<std::streamsize>(data.size())).flush()) return {};
        return std::make_error_code(std::errc::io_error);
    }

    std::error_code writeWholeWith(const std::string& path, const std::string& data, int permissions) override {
        const fs::path p = toPath(path);
#ifdef _WIN32
        if (!ownerOnly(permissions)) {
            // Only the read-only flag, set once the bytes are there; a list its owner's alone
            // from before is its folder's again.
            if (std::error_code ec = writeWhole(path, data, false)) return ec;
            return setPermissions(path, permissions, true, true);
        }
        // Made with the list, or (where it was there) emptied and given it, before a byte is written.
        std::vector<BYTE> user, list;
        if (!ownerOnlyList(false, user, list)) return lastError();
        SECURITY_DESCRIPTOR described;
        InitializeSecurityDescriptor(&described, SECURITY_DESCRIPTOR_REVISION);
        SetSecurityDescriptorDacl(&described, TRUE, reinterpret_cast<PACL>(list.data()), FALSE);
        SetSecurityDescriptorControl(&described, SE_DACL_PROTECTED, SE_DACL_PROTECTED);
        SECURITY_ATTRIBUTES made{sizeof made, &described, FALSE};
        HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE | WRITE_DAC | READ_CONTROL, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &made,
                               CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return whyNotOpened(p, true);
        std::error_code failed = setAccessList(h, permissions, false);
        for (size_t at = 0; !failed && at < data.size();) {
            DWORD wrote = 0;
            const DWORD piece = static_cast<DWORD>(std::min<size_t>(data.size() - at, 1u << 30));
            if (!WriteFile(h, data.data() + at, piece, &wrote, nullptr)) failed = lastError();
            at += wrote;
        }
        if (!failed && !setReadOnly(h, permissions)) failed = lastError();
        CloseHandle(h);
        return failed;
#else
        // open's bits are cut by the umask, and kept where the file was there: fchmod sets them
        // all, before a byte is written.
        const int fd = ::open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, static_cast<mode_t>(permissions));
        if (fd < 0) return whyNotOpened(p, true);
        std::error_code failed;
        if (::fchmod(fd, static_cast<mode_t>(permissions)) != 0) failed = lastError();
        for (size_t at = 0; !failed && at < data.size();) {
            const ssize_t wrote = ::write(fd, data.data() + at, data.size() - at);
            if (wrote < 0) {
                if (errno != EINTR) failed = lastError();
                continue;
            }
            at += static_cast<size_t>(wrote);
        }
        if (::close(fd) != 0 && !failed) failed = lastError();
        return failed;
#endif
    }

    std::error_code info(const std::string& path, bool followLinks, Info& out) override {
        const fs::path p = toPath(path);
#ifdef _WIN32
        HANDLE h = openAttributes(p, followLinks, FILE_READ_ATTRIBUTES);
        if (h == INVALID_HANDLE_VALUE) {
            const std::error_code failed = lastError();
            // A file the system will not open even for what is kept of it (pagefile.sys): what
            // its directory's listing says, as CPython does.
            if (failed.value() == ERROR_ACCESS_DENIED || failed.value() == ERROR_SHARING_VIOLATION) {
                WIN32_FIND_DATAW found;
                HANDLE f = FindFirstFileW(p.c_str(), &found);
                if (f != INVALID_HANDLE_VALUE) {
                    FindClose(f);
                    out.attributes = found.dwFileAttributes;
                    out.kind = (found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ? 1 : 0;
                    out.size = out.kind == 1 ? 0 : (static_cast<uint64_t>(found.nFileSizeHigh) << 32) | found.nFileSizeLow;
                    out.permissions = permissionsOf(found.dwFileAttributes, p);
                    out.modified = nanosOf(found.ftLastWriteTime);
                    out.accessed = nanosOf(found.ftLastAccessTime);
                    out.created = nanosOf(found.ftCreationTime);
                    return {};
                }
            }
            return failed;
        }
        FILE_ATTRIBUTE_TAG_INFO tag{};
        const bool tagged = GetFileInformationByHandleEx(h, FileAttributeTagInfo, &tag, sizeof tag) != 0;
        const bool reparse = tagged && (tag.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
        const bool link = reparse && (tag.ReparseTag == IO_REPARSE_TAG_SYMLINK || tag.ReparseTag == IO_REPARSE_TAG_MOUNT_POINT);
        if (!followLinks && reparse && !link) {
            // A reparse point of another kind (a cloud file's, an app's alias) is what it leads to.
            CloseHandle(h);
            return info(path, true, out);
        }
        BY_HANDLE_FILE_INFORMATION known{};
        FILE_BASIC_INFO basic{};
        const bool got = GetFileInformationByHandle(h, &known) != 0;
        const std::error_code failed = got ? std::error_code() : lastError();
        const bool gotBasic = GetFileInformationByHandleEx(h, FileBasicInfo, &basic, sizeof basic) != 0;
        CloseHandle(h);
        if (!got) return failed;
        out.attributes = known.dwFileAttributes;
        out.kind = link && !followLinks ? 2 : (known.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0 ? 1 : 0;
        out.size = out.kind == 1 ? 0 : (static_cast<uint64_t>(known.nFileSizeHigh) << 32) | known.nFileSizeLow;
        out.permissions = permissionsOf(known.dwFileAttributes, p);
        out.modified = nanosOf(known.ftLastWriteTime);
        out.accessed = nanosOf(known.ftLastAccessTime);
        out.created = nanosOf(known.ftCreationTime);
        if (gotBasic) out.changed = nanosOf(static_cast<uint64_t>(basic.ChangeTime.QuadPart));
        out.fileId = (static_cast<uint64_t>(known.nFileIndexHigh) << 32) | known.nFileIndexLow;
        out.device = known.dwVolumeSerialNumber;
        out.links = known.nNumberOfLinks;
        return {};
#else
        struct stat st{};
        if ((followLinks ? ::stat(p.c_str(), &st) : ::lstat(p.c_str(), &st)) != 0) return lastError();
        out.kind = S_ISREG(st.st_mode) ? 0 : S_ISDIR(st.st_mode) ? 1 : S_ISLNK(st.st_mode) ? 2 : 3;
        out.size = static_cast<uint64_t>(st.st_size);
        out.permissions = static_cast<int>(st.st_mode & 07777);
#ifdef __APPLE__
        out.modified = nanosOf(st.st_mtimespec);
        out.accessed = nanosOf(st.st_atimespec);
        out.changed = nanosOf(st.st_ctimespec);
        out.created = nanosOf(st.st_birthtimespec);
#else
        out.modified = nanosOf(st.st_mtim);
        out.accessed = nanosOf(st.st_atim);
        out.changed = nanosOf(st.st_ctim);
#if defined(__linux__) && defined(STATX_BTIME)
        struct statx sx{};
        if (::statx(AT_FDCWD, p.c_str(), followLinks ? 0 : AT_SYMLINK_NOFOLLOW, STATX_BTIME, &sx) == 0 && (sx.stx_mask & STATX_BTIME) != 0)
            out.created = static_cast<int64_t>(sx.stx_btime.tv_sec) * 1000000000LL + sx.stx_btime.tv_nsec;
#endif
#endif
        out.fileId = static_cast<uint64_t>(st.st_ino);
        out.device = static_cast<uint64_t>(st.st_dev);
        out.links = static_cast<uint64_t>(st.st_nlink);
        out.user = static_cast<int64_t>(st.st_uid);
        out.group = static_cast<int64_t>(st.st_gid);
        return {};
#endif
    }

    std::error_code setPermissions(const std::string& path, int permissions, bool followLinks, [[maybe_unused]] bool byAccessList) override {
        const fs::path p = toPath(path);
#ifdef _WIN32
        // The read-only flag, as CPython's chmod; and, by the access list, owner-only bits.
        HANDLE h = openAttributes(p, followLinks, FILE_READ_ATTRIBUTES | FILE_WRITE_ATTRIBUTES | (byAccessList ? WRITE_DAC | READ_CONTROL : 0));
        if (h == INVALID_HANDLE_VALUE) return lastError();
        std::error_code failed;
        if (byAccessList) {
            BY_HANDLE_FILE_INFORMATION known{};
            const bool directory = GetFileInformationByHandle(h, &known) && (known.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
            failed = setAccessList(h, permissions, directory);
        }
        if (!failed && !setReadOnly(h, permissions)) failed = lastError();
        CloseHandle(h);
        return failed;
#else
        const int r = followLinks ? ::chmod(p.c_str(), static_cast<mode_t>(permissions))
                                  : ::fchmodat(AT_FDCWD, p.c_str(), static_cast<mode_t>(permissions), AT_SYMLINK_NOFOLLOW);
        return r == 0 ? std::error_code() : lastError();
#endif
    }

    std::error_code setTimes(const std::string& path, std::optional<int64_t> accessed, std::optional<int64_t> modified, bool followLinks) override {
        const fs::path p = toPath(path);
#ifdef _WIN32
        HANDLE h = openAttributes(p, followLinks, FILE_WRITE_ATTRIBUTES);
        if (h == INVALID_HANDLE_VALUE) return lastError();
        FILE_BASIC_INFO change{};  // what is 0 is left as it is
        if (accessed) change.LastAccessTime.QuadPart = ticksOf(*accessed);
        if (modified) change.LastWriteTime.QuadPart = ticksOf(*modified);
        const bool done = SetFileInformationByHandle(h, FileBasicInfo, &change, sizeof change) != 0;
        const std::error_code failed = done ? std::error_code() : lastError();
        CloseHandle(h);
        return failed;
#else
        struct timespec times[2];
        for (int i = 0; i < 2; i++) {
            const std::optional<int64_t>& t = i == 0 ? accessed : modified;
            if (!t) {
                times[i].tv_sec = 0;
                times[i].tv_nsec = UTIME_OMIT;
            } else {
                int64_t seconds = *t / 1000000000LL, nanos = *t % 1000000000LL;
                if (nanos < 0) {
                    seconds--;
                    nanos += 1000000000LL;
                }
                times[i].tv_sec = static_cast<time_t>(seconds);
                times[i].tv_nsec = static_cast<long>(nanos);
            }
        }
        return ::utimensat(AT_FDCWD, p.c_str(), times, followLinks ? 0 : AT_SYMLINK_NOFOLLOW) == 0 ? std::error_code() : lastError();
#endif
    }

    std::error_code makeLink(const std::string& link, const std::string& target, bool symbolic, bool directory) override {
#ifdef _WIN32
        if (!symbolic) return CreateHardLinkW(toPath(link).c_str(), toPath(target).c_str(), nullptr) ? std::error_code() : lastError();
        // Windows reads a link's target with its own separators.
        std::string written = target;
        std::replace(written.begin(), written.end(), '/', static_cast<char>(92));
        const DWORD flags = (directory ? SYMBOLIC_LINK_FLAG_DIRECTORY : 0) | SYMBOLIC_LINK_FLAG_ALLOW_UNPRIVILEGED_CREATE;
        return CreateSymbolicLinkW(toPath(link).c_str(), toPath(written).c_str(), flags) ? std::error_code() : lastError();
#else
        (void)directory;
        const std::string to = bytesKeeping(target), from = bytesKeeping(link);
        const int r = symbolic ? ::symlink(to.c_str(), from.c_str()) : ::link(to.c_str(), from.c_str());
        return r == 0 ? std::error_code() : lastError();
#endif
    }

    std::error_code readLink(const std::string& path, std::string& target) override {
        std::error_code ec;
        const fs::path found = fs::read_symlink(toPath(path), ec);
        if (!ec) target = fromPath(found);
        return ec;
    }

    std::string currentDirectory() override {
        std::error_code ec;
        const fs::path here = fs::current_path(ec);
        return ec ? std::string(".") : fromPath(here);
    }
    std::error_code changeDirectory(const std::string& path) override {
        std::error_code ec;
        fs::current_path(toPath(path), ec);
        return ec;
    }

    bool exists(const std::string& path) override {
        std::error_code ec;
        const fs::path p = toPath(path);
        if (fs::exists(p, ec)) return true;
        // A file the system cannot follow to anything it knows, but there itself: a Unix domain
        // socket's on Windows (2026-11-19), a reparse point of its own kind. A symbolic link to
        // nothing is still not there.
        const fs::file_status itself = fs::symlink_status(p, ec);
        return !ec && fs::exists(itself) && !fs::is_symlink(itself);
    }
    bool isFile(const std::string& path) override {
        std::error_code ec;
        return fs::is_regular_file(toPath(path), ec);
    }
    bool isDirectory(const std::string& path) override {
        std::error_code ec;
        return fs::is_directory(toPath(path), ec);
    }
    bool isSymbolicLink(const std::string& path) override {
        std::error_code ec;
        const fs::file_status status = fs::symlink_status(toPath(path), ec);
        if (ec) return false;
#ifdef _WIN32
        if (status.type() == fs::file_type::junction) return true;
#endif
        return status.type() == fs::file_type::symlink;
    }
    std::optional<uint64_t> size(const std::string& path) override {
        std::error_code ec;
        const auto size = fs::file_size(toPath(path), ec);
        if (ec) return std::nullopt;
        return static_cast<uint64_t>(size);
    }
    std::optional<int64_t> lastModified(const std::string& path) override {
        std::error_code ec;
        const auto time = fs::last_write_time(toPath(path), ec);
        if (ec) return std::nullopt;
        const auto system = std::chrono::clock_cast<std::chrono::system_clock>(time);
        return std::chrono::duration_cast<std::chrono::nanoseconds>(system.time_since_epoch()).count();
    }
    std::error_code setLastModified(const std::string& path, int64_t nanoseconds) override {
        std::error_code ec;
        const auto system = std::chrono::system_clock::time_point(
            std::chrono::duration_cast<std::chrono::system_clock::duration>(std::chrono::nanoseconds(nanoseconds)));
        fs::last_write_time(toPath(path), std::chrono::clock_cast<fs::file_time_type::clock>(system), ec);
        return ec;
    }

    bool remove(const std::string& path, std::error_code& ec) override { return fs::remove(toPath(path), ec) && !ec; }
    uint64_t removeAll(const std::string& path, std::error_code& ec) override {
        return static_cast<uint64_t>(fs::remove_all(treePath(path), ec));
    }
    void makeDirectory(const std::string& path, bool parents, std::error_code& ec) override {
        if (parents) fs::create_directories(toPath(path), ec);
        else fs::create_directory(toPath(path), ec);
    }
    std::error_code move(const std::string& from, const std::string& to) override {
        std::error_code ec;
        fs::rename(toPath(from), toPath(to), ec);
        return ec;
    }
    bool copy(const std::string& from, const std::string& to, bool overwrite, std::error_code& ec) override {
        return fs::copy_file(toPath(from), toPath(to), overwrite ? fs::copy_options::overwrite_existing : fs::copy_options::none, ec);
    }
    std::error_code list(const std::string& path, std::vector<std::string>& names) override {
        std::error_code ec;
        fs::directory_iterator it(toPath(path), ec);
        if (ec) return ec;
        for (const fs::directory_iterator end; it != end; it.increment(ec)) names.push_back(fromPath(it->path().filename()));
        return ec;  // a failed step leaves the iterator at the end, the error in ec
    }
    std::error_code entries(const std::string& path, std::vector<Entry>& found) override {
        std::error_code ec;
        fs::directory_iterator it(toPath(path), ec);
        if (ec) return ec;
        // What a directory_entry gives without following links is what the listing read, kept
        // with it: on Windows each from the same FindNextFile, so nothing more is asked.
        for (const fs::directory_iterator end; it != end; it.increment(ec)) {
            const fs::directory_entry& e = *it;
            Entry made;
            made.name = fromPath(e.path().filename());
            std::error_code unknown;
            const fs::file_type type = e.symlink_status(unknown).type();
#ifdef _WIN32
            made.link = type == fs::file_type::symlink || type == fs::file_type::junction;
#else
            made.link = type == fs::file_type::symlink;
#endif
            made.directory = type == fs::file_type::directory;
            made.file = type == fs::file_type::regular;
            if (made.file) {
                const auto size = e.file_size(unknown);
                if (!unknown) made.size = static_cast<uint64_t>(size);
            }
            unknown.clear();
            if (!made.link) {
                const auto time = e.last_write_time(unknown);
                if (!unknown) {
                    const auto system = std::chrono::clock_cast<std::chrono::system_clock>(time);
                    made.modified = std::chrono::duration_cast<std::chrono::nanoseconds>(system.time_since_epoch()).count();
                }
            }
            found.push_back(std::move(made));
        }
        return ec;  // as list: a failed step ends the listing, the error in ec
    }
    std::string canonical(const std::string& path, std::error_code& ec) override { return fromPath(fs::canonical(toPath(path), ec)); }
    std::string absolute(const std::string& path) override {
        std::error_code ec;
        const fs::path written = toPath(path);
        const fs::path absolute = fs::absolute(written, ec);
        return fromPath(ec ? written : absolute.lexically_normal());
    }
    int permissions(const std::string& path) override {
        std::error_code ec;
        const fs::path native = toPath(path);
        const fs::file_status status = fs::status(native, ec);
        if (ec || !fs::exists(status)) return 0;
#ifdef _WIN32
        const fs::perms p = status.permissions();
        int bits = (p & fs::perms::owner_read) != fs::perms::none ? 4 : 0;
        if ((p & fs::perms::owner_write) != fs::perms::none) bits |= 2;
        // Windows runs a file by its extension, which PATHEXT lists.
        std::string ext = fromPath(native.extension());
        for (char& c : ext) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        const char* runnable = std::getenv("PATHEXT");
        const std::string runnables = runnable != nullptr ? runnable : ".COM;.EXE;.BAT;.CMD";
        if (fs::is_regular_file(status) && !ext.empty() && (";" + runnables + ";").find(";" + ext + ";") != std::string::npos) bits |= 1;
#else
        // As the system judges it for this program: by owner, group or anyone, and for root.
        const std::string text = native.native();
        int bits = ::access(text.c_str(), R_OK) == 0 ? 4 : 0;
        if (::access(text.c_str(), W_OK) == 0) bits |= 2;
        if (::access(text.c_str(), X_OK) == 0) bits |= 1;
#endif
        return bits;
    }
    // On Windows its read-only flag; elsewhere by its owner, as Java's setWritable has it, and
    // kept from being written by anyone.
    std::error_code setWritable(const std::string& path, bool writable) override {
        std::error_code ec;
        fs::permissions(toPath(path), writable ? fs::perms::owner_write : fs::perms::owner_write | fs::perms::group_write | fs::perms::others_write,
                        writable ? fs::perm_options::add : fs::perm_options::remove, ec);
        return ec;
    }
    std::optional<std::string> createTemp(const std::string& prefix, const std::string& suffix, bool directory, std::string& base,
                                          std::error_code& ec) override {
        const fs::path folder = fs::temp_directory_path(ec);
        if (ec) return std::nullopt;
        base = fromPath(folder);
        static std::atomic<uint64_t> counter{0};
        for (int tries = 0; tries < 100; tries++) {
            const uint64_t mixed = (static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count()) * 6364136223846793005ULL) +
                                   (++counter * 1442695040888963407ULL);
            const fs::path made = folder / toPath(prefix + std::to_string(mixed % 1000000000000ULL) + suffix);
            if (directory) {
                if (fs::create_directory(made, ec)) return fromPath(made);
            } else {
                // Made only if nothing is there: two programs never get the same file.
#ifdef _WIN32
                HANDLE h = CreateFileW(made.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
                if (h != INVALID_HANDLE_VALUE) {
                    CloseHandle(h);
                    return fromPath(made);
                }
#else
                if (!fs::exists(made, ec)) {
                    std::ofstream(made).close();
                    return fromPath(made);
                }
#endif
            }
        }
        ec.clear();
        return std::nullopt;
    }
    bool windowsPaths() const override {
#ifdef _WIN32
        return true;
#else
        return false;
#endif
    }
};

}  // namespace

Host& realHost() {
    static RealHost host;
    return host;
}

}  // namespace ww
