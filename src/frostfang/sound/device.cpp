// What Frostfang's mixer plays to (mixer.h): the sound card, through WASAPI on Windows (shared,
// woken by the card) and PulseAudio on Linux (which PipeWire also answers); or no card, mixed at
// the card's pace all the same so that sounds end when they would (a sandbox; a computer without
// one, until one is there). The mixing thread is the card's: it asks the mixer for each block as
// the card wants it. ww is linked with no sound library: PulseAudio's is opened as sound first
// plays, so that ff runs where it is missing.

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "mixer.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <mmreg.h>
#else
#include <dlfcn.h>
#endif

#include "../../section_ffsound.h"  // last: this file's own code goes in its section (D161)

namespace frostfang::sound {

namespace {

// Kept on the heap and never destroyed (a destructor of a part a built program cuts would run at
// its exit: frostfang-plan.html, part F0).
struct Audio {
    std::mutex lock;
    Mixer* mixer = nullptr;
    std::string mode, name;
    int rate = 0, block = 0;
    bool silent = false;
    void (*remote)(const float*, int) = nullptr;  // served to browsers: where the blocks go
    std::thread* thread = nullptr;
    std::atomic<bool> quit{false};
};

Audio& audio() {
    static Audio* made = new Audio();
    return *made;
}

// FF_MUTE=1: the card opened and every block mixed for it as ever, at its pace, then given to it as silence, so that a test of a
// game tests its sound and no one hears it (0.9.50371).
bool muted() {
    static const bool on = [] {
        const char* asked = std::getenv("FF_MUTE");
        return asked != nullptr && *asked != 0 && std::strcmp(asked, "0") != 0;
    }();
    return on;
}

void setInfo(const std::string& mode, const std::string& name, int rate, int block) {
    Audio& a = audio();
    std::lock_guard<std::mutex> hold(a.lock);
    a.mode = mode;
    a.name = name;
    a.rate = rate;
    a.block = block;
}

// Served to browsers: blocks of 10 ms mixed at their time, each given to `sink` for the pages.
void runRemote(void (*sink)(const float*, int)) {
    Audio& a = audio();
    constexpr int kRate = 48000, kBlock = 480;
    setInfo("remote", "the browsers the game is served to", kRate, kBlock);
    mixer().setRate(kRate);
    float buffer[2 * kBlock];
    auto next = std::chrono::steady_clock::now();
    while (!a.quit.load()) {
        mixer().mix(buffer, kBlock);
        sink(buffer, kBlock);
        next += std::chrono::milliseconds(10);
        std::this_thread::sleep_until(next);
    }
}

// No card: blocks of 10 ms mixed at their time, for `seconds` (forever where negative).
void runSilent(const std::string& name, double seconds) {
    Audio& a = audio();
    constexpr int kRate = 48000, kBlock = 480;
    setInfo("silent", name, kRate, kBlock);
    mixer().setRate(kRate);
    float buffer[2 * kBlock];
    auto next = std::chrono::steady_clock::now();
    const auto until = next + std::chrono::duration_cast<std::chrono::steady_clock::duration>(std::chrono::duration<double>(seconds < 0 ? 1e9 : seconds));
    while (!a.quit.load() && std::chrono::steady_clock::now() < until) {
        mixer().mix(buffer, kBlock);
        next += std::chrono::milliseconds(10);
        std::this_thread::sleep_until(next);
    }
}

#ifdef _WIN32

std::string utf8(const wchar_t* w) {
    if (w == nullptr) return "";
    const int bytes = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(bytes > 0 ? bytes - 1 : 0), '\0');
    if (bytes > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), bytes, nullptr, nullptr);
    return s;
}

template <typename T>
void release(T*& p) {
    if (p != nullptr) p->Release();
    p = nullptr;
}

// The default sound card, in shared mode, given two channels of floats at its own rate (Windows
// makes them its own channels: AUTOCONVERTPCM).
struct Wasapi {
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;
    std::wstring id;
    std::string name;
    int rate = 0, period = 0;
    UINT32 bufferFrames = 0;

    bool open(IMMDeviceEnumerator* enumerator, HANDLE event, std::string& why) {
        if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device))) {
            why = "no sound card";
            return false;
        }
        LPWSTR text = nullptr;
        if (SUCCEEDED(device->GetId(&text))) {
            id = text;
            CoTaskMemFree(text);
        }
        IPropertyStore* store = nullptr;
        if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &store))) {
            // PKEY_Device_FriendlyName.
            const PROPERTYKEY friendly = {{0xa45c254e, 0xdf1c, 0x4efd, {0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}}, 14};
            PROPVARIANT v;
            PropVariantInit(&v);
            if (SUCCEEDED(store->GetValue(friendly, &v)) && v.vt == VT_LPWSTR) name = utf8(v.pwszVal);
            PropVariantClear(&v);
            store->Release();
        }
        if (FAILED(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client)))) {
            why = "the sound card could not be opened";
            return false;
        }
        WAVEFORMATEX* mix = nullptr;
        if (FAILED(client->GetMixFormat(&mix))) {
            why = "the sound card gave no format";
            return false;
        }
        rate = static_cast<int>(mix->nSamplesPerSec);
        CoTaskMemFree(mix);
        WAVEFORMATEXTENSIBLE format = {};
        format.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
        format.Format.nChannels = 2;
        format.Format.nSamplesPerSec = static_cast<DWORD>(rate);
        format.Format.wBitsPerSample = 32;
        format.Format.nBlockAlign = 8;
        format.Format.nAvgBytesPerSec = static_cast<DWORD>(rate) * 8;
        format.Format.cbSize = sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX);
        format.Samples.wValidBitsPerSample = 32;
        format.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
        // KSDATAFORMAT_SUBTYPE_IEEE_FLOAT.
        format.SubFormat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
        const DWORD flags = AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        // 20 ms of room: the card takes a block every 10 ms or so, and the mixing thread waits on
        // nothing but the card.
        if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 200000, 0, &format.Format, nullptr))) {
            why = "the sound card would not take two channels of floats";
            return false;
        }
        REFERENCE_TIME standard = 0, least = 0;
        client->GetDevicePeriod(&standard, &least);
        period = static_cast<int>(standard * rate / 10000000);
        if (FAILED(client->SetEventHandle(event)) || FAILED(client->GetBufferSize(&bufferFrames)) ||
            FAILED(client->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void**>(&render)))) {
            why = "the sound card could not be played to";
            return false;
        }
        BYTE* data = nullptr;
        if (SUCCEEDED(render->GetBuffer(bufferFrames, &data))) render->ReleaseBuffer(bufferFrames, AUDCLNT_BUFFERFLAGS_SILENT);
        if (FAILED(client->Start())) {
            why = "the sound card would not start";
            return false;
        }
        return true;
    }
    void close() {
        if (client != nullptr) client->Stop();
        release(render);
        release(client);
        release(device);
    }
};

// Whether the default card is another than `id` (the person chose other speakers).
bool defaultChanged(IMMDeviceEnumerator* enumerator, const std::wstring& id) {
    IMMDevice* device = nullptr;
    if (FAILED(enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device))) return !id.empty();
    LPWSTR text = nullptr;
    bool changed = false;
    if (SUCCEEDED(device->GetId(&text))) {
        changed = id != text;
        CoTaskMemFree(text);
    }
    device->Release();
    return changed;
}

void runDevice() {
    Audio& a = audio();
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    // Windows' scheduling for sound (MMCSS), which keeps the thread on time under load.
    if (HMODULE avrt = LoadLibraryW(L"avrt.dll")) {
        using SetTask = HANDLE(WINAPI*)(LPCWSTR, LPDWORD);
        if (auto set = reinterpret_cast<SetTask>(reinterpret_cast<void*>(GetProcAddress(avrt, "AvSetMmThreadCharacteristicsW")))) {
            DWORD index = 0;
            set(L"Pro Audio", &index);
        }
    }
    IMMDeviceEnumerator* enumerator = nullptr;
    CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
    HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    while (!a.quit.load()) {
        Wasapi card;
        std::string why;
        if (enumerator == nullptr || !card.open(enumerator, event, why)) {
            card.close();
            runSilent("none (" + (enumerator == nullptr ? std::string("Windows' sound is not there") : why) + ")", 2.0);  // and again after
            continue;
        }
        setInfo("device", card.name, card.rate, card.period);
        mixer().setRate(card.rate);
        auto checked = std::chrono::steady_clock::now();
        while (!a.quit.load()) {
            WaitForSingleObject(event, 100);
            UINT32 padding = 0;
            if (FAILED(card.client->GetCurrentPadding(&padding))) break;  // gone (unplugged)
            const UINT32 frames = card.bufferFrames - padding;
            if (frames > 0) {
                BYTE* data = nullptr;
                if (FAILED(card.render->GetBuffer(frames, &data))) break;
                mixer().mix(reinterpret_cast<float*>(data), static_cast<int>(frames));
                if (muted()) std::memset(data, 0, sizeof(float) * 2 * frames);
                card.render->ReleaseBuffer(frames, 0);
            }
            const auto now = std::chrono::steady_clock::now();
            if (now - checked > std::chrono::seconds(1)) {
                checked = now;
                if (defaultChanged(enumerator, card.id)) break;  // to the new one
            }
        }
        card.close();
    }
}

#else

// PulseAudio's simple interface, opened as sound first plays.
struct PaSampleSpec {
    int format;
    uint32_t rate;
    uint8_t channels;
};
struct PaBufferAttr {
    uint32_t maxlength, tlength, prebuf, minreq, fragsize;
};
using PaNew = void* (*)(const char*, const char*, int, const char*, const char*, const PaSampleSpec*, const void*, const PaBufferAttr*, int*);
using PaWrite = int (*)(void*, const void*, size_t, int*);
using PaFree = void (*)(void*);
using PaError = const char* (*)(int);

void runDevice() {
    Audio& a = audio();
    void* lib = dlopen("libpulse-simple.so.0", RTLD_NOW | RTLD_LOCAL);
    if (lib == nullptr) {
        runSilent("none (libpulse-simple.so.0, PulseAudio's or PipeWire's, is not installed)", -1);
        return;
    }
    auto open = reinterpret_cast<PaNew>(dlsym(lib, "pa_simple_new"));
    auto write = reinterpret_cast<PaWrite>(dlsym(lib, "pa_simple_write"));
    auto close = reinterpret_cast<PaFree>(dlsym(lib, "pa_simple_free"));
    auto error = reinterpret_cast<PaError>(dlsym(lib, "pa_strerror"));
    if (open == nullptr || write == nullptr || close == nullptr) {
        runSilent("none (libpulse-simple.so.0 lacks what it should have)", -1);
        return;
    }
    constexpr int kRate = 48000, kBlock = 480;
    const PaSampleSpec spec = {5 /* PA_SAMPLE_FLOAT32LE */, kRate, 2};
    // 40 ms the server keeps ahead, asked for 10 ms at a time.
    const PaBufferAttr attr = {0xffffffffu, kBlock * 8 * 4, 0xffffffffu, kBlock * 8, 0xffffffffu};
    float buffer[2 * kBlock];
    while (!a.quit.load()) {
        int code = 0;
        void* stream = open(nullptr, "Frostfang", 1 /* PA_STREAM_PLAYBACK */, nullptr, "game", &spec, nullptr, &attr, &code);
        if (stream == nullptr) {
            runSilent(std::string("none (") + (error != nullptr ? error(code) : "PulseAudio would not play") + ")", 2.0);
            continue;
        }
        setInfo("device", "PulseAudio", kRate, kBlock);
        mixer().setRate(kRate);
        while (!a.quit.load()) {
            mixer().mix(buffer, kBlock);
            if (muted()) std::memset(buffer, 0, sizeof buffer);
            if (write(stream, buffer, sizeof buffer, &code) < 0) break;
        }
        close(stream);
    }
}

#endif

void stopAtExit() {
    Audio& a = audio();
    a.quit.store(true);
    if (a.thread != nullptr && a.thread->joinable()) a.thread->join();
}

}  // namespace

Mixer& mixer() {
    Audio& a = audio();
    std::lock_guard<std::mutex> hold(a.lock);
    if (a.mixer == nullptr) a.mixer = new Mixer(48000);
    return *a.mixer;
}

void start() {
    Audio& a = audio();
    {
        std::lock_guard<std::mutex> hold(a.lock);
        if (!a.mode.empty()) return;
        a.mode = "starting";
        if (a.mixer == nullptr) a.mixer = new Mixer(48000);
    }
    const bool silent = a.silent;
    auto* remote = a.remote;
    a.thread = new std::thread([silent, remote] {
        if (remote != nullptr && !silent)
            runRemote(remote);
        else if (silent)
            runSilent("none (a sandbox hears nothing)", -1);
        else
            runDevice();
    });
    std::atexit(stopAtExit);
}

bool offline() {
    Audio& a = audio();
    std::lock_guard<std::mutex> hold(a.lock);
    if (a.mode.empty()) {
        a.mode = "offline";
        a.name = "none (offline)";
        a.rate = 48000;
        if (a.mixer == nullptr) a.mixer = new Mixer(48000);
    }
    return a.mode == "offline";
}

void render(float* out, int frames) { mixer().mix(out, frames); }

DeviceInfo deviceInfo() {
    Audio& a = audio();
    std::lock_guard<std::mutex> hold(a.lock);
    return DeviceInfo{a.mode, a.name, a.rate, a.block};
}

void setSilent(bool silent) {
    Audio& a = audio();
    std::lock_guard<std::mutex> hold(a.lock);
    a.silent = a.silent || silent;
}

void setRemote(void (*sink)(const float* samples, int frames)) {
    Audio& a = audio();
    std::lock_guard<std::mutex> hold(a.lock);
    a.remote = sink;
}

}  // namespace frostfang::sound
