#include <fpp-pch.h>

#include "ArcadeSound.h"
#include "fpp-json.h"   // not only through the PCH: a NOPCH (distributed) build has no jsoncpp otherwise

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <dirent.h>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <sys/stat.h>
#include <thread>
#include <vector>

#ifndef PLATFORM_OSX
#include <alsa/asoundlib.h>
#endif

// PipeWire when the build has it (the Makefile asks pkg-config); without it
// the games play through ALSA only.
#if !defined(PLATFORM_OSX) && __has_include(<pipewire/pipewire.h>)
#include <pipewire/pipewire.h>
#include <spa/param/audio/format-utils.h>
#define HAS_PIPEWIRE 1
#endif
#include <functional>

#include "log.h"
#include "settings.h"

namespace ArcadeSound {
namespace {

constexpr int RATE = 44100;
constexpr int BLOCK = 441;          // 10 ms
constexpr int MAX_VOICES = 12;

struct Clip {
    std::vector<int16_t> samples;   // mono, RATE
};

struct Voice {
    std::shared_ptr<const Clip> clip;   // null until the loader has read it
    std::string key;                    // game/name
    size_t pos = 0;
    float gain = 1.0f;
    std::string game;
    std::string owner;
};

uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t *p) { return (uint32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24)); }

constexpr int WAVE_FORMAT_PCM = 1;
constexpr int WAVE_FORMAT_EXTENSIBLE = 0xFFFE;

// A 16-bit PCM WAV, mixed down to mono and resampled to RATE if need be.
std::shared_ptr<Clip> loadWav(const std::string &path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        return nullptr;
    }
    // A sound effect, not a song: a file over 16 MB (three minutes) is left out.
    f.seekg(0, std::ios::end);
    const std::streamoff size = f.tellg();
    f.seekg(0);
    if (size < 0 || size > 16 * 1024 * 1024) {
        LogWarn(VB_PLUGIN, "Arcade sound: %s is too big to be a sound effect\n", path.c_str());
        return nullptr;
    }
    std::vector<uint8_t> d((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (d.size() < 12 || memcmp(d.data(), "RIFF", 4) || memcmp(d.data() + 8, "WAVE", 4)) {
        LogWarn(VB_PLUGIN, "Arcade sound: %s is not a WAV file\n", path.c_str());
        return nullptr;
    }
    int channels = 0, rate = 0, bits = 0, format = 0;
    const uint8_t *data = nullptr;
    size_t dataLen = 0;
    // Every length is compared with what is left of the file, never added to
    // an offset first: a chunk length near 4G wraps a 32-bit size_t.
    for (size_t p = 12; d.size() - p >= 8;) {
        const uint32_t len = rd32(&d[p + 4]);
        const uint8_t *body = &d[p + 8];
        const size_t room = d.size() - p - 8;
        if (len > room) {
            // A data chunk whose length was never filled in (0xFFFFFFFF from a
            // writer that streamed it) or that the file was cut short of: take
            // what is there.
            if (!memcmp(&d[p], "data", 4)) {
                data = body;
                dataLen = room;
            }
            break;
        }
        if (!memcmp(&d[p], "fmt ", 4) && len >= 16) {
            format = rd16(body);
            channels = rd16(body + 2);
            rate = (int)rd32(body + 4);
            bits = rd16(body + 14);
            // Many editors and ffmpeg write the extensible header even for
            // plain PCM; its sub-format GUID starts with the format code.
            if (format == WAVE_FORMAT_EXTENSIBLE && len >= 40) {
                format = rd16(body + 24);
            }
        } else if (!memcmp(&d[p], "data", 4)) {
            data = body;
            dataLen = len;
        }
        p += 8 + (size_t)len;   // len <= room, so this stays within the file
        if (len & 1) {
            if (p == d.size()) {
                break;
            }
            ++p;   // chunks are padded to an even length
        }
    }
    if (format != WAVE_FORMAT_PCM || bits != 16 || channels < 1 || channels > 2 || rate < 4000 || rate > 192000 ||
        !data || dataLen < (size_t)(2 * channels)) {
        LogWarn(VB_PLUGIN, "Arcade sound: %s must be 16-bit PCM, mono or stereo, and not empty\n", path.c_str());
        return nullptr;
    }
    const size_t frames = dataLen / (2 * channels);
    std::vector<float> mono(frames);
    for (size_t i = 0; i < frames; ++i) {
        int sum = 0;
        for (int c = 0; c < channels; ++c) {
            sum += (int16_t)rd16(data + (i * channels + c) * 2);
        }
        mono[i] = (float)sum / channels;
    }
    auto clip = std::make_shared<Clip>();
    const size_t outFrames = rate == RATE ? frames : (size_t)((double)frames * RATE / rate);
    clip->samples.resize(outFrames);
    for (size_t i = 0; i < outFrames; ++i) {
        const double src = rate == RATE ? (double)i : (double)i * rate / RATE;
        const size_t a = std::min(frames - 1, (size_t)src);
        const size_t b = std::min(frames - 1, a + 1);
        const float t = (float)(src - a);
        clip->samples[i] = (int16_t)std::lround(mono[a] * (1 - t) + mono[b] * t);
    }
    return clip;
}

// A sound put in plugindata is played instead of the one that came with the
// plugin, so any of them can be replaced without touching the plugin's folder.
std::string soundsDir() { return FPP_DIR_MEDIA("/plugindata/fpp-arcade/sounds"); }
std::string bundledDir() { return FPP_DIR_MEDIA("/plugins/fpp-arcade/sounds"); }
// The player's own file if it is there and loads, else the plugin's.
std::shared_ptr<Clip> loadClip(const std::string &key) {
    const std::string own = soundsDir() + "/" + key + ".wav";
    struct stat st{};
    if (stat(own.c_str(), &st) == 0) {
        if (auto clip = loadWav(own)) {
            return clip;
        }
    }
    return loadWav(bundledDir() + "/" + key + ".wav");
}

// The names (without .wav) of the clips in dir.
void listClips(const std::string &dir, std::vector<std::string> &names) {
    DIR *dp = opendir(dir.c_str());
    if (!dp) {
        return;
    }
    while (struct dirent *e = readdir(dp)) {
        const std::string n = e->d_name;
        if (n.size() > 4 && n.compare(n.size() - 4, 4, ".wav") == 0) {
            names.push_back(n.substr(0, n.size() - 4));
        }
    }
    closedir(dp);
}

bool readBool(const Json::Value &v) {
    return v.isBool() ? v.asBool()
         : v.isNumeric() ? v.asDouble() != 0
         : v.isString() && (v.asString() == "true" || v.asString() == "1");
}

#ifdef HAS_PIPEWIRE
// One PipeWire playback stream, open while there are games to hear. Every
// clip is mixed into it (the mix callback) rather than given a stream of its
// own: a new stream takes hundreds of milliseconds on a slow player before
// its first sample is heard (the node appears, WirePlumber links it, the
// sink wakes), far too late for a bounce. One held open pays that once.
// PipeWire converts it to the graph's rate and mixes it with FPP's media.
class PwOut {
public:
    using Mix = std::function<void(float *, int)>;
    ~PwOut() { close(); }

    // target: a sink's node name, or empty for PipeWire's default.
    bool open(const std::string &target, Mix fn) {
        static std::once_flag once;
        std::call_once(once, []() {
            // fppd's environment has these already; set them for any that hasn't.
            setenv("PIPEWIRE_RUNTIME_DIR", "/run/pipewire-fpp", 0);
            setenv("XDG_RUNTIME_DIR", "/run/pipewire-fpp", 0);
            pw_init(nullptr, nullptr);
        });
        mixFn = std::move(fn);
        broken = false;
        loop = pw_thread_loop_new("fpp-arcade-sfx", nullptr);
        if (!loop || pw_thread_loop_start(loop) < 0) {
            close();
            return false;
        }
        struct pw_properties *props = pw_properties_new(
            PW_KEY_MEDIA_TYPE, "Audio", PW_KEY_MEDIA_CATEGORY, "Playback", PW_KEY_MEDIA_ROLE, "Game",
            PW_KEY_APP_NAME, "FPP Arcade", PW_KEY_NODE_NAME, "fpp_arcade", PW_KEY_NODE_DESCRIPTION,
            "FPP Arcade sound effects", nullptr);
        if (!target.empty()) {
            pw_properties_set(props, PW_KEY_TARGET_OBJECT, target.c_str());
        }
        static const struct pw_stream_events events = []() {
            struct pw_stream_events e = {};
            e.version = PW_VERSION_STREAM_EVENTS;
            e.state_changed = [](void *data, enum pw_stream_state, enum pw_stream_state state, const char *error) {
                // An error, or PipeWire went away (FPP restarts it when its
                // audio settings change): outLoop() opens it again.
                if (state == PW_STREAM_STATE_ERROR || state == PW_STREAM_STATE_UNCONNECTED) {
                    auto *self = (PwOut *)data;
                    if (!self->closing) {
                        LogWarn(VB_PLUGIN, "Arcade sound: the PipeWire stream %s%s%s\n",
                                state == PW_STREAM_STATE_ERROR ? "failed" : "was disconnected", error ? ": " : "",
                                error ? error : "");
                    }
                    self->broken = true;
                }
            };
            e.process = [](void *data) { ((PwOut *)data)->process(); };
            return e;
        }();
        pw_thread_loop_lock(loop);
        // pw_stream_new_simple() owns props, whether or not it makes the stream.
        stream = pw_stream_new_simple(pw_thread_loop_get_loop(loop), "fpp_arcade", props, &events, this);
        bool ok = stream != nullptr;
        if (ok) {
            uint8_t pod[1024];
            struct spa_pod_builder b = SPA_POD_BUILDER_INIT(pod, sizeof(pod));
            struct spa_audio_info_raw info = {};
            info.format = SPA_AUDIO_FORMAT_F32;
            info.channels = 2;
            info.rate = RATE;
            info.position[0] = SPA_AUDIO_CHANNEL_FL;
            info.position[1] = SPA_AUDIO_CHANNEL_FR;
            const struct spa_pod *params[1] = {spa_format_audio_raw_build(&b, SPA_PARAM_EnumFormat, &info)};
            // Not PW_STREAM_FLAG_RT_PROCESS: process() takes the engine's
            // lock to mix, so it runs on this loop's thread, not the graph's.
            ok = pw_stream_connect(stream, PW_DIRECTION_OUTPUT, PW_ID_ANY,
                                   (enum pw_stream_flags)(PW_STREAM_FLAG_AUTOCONNECT | PW_STREAM_FLAG_MAP_BUFFERS),
                                   params, 1) == 0;
        }
        pw_thread_loop_unlock(loop);
        if (!ok) {
            close();
        }
        return ok;
    }

    void close() {
        if (!loop) {
            return;
        }
        closing = true;
        pw_thread_loop_lock(loop);
        if (stream) {
            pw_stream_destroy(stream);
            stream = nullptr;
        }
        pw_thread_loop_unlock(loop);
        pw_thread_loop_stop(loop);
        pw_thread_loop_destroy(loop);
        loop = nullptr;
        closing = false;
        broken = false;
    }

    bool isOpen() const { return loop != nullptr; }
    bool failed() const { return broken; }

private:
    void process() {
        struct pw_buffer *b = pw_stream_dequeue_buffer(stream);
        if (!b) {
            return;
        }
        struct spa_data &d = b->buffer->datas[0];
        if (d.data) {
            constexpr uint32_t stride = sizeof(float) * 2;
            uint32_t frames = d.maxsize / stride;
#if PW_CHECK_VERSION(0, 3, 49)
            if (b->requested) {
                frames = std::min<uint32_t>(frames, (uint32_t)b->requested);
            }
#endif
            mixFn((float *)d.data, (int)frames);
            d.chunk->offset = 0;
            d.chunk->stride = stride;
            d.chunk->size = frames * stride;
        }
        pw_stream_queue_buffer(stream, b);
    }

    struct pw_thread_loop *loop = nullptr;
    struct pw_stream *stream = nullptr;
    Mix mixFn;
    std::atomic<bool> broken{false};
    std::atomic<bool> closing{false};
};
#endif

class Engine {
public:
    ~Engine() { stop(); }

    void configure(const Json::Value &cfg) {
        // The file is anyone's to edit, and jsoncpp throws on a value of the
        // wrong kind: read each as what it is.
        const Json::Value none;
        const bool on = readBool(cfg.isObject() ? cfg["enabled"] : none);
        const Json::Value &dev = cfg.isObject() ? cfg["device"] : none;
        const std::string newDevice = dev.isString() && !dev.asString().empty() ? dev.asString() : "auto";
        const Json::Value &vol = cfg.isObject() ? cfg["volume"] : none;
        float v = 80.0f;
        if (vol.isNumeric()) {
            v = (float)vol.asDouble();
        } else if (vol.isString()) {
            // A settings page saves a number as a string.
            char *end = nullptr;
            const std::string str = vol.asString();
            const float f = strtof(str.c_str(), &end);
            if (end != str.c_str()) {
                v = f;
            }
        }
        const float newVolume = std::clamp(std::isfinite(v) ? v : 80.0f, 0.0f, 100.0f) / 100.0f;

        // Every save of the Arcade Games page lands here. Only a change of
        // card, or turning sound on or off, restarts the mixer: the rest is
        // taken up as it plays.
        const bool restart = on != enabled || newDevice != device || (on && !running);
        if (restart) {
            stop();
        }
        {
            std::lock_guard<std::mutex> l(mu);
            device = newDevice;
            volume = newVolume;
            cache.clear();   // pick up sound files added since
            ++generation;    // and don't let a read already under way put an old one back
            if (restart) {
                voices.clear();
            }
        }
        if (restart && on) {
            enabled = true;
            running = true;
            th = std::thread([this]() { outLoop(); });
            loader = std::thread([this]() { loadLoop(); });
            LogInfo(VB_PLUGIN, "Arcade sound: on, device %s, volume %d%%\n", newDevice.c_str(), (int)(newVolume * 100));
        }
    }

    void preload(const std::string &game) {
        if (!enabled) {
            return;
        }
        {
            std::lock_guard<std::mutex> l(loadMu);
            const std::string job = game + "/";   // a folder: every clip in it
            if (std::find(jobs.begin(), jobs.end(), job) == jobs.end()) {
                jobs.push_back(job);
            }
        }
        loadCv.notify_one();
    }

    void play(const std::string &owner, const std::string &game, const std::string &name, float gain) {
        if (!enabled) {
            return;
        }
        const std::string key = game + "/" + name;
        std::shared_ptr<const Clip> clip;
        bool known;
        {
            std::lock_guard<std::mutex> l(mu);
            auto it = cache.find(key);
            known = it != cache.end();
            if (known) {
                clip = it->second;
                if (!clip) {
                    return;   // no such file
                }
            }
            LogDebug(VB_PLUGIN, "Arcade sound: %s/%s%s\n", game.c_str(), name.c_str(), known ? "" : " (reading it)");
            if (voices.size() >= MAX_VOICES) {
                voices.erase(voices.begin());   // the oldest makes way
            }
            // A clip not read yet waits for the loader (see loadLoop): the
            // caller is drawing a frame and mustn't wait on the disk.
            voices.push_back({clip, key, 0, std::clamp(gain, 0.0f, 4.0f), game, owner});
        }
        outCv.notify_one();   // open the output, if it is closed
        if (!known) {
            {
                std::lock_guard<std::mutex> l(loadMu);
                jobs.push_front(key);
            }
            loadCv.notify_one();
        }
    }

    void hold(bool on) {
        holds += on ? 1 : -1;
        outCv.notify_one();
    }

    int lengthMs(const std::string &game, const std::string &name) {
        if (!enabled) {
            return 0;
        }
        auto clip = clipFor(game + "/" + name);
        return clip ? (int)(clip->samples.size() * 1000 / RATE) : 0;
    }

    void stopAll(const std::string &owner, const std::string &game) {
        std::lock_guard<std::mutex> l(mu);
        voices.erase(std::remove_if(voices.begin(), voices.end(),
                                    [&](const Voice &v) {
                                        return (owner.empty() || v.owner == owner) && (game.empty() || v.game == game);
                                    }),
                     voices.end());
    }

    void stop() {
        enabled = false;
        running = false;
        loadCv.notify_all();
        outCv.notify_all();
        if (th.joinable()) {
            th.join();
        }
        if (loader.joinable()) {
            loader.join();
        }
        std::lock_guard<std::mutex> l(loadMu);
        jobs.clear();
    }

private:
    // The clip for key, read from disk (without holding mu) the first time.
    std::shared_ptr<const Clip> clipFor(const std::string &key) {
        uint64_t gen;
        {
            std::lock_guard<std::mutex> l(mu);
            auto it = cache.find(key);
            if (it != cache.end()) {
                // A folder's preload may have read it after play() queued it.
                startWaiting(key, it->second);
                return it->second;
            }
            gen = generation;
        }
        return store(key, loadClip(key), gen);
    }

    // Keep a clip just read (or that there is no such file, so a game without
    // sounds doesn't look on disk every event), and start the voices waiting
    // on it. What is already kept wins, as does a reload since the read.
    std::shared_ptr<const Clip> store(const std::string &key, std::shared_ptr<const Clip> clip, uint64_t gen) {
        std::lock_guard<std::mutex> l(mu);
        if (gen == generation) {
            clip = cache.emplace(key, clip).first->second;
        }
        startWaiting(key, clip);
        return clip;
    }

    // Call with mu held. Voices of key waiting to be read play clip, or go
    // when there is no such file.
    void startWaiting(const std::string &key, const std::shared_ptr<const Clip> &clip) {
        for (auto &v : voices) {
            if (!v.clip && v.key == key) {
                v.clip = clip;
            }
        }
        voices.erase(std::remove_if(voices.begin(), voices.end(),
                                    [&](const Voice &v) { return !v.clip && v.key == key; }),
                     voices.end());
    }

    // Reads clips from disk: a single clip a game asked to play ("game/name",
    // first in line) or a whole folder ("game/", for preload()).
    void loadLoop() {
        while (running) {
            std::string job;
            {
                std::unique_lock<std::mutex> l(loadMu);
                loadCv.wait(l, [this]() { return !running || !jobs.empty(); });
                if (!running) {
                    return;
                }
                job = jobs.front();
                jobs.pop_front();
            }
            if (job.back() != '/') {
                clipFor(job);
                continue;
            }
            std::vector<std::string> names;
            listClips(soundsDir() + "/" + job, names);
            listClips(bundledDir() + "/" + job, names);
            std::sort(names.begin(), names.end());
            names.erase(std::unique(names.begin(), names.end()), names.end());
            for (const auto &n : names) {
                if (!running) {
                    return;
                }
                clipFor(job + n);
            }
        }
    }

    // Add the next frames of every voice into out (stereo, interleaved
    // float), at the volume, and let the voices that have finished go. Called
    // by whichever thread feeds the output open now: PipeWire's, or outLoop()
    // for an ALSA card (or to let clips run out when there is no output).
    void mix(float *out, int frames) {
        thread_local std::vector<float> acc;
        acc.assign(frames, 0.0f);
        float vol;
        {
            std::lock_guard<std::mutex> l(mu);
            vol = volume / 32768.0f;
            for (auto &v : voices) {
                if (!v.clip) {
                    continue;   // still being read
                }
                const auto &s = v.clip->samples;
                const size_t n = std::min<size_t>(frames, s.size() - v.pos);
                for (size_t i = 0; i < n; ++i) {
                    acc[i] += s[v.pos + i] * v.gain;
                }
                v.pos += n;
            }
            voices.erase(std::remove_if(voices.begin(), voices.end(),
                                        [](const Voice &v) { return v.clip && v.pos >= v.clip->samples.size(); }),
                         voices.end());
        }
        for (int i = 0; i < frames; ++i) {
            out[2 * i] = out[2 * i + 1] = std::clamp(acc[i] * vol, -1.0f, 1.0f);
        }
    }

    bool hasVoices() {
        std::lock_guard<std::mutex> l(mu);
        return !voices.empty();
    }

    // Opens the output while it is wanted and closes it when it isn't: while
    // a game is on a model (hold()), or a clip is playing, and LINGER after.
    // An open output keeps the sound card awake and, through PipeWire, the
    // whole graph running, so it isn't left open with nothing to play.
    //
    // Through PipeWire the stream's own thread mixes (PwOut); for an ALSA
    // card this thread does, 10 ms at a time, paced by the card. With no
    // output (it won't open) clips are mixed to nowhere on the clock, so they
    // still run out when they should.
    void outLoop() {
        std::string dev;
        {
            std::lock_guard<std::mutex> l(mu);
            dev = device;
        }
        Target target = resolve(dev);
        std::vector<float> block(BLOCK * 2);
#ifndef PLATFORM_OSX
        std::vector<int16_t> s16(BLOCK * 2);
#endif
        auto lastWanted = std::chrono::steady_clock::now() - LINGER;
        auto retryAt = std::chrono::steady_clock::now();
        auto next = std::chrono::steady_clock::now();
        while (running) {
            const auto now = std::chrono::steady_clock::now();
            const bool busy = holds > 0 || hasVoices();
            if (busy) {
                lastWanted = now;
            }
            const bool want = target.kind != Target::None && now - lastWanted < LINGER;
            if (want && !isOpen() && now >= retryAt) {
                target = resolve(dev);   // FPP's media output may have moved since
                if (!openOutput(target)) {
                    retryAt = now + RETRY;
                }
            } else if (!want && isOpen()) {
                LogDebug(VB_PLUGIN, "Arcade sound: nothing to play, closing the output\n");
                closeOutput();
            }
#ifdef HAS_PIPEWIRE
            if (pw.isOpen()) {
                if (pw.failed()) {
                    closeOutput();
                    retryAt = now + RETRY;
                    continue;
                }
                // PipeWire's thread is mixing: look again in a while, or as
                // soon as a game starts or a clip is played.
                std::unique_lock<std::mutex> l(outMu);
                outCv.wait_for(l, std::chrono::milliseconds(250));
                continue;
            }
#endif
#ifndef PLATFORM_OSX
            if (pcm) {
                mix(block.data(), BLOCK);
                for (int i = 0; i < BLOCK * 2; ++i) {
                    s16[i] = (int16_t)std::lround(block[i] * 32767.0f);
                }
                if (!writeBlock(s16.data())) {
                    retryAt = std::chrono::steady_clock::now() + RETRY;
                }
                next = std::chrono::steady_clock::now();
                continue;
            }
#endif
            if (busy) {
                mix(block.data(), BLOCK);
                next += std::chrono::milliseconds(10);
                if (next < now - std::chrono::milliseconds(100)) {
                    next = now;   // fell behind (a stall): don't race to catch up
                }
                std::this_thread::sleep_until(next);
            } else {
                // Nothing to do until a game starts or a clip is played.
                std::unique_lock<std::mutex> l(outMu);
                outCv.wait_for(l, std::chrono::seconds(1));
                next = std::chrono::steady_clock::now();
            }
        }
        closeOutput();
    }

    // Where the device setting sends the sound.
    //   auto      PipeWire: the sink FPP's own media plays to (its
    //             PipeWireSinkName setting), so the games are mixed with it
    //             and go through the same output group. Without PipeWire:
    //             ALSA's default device.
    //   pw:<node> a PipeWire sink picked by its node name.
    //   none      nowhere.
    //   other     an ALSA device, opened directly (plughw:CARD=...,DEV=0).
    struct Target {
        enum Kind { None, PipeWire, Alsa } kind = None;
        std::string name;   // a sink's node name (empty: PipeWire's default) or an ALSA device
    };
    static Target resolve(const std::string &dev) {
        if (dev == "none") {
            return {};
        }
        if (dev == "auto") {
#ifdef HAS_PIPEWIRE
            if (isPipeWireBackend()) {
                return {Target::PipeWire, getSetting("PipeWireSinkName")};
            }
#endif
            return {Target::Alsa, "default"};
        }
        if (dev.rfind("pw:", 0) == 0) {
#ifdef HAS_PIPEWIRE
            return {Target::PipeWire, dev.substr(3)};
#else
            LogWarn(VB_PLUGIN, "Arcade sound: %s is a PipeWire sink, and this build has no PipeWire\n", dev.c_str());
            return {};
#endif
        }
        return {Target::Alsa, dev};
    }

    bool isOpen() const {
#ifdef HAS_PIPEWIRE
        if (pw.isOpen()) {
            return true;
        }
#endif
#ifndef PLATFORM_OSX
        return pcm != nullptr;
#else
        return false;
#endif
    }

    bool openOutput(const Target &t) {
        if (t.kind == Target::PipeWire) {
#ifdef HAS_PIPEWIRE
            const bool ok = pw.open(t.name, [this](float *out, int frames) { mix(out, frames); });
            if (ok || !saidWhy) {
                LogInfo(VB_PLUGIN, "Arcade sound: %s through PipeWire, to %s\n", ok ? "playing" : "can't play",
                        t.name.empty() ? "its default sink" : t.name.c_str());
            }
            saidWhy = !ok;
            return ok;
#endif
        } else if (t.kind == Target::Alsa) {
#ifndef PLATFORM_OSX
            openCard(t.name);
            return pcm != nullptr;
#endif
        }
        return false;
    }

    void closeOutput() {
#ifdef HAS_PIPEWIRE
        pw.close();
#endif
#ifndef PLATFORM_OSX
        closeCard();
#endif
    }

#ifndef PLATFORM_OSX
    // Write one block, all of it. The card is non-blocking and waited on a
    // tenth of a second at a time, so stop() is never held up by a card that
    // has stopped taking samples; after two seconds of that it is closed and
    // opened again later.
    bool writeBlock(const int16_t *stereo) {
        int done = 0, waits = 0;
        while (done < BLOCK && running) {
            snd_pcm_sframes_t w = snd_pcm_writei(pcm, stereo + 2 * done, BLOCK - done);
            if (w > 0) {
                done += (int)w;
                waits = 0;
                continue;
            }
            if (w == 0 || w == -EAGAIN) {
                if (snd_pcm_wait(pcm, 100) <= 0 && ++waits >= 20) {
                    LogWarn(VB_PLUGIN, "Arcade sound: the sound card stopped taking samples, closing it\n");
                    closeCard();
                    return false;
                }
                continue;
            }
            // An underrun (-EPIPE), a suspend (-ESTRPIPE) or an interrupted
            // call: carry on from where the card is.
            const int err = snd_pcm_recover(pcm, (int)w, 1);
            if (err < 0) {
                LogWarn(VB_PLUGIN, "Arcade sound: sound card write failed (%s), closing it\n", snd_strerror(err));
                closeCard();
                return false;
            }
        }
        return true;
    }

    // An ALSA device, for a player without PipeWire or a card picked by name.
    // While something else has the card open the open fails, and it is tried
    // again every few seconds while there is something to play.
    void openCard(const std::string &name) {
        // Non-blocking throughout: the open mustn't wait for a busy card, nor
        // a write for a stalled one (see writeBlock()).
        const int err = snd_pcm_open(&pcm, name.c_str(), SND_PCM_STREAM_PLAYBACK, SND_PCM_NONBLOCK);
        if (err < 0) {
            pcm = nullptr;
            if (!saidWhy) {
                LogWarn(VB_PLUGIN, "Arcade sound: can't open %s (%s); trying again every 5 seconds\n", name.c_str(),
                        snd_strerror(err));
                saidWhy = true;
            }
            return;
        }
        // 60 ms of buffer: short enough that a bounce is heard with the hit.
        if (snd_pcm_set_params(pcm, SND_PCM_FORMAT_S16_LE, SND_PCM_ACCESS_RW_INTERLEAVED, 2, RATE, 1, 60000) < 0) {
            if (!saidWhy) {
                LogWarn(VB_PLUGIN, "Arcade sound: %s won't play 44.1 kHz stereo\n", name.c_str());
                saidWhy = true;
            }
            snd_pcm_close(pcm);
            pcm = nullptr;
            return;
        }
        saidWhy = false;
        LogInfo(VB_PLUGIN, "Arcade sound: playing on %s\n", name.c_str());
    }

    void closeCard() {
        if (pcm) {
            snd_pcm_drop(pcm);
            snd_pcm_close(pcm);
            pcm = nullptr;
        }
    }
#endif

    static constexpr std::chrono::seconds LINGER{5};
    static constexpr std::chrono::seconds RETRY{5};

    std::mutex mu;   // cache, voices, volume, device, generation
    std::map<std::string, std::shared_ptr<const Clip>> cache;
    std::vector<Voice> voices;
    uint64_t generation = 0;
    std::string device = "auto";
    float volume = 0.8f;

    std::atomic<bool> running{false};
    std::atomic<bool> enabled{false};
    std::atomic<int> holds{0};
    std::thread th;
    std::thread loader;

    std::mutex loadMu;
    std::condition_variable loadCv;
    std::deque<std::string> jobs;

    std::mutex outMu;   // only for outCv: wakes outLoop() for a game or a clip
    std::condition_variable outCv;

    bool saidWhy = false;   // why the output won't open is logged once, not every try
#ifdef HAS_PIPEWIRE
    PwOut pw;
#endif
#ifndef PLATFORM_OSX
    snd_pcm_t *pcm = nullptr;
#endif
};

Engine &engine() {
    static Engine e;
    return e;
}

}  // namespace

void configure(const Json::Value &cfg) { engine().configure(cfg); }
void preload(const std::string &game) { engine().preload(game); }
void hold(bool playing) { engine().hold(playing); }
void play(const std::string &owner, const std::string &game, const std::string &name, float gain) {
    engine().play(owner, game, name, gain);
}
int lengthMs(const std::string &game, const std::string &name) { return engine().lengthMs(game, name); }
void stopAll(const std::string &owner, const std::string &game) { engine().stopAll(owner, game); }
void shutdown() { engine().stop(); }

std::string folderFor(const std::string &gameName) {
    std::string s;
    for (char ch : gameName) {
        if (ch != ' ') {
            s += (char)std::tolower((unsigned char)ch);
        }
    }
    return s;
}

}  // namespace ArcadeSound
