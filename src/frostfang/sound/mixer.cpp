// Frostfang's mixer (mixer.h): voices summed into two channels, each with its volume, balance,
// pitch and place in the world, through buses.

#include "mixer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>

#include "vorbis.h"

#include "../../section_ffsound.h"  // last: this file's own code goes in its section (D161)

namespace frostfang::sound {

namespace {

constexpr double kPi = 3.14159265358979323846;

void (*toldTo)(const Told&) = nullptr;
constexpr double kRoot2 = 1.41421356237309504880;

// The balance: the side the sound is towards keeps its full level, the other falls with equal
// power (a sound in the middle has both at full level).
void balance(double pan, double& left, double& right) {
    const double t = (std::clamp(pan, -1.0, 1.0) + 1) * kPi / 4;
    left = std::min(1.0, kRoot2 * std::cos(t));
    right = std::min(1.0, kRoot2 * std::sin(t));
}

// Frames from `data` (its first frame the clip's frame `first`) added into `out` from `pos` by
// `step`, their gains moving by `dl`, `dr` a frame; `last` is the last frame there is, which the
// frame after it is read as. Gives the position after.
template <int Channels, bool Between>
double render(const float* data, int64_t first, int64_t last, double pos, double step, int count, float* out, float& gl, float& gr, float dl, float dr) {
    for (int i = 0; i < count; i++) {
        const int64_t at = static_cast<int64_t>(pos);
        const float* p = data + (at - first) * Channels;
        float left, right;
        if constexpr (Between) {
            const float frac = static_cast<float>(pos - static_cast<double>(at));
            const float* q = at < last ? p + Channels : p;
            left = p[0] + (q[0] - p[0]) * frac;
            right = Channels == 2 ? p[1] + (q[1] - p[1]) * frac : left;
        } else {
            left = p[0];
            right = Channels == 2 ? p[1] : left;
        }
        out[2 * i] += left * gl;
        out[2 * i + 1] += right * gr;
        gl += dl;
        gr += dr;
        pos += step;
    }
    return pos;
}

}  // namespace

struct Mixer::Command {
    enum Kind { Play, Volume, Pan, Pitch, Place, Range, Pause, Stop, BusMake, BusVolume, BusPause, Listener, BusHeard } kind = Play;
    int slot = 0;
    uint32_t generation = 0;
    double a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
    bool flag = false;
    VoiceStart start;
    std::shared_ptr<const Clip> clip;
    std::unique_ptr<VorbisStream> stream;
    std::vector<float> window;
};

struct Mixer::Voice {
    bool active = false;
    uint32_t generation = 0;
    std::shared_ptr<const Clip> clip;
    std::unique_ptr<VorbisStream> stream;
    int bus = 0;
    double pos = 0, pitch = 1;
    bool loop = false;
    int64_t loopStart = 0, loopEnd = -1;
    double volume = 1, target = 1, perSecond = 0;
    bool stopAtEnd = false;
    double pan = 0;
    bool placed = false;
    double x = 0, y = 0, z = 0, near = 1, far = 100;
    bool paused = false, started = false;
    float lastLeft = 0, lastRight = 0;
    // A stream's frames decoded: from windowStart, as many as `window` holds.
    std::vector<float> window;
    int64_t windowStart = 0;
    bool streamEnded = false;
};

struct Mixer::Bus {
    bool used = false;
    int parent = 0;
    double volume = 1, target = 1, perSecond = 0;
    double heard = 1, heardTarget = 1;  // how loud the listener hears it (busHeard)
    bool paused = false;
    // This block's, with its parents'.
    double gainStart = 1, gainEnd = 1;
    bool pausedAll = false;
};

struct Mixer::Retired {
    std::shared_ptr<const Clip> clip;
    std::unique_ptr<VorbisStream> stream;
    std::vector<float> window;
};

Mixer::Mixer(int rate) : rate_(rate), voices_(new Voice[kVoices]), bus_(new Bus[kBuses]) {
    for (int i = 0; i < kVoices; i++) {
        ended_[i].store(0);
        at_[i].store(0);
    }
    bus_[0].used = true;
    bus_[kSandboxBus].used = true;
    bus_[kSandboxBus].volume = bus_[kSandboxBus].target = 0;
    buses_ = 2;
    pending_.reserve(256);
    taken_.reserve(256);
    retired_.reserve(kVoices);
    retireLater_.reserve(kVoices);
    scratch_.resize(8192);
}

Mixer::~Mixer() = default;

// ---- The program's side ----

void Mixer::send(Command&& c) {
    if (toldTo != nullptr) {
        Told t;
        t.kind = static_cast<Told::Kind>(c.kind);  // the same kinds, in the same order
        t.voice = (static_cast<int64_t>(c.generation) << 16) | c.slot;
        t.bus = c.slot;
        t.a = c.a, t.b = c.b, t.c = c.c, t.d = c.d, t.e = c.e, t.f = c.f;
        t.flag = c.flag;
        t.start = &c.start;
        t.clip = &c.clip;
        toldTo(t);
    }
    std::lock_guard<std::mutex> hold(asking_);
    pending_.push_back(std::move(c));
}

int Mixer::slotOf(int64_t voice) const {
    if (voice < 0) return -1;
    const int slot = static_cast<int>(voice & 0xffff);
    if (slot >= kVoices || generation_[slot] != static_cast<uint32_t>(voice >> 16)) return -1;
    return slot;
}

int64_t Mixer::play(std::shared_ptr<const Clip> clip, const VoiceStart& start, std::unique_ptr<VorbisStream> stream) {
    collect();
    static int next = 0;
    for (int tried = 0; tried < kVoices; tried++) {
        const int slot = (next + tried) % kVoices;
        if (ended_[slot].load(std::memory_order_acquire) != generation_[slot]) continue;  // still playing
        next = slot + 1;
        uint32_t generation = generation_[slot] + 1;
        if (generation == 0 || generation > 0x7fffffff) generation = 1;
        generation_[slot] = generation;
        paused_[slot] = start.paused;
        at_[slot].store(0, std::memory_order_relaxed);
        Command c;
        c.kind = Command::Play;
        c.slot = slot;
        c.generation = generation;
        c.start = start;
        c.clip = std::move(clip);
        c.stream = std::move(stream);
        // Room for a stream's frames, made here so that the mixing thread need not.
        if (c.stream) c.window.reserve(size_t{1} << 16);
        send(std::move(c));
        return (static_cast<int64_t>(generation) << 16) | slot;
    }
    return -1;
}

void Mixer::volume(int64_t voice, double volume, double seconds, bool stopAtEnd) {
    const int slot = slotOf(voice);
    if (slot < 0) return;
    Command c;
    c.kind = Command::Volume;
    c.slot = slot;
    c.generation = generation_[slot];
    c.a = std::max(0.0, volume);
    c.b = seconds;
    c.flag = stopAtEnd;
    send(std::move(c));
}

void Mixer::pan(int64_t voice, double pan) {
    const int slot = slotOf(voice);
    if (slot < 0) return;
    Command c;
    c.kind = Command::Pan;
    c.slot = slot;
    c.generation = generation_[slot];
    c.a = std::clamp(pan, -1.0, 1.0);
    send(std::move(c));
}

void Mixer::pitch(int64_t voice, double pitch) {
    const int slot = slotOf(voice);
    if (slot < 0) return;
    Command c;
    c.kind = Command::Pitch;
    c.slot = slot;
    c.generation = generation_[slot];
    c.a = std::clamp(pitch, 1.0 / 16, 16.0);
    send(std::move(c));
}

void Mixer::place(int64_t voice, double x, double y, double z) {
    const int slot = slotOf(voice);
    if (slot < 0) return;
    Command c;
    c.kind = Command::Place;
    c.slot = slot;
    c.generation = generation_[slot];
    c.a = x;
    c.b = y;
    c.c = z;
    send(std::move(c));
}

void Mixer::range(int64_t voice, double near, double far) {
    const int slot = slotOf(voice);
    if (slot < 0) return;
    Command c;
    c.kind = Command::Range;
    c.slot = slot;
    c.generation = generation_[slot];
    c.a = std::max(0.0, near);
    c.b = std::max(c.a + 1e-9, far);
    send(std::move(c));
}

void Mixer::pause(int64_t voice, bool paused) {
    const int slot = slotOf(voice);
    if (slot < 0) return;
    paused_[slot] = paused;
    Command c;
    c.kind = Command::Pause;
    c.slot = slot;
    c.generation = generation_[slot];
    c.flag = paused;
    send(std::move(c));
}

void Mixer::stop(int64_t voice) {
    const int slot = slotOf(voice);
    if (slot < 0) return;
    Command c;
    c.kind = Command::Stop;
    c.slot = slot;
    c.generation = generation_[slot];
    send(std::move(c));
}

int Mixer::state(int64_t voice) const {
    const int slot = slotOf(voice);
    if (slot < 0 || ended_[slot].load(std::memory_order_acquire) == generation_[slot]) return 0;
    return paused_[slot] ? 2 : 1;
}

double Mixer::seconds(int64_t voice) const {
    const int slot = slotOf(voice);
    return slot < 0 ? 0.0 : at_[slot].load(std::memory_order_relaxed);
}

int Mixer::busMake(int parent) {
    if (buses_ >= kBuses || parent < 0 || parent >= buses_ || parent == kSandboxBus) return -1;
    const int bus = buses_++;
    Command c;
    c.kind = Command::BusMake;
    c.slot = bus;
    c.a = parent;
    send(std::move(c));
    return bus;
}

void Mixer::busVolume(int bus, double volume, double seconds) {
    if (bus < 0 || bus >= buses_ || bus == kSandboxBus) return;
    Command c;
    c.kind = Command::BusVolume;
    c.slot = bus;
    c.a = std::max(0.0, volume);
    c.b = seconds;
    send(std::move(c));
}

void Mixer::busHeard(int bus, double level) {
    if (bus < 0 || bus >= buses_ || bus == kSandboxBus) return;
    Command c;
    c.kind = Command::BusHeard;
    c.slot = bus;
    c.a = std::max(0.0, level);
    send(std::move(c));
}

void Mixer::busPause(int bus, bool paused) {
    if (bus < 0 || bus >= buses_ || bus == kSandboxBus) return;
    Command c;
    c.kind = Command::BusPause;
    c.slot = bus;
    c.flag = paused;
    send(std::move(c));
}

void Mixer::listener(double x, double y, double z, double rightX, double rightY, double rightZ) {
    const double length = std::sqrt(rightX * rightX + rightY * rightY + rightZ * rightZ);
    Command c;
    c.kind = Command::Listener;
    c.a = x;
    c.b = y;
    c.c = z;
    c.d = length > 0 ? rightX / length : 1;
    c.e = length > 0 ? rightY / length : 0;
    c.f = length > 0 ? rightZ / length : 0;
    send(std::move(c));
}

void Mixer::collect() {
    std::vector<Retired> freeing;
    {
        std::lock_guard<std::mutex> hold(retiring_);
        if (retired_.empty()) return;
        freeing.reserve(kVoices);
        std::swap(freeing, retired_);
    }
}

MixStats Mixer::stats() const {
    std::lock_guard<std::mutex> hold(statsLock_);
    return stats_;
}

// ---- The mixing thread's side ----

void Mixer::retire(Voice& v) {
    v.active = false;
    Retired r;
    r.clip = std::move(v.clip);
    r.stream = std::move(v.stream);
    r.window = std::move(v.window);
    retireLater_.push_back(std::move(r));
    ended_[&v - voices_.get()].store(v.generation, std::memory_order_release);
}

void Mixer::apply(Command& c) {
    switch (c.kind) {
        case Command::Play: {
            Voice& v = voices_[c.slot];
            if (v.active) retire(v);
            v.active = true;
            v.generation = c.generation;
            v.clip = std::move(c.clip);
            v.stream = std::move(c.stream);
            v.window = std::move(c.window);
            v.window.clear();
            v.windowStart = 0;
            v.streamEnded = false;
            const VoiceStart& s = c.start;
            v.bus = (s.bus >= 0 && s.bus < kBuses && bus_[s.bus].used) ? s.bus : 0;
            v.volume = v.target = std::max(0.0, s.volume);
            v.perSecond = 0;
            v.stopAtEnd = false;
            v.pan = std::clamp(s.pan, -1.0, 1.0);
            v.pitch = std::clamp(s.pitch, 1.0 / 16, 16.0);
            v.loop = s.loop;
            v.loopStart = std::max<int64_t>(0, s.loopStart);
            v.loopEnd = s.loopEnd;
            v.paused = s.paused;
            v.placed = s.placed;
            v.x = s.x;
            v.y = s.y;
            v.z = s.z;
            v.near = std::max(0.0, s.near);
            v.far = std::max(v.near + 1e-9, s.far);
            v.pos = 0;
            v.started = false;
            break;
        }
        case Command::BusMake: {
            Bus& b = bus_[c.slot];
            b = Bus();
            b.used = true;
            b.parent = static_cast<int>(c.a);
            break;
        }
        case Command::BusVolume: {
            Bus& b = bus_[c.slot];
            b.target = c.a;
            if (c.b <= 0) {
                b.volume = b.target;
                b.perSecond = 0;
            } else {
                b.perSecond = std::abs(b.target - b.volume) / c.b;
            }
            break;
        }
        case Command::BusPause:
            bus_[c.slot].paused = c.flag;
            break;
        case Command::BusHeard:
            bus_[c.slot].heardTarget = c.a;
            break;
        case Command::Listener:
            listener_[0] = c.a;
            listener_[1] = c.b;
            listener_[2] = c.c;
            listener_[3] = c.d;
            listener_[4] = c.e;
            listener_[5] = c.f;
            break;
        default: {
            Voice& v = voices_[c.slot];
            if (!v.active || v.generation != c.generation) break;
            switch (c.kind) {
                case Command::Volume:
                    v.target = c.a;
                    v.stopAtEnd = c.flag;
                    if (c.b <= 0) {
                        v.volume = v.target;
                        v.perSecond = 0;
                        if (v.stopAtEnd) retire(v);
                    } else {
                        v.perSecond = std::abs(v.target - v.volume) / c.b;
                    }
                    break;
                case Command::Pan:
                    v.pan = c.a;
                    break;
                case Command::Pitch:
                    v.pitch = c.a;
                    break;
                case Command::Place:
                    v.x = c.a;
                    v.y = c.b;
                    v.z = c.c;
                    break;
                case Command::Range:
                    v.near = c.a;
                    v.far = c.b;
                    break;
                case Command::Pause:
                    v.paused = c.flag;
                    break;
                case Command::Stop:
                    // Out over 5 ms rather than at once, which would click; at once if paused.
                    if (v.paused || !v.started) {
                        retire(v);
                    } else {
                        v.target = 0;
                        v.perSecond = std::max(v.volume, 1e-6) / 0.005;
                        v.stopAtEnd = true;
                    }
                    break;
                default:
                    break;
            }
        }
    }
}

void Mixer::mix(float* out, int frames) {
    const auto began = std::chrono::steady_clock::now();
    {
        std::unique_lock<std::mutex> hold(asking_, std::try_to_lock);
        if (hold.owns_lock()) std::swap(pending_, taken_);
    }
    for (Command& c : taken_) {
        apply(c);
        // What a Play not taken up holds goes to be freed by the program's thread, as all else.
        if (c.clip || c.stream) {
            Retired r;
            r.clip = std::move(c.clip);
            r.stream = std::move(c.stream);
            r.window = std::move(c.window);
            retireLater_.push_back(std::move(r));
        }
    }
    taken_.clear();

    const double rate = rate_.load(std::memory_order_relaxed);
    const double blockSeconds = frames / rate;
    for (int i = 0; i < buses_ && i < kBuses; i++) {
        Bus& b = bus_[i];
        if (!b.used) continue;
        const double start = b.volume;
        if (b.volume != b.target) {
            const double step = b.perSecond * blockSeconds;
            if (std::abs(b.target - b.volume) <= step || b.perSecond <= 0)
                b.volume = b.target;
            else
                b.volume += b.target > b.volume ? step : -step;
        }
        // The listener's own level, reached in some 50 ms rather than at once, which would click.
        const double heardStart = b.heard;
        if (b.heard != b.heardTarget) {
            const double step = 20 * blockSeconds;
            if (std::abs(b.heardTarget - b.heard) <= step)
                b.heard = b.heardTarget;
            else
                b.heard += b.heardTarget > b.heard ? step : -step;
        }
        b.gainStart = start * heardStart;
        b.gainEnd = b.volume * b.heard;
        b.pausedAll = b.paused;
        if (i > 0) {
            const Bus& p = bus_[i == kSandboxBus ? 0 : b.parent];
            b.gainStart *= p.gainStart;
            b.gainEnd *= p.gainEnd;
            b.pausedAll = b.pausedAll || p.pausedAll;
        }
    }

    std::memset(out, 0, sizeof(float) * 2 * static_cast<size_t>(frames));
    int playing = 0;
    for (int i = 0; i < kVoices; i++) {
        Voice& v = voices_[i];
        if (!v.active) continue;
        if (!v.paused && !bus_[v.bus].pausedAll) {
            const double clipRate = v.clip->rate;  // (a voice that ends lets go of its clip)
            mixVoice(v, out, frames, nullptr);
            at_[i].store(v.pos / clipRate, std::memory_order_relaxed);
            if (!v.active) continue;  // ended in this block
        }
        playing++;
    }
    for (int i = 0; i < 2 * frames; i++) out[i] = std::clamp(out[i], -1.0f, 1.0f);

    if (!retireLater_.empty()) {
        std::unique_lock<std::mutex> hold(retiring_, std::try_to_lock);
        if (hold.owns_lock()) {
            for (Retired& r : retireLater_) retired_.push_back(std::move(r));
            retireLater_.clear();
        }
    }

    const double micros = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - began).count();
    std::unique_lock<std::mutex> hold(statsLock_, std::try_to_lock);
    if (hold.owns_lock()) {
        stats_.lastMicros = micros;
        stats_.peakMicros = std::max(stats_.peakMicros * 0.999, micros);
        stats_.averageMicros = stats_.averageMicros == 0 ? micros : stats_.averageMicros * 0.98 + micros * 0.02;
        stats_.blockMicros = blockSeconds * 1e6;
        stats_.voices = playing;
    }
}

void Mixer::mixVoice(Voice& v, float* out, int frames, const float*) {
    const Clip& clip = *v.clip;
    const double rate = rate_.load(std::memory_order_relaxed);
    const double blockSeconds = frames / rate;

    // The volume's fade over this block.
    const double volumeStart = v.volume;
    bool reached = false;
    if (v.volume != v.target || v.stopAtEnd) {
        const double step = v.perSecond * blockSeconds;
        if (std::abs(v.target - v.volume) <= step || v.perSecond <= 0) {
            v.volume = v.target;
            reached = true;
        } else {
            v.volume += v.target > v.volume ? step : -step;
        }
    }
    // Where it is heard from.
    double heard = 1, pan = v.pan;
    if (v.placed) {
        const double dx = v.x - listener_[0], dy = v.y - listener_[1], dz = v.z - listener_[2];
        const double d = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (d >= v.far) {
            heard = 0;
        } else if (d > v.near) {
            const double t = (v.far - d) / (v.far - v.near);
            heard = t * t;
        }
        if (d > 1e-9) {
            const double side = (dx * listener_[3] + dy * listener_[4] + dz * listener_[5]) / d;
            pan += side * (v.near > 0 ? std::min(1.0, d / v.near) : 1.0);
        }
    }
    double left, right;
    balance(pan, left, right);
    const Bus& bus = bus_[v.bus];
    const float endLeft = static_cast<float>(v.volume * bus.gainEnd * heard * left);
    const float endRight = static_cast<float>(v.volume * bus.gainEnd * heard * right);
    float gl = v.started ? v.lastLeft : static_cast<float>(volumeStart * bus.gainStart * heard * left);
    float gr = v.started ? v.lastRight : static_cast<float>(volumeStart * bus.gainStart * heard * right);
    const float dl = (endLeft - gl) / static_cast<float>(frames);
    const float dr = (endRight - gr) / static_cast<float>(frames);
    const bool silent = gl == 0 && gr == 0 && endLeft == 0 && endRight == 0;

    const double step = clip.rate / rate * v.pitch;
    int done = 0;
    bool ended = false;
    while (done < frames) {
        // The frames there are: a decoded clip's all; a stream's as far as decoded, decoding more
        // as this block needs them.
        const float* data;
        int64_t first, available;
        if (v.stream) {
            const int64_t need = static_cast<int64_t>(v.pos + step * (frames - done)) + 2;
            // Frames behind the position are let go of.
            const int64_t behind = static_cast<int64_t>(v.pos) - 1 - v.windowStart;
            if (behind > 8192) {
                v.window.erase(v.window.begin(), v.window.begin() + behind * clip.channels);
                v.windowStart += behind;
            }
            while (!v.streamEnded && v.windowStart + static_cast<int64_t>(v.window.size()) / clip.channels < need) {
                if (v.stream->next(v.window) <= 0) v.streamEnded = true;
            }
            data = v.window.data();
            first = v.windowStart;
            available = v.windowStart + static_cast<int64_t>(v.window.size()) / clip.channels;
        } else {
            data = clip.samples.data();
            first = 0;
            available = clip.frames;
        }
        int64_t end = available;
        if (v.loop && v.loopEnd > 0) end = std::min(end, v.loopEnd);
        if (v.pos >= static_cast<double>(end) || v.pos < static_cast<double>(first)) {
            const bool atEnd = !v.stream || v.streamEnded || (v.loop && v.loopEnd > 0 && v.pos >= static_cast<double>(v.loopEnd));
            if (!atEnd && v.pos >= static_cast<double>(first)) break;  // (a stream that could not decode further this block)
            if (v.loop && end > v.loopStart) {
                const double over = v.pos - static_cast<double>(end);
                v.pos = static_cast<double>(v.loopStart) + std::max(0.0, over);
                if (v.stream) {
                    v.window.clear();
                    v.stream->seek(v.loopStart, v.window);
                    v.windowStart = v.loopStart;
                    v.streamEnded = false;
                }
                continue;
            }
            ended = true;
            break;
        }
        int count = static_cast<int>(std::ceil((static_cast<double>(end) - v.pos) / step));
        count = std::clamp(count, 1, frames - done);
        if (silent) {
            v.pos += step * count;
        } else {
            float* o = out + 2 * done;
            const bool between = !(step == 1.0 && v.pos == std::floor(v.pos));
            const int64_t last = end - 1;
            if (clip.channels == 1)
                v.pos = between ? render<1, true>(data, first, last, v.pos, step, count, o, gl, gr, dl, dr)
                                : render<1, false>(data, first, last, v.pos, step, count, o, gl, gr, dl, dr);
            else
                v.pos = between ? render<2, true>(data, first, last, v.pos, step, count, o, gl, gr, dl, dr)
                                : render<2, false>(data, first, last, v.pos, step, count, o, gl, gr, dl, dr);
        }
        done += count;
    }
    // Its last frame mixed, it has ended now rather than at the next block.
    if (!ended && !v.loop) {
        const int64_t total = v.stream ? (v.streamEnded ? v.windowStart + static_cast<int64_t>(v.window.size()) / clip.channels : -1) : clip.frames;
        if (total >= 0 && v.pos >= static_cast<double>(total)) ended = true;
    }
    v.lastLeft = endLeft;
    v.lastRight = endRight;
    v.started = true;
    if (ended || (reached && v.stopAtEnd)) retire(v);
}

void setTold(void (*told)(const Told&)) { toldTo = told; }

bool listenerOf(int viewer, double x, double y, double z, double rightX, double rightY, double rightZ) {
    if (toldTo == nullptr) return false;
    const double length = std::sqrt(rightX * rightX + rightY * rightY + rightZ * rightZ);
    Told t;
    t.kind = Told::ListenerOf;
    t.voice = viewer;
    t.a = x;
    t.b = y;
    t.c = z;
    t.d = length > 0 ? rightX / length : 1;
    t.e = length > 0 ? rightY / length : 0;
    t.f = length > 0 ? rightZ / length : 0;
    toldTo(t);
    return true;
}

bool busHeardOf(int viewer, int bus, double level) {
    if (toldTo == nullptr) return false;
    Told t;
    t.kind = Told::BusHeardOf;
    t.voice = viewer;
    t.bus = bus;
    t.a = std::max(0.0, level);
    toldTo(t);
    return true;
}

}  // namespace frostfang::sound
