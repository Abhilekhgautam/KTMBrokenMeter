#include "assets.hpp"

#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <vector>

namespace {

inline Matrix ComposeTRSMatrix(const Transform& t) {
    Matrix mS = MatrixScale(t.scale.x, t.scale.y, t.scale.z);
    Matrix mR = QuaternionToMatrix(t.rotation);
    Matrix mT = MatrixTranslate(t.translation.x, t.translation.y, t.translation.z);
    return MatrixMultiply(MatrixMultiply(mS, mR), mT);
}

void SkinCharacterModelWithInvBind(Model& model, const ModelAnimation& anim, int frame,
                                   const std::vector<Matrix>& invBindPose) {
    if (model.boneCount <= 0 || !model.bindPose || !anim.framePoses || anim.frameCount <= 0) return;
    frame = ((frame % anim.frameCount) + anim.frameCount) % anim.frameCount;

    const int boneCount = std::min(model.boneCount, anim.boneCount);
    static thread_local std::vector<Matrix> boneMats;
    boneMats.resize(boneCount);
    const Transform* framePose = anim.framePoses[frame];
    for (int b = 0; b < boneCount; ++b) {
        boneMats[b] = MatrixMultiply(invBindPose[b], ComposeTRSMatrix(framePose[b]));
    }

    for (int m = 0; m < model.meshCount; ++m) {
        Mesh& mesh = model.meshes[m];
        if (!mesh.animVertices || !mesh.vertices || !mesh.boneIds || !mesh.boneWeights) continue;

        const float* __restrict verts = mesh.vertices;
        float* __restrict animVerts = mesh.animVertices;
        const float* __restrict norms = mesh.normals;
        float* __restrict animNorms = mesh.animNormals;
        const unsigned char* __restrict boneIds = mesh.boneIds;
        const float* __restrict boneWeights = mesh.boneWeights;
        const bool hasNorm = (norms != nullptr && animNorms != nullptr);
        const int vCount = mesh.vertexCount;
        bool updated = false;

        for (int v = 0; v < vCount; ++v) {
            const int v3 = v * 3;
            const int v4 = v * 4;
            const float vx = verts[v3 + 0];
            const float vy = verts[v3 + 1];
            const float vz = verts[v3 + 2];

            float ox = 0.0f, oy = 0.0f, oz = 0.0f;
            float nx = 0.0f, ny = 0.0f, nz = 0.0f;
            const float inx = hasNorm ? norms[v3 + 0] : 0.0f;
            const float iny = hasNorm ? norms[v3 + 1] : 1.0f;
            const float inz = hasNorm ? norms[v3 + 2] : 0.0f;

            bool vertUpdated = false;
            for (int j = 0; j < 4; ++j) {
                const float w = boneWeights[v4 + j];
                if (w <= 0.0001f) continue;
                const int bid = boneIds[v4 + j];
                if (bid >= boneCount) continue;
                const Matrix& bm = boneMats[bid];
                ox += (bm.m0 * vx + bm.m4 * vy + bm.m8 * vz + bm.m12) * w;
                oy += (bm.m1 * vx + bm.m5 * vy + bm.m9 * vz + bm.m13) * w;
                oz += (bm.m2 * vx + bm.m6 * vy + bm.m10 * vz + bm.m14) * w;
                if (hasNorm) {
                    nx += (bm.m0 * inx + bm.m4 * iny + bm.m8 * inz) * w;
                    ny += (bm.m1 * inx + bm.m5 * iny + bm.m9 * inz) * w;
                    nz += (bm.m2 * inx + bm.m6 * iny + bm.m10 * inz) * w;
                }
                vertUpdated = true;
            }

            if (vertUpdated) {
                updated = true;
                animVerts[v3 + 0] = ox;
                animVerts[v3 + 1] = oy;
                animVerts[v3 + 2] = oz;
                if (hasNorm) {
                    float nlSq = nx * nx + ny * ny + nz * nz;
                    if (nlSq > 1e-10f) {
                        float invNl = 1.0f / std::sqrt(nlSq);
                        nx *= invNl; ny *= invNl; nz *= invNl;
                    }
                    animNorms[v3 + 0] = nx;
                    animNorms[v3 + 1] = ny;
                    animNorms[v3 + 2] = nz;
                }
            }
        }

        if (updated && mesh.vboId) {
            rlUpdateVertexBuffer(mesh.vboId[0], animVerts, vCount * 3 * sizeof(float), 0);
            if (animNorms) {
                rlUpdateVertexBuffer(mesh.vboId[2], animNorms, vCount * 3 * sizeof(float), 0);
            }
        }
    }
}

} // namespace

void SkinCharacterModel(Model& model, const ModelAnimation& anim, int frame) {
    if (model.boneCount <= 0 || !model.bindPose || !anim.framePoses || anim.frameCount <= 0) return;
    static thread_local std::vector<Matrix> tmpInvBind;
    tmpInvBind.resize(model.boneCount);
    for (int b = 0; b < model.boneCount; ++b) {
        tmpInvBind[b] = MatrixInvert(ComposeTRSMatrix(model.bindPose[b]));
    }
    SkinCharacterModelWithInvBind(model, anim, frame, tmpInvBind);
}

void SkinCharacterRig(CharacterRig& rig, int clip, int frame) {
    if (!rig.loaded || !rig.anims || clip < 0 || clip >= rig.animCount) return;
    const ModelAnimation& anim = rig.anims[clip];
    if (anim.frameCount <= 0) return;
    frame = ((frame % anim.frameCount) + anim.frameCount) % anim.frameCount;
    if (rig.lastSkinnedClip == clip && rig.lastSkinnedFrame == frame) return;

    if (static_cast<int>(rig.invBindPose.size()) != rig.model.boneCount && rig.model.bindPose) {
        rig.invBindPose.resize(rig.model.boneCount);
        for (int b = 0; b < rig.model.boneCount; ++b) {
            rig.invBindPose[b] = MatrixInvert(ComposeTRSMatrix(rig.model.bindPose[b]));
        }
    }
    if (rig.invBindPose.empty()) return;

    SkinCharacterModelWithInvBind(rig.model, anim, frame, rig.invBindPose);
    rig.lastSkinnedClip = clip;
    rig.lastSkinnedFrame = frame;
}

namespace {

std::string ResolveAssetPath(const std::string& relPath) {
    const std::string prefixes[] = {"", "../", "../../"};
    for (const auto& pre : prefixes) {
        std::string full = pre + relPath;
        if (std::filesystem::exists(full)) return full;
    }
    return relPath;
}

std::string ToLowerStr(const std::string& s) {
    std::string out = s;
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

bool TryLoadModel(const std::string& relPath, Model& outModel, const WorldRenderer& renderer) {
    std::string full = ResolveAssetPath(relPath);
    if (!std::filesystem::exists(full)) {
        std::cerr << "[Assets] Missing model: " << relPath << "\n";
        return false;
    }
    outModel = LoadModel(full.c_str());
    if (outModel.meshCount <= 0) {
        std::cerr << "[Assets] Failed loading model: " << full << "\n";
        return false;
    }
    renderer.ApplyWorldShader(outModel);
    return true;
}

Texture2D FinalizeMipTexture(Image& img) {
    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    GenTextureMipmaps(&tex);
    SetTextureWrap(tex, TEXTURE_WRAP_REPEAT);
    SetTextureFilter(tex, TEXTURE_FILTER_ANISOTROPIC_4X);
    return tex;
}

Texture2D TryLoadPhotoTexture(const std::string& relPath, bool& outOk, bool smoothTarmac = false) {
    outOk = false;
    std::string full = ResolveAssetPath(relPath);
    if (!std::filesystem::exists(full)) return Texture2D{};
    Image img = LoadImage(full.c_str());
    if (img.data == nullptr) return Texture2D{};
#ifdef __EMSCRIPTEN__
    const int maxDim = 512;
#else
    const int maxDim = 1024;
#endif
    if (img.width > maxDim || img.height > maxDim) {
        ImageResize(&img, maxDim, maxDim);
    }
    if (smoothTarmac) {
        // Soften harsh raw gravel speckles into sleek, realistic worn Kathmandu blacktop asphalt!
        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        ImageBlurGaussian(&img, 1);
        ImageColorContrast(&img, -38.0f);
        ImageColorBrightness(&img, -22);
    }
    outOk = true;
    return FinalizeMipTexture(img);
}

int FindClipIndex(ModelAnimation* anims, int count, const char* exactSuffix, const char* fallbackSub) {
    if (!anims || count <= 0) return 0;
    std::string ex = ToLowerStr(exactSuffix);
    for (int i = 0; i < count; ++i) {
        std::string nm = ToLowerStr(anims[i].name);
        if (nm == ex || (nm.size() >= ex.size() && nm.compare(nm.size() - ex.size(), ex.size(), ex) == 0)) {
            return i;
        }
    }
    std::string fb = ToLowerStr(fallbackSub);
    for (int i = 0; i < count; ++i) {
        std::string nm = ToLowerStr(anims[i].name);
        if (nm.find(fb) != std::string::npos) {
            return i;
        }
    }
    return 0;
}

bool TryLoadCharacterRig(const std::string& relPath, CharacterRig& rig, const WorldRenderer& renderer) {
    std::string full = ResolveAssetPath(relPath);
    if (!std::filesystem::exists(full)) {
        std::cerr << "[Assets] Missing character rig: " << relPath << "\n";
        return false;
    }

    rig.model = LoadModel(full.c_str());
    if (rig.model.meshCount <= 0) {
        std::cerr << "[Assets] Failed loading character rig: " << full << "\n";
        return false;
    }
    renderer.ApplyWorldShader(rig.model);

    rig.animCount = 0;
    rig.anims = LoadModelAnimations(full.c_str(), &rig.animCount);
    if (rig.anims && rig.animCount > 0) {
        rig.animIdle = FindClipIndex(rig.anims, rig.animCount, "|idle", "idle");
        rig.animWalk = FindClipIndex(rig.anims, rig.animCount, "|walk", "walk");
        rig.animRun = FindClipIndex(rig.anims, rig.animCount, "|run", "run");
        rig.animPunch = FindClipIndex(rig.anims, rig.animCount, "|punch_right", "punch");
        // Skin into resting Idle pose FIRST with exact 4x4 matrix inversion!
        SkinCharacterModel(rig.model, rig.anims[rig.animIdle], 0);
    }

    float minY = 1e9f;
    float maxY = -1e9f;
    for (int m = 0; m < rig.model.meshCount; ++m) {
        const Mesh& mesh = rig.model.meshes[m];
        const float* verts = (mesh.animVertices != nullptr) ? mesh.animVertices : mesh.vertices;
        if (!verts) continue;
        for (int v = 0; v < mesh.vertexCount; ++v) {
            float y = verts[v * 3 + 1];
            if (y < minY) minY = y;
            if (y > maxY) maxY = y;
        }
    }
    if (minY > maxY) {
        BoundingBox bb = GetModelBoundingBox(rig.model);
        minY = bb.min.y;
        maxY = bb.max.y;
    }

    float rawH = std::max(0.1f, maxY - minY);
    rig.scale = 1.78f / rawH;
    rig.yOffset = -minY * rig.scale;
    rig.yawOffsetDeg = 0.0f;
    rig.loaded = true;

    std::cout << "[Assets] Loaded rigged human " << relPath
              << " (skinnedH=" << rawH << "m, minY=" << minY << ", scale=" << rig.scale
              << ", anims=" << rig.animCount
              << ", idle=" << rig.animIdle << ", walk=" << rig.animWalk
              << ", run=" << rig.animRun << ", punch=" << rig.animPunch << ")\n";
    return true;
}

bool TryLoadVehicleSpec(const std::string& relPath, VehicleModelSpec& spec,
                        float targetLength, float yawOverrideDeg, float pitchOverrideDeg,
                        const WorldRenderer& renderer) {
    std::string full = ResolveAssetPath(relPath);
    if (!std::filesystem::exists(full)) {
        std::cerr << "[Assets] Missing vehicle model: " << relPath << "\n";
        return false;
    }
    spec.model = LoadModel(full.c_str());
    if (spec.model.meshCount <= 0) {
        std::cerr << "[Assets] Failed loading vehicle: " << full << "\n";
        return false;
    }
    renderer.ApplyWorldShader(spec.model);

    BoundingBox bb = GetModelBoundingBox(spec.model);

    // Helper to compute AABB after applying pitch (around X) then yaw (around Y)
    auto rotatedBounds = [&](float pDeg, float yDeg) -> BoundingBox {
        float pr = pDeg * DEG2RAD;
        float yr = yDeg * DEG2RAD;
        float cp = std::cos(pr), sp = std::sin(pr);
        float cy = std::cos(yr), sy = std::sin(yr);
        BoundingBox out{{1e9f, 1e9f, 1e9f}, {-1e9f, -1e9f, -1e9f}};
        for (int ix = 0; ix < 2; ++ix) {
            for (int iy = 0; iy < 2; ++iy) {
                for (int iz = 0; iz < 2; ++iz) {
                    float x0 = ix ? bb.max.x : bb.min.x;
                    float y0 = iy ? bb.max.y : bb.min.y;
                    float z0 = iz ? bb.max.z : bb.min.z;
                    // Rotate around X by pitch
                    float x1 = x0;
                    float y1 = y0 * cp - z0 * sp;
                    float z1 = y0 * sp + z0 * cp;
                    // Rotate around Y by yaw
                    float x2 = x1 * cy + z1 * sy;
                    float y2 = y1;
                    float z2 = -x1 * sy + z1 * cy;
                    out.min.x = std::min(out.min.x, x2);
                    out.min.y = std::min(out.min.y, y2);
                    out.min.z = std::min(out.min.z, z2);
                    out.max.x = std::max(out.max.x, x2);
                    out.max.y = std::max(out.max.y, y2);
                    out.max.z = std::max(out.max.z, z2);
                }
            }
        }
        return out;
    };

    float yawDeg = yawOverrideDeg;
    if (std::isnan(yawDeg)) {
        BoundingBox pitchBb = rotatedBounds(pitchOverrideDeg, 0.0f);
        float psx = std::max(0.01f, pitchBb.max.x - pitchBb.min.x);
        float psz = std::max(0.01f, pitchBb.max.z - pitchBb.min.z);
        yawDeg = (psx > psz * 1.15f) ? 90.0f : 0.0f;
    }

    BoundingBox rbb = rotatedBounds(pitchOverrideDeg, yawDeg);
    float sx = std::max(0.01f, rbb.max.x - rbb.min.x);
    float sy = std::max(0.01f, rbb.max.y - rbb.min.y);
    float sz = std::max(0.01f, rbb.max.z - rbb.min.z);

    spec.scale = targetLength / std::max(sx, sz);
    spec.centerOffset = {
        -(rbb.min.x + rbb.max.x) * 0.5f,
        -rbb.min.y,
        -(rbb.min.z + rbb.max.z) * 0.5f
    };
    spec.yawOffsetDeg = yawDeg;
    spec.pitchOffsetDeg = pitchOverrideDeg;
    spec.loaded = true;

    std::cout << "[Assets] Vehicle " << relPath
              << " rotBB=(" << sx << " x " << sy << " x " << sz
              << ") minY=" << rbb.min.y << " -> scale=" << spec.scale
              << " pitch=" << spec.pitchOffsetDeg << " yaw=" << spec.yawOffsetDeg << "deg\n";
    return true;
}

Texture2D BuildFacadeTexture(bool loadShedding) {
    const int W = 512;
    const int H = 512;
    Image img{};

    // Start from real Poly Haven photographic weathered brick/plaster, preserving rich mortar grain
    // and subtle tonal variation rather than washing it out into flat cartoon plaster.
    std::string brickPath = ResolveAssetPath("assets/textures/brick_photo.jpg");
    if (std::filesystem::exists(brickPath)) {
        img = LoadImage(brickPath.c_str());
        if (img.data != nullptr) {
            ImageResize(&img, W, H);
            ImageColorGrayscale(&img);
            ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            ImageColorBrightness(&img, 42);
            ImageColorContrast(&img, 8.0f);
        }
    }

    unsigned int rng = loadShedding ? 987123u : 456789u;
    auto nextR = [&]() {
        rng = rng * 1664525u + 1013904223u;
        return rng;
    };

    if (img.data == nullptr) {
        img = GenImageColor(W, H, Color{218, 214, 208, 255});
        for (int y = 0; y < H; ++y) {
            bool mortarRow = (y % 10 == 0);
            for (int x = 0; x < W; ++x) {
                int jitter = static_cast<int>(nextR() % 20) - 10;
                float wave = std::sin(x * 0.045f) * std::cos(y * 0.032f) * 8.0f;
                int base = mortarRow ? 182 : 216 + jitter + static_cast<int>(wave);
                int offset = ((y / 10) % 2) * 12;
                if ((x + offset) % 24 == 0) base -= 16;
                unsigned char v = static_cast<unsigned char>(std::clamp(base, 148, 238));
                ImageDrawPixel(&img, x, y, Color{v, static_cast<unsigned char>(std::max(0, v - 2)),
                                                 static_cast<unsigned char>(std::max(0, v - 5)), 255});
            }
        }
    }

    // Subtle monsoon rain-streak weathering vertically along the concrete plaster
    auto* px = static_cast<unsigned char*>(img.data);
    for (int x = 0; x < W; ++x) {
        float streak = std::sin(x * 0.13f) * std::cos(x * 0.053f);
        if (streak > 0.35f) {
            float amt = (streak - 0.35f) * 0.28f;
            for (int y = 0; y < H; ++y) {
                int tileY = y % 128;
                float fade = std::max(0.0f, 1.0f - tileY / 54.0f);
                float darken = 1.0f - amt * fade;
                int idx = (y * W + x) * 4;
                px[idx + 0] = static_cast<unsigned char>(px[idx + 0] * darken);
                px[idx + 1] = static_cast<unsigned char>(px[idx + 1] * darken);
                px[idx + 2] = static_cast<unsigned char>(px[idx + 2] * darken);
            }
        }
    }

    // 4x4 grid of realistic Kathmandu RCC pillar-system apartment storeys (128x128 per ~3.1m storey)
    const int cols = 4;
    const int rows = 4;
    const int tileW = W / cols;
    const int tileH = H / rows;

    for (int r = 0; r < rows; ++r) {
        for (int c = 0; c < cols; ++c) {
            int ox = c * tileW;
            int oy = r * tileH;
            unsigned int hash = static_cast<unsigned int>((r * 13 + c * 19 + 7) * 2654435761u);

            // Exposed RCC structural pillar & floor slab cornice band with subtle underside shadow
            ImageDrawRectangle(&img, ox, oy, 9, tileH, Color{186, 182, 176, 255});
            ImageDrawRectangle(&img, ox + 9, oy, 2, tileH, Color{134, 130, 124, 255});
            ImageDrawRectangle(&img, ox, oy + tileH - 13, tileW, 8, Color{196, 192, 186, 255});
            ImageDrawRectangle(&img, ox, oy + tileH - 5, tileW, 5, Color{112, 108, 102, 255});
            // Top ceiling lintel shadow
            ImageDrawRectangle(&img, ox, oy, tileW, 4, Color{138, 134, 128, 255});

            // Vary window style per bay (twin-pane residential vs wider modern aluminum)
            bool wideModern = ((r + c) % 3 == 0);
            int wx = ox + (wideModern ? 18 : 24);
            int wy = oy + 22;
            int ww = wideModern ? 84 : 68;
            int wh = 62;

            // Projecting concrete chhajja sunshade lintel above window + soft drop shadow
            ImageDrawRectangle(&img, wx - 10, wy - 12, ww + 20, 6, Color{198, 194, 188, 255});
            ImageDrawRectangle(&img, wx - 9, wy - 6, ww + 18, 4, Color{96, 92, 88, 255});
            ImageDrawRectangle(&img, wx - 7, wy - 2, ww + 14, 4, Color{116, 110, 104, 255});

            // Deep recessed concrete window reveal + dark powder-coated aluminum/teak frame
            ImageDrawRectangle(&img, wx - 5, wy - 2, ww + 10, wh + 6, Color{84, 78, 74, 255});
            ImageDrawRectangle(&img, wx - 3, wy, ww + 6, wh + 3, Color{42, 38, 36, 255});

            // Realistic dark-tinted / smoky architectural glass (subtle warm interior glow only on ~25% of bays)
            bool warmInterior = loadShedding ? ((hash % 11) == 0) : ((hash % 4) == 0);
            if (warmInterior) {
                Color topCol = loadShedding ? Color{148, 182, 206, 255} : Color{212, 174, 108, 255};
                Color botCol = loadShedding ? Color{82, 112, 138, 255}  : Color{142, 102, 58, 255};
                for (int py = 0; py < wh; ++py) {
                    float t = static_cast<float>(py) / static_cast<float>(wh);
                    // Deeper top shadow cast by chhajja overhang
                    float shade = (py < 12) ? (0.62f + 0.38f * (py / 12.0f)) : 1.0f;
                    Color rowCol{
                        static_cast<unsigned char>((topCol.r + (botCol.r - topCol.r) * t) * shade),
                        static_cast<unsigned char>((topCol.g + (botCol.g - topCol.g) * t) * shade),
                        static_cast<unsigned char>((topCol.b + (botCol.b - topCol.b) * t) * shade),
                        255
                    };
                    ImageDrawRectangle(&img, wx, wy + py, ww, 1, rowCol);
                }
                // Interior curtain drape along one edge
                int drapeW = 14 + static_cast<int>(hash % 8);
                ImageDrawRectangle(&img, wx, wy, drapeW, wh, Color{88, 66, 52, 255});
            } else {
                // Realistic dark smoky-blue/charcoal glass with subtle diagonal sky reflection
                for (int py = 0; py < wh; ++py) {
                    float t = static_cast<float>(py) / static_cast<float>(wh);
                    float chhajja = (py < 14) ? (0.58f + 0.42f * (py / 14.0f)) : 1.0f;
                    unsigned char rr = static_cast<unsigned char>((52 - 18 * t) * chhajja);
                    unsigned char gg = static_cast<unsigned char>((64 - 18 * t) * chhajja);
                    unsigned char bb = static_cast<unsigned char>((78 - 18 * t) * chhajja);
                    ImageDrawRectangle(&img, wx, wy + py, ww, 1, Color{rr, gg, bb, 255});
                }
                // Subtle glass sky reflection bands
                ImageDrawLine(&img, wx + 8, wy + wh - 8, wx + ww - 22, wy + 10, Color{88, 104, 122, 255});
                ImageDrawLine(&img, wx + 13, wy + wh - 8, wx + ww - 17, wy + 10, Color{72, 88, 106, 255});
                // Subtle dark interior blind at top third
                if ((hash % 3) == 1) {
                    ImageDrawRectangle(&img, wx, wy, ww, 18, Color{42, 46, 54, 255});
                }
            }

            // Crisp aluminum/wood mullions & security iron window grill bars
            ImageDrawRectangle(&img, wx + ww / 2 - 2, wy, 3, wh, Color{44, 42, 40, 255});
            if (wideModern) {
                ImageDrawRectangle(&img, wx + ww / 3 - 1, wy, 2, wh, Color{52, 50, 48, 255});
                ImageDrawRectangle(&img, wx + (ww * 2) / 3 - 1, wy, 2, wh, Color{52, 50, 48, 255});
            }
            ImageDrawRectangle(&img, wx, wy + wh / 2 - 1, ww, 3, Color{44, 42, 40, 255});
            for (int gx = wx + 11; gx < wx + ww; gx += 11) {
                ImageDrawRectangle(&img, gx, wy, 1, wh, Color{34, 34, 36, 255});
            }

            // Concrete windowsill + drip shadow
            ImageDrawRectangle(&img, wx - 7, wy + wh + 2, ww + 14, 5, Color{174, 168, 160, 255});
            ImageDrawRectangle(&img, wx - 5, wy + wh + 7, ww + 10, 4, Color{102, 96, 90, 255});

            // Split-AC outdoor compressor unit on ~25% of bays
            if ((hash % 4) == 1 && !wideModern) {
                int ax = ox + 98;
                int ay = oy + 58;
                ImageDrawRectangle(&img, ax, ay, 21, 16, Color{198, 196, 190, 255});
                ImageDrawRectangleLines(&img, {static_cast<float>(ax), static_cast<float>(ay), 21, 16}, 1, Color{88, 88, 92, 255});
                ImageDrawCircle(&img, ax + 8, ay + 8, 5, Color{52, 54, 60, 255});
            }

            // Steel balcony railing on alternating bays
            if ((r + c) % 2 == 0) {
                int by = oy + tileH - 33;
                ImageDrawRectangle(&img, ox + 11, by, tileW - 20, 3, Color{48, 50, 56, 255});
                ImageDrawRectangle(&img, ox + 11, by + 18, tileW - 20, 2, Color{58, 60, 66, 255});
                for (int rx = ox + 15; rx <= ox + tileW - 14; rx += 9) {
                    ImageDrawRectangle(&img, rx, by, 2, 20, Color{52, 54, 60, 255});
                }
            }
        }
    }

    return FinalizeMipTexture(img);
}

Texture2D BuildShopfrontTexture() {
    const int W = 512;
    const int H = 256;
    Image img = GenImageColor(W, H, Color{168, 162, 154, 255});

    // Subtle concrete plaster noise across walls/pillars
    unsigned int rng = 812341u;
    for (int y = 0; y < H; ++y) {
        for (int x = 0; x < W; ++x) {
            rng = rng * 1664525u + 1013904223u;
            int n = static_cast<int>(rng % 14) - 7;
            // Ground-level Kathmandu street splash & dust weathering near bottom 36px
            int grime = (y > H - 40) ? ((y - (H - 40)) * 52 / 40) : 0;
            unsigned char c = static_cast<unsigned char>(std::clamp(168 + n - grime, 72, 205));
            ImageDrawPixel(&img, x, y, Color{c, static_cast<unsigned char>(std::max(0, c - 3)),
                                             static_cast<unsigned char>(std::max(0, c - 8)), 255});
        }
    }

    // Concrete plinth & upper signboard fascia beam
    ImageDrawRectangle(&img, 0, H - 16, W, 16, Color{94, 90, 86, 255});
    ImageDrawRectangle(&img, 0, 0, W, 50, Color{138, 134, 128, 255});

    // Realistic muted Kathmandu commercial flex-board colors (deep maroon, bank navy, cream-gold, forest)
    const Color signBg[4] = {
        Color{142, 34, 36, 255},  // Deep brick maroon (Momo / Khaja Ghar)
        Color{28, 66, 118, 255},  // Commercial bank / Mart navy
        Color{216, 206, 184, 255},// Weathered cream pharmacy / clinic fascia
        Color{32, 86, 62, 255},   // Deep forest green (Bakery / Chiya / Electronics)
    };
    const Color signTextCol[4] = {
        Color{244, 224, 164, 255},
        Color{238, 242, 248, 255},
        Color{32, 48, 72, 255},
        Color{242, 236, 214, 255},
    };
    const char* signLabels[4] = {
        "KHAJA GHAR",
        "MART & BANK",
        "PHARMACY",
        "BAKERY CAFE",
    };

    const Color shutterCols[4] = {
        Color{66, 94, 122, 255},  // Weathered Kathmandu steel-blue shutter
        Color{64, 96, 82, 255},   // Weathered slate-green shutter
        Color{116, 118, 124, 255},// Galvanized grey shutter
        Color{128, 78, 64, 255},  // Rust-oxide primer shutter
    };

    const int bays = 4;
    const int bayW = W / bays;
    for (int b = 0; b < bays; ++b) {
        int ox = b * bayW;
        // Weathered RCC structural column between shops
        ImageDrawRectangle(&img, ox, 0, 13, H, Color{174, 168, 160, 255});
        ImageDrawRectangle(&img, ox + 13, 0, 3, H, Color{92, 88, 84, 255});

        int sx = ox + 16;
        int sw = bayW - 19;

        // Grounded commercial flex signboard with dark frame & subtle underside shadow
        ImageDrawRectangle(&img, sx - 2, 5, sw + 4, 38, signBg[b]);
        ImageDrawRectangleLines(&img, {static_cast<float>(sx - 1), 6.0f, static_cast<float>(sw + 2), 36.0f}, 1, Color{62, 60, 58, 255});
        ImageDrawText(&img, signLabels[b], sx + 7, 17, 12, signTextCol[b]);
        ImageDrawRectangle(&img, sx - 2, 43, sw + 4, 5, Color{72, 68, 64, 255});

        int sy = 48;
        int sh = H - 64;

        bool isOpenShop = (b == 1 || b == 3);
        if (isOpenShop) {
            // Glazed aluminium storefront with dark tinted glass & subtle warm interior depth
            ImageDrawRectangle(&img, sx, sy, sw, sh, Color{44, 52, 60, 255});
            // Warm interior back-wall glow behind glass
            ImageDrawRectangle(&img, sx + 8, sy + 24, sw - 16, sh - 68, Color{122, 102, 74, 255});
            for (int row = 0; row < 3; ++row) {
                int ry = sy + 42 + row * 32;
                ImageDrawRectangle(&img, sx + 10, ry, sw - 20, 4, Color{76, 58, 42, 255});
                for (int px2 = sx + 14; px2 < sx + sw - 18; px2 += 12) {
                    Color prod = ((px2 + row) % 3 == 0) ? Color{148, 62, 54, 255}
                               : ((px2 + row) % 3 == 1) ? Color{68, 104, 134, 255}
                                                        : Color{176, 152, 92, 255};
                    ImageDrawRectangle(&img, px2, ry - 11, 8, 11, prod);
                }
            }
            // Glass door mullions & diagonal specular reflection
            ImageDrawRectangle(&img, sx, sy, sw, 5, Color{58, 62, 68, 255});
            ImageDrawRectangle(&img, sx + sw / 2 - 2, sy, 4, sh, Color{68, 72, 78, 255});
            ImageDrawRectangle(&img, sx, sy + sh - 38, sw, 38, Color{74, 72, 70, 255});
            ImageDrawLine(&img, sx + 10, sy + sh - 44, sx + sw - 16, sy + 14, Color{98, 114, 128, 255});
            ImageDrawLine(&img, sx + 15, sy + sh - 44, sx + sw - 11, sy + 14, Color{82, 96, 110, 255});
        } else {
            // Fine corrugated Kathmandu rolling metal shutter + rolled drum box + street dust gradient
            Color sc = shutterCols[b];
            ImageDrawRectangle(&img, sx, sy, sw, sh, sc);
            // Rolled shutter housing box at top
            ImageDrawRectangle(&img, sx, sy, sw, 14, Color{62, 64, 70, 255});
            for (int ry = sy + 14; ry < sy + sh; ry += 5) {
                float dust = std::max(0.0f, (ry - (sy + sh - 44)) / 44.0f);
                float dim = 1.0f - dust * 0.24f;
                ImageDrawRectangle(&img, sx, ry, sw, 2, Color{
                    static_cast<unsigned char>(sc.r * 0.64f * dim),
                    static_cast<unsigned char>(sc.g * 0.64f * dim),
                    static_cast<unsigned char>(sc.b * 0.64f * dim), 255
                });
                ImageDrawRectangle(&img, sx, ry + 2, sw, 1, Color{
                    static_cast<unsigned char>(std::min(255.0f, sc.r * 1.12f * dim)),
                    static_cast<unsigned char>(std::min(255.0f, sc.g * 1.12f * dim)),
                    static_cast<unsigned char>(std::min(255.0f, sc.b * 1.12f * dim)), 255
                });
            }
            // Side vertical shutter tracks + bottom lock bar
            ImageDrawRectangle(&img, sx, sy, 4, sh, Color{54, 56, 62, 255});
            ImageDrawRectangle(&img, sx + sw - 4, sy, 4, sh, Color{54, 56, 62, 255});
            ImageDrawRectangle(&img, sx, sy + sh - 10, sw, 10, Color{52, 54, 60, 255});
            ImageDrawRectangle(&img, sx + sw / 2 - 12, sy + sh - 19, 24, 5, Color{34, 36, 40, 255});
        }
    }

    return FinalizeMipTexture(img);
}

Texture2D BuildRoadTextureFallback() {
    const int S = 512;
    Image img = GenImageColor(S, S, Color{190, 190, 194, 255});
    unsigned int rng = 314159u;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            rng = rng * 1664525u + 1013904223u;
            int grain = static_cast<int>(rng % 38) - 19;
            float coarse = std::sin(x * 0.037f) * std::cos(y * 0.029f) * 14.0f;
            int val = static_cast<int>(192.0f + grain + coarse);
            unsigned char c = static_cast<unsigned char>(std::clamp(val, 118, 244));
            ImageDrawPixel(&img, x, y, Color{c, c, static_cast<unsigned char>(std::min(255, c + 3)), 255});
        }
    }
    return FinalizeMipTexture(img);
}

Texture2D BuildSidewalkPaverTexture() {
    const int S = 512;
    Image img = GenImageColor(S, S, Color{178, 174, 168, 255});
    unsigned int rng = 551237u;
    auto nextR = [&]() {
        rng = rng * 1664525u + 1013904223u;
        return rng;
    };

    // Interlocking Kathmandu urban footpath pavers (u = across footpath 0..1, v = along road)
    // Inner edge (u: 0..0.14): concrete curb coping stone
    // Middle band (u: 0.14..0.84): interlocking terracotta-brick & concrete-grey Kathmandu block pavers
    // Tactile guide strip (u: 0.44..0.56): iconic yellow grooved Kathmandu tactile pedestrian strip!
    const int tileW = 32;
    const int tileH = 32;
    for (int y = 0; y < S; ++y) {
        int row = y / tileH;
        int ly = y % tileH;
        for (int x = 0; x < S; ++x) {
            float u = static_cast<float>(x) / static_cast<float>(S);
            int noise = static_cast<int>(nextR() % 18) - 9;

            // Concrete curb stone coping along road edge (u < 0.13)
            if (u < 0.13f) {
                bool joint = (y % 64 < 3) || (x < 3) || (x >= static_cast<int>(S * 0.13f) - 2);
                int c = joint ? 112 : (192 + noise);
                unsigned char v = static_cast<unsigned char>(std::clamp(c, 70, 232));
                ImageDrawPixel(&img, x, y, Color{v, static_cast<unsigned char>(std::max(0, v - 2)),
                                                 static_cast<unsigned char>(std::max(0, v - 5)), 255});
                continue;
            }

            // Iconic yellow tactile blind-guide tiles running along footpath center!
            if (u >= 0.43f && u <= 0.55f) {
                bool seam = (y % 48 < 3) || (u < 0.438f) || (u > 0.542f);
                bool rib = ((x - static_cast<int>(S * 0.43f)) % 10 < 4);
                int r = seam ? 128 : (rib ? 236 : 204) + noise / 2;
                int g = seam ? 112 : (rib ? 192 : 164) + noise / 2;
                int b = seam ? 52  : (rib ? 44  : 38)  + noise / 3;
                ImageDrawPixel(&img, x, y, Color{
                    static_cast<unsigned char>(std::clamp(r, 40, 250)),
                    static_cast<unsigned char>(std::clamp(g, 40, 220)),
                    static_cast<unsigned char>(std::clamp(b, 20, 90)), 255
                });
                continue;
            }

            // Interlocking red-terracotta & light-grey Kathmandu cement paver bricks
            int shiftX = (row % 2) * (tileW / 2);
            int col = (x + shiftX) / tileW;
            int lx = (x + shiftX) % tileW;
            bool mortar = (lx < 2 || ly < 2);
            bool redBrick = ((row + col) % 2 == 0);
            int var = static_cast<int>(((row * 31 + col * 17) * 2654435761u) % 19) - 9;

            int r, g, b;
            if (mortar) {
                r = 96 + noise / 2;
                g = 92 + noise / 2;
                b = 86 + noise / 2;
            } else if (redBrick) {
                // Warm weathered Kathmandu brick-paver red
                r = 166 + var + noise;
                g = 112 + var / 2 + noise;
                b = 98 + var / 2 + noise;
            } else {
                // Natural light concrete paver grey
                r = 176 + var + noise;
                g = 172 + var + noise;
                b = 166 + var + noise;
            }
            // Subtle bevel highlight on top-left edge of each block
            if (!mortar && (lx == 2 || ly == 2)) {
                r += 14; g += 14; b += 12;
            } else if (!mortar && (lx == tileW - 1 || ly == tileH - 1)) {
                r -= 16; g -= 16; b -= 16;
            }

            ImageDrawPixel(&img, x, y, Color{
                static_cast<unsigned char>(std::clamp(r, 48, 240)),
                static_cast<unsigned char>(std::clamp(g, 44, 236)),
                static_cast<unsigned char>(std::clamp(b, 40, 232)), 255
            });
        }
    }
    return FinalizeMipTexture(img);
}

Texture2D BuildConcreteTextureFallback(unsigned int seed, int baseTone, bool expansionGrid) {
    const int S = 256;
    Image img = GenImageColor(S, S, Color{180, 180, 180, 255});
    unsigned int rng = seed;
    for (int y = 0; y < S; ++y) {
        for (int x = 0; x < S; ++x) {
            rng = rng * 1664525u + 1013904223u;
            int noise = static_cast<int>(rng % 28) - 14;
            int v = baseTone + noise;
            if (expansionGrid && (x % 64 == 0 || y % 64 == 0)) v -= 28;
            unsigned char c = static_cast<unsigned char>(std::clamp(v, 95, 245));
            ImageDrawPixel(&img, x, y, Color{c, static_cast<unsigned char>(std::max(0, c - 2)),
                                             static_cast<unsigned char>(std::max(0, c - 5)), 255});
        }
    }
    return FinalizeMipTexture(img);
}

Texture2D BuildBillboardTexture() {
    const int S = 512;
    const int H = 256;
    Image img = GenImageColor(S, S, Color{24, 26, 34, 255});

    ImageDrawRectangle(&img, 4, 4, H - 8, H - 8, Color{178, 28, 32, 255});
    ImageDrawRectangleLines(&img, {8, 8, static_cast<float>(H - 16), static_cast<float>(H - 16)}, 4, Color{252, 206, 48, 255});
    ImageDrawRectangle(&img, 14, 18, H - 28, 38, Color{252, 198, 42, 255});
    ImageDrawText(&img, "BANESHWOR", 48, 26, 22, Color{140, 18, 20, 255});
    ImageDrawText(&img, "HIMALAYAN", 34, 78, 32, WHITE);
    ImageDrawText(&img, "MOMO HOUSE", 26, 122, 30, Color{255, 224, 92, 255});
    ImageDrawText(&img, "BUFF * VEG * SEKUWA", 24, 178, 17, Color{255, 240, 210, 255});
    ImageDrawText(&img, "OPEN LATE - Rs. 150", 36, 210, 16, Color{255, 206, 86, 255});

    ImageDrawRectangle(&img, H + 4, 4, H - 8, H - 8, Color{18, 16, 46, 255});
    ImageDrawRectangleLines(&img, {static_cast<float>(H + 8), 8, static_cast<float>(H - 16), static_cast<float>(H - 16)}, 4, Color{42, 232, 255, 255});
    ImageDrawRectangle(&img, H + 18, 28, H - 36, 8, Color{236, 52, 168, 255});
    ImageDrawText(&img, "DURBAR MARG", H + 26, 52, 28, Color{58, 238, 255, 255});
    ImageDrawText(&img, "CLUB SHANGRI", H + 22, 98, 28, Color{255, 92, 208, 255});
    ImageDrawText(&img, "VIP LOUNGE * DJ LIVE", H + 26, 152, 17, WHITE);
    ImageDrawRectangle(&img, H + 18, 212, H - 36, 10, Color{42, 232, 255, 255});

    ImageDrawRectangle(&img, 4, H + 4, H - 8, H - 8, Color{16, 82, 54, 255});
    ImageDrawRectangleLines(&img, {8, static_cast<float>(H + 8), static_cast<float>(H - 16), static_cast<float>(H - 16)}, 4, Color{84, 248, 156, 255});
    ImageDrawText(&img, "SAJAN GARAGE", 24, H + 34, 28, Color{255, 224, 62, 255});
    ImageDrawText(&img, "TAXI & PULSAR", 36, H + 84, 24, WHITE);
    ImageDrawText(&img, "DENT * PAINT * REPAIR", 24, H + 132, 17, Color{168, 255, 204, 255});
    ImageDrawRectangle(&img, 24, H + 178, H - 48, 42, Color{252, 204, 48, 255});
    ImageDrawText(&img, "TEKU / BANESHWOR", 34, H + 190, 18, Color{18, 22, 24, 255});

    ImageDrawRectangle(&img, H + 4, H + 4, H - 8, H - 8, Color{22, 24, 30, 255});
    ImageDrawRectangleLines(&img, {static_cast<float>(H + 8), static_cast<float>(H + 8), static_cast<float>(H - 16), static_cast<float>(H - 16)}, 4, Color{234, 186, 62, 255});
    ImageDrawText(&img, "PRATAP GROUP", H + 26, H + 34, 28, Color{248, 204, 72, 255});
    ImageDrawText(&img, "LUXURY TOWERS", H + 26, H + 84, 23, WHITE);
    ImageDrawText(&img, "NEW ROAD * DURBAR MARG", H + 18, H + 134, 15, Color{212, 198, 162, 255});
    ImageDrawRectangle(&img, H + 24, H + 180, H - 48, 38, Color{234, 186, 62, 255});
    ImageDrawText(&img, "BUILDING NEW NEPAL", H + 32, H + 191, 16, Color{18, 18, 22, 255});

    return FinalizeMipTexture(img);
}

// Convert NYC-yellow taxi body albedo texture in-place to authentic Kathmandu pearlescent WHITE
// Maruti taxi paint + black Nepali commercial license plates!
void ConvertTaxiTextureToKathmanduWhite(Model& mdl) {
    if (mdl.materialCount <= 0) return;

    auto replaceTextureFromImg = [](Texture2D& tex, Image& img) {
        Texture2D newTex = LoadTextureFromImage(img);
        GenTextureMipmaps(&newTex);
        SetTextureWrap(newTex, TEXTURE_WRAP_REPEAT);
        SetTextureFilter(newTex, TEXTURE_FILTER_ANISOTROPIC_4X);
        if (tex.id > 1) UnloadTexture(tex);
        tex = newTex;
    };

    auto reskinBodyMat = [&](Material& mat, int matIdx) {
        Texture2D& tex = mat.maps[MATERIAL_MAP_DIFFUSE].texture;
        if (tex.id <= 1 || tex.width < 32 || tex.height < 32) return;
        Image img = LoadImageFromTexture(tex);
        if (!img.data) return;
        ImageFormat(&img, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
        auto* px = static_cast<unsigned char*>(img.data);
        const int count = img.width * img.height;
        int converted = 0;
        for (int i = 0; i < count; ++i) {
            int r = px[i * 4 + 0];
            int g = px[i * 4 + 1];
            int b = px[i * 4 + 2];
            int rb = r - b;
            int gb = g - b;
            // Detect bright & shadowed NYC yellow taxi paint (avoid pure red brake lights where g is low)
            if (r > 65 && g > 48 && rb > 24 && gb > 12 && (r - g) < 92) {
                float yellowStr = std::clamp(static_cast<float>(std::min(rb, gb) - 10) / 30.0f, 0.0f, 1.0f);
                float lum = 0.30f * r + 0.59f * g + 0.11f * b;
                float w = std::clamp(lum * 1.16f + 28.0f, 88.0f, 246.0f);
                px[i * 4 + 0] = static_cast<unsigned char>(r + (w - r) * yellowStr);
                px[i * 4 + 1] = static_cast<unsigned char>(g + (w - g) * yellowStr);
                px[i * 4 + 2] = static_cast<unsigned char>(b + (std::min(250.0f, w + 4.0f) - b) * yellowStr);
                ++converted;
            }
        }
        if (converted > 0) {
            replaceTextureFromImg(tex, img);
            std::cout << "[Assets] Reskinned taxi mat " << matIdx << " (" << img.width << "x" << img.height
                      << "): " << converted << " yellow pixels -> Kathmandu white\n";
        }
        UnloadImage(img);
    };

    // Raylib LoadGLTF inserts a default material at index 0, so glTF mat 0 (Fairheaven_LT80_Bodymat) is index 1!
    // Check both 0 and 1 (whichever has the real body texture >= 32px) so it works across Raylib versions.
    int bodyIdx = (mdl.materialCount > 1 && mdl.materials[1].maps[MATERIAL_MAP_DIFFUSE].texture.width >= 32) ? 1 : 0;
    reskinBodyMat(mdl.materials[bodyIdx], bodyIdx);

    // License plate material (glTF mat 6 -> Raylib index bodyIdx + 6) -> Nepali commercial BLACK plate with crisp white text!
    int plateIdx = bodyIdx + 6;
    if (plateIdx < mdl.materialCount) {
        Texture2D& ptex = mdl.materials[plateIdx].maps[MATERIAL_MAP_DIFFUSE].texture;
        if (ptex.id > 1 && ptex.width >= 16 && ptex.height >= 16) {
            Image pimg = LoadImageFromTexture(ptex);
            if (pimg.data) {
                ImageFormat(&pimg, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
                auto* px = static_cast<unsigned char*>(pimg.data);
                const int count = pimg.width * pimg.height;
                for (int i = 0; i < count; ++i) {
                    int lum = (px[i * 4 + 0] * 3 + px[i * 4 + 1] * 6 + px[i * 4 + 2]) / 10;
                    unsigned char v = static_cast<unsigned char>(std::clamp(255 - lum, 18, 242));
                    px[i * 4 + 0] = v;
                    px[i * 4 + 1] = v;
                    px[i * 4 + 2] = static_cast<unsigned char>(std::min(248, v + 4));
                }
                replaceTextureFromImg(ptex, pimg);
                std::cout << "[Assets] Reskinned taxi license plate mat " << plateIdx << " -> Nepali black plate\n";
                UnloadImage(pimg);
            }
        }
    }
}

} // namespace

void GameAssets::Load(const WorldRenderer& renderer) {
    if (loaded) return;

    struct VehCfg {
        const char* path;
        float targetLen;
        float yawDeg; // NAN = auto-align longest horizontal axis to +Z
        float pitchDeg;
    };
    const VehCfg vehicleCfgs[12] = {
        {"assets/models/maruti_taxi.glb",       4.35f, 180.0f, -90.0f}, // Kathmandu White Maruti taxi (Z-up -> Y-up, front +Z!)
        {"assets/models/microbus.glb",          4.95f, 180.0f, 0.0f},   // Sculpted Kathmandu microbus
        {"assets/models/water_tanker.glb",      6.10f, 0.0f,   0.0f},   // Real sculpted PBR delivery/tanker truck
        {"assets/models/pulsar_bike.glb",       2.45f, 0.0f,   0.0f},   // Real sculpted PBR motorcycle
        {"assets/models/nepal_police_van.glb",  4.95f, 0.0f,   0.0f},   // Authentic Nepal Police blue-and-white pickup patrol van!
        {"assets/models/thug_suv.glb",          4.65f, 0.0f,   0.0f},   // Real sculpted PBR Pratap VIP car
        {"assets/models/sajha_bus.glb",         9.80f, 0.0f,   0.0f},   // Iconic Green-and-White Sajha Yatayat Electric Bus
        {"assets/models/nepal_yatayat_bus.glb", 8.80f, 0.0f,   0.0f},   // Iconic Nepal Yatayat (red/blue/white with roof rack)
        {"assets/models/golden_bus.glb",        9.60f, 0.0f,   0.0f},   // Iconic Golden / Mahanagar Yatayat metallic gold bus
        {"assets/models/riddhi_siddhi_bus.glb", 9.40f, 0.0f,   0.0f},   // Iconic Riddhi Siddhi Yatayat white city bus
        {"assets/models/safa_tempo.glb",        3.25f, 0.0f,   0.0f},   // Iconic Kathmandu 3-wheel electric Safa Tempo
        {"assets/models/ktm_scooter.glb",       1.92f, 0.0f,   0.0f},   // Iconic Kathmandu commuter scooter + helmeted rider
    };

    int okCount = 0;
    for (int i = 0; i < 12; ++i) {
        if (TryLoadVehicleSpec(vehicleCfgs[i].path, vehicles[i],
                               vehicleCfgs[i].targetLen, vehicleCfgs[i].yawDeg,
                               vehicleCfgs[i].pitchDeg, renderer)) {
            if (i == static_cast<int>(VehicleType::MarutiTaxi)) {
                ConvertTaxiTextureToKathmanduWhite(vehicles[i].model);
            }
            ++okCount;
        }
    }

    const char* charPaths[static_cast<int>(CharacterModelId::Count)] = {
        "assets/models/char_bikram.glb",
        "assets/models/char_goon.glb",
        "assets/models/char_woman.glb",
        "assets/models/char_maya.glb",
    };
    int charCount = 0;
    for (int i = 0; i < static_cast<int>(CharacterModelId::Count); ++i) {
        if (TryLoadCharacterRig(charPaths[i], characters[i], renderer)) {
            ++charCount;
        }
    }

    hasSansadBhawan = TryLoadModel("assets/models/sansad_bhawan.glb", sansadBhawan, renderer);
    hasCivilHospital = TryLoadModel("assets/models/civil_hospital.glb", civilHospital, renderer);
    hasSinghaDurbar = TryLoadModel("assets/models/singha_durbar.glb", singhaDurbar, renderer);
    hasNarayanhitiPalace = TryLoadModel("assets/models/narayanhiti_palace.glb", narayanhitiPalace, renderer);
    hasMaitigharMandala = TryLoadModel("assets/models/maitighar_mandala.glb", maitigharMandala, renderer);
    hasSajanGarage = TryLoadModel("assets/models/sajan_garage.glb", sajanGarage, renderer);
    hasThamelArch = TryLoadModel("assets/models/thamel_arch.glb", thamelArch, renderer);
    hasDharahara = TryLoadModel("assets/models/dharahara.glb", dharahara, renderer);
    hasGhantaghar = TryLoadModel("assets/models/ghantaghar.glb", ghantaghar, renderer);
    hasAsanTemple = TryLoadModel("assets/models/asan_temple.glb", asanTemple, renderer);
    hasBoudhanath = TryLoadModel("assets/models/boudhanath.glb", boudhanath, renderer);
    hasSwayambhunath = TryLoadModel("assets/models/swayambhunath.glb", swayambhunath, renderer);
    hasBaneshworAkashePul = TryLoadModel("assets/models/baneshwor_akashe_pul.glb", baneshworAkashePul, renderer);
    hasEverestHotel = TryLoadModel("assets/models/everest_hotel.glb", everestHotel, renderer);
    hasEyeplexMall = TryLoadModel("assets/models/eyeplex_mall.glb", eyeplexMall, renderer);
    hasBaneshworTrafficBooth = TryLoadModel("assets/models/baneshwor_traffic_booth.glb", baneshworTrafficBooth, renderer);
    hasBijulibazarBridge = TryLoadModel("assets/models/bijulibazar_arc_bridge.glb", bijulibazarBridge, renderer);
    hasTiaTerminal = TryLoadModel("assets/models/tia_terminal.glb", tiaTerminal, renderer);
    hasTiaDomesticTerminal = TryLoadModel("assets/models/tia_domestic_terminal.glb", tiaDomesticTerminal, renderer);
    hasTiaHangar = TryLoadModel("assets/models/tia_hangar.glb", tiaHangar, renderer);
    hasTiaCargoComplex = TryLoadModel("assets/models/tia_cargo_complex.glb", tiaCargoComplex, renderer);
    hasTiaFireStation = TryLoadModel("assets/models/tia_fire_station.glb", tiaFireStation, renderer);
    hasTiaParkingPlaza = TryLoadModel("assets/models/tia_parking_plaza.glb", tiaParkingPlaza, renderer);
    hasTiaNamasteGate = TryLoadModel("assets/models/tia_namaste_gate.glb", tiaNamasteGate, renderer);
    hasNepalPlane = TryLoadModel("assets/models/nepal_plane.glb", nepalPlane, renderer);
    hasDomesticPlane = TryLoadModel("assets/models/domestic_plane.glb", domesticPlane, renderer);
    hasTiaHelicopter = TryLoadModel("assets/models/tia_helicopter.glb", tiaHelicopter, renderer);
    hasKalankiUnderpass = TryLoadModel("assets/models/kalanki_underpass.glb", kalankiUnderpass, renderer);
    hasSansadGuardBooth = TryLoadModel("assets/models/sansad_guard_booth.glb", sansadGuardBooth, renderer);
    hasNagpokhariNaga = TryLoadModel("assets/models/nagpokhari_naga.glb", nagpokhariNaga, renderer);
    hasNaxalBhagwati = TryLoadModel("assets/models/naxal_bhagwati.glb", naxalBhagwati, renderer);
    hasNaxalOfficeChiya = TryLoadModel("assets/models/naxal_office_chiya.glb", naxalOfficeChiya, renderer);
    hasKamalpokhariPavilion = TryLoadModel("assets/models/kamalpokhari_pavilion.glb", kamalpokhariPavilion, renderer);
    hasKathmanduFunPark = TryLoadModel("assets/models/kathmandu_fun_park.glb", kathmanduFunPark, renderer);
    hasShahidGate = TryLoadModel("assets/models/shahid_gate.glb", shahidGate, renderer);
    hasDashrathStadium = TryLoadModel("assets/models/dashrath_stadium.glb", dashrathStadium, renderer);
    hasLiverpoolCollege = TryLoadModel("assets/models/liverpool_college.glb", liverpoolCollege, renderer);

    hasStreetLamp = TryLoadModel("assets/models/streetlamp.glb", streetLamp, renderer);
    hasKtmTree = TryLoadModel("assets/models/ktm_tree.glb", ktmTree, renderer);
    hasBandaBarricade = TryLoadModel("assets/models/banda_barricade.glb", bandaBarricade, renderer);
    hasBusStand = TryLoadModel("assets/models/bus_stand.glb", busStand, renderer);

    facadeLitTex = BuildFacadeTexture(false);
    facadeDarkTex = BuildFacadeTexture(true);
    shopfrontTex = BuildShopfrontTexture();

    bool okRoad = false, okRoof = false, okGround = false;
    roadTex = TryLoadPhotoTexture("assets/textures/road_asphalt.jpg", okRoad, true);
    if (!okRoad) roadTex = BuildRoadTextureFallback();
    sidewalkTex = BuildSidewalkPaverTexture();

    roofTex = TryLoadPhotoTexture("assets/textures/roof_concrete.jpg", okRoof);
    if (!okRoof) roofTex = BuildConcreteTextureFallback(77113u, 196, true);

    groundTex = TryLoadPhotoTexture("assets/textures/ground_concrete.jpg", okGround);
    if (!okGround) groundTex = BuildConcreteTextureFallback(91823u, 178, true);

    billboardTex = BuildBillboardTexture();

    int lmCount = hasSansadBhawan + hasCivilHospital + hasSinghaDurbar +
                  hasNarayanhitiPalace + hasMaitigharMandala + hasSajanGarage + hasThamelArch +
                  hasDharahara + hasGhantaghar + hasAsanTemple + hasBoudhanath + hasSwayambhunath +
                  hasBaneshworAkashePul + hasEverestHotel + hasEyeplexMall + hasBaneshworTrafficBooth +
                  hasBijulibazarBridge + hasTiaTerminal + hasTiaDomesticTerminal + hasTiaHangar +
                  hasTiaCargoComplex + hasTiaFireStation + hasTiaParkingPlaza + hasTiaNamasteGate +
                  hasNepalPlane + hasDomesticPlane + hasTiaHelicopter +
                  hasKalankiUnderpass + hasSansadGuardBooth +
                  hasNagpokhariNaga + hasNaxalBhagwati + hasNaxalOfficeChiya +
                  hasKamalpokhariPavilion + hasKathmanduFunPark +
                  hasShahidGate + hasDashrathStadium + hasLiverpoolCollege;
    loaded = true;
    std::cout << "[Assets] Loaded " << okCount << "/12 real vehicle .glbs (incl. Safa Tempo & Scooter), "
              << charCount << "/4 rigged human .glbs, "
              << lmCount << "/37 hero Kathmandu landmarks, busStand=" << hasBusStand
              << ", Photo PBR textures (road=" << okRoad << ", roof=" << okRoof << ", ground=" << okGround << ").\n";
}

void GameAssets::Unload() {
    if (!loaded) return;
    for (int i = 0; i < 12; ++i) {
        if (vehicles[i].loaded) {
            UnloadModel(vehicles[i].model);
            vehicles[i].loaded = false;
        }
    }
    for (auto& rig : characters) {
        if (rig.loaded) {
            if (rig.anims && rig.animCount > 0) {
                UnloadModelAnimations(rig.anims, rig.animCount);
                rig.anims = nullptr;
                rig.animCount = 0;
            }
            UnloadModel(rig.model);
            rig.loaded = false;
        }
    }
    if (hasSansadBhawan) { UnloadModel(sansadBhawan); hasSansadBhawan = false; }
    if (hasCivilHospital) { UnloadModel(civilHospital); hasCivilHospital = false; }
    if (hasSinghaDurbar) { UnloadModel(singhaDurbar); hasSinghaDurbar = false; }
    if (hasNarayanhitiPalace) { UnloadModel(narayanhitiPalace); hasNarayanhitiPalace = false; }
    if (hasMaitigharMandala) { UnloadModel(maitigharMandala); hasMaitigharMandala = false; }
    if (hasSajanGarage) { UnloadModel(sajanGarage); hasSajanGarage = false; }
    if (hasThamelArch) { UnloadModel(thamelArch); hasThamelArch = false; }
    if (hasDharahara) { UnloadModel(dharahara); hasDharahara = false; }
    if (hasGhantaghar) { UnloadModel(ghantaghar); hasGhantaghar = false; }
    if (hasAsanTemple) { UnloadModel(asanTemple); hasAsanTemple = false; }
    if (hasBoudhanath) { UnloadModel(boudhanath); hasBoudhanath = false; }
    if (hasSwayambhunath) { UnloadModel(swayambhunath); hasSwayambhunath = false; }
    if (hasBaneshworAkashePul) { UnloadModel(baneshworAkashePul); hasBaneshworAkashePul = false; }
    if (hasEverestHotel) { UnloadModel(everestHotel); hasEverestHotel = false; }
    if (hasEyeplexMall) { UnloadModel(eyeplexMall); hasEyeplexMall = false; }
    if (hasBaneshworTrafficBooth) { UnloadModel(baneshworTrafficBooth); hasBaneshworTrafficBooth = false; }
    if (hasBijulibazarBridge) { UnloadModel(bijulibazarBridge); hasBijulibazarBridge = false; }
    if (hasTiaTerminal) { UnloadModel(tiaTerminal); hasTiaTerminal = false; }
    if (hasTiaDomesticTerminal) { UnloadModel(tiaDomesticTerminal); hasTiaDomesticTerminal = false; }
    if (hasTiaHangar) { UnloadModel(tiaHangar); hasTiaHangar = false; }
    if (hasTiaCargoComplex) { UnloadModel(tiaCargoComplex); hasTiaCargoComplex = false; }
    if (hasTiaFireStation) { UnloadModel(tiaFireStation); hasTiaFireStation = false; }
    if (hasTiaParkingPlaza) { UnloadModel(tiaParkingPlaza); hasTiaParkingPlaza = false; }
    if (hasTiaNamasteGate) { UnloadModel(tiaNamasteGate); hasTiaNamasteGate = false; }
    if (hasNepalPlane) { UnloadModel(nepalPlane); hasNepalPlane = false; }
    if (hasDomesticPlane) { UnloadModel(domesticPlane); hasDomesticPlane = false; }
    if (hasTiaHelicopter) { UnloadModel(tiaHelicopter); hasTiaHelicopter = false; }
    if (hasKalankiUnderpass) { UnloadModel(kalankiUnderpass); hasKalankiUnderpass = false; }
    if (hasSansadGuardBooth) { UnloadModel(sansadGuardBooth); hasSansadGuardBooth = false; }
    if (hasNagpokhariNaga) { UnloadModel(nagpokhariNaga); hasNagpokhariNaga = false; }
    if (hasNaxalBhagwati) { UnloadModel(naxalBhagwati); hasNaxalBhagwati = false; }
    if (hasNaxalOfficeChiya) { UnloadModel(naxalOfficeChiya); hasNaxalOfficeChiya = false; }
    if (hasKamalpokhariPavilion) { UnloadModel(kamalpokhariPavilion); hasKamalpokhariPavilion = false; }
    if (hasKathmanduFunPark) { UnloadModel(kathmanduFunPark); hasKathmanduFunPark = false; }
    if (hasShahidGate) { UnloadModel(shahidGate); hasShahidGate = false; }
    if (hasDashrathStadium) { UnloadModel(dashrathStadium); hasDashrathStadium = false; }
    if (hasLiverpoolCollege) { UnloadModel(liverpoolCollege); hasLiverpoolCollege = false; }
    if (hasStreetLamp) { UnloadModel(streetLamp); hasStreetLamp = false; }
    if (hasKtmTree) { UnloadModel(ktmTree); hasKtmTree = false; }
    if (hasBandaBarricade) { UnloadModel(bandaBarricade); hasBandaBarricade = false; }
    if (hasBusStand) { UnloadModel(busStand); hasBusStand = false; }

    UnloadTexture(facadeLitTex);
    UnloadTexture(facadeDarkTex);
    UnloadTexture(shopfrontTex);
    UnloadTexture(roadTex);
    UnloadTexture(sidewalkTex);
    UnloadTexture(roofTex);
    UnloadTexture(groundTex);
    UnloadTexture(billboardTex);
    loaded = false;
}

const VehicleModelSpec* GameAssets::GetVehicleSpec(VehicleType type) const {
    int idx = static_cast<int>(type);
    if (idx >= 0 && idx < 12 && vehicles[idx].loaded) {
        return &vehicles[idx];
    }
    return nullptr;
}

CharacterRig* GameAssets::GetCharacterRig(CharacterModelId id) const {
    int idx = static_cast<int>(id);
    if (idx >= 0 && idx < static_cast<int>(CharacterModelId::Count) && characters[idx].loaded) {
        return &characters[idx];
    }
    return nullptr;
}
