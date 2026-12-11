#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <utility>
#include <vector>

#include "host.h"

namespace ww {

class VM;

// A failure a sandbox makes happen (M6.6.2): whenever `operation` ("read", "write", "list",
// "open", "delete", "move", "copy", "mkdir", or "any") is done to `path` ("*" for every path),
// with `error` as what the system would say. A read, a write and a list go `after` bytes or
// names first; the others fail at once.
struct SandboxFault {
    std::string operation;
    std::string path;
    int64_t after = 0;
    std::string error;
};

// A host that keeps everything in memory (sandbox.cpp): what a sandbox's code reaches in place of
// the system.
class SandboxHost : public Host {
public:
    bool isSandbox() const override { return true; }
    virtual void addFault(SandboxFault fault) = 0;
    // What is there now is what changes() compares with.
    virtual void keepStart() = 0;
    // What has been made, changed or deleted since keepStart, each as a kind and a path, by path.
    virtual std::vector<std::pair<std::string, std::string>> changes() = 0;
    // A directory of the real system copied in, at the root under `name`.
    virtual std::error_code copyIn(Host& real, const std::string& from, const std::string& name) = 0;
    // What a fault says an operation on a path (or a host) fails with; empty where none does.
    virtual std::string faultMessage(const std::string& operation, const std::string& path) = 0;

    int64_t id = 0;  // the number the program's Sandbox knows it by
    // The sandbox it was made in, 0 for none: code in a sandbox enters only those made in it
    // (the sandbox plan, part 2).
    int64_t madeIn = 0;

    // The sandbox this is a machine of (the sandbox DNS plan, part 3), whose clock it keeps time
    // by and whose network it is on with that sandbox's other machines; null for a sandbox of its
    // own. A machine's wall clock is its own (wallStart), its time passing the sandbox's: an
    // advance of any of them moves all.
    std::shared_ptr<SandboxHost> world;
    const SandboxHost* root() const { return world != nullptr ? world.get() : this; }

    // Its clock, in nanoseconds since it was made (the sandbox plan, part 4, the user's answer):
    // it ticks one second a second, as the real one does, from the time it was made with, and
    // Sandbox.advance moves it on at once. A sleep, a timer's delay and a wait with a time limit
    // take their time by it. Its wall clock starts at `wallStart`, 2000-01-01 00:00 UTC unless
    // Sandbox.run was given another.
    static constexpr int64_t kWallStart = 946684800LL * 1000000000LL;
    int64_t wallStart = kWallStart;
    int64_t now() const {
        if (world != nullptr) return world->now();
        return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - made_).count() + moved_.load();
    }
    void advance(int64_t nanoseconds) {
        if (world != nullptr) {
            world->advance(nanoseconds);
            return;
        }
        if (nanoseconds > 0) moved_.fetch_add(nanoseconds);
    }

    // What it tells its program of the machine (part 4): the cores (4 unless given, the same on
    // every machine; threads still run on the real ones), what the program was started with,
    // and its name. Its process id is 1, its command ["ww", name].
    int64_t cores = 4;
    std::vector<std::string> arguments;
    std::string programName = "program";

    // Its randomness: from a fixed seed, the same each run, unless the program seeds it.
    std::mt19937_64 random{1};
    std::mutex randomMutex;

    // Its installed fonts (step 6): the font files of this folder of the real system, if it was
    // given one; the system's otherwise, which nothing in a sandbox can change.
    std::string fontsFrom;

    // Its clipboard (step 6), in place of the system's: what was put there, by MIME type
    // (o-snips-clipboard).
    std::vector<std::pair<std::string, std::string>> clipboard;
    std::mutex clipboardMutex;

    // Its computer's name on its network (System.hostName; sandbox plan, part 1): "sandbox"
    // unless Sandbox.run was given one.
    std::string hostName = "sandbox";

private:
    const std::chrono::steady_clock::time_point made_ = std::chrono::steady_clock::now();
    std::atomic<int64_t> moved_{0};  // what Sandbox.advance has added
};

// A time limit measured by the clock of the code that set it (the sandbox plan, part 4): the
// real one, or a sandbox's, which ticks as the real one does and jumps with Sandbox.advance. A
// wait in a sandbox looks again at least every kLookMs, so that an advance ends it in time.
class HostDeadline {
public:
    static constexpr int64_t kLookMs = 20;
    HostDeadline(Host& host, int64_t timeoutMs)
        : limited_(timeoutMs >= 0), box_(host.isSandbox() ? static_cast<SandboxHost*>(&host) : nullptr),
          at_(box_ != nullptr ? box_->now() : realNow()) {
        at_ += std::max<int64_t>(timeoutMs, 0) * 1000000;
    }
    bool limited() const { return limited_; }
    bool passed() const { return limited_ && nowHere() >= at_; }
    // How long to wait before looking again, in milliseconds (1 at least): what is left; at most
    // kLookMs in a sandbox, which an advance may end early; -1 for no limit.
    int64_t left() const {
        if (!limited_) return -1;
        int64_t ms = (at_ - nowHere() + 999999) / 1000000;
        if (ms < 1) ms = 1;
        return box_ != nullptr ? std::min(ms, kLookMs) : ms;
    }

private:
    static int64_t realNow() {
        return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    }
    int64_t nowHere() const { return box_ != nullptr ? box_->now() : realNow(); }
    bool limited_;
    SandboxHost* box_;
    int64_t at_;
};

std::shared_ptr<SandboxHost> makeSandbox(bool windowsPaths, int64_t diskSize);

// __sandbox, what Sandbox in the standard library (sandbox.ww) is built on.
void registerSandbox(VM& vm);

}  // namespace ww
