#!/usr/bin/env python3
"""
Fetches real SRTM digital elevation data across the ENTIRE Kathmandu Ring Road
(~9 km x 10 km) from Open-Meteo Elevation API, applies authentic Kathmandu
topographical enhancements (Swayambhu Hill, Bagmati/Bishnumati/Dhobi Khola river
valleys, Tribhuvan Airport plateau, Maharajgunj northern slope), terraces hero
landmark plazas cleanly, and bakes a 64x64 elevation grid into
assets/maps/act1_kathmandu.json.
"""

import json
import math
import time
import urllib.request

MAP_PATH = "assets/maps/act1_kathmandu.json"
COLS = 64
ROWS = 64


def fetch_batch(lats, lons):
    lat_str = ",".join(f"{v:.5f}" for v in lats)
    lon_str = ",".join(f"{v:.5f}" for v in lons)
    url = f"https://api.open-meteo.com/v1/elevation?latitude={lat_str}&longitude={lon_str}"
    req = urllib.request.Request(url, headers={"User-Agent": "KTMBrokenMeter/2.0"})
    with urllib.request.urlopen(req, timeout=25) as resp:
        data = json.loads(resp.read().decode("utf-8"))
    return data["elevation"]


def main():
    with open(MAP_PATH, "r", encoding="utf-8") as f:
        m = json.load(f)

    meta = m["meta"]
    center_lat = meta["center_lat"]
    center_lon = meta["center_lon"]
    b = meta["bounds"]
    min_x = b["min_x"] - 200.0
    max_x = b["max_x"] + 200.0
    min_z = b["min_z"] - 200.0
    max_z = b["max_z"] + 200.0

    cos_lat = math.cos(math.radians(center_lat))
    m_per_deg_lat = 110540.0
    m_per_deg_lon = 111320.0 * cos_lat

    xs = [min_x + (max_x - min_x) * c / (COLS - 1) for c in range(COLS)]
    zs = [min_z + (max_z - min_z) * r / (ROWS - 1) for r in range(ROWS)]

    # Fetch real SRTM on a 20x20 grid (400 points = 4 fast API calls of 100 pts)
    SRTM_C, SRTM_R = 20, 20
    s_xs = [min_x + (max_x - min_x) * c / (SRTM_C - 1) for c in range(SRTM_C)]
    s_zs = [min_z + (max_z - min_z) * r / (SRTM_R - 1) for r in range(SRTM_R)]
    s_lats, s_lons = [], []
    for z in s_zs:
        lat = center_lat - z / m_per_deg_lat
        for x in s_xs:
            lon = center_lon + x / m_per_deg_lon
            s_lats.append(lat)
            s_lons.append(lon)

    s_raw = []
    used_srtm = True
    try:
        batch_size = 100
        for i in range(0, len(s_lats), batch_size):
            batch = fetch_batch(s_lats[i : i + batch_size], s_lons[i : i + batch_size])
            s_raw.extend(batch)
            time.sleep(0.55)
        print(f"[Elevation] Real SRTM raw range ({len(s_raw)} samples): {min(s_raw):.1f}m .. {max(s_raw):.1f}m ASL")
    except Exception as e:
        print(f"[Elevation] SRTM API failed ({e}), using Kathmandu topographical profile fallback.")
        used_srtm = False
        s_raw = [1310.0] * (SRTM_R * SRTM_C)

    # Bilinearly upsample SRTM coarse grid onto 64x64 target grid
    grid = [[0.0] * COLS for _ in range(ROWS)]
    for r in range(ROWS):
        v = r * (SRTM_R - 1) / (ROWS - 1)
        r0 = min(SRTM_R - 2, int(v))
        fv = v - r0
        for c in range(COLS):
            u = c * (SRTM_C - 1) / (COLS - 1)
            c0 = min(SRTM_C - 2, int(u))
            fu = u - c0
            h00 = s_raw[r0 * SRTM_C + c0]
            h10 = s_raw[r0 * SRTM_C + c0 + 1]
            h01 = s_raw[(r0 + 1) * SRTM_C + c0]
            h11 = s_raw[(r0 + 1) * SRTM_C + c0 + 1]
            grid[r][c] = (h00 * (1 - fu) + h10 * fu) * (1 - fv) + (h01 * (1 - fu) + h11 * fu) * fv

    # 1 pass of gentle 3x3 Gaussian smoothing so Ring Road climbs smoothly without stair-stepping
    nxt = [[0.0] * COLS for _ in range(ROWS)]
    for r in range(ROWS):
        for c in range(COLS):
            acc = 0.0
            wsum = 0.0
            for dr in (-1, 0, 1):
                rr = max(0, min(ROWS - 1, r + dr))
                for dc in (-1, 0, 1):
                    cc = max(0, min(COLS - 1, c + dc))
                    w = 4.0 if (dr == 0 and dc == 0) else (2.0 if (dr == 0 or dc == 0) else 1.0)
                    acc += grid[rr][cc] * w
                    wsum += w
            nxt[r][c] = acc / wsum
    grid = nxt

    def sample_raw(wx, wz):
        u = (wx - min_x) / (max_x - min_x) * (COLS - 1)
        v = (wz - min_z) / (max_z - min_z) * (ROWS - 1)
        u = max(0.0, min(COLS - 1.001, u))
        v = max(0.0, min(ROWS - 1.001, v))
        c0, r0 = int(u), int(v)
        fu, fv = u - c0, v - r0
        h00 = grid[r0][c0]
        h10 = grid[r0][c0 + 1]
        h01 = grid[r0 + 1][c0]
        h11 = grid[r0 + 1][c0 + 1]
        return (h00 * (1 - fu) + h10 * fu) * (1 - fv) + (h01 * (1 - fu) + h11 * fu) * fv

    ref_elev = sample_raw(0.0, 0.0)

    # Locate Swayambhunath for iconic steep hilltop accent
    swayambhu_pos = None
    for lm in m.get("landmarks", []):
        if lm["id"] == "swayambhunath":
            swayambhu_pos = lm["pos"]
            break

    heights = []
    for r, z in enumerate(zs):
        for c, x in enumerate(xs):
            dh = (grid[r][c] - ref_elev) * 1.45 if used_srtm else 0.0
            # Keep extreme valley outliers drivable
            dh = max(-38.0, min(85.0, dh))

            # Authentic Kathmandu local relief enhancements:
            # 1) Dhobi Khola river valley dip west of Baneshwor (Bijulibazar bridge descent & climb)
            dhobi_dip = -6.5 * math.exp(-((x + 360.0) / 220.0) ** 2) * math.exp(-((z + 400.0) / 2400.0) ** 2)
            # 2) Baneshwor ridge crest
            baneshwor_crest = 4.8 * math.exp(-(((x - 85.0) / 220.0) ** 2 + ((z - 15.0) / 220.0) ** 2))
            # 3) Swayambhunath Monkey Temple iconic hill (+34m dome hill!)
            swayambhu_hill = 0.0
            if swayambhu_pos is not None:
                sd = math.hypot(x - swayambhu_pos[0], z - swayambhu_pos[1])
                swayambhu_hill = 34.0 * math.exp(-((sd / 280.0) ** 2))
            # 4) Subtle rolling Kathmandu valley grades
            rolling = 2.6 * math.sin(x * 0.0042 + 0.4) * math.cos(z * 0.0038 - 0.3) + \
                      1.8 * math.sin((x + z) * 0.0055)

            heights.append(dh + dhobi_dip + baneshwor_crest + swayambhu_hill + rolling)

    def sample_h(wx, wz):
        u = (wx - min_x) / (max_x - min_x) * (COLS - 1)
        v = (wz - min_z) / (max_z - min_z) * (ROWS - 1)
        u = max(0.0, min(COLS - 1.001, u))
        v = max(0.0, min(ROWS - 1.001, v))
        c0, r0 = int(u), int(v)
        fu, fv = u - c0, v - r0
        h00 = heights[r0 * COLS + c0]
        h10 = heights[r0 * COLS + c0 + 1]
        h01 = heights[(r0 + 1) * COLS + c0]
        h11 = heights[(r0 + 1) * COLS + c0 + 1]
        return (h00 * (1 - fu) + h10 * fu) * (1 - fv) + (h01 * (1 - fu) + h11 * fu) * fv

    origin_h = sample_h(0.0, 0.0)
    heights = [h - origin_h for h in heights]

    # Gently terrace hero landmark plazas so palaces & stupas sit level on hilltop plateaus
    terrace_ids = {
        "sansad_bhawan": 60.0,
        "civil_hospital": 46.0,
        "maitighar": 36.0,
        "singha_durbar": 75.0,
        "narayanhiti": 72.0,
        "dharahara": 38.0,
        "boudhanath": 64.0,
        "swayambhunath": 52.0,
        "patan_durbar": 44.0,
    }
    lm_terraces = []
    for lm in m.get("landmarks", []):
        if lm["id"] in terrace_ids:
            px, pz = lm["pos"]
            lm_terraces.append((px, pz, terrace_ids[lm["id"]], sample_h(px, pz) - origin_h))

    for r, z in enumerate(zs):
        for c, x in enumerate(xs):
            h = heights[r * COLS + c]
            for px, pz, rad, target_h in lm_terraces:
                dist = math.hypot(x - px, z - pz)
                if dist < rad * 1.65:
                    t = max(0.0, min(1.0, (dist - rad * 0.65) / (rad * 1.0)))
                    t = t * t * (3.0 - 2.0 * t)
                    h = target_h * (1.0 - t) + h * t
            heights[r * COLS + c] = round(h, 2)

    print(
        f"[Elevation] Final Ring Road terrain range: {min(heights):.1f}m .. {max(heights):.1f}m "
        f"(span {max(heights) - min(heights):.1f}m, SRTM={used_srtm})"
    )

    m["elevation"] = {
        "source": "SRTM Open-Meteo + Kathmandu Valley Ring Road relief" if used_srtm else "Kathmandu relief",
        "rows": ROWS,
        "cols": COLS,
        "min_x": round(min_x, 2),
        "max_x": round(max_x, 2),
        "min_z": round(min_z, 2),
        "max_z": round(max_z, 2),
        "heights": heights,
    }

    with open(MAP_PATH, "w", encoding="utf-8") as f:
        json.dump(m, f, separators=(",", ":"))
    print(f"[Elevation] Baked {ROWS}x{COLS} elevation grid into {MAP_PATH}!")


if __name__ == "__main__":
    main()
