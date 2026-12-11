#pragma once

#include "assets.hpp"
#include "audio.hpp"
#include "city_map.hpp"
#include "renderer.hpp"
#include "types.hpp"

void UpdatePlayerAndNPCs(WorldState& world, const CityMap& city, SoundEngine& audio, float dt);
void UpdateParticles(WorldState& world, const CityMap& city, float dt);
void DrawCharacter3D(const CityMap& city, const GameAssets& assets,
                     const WorldRenderer& renderer, CharacterModelId modelId,
                     Vector2 pos, float heading,
                     float walkCycle, float moveSpeed,
                     float punchAnim, float hitFlash, bool isPlayer,
                     bool shadowOnly = false, bool updateAnim = true,
                     bool downed = false,
                     PlayerWeapon equippedWeapon = PlayerWeapon::Fists,
                     bool onFlyover = false);
void DrawNPCs3D(const WorldState& world, const CityMap& city, const GameAssets& assets,
                const WorldRenderer& renderer, bool shadowOnly = false);
void DrawBloodDecals3D(const WorldState& world, const CityMap& city);
void DrawParticles3D(const WorldState& world);
