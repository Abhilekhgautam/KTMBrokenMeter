#!/usr/bin/env python3
"""
Generate lightweight vertex-colored PBR .glb landmark assets for the
Narayanhiti -> Nagpokhari -> Naxal Bhagwati -> Kamalpokhari loop and
Bhrikutimandap / Kathmandu Fun Park.
"""
import json
import math
import os
import struct


class GlbBuilder:
    def __init__(self):
        self.positions = []
        self.normals = []
        self.colors = []
        self.indices = []

    def add_quad(self, p0, p1, p2, p3, color, emissive=0.0):
        ux, uy, uz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        vx, vy, vz = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
        nx = uy * vz - uz * vy
        ny = uz * vx - ux * vz
        nz = ux * vy - uy * vx
        nl = math.sqrt(nx * nx + ny * ny + nz * nz)
        if nl < 1e-6:
            return
        nx, ny, nz = nx / nl, ny / nl, nz / nl

        r, g, b = color
        if emissive > 0.0:
            r = min(1.0, r + emissive * 0.25)
            g = min(1.0, g + emissive * 0.22)
            b = min(1.0, b + emissive * 0.16)
        base = len(self.positions)
        for p in (p0, p1, p2, p3):
            self.positions.append(p)
            self.normals.append((nx, ny, nz))
            self.colors.append((r, g, b, 1.0))
        self.indices.extend([base, base + 1, base + 2, base, base + 2, base + 3])

    def add_box(self, center, size, color, taper_top_x=1.0, taper_top_z=1.0, emissive=0.0):
        cx, cy, cz = center
        hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
        tx, tz = hx * taper_top_x, hz * taper_top_z
        b0 = (cx - hx, cy - hy, cz - hz)
        b1 = (cx + hx, cy - hy, cz - hz)
        b2 = (cx + hx, cy - hy, cz + hz)
        b3 = (cx - hx, cy - hy, cz + hz)
        t0 = (cx - tx, cy + hy, cz - tz)
        t1 = (cx + tx, cy + hy, cz - tz)
        t2 = (cx + tx, cy + hy, cz + tz)
        t3 = (cx - tx, cy + hy, cz + tz)
        self.add_quad(t0, t3, t2, t1, color, emissive)  # +Y
        self.add_quad(b0, b1, b2, b3, color, emissive)  # -Y
        self.add_quad(b3, b2, t2, t3, color, emissive)  # +Z
        self.add_quad(b1, b0, t0, t1, color, emissive)  # -Z
        self.add_quad(b2, b1, t1, t2, color, emissive)  # +X
        self.add_quad(b0, b3, t3, t0, color, emissive)  # -X

    def add_cylinder(self, center, r_bot, r_top, height, segs, color, emissive=0.0):
        cx, cy, cz = center
        y0, y1 = cy - height * 0.5, cy + height * 0.5
        for i in range(segs):
            a0 = (2.0 * math.pi * i) / segs
            a1 = (2.0 * math.pi * (i + 1)) / segs
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            p0 = (cx + c0 * r_bot, y0, cz + s0 * r_bot)
            p1 = (cx + c1 * r_bot, y0, cz + s1 * r_bot)
            p2 = (cx + c1 * r_top, y1, cz + s1 * r_top)
            p3 = (cx + c0 * r_top, y1, cz + s0 * r_top)
            self.add_quad(p0, p3, p2, p1, color, emissive)
            if r_top > 0.02:
                self.add_quad((cx, y1, cz), p3, p2, (cx, y1, cz), color, emissive)

    def add_rod(self, a, b, radius, color, emissive=0.0):
        """Add an oriented 4-sided strut between 3D points a and b."""
        dx, dy, dz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
        length = math.sqrt(dx * dx + dy * dy + dz * dz)
        if length < 1e-4:
            return
        ux, uy, uz = dx / length, dy / length, dz / length
        up = (0.0, 1.0, 0.0) if abs(uy) < 0.92 else (1.0, 0.0, 0.0)
        rx = uy * up[2] - uz * up[1]
        ry = uz * up[0] - ux * up[2]
        rz = ux * up[1] - uy * up[0]
        rl = math.sqrt(rx * rx + ry * ry + rz * rz)
        rx, ry, rz = rx / rl * radius, ry / rl * radius, rz / rl * radius
        fx = (uy * rz - uz * ry)
        fy = (uz * rx - ux * rz)
        fz = (ux * ry - uy * rx)
        fl = math.sqrt(fx * fx + fy * fy + fz * fz)
        fx, fy, fz = fx / fl * radius, fy / fl * radius, fz / fl * radius

        offs = [(rx + fx, ry + fy, rz + fz),
                (-rx + fx, -ry + fy, -rz + fz),
                (-rx - fx, -ry - fy, -rz - fz),
                (rx - fx, ry - fy, rz - fz)]
        pa = [(a[0] + o[0], a[1] + o[1], a[2] + o[2]) for o in offs]
        pb = [(b[0] + o[0], b[1] + o[1], b[2] + o[2]) for o in offs]
        for i in range(4):
            j = (i + 1) % 4
            self.add_quad(pa[i], pa[j], pb[j], pb[i], color, emissive)

    def save_glb(self, path):
        vcount = len(self.positions)
        icount = len(self.indices)
        pos_bytes = b"".join(struct.pack("<3f", *p) for p in self.positions)
        nrm_bytes = b"".join(struct.pack("<3f", *n) for n in self.normals)
        col_bytes = b"".join(struct.pack("<4f", *c) for c in self.colors)
        idx_bytes = b"".join(struct.pack("<I", i) for i in self.indices)

        def pad4(b):
            r = len(b) % 4
            return b + (b"\x00" * (4 - r) if r else b"")

        pos_bytes, nrm_bytes, col_bytes, idx_bytes = map(pad4, (pos_bytes, nrm_bytes, col_bytes, idx_bytes))
        o0 = 0
        o1 = o0 + len(pos_bytes)
        o2 = o1 + len(nrm_bytes)
        o3 = o2 + len(col_bytes)
        bin_blob = pos_bytes + nrm_bytes + col_bytes + idx_bytes

        xs = [p[0] for p in self.positions]
        ys = [p[1] for p in self.positions]
        zs = [p[2] for p in self.positions]

        gltf = {
            "asset": {"version": "2.0", "generator": "KTMBrokenMeter-KtmLoops"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0}],
            "materials": [{
                "name": "VertexPBR",
                "pbrMetallicRoughness": {"metallicFactor": 0.12, "roughnessFactor": 0.65},
                "doubleSided": True,
            }],
            "meshes": [{
                "primitives": [{
                    "attributes": {"POSITION": 0, "NORMAL": 1, "COLOR_0": 2},
                    "indices": 3,
                    "material": 0,
                }]
            }],
            "buffers": [{"byteLength": len(bin_blob)}],
            "bufferViews": [
                {"buffer": 0, "byteOffset": o0, "byteLength": len(pos_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": o1, "byteLength": len(nrm_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": o2, "byteLength": len(col_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": o3, "byteLength": len(idx_bytes), "target": 34963},
            ],
            "accessors": [
                {"bufferView": 0, "componentType": 5126, "count": vcount, "type": "VEC3",
                 "min": [min(xs), min(ys), min(zs)], "max": [max(xs), max(ys), max(zs)]},
                {"bufferView": 1, "componentType": 5126, "count": vcount, "type": "VEC3"},
                {"bufferView": 2, "componentType": 5126, "count": vcount, "type": "VEC4"},
                {"bufferView": 3, "componentType": 5125, "count": icount, "type": "SCALAR"},
            ],
        }
        jbytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(jbytes) % 4 != 0:
            jbytes += b" "
        total_len = 12 + 8 + len(jbytes) + 8 + len(bin_blob)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(struct.pack("<4sII", b"glTF", 2, total_len))
            f.write(struct.pack("<I4s", len(jbytes), b"JSON"))
            f.write(jbytes)
            f.write(struct.pack("<I4s", len(bin_blob), b"BIN\x00"))
            f.write(bin_blob)
        print(f"Wrote {path} ({icount // 3} tris, {os.path.getsize(path) // 1024} KB)")


def build_nagpokhari_naga(path):
    """Nagpokhari central sacred Golden Serpent (Naga) Pillar & Lotus Pedestal."""
    b = GlbBuilder()
    brick = (0.64, 0.25, 0.18)
    stone = (0.76, 0.72, 0.65)
    gold = (0.96, 0.78, 0.18)
    copper = (0.58, 0.34, 0.16)
    warm = (1.0, 0.86, 0.48)

    # Stepped circular red-brick & stone island plinth rising out of Nagpokhari pond
    b.add_cylinder((0.0, 0.55, 0.0), 4.8, 4.4, 1.1, 16, brick)
    b.add_cylinder((0.0, 1.35, 0.0), 3.6, 3.2, 0.6, 16, stone)
    b.add_cylinder((0.0, 1.90, 0.0), 2.3, 1.9, 0.55, 12, brick)
    b.add_cylinder((0.0, 2.35, 0.0), 1.6, 1.8, 0.45, 12, gold)

    # Tall iconic Golden Serpent (Naga) central column + coiled golden hood crown!
    b.add_cylinder((0.0, 5.8, 0.0), 0.72, 0.52, 6.8, 12, stone)
    b.add_cylinder((0.0, 9.5, 0.0), 0.85, 0.65, 0.8, 12, gold)
    # Sculpted flaring multi-hooded Naga canopy
    b.add_box((0.0, 11.1, 0.0), (2.4, 2.5, 0.95), gold, taper_top_x=0.78, emissive=0.45)
    b.add_box((0.0, 12.6, 0.0), (1.7, 0.9, 0.75), gold, taper_top_x=0.35, emissive=0.65)
    b.add_cylinder((0.0, 13.5, 0.0), 0.35, 0.06, 1.3, 10, warm, emissive=0.95)
    # Four corner stone guardian pillars & glowing oil lanterns around plinth
    for ax, az in ((3.1, 0), (-3.1, 0), (0, 3.1), (0, -3.1)):
        b.add_box((ax, 1.85, az), (0.55, 1.5, 0.55), stone)
        b.add_box((ax, 2.80, az), (0.42, 0.45, 0.42), warm, emissive=0.90)
        b.add_box((ax, 3.18, az), (0.68, 0.28, 0.68), copper, taper_top_x=0.25, taper_top_z=0.25)

    b.save_glb(path)


def build_naxal_bhagwati(path):
    """Naxal Bhagwati Mandir — Iconic 3-Tiered Newari Pagoda Temple & Sacred Courtyard."""
    b = GlbBuilder()
    brick = (0.64, 0.24, 0.17)
    dark_brick = (0.48, 0.18, 0.13)
    wood = (0.28, 0.16, 0.10)
    stone = (0.78, 0.74, 0.68)
    gold = (0.95, 0.76, 0.18)
    copper = (0.64, 0.36, 0.16)
    crimson = (0.78, 0.14, 0.16)
    warm = (1.0, 0.84, 0.46)

    # Sacred brick courtyard plinth & compound low wall
    b.add_box((0.0, 0.28, 0.0), (26.0, 0.56, 24.0), stone)
    b.add_box((0.0, 0.78, -1.0), (16.5, 0.65, 15.5), dark_brick)
    b.add_box((0.0, 1.35, -1.0), (13.5, 0.60, 12.5), brick)

    # Tier 1: Red-brick sanctum + carved timber colonnade + glowing inner shrine doorway
    b.add_box((0.0, 3.9, -1.0), (10.2, 4.6, 9.6), brick)
    b.add_box((0.0, 3.3, 3.9), (3.4, 3.2, 0.35), gold, emissive=0.55)  # Golden Torana doorway
    b.add_box((0.0, 3.1, 4.08), (2.2, 2.4, 0.20), warm, emissive=0.90)  # Glowing shrine sanctum
    # Carved dark wood perimeter struts
    for sx in (-4.4, -2.2, 2.2, 4.4):
        b.add_box((sx, 3.7, 4.0), (0.38, 4.2, 0.38), wood)
        b.add_box((sx, 3.7, -6.0), (0.38, 4.2, 0.38), wood)
    # Tier 1 wide overhanging sloping copper/gold pagoda roof
    b.add_box((0.0, 6.8, -1.0), (14.8, 1.85, 14.0), copper, taper_top_x=0.64, taper_top_z=0.64)
    b.add_box((0.0, 6.0, -1.0), (15.1, 0.22, 14.3), gold)

    # Tier 2: Upper carved sanctum + golden roof
    b.add_box((0.0, 9.1, -1.0), (7.6, 3.2, 7.2), brick)
    b.add_box((0.0, 9.1, 2.68), (2.4, 1.6, 0.25), wood)
    b.add_box((0.0, 11.4, -1.0), (11.6, 1.75, 11.0), gold, taper_top_x=0.58, taper_top_z=0.58, emissive=0.20)

    # Tier 3: Top golden pagoda tier + Gajur spire
    b.add_box((0.0, 13.2, -1.0), (5.0, 2.2, 4.8), brick)
    b.add_box((0.0, 15.1, -1.0), (8.2, 1.75, 7.8), gold, taper_top_x=0.22, taper_top_z=0.22, emissive=0.35)
    b.add_cylinder((0.0, 17.4, -1.0), 0.72, 0.12, 3.2, 12, gold, emissive=0.90)

    # Front Ceremonial Brass Bell Gate Arch & Twin Stone Guardian Lions (+Z side)
    b.add_box((-4.2, 2.8, 9.6), (1.0, 5.0, 1.0), brick)
    b.add_box(( 4.2, 2.8, 9.6), (1.0, 5.0, 1.0), brick)
    b.add_box(( 0.0, 5.6, 9.6), (10.4, 1.1, 1.3), crimson)
    b.add_box(( 0.0, 6.45, 9.6), (11.2, 0.75, 1.7), gold, taper_top_x=0.72, taper_top_z=0.45)
    # Hanging temple bell
    b.add_cylinder((0.0, 4.35, 9.6), 0.55, 0.28, 0.95, 10, gold, emissive=0.45)
    # Twin stone lions & crimson ceremonial banners
    for lx in (-2.4, 2.4):
        b.add_box((lx, 1.1, 7.2), (1.1, 1.2, 1.5), stone)
        b.add_box((lx, 1.9, 7.5), (0.8, 0.85, 0.9), stone)
    # Low perimeter courtyard walls on left/right/back with glowing oil-lamp niches
    b.add_box((-12.5, 1.15, 0.0), (0.8, 1.8, 23.0), brick)
    b.add_box(( 12.5, 1.15, 0.0), (0.8, 1.8, 23.0), brick)
    b.add_box((  0.0, 1.15,-11.5), (25.5, 1.8, 0.8), brick)
    for lx in (-9.0, -5.0, 5.0, 9.0):
        b.add_box((lx, 1.35, 10.6), (0.45, 0.55, 0.45), warm, emissive=0.85)

    b.save_glb(path)


def build_naxal_office_chiya(path):
    """
    Discoverable Naxal side-street block:
    Left (-X): Contemporary 4-storey Kathmandu tech office (Hexa Business / Guardware Australia).
    Right (+X): Cozy street-side tea cafe (Chiya O'Clock) with wooden awning, counter & glowing bulbs!
    """
    b = GlbBuilder()
    slate = (0.20, 0.24, 0.30)
    cream = (0.90, 0.88, 0.83)
    brick = (0.64, 0.32, 0.22)
    glass = (0.22, 0.42, 0.56)
    warm_office = (0.98, 0.88, 0.64)
    teal_accent = (0.14, 0.56, 0.58)
    wood = (0.46, 0.28, 0.16)
    dark_wood = (0.28, 0.16, 0.10)
    cafe_amber = (1.0, 0.80, 0.38)
    cafe_green = (0.18, 0.44, 0.28)
    paving = (0.66, 0.64, 0.60)

    # Shared paved corner courtyard deck
    b.add_box((0.0, 0.18, 0.0), (34.0, 0.36, 20.0), paving)

    # --- LEFT (-X): Hexa Business / Guardware Australia 4-Storey Corporate Office (-6.5, y, 0) ---
    ox = -6.5
    b.add_box((ox, 7.6, -1.0), (16.0, 14.8, 12.0), cream)
    b.add_box((ox - 5.4, 7.6, 5.05), (4.6, 14.6, 0.55), brick)  # Warm brick architectural bay
    b.add_box((ox + 2.2, 7.6, 5.05), (9.8, 13.8, 0.45), slate)  # Sleek dark-slate curtain wall frame
    # Floor-to-ceiling office ribbon windows across 4 floors (some warmly lit!)
    for fl in range(4):
        fy = 2.4 + fl * 3.4
        em = 0.65 if fl in (0, 2) else 0.20
        col = warm_office if fl in (0, 2) else glass
        b.add_box((ox + 2.2, fy, 5.32), (8.6, 2.1, 0.16), col, emissive=em)
        b.add_box((ox - 5.4, fy, 5.38), (2.6, 1.8, 0.16), glass, emissive=0.15)
        # Side & rear windows
        b.add_box((ox - 8.08, fy, -1.0), (0.16, 1.9, 7.6), glass, emissive=0.25)
        b.add_box((ox + 8.08, fy, -1.0), (0.16, 1.9, 7.6), glass, emissive=0.25)
    # Modern teal/slate corporate fascia & cantilevered entrance canopy
    b.add_box((ox, 15.25, -1.0), (16.8, 0.75, 12.8), slate)
    b.add_box((ox + 2.2, 14.4, 5.42), (8.8, 0.55, 0.25), teal_accent, emissive=0.45)
    b.add_box((ox + 2.2, 3.85, 6.2), (6.4, 0.32, 2.2), slate)
    b.add_box((ox - 0.8, 1.95, 7.0), (0.28, 3.6, 0.28), slate)
    b.add_box((ox + 5.2, 1.95, 7.0), (0.28, 3.6, 0.28), slate)
    # Rooftop glass conference terrace & solar pergola
    b.add_box((ox - 2.5, 16.7, -2.5), (8.5, 2.3, 6.5), slate)
    b.add_box((ox - 2.5, 16.7, 0.82), (6.8, 1.6, 0.18), warm_office, emissive=0.45)

    # --- RIGHT (+X): Chiya O'Clock Cozy Street-Side Tea Cafe (+9.2, y, 0.5) ---
    cx = 9.2
    # Warm timber-and-brick cafe pavilion (2-storey cozy Kathmandu hangout!)
    b.add_box((cx, 2.8, -1.2), (10.8, 5.2, 9.2), brick)
    b.add_box((cx, 5.55, -1.2), (11.4, 0.45, 9.8), dark_wood)
    # Warm glowing ground-floor tea bar & open serving window
    b.add_box((cx, 2.2, 3.45), (8.6, 3.0, 0.28), cafe_amber, emissive=0.88)
    b.add_box((cx, 1.25, 3.85), (7.6, 1.1, 0.85), wood)  # Outdoor wooden tea counter
    # Iconic striped green & warm-timber cafe awning + signboard fascia
    b.add_box((cx, 4.15, 4.9), (9.8, 0.35, 3.0), cafe_green)
    b.add_box((cx, 4.65, 3.6), (7.2, 0.95, 0.25), dark_wood)
    b.add_box((cx, 4.65, 3.78), (6.4, 0.58, 0.14), cafe_amber, emissive=0.92)  # Glowing Chiya sign board!
    # Cozy rooftop open-air chiya terrace with wooden pergola & warm string bulbs!
    b.add_box((cx, 6.45, 3.4), (10.6, 1.1, 0.18), dark_wood)
    b.add_box((cx - 5.2, 6.45, -1.2), (0.18, 1.1, 9.2), dark_wood)
    b.add_box((cx + 5.2, 6.45, -1.2), (0.18, 1.1, 9.2), dark_wood)
    for px in (cx - 4.4, cx + 4.4):
        for pz in (-4.8, 2.6):
            b.add_box((px, 7.1, pz), (0.24, 2.8, 0.24), dark_wood)
    for bx in (-3.6, -1.2, 1.2, 3.6):
        b.add_box((cx + bx, 8.45, -1.1), (0.18, 0.18, 7.8), wood)
        b.add_box((cx + bx, 8.22, 2.2), (0.24, 0.24, 0.24), cafe_amber, emissive=0.98)
    # Outdoor street-side wooden chiya tables & stools right beside the office!
    for tx in (cx - 3.0, cx + 0.2, cx + 3.4):
        b.add_box((tx, 0.92, 6.4), (1.35, 0.14, 1.15), wood)
        b.add_box((tx, 0.50, 6.4), (0.20, 0.72, 0.20), dark_wood)
        for sx in (-0.95, 0.95):
            b.add_box((tx + sx, 0.52, 6.4), (0.42, 0.58, 0.42), wood)
    # Glowing festoon lights strung along awning front
    for lx in (-4.0, -2.0, 0.0, 2.0, 4.0):
        b.add_box((cx + lx, 3.85, 6.35), (0.22, 0.22, 0.22), cafe_amber, emissive=0.98)

    b.save_glb(path)


def build_kamalpokhari_pavilion(path):
    """Kamalpokhari iconic Central Lotus Monument & Carved Nepali Chhatri Pavilion."""
    b = GlbBuilder()
    stone = (0.78, 0.74, 0.66)
    brick = (0.64, 0.26, 0.18)
    lotus_pink = (0.94, 0.46, 0.62)
    lotus_leaf = (0.18, 0.50, 0.24)
    gold = (0.96, 0.78, 0.20)
    copper = (0.62, 0.34, 0.16)
    wood = (0.30, 0.18, 0.10)
    warm = (1.0, 0.86, 0.48)

    # Stepped octagonal lotus-pond island plinth
    b.add_cylinder((0.0, 0.65, 0.0), 7.8, 7.2, 1.3, 16, brick)
    b.add_cylinder((0.0, 1.55, 0.0), 6.2, 5.8, 0.6, 16, stone)

    # Ring of blooming sculpted lotus petals & lily pads around the central pavilion
    for i in range(12):
        ang = (2.0 * math.pi * i) / 12.0
        px, pz = math.cos(ang) * 4.4, math.sin(ang) * 4.4
        b.add_box((px, 2.05, pz), (1.35, 0.55, 1.15), lotus_pink, taper_top_x=0.35, taper_top_z=0.35, emissive=0.25)
        lx, lz = math.cos(ang + 0.25) * 9.5, math.sin(ang + 0.25) * 9.5
        b.add_cylinder((lx, 0.18, lz), 1.35, 1.35, 0.12, 8, lotus_leaf)

    # Traditional 8-pillar carved Chhatri pavilion rising from the lotus plinth
    for i in range(8):
        ang = (2.0 * math.pi * i) / 8.0
        px, pz = math.cos(ang) * 3.1, math.sin(ang) * 3.1
        b.add_cylinder((px, 4.1, pz), 0.24, 0.20, 4.6, 8, wood)
    # Central glowing golden lotus core inside pavilion
    b.add_cylinder((0.0, 3.1, 0.0), 1.4, 0.85, 2.4, 12, gold, emissive=0.75)
    b.add_cylinder((0.0, 4.5, 0.0), 0.9, 0.45, 0.9, 10, warm, emissive=0.95)
    # Double-tiered copper & gold Nepali chhatri roof + pinnacle spire
    b.add_cylinder((0.0, 7.1, 0.0), 5.6, 2.4, 1.8, 12, copper)
    b.add_cylinder((0.0, 8.6, 0.0), 3.4, 0.65, 1.6, 12, gold, emissive=0.35)
    b.add_cylinder((0.0, 10.4, 0.0), 0.36, 0.06, 2.2, 10, gold, emissive=0.95)

    b.save_glb(path)


def build_kathmandu_fun_park(path):
    """Kathmandu Fun Park (Bhrikutimandap) — Iconic Ferris Wheel, Carousel & Carnival Entrance!"""
    b = GlbBuilder()
    steel = (0.78, 0.82, 0.88)
    blue = (0.16, 0.48, 0.84)
    red = (0.88, 0.20, 0.22)
    yellow = (0.96, 0.80, 0.18)
    green = (0.18, 0.66, 0.36)
    purple = (0.62, 0.28, 0.76)
    white = (0.94, 0.94, 0.92)
    warm = (1.0, 0.88, 0.50)
    paving = (0.72, 0.70, 0.66)

    # Festive Fun Park plaza plinth
    b.add_box((0.0, 0.22, 0.0), (54.0, 0.44, 48.0), paving)

    # --- 1. Iconic 26m Tall Kathmandu Fun Park Ferris Wheel (Rote Ping) at (-8, y, -4) ---
    fx, fy, fz = -8.0, 14.5, -4.0
    wheel_r = 11.2
    # Twin A-frame steel support legs
    for side_z in (-2.4, 2.4):
        b.add_rod((fx - 6.8, 0.4, fz + side_z * 1.45), (fx, fy, fz + side_z), 0.34, blue)
        b.add_rod((fx + 6.8, 0.4, fz + side_z * 1.45), (fx, fy, fz + side_z), 0.34, blue)
    # Central axle hub
    b.add_box((fx, fy, fz), (1.8, 1.8, 5.4), yellow, emissive=0.45)

    gondola_cols = [red, yellow, blue, green, purple, red, yellow, blue, green, purple, red, yellow]
    n_gond = 12
    for i in range(n_gond):
        a0 = (2.0 * math.pi * i) / n_gond
        a1 = (2.0 * math.pi * (i + 1)) / n_gond
        p0x, p0y = fx + math.cos(a0) * wheel_r, fy + math.sin(a0) * wheel_r
        p1x, p1y = fx + math.cos(a1) * wheel_r, fy + math.sin(a1) * wheel_r
        # Twin rim rings + spokes
        for rz in (-1.4, 1.4):
            b.add_rod((p0x, p0y, fz + rz), (p1x, p1y, fz + rz), 0.16, white, emissive=0.35)
            b.add_rod((fx, fy, fz + rz), (p0x, p0y, fz + rz), 0.10, steel)
        # Hanging colorful gondola cabin!
        gc = gondola_cols[i % len(gondola_cols)]
        b.add_box((p0x, p0y - 1.3, fz), (1.7, 1.6, 2.1), gc, emissive=0.30)
        b.add_box((p0x, p0y - 0.35, fz), (1.9, 0.25, 2.3), warm, emissive=0.80)

    # --- 2. Colorful Carousel / Merry-Go-Round Pavilion at (+14, y, -4) ---
    cx, cz = 14.0, -4.0
    b.add_cylinder((cx, 0.65, cz), 7.8, 7.5, 0.9, 16, red)
    b.add_cylinder((cx, 4.2, cz), 1.4, 1.2, 6.4, 12, yellow)
    for i in range(8):
        ang = (2.0 * math.pi * i) / 8.0
        px, pz = cx + math.cos(ang) * 5.8, cz + math.sin(ang) * 5.8
        b.add_cylinder((px, 3.8, pz), 0.12, 0.12, 5.4, 6, white)
        b.add_box((px, 2.2, pz), (0.95, 0.85, 1.5), gondola_cols[i % len(gondola_cols)])
    # Striped circus tent conical roof
    b.add_cylinder((cx, 7.6, cz), 8.6, 1.2, 3.2, 16, red)
    b.add_cylinder((cx, 6.1, cz), 8.7, 8.7, 0.55, 16, yellow, emissive=0.55)
    b.add_cylinder((cx, 9.9, cz), 0.35, 0.08, 1.8, 8, warm, emissive=0.95)

    # --- 3. Festive Kathmandu Fun Park Entry Arch & Ticket Booth (+Z front at z=+20) ---
    b.add_box((-7.5, 3.6, 20.0), (1.6, 7.0, 1.6), blue)
    b.add_box(( 7.5, 3.6, 20.0), (1.6, 7.0, 1.6), blue)
    b.add_box(( 0.0, 7.2, 20.0), (18.2, 2.0, 1.8), red)
    b.add_box(( 0.0, 7.2, 20.95), (15.0, 1.15, 0.25), yellow, emissive=0.85)
    b.add_box(( 0.0, 8.7, 20.0), (11.0, 1.2, 1.4), yellow, taper_top_x=0.35)
    # Ticket booth & snack kiosks flanking entrance
    b.add_box((-14.5, 2.0, 15.0), (5.5, 3.6, 4.2), green)
    b.add_box((-14.5, 4.1, 15.0), (6.2, 0.7, 4.8), yellow)
    b.add_box(( 14.5, 2.0, 15.0), (5.5, 3.6, 4.2), purple)
    b.add_box(( 14.5, 4.1, 15.0), (6.2, 0.7, 4.8), warm, emissive=0.45)

    b.save_glb(path)


def build_shahid_gate(path):
    """
    Real Shahid Gate (शहीद गेट), Kathmandu:
    Circular stepped marble & flowerbed roundabout island (radius 13.5m),
    grand white Neoclassical Triumphal Memorial Arch with fluted columns,
    4 bronze martyr statues on marble pedestals (Shukraraj Shastri, Dharmabhakta Mathema,
    Gangalal Shrestha, Dashrath Chand), crowning central spire & warm night uplighting!
    """
    b = GlbBuilder()
    marble = (0.94, 0.93, 0.89)
    cream = (0.87, 0.85, 0.80)
    granite = (0.58, 0.57, 0.54)
    gold = (0.92, 0.75, 0.24)
    bronze = (0.36, 0.27, 0.18)
    grass = (0.22, 0.52, 0.24)
    flower_red = (0.86, 0.22, 0.20)
    flower_gold = (0.95, 0.72, 0.16)
    iron = (0.16, 0.18, 0.22)
    crimson = (0.84, 0.10, 0.22)
    nepal_blue = (0.06, 0.24, 0.58)
    warm_glow = (1.0, 0.86, 0.48)

    # 1. Stepped circular roundabout plinth & manicured martyr garden island (radius 13.5m)
    b.add_cylinder((0.0, 0.28, 0.0), 13.8, 13.4, 0.56, 28, granite)
    b.add_cylinder((0.0, 0.62, 0.0), 12.2, 12.0, 0.24, 28, grass)
    # Concentric marigold & rhododendron flowerbeds around the monument
    for i in range(16):
        ang = (2.0 * math.pi * i) / 16.0
        fx, fz = math.cos(ang) * 10.6, math.sin(ang) * 10.6
        b.add_cylinder((fx, 0.82, fz), 0.72, 0.55, 0.32, 8, flower_red if i % 2 == 0 else flower_gold)
        # Perimeter wrought-iron fence posts around the roundabout island
        px, pz = math.cos(ang) * 12.9, math.sin(ang) * 12.9
        b.add_box((px, 1.05, pz), (0.14, 1.1, 0.14), iron)
    # Stepped white marble central podium beneath the arch
    b.add_box((0.0, 0.95, 0.0), (15.6, 0.55, 9.2), marble)
    b.add_box((0.0, 1.45, 0.0), (13.8, 0.50, 7.6), cream)
    b.add_box((0.0, 1.90, 0.0), (12.4, 0.42, 6.4), marble)

    # 2. Iconic Twin White Neoclassical Triumphal Arch Piers (spanning along X, facing +/-Z traffic!)
    for sx in (-4.4, 4.4):
        # Heavy stone base block
        b.add_box((sx, 3.2, 0.0), (3.4, 2.3, 4.2), cream)
        # Main vertical pier shaft
        b.add_box((sx, 7.4, 0.0), (2.9, 6.6, 3.5), marble)
        # Fluted Corinthian corner pilasters + gold capitals on front & back faces
        for px in (-1.25, 1.25):
            for pz in (-1.78, 1.78):
                b.add_cylinder((sx + px, 7.4, pz), 0.24, 0.22, 6.4, 10, marble)
                b.add_box((sx + px, 10.75, pz), (0.62, 0.36, 0.62), gold)
        # Molded arch springer cornice
        b.add_box((sx, 10.95, 0.0), (3.5, 0.48, 4.2), cream)

    # 3. Vaulted Central Archway & Grand Entablature
    # Semicircular arch voussoir blocks arching cleanly between x=-3.0 and x=+3.0
    arch_segs = 10
    for i in range(arch_segs):
        t0 = i / arch_segs
        t1 = (i + 1) / arch_segs
        tm = 0.5 * (t0 + t1)
        ang = math.pi * (1.0 - tm)
        ax = math.cos(ang) * 3.1
        ay = 8.4 + math.sin(ang) * 2.55
        b.add_box((ax, ay, 0.0), (1.05, 0.85, 3.45), marble)
    # Solid upper spandrel & entablature beam
    b.add_box((0.0, 11.95, 0.0), (12.8, 1.75, 3.9), marble)
    b.add_box((0.0, 12.95, 0.0), (13.5, 0.52, 4.4), cream)
    # Golden inscribed frieze plaques on both N & S faces ("शहीद गेट")
    b.add_box((0.0, 11.95,  2.02), (7.6, 0.92, 0.14), gold, emissive=0.45)
    b.add_box((0.0, 11.95, -2.02), (7.6, 0.92, 0.14), gold, emissive=0.45)
    # Stepped Attic Pedestal & Crowning Memorial Spire / Kalash Finial
    b.add_box((0.0, 13.85, 0.0), (8.6, 1.35, 3.4), marble)
    b.add_box((0.0, 14.95, 0.0), (5.2, 0.95, 2.8), cream)
    b.add_box((0.0, 16.40, 0.0), (2.4, 2.1, 2.2), marble, taper_top_x=0.72, taper_top_z=0.72)
    b.add_cylinder((0.0, 18.25, 0.0), 0.72, 0.18, 1.85, 12, gold, emissive=0.35)
    b.add_cylinder((0.0, 19.65, 0.0), 0.10, 0.06, 2.8, 8, marble)
    # Crimson & blue Nepali national pennant atop Shahid Gate!
    b.add_box((0.75, 20.55, 0.0), (1.45, 0.65, 0.08), crimson)
    b.add_box((0.82, 19.95, 0.0), (1.60, 0.68, 0.08), nepal_blue)

    # 4. Four Bronze Martyr Statues on Stepped Marble Pedestals (4 Martyrs of 1997 BS!)
    martyr_positions = [(-2.0, 2.2), (2.0, 2.2), (-2.0, -2.2), (2.0, -2.2)]
    for mx, mz in martyr_positions:
        # Pedestal
        b.add_box((mx, 2.65, mz), (1.15, 1.15, 1.15), marble)
        b.add_box((mx, 3.28, mz), (1.30, 0.16, 1.30), gold)
        # Bronze martyr figure (legs, coat torso, shoulders, head)
        b.add_cylinder((mx, 3.95, mz), 0.28, 0.24, 1.18, 8, bronze)
        b.add_box((mx, 4.78, mz), (0.62, 0.72, 0.36), bronze)
        b.add_cylinder((mx, 5.36, mz), 0.22, 0.20, 0.44, 10, bronze)
    # Central memorial urn & warm ceremonial uplights under the arch vault
    b.add_cylinder((0.0, 2.75, 0.0), 0.85, 0.65, 1.35, 12, marble)
    b.add_cylinder((0.0, 3.70, 0.0), 0.48, 0.20, 0.65, 10, gold, emissive=0.55)
    for lx in (-4.4, 0.0, 4.4):
        for lz in (-2.5, 2.5):
            b.add_box((lx, 2.18, lz), (0.45, 0.18, 0.45), warm_glow, emissive=0.92)

    b.save_glb(path)


def build_dashrath_stadium(path):
    """
    Dashrath Rangasala (National Stadium, Tripureshwor, Kathmandu):
    92m (X) x 118m (Z) full national stadium bowl:
    - FIFA-green football pitch with white lines, center circle & twin goalposts
    - Brick-red 8-lane athletic running track
    - 360-degree tiered concrete spectator stands with Nepal crimson/blue/gold seating bands
    - Iconic curved white-and-blue cantilevered West VIP Parapet canopy roof (-X facing Kanti Path)
    - 4 towering 34m stadium floodlight masts with glowing night lamp banks!
    """
    b = GlbBuilder()
    turf_a = (0.16, 0.56, 0.22)
    turf_b = (0.13, 0.49, 0.19)
    line_white = (0.95, 0.96, 0.94)
    track_red = (0.68, 0.24, 0.18)
    concrete = (0.74, 0.73, 0.70)
    conc_dark = (0.50, 0.50, 0.52)
    seat_red = (0.78, 0.16, 0.18)
    seat_blue = (0.12, 0.34, 0.64)
    seat_gold = (0.88, 0.70, 0.18)
    canopy_white = (0.93, 0.95, 0.97)
    canopy_blue = (0.14, 0.40, 0.72)
    brick_wall = (0.62, 0.30, 0.22)
    steel = (0.34, 0.38, 0.44)
    flood_glow = (1.0, 0.97, 0.86)

    # 1. Outer Stadium Plinth & Red Oval Athletic Track (68m x 94m inner field zone)
    b.add_box((0.0, 0.16, 0.0), (92.0, 0.32, 118.0), concrete)
    b.add_box((0.0, 0.36, 0.0), (62.0, 0.18, 88.0), track_red)
    # Semicircular track end-caps
    b.add_cylinder((0.0, 0.36, -34.0), 27.0, 27.0, 0.18, 24, track_red)
    b.add_cylinder((0.0, 0.36,  34.0), 27.0, 27.0, 0.18, 24, track_red)

    # 2. Lush Striped Football Pitch (46m x 72m) + White Touchlines & Goalposts
    for si in range(9):
        sz = -32.0 + si * 8.0
        b.add_box((0.0, 0.48, sz), (46.0, 0.12, 8.02), turf_a if si % 2 == 0 else turf_b)
    # White touchlines, halfway line & penalty boxes
    b.add_box(( 22.8, 0.56, 0.0), (0.35, 0.06, 72.0), line_white)
    b.add_box((-22.8, 0.56, 0.0), (0.35, 0.06, 72.0), line_white)
    b.add_box((0.0, 0.56,  35.8), (46.0, 0.06, 0.35), line_white)
    b.add_box((0.0, 0.56, -35.8), (46.0, 0.06, 0.35), line_white)
    b.add_box((0.0, 0.56,   0.0), (46.0, 0.06, 0.35), line_white)
    b.add_cylinder((0.0, 0.56, 0.0), 6.2, 6.2, 0.05, 20, line_white)
    b.add_cylinder((0.0, 0.57, 0.0), 5.7, 5.7, 0.05, 20, turf_a)
    # Penalty area boxes & twin white football goalposts at N & S ends
    for gz in (-35.8, 35.8):
        sgn = -1.0 if gz > 0 else 1.0
        b.add_box((0.0, 0.56, gz + sgn * 10.5), (22.0, 0.06, 0.32), line_white)
        b.add_box((-11.0, 0.56, gz + sgn * 5.25), (0.32, 0.06, 10.5), line_white)
        b.add_box(( 11.0, 0.56, gz + sgn * 5.25), (0.32, 0.06, 10.5), line_white)
        # Goalposts & crossbar
        b.add_box((-3.6, 1.85, gz), (0.22, 2.6, 0.22), line_white)
        b.add_box(( 3.6, 1.85, gz), (0.22, 2.6, 0.22), line_white)
        b.add_box(( 0.0, 3.10, gz), (7.4, 0.22, 0.22), line_white)

    # 3. 360-Degree Tiered Concrete Spectator Bowl (West VIP, East Open Parapet, North & South Curves)
    tier_cols = [seat_blue, seat_red, seat_gold, seat_red, seat_blue]
    for t in range(5):
        h = 1.6 + t * 2.1
        # West VIP Stand (-X) & East Stand (+X)
        for sx in (-1.0, 1.0):
            x_pos = sx * (33.0 + t * 2.75)
            b.add_box((x_pos, h * 0.5 + 0.3, 0.0), (2.9, h, 88.0 + t * 4.2), concrete)
            b.add_box((x_pos - sx * 0.35, h + 0.42, 0.0), (2.2, 0.26, 87.0 + t * 4.0), tier_cols[t])
        # North (-Z) & South (+Z) Curved End Stands
        for sz in (-1.0, 1.0):
            z_pos = sz * (45.5 + t * 2.75)
            b.add_box((0.0, h * 0.5 + 0.3, z_pos), (66.0 + t * 5.2, h, 2.9), concrete)
            b.add_box((0.0, h + 0.42, z_pos - sz * 0.35), (65.0 + t * 5.0, 0.26, 2.2), tier_cols[t])

    # Outer brick-and-concrete stadium facade walls wrapping all 4 sides
    b.add_box((-45.2, 6.4,   0.0), (1.4, 12.2, 114.0), brick_wall)
    b.add_box(( 45.2, 6.4,   0.0), (1.4, 12.2, 114.0), brick_wall)
    b.add_box((  0.0, 6.4, -58.2), (91.0, 12.2,  1.4), brick_wall)
    b.add_box((  0.0, 6.4,  58.2), (91.0, 12.2,  1.4), brick_wall)
    # Exterior vertical structural buttress fins along West & East facades
    for bz in range(-48, 52, 12):
        b.add_box((-45.9, 6.8, float(bz)), (1.1, 13.0, 1.0), concrete)
        b.add_box(( 45.9, 6.8, float(bz)), (1.1, 13.0, 1.0), concrete)
    # Iconic Tripureshwor National Sports Council Main Entrance Arch on West-South facade!
    b.add_box((-46.2, 5.2, 26.0), (2.2, 9.8, 16.0), concrete)
    b.add_box((-47.4, 8.6, 26.0), (0.6, 2.0, 13.5), canopy_blue, emissive=0.45)

    # 4. Iconic Curved White-and-Blue Cantilevered VIP West Parapet Roof (-X side) + East Roof Canopy!
    # West VIP sweeping canopy roof
    b.add_box((-36.5, 17.6, 0.0), (18.5, 0.65, 86.0), canopy_white)
    b.add_box((-27.8, 17.3, 0.0), (2.0, 1.15, 86.5), canopy_blue)
    b.add_box((-45.2, 15.8, 0.0), (1.8, 3.8, 86.0), conc_dark)
    # VIP press-box glowing glass ribbon below the West canopy
    b.add_box((-42.6, 13.2, 0.0), (2.6, 2.6, 36.0), flood_glow, emissive=0.55)
    # Curved roof steel truss ribs along the West VIP canopy
    for rz in range(-38, 42, 11):
        b.add_rod((-45.0, 12.5, float(rz)), (-28.5, 17.5, float(rz)), 0.34, steel)
        b.add_rod((-45.0, 17.6, float(rz)), (-28.5, 17.5, float(rz)), 0.28, steel)
    # East Parapet blue-trimmed roof canopy (Dashrath Rangasala post-2019 SAG renovation!)
    b.add_box((37.5, 16.2, 0.0), (16.5, 0.60, 78.0), canopy_white)
    b.add_box((29.6, 15.9, 0.0), (1.8, 1.05, 78.5), canopy_blue)
    # Digital LED Scoreboard on North Stand
    b.add_box((0.0, 15.2, -55.0), (18.0, 5.4, 1.2), steel)
    b.add_box((0.0, 15.2, -54.3), (16.2, 4.2, 0.22), flood_glow, emissive=0.88)

    # 5. Four Iconic Towering Dashrath Stadium Floodlight Masts (34m tall at the 4 corners!)
    for fx, fz in [(-42.0, -52.0), (42.0, -52.0), (-42.0, 52.0), (42.0, 52.0)]:
        b.add_cylinder((fx, 17.5, fz), 1.35, 0.72, 34.0, 10, steel)
        # Diagonal floodlight head bank facing inward toward pitch center
        ix = -1.0 if fx > 0 else 1.0
        iz = -1.0 if fz > 0 else 1.0
        b.add_box((fx + ix * 0.8, 33.8, fz + iz * 0.8), (6.4, 5.2, 1.2), steel)
        b.add_box((fx + ix * 1.4, 33.8, fz + iz * 1.4), (5.8, 4.4, 0.35), flood_glow, emissive=0.98)

    b.save_glb(path)


if __name__ == "__main__":
    out_dir = os.path.join("assets", "models")
    build_nagpokhari_naga(os.path.join(out_dir, "nagpokhari_naga.glb"))
    build_naxal_bhagwati(os.path.join(out_dir, "naxal_bhagwati.glb"))
    build_naxal_office_chiya(os.path.join(out_dir, "naxal_office_chiya.glb"))
    build_kamalpokhari_pavilion(os.path.join(out_dir, "kamalpokhari_pavilion.glb"))
    build_kathmandu_fun_park(os.path.join(out_dir, "kathmandu_fun_park.glb"))
    build_shahid_gate(os.path.join(out_dir, "shahid_gate.glb"))
    build_dashrath_stadium(os.path.join(out_dir, "dashrath_stadium.glb"))
