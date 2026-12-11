#include "audio.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <unordered_set>
#include <vector>

namespace {

constexpr int kSampleRate = 44100;

bool IsSupportedMusicExt(const std::filesystem::path& p) {
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return ext == ".mp3" || ext == ".ogg" || ext == ".wav" || ext == ".flac";
}

std::string CleanTrackTitle(const std::filesystem::path& p) {
    std::string s = p.stem().string();
    for (char& c : s) {
        if (c == '_' || c == '-') c = ' ';
    }
    // Collapse double spaces
    std::string out;
    out.reserve(s.size());
    bool prevSpace = false;
    for (char c : s) {
        if (c == ' ') {
            if (!prevSpace && !out.empty()) out.push_back(c);
            prevSpace = true;
        } else {
            out.push_back(c);
            prevSpace = false;
        }
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    if (out.size() > 34) out = out.substr(0, 31) + "...";
    return out.empty() ? "Untitled Track" : out;
}

float PseudoNoise(int i) {
    unsigned int n = static_cast<unsigned int>(i) * 1664525u + 1013904223u;
    n ^= (n >> 13);
    n *= 1274126177u;
    return (static_cast<float>(n & 0xFFFFu) / 32768.0f) - 1.0f;
}

float SmoothNoise(int i, int stride) {
    int a = i / stride;
    float frac = static_cast<float>(i - a * stride) / static_cast<float>(stride);
    // Cubic Hermite interpolation for smoother filtered noise without staircase buzz
    float u = frac * frac * (3.0f - 2.0f * frac);
    return PseudoNoise(a) * (1.0f - u) + PseudoNoise(a + 1) * u;
}

Sound BuildSoundFromFloatBuffer(const std::vector<float>& buf) {
    int frameCount = std::max(1, static_cast<int>(buf.size()));
    auto* samples = static_cast<short*>(RL_MALLOC(frameCount * sizeof(short)));
    for (int i = 0; i < frameCount; ++i) {
        float val = std::clamp(buf[i], -1.0f, 1.0f);
        samples[i] = static_cast<short>(val * 30000.0f);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(frameCount);
    w.sampleRate = kSampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = samples;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

Sound SynthesizeSound(float durationSec, const std::function<float(float t, float norm)>& gen) {
    int frameCount = std::max(1, static_cast<int>(durationSec * kSampleRate));
    std::vector<float> buf(frameCount, 0.0f);
    for (int i = 0; i < frameCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        float norm = static_cast<float>(i) / static_cast<float>(frameCount);
        buf[i] = gen(t, norm);
    }
    return BuildSoundFromFloatBuffer(buf);
}

// Overlap-add equal-power crossfaded loop so continuous noise/engine buffers wrap with ZERO clicks or volume dips!
Sound SynthesizeSeamlessLoop(float durationSec, float xfadeSec, const std::function<float(int i, float t)>& gen) {
    int frameCount = std::max(64, static_cast<int>(durationSec * kSampleRate));
    int xf = std::clamp(static_cast<int>(xfadeSec * kSampleRate), 32, frameCount / 3);
    std::vector<float> raw(frameCount + xf, 0.0f);
    for (int i = 0; i < frameCount + xf; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
        raw[i] = gen(i, t);
    }
    std::vector<float> out(frameCount, 0.0f);
    for (int i = 0; i < frameCount; ++i) {
        out[i] = raw[i];
    }
    for (int i = 0; i < xf; ++i) {
        float u = static_cast<float>(i) / static_cast<float>(xf);
        float gainHead = std::sin(u * PI * 0.5f);
        float gainTail = std::cos(u * PI * 0.5f);
        out[i] = raw[i] * gainHead + raw[frameCount + i] * gainTail;
    }
    return BuildSoundFromFloatBuffer(out);
}

} // namespace

void SoundEngine::EnsureUnlocked() {
    if (!initialized_) {
        Init();
    }
#ifdef __EMSCRIPTEN__
    EM_ASM({
        try {
            if (typeof window !== 'undefined' && window.miniaudio) {
                if (typeof window.miniaudio.unlock === 'function') {
                    window.miniaudio.unlock();
                }
                if (Array.isArray(window.miniaudio.devices)) {
                    for (var i = 0; i < window.miniaudio.devices.length; ++i) {
                        var d = window.miniaudio.devices[i];
                        if (d && d.webaudio && d.webaudio.state === 'suspended') {
                            d.webaudio.resume().catch(function() {});
                        }
                    }
                }
            }
        } catch (e) {}
    });
#endif
}

void SoundEngine::Init() {
    if (initialized_) return;
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        std::cerr << "[Audio] Warning: Audio device not ready yet.\n";
        return;
    }
    SetMasterVolume(1.0f);

    // 1. Punch thwack (fast low-mid thud + crisp slap noise)
    sfxPunch_ = SynthesizeSound(0.15f, [](float t, float n) {
        float env = std::exp(-n * 7.2f);
        float freq = 185.0f - 115.0f * n;
        float thud = std::sin(2.0f * PI * freq * t);
        float noise = PseudoNoise(static_cast<int>(t * kSampleRate)) * 0.48f * std::exp(-n * 14.0f);
        return (thud * 0.85f + noise) * env * 0.82f;
    });

    // 1B. Khukuri / Bamboo Lathi crisp air-whoosh & metallic ring
    sfxSlash_ = SynthesizeSound(0.22f, [](float t, float n) {
        int si = static_cast<int>(t * kSampleRate);
        float env = std::sin(n * PI) * std::exp(-n * 3.0f);
        float air = SmoothNoise(si, 8) * 0.65f + PseudoNoise(si) * 0.28f;
        float ring = std::sin(2.0f * PI * (940.0f - 480.0f * n) * t) * 0.38f;
        return (air + ring) * env * 0.82f;
    });

    // 2. Vehicle crash / microbus smash (metallic crunch + bass impact)
    sfxCrash_ = SynthesizeSound(0.32f, [](float t, float n) {
        int si = static_cast<int>(t * kSampleRate);
        float env = std::exp(-n * 4.8f);
        float noise = PseudoNoise(si) * 0.55f + SmoothNoise(si, 5) * 0.45f;
        float clang = std::sin(2.0f * PI * 145.0f * t) * 0.45f +
                      std::sin(2.0f * PI * 310.0f * t) * 0.28f +
                      std::sin(2.0f * PI * (82.0f - 40.0f * n) * t) * 0.55f;
        return std::tanh((noise * 0.72f + clang) * 1.35f) * env * 0.85f;
    });

    // 3. Explosion boom (deep bass sub-drop + fiery crackle)
    sfxExplosion_ = SynthesizeSound(0.85f, [](float t, float n) {
        int si = static_cast<int>(t * kSampleRate);
        float env = std::exp(-n * 3.0f);
        float boom = std::sin(2.0f * PI * (98.0f - 64.0f * n) * t);
        float rumble = SmoothNoise(si, 12) * 0.65f + PseudoNoise(si) * 0.30f;
        return std::tanh((boom * 0.85f + rumble * 0.72f) * 1.4f) * env * 0.92f;
    });

    // 4. Iconic double-tone Nepali Maruti Taxi horn ("PEEP-PEEP!")
    sfxHorn_ = SynthesizeSound(0.34f, [](float t, float n) {
        bool pulse1 = (n < 0.36f);
        bool pulse2 = (n > 0.48f && n < 0.94f);
        if (!pulse1 && !pulse2) return 0.0f;
        float f1 = 440.0f;
        float f2 = 554.37f;
        float s = std::sin(2.0f * PI * f1 * t) * 0.52f +
                  std::sin(2.0f * PI * f2 * t) * 0.44f +
                  std::sin(2.0f * PI * (f1 * 2.0f) * t) * 0.18f +
                  std::sin(2.0f * PI * (f2 * 2.0f) * t) * 0.14f;
        return std::tanh(s * 1.85f) * 0.68f;
    });

    // 5. Digital Taxi Meter chime
    sfxMeter_ = SynthesizeSound(0.22f, [](float t, float n) {
        float freq = (n < 0.5f) ? 880.0f : 1174.66f;
        float env = (1.0f - std::fmod(n * 2.0f, 1.0f)) * 0.68f;
        return (std::sin(2.0f * PI * freq * t) * 0.8f +
                std::sin(2.0f * PI * freq * 2.0f * t) * 0.2f) * env;
    });

    // 6. Load-shedding transformer power-down hum
    sfxPowerCut_ = SynthesizeSound(0.60f, [](float t, float n) {
        float freq = 220.0f * std::pow(0.22f, n);
        float env = (1.0f - n) * 0.75f;
        float hum = std::sin(2.0f * PI * freq * t) + 0.42f * std::sin(4.0f * PI * freq * t);
        return std::tanh(hum * 1.1f) * 0.62f * env;
    });

    // 7. Mission Passed uplifting GTA-style arpeggio
    sfxMission_ = SynthesizeSound(0.95f, [](float t, float n) {
        const float notes[4] = {392.0f, 493.88f, 587.33f, 783.99f};
        int idx = std::min(3, static_cast<int>(n * 4.0f));
        float localN = std::fmod(n * 4.0f, 1.0f);
        float env = std::exp(-localN * 2.1f) * (1.0f - n * 0.32f);
        float tone = std::sin(2.0f * PI * notes[idx] * t) * 0.68f +
                     std::sin(4.0f * PI * notes[idx] * t) * 0.24f;
        return tone * env * 0.68f;
    });

    // 8. Nepal Police siren wail
    sfxSiren_ = SynthesizeSound(0.70f, [](float t, float n) {
        float sweep = 660.0f + 300.0f * std::sin(n * PI);
        float env = std::sin(n * PI);
        return std::tanh((std::sin(2.0f * PI * sweep * t) +
                          0.28f * std::sin(6.0f * PI * sweep * t)) * 1.15f) * env * 0.36f;
    });

    // 9. Authentic Maruti 800 (F8B 3-cylinder petrol) exact-periodic engine loop!
    // Fundamental 75 Hz over 2.0s = EXACTLY 150 integer cycles -> bit-exact zero-click wrap!
    sfxEngine_ = SynthesizeSound(2.0f, [](float t, float /*n*/) {
        const float f0 = 75.0f; // 3-cyl firing fundamental (clearly audible on ALL speakers!)
        float p1 = std::sin(2.0f * PI * f0 * t);
        float p15 = std::sin(2.0f * PI * (f0 * 1.5f) * t + 0.4f); // 3-cyl half-order growl
        float p2 = std::sin(2.0f * PI * (f0 * 2.0f) * t + 0.8f);
        float p3 = std::sin(2.0f * PI * (f0 * 3.0f) * t + 0.2f);
        float p45 = std::sin(2.0f * PI * (f0 * 4.5f) * t);
        float p6 = std::sin(2.0f * PI * (f0 * 6.0f) * t + 1.1f);
        float pulse = 0.88f + 0.12f * std::sin(2.0f * PI * 12.5f * t); // Subtle 3-cyl idle throb (25 exact cycles in 2s)
        float raw = (p1 * 0.48f + p15 * 0.34f + p2 * 0.36f + p3 * 0.24f + p45 * 0.14f + p6 * 0.09f) * pulse;
        // Warm exhaust saturation gives realistic petrol taxi character instead of dull sine hum
        return std::tanh(raw * 1.45f) * 0.78f;
    });

    // 9B. Moving Taxi Tire-on-Asphalt Road Rolling Hum + Wind Rush (seamless 2.5s loop!)
    sfxRoadRoll_ = SynthesizeSeamlessLoop(2.5f, 0.35f, [](int si, float t) {
        // Multi-band asphalt rumble + tire tread hum + subtle expansion-joint cadence
        float deepTarmac = SmoothNoise(si, 48) * 0.58f + SmoothNoise(si, 24) * 0.42f;
        float midTire = SmoothNoise(si, 11) * 0.36f + SmoothNoise(si, 5) * 0.22f;
        float windRush = SmoothNoise(si, 3) * 0.16f + PseudoNoise(si) * 0.06f;
        float hum = std::sin(2.0f * PI * 142.0f * t) * 0.06f + std::sin(2.0f * PI * 214.0f * t) * 0.04f;
        return std::tanh((deepTarmac + midTire + windRush + hum) * 1.15f) * 0.72f;
    });

    // 9C. Tire Drift / Hard-Brake Squeal (seamless 1.2s loop)
    sfxDrift_ = SynthesizeSeamlessLoop(1.2f, 0.20f, [](int si, float t) {
        float vib = 1.0f + 0.025f * std::sin(2.0f * PI * 18.0f * t);
        float f = 980.0f * vib;
        float squeal = std::sin(2.0f * PI * f * t) * 0.50f +
                       std::sin(2.0f * PI * (f * 1.47f) * t) * 0.28f +
                       SmoothNoise(si, 4) * 0.32f;
        return std::tanh(squeal * 1.25f) * 0.62f;
    });

    // 10. Airbus A320 Twin CFM56 Turbofan Approach Jet Roar (seamless 3.0s loop, 44.1kHz!)
    sfxJetLoop_ = SynthesizeSeamlessLoop(3.0f, 0.45f, [](int si, float t) {
        // Deep sub-turbine jet wash + loud mid-band exhaust roar + airy jet stream
        float deepWash = SmoothNoise(si, 56) * 0.62f + SmoothNoise(si, 26) * 0.48f;
        float midRoar = SmoothNoise(si, 12) * 0.42f + SmoothNoise(si, 5) * 0.28f;
        float airStream = SmoothNoise(si, 2) * 0.18f + PseudoNoise(si) * 0.07f;
        // Iconic Airbus A320 twin-engine high-bypass fan whine (slight 4 Hz beating between L & R engines!)
        float fanWhine = std::sin(2.0f * PI * 412.0f * t) * 0.14f +
                         std::sin(2.0f * PI * 416.0f * t) * 0.12f +
                         std::sin(2.0f * PI * 828.0f * t) * 0.07f +
                         std::sin(2.0f * PI * 1242.0f * t) * 0.04f;
        return std::tanh((deepWash + midRoar + airStream + fanWhine) * 1.25f) * 0.88f;
    });

    // 10B. Airbus A320 Thrust Reverser + Spoiler Deployment Roar (seamless 3.0s loop, post-touchdown!)
    sfxJetReverse_ = SynthesizeSeamlessLoop(3.0f, 0.45f, [](int si, float t) {
        // Heavy gritty turbulent thrust-reverser blast + duct resonance + runway rumble
        float heavyBlast = SmoothNoise(si, 34) * 0.72f + SmoothNoise(si, 16) * 0.58f;
        float grit = SmoothNoise(si, 7) * 0.44f + SmoothNoise(si, 3) * 0.30f + PseudoNoise(si) * 0.12f;
        float ductGrowl = std::sin(2.0f * PI * 118.0f * t) * 0.16f +
                          std::sin(2.0f * PI * 184.0f * t) * 0.11f +
                          std::sin(2.0f * PI * 310.0f * t) * 0.06f;
        return std::tanh((heavyBlast + grit + ductGrowl) * 1.40f) * 0.92f;
    });

    // 11. Runway 02 Rubber Tire Touchdown Double-Chirp + Heavy Main-Gear Hydraulic Bogie Thump!
    sfxTireScreech_ = SynthesizeSound(0.85f, [](float t, float n) {
        int si = static_cast<int>(t * kSampleRate);
        // Heavy main landing gear thump on concrete touchdown
        float thumpEnv = std::exp(-n * 9.5f);
        float thump = std::sin(2.0f * PI * (76.0f - 42.0f * n) * t) * thumpEnv * 0.95f +
                      SmoothNoise(si, 18) * thumpEnv * 0.55f;

        // First rubber chirp (main bogie contact at 0.03s) + second chirp (nose gear / bounce at 0.20s)
        float c1 = (t > 0.02f) ? std::exp(-(t - 0.02f) * 7.5f) * std::min(1.0f, (t - 0.02f) * 50.0f) : 0.0f;
        float c2 = (t > 0.19f) ? std::exp(-(t - 0.19f) * 6.2f) * std::min(1.0f, (t - 0.19f) * 45.0f) * 0.72f : 0.0f;
        float chirpEnv = std::min(1.0f, c1 + c2);
        float fScreech = 1340.0f - 340.0f * n + 55.0f * std::sin(2.0f * PI * 38.0f * t);
        float screech = (std::sin(2.0f * PI * fScreech * t) * 0.58f +
                         std::sin(2.0f * PI * (fScreech * 1.46f) * t) * 0.34f +
                         SmoothNoise(si, 3) * 0.32f) * chirpEnv * 0.78f;

        return std::tanh((thump + screech) * 1.35f) * 0.95f;
    });

    // 12. Kathmandu Monsoon Rain steady gentle hiss & patter loop (seamless 2.5s)
    sfxRainLoop_ = SynthesizeSeamlessLoop(2.5f, 0.35f, [](int si, float /*t*/) {
        float hiss = PseudoNoise(si) * 0.24f + SmoothNoise(si, 4) * 0.34f + SmoothNoise(si, 14) * 0.24f;
        return hiss * 0.52f;
    });

    // 13. Nepali Pentatonic Himalayan Lo-Fi Radio / Menu Groove (8.0s seamless loop: Sarangi pluck + Madal pulse!)
    sfxMusicLoop_ = SynthesizeSound(8.0f, [](float t, float /*n*/) {
        static const float melody[16] = {
            293.66f, 329.63f, 369.99f, 440.00f,
            493.88f, 440.00f, 369.99f, 329.63f,
            587.33f, 493.88f, 440.00f, 369.99f,
            440.00f, 369.99f, 329.63f, 293.66f
        };
        static const float bassRoot[4] = {146.83f, 110.00f, 123.47f, 146.83f};

        float beatPos = t * 2.0f;
        int idx = static_cast<int>(beatPos) % 16;
        float bf = beatPos - std::floor(beatPos);
        int bar = (idx / 4) % 4;

        float fMel = melody[idx] * (1.0f + 0.0055f * std::sin(2.0f * PI * 5.2f * t));
        float melEnv = std::exp(-bf * 3.1f) * std::min(1.0f, bf * 35.0f);
        float lead = (std::sin(2.0f * PI * fMel * t) * 0.62f +
                      std::sin(2.0f * PI * fMel * 2.0f * t) * 0.24f +
                      std::sin(2.0f * PI * fMel * 3.0f * t) * 0.08f) * melEnv * 0.24f;

        float fBass = bassRoot[bar];
        float pad = (std::sin(2.0f * PI * fBass * t) * 0.55f +
                     std::sin(2.0f * PI * (fBass * 1.5f) * t) * 0.28f) * 0.14f;

        float drum = 0.0f;
        float subPos = std::fmod(beatPos, 2.0f);
        if (subPos < 0.22f) {
            float dn = subPos / 0.22f;
            drum += std::sin(2.0f * PI * (128.0f - 48.0f * dn) * subPos) * std::exp(-dn * 6.5f) * 0.24f;
        } else if (subPos >= 1.0f && subPos < 1.14f) {
            float dn = (subPos - 1.0f) / 0.14f;
            drum += (std::sin(2.0f * PI * 320.0f * (subPos - 1.0f)) * 0.55f +
                     PseudoNoise(static_cast<int>(t * kSampleRate)) * 0.25f) * std::exp(-dn * 9.0f) * 0.16f;
        }

        return (lead + pad + drum) * 0.78f;
    });

    // 14. Crisp UI Menu click
    sfxMenuClick_ = SynthesizeSound(0.07f, [](float t, float n) {
        return std::sin(2.0f * PI * (680.0f + 220.0f * n) * t) * std::exp(-n * 14.0f) * 0.45f;
    });

    // 15. GTA-style Dramatic Wasted / Busted deep bass sting
    sfxWasted_ = SynthesizeSound(1.65f, [](float t, float n) {
        float env = std::exp(-n * 1.9f) * std::min(1.0f, n * 30.0f);
        float f = 110.0f * std::pow(0.55f, n);
        float sub = std::sin(2.0f * PI * f * t) * 0.65f +
                    std::sin(2.0f * PI * (f * 1.5f) * t) * 0.22f +
                    std::sin(2.0f * PI * (f * 0.5f) * t) * 0.35f;
        return sub * env * 0.80f;
    });

    initialized_ = true;
    RescanRadioMusic();
    std::cout << "[Audio] SoundEngine initialized successfully (44100 Hz, A320 + Moving Taxi + Kathmandu FM Radio ready).\n";
}

void SoundEngine::UnloadActiveRadioStream() {
    if (hasActiveMusic_) {
        if (musicStreamPlaying_) {
            StopMusicStream(activeMusic_);
            musicStreamPlaying_ = false;
        }
        UnloadMusicStream(activeMusic_);
        activeMusic_ = {};
        hasActiveMusic_ = false;
    }
}

void SoundEngine::RescanRadioMusic() {
    UnloadActiveRadioStream();
    stations_.clear();
    currentStation_ = 0;
    currentTrack_ = 0;

    namespace fs = std::filesystem;
    const char* candidateRoots[] = {
        "assets/music",
        "../assets/music",
        "../../assets/music",
        "assets/radio",
        "../assets/radio",
        "../../assets/radio"
    };

    std::unordered_set<std::string> seenCanon;
    RadioStation defaultStation;
    defaultStation.name = "KTM FM 98.4";

    auto collectDirTracks = [](const fs::path& dir, std::vector<std::pair<std::string, std::string>>& out) {
        std::error_code ec;
        for (const auto& entry : fs::directory_iterator(dir, ec)) {
            if (ec) break;
            if (!entry.is_regular_file(ec)) continue;
            if (!IsSupportedMusicExt(entry.path())) continue;
            out.push_back({entry.path().string(), CleanTrackTitle(entry.path())});
        }
        std::sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
            return a.second < b.second;
        });
    };

    for (const char* rootStr : candidateRoots) {
        std::error_code ec;
        fs::path root(rootStr);
        if (!fs::exists(root, ec) || !fs::is_directory(root, ec)) continue;
        fs::path canon = fs::weakly_canonical(root, ec);
        std::string canonKey = canon.string();
        if (!seenCanon.insert(canonKey).second) continue;

        std::vector<std::pair<std::string, std::string>> rootTracks;
        collectDirTracks(root, rootTracks);
        for (const auto& tr : rootTracks) {
            // Avoid duplicating identical filenames if both build & source copies exist
            if (std::find(defaultStation.trackTitles.begin(), defaultStation.trackTitles.end(), tr.second) ==
                defaultStation.trackTitles.end()) {
                defaultStation.trackPaths.push_back(tr.first);
                defaultStation.trackTitles.push_back(tr.second);
            }
        }

        // Scan immediate subdirectories as separate tunable FM radio stations!
        std::vector<fs::path> subdirs;
        for (const auto& entry : fs::directory_iterator(root, ec)) {
            if (ec) break;
            if (entry.is_directory(ec)) subdirs.push_back(entry.path());
        }
        std::sort(subdirs.begin(), subdirs.end());

        for (const auto& sub : subdirs) {
            std::vector<std::pair<std::string, std::string>> subTracks;
            collectDirTracks(sub, subTracks);
            if (subTracks.empty()) continue;

            std::string stName = CleanTrackTitle(sub.filename());
            bool exists = false;
            for (const auto& existing : stations_) {
                if (existing.name == stName) { exists = true; break; }
            }
            if (exists) continue;

            RadioStation st;
            st.name = stName;
            for (const auto& tr : subTracks) {
                st.trackPaths.push_back(tr.first);
                st.trackTitles.push_back(tr.second);
            }
            stations_.push_back(std::move(st));
        }

        // Stop after the first root folder that actually contains user music so source & build copies don't double-scan
        if (!defaultStation.trackPaths.empty() || !stations_.empty()) {
            break;
        }
    }

    if (!defaultStation.trackPaths.empty()) {
        stations_.insert(stations_.begin(), std::move(defaultStation));
    }

    if (!stations_.empty()) {
        int totalTracks = GetRadioTrackCount();
        std::cout << "[Audio] Kathmandu FM Radio discovered " << totalTracks
                  << " custom music track(s) across " << stations_.size() << " station(s)!\n";
        if (initialized_) {
            LoadActiveRadioTrack();
        }
    } else {
        std::cout << "[Audio] No custom audio files in assets/music/ yet — using built-in Nepali Lo-Fi FM fallback.\n";
    }
}

bool SoundEngine::LoadActiveRadioTrack() {
    UnloadActiveRadioStream();
    if (!initialized_ || stations_.empty()) return false;
    currentStation_ = std::clamp(currentStation_, 0, static_cast<int>(stations_.size()) - 1);
    const auto& st = stations_[currentStation_];
    if (st.trackPaths.empty()) return false;
    currentTrack_ = ((currentTrack_ % static_cast<int>(st.trackPaths.size())) +
                     static_cast<int>(st.trackPaths.size())) %
                    static_cast<int>(st.trackPaths.size());

    const std::string& path = st.trackPaths[currentTrack_];
    Music m = LoadMusicStream(path.c_str());
    if (m.ctxData == nullptr) {
        std::cerr << "[Audio] Warning: Failed to load radio stream: " << path << "\n";
        return false;
    }
    m.looping = false;
    activeMusic_ = m;
    hasActiveMusic_ = true;
    musicStreamPlaying_ = false;
    std::cout << "[Audio] Radio tuned: [" << st.name << "] -> " << st.trackTitles[currentTrack_] << "\n";
    return true;
}

void SoundEngine::NextRadioTrack() {
    if (stations_.empty()) return;
    const auto& st = stations_[currentStation_];
    if (st.trackPaths.empty()) return;
    currentTrack_ = (currentTrack_ + 1) % static_cast<int>(st.trackPaths.size());
    LoadActiveRadioTrack();
}

void SoundEngine::NextRadioStation() {
    if (stations_.empty()) return;
    if (stations_.size() > 1) {
        currentStation_ = (currentStation_ + 1) % static_cast<int>(stations_.size());
        currentTrack_ = 0;
        LoadActiveRadioTrack();
    } else {
        NextRadioTrack();
    }
}

int SoundEngine::GetRadioTrackCount() const {
    int total = 0;
    for (const auto& st : stations_) total += static_cast<int>(st.trackPaths.size());
    return total;
}

std::string SoundEngine::GetRadioStationName() const {
    if (stations_.empty()) return "KTM LO-FI FM 98.4";
    int si = std::clamp(currentStation_, 0, static_cast<int>(stations_.size()) - 1);
    return stations_[si].name;
}

std::string SoundEngine::GetRadioTrackName() const {
    if (stations_.empty()) return "Drop .mp3/.ogg in assets/music/";
    int si = std::clamp(currentStation_, 0, static_cast<int>(stations_.size()) - 1);
    const auto& st = stations_[si];
    if (st.trackTitles.empty()) return "No Tracks";
    int ti = std::clamp(currentTrack_, 0, static_cast<int>(st.trackTitles.size()) - 1);
    return st.trackTitles[ti];
}

void SoundEngine::Shutdown() {
    if (!initialized_) return;
    UnloadActiveRadioStream();
    UnloadSound(sfxPunch_);
    UnloadSound(sfxSlash_);
    UnloadSound(sfxCrash_);
    UnloadSound(sfxExplosion_);
    UnloadSound(sfxHorn_);
    UnloadSound(sfxMeter_);
    UnloadSound(sfxPowerCut_);
    UnloadSound(sfxMission_);
    UnloadSound(sfxSiren_);
    UnloadSound(sfxEngine_);
    UnloadSound(sfxRoadRoll_);
    UnloadSound(sfxDrift_);
    UnloadSound(sfxJetLoop_);
    UnloadSound(sfxJetReverse_);
    UnloadSound(sfxTireScreech_);
    UnloadSound(sfxRainLoop_);
    UnloadSound(sfxMusicLoop_);
    UnloadSound(sfxMenuClick_);
    UnloadSound(sfxWasted_);
    CloseAudioDevice();
    initialized_ = false;
}

void SoundEngine::UpdateContinuous(const WorldState& world, float dt) {
    // Unlock browser WebAudio on any keypress or mouse click so audio works seamlessly on WebGL2!
    if (GetKeyPressed() != 0 || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
        IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) || world.touch.active) {
        EnsureUnlocked();
    }
    if (!initialized_) return;

    masterVol_ = std::clamp(world.settings.masterVolume, 0.0f, 1.0f);
    musicVol_ = std::clamp(world.settings.musicVolume, 0.0f, 1.0f);
    sfxVol_ = std::clamp(world.settings.sfxVolume, 0.0f, 1.0f);

    float sfxGain = EffectiveSfxVol();
    float musGain = EffectiveMusicVol();

    if (muted_ || masterVol_ <= 0.005f) {
        if (IsSoundPlaying(sfxEngine_)) StopSound(sfxEngine_);
        if (IsSoundPlaying(sfxRoadRoll_)) StopSound(sfxRoadRoll_);
        if (IsSoundPlaying(sfxDrift_)) StopSound(sfxDrift_);
        if (IsSoundPlaying(sfxJetLoop_)) StopSound(sfxJetLoop_);
        if (IsSoundPlaying(sfxJetReverse_)) StopSound(sfxJetReverse_);
        if (IsSoundPlaying(sfxRainLoop_)) StopSound(sfxRainLoop_);
        if (IsSoundPlaying(sfxMusicLoop_)) StopSound(sfxMusicLoop_);
        if (hasActiveMusic_ && musicStreamPlaying_) {
            PauseMusicStream(activeMusic_);
            musicStreamPlaying_ = false;
        }
        return;
    }

    const bool introPlaneLanding = (world.screen == GameScreen::Playing && world.intro.active && world.intro.timer < 9.8f);
    const bool introAutoDrive = (world.screen == GameScreen::Playing && world.intro.active && world.intro.timer >= 9.8f);

    // 1. Kathmandu FM Radio: streams user music from assets/music/ (with Nepali Lo-Fi fallback if folder is empty)
    bool wantMusic = world.settings.radioOn && musGain > 0.01f &&
                     world.screen != GameScreen::Wasted && world.screen != GameScreen::Busted;
    if (wantMusic) {
        float duck = introPlaneLanding ? 0.12f
                     : (introAutoDrive ? 0.28f
                     : (!world.mission.dialogQueue.empty() ? 0.25f
                     : (world.screen == GameScreen::MainMenu ? 0.65f : 0.72f)));

        if (!stations_.empty()) {
            if (IsSoundPlaying(sfxMusicLoop_)) StopSound(sfxMusicLoop_);
            if (!hasActiveMusic_) {
                LoadActiveRadioTrack();
            }
            if (hasActiveMusic_) {
                if (!musicStreamPlaying_) {
                    PlayMusicStream(activeMusic_);
                    musicStreamPlaying_ = true;
                }
                SetMusicVolume(activeMusic_, std::min(1.0f, musGain * duck));
                UpdateMusicStream(activeMusic_);
                float len = GetMusicTimeLength(activeMusic_);
                float played = GetMusicTimePlayed(activeMusic_);
                if ((len > 0.5f && played >= len - 0.12f) || !IsMusicStreamPlaying(activeMusic_)) {
                    NextRadioTrack();
                    if (hasActiveMusic_) {
                        PlayMusicStream(activeMusic_);
                        musicStreamPlaying_ = true;
                        SetMusicVolume(activeMusic_, std::min(1.0f, musGain * duck));
                    }
                }
            }
        } else {
            float fallbackDuck = duck * 0.55f;
            SetSoundVolume(sfxMusicLoop_, musGain * fallbackDuck);
            if (!IsSoundPlaying(sfxMusicLoop_)) {
                PlaySound(sfxMusicLoop_);
            }
        }
    } else {
        if (IsSoundPlaying(sfxMusicLoop_)) StopSound(sfxMusicLoop_);
        if (hasActiveMusic_ && musicStreamPlaying_) {
            PauseMusicStream(activeMusic_);
            musicStreamPlaying_ = false;
        }
    }

    // 2. TIA Intro Cutscene: Airbus A320 Approach Turbofan Roar + Touchdown Tire Screech + Thrust Reversers!
    if (introPlaneLanding) {
        float t = world.intro.timer;
        // Approach turbofan whine & broadband jet wash swells as A320 descends toward Runway 02
        float jetPitch = (t < 4.65f)
                             ? (1.22f - 0.22f * (t / 4.65f))
                             : (0.94f - 0.26f * std::clamp((t - 4.65f) / 5.1f, 0.0f, 1.0f));
        float jetVol = (t < 4.65f)
                           ? (0.50f + 0.46f * std::pow(t / 4.65f, 0.75f))
                           : (0.82f * std::max(0.18f, 1.0f - (t - 4.65f) / 5.3f));
        SetSoundPitch(sfxJetLoop_, jetPitch);
        SetSoundVolume(sfxJetLoop_, std::min(1.0f, sfxGain * jetVol));
        if (!IsSoundPlaying(sfxJetLoop_)) {
            PlaySound(sfxJetLoop_);
        }

        // Exact Runway 02 main-gear touchdown thump + twin rubber tire chirp!
        if (t >= 4.58f && !introTouchdownPlayed_) {
            introTouchdownPlayed_ = true;
            SetSoundPitch(sfxTireScreech_, 1.0f);
            SetSoundVolume(sfxTireScreech_, std::min(1.0f, sfxGain * 1.0f));
            PlaySound(sfxTireScreech_);
        }

        // Heavy Thrust Reverser + Spoiler Deployment roar right after touchdown (4.62s .. 9.78s)!
        if (t >= 4.62f) {
            float revAge = t - 4.62f;
            float revRampIn = std::clamp(revAge / 0.42f, 0.0f, 1.0f);
            float revSpoolDown = (revAge > 2.6f)
                                     ? std::clamp(1.0f - (revAge - 2.6f) / 2.6f, 0.16f, 1.0f)
                                     : 1.0f;
            float revVol = 0.96f * revRampIn * revSpoolDown;
            float revPitch = 1.08f - 0.28f * std::clamp(revAge / 5.0f, 0.0f, 1.0f);
            SetSoundPitch(sfxJetReverse_, revPitch);
            SetSoundVolume(sfxJetReverse_, std::min(1.0f, sfxGain * revVol));
            if (!IsSoundPlaying(sfxJetReverse_)) {
                PlaySound(sfxJetReverse_);
            }
        } else if (IsSoundPlaying(sfxJetReverse_)) {
            StopSound(sfxJetReverse_);
        }
    } else {
        if (IsSoundPlaying(sfxJetLoop_)) StopSound(sfxJetLoop_);
        if (IsSoundPlaying(sfxJetReverse_)) StopSound(sfxJetReverse_);
    }

    // 3. Monsoon Rain Ambience
    if (world.monsoonRain && world.screen == GameScreen::Playing && sfxGain > 0.01f) {
        SetSoundVolume(sfxRainLoop_, sfxGain * 0.44f);
        if (!IsSoundPlaying(sfxRainLoop_)) {
            PlaySound(sfxRainLoop_);
        }
    } else if (IsSoundPlaying(sfxRainLoop_)) {
        StopSound(sfxRainLoop_);
    }

    // 4. Moving Taxi & Vehicle Audio (Maruti 800 3-Cyl Engine + 4-Speed Gearbox + Tire/Asphalt Road Roll + Drift Squeal!)
    bool driving = (world.screen == GameScreen::Playing && (!world.intro.active || introAutoDrive) &&
                    world.player.vehicleIdx >= 0 &&
                    world.player.vehicleIdx < static_cast<int>(world.vehicles.size()));
    if (driving) {
        const Vehicle& v = world.vehicles[world.player.vehicleIdx];
        float absSpeed = std::abs(v.speed);
        float targetSpeedFrac = std::clamp(absSpeed / std::max(1.0f, v.maxSpeed), 0.0f, 1.0f);
        smoothedSpeedFrac_ += (targetSpeedFrac - smoothedSpeedFrac_) * std::min(1.0f, dt * 8.5f);

        float basePitch = 1.0f;
        float engScale = 1.0f;
        if (v.type == VehicleType::PulsarBike) basePitch = 1.48f;
        else if (v.type == VehicleType::Scooter) { basePitch = 1.66f; engScale = 0.78f; }
        else if (v.type == VehicleType::SafaTempo) { basePitch = 1.28f; engScale = 0.44f; }
        else if (v.type == VehicleType::WaterTanker) basePitch = 0.66f;
        else if (v.type == VehicleType::Microbus) basePitch = 0.84f;
        else if (v.type == VehicleType::MarutiTaxi) basePitch = 1.04f;
        else if (v.type == VehicleType::PoliceJeep || v.type == VehicleType::ThugSUV) basePitch = 0.78f;
        else if (v.type == VehicleType::SajhaBus ||
                 v.type == VehicleType::NepalYatayat ||
                 v.type == VehicleType::GoldenBus ||
                 v.type == VehicleType::RiddhiSiddhiBus) basePitch = 0.62f;

        // Authentic 4-speed gearbox RPM sawtooth so acceleration feels alive like a real Maruti 800!
        float rpmFrac = 0.0f;
        if (smoothedSpeedFrac_ < 0.24f) {
            rpmFrac = smoothedSpeedFrac_ / 0.24f;
        } else if (smoothedSpeedFrac_ < 0.50f) {
            rpmFrac = 0.34f + 0.66f * ((smoothedSpeedFrac_ - 0.24f) / 0.26f);
        } else if (smoothedSpeedFrac_ < 0.76f) {
            rpmFrac = 0.42f + 0.58f * ((smoothedSpeedFrac_ - 0.50f) / 0.26f);
        } else {
            rpmFrac = 0.50f + 0.50f * ((smoothedSpeedFrac_ - 0.76f) / 0.24f);
        }

        float engPitch = basePitch * (0.82f + rpmFrac * 0.96f);
        float engVol = (0.38f + smoothedSpeedFrac_ * 0.34f + rpmFrac * 0.14f) * engScale;
        SetSoundPitch(sfxEngine_, engPitch);
        SetSoundVolume(sfxEngine_, std::min(1.0f, sfxGain * engVol));
        if (!IsSoundPlaying(sfxEngine_)) {
            PlaySound(sfxEngine_);
        }

        // Tire-on-asphalt road rolling hum + wind rush whenever the taxi is moving!
        if (absSpeed > 0.6f) {
            float rollVol = std::clamp((absSpeed - 0.6f) / 14.0f, 0.0f, 1.0f) * 0.62f;
            float rollPitch = 0.78f + smoothedSpeedFrac_ * 0.58f;
            SetSoundPitch(sfxRoadRoll_, rollPitch);
            SetSoundVolume(sfxRoadRoll_, std::min(1.0f, sfxGain * rollVol));
            if (!IsSoundPlaying(sfxRoadRoll_)) {
                PlaySound(sfxRoadRoll_);
            }
        } else if (IsSoundPlaying(sfxRoadRoll_)) {
            StopSound(sfxRoadRoll_);
        }

        // Tire screech when drifting / hard cornering
        float latSlip = std::abs(v.lateralVel);
        if (!introAutoDrive && latSlip > 2.2f && absSpeed > 4.0f) {
            float driftVol = std::clamp((latSlip - 2.2f) / 4.5f, 0.0f, 1.0f) * 0.68f;
            SetSoundPitch(sfxDrift_, 0.92f + std::min(0.28f, absSpeed * 0.012f));
            SetSoundVolume(sfxDrift_, std::min(1.0f, sfxGain * driftVol));
            if (!IsSoundPlaying(sfxDrift_)) {
                PlaySound(sfxDrift_);
            }
        } else if (IsSoundPlaying(sfxDrift_)) {
            StopSound(sfxDrift_);
        }
    } else {
        smoothedSpeedFrac_ = 0.0f;
        if (IsSoundPlaying(sfxEngine_)) StopSound(sfxEngine_);
        if (IsSoundPlaying(sfxRoadRoll_)) StopSound(sfxRoadRoll_);
        if (IsSoundPlaying(sfxDrift_)) StopSound(sfxDrift_);
    }

    // 5. Occasional distant Kathmandu traffic honk for street atmosphere!
    if (world.screen == GameScreen::Playing && (!world.intro.active || introAutoDrive) && world.player.wantedStars == 0) {
        ambientHornTimer_ -= dt;
        if (ambientHornTimer_ <= 0.0f) {
            ambientHornTimer_ = introAutoDrive
                                    ? (4.2f + static_cast<float>(GetRandomValue(0, 4)))
                                    : (8.5f + static_cast<float>(GetRandomValue(0, 11)));
            SetSoundPitch(sfxHorn_, 0.84f + static_cast<float>(GetRandomValue(0, 36)) * 0.01f);
            SetSoundVolume(sfxHorn_, sfxGain * 0.26f);
            PlaySound(sfxHorn_);
        }
    }

    // 6. Police siren cycle when wanted stars > 0
    if (world.screen == GameScreen::Playing && world.player.wantedStars > 0) {
        sirenTimer_ -= dt;
        if (sirenTimer_ <= 0.0f) {
            SetSoundVolume(sfxSiren_, sfxGain * 0.55f);
            PlaySound(sfxSiren_);
            sirenTimer_ = 0.82f;
        }
    } else {
        sirenTimer_ = 0.0f;
    }
}

void SoundEngine::PlayPunch() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundVolume(sfxPunch_, EffectiveSfxVol());
        PlaySound(sfxPunch_);
    }
}

void SoundEngine::PlaySlash() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundVolume(sfxSlash_, EffectiveSfxVol());
        PlaySound(sfxSlash_);
    }
}

void SoundEngine::PlayCrash() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundVolume(sfxCrash_, EffectiveSfxVol());
        PlaySound(sfxCrash_);
    }
}

void SoundEngine::PlayExplosion() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundVolume(sfxExplosion_, EffectiveSfxVol());
        PlaySound(sfxExplosion_);
    }
}

void SoundEngine::PlayHorn() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundPitch(sfxHorn_, 1.0f);
        SetSoundVolume(sfxHorn_, std::min(1.0f, EffectiveSfxVol() * 0.90f));
        PlaySound(sfxHorn_);
    }
}

void SoundEngine::PlayMeterChime() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundVolume(sfxMeter_, std::min(1.0f, EffectiveSfxVol() * 0.88f));
        PlaySound(sfxMeter_);
    }
}

void SoundEngine::PlayLoadShedding(bool powerOut) {
    EnsureUnlocked();
    if (!initialized_ || EffectiveSfxVol() <= 0.01f) return;
    SetSoundPitch(sfxPowerCut_, powerOut ? 0.95f : 1.55f);
    SetSoundVolume(sfxPowerCut_, std::min(1.0f, EffectiveSfxVol() * 0.90f));
    PlaySound(sfxPowerCut_);
}

void SoundEngine::PlayMissionPassed() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundVolume(sfxMission_, std::min(1.0f, EffectiveSfxVol() * 0.92f));
        PlaySound(sfxMission_);
    }
}

void SoundEngine::PlayMenuClick() {
    EnsureUnlocked();
    if (initialized_ && EffectiveSfxVol() > 0.01f) {
        SetSoundVolume(sfxMenuClick_, std::min(1.0f, EffectiveSfxVol() * 0.72f));
        PlaySound(sfxMenuClick_);
    }
}

void SoundEngine::PlayWastedBusted(bool busted) {
    EnsureUnlocked();
    if (!initialized_ || EffectiveSfxVol() <= 0.01f) return;
    SetSoundPitch(sfxWasted_, busted ? 1.18f : 0.92f);
    SetSoundVolume(sfxWasted_, std::min(1.0f, EffectiveSfxVol() * 0.96f));
    PlaySound(sfxWasted_);
}

void SoundEngine::ToggleMute() {
    muted_ = !muted_;
    if (muted_ && initialized_) {
        if (IsSoundPlaying(sfxEngine_)) StopSound(sfxEngine_);
        if (IsSoundPlaying(sfxRoadRoll_)) StopSound(sfxRoadRoll_);
        if (IsSoundPlaying(sfxDrift_)) StopSound(sfxDrift_);
        if (IsSoundPlaying(sfxJetLoop_)) StopSound(sfxJetLoop_);
        if (IsSoundPlaying(sfxJetReverse_)) StopSound(sfxJetReverse_);
        if (IsSoundPlaying(sfxRainLoop_)) StopSound(sfxRainLoop_);
        if (IsSoundPlaying(sfxMusicLoop_)) StopSound(sfxMusicLoop_);
        if (hasActiveMusic_ && musicStreamPlaying_) {
            PauseMusicStream(activeMusic_);
            musicStreamPlaying_ = false;
        }
    }
}
