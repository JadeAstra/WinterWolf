// Frostfang's sound (plans/jadegate-plan.html, part E6): sounds played and mixed, on a thread of
// their own, into what the sound card plays (device.cpp). In ff.exe alone, in a part of its own
// (.wwa, src/section_ffsound.h) that a game playing no sound is built without.
//
// A Clip is samples to play: decoded (floats, one or two channels, any rate), or Ogg Vorbis read as
// it plays (vorbis.h), for music. A voice is a clip playing: its volume, balance, pitch, whether it
// loops, which bus it goes through, and, for a sound placed in the world, where it is. Buses are
// groups of voices with a volume of their own (music, effects), inside one another, the master bus
// holding all. The listener is where the world is heard from.
//
// The program's thread asks (play, set, stop); the mixing thread takes what was asked at the start
// of each block it mixes, so nothing the program does waits on the sound card, and the mixing
// thread never waits on the program: it takes the lock only if it is free, else next block. What
// the mixing thread lets go of (a clip no longer played, a stream's decoder) is freed by the
// program's thread (collect()), so that the mixing thread never frees memory.

#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace frostfang::sound {

class VorbisStream;  // vorbis.h

struct Clip {
    int channels = 1;  // 1 or 2
    int rate = 48000;
    int64_t frames = 0;
    std::vector<float> samples;                       // decoded, interleaved; empty for a stream
    std::shared_ptr<const std::vector<uint8_t>> ogg;  // a stream's Ogg Vorbis
    bool streamed() const { return ogg != nullptr; }
};

// How a voice starts.
struct VoiceStart {
    int bus = 0;
    double volume = 1, pan = 0, pitch = 1;
    bool loop = false;
    int64_t loopStart = 0, loopEnd = -1;  // frames of the clip; -1, its end
    bool paused = false;
    bool placed = false;  // in the world: heard from the listener
    double x = 0, y = 0, z = 0, near = 1, far = 100;
};

// What the mixing thread measures, for Audio.load.
struct MixStats {
    double lastMicros = 0, peakMicros = 0, averageMicros = 0, blockMicros = 0;
    int voices = 0;
};

class Mixer {
public:
    static constexpr int kVoices = 256;
    static constexpr int kBuses = 32;

    explicit Mixer(int rate);
    ~Mixer();

    // ---- The program's side ----
    // The voice's number, or -1 when all kVoices are playing (the sound is then not played).
    int64_t play(std::shared_ptr<const Clip> clip, const VoiceStart& start, std::unique_ptr<VorbisStream> stream);
    // The bus a sandbox's voices go to, which is never heard.
    static constexpr int kSandboxBus = 1;
    // Volume to `volume` over `seconds` (0: at once); `stopAtEnd` stops the voice when it gets there.
    void volume(int64_t voice, double volume, double seconds, bool stopAtEnd);
    void pan(int64_t voice, double pan);
    void pitch(int64_t voice, double pitch);
    void place(int64_t voice, double x, double y, double z);
    void range(int64_t voice, double near, double far);
    void pause(int64_t voice, bool paused);
    void stop(int64_t voice);
    // 0: ended (or never played), 1: playing, 2: paused.
    int state(int64_t voice) const;
    // Where in its clip it is, in seconds.
    double seconds(int64_t voice) const;

    // A bus inside `parent`: its number, or -1 when there are kBuses.
    int busMake(int parent);
    void busVolume(int bus, double volume, double seconds);
    // How loud the one listener hears `bus`, over its volume and its parents': a player's own
    // setting (Viewer.listener.volume), reached in some 50 ms.
    void busHeard(int bus, double level);
    void busPause(int bus, bool paused);

    // Where the world is heard from, and which way is to its right (a unit vector).
    void listener(double x, double y, double z, double rightX, double rightY, double rightZ);

    // Frees what the mixing thread has let go of.
    void collect();

    MixStats stats() const;
    int rate() const { return rate_.load(std::memory_order_relaxed); }

    // ---- The mixing thread's side ----
    // `frames` frames of two channels, interleaved, at the mixer's rate, into `out`.
    void mix(float* out, int frames);
    // The sound card's rate changed (another device): from the mixing thread, between blocks.
    void setRate(int rate) { rate_.store(rate, std::memory_order_relaxed); }

private:
    struct Command;
    struct Voice;
    struct Bus;

    void send(Command&& c);
    void apply(Command& c);
    void mixVoice(Voice& v, float* out, int frames, const float busGain[]);
    int slotOf(int64_t voice) const;

    std::atomic<int> rate_;

    // Asked by the program, taken by the mixing thread.
    std::mutex asking_;
    std::vector<Command> pending_;
    std::vector<Command> taken_;  // the mixing thread's

    // The program's side of each voice: its generation, and whether it was paused.
    uint32_t generation_[kVoices] = {};
    bool paused_[kVoices] = {};
    // Set by the mixing thread: the generation that ended in each place, and where each is.
    std::atomic<uint32_t> ended_[kVoices];
    std::atomic<double> at_[kVoices];
    int buses_ = 1;

    // The mixing thread's.
    std::unique_ptr<Voice[]> voices_;
    std::unique_ptr<Bus[]> bus_;
    double listener_[6] = {0, 0, 0, 1, 0, 0};
    std::vector<float> scratch_;

    // Let go of by the mixing thread, freed by the program's.
    struct Retired;
    std::mutex retiring_;
    std::vector<Retired> retired_;
    std::vector<Retired> retireLater_;  // the mixing thread's, until it has the lock
    void retire(Voice& v);

    mutable std::mutex statsLock_;
    MixStats stats_;
};

// The one mixer, made with the sound card opened (device.cpp): `offline` mixes only when asked
// (render), for tests; `silent` plays to no card (a sandbox, or none there) at the card's pace.
Mixer& mixer();
// Opens the sound card if it is not open, and starts mixing.
void start();
// No card: mixed only by render() (tests). Only before anything has been played.
bool offline();
// `frames` frames mixed now, when offline.
void render(float* out, int frames);
struct DeviceInfo {
    std::string mode;  // "device", "silent", "offline", or "" (not started)
    std::string name;
    int rate = 0, blockFrames = 0;
};
DeviceInfo deviceInfo();
// A sandbox hears nothing (it plays to no card); set before start().
void setSilent(bool silent);
// Served to browsers (plans/browser-plan.html, part W1; src/frostfang/serve): no card, the blocks of
// 10 ms mixed at their time and given to `sink`; set before start().
void setRemote(void (*sink)(const float* samples, int frames));

// What the program asks of the mixer, told as it is asked, on the program's thread: served, the
// pages play the sound themselves from it (src/frostfang/serve/remote.cpp). `voice` is the voice's
// number; `bus` the bus, for the bus kinds; a to f and flag as the call that asked gave them, made
// right (a volume not below 0, a listener's right a unit vector); `start` and `clip` for Play.
struct Told {
    // ListenerOf: where one viewer hears from (`voice` its number), and BusHeardOf how loud it hears
    // a bus (`a`), told only, never mixed. The kinds before them are the mixer's own, in its order.
    enum Kind { Play, Volume, Pan, Pitch, Place, Range, Pause, Stop, BusMake, BusVolume, BusPause, Listener, BusHeard, ListenerOf, BusHeardOf };
    Kind kind = Play;
    int64_t voice = -1;
    int bus = 0;
    double a = 0, b = 0, c = 0, d = 0, e = 0, f = 0;
    bool flag = false;
    const VoiceStart* start = nullptr;
    const std::shared_ptr<const Clip>* clip = nullptr;
};
void setTold(void (*told)(const Told&));
// Where one viewer of a game served to browsers hears from (its page alone), told as ListenerOf; the
// right made a unit vector. False where nothing is told (not served): the mixer's one listener then.
bool listenerOf(int viewer, double x, double y, double z, double rightX, double rightY, double rightZ);
// How loud one viewer of a game served to browsers hears `bus` (its page alone), told as
// BusHeardOf. False where nothing is told (not served): Mixer::busHeard then.
bool busHeardOf(int viewer, int bus, double level);

}  // namespace frostfang::sound
