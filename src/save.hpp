#pragma once

#include "city_map.hpp"
#include "types.hpp"

bool HasSavedGame();
bool SaveGameState(const WorldState& world);
bool LoadGameState(WorldState& world, const CityMap& city);
void LoadSettingsOnly(WorldState& world);
