#pragma once

#include "assets.hpp"
#include "renderer.hpp"
#include "types.hpp"
#include <raylib.h>
#include <string>
#include <unordered_map>
#include <vector>

struct PrayerFlagLine {
    Vector3 a;
    Vector3 b;
};

struct OverheadWireSpan {
    Vector3 a;
    Vector3 b;
};

struct StreetLampProp {
    Vector2 pos{0, 0};
    float yawDeg = 0.0f; // Overhang arm points out over the road
};

struct BusStandProp {
    Vector2 pos{0, 0};
    float yawDeg = 0.0f;       // Shelter +Z opens out toward the road carriageway
    Vector2 roadDir{1, 0};     // Unit tangent along the road
    Vector2 roadFacing{0, 1};  // Unit normal pointing from footpath toward road center
    float roadHalfW = 5.0f;    // Half-width of adjacent carriageway (for painting BUS BAY)
    std::string name;
};

struct LandmarkCollider {
    Vector2 pos{0, 0};
    float radius = 14.0f;
};

struct TrafficSignalPole {
    Vector2 basePos{0, 0};
    Vector2 headPos{0, 0};
    Vector2 approachDir{1, 0}; // Travel direction of vehicles controlled by this pole
    int axisGroup = 0;         // 0 = primary highway phase, 1 = cross-street phase
};

struct TrafficSignalJunction {
    Vector2 center{0, 0};
    float phaseOffset = 0.0f;
    Vector2 primaryAxis{1, 0};
    std::vector<TrafficSignalPole> poles;
};

struct CityChunk {
    Vector2 center{0, 0};
    Model roadModel{};
    Model sidewalkModel{};
    Model wallModel{};
    Model shopModel{};
    Model roofModel{};
    Model billboardModel{};
    Model bridgeModel{};
    Model waterModel{};
    bool hasRoad = false;
    bool hasSidewalk = false;
    bool hasWall = false;
    bool hasShop = false;
    bool hasRoof = false;
    bool hasBillboard = false;
    bool hasBridge = false;
    bool hasWater = false;
};

class CityMap {
public:
    CityMap() = default;
    ~CityMap();

    // Loads baked OSM JSON, clears hero landmark sightlines, builds chunked meshes & binds shaders
    bool Load(const std::string& jsonPath, const WorldRenderer& renderer);
    void Unload();

    // Fast depth-only shadow pass for nearby buildings, bridges, landmarks, trees & lampposts
    void DrawShadowCasters(const Vector2& focusPos, const GameAssets& assets) const;

    // Full PBR-lit city render pass with frustum-culled chunks (roads + water + bridges + walls + shops + roofs + billboards)
    void Draw(const Vector2& focusPos, const Vector2& camFwdXZ, int cameraMode,
              bool loadShedding, float timeSec,
              const GameAssets& assets, const WorldRenderer& renderer,
              bool suppressAmbientPlane = false) const;

    // Smooth circle-vs-building-polygon, structural-wall, water-embankment, flyover & hero-landmark collision resolution
    bool ResolveCircleCollision(Vector2& pos, float radius, Vector2* outNormal = nullptr, bool onFlyover = false) const;

    // 3-point longitudinal vehicle hull collision (front bumper, center, rear bumper) with averaged push normal
    bool ResolveVehicleHullCollision(Vector2& pos, float heading, float length, float width,
                                     Vector2& outNormal, bool onFlyover = false) const;

    // Finds a safe dry drivable road point near desired position
    Vector2 FindNearestRoadPoint(const Vector2& target, bool preferWideRoad = true) const;

    // Fast spatial-grid test: returns true if pos lies on any road carriageway asphalt (within +margin meters)
    bool IsPointOnRoadAsphalt(const Vector2& pos, float margin = 0.0f) const;

    // Exact water & bridge-deck queries (prevents driving/walking into rivers or ponds except across bridges!)
    bool IsPointOnBridgeDeck(const Vector2& pos, float extraMargin = 0.0f) const;
    bool IsPointInWater(const Vector2& pos, float margin = 0.0f) const;

    // Multi-level Gwarko Chowk Flyover queries (supports driving BOTH OVER the flyover AND UNDER it on the crossroad!)
    float GetFlyoverDeckLift(float x, float z) const;
    float GetSurfaceHeight(float x, float z, bool onFlyover) const;
    void UpdateFlyoverLayer(const Vector2& pos, bool& onFlyover) const;
    bool HasGwarkoFlyover() const { return gwarkoFlyover_.enabled; }

    // Finds the closest verified pedestrian sidewalk/curb point off all road asphalt (and optional direction facing road)
    bool FindNearestSidewalkPoint(const Vector2& target, Vector2& outPos, Vector2* outRoadFacingDir = nullptr) const;

    // Traffic lights: 0 = Green, 1 = Amber, 2 = Red; IsRedLightAhead tells AI vehicles to brake at chowks
    int GetSignalState(int junctionIdx, int axisGroup, float timeSec) const;
    bool IsRedLightAhead(const Vector2& pos, float ux, float uz, float timeSec) const;
    const std::vector<TrafficSignalJunction>& GetTrafficSignals() const { return trafficSignals_; }

    Vector2 GetLandmarkPos(const std::string& id) const;
    bool HasLandmark(const std::string& id) const;
    std::string GetDistrictName(const Vector2& pos) const;

    // Real SRTM Kathmandu Valley elevation queries (meters) & surface normal for sloped highways & bridges!
    float GetBaseTerrainHeight(float x, float z) const;
    float GetBridgeLift(float x, float z) const;
    float GetTerrainHeight(float x, float z) const;
    Vector3 GetTerrainNormal(float x, float z) const;

    const std::vector<Building>& GetBuildings() const { return buildings_; }
    const std::vector<Road>& GetRoads() const { return roads_; }
    void QueryRoadsInRadius(const Vector2& center, float radius, std::vector<int>& outRoadIndices) const;
    const std::vector<Landmark>& GetLandmarks() const { return landmarks_; }
    const std::vector<StreetLampProp>& GetStreetLamps() const { return streetLamps_; }
    const std::vector<BusStandProp>& GetBusStands() const { return busStands_; }
    bool IsLoadedFromOSM() const { return loadedFromOSM_; }

    Vector2 minBounds{-6000.0f, -6000.0f};
    Vector2 maxBounds{3200.0f, 3900.0f};

private:
    void BuildProceduralKathmanduFallback();
    void ClearHeroLandmarkSightlines();
    void PopulateKathmanduAirportSurroundings();
    void BuildBusStands();
    void PopulateKathmanduUrbanInfill();
    void BuildDividedHighwayMedians();
    void BuildRiverBridges();
    void BuildWaterCollisionIndex();
    void BuildGwarkoFlyoverSpec();
    void BuildTrafficSignals();
    void BuildSpatialGrid();
    void BuildBatchedMeshes(const WorldRenderer& renderer);
    void BuildAtmosphereProps();

    struct MedianSeg {
        Vector2 a{0, 0};
        Vector2 b{0, 0};
        float halfW = 0.8f;
    };

    struct BridgeSpan {
        Vector2 center{0, 0};
        Vector2 dir{1, 0};
        float halfDeckLen = 20.0f;
        float rampLen = 20.0f;
        float halfWidth = 8.0f;
        float maxLift = 1.75f;
        bool openSide[2] = {true, true}; // -normal and +normal parapet guardrails
    };

    struct FlyoverSpec {
        bool enabled = false;
        Vector2 center{-360.2f, 2406.4f}; // Exact Gwarko Chowk intersection center
        Vector2 dir{-0.5965f, 0.8026f};   // Along Ring Road (NE Balkumari -> SW Satdobato)
        float halfDeckLen = 20.0f;        // 40m clear open bridge span over Mangalbazar-Imadol crossroad
        float rampLen = 58.0f;            // Dual 58m MSE-wall approach ramps on both sides (156m total)
        float halfWidth = 7.8f;           // 15.6m 4-lane elevated deck (leaves both service lanes open!)
        float maxLift = 6.2f;             // 6.2m elevation -> ~5.3m clear bus/truck headroom underneath
    };

    struct WaterTri2D {
        Vector2 a{0, 0};
        Vector2 b{0, 0};
        Vector2 c{0, 0};
        float minX = 0.0f, maxX = 0.0f, minZ = 0.0f, maxZ = 0.0f;
        bool isRiver = false;
    };

    struct WaterEdgeSeg {
        Vector2 a{0, 0};
        Vector2 b{0, 0};
        Vector2 outNorm{0, 1}; // Unit normal pointing FROM water TOWARD dry bank
        bool isRiver = false;
    };

    // Helper mapping local Gwarko flyover longitudinal coordinate `s` to smooth lateral curve offset
    static float GwarkoCurveLat(float s);
    Vector2 GwarkoPoint(float s, float lat) const;

    // Baked SRTM Kathmandu Valley terrain heightfield
    int elevRows_ = 0;
    int elevCols_ = 0;
    float elevMinX_ = -6200.0f;
    float elevMaxX_ = 3400.0f;
    float elevMinZ_ = -6200.0f;
    float elevMaxZ_ = 4100.0f;
    std::vector<float> elevHeights_;

    std::vector<Building> buildings_;
    std::vector<Road> roads_;
    std::vector<AreaPoly> parks_;
    std::vector<AreaPoly> waters_;
    std::vector<Landmark> landmarks_;
    std::vector<LandmarkCollider> landmarkColliders_;
    std::vector<StreetLampProp> streetLamps_;
    std::vector<BusStandProp> busStands_;
    std::vector<OverheadWireSpan> overheadWires_;
    std::vector<PrayerFlagLine> prayerFlags_;
    std::vector<Vector2> parkTrees_;
    std::vector<MedianSeg> medians_;         // Raised black/yellow kerbed hedge medians on divided highways
    std::vector<MedianSeg> structuralWalls_; // Bridge parapets, underpass retaining walls & compound walls
    std::vector<Vector2> medianTrees_;       // Small flowering trees planted along those medians
    std::vector<Vector2> biccCompound_;      // BICC / Sansad Bhawan walled compound (NE of Baneshwor Chowk)
    std::vector<Vector2> tiaCompound_;       // Tribhuvan Int'l Airport (TIA) perimeter security compound polygon
    std::vector<Vector2> singhaDurbarCompound_; // Full 38.6-ha Singha Durbar Secretariat walled estate (Ramshah Path to Anamnagar)
    std::vector<Vector2> narayanhitiCompound_; // Full 35.7-ha Narayanhiti Royal Palace Museum & Woodland walled estate
    std::vector<Vector2> zebraChowks_;       // Junction centres that get painted zebra crossings
    std::vector<TrafficSignalJunction> trafficSignals_; // Working 3-aspect cycling chowk traffic lights
    std::vector<BridgeSpan> bridgeSpans_;    // Elevated 3D river bridge decks & smooth approach ramps
    std::vector<Vector2> bridgePiers_;       // River pier locations for whitewater wake foam in water shader
    FlyoverSpec gwarkoFlyover_;              // Iconic 2-level Gwarko Chowk Ring Road Flyover!

    struct RoadSeg {
        Vector2 a{0, 0};
        Vector2 b{0, 0};
        float halfW = 3.0f;
        bool isWide = false;
    };

    static constexpr float kCellSize = 25.0f;
    static constexpr float kMinimapCellSize = 160.0f;
    static constexpr float kChunkSize = 300.0f;
    std::unordered_map<long long, std::vector<int>> grid_;
    std::unordered_map<long long, std::vector<int>> medianGrid_;
    std::unordered_map<long long, std::vector<int>> bridgeGrid_;
    std::vector<WaterTri2D> waterTris_;
    std::unordered_map<long long, std::vector<int>> waterTriGrid_;
    std::vector<WaterEdgeSeg> waterEdges_;
    std::unordered_map<long long, std::vector<int>> waterEdgeGrid_;
    std::vector<RoadSeg> roadSegs_;
    std::unordered_map<long long, std::vector<int>> roadGrid_;
    std::unordered_map<long long, std::vector<int>> minimapRoadGrid_;
    static long long CellKey(int cx, int cz);

    mutable Model groundModel_{};
    bool hasGround_ = false;
    mutable std::vector<CityChunk> chunks_;
    bool meshesReady_ = false;
    bool loadedFromOSM_ = false;
};
