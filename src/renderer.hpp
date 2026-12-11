#pragma once

#include <raylib.h>
#include <vector>

struct DynamicPointLight {
    Vector3 pos{0, 0, 0};
    float range = 14.0f;
    Vector3 color{1.0f, 0.9f, 0.7f};
    float intensity = 1.0f;
};

class WorldRenderer {
public:
    static constexpr int kShadowRes = 2048;
    static constexpr int kMaxLights = 8;

    bool Init(int screenW, int screenH);
    void Shutdown();

    // Recreates scene + quarter-res bloom FBOs cleanly if window is resized
    void EnsureSceneTargetSize(int screenW, int screenH);

    // Assigns our real-time PBR + shadow + wet-reflection shader to every material on a Model
    void ApplyWorldShader(Model& model) const;

    // Assigns our dedicated animated river & pond water shader to every material on a Model
    void ApplyWaterShader(Model& model) const;

    // Binds the active shadow map texture to waterShader_ before drawing water chunks
    void BindWaterShadowMap() const;

    // Updates dynamic sun/moon arc, day/sunset/night atmosphere, monsoon wetness & point lights
    void UpdateFrame(const Camera3D& cam, Vector2 focusPos, float timeSec,
                     float timeOfDayHours, bool loadShedding, bool monsoonRain,
                     int graphicsQuality, float dt,
                     const std::vector<DynamicPointLight>& lights);

    // Shadow Map Pass (skipped automatically in LOW graphics preset)
    void BeginShadowPass(Vector2 focusPos, float focusY = 0.0f);
    void EndShadowPass();

    // Main 3D Scene Pass (renders into offscreen scene FBO)
    void BeginScenePass(const Camera3D& cam);
    void DrawSkyDome(const Camera3D& cam) const;
    void DrawRainStreaks3D(const Camera3D& cam, float timeSec) const;
    void EndScenePass();

    // Quarter-Res Bloom Pre-Pass + ACES Filmic Tone Mapping + Color Grade -> screen
    void DrawPostProcessedToScreen(float damageFlash) const;

    // Material property presets:
    // roughness (0.06..1.0), specStrength (0.0..1.0),
    // emissiveMode: 0 = none, 1 = window glow, 2 = backlit Nepali billboard
    void SetMaterialProps(float roughness, float specStrength,
                          int emissiveMode = 0, bool vertexAlphaEmissive = true) const;

    // Lit & shadow-casting primitive helpers for articulated characters & street props
    void DrawLitBox(Vector3 pos, Vector3 size, Color col) const;
    void DrawLitBoxRotated(Vector3 pos, Vector3 size, Vector3 axis, float angleDeg, Color col) const;
    void DrawLitCylinder(Vector3 pos, float radius, float height, Color col) const;
    void DrawLitSphere(Vector3 pos, float radius, Color col) const;

    const Shader& GetWorldShader() const { return worldShader_; }
    const Shader& GetWaterShader() const { return waterShader_; }
    float GetLoadSheddingBlend() const { return loadSheddingBlend_; }
    float GetNightFactor() const { return nightFactor_; }
    float GetRainWetness() const { return rainWetness_; }
    int GetGraphicsQuality() const { return graphicsQuality_; }
    bool IsReady() const { return ready_; }

private:
    Shader worldShader_{};
    Shader waterShader_{};
    Shader skyShader_{};
    Shader bloomShader_{};
    Shader postShader_{};

    RenderTexture2D shadowMap_{};
    RenderTexture2D sceneTarget_{};
    RenderTexture2D bloomTarget_{};
    int targetW_ = 0;
    int targetH_ = 0;

    Model skyCube_{};
    Model unitCube_{};
    Model unitCylinder_{};
    Model unitSphere_{};

    // World shader uniform locations
    int locShadowPass_ = -1;
    int locShadowMap_ = -1;
    int locShadowRes_ = -1;
    int locShadowQuality_ = -1;
    int locLightVP_ = -1;
    int locViewPos_ = -1;
    int locSunDir_ = -1;
    int locSunColor_ = -1;
    int locSkyAmbient_ = -1;
    int locGroundAmbient_ = -1;
    int locSkyHorizon_ = -1;
    int locFogColor_ = -1;
    int locFogSunColor_ = -1;
    int locFogDensity_ = -1;
    int locWorldTime_ = -1;
    int locNightFactor_ = -1;
    int locLoadShedding_ = -1;
    int locRainWetness_ = -1;
    int locMatProps_ = -1;
    int locNumLights_ = -1;
    int locLightPosRange_ = -1;
    int locLightColorInt_ = -1;

    // Dedicated water shader uniform locations
    int locWaterShadowMap_ = -1;
    int locWaterShadowRes_ = -1;
    int locWaterShadowQuality_ = -1;
    int locWaterLightVP_ = -1;
    int locWaterViewPos_ = -1;
    int locWaterSunDir_ = -1;
    int locWaterSunColor_ = -1;
    int locWaterSkyAmbient_ = -1;
    int locWaterGroundAmbient_ = -1;
    int locWaterSkyHorizon_ = -1;
    int locWaterFogColor_ = -1;
    int locWaterFogSunColor_ = -1;
    int locWaterFogDensity_ = -1;
    int locWaterTime_ = -1;
    int locWaterDayFactor_ = -1;
    int locWaterSunsetFactor_ = -1;
    int locWaterNightFactor_ = -1;
    int locWaterLoadShedding_ = -1;
    int locWaterRainWetness_ = -1;
    int locWaterNumLights_ = -1;
    int locWaterLightPosRange_ = -1;
    int locWaterLightColorInt_ = -1;

    // Sky shader uniform locations
    int locSkySunDir_ = -1;
    int locSkyTime_ = -1;
    int locSkyDayFactor_ = -1;
    int locSkySunsetFactor_ = -1;
    int locSkyNightFactor_ = -1;
    int locSkyRainWetness_ = -1;

    // Bloom extract uniform locations
    int locBloomTexel_ = -1;

    // Post-process uniform locations
    int locPostBloomTex_ = -1;
    int locPostBloomTexel_ = -1;
    int locPostSceneTexel_ = -1;
    int locPostBloomEnabled_ = -1;
    int locPostNightFactor_ = -1;
    int locPostLoadShedding_ = -1;
    int locPostRainWetness_ = -1;
    int locPostDamageFlash_ = -1;

    Matrix lightVP_{};
    Vector3 sunDir_{-0.65f, 0.34f, -0.68f};
    float loadSheddingBlend_ = 0.0f;
    float rainWetness_ = 0.0f;
    float nightFactor_ = 0.45f;
    int graphicsQuality_ = 2; // 0 = LOW, 1 = MED, 2 = HIGH
    bool ready_ = false;
};
