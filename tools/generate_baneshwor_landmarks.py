#!/usr/bin/env python3
"""
Generates authentic, street-level New Baneshwor Chowk & Kathmandu 3D GLB assets
(pure Python stdlib, zero external deps, vertex-colored PBR):
  1. assets/models/baneshwor_akashe_pul.glb   — 38m New Baneshwor steel arch-truss overhead bridge
  2. assets/models/everest_hotel.glb          — 7-storey red-brick The Everest Hotel
  3. assets/models/eyeplex_mall.glb           — 9-storey modern glass-curtain Baneshwor mall/bank tower
  4. assets/models/baneshwor_traffic_booth.glb — Blue-and-white Nepal Traffic Police chowk booth + signals
  5. assets/models/sajha_bus.glb              — Iconic green-and-white Sajha Yatayat city bus
"""

import json
import math
import os
import struct


class MeshBuilder:
    def __init__(self):
        self.positions = []
        self.normals = []
        self.colors = []
        self.indices = []

    def add_tri(self, p0, p1, p2, col, normal=None):
        if normal is None:
            ux, uy, uz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
            vx, vy, vz = p2[0] - p0[0], p2[1] - p0[1], p2[2] - p0[2]
            nx = uy * vz - uz * vy
            ny = uz * vx - ux * vz
            nz = ux * vy - uy * vx
            ln = math.sqrt(nx * nx + ny * ny + nz * nz)
            if ln < 1e-7:
                return
            normal = (nx / ln, ny / ln, nz / ln)
        base = len(self.positions)
        r, g, b = col[0] / 255.0, col[1] / 255.0, col[2] / 255.0
        a = (col[3] / 255.0) if len(col) > 3 else 1.0
        for p in (p0, p1, p2):
            self.positions.append((float(p[0]), float(p[1]), float(p[2])))
            self.normals.append(normal)
            self.colors.append((r, g, b, a))
        self.indices.extend([base, base + 1, base + 2])

    def add_quad(self, p0, p1, p2, p3, col, normal=None):
        self.add_tri(p0, p1, p2, col, normal)
        self.add_tri(p0, p2, p3, col, normal)

    def add_tri_smooth(self, p0, p1, p2, n0, n1, n2, col):
        base = len(self.positions)
        r, g, b = col[0] / 255.0, col[1] / 255.0, col[2] / 255.0
        a = (col[3] / 255.0) if len(col) > 3 else 1.0
        for p, n in ((p0, n0), (p1, n1), (p2, n2)):
            self.positions.append((float(p[0]), float(p[1]), float(p[2])))
            self.normals.append((float(n[0]), float(n[1]), float(n[2])))
            self.colors.append((r, g, b, a))
        self.indices.extend([base, base + 1, base + 2])

    def add_quad_smooth(self, p0, p1, p2, p3, n0, n1, n2, n3, col):
        self.add_tri_smooth(p0, p1, p2, n0, n1, n2, col)
        self.add_tri_smooth(p0, p2, p3, n0, n2, n3, col)

    def add_box(self, cx, cy, cz, sx, sy, sz, col):
        hx, hy, hz = sx * 0.5, sy * 0.5, sz * 0.5
        x0, x1 = cx - hx, cx + hx
        y0, y1 = cy - hy, cy + hy
        z0, z1 = cz - hz, cz + hz
        # +Z front
        self.add_quad((x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1), col, (0, 0, 1))
        # -Z back
        self.add_quad((x1, y0, z0), (x0, y0, z0), (x0, y1, z0), (x1, y1, z0), col, (0, 0, -1))
        # +X right
        self.add_quad((x1, y0, z1), (x1, y0, z0), (x1, y1, z0), (x1, y1, z1), col, (1, 0, 0))
        # -X left
        self.add_quad((x0, y0, z0), (x0, y0, z1), (x0, y1, z1), (x0, y1, z0), col, (-1, 0, 0))
        # +Y top
        self.add_quad((x0, y1, z1), (x1, y1, z1), (x1, y1, z0), (x0, y1, z0), col, (0, 1, 0))
        # -Y bottom
        self.add_quad((x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1), col, (0, -1, 0))

    def add_beam(self, p0, p1, thickness, col):
        """Add a 3D strut/truss beam connecting arbitrary 3D points p0 -> p1."""
        dx, dy, dz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        ln = math.sqrt(dx * dx + dy * dy + dz * dz)
        if ln < 1e-4:
            return
        ux, uy, uz = dx / ln, dy / ln, dz / ln
        # Pick perpendicular basis
        if abs(uy) < 0.9:
            ax, ay, az = 0.0, 1.0, 0.0
        else:
            ax, ay, az = 1.0, 0.0, 0.0
        # side1 = normalize(u x a)
        s1x = uy * az - uz * ay
        s1y = uz * ax - ux * az
        s1z = ux * ay - uy * ax
        l1 = math.sqrt(s1x * s1x + s1y * s1y + s1z * s1z)
        s1x, s1y, s1z = s1x / l1, s1y / l1, s1z / l1
        # side2 = u x s1
        s2x = uy * s1z - uz * s1y
        s2y = uz * s1x - ux * s1z
        s2z = ux * s1y - uy * s1x

        h = thickness * 0.5
        def pt(base, a1, a2):
            return (
                base[0] + s1x * a1 + s2x * a2,
                base[1] + s1y * a1 + s2y * a2,
                base[2] + s1z * a1 + s2z * a2,
            )

        a0 = pt(p0, -h, -h); a1 = pt(p0, h, -h); a2 = pt(p0, h, h); a3 = pt(p0, -h, h)
        b0 = pt(p1, -h, -h); b1 = pt(p1, h, -h); b2 = pt(p1, h, h); b3 = pt(p1, -h, h)
        self.add_quad(a0, a1, b1, b0, col)
        self.add_quad(a1, a2, b2, b1, col)
        self.add_quad(a2, a3, b3, b2, col)
        self.add_quad(a3, a0, b0, b3, col)

    def add_cylinder(self, cx, y0, cz, r_bot, r_top, height, segs, col, cap_top=True):
        y1 = y0 + height
        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            p0 = (cx + r_bot * c0, y0, cz + r_bot * s0)
            p1 = (cx + r_bot * c1, y0, cz + r_bot * s1)
            p2 = (cx + r_top * c1, y1, cz + r_top * s1)
            p3 = (cx + r_top * c0, y1, cz + r_top * s0)
            self.add_quad(p0, p1, p2, p3, col)
            if cap_top and r_top > 1e-4:
                self.add_tri((cx, y1, cz), p3, p2, col, (0, 1, 0))

    def add_wheel(self, cx, cy, cz, radius, width, col_tire, col_rim):
        """Cylinder aligned along X axis (for vehicle wheels)."""
        segs = 14
        x0, x1 = cx - width * 0.5, cx + width * 0.5
        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            c0, s0 = math.cos(a0), math.sin(a0)
            c1, s1 = math.cos(a1), math.sin(a1)
            p0 = (x0, cy + radius * c0, cz + radius * s0)
            p1 = (x0, cy + radius * c1, cz + radius * s1)
            p2 = (x1, cy + radius * c1, cz + radius * s1)
            p3 = (x1, cy + radius * c0, cz + radius * s0)
            self.add_quad(p0, p1, p2, p3, col_tire)
            # Outer rim caps
            r_in = radius * 0.56
            self.add_tri((x0, cy, cz), p1, p0, col_tire, (-1, 0, 0))
            self.add_tri((x1, cy, cz), p3, p2, col_tire, (1, 0, 0))
            q0 = (x0 - 0.01, cy + r_in * c0, cz + r_in * s0)
            q1 = (x0 - 0.01, cy + r_in * c1, cz + r_in * s1)
            q2 = (x1 + 0.01, cy + r_in * c1, cz + r_in * s1)
            q3 = (x1 + 0.01, cy + r_in * c0, cz + r_in * s0)
            self.add_tri((x0 - 0.01, cy, cz), q1, q0, col_rim, (-1, 0, 0))
            self.add_tri((x1 + 0.01, cy, cz), q3, q2, col_rim, (1, 0, 0))

    def save_glb(self, out_path, roughness=0.58, metallic=0.18):
        pos_bytes = bytearray()
        norm_bytes = bytearray()
        col_bytes = bytearray()
        min_p = [1e9, 1e9, 1e9]
        max_p = [-1e9, -1e9, -1e9]
        for p in self.positions:
            for k in range(3):
                min_p[k] = min(min_p[k], p[k])
                max_p[k] = max(max_p[k], p[k])
            pos_bytes += struct.pack("<3f", *p)
        for n in self.normals:
            norm_bytes += struct.pack("<3f", *n)
        for c in self.colors:
            col_bytes += struct.pack("<4f", *c)
        idx_bytes = bytearray()
        for idx in self.indices:
            idx_bytes += struct.pack("<I", idx)

        def pad4(b):
            rem = len(b) % 4
            return b + (b"\x00" * (4 - rem) if rem else b"")

        pos_b = pad4(bytes(pos_bytes))
        norm_b = pad4(bytes(norm_bytes))
        col_b = pad4(bytes(col_bytes))
        idx_b = pad4(bytes(idx_bytes))
        bin_blob = pos_b + norm_b + col_b + idx_b

        o_pos = 0
        o_norm = len(pos_b)
        o_col = o_norm + len(norm_b)
        o_idx = o_col + len(col_b)

        gltf = {
            "asset": {"version": "2.0", "generator": "KTM-Baneshwor-Gen"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0}],
            "materials": [{
                "name": "PBRVertexMat",
                "pbrMetallicRoughness": {
                    "baseColorFactor": [1.0, 1.0, 1.0, 1.0],
                    "metallicFactor": metallic,
                    "roughnessFactor": roughness,
                },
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
                {"buffer": 0, "byteOffset": o_pos, "byteLength": len(pos_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": o_norm, "byteLength": len(norm_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": o_col, "byteLength": len(col_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": o_idx, "byteLength": len(idx_bytes), "target": 34963},
            ],
            "accessors": [
                {"bufferView": 0, "componentType": 5126, "count": len(self.positions), "type": "VEC3", "min": min_p, "max": max_p},
                {"bufferView": 1, "componentType": 5126, "count": len(self.normals), "type": "VEC3"},
                {"bufferView": 2, "componentType": 5126, "count": len(self.colors), "type": "VEC4"},
                {"bufferView": 3, "componentType": 5125, "count": len(self.indices), "type": "SCALAR"},
            ],
        }
        json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(json_bytes) % 4 != 0:
            json_bytes += b" "
        total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_blob)
        os.makedirs(os.path.dirname(out_path), exist_ok=True)
        with open(out_path, "wb") as f:
            f.write(struct.pack("<4sII", b"glTF", 2, total_len))
            f.write(struct.pack("<I4s", len(json_bytes), b"JSON"))
            f.write(json_bytes)
            f.write(struct.pack("<I4s", len(bin_blob), b"BIN\x00"))
            f.write(bin_blob)
        print(f"Wrote {out_path} ({len(self.indices)//3} tris, {os.path.getsize(out_path)/1024:.1f} KB)")


def build_baneshwor_akashe_pul():
    """
    New Baneshwor 38-meter Steel Arch-Truss Overhead Pedestrian Bridge (Akashe Pul).
    Spans along local Z (-19m .. +19m) across the 8-lane Araniko Highway,
    with vehicles passing cleanly underneath along local X!
    Upgraded with 24-segment bowstring steel arches, barrel-vaulted ribbed polycarbonate canopy,
    open vertical picket railings, anti-slip yellow stair nosings, under-deck steel cross-ribs,
    and glowing warm-white LED soffit/stair lights + backlit Ncell/Nabil commercial fascias!
    """
    mb = MeshBuilder()
    STEEL_BLUE   = (38, 118, 194)
    STEEL_BLUE_D = (28, 84, 146)
    STEEL_WHITE  = (236, 240, 244)
    STEEL_DARK   = (48, 56, 68)
    CONCRETE     = (190, 186, 178)
    DECK_GREY    = (124, 128, 134)
    CANOPY_BLUE  = (34, 96, 162)
    SIGN_PURPLE  = (118, 38, 164)
    SIGN_GREEN   = (24, 136, 72)
    SIGN_GLOW    = (248, 246, 232, 178)  # Backlit commercial banner lettering at night!
    LED_GLOW     = (255, 228, 162, 165)  # Warm-white LED underside & stair lighting!
    YELLOW_CURB  = (242, 196, 40)
    BLACK_CURB   = (36, 40, 46)

    span = 38.0
    half_s = span * 0.5
    deck_y = 6.4       # Full clearance for trucks, water tankers & Sajha buses!
    deck_w = 3.5

    # 1. Twin concrete-and-steel main support piers on North (-Z) and South (+Z) footpaths
    for z_side in (-half_s, half_s):
        # Stepped concrete plinth footing with Kathmandu yellow-black hazard striping
        mb.add_box(0.0, 0.48, z_side, 4.3, 0.96, 2.25, CONCRETE)
        for bi in range(-2, 3):
            bcol = YELLOW_CURB if (bi % 2 == 0) else BLACK_CURB
            mb.add_box(bi * 0.86, 0.18, z_side, 0.84, 0.36, 2.40, bcol)
        # Twin heavy steel box columns + gusset brackets rising to deck
        for x_col in (-1.48, 1.48):
            mb.add_box(x_col, deck_y * 0.5 + 0.45, z_side, 0.54, deck_y, 0.54, STEEL_BLUE)
            mb.add_box(x_col, 1.05, z_side, 0.72, 0.24, 0.72, STEEL_DARK)
            mb.add_box(x_col, deck_y - 0.35, z_side, 0.72, 0.36, 0.72, STEEL_BLUE_D)
        # Portal X-bracing + mid-transom on pier
        mb.add_beam((-1.48, 3.6, z_side), (1.48, 3.6, z_side), 0.22, STEEL_BLUE_D)
        mb.add_beam((-1.48, 1.6, z_side), (1.48, 3.6, z_side), 0.16, STEEL_DARK)
        mb.add_beam((1.48, 1.6, z_side), (-1.48, 3.6, z_side), 0.16, STEEL_DARK)
        mb.add_beam((-1.48, 3.6, z_side), (1.48, 5.8, z_side), 0.16, STEEL_DARK)
        mb.add_beam((1.48, 3.6, z_side), (-1.48, 5.8, z_side), 0.16, STEEL_DARK)

        # Twin staircase flights descending parallel to highway down to footpath!
        stair_dir = 1.0 if z_side > 0 else -1.0
        z_stair = z_side + (1.90 if z_side > 0 else -1.90)
        # Upper landing platform + glowing landing light
        mb.add_box(0.0, deck_y - 0.12, z_stair, 3.9, 0.28, 2.1, DECK_GREY)
        mb.add_box(0.0, deck_y + 2.75, z_stair, 3.8, 0.14, 2.1, CANOPY_BLUE)
        mb.add_box(0.0, deck_y + 2.62, z_stair, 1.2, 0.10, 0.32, LED_GLOW)
        # Stepped stair treads with yellow anti-slip safety nosings
        steps = 16
        for s in range(steps):
            t0 = s / steps
            sx = stair_dir * (2.0 + t0 * 10.6)
            sy = deck_y * (1.0 - t0)
            mb.add_box(sx, sy - 0.16, z_stair, 0.84, 0.24, 1.90, CONCRETE)
            mb.add_box(sx + stair_dir * 0.34, sy - 0.03, z_stair, 0.12, 0.04, 1.86, YELLOW_CURB)
        # Side stair stringer beams + open vertical picket handrails
        p_top = (stair_dir * 1.9, deck_y, z_stair)
        p_bot = (stair_dir * 12.7, 0.2, z_stair)
        for z_off in (-0.95, 0.95):
            mb.add_beam((p_top[0], p_top[1] - 0.18, z_stair + z_off),
                        (p_bot[0], p_bot[1], z_stair + z_off), 0.24, STEEL_BLUE)
            mb.add_beam((p_top[0], p_top[1] + 1.08, z_stair + z_off),
                        (p_bot[0], p_bot[1] + 1.08, z_stair + z_off), 0.11, STEEL_WHITE)
            mb.add_beam((p_top[0], p_top[1] + 0.62, z_stair + z_off),
                        (p_bot[0], p_bot[1] + 0.62, z_stair + z_off), 0.07, STEEL_DARK)
            for k in range(1, 12):
                tk = k / 12.0
                px = p_top[0] + (p_bot[0] - p_top[0]) * tk
                py = p_top[1] + (p_bot[1] - p_top[1]) * tk
                mb.add_beam((px, py, z_stair + z_off), (px, py + 1.08, z_stair + z_off), 0.06, STEEL_DARK)

    # 2. Main 38m Pedestrian Deck Slab + Under-Deck Steel Cross-Ribs + Open Vertical Picket Railings
    mb.add_box(0.0, deck_y, 0.0, deck_w, 0.38, span + 1.2, DECK_GREY)
    for zi in range(-9, 10):
        mb.add_box(0.0, deck_y - 0.28, zi * 2.0, deck_w + 0.2, 0.20, 0.18, STEEL_DARK)
    for x_edge in (-deck_w * 0.5, deck_w * 0.5):
        mb.add_box(x_edge, deck_y + 0.26, 0.0, 0.28, 0.68, span + 1.0, STEEL_BLUE)
        mb.add_box(x_edge, deck_y + 1.28, 0.0, 0.11, 0.10, span, STEEL_WHITE)
        mb.add_box(x_edge, deck_y + 0.86, 0.0, 0.07, 0.07, span, STEEL_DARK)
        # Open vertical balustrade pickets every 1.0m
        for pi in range(-18, 19):
            mb.add_box(x_edge, deck_y + 0.90, pi * 1.0, 0.055, 0.72, 0.055, STEEL_DARK)

    # 3. Smooth 24-Segment Kathmandu Bowstring Steel Arch Trusses on Both Sides!
    arch_segs = 24
    arch_h = 4.9
    for x_edge in (-deck_w * 0.52, deck_w * 0.52):
        prev_pt = None
        for i in range(arch_segs + 1):
            t = i / arch_segs
            z = -half_s + t * span
            y = deck_y + 0.38 + math.sin(t * math.pi) * arch_h
            pt = (x_edge, y, z)
            if prev_pt is not None:
                mb.add_beam(prev_pt, pt, 0.32, STEEL_BLUE)
                mb.add_beam((prev_pt[0], prev_pt[1] + 0.18, prev_pt[2]),
                            (pt[0], pt[1] + 0.18, pt[2]), 0.16, STEEL_WHITE)
                # Diagonal Warren truss web
                mb.add_beam(prev_pt, (x_edge, deck_y + 0.28, z), 0.11, STEEL_DARK)
            if 0 < i < arch_segs:
                mb.add_beam((x_edge, deck_y + 0.28, z), pt, 0.13, STEEL_BLUE)
            prev_pt = pt

    # Overhead cross-bracing + X-wind ties + ribbed barrel-vaulted translucent-blue canopy!
    canopy_half_z = half_s - 2.2
    for i in range(2, arch_segs - 1, 2):
        t = i / arch_segs
        z = -half_s + t * span
        y = deck_y + 0.38 + math.sin(t * math.pi) * arch_h
        mb.add_beam((-deck_w * 0.52, y, z), (deck_w * 0.52, y, z), 0.19, STEEL_BLUE)
        # Ribbed canopy arch frame
        if abs(z) <= canopy_half_z:
            mb.add_beam((-deck_w * 0.52, deck_y + 2.95, z), (0.0, deck_y + 3.45, z), 0.11, STEEL_WHITE)
            mb.add_beam((0.0, deck_y + 3.45, z), (deck_w * 0.52, deck_y + 2.95, z), 0.11, STEEL_WHITE)

    # Pitched/vaulted blue polycarbonate canopy roof panels + warm-white LED soffit strip lights!
    for s_dir in (-1.0, 1.0):
        p0 = (s_dir * (deck_w * 0.56), deck_y + 2.95, -canopy_half_z)
        p1 = (s_dir * (deck_w * 0.56), deck_y + 2.95,  canopy_half_z)
        p2 = (0.0, deck_y + 3.48,  canopy_half_z)
        p3 = (0.0, deck_y + 3.48, -canopy_half_z)
        if s_dir > 0:
            mb.add_quad(p0, p1, p2, p3, CANOPY_BLUE)
            mb.add_quad(p3, p2, p1, p0, STEEL_BLUE_D)
        else:
            mb.add_quad(p3, p2, p1, p0, CANOPY_BLUE)
            mb.add_quad(p0, p1, p2, p3, STEEL_BLUE_D)

    # Continuous glowing LED walkway ceiling lights + under-bridge roadway downlights!
    for lz in (-13.0, -7.8, -2.6, 2.6, 7.8, 13.0):
        mb.add_box(0.0, deck_y + 3.30, lz, 0.36, 0.10, 2.6, LED_GLOW)
        mb.add_box(0.0, deck_y - 0.24, lz, 0.42, 0.08, 1.4, LED_GLOW)

    # 4. Iconic Baneshwor Backlit Commercial Fascia Banners facing Eastbound & Westbound traffic!
    for face_x, sign_a, sign_b in (
        (-deck_w * 0.5 - 0.22, SIGN_PURPLE, SIGN_GREEN),
        ( deck_w * 0.5 + 0.22, SIGN_GREEN,  SIGN_PURPLE),
    ):
        out = -1.0 if face_x < 0 else 1.0
        # Steel billboard frame trim
        mb.add_box(face_x, deck_y + 0.58, -7.2, 0.16, 1.44, 11.8, STEEL_DARK)
        mb.add_box(face_x + out * 0.03, deck_y + 0.58, -7.2, 0.14, 1.32, 11.4, sign_a)
        mb.add_box(face_x + out * 0.08, deck_y + 0.58, -7.2, 0.06, 0.52, 8.8, SIGN_GLOW)

        mb.add_box(face_x, deck_y + 0.58,  7.2, 0.16, 1.44, 11.8, STEEL_DARK)
        mb.add_box(face_x + out * 0.03, deck_y + 0.58,  7.2, 0.14, 1.32, 11.4, sign_b)
        mb.add_box(face_x + out * 0.08, deck_y + 0.58,  7.2, 0.06, 0.52, 8.8, SIGN_GLOW)

    mb.save_glb("assets/models/baneshwor_akashe_pul.glb", roughness=0.42, metallic=0.45)


def build_everest_hotel():
    """7-Storey Terracotta Red-Brick Luxury Landmark: The Everest Hotel (New Baneshwor)."""
    mb = MeshBuilder()
    BRICK_RED = (168, 74, 58)
    BRICK_DARK = (138, 58, 46)
    CREAM_BAND = (232, 224, 208)
    GLASS_BRONZE = (44, 58, 72)
    GOLD_SIGN = (238, 192, 54)
    CRIMSON = (176, 36, 36)

    # Grand 2-storey podium base
    mb.add_box(0.0, 3.2, 0.0, 48.0, 6.4, 24.0, CREAM_BAND)
    mb.add_box(0.0, 3.2, 12.05, 44.0, 4.6, 0.18, GLASS_BRONZE)
    # Porte-cochere drive-under hotel entrance canopy facing South (+Z)
    mb.add_box(0.0, 4.4, 15.2, 14.0, 0.85, 6.8, CREAM_BAND)
    mb.add_box(0.0, 4.95, 18.65, 12.2, 0.72, 0.22, CRIMSON)
    mb.add_box(0.0, 4.95, 18.78, 9.5, 0.34, 0.12, GOLD_SIGN)
    for xp in (-6.2, 6.2):
        mb.add_box(xp, 2.2, 17.8, 0.9, 4.4, 0.9, CREAM_BAND)

    # 7-Storey Stepped Red-Brick Main Tower (6.4m -> 28.8m)
    mb.add_box(0.0, 17.6, -1.2, 44.0, 22.4, 17.5, BRICK_RED)
    # Recessed horizontal floor balcony bands + bronze window strips
    for fl in range(6):
        y = 7.4 + fl * 3.55
        # Cream floor slab cornice
        mb.add_box(0.0, y, -1.2, 44.8, 0.58, 18.2, CREAM_BAND)
        # Window ribbons on front & back
        mb.add_box(0.0, y + 1.65, 7.62, 40.8, 1.85, 0.18, GLASS_BRONZE)
        mb.add_box(0.0, y + 1.65, -10.02, 40.8, 1.85, 0.18, GLASS_BRONZE)
        # Brick vertical mullions separating hotel rooms
        for xm in range(-18, 19, 4):
            mb.add_box(float(xm), y + 1.65, 7.72, 0.65, 2.1, 0.35, BRICK_DARK)

    # Rooftop mechanical penthouse + iconic red-and-gold rooftop hotel fascia
    mb.add_box(0.0, 29.2, -1.2, 44.6, 1.2, 18.0, CREAM_BAND)
    mb.add_box(0.0, 31.2, -2.5, 22.0, 3.2, 10.0, BRICK_DARK)
    mb.add_box(0.0, 31.6, 7.6, 18.0, 1.8, 0.4, CRIMSON)
    mb.add_box(0.0, 31.6, 7.85, 14.5, 0.72, 0.15, GOLD_SIGN)

    mb.save_glb("assets/models/everest_hotel.glb", roughness=0.68, metallic=0.14)


def build_eyeplex_mall():
    """9-Storey Modern New Baneshwor Glass-Curtain Commercial Mall & Bank Complex (Eyeplex / NB Center)."""
    mb = MeshBuilder()
    GLASS_TEAL = (42, 106, 144)
    GLASS_DARK = (26, 66, 98)
    WHITE_FIN = (238, 240, 244)
    CHARCOAL = (48, 54, 64)
    CYAN_SIGN = (32, 188, 224)
    RED_SIGN = (212, 46, 46)

    w, d, h = 28.0, 22.0, 31.5
    # Core dark glass volume
    mb.add_box(0.0, h * 0.5, 0.0, w, h, d, GLASS_TEAL)

    # Double-height ground-floor retail lobby + overhang canopy
    mb.add_box(0.0, 2.8, 0.0, w + 0.8, 5.6, d + 0.8, CHARCOAL)
    mb.add_box(0.0, 2.6, d * 0.5 + 0.45, w - 4.0, 4.2, 0.2, GLASS_DARK)
    mb.add_box(0.0, 5.6, d * 0.5 + 2.0, 14.0, 0.65, 3.6, WHITE_FIN)
    mb.add_box(0.0, 6.2, d * 0.5 + 3.65, 11.5, 0.95, 0.25, CYAN_SIGN)

    # Strong modern horizontal white concrete architectural fins across 8 upper floors
    for fl in range(8):
        y = 6.2 + fl * 3.15
        mb.add_box(0.0, y, 0.0, w + 0.95, 0.48, d + 0.95, WHITE_FIN)
        # Vertical glass mullion accents
        for xm in (-10.0, -5.0, 0.0, 5.0, 10.0):
            mb.add_box(xm, y + 1.55, d * 0.5 + 0.14, 0.28, 2.75, 0.25, CHARCOAL)
            mb.add_box(xm, y + 1.55, -d * 0.5 - 0.14, 0.28, 2.75, 0.25, CHARCOAL)

    # Signature vertical white corner blade framing + cinema/mall rooftop crown
    for xs in (-w * 0.5 - 0.25, w * 0.5 + 0.25):
        mb.add_box(xs, h * 0.5 + 1.5, d * 0.5 - 1.5, 0.95, h - 2.0, 3.2, WHITE_FIN)
    mb.add_box(0.0, h + 1.2, 0.0, w + 0.6, 2.2, d + 0.6, CHARCOAL)
    mb.add_box(0.0, h + 1.35, d * 0.5 + 0.4, 15.0, 1.35, 0.28, RED_SIGN)
    mb.add_box(0.0, h + 1.35, d * 0.5 + 0.58, 12.2, 0.55, 0.12, WHITE_FIN)

    mb.save_glb("assets/models/eyeplex_mall.glb", roughness=0.22, metallic=0.45)


def build_baneshwor_traffic_booth():
    """Iconic Kathmandu Blue-and-White Octagonal Nepal Traffic Police Chowk Island + Signal Poles."""
    mb = MeshBuilder()
    POLICE_BLUE = (26, 86, 168)
    WHITE = (242, 244, 248)
    YELLOW = (238, 194, 42)
    DARK_GREY = (38, 42, 48)
    GLASS = (46, 72, 96)

    # Raised striped circular island base (compact so traffic flows around it on both sides)
    mb.add_cylinder(0.0, 0.0, 0.0, 2.1, 2.0, 0.38, 12, YELLOW)
    mb.add_cylinder(0.0, 0.38, 0.0, 1.9, 1.9, 0.22, 12, WHITE)

    # Octagonal white lower cabin + panoramic windows + royal blue peaked canopy roof
    mb.add_cylinder(0.0, 0.60, 0.0, 1.05, 1.05, 1.15, 8, WHITE)
    mb.add_cylinder(0.0, 1.75, 0.0, 1.0, 1.0, 1.15, 8, GLASS)
    mb.add_cylinder(0.0, 2.90, 0.0, 1.15, 1.15, 0.40, 8, POLICE_BLUE)
    # Peaked royal-blue octagonal roof umbrella
    mb.add_cylinder(0.0, 3.30, 0.0, 1.75, 0.22, 1.0, 8, POLICE_BLUE)
    mb.add_cylinder(0.0, 4.30, 0.0, 0.12, 0.04, 0.5, 8, YELLOW)

    mb.save_glb("assets/models/baneshwor_traffic_booth.glb", roughness=0.42, metallic=0.35)


def build_sajha_bus():
    """Iconic Kathmandu Green-and-White Sajha Yatayat Electric City Bus (CHTC, 10.2m long)."""
    mb = MeshBuilder()
    SAJHA_GREEN = (26, 148, 62)
    SAJHA_DARK_GREEN = (18, 108, 44)
    WHITE = (244, 246, 248)
    GLASS = (28, 42, 56)
    DARK_TRIM = (34, 38, 44)
    HEADLIGHT = (255, 244, 198)
    TAILLIGHT = (232, 36, 32)
    LED_ORANGE = (255, 168, 36)
    RIM = (186, 192, 198)

    bw, bh, bl = 2.52, 2.85, 10.2
    base_y = 0.42

    # Main bright Sajha green lower body + crisp white waist band + green upper trim
    mb.add_box(0.0, base_y + 0.58, 0.0, bw, 1.16, bl, SAJHA_GREEN)
    mb.add_box(0.0, base_y + 1.22, 0.0, bw + 0.03, 0.24, bl + 0.02, WHITE)
    # Upper window band (dark panoramic glass + green window pillars)
    mb.add_box(0.0, base_y + 1.98, 0.0, bw - 0.04, 1.28, bl - 0.08, GLASS)
    for zp in (-4.85, -3.2, -1.6, 0.0, 1.6, 3.2, 4.85):
        mb.add_box(0.0, base_y + 1.98, zp, bw + 0.02, 1.28, 0.22, SAJHA_GREEN)
    # Roof crown + electric AC battery pods on roof
    mb.add_box(0.0, base_y + 2.72, 0.0, bw, 0.26, bl, WHITE)
    mb.add_box(0.0, base_y + 2.66, 0.0, bw + 0.03, 0.18, bl + 0.02, SAJHA_DARK_GREEN)
    mb.add_box(0.0, base_y + 3.00, -0.4, 1.75, 0.34, 4.8, WHITE)
    mb.add_box(0.0, base_y + 3.00, 2.9, 1.55, 0.28, 1.6, SAJHA_GREEN)

    # Front (+Z) face: glowing orange LED route board, headlights, bumper & black commercial plate!
    mb.add_box(0.0, base_y + 2.48, bl * 0.5 + 0.03, 1.85, 0.32, 0.08, DARK_TRIM)
    mb.add_box(0.0, base_y + 2.48, bl * 0.5 + 0.06, 1.65, 0.20, 0.04, LED_ORANGE)
    mb.add_box(0.0, base_y + 0.25, bl * 0.5 + 0.06, bw, 0.36, 0.16, DARK_TRIM)
    for xh in (-0.92, 0.92):
        mb.add_box(xh, base_y + 0.52, bl * 0.5 + 0.05, 0.42, 0.22, 0.08, HEADLIGHT)
        mb.add_box(xh, base_y + 0.58, -bl * 0.5 - 0.05, 0.38, 0.32, 0.08, TAILLIGHT)
    # Nepali black commercial license plate front & rear
    mb.add_box(0.0, base_y + 0.26, bl * 0.5 + 0.15, 0.56, 0.20, 0.04, (18, 20, 24))
    mb.add_box(0.0, base_y + 0.26, -bl * 0.5 - 0.10, 0.56, 0.20, 0.04, (18, 20, 24))
    # Rear bumper
    mb.add_box(0.0, base_y + 0.25, -bl * 0.5 - 0.04, bw, 0.36, 0.14, DARK_TRIM)

    # 4 heavy bus wheels
    for xw in (-bw * 0.46, bw * 0.46):
        for zw in (-3.1, 3.1):
            mb.add_wheel(xw, 0.50, zw, 0.50, 0.32, (24, 26, 30), RIM)

    mb.save_glb("assets/models/sajha_bus.glb", roughness=0.28, metallic=0.22)


def build_liverpool_college():
    """Liverpool International College (New Baneshwor / Sankhamul Steep Road):
    7-storey crimson-burgundy & warm cream academic complex with deep hillside foundation,
    central recessed blue-glass atrium, covered east entrance portico & campus gate pillars."""
    mb = MeshBuilder()

    CRIMSON = (146, 32, 42)
    CRIMSON_DARK = (108, 22, 32)
    CREAM = (234, 224, 204)
    CREAM_TRIM = (244, 238, 224)
    PLINTH_STONE = (102, 100, 96)
    CHARCOAL = (42, 46, 54)
    GLASS_DAY = (48, 86, 122)
    GLASS_ATRIUM = (62, 112, 156)
    GLASS_GLOW = (255, 226, 152, 172)   # Warm evening classroom glow
    LAMP_GLOW = (255, 232, 168, 165)    # Gate pillar warm globe lamps
    GOLD_ACCENT = (224, 182, 66)
    ROOF_SLAB = (158, 156, 150)

    w, d = 20.0, 22.0
    floors = 7
    fl_h = 3.0
    base_y = 0.6
    h = base_y + floors * fl_h  # 21.6m

    # 1. Deep reinforced-concrete hillside retaining plinth (-5.2m to +0.6m) so it never floats on the steep Sankhamul slope!
    mb.add_box(0.0, -2.3, 0.0, w + 1.6, 5.8, d + 1.6, PLINTH_STONE)
    # Stepped concrete terrace apron extending east toward Sankhamul Marg
    mb.add_box(w * 0.5 + 2.4, -2.4, 0.0, 4.8, 5.4, d + 0.8, PLINTH_STONE)
    mb.add_box(w * 0.5 + 2.4, 0.36, 0.0, 4.9, 0.16, d + 0.9, CREAM_TRIM)

    # 2. Main 7-storey academic body (warm cream stucco core with bold crimson-burgundy horizontal spandrel bands)
    mb.add_box(0.0, base_y + (floors * fl_h) * 0.5, 0.0, w, floors * fl_h, d, CREAM)

    # Corner vertical crimson structural piers on all 4 corners
    for sx in (-1.0, 1.0):
        for sz in (-1.0, 1.0):
            mb.add_box(sx * (w * 0.5 - 0.55), base_y + (floors * fl_h) * 0.5, sz * (d * 0.5 - 0.55),
                       1.55, floors * fl_h + 0.3, 1.55, CRIMSON)

    # Alternating floor spandrel bands & classroom window bays around all 4 facades
    for fl in range(floors):
        fy = base_y + fl * fl_h
        # Crimson slab band + crisp white drip ledge
        band_col = CRIMSON if (fl % 2 == 0 or fl == floors - 1) else CRIMSON_DARK
        mb.add_box(0.0, fy + 0.36, 0.0, w + 0.36, 0.72, d + 0.36, band_col)
        mb.add_box(0.0, fy + 0.76, 0.0, w + 0.44, 0.14, d + 0.44, CREAM_TRIM)

        # East (+X, facing Sankhamul Marg) & West (-X) classroom window bays flanking central atrium
        for sx in (-1.0, 1.0):
            x_face = sx * (w * 0.5 + 0.06)
            for idx, wz in enumerate((-8.2, -5.6, 5.6, 8.2)):
                is_lit = ((fl * 5 + idx + (1 if sx > 0 else 0)) % 3 == 0)
                wcol = GLASS_GLOW if is_lit else GLASS_DAY
                mb.add_box(x_face, fy + 1.82, wz, 0.18, 1.65, 2.05, wcol)
                mb.add_box(x_face + sx * 0.08, fy + 1.82, wz, 0.12, 1.78, 0.14, CHARCOAL)

        # North (-Z, facing Baneshwor Chowk uphill) & South (+Z, facing Sankhamul downhill) classroom windows
        for sz in (-1.0, 1.0):
            z_face = sz * (d * 0.5 + 0.06)
            for idx, wx in enumerate((-6.4, -3.2, 0.0, 3.2, 6.4)):
                is_lit = ((fl * 3 + idx + (2 if sz > 0 else 0)) % 4 == 0)
                wcol = GLASS_GLOW if is_lit else GLASS_DAY
                mb.add_box(wx, fy + 1.82, z_face, 2.35, 1.65, 0.18, wcol)
                mb.add_box(wx, fy + 1.82, z_face + sz * 0.08, 0.14, 1.78, 0.12, CHARCOAL)

    # 3. Signature full-height East (+X) Blue-Glass Academic Atrium Tower overlooking Sankhamul Marg!
    atrium_w, atrium_d = 2.0, 7.6
    mb.add_box(w * 0.5 + 0.45, base_y + (floors * fl_h) * 0.5 + 0.7, 0.0,
               atrium_w, floors * fl_h + 1.4, atrium_d, GLASS_ATRIUM)
    # Dark aluminum curtain-wall mullions & horizontal transoms on the atrium
    for mz in (-3.7, -1.85, 0.0, 1.85, 3.7):
        mb.add_box(w * 0.5 + 1.46, base_y + (floors * fl_h) * 0.5 + 0.7, mz,
                   0.16, floors * fl_h + 1.4, 0.18, CHARCOAL)
    for fl in range(floors + 1):
        fy = base_y + fl * fl_h
        mb.add_box(w * 0.5 + 1.46, fy + 0.35, 0.0, 0.18, 0.24, atrium_d + 0.15, CHARCOAL)
    # Framing crimson fins beside the atrium
    for sz in (-1.0, 1.0):
        mb.add_box(w * 0.5 + 0.85, base_y + (floors * fl_h) * 0.5 + 0.7, sz * (atrium_d * 0.5 + 0.45),
                   1.4, floors * fl_h + 1.4, 0.85, CRIMSON)

    # 4. Rooftop parapet, academic signboard crown ("LIVERPOOL INT'L COLLEGE"), stair mumty & water tanks
    mb.add_box(0.0, h + 0.25, 0.0, w + 0.6, 0.5, d + 0.6, ROOF_SLAB)
    mb.add_box(0.0, h + 0.95, 0.0, w + 0.5, 1.15, d + 0.5, CRIMSON)
    mb.add_box(0.0, h + 1.62, 0.0, w + 0.65, 0.24, d + 0.65, CREAM_TRIM)
    # Illuminated rooftop college fascia board facing East (+X toward road) and North (-Z toward Baneshwor)
    mb.add_box(w * 0.5 + 0.45, h + 1.35, 0.0, 0.32, 1.85, 14.2, CRIMSON_DARK)
    mb.add_box(w * 0.5 + 0.65, h + 1.35, 0.0, 0.14, 1.12, 12.6, CREAM_TRIM)
    mb.add_box(w * 0.5 + 0.74, h + 1.35, 0.0, 0.08, 0.44, 11.0, GOLD_ACCENT)
    mb.add_box(0.0, h + 1.35, -d * 0.5 - 0.42, 13.4, 1.65, 0.28, CRIMSON_DARK)
    mb.add_box(0.0, h + 1.35, -d * 0.5 - 0.60, 11.8, 0.95, 0.12, CREAM_TRIM)
    # Rooftop staircase tower & solar panels
    mb.add_box(-3.8, h + 2.35, -2.5, 4.6, 3.2, 4.8, CREAM)
    mb.add_box(-3.8, h + 4.10, -2.5, 5.0, 0.38, 5.2, CRIMSON)
    mb.add_box(3.5, h + 1.45, 4.8, 3.4, 0.24, 2.2, (28, 44, 72))

    # 5. Covered Front Entrance Portico facing East (+X toward Sankhamul Marg)
    port_x = w * 0.5 + 2.55
    mb.add_box(port_x, base_y + 3.45, 0.0, 3.2, 0.52, 8.2, CRIMSON)
    mb.add_box(port_x + 0.12, base_y + 3.74, 0.0, 3.35, 0.18, 8.4, CREAM_TRIM)
    mb.add_box(port_x + 1.64, base_y + 3.45, 0.0, 0.14, 0.34, 6.2, GOLD_ACCENT)
    for sz in (-3.5, -1.6, 1.6, 3.5):
        mb.add_box(port_x + 1.2, base_y + 1.65, sz, 0.52, 3.35, 0.52, CREAM_TRIM)
        mb.add_box(port_x + 1.2, base_y + 0.35, sz, 0.68, 0.72, 0.68, CRIMSON_DARK)

    # 6. Twin Campus Entrance Gate Pillars & Low Compound Wall along East (+X) Road Frontage
    gate_x = w * 0.5 + 4.4
    for sz in (-3.6, 3.6):
        mb.add_box(gate_x, 1.55, sz, 1.05, 3.2, 1.05, CREAM)
        mb.add_box(gate_x, 0.45, sz, 1.18, 0.95, 1.18, CRIMSON)
        mb.add_box(gate_x, 3.22, sz, 1.22, 0.22, 1.22, CRIMSON_DARK)
        # Glowing warm gate pillar globe lamp
        mb.add_box(gate_x, 3.60, sz, 0.44, 0.46, 0.44, LAMP_GLOW)
    # Overhead steel campus arch bar between the two gate pillars
    mb.add_box(gate_x, 3.32, 0.0, 0.32, 0.46, 7.2, CRIMSON)
    mb.add_box(gate_x + 0.18, 3.32, 0.0, 0.10, 0.24, 5.6, GOLD_ACCENT)
    # Flanking low crimson-and-cream compound walls north & south of the gate
    for sgn in (-1.0, 1.0):
        mb.add_box(gate_x, 0.95, sgn * 7.6, 0.46, 1.9, 6.8, CREAM)
        mb.add_box(gate_x, 1.96, sgn * 7.6, 0.58, 0.22, 6.9, CRIMSON)

    mb.save_glb("assets/models/liverpool_college.glb", roughness=0.34, metallic=0.22)


if __name__ == "__main__":
    build_baneshwor_akashe_pul()
    build_everest_hotel()
    build_eyeplex_mall()
    build_baneshwor_traffic_booth()
    build_sajha_bus()
    build_liverpool_college()

