#pragma once

#include "assets.hpp"
#include "audio.hpp"
#include "city_map.hpp"
#include "renderer.hpp"
#include "types.hpp"

void InitAct1Missions(WorldState& world, const CityMap& city);
void FinishIntroStartYango(WorldState& world, const CityMap& city, bool showDialog = true);
void JumpToMissionStage(WorldState& world, const CityMap& city, MissionStage targetStage);
void UpdateMissions(WorldState& world, const CityMap& city, SoundEngine& audio, float dt);
void DrawMissionMarkers3D(const WorldState& world, const CityMap& city,
                          const GameAssets& assets, const WorldRenderer& renderer, float timeSec);
