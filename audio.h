#ifndef HORROR_FPS_AUDIO_H
#define HORROR_FPS_AUDIO_H

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
    #include <mmsystem.h>
#endif

namespace audio {

enum SoundId {
    SFX_PISTOL = 0,
    SFX_RIFLE,
    SFX_MINIGUN,
    SFX_SNIPER,
    SFX_RPG_LAUNCH,
    SFX_EXPLOSION,
    SFX_ZOMBIE_HIT,
    SFX_PLAYER_HURT,
    SFX_COUNT
};

class SoundEngine {
public:
    SoundEngine() : initialized(false), ambientPlaying(false) {}

    ~SoundEngine() {
        shutdown();
    }

    void init() {
        if (initialized) {
            return;
        }
        // Build procedural PCM WAV buffers in memory (or load custom WAVs from assets/audio/)
        buffers.resize(SFX_COUNT);
        loadOrSynthesize(SFX_PISTOL,      "assets/audio/pistol.wav",      0.22f, synthPistol);
        loadOrSynthesize(SFX_RIFLE,       "assets/audio/rifle.wav",       0.14f, synthRifle);
        loadOrSynthesize(SFX_MINIGUN,     "assets/audio/minigun.wav",     0.10f, synthMinigun);
        loadOrSynthesize(SFX_SNIPER,      "assets/audio/sniper.wav",      0.55f, synthSniper);
        loadOrSynthesize(SFX_RPG_LAUNCH,  "assets/audio/rpg.wav",         0.65f, synthRpgLaunch);
        loadOrSynthesize(SFX_EXPLOSION,   "assets/audio/explosion.wav",   1.10f, synthExplosion);
        loadOrSynthesize(SFX_ZOMBIE_HIT,  "assets/audio/zombie_hit.wav",  0.34f, synthZombieGrowl);
        loadOrSynthesize(SFX_PLAYER_HURT, "assets/audio/player_hurt.wav", 0.30f, synthPlayerHurt);

        // Generate looping dark horror ambient drone
        std::vector<uint8_t> droneWav;
        if (!loadExternalWav("assets/audio/ambient_drone.wav", droneWav)) {
            droneWav = buildWavBuffer(4.0f, synthAmbientDrone);
        }
        startAmbientDrone(droneWav);

        initialized = true;
    }

    void play(SoundId id) const {
        if (!initialized || id < 0 || id >= SFX_COUNT) {
            return;
        }
        const std::vector<uint8_t>& wav = buffers[id];
        if (wav.empty()) {
            return;
        }
#ifdef _WIN32
        PlaySoundA(
            reinterpret_cast<LPCSTR>(wav.data()),
            NULL,
            SND_MEMORY | SND_ASYNC | SND_NODEFAULT
        );
#else
        (void)wav;
#endif
    }

    void shutdown() {
#ifdef _WIN32
        if (ambientPlaying) {
            mciSendStringA("stop horror_drone", NULL, 0, NULL);
            mciSendStringA("close horror_drone", NULL, 0, NULL);
            ambientPlaying = false;
        }
        PlaySoundA(NULL, NULL, 0);
        if (!ambientTempPath.empty()) {
            std::remove(ambientTempPath.c_str());
            ambientTempPath.clear();
        }
#endif
        initialized = false;
    }

private:
    static const int SAMPLE_RATE = 22050;
    bool initialized;
    bool ambientPlaying;
    std::string ambientTempPath;
    std::vector<std::vector<uint8_t>> buffers;

    typedef float (*SynthFn)(float t, float duration, uint32_t& rng);

    static float nextNoise(uint32_t& state) {
        state = state * 1664525u + 1013904223u;
        const float u = static_cast<float>((state >> 8) & 0x00FFFFFF) / 16777215.0f;
        return u * 2.0f - 1.0f;
    }

    static bool loadExternalWav(const char* path, std::vector<uint8_t>& out) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f.is_open()) {
            return false;
        }
        std::streamsize sz = f.tellg();
        if (sz <= 44) {
            return false;
        }
        f.seekg(0, std::ios::beg);
        out.resize(static_cast<size_t>(sz));
        return static_cast<bool>(f.read(reinterpret_cast<char*>(out.data()), sz));
    }

    void loadOrSynthesize(SoundId id, const char* customPath, float duration, SynthFn fn) {
        if (!loadExternalWav(customPath, buffers[id])) {
            buffers[id] = buildWavBuffer(duration, fn);
        }
    }

    static std::vector<uint8_t> buildWavBuffer(float durationSec, SynthFn fn) {
        const uint32_t numSamples = static_cast<uint32_t>(durationSec * SAMPLE_RATE);
        const uint32_t dataBytes = numSamples * 2u; // 16-bit mono PCM
        std::vector<uint8_t> wav(44u + dataBytes, 0);

        auto writeU16 = [&](size_t off, uint16_t v) {
            wav[off + 0] = static_cast<uint8_t>(v & 0xFF);
            wav[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
        };
        auto writeU32 = [&](size_t off, uint32_t v) {
            wav[off + 0] = static_cast<uint8_t>(v & 0xFF);
            wav[off + 1] = static_cast<uint8_t>((v >> 8) & 0xFF);
            wav[off + 2] = static_cast<uint8_t>((v >> 16) & 0xFF);
            wav[off + 3] = static_cast<uint8_t>((v >> 24) & 0xFF);
        };

        std::memcpy(&wav[0], "RIFF", 4);
        writeU32(4, 36u + dataBytes);
        std::memcpy(&wav[8], "WAVE", 4);
        std::memcpy(&wav[12], "fmt ", 4);
        writeU32(16, 16u);                  // PCM header size
        writeU16(20, 1u);                   // PCM format
        writeU16(22, 1u);                   // Mono
        writeU32(24, SAMPLE_RATE);          // Sample rate
        writeU32(28, SAMPLE_RATE * 2u);     // Byte rate
        writeU16(32, 2u);                   // Block align
        writeU16(34, 16u);                  // Bits per sample
        std::memcpy(&wav[36], "data", 4);
        writeU32(40, dataBytes);

        uint32_t rng = 0x5A17C391u;
        for (uint32_t i = 0; i < numSamples; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(SAMPLE_RATE);
            float s = fn(t, durationSec, rng);
            if (s > 1.0f) s = 1.0f;
            if (s < -1.0f) s = -1.0f;
            const int16_t pcm = static_cast<int16_t>(s * 30000.0f);
            writeU16(44u + i * 2u, static_cast<uint16_t>(pcm));
        }
        return wav;
    }

    void startAmbientDrone(const std::vector<uint8_t>& droneWav) {
#ifdef _WIN32
        char tempDir[MAX_PATH];
        DWORD len = GetTempPathA(MAX_PATH, tempDir);
        if (len == 0 || len >= MAX_PATH - 32) {
            ambientTempPath = "horror_drone_tmp.wav";
        } else {
            ambientTempPath = std::string(tempDir) + "horror_fps_drone.wav";
        }

        std::ofstream out(ambientTempPath.c_str(), std::ios::binary);
        if (!out.is_open()) {
            return;
        }
        out.write(reinterpret_cast<const char*>(droneWav.data()),
                  static_cast<std::streamsize>(droneWav.size()));
        out.close();

        std::string openCmd = "open \"" + ambientTempPath + "\" type waveaudio alias horror_drone";
        if (mciSendStringA(openCmd.c_str(), NULL, 0, NULL) == 0) {
            // Note: waveaudio on Windows may not support "repeat" on all drivers;
            // we try repeat first and fall back to standard play.
            if (mciSendStringA("play horror_drone repeat", NULL, 0, NULL) != 0) {
                mciSendStringA("play horror_drone", NULL, 0, NULL);
            }
            ambientPlaying = true;
        }
#else
        (void)droneWav;
#endif
    }

    // --- Procedural Weapon & Horror Synthesizers ---

    static float synthPistol(float t, float /*dur*/, uint32_t& rng) {
        const float env = std::exp(-t * 28.0f);
        const float punch = std::sin(2.0f * 3.1415926f * (170.0f * std::exp(-t * 16.0f)) * t);
        const float crack = nextNoise(rng) * std::exp(-t * 42.0f);
        return (punch * 0.65f + crack * 0.85f) * env * 0.85f;
    }

    static float synthRifle(float t, float /*dur*/, uint32_t& rng) {
        const float env = std::exp(-t * 34.0f);
        const float body = std::sin(2.0f * 3.1415926f * (135.0f * std::exp(-t * 12.0f)) * t);
        const float snap = nextNoise(rng) * std::exp(-t * 26.0f);
        return (body * 0.55f + snap * 0.90f) * env * 0.80f;
    }

    static float synthMinigun(float t, float /*dur*/, uint32_t& rng) {
        const float env = std::exp(-t * 36.0f);
        const float thump = std::sin(2.0f * 3.1415926f * 95.0f * t);
        const float mech = std::sin(2.0f * 3.1415926f * 420.0f * t) * 0.18f;
        const float burst = nextNoise(rng) * 0.72f;
        return (thump * 0.55f + mech + burst) * env * 0.75f;
    }

    static float synthSniper(float t, float /*dur*/, uint32_t& rng) {
        const float env = std::exp(-t * 7.5f);
        const float boom = std::sin(2.0f * 3.1415926f * (110.0f * std::exp(-t * 6.0f)) * t);
        const float whip = nextNoise(rng) * std::exp(-t * 15.0f);
        const float tail = nextNoise(rng) * 0.25f * std::exp(-t * 4.5f);
        return (boom * 0.75f + whip * 0.85f + tail) * env * 0.95f;
    }

    static float synthRpgLaunch(float t, float dur, uint32_t& rng) {
        const float attack = (t < 0.03f) ? (t / 0.03f) : 1.0f;
        const float decay = std::exp(-t * 3.8f);
        const float whoosh = nextNoise(rng) * (0.65f + 0.35f * std::sin(t * 28.0f));
        const float tube = std::sin(2.0f * 3.1415926f * (75.0f + 55.0f * (1.0f - t / dur)) * t);
        return (whoosh * 0.72f + tube * 0.45f) * attack * decay * 0.90f;
    }

    static float synthExplosion(float t, float /*dur*/, uint32_t& rng) {
        const float sub = std::sin(2.0f * 3.1415926f * (52.0f * std::exp(-t * 2.2f)) * t);
        const float rumble = nextNoise(rng) * std::exp(-t * 3.2f);
        const float crackle = nextNoise(rng) * std::exp(-t * 11.0f);
        const float env = std::exp(-t * 2.4f);
        return (sub * 0.85f + rumble * 0.75f + crackle * 0.45f) * env * 0.95f;
    }

    static float synthZombieGrowl(float t, float dur, uint32_t& rng) {
        const float env = std::sin(3.1415926f * (t / dur));
        const float pitch = 82.0f - 28.0f * (t / dur) + 9.0f * std::sin(2.0f * 3.1415926f * 19.0f * t);
        const float vocal = std::sin(2.0f * 3.1415926f * pitch * t) +
                            0.45f * std::sin(2.0f * 3.1415926f * pitch * 1.49f * t);
        const float rasp = nextNoise(rng) * 0.35f;
        return (vocal * 0.50f + rasp) * env * 0.70f;
    }

    static float synthPlayerHurt(float t, float /*dur*/, uint32_t& rng) {
        const float env = std::exp(-t * 10.0f);
        const float thud = std::sin(2.0f * 3.1415926f * (120.0f * std::exp(-t * 8.0f)) * t);
        const float tear = nextNoise(rng) * 0.45f * std::exp(-t * 16.0f);
        return (thud * 0.75f + tear) * env * 0.85f;
    }

    static float synthAmbientDrone(float t, float dur, uint32_t& rng) {
        // Seamless 4-second low-frequency horror drone (exact integer cycles)
        const float twoPi = 2.0f * 3.1415926f;
        const float base = std::sin(twoPi * 44.0f * t);        // 176 cycles in 4s
        const float fifth = std::sin(twoPi * 66.0f * t) * 0.45f;
        const float eerie = std::sin(twoPi * 45.5f * t) * 0.35f; // slow eerie beating
        const float wind = nextNoise(rng) * 0.06f * (0.5f + 0.5f * std::sin(twoPi * (t / dur)));
        return (base * 0.50f + fifth + eerie + wind) * 0.22f;
    }
};

} // namespace audio

#endif // HORROR_FPS_AUDIO_H
