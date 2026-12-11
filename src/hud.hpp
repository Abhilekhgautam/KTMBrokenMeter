#pragma once

#include "audio.hpp"
#include "city_map.hpp"
#include "types.hpp"

enum class MenuAction {
    None = 0,
    StartNewStory,
    ContinueSave,
    StartFreeRoam,
    Resume,
    SaveNow,
    ReplayIntro,
    OpenSettings,
    CloseSettings,
    ReturnToMainMenu,
    Quit
};

void DrawHUD(const WorldState& world, const CityMap& city, const Camera3D& camera,
             float timeSec, bool showHelp, const SoundEngine& audio);

MenuAction UpdateAndDrawMenus(WorldState& world, SoundEngine& audio, float timeSec);
