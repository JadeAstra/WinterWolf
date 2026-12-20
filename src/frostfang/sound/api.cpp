// Frostfang's sound as its library sees it (lib/Frostfang/Sound): the built-in __ffsound. In
// ff.exe alone, in a part of its own (.wwa): a program ff builds that plays no sound names none of
// it, and is built without this file's code (jadegate-plan.html, part E6).

#include <cmath>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "../../builtins.h"
#include "../../vm.h"
#include "mixer.h"
#include "vorbis.h"

#include "../../section_ffsound.h"  // last: this file's own code goes in its section (D161)

namespace ww {

namespace {

using frostfang::sound::Clip;
using frostfang::sound::Mixer;
using frostfang::sound::VorbisStream;

// The clips the program holds, by number; voices playing one hold it too. Let go of by the
// collector, on whichever thread it collects on.
struct Clips {
    std::mutex lock;
    std::map<int64_t, std::shared_ptr<const Clip>> held;
    int64_t next = 1;
};
Clips& clips() {
    static Clips* made = new Clips();  // never destroyed (see device.cpp)
    return *made;
}
void releaseClip(int64_t id) {
    std::shared_ptr<const Clip> going;
    std::lock_guard<std::mutex> hold(clips().lock);
    auto found = clips().held.find(id);
    if (found == clips().held.end()) return;
    going = std::move(found->second);
    clips().held.erase(found);
}
Value clipValue(VM& vm, std::shared_ptr<const Clip> clip) {
    int64_t id;
    {
        std::lock_guard<std::mutex> hold(clips().lock);
        id = clips().next++;
        clips().held[id] = std::move(clip);
    }
    return Value::object(vm.alloc<ObjResource>("sound", id, &releaseClip));
}
std::shared_ptr<const Clip> clipOf(VM& vm, Value v) {
    if (!v.isObjType(ObjType::Resource)) throw vm.runtimeError(Thrown::ClassCastException, "expected a sound");
    std::lock_guard<std::mutex> hold(clips().lock);
    auto found = clips().held.find(static_cast<const ObjResource*>(v.as.obj)->id);
    if (found == clips().held.end()) throw vm.runtimeError(Thrown::IllegalStateException, "the sound has been let go of");
    return found->second;
}

const std::vector<uint8_t>& bytesOf(VM& vm, Value v) {
    if (!v.isObjType(ObjType::Bytes)) throw vm.runtimeError(Thrown::ClassCastException, "expected Bytes");
    return asBytes(v)->data;
}

bool flagOf(VM& vm, Value v, const char* what) {
    if (!v.isBool()) throw vm.runtimeError(Thrown::ClassCastException, std::string(what) + ": expected a bool");
    return v.truthy();
}

Value numbers(VM& vm, const float* p, size_t count) {
    ObjList* list = newList(vm);
    TempRoot keep(vm, Value::object(list));
    list->values().reserve(count);
    for (size_t i = 0; i < count; i++) list->values().push_back(Value::number(p[i]));
    return Value::object(list);
}

// A sandbox's voices go to a bus never heard: the card is beyond a sandbox's reach.
int busFor(VM& vm, int64_t bus) { return vm.currentHost().isSandbox() ? Mixer::kSandboxBus : static_cast<int>(bus); }

Mixer& started() {
    frostfang::sound::start();
    return frostfang::sound::mixer();
}

}  // namespace

void registerFrostfangSound(VM& vm) {
    ObjClass* lib = vm.alloc<ObjClass>(vm.intern("ffsound"));
    auto def = [&](const char* name, int minArgs, int maxArgs, NativeFn fn) {
        lib->statics.set(vm.intern(name), Value::object(vm.alloc<ObjNative>(std::string("ffsound.") + name, minArgs, maxArgs, fn)));
    };

    // ---- Sounds ----
    // fromPcm(bytes, offset, length, encoding, bits, channels, rate): a WAV file's samples (its
    // header read by lib/Frostfang/Sound), as floats: encoding 1 integers (8 bits unsigned, 16, 24
    // or 32 signed), 3 floats (32 or 64 bits). [sound, frames].
    def("fromPcm", 7, 7, [](VM& vm, int, Value* args) -> Value {
        const std::vector<uint8_t>& data = bytesOf(vm, args[0]);
        const int64_t offset = vm.toInt(args[1], "offset"), length = vm.toInt(args[2], "length");
        const int64_t encoding = vm.toInt(args[3], "encoding"), bits = vm.toInt(args[4], "bits");
        const int64_t channels = vm.toInt(args[5], "channels"), rate = vm.toInt(args[6], "rate");
        if (offset < 0 || length < 0 || static_cast<uint64_t>(offset + length) > data.size())
            throw vm.runtimeError(Thrown::IllegalArgumentException, "the samples run past the file's end (it was cut short)");
        if (channels < 1 || channels > 2) throw vm.runtimeError(Thrown::IllegalArgumentException, "a sound of " + std::to_string(channels) + " channels: Frostfang plays one or two");
        if (rate < 1000 || rate > 384000) throw vm.runtimeError(Thrown::IllegalArgumentException, "a sound at " + std::to_string(rate) + " samples a second");
        const bool ints = encoding == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32);
        const bool floats = encoding == 3 && (bits == 32 || bits == 64);
        if (!ints && !floats) throw vm.runtimeError(Thrown::IllegalArgumentException, "WAV samples of " + std::to_string(bits) + " bits, encoding " + std::to_string(encoding) + ", which are not read (8, 16, 24 or 32 bits whole, 32 or 64 floating)");
        const size_t width = static_cast<size_t>(bits / 8);
        const size_t count = static_cast<size_t>(length) / width / static_cast<size_t>(channels) * static_cast<size_t>(channels);
        auto clip = std::make_shared<Clip>();
        clip->channels = static_cast<int>(channels);
        clip->rate = static_cast<int>(rate);
        clip->samples.resize(count);
        const uint8_t* p = data.data() + offset;
        for (size_t i = 0; i < count; i++, p += width) {
            float v;
            if (floats && bits == 32) {
                std::memcpy(&v, p, 4);
            } else if (floats) {
                double d;
                std::memcpy(&d, p, 8);
                v = static_cast<float>(d);
            } else if (bits == 8) {
                v = (static_cast<int>(p[0]) - 128) / 128.0f;
            } else if (bits == 16) {
                v = static_cast<int16_t>(p[0] | p[1] << 8) / 32768.0f;
            } else if (bits == 24) {
                const int32_t s = static_cast<int32_t>(static_cast<uint32_t>(p[0]) << 8 | static_cast<uint32_t>(p[1]) << 16 | static_cast<uint32_t>(p[2]) << 24) >> 8;
                v = s / 8388608.0f;
            } else {
                int32_t s;
                std::memcpy(&s, p, 4);
                v = static_cast<float>(s / 2147483648.0);
            }
            clip->samples[i] = v;
        }
        clip->frames = static_cast<int64_t>(count) / channels;
        const int64_t frames = clip->frames;
        ObjList* out = newList(vm);
        TempRoot keep(vm, Value::object(out));
        out->values().push_back(clipValue(vm, std::move(clip)));
        out->values().push_back(Value::integer(frames));
        return Value::object(out);
    });
    // fromOgg(bytes, stream): Ogg Vorbis, decoded now, or as it plays where `stream` (music).
    // [sound, channels, rate, frames, streamed, loopStart, loopEnd].
    def("fromOgg", 2, 2, [](VM& vm, int, Value* args) -> Value {
        auto bytes = std::make_shared<const std::vector<uint8_t>>(bytesOf(vm, args[0]));
        const bool stream = flagOf(vm, args[1], "stream");
        auto clip = std::make_shared<Clip>();
        std::string error;
        int64_t loopStart = -1, loopEnd = -1;
        if (stream) {
            VorbisStream v;
            if (!v.open(bytes, error)) throw vm.runtimeError(Thrown::IllegalArgumentException, error);
            clip->channels = v.channels();
            clip->rate = v.rate();
            clip->frames = v.frames();
            clip->ogg = bytes;
            loopStart = v.loopStart();
            loopEnd = v.loopEnd();
        } else {
            int channels = 0, rate = 0;
            if (!VorbisStream::decodeAll(bytes, channels, rate, clip->samples, loopStart, loopEnd, error))
                throw vm.runtimeError(Thrown::IllegalArgumentException, error);
            clip->channels = channels;
            clip->rate = rate;
            clip->frames = static_cast<int64_t>(clip->samples.size()) / channels;
        }
        const int channels = clip->channels, rate = clip->rate;
        const int64_t frames = clip->frames;
        ObjList* out = newList(vm);
        TempRoot keep(vm, Value::object(out));
        out->values().push_back(clipValue(vm, std::move(clip)));
        out->values().push_back(Value::integer(channels));
        out->values().push_back(Value::integer(rate));
        out->values().push_back(Value::integer(frames));
        out->values().push_back(Value::boolean(stream));
        out->values().push_back(Value::integer(loopStart));
        out->values().push_back(Value::integer(loopEnd));
        return Value::object(out);
    });
    // fromSamples(samples, channels, rate): numbers from -1 to 1, interleaved. The sound.
    def("fromSamples", 3, 3, [](VM& vm, int, Value* args) -> Value {
        if (!args[0].isObjType(ObjType::List)) throw vm.runtimeError(Thrown::ClassCastException, "samples are a List<float>");
        const ObjList* list = asList(args[0]);
        const int64_t channels = vm.toInt(args[1], "channels"), rate = vm.toInt(args[2], "rate");
        if (channels < 1 || channels > 2) throw vm.runtimeError(Thrown::IllegalArgumentException, "a sound of " + std::to_string(channels) + " channels: Frostfang plays one or two");
        if (rate < 1000 || rate > 384000) throw vm.runtimeError(Thrown::IllegalArgumentException, "a sound at " + std::to_string(rate) + " samples a second");
        auto clip = std::make_shared<Clip>();
        clip->channels = static_cast<int>(channels);
        clip->rate = static_cast<int>(rate);
        const size_t count = list->size() / static_cast<size_t>(channels) * static_cast<size_t>(channels);
        clip->samples.resize(count);
        if (list->store() == ListStore::Floats) {
            const auto* d = reinterpret_cast<const double*>(list->pack->block.data());
            for (size_t i = 0; i < count; i++) clip->samples[i] = static_cast<float>(d[i]);
        } else if (!list->packed()) {
            for (size_t i = 0; i < count; i++) clip->samples[i] = static_cast<float>(vm.toNumber(list->values()[i], "sample"));
        } else {
            throw vm.runtimeError(Thrown::ClassCastException, "samples are a List<float>");
        }
        clip->frames = static_cast<int64_t>(count) / channels;
        return clipValue(vm, std::move(clip));
    });
    // samples(sound): its samples, interleaved (a stream's decoded for this).
    def("samples", 1, 1, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<const Clip> clip = clipOf(vm, args[0]);
        if (!clip->streamed()) return numbers(vm, clip->samples.data(), clip->samples.size());
        std::vector<float> all;
        int channels = 0, rate = 0;
        int64_t loopStart, loopEnd;
        std::string error;
        if (!VorbisStream::decodeAll(clip->ogg, channels, rate, all, loopStart, loopEnd, error)) throw vm.runtimeError(Thrown::IllegalArgumentException, error);
        return numbers(vm, all.data(), all.size());
    });

    // ---- Voices ----
    // play(sound, bus, volume, pan, pitch, loop, loopStart, loopEnd, paused, placed, x, y, z,
    // near, far): the voice's number, or -1 where all 256 are playing.
    def("play", 15, 15, [](VM& vm, int, Value* args) -> Value {
        std::shared_ptr<const Clip> clip = clipOf(vm, args[0]);
        frostfang::sound::VoiceStart s;
        s.bus = busFor(vm, vm.toInt(args[1], "bus"));
        s.volume = vm.toNumber(args[2], "volume");
        s.pan = vm.toNumber(args[3], "pan");
        s.pitch = vm.toNumber(args[4], "pitch");
        s.loop = flagOf(vm, args[5], "loop");
        s.loopStart = vm.toInt(args[6], "loopStart");
        s.loopEnd = vm.toInt(args[7], "loopEnd");
        s.paused = flagOf(vm, args[8], "paused");
        s.placed = flagOf(vm, args[9], "placed");
        s.x = vm.toNumber(args[10], "x");
        s.y = vm.toNumber(args[11], "y");
        s.z = vm.toNumber(args[12], "z");
        s.near = vm.toNumber(args[13], "near");
        s.far = vm.toNumber(args[14], "far");
        std::unique_ptr<VorbisStream> stream;
        if (clip->streamed()) {
            stream = std::make_unique<VorbisStream>();
            std::string error;
            if (!stream->open(clip->ogg, error)) throw vm.runtimeError(Thrown::IllegalArgumentException, error);
            if (s.loopStart > 0 && !s.loop) s.loopStart = 0;
        }
        return Value::integer(started().play(std::move(clip), s, std::move(stream)));
    });
    // volume(voice, volume, seconds, stopAtEnd): to `volume` over `seconds`.
    def("volume", 4, 4, [](VM& vm, int, Value* args) -> Value {
        started().volume(vm.toInt(args[0], "voice"), vm.toNumber(args[1], "volume"), vm.toNumber(args[2], "seconds"), flagOf(vm, args[3], "stopAtEnd"));
        return Value::null();
    });
    def("pan", 2, 2, [](VM& vm, int, Value* args) -> Value {
        started().pan(vm.toInt(args[0], "voice"), vm.toNumber(args[1], "pan"));
        return Value::null();
    });
    def("pitch", 2, 2, [](VM& vm, int, Value* args) -> Value {
        started().pitch(vm.toInt(args[0], "voice"), vm.toNumber(args[1], "pitch"));
        return Value::null();
    });
    def("place", 4, 4, [](VM& vm, int, Value* args) -> Value {
        started().place(vm.toInt(args[0], "voice"), vm.toNumber(args[1], "x"), vm.toNumber(args[2], "y"), vm.toNumber(args[3], "z"));
        return Value::null();
    });
    def("range", 3, 3, [](VM& vm, int, Value* args) -> Value {
        started().range(vm.toInt(args[0], "voice"), vm.toNumber(args[1], "near"), vm.toNumber(args[2], "far"));
        return Value::null();
    });
    def("pause", 2, 2, [](VM& vm, int, Value* args) -> Value {
        started().pause(vm.toInt(args[0], "voice"), flagOf(vm, args[1], "paused"));
        return Value::null();
    });
    def("stop", 1, 1, [](VM& vm, int, Value* args) -> Value {
        started().stop(vm.toInt(args[0], "voice"));
        return Value::null();
    });
    // state(voice): 0 ended, 1 playing, 2 paused.
    def("state", 1, 1, [](VM& vm, int, Value* args) -> Value {
        Mixer& m = frostfang::sound::mixer();
        m.collect();
        return Value::integer(m.state(vm.toInt(args[0], "voice")));
    });
    def("seconds", 1, 1, [](VM& vm, int, Value* args) -> Value { return Value::number(frostfang::sound::mixer().seconds(vm.toInt(args[0], "voice"))); });

    // ---- Buses and the listener ----
    def("busMake", 1, 1, [](VM& vm, int, Value* args) -> Value { return Value::integer(frostfang::sound::mixer().busMake(static_cast<int>(vm.toInt(args[0], "parent")))); });
    def("busVolume", 3, 3, [](VM& vm, int, Value* args) -> Value {
        frostfang::sound::mixer().busVolume(static_cast<int>(vm.toInt(args[0], "bus")), vm.toNumber(args[1], "volume"), vm.toNumber(args[2], "seconds"));
        return Value::null();
    });
    def("busPause", 2, 2, [](VM& vm, int, Value* args) -> Value {
        frostfang::sound::mixer().busPause(static_cast<int>(vm.toInt(args[0], "bus")), flagOf(vm, args[1], "paused"));
        return Value::null();
    });
    def("listener", 6, 6, [](VM& vm, int, Value* args) -> Value {
        double v[6];
        for (int i = 0; i < 6; i++) v[i] = vm.toNumber(args[i], "listener");
        frostfang::sound::mixer().listener(v[0], v[1], v[2], v[3], v[4], v[5]);
        return Value::null();
    });

    // listenerOf(viewer, x, y, z, rightX, rightY, rightZ): where that viewer of a served game hears
    // from; false where not served (Viewer.listener then places the one listener).
    def("listenerOf", 7, 7, [](VM& vm, int, Value* args) -> Value {
        double v[6];
        for (int i = 0; i < 6; i++) v[i] = vm.toNumber(args[i + 1], "listenerOf");
        return Value::boolean(frostfang::sound::listenerOf(static_cast<int>(vm.toInt(args[0], "viewer")), v[0], v[1], v[2], v[3], v[4], v[5]));
    });

    // busHeard(bus, level): how loud the one listener hears the bus (a game not served);
    // busHeardOf(viewer, bus, level): that viewer of a served game, false where not served.
    def("busHeard", 2, 2, [](VM& vm, int, Value* args) -> Value {
        frostfang::sound::mixer().busHeard(static_cast<int>(vm.toInt(args[0], "bus")), vm.toNumber(args[1], "level"));
        return Value::null();
    });
    def("busHeardOf", 3, 3, [](VM& vm, int, Value* args) -> Value {
        return Value::boolean(frostfang::sound::busHeardOf(static_cast<int>(vm.toInt(args[0], "viewer")), static_cast<int>(vm.toInt(args[1], "bus")),
                                                           vm.toNumber(args[2], "level")));
    });

    // ---- The sound card ----
    def("start", 0, 0, [](VM&, int, Value*) -> Value {
        frostfang::sound::start();
        return Value::null();
    });
    // offline(): mixed only by render(), no card; whether it is so (not if sound has played).
    def("offline", 0, 0, [](VM&, int, Value*) -> Value { return Value::boolean(frostfang::sound::offline()); });
    // render(frames): that many frames mixed now, two channels interleaved (offline only).
    def("render", 1, 1, [](VM& vm, int, Value* args) -> Value {
        if (frostfang::sound::deviceInfo().mode != "offline") throw vm.runtimeError(Thrown::IllegalStateException, "sound is mixed by render() only after Audio.offline(), before any has played");
        const int64_t frames = vm.toInt(args[0], "frames");
        if (frames < 0 || frames > 48000 * 600) throw vm.runtimeError(Thrown::IllegalArgumentException, "render takes 0 to ten minutes of frames");
        std::vector<float> out(static_cast<size_t>(frames) * 2);
        // In blocks of 480 frames (10 ms), as a card takes them.
        for (int64_t at = 0; at < frames; at += 480) frostfang::sound::render(out.data() + at * 2, static_cast<int>(std::min<int64_t>(480, frames - at)));
        frostfang::sound::mixer().collect();
        return numbers(vm, out.data(), out.size());
    });
    // info(): [mode, card, rate, block frames, voices, average and peak microseconds a block
    // takes to mix, a block's microseconds].
    def("info", 0, 0, [](VM& vm, int, Value*) -> Value {
        const frostfang::sound::DeviceInfo d = frostfang::sound::deviceInfo();
        const frostfang::sound::MixStats s = frostfang::sound::mixer().stats();
        ObjList* out = newList(vm);
        TempRoot keep(vm, Value::object(out));
        out->values().push_back(vm.str(d.mode));
        out->values().push_back(vm.str(d.name));
        out->values().push_back(Value::integer(d.rate));
        out->values().push_back(Value::integer(d.blockFrames));
        out->values().push_back(Value::integer(s.voices));
        out->values().push_back(Value::number(s.averageMicros));
        out->values().push_back(Value::number(s.peakMicros));
        out->values().push_back(Value::number(s.blockMicros));
        return Value::object(out);
    });

    vm.defineGlobal("__ffsound", Value::object(lib));
    vm.markNotParallel("__ffsound");
}

}  // namespace ww
