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
            th = std::thread([this]() { mixLoop(); });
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
        if (!known) {
            {
                std::lock_guard<std::mutex> l(loadMu);
                jobs.push_front(key);
            }
            loadCv.notify_one();
        }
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

    // Add the next frames of every voice into out (stereo, interleaved),
    // at the volume, and let the voices that have finished go.
    void mix(int16_t *out, int frames) {
        std::vector<float> &acc = mixBuf;
        acc.assign(frames, 0.0f);
        float vol;
        {
            std::lock_guard<std::mutex> l(mu);
            vol = volume;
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
            const float s = std::clamp(acc[i] * vol, -32768.0f, 32767.0f);
            out[2 * i] = out[2 * i + 1] = (int16_t)std::lround(s);
        }
    }

    // Mix 10 ms at a time. The sound card keeps time; while there is no card
    // the loop sleeps to the clock, so clips still run out when they should
    // and a card plugged in later starts with what is playing then.
    void mixLoop() {
#ifndef PLATFORM_OSX
        openCard();
        auto nextCardTry = std::chrono::steady_clock::now() + std::chrono::seconds(5);
#endif
        std::vector<int16_t> stereo(BLOCK * 2);
        auto next = std::chrono::steady_clock::now();
        while (running) {
            mix(stereo.data(), BLOCK);
            bool paced = false;
#ifndef PLATFORM_OSX
            if (pcm) {
                paced = writeBlock(stereo.data());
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
        closeCard();
#endif
    }

#ifndef PLATFORM_OSX
    // Write one block, all of it. The card is non-blocking and waited on a
    // tenth of a second at a time, so stop() is never held up by a card (or
    // a PipeWire server) that has stopped taking samples; after two seconds
    // of that it is closed and opened again later.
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

    std::mutex mu;   // cache, voices, volume, device, generation
    std::map<std::string, std::shared_ptr<const Clip>> cache;
    std::vector<Voice> voices;
    uint64_t generation = 0;
    std::string device = "auto";
    float volume = 0.8f;
    std::vector<float> mixBuf;   // the mixer thread's

    std::atomic<bool> running{false};
    std::atomic<bool> enabled{false};
    std::thread th;
    std::thread loader;

    std::mutex loadMu;
    std::condition_variable loadCv;
    std::deque<std::string> jobs;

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
void preload(const std::string &game) { engine().preload(game); }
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
