// A sandbox's host (M6.6.2): files kept in memory, faults that make their rare failures happen,
// and nothing of the system reached. What `Sandbox` in the standard library (sandbox.ww) is
// built on; see the M6.6.2 plan, in plans/plans-and-gaps.html.
#include "sandbox.h"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstring>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <unordered_map>

#include "builtins.h"
#include "vm.h"

namespace ww {

namespace {

int64_t nowNanoseconds() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

// Errors with a message a fault gives ("the device is not ready"): each message kept once, its
// number the error's value.
class FaultCategory final : public std::error_category {
public:
    const char* name() const noexcept override { return "sandbox"; }
    std::string message(int value) const override {
        std::lock_guard<std::mutex> hold(mutex_);
        // Numbered from 1: an error numbered 0 is none.
        return value >= 1 && static_cast<size_t>(value) <= messages_.size() ? messages_[static_cast<size_t>(value) - 1] : "a fault";
    }
    std::error_code make(const std::string& text) {
        std::lock_guard<std::mutex> hold(mutex_);
        for (size_t i = 0; i < messages_.size(); i++)
            if (messages_[i] == text) return std::error_code(static_cast<int>(i + 1), *this);
        messages_.push_back(text);
        return std::error_code(static_cast<int>(messages_.size()), *this);
    }

private:
    mutable std::mutex mutex_;
    std::vector<std::string> messages_;
};

FaultCategory& faults() {
    static FaultCategory category;
    return category;
}

std::error_code errc(std::errc e) { return std::make_error_code(e); }

struct Node;

// A name in a directory: as it was written (the key it is kept by may differ in case), and what
// it names. A file given more names by hard links is named in more than one place (part 3).
struct Child {
    std::string name;
    std::shared_ptr<Node> node;
};

struct Node {
    bool directory = false;
    // A symbolic link (the sandbox plan, part 3): what it holds, as it was written, and whether it
    // was made as one to a directory, as Windows marks it. It has no bytes or names of its own.
    bool link = false;
    bool linkToDirectory = false;
    std::string target;
    std::string data;
    int64_t modified = 0;
    bool writable = true;
    uint64_t links = 1;  // how many names a file has: more than one after hard links
    std::map<std::string, Child> children;
};

// The most links followed for one path, as Linux's; past it the path is a loop.
constexpr int kMostLinks = 40;
// The most bytes one file of a sandbox holds, kept in memory as it is: a write or a size past it
// fails as a file too large does.
constexpr uint64_t kMostFileBytes = uint64_t{1} << 31;

class VirtualHost;

// A file of the sandbox, opened: as a stream, read from where it was read to or written at its
// end; or at a position, a RandomAccessFile's (part 3). It holds the file itself, as the system's
// handle does: moved, it is still the one read and written; deleted, it is kept until it is
// closed. The faults it meets are those of the path it was opened by.
class FileChannel final : public Channel {
public:
    enum class Mode { Read, Write, Positions, PositionsWritten };
    FileChannel(std::shared_ptr<VirtualHost> host, std::shared_ptr<Node> node, std::string path, Mode mode)
        : host_(std::move(host)), node_(std::move(node)), path_(std::move(path)), mode_(mode) {}
    int read(char* out, size_t max, std::string& error, bool& timedOut) override;
    bool write(const char* data, size_t size, std::string& error) override;
    void close() override { closed_ = true; }
    int64_t readAt(int64_t position, char* out, size_t count, std::string& error) override;
    bool writeAt(int64_t position, const char* data, size_t count, std::string& error) override;
    int64_t size(std::string& error) override;
    bool setSize(int64_t size, std::string& error) override;
    bool sync(std::string& error) override;

private:
    bool open(std::string& error) const {
        if (closed_.load()) error = "the file is closed";
        return !closed_.load();
    }
    bool positions(std::string& error) const {
        if (mode_ == Mode::Positions || mode_ == Mode::PositionsWritten) return true;
        error = "the stream is not a file opened at a position";
        return false;
    }
    std::shared_ptr<VirtualHost> host_;
    std::shared_ptr<Node> node_;
    std::string path_;
    Mode mode_;
    size_t position_ = 0;  // a stream's: read so far; for writing, written so far
    std::atomic<bool> closed_{false};
};

class VirtualHost final : public SandboxHost, public std::enable_shared_from_this<VirtualHost> {
public:
    VirtualHost(bool windows, int64_t diskSize) : windows_(windows), diskSize_(diskSize) {
        root_->directory = true;
        root_->modified = nowNanoseconds();
        std::error_code ec;
        makeDirectory(windows_ ? "C:\\Temp" : "/tmp", true, ec);
    }

    // ---- Paths ----

    bool isSeparator(char c) const { return c == '/' || (windows_ && c == '\\'); }
    std::string keyOf(const std::string& name) const {
        if (!windows_) return name;
        std::string key = name;
        for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return key;
    }
    // The names a path is written with, `.` and empty ones left out but `..` kept, and whether it
    // starts at the root. False for one on a drive other than the sandbox's one, C:.
    bool pieces(const std::string& text, std::vector<std::string>& names, bool& rooted) const {
        std::string_view path = text;
        rooted = false;
        if (windows_ && path.size() >= 2 && path[1] == ':') {
            if (std::tolower(static_cast<unsigned char>(path[0])) != 'c') return false;
            path.remove_prefix(2);
            rooted = true;  // the current directory is the root
        }
        if (!path.empty() && isSeparator(path[0])) rooted = true;
        size_t at = 0;
        while (at <= path.size()) {
            size_t end = at;
            while (end < path.size() && !isSeparator(path[end])) end++;
            const std::string_view name = path.substr(at, end - at);
            if (!name.empty() && name != ".") names.emplace_back(name);
            at = end + 1;
        }
        return true;
    }
    // The names from the root to what a path names as it is written, `.` and `..` worked out, from
    // the current directory (the root) where it does not start at one; links not followed. False
    // for one on another drive.
    bool split(const std::string& text, std::vector<std::string>& names) const {
        std::vector<std::string> written;
        bool rooted = false;
        if (!pieces(text, written, rooted)) return false;
        for (std::string& name : written) {
            if (name != "..") names.push_back(std::move(name));
            else if (!names.empty()) names.pop_back();
        }
        return true;
    }
    std::string display(const std::vector<std::string>& names) const {
        std::string text = windows_ ? "C:\\" : "/";
        for (size_t i = 0; i < names.size(); i++) {
            if (i > 0) text += windows_ ? '\\' : '/';
            text += names[i];
        }
        return text;
    }
    // The path written plainly: what a fault is matched against.
    std::string normal(const std::string& text) const {
        std::vector<std::string> names;
        return split(text, names) ? display(names) : text;
    }

    // ---- The tree; with the lock held ----

    // The names from the root to where a path leads (part 3): each symbolic link on the way
    // followed, from the directory it is in where what it holds does not start at a root, and `..`
    // gone back over after it, as the system does; the last name followed too where `followLast`.
    // What is not there is left as it is written. False, with `ec`, for a path on another drive or
    // one with more than kMostLinks links in a row.
    bool resolve(const std::string& path, bool followLast, std::vector<std::string>& names, std::error_code& ec) {
        std::vector<std::string> pending;  // the names still to go, the next last
        bool rooted = false;
        if (!pieces(path, pending, rooted)) {
            ec = errc(std::errc::no_such_file_or_directory);
            return false;
        }
        std::reverse(pending.begin(), pending.end());
        names.clear();
        std::vector<Node*> at{root_.get()};  // what each name leads to; null where nothing is
        int followed = 0;
        while (!pending.empty()) {
            std::string name = std::move(pending.back());
            pending.pop_back();
            if (name == "..") {
                if (!names.empty()) {
                    names.pop_back();
                    at.pop_back();
                }
                continue;
            }
            Node* parent = at.back();
            Node* node = nullptr;
            if (parent != nullptr && parent->directory) {
                auto child = parent->children.find(keyOf(name));
                if (child != parent->children.end()) node = child->second.node.get();
            }
            if (node == nullptr || !node->link || (pending.empty() && !followLast)) {
                names.push_back(std::move(name));
                at.push_back(node);
                continue;
            }
            if (++followed > kMostLinks) {
                ec = errc(std::errc::too_many_symbolic_link_levels);
                return false;
            }
            std::vector<std::string> inner;
            bool innerRooted = false;
            if (!pieces(node->target, inner, innerRooted)) {
                ec = errc(std::errc::no_such_file_or_directory);
                return false;
            }
            if (innerRooted) {
                names.clear();
                at.resize(1);
            }
            pending.insert(pending.end(), inner.rbegin(), inner.rend());
        }
        return true;
    }
    Node* find(const std::vector<std::string>& names) {
        Node* node = root_.get();
        for (const std::string& name : names) {
            if (!node->directory) return nullptr;
            auto child = node->children.find(keyOf(name));
            if (child == node->children.end()) return nullptr;
            node = child->second.node.get();
        }
        return node;
    }
    // What a path leads to, its links followed (the last too unless `followLast` is false); null
    // where nothing is.
    Node* find(const std::string& path, bool followLast = true) {
        std::vector<std::string> names;
        std::error_code ec;
        return resolve(path, followLast, names, ec) ? find(names) : nullptr;
    }
    // As find, held: what an open file keeps.
    std::shared_ptr<Node> held(const std::vector<std::string>& names) {
        if (names.empty()) return root_;
        Node* parent = find(std::vector<std::string>(names.begin(), names.end() - 1));
        if (parent == nullptr || !parent->directory) return nullptr;
        auto child = parent->children.find(keyOf(names.back()));
        return child == parent->children.end() ? nullptr : child->second.node;
    }
    // The directory the last name is in, and that name, from the names a path leads to; null,
    // with `ec`, where the directory is not one.
    Node* parentOf(std::vector<std::string> names, std::string& last, std::error_code& ec) {
        if (names.empty()) {
            ec = errc(std::errc::invalid_argument);
            return nullptr;
        }
        last = names.back();
        names.pop_back();
        Node* parent = find(names);
        if (parent == nullptr) ec = errc(std::errc::no_such_file_or_directory);
        else if (!parent->directory) ec = errc(std::errc::not_a_directory);
        return ec ? nullptr : parent;
    }
    // From a path: the last name itself where it is a link, unless `followLast`.
    Node* parentOf(const std::string& path, std::string& last, std::error_code& ec, bool followLast = false) {
        std::vector<std::string> names;
        if (!resolve(path, followLast, names, ec)) return nullptr;
        return parentOf(std::move(names), last, ec);
    }
    // A file at `names`, empty, made where nothing is; what is there where something is.
    std::shared_ptr<Node> fileAt(const std::vector<std::string>& names, std::error_code& ec) {
        std::string last;
        Node* parent = parentOf(names, last, ec);
        if (parent == nullptr) return nullptr;
        Child& slot = parent->children[keyOf(last)];
        if (slot.node == nullptr) {
            slot.name = last;
            slot.node = std::make_shared<Node>();
            slot.node->modified = nowNanoseconds();
        }
        return slot.node;
    }
    // A file's bytes counted once however many names it has.
    uint64_t used(const Node& node, std::unordered_map<const Node*, bool>& seen) const {
        if (!seen.emplace(&node, true).second) return 0;
        uint64_t total = node.data.size();
        for (const auto& [key, child] : node.children) total += used(*child.node, seen);
        return total;
    }
    bool roomFor(int64_t more) const {
        if (diskSize_ < 0) return true;
        std::unordered_map<const Node*, bool> seen;
        return static_cast<int64_t>(used(*root_, seen)) + more <= diskSize_;
    }
    // A name gone from its directory: a file has one name fewer; a directory, and what was in it,
    // are gone. How many names were removed.
    static uint64_t unnamed(Node& node) {
        uint64_t count = 1;
        if (!node.directory && node.links > 0) node.links--;
        for (auto& [key, child] : node.children) count += unnamed(*child.node);
        return count;
    }

    // The fault for an operation on a path, if any: matched against the path as written and
    // against where its links lead.
    const SandboxFault* faultFor(const std::string& operation, const std::string& path) {
        if (faults_.empty()) return nullptr;
        const std::string written = normal(path);
        std::string leads;
        std::vector<std::string> names;
        std::error_code ec;
        if (resolve(path, true, names, ec)) leads = display(names);
        for (const SandboxFault& fault : faults_) {
            if (fault.operation != operation && fault.operation != "any") continue;
            if (fault.path == "*") return &fault;
            const std::string named = normal(fault.path);
            if (named == written || named == leads) return &fault;
        }
        return nullptr;
    }
    std::error_code faultError(const SandboxFault& fault) { return faults().make(fault.error); }

    // ---- Files ----

    std::error_code readWhole(const std::string& path, std::string& data) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("open", path)) return faultError(*fault);
        std::vector<std::string> names;
        std::error_code ec;
        if (!resolve(path, true, names, ec)) return ec;
        Node* node = find(names);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        if (node->directory) return errc(std::errc::is_a_directory);
        if (const SandboxFault* fault = faultFor("read", path); fault != nullptr && static_cast<int64_t>(node->data.size()) > fault->after)
            return faultError(*fault);
        data = node->data;
        return {};
    }
    std::error_code writeWhole(const std::string& path, const std::string& data, bool append) override {
        std::lock_guard<std::mutex> hold(mutex_);
        return writeHeld(path, data, append);
    }
    // writeWhole, with the lock held: through a link to what it leads to, made where it is not.
    std::error_code writeHeld(const std::string& path, const std::string& data, bool append) {
        if (const SandboxFault* fault = faultFor("open", path)) return faultError(*fault);
        std::vector<std::string> names;
        std::error_code ec;
        if (!resolve(path, true, names, ec)) return ec;
        std::string last;
        Node* parent = parentOf(names, last, ec);
        if (parent == nullptr) return ec;
        auto existing = parent->children.find(keyOf(last));
        Node* there = existing != parent->children.end() ? existing->second.node.get() : nullptr;
        if (there != nullptr && there->directory) return errc(std::errc::is_a_directory);
        if (there != nullptr && !there->writable) return errc(std::errc::permission_denied);
        const size_t current = there != nullptr ? there->data.size() : 0;
        const size_t before = append ? current : 0;
        size_t take = data.size();
        const SandboxFault* failing = faultFor("write", path);
        if (failing != nullptr && static_cast<int64_t>(data.size()) > failing->after) take = static_cast<size_t>(std::max<int64_t>(failing->after, 0));
        else failing = nullptr;
        if (before + take > kMostFileBytes) return errc(std::errc::file_too_large);
        // Room for it is judged before anything is made, so that nothing is left half made.
        if (!roomFor(static_cast<int64_t>(before + take) - static_cast<int64_t>(current))) return errc(std::errc::no_space_on_device);
        std::shared_ptr<Node> file = fileAt(names, ec);
        if (file == nullptr) return ec;
        if (!append) file->data.clear();
        file->data.append(data, 0, take);
        file->modified = nowNanoseconds();
        return failing != nullptr ? faultError(*failing) : std::error_code();
    }
    // Another file under the name, as moving one over it leaves (a name given the old one by a hard
    // link keeps it); a fault of writing the path, or of moving it, leaves what was there.
    std::error_code writeReplacing(const std::string& path, const std::string& data, int permissions) override {
        {
            std::lock_guard<std::mutex> hold(mutex_);
            if (const SandboxFault* fault = faultFor("open", path)) return faultError(*fault);
            std::vector<std::string> names;
            std::error_code ec;
            if (!resolve(path, true, names, ec)) return ec;
            std::string last;
            Node* parent = parentOf(names, last, ec);
            if (parent == nullptr) return ec;
            auto existing = parent->children.find(keyOf(last));
            const Node* there = existing != parent->children.end() ? existing->second.node.get() : nullptr;
            if (there != nullptr && there->directory) return errc(std::errc::is_a_directory);
            if (there != nullptr && !there->writable) return errc(std::errc::permission_denied);
            if (const SandboxFault* fault = faultFor("write", path); fault != nullptr && static_cast<int64_t>(data.size()) > fault->after)
                return faultError(*fault);
            if (data.size() > kMostFileBytes) return errc(std::errc::file_too_large);
            // Both are on the disk until the new one is moved over the old.
            if (!roomFor(static_cast<int64_t>(data.size()))) return errc(std::errc::no_space_on_device);
            if (const SandboxFault* fault = faultFor("move", path)) return faultError(*fault);
            auto made = std::make_shared<Node>();
            made->data = data;
            made->modified = nowNanoseconds();
            Child& slot = parent->children[keyOf(last)];
            if (slot.node != nullptr) unnamed(*slot.node);
            else slot.name = last;
            slot.node = std::move(made);
        }
        return permissions >= 0 ? setPermissions(path, permissions, true, true) : std::error_code();
    }

    bool exists(const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        return find(path) != nullptr;
    }
    bool isFile(const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        return node != nullptr && !node->directory && !node->link;
    }
    bool isDirectory(const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        return node != nullptr && node->directory;
    }
    bool isSymbolicLink(const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path, false);
        return node != nullptr && node->link;
    }
    std::optional<uint64_t> size(const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        if (node == nullptr || node->directory) return std::nullopt;
        return node->data.size();
    }
    std::optional<int64_t> lastModified(const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        if (node == nullptr) return std::nullopt;
        return node->modified;
    }
    std::error_code setLastModified(const std::string& path, int64_t nanoseconds) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        node->modified = nanoseconds;
        return {};
    }

    // A link itself is removed, not what it leads to.
    bool remove(const std::string& path, std::error_code& ec) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("delete", path)) {
            ec = faultError(*fault);
            return false;
        }
        std::string last;
        Node* parent = parentOf(path, last, ec);
        if (parent == nullptr) {
            ec.clear();  // nothing there
            return false;
        }
        auto child = parent->children.find(keyOf(last));
        if (child == parent->children.end()) return false;
        if (child->second.node->directory && !child->second.node->children.empty()) {
            ec = errc(std::errc::directory_not_empty);
            return false;
        }
        unnamed(*child->second.node);
        parent->children.erase(child);
        return true;
    }
    uint64_t removeAll(const std::string& path, std::error_code& ec) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("delete", path)) {
            ec = faultError(*fault);
            return 0;
        }
        std::string last;
        Node* parent = parentOf(path, last, ec);
        if (parent == nullptr) {
            ec.clear();
            return 0;
        }
        auto child = parent->children.find(keyOf(last));
        if (child == parent->children.end()) return 0;
        const uint64_t count = unnamed(*child->second.node);
        parent->children.erase(child);
        return count;
    }
    void makeDirectory(const std::string& path, bool parents, std::error_code& ec) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("mkdir", path)) {
            ec = faultError(*fault);
            return;
        }
        std::vector<std::string> names;
        if (!resolve(path, false, names, ec)) return;
        Node* node = root_.get();
        for (size_t i = 0; i < names.size(); i++) {
            if (!node->directory) {
                ec = errc(std::errc::not_a_directory);
                return;
            }
            auto found = node->children.find(keyOf(names[i]));
            if (found == node->children.end()) {
                if (!parents && i + 1 < names.size()) {
                    ec = errc(std::errc::no_such_file_or_directory);
                    return;
                }
                Child& slot = node->children[keyOf(names[i])];
                slot.name = names[i];
                slot.node = std::make_shared<Node>();
                slot.node->directory = true;
                slot.node->modified = nowNanoseconds();
                node = slot.node.get();
                continue;
            }
            Node* there = found->second.node.get();
            if (i + 1 == names.size() && !there->directory) {
                // A link to a directory is one to make directories in, as the system's is.
                Node* leads = there->link && parents ? find(path) : nullptr;
                if (leads == nullptr || !leads->directory) ec = errc(std::errc::file_exists);
                return;
            }
            node = there;
        }
    }
    // A link itself is moved, not what it leads to.
    std::error_code move(const std::string& from, const std::string& to) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("move", from)) return faultError(*fault);
        std::vector<std::string> source, target;
        std::error_code ec;
        if (!resolve(from, false, source, ec) || !resolve(to, false, target, ec)) return ec;
        if (source.empty() || target.empty()) return errc(std::errc::invalid_argument);
        if (target.size() > source.size() && std::equal(source.begin(), source.end(), target.begin(),
                                                        [&](const std::string& a, const std::string& b) { return keyOf(a) == keyOf(b); }))
            return errc(std::errc::invalid_argument);  // into itself
        std::string fromLast, toLast;
        Node* fromParent = parentOf(source, fromLast, ec);
        if (fromParent == nullptr) return ec;
        auto moving = fromParent->children.find(keyOf(fromLast));
        if (moving == fromParent->children.end()) return errc(std::errc::no_such_file_or_directory);
        Node* toParent = parentOf(target, toLast, ec);
        if (toParent == nullptr) return ec;
        auto there = toParent->children.find(keyOf(toLast));
        const Node* mover = moving->second.node.get();
        if (there != toParent->children.end() && there->second.node.get() != mover) {
            const Node* replaced = there->second.node.get();
            if (replaced->directory && (!mover->directory || !replaced->children.empty()))
                return errc(replaced->children.empty() ? std::errc::is_a_directory : std::errc::directory_not_empty);
            if (!replaced->directory && mover->directory) return errc(std::errc::not_a_directory);
            unnamed(*there->second.node);
        }
        std::shared_ptr<Node> node = std::move(moving->second.node);
        fromParent->children.erase(moving);
        toParent->children[keyOf(toLast)] = Child{toLast, std::move(node)};
        return {};
    }
    // What a link leads to is copied, as the system copies.
    bool copy(const std::string& from, const std::string& to, bool overwrite, std::error_code& ec) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("copy", from)) {
            ec = faultError(*fault);
            return false;
        }
        Node* source = find(from);
        if (source == nullptr) {
            ec = errc(std::errc::no_such_file_or_directory);
            return false;
        }
        if (source->directory) {
            ec = errc(std::errc::is_a_directory);
            return false;
        }
        Node* target = find(to);
        if (target != nullptr && target->directory) {
            ec = errc(std::errc::is_a_directory);
            return false;
        }
        if ((target != nullptr || find(to, false) != nullptr) && !overwrite) return false;
        const std::string data = source->data;
        ec = writeHeld(to, data, false);
        return !ec;
    }
    std::error_code list(const std::string& path, std::vector<std::string>& names) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        if (!node->directory) return errc(std::errc::not_a_directory);
        const SandboxFault* fault = faultFor("list", path);
        for (const auto& [key, child] : node->children) {
            if (fault != nullptr && static_cast<int64_t>(names.size()) >= fault->after) return faultError(*fault);
            names.push_back(child.name);
        }
        if (fault != nullptr) return faultError(*fault);  // fewer names than it lets through: it fails at the end
        return {};
    }
    // As list, with what each is: a file, a directory, or a link, whatever it leads to.
    std::error_code entries(const std::string& path, std::vector<Entry>& found) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        if (!node->directory) return errc(std::errc::not_a_directory);
        const SandboxFault* fault = faultFor("list", path);
        for (const auto& [key, child] : node->children) {
            if (fault != nullptr && static_cast<int64_t>(found.size()) >= fault->after) return faultError(*fault);
            const Node& item = *child.node;
            Entry made;
            made.name = child.name;
            made.link = item.link;
            made.directory = item.directory;
            made.file = !item.directory && !item.link;
            made.size = made.file ? item.data.size() : 0;
            made.modified = item.modified;
            found.push_back(std::move(made));
        }
        if (fault != nullptr) return faultError(*fault);
        return {};
    }
    std::string canonical(const std::string& path, std::error_code& ec) override {
        std::lock_guard<std::mutex> hold(mutex_);
        std::vector<std::string> names;
        if (!resolve(path, true, names, ec)) return path;
        if (find(names) == nullptr) {
            ec = errc(std::errc::no_such_file_or_directory);
            return path;
        }
        // Each name as it was made, not as it was written, as the system gives it.
        Node* node = root_.get();
        for (std::string& name : names) {
            const Child& child = node->children.at(keyOf(name));
            name = child.name;
            node = child.node.get();
        }
        return display(names);
    }
    std::string absolute(const std::string& path) override { return normal(path); }
    int permissions(const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        if (node == nullptr) return 0;
        if (node->directory) return 7;
        return 4 | (node->writable ? 2 : 0);
    }
    std::error_code setWritable(const std::string& path, bool writable) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        node->writable = writable;
        return {};
    }
    // What a sandbox keeps of a file: what it is, its size, whether it may be written, its names,
    // and one time, which stands for all of them; it has no owners or devices. A link's size is
    // that of what it holds, as the system's.
    std::error_code info(const std::string& path, bool followLinks, Info& out) override {
        std::lock_guard<std::mutex> hold(mutex_);
        std::vector<std::string> names;
        std::error_code ec;
        if (!resolve(path, followLinks, names, ec)) return ec;
        Node* node = find(names);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        out.kind = node->link ? 2 : node->directory ? 1 : 0;
        out.size = node->link ? node->target.size() : node->directory ? 0 : node->data.size();
        out.permissions = node->link ? 0777 : node->directory ? 0755 : node->writable ? 0644 : 0444;
        out.modified = out.accessed = node->modified;
        out.changed = node->modified;
        out.fileId = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(node) >> 4);
        out.links = node->directory ? 1 : node->links;
        return {};
    }
    std::error_code setPermissions(const std::string& path, int permissions, bool followLinks, bool) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path, followLinks);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        if (!node->link) node->writable = (permissions & 0200) != 0;
        return {};
    }
    std::error_code setTimes(const std::string& path, std::optional<int64_t>, std::optional<int64_t> modified, bool followLinks) override {
        std::lock_guard<std::mutex> hold(mutex_);
        Node* node = find(path, followLinks);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        if (modified) node->modified = *modified;
        return {};
    }
    // A symbolic link holds what it was given, which need not be there; a hard link is another
    // name for the file at `target` (a link there itself, not what it leads to, as the system's).
    std::error_code makeLink(const std::string& link, const std::string& target, bool symbolic, bool directory) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("link", link)) return faultError(*fault);
        std::string last;
        std::error_code ec;
        Node* parent = parentOf(link, last, ec);
        if (parent == nullptr) return ec;
        if (parent->children.count(keyOf(last)) != 0) return errc(std::errc::file_exists);
        std::shared_ptr<Node> named;
        if (symbolic) {
            if (target.empty()) return errc(std::errc::no_such_file_or_directory);
            named = std::make_shared<Node>();
            named->link = true;
            named->linkToDirectory = directory;
            named->target = target;
            named->modified = nowNanoseconds();
        } else {
            std::vector<std::string> names;
            if (!resolve(target, false, names, ec)) return ec;
            named = held(names);
            if (named == nullptr) return errc(std::errc::no_such_file_or_directory);
            if (named->directory) return errc(std::errc::operation_not_permitted);
            named->links++;
        }
        parent->children[keyOf(last)] = Child{last, std::move(named)};
        return {};
    }
    std::error_code readLink(const std::string& path, std::string& target) override {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("link", path)) return faultError(*fault);
        Node* node = find(path, false);
        if (node == nullptr) return errc(std::errc::no_such_file_or_directory);
        if (!node->link) return errc(std::errc::invalid_argument);
        target = node->target;
        return {};
    }
    std::optional<std::string> createTemp(const std::string& prefix, const std::string& suffix, bool directory, std::string& base,
                                          std::error_code& ec) override {
        base = windows_ ? "C:\\Temp" : "/tmp";
        for (int tries = 0; tries < 100; tries++) {
            const std::string made = base + (windows_ ? "\\" : "/") + prefix + std::to_string(++tempCounter_) + suffix;
            if (exists(made)) continue;
            if (directory) {
                makeDirectory(made, false, ec);
                if (ec) return std::nullopt;
            } else if ((ec = writeWhole(made, "", false))) {
                return std::nullopt;
            }
            return made;
        }
        return std::nullopt;
    }
    bool windowsPaths() const override { return windows_; }

    // ---- Streams, and files at a position ----

    std::shared_ptr<Channel> openFile(const std::string& path, const std::string& mode, std::string& error) override {
        const bool reading = mode == "r";
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("open", path)) {
            error = "cannot open '" + path + "': " + fault->error;
            return nullptr;
        }
        std::vector<std::string> names;
        std::error_code ec;
        std::shared_ptr<Node> node;
        if (resolve(path, true, names, ec)) node = held(names);
        if (reading && (ec || node == nullptr || node->directory)) {
            if (!ec) ec = errc(node == nullptr ? std::errc::no_such_file_or_directory : std::errc::is_a_directory);
            error = "cannot open '" + path + "': " + ec.message();
            return nullptr;
        }
        if (!reading) {
            // Made, or emptied for "w", as the system's open does.
            if (!ec && (mode == "w" || node == nullptr)) ec = writeHeld(path, std::string(), false);
            if (!ec) node = held(names);
            if (!ec && node != nullptr && node->directory) ec = errc(std::errc::is_a_directory);
            if (!ec && node != nullptr && !node->writable) ec = errc(std::errc::permission_denied);
            if (ec || node == nullptr) {
                error = "cannot open '" + path + "' to write: " + (ec ? ec : errc(std::errc::no_such_file_or_directory)).message();
                return nullptr;
            }
        }
        return std::make_shared<FileChannel>(shared_from_this(), std::move(node), path, reading ? FileChannel::Mode::Read : FileChannel::Mode::Write);
    }

    // A file to read and write at a position (part 3): to read, the file must be there; to write
    // too, it is made where it is not. The words and the error are those of the system's.
    std::shared_ptr<Channel> openRandom(const std::string& path, bool writable, std::string& error, std::error_code& why) override {
        std::lock_guard<std::mutex> hold(mutex_);
        const std::string failed = std::string(writable ? "cannot open file '" : "cannot read file '") + path + "': ";
        if (const SandboxFault* fault = faultFor("open", path)) {
            error = failed + fault->error;
            return nullptr;
        }
        std::vector<std::string> names;
        std::shared_ptr<Node> node;
        if (resolve(path, true, names, why)) {
            node = held(names);
            if (node == nullptr && writable) {
                // Made, through a link to nothing too, as the system's open makes it.
                node = fileAt(names, why);
            } else if (node == nullptr) {
                why = errc(std::errc::no_such_file_or_directory);
            } else if (node->directory) {
                why = errc(std::errc::is_a_directory);
                node = nullptr;
            } else if (writable && !node->writable) {
                why = errc(std::errc::permission_denied);
                node = nullptr;
            }
        }
        if (node == nullptr) {
            if (!why) why = errc(std::errc::no_such_file_or_directory);
            error = failed + why.message();
            return nullptr;
        }
        return std::make_shared<FileChannel>(shared_from_this(), std::move(node), path,
                                             writable ? FileChannel::Mode::PositionsWritten : FileChannel::Mode::Positions);
    }

    // For a FileChannel's stream: up to `max` bytes from `position`, as the file is now.
    int readFrom(Node& node, const std::string& path, size_t& position, char* out, size_t max, std::string& error) {
        std::lock_guard<std::mutex> hold(mutex_);
        size_t limit = node.data.size();
        const SandboxFault* fault = faultFor("read", path);
        if (fault != nullptr) limit = std::min<size_t>(limit, static_cast<size_t>(std::max<int64_t>(fault->after, 0)));
        if (position >= limit) {
            if (fault != nullptr && node.data.size() > limit) {
                error = "cannot read '" + path + "': " + fault->error;
                return -1;
            }
            return 0;
        }
        const size_t count = std::min(max, limit - position);
        std::copy_n(node.data.data() + position, count, out);
        position += count;
        return static_cast<int>(count);
    }
    // For a FileChannel's stream: bytes added at the end, `written` so far through it.
    bool addTo(Node& node, const std::string& path, size_t& written, const char* data, size_t size, std::string& error) {
        std::lock_guard<std::mutex> hold(mutex_);
        size_t take = size;
        const SandboxFault* fault = faultFor("write", path);
        if (fault != nullptr) {
            const size_t room = written >= static_cast<size_t>(std::max<int64_t>(fault->after, 0)) ? 0 : static_cast<size_t>(fault->after) - written;
            take = std::min(take, room);
        }
        if (node.data.size() + take > kMostFileBytes) {
            error = "cannot write '" + path + "': " + errc(std::errc::file_too_large).message();
            return false;
        }
        if (!roomFor(static_cast<int64_t>(take))) {
            error = "cannot write '" + path + "': " + errc(std::errc::no_space_on_device).message();
            return false;
        }
        node.data.append(data, take);
        node.modified = nowNanoseconds();
        written += take;
        if (take < size) {
            error = "cannot write '" + path + "': " + fault->error;
            return false;
        }
        return true;
    }
    // For a FileChannel at a position: up to `count` bytes from `position`, fewer at the end. A
    // read fault lets the bytes before its `after` be read, and fails a read that reaches past
    // them where the file goes on.
    int64_t readAtPosition(Node& node, const std::string& path, int64_t position, char* out, size_t count, std::string& error) {
        std::lock_guard<std::mutex> hold(mutex_);
        const uint64_t size = node.data.size();
        const uint64_t from = static_cast<uint64_t>(position);
        if (const SandboxFault* fault = faultFor("read", path)) {
            const uint64_t limit = static_cast<uint64_t>(std::max<int64_t>(fault->after, 0));
            if (size > limit && from + count > limit && from < size) {
                error = "cannot read: " + fault->error;
                return -1;
            }
        }
        if (from >= size) return 0;
        const size_t got = static_cast<size_t>(std::min<uint64_t>(count, size - from));
        std::copy_n(node.data.data() + from, got, out);
        return static_cast<int64_t>(got);
    }
    // For a FileChannel at a position: written there, the file grown with zeros up to it where it
    // is past the end. A write fault lets the bytes before its `after` be written, and fails then.
    bool writeAtPosition(Node& node, const std::string& path, int64_t position, const char* data, size_t count, std::string& error) {
        std::lock_guard<std::mutex> hold(mutex_);
        const uint64_t from = static_cast<uint64_t>(position);
        size_t take = count;
        const SandboxFault* fault = faultFor("write", path);
        if (fault != nullptr) {
            const uint64_t limit = static_cast<uint64_t>(std::max<int64_t>(fault->after, 0));
            take = from >= limit ? 0 : static_cast<size_t>(std::min<uint64_t>(count, limit - from));
            if (take == count) fault = nullptr;
        }
        if (take > 0) {
            const uint64_t end = from + take;
            if (end > kMostFileBytes) {
                error = "cannot write: " + errc(std::errc::file_too_large).message();
                return false;
            }
            const uint64_t size = node.data.size();
            if (end > size && !roomFor(static_cast<int64_t>(end - size))) {
                error = "cannot write: " + errc(std::errc::no_space_on_device).message();
                return false;
            }
            if (end > size) node.data.resize(static_cast<size_t>(end), '\0');
            std::copy_n(data, take, node.data.data() + from);
            node.modified = nowNanoseconds();
        }
        if (fault != nullptr) {
            error = "cannot write: " + fault->error;
            return false;
        }
        return true;
    }
    int64_t sizeOf(const Node& node) {
        std::lock_guard<std::mutex> hold(mutex_);
        return static_cast<int64_t>(node.data.size());
    }
    // Cut, or grown with zeros; growing past a write fault's `after` fails, as writing there does.
    bool resize(Node& node, const std::string& path, int64_t size, std::string& error) {
        std::lock_guard<std::mutex> hold(mutex_);
        const uint64_t wanted = static_cast<uint64_t>(size);
        const uint64_t current = node.data.size();
        if (wanted > current) {
            const SandboxFault* fault = faultFor("write", path);
            if (fault != nullptr && wanted > static_cast<uint64_t>(std::max<int64_t>(fault->after, 0))) {
                error = "cannot set the size: " + fault->error;
                return false;
            }
            if (wanted > kMostFileBytes || !roomFor(static_cast<int64_t>(wanted - current))) {
                error = "cannot set the size: " + errc(wanted > kMostFileBytes ? std::errc::file_too_large : std::errc::no_space_on_device).message();
                return false;
            }
        }
        node.data.resize(static_cast<size_t>(wanted), '\0');
        node.modified = nowNanoseconds();
        return true;
    }
    // On the sandbox's disk at once, as it is in memory; a sync fault fails it.
    bool synced(const std::string& path, std::string& error) {
        std::lock_guard<std::mutex> hold(mutex_);
        if (const SandboxFault* fault = faultFor("sync", path)) {
            error = "cannot sync: " + fault->error;
            return false;
        }
        return true;
    }

    // ---- What the sandbox is asked ----

    void addFault(SandboxFault fault) override {
        std::lock_guard<std::mutex> hold(mutex_);
        faults_.push_back(std::move(fault));
    }
    std::string faultMessage(const std::string& operation, const std::string& path) override {
        std::lock_guard<std::mutex> hold(mutex_);
        const SandboxFault* fault = faultFor(operation, path);
        return fault != nullptr ? fault->error : std::string();
    }

    // Everything as it is now: each path with whether it is a directory, and a file's contents (a
    // link's, what it holds, marked as a link's).
    std::map<std::string, std::pair<bool, std::string>> snapshot() {
        std::lock_guard<std::mutex> hold(mutex_);
        std::map<std::string, std::pair<bool, std::string>> all;
        std::vector<std::string> names;
        std::function<void(const Node&)> walk = [&](const Node& node) {
            for (const auto& [key, child] : node.children) {
                const Node& item = *child.node;
                names.push_back(child.name);
                all[display(names)] = {item.directory, item.directory ? std::string() : item.link ? std::string("\x01link\x01") + item.target : item.data};
                if (item.directory) walk(item);
                names.pop_back();
            }
        };
        walk(*root_);
        return all;
    }
    void keepStart() override { start_ = snapshot(); }
    std::vector<std::pair<std::string, std::string>> changes() override {
        const auto now = snapshot();
        std::vector<std::pair<std::string, std::string>> found;
        for (const auto& [path, entry] : now) {
            auto before = start_.find(path);
            if (before == start_.end()) found.emplace_back("made", path);
            else if (!entry.first && before->second.second != entry.second) found.emplace_back("changed", path);
        }
        for (const auto& [path, entry] : start_)
            if (now.find(path) == now.end()) found.emplace_back("deleted", path);
        std::sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
        return found;
    }
    // A directory of the real system copied in, as `name` at the root.
    std::error_code copyIn(Host& real, const std::string& from, const std::string& name) override {
        const std::string into = (windows_ ? "C:\\" : "/") + name;
        std::error_code ec;
        makeDirectory(into, true, ec);
        if (ec) return ec;
        std::vector<std::string> names;
        if (std::error_code listed = real.list(from, names)) return listed;
        const char realSeparator = real.windowsPaths() ? '\\' : '/';
        for (const std::string& child : names) {
            const std::string source = from + realSeparator + child;
            const std::string target = into + (windows_ ? "\\" : "/") + child;
            if (real.isDirectory(source)) {
                if (std::error_code inner = copyIn(real, source, name + (windows_ ? "\\" : "/") + child)) return inner;
            } else {
                std::string data;
                if (std::error_code read = real.readWhole(source, data)) return read;
                if (std::error_code written = writeWhole(target, data, false)) return written;
            }
        }
        return {};
    }

private:
    std::mutex mutex_;
    std::shared_ptr<Node> root_ = std::make_shared<Node>();
    bool windows_;
    int64_t diskSize_;  // the most its files may hold together, in bytes; -1 for no limit
    std::vector<SandboxFault> faults_;
    std::map<std::string, std::pair<bool, std::string>> start_;
    std::atomic<uint64_t> tempCounter_{0};
};

int FileChannel::read(char* out, size_t max, std::string& error, bool&) {
    if (closed_.load()) {
        error = "the stream is closed";
        return -1;
    }
    if (mode_ != Mode::Read) {
        error = "the stream is not open for reading";
        return -1;
    }
    return host_->readFrom(*node_, path_, position_, out, max, error);
}

bool FileChannel::write(const char* data, size_t size, std::string& error) {
    if (closed_.load()) {
        error = "the stream is closed";
        return false;
    }
    if (mode_ != Mode::Write) {
        error = "the stream is not open for writing";
        return false;
    }
    return host_->addTo(*node_, path_, position_, data, size, error);
}

int64_t FileChannel::readAt(int64_t position, char* out, size_t count, std::string& error) {
    if (!open(error) || !positions(error)) return -1;
    return host_->readAtPosition(*node_, path_, position, out, count, error);
}

bool FileChannel::writeAt(int64_t position, const char* data, size_t count, std::string& error) {
    if (!open(error) || !positions(error)) return false;
    if (mode_ != Mode::PositionsWritten) {
        error = "cannot write: the file was opened only to read";
        return false;
    }
    return host_->writeAtPosition(*node_, path_, position, data, count, error);
}

int64_t FileChannel::size(std::string& error) {
    if (!open(error) || !positions(error)) return -1;
    return host_->sizeOf(*node_);
}

bool FileChannel::setSize(int64_t size, std::string& error) {
    if (!open(error) || !positions(error)) return false;
    if (mode_ != Mode::PositionsWritten) {
        error = "cannot set the size: the file was opened only to read";
        return false;
    }
    return host_->resize(*node_, path_, size, error);
}

bool FileChannel::sync(std::string& error) {
    if (!open(error) || !positions(error)) return false;
    return host_->synced(path_, error);
}

}  // namespace

std::shared_ptr<SandboxHost> makeSandbox(bool windowsPaths, int64_t diskSize) { return std::make_shared<VirtualHost>(windowsPaths, diskSize); }

namespace {

// The sandboxes the program holds, by number: what the handle of a Sandbox object stands for.
// Its entry goes when the program's Sandbox is collected; code still running in it keeps it.
std::mutex registryMutex;
std::unordered_map<int64_t, std::shared_ptr<SandboxHost>> registry;
std::atomic<int64_t> nextSandbox{1};

void forget(int64_t id) {
    std::lock_guard<std::mutex> hold(registryMutex);
    registry.erase(id);
}

std::shared_ptr<SandboxHost> sandboxOf(VM& vm, Value handle) {
    if (handle.isObjType(ObjType::Resource)) {
        std::lock_guard<std::mutex> hold(registryMutex);
        auto found = registry.find(static_cast<ObjResource*>(handle.as.obj)->id);
        if (found != registry.end()) return found->second;
    }
    throw vm.runtimeError(Thrown::IllegalArgumentException, "not a sandbox");
}

// What each native function is in a sandbox (the sandbox plan, part 2), sorted by name.
const SandboxEntry kNativeTable[] = {
#include "sandbox_natives.inc"
};

const char* className(SandboxClass kind) {
    switch (kind) {
        case SandboxClass::Harmless: return "harmless";
        case SandboxClass::Inside: return "inside";
        case SandboxClass::Tells: return "tells";
        case SandboxClass::Refused: return "refused";
    }
    return "";
}

// [name, class, words] added to `into`; class and words null where `entry` is.
void nativeRow(VM& vm, ObjList* into, const std::string& name, const SandboxEntry* entry) {
    ObjList* line = newList(vm);
    TempRoot keepLine(vm, Value::object(line));
    line->values().push_back(vm.str(name));
    line->values().push_back(entry == nullptr ? Value::null() : vm.str(className(entry->kind)));
    line->values().push_back(entry == nullptr ? Value::null() : vm.str(entry->words));
    into->values().push_back(Value::object(line));
}

}  // namespace

const SandboxEntry* sandboxEntryOf(const std::string& name) {
    const SandboxEntry* const end = std::end(kNativeTable);
    const SandboxEntry* found = std::lower_bound(std::begin(kNativeTable), end, name,
                                                 [](const SandboxEntry& e, const std::string& n) { return std::strcmp(e.name, n.c_str()) < 0; });
    return found != end && name == found->name ? found : nullptr;
}

WwThrow VM::refusedInSandbox(const ObjNative* native) {
    if (native->sandbox == nullptr)
        return runtimeError(Thrown::UnsupportedOperationException, "a sandbox does not call " + native->name +
                                                                       ", which src/sandbox_natives.inc does not class: it may reach past the sandbox");
    return runtimeError(Thrown::UnsupportedOperationException, std::string("a sandbox does not ") + native->sandbox->words + ": it reaches past the sandbox");
}

std::vector<const ObjNative*> VM::everyNative() const {
    std::vector<const ObjNative*> found;
    std::vector<const Obj*> seen;
    auto add = [&](Value v) {
        if (!v.isObjType(ObjType::Native) || std::find(seen.begin(), seen.end(), v.as.obj) != seen.end()) return;
        seen.push_back(v.as.obj);
        found.push_back(asNative(v));
    };
    for (const auto& [name, value] : builtins_) {
        add(value);
        if (!value.isObjType(ObjType::Class)) continue;
        const Table& members = asClass(value)->statics;
        for (uint32_t i = 0; i < members.capacity(); i++)
            if (members.entries()[i].key != nullptr) add(members.entries()[i].value);
    }
    return found;
}

void registerSandbox(VM& vm) {
    ObjClass* box = vm.alloc<ObjClass>(vm.intern("Sandbox"));
    auto def = [&](const char* name, int minArgs, int maxArgs, NativeFn fn) {
        box->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(std::string("Sandbox.") + name, minArgs, maxArgs, fn)));
    };

    // make(windowsPaths, diskSize, copyFrom, seed): a new sandbox, its files empty but for its
    // temporary directory, or with a directory of the real system copied in; diskSize -1 for no
    // limit; its randomness from `seed`.
    // make(windowsPaths, diskSize, copyFrom, seed, fontsFrom, hostName)
    def("make", 5, 6, [](VM& vm, int argc, Value* args) -> Value {
        std::shared_ptr<SandboxHost> made = makeSandbox(args[0].truthy(), vm.toInt(args[1], "disk size"));
        if (argc > 5 && !args[5].isNull()) made->hostName = vm.toStr(args[5], "host name");
        made->random.seed(static_cast<uint64_t>(vm.toInt(args[3], "seed")));
        // Made in a sandbox (the sandbox plan, part 2), what it copies in is of that sandbox's
        // files, and its fonts are that sandbox's: nothing of the system is reached from there.
        Host& here = vm.currentHost();
        SandboxHost* const within = here.isSandbox() ? static_cast<SandboxHost*>(&here) : nullptr;
        if (within != nullptr) {
            made->madeIn = within->id;
            made->fontsFrom = within->fontsFrom;
        }
        if (!args[2].isNull()) {
            const std::string from = vm.toStr(args[2], "directory");
            if (!here.isDirectory(from)) throw vm.runtimeError(Thrown::IllegalArgumentException, "cannot copy '" + from + "' into a sandbox: it is no directory");
            std::string name = from;
            while (name.size() > 1 && (name.back() == '/' || name.back() == '\\')) name.pop_back();
            const size_t slash = name.find_last_of("/\\");
            if (slash != std::string::npos) name = name.substr(slash + 1);
            if (const std::error_code ec = made->copyIn(here, from, name))
                throw vm.runtimeError(Thrown::IllegalArgumentException, "cannot copy '" + from + "' into a sandbox: " + ec.message());
        }
        if (!args[4].isNull()) {
            const std::string fonts = vm.toStr(args[4], "directory");
            if (within != nullptr)
                throw vm.runtimeError(Thrown::IllegalArgumentException, "cannot take fonts from '" + fonts + "': a sandbox made in a sandbox has the fonts of the one it is made in");
            if (!realHost().isDirectory(fonts)) throw vm.runtimeError(Thrown::IllegalArgumentException, "cannot take fonts from '" + fonts + "': it is no directory");
            made->fontsFrom = realHost().absolute(fonts);
        }
        made->keepStart();
        made->id = nextSandbox++;
        {
            std::lock_guard<std::mutex> hold(registryMutex);
            registry[made->id] = made;
        }
        return Value::object(vm.alloc<ObjResource>("sandbox", made->id, &forget));
    });
    // The code running now reaches the sandbox, until leave is given the key enter gives (the
    // sandbox plan, part 2): one the code in the sandbox has not got, so that it cannot leave it.
    // Code in a sandbox enters only a sandbox made in that one.
    def("enter", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<SandboxHost> entered = sandboxOf(vm, args[0]);
        Host& here = vm.currentHost();
        if (here.isSandbox() && entered->madeIn != static_cast<SandboxHost&>(here).id)
            throw vm.runtimeError(Thrown::IllegalStateException, "a sandbox enters only a sandbox made in it");
        static std::random_device device;
        static std::mutex deviceMutex;
        int64_t key = 0;
        {
            std::lock_guard<std::mutex> hold(deviceMutex);
            while (key == 0) key = static_cast<int64_t>((static_cast<uint64_t>(device()) << 32) ^ device());
        }
        vm.enterHost(std::move(entered), key);
        return Value::integer(key);
    });
    def("leave", 1, 1, [](VM& vm, int, Value* args) -> Value {
        if (!args[0].isInt() || args[0].as.i == 0 || !vm.leaveHost(args[0].as.i))
            throw vm.runtimeError(Thrown::IllegalStateException, "only the code that entered a sandbox leaves it");
        return Value::null();
    });
    def("id", 1, 1, [](VM& vm, int, Value* args) -> Value { return Value::integer(sandboxOf(vm, args[0])->id); });
    // What a fault says an operation on a path or host fails with; null where none does.
    def("fault", 3, 3, [](VM& vm, int, Value* args) -> Value {
        const std::string message = sandboxOf(vm, args[0])->faultMessage(vm.toStr(args[1], "operation"), vm.toStr(args[2], "path"));
        return message.empty() ? Value::null() : vm.str(message);
    });
    // Its clock moved on by so many nanoseconds, as if that much time had passed (step 3).
    def("advance", 2, 2, [](VM& vm, int, Value* args) -> Value {
        sandboxOf(vm, args[0])->advance(vm.toInt(args[1], "nanoseconds"));
        return Value::null();
    });
    // machine(sandbox, cores, arguments, program name, wall start): what it tells its program of
    // the machine (the sandbox plan, part 4), set as it is made.
    def("machine", 5, 5, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<SandboxHost> box = sandboxOf(vm, args[0]);
        const int64_t cores = vm.toInt(args[1], "cores");
        if (cores < 1 || cores > 4096) throw vm.runtimeError(Thrown::IllegalArgumentException, "a sandbox has from 1 to 4096 cores, not " + std::to_string(cores));
        if (!args[2].isObjType(ObjType::List)) throw vm.runtimeError(Thrown::ClassCastException, "a sandbox's arguments are a List<string>, not " + vm.typeName(args[2]));
        std::vector<std::string> arguments;
        ObjList* list = asList(args[2]);
        for (size_t i = 0; i < list->size(); i++) arguments.push_back(vm.toStr(vm.listGet(list, i), "argument"));
        box->cores = cores;
        box->arguments = std::move(arguments);
        box->programName = vm.toStr(args[3], "program name");
        // Its wall clock shows the start time now: a machine's clock has been running as long
        // as its sandbox's has (the sandbox DNS plan, part 3).
        box->wallStart = vm.toInt(args[4], "start time") - (box->world != nullptr ? box->now() : 0);
        return Value::null();
    });
    // join(machine, sandbox): the machine, a sandbox just made in `sandbox`, keeps time by that
    // sandbox's clock from now on, as one of its machines (the sandbox DNS plan, part 3); the
    // machines of a machine are its sandbox's.
    def("join", 2, 2, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<SandboxHost> machine = sandboxOf(vm, args[0]);
        std::shared_ptr<SandboxHost> of = sandboxOf(vm, args[1]);
        if (machine->world != nullptr || machine->madeIn != of->id || machine.get() == of.get())
            throw vm.runtimeError(Thrown::IllegalStateException, "a machine joins the sandbox it was just made in");
        machine->world = of->world != nullptr ? of->world : of;
        return Value::null();
    });
    // The number of the sandbox the code running now is in; null on the real system.
    // Its computer's name on its network (sandbox plan, part 1).
    def("hostName", 1, 1, [](VM& vm, int, Value* args) -> Value { return vm.str(sandboxOf(vm, args[0])->hostName); });
    // Whether anything but its handle holds the sandbox: a task or timer of its own waiting, a task
    // set aside, a thread or code running in it. Once its Sandbox.run has returned and nothing
    // does, Sandbox.current need no longer find it.
    def("busy", 1, 1, [](VM& vm, int, Value* args) -> Value {
        if (!args[0].isObjType(ObjType::Resource)) throw vm.runtimeError(Thrown::IllegalArgumentException, "not a sandbox");
        std::lock_guard<std::mutex> hold(registryMutex);
        auto found = registry.find(static_cast<ObjResource*>(args[0].as.obj)->id);
        return Value::boolean(found != registry.end() && found->second.use_count() > 1);
    });
    def("currentId", 0, 0, [](VM& vm, int, Value*) -> Value {
        Host& here = vm.currentHost();
        return here.isSandbox() ? Value::integer(static_cast<SandboxHost&>(here).id) : Value::null();
    });
    // addFault(sandbox, operation, path, after, error)
    def("addFault", 5, 5, [](VM& vm, int, Value* args) -> Value {
        SandboxFault fault;
        fault.operation = vm.toStr(args[1], "operation");
        fault.path = vm.toStr(args[2], "path");
        fault.after = vm.toInt(args[3], "after");
        fault.error = vm.toStr(args[4], "error");
        sandboxOf(vm, args[0])->addFault(std::move(fault));
        return Value::null();
    });
    // What has been made, changed and deleted: [kind, path] for each, by path.
    def("changes", 1, 1, [](VM& vm, int, Value* args) -> Value {
        const auto found = sandboxOf(vm, args[0])->changes();
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (const auto& [kind, path] : found) {
            ObjList* pair = newList(vm);
            TempRoot keepPair(vm, Value::object(pair));
            pair->values().push_back(vm.str(kind));
            pair->values().push_back(vm.str(path));
            list->values().push_back(Value::object(pair));
        }
        return Value::object(list);
    });

    // What each native is in a sandbox (the sandbox plan, part 2; tests/sandbox_natives.ww):
    // natives(), [name, class, words] for every native the program can name, its class null where
    // the table has none; table(), [name, class, words] for each line of the table, in its order.
    def("natives", 0, 0, [](VM& vm, int, Value*) -> Value {
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (const ObjNative* native : vm.everyNative()) nativeRow(vm, list, native->name, native->sandbox);
        return Value::object(list);
    });
    def("table", 0, 0, [](VM& vm, int, Value*) -> Value {
        ObjList* list = newList(vm);
        TempRoot keep(vm, Value::object(list));
        for (const SandboxEntry& entry : kNativeTable) nativeRow(vm, list, entry.name, &entry);
        return Value::object(list);
    });

    vm.defineGlobal("__sandbox", Value::object(box));
}

}  // namespace ww
