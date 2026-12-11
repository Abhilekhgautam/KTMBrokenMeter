#include "player.hpp"

#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

namespace {

struct PedRoadCache {
    const CityMap* mapPtr = nullptr;
    struct Entry {
        int roadIdx;
        Vector2 center;
    };
    std::vector<Entry> roads;
};

PedRoadCache g_pedRoadCache;

void EnsurePedRoadCache(const CityMap& city) {
    if (g_pedRoadCache.mapPtr == &city && !g_pedRoadCache.roads.empty()) return;
    g_pedRoadCache.mapPtr = &city;
    g_pedRoadCache.roads.clear();
    const auto& allRoads = city.GetRoads();
    for (int i = 0; i < static_cast<int>(allRoads.size()); ++i) {
        const auto& r = allRoads[i];
        if (r.points.size() < 2) continue;
        const Vector2& mid = r.points[r.points.size() / 2];
        g_pedRoadCache.roads.push_back({i, mid});
    }
}

bool TryRecyclePedestrianNearby(NPC& ped, Vector2 focus, const CityMap& city,
                                float minDist, float maxDist) {
    EnsurePedRoadCache(city);
    if (g_pedRoadCache.roads.empty()) return false;
    const auto& allRoads = city.GetRoads();

    std::vector<int> candidates;
    candidates.reserve(48);
    for (const auto& entry : g_pedRoadCache.roads) {
        float d = std::hypot(entry.center.x - focus.x, entry.center.y - focus.y);
        if (d <= maxDist + 90.0f) {
            candidates.push_back(entry.roadIdx);
        }
    }
    if (candidates.empty()) return false;

    for (int attempt = 0; attempt < 36; ++attempt) {
        int ri = candidates[GetRandomValue(0, static_cast<int>(candidates.size()) - 1)];
        const auto& r = allRoads[ri];
        if (r.points.size() < 2) continue;
        int seg = GetRandomValue(0, static_cast<int>(r.points.size()) - 2);
        Vector2 a = r.points[seg];
        Vector2 b = r.points[seg + 1];
        float dx = b.x - a.x;
        float dz = b.y - a.y;
        float len = std::hypot(dx, dz);
        if (len < 5.0f) continue;

        float frac = static_cast<float>(GetRandomValue(18, 82)) * 0.01f;
        float nx = -dz / len;
        float nz = dx / len;

        for (int sTry = 0; sTry < 2; ++sTry) {
            float side = ((attempt + sTry) % 2 == 0) ? 1.0f : -1.0f;
            Vector2 sp{
                a.x + dx * frac + nx * side * (r.width * 0.5f + 1.45f),
                a.y + dz * frac + nz * side * (r.width * 0.5f + 1.45f)
            };
            float distP = std::hypot(sp.x - focus.x, sp.y - focus.y);
            if (distP < minDist || distP > maxDist) continue;
            if (city.IsPointOnRoadAsphalt(sp, 0.55f)) continue;
            if (city.IsPointInWater(sp, 0.75f)) continue;

            city.ResolveCircleCollision(sp, 0.55f);
            if (city.IsPointOnRoadAsphalt(sp, 0.35f)) continue;
            if (city.IsPointInWater(sp, 0.35f)) continue;

            ped.pos = sp;
            ped.walkRoadIdx = ri;
            ped.walkSide = side;
            ped.walkDir = (GetRandomValue(0, 1) == 0) ? 1 : -1;
            ped.walkPtIdx = (ped.walkDir > 0) ? (seg + 1) : seg;
            ped.heading = std::atan2(dx * ped.walkDir, dz * ped.walkDir);
            ped.panicTimer = 0.0f;
            ped.vel = {0.0f, 0.0f};
            return true;
        }
    }
    return false;
}

} // namespace

void UpdatePlayerAndNPCs(WorldState& world, const CityMap& city, SoundEngine& audio, float dt) {
    Player& p = world.player;
    p.punchTimer = std::max(0.0f, p.punchTimer - dt);
    p.punchCooldown = std::max(0.0f, p.punchCooldown - dt);
    p.hurtFlash = std::max(0.0f, p.hurtFlash - dt);
    world.hornAlertTimer = std::max(0.0f, world.hornAlertTimer - dt);

    bool canAct = !world.intro.active && world.mission.dialogQueue.empty();

    // Enter / Exit nearest non-smashed vehicle with F (or mobile touch Car button)
    if (canAct && (IsKeyPressed(KEY_F) || world.touch.interactPressed)) {
        if (p.vehicleIdx >= 0) {
            Vehicle& v = world.vehicles[p.vehicleIdx];
            float sideX = std::cos(v.heading);
            float sideZ = -std::sin(v.heading);
            p.onFlyover = v.onFlyover;
            p.pos = {v.pos.x + sideX * (v.width * 0.85f + 0.6f),
                     v.pos.y + sideZ * (v.width * 0.85f + 0.6f)};
            city.ResolveCircleCollision(p.pos, 0.55f, nullptr, p.onFlyover);
            if (!p.onFlyover && city.IsPointInWater(p.pos, 0.0f)) {
                p.pos = v.pos;
            }
            p.heading = v.heading;
            p.vehicleIdx = -1;
        } else {
            int bestIdx = -1;
            float bestDist = 5.0f;
            for (int i = 0; i < static_cast<int>(world.vehicles.size()); ++i) {
                if (world.vehicles[i].smashed) continue;
                if (world.vehicles[i].onFlyover != p.onFlyover &&
                    city.GetFlyoverDeckLift(p.pos.x, p.pos.y) > 2.2f) {
                    continue;
                }
                float d = std::hypot(world.vehicles[i].pos.x - p.pos.x,
                                     world.vehicles[i].pos.y - p.pos.y);
                if (d < bestDist) {
                    bestDist = d;
                    bestIdx = i;
                }
            }
            if (bestIdx >= 0) {
                p.vehicleIdx = bestIdx;
                Vehicle& v = world.vehicles[bestIdx];
                p.onFlyover = v.onFlyover;
                if (v.isAI) {
                    v.isAI = false;
                    v.isHostile = false;
                    v.isTraffic = false;
                    if (v.isPolice) {
                        p.wantedStars = std::max(p.wantedStars, 2);
                        p.wantedHeat = 25.0f;
                    }
                }
            }
        }
    }

    // Cycle equipped melee weapon with [TAB] (or mobile touch button): Fists -> Bamboo Lathi -> Khukuri
    if (canAct && (IsKeyPressed(KEY_TAB) || world.touch.weaponSwitchPressed)) {
        PlayerWeapon next = p.weapon;
        if (p.weapon == PlayerWeapon::Fists) {
            next = p.hasLathi ? PlayerWeapon::BambooLathi
                              : (p.hasKhukuri ? PlayerWeapon::Khukuri : PlayerWeapon::Fists);
        } else if (p.weapon == PlayerWeapon::BambooLathi) {
            next = p.hasKhukuri ? PlayerWeapon::Khukuri : PlayerWeapon::Fists;
        } else {
            next = PlayerWeapon::Fists;
        }
        if (next != p.weapon) {
            p.weapon = next;
            audio.PlayMenuClick();
        }
    }

    if (p.vehicleIdx >= 0) {
        const Vehicle& v = world.vehicles[p.vehicleIdx];
        p.pos = v.pos;
        p.heading = v.heading;
        p.onFlyover = v.onFlyover;
        p.moveSpeed = 0.0f;
    } else if (canAct) {
        float fwdInput = world.touch.fwd;
        float rightInput = -world.touch.steer;
        if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) fwdInput += 1.0f;
        if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) fwdInput -= 1.0f;
        if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) rightInput += 1.0f;
        if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) rightInput -= 1.0f;

        float len = std::hypot(fwdInput, rightInput);
        if (len > 0.01f) {
            fwdInput /= len;
            rightInput /= len;

            Vector2 fwd = world.cameraForwardXZ;
            float fl = std::hypot(fwd.x, fwd.y);
            if (fl < 1e-4f) { fwd = {0.0f, -1.0f}; fl = 1.0f; }
            fwd.x /= fl;
            fwd.y /= fl;
            Vector2 right{-fwd.y, fwd.x};

            float worldX = fwd.x * fwdInput + right.x * rightInput;
            float worldZ = fwd.y * fwdInput + right.y * rightInput;

            float speed = (IsKeyDown(KEY_LEFT_SHIFT) || world.touch.handbrake) ? 8.6f : 5.2f;
            p.pos.x += worldX * speed * dt;
            p.pos.y += worldZ * speed * dt;
            p.heading = std::atan2(worldX, worldZ);
            p.moveSpeed = speed;
            p.walkCycle += speed * dt * 1.95f;
            city.UpdateFlyoverLayer(p.pos, p.onFlyover);
            city.ResolveCircleCollision(p.pos, 0.55f, nullptr, p.onFlyover);
            if (!p.onFlyover && city.IsPointInWater(p.pos, 0.0f)) {
                p.pos = city.FindNearestRoadPoint(p.pos, true);
            }
        } else {
            p.moveSpeed *= std::max(0.0f, 1.0f - 10.0f * dt);
        }

        // Melee attack (SPACE / Left-Click / Touch) with equipped weapon (Fists / Bamboo Lathi / Khukuri)
        if ((IsKeyPressed(KEY_SPACE) || IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || world.touch.attackPressed) &&
            p.punchCooldown <= 0.0f) {
            float reach = 2.65f;
            float npcDmg = 28.0f;
            float vehDmg = 36.0f;
            float cd = 0.32f;
            int bloodDrops = 6;
            if (p.weapon == PlayerWeapon::BambooLathi) {
                reach = 3.25f;
                npcDmg = 44.0f;
                vehDmg = 52.0f;
                cd = 0.38f;
                bloodDrops = 8;
                audio.PlaySlash();
            } else if (p.weapon == PlayerWeapon::Khukuri) {
                reach = 3.05f;
                npcDmg = 66.0f;
                vehDmg = 64.0f;
                cd = 0.35f;
                bloodDrops = 14;
                audio.PlaySlash();
            } else {
                audio.PlayPunch();
            }

            p.punchTimer = 0.24f;
            p.punchCooldown = cd;

            float fwdX = std::sin(p.heading);
            float fwdZ = std::cos(p.heading);

            for (auto& npc : world.npcs) {
                if (!npc.alive || !npc.active || npc.role == NPCRole::Ally || npc.isYangoPassenger) continue;
                float dx = npc.pos.x - p.pos.x;
                float dz = npc.pos.y - p.pos.y;
                float dist = std::hypot(dx, dz);
                if (dist < reach) {
                    float dot = (dx * fwdX + dz * fwdZ) / std::max(dist, 0.01f);
                    if (dot > 0.15f || dist < 1.35f) {
                        npc.health -= npcDmg;
                        npc.hitFlash = 0.24f;
                        float nx = (dist > 0.01f) ? dx / dist : fwdX;
                        float nz = (dist > 0.01f) ? dz / dist : fwdZ;
                        npc.vel = {nx * 10.2f, nz * 10.2f};

                        float npcGy = city.GetTerrainHeight(npc.pos.x, npc.pos.y);
                        world.SpawnBloodBurst(npc.pos, npcGy, {nx * 3.8f, nz * 3.8f},
                                              bloodDrops, (npc.health <= 0.0f) ? 0.78f : 0.0f);

                        if (npc.role == NPCRole::Civilian) {
                            npc.panicTimer = 5.0f;
                            p.wantedStars = std::max(p.wantedStars, 1);
                            p.wantedHeat = 18.0f;
                        } else if (npc.role == NPCRole::PoliceOfficer) {
                            p.wantedStars = std::max(p.wantedStars, 2);
                            p.wantedHeat = 24.0f;
                        }
                        if (npc.health <= 0.0f) {
                            npc.alive = false;
                            if (npc.role == NPCRole::LoanSharkGoon) {
                                p.moneyNPR += 450;
                            }
                        }
                    }
                }
            }

            // Allow smashing rival microbuses (Act 1) or armored convoy/Pratap SUVs (Act 4) on foot!
            for (auto& v : world.vehicles) {
                bool smashableTarget = v.isMissionTarget && !v.smashed &&
                                       (v.type == VehicleType::Microbus || v.type == VehicleType::ThugSUV);
                if (!smashableTarget) continue;
                float dist = std::hypot(v.pos.x - p.pos.x, v.pos.y - p.pos.y);
                if (dist < 4.5f) {
                    v.health -= vehDmg;
                    audio.PlayCrash();
                    float vehGy = city.GetTerrainHeight(v.pos.x, v.pos.y);
                    for (int k = 0; k < 6; ++k) {
                        world.SpawnParticle({v.pos.x, vehGy + 1.2f, v.pos.y},
                                            {static_cast<float>(GetRandomValue(-25, 25)) * 0.14f,
                                             static_cast<float>(GetRandomValue(15, 45)) * 0.1f,
                                             static_cast<float>(GetRandomValue(-25, 25)) * 0.14f},
                                            0.32f, 0.26f, Color{255, 205, 72, 255});
                    }
                    if (v.health <= 0.0f) {
                        v.health = 0.0f;
                        v.smashed = true;
                        audio.PlayExplosion();
                        for (int k = 0; k < 18; ++k) {
                            float ang = static_cast<float>(k) * (2.0f * PI / 18.0f);
                            world.SpawnParticle({v.pos.x, vehGy + 1.1f, v.pos.y},
                                                {std::cos(ang) * 7.5f, 5.5f, std::sin(ang) * 7.5f},
                                                0.75f, 0.72f, (k % 2 == 0) ? ORANGE : Color{255, 212, 60, 255});
                        }
                    }
                }
            }
        }
    }

    const auto& roads = city.GetRoads();
    float playerCarSpeed = (p.vehicleIdx >= 0) ? std::abs(world.vehicles[p.vehicleIdx].speed) : 0.0f;
    int pedsRecycledThisFrame = 0;

    // Update NPCs (Goons + Yango Passengers + Streaming Kathmandu Pedestrians + OBB Road Accidents!)
    for (auto& npc : world.npcs) {
        if (!npc.alive || !npc.active) continue;
        npc.hitFlash = std::max(0.0f, npc.hitFlash - dt);
        npc.attackCooldown = std::max(0.0f, npc.attackCooldown - dt);
        npc.panicTimer = std::max(0.0f, npc.panicTimer - dt);

        if (std::hypot(npc.vel.x, npc.vel.y) > 0.1f) {
            npc.pos.x += npc.vel.x * dt;
            npc.pos.y += npc.vel.y * dt;
            npc.vel.x *= std::max(0.0f, 1.0f - 6.8f * dt);
            npc.vel.y *= std::max(0.0f, 1.0f - 6.8f * dt);
        }

        // Injured / downed pedestrian after a road accident: stays sprawled on the asphalt!
        if (npc.downedTimer > 0.0f) {
            npc.downedTimer = std::max(0.0f, npc.downedTimer - dt);
            npc.moveSpeed = 0.0f;
            if (npc.downedTimer <= 0.0f) {
                if (npc.health <= 0.0f) {
                    if (npc.role == NPCRole::Civilian && !npc.isYangoPassenger) {
                        // Recycle civilian far away after accident scene settles
                        npc.health = npc.maxHealth;
                        TryRecyclePedestrianNearby(npc, p.pos, city, 75.0f, 138.0f);
                    } else {
                        npc.alive = false;
                    }
                } else {
                    npc.panicTimer = 4.0f;
                }
            }
            city.ResolveCircleCollision(npc.pos, 0.5f);
            continue;
        }

        if (npc.isYangoPassenger) {
            // Waiting Yango taxi passenger holds curb position and faces approaching taxi!
            npc.moveSpeed = 0.0f;
            float dxP = p.pos.x - npc.pos.x;
            float dzP = p.pos.y - npc.pos.y;
            if (dxP * dxP + dzP * dzP > 0.25f) {
                npc.heading = std::atan2(dxP, dzP);
            }
            city.ResolveCircleCollision(npc.pos, 0.5f);
            continue;
        }

        if (npc.role == NPCRole::LoanSharkGoon && canAct) {
            float dx = p.pos.x - npc.pos.x;
            float dz = p.pos.y - npc.pos.y;
            float dist = std::hypot(dx, dz);
            if (dist < 44.0f && dist > 1.35f) {
                float spd = 3.8f;
                npc.pos.x += (dx / dist) * spd * dt;
                npc.pos.y += (dz / dist) * spd * dt;
                npc.heading = std::atan2(dx, dz);
                npc.moveSpeed = spd;
                npc.walkCycle += spd * dt * 2.0f;
            } else {
                npc.moveSpeed *= std::max(0.0f, 1.0f - 10.0f * dt);
                if (dist <= 1.55f && p.vehicleIdx < 0 && npc.attackCooldown <= 0.0f) {
                    p.health = std::max(0.0f, p.health - 9.0f);
                    p.hurtFlash = 0.25f;
                    npc.attackCooldown = 1.05f;
                    audio.PlayPunch();
                }
            }
        } else if (npc.role == NPCRole::Civilian) {
            float dxP = npc.pos.x - p.pos.x;
            float dzP = npc.pos.y - p.pos.y;
            float distP = std::hypot(dxP, dzP);

            // GTA-style live pedestrian streaming across the full 10 km Ring Road!
            // Pinned crowd NPCs (e.g. TIA airport travelers & ground crew) stay permanently at their post.
            if (!npc.isPinned && !npc.isYangoPassenger && distP > 155.0f) {
                bool fastTravel = (distP > 300.0f);
                int budget = fastTravel ? 14 : 3;
                if (pedsRecycledThisFrame < budget) {
                    float minD = fastTravel ? 18.0f : 55.0f;
                    float maxD = fastTravel ? 115.0f : 138.0f;
                    if (TryRecyclePedestrianNearby(npc, p.pos, city, minD, maxD)) {
                        ++pedsRecycledThisFrame;
                        dxP = npc.pos.x - p.pos.x;
                        dzP = npc.pos.y - p.pos.y;
                        distP = std::hypot(dxP, dzP);
                    }
                }
            }

            // Simulate walking/panic within 155m of player for crisp CPU performance
            if (distP < 155.0f) {
                // Smart pedestrian awareness: sidestep oncoming moving Kathmandu traffic!
                bool dodgingCar = false;
                Vector2 dodgeDir{0.0f, 0.0f};
                for (const auto& v : world.vehicles) {
                    if (v.smashed || std::abs(v.speed) < 4.5f) continue;
                    float vdx = npc.pos.x - v.pos.x;
                    float vdz = npc.pos.y - v.pos.y;
                    float vdSq = vdx * vdx + vdz * vdz;
                    if (vdSq > 11.5f * 11.5f || vdSq < 0.01f) continue;
                    float vfx = std::sin(v.heading);
                    float vfz = std::cos(v.heading);
                    float vrx = std::cos(v.heading);
                    float vrz = -std::sin(v.heading);
                    float fwdProj = vdx * vfx + vdz * vfz;
                    float latProj = vdx * vrx + vdz * vrz;
                    if (fwdProj > 0.4f && fwdProj < 10.5f && std::abs(latProj) < v.width * 0.72f + 1.15f) {
                        float sideSign = (latProj >= 0.0f) ? 1.0f : -1.0f;
                        dodgeDir = {vrx * sideSign, vrz * sideSign};
                        dodgingCar = true;
                        break;
                    }
                }

                if ((world.hornAlertTimer > 0.0f && distP < 15.0f) ||
                    (p.punchTimer > 0.0f && distP < 9.0f) ||
                    (playerCarSpeed > 8.5f && distP < 9.5f)) {
                    npc.panicTimer = 3.6f;
                }

                bool onAsphaltNow = city.IsPointOnRoadAsphalt(npc.pos, 0.25f);
                if (world.intro.active && onAsphaltNow) {
                    Vector2 safeCurb{};
                    if (city.FindNearestSidewalkPoint(npc.pos, safeCurb)) {
                        npc.pos = safeCurb;
                        onAsphaltNow = false;
                    }
                }

                if (dodgingCar) {
                    float spd = 5.4f;
                    Vector2 cand{npc.pos.x + dodgeDir.x * spd * dt, npc.pos.y + dodgeDir.y * spd * dt};
                    if (onAsphaltNow || !city.IsPointOnRoadAsphalt(cand, 0.25f)) {
                        npc.pos = cand;
                        npc.heading = std::atan2(dodgeDir.x, dodgeDir.y);
                        npc.moveSpeed = spd;
                        npc.walkCycle += spd * dt * 2.35f;
                    } else {
                        npc.moveSpeed = 0.0f;
                    }
                } else if (onAsphaltNow) {
                    // Immediately step off road asphalt back onto the nearest footpath!
                    Vector2 safeCurb{};
                    if (city.FindNearestSidewalkPoint(npc.pos, safeCurb)) {
                        float sx = safeCurb.x - npc.pos.x;
                        float sz = safeCurb.y - npc.pos.y;
                        float sd = std::hypot(sx, sz);
                        if (sd > 0.1f) {
                            float spd = 3.8f;
                            npc.pos.x += (sx / sd) * spd * dt;
                            npc.pos.y += (sz / sd) * spd * dt;
                            npc.heading = std::atan2(sx, sz);
                            npc.moveSpeed = spd;
                            npc.walkCycle += spd * dt * 2.25f;
                        }
                    } else {
                        npc.moveSpeed *= std::max(0.0f, 1.0f - 8.0f * dt);
                    }
                } else if (npc.panicTimer > 0.0f && distP > 0.1f) {
                    // Scatter away from honking car / street brawl while staying OFF road lanes!
                    float fx = dxP / distP;
                    float fz = dzP / distP;
                    float spd = 4.8f;
                    Vector2 cand{npc.pos.x + fx * spd * dt, npc.pos.y + fz * spd * dt};
                    if (!city.IsPointOnRoadAsphalt(cand, 0.35f)) {
                        npc.pos = cand;
                        npc.heading = std::atan2(fx, fz);
                        npc.moveSpeed = spd;
                        npc.walkCycle += spd * dt * 2.25f;
                    } else {
                        // Slide laterally along footpath instead of bolting into traffic
                        Vector2 lat1{npc.pos.x - fz * spd * dt, npc.pos.y + fx * spd * dt};
                        Vector2 lat2{npc.pos.x + fz * spd * dt, npc.pos.y - fx * spd * dt};
                        if (!city.IsPointOnRoadAsphalt(lat1, 0.35f)) {
                            npc.pos = lat1;
                            npc.heading = std::atan2(-fz, fx);
                            npc.moveSpeed = spd;
                            npc.walkCycle += spd * dt * 2.25f;
                        } else if (!city.IsPointOnRoadAsphalt(lat2, 0.35f)) {
                            npc.pos = lat2;
                            npc.heading = std::atan2(fz, -fx);
                            npc.moveSpeed = spd;
                            npc.walkCycle += spd * dt * 2.25f;
                        } else {
                            npc.moveSpeed = 0.0f;
                        }
                    }
                } else if (npc.isPinned) {
                    // Pinned TIA airport crowd: waiting families stand/chat; travelers & crew stroll gently near homePos
                    Vector2 target = npc.homePos;
                    if (npc.wanderRadius > 0.5f) {
                        double phase = static_cast<double>(npc.homePos.x) * 0.13 +
                                       static_cast<double>(npc.homePos.y) * 0.17;
                        int stepBucket = static_cast<int>(std::floor((GetTime() + phase) / 6.5));
                        float ang = static_cast<float>(stepBucket) * 2.18f + static_cast<float>(phase);
                        // Pause every 4th bucket as if checking phone/luggage/flight board
                        if ((stepBucket & 3) != 0) {
                            float rad = npc.wanderRadius * (0.45f + 0.55f * std::abs(std::sin(ang * 1.7f)));
                            target.x += std::cos(ang) * rad;
                            target.y += std::sin(ang) * rad;
                        }
                    }
                    float dx = target.x - npc.pos.x;
                    float dz = target.y - npc.pos.y;
                    float dist = std::hypot(dx, dz);
                    if (dist > 0.65f) {
                        float spd = (npc.wanderRadius > 0.5f) ? 1.25f : 1.55f;
                        Vector2 stepPos{
                            npc.pos.x + (dx / dist) * spd * dt,
                            npc.pos.y + (dz / dist) * spd * dt
                        };
                        if (!city.IsPointOnRoadAsphalt(stepPos, 0.35f)) {
                            npc.pos = stepPos;
                            npc.heading = std::atan2(dx, dz);
                            npc.moveSpeed = spd;
                            npc.walkCycle += spd * dt * 2.10f;
                        } else {
                            npc.moveSpeed *= std::max(0.0f, 1.0f - 8.0f * dt);
                        }
                    } else {
                        npc.moveSpeed *= std::max(0.0f, 1.0f - 8.0f * dt);
                    }
                } else if (npc.walkRoadIdx >= 0 && npc.walkRoadIdx < static_cast<int>(roads.size())) {
                    const auto& r = roads[npc.walkRoadIdx];
                    if (r.points.size() >= 2) {
                        int ptIdx = std::clamp(npc.walkPtIdx, 0, static_cast<int>(r.points.size()) - 1);
                        int prevIdx = std::clamp(ptIdx - npc.walkDir, 0, static_cast<int>(r.points.size()) - 1);
                        Vector2 wp = r.points[ptIdx];
                        // Compute road forward normal in point order (never flip sides on turnaround!)
                        int segA = std::min(prevIdx, ptIdx);
                        int segB = std::min(segA + 1, static_cast<int>(r.points.size()) - 1);
                        float sdx = r.points[segB].x - r.points[segA].x;
                        float sdz = r.points[segB].y - r.points[segA].y;
                        float slen = std::hypot(sdx, sdz);
                        if (slen > 0.1f) {
                            float nx = -sdz / slen;
                            float nz = sdx / slen;
                            float side = (npc.walkSide >= 0.0f) ? 1.0f : -1.0f;
                            wp.x += nx * side * (r.width * 0.5f + 1.45f);
                            wp.y += nz * side * (r.width * 0.5f + 1.45f);
                        }
                        float dx = wp.x - npc.pos.x;
                        float dz = wp.y - npc.pos.y;
                        float dist = std::hypot(dx, dz);
                        if (dist < 2.2f) {
                            npc.walkPtIdx += npc.walkDir;
                            if (npc.walkPtIdx >= static_cast<int>(r.points.size())) {
                                npc.walkDir = -1;
                                npc.walkPtIdx = std::max(0, static_cast<int>(r.points.size()) - 2);
                            } else if (npc.walkPtIdx < 0) {
                                npc.walkDir = 1;
                                npc.walkPtIdx = std::min(1, static_cast<int>(r.points.size()) - 1);
                            }
                        } else {
                            float spd = world.monsoonRain ? 2.35f : 1.65f; // Hurry home in Monsoon rain!
                            Vector2 stepPos{
                                npc.pos.x + (dx / dist) * spd * dt,
                                npc.pos.y + (dz / dist) * spd * dt
                            };
                            Vector2 lookAhead{
                                npc.pos.x + (dx / dist) * 1.15f,
                                npc.pos.y + (dz / dist) * 1.15f
                            };
                            if (city.IsPointOnRoadAsphalt(stepPos, 0.35f) ||
                                city.IsPointOnRoadAsphalt(lookAhead, 0.35f)) {
                                // Stop before stepping onto a crossing street/intersection and reverse along the same sidewalk!
                                npc.walkDir = -npc.walkDir;
                                npc.walkPtIdx = std::clamp(npc.walkPtIdx + npc.walkDir,
                                                           0, static_cast<int>(r.points.size()) - 1);
                                npc.moveSpeed = 0.0f;
                            } else {
                                npc.pos = stepPos;
                                npc.heading = std::atan2(dx, dz);
                                npc.moveSpeed = spd;
                                npc.walkCycle += spd * dt * 2.15f;
                            }
                        }
                    }
                } else {
                    npc.moveSpeed *= std::max(0.0f, 1.0f - 8.0f * dt);
                }
            }
        } else if (npc.role == NPCRole::PoliceOfficer) {
            // Nepal Police / APF sentry duty: pursue & strike Bikram when Wanted >= 2★, else guard post!
            float dxP = p.pos.x - npc.pos.x;
            float dzP = p.pos.y - npc.pos.y;
            float distP = std::hypot(dxP, dzP);
            if (canAct && p.wantedStars >= 2 && distP < 36.0f) {
                if (distP > 1.65f) {
                    float spd = 4.6f;
                    npc.pos.x += (dxP / distP) * spd * dt;
                    npc.pos.y += (dzP / distP) * spd * dt;
                    npc.heading = std::atan2(dxP, dzP);
                    npc.moveSpeed = spd;
                    npc.walkCycle += spd * dt * 2.15f;
                } else {
                    npc.moveSpeed *= std::max(0.0f, 1.0f - 10.0f * dt);
                    if (p.vehicleIdx < 0 && npc.attackCooldown <= 0.0f) {
                        p.health = std::max(0.0f, p.health - 11.0f);
                        p.hurtFlash = 0.28f;
                        npc.attackCooldown = 0.95f;
                        audio.PlaySlash();
                    }
                }
            } else {
                npc.moveSpeed *= std::max(0.0f, 1.0f - 12.0f * dt);
                if (distP < 12.0f && distP > 0.5f) {
                    float targetH = std::atan2(dxP, dzP);
                    float diff = targetH - npc.heading;
                    while (diff > PI) diff -= 2.0f * PI;
                    while (diff < -PI) diff += 2.0f * PI;
                    npc.heading += diff * std::min(1.0f, 3.0f * dt);
                }
            }
        } else {
            npc.moveSpeed *= std::max(0.0f, 1.0f - 10.0f * dt);
        }

        // Exact Vehicle-OBB vs Pedestrian Road Accident Detection (Blood Spray + Persistent Blood Pool + Downed Pose!)
        if (!world.intro.active && npc.hitFlash <= 0.05f && npc.role != NPCRole::Ally) {
            for (int vi = 0; vi < static_cast<int>(world.vehicles.size()); ++vi) {
                const Vehicle& v = world.vehicles[vi];
                if (v.smashed) continue;
                float vehSpeed = std::hypot(v.speed, v.lateralVel);
                if (vehSpeed < 3.6f) continue;

                // Broadphase reject
                float dx = npc.pos.x - v.pos.x;
                float dz = npc.pos.y - v.pos.y;
                float broadR = v.length * 0.58f + 1.0f;
                if (dx * dx + dz * dz > broadR * broadR) continue;

                // Transform NPC into vehicle's exact oriented bounding box frame
                float fx = std::sin(v.heading);
                float fz = std::cos(v.heading);
                float rx = std::cos(v.heading);
                float rz = -std::sin(v.heading);
                float localFwd = dx * fx + dz * fz;
                float localRight = dx * rx + dz * rz;

                if (std::abs(localRight) < v.width * 0.54f + 0.34f &&
                    std::abs(localFwd) < v.length * 0.50f + 0.34f) {
                    Vector2 vehVel{fx * v.speed + rx * v.lateralVel,
                                   fz * v.speed + rz * v.lateralVel};
                    float fwdSign = (v.speed >= 0.0f ? 1.0f : -1.0f);
                    float sideSign = (localRight >= 0.0f) ? 1.0f : -1.0f;
                    float launchSpd = std::clamp(vehSpeed * 0.85f, 5.5f, 16.0f);

                    // Contact blood spray at bumper impact + knock pedestrian clear of chassis to fender side
                    Vector2 impactPos = npc.pos;
                    float gyImpact = city.GetTerrainHeight(impactPos.x, impactPos.y);
                    bool severe = (vehSpeed >= 8.8f);
                    world.SpawnBloodBurst(impactPos, gyImpact, vehVel, severe ? 28 : 16, severe ? 0.65f : 0.48f);

                    npc.pos.x += fx * fwdSign * 1.15f + rx * sideSign * (v.width * 0.58f + 0.55f);
                    npc.pos.y += fz * fwdSign * 1.15f + rz * sideSign * (v.width * 0.58f + 0.55f);
                    npc.vel = {
                        fx * fwdSign * launchSpd * 0.52f + rx * sideSign * 5.2f,
                        fz * fwdSign * launchSpd * 0.52f + rz * sideSign * 5.2f
                    };
                    npc.heading = std::atan2(npc.vel.x, npc.vel.y);

                    float gyLand = city.GetTerrainHeight(npc.pos.x, npc.pos.y);
                    world.SpawnBloodBurst(npc.pos, gyLand, npc.vel, severe ? 18 : 10, severe ? 1.25f : 0.78f);

                    npc.health = severe ? 0.0f : std::max(0.0f, npc.health - 32.0f);
                    npc.downedTimer = (npc.health <= 0.0f) ? 26.0f : 7.5f;
                    npc.hitFlash = 0.55f;
                    npc.panicTimer = 6.0f;

                    bool byPlayer = (p.vehicleIdx == vi);
                    if (byPlayer) {
                        audio.PlayCrash();
                        world.cameraShake = std::max(world.cameraShake, severe ? 0.72f : 0.38f);
                        if (world.yango.active) {
                            world.yango.damagedThisRide = true;
                        }
                        if (npc.role == NPCRole::LoanSharkGoon) {
                            if (npc.health <= 0.0f) {
                                p.moneyNPR += 450;
                            }
                        } else {
                            // Immediate Nepal Police Wanted escalation for road accident / hit-and-run!
                            p.wantedStars = std::max(p.wantedStars, severe ? 2 : 1);
                            p.wantedHeat = severe ? 24.0f : 17.0f;
                        }
                    } else if (std::hypot(npc.pos.x - p.pos.x, npc.pos.y - p.pos.y) < 32.0f) {
                        audio.PlayCrash();
                    }
                    break;
                }
            }
        }

        city.ResolveCircleCollision(npc.pos, 0.5f);
    }

    // GTA-Style WASTED trigger (handled with slow-mo dramatic overlay & Civil Hospital respawn in main.cpp)
    if (p.health <= 0.0f && world.screen == GameScreen::Playing) {
        p.health = 0.0f;
        p.arrestTimer = 0.0f;
        world.screen = GameScreen::Wasted;
        world.outcomeTimer = 3.2f;
        audio.PlayWastedBusted(false);
    }

    // GTA-Style BUSTED arrest check: pinned at low speed by Nepal Police while wanted!
    if (p.wantedStars > 0 && world.screen == GameScreen::Playing && canAct) {
        float playerSpd = (p.vehicleIdx >= 0) ? std::abs(world.vehicles[p.vehicleIdx].speed) : p.moveSpeed;
        bool copPinning = false;
        if (playerSpd < 2.6f) {
            for (const auto& v : world.vehicles) {
                if (!v.isPolice || v.smashed) continue;
                if (std::hypot(v.pos.x - p.pos.x, v.pos.y - p.pos.y) < 7.2f) {
                    copPinning = true;
                    break;
                }
            }
            if (!copPinning) {
                for (const auto& npc : world.npcs) {
                    if (!npc.alive || !npc.active || npc.downedTimer > 0.0f || npc.role != NPCRole::PoliceOfficer) continue;
                    if (std::hypot(npc.pos.x - p.pos.x, npc.pos.y - p.pos.y) < 5.2f) {
                        copPinning = true;
                        break;
                    }
                }
            }
        }
        if (copPinning) {
            p.arrestTimer += dt;
            if (p.arrestTimer >= 2.2f) {
                p.arrestTimer = 0.0f;
                world.screen = GameScreen::Busted;
                world.outcomeTimer = 3.2f;
                audio.PlayWastedBusted(true);
            }
        } else {
            p.arrestTimer = std::max(0.0f, p.arrestTimer - dt * 1.4f);
        }
    } else {
        p.arrestTimer = 0.0f;
    }

    // Wanted star decay when far from police vehicles
    if (p.wantedStars > 0 && world.screen == GameScreen::Playing) {
        bool policeNear = false;
        for (const auto& v : world.vehicles) {
            if (!v.isPolice) continue;
            if (std::hypot(v.pos.x - p.pos.x, v.pos.y - p.pos.y) < 55.0f) {
                policeNear = true;
                break;
            }
        }
        if (policeNear) {
            p.wantedHeat = std::min(25.0f, p.wantedHeat + dt * 1.4f);
        } else {
            p.wantedHeat -= dt * 2.3f;
            if (p.wantedHeat <= 0.0f) {
                p.wantedStars = std::max(0, p.wantedStars - 1);
                p.wantedHeat = (p.wantedStars > 0) ? 14.0f : 0.0f;
            }
        }
    }
}

void UpdateParticles(WorldState& world, const CityMap& city, float dt) {
    for (auto& pt : world.particles) {
        pt.life -= dt;
        pt.pos.x += pt.vel.x * dt;
        pt.pos.y += pt.vel.y * dt;
        pt.pos.z += pt.vel.z * dt;
        pt.vel.x *= std::max(0.0f, 1.0f - 2.4f * dt);
        pt.vel.z *= std::max(0.0f, 1.0f - 2.4f * dt);
        pt.vel.y -= 5.6f * dt;
        float floorY = city.GetTerrainHeight(pt.pos.x, pt.pos.z) + 0.24f;
        if (pt.pos.y < floorY) {
            pt.pos.y = floorY;
            pt.vel.y *= -0.22f;
            pt.vel.x *= 0.45f;
            pt.vel.z *= 0.45f;
        }
    }
    world.particles.erase(
        std::remove_if(world.particles.begin(), world.particles.end(),
                       [](const Particle& pt) { return pt.life <= 0.0f; }),
        world.particles.end());

    // Smoothly spread persistent road-accident blood pools across the asphalt
    for (auto& bd : world.bloodDecals) {
        bd.radius += (bd.targetRadius - bd.radius) * std::min(1.0f, 4.2f * dt);
    }
}

void DrawCharacter3D(const CityMap& city, const GameAssets& assets,
                     const WorldRenderer& renderer, CharacterModelId modelId,
                     Vector2 pos, float heading,
                     float walkCycle, float moveSpeed,
                     float punchAnim, float hitFlash, bool isPlayer,
                     bool shadowOnly, bool updateAnim, bool downed,
                     PlayerWeapon equippedWeapon, bool onFlyover) {
    float gy = city.GetSurfaceHeight(pos.x, pos.y, onFlyover);

    // Fast 32-tri shadow proxy in Pass 1 (casts identical crisp human shadow at 1% vertex cost!)
    if (shadowOnly) {
        rlPushMatrix();
        rlTranslatef(pos.x, gy + (downed ? 0.30f : 0.12f), pos.y);
        rlRotatef(heading * RAD2DEG, 0.0f, 1.0f, 0.0f);
        if (downed) rlRotatef(-88.0f, 1.0f, 0.0f, 0.0f);
        DrawCylinder({0.0f, 0.0f, 0.0f}, 0.24f, 0.20f, 1.48f, 8, WHITE);
        DrawSphere({0.0f, 1.62f, 0.0f}, 0.17f, WHITE);
        rlPopMatrix();
        return;
    }

    auto drawEquippedWeapon = [&]() {
        if (!isPlayer || downed || equippedWeapon == PlayerWeapon::Fists) return;
        float swingFrac = (punchAnim > 0.01f) ? std::sin(std::clamp(punchAnim / 0.24f, 0.0f, 1.0f) * PI) : 0.0f;
        float bob = std::sin(walkCycle * 1.1f) * std::min(moveSpeed * 0.008f, 0.04f);

        rlPushMatrix();
        rlTranslatef(pos.x, gy + 0.25f, pos.y);
        rlRotatef(heading * RAD2DEG, 0.0f, 1.0f, 0.0f);
        // Anchor near Bikram's right hand
        rlTranslatef(0.30f, 0.94f + bob, 0.22f + swingFrac * 0.26f);
        rlRotatef(-28.0f - swingFrac * 68.0f, 1.0f, 0.0f, 0.0f);
        rlRotatef(12.0f - swingFrac * 24.0f, 0.0f, 0.0f, 1.0f);

        if (equippedWeapon == PlayerWeapon::BambooLathi) {
            renderer.SetMaterialProps(0.58f, 0.12f, 0, false);
            const Color bambooGold{198, 156, 78, 255};
            const Color bambooNode{142, 102, 46, 255};
            const Color gripTape{28, 30, 34, 255};
            renderer.DrawLitCylinder({0.0f, 0.36f, 0.0f}, 0.026f, 1.18f, bambooGold);
            renderer.DrawLitCylinder({0.0f, -0.06f, 0.0f}, 0.030f, 0.24f, gripTape);
            renderer.DrawLitCylinder({0.0f, 0.26f, 0.0f}, 0.029f, 0.03f, bambooNode);
            renderer.DrawLitCylinder({0.0f, 0.56f, 0.0f}, 0.029f, 0.03f, bambooNode);
            renderer.DrawLitCylinder({0.0f, 0.84f, 0.0f}, 0.028f, 0.03f, bambooNode);
        } else if (equippedWeapon == PlayerWeapon::Khukuri) {
            const Color rosewood{68, 34, 20, 255};
            const Color brass{226, 184, 62, 255};
            const Color steel{216, 224, 232, 255};
            renderer.SetMaterialProps(0.60f, 0.20f, 0, false);
            renderer.DrawLitCylinder({0.0f, 0.02f, 0.0f}, 0.026f, 0.16f, rosewood);
            renderer.DrawLitCylinder({0.0f, 0.11f, 0.0f}, 0.030f, 0.032f, brass);
            // Iconic forward-angled curved Nepali Khukuri blade
            renderer.SetMaterialProps(0.22f, 0.82f, 0, false);
            rlPushMatrix();
            rlTranslatef(0.0f, 0.23f, 0.02f);
            rlRotatef(14.0f, 1.0f, 0.0f, 0.0f);
            renderer.DrawLitBox({0.0f, 0.0f, 0.0f}, {0.014f, 0.22f, 0.058f}, steel);
            rlPopMatrix();
            rlPushMatrix();
            rlTranslatef(0.0f, 0.41f, 0.09f);
            rlRotatef(34.0f, 1.0f, 0.0f, 0.0f);
            renderer.DrawLitBox({0.0f, 0.0f, 0.0f}, {0.012f, 0.24f, 0.072f}, steel);
            rlPopMatrix();
        }
        rlPopMatrix();
    };

    CharacterRig* rig = assets.GetCharacterRig(modelId);

    if (rig && rig->loaded) {
        if (updateAnim && rig->anims && rig->animCount > 0) {
            int clip = rig->animIdle;
            int frame = 0;
            if (downed) {
                clip = rig->animIdle;
                frame = 0;
            } else if (punchAnim > 0.01f) {
                clip = rig->animPunch;
                int fc = std::max(1, rig->anims[clip].frameCount);
                float frac = 1.0f - std::clamp(punchAnim / 0.24f, 0.0f, 1.0f);
                frame = std::clamp(static_cast<int>(frac * static_cast<float>(fc - 1)), 0, fc - 1);
            } else if (moveSpeed > 5.8f) {
                clip = rig->animRun;
                int fc = std::max(1, rig->anims[clip].frameCount);
                frame = static_cast<int>(std::fmod(std::abs(walkCycle) * 4.2f, static_cast<float>(fc))) % fc;
            } else if (moveSpeed > 0.35f) {
                clip = rig->animWalk;
                int fc = std::max(1, rig->anims[clip].frameCount);
                frame = static_cast<int>(std::fmod(std::abs(walkCycle) * 3.8f, static_cast<float>(fc))) % fc;
            } else {
                clip = rig->animIdle;
                int fc = std::max(1, rig->anims[clip].frameCount);
                double phase = GetTime() * 24.0 + static_cast<double>(pos.x) * 0.7 + static_cast<double>(pos.y) * 0.5;
                frame = static_cast<int>(std::fmod(std::abs(phase), static_cast<double>(fc))) % fc;
            }
            if (!isPlayer) {
                // Quantize distant/crowd NPC frames to even frames (~15 Hz pose updates -> halves VBO re-uploads)
                frame &= ~1;
            }
            SkinCharacterRig(*rig, clip, frame);
        }

        renderer.SetMaterialProps(0.68f, 0.16f, 0, false);
        if (!downed) {
            DrawCylinder({pos.x, gy + 0.24f, pos.y}, 0.42f, 0.42f, 0.015f, 12, Color{10, 12, 16, 110});
        }

        Color tint = (hitFlash > 0.0f) ? Color{255, 118, 108, 255} : WHITE;
        if (downed) {
            rlPushMatrix();
            rlTranslatef(pos.x, gy + 0.38f, pos.y);
            rlRotatef(heading * RAD2DEG + rig->yawOffsetDeg, 0.0f, 1.0f, 0.0f);
            rlRotatef(-88.0f, 1.0f, 0.0f, 0.0f);
            DrawModelEx(rig->model, {0.0f, -0.72f, 0.0f}, {0.0f, 1.0f, 0.0f}, 0.0f,
                        {rig->scale, rig->scale, rig->scale}, tint);
            rlPopMatrix();
        } else {
            DrawModelEx(rig->model,
                        {pos.x, gy + 0.25f + rig->yOffset, pos.y},
                        {0.0f, 1.0f, 0.0f},
                        heading * RAD2DEG + rig->yawOffsetDeg,
                        {rig->scale, rig->scale, rig->scale},
                        tint);
            drawEquippedWeapon();
        }
        return;
    }

    // Minimal fallback only if .glb asset was missing
    renderer.SetMaterialProps(0.72f, 0.18f, 0, false);
    rlPushMatrix();
    rlTranslatef(pos.x, gy + (downed ? 0.36f : 0.22f), pos.y);
    rlRotatef(heading * RAD2DEG, 0.0f, 1.0f, 0.0f);
    if (downed) rlRotatef(-88.0f, 1.0f, 0.0f, 0.0f);
    renderer.DrawLitCylinder({0.0f, 0.85f, 0.0f}, 0.28f, 1.5f, (hitFlash > 0.0f) ? RED : Color{72, 92, 118, 255});
    renderer.DrawLitSphere({0.0f, 1.72f, 0.0f}, 0.18f, Color{212, 162, 124, 255});
    rlPopMatrix();
    drawEquippedWeapon();
}

void DrawNPCs3D(const WorldState& world, const CityMap& city, const GameAssets& assets,
                const WorldRenderer& renderer, bool shadowOnly) {
    const float maxR = shadowOnly ? 55.0f : 135.0f;
    const float maxRSq = maxR * maxR;
    const Vector2 focus = world.player.pos;

    auto pickRigId = [](const NPC& npc, size_t i) -> CharacterModelId {
        if (npc.role == NPCRole::LoanSharkGoon || npc.role == NPCRole::PoliceOfficer) {
            return CharacterModelId::Goon;
        }
        if (npc.role == NPCRole::Ally || npc.role == NPCRole::BarManager) {
            return CharacterModelId::Maya;
        }
        if (npc.isYangoPassenger) {
            return (i % 2 == 0) ? CharacterModelId::Bikram : CharacterModelId::Woman;
        }
        static const CharacterModelId kCivPool[4] = {
            CharacterModelId::Woman,
            CharacterModelId::Bikram,
            CharacterModelId::Maya,
            CharacterModelId::Goon
        };
        return kCivPool[i % 4];
    };

    // Phase 1: Pre-skin each used character rig AT MOST ONCE before any DrawModelEx call.
    // Updating a shared VBO between DrawModelEx calls forces an implicit OpenGL pipeline stall on Mesa Intel!
    if (!shadowOnly) {
        constexpr int kRigCount = static_cast<int>(CharacterModelId::Count);
        int bestNpcForRig[kRigCount] = {-1, -1, -1, -1};
        float bestScoreForRig[kRigCount] = {1e18f, 1e18f, 1e18f, 1e18f};

        for (size_t i = 0; i < world.npcs.size(); ++i) {
            const auto& npc = world.npcs[i];
            if (!npc.alive || !npc.active || npc.downedTimer > 0.0f) continue;
            float dx = npc.pos.x - focus.x;
            float dz = npc.pos.y - focus.y;
            float dSq = dx * dx + dz * dz;
            if (dSq > maxRSq) continue;
            int rIdx = static_cast<int>(pickRigId(npc, i));
            // Prefer close moving NPCs so crowds animate naturally while sharing 1 zero-stall pose per rig
            float score = dSq * ((npc.moveSpeed > 0.35f) ? 0.35f : 1.0f);
            if (score < bestScoreForRig[rIdx]) {
                bestScoreForRig[rIdx] = score;
                bestNpcForRig[rIdx] = static_cast<int>(i);
            }
        }

        double now = GetTime();
        for (int rIdx = 0; rIdx < kRigCount; ++rIdx) {
            int npcIdx = bestNpcForRig[rIdx];
            if (npcIdx < 0) continue;
            CharacterRig* rig = assets.GetCharacterRig(static_cast<CharacterModelId>(rIdx));
            if (!rig || !rig->loaded || !rig->anims || rig->animCount <= 0) continue;
            const auto& npc = world.npcs[npcIdx];
            int clip = rig->animIdle;
            int frame = 0;
            if (npc.moveSpeed > 5.8f) {
                clip = rig->animRun;
                int fc = std::max(1, rig->anims[clip].frameCount);
                frame = static_cast<int>(std::fmod(std::abs(npc.walkCycle) * 4.2f, static_cast<float>(fc))) % fc;
            } else if (npc.moveSpeed > 0.35f) {
                clip = rig->animWalk;
                int fc = std::max(1, rig->anims[clip].frameCount);
                frame = static_cast<int>(std::fmod(std::abs(npc.walkCycle) * 3.8f, static_cast<float>(fc))) % fc;
            } else {
                clip = rig->animIdle;
                int fc = std::max(1, rig->anims[clip].frameCount);
                double phase = now * 24.0 + static_cast<double>(rIdx) * 7.0;
                frame = static_cast<int>(std::fmod(std::abs(phase), static_cast<double>(fc))) % fc;
            }
            frame &= ~1; // Smooth ~15 Hz pose cadence -> halves VBO re-uploads
            SkinCharacterRig(*rig, clip, frame);
        }
    }

    // Phase 2: Stream all visible NPC draw calls cleanly with zero mid-frame VBO overwrites!
    const float camFx = world.cameraForwardXZ.x;
    const float camFz = world.cameraForwardXZ.y;
    const float camRx = -camFz;
    const float camRz = camFx;
    for (size_t i = 0; i < world.npcs.size(); ++i) {
        const auto& npc = world.npcs[i];
        if (!npc.alive || !npc.active) continue;
        float dx = npc.pos.x - focus.x;
        float dz = npc.pos.y - focus.y;
        float dSq = dx * dx + dz * dz;
        if (dSq > maxRSq) continue;
        if (!shadowOnly && dSq > 18.0f * 18.0f) {
            float ahead = dx * camFx + dz * camFz;
            if (ahead < -20.0f) continue;
            float lat = std::abs(dx * camRx + dz * camRz);
            if (lat > std::max(0.0f, ahead + 16.0f) * 1.15f + 12.0f) continue;
        }

        CharacterModelId rigId = pickRigId(npc, i);
        bool isDowned = (npc.downedTimer > 0.0f);
        DrawCharacter3D(city, assets, renderer, rigId, npc.pos, npc.heading,
                        npc.walkCycle, npc.moveSpeed, 0.0f, npc.hitFlash, false, shadowOnly, false, isDowned);

        if (!shadowOnly && !isDowned) {
            float gy = city.GetTerrainHeight(npc.pos.x, npc.pos.y);
            if (npc.isYangoPassenger) {
                // Bright pulsing Yango crimson-and-white pickup ring + beacon over waiting passenger!
                float bob = 0.14f * std::sin(static_cast<float>(GetTime()) * 5.0f);
                DrawCylinder({npc.pos.x, gy + 0.27f, npc.pos.y}, 1.35f, 1.35f, 0.04f, 20, Color{232, 32, 42, 110});
                DrawCylinderWires({npc.pos.x, gy + 0.30f, npc.pos.y}, 1.48f, 1.48f, 0.10f, 20, Color{255, 245, 245, 230});
                DrawSphere({npc.pos.x, gy + 2.48f + bob, npc.pos.y}, 0.22f, Color{236, 34, 44, 255});
            } else if (npc.role == NPCRole::LoanSharkGoon) {
                float hpFrac = std::clamp(npc.health / npc.maxHealth, 0.0f, 1.0f);
                DrawCube({npc.pos.x, gy + 2.24f, npc.pos.y}, 0.68f, 0.055f, 0.055f, Color{28, 12, 14, 220});
                DrawCube({npc.pos.x, gy + 2.24f, npc.pos.y}, 0.68f * hpFrac, 0.07f, 0.07f, Color{238, 56, 52, 255});
            } else if (npc.role == NPCRole::PoliceOfficer) {
                // Nepal Police / APF Sansad Bhawan Guard tactical vest, peaked uniform cap & slung INSAS rifle!
                rlPushMatrix();
                rlTranslatef(npc.pos.x, gy + 0.25f, npc.pos.y);
                rlRotatef(npc.heading * RAD2DEG, 0.0f, 1.0f, 0.0f);

                const Color navyVest{22, 42, 88, 255};
                const Color capDark{18, 32, 68, 255};
                const Color visorBlk{18, 20, 24, 255};
                const Color brassGold{228, 186, 62, 255};
                const Color crimsonTab{186, 26, 38, 255};
                const Color rifleSteel{34, 38, 44, 255};
                const Color rifleWood{92, 56, 32, 255};

                renderer.SetMaterialProps(0.62f, 0.22f, 0, false);
                // Form-fitting dark-navy tactical security vest, shoulder epaulettes & duty belt
                renderer.DrawLitBox({0.0f, 1.22f, 0.01f}, {0.31f, 0.42f, 0.21f}, navyVest);
                renderer.DrawLitBox({0.0f, 1.00f, 0.01f}, {0.33f, 0.06f, 0.23f}, visorBlk);
                renderer.DrawLitBox({0.0f, 1.00f, 0.125f},{0.07f, 0.055f,0.025f},brassGold);
                renderer.DrawLitBox({-0.16f, 1.43f, 0.0f}, {0.08f, 0.03f, 0.12f}, crimsonTab);
                renderer.DrawLitBox({ 0.16f, 1.43f, 0.0f}, {0.08f, 0.03f, 0.12f}, crimsonTab);

                // Peaked Nepal Police / APF cap with shiny visor & brass emblem
                renderer.DrawLitBox({0.0f, 1.77f, 0.0f},  {0.20f, 0.09f, 0.21f}, capDark);
                renderer.DrawLitBox({0.0f, 1.735f,0.11f}, {0.18f, 0.025f,0.10f}, visorBlk);
                renderer.DrawLitBox({0.0f, 1.78f, 0.11f}, {0.045f,0.045f,0.02f}, brassGold);

                // Slung service rifle held diagonally across chest / right hip
                rlPushMatrix();
                rlTranslatef(0.14f, 1.16f, 0.14f);
                rlRotatef(-26.0f, 0.0f, 0.0f, 1.0f);
                rlRotatef(8.0f, 1.0f, 0.0f, 0.0f);
                renderer.DrawLitBox({0.0f, -0.32f, 0.0f}, {0.042f,0.26f, 0.068f},rifleWood);   // Buttstock
                renderer.DrawLitBox({0.0f,  0.00f, 0.0f}, {0.042f,0.38f, 0.062f},rifleSteel);  // Receiver
                renderer.DrawLitBox({0.0f, -0.02f, 0.055f},{0.030f,0.16f,0.050f},visorBlk);    // Magazine
                renderer.DrawLitBox({0.0f,  0.39f, 0.0f}, {0.024f,0.44f, 0.024f},rifleSteel);  // Barrel
                rlPopMatrix();

                rlPopMatrix();
            } else if (npc.name == "TIA Ground Crew") {
                // High-visibility airside marshal safety vest + reflective stripe
                rlPushMatrix();
                rlTranslatef(npc.pos.x, gy + 0.25f, npc.pos.y);
                rlRotatef(npc.heading * RAD2DEG, 0.0f, 1.0f, 0.0f);
                renderer.SetMaterialProps(0.45f, 0.15f, 0, false);
                renderer.DrawLitBox({0.0f, 1.22f, 0.01f}, {0.32f, 0.42f, 0.22f}, npc.shirtColor);
                renderer.DrawLitBox({0.0f, 1.14f, 0.01f}, {0.34f, 0.07f, 0.24f}, Color{236, 240, 246, 255});
                rlPopMatrix();
            } else if (npc.role == NPCRole::BarManager) {
                DrawSphere({npc.pos.x, gy + 2.45f, npc.pos.y}, 0.18f, Color{60, 225, 255, 255});
            } else if (npc.role == NPCRole::Ally) {
                DrawSphere({npc.pos.x, gy + 2.45f, npc.pos.y}, 0.18f, Color{250, 206, 62, 255});
            }
        }
    }
}

void DrawBloodDecals3D(const WorldState& world, const CityMap& city) {
    if (world.bloodDecals.empty()) return;
    const Vector2 focus = world.player.pos;
    for (const auto& bd : world.bloodDecals) {
        float dx = bd.pos.x - focus.x;
        float dz = bd.pos.y - focus.y;
        if (dx * dx + dz * dz > 160.0f * 160.0f) continue;

        float gy = city.GetTerrainHeight(bd.pos.x, bd.pos.y);
        unsigned char aMain = static_cast<unsigned char>(std::clamp(bd.alpha * 238.0f, 0.0f, 245.0f));
        unsigned char aEdge = static_cast<unsigned char>(std::clamp(bd.alpha * 212.0f, 0.0f, 224.0f));
        Color darkBlood{64, 6, 10, aMain};
        Color midBlood{102, 10, 14, aEdge};

        // Multi-lobe organic dark-crimson blood puddle resting cleanly above road asphalt (gy + 0.258m)
        DrawCylinder({bd.pos.x, gy + 0.262f, bd.pos.y}, bd.radius, bd.radius, 0.018f, 16, darkBlood);
        for (int lobe = 0; lobe < 3; ++lobe) {
            float ang = bd.seed + static_cast<float>(lobe) * 2.15f;
            float dist = bd.radius * (0.44f + 0.14f * static_cast<float>(lobe));
            float lr = bd.radius * (0.56f - 0.08f * static_cast<float>(lobe));
            float lx = bd.pos.x + std::cos(ang) * dist;
            float lz = bd.pos.y + std::sin(ang) * dist;
            float lgy = city.GetTerrainHeight(lx, lz);
            DrawCylinder({lx, lgy + 0.258f, lz}, lr, lr, 0.015f, 12, midBlood);
        }
        // Small directional splatter droplets around main pool
        for (int sp = 0; sp < 4; ++sp) {
            float ang = bd.seed * 1.7f + static_cast<float>(sp) * 1.52f;
            float dist = bd.radius * (1.12f + 0.25f * static_cast<float>(sp % 2));
            float sx = bd.pos.x + std::cos(ang) * dist;
            float sz = bd.pos.y + std::sin(ang) * dist;
            float sgy = city.GetTerrainHeight(sx, sz);
            DrawCylinder({sx, sgy + 0.256f, sz}, bd.radius * 0.16f, bd.radius * 0.16f, 0.012f, 8, midBlood);
        }
    }
}

void DrawParticles3D(const WorldState& world) {
    for (const auto& pt : world.particles) {
        float frac = std::clamp(pt.life / std::max(0.01f, pt.maxLife), 0.0f, 1.0f);
        Color c = pt.color;
        c.a = static_cast<unsigned char>(c.a * frac);
        float sz = pt.size * (0.45f + 0.55f * frac);
        DrawSphere(pt.pos, sz * 0.55f, c);
    }
}
