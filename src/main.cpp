#include "assets.hpp"
#include "audio.hpp"
#include "city_map.hpp"
#include "hud.hpp"
#include "mission.hpp"
#include "player.hpp"
#include "renderer.hpp"
#include "save.hpp"
#include "types.hpp"
#include "vehicle.hpp"

#include <raylib.h>
#include <rlgl.h>
#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

namespace {

float WrapAngle(float a) {
    while (a > PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}

float LerpAngle(float current, float target, float t) {
    float diff = WrapAngle(target - current);
    return WrapAngle(current + diff * std::clamp(t, 0.0f, 1.0f));
}

std::string FindMapPath() {
#ifdef __EMSCRIPTEN__
    return "assets/maps/act1_kathmandu.json";
#else
    const std::string candidates[] = {
        "assets/maps/act1_kathmandu.json",
        "../assets/maps/act1_kathmandu.json",
        "../../assets/maps/act1_kathmandu.json",
    };
    for (const auto& p : candidates) {
        if (std::filesystem::exists(p)) return p;
    }
    return "assets/maps/act1_kathmandu.json";
#endif
}

void QuickVisitLandmark(WorldState& world, const CityMap& city, SoundEngine& audio,
                        const std::string& landmarkId, const std::string& banner) {
    Vector2 lmPos = city.GetLandmarkPos(landmarkId);
    Vector2 roadPos = city.FindNearestRoadPoint(lmPos, true);

    // Hero landmarks have cleared ceremonial plazas — place player directly in front facing the monument!
    if (landmarkId == "singha_durbar") {
        // Stand right in Singha Durbar West Gate Chowk (Ramshah Path x Prithvi Path) facing East toward
        // the Main West Gate, armed guards, Nepali flag masts & historic white Rana palace behind!
        float yawRad = -101.47f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        auto sdW = [&](float lx, float lz) -> Vector2 {
            float sx = lx * 1.05f, sz = lz * 1.05f;
            return {lmPos.x + sx * c + sz * s, lmPos.y - sx * s + sz * c};
        };
        roadPos = sdW(0.0f, 54.0f);
        lmPos = sdW(0.0f, 20.0f);
    } else if (landmarkId == "narayanhiti") {
        // Sit right at the north end of Durbar Marg / Narayanhiti South Gate Junction looking straight through the Royal Gate at the Palace!
        roadPos = {-1771.5f, -2735.0f};
        lmPos = {-1756.0f, -2852.0f};
    } else if (landmarkId == "durbar_marg") {
        // Mid-Durbar Marg facing North-Northeast so Narayanhiti Palace & its golden pagoda tower loom straight ahead!
        roadPos = {-1794.0f, -2540.0f};
        lmPos = {-1756.0f, -2852.0f};
    } else if (landmarkId == "nagpokhari") {
        roadPos = {-1148.0f, -2748.0f};
    } else if (landmarkId == "naxal_bhagwati") {
        // Real Naxal Bhagwati Chowk (Bhagwati Marg x Thirbam Sadak 3) facing NE toward Naxal Bhagwati Mandir!
        roadPos = {-703.0f, -2679.6f};
    } else if (landmarkId == "kamalpokhari") {
        roadPos = {-944.0f, -2482.0f};
    } else if (landmarkId == "fun_park") {
        roadPos = {-1715.0f, -1488.0f};
    } else if (landmarkId == "shahid_gate") {
        // Kanti Path / Bhadrakali approach facing Shahid Gate Martyrs Memorial Arch!
        roadPos = {-2012.0f, -1225.0f};
        lmPos = {-2052.8f, -1236.6f};
    } else if (landmarkId == "dashrath_stadium") {
        // Tripureshwor / Kanti Path right outside Dashrath Rangasala Stadium looking East at the arena!
        roadPos = {-2146.0f, -736.0f};
        lmPos = {-2062.1f, -731.5f};
    } else if (landmarkId == "tripureshwor") {
        // Tripureshwor Chowk looking North-East toward Dashrath Stadium & Thapathali corridor!
        roadPos = {-2154.0f, -604.0f};
        lmPos = {-2062.1f, -731.5f};
    } else if (landmarkId == "thapathali") {
        // Thapathali Chowk facing North-East up Thapathali Sadak toward Maitighar Mandala!
        roadPos = {-1792.0f, -286.0f};
        lmPos = {-1517.0f, -673.0f};
    } else if (landmarkId == "teku") {
        roadPos = {-3085.8f, -762.5f};
        lmPos = {-3566.8f, -1115.0f};
    } else if (landmarkId == "kalimati") {
        // Kalimati Chowk facing West toward Kalanki & South toward Kuleshwor/Balkhu!
        roadPos = {-3566.8f, -1115.0f};
        lmPos = {-3850.0f, -1100.0f};
    } else if (landmarkId == "kuleshwor") {
        roadPos = {-3610.8f, -271.1f};
        lmPos = {-3780.0f, 350.0f};
    } else if (landmarkId == "ratna_park") {
        // Bhotahity / Ratna Park ring road looking East under the Shanti Batika Akashe Pul!
        roadPos = {-2116.0f, -2038.0f};
        lmPos = {-2040.0f, -2016.0f};
    } else if (landmarkId == "sansad_bhawan") {
        roadPos = {lmPos.x - 16.0f, lmPos.y + 68.0f};
    } else if (landmarkId == "everest_hotel") {
        roadPos = {lmPos.x - 10.0f, lmPos.y + 52.0f};
    } else if (landmarkId == "eyeplex_mall") {
        roadPos = {lmPos.x - 42.0f, lmPos.y + 10.0f};
    } else if (landmarkId == "baneshwor_plaza") {
        roadPos = {lmPos.x + 40.0f, lmPos.y + 10.0f};
    } else if (landmarkId == "akashe_pul") {
        roadPos = {lmPos.x + 36.0f, lmPos.y + 12.0f};
    } else if (landmarkId == "civil_hospital") {
        roadPos = {lmPos.x - 6.0f, lmPos.y + 28.0f};
    } else if (landmarkId == "maitighar") {
        // Sit right on the wide circular Maitighar Mandala roundabout road facing the central Mandala island!
        roadPos = {lmPos.x + 31.0f, lmPos.y + 12.0f};
    } else if (landmarkId == "dharahara") {
        roadPos = {lmPos.x + 8.0f, lmPos.y + 30.0f};
    } else if (landmarkId == "boudhanath") {
        roadPos = {lmPos.x - 6.0f, lmPos.y + 42.0f};
    } else if (landmarkId == "swayambhunath") {
        roadPos = {lmPos.x + 14.0f, lmPos.y + 78.0f};
    } else if (landmarkId == "patan_durbar" || landmarkId == "basantapur" || landmarkId == "pashupatinath") {
        roadPos = {lmPos.x - 6.0f, lmPos.y + 22.0f};
    } else if (landmarkId == "ghantaghar") {
        // Durbar Marg / Tri-Chandra Road facing NE straight at Ghantaghar Clock Tower beside Rani Pokhari!
        roadPos = {-1894.0f, -2098.0f};
    } else if (landmarkId == "bijulibazar_bridge") {
        roadPos = {lmPos.x + 40.0f, lmPos.y + 22.0f};
    } else if (landmarkId == "koteshwor_akashe_pul") {
        roadPos = {lmPos.x + 4.0f, lmPos.y + 38.0f};
    } else if (landmarkId == "kalanki_underpass") {
        roadPos = {lmPos.x + 3.0f, lmPos.y + 52.0f};
    } else if (landmarkId == "airport") {
        roadPos = {lmPos.x + 114.0f, lmPos.y + 84.0f};
        lmPos = {lmPos.x + 18.0f, lmPos.y + 18.0f};
    } else if (landmarkId == "namaste_gate") {
        // Driver's-eye approach exiting TIA Arrivals down the Airport Access Boulevard toward the Golden Namaste Gate!
        lmPos = {1952.0f, -928.1f};
        roadPos = {1986.0f, -927.3f};
    } else if (landmarkId == "sansad_gate") {
        lmPos = {78.5f, 18.5f};
        roadPos = {78.0f, 38.0f};
    } else if (landmarkId == "gwarko") {
        // Approach from Imadol/Mangalbazar crossroad facing the 4-lane Gwarko Chowk Ring Road Flyover!
        lmPos = {-360.2f, 2406.4f};
        roadPos = {-328.0f, 2428.0f};
    }

    for (int i = 0; i < static_cast<int>(world.vehicles.size()); ++i) {
        if (i == world.player.vehicleIdx) continue;
        float d = std::hypot(world.vehicles[i].pos.x - roadPos.x, world.vehicles[i].pos.y - roadPos.y);
        if (d < 6.0f) {
            roadPos.x += 7.5f;
            break;
        }
    }
    if (world.player.vehicleIdx >= 0 && world.player.vehicleIdx < static_cast<int>(world.vehicles.size())) {
        Vehicle& v = world.vehicles[world.player.vehicleIdx];
        v.pos = roadPos;
        v.speed = 0.0f;
        v.lateralVel = 0.0f;
        v.onFlyover = false;
        city.ResolveCircleCollision(v.pos, v.width * 0.6f, nullptr, v.onFlyover);
        world.player.pos = v.pos;
        world.player.onFlyover = v.onFlyover;
    } else {
        world.player.pos = roadPos;
        world.player.onFlyover = false;
        city.ResolveCircleCollision(world.player.pos, 0.6f, nullptr, world.player.onFlyover);
    }
    float dx = lmPos.x - world.player.pos.x;
    float dz = lmPos.y - world.player.pos.y;
    if (std::hypot(dx, dz) > 2.0f) {
        world.cameraYaw = std::atan2(dx, dz);
        world.player.heading = world.cameraYaw;
        if ((landmarkId == "namaste_gate" || landmarkId == "gwarko") && world.player.vehicleIdx >= 0 &&
            world.player.vehicleIdx < static_cast<int>(world.vehicles.size())) {
            world.vehicles[world.player.vehicleIdx].heading = world.cameraYaw;
        }
    }
    if (landmarkId == "dharahara") {
        world.cameraPitch = -0.22f;
    } else if (landmarkId == "boudhanath") {
        world.cameraPitch = -0.18f;
    } else if (landmarkId == "everest_hotel" || landmarkId == "eyeplex_mall" || landmarkId == "baneshwor_plaza") {
        world.cameraPitch = -0.14f;
    } else if (landmarkId == "swayambhunath" || landmarkId == "sansad_bhawan" || landmarkId == "airport") {
        world.cameraPitch = -0.06f;
    } else if (landmarkId == "namaste_gate") {
        world.cameraPitch = -0.08f;
    } else if (landmarkId == "bijulibazar_bridge" || landmarkId == "koteshwor_akashe_pul" ||
               landmarkId == "kalanki_underpass" || landmarkId == "gwarko") {
        world.cameraPitch = -0.02f;
    } else if (landmarkId == "singha_durbar") {
        world.cameraPitch = 0.05f;
    } else if (landmarkId == "sansad_gate") {
        world.cameraPitch = 0.06f;
    } else {
        world.cameraPitch = 0.14f;
    }
    world.mission.bannerTitle = banner;
    world.mission.bannerSub = "Real OSM Kathmandu Landmark";
    world.mission.bannerTimer = 2.4f;
    audio.PlayMeterChime();
}

void CollectDynamicLights(const WorldState& world, const CityMap& city,
                          float timeSec, float lsBlend, float nightFactor,
                          std::vector<DynamicPointLight>& outLights) {
    outLights.clear();

    // 1. Active Vehicle Headlights illuminating the asphalt & nearby storefronts ahead!
    int headVehIdx = world.player.vehicleIdx;
    if (headVehIdx < 0 && !world.vehicles.empty()) {
        float d0 = std::hypot(world.vehicles[0].pos.x - world.player.pos.x,
                              world.vehicles[0].pos.y - world.player.pos.y);
        if (d0 < 36.0f && world.vehicles[0].headlightsOn && !world.vehicles[0].smashed) {
            headVehIdx = 0;
        }
    }

    if (headVehIdx >= 0 && headVehIdx < static_cast<int>(world.vehicles.size())) {
        const Vehicle& v = world.vehicles[headVehIdx];
        if (v.headlightsOn && !v.smashed) {
            float fx = std::sin(v.heading);
            float fz = std::cos(v.heading);
            float boost = (0.45f + 0.85f * nightFactor) * (1.0f + 0.75f * lsBlend);
            float lx1 = v.pos.x + fx * (v.length * 0.55f + 2.8f);
            float lz1 = v.pos.y + fz * (v.length * 0.55f + 2.8f);
            float lx2 = v.pos.x + fx * (v.length * 0.55f + 10.5f);
            float lz2 = v.pos.y + fz * (v.length * 0.55f + 10.5f);
            outLights.push_back({
                {lx1, city.GetSurfaceHeight(lx1, lz1, v.onFlyover) + 1.35f, lz1},
                14.0f, {1.0f, 0.90f, 0.68f}, 1.35f * boost
            });
            outLights.push_back({
                {lx2, city.GetSurfaceHeight(lx2, lz2, v.onFlyover) + 1.45f, lz2},
                20.0f, {1.0f, 0.93f, 0.74f}, 1.55f * boost
            });
        }
    }

    // 2. Act 3 Banda Burning Tire Barricades — flickering orange firelight on wet tarmac!
    for (const auto& bar : world.bandaBarricades) {
        if (outLights.size() >= WorldRenderer::kMaxLights) break;
        float dist = std::hypot(bar.pos.x - world.player.pos.x, bar.pos.y - world.player.pos.y);
        if (dist > 85.0f) continue;
        float flicker = 1.65f + 0.45f * std::sin(timeSec * 14.0f + bar.pos.x * 0.3f)
                              + 0.25f * std::sin(timeSec * 23.0f + bar.pos.y * 0.5f);
        outLights.push_back({
            {bar.pos.x, city.GetTerrainHeight(bar.pos.x, bar.pos.y) + 1.8f, bar.pos.y},
            22.0f, {1.0f, 0.44f, 0.12f}, flicker
        });
    }

    // 3. Flashing Red & Blue Nepal Police Patrol Sirens painting wet roads & walls!
    for (const auto& v : world.vehicles) {
        if (!v.isPolice || v.smashed) continue;
        float dist = std::hypot(v.pos.x - world.player.pos.x, v.pos.y - world.player.pos.y);
        if (dist > 65.0f || outLights.size() >= WorldRenderer::kMaxLights) continue;
        bool flip = (static_cast<int>(timeSec * 8.0f) % 2) == 0;
        Vector3 sirenCol = flip ? Vector3{1.0f, 0.14f, 0.14f} : Vector3{0.18f, 0.52f, 1.0f};
        outLights.push_back({
            {v.pos.x, city.GetSurfaceHeight(v.pos.x, v.pos.y, v.onFlyover) + 2.5f, v.pos.y},
            21.0f, sirenCol, 1.75f + 0.65f * lsBlend
        });
    }

    // 4. Nearest active Kathmandu Sodium-Vapor Highway Streetlamps (only at dusk/night when Power is ON!)
    if (lsBlend < 0.92f && nightFactor > 0.18f) {
        struct LampDist { float dSq; Vector2 pos; };
        std::vector<LampDist> nearLamps;
        nearLamps.reserve(32);
        for (const auto& sl : city.GetStreetLamps()) {
            float dx = sl.pos.x - world.player.pos.x;
            float dz = sl.pos.y - world.player.pos.y;
            float dSq = dx * dx + dz * dz;
            if (dSq < 68.0f * 68.0f) {
                nearLamps.push_back({dSq, sl.pos});
            }
        }
        std::sort(nearLamps.begin(), nearLamps.end(),
                  [](const LampDist& a, const LampDist& b) { return a.dSq < b.dSq; });

        float lampPower = (1.0f - lsBlend) * std::clamp((nightFactor - 0.15f) / 0.55f, 0.0f, 1.0f) * 1.55f;
        for (const auto& nl : nearLamps) {
            if (outLights.size() >= WorldRenderer::kMaxLights) break;
            outLights.push_back({
                {nl.pos.x, city.GetTerrainHeight(nl.pos.x, nl.pos.y) + 6.2f, nl.pos.y},
                24.0f, {1.0f, 0.72f, 0.36f}, lampPower
            });
        }
    }
}

void SampleIntroPolyline(const Vector2* pts, int count, float u,
                         Vector2& outPos, float& outHeading, float& outTotalLen) {
    float segLens[8] = {};
    float total = 0.0f;
    for (int i = 0; i < count - 1; ++i) {
        segLens[i] = std::hypot(pts[i + 1].x - pts[i].x, pts[i + 1].y - pts[i].y);
        total += segLens[i];
    }
    outTotalLen = total;
    float targetD = std::clamp(u, 0.0f, 1.0f) * total;
    float acc = 0.0f;
    for (int i = 0; i < count - 1; ++i) {
        if (acc + segLens[i] >= targetD || i == count - 2) {
            float localT = (segLens[i] > 1e-4f) ? std::clamp((targetD - acc) / segLens[i], 0.0f, 1.0f) : 0.0f;
            outPos = {
                pts[i].x + (pts[i + 1].x - pts[i].x) * localT,
                pts[i].y + (pts[i + 1].y - pts[i].y) * localT
            };
            outHeading = std::atan2(pts[i + 1].x - pts[i].x, pts[i + 1].y - pts[i].y);
            return;
        }
        acc += segLens[i];
    }
    outPos = pts[count - 1];
    outHeading = 0.0f;
}

void ComputeIntroA320Pose(const CityMap& city, WorldState& world, float t, float dt,
                          Vector2& outPlaneXZ, float& outAgl, float& outFlareDeg,
                          Vector3& outCamPos, Vector3& outCamTarget, float& outFov) {
    const Vector2 tiaPos = city.HasLandmark("airport") ? city.GetLandmarkPos("airport") : Vector2{2296.7f, -906.4f};
    const float rux = 0.382f, ruz = -0.924f; // Runway 02 NNE axis
    const float rnx = 0.924f, rnz = 0.382f;  // Airside ESE normal
    const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};

    float sPos = 0.0f;
    outAgl = 0.25f;
    outFlareDeg = 0.0f;

    if (t < 4.65f) {
        // Approach & landing flare onto TIA Runway 02 (touchdown at s = +5m, right opposite TIA Terminal!)
        float u = std::clamp(t / 4.65f, 0.0f, 1.0f);
        sPos = -465.0f + 470.0f * u;
        float inv = 1.0f - u;
        outAgl = 0.25f + 30.0f * inv * inv;
        if (u < 0.70f) {
            outFlareDeg = 2.6f;
        } else {
            float fu = (u - 0.70f) / 0.30f;
            outFlareDeg = 2.6f + 4.2f * std::sin(fu * PI * 0.65f);
        }
    } else {
        // Deceleration rollout past the red-brick TIA International Terminal (s=0) & 34m Red/White ATC Tower (s=+48m)
        float v = std::clamp((t - 4.65f) / 5.15f, 0.0f, 1.0f);
        float rollEase = v * (1.55f - 0.55f * v);
        sPos = 5.0f + 225.0f * rollEase;
        outAgl = 0.25f;
        outFlareDeg = 6.2f * std::max(0.0f, 1.0f - v * 4.5f);
    }

    outPlaneXZ = {rwyMid.x + rux * sPos, rwyMid.y + ruz * sPos};
    float planeGy = city.GetTerrainHeight(outPlaneXZ.x, outPlaneXZ.y);
    float planeY = planeGy + outAgl;

    if (t < 3.4f) {
        // SHOT 1 (0.0..3.4s): Dramatic low-angle Runway 02 threshold spotter cam!
        float p = std::clamp(t / 3.4f, 0.0f, 1.0f);
        float camS = -170.0f + 24.0f * p;
        float camLat = 28.0f + 4.0f * p;
        Vector2 camXZ{
            rwyMid.x + rux * camS + rnx * camLat,
            rwyMid.y + ruz * camS + rnz * camLat
        };
        float camGy = city.GetTerrainHeight(camXZ.x, camXZ.y);
        outCamPos = {camXZ.x, camGy + 3.4f, camXZ.y};
        outCamTarget = {
            outPlaneXZ.x + rux * 2.5f - rnx * 2.0f,
            planeY + 2.8f,
            outPlaneXZ.y + ruz * 2.5f - rnz * 2.0f
        };
        outFov = 44.0f;
        return;
    } else if (t < 7.4f) {
        // SHOT 2 (3.4..7.4s): Hero flare & main-gear touchdown smoke framing full A320 + TIA Terminal + ATC Tower!
        float p = std::clamp((t - 3.4f) / 4.0f, 0.0f, 1.0f);
        float ahead = 18.0f - 8.0f * p;
        float side = 68.0f - 4.0f * p;
        Vector2 camXZ{
            rwyMid.x + rux * (sPos + ahead) + rnx * side,
            rwyMid.y + ruz * (sPos + ahead) + rnz * side
        };
        float camGy = city.GetTerrainHeight(camXZ.x, camXZ.y);
        outCamPos = {camXZ.x, std::max(camGy + 5.4f, planeGy + 7.4f + outAgl * 0.25f), camXZ.y};
        outCamTarget = {
            outPlaneXZ.x + rux * 1.5f - rnx * 14.0f,
            planeY + 4.4f,
            outPlaneXZ.y + ruz * 1.5f - rnz * 14.0f
        };
        if (t >= 4.65f && t <= 5.45f) {
            float decay = 1.0f - (t - 4.65f) / 0.80f;
            float amp = 0.24f * decay * decay;
            outCamPos.y += std::sin(t * 72.0f) * amp;
            outCamTarget.y += std::cos(t * 64.0f) * amp * 0.65f;
        }
        outFov = 50.0f;
        return;
    } else if (t < 9.8f) {
        // SHOT 3 (7.4..9.8s): Sweeping front-3/4 hero pass framing FULL curved A320 nose-to-tail under the Title Card!
        float p = std::clamp((t - 7.4f) / 2.4f, 0.0f, 1.0f);
        float ahead = 40.0f - 6.0f * p;
        float side = 36.0f - 4.0f * p;
        Vector2 camXZ{
            rwyMid.x + rux * (sPos + ahead) + rnx * side,
            rwyMid.y + ruz * (sPos + ahead) + rnz * side
        };
        float camGy = city.GetTerrainHeight(camXZ.x, camXZ.y);
        outCamPos = {camXZ.x, std::max(camGy + 4.2f, planeGy + 4.6f), camXZ.y};
        outCamTarget = {
            outPlaneXZ.x + rux * 2.2f - rnx * 1.5f,
            planeY + 5.2f,
            outPlaneXZ.y + ruz * 2.2f - rnz * 1.5f
        };
        outFov = 46.0f;
        return;
    }

    // --- PART 2 (9.8s .. 28.0s): AUTOMATED REAL-CITY TAXI DRIVE FROM TIA THROUGH NAMASTE GATE TO NEW BANESHWOR CHOWK ---
    Vector2 taxiPos{12.6f, 21.5f};
    float taxiHeading = std::atan2(-34.5f, -9.0f);
    float taxiSpeed = 18.0f;

    if (t < 14.8f) {
        // LEG A (9.8..14.8s): Exiting TIA Arrivals Boulevard straight underneath the Golden NAMASTE GATE!
        static const Vector2 kLegA[3] = {
            {2008.0f, -926.8f},
            {1952.0f, -928.1f}, // Directly underneath TIA Golden Namaste Gate!
            {1910.0f, -928.9f}, // Meeting Kathmandu Ring Road
        };
        float p = std::clamp((t - 9.8f) / 5.0f, 0.0f, 1.0f);
        float legLen = 0.0f;
        SampleIntroPolyline(kLegA, 3, p, taxiPos, taxiHeading, legLen);
        taxiSpeed = legLen / 5.0f;

        float fx = std::sin(taxiHeading), fz = std::cos(taxiHeading);
        float rx = std::cos(taxiHeading), rz = -std::sin(taxiHeading);
        float tGy = city.GetTerrainHeight(taxiPos.x, taxiPos.y);
        // Sweeping hero chase camera behind the taxi, framing the towering 16.4m Golden Namaste Gate ahead!
        float backDist = 11.2f - 2.6f * p;
        float sideOff = -2.0f + 2.4f * p;
        float camH = 3.1f + 0.5f * std::sin(p * PI);
        outCamPos = {
            taxiPos.x - fx * backDist + rx * sideOff,
            tGy + camH,
            taxiPos.y - fz * backDist + rz * sideOff
        };
        outCamTarget = {
            taxiPos.x + fx * 12.0f,
            tGy + 4.4f - 2.0f * p,
            taxiPos.y + fz * 12.0f
        };
        outFov = 54.0f;
    } else if (t < 19.6f) {
        // LEG B (14.8..19.6s): Cruising south down Kathmandu Ring Road (Sinamangal -> Tinkune stretch)!
        static const Vector2 kLegB[3] = {
            {1847.9f, -647.6f},
            {1815.7f, -583.8f},
            {1799.5f, -551.8f},
        };
        float p = std::clamp((t - 14.8f) / 4.8f, 0.0f, 1.0f);
        float legLen = 0.0f;
        SampleIntroPolyline(kLegB, 3, p, taxiPos, taxiHeading, legLen);
        taxiSpeed = legLen / 4.8f;

        float fx = std::sin(taxiHeading), fz = std::cos(taxiHeading);
        float rx = std::cos(taxiHeading), rz = -std::sin(taxiHeading);
        float tGy = city.GetTerrainHeight(taxiPos.x, taxiPos.y);
        // Cinematic sweeping low side-3/4 tracking shot gliding alongside Baba's white Maruti 800!
        float sweep = -0.35f + p * 0.95f;
        float backDist = 7.4f - 1.2f * sweep;
        float sideOff = 4.2f - 2.2f * p;
        outCamPos = {
            taxiPos.x - fx * backDist + rx * sideOff,
            tGy + 2.25f + 0.85f * p,
            taxiPos.y - fz * backDist + rz * sideOff
        };
        outCamTarget = {
            taxiPos.x + fx * 6.5f,
            tGy + 1.55f,
            taxiPos.y + fz * 6.5f
        };
        outFov = 52.0f;
    } else if (t < 24.0f) {
        // LEG C (19.6..24.0s): Araniko Highway / Minbhawan passing Civil Hospital toward New Baneshwor!
        static const Vector2 kLegC[3] = {
            {415.0f, 122.3f},
            {349.9f, 106.5f}, // Passing Civil Hospital
            {315.0f,  97.9f},
        };
        float p = std::clamp((t - 19.6f) / 4.4f, 0.0f, 1.0f);
        float legLen = 0.0f;
        SampleIntroPolyline(kLegC, 3, p, taxiPos, taxiHeading, legLen);
        taxiSpeed = legLen / 4.4f;

        float fx = std::sin(taxiHeading), fz = std::cos(taxiHeading);
        float rx = std::cos(taxiHeading), rz = -std::sin(taxiHeading);
        float tGy = city.GetTerrainHeight(taxiPos.x, taxiPos.y);
        // Elevated boulevard chase framing Civil Hospital & busy Baneshwor highway ahead
        outCamPos = {
            taxiPos.x - fx * 9.8f - rx * (2.6f - 1.8f * p),
            tGy + 4.4f - 0.7f * p,
            taxiPos.y - fz * 9.8f - rz * (2.6f - 1.8f * p)
        };
        outCamTarget = {
            taxiPos.x + fx * 14.0f,
            tGy + 2.1f,
            taxiPos.y + fz * 14.0f
        };
        outFov = 55.0f;
    } else {
        // LEG D (24.0..28.0s): Passing Sansad Bhawan (BICC) & smoothly braking into New Baneshwor Chowk -> Seamless Handover!
        static const Vector2 kLegD[3] = {
            {76.0f, 37.5f}, // Right past Sansad Bhawan South Gate
            {42.0f, 28.9f},
            {12.6f, 21.5f}, // Stopping cleanly at New Baneshwor Chowk westbound lane!
        };
        float p = std::clamp((t - 24.0f) / 4.0f, 0.0f, 1.0f);
        // Smooth realistic braking deceleration (ease-out quad -> velocity smoothly drops to 0 at p=1!)
        float easeU = 1.0f - (1.0f - p) * (1.0f - p);
        float legLen = 0.0f;
        SampleIntroPolyline(kLegD, 3, easeU, taxiPos, taxiHeading, legLen);
        taxiSpeed = (legLen / 4.0f) * 2.0f * (1.0f - p);

        float fx = std::sin(taxiHeading), fz = std::cos(taxiHeading);
        float rx = std::cos(taxiHeading), rz = -std::sin(taxiHeading);
        float tGy = city.GetTerrainHeight(taxiPos.x, taxiPos.y);

        // Exact third-person gameplay chase camera behind Bikram's Maruti 800 at Baneshwor Chowk
        const float playPitch = 0.16f;
        const float playDist = 7.2f;
        const float playHoriz = playDist * std::cos(playPitch);
        const float playVert = 2.25f + playDist * std::sin(playPitch);
        Vector3 playCamPos{
            taxiPos.x - fx * playHoriz,
            tGy + playVert,
            taxiPos.y - fz * playHoriz
        };
        Vector3 playCamTarget{
            taxiPos.x + fx * 4.5f,
            tGy + 1.45f,
            taxiPos.y + fz * 4.5f
        };

        // Start slightly wider & higher past Sansad Bhawan, then blend seamlessly into exact gameplay camera!
        float blend = p * p * (3.0f - 2.0f * p);
        Vector3 wideCamPos{
            taxiPos.x - fx * 11.5f + rx * 2.8f,
            tGy + 4.8f,
            taxiPos.y - fz * 11.5f + rz * 2.8f
        };
        Vector3 wideCamTarget{
            taxiPos.x + fx * 16.0f,
            tGy + 2.4f,
            taxiPos.y + fz * 16.0f
        };
        outCamPos = {
            wideCamPos.x + (playCamPos.x - wideCamPos.x) * blend,
            wideCamPos.y + (playCamPos.y - wideCamPos.y) * blend,
            wideCamPos.z + (playCamPos.z - wideCamPos.z) * blend
        };
        outCamTarget = {
            wideCamTarget.x + (playCamTarget.x - wideCamTarget.x) * blend,
            wideCamTarget.y + (playCamTarget.y - wideCamTarget.y) * blend,
            wideCamTarget.z + (playCamTarget.z - wideCamTarget.z) * blend
        };
        outFov = 54.0f + 2.0f * blend;
    }

    // Drive Vehicle #0 (Baba's white Yango Maruti 800) & Bikram live along the real Kathmandu roads!
    if (!world.vehicles.empty()) {
        Vehicle& cab = world.vehicles[0];
        cab.pos = taxiPos;
        cab.heading = taxiHeading;
        cab.speed = taxiSpeed;
        cab.lateralVel = 0.0f;
        cab.headlightsOn = true;
        world.player.vehicleIdx = 0;
        world.player.pos = cab.pos;
        world.player.heading = cab.heading;
        world.cameraYaw = cab.heading;
    }
}

void DrawIntroHeroA320(const CityMap& city, const GameAssets& assets, WorldRenderer& renderer,
                       Vector2 planeXZ, float agl, float flareDeg, float timeSec, bool shadowOnly) {
    if (!assets.hasNepalPlane) return;
    float gy = city.GetTerrainHeight(planeXZ.x, planeXZ.y);

    rlPushMatrix();
    rlTranslatef(planeXZ.x, gy + agl, planeXZ.y);
    rlRotatef(157.5f, 0.0f, 1.0f, 0.0f);     // Nose (+Z) aligned down Runway 02 (rux=0.382, ruz=-0.924)
    rlRotatef(-flareDeg, 1.0f, 0.0f, 0.0f);  // Negative X rotation pitches +Z nose UP for landing flare
    DrawModel(assets.nepalPlane, {0.0f, 0.0f, 0.0f}, 1.06f, WHITE);

    if (!shadowOnly) {
        // Emissive warm halogen landing lights (wing roots + nose gear), nav wingtip lights & flush crimson beacon!
        renderer.SetMaterialProps(0.18f, 0.0f, 0, true);
        DrawSphere({-3.85f, 2.52f, 3.35f}, 0.28f, Color{255, 250, 218, 255});
        DrawSphere({ 3.85f, 2.52f, 3.35f}, 0.28f, Color{255, 250, 218, 255});
        DrawSphere({ 0.00f, 1.45f, 14.20f}, 0.22f, Color{255, 252, 228, 255});
        DrawSphere({-18.90f, 4.18f, -3.10f}, 0.22f, Color{255, 44, 38, 255});
        DrawSphere({ 18.90f, 4.18f, -3.10f}, 0.22f, Color{42, 248, 92, 255});
        if (std::fmod(timeSec * 1.4f, 1.0f) < 0.22f) {
            DrawSphere({0.0f, 5.98f, 1.2f}, 0.16f, Color{255, 36, 36, 255});
            DrawSphere({0.0f, 1.72f, -1.5f}, 0.16f, Color{255, 36, 36, 255});
        }
        renderer.SetMaterialProps(0.86f, 0.08f, 0, false);
    }
    rlPopMatrix();
}

struct GameApp;
GameApp* g_activeApp = nullptr;

struct GameApp {
    WorldRenderer renderer;
    GameAssets assets;
    SoundEngine audio;
    CityMap city;
    WorldState world;

    Camera3D camera{};
    Vector3 smoothCamPos{0.0f, 4.0f, 8.0f};
    Vector3 smoothCamTarget{0.0f, 1.7f, 0.0f};
    bool camInitialized = false;

    std::string screenshotPath;
    std::string promoVideoPath;
    bool recordPromoMode = false;
    int promoStage = -1;
    FILE* promoPipe = nullptr;
    bool hasIntroFrame = false;
    bool testAccidentMode = false;
    bool showHelp = true;
    bool shouldStop = false;
    float timeSec = 0.0f;
    float manualOrbitCooldown = 0.0f;
    int frameCounter = 0;
    std::vector<DynamicPointLight> dynamicLights;

    void ResetFreshStory() {
        world.player = Player{};
        world.timeOfDay = 16.85f;
        world.monsoonRain = false;
        world.loadShedding = false;
        world.cameraMode = 0;
        world.cameraZoom = 1.0f;
        SpawnInitialVehicles(world, city);
        InitAct1Missions(world, city);
        audio.ResetIntroAudio();
        world.screen = GameScreen::Playing;
        camInitialized = false;
    }

    void ExecuteMenuAction(MenuAction act) {
        if (act != MenuAction::None) {
            audio.EnsureUnlocked();
        }
        switch (act) {
            case MenuAction::StartNewStory:
                ResetFreshStory();
                break;
            case MenuAction::ContinueSave:
                SpawnInitialVehicles(world, city);
                InitAct1Missions(world, city);
                if (LoadGameState(world, city)) {
                    world.intro.active = false;
                    world.mission.bannerTitle = "SAVE LOADED";
                    world.mission.bannerSub = "Welcome back to Kathmandu, Bikram!";
                    world.mission.bannerTimer = 2.8f;
                } else {
                    ResetFreshStory();
                }
                world.screen = GameScreen::Playing;
                camInitialized = false;
                break;
            case MenuAction::StartFreeRoam:
                ResetFreshStory();
                FinishIntroStartYango(world, city, false);
                JumpToMissionStage(world, city, MissionStage::FreeRoam);
                world.player.hasKhukuri = true;
                world.player.weapon = PlayerWeapon::Khukuri;
                world.cameraYaw = world.player.heading;
                world.cameraPitch = 0.16f;
                world.mission.bannerTitle = "KATHMANDU FREE ROAM";
                world.mission.bannerSub = "New Baneshwor Chowk | Khukuri unlocked [TAB] | [Y] New Yango Shift";
                world.mission.bannerTimer = 3.5f;
                break;
            case MenuAction::Resume:
                world.screen = GameScreen::Playing;
                break;
            case MenuAction::SaveNow:
                SaveGameState(world);
                world.hasSaveFile = true;
                world.screen = GameScreen::Playing;
                world.mission.bannerTitle = "PROGRESS SAVED";
                world.mission.bannerSub = "Act, Cash, Debt, Yango Rating & Settings persisted";
                world.mission.bannerTimer = 2.6f;
                audio.PlayMeterChime();
                break;
            case MenuAction::ReplayIntro:
                world.intro.active = true;
                world.intro.timer = 0.0f;
                world.intro.duration = 28.0f;
                world.intro.touchdownSmokeDone = false;
                world.timeOfDay = 16.85f;
                world.monsoonRain = false;
                world.loadShedding = false;
                audio.ResetIntroAudio();
                world.screen = GameScreen::Playing;
                camInitialized = false;
                break;
            case MenuAction::OpenSettings:
                world.settingsReturnScreen = world.screen;
                world.screen = GameScreen::Settings;
                world.menuCursor = 0;
                break;
            case MenuAction::CloseSettings:
                if (world.hasSaveFile || world.settingsReturnScreen == GameScreen::Paused) {
                    SaveGameState(world);
                }
                world.screen = world.settingsReturnScreen;
                world.menuCursor = 0;
                break;
            case MenuAction::ReturnToMainMenu:
                world.screen = GameScreen::MainMenu;
                world.menuCursor = 0;
                world.hasSaveFile = HasSavedGame();
                break;
            case MenuAction::Quit:
                shouldStop = true;
                break;
            case MenuAction::None:
            default:
                break;
        }
    }

    void CompleteOutcomeRespawn(bool busted) {
        Player& p = world.player;
        p.health = p.maxHealth;
        p.wantedStars = 0;
        p.wantedHeat = 0.0f;
        p.arrestTimer = 0.0f;
        p.vehicleIdx = -1;

        Vector2 spawnPos = busted
                               ? city.FindNearestRoadPoint(city.GetLandmarkPos("singha_durbar"), true)
                               : city.FindNearestRoadPoint(city.GetLandmarkPos("civil_hospital"), true);
        if (busted) {
            p.moneyNPR = std::max(0, p.moneyNPR - 1000);
            world.mission.bannerTitle = "SINGHA DURBAR POLICE CIRCLE";
            world.mission.bannerSub = "Released on bail (-Rs. 1,000) | Your Yango cab is parked nearby";
        } else {
            p.moneyNPR = std::max(0, p.moneyNPR - 500);
            world.mission.bannerTitle = "CIVIL HOSPITAL, BANESHWOR";
            world.mission.bannerSub = "Patched up & discharged (-Rs. 500) | Your Yango cab is parked nearby";
        }
        world.mission.bannerTimer = 3.8f;

        p.pos = spawnPos;
        city.ResolveCircleCollision(p.pos, 0.55f);

        // Reposition Bikram's Yango Maruti 800 Taxi right beside him on the road so he's never stranded
        if (!world.vehicles.empty()) {
            Vehicle& cab = world.vehicles[0];
            cab.pos = {spawnPos.x + 4.5f, spawnPos.y + 1.5f};
            city.ResolveCircleCollision(cab.pos, cab.width * 0.6f);
            cab.speed = 0.0f;
            cab.lateralVel = 0.0f;
            cab.smashed = false;
            cab.health = cab.maxHealth;
        }
        world.screen = GameScreen::Playing;
        camInitialized = false;
        SaveGameState(world);
        world.hasSaveFile = true;
    }

    void StepFrame() {
        float dt = recordPromoMode ? (1.0f / 30.0f) : std::min(GetFrameTime(), 0.05f);
        if (dt <= 0.0f) dt = 1.0f / 60.0f;
        timeSec += dt;
        manualOrbitCooldown = std::max(0.0f, manualOrbitCooldown - dt);

        renderer.EnsureSceneTargetSize(GetScreenWidth(), GetScreenHeight());

        // Global radio toggle [U], next station [J], next track [K] & mute [N]
        if (IsKeyPressed(KEY_U)) {
            world.settings.radioOn = !world.settings.radioOn;
            audio.PlayMenuClick();
            if (world.screen == GameScreen::Playing) {
                if (world.settings.radioOn) {
                    world.mission.bannerTitle = "FM: " + audio.GetRadioStationName();
                    world.mission.bannerSub = audio.HasCustomRadioMusic()
                                                  ? ("Now Playing: " + audio.GetRadioTrackName() + "  ([J] Stn  [K] Next)")
                                                  : "Playing Lo-Fi FM  (Drop .mp3/.ogg/.wav into assets/music/)";
                } else {
                    world.mission.bannerTitle = "RADIO OFF";
                    world.mission.bannerSub = "Press [U] anytime to turn Kathmandu FM Radio back ON";
                }
                world.mission.bannerTimer = 2.4f;
            }
        }
        if (IsKeyPressed(KEY_K)) {
            world.settings.radioOn = true;
            audio.PlayMenuClick();
            audio.NextRadioTrack();
            if (world.screen == GameScreen::Playing) {
                world.mission.bannerTitle = "FM: " + audio.GetRadioStationName();
                world.mission.bannerSub = audio.HasCustomRadioMusic()
                                              ? ("Track: " + audio.GetRadioTrackName() + "  ([J] Stn  [K] Next)")
                                              : "Add .mp3/.ogg/.wav/.flac files to assets/music/ to skip songs!";
                world.mission.bannerTimer = 2.4f;
            }
        }
        if (IsKeyPressed(KEY_J)) {
            world.settings.radioOn = true;
            audio.PlayMenuClick();
            audio.NextRadioStation();
            if (world.screen == GameScreen::Playing) {
                world.mission.bannerTitle = "TUNED: " + audio.GetRadioStationName();
                world.mission.bannerSub = audio.HasCustomRadioMusic()
                                              ? ("Track: " + audio.GetRadioTrackName() + "  ([J] Stn  [K] Next)")
                                              : "Add subfolders to assets/music/ for multiple FM stations!";
                world.mission.bannerTimer = 2.4f;
            }
        }
        if (IsKeyPressed(KEY_N)) audio.ToggleMute();

        // Pause toggle during active gameplay
        if (world.screen == GameScreen::Playing &&
            (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || world.touch.pausePressed)) {
            world.screen = GameScreen::Paused;
            world.menuCursor = 0;
            audio.PlayMenuClick();
            world.touch.pausePressed = false;
        }

        const bool inPlay = (world.screen == GameScreen::Playing);
        const bool inOutcome = (world.screen == GameScreen::Wasted || world.screen == GameScreen::Busted);

        if (inPlay) {
            // Gentle real-time Kathmandu sky progression (1 full day ~36 real minutes)
            world.timeOfDay = std::fmod(world.timeOfDay + dt / 90.0f, 24.0f);

            if (IsKeyPressed(KEY_L)) {
                world.loadShedding = !world.loadShedding;
                audio.PlayLoadShedding(world.loadShedding);
            }
            if (IsKeyPressed(KEY_G)) {
                world.monsoonRain = !world.monsoonRain;
                world.mission.bannerTitle = world.monsoonRain ? "MONSOON RAIN" : "CLEAR HIMALAYAN SKIES";
                world.mission.bannerSub = world.monsoonRain
                                              ? "Wet tarmac reflections & rain ripples active ([G] toggle)"
                                              : "Streets drying out ([G] toggle rain)";
                world.mission.bannerTimer = 2.0f;
                audio.PlayMeterChime();
            }
            if (IsKeyPressed(KEY_T)) {
                static const float kTimePresets[5] = {8.5f, 13.0f, 17.4f, 19.3f, 22.5f};
                static const char* kTimeNames[5] = {
                    "08:30 HIMALAYAN MORNING",
                    "13:00 BRIGHT MIDDAY",
                    "17:24 GOLDEN SUNSET",
                    "19:18 BLUE DUSK",
                    "22:30 KATHMANDU NIGHT"
                };
                int nextIdx = 0;
                for (int k = 0; k < 5; ++k) {
                    if (world.timeOfDay < kTimePresets[k] - 0.35f) { nextIdx = k; break; }
                }
                world.timeOfDay = kTimePresets[nextIdx];
                world.mission.bannerTitle = kTimeNames[nextIdx];
                world.mission.bannerSub = "Press [T] to cycle Kathmandu Time of Day";
                world.mission.bannerTimer = 1.8f;
                audio.PlayMeterChime();
            }
            if (IsKeyPressed(KEY_F2)) {
                world.graphicsQuality = (world.graphicsQuality + 2) % 3; // HIGH -> MED -> LOW -> HIGH
                const char* qTitle[3] = {
                    "GRAPHICS: LOW (MAX FPS)",
                    "GRAPHICS: MEDIUM (BALANCED)",
                    "GRAPHICS: HIGH (PCF SHADOWS + BLOOM)"
                };
                world.mission.bannerTitle = qTitle[world.graphicsQuality];
                world.mission.bannerSub = "Press [F2] anytime to tune FPS on integrated GPU";
                world.mission.bannerTimer = 2.0f;
                audio.PlayMeterChime();
            }
            if (IsKeyPressed(KEY_H)) showHelp = !showHelp;
            if (IsKeyPressed(KEY_V)) {
                world.cameraMode = (world.cameraMode + 1) % 3;
                const char* modeNames[3] = {
                    "GTA STREET 3RD-PERSON",
                    "GTA FAR CHASE CAM",
                    "OVERHEAD TACTICAL CAM"
                };
                world.mission.bannerTitle = modeNames[world.cameraMode];
                world.mission.bannerSub = "Press [V] to cycle camera views";
                world.mission.bannerTimer = 1.6f;
            }

            // Camera Orbit: Right-Mouse Drag OR Q / E keys (scaled by user Mouse Sensitivity!)
            if (!world.intro.active) {
                float sens = std::clamp(world.settings.mouseSensitivity, 0.35f, 2.0f);
                if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
                    Vector2 delta = GetMouseDelta();
                    world.cameraYaw = WrapAngle(world.cameraYaw - delta.x * 0.0055f * sens);
                    world.cameraPitch = std::clamp(world.cameraPitch + delta.y * 0.004f * sens, -0.22f, 0.72f);
                    manualOrbitCooldown = 2.2f;
                }
                if (IsKeyDown(KEY_Q)) {
                    world.cameraYaw = WrapAngle(world.cameraYaw - 1.85f * dt);
                    manualOrbitCooldown = 1.8f;
                }
                if (IsKeyDown(KEY_E)) {
                    world.cameraYaw = WrapAngle(world.cameraYaw + 1.85f * dt);
                    manualOrbitCooldown = 1.8f;
                }

                // Quick Landmark Visit hotkeys (1-9, 0 across the entire Kathmandu Ring Road!)
                if (world.mission.dialogQueue.empty()) {
                    if (IsKeyPressed(KEY_ONE)) QuickVisitLandmark(world, city, audio, "baneshwor_chowk", "NEW BANESHWOR & SANSAD BHAWAN");
                    if (IsKeyPressed(KEY_TWO)) QuickVisitLandmark(world, city, audio, "dharahara", "DHARAHARA TOWER (SUNDHARA)");
                    if (IsKeyPressed(KEY_THREE)) QuickVisitLandmark(world, city, audio, "singha_durbar", "SINGHA DURBAR & MAITIGHAR");
                    if (IsKeyPressed(KEY_FOUR)) QuickVisitLandmark(world, city, audio, "thamel", "THAMEL & DURBAR MARG");
                    if (IsKeyPressed(KEY_FIVE)) QuickVisitLandmark(world, city, audio, "narayanhiti", "NARAYANHITI PALACE");
                    if (IsKeyPressed(KEY_SIX)) QuickVisitLandmark(world, city, audio, "swayambhunath", "SWAYAMBHUNATH HILLTOP STUPA");
                    if (IsKeyPressed(KEY_SEVEN)) QuickVisitLandmark(world, city, audio, "boudhanath", "BOUDHANATH GREAT STUPA");
                    if (IsKeyPressed(KEY_EIGHT)) QuickVisitLandmark(world, city, audio, "patan_durbar", "PATAN DURBAR SQUARE");
                    if (IsKeyPressed(KEY_NINE)) QuickVisitLandmark(world, city, audio, "kalanki_underpass", "KALANKI HIGHWAY UNDERPASS");
                    if (IsKeyPressed(KEY_ZERO)) QuickVisitLandmark(world, city, audio, "airport", "TRIBHUVAN INTERNATIONAL AIRPORT (TIA)");
                }

                float wheel = GetMouseWheelMove();
                if (std::abs(wheel) > 0.01f) {
                    world.cameraZoom = std::clamp(world.cameraZoom - wheel * 0.1f, 0.70f, 1.65f);
                }
            }

            // Frame-accurate 38-second X Promo Video Director (--record-promo)
            if (recordPromoMode) {
                float promoT = static_cast<float>(frameCounter) / 30.0f;
                world.mission.dialogQueue.clear();
                world.mission.bannerTimer = 0.0f;

                if (promoT < 8.20f) {
                    // 0.00..8.20s: Nepal Airlines A320 approach -> Runway 02 touchdown (at 3.05s!) -> rollout
                    world.intro.active = true;
                    world.intro.timer = 1.60f + promoT;
                    world.timeOfDay = 16.85f;
                    world.monsoonRain = false;
                    world.loadShedding = false;
                } else if (promoT < 13.20f) {
                    // 8.20..13.20s: Driving out of TIA straight underneath the Golden NAMASTE GATE!
                    world.intro.active = true;
                    world.intro.timer = 9.80f + (promoT - 8.20f);
                } else if (promoT < 16.70f) {
                    // 13.20..16.70s: Cruising golden-hour Kathmandu Ring Road alongside buses & traffic
                    world.intro.active = true;
                    world.intro.timer = 15.20f + (promoT - 13.20f);
                } else if (promoT < 20.30f) {
                    // 16.70..20.30s: Passing Sansad Bhawan & smoothly braking into New Baneshwor Chowk
                    world.intro.active = true;
                    world.intro.timer = 24.40f + (promoT - 16.70f);
                } else if (promoT < 22.30f) {
                    // 20.30..22.30s: Seamless live gameplay handover at New Baneshwor Chowk -> rolling toward Ramesh Adhikari!
                    if (promoStage < 1) {
                        promoStage = 1;
                        FinishIntroStartYango(world, city, false);
                        world.cameraYaw = world.player.heading;
                        world.cameraPitch = 0.16f;
                        world.mission.bannerTimer = 0.0f;
                    }
                    if (!world.vehicles.empty()) {
                        float driveT = promoT - 20.30f;
                        world.vehicles[0].speed = std::min(10.5f, driveT * 6.5f);
                    }
                } else if (promoT < 25.30f) {
                    // 22.30..25.30s: Singha Durbar bounded compound + armed guards + white Rana palace
                    if (promoStage < 2) {
                        promoStage = 2;
                        world.timeOfDay = 16.85f;
                        QuickVisitLandmark(world, city, audio, "singha_durbar", "SINGHA DURBAR");
                        world.mission.bannerTimer = 0.0f;
                        world.cameraYaw -= 0.18f;
                        world.cameraPitch = 0.06f;
                        camInitialized = false;
                    }
                    world.cameraYaw = WrapAngle(world.cameraYaw + 0.12f * dt);
                    manualOrbitCooldown = 2.0f;
                } else if (promoT < 28.30f) {
                    // 25.30..28.30s: Bijulibazar Arc Bridge & Bagmati River
                    if (promoStage < 3) {
                        promoStage = 3;
                        QuickVisitLandmark(world, city, audio, "bijulibazar_bridge", "BIJULIBAZAR ARC BRIDGE");
                        world.mission.bannerTimer = 0.0f;
                        world.cameraYaw -= 0.16f;
                        world.cameraPitch = -0.02f;
                        camInitialized = false;
                    }
                    world.cameraYaw = WrapAngle(world.cameraYaw + 0.11f * dt);
                    manualOrbitCooldown = 2.0f;
                } else if (promoT < 30.80f) {
                    // 28.30..30.80s: Boudhanath Great Stupa
                    if (promoStage < 4) {
                        promoStage = 4;
                        QuickVisitLandmark(world, city, audio, "boudhanath", "BOUDHANATH STUPA");
                        world.mission.bannerTimer = 0.0f;
                        world.cameraYaw -= 0.12f;
                        world.cameraPitch = -0.18f;
                        camInitialized = false;
                    }
                    world.cameraYaw = WrapAngle(world.cameraYaw + 0.11f * dt);
                    manualOrbitCooldown = 2.0f;
                } else if (promoT < 34.80f) {
                    // 30.80..34.80s: Kathmandu Night + Monsoon Rain -> Load-Shedding City Blackout at 32.50s!
                    if (promoStage < 5) {
                        promoStage = 5;
                        FinishIntroStartYango(world, city, false);
                        world.timeOfDay = 21.85f;
                        world.monsoonRain = true;
                        world.loadShedding = false;
                        world.mission.bannerTimer = 0.0f;
                        world.cameraYaw = world.player.heading;
                        world.cameraPitch = 0.14f;
                        camInitialized = false;
                    }
                    if (promoT >= 32.50f) {
                        world.loadShedding = true;
                    }
                    if (!world.vehicles.empty()) {
                        world.vehicles[0].headlightsOn = true;
                        world.vehicles[0].speed = 7.2f;
                    }
                } else {
                    // 34.80..38.00s: Golden Sunset Dharahara skyline backdrop for clean outro title card!
                    if (promoStage < 6) {
                        promoStage = 6;
                        world.monsoonRain = false;
                        world.loadShedding = false;
                        world.timeOfDay = 17.25f;
                        QuickVisitLandmark(world, city, audio, "dharahara", "DHARAHARA");
                        world.mission.bannerTimer = 0.0f;
                        world.cameraYaw -= 0.15f;
                        world.cameraPitch = -0.20f;
                        camInitialized = false;
                    }
                    world.cameraYaw = WrapAngle(world.cameraYaw + 0.10f * dt);
                    manualOrbitCooldown = 2.0f;
                }
            } else if (world.intro.active) {
                if (!hasIntroFrame) {
                    world.intro.timer += dt;
                    bool skipped = IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_ENTER) || world.touch.skipPressed;
                    bool finished = (world.intro.timer >= world.intro.duration);
                    if (skipped || finished) {
                        FinishIntroStartYango(world, city, true);
                        world.cameraYaw = world.player.heading;
                        world.cameraPitch = 0.16f;
                        // Natural finish blends straight from Leg D's exact chase camera -> zero snap!
                        if (skipped) camInitialized = false;
                        audio.PlayMeterChime();
                    }
                }
            }

            // In deterministic accident test, hold throttle until OBB impact then brake so taxi stops beside victim & blood pool
            if (testAccidentMode && !world.vehicles.empty()) {
                if (world.bloodDecals.empty()) {
                    world.vehicles[0].speed = 14.5f;
                } else {
                    world.vehicles[0].speed *= std::max(0.0f, 1.0f - 6.5f * dt);
                }
            }

            world.cameraShake = std::max(0.0f, world.cameraShake - dt * 2.5f);

            // Advance intro auto-drive pose before traffic streaming so Kathmandu traffic populates live along each road leg!
            Vector2 introPlaneXZPre{2430.0f, -851.0f};
            float introPlaneAglPre = 0.25f;
            float introPlaneFlarePre = 0.0f;
            Vector3 introCamPosPre{};
            Vector3 introCamTargetPre{};
            float introFovPre = 48.0f;
            if (world.intro.active) {
                ComputeIntroA320Pose(city, world, world.intro.timer, dt,
                                     introPlaneXZPre, introPlaneAglPre, introPlaneFlarePre,
                                     introCamPosPre, introCamTargetPre, introFovPre);
            }

            UpdateVehicles(world, city, audio, dt, timeSec);
            UpdatePlayerAndNPCs(world, city, audio, dt);
            UpdateMissions(world, city, audio, dt);
            UpdateParticles(world, city, dt);
            world.currentDistrict = city.GetDistrictName(world.player.pos);
        } else if (inOutcome) {
            // Dramatic slow-motion WASTED / BUSTED countdown
            float slowDt = dt * 0.22f;
            UpdateParticles(world, city, slowDt);
            if (screenshotPath.empty()) {
                world.outcomeTimer -= dt;
                if (world.outcomeTimer <= 0.0f) {
                    CompleteOutcomeRespawn(world.screen == GameScreen::Busted);
                }
            }
        }

        // Always update audio engine so live menu music & Settings sliders respond smoothly
        audio.UpdateContinuous(world, dt);

        Vector2 introPlaneXZ{2430.0f, -851.0f};
        float introPlaneAgl = 0.25f;
        float introPlaneFlare = 0.0f;
        bool drawIntroA320 = false;

        if (world.screen == GameScreen::MainMenu) {
            // Sweeping golden-hour showcase camera over TIA Runway 02 + Nepal Airlines A320 + Red/White ATC Tower!
            const Vector2 tiaPos = city.HasLandmark("airport") ? city.GetLandmarkPos("airport") : Vector2{2296.7f, -906.4f};
            const float rux = 0.382f, ruz = -0.924f;
            const float rnx = 0.924f, rnz = 0.382f;
            const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};
            introPlaneXZ = {rwyMid.x + rux * 22.0f, rwyMid.y + ruz * 22.0f};
            introPlaneAgl = 0.25f;
            introPlaneFlare = 0.0f;
            drawIntroA320 = true;

            float orbit = 0.52f + 0.14f * std::sin(timeSec * 0.24f);
            float camGy = city.GetTerrainHeight(introPlaneXZ.x, introPlaneXZ.y);
            camera.position = {
                introPlaneXZ.x + rux * (48.0f * std::cos(orbit)) + rnx * (58.0f * std::sin(orbit) + 18.0f),
                camGy + 11.5f + 1.5f * std::sin(timeSec * 0.35f),
                introPlaneXZ.y + ruz * (48.0f * std::cos(orbit)) + rnz * (58.0f * std::sin(orbit) + 18.0f)
            };
            // Frame the A320 + TIA Terminal on the right two-thirds so the left menu has clean breathing room!
            camera.target = {
                introPlaneXZ.x - rux * 10.0f - rnx * 24.0f,
                camGy + 5.2f,
                introPlaneXZ.y - ruz * 10.0f - rnz * 24.0f
            };
            camera.fovy = 48.0f;
        } else if (world.intro.active) {
            Vector3 introCamPos{};
            Vector3 introCamTarget{};
            float introFov = 48.0f;
            ComputeIntroA320Pose(city, world, world.intro.timer, 0.0f,
                                 introPlaneXZ, introPlaneAgl, introPlaneFlare,
                                 introCamPos, introCamTarget, introFov);
            drawIntroA320 = (world.intro.timer < 9.8f);

            // Emit dense billowing white-grey rubber touchdown tire smoke under main landing gear bogies!
            if (inPlay && world.intro.timer >= 4.55f && world.intro.timer <= 5.95f) {
                const float rux = 0.382f, ruz = -0.924f;
                const float rnx = 0.924f, rnz = 0.382f;
                float rwyGy = city.GetTerrainHeight(introPlaneXZ.x, introPlaneXZ.y);
                int puffCount = hasIntroFrame ? 3 : 4;
                for (int p = 0; p < puffCount; ++p) {
                    float gearSide = (p % 2 == 0) ? -3.75f : 3.75f;
                    float jitterX = static_cast<float>(GetRandomValue(-10, 10)) * 0.16f;
                    float jitterZ = static_cast<float>(GetRandomValue(-10, 10)) * 0.16f;
                    Vector3 gearPos{
                        introPlaneXZ.x - rux * 2.4f + rnx * gearSide + jitterX,
                        rwyGy + 0.55f,
                        introPlaneXZ.y - ruz * 2.4f + rnz * gearSide + jitterZ
                    };
                    Vector3 smokeVel{
                        -rux * (7.2f + static_cast<float>(GetRandomValue(0, 10)) * 0.42f) + rnx * (gearSide * 0.48f),
                        1.55f + static_cast<float>(GetRandomValue(0, 10)) * 0.18f,
                        -ruz * (7.2f + static_cast<float>(GetRandomValue(0, 10)) * 0.42f) + rnz * (gearSide * 0.48f)
                    };
                    world.SpawnParticle(gearPos, smokeVel,
                                        1.25f + static_cast<float>(GetRandomValue(0, 6)) * 0.14f,
                                        1.55f + static_cast<float>(GetRandomValue(0, 8)) * 0.18f,
                                        Color{234, 238, 244, 210});
                }
            }

            camera.position = introCamPos;
            camera.target = introCamTarget;
            camera.fovy = introFov;
            smoothCamPos = introCamPos;
            smoothCamTarget = introCamTarget;
        } else {
            // --- GTA Third-Person Street / Far Chase / Tactical Overhead Camera (Sloped Terrain Aware!) ---
            bool inCar = (world.player.vehicleIdx >= 0 &&
                          world.player.vehicleIdx < static_cast<int>(world.vehicles.size()));

            float speedFrac = 0.0f;
            if (inCar) {
                const Vehicle& v = world.vehicles[world.player.vehicleIdx];
                speedFrac = std::clamp(std::abs(v.speed) / 24.0f, 0.0f, 1.0f);
                if (inPlay && world.cameraMode < 2 && manualOrbitCooldown <= 0.0f &&
                    std::abs(v.speed) > 1.2f && !testAccidentMode) {
                    float targetYaw = (v.speed >= -0.5f) ? v.heading : WrapAngle(v.heading + PI);
                    world.cameraYaw = LerpAngle(world.cameraYaw, targetYaw, (2.2f + 2.8f * speedFrac) * dt);
                }
            }

            bool playerOnFlyover = inCar
                                       ? world.vehicles[world.player.vehicleIdx].onFlyover
                                       : world.player.onFlyover;
            float playerGy = city.GetSurfaceHeight(world.player.pos.x, world.player.pos.y, playerOnFlyover);
            Vector3 desiredPos{};
            Vector3 desiredTarget{};
            float desiredFov = 56.0f;

            if (inOutcome) {
                // Dramatic upward pull-back camera during WASTED / BUSTED slow-mo!
                float elapsed = std::clamp(3.2f - world.outcomeTimer, 0.0f, 3.2f);
                float ang = world.cameraYaw + elapsed * 0.28f;
                float dist = 6.2f + elapsed * 2.2f;
                desiredTarget = {world.player.pos.x, playerGy + 1.2f, world.player.pos.y};
                desiredPos = {
                    world.player.pos.x - std::sin(ang) * dist,
                    playerGy + 3.6f + elapsed * 2.0f,
                    world.player.pos.y - std::cos(ang) * dist
                };
                desiredFov = 52.0f;
            } else if (world.cameraMode == 0 || world.cameraMode == 1) {
                float baseDist = inCar
                                     ? (world.cameraMode == 0 ? 7.8f : 11.4f)
                                     : (world.cameraMode == 0 ? 4.8f : 7.6f);
                float dist = (baseDist + 2.2f * speedFrac) * world.cameraZoom;
                float pitch = (world.cameraMode == 0 ? world.cameraPitch : world.cameraPitch + 0.11f);
                float lookAhead = inCar ? (3.2f + 4.5f * speedFrac) : 1.8f;

                float fx = std::sin(world.cameraYaw);
                float fz = std::cos(world.cameraYaw);

                float tx = world.player.pos.x + fx * lookAhead;
                float tz = world.player.pos.y + fz * lookAhead;
                float targetGy = city.GetSurfaceHeight(tx, tz, playerOnFlyover);
                float pitchLift = std::max(0.0f, (0.12f - pitch) * 10.5f);
                float targetY = targetGy + (inCar ? 1.65f : 1.48f) + pitchLift;

                float cx = world.player.pos.x - fx * dist * std::cos(pitch);
                float cz = world.player.pos.y - fz * dist * std::cos(pitch);
                float camGy = city.GetSurfaceHeight(cx, cz, playerOnFlyover);

                desiredTarget = {tx, targetY, tz};
                desiredPos = {
                    cx,
                    playerGy + (inCar ? 2.55f : 2.15f) + dist * std::sin(std::max(pitch, -0.05f)),
                    cz
                };
                // Never let camera clip below a hill crest behind the car!
                desiredPos.y = std::max(desiredPos.y, camGy + 1.55f);
                desiredFov = (world.cameraMode == 0 ? 57.0f : 60.0f) + 11.0f * speedFrac;
            } else {
                float h = (inCar ? (38.0f + 16.0f * speedFrac) : 34.0f) * world.cameraZoom;
                float d = (inCar ? (24.0f + 8.0f * speedFrac) : 20.0f) * world.cameraZoom;
                desiredTarget = {world.player.pos.x, playerGy + 1.0f, world.player.pos.y};
                desiredPos = {
                    world.player.pos.x - std::sin(world.cameraYaw) * d,
                    playerGy + h,
                    world.player.pos.y - std::cos(world.cameraYaw) * d
                };
                desiredFov = 45.0f;
            }

            if (!camInitialized) {
                smoothCamPos = desiredPos;
                smoothCamTarget = desiredTarget;
                camInitialized = true;
            } else if (inPlay || inOutcome) {
                float posRate = std::min(1.0f, 8.5f * dt);
                float tgtRate = std::min(1.0f, 11.0f * dt);
                smoothCamPos.x += (desiredPos.x - smoothCamPos.x) * posRate;
                smoothCamPos.y += (desiredPos.y - smoothCamPos.y) * posRate;
                smoothCamPos.z += (desiredPos.z - smoothCamPos.z) * posRate;
                smoothCamTarget.x += (desiredTarget.x - smoothCamTarget.x) * tgtRate;
                smoothCamTarget.y += (desiredTarget.y - smoothCamTarget.y) * tgtRate;
                smoothCamTarget.z += (desiredTarget.z - smoothCamTarget.z) * tgtRate;
            }

            camera.position = smoothCamPos;
            camera.target = smoothCamTarget;
            if (world.cameraShake > 0.01f && inPlay) {
                float amp = world.cameraShake * 0.42f;
                float sx = std::sin(timeSec * 47.0f) * amp;
                float sy = std::cos(timeSec * 61.0f) * amp * 0.65f;
                float sz = std::sin(timeSec * 53.0f + 1.3f) * amp;
                camera.position.x += sx;
                camera.position.y += sy;
                camera.position.z += sz;
                camera.target.x += sx * 0.55f;
                camera.target.y += sy * 0.55f;
                camera.target.z += sz * 0.55f;
            }
            camera.fovy += (desiredFov - camera.fovy) * std::min(1.0f, 5.0f * dt);
        }

        Vector2 cf{camera.target.x - camera.position.x, camera.target.z - camera.position.z};
        float cfl = std::hypot(cf.x, cf.y);
        if (cfl > 1e-4f) {
            world.cameraForwardXZ = {cf.x / cfl, cf.y / cfl};
        }

        Vector2 focusPos = ((world.intro.active || world.screen == GameScreen::MainMenu) && drawIntroA320)
                               ? introPlaneXZ
                               : world.player.pos;
        bool focusOnFlyover = !((world.intro.active || world.screen == GameScreen::MainMenu) && drawIntroA320) &&
                              ((world.player.vehicleIdx >= 0 && world.player.vehicleIdx < static_cast<int>(world.vehicles.size()))
                                   ? world.vehicles[world.player.vehicleIdx].onFlyover
                                   : world.player.onFlyover);
        float focusY = city.GetSurfaceHeight(focusPos.x, focusPos.y, focusOnFlyover);

        // Gather dynamic lights (headlights, Banda fire barricades, police sirens, sodium streetlamps)
        CollectDynamicLights(world, city, timeSec,
                             renderer.GetLoadSheddingBlend(), renderer.GetNightFactor(),
                             dynamicLights);
        renderer.UpdateFrame(camera, focusPos, timeSec,
                             world.timeOfDay, world.loadShedding, world.monsoonRain,
                             world.graphicsQuality, dt, dynamicLights);

        // =====================================================================
        // PASS 1: Real-Time Directional Sun Shadow Map Pass (MED/HIGH)
        // =====================================================================
        if (world.graphicsQuality > 0) {
            renderer.BeginShadowPass(focusPos, focusY);
            city.DrawShadowCasters(focusPos, assets);
            if (drawIntroA320) {
                DrawIntroHeroA320(city, assets, renderer, introPlaneXZ, introPlaneAgl, introPlaneFlare, timeSec, true);
            }
            for (const auto& v : world.vehicles) {
                if (std::hypot(v.pos.x - focusPos.x, v.pos.y - focusPos.y) > 120.0f) continue;
                DrawVehicleShadow3D(v, city, assets);
            }
            DrawNPCs3D(world, city, assets, renderer, true);
            if (world.player.vehicleIdx < 0) {
                DrawCharacter3D(city, assets, renderer, CharacterModelId::Bikram,
                                world.player.pos, world.player.heading,
                                world.player.walkCycle, world.player.moveSpeed,
                                world.player.punchTimer, world.player.hurtFlash, true, true, false,
                                world.screen == GameScreen::Wasted, world.player.weapon,
                                world.player.onFlyover);
            }
            renderer.EndShadowPass();
        }

        // =====================================================================
        // PASS 2: Full PBR-Lit 3D World + Himalayan Sky + Wet Reflections -> FBO
        // =====================================================================
        renderer.BeginScenePass(camera);

        bool hideStaticAirportJet = world.intro.active || (world.screen == GameScreen::MainMenu);
        city.Draw(focusPos, world.cameraForwardXZ, world.cameraMode,
                  world.loadShedding, timeSec, assets, renderer, hideStaticAirportJet);
        DrawBloodDecals3D(world, city);
        if (drawIntroA320) {
            DrawIntroHeroA320(city, assets, renderer, introPlaneXZ, introPlaneAgl, introPlaneFlare, timeSec, false);
        }
        DrawMissionMarkers3D(world, city, assets, renderer, timeSec);

        const float camFx = world.cameraForwardXZ.x;
        const float camFz = world.cameraForwardXZ.y;
        const float camRx = -camFz;
        const float camRz = camFx;
        for (const auto& v : world.vehicles) {
            float dx = v.pos.x - focusPos.x;
            float dz = v.pos.y - focusPos.y;
            if (dx * dx + dz * dz > 200.0f * 200.0f) continue;
            float cx = v.pos.x - camera.position.x;
            float cz = v.pos.y - camera.position.z;
            float ahead = cx * camFx + cz * camFz;
            if (ahead < -10.0f) continue;
            float lat = std::abs(cx * camRx + cz * camRz);
            if (lat > ahead * 1.15f + 16.0f) continue;
            DrawVehicle3D(v, city, assets, renderer, world.loadShedding, timeSec);
        }

        DrawNPCs3D(world, city, assets, renderer, false);
        if (world.player.vehicleIdx < 0) {
            DrawCharacter3D(city, assets, renderer, CharacterModelId::Bikram,
                            world.player.pos, world.player.heading,
                            world.player.walkCycle, world.player.moveSpeed,
                            world.player.punchTimer, world.player.hurtFlash, true, false, inPlay,
                            world.screen == GameScreen::Wasted, world.player.weapon,
                            world.player.onFlyover);
        }

        DrawParticles3D(world);
        renderer.DrawRainStreaks3D(camera, timeSec);
        renderer.EndScenePass();

        // =====================================================================
        // PASS 3: Quarter-Res Bloom + ACES Tone Mapping + Color Grade + HUD/Menus
        // =====================================================================
        BeginDrawing();
        ClearBackground(BLACK);
        float dmgFlash = std::clamp(world.player.hurtFlash * 3.5f, 0.0f, 1.0f);
        renderer.DrawPostProcessedToScreen(dmgFlash);

        if (world.screen == GameScreen::Playing) {
            bool hidePromoHud = recordPromoMode && !world.intro.active &&
                                (promoStage == 2 || promoStage == 3 || promoStage == 4 || promoStage == 6);
            if (!hidePromoHud) {
                DrawHUD(world, city, camera, timeSec, showHelp, audio);
            }
        } else {
            if (world.screen == GameScreen::Paused || world.screen == GameScreen::Wasted ||
                world.screen == GameScreen::Busted) {
                DrawHUD(world, city, camera, timeSec, false, audio);
            }
            MenuAction act = UpdateAndDrawMenus(world, audio, timeSec);
            if (act != MenuAction::None) {
                ExecuteMenuAction(act);
            }
        }
        EndDrawing();

#ifndef __EMSCRIPTEN__
        if (recordPromoMode && promoPipe) {
            Image fb = LoadImageFromScreen();
            if (fb.data && fb.width == 1280 && fb.height == 720) {
                std::fwrite(fb.data, 1, static_cast<size_t>(fb.width) * fb.height * 4, promoPipe);
            }
            UnloadImage(fb);
        }
#endif

        // Reset one-shot mobile touch presses after being consumed this frame
        world.touch.interactPressed = false;
        world.touch.attackPressed = false;
        world.touch.hornPressed = false;
        world.touch.skipPressed = false;
        world.touch.pausePressed = false;
        world.touch.weaponSwitchPressed = false;

        ++frameCounter;
        if (recordPromoMode) {
            if (frameCounter % 90 == 0) {
                std::cout << "[Promo] Rendered frame " << frameCounter << " / 1140 ("
                          << (frameCounter / 30) << "s / 38s)\n" << std::flush;
            }
            if (frameCounter >= 1140) {
                shouldStop = true;
            }
        } else {
            const int targetShotFrame = testAccidentMode ? 32 : 90;
            if (!screenshotPath.empty() && frameCounter >= targetShotFrame) {
                std::cout << "[Benchmark] Steady-state FPS at frame " << frameCounter << ": " << GetFPS() << "\n";
                TakeScreenshot(screenshotPath.c_str());
                shouldStop = true;
            }
        }
    }
};

#ifdef __EMSCRIPTEN__
void EmscriptenFrameCallback(void* arg) {
    static_cast<GameApp*>(arg)->StepFrame();
}
#endif

} // namespace

#ifdef __EMSCRIPTEN__
extern "C" {
EMSCRIPTEN_KEEPALIVE void SetTouchAxes(float fwd, float steer, int handbrake) {
    if (!g_activeApp) return;
    g_activeApp->world.touch.fwd = std::clamp(fwd, -1.0f, 1.0f);
    g_activeApp->world.touch.steer = std::clamp(steer, -1.0f, 1.0f);
    g_activeApp->world.touch.handbrake = (handbrake != 0);
    g_activeApp->world.touch.active = true;
}

EMSCRIPTEN_KEEPALIVE void TriggerTouchButton(int btnId) {
    if (!g_activeApp) return;
    g_activeApp->world.touch.active = true;
    switch (btnId) {
        case 0: g_activeApp->world.touch.interactPressed = true; break;
        case 1: g_activeApp->world.touch.attackPressed = true; break;
        case 2: g_activeApp->world.touch.hornPressed = true; break;
        case 3: g_activeApp->world.touch.skipPressed = true; break;
        case 4: g_activeApp->world.touch.pausePressed = true; break;
        case 5: g_activeApp->world.touch.weaponSwitchPressed = true; break;
        default: break;
    }
}

EMSCRIPTEN_KEEPALIVE int RescanRadioMusicWeb() {
    if (!g_activeApp) return 0;
    g_activeApp->audio.EnsureUnlocked();
    g_activeApp->audio.RescanRadioMusic();
    int total = g_activeApp->audio.GetRadioTrackCount();
    if (total > 0) {
        g_activeApp->world.settings.radioOn = true;
        g_activeApp->world.mission.bannerTitle = "FM: " + g_activeApp->audio.GetRadioStationName();
        g_activeApp->world.mission.bannerSub = "Now Playing: " + g_activeApp->audio.GetRadioTrackName() + "  ([J] Stn  [K] Next)";
        g_activeApp->world.mission.bannerTimer = 3.2f;
    }
    return total;
}
}
#endif

int main(int argc, char** argv) {
    std::string screenshotPath;
    std::string promoVideoPath;
    std::string startLandmark;
    std::string startWeapon;
    bool startLoadShedding = false;
    bool startInCar = false;
    bool startRain = false;
    bool forceMenu = false;
    bool forceWasted = false;
    bool forceBusted = false;
    float startTime = 16.85f; // Rich golden-hour Himalayan sunset for dramatic TIA A320 landing!
#ifdef __EMSCRIPTEN__
    int startQuality = 1; // Medium balanced preset by default on WebGL2
#else
    int startQuality = 2;
#endif
    int startMission = -1;
    bool hasCustomPos = false;
    Vector2 customPos{0.0f, 0.0f};
    bool hasCustomYaw = false;
    float customYawDeg = 0.0f;
    bool startOnFlyover = false;
    bool showVehicleLineup = false;
    bool hasIntroFrame = false;
    float introFrameSec = 0.0f;
    bool testAccidentMode = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--screenshot") == 0 && i + 1 < argc) {
            screenshotPath = argv[++i];
        } else if (std::strcmp(argv[i], "--landmark") == 0 && i + 1 < argc) {
            startLandmark = argv[++i];
        } else if (std::strcmp(argv[i], "--loadshedding") == 0) {
            startLoadShedding = true;
        } else if (std::strcmp(argv[i], "--incar") == 0) {
            startInCar = true;
        } else if (std::strcmp(argv[i], "--rain") == 0) {
            startRain = true;
        } else if (std::strcmp(argv[i], "--time") == 0 && i + 1 < argc) {
            startTime = std::stof(argv[++i]);
        } else if (std::strcmp(argv[i], "--quality") == 0 && i + 1 < argc) {
            startQuality = std::clamp(std::stoi(argv[++i]), 0, 2);
        } else if (std::strcmp(argv[i], "--mission") == 0 && i + 1 < argc) {
            const char* mArg = argv[++i];
            if (std::strcmp(mArg, "yango1") == 0) {
                startMission = static_cast<int>(MissionStage::M0_YangoFirstRide);
            } else if (std::strcmp(mArg, "yango2") == 0) {
                startMission = static_cast<int>(MissionStage::M0_YangoSecondRide);
            } else {
                startMission = std::stoi(mArg);
            }
        } else if (std::strcmp(argv[i], "--pos") == 0 && i + 2 < argc) {
            customPos.x = std::stof(argv[++i]);
            customPos.y = std::stof(argv[++i]);
            hasCustomPos = true;
        } else if (std::strcmp(argv[i], "--yaw") == 0 && i + 1 < argc) {
            customYawDeg = std::stof(argv[++i]);
            hasCustomYaw = true;
        } else if (std::strcmp(argv[i], "--flyover") == 0) {
            startOnFlyover = true;
        } else if (std::strcmp(argv[i], "--lineup") == 0) {
            showVehicleLineup = true;
        } else if (std::strcmp(argv[i], "--intro-frame") == 0 && i + 1 < argc) {
            hasIntroFrame = true;
            introFrameSec = std::stof(argv[++i]);
        } else if (std::strcmp(argv[i], "--test-accident") == 0) {
            testAccidentMode = true;
        } else if (std::strcmp(argv[i], "--menu") == 0) {
            forceMenu = true;
        } else if (std::strcmp(argv[i], "--wasted") == 0) {
            forceWasted = true;
        } else if (std::strcmp(argv[i], "--busted") == 0) {
            forceBusted = true;
        } else if (std::strcmp(argv[i], "--weapon") == 0 && i + 1 < argc) {
            startWeapon = argv[++i];
        } else if (std::strcmp(argv[i], "--record-promo") == 0 && i + 1 < argc) {
            promoVideoPath = argv[++i];
        }
    }

    const bool recordPromo = !promoVideoPath.empty();
    SetConfigFlags(recordPromo ? FLAG_MSAA_4X_HINT : (FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT));
    InitWindow(1280, 720, "Kathmandu: Broken Meter — KTM Engine 3.0");
    SetExitKey(KEY_NULL); // ESC opens Pause Menu instead of hard-exiting!
#ifndef __EMSCRIPTEN__
    SetTargetFPS(recordPromo ? 0 : 60);
#endif

    GameApp* app = new GameApp();
    g_activeApp = app;
    app->screenshotPath = screenshotPath;
    app->promoVideoPath = promoVideoPath;
    app->recordPromoMode = recordPromo;
    app->hasIntroFrame = hasIntroFrame;
    app->testAccidentMode = testAccidentMode;
    app->showHelp = screenshotPath.empty() && !recordPromo;
    app->dynamicLights.reserve(WorldRenderer::kMaxLights);

    app->renderer.Init(GetScreenWidth(), GetScreenHeight());
    app->assets.Load(app->renderer);
    app->audio.Init();
    if (recordPromo) {
        app->audio.ToggleMute(); // Offline frame-accurate audio track is mixed separately
    }
    app->city.Load(FindMapPath(), app->renderer);

    auto& world = app->world;
    auto& city = app->city;
    auto& audio = app->audio;

    world.mapSourceOsm = city.IsLoadedFromOSM() ? 1 : 0;
    world.cameraMode = 0;
    world.loadShedding = startLoadShedding;
    world.monsoonRain = startRain;
    world.timeOfDay = startTime;
    world.graphicsQuality = startQuality;
    LoadSettingsOnly(world);
    world.hasSaveFile = HasSavedGame();
    SpawnInitialVehicles(world, city);
    InitAct1Missions(world, city);

    bool directCliPlay = recordPromo || hasIntroFrame || testAccidentMode || startMission >= 0 || startInCar ||
                         !startLandmark.empty() || hasCustomPos || showVehicleLineup ||
                         forceWasted || forceBusted || !startWeapon.empty();

    if (forceMenu || !directCliPlay) {
        world.screen = GameScreen::MainMenu;
        world.menuCursor = 0;
    } else {
        world.screen = GameScreen::Playing;
    }

    // Handle deterministic --intro-frame CLI capture or auto-skip intro when jumping straight to gameplay/landmarks
    if (recordPromo) {
        world.intro.active = true;
        world.intro.timer = 1.60f;
#ifndef __EMSCRIPTEN__
        std::string cmd = "ffmpeg -y -loglevel warning -f rawvideo -pix_fmt rgba -s 1280x720 -r 30 -i - "
                          "-c:v libx264 -preset fast -crf 17 -pix_fmt yuv420p \"" + promoVideoPath + "\"";
        app->promoPipe = popen(cmd.c_str(), "w");
        if (!app->promoPipe) {
            std::cerr << "[Promo] Failed to launch ffmpeg pipe!\n";
        }
#endif
    } else if (hasIntroFrame) {
        if (introFrameSec >= world.intro.duration) {
            FinishIntroStartYango(world, city, false);
            world.cameraYaw = world.player.heading;
            world.cameraPitch = 0.14f;
            if (!screenshotPath.empty()) world.mission.bannerTimer = 0.0f;
        } else {
            world.intro.active = true;
            world.intro.timer = std::max(0.0f, introFrameSec);
        }
    } else if (directCliPlay) {
        FinishIntroStartYango(world, city, false);
        world.cameraYaw = world.player.heading;
        world.cameraPitch = 0.16f;
        if (!screenshotPath.empty()) world.mission.bannerTimer = 0.0f;
    }

    if (startMission >= 0) {
        JumpToMissionStage(world, city, static_cast<MissionStage>(startMission));
        world.mission.dialogQueue.clear();
        if (startRain) world.monsoonRain = true;
        if (startTime != 16.85f) world.timeOfDay = startTime;
    }

    if (startInCar && !world.vehicles.empty()) {
        world.player.vehicleIdx = 0;
        world.player.pos = world.vehicles[0].pos;
        world.player.heading = world.vehicles[0].heading;
        world.mission.dialogQueue.clear();
    }
    if (!startLandmark.empty()) {
        world.mission.dialogQueue.clear();
        std::string prettyName = startLandmark;
        for (const auto& lm : city.GetLandmarks()) {
            if (lm.id == startLandmark) { prettyName = lm.name; break; }
        }
        QuickVisitLandmark(world, city, audio, startLandmark, prettyName);
        if (!screenshotPath.empty()) world.mission.bannerTimer = 0.0f;
    } else if (!world.bandaBarricades.empty()) {
        Vector2 bPos = world.bandaBarricades[0].pos;
        world.cameraYaw = std::atan2(bPos.x - world.player.pos.x, bPos.y - world.player.pos.y);
    } else if (!world.intro.active) {
        world.cameraYaw = world.player.heading;
    }

    if (hasCustomPos) {
        world.mission.dialogQueue.clear();
        Vector2 rp = startOnFlyover ? customPos : city.FindNearestRoadPoint(customPos, true);
        if (world.player.vehicleIdx >= 0 && world.player.vehicleIdx < static_cast<int>(world.vehicles.size())) {
            Vehicle& v = world.vehicles[world.player.vehicleIdx];
            v.pos = rp;
            v.onFlyover = startOnFlyover;
            if (!startOnFlyover) city.UpdateFlyoverLayer(v.pos, v.onFlyover);
            if (hasCustomYaw) v.heading = customYawDeg * DEG2RAD;
            world.player.pos = rp;
            world.player.heading = v.heading;
            world.player.onFlyover = v.onFlyover;
        } else {
            world.player.pos = rp;
            world.player.onFlyover = startOnFlyover;
            if (!startOnFlyover) city.UpdateFlyoverLayer(world.player.pos, world.player.onFlyover);
            if (hasCustomYaw) world.player.heading = customYawDeg * DEG2RAD;
        }
    }
    if (hasCustomYaw) {
        world.cameraYaw = customYawDeg * DEG2RAD;
    }
    if (!startWeapon.empty()) {
        if (world.player.vehicleIdx >= 0 && world.player.vehicleIdx < static_cast<int>(world.vehicles.size())) {
            const Vehicle& v = world.vehicles[world.player.vehicleIdx];
            world.player.pos = {v.pos.x + std::cos(v.heading) * 3.2f, v.pos.y - std::sin(v.heading) * 3.2f};
            city.ResolveCircleCollision(world.player.pos, 0.55f);
        }
        world.player.vehicleIdx = -1;
        world.player.hasLathi = true;
        world.player.hasKhukuri = true;
        if (startWeapon == "khukuri") world.player.weapon = PlayerWeapon::Khukuri;
        else if (startWeapon == "lathi") world.player.weapon = PlayerWeapon::BambooLathi;
    }
    if (forceWasted) {
        world.player.vehicleIdx = -1;
        world.player.health = 0.0f;
        world.screen = GameScreen::Wasted;
        world.outcomeTimer = 2.2f;
    } else if (forceBusted) {
        world.player.wantedStars = 3;
        world.screen = GameScreen::Busted;
        world.outcomeTimer = 2.2f;
    }
    if (testAccidentMode && !world.vehicles.empty()) {
        world.mission.dialogQueue.clear();
        world.mission.bannerTimer = 0.0f;
        Vehicle& cab = world.vehicles[0];
        Vector2 roadPt = city.FindNearestRoadPoint({-24.0f, 34.0f}, true);
        cab.pos = roadPt;
        cab.heading = PI * 0.5f;
        cab.speed = 15.5f;
        cab.lateralVel = 0.0f;
        world.player.vehicleIdx = 0;
        world.player.pos = cab.pos;
        world.player.heading = cab.heading;
        world.cameraYaw = cab.heading - 0.34f;
        world.cameraPitch = 0.24f;
        world.cameraZoom = 1.05f;

        NPC victim;
        victim.role = NPCRole::Civilian;
        victim.name = "Jaywalker";
        victim.pos = {cab.pos.x + 6.2f, cab.pos.y + 0.15f};
        victim.heading = 0.0f;
        victim.health = victim.maxHealth = 60.0f;
        victim.shirtColor = Color{218, 178, 62, 255};
        victim.pantsColor = Color{38, 44, 58, 255};
        world.npcs.push_back(victim);
    }
    if (showVehicleLineup) {
        world.mission.dialogQueue.clear();
        Vector2 base = city.GetLandmarkPos("singha_durbar");
        Vector2 plaza = {base.x - 11.0f, base.y + 42.0f};
        world.player.vehicleIdx = -1;
        world.player.pos = {plaza.x + 12.0f, plaza.y + 24.5f};
        world.player.heading = PI;
        world.cameraYaw = PI;
        world.cameraPitch = 0.22f;
        world.cameraZoom = 1.65f;
        VehicleType backRow[5] = {
            VehicleType::SajhaBus, VehicleType::NepalYatayat, VehicleType::GoldenBus,
            VehicleType::RiddhiSiddhiBus, VehicleType::WaterTanker
        };
        const float backX[5] = {0.5f, 6.2f, 12.0f, 17.8f, 23.4f};
        for (int k = 0; k < 5; ++k) {
            Vehicle v = CreateVehicle(backRow[k], {plaza.x + backX[k], plaza.y - 4.0f}, 0.35f);
            v.isAI = false;
            world.vehicles.push_back(v);
        }
        VehicleType frontRow[5] = {
            VehicleType::PoliceJeep, VehicleType::MarutiTaxi, VehicleType::Microbus,
            VehicleType::PulsarBike, VehicleType::ThugSUV
        };
        const float frontX[5] = {2.2f, 7.6f, 12.6f, 16.8f, 21.0f};
        for (int k = 0; k < 5; ++k) {
            Vehicle v = CreateVehicle(frontRow[k], {plaza.x + frontX[k], plaza.y + 6.5f}, 0.45f);
            v.isAI = false;
            world.vehicles.push_back(v);
        }
    }

    app->camera.up = {0.0f, 1.0f, 0.0f};
    app->camera.fovy = 56.0f;
    app->camera.projection = CAMERA_PERSPECTIVE;

    bool initOnFlyover = (world.player.vehicleIdx >= 0 && world.player.vehicleIdx < static_cast<int>(world.vehicles.size()))
                             ? world.vehicles[world.player.vehicleIdx].onFlyover
                             : world.player.onFlyover;
    float initGy = city.GetSurfaceHeight(world.player.pos.x, world.player.pos.y, initOnFlyover);
    app->smoothCamPos = {world.player.pos.x, initGy + 4.0f, world.player.pos.y + 8.0f};
    app->smoothCamTarget = {world.player.pos.x, initGy + 1.7f, world.player.pos.y};

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(EmscriptenFrameCallback, app, 0, 1);
#else
    while (!WindowShouldClose() && !app->shouldStop) {
        app->StepFrame();
    }
    if (app->promoPipe) {
        pclose(app->promoPipe);
        app->promoPipe = nullptr;
        std::cout << "[Promo] Saved raw gameplay capture to " << app->promoVideoPath << "\n";
    }
    app->city.Unload();
    app->assets.Unload();
    app->renderer.Shutdown();
    app->audio.Shutdown();
    g_activeApp = nullptr;
    delete app;
    CloseWindow();
#endif
    return 0;
}
