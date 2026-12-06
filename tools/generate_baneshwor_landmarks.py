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
    """
    mb = MeshBuilder()
    STEEL_BLUE = (46, 118, 184)
    STEEL_DARK = (54, 62, 74)
    CONCRETE = (182, 180, 174)
    DECK_GREY = (124, 128, 134)
    CANOPY_BLUE = (36, 92, 152)
    SIGN_PURPLE = (108, 36, 148)  # Iconic Ncell purple overhead bridge fascia!
    SIGN_GREEN = (24, 128, 68)    # Nabil Bank green commercial banner!
    SIGN_WHITE = (244, 244, 240)
    YELLOW_CURB = (238, 194, 42)

    span = 38.0
    half_s = span * 0.5
    deck_y = 6.4       # Full clearance for trucks, water tankers & Sajha buses!
    deck_w = 3.4

    # 1. Twin concrete-and-steel main support piers on North (-Z) and South (+Z) footpaths
    for z_side in (-half_s, half_s):
        # Striped concrete plinth footing
        mb.add_box(0.0, 0.45, z_side, 4.2, 0.9, 2.2, CONCRETE)
        mb.add_box(0.0, 0.16, z_side, 4.35, 0.32, 2.35, YELLOW_CURB)
        # Twin heavy steel columns rising to deck
        for x_col in (-1.45, 1.45):
            mb.add_box(x_col, deck_y * 0.5 + 0.4, z_side, 0.52, deck_y, 0.52, STEEL_BLUE)
        # Cross brace on pier
        mb.add_beam((-1.45, 2.2, z_side), (1.45, 5.2, z_side), 0.18, STEEL_DARK)
        mb.add_beam((1.45, 2.2, z_side), (-1.45, 5.2, z_side), 0.18, STEEL_DARK)

        # Twin staircase flights descending parallel to highway (+X direction) down to footpath!
        stair_dir = 1.0 if z_side > 0 else -1.0
        z_stair = z_side + (1.85 if z_side > 0 else -1.85)
        # Upper landing platform
        mb.add_box(0.0, deck_y - 0.12, z_stair, 3.8, 0.24, 2.0, DECK_GREY)
        # Stepped stair ramp + railings descending 11.5m along X
        steps = 14
        for s in range(steps):
            t0 = s / steps
            t1 = (s + 1) / steps
            sx = stair_dir * (2.0 + t0 * 10.5)
            sy = deck_y * (1.0 - t0)
            mb.add_box(sx, sy - 0.18, z_stair, 0.95, 0.28, 1.85, CONCRETE)
        # Side stair stringer beams + handrails
        p_top = (stair_dir * 1.9, deck_y, z_stair)
        p_bot = (stair_dir * 12.6, 0.2, z_stair)
        for z_off in (-0.92, 0.92):
            mb.add_beam((p_top[0], p_top[1] - 0.15, z_stair + z_off),
                        (p_bot[0], p_bot[1], z_stair + z_off), 0.22, STEEL_BLUE)
            mb.add_beam((p_top[0], p_top[1] + 1.05, z_stair + z_off),
                        (p_bot[0], p_bot[1] + 1.05, z_stair + z_off), 0.10, STEEL_DARK)
            # Mid vertical rail posts
            for k in range(1, 6):
                tk = k / 6.0
                px = p_top[0] + (p_bot[0] - p_top[0]) * tk
                py = p_top[1] + (p_bot[1] - p_top[1]) * tk
                mb.add_beam((px, py, z_stair + z_off), (px, py + 1.05, z_stair + z_off), 0.08, STEEL_DARK)

    # 2. Main 38m Pedestrian Deck Slab + Side Longitudinal Girders
    mb.add_box(0.0, deck_y, 0.0, deck_w, 0.36, span + 1.2, DECK_GREY)
    for x_edge in (-deck_w * 0.5, deck_w * 0.5):
        mb.add_box(x_edge, deck_y + 0.25, 0.0, 0.26, 0.65, span + 1.0, STEEL_BLUE)
        # Side pedestrian railings (1.25m high)
        mb.add_box(x_edge, deck_y + 1.25, 0.0, 0.10, 0.10, span, STEEL_DARK)
        mb.add_box(x_edge, deck_y + 0.85, 0.0, 0.08, 0.08, span, STEEL_DARK)

    # 3. Iconic Kathmandu Bowstring Steel Arch Trusses on Both Sides of Bridge!
    arch_segs = 16
    arch_h = 4.6
    for x_edge in (-deck_w * 0.52, deck_w * 0.52):
        prev_pt = None
        for i in range(arch_segs + 1):
            t = i / arch_segs
            z = -half_s + t * span
            y = deck_y + 0.35 + math.sin(t * math.pi) * arch_h
            pt = (x_edge, y, z)
            if prev_pt is not None:
                mb.add_beam(prev_pt, pt, 0.30, STEEL_BLUE)
                # Diagonal Warren truss web!
                mb.add_beam(prev_pt, (x_edge, deck_y + 0.25, z), 0.13, STEEL_DARK)
            # Vertical hanger rod from arch down to deck
            if 0 < i < arch_segs:
                mb.add_beam((x_edge, deck_y + 0.25, z), pt, 0.14, STEEL_BLUE)
            prev_pt = pt

    # Overhead cross-bracing & blue corrugated rain canopy roof!
    for i in range(2, arch_segs - 1, 2):
        t = i / arch_segs
        z = -half_s + t * span
        y = deck_y + 0.35 + math.sin(t * math.pi) * arch_h
        mb.add_beam((-deck_w * 0.52, y, z), (deck_w * 0.52, y, z), 0.18, STEEL_BLUE)
    # Translucent-blue steel shade canopy over the central 30m walkway
    mb.add_box(0.0, deck_y + 3.05, 0.0, deck_w + 0.55, 0.14, span - 5.0, CANOPY_BLUE)

    # 4. Iconic Baneshwor Overhead Commercial Fascia Banners facing Eastbound & Westbound traffic!
    # West face (+X -> facing traffic approaching from Maitighar/Everest Hotel)
    mb.add_box(-deck_w * 0.5 - 0.22, deck_y + 0.55, -7.0, 0.14, 1.35, 11.5, SIGN_PURPLE)
    mb.add_box(-deck_w * 0.5 - 0.28, deck_y + 0.55, -7.0, 0.06, 0.55, 8.8, SIGN_WHITE)
    mb.add_box(-deck_w * 0.5 - 0.22, deck_y + 0.55, 7.0, 0.14, 1.35, 11.5, SIGN_GREEN)
    mb.add_box(-deck_w * 0.5 - 0.28, deck_y + 0.55, 7.0, 0.06, 0.55, 8.8, SIGN_WHITE)
    # East face (-X -> facing Baneshwor Chowk & BICC)
    mb.add_box(deck_w * 0.5 + 0.22, deck_y + 0.55, -7.0, 0.14, 1.35, 11.5, SIGN_GREEN)
    mb.add_box(deck_w * 0.5 + 0.28, deck_y + 0.55, -7.0, 0.06, 0.55, 8.8, SIGN_WHITE)
    mb.add_box(deck_w * 0.5 + 0.22, deck_y + 0.55, 7.0, 0.14, 1.35, 11.5, SIGN_PURPLE)
    mb.add_box(deck_w * 0.5 + 0.28, deck_y + 0.55, 7.0, 0.06, 0.55, 8.8, SIGN_WHITE)

    mb.save_glb("assets/models/baneshwor_akashe_pul.glb", roughness=0.45, metallic=0.42)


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


if __name__ == "__main__":
    build_baneshwor_akashe_pul()
    build_everest_hotel()
    build_eyeplex_mall()
    build_baneshwor_traffic_booth()
    build_sajha_bus()
