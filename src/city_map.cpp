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

struct CentralAkashePulSpec {
    Vector2 pos;
    float yawDeg;
    float zScale;
};

// Authentic cluster of Kathmandu overhead pedestrian bridges (Akashe Puls) spanning the
// Sundhara -> RNAC -> Bir Hospital -> Ratna Park -> Rani Pokhari -> Jamal -> Ghantaghar -> Bhrikutimandap -> Bhadrakali ring
// and the Bhadrakali <-> Singha Durbar (Prithvi Path) corridor!
constexpr CentralAkashePulSpec kCentralAkashePuls[] = {
    {{-2192.5f, -1419.6f},  86.6f, 0.62f}, // 1. Sundhara / Kathmandu Mall (Kanti Path)
    {{-2183.0f, -1571.2f},  85.9f, 0.62f}, // 2. RNAC / New Road Gate (Kanti Path)
    {{-2179.4f, -1678.0f},  89.3f, 0.62f}, // 3. Mahankal / Bir Hospital South (Kanti Path)
    {{-2153.2f, -1846.9f},  80.8f, 0.62f}, // 4. Bir Hospital (Kanti Path)
    {{-2135.9f, -1975.5f},  84.1f, 0.62f}, // 5. Bhotahity / Ratna Park West (Kanti Path)
    {{-2056.9f, -2027.8f}, -28.7f, 0.62f}, // 6. Ratna Park / Shanti Batika (Inner Ring)
    {{-2122.8f, -2141.8f},  87.1f, 0.62f}, // 7. Rani Pokhari West (Kanti Path)
    {{-1954.0f, -2276.8f},  21.8f, 0.62f}, // 8. Jamal / Rani Pokhari North (Jamal Sadak)
    {{-1930.8f, -1891.7f}, -85.9f, 0.62f}, // 9. Ghantaghar / Tri-Chandra (East Ring)
    {{-1913.3f, -1661.3f}, -85.8f, 0.62f}, // 10. Bhrikutimandap / Old Bus Park (East Ring)
    {{-1974.8f, -1218.7f}, 168.2f, 0.66f}, // 11. Bhadrakali - Sahid Gate Corridor
    {{-1660.6f, -1169.6f}, 167.4f, 0.68f}, // 12. Prithvi Path (Bhadrakali <-> Singha Durbar)
};

// Unmarked discoverable Naxal Kumari Marg 1 office (Hexa Business / Guardware Australia) & Chiya O'Clock block
// Intentionally has NO HUD label and NO minimap marker!
constexpr Vector2 kNaxalOfficePos{-688.0f, -2550.5f};
constexpr float kNaxalOfficeYawDeg = 187.0f;

struct TriBuilder {
    std::vector<float> vertices;
    std::vector<float> normals;
    std::vector<float> texcoords;
    std::vector<unsigned char> colors;

    void Clear() {
        std::vector<float>().swap(vertices);
        std::vector<float>().swap(normals);
        std::vector<float>().swap(texcoords);
        std::vector<unsigned char>().swap(colors);
    }

    size_t TriangleCount() const { return vertices.size() / 9; }

    void AddTriUV(Vector3 a, Vector3 b, Vector3 c,
                  Vector2 ua, Vector2 ub, Vector2 uc,
                  Vector3 n, Color col) {
        AddTriUVCol3(a, b, c, ua, ub, uc, n, col, col, col);
    }

    void AddTriUVCol3(Vector3 a, Vector3 b, Vector3 c,
                      Vector2 ua, Vector2 ub, Vector2 uc,
                      Vector3 n, Color ca, Color cb, Color cc) {
        vertices.push_back(a.x); vertices.push_back(a.y); vertices.push_back(a.z);
        vertices.push_back(b.x); vertices.push_back(b.y); vertices.push_back(b.z);
        vertices.push_back(c.x); vertices.push_back(c.y); vertices.push_back(c.z);

        texcoords.push_back(ua.x); texcoords.push_back(ua.y);
        texcoords.push_back(ub.x); texcoords.push_back(ub.y);
        texcoords.push_back(uc.x); texcoords.push_back(uc.y);

        for (int i = 0; i < 3; ++i) {
            normals.push_back(n.x); normals.push_back(n.y); normals.push_back(n.z);
        }
        colors.push_back(ca.r); colors.push_back(ca.g); colors.push_back(ca.b); colors.push_back(ca.a);
        colors.push_back(cb.r); colors.push_back(cb.g); colors.push_back(cb.b); colors.push_back(cb.a);
        colors.push_back(cc.r); colors.push_back(cc.g); colors.push_back(cc.b); colors.push_back(cc.a);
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

    void AddQuadUVCol4(Vector3 a, Vector3 b, Vector3 c, Vector3 d,
                       Vector2 ua, Vector2 ub, Vector2 uc, Vector2 ud,
                       Vector3 n, Color ca, Color cb, Color cc, Color cd) {
        AddTriUVCol3(a, b, c, ua, ub, uc, n, ca, cb, cc);
        AddTriUVCol3(a, c, d, ua, uc, ud, n, ca, cc, cd);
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

    Model FlushToModel(bool includeTexCoords, const WorldRenderer& renderer, bool useWaterShader = false) {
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
        Clear();
        UploadMesh(&mesh, false);
        // Static GPU-resident city chunk meshes never read CPU vertex arrays again:
        // freeing them immediately cuts WASM & native RAM usage by hundreds of MB!
        if (mesh.vaoId > 0) {
            RL_FREE(mesh.vertices);  mesh.vertices = nullptr;
            RL_FREE(mesh.normals);   mesh.normals = nullptr;
            RL_FREE(mesh.colors);    mesh.colors = nullptr;
            RL_FREE(mesh.texcoords); mesh.texcoords = nullptr;
        }
        Model mdl = LoadModelFromMesh(mesh);
        if (useWaterShader) {
            renderer.ApplyWaterShader(mdl);
        } else {
            renderer.ApplyWorldShader(mdl);
        }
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

// Accurate river vs calm sacred pond classification (protects Rani Pokhari, Kamal Pokhari & Zoo Pond!)
bool IsWaterBodyRiver(const AreaPoly& water, float& outMinX, float& outMaxX, float& outMinZ, float& outMaxZ) {
    outMinX = 1e9f; outMaxX = -1e9f; outMinZ = 1e9f; outMaxZ = -1e9f;
    for (const auto& p : water.points) {
        outMinX = std::min(outMinX, p.x); outMaxX = std::max(outMaxX, p.x);
        outMinZ = std::min(outMinZ, p.y); outMaxZ = std::max(outMaxZ, p.y);
    }
    std::string wLow = water.name;
    for (char& chL : wLow) chL = static_cast<char>(std::tolower(static_cast<unsigned char>(chL)));
    if (wLow.find("pokhari") != std::string::npos ||
        wLow.find("pukhu") != std::string::npos ||
        wLow.find("zoo") != std::string::npos ||
        wLow.find("inar") != std::string::npos ||
        wLow.find("fishes") != std::string::npos ||
        wLow.find("spout") != std::string::npos) {
        return false;
    }
    if (wLow.find("river") != std::string::npos ||
        wLow.find("khola") != std::string::npos ||
        wLow.find("nadi") != std::string::npos ||
        wLow.find("bagmati") != std::string::npos ||
        wLow.find("bishnumati") != std::string::npos ||
        wLow.find("manohara") != std::string::npos ||
        wLow.find("hanumante") != std::string::npos ||
        wLow.find("dhobi") != std::string::npos ||
        wLow.find("balkhu") != std::string::npos ||
        wLow.find("tukucha") != std::string::npos ||
        wLow.find("rudramati") != std::string::npos ||
        wLow.find("icchumati") != std::string::npos ||
        wLow.find("manamati") != std::string::npos ||
        wLow.find("samakhushi") != std::string::npos ||
        water.name.find("नदी") != std::string::npos) {
        return true;
    }
    // Unnamed OSM riverbank water polygons spanning > 220m
    return ((outMaxX - outMinX) > 220.0f || (outMaxZ - outMinZ) > 220.0f);
}

// Strict ribbon river detector matching OSM dual-bank centerline strips ([L_0..L_{m-1}, R_{m-1}..R_0])
bool IsRibbonRiver(const AreaPoly& water) {
    const size_t nPts = water.points.size();
    if (nPts < 6 || (nPts % 2 != 0)) return false;
    const size_t m = nPts / 2;
    std::vector<float> widths;
    widths.reserve(m);
    for (size_t k = 0; k < m; ++k) {
        Vector2 lp = water.points[k];
        Vector2 rp = water.points[nPts - 1 - k];
        widths.push_back(std::hypot(lp.x - rp.x, lp.y - rp.y));
    }
    std::vector<float> sortedW = widths;
    std::nth_element(sortedW.begin(), sortedW.begin() + m / 2, sortedW.end());
    float medW = sortedW[m / 2];
    float maxW = *std::max_element(widths.begin(), widths.end());
    return (medW >= 4.0f && medW <= 45.0f && maxW < medW * 1.45f);
}

// O(1) spatial triangle index for fast point-over-river queries (avoids scanning 2300-edge polygons per road segment!)
struct RiverSpatialGrid {
    static constexpr float kCell = 36.0f;
    struct Tri2D {
        Vector2 a, b, c;
        float minX, maxX, minZ, maxZ;
    };
    std::vector<Tri2D> tris;
    std::unordered_map<long long, std::vector<int>> cells;

    static long long Key(int cx, int cz) {
        return (static_cast<long long>(cx) << 32) ^ static_cast<unsigned int>(cz);
    }

    void AddTri(Vector2 a, Vector2 b, Vector2 c) {
        float mnX = std::min(a.x, std::min(b.x, c.x));
        float mxX = std::max(a.x, std::max(b.x, c.x));
        float mnZ = std::min(a.y, std::min(b.y, c.y));
        float mxZ = std::max(a.y, std::max(b.y, c.y));
        int idx = static_cast<int>(tris.size());
        tris.push_back({a, b, c, mnX, mxX, mnZ, mxZ});
        int c0x = static_cast<int>(std::floor(mnX / kCell));
        int c1x = static_cast<int>(std::floor(mxX / kCell));
        int c0z = static_cast<int>(std::floor(mnZ / kCell));
        int c1z = static_cast<int>(std::floor(mxZ / kCell));
        for (int cx = c0x; cx <= c1x; ++cx) {
            for (int cz = c0z; cz <= c1z; ++cz) {
                cells[Key(cx, cz)].push_back(idx);
            }
        }
    }

    void Build(const std::vector<AreaPoly>& waters) {
        tris.clear();
        cells.clear();
        for (const auto& w : waters) {
            if (w.points.size() < 3) continue;
            float mnX, mxX, mnZ, mxZ;
            if (!IsWaterBodyRiver(w, mnX, mxX, mnZ, mxZ)) continue;
            if (IsRibbonRiver(w)) {
                const size_t nPts = w.points.size();
                const size_t m = nPts / 2;
                for (size_t k = 0; k + 1 < m; ++k) {
                    Vector2 l0 = w.points[k];
                    Vector2 l1 = w.points[k + 1];
                    Vector2 r0 = w.points[nPts - 1 - k];
                    Vector2 r1 = w.points[nPts - 2 - k];
                    AddTri(l0, l1, r1);
                    AddTri(l0, r1, r0);
                }
            } else {
                auto idx = TriangulatePolygon(w.points);
                for (size_t i = 0; i + 2 < idx.size(); i += 3) {
                    AddTri(w.points[idx[i]], w.points[idx[i + 1]], w.points[idx[i + 2]]);
                }
            }
        }
    }

    bool Contains(Vector2 pt) const {
        int cx = static_cast<int>(std::floor(pt.x / kCell));
        int cz = static_cast<int>(std::floor(pt.y / kCell));
        auto it = cells.find(Key(cx, cz));
        if (it == cells.end()) return false;
        for (int ti : it->second) {
            const auto& t = tris[ti];
            if (pt.x < t.minX || pt.x > t.maxX || pt.y < t.minZ || pt.y > t.maxZ) continue;
            if (PointInTri2D(pt, t.a, t.b, t.c)) return true;
        }
        return false;
    }
};

// 3D oriented rectangular beam between arbitrary 3D points a -> b (for bridge arches, hangers, trusses & steel rails!)
void AddBeam3D(TriBuilder& tb, Vector3 a, Vector3 b, float halfW, float halfH, Color col) {
    Vector3 d{b.x - a.x, b.y - a.y, b.z - a.z};
    float len = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (len < 1e-4f) return;
    Vector3 f{d.x / len, d.y / len, d.z / len};
    Vector3 upRef = (std::abs(f.y) < 0.92f) ? Vector3{0.0f, 1.0f, 0.0f} : Vector3{1.0f, 0.0f, 0.0f};
    Vector3 r{upRef.y * f.z - upRef.z * f.y, upRef.z * f.x - upRef.x * f.z, upRef.x * f.y - upRef.y * f.x};
    float rLen = std::sqrt(r.x * r.x + r.y * r.y + r.z * r.z);
    if (rLen < 1e-5f) return;
    r = {r.x / rLen, r.y / rLen, r.z / rLen};
    Vector3 u{f.y * r.z - f.z * r.y, f.z * r.x - f.x * r.z, f.x * r.y - f.y * r.x};

    auto pt = [&](Vector3 base, float sx, float sy) -> Vector3 {
        return {
            base.x + r.x * sx + u.x * sy,
            base.y + r.y * sx + u.y * sy,
            base.z + r.z * sx + u.z * sy
        };
    };
    Vector3 a0 = pt(a, -halfW, -halfH), a1 = pt(a,  halfW, -halfH);
    Vector3 a2 = pt(a,  halfW,  halfH), a3 = pt(a, -halfW,  halfH);
    Vector3 b0 = pt(b, -halfW, -halfH), b1 = pt(b,  halfW, -halfH);
    Vector3 b2 = pt(b,  halfW,  halfH), b3 = pt(b, -halfW,  halfH);

    AddQuadFacing(tb, a3, a2, b2, b3, u, col);
    AddQuadFacing(tb, a0, a1, b1, b0, {-u.x, -u.y, -u.z}, col);
    AddQuadFacing(tb, a1, a2, b2, b1, r, col);
    AddQuadFacing(tb, a0, a3, b3, b0, {-r.x, -r.y, -r.z}, col);
    AddQuadFacing(tb, a0, a1, a2, a3, {-f.x, -f.y, -f.z}, col);
    AddQuadFacing(tb, b0, b1, b2, b3, f, col);
}

// Sculpted hexagonal pointed-cutwater concrete river pier (authentic hydrodynamic bridge pier!)
void AddCutwaterPier(TriBuilder& tb, Vector2 pos, Vector2 alongBridgeAxis,
                     float yBot, float yTop, float halfThick, float halfLen, Color col) {
    // Cutwater prows point perpendicular to the bridge axis (i.e., upstream & downstream!)
    Vector2 prow{-alongBridgeAxis.y, alongBridgeAxis.x};
    Vector2 side = alongBridgeAxis;
    float midLen = halfLen * 0.58f;
    // 6-point hydrodynamic diamond-hexagon footprint
    Vector2 ring[6] = {
        {pos.x + prow.x * halfLen,                     pos.y + prow.y * halfLen},
        {pos.x + prow.x * midLen + side.x * halfThick, pos.y + prow.y * midLen + side.y * halfThick},
        {pos.x - prow.x * midLen + side.x * halfThick, pos.y - prow.y * midLen + side.y * halfThick},
        {pos.x - prow.x * halfLen,                     pos.y - prow.y * halfLen},
        {pos.x - prow.x * midLen - side.x * halfThick, pos.y - prow.y * midLen - side.y * halfThick},
        {pos.x + prow.x * midLen - side.x * halfThick, pos.y + prow.y * midLen - side.y * halfThick},
    };
    // Subtle upward taper (wider sturdy footing in water -> sleeker shaft under pier cap)
    auto topPt = [&](int k) -> Vector2 {
        return {pos.x + (ring[k].x - pos.x) * 0.86f, pos.y + (ring[k].y - pos.y) * 0.86f};
    };
    for (int k = 0; k < 6; ++k) {
        int kn = (k + 1) % 6;
        Vector2 b0 = ring[k], b1 = ring[kn];
        Vector2 t0 = topPt(k), t1 = topPt(kn);
        Vector2 mid{(b0.x + b1.x) * 0.5f - pos.x, (b0.y + b1.y) * 0.5f - pos.y};
        float ml = std::max(0.001f, std::hypot(mid.x, mid.y));
        Vector3 want{mid.x / ml, 0.08f, mid.y / ml};
        Color faceCol = (k % 2 == 0) ? col : ScaleColor(col, 0.92f);
        AddQuadFacing(tb,
                      {b0.x, yBot, b0.y}, {b1.x, yBot, b1.y},
                      {t1.x, yTop, t1.y}, {t0.x, yTop, t0.y},
                      want, faceCol);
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
            if (ch.hasSidewalk) {
                if (ch.sidewalkModel.materialCount > 0) ch.sidewalkModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.sidewalkModel);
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
            if (ch.hasBridge) {
                if (ch.bridgeModel.materialCount > 0) ch.bridgeModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.bridgeModel);
            }
            if (ch.hasWater) {
                if (ch.waterModel.materialCount > 0) ch.waterModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture.id = 0;
                UnloadModel(ch.waterModel);
            }
        }
        chunks_.clear();
        meshesReady_ = false;
    }
    busStands_.clear();
    medians_.clear();
    medianTrees_.clear();
    biccCompound_.clear();
    tiaCompound_.clear();
    singhaDurbarCompound_.clear();
    narayanhitiCompound_.clear();
    zebraChowks_.clear();
    trafficSignals_.clear();
    bridgeSpans_.clear();
    bridgePiers_.clear();
    bridgeGrid_.clear();
    waterTris_.clear();
    waterTriGrid_.clear();
    waterEdges_.clear();
    waterEdgeGrid_.clear();
    gwarkoFlyover_.enabled = false;
    medianGrid_.clear();
    roadSegs_.clear();
    roadGrid_.clear();
    minimapRoadGrid_.clear();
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
        {"singha_durbar", 115.0f},
        {"narayanhiti", 95.0f},
        {"nagpokhari", 32.0f},
        {"naxal_bhagwati", 22.0f},
        {"fun_park", 36.0f},
        {"shahid_gate", 18.0f},
        {"dashrath_stadium", 64.0f},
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
        {"liverpool_college", 23.0f},
        {"bijulibazar_bridge", 34.0f},
        {"kalanki_underpass", 44.0f},
        {"gwarko", 34.0f},
        {"airport", 90.0f},
    };
    struct ActiveZone { Vector2 pos; float radius; };
    std::vector<ActiveZone> zones;
    for (const auto& zd : zoneDefs) {
        if (HasLandmark(zd.id)) {
            zones.push_back({GetLandmarkPos(zd.id), zd.radius});
        }
    }
    if (loadedFromOSM_ && HasLandmark("naxal_bhagwati")) {
        // Clear generic OSM boxes around the unmarked Kumari Marg 1 office & Chiya O'Clock block!
        zones.push_back({kNaxalOfficePos, 24.0f});
    }
    if (loadedFromOSM_ && HasLandmark("gwarko")) {
        // Keep the full Gwarko Chowk Flyover span & both MSE approach ramps clear of encroaching generic boxes
        zones.push_back({{-360.2f, 2406.4f}, 24.0f});
        zones.push_back({{-330.0f, 2366.0f}, 18.0f});
        zones.push_back({{-390.0f, 2446.0f}, 18.0f});
    }
    if (loadedFromOSM_) {
        // Clear generic OSM building overlapping Bhadrakali -> Prithvi Path eastbound carriageway (road[98])
        zones.push_back({{-1822.9f, -1229.8f}, 12.5f});
        // Clear generic OSM boxes inside Singha Durbar East Gate ceremonial archway & Anamnagar Chowk sightline
        zones.push_back({{-774.0f, -898.5f}, 42.0f});
        zones.push_back({{-815.0f, -545.0f}, 11.5f});
        // Clear stair landings flanking all Central Kathmandu (Ratna Park / Tundikhel / Bhadrakali) Akashe Puls
        for (const auto& ap : kCentralAkashePuls) {
            const float yaw = ap.yawDeg * DEG2RAD;
            const float cs = std::cos(yaw), sn = std::sin(yaw);
            const float pierZ = 20.5f * ap.zScale;
            for (float lz : {-pierZ, pierZ}) {
                for (float lx : {-5.5f, 5.5f}) {
                    zones.push_back({{ap.pos.x + lx * cs + lz * sn, ap.pos.y - lx * sn + lz * cs}, 8.5f});
                }
            }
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

    // TIA Runway 02/20 corridor strip + TIA Compound Boundary Polygon (joined seamlessly to Golden Namaste Gate!)
    bool hasAirport = HasLandmark("airport");
    Vector2 tiaCenter = hasAirport ? GetLandmarkPos("airport") : Vector2{2296.7f, -906.4f};
    const float rux = 0.382f, ruz = -0.924f;
    const float rnx = 0.924f, rnz = 0.382f;
    // Runway centerline sits 145m ESE of terminal along NNE bearing (0.382, -0.924)
    Vector2 rwyMid{tiaCenter.x + rnx * 145.0f, tiaCenter.y + rnz * 145.0f};
    Vector2 rwyStart{rwyMid.x - rux * 1280.0f, rwyMid.y - ruz * 1280.0f};
    Vector2 rwyEnd{rwyMid.x + rux * 780.0f, rwyMid.y + ruz * 780.0f};
    Vector2 tiaAccessStart{2266.0f, -920.0f};
    Vector2 tiaAccessEnd{1905.0f, -929.0f};

    tiaCompound_.clear();
    if (hasAirport) {
        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };
        const Vector2 ng{1952.0f, -928.1f};
        const float ngYaw = 91.13f * DEG2RAD;
        const float ngC = std::cos(ngYaw), ngS = std::sin(ngYaw);
        auto ngW = [&](float lx, float lz) -> Vector2 {
            return {ng.x + lx * ngC + lz * ngS, ng.y - lx * ngS + lz * ngC};
        };
        // 15-vertex perimeter enclosing Runway 02/20, International & Domestic Terminals, Cargo, Hangars, Fuel Depot & Boulevard!
        // Edge [14 -> 0] is the open 32.4m Golden Namaste Gate main entrance!
        tiaCompound_ = {
            ngW(-16.2f, 0.0f),          // 0: Golden Namaste Gate South Wing tip
            rwyPt(-255.0f, -422.0f),    // 1: Sinamangal West corner (east of Ring Road)
            rwyPt(-590.0f, -412.0f),    // 2: Sinamangal-Tinkune West perimeter
            rwyPt(-940.0f, -330.0f),    // 3: Tinkune-Koteshwor West perimeter
            rwyPt(-1265.0f, -155.0f),   // 4: Runway 02 South-West corner
            rwyPt(-1265.0f,   78.0f),   // 5: Runway 02 South-East corner (clear of Koteshwor approach lights)
            rwyPt(-780.0f,    82.0f),   // 6: Pepsicola/Jadibuti East perimeter south
            rwyPt(-420.0f,   110.0f),   // 7: East perimeter mid-south
            rwyPt( 200.0f,   112.0f),   // 8: East perimeter mid-north
            rwyPt( 600.0f,   100.0f),   // 9: Gothatar East perimeter north
            rwyPt( 790.0f,    84.0f),   // 10: Runway 20 North-East corner
            rwyPt( 790.0f,  -195.0f),   // 11: Runway 20 North-West corner (north of Fuel Depot)
            rwyPt( 480.0f,  -335.0f),   // 12: Tilganga-Gothatar North-West corner
            rwyPt( 200.0f,  -395.0f),   // 13: Domestic Terminal West perimeter
            ngW( 16.2f, 0.0f),          // 14: Golden Namaste Gate North Wing tip
        };
    }

    // BICC / Sansad Bhawan walled compound: NE corner of Baneshwor Chowk, bounded by the
    // New Baneshwor road (west) and the Araniko Highway service lane (south).
    biccCompound_.clear();
    if (loadedFromOSM_ && HasLandmark("sansad_bhawan")) {
        Vector2 s = GetLandmarkPos("sansad_bhawan");
        if (std::hypot(s.x - 102.0f, s.y + 58.0f) < 40.0f) {
            biccCompound_ = {{-8.5f, -1.8f}, {200.0f, 49.3f}, {200.0f, -150.0f}, {16.6f, -150.0f}};
        }
    }

    // Full-scale 38.6-hectare Singha Durbar Secretariat walled estate (724m x 788m):
    // Ramshah Path (West) to Anamnagar / Tanka Prasad Sadak (East), Putalisadak (North) to Maitighar/Hanumansthan (South)!
    singhaDurbarCompound_.clear();
    if (loadedFromOSM_ && HasLandmark("singha_durbar")) {
        Vector2 sd = GetLandmarkPos("singha_durbar");
        if (std::hypot(sd.x + 1346.0f, sd.y + 1101.2f) < 80.0f) {
            singhaDurbarCompound_ = {
                {-1440.0f,  -754.0f}, // 0: SW corner (Maitighar / Ramshah Path x South Rd)
                {-1378.1f, -1107.7f}, // 1: Main West Gate center (exact match with singha_durbar.glb +Z gate!)
                {-1328.0f, -1372.0f}, // 2: NW corner (Putalisadak / Ramshah Path x Tanka Prasad Sadak)
                {-1142.0f, -1302.0f}, // 3: North-West bend
                {-1012.0f, -1278.0f}, // 4: North-Mid bend
                { -792.0f, -1224.0f}, // 5: North-East bend
                { -716.0f, -1198.0f}, // 6: NE corner (Anamnagar)
                { -773.2f,  -898.5f}, // 7: Singha Durbar East Gate center!
                { -830.0f,  -685.0f}, // 8: East-South bend
                { -842.0f,  -596.0f}, // 9: SE corner (Hanumansthan)
                {-1005.0f,  -642.0f}, // 10: South-East mid
                {-1160.0f,  -682.0f}, // 11: Singha Durbar South Gate center (Babar Mahal / Hanumansthan)!
            };
        }
    }

    // Full-scale 35.7-hectare Narayanhiti Royal Palace Museum & Woodland walled estate (880m x 512m):
    // Kantipath / Keshar Mahal (West) to Nagpokhari Sadak (East), Durbar Marg / Narayanhiti Path (South) to Uttardhoka (North)!
    narayanhitiCompound_.clear();
    if (loadedFromOSM_ && HasLandmark("narayanhiti")) {
        Vector2 np = GetLandmarkPos("narayanhiti");
        if (std::hypot(np.x + 1756.0f, np.y + 2852.0f) < 80.0f) {
            narayanhitiCompound_ = {
                {-1992.0f, -2804.0f}, // 0: SW corner (Keshar Mahal / Kantipath x Narayanhiti Path)
                {-1768.0f, -2756.0f}, // 1: South Main Royal Gate center (directly north of Durbar Marg!)
                {-1576.0f, -2806.0f}, // 2: South-Mid (north of Narayanhiti Marg)
                {-1218.0f, -2808.0f}, // 3: SE corner (west of Nagpokhari Sadak)
                {-1154.0f, -3035.0f}, // 4: East-Mid (west of Nagpokhari Sadak)
                {-1112.0f, -3192.0f}, // 5: NE corner (Uttardhoka Rd x Nagpokhari Sadak)
                {-1290.0f, -3242.0f}, // 6: North-East bend (south of Uttardhoka Rd)
                {-1576.0f, -3254.0f}, // 7: Uttardhoka North Gate center!
                {-1832.0f, -3268.0f}, // 8: NW corner (Uttardhoka x Narayan Gopal Rd)
                {-1932.0f, -3158.0f}, // 9: West-North bend (east of Kantipath / Narayan Gopal Rd)
            };
        }
    }

    // Singha Durbar interior grand ceremonial avenues & central fountain plaza clearance specs
    const Vector2 sdAveEW0{-1255.0f, -1082.0f};
    const Vector2 sdAveEW1{ -773.2f,  -898.5f};
    const Vector2 sdAveNS0{-1025.0f, -1265.0f};
    const Vector2 sdAveNS1{-1160.0f,  -682.0f};
    const Vector2 sdPlazaC{-1065.0f,  -995.0f};

    size_t before = buildings_.size();
    buildings_.erase(
        std::remove_if(buildings_.begin(), buildings_.end(), [&](const Building& b) {
            if (!biccCompound_.empty() && PointInPolygon(b.center, biccCompound_)) return true;
            if (!tiaCompound_.empty() && PointInPolygon(b.center, tiaCompound_)) return true;
            if (!narayanhitiCompound_.empty() && PointInPolygon(b.center, narayanhitiCompound_)) return true;
            if (!singhaDurbarCompound_.empty() && PointInPolygon(b.center, singhaDurbarCompound_)) {
                // Keep real OSM government ministry buildings inside Singha Durbar, clearing only the
                // ceremonial avenues, central fountain plaza, South Gate apron, and perimeter wall margin!
                Vector2 cpEW = ClosestPointOnSegment(b.center, sdAveEW0, sdAveEW1);
                if (std::hypot(b.center.x - cpEW.x, b.center.y - cpEW.y) < 22.0f) return true;
                Vector2 cpNS = ClosestPointOnSegment(b.center, sdAveNS0, sdAveNS1);
                if (std::hypot(b.center.x - cpNS.x, b.center.y - cpNS.y) < 22.0f) return true;
                if (std::hypot(b.center.x - sdPlazaC.x, b.center.y - sdPlazaC.y) < 42.0f) return true;
                if (std::hypot(b.center.x + 1160.0f, b.center.y + 682.0f) < 30.0f) return true; // South Gate apron
                const size_t sn = singhaDurbarCompound_.size();
                for (size_t i = 0; i < sn; ++i) {
                    Vector2 cpW = ClosestPointOnSegment(b.center, singhaDurbarCompound_[i], singhaDurbarCompound_[(i + 1) % sn]);
                    if (std::hypot(b.center.x - cpW.x, b.center.y - cpW.y) < 12.0f) return true;
                }
            }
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
    // Restyle remaining real OSM ministry blocks inside Singha Durbar as cohesive white/ivory neoclassical Secretariat ministries!
    if (!singhaDurbarCompound_.empty()) {
        int styledMinistries = 0;
        for (auto& b : buildings_) {
            if (PointInPolygon(b.center, singhaDurbarCompound_)) {
                b.style = 1; // Crisp white/ivory plastered concrete Secretariat architecture
                b.height = std::clamp(b.height, 9.5f, 18.5f);
                ++styledMinistries;
            }
        }
        std::cout << "[CityMap] Restyled " << styledMinistries
                  << " real OSM Secretariat ministry blocks inside the 38.6-ha Singha Durbar estate.\n";
    }
    size_t removed = before - buildings_.size();
    if (removed > 0) {
        std::cout << "[CityMap] Cleared " << removed
                  << " overlapping generic OSM boxes around hero landmarks, Singha Durbar, Narayanhiti & TIA compounds.\n";
    }
}

void CityMap::PopulateKathmanduAirportSurroundings() {
    if (!HasLandmark("airport") || tiaCompound_.size() < 4) return;

    const Vector2 tiaPos = GetLandmarkPos("airport");
    const float rux = 0.382f, ruz = -0.924f;
    const float rnx = 0.924f, rnz = 0.382f;
    const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};
    auto rwyPt = [&](float s, float lat) -> Vector2 {
        return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
    };

    // Fast deterministic spatial occupancy grid (16m cells) for existing + newly generated infill buildings
    constexpr float kOccCell = 16.0f;
    std::unordered_map<long long, std::vector<Vector3>> occGrid; // (x, z, radius)
    auto occKey = [](int cx, int cz) -> long long {
        return (static_cast<long long>(cx) << 32) ^ (static_cast<unsigned int>(cz));
    };
    auto registerOcc = [&](Vector2 c, float rad) {
        int cx = static_cast<int>(std::floor(c.x / kOccCell));
        int cz = static_cast<int>(std::floor(c.y / kOccCell));
        occGrid[occKey(cx, cz)].push_back({c.x, c.y, rad});
    };
    for (const auto& b : buildings_) {
        if (b.center.x < 980.0f || b.center.x > 3260.0f || b.center.y < -2300.0f || b.center.y > 750.0f) continue;
        float rad = 0.5f * std::hypot(b.maxBounds.x - b.minBounds.x, b.maxBounds.y - b.minBounds.y);
        registerOcc(b.center, std::clamp(rad, 5.0f, 18.0f));
    }

    // Distance from a point to any TIA compound perimeter edge (keeps a realistic narrow Kathmandu perimeter lane)
    auto distToTiaWall = [&](Vector2 p) -> float {
        float best = 1e9f;
        for (size_t i = 0; i < tiaCompound_.size(); ++i) {
            Vector2 a = tiaCompound_[i];
            Vector2 b = tiaCompound_[(i + 1) % tiaCompound_.size()];
            Vector2 cp = ClosestPointOnSegment(p, a, b);
            best = std::min(best, std::hypot(p.x - cp.x, p.y - cp.y));
        }
        return best;
    };

    // Road clearance check over 3x3 spatial cells so wide highways & streets stay 100% unobstructed
    auto isNearAnyRoad = [&](Vector2 p, float margin) -> bool {
        int cx = static_cast<int>(std::floor(p.x / kCellSize));
        int cz = static_cast<int>(std::floor(p.y / kCellSize));
        for (int ox = -1; ox <= 1; ++ox) {
            for (int oz = -1; oz <= 1; ++oz) {
                auto it = roadGrid_.find(CellKey(cx + ox, cz + oz));
                if (it == roadGrid_.end()) continue;
                for (int idx : it->second) {
                    const RoadSeg& seg = roadSegs_[idx];
                    Vector2 cp = ClosestPointOnSegment(p, seg.a, seg.b);
                    float limit = seg.halfW + margin;
                    float dx = p.x - cp.x, dz = p.y - cp.y;
                    if (dx * dx + dz * dz < limit * limit) return true;
                }
            }
        }
        return false;
    };

    // Collect landmark exclusion zones in East Kathmandu
    std::vector<std::pair<Vector2, float>> exclZones;
    const std::pair<const char*, float> lmExcl[] = {
        {"pashupatinath", 46.0f}, {"boudhanath", 56.0f}, {"tinkune", 34.0f},
        {"koteshwor", 34.0f}, {"koteshwor_akashe_pul", 36.0f}, {"chabahil", 28.0f},
    };
    for (const auto& le : lmExcl) {
        if (HasLandmark(le.first)) exclZones.push_back({GetLandmarkPos(le.first), le.second});
    }
    exclZones.push_back({{1952.0f, -928.1f}, 30.0f}); // Golden Namaste Gate forecourt

    auto hashU32 = [](unsigned int x) -> unsigned int {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    };

    auto tryPlaceKathmanduHouse = [&](Vector2 c, float ux, float uz, float halfW, float halfD,
                                      float height, int style, bool insideTiaAllowed) -> bool {
        if (c.x < 1040.0f || c.x > 3160.0f || c.y < -2200.0f || c.y > 660.0f) return false;
        float nx = -uz, nz = ux;
        Vector2 corners[4] = {
            {c.x - ux * halfW - nx * halfD, c.y - uz * halfW - nz * halfD},
            {c.x + ux * halfW - nx * halfD, c.y + uz * halfW - nz * halfD},
            {c.x + ux * halfW + nx * halfD, c.y + uz * halfW + nz * halfD},
            {c.x - ux * halfW + nx * halfD, c.y - uz * halfW + nz * halfD},
        };

        float rad = std::hypot(halfW, halfD);

        if (!insideTiaAllowed) {
            if (PointInPolygon(c, tiaCompound_)) return false;
            if (distToTiaWall(c) < rad + 4.8f) return false;
            for (const auto& pt : corners) {
                if (PointInPolygon(pt, tiaCompound_)) return false;
            }
            // Keep Runway 02 south approach light corridor over Koteshwor clear
            float dxr = c.x - rwyMid.x, dzr = c.y - rwyMid.y;
            float sr = dxr * rux + dzr * ruz;
            float latr = dxr * rnx + dzr * rnz;
            if (sr < -1230.0f && sr > -1480.0f && std::abs(latr) < 38.0f + rad) return false;
        }

        // Check landmark exclusions
        for (const auto& ex : exclZones) {
            float dx = c.x - ex.first.x, dz = c.y - ex.first.y;
            if (dx * dx + dz * dz < (ex.second + rad) * (ex.second + rad)) return false;
        }

        // Check road clearance at center & all 4 corners
        if (isNearAnyRoad(c, std::max(halfW, halfD) + 1.8f)) return false;
        for (const auto& pt : corners) {
            if (isNearAnyRoad(pt, 2.2f)) return false;
        }

        // Keep parks and Bagmati / Manohara rivers completely clear
        for (const auto& wk : waters_) {
            if (PointInPolygon(c, wk.points)) return false;
            for (const auto& pt : corners) {
                if (PointInPolygon(pt, wk.points)) return false;
            }
        }
        for (const auto& pk : parks_) {
            if (PointInPolygon(c, pk.points)) return false;
        }

        // Check spatial occupancy against existing OSM & previously placed buildings
        int cx = static_cast<int>(std::floor(c.x / kOccCell));
        int cz = static_cast<int>(std::floor(c.y / kOccCell));
        for (int ox = -1; ox <= 1; ++ox) {
            for (int oz = -1; oz <= 1; ++oz) {
                auto it = occGrid.find(occKey(cx + ox, cz + oz));
                if (it == occGrid.end()) continue;
                for (const auto& oc : it->second) {
                    float minD = rad + oc.z + 1.6f;
                    float dx = c.x - oc.x, dz = c.y - oc.y;
                    if (dx * dx + dz * dz < minD * minD) return false;
                }
            }
        }

        Building b;
        b.height = height;
        b.style = style;
        b.footprint = {corners[0], corners[1], corners[2], corners[3]};
        ComputeBuildingBounds(b);
        buildings_.push_back(std::move(b));
        registerOcc(c, rad);
        return true;
    };

    size_t addedOutside = 0;
    size_t addedInside = 0;

    // PASS 1: Road-hugging Kathmandu commercial & residential rows lining Ring Road, Sinamangal, Tilganga,
    // Tinkune, Koteshwor, Gothatar & Pepsicola!
    unsigned int seed = 202607u;
    for (size_t ri = 0; ri < roads_.size(); ++ri) {
        const auto& r = roads_[ri];
        if (r.points.size() < 2) continue;
        bool isMain = (r.kind == "main" || r.kind == "secondary");
        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            if (std::max(a.x, b.x) < 1060.0f || std::min(a.x, b.x) > 3140.0f) continue;
            if (std::max(a.y, b.y) < -2180.0f || std::min(a.y, b.y) > 640.0f) continue;
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 10.0f) continue;
            float ux = dx / len, uz = dz / len;
            float nx = -uz, nz = ux;

            float s = 6.0f;
            while (s < len - 5.0f) {
                seed = hashU32(seed + static_cast<unsigned int>(ri * 97 + i * 13 + static_cast<int>(s)));
                float halfW = 4.2f + static_cast<float>(seed % 34) * 0.10f; // 8.4m..15.0m frontage
                float halfD = 4.2f + static_cast<float>((seed >> 6) % 24) * 0.10f; // 8.4m..13.2m depth
                float baseH = isMain ? 11.2f : 8.0f;
                float height = baseH + static_cast<float>((seed >> 11) % 4) * 2.9f;
                int style = static_cast<int>((seed >> 15) % 4);
                float setback = r.width * 0.5f + halfD + (isMain ? 3.2f : 2.6f);

                for (float side : {-1.0f, 1.0f}) {
                    Vector2 c{
                        a.x + ux * s + nx * side * setback,
                        a.y + uz * s + nz * side * setback
                    };
                    if (tryPlaceKathmanduHouse(c, ux, uz, halfW, halfD, height, style, false)) {
                        ++addedOutside;
                    }
                }
                s += halfW * 2.0f + 2.2f + static_cast<float>((seed >> 19) % 4) * 0.8f;
            }
        }
    }

    // PASS 2: Dense Kathmandu urban neighborhood infill blocks filling empty space all around TIA!
    // Covers Sinamangal, Tilganga, Gaushala, Tinkune, Koteshwor, Gothatar & Pepsicola right up to TIA walls!
    constexpr float kStep = 17.5f;
    for (float gx = 1120.0f; gx <= 3080.0f && addedOutside < 3200; gx += kStep) {
        for (float gz = -2050.0f; gz <= 560.0f && addedOutside < 3200; gz += kStep) {
            int ix = static_cast<int>((gx - 1120.0f) / kStep);
            int iz = static_cast<int>((gz - (-2050.0f)) / kStep);
            // Leave narrow organic Kathmandu galli breaks every 4th row/column so it doesn't look monolithic
            if ((ix % 5 == 0 && (iz + ix) % 2 == 0) || (iz % 5 == 0 && (ix % 3 == 0))) continue;

            unsigned int h = hashU32(static_cast<unsigned int>(ix * 73856093 ^ iz * 19349663 ^ 0x9e3779b9u));
            if ((h % 10) == 0) continue; // ~10% small courtyards/chowks for natural Nepali urban texture

            float jx = (static_cast<float>((h >> 4) % 100) / 100.0f - 0.5f) * 3.8f;
            float jz = (static_cast<float>((h >> 11) % 100) / 100.0f - 0.5f) * 3.8f;
            Vector2 c{gx + jx, gz + jz};

            // Orient residential blocks roughly parallel to the TIA/Ring-Road NNE grain or cardinal Kathmandu plots
            float ang = ((h >> 18) % 3 == 0) ? (-112.5f * DEG2RAD) : (static_cast<float>((h >> 20) % 4) * 0.08f - 0.12f);
            float ux = std::cos(ang), uz = std::sin(ang);
            float halfW = 3.9f + static_cast<float>((h >> 2) % 26) * 0.10f;  // 7.8..13.0m
            float halfD = 3.8f + static_cast<float>((h >> 8) % 22) * 0.10f;  // 7.6..12.0m
            // Slightly taller along Sinamangal/Ring Road west of TIA, classic 2.5-4.5 storey east in Pepsicola/Gothatar
            bool westSide = (c.x < 1940.0f);
            float height = (westSide ? 9.6f : 7.8f) + static_cast<float>((h >> 14) % 4) * 2.8f;
            int style = static_cast<int>((h >> 22) % 4);

            if (tryPlaceKathmanduHouse(c, ux, uz, halfW, halfD, height, style, false)) {
                ++addedOutside;
            }
        }
    }

    // PASS 3: Auxiliary Airport Support & Operations Buildings INSIDE TIA Compound (CAAN, VIP Lounge,
    // Airport Police HQ, Immigration Annex, Ground Handling & Domestic Operations Offices!)
    struct TiaAuxBldg { Vector2 pos; float ux; float uz; float hw; float hd; float h; int style; };
    const TiaAuxBldg tiaAux[] = {
        // VVIP / Diplomatic Reception Pavilion (between International Terminal & Cargo Complex)
        {rwyPt(-92.0f, -156.0f),  rux, ruz, 13.5f,  9.0f,  9.5f, 0},
        // International Departures South Extension / Airline Offices
        {rwyPt(-122.0f, -224.0f), rux, ruz, 14.0f,  8.5f, 10.5f, 1},
        // Airport Police & Immigration Security HQ (south of TIA Access Boulevard, east of Namaste Gate)
        {{2032.0f, -876.0f},      1.0f, 0.0f, 15.0f, 9.5f, 11.2f, 0},
        // CAAN Civil Aviation Operations Office (north of TIA Access Boulevard, east of Namaste Gate)
        {{2036.0f, -974.0f},      1.0f, 0.0f, 16.0f, 9.5f, 12.0f, 1},
        // Ground-Handling & Baggage Services Block (between International & Domestic Terminals)
        {rwyPt( 92.0f, -162.0f),  rux, ruz, 12.0f,  8.5f,  8.8f, 1},
        // Domestic Airline Ticketing & Crew Operations Block (west of Domestic Forecourt)
        {rwyPt(165.0f, -242.0f),  rux, ruz, 15.5f,  9.0f,  9.8f, 0},
        // Domestic Cargo & Courier Shed (north of Domestic Terminal)
        {rwyPt(246.0f, -164.0f),  rux, ruz, 13.0f,  9.5f,  8.4f, 2},
        // Airport Meteorological & Radar Annex (near Hangar / Fuel road)
        {rwyPt(292.0f, -228.0f),  rux, ruz, 11.0f,  8.0f,  9.2f, 1},
        // Cargo Freight Forwarders & Customs Clearing Plaza (west of Cargo Complex)
        {rwyPt(-186.0f, -238.0f), rux, ruz, 16.0f,  9.5f,  9.5f, 2},
        // Airport Staff Canteen & Shuttle Terminal Office (south-west Boulevard corner)
        {{2045.0f, -826.0f},      1.0f, 0.0f, 12.0f,  8.0f,  8.6f, 0},
    };
    for (const auto& ab : tiaAux) {
        if (tryPlaceKathmanduHouse(ab.pos, ab.ux, ab.uz, ab.hw, ab.hd, ab.h, ab.style, true)) {
            ++addedInside;
        }
    }

    std::cout << "[CityMap] Populated " << addedOutside
              << " dense Kathmandu urban buildings around TIA (Sinamangal/Tilganga/Tinkune/Koteshwor/Pepsicola/Gothatar) & "
              << addedInside << " interior TIA airport support buildings.\n";
}

void CityMap::BuildBusStands() {
    busStands_.clear();
    if (roads_.empty()) return;

    auto isInsideAnyBuilding = [&](Vector2 p, float margin) -> bool {
        int cx = static_cast<int>(std::floor(p.x / kCellSize));
        int cz = static_cast<int>(std::floor(p.y / kCellSize));
        for (int ox = -1; ox <= 1; ++ox) {
            for (int oz = -1; oz <= 1; ++oz) {
                auto it = grid_.find(CellKey(cx + ox, cz + oz));
                if (it == grid_.end()) continue;
                for (int idx : it->second) {
                    const auto& b = buildings_[idx];
                    if (p.x < b.minBounds.x - margin || p.x > b.maxBounds.x + margin ||
                        p.y < b.minBounds.y - margin || p.y > b.maxBounds.y + margin) continue;
                    if (PointInPolygon(p, b.footprint)) return true;
                    // Also check distance to footprint edges
                    const size_t n = b.footprint.size();
                    for (size_t i = 0; i < n; ++i) {
                        Vector2 cp = ClosestPointOnSegment(p, b.footprint[i], b.footprint[(i + 1) % n]);
                        float dx = p.x - cp.x, dz = p.y - cp.y;
                        if (dx * dx + dz * dz < margin * margin) return true;
                    }
                }
            }
        }
        return false;
    };

    auto isPointBlockedForBusStand = [&](Vector2 p) -> bool {
        if (!tiaCompound_.empty() && PointInPolygon(p, tiaCompound_)) return true;
        if (!biccCompound_.empty() && PointInPolygon(p, biccCompound_)) return true;
        if (!singhaDurbarCompound_.empty() && PointInPolygon(p, singhaDurbarCompound_)) return true;
        if (!narayanhitiCompound_.empty() && PointInPolygon(p, narayanhitiCompound_)) return true;
        if (IsPointInWater(p, 1.8f)) return true;
        // Keep clear of river bridges, Gwarko Flyover ramps & major chowk centers
        if (GetBridgeLift(p.x, p.y) > 0.05f) return true;
        if (gwarkoFlyover_.enabled) {
            float rx = p.x - gwarkoFlyover_.center.x;
            float rz = p.y - gwarkoFlyover_.center.y;
            float s = rx * gwarkoFlyover_.dir.x + rz * gwarkoFlyover_.dir.y;
            float lat = rx * (-gwarkoFlyover_.dir.y) + rz * gwarkoFlyover_.dir.x - GwarkoCurveLat(s);
            if (std::abs(s) <= gwarkoFlyover_.halfDeckLen + gwarkoFlyover_.rampLen + 14.0f &&
                std::abs(lat) <= gwarkoFlyover_.halfWidth + 5.5f) {
                return true;
            }
        }
        return false;
    };

    auto tryAddBusStand = [&](Vector2 roadCenterPt, Vector2 uDir, Vector2 nDir, float side,
                              float roadHalfW, const std::string& label, float minSpacing) -> bool {
        // Place bus stand on the raised footpath: front posts ~0.6m behind curb, back panel ~2.6m behind curb
        const float latOffsets[2] = {roadHalfW + 1.55f, roadHalfW + 1.18f};
        for (float latOff : latOffsets) {
            Vector2 bsPos{
                roadCenterPt.x + nDir.x * side * latOff,
                roadCenterPt.y + nDir.y * side * latOff
            };

            if (isPointBlockedForBusStand(bsPos)) continue;

            // Check distance to already placed bus stands
            bool tooClose = false;
            for (const auto& existing : busStands_) {
                float d = std::hypot(bsPos.x - existing.pos.x, bsPos.y - existing.pos.y);
                if (d < minSpacing) { tooClose = true; break; }
            }
            if (tooClose) return false;

            // Shelter is 7.2m wide along road tangent: ensure entire footprint stays off all road asphalt!
            Vector2 endL{bsPos.x - uDir.x * 3.5f, bsPos.y - uDir.y * 3.5f};
            Vector2 endR{bsPos.x + uDir.x * 3.5f, bsPos.y + uDir.y * 3.5f};
            Vector2 frontC{bsPos.x - nDir.x * side * 0.90f, bsPos.y - nDir.y * side * 0.90f};
            if (IsPointOnRoadAsphalt(bsPos, 0.25f) ||
                IsPointOnRoadAsphalt(endL, 0.25f) ||
                IsPointOnRoadAsphalt(endR, 0.25f) ||
                IsPointOnRoadAsphalt(frontC, 0.05f)) {
                continue;
            }

            // Ensure shelter doesn't clip into an existing OSM building
            if (isInsideAnyBuilding(bsPos, 1.35f) ||
                isInsideAnyBuilding(endL, 0.90f) ||
                isInsideAnyBuilding(endR, 0.90f)) {
                continue;
            }

            // Facing direction points from the shelter OUT toward the road carriageway
            Vector2 roadFacing{-nDir.x * side, -nDir.y * side};
            float yawDeg = std::atan2(roadFacing.x, roadFacing.y) * RAD2DEG;

            BusStandProp prop;
            prop.pos = bsPos;
            prop.yawDeg = yawDeg;
            prop.roadDir = uDir;
            prop.roadFacing = roadFacing;
            prop.roadHalfW = roadHalfW;
            prop.name = label;
            busStands_.push_back(std::move(prop));
            return true;
        }
        return false;
    };

    // Helper: snap a curated Kathmandu bus stop near a target world point onto the closest main/secondary road
    auto placeNamedBusStopNear = [&](Vector2 target, const std::string& label, bool bothSides) {
        int bestR = -1, bestS = -1;
        float bestDist = 140.0f;
        Vector2 bestProj{0, 0};
        for (size_t ri = 0; ri < roads_.size(); ++ri) {
            const auto& r = roads_[ri];
            if (r.kind != "main" && r.kind != "secondary") continue;
            if (r.points.size() < 2) continue;
            for (size_t i = 0; i + 1 < r.points.size(); ++i) {
                Vector2 a = r.points[i], b = r.points[i + 1];
                float len = std::hypot(b.x - a.x, b.y - a.y);
                if (len < 12.0f) continue;
                Vector2 cp = ClosestPointOnSegment(target, a, b);
                float d = std::hypot(cp.x - target.x, cp.y - target.y);
                if (r.kind == "secondary") d += 18.0f; // Strongly prefer main highway bus bays
                if (d < bestDist) {
                    bestDist = d;
                    bestR = static_cast<int>(ri);
                    bestS = static_cast<int>(i);
                    bestProj = cp;
                }
            }
        }
        if (bestR < 0) return;
        const auto& r = roads_[bestR];
        Vector2 a = r.points[bestS], b = r.points[bestS + 1];
        float dx = b.x - a.x, dz = b.y - a.y;
        float len = std::hypot(dx, dz);
        Vector2 uDir{dx / len, dz / len};
        Vector2 nDir{-uDir.y, uDir.x};
        float halfW = r.width * 0.5f;

        float baseT = ((bestProj.x - a.x) * uDir.x + (bestProj.y - a.y) * uDir.y);
        const float shifts[5] = {0.0f, 16.0f, -16.0f, 32.0f, -32.0f};
        for (float side : {1.0f, -1.0f}) {
            bool placed = false;
            for (float sh : shifts) {
                float t = std::clamp(baseT + sh, 6.0f, std::max(6.0f, len - 6.0f));
                Vector2 rp{a.x + uDir.x * t, a.y + uDir.y * t};
                if (tryAddBusStand(rp, uDir, nDir, side, halfW, label, 28.0f)) {
                    placed = true;
                    break;
                }
            }
            if (placed && !bothSides) break;
        }
    };

    // 1. Curated Iconic Kathmandu & Lalitpur Bus Stands (New Baneshwor, Maitighar, Thapathali, Pulchowk, Patan, etc.)
    if (HasLandmark("baneshwor_chowk")) {
        Vector2 bc = GetLandmarkPos("baneshwor_chowk");
        placeNamedBusStopNear({bc.x - 52.0f, bc.y - 6.0f}, "New Baneshwor West Stop", true);
        placeNamedBusStopNear({bc.x + 62.0f, bc.y + 12.0f}, "New Baneshwor East Stop", true);
    }
    if (HasLandmark("civil_hospital")) {
        Vector2 ch = GetLandmarkPos("civil_hospital");
        placeNamedBusStopNear({ch.x - 25.0f, ch.y - 35.0f}, "Civil Hospital / Minbhawan Stop", true);
    }
    if (HasLandmark("bijulibazar_bridge")) {
        Vector2 bb = GetLandmarkPos("bijulibazar_bridge");
        placeNamedBusStopNear({bb.x - 85.0f, bb.y - 25.0f}, "Bijulibazar Stop", true);
    }
    if (HasLandmark("maitighar")) {
        Vector2 mg = GetLandmarkPos("maitighar");
        placeNamedBusStopNear({mg.x + 78.0f, mg.y + 20.0f}, "Maitighar Mandala Stop", true);
        placeNamedBusStopNear({mg.x - 55.0f, mg.y + 62.0f}, "Maitighar - Thapathali Stop", true);
    }
    if (HasLandmark("thapathali")) {
        Vector2 th = GetLandmarkPos("thapathali");
        placeNamedBusStopNear({th.x + 25.0f, th.y - 45.0f}, "Thapathali Stop", true);
    }
    // Kupondole -> Pulchowk -> Jawalakhel -> Patan bus corridor (iconic Sajha / Safa Tempo route!)
    placeNamedBusStopNear({-1695.0f, 320.0f}, "Kupondole Bus Stop", true);
    placeNamedBusStopNear({-1575.0f, 740.0f}, "Pulchowk Campus Bus Stand", true);
    placeNamedBusStopNear({-1520.0f, 1080.0f}, "Pulchowk Labim Stop", true);
    placeNamedBusStopNear({-1395.0f, 1450.0f}, "Jawalakhel Bus Stand", true);
    if (HasLandmark("patan_durbar")) {
        placeNamedBusStopNear(GetLandmarkPos("patan_durbar"), "Patan Dhoka / Lagankhel Stop", true);
    }
    if (HasLandmark("tinkune")) {
        Vector2 tk = GetLandmarkPos("tinkune");
        placeNamedBusStopNear({tk.x - 65.0f, tk.y - 10.0f}, "Tinkune Stop", true);
    }
    if (HasLandmark("koteshwor")) {
        Vector2 kt = GetLandmarkPos("koteshwor");
        placeNamedBusStopNear({kt.x - 45.0f, kt.y - 55.0f}, "Koteshwor Bus Stand", true);
    }
    if (HasLandmark("dashrath_stadium")) {
        placeNamedBusStopNear(GetLandmarkPos("dashrath_stadium"), "Tripureshwor Bus Stand", true);
    }
    if (HasLandmark("dharahara")) {
        placeNamedBusStopNear(GetLandmarkPos("dharahara"), "Sundhara NAC Bus Stand", true);
    }
    if (HasLandmark("ghantaghar")) {
        placeNamedBusStopNear(GetLandmarkPos("ghantaghar"), "Ratna Park Bus Stand", true);
    }
    if (HasLandmark("durbar_marg")) {
        placeNamedBusStopNear(GetLandmarkPos("durbar_marg"), "Durbar Marg Stop", false);
    }
    if (HasLandmark("kalanki_underpass")) {
        Vector2 kl = GetLandmarkPos("kalanki_underpass");
        placeNamedBusStopNear({kl.x + 75.0f, kl.y + 10.0f}, "Kalanki Bus Stand", true);
    }
    if (HasLandmark("chabahil")) {
        placeNamedBusStopNear(GetLandmarkPos("chabahil"), "Chabahil Bus Stand", true);
    }

    // 2. City-wide roadside Kathmandu Pratikshalaya bus shelters along main & major secondary roads
    constexpr size_t kMaxBusStands = 140;
    for (size_t ri = 0; ri < roads_.size() && busStands_.size() < kMaxBusStands; ++ri) {
        const auto& r = roads_[ri];
        if (r.kind != "main" || r.points.size() < 2) continue;
        float halfW = r.width * 0.5f;
        float accum = 65.0f;
        for (size_t i = 0; i + 1 < r.points.size() && busStands_.size() < kMaxBusStands; ++i) {
            Vector2 a = r.points[i], b = r.points[i + 1];
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 12.0f) continue;
            accum += len;
            if (accum < 165.0f) continue;
            accum = 0.0f;

            Vector2 uDir{dx / len, dz / len};
            Vector2 nDir{-uDir.y, uDir.x};
            Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
            if (mid.x < -4200.0f || mid.x > 2600.0f || mid.y < -3800.0f || mid.y > 2800.0f) continue;

            float side = ((ri + i) % 2 == 0) ? 1.0f : -1.0f;
            std::string distName = GetDistrictName(mid) + " Bus Stop";
            if (!tryAddBusStand(mid, uDir, nDir, side, halfW, distName, 115.0f)) {
                tryAddBusStand(mid, uDir, nDir, -side, halfW, distName, 115.0f);
            }
        }
    }

    std::cout << "[CityMap] Placed " << busStands_.size()
              << " Kathmandu Pratikshalaya bus stands with road-facing shelters & BUS BAY markings.\n";
}

void CityMap::PopulateKathmanduUrbanInfill() {
    if (roads_.empty()) return;

    // Fast 16m spatial occupancy grid for ALL existing OSM + TIA buildings so infill packs tightly without overlap
    constexpr float kOccCell = 16.0f;
    std::unordered_map<long long, std::vector<Vector3>> occGrid; // (x, z, effectiveRadius)
    occGrid.reserve(buildings_.size() / 2 + 1024);
    auto occKey = [](int cx, int cz) -> long long {
        return (static_cast<long long>(cx) << 32) ^ static_cast<unsigned int>(cz);
    };
    auto registerOcc = [&](Vector2 c, float rad) {
        int cx = static_cast<int>(std::floor(c.x / kOccCell));
        int cz = static_cast<int>(std::floor(c.y / kOccCell));
        occGrid[occKey(cx, cz)].push_back({c.x, c.y, rad});
    };
    for (const auto& b : buildings_) {
        float w = b.maxBounds.x - b.minBounds.x;
        float d = b.maxBounds.y - b.minBounds.y;
        float rad = std::clamp(0.45f * (w + d), 3.6f, 18.0f);
        registerOcc(b.center, rad);
    }

    // Landmark & junction exclusion zones (matches ClearHeroLandmarkSightlines + major chowks)
    std::vector<std::pair<Vector2, float>> exclZones;
    const std::pair<const char*, float> lmExcl[] = {
        {"sansad_bhawan", 50.0f}, {"civil_hospital", 38.0f}, {"maitighar", 30.0f},
        {"singha_durbar", 118.0f}, {"narayanhiti", 98.0f}, {"nagpokhari", 34.0f},
        {"naxal_bhagwati", 24.0f}, {"fun_park", 38.0f}, {"shahid_gate", 20.0f},
        {"dashrath_stadium", 66.0f}, {"dharahara", 30.0f}, {"ghantaghar", 22.0f},
        {"asan", 20.0f}, {"basantapur", 26.0f}, {"patan_durbar", 26.0f},
        {"pashupatinath", 36.0f}, {"boudhanath", 52.0f}, {"swayambhunath", 42.0f},
        {"everest_hotel", 29.0f}, {"eyeplex_mall", 22.0f}, {"baneshwor_plaza", 22.0f},
        {"liverpool_college", 25.0f}, {"bijulibazar_bridge", 36.0f}, {"kalanki_underpass", 46.0f},
        {"airport", 95.0f}, {"baneshwor_chowk", 24.0f}, {"tinkune", 32.0f},
        {"koteshwor", 32.0f}, {"thapathali", 22.0f}, {"sajan_garage", 20.0f},
        {"akashe_pul", 24.0f}, {"koteshwor_akashe_pul", 24.0f}, {"kamalpokhari", 36.0f},
    };
    for (const auto& le : lmExcl) {
        if (HasLandmark(le.first)) exclZones.push_back({GetLandmarkPos(le.first), le.second});
    }
    if (loadedFromOSM_ && HasLandmark("naxal_bhagwati")) {
        exclZones.push_back({kNaxalOfficePos, 26.0f});
    }
    if (loadedFromOSM_) {
        for (const auto& ap : kCentralAkashePuls) {
            exclZones.push_back({ap.pos, 22.0f});
        }
    }

    // Fast bus stand proximity check (keep footpath shelters completely unobstructed!)
    constexpr float kBusCell = 25.0f;
    std::unordered_map<long long, std::vector<Vector2>> busGrid;
    for (const auto& bs : busStands_) {
        int cx = static_cast<int>(std::floor(bs.pos.x / kBusCell));
        int cz = static_cast<int>(std::floor(bs.pos.y / kBusCell));
        busGrid[occKey(cx, cz)].push_back(bs.pos);
    }
    auto isNearBusStand = [&](Vector2 p, float rad) -> bool {
        int cx = static_cast<int>(std::floor(p.x / kBusCell));
        int cz = static_cast<int>(std::floor(p.y / kBusCell));
        float lim = rad + 1.6f;
        float limSq = lim * lim;
        for (int ox = -1; ox <= 1; ++ox) {
            for (int oz = -1; oz <= 1; ++oz) {
                auto it = busGrid.find(occKey(cx + ox, cz + oz));
                if (it == busGrid.end()) continue;
                for (const auto& bp : it->second) {
                    float dx = p.x - bp.x, dz = p.y - bp.y;
                    if (dx * dx + dz * dz < limSq) return true;
                }
            }
        }
        return false;
    };

    // Road clearance check over 3x3 cells respecting raised footpaths (2.35m on wide roads, 1.55m on narrower streets!)
    auto isNearAnyRoadOrFootpath = [&](Vector2 p, float extra) -> bool {
        int cx = static_cast<int>(std::floor(p.x / kCellSize));
        int cz = static_cast<int>(std::floor(p.y / kCellSize));
        for (int ox = -1; ox <= 1; ++ox) {
            for (int oz = -1; oz <= 1; ++oz) {
                auto it = roadGrid_.find(CellKey(cx + ox, cz + oz));
                if (it == roadGrid_.end()) continue;
                for (int idx : it->second) {
                    const RoadSeg& seg = roadSegs_[idx];
                    Vector2 cp = ClosestPointOnSegment(p, seg.a, seg.b);
                    float footpathPad = seg.isWide ? 2.45f : 1.45f;
                    float limit = seg.halfW + footpathPad + extra;
                    float dx = p.x - cp.x, dz = p.y - cp.y;
                    if (dx * dx + dz * dz < limit * limit) return true;
                }
            }
        }
        return false;
    };

    auto hashU32 = [](unsigned int x) -> unsigned int {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x;
    };

    auto tryPlaceUrbanBuilding = [&](Vector2 c, float ux, float uz, float halfW, float halfD,
                                     float height, int style) -> bool {
        if (c.x < -4200.0f || c.x > 2400.0f || c.y < -3800.0f || c.y > 2900.0f) return false;
        float nx = -uz, nz = ux;
        Vector2 corners[4] = {
            {c.x - ux * halfW - nx * halfD, c.y - uz * halfW - nz * halfD},
            {c.x + ux * halfW - nx * halfD, c.y + uz * halfW - nz * halfD},
            {c.x + ux * halfW + nx * halfD, c.y + uz * halfW + nz * halfD},
            {c.x - ux * halfW + nx * halfD, c.y - uz * halfW + nz * halfD},
        };

        float rad = std::hypot(halfW, halfD);
        float effRad = 0.5f * (halfW + halfD) * 1.12f;

        // Protect walled compounds (BICC Parliament, TIA Airport, Singha Durbar, Narayanhiti Palace)
        if (!biccCompound_.empty()) {
            if (PointInPolygon(c, biccCompound_)) return false;
            for (const auto& pt : corners) if (PointInPolygon(pt, biccCompound_)) return false;
        }
        if (!tiaCompound_.empty()) {
            if (PointInPolygon(c, tiaCompound_)) return false;
            for (const auto& pt : corners) if (PointInPolygon(pt, tiaCompound_)) return false;
        }
        if (!singhaDurbarCompound_.empty()) {
            if (PointInPolygon(c, singhaDurbarCompound_)) return false;
            for (const auto& pt : corners) if (PointInPolygon(pt, singhaDurbarCompound_)) return false;
        }
        if (!narayanhitiCompound_.empty()) {
            if (PointInPolygon(c, narayanhitiCompound_)) return false;
            for (const auto& pt : corners) if (PointInPolygon(pt, narayanhitiCompound_)) return false;
        }

        // Keep clear of hero landmarks, chowks & bus stands
        for (const auto& ex : exclZones) {
            float dx = c.x - ex.first.x, dz = c.y - ex.first.y;
            float lim = ex.second + rad;
            if (dx * dx + dz * dz < lim * lim) return false;
        }
        if (isNearBusStand(c, rad)) return false;

        // Ensure building hugs cleanly behind footpath without EVER touching road asphalt or footpath surface
        if (isNearAnyRoadOrFootpath(c, std::min(halfW, halfD) - 0.15f)) return false;
        for (const auto& pt : corners) {
            if (isNearAnyRoadOrFootpath(pt, 0.25f)) return false;
        }

        // Protect rivers (both ribbon & polygon), ponds, Gwarko Flyover ramps & parks
        if (IsPointInWater(c, 2.2f)) return false;
        for (const auto& pt : corners) {
            if (IsPointInWater(pt, 1.5f)) return false;
        }
        if (gwarkoFlyover_.enabled) {
            auto hitsFlyover = [&](Vector2 p) -> bool {
                float rx = p.x - gwarkoFlyover_.center.x;
                float rz = p.y - gwarkoFlyover_.center.y;
                float s = rx * gwarkoFlyover_.dir.x + rz * gwarkoFlyover_.dir.y;
                float lat = rx * (-gwarkoFlyover_.dir.y) + rz * gwarkoFlyover_.dir.x - GwarkoCurveLat(s);
                return (std::abs(s) <= gwarkoFlyover_.halfDeckLen + gwarkoFlyover_.rampLen + 16.0f &&
                        std::abs(lat) <= gwarkoFlyover_.halfWidth + 6.5f);
            };
            if (hitsFlyover(c)) return false;
            for (const auto& pt : corners) if (hitsFlyover(pt)) return false;
        }
        for (const auto& pk : parks_) {
            if (PointInPolygon(c, pk.points)) return false;
            for (const auto& pt : corners) if (PointInPolygon(pt, pk.points)) return false;
        }

        // Tight wall-to-wall Kathmandu building occupancy check
        int cx = static_cast<int>(std::floor(c.x / kOccCell));
        int cz = static_cast<int>(std::floor(c.y / kOccCell));
        for (int ox = -1; ox <= 1; ++ox) {
            for (int oz = -1; oz <= 1; ++oz) {
                auto it = occGrid.find(occKey(cx + ox, cz + oz));
                if (it == occGrid.end()) continue;
                for (const auto& oc : it->second) {
                    float minD = (effRad + oc.z) * 0.88f + 0.45f;
                    float dx = c.x - oc.x, dz = c.y - oc.y;
                    if (dx * dx + dz * dz < minD * minD) return false;
                }
            }
        }

        Building b;
        b.height = height;
        b.style = style;
        b.footprint = {corners[0], corners[1], corners[2], corners[3]};
        ComputeBuildingBounds(b);
        buildings_.push_back(std::move(b));
        registerOcc(c, effRad);
        return true;
    };

    size_t addedTotal = 0;
    constexpr size_t kMaxInfillBuildings = 10500;
    unsigned int seed = 2026984u;

    // Helper: pack continuous Kathmandu commercial/residential rows along a road list matching filter
    auto populateRoadTier = [&](int tier) {
        // tier 0: Core valley main roads (Baneshwor/Maitighar/Thapathali/Pulchowk/Patan/Tinkune/RatnaPark/Thamel)
        // tier 1: Core valley secondary roads + outer main roads
        // tier 2: Core valley residential roads (dense backstreets around Baneshwor & Pulchowk!)
        for (size_t ri = 0; ri < roads_.size() && addedTotal < kMaxInfillBuildings; ++ri) {
            const auto& r = roads_[ri];
            if (r.points.size() < 2) continue;
            bool isMain = (r.kind == "main");
            bool isSec  = (r.kind == "secondary");
            bool isRes  = (r.kind == "residential");
            if (tier == 0 && !isMain) continue;
            if (tier == 1 && !isSec && !isMain) continue;
            if (tier == 2 && !isRes) continue;

            float footpathW = isMain ? 2.35f : (isSec ? 1.75f : 1.15f);

            for (size_t i = 0; i + 1 < r.points.size() && addedTotal < kMaxInfillBuildings; ++i) {
                Vector2 a = r.points[i], b = r.points[i + 1];
                Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};

                // Skip TIA region already densely populated by PopulateKathmanduAirportSurroundings()
                if (mid.x > 1420.0f && mid.y < 120.0f && mid.y > -2050.0f) continue;

                bool inCore = (mid.x >= -2900.0f && mid.x <= 1550.0f &&
                               mid.y >= -2600.0f && mid.y <= 2250.0f);
                if (tier == 0 && !inCore) continue;
                if (tier == 1 && isMain && inCore) continue; // Already done in tier 0
                if (tier == 2 && !inCore) continue;

                float dx = b.x - a.x, dz = b.y - a.y;
                float len = std::hypot(dx, dz);
                if (len < 7.0f) continue;
                float ux = dx / len, uz = dz / len;
                float nx = -uz, nz = ux;

                float s = 4.2f;
                while (s < len - 3.5f && addedTotal < kMaxInfillBuildings) {
                    seed = hashU32(seed + static_cast<unsigned int>(ri * 131 + i * 19 + static_cast<int>(s * 2.0f)));
                    float halfW = (isMain ? 4.2f : 3.7f) + static_cast<float>(seed % 22) * 0.10f; // 7.4..12.8m frontage
                    float halfD = (isMain ? 4.4f : 3.9f) + static_cast<float>((seed >> 5) % 20) * 0.10f;
                    float baseH = isMain ? 11.4f : (isSec ? 9.4f : 7.8f);
                    float height = baseH + static_cast<float>((seed >> 11) % 4) * 2.85f;
                    int style = static_cast<int>((seed >> 15) % 4);

                    // Row 1: hugs flush behind the raised footpath!
                    float setback1 = r.width * 0.5f + footpathW + halfD + 0.35f;
                    for (float side : {-1.0f, 1.0f}) {
                        Vector2 c1{
                            a.x + ux * s + nx * side * setback1,
                            a.y + uz * s + nz * side * setback1
                        };
                        if (tryPlaceUrbanBuilding(c1, ux, uz, halfW, halfD, height, style)) {
                            ++addedTotal;
                        }
                        // Row 2: second-tier backing Kathmandu houses in the core Baneshwor/Pulchowk/Patan/Central valley!
                        if (inCore && (isMain || isSec) && addedTotal < kMaxInfillBuildings) {
                            unsigned int h2 = hashU32(seed ^ (side > 0 ? 0x51a3u : 0x9b71u));
                            if ((h2 % 7) != 0) { // Keep ~14% tiny courtyard/galli air shafts
                                float hw2 = 3.8f + static_cast<float>(h2 % 20) * 0.10f;
                                float hd2 = 3.8f + static_cast<float>((h2 >> 6) % 18) * 0.10f;
                                float hh2 = 8.8f + static_cast<float>((h2 >> 12) % 4) * 2.75f;
                                int st2 = static_cast<int>((h2 >> 16) % 4);
                                float setback2 = setback1 + halfD + hd2 + 2.4f;
                                Vector2 c2{
                                    a.x + ux * s + nx * side * setback2,
                                    a.y + uz * s + nz * side * setback2
                                };
                                if (tryPlaceUrbanBuilding(c2, ux, uz, hw2, hd2, hh2, st2)) {
                                    ++addedTotal;
                                }
                            }
                        }
                    }
                    // Tight Kathmandu attached-shophouse rhythm (only 0.65m .. 1.45m between neighboring buildings!)
                    s += halfW * 2.0f + 0.65f + static_cast<float>((seed >> 19) % 4) * 0.25f;
                }
            }
        }
    };

    populateRoadTier(0);
    populateRoadTier(1);
    populateRoadTier(2);

    std::cout << "[CityMap] Populated " << addedTotal
              << " dense Kathmandu roadside urban buildings across Baneshwor, Maitighar, Thapathali, Pulchowk, Patan & Ring Road.\n";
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
    busStands_.clear();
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

    // Add paved TIA Airport Access Boulevard + Internal Domestic Terminal & Cargo Loop Roads!
    if (HasLandmark("airport")) {
        const Vector2 ap = GetLandmarkPos("airport");
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{ap.x + rnx * 145.0f, ap.y + rnz * 145.0f};
        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };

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

        // Internal TIA Domestic Terminal Avenue: branches north from Arrivals Forecourt -> Domestic Terminal -> Parking Loop
        Road domRoad;
        domRoad.kind = "secondary";
        domRoad.name = "TIA Domestic Terminal Avenue";
        domRoad.width = 9.0f;
        domRoad.points = {
            {2264.0f, -920.0f},
            rwyPt( 52.0f, -184.0f),
            rwyPt(115.0f, -186.0f),
            rwyPt(175.0f, -186.0f), // Right outside TIA Domestic Terminal Canopy!
            rwyPt(222.0f, -196.0f),
            rwyPt(205.0f, -214.0f),
            rwyPt(130.0f, -212.0f),
            rwyPt( 55.0f, -212.0f),
            {2210.0f, -921.8f},
        };
        roads_.push_back(std::move(domRoad));

        // Internal TIA Cargo & South Parking Link Road: branches south from Arrivals Forecourt -> Cargo Complex -> Boulevard
        Road cargoRoad;
        cargoRoad.kind = "secondary";
        cargoRoad.name = "TIA Air Cargo & Customs Road";
        cargoRoad.width = 8.5f;
        cargoRoad.points = {
            {2264.0f, -920.0f},
            rwyPt( -54.0f, -184.0f),
            rwyPt(-118.0f, -186.0f),
            rwyPt(-175.0f, -186.0f), // Right outside TIA Air Cargo & Customs Docks!
            rwyPt(-212.0f, -206.0f),
            rwyPt(-140.0f, -212.0f),
            {2188.0f, -906.0f},
            {2188.0f, -922.4f},
        };
        roads_.push_back(std::move(cargoRoad));
    }

    // Complete & normalize closely-spaced dual carriageways along Prithvi Path (Singha Durbar <-> Bhadrakali),
    // Kanti Path South (Shahid Gate -> Tripureshwor), Tripureshwor -> Thapathali -> Maitighar, and tight
    // slip-lanes on the Ratna Park / Rani Pokhari / Tundikhel Ring so parallel carriageways meet with ZERO overlap!
    if (loadedFromOSM_) {
        for (auto& r : roads_) {
            if (r.kind != "main" || r.points.size() < 2) continue;
            bool inPrithvi = true;
            bool inKantiSouth = true;
            bool inTripThap = true;
            for (const auto& pt : r.points) {
                if (pt.x < -1815.0f || pt.x > -1395.0f || pt.y < -1212.0f || pt.y > -1104.0f) {
                    inPrithvi = false;
                }
                if (pt.x < -2222.0f || pt.x > -2120.0f || pt.y < -1265.0f || pt.y > -602.0f) {
                    inKantiSouth = false;
                }
                if (pt.x < -2156.0f || pt.x > -1530.0f || pt.y < -705.0f || pt.y > -245.0f) {
                    inTripThap = false;
                }
            }
            if (inPrithvi && r.width > 7.0f) {
                // Prithvi Path N & S carriageways are 6.97m-7.7m apart center-to-center: 6.8m (halfW=3.4m) guarantees ZERO overlap!
                r.width = 6.8f;
                continue;
            }
            if (inKantiSouth && r.width > 7.0f) {
                // Kanti Path South (Shahid Gate -> Tripureshwor) dual carriageways are ~5.0m-5.6m apart center-to-center
                r.width = 6.6f;
                continue;
            }
            if (inTripThap && r.width > 12.0f) {
                // Tripureshwor Marg -> Thapathali Sadak -> Maitighar paired carriageways (~4.1m-5.6m spacing)
                r.width = 7.4f;
                continue;
            }
            // Tight parallel slip-lanes at Bhadrakali (Samblaze/W loop), Bir Hospital bus bay, and Jamal NW split
            Vector2 mid{0.0f, 0.0f};
            for (const auto& pt : r.points) { mid.x += pt.x; mid.y += pt.y; }
            mid.x /= static_cast<float>(r.points.size());
            mid.y /= static_cast<float>(r.points.size());
            const bool isBhadrakaliSlip = (mid.x > -1920.0f && mid.x < -1825.0f && mid.y > -1250.0f && mid.y < -1175.0f && r.points.size() <= 9);
            const bool isBirBay = (mid.x > -2190.0f && mid.x < -2168.0f && mid.y > -1776.0f && mid.y < -1690.0f);
            const bool isJamalSplit = (mid.x > -2115.0f && mid.x < -2060.0f && mid.y > -2275.0f && mid.y < -2224.0f);
            if ((isBhadrakaliSlip || isBirBay || isJamalSplit) && r.width > 8.6f) {
                r.width = 8.2f;
            }
        }

        // Complete tiny OSM junction connectors on the Sundhara & Durbar Marg / Jamal ring transitions
        auto addConnector = [&](const char* name, float w, std::initializer_list<Vector2> pts, const char* kind = "main") {
            Road rd;
            rd.kind = kind;
            rd.name = name;
            rd.width = w;
            rd.points.assign(pts.begin(), pts.end());
            roads_.push_back(std::move(rd));
        };
        // Smooth Sundhara slip-lane join between Kanti Path (road[1110]) & Sundhara curve (road[1270])
        addConnector("Sundhara Connector", 9.0f, {{-2208.8f, -1217.7f}, {-2207.5f, -1247.6f}, {-2205.1f, -1274.5f}});
        // Smooth Durbar Marg / Jamal roundabout join (bridging 3.4m OSM gaps on road[1163] <-> road[292] / road[1164])
        addConnector("Durbar Marg Roundabout Link", 10.5f, {{-1831.4f, -2392.3f}, {-1829.0f, -2394.7f}});
        addConnector("Durbar Marg South Link", 10.5f, {{-1813.9f, -2374.5f}, {-1816.9f, -2373.0f}});

        // Upgrade full Baneshwor Chowk -> Bhakti Thapa Road -> Anamnagar Bridge (Dhobi Khola) -> Anamnagar Chowk ->
        // Tanka Prasad Ghumti Sadak / Tanka Prasad Sadak (Singha Durbar East Gate & Ram Shah Path) arterial to wide main road!
        // Also upgrade Sankhamul Road & Sankhamul Pul (Bagmati River) so the full steep Baneshwor -> Liverpool College ->
        // Sankhamul corridor ends with a major elevated 3D river bridge!
        auto containsAny = [](const std::string& s, std::initializer_list<const char*> needles) -> bool {
            for (const char* n : needles) {
                if (s.find(n) != std::string::npos) return true;
            }
            return false;
        };
        int upgradedAnamnagar = 0;
        int upgradedSankhamul = 0;
        for (auto& r : roads_) {
            if (r.points.size() < 2) continue;
            const bool isAnamnagarCorridorName = containsAny(r.name, {
                "भक्तथापा", "भक्ति थापा", "Bhaktithapa", "Bhakti Thapa",
                "टंका प्रसाद", "टङ्क प्रसाद", "टङ्कप्रसाद", "Tanka Prasad"
            });
            // Tiny unnamed OSM intersection links joining Tanka Prasad Ghumti Sadak <-> Ram Shah Path & Putalisadak
            bool isAnamnagarLink = false;
            if (r.name.empty() && r.kind == "secondary") {
                bool inSouthJoin = true;
                bool inNorthJoin = true;
                for (const auto& pt : r.points) {
                    if (pt.x < -1478.0f || pt.x > -1454.0f || pt.y < -742.0f || pt.y > -724.0f) inSouthJoin = false;
                    if (pt.x < -1170.0f || pt.x > -1142.0f || pt.y < -1355.0f || pt.y > -1328.0f) inNorthJoin = false;
                }
                isAnamnagarLink = (inSouthJoin || inNorthJoin);
            }
            if (isAnamnagarCorridorName || isAnamnagarLink) {
                r.kind = "main";
                r.width = std::max(r.width, 10.6f);
                ++upgradedAnamnagar;
            } else if (containsAny(r.name, {"संखामुल पुल", "संखामुल रोड", "Sankhamul"})) {
                r.kind = "main";
                r.width = std::max(r.width, 10.8f);
                ++upgradedSankhamul;
            }
        }
        std::cout << "[CityMap] Upgraded arterial corridors: Baneshwor-Anamnagar-Singha Durbar ("
                  << upgradedAnamnagar << " segments) & Sankhamul Bridge (" << upgradedSankhamul << " segments).\n";

        auto ensureLandmark = [&](const char* id, const char* name, Vector2 pos) {
            if (!HasLandmark(id)) {
                landmarks_.push_back({id, name, pos});
            }
        };
        ensureLandmark("anamnagar", "Anamnagar Chowk", {-815.0f, -545.0f});
        ensureLandmark("singha_durbar_east_gate", "Singha Durbar East Gate", {-760.0f, -894.5f});
        ensureLandmark("liverpool_college", "Liverpool Int'l College", {-72.0f, 92.0f});
        ensureLandmark("sankhamul", "Sankhamul Chowk", {-426.0f, 812.0f});
    }

    // Complete real OSM Kumari Marg 1 loop around the unmarked Hexa Business / Guardware Australia & Chiya O'Clock block
    // just south of real Naxal Bhagwati Mandir (connecting Kumari marg 1 north to Naxal Bhagwati Marg, south/west to Thirbam Sadak 3 & Ananda Bhairav Marg, and east to Bhairav Marg)!
    if (loadedFromOSM_ && HasLandmark("naxal_bhagwati")) {
        auto addNaxalLane = [&](const char* name, std::initializer_list<Vector2> pts) {
            Road rd;
            rd.kind = "residential";
            rd.name = name;
            rd.width = 5.8f;
            rd.points.assign(pts.begin(), pts.end());
            roads_.push_back(std::move(rd));
        };
        // North entry: links real OSM Kumari marg 1 (-644.7, -2620.0) straight up to Naxal Bhagwati Marg (-634.5, -2663.6)
        addNaxalLane("Kumari Marg 1 North", {{-634.5f, -2663.6f}, {-639.5f, -2642.0f}, {-644.7f, -2620.0f}});
        // South/west drivable loop right behind the unmarked office & Chiya O'Clock back to Thirbam Sadak 3 & Ananda Bhairav Marg
        addNaxalLane("Kumari Marg 1 Loop", {{-658.8f, -2563.9f}, {-660.5f, -2534.0f}, {-714.0f, -2535.0f}, {-736.5f, -2540.0f}});
        addNaxalLane("Kumari Marg 1 South", {{-660.5f, -2534.0f}, {-668.6f, -2503.2f}});
        // East link joining Kumari Marg 1 spur (-615.9, -2580.5) to real OSM Bhairav Marg (-597.9, -2574.6)
        addNaxalLane("Kumari Marg 1 East", {{-615.9f, -2580.5f}, {-597.9f, -2574.6f}});
    }

    // Bhrikutimandap Exhibition Road entry driveway leading straight into Kathmandu Fun Park!
    if (loadedFromOSM_ && HasLandmark("fun_park")) {
        Road fpRoad;
        fpRoad.kind = "residential";
        fpRoad.name = "Bhrikutimandap Fun Park Road";
        fpRoad.width = 7.5f;
        fpRoad.points = {
            {-1715.0f, -1515.0f}, // Exhibition Road (Pradarshani Marg)
            {-1715.0f, -1482.0f},
            {-1715.0f, -1452.0f}, // Stops right outside Kathmandu Fun Park Entrance Arch!
        };
        roads_.push_back(std::move(fpRoad));
    }

    ClearHeroLandmarkSightlines();

    // Major 4-way signalized chowks that receive painted zebra crossings and median breaks
    // (Maitighar Mandala is a circular traffic roundabout; Singha Durbar West Gate Chowk is the major junction north of it!)
    zebraChowks_.clear();
    const char* zebraIds[] = {
        "baneshwor_chowk", "koteshwor", "tinkune",
        "chabahil", "kalanki", "balkhu", "satdobato",
        "gwarko", "maharajgunj", "gongabu", "balaju",
        "tripureshwor", "thapathali", "kalimati"
    };
    for (const char* id : zebraIds) {
        if (HasLandmark(id)) zebraChowks_.push_back(GetLandmarkPos(id));
    }
    if (loadedFromOSM_ && HasLandmark("singha_durbar")) {
        // Exact real OSM Singha Durbar West Gate Chowk (Ramshah Path x Prithvi Path, right outside Singha Durbar Main Gate!)
        zebraChowks_.push_back({-1400.2f, -1112.2f});
    }
    if (loadedFromOSM_ && HasLandmark("narayanhiti")) {
        // Exact real OSM Narayanhiti South Main Gate Junction (Durbar Marg x Narayanhiti Path x Narayanhiti Marg!)
        zebraChowks_.push_back({-1770.0f, -2743.0f});
    }
    if (loadedFromOSM_ && HasLandmark("naxal_bhagwati")) {
        // Exact real OSM Naxal Bhagwati Chowk (Bhagwati Marg x Naxal Bhagwati Marg x Thirbam Sadak 3!)
        zebraChowks_.push_back({-703.0f, -2679.6f});
    }
    if (loadedFromOSM_) {
        // Central Kathmandu Ratna Park / Tundikhel Ring major pedestrian zebra junctions
        zebraChowks_.push_back({-2202.0f, -1298.3f}); // Sundhara
        zebraChowks_.push_back({-2130.1f, -2025.5f}); // Bhotahity / Ratna Park
        zebraChowks_.push_back({-2063.0f, -2244.9f}); // Jamal
        zebraChowks_.push_back({-1930.3f, -1962.1f}); // Ghantaghar / Tri-Chandra
        zebraChowks_.push_back({-1907.5f, -1556.6f}); // Bhrikutimandap / Exhibition Rd
        zebraChowks_.push_back({-1892.2f, -1277.2f}); // Bhadrakali
        // Baneshwor -> Anamnagar -> Singha Durbar & Sankhamul Chowk zebra crossings
        zebraChowks_.push_back({  10.0f,  -214.0f});  // Baneshwor–Bhakti Thapa (Anamnagar Turnoff)
        zebraChowks_.push_back({-815.0f,  -545.0f});  // Anamnagar Chowk
        zebraChowks_.push_back({-426.0f,   812.0f});  // Sankhamul Chowk
    }

    // Physical colliders for our sculpted hero landmarks so cars can't drive through palaces, towers & piers!
    auto addLmCollider = [&](const char* id, float rad) {
        if (HasLandmark(id)) landmarkColliders_.push_back({GetLandmarkPos(id), rad});
    };
    addLmCollider("sansad_bhawan", 26.0f);
    addLmCollider("civil_hospital", 18.0f);
    addLmCollider("singha_durbar", 28.0f);
    addLmCollider("narayanhiti", 32.0f);
    addLmCollider("maitighar", 17.6f);
    addLmCollider("nagpokhari", 17.5f);
    addLmCollider("naxal_bhagwati", 12.0f);
    addLmCollider("kamalpokhari", 9.5f);
    addLmCollider("shahid_gate", 13.8f);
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
    addLmCollider("liverpool_college", 14.5f);
    addLmCollider("baneshwor_chowk", 2.1f);

    if (loadedFromOSM_ && HasLandmark("naxal_bhagwati")) {
        // Physical colliders for the unmarked Kumari Marg 1 office & Chiya O'Clock cafe (leaving the loop lane completely open!)
        const float yRad = kNaxalOfficeYawDeg * DEG2RAD;
        const float yc = std::cos(yRad), ys = std::sin(yRad);
        auto offW = [&](float lx, float lz) -> Vector2 {
            return {kNaxalOfficePos.x + lx * yc + lz * ys, kNaxalOfficePos.y - lx * ys + lz * yc};
        };
        landmarkColliders_.push_back({offW(-6.5f, -1.0f), 8.6f}); // 4-storey tech office
        landmarkColliders_.push_back({offW( 9.2f, -1.2f), 6.0f}); // Chiya O'Clock cafe pavilion
    }
    if (loadedFromOSM_ && HasLandmark("fun_park")) {
        // Kathmandu Fun Park ride & arch pillar colliders (open drive/walk-through arch at (-1715, -1445)!)
        Vector2 fp = GetLandmarkPos("fun_park");
        landmarkColliders_.push_back({{fp.x + 8.0f,  fp.y + 4.0f},  11.0f}); // Ferris wheel base
        landmarkColliders_.push_back({{fp.x - 14.0f, fp.y + 4.0f},   8.5f}); // Carousel pavilion
        landmarkColliders_.push_back({{fp.x - 7.5f,  fp.y - 20.0f},  1.5f}); // Left arch pillar
        landmarkColliders_.push_back({{fp.x + 7.5f,  fp.y - 20.0f},  1.5f}); // Right arch pillar
    }

    // TIA Complex footprint colliders (International Terminal, Domestic Terminal, Cargo, Hangars, Fire Station, Parking Plazas & Gate!)
    if (HasLandmark("airport")) {
        Vector2 ap = GetLandmarkPos("airport");
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{ap.x + rnx * 145.0f, ap.y + rnz * 145.0f};
        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };

        float yawRad = -112.5f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        auto tiaWorld = [&](float lx, float lz) -> Vector2 {
            return {ap.x + lx * c + lz * s, ap.y - lx * s + lz * c};
        };
        // International Terminal + ATC Tower
        landmarkColliders_.push_back({tiaWorld(0.0f, -1.0f), 14.5f});
        landmarkColliders_.push_back({tiaWorld(-24.0f, -1.0f), 14.0f});
        landmarkColliders_.push_back({tiaWorld(24.0f, -1.0f), 14.0f});
        landmarkColliders_.push_back({tiaWorld(-48.0f, -8.0f), 8.5f}); // ATC Tower base

        // Domestic Terminal (s=+175, lat=-152)
        for (float ds : {-20.0f, 0.0f, 20.0f}) {
            landmarkColliders_.push_back({rwyPt(175.0f + ds, -152.0f), 11.5f});
        }
        // Air Cargo & Customs Complex (s=-175, lat=-152)
        for (float ds : {-21.0f, 0.0f, 21.0f}) {
            landmarkColliders_.push_back({rwyPt(-175.0f + ds, -152.0f), 13.0f});
        }
        // Aircraft Maintenance Hangars #1 & #2 (s=+345 & +425, lat=-142)
        for (float hs : {345.0f, 425.0f}) {
            landmarkColliders_.push_back({rwyPt(hs - 12.0f, -142.0f), 16.5f});
            landmarkColliders_.push_back({rwyPt(hs + 12.0f, -142.0f), 16.5f});
        }
        // ARFF Fire Station (s=-275, lat=-112)
        landmarkColliders_.push_back({rwyPt(-275.0f, -112.0f), 14.5f});
        // NOC Aviation Fuel Depot Tanks (s=+520, lat=-125)
        landmarkColliders_.push_back({rwyPt(520.0f, -125.0f), 18.0f});

        // Multi-Storey Visitor Parking Plaza (North of Boulevard) & CAAN Commercial Plaza (South of Boulevard)
        for (float px : {-14.0f, 4.0f, 19.0f}) {
            landmarkColliders_.push_back({{2135.0f + px, -974.0f}, 12.5f});
            landmarkColliders_.push_back({{2120.0f - px, -872.0f}, 12.5f});
        }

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

    if (loadedFromOSM_) {
        // Footpath support-pier colliders for all 12 Central Kathmandu (Ratna Park / Tundikhel / Bhadrakali) Akashe Puls
        // Piers sit safely outside the 13.5m carriageway at +-19m * zScale on the sidewalks!
        for (const auto& ap : kCentralAkashePuls) {
            const float yawRad = ap.yawDeg * DEG2RAD;
            const float c = std::cos(yawRad), s = std::sin(yawRad);
            const float pierZ = 19.0f * ap.zScale;
            landmarkColliders_.push_back({{ap.pos.x + pierZ * s, ap.pos.y + pierZ * c}, 1.35f});
            landmarkColliders_.push_back({{ap.pos.x - pierZ * s, ap.pos.y - pierZ * c}, 1.35f});
        }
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
    if (tiaCompound_.size() >= 4) {
        // TIA Perimeter Security Compound Wall (edges 0..n-2; last edge [back -> front] is the open Golden Namaste Gate!)
        for (size_t i = 0; i + 1 < tiaCompound_.size(); ++i) {
            structuralWalls_.push_back({tiaCompound_[i], tiaCompound_[i + 1], 0.52f});
        }
    }
    if (narayanhitiCompound_.size() >= 10) {
        // Full 35.7-ha Narayanhiti Royal Palace & Woodland Perimeter Walls (10-vertex polygon)
        // Openings with iron security barriers at vertex [1] (South Main Royal Gate) and vertex [7] (Uttardhoka North Gate)
        auto insetFrom = [](Vector2 p, Vector2 toward, float dist) -> Vector2 {
            float dx = toward.x - p.x, dz = toward.y - p.y;
            float len = std::max(0.01f, std::hypot(dx, dz));
            return {p.x + (dx / len) * dist, p.y + (dz / len) * dist};
        };
        const size_t nn = narayanhitiCompound_.size();
        const Vector2 sGateL = insetFrom(narayanhitiCompound_[1], narayanhitiCompound_[0], 8.0f);
        const Vector2 sGateR = insetFrom(narayanhitiCompound_[1], narayanhitiCompound_[2], 8.0f);
        const Vector2 nGateE = insetFrom(narayanhitiCompound_[7], narayanhitiCompound_[6], 6.5f);
        const Vector2 nGateW = insetFrom(narayanhitiCompound_[7], narayanhitiCompound_[8], 6.5f);
        for (size_t i = 0; i < nn; ++i) {
            Vector2 a = narayanhitiCompound_[i];
            Vector2 b = narayanhitiCompound_[(i + 1) % nn];
            if (i == 0) b = sGateL;
            else if (i == 1) a = sGateR;
            else if (i == 6) b = nGateE;
            else if (i == 7) a = nGateW;
            structuralWalls_.push_back({a, b, 0.55f});
        }
        // Royal Gate iron security barriers across South Main Gate & Uttardhoka North Gate
        structuralWalls_.push_back({sGateL, sGateR, 0.48f});
        structuralWalls_.push_back({nGateE, nGateW, 0.48f});
    }
    if (HasLandmark("singha_durbar")) {
        // Full 38.6-ha Singha Durbar Secretariat Perimeter Walls + West/East/South Gate security barriers!
        Vector2 sd = GetLandmarkPos("singha_durbar");
        float yawRad = -101.47f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        auto sdW = [&](float lx, float lz) -> Vector2 {
            float sx = lx * 1.05f, sz = lz * 1.05f;
            return {sd.x + sx * c + sz * s, sd.y - sx * s + sz * c};
        };
        if (singhaDurbarCompound_.size() >= 12) {
            auto insetFrom = [](Vector2 p, Vector2 toward, float dist) -> Vector2 {
                float dx = toward.x - p.x, dz = toward.y - p.y;
                float len = std::max(0.01f, std::hypot(dx, dz));
                return {p.x + (dx / len) * dist, p.y + (dz / len) * dist};
            };
            const Vector2 wGateS = sdW( 19.5f, 31.2f); // South stub tip of singha_durbar.glb Main West Gate
            const Vector2 wGateN = sdW(-19.5f, 31.2f); // North stub tip of singha_durbar.glb Main West Gate
            const Vector2 eg{-773.2f, -898.5f};
            const Vector2 egN{0.282f, -0.959f};
            const Vector2 eGateN{eg.x + egN.x * 16.5f, eg.y + egN.y * 16.5f};
            const Vector2 eGateS{eg.x - egN.x * 16.5f, eg.y - egN.y * 16.5f};
            const Vector2 sGateE = insetFrom(singhaDurbarCompound_[11], singhaDurbarCompound_[10], 8.0f);
            const Vector2 sGateW = insetFrom(singhaDurbarCompound_[11], singhaDurbarCompound_[0], 8.0f);

            const size_t sn = singhaDurbarCompound_.size();
            for (size_t i = 0; i < sn; ++i) {
                Vector2 a = singhaDurbarCompound_[i];
                Vector2 b = singhaDurbarCompound_[(i + 1) % sn];
                if (i == 0) b = wGateS;
                else if (i == 1) a = wGateN;
                else if (i == 6) b = eGateN;
                else if (i == 7) a = eGateS;
                else if (i == 10) b = sGateE;
                else if (i == 11) a = sGateW;
                structuralWalls_.push_back({a, b, 0.72f});
            }
            // Main West Gate wing stubs + drop-arm security barriers & bollards
            structuralWalls_.push_back({wGateS, sdW( 10.2f, 31.2f), 0.75f});
            structuralWalls_.push_back({wGateN, sdW(-10.2f, 31.2f), 0.75f});
            structuralWalls_.push_back({sdW(-10.8f, 34.6f), sdW( 10.8f, 34.6f), 0.85f});
            // East Gate ceremonial security archway & wing walls
            structuralWalls_.push_back({eGateS, eGateN, 1.05f});
            // South Gate security barrier
            structuralWalls_.push_back({sGateE, sGateW, 0.75f});
        } else {
            // Fallback for synthetic non-OSM map
            structuralWalls_.push_back({sdW(-44.0f, -33.6f), sdW( 44.0f, -33.6f), 0.75f});
            structuralWalls_.push_back({sdW( 44.0f, -33.6f), sdW( 44.0f,  31.2f), 0.75f});
            structuralWalls_.push_back({sdW(-44.0f, -33.6f), sdW(-44.0f,  31.2f), 0.75f});
            structuralWalls_.push_back({sdW(-44.0f,  31.2f), sdW(-10.2f,  31.2f), 0.75f});
            structuralWalls_.push_back({sdW( 10.2f,  31.2f), sdW( 44.0f,  31.2f), 0.75f});
            structuralWalls_.push_back({sdW(-10.8f,  34.6f), sdW( 10.8f,  34.6f), 0.85f});
        }
    }
    if (loadedFromOSM_ && HasLandmark("nagpokhari")) {
        // Nagpokhari Heritage Compound Wall (x = [-1159..-1102], z = [-2815..-2767]) with open 8m South Main Gate at (-1130, -2767)!
        const Vector2 nNW{-1159.0f, -2815.0f};
        const Vector2 nNE{-1102.0f, -2815.0f};
        const Vector2 nSE{-1102.0f, -2767.0f};
        const Vector2 nSW{-1159.0f, -2767.0f};
        structuralWalls_.push_back({nNW, nNE, 0.42f});
        structuralWalls_.push_back({nNE, nSE, 0.42f});
        structuralWalls_.push_back({nNW, nSW, 0.42f});
        structuralWalls_.push_back({nSW, {-1134.0f, -2767.0f}, 0.42f});
        structuralWalls_.push_back({{-1126.0f, -2767.0f}, nSE, 0.42f});
    }
    if (loadedFromOSM_ && HasLandmark("kamalpokhari")) {
        // Kamalpokhari Heritage Park Compound Wall tracing exact quad around Kamal Pokhari with open East & West Gates!
        const Vector2 kSW{-1111.0f, -2436.0f};
        const Vector2 kNW{-1101.0f, -2525.0f};
        const Vector2 kNE{ -967.0f, -2508.0f};
        const Vector2 kSE{ -978.0f, -2419.0f};
        auto splitEdgeGate = [&](Vector2 a, Vector2 b, float halfGap) {
            Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::max(0.01f, std::hypot(dx, dz));
            Vector2 g0{mid.x - (dx / len) * halfGap, mid.y - (dz / len) * halfGap};
            Vector2 g1{mid.x + (dx / len) * halfGap, mid.y + (dz / len) * halfGap};
            structuralWalls_.push_back({a, g0, 0.42f});
            structuralWalls_.push_back({g1, b, 0.42f});
        };
        splitEdgeGate(kSW, kNW, 4.0f); // West Entry Gate (~(-1106.0, -2480.5))
        structuralWalls_.push_back({kNW, kNE, 0.42f});
        splitEdgeGate(kNE, kSE, 4.0f); // East Entry Gate (~(-972.5, -2463.5))
        structuralWalls_.push_back({kSE, kSW, 0.42f});
    }
    if (loadedFromOSM_ && HasLandmark("fun_park")) {
        // Kathmandu Fun Park Compound Wall (x = [-1755..-1675], z = [-1445..-1382]) joined to North Entrance Arch (-1715, -1445)!
        const Vector2 fNW{-1755.0f, -1445.0f};
        const Vector2 fNE{-1675.0f, -1445.0f};
        const Vector2 fSE{-1675.0f, -1382.0f};
        const Vector2 fSW{-1755.0f, -1382.0f};
        structuralWalls_.push_back({fNW, {-1722.5f, -1445.0f}, 0.42f}); // North-West wall to left arch pillar
        structuralWalls_.push_back({{-1707.5f, -1445.0f}, fNE, 0.42f}); // North-East wall from right arch pillar
        structuralWalls_.push_back({fNE, fSE, 0.42f});
        structuralWalls_.push_back({fSE, fSW, 0.42f});
        structuralWalls_.push_back({fSW, fNW, 0.42f});
    }
    if (loadedFromOSM_ && HasLandmark("dashrath_stadium")) {
        // Dashrath Rangasala National Stadium perimeter walls (92m x 118m rotated +16.1 deg on exact OSM park[11]!)
        const Vector2 ds = GetLandmarkPos("dashrath_stadium");
        const float yRad = 16.1f * DEG2RAD;
        const float c = std::cos(yRad), s = std::sin(yRad);
        auto dsW = [&](float lx, float lz) -> Vector2 {
            return {ds.x + lx * c + lz * s, ds.y - lx * s + lz * c};
        };
        const Vector2 c0 = dsW(-45.0f, -58.0f);
        const Vector2 c1 = dsW( 45.0f, -58.0f);
        const Vector2 c2 = dsW( 45.0f,  58.0f);
        const Vector2 c3 = dsW(-45.0f,  58.0f);
        structuralWalls_.push_back({c0, c1, 0.85f});
        structuralWalls_.push_back({c1, c2, 0.85f});
        structuralWalls_.push_back({c2, c3, 0.85f});
        structuralWalls_.push_back({c3, c0, 0.85f});
    }

    BuildSpatialGrid();
    BuildGwarkoFlyoverSpec();
    PopulateKathmanduAirportSurroundings();
    BuildDividedHighwayMedians();
    BuildRiverBridges();
    BuildWaterCollisionIndex();
    BuildSpatialGrid();
    BuildBusStands();
    PopulateKathmanduUrbanInfill();
    BuildTrafficSignals();
    BuildAtmosphereProps();
    BuildSpatialGrid();
    BuildBatchedMeshes(renderer);
    return true;
}

float CityMap::GetBaseTerrainHeight(float x, float z) const {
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
        float baseH = (h00 * (1.0f - fu) + h10 * fu) * (1.0f - fv) +
                      (h01 * (1.0f - fu) + h11 * fu) * fv;

        // Authentic Baneshwor Chowk -> Liverpool International College -> Sankhamul steep plateau drop (oralo/ukalo)!
        // Coarse 64x64 SRTM smears the sharp Baneshwor escarpment across ~550m (~4% grade); restore the iconic
        // ~12-14% real Kathmandu downhill past Liverpool College while keeping Baneshwor Chowk (z<=32) & Bagmati (z>=525) exact.
        if (loadedFromOSM_ && z > 32.0f && z < 525.0f && x > -465.0f && x < 195.0f) {
            auto smoothstep01 = [](float t) -> float {
                t = std::clamp(t, 0.0f, 1.0f);
                return t * t * (3.0f - 2.0f * t);
            };
            // Piecewise-linear Sankhamul Marg centerline x(z)
            float cx = -27.0f;
            if (z < 92.0f)       cx = -27.0f  + (z - 32.0f)  / 60.0f  * (-19.2f);
            else if (z < 175.0f) cx = -46.2f  + (z - 92.0f)  / 83.0f  * ( -9.0f);
            else if (z < 275.0f) cx = -55.2f  + (z - 175.0f) / 100.0f * ( -9.8f);
            else if (z < 420.0f) cx = -65.0f  + (z - 275.0f) / 145.0f * (-95.0f);
            else                 cx = -160.0f + (z - 420.0f) / 95.0f  * (-84.0f);

            float lat = std::abs(x - cx);
            if (lat < 220.0f) {
                float tDrop = smoothstep01((z - 32.0f) / (230.0f - 32.0f));
                float tGlide = std::clamp((z - 230.0f) / (525.0f - 230.0f), 0.0f, 1.0f);
                float targetH = -2.45f - 19.35f * tDrop - 2.70f * tGlide;
                float delta = std::min(0.0f, targetH - baseH);
                float endFade = smoothstep01((z - 32.0f) / 28.0f) * smoothstep01((525.0f - z) / 55.0f);
                float fLat = (lat > 95.0f) ? (1.0f - smoothstep01((lat - 95.0f) / (220.0f - 95.0f))) : 1.0f;
                baseH += delta * endFade * fLat;
            }
        }
        return baseH;
    }
    // Smooth rolling Kathmandu valley fallback
    return 4.5f * std::sin(x * 0.006f) * std::cos(z * 0.005f) + 2.5f * std::sin((x + z) * 0.008f);
}

float CityMap::GetBridgeLift(float x, float z) const {
    if (bridgeGrid_.empty()) return 0.0f;
    int cx = static_cast<int>(std::floor(x / kCellSize));
    int cz = static_cast<int>(std::floor(z / kCellSize));
    auto it = bridgeGrid_.find(CellKey(cx, cz));
    if (it == bridgeGrid_.end()) return 0.0f;

    float bestLift = 0.0f;
    for (int idx : it->second) {
        const auto& sp = bridgeSpans_[idx];
        float dx = x - sp.center.x;
        float dz = z - sp.center.y;
        float along = std::abs(dx * sp.dir.x + dz * sp.dir.y);
        float maxAlong = sp.halfDeckLen + sp.rampLen;
        if (along >= maxAlong) continue;

        float lat = std::abs(-dx * sp.dir.y + dz * sp.dir.x);
        float latFull = sp.halfWidth + 1.65f;
        float latEdge = latFull + 3.8f;
        if (lat >= latEdge) continue;

        float fAlong = 1.0f;
        if (along > sp.halfDeckLen) {
            float t = 1.0f - (along - sp.halfDeckLen) / std::max(0.1f, sp.rampLen);
            fAlong = t * t * (3.0f - 2.0f * t);
        }
        float fLat = 1.0f;
        if (lat > latFull) {
            float t = 1.0f - (lat - latFull) / (latEdge - latFull);
            fLat = t * t * (3.0f - 2.0f * t);
        }
        bestLift = std::max(bestLift, sp.maxLift * fAlong * fLat);
    }
    return bestLift;
}

float CityMap::GetTerrainHeight(float x, float z) const {
    return GetBaseTerrainHeight(x, z) + GetBridgeLift(x, z);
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

float CityMap::GwarkoCurveLat(float s) {
    // Follows the gentle NE curve of Kathmandu Ring Road toward Balkumari/Koteshwor for s < -25m
    if (s < -25.0f) {
        float ds = s + 25.0f;
        return -0.0018f * ds * ds;
    }
    return 0.0f;
}

Vector2 CityMap::GwarkoPoint(float s, float lat) const {
    const float ux = gwarkoFlyover_.dir.x;
    const float uz = gwarkoFlyover_.dir.y;
    const float nx = -uz;
    const float nz = ux;
    float totalLat = GwarkoCurveLat(s) + lat;
    return {
        gwarkoFlyover_.center.x + ux * s + nx * totalLat,
        gwarkoFlyover_.center.y + uz * s + nz * totalLat
    };
}

void CityMap::BuildGwarkoFlyoverSpec() {
    gwarkoFlyover_ = FlyoverSpec{};
    if (!loadedFromOSM_ || !HasLandmark("gwarko")) {
        gwarkoFlyover_.enabled = false;
        return;
    }
    gwarkoFlyover_.enabled = true;
    gwarkoFlyover_.center = {-360.2f, 2406.4f}; // Exact Ring Road x Mangalbazar-Imadol crossroad center
    gwarkoFlyover_.dir = {-0.5965f, 0.8026f};   // Along Ring Road (NE Balkumari -> SW Satdobato)
    gwarkoFlyover_.halfDeckLen = 20.0f;         // 40m clear open span over Gwarko Chowk crossroad
    gwarkoFlyover_.rampLen = 58.0f;             // Dual 58m MSE-wall ramps on both sides (156m total)
    gwarkoFlyover_.halfWidth = 7.8f;            // 15.6m 4-lane elevated highway (service lanes stay free!)
    gwarkoFlyover_.maxLift = 6.2f;              // 6.2m deck height -> ~5.3m bus/truck headroom underneath
    std::cout << "[CityMap] Configured 2-level Gwarko Chowk 4-Lane Ring Road Flyover at ("
              << gwarkoFlyover_.center.x << ", " << gwarkoFlyover_.center.y << ").\n";
}

float CityMap::GetFlyoverDeckLift(float x, float z) const {
    if (!gwarkoFlyover_.enabled) return 0.0f;
    float dx = x - gwarkoFlyover_.center.x;
    float dz = z - gwarkoFlyover_.center.y;
    float s = dx * gwarkoFlyover_.dir.x + dz * gwarkoFlyover_.dir.y;
    float maxS = gwarkoFlyover_.halfDeckLen + gwarkoFlyover_.rampLen;
    float absS = std::abs(s);
    if (absS >= maxS) return 0.0f;

    float nx = -gwarkoFlyover_.dir.y;
    float nz = gwarkoFlyover_.dir.x;
    float lat = (dx * nx + dz * nz) - GwarkoCurveLat(s);
    if (std::abs(lat) > gwarkoFlyover_.halfWidth + 0.85f) return 0.0f;

    if (absS <= gwarkoFlyover_.halfDeckLen) {
        return gwarkoFlyover_.maxLift;
    }
    float t = 1.0f - (absS - gwarkoFlyover_.halfDeckLen) / std::max(0.1f, gwarkoFlyover_.rampLen);
    float smoothT = t * t * (3.0f - 2.0f * t);
    return gwarkoFlyover_.maxLift * smoothT;
}

float CityMap::GetSurfaceHeight(float x, float z, bool onFlyover) const {
    float h = GetTerrainHeight(x, z);
    if (onFlyover) {
        h += GetFlyoverDeckLift(x, z);
    }
    return h;
}

void CityMap::UpdateFlyoverLayer(const Vector2& pos, bool& onFlyover) const {
    if (!gwarkoFlyover_.enabled) {
        onFlyover = false;
        return;
    }
    float dx = pos.x - gwarkoFlyover_.center.x;
    float dz = pos.y - gwarkoFlyover_.center.y;
    float s = dx * gwarkoFlyover_.dir.x + dz * gwarkoFlyover_.dir.y;
    float nx = -gwarkoFlyover_.dir.y;
    float nz = gwarkoFlyover_.dir.x;
    float lat = (dx * nx + dz * nz) - GwarkoCurveLat(s);

    float maxS = gwarkoFlyover_.halfDeckLen + gwarkoFlyover_.rampLen;
    float absS = std::abs(s);
    bool inDeckFootprint = (absS < maxS) && (std::abs(lat) <= gwarkoFlyover_.halfWidth + 0.55f);

    if (onFlyover) {
        if (!inDeckFootprint) {
            onFlyover = false;
        }
    } else {
        // Enter the flyover smoothly from either ramp toe (where ramp height is < 1.25m above ground)
        if (inDeckFootprint && absS >= gwarkoFlyover_.halfDeckLen + gwarkoFlyover_.rampLen * 0.68f &&
            std::abs(lat) <= gwarkoFlyover_.halfWidth - 0.15f) {
            onFlyover = true;
        }
    }
}

bool CityMap::IsPointOnBridgeDeck(const Vector2& pos, float extraMargin) const {
    if (bridgeGrid_.empty()) return false;
    int cx = static_cast<int>(std::floor(pos.x / kCellSize));
    int cz = static_cast<int>(std::floor(pos.y / kCellSize));
    auto it = bridgeGrid_.find(CellKey(cx, cz));
    if (it == bridgeGrid_.end()) return false;
    for (int idx : it->second) {
        const auto& sp = bridgeSpans_[idx];
        float dx = pos.x - sp.center.x;
        float dz = pos.y - sp.center.y;
        float along = std::abs(dx * sp.dir.x + dz * sp.dir.y);
        float lat = std::abs(-dx * sp.dir.y + dz * sp.dir.x);
        if (along <= sp.halfDeckLen + 2.2f + extraMargin &&
            lat <= sp.halfWidth + 0.95f + extraMargin) {
            return true;
        }
    }
    return false;
}

bool CityMap::IsPointInWater(const Vector2& pos, float margin) const {
    if (waterTriGrid_.empty()) return false;
    if (IsPointOnBridgeDeck(pos, 0.45f)) return false;

    int cx = static_cast<int>(std::floor(pos.x / kCellSize));
    int cz = static_cast<int>(std::floor(pos.y / kCellSize));
    auto it = waterTriGrid_.find(CellKey(cx, cz));
    if (it != waterTriGrid_.end()) {
        for (int idx : it->second) {
            const auto& t = waterTris_[idx];
            if (pos.x < t.minX || pos.x > t.maxX || pos.y < t.minZ || pos.y > t.maxZ) continue;
            float d1 = Cross2D(t.a, t.b, pos);
            float d2 = Cross2D(t.b, t.c, pos);
            float d3 = Cross2D(t.c, t.a, pos);
            bool hasNeg = (d1 < 0.0f) || (d2 < 0.0f) || (d3 < 0.0f);
            bool hasPos = (d1 > 0.0f) || (d2 > 0.0f) || (d3 > 0.0f);
            if (!(hasNeg && hasPos)) return true;
        }
    }
    if (margin > 0.01f && !waterEdgeGrid_.empty()) {
        const float marginSq = margin * margin;
        const int radCells = (margin <= 1.8f) ? 0 : 1;
        for (int ox = -radCells; ox <= radCells; ++ox) {
            for (int oz = -radCells; oz <= radCells; ++oz) {
                auto eit = waterEdgeGrid_.find(CellKey(cx + ox, cz + oz));
                if (eit == waterEdgeGrid_.end()) continue;
                for (int eIdx : eit->second) {
                    const auto& e = waterEdges_[eIdx];
                    Vector2 cp = ClosestPointOnSegment(pos, e.a, e.b);
                    float dx = pos.x - cp.x;
                    float dz = pos.y - cp.y;
                    if (dx * dx + dz * dz >= marginSq) continue;
                    if (IsPointOnBridgeDeck(cp, 0.9f)) continue;
                    return true;
                }
            }
        }
    }
    return false;
}

void CityMap::BuildWaterCollisionIndex() {
    waterTris_.clear();
    waterTriGrid_.clear();
    waterEdges_.clear();
    waterEdgeGrid_.clear();

    auto addTri = [&](Vector2 a, Vector2 b, Vector2 c, bool isRiver) {
        WaterTri2D t;
        t.a = a; t.b = b; t.c = c;
        t.minX = std::min(a.x, std::min(b.x, c.x));
        t.maxX = std::max(a.x, std::max(b.x, c.x));
        t.minZ = std::min(a.y, std::min(b.y, c.y));
        t.maxZ = std::max(a.y, std::max(b.y, c.y));
        t.isRiver = isRiver;
        int idx = static_cast<int>(waterTris_.size());
        waterTris_.push_back(t);
        int minCX = static_cast<int>(std::floor(t.minX / kCellSize));
        int maxCX = static_cast<int>(std::floor(t.maxX / kCellSize));
        int minCZ = static_cast<int>(std::floor(t.minZ / kCellSize));
        int maxCZ = static_cast<int>(std::floor(t.maxZ / kCellSize));
        for (int cx = minCX; cx <= maxCX; ++cx) {
            for (int cz = minCZ; cz <= maxCZ; ++cz) {
                waterTriGrid_[CellKey(cx, cz)].push_back(idx);
            }
        }
    };

    auto addEdge = [&](Vector2 a, Vector2 b, Vector2 outN, bool isRiver) {
        if (std::hypot(b.x - a.x, b.y - a.y) < 0.25f) return;
        float nl = std::hypot(outN.x, outN.y);
        if (nl < 1e-4f) return;
        outN.x /= nl; outN.y /= nl;
        int idx = static_cast<int>(waterEdges_.size());
        waterEdges_.push_back({a, b, outN, isRiver});
        int minCX = static_cast<int>(std::floor((std::min(a.x, b.x) - 2.0f) / kCellSize));
        int maxCX = static_cast<int>(std::floor((std::max(a.x, b.x) + 2.0f) / kCellSize));
        int minCZ = static_cast<int>(std::floor((std::min(a.y, b.y) - 2.0f) / kCellSize));
        int maxCZ = static_cast<int>(std::floor((std::max(a.y, b.y) + 2.0f) / kCellSize));
        for (int cx = minCX; cx <= maxCX; ++cx) {
            for (int cz = minCZ; cz <= maxCZ; ++cz) {
                waterEdgeGrid_[CellKey(cx, cz)].push_back(idx);
            }
        }
    };

    for (const auto& w : waters_) {
        if (w.points.size() < 3) continue;
        float mnX = 1e9f, mxX = -1e9f, mnZ = 1e9f, mxZ = -1e9f;
        bool isRiver = IsWaterBodyRiver(w, mnX, mxX, mnZ, mxZ);
        const size_t nPts = w.points.size();
        if (isRiver && IsRibbonRiver(w)) {
            const size_t m = nPts / 2;
            for (size_t k = 0; k + 1 < m; ++k) {
                Vector2 l0 = w.points[k];
                Vector2 l1 = w.points[k + 1];
                Vector2 r0 = w.points[nPts - 1 - k];
                Vector2 r1 = w.points[nPts - 2 - k];
                addTri(l0, l1, r1, true);
                addTri(l0, r1, r0, true);
                // Left bank outward normal points away from right bank; right bank points away from left bank
                Vector2 outL{(l0.x + l1.x - r0.x - r1.x) * 0.5f, (l0.y + l1.y - r0.y - r1.y) * 0.5f};
                Vector2 outR{-outL.x, -outL.y};
                addEdge(l0, l1, outL, true);
                addEdge(r0, r1, outR, true);
            }
        } else {
            auto tris = TriangulatePolygon(w.points);
            for (size_t i = 0; i + 2 < tris.size(); i += 3) {
                addTri(w.points[tris[i]], w.points[tris[i + 1]], w.points[tris[i + 2]], isRiver);
            }
            for (size_t e = 0; e < nPts; ++e) {
                Vector2 a = w.points[e];
                Vector2 b = w.points[(e + 1) % nPts];
                float dx = b.x - a.x, dz = b.y - a.y;
                float elen = std::hypot(dx, dz);
                if (elen < 0.25f) continue;
                Vector2 perp{-dz / elen, dx / elen};
                Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
                Vector2 probe{mid.x + perp.x * 0.45f, mid.y + perp.y * 0.45f};
                if (PointInPolygon(probe, w.points)) {
                    perp.x = -perp.x;
                    perp.y = -perp.y;
                }
                addEdge(a, b, perp, isRiver);
            }
        }
    }

    // Also include Nagpokhari sacred pond (built procedurally around its landmark)
    if (loadedFromOSM_ && HasLandmark("nagpokhari")) {
        Vector2 np = GetLandmarkPos("nagpokhari");
        float hw = 22.0f, hh = 16.0f;
        Vector2 c0{np.x - hw, np.y - hh};
        Vector2 c1{np.x + hw, np.y - hh};
        Vector2 c2{np.x + hw, np.y + hh};
        Vector2 c3{np.x - hw, np.y + hh};
        addTri(c0, c1, c2, false);
        addTri(c0, c2, c3, false);
        addEdge(c0, c1, {0.0f, -1.0f}, false);
        addEdge(c1, c2, {1.0f, 0.0f}, false);
        addEdge(c2, c3, {0.0f, 1.0f}, false);
        addEdge(c3, c0, {-1.0f, 0.0f}, false);
    }

    std::cout << "[CityMap] Built solid water collision index: " << waterTris_.size()
              << " water triangles & " << waterEdges_.size() << " river/pond bank barrier segments.\n";
}

void CityMap::BuildRiverBridges() {
    bridgeSpans_.clear();
    bridgePiers_.clear();
    bridgeGrid_.clear();

    RiverSpatialGrid riverGrid;
    riverGrid.Build(waters_);
    auto pointOverRiver = [&](Vector2 pt) -> bool {
        return riverGrid.Contains(pt);
    };

    auto registerSpan = [&](const BridgeSpan& sp) {
        int idx = static_cast<int>(bridgeSpans_.size());
        bridgeSpans_.push_back(sp);
        float rad = sp.halfDeckLen + sp.rampLen + sp.halfWidth + 6.0f;
        int minCX = static_cast<int>(std::floor((sp.center.x - rad) / kCellSize));
        int maxCX = static_cast<int>(std::floor((sp.center.x + rad) / kCellSize));
        int minCZ = static_cast<int>(std::floor((sp.center.y - rad) / kCellSize));
        int maxCZ = static_cast<int>(std::floor((sp.center.y + rad) / kCellSize));
        for (int cx = minCX; cx <= maxCX; ++cx) {
            for (int cz = minCZ; cz <= maxCZ; ++cz) {
                bridgeGrid_[CellKey(cx, cz)].push_back(idx);
            }
        }
    };

    // 1. Bijulibazar Dhobi Khola Twin Network-Arch Hero Bridge elevated span + river pier wake stamps!
    const bool hasBijuli = HasLandmark("bijulibazar_bridge");
    const Vector2 bijuliPos = hasBijuli ? GetLandmarkPos("bijulibazar_bridge") : Vector2{0.0f, 0.0f};
    if (hasBijuli) {
        float yawRad = -28.2f * DEG2RAD;
        float c = std::cos(yawRad), s = std::sin(yawRad);
        BridgeSpan bbSpan;
        bbSpan.center = bijuliPos;
        bbSpan.dir = {c, -s};
        bbSpan.halfDeckLen = 26.0f;
        bbSpan.rampLen = 26.0f;
        bbSpan.halfWidth = 12.2f;
        bbSpan.maxLift = 2.65f;
        bbSpan.openSide[0] = true;
        bbSpan.openSide[1] = true;
        registerSpan(bbSpan);

        auto toW = [&](float lx, float lz) -> Vector2 {
            return {bijuliPos.x + lx * c + lz * s, bijuliPos.y - lx * s + lz * c};
        };
        for (float px : {-13.0f, 0.0f, 13.0f}) {
            for (float pz : {-10.5f, 0.0f, 10.5f}) {
                bridgePiers_.push_back(toW(px, pz));
            }
        }
    }

    // 2. Auto-detect every contiguous road-over-river crossing across Kathmandu (main, secondary & residential!)
    for (size_t ri = 0; ri < roads_.size(); ++ri) {
        const auto& r = roads_[ri];
        if ((r.kind != "main" && r.kind != "secondary" && r.kind != "residential") || r.points.size() < 2) continue;
        const bool isMain = (r.kind == "main");
        const bool isSec = (r.kind == "secondary");
        const float halfW = r.width * 0.5f;

        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 1.0f) continue;
            float ux = dx / len, uz = dz / len;
            float nx = -uz, nz = ux;

            int subSegs = std::max(1, static_cast<int>(std::ceil(len / 8.0f)));
            int runStart = -1;

            auto flushRun = [&](int rStart, int rEnd) {
                float tA = static_cast<float>(rStart) / static_cast<float>(subSegs);
                float tB = static_cast<float>(rEnd) / static_cast<float>(subSegs);
                Vector2 pA{a.x + dx * tA, a.y + dz * tA};
                Vector2 pB{a.x + dx * tB, a.y + dz * tB};
                float runLen = std::hypot(pB.x - pA.x, pB.y - pA.y);
                if (runLen < 3.0f) return;

                Vector2 mid{(pA.x + pB.x) * 0.5f, (pA.y + pB.y) * 0.5f};
                if (hasBijuli && std::hypot(mid.x - bijuliPos.x, mid.y - bijuliPos.y) < 54.0f) return;

                BridgeSpan sp;
                sp.center = mid;
                sp.dir = {ux, uz};
                sp.halfDeckLen = runLen * 0.5f + 2.8f;
                sp.rampLen = isMain ? 24.0f : (isSec ? 18.0f : 13.0f);
                sp.halfWidth = halfW + 0.45f;
                sp.maxLift = isMain ? 2.55f : (isSec ? 1.95f : 1.45f);

                // Only enable parapet collision on sides that face open water (not adjacent dual carriageway!)
                for (int si = 0; si < 2; ++si) {
                    float sgn = (si == 0) ? -1.0f : 1.0f;
                    Vector2 sideProbe{mid.x + nx * sgn * (halfW + 3.2f), mid.y + nz * sgn * (halfW + 3.2f)};
                    sp.openSide[si] = !IsPointOnRoadAsphalt(sideProbe, 1.2f);
                }
                registerSpan(sp);

                // Stamp river pier positions along crossing for animated whitewater wakes in water.fs
                int pierCols = std::max(1, static_cast<int>(std::round(runLen / 16.0f)));
                for (int pk = 1; pk <= pierCols; ++pk) {
                    float ptFrac = static_cast<float>(pk) / static_cast<float>(pierCols + 1);
                    Vector2 pc{pA.x + (pB.x - pA.x) * ptFrac, pA.y + (pB.y - pA.y) * ptFrac};
                    bridgePiers_.push_back({pc.x - nx * (halfW * 0.68f), pc.y - nz * (halfW * 0.68f)});
                    bridgePiers_.push_back({pc.x + nx * (halfW * 0.68f), pc.y + nz * (halfW * 0.68f)});
                }
            };

            for (int s = 0; s < subSegs; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(subSegs);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(subSegs);
                Vector2 p0{a.x + dx * t0, a.y + dz * t0};
                Vector2 p1{a.x + dx * t1, a.y + dz * t1};
                Vector2 pm{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
                bool over = (!hasBijuli || std::hypot(pm.x - bijuliPos.x, pm.y - bijuliPos.y) > 52.0f) &&
                            (pointOverRiver(pm) || pointOverRiver(p0) || pointOverRiver(p1));
                if (over) {
                    if (runStart < 0) runStart = s;
                } else if (runStart >= 0) {
                    flushRun(runStart, s);
                    runStart = -1;
                }
            }
            if (runStart >= 0) {
                flushRun(runStart, subSegs);
            }
        }
    }

    std::cout << "[CityMap] Registered " << bridgeSpans_.size()
              << " elevated 3D river bridge spans & " << bridgePiers_.size()
              << " hydrodynamic river pier wake zones.\n";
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

    // Extra raw Baneshwor junction nodes + bridge/underpass/flyover spans so medians stay clean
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
    if (gwarkoFlyover_.enabled) {
        // Keep the entire Gwarko Flyover span & MSE ramps free of ground-level hedge medians
        for (float gs = -84.0f; gs <= 84.0f; gs += 21.0f) {
            breakCenters.push_back(GwarkoPoint(gs, 0.0f));
        }
    }
    if (loadedFromOSM_ && HasLandmark("maitighar")) {
        // Keep the entire 360-degree Maitighar Mandala roundabout ring and its 4 approach mouths free of medians!
        Vector2 mm = GetLandmarkPos("maitighar");
        breakCenters.push_back(mm);
        breakCenters.push_back({mm.x + 28.0f, mm.y});
        breakCenters.push_back({mm.x - 28.0f, mm.y});
        breakCenters.push_back({mm.x, mm.y + 28.0f});
        breakCenters.push_back({mm.x, mm.y - 28.0f});
    }
    if (loadedFromOSM_) {
        // Keep Sundhara -> Kanti Path -> Bir Hospital -> Ratna Park -> Rani Pokhari -> Jamal -> Ghantaghar
        // -> Bhrikutimandap -> Bhadrakali -> Sahid Gate -> Sundhara ring junctions free of medians!
        breakCenters.push_back({-2202.0f, -1298.3f}); // Sundhara
        breakCenters.push_back({-2175.0f, -1730.0f}); // Bir Hospital bus-bay split
        breakCenters.push_back({-2130.1f, -2025.5f}); // Bhotahity / Ratna Park NW corner
        breakCenters.push_back({-2110.8f, -2225.4f}); // Rani Pokhari NW / Jamal turn
        breakCenters.push_back({-2063.0f, -2244.9f}); // Jamal
        breakCenters.push_back({-1865.0f, -2290.0f}); // Jamal NE / Durbar Marg turn
        breakCenters.push_back({-1930.3f, -1962.1f}); // Ghantaghar / Tri-Chandra / Bagbazar
        breakCenters.push_back({-1907.5f, -1556.6f}); // Bhrikutimandap / Exhibition Rd
        breakCenters.push_back({-1892.2f, -1277.2f}); // Bhadrakali SE corner (straight East to Singha Durbar!)
        breakCenters.push_back({-1851.2f, -1234.4f}); // Bhadrakali Temple East loop
        breakCenters.push_back({-1806.4f, -1191.2f}); // Bhadrakali / Prithvi Path merge
        breakCenters.push_back({-1939.8f, -1211.4f}); // Bhadrakali SW / Sahid Gate approach
        breakCenters.push_back({-2009.8f, -1226.0f}); // Sahid Gate East
        breakCenters.push_back({-2083.8f, -1236.0f}); // Sahid Gate West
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
                                if (okTree) {
                                    for (const auto& ap : kCentralAkashePuls) {
                                        if (std::hypot(mid.x - ap.pos.x, mid.y - ap.pos.y) < 15.0f) {
                                            okTree = false;
                                            break;
                                        }
                                    }
                                }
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

    // Enforce authentic Nepal LHD clockwise roundabout flow on the Maitighar Mandala ring roads!
    if (loadedFromOSM_ && HasLandmark("maitighar")) {
        Vector2 mm = GetLandmarkPos("maitighar");
        for (auto& r : roads_) {
            if (r.kind != "main" || r.points.size() < 2) continue;
            bool allOnRing = true;
            for (const auto& pt : r.points) {
                float d = std::hypot(pt.x - mm.x, pt.y - mm.y);
                if (d < 22.0f || d > 46.0f) {
                    allOnRing = false;
                    break;
                }
            }
            if (allOnRing) {
                r.oneWayDir = 1; // OSM roundabout ways wind clockwise (Nepal LHD) around Maitighar Mandala!
            }
        }
    }

    // Enforce exact Nepal LHD divided one-way flow along ALL segments (including short <30m links)
    // of Prithvi Path (Singha Durbar West Gate Chowk <-> Bhadrakali)!
    // North carriageway (-Z side of divider) = Eastbound (+X to Singha Durbar);
    // South carriageway (+Z side of divider) = Westbound (-X to Bhadrakali / Sahid Gate).
    if (loadedFromOSM_) {
        int prithviCount = 0;
        for (auto& r : roads_) {
            if (r.kind != "main" || r.points.size() < 2) continue;
            bool inPrithviBox = true;
            Vector2 mid{0.0f, 0.0f};
            for (const auto& pt : r.points) {
                if (pt.x < -1945.0f || pt.x > -1395.0f || pt.y < -1282.0f || pt.y > -1104.0f) {
                    inPrithviBox = false;
                    break;
                }
                mid.x += pt.x;
                mid.y += pt.y;
            }
            if (!inPrithviBox) continue;
            mid.x /= static_cast<float>(r.points.size());
            mid.y /= static_cast<float>(r.points.size());

            float dx = r.points.back().x - r.points.front().x;
            float dz = r.points.back().y - r.points.front().y;
            if (std::abs(dx) < std::abs(dz) * 1.1f) continue; // Ignore N-S Ramshah Path / Bhrikutimandap segments

            float zDivider = -1113.0f + (mid.x - (-1403.5f)) * 0.2209f;
            if (mid.x >= -1815.0f) {
                // Straight divided Prithvi Path corridor
                bool wantEast = (mid.y < zDivider);
                r.oneWayDir = ((wantEast && dx > 0.0f) || (!wantEast && dx < 0.0f)) ? 1 : -1;
                ++prithviCount;
            } else if (mid.y < -1202.0f && r.points.front().x < -1880.0f && r.points.back().x > -1760.0f) {
                // Bhadrakali SE -> Prithvi Path Eastbound ramp (road[98])
                r.oneWayDir = (dx > 0.0f) ? 1 : -1;
                ++prithviCount;
            } else if (mid.y > -1195.0f && mid.x > -1942.0f && mid.x < -1800.0f) {
                // Prithvi Path Westbound -> Bhadrakali South -> Sahid Gate curve (road[285])
                r.oneWayDir = (dx < 0.0f) ? 1 : -1;
                ++prithviCount;
            }
        }
        oneWayCount += prithviCount;
    }

    // Enforce the FULL famous Central Kathmandu One-Way Ring around Tundikhel, Ratna Park & Rani Pokhari:
    // Sundhara -> Kanti Path (N) -> RNAC -> Bir Hospital -> Bhotahity / Ratna Park
    // -> BOTH Inner Ratna Park Bus Park AND Outer Rani Pokhari / Jamal (E)
    // -> Ghantaghar / Tri-Chandra -> Old Bus Park / Bhrikutimandap -> Bhadrakali (S) -> Sahid Gate -> Sundhara (W)!
    if (loadedFromOSM_) {
        const Vector2 tundikhelC{-2030.0f, -1730.0f};
        int ringOneWayCount = 0;
        for (auto& r : roads_) {
            if (r.kind != "main" || r.points.size() < 2) continue;
            // Leave 10.8m feeder side-streets (Exhibition Rd, Bagbazar Rd, Kamaladi Rd) two-way!
            if (r.width > 10.0f && r.width < 12.0f) continue;

            bool allInCorridor = true;
            bool onPerimeter = false;
            float cwScore = 0.0f;
            for (size_t i = 0; i < r.points.size(); ++i) {
                const Vector2& pt = r.points[i];
                if (pt.x < -2235.0f || pt.x > -1835.0f || pt.y < -2325.0f || pt.y > -1155.0f) {
                    allInCorridor = false;
                    break;
                }
                if (std::abs(pt.x - tundikhelC.x) > 85.0f || std::abs(pt.y - tundikhelC.y) > 220.0f) {
                    onPerimeter = true;
                }
                if (i + 1 < r.points.size()) {
                    const Vector2& nxt = r.points[i + 1];
                    Vector2 mid{(pt.x + nxt.x) * 0.5f, (pt.y + nxt.y) * 0.5f};
                    float dx = nxt.x - pt.x;
                    float dz = nxt.y - pt.y;
                    // In XZ (+X=East, +Z=South): clockwise tangent around center has (rx*dz - rz*dx) > 0!
                    cwScore += (mid.x - tundikhelC.x) * dz - (mid.y - tundikhelC.y) * dx;
                }
            }
            if (allInCorridor && onPerimeter && std::abs(cwScore) > 10.0f) {
                r.oneWayDir = (cwScore > 0.0f) ? 1 : -1;
                ++ringOneWayCount;
            }
        }
        oneWayCount += ringOneWayCount;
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
              << oneWayCount << " one-way divided & Tundikhel ring carriageways.\n";
}

void CityMap::BuildTrafficSignals() {
    trafficSignals_.clear();

    const char* signalChowkIds[] = {
        "baneshwor_chowk", "koteshwor", "tinkune", "chabahil",
        "kalanki", "balkhu", "satdobato", "gwarko", "maharajgunj",
        "tripureshwor", "thapathali", "kalimati"
    };
    std::vector<Vector2> signalCenters;
    for (const char* id : signalChowkIds) {
        if (HasLandmark(id)) signalCenters.push_back(GetLandmarkPos(id));
    }
    if (loadedFromOSM_ && HasLandmark("singha_durbar")) {
        // Major 4-way chowk right outside Singha Durbar Main West Gate (Ramshah Path x Prithvi Path)
        signalCenters.push_back({-1400.2f, -1112.2f});
    }
    if (loadedFromOSM_ && HasLandmark("narayanhiti")) {
        // Narayanhiti South Main Gate Junction (Durbar Marg x Narayanhiti Path x Narayanhiti Marg -> Nagpokhari!)
        signalCenters.push_back({-1770.0f, -2743.0f});
    }
    if (loadedFromOSM_ && HasLandmark("naxal_bhagwati")) {
        // Exact real OSM Naxal Bhagwati Chowk (Bhagwati Marg x Naxal Bhagwati Marg x Thirbam Sadak 3!)
        signalCenters.push_back({-703.0f, -2679.6f});
    }
    if (loadedFromOSM_) {
        // Central One-Way Ring major signalized junctions: Sundhara, Bhotahity/Ratna Park, Jamal, Ghantaghar/Tri-Chandra & Bhadrakali!
        signalCenters.push_back({-2202.0f, -1298.3f});
        signalCenters.push_back({-2130.1f, -2025.5f});
        signalCenters.push_back({-2063.0f, -2244.9f});
        signalCenters.push_back({-1930.3f, -1962.1f});
        signalCenters.push_back({-1892.2f, -1277.2f});
        // Baneshwor -> Anamnagar -> Singha Durbar arterial traffic signals
        signalCenters.push_back({  10.0f,  -214.0f});  // Baneshwor–Bhakti Thapa Junction
        signalCenters.push_back({-815.0f,  -545.0f});  // Anamnagar Chowk
    }

    int idx = 0;
    for (const Vector2& c : signalCenters) {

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
    const bool hasMaitighar = HasLandmark("maitighar");
    const Vector2 maitigharPos = hasMaitighar ? GetLandmarkPos("maitighar") : Vector2{0.0f, 0.0f};
    const bool hasFunPark = HasLandmark("fun_park");
    const Vector2 funParkPos = hasFunPark ? GetLandmarkPos("fun_park") : Vector2{0.0f, 0.0f};
    for (const auto& park : parks_) {
        if (park.points.empty()) continue;
        Vector2 c{0, 0};
        for (const auto& pt : park.points) { c.x += pt.x; c.y += pt.y; }
        c.x /= park.points.size();
        c.y /= park.points.size();
        // Skip trees inside Maitighar Mandala roundabout island so the monument stands clean in the road center!
        if (hasMaitighar && std::hypot(c.x - maitigharPos.x, c.y - maitigharPos.y) < 34.0f) continue;
        for (size_t i = 0; i < park.points.size() && parkTrees_.size() < 420; i += 2) {
            Vector2 p = park.points[i];
            Vector2 tp{p.x + (c.x - p.x) * 0.28f, p.y + (c.y - p.y) * 0.28f};
            if (hasMaitighar && std::hypot(tp.x - maitigharPos.x, tp.y - maitigharPos.y) < 25.0f) continue;
            if (hasFunPark && std::hypot(tp.x - funParkPos.x, tp.y - funParkPos.y) < 36.0f) continue;
            parkTrees_.push_back(tp);
        }
    }

    struct GardenDef { const char* id; float radius; int count; };
    const GardenDef gardens[] = {
        {"swayambhunath", 36.0f, 20},
        {"swayambhunath", 58.0f, 24},
        {"boudhanath", 46.0f, 14},
        {"dharahara", 24.0f, 10},
        {"pashupatinath", 34.0f, 16},
    };
    for (const auto& g : gardens) {
        if (!HasLandmark(g.id)) continue;
        Vector2 center = GetLandmarkPos(g.id);
        for (int t = 0; t < g.count; ++t) {
            float ang = static_cast<float>(t) * (2.0f * PI / static_cast<float>(g.count));
            Vector2 tp{
                center.x + std::cos(ang) * g.radius,
                center.y + std::sin(ang) * g.radius,
            };
            parkTrees_.push_back(tp);
        }
    }

    // Full-scale 38.6-ha Singha Durbar Secretariat estate avenues & landscaped lawn trees
    if (singhaDurbarCompound_.size() >= 12) {
        const Vector2 sdPos = HasLandmark("singha_durbar") ? GetLandmarkPos("singha_durbar") : Vector2{-1346.0f, -1101.2f};
        const Vector2 sdAveEW0{-1248.0f, -1080.0f};
        const Vector2 sdAveEW1{ -773.2f,  -898.5f};
        const Vector2 sdAveNS0{-1025.0f, -1265.0f};
        const Vector2 sdAveNS1{-1160.0f,  -682.0f};
        const Vector2 sdPlazaC{-1065.0f,  -995.0f};

        auto isInsideSdMinistry = [&](Vector2 p) -> bool {
            int cx = static_cast<int>(std::floor(p.x / kCellSize));
            int cz = static_cast<int>(std::floor(p.y / kCellSize));
            for (int ox = -1; ox <= 1; ++ox) {
                for (int oz = -1; oz <= 1; ++oz) {
                    auto it = grid_.find(CellKey(cx + ox, cz + oz));
                    if (it == grid_.end()) continue;
                    for (int idx : it->second) {
                        const auto& b = buildings_[idx];
                        if (p.x >= b.minBounds.x - 5.5f && p.x <= b.maxBounds.x + 5.5f &&
                            p.y >= b.minBounds.y - 5.5f && p.y <= b.maxBounds.y + 5.5f) {
                            return true;
                        }
                    }
                }
            }
            return false;
        };

        auto tryAddSinghaTree = [&](Vector2 p, bool allowNearAvenue) {
            if (!PointInPolygon(p, singhaDurbarCompound_)) return;
            if (std::hypot(p.x - sdPos.x, p.y - sdPos.y) < 102.0f) return;
            if (std::hypot(p.x - sdPlazaC.x, p.y - sdPlazaC.y) < 34.0f) return;
            if (std::hypot(p.x + 773.2f, p.y + 898.5f) < 26.0f) return;  // East Gate apron
            if (std::hypot(p.x + 1160.0f, p.y + 682.0f) < 24.0f) return; // South Gate apron
            if (!allowNearAvenue) {
                Vector2 cpEW = ClosestPointOnSegment(p, sdAveEW0, sdAveEW1);
                if (std::hypot(p.x - cpEW.x, p.y - cpEW.y) < 16.0f) return;
                Vector2 cpNS = ClosestPointOnSegment(p, sdAveNS0, sdAveNS1);
                if (std::hypot(p.x - cpNS.x, p.y - cpNS.y) < 16.0f) return;
            }
            if (isInsideSdMinistry(p)) return;
            parkTrees_.push_back(p);
        };

        // Formal stately tree-lined boulevards along East-West and North-South Secretariat Avenues
        auto lineAvenueTrees = [&](Vector2 a, Vector2 b, float spacing, float offset) {
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 20.0f) return;
            float ux = dx / len, uz = dz / len;
            float nx = -uz, nz = ux;
            for (float s = 26.0f; s < len - 24.0f; s += spacing) {
                for (float side : {-1.0f, 1.0f}) {
                    tryAddSinghaTree({a.x + ux * s + nx * side * offset, a.y + uz * s + nz * side * offset}, true);
                }
            }
        };
        lineAvenueTrees(sdAveEW0, sdAveEW1, 44.0f, 12.8f);
        lineAvenueTrees(sdAveNS0, sdAveNS1, 46.0f, 12.2f);

        // Scattered heritage campus shade trees across the 38.6-ha Secretariat grounds
        int sdIdx = 0;
        for (float x = -1410.0f; x <= -740.0f; x += 62.0f) {
            for (float z = -1340.0f; z <= -620.0f; z += 62.0f) {
                ++sdIdx;
                float jx = static_cast<float>((sdIdx * 23) % 19 - 9);
                float jz = static_cast<float>((sdIdx * 37) % 19 - 9);
                tryAddSinghaTree({x + jx, z + jz}, false);
            }
        }
    }

    // Full-scale 35.7-ha Narayanhiti Royal Palace Gardens & Northern/Eastern Royal Forest Woodlands
    if (narayanhitiCompound_.size() >= 10) {
        const Vector2 palPos = HasLandmark("narayanhiti") ? GetLandmarkPos("narayanhiti") : Vector2{-1756.0f, -2852.0f};
        const Vector2 pGate = narayanhitiCompound_[1];
        const Vector2 nGate = narayanhitiCompound_[7];
        const Vector2 eastPond{-1455.0f, -2955.0f};
        const Vector2 northDriveA{-1725.0f, -2925.0f};
        const Vector2 eastPromB{-1455.0f, -2955.0f};

        auto tryAddNarayanhitiTree = [&](Vector2 p, bool allowNearDrive) {
            if (!PointInPolygon(p, narayanhitiCompound_)) return;
            // Keep main Palace complex (128m x 98m) & South Durbar Marg ceremonial sightline crystal clear!
            if (std::hypot(p.x - palPos.x, p.y - palPos.y) < 88.0f) return;
            if (std::hypot(p.x - pGate.x, p.y - pGate.y) < 34.0f) return;
            if (std::hypot(p.x - nGate.x, p.y - nGate.y) < 24.0f) return;
            if (std::hypot(p.x - eastPond.x, p.y - eastPond.y) < 38.0f) return;
            if (!allowNearDrive) {
                Vector2 cpS = ClosestPointOnSegment(p, pGate, palPos);
                if (std::hypot(p.x - cpS.x, p.y - cpS.y) < 24.0f) return;
                Vector2 cpN = ClosestPointOnSegment(p, northDriveA, nGate);
                if (std::hypot(p.x - cpN.x, p.y - cpN.y) < 14.5f) return;
                Vector2 cpE = ClosestPointOnSegment(p, {palPos.x + 70.0f, palPos.y - 10.0f}, eastPromB);
                if (std::hypot(p.x - cpE.x, p.y - cpE.y) < 14.0f) return;
            }
            if (IsPointOnRoadAsphalt(p, 3.5f)) return;
            parkTrees_.push_back(p);
        };

        // Ceremonial royal cypress / shade trees flanking the South Approach & North Drive
        for (float s = 18.0f; s <= 56.0f; s += 19.0f) {
            for (float side : {-14.5f, 14.5f}) {
                tryAddNarayanhitiTree({pGate.x + 0.128f * s + 0.992f * side, pGate.y - 0.992f * s + 0.128f * side}, true);
            }
        }
        // Iconic lush Narayanhiti Royal Forest Parkland stretching north to Uttardhoka & east to Nagpokhari Sadak!
        int npIdx = 0;
        for (float x = -1968.0f; x <= -1132.0f; x += 48.0f) {
            for (float z = -3245.0f; z <= -2780.0f; z += 48.0f) {
                ++npIdx;
                // Slightly sparser on manicured southern front lawn, dense royal woodland in north & east park!
                bool inFrontLawn = (z > -2890.0f && x < -1540.0f);
                if (inFrontLawn && (npIdx % 2 == 0)) continue;
                float jx = static_cast<float>((npIdx * 19) % 17 - 8);
                float jz = static_cast<float>((npIdx * 31) % 17 - 8);
                tryAddNarayanhitiTree({x + jx, z + jz}, false);
            }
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

    // TIA Airport Access Boulevard & Terminal Plaza Landscaping Trees (cleanly framing Golden Namaste Gate -> Terminals!)
    if (HasLandmark("airport")) {
        for (float x = 1982.0f; x <= 2236.0f; x += 26.0f) {
            float t = (x - 1904.0f) / (2268.0f - 1904.0f);
            float bz = -929.0f + t * 9.0f;
            parkTrees_.push_back({x, bz - 11.5f});
            parkTrees_.push_back({x, bz + 11.5f});
        }
        const Vector2 tiaPos = GetLandmarkPos("airport");
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};
        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };
        for (float s = -140.0f; s <= 240.0f; s += 38.0f) {
            parkTrees_.push_back(rwyPt(s, -228.0f));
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
    minimapRoadGrid_.clear();
    roadSegs_.reserve(roads_.size() * 4);
    for (int rIdx = 0; rIdx < static_cast<int>(roads_.size()); ++rIdx) {
        const auto& r = roads_[rIdx];
        if (r.points.size() < 2) continue;
        float halfW = r.width * 0.5f;
        bool isWide = (r.kind == "main" || r.kind == "secondary" || r.kind == "residential");
        float pad = halfW + 3.2f;

        float roadMinX = r.points[0].x, roadMaxX = r.points[0].x;
        float roadMinZ = r.points[0].y, roadMaxZ = r.points[0].y;
        for (const auto& pt : r.points) {
            roadMinX = std::min(roadMinX, pt.x);
            roadMaxX = std::max(roadMaxX, pt.x);
            roadMinZ = std::min(roadMinZ, pt.y);
            roadMaxZ = std::max(roadMaxZ, pt.y);
        }
        int mMinCX = static_cast<int>(std::floor(roadMinX / kMinimapCellSize));
        int mMaxCX = static_cast<int>(std::floor(roadMaxX / kMinimapCellSize));
        int mMinCZ = static_cast<int>(std::floor(roadMinZ / kMinimapCellSize));
        int mMaxCZ = static_cast<int>(std::floor(roadMaxZ / kMinimapCellSize));
        for (int cx = mMinCX; cx <= mMaxCX; ++cx) {
            for (int cz = mMinCZ; cz <= mMaxCZ; ++cz) {
                minimapRoadGrid_[CellKey(cx, cz)].push_back(rIdx);
            }
        }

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
    // 0. Subdivided 192x192 Real SRTM + Sculpted Escarpment Kathmandu Valley Terrain Mesh (Full 10km x 10km Ring Road!)
    {
        TriBuilder gb;
        const int gridN = 192;
        float x0 = minBounds.x - 450.0f;
        float x1 = maxBounds.x + 450.0f;
        float z0 = minBounds.y - 450.0f;
        float z1 = maxBounds.y + 450.0f;
        float stepX = (x1 - x0) / static_cast<float>(gridN);
        float stepZ = (z1 - z0) / static_cast<float>(gridN);
        Color gCol{138, 131, 121, 255};

        for (int r = 0; r < gridN; ++r) {
            float za = z0 + r * stepZ;
            float zb = z0 + (r + 1) * stepZ;
            for (int c = 0; c < gridN; ++c) {
                float xa = x0 + c * stepX;
                float xb = x0 + (c + 1) * stepX;

                Vector3 p00{xa, GetBaseTerrainHeight(xa, za), za};
                Vector3 p01{xa, GetBaseTerrainHeight(xa, zb), zb};
                Vector3 p11{xb, GetBaseTerrainHeight(xb, zb), zb};
                Vector3 p10{xb, GetBaseTerrainHeight(xb, za), za};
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

    // Unified 300m x 300m spatial chunk map for roads, raised footpaths, water, bridges, parks, walls, shopfronts, roofs & billboards
    struct ChunkBuildData {
        int cx = 0;
        int cz = 0;
        TriBuilder roadBuilder;
        TriBuilder sidewalkBuilder;
        TriBuilder wallBuilder;
        TriBuilder shopBuilder;
        TriBuilder roofBuilder;
        TriBuilder billboardBuilder;
        TriBuilder bridgeBuilder;
        TriBuilder waterBuilder;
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

    // 1. Parks -> chunked roadBuilder (conformed to base terrain!)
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
                {p0.x, GetBaseTerrainHeight(p0.x, p0.y) + 0.08f, p0.y},
                {p2.x, GetBaseTerrainHeight(p2.x, p2.y) + 0.08f, p2.y},
                {p1.x, GetBaseTerrainHeight(p1.x, p1.y) + 0.08f, p1.y},
                {p0.x * 0.06f, p0.y * 0.06f},
                {p2.x * 0.06f, p2.y * 0.06f},
                {p1.x * 0.06f, p1.y * 0.06f},
                n, Color{62, 114, 58, 255});
        }
    }

    // 1B. Subdivided Animated River & Sacred Pond Water Meshes + Kathmandu Stone River Embankments!

    // Spatial hash of bridge piers for O(1) whitewater wake turbulence stamping in water vertices
    std::unordered_map<long long, std::vector<Vector2>> pierGrid;
    for (const auto& pp : bridgePiers_) {
        int pcx = static_cast<int>(std::floor(pp.x / kCellSize));
        int pcz = static_cast<int>(std::floor(pp.y / kCellSize));
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                pierGrid[CellKey(pcx + dx, pcz + dz)].push_back(pp);
            }
        }
    }
    auto pierWakeAt = [&](Vector2 pt) -> float {
        int pcx = static_cast<int>(std::floor(pt.x / kCellSize));
        int pcz = static_cast<int>(std::floor(pt.y / kCellSize));
        auto it = pierGrid.find(CellKey(pcx, pcz));
        if (it == pierGrid.end()) return 0.0f;
        float best = 0.0f;
        for (const auto& pp : it->second) {
            float d = std::hypot(pt.x - pp.x, pt.y - pp.y);
            if (d < 9.5f) {
                float w = 1.0f - d / 9.5f;
                best = std::max(best, w * w);
            }
        }
        return best;
    };
    auto makeWaterColor = [&](float depth01, bool isRiver, float wake01) -> Color {
        return Color{
            static_cast<unsigned char>(std::clamp(depth01 * 255.0f, 0.0f, 255.0f)),
            static_cast<unsigned char>(isRiver ? 255 : 0),
            static_cast<unsigned char>(std::clamp(wake01 * 255.0f, 0.0f, 255.0f)),
            255
        };
    };

    const bool hasBijuli = HasLandmark("bijulibazar_bridge");
    const Vector2 bijuliPos = hasBijuli ? GetLandmarkPos("bijulibazar_bridge") : Vector2{0.0f, 0.0f};
    auto heightFnBase = [&](float x, float z) { return GetBaseTerrainHeight(x, z); };
    const Color bankStoneCol{134, 128, 118, 255};
    const Color bankCopingCol{188, 184, 174, 255};
    const Color bankDarkFoot{96, 94, 88, 255};

    RiverSpatialGrid riverGrid;
    for (const auto& water : waters_) {
        if (water.points.size() < 3) continue;
        float mnX = 1e9f, mxX = -1e9f, mnZ = 1e9f, mxZ = -1e9f;
        bool isRiver = IsWaterBodyRiver(water, mnX, mxX, mnZ, mxZ);
        float wYOff = isRiver ? 0.14f : 0.16f;

        const size_t nPts = water.points.size();
        const bool isRibbon = isRiver && IsRibbonRiver(water);

        if (isRibbon) {
            const size_t m = nPts / 2;
            // Determine downstream direction using terrain elevation difference between ends
            Vector2 cStart{(water.points[0].x + water.points[nPts - 1].x) * 0.5f,
                           (water.points[0].y + water.points[nPts - 1].y) * 0.5f};
            Vector2 cEnd{(water.points[m - 1].x + water.points[m].x) * 0.5f,
                         (water.points[m - 1].y + water.points[m].y) * 0.5f};
            float flowSign = (GetBaseTerrainHeight(cEnd.x, cEnd.y) <= GetBaseTerrainHeight(cStart.x, cStart.y)) ? 1.0f : -1.0f;

            constexpr float kFrac[5] = {0.0f, 0.22f, 0.50f, 0.78f, 1.0f};
            constexpr float kDepth[5] = {0.0f, 0.68f, 1.00f, 0.68f, 0.0f};

            for (size_t k = 0; k + 1 < m; ++k) {
                Vector2 l0 = water.points[k];
                Vector2 l1 = water.points[k + 1];
                Vector2 r0 = water.points[nPts - 1 - k];
                Vector2 r1 = water.points[nPts - 2 - k];
                riverGrid.AddTri(l0, l1, r1);
                riverGrid.AddTri(l0, r1, r0);

                Vector2 mid0{(l0.x + r0.x) * 0.5f, (l0.y + r0.y) * 0.5f};
                Vector2 mid1{(l1.x + r1.x) * 0.5f, (l1.y + r1.y) * 0.5f};
                float segLen = std::hypot(mid1.x - mid0.x, mid1.y - mid0.y);
                if (segLen < 0.2f) continue;

                Vector2 fDir{(mid1.x - mid0.x) / segLen * flowSign,
                             (mid1.y - mid0.y) / segLen * flowSign};

                int subL = std::max(1, static_cast<int>(std::ceil(segLen / 12.0f)));
                for (int s = 0; s < subL; ++s) {
                    float t0 = static_cast<float>(s) / static_cast<float>(subL);
                    float t1 = static_cast<float>(s + 1) / static_cast<float>(subL);
                    Vector2 la{l0.x + (l1.x - l0.x) * t0, l0.y + (l1.y - l0.y) * t0};
                    Vector2 lb{l0.x + (l1.x - l0.x) * t1, l0.y + (l1.y - l0.y) * t1};
                    Vector2 ra{r0.x + (r1.x - r0.x) * t0, r0.y + (r1.y - r0.y) * t0};
                    Vector2 rb{r0.x + (r1.x - r0.x) * t1, r0.y + (r1.y - r0.y) * t1};

                    Vector2 row0[5], row1[5];
                    Color col0[5], col1[5];
                    Vector3 v0[5], v1[5];
                    for (int b = 0; b < 5; ++b) {
                        float u = kFrac[b];
                        row0[b] = {la.x + (ra.x - la.x) * u, la.y + (ra.y - la.y) * u};
                        row1[b] = {lb.x + (rb.x - lb.x) * u, lb.y + (rb.y - lb.y) * u};
                        v0[b] = {row0[b].x, GetBaseTerrainHeight(row0[b].x, row0[b].y) + wYOff, row0[b].y};
                        v1[b] = {row1[b].x, GetBaseTerrainHeight(row1[b].x, row1[b].y) + wYOff, row1[b].y};
                        col0[b] = makeWaterColor(kDepth[b], true, pierWakeAt(row0[b]));
                        col1[b] = makeWaterColor(kDepth[b], true, pierWakeAt(row1[b]));
                    }

                    Vector2 qMid{(row0[2].x + row1[2].x) * 0.5f, (row0[2].y + row1[2].y) * 0.5f};
                    auto& chW = getChunk(qMid.x, qMid.y);
                    Vector3 wn{0.0f, 1.0f, 0.0f};
                    for (int b = 0; b < 4; ++b) {
                        // Ensure upward (+Y) face winding so backface culling never hides water!
                        Vector3 e1{v0[b + 1].x - v0[b].x, v0[b + 1].y - v0[b].y, v0[b + 1].z - v0[b].z};
                        Vector3 e2{v1[b + 1].x - v0[b].x, v1[b + 1].y - v0[b].y, v1[b + 1].z - v0[b].z};
                        float crossY = e1.z * e2.x - e1.x * e2.z;
                        if (crossY >= 0.0f) {
                            chW.waterBuilder.AddQuadUVCol4(
                                v0[b], v0[b + 1], v1[b + 1], v1[b],
                                fDir, fDir, fDir, fDir, wn,
                                col0[b], col0[b + 1], col1[b + 1], col1[b]);
                        } else {
                            chW.waterBuilder.AddQuadUVCol4(
                                v0[b], v1[b], v1[b + 1], v0[b + 1],
                                fDir, fDir, fDir, fDir, wn,
                                col0[b], col1[b], col1[b + 1], col0[b + 1]);
                        }
                    }

                    // Kathmandu Stone/Concrete River Corridor Embankment Retaining Walls + Steel Guardrails along both banks!
                    // Kept continuous even beside riverfront corridor roads (like Bagmati Corridor); skipped ONLY on bridges!
                    const Color riverRailSteel{68, 76, 86, 255};
                    const Color riverRailBlue{46, 114, 178, 255};
                    for (int side = 0; side < 2; ++side) {
                        Vector2 ba = (side == 0) ? la : ra;
                        Vector2 bb = (side == 0) ? lb : rb;
                        Vector2 bMid{(ba.x + bb.x) * 0.5f, (ba.y + bb.y) * 0.5f};
                        if (hasBijuli && std::hypot(bMid.x - bijuliPos.x, bMid.y - bijuliPos.y) < 38.0f) continue;
                        if (GetBridgeLift(bMid.x, bMid.y) > 0.25f || IsPointOnBridgeDeck(bMid, 1.8f)) continue;

                        // Push embankment cleanly outward from water edge so dark water AO meets its wet stone footing
                        Vector2 oppA = (side == 0) ? ra : la;
                        Vector2 oppB = (side == 0) ? rb : lb;
                        Vector2 outA{ba.x - oppA.x, ba.y - oppA.y};
                        Vector2 outB{bb.x - oppB.x, bb.y - oppB.y};
                        float laLen = std::max(0.01f, std::hypot(outA.x, outA.y));
                        float lbLen = std::max(0.01f, std::hypot(outB.x, outB.y));
                        Vector2 ea{ba.x + outA.x / laLen * 0.58f, ba.y + outA.y / laLen * 0.58f};
                        Vector2 eb{bb.x + outB.x / lbLen * 0.58f, bb.y + outB.y / lbLen * 0.58f};
                        auto& chB = getChunk(bMid.x, bMid.y);
                        // Wet dark stone footing + battered gabion/concrete retaining wall + coping ledge
                        AddOrientedSlab(chB.roofBuilder, ea, eb, 0.68f, -0.35f, 0.36f, bankDarkFoot, bankStoneCol, false, heightFnBase);
                        AddOrientedSlab(chB.roofBuilder, ea, eb, 0.44f, 0.36f, 0.86f, bankStoneCol, bankCopingCol, false, heightFnBase);
                        // Sleek steel riverside safety railing so drivers see the river clearly but cannot swerve into it!
                        float yA = GetBaseTerrainHeight(ea.x, ea.y);
                        float yB = GetBaseTerrainHeight(eb.x, eb.y);
                        AddBeam3D(chB.bridgeBuilder, {ea.x, yA + 1.24f, ea.y}, {eb.x, yB + 1.24f, eb.y}, 0.055f, 0.055f, riverRailBlue);
                        AddBeam3D(chB.bridgeBuilder, {ea.x, yA + 1.02f, ea.y}, {eb.x, yB + 1.02f, eb.y}, 0.038f, 0.038f, riverRailSteel);
                        AddBeam3D(chB.bridgeBuilder, {ea.x, yA + 0.82f, ea.y}, {ea.x, yA + 1.26f, ea.y}, 0.045f, 0.045f, riverRailSteel);
                    }
                }
            }
        } else {
            // General water polygons (OSM riverbank areas & all Kathmandu sacred ponds like Rani Pokhari, Kamal Pokhari, Pimbahal!)
            float depthScale = isRiver ? 9.0f : 6.0f;
            constexpr float kEdgeCell = 16.0f;
            std::unordered_map<long long, std::vector<size_t>> edgeGrid;
            for (size_t e = 0; e < nPts; ++e) {
                Vector2 ea = water.points[e];
                Vector2 eb = water.points[(e + 1) % nPts];
                int c0x = static_cast<int>(std::floor(std::min(ea.x, eb.x) / kEdgeCell));
                int c1x = static_cast<int>(std::floor(std::max(ea.x, eb.x) / kEdgeCell));
                int c0z = static_cast<int>(std::floor(std::min(ea.y, eb.y) / kEdgeCell));
                int c1z = static_cast<int>(std::floor(std::max(ea.y, eb.y) / kEdgeCell));
                for (int cx = c0x; cx <= c1x; ++cx) {
                    for (int cz = c0z; cz <= c1z; ++cz) {
                        edgeGrid[CellKey(cx, cz)].push_back(e);
                    }
                }
            }
            auto distToEdge = [&](Vector2 pt) -> float {
                int cx = static_cast<int>(std::floor(pt.x / kEdgeCell));
                int cz = static_cast<int>(std::floor(pt.y / kEdgeCell));
                float minD = depthScale;
                for (int dx = -1; dx <= 1; ++dx) {
                    for (int dz = -1; dz <= 1; ++dz) {
                        auto it = edgeGrid.find(CellKey(cx + dx, cz + dz));
                        if (it == edgeGrid.end()) continue;
                        for (size_t e : it->second) {
                            Vector2 cp = ClosestPointOnSegment(pt, water.points[e], water.points[(e + 1) % nPts]);
                            float d = std::hypot(pt.x - cp.x, pt.y - cp.y);
                            if (d < minD) minD = d;
                        }
                    }
                }
                return minD;
            };

            auto emitWaterTri = [&](auto&& self, Vector2 p0, Vector2 p1, Vector2 p2, int lvl) -> void {
                float e01 = std::hypot(p1.x - p0.x, p1.y - p0.y);
                float e12 = std::hypot(p2.x - p1.x, p2.y - p1.y);
                float e20 = std::hypot(p0.x - p2.x, p0.y - p2.y);
                float maxE = std::max(e01, std::max(e12, e20));
                if (lvl < 3 && maxE > 15.0f) {
                    if (e01 >= e12 && e01 >= e20) {
                        Vector2 m{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
                        self(self, p0, m, p2, lvl + 1);
                        self(self, m, p1, p2, lvl + 1);
                    } else if (e12 >= e20) {
                        Vector2 m{(p1.x + p2.x) * 0.5f, (p1.y + p2.y) * 0.5f};
                        self(self, p0, p1, m, lvl + 1);
                        self(self, p0, m, p2, lvl + 1);
                    } else {
                        Vector2 m{(p2.x + p0.x) * 0.5f, (p2.y + p0.y) * 0.5f};
                        self(self, p0, p1, m, lvl + 1);
                        self(self, m, p1, p2, lvl + 1);
                    }
                    return;
                }

                float tx = (p0.x + p1.x + p2.x) / 3.0f;
                float tz = (p0.y + p1.y + p2.y) / 3.0f;
                auto& chTri = getChunk(tx, tz);
                Vector2 fDir{0.0f, 0.0f};
                if (isRiver) {
                    // Gently flow downhill along Kathmandu valley slope
                    float hL = GetBaseTerrainHeight(tx - 6.0f, tz);
                    float hR = GetBaseTerrainHeight(tx + 6.0f, tz);
                    float hD = GetBaseTerrainHeight(tx, tz - 6.0f);
                    float hU = GetBaseTerrainHeight(tx, tz + 6.0f);
                    float gx = hL - hR, gz = hD - hU;
                    float gl = std::hypot(gx, gz);
                    if (gl > 0.01f) fDir = {gx / gl, gz / gl};
                    else fDir = {-0.6f, 0.8f};
                }

                Color c0 = makeWaterColor(std::clamp(distToEdge(p0) / depthScale, 0.0f, 1.0f), isRiver, pierWakeAt(p0));
                Color c1 = makeWaterColor(std::clamp(distToEdge(p1) / depthScale, 0.0f, 1.0f), isRiver, pierWakeAt(p1));
                Color c2 = makeWaterColor(std::clamp(distToEdge(p2) / depthScale, 0.0f, 1.0f), isRiver, pierWakeAt(p2));

                Vector3 v0{p0.x, GetBaseTerrainHeight(p0.x, p0.y) + wYOff, p0.y};
                Vector3 v1{p1.x, GetBaseTerrainHeight(p1.x, p1.y) + wYOff, p1.y};
                Vector3 v2{p2.x, GetBaseTerrainHeight(p2.x, p2.y) + wYOff, p2.y};
                Vector3 eA{v2.x - v0.x, v2.y - v0.y, v2.z - v0.z};
                Vector3 eB{v1.x - v0.x, v1.y - v0.y, v1.z - v0.z};
                float crossY = eA.z * eB.x - eA.x * eB.z;
                if (crossY >= 0.0f) {
                    chTri.waterBuilder.AddTriUVCol3(v0, v2, v1, fDir, fDir, fDir, {0.0f, 1.0f, 0.0f}, c0, c2, c1);
                } else {
                    chTri.waterBuilder.AddTriUVCol3(v0, v1, v2, fDir, fDir, fDir, {0.0f, 1.0f, 0.0f}, c0, c1, c2);
                }
            };

            auto tris = TriangulatePolygon(water.points);
            for (size_t i = 0; i + 2 < tris.size(); i += 3) {
                Vector2 a = water.points[tris[i]];
                Vector2 b = water.points[tris[i + 1]];
                Vector2 c = water.points[tris[i + 2]];
                if (isRiver) riverGrid.AddTri(a, b, c);
                emitWaterTri(emitWaterTri, a, b, c, 0);
            }

            // Perimeter Stone Embankments (for polygon riverbanks like Dhobi Khola / Bagmati)
            // and Stepped Newari Terracotta Brick Ghats + Heritage Iron Railings (for sacred ponds like Rani Pokhari!)
            std::string wNameLow = water.name;
            for (char& chL : wNameLow) chL = static_cast<char>(std::tolower(static_cast<unsigned char>(chL)));
            bool isKamalPokhari = (wNameLow.find("kamal") != std::string::npos && wNameLow.find("pokhari") != std::string::npos);
            bool isRaniPokhari = (wNameLow.find("rani") != std::string::npos && wNameLow.find("pokhari") != std::string::npos);

            if (!isKamalPokhari) {
                const Color pondBrick{164, 72, 52, 255};
                const Color pondBrickDark{126, 52, 38, 255};
                const Color pondCoping{206, 198, 184, 255};
                const Color pondRail{38, 42, 48, 255};
                const Color riverRailSteel{68, 76, 86, 255};
                const Color riverRailBlue{46, 114, 178, 255};

                for (size_t e = 0; e < nPts; ++e) {
                    Vector2 ea = water.points[e];
                    Vector2 eb = water.points[(e + 1) % nPts];
                    float elen = std::hypot(eb.x - ea.x, eb.y - ea.y);
                    if (elen < 0.6f) continue;

                    Vector2 eMid{(ea.x + eb.x) * 0.5f, (ea.y + eb.y) * 0.5f};
                    if (isRiver) {
                        if (hasBijuli && std::hypot(eMid.x - bijuliPos.x, eMid.y - bijuliPos.y) < 38.0f) continue;
                        if (GetBridgeLift(eMid.x, eMid.y) > 0.25f || IsPointOnBridgeDeck(eMid, 1.8f)) continue;
                    }

                    Vector2 perp{-(eb.y - ea.y) / elen, (eb.x - ea.x) / elen};
                    Vector2 probe{eMid.x + perp.x * 0.45f, eMid.y + perp.y * 0.45f};
                    if (PointInPolygon(probe, water.points)) {
                        perp.x = -perp.x;
                        perp.y = -perp.y;
                    }

                    int subE = std::max(1, static_cast<int>(std::ceil(elen / 12.0f)));
                    for (int se = 0; se < subE; ++se) {
                        float t0 = static_cast<float>(se) / static_cast<float>(subE);
                        float t1 = static_cast<float>(se + 1) / static_cast<float>(subE);
                        Vector2 pA{ea.x + (eb.x - ea.x) * t0, ea.y + (eb.y - ea.y) * t0};
                        Vector2 pB{ea.x + (eb.x - ea.x) * t1, ea.y + (eb.y - ea.y) * t1};
                        Vector2 pm{(pA.x + pB.x) * 0.5f, (pA.y + pB.y) * 0.5f};
                        if (isRiver && (GetBridgeLift(pm.x, pm.y) > 0.25f || IsPointOnBridgeDeck(pm, 1.8f))) continue;

                        Vector2 wa{pA.x + perp.x * 0.55f, pA.y + perp.y * 0.55f};
                        Vector2 wb{pB.x + perp.x * 0.55f, pB.y + perp.y * 0.55f};
                        auto& chB = getChunk(pm.x, pm.y);
                        float yA = GetBaseTerrainHeight(wa.x, wa.y);
                        float yB = GetBaseTerrainHeight(wb.x, wb.y);

                        if (isRiver) {
                            AddOrientedSlab(chB.roofBuilder, wa, wb, 0.65f, -0.35f, 0.36f, bankDarkFoot, bankStoneCol, false, heightFnBase);
                            AddOrientedSlab(chB.roofBuilder, wa, wb, 0.42f, 0.36f, 0.86f, bankStoneCol, bankCopingCol, false, heightFnBase);
                            AddBeam3D(chB.bridgeBuilder, {wa.x, yA + 1.24f, wa.y}, {wb.x, yB + 1.24f, wb.y}, 0.055f, 0.055f, riverRailBlue);
                            AddBeam3D(chB.bridgeBuilder, {wa.x, yA + 1.02f, wa.y}, {wb.x, yB + 1.02f, wb.y}, 0.038f, 0.038f, riverRailSteel);
                            AddBeam3D(chB.bridgeBuilder, {wa.x, yA + 0.82f, wa.y}, {wa.x, yA + 1.26f, wa.y}, 0.045f, 0.045f, riverRailSteel);
                        } else {
                            // Sacred Kathmandu Pond: stepped wet brick ghat + terracotta wall + coping + wrought-iron railing!
                            AddOrientedSlab(chB.roofBuilder, wa, wb, 0.85f, -0.25f, 0.36f, pondBrickDark, pondBrick, false, heightFnBase);
                            AddOrientedSlab(chB.roofBuilder, wa, wb, 0.46f, 0.36f, 0.84f, pondBrick, pondCoping, false, heightFnBase);
                            AddBeam3D(chB.bridgeBuilder, {wa.x, yA + 1.32f, wa.y}, {wb.x, yB + 1.32f, wb.y}, 0.045f, 0.045f, pondRail);
                            AddBeam3D(chB.bridgeBuilder, {wa.x, yA + 1.06f, wa.y}, {wb.x, yB + 1.06f, wb.y}, 0.032f, 0.032f, pondRail);
                            AddBeam3D(chB.bridgeBuilder, {wa.x, yA + 0.82f, wa.y}, {wa.x, yA + 1.35f, wa.y}, 0.042f, 0.042f, pondRail);
                        }
                    }
                }
            }

            // Iconic Rani Pokhari Bal Gopaleshwor Shiva Temple Island & West White Stone Causeway Bridge!
            if (isRaniPokhari) {
                Vector2 rc{(mnX + mxX) * 0.5f, (mnZ + mxZ) * 0.5f};
                auto& chRP = getChunk(rc.x, rc.y);
                float gy = GetBaseTerrainHeight(rc.x, rc.y);
                const Color rpWhite{242, 238, 230, 255};
                const Color rpCream{224, 214, 196, 255};
                const Color rpBrick{166, 74, 52, 255};
                const Color rpGold{238, 196, 56, 255};
                const Color rpDark{44, 40, 38, 255};
                const Color rpGlow{255, 214, 132, 175};

                // Stepped island brick/stone courtyard platform rising cleanly out of Rani Pokhari
                chRP.roofBuilder.AddBox({rc.x, gy + 0.45f, rc.y}, {22.0f, 1.30f, 22.0f}, rpBrick);
                chRP.roofBuilder.AddBox({rc.x, gy + 1.25f, rc.y}, {19.5f, 0.55f, 19.5f}, rpCream);
                chRP.roofBuilder.AddBox({rc.x, gy + 1.75f, rc.y}, {14.0f, 0.65f, 14.0f}, rpWhite);
                // White Granthakut / Shikhara Temple Sanctuary + dark arched portals
                chRP.roofBuilder.AddBox({rc.x, gy + 4.55f, rc.y}, {9.4f, 5.2f, 9.4f}, rpWhite);
                chRP.roofBuilder.AddBox({rc.x, gy + 3.65f, rc.y}, {9.65f, 2.8f, 3.0f}, rpDark);
                chRP.roofBuilder.AddBox({rc.x, gy + 3.65f, rc.y}, {3.0f, 2.8f, 9.65f}, rpDark);
                // Tiered carved white dome & tall tapered Shikhara spire + golden Gajur pinnacle!
                chRP.roofBuilder.AddBox({rc.x, gy + 7.55f, rc.y}, {10.4f, 0.65f, 10.4f}, rpCream);
                chRP.roofBuilder.AddBox({rc.x, gy + 8.75f, rc.y}, {7.4f, 2.1f, 7.4f}, rpWhite);
                chRP.roofBuilder.AddBox({rc.x, gy + 10.45f, rc.y}, {5.2f, 1.6f, 5.2f}, rpWhite);
                chRP.roofBuilder.AddBox({rc.x, gy + 11.85f, rc.y}, {3.2f, 1.4f, 3.2f}, rpWhite);
                chRP.roofBuilder.AddBox({rc.x, gy + 12.95f, rc.y}, {1.6f, 1.0f, 1.6f}, rpGold);
                chRP.roofBuilder.AddBox({rc.x, gy + 14.05f, rc.y}, {0.42f, 1.6f, 0.42f}, rpGold);
                // 4 corner temple shrine spires & warm evening courtyard lanterns
                for (float sx : {-1.0f, 1.0f}) {
                    for (float sz : {-1.0f, 1.0f}) {
                        chRP.roofBuilder.AddBox({rc.x + sx * 4.2f, gy + 8.45f, rc.y + sz * 4.2f}, {1.5f, 2.2f, 1.5f}, rpWhite);
                        chRP.roofBuilder.AddBox({rc.x + sx * 4.2f, gy + 9.85f, rc.y + sz * 4.2f}, {0.45f, 0.85f, 0.45f}, rpGold);
                        chRP.bridgeBuilder.AddBox({rc.x + sx * 8.4f, gy + 2.55f, rc.y + sz * 8.4f}, {0.48f, 0.55f, 0.48f}, rpGlow);
                    }
                }
                // Historic white stone causeway bridge connecting West bank (mnX) to the central Shiva temple!
                Vector2 brA{mnX - 1.2f, rc.y};
                Vector2 brB{rc.x - 10.2f, rc.y};
                AddOrientedSlab(chRP.roofBuilder, brA, brB, 2.25f, -0.30f, 1.25f, rpCream, rpWhite, false, heightFnBase);
                for (float bSide : {-2.05f, 2.05f}) {
                    Vector2 rA{brA.x, rc.y + bSide};
                    Vector2 rB{brB.x, rc.y + bSide};
                    AddOrientedSlab(chRP.roofBuilder, rA, rB, 0.22f, 1.25f, 2.10f, rpWhite, rpCream, false, heightFnBase);
                }
            }
        }
    }

    auto pointOverRiver = [&](Vector2 pt) -> bool {
        return riverGrid.Contains(pt);
    };
    auto heightFnRoad = [&](float x, float z) { return GetTerrainHeight(x, z); };
    int riverBridgeSegs = 0;
    int majorArchBridges = 0;

    // Helper: ensure roadside billboards stay clear of hero landmark plazas & intersections
    auto isNearHeroPlaza = [&](Vector2 pos) -> bool {
        for (const auto& lc : landmarkColliders_) {
            if (std::hypot(pos.x - lc.pos.x, pos.y - lc.pos.y) < lc.radius + 26.0f) return true;
        }
        return false;
    };

    // 2. Chunked Sloped Roads, Kathmandu Black-and-Yellow Curbs, Elevated 3D River Bridges, Lane Dashes & Billboards
    // Build a fast 2D spatial hash of all main-road segments so closely-spaced parallel dual carriageways
    // (Prithvi Path, Kanti Path South, Tripureshwor-Thapathali, Ring Road) automatically suppress inner
    // sidewalks & yellow-black curbs instead of poking up into the opposing carriageway!
    struct MainRoadSeg {
        size_t roadIdx;
        Vector2 a;
        Vector2 b;
        float halfW;
    };
    constexpr float kMainHashCell = 30.0f;
    std::vector<MainRoadSeg> mainSegs;
    std::unordered_map<long long, std::vector<int>> mainSegGrid;
    mainSegs.reserve(roads_.size() * 2);
    for (size_t ri = 0; ri < roads_.size(); ++ri) {
        const auto& r = roads_[ri];
        if ((r.kind != "main" && r.kind != "secondary") || r.points.size() < 2) continue;
        float hw = r.width * 0.5f;
        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 a = r.points[i];
            Vector2 b = r.points[i + 1];
            if (std::hypot(b.x - a.x, b.y - a.y) < 0.25f) continue;
            int idx = static_cast<int>(mainSegs.size());
            mainSegs.push_back({ri, a, b, hw});
            int minCX = static_cast<int>(std::floor((std::min(a.x, b.x) - hw - 2.0f) / kMainHashCell));
            int maxCX = static_cast<int>(std::floor((std::max(a.x, b.x) + hw + 2.0f) / kMainHashCell));
            int minCZ = static_cast<int>(std::floor((std::min(a.y, b.y) - hw - 2.0f) / kMainHashCell));
            int maxCZ = static_cast<int>(std::floor((std::max(a.y, b.y) + hw + 2.0f) / kMainHashCell));
            for (int cx = minCX; cx <= maxCX; ++cx) {
                for (int cz = minCZ; cz <= maxCZ; ++cz) {
                    mainSegGrid[CellKey(cx, cz)].push_back(idx);
                }
            }
        }
    }
    auto isSidewalkBlockedByMainRoad = [&](size_t selfRi, Vector2 probe) -> bool {
        int cx = static_cast<int>(std::floor(probe.x / kMainHashCell));
        int cz = static_cast<int>(std::floor(probe.y / kMainHashCell));
        auto it = mainSegGrid.find(CellKey(cx, cz));
        if (it == mainSegGrid.end()) return false;
        for (int sIdx : it->second) {
            const auto& seg = mainSegs[sIdx];
            if (seg.roadIdx == selfRi) continue;
            Vector2 cp = ClosestPointOnSegment(probe, seg.a, seg.b);
            if (std::hypot(probe.x - cp.x, probe.y - cp.y) < seg.halfW + 1.05f) {
                return true;
            }
        }
        return false;
    };

    // Helper: emits a full GTA-Vice-City-grade 3D architectural river bridge over a contiguous span [pStart -> pEnd]!
    auto emitArchitecturalBridgeSpan = [&](size_t selfRi, bool isMainRoad, float halfW, float yOff,
                                           Vector2 pStart, Vector2 pEnd, Vector2 uDir, Vector2 nDir) {
        float spanLen = std::hypot(pEnd.x - pStart.x, pEnd.y - pStart.y);
        if (spanLen < 3.0f) return;

        const Color concDeck{190, 188, 182, 255};
        const Color concSoffit{134, 134, 130, 255};
        const Color concParapet{228, 226, 218, 255};
        const Color walkwayCol{174, 170, 162, 255};
        const Color steelDark{44, 52, 64, 255};
        const Color railBlue{42, 114, 184, 255};
        const Color archWhite{238, 242, 246, 255};
        const Color cableSteel{182, 192, 204, 255};
        const Color pierConc{152, 150, 144, 255};
        const Color pierCapCol{174, 172, 166, 255};
        const Color abutmentCol{162, 158, 150, 255};
        const Color jointSteel{56, 60, 66, 255};
        const Color curbYellow{238, 194, 42, 255};
        const Color curbBlack{34, 36, 40, 255};
        const Color lampGlow{255, 212, 128, 172}; // Vertex alpha < 0.85 -> real HDR emissive glow at dusk/night!

        Vector2 midSpan{(pStart.x + pEnd.x) * 0.5f, (pStart.y + pEnd.y) * 0.5f};
        auto& chSpan = getChunk(midSpan.x, midSpan.y);
        float deckYOff = yOff + 0.04f;
        float walkW = isMainRoad ? 1.45f : 1.05f;

        // Check which sides are outer (don't put railings/arches into an adjacent parallel dual carriageway!)
        bool sideOpen[2] = {true, true};
        for (int si = 0; si < 2; ++si) {
            float side = (si == 0) ? -1.0f : 1.0f;
            Vector2 probe{midSpan.x + nDir.x * side * (halfW + walkW + 0.8f),
                          midSpan.y + nDir.y * side * (halfW + walkW + 0.8f)};
            if (isSidewalkBlockedByMainRoad(selfRi, probe)) {
                sideOpen[si] = false;
            }
        }

        // 1. Solid 3D Box-Girder Underside Soffit, Longitudinal Concrete I-Beams & Side Fascia Beams
        int deckSteps = std::max(2, static_cast<int>(std::ceil(spanLen / 6.0f)));
        for (int s = 0; s < deckSteps; ++s) {
            float t0 = static_cast<float>(s) / static_cast<float>(deckSteps);
            float t1 = static_cast<float>(s + 1) / static_cast<float>(deckSteps);
            Vector2 q0{pStart.x + (pEnd.x - pStart.x) * t0, pStart.y + (pEnd.y - pStart.y) * t0};
            Vector2 q1{pStart.x + (pEnd.x - pStart.x) * t1, pStart.y + (pEnd.y - pStart.y) * t1};
            Vector2 qm{(q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f};
            auto& chB = getChunk(qm.x, qm.y);

            // Solid box-girder underside structural slab spanning full bridge width
            AddOrientedSlab(chB.bridgeBuilder, q0, q1, halfW + walkW * 0.72f,
                            deckYOff - 0.78f, deckYOff - 0.14f, concSoffit, concDeck, false, heightFnRoad);

            // Longitudinal twin steel/concrete underside I-girders running beneath the box deck
            for (float gx : {-halfW * 0.55f, 0.0f, halfW * 0.55f}) {
                Vector2 g0{q0.x + nDir.x * gx, q0.y + nDir.y * gx};
                Vector2 g1{q1.x + nDir.x * gx, q1.y + nDir.y * gx};
                AddOrientedSlab(chB.bridgeBuilder, g0, g1, 0.28f,
                                deckYOff - 1.08f, deckYOff - 0.72f, steelDark, steelDark, false, heightFnRoad);
            }

            // Outer raised pedestrian walkways, yellow-black kerbs & open see-through balustrades
            for (int si = 0; si < 2; ++si) {
                if (!sideOpen[si]) continue;
                float side = (si == 0) ? -1.0f : 1.0f;

                // Elevated concrete walkway deck + thick cantilevered side fascia cornice
                float walkMid = side * (halfW + walkW * 0.5f);
                Vector2 w0{q0.x + nDir.x * walkMid, q0.y + nDir.y * walkMid};
                Vector2 w1{q1.x + nDir.x * walkMid, q1.y + nDir.y * walkMid};
                AddOrientedSlab(chB.bridgeBuilder, w0, w1, walkW * 0.52f,
                                deckYOff - 0.42f, deckYOff + 0.18f, concDeck, walkwayCol, false, heightFnRoad);

                // Alternating Kathmandu yellow-and-black roadside safety curb strip facing traffic
                float kOff = side * (halfW + 0.18f);
                Vector2 k0{q0.x + nDir.x * kOff, q0.y + nDir.y * kOff};
                Vector2 k1{q1.x + nDir.x * kOff, q1.y + nDir.y * kOff};
                Color kc = (s % 2 == 0) ? curbYellow : curbBlack;
                AddOrientedSlab(chB.bridgeBuilder, k0, k1, 0.18f,
                                deckYOff - 0.02f, deckYOff + 0.22f, kc, kc, false, heightFnRoad);

                // Low architectural stepped concrete crash plinth (0.42m tall) — keeps river view wide open!
                float rOff = side * (halfW + walkW - 0.14f);
                Vector2 r0{q0.x + nDir.x * rOff, q0.y + nDir.y * rOff};
                Vector2 r1{q1.x + nDir.x * rOff, q1.y + nDir.y * rOff};
                AddOrientedSlab(chB.bridgeBuilder, r0, r1, 0.19f,
                                deckYOff + 0.18f, deckYOff + 0.56f, concParapet, concDeck, false, heightFnRoad);

                // Twin sleek horizontal metallic steel rails (see-through open railing!)
                float y0 = GetTerrainHeight(r0.x, r0.y) + deckYOff;
                float y1 = GetTerrainHeight(r1.x, r1.y) + deckYOff;
                AddBeam3D(chB.bridgeBuilder, {r0.x, y0 + 0.88f, r0.y}, {r1.x, y1 + 0.88f, r1.y}, 0.045f, 0.045f, steelDark);
                AddBeam3D(chB.bridgeBuilder, {r0.x, y0 + 1.22f, r0.y}, {r1.x, y1 + 1.22f, r1.y}, 0.075f, 0.055f, railBlue);
            }
        }

        // 2. Spaced Vertical Steel Balustrade Stanchions (every ~2.6m) for crisp open-rail silhouette!
        int postCount = std::max(2, static_cast<int>(std::round(spanLen / 2.6f)));
        for (int p = 0; p <= postCount; ++p) {
            float tf = static_cast<float>(p) / static_cast<float>(postCount);
            Vector2 pp{pStart.x + (pEnd.x - pStart.x) * tf, pStart.y + (pEnd.y - pStart.y) * tf};
            auto& chP = getChunk(pp.x, pp.y);
            for (int si = 0; si < 2; ++si) {
                if (!sideOpen[si]) continue;
                float side = (si == 0) ? -1.0f : 1.0f;
                float rOff = side * (halfW + walkW - 0.14f);
                Vector2 rp{pp.x + nDir.x * rOff, pp.y + nDir.y * rOff};
                float gy = GetTerrainHeight(rp.x, rp.y) + deckYOff;
                bool isMajorPost = (p % 4 == 0);
                float pw = isMajorPost ? 0.085f : 0.045f;
                Color pCol = isMajorPost ? concParapet : steelDark;
                AddBeam3D(chP.bridgeBuilder, {rp.x, gy + 0.54f, rp.y}, {rp.x, gy + 1.24f, rp.y}, pw, pw, pCol);
            }
        }

        // 3. Transverse Steel Expansion Joints + Heavy Flared Concrete End Abutments & Glowing Corner Pylons!
        for (int endIdx = 0; endIdx < 2; ++endIdx) {
            Vector2 ep = (endIdx == 0) ? pStart : pEnd;
            float endSign = (endIdx == 0) ? -1.0f : 1.0f;
            auto& chE = getChunk(ep.x, ep.y);

            // Dark steel expansion joint strip flush across carriageway
            Vector2 ejL{ep.x - nDir.x * halfW, ep.y - nDir.y * halfW};
            Vector2 ejR{ep.x + nDir.x * halfW, ep.y + nDir.y * halfW};
            AddOrientedSlab(chE.bridgeBuilder, ejL, ejR, 0.24f, deckYOff - 0.02f, deckYOff + 0.03f,
                            jointSteel, jointSteel, false, heightFnRoad);

            // Heavy concrete bank abutment wall anchoring deck down below riverbed
            Vector2 abL{ep.x - nDir.x * (halfW + walkW + 0.3f), ep.y - nDir.y * (halfW + walkW + 0.3f)};
            Vector2 abR{ep.x + nDir.x * (halfW + walkW + 0.3f), ep.y + nDir.y * (halfW + walkW + 0.3f)};
            float abTop = GetTerrainHeight(ep.x, ep.y) + deckYOff - 0.22f;
            float abBot = GetBaseTerrainHeight(ep.x, ep.y) - 1.85f;
            if (abTop > abBot + 0.3f) {
                AddOrientedSlab(chE.bridgeBuilder, abL, abR, 0.95f,
                                abBot - GetTerrainHeight(ep.x, ep.y), abTop - GetTerrainHeight(ep.x, ep.y),
                                abutmentCol, pierCapCol, true, heightFnRoad);
            }

            // Sculpted Art-Deco / Modern Kathmandu Bridge Corner Pylons with warm glowing gold finials!
            for (int si = 0; si < 2; ++si) {
                if (!sideOpen[si]) continue;
                float side = (si == 0) ? -1.0f : 1.0f;
                float pOff = side * (halfW + walkW - 0.12f);
                Vector2 pyPos{ep.x + nDir.x * pOff + uDir.x * (endSign * 0.4f),
                              ep.y + nDir.y * pOff + uDir.y * (endSign * 0.4f)};
                float pyGy = GetTerrainHeight(pyPos.x, pyPos.y) + deckYOff;
                float pylonH = isMainRoad ? 2.55f : 1.75f;
                // Stepped concrete pedestal + shaft + blue collar + warm glowing beacon lantern
                chE.bridgeBuilder.AddBox({pyPos.x, pyGy + pylonH * 0.5f, pyPos.y}, {0.68f, pylonH, 0.68f}, concParapet);
                chE.bridgeBuilder.AddBox({pyPos.x, pyGy + pylonH + 0.10f, pyPos.y}, {0.80f, 0.18f, 0.80f}, railBlue);
                chE.bridgeBuilder.AddBox({pyPos.x, pyGy + pylonH + 0.38f, pyPos.y}, {0.38f, 0.40f, 0.38f}, lampGlow);
                chE.bridgeBuilder.AddBox({pyPos.x, pyGy + pylonH + 0.62f, pyPos.y}, {0.50f, 0.10f, 0.50f}, steelDark);

                // Flared concrete wing wall extending along the approach ramp
                Vector2 wEnd{pyPos.x + uDir.x * (endSign * 4.5f) + nDir.x * (side * 0.55f),
                             pyPos.y + uDir.y * (endSign * 4.5f) + nDir.y * (side * 0.55f)};
                AddOrientedSlab(chE.bridgeBuilder, pyPos, wEnd, 0.24f,
                                -1.4f, 0.72f, abutmentCol, concParapet, true, heightFnRoad);
            }
        }

        // 4. Sculpted Pointed-Cutwater Concrete River Piers & Cantilevered Hammerhead Pier Caps!
        int pierBents = std::max(1, static_cast<int>(std::round(spanLen / 16.0f)));
        for (int pk = 1; pk <= pierBents; ++pk) {
            float ptFrac = static_cast<float>(pk) / static_cast<float>(pierBents + 1);
            Vector2 pc{pStart.x + (pEnd.x - pStart.x) * ptFrac, pStart.y + (pEnd.y - pStart.y) * ptFrac};
            auto& chPier = getChunk(pc.x, pc.y);
            float deckUnderY = GetTerrainHeight(pc.x, pc.y) + deckYOff - 0.82f;
            float bedY = GetBaseTerrainHeight(pc.x, pc.y) - 2.10f;

            // Cantilevered Hammerhead Concrete Pier Cap cross-beam supporting the deck girders
            Vector2 capL{pc.x - nDir.x * (halfW + walkW * 0.55f), pc.y - nDir.y * (halfW + walkW * 0.55f)};
            Vector2 capR{pc.x + nDir.x * (halfW + walkW * 0.55f), pc.y + nDir.y * (halfW + walkW * 0.55f)};
            AddOrientedSlab(chPier.bridgeBuilder, capL, capR, 0.68f,
                            deckYOff - 1.52f, deckYOff - 0.76f, pierCapCol, concDeck, true, heightFnRoad);

            // Twin hydrodynamic pointed-cutwater concrete piers plunging deep into the river!
            for (float side : {-1.0f, 1.0f}) {
                Vector2 pp{pc.x + nDir.x * (side * halfW * 0.66f), pc.y + nDir.y * (side * halfW * 0.66f)};
                AddCutwaterPier(chPier.bridgeBuilder, pp, uDir, bedY, deckUnderY - 0.52f, 0.62f, 1.65f, pierConc);
            }
        }

        // 5. Iconic Twin Parabolic Tied-Arch Steel Superstructure on Major Main-Road River Bridges!
        if (isMainRoad && spanLen >= 20.0f) {
            ++majorArchBridges;
            float archSpan = std::min(spanLen, 64.0f);
            float archRise = std::clamp(archSpan * 0.19f, 5.2f, 8.6f);
            float trimStart = (spanLen - archSpan) * 0.5f;
            Vector2 aStart{pStart.x + uDir.x * trimStart, pStart.y + uDir.y * trimStart};
            Vector2 aEnd{aStart.x + uDir.x * archSpan, aStart.y + uDir.y * archSpan};
            constexpr int kArchSegs = 16;

            for (int si = 0; si < 2; ++si) {
                if (!sideOpen[si]) continue;
                float side = (si == 0) ? -1.0f : 1.0f;
                float aOff = side * (halfW + walkW - 0.14f);

                Vector3 prevRib{};
                for (int k = 0; k <= kArchSegs; ++k) {
                    float t = static_cast<float>(k) / static_cast<float>(kArchSegs);
                    float uPar = t * 2.0f - 1.0f; // -1 .. +1
                    Vector2 bp{aStart.x + (aEnd.x - aStart.x) * t + nDir.x * aOff,
                               aStart.y + (aEnd.y - aStart.y) * t + nDir.y * aOff};
                    float baseDeckY = GetTerrainHeight(bp.x, bp.y) + deckYOff + 0.45f;
                    float ribY = baseDeckY + archRise * (1.0f - uPar * uPar);
                    Vector3 curRib{bp.x, ribY, bp.y};

                    if (k > 0) {
                        // Crisp white steel parabolic arch box-rib + Nepal sky-blue top flange!
                        AddBeam3D(chSpan.bridgeBuilder, prevRib, curRib, 0.26f, 0.30f, archWhite);
                        AddBeam3D(chSpan.bridgeBuilder,
                                  {prevRib.x, prevRib.y + 0.26f, prevRib.z},
                                  {curRib.x, curRib.y + 0.26f, curRib.z}, 0.18f, 0.12f, railBlue);
                    }
                    // Vertical stainless-steel tension hanger rods from arch down to deck tie-girder
                    if (k > 0 && k < kArchSegs) {
                        AddBeam3D(chSpan.bridgeBuilder, {bp.x, baseDeckY, bp.y},
                                  {bp.x, ribY - 0.18f, bp.y}, 0.055f, 0.055f, cableSteel);
                    }
                    prevRib = curRib;
                }
            }

            // High-clearance overhead portal wind-bracing struts linking both arches (clearance > 5.8m for buses & tankers!)
            if (sideOpen[0] && sideOpen[1]) {
                float aOff = halfW + walkW - 0.14f;
                for (int k = 4; k <= kArchSegs - 4; k += 2) {
                    float t = static_cast<float>(k) / static_cast<float>(kArchSegs);
                    float uPar = t * 2.0f - 1.0f;
                    float riseH = archRise * (1.0f - uPar * uPar);
                    if (riseH < 5.6f) continue;
                    Vector2 cPos{aStart.x + (aEnd.x - aStart.x) * t, aStart.y + (aEnd.y - aStart.y) * t};
                    Vector2 pL{cPos.x - nDir.x * aOff, cPos.y - nDir.y * aOff};
                    Vector2 pR{cPos.x + nDir.x * aOff, cPos.y + nDir.y * aOff};
                    float yL = GetTerrainHeight(pL.x, pL.y) + deckYOff + 0.45f + riseH;
                    float yR = GetTerrainHeight(pR.x, pR.y) + deckYOff + 0.45f + riseH;
                    AddBeam3D(chSpan.bridgeBuilder, {pL.x, yL, pL.y}, {pR.x, yR, pR.y}, 0.18f, 0.18f, railBlue);
                }
            }
        }

        // 6. Sculpted Bridge Lamp Posts (with glowing warm-gold emissive luminaires!) along outer walkways
        int lampSteps = std::max(1, static_cast<int>(std::floor(spanLen / 18.0f)));
        for (int lk = 1; lk <= lampSteps; ++lk) {
            float tf = static_cast<float>(lk) / static_cast<float>(lampSteps + 1);
            Vector2 lp{pStart.x + (pEnd.x - pStart.x) * tf, pStart.y + (pEnd.y - pStart.y) * tf};
            auto& chL = getChunk(lp.x, lp.y);
            for (int si = 0; si < 2; ++si) {
                if (!sideOpen[si]) continue;
                // Alternate sides on narrower secondary bridges, both sides on wide main bridges!
                if (!isMainRoad && ((lk + si) % 2 == 1)) continue;
                float side = (si == 0) ? -1.0f : 1.0f;
                float lOff = side * (halfW + walkW - 0.14f);
                Vector2 baseP{lp.x + nDir.x * lOff, lp.y + nDir.y * lOff};
                float gy = GetTerrainHeight(baseP.x, baseP.y) + deckYOff + 0.45f;
                float poleH = 5.4f;
                // Sleek tapered pole + inward overhanging cobra-head arm + glowing warm LED head!
                AddBeam3D(chL.bridgeBuilder, {baseP.x, gy, baseP.y}, {baseP.x, gy + poleH, baseP.y}, 0.08f, 0.08f, steelDark);
                Vector2 armEnd{baseP.x - nDir.x * (side * 1.45f), baseP.y - nDir.y * (side * 1.45f)};
                AddBeam3D(chL.bridgeBuilder, {baseP.x, gy + poleH - 0.12f, baseP.y},
                          {armEnd.x, gy + poleH + 0.25f, armEnd.y}, 0.06f, 0.055f, steelDark);
                chL.bridgeBuilder.AddBox({armEnd.x, gy + poleH + 0.16f, armEnd.y}, {0.42f, 0.14f, 0.42f}, lampGlow);
                chL.bridgeBuilder.AddBox({armEnd.x, gy + poleH + 0.28f, armEnd.y}, {0.52f, 0.08f, 0.52f}, railBlue);
            }
        }
    };

    std::vector<Vector2> placedBillboards;
    int billboardCount = 0;

    for (size_t ri = 0; ri < roads_.size(); ++ri) {
        const auto& r = roads_[ri];
        Color roadCol{128, 130, 136, 255};
        float yOff = 0.16f;
        bool dashedCenter = false;
        bool hasCurbs = false;
        bool stripedKathmanduCurb = false;
        // Deterministic per-road Y micro-stagger eliminates coplanar Z-fighting at all junctions & overlaps!
        if (r.kind == "main") {
            roadCol = Color{118, 120, 126, 255};
            yOff = 0.220f + static_cast<float>(ri % 11) * 0.0026f; // 0.220 .. 0.246 (< 0.254 junction aprons)
            dashedCenter = true;
            hasCurbs = true;
            stripedKathmanduCurb = true;
        } else if (r.kind == "secondary") {
            roadCol = Color{126, 128, 134, 255};
            yOff = 0.188f + static_cast<float>(ri % 9) * 0.0026f;  // 0.188 .. 0.209 (< 0.220 main)
            dashedCenter = true;
            hasCurbs = true;
        } else if (r.kind == "residential") {
            roadCol = Color{144, 140, 134, 255};
            yOff = 0.156f + static_cast<float>(ri % 7) * 0.0024f;  // 0.156 .. 0.170 (< 0.188 secondary)
        } else if (r.kind == "galli") {
            roadCol = Color{172, 134, 112, 255};
            yOff = 0.130f;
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

            // Finer subdivision (~6m) whenever this segment touches a bridge ramp so bridge arches curve silky-smooth!
            bool nearBridgeLift = (GetBridgeLift(a.x, a.y) > 0.01f || GetBridgeLift(b.x, b.y) > 0.01f ||
                                   GetBridgeLift((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f) > 0.01f);
            float subStep = nearBridgeLift ? 5.5f : 14.0f;
            int subSegs = std::max(1, static_cast<int>(std::ceil(totalLen / subStep)));
            int bridgeRunStart = -1;

            for (int s = 0; s < subSegs; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(subSegs);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(subSegs);
                Vector2 p0{aExt.x + (bExt.x - aExt.x) * t0, aExt.y + (bExt.y - aExt.y) * t0};
                Vector2 p1{aExt.x + (bExt.x - aExt.x) * t1, aExt.y + (bExt.y - aExt.y) * t1};
                Vector2 pm{(p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f};
                auto& ch = getChunk(pm.x, pm.y);

                // Detect river crossing for full elevated 3D architectural river bridge (main, secondary & residential)!
                bool isRiverBridge = false;
                if ((hasCurbs || r.kind == "residential") &&
                    (!hasBijuli || std::hypot(pm.x - bijuliPos.x, pm.y - bijuliPos.y) > 52.0f)) {
                    isRiverBridge = pointOverRiver(pm) || pointOverRiver(p0) || pointOverRiver(p1);
                }
                if (isRiverBridge) {
                    ++riverBridgeSegs;
                    if (bridgeRunStart < 0) bridgeRunStart = s;
                } else if (bridgeRunStart >= 0) {
                    float rt0 = static_cast<float>(bridgeRunStart) / static_cast<float>(subSegs);
                    float rt1 = static_cast<float>(s) / static_cast<float>(subSegs);
                    Vector2 bpA{aExt.x + (bExt.x - aExt.x) * rt0, aExt.y + (bExt.y - aExt.y) * rt0};
                    Vector2 bpB{aExt.x + (bExt.x - aExt.x) * rt1, aExt.y + (bExt.y - aExt.y) * rt1};
                    emitArchitecturalBridgeSpan(ri, r.kind == "main", halfW, yOff, bpA, bpB, {ux, uz}, {nx, nz});
                    bridgeRunStart = -1;
                }

                float segYOff = isRiverBridge ? (yOff + 0.06f) : yOff;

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

                // True 3D Raised Kathmandu Interlocking-Paver Footpaths + Vertical Black/Yellow Curbs!
                bool emitFootpath = (r.kind == "main" || r.kind == "secondary" || r.kind == "residential") &&
                                    !isRiverBridge && len > 2.5f &&
                                    (tiaCompound_.empty() || !PointInPolygon(pm, tiaCompound_));
                if (emitFootpath) {
                    float curbW = (r.kind == "main") ? 2.35f : ((r.kind == "secondary") ? 1.75f : 1.15f);
                    float stepH = (r.kind == "main") ? 0.19f : ((r.kind == "secondary") ? 0.16f : 0.13f);
                    float topYOff = yOff + stepH;
                    float botYOff = yOff - 0.04f;
                    float segLen = std::hypot(p1.x - p0.x, p1.y - p0.y);
                    float sv0 = t0 * totalLen * 0.42f;
                    float sv1 = t1 * totalLen * 0.42f;
                    Color paverTint{244, 240, 234, 255};
                    Color concCurbCol{168, 164, 158, 255};
                    Color skirtCol{122, 118, 112, 255};

                    for (float side : {-1.0f, 1.0f}) {
                        Vector2 probeMid{pm.x + nx * side * (halfW + curbW * 0.55f),
                                         pm.y + nz * side * (halfW + curbW * 0.55f)};
                        Vector2 probeInner{pm.x + nx * side * (halfW + 0.35f),
                                           pm.y + nz * side * (halfW + 0.35f)};
                        Vector2 probeP0{p0.x + nx * side * (halfW + 0.65f),
                                        p0.y + nz * side * (halfW + 0.65f)};
                        Vector2 probeP1{p1.x + nx * side * (halfW + 0.65f),
                                        p1.y + nz * side * (halfW + 0.65f)};
                        if (isSidewalkBlockedByMainRoad(ri, probeMid) ||
                            isSidewalkBlockedByMainRoad(ri, probeInner) ||
                            isSidewalkBlockedByMainRoad(ri, probeP0) ||
                            isSidewalkBlockedByMainRoad(ri, probeP1)) {
                            continue;
                        }
                        // Skip emitting linear footpaths inside Maitighar Mandala roundabout island
                        if (HasLandmark("maitighar")) {
                            Vector2 mg = GetLandmarkPos("maitighar");
                            if (std::hypot(probeMid.x - mg.x, probeMid.y - mg.y) < 36.5f) continue;
                        }

                        float inOff = side * halfW;
                        float outOff = side * (halfW + curbW);
                        float sx0 = p0.x + nx * inOff,  sz0 = p0.y + nz * inOff;
                        float sx1 = p0.x + nx * outOff, sz1 = p0.y + nz * outOff;
                        float sx2 = p1.x + nx * outOff, sz2 = p1.y + nz * outOff;
                        float sx3 = p1.x + nx * inOff,  sz3 = p1.y + nz * inOff;

                        float h0 = GetTerrainHeight(sx0, sz0);
                        float h1 = GetTerrainHeight(sx1, sz1);
                        float h2 = GetTerrainHeight(sx2, sz2);
                        float h3 = GetTerrainHeight(sx3, sz3);

                        Vector3 s0{sx0, h0 + topYOff, sz0};
                        Vector3 s1{sx1, h1 + topYOff, sz1};
                        Vector3 s2{sx2, h2 + topYOff, sz2};
                        Vector3 s3{sx3, h3 + topYOff, sz3};

                        // 1. Top interlocking brick & tactile-strip footpath deck (u=0 at curb edge, u=1 at outer wall!)
                        if (side > 0.0f) {
                            ch.sidewalkBuilder.AddQuadUV(s0, s1, s2, s3,
                                                         {0.0f, sv0}, {1.0f, sv0}, {1.0f, sv1}, {0.0f, sv1},
                                                         rn, paverTint);
                        } else {
                            ch.sidewalkBuilder.AddQuadUV(s1, s0, s3, s2,
                                                         {1.0f, sv0}, {0.0f, sv0}, {0.0f, sv1}, {1.0f, sv1},
                                                         rn, paverTint);
                        }

                        // 2. Road-facing 3D vertical curb riser (+ painted Kathmandu yellow/black stripes on main roads!)
                        Vector3 curbNorm{-side * nx, 0.0f, -side * nz};
                        Vector2 solidUV{0.05f, 0.5f}; // Smooth concrete coping band in sidewalkTex
                        int curbBlocks = stripedKathmanduCurb ? std::max(1, static_cast<int>(std::round(segLen / 2.6f))) : 1;
                        for (int cb = 0; cb < curbBlocks; ++cb) {
                            float ft0 = static_cast<float>(cb) / static_cast<float>(curbBlocks);
                            float ft1 = static_cast<float>(cb + 1) / static_cast<float>(curbBlocks);
                            float bx0 = sx0 + (sx3 - sx0) * ft0, bz0 = sz0 + (sz3 - sz0) * ft0;
                            float bx1 = sx0 + (sx3 - sx0) * ft1, bz1 = sz0 + (sz3 - sz0) * ft1;
                            float bh0 = h0 + (h3 - h0) * ft0;
                            float bh1 = h0 + (h3 - h0) * ft1;

                            Color cCol = concCurbCol;
                            if (stripedKathmanduCurb) {
                                bool yellow = ((cb + s + static_cast<int>(i)) % 2 == 0);
                                cCol = yellow ? Color{242, 198, 46, 255} : Color{36, 38, 44, 255};
                            }

                            Vector3 vt0{bx0, bh0 + topYOff, bz0};
                            Vector3 vt1{bx1, bh1 + topYOff, bz1};
                            Vector3 vb1{bx1, bh1 + botYOff, bz1};
                            Vector3 vb0{bx0, bh0 + botYOff, bz0};
                            if (side > 0.0f) {
                                ch.sidewalkBuilder.AddQuadUV(vt0, vt1, vb1, vb0,
                                                             solidUV, solidUV, solidUV, solidUV, curbNorm, cCol);
                            } else {
                                ch.sidewalkBuilder.AddQuadUV(vt1, vt0, vb0, vb1,
                                                             solidUV, solidUV, solidUV, solidUV, curbNorm, cCol);
                            }

                            // Crisp 22cm painted top curb coping band on main Kathmandu roads
                            if (stripedKathmanduCurb) {
                                float cW = side * 0.22f;
                                Vector3 ct0{bx0, bh0 + topYOff + 0.008f, bz0};
                                Vector3 ct1{bx0 + nx * cW, bh0 + topYOff + 0.008f, bz0 + nz * cW};
                                Vector3 ct2{bx1 + nx * cW, bh1 + topYOff + 0.008f, bz1 + nz * cW};
                                Vector3 ct3{bx1, bh1 + topYOff + 0.008f, bz1};
                                if (side > 0.0f) {
                                    ch.sidewalkBuilder.AddQuadUV(ct0, ct1, ct2, ct3,
                                                                 solidUV, solidUV, solidUV, solidUV, rn, cCol);
                                } else {
                                    ch.sidewalkBuilder.AddQuadUV(ct1, ct0, ct3, ct2,
                                                                 solidUV, solidUV, solidUV, solidUV, rn, cCol);
                                }
                            }
                        }

                        // 3. Outer vertical skirt anchoring footpath cleanly into sloped Kathmandu terrain
                        Vector3 outerNorm{side * nx, 0.0f, side * nz};
                        Vector3 o1{sx1, GetBaseTerrainHeight(sx1, sz1) - 0.14f, sz1};
                        Vector3 o2{sx2, GetBaseTerrainHeight(sx2, sz2) - 0.14f, sz2};
                        if (side > 0.0f) {
                            ch.sidewalkBuilder.AddQuadUV(s2, s1, o1, o2,
                                                         solidUV, solidUV, solidUV, solidUV, outerNorm, skirtCol);
                        } else {
                            ch.sidewalkBuilder.AddQuadUV(s1, s2, o2, o1,
                                                         solidUV, solidUV, solidUV, solidUV, outerNorm, skirtCol);
                        }
                    }
                }
            }
            if (bridgeRunStart >= 0) {
                float rt0 = static_cast<float>(bridgeRunStart) / static_cast<float>(subSegs);
                Vector2 bpA{aExt.x + (bExt.x - aExt.x) * rt0, aExt.y + (bExt.y - aExt.y) * rt0};
                emitArchitecturalBridgeSpan(ri, r.kind == "main", halfW, yOff, bpA, bExt, {ux, uz}, {nx, nz});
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

    // 2A-BUS. Crisp Kathmandu Yellow "BUS BAY" Lane Box Markings directly in front of every bus stand!
    {
        const Color bayYellow{244, 198, 42, 255};
        const float bayYOff = 0.272f; // Strictly above main road asphalt (0.220..0.246)
        auto emitBayStrip = [&](TriBuilder& tb, Vector2 a, Vector2 b, float halfW) {
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 0.05f) return;
            float nx = -dz / len, nz = dx / len;
            Vector2 p0{a.x - nx * halfW, a.y - nz * halfW};
            Vector2 p1{a.x + nx * halfW, a.y + nz * halfW};
            Vector2 p2{b.x + nx * halfW, b.y + nz * halfW};
            Vector2 p3{b.x - nx * halfW, b.y - nz * halfW};
            Vector3 v0{p0.x, GetTerrainHeight(p0.x, p0.y) + bayYOff, p0.y};
            Vector3 v1{p1.x, GetTerrainHeight(p1.x, p1.y) + bayYOff, p1.y};
            Vector3 v2{p2.x, GetTerrainHeight(p2.x, p2.y) + bayYOff, p2.y};
            Vector3 v3{p3.x, GetTerrainHeight(p3.x, p3.y) + bayYOff, p3.y};
            AddQuadFacing(tb, v0, v1, v2, v3, {0.0f, 1.0f, 0.0f}, bayYellow);
        };
        for (const auto& bs : busStands_) {
            // Bus bay center sits ~2.85m in front of shelter center (neatly on outer lane beside the curb)
            Vector2 bayCenter{
                bs.pos.x + bs.roadFacing.x * 2.85f,
                bs.pos.y + bs.roadFacing.y * 2.85f
            };
            if (!IsPointOnRoadAsphalt(bayCenter, 0.0f)) continue;
            auto& chB = getChunk(bayCenter.x, bayCenter.y);
            const float halfL = 5.2f;
            const float halfD = 1.05f;
            Vector2 u = bs.roadDir;
            Vector2 f = bs.roadFacing;
            Vector2 cFL{bayCenter.x - u.x * halfL + f.x * halfD, bayCenter.y - u.y * halfL + f.y * halfD};
            Vector2 cFR{bayCenter.x + u.x * halfL + f.x * halfD, bayCenter.y + u.y * halfL + f.y * halfD};
            Vector2 cBL{bayCenter.x - u.x * halfL - f.x * halfD, bayCenter.y - u.y * halfL - f.y * halfD};
            Vector2 cBR{bayCenter.x + u.x * halfL - f.x * halfD, bayCenter.y + u.y * halfL - f.y * halfD};
            // Outer lane boundary + end bars
            emitBayStrip(chB.roadBuilder, cFL, cFR, 0.14f);
            emitBayStrip(chB.roadBuilder, cBL, cFL, 0.14f);
            emitBayStrip(chB.roadBuilder, cBR, cFR, 0.14f);
            // Crisp diagonal hazard zig-zag stripes inside bay
            for (int k = -2; k <= 2; ++k) {
                float off = static_cast<float>(k) * 1.85f;
                Vector2 dA{bayCenter.x + u.x * (off - 0.55f) - f.x * (halfD - 0.18f),
                           bayCenter.y + u.y * (off - 0.55f) - f.y * (halfD - 0.18f)};
                Vector2 dB{bayCenter.x + u.x * (off + 0.55f) + f.x * (halfD - 0.18f),
                           bayCenter.y + u.y * (off + 0.55f) + f.y * (halfD - 0.18f)};
                emitBayStrip(chB.roadBuilder, dA, dB, 0.11f);
            }
        }
    }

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
                                  {c0.x, GetTerrainHeight(c0.x, c0.y) + 0.282f, c0.y},
                                  {c1.x, GetTerrainHeight(c1.x, c1.y) + 0.282f, c1.y},
                                  {c2.x, GetTerrainHeight(c2.x, c2.y) + 0.282f, c2.y},
                                  {c3.x, GetTerrainHeight(c3.x, c3.y) + 0.282f, c3.y},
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

    // 2E. Tribhuvan International Airport (TIA) Full Walled Compound, Runway 02/20, Parallel Taxiway,
    //     International + Domestic + Cargo + Hangar Aprons, Helipad, NOC Fuel Depot, Watchtowers & Ground Equipment!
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
        const Color apronDark{138, 136, 130, 255};
        const Color grassAirfield{74, 118, 62, 255};
        const Color grassLight{82, 128, 68, 255};

        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };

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

        // 1. Mown TIA Airfield Compound Grounds (distinct maintained airport plateau contrasting with Kathmandu brick city!)
        if (tiaCompound_.size() >= 4) {
            float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
            for (const auto& pt : tiaCompound_) {
                minX = std::min(minX, pt.x);
                maxX = std::max(maxX, pt.x);
                minZ = std::min(minZ, pt.y);
                maxZ = std::max(maxZ, pt.y);
            }
            const float cell = 24.0f;
            int rIdx = 0;
            for (float z = minZ; z < maxZ; z += cell, ++rIdx) {
                for (float x = minX; x < maxX; x += cell) {
                    Vector2 mc{x + cell * 0.5f, z + cell * 0.5f};
                    if (!PointInPolygon(mc, tiaCompound_)) continue;
                    auto& chG = getChunk(mc.x, mc.y);
                    Color gCol = ((rIdx + static_cast<int>(x / cell)) % 2 == 0) ? grassAirfield : grassLight;
                    AddQuadFacing(chG.roofBuilder,
                                  {x, GetTerrainHeight(x, z) + 0.08f, z},
                                  {x, GetTerrainHeight(x, z + cell) + 0.08f, z + cell},
                                  {x + cell, GetTerrainHeight(x + cell, z + cell) + 0.08f, z + cell},
                                  {x + cell, GetTerrainHeight(x + cell, z) + 0.08f, z},
                                  {0.0f, 1.0f, 0.0f}, gCol);
                }
            }

            // 2. Full TIA Perimeter Security Compound Wall + Aviation Warning Stripe + Pilasters + Upper Security Fencing!
            const Color wallConc{216, 212, 204, 255};
            const Color wallBase{164, 160, 154, 255};
            const Color wallRed{186, 36, 38, 255};
            const Color wallWhite{242, 240, 236, 255};
            const Color fenceSteel{54, 58, 66, 255};

            // Edges 0 .. size-2 form the continuous enclosed boundary; edge [back -> front] is the Golden Namaste Gate!
            for (size_t i = 0; i + 1 < tiaCompound_.size(); ++i) {
                Vector2 a = tiaCompound_[i];
                Vector2 b = tiaCompound_[i + 1];
                float dx = b.x - a.x, dz = b.y - a.y;
                float len = std::hypot(dx, dz);
                if (len < 1.0f) continue;
                float ux = dx / len, uz = dz / len;
                int segs = std::max(1, static_cast<int>(std::ceil(len / 18.0f)));
                for (int s = 0; s < segs; ++s) {
                    float t0 = static_cast<float>(s) / static_cast<float>(segs);
                    float t1 = static_cast<float>(s + 1) / static_cast<float>(segs);
                    Vector2 p0{a.x + dx * t0, a.y + dz * t0};
                    Vector2 p1{a.x + dx * t1, a.y + dz * t1};
                    auto& chW = getChunk((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                    // Lower plinth + solid concrete security compound wall (2.55m tall)
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.34f, -0.35f, 0.45f, wallBase, wallBase, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.28f,  0.45f, 2.30f, wallConc, wallConc, true, heightFn);
                    // Signature airport red/white alternating security coping band
                    Color bandCol = (s % 2 == 0) ? wallRed : wallWhite;
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.32f, 2.30f, 2.55f, bandCol, bandCol, true, heightFn);
                    // Upper security barbed-wire fence horizontal rails (2.55m .. 3.65m)
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.05f, 3.05f, 3.13f, fenceSteel, fenceSteel, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, p0, p1, 0.05f, 3.55f, 3.65f, fenceSteel, fenceSteel, true, heightFn);
                }
                // Concrete buttress pilasters & fence uprights every 18m
                for (float d = 0.0f; d <= len + 0.1f; d += 18.0f) {
                    float cl = std::min(d, len);
                    Vector2 p{a.x + ux * cl, a.y + uz * cl};
                    auto& chP = getChunk(p.x, p.y);
                    float gy = GetTerrainHeight(p.x, p.y);
                    chP.roofBuilder.AddBox({p.x, gy + 1.30f, p.y}, {0.68f, 2.75f, 0.68f}, wallBase);
                    chP.roofBuilder.AddBox({p.x, gy + 3.15f, p.y}, {0.14f, 1.15f, 0.14f}, fenceSteel);
                }
            }

            // 3. Elevated Nepal Army / Airport Security Watchtowers at 8 strategic compound vertices!
            const size_t towerVerts[] = {1, 2, 4, 5, 7, 9, 11, 13};
            for (size_t vi : towerVerts) {
                if (vi >= tiaCompound_.size()) continue;
                Vector2 wp = tiaCompound_[vi];
                auto& chT = getChunk(wp.x, wp.y);
                float gy = GetTerrainHeight(wp.x, wp.y);
                // Concrete guard tower shaft
                chT.roofBuilder.AddBox({wp.x, gy + 3.2f, wp.y}, {2.6f, 6.4f, 2.6f}, wallConc);
                chT.roofBuilder.AddBox({wp.x, gy + 6.5f, wp.y}, {3.6f, 0.45f, 3.6f}, wallBase);
                // Glazed 360-degree sentry cab + crimson security roof
                chT.roofBuilder.AddBox({wp.x, gy + 7.7f, wp.y}, {3.2f, 1.9f, 3.2f}, Color{42, 62, 86, 255});
                chT.roofBuilder.AddBox({wp.x, gy + 8.9f, wp.y}, {4.1f, 0.45f, 4.1f}, wallRed);
                chT.roofBuilder.AddBox({wp.x, gy + 9.35f, wp.y}, {2.6f, 0.42f, 2.6f}, wallRed);
            }
        }

        // 4. Airfield grass safety verges + 2,000m International Runway 02/20 subdivided every 40m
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

        // 5. Full-Length Parallel Taxiway Alpha (lat = -60, s = -1190 .. +710) + 6 Connecting Runway Exit Taxiways!
        for (float s = -1190.0f; s < 710.0f; s += 45.0f) {
            float sNext = std::min(710.0f, s + 45.0f);
            float sm = 0.5f * (s + sNext);
            Vector2 tp = rwyPt(sm, -60.0f);
            auto& chTw = getChunk(tp.x, tp.y);
            emitStripQuad(chTw.roadBuilder, rwyMid, s, sNext, -71.0f, -49.0f, 0.25f, rwyAsphalt);
            emitStripQuad(chTw.roadBuilder, rwyMid, s, sNext, -60.6f, -59.4f, 0.30f, taxiYellow);
        }
        for (float taxS : {-1160.0f, -245.0f, -85.0f, 75.0f, 275.0f, 680.0f}) {
            Vector2 tp = rwyPt(taxS, -40.0f);
            auto& chTx = getChunk(tp.x, tp.y);
            emitStripQuad(chTx.roadBuilder, rwyMid, taxS - 11.0f, taxS + 11.0f, -68.0f, -rwyHalfW, 0.27f, rwyAsphalt);
            emitStripQuad(chTx.roadBuilder, rwyMid, taxS - 0.6f, taxS + 0.6f, -88.0f, -14.0f, 0.31f, taxiYellow);
        }

        // 6. Expanded Continuous Concrete Parking Aprons: Cargo (-225..-120), International (-120..+115),
        //    Domestic (+115..+315) & Maintenance Hangars (+315..+475)!
        for (float s = -225.0f; s < 475.0f; s += 30.0f) {
            float sNext = std::min(475.0f, s + 30.0f);
            float sm = 0.5f * (s + sNext);
            Vector2 apm = rwyPt(sm, -96.0f);
            auto& chAp = getChunk(apm.x, apm.y);
            emitStripQuad(chAp.roofBuilder, rwyMid, s, sNext, -134.0f, -54.0f, 0.25f, apronConc);
            // Yellow apron taxilane & airside equipment safety stripe
            emitStripQuad(chAp.roadBuilder, rwyMid, s, sNext, -74.5f, -73.2f, 0.30f, taxiYellow);
            emitStripQuad(chAp.roadBuilder, rwyMid, s, sNext, -124.0f, -123.2f, 0.30f, Color{226, 52, 44, 255});
        }
        // Painted yellow aircraft stand lead-in T-marks for International & Domestic stands!
        for (float standS : {-148.0f, -74.0f, -16.0f, 38.0f, 88.0f, 138.0f, 164.0f, 190.0f, 216.0f, 244.0f, 272.0f}) {
            Vector2 sp = rwyPt(standS, -96.0f);
            auto& chSt = getChunk(sp.x, sp.y);
            emitStripQuad(chSt.roadBuilder, rwyMid, standS - 0.45f, standS + 0.45f, -112.0f, -74.0f, 0.31f, taxiYellow);
            emitStripQuad(chSt.roadBuilder, rwyMid, standS - 3.6f, standS + 3.6f, -108.5f, -107.6f, 0.31f, taxiYellow);
        }

        // TIA Mountain Rescue & Charter Helipad (s = +296, lat = -162) with painted white pad + yellow 'H'!
        {
            Vector2 hp = rwyPt(296.0f, -162.0f);
            auto& chHp = getChunk(hp.x, hp.y);
            emitStripQuad(chHp.roofBuilder, rwyMid, 282.0f, 310.0f, -176.0f, -148.0f, 0.27f, apronDark);
            emitStripQuad(chHp.roadBuilder, rwyMid, 285.0f, 307.0f, -173.0f, -151.0f, 0.30f, rwyAsphalt);
            // Yellow perimeter frame & giant 'H'
            emitStripQuad(chHp.roadBuilder, rwyMid, 286.0f, 306.0f, -172.0f, -170.8f, 0.33f, taxiYellow);
            emitStripQuad(chHp.roadBuilder, rwyMid, 286.0f, 306.0f, -153.2f, -152.0f, 0.33f, taxiYellow);
            emitStripQuad(chHp.roadBuilder, rwyMid, 291.5f, 300.5f, -166.0f, -164.6f, 0.34f, rwyWhite);
            emitStripQuad(chHp.roadBuilder, rwyMid, 291.5f, 300.5f, -159.4f, -158.0f, 0.34f, rwyWhite);
            emitStripQuad(chHp.roadBuilder, rwyMid, 295.3f, 296.7f, -165.0f, -159.0f, 0.34f, rwyWhite);
        }

        // 7. Expanded Landside Forecourts: International Arrivals Plaza, Domestic Terminal Plaza, Cargo Yard & Boulevard Parking!
        // International Terminal Forecourt (-58..+58)
        for (float s = -58.0f; s < 58.0f; s += 23.2f) {
            Vector2 fm = rwyPt(s + 11.0f, -182.0f);
            auto& chFc = getChunk(fm.x, fm.y);
            emitStripQuad(chFc.roadBuilder, rwyMid, s, s + 23.2f, -206.0f, -160.0f, 0.25f, rwyAsphalt);
            emitStripQuad(chFc.roofBuilder, rwyMid, s, s + 23.2f, -166.0f, -158.0f, 0.31f, apronConc);
            emitStripQuad(chFc.roadBuilder, rwyMid, s + 1.5f, s + 21.5f, -168.4f, -167.5f, 0.29f, taxiYellow);
            emitStripQuad(chFc.roadBuilder, rwyMid, s + 4.0f, s + 19.0f, -181.5f, -180.9f, 0.29f, rwyWhite);
        }
        // Arrivals Pedestrian Crowd-Control Railing & Luggage Trolley Shelters outside International Arrivals!
        {
            const Color railBlue{34, 86, 152, 255};
            const Color trolleyYellow{238, 186, 36, 255};
            for (float s = -42.0f; s <= 42.0f; s += 14.0f) {
                Vector2 p0 = rwyPt(s - 5.5f, -164.8f);
                Vector2 p1 = rwyPt(s + 5.5f, -164.8f);
                auto& chBr = getChunk(p0.x, p0.y);
                AddOrientedSlab(chBr.roofBuilder, p0, p1, 0.08f, 0.95f, 1.08f, railBlue, railBlue, true, heightFn);
                AddOrientedSlab(chBr.roofBuilder, p0, p1, 0.06f, 0.50f, 0.60f, rwyWhite, rwyWhite, true, heightFn);
                float gy = GetTerrainHeight(p0.x, p0.y);
                chBr.roofBuilder.AddBox({p0.x, gy + 0.55f, p0.y}, {0.10f, 1.05f, 0.10f}, railBlue);
                // Luggage trolley bay stacks
                if (std::abs(s) > 10.0f && std::abs(s) < 40.0f) {
                    Vector2 tp = rwyPt(s, -162.2f);
                    float tgy = GetTerrainHeight(tp.x, tp.y);
                    chBr.roofBuilder.AddBox({tp.x, tgy + 0.65f, tp.y}, {1.6f, 0.95f, 0.85f}, trolleyYellow);
                }
            }
        }
        // Domestic Terminal Drop-Off Forecourt (+125..+225)
        for (float s = 125.0f; s < 225.0f; s += 25.0f) {
            Vector2 dm = rwyPt(s + 12.0f, -186.0f);
            auto& chDm = getChunk(dm.x, dm.y);
            emitStripQuad(chDm.roadBuilder, rwyMid, s, s + 25.0f, -216.0f, -166.0f, 0.25f, rwyAsphalt);
            emitStripQuad(chDm.roofBuilder, rwyMid, s, s + 25.0f, -172.0f, -165.0f, 0.31f, apronConc);
            emitStripQuad(chDm.roadBuilder, rwyMid, s + 2.0f, s + 23.0f, -174.5f, -173.6f, 0.29f, taxiYellow);
            emitStripQuad(chDm.roadBuilder, rwyMid, s + 4.0f, s + 20.0f, -190.0f, -189.4f, 0.29f, rwyWhite);
        }
        // Air Cargo & Customs Truck Yard (-218..-132)
        for (float s = -218.0f; s < -132.0f; s += 28.6f) {
            Vector2 cm = rwyPt(s + 14.0f, -188.0f);
            auto& chCg = getChunk(cm.x, cm.y);
            emitStripQuad(chCg.roadBuilder, rwyMid, s, s + 28.6f, -214.0f, -166.0f, 0.25f, rwyAsphalt);
            emitStripQuad(chCg.roofBuilder, rwyMid, s, s + 28.6f, -171.0f, -165.0f, 0.30f, apronDark);
        }
        // Paved Boulevard Visitor Parking Lots & Bus Bays flanking TIA Airport Access Boulevard!
        {
            auto emitAxisPad = [&](float x0, float x1, float z0, float z1, float yAdd, Color col) {
                auto& chP = getChunk(0.5f * (x0 + x1), 0.5f * (z0 + z1));
                AddQuadFacing(chP.roadBuilder,
                              {x0, GetTerrainHeight(x0, z0) + yAdd, z0},
                              {x0, GetTerrainHeight(x0, z1) + yAdd, z1},
                              {x1, GetTerrainHeight(x1, z1) + yAdd, z1},
                              {x1, GetTerrainHeight(x1, z0) + yAdd, z0},
                              {0.0f, 1.0f, 0.0f}, col);
            };
            // North Visitor Parking & Shuttle Lot (between Boulevard and North Parking Plaza)
            emitAxisPad(2062.0f, 2195.0f, -960.0f, -932.0f, 0.22f, rwyAsphalt);
            // South Bus Bay & Taxi Holding Lot (between Boulevard and CAAN Plaza)
            emitAxisPad(2062.0f, 2195.0f, -914.0f, -886.0f, 0.22f, rwyAsphalt);
            // Crisp white painted parking bay stripes
            for (float px = 2070.0f; px <= 2186.0f; px += 6.0f) {
                emitAxisPad(px, px + 0.25f, -956.0f, -944.0f, 0.27f, rwyWhite);
                emitAxisPad(px, px + 0.25f, -904.0f, -892.0f, 0.27f, rwyWhite);
            }
        }

        // 8. NOC (Nepal Oil Corporation) Aviation Jet-A1 Fuel Depot (4 Cylindrical Storage Tanks + Bund Wall at s=+520, lat=-125)!
        {
            Vector2 fc = rwyPt(520.0f, -125.0f);
            auto& chF = getChunk(fc.x, fc.y);
            emitStripQuad(chF.roofBuilder, rwyMid, 498.0f, 542.0f, -146.0f, -104.0f, 0.26f, apronDark);
            const Color tankWhite{238, 240, 242, 255};
            const Color tankRed{208, 38, 38, 255};
            const Color pipeGrey{126, 132, 140, 255};
            const float tankOffsets[4][2] = {{-10.0f, -9.0f}, {10.0f, -9.0f}, {-10.0f, 9.0f}, {10.0f, 9.0f}};
            for (int ti = 0; ti < 4; ++ti) {
                Vector2 tp = rwyPt(520.0f + tankOffsets[ti][0], -125.0f + tankOffsets[ti][1]);
                float gy = GetTerrainHeight(tp.x, tp.y);
                // Cylindrical octagonal fuel storage tank (11m diameter, 8.2m tall) + red aviation hazard ring
                chF.roofBuilder.AddBox({tp.x, gy + 4.1f, tp.y}, {9.6f, 8.2f, 9.6f}, tankWhite);
                chF.roofBuilder.AddBox({tp.x, gy + 6.8f, tp.y}, {9.9f, 0.95f, 9.9f}, tankRed);
                chF.roofBuilder.AddBox({tp.x, gy + 8.4f, tp.y}, {8.4f, 0.55f, 8.4f}, pipeGrey);
            }
            // Fuel pumphouse shed
            Vector2 ph = rwyPt(520.0f, -142.0f);
            float phGy = GetTerrainHeight(ph.x, ph.y);
            chF.roofBuilder.AddBox({ph.x, phGy + 2.2f, ph.y}, {10.0f, 4.4f, 5.5f}, tankRed);
        }

        // 9. Airside Ground Support Props: Boarding Airstairs, Baggage Tugs/Suitcase Dollies & 8 High-Mast Apron Floodlight Towers!
        {
            const Color stairBlue{34, 86, 158, 255};
            const Color tugYellow{240, 192, 34, 255};
            const Color lugRed{194, 42, 46, 255};
            const Color lugTeal{38, 128, 154, 255};
            const Color mastSteel{182, 188, 196, 255};

            // Mobile boarding airstairs & baggage carts beside the 5 parked International Jetliners
            for (float jetS : {-148.0f, -74.0f, -16.0f, 38.0f, 88.0f}) {
                Vector2 st = rwyPt(jetS + 14.5f, -94.0f);
                auto& chE = getChunk(st.x, st.y);
                float gy = GetTerrainHeight(st.x, st.y);
                chE.roofBuilder.AddBox({st.x, gy + 0.8f, st.y}, {2.4f, 1.2f, 5.2f}, stairBlue);
                chE.roofBuilder.AddBox({st.x, gy + 2.5f, st.y}, {1.6f, 2.6f, 2.8f}, rwyWhite);
                // Baggage tug + loaded luggage dolly
                Vector2 bg = rwyPt(jetS - 13.0f, -104.0f);
                float bgy = GetTerrainHeight(bg.x, bg.y);
                chE.roofBuilder.AddBox({bg.x, bgy + 0.75f, bg.y}, {1.7f, 1.3f, 3.0f}, tugYellow);
                chE.roofBuilder.AddBox({bg.x + 2.6f, bgy + 0.65f, bg.y + 1.2f}, {1.6f, 0.9f, 2.4f}, lugRed);
                chE.roofBuilder.AddBox({bg.x + 2.6f, bgy + 1.35f, bg.y + 1.2f}, {1.2f, 0.55f, 1.5f}, lugTeal);
            }

            // 8 High-Mast Apron Floodlight Towers (22m masts illuminating Cargo, International, Domestic & Hangar ramps!)
            for (float flS : {-200.0f, -110.0f, -20.0f, 70.0f, 155.0f, 235.0f, 315.0f, 410.0f}) {
                Vector2 fl = rwyPt(flS, -130.0f);
                auto& chFl = getChunk(fl.x, fl.y);
                float gy = GetTerrainHeight(fl.x, fl.y);
                chFl.roofBuilder.AddBox({fl.x, gy + 0.7f, fl.y}, {1.2f, 1.4f, 1.2f}, apronDark);
                chFl.roofBuilder.AddBox({fl.x, gy + 11.2f, fl.y}, {0.42f, 21.6f, 0.42f}, mastSteel);
                chFl.roofBuilder.AddBox({fl.x, gy + 22.0f, fl.y}, {3.6f, 1.1f, 0.85f}, Color{48, 54, 64, 255});
            }

            // Ceremonial Nepal Flags lining TIA Boulevard & Terminal Plazas!
            const Color nepalCrimson{220, 20, 60, 255};
            const Color nepalBlue{0, 56, 147, 255};
            const Vector2 tiaFlags[6] = {
                {1978.0f, -917.5f}, {1978.0f, -938.5f},
                {2244.0f, -910.0f}, {2244.0f, -932.0f},
                rwyPt(162.0f, -171.0f), rwyPt(188.0f, -171.0f),
            };
            for (const auto& fp : tiaFlags) {
                auto& chNf = getChunk(fp.x, fp.y);
                float gy = GetTerrainHeight(fp.x, fp.y);
                chNf.roofBuilder.AddBox({fp.x, gy + 4.4f, fp.y}, {0.14f, 8.8f, 0.14f}, rwyWhite);
                chNf.roofBuilder.AddBox({fp.x, gy + 8.9f, fp.y}, {0.26f, 0.26f, 0.26f}, taxiYellow);
                auto addDT = [&](Vector3 a, Vector3 b, Vector3 c, Color col) {
                    chNf.roofBuilder.AddTri(a, b, c, {0, 0, 1}, col);
                    chNf.roofBuilder.AddTri(a, c, b, {0, 0, -1}, col);
                };
                float fy = gy + 6.5f;
                addDT({fp.x + 0.06f, fy + 2.2f, fp.y}, {fp.x + 0.06f, fy + 1.0f, fp.y}, {fp.x + 1.7f, fy + 1.0f, fp.y}, nepalBlue);
                addDT({fp.x + 0.06f, fy + 1.2f, fp.y}, {fp.x + 0.06f, fy, fp.y}, {fp.x + 1.85f, fy, fp.y}, nepalBlue);
                for (float zOff : {-0.015f, 0.015f}) {
                    addDT({fp.x + 0.12f, fy + 2.05f, fp.y + zOff}, {fp.x + 0.12f, fy + 1.1f, fp.y + zOff}, {fp.x + 1.5f, fy + 1.1f, fp.y + zOff}, nepalCrimson);
                    addDT({fp.x + 0.12f, fy + 1.15f, fp.y + zOff}, {fp.x + 0.12f, fy + 0.1f, fp.y + zOff}, {fp.x + 1.62f, fy + 0.1f, fp.y + zOff}, nepalCrimson);
                }
            }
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

    // 2F. Maitighar Mandala Circular Roundabout Ring & Singha Durbar West Gate Chowk Plaza + Ceremonial Forecourt!
    if (loadedFromOSM_ && HasLandmark("maitighar")) {
        const Vector2 mm = GetLandmarkPos("maitighar");
        const Color rbtAsphalt{70, 72, 78, 255};
        const Color rbtCurb{196, 188, 174, 255};
        const Color rbtLine{240, 242, 244, 255};
        auto& chM = getChunk(mm.x, mm.y);
        constexpr int kSegs = 36;
        for (int i = 0; i < kSegs; ++i) {
            float a0 = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(kSegs);
            float a1 = (2.0f * PI * static_cast<float>(i + 1)) / static_cast<float>(kSegs);
            float c0 = std::cos(a0), s0 = std::sin(a0);
            float c1 = std::cos(a1), s1 = std::sin(a1);
            auto emitRingSeg = [&](TriBuilder& tb, float rIn, float rOut, float yAdd, Color col) {
                Vector2 p0{mm.x + c0 * rIn,  mm.y + s0 * rIn};
                Vector2 p1{mm.x + c0 * rOut, mm.y + s0 * rOut};
                Vector2 p2{mm.x + c1 * rOut, mm.y + s1 * rOut};
                Vector2 p3{mm.x + c1 * rIn,  mm.y + s1 * rIn};
                AddQuadFacing(tb,
                              {p0.x, GetTerrainHeight(p0.x, p0.y) + yAdd, p0.y},
                              {p1.x, GetTerrainHeight(p1.x, p1.y) + yAdd, p1.y},
                              {p2.x, GetTerrainHeight(p2.x, p2.y) + yAdd, p2.y},
                              {p3.x, GetTerrainHeight(p3.x, p3.y) + yAdd, p3.y},
                              {0.0f, 1.0f, 0.0f}, col);
            };
            // Smooth continuous 360-degree circular roundabout asphalt around Maitighar Mandala
            emitRingSeg(chM.roadBuilder, 19.0f, 34.5f, 0.23f, rbtAsphalt);
            // Granite/stone inner island curb ring hugging the Mandala plinth
            emitRingSeg(chM.roofBuilder, 17.4f, 19.3f, 0.28f, rbtCurb);
            // Crisp white dashed circular lane markings for two-lane roundabout flow
            if (i % 2 == 0) {
                emitRingSeg(chM.roadBuilder, 26.2f, 26.85f, 0.285f, rbtLine);
            }
        }
    }
    if (loadedFromOSM_ && HasLandmark("singha_durbar")) {
        // Big Signalized Chowk right outside Singha Durbar Main West Gate (Ramshah Path x Prithvi Path)!
        const Vector2 chowk{-1400.2f, -1112.2f};
        const float rux = 0.1988f, ruz = -0.9800f; // Ramshah Path North-Northeast tangent
        const float ex = 0.9800f, ez = 0.1988f;    // East normal pointing straight into Singha Durbar Main West Gate
        const Color chowkAsphalt{68, 70, 76, 255};
        const Color gateStone{184, 178, 166, 255};
        const Color lineWhite{242, 244, 246, 255};
        const Color curbYellow{236, 188, 38, 255};

        auto emitChowkQuad = [&](TriBuilder& tb, float s0, float s1, float e0, float e1, float yAdd, Color col) {
            Vector2 p0{chowk.x + rux * s0 + ex * e0, chowk.y + ruz * s0 + ez * e0};
            Vector2 p1{chowk.x + rux * s0 + ex * e1, chowk.y + ruz * s0 + ez * e1};
            Vector2 p2{chowk.x + rux * s1 + ex * e1, chowk.y + ruz * s1 + ez * e1};
            Vector2 p3{chowk.x + rux * s1 + ex * e0, chowk.y + ruz * s1 + ez * e0};
            AddQuadFacing(tb,
                          {p0.x, GetTerrainHeight(p0.x, p0.y) + yAdd, p0.y},
                          {p1.x, GetTerrainHeight(p1.x, p1.y) + yAdd, p1.y},
                          {p2.x, GetTerrainHeight(p2.x, p2.y) + yAdd, p2.y},
                          {p3.x, GetTerrainHeight(p3.x, p3.y) + yAdd, p3.y},
                          {0.0f, 1.0f, 0.0f}, col);
        };

        auto& chSD = getChunk(chowk.x, chowk.y);
        // Wide open asphalt chowk junction box connecting Ramshah Path N-S, Prithvi Path W & Singha Durbar Main Gate E
        emitChowkQuad(chSD.roadBuilder, -19.0f, 19.0f, -17.0f, 17.5f, 0.254f, chowkAsphalt);
        // Ceremonial stone forecourt apron connecting the east edge of the chowk right into Singha Durbar Main West Gate
        emitChowkQuad(chSD.roofBuilder, -24.0f, 24.0f, 14.2f, 28.5f, 0.265f, gateStone);
        // Crisp VIP-gate yellow no-parking curb stripe along Singha Durbar West Gate edge
        emitChowkQuad(chSD.roadBuilder, -22.0f, 22.0f, 13.2f, 14.1f, 0.28f, curbYellow);
        // White chowk box-junction corner borders & stop bars
        emitChowkQuad(chSD.roadBuilder, -12.5f, -11.9f, -11.0f, 11.0f, 0.28f, lineWhite);
        emitChowkQuad(chSD.roadBuilder,  11.9f,  12.5f, -11.0f, 11.0f, 0.28f, lineWhite);
        emitChowkQuad(chSD.roadBuilder, -12.0f,  12.0f, -11.5f, -10.9f, 0.28f, lineWhite);
        emitChowkQuad(chSD.roadBuilder, -12.0f,  12.0f,  10.9f,  11.5f, 0.28f, lineWhite);
    }

    // 2F-B. Singha Durbar East Gate (Anamnagar / Tanka Prasad Sadak side), Kathmandu Overhead Steel Directional Gantries,
    //       and Baneshwor -> Liverpool College -> Sankhamul Steep Oralo Rumble Strips & Crash Guardrails!
    if (loadedFromOSM_) {
        // 1. Singha Durbar East Gate ceremonial Rana-palace archway facing East-Southeast onto Tanka Prasad Sadak
        const Vector2 eg{-773.2f, -898.5f};
        const Vector2 egN{0.282f, -0.959f};  // North-Northeast along Tanka Prasad Sadak
        const Vector2 egE{0.959f,  0.282f};  // East-Southeast toward Tanka Prasad Sadak
        const float egY = GetTerrainHeight(eg.x, eg.y);
        auto& chEG = getChunk(eg.x, eg.y);

        auto egPt = [&](float alongN, float outE, float hY) -> Vector3 {
            float wx = eg.x + egN.x * alongN + egE.x * outE;
            float wz = eg.y + egN.y * alongN + egE.y * outE;
            return {wx, egY + hY, wz};
        };
        auto egBeam = [&](float n0, float e0, float y0, float n1, float e1, float y1, float hw, float hh, Color col) {
            AddBeam3D(chEG.bridgeBuilder, egPt(n0, e0, y0), egPt(n1, e1, y1), hw, hh, col);
        };

        const Color ranaWhite{242, 238, 228, 255};
        const Color ranaCream{222, 214, 198, 255};
        const Color ranaTrim{188, 178, 158, 255};
        const Color ranaGold{234, 190, 56, 255};
        const Color ranaCrimson{152, 30, 38, 255};
        const Color sentryBlue{32, 78, 146, 255};
        const Color ironDark{36, 40, 48, 255};
        const Color gateGlow{255, 232, 166, 165};
        const Color gateStone{184, 178, 166, 255};
        const Color curbYellow{236, 188, 38, 255};

        // Stone ceremonial forecourt apron + VIP yellow curb linking East Gate to Tanka Prasad Sadak
        auto emitEgQuad = [&](TriBuilder& tb, float n0, float n1, float e0, float e1, float yAdd, Color col) {
            Vector2 p0{eg.x + egN.x * n0 + egE.x * e0, eg.y + egN.y * n0 + egE.y * e0};
            Vector2 p1{eg.x + egN.x * n0 + egE.x * e1, eg.y + egN.y * n0 + egE.y * e1};
            Vector2 p2{eg.x + egN.x * n1 + egE.x * e1, eg.y + egN.y * n1 + egE.y * e1};
            Vector2 p3{eg.x + egN.x * n1 + egE.x * e0, eg.y + egN.y * n1 + egE.y * e0};
            AddQuadFacing(tb,
                          {p0.x, GetTerrainHeight(p0.x, p0.y) + yAdd, p0.y},
                          {p1.x, GetTerrainHeight(p1.x, p1.y) + yAdd, p1.y},
                          {p2.x, GetTerrainHeight(p2.x, p2.y) + yAdd, p2.y},
                          {p3.x, GetTerrainHeight(p3.x, p3.y) + yAdd, p3.y},
                          {0.0f, 1.0f, 0.0f}, col);
        };
        emitEgQuad(chEG.roofBuilder, -16.5f, 16.5f, -3.5f, 9.0f, 0.24f, gateStone);
        emitEgQuad(chEG.roadBuilder, -15.5f, 15.5f,  8.2f, 9.1f, 0.27f, curbYellow);

        // Twin grand white Rana gate piers flanking an 8.2m opening (n = +-4.8m)
        for (float sgn : {-1.0f, 1.0f}) {
            float np = sgn * 4.85f;
            egBeam(np, 0.0f, -0.6f, np, 0.0f, 5.4f, 1.05f, 1.15f, ranaWhite);
            egBeam(np, 0.0f,  0.0f, np, 0.0f, 1.1f, 1.22f, 1.32f, ranaTrim);   // Molded stone plinth
            egBeam(np, 0.0f,  5.35f, np, 0.0f, 5.75f, 1.24f, 1.34f, ranaTrim); // Classical capital
            // Decorative flanking twin columns & warm globe lantern on inner shoulder
            egBeam(sgn * 6.4f, 0.0f, -0.4f, sgn * 6.4f, 0.0f, 4.4f, 0.62f, 0.68f, ranaCream);
            egBeam(sgn * 6.4f, 0.0f,  4.45f, sgn * 6.4f, 0.0f, 5.0f, 0.28f, 0.28f, gateGlow);
            // Twin white-and-blue Nepal Army/Police sentry kiosks outside the piers
            float ks = sgn * 8.4f;
            egBeam(ks, 2.3f, -0.4f, ks, 2.3f, 2.45f, 0.85f, 0.85f, ranaWhite);
            egBeam(ks, 2.3f,  2.45f, ks, 2.3f, 2.95f, 1.05f, 1.05f, sentryBlue);
            // Flanking Rana compound perimeter walls (white masonry base + iron pickets)
            egBeam(sgn * 7.0f, 0.0f, -0.4f, sgn * 16.5f, 0.0f, -0.4f, 0.35f, 1.45f, ranaCream);
            egBeam(sgn * 7.0f, 0.0f,  1.2f, sgn * 16.5f, 0.0f,  1.2f, 0.42f, 0.16f, ranaTrim);
            egBeam(sgn * 7.0f, 0.0f,  2.45f, sgn * 16.5f, 0.0f, 2.45f, 0.08f, 0.08f, ironDark);
            for (float p = 8.2f; p <= 16.0f; p += 1.6f) {
                egBeam(sgn * p, 0.0f, 1.3f, sgn * p, 0.0f, 2.65f, 0.05f, 0.05f, ironDark);
            }
        }
        // Overhead classical entablature, stepped triangular Rana pediment, crimson emblem & gold finial!
        egBeam(-6.2f, 0.0f, 5.95f, 6.2f, 0.0f, 5.95f, 1.08f, 0.58f, ranaWhite);
        egBeam(-6.5f, 0.0f, 6.58f, 6.5f, 0.0f, 6.58f, 1.24f, 0.16f, ranaTrim);
        egBeam(-4.8f, 0.0f, 6.65f, 0.0f, 0.0f, 8.15f, 0.92f, 0.24f, ranaWhite); // Pediment left slope
        egBeam( 4.8f, 0.0f, 6.65f, 0.0f, 0.0f, 8.15f, 0.92f, 0.24f, ranaWhite); // Pediment right slope
        egBeam(-3.2f, 0.0f, 6.95f, 3.2f, 0.0f, 6.95f, 0.80f, 0.44f, ranaCream); // Tympanum fill
        egBeam(-1.8f, 0.96f, 6.02f, 1.8f, 0.96f, 6.02f, 0.12f, 0.34f, ranaCrimson); // Royal crest plaque
        egBeam( 0.0f, 0.0f,  8.15f, 0.0f, 0.0f,  9.35f, 0.16f, 0.16f, ranaGold);    // Golden finial spire
        // Red-and-white striped VIP drop-arm barrier across the gate opening
        for (int bi = 0; bi < 8; ++bi) {
            float n0 = -3.8f + bi * 0.95f;
            float n1 = n0 + 0.95f;
            Color bCol = (bi % 2 == 0) ? ranaCrimson : ranaWhite;
            egBeam(n0, 1.65f, 1.05f, n1, 1.65f, 1.05f, 0.09f, 0.09f, bCol);
        }

        // 1B. Full-Scale 38.6-Hectare Singha Durbar Secretariat Estate:
        //     Manicured emerald lawns, East-West & North-South Ceremonial Avenues, Central Fountain Plaza,
        //     2.5km whitewashed Rana perimeter walls (joining West Gate, East Gate & new South Gate)!
        if (singhaDurbarCompound_.size() >= 12) {
            const Color sdLawnA{60, 116, 54, 255};
            const Color sdLawnB{70, 128, 62, 255};
            const Color sdAvePave{96, 98, 104, 255};
            const Color sdCurb{226, 220, 206, 255};
            const Color sdWater{36, 134, 152, 255};

            // Tiled checkered royal Secretariat lawns (20m cells for lean GPU budget)
            float sdMinX = 1e9f, sdMaxX = -1e9f, sdMinZ = 1e9f, sdMaxZ = -1e9f;
            for (const auto& pt : singhaDurbarCompound_) {
                sdMinX = std::min(sdMinX, pt.x); sdMaxX = std::max(sdMaxX, pt.x);
                sdMinZ = std::min(sdMinZ, pt.y); sdMaxZ = std::max(sdMaxZ, pt.y);
            }
            const float sdCell = 20.0f;
            for (float gx = sdMinX; gx < sdMaxX; gx += sdCell) {
                for (float gz = sdMinZ; gz < sdMaxZ; gz += sdCell) {
                    Vector2 mc{gx + sdCell * 0.5f, gz + sdCell * 0.5f};
                    if (!PointInPolygon(mc, singhaDurbarCompound_)) continue;
                    auto& chS = getChunk(mc.x, mc.y);
                    int checker = (static_cast<int>(std::floor(gx / sdCell)) + static_cast<int>(std::floor(gz / sdCell))) & 1;
                    Color gCol = checker ? sdLawnA : sdLawnB;
                    float x1 = std::min(gx + sdCell, sdMaxX);
                    float z1 = std::min(gz + sdCell, sdMaxZ);
                    AddQuadFacing(chS.roadBuilder,
                                  {gx, GetTerrainHeight(gx, gz) + 0.13f, gz},
                                  {x1, GetTerrainHeight(x1, gz) + 0.13f, gz},
                                  {x1, GetTerrainHeight(x1, z1) + 0.13f, z1},
                                  {gx, GetTerrainHeight(gx, z1) + 0.13f, z1},
                                  {0.0f, 1.0f, 0.0f}, gCol);
                }
            }

            // Helper: emit a formal curbed Secretariat boulevard ribbon
            auto emitSdBoulevard = [&](Vector2 a, Vector2 b, float halfW) {
                float dx = b.x - a.x, dz = b.y - a.y;
                float len = std::hypot(dx, dz);
                if (len < 2.0f) return;
                float ux = dx / len, uz = dz / len;
                float nx = -uz, nz = ux;
                int segs = std::max(1, static_cast<int>(std::ceil(len / 22.0f)));
                for (int s = 0; s < segs; ++s) {
                    float t0 = static_cast<float>(s) / static_cast<float>(segs);
                    float t1 = static_cast<float>(s + 1) / static_cast<float>(segs);
                    Vector2 p0{a.x + dx * t0, a.y + dz * t0};
                    Vector2 p1{a.x + dx * t1, a.y + dz * t1};
                    auto& chA = getChunk((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                    auto quadStrip = [&](TriBuilder& tb, float l0, float l1, float yAdd, Color col) {
                        Vector2 c0{p0.x + nx * l0, p0.y + nz * l0};
                        Vector2 c1{p0.x + nx * l1, p0.y + nz * l1};
                        Vector2 c2{p1.x + nx * l1, p1.y + nz * l1};
                        Vector2 c3{p1.x + nx * l0, p1.y + nz * l0};
                        AddQuadFacing(tb,
                                      {c0.x, GetTerrainHeight(c0.x, c0.y) + yAdd, c0.y},
                                      {c1.x, GetTerrainHeight(c1.x, c1.y) + yAdd, c1.y},
                                      {c2.x, GetTerrainHeight(c2.x, c2.y) + yAdd, c2.y},
                                      {c3.x, GetTerrainHeight(c3.x, c3.y) + yAdd, c3.y},
                                      {0.0f, 1.0f, 0.0f}, col);
                    };
                    quadStrip(chA.roadBuilder, -halfW, halfW, 0.21f, sdAvePave);
                    quadStrip(chA.roofBuilder, -halfW - 1.1f, -halfW, 0.24f, sdCurb);
                    quadStrip(chA.roofBuilder,  halfW, halfW + 1.1f, 0.24f, sdCurb);
                    // Crisp white center divider dashes
                    if (s % 2 == 0) {
                        quadStrip(chA.roadBuilder, -0.18f, 0.18f, 0.24f, ranaWhite);
                    }
                }
            };
            // Grand East-West Secretariat Avenue (Main Palace Rear Court -> East Gate)
            emitSdBoulevard({-1248.0f, -1080.0f}, {-773.2f, -898.5f}, 7.8f);
            // Grand North-South Secretariat Cross Avenue (North Ministries -> South Gate)
            emitSdBoulevard({-1025.0f, -1265.0f}, {-1160.0f, -682.0f}, 7.0f);

            // Central Secretariat Circular Fountain Plaza at (-1065, -995)
            const Vector2 sdPlaza{-1065.0f, -995.0f};
            auto& chPl = getChunk(sdPlaza.x, sdPlaza.y);
            const float plY = GetTerrainHeight(sdPlaza.x, sdPlaza.y);
            const int plSegs = 16;
            for (int k = 0; k < plSegs; ++k) {
                float a0 = static_cast<float>(k) * (2.0f * PI / plSegs);
                float a1 = static_cast<float>(k + 1) * (2.0f * PI / plSegs);
                float c0 = std::cos(a0), s0 = std::sin(a0);
                float c1 = std::cos(a1), s1 = std::sin(a1);
                // Outer circular stone court (R = 25m)
                chPl.roofBuilder.AddTri(
                    {sdPlaza.x, plY + 0.24f, sdPlaza.y},
                    {sdPlaza.x + c1 * 25.0f, plY + 0.24f, sdPlaza.y + s1 * 25.0f},
                    {sdPlaza.x + c0 * 25.0f, plY + 0.24f, sdPlaza.y + s0 * 25.0f},
                    {0, 1, 0}, gateStone);
                // Turquoise reflecting pool (R = 11.5m)
                chPl.roofBuilder.AddTri(
                    {sdPlaza.x, plY + 0.42f, sdPlaza.y},
                    {sdPlaza.x + c1 * 11.5f, plY + 0.42f, sdPlaza.y + s1 * 11.5f},
                    {sdPlaza.x + c0 * 11.5f, plY + 0.42f, sdPlaza.y + s0 * 11.5f},
                    {0, 1, 0}, sdWater);
                // White marble fountain coping rim
                Vector2 r0{sdPlaza.x + c0 * 12.2f, sdPlaza.y + s0 * 12.2f};
                Vector2 r1{sdPlaza.x + c1 * 12.2f, sdPlaza.y + s1 * 12.2f};
                AddOrientedSlab(chPl.roofBuilder, r0, r1, 0.55f, 0.20f, 0.85f, ranaWhite, ranaTrim, true, heightFn);
            }
            // Tiered central marble-and-gold fountain monument
            chPl.roofBuilder.AddBox({sdPlaza.x, plY + 1.35f, sdPlaza.y}, {4.2f, 2.2f, 4.2f}, ranaWhite);
            chPl.roofBuilder.AddBox({sdPlaza.x, plY + 2.75f, sdPlaza.y}, {2.6f, 0.7f, 2.6f}, ranaTrim);
            chPl.roofBuilder.AddBox({sdPlaza.x, plY + 4.05f, sdPlaza.y}, {1.2f, 2.1f, 1.2f}, ranaWhite);
            chPl.roofBuilder.AddBox({sdPlaza.x, plY + 5.55f, sdPlaza.y}, {0.75f, 0.95f, 0.75f}, ranaGold);

            // Continuous 2.5km Whitewashed Rana Perimeter Compound Wall around all 12 edges
            // (Uses bridgeBuilder so the smooth gleaming white Rana plaster matches West & East Gates seamlessly!)
            auto buildRanaPerimeterWall = [&](Vector2 a, Vector2 b, bool withIronGrille) {
                float dx = b.x - a.x, dz = b.y - a.y;
                float len = std::hypot(dx, dz);
                if (len < 1.0f) return;
                float ux = dx / len, uz = dz / len;
                int segs = std::max(1, static_cast<int>(std::ceil(len / 20.0f)));
                for (int s = 0; s < segs; ++s) {
                    float t0 = static_cast<float>(s) / static_cast<float>(segs);
                    float t1 = static_cast<float>(s + 1) / static_cast<float>(segs);
                    Vector2 q0{a.x + dx * t0, a.y + dz * t0};
                    Vector2 q1{a.x + dx * t1, a.y + dz * t1};
                    auto& chW = getChunk((q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f);
                    if (withIronGrille) {
                        AddOrientedSlab(chW.bridgeBuilder, q0, q1, 0.34f, -0.4f, 1.95f, ranaWhite, ranaTrim, true, heightFn);
                        AddOrientedSlab(chW.bridgeBuilder, q0, q1, 0.42f,  1.95f, 2.16f, ranaTrim, ranaTrim, true, heightFn);
                        AddOrientedSlab(chW.bridgeBuilder, q0, q1, 0.07f,  3.35f, 3.48f, ironDark, ironDark, true, heightFn);
                        AddOrientedSlab(chW.bridgeBuilder, q0, q1, 0.06f,  2.65f, 2.74f, ironDark, ironDark, true, heightFn);
                    } else {
                        AddOrientedSlab(chW.bridgeBuilder, q0, q1, 0.38f, -0.4f, 3.05f, ranaWhite, ranaCream, true, heightFn);
                        AddOrientedSlab(chW.bridgeBuilder, q0, q1, 0.46f,  3.05f, 3.28f, ranaTrim, ranaTrim, true, heightFn);
                    }
                }
                if (withIronGrille) {
                    for (float d = 1.8f; d < len - 0.9f; d += 1.8f) {
                        Vector2 p{a.x + ux * d, a.y + uz * d};
                        auto& chP = getChunk(p.x, p.y);
                        float gy = GetTerrainHeight(p.x, p.y);
                        chP.bridgeBuilder.AddBox({p.x, gy + 2.80f, p.y}, {0.08f, 1.32f, 0.08f}, ironDark);
                    }
                }
                for (float d = 0.0f; d <= len + 0.1f; d += 22.0f) {
                    float dd = std::min(d, len);
                    Vector2 p{a.x + ux * dd, a.y + uz * dd};
                    auto& chP = getChunk(p.x, p.y);
                    float gy = GetTerrainHeight(p.x, p.y);
                    chP.bridgeBuilder.AddBox({p.x, gy + 1.80f, p.y}, {0.96f, 3.80f, 0.96f}, ranaWhite);
                    chP.bridgeBuilder.AddBox({p.x, gy + 3.82f, p.y}, {1.14f, 0.26f, 1.14f}, ranaTrim);
                    chP.bridgeBuilder.AddBox({p.x, gy + 4.14f, p.y}, {0.42f, 0.40f, 0.42f}, ranaGold);
                }
            };

            const Vector2 sdPos = HasLandmark("singha_durbar") ? GetLandmarkPos("singha_durbar") : Vector2{-1346.0f, -1101.2f};
            const float sdYaw = -101.47f * DEG2RAD;
            const float sdC = std::cos(sdYaw), sdS = std::sin(sdYaw);
            auto sdW = [&](float lx, float lz) -> Vector2 {
                float sx = lx * 1.05f, sz = lz * 1.05f;
                return {sdPos.x + sx * sdC + sz * sdS, sdPos.y - sx * sdS + sz * sdC};
            };
            auto insetFromSd = [](Vector2 p, Vector2 toward, float dist) -> Vector2 {
                float dx = toward.x - p.x, dz = toward.y - p.y;
                float len = std::max(0.01f, std::hypot(dx, dz));
                return {p.x + (dx / len) * dist, p.y + (dz / len) * dist};
            };

            const Vector2 wGateS = sdW( 19.5f, 31.2f);
            const Vector2 wGateN = sdW(-19.5f, 31.2f);
            const Vector2 eGateN{eg.x + egN.x * 16.5f, eg.y + egN.y * 16.5f};
            const Vector2 eGateS{eg.x - egN.x * 16.5f, eg.y - egN.y * 16.5f};
            const Vector2 sGateE = insetFromSd(singhaDurbarCompound_[11], singhaDurbarCompound_[10], 8.0f);
            const Vector2 sGateW = insetFromSd(singhaDurbarCompound_[11], singhaDurbarCompound_[0], 8.0f);

            const size_t sn = singhaDurbarCompound_.size();
            for (size_t i = 0; i < sn; ++i) {
                Vector2 a = singhaDurbarCompound_[i];
                Vector2 b = singhaDurbarCompound_[(i + 1) % sn];
                if (i == 0) b = wGateS;
                else if (i == 1) a = wGateN;
                else if (i == 6) b = eGateN;
                else if (i == 7) a = eGateS;
                else if (i == 10) b = sGateE;
                else if (i == 11) a = sGateW;
                bool frontGrille = (i == 0 || i == 1 || i == 10 || i == 11);
                buildRanaPerimeterWall(a, b, frontGrille);
            }

            // Singha Durbar South Gate (Babar Mahal / Hanumansthan ceremonial Rana gate archway at [-1160, -682])
            const Vector2 sg = singhaDurbarCompound_[11];
            auto& chSG = getChunk(sg.x, sg.y);
            // Stone gate driveway apron bridging the South Gate cleanly to Hanumansthan / South Road
            {
                float gdx = sGateE.x - sGateW.x, gdz = sGateE.y - sGateW.y;
                float glen = std::max(0.01f, std::hypot(gdx, gdz));
                Vector2 gu{gdx / glen, gdz / glen};
                Vector2 gn{-gu.y, gu.x}; // Outward south toward South Road
                if (gn.y < 0.0f) { gn.x = -gn.x; gn.y = -gn.y; }
                Vector2 a0{sg.x - gu.x * 10.5f - gn.x * 4.5f, sg.y - gu.y * 10.5f - gn.y * 4.5f};
                Vector2 a1{sg.x + gu.x * 10.5f - gn.x * 4.5f, sg.y + gu.y * 10.5f - gn.y * 4.5f};
                Vector2 a2{sg.x + gu.x * 10.5f + gn.x * 11.5f, sg.y + gu.y * 10.5f + gn.y * 11.5f};
                Vector2 a3{sg.x - gu.x * 10.5f + gn.x * 11.5f, sg.y - gu.y * 10.5f + gn.y * 11.5f};
                AddQuadFacing(chSG.roofBuilder,
                              {a0.x, GetTerrainHeight(a0.x, a0.y) + 0.22f, a0.y},
                              {a1.x, GetTerrainHeight(a1.x, a1.y) + 0.22f, a1.y},
                              {a2.x, GetTerrainHeight(a2.x, a2.y) + 0.22f, a2.y},
                              {a3.x, GetTerrainHeight(a3.x, a3.y) + 0.22f, a3.y},
                              {0, 1, 0}, gateStone);
            }
            for (Vector2 gp : {sGateE, sGateW}) {
                float gy = GetTerrainHeight(gp.x, gp.y);
                chSG.bridgeBuilder.AddBox({gp.x, gy + 2.9f, gp.y}, {1.65f, 6.0f, 1.65f}, ranaWhite);
                chSG.bridgeBuilder.AddBox({gp.x, gy + 6.05f, gp.y}, {1.95f, 0.36f, 1.95f}, ranaTrim);
                chSG.bridgeBuilder.AddBox({gp.x, gy + 6.60f, gp.y}, {0.72f, 0.72f, 0.72f}, ranaGold);
            }
            AddOrientedSlab(chSG.bridgeBuilder, sGateW, sGateE, 0.65f, 5.45f, 6.25f, ranaWhite, ranaTrim, true, heightFn);
            AddOrientedSlab(chSG.bridgeBuilder, sGateW, sGateE, 0.74f, 6.25f, 6.50f, ranaGold, ranaGold, true, heightFn);
            AddOrientedSlab(chSG.bridgeBuilder, sGateW, sGateE, 0.10f, 0.15f, 0.28f, ironDark, ironDark, true, heightFn);
            AddOrientedSlab(chSG.bridgeBuilder, sGateW, sGateE, 0.10f, 2.35f, 2.48f, ironDark, ironDark, true, heightFn);
            AddOrientedSlab(chSG.bridgeBuilder, sGateW, sGateE, 0.12f, 1.15f, 1.28f, ranaCrimson, ranaWhite, true, heightFn);
            for (int bi = 1; bi < 16; ++bi) {
                float t = static_cast<float>(bi) / 16.0f;
                Vector2 bp{sGateW.x + (sGateE.x - sGateW.x) * t, sGateW.y + (sGateE.y - sGateW.y) * t};
                float gy = GetTerrainHeight(bp.x, bp.y);
                chSG.bridgeBuilder.AddBox({bp.x, gy + 1.32f, bp.y}, {0.08f, 2.35f, 0.08f}, ironDark);
            }
        }

        // 2. Kathmandu Department of Roads Green-and-White Overhead Steel Directional Gantries!
        auto emitOverheadGantry = [&](Vector2 center, Vector2 roadFwd, float halfSpan) {
            Vector2 side{-roadFwd.y, roadFwd.x};
            auto& chG = getChunk(center.x, center.y);
            Vector2 pL{center.x - side.x * halfSpan, center.y - side.y * halfSpan};
            Vector2 pR{center.x + side.x * halfSpan, center.y + side.y * halfSpan};
            float yL = GetTerrainHeight(pL.x, pL.y);
            float yR = GetTerrainHeight(pR.x, pR.y);
            float yTop = std::max(yL, yR) + 6.45f; // Generous 6.45m clearance for buses & trucks!

            const Color steelCol{162, 168, 176, 255};
            const Color steelDark{84, 90, 98, 255};
            const Color signGreen{16, 118, 60, 255};
            const Color signWhite{244, 246, 248, 255};
            const Color signYellow{242, 198, 42, 255};

            // Twin vertical tubular steel portal columns with concrete footing plinths outside the road
            AddBeam3D(chG.bridgeBuilder, {pL.x, yL - 0.8f, pL.y}, {pL.x, yL + 0.9f, pL.y}, 0.42f, 0.42f, steelDark);
            AddBeam3D(chG.bridgeBuilder, {pR.x, yR - 0.8f, pR.y}, {pR.x, yR + 0.9f, pR.y}, 0.42f, 0.42f, steelDark);
            AddBeam3D(chG.bridgeBuilder, {pL.x, yL + 0.8f, pL.y}, {pL.x, yTop + 0.9f, pL.y}, 0.24f, 0.24f, steelCol);
            AddBeam3D(chG.bridgeBuilder, {pR.x, yR + 0.8f, pR.y}, {pR.x, yTop + 0.9f, pR.y}, 0.24f, 0.24f, steelCol);
            // Upper & lower steel truss chords spanning the carriageway
            AddBeam3D(chG.bridgeBuilder, {pL.x, yTop, pL.y}, {pR.x, yTop, pR.y}, 0.16f, 0.16f, steelCol);
            AddBeam3D(chG.bridgeBuilder, {pL.x, yTop + 0.85f, pL.y}, {pR.x, yTop + 0.85f, pR.y}, 0.16f, 0.16f, steelCol);

            // Twin highway-green directional boards (left & right lanes) with crisp white border & arrow strips!
            for (float laneOff : {-halfSpan * 0.42f, halfSpan * 0.42f}) {
                Vector2 b0{center.x + side.x * (laneOff - 2.35f), center.y + side.y * (laneOff - 2.35f)};
                Vector2 b1{center.x + side.x * (laneOff + 2.35f), center.y + side.y * (laneOff + 2.35f)};
                AddBeam3D(chG.bridgeBuilder, {b0.x, yTop + 0.45f, b0.y}, {b1.x, yTop + 0.45f, b1.y}, 0.14f, 1.02f, signWhite);
                AddBeam3D(chG.bridgeBuilder, {b0.x, yTop + 0.45f, b0.y}, {b1.x, yTop + 0.45f, b1.y}, 0.16f, 0.90f, signGreen);
                // Simulated Nepali/English directional text stripes & yellow route number strip on both sides
                Vector2 t0{center.x + side.x * (laneOff - 1.85f), center.y + side.y * (laneOff - 1.85f)};
                Vector2 t1{center.x + side.x * (laneOff + 1.85f), center.y + side.y * (laneOff + 1.85f)};
                AddBeam3D(chG.bridgeBuilder, {t0.x, yTop + 0.82f, t0.y}, {t1.x, yTop + 0.82f, t1.y}, 0.18f, 0.11f, signWhite);
                AddBeam3D(chG.bridgeBuilder, {t0.x, yTop + 0.44f, t0.y}, {t1.x, yTop + 0.44f, t1.y}, 0.18f, 0.09f, signWhite);
                AddBeam3D(chG.bridgeBuilder, {t0.x, yTop + 0.06f, t0.y}, {t1.x, yTop + 0.06f, t1.y}, 0.18f, 0.08f, signYellow);
            }
        };
        // Bhakti Thapa Road (Baneshwor -> Anamnagar / Singha Durbar)
        emitOverheadGantry({-22.4f, -223.5f}, {-0.928f, -0.373f}, 6.6f);
        // Tanka Prasad Sadak (Anamnagar Chowk -> Singha Durbar East Gate)
        emitOverheadGantry({-806.6f, -590.1f}, {0.207f, -0.978f}, 6.6f);
        // Sankhamul Marg Top (Baneshwor -> Liverpool College / Sankhamul Steep Oralo!)
        emitOverheadGantry({-34.8f, 54.0f}, {-0.336f, 0.942f}, 6.8f);

        // 3. Baneshwor -> Liverpool College -> Sankhamul Steep Oralo Safety Details:
        //    Yellow transverse rumble strips at top of hill + galvanized W-beam highway crash guardrails along steep curves!
        const Color rumbleYellow{242, 198, 38, 255};
        const Color railSteel{188, 196, 206, 255};
        const Color railPost{96, 102, 110, 255};
        const Color kerbDark{38, 42, 48, 255};

        for (const auto& r : roads_) {
            if (r.name.find("संखामुल मार्ग") == std::string::npos || r.points.size() < 4) continue;
            for (size_t i = 0; i + 1 < r.points.size(); ++i) {
                Vector2 a = r.points[i];
                Vector2 b = r.points[i + 1];
                float midZ = (a.y + b.y) * 0.5f;
                if (midZ < 44.0f || midZ > 455.0f) continue;

                float dx = b.x - a.x, dz = b.y - a.y;
                float segLen = std::hypot(dx, dz);
                if (segLen < 1.0f) continue;
                Vector2 u{dx / segLen, dz / segLen};
                // Normalize side normal so +side always points roughly East (+X)
                Vector2 nE{-u.y, u.x};
                if (nE.x < 0.0f) nE = {-nE.x, -nE.y};

                float halfW = std::max(5.0f, r.width * 0.5f);
                auto& chS = getChunk((a.x + b.x) * 0.5f, midZ);

                // Yellow transverse speed-breaker rumble strips near the top of the steep drop (z = 46..84)
                if (midZ >= 46.0f && midZ <= 84.0f) {
                    int nStrips = std::max(1, static_cast<int>(segLen / 4.2f));
                    for (int s = 0; s < nStrips; ++s) {
                        float t = (static_cast<float>(s) + 0.5f) / static_cast<float>(nStrips);
                        Vector2 c{a.x + dx * t, a.y + dz * t};
                        Vector2 r0{c.x - u.x * 0.24f - nE.x * (halfW - 0.6f), c.y - u.y * 0.24f - nE.y * (halfW - 0.6f)};
                        Vector2 r1{c.x - u.x * 0.24f + nE.x * (halfW - 0.6f), c.y - u.y * 0.24f + nE.y * (halfW - 0.6f)};
                        Vector2 r2{c.x + u.x * 0.24f + nE.x * (halfW - 0.6f), c.y + u.y * 0.24f + nE.y * (halfW - 0.6f)};
                        Vector2 r3{c.x + u.x * 0.24f - nE.x * (halfW - 0.6f), c.y + u.y * 0.24f - nE.y * (halfW - 0.6f)};
                        AddQuadFacing(chS.roadBuilder,
                                      {r0.x, GetTerrainHeight(r0.x, r0.y) + 0.275f, r0.y},
                                      {r1.x, GetTerrainHeight(r1.x, r1.y) + 0.275f, r1.y},
                                      {r2.x, GetTerrainHeight(r2.x, r2.y) + 0.275f, r2.y},
                                      {r3.x, GetTerrainHeight(r3.x, r3.y) + 0.275f, r3.y},
                                      {0.0f, 1.0f, 0.0f}, rumbleYellow);
                    }
                }

                // Galvanized steel W-beam highway guardrails along steep downhill & S-curve!
                // On z = 82..255: East outer shoulder (keeps West entrance into Liverpool College & Shubarna Marg open!)
                // On z = 315..450: Both shoulders along the sweeping downhill curve into Sankhamul!
                bool eastRail = (midZ >= 82.0f && midZ <= 255.0f) || (midZ >= 315.0f && midZ <= 450.0f);
                bool westRail = (midZ >= 148.0f && midZ <= 255.0f) || (midZ >= 315.0f && midZ <= 450.0f);
                for (float sgn : {-1.0f, 1.0f}) {
                    if ((sgn > 0.0f && !eastRail) || (sgn < 0.0f && !westRail)) continue;
                    float off = halfW + 0.65f;
                    Vector2 g0{a.x + nE.x * (sgn * off), a.y + nE.y * (sgn * off)};
                    Vector2 g1{b.x + nE.x * (sgn * off), b.y + nE.y * (sgn * off)};
                    float y0 = GetTerrainHeight(g0.x, g0.y);
                    float y1 = GetTerrainHeight(g1.x, g1.y);
                    // Double galvanized W-beam steel guardrail + yellow-black retaining curb base
                    AddBeam3D(chS.bridgeBuilder, {g0.x, y0 + 0.78f, g0.y}, {g1.x, y1 + 0.78f, g1.y}, 0.09f, 0.14f, railSteel);
                    AddBeam3D(chS.bridgeBuilder, {g0.x, y0 + 0.44f, g0.y}, {g1.x, y1 + 0.44f, g1.y}, 0.07f, 0.08f, railSteel);
                    Color kCol = ((i & 1u) == 0u) ? rumbleYellow : kerbDark;
                    AddBeam3D(chS.bridgeBuilder, {g0.x, y0 + 0.14f, g0.y}, {g1.x, y1 + 0.14f, g1.y}, 0.16f, 0.18f, kCol);
                    // Vertical steel I-posts every ~3.2m
                    int nPosts = std::max(1, static_cast<int>(segLen / 3.2f));
                    for (int p = 0; p <= nPosts; ++p) {
                        float tp = static_cast<float>(p) / static_cast<float>(nPosts);
                        Vector2 gp{g0.x + (g1.x - g0.x) * tp, g0.y + (g1.y - g0.y) * tp};
                        float yp = GetTerrainHeight(gp.x, gp.y);
                        AddBeam3D(chS.bridgeBuilder, {gp.x, yp - 0.35f, gp.y}, {gp.x, yp + 0.96f, gp.y}, 0.07f, 0.07f, railPost);
                    }
                }
            }
        }
    }

    // 2F-B. Iconic 2-Level Gwarko Chowk 4-Lane Ring Road Flyover (Nepal's First Highway Overpass!)
    // Drives smoothly OVER the Mangalbazar-Imadol crossroad at +6.2m height while cross-traffic & service lanes pass UNDERNEATH!
    if (gwarkoFlyover_.enabled) {
        const float halfDeck = gwarkoFlyover_.halfDeckLen;
        const float rampLen = gwarkoFlyover_.rampLen;
        const float maxS = halfDeck + rampLen;
        const float halfW = gwarkoFlyover_.halfWidth;
        const float maxLift = gwarkoFlyover_.maxLift;

        auto liftAtS = [&](float s) -> float {
            float absS = std::abs(s);
            if (absS >= maxS) return 0.0f;
            if (absS <= halfDeck) return maxLift;
            float t = 1.0f - (absS - halfDeck) / std::max(0.1f, rampLen);
            return maxLift * (t * t * (3.0f - 2.0f * t));
        };
        auto deckY = [&](float s, float lat) -> float {
            Vector2 p = GwarkoPoint(s, lat);
            return GetBaseTerrainHeight(p.x, p.y) + liftAtS(s) + 0.22f;
        };

        const Color flyAsphalt{114, 117, 124, 255};
        const Color flyYellow{244, 200, 56, 255};
        const Color flyWhite{238, 240, 244, 255};
        const Color msePanelA{194, 190, 182, 255};
        const Color msePanelB{180, 176, 168, 255};
        const Color mseSeam{128, 125, 118, 255};
        const Color concDeck{204, 202, 194, 255};
        const Color concSoffit{136, 138, 142, 255};
        const Color concPier{168, 166, 160, 255};
        const Color concBarrier{228, 226, 218, 255};
        const Color steelDark{46, 52, 62, 255};
        const Color railBlue{38, 112, 184, 255};
        const Color signGreen{24, 116, 68, 255};
        const Color lampGlow{255, 216, 136, 172};

        const int segs = 52; // 3.0m longitudinal resolution across 156m flyover for silky-smooth ramps & curves!
        const float ds = (2.0f * maxS) / static_cast<float>(segs);

        for (int i = 0; i < segs; ++i) {
            float s0 = -maxS + i * ds;
            float s1 = s0 + ds;
            float sm = 0.5f * (s0 + s1);
            Vector2 pm = GwarkoPoint(sm, 0.0f);
            auto& chF = getChunk(pm.x, pm.y);

            // 1. Elevated 4-Lane Textured Asphalt Roadway Deck
            Vector2 p0L = GwarkoPoint(s0, -halfW), p0R = GwarkoPoint(s0, halfW);
            Vector2 p1R = GwarkoPoint(s1,  halfW), p1L = GwarkoPoint(s1, -halfW);
            Vector3 v0{p0L.x, deckY(s0, -halfW), p0L.y};
            Vector3 v1{p0R.x, deckY(s0,  halfW), p0R.y};
            Vector3 v2{p1R.x, deckY(s1,  halfW), p1R.y};
            Vector3 v3{p1L.x, deckY(s1, -halfW), p1L.y};
            float u0 = (s0 + maxS) * 0.12f;
            float u1 = (s1 + maxS) * 0.12f;
            Vector3 upN{0.0f, 1.0f, 0.0f};
            // Ensure +Y facing winding
            Vector3 eA{v1.x - v0.x, v1.y - v0.y, v1.z - v0.z};
            Vector3 eB{v2.x - v0.x, v2.y - v0.y, v2.z - v0.z};
            if (eA.z * eB.x - eA.x * eB.z >= 0.0f) {
                chF.roadBuilder.AddQuadUV(v0, v1, v2, v3, {0.0f, u0}, {1.0f, u0}, {1.0f, u1}, {0.0f, u1}, upN, flyAsphalt);
            } else {
                chF.roadBuilder.AddQuadUV(v0, v3, v2, v1, {0.0f, u0}, {0.0f, u1}, {1.0f, u1}, {1.0f, u0}, upN, flyAsphalt);
            }

            // Crisp Highway Lane Markings: Double Yellow Center Divider + White Shoulder Lines + Dashed 4-Lane Dividers
            auto addMarkStrip = [&](float latC, float hw, Color col) {
                Vector2 m0L = GwarkoPoint(s0, latC - hw), m0R = GwarkoPoint(s0, latC + hw);
                Vector2 m1R = GwarkoPoint(s1, latC + hw), m1L = GwarkoPoint(s1, latC - hw);
                AddQuadFacing(chF.roadBuilder,
                              {m0L.x, deckY(s0, latC - hw) + 0.03f, m0L.y},
                              {m0R.x, deckY(s0, latC + hw) + 0.03f, m0R.y},
                              {m1R.x, deckY(s1, latC + hw) + 0.03f, m1R.y},
                              {m1L.x, deckY(s1, latC - hw) + 0.03f, m1L.y},
                              upN, col);
            };
            addMarkStrip(-0.18f, 0.09f, flyYellow);
            addMarkStrip( 0.18f, 0.09f, flyYellow);
            addMarkStrip(-halfW + 0.55f, 0.10f, flyWhite);
            addMarkStrip( halfW - 0.55f, 0.10f, flyWhite);
            if (i % 2 == 0) {
                addMarkStrip(-halfW * 0.5f, 0.09f, flyWhite);
                addMarkStrip( halfW * 0.5f, 0.09f, flyWhite);
            }

            // 2. Concrete New Jersey Crash Barriers + Sleek Nepal-Blue Steel Safety Railings on Both Sides!
            for (float side : {-1.0f, 1.0f}) {
                float bLat = side * (halfW + 0.18f);
                Vector2 b0 = GwarkoPoint(s0, bLat);
                Vector2 b1 = GwarkoPoint(s1, bLat);
                float y0 = deckY(s0, bLat);
                float y1 = deckY(s1, bLat);
                // Stepped concrete Jersey barrier base & upper wall
                AddBeam3D(chF.bridgeBuilder, {b0.x, y0 + 0.18f, b0.y}, {b1.x, y1 + 0.18f, b1.y}, 0.28f, 0.26f, concDeck);
                AddBeam3D(chF.bridgeBuilder, {b0.x, y0 + 0.60f, b0.y}, {b1.x, y1 + 0.60f, b1.y}, 0.18f, 0.30f, concBarrier);
                // Top Nepal-blue highway railing & vertical steel posts
                AddBeam3D(chF.bridgeBuilder, {b0.x, y0 + 1.18f, b0.y}, {b1.x, y1 + 1.18f, b1.y}, 0.065f, 0.055f, railBlue);
                AddBeam3D(chF.bridgeBuilder, {b0.x, y0 + 0.94f, b0.y}, {b1.x, y1 + 0.94f, b1.y}, 0.042f, 0.042f, steelDark);
                AddBeam3D(chF.bridgeBuilder, {b0.x, y0 + 0.78f, b0.y}, {b0.x, y0 + 1.22f, b0.y}, 0.048f, 0.048f, steelDark);
            }

            // 3. Structural Box-Girder Bridge Span (|sm| <= halfDeck) vs Precast MSE Retaining Wall Ramps (|sm| > halfDeck)
            if (std::abs(sm) <= halfDeck + 0.5f) {
                // Thick Concrete Box-Girder Underside Soffit + Cantilevered Side Fascia Cornices!
                Vector3 u0L{p0L.x, deckY(s0, -halfW) - 0.88f, p0L.y};
                Vector3 u0R{p0R.x, deckY(s0,  halfW) - 0.88f, p0R.y};
                Vector3 u1R{p1R.x, deckY(s1,  halfW) - 0.88f, p1R.y};
                Vector3 u1L{p1L.x, deckY(s1, -halfW) - 0.88f, p1L.y};
                // Underside ceiling face (facing -Y so visible from underneath Gwarko Chowk!)
                AddQuadFacing(chF.bridgeBuilder, u0L, u0R, u1R, u1L, {0.0f, -1.0f, 0.0f}, concSoffit);
                // Left & right side fascia walls of box girder
                Vector2 fOutL{p0L.x - p0R.x, p0L.y - p0R.y};
                float fl = std::max(0.01f, std::hypot(fOutL.x, fOutL.y));
                Vector3 normL{fOutL.x / fl, 0.0f, fOutL.y / fl};
                AddQuadFacing(chF.bridgeBuilder, v0, v3, u1L, u0L, normL, concDeck);
                AddQuadFacing(chF.bridgeBuilder, v1, u0R, u1R, v2, {-normL.x, 0.0f, -normL.z}, concDeck);

                // 4 Longitudinal Precast Prestressed Concrete I-Beams running beneath the 40m clear span!
                for (float gx : {-5.6f, -1.9f, 1.9f, 5.6f}) {
                    Vector2 g0 = GwarkoPoint(s0, gx);
                    Vector2 g1 = GwarkoPoint(s1, gx);
                    AddBeam3D(chF.bridgeBuilder,
                              {g0.x, deckY(s0, gx) - 1.14f, g0.y},
                              {g1.x, deckY(s1, gx) - 1.14f, g1.y}, 0.24f, 0.28f, steelDark);
                }
            } else {
                // Iconic Gwarko Flyover Precast Paneled Concrete MSE Retaining Walls anchoring the approach ramps!
                Color panelCol = (i % 2 == 0) ? msePanelA : msePanelB;
                for (float side : {-1.0f, 1.0f}) {
                    float wLat = side * (halfW + 0.12f);
                    Vector2 w0 = GwarkoPoint(s0, wLat);
                    Vector2 w1 = GwarkoPoint(s1, wLat);
                    float yTop0 = deckY(s0, wLat) + 0.02f;
                    float yTop1 = deckY(s1, wLat) + 0.02f;
                    float yBot0 = GetBaseTerrainHeight(w0.x, w0.y) - 0.55f;
                    float yBot1 = GetBaseTerrainHeight(w1.x, w1.y) - 0.55f;
                    if (yTop0 <= yBot0 + 0.25f && yTop1 <= yBot1 + 0.25f) continue;

                    Vector2 c0 = GwarkoPoint(s0, 0.0f);
                    Vector2 outV{w0.x - c0.x, w0.y - c0.y};
                    float ol = std::max(0.01f, std::hypot(outV.x, outV.y));
                    Vector3 outN{outV.x / ol, 0.0f, outV.y / ol};

                    AddQuadFacing(chF.bridgeBuilder,
                                  {w0.x, yTop0, w0.y}, {w1.x, yTop1, w1.y},
                                  {w1.x, yBot1, w1.y}, {w0.x, yBot0, w0.y},
                                  outN, panelCol);
                    // Vertical precast concrete panel seam rib every segment
                    if (yTop0 - yBot0 > 1.1f) {
                        AddBeam3D(chF.bridgeBuilder, {w0.x, yBot0 + 0.3f, w0.y}, {w0.x, yTop0 - 0.05f, w0.y},
                                  0.09f, 0.09f, mseSeam);
                    }
                    // Cantilevered coping cornice band below the Jersey barrier
                    AddBeam3D(chF.bridgeBuilder, {w0.x, yTop0 - 0.14f, w0.y}, {w1.x, yTop1 - 0.14f, w1.y},
                              0.26f, 0.16f, concPier);
                }
            }
        }

        // 4. Sculpted Reinforced-Concrete Hammerhead Abutment Piers at s = +/-20m (keeps 40m crossroad wide open!)
        for (float endS : {-halfDeck, halfDeck}) {
            Vector2 pc = GwarkoPoint(endS, 0.0f);
            auto& chP = getChunk(pc.x, pc.y);
            Vector2 capL = GwarkoPoint(endS, -halfW - 0.45f);
            Vector2 capR = GwarkoPoint(endS,  halfW + 0.45f);
            float capY = deckY(endS, 0.0f) - 1.38f;
            // Heavy transverse hammerhead pier cap beam carrying all 4 bridge girders
            AddBeam3D(chP.bridgeBuilder, {capL.x, capY, capL.y}, {capR.x, capY, capR.y}, 0.85f, 0.62f, concPier);

            // 3 sturdy chamfered concrete columns per abutment bent (-5.2m, 0.0m, +5.2m)
            for (float pLat : {-5.2f, 0.0f, 5.2f}) {
                Vector2 pp = GwarkoPoint(endS, pLat);
                float gY = GetBaseTerrainHeight(pp.x, pp.y);
                float pTop = capY - 0.25f;
                float pH = std::max(1.0f, pTop - (gY - 0.6f));
                // Pedestal base + main cylindrical/octagonal-feel pier column + collar
                chP.bridgeBuilder.AddBox({pp.x, gY + 0.45f, pp.y}, {1.65f, 1.35f, 1.65f}, mseSeam);
                chP.bridgeBuilder.AddBox({pp.x, gY - 0.6f + pH * 0.5f, pp.y}, {1.28f, pH, 1.28f}, concPier);
            }

            // Solid concrete MSE-to-bridge abutment headwall closing off the ramp embankment cleanly
            float endDir = (endS > 0.0f) ? 1.0f : -1.0f;
            Vector2 awL = GwarkoPoint(endS + endDir * 0.85f, -halfW - 0.2f);
            Vector2 awR = GwarkoPoint(endS + endDir * 0.85f,  halfW + 0.2f);
            float gL = GetBaseTerrainHeight(awL.x, awL.y) - 0.5f;
            float gR = GetBaseTerrainHeight(awR.x, awR.y) - 0.5f;
            float tL = deckY(endS + endDir * 0.85f, -halfW) - 0.1f;
            float tR = deckY(endS + endDir * 0.85f,  halfW) - 0.1f;
            Vector3 awNorm{-gwarkoFlyover_.dir.x * endDir, 0.0f, -gwarkoFlyover_.dir.y * endDir};
            AddQuadFacing(chP.bridgeBuilder, {awL.x, tL, awL.y}, {awR.x, tR, awR.y},
                          {awR.x, gR, awR.y}, {awL.x, gL, awL.y}, awNorm, msePanelB);
        }

        // 5. Warm Glowing Underpass Soffit Lights beneath the 40m Gwarko Flyover span!
        for (float ls : {-11.0f, 0.0f, 11.0f}) {
            for (float lLat : {-4.2f, 4.2f}) {
                Vector2 lp = GwarkoPoint(ls, lLat);
                auto& chL = getChunk(lp.x, lp.y);
                chL.bridgeBuilder.AddBox({lp.x, deckY(ls, lLat) - 0.96f, lp.y}, {1.15f, 0.14f, 0.55f}, lampGlow);
            }
        }

        // 6. Modern Double-Sided LED Highway Streetlights along the Entire Gwarko Flyover!
        for (float ls = -66.0f; ls <= 66.0f; ls += 16.5f) {
            for (float side : {-1.0f, 1.0f}) {
                Vector2 baseP = GwarkoPoint(ls, side * (halfW + 0.18f));
                Vector2 armEnd = GwarkoPoint(ls, side * (halfW - 1.55f));
                auto& chL = getChunk(baseP.x, baseP.y);
                float gy = deckY(ls, side * halfW) + 0.65f;
                float poleH = 5.8f;
                AddBeam3D(chL.bridgeBuilder, {baseP.x, gy, baseP.y}, {baseP.x, gy + poleH, baseP.y}, 0.08f, 0.08f, steelDark);
                AddBeam3D(chL.bridgeBuilder, {baseP.x, gy + poleH - 0.12f, baseP.y},
                          {armEnd.x, gy + poleH + 0.24f, armEnd.y}, 0.06f, 0.055f, steelDark);
                chL.bridgeBuilder.AddBox({armEnd.x, gy + poleH + 0.14f, armEnd.y}, {0.46f, 0.14f, 0.46f}, lampGlow);
                chL.bridgeBuilder.AddBox({armEnd.x, gy + poleH + 0.28f, armEnd.y}, {0.56f, 0.08f, 0.56f}, railBlue);
            }
        }

        // 7. Green Overhead Highway Gantry Portals at Both Flyover Entrances (Balkumari NE & Satdobato SW)!
        for (float gs : {-64.0f, 64.0f}) {
            Vector2 pL = GwarkoPoint(gs, -halfW - 0.55f);
            Vector2 pR = GwarkoPoint(gs,  halfW + 0.55f);
            auto& chG = getChunk((pL.x + pR.x) * 0.5f, (pL.y + pR.y) * 0.5f);
            float yL = deckY(gs, -halfW);
            float yR = deckY(gs,  halfW);
            float yTop = std::max(yL, yR) + 6.4f;
            AddBeam3D(chG.bridgeBuilder, {pL.x, yL, pL.y}, {pL.x, yTop + 0.9f, pL.y}, 0.24f, 0.24f, steelDark);
            AddBeam3D(chG.bridgeBuilder, {pR.x, yR, pR.y}, {pR.x, yTop + 0.9f, pR.y}, 0.24f, 0.24f, steelDark);
            AddBeam3D(chG.bridgeBuilder, {pL.x, yTop, pL.y}, {pR.x, yTop, pR.y}, 0.16f, 0.16f, concPier);
            AddBeam3D(chG.bridgeBuilder, {pL.x, yTop + 0.92f, pL.y}, {pR.x, yTop + 0.92f, pR.y}, 0.16f, 0.16f, concPier);
            for (float bFrac : {0.28f, 0.72f}) {
                Vector2 b0{pL.x + (pR.x - pL.x) * (bFrac - 0.17f), pL.y + (pR.y - pL.y) * (bFrac - 0.17f)};
                Vector2 b1{pL.x + (pR.x - pL.x) * (bFrac + 0.17f), pL.y + (pR.y - pL.y) * (bFrac + 0.17f)};
                AddBeam3D(chG.bridgeBuilder, {b0.x, yTop + 0.46f, b0.y}, {b1.x, yTop + 0.46f, b1.y}, 0.15f, 1.08f, flyWhite);
                AddBeam3D(chG.bridgeBuilder, {b0.x, yTop + 0.46f, b0.y}, {b1.x, yTop + 0.46f, b1.y}, 0.18f, 0.94f, signGreen);
                AddBeam3D(chG.bridgeBuilder, {b0.x, yTop + 0.72f, b0.y}, {b1.x, yTop + 0.72f, b1.y}, 0.20f, 0.12f, flyWhite);
                AddBeam3D(chG.bridgeBuilder, {b0.x, yTop + 0.20f, b0.y}, {b1.x, yTop + 0.20f, b1.y}, 0.20f, 0.10f, flyYellow);
            }
        }
    }

    // 2G. Full-Scale 35.7-Hectare Narayanhiti Royal Palace & Woodland Estate (Kantipath to Nagpokhari, Durbar Marg to Uttardhoka),
    //     Nagpokhari Pond & Ghats, Kamalpokhari Promenade, and Central Kathmandu One-Way Ring Markings!
    if (loadedFromOSM_ && narayanhitiCompound_.size() >= 10) {
        const Vector2 pGate = narayanhitiCompound_[1]; // South Main Royal Gate (-1768, -2756)
        const Vector2 nGate = narayanhitiCompound_[7]; // Uttardhoka North Gate (-1576, -3254)

        const Color royalLawnA{62, 118, 56, 255};
        const Color royalLawnB{72, 130, 64, 255};
        const Color royalForestA{46, 94, 46, 255};
        const Color royalForestB{54, 104, 52, 255};
        const Color royalWater{36, 128, 148, 255};
        const Color copperRoof{124, 78, 52, 255};
        const Color driveStone{188, 178, 160, 255};
        const Color driveRed{156, 48, 44, 255};
        const Color wallCream{232, 224, 206, 255};
        const Color wallSand{192, 174, 144, 255};
        const Color wallGold{238, 194, 58, 255};
        const Color ironDark{36, 40, 46, 255};
        const Color juncAsphalt{68, 70, 76, 255};
        const Color lineWhite{242, 244, 246, 255};
        const Color curbYellow{236, 188, 38, 255};

        // 1. Lush manicured Narayanhiti Palace Lawns & Northern/Eastern Royal Forest Turf (20m cells)
        float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
        for (const auto& pt : narayanhitiCompound_) {
            minX = std::min(minX, pt.x); maxX = std::max(maxX, pt.x);
            minZ = std::min(minZ, pt.y); maxZ = std::max(maxZ, pt.y);
        }
        const float cell = 20.0f;
        for (float gx = minX; gx < maxX; gx += cell) {
            for (float gz = minZ; gz < maxZ; gz += cell) {
                Vector2 mc{gx + cell * 0.5f, gz + cell * 0.5f};
                if (!PointInPolygon(mc, narayanhitiCompound_)) continue;
                auto& chN = getChunk(mc.x, mc.y);
                int checker = (static_cast<int>(std::floor(gx / cell)) + static_cast<int>(std::floor(gz / cell))) & 1;
                bool isForestZone = (mc.y < -2965.0f || mc.x > -1520.0f);
                Color gCol = isForestZone ? (checker ? royalForestA : royalForestB)
                                          : (checker ? royalLawnA : royalLawnB);
                float x1 = std::min(gx + cell, maxX);
                float z1 = std::min(gz + cell, maxZ);
                AddQuadFacing(chN.roadBuilder,
                              {gx, GetTerrainHeight(gx, gz) + 0.14f, gz},
                              {x1, GetTerrainHeight(x1, gz) + 0.14f, gz},
                              {x1, GetTerrainHeight(x1, z1) + 0.14f, z1},
                              {gx, GetTerrainHeight(gx, z1) + 0.14f, z1},
                              {0.0f, 1.0f, 0.0f}, gCol);
            }
        }

        // 2. Ceremonial Royal Approach Driveway, Forecourt, North Drive to Uttardhoka & Eastern Royal Pond Pavilion!
        const Vector2 palPos = HasLandmark("narayanhiti") ? GetLandmarkPos("narayanhiti") : Vector2{-1756.0f, -2852.0f};
        const float dux = 0.128f, duz = -0.992f; // Durbar Marg north-northeast sightline
        const float dnx = 0.992f, dnz = 0.128f;  // East-southeast perpendicular
        auto emitRoyalQuad = [&](TriBuilder& tb, Vector2 origin, float s0, float s1, float l0, float l1, float yAdd, Color col) {
            Vector2 c0{origin.x + dux * s0 + dnx * l0, origin.y + duz * s0 + dnz * l0};
            Vector2 c1{origin.x + dux * s0 + dnx * l1, origin.y + duz * s0 + dnz * l1};
            Vector2 c2{origin.x + dux * s1 + dnx * l1, origin.y + duz * s1 + dnz * l1};
            Vector2 c3{origin.x + dux * s1 + dnx * l0, origin.y + duz * s1 + dnz * l0};
            AddQuadFacing(tb,
                          {c0.x, GetTerrainHeight(c0.x, c0.y) + yAdd, c0.y},
                          {c1.x, GetTerrainHeight(c1.x, c1.y) + yAdd, c1.y},
                          {c2.x, GetTerrainHeight(c2.x, c2.y) + yAdd, c2.y},
                          {c3.x, GetTerrainHeight(c3.x, c3.y) + yAdd, c3.y},
                          {0.0f, 1.0f, 0.0f}, col);
        };
        auto& chNP = getChunk(pGate.x, pGate.y);
        for (float s = -2.0f; s < 58.0f; s += 12.0f) {
            float s1 = std::min(58.0f, s + 12.0f);
            emitRoyalQuad(chNP.roofBuilder, pGate, s, s1, -8.5f, 8.5f, 0.22f, driveStone);
            emitRoyalQuad(chNP.roofBuilder, pGate, s, s1, -9.3f, -8.5f, 0.25f, driveRed);
            emitRoyalQuad(chNP.roofBuilder, pGate, s, s1,  8.5f,  9.3f, 0.25f, driveRed);
        }
        // Broad stone ceremonial court right in front of the expanded Narayanhiti Palace steps
        emitRoyalQuad(chNP.roofBuilder, palPos, -46.0f, -26.0f, -44.0f, 44.0f, 0.21f, driveStone);

        // Helper for royal interior garden drives (North Drive to Uttardhoka + East Garden Promenade)
        auto emitRoyalDrive = [&](Vector2 a, Vector2 b, float halfW) {
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 2.0f) return;
            float nx = -dz / len, nz = dx / len;
            int segs = std::max(1, static_cast<int>(std::ceil(len / 22.0f)));
            for (int s = 0; s < segs; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(segs);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(segs);
                Vector2 p0{a.x + dx * t0, a.y + dz * t0};
                Vector2 p1{a.x + dx * t1, a.y + dz * t1};
                auto& chD = getChunk((p0.x + p1.x) * 0.5f, (p0.y + p1.y) * 0.5f);
                auto strip = [&](float l0, float l1, float yAdd, Color col) {
                    Vector2 c0{p0.x + nx * l0, p0.y + nz * l0};
                    Vector2 c1{p0.x + nx * l1, p0.y + nz * l1};
                    Vector2 c2{p1.x + nx * l1, p1.y + nz * l1};
                    Vector2 c3{p1.x + nx * l0, p1.y + nz * l0};
                    AddQuadFacing(chD.roofBuilder,
                                  {c0.x, GetTerrainHeight(c0.x, c0.y) + yAdd, c0.y},
                                  {c1.x, GetTerrainHeight(c1.x, c1.y) + yAdd, c1.y},
                                  {c2.x, GetTerrainHeight(c2.x, c2.y) + yAdd, c2.y},
                                  {c3.x, GetTerrainHeight(c3.x, c3.y) + yAdd, c3.y},
                                  {0.0f, 1.0f, 0.0f}, col);
                };
                strip(-halfW, halfW, 0.21f, driveStone);
                strip(-halfW - 0.7f, -halfW, 0.24f, driveRed);
                strip( halfW, halfW + 0.7f, 0.24f, driveRed);
            }
        };
        emitRoyalDrive({-1725.0f, -2922.0f}, nGate, 5.2f);
        emitRoyalDrive({palPos.x + 70.0f, palPos.y - 10.0f}, {-1455.0f, -2955.0f}, 4.8f);

        // Eastern Royal Reflecting Pond & Garden Pagoda Pavilion (-1455, -2955)
        const Vector2 ep{-1455.0f, -2955.0f};
        auto& chEP = getChunk(ep.x, ep.y);
        const float epY = GetTerrainHeight(ep.x, ep.y);
        const int epSegs = 16;
        for (int k = 0; k < epSegs; ++k) {
            float a0 = static_cast<float>(k) * (2.0f * PI / epSegs);
            float a1 = static_cast<float>(k + 1) * (2.0f * PI / epSegs);
            float c0 = std::cos(a0), s0 = std::sin(a0);
            float c1 = std::cos(a1), s1 = std::sin(a1);
            chEP.roofBuilder.AddTri({ep.x, epY + 0.23f, ep.y},
                                    {ep.x + c1 * 28.0f, epY + 0.23f, ep.y + s1 * 24.0f},
                                    {ep.x + c0 * 28.0f, epY + 0.23f, ep.y + s0 * 24.0f}, {0, 1, 0}, driveStone);
            chEP.roofBuilder.AddTri({ep.x, epY + 0.36f, ep.y},
                                    {ep.x + c1 * 21.0f, epY + 0.36f, ep.y + s1 * 17.5f},
                                    {ep.x + c0 * 21.0f, epY + 0.36f, ep.y + s0 * 17.5f}, {0, 1, 0}, royalWater);
            Vector2 r0{ep.x + c0 * 21.6f, ep.y + s0 * 18.1f};
            Vector2 r1{ep.x + c1 * 21.6f, ep.y + s1 * 18.1f};
            AddOrientedSlab(chEP.roofBuilder, r0, r1, 0.52f, 0.18f, 0.78f, wallSand, wallCream, true, heightFn);
        }
        // Central island royal pagoda gazebo
        chEP.roofBuilder.AddBox({ep.x, epY + 0.95f, ep.y}, {7.6f, 1.5f, 7.6f}, wallSand);
        for (float px : {-2.6f, 2.6f}) {
            for (float pz : {-2.6f, 2.6f}) {
                chEP.roofBuilder.AddBox({ep.x + px, epY + 3.4f, ep.y + pz}, {0.55f, 3.8f, 0.55f}, wallCream);
            }
        }
        chEP.roofBuilder.AddBox({ep.x, epY + 5.75f, ep.y}, {9.4f, 1.25f, 9.4f}, copperRoof);
        chEP.roofBuilder.AddBox({ep.x, epY + 7.05f, ep.y}, {5.4f, 1.05f, 5.4f}, copperRoof);
        chEP.roofBuilder.AddBox({ep.x, epY + 8.35f, ep.y}, {0.65f, 1.65f, 0.65f}, wallGold);

        // 3. Full 2.6km Cream/Sandstone Royal Compound Perimeter Walls + South Main Gate + Uttardhoka North Gate!
        auto buildRoyalWall = [&](Vector2 a, Vector2 b, bool withIronFence) {
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::hypot(dx, dz);
            if (len < 0.5f) return;
            float ux = dx / len, uz = dz / len;
            int segs = std::max(1, static_cast<int>(std::ceil(len / 20.0f)));
            for (int s = 0; s < segs; ++s) {
                float t0 = static_cast<float>(s) / static_cast<float>(segs);
                float t1 = static_cast<float>(s + 1) / static_cast<float>(segs);
                Vector2 q0{a.x + dx * t0, a.y + dz * t0};
                Vector2 q1{a.x + dx * t1, a.y + dz * t1};
                auto& chW = getChunk((q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f);
                if (withIronFence) {
                    AddOrientedSlab(chW.roofBuilder, q0, q1, 0.28f, -0.35f, 1.35f, wallCream, wallCream, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, q0, q1, 0.34f,  1.35f, 1.52f, wallSand, wallSand, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, q0, q1, 0.06f,  2.52f, 2.64f, ironDark, ironDark, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, q0, q1, 0.05f,  1.95f, 2.03f, ironDark, ironDark, true, heightFn);
                } else {
                    AddOrientedSlab(chW.roofBuilder, q0, q1, 0.34f, -0.35f, 2.85f, wallCream, wallCream, true, heightFn);
                    AddOrientedSlab(chW.roofBuilder, q0, q1, 0.42f,  2.85f, 3.06f, wallSand, wallSand, true, heightFn);
                }
            }
            if (withIronFence) {
                for (float d = 1.6f; d < len - 0.8f; d += 1.6f) {
                    Vector2 p{a.x + ux * d, a.y + uz * d};
                    auto& chP = getChunk(p.x, p.y);
                    float gy = GetTerrainHeight(p.x, p.y);
                    chP.roofBuilder.AddBox({p.x, gy + 2.02f, p.y}, {0.07f, 1.05f, 0.07f}, ironDark);
                }
            }
            // Decorative Royal Compound Piers with golden finial caps every 22m
            for (float d = 0.0f; d <= len + 0.1f; d += 22.0f) {
                float dd = std::min(d, len);
                Vector2 p{a.x + ux * dd, a.y + uz * dd};
                auto& chP = getChunk(p.x, p.y);
                float gy = GetTerrainHeight(p.x, p.y);
                chP.roofBuilder.AddBox({p.x, gy + 1.60f, p.y}, {0.88f, 3.40f, 0.88f}, wallCream);
                chP.roofBuilder.AddBox({p.x, gy + 3.42f, p.y}, {1.06f, 0.24f, 1.06f}, wallSand);
                chP.roofBuilder.AddBox({p.x, gy + 3.70f, p.y}, {0.40f, 0.36f, 0.40f}, wallGold);
            }
        };

        auto insetFromNp = [](Vector2 p, Vector2 toward, float dist) -> Vector2 {
            float dx = toward.x - p.x, dz = toward.y - p.y;
            float len = std::max(0.01f, std::hypot(dx, dz));
            return {p.x + (dx / len) * dist, p.y + (dz / len) * dist};
        };
        const Vector2 gL = insetFromNp(narayanhitiCompound_[1], narayanhitiCompound_[0], 8.0f);
        const Vector2 gR = insetFromNp(narayanhitiCompound_[1], narayanhitiCompound_[2], 8.0f);
        const Vector2 ngE = insetFromNp(narayanhitiCompound_[7], narayanhitiCompound_[6], 6.5f);
        const Vector2 ngW = insetFromNp(narayanhitiCompound_[7], narayanhitiCompound_[8], 6.5f);

        const size_t nn = narayanhitiCompound_.size();
        for (size_t i = 0; i < nn; ++i) {
            Vector2 a = narayanhitiCompound_[i];
            Vector2 b = narayanhitiCompound_[(i + 1) % nn];
            if (i == 0) b = gL;
            else if (i == 1) a = gR;
            else if (i == 6) b = ngE;
            else if (i == 7) a = ngW;
            // Ornamental wrought-iron railings along the iconic South frontage facing Durbar Marg & Narayanhiti Path/Marg
            bool withFence = (i == 0 || i == 1 || i == 2);
            buildRoyalWall(a, b, withFence);
        }

        // Grand Narayanhiti South Main Royal Gate Archway + Lattice Iron Gate + Twin Sentry Booths + Nepali Flags!
        for (Vector2 gp : {gL, gR}) {
            auto& chG = getChunk(gp.x, gp.y);
            float gy = GetTerrainHeight(gp.x, gp.y);
            chG.roofBuilder.AddBox({gp.x, gy + 3.1f, gp.y}, {1.75f, 6.4f, 1.75f}, wallCream);
            chG.roofBuilder.AddBox({gp.x, gy + 6.45f, gp.y}, {2.05f, 0.42f, 2.05f}, wallSand);
            chG.roofBuilder.AddBox({gp.x, gy + 7.05f, gp.y}, {0.95f, 0.82f, 0.95f}, wallGold);
        }
        // Ornamental Royal Gate Top Crossbeam (high enough at 5.6m..6.5m so Narayanhiti Palace towers clearly through & above!)
        AddOrientedSlab(chNP.roofBuilder, gL, gR, 0.62f, 5.55f, 6.35f, wallCream, wallSand, true, heightFn);
        AddOrientedSlab(chNP.roofBuilder, gL, gR, 0.72f, 6.35f, 6.62f, wallGold, wallGold, true, heightFn);
        // See-through black wrought-iron double palace gates with golden central crest so Durbar Marg sightline stays crisp!
        AddOrientedSlab(chNP.roofBuilder, gL, gR, 0.08f, 0.15f, 0.28f, ironDark, ironDark, true, heightFn);
        AddOrientedSlab(chNP.roofBuilder, gL, gR, 0.08f, 2.45f, 2.58f, ironDark, ironDark, true, heightFn);
        AddOrientedSlab(chNP.roofBuilder, gL, gR, 0.08f, 1.35f, 1.46f, wallGold, wallGold, true, heightFn);
        for (int bi = 1; bi < 16; ++bi) {
            float t = static_cast<float>(bi) / 16.0f;
            Vector2 bp{gL.x + (gR.x - gL.x) * t, gL.y + (gR.y - gL.y) * t};
            float gy = GetTerrainHeight(bp.x, bp.y);
            chNP.roofBuilder.AddBox({bp.x, gy + 1.42f, bp.y}, {0.07f, 2.45f, 0.07f}, ironDark);
        }

        // Uttardhoka North Royal Gate (historic north entrance to Narayanhiti grounds at [-1576, -3254])
        auto& chNG = getChunk(nGate.x, nGate.y);
        {
            float gdx = ngE.x - ngW.x, gdz = ngE.y - ngW.y;
            float glen = std::max(0.01f, std::hypot(gdx, gdz));
            Vector2 gu{gdx / glen, gdz / glen};
            Vector2 gn{-gu.y, gu.x}; // Outward north toward Uttardhoka Road
            if (gn.y > 0.0f) { gn.x = -gn.x; gn.y = -gn.y; }
            Vector2 a0{nGate.x - gu.x * 8.5f - gn.x * 4.5f, nGate.y - gu.y * 8.5f - gn.y * 4.5f};
            Vector2 a1{nGate.x + gu.x * 8.5f - gn.x * 4.5f, nGate.y + gu.y * 8.5f - gn.y * 4.5f};
            Vector2 a2{nGate.x + gu.x * 8.5f + gn.x * 10.5f, nGate.y + gu.y * 8.5f + gn.y * 10.5f};
            Vector2 a3{nGate.x - gu.x * 8.5f + gn.x * 10.5f, nGate.y - gu.y * 8.5f + gn.y * 10.5f};
            AddQuadFacing(chNG.roofBuilder,
                          {a0.x, GetTerrainHeight(a0.x, a0.y) + 0.22f, a0.y},
                          {a1.x, GetTerrainHeight(a1.x, a1.y) + 0.22f, a1.y},
                          {a2.x, GetTerrainHeight(a2.x, a2.y) + 0.22f, a2.y},
                          {a3.x, GetTerrainHeight(a3.x, a3.y) + 0.22f, a3.y},
                          {0, 1, 0}, driveStone);
        }
        for (Vector2 gp : {ngE, ngW}) {
            float gy = GetTerrainHeight(gp.x, gp.y);
            chNG.roofBuilder.AddBox({gp.x, gy + 2.75f, gp.y}, {1.50f, 5.7f, 1.50f}, wallCream);
            chNG.roofBuilder.AddBox({gp.x, gy + 5.75f, gp.y}, {1.78f, 0.36f, 1.78f}, wallSand);
            chNG.roofBuilder.AddBox({gp.x, gy + 6.28f, gp.y}, {0.72f, 0.72f, 0.72f}, wallGold);
        }
        AddOrientedSlab(chNG.roofBuilder, ngW, ngE, 0.56f, 5.05f, 5.80f, wallCream, wallSand, true, heightFn);
        AddOrientedSlab(chNG.roofBuilder, ngW, ngE, 0.64f, 5.80f, 6.02f, wallGold, wallGold, true, heightFn);
        AddOrientedSlab(chNG.roofBuilder, ngW, ngE, 0.08f, 0.15f, 0.28f, ironDark, ironDark, true, heightFn);
        AddOrientedSlab(chNG.roofBuilder, ngW, ngE, 0.08f, 2.35f, 2.48f, ironDark, ironDark, true, heightFn);
        AddOrientedSlab(chNG.roofBuilder, ngW, ngE, 0.08f, 1.30f, 1.42f, wallGold, wallGold, true, heightFn);
        for (int bi = 1; bi < 14; ++bi) {
            float t = static_cast<float>(bi) / 14.0f;
            Vector2 bp{ngW.x + (ngE.x - ngW.x) * t, ngW.y + (ngE.y - ngW.y) * t};
            float gy = GetTerrainHeight(bp.x, bp.y);
            chNG.roofBuilder.AddBox({bp.x, gy + 1.32f, bp.y}, {0.07f, 2.35f, 0.07f}, ironDark);
        }

        // Two Nepal National Flag Masts flanking Narayanhiti South Main Gate
        const Color nepalCrimson{220, 20, 60, 255};
        const Color nepalBlue{0, 56, 147, 255};
        for (float side : {-11.8f, 11.8f}) {
            Vector2 fp{pGate.x + dnx * side + dux * 4.0f, pGate.y + dnz * side + duz * 4.0f};
            auto& chFl = getChunk(fp.x, fp.y);
            float gy = GetTerrainHeight(fp.x, fp.y);
            chFl.roofBuilder.AddBox({fp.x, gy + 5.2f, fp.y}, {0.15f, 10.4f, 0.15f}, Color{226, 228, 232, 255});
            chFl.roofBuilder.AddBox({fp.x, gy + 10.5f, fp.y}, {0.28f, 0.28f, 0.28f}, wallGold);
            auto addDoubleTri = [&](Vector3 a, Vector3 b, Vector3 c, Color col) {
                chFl.roofBuilder.AddTri(a, b, c, {0, 0, 1}, col);
                chFl.roofBuilder.AddTri(a, c, b, {0, 0, -1}, col);
            };
            float fy = gy + 7.9f;
            addDoubleTri({fp.x + 0.06f, fy + 2.38f, fp.y}, {fp.x + 0.06f, fy + 1.05f, fp.y}, {fp.x + 1.85f, fy + 1.05f, fp.y}, nepalBlue);
            addDoubleTri({fp.x + 0.06f, fy + 1.32f, fp.y}, {fp.x + 0.06f, fy - 0.06f, fp.y}, {fp.x + 1.98f, fy - 0.06f, fp.y}, nepalBlue);
            for (float zOff : {-0.015f, 0.015f}) {
                addDoubleTri({fp.x + 0.12f, fy + 2.22f, fp.y + zOff}, {fp.x + 0.12f, fy + 1.15f, fp.y + zOff}, {fp.x + 1.62f, fy + 1.15f, fp.y + zOff}, nepalCrimson);
                addDoubleTri({fp.x + 0.12f, fy + 1.22f, fp.y + zOff}, {fp.x + 0.12f, fy + 0.06f, fp.y + zOff}, {fp.x + 1.74f, fy + 0.06f, fp.y + zOff}, nepalCrimson);
            }
        }

        // 4. Signalized Narayanhiti South Gate Junction right outside the Main Royal Gate (Durbar Marg x Narayanhiti Marg -> Nagpokhari!)
        const Vector2 nj{-1770.0f, -2743.0f};
        auto& chNJ = getChunk(nj.x, nj.y);
        emitRoyalQuad(chNJ.roadBuilder, nj, -15.5f, 13.5f, -19.5f, 19.5f, 0.254f, juncAsphalt);
        emitRoyalQuad(chNJ.roadBuilder, nj,  12.4f, 13.3f, -18.5f, 18.5f, 0.28f, curbYellow);
        emitRoyalQuad(chNJ.roadBuilder, nj, -12.8f, -12.2f, -12.0f, 12.0f, 0.28f, lineWhite);
        emitRoyalQuad(chNJ.roadBuilder, nj, -12.0f,  11.5f, -14.2f, -13.6f, 0.28f, lineWhite);
        emitRoyalQuad(chNJ.roadBuilder, nj, -12.0f,  11.5f,  13.6f,  14.2f, 0.28f, lineWhite);
    }

    // Reusable helper: renders a Nepali heritage brick-and-iron compound wall segment with evenly spaced piers
    auto emitCompoundWallRun = [&](Vector2 a, Vector2 b, float baseH, float topH,
                                   Color wallCol, Color copingCol, Color railCol, Color pierCol, Color capCol,
                                   float pierSpacing) {
        float dx = b.x - a.x, dz = b.y - a.y;
        float len = std::hypot(dx, dz);
        if (len < 1.0f) return;
        int spans = std::max(1, static_cast<int>(std::round(len / pierSpacing)));
        for (int k = 0; k < spans; ++k) {
            float t0 = static_cast<float>(k) / static_cast<float>(spans);
            float t1 = static_cast<float>(k + 1) / static_cast<float>(spans);
            Vector2 q0{a.x + dx * t0, a.y + dz * t0};
            Vector2 q1{a.x + dx * t1, a.y + dz * t1};
            auto& chW = getChunk((q0.x + q1.x) * 0.5f, (q0.y + q1.y) * 0.5f);
            AddOrientedSlab(chW.roofBuilder, q0, q1, 0.24f, -0.35f, baseH, wallCol, copingCol, true, heightFn);
            AddOrientedSlab(chW.roofBuilder, q0, q1, 0.29f, baseH, baseH + 0.14f, copingCol, copingCol, true, heightFn);
            // Upper wrought-iron / steel top grille rails
            AddOrientedSlab(chW.roofBuilder, q0, q1, 0.06f, topH - 0.10f, topH, railCol, railCol, true, heightFn);
            AddOrientedSlab(chW.roofBuilder, q0, q1, 0.05f, baseH + (topH - baseH) * 0.48f, baseH + (topH - baseH) * 0.54f, railCol, railCol, true, heightFn);
            // Vertical iron pickets along span
            int pickets = std::max(2, static_cast<int>(std::round((len / spans) / 1.15f)));
            for (int p = 1; p < pickets; ++p) {
                float tp = static_cast<float>(p) / static_cast<float>(pickets);
                Vector2 pp{q0.x + (q1.x - q0.x) * tp, q0.y + (q1.y - q0.y) * tp};
                float gy = GetTerrainHeight(pp.x, pp.y);
                chW.roofBuilder.AddBox({pp.x, gy + (baseH + topH) * 0.5f, pp.y}, {0.07f, topH - baseH, 0.07f}, railCol);
            }
        }
        // Interval piers (including both endpoints)
        for (int k = 0; k <= spans; ++k) {
            float t = static_cast<float>(k) / static_cast<float>(spans);
            Vector2 pp{a.x + dx * t, a.y + dz * t};
            auto& chP = getChunk(pp.x, pp.y);
            float gy = GetTerrainHeight(pp.x, pp.y);
            chP.roofBuilder.AddBox({pp.x, gy + topH * 0.5f, pp.y}, {0.62f, topH + 0.35f, 0.62f}, pierCol);
            chP.roofBuilder.AddBox({pp.x, gy + topH + 0.22f, pp.y}, {0.78f, 0.18f, 0.78f}, capCol);
        }
    };

    auto emitHeritageGate = [&](Vector2 g0, Vector2 g1, float pillarH, Color pierCol, Color roofCol, Color goldCol) {
        auto& chG = getChunk((g0.x + g1.x) * 0.5f, (g0.y + g1.y) * 0.5f);
        for (Vector2 gp : {g0, g1}) {
            float gy = GetTerrainHeight(gp.x, gp.y);
            chG.roofBuilder.AddBox({gp.x, gy + pillarH * 0.5f, gp.y}, {1.25f, pillarH, 1.25f}, pierCol);
            chG.roofBuilder.AddBox({gp.x, gy + pillarH + 0.22f, gp.y}, {1.85f, 0.28f, 1.85f}, roofCol);
            chG.roofBuilder.AddBox({gp.x, gy + pillarH + 0.52f, gp.y}, {1.15f, 0.32f, 1.15f}, roofCol);
            chG.roofBuilder.AddBox({gp.x, gy + pillarH + 0.85f, gp.y}, {0.28f, 0.45f, 0.28f}, goldCol);
        }
        // Carved overhead wooden beam & pagoda crest spanning the open gate (tall enough for buses/taxis/sightlines)
        AddOrientedSlab(chG.roofBuilder, g0, g1, 0.38f, pillarH - 0.55f, pillarH + 0.05f, roofCol, goldCol, true, heightFn);
        AddOrientedSlab(chG.roofBuilder, g0, g1, 0.68f, pillarH + 0.05f, pillarH + 0.35f, pierCol, roofCol, true, heightFn);
    };

    // Nagpokhari Sacred Serpent Pond + Full Walled Heritage Compound (x=[-1160..-1100], z=[-2816..-2762], South Main Gate!)
    if (loadedFromOSM_ && HasLandmark("nagpokhari")) {
        const Vector2 np = GetLandmarkPos("nagpokhari");
        const float halfW = 22.0f; // 44m East-West
        const float halfH = 16.0f; // 32m North-South
        const Color pondWater{26, 98, 126, 255};
        const Color brickStep{164, 72, 52, 255};
        const Color brickDark{132, 54, 40, 255};
        const Color walkStone{184, 174, 158, 255};
        const Color parkGrass{76, 126, 62, 255};
        const Color railIron{38, 42, 48, 255};
        const Color stoneCoping{210, 202, 186, 255};
        const Color gateWood{92, 44, 28, 255};
        const Color gateGold{224, 182, 56, 255};
        auto& chNag = getChunk(np.x, np.y);

        auto emitRect = [&](TriBuilder& tb, float x0, float x1, float z0, float z1, float yAdd, Color col) {
            AddQuadFacing(tb,
                          {x0, GetTerrainHeight(x0, z0) + yAdd, z0},
                          {x1, GetTerrainHeight(x1, z0) + yAdd, z0},
                          {x1, GetTerrainHeight(x1, z1) + yAdd, z1},
                          {x0, GetTerrainHeight(x0, z1) + yAdd, z1},
                          {0.0f, 1.0f, 0.0f}, col);
        };
        // Compound landscaped park floor inside Nagpokhari Compound ([-1159..-1102] x [-2815..-2767])
        emitRect(chNag.roofBuilder, -1159.0f, -1102.0f, -2815.0f, -2767.0f, 0.11f, parkGrass);
        // Outer stone pedestrian promenade around Nagpokhari
        emitRect(chNag.roofBuilder, np.x - halfW - 4.2f, np.x + halfW + 4.2f, np.y - halfH - 4.2f, np.y + halfH + 4.2f, 0.16f, walkStone);
        // South ceremonial stone entry walkway connecting South Main Gate (-1130, -2767) to the pond promenade
        emitRect(chNag.roofBuilder, -1134.5f, -1125.5f, -2774.0f, -2766.0f, 0.17f, walkStone);
        // Stepped brick ghat ledges stepping down to the sacred water
        emitRect(chNag.roofBuilder, np.x - halfW - 1.5f, np.x + halfW + 1.5f, np.y - halfH - 1.5f, np.y + halfH + 1.5f, 0.22f, brickStep);
        emitRect(chNag.roofBuilder, np.x - halfW - 0.5f, np.x + halfW + 0.5f, np.y - halfH - 0.5f, np.y + halfH + 0.5f, 0.26f, brickDark);
        // Sparkling Nagpokhari sacred pond surface (10x10 subdivided animated water with stepped brick shoreline foam!)
        const int nx = 10, nz = 10;
        auto nagWaterCol = [&](float x, float z) -> Color {
            float dxEdge = std::min(x - (np.x - halfW), (np.x + halfW) - x);
            float dzEdge = std::min(z - (np.y - halfH), (np.y + halfH) - z);
            float depth = std::clamp(std::min(dxEdge, dzEdge) / 5.5f, 0.0f, 1.0f);
            return makeWaterColor(depth, false, 0.0f);
        };
        for (int ix = 0; ix < nx; ++ix) {
            for (int iz = 0; iz < nz; ++iz) {
                float x0 = np.x - halfW + (2.0f * halfW * ix) / nx;
                float x1 = np.x - halfW + (2.0f * halfW * (ix + 1)) / nx;
                float z0 = np.y - halfH + (2.0f * halfH * iz) / nz;
                float z1 = np.y - halfH + (2.0f * halfH * (iz + 1)) / nz;
                Vector3 v00{x0, GetBaseTerrainHeight(x0, z0) + 0.29f, z0};
                Vector3 v10{x1, GetBaseTerrainHeight(x1, z0) + 0.29f, z0};
                Vector3 v11{x1, GetBaseTerrainHeight(x1, z1) + 0.29f, z1};
                Vector3 v01{x0, GetBaseTerrainHeight(x0, z1) + 0.29f, z1};
                chNag.waterBuilder.AddQuadUVCol4(
                    v00, v01, v11, v10,
                    {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 0.0f},
                    {0.0f, 1.0f, 0.0f},
                    nagWaterCol(x0, z0), nagWaterCol(x0, z1), nagWaterCol(x1, z1), nagWaterCol(x1, z0));
            }
        }
        // Low inner railing around pond promenade
        const Vector2 innerC[4] = {
            {np.x - halfW - 4.0f, np.y - halfH - 4.0f},
            {np.x + halfW + 4.0f, np.y - halfH - 4.0f},
            {np.x + halfW + 4.0f, np.y + halfH + 4.0f},
            {np.x - halfW - 4.0f, np.y + halfH + 4.0f},
        };
        for (int e = 0; e < 4; ++e) {
            Vector2 a = innerC[e];
            Vector2 b = innerC[(e + 1) % 4];
            AddOrientedSlab(chNag.roofBuilder, a, b, 0.18f, 0.0f, 0.55f, brickStep, brickStep, true, heightFn);
            AddOrientedSlab(chNag.roofBuilder, a, b, 0.05f, 1.10f, 1.18f, railIron, railIron, true, heightFn);
        }
        // Outer Nagpokhari Heritage Compound Wall (2.6m brick + stone coping + wrought-iron top grille + South Main Gate!)
        const Vector2 nNW{-1159.0f, -2815.0f};
        const Vector2 nNE{-1102.0f, -2815.0f};
        const Vector2 nSE{-1102.0f, -2767.0f};
        const Vector2 nSW{-1159.0f, -2767.0f};
        const Vector2 ngL{-1134.0f, -2767.0f};
        const Vector2 ngR{-1126.0f, -2767.0f};
        emitCompoundWallRun(nNW, nNE, 1.35f, 2.60f, brickStep, stoneCoping, railIron, brickDark, stoneCoping, 10.0f);
        emitCompoundWallRun(nNE, nSE, 1.35f, 2.60f, brickStep, stoneCoping, railIron, brickDark, stoneCoping, 9.0f);
        emitCompoundWallRun(nNW, nSW, 1.35f, 2.60f, brickStep, stoneCoping, railIron, brickDark, stoneCoping, 9.0f);
        emitCompoundWallRun(nSW, ngL, 1.35f, 2.60f, brickStep, stoneCoping, railIron, brickDark, stoneCoping, 8.6f);
        emitCompoundWallRun(ngR, nSE, 1.35f, 2.60f, brickStep, stoneCoping, railIron, brickDark, stoneCoping, 8.6f);
        emitHeritageGate(ngL, ngR, 4.4f, brickDark, gateWood, gateGold);
    }

    // Kamalpokhari Embankment, Stepped Brick Ghats, Lotus Clusters + Full Walled Heritage Park Compound (East & West Gates!)
    if (loadedFromOSM_ && HasLandmark("kamalpokhari")) {
        const Vector2 kp = GetLandmarkPos("kamalpokhari");
        const Color brickRim{168, 76, 54, 255};
        const Color brickDark{132, 54, 40, 255};
        const Color stoneWalk{186, 178, 162, 255};
        const Color stoneCoping{212, 204, 188, 255};
        const Color railDark{40, 44, 50, 255};
        const Color lotusLeaf{46, 128, 62, 255};
        const Color gateWood{92, 44, 28, 255};
        const Color gateGold{224, 182, 56, 255};
        for (const auto& w : waters_) {
            if (w.points.size() < 4) continue;
            Vector2 wc{0.0f, 0.0f};
            for (const auto& pt : w.points) { wc.x += pt.x; wc.y += pt.y; }
            wc.x /= static_cast<float>(w.points.size());
            wc.y /= static_cast<float>(w.points.size());
            if (std::hypot(wc.x - kp.x, wc.y - kp.y) > 45.0f) continue;

            for (size_t i = 0; i < w.points.size(); ++i) {
                Vector2 a = w.points[i];
                Vector2 b = w.points[(i + 1) % w.points.size()];
                auto& chK = getChunk((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
                AddOrientedSlab(chK.roofBuilder, a, b, 1.65f, 0.0f, 0.42f, stoneWalk, stoneWalk, true, heightFn);
                AddOrientedSlab(chK.roofBuilder, a, b, 0.42f, 0.42f, 0.78f, brickRim, brickRim, true, heightFn);
                AddOrientedSlab(chK.roofBuilder, a, b, 0.05f, 1.25f, 1.33f, railDark, railDark, true, heightFn);
            }
            // Floating lotus-leaf clusters dotting Kamalpokhari around the central pavilion
            auto& chKC = getChunk(kp.x, kp.y);
            for (int li = 0; li < 18; ++li) {
                float ang = static_cast<float>(li) * (2.0f * PI / 18.0f);
                float rad = 16.0f + static_cast<float>((li * 11) % 24);
                Vector2 lp{kp.x + std::cos(ang) * rad, kp.y + std::sin(ang) * rad * 0.72f};
                float gy = GetBaseTerrainHeight(lp.x, lp.y) + 0.24f;
                chKC.roofBuilder.AddBox({lp.x, gy, lp.y}, {2.6f, 0.10f, 2.2f}, lotusLeaf);
            }
            break;
        }
        // Outer Kamalpokhari Heritage Park Compound Wall (2.4m brick base + dark iron grille + East & West Pagoda Entry Gates!)
        const Vector2 kSW{-1111.0f, -2436.0f};
        const Vector2 kNW{-1101.0f, -2525.0f};
        const Vector2 kNE{ -967.0f, -2508.0f};
        const Vector2 kSE{ -978.0f, -2419.0f};
        auto emitEdgeWithGate = [&](Vector2 a, Vector2 b, float halfGap) {
            Vector2 mid{(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
            float dx = b.x - a.x, dz = b.y - a.y;
            float len = std::max(0.01f, std::hypot(dx, dz));
            Vector2 g0{mid.x - (dx / len) * halfGap, mid.y - (dz / len) * halfGap};
            Vector2 g1{mid.x + (dx / len) * halfGap, mid.y + (dz / len) * halfGap};
            emitCompoundWallRun(a, g0, 1.20f, 2.40f, brickRim, stoneCoping, railDark, brickDark, stoneCoping, 11.0f);
            emitCompoundWallRun(g1, b, 1.20f, 2.40f, brickRim, stoneCoping, railDark, brickDark, stoneCoping, 11.0f);
            emitHeritageGate(g0, g1, 4.2f, brickDark, gateWood, gateGold);
        };
        emitEdgeWithGate(kSW, kNW, 4.0f); // West Entry Gate (~(-1106.0, -2480.5))
        emitCompoundWallRun(kNW, kNE, 1.20f, 2.40f, brickRim, stoneCoping, railDark, brickDark, stoneCoping, 12.0f);
        emitEdgeWithGate(kNE, kSE, 4.0f); // East Entry Gate (~(-972.5, -2463.5))
        emitCompoundWallRun(kSE, kSW, 1.20f, 2.40f, brickRim, stoneCoping, railDark, brickDark, stoneCoping, 12.0f);
    }

    // Kathmandu Fun Park Compound (x=[-1755..-1675], z=[-1445..-1382], seamlessly joined to North Entrance Arch at (-1715, -1445)!)
    if (loadedFromOSM_ && HasLandmark("fun_park")) {
        const Color fpFloorA{182, 174, 162, 255};
        const Color fpFloorB{168, 162, 152, 255};
        const Color fpWallCream{232, 218, 192, 255};
        const Color fpTrimTerra{196, 86, 56, 255};
        const Color fpRailBlue{46, 112, 186, 255};
        const Color fpPierCream{242, 232, 210, 255};
        // Tiled carnival plaza pavement inside Kathmandu Fun Park compound
        const int nx = 5, nz = 4;
        for (int ix = 0; ix < nx; ++ix) {
            for (int iz = 0; iz < nz; ++iz) {
                float x0 = -1755.0f + (80.0f * ix) / nx;
                float x1 = -1755.0f + (80.0f * (ix + 1)) / nx;
                float z0 = -1445.0f + (63.0f * iz) / nz;
                float z1 = -1445.0f + (63.0f * (iz + 1)) / nz;
                auto& chFP = getChunk((x0 + x1) * 0.5f, (z0 + z1) * 0.5f);
                AddQuadFacing(chFP.roofBuilder,
                              {x0, GetTerrainHeight(x0, z0) + 0.13f, z0},
                              {x1, GetTerrainHeight(x1, z0) + 0.13f, z0},
                              {x1, GetTerrainHeight(x1, z1) + 0.13f, z1},
                              {x0, GetTerrainHeight(x0, z1) + 0.13f, z1},
                              {0.0f, 1.0f, 0.0f}, ((ix + iz) % 2 == 0) ? fpFloorA : fpFloorB);
            }
        }
        // Festive 2.8m cream/terracotta wall + blue carnival steel top fence meeting the Entrance Arch pillars at (-1722.5/-1707.5, -1445)
        const Vector2 fNW{-1755.0f, -1445.0f};
        const Vector2 fNE{-1675.0f, -1445.0f};
        const Vector2 fSE{-1675.0f, -1382.0f};
        const Vector2 fSW{-1755.0f, -1382.0f};
        emitCompoundWallRun(fNW, {-1722.5f, -1445.0f}, 1.50f, 2.80f, fpWallCream, fpTrimTerra, fpRailBlue, fpPierCream, fpTrimTerra, 8.2f);
        emitCompoundWallRun({-1707.5f, -1445.0f}, fNE, 1.50f, 2.80f, fpWallCream, fpTrimTerra, fpRailBlue, fpPierCream, fpTrimTerra, 8.2f);
        emitCompoundWallRun(fNE, fSE, 1.50f, 2.80f, fpWallCream, fpTrimTerra, fpRailBlue, fpPierCream, fpTrimTerra, 10.5f);
        emitCompoundWallRun(fSE, fSW, 1.50f, 2.80f, fpWallCream, fpTrimTerra, fpRailBlue, fpPierCream, fpTrimTerra, 10.0f);
        emitCompoundWallRun(fSW, fNW, 1.50f, 2.80f, fpWallCream, fpTrimTerra, fpRailBlue, fpPierCream, fpTrimTerra, 10.5f);
    }

    // Central Kathmandu One-Way Ring (Sundhara -> Ratna Park -> Rani Pokhari -> Jamal -> Ghantaghar -> Bhrikutimandap -> Bhadrakali -> Sahid Gate -> Sundhara)
    // + Prithvi Path (Bhadrakali <-> Singha Durbar) + SW Kathmandu Corridors (Tripureshwor / Thapathali / Teku / Kalimati / Kuleshwor):
    // 1) Continuous paved junction aprons (at 0.254f, cleanly above per-road micro-stagger & strictly below zebra/arrows);
    // 2) Sleek black-and-yellow central divider strip along Prithvi Path between the two 6.8m carriageways;
    // 3) Exact polyline-sampled white directional arrows dead-center on every one-way carriageway!
    if (loadedFromOSM_) {
        const Color juncAsph{66, 68, 74, 255};
        const Vector2 ringJunctions[] = {
            {-2202.0f, -1298.3f}, // Sundhara
            {-2130.1f, -2025.5f}, // Bhotahity / Ratna Park NW
            {-2110.8f, -2225.4f}, // Rani Pokhari NW / Jamal turn
            {-2063.0f, -2244.9f}, // Jamal
            {-1880.9f, -2306.2f}, // Jamal NE -> Durbar Marg
            {-1930.3f, -1962.1f}, // Ghantaghar / Tri-Chandra / Bagbazar
            {-1907.5f, -1556.6f}, // Bhrikutimandap / Exhibition Rd
            {-1892.2f, -1277.2f}, // Bhadrakali SE (branch East to Singha Durbar or SW to Sahid Gate!)
            {-1806.4f, -1191.2f}, // Bhadrakali East / Prithvi Path merge
            {-1939.8f, -1211.4f}, // Bhadrakali SW / Sahid Gate approach
            {-2009.8f, -1226.0f}, // Sahid Gate East
            {-2083.8f, -1236.0f}, // Sahid Gate West
            {-2135.3f,  -610.0f}, // Tripureshwor Chowk (Dashrath Stadium!)
            {-1790.0f,  -286.0f}, // Thapathali Chowk (Tripureshwor <-> Maitighar!)
            {-3085.8f,  -762.5f}, // Teku Chowk
            {-3566.8f, -1115.0f}, // Kalimati Chowk (Split to Kuleshwor/Balkhu vs Kalanki!)
            {-3610.8f,  -271.1f}, // Kuleshwor
        };
        for (const Vector2& jc : ringJunctions) {
            auto& chJ = getChunk(jc.x, jc.y);
            const float rad = 12.0f;
            const int segs = 12;
            const float yc = GetTerrainHeight(jc.x, jc.y) + 0.254f;
            for (int k = 0; k < segs; ++k) {
                float a0 = static_cast<float>(k) * (2.0f * PI / segs);
                float a1 = static_cast<float>(k + 1) * (2.0f * PI / segs);
                Vector2 p0{jc.x + std::cos(a0) * rad, jc.y + std::sin(a0) * rad};
                Vector2 p1{jc.x + std::cos(a1) * rad, jc.y + std::sin(a1) * rad};
                Vector3 vc{jc.x, yc, jc.y};
                Vector3 v0{p0.x, GetTerrainHeight(p0.x, p0.y) + 0.254f, p0.y};
                Vector3 v1{p1.x, GetTerrainHeight(p1.x, p1.y) + 0.254f, p1.y};
                float cy = (v0.z - vc.z) * (v1.x - vc.x) - (v0.x - vc.x) * (v1.z - vc.z);
                if (cy >= 0.0f) {
                    chJ.roadBuilder.AddTri(vc, v0, v1, {0.0f, 1.0f, 0.0f}, juncAsph);
                } else {
                    chJ.roadBuilder.AddTri(vc, v1, v0, {0.0f, 1.0f, 0.0f}, juncAsph);
                }
            }
        }

        // Sleek low Kathmandu black-and-yellow central divider strip along Prithvi Path (Singha Durbar <-> Bhadrakali)
        {
            const Vector2 pStart{-1432.0f, -1119.3f};
            const Vector2 pEnd{-1736.0f, -1186.5f};
            const Color dYellow{238, 194, 42, 255};
            const Color dBlack{32, 34, 38, 255};
            const Color dTop{148, 150, 154, 255};
            const int pieces = 68;
            for (int k = 0; k < pieces; ++k) {
                float t0 = static_cast<float>(k) / static_cast<float>(pieces);
                float t1 = static_cast<float>(k + 1) / static_cast<float>(pieces);
                Vector2 a{pStart.x + (pEnd.x - pStart.x) * t0, pStart.y + (pEnd.y - pStart.y) * t0};
                Vector2 b{pStart.x + (pEnd.x - pStart.x) * t1, pStart.y + (pEnd.y - pStart.y) * t1};
                auto& chD = getChunk((a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f);
                AddOrientedSlab(chD.roadBuilder, a, b, 0.28f, 0.22f, 0.44f,
                                (k % 2 == 0) ? dYellow : dBlack, dTop, (k == 0 || k == pieces - 1), heightFn);
            }
        }

        const Color arrowWhite{244, 246, 248, 255};
        auto paintRoadArrow = [&](Vector2 pos, Vector2 dir) {
            float ln = std::hypot(dir.x, dir.y);
            if (ln < 1e-4f) return;
            float ux = dir.x / ln, uz = dir.y / ln;
            float nx = -uz, nz = ux;
            auto& chA = getChunk(pos.x, pos.y);
            // Arrow shaft (3.8m long, 0.62m wide)
            Vector2 s0{pos.x - ux * 2.1f - nx * 0.31f, pos.y - uz * 2.1f - nz * 0.31f};
            Vector2 s1{pos.x - ux * 2.1f + nx * 0.31f, pos.y - uz * 2.1f + nz * 0.31f};
            Vector2 s2{pos.x + ux * 1.5f + nx * 0.31f, pos.y + uz * 1.5f + nz * 0.31f};
            Vector2 s3{pos.x + ux * 1.5f - nx * 0.31f, pos.y + uz * 1.5f - nz * 0.31f};
            AddQuadFacing(chA.roadBuilder,
                          {s0.x, GetTerrainHeight(s0.x, s0.y) + 0.285f, s0.y},
                          {s1.x, GetTerrainHeight(s1.x, s1.y) + 0.285f, s1.y},
                          {s2.x, GetTerrainHeight(s2.x, s2.y) + 0.285f, s2.y},
                          {s3.x, GetTerrainHeight(s3.x, s3.y) + 0.285f, s3.y},
                          {0.0f, 1.0f, 0.0f}, arrowWhite);
            // Arrow triangular head
            Vector2 tip{pos.x + ux * 3.6f, pos.y + uz * 3.6f};
            Vector2 hL{pos.x + ux * 1.2f - nx * 1.28f, pos.y + uz * 1.2f - nz * 1.28f};
            Vector2 hR{pos.x + ux * 1.2f + nx * 1.28f, pos.y + uz * 1.2f + nz * 1.28f};
            Vector3 vTip{tip.x, GetTerrainHeight(tip.x, tip.y) + 0.286f, tip.y};
            Vector3 vL{hL.x, GetTerrainHeight(hL.x, hL.y) + 0.286f, hL.y};
            Vector3 vR{hR.x, GetTerrainHeight(hR.x, hR.y) + 0.286f, hR.y};
            // Ensure upward winding (+Y normal)
            float crossY = (vL.z - vTip.z) * (vR.x - vTip.x) - (vL.x - vTip.x) * (vR.z - vTip.z);
            if (crossY >= 0.0f) {
                chA.roadBuilder.AddTri(vTip, vL, vR, {0.0f, 1.0f, 0.0f}, arrowWhite);
            } else {
                chA.roadBuilder.AddTri(vTip, vR, vL, {0.0f, 1.0f, 0.0f}, arrowWhite);
            }
        };

        // Auto-sample crisp directional arrows directly from the actual OSM road polylines across the
        // entire Ratna Park / Rani Pokhari / Tundikhel one-way ring AND Prithvi Path (Singha Durbar <-> Bhadrakali)!
        for (const auto& r : roads_) {
            if (r.kind != "main" || r.oneWayDir == 0 || r.points.size() < 2) continue;
            bool inZone = true;
            float totalLen = 0.0f;
            for (size_t i = 0; i < r.points.size(); ++i) {
                const Vector2& pt = r.points[i];
                if (pt.x < -2235.0f || pt.x > -1400.0f || pt.y < -2325.0f || pt.y > -1104.0f) {
                    inZone = false;
                    break;
                }
                if (i + 1 < r.points.size()) {
                    totalLen += std::hypot(r.points[i + 1].x - pt.x, r.points[i + 1].y - pt.y);
                }
            }
            if (!inZone || totalLen < 42.0f) continue;

            int numArrows = std::max(1, std::min(3, static_cast<int>(totalLen / 82.0f)));
            for (int ai = 0; ai < numArrows; ++ai) {
                float targetS = totalLen * (static_cast<float>(ai) + 0.5f) / static_cast<float>(numArrows);
                float acc = 0.0f;
                for (size_t i = 0; i + 1 < r.points.size(); ++i) {
                    const Vector2& a = r.points[i];
                    const Vector2& b = r.points[i + 1];
                    float sl = std::hypot(b.x - a.x, b.y - a.y);
                    if (sl < 0.5f) continue;
                    if (acc + sl >= targetS || i + 2 == r.points.size()) {
                        float t = std::clamp((targetS - acc) / sl, 0.0f, 1.0f);
                        Vector2 p{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t};
                        float dirSign = static_cast<float>(r.oneWayDir);
                        paintRoadArrow(p, {(b.x - a.x) * dirSign, (b.y - a.y) * dirSign});
                        break;
                    }
                    acc += sl;
                }
            }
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

    // Phase 3A: Flush roads, footpaths, bridges, water & billboards to GPU VAOs and release their CPU buffers
    // BEFORE generating 58k+ building meshes so WASM/low-RAM peak heap stays tiny (~120 MB instead of >1 GB)!
    std::unordered_map<long long, CityChunk> stagedChunks;
    stagedChunks.reserve(chunkMap.size() + 256);
    for (auto& [key, data] : chunkMap) {
        CityChunk chunk;
        chunk.center = {(static_cast<float>(data.cx) + 0.5f) * kChunkSize,
                        (static_cast<float>(data.cz) + 0.5f) * kChunkSize};
        if (data.roadBuilder.TriangleCount() > 0) {
            chunk.roadModel = data.roadBuilder.FlushToModel(true, renderer);
            chunk.hasRoad = true;
        }
        if (data.sidewalkBuilder.TriangleCount() > 0) {
            chunk.sidewalkModel = data.sidewalkBuilder.FlushToModel(true, renderer);
            chunk.hasSidewalk = true;
        }
        if (data.billboardBuilder.TriangleCount() > 0) {
            chunk.billboardModel = data.billboardBuilder.FlushToModel(true, renderer);
            chunk.hasBillboard = true;
        }
        if (data.bridgeBuilder.TriangleCount() > 0) {
            chunk.bridgeModel = data.bridgeBuilder.FlushToModel(true, renderer, false);
            chunk.hasBridge = true;
        }
        if (data.waterBuilder.TriangleCount() > 0) {
            chunk.waterModel = data.waterBuilder.FlushToModel(true, renderer, true);
            chunk.hasWater = true;
        }
        stagedChunks.emplace(key, std::move(chunk));
    }

    // Bucket building indices by spatial chunk key (4-8 bytes per building!)
    std::unordered_map<long long, std::vector<size_t>> bldByChunk;
    for (size_t bi = 0; bi < buildings_.size(); ++bi) {
        const auto& b = buildings_[bi];
        if (b.footprint.size() < 3) continue;
        int cx = static_cast<int>(std::floor(b.center.x / kChunkSize));
        int cz = static_cast<int>(std::floor(b.center.y / kChunkSize));
        long long k = CellKey(cx, cz);
        if (stagedChunks.find(k) == stagedChunks.end()) {
            CityChunk chunk;
            chunk.center = {(static_cast<float>(cx) + 0.5f) * kChunkSize,
                            (static_cast<float>(cz) + 0.5f) * kChunkSize};
            stagedChunks.emplace(k, std::move(chunk));
        }
        bldByChunk[k].push_back(bi);
    }

    // Phase 3B: Build & flush wall/shop/roof meshes ONE CHUNK AT A TIME!
    chunks_.reserve(stagedChunks.size());
    for (auto& [chunkKey, stagedChunk] : stagedChunks) {
        ChunkBuildData localBuild;
        auto cmIt = chunkMap.find(chunkKey);
        ChunkBuildData& ch = (cmIt != chunkMap.end()) ? cmIt->second : localBuild;

        auto bldIt = bldByChunk.find(chunkKey);
        if (bldIt != bldByChunk.end()) {
            for (size_t bi : bldIt->second) {
                const auto& b = buildings_[bi];
                if (b.footprint.size() < 3) continue;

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

            // Ground-floor textured Nepali rolling shutters, commercial signboards & glazed shops (with baked ground-contact AO!)
            float shopU = std::max(0.25f, len / 10.5f);
            Color shopBotCol{182, 178, 172, 255};
            Color shopTopCol{236, 232, 226, 255};
            ch.shopBuilder.AddQuadUVCol4(
                {p0.x, baseY, p0.y},
                {p0.x, baseY + shopH, p0.y},
                {p1.x, baseY + shopH, p1.y},
                {p1.x, baseY, p1.y},
                {0.0f, 1.0f}, {0.0f, 0.0f}, {shopU, 0.0f}, {shopU, 1.0f},
                normal, shopBotCol, shopTopCol, shopTopCol, shopBotCol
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

            // Upper storeys with realistic weathered Kathmandu concrete/brick, recessed windows & baked vertical AO!
            if (h > shopH + 0.2f) {
                float uSpan = std::max(0.25f, len / 12.8f);
                float vSpan = std::max(0.25f, (h - shopH) / 12.8f);
                Color wallBotCol = ScaleColor(baseWall, 0.84f);
                Color wallTopCol = ScaleColor(baseWall, 1.03f);
                ch.wallBuilder.AddQuadUVCol4(
                    {p0.x, baseY + shopH, p0.y},
                    {p0.x, baseY + h, p0.y},
                    {p1.x, baseY + h, p1.y},
                    {p1.x, baseY + shopH, p1.y},
                    {0.0f, vSpan}, {0.0f, 0.0f}, {uSpan, 0.0f}, {uSpan, vSpan},
                    normal, wallBotCol, wallTopCol, wallTopCol, wallBotCol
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
        }

        // Flush this chunk's building geometry immediately to GPU VAOs and free CPU buffers
        if (ch.wallBuilder.TriangleCount() > 0) {
            stagedChunk.wallModel = ch.wallBuilder.FlushToModel(true, renderer);
            stagedChunk.hasWall = true;
        }
        if (ch.shopBuilder.TriangleCount() > 0) {
            stagedChunk.shopModel = ch.shopBuilder.FlushToModel(true, renderer);
            stagedChunk.hasShop = true;
        }
        if (ch.roofBuilder.TriangleCount() > 0) {
            stagedChunk.roofModel = ch.roofBuilder.FlushToModel(true, renderer);
            stagedChunk.hasRoof = true;
        }
        if (cmIt != chunkMap.end()) {
            chunkMap.erase(cmIt);
        }
        if (stagedChunk.hasRoad || stagedChunk.hasSidewalk || stagedChunk.hasWall || stagedChunk.hasShop ||
            stagedChunk.hasRoof || stagedChunk.hasBillboard || stagedChunk.hasBridge || stagedChunk.hasWater) {
            chunks_.push_back(std::move(stagedChunk));
        }
    }

    std::cout << "[CityMap] Built " << chunks_.size()
              << " frustum-culled 300m Ring Road chunks (roads + " << riverBridgeSegs
              << " river-bridge spans [" << majorArchBridges << " major tied-arch] + animated river/pond water + "
              << billboardCount << " billboards).\n";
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
        if (ch.hasBridge) DrawModel(ch.bridgeModel, {0, 0, 0}, 1.0f, WHITE);
    }

    auto castLandmarkId = [&](const Model& mdl, bool ok, const char* id, float scale, float yawDeg, float yBias = 0.14f) {
        if (!ok || !HasLandmark(id)) return;
        Vector2 pos = GetLandmarkPos(id);
        if (std::hypot(pos.x - focusPos.x, pos.y - focusPos.y) > 210.0f) return;
        float gy = GetTerrainHeight(pos.x, pos.y);
        DrawModelEx(mdl, {pos.x, gy + yBias, pos.y}, {0, 1, 0}, yawDeg, {scale, scale, scale}, WHITE);
    };

    castLandmarkId(assets.sansadBhawan, assets.hasSansadBhawan, "sansad_bhawan", 1.05f, -14.0f);
    castLandmarkId(assets.civilHospital, assets.hasCivilHospital, "civil_hospital", 1.0f, -15.0f);
    castLandmarkId(assets.maitigharMandala, assets.hasMaitigharMandala, "maitighar", 1.15f, 0.0f);
    castLandmarkId(assets.singhaDurbar, assets.hasSinghaDurbar, "singha_durbar", 1.05f, -101.47f);
    castLandmarkId(assets.narayanhitiPalace, assets.hasNarayanhitiPalace, "narayanhiti", 1.12f, -7.35f);
    castLandmarkId(assets.nagpokhariNaga, assets.hasNagpokhariNaga, "nagpokhari", 1.0f, 0.0f, 0.25f);
    castLandmarkId(assets.naxalBhagwati, assets.hasNaxalBhagwati, "naxal_bhagwati", 1.0f, 18.0f, 0.14f);
    castLandmarkId(assets.kamalpokhariPavilion, assets.hasKamalpokhariPavilion, "kamalpokhari", 1.25f, 0.0f, 0.12f);
    castLandmarkId(assets.kathmanduFunPark, assets.hasKathmanduFunPark, "fun_park", 1.0f, 180.0f, 0.12f);
    castLandmarkId(assets.shahidGate, assets.hasShahidGate, "shahid_gate", 1.0f, 12.0f, 0.18f);
    castLandmarkId(assets.dashrathStadium, assets.hasDashrathStadium, "dashrath_stadium", 1.0f, 16.1f, 0.14f);
    if (loadedFromOSM_ && assets.hasNaxalOfficeChiya && HasLandmark("naxal_bhagwati")) {
        Vector2 op = kNaxalOfficePos;
        if (std::hypot(op.x - focusPos.x, op.y - focusPos.y) <= 175.0f) {
            float gy = GetTerrainHeight(op.x, op.y);
            DrawModelEx(assets.naxalOfficeChiya, {op.x, gy + 0.12f, op.y}, {0, 1, 0}, kNaxalOfficeYawDeg, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }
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
    castLandmarkId(assets.liverpoolCollege, assets.hasLiverpoolCollege, "liverpool_college", 1.0f, -11.4f, 0.0f);
    castLandmarkId(assets.baneshworTrafficBooth, assets.hasBaneshworTrafficBooth, "baneshwor_chowk", 1.0f, -13.6f, 0.16f);
    castLandmarkId(assets.bijulibazarBridge, assets.hasBijulibazarBridge, "bijulibazar_bridge", 1.0f, -28.2f, -0.04f);
    castLandmarkId(assets.kalankiUnderpass, assets.hasKalankiUnderpass, "kalanki_underpass", 1.0f, -3.0f, 0.08f);
    castLandmarkId(assets.tiaTerminal, assets.hasTiaTerminal, "airport", 1.0f, -112.5f, -0.05f);

    if (HasLandmark("airport")) {
        const Vector2 tiaPos = GetLandmarkPos("airport");
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};
        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };
        auto castAt = [&](const Model& mdl, bool ok, Vector2 p, float yawDeg, float yBias = -0.05f, float maxD = 185.0f) {
            if (!ok) return;
            if (std::hypot(p.x - focusPos.x, p.y - focusPos.y) > maxD) return;
            float gy = GetTerrainHeight(p.x, p.y);
            DrawModelEx(mdl, {p.x, gy + yBias, p.y}, {0, 1, 0}, yawDeg, {1.0f, 1.0f, 1.0f}, WHITE);
        };
        castAt(assets.tiaDomesticTerminal, assets.hasTiaDomesticTerminal, rwyPt( 175.0f, -152.0f), -112.5f);
        castAt(assets.tiaCargoComplex,     assets.hasTiaCargoComplex,     rwyPt(-175.0f, -152.0f), -112.5f);
        castAt(assets.tiaHangar,           assets.hasTiaHangar,           rwyPt( 345.0f, -142.0f), -112.5f);
        castAt(assets.tiaHangar,           assets.hasTiaHangar,           rwyPt( 425.0f, -142.0f), -112.5f);
        castAt(assets.tiaFireStation,      assets.hasTiaFireStation,      rwyPt(-275.0f, -112.0f),   67.5f);
        castAt(assets.tiaParkingPlaza,     assets.hasTiaParkingPlaza,     {2135.0f, -974.0f},         0.0f);
        castAt(assets.tiaParkingPlaza,     assets.hasTiaParkingPlaza,     {2120.0f, -872.0f},       180.0f);

        if (assets.hasTiaNamasteGate) {
            const Vector2 ng{1952.0f, -928.1f};
            if (std::hypot(ng.x - focusPos.x, ng.y - focusPos.y) <= 185.0f) {
                float gy = std::min(GetTerrainHeight(ng.x, ng.y),
                                    std::min(GetTerrainHeight(ng.x, ng.y - 8.2f),
                                             GetTerrainHeight(ng.x, ng.y + 8.2f)));
                DrawModelEx(assets.tiaNamasteGate, {ng.x, gy - 0.06f, ng.y}, {0, 1, 0}, 91.13f, {1.0f, 1.0f, 1.0f}, WHITE);
            }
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

    if (loadedFromOSM_ && assets.hasBaneshworAkashePul) {
        for (const auto& ap : kCentralAkashePuls) {
            if (std::hypot(ap.pos.x - focusPos.x, ap.pos.y - focusPos.y) > 185.0f) continue;
            float yawRad = ap.yawDeg * DEG2RAD;
            float s = std::sin(yawRad), c = std::cos(yawRad);
            float pierZ = 19.0f * ap.zScale;
            float gy = std::min(GetTerrainHeight(ap.pos.x, ap.pos.y),
                                std::min(GetTerrainHeight(ap.pos.x + pierZ * s, ap.pos.y + pierZ * c),
                                         GetTerrainHeight(ap.pos.x - pierZ * s, ap.pos.y - pierZ * c)));
            DrawModelEx(assets.baneshworAkashePul, {ap.pos.x, gy - 0.05f, ap.pos.y},
                        {0, 1, 0}, ap.yawDeg, {0.72f, 0.86f, ap.zScale}, WHITE);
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
    if (assets.hasBusStand) {
        const float busSq = 95.0f * 95.0f;
        for (const auto& bs : busStands_) {
            float dx = bs.pos.x - focusPos.x;
            float dz = bs.pos.y - focusPos.y;
            if (dx * dx + dz * dz > busSq) continue;
            float gy = GetTerrainHeight(bs.pos.x, bs.pos.y);
            DrawModelEx(assets.busStand, {bs.pos.x, gy + 0.36f, bs.pos.y}, {0, 1, 0}, bs.yawDeg, {1, 1, 1}, WHITE);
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

    // 2. Chunked Worn Asphalt Roads + Medians + Zebras + BUS BAY Markings + Parks + TIA Runway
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

    // 2A. Raised 3D Interlocking-Paver Kathmandu Footpaths + Painted Yellow/Black Curbs!
    renderer.SetMaterialProps(0.84f, 0.14f, 0, false);
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasSidewalk) {
            if (assets.loaded && ch.sidewalkModel.materialCount > 0) {
                ch.sidewalkModel.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = assets.sidewalkTex;
            }
            DrawModel(ch.sidewalkModel, {0, 0, 0}, 1.0f, WHITE);
        }
    }

    // 2B. Dedicated Real-Time Animated River & Sacred Pond Water (flowing waves, reflections, caustics, foam & PCF shadows!)
    renderer.BindWaterShadowMap();
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasWater) {
            DrawModel(ch.waterModel, {0, 0, 0}, 1.0f, WHITE);
        }
    }

    // 2C. Elevated 3D Architectural River Bridges (box-girders, cutwater piers, open steel balustrades, tied arches & glowing lamps!)
    bool bridgeEmissive = !loadShedding && (renderer.GetNightFactor() > 0.16f);
    renderer.SetMaterialProps(0.46f, 0.36f, 0, bridgeEmissive);
    for (size_t idx : visibleChunks) {
        auto& ch = chunks_[idx];
        if (ch.hasBridge) {
            DrawModel(ch.bridgeModel, {0, 0, 0}, 1.0f, WHITE);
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
        if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -135.0f) return;
        float gy = GetTerrainHeight(pos.x, pos.y);
        DrawModelEx(mdl, {pos.x, gy + yBias, pos.y}, {0, 1, 0}, yawDeg, {scale, scale, scale}, WHITE);
    };

    drawLandmarkId(assets.sansadBhawan, assets.hasSansadBhawan, "sansad_bhawan", 1.05f, -14.0f, 750.0f);
    drawLandmarkId(assets.civilHospital, assets.hasCivilHospital, "civil_hospital", 1.0f, -15.0f);
    drawLandmarkId(assets.maitigharMandala, assets.hasMaitigharMandala, "maitighar", 1.15f, 0.0f);
    drawLandmarkId(assets.singhaDurbar, assets.hasSinghaDurbar, "singha_durbar", 1.05f, -101.47f, 980.0f);
    drawLandmarkId(assets.narayanhitiPalace, assets.hasNarayanhitiPalace, "narayanhiti", 1.12f, -7.35f, 1150.0f);
    drawLandmarkId(assets.nagpokhariNaga, assets.hasNagpokhariNaga, "nagpokhari", 1.0f, 0.0f, 560.0f, 0.25f);
    drawLandmarkId(assets.naxalBhagwati, assets.hasNaxalBhagwati, "naxal_bhagwati", 1.0f, 18.0f, 620.0f, 0.14f);
    drawLandmarkId(assets.kamalpokhariPavilion, assets.hasKamalpokhariPavilion, "kamalpokhari", 1.25f, 0.0f, 660.0f, 0.12f);
    drawLandmarkId(assets.kathmanduFunPark, assets.hasKathmanduFunPark, "fun_park", 1.0f, 180.0f, 780.0f, 0.12f);
    drawLandmarkId(assets.shahidGate, assets.hasShahidGate, "shahid_gate", 1.0f, 12.0f, 780.0f, 0.18f);
    drawLandmarkId(assets.dashrathStadium, assets.hasDashrathStadium, "dashrath_stadium", 1.0f, 16.1f, 1150.0f, 0.14f);
    // Unmarked discoverable Naxal Kumari Marg 1 office & Chiya O'Clock cafe block (intentionally no HUD/minimap marker!)
    if (loadedFromOSM_ && assets.hasNaxalOfficeChiya && HasLandmark("naxal_bhagwati")) {
        Vector2 op = kNaxalOfficePos;
        float dx = op.x - focusPos.x, dz = op.y - focusPos.y;
        if (dx * dx + dz * dz <= 540.0f * 540.0f && (!useFrustum || (dx * camFwdXZ.x + dz * camFwdXZ.y) >= -75.0f)) {
            float gy = GetTerrainHeight(op.x, op.y);
            DrawModelEx(assets.naxalOfficeChiya, {op.x, gy + 0.12f, op.y}, {0, 1, 0}, kNaxalOfficeYawDeg, {1.0f, 1.0f, 1.0f}, WHITE);
        }
    }
    // Narayanhiti South Main Gate twin sentry guard booths
    if (loadedFromOSM_ && assets.hasSansadGuardBooth && !narayanhitiCompound_.empty()) {
        for (Vector2 bp : {Vector2{-1779.2f, -2761.0f}, Vector2{-1756.8f, -2758.2f}}) {
            float dx = bp.x - focusPos.x, dz = bp.y - focusPos.y;
            if (dx * dx + dz * dz <= 420.0f * 420.0f) {
                float gy = GetTerrainHeight(bp.x, bp.y);
                DrawModelEx(assets.sansadGuardBooth, {bp.x, gy + 0.08f, bp.y}, {0, 1, 0}, -7.35f, {1.0f, 1.0f, 1.0f}, WHITE);
            }
        }
    }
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
    drawLandmarkId(assets.liverpoolCollege, assets.hasLiverpoolCollege, "liverpool_college", 1.0f, -11.4f, 820.0f, 0.0f);
    drawLandmarkId(assets.baneshworTrafficBooth, assets.hasBaneshworTrafficBooth, "baneshwor_chowk", 1.0f, -13.6f, 440.0f, 0.16f);
    drawLandmarkId(assets.bijulibazarBridge, assets.hasBijulibazarBridge, "bijulibazar_bridge", 1.0f, -28.2f, 750.0f, -0.04f);
    drawLandmarkId(assets.kalankiUnderpass, assets.hasKalankiUnderpass, "kalanki_underpass", 1.0f, -3.0f, 780.0f, 0.08f);
    drawLandmarkId(assets.tiaTerminal, assets.hasTiaTerminal, "airport", 1.0f, -112.5f, 1200.0f, -0.05f);

    // Expanded Tribhuvan International Airport (TIA) Complex: Domestic Terminal, Air Cargo & Customs,
    // Nepal Airlines & VIP Maintenance Hangars, ARFF Fire Station, Multi-Storey Parking Plazas & Gate Guard Booths!
    if (HasLandmark("airport")) {
        const Vector2 tiaPos = GetLandmarkPos("airport");
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};
        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };
        auto drawTiaBldg = [&](const Model& mdl, bool ok, Vector2 p, float yawDeg, float cullR = 1200.0f, float yBias = -0.05f) {
            if (!ok) return;
            float dx = p.x - focusPos.x, dz = p.y - focusPos.y;
            if (dx * dx + dz * dz > cullR * cullR) return;
            if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -110.0f) return;
            float gy = GetTerrainHeight(p.x, p.y);
            DrawModelEx(mdl, {p.x, gy + yBias, p.y}, {0, 1, 0}, yawDeg, {1.0f, 1.0f, 1.0f}, WHITE);
        };

        drawTiaBldg(assets.tiaDomesticTerminal, assets.hasTiaDomesticTerminal, rwyPt( 175.0f, -152.0f), -112.5f, 1300.0f);
        drawTiaBldg(assets.tiaCargoComplex,     assets.hasTiaCargoComplex,     rwyPt(-175.0f, -152.0f), -112.5f, 1300.0f);
        drawTiaBldg(assets.tiaHangar,           assets.hasTiaHangar,           rwyPt( 345.0f, -142.0f), -112.5f, 1350.0f);
        drawTiaBldg(assets.tiaHangar,           assets.hasTiaHangar,           rwyPt( 425.0f, -142.0f), -112.5f, 1350.0f);
        drawTiaBldg(assets.tiaFireStation,      assets.hasTiaFireStation,      rwyPt(-275.0f, -112.0f),   67.5f, 1250.0f);
        drawTiaBldg(assets.tiaParkingPlaza,     assets.hasTiaParkingPlaza,     {2135.0f, -974.0f},         0.0f, 1150.0f);
        drawTiaBldg(assets.tiaParkingPlaza,     assets.hasTiaParkingPlaza,     {2120.0f, -872.0f},       180.0f, 1150.0f);

        // Airport Police / Nepal Army Security Guard Booths flanking Golden Namaste Gate & Domestic Entry!
        if (assets.hasSansadGuardBooth) {
            drawTiaBldg(assets.sansadGuardBooth, true, {1966.0f, -918.5f},  -90.0f, 520.0f, 0.08f);
            drawTiaBldg(assets.sansadGuardBooth, true, {1966.0f, -937.5f},   90.0f, 520.0f, 0.08f);
            drawTiaBldg(assets.sansadGuardBooth, true, rwyPt(132.0f, -171.0f), -112.5f, 520.0f, 0.08f);
        }

        // Iconic Tribhuvan International Airport Golden Namaste Gate spanning TIA Airport Access Boulevard!
        if (assets.hasTiaNamasteGate) {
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

    // Central Kathmandu Akashe Puls (Sundhara/KTM Mall, RNAC/New Road Gate, Mahankal, Bir Hospital,
    // Bhotahity/Ratna Park, Shanti Batika, Rani Pokhari, Jamal, Ghantaghar/Tri-Chandra, Bhrikutimandap, Bhadrakali & Prithvi Path!)
    if (loadedFromOSM_ && assets.hasBaneshworAkashePul) {
        for (const auto& ap : kCentralAkashePuls) {
            float dx = ap.pos.x - focusPos.x;
            float dz = ap.pos.y - focusPos.y;
            if (dx * dx + dz * dz > 680.0f * 680.0f) continue;
            if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -85.0f) continue;
            float yawRad = ap.yawDeg * DEG2RAD;
            float s = std::sin(yawRad), c = std::cos(yawRad);
            float pierZ = 19.0f * ap.zScale;
            float gy = std::min(GetTerrainHeight(ap.pos.x, ap.pos.y),
                                std::min(GetTerrainHeight(ap.pos.x + pierZ * s, ap.pos.y + pierZ * c),
                                         GetTerrainHeight(ap.pos.x - pierZ * s, ap.pos.y - pierZ * c)));
            DrawModelEx(assets.baneshworAkashePul, {ap.pos.x, gy - 0.05f, ap.pos.y},
                        {0, 1, 0}, ap.yawDeg, {0.72f, 0.86f, ap.zScale}, WHITE);
        }
    }

    // TIA Crowded Aircraft Fleet: 5 Parked International Jetliners + 6 Domestic Commuter Turboprops + Helipad Helicopter + Live Landing Jet!
    if (assets.hasNepalPlane && HasLandmark("airport")) {
        const Vector2 tiaPos = GetLandmarkPos("airport");
        const float rux = 0.382f, ruz = -0.924f;
        const float rnx = 0.924f, rnz = 0.382f;
        const Vector2 rwyMid{tiaPos.x + rnx * 145.0f, tiaPos.y + rnz * 145.0f};
        auto rwyPt = [&](float s, float lat) -> Vector2 {
            return {rwyMid.x + rux * s + rnx * lat, rwyMid.y + ruz * s + rnz * lat};
        };

        // 5 Parked International Jetliners across Cargo & International Terminal Aprons!
        const struct { float s; float lat; float yaw; float sc; } kParkedJets[5] = {
            {-148.0f, -92.0f,  67.5f, 0.96f},
            { -74.0f, -90.0f,  67.5f, 1.00f},
            { -16.0f, -90.0f,  67.5f, 1.02f},
            {  38.0f, -90.0f,  67.5f, 1.00f},
            {  88.0f, -92.0f,  58.0f, 0.96f},
        };
        for (const auto& pj : kParkedJets) {
            Vector2 pp = rwyPt(pj.s, pj.lat);
            if (std::hypot(pp.x - focusPos.x, pp.y - focusPos.y) <= 1250.0f) {
                float gy = GetTerrainHeight(pp.x, pp.y);
                DrawModelEx(assets.nepalPlane, {pp.x, gy + 0.25f, pp.y}, {0, 1, 0}, pj.yaw, {pj.sc, pj.sc, pj.sc}, WHITE);
            }
        }

        // 6 Parked Nepali Domestic Twin-Turboprop Commuter Planes lined up wingtip-to-wingtip on the Domestic Apron!
        if (assets.hasDomesticPlane) {
            const struct { float s; float lat; float yaw; } kDomPlanes[6] = {
                {138.0f, -98.0f, 67.5f},
                {164.0f, -98.0f, 67.5f},
                {190.0f, -98.0f, 67.5f},
                {216.0f, -98.0f, 54.0f},
                {244.0f, -98.0f, 67.5f},
                {272.0f, -98.0f, 75.0f},
            };
            for (const auto& dp : kDomPlanes) {
                Vector2 pp = rwyPt(dp.s, dp.lat);
                if (std::hypot(pp.x - focusPos.x, pp.y - focusPos.y) <= 1250.0f) {
                    float gy = GetTerrainHeight(pp.x, pp.y);
                    DrawModelEx(assets.domesticPlane, {pp.x, gy + 0.25f, pp.y}, {0, 1, 0}, dp.yaw, {1.0f, 1.0f, 1.0f}, WHITE);
                }
            }
        }

        // 1 Parked Everest / Mountain Charter Helicopter on the TIA Helipad!
        if (assets.hasTiaHelicopter) {
            Vector2 hp = rwyPt(296.0f, -162.0f);
            if (std::hypot(hp.x - focusPos.x, hp.y - focusPos.y) <= 1050.0f) {
                float gy = GetTerrainHeight(hp.x, hp.y);
                DrawModelEx(assets.tiaHelicopter, {hp.x, gy + 0.30f, hp.y}, {0, 1, 0}, 38.0f, {1.0f, 1.0f, 1.0f}, WHITE);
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

        // TIA Runway 02 Live Aviation Lighting: PAPI (2 White / 2 Red on-glideslope), Edge Lights, Apron Floodlights & Windsock
        if (std::hypot(rwyMid.x - focusPos.x, rwyMid.y - focusPos.y) <= 1150.0f) {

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
            // 4. High-Mast Apron Floodlight Banks illuminating International, Domestic & Cargo Ramps!
            for (float flS : {-200.0f, -110.0f, -20.0f, 70.0f, 155.0f, 235.0f, 315.0f, 410.0f}) {
                Vector2 fl = rwyPt(flS, -130.0f);
                float dx = fl.x - focusPos.x, dz = fl.y - focusPos.y;
                if (dx * dx + dz * dz > 850.0f * 850.0f) continue;
                float gy = GetTerrainHeight(fl.x, fl.y);
                DrawSphere({fl.x + rnx * 0.5f, gy + 22.0f, fl.y + rnz * 0.5f}, 0.85f, Color{255, 248, 226, 255});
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

    // 6B. Kathmandu Roadside Pratikshalaya Bus Stands (shelters sitting squarely on raised footpaths!)
    if (assets.hasBusStand && !busStands_.empty()) {
        renderer.SetMaterialProps(0.42f, 0.36f, 0, lampsLit);
        const float busR = (quality >= 1) ? 210.0f : 155.0f;
        const float busDrawDistSq = busR * busR;
        for (const auto& bs : busStands_) {
            float dx = bs.pos.x - focusPos.x;
            float dz = bs.pos.y - focusPos.y;
            if (dx * dx + dz * dz > busDrawDistSq) continue;
            if (useFrustum && (dx * camFwdXZ.x + dz * camFwdXZ.y) < -28.0f) continue;
            float gy = GetTerrainHeight(bs.pos.x, bs.pos.y);
            DrawModelEx(assets.busStand, {bs.pos.x, gy + 0.36f, bs.pos.y}, {0, 1, 0}, bs.yawDeg, {1, 1, 1}, WHITE);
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

bool CityMap::ResolveCircleCollision(Vector2& pos, float radius, Vector2* outNormal, bool onFlyover) const {
    bool collided = false;
    Vector2 startPos = pos;

    // 0. 2-Level Gwarko Chowk Flyover Physics (Concrete Jersey Barriers ON Flyover vs MSE Ramp Walls & Piers UNDERNEATH!)
    if (gwarkoFlyover_.enabled) {
        float dx = pos.x - gwarkoFlyover_.center.x;
        float dz = pos.y - gwarkoFlyover_.center.y;
        float s = dx * gwarkoFlyover_.dir.x + dz * gwarkoFlyover_.dir.y;
        float nx = -gwarkoFlyover_.dir.y;
        float nz = gwarkoFlyover_.dir.x;
        float curveLat = GwarkoCurveLat(s);
        float lat = (dx * nx + dz * nz) - curveLat;
        float absS = std::abs(s);
        float maxS = gwarkoFlyover_.halfDeckLen + gwarkoFlyover_.rampLen;

        if (onFlyover) {
            // Driving ON the elevated Gwarko Flyover: keep vehicle safely inside concrete Jersey crash barriers!
            if (absS < maxS + 1.5f) {
                float maxLat = std::max(1.0f, gwarkoFlyover_.halfWidth - 0.25f - radius);
                if (std::abs(lat) > maxLat) {
                    float clampedLat = std::clamp(lat, -maxLat, maxLat);
                    float pushLat = clampedLat - lat;
                    pos.x += nx * pushLat;
                    pos.y += nz * pushLat;
                    collided = true;
                }
            }
            // When elevated above ground-level crossroad & ramps, skip ground-level buildings/water/medians!
            if (GetFlyoverDeckLift(pos.x, pos.y) > 1.25f) {
                if (outNormal) {
                    if (collided) {
                        float pdx = pos.x - startPos.x, pdz = pos.y - startPos.y;
                        float plen = std::hypot(pdx, pdz);
                        *outNormal = (plen > 1e-5f) ? Vector2{pdx / plen, pdz / plen} : Vector2{0.0f, 0.0f};
                    } else {
                        *outNormal = {0.0f, 0.0f};
                    }
                }
                return collided;
            }
        } else {
            // Driving at GROUND LEVEL around/under Gwarko Chowk Flyover:
            // A) Solid MSE Retaining Wall Ramps (both sides: s in [halfDeck+0.8 .. maxS-5.0]) keep service lanes separate!
            if (absS >= gwarkoFlyover_.halfDeckLen + 0.8f && absS <= maxS - 5.0f) {
                float wallHalfW = gwarkoFlyover_.halfWidth + 0.35f + radius;
                if (std::abs(lat) < wallHalfW) {
                    // Push cleanly outward to the nearest ground-level service lane or away from abutment headwall
                    float distToAbutment = absS - (gwarkoFlyover_.halfDeckLen + 0.8f);
                    float distToSide = wallHalfW - std::abs(lat);
                    if (distToAbutment < distToSide && distToAbutment < 2.2f) {
                        float sSign = (s >= 0.0f) ? -1.0f : 1.0f;
                        float pushS = distToAbutment + 0.05f;
                        pos.x += gwarkoFlyover_.dir.x * sSign * pushS;
                        pos.y += gwarkoFlyover_.dir.y * sSign * pushS;
                    } else {
                        float latSign = (lat >= 0.0f) ? 1.0f : -1.0f;
                        float pushLat = latSign * wallHalfW - lat;
                        pos.x += nx * pushLat;
                        pos.y += nz * pushLat;
                    }
                    collided = true;
                }
            }
            // B) Twin Concrete Hammerhead Abutment Pier Columns at s = +/-halfDeckLen (keeps 40m crossroad wide open!)
            if (std::abs(absS - gwarkoFlyover_.halfDeckLen) < 3.5f) {
                for (float endS : {-gwarkoFlyover_.halfDeckLen, gwarkoFlyover_.halfDeckLen}) {
                    for (float pLat : {-5.2f, 0.0f, 5.2f}) {
                        Vector2 pp = GwarkoPoint(endS, pLat);
                        float pdx = pos.x - pp.x;
                        float pdz = pos.y - pp.y;
                        float minD = 0.95f + radius;
                        float dSq = pdx * pdx + pdz * pdz;
                        if (dSq < minD * minD && dSq > 1e-5f) {
                            float d = std::sqrt(dSq);
                            pos.x = pp.x + (pdx / d) * minD;
                            pos.y = pp.y + (pdz / d) * minD;
                            collided = true;
                        }
                    }
                }
            }
        }
    }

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
        float minD = sw.halfW + radius;
        if (pos.x + minD < std::min(sw.a.x, sw.b.x) || pos.x - minD > std::max(sw.a.x, sw.b.x) ||
            pos.y + minD < std::min(sw.a.y, sw.b.y) || pos.y - minD > std::max(sw.a.y, sw.b.y)) {
            continue;
        }
        Vector2 cp = ClosestPointOnSegment(pos, sw.a, sw.b);
        float dx = pos.x - cp.x;
        float dz = pos.y - cp.y;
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
        static thread_local std::vector<int> checkedMed;
        checkedMed.clear();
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

    // 1C. River Bridge Parapet Guardrails (when ON a bridge deck) & Airtight Water-Bank / Pond Walls (when OFF bridges)!
    const bool onBridge = IsPointOnBridgeDeck(pos, 1.15f);
    if (onBridge && !bridgeGrid_.empty()) {
        int bcx = static_cast<int>(std::floor(pos.x / kCellSize));
        int bcz = static_cast<int>(std::floor(pos.y / kCellSize));
        auto bit = bridgeGrid_.find(CellKey(bcx, bcz));
        if (bit != bridgeGrid_.end()) {
            for (int idx : bit->second) {
                const auto& sp = bridgeSpans_[idx];
                float dx = pos.x - sp.center.x;
                float dz = pos.y - sp.center.y;
                float along = std::abs(dx * sp.dir.x + dz * sp.dir.y);
                if (along > sp.halfDeckLen + 1.2f) continue;
                float nx = -sp.dir.y;
                float nz = sp.dir.x;
                float lat = dx * nx + dz * nz;
                int sideIdx = (lat < 0.0f) ? 0 : 1;
                if (!sp.openSide[sideIdx]) continue;
                float maxLat = std::max(0.8f, sp.halfWidth + 0.25f - radius);
                if (std::abs(lat) > maxLat && std::abs(lat) < sp.halfWidth + 2.4f) {
                    float clamped = (lat < 0.0f) ? -maxLat : maxLat;
                    float push = clamped - lat;
                    pos.x += nx * push;
                    pos.y += nz * push;
                    collided = true;
                }
            }
        }
    } else if (!waterEdgeGrid_.empty()) {
        // Not on a bridge deck: solid river embankments & sacred pond walls strictly block entry into water!
        const bool insideWater = IsPointInWater(pos, 0.0f);
        const float minD = radius + 0.42f;
        const float minDSq = minD * minD;
        int wMinCX, wMaxCX, wMinCZ, wMaxCZ;
        if (insideWater) {
            int wcx = static_cast<int>(std::floor(pos.x / kCellSize));
            int wcz = static_cast<int>(std::floor(pos.y / kCellSize));
            wMinCX = wcx - 2; wMaxCX = wcx + 2;
            wMinCZ = wcz - 2; wMaxCZ = wcz + 2;
        } else {
            // waterEdgeGrid_ already inserts edges with 2.0m padding, so only query cells within max(0, minD - 1.5m)
            float extra = std::max(0.0f, minD - 1.5f);
            wMinCX = static_cast<int>(std::floor((pos.x - extra) / kCellSize));
            wMaxCX = static_cast<int>(std::floor((pos.x + extra) / kCellSize));
            wMinCZ = static_cast<int>(std::floor((pos.y - extra) / kCellSize));
            wMaxCZ = static_cast<int>(std::floor((pos.y + extra) / kCellSize));
        }

        float bestDistSq = std::numeric_limits<float>::max();
        Vector2 bestCp = pos;
        Vector2 bestOutN{0.0f, 1.0f};
        bool foundEdge = false;

        static thread_local std::vector<int> checkedW;
        checkedW.clear();
        for (int wcx = wMinCX; wcx <= wMaxCX; ++wcx) {
            for (int wcz = wMinCZ; wcz <= wMaxCZ; ++wcz) {
                auto wit = waterEdgeGrid_.find(CellKey(wcx, wcz));
                if (wit == waterEdgeGrid_.end()) continue;
                for (int eIdx : wit->second) {
                    if (std::find(checkedW.begin(), checkedW.end(), eIdx) != checkedW.end()) continue;
                    checkedW.push_back(eIdx);
                    const auto& e = waterEdges_[eIdx];
                    Vector2 cp = ClosestPointOnSegment(pos, e.a, e.b);
                    float dx = pos.x - cp.x;
                    float dz = pos.y - cp.y;
                    float dSq = dx * dx + dz * dz;
                    if (!insideWater) {
                        if (dSq >= minDSq) continue;
                        if (IsPointOnBridgeDeck(cp, 1.25f)) continue;
                        float sideDot = dx * e.outNorm.x + dz * e.outNorm.y;
                        if (sideDot <= minD) {
                            float push = minD - sideDot;
                            pos.x += e.outNorm.x * push;
                            pos.y += e.outNorm.y * push;
                            collided = true;
                        }
                    } else {
                        if (dSq >= bestDistSq) continue;
                        if (IsPointOnBridgeDeck(cp, 1.25f)) continue;
                        bestDistSq = dSq;
                        bestCp = cp;
                        bestOutN = e.outNorm;
                        foundEdge = true;
                    }
                }
            }
        }
        if (insideWater) {
            if (foundEdge) {
                pos.x = bestCp.x + bestOutN.x * (radius + 0.65f);
                pos.y = bestCp.y + bestOutN.y * (radius + 0.65f);
            } else {
                Vector2 dryRoad = FindNearestRoadPoint(pos, true);
                pos = dryRoad;
            }
            collided = true;
        }
    }

    // 2. Spatial-grid OSM building polygons
    int minCX = static_cast<int>(std::floor((pos.x - radius - 2.0f) / kCellSize));
    int maxCX = static_cast<int>(std::floor((pos.x + radius + 2.0f) / kCellSize));
    int minCZ = static_cast<int>(std::floor((pos.y - radius - 2.0f) / kCellSize));
    int maxCZ = static_cast<int>(std::floor((pos.y + radius + 2.0f) / kCellSize));

    static thread_local std::vector<int> checked;
    checked.clear();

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
                                          Vector2& outNormal, bool onFlyover) const {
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
            if (ResolveCircleCollision(probe, hullR, nullptr, onFlyover)) {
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

void CityMap::QueryRoadsInRadius(const Vector2& center, float radius, std::vector<int>& outRoadIndices) const {
    outRoadIndices.clear();
    if (roads_.empty()) return;

    static thread_local std::vector<unsigned int> visitStamp;
    static thread_local unsigned int curStamp = 1;
    if (visitStamp.size() < roads_.size()) {
        visitStamp.assign(roads_.size(), 0);
    }
    ++curStamp;
    if (curStamp == 0) {
        std::fill(visitStamp.begin(), visitStamp.end(), 0);
        curStamp = 1;
    }

    int minCX = static_cast<int>(std::floor((center.x - radius) / kMinimapCellSize));
    int maxCX = static_cast<int>(std::floor((center.x + radius) / kMinimapCellSize));
    int minCZ = static_cast<int>(std::floor((center.y - radius) / kMinimapCellSize));
    int maxCZ = static_cast<int>(std::floor((center.y + radius) / kMinimapCellSize));

    for (int cx = minCX; cx <= maxCX; ++cx) {
        for (int cz = minCZ; cz <= maxCZ; ++cz) {
            auto it = minimapRoadGrid_.find(CellKey(cx, cz));
            if (it == minimapRoadGrid_.end()) continue;
            for (int rIdx : it->second) {
                if (visitStamp[rIdx] != curStamp) {
                    visitStamp[rIdx] = curStamp;
                    outRoadIndices.push_back(rIdx);
                }
            }
        }
    }
}

Vector2 CityMap::FindNearestRoadPoint(const Vector2& target, bool preferWideRoad) const {
    float bestDistSq = std::numeric_limits<float>::max();
    Vector2 bestPt = target;

    // Fast path: expanding spatial-grid search in roadGrid_ (100m, then 300m)
    if (!roadGrid_.empty()) {
        const int tcx = static_cast<int>(std::floor(target.x / kCellSize));
        const int tcz = static_cast<int>(std::floor(target.y / kCellSize));
        for (int ring : {4, 12}) {
            for (int ox = -ring; ox <= ring; ++ox) {
                for (int oz = -ring; oz <= ring; ++oz) {
                    auto it = roadGrid_.find(CellKey(tcx + ox, tcz + oz));
                    if (it == roadGrid_.end()) continue;
                    for (int segIdx : it->second) {
                        const RoadSeg& seg = roadSegs_[segIdx];
                        if (preferWideRoad && !seg.isWide) continue;
                        Vector2 cp = ClosestPointOnSegment(target, seg.a, seg.b);
                        float dx = cp.x - target.x;
                        float dz = cp.y - target.y;
                        float dSq = dx * dx + dz * dz;
                        if (dSq >= bestDistSq) continue;
                        if (IsPointInWater(cp, 0.4f)) continue;
                        bestDistSq = dSq;
                        bestPt = cp;
                    }
                }
            }
            // Only accept early ring if best point is strictly closer than the ring's outer boundary
            float maxSafeR = static_cast<float>(ring - 1) * kCellSize;
            if (bestDistSq < maxSafeR * maxSafeR) {
                return bestPt;
            }
        }
        if (bestDistSq < 1e16f) {
            return bestPt;
        }
    }

    // Fallback full scan (only if target is >300m from every road in the city)
    for (const auto& r : roads_) {
        bool isWide = (r.kind == "main" || r.kind == "secondary" || r.kind == "residential");
        if (preferWideRoad && !isWide) continue;

        for (size_t i = 0; i + 1 < r.points.size(); ++i) {
            Vector2 cp = ClosestPointOnSegment(target, r.points[i], r.points[i + 1]);
            float dx = cp.x - target.x;
            float dz = cp.y - target.y;
            float dSq = dx * dx + dz * dz;
            if (dSq >= bestDistSq) continue;
            if (IsPointInWater(cp, 0.4f)) continue;
            bestDistSq = dSq;
            bestPt = cp;
        }
    }

    if (bestDistSq > 1e16f && preferWideRoad) {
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
