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
    Model wallModel{};
    Model shopModel{};
    Model roofModel{};
    Model billboardModel{};
    bool hasRoad = false;
    bool hasWall = false;
    bool hasShop = false;
    bool hasRoof = false;
    bool hasBillboard = false;
};

class CityMap {
public:
    CityMap() = default;
    ~CityMap();

    // Loads baked OSM JSON, clears hero landmark sightlines, builds chunked meshes & binds shaders
    bool Load(const std::string& jsonPath, const WorldRenderer& renderer);
    void Unload();

    // Fast depth-only shadow pass for nearby buildings, landmarks, trees & lampposts
    void DrawShadowCasters(const Vector2& focusPos, const GameAssets& assets) const;

    // Full PBR-lit city render pass with frustum-culled chunks (roads + walls + shops + roofs + billboards)
    void Draw(const Vector2& focusPos, const Vector2& camFwdXZ, int cameraMode,
              bool loadShedding, float timeSec,
              const GameAssets& assets, const WorldRenderer& renderer,
              bool suppressAmbientPlane = false) const;

    // Smooth circle-vs-building-polygon, structural-wall & hero-landmark collision resolution
    bool ResolveCircleCollision(Vector2& pos, float radius, Vector2* outNormal = nullptr) const;

    // 3-point longitudinal vehicle hull collision (front bumper, center, rear bumper) with averaged push normal
    bool ResolveVehicleHullCollision(Vector2& pos, float heading, float length, float width,
                                     Vector2& outNormal) const;

    // Finds a safe drivable road point near desired position
    Vector2 FindNearestRoadPoint(const Vector2& target, bool preferWideRoad = true) const;

    // Fast spatial-grid test: returns true if pos lies on any road carriageway asphalt (within +margin meters)
    bool IsPointOnRoadAsphalt(const Vector2& pos, float margin = 0.0f) const;

    // Finds the closest verified pedestrian sidewalk/curb point off all road asphalt (and optional direction facing road)
    bool FindNearestSidewalkPoint(const Vector2& target, Vector2& outPos, Vector2* outRoadFacingDir = nullptr) const;

    // Traffic lights: 0 = Green, 1 = Amber, 2 = Red; IsRedLightAhead tells AI vehicles to brake at chowks
    int GetSignalState(int junctionIdx, int axisGroup, float timeSec) const;
    bool IsRedLightAhead(const Vector2& pos, float ux, float uz, float timeSec) const;
    const std::vector<TrafficSignalJunction>& GetTrafficSignals() const { return trafficSignals_; }

    Vector2 GetLandmarkPos(const std::string& id) const;
    bool HasLandmark(const std::string& id) const;
    std::string GetDistrictName(const Vector2& pos) const;

    // Real SRTM Kathmandu Valley elevation queries (meters) & surface normal for sloped highways!
    float GetTerrainHeight(float x, float z) const;
    Vector3 GetTerrainNormal(float x, float z) const;

    const std::vector<Building>& GetBuildings() const { return buildings_; }
    const std::vector<Road>& GetRoads() const { return roads_; }
    const std::vector<Landmark>& GetLandmarks() const { return landmarks_; }
    const std::vector<StreetLampProp>& GetStreetLamps() const { return streetLamps_; }
    bool IsLoadedFromOSM() const { return loadedFromOSM_; }

    Vector2 minBounds{-6000.0f, -6000.0f};
    Vector2 maxBounds{3200.0f, 3900.0f};

private:
    void BuildProceduralKathmanduFallback();
    void ClearHeroLandmarkSightlines();
    void BuildDividedHighwayMedians();
    void BuildTrafficSignals();
    void BuildSpatialGrid();
    void BuildBatchedMeshes(const WorldRenderer& renderer);
    void BuildAtmosphereProps();

    struct MedianSeg {
        Vector2 a{0, 0};
        Vector2 b{0, 0};
        float halfW = 0.8f;
    };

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
    std::vector<OverheadWireSpan> overheadWires_;
    std::vector<PrayerFlagLine> prayerFlags_;
    std::vector<Vector2> parkTrees_;
    std::vector<MedianSeg> medians_;         // Raised black/yellow kerbed hedge medians on divided highways
    std::vector<MedianSeg> structuralWalls_; // Bridge parapets, underpass retaining walls & compound walls
    std::vector<Vector2> medianTrees_;       // Small flowering trees planted along those medians
    std::vector<Vector2> biccCompound_;      // BICC / Sansad Bhawan walled compound (NE of Baneshwor Chowk)
    std::vector<Vector2> zebraChowks_;       // Junction centres that get painted zebra crossings
    std::vector<TrafficSignalJunction> trafficSignals_; // Working 3-aspect cycling chowk traffic lights

    struct RoadSeg {
        Vector2 a{0, 0};
        Vector2 b{0, 0};
        float halfW = 3.0f;
        bool isWide = false;
    };

    static constexpr float kCellSize = 25.0f;
    static constexpr float kChunkSize = 300.0f;
    std::unordered_map<long long, std::vector<int>> grid_;
    std::unordered_map<long long, std::vector<int>> medianGrid_;
    std::vector<RoadSeg> roadSegs_;
    std::unordered_map<long long, std::vector<int>> roadGrid_;
    static long long CellKey(int cx, int cz);

    mutable Model groundModel_{};
    bool hasGround_ = false;
    mutable std::vector<CityChunk> chunks_;
    bool meshesReady_ = false;
    bool loadedFromOSM_ = false;
};
