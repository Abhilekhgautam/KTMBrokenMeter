#!/usr/bin/env python3
"""
Generates Tribhuvan International Airport (TIA / VNKT) Expanded Complex 3D GLB assets
(pure Python stdlib, vertex-colored PBR matching Kathmandu Engine 2.5):
  1. assets/models/tia_domestic_terminal.glb — Dedicated TIA Domestic Terminal + Canopy + Boarding Gates
  2. assets/models/tia_hangar.glb            — Nepal Airlines / CAAN Arched Aircraft Maintenance Hangar
  3. assets/models/tia_cargo_complex.glb     — TIA Air Cargo & Customs Warehouse + Loading Docks + ULDs
  4. assets/models/tia_fire_station.glb      — Airport Rescue & Fire Fighting (ARFF) Station + 2 Crash Trucks
  5. assets/models/tia_parking_plaza.glb     — Multi-Storey TIA Visitor Parking Deck + Commercial Plaza
  6. assets/models/domestic_plane.glb        — Nepali Domestic Twin-Turboprop Commuter Aircraft (ATR-72 style)
  7. assets/models/tia_helicopter.glb        — Mountain Rescue / Everest Charter Helicopter (H125 style)
"""

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from generate_baneshwor_landmarks import MeshBuilder


def export_glb(mb, path, roughness=0.48, metallic=0.20):
    mb.save_glb(path, roughness=roughness, metallic=metallic)


def build_tia_domestic_terminal():
    """
    Tribhuvan International Airport (TIA) Dedicated Domestic Terminal Building.
    Local orientation matches tia_terminal.glb:
      +Z = city-side drop-off forecourt & canopy
      -Z = airside boarding gates facing Domestic Apron & Runway 02/20
      X  = along terminal line (-32..+32, 64m wide)
    """
    mb = MeshBuilder()

    BRICK_RED   = (164, 62, 46)
    BRICK_DARK  = (132, 46, 36)
    CREAM_WALL  = (232, 224, 208)
    WHITE_CONC  = (240, 238, 232)
    STEEL_BLUE  = (46, 92, 146)
    CANOPY_BLUE = (34, 76, 128)
    GLASS_BLUE  = (44, 82, 118)
    ROOF_SLATE  = (92, 96, 102)
    SIGN_CRIM   = (178, 28, 38)
    GOLD_TRIM   = (240, 198, 56)
    DARK_STEEL  = (42, 46, 54)
    PLINTH_GREY = (174, 172, 166)

    # Raised concrete forecourt plinth (68m x 28m)
    mb.add_box(0.0, 0.35, 0.0, 68.0, 0.70, 28.0, PLINTH_GREY)

    # Main 2-storey Domestic Terminal Hall (62m x 20m x 9.6m tall)
    mb.add_box(0.0, 5.2, 0.0, 62.0, 9.0, 20.0, CREAM_WALL)
    # Newari red-brick lower architectural base & corner accent piers
    mb.add_box(0.0, 1.85, 0.0, 62.4, 2.3, 20.4, BRICK_RED)
    for sx in (-30.6, -15.2, 15.2, 30.6):
        mb.add_box(sx, 5.2, 0.0, 1.8, 9.1, 20.7, BRICK_RED)

    # Crisp horizontal white concrete cornice bands
    for yb in (4.5, 9.6):
        mb.add_box(0.0, yb, 0.0, 63.4, 0.55, 21.0, WHITE_CONC)

    # Continuous glazed check-in hall bays on city side (+Z) and boarding gates on airside (-Z)
    for bay in range(-4, 5):
        bx = bay * 6.4
        mb.add_box(bx, 3.3, 10.08, 4.8, 2.6, 0.25, GLASS_BLUE)
        mb.add_box(bx, 7.1, 10.08, 4.8, 3.0, 0.25, GLASS_BLUE)
        mb.add_box(bx, 3.3, -10.08, 4.8, 2.6, 0.25, GLASS_BLUE)
        mb.add_box(bx, 7.1, -10.08, 4.8, 3.0, 0.25, GLASS_BLUE)
        # Mullion frames
        mb.add_box(bx + 3.2, 5.2, 10.18, 0.45, 8.8, 0.35, WHITE_CONC)
        mb.add_box(bx + 3.2, 5.2, -10.18, 0.45, 8.8, 0.35, WHITE_CONC)

    # Sloped corrugated blue-slate pitched terminal roof + central Nepali pagoda pavilion
    mb.add_box(0.0, 10.3, 0.0, 64.2, 0.85, 22.0, ROOF_SLATE)
    mb.add_box(0.0, 11.4, 0.0, 26.0, 1.45, 16.0, BRICK_RED)
    mb.add_box(0.0, 12.3, 0.0, 29.0, 0.55, 18.4, ROOF_SLATE)
    mb.add_box(0.0, 12.8, 0.0, 16.0, 0.40, 9.5, GOLD_TRIM)

    # Wide City-Side Domestic Departures/Arrivals Drop-off Canopy (+Z = 10..17.6)
    mb.add_box(0.0, 4.85, 13.8, 48.0, 0.55, 7.6, WHITE_CONC)
    mb.add_box(0.0, 5.38, 17.5, 48.4, 0.85, 0.42, CANOPY_BLUE)
    mb.add_box(0.0, 5.38, 17.75, 30.0, 0.32, 0.12, GOLD_TRIM)  # "DOMESTIC TERMINAL" bar
    for px in (-21.0, -14.0, -7.0, 0.0, 7.0, 14.0, 21.0):
        mb.add_box(px, 2.45, 16.8, 0.55, 4.8, 0.55, STEEL_BLUE)
        mb.add_box(px, 0.55, 16.8, 0.85, 0.45, 0.85, BRICK_DARK)

    # Roofline crimson/blue signboard ("DOMESTIC TERMINAL - TIA")
    mb.add_box(0.0, 11.2, 10.45, 24.0, 1.75, 0.45, SIGN_CRIM)
    mb.add_box(0.0, 11.2, 10.72, 20.5, 0.65, 0.14, GOLD_TRIM)

    # Airside Domestic Boarding Gate Canopies (Gates 1-6 on -Z)
    mb.add_box(0.0, 3.85, -12.6, 52.0, 0.42, 5.2, WHITE_CONC)
    mb.add_box(0.0, 4.18, -15.1, 52.2, 0.45, 0.30, STEEL_BLUE)
    for gx in (-22.0, -13.2, -4.4, 4.4, 13.2, 22.0):
        mb.add_box(gx, 1.95, -14.6, 0.38, 3.8, 0.38, DARK_STEEL)
        # Gate number signboards
        mb.add_box(gx, 3.65, -15.25, 2.2, 0.55, 0.12, GOLD_TRIM)

    # Domestic Baggage Claim / Arrival Annex on north end (-X side)
    mb.add_box(-38.0, 3.1, 2.0, 14.0, 5.6, 15.0, CREAM_WALL)
    mb.add_box(-38.0, 6.1, 2.0, 15.0, 0.55, 16.0, CANOPY_BLUE)
    mb.add_box(-38.0, 2.6, 9.55, 9.0, 2.4, 0.25, GLASS_BLUE)

    # Rooftop HVAC chillers & solar panels
    for hx in (-22.0, -16.0, 16.0, 22.0):
        mb.add_box(hx, 11.25, -4.0, 3.2, 1.1, 2.4, (158, 162, 168))
        mb.add_box(hx, 11.0, 4.5, 4.6, 0.22, 2.8, (32, 52, 86))

    return mb


def build_tia_hangar():
    """
    Nepal Airlines / CAAN Arched Aircraft Maintenance Hangar (48m wide x 36m deep x 16m tall).
    Open hangar bay faces -Z (airside apron & runway), workshop annex on +X side.
    """
    mb = MeshBuilder()

    WALL_CREAM = (214, 212, 206)
    CORR_GREY  = (146, 152, 160)
    ROOF_STEEL = (122, 130, 140)
    STRIPE_RED = (196, 36, 40)
    NA_BLUE    = (28, 72, 142)
    GOLD_TRIM  = (240, 196, 52)
    DARK_INT   = (34, 38, 44)
    DOOR_STEEL = (86, 94, 106)
    BRICK_RED  = (160, 64, 48)
    GLASS_BLUE = (46, 80, 112)

    half_w = 24.0
    half_d = 18.0
    wall_h = 10.6
    arch_rise = 5.4

    # Concrete hangar floor slab
    mb.add_box(0.0, 0.25, 0.0, 52.0, 0.50, 40.0, (162, 160, 154))

    # Side walls (+X, -X) & Back wall (+Z)
    mb.add_box(-half_w + 0.6, wall_h * 0.5, 0.0, 1.2, wall_h, half_d * 2.0, WALL_CREAM)
    mb.add_box( half_w - 0.6, wall_h * 0.5, 0.0, 1.2, wall_h, half_d * 2.0, WALL_CREAM)
    mb.add_box(0.0, wall_h * 0.5, half_d - 0.6, half_w * 2.0, wall_h, 1.2, WALL_CREAM)

    # Dark recessed interior shadow box so open hangar door looks genuinely deep
    mb.add_box(0.0, wall_h * 0.48, 2.0, half_w * 1.88, wall_h * 0.92, half_d * 1.65, DARK_INT)

    # Giant sliding corrugated steel hangar doors on -Z airside (partially open center 22m!)
    for side in (-1.0, 1.0):
        mb.add_box(side * 17.6, wall_h * 0.46, -half_d + 0.5, 12.8, wall_h * 0.90, 0.75, DOOR_STEEL)
        # Vertical door ribs
        for rx in (-4.5, -1.5, 1.5, 4.5):
            mb.add_box(side * 17.6 + rx, wall_h * 0.46, -half_d + 0.08, 0.22, wall_h * 0.88, 0.16, CORR_GREY)

    # Overhead gantry girder & aviation fascia above open hangar door (-Z)
    mb.add_box(0.0, wall_h + 0.4, -half_d + 0.2, half_w * 2.02, 1.8, 1.2, NA_BLUE)
    mb.add_box(0.0, wall_h + 0.4, -half_d - 0.45, 28.0, 0.65, 0.14, GOLD_TRIM)
    # Red-and-white aviation safety warning band along side eaves
    for side in (-1.0, 1.0):
        for k in range(9):
            z0 = -half_d + 2.0 + k * 4.0
            col = STRIPE_RED if (k % 2 == 0) else (244, 244, 242)
            mb.add_box(side * (half_w + 0.1), wall_h - 0.55, z0, 0.25, 1.1, 3.9, col)

    # Curved Barrel-Vault Arched Roof spanning X = -24..+24 along Z = -18.6..+18.6
    segs = 14
    for i in range(segs):
        t0 = i / segs
        t1 = (i + 1) / segs
        a0 = math.pi * (1.0 - t0)
        a1 = math.pi * (1.0 - t1)
        x0 = math.cos(a0) * half_w
        y0 = wall_h + math.sin(a0) * arch_rise
        x1 = math.cos(a1) * half_w
        y1 = wall_h + math.sin(a1) * arch_rise
        z_f, z_b = -half_d - 0.8, half_d + 0.8
        col = ROOF_STEEL if (i % 2 == 0) else CORR_GREY
        # Top roof facet
        mb.add_quad((x0, y0, z_b), (x1, y1, z_b), (x1, y1, z_f), (x0, y0, z_f), col)
        # Front & back gable tympanum fill
        mb.add_tri((0.0, wall_h, z_f + 0.5), (x1, y1, z_f + 0.5), (x0, y0, z_f + 0.5), NA_BLUE)
        mb.add_tri((0.0, wall_h, z_b - 0.5), (x0, y0, z_b - 0.5), (x1, y1, z_b - 0.5), WALL_CREAM)

    # Attached 2-storey Brick & Concrete Engineering Workshop Annex on +X side
    mb.add_box(half_w + 5.2, 3.6, 2.0, 9.6, 7.2, 26.0, BRICK_RED)
    mb.add_box(half_w + 5.2, 7.4, 2.0, 10.2, 0.50, 26.6, WALL_CREAM)
    for wz in (-7.0, -1.0, 5.0, 11.0):
        mb.add_box(half_w + 10.05, 5.2, wz, 0.25, 2.2, 3.6, GLASS_BLUE)

    return mb


def build_tia_cargo_complex():
    """
    TIA Air Cargo & Customs Warehouse Complex (66m x 26m x 10.5m).
    +Z = landside truck loading docks; -Z = airside ULD cargo pallet staging apron.
    """
    mb = MeshBuilder()

    WARE_GREY  = (194, 192, 186)
    SHUTTER    = (98, 104, 112)
    BRICK_RED  = (162, 64, 48)
    ROOF_TIN   = (112, 122, 134)
    CANOPY_BLU = (38, 84, 136)
    SIGN_RED   = (182, 34, 38)
    GOLD_BAR   = (238, 194, 52)
    GLASS_BLUE = (44, 76, 108)
    ULD_SILVER = (206, 212, 220)
    ULD_BLUE   = (42, 98, 168)
    WOOD_CRATE = (168, 126, 76)

    # Raised loading dock concrete platform
    mb.add_box(0.0, 0.65, 0.0, 68.0, 1.30, 29.0, (158, 156, 150))

    # Main Cargo Warehouse Hall (50m x 22m x 8.4m)
    mb.add_box(-6.0, 5.4, 0.0, 50.0, 8.2, 22.0, WARE_GREY)
    mb.add_box(-6.0, 9.8, 0.0, 51.4, 0.85, 23.4, ROOF_TIN)
    mb.add_box(-6.0, 9.1, 11.2, 50.4, 0.75, 0.35, CANOPY_BLU)
    mb.add_box(-6.0, 9.1, -11.2, 50.4, 0.75, 0.35, CANOPY_BLU)

    # 7 Corrugated Cargo Loading Bays on both landside (+Z) & airside (-Z)
    for k in range(7):
        bx = -27.0 + k * 7.0
        mb.add_box(bx, 3.4, 11.08, 4.4, 4.2, 0.25, SHUTTER)
        mb.add_box(bx, 3.4, -11.08, 4.4, 4.2, 0.25, SHUTTER)
        mb.add_box(bx, 7.2, 11.08, 4.6, 1.2, 0.25, GLASS_BLUE)

    # Cantilevered truck loading canopy (+Z)
    mb.add_box(-6.0, 6.2, 13.6, 48.0, 0.40, 5.2, CANOPY_BLU)
    mb.add_box(-6.0, 6.45, 16.25, 26.0, 0.55, 0.16, SIGN_RED)
    mb.add_box(-6.0, 6.45, 16.36, 20.0, 0.22, 0.08, GOLD_BAR)

    # 2-storey Newari Brick Customs Office Wing on +X end
    mb.add_box(26.0, 5.8, 0.0, 15.0, 9.6, 22.0, BRICK_RED)
    mb.add_box(26.0, 5.2, 0.0, 15.6, 0.50, 22.6, (236, 232, 224))
    mb.add_box(26.0, 10.8, 0.0, 15.8, 0.55, 22.8, (236, 232, 224))
    for wx in (21.5, 26.0, 30.5):
        mb.add_box(wx, 3.4, 11.08, 3.0, 2.4, 0.25, GLASS_BLUE)
        mb.add_box(wx, 7.8, 11.08, 3.0, 2.4, 0.25, GLASS_BLUE)
        mb.add_box(wx, 7.8, -11.08, 3.0, 2.4, 0.25, GLASS_BLUE)

    # Airside ULD Air-Cargo Containers & Wooden Crates staged along -Z apron!
    uld_spots = [
        (-26.0, -14.8, ULD_SILVER), (-22.0, -14.8, ULD_BLUE), (-17.5, -15.2, WOOD_CRATE),
        (-11.0, -14.8, ULD_SILVER), (-7.0,  -15.0, ULD_SILVER), (-1.5, -14.8, ULD_BLUE),
        (5.5,   -15.0, WOOD_CRATE), (10.5,  -14.8, ULD_SILVER), (15.5, -15.0, ULD_BLUE),
    ]
    for ux, uz, col in uld_spots:
        mb.add_box(ux, 1.05, uz, 2.8, 1.9, 2.2, col)

    return mb


def build_tia_fire_station():
    """
    TIA Airport Rescue & Fire Fighting (ARFF) Station + 2 Parked Red Airport Crash Tenders.
    +Z faces the runway for rapid deployment!
    """
    mb = MeshBuilder()

    FIRE_RED   = (212, 34, 32)
    WHITE_CONC = (240, 238, 234)
    BAY_DARK   = (38, 42, 48)
    YELLOW_SAF = (242, 198, 36)
    GLASS_TINT = (34, 58, 84)
    TIRE_BLK   = (26, 28, 32)
    CHROME     = (208, 214, 220)

    # Apron pad
    mb.add_box(0.0, 0.18, 2.5, 40.0, 0.36, 24.0, (166, 164, 158))

    # Main Firehouse Garage Block (34m x 14m x 7.2m)
    mb.add_box(0.0, 3.8, -2.0, 34.0, 7.2, 14.0, WHITE_CONC)
    mb.add_box(0.0, 6.8, -2.0, 34.6, 1.4, 14.6, FIRE_RED)
    mb.add_box(0.0, 5.9, 5.12, 34.2, 0.35, 0.16, YELLOW_SAF)

    # 4 Tall Fire-Engine Garage Bays facing +Z
    for k in range(4):
        bx = -11.4 + k * 7.6
        mb.add_box(bx, 2.75, 5.05, 5.2, 5.0, 0.30, BAY_DARK)
        mb.add_box(bx, 5.05, 5.18, 5.4, 0.45, 0.18, FIRE_RED)

    # Rooftop 360-degree ARFF Watch Room & Communications Mast
    mb.add_box(0.0, 9.2, -1.5, 11.0, 3.4, 8.5, WHITE_CONC)
    mb.add_box(0.0, 9.4, -1.5, 11.2, 1.75, 8.7, GLASS_TINT)
    mb.add_box(0.0, 11.1, -1.5, 12.2, 0.55, 9.6, FIRE_RED)
    mb.add_cylinder(3.5, 11.35, -1.5, 0.16, 0.10, 4.2, 8, CHROME)

    # 2 Sculpted 6x6 Airport Crash Fire Tenders parked right outside Bays 1 & 3!
    for tx in (-11.4, 3.8):
        tz = 9.4
        # Chassis & cab
        mb.add_box(tx, 1.75, tz, 2.9, 2.1, 8.2, FIRE_RED)
        mb.add_box(tx, 1.85, tz + 3.2, 2.85, 1.9, 2.2, FIRE_RED)
        mb.add_box(tx, 2.25, tz + 4.32, 2.45, 0.95, 0.14, GLASS_TINT)
        # Yellow aviation visibility stripe along sides
        mb.add_box(tx, 1.65, tz, 2.98, 0.38, 8.1, YELLOW_SAF)
        # Roof water-cannon turret + blue emergency lightbar
        mb.add_box(tx, 2.98, tz + 3.6, 1.8, 0.26, 0.42, (36, 116, 232))
        mb.add_box(tx, 3.05, tz + 1.2, 0.65, 0.55, 1.2, CHROME)
        mb.add_beam((tx, 3.25, tz + 1.6), (tx, 3.55, tz + 3.4), 0.18, CHROME)
        # 6 heavy off-road tires
        for wz in (-2.6, 0.2, 2.8):
            for wx in (-1.45, 1.45):
                mb.add_box(tx + wx, 0.62, tz + wz, 0.48, 1.18, 1.18, TIRE_BLK)

    return mb


def build_tia_parking_plaza():
    """
    Multi-Storey TIA Visitor Parking Complex & Commercial/CAAN Plaza (52m x 26m x 12.5m).
    Sits along TIA Airport Access Boulevard between the Golden Namaste Gate & Terminals!
    """
    mb = MeshBuilder()

    CONC_LIGHT = (212, 208, 200)
    CONC_DARK  = (146, 144, 140)
    BRICK_RED  = (162, 64, 48)
    GLASS_BLUE = (42, 76, 110)
    SIGN_BLUE  = (28, 76, 142)
    GOLD_TRIM  = (240, 198, 56)
    SOLAR_BLUE = (28, 52, 92)
    DARK_INT   = (44, 48, 54)
    SHOP_CRIM  = (176, 34, 40)

    # Base slab
    mb.add_box(0.0, 0.25, 0.0, 54.0, 0.50, 28.0, CONC_DARK)

    # 3-Level Open-Deck Concrete Parking Structure (40m x 24m)
    mb.add_box(-5.0, 5.2, 0.0, 38.0, 9.6, 22.0, DARK_INT)
    for lvl in range(4):
        y = 0.5 + lvl * 3.1
        # Floor deck slab
        mb.add_box(-5.0, y, 0.0, 40.0, 0.42, 24.0, CONC_LIGHT)
        # Perimeter parapet crash walls on all 4 sides
        if lvl > 0:
            mb.add_box(-5.0, y + 0.65,  11.8, 40.0, 1.05, 0.35, CONC_LIGHT)
            mb.add_box(-5.0, y + 0.65, -11.8, 40.0, 1.05, 0.35, CONC_LIGHT)
            mb.add_box(-24.8, y + 0.65, 0.0, 0.35, 1.05, 24.0, CONC_LIGHT)
            mb.add_box( 14.8, y + 0.65, 0.0, 0.35, 1.05, 24.0, CONC_LIGHT)

    # Structural concrete columns around open deck perimeter
    for cx in (-24.5, -16.5, -8.5, -0.5, 7.5, 14.5):
        for cz in (-11.6, 11.6):
            mb.add_box(cx, 5.3, cz, 0.65, 9.8, 0.65, CONC_LIGHT)

    # Ground-floor Airport Traveler Shops / Currency Exchange / Café along +Z boulevard front
    for sx in (-19.0, -11.0, -3.0, 5.0):
        mb.add_box(sx, 1.9, 11.7, 6.2, 2.6, 0.30, GLASS_BLUE)
        mb.add_box(sx, 3.4, 11.95, 6.4, 0.55, 0.25, SHOP_CRIM)

    # Bold "TIA PARKING" fascia signboard on boulevard front
    mb.add_box(-5.0, 10.6, 12.1, 24.0, 1.45, 0.35, SIGN_BLUE)
    mb.add_box(-5.0, 10.6, 12.32, 18.0, 0.45, 0.12, GOLD_TRIM)

    # Rooftop Solar Carport Canopies on Top Deck
    for rrow in (-6.0, 6.0):
        mb.add_box(-5.0, 12.2, rrow, 34.0, 0.18, 6.2, SOLAR_BLUE)
        for px in (-19.0, -9.0, 1.0, 11.0):
            mb.add_box(px, 11.0, rrow, 0.28, 2.3, 0.28, CONC_DARK)

    # Attached 4-Storey Newari Red-Brick CAAN / Airport Office & Elevator Core on +X side
    mb.add_box(20.5, 6.4, 0.0, 11.5, 12.4, 24.0, BRICK_RED)
    for yb in (3.6, 6.8, 10.0, 12.7):
        mb.add_box(20.5, yb, 0.0, 12.0, 0.42, 24.6, CONC_LIGHT)
    for wy in (5.2, 8.4, 11.3):
        mb.add_box(20.5, wy,  12.08, 7.6, 1.8, 0.25, GLASS_BLUE)
        mb.add_box(20.5, wy, -12.08, 7.6, 1.8, 0.25, GLASS_BLUE)
    # Pagoda-style cap on brick office tower
    mb.add_box(20.5, 13.4, 0.0, 13.2, 0.75, 25.8, (88, 80, 76))
    mb.add_box(20.5, 14.0, 0.0, 8.0, 0.45, 14.0, GOLD_TRIM)

    return mb


def build_domestic_plane():
    """
    Sleek Nepali Domestic Twin-Turboprop Commuter Aircraft (ATR-72 / Mountain Airline style).
    Nose faces +Z, length ~25.5m, wingspan ~26.2m. Crisp white fuselage with Himalayan blue
    & crimson mountain livery, high wings, twin turboprops & T-tail!
    """
    mb = MeshBuilder()

    WHITE      = (246, 248, 252)
    BELLY      = (196, 202, 212)
    BLUE_LIV   = (24, 82, 168)
    RED_LIV    = (204, 34, 42)
    GOLD_LIV   = (242, 192, 44)
    WING_GREY  = (222, 226, 232)
    GLASS_DARK = (24, 36, 54)
    PROP_DARK  = (34, 38, 44)
    TIRE_BLK   = (26, 28, 32)

    cy = 2.45  # Fuselage centerline height

    # Smooth tapered tubular fuselage along Z (-12.5..+12.8)
    sections = [
        (-12.5, 0.16, 0.18, 0.45),
        (-10.2, 0.68, 0.74, 0.26),
        ( -7.2, 1.18, 1.24, 0.06),
        ( -4.0, 1.32, 1.36, 0.00),
        (  5.5, 1.32, 1.36, 0.00),
        (  8.8, 1.22, 1.24,-0.04),
        ( 10.8, 0.88, 0.86,-0.16),
        ( 12.1, 0.42, 0.40,-0.28),
        ( 12.8, 0.06, 0.06,-0.34),
    ]
    ring_segs = 18
    rings = []
    for z, rx, ry, yoff in sections:
        ring = []
        for i in range(ring_segs):
            ang = 2.0 * math.pi * i / ring_segs
            x = math.cos(ang) * rx
            y = cy + yoff + math.sin(ang) * ry
            ring.append((x, y, z, math.cos(ang), math.sin(ang)))
        rings.append(ring)

    for si in range(len(rings) - 1):
        r0, r1 = rings[si], rings[si + 1]
        z_mid = 0.5 * (sections[si][0] + sections[si + 1][0])
        for i in range(ring_segs):
            ni = (i + 1) % ring_segs
            p00, p01 = r0[i], r0[ni]
            p10, p11 = r1[i], r1[ni]
            ny_avg = 0.5 * (p00[4] + p01[4])
            # Belly grey, side blue/red cheatline, white upper fuselage
            if ny_avg < -0.45:
                col = BELLY
            elif -0.18 < ny_avg < 0.02 and -9.5 < z_mid < 9.5:
                col = BLUE_LIV
            elif -0.28 < ny_avg <= -0.18 and -9.5 < z_mid < 9.5:
                col = RED_LIV
            else:
                col = WHITE
            mb.add_quad_smooth(
                (p00[0], p00[1], p00[2]), (p10[0], p10[1], p10[2]),
                (p11[0], p11[1], p11[2]), (p01[0], p01[1], p01[2]),
                (p00[3], p00[4], 0.0), (p10[3], p10[4], 0.0),
                (p11[3], p11[4], 0.0), (p01[3], p01[4], 0.0),
                col
            )

    # Cockpit windshield visor
    mb.add_box(0.0, cy + 0.52, 10.35, 1.48, 0.52, 0.95, GLASS_DARK)

    # Cabin windows along both sides
    for k in range(13):
        wz = -5.6 + k * 1.05
        for side in (-1.0, 1.0):
            mb.add_box(side * 1.32, cy + 0.24, wz, 0.08, 0.34, 0.28, GLASS_DARK)

    # High-mounted straight commuter wings (wingspan 26.2m)
    wy = cy + 1.22
    for side in (-1.0, 1.0):
        # Inner wing box
        mb.add_box(side * 4.4, wy, 0.8, 7.6, 0.36, 2.8, WING_GREY)
        # Outer tapered wing
        mb.add_box(side * 10.4, wy - 0.05, 0.5, 5.4, 0.24, 1.85, WING_GREY)
        # Wingtip red/blue cap
        mb.add_box(side * 13.1, wy - 0.05, 0.45, 0.45, 0.22, 1.45, RED_LIV)
        # Under-wing turboprop engine nacelle + 6-blade propeller hub & spinning blade cross
        nx = side * 4.4
        mb.add_box(nx, wy - 0.42, 1.85, 0.95, 0.92, 4.1, WHITE)
        mb.add_box(nx, wy - 0.42, 3.95, 0.55, 0.55, 0.65, BLUE_LIV)
        # Propeller blades (cross pattern)
        mb.add_box(nx, wy - 0.42, 4.18, 3.2, 0.16, 0.08, PROP_DARK)
        mb.add_box(nx, wy - 0.42, 4.18, 0.16, 3.2, 0.08, PROP_DARK)
        mb.add_box(nx, wy - 0.42, 4.30, 0.30, 0.30, 0.32, GOLD_LIV)

    # Iconic T-Tail: swept vertical stabilizer in Himalayan Blue + Crimson/Gold mountain accent + top horizontal tailplane!
    mb.add_quad(( 0.16, cy + 0.85, -12.1), ( 0.16, cy + 0.85, -7.8),
                ( 0.10, cy + 5.15, -10.8), ( 0.10, cy + 5.15, -12.8), BLUE_LIV)
    mb.add_quad((-0.16, cy + 0.85, -7.8), (-0.16, cy + 0.85, -12.1),
                (-0.10, cy + 5.15, -12.8), (-0.10, cy + 5.15, -10.8), BLUE_LIV)
    # Crimson fin leading-edge stripe
    mb.add_box(0.0, cy + 3.0, -9.8, 0.34, 3.6, 1.3, RED_LIV)
    # High T-tail horizontal stabilizer
    mb.add_box(0.0, cy + 5.05, -11.9, 7.6, 0.20, 1.45, WHITE)

    # Lower fuselage landing gear pods + deployed tricycle wheels
    mb.add_box(0.0, cy - 1.15, 0.6, 2.35, 0.68, 5.2, BELLY)
    # Nose gear
    mb.add_cylinder(0.0, 0.45, 9.8, 0.10, 0.10, 1.25, 8, PROP_DARK)
    mb.add_box(0.0, 0.38, 9.8, 0.48, 0.72, 0.72, TIRE_BLK)
    # Main gears
    for side in (-1.0, 1.0):
        mb.add_cylinder(side * 1.95, 0.48, 0.2, 0.12, 0.12, 1.35, 8, PROP_DARK)
        mb.add_box(side * 1.95, 0.45, 0.2, 0.62, 0.88, 0.88, TIRE_BLK)

    return mb


def build_tia_helicopter():
    """
    Mountain Charter / Everest Rescue Helicopter (Airbus H125 / AS350 style) for the TIA Helipad.
    Nose faces +Z, length ~10.8m, main rotor diameter ~10.4m.
    """
    mb = MeshBuilder()

    HELI_RED   = (204, 34, 42)
    HELI_WHITE = (244, 246, 250)
    GOLD_ACC   = (240, 194, 48)
    GLASS_TINT = (28, 46, 68)
    STEEL_DARK = (38, 42, 48)

    # Twin tubular landing skids
    for side in (-1.0, 1.0):
        mb.add_box(side * 1.15, 0.14, 0.3, 0.12, 0.12, 4.4, STEEL_DARK)
        mb.add_beam((side * 1.15, 0.16, 1.4), (side * 0.65, 1.15, 1.2), 0.10, STEEL_DARK)
        mb.add_beam((side * 1.15, 0.16,-0.9), (side * 0.65, 1.15,-0.8), 0.10, STEEL_DARK)

    # Sculpted Cabin Pod
    mb.add_box(0.0, 1.75, 0.4, 1.95, 1.55, 3.6, HELI_WHITE)
    mb.add_box(0.0, 1.38, 0.4, 2.02, 0.65, 3.65, HELI_RED)
    mb.add_box(0.0, 1.65, 2.5, 1.65, 1.15, 1.3, HELI_RED)
    # Wrap-around bubble cockpit glass
    mb.add_box(0.0, 2.02, 2.15, 1.82, 0.88, 1.45, GLASS_TINT)
    mb.add_box(0.0, 2.05, 0.55, 2.00, 0.72, 2.1, GLASS_TINT)
    # Engine cowling housing on roof
    mb.add_box(0.0, 2.78, -0.35, 1.05, 0.65, 2.5, HELI_RED)
    mb.add_box(0.0, 2.82, -0.35, 1.08, 0.14, 2.52, GOLD_ACC)

    # Tapered Tail Boom & Vertical Fin
    mb.add_box(0.0, 2.15, -3.6, 0.42, 0.48, 4.8, HELI_WHITE)
    mb.add_box(0.0, 2.15, -3.6, 0.46, 0.14, 4.8, HELI_RED)
    mb.add_box(0.0, 2.45, -6.0, 0.14, 1.85, 0.95, HELI_RED)
    mb.add_box(0.0, 2.12, -5.2, 1.65, 0.08, 0.48, HELI_WHITE)
    # Tail rotor
    mb.add_box(0.24, 2.45, -6.1, 0.06, 1.45, 0.14, STEEL_DARK)

    # Main Rotor Mast & 3-Blade Rotor Assembly
    mb.add_cylinder(0.0, 3.05, 0.35, 0.14, 0.12, 0.65, 8, STEEL_DARK)
    mb.add_cylinder(0.0, 3.65, 0.35, 0.32, 0.28, 0.18, 8, GOLD_ACC)
    for k in range(3):
        ang = math.radians(k * 120.0 + 25.0)
        bx = math.cos(ang) * 5.2
        bz = math.sin(ang) * 5.2
        mb.add_beam((0.0, 3.74, 0.35), (bx, 3.70, 0.35 + bz), 0.18, STEEL_DARK)
        # Yellow safety rotor tip
        tx0, tz0 = math.cos(ang) * 4.7, math.sin(ang) * 4.7
        mb.add_beam((tx0, 3.70, 0.35 + tz0), (bx, 3.70, 0.35 + bz), 0.20, GOLD_ACC)

    return mb


def main():
    os.makedirs("assets/models", exist_ok=True)
    export_glb(build_tia_domestic_terminal(), "assets/models/tia_domestic_terminal.glb")
    export_glb(build_tia_hangar(),            "assets/models/tia_hangar.glb")
    export_glb(build_tia_cargo_complex(),     "assets/models/tia_cargo_complex.glb")
    export_glb(build_tia_fire_station(),      "assets/models/tia_fire_station.glb")
    export_glb(build_tia_parking_plaza(),     "assets/models/tia_parking_plaza.glb")
    export_glb(build_domestic_plane(),        "assets/models/domestic_plane.glb", roughness=0.35, metallic=0.28)
    export_glb(build_tia_helicopter(),        "assets/models/tia_helicopter.glb", roughness=0.35, metallic=0.30)


if __name__ == "__main__":
    main()
