#!/usr/bin/env python3
"""
Generates assets/models/tia_namaste_gate.glb — Iconic Tribhuvan International Airport (TIA)
Monumental Golden Namaste-Shaped Gate (Anjali Mudra) spanning the TIA Airport Access Boulevard.

Local coordinate convention:
  - X: across the 12m boulevard (-8.0m .. +8.0m pillars; 13.0m clear road span in center)
  - Y: vertical elevation above road surface (0.0m .. 15.8m; 6.45m clear headroom beneath lintel)
  - Z: along the road axis (+Z faces TIA Terminal / departing taxis, -Z faces Ring Road / arriving taxis)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from generate_baneshwor_landmarks import MeshBuilder


def add_extruded_strip(mb, outer_pts, inner_pts, z_half, col_face, col_edge, col_inner=None):
    """
    Sweeps a 2D closed ribbon defined by paired (x, y) curves `outer_pts` and `inner_pts`
    along Z in [-z_half, +z_half], with crisp front/back faces and outer/inner bevel rims.
    Assumes outer_pts[i] -> inner_pts[i] goes inward toward the arch center.
    """
    if col_inner is None:
        col_inner = col_edge
    n = len(outer_pts)
    for i in range(n - 1):
        ox0, oy0 = outer_pts[i]
        ox1, oy1 = outer_pts[i + 1]
        ix0, iy0 = inner_pts[i]
        ix1, iy1 = inner_pts[i + 1]

        # Determine winding so front (+Z) faces +Z and back (-Z) faces -Z
        # Cross product of (o1 - o0) x (i0 - o0) in XY:
        cz = (ox1 - ox0) * (iy0 - oy0) - (oy1 - oy0) * (ix0 - ox0)
        if cz >= 0.0:
            # Front (+Z)
            mb.add_quad((ox0, oy0, z_half), (ox1, oy1, z_half), (ix1, iy1, z_half), (ix0, iy0, z_half), col_face, (0, 0, 1))
            # Back (-Z)
            mb.add_quad((ix0, iy0, -z_half), (ix1, iy1, -z_half), (ox1, oy1, -z_half), (ox0, oy0, -z_half), col_face, (0, 0, -1))
            # Outer rim
            mb.add_quad((ox0, oy0, -z_half), (ox1, oy1, -z_half), (ox1, oy1, z_half), (ox0, oy0, z_half), col_edge)
            # Inner rim
            mb.add_quad((ix1, iy1, -z_half), (ix0, iy0, -z_half), (ix0, iy0, z_half), (ix1, iy1, z_half), col_inner)
        else:
            # Front (+Z)
            mb.add_quad((ix0, iy0, z_half), (ix1, iy1, z_half), (ox1, oy1, z_half), (ox0, oy0, z_half), col_face, (0, 0, 1))
            # Back (-Z)
            mb.add_quad((ox0, oy0, -z_half), (ox1, oy1, -z_half), (ix1, iy1, -z_half), (ix0, iy0, -z_half), col_face, (0, 0, -1))
            # Outer rim
            mb.add_quad((ox1, oy1, -z_half), (ox0, oy0, -z_half), (ox0, oy0, z_half), (ox1, oy1, z_half), col_edge)
            # Inner rim
            mb.add_quad((ix0, iy0, -z_half), (ix1, iy1, -z_half), (ix1, iy1, z_half), (ix0, iy0, z_half), col_inner)

    # Cap start and end cross-sections cleanly
    for idx, flip in ((0, True), (n - 1, False)):
        ox, oy = outer_pts[idx]
        ix, iy = inner_pts[idx]
        if flip:
            mb.add_quad((ox, oy, -z_half), (ox, oy, z_half), (ix, iy, z_half), (ix, iy, -z_half), col_edge)
        else:
            mb.add_quad((ix, iy, -z_half), (ix, iy, z_half), (ox, oy, z_half), (ox, oy, -z_half), col_edge)


def add_3d_text(mb, text, cx, cy, cz, char_h, stroke, depth, col, facing_sign=1.0):
    """
    Renders crisp raised 3D uppercase block lettering centered at (cx, cy, cz)
    using clean vector strokes so it reads sharply from any distance.
    """
    # Normalized 0..1 x 0..1 strokes (x0, y0, x1, y1)
    GLYPHS = {
        'N': [(0.0, 0.0, 0.0, 1.0), (0.0, 1.0, 1.0, 0.0), (1.0, 0.0, 1.0, 1.0)],
        'A': [(0.0, 0.0, 0.5, 1.0), (1.0, 0.0, 0.5, 1.0), (0.2, 0.36, 0.8, 0.36)],
        'M': [(0.0, 0.0, 0.0, 1.0), (0.0, 1.0, 0.5, 0.42), (0.5, 0.42, 1.0, 1.0), (1.0, 0.0, 1.0, 1.0)],
        'S': [(0.95, 0.92, 0.15, 0.96), (0.15, 0.96, 0.05, 0.54), (0.05, 0.54, 0.92, 0.46),
              (0.92, 0.46, 0.92, 0.06), (0.92, 0.06, 0.05, 0.06)],
        'T': [(0.0, 0.96, 1.0, 0.96), (0.5, 0.0, 0.5, 0.96)],
        'E': [(0.0, 0.0, 0.0, 1.0), (0.0, 0.96, 0.95, 0.96), (0.0, 0.50, 0.80, 0.50), (0.0, 0.04, 0.95, 0.04)],
        'I': [(0.15, 0.96, 0.85, 0.96), (0.5, 0.04, 0.5, 0.96), (0.15, 0.04, 0.85, 0.04)],
        'P': [(0.0, 0.0, 0.0, 1.0), (0.0, 0.96, 0.88, 0.96), (0.88, 0.96, 0.88, 0.52), (0.88, 0.52, 0.0, 0.52)],
        'L': [(0.0, 1.0, 0.0, 0.04), (0.0, 0.04, 0.92, 0.04)],
        ' ': [],
    }
    char_w = char_h * 0.64
    gap = char_h * 0.24
    total_w = len(text) * char_w + max(0, len(text) - 1) * gap
    start_x = cx - total_w * 0.5

    for idx, ch in enumerate(text):
        strokes = GLYPHS.get(ch, [])
        # When facing -Z, mirror X so text reads left-to-right from the -Z viewer!
        if facing_sign > 0.0:
            bx = start_x + idx * (char_w + gap)
        else:
            bx = cx + total_w * 0.5 - (idx + 1) * char_w - idx * gap
        by = cy - char_h * 0.5

        for x0, y0, x1, y1 in strokes:
            if facing_sign > 0.0:
                px0 = bx + x0 * char_w
                px1 = bx + x1 * char_w
            else:
                px0 = bx + (1.0 - x0) * char_w
                px1 = bx + (1.0 - x1) * char_w
            py0 = by + y0 * char_h
            py1 = by + y1 * char_h
            # Extrude segment in XY with thickness `stroke` and Z-depth `depth`
            dx, dy = px1 - px0, py1 - py0
            ln = math.hypot(dx, dy)
            if ln < 1e-4:
                continue
            nx, ny = -dy / ln * (stroke * 0.5), dx / ln * (stroke * 0.5)
            # Extend endpoints slightly for crisp miter joints
            ex, ey = dx / ln * (stroke * 0.35), dy / ln * (stroke * 0.35)
            ax0, ay0 = px0 - ex, py0 - ey
            ax1, ay1 = px1 + ex, py1 + ey
            z0 = cz - depth * 0.5
            z1 = cz + depth * 0.5
            q0 = (ax0 - nx, ay0 - ny)
            q1 = (ax1 - nx, ay1 - ny)
            q2 = (ax1 + nx, ay1 + ny)
            q3 = (ax0 + nx, ay0 + ny)
            # +Z face
            mb.add_quad((q0[0], q0[1], z1), (q1[0], q1[1], z1), (q2[0], q2[1], z1), (q3[0], q3[1], z1), col, (0, 0, 1))
            # -Z face
            mb.add_quad((q3[0], q3[1], z0), (q2[0], q2[1], z0), (q1[0], q1[1], z0), (q0[0], q0[1], z0), col, (0, 0, -1))
            # 4 sides
            for a, b in ((q0, q1), (q1, q2), (q2, q3), (q3, q0)):
                mb.add_quad((a[0], a[1], z0), (b[0], b[1], z0), (b[0], b[1], z1), (a[0], a[1], z1), col)


def add_kalash_urn(mb, cx, y0, cz):
    """Traditional Nepali brass Kalash / ceremonial water pitcher topped with marigolds."""
    BRASS      = (224, 174, 54)
    BRASS_HI   = (246, 212, 108)
    BRASS_DARK = (158, 112, 30)
    MARIGOLD   = (246, 148, 22)
    PETAL_RED  = (214, 48, 38)
    LEAF_GREEN = (46, 124, 54)
    STONE      = (194, 188, 176)
    BRICK      = (166, 76, 56)

    # Small square stone & brick pedestal
    mb.add_box(cx, y0 + 0.14, cz, 1.30, 0.28, 1.30, STONE)
    mb.add_box(cx, y0 + 0.62, cz, 0.96, 0.72, 0.96, BRICK)
    mb.add_box(cx, y0 + 1.02, cz, 1.12, 0.12, 1.12, STONE)

    # Brass Kalash lathe profile
    by = y0 + 1.08
    mb.add_cylinder(cx, by, cz, 0.28, 0.20, 0.12, 12, BRASS_DARK, cap_top=False)
    mb.add_cylinder(cx, by + 0.12, cz, 0.20, 0.44, 0.30, 14, BRASS, cap_top=False)
    mb.add_cylinder(cx, by + 0.42, cz, 0.44, 0.42, 0.18, 14, BRASS_HI, cap_top=False)
    mb.add_cylinder(cx, by + 0.60, cz, 0.42, 0.18, 0.24, 14, BRASS, cap_top=False)
    mb.add_cylinder(cx, by + 0.84, cz, 0.18, 0.27, 0.14, 14, BRASS_HI, cap_top=True)

    # Mango leaves & bright marigold flower crown
    fy = by + 0.98
    mb.add_cylinder(cx, fy, cz, 0.32, 0.24, 0.10, 10, LEAF_GREEN, cap_top=True)
    mb.add_cylinder(cx, fy + 0.08, cz, 0.26, 0.16, 0.16, 10, MARIGOLD, cap_top=True)
    mb.add_cylinder(cx, fy + 0.20, cz, 0.14, 0.04, 0.14, 8, PETAL_RED, cap_top=True)


def build_tia_namaste_gate():
    """
    Sculpts the iconic TIA Kathmandu Namaste-shaped Gate:
      - Twin heritage Newari red-brick & stone pedestals flanking the 12m access boulevard
      - Monumental gilded-gold & champagne-brass folded Namaste hands curving to a 15.6m apex
      - Distinct anatomical palm flare, wrist bangle cuffs, 4 stepped outer finger silhouettes,
        paired inner sculpted thumbs, crisp central fingertip join crease & radiant Surya lotus halo
      - Sleek Nepali crimson-and-gold overhead transom fascia (6.45m clear height) with crisp
        3D gold "NAMASTE" lettering on both arriving and departing sides
      - Flanking ceremonial brass Kalash pitchers with marigolds & airport perimeter wing walls
    """
    mb = MeshBuilder()

    # Signature TIA Boutique Airport Palette (Warm Gilded Gold + Newari Brick + Crimson)
    GOLD_MAIN    = (232, 184, 68)    # Luminous gilded Namaste hands primary
    GOLD_BRIGHT  = (248, 222, 128)   # Sun-kissed champagne-gold bevel & finger highlights
    GOLD_DEEP    = (186, 134, 38)    # Burnished warm bronze inner soffit & recessed fingers
    BRONZE_DARK  = (124, 86, 24)     # Crisp crease lines & shadow joints
    CREAM_STONE  = (224, 214, 194)   # Traditional Kathmandu stone coping & plinth trims
    NEWARI_BRICK = (162, 74, 54)     # Signature TIA boutique red-brick masonry
    BRICK_DARK   = (122, 52, 38)     # Brick recessed panels
    CRIMSON      = (168, 26, 38)     # Nepal crimson transom & ceremonial wrist bands
    CRIMSON_DARK = (118, 18, 28)
    DARK_IRON    = (42, 46, 54)      # Security fence & floodlight housings
    CURB_YELLOW  = (238, 192, 40)
    CURB_BLACK   = (38, 40, 46)
    PLANTER_GRN  = (56, 118, 54)
    MARIGOLD     = (246, 152, 24)
    WARM_GLOW    = (255, 232, 168)   # Architectural uplight lenses

    # ------------------------------------------------------------------
    # 1. Twin Monumental Heritage Plinths & Perimeter Wing Walls (x = +-7.9m)
    # ------------------------------------------------------------------
    for side in (-1.0, 1.0):
        px = side * 7.9
        # Stepped stone foundation apron (keeps road clear inside x = +-6.5m)
        mb.add_box(px, 0.18, 0.0, 2.8, 0.36, 3.6, CREAM_STONE)
        # Main Newari red-brick pier shaft
        mb.add_box(px, 1.38, 0.0, 2.35, 2.08, 2.95, NEWARI_BRICK)
        # Recessed brick panel accents front & back
        for sz in (-1.50, 1.50):
            mb.add_box(px, 1.38, sz, 1.65, 1.48, 0.10, BRICK_DARK)
            mb.add_box(px, 1.38, sz + (0.06 if sz > 0 else -0.06), 1.38, 1.18, 0.06, GOLD_DEEP)
        # Stepped golden-trimmed stone cornice cap at wrist level (y = 2.42..2.84)
        mb.add_box(px, 2.52, 0.0, 2.68, 0.24, 3.32, CREAM_STONE)
        mb.add_box(px, 2.74, 0.0, 2.44, 0.20, 3.04, GOLD_DEEP)

        # Yellow & black Kathmandu protective traffic curb bollards along inner road face
        inner_x = side * 6.48
        for k, bz in enumerate((-1.45, -0.50, 0.50, 1.45)):
            mb.add_cylinder(inner_x, 0.0, bz, 0.14, 0.12, 0.85, 8, CURB_YELLOW if (k % 2 == 0) else CURB_BLACK)
            mb.add_cylinder(inner_x, 0.52, bz, 0.145, 0.135, 0.16, 8, CURB_BLACK if (k % 2 == 0) else CURB_YELLOW)

        # Architectural uplight fixtures on top of the plinth ledges illuminating the Namaste hands
        for uz in (-1.18, 1.18):
            mb.add_box(px - side * 0.45, 2.90, uz, 0.48, 0.18, 0.32, DARK_IRON)
            mb.add_box(px - side * 0.45, 3.00, uz, 0.36, 0.06, 0.22, WARM_GLOW)

        # Ceremonial brass Kalash urns flanking the approach sides (both arrival & departure!)
        add_kalash_urn(mb, side * 10.35, 0.0, 1.95)
        add_kalash_urn(mb, side * 10.35, 0.0, -1.95)

        # Airport perimeter boundary wing wall extending outward from x = +-9.2 .. +-16.2
        wx_mid = side * 12.7
        mb.add_box(wx_mid, 0.72, 0.0, 6.8, 1.44, 0.56, NEWARI_BRICK)
        mb.add_box(wx_mid, 1.50, 0.0, 6.9, 0.16, 0.68, CREAM_STONE)
        # End brick pillar
        mb.add_box(side * 16.0, 1.28, 0.0, 0.95, 2.56, 0.95, NEWARI_BRICK)
        mb.add_box(side * 16.0, 2.64, 0.0, 1.12, 0.18, 1.12, CREAM_STONE)
        mb.add_cylinder(side * 16.0, 2.73, 0.0, 0.24, 0.06, 0.38, 10, GOLD_MAIN)
        # Wrought-iron security fence pickets above low brick wing wall
        mb.add_box(wx_mid, 2.28, 0.0, 6.5, 0.08, 0.10, DARK_IRON)
        mb.add_box(wx_mid, 1.72, 0.0, 6.5, 0.08, 0.10, DARK_IRON)
        for p in range(11):
            fx = side * (9.65 + p * 0.60)
            mb.add_box(fx, 2.02, 0.0, 0.07, 0.96, 0.07, DARK_IRON)
        # Lush marigold & green planter strip along front & back of wing wall
        for pz in (-0.85, 0.85):
            mb.add_box(side * 13.0, 0.24, pz, 4.4, 0.48, 0.95, CREAM_STONE)
            mb.add_box(side * 13.0, 0.54, pz, 4.0, 0.28, 0.72, PLANTER_GRN)
            for m in range(5):
                mx = side * (11.4 + m * 0.80)
                mb.add_cylinder(mx, 0.66, pz, 0.16, 0.08, 0.14, 7, MARIGOLD)

    # ------------------------------------------------------------------
    # 2. MONUMENTAL SCULPTED NAMASTE HANDS ARCHWAY (Anjali Mudra!)
    # ------------------------------------------------------------------
    # Left hand (side = -1) and Right hand (side = +1) rise from sculpted wrist cuffs,
    # flare organically at the heel of the palm, curve gracefully inward across the sky,
    # and press flat together in tall slender pointed fingertips at y = 15.6m!
    #
    # Smooth organic Anjali Mudra (Namaste hands) contour from wrist (y=2.82) to pressed fingertips (y=15.65)
    palm_outer_pos = [
        (8.42, 2.82),   # Wrist outer cuff
        (8.80, 3.85),   # Heel of palm flare
        (9.02, 5.15),   # Widest lower palm curve
        (8.68, 6.65),   # Mid palm back
        (7.80, 8.20),   # Knuckle arch curve
        (6.42, 9.75),   # Base of fingers sweeping inward
        (4.78, 11.20),  # Mid fingers
        (3.12, 12.58),  # Upper fingers curving gracefully upward
        (1.68, 13.88),  # Slender tapered fingertips
        (0.72, 14.92),  # Smooth fingertip curve
        (0.06, 15.66),  # Joined Namaste apex!
    ]
    palm_inner_pos = [
        (6.72, 2.82),   # Wrist inner edge (13.4m clear road span!)
        (6.86, 3.95),   # Inner wrist / lower palm
        (6.80, 5.28),   # Road-side clearance
        (6.32, 6.72),   # Sweeps smoothly inward above lintel
        (5.20, 8.22),   # Inner arch shoulder
        (3.72, 9.60),   # Pointed lotus-arch inner curve
        (2.18, 10.82),  # Approaching palm-to-palm meeting
        (0.88, 11.82),  # Upper inner arch throat
        (0.14, 12.62),  # Palms press together cleanly!
        (0.06, 13.92),  # Pressed flat palm-to-palm seam
        (0.06, 15.56),  # Pressed fingertip seam up to apex
    ]

    for side in (-1.0, 1.0):
        # Ceremonial Crimson & Gold Nepali Wrist Bangle Cuffs at y = 2.84..3.52
        mb.add_box(side * 7.60, 3.04, 0.0, 2.15, 0.30, 2.02, CRIMSON)
        mb.add_box(side * 7.62, 3.28, 0.0, 2.22, 0.16, 2.12, GOLD_BRIGHT)
        mb.add_box(side * 7.64, 3.46, 0.0, 2.18, 0.18, 2.04, CRIMSON_DARK)

        # Main sculpted palm & pressed middle-finger sweep
        o_pts = [(side * x, y) for (x, y) in palm_outer_pos]
        i_pts = [(side * x, y) for (x, y) in palm_inner_pos]
        add_extruded_strip(mb, o_pts, i_pts, 0.66, GOLD_MAIN, GOLD_BRIGHT, GOLD_DEEP)

        # Raised gleaming champagne-gold inner relief plate (tapers smoothly all the way to the apex!)
        o_rel = []
        i_rel = []
        for idx in range(len(palm_outer_pos)):
            ox, oy = palm_outer_pos[idx]
            ix, iy = palm_inner_pos[idx]
            if idx == len(palm_outer_pos) - 1:
                o_rel.append((side * 0.08, 15.42))
                i_rel.append((side * 0.06, 15.22))
            else:
                o_rel.append((side * (ox * 0.90 + ix * 0.10), oy * 0.99 + 0.06))
                i_rel.append((side * (ix * 0.86 + ox * 0.14), iy * 0.99 + 0.06))
        add_extruded_strip(mb, o_rel, i_rel, 0.84, GOLD_BRIGHT, GOLD_DEEP, GOLD_DEEP)

        # Gracefully tapered Ring-Finger outer petal ridge (tapers to a delicate point along outer contour)
        ring_outer = [
            (side * 7.12, 9.05),
            (side * 5.75, 10.48),
            (side * 4.22, 11.78),
            (side * 2.74, 12.98),
            (side * 1.65, 13.86),
            (side * 1.28, 14.12),
        ]
        ring_inner = [
            (side * 6.42, 9.35),
            (side * 5.05, 10.72),
            (side * 3.58, 11.98),
            (side * 2.20, 13.10),
            (side * 1.38, 13.90),
            (side * 1.24, 14.08),
        ]
        add_extruded_strip(mb, ring_outer, ring_inner, 0.48, GOLD_MAIN, GOLD_BRIGHT, BRONZE_DARK)

        # Gracefully tapered Little-Finger outer contour petal
        pinky_outer = [
            (side * 8.12, 7.60),
            (side * 7.22, 8.95),
            (side * 6.08, 10.12),
            (side * 4.88, 11.12),
            (side * 3.92, 11.82),
            (side * 3.58, 12.02),
        ]
        pinky_inner = [
            (side * 7.50, 7.90),
            (side * 6.62, 9.18),
            (side * 5.48, 10.28),
            (side * 4.38, 11.20),
            (side * 3.68, 11.84),
            (side * 3.52, 11.98),
        ]
        add_extruded_strip(mb, pinky_outer, pinky_inner, 0.36, GOLD_DEEP, GOLD_MAIN, BRONZE_DARK)

        # Sculpted Thumbs resting warmly along the inner cheek of each palm, tapering smoothly to rounded tips!
        thumb_outer = [
            (side * 6.72, 4.85),
            (side * 6.32, 6.25),
            (side * 5.52, 7.65),
            (side * 4.35, 8.98),
            (side * 3.02, 10.12),
            (side * 2.02, 10.92),
            (side * 1.56, 11.26),
        ]
        thumb_inner = [
            (side * 6.18, 5.10),
            (side * 5.68, 6.45),
            (side * 4.80, 7.78),
            (side * 3.68, 9.05),
            (side * 2.52, 10.10),
            (side * 1.78, 10.88),
            (side * 1.50, 11.20),
        ]
        add_extruded_strip(mb, thumb_outer, thumb_inner, 0.96, GOLD_BRIGHT, GOLD_MAIN, BRONZE_DARK)

        # Subtle recessed bronze finger-division lines on front & back faces
        for sz in (-0.86, 0.86):
            mb.add_beam((side * 5.8, 9.1, sz), (side * 1.2, 13.8, sz), 0.09, BRONZE_DARK)
            mb.add_beam((side * 6.7, 8.2, sz), (side * 3.1, 11.8, sz), 0.08, BRONZE_DARK)

    # Central Pressed-Palm Vertical Join Crease (y = 12.6 .. 15.65) + Radiant Golden Gajur Tip
    mb.add_box(0.0, 14.15, 0.0, 0.14, 3.05, 1.50, BRONZE_DARK)
    # Ornate Nepali Lotus / Gajur pinnacle jewel crowning the joined fingertips at y = 15.62..16.55
    mb.add_cylinder(0.0, 15.55, 0.0, 0.42, 0.18, 0.24, 12, GOLD_DEEP, cap_top=True)
    mb.add_cylinder(0.0, 15.79, 0.0, 0.26, 0.34, 0.22, 12, GOLD_BRIGHT, cap_top=True)
    mb.add_cylinder(0.0, 16.01, 0.0, 0.34, 0.04, 0.68, 12, GOLD_BRIGHT, cap_top=True)

    # Radiant Surya / Lotus Ring Halo framing the joined upper palms (classic Nepali iconography!)
    halo_cy = 12.75
    halo_r_in = 2.65
    halo_r_out = 3.02
    halo_segs = 28
    halo_outer = []
    halo_inner = []
    for k in range(halo_segs + 1):
        # Upper arc spanning -30 deg to +210 deg behind/between the palms
        ang = math.radians(-22.0 + 224.0 * (k / halo_segs))
        ca, sa = math.cos(ang), math.sin(ang)
        halo_outer.append((halo_r_out * ca, halo_cy + halo_r_out * sa))
        halo_inner.append((halo_r_in * ca, halo_cy + halo_r_in * sa))
    add_extruded_strip(mb, halo_outer, halo_inner, 0.20, GOLD_BRIGHT, GOLD_DEEP, GOLD_DEEP)
    # Sunburst ray spikes radiating delicately from the upper halo
    for k in range(13):
        ang = math.radians(-10.0 + 200.0 * (k / 12.0))
        ca, sa = math.cos(ang), math.sin(ang)
        p0 = (halo_r_out * ca, halo_cy + halo_r_out * sa, 0.0)
        p1 = ((halo_r_out + 0.65) * ca, halo_cy + (halo_r_out + 0.65) * sa, 0.0)
        mb.add_beam(p0, p1, 0.12, GOLD_BRIGHT)

    # ------------------------------------------------------------------
    # 3. OVERHEAD NEPALI CRIMSON & GOLD PORTAL LINTEL + 3D "NAMASTE" SIGNAGE
    #    Bottom edge at y = 6.50m -> massive 6.5m road clearance for tall buses!
    # ------------------------------------------------------------------
    lintel_y = 7.12
    lintel_span = 13.6
    # Deep crimson ceremonial beam with gold top/bottom moldings
    mb.add_box(0.0, lintel_y, 0.0, lintel_span, 1.06, 0.88, CRIMSON)
    mb.add_box(0.0, lintel_y + 0.58, 0.0, lintel_span + 0.4, 0.16, 1.04, GOLD_BRIGHT)
    mb.add_box(0.0, lintel_y - 0.58, 0.0, lintel_span + 0.4, 0.16, 1.04, GOLD_BRIGHT)
    # Decorative golden lotus medallions flanking the lettering on both faces
    for side in (-1.0, 1.0):
        for sz in (-0.48, 0.48):
            mb.add_box(side * 5.25, lintel_y, sz, 0.52, 0.52, 0.12, GOLD_BRIGHT)
            mb.add_box(side * 5.25, lintel_y, sz + (0.06 if sz > 0 else -0.06), 0.28, 0.28, 0.08, CRIMSON_DARK)

    # Crisp 3D Raised Gold "NAMASTE" lettering on BOTH departing (+Z) and arriving (-Z) sides!
    add_3d_text(mb, "NAMASTE", 0.0, lintel_y, 0.50, char_h=0.72, stroke=0.12, depth=0.14, col=GOLD_BRIGHT, facing_sign=1.0)
    add_3d_text(mb, "NAMASTE", 0.0, lintel_y, -0.50, char_h=0.72, stroke=0.12, depth=0.14, col=GOLD_BRIGHT, facing_sign=-1.0)

    # Small crisp secondary welcome crest plaque just above the lintel center ("TIA NEPAL")
    mb.add_box(0.0, 8.10, 0.0, 5.2, 0.62, 0.54, CRIMSON_DARK)
    mb.add_box(0.0, 8.44, 0.0, 5.4, 0.10, 0.64, GOLD_MAIN)
    add_3d_text(mb, "TIA NEPAL", 0.0, 8.10, 0.30, char_h=0.38, stroke=0.075, depth=0.08, col=WARM_GLOW, facing_sign=1.0)
    add_3d_text(mb, "TIA NEPAL", 0.0, 8.10, -0.30, char_h=0.38, stroke=0.075, depth=0.08, col=WARM_GLOW, facing_sign=-1.0)

    # Traditional golden ornamental brackets under the lintel corners (tucked outside x = +-5.2m)
    for side in (-1.0, 1.0):
        mb.add_beam((side * 6.55, 5.45, 0.0), (side * 5.35, 6.56, 0.0), 0.24, GOLD_DEEP)
        mb.add_beam((side * 6.45, 5.85, 0.0), (side * 5.75, 6.56, 0.0), 0.16, GOLD_BRIGHT)

    return mb


def main():
    os.makedirs("assets/models", exist_ok=True)
    out = "assets/models/tia_namaste_gate.glb"
    mb = build_tia_namaste_gate()
    mb.save_glb(out, roughness=0.34, metallic=0.42)
    sz = os.path.getsize(out)
    print(f"[NamasteGate] Generated {out} ({sz / 1024.0:.1f} KB, {len(mb.positions)} verts, {len(mb.indices) // 3} tris)")


if __name__ == "__main__":
    main()
