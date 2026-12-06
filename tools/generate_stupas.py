#!/usr/bin/env python3
"""
Generates authentic iconic Kathmandu World Heritage Stupa .glb landmarks:
  - assets/models/boudhanath.glb     (Boudhanath Great Stupa)
  - assets/models/swayambhunath.glb  (Swayambhunath / Monkey Temple Maha Chaitya)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from generate_models import GlbBuilder


def add_buddha_eyes(b: GlbBuilder, y_center: float, half_w: float, eye_h: float):
    """Sculpts the iconic painted Buddha eyes, eyebrows & Nepali 'ek' (1) nose on all 4 Harmika faces."""
    white = (0.97, 0.96, 0.94)
    navy = (0.09, 0.14, 0.34)
    crimson = (0.76, 0.14, 0.14)
    gold = (0.95, 0.76, 0.18)

    # 4 cardinal directions (+Z, -Z, +X, -X)
    faces = [
        ((0, 0, 1), (1, 0, 0)),
        ((0, 0, -1), (-1, 0, 0)),
        ((1, 0, 0), (0, 0, -1)),
        ((-1, 0, 0), (0, 0, 1)),
    ]
    for (nx, ny, nz), (tx, ty, tz) in faces:
        off = half_w + 0.05
        # Left & right almond eyes + dark pupils
        for s in (-1.0, 1.0):
            ex = nx * off + tx * (s * half_w * 0.42)
            ez = nz * off + tz * (s * half_w * 0.42)
            ew = half_w * 0.36
            b.add_box((ex, y_center + eye_h * 0.10, ez),
                      (ew if abs(tx) > 0.5 else 0.08, eye_h * 0.26, ew if abs(tz) > 0.5 else 0.08),
                      white)
            b.add_box((ex + nx * 0.04, y_center + eye_h * 0.10, ez + nz * 0.04),
                      (ew * 0.46 if abs(tx) > 0.5 else 0.06, eye_h * 0.22, ew * 0.46 if abs(tz) > 0.5 else 0.06),
                      navy)
            # Eyebrow arch
            b.add_box((ex + nx * 0.02, y_center + eye_h * 0.34, ez + nz * 0.02),
                      (ew * 1.05 if abs(tx) > 0.5 else 0.06, eye_h * 0.09, ew * 1.05 if abs(tz) > 0.5 else 0.06),
                      navy)
        # Third eye (Urna) crimson dot
        b.add_box((nx * (off + 0.04), y_center + eye_h * 0.34, nz * (off + 0.04)),
                  (0.26 if abs(tx) > 0.5 else 0.06, 0.26, 0.26 if abs(tz) > 0.5 else 0.06),
                  crimson, emissive=0.7)
        # Nepali numeral '1' (unity nose symbol)
        b.add_box((nx * (off + 0.04), y_center - eye_h * 0.22, nz * (off + 0.04)),
                  (0.24 if abs(tx) > 0.5 else 0.06, eye_h * 0.44, 0.24 if abs(tz) > 0.5 else 0.06),
                  navy)
        # Decorative golden pediment crown above Harmika
        b.add_box((nx * (off + 0.02), y_center + eye_h * 0.62, nz * (off + 0.02)),
                  (half_w * 1.35 if abs(tx) > 0.5 else 0.10, eye_h * 0.22, half_w * 1.35 if abs(tz) > 0.5 else 0.10),
                  gold)


def add_prayer_flag_spokes(b: GlbBuilder, top_y: float, bot_y: float, radius: float, num_spokes: int):
    """Radiating strings of colorful Tibetan/Nepali prayer flags draping from spire to base."""
    flag_cols = [
        (0.18, 0.46, 0.88),  # Blue (Sky)
        (0.95, 0.94, 0.90),  # White (Air)
        (0.86, 0.20, 0.18),  # Red (Fire)
        (0.18, 0.64, 0.30),  # Green (Water)
        (0.96, 0.78, 0.14),  # Yellow (Earth)
    ]
    for s in range(num_spokes):
        ang = 2.0 * math.pi * s / num_spokes
        ca, sa = math.cos(ang), math.sin(ang)
        steps = 11
        for k in range(1, steps):
            t = k / float(steps)
            r = 1.6 + (radius - 1.6) * t
            sag = math.sin(t * math.pi) * 2.2
            y = top_y * (1.0 - t) + bot_y * t - sag
            fx, fz = ca * r, sa * r
            col = flag_cols[(s + k) % 5]
            b.add_box((fx, y, fz), (0.62, 0.56, 0.14), col)


def build_boudhanath():
    b = GlbBuilder()
    whitewash = (0.94, 0.93, 0.90)
    cream = (0.88, 0.85, 0.79)
    saffron = (0.92, 0.68, 0.18)
    crimson = (0.64, 0.14, 0.14)
    gold = (0.96, 0.78, 0.20)
    stone = (0.58, 0.56, 0.54)

    # Circular outer Kora pavement + prayer-wheel wall ring
    b.add_cylinder((0, 0.25, 0), 34.0, 34.0, 0.5, 28, stone)
    # 3-Tiered Stepped Mandala Terraces (iconic Boudhanath cross-shaped stepped base)
    for tier, (sz, h, y0) in enumerate([(44.0, 2.2, 0.5), (36.5, 2.2, 2.7), (29.5, 2.2, 4.9)]):
        b.add_box((0, y0 + h * 0.5, 0), (sz, h, sz), whitewash)
        # Cardinal projections forming the Tibetan Mandala
        b.add_box((0, y0 + h * 0.5, 0), (sz + 4.0, h * 0.96, sz * 0.56), cream)
        b.add_box((0, y0 + h * 0.5, 0), (sz * 0.56, h * 0.96, sz + 4.0), cream)
        # Crimson trim stripe along top edge of each terrace
        b.add_box((0, y0 + h - 0.18, 0), (sz + 0.3, 0.26, sz + 0.3), crimson)

    # Grand Whitewashed Hemispherical Dome (Garbha)
    dome_y = 7.1
    b.add_sphere((0, dome_y + 1.5, 0), 15.8, 12.6, 15.8, 12, 24, whitewash)
    # Saffron lotus-petal drip garlands painted around upper dome
    for i in range(16):
        ang = 2.0 * math.pi * i / 16.0
        px = math.cos(ang) * 10.6
        pz = math.sin(ang) * 10.6
        b.add_box((px, dome_y + 10.8, pz), (1.9, 2.6, 1.9), saffron)

    # Square Golden Harmika with Buddha Eyes
    harmika_y = dome_y + 13.6
    b.add_box((0, harmika_y, 0), (6.6, 4.4, 6.6), gold)
    b.add_box((0, harmika_y + 2.35, 0), (7.1, 0.42, 7.1), crimson)
    add_buddha_eyes(b, harmika_y, 3.3, 3.6)

    # 13-Step Stepped Golden Spire (Stages of Enlightenment)
    spire_base = harmika_y + 2.6
    for step in range(13):
        frac = step / 12.0
        w = 5.4 * (1.0 - frac * 0.78)
        y = spire_base + step * 0.78
        b.add_box((0, y + 0.35, 0), (w, 0.66, w), gold)

    # Golden Parasol Canopy (Chhatra) + Glowing Pinnacle Jewel
    top_y = spire_base + 13 * 0.78
    b.add_cylinder((0, top_y + 0.6, 0), 2.4, 1.8, 0.55, 16, gold)
    b.add_cylinder((0, top_y + 2.2, 0), 0.75, 0.12, 3.0, 12, gold, emissive=0.75)

    # 16 Radiating Tibetan Prayer Flag Garlands
    add_prayer_flag_spokes(b, top_y - 0.5, 7.4, 24.5, 16)

    # Entrance archway on the North/South axis
    b.add_box((0, 3.4, 24.5), (7.0, 5.8, 2.2), crimson)
    b.add_box((0, 6.6, 24.5), (8.2, 1.1, 2.8), gold)

    out_path = os.path.join("assets", "models", "boudhanath.glb")
    b.save_glb(out_path)
    print(f"Generated {out_path} ({os.path.getsize(out_path) / 1024:.1f} KB)")


def build_swayambhunath():
    b = GlbBuilder()
    whitewash = (0.95, 0.94, 0.90)
    stone = (0.54, 0.51, 0.48)
    brick = (0.64, 0.25, 0.19)
    gold = (0.97, 0.79, 0.22)
    crimson = (0.68, 0.15, 0.15)
    roof_dark = (0.28, 0.20, 0.16)

    # Hilltop Octagonal Stone Platform + Grand Eastern Stairway Landing
    b.add_cylinder((0, 1.1, 0), 22.0, 20.5, 2.2, 16, stone)
    b.add_cylinder((0, 2.5, 0), 17.5, 16.8, 1.2, 20, whitewash)

    # Iconic Swayambhu Whitewashed Dome + Gold Niche Shrines around base
    dome_y = 3.0
    b.add_sphere((0, dome_y + 1.2, 0), 12.2, 10.2, 12.2, 12, 24, whitewash)
    for i in range(4):
        ang = math.pi * 0.5 * i
        nx, nz = math.cos(ang) * 12.4, math.sin(ang) * 12.4
        b.add_box((nx, dome_y + 2.4, nz), (3.0, 4.4, 3.0), gold)
        b.add_box((nx, dome_y + 4.9, nz), (3.5, 0.8, 3.5), crimson)

    # Golden Harmika Cube + Iconic All-Seeing Eyes
    harmika_y = dome_y + 11.2
    b.add_box((0, harmika_y, 0), (5.2, 3.8, 5.2), gold)
    add_buddha_eyes(b, harmika_y, 2.6, 3.1)

    # Tall Gleaming Conical 13-Ring Golden Spire + Umbrella
    spire_base = harmika_y + 2.1
    for step in range(13):
        frac = step / 12.0
        r = 2.45 * (1.0 - frac * 0.76)
        y = spire_base + step * 0.72
        b.add_cylinder((0, y + 0.34, 0), r, r * 0.92, 0.62, 16, gold)

    top_y = spire_base + 13 * 0.72
    b.add_cylinder((0, top_y + 0.55, 0), 2.1, 1.5, 0.45, 16, gold)
    b.add_cylinder((0, top_y + 1.9, 0), 0.62, 0.10, 2.6, 12, gold, emissive=0.75)

    # Twin Classic White Shikhara Towers flanking the East side (Pratappur & Anantapur!)
    for side in (-1.0, 1.0):
        tx, tz = 15.5, side * 8.5
        b.add_box((tx, 5.2, tz), (4.6, 6.2, 4.6), whitewash)
        b.add_box((tx, 10.6, tz), (3.8, 5.4, 3.8), whitewash, taper_top_x=0.35, taper_top_z=0.35)
        b.add_cylinder((tx, 13.9, tz), 0.45, 0.12, 1.4, 10, gold)

    # Traditional Newari Pagoda Shrine (Harati Ajima Temple) on the West side
    hx, hz = -15.0, 4.0
    b.add_box((hx, 4.4, hz), (5.6, 4.6, 5.6), brick)
    b.add_box((hx, 7.2, hz), (7.6, 1.1, 7.6), gold, taper_top_x=0.65, taper_top_z=0.65)
    b.add_box((hx, 9.2, hz), (4.2, 2.6, 4.2), brick)
    b.add_box((hx, 11.0, hz), (5.8, 1.0, 5.8), roof_dark, taper_top_x=0.45, taper_top_z=0.45)
    b.add_cylinder((hx, 12.3, hz), 0.35, 0.08, 1.5, 10, gold)

    # 12 Radiating Prayer Flag Strings
    add_prayer_flag_spokes(b, top_y - 0.6, 4.5, 19.5, 12)

    out_path = os.path.join("assets", "models", "swayambhunath.glb")
    b.save_glb(out_path)
    print(f"Generated {out_path} ({os.path.getsize(out_path) / 1024:.1f} KB)")


if __name__ == "__main__":
    build_boudhanath()
    build_swayambhunath()
