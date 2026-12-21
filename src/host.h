#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace ww {

// One end of something read and written byte by byte that a sandbox keeps (M6.6.2): a file of its
// own opened as a stream. A stream of the system's is the system's handle instead (io.cpp).
class Channel {
public:
    virtual ~Channel() = default;
    // Up to `max` bytes: how many; 0 at the end; -1 with `error` filled in, and `timedOut` where
    // what ran out was a read's time limit.
    virtual int read(char* out, size_t max, std::string& error, bool& timedOut) = 0;
    virtual bool write(const char* data, size_t size, std::string& error) = 0;
    virtual void close() = 0;
    // A socket's (step 5): nothing more is written, and how long a read waits, in milliseconds,
    // 0 for as long as it takes.
    virtual void shutdownOutput() {}
    virtual void setReadTimeout(int64_t) {}
    // A file's opened at a position (a RandomAccessFile; the sandbox plan, part 3): up to `count`
    // bytes from `position`, fewer at the end, or -1 with `error`; written there, the file grown
    // where it goes past the end; its size; made that size; on its disk. Another channel has none
    // of these.
    virtual int64_t readAt(int64_t, char*, size_t, std::string& error) {
        error = "not a file read at a position";
        return -1;
    }
    virtual bool writeAt(int64_t, const char*, size_t, std::string& error) {
        error = "not a file written at a position";
        return false;
    }
    virtual int64_t size(std::string& error) {
        error = "not a file read at a position";
        return -1;
    }
    virtual bool setSize(int64_t, std::string& error) {
        error = "not a file written at a position";
        return false;
    }
    virtual bool sync(std::string& error) {
        error = "not a file written at a position";
        return false;
    }
};

// What a program reaches outside itself (M6.6.2): files now; streams, processes, the network,
// the clock and fonts as the sandbox comes. The real host is the system's (host.cpp); a
// sandbox's keeps everything in memory. The standard library's C++ goes through the VM's host
// (VM::host) for each of these, and never to the system itself.
//
// Paths are the program's text, UTF-8. Each call may come from any thread: from the VM's, or
// from one doing a blocking job for it (VM::blocking), so a host keeps itself safe for that.
// Failures come back as std::error_code, whose message is what the program is told.
class Host {
public:
    virtual ~Host() = default;

    // ---- Files ----

    // A whole file read, or written (or added to); an error where it cannot be.
    virtual std::error_code readWhole(const std::string& path, std::string& data) = 0;
    virtual std::error_code writeWhole(const std::string& path, const std::string& data, bool append) = 0;
    // A whole file written with its permission bits (the projects' needs plan, part 4): made
    // with them, or given them where it was there, before a byte of `data` is in it, so that it
    // is never readable by others, not for a moment. On Windows, bits giving the group and the
    // others nothing (0600, 0400) make an access list giving its owner alone everything, its
    // folder's not inherited; other bits keep only the read-only flag (0200). By default: the
    // file written, then given the bits, which is as good where nothing else can look in between
    // (a sandbox, whose files only its program reaches), and lets 0400 be written at all.
    virtual std::error_code writeWholeWith(const std::string& path, const std::string& data, int permissions) {
        if (std::error_code ec = writeWhole(path, data, false)) return ec;
        return setPermissions(path, permissions, true, true);
    }
    // A whole file written so that at every moment, whatever fails, the path holds all of what it
    // held or all of `data` (writeText(whole = true)): made beside it under another name, put on
    // the disk, then moved over it in one step; what was made is removed where anything fails.
    // Through links, as a write in place goes. A file that was there leaves the new one its
    // permissions: on Windows its access list, attributes and time of making; elsewhere its bits,
    // and its owner, group and extended attributes where the system allows it. `permissions`, not
    // -1, as writeWholeWith's. One that could not be written in place (read-only) is an error
    // here too; what is no file (a pipe, a device) is written as it is.
    virtual std::error_code writeReplacing(const std::string& path, const std::string& data, int permissions) = 0;

    virtual bool exists(const std::string& path) = 0;
    virtual bool isFile(const std::string& path) = 0;
    virtual bool isDirectory(const std::string& path) = 0;
    // Whether the path itself is a symbolic link (on Windows a junction too), whatever it leads to.
    virtual bool isSymbolicLink(const std::string& path) = 0;
    // In bytes; nothing where it is not there.
    virtual std::optional<uint64_t> size(const std::string& path) = 0;
    // When it was last written, in nanoseconds since the start of 1970; nothing where it is not there.
    virtual std::optional<int64_t> lastModified(const std::string& path) = 0;
    virtual std::error_code setLastModified(const std::string& path, int64_t nanoseconds) = 0;

    // A file, or a directory with nothing in it: whether it was there and is gone.
    virtual bool remove(const std::string& path, std::error_code& ec) = 0;
    // It and everything in it: how many were removed.
    virtual uint64_t removeAll(const std::string& path, std::error_code& ec) = 0;
    // The directory, and with `parents` any missing above it.
    virtual void makeDirectory(const std::string& path, bool parents, std::error_code& ec) = 0;
    virtual std::error_code move(const std::string& from, const std::string& to) = 0;
    // False, with no error, where something is at `to` and `overwrite` is not given.
    virtual bool copy(const std::string& from, const std::string& to, bool overwrite, std::error_code& ec) = 0;
    // The names in a directory, in no order; an error where it is not one, or where reading it
    // fails part of the way.
    virtual std::error_code list(const std::string& path, std::vector<std::string>& names) = 0;
    // What is in a directory, each with what it is, its size and its time, as the system gives
    // them while listing it (on Windows in the same call, with nothing more to ask): in no order,
    // with the errors of list.
    struct Entry {
        std::string name;
        // What the entry itself is: a link (on Windows a junction too) is neither a file nor a
        // directory, whatever it leads to.
        bool directory = false, file = false, link = false;
        uint64_t size = 0;                // a file's, in bytes; 0 for anything else
        std::optional<int64_t> modified;  // nanoseconds since the start of 1970, where known
    };
    virtual std::error_code entries(const std::string& path, std::vector<Entry>& found) = 0;
    // With `.`, `..` and links worked out.
    virtual std::string canonical(const std::string& path, std::error_code& ec) = 0;
    // From the current directory, `.` and `..` worked out but not links; the path itself where
    // that cannot be done.
    virtual std::string absolute(const std::string& path) = 0;
    // What this program may do to it, as bits: 4 read, 2 write, 1 run; 0 if it is not there.
    virtual int permissions(const std::string& path) = 0;
    virtual std::error_code setWritable(const std::string& path, bool writable) = 0;
    // A new empty file or directory in the temporary directory, its name starting with
    // `prefix` (and a file's ending with `suffix`): its path, or nothing, with the directory it
    // was to be in, where none can be made.
    virtual std::optional<std::string> createTemp(const std::string& prefix, const std::string& suffix, bool directory,
                                                  std::string& base, std::error_code& ec) = 0;
    // Whether its paths are Windows' (`C:\data\a.txt`, either slash between names) rather than
    // Linux's (`/data/a.txt`): what the path functions (name, parent, join) go by.
    virtual bool windowsPaths() const = 0;

    // ---- What the system keeps of a file (FilePath.info, 5.3 step 6) ----

    // What the system says of a file, a directory or a link: the stat of POSIX, and what Windows
    // keeps (its attributes, its three times, its volume and file index).
    struct Info {
        int kind = 0;                     // 0 a file, 1 a directory, 2 a symbolic link (on Windows a junction too), 3 anything else
        uint64_t size = 0;                // a file's bytes; a link's, the length of what it holds
        int permissions = 0;              // POSIX's bits, 07777; on Windows 0444 or 0666 (read-only or not), 0111 more for a directory and a program
        int64_t modified = 0, accessed = 0;  // nanoseconds since the start of 1970
        std::optional<int64_t> changed;   // when what is kept of it (not its bytes) last changed, where the system says
        std::optional<int64_t> created;   // when it was made, where the system says
        uint64_t fileId = 0, device = 0, links = 1;
        int64_t user = 0, group = 0;      // its owner's numbers; 0 on Windows
        uint32_t attributes = 0;          // Windows' FILE_ATTRIBUTE bits; 0 elsewhere
    };
    // An error (none there, not to be reached) where the system says nothing of it; `followLinks`
    // false for the link itself.
    virtual std::error_code info(const std::string&, bool, Info&) { return unsupported(); }
    // Its permission bits as POSIX has them; `followLinks` false for a link itself, where the
    // system has that. On Windows the read-only flag (0200), and with `byAccessList` (all but
    // Snippy's os.chmod, which keeps CPython's ways) bits giving the group and the others nothing
    // make its access list its owner's alone, as writeWholeWith does; other bits give a file made
    // so its folder's again (its access list inherited once more).
    virtual std::error_code setPermissions(const std::string&, int, bool, bool) { return unsupported(); }
    // When it was last read and written, each in nanoseconds since 1970, either left as it is.
    virtual std::error_code setTimes(const std::string&, std::optional<int64_t>, std::optional<int64_t>, bool) { return unsupported(); }
    // A link at `link` (`symbolic`, then `directory`): symbolic, holding `target` as written
    // (`directory` for Windows, which marks a link to a directory), or hard, another name for the
    // file at `target`.
    virtual std::error_code makeLink(const std::string&, const std::string&, bool, bool) { return unsupported(); }
    // What a symbolic link holds, as it was written.
    virtual std::error_code readLink(const std::string&, std::string&) { return unsupported(); }
    // The current directory, which paths that do not start at a root start from; and changing it.
    virtual std::string currentDirectory() { return windowsPaths() ? "C:\\" : "/"; }
    virtual std::error_code changeDirectory(const std::string&) { return unsupported(); }

    // ---- Streams ----

    // A file opened as a stream ("r", "w" or "a"): a sandbox's channel to it, or null with
    // `error` where it cannot be. The real host gives none, and the stream is the system's.
    virtual std::shared_ptr<Channel> openFile(const std::string&, const std::string&, std::string&) { return nullptr; }
    // A file opened at a position (part 3): to read, or to read and write (`writable`, made where it
    // is not there): a sandbox's channel to it, or null with `error`, and in `why` what kind of
    // failure it is. The real host gives none, and the file is the system's.
    virtual std::shared_ptr<Channel> openRandom(const std::string&, bool, std::string&, std::error_code&) { return nullptr; }

    // Whether it is a sandbox's: what it has no form of yet is refused there, never done on the
    // system.
    virtual bool isSandbox() const { return false; }

protected:
    static std::error_code unsupported() { return std::make_error_code(std::errc::operation_not_supported); }
};

// The system's.
Host& realHost();

}  // namespace ww
