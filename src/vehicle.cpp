#include "vehicle.hpp"

#include <rlgl.h>
#include <algorithm>
#include <cmath>

namespace {

float WrapAngle(float a) {
    while (a > PI) a -= 2.0f * PI;
    while (a < -PI) a += 2.0f * PI;
    return a;
}

float AngleDiff(float target, float current) {
    return WrapAngle(target - current);
}

void SpawnExplosionBurst(WorldState& world, Vector2 pos, float baseY) {
    for (int k = 0; k < 22; ++k) {
        float ang = static_cast<float>(k) * (2.0f * PI / 22.0f) + static_cast<float>(GetRandomValue(-10, 10)) * 0.02f;
        float spd = static_cast<float>(GetRandomValue(35, 110)) * 0.1f;
        float up = static_cast<float>(GetRandomValue(25, 95)) * 0.1f;
        Color col = (k % 3 == 0) ? Color{255, 210, 62, 255}
                  : (k % 3 == 1) ? Color{245, 96, 32, 255}
                                 : Color{52, 50, 54, 220};
        world.SpawnParticle({pos.x, baseY + 1.1f, pos.y},
                            {std::cos(ang) * spd, up, std::sin(ang) * spd},
                            0.65f + static_cast<float>(GetRandomValue(0, 45)) * 0.01f,
                            0.65f + static_cast<float>(GetRandomValue(0, 55)) * 0.01f,
                            col);
    }
}

struct ArterialRoadCache {
    size_t sourceRoadCount = 0;
    std::vector<int> indices;
    std::vector<Vector2> mids;

    void EnsureBuilt(const std::vector<Road>& roads) {
        if (sourceRoadCount == roads.size() && !indices.empty()) return;
        sourceRoadCount = roads.size();
        indices.clear();
        mids.clear();
        for (int i = 0; i < static_cast<int>(roads.size()); ++i) {
            const auto& r = roads[i];
            if ((r.kind == "main" || r.kind == "secondary") && r.points.size() >= 2) {
                indices.push_back(i);
                mids.push_back(r.points[r.points.size() / 2]);
            }
        }
        // Fallback to residential if map had no main/secondary roads
        if (indices.empty()) {
            for (int i = 0; i < static_cast<int>(roads.size()); ++i) {
                if (roads[i].points.size() >= 2) {
                    indices.push_back(i);
                    mids.push_back(roads[i].points[roads[i].points.size() / 2]);
                }
            }
        }
    }
};

ArterialRoadCache& GetArterialCache(const std::vector<Road>& roads) {
    static ArterialRoadCache cache;
    cache.EnsureBuilt(roads);
    return cache;
}

// Compute Nepal Left-Hand-Drive lane offset vector for travel tangent (ux, uz)
Vector2 NepalLeftLaneOffset(float ux, float uz, float roadWidth) {
    float off = std::clamp(roadWidth * 0.24f, 1.35f, 3.6f);
    // In Raylib right-handed XZ (+X East, +Z South, +Y Up), up x fwd = (uz, -ux) is LEFT!
    return {uz * off, -ux * off};
}

bool TryPlaceTrafficOnNearbyRoad(Vehicle& v, const WorldState& world, const CityMap& city,
                                 Vector2 center, Vector2 preferFwd,
                                 float minDist, float maxDist, int excludeIdx) {
    const auto& roads = city.GetRoads();
    auto& cache = GetArterialCache(roads);
    if (cache.indices.empty()) return false;

    const float searchR = maxDist + 130.0f;
    const float searchRSq = searchR * searchR;

    struct Candidate {
        int roadIdx;
        int ptIdx;
        int dir;
        Vector2 pos;
        float heading;
        float score;
    };
    std::vector<Candidate> cands;
    cands.reserve(48);

    const int total = static_cast<int>(cache.indices.size());
    int startOff = GetRandomValue(0, std::max(0, total - 1));
    int scanned = 0;

    for (int k = 0; k < total && cands.size() < 40; ++k) {
        int ci = (startOff + k) % total;
        float mdx = cache.mids[ci].x - center.x;
        float mdz = cache.mids[ci].y - center.y;
        if (mdx * mdx + mdz * mdz > searchRSq) continue;
        ++scanned;

        int ri = cache.indices[ci];
        const auto& r = roads[ri];
        if (r.name == "TIA Airport Access Boulevard" &&
            v.type != VehicleType::MarutiTaxi && v.type != VehicleType::PulsarBike) {
            continue;
        }
        for (int pi = 0; pi + 1 < static_cast<int>(r.points.size()); ++pi) {
            Vector2 a = r.points[pi];
            Vector2 b = r.points[pi + 1];
            float dx = b.x - a.x;
            float dz = b.y - a.y;
            float segLen = std::hypot(dx, dz);
            if (segLen < 8.0f) continue;

            float t = static_cast<float>(GetRandomValue(20, 80)) * 0.01f;
            Vector2 basePos{a.x + dx * t, a.y + dz * t};
            if (r.name == "TIA Airport Access Boulevard" &&
                std::hypot(basePos.x - 2264.0f, basePos.y + 920.0f) < 48.0f) {
                continue;
            }
            float dist = std::hypot(basePos.x - center.x, basePos.y - center.y);
            if (dist < minDist || dist > maxDist) continue;

            int dir = (r.oneWayDir != 0) ? r.oneWayDir : ((GetRandomValue(0, 1) == 0) ? 1 : -1);
            float ux = (dx / segLen) * static_cast<float>(dir);
            float uz = (dz / segLen) * static_cast<float>(dir);
            Vector2 lane = NepalLeftLaneOffset(ux, uz, r.width);
            Vector2 spawnPos{basePos.x + lane.x, basePos.y + lane.y};

            // Verify clear spacing from all other active vehicles
            bool crowded = false;
            for (int vi = 0; vi < static_cast<int>(world.vehicles.size()); ++vi) {
                if (vi == excludeIdx) continue;
                float vd = std::hypot(world.vehicles[vi].pos.x - spawnPos.x,
                                      world.vehicles[vi].pos.y - spawnPos.y);
                if (vd < 13.5f) {
                    crowded = true;
                    break;
                }
            }
            if (crowded) continue;

            float dotFwd = ((spawnPos.x - center.x) * preferFwd.x +
                            (spawnPos.y - center.y) * preferFwd.y) / std::max(1.0f, dist);
            float mainBonus = (r.kind == "main") ? 1.4f : 0.4f;
            float score = mainBonus + dotFwd * 0.85f + static_cast<float>(GetRandomValue(0, 100)) * 0.008f;
            cands.push_back({ri, (dir > 0) ? (pi + 1) : pi, dir, spawnPos, std::atan2(ux, uz), score});
            break; // One candidate per road way keeps traffic distributed across streets!
        }
        if (scanned > 260 && !cands.empty()) break;
    }

    if (cands.empty()) return false;
    auto best = std::max_element(cands.begin(), cands.end(),
                                 [](const Candidate& a, const Candidate& b) { return a.score < b.score; });

    v.pos = best->pos;
    v.heading = best->heading;
    v.aiRoadIndex = best->roadIdx;
    v.aiPointIndex = best->ptIdx;
    v.aiDir = best->dir;
    v.speed = std::min(v.maxSpeed * 0.65f, 8.5f + static_cast<float>(GetRandomValue(0, 35)) * 0.1f);
    v.lateralVel = 0.0f;
    v.stuckTimer = 0.0f;
    city.ResolveCircleCollision(v.pos, v.width * 0.56f);
    return true;
}

bool TryChainNextRoad(Vehicle& v, const std::vector<Road>& roads) {
    auto& cache = GetArterialCache(roads);
    if (cache.indices.empty()) return false;

    float fwdX = std::sin(v.heading);
    float fwdZ = std::cos(v.heading);
    int bestRoad = -1;
    int bestPt = 0;
    int bestDir = 1;
    float bestScore = -1e9f;

    for (size_t ci = 0; ci < cache.indices.size(); ++ci) {
        int ri = cache.indices[ci];
        if (ri == v.aiRoadIndex) continue;
        // Quick midpoint distance reject
        float mdx = cache.mids[ci].x - v.pos.x;
        float mdz = cache.mids[ci].y - v.pos.y;
        if (mdx * mdx + mdz * mdz > 320.0f * 320.0f) continue;

        const auto& r = roads[ri];
        if (r.points.size() < 2) continue;

        // Check start endpoint -> forward (skip if one-way backward)
        if (r.oneWayDir != -1) {
            Vector2 p0 = r.points.front();
            Vector2 p1 = r.points[1];
            float d = std::hypot(p0.x - v.pos.x, p0.y - v.pos.y);
            if (d < 16.0f) {
                float dx = p1.x - p0.x, dz = p1.y - p0.y;
                float len = std::hypot(dx, dz);
                if (len > 1.0f) {
                    float align = (dx / len) * fwdX + (dz / len) * fwdZ;
                    float score = align * 2.0f - d * 0.08f + (r.kind == "main" ? 0.5f : 0.0f);
                    if (align > -0.25f && score > bestScore) {
                        bestScore = score;
                        bestRoad = ri;
                        bestPt = 1;
                        bestDir = 1;
                    }
                }
            }
        }
        // Check end endpoint -> backward (skip if one-way forward)
        if (r.oneWayDir != 1) {
            Vector2 p0 = r.points.back();
            Vector2 p1 = r.points[r.points.size() - 2];
            float d = std::hypot(p0.x - v.pos.x, p0.y - v.pos.y);
            if (d < 16.0f) {
                float dx = p1.x - p0.x, dz = p1.y - p0.y;
                float len = std::hypot(dx, dz);
                if (len > 1.0f) {
                    float align = (dx / len) * fwdX + (dz / len) * fwdZ;
                    float score = align * 2.0f - d * 0.08f + (r.kind == "main" ? 0.5f : 0.0f);
                    if (align > -0.25f && score > bestScore) {
                        bestScore = score;
                        bestRoad = ri;
                        bestPt = static_cast<int>(r.points.size()) - 2;
                        bestDir = -1;
                    }
                }
            }
        }
    }

    if (bestRoad >= 0) {
        v.aiRoadIndex = bestRoad;
        v.aiPointIndex = bestPt;
        v.aiDir = bestDir;
        return true;
    }
    return false;
}

float GetVehicleMass(VehicleType type) {
    switch (type) {
        case VehicleType::SajhaBus:
        case VehicleType::NepalYatayat:
        case VehicleType::GoldenBus:
        case VehicleType::RiddhiSiddhiBus:
        case VehicleType::WaterTanker:
            return 4.6f;
        case VehicleType::Microbus:
        case VehicleType::PoliceJeep:
        case VehicleType::ThugSUV:
            return 1.85f;
        case VehicleType::PulsarBike:
            return 0.38f;
        case VehicleType::MarutiTaxi:
        default:
            return 1.0f;
    }
}

struct OBB2D {
    Vector2 c;
    Vector2 u; // right axis
    Vector2 v; // forward axis
    float hw;
    float hl;
};

OBB2D MakeVehicleOBB(const Vehicle& veh) {
    float fx = std::sin(veh.heading);
    float fz = std::cos(veh.heading);
    float rx = std::cos(veh.heading);
    float rz = -std::sin(veh.heading);
    return {veh.pos, {rx, rz}, {fx, fz}, veh.width * 0.48f, veh.length * 0.48f};
}

// Exact 2D Separating Axis Theorem (SAT) collision between two oriented vehicle bounding boxes
bool TestVehicleOBB(const Vehicle& va, const Vehicle& vb,
                    Vector2& outNormal, float& outPen, Vector2& outContact) {
    // Fast broadphase bounding circle reject
    float maxR = 0.52f * (va.length + vb.length) + 0.5f;
    float dx = vb.pos.x - va.pos.x;
    float dz = vb.pos.y - va.pos.y;
    if (dx * dx + dz * dz > maxR * maxR) return false;

    OBB2D a = MakeVehicleOBB(va);
    OBB2D b = MakeVehicleOBB(vb);

    Vector2 axes[4] = {a.u, a.v, b.u, b.v};
    float minOverlap = 1e9f;
    Vector2 bestAxis{1.0f, 0.0f};

    for (const Vector2& ax : axes) {
        float projA = a.hw * std::abs(ax.x * a.u.x + ax.y * a.u.y) +
                      a.hl * std::abs(ax.x * a.v.x + ax.y * a.v.y);
        float projB = b.hw * std::abs(ax.x * b.u.x + ax.y * b.u.y) +
                      b.hl * std::abs(ax.x * b.v.x + ax.y * b.v.y);
        float dist = std::abs(dx * ax.x + dz * ax.y);
        float overlap = (projA + projB) - dist;
        if (overlap <= 0.0f) return false;
        if (overlap < minOverlap) {
            minOverlap = overlap;
            bestAxis = ax;
        }
    }

    // Orient normal from A -> B
    if (dx * bestAxis.x + dz * bestAxis.y < 0.0f) {
        bestAxis.x = -bestAxis.x;
        bestAxis.y = -bestAxis.y;
    }

    outNormal = bestAxis;
    outPen = minOverlap;

    // Approximate contact point clamped onto A's OBB toward B
    float relU = dx * a.u.x + dz * a.u.y;
    float relV = dx * a.v.x + dz * a.v.y;
    float cU = std::clamp(relU, -a.hw, a.hw);
    float cV = std::clamp(relV, -a.hl, a.hl);
    outContact = {a.c.x + a.u.x * cU + a.v.x * cV, a.c.y + a.u.y * cU + a.v.y * cV};
    return true;
}

} // namespace

Vehicle CreateVehicle(VehicleType type, Vector2 pos, float heading) {
    Vehicle v;
    v.type = type;
    v.pos = pos;
    v.heading = heading;

    switch (type) {
        case VehicleType::MarutiTaxi:
            v.length = 3.65f;
            v.width = 1.65f;
            v.height = 1.55f;
            v.maxSpeed = 26.0f;
            v.accel = 17.5f;
            v.turnRate = 2.95f;
            v.health = v.maxHealth = 135.0f;
            v.primaryColor = Color{28, 30, 34, 255};
            v.secondaryColor = Color{236, 234, 226, 255};
            v.label = "Maruti 800 Taxi";
            break;

        case VehicleType::Microbus:
            v.length = 4.9f;
            v.width = 1.95f;
            v.height = 2.15f;
            v.maxSpeed = 20.0f;
            v.accel = 11.0f;
            v.turnRate = 2.2f;
            v.health = v.maxHealth = 100.0f;
            v.primaryColor = Color{235, 238, 242, 255};
            v.secondaryColor = Color{34, 102, 184, 255};
            v.label = "Ratna Park Micro";
            break;

        case VehicleType::WaterTanker:
            v.length = 6.2f;
            v.width = 2.25f;
            v.height = 2.75f;
            v.maxSpeed = 17.5f;
            v.accel = 9.0f;
            v.turnRate = 1.85f;
            v.health = v.maxHealth = 240.0f;
            v.primaryColor = Color{208, 92, 38, 255};
            v.secondaryColor = Color{178, 190, 202, 255};
            v.label = "Water Tanker";
            break;

        case VehicleType::PulsarBike:
            v.length = 2.1f;
            v.width = 0.85f;
            v.height = 1.25f;
            v.maxSpeed = 29.5f;
            v.accel = 22.0f;
            v.turnRate = 3.70f;
            v.health = v.maxHealth = 80.0f;
            v.primaryColor = Color{198, 34, 42, 255};
            v.secondaryColor = Color{24, 24, 28, 255};
            v.label = "Pulsar 220F";
            break;

        case VehicleType::PoliceJeep:
            v.length = 4.95f;
            v.width = 1.95f;
            v.height = 2.02f;
            v.maxSpeed = 25.5f;
            v.accel = 15.0f;
            v.turnRate = 2.55f;
            v.health = v.maxHealth = 175.0f;
            v.primaryColor = Color{22, 56, 132, 255};
            v.secondaryColor = Color{242, 244, 248, 255};
            v.isPolice = true;
            v.label = "Nepal Police Patrol Van";
            break;

        case VehicleType::ThugSUV:
            v.length = 4.6f;
            v.width = 2.0f;
            v.height = 1.95f;
            v.maxSpeed = 25.0f;
            v.accel = 15.5f;
            v.turnRate = 2.45f;
            v.health = v.maxHealth = 160.0f;
            v.primaryColor = Color{22, 22, 26, 255};
            v.secondaryColor = Color{48, 50, 56, 255};
            v.label = "Black Scorpio";
            break;

        case VehicleType::SajhaBus:
            v.length = 9.8f;
            v.width = 2.52f;
            v.height = 3.25f;
            v.maxSpeed = 17.5f;
            v.accel = 8.2f;
            v.turnRate = 1.65f;
            v.health = v.maxHealth = 280.0f;
            v.primaryColor = Color{26, 148, 62, 255};
            v.secondaryColor = Color{244, 246, 248, 255};
            v.label = "Sajha Yatayat Bus";
            break;

        case VehicleType::NepalYatayat:
            v.length = 8.80f;
            v.width = 2.40f;
            v.height = 3.18f;
            v.maxSpeed = 18.2f;
            v.accel = 8.8f;
            v.turnRate = 1.75f;
            v.health = v.maxHealth = 260.0f;
            v.primaryColor = Color{186, 36, 36, 255};
            v.secondaryColor = Color{242, 240, 234, 255};
            v.label = "Nepal Yatayat Bus";
            break;

        case VehicleType::GoldenBus:
            v.length = 9.60f;
            v.width = 2.48f;
            v.height = 3.22f;
            v.maxSpeed = 17.8f;
            v.accel = 8.4f;
            v.turnRate = 1.68f;
            v.health = v.maxHealth = 275.0f;
            v.primaryColor = Color{208, 162, 54, 255};
            v.secondaryColor = Color{154, 112, 32, 255};
            v.label = "Golden Yatayat Bus";
            break;

        case VehicleType::RiddhiSiddhiBus:
            v.length = 9.40f;
            v.width = 2.46f;
            v.height = 3.20f;
            v.maxSpeed = 18.0f;
            v.accel = 8.6f;
            v.turnRate = 1.70f;
            v.health = v.maxHealth = 270.0f;
            v.primaryColor = Color{244, 246, 248, 255};
            v.secondaryColor = Color{28, 84, 168, 255};
            v.label = "Riddhi Siddhi Bus";
            break;
    }
    return v;
}

void SpawnInitialVehicles(WorldState& world, const CityMap& city) {
    world.vehicles.clear();

    Vector2 baneshworRoad = city.FindNearestRoadPoint({-4.0f, 17.0f}, true);

    // 0: Bikram's Baba's White Kathmandu Yango Maruti 800 Taxi right at TIA Arrivals Drop-off Forecourt!
    Vector2 yangoStartPos = city.HasLandmark("airport") ? Vector2{2264.0f, -920.0f} : baneshworRoad;
    float yangoStartHeading = city.HasLandmark("airport") ? (-PI * 0.5f) : -1.32f;
    Vehicle yangoTaxi = CreateVehicle(VehicleType::MarutiTaxi, yangoStartPos, yangoStartHeading);
    yangoTaxi.label = "Yango Maruti 800 Taxi";
    yangoTaxi.headlightsOn = true;
    world.vehicles.push_back(yangoTaxi);

    // Parked Pulsar 220F near Baneshwor / Sansad Bhawan gate
    Vector2 sansadRoad = city.FindNearestRoadPoint({26.0f, 14.0f}, true);
    world.vehicles.push_back(CreateVehicle(VehicleType::PulsarBike, sansadRoad, -1.32f));

    // Parked Nepal Police Pickup Patrol Van stationed on security duty outside Sansad Bhawan South Gate!
    {
        Vehicle gateVan = CreateVehicle(VehicleType::PoliceJeep, {71.5f, 23.2f}, 1.33f);
        gateVan.isAI = false;
        gateVan.isPolice = true;
        city.ResolveCircleCollision(gateVan.pos, gateVan.width * 0.56f);
        world.vehicles.push_back(gateVan);
    }

    // Parked Nepal Police Security Patrol Van stationed outside Singha Durbar Main Gate!
    if (city.HasLandmark("singha_durbar")) {
        Vector2 sd = city.GetLandmarkPos("singha_durbar");
        float yawRad = -8.0f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        Vector2 vanPos{sd.x + (-22.0f * 1.05f) * c + (40.5f * 1.05f) * s,
                       sd.y - (-22.0f * 1.05f) * s + (40.5f * 1.05f) * c};
        Vehicle sdVan = CreateVehicle(VehicleType::PoliceJeep, vanPos, 1.35f);
        sdVan.isAI = false;
        sdVan.isPolice = true;
        city.ResolveCircleCollision(sdVan.pos, sdVan.width * 0.56f);
        world.vehicles.push_back(sdVan);
    }

    // Parked Water Tanker near Civil Hospital / Minbhawan
    Vector2 civilRoad = city.FindNearestRoadPoint(city.GetLandmarkPos("civil_hospital"), true);
    world.vehicles.push_back(CreateVehicle(VehicleType::WaterTanker, civilRoad, -1.5f));

    // Parked Microbus at Maitighar Mandala
    Vector2 maitigharRoad = city.FindNearestRoadPoint(city.GetLandmarkPos("maitighar"), true);
    world.vehicles.push_back(CreateVehicle(VehicleType::Microbus, maitigharRoad, 1.57f));

    // Parked Black Scorpio near Durbar Marg / Narayanhiti
    Vector2 durbarRoad = city.FindNearestRoadPoint(city.GetLandmarkPos("durbar_marg"), true);
    world.vehicles.push_back(CreateVehicle(VehicleType::ThugSUV, durbarRoad, 0.0f));

    // Sajan's Garage parked Pulsar near Baneshwor
    Vector2 garageRoad = city.FindNearestRoadPoint(city.GetLandmarkPos("sajan_garage"), true);
    world.vehicles.push_back(CreateVehicle(VehicleType::PulsarBike, {garageRoad.x + 6.0f, garageRoad.y}, 0.0f));

    // Iconic Kathmandu Bus Fleet cruising Baneshwor Araniko Highway right near Akashe Pul!
    const struct { VehicleType type; Vector2 hint; float heading; } kHeroBuses[3] = {
        {VehicleType::SajhaBus,        {-52.0f, 14.2f},  1.32f},
        {VehicleType::NepalYatayat,    {-28.0f, 24.0f}, -1.32f},
        {VehicleType::RiddhiSiddhiBus, { 42.0f, 29.0f}, -1.32f},
    };
    for (const auto& hb : kHeroBuses) {
        Vehicle bus = CreateVehicle(hb.type, hb.hint, hb.heading);
        bus.isAI = true;
        bus.isTraffic = true;
        bus.maxSpeed *= 0.56f;
        int idx = static_cast<int>(world.vehicles.size());
        if (!TryPlaceTrafficOnNearbyRoad(bus, world, city, hb.hint, {0.97f, 0.25f}, 4.0f, 44.0f, idx)) {
            bus.pos = city.FindNearestRoadPoint(hb.hint, true);
        }
        world.vehicles.push_back(bus);
    }

    // 34 Live GTA-Style Streaming Kathmandu Traffic Vehicles (Full Bus Fleet: Sajha, Nepal Yatayat, Golden, Riddhi Siddhi + Taxis, Microbuses, Tankers & Pulsars!)
    static const VehicleType kTrafficMix[20] = {
        VehicleType::MarutiTaxi,      VehicleType::SajhaBus,        VehicleType::MarutiTaxi,      VehicleType::Microbus,
        VehicleType::NepalYatayat,    VehicleType::ThugSUV,         VehicleType::MarutiTaxi,      VehicleType::GoldenBus,
        VehicleType::MarutiTaxi,      VehicleType::Microbus,        VehicleType::RiddhiSiddhiBus, VehicleType::MarutiTaxi,
        VehicleType::WaterTanker,     VehicleType::NepalYatayat,    VehicleType::MarutiTaxi,      VehicleType::SajhaBus,
        VehicleType::Microbus,        VehicleType::GoldenBus,       VehicleType::RiddhiSiddhiBus, VehicleType::ThugSUV,
    };

    constexpr int kTrafficCount = 34;
    for (int t = 0; t < kTrafficCount; ++t) {
        VehicleType vt = (t == 5 || t == 19) ? VehicleType::PulsarBike : kTrafficMix[t % 20];
        Vehicle ai = CreateVehicle(vt, baneshworRoad, 0.0f);
        ai.isAI = true;
        ai.isTraffic = true;
        ai.maxSpeed *= 0.56f;
        int newIdx = static_cast<int>(world.vehicles.size());
        if (TryPlaceTrafficOnNearbyRoad(ai, world, city, baneshworRoad, {-0.97f, -0.25f}, 18.0f, 195.0f, newIdx)) {
            world.vehicles.push_back(ai);
        }
    }

    // 3 Streaming Nepal Police Patrol Vans (always patrolling Ring Road & city arteries!)
    for (int c = 0; c < 3; ++c) {
        Vehicle cop = CreateVehicle(VehicleType::PoliceJeep, baneshworRoad, 0.5f * c);
        cop.isAI = true;
        cop.isTraffic = true;
        cop.isPolice = true;
        cop.maxSpeed *= 0.62f;
        int newIdx = static_cast<int>(world.vehicles.size());
        if (TryPlaceTrafficOnNearbyRoad(cop, world, city, baneshworRoad, {-0.97f, -0.25f}, 45.0f, 200.0f, newIdx)) {
            world.vehicles.push_back(cop);
        }
    }
}

void UpdateVehicles(WorldState& world, const CityMap& city, SoundEngine& audio, float dt, float timeSec) {
    const auto& roads = city.GetRoads();
    Player& player = world.player;

    int recycledThisFrame = 0;

    for (int i = 0; i < static_cast<int>(world.vehicles.size()); ++i) {
        Vehicle& v = world.vehicles[i];

        // Emit dark smoke & embers from smashed or heavily damaged vehicles
        if (v.smashed || v.health < v.maxHealth * 0.45f) {
            v.smokeTimer -= dt;
            if (v.smokeTimer <= 0.0f) {
                v.smokeTimer = v.smashed ? 0.11f : 0.22f;
                float rx = static_cast<float>(GetRandomValue(-8, 8)) * 0.06f;
                float rz = static_cast<float>(GetRandomValue(-8, 8)) * 0.06f;
                float gy = city.GetTerrainHeight(v.pos.x, v.pos.y);
                Color sc = v.smashed && (GetRandomValue(0, 2) == 0)
                               ? Color{248, 128, 32, 230}
                               : Color{48, 48, 54, 185};
                world.SpawnParticle({v.pos.x + rx, gy + 1.35f, v.pos.y + rz},
                                    {rx * 0.6f, 2.8f, rz * 0.6f},
                                    0.85f, v.smashed ? 0.68f : 0.45f, sc);
            }
        }

        if (v.smashed) {
            v.speed *= std::max(0.0f, 1.0f - 5.0f * dt);
            v.headlightsOn = false;
            continue;
        }

        bool playerDriven = (player.vehicleIdx == i);
        if (playerDriven && world.intro.active) {
            // Driven smoothly along the real OSM TIA -> Namaste Gate -> Ring Road -> Baneshwor route by intro autopilot
            continue;
        }
        bool chasePlayer = v.isAI && (v.isHostile || (v.isPolice && player.wantedStars > 0));

        // GTA-Style Dynamic Ring Road Traffic Streaming: keep 35+ Kathmandu cars active around the player!
        if (!playerDriven && v.isTraffic && v.isAI && !v.isMissionTarget && !v.isHostile) {
            float distP = std::hypot(v.pos.x - player.pos.x, v.pos.y - player.pos.y);
            if (std::abs(v.speed) < 0.7f) v.stuckTimer += dt;
            else v.stuckTimer = std::max(0.0f, v.stuckTimer - dt * 2.0f);

            bool farAway = (distP > 225.0f);
            bool fastTraveled = (distP > 360.0f);
            bool stuckTooLong = (v.stuckTimer > 5.5f && distP > 55.0f);

            if ((farAway || stuckTooLong) && recycledThisFrame < (fastTraveled ? 12 : 4)) {
                float minR = fastTraveled ? 24.0f : 72.0f;
                float maxR = fastTraveled ? 185.0f : 205.0f;
                if (TryPlaceTrafficOnNearbyRoad(v, world, city, player.pos, world.cameraForwardXZ, minR, maxR, i)) {
                    ++recycledThisFrame;
                    continue;
                }
            }
            // Don't burn CPU simulating distant vehicles beyond 250m
            if (distP > 250.0f) continue;
        }

        float throttle = 0.0f;
        float steer = 0.0f;
        bool handbrake = false;

        if (playerDriven && !world.intro.active && world.mission.dialogQueue.empty()) {
            throttle = world.touch.fwd;
            steer = world.touch.steer;
            if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) throttle += 1.0f;
            if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) throttle -= 1.0f;
            if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) steer += 1.0f;
            if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) steer -= 1.0f;
            throttle = std::clamp(throttle, -1.0f, 1.0f);
            steer = std::clamp(steer, -1.0f, 1.0f);
            handbrake = IsKeyDown(KEY_SPACE) || world.touch.handbrake;

            // Iconic Nepali double-tone horn with X (also scatters nearby pedestrians!)
            if (IsKeyPressed(KEY_X) || world.touch.hornPressed) {
                audio.PlayHorn();
                world.hornAlertTimer = 0.7f;
            }
        } else if (v.isAI) {
            if (chasePlayer) {
                Vector2 target = player.pos;
                float dx = target.x - v.pos.x;
                float dz = target.y - v.pos.y;
                float dist = std::hypot(dx, dz);
                if (dist < 280.0f && dist > 3.5f) {
                    float desiredH = std::atan2(dx, dz);
                    float diff = AngleDiff(desiredH, v.heading);
                    steer = std::clamp(diff * 2.2f, -1.0f, 1.0f);
                    throttle = (std::abs(diff) < 1.3f) ? 0.92f : 0.35f;
                }
            } else if (v.aiRoadIndex >= 0 && v.aiRoadIndex < static_cast<int>(roads.size())) {
                const auto& r = roads[v.aiRoadIndex];
                if (r.points.size() >= 2) {
                    int ptIdx = std::clamp(v.aiPointIndex, 0, static_cast<int>(r.points.size()) - 1);
                    int prevIdx = std::clamp(ptIdx - v.aiDir, 0, static_cast<int>(r.points.size()) - 1);
                    Vector2 wp = r.points[ptIdx];

                    // Drive in the proper Nepal Left-Hand Drive lane!
                    float segDx = wp.x - r.points[prevIdx].x;
                    float segDz = wp.y - r.points[prevIdx].y;
                    float segLen = std::hypot(segDx, segDz);
                    if (segLen > 0.25f) {
                        Vector2 lane = NepalLeftLaneOffset(segDx / segLen, segDz / segLen, r.width);
                        wp.x += lane.x;
                        wp.y += lane.y;
                    }

                    float dx = wp.x - v.pos.x;
                    float dz = wp.y - v.pos.y;
                    float dist = std::hypot(dx, dz);
                    if (dist < 7.0f) {
                        v.aiPointIndex += v.aiDir;
                        if (v.aiPointIndex >= static_cast<int>(r.points.size()) || v.aiPointIndex < 0) {
                            if (!TryChainNextRoad(v, roads)) {
                                if (v.aiPointIndex >= static_cast<int>(r.points.size())) {
                                    v.aiDir = -1;
                                    v.aiPointIndex = std::max(0, static_cast<int>(r.points.size()) - 2);
                                } else {
                                    v.aiDir = 1;
                                    v.aiPointIndex = std::min(1, static_cast<int>(r.points.size()) - 1);
                                }
                            }
                        }
                    } else {
                        float desiredH = std::atan2(dx, dz);
                        float diff = AngleDiff(desiredH, v.heading);
                        steer = std::clamp(diff * 2.1f, -1.0f, 1.0f);
                        throttle = (std::abs(diff) < 1.1f) ? (v.isMissionTarget ? 0.85f : 0.72f) : 0.28f;

                        // Smart Kathmandu traffic spacing: red lights, cars ahead, AND pedestrians crossing!
                        float fx = std::sin(v.heading);
                        float fz = std::cos(v.heading);
                        bool yielding = false;
                        if (!world.loadShedding && !v.isMissionTarget &&
                            city.IsRedLightAhead(v.pos, fx, fz, timeSec)) {
                            yielding = true;
                        }
                        if (!yielding) {
                            for (int j = 0; j < static_cast<int>(world.vehicles.size()); ++j) {
                                if (j == i) continue;
                                const Vehicle& other = world.vehicles[j];
                                float odx = other.pos.x - v.pos.x;
                                float odz = other.pos.y - v.pos.y;
                                float dSq = odx * odx + odz * odz;
                                if (dSq > 15.0f * 15.0f || dSq < 0.01f) continue;
                                float fwdProj = odx * fx + odz * fz;
                                float latProj = std::abs(odx * fz - odz * fx);
                                if (fwdProj > 1.5f && fwdProj < 13.5f && latProj < 2.2f) {
                                    yielding = true;
                                    if (fwdProj < 7.0f && v.speed > 1.2f) throttle = -0.45f;
                                    else throttle = 0.0f;
                                    break;
                                }
                            }
                        }
                        if (!yielding && !v.isMissionTarget) {
                            float pedLatLimit = v.width * 0.62f + 0.55f;
                            for (const auto& npc : world.npcs) {
                                if (!npc.alive || !npc.active || npc.downedTimer > 0.0f) continue;
                                float ndx = npc.pos.x - v.pos.x;
                                float ndz = npc.pos.y - v.pos.y;
                                float dSq = ndx * ndx + ndz * ndz;
                                if (dSq > 10.5f * 10.5f || dSq < 0.01f) continue;
                                float fwdProj = ndx * fx + ndz * fz;
                                float latProj = std::abs(ndx * fz - ndz * fx);
                                if (fwdProj > 1.2f && fwdProj < 9.5f && latProj < pedLatLimit) {
                                    yielding = true;
                                    break;
                                }
                            }
                        }
                        if (yielding) {
                            if (v.speed > 1.5f) {
                                throttle = -0.82f;
                            } else {
                                throttle = 0.0f;
                                v.speed *= std::max(0.0f, 1.0f - 10.0f * dt);
                                if (std::abs(v.speed) < 0.15f) v.speed = 0.0f;
                            }
                            v.stuckTimer = 0.0f;
                        }
                    }
                }
            }
        }

        float effMaxSpeed = v.maxSpeed;
        if (v.isPolice && player.wantedStars > 0) effMaxSpeed = 24.5f;
        if (v.isHostile) effMaxSpeed = 22.5f;

        if (throttle > 0.0f) {
            v.speed += throttle * v.accel * dt;
        } else if (throttle < 0.0f) {
            if (v.speed > 1.0f) v.speed += throttle * (v.accel * 1.9f) * dt;
            else v.speed += throttle * (v.accel * 0.65f) * dt;
        } else {
            float drag = 6.5f * dt;
            if (std::abs(v.speed) <= drag) v.speed = 0.0f;
            else v.speed -= (v.speed > 0.0f ? drag : -drag);
        }

        // Authentic Kathmandu highway slope gravity (climbing feels weighted, downhill picks up speed!)
        float fwdX = std::sin(v.heading);
        float fwdZ = std::cos(v.heading);
        if (std::abs(v.speed) > 0.4f || std::abs(throttle) > 0.05f) {
            if (std::abs(v.speed) > 0.6f || std::abs(throttle) > 0.05f) {
                float hFront = city.GetTerrainHeight(v.pos.x + fwdX * 1.8f, v.pos.y + fwdZ * 1.8f);
                float hBack = city.GetTerrainHeight(v.pos.x - fwdX * 1.8f, v.pos.y - fwdZ * 1.8f);
                float slopeSin = std::clamp((hFront - hBack) / 3.6f, -0.30f, 0.30f);
                v.speed -= slopeSin * 6.8f * dt;
            }
        }

        if (handbrake) {
            v.speed *= std::max(0.0f, 1.0f - (world.monsoonRain ? 1.85f : 2.3f) * dt);
        }
        v.speed = std::clamp(v.speed, -effMaxSpeed * 0.4f, effMaxSpeed);

        float speedFactor = std::clamp(std::abs(v.speed) / 4.8f, 0.0f, 1.0f);
        float highSpeedDamp = 1.0f / (1.0f + 0.00055f * v.speed * v.speed);
        float reverseSign = (v.speed >= -0.05f) ? 1.0f : -1.0f;
        float turnBoost = handbrake ? 1.48f : 1.0f;
        v.heading = WrapAngle(v.heading + steer * v.turnRate * turnBoost * speedFactor * highSpeedDamp * reverseSign * dt);
        v.steerAngle = steer * 0.45f;

        if (handbrake && std::abs(v.speed) > 6.5f) {
            v.lateralVel += -steer * std::abs(v.speed) * (world.monsoonRain ? 1.12f : 0.92f) * dt;
            if (playerDriven && GetRandomValue(0, 2) == 0) {
                float rearX = v.pos.x - std::sin(v.heading) * (v.length * 0.42f);
                float rearZ = v.pos.y - std::cos(v.heading) * (v.length * 0.42f);
                float rY = city.GetTerrainHeight(rearX, rearZ);
                Color puffCol = world.monsoonRain ? Color{178, 202, 224, 155} : Color{198, 192, 182, 155};
                world.SpawnParticle({rearX, rY + 0.35f, rearZ},
                                    {static_cast<float>(GetRandomValue(-8, 8)) * 0.1f, 1.1f,
                                     static_cast<float>(GetRandomValue(-8, 8)) * 0.1f},
                                    0.45f, 0.46f, puffCol);
            }
        } else if (world.monsoonRain && playerDriven && std::abs(v.speed) > 13.0f && GetRandomValue(0, 4) == 0) {
            float rearX = v.pos.x - std::sin(v.heading) * (v.length * 0.45f);
            float rearZ = v.pos.y - std::cos(v.heading) * (v.length * 0.45f);
            float rY = city.GetTerrainHeight(rearX, rearZ);
            world.SpawnParticle({rearX, rY + 0.28f, rearZ},
                                {static_cast<float>(GetRandomValue(-5, 5)) * 0.1f, 0.85f,
                                 static_cast<float>(GetRandomValue(-5, 5)) * 0.1f},
                                0.30f, 0.34f, Color{168, 194, 218, 130});
        }
        float latGrip = handbrake ? (world.monsoonRain ? 1.75f : 2.2f)
                                  : (world.monsoonRain ? 5.2f : 7.8f);
        v.lateralVel *= std::max(0.0f, 1.0f - latGrip * dt);

        fwdX = std::sin(v.heading);
        fwdZ = std::cos(v.heading);
        float rightX = std::cos(v.heading);
        float rightZ = -std::sin(v.heading);

        Vector2 prevPos = v.pos;
        v.pos.x += (fwdX * v.speed + rightX * v.lateralVel) * dt;
        v.pos.y += (fwdZ * v.speed + rightZ * v.lateralVel) * dt;

        // Upgraded 3-Point Longitudinal Hull World Collision (buildings, highway medians, bridge parapets, underpass walls!)
        Vector2 wallNorm{0.0f, 0.0f};
        if (city.ResolveVehicleHullCollision(v.pos, v.heading, v.length, v.width, wallNorm)) {
            float vx = fwdX * v.speed + rightX * v.lateralVel;
            float vz = fwdZ * v.speed + rightZ * v.lateralVel;
            float vDotN = vx * wallNorm.x + vz * wallNorm.y;
            float wallHitSpeed = std::max(0.0f, -vDotN);

            if (vDotN < 0.0f && (wallNorm.x * wallNorm.x + wallNorm.y * wallNorm.y) > 0.25f) {
                // Smooth wall-sliding projection: absorb normal impact, keep tangential slide!
                float tx = -wallNorm.y;
                float tz = wallNorm.x;
                float vDotT = vx * tx + vz * tz;
                float bounceN = wallHitSpeed * 0.14f;
                float slideT = vDotT * 0.80f;
                float newVx = wallNorm.x * bounceN + tx * slideT;
                float newVz = wallNorm.y * bounceN + tz * slideT;
                v.speed = newVx * fwdX + newVz * fwdZ;
                v.lateralVel = (newVx * rightX + newVz * rightZ) * 0.55f;
            } else {
                v.speed *= -0.18f;
                v.lateralVel *= 0.35f;
            }

            if (wallHitSpeed > 4.2f) {
                if (wallHitSpeed > 7.5f) {
                    v.health = std::max(10.0f, v.health - (wallHitSpeed - 6.5f) * 1.45f);
                }
                if (playerDriven) {
                    if (wallHitSpeed > 5.2f) audio.PlayCrash();
                    world.cameraShake = std::max(world.cameraShake, std::clamp(wallHitSpeed * 0.042f, 0.14f, 0.68f));
                    if (world.yango.active && wallHitSpeed > 6.5f) {
                        world.yango.damagedThisRide = true;
                    }
                    Vector2 sparkPt{v.pos.x - wallNorm.x * (v.width * 0.48f),
                                    v.pos.y - wallNorm.y * (v.width * 0.48f)};
                    float sY = city.GetTerrainHeight(sparkPt.x, sparkPt.y);
                    for (int s = 0; s < 6; ++s) {
                        world.SpawnParticle({sparkPt.x, sY + 0.85f, sparkPt.y},
                                            {wallNorm.x * 3.0f + static_cast<float>(GetRandomValue(-20, 20)) * 0.14f,
                                             static_cast<float>(GetRandomValue(14, 42)) * 0.1f,
                                             wallNorm.y * 3.0f + static_cast<float>(GetRandomValue(-20, 20)) * 0.14f},
                                            0.30f, 0.22f, Color{255, 224, 96, 255});
                    }
                }
            }
        }

        if (playerDriven && v.type == VehicleType::MarutiTaxi && player.meterRunning) {
            float moved = std::hypot(v.pos.x - prevPos.x, v.pos.y - prevPos.y);
            player.meterDistanceM += moved;
            player.currentFareNPR = 50 + static_cast<int>(player.meterDistanceM * 0.25f);
        }
    }

    // Exact 2D OBB (SAT) Vehicle-vs-Vehicle Collisions: realistic mass impulse, corner yaw torque, sparks & shake!
    for (size_t i = 0; i < world.vehicles.size(); ++i) {
        for (size_t j = i + 1; j < world.vehicles.size(); ++j) {
            Vehicle& a = world.vehicles[i];
            Vehicle& b = world.vehicles[j];

            Vector2 normal{1.0f, 0.0f};
            float pen = 0.0f;
            Vector2 contactPt{0.0f, 0.0f};
            if (!TestVehicleOBB(a, b, normal, pen, contactPt)) continue;

            // Keep the automated TIA -> Baneshwor intro drive cinematic & collision-free!
            if (world.intro.active &&
                (static_cast<int>(i) == player.vehicleIdx || static_cast<int>(j) == player.vehicleIdx)) {
                Vehicle& other = (static_cast<int>(i) == player.vehicleIdx) ? b : a;
                float sign = (static_cast<int>(i) == player.vehicleIdx) ? 1.0f : -1.0f;
                other.pos.x += normal.x * sign * (pen + 2.2f);
                other.pos.y += normal.y * sign * (pen + 2.2f);
                other.speed *= 0.4f;
                continue;
            }

            float massA = GetVehicleMass(a.type);
            float massB = GetVehicleMass(b.type);
            float invA = 1.0f / massA;
            float invB = 1.0f / massB;
            float invSum = invA + invB;

            // Mass-weighted positional separation (so Maruti bounces off a Sajha Bus, not vice versa!)
            float sep = pen + 0.02f;
            a.pos.x -= normal.x * sep * (invA / invSum);
            a.pos.y -= normal.y * sep * (invA / invSum);
            b.pos.x += normal.x * sep * (invB / invSum);
            b.pos.y += normal.y * sep * (invB / invSum);

            auto getVel = [](const Vehicle& veh) -> Vector2 {
                float fx = std::sin(veh.heading), fz = std::cos(veh.heading);
                float rx = std::cos(veh.heading), rz = -std::sin(veh.heading);
                return {fx * veh.speed + rx * veh.lateralVel, fz * veh.speed + rz * veh.lateralVel};
            };
            auto setVel = [](Vehicle& veh, Vector2 vel) {
                float fx = std::sin(veh.heading), fz = std::cos(veh.heading);
                float rx = std::cos(veh.heading), rz = -std::sin(veh.heading);
                veh.speed = std::clamp(vel.x * fx + vel.y * fz, -veh.maxSpeed * 0.5f, veh.maxSpeed);
                veh.lateralVel = std::clamp(vel.x * rx + vel.y * rz, -14.0f, 14.0f);
            };

            Vector2 va = getVel(a);
            Vector2 vb = getVel(b);
            float relVn = (vb.x - va.x) * normal.x + (vb.y - va.y) * normal.y;
            float closingSpeed = std::max(0.0f, -relVn);

            if (relVn < 0.0f) {
                const float restitution = 0.28f;
                float jImp = -(1.0f + restitution) * relVn / invSum;
                Vector2 imp{normal.x * jImp, normal.y * jImp};

                setVel(a, {va.x - imp.x * invA, va.y - imp.y * invA});
                setVel(b, {vb.x + imp.x * invB, vb.y + imp.y * invB});

                // Subtle off-center bumper torque so side-swipes spin vehicles naturally
                float rAx = contactPt.x - a.pos.x, rAz = contactPt.y - a.pos.y;
                float rBx = contactPt.x - b.pos.x, rBz = contactPt.y - b.pos.y;
                float torqueA = (rAx * (-imp.y) - rAz * (-imp.x)) * invA;
                float torqueB = (rBx * imp.y - rBz * imp.x) * invB;
                a.heading = WrapAngle(a.heading + std::clamp(torqueA * 0.012f, -0.22f, 0.22f));
                b.heading = WrapAngle(b.heading + std::clamp(torqueB * 0.012f, -0.22f, 0.22f));
            } else {
                a.speed *= 0.85f;
                b.speed *= 0.85f;
            }

            float impactSpeed = std::max(closingSpeed, (std::abs(a.speed) + std::abs(b.speed)) * 0.45f);
            bool playerA = (player.vehicleIdx == static_cast<int>(i));
            bool playerB = (player.vehicleIdx == static_cast<int>(j));
            bool playerInvolved = (playerA || playerB);

            if (playerInvolved && impactSpeed > 4.2f) {
                audio.PlayCrash();
                world.cameraShake = std::max(world.cameraShake, std::clamp(impactSpeed * 0.052f, 0.18f, 0.85f));
                float playerSpd = playerA ? std::abs(a.speed) : std::abs(b.speed);
                if (world.yango.active && impactSpeed > 5.5f && playerSpd > 1.8f) {
                    world.yango.damagedThisRide = true;
                }
                float midY = city.GetTerrainHeight(contactPt.x, contactPt.y);
                int sparkCount = (impactSpeed > 10.0f) ? 11 : 6;
                for (int s = 0; s < sparkCount; ++s) {
                    world.SpawnParticle({contactPt.x, midY + 0.95f, contactPt.y},
                                        {static_cast<float>(GetRandomValue(-28, 28)) * 0.16f,
                                         static_cast<float>(GetRandomValue(16, 48)) * 0.1f,
                                         static_cast<float>(GetRandomValue(-28, 28)) * 0.16f},
                                        0.34f, 0.24f, Color{255, 220, 90, 255});
                }
            }

            auto trySmashTarget = [&](Vehicle& target, bool hitByPlayer) {
                bool smashable = (target.type == VehicleType::Microbus || target.type == VehicleType::ThugSUV);
                if (hitByPlayer && target.isMissionTarget && smashable &&
                    !target.smashed && impactSpeed > 4.2f) {
                    target.health -= std::max(38.0f, impactSpeed * 4.8f);
                    if (target.health <= 0.0f) {
                        target.health = 0.0f;
                        target.smashed = true;
                        audio.PlayExplosion();
                        world.cameraShake = std::max(world.cameraShake, 0.95f);
                        SpawnExplosionBurst(world, target.pos, city.GetTerrainHeight(target.pos.x, target.pos.y));
                    }
                }
            };
            trySmashTarget(b, playerA);
            trySmashTarget(a, playerB);

            bool copInvolved = (a.isPolice || b.isPolice);
            if (playerInvolved && copInvolved && impactSpeed > 6.0f) {
                player.wantedStars = std::max(player.wantedStars, 2);
                player.wantedHeat = 22.0f;
            }
        }
    }
}

namespace {

void ApplyVehicleTerrainTransform(const Vehicle& v, const CityMap& city, float extraRollDeg) {
    float halfL = std::max(1.0f, v.length * 0.44f);
    float halfW = std::max(0.5f, v.width * 0.44f);
    float fx = std::sin(v.heading);
    float fz = std::cos(v.heading);
    float rx = std::cos(v.heading);
    float rz = -std::sin(v.heading);

    float hC = city.GetTerrainHeight(v.pos.x, v.pos.y);
    float hF = city.GetTerrainHeight(v.pos.x + fx * halfL, v.pos.y + fz * halfL);
    float hB = city.GetTerrainHeight(v.pos.x - fx * halfL, v.pos.y - fz * halfL);
    float hR = city.GetTerrainHeight(v.pos.x + rx * halfW, v.pos.y + rz * halfW);
    float hL = city.GetTerrainHeight(v.pos.x - rx * halfW, v.pos.y - rz * halfW);

    // Pitch: positive X rotation tilts +Z downward in right-handed OpenGL, so nose-up is negative X angle
    float pitchDeg = -std::atan2(hF - hB, 2.0f * halfL) * RAD2DEG;
    // Roll: right side higher (+X) tilts around +Z counter-clockwise
    float terrainRollDeg = std::atan2(hR - hL, 2.0f * halfW) * RAD2DEG;

    float avgH = (hC * 2.0f + hF + hB) * 0.25f;
    rlTranslatef(v.pos.x, avgH + 0.24f, v.pos.y);
    rlRotatef(v.heading * RAD2DEG, 0.0f, 1.0f, 0.0f);
    rlRotatef(std::clamp(pitchDeg, -24.0f, 24.0f), 1.0f, 0.0f, 0.0f);
    rlRotatef(std::clamp(terrainRollDeg + extraRollDeg, -28.0f, 28.0f), 0.0f, 0.0f, 1.0f);
}

void DrawNormalizedVehicleModel(const VehicleModelSpec& spec, Color tint) {
    rlPushMatrix();
    rlScalef(spec.scale, spec.scale, spec.scale);
    rlTranslatef(spec.centerOffset.x, spec.centerOffset.y, spec.centerOffset.z);
    if (std::abs(spec.yawOffsetDeg) > 0.01f) {
        rlRotatef(spec.yawOffsetDeg, 0.0f, 1.0f, 0.0f);
    }
    if (std::abs(spec.pitchOffsetDeg) > 0.01f) {
        rlRotatef(spec.pitchOffsetDeg, 1.0f, 0.0f, 0.0f);
    }
    DrawModel(spec.model, {0.0f, 0.0f, 0.0f}, 1.0f, tint);
    rlPopMatrix();
}

} // namespace

void DrawVehicleShadow3D(const Vehicle& v, const CityMap& city, const GameAssets& /*assets*/) {
    rlPushMatrix();
    ApplyVehicleTerrainTransform(v, city, 0.0f);
    // Fast 24-tri sculpted chassis + cabin shadow hull (eliminates 60k-tri double-render on UHD 620!)
    float bodyH = v.height * 0.56f;
    DrawCube({0.0f, bodyH * 0.5f + 0.18f, 0.0f}, v.width * 0.94f, bodyH, v.length * 0.94f, WHITE);
    if (v.type != VehicleType::PulsarBike) {
        DrawCube({0.0f, bodyH + v.height * 0.24f, -v.length * 0.04f},
                 v.width * 0.82f, v.height * 0.42f, v.length * 0.54f, WHITE);
    }
    rlPopMatrix();
}

void DrawVehicle3D(const Vehicle& v, const CityMap& city, const GameAssets& assets,
                   const WorldRenderer& renderer, bool loadShedding, float timeSec) {
    // Subtle arcade drift lean / bike corner bank + real 3D Kathmandu hill pitch & roll!
    float leanDeg = std::clamp(v.lateralVel * 1.35f, -11.0f, 11.0f);
    if (v.type == VehicleType::PulsarBike) {
        leanDeg = std::clamp(v.steerAngle * std::abs(v.speed) * 1.5f, -22.0f, 22.0f);
    }

    rlPushMatrix();
    ApplyVehicleTerrainTransform(v, city, leanDeg);

    // Subtle dark contact AO under tires
    DrawCube({0.0f, 0.02f, 0.0f}, v.width * 0.98f, 0.02f, v.length * 0.96f, Color{8, 9, 12, 130});

    Color tint = v.smashed ? Color{64, 58, 56, 255} : WHITE;

    // Glossy clearcoat automotive PBR properties (vertexAlphaEmissive=false for real downloaded PBR .glbs!)
    if (v.smashed) {
        renderer.SetMaterialProps(0.92f, 0.08f, 0, false);
    } else {
        renderer.SetMaterialProps(0.18f, 0.82f, 0, false);
    }

    if (const VehicleModelSpec* spec = assets.GetVehicleSpec(v.type)) {
        DrawNormalizedVehicleModel(*spec, tint);
    } else {
        renderer.DrawLitBox({0.0f, v.height * 0.5f, 0.0f}, {v.width, v.height, v.length}, v.primaryColor);
    }

    // Illuminated crimson-and-white Yango Rooftop Taxi Sign mounted flush on Bikram's Maruti cab!
    if (v.type == VehicleType::MarutiTaxi && !v.smashed &&
        v.label.find("Yango") != std::string::npos) {
        // Magnetic mounting plinth sitting directly on the taxi roof (y=1.22m)
        DrawCube({0.0f, 1.24f, -0.02f}, 0.66f, 0.05f, 0.25f, Color{28, 30, 34, 255});
        // Iconic Yango crimson-red glowing taxi topper box
        DrawCube({0.0f, 1.34f, -0.02f}, 0.62f, 0.17f, 0.22f, Color{234, 32, 42, 255});
        // Crisp white front & rear illuminated "YANGO" letter bars
        DrawCube({0.0f, 1.34f,  0.095f}, 0.46f, 0.075f, 0.02f, Color{250, 250, 252, 255});
        DrawCube({0.0f, 1.34f, -0.135f}, 0.46f, 0.075f, 0.02f, Color{250, 250, 252, 255});
        // Flush Yango crimson side door trim stripes along lower door beltline
        DrawCube({ 0.72f, 0.56f, 0.02f}, 0.04f, 0.10f, 1.48f, Color{226, 28, 38, 255});
        DrawCube({-0.72f, 0.56f, 0.02f}, 0.04f, 0.10f, 1.48f, Color{226, 28, 38, 255});
    }

    // Dynamic flashing Nepal Police siren lightbar on top of the pickup patrol cab
    if (v.type == VehicleType::PoliceJeep && !v.smashed) {
        bool flip = (static_cast<int>(timeSec * 8.0f) % 2) == 0;
        Color leftL = flip ? Color{255, 42, 42, 255} : Color{90, 18, 22, 255};
        Color rightL = flip ? Color{18, 36, 98, 255} : Color{55, 165, 255, 255};
        DrawCube({-0.43f, 1.96f, 0.50f}, 0.48f, 0.20f, 0.30f, leftL);
        DrawCube({ 0.43f, 1.96f, 0.50f}, 0.48f, 0.20f, 0.30f, rightL);
    }

    // Mission target highlight ring & floating HP bar
    if (v.isMissionTarget && !v.smashed) {
        float pulse = 1.0f + 0.12f * std::sin(timeSec * 6.0f);
        bool smashTarget = (v.type == VehicleType::Microbus || v.type == VehicleType::ThugSUV);
        Color ringCol = smashTarget ? Color{255, 62, 52, 210} : Color{52, 225, 255, 210};
        DrawCylinderWires({0.0f, 0.16f, 0.0f}, v.length * 0.62f * pulse, v.length * 0.62f * pulse,
                          0.22f, 18, ringCol);
        if (smashTarget) {
            float hpFrac = std::clamp(v.health / v.maxHealth, 0.0f, 1.0f);
            DrawCube({0.0f, v.height + 0.95f, 0.0f}, 2.2f, 0.18f, 0.18f, Color{35, 14, 14, 220});
            DrawCube({0.0f, v.height + 0.95f, 0.0f}, 2.2f * hpFrac, 0.20f, 0.20f, Color{245, 64, 52, 255});
        }
    }

    // Soft dual volumetric headlight cones (especially atmospheric during Load-Shedding!)
    if (v.headlightsOn && !v.smashed) {
        float frontZ = v.length * 0.50f;
        unsigned char alpha = loadShedding ? 44 : 18;
        float coneLen = loadShedding ? 11.5f : 5.5f;
        for (float sx : {-v.width * 0.32f, v.width * 0.32f}) {
            DrawTriangle3D(
                {sx, 0.55f, frontZ},
                {sx - 1.35f, 0.14f, frontZ + coneLen},
                {sx + 1.35f, 0.14f, frontZ + coneLen},
                Color{255, 236, 175, alpha}
            );
        }
    }

    rlPopMatrix();
}
