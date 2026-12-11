#include "mission.hpp"
#include "save.hpp"
#include "vehicle.hpp"

#include <algorithm>
#include <cmath>
#include <string>

namespace {

void ClearHostilePursuers(WorldState& world) {
    for (auto& v : world.vehicles) {
        if (v.isHostile) {
            v.isHostile = false;
            v.isAI = false;
        }
    }
}

void ClearMissionTargets(WorldState& world) {
    for (auto& v : world.vehicles) {
        v.isMissionTarget = false;
    }
    world.mission.targetVehicleIndices.clear();
    world.mission.targetVehiclesDestroyed = 0;
}

void SpawnRoamingPedestrians(WorldState& world, const CityMap& city) {
    const auto& roads = city.GetRoads();
    const Color pedShirts[8] = {
        Color{68, 128, 178, 255}, Color{198, 146, 54, 255},
        Color{84, 152, 102, 255}, Color{156, 98, 162, 255},
        Color{194, 62, 68, 255},  Color{56, 156, 168, 255},
        Color{212, 114, 52, 255}, Color{118, 130, 148, 255},
    };
    const Color pedPants[4] = {
        Color{42, 48, 62, 255}, Color{58, 52, 46, 255},
        Color{36, 40, 48, 255}, Color{68, 72, 82, 255},
    };

    Vector2 anchor = city.GetLandmarkPos("baneshwor_chowk");
    std::vector<int> nearRoads;
    for (int ri = 0; ri < static_cast<int>(roads.size()); ++ri) {
        const auto& r = roads[ri];
        if (r.points.size() < 2) continue;
        float d = std::hypot(r.points[0].x - anchor.x, r.points[0].y - anchor.y);
        if (d < 240.0f) nearRoads.push_back(ri);
    }
    if (nearRoads.empty()) {
        for (int ri = 0; ri < static_cast<int>(roads.size()) && nearRoads.size() < 48; ++ri) {
            if (roads[ri].points.size() >= 2) nearRoads.push_back(ri);
        }
    }
    if (nearRoads.empty()) return;

    const int targetPeds = 18;
    int spawned = 0;
    for (int attempt = 0; attempt < 240 && spawned < targetPeds; ++attempt) {
        int ri = nearRoads[(attempt * 5 + 3) % static_cast<int>(nearRoads.size())];
        const auto& r = roads[ri];
        int segCount = static_cast<int>(r.points.size()) - 1;
        if (segCount < 1) continue;
        int seg = (attempt * 3) % segCount;
        Vector2 p0 = r.points[seg];
        Vector2 p1 = r.points[seg + 1];
        float dx = p1.x - p0.x;
        float dz = p1.y - p0.y;
        float len = std::hypot(dx, dz);
        if (len < 6.0f) continue;

        float frac = 0.20f + 0.60f * static_cast<float>((attempt * 37) % 10) / 10.0f;
        float nx = -dz / len;
        float nz = dx / len;

        bool placed = false;
        Vector2 chosenPos{};
        float chosenSide = 1.0f;
        for (int sTry = 0; sTry < 2; ++sTry) {
            float side = ((attempt + sTry) % 2 == 0) ? 1.0f : -1.0f;
            Vector2 cand{
                p0.x + dx * frac + nx * side * (r.width * 0.5f + 1.45f),
                p0.y + dz * frac + nz * side * (r.width * 0.5f + 1.45f)
            };
            if (city.IsPointOnRoadAsphalt(cand, 0.55f)) continue;
            city.ResolveCircleCollision(cand, 0.55f);
            if (city.IsPointOnRoadAsphalt(cand, 0.35f)) continue;

            // Keep pedestrians comfortably spaced out along footpaths
            bool tooClose = false;
            for (const auto& existing : world.npcs) {
                if (std::hypot(existing.pos.x - cand.x, existing.pos.y - cand.y) < 10.0f) {
                    tooClose = true;
                    break;
                }
            }
            if (tooClose) continue;

            chosenPos = cand;
            chosenSide = side;
            placed = true;
            break;
        }
        if (!placed) continue;

        NPC ped;
        ped.role = NPCRole::Civilian;
        ped.name = "Kathmandu Local";
        ped.pos = chosenPos;
        ped.walkRoadIdx = ri;
        ped.walkSide = chosenSide;
        ped.walkDir = (spawned % 2 == 0) ? 1 : -1;
        ped.walkPtIdx = (ped.walkDir > 0) ? (seg + 1) : seg;
        ped.heading = std::atan2(dx * ped.walkDir, dz * ped.walkDir);
        ped.shirtColor = pedShirts[spawned % 8];
        ped.pantsColor = pedPants[spawned % 4];
        world.npcs.push_back(ped);
        ++spawned;
    }
}

void SpawnTIAAirportCrowd(WorldState& world, const CityMap& city) {
    if (!city.HasLandmark("airport")) return;

    const Vector2 ap = city.GetLandmarkPos("airport");
    const float rux = 0.382f, ruz = -0.924f;
    const float rnx = 0.924f, rnz = 0.382f;
    const Vector2 rwyMid{ap.x + rnx * 145.0f, ap.y + rnz * 145.0f};
    const float faceForecourt = std::atan2(-rnx, -rnz); // Facing landside WNW toward forecourt & taxis
    const float faceAirside = std::atan2(rnx, rnz);     // Facing airside ESE toward parked aircraft
    auto rwyPt = [&](float s, float lat) -> Vector2 {
        return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
    };

    const Color crowdShirts[10] = {
        Color{206, 54, 58, 255},  Color{52, 118, 178, 255},
        Color{224, 166, 48, 255}, Color{68, 148, 96, 255},
        Color{164, 86, 152, 255}, Color{232, 118, 46, 255},
        Color{228, 224, 214, 255},Color{58, 158, 168, 255},
        Color{176, 42, 74, 255},  Color{88, 102, 126, 255},
    };
    const Color crowdPants[4] = {
        Color{38, 44, 58, 255}, Color{56, 50, 44, 255},
        Color{32, 36, 44, 255}, Color{66, 70, 80, 255},
    };

    auto addPinnedCiv = [&](Vector2 pos, float heading, float wanderR, const char* name, int colorIdx,
                            bool isCrew = false) {
        city.ResolveCircleCollision(pos, 0.55f);
        NPC npc;
        npc.role = NPCRole::Civilian;
        npc.name = name;
        npc.pos = pos;
        npc.homePos = pos;
        npc.heading = heading;
        npc.isPinned = true;
        npc.wanderRadius = wanderR;
        npc.walkRoadIdx = -1;
        npc.walkCycle = static_cast<float>(colorIdx) * 1.13f;
        if (isCrew) {
            npc.shirtColor = (colorIdx % 2 == 0) ? Color{244, 148, 24, 255} : Color{236, 214, 38, 255};
            npc.pantsColor = Color{34, 40, 52, 255};
        } else {
            npc.shirtColor = crowdShirts[colorIdx % 10];
            npc.pantsColor = crowdPants[colorIdx % 4];
        }
        world.npcs.push_back(npc);
    };

    int ci = 0;

    // 1. 24 International Arrivals & Departures Travelers, Waiting Families & Taxi Touts along Arrivals sidewalk!
    const float intlS[24] = {
        -46.0f, -43.5f, -38.0f, -35.0f, -29.5f, -26.0f, -21.5f, -18.5f,
        -13.5f, -11.0f,  -5.5f,  -3.0f,   2.8f,   5.5f,  11.0f,  14.2f,
         18.8f,  21.5f,  26.5f,  29.5f,  34.5f,  37.5f,  42.5f,  45.5f,
    };
    for (int i = 0; i < 24; ++i) {
        float lat = -163.4f + static_cast<float>((i * 7) % 5) * 0.85f;
        float hJitter = (i % 3 == 0) ? 0.45f : ((i % 3 == 1) ? -0.45f : 0.0f);
        float wanderR = (i % 3 == 0) ? 0.0f : (2.2f + static_cast<float>(i % 3) * 1.1f);
        const char* label = (i % 4 == 0) ? "Waiting Family"
                          : (i % 4 == 1) ? "Arriving Traveler"
                          : (i % 4 == 2) ? "Airport Porter"
                                         : "TIA Passenger";
        addPinnedCiv(rwyPt(intlS[i], lat), faceForecourt + hJitter, wanderR, label, ci++);
    }

    // 2. 14 Domestic Terminal Travelers & Mountain-Flight Passengers along Domestic sidewalk!
    const float domS[14] = {
        138.0f, 143.0f, 148.5f, 154.0f, 159.5f, 164.0f, 171.5f,
        175.5f, 179.5f, 186.0f, 192.0f, 198.5f, 204.5f, 211.0f,
    };
    for (int i = 0; i < 14; ++i) {
        float lat = -170.8f + static_cast<float>((i * 5) % 4) * 1.1f;
        float hJitter = (i % 2 == 0) ? 0.35f : -0.35f;
        float wanderR = (i % 3 == 0) ? 0.0f : (2.4f + static_cast<float>(i % 2) * 1.2f);
        const char* label = (i % 2 == 0) ? "Domestic Flyer" : "Trekker / Traveler";
        addPinnedCiv(rwyPt(domS[i], lat), faceForecourt + hJitter, wanderR, label, ci++);
    }

    // 3. 8 Boulevard Visitor Parking & Bus Bay Pedestrians (North Parking Plaza + South Bus Bay sidewalks)
    const struct { Vector2 pos; float heading; } kPlazaPeds[8] = {
        {{2086.0f, -962.0f},  0.2f}, {{2114.0f, -962.0f}, -0.3f},
        {{2144.0f, -962.0f},  0.1f}, {{2172.0f, -962.0f}, -0.2f},
        {{2092.0f, -884.0f},  3.0f}, {{2122.0f, -884.0f}, -2.9f},
        {{2152.0f, -884.0f},  3.1f}, {{2174.0f, -884.0f}, -3.0f},
    };
    for (const auto& pp : kPlazaPeds) {
        addPinnedCiv(pp.pos, pp.heading, 3.2f, "TIA Visitor", ci++);
    }

    // 4. 8 Uniformed Nepal Police / Airport Security Guards at Golden Namaste Gate, Terminals & Cargo Gate!
    const struct { Vector2 pos; float heading; const char* name; } kTiaGuards[8] = {
        {{1964.0f, -917.0f},        -PI * 0.5f,     "Namaste Gate Guard"},
        {{1964.0f, -938.5f},        -PI * 0.5f,     "Namaste Gate Guard"},
        {rwyPt(-9.0f, -159.6f),      faceForecourt, "TIA Arrivals Security"},
        {rwyPt( 9.0f, -159.6f),      faceForecourt, "TIA Arrivals Security"},
        {rwyPt(168.0f, -166.2f),     faceForecourt, "Domestic Gate Guard"},
        {rwyPt(182.0f, -166.2f),     faceForecourt, "Domestic Gate Guard"},
        {rwyPt(-175.0f, -166.8f),    faceForecourt, "Customs & Cargo Guard"},
        {rwyPt(126.0f, -168.0f),     faceForecourt, "Airside Gate Sentry"},
    };
    for (const auto& tg : kTiaGuards) {
        NPC guard;
        guard.role = NPCRole::PoliceOfficer;
        guard.name = tg.name;
        guard.pos = tg.pos;
        guard.homePos = tg.pos;
        guard.heading = tg.heading;
        guard.isPinned = true;
        guard.health = guard.maxHealth = 120.0f;
        guard.shirtColor = Color{28, 52, 108, 255};
        guard.pantsColor = Color{22, 36, 72, 255};
        city.ResolveCircleCollision(guard.pos, 0.55f);
        world.npcs.push_back(guard);
    }

    // 5. 6 High-Visibility Airside Ground Crew & Marshals beside Parked International Jets & Domestic Turboprops!
    const Vector2 crewSpots[6] = {
        rwyPt(-74.0f, -110.0f),
        rwyPt(-16.0f, -110.0f),
        rwyPt( 38.0f, -110.0f),
        rwyPt(164.0f, -114.0f),
        rwyPt(190.0f, -114.0f),
        rwyPt(244.0f, -114.0f),
    };
    for (int i = 0; i < 6; ++i) {
        addPinnedCiv(crewSpots[i], faceAirside + ((i % 2 == 0) ? 0.25f : -0.25f), 2.8f, "TIA Ground Crew", ci++, true);
    }
}

void StartMission2DrySeason(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    m.currentAct = 1;

    Vector2 tankerSpot = city.FindNearestRoadPoint(city.GetLandmarkPos("civil_hospital"), true);
    Vehicle tanker = CreateVehicle(VehicleType::WaterTanker, tankerSpot, -1.4f);
    tanker.isMissionTarget = true;
    tanker.label = "Rival Water Tanker";
    m.tankerVehicleIdx = static_cast<int>(world.vehicles.size());
    world.vehicles.push_back(tanker);

    for (int i = 0; i < 2; ++i) {
        NPC guard;
        guard.role = NPCRole::LoanSharkGoon;
        guard.name = "Tanker Guard";
        guard.pos = {tankerSpot.x + (i == 0 ? 4.2f : -4.2f), tankerSpot.y + 3.0f};
        guard.health = guard.maxHealth = 65.0f;
        guard.shirtColor = Color{180, 76, 30, 255};
        guard.pantsColor = Color{34, 34, 40, 255};
        city.ResolveCircleCollision(guard.pos, 0.55f);
        world.npcs.push_back(guard);
    }

    m.stage = MissionStage::M2_HijackTanker;
    m.title = "ACT 1 | MISSION 2: DRY SEASON";
    m.targetPos = tankerSpot;
    m.hasTarget = true;
    m.objective = "Drive to Civil Hospital (Minbhawan) & hijack the rival Water Tanker (Press F)";
    m.dialogQueue = {
        {"SAJAN (Cousin)", "Babal driving, dai! Kancha sent the Rs. 8,000 straight over. Power's back on too.", Color{90, 225, 165, 255}},
        {"KANCHA BHAI (Phone)", "Dry season means water is gold, Bikram. A rival company parked a full Water Tanker outside Civil Hospital.", Color{255, 130, 62, 255}},
        {"KANCHA BHAI (Phone)", "Hijack that tanker and haul it past Baneshwor Chowk & Maitighar Mandala to my Singha Durbar depot. Rs. 12,000 cash!", Color{255, 130, 62, 255}},
    };
}

void StartMission3RouteWar(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    m.currentAct = 1;
    m.microbusIndices.clear();
    m.smashedMicrobuses = 0;

    Vector2 baneshworBase = city.GetLandmarkPos("baneshwor_chowk");
    Vector2 offsets[3] = {{-18.0f, -6.0f}, {20.0f, 10.0f}, {-8.0f, -34.0f}};
    for (int i = 0; i < 3; ++i) {
        Vector2 spot = city.FindNearestRoadPoint({baneshworBase.x + offsets[i].x, baneshworBase.y + offsets[i].y}, true);
        spot.x += static_cast<float>(i - 1) * 5.0f;
        city.ResolveCircleCollision(spot, 1.5f);
        Vehicle micro = CreateVehicle(VehicleType::Microbus, spot, 0.6f * i);
        micro.isMissionTarget = true;
        micro.health = micro.maxHealth = 95.0f;
        micro.label = "Rival Microbus";
        m.microbusIndices.push_back(static_cast<int>(world.vehicles.size()));
        world.vehicles.push_back(micro);
    }

    Vector2 bikeSpot = city.FindNearestRoadPoint({baneshworBase.x - 32.0f, baneshworBase.y - 18.0f}, true);
    Vehicle pulsar = CreateVehicle(VehicleType::PulsarBike, bikeSpot, -1.2f);
    pulsar.label = "Getaway Pulsar 220F";
    world.vehicles.push_back(pulsar);

    m.stage = MissionStage::M3_SmashMicrobuses;
    m.title = "ACT 1 | MISSION 3: ROUTE WAR";
    m.targetPos = world.vehicles[m.microbusIndices[0]].pos;
    m.hasTarget = true;
    m.objective = "Smash 3 rival Microbuses at Baneshwor Chowk (Ram or Punch: 0/3)";
    m.dialogQueue = {
        {"KANCHA BHAI (Phone)", "Solid delivery past Singha Durbar, bhai! Rs. 12,000 is yours. Now let's send a message.", Color{255, 130, 62, 255}},
        {"KANCHA BHAI (Phone)", "Three rival Microbuses are hogging New Baneshwor Chowk right outside Sansad Bhawan. Smash all 3!", Color{255, 130, 62, 255}},
        {"KANCHA BHAI (Phone)", "DSP Kiran's police will swarm fast - grab that hot Pulsar 220F and lose them back at Sajan's Garage!", Color{255, 130, 62, 255}},
    };
}

// --- ACT 2: DURBAR MARG MONEY ---
void StartAct2MeetPratap(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    ClearHostilePursuers(world);
    ClearMissionTargets(world);
    m.currentAct = 2;
    world.loadShedding = false;

    Vector2 durbarSpot = city.FindNearestRoadPoint(city.GetLandmarkPos("durbar_marg"), true);
    m.stage = MissionStage::M4_MeetPratap;
    m.title = "ACT 2 | DURBAR MARG MONEY";
    m.targetPos = durbarSpot;
    m.hasTarget = true;
    m.objective = "Drive to Durbar Marg near Narayanhiti Palace to meet Pratap Jung";
    m.dialogQueue = {
        {"SAJAN (Cousin)", "You pulled off Route War at Baneshwor! We paid Rs. 40,000 - Wait, why is Pratap Jung calling you?!", Color{90, 225, 165, 255}},
        {"PRATAP JUNG (Phone)", "Impressive grit, Bikram. The loan shark who holds your father's deed works for me. I just doubled your interest.", Color{220, 120, 255, 255}},
        {"PRATAP JUNG (Phone)", "Work for me as my problem solver and I'll wipe your debt clean. Meet me on Durbar Marg by Narayanhiti.", Color{220, 120, 255, 255}},
    };
}

void StartMission4StealTender(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    m.currentAct = 2;
    world.timeOfDay = 20.5f;
    world.loadShedding = true;

    Vector2 officeSpot = city.FindNearestRoadPoint(city.GetLandmarkPos("singha_durbar"), true);
    for (int i = 0; i < 2; ++i) {
        NPC guard;
        guard.role = NPCRole::LoanSharkGoon;
        guard.name = "Thekdar Guard";
        guard.pos = {officeSpot.x + (i == 0 ? 5.0f : -5.0f), officeSpot.y + 4.0f};
        guard.health = guard.maxHealth = 70.0f;
        guard.shirtColor = Color{44, 48, 56, 255};
        guard.pantsColor = Color{24, 26, 32, 255};
        city.ResolveCircleCollision(guard.pos, 0.55f);
        world.npcs.push_back(guard);
    }

    m.stage = MissionStage::M4_StealTender;
    m.title = "ACT 2 | MISSION 4: THE TENDER";
    m.targetPos = officeSpot;
    m.hasTarget = true;
    m.objective = "LOAD-SHEDDING RAID: Steal the rival contractor's sealed bid outside Singha Durbar!";
    m.dialogQueue = {
        {"PRATAP JUNG", "Welcome to real Kathmandu money, Bikram. A rival thekdar is submitting a Rs. 50 crore road tender tonight.", Color{220, 120, 255, 255}},
        {"PRATAP JUNG", "I arranged a scheduled Load-Shedding blackout around Singha Durbar. Grab his sealed bid and bring it out. Rs. 25,000!", Color{220, 120, 255, 255}},
    };
}

void StartMission5VipEscort(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    ClearHostilePursuers(world);
    m.currentAct = 2;
    world.loadShedding = false;
    world.timeOfDay = 21.8f;

    Vector2 startRoad = city.FindNearestRoadPoint(world.player.pos, true);
    Vehicle vipScorpio = CreateVehicle(VehicleType::ThugSUV, {startRoad.x + 4.0f, startRoad.y}, 0.0f);
    vipScorpio.label = "Pratap's Black Scorpio";
    m.escortVehicleIdx = static_cast<int>(world.vehicles.size());
    world.vehicles.push_back(vipScorpio);

    // Put Bikram straight behind the wheel of Pratap's Scorpio for instant midnight action!
    world.player.vehicleIdx = m.escortVehicleIdx;
    world.player.pos = vipScorpio.pos;

    Vector2 p1 = city.FindNearestRoadPoint({startRoad.x + 35.0f, startRoad.y + 28.0f}, true);
    Vector2 p2 = city.FindNearestRoadPoint({startRoad.x - 35.0f, startRoad.y + 24.0f}, true);
    for (Vector2 sp : {p1, p2}) {
        Vehicle rival = CreateVehicle(VehicleType::ThugSUV, sp, 0.0f);
        rival.isAI = true;
        rival.isHostile = true;
        rival.label = "Rival Thekdar SUV";
        world.vehicles.push_back(rival);
    }

    Vector2 clubDest = city.FindNearestRoadPoint(city.GetLandmarkPos("durbar_marg"), true);
    m.stage = MissionStage::M5_VipEscort;
    m.title = "ACT 2 | MISSION 5: VIP ESCORT";
    m.targetPos = clubDest;
    m.hasTarget = true;
    m.objective = "Drive Pratap's Black Scorpio to Durbar Marg VIP Club while dodging rival ramming SUVs!";
    m.dialogQueue = {
        {"PRATAP JUNG", "Clean work on the tender! Rs. 25,000 transferred. Now take my Black Scorpio - rival thugs are trying to ambush me!", Color{220, 120, 255, 255}},
        {"PRATAP JUNG", "Floor it through Maitighar straight to my Durbar Marg VIP Club! Rs. 35,000 if you get us there in one piece.", Color{220, 120, 255, 255}},
    };
}

void StartMission6PatanCrate(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    ClearHostilePursuers(world);
    m.currentAct = 2;
    world.timeOfDay = 17.2f;

    Vector2 cratePos = city.FindNearestRoadPoint(city.GetLandmarkPos("civil_hospital"), true);
    m.stage = MissionStage::M6_PatanCrate;
    m.title = "ACT 2 | MISSION 6: THE PATAN CRATE";
    m.targetPos = cratePos;
    m.hasTarget = true;
    m.objective = "Pick up Pratap's sealed wooden crate near Civil Hospital / Minbhawan";
    m.dialogQueue = {
        {"PRATAP JUNG", "One more job and half your home debt disappears. Pick up a heavy crate of 'electronics' near Minbhawan.", Color{220, 120, 255, 255}},
        {"PRATAP JUNG", "Don't open it. Just deliver it to my shipping yard by Maitighar Mandala.", Color{220, 120, 255, 255}},
    };
}

// --- ACT 3: THE BETRAYAL & THE BANDA ---
void StartAct3TheBanda(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    ClearHostilePursuers(world);
    ClearMissionTargets(world);
    m.currentAct = 3;
    world.timeOfDay = 19.3f;
    world.monsoonRain = true;
    world.loadShedding = false;

    // Spawn 6 iconic burning tire Banda Barricades across Baneshwor, Maitighar & Singha Durbar!
    world.bandaBarricades.clear();
    const char* barricadeHubs[6] = {
        "baneshwor_chowk", "sansad_bhawan", "civil_hospital",
        "maitighar", "singha_durbar", "durbar_marg"
    };
    const float offsets[6][2] = {
        {14.0f, -8.0f}, {-16.0f, 12.0f}, {-12.0f, -10.0f},
        {12.0f, 14.0f}, {16.0f, -12.0f}, {-10.0f, 22.0f}
    };
    for (int i = 0; i < 6; ++i) {
        Vector2 base = city.GetLandmarkPos(barricadeHubs[i]);
        Vector2 rp = city.FindNearestRoadPoint({base.x + offsets[i][0], base.y + offsets[i][1]}, true);
        world.bandaBarricades.push_back({rp, static_cast<float>(i * 42)});
    }

    // 4-Star DSP Kiran Police Trap!
    world.player.wantedStars = 4;
    world.player.wantedHeat = 30.0f;
    for (int c = 0; c < 2; ++c) {
        Vector2 copSpot = city.FindNearestRoadPoint(
            {world.player.pos.x + (c == 0 ? 38.0f : -38.0f), world.player.pos.y - 24.0f}, true);
        Vehicle cop = CreateVehicle(VehicleType::PoliceJeep, copSpot, 0.0f);
        cop.isAI = true;
        cop.isPolice = true;
        world.vehicles.push_back(cop);
    }

    // Maya waiting on the sidewalk at her northern heritage safehouse by Narayanhiti Palace
    Vector2 safePos = city.FindNearestRoadPoint(city.GetLandmarkPos("narayanhiti"), true);
    Vector2 mayaCurb = safePos;
    Vector2 mayaFace{0.0f, 1.0f};
    if (city.FindNearestSidewalkPoint(safePos, mayaCurb, &mayaFace)) {
        safePos = mayaCurb;
    }
    NPC maya;
    maya.role = NPCRole::Ally;
    maya.name = "Maya (Heritage Activist)";
    maya.pos = safePos;
    maya.heading = std::atan2(mayaFace.x, mayaFace.y);
    maya.shirtColor = Color{46, 178, 172, 255};
    maya.pantsColor = Color{36, 38, 48, 255};
    city.ResolveCircleCollision(maya.pos, 0.55f);
    world.npcs.push_back(maya);

    m.stage = MissionStage::M7_TheBanda;
    m.title = "ACT 3 | THE BETRAYAL & THE BANDA";
    m.targetPos = safePos;
    m.hasTarget = true;
    m.objective = "4-STAR BANDA! Break past burning barricades to Maya's safehouse!";
    m.dialogQueue = {
        {"MAYA (Heritage Blogger)", "STOP, Bikram! Look at these photos - that crate wasn't electronics! It's a 14th-century bronze deity looted from a Patan temple!", Color{72, 232, 220, 255}},
        {"MAYA (Heritage Blogger)", "Worse - these bank papers prove Pratap engineered your father's meter-byaj debt just to steal your family land!", Color{72, 232, 220, 255}},
        {"SAJAN (Phone - Panicked)", "DAI! Pratap's men just torched my garage! A citywide political BANDA erupted - burning tires everywhere and DSP Kiran has a 4-star warrant on you!", Color{90, 225, 165, 255}},
        {"MAYA", "Run! Cut through the rain and burning barricades to my safehouse north of Narayanhiti Palace!", Color{72, 232, 220, 255}},
    };
}

// --- ACT 4: SETTLING THE DEBT ---
void StartMission8DeadSignal(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    ClearHostilePursuers(world);
    ClearMissionTargets(world);
    world.bandaBarricades.clear();
    m.currentAct = 4;
    world.player.wantedStars = 0;
    world.player.wantedHeat = 0.0f;
    world.timeOfDay = 8.4f; // Crisp bright Himalayan morning!
    world.monsoonRain = false;
    world.loadShedding = false;

    // 3 Armored Pratap Convoy Scorpios patrolling Singha Durbar -> Maitighar!
    const char* convoyHubs[3] = {"singha_durbar", "maitighar", "baneshwor_chowk"};
    const auto& roads = city.GetRoads();
    for (int i = 0; i < 3; ++i) {
        Vector2 spot = city.FindNearestRoadPoint(city.GetLandmarkPos(convoyHubs[i]), true);
        Vehicle suv = CreateVehicle(VehicleType::ThugSUV, spot, 0.5f * i);
        suv.isMissionTarget = true;
        suv.isAI = true;
        suv.health = suv.maxHealth = 120.0f;
        suv.maxSpeed = 14.5f;
        suv.label = "Pratap Armored Convoy";
        for (int ri = 0; ri < static_cast<int>(roads.size()); ++ri) {
            if (roads[ri].kind == "main" && roads[ri].points.size() >= 2 &&
                std::hypot(roads[ri].points[0].x - spot.x, roads[ri].points[0].y - spot.y) < 160.0f) {
                suv.aiRoadIndex = ri;
                suv.aiPointIndex = 1;
                break;
            }
        }
        m.targetVehicleIndices.push_back(static_cast<int>(world.vehicles.size()));
        world.vehicles.push_back(suv);
    }

    m.stage = MissionStage::M8_DeadSignal;
    m.title = "ACT 4 | MISSION 8: DEAD SIGNAL";
    m.targetPos = world.vehicles[m.targetVehicleIndices[0]].pos;
    m.hasTarget = true;
    m.objective = "Destroy Pratap's 3-Scorpio Armored Convoy across Singha Durbar & Maitighar (0/3)";
    m.dialogQueue = {
        {"KANCHA BHAI", "Pratap double-crossed me too, Bikram. My syndicate, Sajan's garage, and Maya's proof - we take his whole empire down today.", Color{255, 130, 62, 255}},
        {"MAYA", "Pratap's 3 armored Scorpios are hauling cash & stolen artifacts along the Singha Durbar–Baneshwor corridor. Wreck all 3!", Color{72, 232, 220, 255}},
    };
}

void StartMission9FinalFlight(WorldState& world, const CityMap& city) {
    MissionSystem& m = world.mission;
    ClearHostilePursuers(world);
    ClearMissionTargets(world);
    m.currentAct = 4;
    world.timeOfDay = 18.5f; // Moody monsoon dusk climax!
    world.monsoonRain = true;
    world.loadShedding = false;

    Vector2 pratapStart = city.FindNearestRoadPoint(city.GetLandmarkPos("baneshwor_chowk"), true);
    Vehicle pratapCar = CreateVehicle(VehicleType::ThugSUV, {pratapStart.x + 25.0f, pratapStart.y}, 0.0f);
    pratapCar.isMissionTarget = true;
    pratapCar.isAI = true;
    pratapCar.health = pratapCar.maxHealth = 185.0f;
    pratapCar.maxSpeed = 16.5f;
    pratapCar.label = "PRATAP JUNG'S ESCAPE SCORPIO";

    // Assign longest main road (Araniko Highway toward Airport corridor) for Pratap's getaway run!
    const auto& roads = city.GetRoads();
    int bestRoad = -1;
    size_t bestPts = 0;
    for (int ri = 0; ri < static_cast<int>(roads.size()); ++ri) {
        if (roads[ri].kind == "main" && roads[ri].points.size() > bestPts &&
            std::hypot(roads[ri].points[0].x - pratapStart.x, roads[ri].points[0].y - pratapStart.y) < 300.0f) {
            bestPts = roads[ri].points.size();
            bestRoad = ri;
        }
    }
    if (bestRoad >= 0) {
        pratapCar.aiRoadIndex = bestRoad;
        pratapCar.aiPointIndex = 1;
        pratapCar.pos = roads[bestRoad].points[0];
    }

    m.pratapVehicleIdx = static_cast<int>(world.vehicles.size());
    world.vehicles.push_back(pratapCar);

    m.stage = MissionStage::M9_FinalFlight;
    m.title = "ACT 4 | FINALE: FINAL FLIGHT";
    m.targetPos = pratapCar.pos;
    m.hasTarget = true;
    m.objective = "MONSOON CLIMAX: Wreck Pratap Jung's Escape Scorpio before the Airport!";
    m.dialogQueue = {
        {"DSP KIRAN (Police Radio)", "Bikram! Maya sent me Pratap's temple-smuggling ledger. My cops are standing down - Pratap is bolting east for Tribhuvan Airport!", Color{102, 182, 255, 255}},
        {"BIKRAM", "Not on my watch. He's carrying the stolen deity AND my father's deed. Time to settle the meter forever!", Color{250, 210, 72, 255}},
    };
}

void ClearYangoPassengerNPC(WorldState& world) {
    if (world.yango.passengerNpcIdx >= 0 &&
        world.yango.passengerNpcIdx < static_cast<int>(world.npcs.size())) {
        NPC& pax = world.npcs[world.yango.passengerNpcIdx];
        pax.active = false;
        pax.alive = false;
        pax.isYangoPassenger = false;
    }
    world.yango.passengerNpcIdx = -1;
}

void StartYangoRide(WorldState& world, const CityMap& city,
                    const std::string& paxName,
                    const std::string& pickupLbl, Vector2 pickupPos,
                    const std::string& dropLbl, Vector2 dropPos,
                    int estFareNPR) {
    ClearYangoPassengerNPC(world);

    // Place every Yango passenger safely on the sidewalk curb facing the carriageway (never mid-road!)
    Vector2 curbPickup = pickupPos;
    Vector2 roadFace{0.0f, 1.0f};
    if (city.FindNearestSidewalkPoint(pickupPos, curbPickup, &roadFace)) {
        pickupPos = curbPickup;
    }
    Vector2 curbDrop = dropPos;
    if (city.FindNearestSidewalkPoint(dropPos, curbDrop)) {
        dropPos = curbDrop;
    }

    NPC pax;
    pax.role = NPCRole::Civilian;
    pax.name = paxName;
    pax.pos = pickupPos;
    pax.heading = std::atan2(roadFace.x, roadFace.y);
    pax.health = pax.maxHealth = 100.0f;
    pax.isYangoPassenger = true;
    pax.shirtColor = Color{228, 42, 52, 255};
    pax.pantsColor = Color{36, 40, 48, 255};
    city.ResolveCircleCollision(pax.pos, 0.55f);
    int idx = static_cast<int>(world.npcs.size());
    world.npcs.push_back(pax);

    world.yango.active = true;
    world.yango.state = 0;
    world.yango.passengerName = paxName;
    world.yango.pickupLabel = pickupLbl;
    world.yango.dropoffLabel = dropLbl;
    world.yango.pickupPos = pax.pos;
    world.yango.dropoffPos = dropPos;
    world.yango.estimatedFareNPR = estFareNPR;
    world.yango.damagedThisRide = false;
    world.yango.passengerNpcIdx = idx;

    world.mission.targetPos = pax.pos;
    world.mission.hasTarget = true;
}

void StartRandomYangoRide(WorldState& world, const CityMap& city) {
    static const struct { const char* id; const char* label; } kYangoStops[] = {
        {"airport",         "TIA Arrivals"},
        {"baneshwor_chowk", "New Baneshwor"},
        {"maitighar",       "Maitighar Mandala"},
        {"thamel",          "Thamel Chowk"},
        {"durbar_marg",     "Durbar Marg"},
        {"boudhanath",      "Boudhanath Stupa"},
        {"patan_durbar",    "Patan Durbar Sq"},
        {"kalanki",         "Kalanki Underpass"},
        {"koteshwor",       "Koteshwor Chowk"},
        {"swayambhunath",   "Swayambhunath"},
    };
    static const char* kPaxNames[] = {
        "Ramesh Adhikari", "Sita Gurung", "Bishal Tamang", "Pratiksha Shrestha",
        "Dipak Karki", "Anjali Rai", "Nabin Thapa", "Sunita Lama"
    };
    std::vector<int> valid;
    for (int i = 0; i < 10; ++i) {
        if (city.HasLandmark(kYangoStops[i].id)) valid.push_back(i);
    }
    if (valid.size() < 2) return;
    int a = valid[GetRandomValue(0, static_cast<int>(valid.size()) - 1)];
    int b = a;
    for (int tries = 0; tries < 8 && b == a; ++tries) {
        b = valid[GetRandomValue(0, static_cast<int>(valid.size()) - 1)];
    }
    Vector2 pickPos = (std::string(kYangoStops[a].id) == "airport")
                          ? Vector2{2248.0f, -914.5f}
                          : city.FindNearestRoadPoint(city.GetLandmarkPos(kYangoStops[a].id), true);
    Vector2 dropPos = (std::string(kYangoStops[b].id) == "airport")
                          ? Vector2{2258.0f, -920.0f}
                          : city.FindNearestRoadPoint(city.GetLandmarkPos(kYangoStops[b].id), true);
    float dist = std::hypot(dropPos.x - pickPos.x, dropPos.y - pickPos.y);
    int fare = std::max(300, 180 + static_cast<int>(dist * 0.24f));
    const char* paxName = kPaxNames[GetRandomValue(0, 7)];

    StartYangoRide(world, city, paxName, kYangoStops[a].label, pickPos,
                   kYangoStops[b].label, dropPos, fare);
    world.mission.objective = "YANGO SHIFT: Pick up " + std::string(paxName) + " at " + kYangoStops[a].label;
}

void SpawnLoanSharkAmbush(WorldState& world, const CityMap& city, Vector2 center) {
    ClearYangoPassengerNPC(world);
    world.yango.active = false;

    for (int i = 0; i < 2; ++i) {
        NPC g;
        g.role = NPCRole::LoanSharkGoon;
        g.name = "Loan-Shark Goon";
        g.pos = {center.x + (i == 0 ? 5.2f : -4.8f), center.y + (i == 0 ? 3.0f : -3.4f)};
        g.health = g.maxHealth = 60.0f;
        g.shirtColor = (i == 0) ? Color{165, 36, 36, 255} : Color{135, 28, 42, 255};
        g.pantsColor = Color{36, 36, 44, 255};
        city.ResolveCircleCollision(g.pos, 0.55f);
        world.npcs.push_back(g);
    }

    world.mission.stage = MissionStage::M0_FightGoons;
    world.mission.title = "ACT 1 | LOAN-SHARK AMBUSH";
    world.mission.targetPos = center;
    world.mission.hasTarget = true;
    world.mission.objective = "Defeat the 2 loan-shark goons ambushing your Yango taxi! (F exit, SPACE punch)";
    world.mission.dialogQueue = {
        {"LOAN-SHARK GOON", "Oy! Dubai returnee! Thought driving Yango in your father's old Maruti would pay Rs. 2,50,000?", Color{245, 78, 68, 255}},
        {"BIKRAM", "Get your hands off Baba's cab! I earned every rupee today - and I'm not handing over these keys!", Color{250, 210, 72, 255}},
    };
}

} // namespace

void FinishIntroStartYango(WorldState& world, const CityMap& city, bool showDialog) {
    world.intro.active = false;
    world.intro.timer = world.intro.duration;

    // Hand over control right at New Baneshwor Chowk (westbound Madan Bhandari Marg lane facing Akashe Pul & Traffic Booth!)
    const Vector2 baneshworStart{12.6f, 21.5f};
    const float baneshworHeading = std::atan2(-34.5f, -9.0f);

    if (!world.vehicles.empty()) {
        Vehicle& cab = world.vehicles[0];
        cab.pos = baneshworStart;
        cab.heading = baneshworHeading;
        cab.speed = 0.0f;
        cab.lateralVel = 0.0f;
        cab.headlightsOn = true;
        cab.label = "Yango Maruti 800 Taxi";
        city.ResolveCircleCollision(cab.pos, cab.width * 0.56f);
        world.player.vehicleIdx = 0;
        world.player.pos = cab.pos;
        world.player.heading = cab.heading;
    }

    // Yango Shift #1 starts right at New Baneshwor Chowk: pick up Ramesh Adhikari under Akashe Pul -> Maitighar Mandala!
    Vector2 pickupPos = city.FindNearestRoadPoint({-44.0f, 11.2f}, true);
    Vector2 maitigharDrop = city.FindNearestRoadPoint(city.GetLandmarkPos("maitighar"), true);

    StartYangoRide(world, city, "Ramesh Adhikari", "Baneshwor Akashe Pul", pickupPos,
                   "Maitighar Mandala", maitigharDrop, 550);

    world.mission.currentAct = 1;
    world.mission.stage = MissionStage::M0_YangoFirstRide;
    world.mission.title = "ACT 1 | YANGO SHIFT #1: BANESHWOR -> MAITIGHAR";
    world.mission.objective = "Pick up Ramesh Adhikari under Baneshwor Akashe Pul -> drive to Maitighar Mandala";
    world.mission.bannerTitle = "NEW BANESHWOR CHOWK | YANGO ONLINE";
    world.mission.bannerSub = "First Ride: Baneshwor Akashe Pul -> Maitighar Mandala (Rs. 550)";
    world.mission.bannerTimer = 3.8f;

    if (showDialog) {
        world.mission.dialogQueue = {
            {"BIKRAM", "Made it from TIA to New Baneshwor in Baba's old Maruti. Flight RA 230 from Dubai is behind me - now Kancha Bhai wants Rs. 2,50,000 in 30 days.", Color{250, 210, 72, 255}},
            {"SAJAN (Phone)", "You're live on Yango right at Baneshwor Chowk, dai! Your first passenger is waving just ahead under the Akashe Pul for Maitighar. Drive clean for a tip!", Color{90, 225, 165, 255}},
        };
    } else {
        world.mission.dialogQueue.clear();
    }
}

void InitAct1Missions(WorldState& world, const CityMap& city) {
    world.npcs.clear();
    world.bandaBarricades.clear();
    world.bloodDecals.clear();
    world.yango = YangoRide{};

    // Seat Bikram inside Vehicle #0 (Yango Maruti 800 Taxi) waiting outside TIA Arrivals!
    Vector2 taxiPos = world.vehicles.empty()
                          ? (city.HasLandmark("airport") ? Vector2{2264.0f, -920.0f}
                                                         : city.FindNearestRoadPoint(city.GetLandmarkPos("baneshwor_chowk"), true))
                          : world.vehicles[0].pos;
    world.player.pos = taxiPos;
    world.player.heading = world.vehicles.empty() ? (-PI * 0.5f) : world.vehicles[0].heading;
    world.player.vehicleIdx = world.vehicles.empty() ? -1 : 0;

    // 18 Living Kathmandu pedestrians strolling sidewalks across Baneshwor, Ring Road, Maitighar & Durbar Marg!
    SpawnRoamingPedestrians(world, city);

    // 60 Crowded Tribhuvan International Airport (TIA) travelers, waiting families, security guards & airside crew!
    SpawnTIAAirportCrowd(world, city);

    // 4 Uniformed Nepal Police / APF Security Guards stationed at Sansad Bhawan (BICC) South Gate & Forecourt Steps!
    {
        const struct { Vector2 pos; float heading; const char* name; } kSansadGuards[4] = {
            {{ 78.4f,  21.4f}, 0.24f, "Sansad Gate Guard"},
            {{ 87.0f,  23.6f}, 0.24f, "Sansad Gate Guard"},
            {{ 90.2f, -24.5f}, 0.24f, "Parliament Security"},
            {{100.8f, -21.8f}, 0.24f, "Parliament Security"},
        };
        for (const auto& sg : kSansadGuards) {
            NPC guard;
            guard.role = NPCRole::PoliceOfficer;
            guard.name = sg.name;
            guard.pos = sg.pos;
            guard.heading = sg.heading;
            guard.health = guard.maxHealth = 120.0f;
            guard.shirtColor = Color{28, 52, 108, 255};
            guard.pantsColor = Color{22, 36, 72, 255};
            world.npcs.push_back(guard);
        }
    }

    // 6 Uniformed Nepal Army / Nepal Police Security Guards stationed in front of Singha Durbar Main West Gate & Sentry Booths!
    if (city.HasLandmark("singha_durbar")) {
        Vector2 sd = city.GetLandmarkPos("singha_durbar");
        const float sc = 1.05f;
        const float yawRad = -101.47f * DEG2RAD;
        const float c = std::cos(yawRad), s = std::sin(yawRad);
        auto sdW = [&](float lx, float lz) -> Vector2 {
            float sx = lx * sc, sz = lz * sc;
            return {sd.x + sx * c + sz * s, sd.y - sx * s + sz * c};
        };
        const struct { float lx; float lz; const char* name; } kSinghaGuards[6] = {
            {-11.2f, 36.2f, "Singha Durbar Guard"},
            { 11.2f, 36.2f, "Singha Durbar Guard"},
            { -6.4f, 36.4f, "Main Gate Sentry"},
            {  6.4f, 36.4f, "Main Gate Sentry"},
            {-16.6f, 35.8f, "Compound Patrol"},
            { 16.6f, 35.8f, "Compound Patrol"},
        };
        for (const auto& sg : kSinghaGuards) {
            NPC guard;
            guard.role = NPCRole::PoliceOfficer;
            guard.name = sg.name;
            guard.pos = sdW(sg.lx, sg.lz);
            guard.heading = yawRad; // Facing outward (+Z local -> West) directly onto Singha Durbar Chowk!
            guard.health = guard.maxHealth = 120.0f;
            guard.shirtColor = Color{32, 58, 42, 255}; // Nepal Army / Secretariat security olive-navy
            guard.pantsColor = Color{24, 38, 30, 255};
            world.npcs.push_back(guard);
        }
    }

    // 4 Uniformed Nepal Army / Palace Museum Guards stationed outside Narayanhiti South Main Gate facing Durbar Marg!
    if (city.HasLandmark("narayanhiti")) {
        const float yawRad = -7.35f * DEG2RAD; // Outward (+Z local -> SSW straight down Durbar Marg!)
        const float dux = 0.128f, duz = -0.992f;
        const float dnx = 0.992f, dnz = 0.128f;
        const Vector2 pGate{-1768.0f, -2756.0f};
        const struct { float lat; float fwd; const char* name; } kNarayanhitiGuards[4] = {
            {-9.2f, -2.6f, "Narayanhiti Gate Guard"},
            { 9.2f, -2.6f, "Narayanhiti Gate Guard"},
            {-5.4f, -2.2f, "Palace Museum Sentry"},
            { 5.4f, -2.2f, "Palace Museum Sentry"},
        };
        for (const auto& ng : kNarayanhitiGuards) {
            NPC guard;
            guard.role = NPCRole::PoliceOfficer;
            guard.name = ng.name;
            guard.pos = {pGate.x + dnx * ng.lat + dux * ng.fwd,
                         pGate.y + dnz * ng.lat + duz * ng.fwd};
            guard.homePos = guard.pos;
            guard.heading = yawRad;
            guard.isPinned = true;
            guard.health = guard.maxHealth = 120.0f;
            guard.shirtColor = Color{32, 58, 42, 255};
            guard.pantsColor = Color{24, 38, 30, 255};
            world.npcs.push_back(guard);
        }
    }

    // Begin the story with the Nepal Airlines A320 landing at TIA -> Automated drive through Namaste Gate to Baneshwor Chowk!
    world.intro.active = true;
    world.intro.timer = 0.0f;
    world.intro.duration = 28.0f;
    world.intro.touchdownSmokeDone = false;

    world.mission.currentAct = 1;
    world.mission.stage = MissionStage::IntroCutscene;
    world.mission.title = "ACT 1 | ARRIVAL AT TIA -> NEW BANESHWOR";
    world.mission.dialogQueue.clear();
    world.mission.targetPos = taxiPos;
    world.mission.hasTarget = false;
    world.mission.objective = "Flight RA 230 landing at TIA -> driving to New Baneshwor Chowk";
}

void JumpToMissionStage(WorldState& world, const CityMap& city, MissionStage targetStage) {
    world.intro.active = false;
    world.mission.dialogQueue.clear();
    ClearYangoPassengerNPC(world);
    world.yango.active = false;

    if (targetStage >= MissionStage::M1_GoToThamel) {
        world.player.hasKhukuri = true;
        for (auto& npc : world.npcs) {
            if (npc.role == NPCRole::LoanSharkGoon) npc.alive = false;
        }
    }
    switch (targetStage) {
        case MissionStage::M0_YangoFirstRide:
            FinishIntroStartYango(world, city, false);
            break;
        case MissionStage::M0_YangoSecondRide: {
            Vector2 banPick = city.FindNearestRoadPoint(city.GetLandmarkPos("baneshwor_chowk"), true);
            Vector2 thamelDrop = city.FindNearestRoadPoint(city.GetLandmarkPos("thamel"), true);
            StartYangoRide(world, city, "Sita Gurung", "New Baneshwor", banPick, "Thamel Chowk", thamelDrop, 850);
            world.mission.stage = MissionStage::M0_YangoSecondRide;
            world.mission.title = "ACT 1 | YANGO SHIFT #2: BANESHWOR -> THAMEL";
            world.mission.objective = "Pick up Sita Gurung at New Baneshwor -> drive across Bijulibazar Bridge to Thamel";
            break;
        }
        case MissionStage::M0_FightGoons:
            SpawnLoanSharkAmbush(world, city, city.FindNearestRoadPoint(city.GetLandmarkPos("baneshwor_chowk"), true));
            world.mission.dialogQueue.clear();
            break;
        case MissionStage::M2_HijackTanker:
            StartMission2DrySeason(world, city);
            break;
        case MissionStage::M3_SmashMicrobuses:
            StartMission3RouteWar(world, city);
            break;
        case MissionStage::M4_MeetPratap:
            StartAct2MeetPratap(world, city);
            break;
        case MissionStage::M4_StealTender:
            StartMission4StealTender(world, city);
            break;
        case MissionStage::M5_VipEscort:
            StartMission5VipEscort(world, city);
            break;
        case MissionStage::M6_PatanCrate:
            StartMission6PatanCrate(world, city);
            break;
        case MissionStage::M7_TheBanda:
            StartAct3TheBanda(world, city);
            break;
        case MissionStage::M8_DeadSignal:
            StartMission8DeadSignal(world, city);
            break;
        case MissionStage::M9_FinalFlight:
            StartMission9FinalFlight(world, city);
            break;
        case MissionStage::FreeRoam:
            world.bandaBarricades.clear();
            ClearHostilePursuers(world);
            ClearMissionTargets(world);
            world.player.debtNPR = 0;
            world.mission.stage = MissionStage::FreeRoam;
            world.mission.title = "POST-GAME FREE ROAM - KATHMANDU YANGO SHIFT";
            StartRandomYangoRide(world, city);
            break;
        default:
            break;
    }
}

void UpdateMissions(WorldState& world, const CityMap& city, SoundEngine& audio, float dt) {
    MissionSystem& m = world.mission;
    Player& p = world.player;

    if (m.bannerTimer > 0.0f) {
        m.bannerTimer = std::max(0.0f, m.bannerTimer - dt);
    }

    // Emit crackling fire & dark smoke particles from active Act 3 Banda tire barricades!
    for (const auto& bar : world.bandaBarricades) {
        if (std::hypot(bar.pos.x - p.pos.x, bar.pos.y - p.pos.y) < 120.0f && GetRandomValue(0, 3) == 0) {
            float rx = static_cast<float>(GetRandomValue(-10, 10)) * 0.08f;
            float rz = static_cast<float>(GetRandomValue(-10, 10)) * 0.08f;
            bool flame = (GetRandomValue(0, 2) != 0);
            float gy = city.GetTerrainHeight(bar.pos.x, bar.pos.y);
            world.SpawnParticle(
                {bar.pos.x + rx, gy + 0.85f, bar.pos.y + rz},
                {rx * 0.3f, flame ? 3.2f : 4.2f, rz * 0.3f},
                flame ? 0.55f : 1.1f,
                flame ? 0.52f : 0.78f,
                flame ? Color{255, 138, 32, 235} : Color{42, 42, 48, 175}
            );
        }
    }

    if (world.intro.active || m.stage == MissionStage::IntroCutscene) {
        return;
    }

    if (!m.dialogQueue.empty()) {
        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
            world.touch.skipPressed || world.touch.attackPressed) {
            m.dialogQueue.erase(m.dialogQueue.begin());
            if (m.dialogQueue.empty() && m.stage == MissionStage::IntroDialog) {
                m.stage = MissionStage::M0_YangoFirstRide;
            }
        }
        return;
    }

    if (IsKeyPressed(KEY_M) && p.vehicleIdx >= 0 &&
        world.vehicles[p.vehicleIdx].type == VehicleType::MarutiTaxi) {
        p.meterRunning = !p.meterRunning;
        audio.PlayMeterChime();
        if (p.meterRunning) {
            p.meterDistanceM = 0.0f;
            p.currentFareNPR = 50;
        }
    }

    // Press Y in Free Roam to dispatch a fresh Yango passenger ride anywhere in Kathmandu!
    if (IsKeyPressed(KEY_Y) && m.stage == MissionStage::FreeRoam) {
        StartRandomYangoRide(world, city);
        audio.PlayMeterChime();
        m.bannerTitle = "YANGO RIDE ACCEPTED";
        m.bannerSub = world.yango.pickupLabel + " -> " + world.yango.dropoffLabel +
                      " (Rs. " + std::to_string(world.yango.estimatedFareNPR) + ")";
        m.bannerTimer = 3.0f;
    }

    Vector2 rawGarage = city.GetLandmarkPos("sajan_garage");
    static Vector2 cachedRawGarage{1e9f, 1e9f};
    static Vector2 cachedGaragePos{0.0f, 0.0f};
    if (std::abs(rawGarage.x - cachedRawGarage.x) > 0.1f ||
        std::abs(rawGarage.y - cachedRawGarage.y) > 0.1f) {
        cachedRawGarage = rawGarage;
        cachedGaragePos = city.FindNearestRoadPoint(rawGarage, true);
    }
    const Vector2 garagePos = cachedGaragePos;
    if (p.vehicleIdx >= 0) {
        float gdx = p.pos.x - garagePos.x;
        float gdz = p.pos.y - garagePos.y;
        if (gdx * gdx + gdz * gdz < 14.0f * 14.0f) {
            if (IsKeyPressed(KEY_R)) {
                world.vehicles[p.vehicleIdx].health = world.vehicles[p.vehicleIdx].maxHealth;
                audio.PlayMeterChime();
                m.bannerTitle = "SAJAN'S GARAGE";
                m.bannerSub = "Vehicle patched up for free, bhai!";
                m.bannerTimer = 2.6f;
            }
        }
    }

    // Quick mission advance key (F9) steps cleanly through ALL 4 Acts!
    if (IsKeyPressed(KEY_F9)) {
        switch (m.stage) {
            case MissionStage::M0_YangoFirstRide: {
                Vector2 banPick = city.FindNearestRoadPoint(city.GetLandmarkPos("baneshwor_chowk"), true);
                Vector2 thamelDrop = city.FindNearestRoadPoint(city.GetLandmarkPos("thamel"), true);
                StartYangoRide(world, city, "Sita Gurung", "New Baneshwor", banPick, "Thamel Chowk", thamelDrop, 850);
                m.stage = MissionStage::M0_YangoSecondRide;
                m.title = "ACT 1 | YANGO SHIFT #2: BANESHWOR -> THAMEL";
                m.objective = "Pick up Sita Gurung at New Baneshwor -> drive across Bijulibazar Bridge to Thamel";
                return;
            }
            case MissionStage::M0_YangoSecondRide:
                SpawnLoanSharkAmbush(world, city, p.pos);
                return;
            case MissionStage::M0_FightGoons:
                for (auto& npc : world.npcs) {
                    if (npc.role == NPCRole::LoanSharkGoon) npc.alive = false;
                }
                break;
            case MissionStage::M1_GoToThamel:
            case MissionStage::M1_EscapeToTeku:
                ClearHostilePursuers(world);
                world.loadShedding = false;
                StartMission2DrySeason(world, city);
                return;
            case MissionStage::M2_HijackTanker:
            case MissionStage::M2_DeliverTanker:
                ClearHostilePursuers(world);
                StartMission3RouteWar(world, city);
                return;
            case MissionStage::M3_SmashMicrobuses:
            case MissionStage::M3_EscapePoliceOnPulsar:
                p.wantedStars = 0;
                StartAct2MeetPratap(world, city);
                return;
            case MissionStage::M4_MeetPratap:
                StartMission4StealTender(world, city);
                return;
            case MissionStage::M4_StealTender:
                StartMission5VipEscort(world, city);
                return;
            case MissionStage::M5_VipEscort:
                StartMission6PatanCrate(world, city);
                return;
            case MissionStage::M6_PatanCrate:
            case MissionStage::M6_DeliverCrate:
                StartAct3TheBanda(world, city);
                return;
            case MissionStage::M7_TheBanda:
                StartMission8DeadSignal(world, city);
                return;
            case MissionStage::M8_DeadSignal:
                StartMission9FinalFlight(world, city);
                return;
            case MissionStage::M9_FinalFlight:
                if (m.pratapVehicleIdx >= 0 && m.pratapVehicleIdx < static_cast<int>(world.vehicles.size())) {
                    world.vehicles[m.pratapVehicleIdx].smashed = true;
                }
                break;
            default:
                break;
        }
    }

    auto tickYangoRide = [&]() -> bool {
        if (!world.yango.active) return false;
        float dist = std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y);
        if (world.yango.state == 0) {
            if (dist < 13.5f && p.vehicleIdx >= 0) {
                ClearYangoPassengerNPC(world);
                world.yango.state = 1;
                m.targetPos = world.yango.dropoffPos;
                m.hasTarget = true;
                p.meterRunning = true;
                p.meterDistanceM = 0.0f;
                p.currentFareNPR = 50;
                audio.PlayMeterChime();
                m.objective = "YANGO RIDE: Drive " + world.yango.passengerName + " to " + world.yango.dropoffLabel;
                m.bannerTitle = "PASSENGER BOARDED";
                m.bannerSub = world.yango.passengerName + " -> " + world.yango.dropoffLabel + " (Drive clean for Rs. 150 tip!)";
                m.bannerTimer = 3.2f;
            }
        } else {
            if (dist < 16.5f && p.vehicleIdx >= 0) {
                int cleanTip = world.yango.damagedThisRide ? 0 : 150;
                int totalPay = std::max(world.yango.estimatedFareNPR, p.currentFareNPR + 250) + cleanTip;
                p.moneyNPR += totalPay;
                p.debtNPR = std::max(0, p.debtNPR - totalPay);
                p.meterRunning = false;
                world.yango.tripsCompleted++;
                world.yango.driverRating = std::clamp(
                    world.yango.driverRating + (world.yango.damagedThisRide ? -0.08f : 0.02f),
                    3.80f, 5.00f);
                audio.PlayMissionPassed();
                m.bannerTitle = "YANGO RIDE COMPLETED!";
                m.bannerSub = "+Rs. " + std::to_string(totalPay) +
                              (cleanTip > 0 ? " (incl. Rs. 150 Clean-Ride Tip!)" : " (Rough ride - no tip)");
                m.bannerTimer = 3.6f;
                return true;
            }
        }
        return false;
    };

    switch (m.stage) {
        case MissionStage::IntroCutscene:
        case MissionStage::IntroDialog:
            break;

        case MissionStage::M0_YangoFirstRide: {
            if (tickYangoRide()) {
                // Dispatch Shift #2: Maitighar Mandala -> Thamel Chowk past Singha Durbar & Durbar Marg!
                Vector2 maitiPick = city.FindNearestRoadPoint({p.pos.x - 16.0f, p.pos.y - 6.0f}, true);
                Vector2 thamelDrop = city.FindNearestRoadPoint(city.GetLandmarkPos("thamel"), true);
                StartYangoRide(world, city, "Sita Gurung", "Maitighar Mandala", maitiPick,
                               "Thamel Chowk", thamelDrop, 850);
                m.stage = MissionStage::M0_YangoSecondRide;
                m.title = "ACT 1 | YANGO SHIFT #2: MAITIGHAR -> THAMEL";
                m.objective = "Pick up Sita Gurung at Maitighar Mandala -> drive past Singha Durbar to Thamel";
                m.dialogQueue = {
                    {"RAMESH ADHIKARI", "Dhanyabad dai! Smooth ride from Baneshwor across Bijulibazar Bridge. Rated you 5 stars on Yango!", Color{90, 225, 165, 255}},
                    {"YANGO DISPATCH", "PING! New ride request right at Maitighar Mandala: Sita Gurung -> Thamel Chowk (Est. Rs. 850).", Color{245, 72, 78, 255}},
                };
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M0_YangoSecondRide: {
            if (tickYangoRide()) {
                // Loan-shark goons ambush Bikram's Yango cab right at drop-off!
                SpawnLoanSharkAmbush(world, city, p.pos);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M0_FightGoons: {
            int aliveGoons = 0;
            Vector2 lastGoonPos = p.pos;
            for (const auto& npc : world.npcs) {
                if (npc.role == NPCRole::LoanSharkGoon && npc.alive) {
                    ++aliveGoons;
                    lastGoonPos = npc.pos;
                }
            }
            m.targetPos = lastGoonPos;
            m.hasTarget = (aliveGoons > 0);
            m.objective = "Defeat the loan-shark goons at Baneshwor Chowk (" + std::to_string(aliveGoons) + " left)";

            if (aliveGoons == 0) {
                p.moneyNPR += 1500;
                p.hasKhukuri = true;
                audio.PlayMissionPassed();
                m.bannerTitle = "BANESHWOR DEFENDED";
                m.bannerSub = "+Rs. 1,500 | KHUKURI UNLOCKED ([TAB] to equip)";
                m.bannerTimer = 3.8f;

                Vector2 durbarRoad = city.FindNearestRoadPoint(city.GetLandmarkPos("durbar_marg"), true);
                Vector2 mgrCurb = durbarRoad;
                Vector2 mgrFace{0.0f, 1.0f};
                if (city.FindNearestSidewalkPoint(durbarRoad, mgrCurb, &mgrFace)) {
                    durbarRoad = mgrCurb;
                }
                NPC mgr;
                mgr.role = NPCRole::BarManager;
                mgr.name = "Durbar Marg Club Manager";
                mgr.pos = durbarRoad;
                mgr.heading = std::atan2(mgrFace.x, mgrFace.y);
                mgr.shirtColor = Color{60, 210, 240, 255};
                mgr.pantsColor = Color{28, 30, 38, 255};
                world.npcs.push_back(mgr);

                m.stage = MissionStage::M1_GoToThamel;
                m.title = "ACT 1 | MISSION 1: NIGHT SHIFT";
                m.targetPos = durbarRoad;
                m.hasTarget = true;
                m.objective = "Drive past Maitighar & Singha Durbar to Durbar Marg to pick up the Manager";
                m.dialogQueue = {
                    {"KANCHA BHAI (Phone)", "*Spits paan* Oho, Dubai boy has hands! Heard you dropped those sharks right outside Sansad Bhawan.", Color{255, 130, 62, 255}},
                    {"KANCHA BHAI (Phone)", "My club manager is cornered near Durbar Marg / Narayanhiti Palace. Pick him up and get him back to Sajan's Garage. Rs. 8,000!", Color{255, 130, 62, 255}},
                };
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M1_GoToThamel: {
            float dist = std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y);
            if (dist < 14.0f && p.vehicleIdx >= 0) {
                for (auto& npc : world.npcs) {
                    if (npc.role == NPCRole::BarManager) npc.active = false;
                }
                m.managerInCar = true;

                world.loadShedding = true;
                audio.PlayLoadShedding(true);
                p.wantedStars = std::max(p.wantedStars, 1);
                p.wantedHeat = 22.0f;

                Vector2 pursue1 = city.FindNearestRoadPoint({p.pos.x + 28.0f, p.pos.y - 26.0f}, true);
                Vector2 pursue2 = city.FindNearestRoadPoint({p.pos.x - 30.0f, p.pos.y - 20.0f}, true);
                for (Vector2 sp : {pursue1, pursue2}) {
                    Vehicle thug = CreateVehicle(VehicleType::ThugSUV, sp, 0.0f);
                    thug.isAI = true;
                    thug.isHostile = true;
                    world.vehicles.push_back(thug);
                }

                m.stage = MissionStage::M1_EscapeToTeku;
                m.targetPos = garagePos;
                m.hasTarget = true;
                m.objective = "LOAD-SHEDDING! Race past Singha Durbar & Maitighar back to Sajan's Garage!";
                m.dialogQueue = {
                    {"CLUB MANAGER", "Go! Go! Power just cut out across Narayanhiti and Pratap's Black Scorpios are right behind us!", Color{72, 224, 255, 255}},
                    {"BIKRAM", "Hold on! We'll cut past Singha Durbar and Maitighar Mandala straight back to Baneshwor!", Color{250, 210, 72, 255}},
                };
            }
            break;
        }

        case MissionStage::M1_EscapeToTeku: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 14.0f) {
                p.moneyNPR += 8000;
                p.debtNPR = std::max(0, p.debtNPR - 8000);
                p.wantedStars = 0;
                p.wantedHeat = 0.0f;
                world.loadShedding = false;
                audio.PlayMissionPassed();
                ClearHostilePursuers(world);

                m.bannerTitle = "NIGHT SHIFT PASSED!";
                m.bannerSub = "+Rs. 8,000 | Next: Mission 2 - Dry Season";
                m.bannerTimer = 4.0f;
                StartMission2DrySeason(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M2_HijackTanker: {
            if (m.tankerVehicleIdx >= 0 && m.tankerVehicleIdx < static_cast<int>(world.vehicles.size())) {
                m.targetPos = world.vehicles[m.tankerVehicleIdx].pos;
                if (p.vehicleIdx == m.tankerVehicleIdx) {
                    world.vehicles[m.tankerVehicleIdx].isMissionTarget = false;
                    Vector2 chasePos = city.FindNearestRoadPoint({p.pos.x + 32.0f, p.pos.y + 20.0f}, true);
                    Vehicle chaser = CreateVehicle(VehicleType::ThugSUV, chasePos, 0.0f);
                    chaser.isAI = true;
                    chaser.isHostile = true;
                    world.vehicles.push_back(chaser);

                    Vector2 singhaDepot = city.FindNearestRoadPoint(city.GetLandmarkPos("singha_durbar"), true);
                    m.stage = MissionStage::M2_DeliverTanker;
                    m.targetPos = singhaDepot;
                    m.hasTarget = true;
                    m.objective = "Haul the stolen Water Tanker past Baneshwor & Maitighar to Singha Durbar depot!";
                    m.bannerTitle = "TANKER HIJACKED!";
                    m.bannerSub = "Deliver it to Kancha's Singha Durbar depot!";
                    m.bannerTimer = 2.8f;
                    audio.PlayHorn();
                }
            }
            break;
        }

        case MissionStage::M2_DeliverTanker: {
            if (p.vehicleIdx == m.tankerVehicleIdx &&
                std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 16.0f) {
                p.moneyNPR += 12000;
                p.debtNPR = std::max(0, p.debtNPR - 12000);
                p.wantedStars = 0;
                p.wantedHeat = 0.0f;
                ClearHostilePursuers(world);
                audio.PlayMissionPassed();

                m.bannerTitle = "DRY SEASON PASSED!";
                m.bannerSub = "+Rs. 12,000 | Next: Mission 3 - Route War";
                m.bannerTimer = 4.0f;
                StartMission3RouteWar(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M3_SmashMicrobuses: {
            int smashedCount = 0;
            Vector2 nextBusPos = city.GetLandmarkPos("baneshwor_chowk");
            bool foundLive = false;
            for (int idx : m.microbusIndices) {
                if (idx < 0 || idx >= static_cast<int>(world.vehicles.size())) continue;
                if (world.vehicles[idx].smashed) {
                    ++smashedCount;
                } else if (!foundLive) {
                    nextBusPos = world.vehicles[idx].pos;
                    foundLive = true;
                }
            }
            m.smashedMicrobuses = smashedCount;
            m.targetPos = nextBusPos;
            m.hasTarget = foundLive;
            m.objective = "Smash 3 rival Microbuses at Baneshwor Chowk (Ram or Punch: " +
                          std::to_string(smashedCount) + "/3)";

            if (smashedCount >= 3) {
                p.wantedStars = 3;
                p.wantedHeat = 26.0f;

                Vector2 copSpot = city.FindNearestRoadPoint({p.pos.x - 40.0f, p.pos.y - 25.0f}, true);
                Vehicle cop = CreateVehicle(VehicleType::PoliceJeep, copSpot, 0.0f);
                cop.isAI = true;
                cop.isPolice = true;
                world.vehicles.push_back(cop);

                m.stage = MissionStage::M3_EscapePoliceOnPulsar;
                m.targetPos = garagePos;
                m.hasTarget = true;
                m.objective = "3-STAR POLICE CHASE! Grab the Pulsar 220F & escape to Sajan's Garage!";
                m.bannerTitle = "MICROBUSES WRECKED!";
                m.bannerSub = "DSP Kiran's police are closing in - escape to Sajan's Garage!";
                m.bannerTimer = 3.6f;
            }
            break;
        }

        case MissionStage::M3_EscapePoliceOnPulsar: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 14.0f) {
                p.moneyNPR += 20000;
                p.debtNPR = std::max(0, p.debtNPR - 20000) + 180000;
                p.wantedStars = 0;
                p.wantedHeat = 0.0f;
                audio.PlayMissionPassed();

                m.bannerTitle = "ACT 1 COMPLETE!";
                m.bannerSub = "Pratap Jung doubled your debt! Act 2 Unlocked";
                m.bannerTimer = 4.2f;
                StartAct2MeetPratap(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        // --- ACT 2 HANDLERS ---
        case MissionStage::M4_MeetPratap: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 15.0f) {
                audio.PlayMeterChime();
                StartMission4StealTender(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M4_StealTender: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 12.0f) {
                p.moneyNPR += 25000;
                p.debtNPR = std::max(0, p.debtNPR - 25000);
                audio.PlayMissionPassed();
                m.bannerTitle = "THE TENDER STOLEN!";
                m.bannerSub = "+Rs. 25,000 | Next: VIP Escort";
                m.bannerTimer = 3.6f;
                StartMission5VipEscort(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M5_VipEscort: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 16.0f) {
                p.moneyNPR += 35000;
                p.debtNPR = std::max(0, p.debtNPR - 35000);
                ClearHostilePursuers(world);
                audio.PlayMissionPassed();
                m.bannerTitle = "VIP ESCORT PASSED!";
                m.bannerSub = "+Rs. 35,000 | Next: The Patan Crate";
                m.bannerTimer = 3.6f;
                StartMission6PatanCrate(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M6_PatanCrate: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 14.0f) {
                Vector2 cargoHub = city.FindNearestRoadPoint(city.GetLandmarkPos("maitighar"), true);
                m.stage = MissionStage::M6_DeliverCrate;
                m.targetPos = cargoHub;
                m.hasTarget = true;
                m.objective = "Deliver the sealed Patan Crate to Maitighar Cargo Hub";
                m.bannerTitle = "CRATE LOADED";
                m.bannerSub = "Heavy bronze clinks inside... Deliver to Maitighar!";
                m.bannerTimer = 3.0f;
                audio.PlayMeterChime();
            }
            break;
        }

        case MissionStage::M6_DeliverCrate: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 15.0f) {
                audio.PlayLoadShedding(true);
                m.bannerTitle = "THE BETRAYAL!";
                m.bannerSub = "Pratap framed your father - Citywide BANDA erupts!";
                m.bannerTimer = 4.2f;
                StartAct3TheBanda(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        // --- ACT 3 HANDLER ---
        case MissionStage::M7_TheBanda: {
            if (std::hypot(p.pos.x - m.targetPos.x, p.pos.y - m.targetPos.y) < 16.0f) {
                p.wantedStars = 0;
                p.wantedHeat = 0.0f;
                audio.PlayMissionPassed();
                m.bannerTitle = "ESCAPED THE BANDA!";
                m.bannerSub = "Act 4: Settling the Debt - Strike Back!";
                m.bannerTimer = 4.2f;
                StartMission8DeadSignal(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        // --- ACT 4 HANDLERS ---
        case MissionStage::M8_DeadSignal: {
            int wrecked = 0;
            Vector2 nextTarget = p.pos;
            bool found = false;
            for (int idx : m.targetVehicleIndices) {
                if (idx < 0 || idx >= static_cast<int>(world.vehicles.size())) continue;
                if (world.vehicles[idx].smashed) {
                    ++wrecked;
                } else if (!found) {
                    nextTarget = world.vehicles[idx].pos;
                    found = true;
                }
            }
            m.targetVehiclesDestroyed = wrecked;
            m.targetPos = nextTarget;
            m.hasTarget = found;
            m.objective = "Destroy Pratap's 3-Scorpio Armored Convoy (" + std::to_string(wrecked) + "/3)";

            if (wrecked >= 3) {
                p.moneyNPR += 45000;
                audio.PlayMissionPassed();
                m.bannerTitle = "CONVOY DESTROYED!";
                m.bannerSub = "+Rs. 45,000 | FINALE: Final Flight!";
                m.bannerTimer = 4.0f;
                StartMission9FinalFlight(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }

        case MissionStage::M9_FinalFlight: {
            if (m.pratapVehicleIdx >= 0 && m.pratapVehicleIdx < static_cast<int>(world.vehicles.size())) {
                Vehicle& pratapCar = world.vehicles[m.pratapVehicleIdx];
                m.targetPos = pratapCar.pos;
                m.hasTarget = !pratapCar.smashed;
                if (pratapCar.smashed) {
                    p.moneyNPR += 100000;
                    p.debtNPR = 0;
                    p.wantedStars = 0;
                    p.wantedHeat = 0.0f;
                    world.monsoonRain = false;
                    world.timeOfDay = 17.3f;
                    audio.PlayMissionPassed();

                    m.stage = MissionStage::FreeRoam;
                    m.title = "VICTORY! KATHMANDU FREE ROAM";
                    m.bannerTitle = "DEBT SETTLED - HOME SAVED!";
                    m.bannerSub = "Pratap arrested, Deity recovered, Debt Rs. 0 | Free Roam Unlocked";
                    m.bannerTimer = 6.0f;
                    m.dialogQueue = {
                        {"MAYA", "We got the 14th-century bronze deity back! Patan's temple is whole again, Bikram!", Color{72, 232, 220, 255}},
                        {"DSP KIRAN", "Pratap Jung is in cuffs. And those fake meter-byaj loan papers? Burned to ash. Your family home is safe.", Color{102, 182, 255, 255}},
                        {"SAJAN (Cousin)", "Rs. 0 debt and Baba's Maruti taxi still runs like a dream! Kathmandu is all ours, dai - let's cruise!", Color{90, 225, 165, 255}},
                    };
                    StartRandomYangoRide(world, city);
                    SaveGameState(world);
                    world.hasSaveFile = true;
                }
            }
            break;
        }

        case MissionStage::FreeRoam: {
            if (!world.yango.active) {
                StartRandomYangoRide(world, city);
            }
            if (tickYangoRide()) {
                StartRandomYangoRide(world, city);
                SaveGameState(world);
                world.hasSaveFile = true;
            }
            break;
        }
    }
}

void DrawMissionMarkers3D(const WorldState& world, const CityMap& city,
                          const GameAssets& assets, const WorldRenderer& renderer, float timeSec) {
    if (world.intro.active) return;

    // 1. Render Act 3 Burning Tire Banda Barricades (.glb with bright emissive fire core!)
    if (!world.bandaBarricades.empty() && assets.hasBandaBarricade) {
        renderer.SetMaterialProps(0.55f, 0.25f, 0, true);
        for (const auto& bar : world.bandaBarricades) {
            if (std::hypot(bar.pos.x - world.player.pos.x, bar.pos.y - world.player.pos.y) > 240.0f) continue;
            float bgy = city.GetTerrainHeight(bar.pos.x, bar.pos.y);
            DrawModelEx(assets.bandaBarricade, {bar.pos.x, bgy + 0.12f, bar.pos.y},
                        {0, 1, 0}, bar.yawDeg, {1.15f, 1.15f, 1.15f}, WHITE);
        }
    }

    // 2. Active Mission Waypoint Rings & Beacon
    const MissionSystem& m = world.mission;
    if (!m.hasTarget) return;
    if (m.stage == MissionStage::IntroCutscene ||
        m.stage == MissionStage::M0_FightGoons ||
        m.stage == MissionStage::IntroDialog) return;

    float distToPlayer = std::hypot(m.targetPos.x - world.player.pos.x,
                                    m.targetPos.y - world.player.pos.y);
    float pulse = 1.0f + 0.08f * std::sin(timeSec * 5.0f);
    float tgy = city.GetTerrainHeight(m.targetPos.x, m.targetPos.y);

    Color beaconCol = Color{252, 206, 48, 220};
    if (world.yango.active) {
        beaconCol = (world.yango.state == 0) ? Color{236, 36, 46, 235} : Color{46, 238, 138, 235};
    } else if (m.stage == MissionStage::M3_SmashMicrobuses ||
               m.stage == MissionStage::M8_DeadSignal ||
               m.stage == MissionStage::M9_FinalFlight) {
        beaconCol = Color{245, 58, 52, 220};
    } else if (m.stage == MissionStage::M1_EscapeToTeku ||
               m.stage == MissionStage::M2_DeliverTanker ||
               m.stage == MissionStage::M3_EscapePoliceOnPulsar ||
               m.stage == MissionStage::M5_VipEscort ||
               m.stage == MissionStage::M6_DeliverCrate ||
               m.stage == MissionStage::M7_TheBanda) {
        beaconCol = Color{52, 238, 142, 220};
    } else if (m.stage == MissionStage::M2_HijackTanker ||
               m.stage == MissionStage::M4_StealTender ||
               m.stage == MissionStage::M6_PatanCrate) {
        beaconCol = Color{56, 214, 255, 220};
    }

    DrawCylinderWires({m.targetPos.x, tgy + 0.22f, m.targetPos.y}, 3.6f * pulse, 3.6f * pulse, 0.06f, 28, beaconCol);
    DrawCylinderWires({m.targetPos.x, tgy + 0.42f, m.targetPos.y}, 3.1f * pulse, 3.1f * pulse, 0.04f, 24,
                      Color{beaconCol.r, beaconCol.g, beaconCol.b, 140});

    if (distToPlayer > 18.0f) {
        float bob = tgy + 4.2f + 0.6f * std::sin(timeSec * 4.0f);
        DrawSphere({m.targetPos.x, bob, m.targetPos.y}, 0.65f, beaconCol);
        DrawLine3D({m.targetPos.x, tgy + 0.3f, m.targetPos.y}, {m.targetPos.x, tgy + 26.0f, m.targetPos.y},
                   Color{beaconCol.r, beaconCol.g, beaconCol.b, 130});
    }
}
