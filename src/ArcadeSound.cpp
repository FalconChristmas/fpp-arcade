#include <fpp-pch.h>

#include "ArcadeSound.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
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
    std::shared_ptr<const Clip> clip;
    size_t pos = 0;
    float gain = 1.0f;
    std::string game;
};

uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t *p) { return (uint32_t)(p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24)); }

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
    for (size_t p = 12; p + 8 <= d.size();) {
        const uint32_t len = rd32(&d[p + 4]);
        const uint8_t *body = &d[p + 8];
        if (p + 8 + len > d.size()) {
            break;
        }
        if (!memcmp(&d[p], "fmt ", 4) && len >= 16) {
            format = rd16(body);
            channels = rd16(body + 2);
            rate = (int)rd32(body + 4);
            bits = rd16(body + 14);
        } else if (!memcmp(&d[p], "data", 4)) {
            data = body;
            dataLen = len;
        }
        p += 8 + len + (len & 1);
    }
    if (format != 1 || bits != 16 || channels < 1 || channels > 2 || rate < 4000 || rate > 192000 || !data ||
        dataLen < (size_t)(2 * channels)) {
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

// Sounds put on the player win over the ones that come with the plugin, so
// any bundled sound can be replaced by dropping a file of the same name in.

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

class Engine {
public:
    ~Engine() { stop(); }

    void configure(const Json::Value &cfg) {
        stop();
        {
            std::lock_guard<std::mutex> l(mu);
            // The file is anyone's to edit, and jsoncpp throws on a value of
            // the wrong kind: read each as what it is.
            const Json::Value none;
            const Json::Value &on = cfg.isObject() ? cfg["enabled"] : none;
            enabled = on.isBool() ? on.asBool()
                    : on.isNumeric() ? on.asDouble() != 0
                    : on.isString() && (on.asString() == "true" || on.asString() == "1");
            const Json::Value &dev = cfg.isObject() ? cfg["device"] : none;
            device = dev.isString() && !dev.asString().empty() ? dev.asString() : "auto";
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
            volume = std::clamp(std::isfinite(v) ? v : 80.0f, 0.0f, 100.0f) / 100.0f;
            cache.clear();   // pick up sound files added since
            voices.clear();
        }
        if (enabled) {
            running = true;
            th = std::thread([this]() { mixLoop(); });
            LogInfo(VB_PLUGIN, "Arcade sound: on, device %s, volume %d%%\n", device.c_str(), (int)(volume * 100));
        }
    }

    void play(const std::string &game, const std::string &name, float gain) {
        if (!enabled) {
            return;
        }
        std::lock_guard<std::mutex> l(mu);
        auto clip = clipFor(game, name);
        LogDebug(VB_PLUGIN, "Arcade sound: %s/%s%s\n", game.c_str(), name.c_str(), clip ? "" : " (no file)");
        if (!clip) {
            return;
        }
        if (voices.size() >= MAX_VOICES) {
            voices.erase(voices.begin());   // the oldest makes way
        }
        voices.push_back({clip, 0, std::clamp(gain, 0.0f, 4.0f), game});
    }

    int lengthMs(const std::string &game, const std::string &name) {
        if (!enabled) {
            return 0;
        }
        std::lock_guard<std::mutex> l(mu);
        auto clip = clipFor(game, name);
        return clip ? (int)(clip->samples.size() * 1000 / RATE) : 0;
    }

    void stopAll(const std::string &game) {
        std::lock_guard<std::mutex> l(mu);
        voices.erase(std::remove_if(voices.begin(), voices.end(),
                                    [&](const Voice &v) { return game.empty() || v.game == game; }),
                     voices.end());
    }

    void stop() {
        running = false;
        if (th.joinable()) {
            th.join();
        }
    }

private:
    // Call with mu held.
    std::shared_ptr<const Clip> clipFor(const std::string &game, const std::string &name) {
        const std::string key = game + "/" + name;
        auto it = cache.find(key);
        if (it == cache.end()) {
            // Loaded on first use and kept; a missing file is remembered too,
            // so a game without sounds doesn't look on disk every event.
            it = cache.emplace(key, loadClip(key)).first;
        }
        return it->second;
    }

    // Mix 10 ms at a time. The sound card's blocking write keeps time; while
    // there is no card the loop sleeps to the clock, so clips still run out
    // when they should and a card plugged in later starts with what is
    // playing then.
    void mixLoop() {
#ifndef PLATFORM_OSX
        openCard();
        auto nextCardTry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
#endif
        std::vector<float> mix(BLOCK);
        std::vector<int16_t> stereo(BLOCK * 2);
        auto next = std::chrono::steady_clock::now();
        while (running) {
            std::fill(mix.begin(), mix.end(), 0.0f);
            float vol;
            {
                std::lock_guard<std::mutex> l(mu);
                vol = volume;
                for (auto &v : voices) {
                    const auto &s = v.clip->samples;
                    const size_t n = std::min<size_t>(BLOCK, s.size() - v.pos);
                    for (size_t i = 0; i < n; ++i) {
                        mix[i] += s[v.pos + i] * v.gain;
                    }
                    v.pos += n;
                }
                voices.erase(std::remove_if(voices.begin(), voices.end(),
                                            [](const Voice &v) { return v.pos >= v.clip->samples.size(); }),
                             voices.end());
            }
            for (int i = 0; i < BLOCK; ++i) {
                const float v = std::clamp(mix[i] * vol, -32768.0f, 32767.0f);
                stereo[2 * i] = stereo[2 * i + 1] = (int16_t)std::lround(v);
            }
            bool paced = false;
#ifndef PLATFORM_OSX
            if (pcm) {
                snd_pcm_sframes_t w = snd_pcm_writei(pcm, stereo.data(), BLOCK);
                if (w == -EPIPE) {
                    snd_pcm_prepare(pcm);   // an underrun: carry on
                } else if (w < 0) {
                    LogWarn(VB_PLUGIN, "Arcade sound: sound card write failed (%s), closing it\n", snd_strerror((int)w));
                    snd_pcm_close(pcm);
                    pcm = nullptr;
                } else {
                    paced = true;
                }
            } else if (std::chrono::steady_clock::now() > nextCardTry) {
                openCard();   // plugged in later, free again, or back after a hiccup
                nextCardTry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
            }
#endif
            if (!paced) {
                next += std::chrono::milliseconds(10);
                const auto now = std::chrono::steady_clock::now();
                if (next < now - std::chrono::milliseconds(100)) {
                    next = now;   // fell behind (a stall): don't race to catch up
                }
                std::this_thread::sleep_until(next);
            } else {
                next = std::chrono::steady_clock::now();
            }
        }
#ifndef PLATFORM_OSX
        if (pcm) {
            snd_pcm_drop(pcm);
            snd_pcm_close(pcm);
            pcm = nullptr;
        }
#endif
    }

#ifndef PLATFORM_OSX
    // "auto" is ALSA's default device, which is where FPP's own audio goes:
    // through PipeWire on FPP 10, so the games mix with any media playing,
    // and the card FPP is set to use before that. A card named instead
    // (plughw:...) is opened directly; while something else has it open that
    // fails, and it is tried again every few seconds.
    void openCard() {
        std::string name = device;
        if (name == "none") {
            return;
        }
        if (name == "auto") {
            name = "default";
        }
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
        snd_pcm_nonblock(pcm, 0);   // only the open mustn't wait for a busy card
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
#endif

    std::mutex mu;
    std::map<std::string, std::shared_ptr<const Clip>> cache;
    std::vector<Voice> voices;
    std::atomic<bool> running{false};
    std::thread th;
    std::atomic<bool> enabled{false};
    std::string device = "auto";
    float volume = 0.8f;
#ifndef PLATFORM_OSX
    snd_pcm_t *pcm = nullptr;
    bool saidWhy = false;   // the reason the card won't open is logged once, not every try
#endif
};

Engine &engine() {
    static Engine e;
    return e;
}

}  // namespace

void configure(const Json::Value &cfg) { engine().configure(cfg); }
void play(const std::string &game, const std::string &name, float gain) { engine().play(game, name, gain); }
int lengthMs(const std::string &game, const std::string &name) { return engine().lengthMs(game, name); }
void stopAll(const std::string &game) { engine().stopAll(game); }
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
