#pragma once

#include "types.hpp"
#include <raylib.h>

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

private:
    float EffectiveSfxVol() const { return muted_ ? 0.0f : (masterVol_ * sfxVol_); }
    float EffectiveMusicVol() const { return muted_ ? 0.0f : (masterVol_ * musicVol_); }

    bool initialized_ = false;
    bool muted_ = false;
    bool introTouchdownPlayed_ = false;
    float sirenTimer_ = 0.0f;
    float ambientHornTimer_ = 5.5f;
    float smoothedSpeedFrac_ = 0.0f;
    float masterVol_ = 0.90f;
    float musicVol_ = 0.50f;
    float sfxVol_ = 0.95f;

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
