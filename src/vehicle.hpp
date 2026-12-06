#pragma once

#include "assets.hpp"
#include "audio.hpp"
#include "city_map.hpp"
#include "renderer.hpp"
#include "types.hpp"

Vehicle CreateVehicle(VehicleType type, Vector2 pos, float heading);
void SpawnInitialVehicles(WorldState& world, const CityMap& city);
void UpdateVehicles(WorldState& world, const CityMap& city, SoundEngine& audio, float dt, float timeSec);
void DrawVehicleShadow3D(const Vehicle& v, const CityMap& city, const GameAssets& assets);
void DrawVehicle3D(const Vehicle& v, const CityMap& city, const GameAssets& assets,
                   const WorldRenderer& renderer, bool loadShedding, float timeSec);
