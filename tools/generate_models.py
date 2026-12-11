#!/usr/bin/env python3
"""
Generates stylized, low-poly binary glTF 2.0 (.glb) 3D models for
Kathmandu: Broken Meter — 6 sculpted Nepali vehicles and 5 iconic
Kathmandu landmarks.

Pure Python standard library (zero external dependencies).
All generated .glb files can also be opened/edited in Blockbench or Blender,
or replaced with any third-party CC0 .glb models using the same filenames.

Usage:
    python3 tools/generate_models.py
"""

import json
import math
import os
import struct


class GlbBuilder:
    """Builds a valid binary glTF 2.0 (.glb) file with faceted normals and baked lighting."""

    def __init__(self, sun_dir=(-0.45, 0.78, 0.43)):
        sl = math.sqrt(sum(c * c for c in sun_dir))
        self.sun = tuple(c / sl for c in sun_dir)
        self.positions = []
        self.normals = []
        self.colors = []

    def _shade(self, base_rgb, normal, emissive=0.0):
        # Clean PBR-ready albedo (real-time GLSL sun + PCF shadows handle directional lighting!).
        # Encode emissive surfaces in alpha < 0.85 so world.fs renders glowing headlights, signs & lamps with Bloom!
        if emissive >= 0.65:
            return (
                min(1.0, base_rgb[0]),
                min(1.0, base_rgb[1]),
                min(1.0, base_rgb[2]),
                0.45,
            )
        # Subtle crevice/ground-bounce tint (0.93..1.02) without fighting real-time directional sun
        ao = 0.96 + 0.04 * max(-1.0, min(1.0, normal[1]))
        return (
            min(1.0, base_rgb[0] * ao),
            min(1.0, base_rgb[1] * ao),
            min(1.0, base_rgb[2] * ao),
            1.0,
        )

    def add_tri_smooth(self, a, b, c, na, nb, nc, rgb, emissive=0.0):
        for p, n in ((a, na), (b, nb), (c, nc)):
            col = self._shade(rgb, n, emissive)
            self.positions.extend(p)
            self.normals.extend(n)
            self.colors.extend(col)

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

    def add_quad(self, a, b, c, d, rgb, emissive=0.0):
        self.add_tri(a, b, c, rgb, emissive)
        self.add_tri(a, c, d, rgb, emissive)

    def add_box(self, center, size, rgb, emissive=0.0, taper_top_x=1.0, taper_top_z=1.0, shift_top_z=0.0):
        """Axis-aligned box with optional top tapering/sloping for hoods, cabins & roofs."""
        cx, cy, cz = center
        hx, hy, hz = size[0] * 0.5, size[1] * 0.5, size[2] * 0.5
        tx, tz = hx * taper_top_x, hz * taper_top_z
        y0, y1 = cy - hy, cy + hy

        # Bottom 4
        b0 = (cx - hx, y0, cz - hz)
        b1 = (cx + hx, y0, cz - hz)
        b2 = (cx + hx, y0, cz + hz)
        b3 = (cx - hx, y0, cz + hz)

        # Top 4
        t0 = (cx - tx, y1, cz - tz + shift_top_z)
        t1 = (cx + tx, y1, cz - tz + shift_top_z)
        t2 = (cx + tx, y1, cz + tz + shift_top_z)
        t3 = (cx - tx, y1, cz + tz + shift_top_z)

        # Outward CCW faces
        self.add_quad(t0, t3, t2, t1, rgb, emissive)  # Top (+Y)
        self.add_quad(b0, b1, b2, b3, rgb, emissive)  # Bottom (-Y)
        self.add_quad(b3, b2, t2, t3, rgb, emissive)  # Front (+Z)
        self.add_quad(b1, b0, t0, t1, rgb, emissive)  # Back (-Z)
        self.add_quad(b2, b1, t1, t2, rgb, emissive)  # Right (+X)
        self.add_quad(b0, b3, t3, t0, rgb, emissive)  # Left (-X)

    def add_cylinder(self, center, radius_bottom, radius_top, height, segs, rgb, axis="y", emissive=0.0):
        cx, cy, cz = center
        hh = height * 0.5

        def pt(angle, r, h):
            ca, sa = math.cos(angle), math.sin(angle)
            if axis == "y":
                return (cx + ca * r, cy + h, cz + sa * r)
            if axis == "x":
                return (cx + h, cy + ca * r, cz + sa * r)
            return (cx + ca * r, cy + sa * r, cz + h)

        def radial_n(angle):
            ca, sa = math.cos(angle), math.sin(angle)
            if axis == "y":
                return (ca, 0.0, sa)
            if axis == "x":
                return (0.0, ca, sa)
            return (ca, sa, 0.0)

        c_bot = pt(0, 0, -hh)
        c_top = pt(0, 0, hh)
        for i in range(segs):
            a0 = 2.0 * math.pi * i / segs
            a1 = 2.0 * math.pi * (i + 1) / segs
            p00 = pt(a0, radius_bottom, -hh)
            p10 = pt(a1, radius_bottom, -hh)
            p11 = pt(a1, radius_top, hh)
            p01 = pt(a0, radius_top, hh)
            n0 = radial_n(a0)
            n1 = radial_n(a1)
            if axis == "y":
                self.add_tri_smooth(p00, p01, p11, n0, n0, n1, rgb, emissive)
                self.add_tri_smooth(p00, p11, p10, n0, n1, n1, rgb, emissive)
                if radius_top > 1e-4:
                    self.add_tri(c_top, p11, p01, rgb, emissive)
                if radius_bottom > 1e-4:
                    self.add_tri(c_bot, p00, p10, rgb, emissive)
            elif axis == "x":
                self.add_tri_smooth(p00, p10, p11, n0, n1, n1, rgb, emissive)
                self.add_tri_smooth(p00, p11, p01, n0, n1, n0, rgb, emissive)
                if radius_top > 1e-4:
                    self.add_tri(c_top, p01, p11, rgb, emissive)
                if radius_bottom > 1e-4:
                    self.add_tri(c_bot, p10, p00, rgb, emissive)
            else:
                self.add_tri_smooth(p00, p10, p11, n0, n1, n1, rgb, emissive)
                self.add_tri_smooth(p00, p11, p01, n0, n1, n0, rgb, emissive)
                if radius_top > 1e-4:
                    self.add_tri(c_top, p01, p11, rgb, emissive)
                if radius_bottom > 1e-4:
                    self.add_tri(c_bot, p10, p00, rgb, emissive)

    def add_sphere(self, center, rx, ry, rz, rings, segs, rgb, emissive=0.0):
        """Smooth-shaded ellipsoid for domes, tree foliage canopies & rounded lights."""
        cx, cy, cz = center

        def sp(lat, lon):
            cl, sl = math.cos(lat), math.sin(lat)
            co, so = math.cos(lon), math.sin(lon)
            nx, ny, nz = cl * co, sl, cl * so
            return (cx + nx * rx, cy + ny * ry, cz + nz * rz), (nx, ny, nz)

        for r in range(rings):
            lat0 = -math.pi * 0.5 + math.pi * r / rings
            lat1 = -math.pi * 0.5 + math.pi * (r + 1) / rings
            for s in range(segs):
                lon0 = 2.0 * math.pi * s / segs
                lon1 = 2.0 * math.pi * (s + 1) / segs
                p00, n00 = sp(lat0, lon0)
                p10, n10 = sp(lat0, lon1)
                p11, n11 = sp(lat1, lon1)
                p01, n01 = sp(lat1, lon0)
                if r > 0:
                    self.add_tri_smooth(p00, p01, p11, n00, n01, n11, rgb, emissive)
                if r < rings - 1:
                    self.add_tri_smooth(p00, p11, p10, n00, n11, n10, rgb, emissive)

    def add_wheel(self, cx, cy, cz, radius, width, tire_rgb=(0.09, 0.09, 0.11), rim_rgb=(0.76, 0.78, 0.82)):
        self.add_cylinder((cx, cy, cz), radius, radius, width, 16, tire_rgb, axis="x")
        self.add_cylinder((cx, cy, cz), radius * 0.58, radius * 0.58, width + 0.025, 14, rim_rgb, axis="x")
        self.add_cylinder((cx, cy, cz), radius * 0.22, radius * 0.22, width + 0.045, 10, (0.28, 0.30, 0.34), axis="x")

    def save_glb(self, filepath):
        os.makedirs(os.path.dirname(filepath), exist_ok=True)
        vcount = len(self.positions) // 3
        xs = self.positions[0::3]
        ys = self.positions[1::3]
        zs = self.positions[2::3]
        pos_min = [min(xs), min(ys), min(zs)]
        pos_max = [max(xs), max(ys), max(zs)]

        pos_bytes = struct.pack(f"<{len(self.positions)}f", *self.positions)
        nrm_bytes = struct.pack(f"<{len(self.normals)}f", *self.normals)
        col_bytes = struct.pack(f"<{len(self.colors)}f", *self.colors)

        bin_blob = pos_bytes + nrm_bytes + col_bytes
        while len(bin_blob) % 4 != 0:
            bin_blob += b"\x00"

        gltf = {
            "asset": {"version": "2.0", "generator": "KathmanduBrokenMeter-ModelGen"},
            "scene": 0,
            "scenes": [{"nodes": [0]}],
            "nodes": [{"mesh": 0}],
            "materials": [
                {
                    "name": "VertexLitMat",
                    "pbrMetallicRoughness": {
                        "baseColorFactor": [1.0, 1.0, 1.0, 1.0],
                        "metallicFactor": 0.08,
                        "roughnessFactor": 0.78,
                    },
                    "doubleSided": True,
                }
            ],
            "meshes": [
                {
                    "primitives": [
                        {
                            "attributes": {
                                "POSITION": 0,
                                "NORMAL": 1,
                                "COLOR_0": 2,
                            },
                            "material": 0,
                            "mode": 4,
                        }
                    ]
                }
            ],
            "buffers": [{"byteLength": len(bin_blob)}],
            "bufferViews": [
                {"buffer": 0, "byteOffset": 0, "byteLength": len(pos_bytes), "target": 34962},
                {"buffer": 0, "byteOffset": len(pos_bytes), "byteLength": len(nrm_bytes), "target": 34962},
                {
                    "buffer": 0,
                    "byteOffset": len(pos_bytes) + len(nrm_bytes),
                    "byteLength": len(col_bytes),
                    "target": 34962,
                },
            ],
            "accessors": [
                {
                    "bufferView": 0,
                    "componentType": 5126,
                    "count": vcount,
                    "type": "VEC3",
                    "min": pos_min,
                    "max": pos_max,
                },
                {
                    "bufferView": 1,
                    "componentType": 5126,
                    "count": vcount,
                    "type": "VEC3",
                },
                {
                    "bufferView": 2,
                    "componentType": 5126,
                    "count": vcount,
                    "type": "VEC4",
                },
            ],
        }

        json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
        while len(json_bytes) % 4 != 0:
            json_bytes += b" "

        total_len = 12 + 8 + len(json_bytes) + 8 + len(bin_blob)
        with open(filepath, "wb") as f:
            # GLB header: magic, version 2, total length
            f.write(struct.pack("<4sII", b"glTF", 2, total_len))
            # JSON chunk
            f.write(struct.pack("<I4s", len(json_bytes), b"JSON"))
            f.write(json_bytes)
            # BIN chunk
            f.write(struct.pack("<I4s", len(bin_blob), b"BIN\x00"))
            f.write(bin_blob)

        print(f"  Generated {filepath} ({vcount // 3} tris, {total_len / 1024:.1f} KB)")


# ---------------------------------------------------------------------------
# Sculpted Nepali Vehicles (Facing +Z, Wheels resting on Y = 0)
# ---------------------------------------------------------------------------

def build_maruti_taxi(path):
    """Bikram's black-and-white Kathmandu Maruti 800 Taxi — high-detail 3rd-person hero vehicle."""
    b = GlbBuilder()
    black = (0.11, 0.12, 0.14)
    charcoal = (0.17, 0.18, 0.21)
    white = (0.93, 0.91, 0.87)
    glass = (0.09, 0.13, 0.18)     # Sleek dark reflective automotive glass (specular shines!)
    chrome = (0.76, 0.78, 0.82)
    yellow = (1.0, 0.84, 0.16)
    amber = (1.0, 0.54, 0.08)
    rust = (0.42, 0.22, 0.13)

    # 4 Wheels with metallic alloy rims & fender arch cutouts
    for sx in (-0.75, 0.75):
        b.add_wheel(sx, 0.31, 1.12, 0.31, 0.23)
        b.add_wheel(sx, 0.31, -1.08, 0.31, 0.23)
        # Subtle dark fender arch trim & mudflaps behind wheels
        b.add_box((sx * 1.03, 0.56, 1.12), (0.12, 0.20, 0.72), charcoal)
        b.add_box((sx * 1.03, 0.56, -1.08), (0.12, 0.20, 0.72), charcoal)
        b.add_box((sx * 0.96, 0.22, -1.44), (0.20, 0.20, 0.04), (0.08, 0.08, 0.09))

    # Underbody chassis & rocker skirts (clear of ground)
    b.add_box((0.0, 0.34, 0.0), (1.50, 0.18, 3.44), (0.08, 0.08, 0.09))
    # Main sculpted lower hatchback body
    b.add_box((0.0, 0.62, -0.02), (1.64, 0.48, 3.56), black, taper_top_x=0.95, taper_top_z=0.97)
    # Sloped hood with subtle center crease & cowl
    b.add_box((0.0, 0.86, 1.16), (1.52, 0.16, 1.12), black, taper_top_x=0.92, taper_top_z=0.86, shift_top_z=-0.06)
    b.add_box((0.0, 0.94, 1.08), (0.86, 0.04, 0.92), charcoal, taper_top_x=0.88)

    # Side rubber rubbing strip + chrome door handles + subtle rear-fender rust scar
    for sx in (-0.82, 0.82):
        b.add_box((sx, 0.56, 0.02), (0.04, 0.07, 2.08), charcoal)
        b.add_box((sx, 0.78, 0.18), (0.05, 0.05, 0.16), chrome)
        b.add_box((sx, 0.78, -0.58), (0.05, 0.05, 0.16), chrome)
    b.add_box((0.81, 0.48, -0.82), (0.03, 0.16, 0.42), rust)

    # Recessed dark tinted greenhouse glass core
    b.add_box((0.0, 1.14, -0.22), (1.42, 0.54, 1.88), glass, taper_top_x=0.86, taper_top_z=0.76, shift_top_z=-0.08)

    # White Kathmandu Taxi Roof + Sculpted A / B / C Window Pillars framing the glass!
    b.add_box((0.0, 1.44, -0.30), (1.28, 0.09, 1.50), white, taper_top_x=0.95, taper_top_z=0.95)
    # Roof side drip rails
    for sx in (-0.64, 0.64):
        b.add_box((sx, 1.44, -0.30), (0.05, 0.05, 1.54), chrome)
        # Front A-pillar
        b.add_box((sx * 1.06, 1.14, 0.54), (0.11, 0.58, 0.16), white, taper_top_x=0.88, shift_top_z=-0.16)
        # Center B-pillar
        b.add_box((sx * 1.08, 1.14, -0.22), (0.10, 0.56, 0.13), white)
        # Rear C-pillar hatchback frame
        b.add_box((sx * 1.04, 1.14, -1.04), (0.14, 0.56, 0.28), white, taper_top_x=0.88, shift_top_z=0.14)
    # Rear hatch lower lip & upper spoiler brow
    b.add_box((0.0, 0.89, -1.26), (1.46, 0.09, 0.24), black)
    b.add_box((0.0, 1.41, -1.06), (1.28, 0.08, 0.12), white)

    # Iconic glowing Kathmandu TAXI roof light sign with black mounting base
    b.add_box((0.0, 1.50, -0.04), (0.68, 0.05, 0.28), charcoal)
    b.add_box((0.0, 1.61, -0.04), (0.62, 0.20, 0.24), yellow, emissive=0.95, taper_top_x=0.86)

    # Front grille with chrome slats, bumpers, Nepali taxi license plates & exhaust pipe!
    b.add_box((0.0, 0.66, 1.78), (1.06, 0.22, 0.06), (0.08, 0.09, 0.10))
    b.add_box((0.0, 0.70, 1.81), (0.98, 0.03, 0.03), chrome)
    b.add_box((0.0, 0.62, 1.81), (0.98, 0.03, 0.03), chrome)
    b.add_box((0.0, 0.39, 1.82), (1.66, 0.17, 0.16), charcoal)
    b.add_box((0.0, 0.41, 1.89), (1.58, 0.05, 0.04), chrome)
    b.add_box((0.0, 0.39, -1.82), (1.66, 0.17, 0.16), charcoal)
    b.add_box((0.0, 0.41, -1.89), (1.58, 0.05, 0.04), chrome)
    # Front & Rear Nepali Taxi plates (white/black)
    b.add_box((0.0, 0.45, 1.91), (0.44, 0.12, 0.03), white)
    b.add_box((0.0, 0.58, -1.81), (0.44, 0.12, 0.03), white)
    # Chrome exhaust tailpipe under right rear bumper
    b.add_cylinder((0.52, 0.25, -1.86), 0.045, 0.045, 0.28, 10, chrome, axis="z")

    # Side mirrors on stalks + front windshield wipers
    for sx in (-0.86, 0.86):
        b.add_box((sx, 0.95, 0.48), (0.16, 0.10, 0.11), charcoal)
    b.add_box((-0.26, 0.94, 0.69), (0.42, 0.02, 0.03), charcoal)
    b.add_box((0.28, 0.94, 0.69), (0.42, 0.02, 0.03), charcoal)

    # Headlights (warm white) + corner amber turn signals
    for sx in (-0.56, 0.56):
        b.add_box((sx, 0.68, 1.79), (0.28, 0.18, 0.06), (1.0, 0.96, 0.78), emissive=1.0)
        b.add_box((sx * 1.32, 0.68, 1.78), (0.11, 0.16, 0.06), amber, emissive=0.9)
    # Multi-element rear taillights (crimson brake + amber blinker + reverse white)
    for sx in (-0.58, 0.58):
        b.add_box((sx, 0.69, -1.79), (0.28, 0.12, 0.06), (0.96, 0.12, 0.12), emissive=0.95)
        b.add_box((sx, 0.59, -1.79), (0.16, 0.07, 0.06), amber, emissive=0.85)
        b.add_box((sx * 0.74, 0.59, -1.79), (0.10, 0.07, 0.06), white)

    b.save_glb(path)


def build_microbus(path):
    """Ratna Park / Baneshwor Toyota HiAce-style white & blue microbus with pillars & luggage rack."""
    b = GlbBuilder()
    white = (0.93, 0.94, 0.96)
    blue = (0.12, 0.38, 0.74)
    dark_blue = (0.08, 0.22, 0.48)
    saffron = (0.95, 0.68, 0.16)
    glass = (0.09, 0.13, 0.19)
    bumper = (0.15, 0.16, 0.19)
    chrome = (0.76, 0.78, 0.82)
    rack = (0.38, 0.40, 0.45)
    amber = (1.0, 0.56, 0.10)

    for sx in (-0.88, 0.88):
        b.add_wheel(sx, 0.34, 1.50, 0.34, 0.26)
        b.add_wheel(sx, 0.34, -1.45, 0.34, 0.26)
        # Fender arch trim & rear mudflaps
        b.add_box((sx * 1.03, 0.62, 1.50), (0.12, 0.22, 0.78), bumper)
        b.add_box((sx * 1.03, 0.62, -1.45), (0.12, 0.22, 0.78), bumper)
        b.add_box((sx * 0.96, 0.24, -1.86), (0.22, 0.22, 0.04), (0.08, 0.08, 0.09))

    # Chassis & lower van body
    b.add_box((0.0, 0.38, 0.0), (1.76, 0.18, 4.62), (0.08, 0.08, 0.09))
    b.add_box((0.0, 0.82, 0.0), (1.92, 0.84, 4.78), white, taper_top_x=0.98)
    # Signature Kathmandu Microbus blue route band + saffron pinstripe
    b.add_box((0.0, 0.86, 0.0), (1.96, 0.32, 4.80), blue)
    b.add_box((0.0, 0.66, 0.0), (1.95, 0.08, 4.80), saffron)
    # Sliding door track on left side & chrome door handles
    b.add_box((-0.97, 1.12, -0.55), (0.04, 0.05, 2.25), bumper)
    for sx in (-0.97, 0.97):
        b.add_box((sx, 0.96, 1.38), (0.05, 0.05, 0.16), chrome)
        b.add_box((sx, 0.96, 0.25), (0.05, 0.05, 0.16), chrome)

    # Dark tinted panoramic glass greenhouse core
    b.add_box((0.0, 1.54, -0.02), (1.76, 0.66, 4.44), glass, taper_top_x=0.90, taper_top_z=0.92, shift_top_z=-0.08)
    # White roof cap + drip rails
    b.add_box((0.0, 1.92, -0.10), (1.68, 0.11, 4.24), white, taper_top_x=0.96, taper_top_z=0.96)
    # Sculpted A / B / C / D window pillars framing the tinted glass!
    for sx in (-0.88, 0.88):
        b.add_box((sx, 1.54, 2.02), (0.12, 0.68, 0.18), white, shift_top_z=-0.20)
        b.add_box((sx * 1.01, 1.54, 0.95), (0.11, 0.66, 0.14), white)
        b.add_box((sx * 1.01, 1.54, -0.25), (0.11, 0.66, 0.14), white)
        b.add_box((sx * 1.01, 1.54, -1.35), (0.11, 0.66, 0.14), white)
        b.add_box((sx, 1.54, -2.18), (0.14, 0.68, 0.22), white, shift_top_z=0.06)
        # Tall van side mirrors
        b.add_box((sx * 1.16, 1.30, 1.88), (0.14, 0.26, 0.10), bumper)

    # Front glowing yellow route board ("BANESHWOR - RATNA PARK") behind upper windshield
    b.add_box((0.0, 1.72, 2.04), (1.06, 0.18, 0.08), (1.0, 0.86, 0.22), emissive=0.92)
    # Slatted chrome front grille + heavy bumpers + exhaust pipe
    b.add_box((0.0, 0.80, 2.40), (1.20, 0.28, 0.06), bumper)
    for gy in (0.72, 0.80, 0.88):
        b.add_box((0.0, gy, 2.43), (1.12, 0.03, 0.03), chrome)
    b.add_box((0.0, 0.42, 2.44), (1.94, 0.22, 0.18), bumper)
    b.add_box((0.0, 0.42, -2.44), (1.94, 0.22, 0.18), bumper)
    b.add_box((0.0, 0.46, 2.54), (0.48, 0.13, 0.03), white)
    b.add_box((0.0, 0.56, -2.42), (0.48, 0.13, 0.03), white)
    b.add_cylinder((0.58, 0.28, -2.48), 0.05, 0.05, 0.30, 10, chrome, axis="z")

    # Steel roof luggage carrier with vertical side bars + strapped cargo sacks & blue tarp
    b.add_box((0.0, 2.02, -0.35), (1.52, 0.08, 2.90), rack)
    for rx in (-0.74, 0.74):
        b.add_box((rx, 2.12, -0.35), (0.05, 0.16, 2.90), rack)
    b.add_box((-0.30, 2.20, -0.82), (0.62, 0.30, 0.92), (0.68, 0.52, 0.34))
    b.add_box((0.32, 2.18, -0.22), (0.58, 0.26, 0.80), dark_blue)
    b.add_box((0.0, 2.16, 0.65), (1.05, 0.22, 0.55), (0.76, 0.24, 0.18))

    # Multi-element headlights & vertical van taillights
    for sx in (-0.68, 0.68):
        b.add_box((sx, 0.80, 2.41), (0.30, 0.20, 0.06), (1.0, 0.95, 0.76), emissive=1.0)
        b.add_box((sx * 1.24, 0.80, 2.40), (0.12, 0.18, 0.06), amber, emissive=0.90)
        b.add_box((sx * 1.06, 0.96, -2.41), (0.22, 0.22, 0.06), (0.96, 0.14, 0.14), emissive=0.95)
        b.add_box((sx * 1.06, 0.76, -2.41), (0.22, 0.12, 0.06), amber, emissive=0.85)
        b.add_box((sx * 1.06, 0.64, -2.41), (0.22, 0.09, 0.06), white)

    b.save_glb(path)


def build_water_tanker(path):
    """Kancha Bhai's iconic Kathmandu Tata/Eicher Khane Pani Water Tanker truck."""
    b = GlbBuilder()
    saffron = (0.86, 0.38, 0.14)
    yellow = (0.94, 0.74, 0.18)
    red_trim = (0.76, 0.16, 0.14)
    steel = (0.76, 0.80, 0.85)
    dark_steel = (0.42, 0.45, 0.50)
    blue_band = (0.12, 0.48, 0.84)
    chassis = (0.15, 0.16, 0.19)
    glass = (0.09, 0.13, 0.19)
    chrome = (0.76, 0.78, 0.82)
    amber = (1.0, 0.56, 0.10)

    # Heavy truck tires (front + chunky dual-width rear axle)
    for sx in (-1.02, 1.02):
        b.add_wheel(sx, 0.42, 1.98, 0.42, 0.30)
        b.add_wheel(sx, 0.42, -1.52, 0.42, 0.44)
        # Side fuel tank / battery box + protective steel side-underrun bars
        b.add_box((sx * 0.86, 0.64, 0.35), (0.40, 0.42, 0.92), dark_steel)
        b.add_box((sx * 1.02, 0.56, -0.45), (0.08, 0.12, 1.45), yellow)

    # Steel ladder chassis & painted heavy Nepali truck front bumper
    b.add_box((0.0, 0.62, 0.0), (1.92, 0.32, 5.95), chassis)
    b.add_box((0.0, 0.52, 3.06), (2.24, 0.30, 0.24), red_trim)
    b.add_box((0.0, 0.52, 3.19), (2.06, 0.08, 0.04), yellow)
    b.add_box((0.0, 0.46, -3.02), (2.16, 0.22, 0.18), chassis)

    # Tata/Eicher-style saffron truck cab with framed split windshield, pillars & sun visor
    b.add_box((0.0, 1.18, 2.02), (2.10, 0.84, 1.84), saffron, taper_top_x=0.98)
    b.add_box((0.0, 1.78, 2.00), (1.94, 0.62, 1.62), glass, taper_top_x=0.94, taper_top_z=0.92)
    # Cab roof & overhanging decorated Nepali truck visor
    b.add_box((0.0, 2.20, 1.98), (2.02, 0.24, 1.72), saffron, taper_top_x=0.95)
    b.add_box((0.0, 2.34, 2.06), (2.08, 0.12, 1.82), red_trim)
    b.add_box((0.0, 2.26, 2.98), (1.96, 0.10, 0.28), yellow)
    # Cab A/B pillars + center windshield divider + heavy truck wing mirrors
    b.add_box((0.0, 1.80, 2.82), (0.09, 0.64, 0.10), saffron)
    for sx in (-0.98, 0.98):
        b.add_box((sx, 1.80, 2.74), (0.14, 0.66, 0.16), saffron)
        b.add_box((sx, 1.80, 1.24), (0.16, 0.66, 0.22), saffron)
        b.add_box((sx * 1.18, 1.72, 2.66), (0.12, 0.36, 0.10), chassis)
        b.add_box((sx * 1.07, 1.72, 2.66), (0.18, 0.04, 0.04), chrome)
    # Slatted truck radiator grille
    b.add_box((0.0, 1.14, 2.96), (1.44, 0.48, 0.08), chassis)
    for gy in (1.00, 1.10, 1.20, 1.30):
        b.add_box((0.0, gy, 3.01), (1.36, 0.03, 0.03), chrome)

    # Big smooth cylindrical stainless-steel water tank with rounded end domes & reinforcing bands
    b.add_cylinder((0.0, 1.78, -0.88), 0.98, 0.98, 3.76, 18, steel, axis="z")
    b.add_sphere((0.0, 1.78, 1.00), 0.98, 0.98, 0.24, 6, 16, steel)
    b.add_sphere((0.0, 1.78, -2.76), 0.98, 0.98, 0.24, 6, 16, steel)
    # Iconic blue "KHANE PANI" center stripe & crimson hazard bands
    b.add_cylinder((0.0, 1.78, -0.88), 1.005, 1.005, 0.62, 18, blue_band, axis="z")
    b.add_cylinder((0.0, 1.78, -2.02), 1.005, 1.005, 0.22, 18, red_trim, axis="z")
    b.add_cylinder((0.0, 1.78, 0.28), 1.005, 1.005, 0.22, 18, red_trim, axis="z")
    # Tank saddles mounting tank onto chassis
    for sz in (-2.05, -0.88, 0.28):
        b.add_box((0.0, 0.92, sz), (1.76, 0.44, 0.24), chassis)
    # Top fill manhole hatch, safety walkway rail, rear climbing ladder & water hose manifold
    b.add_box((0.0, 2.79, -0.88), (0.64, 0.06, 2.80), dark_steel)
    b.add_cylinder((0.0, 2.86, -0.88), 0.34, 0.34, 0.24, 12, chassis, axis="y")
    for lx in (-0.22, 0.22):
        b.add_box((lx, 1.82, -3.02), (0.05, 1.75, 0.05), chrome)
    for ly in (1.15, 1.50, 1.85, 2.20, 2.55):
        b.add_box((0.0, ly, -3.02), (0.48, 0.04, 0.04), chrome)
    # Rear brass/blue discharge pipe manifold + coiled black delivery hose on left side
    b.add_box((0.0, 1.04, -2.92), (0.86, 0.24, 0.24), blue_band)
    b.add_cylinder((0.0, 1.04, -3.08), 0.09, 0.09, 0.16, 10, chrome, axis="z")
    b.add_cylinder((-1.04, 1.24, -0.88), 0.10, 0.10, 3.20, 10, (0.12, 0.12, 0.14), axis="z")

    # Headlights, cab marker lights & taillights
    for sx in (-0.78, 0.78):
        b.add_box((sx, 0.94, 2.97), (0.30, 0.20, 0.06), (1.0, 0.94, 0.70), emissive=1.0)
        b.add_box((sx * 1.18, 0.94, 2.96), (0.10, 0.18, 0.06), amber, emissive=0.90)
        b.add_box((sx, 2.38, 2.90), (0.14, 0.08, 0.06), amber, emissive=0.90)
        b.add_box((sx, 0.66, -3.06), (0.30, 0.16, 0.06), (0.94, 0.14, 0.14), emissive=0.95)

    b.save_glb(path)


def build_pulsar_bike(path):
    """Iconic Kathmandu crimson/black Bajaj Pulsar 220F street motorcycle."""
    b = GlbBuilder()
    crimson = (0.86, 0.12, 0.16)
    matte_blk = (0.11, 0.12, 0.15)
    gunmetal = (0.28, 0.30, 0.34)
    silver = (0.74, 0.77, 0.82)
    gold_caliper = (0.86, 0.66, 0.18)
    smoked = (0.08, 0.10, 0.14)
    amber = (1.0, 0.56, 0.10)

    # Sport alloy wheels + stainless disc brake rotors
    b.add_wheel(0.0, 0.33, 0.74, 0.33, 0.14, rim_rgb=gunmetal)
    b.add_wheel(0.0, 0.33, -0.72, 0.33, 0.18, rim_rgb=gunmetal)
    b.add_cylinder((0.08, 0.33, 0.74), 0.18, 0.18, 0.02, 14, silver, axis="x")
    b.add_cylinder((-0.09, 0.33, -0.72), 0.14, 0.14, 0.02, 12, silver, axis="x")

    # Twin telescopic front forks + front mudguard
    for fx in (-0.11, 0.11):
        b.add_cylinder((fx, 0.66, 0.62), 0.032, 0.032, 0.72, 10, silver, axis="y")
    b.add_box((0.0, 0.68, 0.72), (0.18, 0.07, 0.42), crimson, taper_top_x=0.82)

    # Exposed DTS-i air-cooled engine block, cooling fins & perimeter frame
    b.add_box((0.0, 0.54, 0.05), (0.34, 0.38, 0.62), gunmetal)
    b.add_box((0.0, 0.36, 0.08), (0.38, 0.14, 0.50), matte_blk)
    b.add_box((0.0, 0.52, -0.44), (0.28, 0.12, 0.68), gunmetal)  # Rear swingarm
    # Twin rear Nitrox shock absorbers with gold canisters
    for sx in (-0.16, 0.16):
        b.add_cylinder((sx, 0.60, -0.58), 0.035, 0.035, 0.44, 8, gold_caliper, axis="y")

    # Sculpted muscular Pulsar 220F fuel tank + side tank shrouds
    b.add_box((0.0, 0.90, 0.24), (0.48, 0.30, 0.62), crimson, taper_top_x=0.72, taper_top_z=0.78)
    b.add_box((0.0, 0.78, 0.36), (0.50, 0.22, 0.38), matte_blk, taper_top_x=0.86)
    b.add_cylinder((0.0, 1.05, 0.26), 0.07, 0.07, 0.04, 10, silver, axis="y")  # Chrome fuel cap

    # Signature semi-faired Pulsar 220F nose + smoked windscreen + clip-on handlebars & mirrors
    b.add_box((0.0, 0.95, 0.68), (0.44, 0.36, 0.42), crimson, taper_top_x=0.68, taper_top_z=0.60)
    b.add_box((0.0, 1.18, 0.64), (0.32, 0.22, 0.22), smoked, taper_top_x=0.75, shift_top_z=-0.08)
    b.add_box((0.0, 1.06, 0.50), (0.82, 0.05, 0.08), matte_blk)
    for sx in (-0.36, 0.36):
        b.add_box((sx, 1.24, 0.62), (0.14, 0.08, 0.07), matte_blk)  # Fairing mirrors

    # Split rider/pillion sport seat + tapered tail cowl + rear grab rails
    b.add_box((0.0, 0.81, -0.24), (0.34, 0.14, 0.44), matte_blk)
    b.add_box((0.0, 0.89, -0.60), (0.30, 0.14, 0.38), matte_blk)
    b.add_box((0.0, 0.86, -0.78), (0.32, 0.18, 0.42), crimson, taper_top_x=0.66)
    for sx in (-0.17, 0.17):
        b.add_box((sx, 0.96, -0.76), (0.04, 0.05, 0.34), silver)

    # Upswept matte-black exhaust canister with chrome heat shield on right side
    b.add_cylinder((0.23, 0.46, -0.44), 0.068, 0.082, 0.78, 12, matte_blk, axis="z")
    b.add_box((0.29, 0.48, -0.46), (0.03, 0.09, 0.52), silver)

    # Projector dual stacked headlights, blinkers & signature twin vertical LED tail strips
    b.add_cylinder((0.0, 0.96, 0.90), 0.09, 0.09, 0.06, 12, (1.0, 0.97, 0.82), axis="z", emissive=1.0)
    b.add_cylinder((0.0, 0.82, 0.90), 0.075, 0.075, 0.06, 12, (1.0, 0.95, 0.76), axis="z", emissive=1.0)
    for sx in (-0.24, 0.24):
        b.add_box((sx, 0.92, 0.76), (0.08, 0.06, 0.06), amber, emissive=0.90)
    for sx in (-0.07, 0.07):
        b.add_box((sx, 0.88, -0.99), (0.04, 0.14, 0.05), (0.98, 0.12, 0.12), emissive=1.0)

    b.save_glb(path)


def build_police_jeep(path):
    """Nepal Police navy-blue & white Mahindra Bolero-style patrol pickup jeep."""
    b = GlbBuilder()
    navy = (0.09, 0.20, 0.46)
    white = (0.93, 0.94, 0.96)
    red_stripe = (0.86, 0.14, 0.16)
    glass = (0.09, 0.14, 0.20)
    bumper = (0.14, 0.15, 0.18)
    chrome = (0.74, 0.76, 0.80)
    amber = (1.0, 0.56, 0.10)

    for sx in (-0.86, 0.86):
        b.add_wheel(sx, 0.36, 1.38, 0.36, 0.26)
        b.add_wheel(sx, 0.36, -1.32, 0.36, 0.26)
        b.add_box((sx * 1.03, 0.64, 1.38), (0.12, 0.22, 0.80), bumper)
        b.add_box((sx * 1.03, 0.64, -1.32), (0.12, 0.22, 0.80), bumper)

    # Underbody + Lower patrol body
    b.add_box((0.0, 0.42, 0.0), (1.70, 0.20, 4.18), bumper)
    b.add_box((0.0, 0.76, 0.0), (1.84, 0.58, 4.35), navy, taper_top_x=0.97)
    # White Nepal Police doors & red enforcement stripe
    b.add_box((0.0, 0.80, 0.48), (1.88, 0.44, 1.68), white)
    b.add_box((0.0, 0.78, -0.95), (1.87, 0.14, 1.95), red_stripe)
    # Sloped Bolero hood + slatted grille
    b.add_box((0.0, 1.06, 1.48), (1.72, 0.18, 1.32), navy, taper_top_x=0.94, taper_top_z=0.90)
    b.add_box((0.0, 0.84, 2.18), (1.16, 0.26, 0.06), bumper)
    for gy in (0.78, 0.86, 0.92):
        b.add_box((0.0, gy, 2.21), (1.08, 0.03, 0.03), chrome)

    # Framed Cabin Glass + White Roof + A/B Pillars
    b.add_box((0.0, 1.38, 0.20), (1.64, 0.56, 1.56), glass, taper_top_x=0.90, taper_top_z=0.86)
    b.add_box((0.0, 1.69, 0.18), (1.60, 0.09, 1.52), white)
    for sx in (-0.82, 0.82):
        b.add_box((sx, 1.38, 0.88), (0.11, 0.62, 0.14), white, shift_top_z=-0.12)
        b.add_box((sx, 1.38, -0.48), (0.12, 0.62, 0.16), white)
        b.add_box((sx * 1.12, 1.14, 0.84), (0.16, 0.12, 0.10), bumper)  # Side mirrors

    # Rear patrol troop canopy with side benches & dark rear window
    b.add_box((0.0, 1.36, -1.28), (1.72, 0.58, 1.52), navy, taper_top_x=0.93)
    b.add_box((0.0, 1.66, -1.28), (1.60, 0.07, 1.48), white)
    b.add_box((0.0, 1.38, -2.05), (1.05, 0.34, 0.05), glass)

    # Heavy steel bullbar + rear step bumper + rear mounted spare wheel!
    b.add_box((0.0, 0.62, 2.26), (1.70, 0.24, 0.14), bumper)
    b.add_box((0.0, 0.92, 2.28), (1.10, 0.06, 0.08), chrome)
    b.add_box((-0.52, 0.78, 2.28), (0.07, 0.34, 0.08), chrome)
    b.add_box((0.52, 0.78, 2.28), (0.07, 0.34, 0.08), chrome)
    b.add_box((0.0, 0.44, -2.22), (1.84, 0.18, 0.16), bumper)
    b.add_cylinder((0.0, 0.82, -2.26), 0.32, 0.32, 0.20, 14, (0.09, 0.09, 0.11), axis="z")
    b.add_cylinder((0.0, 0.82, -2.30), 0.17, 0.17, 0.16, 12, chrome, axis="z")

    # Headlights & multi-element taillights
    for sx in (-0.64, 0.64):
        b.add_box((sx, 0.84, 2.19), (0.28, 0.18, 0.06), (1.0, 0.96, 0.78), emissive=1.0)
        b.add_box((sx * 1.24, 0.84, 2.18), (0.10, 0.16, 0.06), amber, emissive=0.9)
        b.add_box((sx * 1.12, 0.82, -2.19), (0.20, 0.16, 0.06), (0.96, 0.14, 0.14), emissive=0.95)
        b.add_box((sx * 1.12, 0.68, -2.19), (0.20, 0.10, 0.06), amber, emissive=0.85)

    b.save_glb(path)


def build_thug_suv(path):
    """Pratap Jung's obsidian-black Mahindra Scorpio VIP SUV with 7-slot chrome grille & pillars."""
    b = GlbBuilder()
    obsidian = (0.09, 0.10, 0.12)
    charcoal = (0.16, 0.17, 0.20)
    tint = (0.07, 0.10, 0.14)
    chrome = (0.78, 0.80, 0.85)
    amber = (1.0, 0.56, 0.10)

    for sx in (-0.92, 0.92):
        b.add_wheel(sx, 0.38, 1.46, 0.38, 0.28, rim_rgb=chrome)
        b.add_wheel(sx, 0.38, -1.40, 0.38, 0.28, rim_rgb=chrome)
        # Wide fender flares + side running footboards + chrome door handles
        b.add_box((sx * 1.04, 0.68, 1.46), (0.14, 0.24, 0.86), charcoal)
        b.add_box((sx * 1.04, 0.68, -1.40), (0.14, 0.24, 0.86), charcoal)
        b.add_box((sx * 1.03, 0.34, 0.02), (0.18, 0.08, 2.02), chrome)
        b.add_box((sx * 1.07, 0.96, 0.36), (0.05, 0.06, 0.18), chrome)
        b.add_box((sx * 1.07, 0.96, -0.52), (0.05, 0.06, 0.18), chrome)

    # Underbody + muscular Scorpio SUV body
    b.add_box((0.0, 0.42, 0.0), (1.82, 0.20, 4.38), (0.07, 0.07, 0.08))
    b.add_box((0.0, 0.82, 0.0), (1.96, 0.66, 4.56), obsidian, taper_top_x=0.97)
    # Sculpted hood + iconic Scorpio hood scoop
    b.add_box((0.0, 1.18, 1.42), (1.82, 0.16, 1.46), obsidian, taper_top_x=0.92, taper_top_z=0.92)
    b.add_box((0.0, 1.28, 1.44), (0.58, 0.09, 0.56), charcoal, taper_top_x=0.82)

    # Dark VIP tinted greenhouse + sculpted A / B / C / D pillars + flat SUV roof!
    b.add_box((0.0, 1.48, -0.34), (1.76, 0.62, 2.86), tint, taper_top_x=0.88, taper_top_z=0.88, shift_top_z=-0.08)
    b.add_box((0.0, 1.82, -0.40), (1.66, 0.10, 2.66), obsidian)
    for sx in (-0.88, 0.88):
        b.add_box((sx, 1.48, 0.94), (0.12, 0.66, 0.16), obsidian, shift_top_z=-0.16)
        b.add_box((sx * 1.01, 1.48, 0.05), (0.11, 0.64, 0.14), obsidian)
        b.add_box((sx * 1.01, 1.48, -0.88), (0.11, 0.64, 0.14), obsidian)
        b.add_box((sx, 1.48, -1.78), (0.14, 0.66, 0.22), obsidian)
        b.add_box((sx * 1.14, 1.22, 0.96), (0.16, 0.12, 0.11), chrome)  # Chrome VIP side mirrors
    # Chrome roof rails
    for sx in (-0.70, 0.70):
        b.add_box((sx, 1.90, -0.40), (0.07, 0.09, 2.38), chrome)

    # Iconic 7-slot Mahindra Scorpio vertical chrome grille + chrome bullbar + fog lamps
    b.add_box((0.0, 0.90, 2.29), (1.20, 0.30, 0.06), charcoal)
    for gx in (-0.45, -0.30, -0.15, 0.0, 0.15, 0.30, 0.45):
        b.add_box((gx, 0.90, 2.33), (0.05, 0.26, 0.04), chrome)
    b.add_box((0.0, 0.56, 2.36), (1.78, 0.22, 0.16), charcoal)
    b.add_box((0.0, 0.88, 2.40), (1.16, 0.06, 0.06), chrome)
    for bx in (-0.54, 0.54):
        b.add_box((bx, 0.72, 2.40), (0.07, 0.34, 0.06), chrome)

    # Tailgate mounted spare tire with chrome cover + dual exhaust tips
    b.add_cylinder((0.0, 0.98, -2.36), 0.38, 0.38, 0.24, 16, obsidian, axis="z")
    b.add_cylinder((0.0, 0.98, -2.41), 0.24, 0.24, 0.16, 14, chrome, axis="z")
    b.add_box((0.0, 0.46, -2.32), (1.92, 0.20, 0.16), charcoal)
    for ex in (-0.56, 0.56):
        b.add_cylinder((ex, 0.32, -2.40), 0.05, 0.05, 0.24, 10, chrome, axis="z")

    # Crisp white LED DRL headlights + fog lights + signature tall vertical Scorpio pillar taillights!
    for sx in (-0.70, 0.70):
        b.add_box((sx, 0.92, 2.30), (0.34, 0.18, 0.06), (0.94, 0.98, 1.0), emissive=1.0)
        b.add_box((sx * 0.96, 0.58, 2.38), (0.18, 0.10, 0.05), (1.0, 0.96, 0.80), emissive=0.95)
        b.add_box((sx * 1.12, 1.18, -2.28), (0.20, 0.76, 0.07), (0.96, 0.12, 0.12), emissive=0.98)
        b.add_box((sx * 1.12, 0.72, -2.28), (0.20, 0.12, 0.07), amber, emissive=0.88)

    b.save_glb(path)


# ---------------------------------------------------------------------------
# Iconic Kathmandu 3D Landmarks
# ---------------------------------------------------------------------------

def build_asan_temple(path):
    """3-tiered Newari Pagoda Temple (Annapurna Ajima / Asan Chowk style)."""
    b = GlbBuilder()
    brick = (0.64, 0.25, 0.18)
    dark_wood = (0.24, 0.14, 0.09)
    roof_tile = (0.36, 0.17, 0.13)
    gold = (0.96, 0.78, 0.22)
    stone = (0.58, 0.54, 0.49)

    # Stepped Newari stone plinth
    b.add_box((0.0, 0.45, 0.0), (11.0, 0.90, 11.0), stone)
    b.add_box((0.0, 1.25, 0.0), (9.2, 0.70, 9.2), brick)

    # Tier 1 core + colonnade pillars + flared pagoda roof
    b.add_box((0.0, 3.10, 0.0), (6.4, 3.0, 6.4), brick)
    for sx in (-3.8, -1.8, 1.8, 3.8):
        for sz in (-3.8, 3.8):
            b.add_box((sx, 2.95, sz), (0.34, 2.7, 0.34), dark_wood)
    b.add_box((0.0, 5.20, 0.0), (9.6, 1.45, 9.6), roof_tile, taper_top_x=0.62, taper_top_z=0.62)

    # Tier 2 core + roof
    b.add_box((0.0, 6.95, 0.0), (4.8, 2.2, 4.8), brick)
    b.add_box((0.0, 8.65, 0.0), (7.4, 1.25, 7.4), roof_tile, taper_top_x=0.58, taper_top_z=0.58)

    # Tier 3 sanctum + golden top roof + Gajur pinnacle
    b.add_box((0.0, 10.05, 0.0), (3.2, 1.65, 3.2), dark_wood)
    b.add_box((0.0, 11.45, 0.0), (5.0, 1.25, 5.0), gold, taper_top_x=0.22, taper_top_z=0.22)
    b.add_cylinder((0.0, 12.95, 0.0), 0.36, 0.06, 1.85, 10, gold, axis="y", emissive=0.9)

    b.save_glb(path)


def build_ghantaghar(path):
    """Kathmandu's iconic Ghantaghar Clock Tower near Ratna Park / Ranipokhari."""
    b = GlbBuilder()
    cream = (0.91, 0.87, 0.78)
    trim = (0.72, 0.66, 0.56)
    roof = (0.28, 0.36, 0.44)
    clock_face = (0.98, 0.97, 0.92)
    hand = (0.14, 0.14, 0.16)
    gold = (0.95, 0.78, 0.24)

    # Base hall & tall square clock tower shaft
    b.add_box((0.0, 2.4, 0.0), (9.2, 4.8, 9.2), cream)
    b.add_box((0.0, 5.0, 0.0), (9.8, 0.5, 9.8), trim)
    b.add_box((0.0, 13.5, 0.0), (5.8, 17.0, 5.8), cream, taper_top_x=0.90, taper_top_z=0.90)
    b.add_box((0.0, 22.3, 0.0), (6.2, 0.65, 6.2), trim)

    # Clock chamber + 4 bright clock faces
    b.add_box((0.0, 25.0, 0.0), (5.2, 4.8, 5.2), cream)
    for dx, dz, sx, sz in ((0, 2.66, 2.3, 0.12), (0, -2.66, 2.3, 0.12), (2.66, 0, 0.12, 2.3), (-2.66, 0, 0.12, 2.3)):
        b.add_box((dx, 25.2, dz), (sx, 2.3, sz), clock_face, emissive=0.95)
        b.add_box((dx * 1.02, 25.4, dz * 1.02), (sx * 0.18 if sx > 1 else 0.14, 0.9, sz * 0.18 if sz > 1 else 0.14), hand)

    # Stepped spire & pinnacle
    b.add_box((0.0, 29.2, 0.0), (5.8, 3.8, 5.8), roof, taper_top_x=0.14, taper_top_z=0.14)
    b.add_cylinder((0.0, 32.2, 0.0), 0.25, 0.04, 2.4, 8, gold, axis="y", emissive=0.9)

    b.save_glb(path)


def build_dharahara(path):
    """Dharahara (Bhimsen Tower) white fluted tower near Sundhara / New Road."""
    b = GlbBuilder()
    white = (0.94, 0.93, 0.89)
    terracotta = (0.76, 0.42, 0.28)
    gold = (0.97, 0.80, 0.22)

    # Octagonal/circular plinth + tall tapered white shaft
    b.add_cylinder((0.0, 1.5, 0.0), 5.6, 5.2, 3.0, 14, terracotta)
    b.add_cylinder((0.0, 17.5, 0.0), 4.0, 2.7, 29.0, 16, white)
    # Viewing balcony rings
    b.add_cylinder((0.0, 22.0, 0.0), 3.9, 3.9, 0.8, 16, terracotta)
    b.add_cylinder((0.0, 31.5, 0.0), 3.6, 3.6, 0.9, 16, terracotta)
    # Dome pavilion & tall golden gajur
    b.add_cylinder((0.0, 34.0, 0.0), 2.3, 2.0, 3.6, 12, white)
    b.add_cylinder((0.0, 37.0, 0.0), 2.4, 0.3, 2.8, 12, gold, emissive=0.85)
    b.add_cylinder((0.0, 39.8, 0.0), 0.28, 0.04, 3.2, 8, gold, emissive=0.95)

    b.save_glb(path)


def build_thamel_arch(path):
    """Colorful Thamel Welcome Gate arch spanning the street."""
    b = GlbBuilder()
    crimson = (0.76, 0.16, 0.18)
    gold = (0.96, 0.78, 0.22)
    neon_cyan = (0.18, 0.88, 0.95)
    dark = (0.18, 0.16, 0.20)

    # Two roadside pillars (leaves 9.2m clear gap for traffic!)
    b.add_box((-5.4, 3.6, 0.0), (1.1, 7.2, 1.1), crimson)
    b.add_box((5.4, 3.6, 0.0), (1.1, 7.2, 1.1), crimson)
    b.add_box((-5.4, 0.5, 0.0), (1.5, 1.0, 1.5), dark)
    b.add_box((5.4, 0.5, 0.0), (1.5, 1.0, 1.5), dark)

    # Overhead pagoda-inspired arch beam + glowing Thamel neon strip
    b.add_box((0.0, 7.1, 0.0), (12.4, 1.35, 1.2), crimson)
    b.add_box((0.0, 7.1, 0.65), (8.4, 0.72, 0.12), neon_cyan, emissive=1.0)
    b.add_box((0.0, 7.1, -0.65), (8.4, 0.72, 0.12), neon_cyan, emissive=1.0)
    b.add_box((0.0, 8.2, 0.0), (13.4, 0.95, 2.1), gold, taper_top_x=0.82, taper_top_z=0.55)

    b.save_glb(path)


def build_sajan_garage(path):
    """Sajan's messy Teku bike-and-car garage awning, sign, tires & oil drums."""
    b = GlbBuilder()
    tin = (0.36, 0.44, 0.52)
    rust = (0.58, 0.30, 0.18)
    neon_green = (0.20, 0.94, 0.54)
    steel = (0.24, 0.26, 0.30)
    drum_blue = (0.14, 0.46, 0.78)
    drum_red = (0.78, 0.20, 0.18)

    # Corrugated tin workshop awning (open front bay)
    for px in (-4.4, 4.4):
        for pz in (-3.2, 3.2):
            b.add_box((px, 2.2, pz), (0.32, 4.4, 0.32), steel)
    b.add_box((0.0, 4.55, 0.0), (9.8, 0.32, 7.2), tin, taper_top_z=0.96)
    b.add_box((0.0, 4.60, -1.6), (3.2, 0.35, 2.2), rust)

    # Glowing green "SAJAN GARAGE" roof signboard
    b.add_box((0.0, 5.45, 3.2), (6.8, 1.15, 0.28), steel)
    b.add_box((0.0, 5.45, 3.38), (6.3, 0.82, 0.08), neon_green, emissive=1.0)

    # Oil drums & stacked spare tires at garage corner
    b.add_cylinder((-3.6, 0.55, -2.2), 0.36, 0.36, 1.1, 10, drum_blue)
    b.add_cylinder((-2.7, 0.55, -2.3), 0.36, 0.36, 1.1, 10, drum_red)
    for ty in (0.18, 0.50, 0.82):
        b.add_cylinder((3.6, ty, -2.1), 0.42, 0.42, 0.28, 10, (0.12, 0.12, 0.14))

    b.save_glb(path)


def build_sansad_bhawan(path):
    """Sansad Bhawan (Federal Parliament / BICC) at New Baneshwor Chowk."""
    b = GlbBuilder()
    cream = (0.93, 0.90, 0.84)
    stone = (0.76, 0.72, 0.66)
    terracotta = (0.68, 0.24, 0.17)
    dark_roof = (0.42, 0.16, 0.12)
    glass = (0.14, 0.24, 0.36)
    warm_lit = (1.0, 0.86, 0.56)
    gold = (0.96, 0.78, 0.22)
    crimson = (0.86, 0.14, 0.20)
    navy_border = (0.10, 0.22, 0.54)

    # Grand raised plaza & front ceremonial stairs facing Baneshwor Chowk (+Z)
    b.add_box((0.0, 0.7, 0.0), (54.0, 1.4, 38.0), stone)
    b.add_box((0.0, 0.45, 21.0), (22.0, 0.9, 5.0), cream)
    b.add_box((0.0, 0.25, 24.5), (24.0, 0.5, 3.0), stone)
    # Glowing ceremonial plaza bollards lining front stairs
    for bx in (-12.5, -7.5, 7.5, 12.5):
        b.add_cylinder((bx, 1.65, 20.0), 0.24, 0.20, 1.1, 8, stone)
        b.add_sphere((bx, 2.32, 20.0), 0.26, 0.26, 0.26, 6, 8, warm_lit, emissive=0.95)

    # Main broad assembly hall & twin flanking wings
    b.add_box((0.0, 6.2, -2.0), (44.0, 10.0, 26.0), cream)
    b.add_box((-21.0, 5.2, 4.0), (11.0, 8.0, 18.0), cream)
    b.add_box((21.0, 5.2, 4.0), (11.0, 8.0, 18.0), cream)
    # Horizontal architectural cornice trims
    b.add_box((0.0, 11.2, -2.0), (45.6, 0.65, 27.4), stone)
    b.add_box((-21.0, 9.4, 4.0), (12.2, 0.55, 19.2), terracotta)
    b.add_box((21.0, 9.4, 4.0), (12.2, 0.55, 19.2), terracotta)

    # Recessed glass window ribbons, warm chamber glow & vertical concrete fins (signature BICC look!)
    b.add_box((0.0, 6.4, 11.1), (36.0, 5.8, 0.4), glass)
    for wx in range(-14, 15, 4):
        b.add_box((float(wx), 6.4, 11.22), (2.4, 4.4, 0.2), warm_lit, emissive=0.80)
    for cx in range(-16, 17, 4):
        b.add_box((float(cx), 6.4, 11.45), (0.68, 8.9, 0.95), cream)
    # Flanking wing lit windows
    for wx in (-21.0, 21.0):
        b.add_box((wx, 5.6, 13.1), (7.2, 3.6, 0.25), warm_lit, emissive=0.78)

    # Iconic flared Nepali pagoda-inspired tiered convention roof over Parliament chamber
    b.add_box((0.0, 12.6, -2.0), (48.0, 3.0, 30.0), terracotta, taper_top_x=0.72, taper_top_z=0.72)
    b.add_box((0.0, 15.2, -2.0), (30.0, 2.6, 18.0), cream)
    b.add_box((0.0, 15.2, 7.1), (22.0, 1.4, 0.25), warm_lit, emissive=0.82)
    b.add_box((0.0, 17.8, -2.0), (34.0, 3.0, 22.0), dark_roof, taper_top_x=0.45, taper_top_z=0.45)
    b.add_cylinder((0.0, 20.6, -2.0), 0.78, 0.10, 3.4, 12, gold, emissive=0.95)

    # Front grand portico & Nepal double-pennant flagpoles
    b.add_box((0.0, 6.6, 14.5), (14.4, 1.25, 6.8), terracotta)
    b.add_box((0.0, 7.3, 14.5), (12.8, 0.35, 5.8), gold)
    for fx in (-5.5, -2.0, 2.0, 5.5):
        b.add_cylinder((fx, 3.8, 16.5), 0.42, 0.36, 5.4, 10, cream)
    for px in (-14.0, 14.0):
        b.add_cylinder((px, 6.5, 22.0), 0.14, 0.10, 12.0, 8, (0.82, 0.84, 0.88))
        # Iconic Nepal crimson double-triangle pennant with blue edge
        b.add_box((px + 0.9, 11.6, 22.0), (1.8, 0.95, 0.10), navy_border)
        b.add_box((px + 0.85, 11.6, 22.0), (1.5, 0.72, 0.14), crimson, emissive=0.72)
        b.add_box((px + 1.05, 10.6, 22.0), (2.1, 1.0, 0.10), navy_border)
        b.add_box((px + 1.0, 10.6, 22.0), (1.8, 0.78, 0.14), crimson, emissive=0.72)

    b.save_glb(path)


def build_civil_hospital(path):
    """Civil Service Hospital at Minbhawan / New Baneshwor."""
    b = GlbBuilder()
    white = (0.94, 0.95, 0.97)
    sky_blue = (0.18, 0.54, 0.84)
    glass = (0.16, 0.34, 0.50)
    clinic_lit = (0.80, 0.94, 1.0)
    red_cross = (0.94, 0.12, 0.14)
    dark = (0.22, 0.26, 0.32)

    # Main 6-storey clinical tower + East/West ward wings
    b.add_box((0.0, 9.5, -2.0), (32.0, 19.0, 16.0), white)
    b.add_box((-18.0, 6.8, 2.0), (12.0, 13.6, 14.0), white)
    b.add_box((18.0, 6.8, 2.0), (12.0, 13.6, 14.0), white)

    # Blue hospital accent bands & clean horizontal lit clinical glass window floors
    for fy in (4.5, 8.0, 11.5, 15.0):
        b.add_box((0.0, fy, 6.1), (30.4, 1.65, 0.3), glass)
        b.add_box((0.0, fy, 6.22), (24.0, 1.05, 0.15), clinic_lit, emissive=0.80)
        b.add_box((0.0, fy - 1.2, 6.08), (32.2, 0.45, 0.25), sky_blue)
        if fy < 13.0:
            for wx in (-18.0, 18.0):
                b.add_box((wx, fy, 9.1), (9.6, 1.5, 0.25), clinic_lit, emissive=0.76)
                b.add_box((wx, fy - 1.1, 9.08), (12.2, 0.4, 0.22), sky_blue)

    # Vertical white sun-louver pilasters for modern clinical depth
    for lx in (-12.0, -4.0, 4.0, 12.0):
        b.add_box((lx, 9.6, 6.26), (0.65, 16.5, 0.45), white)

    # Emergency ambulance drop-off canopy out front with glowing EMERGENCY crimson header
    b.add_box((0.0, 4.2, 10.5), (14.5, 0.78, 8.5), sky_blue)
    b.add_box((0.0, 4.8, 14.6), (8.6, 0.65, 0.24), red_cross, emissive=0.95)
    for px in (-6.4, 6.4):
        b.add_cylinder((px, 2.1, 13.8), 0.38, 0.38, 4.2, 10, white)

    # Unmistakable bright glowing RED CROSS (+) on front facade & rooftop helipad!
    b.add_box((0.0, 17.6, 6.28), (3.8, 1.15, 0.35), red_cross, emissive=1.0)
    b.add_box((0.0, 17.6, 6.28), (1.15, 3.8, 0.35), red_cross, emissive=1.0)
    b.add_box((0.0, 20.2, -2.0), (16.0, 2.4, 9.0), dark)
    b.add_cylinder((0.0, 21.48, -2.0), 4.2, 4.2, 0.16, 18, white)
    b.add_box((0.0, 21.62, -2.0), (5.5, 0.25, 1.8), red_cross, emissive=1.0)
    b.add_box((0.0, 21.62, -2.0), (1.8, 0.25, 5.5), red_cross, emissive=1.0)

    b.save_glb(path)


def build_singha_durbar(path):
    """Singha Durbar — Monumental Multi-Courtyard White Neoclassical Rana Palace & Main West Gate."""
    b = GlbBuilder()
    white = (0.95, 0.94, 0.91)
    ivory = (0.87, 0.85, 0.80)
    cream = (0.91, 0.89, 0.84)
    sage_roof = (0.34, 0.48, 0.42)
    window = (0.14, 0.20, 0.28)
    warm_glow = (1.0, 0.84, 0.50)
    gold = (0.96, 0.78, 0.22)
    lawn = (0.24, 0.48, 0.22)
    water = (0.18, 0.56, 0.66)

    # Grand palace ceremonial courtyard plinth, royal driveway & front reflecting fountain
    b.add_box((0.0, 0.22, -32.0), (118.0, 0.44, 126.0), lawn)
    b.add_box((0.0, 0.34, 12.0), (18.0, 0.26, 40.0), ivory)
    b.add_box((0.0, 0.34, -48.0), (84.0, 0.26, 54.0), cream)  # Inner Chok stone courtyard paving
    b.add_box((0.0, 0.36, -48.0), (56.0, 0.28, 34.0), lawn)   # Inner Chok formal quadrangle lawn
    # Front circular royal reflecting fountain between West Gate & Corinthian portico
    b.add_cylinder((0.0, 0.52, 13.5), 6.2, 6.4, 0.55, 20, ivory)
    b.add_cylinder((0.0, 0.62, 13.5), 5.3, 5.3, 0.36, 20, water)
    b.add_cylinder((0.0, 1.35, 13.5), 1.1, 0.55, 1.5, 12, white)
    b.add_sphere((0.0, 2.25, 13.5), 0.45, 0.45, 0.45, 6, 8, gold)

    # 1. Monumental 108m-wide White Neoclassical Main Palace Front Facade (Belaiti Baithak)
    b.add_box((0.0, 8.0, -14.0), (108.0, 15.6, 20.0), white)
    b.add_box((0.0, 15.9, -14.0), (110.0, 0.85, 21.8), ivory)  # Classical entablature & cornice
    b.add_box((0.0, 17.5, -14.0), (110.5, 3.6, 22.0), sage_roof, taper_top_x=0.90, taper_top_z=0.62)

    # 2. Symmetrical Projecting Front U-Wings framing the front ceremonial lawn
    for sx in (-46.0, 46.0):
        b.add_box((sx, 7.0, 6.0), (16.0, 13.6, 30.0), white)
        b.add_box((sx, 14.0, 6.0), (17.2, 0.70, 31.4), ivory)
        b.add_box((sx, 15.4, 6.0), (17.5, 2.8, 31.8), sage_roof, taper_top_x=0.66, taper_top_z=0.90)
        # Corner classical pavilions on front wing tips
        b.add_box((sx, 17.2, 18.0), (13.0, 2.4, 10.0), sage_roof, taper_top_x=0.35, taper_top_z=0.35)
        b.add_cylinder((sx, 19.2, 18.0), 0.32, 0.08, 1.9, 8, gold, emissive=0.75)

    # 3. Grand Inner Courtyard Quadrangle Wings (extending deep eastward into the 39ha estate to z = -88!)
    for sx in (-46.0, 46.0):
        b.add_box((sx, 6.8, -48.0), (16.0, 13.2, 56.0), white)
        b.add_box((sx, 13.6, -48.0), (17.2, 0.68, 57.4), ivory)
        b.add_box((sx, 15.0, -48.0), (17.5, 2.8, 58.0), sage_roof, taper_top_x=0.65, taper_top_z=0.92)
    # Rear State Secretariat Hall closing the grand inner quadrangle (z = -82)
    b.add_box((0.0, 7.2, -82.0), (108.0, 14.0, 18.0), white)
    b.add_box((0.0, 14.4, -82.0), (109.6, 0.72, 19.6), ivory)
    b.add_box((0.0, 15.9, -82.0), (110.0, 3.1, 20.0), sage_roof, taper_top_x=0.90, taper_top_z=0.62)
    # Rear central pediment & cupola dome facing East Avenue toward Anamnagar East Gate!
    b.add_box((0.0, 14.6, -92.5), (22.0, 2.6, 5.5), ivory, taper_top_x=0.18, taper_top_z=0.65)
    b.add_cylinder((0.0, 18.8, -82.0), 5.0, 4.4, 3.2, 14, white)
    b.add_cylinder((0.0, 21.8, -82.0), 4.4, 0.8, 2.8, 14, sage_roof)
    b.add_cylinder((0.0, 24.4, -82.0), 0.36, 0.08, 2.4, 8, gold, emissive=0.85)

    # Classical warm-lit arched window rows along the monumental 108m facade & wings!
    for wx in range(-48, 49, 6):
        wcol = warm_glow if (abs(wx) % 12 == 0) else window
        em = 0.80 if (abs(wx) % 12 == 0) else 0.0
        b.add_box((float(wx), 5.2, -3.88), (2.2, 3.3, 0.25), wcol, emissive=em)
        b.add_box((float(wx), 10.8, -3.88), (2.2, 3.3, 0.25), warm_glow, emissive=0.78)
        b.add_box((float(wx), 12.7, -3.80), (2.8, 0.35, 0.35), ivory)
        # Rear facade windows facing East Secretariat Avenue
        b.add_box((float(wx), 5.2, -91.12), (2.2, 3.0, 0.25), wcol, emissive=em * 0.8)
        b.add_box((float(wx), 10.4, -91.12), (2.2, 3.0, 0.25), window)
    for wz in (-4, 4, 12, 18):
        for sx in (-37.9, 37.9):
            b.add_box((sx, 5.4, float(wz)), (0.25, 2.9, 2.2), warm_glow, emissive=0.76)
            b.add_box((sx, 10.0, float(wz)), (0.25, 2.9, 2.2), window)
    for wz in range(-70, -24, 10):
        for sx in (-54.12, 54.12):
            b.add_box((sx, 5.2, float(wz)), (0.25, 2.9, 2.2), warm_glow, emissive=0.65)
            b.add_box((sx, 9.8, float(wz)), (0.25, 2.9, 2.2), window)

    # Iconic projecting central Corinthian colonnade portico + grand pediment + towering central cupola dome
    b.add_box((0.0, 15.2, -0.5), (26.0, 1.9, 9.5), white)
    b.add_box((0.0, 17.6, -0.5), (23.5, 3.1, 8.2), ivory, taper_top_x=0.12, taper_top_z=0.65)
    for cx in (-10.5, -7.0, -3.5, 0.0, 3.5, 7.0, 10.5):
        b.add_cylinder((cx, 7.6, 3.0), 0.60, 0.48, 14.4, 10, white)
        b.add_box((cx, 0.78, 3.0), (1.38, 0.72, 1.38), ivory)
        b.add_box((cx, 14.5, 3.0), (1.38, 0.62, 1.38), ivory)

    b.add_cylinder((0.0, 21.4, -13.0), 7.2, 6.4, 4.8, 16, white)
    b.add_cylinder((0.0, 25.8, -13.0), 6.4, 1.0, 4.4, 16, sage_roof)
    b.add_cylinder((0.0, 29.6, -13.0), 0.50, 0.08, 3.6, 10, gold, emissive=0.95)

    # Iconic white Singha Durbar Main West Gate Archway at front (+Z = 31.0, exact Singha Durbar Chowk alignment!)
    b.add_box((-9.0, 4.4, 31.0), (4.6, 8.8, 3.4), white)
    b.add_box((9.0, 4.4, 31.0), (4.6, 8.8, 3.4), white)
    b.add_box((0.0, 9.2, 31.0), (24.5, 2.5, 3.8), white)
    b.add_box((0.0, 11.1, 31.0), (12.8, 1.7, 3.4), ivory, taper_top_x=0.45)
    b.add_box((0.0, 9.6, 32.95), (4.6, 1.45, 0.26), gold, emissive=0.45)
    for gx in (-9.0, 9.0):
        b.add_sphere((gx, 9.6, 32.9), 0.58, 0.58, 0.58, 6, 8, warm_glow, emissive=0.95)

    # Short front wing wall stubs joining seamlessly to the full 38.6-hectare Singha Durbar compound perimeter wall!
    iron = (0.14, 0.16, 0.19)
    crimson = (0.78, 0.10, 0.16)
    army_green = (0.18, 0.30, 0.20)
    warn_red = (0.86, 0.16, 0.14)
    warn_yellow = (0.94, 0.76, 0.16)

    def add_gate_wing(x0, x1, z_pos):
        length = abs(x1 - x0)
        cx = 0.5 * (x0 + x1)
        b.add_box((cx, 1.25, z_pos), (length, 2.5, 0.85), white)
        b.add_box((cx, 2.58, z_pos), (length + 0.2, 0.24, 1.05), ivory)
        b.add_box((cx, 3.72, z_pos), (length, 0.12, 0.12), iron)
        b.add_box((cx, 2.92, z_pos), (length, 0.10, 0.10), iron)
        n_pickets = max(4, int(length / 1.5))
        for k in range(n_pickets + 1):
            px = x0 + (x1 - x0) * (k / float(n_pickets))
            b.add_box((px, 3.30, z_pos), (0.09, 1.25, 0.09), iron)
        for px in (x0, x1):
            b.add_box((px, 2.05, z_pos), (1.15, 4.1, 1.15), white)
            b.add_box((px, 4.20, z_pos), (1.32, 0.26, 1.32), ivory)
            b.add_sphere((px, 4.58, z_pos), 0.30, 0.30, 0.30, 5, 8, gold)

    add_gate_wing(-19.5, -11.2, 31.2)
    add_gate_wing( 11.2,  19.5, 31.2)

    # Twin Nepal Army / Police Security Sentry Booths right outside the Singha Durbar Main Gate!
    for sx in (-13.6, 13.6):
        b.add_box((sx, 0.18, 34.4), (3.0, 0.36, 3.0), ivory)
        b.add_box((sx, 1.50, 34.4), (2.3, 2.6, 2.3), white)
        b.add_box((sx, 1.05, 34.4), (2.38, 0.34, 2.38), army_green)
        b.add_box((sx, 1.90, 35.58), (1.55, 0.95, 0.14), window)
        b.add_box((sx, 3.10, 34.4), (2.95, 0.72, 2.95), sage_roof, taper_top_x=0.22, taper_top_z=0.22)
        b.add_sphere((sx, 3.55, 34.4), 0.18, 0.18, 0.18, 5, 6, gold)

    # Red-and-white Security Drop-Arm Barriers & Anti-Ram Concrete Bollards across the Main Gate!
    for bx in (-5.6, -2.8, 0.0, 2.8, 5.6):
        b.add_cylinder((bx, 0.45, 35.2), 0.24, 0.22, 0.90, 8, iron)
        b.add_cylinder((bx, 0.72, 35.2), 0.25, 0.25, 0.18, 8, warn_yellow)
    for side in (-1.0, 1.0):
        b.add_box((side * 6.8, 0.65, 33.4), (0.55, 1.3, 0.55), warn_red)
        for seg in range(5):
            ax = side * (6.2 - seg * 1.15)
            col_b = warn_red if (seg % 2 == 0) else white
            b.add_box((ax, 1.15, 33.4), (1.12, 0.16, 0.14), col_b)

    # Twin Tall Nepali National Flag Masts flanking Singha Durbar Main Gate!
    for fx in (-10.8, 10.8):
        b.add_cylinder((fx, 5.5, 33.6), 0.12, 0.07, 11.0, 8, ivory)
        b.add_sphere((fx, 11.1, 33.6), 0.20, 0.20, 0.20, 5, 6, gold)
        b.add_tri((fx + 0.10, 10.8, 33.6), (fx + 0.10, 9.65, 33.6), (fx + 2.05, 9.65, 33.6), crimson)
        b.add_tri((fx + 0.10, 9.65, 33.6), (fx + 0.10, 10.8, 33.6), (fx + 2.05, 9.65, 33.6), crimson)
        b.add_tri((fx + 0.10, 9.85, 33.6), (fx + 0.10, 8.55, 33.6), (fx + 2.30, 8.55, 33.6), crimson)
        b.add_tri((fx + 0.10, 8.55, 33.6), (fx + 0.10, 9.85, 33.6), (fx + 2.30, 8.55, 33.6), crimson)

    b.save_glb(path)


def build_narayanhiti_palace(path):
    """Narayanhiti Royal Palace Museum — Monumental Sprawling Modernist-Pagoda Complex at north end of Durbar Marg."""
    b = GlbBuilder()
    cream = (0.92, 0.88, 0.80)
    sandstone = (0.76, 0.65, 0.50)
    bronze_wood = (0.34, 0.22, 0.14)
    copper_roof = (0.46, 0.30, 0.20)
    gold = (0.96, 0.80, 0.22)
    warm_lit = (1.0, 0.84, 0.52)
    red_carpet = (0.76, 0.14, 0.16)
    lawn = (0.26, 0.50, 0.24)

    # Monumental raised royal terrace plinth, sweeping ceremonial staircase & grand plaza
    b.add_box((0.0, 0.28, -8.0), (144.0, 0.56, 98.0), lawn)
    b.add_box((0.0, 1.15, 2.0), (118.0, 1.7, 46.0), sandstone)
    b.add_box((0.0, 0.95, 29.0), (18.0, 1.35, 14.0), red_carpet)
    for lx in (-12.5, 12.5):
        b.add_cylinder((lx, 2.2, 33.5), 0.42, 0.32, 2.1, 8, sandstone)
        b.add_sphere((lx, 3.5, 33.5), 0.48, 0.48, 0.48, 6, 8, warm_lit, emissive=0.95)

    # 1. Broad Central Modernist Palace Hall (68m wide cantilevered Nepali slabs)
    b.add_box((0.0, 6.8, -2.0), (68.0, 10.0, 28.0), cream)
    b.add_box((0.0, 12.4, -2.0), (72.0, 1.5, 31.5), copper_roof, taper_top_x=0.94, taper_top_z=0.92)
    # Recessed bronze veranda screens + warm royal interior gallery lighting + crisp colonnade fins
    b.add_box((0.0, 6.8, 12.1), (62.0, 7.2, 0.42), bronze_wood)
    for wx in range(-24, 25, 8):
        b.add_box((float(wx), 6.8, 12.26), (3.4, 5.2, 0.22), warm_lit, emissive=0.78)
    for cx in range(-30, 31, 4):
        b.add_box((float(cx), 6.8, 12.52), (0.78, 9.2, 0.90), cream)

    # 2. Sweeping East & West Royal Ceremonial Wings (bringing total front span to 128m!)
    for sx in (-48.0, 48.0):
        b.add_box((sx, 5.8, -4.0), (32.0, 8.2, 24.0), cream)
        b.add_box((sx, 10.4, -4.0), (35.5, 1.3, 27.0), copper_roof, taper_top_x=0.92, taper_top_z=0.90)
        b.add_box((sx, 5.8, 8.1), (26.0, 5.6, 0.38), bronze_wood)
        for wx in (-8.0, 0.0, 8.0):
            b.add_box((sx + wx, 5.8, 8.26), (3.2, 4.2, 0.20), warm_lit, emissive=0.72)
        for cx in range(-12, 13, 4):
            b.add_box((sx + float(cx), 5.8, 8.50), (0.68, 7.6, 0.78), cream)
        # Forward-stepping royal garden pavilions at the far ends of the wings
        b.add_box((sx + (10.0 if sx > 0 else -10.0), 5.2, 10.0), (14.0, 7.2, 14.0), sandstone)
        b.add_box((sx + (10.0 if sx > 0 else -10.0), 9.4, 10.0), (16.8, 1.4, 16.8), copper_roof, taper_top_x=0.68, taper_top_z=0.68)

    # 3. Rear Royal State Banquet & Tribhuvan Sadan Courtyard Wings (extending back to z = -46!)
    for sx in (-44.0, 44.0):
        b.add_box((sx, 5.4, -30.0), (18.0, 7.6, 30.0), cream)
        b.add_box((sx, 9.7, -30.0), (20.2, 1.25, 32.0), copper_roof, taper_top_x=0.88, taper_top_z=0.92)
    b.add_box((0.0, 5.8, -44.0), (96.0, 8.2, 16.0), cream)
    b.add_box((0.0, 10.4, -44.0), (99.0, 1.35, 18.2), copper_roof, taper_top_x=0.94, taper_top_z=0.86)
    b.add_box((0.0, 5.8, -52.1), (78.0, 5.2, 0.36), bronze_wood)

    # 4. Iconic Tall Stepped Pagoda-Inspired Central Narayanhiti Tower (rising to 45m!)
    b.add_box((0.0, 18.2, -4.0), (20.5, 11.2, 20.5), cream)
    b.add_box((0.0, 18.2, 6.35), (12.5, 5.8, 0.25), warm_lit, emissive=0.80)
    b.add_box((0.0, 24.4, -4.0), (25.0, 2.4, 25.0), copper_roof, taper_top_x=0.72, taper_top_z=0.72)
    b.add_box((0.0, 29.0, -4.0), (14.8, 7.6, 14.8), sandstone)
    b.add_box((0.0, 29.0, 3.50), (8.6, 4.0, 0.24), warm_lit, emissive=0.80)
    b.add_box((0.0, 33.4, -4.0), (18.8, 2.4, 18.8), copper_roof, taper_top_x=0.62, taper_top_z=0.62)
    b.add_box((0.0, 37.0, -4.0), (9.6, 5.0, 9.6), bronze_wood)
    b.add_box((0.0, 40.8, -4.0), (12.0, 2.9, 12.0), gold, taper_top_x=0.18, taper_top_z=0.18)
    b.add_cylinder((0.0, 44.5, -4.0), 0.62, 0.08, 4.8, 12, gold, emissive=0.95)

    # 5. Grand Entrance Porte-Cochere
    b.add_box((0.0, 7.4, 19.0), (20.0, 1.35, 11.5), copper_roof)
    for px in (-8.4, -2.8, 2.8, 8.4):
        b.add_cylinder((px, 4.1, 23.2), 0.48, 0.45, 6.6, 10, sandstone)

    b.save_glb(path)


def build_maitighar_mandala(path):
    """Iconic Maitighar Mandala roundabout monument."""
    b = GlbBuilder()
    brick = (0.68, 0.26, 0.18)
    crimson = (0.82, 0.16, 0.18)
    gold = (0.96, 0.78, 0.18)
    blue = (0.16, 0.42, 0.78)
    white = (0.94, 0.93, 0.89)
    green = (0.20, 0.58, 0.30)

    # Concentric stepped circular mandala island (visible clearly from tilted 2.5D camera!)
    b.add_cylinder((0.0, 0.35, 0.0), 15.5, 15.0, 0.7, 24, brick)
    b.add_cylinder((0.0, 0.85, 0.0), 12.8, 12.4, 0.45, 24, blue)
    b.add_cylinder((0.0, 1.20, 0.0), 10.0, 9.6, 0.45, 20, crimson)
    b.add_cylinder((0.0, 1.55, 0.0), 7.4, 7.0, 0.45, 16, gold)
    b.add_cylinder((0.0, 1.90, 0.0), 4.8, 4.5, 0.45, 16, green)
    b.add_cylinder((0.0, 2.25, 0.0), 2.8, 2.4, 0.55, 12, white)
    # 4 cardinal mandala gates + central golden pinnacle
    for ax, az in ((10.5, 0), (-10.5, 0), (0, 10.5), (0, -10.5)):
        b.add_box((ax, 1.35, az), (3.2, 0.9, 3.2), white)
    b.add_cylinder((0.0, 4.4, 0.0), 1.4, 0.16, 4.0, 12, gold, emissive=0.95)

    b.save_glb(path)


def build_streetlamp(path):
    """Authentic Kathmandu Baneshwor / Durbar Marg curved cobra-head highway streetlight."""
    b = GlbBuilder()
    steel = (0.34, 0.37, 0.42)
    dark_steel = (0.18, 0.20, 0.24)
    housing = (0.48, 0.50, 0.55)
    bulb = (1.0, 0.86, 0.48)

    # Concrete plinth base + tapered galvanized pole
    b.add_cylinder((0.0, 0.25, 0.0), 0.26, 0.22, 0.50, 10, (0.56, 0.54, 0.50))
    b.add_cylinder((0.0, 3.45, 0.0), 0.13, 0.08, 6.20, 10, steel)
    # Collar rings
    b.add_cylinder((0.0, 1.2, 0.0), 0.15, 0.15, 0.14, 10, dark_steel)
    # Angled overhang arm reaching out over the road (+X)
    b.add_box((0.55, 6.62, 0.0), (1.35, 0.11, 0.11), steel)
    b.add_box((1.35, 6.72, 0.0), (0.65, 0.09, 0.09), steel)
    # Cobra-head lamp hood & glowing sodium-vapor glass diffuser
    b.add_box((1.72, 6.76, 0.0), (0.68, 0.18, 0.34), housing, taper_top_x=0.82, taper_top_z=0.78)
    b.add_box((1.72, 6.63, 0.0), (0.54, 0.09, 0.26), bulb, emissive=1.0)
    b.save_glb(path)


def build_ktm_tree(path):
    """Lush Kathmandu Jacaranda / Peepal roadside & palace garden tree."""
    b = GlbBuilder()
    bark = (0.34, 0.23, 0.16)
    leaf_dark = (0.14, 0.34, 0.16)
    leaf_mid = (0.20, 0.44, 0.20)
    leaf_bright = (0.28, 0.54, 0.24)

    # Flared trunk + main branches
    b.add_cylinder((0.0, 0.45, 0.0), 0.42, 0.26, 0.90, 10, bark)
    b.add_cylinder((0.0, 1.80, 0.0), 0.26, 0.18, 2.20, 10, bark)
    b.add_box((-0.42, 2.75, 0.12), (0.20, 1.10, 0.20), bark)
    b.add_box((0.45, 2.80, -0.15), (0.18, 1.05, 0.18), bark)

    # Multi-tier organic canopy clusters (looks grounded & rich under real-time sun/shadows!)
    b.add_sphere((0.0, 4.10, 0.0), 2.10, 1.65, 2.05, 8, 12, leaf_dark)
    b.add_sphere((-1.15, 3.65, 0.65), 1.45, 1.15, 1.35, 7, 10, leaf_mid)
    b.add_sphere((1.20, 3.80, -0.55), 1.50, 1.25, 1.40, 7, 10, leaf_mid)
    b.add_sphere((0.25, 4.75, 0.75), 1.35, 1.15, 1.30, 7, 10, leaf_bright)
    b.add_sphere((-0.45, 5.10, -0.40), 1.30, 1.10, 1.25, 7, 10, leaf_bright)
    b.save_glb(path)


def build_banda_barricade(path):
    """Act 3 Political Banda burning tire pile & police steel roadblock barricade."""
    b = GlbBuilder()
    rubber = (0.09, 0.09, 0.10)
    ember = (1.0, 0.42, 0.08)
    flame = (1.0, 0.78, 0.20)
    yellow = (0.94, 0.76, 0.16)
    dark = (0.18, 0.19, 0.22)

    # Stacked burning black truck tires in center
    b.add_cylinder((0.0, 0.22, 0.0), 0.62, 0.62, 0.36, 14, rubber)
    b.add_cylinder((0.18, 0.56, -0.10), 0.58, 0.58, 0.34, 14, rubber)
    b.add_cylinder((-0.24, 0.86, 0.12), 0.52, 0.52, 0.30, 14, rubber)
    # Glowing orange-gold fire core inside burning tires (blooms in post.fs!)
    b.add_sphere((0.0, 0.72, 0.0), 0.48, 0.52, 0.48, 6, 10, ember, emissive=1.0)
    b.add_sphere((0.0, 1.12, 0.0), 0.32, 0.44, 0.32, 6, 8, flame, emissive=1.0)

    # Flanking steel yellow/black Nepal Police roadblock sawhorses
    for sx in (-1.85, 1.85):
        b.add_box((sx, 0.72, 0.0), (1.75, 0.36, 0.14), yellow)
        b.add_box((sx, 0.72, 0.0), (0.65, 0.38, 0.16), dark)
        b.add_box((sx - 0.65, 0.45, 0.0), (0.10, 0.90, 0.42), dark)
        b.add_box((sx + 0.65, 0.45, 0.0), (0.10, 0.90, 0.42), dark)

    b.save_glb(path)


def main():
    out = os.path.join("assets", "models")
    os.makedirs(out, exist_ok=True)
    print("Generating PBR-ready sculpted .glb 3D models...")
    build_maruti_taxi(os.path.join(out, "maruti_taxi.glb"))
    build_microbus(os.path.join(out, "microbus.glb"))
    build_water_tanker(os.path.join(out, "water_tanker.glb"))
    build_pulsar_bike(os.path.join(out, "pulsar_bike.glb"))
    build_police_jeep(os.path.join(out, "police_jeep.glb"))
    build_thug_suv(os.path.join(out, "thug_suv.glb"))

    build_asan_temple(os.path.join(out, "asan_temple.glb"))
    build_ghantaghar(os.path.join(out, "ghantaghar.glb"))
    build_dharahara(os.path.join(out, "dharahara.glb"))
    build_thamel_arch(os.path.join(out, "thamel_arch.glb"))
    build_sajan_garage(os.path.join(out, "sajan_garage.glb"))

    # Iconic Baneshwor -> Singha Durbar -> Narayanhiti hero landmarks
    build_sansad_bhawan(os.path.join(out, "sansad_bhawan.glb"))
    build_civil_hospital(os.path.join(out, "civil_hospital.glb"))
    build_singha_durbar(os.path.join(out, "singha_durbar.glb"))
    build_narayanhiti_palace(os.path.join(out, "narayanhiti_palace.glb"))
    build_maitighar_mandala(os.path.join(out, "maitighar_mandala.glb"))

    # Street props & Banda setpiece
    build_streetlamp(os.path.join(out, "streetlamp.glb"))
    build_ktm_tree(os.path.join(out, "ktm_tree.glb"))
    build_banda_barricade(os.path.join(out, "banda_barricade.glb"))
    print("Done! All .glb models saved to assets/models/")


if __name__ == "__main__":
    main()
