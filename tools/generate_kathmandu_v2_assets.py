#!/usr/bin/env python3
"""
Generates Kathmandu Realism Pass v2 sculpted 3D GLB assets (pure stdlib):
  1. assets/models/bijulibazar_arc_bridge.glb — Bijulibazar Dhobi Khola Twin Network-Arch Bridge
  2. assets/models/tia_terminal.glb           — Tribhuvan Int'l Airport (TIA) Red-Brick Terminal + ATC Tower
  3. assets/models/nepal_plane.glb            — Nepal Airlines Jetliner (parked & landing over Koteshwor)
  4. assets/models/kalanki_underpass.glb      — Kalanki Chowk Highway Underpass (retaining walls, deck & gantries)
  5. assets/models/nepal_police_van.glb       — Authentic Nepal Police Blue-and-White Pickup Patrol Van
  6. assets/models/nepal_yatayat_bus.glb      — Iconic Nepal Yatayat Bus (red/blue/white Kathmandu livery)
  7. assets/models/golden_bus.glb             — Iconic Golden / Mahanagar Yatayat Bus (metallic gold)
  8. assets/models/riddhi_siddhi_bus.glb      — Iconic Riddhi Siddhi Yatayat Bus (white with blue/gold stripes)
  9. assets/models/sansad_guard_booth.glb     — Sansad Bhawan South Gate APF/Police Sentry Post + Barrier
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from generate_baneshwor_landmarks import MeshBuilder


def export_glb(mb, path, roughness=0.45, metallic=0.22):
    mb.save_glb(path, roughness=roughness, metallic=metallic)


def build_bijulibazar_arc_bridge():
    """
    Iconic Bijulibazar Dhobi Khola Network Arch Bridge (Nepal's first network arch bridge).
    Spans 52m along local X (-26..+26), covering both dual carriageways (Z = -12.6..+12.6).
    Features 32-segment crisp white-and-sky-blue parabolic steel box arches, dense crisscrossing
    diagonal network hanger cables with anchor sockets, full under-deck concrete box-girder soffit
    & transverse I-beams, deep pointed-cutwater river piers & flared wing-wall abutments plunging
    into Dhobi Khola, open see-through steel balustrades, yellow-black Kathmandu kerbs, and
    glowing emissive cobra-head bridge streetlamps + architectural night arch accents!
    """
    mb = MeshBuilder()

    ARCH_BLUE    = (36, 122, 204)
    ARCH_BLUE_DK = (26, 86, 152)
    ARCH_WHITE   = (242, 245, 248)
    CABLE_STEEL  = (186, 198, 212)
    SOCKET_DARK  = (54, 62, 74)
    CONCRETE     = (204, 200, 192)
    CONC_WARM    = (184, 178, 168)
    DARK_CONC    = (124, 128, 134)
    SOFFIT_CONC  = (146, 150, 156)
    STEEL_GIRDER = (72, 82, 94)
    YELLOW_CURB  = (242, 196, 38)
    BLACK_CURB   = (38, 42, 48)
    RAIL_DARK    = (46, 54, 64)
    LAMP_GLOW    = (255, 224, 148, 165)  # Vertex alpha < 0.85 -> HDR emissive bloom at night!
    ARCH_GLOW    = (128, 208, 255, 175)  # Subtle night architectural sky-blue arch accent glow!

    span = 52.0
    half_span = span * 0.5
    arch_rise = 10.6
    deck_y = 0.14   # Road asphalt sits around local y = +0.12; walkways & girders frame it cleanly

    # -------------------------------------------------------------------------
    # 1. Under-Deck Structural Box-Girder Soffit & Transverse Steel Floor Beams
    #    (kept strictly below y = +0.02 so road asphalt never Z-fights!)
    # -------------------------------------------------------------------------
    mb.add_box(0.0, -0.36, 0.0, span + 1.2, 0.68, 24.4, SOFFIT_CONC)
    # Chamfered outer fascia cornices along both bridge edges
    for sz in (-12.35, 12.35):
        mb.add_box(0.0, -0.18, sz, span + 1.6, 0.56, 0.55, CONCRETE)
        mb.add_box(0.0, -0.52, sz * 0.96, span + 1.2, 0.24, 0.45, DARK_CONC)
    # Longitudinal heavy steel I-girders beneath carriageways
    for gz in (-10.8, -6.0, -1.15, 1.15, 6.0, 10.8):
        mb.add_box(0.0, -0.82, gz, span + 0.6, 0.34, 0.44, STEEL_GIRDER)
    # Transverse steel cross-girders every 4m underneath the deck
    for ix in range(-6, 7):
        gx = ix * 4.0
        mb.add_box(gx, -0.78, 0.0, 0.28, 0.32, 23.6, STEEL_GIRDER)

    # -------------------------------------------------------------------------
    # 2. Deep Flared Concrete Abutments, Stepped Wing Walls & Cutwater River Piers
    #    (plunging down to y = -3.85m so they anchor firmly below Dhobi Khola!)
    # -------------------------------------------------------------------------
    pier_bot = -3.85
    pier_top = -0.68
    pier_h = pier_top - pier_bot
    pier_cy = 0.5 * (pier_bot + pier_top)

    for sx_sign in (-1.0, 1.0):
        sx = sx_sign * half_span
        # Main concrete abutment wall + upper bearing seat
        mb.add_box(sx + sx_sign * 0.6, pier_cy, 0.0, 3.2, pier_h, 25.4, DARK_CONC)
        mb.add_box(sx + sx_sign * 0.5, -0.45, 0.0, 3.6, 0.55, 25.8, CONCRETE)
        # Flared concrete retaining wing walls & decorative corner bridge pylons with glowing caps
        for sz_sign in (-1.0, 1.0):
            sz = sz_sign * 12.25
            mb.add_box(sx + sx_sign * 2.2, 0.15, sz + sz_sign * 0.35, 4.4, 2.2, 0.85, CONCRETE)
            mb.add_box(sx + sx_sign * 3.8, -0.45, sz + sz_sign * 0.45, 2.4, 1.4, 0.80, CONC_WARM)
            # Architectural corner gateway pylon
            px = sx + sx_sign * 0.35
            pz = sz + sz_sign * 0.18
            mb.add_box(px, deck_y + 1.05, pz, 1.15, 2.1, 1.15, CONCRETE)
            mb.add_box(px, deck_y + 2.18, pz, 1.32, 0.22, 1.32, ARCH_BLUE)
            mb.add_box(px, deck_y + 2.52, pz, 0.58, 0.46, 0.58, LAMP_GLOW)
            mb.add_box(px, deck_y + 2.82, pz, 0.72, 0.12, 0.72, RAIL_DARK)

        # Steel expansion joint plates at both bridge approaches
        mb.add_box(sx, 0.13, -6.0, 0.42, 0.05, 8.8, SOCKET_DARK)
        mb.add_box(sx, 0.13,  6.0, 0.42, 0.05, 8.8, SOCKET_DARK)

    # Twin hydrodynamic cutwater river piers + hammerhead pier caps in Dhobi Khola
    for px in (-13.0, 13.0):
        # Continuous concrete hammerhead pier cap supporting all longitudinal girders
        mb.add_box(px, -1.02, 0.0, 1.75, 0.58, 23.6, CONCRETE)
        mb.add_box(px, -0.74, 0.0, 1.95, 0.16, 23.8, CONC_WARM)
        # Three sturdy cutwater columns per bent
        for pz in (-8.2, 0.0, 8.2):
            # Main pier shaft
            mb.add_box(px, 0.5 * (pier_bot - 1.25), pz, 1.45, (-1.25 - pier_bot), 3.2, DARK_CONC)
            # Pointed upstream & downstream cutwater noses (45-deg diamond wedges via stepped tapers)
            for nz_sign in (-1.0, 1.0):
                mb.add_box(px, 0.5 * (pier_bot - 1.25), pz + nz_sign * 1.85, 1.05, (-1.25 - pier_bot), 0.75, DARK_CONC)
                mb.add_box(px, 0.5 * (pier_bot - 1.25), pz + nz_sign * 2.35, 0.58, (-1.25 - pier_bot), 0.55, CONC_WARM)
                # Sloped ice/debris breaker cap on cutwater nose
                mb.add_box(px, -1.22, pz + nz_sign * 2.05, 0.96, 0.22, 1.05, CONCRETE)
            # Wet darkened waterline collar band near Dhobi Khola surface (local y ~ -1.7)
            mb.add_box(px, -1.72, pz, 1.54, 0.48, 3.32, (86, 92, 96))

    # -------------------------------------------------------------------------
    # 3. Outer Pedestrian Walkways, Yellow-Black Kerbs & Open See-Through Steel Balustrades
    # -------------------------------------------------------------------------
    curb_segs = 26
    curb_len = span / curb_segs
    for sz_sign in (-1.0, 1.0):
        sz = sz_sign * 11.75
        # Raised concrete pedestrian footpath
        mb.add_box(0.0, deck_y + 0.14, sz, span + 1.8, 0.28, 1.65, CONCRETE)
        # Alternating yellow-and-black Kathmandu safety curb blocks facing roadway
        inner_z = sz - sz_sign * 0.78
        for ci in range(curb_segs):
            cx = -half_span + (ci + 0.5) * curb_len
            ccol = YELLOW_CURB if (ci % 2 == 0) else BLACK_CURB
            mb.add_box(cx, deck_y + 0.18, inner_z, curb_len * 0.98, 0.26, 0.24, ccol)

        # Open see-through architectural steel balustrade along outer river edge!
        outer_z = sz + sz_sign * 0.72
        # Low concrete crash plinth (34cm) so river remains clearly visible above it
        mb.add_box(0.0, deck_y + 0.42, outer_z, span + 1.0, 0.34, 0.28, ARCH_WHITE)
        # Double horizontal steel rails + bright sky-blue top handrail
        mb.add_box(0.0, deck_y + 0.86, outer_z, span + 0.8, 0.06, 0.08, RAIL_DARK)
        mb.add_box(0.0, deck_y + 1.16, outer_z, span + 0.8, 0.06, 0.08, RAIL_DARK)
        mb.add_box(0.0, deck_y + 1.32, outer_z, span + 1.0, 0.11, 0.15, ARCH_BLUE)
        # Crisp vertical steel balustrade stanchions every 1.3m
        n_posts = 40
        for pi in range(n_posts + 1):
            px = -half_span + span * (pi / n_posts)
            is_heavy = (pi % 4 == 0)
            pw = 0.11 if is_heavy else 0.06
            pcol = ARCH_WHITE if is_heavy else RAIL_DARK
            mb.add_box(px, deck_y + 0.92, outer_z, pw, 0.82, pw, pcol)

    # -------------------------------------------------------------------------
    # 4. Central Raised Median Divider + Yellow-Black Safety Chevron Noses
    # -------------------------------------------------------------------------
    mb.add_box(0.0, deck_y + 0.24, 0.0, span - 0.6, 0.48, 2.25, CONCRETE)
    for ci in range(curb_segs):
        cx = -half_span + (ci + 0.5) * curb_len
        ccol = YELLOW_CURB if (ci % 2 == 0) else BLACK_CURB
        mb.add_box(cx, deck_y + 0.22, -1.16, curb_len * 0.98, 0.30, 0.14, ccol)
        mb.add_box(cx, deck_y + 0.22,  1.16, curb_len * 0.98, 0.30, 0.14, ccol)
    # Central crash-cushion noses at both ends
    for sx_sign in (-1.0, 1.0):
        nx = sx_sign * (half_span + 0.25)
        mb.add_box(nx, deck_y + 0.30, 0.0, 1.2, 0.56, 1.55, YELLOW_CURB)
        mb.add_box(nx + sx_sign * 0.45, deck_y + 0.32, 0.0, 0.35, 0.52, 1.15, BLACK_CURB)

    # -------------------------------------------------------------------------
    # 5. Four Smooth 32-Segment Twin-Flange Parabolic Network Arches + Dense Cables
    # -------------------------------------------------------------------------
    arch_z_list = (-10.8, -1.15, 1.15, 10.8)
    arch_segs = 32

    def arch_y(x):
        u = x / half_span
        return deck_y + 0.52 + arch_rise * (1.0 - u * u)

    for az in arch_z_list:
        # Heavy steel tie-girder along deck with white web & blue top/bottom flanges
        mb.add_box(0.0, deck_y + 0.46, az, span + 1.0, 0.58, 0.56, ARCH_BLUE)
        mb.add_box(0.0, deck_y + 0.46, az, span + 0.8, 0.32, 0.62, ARCH_WHITE)

        # Heavy springing gusset blocks at arch-to-deck joints
        for sx_sign in (-1.0, 1.0):
            mb.add_box(sx_sign * (half_span - 0.5), deck_y + 0.95, az, 2.2, 1.15, 0.84, ARCH_BLUE_DK)

        # Smooth 32-segment parabolic steel box rib (crisp white core + vibrant Nepal sky-blue upper flange + subtle night glow strip!)
        pts = []
        for i in range(arch_segs + 1):
            x = -half_span + span * (i / arch_segs)
            pts.append((x, arch_y(x), az))
        for i in range(arch_segs):
            p0, p1 = pts[i], pts[i + 1]
            mb.add_beam(p0, p1, 0.68, ARCH_WHITE)
            mb.add_beam((p0[0], p0[1] + 0.34, az), (p1[0], p1[1] + 0.34, az), 0.32, ARCH_BLUE)
            mb.add_beam((p0[0], p0[1] - 0.30, az), (p1[0], p1[1] - 0.30, az), 0.24, ARCH_BLUE_DK)
            # Architectural night uplight LED ribbon tucked along inner arch soffit!
            if 3 <= i <= arch_segs - 4 and (i % 2 == 0):
                mb.add_beam((p0[0], p0[1] - 0.40, az), (p1[0], p1[1] - 0.40, az), 0.12, ARCH_GLOW)

        # Dense signature crisscrossing inclined NETWORK hanger cables + steel anchor sockets!
        n_hangers = 15
        for k in range(1, n_hangers):
            t_top = k / n_hangers
            x_top = -half_span + span * t_top
            y_top = arch_y(x_top)
            # Upper cable anchor collar on arch soffit
            mb.add_box(x_top, y_top - 0.34, az, 0.30, 0.24, 0.46, SOCKET_DARK)
            for shift in (-5.4, 5.4):
                x_bot = max(-half_span + 1.6, min(half_span - 1.6, x_top + shift))
                mb.add_beam((x_top, y_top - 0.24, az), (x_bot, deck_y + 0.56, az), 0.085, CABLE_STEEL)
                # Lower anchor socket on tie girder
                mb.add_box(x_bot, deck_y + 0.78, az, 0.22, 0.22, 0.34, SOCKET_DARK)

    # -------------------------------------------------------------------------
    # 6. Overhead Portal Struts & Crown X-Bracing (high clearance > 7.6m for buses/trucks!)
    # -------------------------------------------------------------------------
    for pair_z0, pair_z1 in ((-10.8, -1.15), (1.15, 10.8)):
        brace_xs = (-13.5, -9.0, -4.5, 0.0, 4.5, 9.0, 13.5)
        for xb in brace_xs:
            yb = arch_y(xb)
            if yb > 7.5:
                mb.add_beam((xb, yb, pair_z0), (xb, yb, pair_z1), 0.38, ARCH_BLUE)
                mb.add_beam((xb, yb + 0.22, pair_z0), (xb, yb + 0.22, pair_z1), 0.18, ARCH_WHITE)
        for x0, x1 in ((-9.0, -4.5), (-4.5, 0.0), (0.0, 4.5), (4.5, 9.0)):
            y0, y1 = arch_y(x0), arch_y(x1)
            mb.add_beam((x0, y0, pair_z0), (x1, y1, pair_z1), 0.22, ARCH_WHITE)
            mb.add_beam((x0, y0, pair_z1), (x1, y1, pair_z0), 0.22, ARCH_WHITE)
    # Short twin-rib connector struts tying the two inner arches together near crown
    for xb in (-10.0, -5.0, 0.0, 5.0, 10.0):
        yb = arch_y(xb)
        mb.add_beam((xb, yb, -1.15), (xb, yb, 1.15), 0.26, ARCH_BLUE)

    # -------------------------------------------------------------------------
    # 7. Cobra-Head Curved Bridge Streetlamps with Glowing Warm-Gold Emissive Globes!
    # -------------------------------------------------------------------------
    for lx in (-20.0, -10.0, 0.0, 10.0, 20.0):
        for sz_sign in (-1.0, 1.0):
            sz = sz_sign * 12.15
            # Tapered lamp mast + base flange
            mb.add_box(lx, deck_y + 0.42, sz, 0.34, 0.24, 0.34, SOCKET_DARK)
            mb.add_beam((lx, deck_y + 0.45, sz), (lx, deck_y + 6.05, sz), 0.16, RAIL_DARK)
            # Swept cobra-head outreach arm over roadway
            arm_z = sz - sz_sign * 1.45
            mb.add_beam((lx, deck_y + 5.95, sz), (lx, deck_y + 6.38, arm_z), 0.11, RAIL_DARK)
            # Luminaire hood + bright glowing warm-gold LED lens (blooms at night!)
            mb.add_box(lx, deck_y + 6.42, arm_z - sz_sign * 0.18, 0.38, 0.14, 0.72, RAIL_DARK)
            mb.add_box(lx, deck_y + 6.28, arm_z - sz_sign * 0.18, 0.34, 0.16, 0.64, LAMP_GLOW)

    return mb


def build_tia_terminal():
    """
    Tribhuvan International Airport (TIA) Terminal + Iconic ATC Control Tower.
    Signature Newari red-brick facade with white horizontal bands, curved glass concourse,
    entrance departure/arrival canopy, crimson/gold signboard, and 34m white-and-red ATC Tower.
    """
    mb = MeshBuilder()

    BRICK_RED   = (164, 62, 46)
    BRICK_DARK  = (132, 46, 36)
    WHITE_CONC  = (236, 232, 224)
    CREAM_PLAST = (224, 212, 190)
    GLASS_BLUE  = (42, 74, 106)
    GLASS_TINT  = (28, 48, 72)
    ROOF_SLATE  = (96, 86, 82)
    SIGN_CRIMSON= (176, 26, 36)
    GOLD_TRIM   = (238, 196, 56)
    ATC_RED     = (208, 42, 38)
    ATC_WHITE   = (242, 244, 246)
    DARK_STEEL  = (44, 48, 56)

    # 1. Main International Terminal Building (76m x 26m, 14m tall) — Newari Red Brick!
    mb.add_box(0.0, 0.45, 0.0, 82.0, 0.9, 32.0, (176, 172, 164))  # Concrete arrival plinth
    mb.add_box(0.0, 6.8, 0.0, 76.0, 12.2, 24.0, BRICK_RED)

    # White horizontal structural cornice bands (classic TIA architectural signature)
    for y_band in (4.2, 8.6, 12.9):
        mb.add_box(0.0, y_band, 0.0, 77.2, 0.65, 25.0, WHITE_CONC)

    # Recessed glass concourse bays on both city side (+Z) and airside (-Z)
    for bay in range(-5, 6):
        bx = bay * 6.4
        mb.add_box(bx, 6.4, 12.05, 4.6, 3.3, 0.35, GLASS_BLUE)
        mb.add_box(bx, 10.7, 12.05, 4.6, 3.2, 0.35, GLASS_BLUE)
        mb.add_box(bx, 6.4, -12.05, 4.8, 3.4, 0.35, GLASS_BLUE)
        mb.add_box(bx, 10.7, -12.05, 4.8, 3.2, 0.35, GLASS_BLUE)
        # Vertical red-brick pilasters
        mb.add_box(bx + 3.2, 6.8, 12.15, 0.9, 12.2, 0.55, BRICK_DARK)

    # Sloped Nepali pagoda-inspired overhanging roof eaves on central terminal pavilion
    mb.add_box(0.0, 14.0, 0.0, 56.0, 1.4, 26.5, ROOF_SLATE)
    mb.add_box(0.0, 15.3, 0.0, 34.0, 1.5, 18.0, BRICK_DARK)
    mb.add_box(0.0, 16.4, 0.0, 36.8, 0.7, 20.5, ROOF_SLATE)
    mb.add_box(0.0, 17.0, 0.0, 24.0, 0.45, 11.0, GOLD_TRIM)

    # Grand Departure / Arrival Drop-off Canopy (+Z city side)
    mb.add_box(0.0, 5.2, 15.8, 42.0, 0.75, 7.6, WHITE_CONC)
    mb.add_box(0.0, 5.85, 19.4, 42.2, 0.65, 0.45, SIGN_CRIMSON)
    mb.add_box(0.0, 5.85, 19.68, 34.0, 0.30, 0.12, GOLD_TRIM)  # "TRIBHUVAN INTERNATIONAL AIRPORT" lettering bar
    for px in (-18.0, -9.0, 0.0, 9.0, 18.0):
        mb.add_box(px, 2.6, 18.6, 0.75, 5.2, 0.75, WHITE_CONC)
        mb.add_box(px, 0.55, 18.6, 1.05, 0.5, 1.05, BRICK_DARK)

    # Roofline crimson signboard ("TRIBHUVAN INTERNATIONAL AIRPORT")
    mb.add_box(0.0, 14.8, 12.6, 30.0, 2.1, 0.55, SIGN_CRIMSON)
    mb.add_box(0.0, 14.8, 12.92, 26.5, 0.85, 0.14, GOLD_TRIM)

    # Domestic Terminal Wing (east side)
    mb.add_box(50.0, 4.6, 2.0, 24.0, 8.2, 18.0, CREAM_PLAST)
    mb.add_box(50.0, 8.9, 2.0, 25.0, 0.65, 19.0, BRICK_RED)
    for bx in (42.0, 47.0, 52.0, 57.0):
        mb.add_box(bx, 5.4, 11.05, 3.6, 3.2, 0.3, GLASS_BLUE)
        mb.add_box(bx, 5.4, -7.05, 3.6, 3.2, 0.3, GLASS_BLUE)

    # 2. Iconic TIA Air Traffic Control (ATC) Tower (west-airside, 34m tall!)
    tx, tz = -48.0, -8.0
    # Base operations block
    mb.add_box(tx, 3.2, tz, 14.0, 6.4, 14.0, BRICK_RED)
    mb.add_box(tx, 6.5, tz, 14.6, 0.55, 14.6, WHITE_CONC)
    # Tapered white-and-red aviation warning striped shaft
    band_h = 3.2
    for b in range(6):
        y0 = 6.6 + b * band_h
        col = ATC_WHITE if (b % 2 == 0) else ATC_RED
        r0 = 3.4 - b * 0.14
        r1 = 3.4 - (b + 1) * 0.14
        mb.add_cylinder(tx, y0, tz, r0, r1, band_h, 8, col, cap_top=False)
    # Flared octagonal ATC glass control cab
    cab_y = 6.6 + 6 * band_h  # 25.8m
    mb.add_cylinder(tx, cab_y, tz, 2.6, 5.0, 2.2, 8, ATC_WHITE, cap_top=True)
    mb.add_cylinder(tx, cab_y + 2.2, tz, 5.0, 5.5, 3.4, 8, GLASS_TINT, cap_top=False)
    # Observation balcony ring + red/white roof cap
    mb.add_cylinder(tx, cab_y + 5.6, tz, 5.8, 4.2, 1.3, 8, ATC_RED, cap_top=True)
    mb.add_cylinder(tx, cab_y + 6.9, tz, 2.2, 1.8, 1.2, 8, ATC_WHITE, cap_top=True)
    # Airport surveillance radar mast + dish on top
    mb.add_cylinder(tx, cab_y + 8.1, tz, 0.35, 0.25, 2.8, 8, DARK_STEEL, cap_top=True)
    mb.add_box(tx, cab_y + 10.6, tz, 3.8, 1.1, 0.45, ATC_WHITE)

    return mb


def build_nepal_plane():
    """
    Sleek Curved Airbus A320-233 in Nepal Airlines Livery (9N-AKW / Flight RA 230).
    Built with smooth-shaded 28-segment circular lathe fuselage, aerodynamic ogive nose,
    flush 6-pane curved cockpit visor, individual cabin windows, swept airfoil wings with
    canted crimson sharklets, twin circular CFM56-5B turbofans with chrome intake lip &
    spinner cones, smooth swept Nepal-flag tail fin with white sun & moon, and detailed
    deployed tricycle landing gear. Nose faces +Z, length ~37.5m, wingspan ~35.8m.
    """
    mb = MeshBuilder()

    WHITE       = (246, 248, 252)
    PEARL_WHITE = (232, 236, 242)
    BELLY_GREY  = (186, 194, 204)
    WING_TOP    = (224, 228, 234)
    WING_BOT    = (176, 182, 192)
    CHROME      = (206, 212, 222)
    CRIMSON     = (208, 20, 44)
    NEPAL_BLUE  = (16, 56, 142)
    GLASS       = (22, 34, 52)
    GLASS_FRAME = (196, 202, 210)
    ENGINE_DK   = (34, 38, 46)
    EXHAUST_DK  = (72, 76, 86)
    TIRE        = (24, 26, 30)
    STRUT_METAL = (164, 170, 178)

    fy = 3.35  # Fuselage centerline height above ground

    def norm3(x, y, z):
        ln = math.sqrt(x * x + y * y + z * z)
        return (x / ln, y / ln, z / ln) if ln > 1e-7 else (0.0, 1.0, 0.0)

    def add_lathe_z(rings, segs, color_fn, cap_front=False, cap_back=False):
        """Smooth-shaded circular/elliptical loft along Z: rings = [(z, cy, rx, ry), ...]."""
        for ri in range(len(rings) - 1):
            z0, cy0, rx0, ry0 = rings[ri]
            z1, cy1, rx1, ry1 = rings[ri + 1]
            dz = z1 - z0
            dr = ((rx1 + ry1) - (rx0 + ry0)) * 0.5
            # Tangent slope for smooth axial normal tilt
            nz_tilt = -dr / max(abs(dz), 1e-4)
            zm = 0.5 * (z0 + z1)
            for si in range(segs):
                a0 = 2.0 * math.pi * si / segs
                a1 = 2.0 * math.pi * (si + 1) / segs
                am = 0.5 * (a0 + a1)
                c0, s0 = math.cos(a0), math.sin(a0)
                c1, s1 = math.cos(a1), math.sin(a1)
                p0 = (rx0 * c0, cy0 + ry0 * s0, z0)
                p1 = (rx0 * c1, cy0 + ry0 * s1, z0)
                p2 = (rx1 * c1, cy1 + ry1 * s1, z1)
                p3 = (rx1 * c0, cy1 + ry1 * s0, z1)
                n0 = norm3(c0, s0, nz_tilt)
                n1 = norm3(c1, s1, nz_tilt)
                col = color_fn(zm, am, math.sin(am), math.cos(am))
                # Outward winding for increasing z0 < z1
                mb.add_quad_smooth(p0, p3, p2, p1, n0, n0, n1, n1, col)
        if cap_front:
            zf, cyf, rxf, ryf = rings[-1]
            cf = (0.0, cyf, zf)
            col_f = color_fn(zf, 0.0, 0.0, 1.0)
            for si in range(segs):
                a0 = 2.0 * math.pi * si / segs
                a1 = 2.0 * math.pi * (si + 1) / segs
                p0 = (rxf * math.cos(a0), cyf + ryf * math.sin(a0), zf)
                p1 = (rxf * math.cos(a1), cyf + ryf * math.sin(a1), zf)
                mb.add_tri(cf, p0, p1, col_f, (0.0, 0.0, 1.0))
        if cap_back:
            zb, cyb, rxb, ryb = rings[0]
            cb = (0.0, cyb, zb)
            col_b = color_fn(zb, 0.0, 0.0, 1.0)
            for si in range(segs):
                a0 = 2.0 * math.pi * si / segs
                a1 = 2.0 * math.pi * (si + 1) / segs
                p0 = (rxb * math.cos(a0), cyb + ryb * math.sin(a0), zb)
                p1 = (rxb * math.cos(a1), cyb + ryb * math.sin(a1), zb)
                mb.add_tri(cb, p1, p0, col_b, (0.0, 0.0, -1.0))

    # 1. Smooth 28-segment Airbus A320 Fuselage (z = -18.8 .. +18.6, diameter = 3.96m)
    fuselage_rings = [
        (-18.8, fy + 1.05, 0.24, 0.24),  # APU exhaust tail tip
        (-17.8, fy + 0.96, 0.52, 0.56),
        (-16.2, fy + 0.80, 0.92, 1.02),
        (-14.2, fy + 0.56, 1.36, 1.48),
        (-11.8, fy + 0.26, 1.76, 1.88),
        (-9.2,  fy + 0.05, 1.96, 2.04),
        (-6.0,  fy,        1.98, 2.06),
        ( 0.0,  fy,        1.98, 2.06),
        ( 6.0,  fy,        1.98, 2.06),
        (11.6,  fy,        1.98, 2.06),  # Forward cabin end
        (13.2,  fy - 0.06, 1.90, 1.94),
        (14.5,  fy - 0.16, 1.72, 1.74),  # Cockpit window crown
        (15.7,  fy - 0.30, 1.44, 1.40),
        (16.8,  fy - 0.44, 1.08, 1.02),
        (17.7,  fy - 0.56, 0.68, 0.64),
        (18.3,  fy - 0.62, 0.32, 0.30),
        (18.6,  fy - 0.65, 0.06, 0.06),  # Smooth nose tip
    ]

    def fuselage_color(z, ang, sin_a, cos_a):
        # Nose radome subtle accent
        if z > 17.5:
            return PEARL_WHITE
        # Flush 6-pane curved dark Airbus cockpit visor wrapping around upper forward nose
        if 14.3 <= z <= 16.05 and 0.18 <= sin_a <= 0.64 and abs(cos_a) < 0.92:
            # Crisp thin center & side windshield pillars
            if abs(cos_a) < 0.07 or (0.44 < abs(cos_a) < 0.50):
                return GLASS_FRAME
            return GLASS
        # Tail cone royal-blue / crimson Nepal Airlines wrap sweep
        if z < -12.6 and sin_a > -0.25:
            return CRIMSON if sin_a > 0.20 else NEPAL_BLUE
        # Iconic Nepal Airlines dual crimson-red & royal-blue cheatline stripes along both sides
        if -12.8 <= z <= 14.4:
            if -0.26 <= sin_a <= -0.06:
                return CRIMSON
            if -0.40 <= sin_a < -0.26:
                return NEPAL_BLUE
        # Clean silver-grey lower belly fairing
        if sin_a < -0.40:
            return BELLY_GREY
        return WHITE

    add_lathe_z(fuselage_rings, 28, fuselage_color, cap_front=True, cap_back=True)

    # Individual passenger cabin porthole windows + L1/L2 cabin doors along both fuselage sides
    for side in (-1.0, 1.0):
        # 26 crisp dark cabin windows per side (real A320 spacing)
        for wi in range(26):
            wz = -9.6 + wi * 0.84
            if 0.6 < wz < 2.2:
                continue  # Overwing door gap
            mb.add_box(side * 1.94, fy + 0.44, wz, 0.10, 0.34, 0.24, GLASS)
        # Forward & rear cabin doors + overwing emergency exit outlines
        for dz in (12.2, -10.4):
            mb.add_box(side * 1.93, fy + 0.12, dz, 0.10, 1.55, 0.78, PEARL_WHITE)
            mb.add_box(side * 1.95, fy + 0.45, dz, 0.08, 0.26, 0.22, GLASS)
        mb.add_box(side * 1.94, fy + 0.30, 1.4, 0.10, 0.95, 0.56, PEARL_WHITE)
        mb.add_box(side * 1.96, fy + 0.46, 1.4, 0.08, 0.24, 0.20, GLASS)

    # Belly wing-box aerodynamic fairing + dorsal VHF antennas + red anti-collision beacon
    mb.add_box(0.0, fy - 1.62, 0.2, 4.1, 1.05, 9.2, BELLY_GREY)
    mb.add_box(0.0, fy + 2.26, 4.8, 0.08, 0.52, 0.45, WHITE)
    mb.add_box(0.0, fy + 2.22, -4.5, 0.08, 0.44, 0.38, WHITE)
    mb.add_box(0.0, fy + 2.12, 1.2, 0.22, 0.18, 0.28, CRIMSON)

    # 2. Smooth Lofted Swept Airfoil Wings (wingspan = 35.8m, 25 deg sweep, +5 deg dihedral!)
    def add_lofted_surface(sections, col_top, col_bot, col_lead=None):
        """
        sections: list of (x, y, z_le, z_te, thick) from root to tip.
        Builds a smooth airfoil-like 6-station loop lofted across sections.
        """
        # Normalized airfoil profile (u along chord 0=LE..1=TE, v thickness factor)
        prof = [
            (0.00,  0.00),
            (0.18,  0.52),
            (0.45,  0.48),
            (1.00,  0.00),
            (0.45, -0.28),
            (0.18, -0.34),
        ]
        n_p = len(prof)
        for si in range(len(sections) - 1):
            x0, y0, le0, te0, th0 = sections[si]
            x1, y1, le1, te1, th1 = sections[si + 1]
            c0 = le0 - te0
            c1 = le1 - te1
            for pi in range(n_p):
                u_a, v_a = prof[pi]
                u_b, v_b = prof[(pi + 1) % n_p]
                pa0 = (x0, y0 + v_a * th0, le0 - u_a * c0)
                pb0 = (x0, y0 + v_b * th0, le0 - u_b * c0)
                pb1 = (x1, y1 + v_b * th1, le1 - u_b * c1)
                pa1 = (x1, y1 + v_a * th1, le1 - u_a * c1)
                col = col_top if (v_a + v_b) >= 0.0 else col_bot
                if col_lead is not None and pi in (0, 5):
                    col = col_lead
                if x1 >= x0:
                    mb.add_quad(pa0, pa1, pb1, pb0, col)
                else:
                    mb.add_quad(pa0, pb0, pb1, pa1, col)

    for side in (-1.0, 1.0):
        wing_secs = [
            (side * 1.75, fy - 0.95,  4.4, -2.2, 0.95),
            (side * 5.60, fy - 0.62,  3.1, -2.3, 0.72),
            (side * 11.2, fy - 0.10,  0.7, -3.1, 0.46),
            (side * 16.4, fy + 0.40, -1.6, -3.7, 0.28),
            (side * 17.6, fy + 0.56, -2.2, -3.8, 0.20),
        ]
        add_lofted_surface(wing_secs, WING_TOP, WING_BOT, CHROME)

        # Canted Airbus Sharklet Wingtip (curved upward crimson-and-blue blended winglet!)
        tip_x, tip_y = side * 17.6, fy + 0.56
        sk0 = (tip_x, tip_y, -2.2, -3.8)
        sk1 = (tip_x + side * 0.42, tip_y + 1.15, -2.75, -4.05)
        sk2 = (tip_x + side * 0.72, tip_y + 2.35, -3.45, -4.25)
        for (a, b, col) in ((sk0, sk1, NEPAL_BLUE), (sk1, sk2, CRIMSON)):
            x0, y0, le0, te0 = a
            x1, y1, le1, te1 = b
            t = 0.09
            for off in (-t, t):
                p0 = (x0 + off, y0, le0)
                p1 = (x0 + off, y0, te0)
                p2 = (x1 + off, y1, te1)
                p3 = (x1 + off, y1, le1)
                if off > 0:
                    mb.add_quad(p0, p1, p2, p3, col)
                else:
                    mb.add_quad(p0, p3, p2, p1, col)
            # Leading & trailing cap of sharklet
            mb.add_quad((x0 - t, y0, le0), (x0 + t, y0, le0), (x1 + t, y1, le1), (x1 - t, y1, le1), col)
            mb.add_quad((x0 + t, y0, te0), (x0 - t, y0, te0), (x1 - t, y1, te1), (x1 + t, y1, te1), col)

        # 3 Flap track fairing canoes under each wing (authentic A320 detail!)
        for ffx, ffy, ffz in (
            (side * 4.2, fy - 1.05, -2.2),
            (side * 8.4, fy - 0.62, -2.7),
            (side * 12.2, fy - 0.24, -3.2),
        ):
            mb.add_box(ffx, ffy, ffz, 0.28, 0.28, 2.2, PEARL_WHITE)

        # 3. Twin Smooth Circular CFM56-5B Underwing Turbofan Engines!
        ex = side * 5.75
        ey = fy - 1.88
        eng_rings = [
            (-0.95, ey, 0.62, 0.62),  # Exhaust core cone rear
            (-0.25, ey, 0.88, 0.88),  # Bypass nozzle
            ( 0.55, ey, 1.08, 1.08),
            ( 1.85, ey, 1.14, 1.14),  # Main fan cowling
            ( 3.15, ey, 1.12, 1.12),
            ( 3.65, ey, 1.04, 1.04),  # Chrome intake lip
            ( 3.72, ey, 0.92, 0.92),  # Inner intake barrel
            ( 2.85, ey, 0.90, 0.90),  # Recessed fan face depth
        ]

        def add_engine_lathe(cx, rings, segs):
            for ri in range(len(rings) - 1):
                z0, cy0, rx0, ry0 = rings[ri]
                z1, cy1, rx1, ry1 = rings[ri + 1]
                zm = 0.5 * (z0 + z1)
                if ri == 0:
                    col = EXHAUST_DK
                elif ri == 5:
                    col = CHROME
                elif ri >= 6:
                    col = ENGINE_DK
                else:
                    col = WHITE
                for si in range(segs):
                    a0 = 2.0 * math.pi * si / segs
                    a1 = 2.0 * math.pi * (si + 1) / segs
                    c0, s0 = math.cos(a0), math.sin(a0)
                    c1, s1 = math.cos(a1), math.sin(a1)
                    p0 = (cx + rx0 * c0, cy0 + ry0 * s0, z0)
                    p1 = (cx + rx0 * c1, cy0 + ry0 * s1, z0)
                    p2 = (cx + rx1 * c1, cy1 + ry1 * s1, z1)
                    p3 = (cx + rx1 * c0, cy1 + ry1 * s0, z1)
                    n0 = norm3(c0, s0, 0.0)
                    n1 = norm3(c1, s1, 0.0)
                    if ri >= 6:
                        mb.add_quad_smooth(p0, p1, p2, p3, (-n0[0], -n0[1], 0), (-n1[0], -n1[1], 0), (-n1[0], -n1[1], 0), (-n0[0], -n0[1], 0), col)
                    else:
                        mb.add_quad_smooth(p0, p3, p2, p1, n0, n0, n1, n1, col)
            # Dark fan face disc + central white spinner cone!
            zf, cyf = 2.88, ey
            for si in range(segs):
                a0 = 2.0 * math.pi * si / segs
                a1 = 2.0 * math.pi * (si + 1) / segs
                p0 = (cx + 0.90 * math.cos(a0), cyf + 0.90 * math.sin(a0), zf)
                p1 = (cx + 0.90 * math.cos(a1), cyf + 0.90 * math.sin(a1), zf)
                mb.add_tri((cx, cyf, zf), p0, p1, ENGINE_DK, (0, 0, 1))
                # White spinner cone
                sp0 = (cx + 0.24 * math.cos(a0), cyf + 0.24 * math.sin(a0), zf + 0.02)
                sp1 = (cx + 0.24 * math.cos(a1), cyf + 0.24 * math.sin(a1), zf + 0.02)
                mb.add_tri((cx, cyf, zf + 0.44), sp0, sp1, WHITE)
            # Exhaust tail cone
            for si in range(segs):
                a0 = 2.0 * math.pi * si / segs
                a1 = 2.0 * math.pi * (si + 1) / segs
                ep0 = (cx + 0.48 * math.cos(a0), cyf + 0.48 * math.sin(a0), -0.95)
                ep1 = (cx + 0.48 * math.cos(a1), cyf + 0.48 * math.sin(a1), -0.95)
                mb.add_tri((cx, cyf, -1.65), ep1, ep0, EXHAUST_DK)

        add_engine_lathe(ex, eng_rings, 24)
        # Aerodynamic wing-to-engine pylon
        mb.add_box(ex, fy - 0.92, 1.55, 0.42, 0.92, 3.6, PEARL_WHITE)

    # 4. Smooth Swept Vertical Tail Stabilizer (Iconic Nepal Airlines Royal-Blue + Crimson + White Sun/Moon!)
    tail_strips = [
        (fy + 1.45, -10.8, -16.8, 0.34, NEPAL_BLUE),
        (fy + 2.55, -11.9, -17.1, 0.30, NEPAL_BLUE),
        (fy + 3.70, -13.0, -17.4, 0.26, CRIMSON),
        (fy + 5.10, -14.4, -17.8, 0.21, CRIMSON),
        (fy + 6.50, -15.7, -18.2, 0.16, CRIMSON),
        (fy + 7.75, -16.8, -18.5, 0.11, CRIMSON),
    ]
    for ti in range(len(tail_strips) - 1):
        y0, le0, te0, w0, col = tail_strips[ti]
        y1, le1, te1, w1, _ = tail_strips[ti + 1]
        # +X side
        mb.add_quad((w0, y0, le0), (w0, y0, te0), (w1, y1, te1), (w1, y1, le1), col)
        # -X side
        mb.add_quad((-w0, y0, te0), (-w0, y0, le0), (-w1, y1, le1), (-w1, y1, te1), col)
        # Leading edge & trailing edge
        mb.add_quad((-w0, y0, le0), (w0, y0, le0), (w1, y1, le1), (-w1, y1, le1), col)
        mb.add_quad((w0, y0, te0), (-w0, y0, te0), (-w1, y1, te1), (w1, y1, te1), col)
    # Tail tip cap
    yt, let, tet, wt, colt = tail_strips[-1]
    mb.add_quad((-wt, yt, let), (wt, yt, let), (wt, yt, tet), (-wt, yt, tet), colt)

    # White stylized Nepal Airlines Crescent Moon & Sun Emblem on both sides of the crimson tail fin!
    for side in (-1.0, 1.0):
        # Upper white crescent/emblem bar + lower white sun emblem
        mb.add_box(side * 0.24, fy + 5.55, -16.2, 0.08, 0.65, 1.15, WHITE)
        mb.add_box(side * 0.25, fy + 4.35, -15.3, 0.08, 0.85, 0.85, WHITE)
        mb.add_box(side * 0.27, fy + 3.45, -14.6, 0.07, 0.45, 2.85, NEPAL_BLUE)

    # 5. Smooth Swept Horizontal Tailplanes (span = 12.6m)
    for side in (-1.0, 1.0):
        htail_secs = [
            (side * 0.65, fy + 1.05, -14.2, -17.5, 0.32),
            (side * 3.60, fy + 1.30, -15.4, -17.9, 0.22),
            (side * 6.30, fy + 1.52, -16.6, -18.2, 0.14),
        ]
        add_lofted_surface(htail_secs, WING_TOP, WING_BOT, CHROME)

    # 6. Detailed Deployed Tricycle Landing Gear (grounded cleanly at y = 0!)
    # Nose gear strut + torque link + open gear bay doors + twin nose tires
    mb.add_cylinder(0.0, 0.46, 13.4, 0.14, 0.18, 1.75, 10, STRUT_METAL)
    mb.add_box(0.0, 1.72, 13.4, 0.95, 0.45, 0.12, BELLY_GREY)
    for nw in (-0.28, 0.28):
        mb.add_wheel(nw, 0.44, 13.4, 0.44, 0.22, TIRE, CHROME)
    # Main landing gear struts + side braces + open belly doors + dual heavy bogie wheels
    for side in (-1.0, 1.0):
        mx = side * 3.85
        mb.add_cylinder(mx, 0.64, -0.75, 0.18, 0.22, 2.05, 10, STRUT_METAL)
        mb.add_beam((mx, 1.15, -0.75), (side * 1.9, 2.35, -0.75), 0.14, STRUT_METAL)
        mb.add_box(side * 2.6, 1.65, -0.75, 0.12, 1.15, 1.45, BELLY_GREY)
        for mw in (-0.36, 0.36):
            mb.add_wheel(mx + mw, 0.62, -0.75, 0.62, 0.32, TIRE, CHROME)

    return mb


def build_kalanki_underpass():
    """
    Nepal's First Highway Underpass at Kalanki Chowk!
    Local Z runs along the N-S Ring Road (-38..+38); Local X carries the overhead E-W Tribhuvan Hwy / Kalanki Chowk deck.
    Features sloped concrete retaining walls flanking the Ring Road, wide 28m overhead concrete bridge deck,
    guardrails, iconic blue/green overhead portal gantries, and yellow-black tunnel chevrons.
    """
    mb = MeshBuilder()

    WALL_CONC   = (196, 194, 188)
    WALL_TILE   = (224, 224, 220)
    DECK_ASPH   = (76, 78, 84)
    DECK_EDGE   = (216, 214, 208)
    GANTRY_BLUE = (24, 92, 168)
    SIGN_GREEN  = (26, 128, 64)
    SIGN_WHITE  = (244, 246, 248)
    YELLOW_CURB = (238, 194, 42)
    BLACK_CURB  = (32, 34, 38)
    STEEL_DARK  = (56, 62, 70)
    LIGHT_WARM  = (255, 232, 162)

    half_w = 10.6   # 21.2m clear width between retaining walls for Ring Road dual carriageway
    deck_y = 6.2    # High overhead clearance for buses & trucks
    deck_len_z = 26.0  # Overhead E-W crossing width along Z (-13..+13)
    deck_span_x = 46.0 # E-W overpass bridge width (-23..+23)

    # 1. Sloped Retaining Wing Walls flanking N-S Ring Road (z = -38..+38), anchored -2.8m into sloped terrain
    base_skirt = 2.8
    for side in (-1.0, 1.0):
        wx = side * (half_w + 0.65)
        # Central tunnel portal walls under bridge deck
        mb.add_box(wx, (deck_y + 0.4 - base_skirt) * 0.5, 0.0, 1.35, deck_y + 0.4 + base_skirt, deck_len_z + 2.0, WALL_TILE)
        # Safety kerb at bottom of tunnel walls (alternating yellow/black)
        for kz in range(-12, 13, 3):
            kc = YELLOW_CURB if ((kz // 3) % 2 == 0) else BLACK_CURB
            mb.add_box(side * (half_w - 0.15), 0.35, kz, 0.45, 0.70, 2.8, kc)
        # Smooth sloped approach retaining walls tapering down from deck height to street level
        for end_s in (-1.0, 1.0):
            steps = 14
            seg_len = 25.0 / steps
            for st in range(steps):
                t = (st + 0.5) / steps
                h = deck_y * (1.0 - t * 0.84)
                z_pos = end_s * (deck_len_z * 0.5 + 1.0 + t * 25.0)
                total_h = h + base_skirt
                mb.add_box(wx, (h - base_skirt) * 0.5, z_pos, 1.15, total_h, seg_len + 0.12, WALL_CONC)
                mb.add_box(wx, h + 0.52, z_pos, 0.16, 0.96, seg_len + 0.08, STEEL_DARK)

    # 2. Central Dividing Pillar Row inside the Underpass (anchored -2.2m into terrain)
    for pz in (-9.5, -3.2, 3.2, 9.5):
        mb.add_box(0.0, (deck_y - 2.2) * 0.5, pz, 1.25, deck_y + 2.2, 1.8, WALL_CONC)
        mb.add_box(0.0, 0.45, pz, 1.45, 0.90, 2.0, YELLOW_CURB)

    # 3. Wide Overhead E-W Kalanki Chowk Bridge Deck (x: -23..+23, z: -13..+13)
    mb.add_box(0.0, deck_y + 0.45, 0.0, deck_span_x, 0.90, deck_len_z, DECK_EDGE)
    mb.add_box(0.0, deck_y + 0.92, 0.0, deck_span_x - 0.4, 0.10, deck_len_z - 1.6, DECK_ASPH)
    # Overhead bridge concrete parapets + steel guardrails + white lane stripes
    for sz in (-deck_len_z * 0.5 + 0.35, deck_len_z * 0.5 - 0.35):
        mb.add_box(0.0, deck_y + 1.35, sz, deck_span_x, 0.95, 0.45, DECK_EDGE)
        mb.add_box(0.0, deck_y + 1.98, sz, deck_span_x, 0.12, 0.14, GANTRY_BLUE)
    # Yellow dashed centerline on upper E-W deck
    for dx in range(-18, 20, 6):
        mb.add_box(dx, deck_y + 0.99, 0.0, 3.0, 0.04, 0.25, YELLOW_CURB)

    # 4. Iconic Blue/Green Highway Portal Gantries at both Underpass Entrances (z = +-13.8)
    for end_s in (-1.0, 1.0):
        gz = end_s * (deck_len_z * 0.5 + 0.45)
        mb.add_box(0.0, deck_y + 0.42, gz, half_w * 2.15, 0.85, 0.45, GANTRY_BLUE)
        # Green Nepali highway direction signboards above both lanes
        for sx in (-5.4, 5.4):
            mb.add_box(sx, deck_y + 1.95, gz + end_s * 0.18, 8.2, 2.1, 0.28, SIGN_GREEN)
            mb.add_box(sx, deck_y + 2.20, gz + end_s * 0.34, 6.4, 0.36, 0.08, SIGN_WHITE)
            mb.add_box(sx, deck_y + 1.55, gz + end_s * 0.34, 4.8, 0.28, 0.08, YELLOW_CURB)
        # Overhead streetlamps on bridge deck
        for lx in (-12.0, 0.0, 12.0):
            mb.add_box(lx, deck_y + 4.0, gz, 0.16, 4.8, 0.16, STEEL_DARK)

    # Tunnel ceiling LED light strips underneath
    for lx in (-5.4, 5.4):
        for lz in (-8.0, 0.0, 8.0):
            mb.add_box(lx, deck_y - 0.05, lz, 0.45, 0.14, 3.2, LIGHT_WARM)

    return mb


def build_nepal_police_van():
    """
    Authentic Nepal Police Pickup Patrol Van (Mahindra Bolero / Tata Xenon blue-and-white patrol pickup):
    - Crisp white & Nepal Police deep navy-blue two-tone body
    - Front black bullbar, round headlights, grille & bumper
    - Open rear patrol bed with blue metal canopy frame, side wire-mesh cage bars & wooden benches
    - Flashing red & blue roof lightbar + whip antenna
    Front faces +Z, length ~4.9m, width ~1.95m, height ~2.12m.
    """
    mb = MeshBuilder()

    POLICE_BLUE = (22, 56, 132)
    POLICE_DARK = (16, 38, 92)
    BODY_WHITE  = (242, 244, 248)
    GLASS       = (26, 38, 54)
    BULLBAR_BLK = (26, 28, 32)
    CHROME      = (204, 210, 218)
    HEADLIGHT   = (252, 246, 216)
    TAILLIGHT   = (216, 32, 32)
    SIREN_RED   = (242, 32, 36)
    SIREN_BLUE  = (32, 118, 252)
    BENCH_WOOD  = (124, 82, 48)
    TIRE        = (24, 26, 30)
    RIM         = (176, 182, 190)

    # Chassis & underbody
    mb.add_box(0.0, 0.46, 0.0, 1.72, 0.24, 4.45, BULLBAR_BLK)

    # Front Hood (white with Nepal Police blue lower fenders & side stripe)
    mb.add_box(0.0, 0.96, 1.62, 1.86, 0.68, 1.48, BODY_WHITE)
    mb.add_box(0.0, 0.66, 1.62, 1.92, 0.26, 1.46, POLICE_BLUE)
    # Front Grille + Headlights + Heavy Black Bullbar
    mb.add_box(0.0, 0.95, 2.38, 1.24, 0.42, 0.10, BULLBAR_BLK)
    for sx in (-0.70, 0.70):
        mb.add_box(sx, 0.96, 2.38, 0.34, 0.28, 0.10, HEADLIGHT)
    mb.add_box(0.0, 0.56, 2.46, 1.96, 0.24, 0.24, BULLBAR_BLK)
    mb.add_box(0.0, 1.04, 2.52, 1.56, 0.08, 0.08, BULLBAR_BLK)
    for sx in (-0.55, 0.55):
        mb.add_box(sx, 0.80, 2.52, 0.08, 0.50, 0.08, BULLBAR_BLK)

    # Double-Cab Front Cabin (z = 0.05..0.95)
    mb.add_box(0.0, 0.96, 0.48, 1.88, 0.68, 1.10, BODY_WHITE)
    mb.add_box(0.0, 0.84, 0.48, 1.92, 0.22, 1.12, POLICE_BLUE)  # Iconic blue police belt stripe!
    mb.add_box(0.0, 1.54, 0.40, 1.78, 0.58, 1.02, BODY_WHITE)
    mb.add_box(0.0, 1.86, 0.40, 1.74, 0.12, 1.04, POLICE_BLUE)  # Blue roof trim
    # Windshield & side cab windows
    mb.add_box(0.0, 1.52, 0.93, 1.56, 0.48, 0.08, GLASS)
    mb.add_box(0.0, 1.52, -0.12, 1.50, 0.42, 0.08, GLASS)
    for sx in (-0.90, 0.90):
        mb.add_box(sx, 1.52, 0.42, 0.06, 0.44, 0.82, GLASS)
        # Side mirrors
        mb.add_box(sx * 1.12, 1.38, 0.85, 0.14, 0.22, 0.10, BULLBAR_BLK)

    # Iconic Roof Police Lightbar (Red left, White center, Blue right!)
    mb.add_box(0.0, 1.98, 0.52, 1.36, 0.16, 0.26, BODY_WHITE)
    mb.add_box(-0.44, 1.98, 0.52, 0.46, 0.18, 0.28, SIREN_RED)
    mb.add_box(0.44, 1.98, 0.52, 0.46, 0.18, 0.28, SIREN_BLUE)
    # Police radio whip antenna
    mb.add_box(0.76, 2.38, 0.12, 0.04, 1.05, 0.04, CHROME)

    # Rear Pickup Patrol Bed (z = -2.35..-0.10) — signature Nepal Police caged troop pickup!
    mb.add_box(0.0, 0.62, -1.24, 1.88, 0.16, 2.25, BULLBAR_BLK)  # Bed floor
    for sx in (-0.90, 0.90):
        mb.add_box(sx, 0.96, -1.24, 0.12, 0.68, 2.25, POLICE_BLUE)  # Deep police-blue bed sides
        mb.add_box(sx * 1.02, 0.98, -1.24, 0.04, 0.16, 2.10, BODY_WHITE)  # White "NEPAL POLICE" stripe!
        # Interior side wooden patrol benches
        mb.add_box(sx * 0.70, 0.92, -1.24, 0.30, 0.08, 2.05, BENCH_WOOD)
    # Rear tailgate + step + taillights
    mb.add_box(0.0, 0.88, -2.36, 1.88, 0.52, 0.12, POLICE_BLUE)
    mb.add_box(0.0, 0.50, -2.44, 1.92, 0.18, 0.18, BULLBAR_BLK)
    for sx in (-0.78, 0.78):
        mb.add_box(sx, 0.94, -2.43, 0.22, 0.30, 0.06, TAILLIGHT)

    # Iconic Rear Tubular Blue Canopy Frame + Side Mesh Cage Bars (open back!)
    mb.add_box(0.0, 1.94, -1.24, 1.80, 0.12, 2.22, POLICE_DARK)  # Tarpaulin/metal top roof
    for sx in (-0.86, 0.86):
        # Corner & mid steel hoops
        for pz in (-2.28, -1.24, -0.22):
            mb.add_box(sx, 1.60, pz, 0.07, 0.68, 0.07, POLICE_DARK)
        # Side horizontal cage rails
        mb.add_box(sx, 1.56, -1.24, 0.05, 0.06, 2.12, CHROME)
        mb.add_box(sx, 1.76, -1.24, 0.05, 0.06, 2.12, CHROME)

    # 4 Rugged Off-Road Wheels
    for sx in (-0.88, 0.88):
        for sz in (-1.45, 1.50):
            mb.add_wheel(sx, 0.42, sz, 0.42, 0.28, TIRE, RIM)

    return mb


def build_kathmandu_bus(body_upper, body_lower, stripe1, stripe2, roof_col,
                        length=9.6, width=2.48, height=3.18, has_roof_rack=False):
    """
    Shared sculpted Kathmandu City Bus builder with authentic Nepali proportions & liveries.
    Front faces +Z. Grounded at y = 0.
    """
    mb = MeshBuilder()

    GLASS       = (26, 38, 52)
    DARK_TRIM   = (28, 30, 34)
    TIRE        = (22, 24, 28)
    RIM         = (184, 190, 196)
    HEADLIGHT   = (252, 246, 212)
    TAILLIGHT   = (216, 32, 32)
    DEST_BOARD  = (248, 206, 56)
    CHROME      = (204, 210, 216)

    hl = length * 0.5
    hw = width * 0.5

    # Underbody chassis skirt
    mb.add_box(0.0, 0.44, 0.0, width - 0.14, 0.24, length - 0.3, DARK_TRIM)

    # Lower body panel (0.50..1.52)
    mb.add_box(0.0, 1.02, 0.0, width, 1.04, length, body_lower)
    # Upper window belt & roofline body (1.52..height)
    mb.add_box(0.0, 2.34, 0.0, width - 0.04, 1.62, length - 0.08, body_upper)
    # Roof cap + AC pod
    mb.add_box(0.0, height + 0.06, 0.0, width - 0.20, 0.16, length - 0.4, roof_col)
    mb.add_box(0.0, height + 0.26, 0.6, 1.45, 0.28, 3.1, roof_col)

    # Iconic Dual Horizontal Livery Stripes wrapping sides & rear!
    mb.add_box(0.0, 1.46, 0.0, width + 0.04, 0.22, length + 0.02, stripe1)
    mb.add_box(0.0, 1.20, 0.0, width + 0.04, 0.16, length + 0.02, stripe2)

    # Panoramic Front Windshield + Yellow Nepali Route Destination Board + Grille + Headlights
    mb.add_box(0.0, 2.18, hl + 0.01, width - 0.26, 1.18, 0.08, GLASS)
    mb.add_box(0.0, 2.94, hl + 0.02, width - 0.62, 0.26, 0.08, DEST_BOARD)
    mb.add_box(0.0, 0.98, hl + 0.03, width - 0.85, 0.38, 0.08, DARK_TRIM)
    mb.add_box(0.0, 0.58, hl + 0.08, width + 0.04, 0.26, 0.18, DARK_TRIM)
    for sx in (-hw + 0.34, hw - 0.34):
        mb.add_box(sx, 0.96, hl + 0.04, 0.34, 0.24, 0.06, HEADLIGHT)
        # Side mirrors
        mb.add_box(sx * 1.18, 2.28, hl - 0.22, 0.14, 0.42, 0.12, DARK_TRIM)

    # Rear Window + Bumper + Taillights
    mb.add_box(0.0, 2.24, -hl - 0.01, width - 0.46, 0.98, 0.08, GLASS)
    mb.add_box(0.0, 0.58, -hl - 0.08, width + 0.04, 0.26, 0.18, DARK_TRIM)
    for sx in (-hw + 0.32, hw - 0.32):
        mb.add_box(sx, 0.98, -hl - 0.04, 0.28, 0.34, 0.06, TAILLIGHT)

    # Side Passenger Windows (6 bays on each side) + Front Entry Door on Left (-X for LHD)
    n_win = 6
    win_span = length - 1.3
    bay_len = win_span / n_win
    for side in (-1.0, 1.0):
        for w in range(n_win):
            wz = -win_span * 0.5 + (w + 0.5) * bay_len
            mb.add_box(side * (hw + 0.01), 2.24, wz, 0.06, 1.05, bay_len - 0.22, GLASS)
    # Front passenger door frame
    mb.add_box(hw + 0.02, 1.64, hl - 1.15, 0.06, 2.15, 1.05, DARK_TRIM)

    # Optional classic Kathmandu Roof Luggage Rack (for Nepal Yatayat!)
    if has_roof_rack:
        rack_y = height + 0.24
        for sx in (-hw + 0.24, hw - 0.24):
            mb.add_box(sx, rack_y, -0.4, 0.06, 0.06, length - 1.8, CHROME)
            for rz in (-3.2, -1.6, 0.0, 1.6, 2.8):
                mb.add_box(sx, height + 0.12, rz, 0.06, 0.24, 0.06, CHROME)
        mb.add_box(0.0, rack_y, -length * 0.5 + 0.9, width - 0.48, 0.06, 0.06, CHROME)

    # Wheels (front + rear axle)
    for sx in (-hw + 0.18, hw - 0.18):
        for sz in (-hl + 2.35, hl - 2.05):
            mb.add_wheel(sx, 0.50, sz, 0.50, 0.32, TIRE, RIM)

    return mb


def build_sansad_guard_booth():
    """
    Sansad Bhawan / BICC South Gate APF Security Sentry Cabin + Red-and-White Drop Barrier.
    """
    mb = MeshBuilder()

    WHITE   = (238, 236, 230)
    CRIMSON = (168, 28, 40)
    OLIVE   = (58, 74, 52)
    GLASS   = (34, 52, 68)
    DARK    = (36, 40, 46)
    RED     = (216, 36, 40)

    # Security sentry booth at local (-1.5, 0)
    mb.add_box(0.0, 0.12, 0.0, 2.2, 0.24, 2.2, (150, 148, 144))
    mb.add_box(0.0, 1.25, 0.0, 1.85, 2.10, 1.85, WHITE)
    mb.add_box(0.0, 0.62, 0.0, 1.90, 0.85, 1.90, OLIVE)
    # Observation windows on 3 sides
    mb.add_box(0.0, 1.68, 0.94, 1.35, 0.78, 0.06, GLASS)
    mb.add_box(0.94, 1.68, 0.0, 0.06, 0.78, 1.35, GLASS)
    mb.add_box(-0.94, 1.68, 0.0, 0.06, 0.78, 1.35, GLASS)
    # Pitched crimson Nepali security roof
    mb.add_box(0.0, 2.42, 0.0, 2.35, 0.22, 2.35, CRIMSON)
    mb.add_box(0.0, 2.64, 0.0, 1.65, 0.24, 1.65, CRIMSON)

    # Security boom-barrier pedestal + raised striped arm at side
    mb.add_box(1.65, 0.58, 0.35, 0.42, 1.16, 0.42, DARK)
    mb.add_box(1.65, 1.18, 0.35, 0.46, 0.14, 0.46, RED)
    # Boom pole tilted up at ~50 deg so traffic/visitors can pass into Parliament grounds
    for k in range(6):
        t0 = k / 6.0
        t1 = (k + 1) / 6.0
        p0 = (1.65 + t0 * 2.4, 1.05 + t0 * 2.6, 0.35)
        p1 = (1.65 + t1 * 2.4, 1.05 + t1 * 2.6, 0.35)
        mb.add_beam(p0, p1, 0.10, RED if (k % 2 == 0) else WHITE)

    return mb


def main():
    os.makedirs("assets/models", exist_ok=True)
    export_glb(build_bijulibazar_arc_bridge(), "assets/models/bijulibazar_arc_bridge.glb")
    export_glb(build_tia_terminal(), "assets/models/tia_terminal.glb")
    export_glb(build_nepal_plane(), "assets/models/nepal_plane.glb")
    export_glb(build_kalanki_underpass(), "assets/models/kalanki_underpass.glb")
    export_glb(build_nepal_police_van(), "assets/models/nepal_police_van.glb")

    # Nepal Yatayat: Iconic white upper, crimson-red & royal-blue horizontal stripes, classic slightly shorter city bus + roof rack!
    export_glb(
        build_kathmandu_bus(
            body_upper=(242, 240, 234),
            body_lower=(188, 36, 42),
            stripe1=(24, 78, 168),
            stripe2=(244, 178, 36),
            roof_col=(236, 236, 232),
            length=8.8, width=2.42, height=3.12, has_roof_rack=True
        ),
        "assets/models/nepal_yatayat_bus.glb"
    )
    # Golden Bus (Mahanagar / Sundar Golden Yatayat): Metallic golden-yellow body + dark amber stripe + white roof!
    export_glb(
        build_kathmandu_bus(
            body_upper=(232, 182, 42),
            body_lower=(204, 146, 24),
            stripe1=(44, 48, 56),
            stripe2=(248, 224, 124),
            roof_col=(244, 244, 240),
            length=9.6, width=2.50, height=3.22, has_roof_rack=False
        ),
        "assets/models/golden_bus.glb"
    )
    # Riddhi Siddhi Yatayat: Crisp pearlescent white bus with sky-blue & saffron-red livery stripes!
    export_glb(
        build_kathmandu_bus(
            body_upper=(246, 248, 250),
            body_lower=(234, 238, 242),
            stripe1=(30, 108, 192),
            stripe2=(214, 52, 44),
            roof_col=(248, 248, 250),
            length=9.4, width=2.48, height=3.20, has_roof_rack=False
        ),
        "assets/models/riddhi_siddhi_bus.glb"
    )
    export_glb(build_sansad_guard_booth(), "assets/models/sansad_guard_booth.glb")


if __name__ == "__main__":
    main()
