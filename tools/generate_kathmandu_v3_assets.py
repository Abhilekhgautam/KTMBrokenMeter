#!/usr/bin/env python3
"""
Generates high-detail stylized binary glTF 2.0 (.glb) 3D models for
Kathmandu: Broken Meter v3 upgrades:
  - assets/models/safa_tempo.glb     (Iconic Kathmandu 3-wheel electric Safa Tempo)
  - assets/models/ktm_scooter.glb    (Kathmandu Honda Dio / NTorq scooter + helmeted rider)
  - assets/models/bus_stand.glb      (Authentic Kathmandu Pratikshalaya bus stand shelter)
  - assets/models/ktm_tree.glb       (Multi-branch organic leafy Kathmandu street tree)
  - assets/models/sajha_bus.glb      (Upgraded detailed Sajha Yatayat electric city bus)
  - assets/models/nepal_yatayat_bus.glb (Upgraded detailed Nepal Yatayat city bus)

Pure Python standard library (zero external dependencies).
"""

import json
import math
import os
import struct


class GlbBuilder:
    """Builds a valid binary glTF 2.0 (.glb) file with clean normals & baked crevice AO."""

    def __init__(self):
        self.positions = []
        self.normals = []
        self.colors = []

    def _shade(self, base_rgb, normal, emissive=0.0):
        if emissive >= 0.65:
            return (
                min(1.0, base_rgb[0]),
                min(1.0, base_rgb[1]),
                min(1.0, base_rgb[2]),
                0.45,
            )
        ao = 0.92 + 0.08 * max(-1.0, min(1.0, normal[1]))
        return (
            min(1.0, max(0.0, base_rgb[0] * ao)),
            min(1.0, max(0.0, base_rgb[1] * ao)),
            min(1.0, max(0.0, base_rgb[2] * ao)),
            1.0,
        )

    def add_tri(self, a, b, c, rgb, emissive=0.0):
        ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
        vx, vy, vz = c[0] - a[0], c[1] - a[1], c[2] - a[2]
        nx = uy * vz - uz * vy
        ny = uz * vx - ux * vz
        nz = ux * vy - uy * vx
        nl = math.sqrt(nx * nx + ny * ny + nz * nz)
        if nl < 1e-7:
            return
        n = (nx / nl, ny / nl, nz / nl)
        col = self._shade(rgb, n, emissive)
        for p in (a, b, c):
            self.positions.extend(p)
            self.normals.extend(n)
            self.colors.extend(col)

    def add_tri_smooth(self, a, b, c, na, nb, nc, rgb, emissive=0.0):
        for p, n in ((a, na), (b, nb), (c, nc)):
            col = self._shade(rgb, n, emissive)
            self.positions.extend(p)
            self.normals.extend(n)
            self.colors.extend(col)

    def add_quad(self, a, b, c, d, rgb, emissive=0.0):
        self.add_tri(a, b, c, rgb, emissive)
        self.add_tri(a, c, d, rgb, emissive)

    def add_box(self, center, size, rgb, emissive=0.0, taper_top_x=1.0, taper_top_z=1.0, shift_top_z=0.0, shift_top_x=0.0):
        cx, cy, cz = center
        hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
        tx, tz = hx * taper_top_x, hz * taper_top_z
        y0, y1 = cy - hy, cy + hy

        b0 = (cx - hx, y0, cz - hz)
        b1 = (cx + hx, y0, cz - hz)
        b2 = (cx + hx, y0, cz + hz)
        b3 = (cx - hx, y0, cz + hz)

        t0 = (cx - tx + shift_top_x, y1, cz - tz + shift_top_z)
        t1 = (cx + tx + shift_top_x, y1, cz - tz + shift_top_z)
        t2 = (cx + tx + shift_top_x, y1, cz + tz + shift_top_z)
        t3 = (cx - tx + shift_top_x, y1, cz + tz + shift_top_z)

        self.add_quad(t0, t3, t2, t1, rgb, emissive)  # Top (+Y)
        self.add_quad(b0, b1, b2, b3, rgb, emissive)  # Bottom (-Y)
        self.add_quad(b3, b2, t2, t3, rgb, emissive)  # Front (+Z)
        self.add_quad(b1, b0, t0, t1, rgb, emissive)  # Back (-Z)
        self.add_quad(b2, b1, t1, t2, rgb, emissive)  # Right (+X)
        self.add_quad(b0, b3, t3, t0, rgb, emissive)  # Left (-X)

    def add_cylinder(self, center, r_bot, r_top, height, segs, rgb, axis="y", emissive=0.0):
        cx, cy, cz = center
        hh = height * 0.5

        def pt(angle, r, h):
            ca, sa = math.cos(angle), math.sin(angle)
            if axis == "y":
                return (cx + ca * r, cy + h, cz + sa * r)
            if axis == "x":
                return (cx + h, cy + ca * r, cz + sa * r)
            return (cx + ca * r, cy + sa * r, cz + h)

        def rn(angle):
            ca, sa = math.cos(angle), math.sin(angle)
            if axis == "y":
                return (ca, 0.0, sa)
            if axis == "x":
                return (0.0, ca, sa)
            return (ca, sa, 0.0)

        top_c = pt(0.0, 0.0, hh)
        bot_c = pt(0.0, 0.0, -hh)
        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            p00, p01 = pt(a0, r_bot, -hh), pt(a1, r_bot, -hh)
            p10, p11 = pt(a0, r_top, hh), pt(a1, r_top, hh)
            n0, n1 = rn(a0), rn(a1)
            self.add_tri_smooth(p00, p10, p11, n0, n0, n1, rgb, emissive)
            self.add_tri_smooth(p00, p11, p01, n0, n1, n1, rgb, emissive)
            if r_top > 1e-4:
                self.add_tri(top_c, p11, p10, rgb, emissive)
            if r_bot > 1e-4:
                self.add_tri(bot_c, p00, p01, rgb, emissive)

    def add_sphere(self, center, rx, ry, rz, rings, segs, rgb, emissive=0.0, jitter=0.0, seed=1):
        cx, cy, cz = center
        pts = []
        for r in range(rings + 1):
            phi = math.pi * r / rings
            sp, cp = math.sin(phi), math.cos(phi)
            row = []
            for s in range(segs + 1):
                th = 2.0 * math.pi * s / segs
                st, ct = math.sin(th), math.cos(th)
                j = 1.0
                if jitter > 0.0 and 0 < r < rings:
                    h = math.sin((r * 17.3 + (s % segs) * 29.1 + seed * 7.7)) * 0.5 + math.cos((r * 11.7 - (s % segs) * 19.3 + seed * 3.1)) * 0.5
                    j = 1.0 + h * jitter
                x = cx + rx * sp * ct * j
                y = cy + ry * cp * j
                z = cz + rz * sp * st * j
                row.append(((x, y, z), (sp * ct, cp, sp * st)))
            pts.append(row)

        for r in range(rings):
            for s in range(segs):
                a, na = pts[r][s]
                b, nb = pts[r + 1][s]
                c, nc = pts[r + 1][s + 1]
                d, nd = pts[r][s + 1]
                if jitter > 0.0:
                    # Crisp faceted organic foliage look
                    self.add_tri(a, b, c, rgb, emissive)
                    self.add_tri(a, c, d, rgb, emissive)
                else:
                    self.add_tri_smooth(a, b, c, na, nb, nc, rgb, emissive)
                    self.add_tri_smooth(a, c, d, na, nc, nd, rgb, emissive)

    def add_limb(self, p0, p1, r0, r1, segs, rgb):
        """Tapered cylinder/branch from arbitrary 3D p0 to p1."""
        dx, dy, dz = p1[0] - p0[0], p1[1] - p0[1], p1[2] - p0[2]
        ln = math.sqrt(dx * dx + dy * dy + dz * dz)
        if ln < 1e-5:
            return
        ux, uy, uz = dx / ln, dy / ln, dz / ln
        # Pick perpendicular basis
        if abs(uy) < 0.9:
            ax, ay, az = 0.0, 1.0, 0.0
        else:
            ax, ay, az = 1.0, 0.0, 0.0
        bx = ay * uz - az * uy
        by = az * ux - ax * uz
        bz = ax * uy - ay * ux
        bl = math.sqrt(bx * bx + by * by + bz * bz)
        bx, by, bz = bx / bl, by / bl, bz / bl
        cx = uy * bz - uz * by
        cy = uz * bx - ux * bz
        cz = ux * by - uy * bx

        def ring(p, r, ang):
            ca, sa = math.cos(ang), math.sin(ang)
            nx = bx * ca + cx * sa
            ny = by * ca + cy * sa
            nz = bz * ca + cz * sa
            return (p[0] + nx * r, p[1] + ny * r, p[2] + nz * r), (nx, ny, nz)

        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            q00, n0 = ring(p0, r0, a0)
            q01, n1 = ring(p0, r0, a1)
            q10, _ = ring(p1, r1, a0)
            q11, _ = ring(p1, r1, a1)
            self.add_tri_smooth(q00, q10, q11, n0, n0, n1, rgb)
            self.add_tri_smooth(q00, q11, q01, n0, n1, n1, rgb)

    def add_wheel(self, center, radius, width, tire_rgb=(0.11, 0.11, 0.13), rim_rgb=(0.76, 0.78, 0.82)):
        self.add_cylinder(center, radius, radius, width, 16, tire_rgb, axis="x")
        self.add_cylinder(center, radius * 0.56, radius * 0.56, width + 0.02, 12, rim_rgb, axis="x")
        self.add_cylinder(center, radius * 0.22, radius * 0.22, width + 0.04, 10, (0.25, 0.27, 0.30), axis="x")

    def save_glb(self, path):
        vcount = len(self.positions) // 3
        pos_bytes = struct.pack(f"<{len(self.positions)}f", *self.positions)
        nrm_bytes = struct.pack(f"<{len(self.normals)}f", *self.normals)
        col_bytes = struct.pack(f"<{len(self.colors)}f", *self.colors)

        xs = self.positions[0::3]
        ys = self.positions[1::3]
        zs = self.positions[2::3]
        pmin = [min(xs), min(ys), min(zs)]
        pmax = [max(xs), max(ys), max(zs)]

        bin_data = pos_bytes + nrm_bytes + col_bytes
        while len(bin_data) % 4 != 0:
            bin_data += b"\x00"

        gltf = {
            "asset": {"version": "2.0", "generator": "KTMBrokenMeter v3 Asset Generator"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0}],
            "materials": [{
                "name": "VertexColored",
                "pbrMetallicRoughness": {
                    "baseColorFactor": [1.0, 1.0, 1.0, 1.0],
                    "metallicFactor": 0.08,
                    "roughnessFactor": 0.55,
                },
                "doubleSided": True,
            }],
            "meshes": [{
                "primitives": [{
                    "attributes": {"POSITION": 0, "NORMAL": 1, "COLOR_0": 2},
                    "material": 0,
                }]
            }],
            "buffers": [{"byteLength": len(bin_data)}],
            "bufferViews": [
                {"buffer": 0, "byteOffset": 0, "byteLength": len(pos_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": len(pos_bytes), "byteLength": len(nrm_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": len(pos_bytes) + len(nrm_bytes), "byteLength": len(col_bytes), "target": 34962},
            ],
            "accessors": [
                {"bufferView": 0, "componentType": 5126, "count": vcount, "type": "VEC3", "min": pmin, "max": pmax},
                {"bufferView": 1, "componentType": 5126, "count": vcount, "type": "VEC3"},
                {"bufferView": 2, "componentType": 5126, "count": vcount, "type": "VEC4"},
            ],
        }
        json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(json_bytes) % 4 != 0:
            json_bytes += b" "

        total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_data)
        header = struct.pack("<III", 0x46546C67, 2, total_len)
        json_chunk = struct.pack("<II", len(json_bytes), 0x4E4F534A) + json_bytes
        bin_chunk = struct.pack("<II", len(bin_data), 0x004E4942) + bin_data

        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(header + json_chunk + bin_chunk)
        print(f"Wrote {path} ({vcount} verts, {len(bin_data) // 1024} KB)")


def build_safa_tempo(out_path):
    """Iconic Kathmandu 3-wheel electric Safa Tempo (white + blue/green electric livery, +Z forward)."""
    b = GlbBuilder()
    white = (0.93, 0.94, 0.95)
    cream = (0.86, 0.87, 0.85)
    blue = (0.09, 0.44, 0.78)
    green = (0.14, 0.62, 0.34)
    dark = (0.14, 0.15, 0.18)
    glass = (0.18, 0.25, 0.32)
    chrome = (0.78, 0.80, 0.84)
    seat_brown = (0.42, 0.22, 0.14)
    canvas = (0.16, 0.26, 0.42)

    # 3 Wheels: 1 centered front wheel (+Z), 2 rear wheels (-Z)
    b.add_wheel((0.0, 0.27, 1.18), 0.27, 0.16)
    b.add_wheel((-0.64, 0.29, -0.82), 0.29, 0.18)
    b.add_wheel((0.64, 0.29, -0.82), 0.29, 0.18)

    # Chassis & battery box underneath
    b.add_box((0.0, 0.36, -0.15), (1.16, 0.16, 2.25), dark)
    b.add_box((0.0, 0.45, -0.70), (1.02, 0.22, 0.75), (0.20, 0.22, 0.25))  # Heavy battery pack

    # Front mudguard & steering fork
    b.add_box((0.0, 0.52, 1.18), (0.26, 0.08, 0.56), white)
    b.add_limb((0.0, 0.27, 1.18), (0.0, 0.95, 0.96), 0.045, 0.045, 8, chrome)

    # Front sloped aerodynamic nose cowl (tapered classic Safa Tempo face)
    b.add_box((0.0, 0.82, 1.16), (1.18, 0.72, 0.68), white, taper_top_x=0.88, taper_top_z=0.72, shift_top_z=-0.08)
    # Iconic blue & green electric stripes wrapping front & sides
    b.add_box((0.0, 0.68, 1.24), (1.21, 0.12, 0.56), blue, taper_top_x=0.96)
    b.add_box((0.0, 0.58, 1.26), (1.22, 0.07, 0.52), green)
    # Chrome front steel crash bar bumper
    b.add_box((0.0, 0.50, 1.56), (1.18, 0.06, 0.06), chrome)
    b.add_box((-0.44, 0.50, 1.46), (0.06, 0.06, 0.22), chrome)
    b.add_box((0.44, 0.50, 1.46), (0.06, 0.06, 0.22), chrome)

    # Big signature center round headlamp + turn signals
    b.add_cylinder((0.0, 0.86, 1.51), 0.13, 0.13, 0.08, 14, chrome, axis="z")
    b.add_cylinder((0.0, 0.86, 1.54), 0.10, 0.10, 0.04, 14, (1.0, 0.96, 0.82), axis="z", emissive=0.9)
    for sx in (-0.44, 0.44):
        b.add_box((sx, 0.78, 1.48), (0.12, 0.08, 0.05), (0.98, 0.62, 0.12), emissive=0.75)

    # Windshield frame & tilted glass
    b.add_box((0.0, 1.44, 0.96), (1.14, 0.56, 0.10), white, taper_top_x=0.92, shift_top_z=-0.16)
    b.add_box((0.0, 1.44, 0.98), (0.98, 0.44, 0.08), glass, taper_top_x=0.94, shift_top_z=-0.14)
    # Blue "SAFA TEMPO" destination brow strip above windshield
    b.add_box((0.0, 1.72, 0.82), (1.08, 0.12, 0.12), blue)
    b.add_box((0.0, 1.72, 0.88), (0.76, 0.06, 0.02), (0.98, 0.92, 0.40))

    # Driver seat + seated driver silhouette inside front cab!
    b.add_box((0.0, 0.76, 0.58), (0.46, 0.14, 0.42), dark)
    b.add_box((0.0, 1.04, 0.40), (0.44, 0.48, 0.12), dark)
    # Driver torso & head
    b.add_box((0.0, 1.10, 0.58), (0.38, 0.44, 0.24), (0.18, 0.34, 0.52))
    b.add_sphere((0.0, 1.46, 0.58), 0.13, 0.14, 0.13, 8, 10, (0.58, 0.42, 0.30))
    b.add_sphere((0.0, 1.52, 0.57), 0.135, 0.09, 0.135, 6, 10, (0.12, 0.12, 0.14))

    # Rear passenger cabin lower body sides (waist-high white panels + blue/green stripe)
    for sx in (-0.66, 0.66):
        b.add_box((sx, 0.78, -0.58), (0.10, 0.66, 1.92), white)
        b.add_box((sx * 1.02, 0.68, -0.58), (0.04, 0.12, 1.92), blue)
        b.add_box((sx * 1.02, 0.57, -0.58), (0.04, 0.06, 1.92), green)
        # Rolled-up canvas monsoon curtain under roof eave
        b.add_cylinder((sx * 0.98, 1.66, -0.58), 0.055, 0.055, 1.88, 10, canvas, axis="z")

    # Passenger floor & twin inward-facing Kathmandu tempo benches
    b.add_box((0.0, 0.48, -0.58), (1.28, 0.08, 1.92), (0.28, 0.29, 0.31))
    for sx in (-0.46, 0.46):
        b.add_box((sx, 0.72, -0.62), (0.32, 0.09, 1.72), seat_brown)
        b.add_box((sx * 1.24, 0.96, -0.62), (0.08, 0.32, 1.72), seat_brown)

    # Rear open boarding frame, rear step & vertical roof stanchion pillars
    b.add_box((0.0, 0.38, -1.62), (0.88, 0.06, 0.24), chrome)  # Rear boarding step
    for sx in (-0.64, 0.64):
        for sz in (0.36, -0.25, -0.88, -1.50):
            b.add_box((sx, 1.40, sz), (0.06, 0.68, 0.06), white)
        # Rear corner panels + red brake lights
        b.add_box((sx * 0.86, 0.78, -1.52), (0.24, 0.64, 0.08), white)
        b.add_box((sx * 0.86, 0.66, -1.57), (0.16, 0.12, 0.04), (0.95, 0.14, 0.14), emissive=0.85)
        b.add_box((sx * 0.86, 0.78, -1.57), (0.14, 0.08, 0.04), (0.98, 0.65, 0.10), emissive=0.75)

    # White fiberglass canopy roof with gentle crown + metal luggage rack
    b.add_box((0.0, 1.77, -0.36), (1.36, 0.12, 2.42), cream, taper_top_x=0.90, taper_top_z=0.95)
    b.add_box((0.0, 1.85, -0.44), (1.12, 0.05, 1.96), white)
    # Roof rack rails
    for sx in (-0.52, 0.52):
        b.add_box((sx, 1.93, -0.46), (0.04, 0.04, 1.76), chrome)
    for sz in (0.38, -0.46, -1.30):
        b.add_box((0.0, 1.93, sz), (1.08, 0.04, 0.04), chrome)

    # Side mirrors
    for sx in (-0.72, 0.72):
        b.add_box((sx, 1.38, 0.92), (0.12, 0.16, 0.05), dark)

    b.save_glb(out_path)


def build_ktm_scooter(out_path):
    """Kathmandu Honda Dio / TVS NTorq style scooter with seated helmeted rider (+Z forward)."""
    b = GlbBuilder()
    body_red = (0.82, 0.14, 0.18)
    matte_dark = (0.15, 0.16, 0.19)
    silver = (0.76, 0.79, 0.84)
    seat_blk = (0.11, 0.11, 0.13)
    chrome = (0.84, 0.86, 0.90)

    # Front & Rear sporty scooter wheels
    b.add_wheel((0.0, 0.24, 0.64), 0.24, 0.12, rim_rgb=(0.24, 0.25, 0.28))
    b.add_wheel((0.0, 0.24, -0.62), 0.24, 0.13, rim_rgb=(0.24, 0.25, 0.28))

    # Flat floorboard & lower frame
    b.add_box((0.0, 0.28, 0.02), (0.44, 0.09, 0.86), matte_dark)
    # Front mudguard
    b.add_box((0.0, 0.44, 0.68), (0.18, 0.07, 0.36), body_red)

    # Sculpted sporty front apron / leg-shield
    b.add_box((0.0, 0.68, 0.56), (0.46, 0.66, 0.30), body_red, taper_top_x=0.80, taper_top_z=0.70, shift_top_z=-0.08)
    b.add_box((0.0, 0.66, 0.70), (0.28, 0.38, 0.06), matte_dark, taper_top_x=0.75)
    # V-shaped LED headlight + amber indicators
    b.add_box((0.0, 0.72, 0.73), (0.24, 0.14, 0.05), (0.98, 0.97, 0.88), emissive=0.92)
    for sx in (-0.17, 0.17):
        b.add_box((sx, 0.78, 0.69), (0.07, 0.06, 0.05), (0.98, 0.58, 0.08), emissive=0.80)

    # Handlebar cowl, grips, mirrors & visor
    b.add_box((0.0, 1.03, 0.44), (0.32, 0.14, 0.18), body_red)
    b.add_box((0.0, 1.06, 0.52), (0.22, 0.12, 0.04), (0.12, 0.14, 0.18))  # Smoked visor
    b.add_cylinder((0.0, 1.02, 0.40), 0.026, 0.026, 0.68, 10, matte_dark, axis="x")
    for sx in (-0.30, 0.30):
        b.add_limb((sx * 0.75, 1.06, 0.42), (sx * 1.10, 1.18, 0.44), 0.012, 0.012, 6, matte_dark)
        b.add_box((sx * 1.12, 1.19, 0.43), (0.11, 0.07, 0.03), matte_dark)

    # Tapered rear scooter body fairing + sporty silver accent
    b.add_box((0.0, 0.58, -0.34), (0.48, 0.42, 0.86), body_red, taper_top_x=0.88, taper_top_z=0.90)
    for sx in (-0.25, 0.25):
        b.add_box((sx, 0.58, -0.34), (0.04, 0.10, 0.68), silver)
    # Stepped black seat + rear grab rail
    b.add_box((0.0, 0.82, -0.26), (0.36, 0.13, 0.76), seat_blk, taper_top_x=0.86)
    b.add_box((0.0, 0.86, -0.72), (0.36, 0.05, 0.12), silver)
    # Exhaust muffler on right side + rear red taillight
    b.add_cylinder((0.23, 0.30, -0.58), 0.065, 0.055, 0.56, 10, (0.22, 0.23, 0.26), axis="z")
    b.add_box((0.0, 0.72, -0.79), (0.22, 0.10, 0.05), (0.96, 0.12, 0.12), emissive=0.88)
    b.add_box((0.0, 0.48, -0.80), (0.14, 0.10, 0.03), (0.94, 0.16, 0.16))  # Nepali red private plate

    # Integrated Seated Kathmandu Rider with Full-Face Helmet!
    jacket = (0.16, 0.22, 0.30)
    jeans = (0.15, 0.20, 0.32)
    shoe = (0.12, 0.12, 0.14)
    helmet = (0.18, 0.20, 0.24)
    visor = (0.08, 0.10, 0.14)
    skin = (0.62, 0.45, 0.33)

    # Legs bent onto floorboard
    for sx in (-0.15, 0.15):
        b.add_limb((sx, 0.84, -0.18), (sx * 1.15, 0.66, 0.16), 0.075, 0.065, 8, jeans)  # Thigh
        b.add_limb((sx * 1.15, 0.66, 0.16), (sx * 1.05, 0.36, 0.14), 0.062, 0.052, 8, jeans)  # Shin
        b.add_box((sx * 1.05, 0.34, 0.20), (0.10, 0.07, 0.20), shoe)  # Foot

    # Torso leaning slightly forward + backpack!
    b.add_box((0.0, 1.12, -0.16), (0.38, 0.48, 0.24), jacket, taper_top_x=1.08, shift_top_z=0.06)
    b.add_box((0.0, 1.14, -0.32), (0.30, 0.38, 0.14), (0.24, 0.26, 0.28))  # Commuter backpack

    # Arms gripping handlebars
    for sx in (-0.21, 0.21):
        b.add_limb((sx, 1.28, -0.09), (sx * 1.25, 1.08, 0.14), 0.058, 0.050, 8, jacket)
        b.add_limb((sx * 1.25, 1.08, 0.14), (sx * 1.38, 1.02, 0.39), 0.048, 0.042, 8, jacket)
        b.add_sphere((sx * 1.38, 1.02, 0.40), 0.045, 0.045, 0.045, 6, 8, (0.12, 0.12, 0.14))

    # Neck + Full-face helmet + tinted visor
    b.add_cylinder((0.0, 1.39, -0.08), 0.06, 0.06, 0.09, 8, skin)
    b.add_sphere((0.0, 1.52, -0.06), 0.145, 0.155, 0.165, 8, 12, helmet)
    b.add_box((0.0, 1.52, 0.08), (0.19, 0.09, 0.07), visor)
    b.add_box((0.0, 1.63, -0.06), (0.05, 0.04, 0.24), body_red)  # Racing stripe on helmet

    b.save_glb(out_path)


def build_bus_stand(out_path):
    """Authentic Kathmandu Pratikshalaya (Bus Stand Shelter), 7.2m wide along X, opens toward +Z road."""
    b = GlbBuilder()
    steel_blue = (0.14, 0.38, 0.66)
    canopy_blue = (0.12, 0.42, 0.72)
    canopy_trim = (0.86, 0.20, 0.22)
    dark_steel = (0.20, 0.23, 0.28)
    concrete = (0.68, 0.66, 0.62)
    bench_metal = (0.58, 0.62, 0.68)
    ad_cream = (0.94, 0.90, 0.80)
    gold = (0.95, 0.76, 0.16)
    green_bin = (0.16, 0.56, 0.30)

    # Raised concrete shelter platform pad (7.2m x 2.3m x 0.14m)
    b.add_box((0.0, 0.07, 0.0), (7.20, 0.14, 2.30), concrete)

    # 4 Main steel truss columns along rear + 2 slender front edge support posts at ends
    for sx in (-3.25, -1.10, 1.10, 3.25):
        b.add_box((sx, 0.28, -0.82), (0.34, 0.28, 0.34), (0.52, 0.50, 0.48))  # Concrete footing
        b.add_cylinder((sx, 1.62, -0.82), 0.075, 0.075, 2.75, 10, dark_steel)
        # Cantilever steel bracket supporting roof toward +Z road
        b.add_limb((sx, 2.52, -0.82), (sx, 2.88, 0.72), 0.05, 0.04, 8, dark_steel)
        b.add_limb((sx, 2.15, -0.82), (sx, 2.74, 0.15), 0.04, 0.04, 8, dark_steel)

    # Rear metallic windbreak & Kathmandu commuter route / ad panel wall
    b.add_box((0.0, 1.48, -0.88), (6.50, 1.72, 0.09), steel_blue)
    # 3 framed poster/route map panels facing the street (+Z)
    panel_cols = [(0.92, 0.24, 0.22), (0.14, 0.34, 0.64), (0.16, 0.52, 0.36)]
    for idx, px in enumerate((-2.15, 0.0, 2.15)):
        b.add_box((px, 1.52, -0.81), (1.88, 1.24, 0.05), dark_steel)
        b.add_box((px, 1.52, -0.78), (1.76, 1.12, 0.03), ad_cream)
        b.add_box((px, 1.88, -0.76), (1.66, 0.26, 0.02), panel_cols[idx])
        b.add_box((px, 1.38, -0.76), (1.42, 0.12, 0.02), (0.28, 0.30, 0.34))
        b.add_box((px, 1.18, -0.76), (1.18, 0.10, 0.02), gold)

    # Side glass/steel windscreens at left & right ends
    for sx in (-3.25, 3.25):
        b.add_box((sx, 1.44, -0.10), (0.06, 1.65, 1.40), dark_steel)
        b.add_box((sx, 1.48, -0.10), (0.08, 1.36, 1.12), (0.34, 0.46, 0.56))

    # Sloped corrugated Kathmandu blue canopy roof with crimson fascia strip!
    # 5 angled ribs creating a gentle arch over the commuters
    b.add_box((0.0, 2.86, 0.04), (7.50, 0.14, 2.65), canopy_blue, taper_top_z=0.92)
    b.add_box((0.0, 2.95, 0.04), (7.38, 0.09, 1.85), (0.16, 0.48, 0.80))
    # Corrugated roof ridges
    for rx in range(-14, 15):
        b.add_box((rx * 0.25, 2.96, 0.04), (0.06, 0.04, 2.55), (0.10, 0.34, 0.62))
    # Front crimson & yellow Kathmandu Metropolitan City bus-stop header board!
    b.add_box((0.0, 2.86, 1.36), (7.52, 0.28, 0.08), canopy_trim)
    b.add_box((0.0, 2.86, 1.41), (4.60, 0.14, 0.03), gold)  # Glowing header bar

    # Warm overhead shelter tube light underneath canopy (glows at dusk/night!)
    b.add_box((0.0, 2.75, 0.05), (3.40, 0.06, 0.10), (1.0, 0.96, 0.84), emissive=0.88)

    # Two 3-seater metallic perforated commuter benches with armrests
    for bx in (-1.55, 1.55):
        b.add_box((bx, 0.54, -0.34), (2.45, 0.07, 0.48), bench_metal)
        b.add_box((bx, 0.84, -0.56), (2.45, 0.40, 0.06), bench_metal)
        for lx in (bx - 0.95, bx, bx + 0.95):
            b.add_box((lx, 0.34, -0.34), (0.08, 0.42, 0.40), dark_steel)
        for ax in (bx - 1.18, bx + 1.18):
            b.add_box((ax, 0.68, -0.34), (0.06, 0.22, 0.42), dark_steel)

    # Iconic tall blue-and-yellow "BUS STOP" metal sign pole at right edge (+X)
    b.add_cylinder((3.85, 1.65, 0.55), 0.05, 0.05, 3.30, 10, dark_steel)
    b.add_box((3.85, 2.92, 0.55), (0.72, 0.72, 0.08), steel_blue)
    b.add_box((3.85, 2.92, 0.60), (0.62, 0.62, 0.02), gold)
    b.add_box((3.85, 2.92, 0.615), (0.44, 0.32, 0.02), steel_blue)  # Bus pictogram block

    # Green Kathmandu Metro roadside dustbin at left edge (-X)
    b.add_cylinder((-3.68, 0.48, 0.32), 0.20, 0.24, 0.78, 12, green_bin)
    b.add_cylinder((-3.68, 0.90, 0.32), 0.25, 0.22, 0.10, 12, dark_steel)

    b.save_glb(out_path)


def build_ktm_tree(out_path):
    """Organic multi-branch Kathmandu Peepal/Jacaranda street tree (replaces plastic balloon blobs!)."""
    b = GlbBuilder()
    bark_dark = (0.28, 0.21, 0.15)
    bark_mid = (0.36, 0.27, 0.19)

    # Flared root buttresses + main gnarled trunk
    b.add_limb((0.0, -0.1, 0.0), (0.06, 1.6, -0.04), 0.38, 0.25, 10, bark_dark)
    b.add_limb((0.06, 1.5, -0.04), (-0.04, 3.1, 0.06), 0.25, 0.18, 9, bark_mid)
    for k in range(5):
        ang = k * (2.0 * math.pi / 5.0) + 0.3
        b.add_limb((math.cos(ang) * 0.42, -0.05, math.sin(ang) * 0.42),
                   (math.cos(ang) * 0.12, 0.75, math.sin(ang) * 0.12), 0.14, 0.09, 6, bark_dark)

    # 6 spreading main boughs + secondary forks
    branches = [
        ((0.02, 2.5, 0.02), (1.65, 4.3, 0.95), 0.14, 0.07),
        ((0.02, 2.7, 0.02), (-1.55, 4.5, 1.05), 0.14, 0.07),
        ((-0.02, 2.6, 0.04), (1.35, 4.6, -1.25), 0.13, 0.06),
        ((-0.02, 2.8, 0.04), (-1.45, 4.4, -1.15), 0.13, 0.06),
        ((-0.04, 3.0, 0.05), (0.25, 5.4, 0.35), 0.14, 0.07),
        ((-0.04, 2.9, 0.05), (-0.35, 5.2, -0.55), 0.13, 0.06),
    ]
    for p0, p1, r0, r1 in branches:
        b.add_limb(p0, p1, r0, r1, 7, bark_mid)

    # 20 varied organic foliage clusters with sunlit/mid/shaded natural green hues
    leaf_palette = [
        (0.22, 0.44, 0.18),  # Deep shaded olive green
        (0.28, 0.52, 0.21),  # Rich Peepal green
        (0.35, 0.58, 0.24),  # Sunlit canopy green
        (0.41, 0.62, 0.25),  # Bright fresh leaf tips
        (0.24, 0.47, 0.22),  # Cool shadow emerald
    ]
    canopy_clusters = [
        # Lower outer skirt (shaded)
        ((1.85, 4.25, 1.05), 1.35, 0.95, 1.25, 0),
        ((-1.75, 4.35, 1.15), 1.30, 0.95, 1.30, 0),
        ((1.55, 4.35, -1.35), 1.35, 0.92, 1.25, 4),
        ((-1.65, 4.25, -1.25), 1.32, 0.96, 1.28, 0),
        ((0.15, 4.10, 1.95), 1.25, 0.88, 1.15, 1),
        ((-0.20, 4.15, -1.85), 1.28, 0.90, 1.20, 4),
        ((2.15, 4.30, -0.15), 1.22, 0.88, 1.18, 1),
        ((-2.10, 4.35, 0.05), 1.24, 0.90, 1.22, 1),
        # Mid crown (lush varied green)
        ((1.25, 5.15, 0.75), 1.45, 1.05, 1.35, 1),
        ((-1.20, 5.25, 0.85), 1.40, 1.05, 1.40, 2),
        ((1.10, 5.20, -0.95), 1.38, 1.02, 1.35, 1),
        ((-1.15, 5.10, -0.90), 1.42, 1.04, 1.32, 2),
        ((0.05, 5.00, 1.35), 1.30, 0.95, 1.25, 2),
        ((-0.10, 5.05, -1.30), 1.32, 0.96, 1.28, 1),
        # Upper sunlit crown
        ((0.65, 6.05, 0.40), 1.30, 1.02, 1.25, 2),
        ((-0.70, 6.10, 0.30), 1.28, 1.00, 1.24, 3),
        ((0.50, 5.95, -0.55), 1.25, 0.98, 1.22, 2),
        ((-0.55, 6.00, -0.50), 1.22, 0.96, 1.20, 3),
        ((0.00, 6.65, 0.05), 1.35, 1.05, 1.30, 3),
        ((0.25, 6.35, 0.15), 1.05, 0.85, 1.05, 3),
    ]
    for idx, (pos, rx, ry, rz, ci) in enumerate(canopy_clusters):
        b.add_sphere(pos, rx, ry, rz, 5, 7, leaf_palette[ci], jitter=0.19, seed=idx + 3)

    b.save_glb(out_path)


def build_detailed_city_bus(out_path, length, primary_rgb, secondary_rgb, stripe_rgb, has_roof_rack=False):
    """Upgraded high-detail Kathmandu city bus (chamfered roof, recessed windows, AC pods, mirrors, LED display, bumpers)."""
    b = GlbBuilder()
    hl = length * 0.5
    w = 2.48
    hw = w * 0.5
    dark = (0.14, 0.15, 0.18)
    glass = (0.16, 0.22, 0.28)
    glass_hi = (0.24, 0.33, 0.42)
    chrome = (0.76, 0.79, 0.84)
    bumper = (0.20, 0.22, 0.25)

    # 4 heavy bus wheels with deep dark wheel wells
    wz_front = hl * 0.56
    wz_rear = -hl * 0.52
    for wz in (wz_front, wz_rear):
        for sx in (-hw + 0.14, hw - 0.14):
            b.add_wheel((sx, 0.50, wz), 0.50, 0.30, rim_rgb=(0.70, 0.72, 0.76))
            b.add_box((sx * 0.95, 0.58, wz), (0.34, 0.52, 1.18), (0.08, 0.08, 0.10))

    # Undercarriage & front/rear sculpted bumpers
    b.add_box((0.0, 0.44, 0.0), (w - 0.16, 0.28, length - 0.25), dark)
    b.add_box((0.0, 0.56, hl + 0.04), (w + 0.04, 0.36, 0.20), bumper)
    b.add_box((0.0, 0.56, -hl - 0.04), (w + 0.04, 0.34, 0.18), bumper)

    # Lower body beltline (0.58m .. 1.62m)
    b.add_box((0.0, 1.10, 0.0), (w, 1.06, length), primary_rgb)
    # Crisp racing/livery stripes along both sides
    b.add_box((0.0, 1.50, 0.0), (w + 0.03, 0.18, length + 0.01), secondary_rgb)
    b.add_box((0.0, 1.34, 0.0), (w + 0.03, 0.10, length + 0.01), stripe_rgb)

    # Upper window band (1.62m .. 2.74m) — dark glass recess + vertical body pillars
    b.add_box((0.0, 2.18, -0.04), (w - 0.08, 1.08, length - 0.18), glass)
    # Subtle window glass reflection strip
    b.add_box((0.0, 2.38, -0.04), (w - 0.05, 0.24, length - 0.30), glass_hi)

    # Side vertical mullions between 6 passenger windows
    num_win = 6
    win_start = -hl + 0.55
    win_end = hl - 0.85
    for i in range(num_win + 1):
        z = win_start + (win_end - win_start) * i / num_win
        for sx in (-hw + 0.02, hw - 0.02):
            b.add_box((sx, 2.18, z), (0.09, 1.12, 0.14), secondary_rgb)
    # Front boarding door (left side -X in Nepal LHD!)
    b.add_box((-hw - 0.01, 1.56, hl - 0.55), (0.06, 1.98, 0.86), dark)
    b.add_box((-hw - 0.02, 1.88, hl - 0.55), (0.05, 1.05, 0.72), glass_hi)

    # Chamfered upper crown & rounded-style roof (2.74m .. 3.16m)
    b.add_box((0.0, 2.86, 0.0), (w, 0.26, length), secondary_rgb, taper_top_x=0.95, taper_top_z=0.97)
    b.add_box((0.0, 3.06, 0.0), (w * 0.94, 0.16, length * 0.96), (0.86, 0.88, 0.90), taper_top_x=0.90, taper_top_z=0.95)

    # Roof AC unit pods OR classic Nepal Yatayat steel roof luggage rack
    if has_roof_rack:
        for sx in (-0.92, 0.92):
            b.add_box((sx, 3.30, -0.40), (0.06, 0.06, length * 0.68), chrome)
        for z_off in (-hl * 0.65, -hl * 0.20, hl * 0.25, hl * 0.52):
            b.add_box((0.0, 3.30, z_off), (1.90, 0.06, 0.06), chrome)
            for sx in (-0.92, 0.92):
                b.add_box((sx, 3.18, z_off), (0.05, 0.22, 0.05), dark)
    else:
        b.add_box((0.0, 3.24, 0.40), (1.42, 0.24, 2.30), (0.90, 0.92, 0.94), taper_top_x=0.88, taper_top_z=0.92)
        b.add_box((0.0, 3.22, -2.10), (1.28, 0.20, 1.65), (0.86, 0.88, 0.90), taper_top_x=0.88, taper_top_z=0.92)

    # Front face: panoramic sloped windshield, amber LED destination board, radiator grille, headlights & wipers!
    b.add_box((0.0, 2.12, hl - 0.02), (w - 0.14, 1.02, 0.12), glass)
    b.add_box((0.0, 2.80, hl + 0.02), (1.68, 0.22, 0.06), dark)
    b.add_box((0.0, 2.80, hl + 0.055), (1.42, 0.12, 0.02), (1.0, 0.72, 0.14), emissive=0.85)  # LED route display
    # Radiator grille + chrome badge
    b.add_box((0.0, 1.02, hl + 0.02), (1.28, 0.44, 0.06), dark)
    for gy in (0.90, 1.02, 1.14):
        b.add_box((0.0, gy, hl + 0.05), (1.16, 0.03, 0.03), chrome)
    # Headlights & fog lights
    for sx in (-0.90, 0.90):
        b.add_box((sx, 0.94, hl + 0.03), (0.34, 0.18, 0.06), (1.0, 0.96, 0.82), emissive=0.92)
        b.add_box((sx, 0.60, hl + 0.13), (0.22, 0.10, 0.04), (1.0, 0.88, 0.56), emissive=0.75)
        # Tall wing mirrors
        b.add_limb((sx * 1.25, 2.38, hl - 0.15), (sx * 1.48, 2.45, hl + 0.25), 0.02, 0.02, 6, dark)
        b.add_box((sx * 1.48, 2.24, hl + 0.26), (0.14, 0.36, 0.08), dark)

    # Rear engine vents + brake light clusters
    b.add_box((0.0, 1.10, -hl - 0.02), (1.62, 0.56, 0.06), dark)
    for sx in (-0.98, 0.98):
        b.add_box((sx, 1.04, -hl - 0.03), (0.20, 0.42, 0.06), (0.95, 0.14, 0.14), emissive=0.88)
        b.add_box((sx, 2.86, -hl - 0.02), (0.16, 0.09, 0.04), (0.96, 0.16, 0.14), emissive=0.82)

    b.save_glb(out_path)


def main():
    build_safa_tempo("assets/models/safa_tempo.glb")
    build_ktm_scooter("assets/models/ktm_scooter.glb")
    build_bus_stand("assets/models/bus_stand.glb")
    build_ktm_tree("assets/models/ktm_tree.glb")
    build_detailed_city_bus(
        "assets/models/sajha_bus.glb",
        length=9.8,
        primary_rgb=(0.11, 0.56, 0.25),
        secondary_rgb=(0.95, 0.96, 0.97),
        stripe_rgb=(0.07, 0.40, 0.18),
        has_roof_rack=False,
    )
    build_detailed_city_bus(
        "assets/models/nepal_yatayat_bus.glb",
        length=8.8,
        primary_rgb=(0.94, 0.93, 0.90),
        secondary_rgb=(0.14, 0.36, 0.72),
        stripe_rgb=(0.82, 0.16, 0.18),
        has_roof_rack=True,
    )
    print("All v3 Kathmandu assets generated successfully!")


if __name__ == "__main__":
    main()
