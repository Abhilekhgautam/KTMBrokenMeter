#include "hud.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace {

std::string FormatNPR(int amount) {
    std::string s = std::to_string(std::max(0, amount));
    int n = static_cast<int>(s.size());
    if (n <= 3) return "Rs. " + s;
    std::string tail = s.substr(n - 3);
    std::string head = s.substr(0, n - 3);
    std::string grouped;
    for (int i = 0; i < static_cast<int>(head.size()); ++i) {
        int rem = static_cast<int>(head.size()) - i;
        grouped.push_back(head[i]);
        if (rem > 1 && (rem - 1) % 2 == 0) grouped.push_back(',');
    }
    return "Rs. " + grouped + "," + tail;
}

void DrawLandmarkLabels3D(const WorldState& world, const CityMap& city, const Camera3D& camera) {
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    Vector2 pPos = world.player.pos;

    Vector3 camFwd{
        camera.target.x - camera.position.x,
        camera.target.y - camera.position.y,
        camera.target.z - camera.position.z
    };
    float camFwdLen = std::sqrt(camFwd.x * camFwd.x + camFwd.y * camFwd.y + camFwd.z * camFwd.z);
    if (camFwdLen > 1e-4f) {
        camFwd.x /= camFwdLen;
        camFwd.y /= camFwdLen;
        camFwd.z /= camFwdLen;
    }

    for (const auto& lm : city.GetLandmarks()) {
        float dist = std::hypot(lm.pos.x - pPos.x, lm.pos.y - pPos.y);
        if (dist > 340.0f) continue;

        float gy = city.GetTerrainHeight(lm.pos.x, lm.pos.y);
        float labelY = gy + 20.0f;
        if (lm.id == "dharahara") labelY = gy + 64.0f;
        else if (lm.id == "narayanhiti") labelY = gy + 49.0f;
        else if (lm.id == "boudhanath") labelY = gy + 38.0f;
        else if (lm.id == "eyeplex_mall" || lm.id == "baneshwor_plaza") labelY = gy + 37.0f;
        else if (lm.id == "everest_hotel") labelY = gy + 36.0f;
        else if (lm.id == "swayambhunath") labelY = gy + 32.0f;
        else if (lm.id == "singha_durbar") labelY = gy + 29.0f;
        else if (lm.id == "fun_park") labelY = gy + 28.0f;
        else if (lm.id == "ghantaghar") labelY = gy + 26.0f;
        else if (lm.id == "liverpool_college") labelY = gy + 27.5f;
        else if (lm.id == "sansad_bhawan" || lm.id == "civil_hospital") labelY = gy + 24.0f;
        else if (lm.id == "airport") labelY = gy + 34.0f;
        else if (lm.id == "naxal_bhagwati") labelY = gy + 21.0f;
        else if (lm.id == "patan_durbar" || lm.id == "basantapur" || lm.id == "pashupatinath" || lm.id == "asan") labelY = gy + 18.0f;
        else if (lm.id == "nagpokhari" || lm.id == "kamalpokhari") labelY = gy + 16.0f;
        else if (lm.id == "gwarko") labelY = gy + 16.5f;
        else if (lm.id == "bijulibazar_bridge") labelY = gy + 15.0f;
        else if (lm.id == "akashe_pul" || lm.id == "koteshwor_akashe_pul" || lm.id == "kalanki_underpass" ||
                 lm.id == "singha_durbar_east_gate") labelY = gy + 12.5f;
        else if (lm.id == "maitighar" || lm.id == "sajan_garage" || lm.id == "baneshwor_chowk") labelY = gy + 8.5f;
        else labelY = gy + 11.0f;

        Vector3 wp{lm.pos.x, labelY, lm.pos.y};
        Vector3 toLm{wp.x - camera.position.x, wp.y - camera.position.y, wp.z - camera.position.z};
        float toLen = std::sqrt(toLm.x * toLm.x + toLm.y * toLm.y + toLm.z * toLm.z);
        if (toLen < 1.0f) continue;
        float dot = (toLm.x * camFwd.x + toLm.y * camFwd.y + toLm.z * camFwd.z) / toLen;
        if (dot < 0.25f) continue; // Skip landmarks behind or far outside camera cone!

        Vector2 screen = GetWorldToScreen(wp, camera);
        if (screen.x < 40 || screen.x > sw - 40 || screen.y < 122 || screen.y > sh - 85) continue;

        Color accent = Color{252, 206, 56, 235};
        if (lm.id == "civil_hospital") accent = Color{255, 86, 86, 245};
        else if (lm.id == "liverpool_college") accent = Color{255, 114, 126, 245};
        else if (lm.id == "sajan_garage") accent = Color{80, 240, 155, 245};
        else if (lm.id == "fun_park") accent = Color{255, 118, 212, 245};
        else if (lm.id == "boudhanath" || lm.id == "swayambhunath" || lm.id == "pashupatinath" ||
                 lm.id == "patan_durbar" || lm.id == "basantapur" || lm.id == "naxal_bhagwati") accent = Color{255, 178, 62, 245};
        else if (lm.id == "singha_durbar" || lm.id == "singha_durbar_east_gate" || lm.id == "narayanhiti" ||
                 lm.id == "dharahara" || lm.id == "everest_hotel") accent = Color{245, 224, 140, 245};
        else if (lm.id == "nagpokhari" || lm.id == "kamalpokhari") accent = Color{92, 226, 242, 245};
        else if (lm.id == "eyeplex_mall" || lm.id == "baneshwor_plaza" || lm.id == "akashe_pul" ||
                 lm.id == "bijulibazar_bridge" || lm.id == "koteshwor_akashe_pul" || lm.id == "kalanki_underpass" ||
                 lm.id == "gwarko" || lm.id == "anamnagar" || lm.id == "sankhamul" ||
                 lm.id == "kalanki" || lm.id == "koteshwor" || lm.id == "maharajgunj" || lm.id == "airport") accent = Color{118, 224, 255, 245};

        int tw = MeasureText(lm.name.c_str(), 13);
        int bx = static_cast<int>(screen.x) - tw / 2 - 8;
        int by = static_cast<int>(screen.y) - 11;
        DrawRectangleRounded({static_cast<float>(bx), static_cast<float>(by),
                              static_cast<float>(tw + 16), 22.0f},
                             0.35f, 4, Color{14, 16, 22, 195});
        DrawRectangleRoundedLinesEx({static_cast<float>(bx), static_cast<float>(by),
                                     static_cast<float>(tw + 16), 22.0f},
                                    0.35f, 4, 1.2f, accent);
        DrawText(lm.name.c_str(), bx + 8, by + 4, 13, accent);
    }
}

void DrawMinimap(const WorldState& world, const CityMap& city, int /*sw*/, int sh, float timeSec) {
    const int mapSize = 196;
    const int pad = 18;
    const int x0 = pad;
    const int y0 = sh - mapSize - pad;
    const float cx = x0 + mapSize * 0.5f;
    const float cy = y0 + mapSize * 0.5f;
    const float radarRange = 340.0f; // Wide Ring Road radar view!
    const float scale = (mapSize * 0.5f) / radarRange;

    DrawRectangleRounded({static_cast<float>(x0 - 4), static_cast<float>(y0 - 4),
                          static_cast<float>(mapSize + 8), static_cast<float>(mapSize + 8)},
                         0.08f, 6, Color{14, 16, 22, 225});
    DrawRectangle(x0, y0, mapSize, mapSize, Color{24, 28, 34, 235});

    BeginScissorMode(x0, y0, mapSize, mapSize);

    Vector2 pPos = world.player.pos;
    auto worldToMap = [&](Vector2 wp) -> Vector2 {
        return {cx + (wp.x - pPos.x) * scale, cy + (wp.y - pPos.y) * scale};
    };

    static std::vector<int> nearRoadIndices;
    city.QueryRoadsInRadius(pPos, radarRange + 50.0f, nearRoadIndices);
    const auto& allRoads = city.GetRoads();
    for (int rIdx : nearRoadIndices) {
        const auto& r = allRoads[rIdx];
        Color rc = (r.kind == "main") ? Color{156, 162, 174, 225}
                 : (r.kind == "secondary") ? Color{118, 125, 138, 200}
                 : (r.kind == "galli") ? Color{122, 92, 76, 165}
                                       : Color{82, 88, 98, 175};
        float thick = (r.kind == "main") ? 2.6f : (r.kind == "secondary" ? 1.8f : 1.1f);
        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            if (std::abs(a.x - pPos.x) > radarRange + 50.0f && std::abs(b.x - pPos.x) > radarRange + 50.0f) continue;
            if (std::abs(a.y - pPos.y) > radarRange + 50.0f && std::abs(b.y - pPos.y) > radarRange + 50.0f) continue;
            DrawLineEx(worldToMap(a), worldToMap(b), thick, rc);
        }
    }

    // Landmark pins on radar (Hospital red cross, Heritage saffron diamonds, Ring Road cyan pins)
    for (const auto& lm : city.GetLandmarks()) {
        Vector2 mp = worldToMap(lm.pos);
        if (lm.id == "civil_hospital") {
            DrawRectangle(static_cast<int>(mp.x - 4), static_cast<int>(mp.y - 1), 9, 3, Color{255, 72, 72, 240});
            DrawRectangle(static_cast<int>(mp.x - 1), static_cast<int>(mp.y - 4), 3, 9, Color{255, 72, 72, 240});
        } else if (lm.id == "sajan_garage") {
            DrawCircleV(mp, 4.0f, Color{65, 235, 145, 235});
        } else if (lm.id == "boudhanath" || lm.id == "swayambhunath" || lm.id == "pashupatinath" ||
                   lm.id == "patan_durbar" || lm.id == "basantapur" || lm.id == "dharahara" ||
                   lm.id == "naxal_bhagwati") {
            DrawPoly(mp, 4, 5.0f, 0.0f, Color{255, 168, 48, 240});
        } else if (lm.id == "singha_durbar" || lm.id == "narayanhiti" || lm.id == "sansad_bhawan" ||
                   lm.id == "maitighar" || lm.id == "ghantaghar" || lm.id == "thamel") {
            DrawPoly(mp, 4, 4.5f, 0.0f, Color{252, 214, 92, 230});
        } else if (lm.id == "fun_park") {
            DrawCircleV(mp, 4.2f, Color{255, 118, 212, 235});
        } else {
            DrawCircleV(mp, 3.0f, Color{112, 215, 245, 200});
        }
    }

    for (int i = 0; i < static_cast<int>(world.vehicles.size()); ++i) {
        if (i == world.player.vehicleIdx) continue;
        const auto& v = world.vehicles[i];
        if (v.smashed) continue;
        Vector2 mp = worldToMap(v.pos);
        if (v.isMissionTarget) {
            bool smash = (v.type == VehicleType::Microbus || v.type == VehicleType::ThugSUV);
            Color mc = smash ? Color{255, 62, 52, 255} : Color{56, 222, 255, 255};
            DrawCircleV(mp, 4.4f, mc);
        } else if (v.isHostile) {
            DrawCircleV(mp, 4.0f, Color{255, 58, 58, 255});
        } else if (v.isPolice) {
            Color pc = (static_cast<int>(timeSec * 6.0f) % 2 == 0) ? RED : SKYBLUE;
            DrawCircleV(mp, 3.8f, pc);
        } else if (i == 0) {
            DrawCircleV(mp, 3.8f, Color{250, 210, 48, 255});
        } else {
            DrawCircleV(mp, 2.1f, Color{175, 185, 200, 170});
        }
    }

    // Active Act 3 Banda burning barricades on minimap
    for (const auto& bar : world.bandaBarricades) {
        Vector2 mp = worldToMap(bar.pos);
        float flick = 3.8f + 1.0f * std::sin(timeSec * 12.0f + bar.pos.x);
        DrawCircleV(mp, flick, Color{255, 132, 34, 240});
    }

    for (const auto& npc : world.npcs) {
        if (!npc.alive || !npc.active) continue;
        if (npc.isYangoPassenger) {
            DrawCircleV(worldToMap(npc.pos), 4.6f, Color{242, 38, 48, 255});
            DrawCircleLines(static_cast<int>(worldToMap(npc.pos).x),
                            static_cast<int>(worldToMap(npc.pos).y), 5.8f, WHITE);
        } else if (npc.role == NPCRole::LoanSharkGoon) {
            DrawCircleV(worldToMap(npc.pos), 3.6f, Color{255, 64, 64, 255});
        } else if (npc.role == NPCRole::Ally) {
            DrawCircleV(worldToMap(npc.pos), 4.0f, Color{72, 232, 220, 255});
        }
    }

    float h = world.player.heading;
    Vector2 tip = {cx + std::sin(h) * 8.0f, cy + std::cos(h) * 8.0f};
    Vector2 left = {cx + std::sin(h + 2.4f) * 6.0f, cy + std::cos(h + 2.4f) * 6.0f};
    Vector2 right = {cx + std::sin(h - 2.4f) * 6.0f, cy + std::cos(h - 2.4f) * 6.0f};
    DrawTriangle(tip, right, left, Color{255, 224, 64, 255});

    EndScissorMode();

    if (world.mission.hasTarget) {
        Vector2 rel = {(world.mission.targetPos.x - pPos.x) * scale,
                       (world.mission.targetPos.y - pPos.y) * scale};
        float half = mapSize * 0.5f - 8.0f;
        rel.x = std::clamp(rel.x, -half, half);
        rel.y = std::clamp(rel.y, -half, half);
        float pulse = 5.0f + 1.5f * std::sin(timeSec * 6.0f);
        Color blipCol = GOLD;
        if (world.yango.active) {
            blipCol = (world.yango.state == 0) ? Color{242, 38, 48, 255} : Color{46, 238, 138, 255};
        } else if (world.mission.stage == MissionStage::M0_FightGoons ||
                   world.mission.stage == MissionStage::M3_SmashMicrobuses ||
                   world.mission.stage == MissionStage::M8_DeadSignal ||
                   world.mission.stage == MissionStage::M9_FinalFlight) {
            blipCol = RED;
        } else if (world.mission.stage == MissionStage::M1_EscapeToTeku ||
                   world.mission.stage == MissionStage::M2_DeliverTanker ||
                   world.mission.stage == MissionStage::M3_EscapePoliceOnPulsar ||
                   world.mission.stage == MissionStage::M5_VipEscort ||
                   world.mission.stage == MissionStage::M6_DeliverCrate ||
                   world.mission.stage == MissionStage::M7_TheBanda) {
            blipCol = GREEN;
        } else if (world.mission.stage == MissionStage::M2_HijackTanker ||
                   world.mission.stage == MissionStage::M4_StealTender ||
                   world.mission.stage == MissionStage::M6_PatanCrate) {
            blipCol = SKYBLUE;
        }
        DrawCircleV({cx + rel.x, cy + rel.y}, pulse, blipCol);
        DrawCircleLines(static_cast<int>(cx + rel.x), static_cast<int>(cy + rel.y), pulse + 1.5f, BLACK);
    }

    DrawRectangleLinesEx({static_cast<float>(x0), static_cast<float>(y0),
                          static_cast<float>(mapSize), static_cast<float>(mapSize)},
                         2.0f, Color{235, 190, 56, 210});
    DrawText("N", static_cast<int>(cx - 4), y0 + 4, 13, Color{250, 215, 95, 255});
    DrawText(world.currentDistrict.c_str(), x0 + 6, y0 + mapSize - 18, 12, Color{230, 235, 240, 240});
}

} // namespace

void DrawHUD(const WorldState& world, const CityMap& city, const Camera3D& camera,
             float timeSec, bool showHelp, const SoundEngine& audio) {
    const bool audioMuted = audio.IsMuted();
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const Player& p = world.player;

    // --- CINEMATIC OPENING CUTSCENE: Nepal Airlines A320 Landing at TIA -> Automated Drive to New Baneshwor Chowk ---
    if (world.intro.active) {
        const float t = world.intro.timer;

        // Subtle 0.24s cinema black cross-fade dips right at the 4 location cuts (9.8s, 14.8s, 19.6s, 24.0s)
        float cutFade = 0.0f;
        const float cutTimes[4] = {9.8f, 14.8f, 19.6f, 24.0f};
        for (float ct : cutTimes) {
            float dtCut = std::abs(t - ct);
            if (dtCut < 0.24f) {
                cutFade = std::max(cutFade, 1.0f - (dtCut / 0.24f));
            }
        }
        if (cutFade > 0.01f) {
            DrawRectangle(0, 0, sw, sh, Color{6, 8, 12, static_cast<unsigned char>(cutFade * 245.0f)});
        }

        const int barH = 68;
        DrawRectangle(0, 0, sw, barH, Color{7, 9, 13, 246});
        DrawRectangle(0, sh - barH, sw, barH, Color{7, 9, 13, 246});
        DrawRectangle(0, barH - 2, sw, 2, Color{218, 30, 44, 235});
        DrawRectangle(0, sh - barH, sw, 2, Color{218, 30, 44, 235});

        // Dynamic top-left telemetry header: TIA Aviation (0..9.8s) -> Kathmandu Route GPS (9.8..28.0s)
        DrawRectangleRounded({18.0f, 15.0f, 10.0f, 36.0f}, 0.25f, 4, Color{218, 30, 44, 255});
        if (t < 9.8f) {
            DrawText("TRIBHUVAN INTERNATIONAL AIRPORT (VNKT)  |  RWY 02  |  NEPAL AIRLINES A320 (9N-AKW)",
                     38, 19, 16, Color{252, 218, 92, 255});
            DrawText("FLIGHT RA 230 (DXB -> KTM)  |  GOLDEN HOUR FINAL APPROACH",
                     38, 39, 12, Color{198, 208, 222, 220});
        } else if (t < 14.8f) {
            DrawText("TIA AIRPORT ACCESS BOULEVARD  |  GOLDEN NAMASTE GATE",
                     38, 19, 16, Color{252, 218, 92, 255});
            DrawText("AUTO-DRIVE: TIA ARRIVALS -> NEW BANESHWOR CHOWK  |  BABA'S MARUTI 800 TAXI",
                     38, 39, 12, Color{198, 208, 222, 220});
        } else if (t < 19.6f) {
            DrawText("KATHMANDU RING ROAD (SINAMANGAL -> TINKUNE)  |  GOLDEN HOUR TRAFFIC",
                     38, 19, 16, Color{252, 218, 92, 255});
            DrawText("AUTO-DRIVE: TIA ARRIVALS -> NEW BANESHWOR CHOWK  |  YANGO SHIFT PREP",
                     38, 39, 12, Color{198, 208, 222, 220});
        } else if (t < 24.0f) {
            DrawText("ARANIKO HIGHWAY (MINBHAWAN / CIVIL HOSPITAL)  |  APPROACHING BANESHWOR",
                     38, 19, 16, Color{252, 218, 92, 255});
            DrawText("AUTO-DRIVE: TIA ARRIVALS -> NEW BANESHWOR CHOWK  |  MADAN BHANDARI PATH",
                     38, 39, 12, Color{198, 208, 222, 220});
        } else {
            DrawText("NEW BANESHWOR CHOWK  |  SANSAD BHAWAN & AKASHE PUL",
                     38, 19, 16, Color{252, 218, 92, 255});
            DrawText("ARRIVING AT BANESHWOR CHOWK  |  YANGO DRIVER SHIFT GOING LIVE",
                     38, 39, 12, Color{110, 238, 168, 235});
        }

        // Shot 3 (7.55s .. 9.70s): Crisp X-Promo Cinema Title Card in the upper sky above the rolling A320!
        if (t >= 7.55f && t <= 9.70f) {
            float fadeIn = std::clamp((t - 7.55f) / 0.42f, 0.0f, 1.0f);
            float fadeOut = std::clamp((9.70f - t) / 0.35f, 0.0f, 1.0f);
            float alpha = std::min(fadeIn, fadeOut);
            unsigned char aText = static_cast<unsigned char>(255.0f * alpha);
            unsigned char aSub = static_cast<unsigned char>(235.0f * alpha);
            unsigned char aShadow = static_cast<unsigned char>(175.0f * alpha);

            const char* mainTitle = "KATHMANDU: BROKEN METER";
            const char* subTitle = "ONE LANDING. ONE BROKEN TAXI. ONE ENTIRE VALLEY.";
            int titleSize = 44;
            int subSize = 15;
            int tw = MeasureText(mainTitle, titleSize);
            int swSub = MeasureText(subTitle, subSize);
            int tx = (sw - tw) / 2;
            int ty = barH + 34;

            DrawRectangleGradientV(0, barH, sw, 138, Color{8, 10, 16, static_cast<unsigned char>(145.0f * alpha)},
                                   Color{8, 10, 16, 0});
            DrawText(mainTitle, tx + 3, ty + 3, titleSize, Color{0, 0, 0, aShadow});
            DrawText(mainTitle, tx, ty, titleSize, Color{255, 246, 224, aText});
            int ruleW = static_cast<int>(tw * 0.72f * fadeIn);
            DrawRectangle((sw - ruleW) / 2, ty + titleSize + 7, ruleW, 3, Color{220, 32, 46, aText});
            DrawText(subTitle, (sw - swSub) / 2 + 2, ty + titleSize + 19, subSize, Color{0, 0, 0, aShadow});
            DrawText(subTitle, (sw - swSub) / 2, ty + titleSize + 17, subSize, Color{252, 214, 96, aSub});
        }

        // 7-Beat Story Subtitles from TIA Touchdown all the way into New Baneshwor Chowk
        const char* activeSub = "";
        if (t < 3.4f) {
            activeSub = "FINAL APPROACH OVER KOTESHWOR - RUNWAY 02 IN SIGHT. BIKRAM RETURNS FROM DUBAI.";
        } else if (t < 7.4f) {
            activeSub = "TOUCHDOWN AT TRIBHUVAN INTERNATIONAL AIRPORT. Rs. 2,50,000 IN METER-BYAJ DEBT WAITING AT HOME.";
        } else if (t < 9.8f) {
            activeSub = "THIRTY DAYS TO SAVE AMMA'S HOUSE ACROSS THE STREETS OF KATHMANDU.";
        } else if (t < 14.8f) {
            activeSub = "EXITING TIA THROUGH THE GOLDEN NAMASTE GATE IN BABA'S MARUTI 800 - HEADED TO NEW BANESHWOR.";
        } else if (t < 19.6f) {
            activeSub = "KATHMANDU RING ROAD - SAJAN ON PHONE: 'I GOT BABA'S TAXI ONLINE ON YANGO FOR YOU, DAI!'";
        } else if (t < 24.0f) {
            activeSub = "PASSING CIVIL HOSPITAL ON ARANIKO HIGHWAY - BANESHWOR RUSH HOUR IS WHERE THE FARES ARE.";
        } else {
            activeSub = "NEW BANESHWOR CHOWK - PULLING IN BY SANSAD BHAWAN & AKASHE PUL. YOUR YANGO SHIFT STARTS NOW.";
        }
        int subW = MeasureText(activeSub, 15);
        DrawText(activeSub, (sw - subW) / 2, sh - barH + 18, 15, RAYWHITE);

        const char* skipTxt = "[SPACE / ENTER] Skip to Baneshwor";
        int skipW = MeasureText(skipTxt, 12);
        DrawText(skipTxt, sw - skipW - 20, sh - 20, 12, Color{250, 214, 88, 225});
        return;
    }

    // Project real Kathmandu landmark nameplates onto 3D world first (underneath HUD panels)
    DrawLandmarkLabels3D(world, city, camera);

    if (p.hurtFlash > 0.0f) {
        unsigned char a = static_cast<unsigned char>(std::clamp(p.hurtFlash * 320.0f, 0.0f, 110.0f));
        DrawRectangle(0, 0, sw, sh, Color{200, 20, 20, a});
    }

    // --- TOP-LEFT: Broken Meter & Status Panel ---
    DrawRectangleRounded({14, 14, 376, 144}, 0.08f, 6, Color{14, 16, 22, 215});
    DrawRectangleRoundedLinesEx({14, 14, 376, 144}, 0.08f, 6, 1.5f, Color{240, 185, 42, 180});

    DrawText("KATHMANDU: BROKEN METER", 26, 22, 16, Color{252, 205, 56, 255});
    char actTag[32];
    if (world.mission.stage == MissionStage::FreeRoam) {
        std::snprintf(actTag, sizeof(actTag), "FREE ROAM");
    } else {
        std::snprintf(actTag, sizeof(actTag), "ACT %d/4", world.mission.currentAct);
    }
    DrawText(actTag, 314, 24, 12, Color{110, 225, 165, 240});

    DrawText(("CASH: " + FormatNPR(p.moneyNPR)).c_str(), 26, 46, 16, Color{102, 238, 136, 255});
    Color debtCol = (p.debtNPR == 0) ? Color{102, 238, 165, 255} : Color{255, 112, 92, 255};
    std::string debtStr = (p.debtNPR == 0)
                              ? "DEBT: Rs. 0  (HOME SAVED!)"
                              : ("DEBT: " + FormatNPR(p.debtNPR) + "  (" + std::to_string(p.daysLeft) + "d)");
    DrawText(debtStr.c_str(), 26, 66, 15, debtCol);

    DrawRectangle(26, 88, 326, 24, Color{24, 18, 12, 255});
    DrawRectangleLines(26, 88, 326, 24, Color{140, 92, 24, 220});
    if (p.meterRunning) {
        char buf[96];
        std::snprintf(buf, sizeof(buf), "METER ON  |  FARE: Rs. %d  (%.2f km)",
                      p.currentFareNPR, p.meterDistanceM / 1000.0f);
        DrawText(buf, 34, 93, 14, Color{255, 182, 42, 255});
    } else {
        DrawText("METER OFF | Press [M] in Taxi for Meter", 34, 93, 13, Color{175, 138, 72, 220});
    }

    DrawText("HP", 26, 121, 13, Color{220, 225, 230, 220});
    DrawRectangle(52, 121, 116, 14, Color{42, 22, 24, 255});
    DrawRectangle(52, 121, static_cast<int>(116.0f * (p.health / p.maxHealth)), 14, Color{226, 62, 62, 255});

    if (p.vehicleIdx >= 0) {
        const Vehicle& v = world.vehicles[p.vehicleIdx];
        int kmh = static_cast<int>(std::abs(v.speed) * 3.6f);
        char spBuf[64];
        std::snprintf(spBuf, sizeof(spBuf), "%d km/h", kmh);
        DrawText(spBuf, 178, 120, 16, Color{250, 214, 72, 255});
        DrawText(v.label.c_str(), 246, 122, 12, Color{190, 200, 215, 230});
    } else {
        const char* wepName = (p.weapon == PlayerWeapon::Khukuri) ? "KHUKURI [TAB]"
                            : (p.weapon == PlayerWeapon::BambooLathi) ? "BAMBOO LATHI [TAB]"
                                                                      : "FISTS [TAB]";
        Color wepCol = (p.weapon == PlayerWeapon::Khukuri) ? Color{255, 118, 86, 255}
                     : (p.weapon == PlayerWeapon::BambooLathi) ? Color{246, 206, 92, 255}
                                                               : Color{185, 205, 224, 240};
        DrawText(wepName, 178, 121, 13, wepCol);
    }

    // Police arrest ("BUSTED") buildup bar when pinned by Nepal Police
    if (p.arrestTimer > 0.08f && world.screen == GameScreen::Playing) {
        float frac = std::clamp(p.arrestTimer / 2.2f, 0.0f, 1.0f);
        int bw = 320;
        int bx = (sw - bw) / 2;
        int by = 92;
        bool flash = (static_cast<int>(timeSec * 10.0f) % 2 == 0);
        Color rim = flash ? Color{238, 46, 52, 245} : Color{56, 148, 255, 245};
        DrawRectangleRounded({static_cast<float>(bx), static_cast<float>(by), static_cast<float>(bw), 44.0f},
                             0.15f, 6, Color{12, 14, 20, 235});
        DrawRectangleRoundedLinesEx({static_cast<float>(bx), static_cast<float>(by), static_cast<float>(bw), 44.0f},
                                    0.15f, 6, 2.0f, rim);
        const char* warnTxt = "NEPAL POLICE ARRESTING - BREAK FREE!";
        int tw = MeasureText(warnTxt, 13);
        DrawText(warnTxt, bx + (bw - tw) / 2, by + 6, 13, rim);
        DrawRectangle(bx + 14, by + 26, bw - 28, 10, Color{34, 38, 48, 255});
        DrawRectangle(bx + 14, by + 26, static_cast<int>((bw - 28) * frac), 10, rim);
    }

    // --- LEFT-MIDDLE: Authentic Yango Driver App HUD Card ---
    if (world.yango.active) {
        const auto& y = world.yango;
        const int yx = 14;
        const int yy = 166;
        const int yw = 342;
        const int yh = 114;

        DrawRectangleRounded({static_cast<float>(yx), static_cast<float>(yy),
                              static_cast<float>(yw), static_cast<float>(yh)},
                             0.08f, 6, Color{16, 18, 24, 226});
        // Iconic Yango crimson-red header band
        DrawRectangleRounded({static_cast<float>(yx), static_cast<float>(yy),
                              static_cast<float>(yw), 26.0f},
                             0.16f, 6, Color{224, 28, 38, 248});
        DrawRectangleRoundedLinesEx({static_cast<float>(yx), static_cast<float>(yy),
                                     static_cast<float>(yw), static_cast<float>(yh)},
                                    0.08f, 6, 1.5f, Color{236, 48, 56, 225});

        char hdrBuf[96];
        std::snprintf(hdrBuf, sizeof(hdrBuf), "YANGO DRIVER  |  %.2f*  |  %d TRIPS",
                      y.driverRating, y.tripsCompleted);
        DrawText(hdrBuf, yx + 12, yy + 6, 13, WHITE);

        Vector2 activeTarget = (y.state == 0) ? y.pickupPos : y.dropoffPos;
        int distM = static_cast<int>(std::hypot(activeTarget.x - p.pos.x, activeTarget.y - p.pos.y));
        const char* statusTag = (y.state == 0) ? "PICKUP" : "DROPOFF";
        Color statusCol = (y.state == 0) ? Color{255, 96, 98, 255} : Color{80, 242, 152, 255};

        char line1[128];
        std::snprintf(line1, sizeof(line1), "%s: %s  (%dm)", statusTag, y.passengerName.c_str(), distM);
        DrawText(line1, yx + 12, yy + 34, 14, statusCol);

        std::string routeStr = y.pickupLabel + " -> " + y.dropoffLabel;
        DrawText(routeStr.c_str(), yx + 12, yy + 55, 13, RAYWHITE);

        char fareBuf[96];
        std::snprintf(fareBuf, sizeof(fareBuf), "EST. FARE: %s", FormatNPR(y.estimatedFareNPR).c_str());
        DrawText(fareBuf, yx + 12, yy + 75, 14, Color{252, 208, 62, 255});

        if (!y.damagedThisRide) {
            DrawText("CLEAN RIDE TIP: +Rs. 150", yx + 12, yy + 94, 12, Color{96, 238, 156, 240});
        } else {
            DrawText("ROUGH DRIVING - NO TIP", yx + 12, yy + 94, 12, Color{255, 142, 72, 240});
        }
    }

    // --- TOP-RIGHT: Wanted Stars, Clock/Weather, Load-Shedding, Radio FM & FPS ---
    int rightPanelX = sw - 294;
    DrawRectangleRounded({static_cast<float>(rightPanelX), 14, 280, 140}, 0.08f, 6, Color{14, 16, 22, 212});
    DrawText("WANTED", rightPanelX + 14, 21, 14, Color{200, 208, 220, 220});
    for (int s = 0; s < 4; ++s) {
        Color sc = Color{62, 66, 76, 200};
        if (s < p.wantedStars) {
            bool flash = (static_cast<int>(timeSec * 6.0f) % 2 == 0);
            sc = flash ? Color{255, 62, 62, 255} : Color{72, 165, 255, 255};
        }
        DrawText("*", rightPanelX + 86 + s * 28, 15, 30, sc);
    }

    // Formatted 24h Kathmandu Time + Weather
    float tod = std::fmod(world.timeOfDay, 24.0f);
    if (tod < 0.0f) tod += 24.0f;
    int hr = static_cast<int>(tod);
    int mn = static_cast<int>((tod - static_cast<float>(hr)) * 60.0f);
    const char* phase = (tod >= 6.0f && tod < 16.2f) ? "DAY"
                      : (tod >= 16.2f && tod < 18.8f) ? "SUNSET"
                      : (tod >= 18.8f && tod < 20.5f) ? "DUSK" : "NIGHT";
    char envBuf[96];
    std::snprintf(envBuf, sizeof(envBuf), "%02d:%02d %s | %s",
                  hr, mn, phase, world.monsoonRain ? "MONSOON RAIN" : "CLEAR");
    Color envCol = world.monsoonRain ? Color{112, 206, 255, 255} : Color{248, 212, 120, 240};
    DrawText(envBuf, rightPanelX + 14, 50, 13, envCol);

    if (world.loadShedding) {
        DrawText("LOAD-SHEDDING: POWER CUT!", rightPanelX + 14, 72, 13, Color{255, 168, 52, 255});
    } else {
        DrawText("POWER: ON  ([L] Load-Shedding)", rightPanelX + 14, 72, 13, Color{140, 210, 165, 220});
    }

    const char* qNames[3] = {"LOW", "MED", "HIGH"};
    int qi = std::clamp(world.graphicsQuality, 0, 2);
    char perfBuf[96];
    std::snprintf(perfBuf, sizeof(perfBuf), "%d FPS | %s | %s | [ESC]",
                  GetFPS(), qNames[qi], audioMuted ? "MUTE" : (world.settings.radioOn ? "FM ON" : "SFX"));
    DrawText(perfBuf, rightPanelX + 14, 94, 13, Color{168, 178, 192, 225});

    // Live Kathmandu FM Radio status line
    if (world.settings.radioOn && !audioMuted) {
        std::string fmLine = "FM: " + audio.GetRadioStationName();
        if (audio.HasCustomRadioMusic()) {
            fmLine += " - " + audio.GetRadioTrackName();
        }
        if (fmLine.size() > 34) fmLine = fmLine.substr(0, 31) + "...";
        DrawText(fmLine.c_str(), rightPanelX + 14, 118, 12, Color{252, 210, 78, 240});
    } else {
        DrawText("FM RADIO: OFF  ([U] On  [J/K] Tune)", rightPanelX + 14, 118, 12, Color{138, 146, 160, 210});
    }

    if (showHelp) {
        int hx = sw - 294;
        int hy = 162;
        DrawRectangleRounded({static_cast<float>(hx), static_cast<float>(hy), 280, 326},
                             0.06f, 6, Color{14, 16, 22, 208});
        DrawText("CONTROLS  ([H] Hide)", hx + 12, hy + 10, 14, GOLD);
        DrawText("WASD / Arrows : Move / Drive", hx + 12, hy + 30, 13, RAYWHITE);
        DrawText("SPACE / LMB   : Attack / Drift", hx + 12, hy + 48, 13, RAYWHITE);
        DrawText("F / TAB       : Car / Weapon", hx + 12, hy + 66, 13, Color{250, 212, 88, 255});
        DrawText("V / RMB / QE  : Camera & Orbit", hx + 12, hy + 84, 13, Color{120, 232, 255, 255});
        DrawText("T / G / F2    : Time / Rain / Quality", hx + 12, hy + 102, 13, Color{130, 228, 255, 255});
        DrawText("U / J / K / N : Radio / Stn / Song / Mute", hx + 12, hy + 120, 12, Color{252, 214, 86, 255});
        DrawText("L / M / R / X : Power / Meter / Fix / Horn", hx + 12, hy + 138, 12, RAYWHITE);
        DrawText("ESC / F9      : Pause / Next Act", hx + 12, hy + 156, 13, RAYWHITE);
        DrawText("RING ROAD LANDMARK JUMP [1-9,0]:", hx + 12, hy + 182, 12, Color{250, 206, 62, 240});
        DrawText("[1] Baneshwor   [2] Dharahara", hx + 12, hy + 200, 12, Color{190, 225, 255, 235});
        DrawText("[3] Singha Drb  [4] Thamel", hx + 12, hy + 218, 12, Color{190, 225, 255, 235});
        DrawText("[5] Narayanhiti [6] Swayambhu", hx + 12, hy + 236, 12, Color{255, 205, 118, 235});
        DrawText("[7] Boudhanath  [8] Patan Drb", hx + 12, hy + 254, 12, Color{255, 205, 118, 235});
        DrawText("[9] Kalanki     [0] TIA Airport", hx + 12, hy + 272, 12, Color{128, 228, 255, 235});
        DrawText("[Y] New Yango Shift (Free Roam)", hx + 12, hy + 294, 12, Color{246, 112, 118, 240});
    }

    DrawMinimap(world, city, sw, sh, timeSec);

    // --- BOTTOM-CENTER: Mission Objective & Dialogue ---
    int objW = std::min(720, sw - 250);
    int objX = std::max(230, (sw - objW) / 2);

    if (!world.mission.dialogQueue.empty()) {
        const auto& line = world.mission.dialogQueue.front();
        int dy = sh - 134;
        DrawRectangleRounded({static_cast<float>(objX), static_cast<float>(dy),
                              static_cast<float>(objW), 112},
                             0.08f, 6, Color{12, 14, 20, 240});
        DrawRectangleRoundedLinesEx({static_cast<float>(objX), static_cast<float>(dy),
                                     static_cast<float>(objW), 112},
                                    0.08f, 6, 2.0f, line.speakerColor);
        DrawText(line.speaker.c_str(), objX + 18, dy + 12, 17, line.speakerColor);

        std::string txt = line.text;
        const size_t maxChars = 78;
        if (txt.size() > maxChars) {
            size_t split = txt.rfind(' ', maxChars);
            if (split == std::string::npos) split = maxChars;
            DrawText(txt.substr(0, split).c_str(), objX + 18, dy + 38, 16, RAYWHITE);
            DrawText(txt.substr(split + 1).c_str(), objX + 18, dy + 60, 16, RAYWHITE);
        } else {
            DrawText(txt.c_str(), objX + 18, dy + 42, 16, RAYWHITE);
        }
        DrawText("[ENTER / SPACE / CLICK] Continue", objX + objW - 240, dy + 88, 13, Color{250, 215, 95, 230});
    } else {
        int oy = sh - 66;
        DrawRectangleRounded({static_cast<float>(objX), static_cast<float>(oy),
                              static_cast<float>(objW), 48},
                             0.12f, 6, Color{14, 16, 22, 215});
        DrawText(world.mission.title.c_str(), objX + 14, oy + 6, 13, Color{250, 204, 62, 255});
        DrawText(world.mission.objective.c_str(), objX + 14, oy + 24, 15, RAYWHITE);
    }

    if (world.mission.bannerTimer > 0.0f) {
        int bw = 510;
        int bx = (sw - bw) / 2;
        int by = sh / 4;
        DrawRectangleRounded({static_cast<float>(bx), static_cast<float>(by),
                              static_cast<float>(bw), 84},
                             0.12f, 6, Color{12, 14, 20, 230});
        DrawRectangleRoundedLinesEx({static_cast<float>(bx), static_cast<float>(by),
                                     static_cast<float>(bw), 84},
                                    0.12f, 6, 2.0f, Color{252, 205, 56, 255});
        int tw = MeasureText(world.mission.bannerTitle.c_str(), 28);
        DrawText(world.mission.bannerTitle.c_str(), bx + (bw - tw) / 2, by + 14, 28, Color{252, 205, 56, 255});
        int sw2 = MeasureText(world.mission.bannerSub.c_str(), 15);
        DrawText(world.mission.bannerSub.c_str(), bx + (bw - sw2) / 2, by + 52, 15, RAYWHITE);
    }
}

namespace {

bool DrawMenuButton(Rectangle rect, const char* label, const char* sub, bool selected, bool hovered) {
    bool hot = selected || hovered;
    Color fill = hot ? Color{34, 38, 52, 244} : Color{16, 19, 28, 220};
    Color border = hot ? Color{252, 204, 58, 255} : Color{82, 92, 114, 170};
    DrawRectangleRounded(rect, 0.16f, 6, fill);
    if (hot) {
        DrawRectangleRounded({rect.x, rect.y, 6.0f, rect.height}, 0.25f, 4, Color{220, 32, 44, 255});
    }
    DrawRectangleRoundedLinesEx(rect, 0.16f, 6, hot ? 2.0f : 1.2f, border);
    DrawText(label, static_cast<int>(rect.x) + 18, static_cast<int>(rect.y) + (sub ? 9 : 13), 18,
             hot ? Color{255, 244, 212, 255} : Color{216, 222, 232, 235});
    if (sub) {
        DrawText(sub, static_cast<int>(rect.x) + 18, static_cast<int>(rect.y) + 30, 12,
                 hot ? Color{250, 206, 78, 235} : Color{150, 162, 182, 210});
    }
    return hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

bool DrawSliderRow(Rectangle row, const char* label, float& value, float minV, float maxV,
                   const char* valueText, bool selected) {
    Vector2 mouse = GetMousePosition();
    bool hoverRow = CheckCollisionPointRec(mouse, row);
    DrawRectangleRounded(row, 0.16f, 6, (selected || hoverRow) ? Color{28, 32, 44, 236} : Color{16, 19, 28, 210});
    DrawRectangleRoundedLinesEx(row, 0.16f, 6, (selected || hoverRow) ? 1.8f : 1.0f,
                                (selected || hoverRow) ? Color{250, 204, 62, 235} : Color{72, 82, 102, 150});

    DrawText(label, static_cast<int>(row.x) + 16, static_cast<int>(row.y) + 13, 16, RAYWHITE);
    Rectangle track{row.x + row.width * 0.44f, row.y + row.height * 0.5f - 5.0f, row.width * 0.36f, 10.0f};
    DrawRectangleRounded(track, 0.5f, 4, Color{42, 48, 64, 255});

    float t = std::clamp((value - minV) / std::max(0.001f, maxV - minV), 0.0f, 1.0f);
    Rectangle fill{track.x, track.y, track.width * t, track.height};
    DrawRectangleRounded(fill, 0.5f, 4, Color{236, 56, 62, 255});
    DrawCircle(static_cast<int>(track.x + track.width * t), static_cast<int>(track.y + track.height * 0.5f),
               8.0f, Color{252, 210, 68, 255});

    int vtw = MeasureText(valueText, 15);
    DrawText(valueText, static_cast<int>(row.x + row.width) - vtw - 16, static_cast<int>(row.y) + 13, 15,
             Color{252, 214, 92, 255});

    bool changed = false;
    Rectangle hitTrack{track.x - 10.0f, row.y, track.width + 20.0f, row.height};
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, hitTrack)) {
        float nt = std::clamp((mouse.x - track.x) / track.width, 0.0f, 1.0f);
        value = minV + nt * (maxV - minV);
        changed = true;
    }
    if (selected) {
        float step = (maxV - minV) * 0.05f;
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
            value = std::max(minV, value - step);
            changed = true;
        }
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
            value = std::min(maxV, value + step);
            changed = true;
        }
    }
    return changed;
}

} // namespace

MenuAction UpdateAndDrawMenus(WorldState& world, SoundEngine& audio, float timeSec) {
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    Vector2 mouse = GetMousePosition();

    // --- WASTED / BUSTED DRAMATIC FULLSCREEN OVERLAY ---
    if (world.screen == GameScreen::Wasted || world.screen == GameScreen::Busted) {
        bool busted = (world.screen == GameScreen::Busted);
        float elapsed = std::clamp(3.2f - world.outcomeTimer, 0.0f, 3.2f);
        float fade = std::clamp(elapsed / 0.45f, 0.0f, 1.0f);
        unsigned char bgA = static_cast<unsigned char>(145.0f * fade);
        DrawRectangle(0, 0, sw, sh, busted ? Color{10, 14, 28, bgA} : Color{22, 8, 10, bgA});

        int bandH = 148;
        int bandY = (sh - bandH) / 2;
        DrawRectangle(0, bandY, sw, bandH, Color{8, 10, 15, static_cast<unsigned char>(235.0f * fade)});
        Color accent = busted
                           ? ((static_cast<int>(timeSec * 8.0f) % 2 == 0) ? Color{68, 158, 255, 255}
                                                                          : Color{238, 48, 56, 255})
                           : Color{232, 38, 46, 255};
        DrawRectangle(0, bandY, sw, 4, accent);
        DrawRectangle(0, bandY + bandH - 4, sw, 4, accent);

        const char* title = busted ? "BUSTED" : "WASTED";
        const char* sub = busted
                              ? "DETAINED AT SINGHA DURBAR POLICE CIRCLE  (-Rs. 1,000 BAIL)"
                              : "RUSHED TO CIVIL HOSPITAL, NEW BANESHWOR  (-Rs. 500 MEDICAL FEE)";
        int tw = MeasureText(title, 72);
        int swSub = MeasureText(sub, 16);
        DrawText(title, (sw - tw) / 2 + 4, bandY + 24 + 4, 72, Color{0, 0, 0, 200});
        DrawText(title, (sw - tw) / 2, bandY + 24, 72, accent);
        DrawText(sub, (sw - swSub) / 2, bandY + 106, 16, Color{240, 242, 248, 235});

        float prog = std::clamp(world.outcomeTimer / 3.2f, 0.0f, 1.0f);
        DrawRectangle((sw - 260) / 2, bandY + bandH + 14, static_cast<int>(260.0f * prog), 4, accent);
        return MenuAction::None;
    }

    // --- MAIN MENU OVER LIVE GOLDEN-HOUR KATHMANDU 3D BACKDROP ---
    if (world.screen == GameScreen::MainMenu) {
        // Left cinematic dark gradient scrim so the live 3D valley glows vividly on the right!
        DrawRectangleGradientH(0, 0, static_cast<int>(sw * 0.62f), sh, Color{7, 9, 15, 235}, Color{7, 9, 15, 0});
        DrawRectangleGradientV(0, sh - 110, sw, 110, Color{7, 9, 15, 0}, Color{7, 9, 15, 215});

        const int lx = 54;
        const int ty = std::max(54, sh / 2 - 224);

        // Nepali crimson + golden bar & aviation tag
        DrawRectangleRounded({static_cast<float>(lx), static_cast<float>(ty), 8.0f, 76.0f},
                             0.25f, 4, Color{220, 32, 44, 255});
        DrawText("TRIBHUVAN INTERNATIONAL AIRPORT (VNKT)  |  RING ROAD OPEN WORLD",
                 lx + 20, ty + 2, 13, Color{252, 210, 78, 245});
        DrawText("KATHMANDU:", lx + 20, ty + 20, 44, Color{255, 248, 232, 255});
        DrawText("BROKEN METER", lx + 20, ty + 62, 44, Color{252, 204, 54, 255});
        DrawRectangle(lx + 20, ty + 112, 340, 3, Color{220, 32, 44, 240});
        DrawText("ONE LANDING. ONE BROKEN TAXI. ONE ENTIRE VALLEY.",
                 lx + 20, ty + 124, 14, Color{208, 218, 232, 235});

        struct MenuItem {
            const char* label;
            const char* sub;
            MenuAction action;
        };
        std::vector<MenuItem> items;
        if (world.hasSaveFile) {
            items.push_back({"CONTINUE SAVED GAME", "Resume your saved Act, Cash, Debt & Yango rating", MenuAction::ContinueSave});
        }
        items.push_back({world.hasSaveFile ? "NEW STORY (TIA LANDING)" : "PLAY STORY (TIA LANDING)",
                         "TIA A320 arrival -> Auto-Drive to Baneshwor -> Yango 4-Act Story", MenuAction::StartNewStory});
        items.push_back({"FREE ROAM (YANGO SHIFT)", "Unlimited Yango fares, Khukuri unlocked, full Ring Road open", MenuAction::StartFreeRoam});
        items.push_back({"SETTINGS", "Audio Volumes, Nepali Radio, Mouse Sensitivity & Graphics Quality", MenuAction::OpenSettings});
#ifndef __EMSCRIPTEN__
        items.push_back({"QUIT GAME", "Exit Kathmandu: Broken Meter", MenuAction::Quit});
#endif

        int count = static_cast<int>(items.size());
        if (world.menuCursor >= count) world.menuCursor = 0;
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
            world.menuCursor = (world.menuCursor + 1) % count;
            audio.PlayMenuClick();
        }
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
            world.menuCursor = (world.menuCursor + count - 1) % count;
            audio.PlayMenuClick();
        }

        int btnY = ty + 162;
        for (int i = 0; i < count; ++i) {
            Rectangle r{static_cast<float>(lx), static_cast<float>(btnY + i * 62), 472.0f, 52.0f};
            bool hovered = CheckCollisionPointRec(mouse, r);
            if (hovered && world.menuCursor != i) {
                world.menuCursor = i;
            }
            if (DrawMenuButton(r, items[i].label, items[i].sub, world.menuCursor == i, hovered)) {
                audio.PlayMenuClick();
                return items[i].action;
            }
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            audio.PlayMenuClick();
            return items[world.menuCursor].action;
        }

        // Bottom release metadata bar
        DrawText("REAL OSM KATHMANDU VALLEY  |  4-ACT STORY + YANGO TAXI  |  [UP/DOWN + ENTER] OR CLICK",
                 lx, sh - 34, 13, Color{186, 196, 214, 215});

        // Subtle radio badge top-right
        std::string radioTag = world.settings.radioOn
                                   ? ("FM: " + audio.GetRadioStationName() +
                                      (audio.HasCustomRadioMusic() ? (" - " + audio.GetRadioTrackName()) : "") +
                                      " [U/J/K]")
                                   : "KTM FM RADIO: OFF [U]";
        int rtw = MeasureText(radioTag.c_str(), 13);
        DrawRectangleRounded({static_cast<float>(sw - rtw - 38), 18.0f, static_cast<float>(rtw + 24), 28.0f},
                             0.35f, 4, Color{12, 15, 22, 200});
        DrawText(radioTag.c_str(), sw - rtw - 26, 25, 13, world.settings.radioOn ? Color{252, 208, 72, 240} : GRAY);
        return MenuAction::None;
    }

    // --- PAUSE MENU ---
    if (world.screen == GameScreen::Paused) {
        DrawRectangle(0, 0, sw, sh, Color{7, 9, 14, 170});
        int pw = 460;
        int ph = 420;
        int px = (sw - pw) / 2;
        int py = (sh - ph) / 2;

        DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(pw), static_cast<float>(ph)},
                             0.08f, 8, Color{13, 16, 24, 244});
        DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(pw), static_cast<float>(ph)},
                                    0.08f, 8, 2.0f, Color{252, 204, 58, 220});

        DrawText("PAUSED", px + 26, py + 22, 30, Color{252, 206, 56, 255});
        DrawText(world.mission.title.c_str(), px + 26, py + 58, 13, Color{180, 194, 216, 230});
        DrawRectangle(px + 26, py + 80, pw - 52, 2, Color{220, 32, 44, 220});

        struct PauseItem { const char* label; MenuAction action; };
        const PauseItem items[5] = {
            {"RESUME GAME", MenuAction::Resume},
            {"SAVE PROGRESS", MenuAction::SaveNow},
            {"REPLAY TIA A320 LANDING", MenuAction::ReplayIntro},
            {"SETTINGS", MenuAction::OpenSettings},
            {"RETURN TO MAIN MENU", MenuAction::ReturnToMainMenu},
        };
        const int count = 5;
        if (world.menuCursor >= count) world.menuCursor = 0;
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
            world.menuCursor = (world.menuCursor + 1) % count;
            audio.PlayMenuClick();
        }
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
            world.menuCursor = (world.menuCursor + count - 1) % count;
            audio.PlayMenuClick();
        }

        for (int i = 0; i < count; ++i) {
            Rectangle r{static_cast<float>(px + 26), static_cast<float>(py + 96 + i * 56), static_cast<float>(pw - 52), 46.0f};
            bool hovered = CheckCollisionPointRec(mouse, r);
            if (hovered) world.menuCursor = i;
            if (DrawMenuButton(r, items[i].label, nullptr, world.menuCursor == i, hovered)) {
                audio.PlayMenuClick();
                return items[i].action;
            }
        }
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
            audio.PlayMenuClick();
            return items[world.menuCursor].action;
        }
        if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_P) || world.touch.pausePressed) {
            audio.PlayMenuClick();
            return MenuAction::Resume;
        }
        DrawText("[ESC] Resume  |  [UP/DOWN + ENTER] Select", px + 26, py + ph - 26, 12, Color{156, 168, 190, 210});
        return MenuAction::None;
    }

    // --- SETTINGS MENU ---
    if (world.screen == GameScreen::Settings) {
        DrawRectangle(0, 0, sw, sh, Color{7, 9, 14, 185});
        int pw = 560;
        int ph = 472;
        int px = (sw - pw) / 2;
        int py = (sh - ph) / 2;

        DrawRectangleRounded({static_cast<float>(px), static_cast<float>(py), static_cast<float>(pw), static_cast<float>(ph)},
                             0.07f, 8, Color{13, 16, 24, 246});
        DrawRectangleRoundedLinesEx({static_cast<float>(px), static_cast<float>(py), static_cast<float>(pw), static_cast<float>(ph)},
                                    0.07f, 8, 2.0f, Color{252, 204, 58, 225});

        DrawText("SETTINGS", px + 28, py + 22, 30, Color{252, 206, 56, 255});
        DrawText("AUDIO MIXING, CAMERA & WEBGL2 / DESKTOP GRAPHICS", px + 28, py + 58, 12, Color{176, 190, 214, 225});
        DrawRectangle(px + 28, py + 78, pw - 56, 2, Color{220, 32, 44, 220});

        const int count = 7;
        if (world.menuCursor >= count) world.menuCursor = 0;
        if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
            world.menuCursor = (world.menuCursor + 1) % count;
            audio.PlayMenuClick();
        }
        if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
            world.menuCursor = (world.menuCursor + count - 1) % count;
            audio.PlayMenuClick();
        }

        char buf[32];
        int ry = py + 94;
        float rw = static_cast<float>(pw - 56);

        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(world.settings.masterVolume * 100.0f + 0.5f));
        DrawSliderRow({static_cast<float>(px + 28), static_cast<float>(ry), rw, 42.0f},
                      "Master Volume", world.settings.masterVolume, 0.0f, 1.0f, buf, world.menuCursor == 0);

        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(world.settings.musicVolume * 100.0f + 0.5f));
        DrawSliderRow({static_cast<float>(px + 28), static_cast<float>(ry + 50), rw, 42.0f},
                      "Music / Radio", world.settings.musicVolume, 0.0f, 1.0f, buf, world.menuCursor == 1);

        std::snprintf(buf, sizeof(buf), "%d%%", static_cast<int>(world.settings.sfxVolume * 100.0f + 0.5f));
        DrawSliderRow({static_cast<float>(px + 28), static_cast<float>(ry + 100), rw, 42.0f},
                      "SFX Volume", world.settings.sfxVolume, 0.0f, 1.0f, buf, world.menuCursor == 2);

        std::snprintf(buf, sizeof(buf), "%.2fx", world.settings.mouseSensitivity);
        DrawSliderRow({static_cast<float>(px + 28), static_cast<float>(ry + 150), rw, 42.0f},
                      "Mouse Sensitivity", world.settings.mouseSensitivity, 0.35f, 2.0f, buf, world.menuCursor == 3);

        // Row 4: Graphics Quality cycle
        const char* qLabels[3] = {"LOW (MAX FPS)", "MEDIUM (BALANCED)", "HIGH (SHADOWS + BLOOM)"};
        int qi = std::clamp(world.graphicsQuality, 0, 2);
        std::string qRowTxt = std::string("Graphics Quality:  ") + qLabels[qi];
        Rectangle qRect{static_cast<float>(px + 28), static_cast<float>(ry + 200), rw, 44.0f};
        bool qHover = CheckCollisionPointRec(mouse, qRect);
        if (qHover) world.menuCursor = 4;
        bool qClick = DrawMenuButton(qRect, qRowTxt.c_str(), nullptr, world.menuCursor == 4, qHover);
        if (qClick || (world.menuCursor == 4 && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_LEFT)))) {
            world.graphicsQuality = (world.graphicsQuality + 1) % 3;
            audio.PlayMenuClick();
        }

        // Row 5: Nepali Radio toggle
        std::string rRowTxt = std::string("Nepali Lo-Fi Radio:  ") + (world.settings.radioOn ? "ON" : "OFF");
        Rectangle rRect{static_cast<float>(px + 28), static_cast<float>(ry + 252), rw, 44.0f};
        bool rHover = CheckCollisionPointRec(mouse, rRect);
        if (rHover) world.menuCursor = 5;
        bool rClick = DrawMenuButton(rRect, rRowTxt.c_str(), nullptr, world.menuCursor == 5, rHover);
        if (rClick || (world.menuCursor == 5 && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_LEFT)))) {
            world.settings.radioOn = !world.settings.radioOn;
            audio.PlayMenuClick();
        }

        // Row 6: Save & Back
        Rectangle bRect{static_cast<float>(px + 28), static_cast<float>(ry + 312), rw, 46.0f};
        bool bHover = CheckCollisionPointRec(mouse, bRect);
        if (bHover) world.menuCursor = 6;
        if (DrawMenuButton(bRect, "SAVE & BACK", nullptr, world.menuCursor == 6, bHover) ||
            (world.menuCursor == 6 && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))) ||
            IsKeyPressed(KEY_ESCAPE) || world.touch.pausePressed) {
            audio.PlayMenuClick();
            return MenuAction::CloseSettings;
        }
        return MenuAction::None;
    }

    return MenuAction::None;
}
