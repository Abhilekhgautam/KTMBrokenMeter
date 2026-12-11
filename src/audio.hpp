#pragma once

#include "types.hpp"
#include <raylib.h>
#include <string>
#include <vector>

struct RadioStation {
    std::string name;
    std::vector<std::string> trackPaths;
    std::vector<std::string> trackTitles;
};

class SoundEngine {
public:
    void Init();
    void Shutdown();
    void UpdateContinuous(const WorldState& world, float dt);

    void PlayPunch();
    void PlaySlash();
    void PlayCrash();
    void PlayExplosion();
    void PlayHorn();
    void PlayMeterChime();
    void PlayLoadShedding(bool powerOut);
    void PlayMissionPassed();
    void PlayMenuClick();
    void PlayWastedBusted(bool busted);
    void EnsureUnlocked();
    void ResetIntroAudio() { introTouchdownPlayed_ = false; }
    void ToggleMute();
    bool IsMuted() const { return muted_; }

    // Custom Folder-Based Kathmandu FM Radio (auto-scans assets/music/ for .mp3/.ogg/.wav/.flac)
    void RescanRadioMusic();
    void NextRadioTrack();
    void NextRadioStation();
    bool HasCustomRadioMusic() const { return !stations_.empty(); }
    int GetRadioStationCount() const { return static_cast<int>(stations_.size()); }
    int GetRadioTrackCount() const;
    std::string GetRadioStationName() const;
    std::string GetRadioTrackName() const;

private:
    float EffectiveSfxVol() const { return muted_ ? 0.0f : (masterVol_ * sfxVol_); }
    float EffectiveMusicVol() const { return muted_ ? 0.0f : (masterVol_ * musicVol_); }
    void UnloadActiveRadioStream();
    bool LoadActiveRadioTrack();

    bool initialized_ = false;
    bool muted_ = false;
    bool introTouchdownPlayed_ = false;
    float sirenTimer_ = 0.0f;
    float ambientHornTimer_ = 5.5f;
    float smoothedSpeedFrac_ = 0.0f;
    float masterVol_ = 0.90f;
    float musicVol_ = 0.50f;
    float sfxVol_ = 0.95f;

    // Streaming custom radio state
    std::vector<RadioStation> stations_;
    int currentStation_ = 0;
    int currentTrack_ = 0;
    Music activeMusic_{};
    bool hasActiveMusic_ = false;
    bool musicStreamPlaying_ = false;

    Sound sfxPunch_{};
    Sound sfxSlash_{};
    Sound sfxCrash_{};
    Sound sfxExplosion_{};
    Sound sfxHorn_{};
    Sound sfxMeter_{};
    Sound sfxPowerCut_{};
    Sound sfxMission_{};
    Sound sfxSiren_{};
    Sound sfxEngine_{};
    Sound sfxRoadRoll_{};
    Sound sfxDrift_{};
    Sound sfxJetLoop_{};
    Sound sfxJetReverse_{};
    Sound sfxTireScreech_{};
    Sound sfxRainLoop_{};
    Sound sfxMusicLoop_{};
    Sound sfxMenuClick_{};
    Sound sfxWasted_{};
};
