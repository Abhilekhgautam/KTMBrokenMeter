#include "renderer.hpp"

#include <raymath.h>
#include <rlgl.h>
#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#endif
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

namespace {

std::string ResolveShaderPath(const std::string& relPath) {
#ifdef __EMSCRIPTEN__
    return relPath;
#else
    const std::string prefixes[] = {"", "../", "../../"};
    for (const auto& pre : prefixes) {
        std::string full = pre + relPath;
        if (std::filesystem::exists(full)) return full;
    }
    return relPath;
#endif
}

Shader LoadCompatShader(const char* vsPath, const char* fsPath) {
#ifdef __EMSCRIPTEN__
    auto patchToES3 = [](const char* path) -> std::string {
        if (!path) return {};
        char* raw = LoadFileText(path);
        if (!raw) return {};
        std::string src(raw);
        UnloadFileText(raw);
        const std::string v330 = "#version 330";
        size_t pos = src.find(v330);
        if (pos != std::string::npos) {
            src.replace(pos, v330.size(),
                        "#version 300 es\nprecision highp float;\nprecision highp int;");
        }
        return src;
    };
    std::string vsSrc = patchToES3(vsPath);
    std::string fsSrc = patchToES3(fsPath);
    return LoadShaderFromMemory(vsPath ? vsSrc.c_str() : nullptr,
                                fsPath ? fsSrc.c_str() : nullptr);
#else
    return LoadShader(vsPath, fsPath);
#endif
}

RenderTexture2D CreateShadowMapFBO(int width, int height) {
    RenderTexture2D target{};
    target.id = rlLoadFramebuffer();
    target.texture.width = width;
    target.texture.height = height;

    if (target.id > 0) {
        rlEnableFramebuffer(target.id);
#ifdef __EMSCRIPTEN__
        // WebGL2 requires a sized internal format (GL_DEPTH_COMPONENT24) for depth textures;
        // Raylib 5.5's rlLoadTextureDepth passes unsized GL_DEPTH_COMPONENT on WebGL which causes FBO incomplete.
        GLuint depthTex = 0;
        glGenTextures(1, &depthTex);
        glBindTexture(GL_TEXTURE_2D, depthTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, width, height, 0,
                     GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);
        target.depth.id = depthTex;
#else
        target.depth.id = rlLoadTextureDepth(width, height, false);
#endif
        target.depth.width = width;
        target.depth.height = height;
        target.depth.format = 19; // DEPTH_COMPONENT_24BIT
        target.depth.mipmaps = 1;
        rlFramebufferAttach(target.id, target.depth.id, RL_ATTACHMENT_DEPTH, RL_ATTACHMENT_TEXTURE2D, 0);
#ifdef __EMSCRIPTEN__
        // rlFramebufferAttach unbinds back to FBO 0; re-bind target.id before setting GL_NONE draw buffer!
        rlEnableFramebuffer(target.id);
        GLenum drawNone = GL_NONE;
        glDrawBuffers(1, &drawNone);
#endif
        if (!rlFramebufferComplete(target.id)) {
            std::cerr << "[Renderer] WARNING: Shadowmap FBO incomplete! Falling back to shadowless mode.\n";
            rlDisableFramebuffer();
            rlUnloadFramebuffer(target.id);
            target = {};
            return target;
        }
        rlDisableFramebuffer();
    }
    return target;
}

Vector3 LerpVec3(Vector3 a, Vector3 b, float t) {
    return {
        a.x + (b.x - a.x) * t,
        a.y + (b.y - a.y) * t,
        a.z + (b.z - a.z) * t,
    };
}

Vector3 Blend3(Vector3 dayV, Vector3 duskV, Vector3 nightV, float wDay, float wDusk, float wNight) {
    return {
        dayV.x * wDay + duskV.x * wDusk + nightV.x * wNight,
        dayV.y * wDay + duskV.y * wDusk + nightV.y * wNight,
        dayV.z * wDay + duskV.z * wDusk + nightV.z * wNight,
    };
}

} // namespace

bool WorldRenderer::Init(int screenW, int screenH) {
    std::string worldVS = ResolveShaderPath("assets/shaders/world.vs");
    std::string worldFS = ResolveShaderPath("assets/shaders/world.fs");
    std::string waterVS = ResolveShaderPath("assets/shaders/water.vs");
    std::string waterFS = ResolveShaderPath("assets/shaders/water.fs");
    std::string skyVS = ResolveShaderPath("assets/shaders/sky.vs");
    std::string skyFS = ResolveShaderPath("assets/shaders/sky.fs");
    std::string bloomFS = ResolveShaderPath("assets/shaders/bloom_extract.fs");
    std::string postFS = ResolveShaderPath("assets/shaders/post.fs");

    worldShader_ = LoadCompatShader(worldVS.c_str(), worldFS.c_str());
    waterShader_ = LoadCompatShader(waterVS.c_str(), waterFS.c_str());
    skyShader_ = LoadCompatShader(skyVS.c_str(), skyFS.c_str());
    bloomShader_ = LoadCompatShader(nullptr, bloomFS.c_str());
    postShader_ = LoadCompatShader(nullptr, postFS.c_str());

    if (worldShader_.id == 0 || waterShader_.id == 0 || skyShader_.id == 0 ||
        bloomShader_.id == 0 || postShader_.id == 0) {
        std::cerr << "[Renderer] Failed to load one or more shaders!\n";
        return false;
    }

    worldShader_.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(worldShader_, "matModel");
    worldShader_.locs[SHADER_LOC_MATRIX_NORMAL] = GetShaderLocation(worldShader_, "matNormal");
    worldShader_.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(worldShader_, "viewPos");

    locShadowPass_ = GetShaderLocation(worldShader_, "shadowPass");
    locShadowMap_ = GetShaderLocation(worldShader_, "shadowMap");
    locShadowRes_ = GetShaderLocation(worldShader_, "shadowMapResolution");
    locShadowQuality_ = GetShaderLocation(worldShader_, "shadowQuality");
    locLightVP_ = GetShaderLocation(worldShader_, "lightVP");
    locViewPos_ = GetShaderLocation(worldShader_, "viewPos");
    locSunDir_ = GetShaderLocation(worldShader_, "sunDir");
    locSunColor_ = GetShaderLocation(worldShader_, "sunColor");
    locSkyAmbient_ = GetShaderLocation(worldShader_, "skyAmbient");
    locGroundAmbient_ = GetShaderLocation(worldShader_, "groundAmbient");
    locSkyHorizon_ = GetShaderLocation(worldShader_, "skyHorizonColor");
    locFogColor_ = GetShaderLocation(worldShader_, "fogColor");
    locFogSunColor_ = GetShaderLocation(worldShader_, "fogHorizonSunColor");
    locFogDensity_ = GetShaderLocation(worldShader_, "fogDensity");
    locWorldTime_ = GetShaderLocation(worldShader_, "timeSec");
    locNightFactor_ = GetShaderLocation(worldShader_, "nightFactor");
    locLoadShedding_ = GetShaderLocation(worldShader_, "loadShedding");
    locRainWetness_ = GetShaderLocation(worldShader_, "rainWetness");
    locMatProps_ = GetShaderLocation(worldShader_, "matProps");
    locNumLights_ = GetShaderLocation(worldShader_, "numLights");
    locLightPosRange_ = GetShaderLocation(worldShader_, "lightPosRange");
    locLightColorInt_ = GetShaderLocation(worldShader_, "lightColorInt");

    waterShader_.locs[SHADER_LOC_MATRIX_MODEL] = GetShaderLocation(waterShader_, "matModel");
    waterShader_.locs[SHADER_LOC_MATRIX_NORMAL] = GetShaderLocation(waterShader_, "matNormal");
    waterShader_.locs[SHADER_LOC_VECTOR_VIEW] = GetShaderLocation(waterShader_, "viewPos");

    locWaterShadowMap_ = GetShaderLocation(waterShader_, "shadowMap");
    locWaterShadowRes_ = GetShaderLocation(waterShader_, "shadowMapResolution");
    locWaterShadowQuality_ = GetShaderLocation(waterShader_, "shadowQuality");
    locWaterLightVP_ = GetShaderLocation(waterShader_, "lightVP");
    locWaterViewPos_ = GetShaderLocation(waterShader_, "viewPos");
    locWaterSunDir_ = GetShaderLocation(waterShader_, "sunDir");
    locWaterSunColor_ = GetShaderLocation(waterShader_, "sunColor");
    locWaterSkyAmbient_ = GetShaderLocation(waterShader_, "skyAmbient");
    locWaterGroundAmbient_ = GetShaderLocation(waterShader_, "groundAmbient");
    locWaterSkyHorizon_ = GetShaderLocation(waterShader_, "skyHorizonColor");
    locWaterFogColor_ = GetShaderLocation(waterShader_, "fogColor");
    locWaterFogSunColor_ = GetShaderLocation(waterShader_, "fogHorizonSunColor");
    locWaterFogDensity_ = GetShaderLocation(waterShader_, "fogDensity");
    locWaterTime_ = GetShaderLocation(waterShader_, "timeSec");
    locWaterDayFactor_ = GetShaderLocation(waterShader_, "dayFactor");
    locWaterSunsetFactor_ = GetShaderLocation(waterShader_, "sunsetFactor");
    locWaterNightFactor_ = GetShaderLocation(waterShader_, "nightFactor");
    locWaterLoadShedding_ = GetShaderLocation(waterShader_, "loadShedding");
    locWaterRainWetness_ = GetShaderLocation(waterShader_, "rainWetness");
    locWaterNumLights_ = GetShaderLocation(waterShader_, "numLights");
    locWaterLightPosRange_ = GetShaderLocation(waterShader_, "lightPosRange");
    locWaterLightColorInt_ = GetShaderLocation(waterShader_, "lightColorInt");

    int shadowRes = kShadowRes;
    SetShaderValue(worldShader_, locShadowRes_, &shadowRes, SHADER_UNIFORM_INT);
    SetShaderValue(waterShader_, locWaterShadowRes_, &shadowRes, SHADER_UNIFORM_INT);

    locSkySunDir_ = GetShaderLocation(skyShader_, "sunDir");
    locSkyTime_ = GetShaderLocation(skyShader_, "timeSec");
    locSkyDayFactor_ = GetShaderLocation(skyShader_, "dayFactor");
    locSkySunsetFactor_ = GetShaderLocation(skyShader_, "sunsetFactor");
    locSkyNightFactor_ = GetShaderLocation(skyShader_, "nightFactor");
    locSkyRainWetness_ = GetShaderLocation(skyShader_, "rainWetness");

    locBloomTexel_ = GetShaderLocation(bloomShader_, "texelSize");

    locPostBloomTex_ = GetShaderLocation(postShader_, "bloomTex");
    locPostBloomTexel_ = GetShaderLocation(postShader_, "bloomTexelSize");
    locPostSceneTexel_ = GetShaderLocation(postShader_, "sceneTexelSize");
    locPostBloomEnabled_ = GetShaderLocation(postShader_, "bloomEnabled");
    locPostNightFactor_ = GetShaderLocation(postShader_, "nightFactor");
    locPostLoadShedding_ = GetShaderLocation(postShader_, "loadShedding");
    locPostRainWetness_ = GetShaderLocation(postShader_, "rainWetness");
    locPostDamageFlash_ = GetShaderLocation(postShader_, "damageFlash");

    shadowMap_ = CreateShadowMapFBO(kShadowRes, kShadowRes);
    EnsureSceneTargetSize(screenW, screenH);

    skyCube_ = LoadModelFromMesh(GenMeshCube(2.0f, 2.0f, 2.0f));
    skyCube_.materials[0].shader = skyShader_;

    unitCube_ = LoadModelFromMesh(GenMeshCube(1.0f, 1.0f, 1.0f));
    unitCylinder_ = LoadModelFromMesh(GenMeshCylinder(0.5f, 1.0f, 14));
    unitSphere_ = LoadModelFromMesh(GenMeshSphere(1.0f, 14, 10));
    ApplyWorldShader(unitCube_);
    ApplyWorldShader(unitCylinder_);
    ApplyWorldShader(unitSphere_);

    sunDir_ = Vector3Normalize({-0.68f, 0.34f, -0.65f});
    lightVP_ = MatrixIdentity();
    ready_ = true;
    std::cout << "[Renderer] Initialized KTM Engine 2.6 (GLSL 330 + Animated River/Pond Water Shader + "
              << "Dynamic ToD Sky + Quarter-Res Bloom + " << kShadowRes << "px Shadows).\n";
    return true;
}

void WorldRenderer::Shutdown() {
    if (!ready_) return;
    UnloadModel(skyCube_);
    UnloadModel(unitCube_);
    UnloadModel(unitCylinder_);
    UnloadModel(unitSphere_);
    if (shadowMap_.id > 0) rlUnloadFramebuffer(shadowMap_.id);
    if (sceneTarget_.id > 0) UnloadRenderTexture(sceneTarget_);
    if (bloomTarget_.id > 0) UnloadRenderTexture(bloomTarget_);
    UnloadShader(worldShader_);
    UnloadShader(waterShader_);
    UnloadShader(skyShader_);
    UnloadShader(bloomShader_);
    UnloadShader(postShader_);
    ready_ = false;
}

void WorldRenderer::EnsureSceneTargetSize(int screenW, int screenH) {
    int w = std::max(64, screenW);
    int h = std::max(64, screenH);
    if (w == targetW_ && h == targetH_ && sceneTarget_.id > 0) return;

    if (sceneTarget_.id > 0) UnloadRenderTexture(sceneTarget_);
    if (bloomTarget_.id > 0) UnloadRenderTexture(bloomTarget_);

    sceneTarget_ = LoadRenderTexture(w, h);
    SetTextureFilter(sceneTarget_.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(sceneTarget_.texture, TEXTURE_WRAP_CLAMP);

    int bw = std::max(32, w / 4);
    int bh = std::max(32, h / 4);
    bloomTarget_ = LoadRenderTexture(bw, bh);
    SetTextureFilter(bloomTarget_.texture, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(bloomTarget_.texture, TEXTURE_WRAP_CLAMP);

    targetW_ = w;
    targetH_ = h;
}

void WorldRenderer::ApplyWorldShader(Model& model) const {
    if (!ready_) return;
    for (int i = 0; i < model.materialCount; ++i) {
        model.materials[i].shader = worldShader_;
    }
}

void WorldRenderer::ApplyWaterShader(Model& model) const {
    if (!ready_) return;
    for (int i = 0; i < model.materialCount; ++i) {
        model.materials[i].shader = waterShader_;
    }
}

void WorldRenderer::BindWaterShadowMap() const {
    if (!ready_ || shadowMap_.id == 0) return;
    rlDrawRenderBatchActive();
    rlEnableShader(waterShader_.id);
    int slot = 10;
    rlActiveTextureSlot(slot);
    rlEnableTexture(shadowMap_.depth.id);
    rlSetUniform(locWaterShadowMap_, &slot, SHADER_UNIFORM_INT, 1);
    rlActiveTextureSlot(0);
}

void WorldRenderer::UpdateFrame(const Camera3D& cam, Vector2 /*focusPos*/, float timeSec,
                                float timeOfDayHours, bool loadShedding, bool monsoonRain,
                                int graphicsQuality, float dt,
                                const std::vector<DynamicPointLight>& lights) {
    if (!ready_) return;

    graphicsQuality_ = std::clamp(graphicsQuality, 0, 2);

    float targetLS = loadShedding ? 1.0f : 0.0f;
    loadSheddingBlend_ += (targetLS - loadSheddingBlend_) * std::min(1.0f, 3.8f * dt);

    float targetRain = monsoonRain ? 1.0f : 0.0f;
    rainWetness_ += (targetRain - rainWetness_) * std::min(1.0f, 1.8f * dt);

    // Compute smooth Day / Golden Sunset / Night atmospheric weights from 24h Kathmandu clock
    float hr = std::fmod(timeOfDayHours, 24.0f);
    if (hr < 0.0f) hr += 24.0f;

    float wDay = 0.0f;
    float wSunset = 0.0f;
    float wNight = 0.0f;

    if (hr >= 8.5f && hr <= 15.5f) {
        wDay = 1.0f;
    } else if (hr > 15.5f && hr < 17.5f) {
        float t = (hr - 15.5f) / 2.0f;
        wDay = 1.0f - t;
        wSunset = t;
    } else if (hr >= 17.5f && hr <= 18.4f) {
        wSunset = 1.0f;
    } else if (hr > 18.4f && hr < 20.5f) {
        float t = (hr - 18.4f) / 2.1f;
        wSunset = 1.0f - t;
        wNight = t;
    } else if (hr >= 5.2f && hr < 6.8f) {
        float t = (hr - 5.2f) / 1.6f;
        wNight = 1.0f - t;
        wSunset = t;
    } else if (hr >= 6.8f && hr < 8.5f) {
        float t = (hr - 6.8f) / 1.7f;
        wSunset = 1.0f - t;
        wDay = t;
    } else {
        wNight = 1.0f;
    }

    // Load-Shedding forces dramatic Kathmandu blackout night!
    wDay *= (1.0f - loadSheddingBlend_);
    wSunset *= (1.0f - loadSheddingBlend_);
    wNight = std::clamp(wNight + loadSheddingBlend_ * (1.0f - wNight), 0.0f, 1.0f);

    float wSum = std::max(0.001f, wDay + wSunset + wNight);
    wDay /= wSum;
    wSunset /= wSum;
    wNight /= wSum;
    nightFactor_ = std::clamp(wNight + 0.42f * wSunset, 0.0f, 1.0f);

    // Dynamic orbital sun / moon direction
    // 6:00 sunrise (+X east) -> 12:00 high overhead -> 18:00 sunset (-X west)
    float sunPhase = (hr - 6.0f) / 12.0f * PI;
    Vector3 solarDir;
    if (hr >= 5.2f && hr <= 19.2f) {
        float elev = std::max(0.24f, std::sin(std::clamp(sunPhase, 0.05f, PI - 0.05f)) * 0.88f);
        float horiz = std::cos(std::clamp(sunPhase, 0.05f, PI - 0.05f));
        solarDir = Vector3Normalize({horiz * 0.82f, elev, -0.54f});
    } else {
        solarDir = Vector3Normalize({0.42f, 0.68f, -0.60f}); // Cool Himalayan moonlight
    }
    Vector3 moonDir = Vector3Normalize({0.42f, 0.68f, -0.60f});
    sunDir_ = Vector3Normalize(LerpVec3(solarDir, moonDir, wNight));

    // Lighting palettes for Day, Golden Sunset, Night + Monsoon Rain attenuation (crisp sunlit contrast + warm Kathmandu terracotta bounce!)
    Vector3 sunCol = Blend3({1.44f, 1.34f, 1.18f}, {1.46f, 0.90f, 0.54f}, {0.20f, 0.27f, 0.46f}, wDay, wSunset, wNight);
    Vector3 skyAmb = Blend3({0.46f, 0.59f, 0.79f}, {0.32f, 0.37f, 0.56f}, {0.06f, 0.09f, 0.17f}, wDay, wSunset, wNight);
    Vector3 gndAmb = Blend3({0.38f, 0.32f, 0.26f}, {0.32f, 0.22f, 0.16f}, {0.045f, 0.048f, 0.072f}, wDay, wSunset, wNight);
    Vector3 skyHor = Blend3({0.80f, 0.85f, 0.91f}, {0.96f, 0.55f, 0.30f}, {0.10f, 0.13f, 0.20f}, wDay, wSunset, wNight);
    Vector3 fogCol = Blend3({0.71f, 0.79f, 0.87f}, {0.64f, 0.47f, 0.42f}, {0.06f, 0.08f, 0.13f}, wDay, wSunset, wNight);
    Vector3 fogSun = Blend3({0.98f, 0.92f, 0.80f}, {0.99f, 0.60f, 0.34f}, {0.14f, 0.18f, 0.28f}, wDay, wSunset, wNight);

    // Monsoon storm overcast dampens direct sun and shifts haze to misty Kathmandu slate-blue
    if (rainWetness_ > 0.001f) {
        sunCol = LerpVec3(sunCol, {sunCol.x * 0.45f, sunCol.y * 0.48f, sunCol.z * 0.56f}, rainWetness_);
        Vector3 rainFog = LerpVec3({0.42f, 0.46f, 0.52f}, {0.07f, 0.09f, 0.14f}, wNight);
        fogCol = LerpVec3(fogCol, rainFog, rainWetness_ * 0.78f);
        skyHor = LerpVec3(skyHor, rainFog, rainWetness_ * 0.72f);
    }

    float fogDens = 0.00138f + 0.00055f * wSunset + 0.00145f * wNight + 0.0019f * rainWetness_;

    Vector3 viewPos = cam.position;
    int effectiveShadowQ = (shadowMap_.id > 0) ? graphicsQuality_ : 0;
    SetShaderValue(worldShader_, locShadowQuality_, &effectiveShadowQ, SHADER_UNIFORM_INT);
    SetShaderValue(worldShader_, locViewPos_, &viewPos, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locSunDir_, &sunDir_, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locSunColor_, &sunCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locSkyAmbient_, &skyAmb, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locGroundAmbient_, &gndAmb, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locSkyHorizon_, &skyHor, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locFogColor_, &fogCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locFogSunColor_, &fogSun, SHADER_UNIFORM_VEC3);
    SetShaderValue(worldShader_, locFogDensity_, &fogDens, SHADER_UNIFORM_FLOAT);
    SetShaderValue(worldShader_, locWorldTime_, &timeSec, SHADER_UNIFORM_FLOAT);
    SetShaderValue(worldShader_, locNightFactor_, &nightFactor_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(worldShader_, locLoadShedding_, &loadSheddingBlend_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(worldShader_, locRainWetness_, &rainWetness_, SHADER_UNIFORM_FLOAT);

    // Upload real-time dynamic point lights
    int count = std::min(static_cast<int>(lights.size()), kMaxLights);
    float posRange[kMaxLights * 4] = {};
    float colInt[kMaxLights * 4] = {};
    for (int i = 0; i < count; ++i) {
        posRange[i * 4 + 0] = lights[i].pos.x;
        posRange[i * 4 + 1] = lights[i].pos.y;
        posRange[i * 4 + 2] = lights[i].pos.z;
        posRange[i * 4 + 3] = lights[i].range;

        colInt[i * 4 + 0] = lights[i].color.x;
        colInt[i * 4 + 1] = lights[i].color.y;
        colInt[i * 4 + 2] = lights[i].color.z;
        colInt[i * 4 + 3] = lights[i].intensity;
    }
    SetShaderValue(worldShader_, locNumLights_, &count, SHADER_UNIFORM_INT);
    SetShaderValueV(worldShader_, locLightPosRange_, posRange, SHADER_UNIFORM_VEC4, kMaxLights);
    SetShaderValueV(worldShader_, locLightColorInt_, colInt, SHADER_UNIFORM_VEC4, kMaxLights);

    // Upload synchronized uniforms to the dedicated animated river/pond water shader!
    SetShaderValue(waterShader_, locWaterShadowQuality_, &effectiveShadowQ, SHADER_UNIFORM_INT);
    SetShaderValue(waterShader_, locWaterViewPos_, &viewPos, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterSunDir_, &sunDir_, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterSunColor_, &sunCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterSkyAmbient_, &skyAmb, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterGroundAmbient_, &gndAmb, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterSkyHorizon_, &skyHor, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterFogColor_, &fogCol, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterFogSunColor_, &fogSun, SHADER_UNIFORM_VEC3);
    SetShaderValue(waterShader_, locWaterFogDensity_, &fogDens, SHADER_UNIFORM_FLOAT);
    SetShaderValue(waterShader_, locWaterTime_, &timeSec, SHADER_UNIFORM_FLOAT);
    SetShaderValue(waterShader_, locWaterDayFactor_, &wDay, SHADER_UNIFORM_FLOAT);
    SetShaderValue(waterShader_, locWaterSunsetFactor_, &wSunset, SHADER_UNIFORM_FLOAT);
    SetShaderValue(waterShader_, locWaterNightFactor_, &wNight, SHADER_UNIFORM_FLOAT);
    SetShaderValue(waterShader_, locWaterLoadShedding_, &loadSheddingBlend_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(waterShader_, locWaterRainWetness_, &rainWetness_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(waterShader_, locWaterNumLights_, &count, SHADER_UNIFORM_INT);
    SetShaderValueV(waterShader_, locWaterLightPosRange_, posRange, SHADER_UNIFORM_VEC4, kMaxLights);
    SetShaderValueV(waterShader_, locWaterLightColorInt_, colInt, SHADER_UNIFORM_VEC4, kMaxLights);

    // Update procedural Himalayan sky shader uniforms
    SetShaderValue(skyShader_, locSkySunDir_, &sunDir_, SHADER_UNIFORM_VEC3);
    SetShaderValue(skyShader_, locSkyTime_, &timeSec, SHADER_UNIFORM_FLOAT);
    SetShaderValue(skyShader_, locSkyDayFactor_, &wDay, SHADER_UNIFORM_FLOAT);
    SetShaderValue(skyShader_, locSkySunsetFactor_, &wSunset, SHADER_UNIFORM_FLOAT);
    SetShaderValue(skyShader_, locSkyNightFactor_, &wNight, SHADER_UNIFORM_FLOAT);
    SetShaderValue(skyShader_, locSkyRainWetness_, &rainWetness_, SHADER_UNIFORM_FLOAT);
}

void WorldRenderer::BeginShadowPass(Vector2 focusPos, float focusY) {
    if (!ready_ || graphicsQuality_ <= 0 || shadowMap_.id == 0) return;

    float snap = 1.0f;
    float sx = std::floor(focusPos.x / snap) * snap;
    float sy = std::floor(focusY / snap) * snap;
    float sz = std::floor(focusPos.y / snap) * snap;

    Camera3D lightCam{};
    lightCam.target = {sx, sy, sz};
    lightCam.position = {
        sx + sunDir_.x * 160.0f,
        sy + sunDir_.y * 160.0f,
        sz + sunDir_.z * 160.0f,
    };
    lightCam.up = {0.0f, 1.0f, 0.0f};
    lightCam.fovy = 84.0f;
    lightCam.projection = CAMERA_ORTHOGRAPHIC;

    // Unbind shadowmap from sampler slot 10 before rendering into shadowMap_ FBO
    // (WebGL2 strictly rejects any draw when an FBO attachment is still bound to an active texture unit!)
    rlActiveTextureSlot(10);
    rlDisableTexture();
    rlActiveTextureSlot(0);

    int passFlag = 1;
    SetShaderValue(worldShader_, locShadowPass_, &passFlag, SHADER_UNIFORM_INT);

    BeginTextureMode(shadowMap_);
    ClearBackground(WHITE);
    BeginMode3D(lightCam);
    Matrix lightView = rlGetMatrixModelview();
    Matrix lightProj = rlGetMatrixProjection();
    lightVP_ = MatrixMultiply(lightView, lightProj);
}

void WorldRenderer::EndShadowPass() {
    if (!ready_ || graphicsQuality_ <= 0 || shadowMap_.id == 0) return;
    EndMode3D();
    EndTextureMode();

    int passFlag = 0;
    SetShaderValue(worldShader_, locShadowPass_, &passFlag, SHADER_UNIFORM_INT);
    SetShaderValueMatrix(worldShader_, locLightVP_, lightVP_);
    SetShaderValueMatrix(waterShader_, locWaterLightVP_, lightVP_);
}

void WorldRenderer::BeginScenePass(const Camera3D& cam) {
    if (!ready_) return;

    BeginTextureMode(sceneTarget_);
    ClearBackground(Color{16, 18, 26, 255});

    if (shadowMap_.id > 0) {
        int slot = 10;
        rlActiveTextureSlot(slot);
        rlEnableTexture(shadowMap_.depth.id);
        rlEnableShader(worldShader_.id);
        rlSetUniform(locShadowMap_, &slot, SHADER_UNIFORM_INT, 1);
        rlEnableShader(waterShader_.id);
        rlSetUniform(locWaterShadowMap_, &slot, SHADER_UNIFORM_INT, 1);
        rlActiveTextureSlot(0);
    }

    BeginMode3D(cam);
    DrawSkyDome(cam);
}

void WorldRenderer::DrawSkyDome(const Camera3D& cam) const {
    if (!ready_) return;
    rlDrawRenderBatchActive();
    rlDisableBackfaceCulling();
    rlDisableDepthMask();
    DrawModel(skyCube_, cam.position, 420.0f, WHITE);
    rlDrawRenderBatchActive();
    rlEnableDepthMask();
    rlEnableBackfaceCulling();
}

void WorldRenderer::DrawRainStreaks3D(const Camera3D& cam, float timeSec) const {
    if (rainWetness_ < 0.05f) return;

    int count = (graphicsQuality_ >= 2) ? 240 : (graphicsQuality_ == 1 ? 150 : 90);
    unsigned char alpha = static_cast<unsigned char>(std::clamp(rainWetness_ * 125.0f, 0.0f, 130.0f));
    Color rainCol = Color{186, 208, 232, alpha};

    // Anchor falling monsoon rain volume cleanly around the camera forward frustum
    Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
    Vector3 anchor{
        cam.position.x + fwd.x * 14.0f,
        cam.position.y,
        cam.position.z + fwd.z * 14.0f,
    };

    for (int i = 0; i < count; ++i) {
        // Deterministic pseudo-random world-space raindrop column wrapped around anchor
        float h1 = std::fmod(std::sin(i * 12.9898f) * 43758.5453f, 1.0f);
        float h2 = std::fmod(std::sin(i * 78.233f) * 23421.631f, 1.0f);
        float h3 = std::fmod(std::sin(i * 39.425f) * 19283.127f, 1.0f);
        if (h1 < 0.0f) h1 += 1.0f;
        if (h2 < 0.0f) h2 += 1.0f;
        if (h3 < 0.0f) h3 += 1.0f;

        float rx = anchor.x + (h1 - 0.5f) * 34.0f;
        float rz = anchor.z + (h2 - 0.5f) * 34.0f;
        float fallSpeed = 24.0f + h3 * 10.0f;
        float ry = 22.0f - std::fmod(timeSec * fallSpeed + h3 * 22.0f, 22.0f);

        Vector3 top{rx + 0.14f, ry + 1.05f, rz + 0.08f};
        Vector3 bot{rx, ry, rz};
        DrawLine3D(top, bot, rainCol);
    }
}

void WorldRenderer::EndScenePass() {
    if (!ready_) return;
    EndMode3D();
    EndTextureMode();
    rlActiveTextureSlot(10);
    rlDisableTexture();
    rlActiveTextureSlot(0);
}

void WorldRenderer::DrawPostProcessedToScreen(float damageFlash) const {
    if (!ready_) return;

    bool doBloom = (graphicsQuality_ >= 1);
    if (doBloom) {
        // Ensure bloomTarget_.texture is not still bound on slot 1 from the previous frame's post pass
        rlActiveTextureSlot(1);
        rlDisableTexture();
        rlActiveTextureSlot(0);

        // Ultra-fast Quarter-Res HDR Bright Extract + 5-tap Kawase Blur Pass!
        float texel[2] = {1.0f / static_cast<float>(targetW_), 1.0f / static_cast<float>(targetH_)};
        SetShaderValue(bloomShader_, locBloomTexel_, texel, SHADER_UNIFORM_VEC2);

        BeginTextureMode(bloomTarget_);
        ClearBackground(BLACK);
        BeginShaderMode(bloomShader_);
        Rectangle src{0.0f, 0.0f, static_cast<float>(sceneTarget_.texture.width),
                      -static_cast<float>(sceneTarget_.texture.height)};
        Rectangle dst{0.0f, 0.0f, static_cast<float>(bloomTarget_.texture.width),
                      static_cast<float>(bloomTarget_.texture.height)};
        DrawTexturePro(sceneTarget_.texture, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
        EndShaderMode();
        EndTextureMode();
    }

    // Final Composite Pass: Scene + CAS Sharpening + Upsampled Quarter-Res Bloom + ACES Tone Map + Color Grade!
    float bloomTexel[2] = {
        1.0f / static_cast<float>(bloomTarget_.texture.width),
        1.0f / static_cast<float>(bloomTarget_.texture.height),
    };
    float sceneTexel[2] = {
        1.0f / static_cast<float>(std::max(1, targetW_)),
        1.0f / static_cast<float>(std::max(1, targetH_)),
    };
    float bloomFlag = doBloom ? 1.0f : 0.0f;
    SetShaderValue(postShader_, locPostBloomTexel_, bloomTexel, SHADER_UNIFORM_VEC2);
    SetShaderValue(postShader_, locPostSceneTexel_, sceneTexel, SHADER_UNIFORM_VEC2);
    SetShaderValue(postShader_, locPostBloomEnabled_, &bloomFlag, SHADER_UNIFORM_FLOAT);
    SetShaderValue(postShader_, locPostNightFactor_, &nightFactor_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(postShader_, locPostLoadShedding_, &loadSheddingBlend_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(postShader_, locPostRainWetness_, &rainWetness_, SHADER_UNIFORM_FLOAT);
    SetShaderValue(postShader_, locPostDamageFlash_, &damageFlash, SHADER_UNIFORM_FLOAT);

    BeginShaderMode(postShader_);
    SetShaderValueTexture(postShader_, locPostBloomTex_, bloomTarget_.texture);
    Rectangle src{0.0f, 0.0f, static_cast<float>(sceneTarget_.texture.width),
                  -static_cast<float>(sceneTarget_.texture.height)};
    Rectangle dst{0.0f, 0.0f, static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight())};
    DrawTexturePro(sceneTarget_.texture, src, dst, {0.0f, 0.0f}, 0.0f, WHITE);
    EndShaderMode();
    rlActiveTextureSlot(1);
    rlDisableTexture();
    rlActiveTextureSlot(0);
    rlDisableTexture();
}

void WorldRenderer::SetMaterialProps(float roughness, float specStrength,
                                     int emissiveMode, bool vertexAlphaEmissive) const {
    if (!ready_) return;
    float props[4] = {
        roughness,
        specStrength,
        static_cast<float>(emissiveMode),
        vertexAlphaEmissive ? 1.0f : 0.0f,
    };
    SetShaderValue(worldShader_, locMatProps_, props, SHADER_UNIFORM_VEC4);
}

void WorldRenderer::DrawLitBox(Vector3 pos, Vector3 size, Color col) const {
    DrawModelEx(unitCube_, pos, {0.0f, 1.0f, 0.0f}, 0.0f, size, col);
}

void WorldRenderer::DrawLitBoxRotated(Vector3 pos, Vector3 size, Vector3 axis, float angleDeg, Color col) const {
    DrawModelEx(unitCube_, pos, axis, angleDeg, size, col);
}

void WorldRenderer::DrawLitCylinder(Vector3 pos, float radius, float height, Color col) const {
    DrawModelEx(unitCylinder_, {pos.x, pos.y - height * 0.5f, pos.z},
                {0.0f, 1.0f, 0.0f}, 0.0f, {radius * 2.0f, height, radius * 2.0f}, col);
}

void WorldRenderer::DrawLitSphere(Vector3 pos, float radius, Color col) const {
    DrawModelEx(unitSphere_, pos, {0.0f, 1.0f, 0.0f}, 0.0f, {radius, radius, radius}, col);
}
