#pragma once

#include "renderer.hpp"
#include "types.hpp"
#include <raylib.h>
#include <array>
#include <string>

enum class CharacterModelId {
    Bikram = 0, // Hoodie + jeans urban protagonist
    Goon = 1,   // Leather-jacket street thug / loan shark goon
    Woman = 2,  // Kathmandu civilian pedestrian
    Maya = 3,   // Suit / blazer ally & business pedestrian
    Count = 4
};

struct CharacterRig {
    Model model{};
    ModelAnimation* anims = nullptr;
    int animCount = 0;
    int animIdle = 0;
    int animWalk = 0;
    int animRun = 0;
    int animPunch = 0;
    float scale = 1.0f;
    float yOffset = 0.0f;
    float yawOffsetDeg = 0.0f;
    bool loaded = false;
};

struct VehicleModelSpec {
    Model model{};
    Vector3 centerOffset{0.0f, 0.0f, 0.0f}; // Model-space shift before scaling so base sits at y=0, centered XZ
    float scale = 1.0f;
    float yawOffsetDeg = 0.0f;              // Rotates model forward axis to +Z
    float pitchOffsetDeg = 0.0f;            // Optional corrective pitch for Z-up exports
    bool loaded = false;
};

struct GameAssets {
    // 10 real sculpted & textured .glb vehicle models indexed by static_cast<int>(VehicleType)
    std::array<VehicleModelSpec, 10> vehicles{};

    // 4 real rigged & animated skeletal human character .glb models
    mutable std::array<CharacterRig, static_cast<int>(CharacterModelId::Count)> characters{};

    // Iconic Kathmandu .glb landmark models (Full Ring Road & Inner Valley!)
    Model sansadBhawan{};
    Model civilHospital{};
    Model singhaDurbar{};
    Model narayanhitiPalace{};
    Model maitigharMandala{};
    Model sajanGarage{};
    Model thamelArch{};
    Model dharahara{};
    Model ghantaghar{};
    Model asanTemple{};
    Model boudhanath{};
    Model swayambhunath{};
    Model baneshworAkashePul{};
    Model everestHotel{};
    Model eyeplexMall{};
    Model baneshworTrafficBooth{};
    Model bijulibazarBridge{};
    Model tiaTerminal{};
    Model tiaNamasteGate{};
    Model nepalPlane{};
    Model kalankiUnderpass{};
    Model sansadGuardBooth{};

    // Sculpted street prop .glb models
    Model streetLamp{};
    Model ktmTree{};
    Model bandaBarricade{};

    bool hasSansadBhawan = false;
    bool hasCivilHospital = false;
    bool hasSinghaDurbar = false;
    bool hasNarayanhitiPalace = false;
    bool hasMaitigharMandala = false;
    bool hasSajanGarage = false;
    bool hasThamelArch = false;
    bool hasDharahara = false;
    bool hasGhantaghar = false;
    bool hasAsanTemple = false;
    bool hasBoudhanath = false;
    bool hasSwayambhunath = false;
    bool hasBaneshworAkashePul = false;
    bool hasEverestHotel = false;
    bool hasEyeplexMall = false;
    bool hasBaneshworTrafficBooth = false;
    bool hasBijulibazarBridge = false;
    bool hasTiaTerminal = false;
    bool hasTiaNamasteGate = false;
    bool hasNepalPlane = false;
    bool hasKalankiUnderpass = false;
    bool hasSansadGuardBooth = false;
    bool hasStreetLamp = false;
    bool hasKtmTree = false;
    bool hasBandaBarricade = false;

    // High-res mipmapped photographic Poly Haven CC0 + Kathmandu architectural textures
    Texture2D facadeLitTex{};   // 512x512 Real photo red brick + glowing Kathmandu balconies & windows
    Texture2D facadeDarkTex{};  // 512x512 Load-shedding photo brick facade (sparse inverter glow)
    Texture2D shopfrontTex{};   // 512x256 Nepali rolling metal shutters + lit tea/kirana shops
    Texture2D roadTex{};        // 1K Poly Haven real weathered photographic asphalt
    Texture2D roofTex{};        // 1K Poly Haven real rough plaster/concrete rooftop
    Texture2D groundTex{};      // 1K Poly Haven real urban concrete pavement
    Texture2D billboardTex{};   // 512x512 2x2 Nepali commercial street billboard atlas
    bool loaded = false;

    void Load(const WorldRenderer& renderer);
    void Unload();

    const VehicleModelSpec* GetVehicleSpec(VehicleType type) const;
    CharacterRig* GetCharacterRig(CharacterModelId id) const;
};

// Exact 4x4 matrix-inverse CPU skinning (fixes Raylib 5.5 non-unit bone scale & normal-translation bugs)
void SkinCharacterModel(Model& model, const ModelAnimation& anim, int frame);
