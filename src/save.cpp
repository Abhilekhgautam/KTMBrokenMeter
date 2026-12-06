#include "save.hpp"
#include "mission.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>

namespace {

constexpr const char* kSaveFilePath = "ktm_save.dat";

std::string SerializeWorld(const WorldState& world) {
    std::ostringstream oss;
    oss << "v=1\n";
    oss << "stage=" << static_cast<int>(world.mission.stage) << "\n";
    oss << "money=" << world.player.moneyNPR << "\n";
    oss << "debt=" << world.player.debtNPR << "\n";
    oss << "days=" << world.player.daysLeft << "\n";
    oss << "px=" << world.player.pos.x << "\n";
    oss << "pz=" << world.player.pos.y << "\n";
    oss << "hdg=" << world.player.heading << "\n";
    oss << "trips=" << world.yango.tripsCompleted << "\n";
    oss << "rating=" << world.yango.driverRating << "\n";
    oss << "khukuri=" << (world.player.hasKhukuri ? 1 : 0) << "\n";
    oss << "weapon=" << static_cast<int>(world.player.weapon) << "\n";
    oss << "tod=" << world.timeOfDay << "\n";
    oss << "qual=" << world.graphicsQuality << "\n";
    oss << "mvol=" << world.settings.masterVolume << "\n";
    oss << "musvol=" << world.settings.musicVolume << "\n";
    oss << "sfxvol=" << world.settings.sfxVolume << "\n";
    oss << "msens=" << world.settings.mouseSensitivity << "\n";
    oss << "radio=" << (world.settings.radioOn ? 1 : 0) << "\n";
    return oss.str();
}

std::string ReadRawSave() {
#ifdef __EMSCRIPTEN__
    char* jsStr = reinterpret_cast<char*>(EM_ASM_PTR({
        try {
            var s = window.localStorage.getItem('ktm_broken_meter_save');
            if (!s) return 0;
            var len = lengthBytesUTF8(s) + 1;
            var ptr = _malloc(len);
            stringToUTF8(s, ptr, len);
            return ptr;
        } catch (e) {
            return 0;
        }
    }));
    if (!jsStr) return {};
    std::string out(jsStr);
    std::free(jsStr);
    return out;
#else
    std::ifstream ifs(kSaveFilePath);
    if (!ifs.is_open()) return {};
    std::ostringstream oss;
    oss << ifs.rdbuf();
    return oss.str();
#endif
}

bool WriteRawSave(const std::string& payload) {
#ifdef __EMSCRIPTEN__
    int ok = EM_ASM_INT({
        try {
            window.localStorage.setItem('ktm_broken_meter_save', UTF8ToString($0));
            return 1;
        } catch (e) {
            return 0;
        }
    }, payload.c_str());
    return ok != 0;
#else
    std::ofstream ofs(kSaveFilePath, std::ios::trunc);
    if (!ofs.is_open()) return false;
    ofs << payload;
    return ofs.good();
#endif
}

struct ParsedSave {
    bool valid = false;
    int stage = 2;
    int money = 1800;
    int debt = 250000;
    int days = 30;
    float px = 2264.0f;
    float pz = -920.0f;
    float hdg = -1.57f;
    int trips = 0;
    float rating = 4.90f;
    bool hasKhukuri = false;
    int weapon = 0;
    float tod = 16.85f;
    int qual = 2;
    float mvol = 0.85f;
    float musvol = 0.55f;
    float sfxvol = 0.90f;
    float msens = 1.0f;
    bool radio = true;
};

ParsedSave ParseRaw(const std::string& raw) {
    ParsedSave ps;
    if (raw.empty()) return ps;
    std::istringstream iss(raw);
    std::string line;
    while (std::getline(iss, line)) {
        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        try {
            if (k == "v") ps.valid = true;
            else if (k == "stage") ps.stage = std::stoi(v);
            else if (k == "money") ps.money = std::stoi(v);
            else if (k == "debt") ps.debt = std::stoi(v);
            else if (k == "days") ps.days = std::stoi(v);
            else if (k == "px") ps.px = std::stof(v);
            else if (k == "pz") ps.pz = std::stof(v);
            else if (k == "hdg") ps.hdg = std::stof(v);
            else if (k == "trips") ps.trips = std::stoi(v);
            else if (k == "rating") ps.rating = std::stof(v);
            else if (k == "khukuri") ps.hasKhukuri = (std::stoi(v) != 0);
            else if (k == "weapon") ps.weapon = std::stoi(v);
            else if (k == "tod") ps.tod = std::stof(v);
            else if (k == "qual") ps.qual = std::clamp(std::stoi(v), 0, 2);
            else if (k == "mvol") ps.mvol = std::clamp(std::stof(v), 0.0f, 1.0f);
            else if (k == "musvol") ps.musvol = std::clamp(std::stof(v), 0.0f, 1.0f);
            else if (k == "sfxvol") ps.sfxvol = std::clamp(std::stof(v), 0.0f, 1.0f);
            else if (k == "msens") ps.msens = std::clamp(std::stof(v), 0.35f, 2.5f);
            else if (k == "radio") ps.radio = (std::stoi(v) != 0);
        } catch (...) {
        }
    }
    return ps;
}

} // namespace

bool HasSavedGame() {
    return ParseRaw(ReadRawSave()).valid;
}

bool SaveGameState(const WorldState& world) {
    bool ok = WriteRawSave(SerializeWorld(world));
    if (ok) {
        std::cout << "[Save] Saved progress (stage=" << static_cast<int>(world.mission.stage)
                  << ", cash=Rs." << world.player.moneyNPR << ")\n";
    }
    return ok;
}

void LoadSettingsOnly(WorldState& world) {
    ParsedSave ps = ParseRaw(ReadRawSave());
    world.hasSaveFile = ps.valid;
    if (!ps.valid) return;
    world.settings.masterVolume = ps.mvol;
    world.settings.musicVolume = ps.musvol;
    world.settings.sfxVolume = ps.sfxvol;
    world.settings.mouseSensitivity = ps.msens;
    world.settings.radioOn = ps.radio;
}

bool LoadGameState(WorldState& world, const CityMap& city) {
    ParsedSave ps = ParseRaw(ReadRawSave());
    world.hasSaveFile = ps.valid;
    if (!ps.valid) return false;

    int clampedStage = std::clamp(ps.stage,
                                  static_cast<int>(MissionStage::M0_YangoFirstRide),
                                  static_cast<int>(MissionStage::FreeRoam));
    JumpToMissionStage(world, city, static_cast<MissionStage>(clampedStage));
    world.intro.active = false;
    world.mission.dialogQueue.clear();

    world.player.moneyNPR = std::max(0, ps.money);
    world.player.debtNPR = std::max(0, ps.debt);
    world.player.daysLeft = std::clamp(ps.days, 1, 30);
    world.player.hasKhukuri = ps.hasKhukuri;
    world.player.weapon = static_cast<PlayerWeapon>(std::clamp(ps.weapon, 0, ps.hasKhukuri ? 2 : 1));
    world.yango.tripsCompleted = std::max(0, ps.trips);
    world.yango.driverRating = std::clamp(ps.rating, 3.5f, 5.0f);
    world.timeOfDay = std::clamp(ps.tod, 0.0f, 23.99f);
    world.graphicsQuality = ps.qual;
    world.settings.masterVolume = ps.mvol;
    world.settings.musicVolume = ps.musvol;
    world.settings.sfxVolume = ps.sfxvol;
    world.settings.mouseSensitivity = ps.msens;
    world.settings.radioOn = ps.radio;

    Vector2 savedPos{ps.px, ps.pz};
    if (!world.vehicles.empty()) {
        Vehicle& cab = world.vehicles[0];
        cab.pos = city.FindNearestRoadPoint(savedPos, true);
        cab.heading = ps.hdg;
        cab.speed = 0.0f;
        cab.lateralVel = 0.0f;
        world.player.vehicleIdx = 0;
        world.player.pos = cab.pos;
        world.player.heading = cab.heading;
    } else {
        world.player.pos = city.FindNearestRoadPoint(savedPos, true);
        world.player.heading = ps.hdg;
    }
    world.cameraYaw = world.player.heading;
    world.cameraPitch = 0.16f;
    world.mission.bannerTitle = "GAME LOADED";
    world.mission.bannerSub = "Welcome back to Kathmandu Valley";
    world.mission.bannerTimer = 2.5f;
    return true;
}
