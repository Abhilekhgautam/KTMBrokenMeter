#pragma once

#include <raylib.h>
#include <cmath>
#include <string>
#include <vector>

struct Building {
    std::vector<Vector2> footprint; // (x, z) CCW in meters
    float height = 10.0f;
    int style = 0; // 0: Newari brick, 1: Concrete, 2: Ochre, 3: Faded teal, 4: Temple
    Vector2 minBounds{0, 0};
    Vector2 maxBounds{0, 0};
    Vector2 center{0, 0};
};

struct Road {
    std::string kind; // main, secondary, residential, service, galli
    std::string name;
    float width = 5.0f;
    std::vector<Vector2> points; // (x, z) polyline
    int oneWayDir = 0; // 0 = two-way, +1 = traffic only along point order, -1 = only against (divided carriageways)
};

struct AreaPoly {
    std::string name;
    std::vector<Vector2> points;
};

struct Landmark {
    std::string id;
    std::string name;
    Vector2 pos{0, 0};
};

enum class VehicleType {
    MarutiTaxi = 0,  // Bikram's white-and-black Kathmandu Maruti 800 taxi
    Microbus,        // Ratna Park white/blue microbus
    WaterTanker,     // Kancha Bhai's water tanker
    PulsarBike,      // Fast Pulsar 220F bike for Asan gallis
    PoliceJeep,      // Authentic Nepal Police blue-and-white pickup patrol van
    ThugSUV,         // Black Scorpio-style rival SUV
    SajhaBus,        // Iconic Kathmandu green-and-white Sajha Yatayat electric city bus
    NepalYatayat,    // Iconic Kathmandu Nepal Yatayat (red/blue/white with roof rack)
    GoldenBus,       // Iconic Golden / Mahanagar Yatayat metallic gold city bus
    RiddhiSiddhiBus, // Iconic Riddhi Siddhi Yatayat crisp white city bus
    SafaTempo,       // Iconic Kathmandu 3-wheel electric white/blue/green Safa Tempo (Baneshwor-Pulchowk!)
    Scooter          // Iconic Kathmandu Honda Dio / NTorq commuter scooter with rider
};

struct Vehicle {
    VehicleType type = VehicleType::MarutiTaxi;
    Vector2 pos{0, 0};       // (x, z)
    float heading = 0.0f;    // radians
    float speed = 0.0f;      // m/s forward
    float steerAngle = 0.0f;
    float lateralVel = 0.0f; // drift slide
    float length = 3.8f;
    float width = 1.75f;
    float height = 1.55f;
    float maxSpeed = 24.0f;
    float accel = 14.0f;
    float turnRate = 2.6f;
    float health = 100.0f;
    float maxHealth = 100.0f;
    bool headlightsOn = true;
    bool isAI = false;
    bool isTraffic = false;       // Dynamically streamed Kathmandu ambient traffic
    bool isHostile = false;
    bool isPolice = false;
    bool isMissionTarget = false; // Highlighted rival tanker / microbus
    bool smashed = false;         // Destroyed microbus in Route War
    bool onFlyover = false;       // True while driving on the elevated Gwarko Chowk Flyover deck/ramps
    float smokeTimer = 0.0f;
    float stuckTimer = 0.0f;
    int aiRoadIndex = -1;
    int aiPointIndex = 0;
    int aiDir = 1;
    Color primaryColor = WHITE;
    Color secondaryColor = BLACK;
    std::string label;
};

enum class NPCRole {
    Civilian,
    LoanSharkGoon,
    BarManager,
    PoliceOfficer,
    Ally
};

struct NPC {
    NPCRole role = NPCRole::Civilian;
    Vector2 pos{0, 0};
    Vector2 vel{0, 0};
    float heading = 0.0f;
    float health = 60.0f;
    float maxHealth = 60.0f;
    float attackCooldown = 0.0f;
    float hitFlash = 0.0f;
    float walkCycle = 0.0f;
    float moveSpeed = 0.0f;
    int walkRoadIdx = -1;
    int walkPtIdx = 0;
    int walkDir = 1;
    float walkSide = 1.0f;         // Locked footpath side (+1 or -1) so peds never cross highways on turnaround
    float panicTimer = 0.0f;
    float downedTimer = 0.0f;      // >0 when struck/downed in a road accident
    bool isYangoPassenger = false; // Waiting/boarding Yango taxi customer
    bool isPinned = false;         // Permanently stationed crowd/staff NPC (never recycled away by streaming)
    Vector2 homePos{0, 0};         // Anchor position for pinned crowd wandering/standing
    float wanderRadius = 0.0f;     // Local stroll radius around homePos (0 = stand/chat in place)
    bool alive = true;
    bool active = true;
    Color shirtColor = GRAY;
    Color pantsColor = DARKGRAY;
    std::string name;
};

struct BandaBarricade {
    Vector2 pos{0, 0};
    float yawDeg = 0.0f;
};

struct Particle {
    Vector3 pos{0, 0, 0};
    Vector3 vel{0, 0, 0};
    float life = 0.0f;
    float maxLife = 1.0f;
    float size = 0.4f;
    Color color = WHITE;
};

struct BloodDecal {
    Vector2 pos{0, 0};
    float radius = 0.25f;
    float targetRadius = 1.0f;
    float alpha = 0.92f;
    float seed = 0.0f;
};

struct IntroCutsceneState {
    bool active = false;
    float timer = 0.0f;
    float duration = 28.0f;
    bool touchdownSmokeDone = false;
};

struct YangoRide {
    bool active = false;
    int state = 0; // 0 = heading to pickup, 1 = passenger onboard heading to dropoff
    std::string passengerName = "Ramesh Adhikari";
    std::string pickupLabel = "New Baneshwor (Akashe Pul)";
    std::string dropoffLabel = "Maitighar Mandala";
    Vector2 pickupPos{0, 0};
    Vector2 dropoffPos{0, 0};
    int estimatedFareNPR = 550;
    int tripsCompleted = 0;
    float driverRating = 4.90f;
    bool damagedThisRide = false;
    int passengerNpcIdx = -1;
};

enum class PlayerWeapon {
    Fists = 0,
    BambooLathi,
    Khukuri
};

enum class GameScreen {
    MainMenu = 0,
    Playing,
    Paused,
    Settings,
    Wasted,
    Busted
};

struct GameSettings {
    float masterVolume = 0.85f;
    float musicVolume = 0.55f;
    float sfxVolume = 0.90f;
    float mouseSensitivity = 1.0f;
    bool radioOn = true;
};

struct TouchControls {
    float fwd = 0.0f;
    float steer = 0.0f;
    bool handbrake = false;
    bool interactPressed = false;
    bool attackPressed = false;
    bool hornPressed = false;
    bool skipPressed = false;
    bool pausePressed = false;
    bool weaponSwitchPressed = false;
    bool active = false;
};

struct Player {
    Vector2 pos{0, 0};
    float heading = 0.0f;
    float health = 100.0f;
    float maxHealth = 100.0f;
    int moneyNPR = 1800;       // Broke returnee from Dubai
    int debtNPR = 250000;      // Meter-byaj family home debt
    int daysLeft = 30;
    int wantedStars = 0;       // 0..4
    float wantedHeat = 0.0f;   // decays when evading
    float arrestTimer = 0.0f;  // fills up when pinned by Nepal Police -> BUSTED!
    int vehicleIdx = -1;       // -1 = on foot
    PlayerWeapon weapon = PlayerWeapon::Fists;
    bool hasLathi = true;      // Baba's bamboo lathi kept in taxi trunk
    bool hasKhukuri = false;   // Unlocked after defending against Kancha Bhai's goons / Free Roam
    float punchTimer = 0.0f;
    float punchCooldown = 0.0f;
    float hurtFlash = 0.0f;
    float walkCycle = 0.0f;
    float moveSpeed = 0.0f;
    bool meterRunning = false;
    float meterDistanceM = 0.0f;
    int currentFareNPR = 0;
    bool onFlyover = false;
};

enum class MissionStage {
    // Act 1: Arrival at TIA & Yango Driving Shift
    IntroCutscene = 0,
    IntroDialog,
    M0_YangoFirstRide,
    M0_YangoSecondRide,
    M0_FightGoons,
    M1_GoToThamel,
    M1_EscapeToTeku,
    M2_HijackTanker,
    M2_DeliverTanker,
    M3_SmashMicrobuses,
    M3_EscapePoliceOnPulsar,
    // Act 2: Durbar Marg Money
    M4_MeetPratap,
    M4_StealTender,
    M5_VipEscort,
    M6_PatanCrate,
    M6_DeliverCrate,
    // Act 3: The Betrayal & The Banda
    M7_TheBanda,
    // Act 4: Settling the Debt
    M8_DeadSignal,
    M9_FinalFlight,
    // Post-Game Free Roam (Unlimited Yango Shifts)
    FreeRoam
};

struct DialogueLine {
    std::string speaker;
    std::string text;
    Color speakerColor = GOLD;
};

struct MissionSystem {
    MissionStage stage = MissionStage::IntroCutscene;
    int currentAct = 1;
    std::string title = "ACT 1: ARRIVAL AT TIA";
    std::string objective = "Watch Flight RA 230 land at Tribhuvan International Airport";
    Vector2 targetPos{0, 0};
    bool hasTarget = false;
    bool managerInCar = false;
    int tankerVehicleIdx = -1;
    int escortVehicleIdx = -1;
    int pratapVehicleIdx = -1;
    std::vector<int> microbusIndices;
    std::vector<int> targetVehicleIndices;
    int smashedMicrobuses = 0;
    int targetVehiclesDestroyed = 0;
    int taxiPassengerState = 0;
    Vector2 taxiPickupPos{0, 0};
    Vector2 taxiDropoffPos{0, 0};
    std::vector<DialogueLine> dialogQueue;
    float bannerTimer = 0.0f;
    std::string bannerTitle;
    std::string bannerSub;
};

struct WorldState {
    GameScreen screen = GameScreen::Playing;
    GameScreen settingsReturnScreen = GameScreen::MainMenu;
    float outcomeTimer = 0.0f; // Wasted / Busted slow-mo countdown
    int menuCursor = 0;
    bool hasSaveFile = false;
    GameSettings settings;
    TouchControls touch;

    bool loadShedding = false; // Authentic Kathmandu power cut mode!
    bool monsoonRain = false;  // Monsoon rain puddles, reflections & 3D rain streaks!
    float timeOfDay = 16.4f;   // 0..24h Kathmandu sky clock
    int graphicsQuality = 2;   // 0 = LOW (max FPS), 1 = MED, 2 = HIGH (PCF shadows + bloom)
    float hornAlertTimer = 0.0f;
    float cameraShake = 0.0f;  // Impact shake for vehicle crashes & accidents
    int cameraMode = 0;        // 0 = GTA Street 3rd-Person (Default), 1 = Far Chase, 2 = Overhead Tactical
    float cameraYaw = 0.0f;    // Camera orbit yaw (auto-follows car in 3rd-person, mouse/Q/E orbits)
    float cameraPitch = 0.24f; // Vertical camera angle in 3rd-person
    float cameraZoom = 1.0f;
    Vector2 cameraForwardXZ{0.0f, -1.0f}; // Flattened XZ forward vector for camera-relative walking
    std::string currentDistrict = "Tribhuvan Int'l Airport";
    int mapSourceOsm = 0;
    IntroCutsceneState intro;
    YangoRide yango;
    std::vector<Vehicle> vehicles;
    std::vector<NPC> npcs;
    std::vector<BandaBarricade> bandaBarricades;
    std::vector<Particle> particles;
    std::vector<BloodDecal> bloodDecals;
    Player player;
    MissionSystem mission;

    void SpawnParticle(Vector3 pos, Vector3 vel, float life, float size, Color col) {
        if (particles.size() >= 240) {
            particles.erase(particles.begin());
        }
        particles.push_back(Particle{pos, vel, life, life, size, col});
    }

    void SpawnBloodBurst(Vector2 pos, float gy, Vector2 impactVel, int count, float poolRadius) {
        for (int k = 0; k < count; ++k) {
            float ang = static_cast<float>(GetRandomValue(0, 628)) * 0.01f;
            float spread = static_cast<float>(GetRandomValue(12, 48)) * 0.1f;
            float vx = impactVel.x * 0.42f + std::cos(ang) * spread;
            float vz = impactVel.y * 0.42f + std::sin(ang) * spread;
            float vy = static_cast<float>(GetRandomValue(18, 58)) * 0.1f;
            Color bCol = (k % 3 == 0) ? Color{128, 12, 16, 245}
                       : (k % 3 == 1) ? Color{176, 18, 22, 245}
                                      : Color{92, 8, 12, 240};
            float sz = 0.16f + static_cast<float>(GetRandomValue(0, 16)) * 0.01f;
            float life = 0.48f + static_cast<float>(GetRandomValue(0, 42)) * 0.01f;
            SpawnParticle({pos.x, gy + 0.95f, pos.y}, {vx, vy, vz}, life, sz, bCol);
        }
        if (poolRadius > 0.1f) {
            if (bloodDecals.size() >= 48) {
                bloodDecals.erase(bloodDecals.begin());
            }
            BloodDecal bd;
            bd.pos = pos;
            bd.radius = std::min(0.28f, poolRadius * 0.35f);
            bd.targetRadius = poolRadius;
            bd.alpha = 0.92f;
            bd.seed = static_cast<float>(GetRandomValue(0, 628)) * 0.01f;
            bloodDecals.push_back(bd);
        }
    }
};
