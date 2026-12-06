#include "city_map.hpp"
#include "mini_json.hpp"

#include <rlgl.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <sstream>

namespace {

struct TriBuilder {
    std::vector<float> vertices;
    std::vector<float> normals;
    std::vector<float> texcoords;
    std::vector<unsigned char> colors;

    void Clear() {
        vertices.clear();
        normals.clear();
        texcoords.clear();
        colors.clear();
    }

    size_t TriangleCount() const { return vertices.size() / 9; }

    void AddTriUV(Vector3 a, Vector3 b, Vector3 c,
                  Vector2 ua, Vector2 ub, Vector2 uc,
                  Vector3 n, Color col) {
        vertices.push_back(a.x); vertices.push_back(a.y); vertices.push_back(a.z);
        vertices.push_back(b.x); vertices.push_back(b.y); vertices.push_back(b.z);
        vertices.push_back(c.x); vertices.push_back(c.y); vertices.push_back(c.z);

        texcoords.push_back(ua.x); texcoords.push_back(ua.y);
        texcoords.push_back(ub.x); texcoords.push_back(ub.y);
        texcoords.push_back(uc.x); texcoords.push_back(uc.y);

        for (int i = 0; i < 3; ++i) {
            normals.push_back(n.x); normals.push_back(n.y); normals.push_back(n.z);
            colors.push_back(col.r); colors.push_back(col.g); colors.push_back(col.b); colors.push_back(col.a);
        }
    }

    void AddTri(Vector3 a, Vector3 b, Vector3 c, Vector3 n, Color col) {
        AddTriUV(a, b, c, {0, 0}, {1, 0}, {1, 1}, n, col);
    }

    void AddQuadUV(Vector3 a, Vector3 b, Vector3 c, Vector3 d,
                   Vector2 ua, Vector2 ub, Vector2 uc, Vector2 ud,
                   Vector3 n, Color col) {
        AddTriUV(a, b, c, ua, ub, uc, n, col);
        AddTriUV(a, c, d, ua, uc, ud, n, col);
    }

    void AddQuad(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 n, Color col) {
        AddQuadUV(a, b, c, d, {0, 0}, {0, 1}, {1, 1}, {1, 0}, n, col);
    }

    void AddBox(Vector3 center, Vector3 size, Color col) {
        float hx = size.x * 0.5f;
        float hy = size.y * 0.5f;
        float hz = size.z * 0.5f;
        float x0 = center.x - hx, x1 = center.x + hx;
        float y0 = center.y - hy, y1 = center.y + hy;
        float z0 = center.z - hz, z1 = center.z + hz;

        AddQuad({x0, y1, z0}, {x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {0, 1, 0}, col);
        AddQuad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, {0, 0, 1}, col);
        AddQuad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, {0, 0, -1}, col);
        AddQuad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, {1, 0, 0}, col);
        AddQuad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, {-1, 0, 0}, col);
    }

    Model FlushToModel(bool includeTexCoords, const WorldRenderer& renderer) {
        Mesh mesh{};
        mesh.triangleCount = static_cast<int>(TriangleCount());
        mesh.vertexCount = mesh.triangleCount * 3;
        mesh.vertices = static_cast<float*>(RL_MALLOC(vertices.size() * sizeof(float)));
        mesh.normals = static_cast<float*>(RL_MALLOC(normals.size() * sizeof(float)));
        mesh.colors = static_cast<unsigned char*>(RL_MALLOC(colors.size() * sizeof(unsigned char)));
        std::memcpy(mesh.vertices, vertices.data(), vertices.size() * sizeof(float));
        std::memcpy(mesh.normals, normals.data(), normals.size() * sizeof(float));
        std::memcpy(mesh.colors, colors.data(), colors.size() * sizeof(unsigned char));
        if (includeTexCoords) {
            mesh.texcoords = static_cast<float*>(RL_MALLOC(texcoords.size() * sizeof(float)));
            std::memcpy(mesh.texcoords, texcoords.data(), texcoords.size() * sizeof(float));
        }
        UploadMesh(&mesh, false);
        Clear();
        Model mdl = LoadModelFromMesh(mesh);
        renderer.ApplyWorldShader(mdl);
        return mdl;
    }
};

float Cross2D(Vector2 a, Vector2 b, Vector2 c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

bool PointInTri2D(Vector2 p, Vector2 a, Vector2 b, Vector2 c) {
    float c1 = Cross2D(a, b, p);
    float c2 = Cross2D(b, c, p);
    float c3 = Cross2D(c, a, p);
    bool hasNeg = (c1 < -1e-4f) || (c2 < -1e-4f) || (c3 < -1e-4f);
    bool hasPos = (c1 > 1e-4f) || (c2 > 1e-4f) || (c3 > 1e-4f);
    return !(hasNeg && hasPos);
}

std::vector<int> TriangulatePolygon(const std::vector<Vector2>& pts) {
    std::vector<int> result;
    int n = static_cast<int>(pts.size());
    if (n < 3) return result;

    float signedArea = 0.0f;
    for (int i = 0; i < n; ++i) {
        const auto& p1 = pts[i];
        const auto& p2 = pts[(i + 1) % n];
        signedArea += p1.x * p2.y - p2.x * p1.y;
    }

    std::vector<int> idx(n);
    for (int i = 0; i < n; ++i) {
        idx[i] = (signedArea >= 0.0f) ? i : (n - 1 - i);
    }

    int guard = n * n;
    while (idx.size() > 3 && guard-- > 0) {
        bool earFound = false;
        int m = static_cast<int>(idx.size());
        for (int i = 0; i < m; ++i) {
            int i0 = idx[(i + m - 1) % m];
            int i1 = idx[i];
            int i2 = idx[(i + 1) % m];
            if (Cross2D(pts[i0], pts[i1], pts[i2]) <= 1e-4f) continue;

            bool containsOther = false;
            for (int j = 0; j < m; ++j) {
                int ij = idx[j];
                if (ij == i0 || ij == i1 || ij == i2) continue;
                if (PointInTri2D(pts[ij], pts[i0], pts[i1], pts[i2])) {
                    containsOther = true;
                    break;
                }
            }
            if (!containsOther) {
                result.push_back(i0);
                result.push_back(i1);
                result.push_back(i2);
                idx.erase(idx.begin() + i);
                earFound = true;
                break;
            }
        }
        if (!earFound) break;
    }
    if (idx.size() == 3) {
        result.push_back(idx[0]);
        result.push_back(idx[1]);
        result.push_back(idx[2]);
    }
    return result;
}

Color ScaleColor(Color c, float factor) {
    return Color{
        static_cast<unsigned char>(std::clamp(c.r * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.g * factor, 0.0f, 255.0f)),
        static_cast<unsigned char>(std::clamp(c.b * factor, 0.0f, 255.0f)),
        c.a
    };
}

bool PointInPolygon(Vector2 p, const std::vector<Vector2>& poly) {
    bool inside = false;
    size_t n = poly.size();
    for (size_t i = 0, j = n - 1; i < n; j = i++) {
        const auto& a = poly[i];
        const auto& b = poly[j];
        bool intersect = ((a.y > p.y) != (b.y > p.y)) &&
                         (p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y + 1e-6f) + a.x);
        if (intersect) inside = !inside;
    }
    return inside;
}

Vector2 ClosestPointOnSegment(Vector2 p, Vector2 a, Vector2 b) {
    float dx = b.x - a.x;
    float dy = b.y - a.y;
    float lenSq = dx * dx + dy * dy;
    if (lenSq < 1e-6f) return a;
    float t = std::clamp(((p.x - a.x) * dx + (p.y - a.y) * dy) / lenSq, 0.0f, 1.0f);
    return {a.x + t * dx, a.y + t * dy};
}

void ComputeBuildingBounds(Building& b) {
    if (b.footprint.empty()) return;
    float minX = std::numeric_limits<float>::max();
    float maxX = std::numeric_limits<float>::lowest();
    float minZ = std::numeric_limits<float>::max();
    float maxZ = std::numeric_limits<float>::lowest();
    float sumX = 0.0f, sumZ = 0.0f;
    for (const auto& pt : b.footprint) {
        minX = std::min(minX, pt.x);
        maxX = std::max(maxX, pt.x);
        minZ = std::min(minZ, pt.y);
        maxZ = std::max(maxZ, pt.y);
        sumX += pt.x;
        sumZ += pt.y;
    }
    b.minBounds = {minX, minZ};
    b.maxBounds = {maxX, maxZ};
    b.center = {sumX / b.footprint.size(), sumZ / b.footprint.size()};
}

// Adds a quad whose front face points along `want` (auto-corrects winding so it is never back-face culled)
void AddQuadFacing(TriBuilder& tb, Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector3 want, Color col) {
    Vector3 e1{p1.x - p0.x, p1.y - p0.y, p1.z - p0.z};
    Vector3 e2{p2.x - p0.x, p2.y - p0.y, p2.z - p0.z};
    Vector3 n{e1.y * e2.z - e1.z * e2.y, e1.z * e2.x - e1.x * e2.z, e1.x * e2.y - e1.y * e2.x};
    if (n.x * want.x + n.y * want.y + n.z * want.z < 0.0f) {
        tb.AddQuad(p0, p3, p2, p1, want, col);
    } else {
        tb.AddQuad(p0, p1, p2, p3, want, col);
    }
}

// Terrain-following oriented slab (wall / kerb / hedge) from a->b: two long sides + top (+ optional end caps)
template <typename HeightFn>
void AddOrientedSlab(TriBuilder& tb, Vector2 a, Vector2 b, float halfThick, float yBot, float yTop,
                     Color sideCol, Color topCol, bool endCaps, HeightFn H) {
    float dx = b.x - a.x, dz = b.y - a.y;
    float len = std::hypot(dx, dz);
    if (len < 0.05f) return;
    float ux = dx / len, uz = dz / len;
    float nx = -uz, nz = ux;
    float ga = H(a.x, a.y), gb = H(b.x, b.y);
    Vector3 aLb{a.x - nx * halfThick, ga + yBot, a.y - nz * halfThick};
    Vector3 aLt{a.x - nx * halfThick, ga + yTop, a.y - nz * halfThick};
    Vector3 aRb{a.x + nx * halfThick, ga + yBot, a.y + nz * halfThick};
    Vector3 aRt{a.x + nx * halfThick, ga + yTop, a.y + nz * halfThick};
    Vector3 bLb{b.x - nx * halfThick, gb + yBot, b.y - nz * halfThick};
    Vector3 bLt{b.x - nx * halfThick, gb + yTop, b.y - nz * halfThick};
    Vector3 bRb{b.x + nx * halfThick, gb + yBot, b.y + nz * halfThick};
    Vector3 bRt{b.x + nx * halfThick, gb + yTop, b.y + nz * halfThick};
    AddQuadFacing(tb, aRb, aRt, bRt, bRb, {nx, 0.0f, nz}, sideCol);
    AddQuadFacing(tb, aLb, aLt, bLt, bLb, {-nx, 0.0f, -nz}, sideCol);
    AddQuadFacing(tb, aLt, aRt, bRt, bLt, {0.0f, 1.0f, 0.0f}, topCol);
    if (endCaps) {
        AddQuadFacing(tb, aLb, aLt, aRt, aRb, {-ux, 0.0f, -uz}, sideCol);
        AddQuadFacing(tb, bLb, bLt, bRt, bRb, {ux, 0.0f, uz}, sideCol);
    }
}

} // namespace

CityMap::~CityMap() {
    Unload();
}

void CityMap::Unload() {
    if (meshesReady_) {
        if (hasGround_) {
            if (groundModel_.materialCount > 0) groundModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
            UnloadModel(groundModel_);
            hasGround_ = false;
        }
        for (auto& ch : chunks_) {
            if (ch.hasRoad) {
                if (ch.roadModel.materialCount > 0) ch.roadModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.roadModel);
            }
            if (ch.hasWall) {
                if (ch.wallModel.materialCount > 0) ch.wallModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.wallModel);
            }
            if (ch.hasShop) {
                if (ch.shopModel.materialCount > 0) ch.shopModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.shopModel);
            }
            if (ch.hasRoof) {
                if (ch.roofModel.materialCount > 0) ch.roofModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.roofModel);
            }
            if (ch.hasBillboard) {
                if (ch.billboardModel.materialCount > 0) ch.billboardModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.billboardModel);
            }
        }
        chunks_.clear();
        meshesReady_ = false;
    }
    medians_.clear();
    medianTrees_.clear();
    biccCompound_.clear();
    zebraChowks_.clear();
    trafficSignals_.clear();
    medianGrid_.clear();
    roadSegs_.clear();
    roadGrid_.clear();
}

long long CityMap::CellKey(int cx, int cz) {
    return (static_cast<long long>(cx) << 32) ^ static_cast<unsigned int>(cz);
}

void CityMap::ClearHeroLandmarkSightlines() {
    struct ClearZone { const char* id; float radius; };
    const ClearZone zoneDefs[] = {
        {"sansad_bhawan", 48.0f},
        {"civil_hospital", 36.0f},
        {"maitighar", 24.0f},
        {"singha_durbar", 64.0f},
        {"narayanhiti", 62.0f},
        {"dharahara", 28.0f},
        {"ghantaghar", 20.0f},
        {"asan", 18.0f},
        {"basantapur", 24.0f},
        {"patan_durbar", 24.0f},
        {"pashupatinath", 24.0f},
        {"boudhanath", 48.0f},
        {"swayambhunath", 38.0f},
        {"everest_hotel", 27.0f},
        {"eyeplex_mall", 20.0f},
        {"baneshwor_plaza", 20.0f},
        {"bijulibazar_bridge", 34.0f},
        {"kalanki_underpass", 44.0f},
        {"airport", 90.0f},
    };
    struct ActiveZone { Vector2 pos; float radius; };
    std::vector<ActiveZone> zones;
    for (const auto& zd : zoneDefs) {
        if (HasLandmark(zd.id)) {
            zones.push_back({GetLandmarkPos(zd.id), zd.radius});
        }
    }

    // New Baneshwor Akashe Pul: clear the footpath stair landings on both sides of the Araniko Highway
    if (HasLandmark("akashe_pul")) {
        Vector2 c = GetLandmarkPos("akashe_pul");
        const float yaw = -13.6f * DEG2RAD;
        const float cs = std::cos(yaw), sn = std::sin(yaw);
        for (float lz : {-21.0f, 21.0f}) {
            for (float lx : {-7.0f, 7.0f}) {
                zones.push_back({{c.x + lx * cs + lz * sn, c.y - lx * sn + lz * cs}, 10.0f});
            }
        }
    }

    // Koteshwor Akashe Pul: clear stair landings flanking N-S Ring Road (yaw = 90 deg)
    if (HasLandmark("koteshwor_akashe_pul")) {
        Vector2 c = GetLandmarkPos("koteshwor_akashe_pul");
        for (float wx : {-21.0f, 21.0f}) {
            for (float wz : {-7.0f, 7.0f}) {
                zones.push_back({{c.x + wx, c.y + wz}, 11.0f});
            }
        }
    }

    // TIA Runway 02/20 corridor strip + TIA Arrivals Forecourt & Access Boulevard to Ring Road!
    bool hasAirport = HasLandmark("airport");
    Vector2 tiaCenter = hasAirport ? GetLandmarkPos("airport") : Vector2{2296.7f, -906.4f};
    // Runway centerline sits 145m ESE of terminal along NNE bearing (0.382, -0.924)
    Vector2 rwyMid{tiaCenter.x + 0.924f * 145.0f, tiaCenter.y + 0.382f * 145.0f};
    Vector2 rwyStart{rwyMid.x - 0.382f * 1280.0f, rwyMid.y + 0.924f * 1280.0f};
    Vector2 rwyEnd{rwyMid.x + 0.382f * 780.0f, rwyMid.y - 0.924f * 780.0f};
    Vector2 tiaAccessStart{2266.0f, -920.0f};
    Vector2 tiaAccessEnd{1905.0f, -929.0f};

    // BICC / Sansad Bhawan walled compound: NE corner of Baneshwor Chowk, bounded by the
    // New Baneshwor road (west) and the Araniko Highway service lane (south).
    biccCompound_.clear();
    if (loadedFromOSM_ && HasLandmark("sansad_bhawan")) {
        Vector2 s = GetLandmarkPos("sansad_bhawan");
        if (std::hypot(s.x - 102.0f, s.y + 58.0f) < 40.0f) {
            biccCompound_ = {{-8.5f, -1.8f}, {200.0f, 49.3f}, {200.0f, -150.0f}, {16.6f, -150.0f}};
        }
    }

    size_t before = buildings_.size();
    buildings_.erase(
        std::remove_if(buildings_.begin(), buildings_.end(), [&](const Building& b) {
            if (!biccCompound_.empty() && PointInPolygon(b.center, biccCompound_)) return true;
            if (hasAirport) {
                Vector2 cp = ClosestPointOnSegment(b.center, rwyStart, rwyEnd);
                if (std::hypot(b.center.x - cp.x, b.center.y - cp.y) < 105.0f) return true;
                Vector2 cpAcc = ClosestPointOnSegment(b.center, tiaAccessStart, tiaAccessEnd);
                if (std::hypot(b.center.x - cpAcc.x, b.center.y - cpAcc.y) < 20.0f) return true;
                if (std::hypot(b.center.x - tiaAccessStart.x, b.center.y - tiaAccessStart.y) < 38.0f) return true;
                if (std::hypot(b.center.x - 1952.0f, b.center.y + 928.1f) < 26.0f) return true; // TIA Namaste Gate plaza & wing walls
            }
            for (const auto& z : zones) {
                float dx = b.center.x - z.pos.x;
                float dz = b.center.y - z.pos.y;
                if (dx * dx + dz * dz < z.radius * z.radius) {
                    return true;
                }
            }
            return false;
        }),
        buildings_.end());
    size_t removed = before - buildings_.size();
    if (removed > 0) {
        std::cout << "[CityMap] Cleared " << removed
                  << " overlapping generic OSM boxes around hero landmarks & TIA runway for clean sightlines.\n";
    }
}

bool CityMap::Load(const std::string& jsonPath, const WorldRenderer& renderer) {
    Unload();
    buildings_.clear();
    roads_.clear();
    parks_.clear();
    waters_.clear();
    landmarks_.clear();
    landmarkColliders_.clear();
    structuralWalls_.clear();
    streetLamps_.clear();
    overheadWires_.clear();
    prayerFlags_.clear();
    parkTrees_.clear();
    grid_.clear();
    elevRows_ = 0;
    elevCols_ = 0;
    elevHeights_.clear();
    loadedFromOSM_ = false;

    std::ifstream in(jsonPath);
    if (in.is_open()) {
        try {
            std::stringstream ss;
            ss << in.rdbuf();
            auto root = mini_json::parse(ss.str());

            if (root.contains("meta") && root.at("meta").contains("bounds")) {
                const auto& b = root.at("meta").at("bounds");
                minBounds = {b.at("min_x").as_float(), b.at("min_z").as_float()};
                maxBounds = {b.at("max_x").as_float(), b.at("max_z").as_float()};
            }

            if (root.contains("elevation")) {
                const auto& ej = root.at("elevation");
                elevRows_ = ej.at("rows").as_int();
                elevCols_ = ej.at("cols").as_int();
                elevMinX_ = ej.at("min_x").as_float();
                elevMaxX_ = ej.at("max_x").as_float();
                elevMinZ_ = ej.at("min_z").as_float();
                elevMaxZ_ = ej.at("max_z").as_float();
                const auto& arr = ej.at("heights").as_array();
                elevHeights_.reserve(arr.size());
                for (const auto& hv : arr) {
                    elevHeights_.push_back(hv.as_float());
                }
                if (static_cast<int>(elevHeights_.size()) == elevRows_ * elevCols_ &&
                    elevRows_ >= 2 && elevCols_ >= 2) {
                    std::cout << "[CityMap] Loaded SRTM Kathmandu elevation grid: "
                              << elevRows_ << "x" << elevCols_ << " samples.\n";
                } else {
                    elevHeights_.clear();
                    elevRows_ = elevCols_ = 0;
                }
            }

            if (root.contains("landmarks")) {
                for (const auto& lm : root.at("landmarks").as_array()) {
                    Landmark l;
                    l.id = lm.at("id").as_string();
                    l.name = lm.at("name").as_string();
                    const auto& p = lm.at("pos").as_array();
                    l.pos = {p[0].as_float(), p[1].as_float()};
                    landmarks_.push_back(std::move(l));
                }
            }

            if (root.contains("roads")) {
                for (const auto& rj : root.at("roads").as_array()) {
                    Road r;
                    r.kind = rj.at("kind").as_string();
                    r.width = rj.at("width").as_float();
                    if (rj.contains("name")) r.name = rj.at("name").as_string();
                    for (const auto& pt : rj.at("pts").as_array()) {
                        const auto& arr = pt.as_array();
                        r.points.push_back({arr[0].as_float(), arr[1].as_float()});
                    }
                    if (r.points.size() >= 2) roads_.push_back(std::move(r));
                }
            }

            if (root.contains("buildings")) {
                for (const auto& bj : root.at("buildings").as_array()) {
                    Building b;
                    b.height = bj.at("h").as_float();
                    b.style = bj.at("style").as_int();
                    for (const auto& pt : bj.at("pts").as_array()) {
                        const auto& arr = pt.as_array();
                        b.footprint.push_back({arr[0].as_float(), arr[1].as_float()});
                    }
                    if (b.footprint.size() >= 3) {
                        ComputeBuildingBounds(b);
                        buildings_.push_back(std::move(b));
                    }
                }
            }

            if (root.contains("parks")) {
                for (const auto& pj : root.at("parks").as_array()) {
                    AreaPoly ap;
                    if (pj.contains("name")) ap.name = pj.at("name").as_string();
                    for (const auto& pt : pj.at("pts").as_array()) {
                        const auto& arr = pt.as_array();
                        ap.points.push_back({arr[0].as_float(), arr[1].as_float()});
                    }
                    if (ap.points.size() >= 3) parks_.push_back(std::move(ap));
                }
            }

            if (root.contains("waters")) {
                for (const auto& wj : root.at("waters").as_array()) {
                    AreaPoly ap;
                    if (wj.contains("name")) ap.name = wj.at("name").as_string();
                    for (const auto& pt : wj.at("pts").as_array()) {
                        const auto& arr = pt.as_array();
                        ap.points.push_back({arr[0].as_float(), arr[1].as_float()});
                    }
                    if (ap.points.size() >= 3) waters_.push_back(std::move(ap));
                }
            }

            if (!buildings_.empty() && !roads_.empty()) {
                loadedFromOSM_ = true;
                std::cout << "[CityMap] Loaded real OSM Kathmandu map: "
                          << buildings_.size() << " buildings, "
                          << roads_.size() << " roads.\n";
            }
        } catch (const std::exception& e) {
            std::cerr << "[CityMap] Failed parsing " << jsonPath << ": " << e.what() << "\n";
        }
    }

    if (!loadedFromOSM_) {
        std::cout << "[CityMap] Using built-in Baneshwor -> Singha Durbar -> Narayanhiti fallback map.\n";
        BuildProceduralKathmanduFallback();
    }

    // Add paved TIA Airport Access Boulevard connecting TIA Arrivals Forecourt straight west to Ring Road (Golden Gate)
    if (HasLandmark("airport")) {
        Road tiaRoad;
        tiaRoad.kind = "main";
        tiaRoad.name = "TIA Airport Access Boulevard";
        tiaRoad.width = 12.0f;
        tiaRoad.points = {
            {2268.0f, -920.0f},
            {2210.0f, -921.8f},
            {2135.0f, -923.8f},
            {2055.0f, -925.8f},
            {1975.0f, -927.6f},
            {1904.0f, -929.0f},
        };
        roads_.push_back(std::move(tiaRoad));
    }

    ClearHeroLandmarkSightlines();

    // Major junctions that receive painted zebra crossings and median breaks
    zebraChowks_.clear();
    const char* zebraIds[] = {
        "baneshwor_chowk", "maitighar", "koteshwor", "tinkune",
        "chabahil", "kalanki", "balkhu", "satdobato",
        "gwarko", "maharajgunj", "gongabu", "balaju"
    };
    for (const char* id : zebraIds) {
        if (HasLandmark(id)) zebraChowks_.push_back(GetLandmarkPos(id));
    }

    // Physical colliders for our sculpted hero landmarks so cars can't drive through palaces, towers & piers!
    auto addLmCollider = [&](const char* id, float rad) {
        if (HasLandmark(id)) landmarkColliders_.push_back({GetLandmarkPos(id), rad});
    };
    addLmCollider("sansad_bhawan", 26.0f);
    addLmCollider("civil_hospital", 18.0f);
    addLmCollider("singha_durbar", 28.0f);
    addLmCollider("narayanhiti", 26.0f);
    addLmCollider("maitighar", 13.5f);
    addLmCollider("dharahara", 11.0f);
    addLmCollider("ghantaghar", 8.5f);
    addLmCollider("asan", 8.0f);
    addLmCollider("basantapur", 11.0f);
    addLmCollider("patan_durbar", 11.0f);
    addLmCollider("pashupatinath", 11.0f);
    addLmCollider("boudhanath", 28.0f);
    addLmCollider("swayambhunath", 20.0f);
    addLmCollider("everest_hotel", 17.0f);
    addLmCollider("eyeplex_mall", 13.0f);
    addLmCollider("baneshwor_plaza", 13.0f);
    addLmCollider("baneshwor_chowk", 2.1f);

    // TIA Terminal footprint colliders (tight around red-brick terminal so Arrivals Canopy curb stays fully drivable!)
    if (HasLandmark("airport")) {
        Vector2 ap = GetLandmarkPos("airport");
        float yawRad = -112.5f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        auto tiaWorld = [&](float lx, float lz) -> Vector2 {
            return {ap.x + lx * c + lz * s, ap.y - lx * s + lz * c};
        };
        landmarkColliders_.push_back({tiaWorld(0.0f, -1.0f), 14.5f});
        landmarkColliders_.push_back({tiaWorld(-24.0f, -1.0f), 14.0f});
        landmarkColliders_.push_back({tiaWorld(24.0f, -1.0f), 14.0f});
        landmarkColliders_.push_back({tiaWorld(-48.0f, -8.0f), 8.5f}); // ATC Tower base

        // TIA Namaste Gate twin pedestals & perimeter wing walls flanking the 12m Airport Access Boulevard
        const Vector2 ng{1952.0f, -928.1f};
        const float ngYaw = 91.13f * DEG2RAD;
        const float ngC = std::cos(ngYaw), ngS = std::sin(ngYaw);
        auto ngWorld = [&](float lx, float lz) -> Vector2 {
            return {ng.x + lx * ngC + lz * ngS, ng.y - lx * ngS + lz * ngC};
        };
        landmarkColliders_.push_back({ngWorld(-7.9f, 0.0f), 1.85f});
        landmarkColliders_.push_back({ngWorld(7.9f, 0.0f), 1.85f});
        landmarkColliders_.push_back({ngWorld(-12.8f, 0.0f), 1.5f});
        landmarkColliders_.push_back({ngWorld(12.8f, 0.0f), 1.5f});
    }

    if (HasLandmark("akashe_pul")) {
        Vector2 ap = GetLandmarkPos("akashe_pul");
        float yawRad = -13.6f * DEG2RAD;
        float c = std::cos(yawRad);
        float s = std::sin(yawRad);
        auto toWorld = [&](float lx, float lz) -> Vector2 {
            return {ap.x + lx * c + lz * s, ap.y - lx * s + lz * c};
        };
        // Twin highway bridge piers outside the carriageways
        landmarkColliders_.push_back({toWorld(0.0f, 19.0f), 1.8f});
        landmarkColliders_.push_back({toWorld(0.0f, -19.0f), 1.8f});
        // Staircase footprint colliders on both sides
        for (float zSide : {20.85f, -20.85f}) {
            float stairDir = (zSide > 0.0f) ? 1.0f : -1.0f;
            for (float lx : {4.0f, 8.0f, 11.5f}) {
                landmarkColliders_.push_back({toWorld(stairDir * lx, zSide), 1.0f});
            }
        }
    }

    if (HasLandmark("koteshwor_akashe_pul")) {
        Vector2 kp = GetLandmarkPos("koteshwor_akashe_pul");
        // Yaw = 90 deg -> local Z spans East-West across N-S Ring Road
        landmarkColliders_.push_back({{kp.x + 19.0f, kp.y}, 1.8f});
        landmarkColliders_.push_back({{kp.x - 19.0f, kp.y}, 1.8f});
    }

    // Structural line-segment colliders for bridges, underpasses & walled compounds!
    if (HasLandmark("kalanki_underpass")) {
        Vector2 ku = GetLandmarkPos("kalanki_underpass");
        float yawRad = -3.0f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        auto toW = [&](float lx, float lz) -> Vector2 {
            return {ku.x + lx * c + lz * s, ku.y - lx * s + lz * c};
        };
        // Left & right retaining wing walls + central dividing pillar row
        structuralWalls_.push_back({toW(-11.25f, -38.0f), toW(-11.25f, 38.0f), 0.78f});
        structuralWalls_.push_back({toW(11.25f, -38.0f), toW(11.25f, 38.0f), 0.78f});
        structuralWalls_.push_back({toW(0.0f, -10.5f), toW(0.0f, 10.5f), 0.78f});
    }
    if (HasLandmark("bijulibazar_bridge")) {
        Vector2 bb = GetLandmarkPos("bijulibazar_bridge");
        float yawRad = -28.2f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        auto toW = [&](float lx, float lz) -> Vector2 {
            return {bb.x + lx * c + lz * s, bb.y - lx * s + lz * c};
        };
        // Outer concrete bridge parapets & central raised divider
        structuralWalls_.push_back({toW(-26.0f, -11.8f), toW(26.0f, -11.8f), 0.75f});
        structuralWalls_.push_back({toW(-26.0f, 11.8f), toW(26.0f, 11.8f), 0.75f});
        structuralWalls_.push_back({toW(-25.0f, 0.0f), toW(25.0f, 0.0f), 1.05f});
    }
    if (biccCompound_.size() >= 4) {
        // BICC / Sansad Bhawan compound walls with open 10m South Gate gap
        Vector2 gatePos{82.6f, 20.6f};
        Vector2 sA = biccCompound_[0];
        Vector2 sB = biccCompound_[1];
        float dx = sB.x - sA.x, dz = sB.y - sA.y;
        float len = std::hypot(dx, dz);
        if (len > 1.0f) {
            float ux = dx / len, uz = dz / len;
            Vector2 gL{gatePos.x - ux * 5.0f, gatePos.y - uz * 5.0f};
            Vector2 gR{gatePos.x + ux * 5.0f, gatePos.y + uz * 5.0f};
            structuralWalls_.push_back({sA, gL, 0.42f});
            structuralWalls_.push_back({gR, sB, 0.42f});
        }
        structuralWalls_.push_back({biccCompound_[1], biccCompound_[2], 0.42f});
        structuralWalls_.push_back({biccCompound_[2], biccCompound_[3], 0.42f});
        structuralWalls_.push_back({biccCompound_[3], biccCompound_[0], 0.42f});
    }
    if (HasLandmark("singha_durbar")) {
        // Bound Singha Durbar historic Rana compound on all 4 sides + Main Gate security barrier
        Vector2 sd = GetLandmarkPos("singha_durbar");
        float yawRad = -8.0f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        auto sdW = [&](float lx, float lz) -> Vector2 {
            float sx = lx * 1.05f, sz = lz * 1.05f;
            return {sd.x + sx * c + sz * s, sd.y - sx * s + sz * c};
        };
        // Back (North), East, West, and Front (South) perimeter compound walls
        structuralWalls_.push_back({sdW(-44.0f, -33.6f), sdW( 44.0f, -33.6f), 0.75f});
        structuralWalls_.push_back({sdW( 44.0f, -33.6f), sdW( 44.0f,  31.2f), 0.75f});
        structuralWalls_.push_back({sdW(-44.0f, -33.6f), sdW(-44.0f,  31.2f), 0.75f});
        structuralWalls_.push_back({sdW(-44.0f,  31.2f), sdW(-10.2f,  31.2f), 0.75f});
        structuralWalls_.push_back({sdW( 10.2f,  31.2f), sdW( 44.0f,  31.2f), 0.75f});
        // Main Gate drop-arm security barriers & anti-ram bollards across ceremonial entrance
        structuralWalls_.push_back({sdW(-10.8f,  34.6f), sdW( 10.8f,  34.6f), 0.85f});
    }

    BuildDividedHighwayMedians();
    BuildTrafficSignals();
    BuildAtmosphereProps();
    BuildSpatialGrid();
    BuildBatchedMeshes(renderer);
    return true;
}

float CityMap::GetTerrainHeight(float x, float z) const {
    if (elevRows_ >= 2 && elevCols_ >= 2 && !elevHeights_.empty()) {
        float u = (x - elevMinX_) / std::max(1.0f, elevMaxX_ - elevMinX_) * static_cast<float>(elevCols_ - 1);
        float v = (z - elevMinZ_) / std::max(1.0f, elevMaxZ_ - elevMinZ_) * static_cast<float>(elevRows_ - 1);
        u = std::clamp(u, 0.0f, static_cast<float>(elevCols_ - 1) - 1e-4f);
        v = std::clamp(v, 0.0f, static_cast<float>(elevRows_ - 1) - 1e-4f);
        int c0 = static_cast<int>(u);
        int r0 = static_cast<int>(v);
        float fu = u - static_cast<float>(c0);
        float fv = v - static_cast<float>(r0);
        float h00 = elevHeights_[r0 * elevCols_ + c0];
        float h10 = elevHeights_[r0 * elevCols_ + (c0 + 1)];
        float h01 = elevHeights_[(r0 + 1) * elevCols_ + c0];
        float h11 = elevHeights_[(r0 + 1) * elevCols_ + (c0 + 1)];
        return (h00 * (1.0f - fu) + h10 * fu) * (1.0f - fv) +
               (h01 * (1.0f - fu) + h11 * fu) * fv;
    }
    // Smooth rolling Kathmandu valley fallback
    return 4.5f * std::sin(x * 0.006f) * std::cos(z * 0.005f) + 2.5f * std::sin((x + z) * 0.008f);
}

Vector3 CityMap::GetTerrainNormal(float x, float z) const {
    constexpr float d = 2.0f;
    float hL = GetTerrainHeight(x - d, z);
    float hR = GetTerrainHeight(x + d, z);
    float hD = GetTerrainHeight(x, z - d);
    float hU = GetTerrainHeight(x, z + d);
    Vector3 n{hL - hR, 2.0f * d, hD - hU};
    float len = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (len < 1e-5f) return {0.0f, 1.0f, 0.0f};
    return {n.x / len, n.y / len, n.z / len};
}

void CityMap::BuildDividedHighwayMedians() {
    medians_.clear();
    medianTrees_.clear();
    medianGrid_.clear();
    for (auto& r : roads_) r.oneWayDir = 0;

    // Spatial segment index (40m cells) over all drivable roads to detect parallel carriageways & cross streets
    struct RoadSegRef {
        int roadIdx;
        Vector2 a;
        Vector2 b;
        float ux;
        float uz;
        float halfW;
        bool isMainWide;
    };
    constexpr float kSegCell = 40.0f;
    std::vector<RoadSegRef> allSegs;
    allSegs.reserve(roads_.size() * 4);
    std::unordered_map<long long, std::vector<int>> segGrid;

    for (int ri = 0; ri < static_cast<int>(roads_.size()); ++ri) {
        const auto& r = roads_[ri];
        if (r.kind != "main" && r.kind != "secondary" && r.kind != "residential") continue;
        bool mainWide = (r.kind == "main" && r.width >= 13.0f);
        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            float dx = b.x - a.x;
            float dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 0.5f) continue;
            int idx = static_cast<int>(allSegs.size());
            allSegs.push_back({ri, a, b, dx / len, dz / len, r.width * 0.5f, mainWide});
            int minCX = static_cast<int>(std::floor(std::min(a.x, b.x) / kSegCell));
            int maxCX = static_cast<int>(std::floor(std::max(a.x, b.x) / kSegCell));
            int minCZ = static_cast<int>(std::floor(std::min(a.y, b.y) / kSegCell));
            int maxCZ = static_cast<int>(std::floor(std::max(a.y, b.y) / kSegCell));
            for (int cx = minCX; cx <= maxCX; ++cx) {
                for (int cz = minCZ; cz <= maxCZ; ++cz) {
                    segGrid[CellKey(cx, cz)].push_back(idx);
                }
            }
        }
    }

    // Extra raw Baneshwor junction nodes + bridge/underpass spans so medians stay clean
    std::vector<Vector2> breakCenters = zebraChowks_;
    if (loadedFromOSM_ && HasLandmark("baneshwor_chowk")) {
        breakCenters.push_back({-21.9f, 12.5f});
        breakCenters.push_back({-24.0f, 21.1f});
    }
    if (HasLandmark("bijulibazar_bridge")) {
        Vector2 bb = GetLandmarkPos("bijulibazar_bridge");
        breakCenters.push_back(bb);
        breakCenters.push_back({bb.x - 16.0f, bb.y - 8.5f});
        breakCenters.push_back({bb.x + 16.0f, bb.y + 8.5f});
    }
    if (HasLandmark("kalanki_underpass")) {
        Vector2 ku = GetLandmarkPos("kalanki_underpass");
        breakCenters.push_back(ku);
        breakCenters.push_back({ku.x, ku.y - 24.0f});
        breakCenters.push_back({ku.x, ku.y + 24.0f});
    }
    bool hasAkashePul = HasLandmark("akashe_pul");
    Vector2 akashePos = hasAkashePul ? GetLandmarkPos("akashe_pul") : Vector2{0.0f, 0.0f};

    int oneWayCount = 0;
    std::vector<int> seenSegs;
    seenSegs.reserve(64);

    for (int ri = 0; ri < static_cast<int>(roads_.size()); ++ri) {
        const auto& r = roads_[ri];
        if (r.kind != "main" || r.width < 13.0f || r.points.size() < 2) continue;

        float totalPolyLen = 0.0f;
        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            totalPolyLen += std::hypot(r.points[i + 1].x - r.points[i].x,
                                       r.points[i + 1].y - r.points[i].y);
        }
        if (totalPolyLen < 30.0f) continue;

        int foundPaired = 0;
        int oneWayVotes = 0;
        bool hasPrevMid = false;
        Vector2 prevMid{0.0f, 0.0f};
        int prevPairRoad = -1;
        float treeAccum = 15.0f;

        float accumPoly = 0.0f;
        float nextSample = 0.0f;

        for (size_t pi = 0; pi + 1 < r.points.size(); ++pi) {
            Vector2 a = r.points[pi];
            Vector2 b = r.points[pi + 1];
            float dx = b.x - a.x;
            float dz = b.y - a.y;
            float segLen = std::hypot(dx, dz);
            if (segLen < 0.25f) continue;
            float ux = dx / segLen;
            float uz = dz / segLen;

            while (nextSample <= accumPoly + segLen) {
                float localS = nextSample - accumPoly;
                float sAlong = nextSample;
                nextSample += 6.0f;

                if (sAlong < 14.0f || (totalPolyLen - sAlong) < 14.0f) {
                    hasPrevMid = false;
                    continue;
                }

                Vector2 p{a.x + ux * localS, a.y + uz * localS};

                bool nearBreak = false;
                for (const auto& bc : breakCenters) {
                    if (std::hypot(p.x - bc.x, p.y - bc.y) < 24.0f) {
                        nearBreak = true;
                        break;
                    }
                }
                if (nearBreak) {
                    hasPrevMid = false;
                    continue;
                }

                // Query nearby road segments
                int cMinX = static_cast<int>(std::floor((p.x - 18.0f) / kSegCell));
                int cMaxX = static_cast<int>(std::floor((p.x + 18.0f) / kSegCell));
                int cMinZ = static_cast<int>(std::floor((p.y - 18.0f) / kSegCell));
                int cMaxZ = static_cast<int>(std::floor((p.y + 18.0f) / kSegCell));
                seenSegs.clear();

                bool crossBlocked = false;
                int bestPairRoad = -1;
                float bestPairDist = 13.51f;
                Vector2 bestCp{0.0f, 0.0f};

                for (int cx = cMinX; cx <= cMaxX && !crossBlocked; ++cx) {
                    for (int cz = cMinZ; cz <= cMaxZ && !crossBlocked; ++cz) {
                        auto it = segGrid.find(CellKey(cx, cz));
                        if (it == segGrid.end()) continue;
                        for (int sIdx : it->second) {
                            if (std::find(seenSegs.begin(), seenSegs.end(), sIdx) != seenSegs.end()) continue;
                            seenSegs.push_back(sIdx);

                            const auto& seg = allSegs[sIdx];
                            if (seg.roadIdx == ri) continue;

                            float dot = std::abs(ux * seg.ux + uz * seg.uz);
                            Vector2 cp = ClosestPointOnSegment(p, seg.a, seg.b);
                            float dist = std::hypot(cp.x - p.x, cp.y - p.y);

                            if (dot < 0.75f) {
                                if (dist < seg.halfW + 3.5f) {
                                    crossBlocked = true;
                                    break;
                                }
                            } else if (dot > 0.94f && seg.isMainWide) {
                                if (dist >= 4.5f && dist <= 13.5f && dist < bestPairDist) {
                                    // Ensure the paired carriageway is actually side-by-side, not collinear ahead/behind
                                    float along = std::abs((cp.x - p.x) * ux + (cp.y - p.y) * uz);
                                    if (along < dist * 0.45f) {
                                        bestPairDist = dist;
                                        bestPairRoad = seg.roadIdx;
                                        bestCp = cp;
                                    }
                                }
                            }
                        }
                    }
                }

                if (crossBlocked || bestPairRoad < 0) {
                    hasPrevMid = false;
                    continue;
                }

                // Nepal Left-Hand-Drive: left vector is (uz, -ux). Forward (+1) is valid when median is to our RIGHT (dot < 0).
                float toMedX = bestCp.x - p.x;
                float toMedZ = bestCp.y - p.y;
                float leftDot = uz * toMedX - ux * toMedZ;
                ++foundPaired;
                oneWayVotes += (leftDot < 0.0f) ? 1 : -1;

                if (ri < bestPairRoad) {
                    Vector2 mid{(p.x + bestCp.x) * 0.5f, (p.y + bestCp.y) * 0.5f};
                    if (hasPrevMid && prevPairRoad == bestPairRoad) {
                        float stepD = std::hypot(mid.x - prevMid.x, mid.y - prevMid.y);
                        if (stepD > 0.5f && stepD < 9.0f) {
                            medians_.push_back({prevMid, mid, 0.85f});
                            treeAccum += stepD;
                            if (treeAccum >= 30.0f) {
                                treeAccum = 0.0f;
                                bool okTree = !hasAkashePul ||
                                              std::hypot(mid.x - akashePos.x, mid.y - akashePos.y) > 16.0f;
                                if (okTree) medianTrees_.push_back(mid);
                            }
                        }
                    }
                    prevMid = mid;
                    prevPairRoad = bestPairRoad;
                    hasPrevMid = true;
                } else {
                    hasPrevMid = false;
                }
            }
            accumPoly += segLen;
        }

        if (foundPaired >= 4 && std::abs(oneWayVotes) >= foundPaired / 2) {
            roads_[ri].oneWayDir = (oneWayVotes > 0) ? 1 : -1;
            ++oneWayCount;
        }
    }

    // Build spatial hash for fast median capsule collisions
    for (int i = 0; i < static_cast<int>(medians_.size()); ++i) {
        const auto& m = medians_[i];
        float pad = m.halfW + 2.0f;
        int minCX = static_cast<int>(std::floor((std::min(m.a.x, m.b.x) - pad) / kCellSize));
        int maxCX = static_cast<int>(std::floor((std::max(m.a.x, m.b.x) + pad) / kCellSize));
        int minCZ = static_cast<int>(std::floor((std::min(m.a.y, m.b.y) - pad) / kCellSize));
        int maxCZ = static_cast<int>(std::floor((std::max(m.a.y, m.b.y) + pad) / kCellSize));
        for (int cx = minCX; cx <= maxCX; ++cx) {
            for (int cz = minCZ; cz <= maxCZ; ++cz) {
                medianGrid_[CellKey(cx, cz)].push_back(i);
            }
        }
    }

    std::cout << "[CityMap] Built " << medians_.size() << " divided-highway medians, "
              << medianTrees_.size() << " median trees, "
              << oneWayCount << " one-way divided carriageways.\n";
}

void CityMap::BuildTrafficSignals() {
    trafficSignals_.clear();

    const char* signalChowkIds[] = {
        "baneshwor_chowk", "maitighar", "koteshwor", "tinkune", "chabahil",
        "kalanki", "balkhu", "satdobato", "gwarko", "maharajgunj"
    };

    int idx = 0;
    for (const char* id : signalChowkIds) {
        if (!HasLandmark(id)) continue;
        Vector2 c = GetLandmarkPos(id);

        // Detect primary highway orientation passing through this chowk
        Vector2 prim{1.0f, 0.0f};
        float bestScore = -1.0f;
        for (const auto& r : roads_) {
            if (r.kind != "main" && r.kind != "secondary") continue;
            for (size_t i = 0; i + 1 < r.points.size(); ++i) {
                Vector2 cp = ClosestPointOnSegment(c, r.points[i], r.points[i + 1]);
                float d = std::hypot(cp.x - c.x, cp.y - c.y);
                if (d < 24.0f) {
                    float dx = r.points[i + 1].x - r.points[i].x;
                    float dz = r.points[i + 1].y - r.points[i].y;
                    float len = std::hypot(dx, dz);
                    if (len > 4.0f) {
                        float score = r.width * 2.0f - d;
                        if (score > bestScore) {
                            bestScore = score;
                            prim = {dx / len, dz / len};
                        }
                    }
                }
            }
        }
        // Perpendicular cross-street axis
        Vector2 cross{-prim.y, prim.x};

        TrafficSignalJunction junc;
        junc.center = c;
        junc.phaseOffset = static_cast<float>((idx * 7) % 32);
        junc.primaryAxis = prim;

        // Place 4 cantilever signal poles on the 4 footpath corners outside the zebra crossings!
        // Each pole sits on the left-hand-drive sidewalk and cantilevers over the approaching carriageway.
        const float cornerAlong = 16.5f;
        const float cornerSide = 14.5f;
        const float armReach = 5.4f;

        auto addPole = [&](Vector2 approachDir, Vector2 sideDir, int group) {
            // Vehicles travel along approachDir toward center, so stop line is at (-approachDir * cornerAlong).
            // Left-hand side of approaching traffic is (-approachDir.y, approachDir.x) or +sideDir.
            Vector2 base{
                c.x - approachDir.x * cornerAlong + sideDir.x * cornerSide,
                c.y - approachDir.y * cornerAlong + sideDir.y * cornerSide
            };
            Vector2 head{
                base.x - sideDir.x * armReach,
                base.y - sideDir.y * armReach
            };
            junc.poles.push_back({base, head, approachDir, group});
        };

        // Primary corridor (both directions -> axisGroup 0)
        addPole(prim, cross, 0);
        addPole({-prim.x, -prim.y}, {-cross.x, -cross.y}, 0);
        // Cross street (both directions -> axisGroup 1)
        addPole(cross, {-prim.x, -prim.y}, 1);
        addPole({-cross.x, -cross.y}, prim, 1);

        trafficSignals_.push_back(std::move(junc));
        ++idx;
    }

    std::cout << "[CityMap] Installed live 3-aspect cycling Traffic Signals at "
              << trafficSignals_.size() << " major Kathmandu chowks.\n";
}

int CityMap::GetSignalState(int junctionIdx, int axisGroup, float timeSec) const {
    if (junctionIdx < 0 || junctionIdx >= static_cast<int>(trafficSignals_.size())) return 0;
    const float cycle = 32.0f;
    float t = std::fmod(std::max(0.0f, timeSec) + trafficSignals_[junctionIdx].phaseOffset, cycle);
    if (axisGroup == 0) {
        if (t < 13.0f) return 0; // Green
        if (t < 15.5f) return 1; // Amber
        return 2;                // Red
    } else {
        if (t < 16.0f) return 2; // Red
        if (t < 29.0f) return 0; // Green
        if (t < 31.5f) return 1; // Amber
        return 2;                // Red (all-red safety clearance)
    }
}

bool CityMap::IsRedLightAhead(const Vector2& pos, float ux, float uz, float timeSec) const {
    for (int ji = 0; ji < static_cast<int>(trafficSignals_.size()); ++ji) {
        const auto& junc = trafficSignals_[ji];
        float dx = junc.center.x - pos.x;
        float dz = junc.center.y - pos.y;
        float dSq = dx * dx + dz * dz;
        if (dSq > 34.0f * 34.0f) continue;

        // Signed distance ahead along vehicle travel vector (ux, uz) to junction center
        float ahead = dx * ux + dz * uz;
        if (ahead < 13.5f || ahead > 27.5f) continue; // Only stop cleanly before the zebra stop-line!

        // Lateral distance from junction center
        float lat = std::abs(-uz * dx + ux * dz);
        if (lat > 13.5f) continue;

        float align = std::abs(ux * junc.primaryAxis.x + uz * junc.primaryAxis.y);
        int group = (align >= 0.65f) ? 0 : 1;
        int state = GetSignalState(ji, group, timeSec);
        if (state != 0) { // Red or Amber -> hold at stop line!
            return true;
        }
    }
    return false;
}

void CityMap::BuildAtmosphereProps() {
    // 1. Oriented highway streetlamps + tangled Kathmandu overhead electric cables across Ring Road!
    for (const auto& r : roads_) {
        if (r.kind != "main" && r.kind != "secondary") continue;
        float accum = 0.0f;
        bool hasPrevPole = false;
        Vector2 prevPole{0, 0};

        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            float dx = b.x - a.x;
            float dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 1.0f) continue;
            float nx = -dz / len;
            float nz = dx / len;
            accum += len;
            if (accum >= 42.0f && streetLamps_.size() < 2800) {
                accum = 0.0f;
                Vector2 lampPos{b.x + nx * (r.width * 0.55f + 1.15f),
                                b.y + nz * (r.width * 0.55f + 1.15f)};
                float yaw = std::atan2(nz, -nx) * RAD2DEG;
                streetLamps_.push_back({lampPos, yaw});

                // Iconic sagging Kathmandu overhead power & fiber cable bundles between poles!
                if (hasPrevPole && overheadWires_.size() < 2200) {
                    float span = std::hypot(lampPos.x - prevPole.x, lampPos.y - prevPole.y);
                    if (span > 16.0f && span < 60.0f) {
                        overheadWires_.push_back({
                            {prevPole.x, GetTerrainHeight(prevPole.x, prevPole.y) + 5.75f, prevPole.y},
                            {lampPos.x, GetTerrainHeight(lampPos.x, lampPos.y) + 5.75f, lampPos.y},
                        });
                    }
                }
                prevPole = lampPos;
                hasPrevPole = true;
            }
        }
    }

    // 2. Swaying Tibetan/Nepali Prayer Flag lines across Kathmandu heritage & bazaar hubs!
    const char* flagHubIds[] = {
        "baneshwor_chowk", "maitighar", "durbar_marg", "thamel",
        "asan", "basantapur", "dharahara", "patan_durbar",
        "boudhanath", "swayambhunath", "pashupatinath"
    };
    std::vector<Vector2> flagHubs;
    for (const char* id : flagHubIds) {
        if (HasLandmark(id)) flagHubs.push_back(GetLandmarkPos(id));
    }

    for (const auto& r : roads_) {
        if (r.points.size() < 2) continue;
        for (size_t i = 0; i + 1 < r.points.size(); i += 2) {
            if (prayerFlags_.size() >= 260) break;
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
            bool nearHub = false;
            for (const auto& hPos : flagHubs) {
                if (std::hypot(mid.x - hPos.x, mid.y - hPos.y) < 185.0f) {
                    nearHub = true;
                    break;
                }
            }
            if (!nearHub) continue;

            float dx = b.x - a.x;
            float dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 2.0f) continue;
            float nx = -dz / len;
            float nz = dx / len;
            float span = r.width * 0.68f + 2.4f;
            float h = 6.7f + static_cast<float>(prayerFlags_.size() % 3) * 0.75f;
            float ax = mid.x - nx * span, az = mid.y - nz * span;
            float bx = mid.x + nx * span, bz = mid.y + nz * span;
            prayerFlags_.push_back({
                {ax, GetTerrainHeight(ax, az) + h, az},
                {bx, GetTerrainHeight(bx, bz) + h, bz},
            });
        }
    }

    // 3. Sculpted trees around parks + royal gardens & Swayambhu hillside woods
    for (const auto& park : parks_) {
        if (park.points.empty()) continue;
        Vector2 c{0, 0};
        for (const auto& pt : park.points) { c.x += pt.x; c.y += pt.y; }
        c.x /= park.points.size();
        c.y /= park.points.size();
        for (size_t i = 0; i < park.points.size() && parkTrees_.size() < 420; i += 2) {
            Vector2 p = park.points[i];
            parkTrees_.push_back({p.x + (c.x - p.x) * 0.28f, p.y + (c.y - p.y) * 0.28f});
        }
    }

    struct GardenDef { const char* id; float radius; int count; };
    const GardenDef gardens[] = {
        {"singha_durbar", 52.0f, 14},
        {"narayanhiti", 48.0f, 14},
        {"swayambhunath", 36.0f, 20},
        {"swayambhunath", 58.0f, 24},
        {"boudhanath", 46.0f, 14},
        {"dharahara", 24.0f, 10},
        {"pashupatinath", 34.0f, 16},
    };
    for (const auto& g : gardens) {
        if (!HasLandmark(g.id)) continue;
        Vector2 center = GetLandmarkPos(g.id);
        bool isSingha = (std::strcmp(g.id, "singha_durbar") == 0);
        for (int t = 0; t < g.count; ++t) {
            float ang = static_cast<float>(t) * (2.0f * PI / static_cast<float>(g.count));
            // Keep Singha Durbar's south Main Gate plaza & guard line completely clear!
            if (isSingha && std::sin(ang) > 0.30f) continue;
            parkTrees_.push_back({
                center.x + std::cos(ang) * g.radius,
                center.y + std::sin(ang) * g.radius,
            });
        }
    }

    // BICC / Sansad Bhawan landscaped compound trees (perimeter ring inset 7m + scattered lawn trees)
    if (biccCompound_.size() >= 4) {
        Vector2 sansadPos = HasLandmark("sansad_bhawan") ? GetLandmarkPos("sansad_bhawan") : Vector2{102.0f, -58.0f};
        Vector2 driveA{82.6f, 20.6f};
        Vector2 driveB{95.5f, -31.8f};
        Vector2 polyCenter{0.0f, 0.0f};
        for (const auto& pt : biccCompound_) { polyCenter.x += pt.x; polyCenter.y += pt.y; }
        polyCenter.x /= static_cast<float>(biccCompound_.size());
        polyCenter.y /= static_cast<float>(biccCompound_.size());

        auto tryAddBiccTree = [&](Vector2 p) {
            if (!PointInPolygon(p, biccCompound_)) return;
            if (std::hypot(p.x - sansadPos.x, p.y - sansadPos.y) < 32.0f) return;
            Vector2 cp = ClosestPointOnSegment(p, driveA, driveB);
            if (std::hypot(p.x - cp.x, p.y - cp.y) < 6.5f) return;
            if (std::hypot(p.x - driveB.x, p.y - driveB.y) < 15.0f) return;
            if (std::hypot(p.x - driveA.x, p.y - driveA.y) < 9.0f) return;
            parkTrees_.push_back(p);
        };

        size_t n = biccCompound_.size();
        for (size_t i = 0; i < n; ++i) {
            Vector2 a = biccCompound_[i];
            Vector2 b = biccCompound_[(i + 1) % n];
            float dx = b.x - a.x;
            float dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 1.0f) continue;
            // Inward normal toward polygon centroid
            float nx = -dz / len;
            float nz = dx / len;
            Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
            if ((polyCenter.x - mid.x) * nx + (polyCenter.y - mid.y) * nz < 0.0f) {
                nx = -nx;
                nz = -nz;
            }
            for (float s = 11.0f; s < len - 8.0f; s += 22.0f) {
                float t = s / len;
                Vector2 p{a.x + dx * t + nx * 7.0f, a.y + dz * t + nz * 7.0f};
                tryAddBiccTree(p);
            }
        }

        // Scattered ornamental trees across the BICC lawns
        int idx = 0;
        for (float x = 12.0f; x <= 186.0f; x += 36.0f) {
            for (float z = -136.0f; z <= 30.0f; z += 36.0f) {
                ++idx;
                if (idx % 2 != 0) continue;
                float jx = static_cast<float>((idx * 17) % 9 - 4);
                float jz = static_cast<float>((idx * 29) % 9 - 4);
                tryAddBiccTree({x + jx, z + jz});
            }
        }
    }
}

void CityMap::BuildProceduralKathmanduFallback() {
    minBounds = {-1200.0f, -1500.0f};
    maxBounds = {500.0f, 400.0f};

    landmarks_ = {
        {"baneshwor_chowk", "New Baneshwor Chowk", {0.0f, 0.0f}},
        {"sansad_bhawan", "Sansad Bhawan (Parliament)", {-40.0f, -110.0f}},
        {"civil_hospital", "Civil Service Hospital", {240.0f, 75.0f}},
        {"maitighar", "Maitighar Mandala", {-480.0f, -240.0f}},
        {"singha_durbar", "Singha Durbar", {-430.0f, -420.0f}},
        {"durbar_marg", "Durbar Marg", {-620.0f, -920.0f}},
        {"narayanhiti", "Narayanhiti Palace", {-600.0f, -1180.0f}},
        {"sajan_garage", "Sajan's Garage (Baneshwor)", {-150.0f, 160.0f}},
    };

    roads_.push_back({"main", "Araniko Highway / Baneshwor", 13.0f,
                      {{380, 120}, {240, 60}, {0, 0}, {-240, -120}, {-480, -240}}});
    roads_.push_back({"main", "Singha Durbar - Durbar Marg", 12.0f,
                      {{-480, -240}, {-540, -480}, {-620, -920}, {-600, -1120}}});
    roads_.push_back({"secondary", "Old Baneshwor - Shankhamul", 9.0f,
                      {{0, -350}, {0, 0}, {-150, 160}, {-150, 320}}});
}

void CityMap::BuildSpatialGrid() {
    grid_.clear();
    for (int i = 0; i < static_cast<int>(buildings_.size()); ++i) {
        const auto& b = buildings_[i];
        int minCX = static_cast<int>(std::floor(b.minBounds.x / kCellSize));
        int maxCX = static_cast<int>(std::floor(b.maxBounds.x / kCellSize));
        int minCZ = static_cast<int>(std::floor(b.minBounds.y / kCellSize));
        int maxCZ = static_cast<int>(std::floor(b.maxBounds.y / kCellSize));
        for (int cx = minCX; cx <= maxCX; ++cx) {
            for (int cz = minCZ; cz <= maxCZ; ++cz) {
                grid_[CellKey(cx, cz)].push_back(i);
            }
        }
    }

    roadSegs_.clear();
    roadGrid_.clear();
    roadSegs_.reserve(roads_.size() * 4);
    for (const auto& r : roads_) {
        if (r.points.size() < 2) continue;
        float halfW = r.width * 0.5f;
        bool isWide = (r.kind == "main" || r.kind == "secondary" || r.kind == "residential");
        float pad = halfW + 3.2f;
        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            if (std::hypot(b.x - a.x, b.y - a.y) < 0.5f) continue;
            int segIdx = static_cast<int>(roadSegs_.size());
            roadSegs_.push_back({a, b, halfW, isWide});

            float minX = std::min(a.x, b.x) - pad;
            float maxX = std::max(a.x, b.x) + pad;
            float minZ = std::min(a.y, b.y) - pad;
            float maxZ = std::max(a.y, b.y) + pad;
            int minCX = static_cast<int>(std::floor(minX / kCellSize));
            int maxCX = static_cast<int>(std::floor(maxX / kCellSize));
            int minCZ = static_cast<int>(std::floor(minZ / kCellSize));
            int maxCZ = static_cast<int>(std::floor(maxZ / kCellSize));
            for (int cx = minCX; cx <= maxCX; ++cx) {
                for (int cz = minCZ; cz <= maxCZ; ++cz) {
                    roadGrid_[CellKey(cx, cz)].push_back(segIdx);
                }
            }
        }
    }
}

void CityMap::BuildBatchedMeshes(const WorldRenderer& renderer) {
    // 0. Subdivided 128x128 Real SRTM Sloped Kathmandu Valley Terrain Mesh (Full 10km x 10km Ring Road!)
    {
        TriBuilder gb;
        const int gridN = 128;
        float x0 = minBounds.x - 450.0f;
        float x1 = maxBounds.x + 450.0f;
        float z0 = minBounds.y - 450.0f;
        float z1 = maxBounds.y + 450.0f;
        float stepX = (x1 - x0) / static_cast<float>(gridN);
        float stepZ = (z1 - z0) / static_cast<float>(gridN);
        Color gCol{146, 142, 136, 255};

        for (int r = 0; r < gridN; ++r) {
            float za = z0 + r * stepZ;
            float zb = z0 + (r + 1) * stepZ;
            for (int c = 0; c < gridN; ++c) {
                float xa = x0 + c * stepX;
                float xb = x0 + (c + 1) * stepX;

                Vector3 p00{xa, GetTerrainHeight(xa, za), za};
                Vector3 p01{xa, GetTerrainHeight(xa, zb), zb};
                Vector3 p11{xb, GetTerrainHeight(xb, zb), zb};
                Vector3 p10{xb, GetTerrainHeight(xb, za), za};
                Vector3 n = GetTerrainNormal((xa + xb) * 0.5f, (za + zb) * 0.5f);

                Vector2 u00{xa / 14.0f, za / 14.0f};
                Vector2 u01{xa / 14.0f, zb / 14.0f};
                Vector2 u11{xb / 14.0f, zb / 14.0f};
                Vector2 u10{xb / 14.0f, za / 14.0f};

                gb.AddQuadUV(p00, p01, p11, p10, u00, u01, u11, u10, n, gCol);
            }
        }
        groundModel_ = gb.FlushToModel(true, renderer);
        hasGround_ = true;
    }

    // Unified 300m x 300m spatial chunk map for roads, parks, walls, shopfronts, roofs & billboards
    struct ChunkBuildData {
        int cx = 0;
        int cz = 0;
        TriBuilder roadBuilder;
        TriBuilder wallBuilder;
        TriBuilder shopBuilder;
        TriBuilder roofBuilder;
        TriBuilder billboardBuilder;
    };
    std::unordered_map<long long, ChunkBuildData> chunkMap;
    auto getChunk = [&](float wx, float wz) -> ChunkBuildData& {
        int cx = static_cast<int>(std::floor(wx / kChunkSize));
        int cz = static_cast<int>(std::floor(wz / kChunkSize));
        long long k = CellKey(cx, cz);
        auto it = chunkMap.find(k);
        if (it == chunkMap.end()) {
            auto& entry = chunkMap[k];
            entry.cx = cx;
            entry.cz = cz;
            return entry;
        }
        return it->second;
    };

    // 1. Parks & Water Polygons -> chunked roadBuilder (conformed to terrain!)
    for (const auto& park : parks_) {
        if (park.points.size() < 3) continue;
        Vector2 c{0, 0};
        for (const auto& p : park.points) { c.x += p.x; c.y += p.y; }
        c.x /= static_cast<float>(park.points.size());
        c.y /= static_cast<float>(park.points.size());
        auto& ch = getChunk(c.x, c.y);

        auto tris = TriangulatePolygon(park.points);
        for (size_t i = 0; i + 2 < tris.size(); i += 3) {
            Vector2 p0 = park.points[tris[i]];
            Vector2 p1 = park.points[tris[i + 1]];
            Vector2 p2 = park.points[tris[i + 2]];
            Vector3 n = GetTerrainNormal((p0.x + p1.x + p2.x) / 3.0f, (p0.y + p1.y + p2.y) / 3.0f);
            ch.roadBuilder.AddTriUV(
                {p0.x, GetTerrainHeight(p0.x, p0.y) + 0.08f, p0.y},
                {p2.x, GetTerrainHeight(p2.x, p2.y) + 0.08f, p2.y},
                {p1.x, GetTerrainHeight(p1.x, p1.y) + 0.08f, p1.y},
                {p0.x * 0.06f, p0.y * 0.06f},
                {p2.x * 0.06f, p2.y * 0.06f},
                {p1.x * 0.06f, p1.y * 0.06f},
                n, Color{62, 114, 58, 255});
        }
    }

    struct RiverPolyRef {
        const AreaPoly* poly;
        float minX, maxX, minZ, maxZ;
    };
    std::vector<RiverPolyRef> riverPolys;
    riverPolys.reserve(64);

    for (const auto& water : waters_) {
        if (water.points.size() < 3) continue;
        Vector2 c{0, 0};
        float mnX = 1e9f, mxX = -1e9f, mnZ = 1e9f, mxZ = -1e9f;
        for (const auto& p : water.points) {
            c.x += p.x; c.y += p.y;
            mnX = std::min(mnX, p.x); mxX = std::max(mxX, p.x);
            mnZ = std::min(mnZ, p.y); mxZ = std::max(mxZ, p.y);
        }
        c.x /= static_cast<float>(water.points.size());
        c.y /= static_cast<float>(water.points.size());

        std::string wLow = water.name;
        for (char& chL : wLow) chL = static_cast<char>(std::tolower(static_cast<unsigned char>(chL)));
        bool isRiver = ((mxX - mnX) > 130.0f || (mxZ - mnZ) > 130.0f ||
                        wLow.find("river") != std::string::npos ||
                        wLow.find("khola") != std::string::npos ||
                        wLow.find("nadi") != std::string::npos ||
                        wLow.find("bagmati") != std::string::npos ||
                        wLow.find("bishnumati") != std::string::npos ||
                        wLow.find("manohara") != std::string::npos ||
                        wLow.find("hanumante") != std::string::npos ||
                        wLow.find("dhobi") != std::string::npos ||
                        wLow.find("balkhu") != std::string::npos ||
                        wLow.find("tukucha") != std::string::npos);
        if (isRiver) {
            riverPolys.push_back({&water, mnX - 4.0f, mxX + 4.0f, mnZ - 4.0f, mxZ + 4.0f});
        }

        Color wCol = isRiver ? Color{42, 114, 146, 255} : Color{48, 128, 158, 255};
        float wYOff = isRiver ? 0.09f : 0.11f;
        auto tris = TriangulatePolygon(water.points);
        for (size_t i = 0; i + 2 < tris.size(); i += 3) {
            Vector2 p0 = water.points[tris[i]];
            Vector2 p1 = water.points[tris[i + 1]];
            Vector2 p2 = water.points[tris[i + 2]];
            float tx = (p0.x + p1.x + p2.x) / 3.0f;
            float tz = (p0.y + p1.y + p2.y) / 3.0f;
            auto& chTri = getChunk(tx, tz);
            Vector3 n = GetTerrainNormal(tx, tz);
            chTri.roofBuilder.AddTriUV(
                {p0.x, GetTerrainHeight(p0.x, p0.y) + wYOff, p0.y},
                {p2.x, GetTerrainHeight(p2.x, p2.y) + wYOff, p2.y},
                {p1.x, GetTerrainHeight(p1.x, p1.y) + wYOff, p1.y},
                {p0.x * 0.04f, p0.y * 0.04f},
                {p2.x * 0.04f, p2.y * 0.04f},
                {p1.x * 0.04f, p1.y * 0.04f},
                n, wCol);
        }
    }

    auto pointOverRiver = [&](Vector2 pt) -> bool {
        for (const auto& rp : riverPolys) {
            if (pt.x < rp.minX || pt.x > rp.maxX || pt.y < rp.minZ || pt.y > rp.maxZ) continue;
            if (PointInPolygon(pt, rp.poly->points)) return true;
        }
        return false;
    };
    const bool hasBijuli = HasLandmark("bijulibazar_bridge");
    const Vector2 bijuliPos = hasBijuli ? GetLandmarkPos("bijulibazar_bridge") : Vector2{0.0f, 0.0f};
    auto heightFnRoad = [&](float x, float z) { return GetTerrainHeight(x, z); };
    int riverBridgeSegs = 0;

    // Helper: ensure roadside billboards stay clear of hero landmark plazas & intersections
    auto isNearHeroPlaza = [&](Vector2 pos) -> bool {
        for (const auto& lc : landmarkColliders_) {
            if (std::hypot(pos.x - lc.pos.x, pos.y - lc.pos.y) < lc.radius + 26.0f) return true;
        }
        return false;
    };

    // 2. Chunked Sloped Roads, Kathmandu Black-and-Yellow Curbs, River Bridges, Lane Dashes & Billboards
    std::vector<Vector2> placedBillboards;
    int billboardCount = 0;

    for (size_t ri = 0; ri < roads_.size(); ++ri) {
        const auto& r = roads_[ri];
        Color roadCol{128, 130, 136, 255};
        float yOff = 0.16f;
        bool dashedCenter = false;
        bool hasCurbs = false;
        bool stripedKathmanduCurb = false;
        if (r.kind == "main") {
            roadCol = Color{118, 120, 126, 255};
            yOff = 0.22f;
            dashedCenter = true;
            hasCurbs = true;
            stripedKathmanduCurb = true;
        } else if (r.kind == "secondary") {
            roadCol = Color{126, 128, 134, 255};
            yOff = 0.19f;
            dashedCenter = true;
            hasCurbs = true;
        } else if (r.kind == "residential") {
            roadCol = Color{144, 140, 134, 255};
            yOff = 0.16f;
        } else if (r.kind == "galli") {
            roadCol = Color{172, 134, 112, 255};
            yOff = 0.13f;
        }

        float halfW = r.width * 0.5f;
        float accumBillDist = 42.0f;

        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            float dx = b.x - a.x;
            float dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 0.25f) continue;

            float ux = dx / len;
            float uz = dz / len;
            float nx = -uz;
            float nz = ux;

            float ext = std::min(halfW * 0.45f, 2.2f);
            Vector2 aExt = {a.x - ux * ext, a.y - uz * ext};
            Vector2 bExt = {b.x + ux * ext, b.y + uz * ext};
            float totalLen = len + 2.0f * ext;

            // Subdivide road ribbon every ~14m so highways hug crests & valley dips cleanly!
            int subSegs = std::max(1, static_cast<int>(std::ceil(totalLen / 14.0f)));
            for (int s = 0; s < subSegs; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(subSegs);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(subSegs);
                Vector2 p0{aExt.x + (bExt.x - aExt.x) * t0, aExt.y + (bExt.y - aExt.y) * t0};
                Vector2 p1{aExt.x + (bExt.x - aExt.x) * t1, aExt.y + (bExt.y - aExt.y) * t1};
                Vector2 pm{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
                auto& ch = getChunk(pm.x, pm.y);

                // Detect river crossing for automatic Kathmandu concrete river bridge!
                bool isRiverBridge = false;
                if (hasCurbs && (!hasBijuli || std::hypot(pm.x - bijuliPos.x, pm.y - bijuliPos.y) > 52.0f)) {
                    isRiverBridge = pointOverRiver(pm) || pointOverRiver(p0) || pointOverRiver(p1);
                }
                float segYOff = isRiverBridge ? (yOff + 0.24f) : yOff;

                float x0L = p0.x - nx * halfW, z0L = p0.y - nz * halfW;
                float x0R = p0.x + nx * halfW, z0R = p0.y + nz * halfW;
                float x1R = p1.x + nx * halfW, z1R = p1.y + nz * halfW;
                float x1L = p1.x - nx * halfW, z1L = p1.y - nz * halfW;

                Vector3 v0{x0L, GetTerrainHeight(x0L, z0L) + segYOff, z0L};
                Vector3 v1{x0R, GetTerrainHeight(x0R, z0R) + segYOff, z0R};
                Vector3 v2{x1R, GetTerrainHeight(x1R, z1R) + segYOff, z1R};
                Vector3 v3{x1L, GetTerrainHeight(x1L, z1L) + segYOff, z1L};
                Vector3 rn = GetTerrainNormal(pm.x, pm.y);

                float u0 = t0 * totalLen * 0.12f;
                float u1 = t1 * totalLen * 0.12f;
                ch.roadBuilder.AddQuadUV(v0, v1, v2, v3,
                                         {0.0f, u0}, {1.0f, u0}, {1.0f, u1}, {0.0f, u1},
                                         rn, roadCol);

                if (isRiverBridge) {
                    ++riverBridgeSegs;
                    const Color concDeck{186, 184, 178, 255};
                    const Color parapetWhite{232, 232, 226, 255};
                    const Color railBlue{48, 108, 168, 255};
                    const Color pierConc{148, 146, 140, 255};
                    for (float side : {-1.0f, 1.0f}) {
                        float pOff = side * (halfW + 0.55f);
                        Vector2 bp0{p0.x + nx * pOff, p0.y + nz * pOff};
                        Vector2 bp1{p1.x + nx * pOff, p1.y + nz * pOff};
                        // Concrete bridge edge beam & white parapet wall + top steel rail
                        AddOrientedSlab(ch.roofBuilder, bp0, bp1, 0.55f, segYOff - 0.55f, segYOff + 0.14f,
                                        concDeck, concDeck, true, heightFnRoad);
                        AddOrientedSlab(ch.roofBuilder, bp0, bp1, 0.22f, segYOff + 0.14f, segYOff + 1.06f,
                                        parapetWhite, parapetWhite, true, heightFnRoad);
                        AddOrientedSlab(ch.roofBuilder, bp0, bp1, 0.14f, segYOff + 1.06f, segYOff + 1.24f,
                                        railBlue, railBlue, true, heightFnRoad);
                        // Concrete river bridge pier descending below water
                        float pierX = pm.x + nx * (side * (halfW * 0.72f));
                        float pierZ = pm.y + nz * (side * (halfW * 0.72f));
                        float pierGy = GetTerrainHeight(pierX, pierZ);
                        ch.roofBuilder.AddBox({pierX, pierGy - 0.75f, pierZ}, {0.95f, 2.2f, 0.95f}, pierConc);
                    }
                }

                // Concrete sidewalks + iconic Kathmandu black-and-yellow curb edge on main roads!
                // Kept strictly below road asphalt (yOff) so crossing streets cleanly cover curbs at intersections!
                if (hasCurbs && !isRiverBridge && len > 2.5f) {
                    float curbW = 1.65f;
                    float cyOff = yOff - 0.045f;
                    Color sidewalkCol{168, 164, 156, 255};
                    for (float side : {-1.0f, 1.0f}) {
                        float inOff = side * halfW;
                        float outOff = side * (halfW + curbW);
                        float sx0 = p0.x + nx * inOff,  sz0 = p0.y + nz * inOff;
                        float sx1 = p0.x + nx * outOff, sz1 = p0.y + nz * outOff;
                        float sx2 = p1.x + nx * outOff, sz2 = p1.y + nz * outOff;
                        float sx3 = p1.x + nx * inOff,  sz3 = p1.y + nz * inOff;
                        Vector3 s0{sx0, GetTerrainHeight(sx0, sz0) + cyOff, sz0};
                        Vector3 s1{sx1, GetTerrainHeight(sx1, sz1) + cyOff, sz1};
                        Vector3 s2{sx2, GetTerrainHeight(sx2, sz2) + cyOff, sz2};
                        Vector3 s3{sx3, GetTerrainHeight(sx3, sz3) + cyOff, sz3};
                        if (side > 0.0f) {
                            ch.roadBuilder.AddQuadUV(s0, s1, s2, s3, {0, u0}, {0.3f, u0}, {0.3f, u1}, {0, u1}, rn, sidewalkCol);
                        } else {
                            ch.roadBuilder.AddQuadUV(s1, s0, s3, s2, {0, u0}, {0.3f, u0}, {0.3f, u1}, {0, u1}, rn, sidewalkCol);
                        }

                        // Signature Kathmandu yellow-and-black painted roadside curb band (below yOff so intersections stay clean!)
                        if (stripedKathmanduCurb) {
                            Color curbCol = ((s + static_cast<int>(i)) % 2 == 0)
                                                ? Color{238, 194, 42, 255}
                                                : Color{32, 34, 38, 255};
                            float cEdge = side * (halfW + 0.36f);
                            float cx1 = p0.x + nx * cEdge, cz1 = p0.y + nz * cEdge;
                            float cx2 = p1.x + nx * cEdge, cz2 = p1.y + nz * cEdge;
                            Vector3 c0{sx0, GetTerrainHeight(sx0, sz0) + cyOff + 0.02f, sz0};
                            Vector3 c1{cx1, GetTerrainHeight(cx1, cz1) + cyOff + 0.02f, cz1};
                            Vector3 c2{cx2, GetTerrainHeight(cx2, cz2) + cyOff + 0.02f, cz2};
                            Vector3 c3{sx3, GetTerrainHeight(sx3, sz3) + cyOff + 0.02f, sz3};
                            if (side > 0.0f) {
                                ch.roadBuilder.AddQuad(c0, c1, c2, c3, rn, curbCol);
                            } else {
                                ch.roadBuilder.AddQuad(c1, c0, c3, c2, rn, curbCol);
                            }
                        }
                    }
                }
            }

            auto& chMid = getChunk((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);

            // Crisp golden center lane dashes conformed to highway elevation!
            if (dashedCenter && len > 6.0f) {
                float dashStep = 8.0f;
                float dashLen = 3.5f;
                float markW = 0.16f;
                for (float d = 1.5f; d + dashLen < len - 1.5f; d += dashStep) {
                    Vector2 p0 = {a.x + ux * d, a.y + uz * d};
                    Vector2 p1 = {a.x + ux * (d + dashLen), a.y + uz * (d + dashLen)};
                    float mx0 = p0.x - nx * markW, mz0 = p0.y - nz * markW;
                    float mx1 = p0.x + nx * markW, mz1 = p0.y + nz * markW;
                    float mx2 = p1.x + nx * markW, mz2 = p1.y + nz * markW;
                    float mx3 = p1.x - nx * markW, mz3 = p1.y - nz * markW;
                    Vector3 m0{mx0, GetTerrainHeight(mx0, mz0) + yOff + 0.04f, mz0};
                    Vector3 m1{mx1, GetTerrainHeight(mx1, mz1) + yOff + 0.04f, mz1};
                    Vector3 m2{mx2, GetTerrainHeight(mx2, mz2) + yOff + 0.04f, mz2};
                    Vector3 m3{mx3, GetTerrainHeight(mx3, mz3) + yOff + 0.04f, mz3};
                    Vector3 mn = GetTerrainNormal((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                    auto& chD = getChunk((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                    chD.roadBuilder.AddQuad(m0, m1, m2, m3, mn, Color{242, 200, 76, 255});
                }
            }

            // Glowing Kathmandu Roadside Commercial Billboards grounded on sloped terrain!
            if (hasCurbs && len > 14.0f && billboardCount < 420) {
                accumBillDist += len;
                if (accumBillDist >= 115.0f) {
                    accumBillDist = 0.0f;
                    float side = ((ri + i) % 2 == 0) ? 1.0f : -1.0f;
                    float midX = (a.x + b.x) * 0.5f + nx * side * (halfW + 3.0f);
                    float midZ = (a.y + b.y) * 0.5f + nz * side * (halfW + 3.0f);
                    Vector2 bPos{midX, midZ};

                    bool tooClose = isNearHeroPlaza(bPos);
                    if (!tooClose) {
                        for (const auto& prev : placedBillboards) {
                            if (std::hypot(prev.x - bPos.x, prev.y - bPos.y) < 75.0f) {
                                tooClose = true;
                                break;
                            }
                        }
                    }

                    if (!tooClose) {
                        placedBillboards.push_back(bPos);
                        float gY = GetTerrainHeight(midX, midZ);
                        chMid.roofBuilder.AddBox({midX, gY + 2.6f, midZ}, {0.36f, 6.8f, 0.36f}, Color{46, 50, 58, 255});
                        chMid.roofBuilder.AddBox({midX, gY + 6.3f, midZ}, {0.32f, 2.75f, 0.32f}, Color{36, 40, 48, 255});

                        float bw = 2.75f;
                        float y0 = gY + 4.95f;
                        float y1 = gY + 7.65f;
                        float tx = nx * side * 0.85f + ux * 0.52f;
                        float tz = nz * side * 0.85f + uz * 0.52f;
                        float tLen = std::hypot(tx, tz);
                        if (tLen > 0.01f) { tx /= tLen; tz /= tLen; }
                        float fnx = -tz;
                        float fnz = tx;

                        int quad = billboardCount % 4;
                        float u0 = (quad % 2 == 0) ? 0.01f : 0.51f;
                        float u1 = (quad % 2 == 0) ? 0.49f : 0.99f;
                        float v0 = (quad < 2) ? 0.01f : 0.51f;
                        float v1 = (quad < 2) ? 0.49f : 0.99f;

                        Vector3 pL0{midX - tx * bw + fnx * 0.14f, y0, midZ - tz * bw + fnz * 0.14f};
                        Vector3 pL1{midX - tx * bw + fnx * 0.14f, y1, midZ - tz * bw + fnz * 0.14f};
                        Vector3 pR1{midX + tx * bw + fnx * 0.14f, y1, midZ + tz * bw + fnz * 0.14f};
                        Vector3 pR0{midX + tx * bw + fnx * 0.14f, y0, midZ + tz * bw + fnz * 0.14f};
                        chMid.billboardBuilder.AddQuadUV(pL0, pL1, pR1, pR0,
                                                         {u1, v1}, {u1, v0}, {u0, v0}, {u0, v1},
                                                         {fnx, 0.0f, fnz}, WHITE);
                        Vector3 bL0{midX + tx * bw - fnx * 0.14f, y0, midZ + tz * bw - fnz * 0.14f};
                        Vector3 bL1{midX + tx * bw - fnx * 0.14f, y1, midZ + tz * bw - fnz * 0.14f};
                        Vector3 bR1{midX - tx * bw - fnx * 0.14f, y1, midZ - tz * bw - fnz * 0.14f};
                        Vector3 bR0{midX - tx * bw - fnx * 0.14f, y0, midZ - tz * bw - fnz * 0.14f};
                        chMid.billboardBuilder.AddQuadUV(bL0, bL1, bR1, bR0,
                                                         {u1, v1}, {u1, v0}, {u0, v0}, {u0, v1},
                                                         {-fnx, 0.0f, -fnz}, WHITE);
                        billboardCount++;
                    }
                }
            }
        }
    }

    auto heightFn = [&](float x, float z) { return GetTerrainHeight(x, z); };

    // 2B. Divided-Highway Raised Black/Yellow Kerbed Medians + Green Hedges!
    {
        const Color kerbBlack{30, 32, 36, 255};
        const Color kerbYellow{238, 194, 42, 255};
        const Color kerbTop{136, 138, 142, 255};
        const Color hedgeSide{48, 108, 44, 255};
        const Color hedgeTop{66, 134, 58, 255};
        int stripeIdx = 0;

        for (const auto& m : medians_) {
            float dx = m.b.x - m.a.x;
            float dz = m.b.y - m.a.y;
            float len = std::hypot(dx, dz);
            if (len < 0.4f) continue;

            int pieces = std::max(1, static_cast<int>(std::round(len / 2.0f)));
            for (int p = 0; p < pieces; ++p) {
                float t0 = static_cast<float>(p) / static_cast<float>(pieces);
                float t1 = static_cast<float>(p + 1) / static_cast<float>(pieces);
                Vector2 pa{m.a.x + dx * t0, m.a.y + dz * t0};
                Vector2 pb{m.a.x + dx * t1, m.a.y + dz * t1};
                auto& chM = getChunk((pa.x + pb.x) * 0.5f, (pa.y + pb.y) * 0.5f);
                Color kCol = ((stripeIdx++) % 2 == 0) ? kerbYellow : kerbBlack;
                AddOrientedSlab(chM.roadBuilder, pa, pb, 0.80f, 0.18f, 0.55f,
                                kCol, kerbTop, (p == 0 || p == pieces - 1), heightFn);
            }
            auto& chH = getChunk((m.a.x + m.b.x) * 0.5f, (m.a.y + m.b.y) * 0.5f);
            AddOrientedSlab(chH.roadBuilder, m.a, m.b, 0.55f, 0.55f, 1.05f,
                            hedgeSide, hedgeTop, true, heightFn);
        }
    }

    // 2C. Painted White Zebra Crossings at Major Kathmandu Chowks!
    {
        struct ApproachRay {
            Vector2 origin;
            float ux, uz;
            float angle;
            float width;
        };
        const Color zebraWhite{236, 236, 232, 255};

        for (const auto& zc : zebraChowks_) {
            std::vector<ApproachRay> rays;
            for (const auto& r : roads_) {
                if (r.kind != "main" && r.kind != "secondary") continue;
                if (r.points.size() < 2) continue;

                // Find closest vertex to chowk centre
                int bestVi = -1;
                float bestD = 20.0f;
                for (int vi = 0; vi < static_cast<int>(r.points.size()); ++vi) {
                    float d = std::hypot(r.points[vi].x - zc.x, r.points[vi].y - zc.y);
                    if (d < bestD) {
                        bestD = d;
                        bestVi = vi;
                    }
                }
                if (bestVi < 0) continue;

                auto tryAddRay = [&](int step) {
                    Vector2 p0 = r.points[bestVi];
                    for (int vi = bestVi + step; vi >= 0 && vi < static_cast<int>(r.points.size()); vi += step) {
                        float dx = r.points[vi].x - p0.x;
                        float dz = r.points[vi].y - p0.y;
                        float d = std::hypot(dx, dz);
                        if (d >= 6.0f) {
                            float ux = dx / d;
                            float uz = dz / d;
                            rays.push_back({p0, ux, uz, std::atan2(uz, ux), r.width});
                            return;
                        }
                    }
                };
                if (bestVi + 1 < static_cast<int>(r.points.size())) tryAddRay(1);
                if (bestVi > 0) tryAddRay(-1);
            }

            // Group parallel approaches (e.g. dual carriageways) within 25 degrees
            std::vector<bool> used(rays.size(), false);
            for (size_t i = 0; i < rays.size(); ++i) {
                if (used[i]) continue;
                used[i] = true;
                std::vector<size_t> grp = {i};
                float sumUx = rays[i].ux;
                float sumUz = rays[i].uz;

                for (size_t j = i + 1; j < rays.size(); ++j) {
                    if (used[j]) continue;
                    float dot = rays[i].ux * rays[j].ux + rays[i].uz * rays[j].uz;
                    if (dot > 0.906f) { // cos(25 deg) ~= 0.906
                        used[j] = true;
                        grp.push_back(j);
                        sumUx += rays[j].ux;
                        sumUz += rays[j].uz;
                    }
                }

                float uLen = std::hypot(sumUx, sumUz);
                if (uLen < 0.01f) continue;
                float ux = sumUx / uLen;
                float uz = sumUz / uLen;
                float nx = -uz;
                float nz = ux;

                // Compute lateral span across grouped carriageways
                float minLat = 1e9f, maxLat = -1e9f;
                for (size_t idx : grp) {
                    float lat = (rays[idx].origin.x - zc.x) * nx + (rays[idx].origin.y - zc.y) * nz;
                    float hw = rays[idx].width * 0.45f;
                    minLat = std::min(minLat, lat - hw);
                    maxLat = std::max(maxLat, lat + hw);
                }
                minLat = std::max(minLat, -14.0f);
                maxLat = std::min(maxLat, 14.0f);
                if (maxLat - minLat < 2.2f) continue;

                const float outDist = 14.5f;
                const float stripeHalfLen = 1.5f; // 3.0m long along road
                const float stripeHalfW = 0.25f;  // 0.5m wide across road

                for (float lat = minLat + 0.6f; lat <= maxLat - 0.6f; lat += 1.0f) {
                    Vector2 sm{zc.x + ux * outDist + nx * lat, zc.y + uz * outDist + nz * lat};
                    // Verify stripe sits on one of the group's carriageways (don't paint over median!)
                    bool onAsphalt = false;
                    for (size_t idx : grp) {
                        float rLat = (rays[idx].origin.x - zc.x) * nx + (rays[idx].origin.y - zc.y) * nz;
                        if (std::abs(lat - rLat) <= rays[idx].width * 0.44f) {
                            onAsphalt = true;
                            break;
                        }
                    }
                    if (!onAsphalt) continue;

                    Vector2 c0{sm.x - ux * stripeHalfLen - nx * stripeHalfW, sm.y - uz * stripeHalfLen - nz * stripeHalfW};
                    Vector2 c1{sm.x - ux * stripeHalfLen + nx * stripeHalfW, sm.y - uz * stripeHalfLen + nz * stripeHalfW};
                    Vector2 c2{sm.x + ux * stripeHalfLen + nx * stripeHalfW, sm.y + uz * stripeHalfLen + nz * stripeHalfW};
                    Vector2 c3{sm.x + ux * stripeHalfLen - nx * stripeHalfW, sm.y + uz * stripeHalfLen - nz * stripeHalfW};

                    auto& chZ = getChunk(sm.x, sm.y);
                    AddQuadFacing(chZ.roadBuilder,
                                  {c0.x, GetTerrainHeight(c0.x, c0.y) + 0.275f, c0.y},
                                  {c1.x, GetTerrainHeight(c1.x, c1.y) + 0.275f, c1.y},
                                  {c2.x, GetTerrainHeight(c2.x, c2.y) + 0.275f, c2.y},
                                  {c3.x, GetTerrainHeight(c3.x, c3.y) + 0.275f, c3.y},
                                  {0.0f, 1.0f, 0.0f}, zebraWhite);
                }
            }
        }
    }

    // 2D. BICC / Sansad Bhawan Walled Compound (Mown Green Lawns, Driveway, White/Crimson Railing Wall, South Gate & Nepal Flags!)
    if (biccCompound_.size() >= 4) {
        float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        for (const auto& pt : biccCompound_) {
            minX = std::min(minX, pt.x);
            maxX = std::max(maxX, pt.x);
            minZ = std::min(minZ, pt.y);
            maxZ = std::max(maxZ, pt.y);
        }

        // Mown lawn grid (6m cells)
        const float cell = 6.0f;
        const Color lawnA{84, 146, 66, 255};
        const Color lawnB{74, 132, 58, 255};
        int rowIdx = 0;
        for (float z = minZ; z < maxZ; z += cell, ++rowIdx) {
            for (float x = minX; x < maxX; x += cell) {
                Vector2 mc{x + cell * 0.5f, z + cell * 0.5f};
                if (!PointInPolygon(mc, biccCompound_)) continue;
                auto& chL = getChunk(mc.x, mc.y);
                Color lCol = (rowIdx % 2 == 0) ? lawnA : lawnB;
                AddQuadFacing(chL.roofBuilder,
                              {x, GetTerrainHeight(x, z) + 0.09f, z},
                              {x, GetTerrainHeight(x, z + cell) + 0.09f, z + cell},
                              {x + cell, GetTerrainHeight(x + cell, z + cell) + 0.09f, z + cell},
                              {x + cell, GetTerrainHeight(x + cell, z) + 0.09f, z},
                              {0.0f, 1.0f, 0.0f}, lCol);
            }
        }

        // Ceremonial stone driveway (9m wide) from South Gate to Sansad Bhawan forecourt
        const Vector2 gateTarget{82.6f, 20.6f};
        const Vector2 gatePos = ClosestPointOnSegment(gateTarget, biccCompound_[0], biccCompound_[1]);
        const Vector2 frontPos{95.5f, -31.8f};
        const Color stoneCol{196, 190, 178, 255};
        {
            float dx = frontPos.x - gatePos.x;
            float dz = frontPos.y - gatePos.y;
            float len = std::hypot(dx, dz);
            float ux = dx / len, uz = dz / len;
            float nx = -uz, nz = ux;
            int segs = std::max(1, static_cast<int>(std::ceil(len / 6.0f)));
            for (int s = 0; s < segs; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(segs);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(segs);
                Vector2 p0{gatePos.x + dx * t0, gatePos.y + dz * t0};
                Vector2 p1{gatePos.x + dx * t1, gatePos.y + dz * t1};
                auto& chD = getChunk((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                const float hw = 4.5f;
                Vector2 a0{p0.x - nx * hw, p0.y - nz * hw};
                Vector2 a1{p0.x + nx * hw, p0.y + nz * hw};
                Vector2 a2{p1.x + nx * hw, p1.y + nz * hw};
                Vector2 a3{p1.x - nx * hw, p1.y - nz * hw};
                AddQuadFacing(chD.roofBuilder,
                              {a0.x, GetTerrainHeight(a0.x, a0.y) + 0.12f, a0.y},
                              {a1.x, GetTerrainHeight(a1.x, a1.y) + 0.12f, a1.y},
                              {a2.x, GetTerrainHeight(a2.x, a2.y) + 0.12f, a2.y},
                              {a3.x, GetTerrainHeight(a3.x, a3.y) + 0.12f, a3.y},
                              {0.0f, 1.0f, 0.0f}, stoneCol);
            }
            // Ceremonial forecourt apron in front of Parliament steps (30m x 16m)
            auto& chF = getChunk(frontPos.x, frontPos.y);
            const float fW = 15.0f, fD = 8.0f;
            Vector2 f0{frontPos.x - nx * fW - ux * fD, frontPos.y - nz * fW - uz * fD};
            Vector2 f1{frontPos.x + nx * fW - ux * fD, frontPos.y + nz * fW - uz * fD};
            Vector2 f2{frontPos.x + nx * fW + ux * fD, frontPos.y + nz * fW + uz * fD};
            Vector2 f3{frontPos.x - nx * fW + ux * fD, frontPos.y - nz * fW + uz * fD};
            AddQuadFacing(chF.roofBuilder,
                          {f0.x, GetTerrainHeight(f0.x, f0.y) + 0.13f, f0.y},
                          {f1.x, GetTerrainHeight(f1.x, f1.y) + 0.13f, f1.y},
                          {f2.x, GetTerrainHeight(f2.x, f2.y) + 0.13f, f2.y},
                          {f3.x, GetTerrainHeight(f3.x, f3.y) + 0.13f, f3.y},
                          {0.0f, 1.0f, 0.0f}, stoneCol);
        }

        // Perimeter Walls: South (edge 0) & West (edge 3) = white plinth + crimson cap + iron railings; North & East = solid white
        const Color wallWhite{238, 236, 230, 255};
        const Color wallCrimson{168, 28, 40, 255};
        const Color ironDark{38, 42, 48, 255};

        auto buildWallSpan = [&](Vector2 a, Vector2 b, bool withRailing) {
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 0.5f) return;
            float ux = dx / len, uz = dz / len;
            int segs = std::max(1, static_cast<int>(std::ceil(len / 12.0f)));
            for (int s = 0; s < segs; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(segs);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(segs);
                Vector2 p0{a.x + dx * t0, a.y + dz * t0};
                Vector2 p1{a.x + dx * t1, a.y + dz * t1};
                auto& chW = getChunk((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                if (withRailing) {
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.24f, -0.20f, 1.10f, wallWhite, wallWhite, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.28f, 1.10f, 1.24f, wallCrimson, wallCrimson, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.05f, 2.12f, 2.22f, ironDark, ironDark, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.04f, 1.62f, 1.69f, ironDark, ironDark, true, heightFn);
                } else {
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.24f, -0.20f, 2.20f, wallWhite, wallWhite, true, heightFn);
                }
            }
            if (withRailing) {
                for (float d = 0.6f; d < len - 0.3f; d += 0.6f) {
                    Vector2 p{a.x + ux * d, a.y + uz * d};
                    auto& chP = getChunk(p.x, p.y);
                    float gy = GetTerrainHeight(p.x, p.y);
                    chP.roofBuilder.AddBox({p.x, gy + 1.68f, p.y}, {0.06f, 0.94f, 0.06f}, ironDark);
                }
            }
        };

        // Edge 0 (South wall along Araniko Highway) split around 10m South Gate gap
        {
            Vector2 sA = biccCompound_[0];
            Vector2 sB = biccCompound_[1];
            float dx = sB.x - sA.x, dz = sB.y - sA.y;
            float len = std::hypot(dx, dz);
            float ux = dx / len, uz = dz / len;
            Vector2 gL{gatePos.x - ux * 5.0f, gatePos.y - uz * 5.0f};
            Vector2 gR{gatePos.x + ux * 5.0f, gatePos.y + uz * 5.0f};
            buildWallSpan(sA, gL, true);
            buildWallSpan(gR, sB, true);

            // Ceremonial South Gate Pillars & Arch Beam
            auto& chG = getChunk(gatePos.x, gatePos.y);
            for (Vector2 gp : {gL, gR}) {
                float gy = GetTerrainHeight(gp.x, gp.y);
                chG.roofBuilder.AddBox({gp.x, gy + 2.25f, gp.y}, {1.35f, 4.7f, 1.35f}, wallWhite);
                chG.roofBuilder.AddBox({gp.x, gy + 4.75f, gp.y}, {1.55f, 0.36f, 1.55f}, wallCrimson);
            }
            AddOrientedSlab(chG.roofBuilder, gL, gR, 0.50f, 4.25f, 4.88f, wallWhite, wallCrimson, true, heightFn);
            AddOrientedSlab(chG.roofBuilder, gL, gR, 0.56f, 4.88f, 5.06f, wallCrimson, wallCrimson, true, heightFn);
        }
        // Edge 1 (East) & Edge 2 (North) solid white walls
        buildWallSpan(biccCompound_[1], biccCompound_[2], false);
        buildWallSpan(biccCompound_[2], biccCompound_[3], false);
        // Edge 3 (West along New Baneshwor Road) white/crimson + iron railings
        buildWallSpan(biccCompound_[3], biccCompound_[0], true);

        // 3 Flagpoles with Nepal's iconic double-pennant flag!
        const Vector2 flagSpots[3] = {
            {frontPos.x - 12.0f, frontPos.y + 4.0f},
            {frontPos.x + 12.0f, frontPos.y + 9.5f},
            {gatePos.x + 10.0f, gatePos.y - 4.0f},
        };
        const Color nepalCrimson{220, 20, 60, 255};
        const Color nepalBlue{0, 56, 147, 255};
        for (const auto& fp : flagSpots) {
            auto& chFl = getChunk(fp.x, fp.y);
            float gy = GetTerrainHeight(fp.x, fp.y);
            chFl.roofBuilder.AddBox({fp.x, gy + 4.8f, fp.y}, {0.14f, 9.6f, 0.14f}, Color{226, 228, 232, 255});
            chFl.roofBuilder.AddBox({fp.x, gy + 9.7f, fp.y}, {0.26f, 0.26f, 0.26f}, Color{240, 198, 52, 255});

            // Double-sided crimson inner pennants + deep blue border backing
            auto addDoubleTri = [&](Vector3 a, Vector3 b, Vector3 c, Color col) {
                chFl.roofBuilder.AddTri(a, b, c, {0, 0, 1}, col);
                chFl.roofBuilder.AddTri(a, c, b, {0, 0, -1}, col);
            };
            float fy = gy + 7.2f;
            // Blue border pennants (slightly larger)
            addDoubleTri({fp.x + 0.06f, fy + 2.38f, fp.y},
                         {fp.x + 0.06f, fy + 1.05f, fp.y},
                         {fp.x + 1.85f, fy + 1.05f, fp.y}, nepalBlue);
            addDoubleTri({fp.x + 0.06f, fy + 1.32f, fp.y},
                         {fp.x + 0.06f, fy - 0.06f, fp.y},
                         {fp.x + 1.98f, fy - 0.06f, fp.y}, nepalBlue);
            // Crimson inner pennants (offset slightly on both Z sides)
            for (float zOff : {-0.015f, 0.015f}) {
                addDoubleTri({fp.x + 0.12f, fy + 2.22f, fp.y + zOff},
                             {fp.x + 0.12f, fy + 1.15f, fp.y + zOff},
                             {fp.x + 1.62f, fy + 1.15f, fp.y + zOff}, nepalCrimson);
                addDoubleTri({fp.x + 0.12f, fy + 1.22f, fp.y + zOff},
                             {fp.x + 0.12f, fy + 0.06f, fp.y + zOff},
                             {fp.x + 1.74f, fy + 0.06f, fp.y + zOff}, nepalCrimson);
            }
        }
    }

    // 2E. Tribhuvan International Airport (TIA) Runway 02/20, Terminal Apron, Taxiways & Koteshwor Approach Lights!
    if (HasLandmark("airport")) {
        const Vector2 tiaPos = GetLandmarkPos("airport");
        // Runway 02/20 bearing NNE: ux = 0.382, uz = -0.924; airside ESE normal: nx = 0.924, nz = 0.382
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};
        const float rwyMinS = -1240.0f; // Runway 02 threshold right near Koteshwor / Tinkune!
        const float rwyMaxS = 760.0f;   // Runway 20 north threshold
        const float rwyHalfW = 22.5f;   // 45m wide international runway
        const Color rwyAsphalt{72, 74, 80, 255};
        const Color rwyShoulder{96, 98, 102, 255};
        const Color rwyWhite{242, 244, 246, 255};
        const Color taxiYellow{238, 194, 42, 255};
        const Color apronConc{164, 162, 156, 255};
        const Color grassAirfield{74, 118, 62, 255};

        auto emitStripQuad = [&](TriBuilder& tb, Vector2 center, float s0, float s1, float lat0, float lat1, float yAdd, Color col) {
            Vector2 c0{center.x + rux * s0 + rnx * lat0, center.y + ruz * s0 + rnz * lat0};
            Vector2 c1{center.x + rux * s0 + rnx * lat1, center.y + ruz * s0 + rnz * lat1};
            Vector2 c2{center.x + rux * s1 + rnx * lat1, center.y + ruz * s1 + rnz * lat1};
            Vector2 c3{center.x + rux * s1 + rnx * lat0, center.y + ruz * s1 + rnz * lat0};
            AddQuadFacing(tb,
                          {c0.x, GetTerrainHeight(c0.x, c0.y) + yAdd, c0.y},
                          {c1.x, GetTerrainHeight(c1.x, c1.y) + yAdd, c1.y},
                          {c2.x, GetTerrainHeight(c2.x, c2.y) + yAdd, c2.y},
                          {c3.x, GetTerrainHeight(c3.x, c3.y) + yAdd, c3.y},
                          {0.0f, 1.0f, 0.0f}, col);
        };

        // Airfield grass safety verges + asphalt runway subdivided every 40m
        for (float s = rwyMinS; s < rwyMaxS; s += 40.0f) {
            float sNext = std::min(rwyMaxS, s + 40.0f);
            float sm = 0.5f * (s + sNext);
            auto& chR = getChunk(rwyMid.x + rux * sm, rwyMid.y + ruz * sm);
            emitStripQuad(chR.roofBuilder, rwyMid, s, sNext, -56.0f, 56.0f, 0.14f, grassAirfield);
            emitStripQuad(chR.roadBuilder, rwyMid, s, sNext, -rwyHalfW - 4.5f, rwyHalfW + 4.5f, 0.24f, rwyShoulder);
            emitStripQuad(chR.roadBuilder, rwyMid, s, sNext, -rwyHalfW, rwyHalfW, 0.28f, rwyAsphalt);
            // White runway edge stripes
            emitStripQuad(chR.roadBuilder, rwyMid, s, sNext, -rwyHalfW + 0.6f, -rwyHalfW + 1.5f, 0.32f, rwyWhite);
            emitStripQuad(chR.roadBuilder, rwyMid, s, sNext, rwyHalfW - 1.5f, rwyHalfW - 0.6f, 0.32f, rwyWhite);
            // Centerline dashed white stripes
            emitStripQuad(chR.roadBuilder, rwyMid, s + 6.0f, std::min(sNext, s + 28.0f), -0.65f, 0.65f, 0.32f, rwyWhite);
        }

        // Runway 02 (south) & Runway 20 (north) Threshold Piano Keys & Aiming Point Bars
        for (float threshS : {rwyMinS + 14.0f, rwyMaxS - 44.0f}) {
            auto& chT = getChunk(rwyMid.x + rux * threshS, rwyMid.y + ruz * threshS);
            for (float lat = -17.0f; lat <= 17.5f; lat += 4.2f) {
                if (std::abs(lat) < 1.8f) continue;
                emitStripQuad(chT.roadBuilder, rwyMid, threshS, threshS + 30.0f, lat - 1.0f, lat + 1.0f, 0.33f, rwyWhite);
            }
            float aimS = (threshS < 0.0f) ? (threshS + 115.0f) : (threshS - 115.0f);
            auto& chA = getChunk(rwyMid.x + rux * aimS, rwyMid.y + ruz * aimS);
            emitStripQuad(chA.roadBuilder, rwyMid, aimS, aimS + 42.0f, -13.0f, -7.5f, 0.33f, rwyWhite);
            emitStripQuad(chA.roadBuilder, rwyMid, aimS, aimS + 42.0f, 7.5f, 13.0f, 0.33f, rwyWhite);
        }

        // Terminal Concrete Parking Apron (between TIA Terminal & Runway) + 2 Connecting Taxiways
        for (float s = -120.0f; s < 120.0f; s += 30.0f) {
            auto& chAp = getChunk(rwyMid.x + rux * s - rnx * 85.0f, rwyMid.y + ruz * s - rnz * 85.0f);
            emitStripQuad(chAp.roofBuilder, rwyMid, s, s + 30.0f, -128.0f, -54.0f, 0.25f, apronConc);
            // Yellow taxi lead-in guide line along apron
            emitStripQuad(chAp.roadBuilder, rwyMid, s, s + 30.0f, -86.0f, -84.6f, 0.30f, taxiYellow);
        }
        // Two wide asphalt taxiways linking apron directly onto Runway 02/20
        for (float taxS : {-85.0f, 75.0f}) {
            auto& chTx = getChunk(rwyMid.x + rux * taxS - rnx * 40.0f, rwyMid.y + ruz * taxS - rnz * 40.0f);
            emitStripQuad(chTx.roadBuilder, rwyMid, taxS - 11.0f, taxS + 11.0f, -68.0f, -rwyHalfW, 0.27f, rwyAsphalt);
            emitStripQuad(chTx.roadBuilder, rwyMid, taxS - 0.6f, taxS + 0.6f, -86.0f, -14.0f, 0.31f, taxiYellow);
        }

        // TIA Arrivals Drop-Off Forecourt Plaza & Taxi Pickup Bay (city-side of TIA Terminal!)
        for (float s = -44.0f; s < 44.0f; s += 22.0f) {
            auto& chFc = getChunk(rwyMid.x + rux * s - rnx * 178.0f, rwyMid.y + ruz * s - rnz * 178.0f);
            // Wide asphalt forecourt apron connecting Arrivals Canopy to TIA Access Boulevard
            emitStripQuad(chFc.roadBuilder, rwyMid, s, s + 22.0f, -198.0f, -162.0f, 0.25f, rwyAsphalt);
            // Concrete arrivals sidewalk along canopy columns
            emitStripQuad(chFc.roofBuilder, rwyMid, s, s + 22.0f, -165.0f, -159.0f, 0.31f, apronConc);
            // Yellow taxi pickup bay line & dashed lane divider
            emitStripQuad(chFc.roadBuilder, rwyMid, s + 1.5f, s + 20.5f, -167.6f, -166.7f, 0.29f, taxiYellow);
            emitStripQuad(chFc.roadBuilder, rwyMid, s + 4.0f, s + 16.0f, -180.5f, -179.9f, 0.29f, rwyWhite);
        }

        // Red-and-white Runway 02 Approach Light Gantries stretching south toward Koteshwor!
        for (int k = 1; k <= 6; ++k) {
            float s = rwyMinS - k * 32.0f;
            Vector2 ap{rwyMid.x + rux * s, rwyMid.y + ruz * s};
            auto& chAL = getChunk(ap.x, ap.y);
            float gy = GetTerrainHeight(ap.x, ap.y);
            chAL.roofBuilder.AddBox({ap.x, gy + 1.6f, ap.y}, {0.35f, 3.2f, 0.35f}, Color{226, 46, 42, 255});
            chAL.roofBuilder.AddBox({ap.x, gy + 3.2f, ap.y}, {7.5f, 0.28f, 0.35f}, Color{244, 244, 240, 255});
        }
    }

    // 3. Buildings -> Grounded Realistic Kathmandu Masonry/Concrete Facades, 3D Cornices, Tin Gable Roofs & Solar Heaters!
    const Color wallPalette[8] = {
        Color{176, 98, 74, 255},   // Weathered Newari terracotta red brick
        Color{208, 198, 180, 255}, // Sun-weathered Kathmandu stone-cream plaster
        Color{202, 172, 122, 255}, // Muted Nepali ochre plaster
        Color{188, 144, 134, 255}, // Dusty rose-terracotta concrete
        Color{164, 178, 170, 255}, // Weathered sage-grey plaster
        Color{156, 172, 186, 255}, // Muted slate-blue Kathmandu concrete
        Color{196, 192, 184, 255}, // Ash-cream urban RCC concrete
        Color{154, 78, 62, 255},   // Deep heritage kiln brick
    };
    const Color baneshworModernPalette[5] = {
        Color{118, 144, 166, 255}, // Modern Baneshwor smoked-glass steel-blue commercial tower
        Color{212, 210, 204, 255}, // Architectural off-white concrete
        Color{204, 196, 180, 255}, // Warm travertine office facade
        Color{170, 96, 76, 255},   // Modern red-brick commercial accents
        Color{152, 156, 162, 255}, // Contemporary slate-grey concrete
    };
    const Color roofPalette[8] = {
        Color{146, 128, 120, 255},
        Color{158, 154, 148, 255},
        Color{154, 142, 124, 255},
        Color{150, 138, 136, 255},
        Color{138, 148, 146, 255},
        Color{136, 146, 154, 255},
        Color{148, 140, 132, 255},
        Color{148, 96, 82, 255},
    };
    const Color tinRoofPalette[3] = {
        Color{142, 56, 52, 255},   // Classic Kathmandu crimson corrugated CGI tin roof
        Color{66, 94, 118, 255},   // Kathmandu slate-blue CGI tin roof
        Color{138, 136, 130, 255}, // Weathered galvanized tin roof
    };
    const Color awningPalette[5] = {
        Color{146, 40, 38, 255},   // Deep maroon Nepali shop fascia
        Color{32, 72, 122, 255},   // Bank / commercial navy
        Color{174, 134, 48, 255},  // Weathered ochre gold
        Color{38, 94, 68, 255},    // Deep forest green
        Color{156, 82, 46, 255},   // Terracotta rust fascia
    };

    const bool hasBaneshwor = HasLandmark("baneshwor_chowk");
    const Vector2 baneshworPos = hasBaneshwor ? GetLandmarkPos("baneshwor_chowk") : Vector2{0.0f, 0.0f};

    for (size_t bi = 0; bi < buildings_.size(); ++bi) {
        const auto& b = buildings_[bi];
        if (b.footprint.size() < 3) continue;
        auto& ch = getChunk(b.center.x, b.center.y);

        float baseY = GetTerrainHeight(b.center.x, b.center.y);
        float minCornerY = baseY;
        for (const auto& pt : b.footprint) {
            minCornerY = std::min(minCornerY, GetTerrainHeight(pt.x, pt.y));
        }
        float skirtY = minCornerY - 4.8f; // Buried concrete plinth skirt so ZERO hillside buildings float!

        bool nearBaneshwor = hasBaneshwor &&
            std::hypot(b.center.x - baneshworPos.x, b.center.y - baneshworPos.y) < 280.0f;

        int palIdx = (b.style == 4) ? 7 : static_cast<int>((bi * 13 + b.style * 3) % 7);
        float tintVar = 0.90f + 0.16f * static_cast<float>((bi * 37) % 10) / 9.0f;
        Color baseWall = nearBaneshwor
            ? ScaleColor(baneshworModernPalette[(bi * 7 + b.style) % 5], tintVar)
            : ScaleColor(wallPalette[palIdx], tintVar);
        Color roofCol = ScaleColor(roofPalette[palIdx], tintVar);
        Color parapetCol = ScaleColor(baseWall, 0.86f);
        Color corniceCol = ScaleColor(baseWall, 0.96f);
        Color plinthCol{98, 94, 88, 255};
        float h = b.height;
        if (nearBaneshwor) {
            h = std::max(h, 9.0f + static_cast<float>(bi % 5) * 2.6f);
        }
        float shopH = std::min(3.4f, h * 0.42f);
        float parapetH = (h > 5.0f) ? 0.72f : 0.34f;

        // ~25% of smaller rectangular residential houses get pitched corrugated CGI tin gable roofs!
        float bwX = b.maxBounds.x - b.minBounds.x;
        float bwZ = b.maxBounds.y - b.minBounds.y;
        bool hasGableTinRoof = (!nearBaneshwor && h < 10.5f && b.footprint.size() == 4 &&
                                (bi % 4 == 1) && bwX > 4.5f && bwZ > 4.5f && bwX < 24.0f && bwZ < 24.0f);

        size_t n = b.footprint.size();
        for (size_t i = 0; i < n; ++i) {
            Vector2 p0 = b.footprint[i];
            Vector2 p1 = b.footprint[(i + 1) % n];
            float dx = p1.x - p0.x;
            float dz = p1.y - p0.y;
            float len = std::hypot(dx, dz);
            if (len < 0.05f) continue;

            Vector3 normal{dz / len, 0.0f, -dx / len};

            // Hillside stone/concrete foundation plinth extending below lowest terrain corner
            ch.roofBuilder.AddQuad(
                {p0.x, skirtY, p0.y},
                {p0.x, baseY + 0.05f, p0.y},
                {p1.x, baseY + 0.05f, p1.y},
                {p1.x, skirtY, p1.y},
                normal, plinthCol
            );

            // Ground-floor textured Nepali rolling shutters, commercial signboards & glazed shops
            float shopU = std::max(0.25f, len / 10.5f);
            ch.shopBuilder.AddQuadUV(
                {p0.x, baseY, p0.y},
                {p0.x, baseY + shopH, p0.y},
                {p1.x, baseY + shopH, p1.y},
                {p1.x, baseY, p1.y},
                {0.0f, 1.0f}, {0.0f, 0.0f}, {shopU, 0.0f}, {shopU, 1.0f},
                normal, Color{234, 230, 224, 255}
            );

            // Grounded projecting commercial fascia / concrete shop overhang beam
            if ((bi + i) % 2 == 0 && len > 4.2f && h > 5.4f) {
                Color signCol = awningPalette[(bi + i) % 5];
                float sy0 = baseY + shopH - 0.38f;
                float sy1 = baseY + shopH + 0.24f;
                float off = 0.24f;
                ch.roofBuilder.AddQuad(
                    {p0.x + normal.x * off, sy0, p0.y + normal.z * off},
                    {p0.x + normal.x * off, sy1, p0.y + normal.z * off},
                    {p1.x + normal.x * off, sy1, p1.y + normal.z * off},
                    {p1.x + normal.x * off, sy0, p1.y + normal.z * off},
                    normal, signCol
                );
            }

            // Upper storeys with realistic weathered Kathmandu concrete/brick & recessed dark windows
            if (h > shopH + 0.2f) {
                float uSpan = std::max(0.25f, len / 12.8f);
                float vSpan = std::max(0.25f, (h - shopH) / 12.8f);
                ch.wallBuilder.AddQuadUV(
                    {p0.x, baseY + shopH, p0.y},
                    {p0.x, baseY + h, p0.y},
                    {p1.x, baseY + h, p1.y},
                    {p1.x, baseY + shopH, p1.y},
                    {0.0f, vSpan}, {0.0f, 0.0f}, {uSpan, 0.0f}, {uSpan, vSpan},
                    normal, baseWall
                );

                // 3D Architectural Relief: projecting RCC floor-slab cornice ledge on taller buildings (GPU-lean!)
                if (h >= 12.0f && len > 5.5f && (bi % 2 == 0)) {
                    const float ledgeOff = 0.28f;
                    float cy = shopH + (h - shopH) * 0.52f;
                    float yLo = baseY + cy;
                    float yHi = baseY + cy + 0.36f;
                    Vector3 a0{p0.x + normal.x * ledgeOff, yLo, p0.y + normal.z * ledgeOff};
                    Vector3 a1{p0.x + normal.x * ledgeOff, yHi, p0.y + normal.z * ledgeOff};
                    Vector3 a2{p1.x + normal.x * ledgeOff, yHi, p1.y + normal.z * ledgeOff};
                    Vector3 a3{p1.x + normal.x * ledgeOff, yLo, p1.y + normal.z * ledgeOff};
                    ch.roofBuilder.AddQuad(a0, a1, a2, a3, normal, corniceCol);
                    ch.roofBuilder.AddQuad(
                        {p0.x, yHi, p0.y}, a1, a2, {p1.x, yHi, p1.y},
                        {0.0f, 1.0f, 0.0f}, corniceCol);
                }
            }

            // 3D Rooftop Parapet Wall rim (skip tall parapet on pitched tin-roof houses)
            float pH = hasGableTinRoof ? 0.26f : parapetH;
            ch.roofBuilder.AddQuad(
                {p0.x, baseY + h, p0.y},
                {p0.x, baseY + h + pH, p0.y},
                {p1.x, baseY + h + pH, p1.y},
                {p1.x, baseY + h, p1.y},
                normal, parapetCol
            );
        }

        if (hasGableTinRoof) {
            // Pitched Corrugated CGI Tin Gable Roof (ridge along the longer pair of opposite edges!)
            const Vector2& q0 = b.footprint[0];
            const Vector2& q1 = b.footprint[1];
            const Vector2& q2 = b.footprint[2];
            const Vector2& q3 = b.footprint[3];
            float d01 = std::hypot(q1.x - q0.x, q1.y - q0.y);
            float d12 = std::hypot(q2.x - q1.x, q2.y - q1.y);
            Vector2 eA0 = (d01 >= d12) ? q0 : q1;
            Vector2 eA1 = (d01 >= d12) ? q1 : q2;
            Vector2 eB0 = (d01 >= d12) ? q3 : q0;
            Vector2 eB1 = (d01 >= d12) ? q2 : q3;

            float eaveY = baseY + h + 0.18f;
            float ridgeH = std::clamp(std::min(d01, d12) * 0.24f, 1.2f, 2.8f);
            Vector3 r0{(eA0.x + eB0.x) * 0.5f, eaveY + ridgeH, (eA0.y + eB0.y) * 0.5f};
            Vector3 r1{(eA1.x + eB1.x) * 0.5f, eaveY + ridgeH, (eA1.y + eB1.y) * 0.5f};
            Color tinCol = ScaleColor(tinRoofPalette[bi % 3], tintVar);
            Color gableCol = ScaleColor(baseWall, 0.90f);

            // Two pitched roof slopes (AddQuadFacing guarantees outward-upward normals!)
            AddQuadFacing(ch.roofBuilder,
                          {eA0.x, eaveY, eA0.y}, {eA1.x, eaveY, eA1.y}, r1, r0,
                          {0.0f, 1.0f, 0.0f}, tinCol);
            AddQuadFacing(ch.roofBuilder,
                          {eB1.x, eaveY, eB1.y}, {eB0.x, eaveY, eB0.y}, r0, r1,
                          {0.0f, 1.0f, 0.0f}, tinCol);
            // Two triangular masonry gable end walls
            ch.roofBuilder.AddTri({eA0.x, eaveY, eA0.y}, r0, {eB0.x, eaveY, eB0.y}, {0, 1, 0}, gableCol);
            ch.roofBuilder.AddTri({eB0.x, eaveY, eB0.y}, r0, {eA0.x, eaveY, eA0.y}, {0, 1, 0}, gableCol);
            ch.roofBuilder.AddTri({eA1.x, eaveY, eA1.y}, r1, {eB1.x, eaveY, eB1.y}, {0, 1, 0}, gableCol);
            ch.roofBuilder.AddTri({eB1.x, eaveY, eB1.y}, r1, {eA1.x, eaveY, eA1.y}, {0, 1, 0}, gableCol);
        } else {
            // Textured flat concrete roof slab
            auto tris = TriangulatePolygon(b.footprint);
            for (size_t i = 0; i + 2 < tris.size(); i += 3) {
                Vector2 p0 = b.footprint[tris[i]];
                Vector2 p1 = b.footprint[tris[i + 1]];
                Vector2 p2 = b.footprint[tris[i + 2]];
                ch.roofBuilder.AddTriUV(
                    {p0.x, baseY + h + 0.03f, p0.y},
                    {p2.x, baseY + h + 0.03f, p2.y},
                    {p1.x, baseY + h + 0.03f, p1.y},
                    {p0.x * 0.12f, p0.y * 0.12f},
                    {p2.x * 0.12f, p2.y * 0.12f},
                    {p1.x * 0.12f, p1.y * 0.12f},
                    {0, 1, 0}, roofCol
                );
            }

            // Iconic Kathmandu rooftop staircase mumty, black Hilltake water tank & solar water heater!
            if (bwX > 5.0f && bwZ > 5.0f) {
                if (bi % 3 == 0) {
                    // Concrete staircase tower (bharyang ghar) + black plastic Hilltake tank on top!
                    ch.roofBuilder.AddBox({b.center.x, baseY + h + 1.15f, b.center.y},
                                          {2.8f, 2.3f, 2.8f}, ScaleColor(baseWall, 0.92f));
                    ch.roofBuilder.AddBox({b.center.x, baseY + h + 3.05f, b.center.y},
                                          {1.45f, 1.55f, 1.45f}, Color{24, 26, 30, 255});
                } else if (bi % 3 == 1) {
                    // Iconic Kathmandu rooftop Solar Water Heater (tilted dark collector + silver insulated cylinder!)
                    ch.roofBuilder.AddBox({b.center.x, baseY + h + 0.72f, b.center.y},
                                          {2.2f, 0.16f, 1.55f}, Color{24, 34, 52, 255});
                    ch.roofBuilder.AddBox({b.center.x, baseY + h + 1.12f, b.center.y - 0.65f},
                                          {2.1f, 0.56f, 0.56f}, Color{208, 212, 218, 255});
                    ch.roofBuilder.AddBox({b.center.x, baseY + h + 0.36f, b.center.y},
                                          {1.9f, 0.72f, 0.14f}, Color{78, 82, 88, 255});
                } else {
                    // Iconic black (or blue) plastic rooftop water tank on steel stand
                    Color tankCol = (bi % 6 == 2) ? Color{24, 26, 30, 255} : Color{36, 94, 158, 255};
                    ch.roofBuilder.AddBox({b.center.x, baseY + h + 0.35f, b.center.y},
                                          {1.65f, 0.70f, 1.65f}, Color{84, 86, 90, 255});
                    ch.roofBuilder.AddBox({b.center.x, baseY + h + 1.50f, b.center.y},
                                          {1.45f, 1.65f, 1.45f}, tankCol);
                }
            }
        }
    }

    // 4. Flush every non-empty spatial chunk into GPU VAOs
    chunks_.reserve(chunkMap.size());
    for (auto& [key, data] : chunkMap) {
        CityChunk chunk;
        chunk.center = {(static_cast<float>(data.cx) + 0.5f) * kChunkSize,
                        (static_cast<float>(data.cz) + 0.5f) * kChunkSize};
        if (data.roadBuilder.TriangleCount() > 0) {
            chunk.roadModel = data.roadBuilder.FlushToModel(true, renderer);
            chunk.hasRoad = true;
        }
        if (data.wallBuilder.TriangleCount() > 0) {
            chunk.wallModel = data.wallBuilder.FlushToModel(true, renderer);
            chunk.hasWall = true;
        }
        if (data.shopBuilder.TriangleCount() > 0) {
            chunk.shopModel = data.shopBuilder.FlushToModel(true, renderer);
            chunk.hasShop = true;
        }
        if (data.roofBuilder.TriangleCount() > 0) {
            chunk.roofModel = data.roofBuilder.FlushToModel(true, renderer);
            chunk.hasRoof = true;
        }
        if (data.billboardBuilder.TriangleCount() > 0) {
            chunk.billboardModel = data.billboardBuilder.FlushToModel(true, renderer);
            chunk.hasBillboard = true;
        }
        if (chunk.hasRoad || chunk.hasWall || chunk.hasShop || chunk.hasRoof || chunk.hasBillboard) {
            chunks_.push_back(std::move(chunk));
        }
    }

    std::cout << "[CityMap] Built " << chunks_.size()
              << " frustum-culled 300m Ring Road chunks (roads + " << riverBridgeSegs
              << " river-bridge spans + realistic buildings + " << billboardCount << " billboards).\n";
    meshesReady_ = true;
}

void CityMap::DrawShadowCasters(const Vector2& focusPos, const GameAssets& assets) const {
    const float shadowCullSq = 210.0f * 210.0f;
    for (auto& ch : chunks_) {
        float dx = ch.center.x - focusPos.x;
        float dz = ch.center.y - focusPos.y;
        if (dx * dx + dz * dz > shadowCullSq) continue;
        if (ch.hasWall) DrawModel(ch.wallModel, {0, 0, 0}, 1.0f, WHITE);
        if (ch.hasShop) DrawModel(ch.shopModel, {0, 0, 0}, 1.0f, WHITE);
    }

    auto castLandmarkId = [&](const Model& mdl, bool ok, const char* id, float scale, float yawDeg, float yBias = 0.14f) {
        if (!ok || !HasLandmark(id)) return;
        Vector2 pos = GetLandmarkPos(id);
        if (std::hypot(pos.x - focusPos.x, pos.y - focusPos.y) > 165.0f) return;
        float gy = GetTerrainHeight(pos.x, pos.y);
        DrawModelEx(mdl, {pos.x, gy + yBias, pos.y}, {0, 1, 0}, yawDeg, {scale, scale, scale}, WHITE);
    };

    castLandmarkId(assets.sansadBhawan, assets.hasSansadBhawan, "sansad_bhawan", 1.05f, -14.0f);
    castLandmarkId(assets.civilHospital, assets.hasCivilHospital, "civil_hospital", 1.0f, -15.0f);
    castLandmarkId(assets.maitigharMandala, assets.hasMaitigharMandala, "maitighar", 1.0f, 0.0f);
    castLandmarkId(assets.singhaDurbar, assets.hasSinghaDurbar, "singha_durbar", 1.05f, -8.0f);
    castLandmarkId(assets.narayanhitiPalace, assets.hasNarayanhitiPalace, "narayanhiti", 1.05f, 4.0f);
    castLandmarkId(assets.dharahara, assets.hasDharahara, "dharahara", 1.15f, 0.0f);
    castLandmarkId(assets.ghantaghar, assets.hasGhantaghar, "ghantaghar", 1.10f, 0.0f);
    castLandmarkId(assets.asanTemple, assets.hasAsanTemple, "asan", 1.05f, 0.0f);
    castLandmarkId(assets.asanTemple, assets.hasAsanTemple, "basantapur", 1.25f, 18.0f);
    castLandmarkId(assets.asanTemple, assets.hasAsanTemple, "patan_durbar", 1.25f, -12.0f);
    castLandmarkId(assets.asanTemple, assets.hasAsanTemple, "pashupatinath", 1.30f, 0.0f);
    castLandmarkId(assets.boudhanath, assets.hasBoudhanath, "boudhanath", 1.0f, 0.0f);
    castLandmarkId(assets.swayambhunath, assets.hasSwayambhunath, "swayambhunath", 1.0f, 0.0f);
    castLandmarkId(assets.thamelArch, assets.hasThamelArch, "durbar_marg", 1.15f, 0.0f);
    castLandmarkId(assets.thamelArch, assets.hasThamelArch, "thamel", 1.15f, 0.0f);
    castLandmarkId(assets.sajanGarage, assets.hasSajanGarage, "sajan_garage", 1.0f, 15.0f);
    castLandmarkId(assets.everestHotel, assets.hasEverestHotel, "everest_hotel", 1.0f, -14.0f, -0.05f);
    castLandmarkId(assets.eyeplexMall, assets.hasEyeplexMall, "eyeplex_mall", 1.0f, -90.0f, -0.05f);
    castLandmarkId(assets.eyeplexMall, assets.hasEyeplexMall, "baneshwor_plaza", 1.0f, 90.0f, -0.05f);
    castLandmarkId(assets.baneshworTrafficBooth, assets.hasBaneshworTrafficBooth, "baneshwor_chowk", 1.0f, -13.6f, 0.16f);
    castLandmarkId(assets.bijulibazarBridge, assets.hasBijulibazarBridge, "bijulibazar_bridge", 1.0f, -28.2f, -0.04f);
    castLandmarkId(assets.kalankiUnderpass, assets.hasKalankiUnderpass, "kalanki_underpass", 1.0f, -3.0f, 0.08f);
    castLandmarkId(assets.tiaTerminal, assets.hasTiaTerminal, "airport", 1.0f, -112.5f, -0.05f);

    if (assets.hasTiaNamasteGate && HasLandmark("airport")) {
        const Vector2 ng{1952.0f, -928.1f};
        if (std::hypot(ng.x - focusPos.x, ng.y - focusPos.y) <= 185.0f) {
            float gy = std::min(GetTerrainHeight(ng.x, ng.y),
                                std::min(GetTerrainHeight(ng.x, ng.y - 8.2f),
                                         GetTerrainHeight(ng.x, ng.y + 8.2f)));
            DrawModelEx(assets.tiaNamasteGate, {ng.x, gy - 0.06f, ng.y}, {0, 1, 0}, 91.13f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    if (assets.hasSansadGuardBooth && !biccCompound_.empty()) {
        Vector2 gp{78.0f, 15.6f};
        if (std::hypot(gp.x - focusPos.x, gp.y - focusPos.y) <= 165.0f) {
            float gy = GetTerrainHeight(gp.x, gp.y);
            DrawModelEx(assets.sansadGuardBooth, {gp.x, gy + 0.10f, gp.y}, {0, 1, 0}, -14.0f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    if (assets.hasBaneshworAkashePul && HasLandmark("akashe_pul")) {
        Vector2 ap = GetLandmarkPos("akashe_pul");
        if (std::hypot(ap.x - focusPos.x, ap.y - focusPos.y) <= 185.0f) {
            float yawRad = -13.6f * DEG2RAD;
            float s = std::sin(yawRad), c = std::cos(yawRad);
            float gy = std::min(GetTerrainHeight(ap.x, ap.y),
                                std::min(GetTerrainHeight(ap.x + 19.0f * s, ap.y + 19.0f * c),
                                         GetTerrainHeight(ap.x - 19.0f * s, ap.y - 19.0f * c)));
            DrawModelEx(assets.baneshworAkashePul, {ap.x, gy - 0.05f, ap.y}, {0, 1, 0}, -13.6f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    if (assets.hasBaneshworAkashePul && HasLandmark("koteshwor_akashe_pul")) {
        Vector2 kp = GetLandmarkPos("koteshwor_akashe_pul");
        if (std::hypot(kp.x - focusPos.x, kp.y - focusPos.y) <= 185.0f) {
            float gy = std::min(GetTerrainHeight(kp.x, kp.y),
                                std::min(GetTerrainHeight(kp.x + 19.0f, kp.y),
                                         GetTerrainHeight(kp.x - 19.0f, kp.y)));
            DrawModelEx(assets.baneshworAkashePul, {kp.x, gy - 0.05f, kp.y}, {0, 1, 0}, 90.0f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    if (assets.hasKtmTree) {
        const float treeSq = 85.0f * 85.0f;
        for (size_t i = 0; i < parkTrees_.size(); ++i) {
            const auto& tr = parkTrees_[i];
            float dx = tr.x - focusPos.x;
            float dz = tr.y - focusPos.y;
            if (dx * dx + dz * dz > treeSq) continue;
            float sc = 0.85f + 0.35f * static_cast<float>(i % 4) / 3.0f;
            float yaw = static_cast<float>((i * 67) % 360);
            float gy = GetTerrainHeight(tr.x, tr.y);
            DrawModelEx(assets.ktmTree, {tr.x, gy + 0.05f, tr.y}, {0, 1, 0}, yaw, {sc, sc, sc}, WHITE);
        }
        for (size_t i = 0; i < medianTrees_.size(); ++i) {
            const auto& tr = medianTrees_[i];
            float dx = tr.x - focusPos.x;
            float dz = tr.y - focusPos.y;
            if (dx * dx + dz * dz > treeSq) continue;
            float sc = 0.56f + 0.12f * static_cast<float>(i % 3) / 2.0f;
            float yaw = static_cast<float>((i * 83) % 360);
            float gy = GetTerrainHeight(tr.x, tr.y);
            DrawModelEx(assets.ktmTree, {tr.x, gy + 0.50f, tr.y}, {0, 1, 0}, yaw, {sc, sc, sc}, WHITE);
        }
    }
    if (assets.hasStreetLamp) {
        const float lampSq = 72.0f * 72.0f;
        for (const auto& sl : streetLamps_) {
            float dx = sl.pos.x - focusPos.x;
            float dz = sl.pos.y - focusPos.y;
            if (dx * dx + dz * dz > lampSq) continue;
            float gy = GetTerrainHeight(sl.pos.x, sl.pos.y);
            DrawModelEx(assets.streetLamp, {sl.pos.x, gy + 0.12f, sl.pos.y}, {0, 1, 0}, sl.yawDeg, {1, 1, 1}, WHITE);
        }
    }
}

void CityMap::Draw(const Vector2& focusPos, const Vector2& camFwdXZ, int cameraMode,
                   bool loadShedding, float timeSec,
                   const GameAssets& assets, const WorldRenderer& renderer,
                   bool suppressAmbientPlane) const {
    const int quality = renderer.GetGraphicsQuality();
    const float chunkCullR = (quality >= 2) ? 560.0f : (quality == 1 ? 420.0f : 310.0f);
    const float chunkCullSq = chunkCullR * chunkCullR;
    const bool useFrustum = (cameraMode < 2);

    // Pre-cull visible 300m chunks ONCE per frame (distance + conservative behind-camera plane!)
    std::vector<size_t> visibleChunks;
    visibleChunks.reserve(24);
    for (size_t i = 0; i < chunks_.size(); ++i) {
        float dx = chunks_[i].center.x - focusPos.x;
        float dz = chunks_[i].center.y - focusPos.y;
        if (dx * dx + dz * dz > chunkCullSq) continue;
        if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -235.0f) continue;
        visibleChunks.push_back(i);
    }

    // 1. Textured Ground (matte urban pavement — wet puddles handled in shader during monsoon)
    renderer.SetMaterialProps(0.88f, 0.10f, 0, false);
    if (hasGround_) {
        if (assets.loaded && groundModel_.materialCount > 0) {
            groundModel_.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets.groundTex;
        }
        DrawModel(groundModel_, {0, 0, 0}, 1.0f, WHITE);
    }

    // 2. Chunked Worn Asphalt Roads + Black/Yellow Curbs + Medians + Zebras + Parks + TIA Runway
    renderer.SetMaterialProps(0.45f, 0.34f, 0, false);
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasRoad) {
            if (assets.loaded && ch.roadModel.materialCount > 0) {
                ch.roadModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets.roadTex;
            }
            DrawModel(ch.roadModel, {0, 0, 0}, 1.0f, WHITE);
        }
    }

    // 3A. Upper Building Walls (grounded Kathmandu concrete/brick + dynamic sunset/night emissive windows)
    Texture2D wallTex = loadShedding ? assets.facadeDarkTex : assets.facadeLitTex;
    renderer.SetMaterialProps(0.76f, 0.14f, loadShedding ? 0 : 1, false);
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasWall) {
            if (assets.loaded && ch.wallModel.materialCount > 0) {
                ch.wallModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = wallTex;
            }
            DrawModel(ch.wallModel, {0, 0, 0}, 1.0f, WHITE);
        }
    }

    // 3B. Ground-Floor Nepali Shopfronts (signboards + corrugated shutters + glazed commercial bays)
    renderer.SetMaterialProps(0.62f, 0.22f, loadShedding ? 0 : 1, false);
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasShop) {
            if (assets.loaded && ch.shopModel.materialCount > 0) {
                ch.shopModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets.shopfrontTex;
            }
            DrawModel(ch.shopModel, {0, 0, 0}, 1.0f, WHITE);
        }
    }

    // 3C. Concrete Rooftops, Cornices, CGI Tin Gable Roofs, River Bridge Parapets, BICC Compound & Solar Heaters
    renderer.SetMaterialProps(0.84f, 0.10f, 0, false);
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasRoof) {
            if (assets.loaded && ch.roofModel.materialCount > 0) {
                ch.roofModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets.roofTex;
            }
            DrawModel(ch.roofModel, {0, 0, 0}, 1.0f, WHITE);
        }
    }

    // 3D. Glowing Backlit Kathmandu Roadside Billboards (emissiveMode = 2!)
    renderer.SetMaterialProps(0.32f, 0.42f, loadShedding ? 0 : 2, false);
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasBillboard) {
            if (assets.loaded && ch.billboardModel.materialCount > 0) {
                ch.billboardModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets.billboardTex;
            }
            DrawModel(ch.billboardModel, {0, 0, 0}, 1.0f, WHITE);
        }
    }

    // 4. Iconic Real Kathmandu Hero Landmarks across the Entire Ring Road!
    bool landmarkEmissive = !loadShedding && (renderer.GetNightFactor() > 0.18f);
    renderer.SetMaterialProps(0.55f, 0.28f, 0, landmarkEmissive);
    auto drawLandmarkId = [&](const Model& mdl, bool ok, const char* id, float scale, float yawDeg, float cullR = 620.0f, float yBias = 0.14f) {
        if (!ok || !HasLandmark(id)) return;
        Vector2 pos = GetLandmarkPos(id);
        float dx = pos.x - focusPos.x;
        float dz = pos.y - focusPos.y;
        if (dx * dx + dz * dz > cullR * cullR) return;
        if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -85.0f) return;
        float gy = GetTerrainHeight(pos.x, pos.y);
        DrawModelEx(mdl, {pos.x, gy + yBias, pos.y}, {0, 1, 0}, yawDeg, {scale, scale, scale}, WHITE);
    };

    drawLandmarkId(assets.sansadBhawan, assets.hasSansadBhawan, "sansad_bhawan", 1.05f, -14.0f, 750.0f);
    drawLandmarkId(assets.civilHospital, assets.hasCivilHospital, "civil_hospital", 1.0f, -15.0f);
    drawLandmarkId(assets.maitigharMandala, assets.hasMaitigharMandala, "maitighar", 1.0f, 0.0f);
    drawLandmarkId(assets.singhaDurbar, assets.hasSinghaDurbar, "singha_durbar", 1.05f, -8.0f);
    drawLandmarkId(assets.narayanhitiPalace, assets.hasNarayanhitiPalace, "narayanhiti", 1.05f, 4.0f);
    drawLandmarkId(assets.dharahara, assets.hasDharahara, "dharahara", 1.15f, 0.0f, 1050.0f);
    drawLandmarkId(assets.ghantaghar, assets.hasGhantaghar, "ghantaghar", 1.10f, 0.0f, 700.0f);
    drawLandmarkId(assets.asanTemple, assets.hasAsanTemple, "asan", 1.05f, 0.0f);
    drawLandmarkId(assets.asanTemple, assets.hasAsanTemple, "basantapur", 1.25f, 18.0f);
    drawLandmarkId(assets.asanTemple, assets.hasAsanTemple, "patan_durbar", 1.25f, -12.0f);
    drawLandmarkId(assets.asanTemple, assets.hasAsanTemple, "pashupatinath", 1.30f, 0.0f);
    drawLandmarkId(assets.boudhanath, assets.hasBoudhanath, "boudhanath", 1.0f, 0.0f, 1050.0f);
    drawLandmarkId(assets.swayambhunath, assets.hasSwayambhunath, "swayambhunath", 1.0f, 0.0f, 1300.0f);
    drawLandmarkId(assets.thamelArch, assets.hasThamelArch, "durbar_marg", 1.15f, 0.0f);
    drawLandmarkId(assets.thamelArch, assets.hasThamelArch, "thamel", 1.15f, 0.0f);
    drawLandmarkId(assets.sajanGarage, assets.hasSajanGarage, "sajan_garage", 1.0f, 15.0f);
    drawLandmarkId(assets.everestHotel, assets.hasEverestHotel, "everest_hotel", 1.0f, -14.0f, 880.0f, -0.05f);
    drawLandmarkId(assets.eyeplexMall, assets.hasEyeplexMall, "eyeplex_mall", 1.0f, -90.0f, 820.0f, -0.05f);
    drawLandmarkId(assets.eyeplexMall, assets.hasEyeplexMall, "baneshwor_plaza", 1.0f, 90.0f, 820.0f, -0.05f);
    drawLandmarkId(assets.baneshworTrafficBooth, assets.hasBaneshworTrafficBooth, "baneshwor_chowk", 1.0f, -13.6f, 440.0f, 0.16f);
    drawLandmarkId(assets.bijulibazarBridge, assets.hasBijulibazarBridge, "bijulibazar_bridge", 1.0f, -28.2f, 750.0f, -0.04f);
    drawLandmarkId(assets.kalankiUnderpass, assets.hasKalankiUnderpass, "kalanki_underpass", 1.0f, -3.0f, 780.0f, 0.08f);
    drawLandmarkId(assets.tiaTerminal, assets.hasTiaTerminal, "airport", 1.0f, -112.5f, 1200.0f, -0.05f);

    // Iconic Tribhuvan International Airport Golden Namaste Gate spanning TIA Airport Access Boulevard!
    if (assets.hasTiaNamasteGate && HasLandmark("airport")) {
        const Vector2 ng{1952.0f, -928.1f};
        float dx = ng.x - focusPos.x, dz = ng.y - focusPos.y;
        if (dx * dx + dz * dz <= 1150.0f * 1150.0f &&
            (!useFrustum || (dx * camFwdXZ.x + dz * camFwdXZ.y) >= -75.0f)) {
            float gy = std::min(GetTerrainHeight(ng.x, ng.y),
                                std::min(GetTerrainHeight(ng.x, ng.y - 8.2f),
                                         GetTerrainHeight(ng.x, ng.y + 8.2f)));
            DrawModelEx(assets.tiaNamasteGate, {ng.x, gy - 0.06f, ng.y}, {0, 1, 0}, 91.13f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    // Sansad Bhawan South Gate Security Sentry Post + Drop Barrier!
    if (assets.hasSansadGuardBooth && !biccCompound_.empty()) {
        Vector2 gp{78.0f, 15.6f};
        float dx = gp.x - focusPos.x, dz = gp.y - focusPos.y;
        if (dx * dx + dz * dz <= 420.0f * 420.0f) {
            float gy = GetTerrainHeight(gp.x, gp.y);
            DrawModelEx(assets.sansadGuardBooth, {gp.x, gy + 0.10f, gp.y}, {0, 1, 0}, -14.0f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    // New Baneshwor Akashe Pul
    if (assets.hasBaneshworAkashePul && HasLandmark("akashe_pul")) {
        Vector2 ap = GetLandmarkPos("akashe_pul");
        float dx = ap.x - focusPos.x;
        float dz = ap.y - focusPos.y;
        if (dx * dx + dz * dz <= 680.0f * 680.0f &&
            (!useFrustum || (dx * camFwdXZ.x + dz * camFwdXZ.y) >= -85.0f)) {
            float yawRad = -13.6f * DEG2RAD;
            float s = std::sin(yawRad), c = std::cos(yawRad);
            float gy = std::min(GetTerrainHeight(ap.x, ap.y),
                                std::min(GetTerrainHeight(ap.x + 19.0f * s, ap.y + 19.0f * c),
                                         GetTerrainHeight(ap.x - 19.0f * s, ap.y - 19.0f * c)));
            DrawModelEx(assets.baneshworAkashePul, {ap.x, gy - 0.05f, ap.y}, {0, 1, 0}, -13.6f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    // Koteshwor Akashe Pul (pedestrian overbridge across N-S Ring Road!)
    if (assets.hasBaneshworAkashePul && HasLandmark("koteshwor_akashe_pul")) {
        Vector2 kp = GetLandmarkPos("koteshwor_akashe_pul");
        float dx = kp.x - focusPos.x;
        float dz = kp.y - focusPos.y;
        if (dx * dx + dz * dz <= 680.0f * 680.0f &&
            (!useFrustum || (dx * camFwdXZ.x + dz * camFwdXZ.y) >= -85.0f)) {
            float gy = std::min(GetTerrainHeight(kp.x, kp.y),
                                std::min(GetTerrainHeight(kp.x + 19.0f, kp.y),
                                         GetTerrainHeight(kp.x - 19.0f, kp.y)));
            DrawModelEx(assets.baneshworAkashePul, {kp.x, gy - 0.05f, kp.y}, {0, 1, 0}, 90.0f, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }

    // TIA Parked Nepal Airlines Jetliners (on Terminal Apron) + Live Animated Landing/Takeoff Jet over Koteshwor!
    if (assets.hasNepalPlane && HasLandmark("airport")) {
        const Vector2 tiaPos = GetLandmarkPos("airport");
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};

        // 2 Parked Nepal Airlines Jetliners on the concrete apron beside TIA Terminal
        for (float parkS : {-42.0f, 36.0f}) {
            Vector2 pp{rwyMid.x + rux * parkS - rnx * 88.0f, rwyMid.y + ruz * parkS - rnz * 88.0f};
            if (std::hypot(pp.x - focusPos.x, pp.y - focusPos.y) <= 1150.0f) {
                float gy = GetTerrainHeight(pp.x, pp.y);
                DrawModelEx(assets.nepalPlane, {pp.x, gy + 0.25f, pp.y}, {0, 1, 0}, 67.5f, {1.0f, 1.0f, 1.0f}, WHITE);
            }
        }

        // 1 Live Animated Nepal Airlines Jetliner gliding low over Koteshwor onto TIA Runway 02 & climbing out!
        if (!suppressAmbientPlane) {
            const float cycle = 42.0f;
            float ph = std::fmod(std::max(0.0f, timeSec) + 8.0f, cycle) / cycle; // 0..1
            float sPos = -2250.0f + ph * 3400.0f; // Approaches from Koteshwor -> Runway 02 -> climbs out north
            float agl = 0.30f;
            if (sPos < -1120.0f) {
                // Descending final approach glide slope right over Koteshwor Chowk!
                float t = (-1120.0f - sPos) / 1130.0f;
                agl = 0.30f + t * 56.0f;
            } else if (sPos > 140.0f) {
                // Climbing out past TIA Terminal toward Pashupati / Boudha!
                float t = (sPos - 140.0f) / 1010.0f;
                agl = 0.30f + t * t * 88.0f;
            }
            Vector2 fp{rwyMid.x + rux * sPos, rwyMid.y + ruz * sPos};
            if (std::hypot(fp.x - focusPos.x, fp.y - focusPos.y) <= 1850.0f) {
                float gy = GetTerrainHeight(fp.x, fp.y);
                DrawModelEx(assets.nepalPlane, {fp.x, gy + agl, fp.y}, {0, 1, 0}, 157.5f, {1.05f, 1.05f, 1.05f}, WHITE);
            }
        }

        // TIA Runway 02 Live Aviation Lighting: PAPI (2 White / 2 Red on-glideslope), Edge Lights & Animated Windsock
        if (std::hypot(rwyMid.x - focusPos.x, rwyMid.y - focusPos.y) <= 1050.0f) {
            auto rwyPt = [&](float s, float lat) -> Vector2 {
                return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
            };

            // 1. Animated Orange-and-White Airport Windsock on white mast between Runway 02 and Terminal Apron
            {
                Vector2 wp = rwyPt(-62.0f, -40.5f);
                float wgy = GetTerrainHeight(wp.x, wp.y);
                DrawCylinder({wp.x, wgy + 0.05f, wp.y}, 0.14f, 0.10f, 7.6f, 8, Color{236, 238, 242, 255});
                float windYaw = 112.0f + std::sin(timeSec * 3.2f) * 9.0f;
                float wrad = windYaw * DEG2RAD;
                float wdx = std::sin(wrad), wdz = std::cos(wrad);
                for (int seg = 0; seg < 5; ++seg) {
                    float t0 = static_cast<float>(seg) * 0.62f;
                    float t1 = t0 + 0.62f;
                    float droop0 = seg * 0.09f + std::sin(timeSec * 5.2f + seg * 0.8f) * 0.06f;
                    float droop1 = (seg + 1) * 0.09f + std::sin(timeSec * 5.2f + (seg + 1) * 0.8f) * 0.06f;
                    Vector3 a{wp.x + wdx * t0, wgy + 7.45f - droop0, wp.y + wdz * t0};
                    Vector3 b{wp.x + wdx * t1, wgy + 7.45f - droop1, wp.y + wdz * t1};
                    float r0 = 0.44f - seg * 0.05f;
                    float r1 = 0.44f - (seg + 1) * 0.05f;
                    Color sockCol = (seg % 2 == 0) ? Color{252, 92, 24, 255} : Color{248, 248, 248, 255};
                    DrawCylinderEx(a, b, r0, r1, 8, sockCol);
                }
            }

            // 2. PAPI (Precision Approach Path Indicator) 4-box array on Runway 02 left verge (2 White + 2 Red = on glideslope!)
            const float papiS = -210.0f;
            const float papiLats[4] = {-29.5f, -33.2f, -36.9f, -40.6f};
            for (int k = 0; k < 4; ++k) {
                Vector2 pp = rwyPt(papiS, papiLats[k]);
                float pgy = GetTerrainHeight(pp.x, pp.y);
                DrawCube({pp.x, pgy + 0.58f, pp.y}, 1.35f, 0.72f, 0.95f, Color{34, 36, 40, 255});
                DrawCube({pp.x, pgy + 0.18f, pp.y}, 0.25f, 0.40f, 0.25f, Color{220, 185, 42, 255});
            }

            // Emissive glowing aviation bulbs (Bloom picks these up cleanly at golden hour / dusk!)
            renderer.SetMaterialProps(0.20f, 0.0f, 0, true);
            for (int k = 0; k < 4; ++k) {
                Vector2 pp = rwyPt(papiS, papiLats[k]);
                float pgy = GetTerrainHeight(pp.x, pp.y);
                Color papiCol = (k < 2) ? Color{255, 250, 224, 255} : Color{255, 44, 36, 255};
                DrawSphere({pp.x - rux * 0.55f, pgy + 0.62f, pp.y - ruz * 0.55f}, 0.42f, papiCol);
            }

            // 3. Runway 02 Edge Lights along both sides (-640m .. +360m) + Green Approach Threshold Bar
            for (float s = -640.0f; s <= 360.0f; s += 50.0f) {
                for (float side : {-24.4f, 24.4f}) {
                    Vector2 lp = rwyPt(s, side);
                    float dx = lp.x - focusPos.x, dz = lp.y - focusPos.y;
                    if (dx * dx + dz * dz > 620.0f * 620.0f) continue;
                    float lgy = GetTerrainHeight(lp.x, lp.y);
                    Color edgeCol = (s > 190.0f) ? Color{255, 198, 52, 255} : Color{255, 246, 206, 255};
                    DrawCylinder({lp.x, lgy + 0.16f, lp.y}, 0.12f, 0.10f, 0.45f, 6, Color{58, 62, 68, 255});
                    DrawSphere({lp.x, lgy + 0.52f, lp.y}, 0.30f, edgeCol);
                }
            }
            // Pulsing white sequenced approach lead-in strobes south of threshold
            float pulsePhase = std::fmod(timeSec * 3.8f, 5.0f);
            for (int k = 0; k < 5; ++k) {
                float s = -340.0f - static_cast<float>(k) * 55.0f;
                Vector2 sp = rwyPt(s, 0.0f);
                float sgy = GetTerrainHeight(sp.x, sp.y);
                bool flash = std::abs(pulsePhase - static_cast<float>(4 - k)) < 0.75f;
                Color c = flash ? Color{255, 255, 248, 255} : Color{230, 198, 132, 255};
                DrawSphere({sp.x, sgy + 0.45f, sp.y}, flash ? 0.52f : 0.24f, c);
            }
            // 5. TIA Namaste Gate warm golden architectural pedestal uplights
            {
                const Vector2 ng{1952.0f, -928.1f};
                float gdx = ng.x - focusPos.x, gdz = ng.y - focusPos.y;
                if (gdx * gdx + gdz * gdz < 450.0f * 450.0f) {
                    float gy = std::min(GetTerrainHeight(ng.x, ng.y),
                                        std::min(GetTerrainHeight(ng.x, ng.y - 8.2f),
                                                 GetTerrainHeight(ng.x, ng.y + 8.2f)));
                    const Color warmGold{255, 218, 128, 255};
                    for (float side : {-7.45f, 7.45f}) {
                        for (float zOff : {-1.18f, 1.18f}) {
                            DrawSphere({ng.x + zOff, gy + 3.05f, ng.y - side}, 0.24f, warmGold);
                        }
                    }
                    // Subtle crowning lotus jewel glint at apex (y = 16.25m)
                    DrawSphere({ng.x, gy + 16.35f, ng.y}, 0.22f, Color{255, 238, 172, 255});
                }
            }
            renderer.SetMaterialProps(0.86f, 0.08f, 0, false);
        }
    }

    // 4B. Live Cycling 3-Aspect Traffic Lights at All 10 Major Kathmandu Chowks!
    {
        const Color poleMetal{52, 56, 64, 255};
        const Color housingDark{26, 28, 34, 255};
        const Color dimRed{68, 22, 22, 255};
        const Color dimAmber{68, 52, 18, 255};
        const Color dimGreen{18, 58, 28, 255};
        const Color litRed{255, 42, 36, 255};
        const Color litAmber{255, 194, 28, 255};
        const Color litGreen{42, 248, 92, 255};

        for (int ji = 0; ji < static_cast<int>(trafficSignals_.size()); ++ji) {
            const auto& junc = trafficSignals_[ji];
            float jdx = junc.center.x - focusPos.x;
            float jdz = junc.center.y - focusPos.y;
            if (jdx * jdx + jdz * jdz > 230.0f * 230.0f) continue;

            for (const auto& pole : junc.poles) {
                float gy = GetTerrainHeight(pole.basePos.x, pole.basePos.y);
                // Vertical galvanized steel pole + cantilever arm reaching over carriageway
                DrawCylinder({pole.basePos.x, gy + 0.05f, pole.basePos.y}, 0.16f, 0.12f, 6.1f, 8, poleMetal);
                Vector3 armA{pole.basePos.x, gy + 5.95f, pole.basePos.y};
                Vector3 armB{pole.headPos.x, gy + 5.95f, pole.headPos.y};
                DrawCylinderEx(armA, armB, 0.11f, 0.09f, 6, poleMetal);

                // 3-Aspect Vertical Signal Head Box overhanging the approach lane
                Vector3 headC{pole.headPos.x, gy + 5.42f, pole.headPos.y};
                DrawCube(headC, 0.48f, 1.38f, 0.48f, housingDark);

                int sigState = loadShedding ? -1 : GetSignalState(ji, pole.axisGroup, timeSec);
                // Top = Red, Middle = Amber, Bottom = Green (visible cleanly from all approach angles!)
                DrawCube({headC.x, headC.y + 0.40f, headC.z}, 0.54f, 0.28f, 0.54f,
                         (sigState == 2) ? litRed : dimRed);
                DrawCube({headC.x, headC.y, headC.z}, 0.54f, 0.28f, 0.54f,
                         (sigState == 1) ? litAmber : dimAmber);
                DrawCube({headC.x, headC.y - 0.40f, headC.z}, 0.54f, 0.28f, 0.54f,
                         (sigState == 0) ? litGreen : dimGreen);
            }
        }
    }

    if (HasLandmark("sajan_garage")) {
        Vector2 garagePos = GetLandmarkPos("sajan_garage");
        if (std::hypot(garagePos.x - focusPos.x, garagePos.y - focusPos.y) < 180.0f) {
            float gy = GetTerrainHeight(garagePos.x, garagePos.y);
            DrawCylinder({garagePos.x, gy + 0.24f, garagePos.y}, 5.0f, 5.0f, 0.06f, 18, Color{40, 215, 130, 95});
            DrawCylinderWires({garagePos.x, gy + 0.30f, garagePos.y}, 5.2f, 5.2f, 0.14f, 18, Color{90, 255, 175, 220});
        }
    }

    // 5. Sculpted Multi-Tier Kathmandu Trees (.glb) — Parks, BICC Lawns & Divided-Highway Medians
    renderer.SetMaterialProps(0.86f, 0.08f, 0, false);
    const float treeR = (quality >= 1) ? 195.0f : 145.0f;
    const float treeDistSq = treeR * treeR;
    for (size_t i = 0; i < parkTrees_.size(); ++i) {
        const auto& tr = parkTrees_[i];
        float dx = tr.x - focusPos.x;
        float dz = tr.y - focusPos.y;
        if (dx * dx + dz * dz > treeDistSq) continue;
        if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -24.0f) continue;
        if (assets.hasKtmTree) {
            float sc = 0.85f + 0.35f * static_cast<float>(i % 4) / 3.0f;
            float yaw = static_cast<float>((i * 67) % 360);
            float gy = GetTerrainHeight(tr.x, tr.y);
            DrawModelEx(assets.ktmTree, {tr.x, gy + 0.05f, tr.y}, {0, 1, 0}, yaw, {sc, sc, sc}, WHITE);
        }
    }
    if (assets.hasKtmTree) {
        for (size_t i = 0; i < medianTrees_.size(); ++i) {
            const auto& tr = medianTrees_[i];
            float dx = tr.x - focusPos.x;
            float dz = tr.y - focusPos.y;
            if (dx * dx + dz * dz > treeDistSq) continue;
            if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -24.0f) continue;
            float sc = 0.56f + 0.12f * static_cast<float>(i % 3) / 2.0f;
            float yaw = static_cast<float>((i * 83) % 360);
            float gy = GetTerrainHeight(tr.x, tr.y);
            DrawModelEx(assets.ktmTree, {tr.x, gy + 0.50f, tr.y}, {0, 1, 0}, yaw, {sc, sc, sc}, WHITE);
        }
    }

    // 6. Sculpted Highway Cobra-Head Streetlamps (bulbs turn ON at dusk/night, OFF in midday or Load-Shedding!)
    bool lampsLit = !loadShedding && (renderer.GetNightFactor() > 0.20f);
    renderer.SetMaterialProps(0.38f, 0.45f, 0, lampsLit);
    const float lightR = (quality >= 1) ? 175.0f : 130.0f;
    const float lightDrawDistSq = lightR * lightR;
    for (const auto& sl : streetLamps_) {
        float dx = sl.pos.x - focusPos.x;
        float dz = sl.pos.y - focusPos.y;
        if (dx * dx + dz * dz > lightDrawDistSq) continue;
        if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -22.0f) continue;
        if (assets.hasStreetLamp) {
            float gy = GetTerrainHeight(sl.pos.x, sl.pos.y);
            DrawModelEx(assets.streetLamp, {sl.pos.x, gy + 0.12f, sl.pos.y}, {0, 1, 0}, sl.yawDeg, {1, 1, 1}, WHITE);
        }
    }

    // 7. Authentic Tangled Kathmandu Overhead Electric Power Wire Bundles (3 sagging catenary strands!)
    if (quality >= 1) {
        const float wireDistSq = 115.0f * 115.0f;
        const Color wireCol{22, 24, 28, 215};
        for (const auto& w : overheadWires_) {
            float mx = (w.a.x + w.b.x) * 0.5f;
            float mz = (w.a.z + w.b.z) * 0.5f;
            float dx = mx - focusPos.x;
            float dz = mz - focusPos.y;
            if (dx * dx + dz * dz > wireDistSq) continue;
            if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -32.0f) continue;

            for (int strand = 0; strand < 3; ++strand) {
                float yOff = static_cast<float>(strand) * 0.24f;
                float sagAmt = 0.65f + static_cast<float>(strand) * 0.22f;
                Vector3 prev{w.a.x, w.a.y - yOff, w.a.z};
                constexpr int kSegs = 4;
                for (int s = 1; s <= kSegs; ++s) {
                    float t = static_cast<float>(s) / static_cast<float>(kSegs);
                    float sag = std::sin(t * PI) * sagAmt;
                    Vector3 cur{
                        w.a.x + (w.b.x - w.a.x) * t,
                        w.a.y - yOff - sag,
                        w.a.z + (w.b.z - w.a.z) * t
                    };
                    DrawLine3D(prev, cur, wireCol);
                    prev = cur;
                }
            }
        }
    }

    // 8. Swaying Nepali / Tibetan Prayer Flags overhead
    const Color flagColors[5] = {
        Color{46, 128, 232, 255},
        Color{242, 240, 232, 255},
        Color{224, 52, 48, 255},
        Color{48, 174, 82, 255},
        Color{248, 206, 48, 255},
    };
    const float flagDistSq = 140.0f * 140.0f;
    for (const auto& line : prayerFlags_) {
        float mx = (line.a.x + line.b.x) * 0.5f;
        float mz = (line.a.z + line.b.z) * 0.5f;
        float dx = mx - focusPos.x;
        float dz = mz - focusPos.y;
        if (dx * dx + dz * dz > flagDistSq) continue;
        if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -25.0f) continue;

        DrawLine3D(line.a, line.b, Color{42, 44, 50, 220});
        const int numFlags = 9;
        for (int f = 1; f < numFlags; ++f) {
            float t = static_cast<float>(f) / static_cast<float>(numFlags);
            float sag = std::sin(t * PI) * 0.85f;
            float sway = std::sin(timeSec * 3.2f + f * 0.8f + mx * 0.1f) * 0.18f;
            Vector3 fp{
                line.a.x + (line.b.x - line.a.x) * t + sway,
                line.a.y - sag - 0.22f,
                line.a.z + (line.b.z - line.a.z) * t + sway * 0.5f,
            };
            Color fc = loadShedding ? ScaleColor(flagColors[f % 5], 0.48f) : flagColors[f % 5];
            DrawCube(fp, 0.42f, 0.46f, 0.08f, fc);
        }
    }
}

bool CityMap::ResolveCircleCollision(Vector2& pos, float radius, Vector2* outNormal) const {
    bool collided = false;
    Vector2 startPos = pos;

    // 1. Hero landmark physical bounds
    for (const auto& lc : landmarkColliders_) {
        float dx = pos.x - lc.pos.x;
        float dz = pos.y - lc.pos.y;
        float minD = lc.radius + radius;
        float dSq = dx * dx + dz * dz;
        if (dSq < minD * minD && dSq > 1e-4f) {
            float d = std::sqrt(dSq);
            pos.x = lc.pos.x + (dx / d) * minD;
            pos.y = lc.pos.y + (dz / d) * minD;
            collided = true;
        }
    }

    // 1A. Structural walls: Kalanki Underpass retaining walls & pillars, Bijulibazar Bridge parapets, Sansad Bhawan walls
    for (const auto& sw : structuralWalls_) {
        Vector2 cp = ClosestPointOnSegment(pos, sw.a, sw.b);
        float dx = pos.x - cp.x;
        float dz = pos.y - cp.y;
        float minD = sw.halfW + radius;
        float dSq = dx * dx + dz * dz;
        if (dSq < minD * minD) {
            if (dSq > 1e-5f) {
                float d = std::sqrt(dSq);
                pos.x = cp.x + (dx / d) * minD;
                pos.y = cp.y + (dz / d) * minD;
            } else {
                float sdx = sw.b.x - sw.a.x, sdz = sw.b.y - sw.a.y;
                float slen = std::hypot(sdx, sdz);
                if (slen > 1e-4f) {
                    pos.x += (-sdz / slen) * minD;
                    pos.y += (sdx / slen) * minD;
                }
            }
            collided = true;
        }
    }

    // 1B. Divided-highway raised kerbed medians (spatial capsule pushes)
    if (!medianGrid_.empty()) {
        int mMinCX = static_cast<int>(std::floor((pos.x - radius - 2.0f) / kCellSize));
        int mMaxCX = static_cast<int>(std::floor((pos.x + radius + 2.0f) / kCellSize));
        int mMinCZ = static_cast<int>(std::floor((pos.y - radius - 2.0f) / kCellSize));
        int mMaxCZ = static_cast<int>(std::floor((pos.y + radius + 2.0f) / kCellSize));
        std::vector<int> checkedMed;
        checkedMed.reserve(16);
        for (int cx = mMinCX; cx <= mMaxCX; ++cx) {
            for (int cz = mMinCZ; cz <= mMaxCZ; ++cz) {
                auto it = medianGrid_.find(CellKey(cx, cz));
                if (it == medianGrid_.end()) continue;
                for (int idx : it->second) {
                    if (std::find(checkedMed.begin(), checkedMed.end(), idx) != checkedMed.end()) continue;
                    checkedMed.push_back(idx);
                    const auto& m = medians_[idx];
                    Vector2 cp = ClosestPointOnSegment(pos, m.a, m.b);
                    float dx = pos.x - cp.x;
                    float dz = pos.y - cp.y;
                    float minD = m.halfW + radius;
                    float dSq = dx * dx + dz * dz;
                    if (dSq < minD * minD) {
                        if (dSq > 1e-5f) {
                            float d = std::sqrt(dSq);
                            pos.x = cp.x + (dx / d) * minD;
                            pos.y = cp.y + (dz / d) * minD;
                        } else {
                            // Push perpendicular to median segment if directly on centerline
                            float sdx = m.b.x - m.a.x, sdz = m.b.y - m.a.y;
                            float slen = std::hypot(sdx, sdz);
                            if (slen > 1e-4f) {
                                pos.x += (-sdz / slen) * minD;
                                pos.y += (sdx / slen) * minD;
                            }
                        }
                        collided = true;
                    }
                }
            }
        }
    }

    // 2. Spatial-grid OSM building polygons
    int minCX = static_cast<int>(std::floor((pos.x - radius - 2.0f) / kCellSize));
    int maxCX = static_cast<int>(std::floor((pos.x + radius + 2.0f) / kCellSize));
    int minCZ = static_cast<int>(std::floor((pos.y - radius - 2.0f) / kCellSize));
    int maxCZ = static_cast<int>(std::floor((pos.y + radius + 2.0f) / kCellSize));

    std::vector<int> checked;
    checked.reserve(16);

    for (int cx = minCX; cx <= maxCX; ++cx) {
        for (int cz = minCZ; cz <= maxCZ; ++cz) {
            auto it = grid_.find(CellKey(cx, cz));
            if (it == grid_.end()) continue;

            for (int idx : it->second) {
                if (std::find(checked.begin(), checked.end(), idx) != checked.end()) continue;
                checked.push_back(idx);

                const auto& b = buildings_[idx];
                if (pos.x + radius < b.minBounds.x || pos.x - radius > b.maxBounds.x ||
                    pos.y + radius < b.minBounds.y || pos.y - radius > b.maxBounds.y) {
                    continue;
                }

                float bestDistSq = std::numeric_limits<float>::max();
                Vector2 bestClosest = pos;
                size_t n = b.footprint.size();
                for (size_t i = 0; i < n; ++i) {
                    Vector2 cp = ClosestPointOnSegment(pos, b.footprint[i], b.footprint[(i + 1) % n]);
                    float dx = pos.x - cp.x;
                    float dz = pos.y - cp.y;
                    float dSq = dx * dx + dz * dz;
                    if (dSq < bestDistSq) {
                        bestDistSq = dSq;
                        bestClosest = cp;
                    }
                }

                bool inside = PointInPolygon(pos, b.footprint);
                float dist = std::sqrt(bestDistSq);

                if (inside) {
                    float dx = bestClosest.x - pos.x;
                    float dz = bestClosest.y - pos.y;
                    float len = std::hypot(dx, dz);
                    if (len > 1e-4f) {
                        pos.x = bestClosest.x + (dx / len) * (radius + 0.05f);
                        pos.y = bestClosest.y + (dz / len) * (radius + 0.05f);
                    } else {
                        pos.x += radius;
                    }
                    collided = true;
                } else if (dist < radius && dist > 1e-5f) {
                    float push = radius - dist;
                    pos.x += ((pos.x - bestClosest.x) / dist) * push;
                    pos.y += ((pos.y - bestClosest.y) / dist) * push;
                    collided = true;
                }
            }
        }
    }

    float pad = 12.0f;
    pos.x = std::clamp(pos.x, minBounds.x + pad, maxBounds.x - pad);
    pos.y = std::clamp(pos.y, minBounds.y + pad, maxBounds.y - pad);

    if (outNormal) {
        if (collided) {
            float pdx = pos.x - startPos.x;
            float pdz = pos.y - startPos.y;
            float plen = std::hypot(pdx, pdz);
            if (plen > 1e-5f) {
                *outNormal = {pdx / plen, pdz / plen};
            } else {
                *outNormal = {0.0f, 0.0f};
            }
        } else {
            *outNormal = {0.0f, 0.0f};
        }
    }
    return collided;
}

bool CityMap::ResolveVehicleHullCollision(Vector2& pos, float heading, float length, float width,
                                          Vector2& outNormal) const {
    float fx = std::sin(heading);
    float fz = std::cos(heading);
    float hullR = std::max(0.45f, width * 0.47f);
    float halfSpan = std::max(0.0f, length * 0.5f - hullR * 0.85f);
    const float offsets[3] = {halfSpan, 0.0f, -halfSpan};

    Vector2 origPos = pos;
    bool anyHit = false;
    for (int iter = 0; iter < 2; ++iter) {
        bool iterHit = false;
        for (float off : offsets) {
            Vector2 probe{pos.x + fx * off, pos.y + fz * off};
            Vector2 before = probe;
            if (ResolveCircleCollision(probe, hullR, nullptr)) {
                pos.x += (probe.x - before.x);
                pos.y += (probe.y - before.y);
                anyHit = true;
                iterHit = true;
            }
        }
        if (!iterHit) break;
    }

    if (anyHit) {
        float dx = pos.x - origPos.x;
        float dz = pos.y - origPos.y;
        float len = std::hypot(dx, dz);
        if (len > 1e-5f) {
            outNormal = {dx / len, dz / len};
        } else {
            outNormal = {0.0f, 0.0f};
        }
    } else {
        outNormal = {0.0f, 0.0f};
    }
    return anyHit;
}

Vector2 CityMap::FindNearestRoadPoint(const Vector2& target, bool preferWideRoad) const {
    float bestScore = std::numeric_limits<float>::max();
    Vector2 bestPt = target;

    for (const auto& r : roads_) {
        bool isWide = (r.kind == "main" || r.kind == "secondary" || r.kind == "residential");
        if (preferWideRoad && !isWide) continue;

        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 cp = ClosestPointOnSegment(target, r.points[i], r.points[i + 1]);
            float d = std::hypot(cp.x - target.x, cp.y - target.y);
            if (d < bestScore) {
                bestScore = d;
                bestPt = cp;
            }
        }
    }

    if (bestScore > 1e8f && preferWideRoad) {
        return FindNearestRoadPoint(target, false);
    }
    return bestPt;
}

bool CityMap::IsPointOnRoadAsphalt(const Vector2& pos, float margin) const {
    int cx = static_cast<int>(std::floor(pos.x / kCellSize));
    int cz = static_cast<int>(std::floor(pos.y / kCellSize));

    auto it = roadGrid_.find(CellKey(cx, cz));
    if (it != roadGrid_.end()) {
        for (int idx : it->second) {
            const RoadSeg& seg = roadSegs_[idx];
            Vector2 cp = ClosestPointOnSegment(pos, seg.a, seg.b);
            float limit = seg.halfW + margin;
            float dx = pos.x - cp.x;
            float dz = pos.y - cp.y;
            if (dx * dx + dz * dz < limit * limit) {
                return true;
            }
        }
    }

    // Also treat raised central dividers between dual carriageways as off-limits to pedestrians
    for (int ox = -1; ox <= 1; ++ox) {
        for (int oz = -1; oz <= 1; ++oz) {
            auto mit = medianGrid_.find(CellKey(cx + ox, cz + oz));
            if (mit == medianGrid_.end()) continue;
            for (int midx : mit->second) {
                if (midx < 0 || midx >= static_cast<int>(medians_.size())) continue;
                const MedianSeg& m = medians_[midx];
                Vector2 cp = ClosestPointOnSegment(pos, m.a, m.b);
                float limit = m.halfW + 1.45f + std::max(0.0f, margin);
                float dx = pos.x - cp.x;
                float dz = pos.y - cp.y;
                if (dx * dx + dz * dz < limit * limit) {
                    return true;
                }
            }
        }
    }
    return false;
}

bool CityMap::FindNearestSidewalkPoint(const Vector2& target, Vector2& outPos, Vector2* outRoadFacingDir) const {
    int cx = static_cast<int>(std::floor(target.x / kCellSize));
    int cz = static_cast<int>(std::floor(target.y / kCellSize));

    float bestScore = std::numeric_limits<float>::max();
    Vector2 bestPt = target;
    Vector2 bestFace{0.0f, 1.0f};
    bool found = false;

    for (int ox = -2; ox <= 2; ++ox) {
        for (int oz = -2; oz <= 2; ++oz) {
            auto it = roadGrid_.find(CellKey(cx + ox, cz + oz));
            if (it == roadGrid_.end()) continue;
            for (int idx : it->second) {
                const RoadSeg& seg = roadSegs_[idx];
                float dx = seg.b.x - seg.a.x;
                float dz = seg.b.y - seg.a.y;
                float len = std::hypot(dx, dz);
                if (len < 1.5f) continue;

                Vector2 cp = ClosestPointOnSegment(target, seg.a, seg.b);
                float distToRoad = std::hypot(cp.x - target.x, cp.y - target.y);
                if (distToRoad > 55.0f) continue;

                float nx = -dz / len;
                float nz = dx / len;
                for (float side : {-1.0f, 1.0f}) {
                    for (float curbOff : {1.25f, 1.85f}) {
                        Vector2 cand{
                            cp.x + nx * side * (seg.halfW + curbOff),
                            cp.y + nz * side * (seg.halfW + curbOff)
                        };
                        if (IsPointOnRoadAsphalt(cand, 0.45f)) continue;
                        Vector2 resolved = cand;
                        ResolveCircleCollision(resolved, 0.58f);
                        if (IsPointOnRoadAsphalt(resolved, 0.30f)) continue;

                        float d = std::hypot(resolved.x - target.x, resolved.y - target.y);
                        // Slightly prefer wide main/secondary sidewalks over tiny alley walls
                        float score = d + (seg.isWide ? 0.0f : 6.0f);
                        if (score < bestScore) {
                            bestScore = score;
                            bestPt = resolved;
                            float fx = cp.x - resolved.x;
                            float fz = cp.y - resolved.y;
                            float fl = std::hypot(fx, fz);
                            bestFace = (fl > 1e-3f) ? Vector2{fx / fl, fz / fl} : Vector2{-nx * side, -nz * side};
                            found = true;
                        }
                        break; // Found clean sidewalk on this side
                    }
                }
            }
        }
    }

    if (found) {
        outPos = bestPt;
        if (outRoadFacingDir) *outRoadFacingDir = bestFace;
    }
    return found;
}

Vector2 CityMap::GetLandmarkPos(const std::string& id) const {
    for (const auto& lm : landmarks_) {
        if (lm.id == id) return lm.pos;
    }
    return {0.0f, 0.0f};
}

bool CityMap::HasLandmark(const std::string& id) const {
    for (const auto& lm : landmarks_) {
        if (lm.id == id) return true;
    }
    return false;
}

std::string CityMap::GetDistrictName(const Vector2& pos) const {
    float bestDist = std::numeric_limits<float>::max();
    std::string best = "Kathmandu";
    for (const auto& lm : landmarks_) {
        float d = std::hypot(lm.pos.x - pos.x, lm.pos.y - pos.y);
        if (d < bestDist) {
            bestDist = d;
            best = lm.name;
        }
    }
    return best;
}
