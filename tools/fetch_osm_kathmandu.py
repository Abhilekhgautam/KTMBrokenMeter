#!/usr/bin/env python3
"""
Downloads a real OpenStreetMap dataset covering the ENTIRE Kathmandu Ring Road
(Chakra Path) & inner valley (~9.0 km x 9.8 km):
  - Full 27 km Ring Road loop (Kalanki, Balkhu, Ekantakuna, Satdobato, Gwarko,
    Koteshwor, Tinkune, Airport, Gaushala, Chabahil, Maharajgunj, Gongabu, Balaju)
  - Inner Kathmandu (New Baneshwor, Sansad Bhawan, Civil Hospital, Maitighar,
    Singha Durbar, Dharahara, Ghantaghar, Ratna Park, Basantapur, Asan, Thamel,
    Durbar Marg, Narayanhiti Palace)
  - Iconic Valley Heritage (Swayambhunath, Boudhanath, Pashupatinath, Patan Durbar)

Bakes everything into a lightweight 8GB-RAM-friendly JSON file for
Kathmandu: Broken Meter.

Usage:
    python3 tools/fetch_osm_kathmandu.py
"""

import json
import math
import os
import time
import urllib.parse
import urllib.request

# Origin (0, 0) stays at New Baneshwor Chowk!
CENTER_LAT = 27.6884
CENTER_LON = 85.3358

# Full Kathmandu Ring Road bounding box (~8.9 km E-W x ~9.8 km N-S)
SOUTH = 27.6540
NORTH = 27.7425
WEST = 85.2760
EAST = 85.3665

OVERPASS_ENDPOINTS = [
    "https://maps.mail.ru/osm/tools/overpass/api/interpreter",
    "https://overpass-api.de/api/interpreter",
]

CACHE_DIR = "/tmp/osm_ktm_cache"
MAX_BUILDINGS = 50000


def latlon_to_meters(lat: float, lon: float):
    """Equirectangular projection with (0, 0) at New Baneshwor Chowk.
    +X = East, +Z = South (Raylib 3D top-down where North is -Z).
    """
    r_lat = math.radians(CENTER_LAT)
    x = (lon - CENTER_LON) * 111320.0 * math.cos(r_lat)
    z = -(lat - CENTER_LAT) * 110540.0
    return round(x, 1), round(z, 1)


def polygon_area(pts):
    area = 0.0
    n = len(pts)
    for i in range(n):
        x1, z1 = pts[i]
        x2, z2 = pts[(i + 1) % n]
        area += x1 * z2 - x2 * z1
    return 0.5 * area


def poly_center(pts):
    return (
        sum(p[0] for p in pts) / len(pts),
        sum(p[1] for p in pts) / len(pts),
    )


def simplify_polyline(pts, min_dist=4.0):
    """Drop redundant nearly-collinear/tightly-packed vertices to keep JSON lean."""
    if len(pts) <= 2:
        return pts
    out = [pts[0]]
    for p in pts[1:-1]:
        if math.hypot(p[0] - out[-1][0], p[1] - out[-1][1]) >= min_dist:
            out.append(p)
    out.append(pts[-1])
    return out


def overpass_post(query: str, label: str, cache_key: str):
    os.makedirs(CACHE_DIR, exist_ok=True)
    cache_path = os.path.join(CACHE_DIR, f"{cache_key}.json")
    if os.path.exists(cache_path) and os.path.getsize(cache_path) > 64:
        print(f"  [{label}] loaded from cache ({os.path.getsize(cache_path)//1024} KB)", flush=True)
        with open(cache_path, "r", encoding="utf-8") as cf:
            return json.load(cf)

    data = urllib.parse.urlencode({"data": query}).encode("utf-8")
    headers = {
        "User-Agent": "KathmanduBrokenMeter-DevTool/3.1",
        "Accept-Encoding": "gzip",
    }
    last_err = None
    import gzip
    for attempt in range(3):
        for url in OVERPASS_ENDPOINTS:
            try:
                print(f"  [{label}] {url} (try {attempt + 1}) ...", flush=True)
                req = urllib.request.Request(url, data=data, headers=headers)
                with urllib.request.urlopen(req, timeout=50) as resp:
                    raw_bytes = resp.read()
                    if resp.headers.get("Content-Encoding") == "gzip" or raw_bytes[:2] == b"\x1f\x8b":
                        raw_bytes = gzip.decompress(raw_bytes)
                    raw = raw_bytes.decode("utf-8")
                    if not raw.strip().startswith("{"):
                        raise RuntimeError("Empty or non-JSON Overpass response")
                    parsed = json.loads(raw)
                    with open(cache_path, "w", encoding="utf-8") as cf:
                        cf.write(raw)
                    print(f"    -> ok ({len(parsed.get('elements', []))} elements)", flush=True)
                    return parsed
            except Exception as e:
                print(f"    Retry next mirror ({e})", flush=True)
                last_err = e
                time.sleep(1.2)
        time.sleep(2.5)
    raise RuntimeError(f"All Overpass endpoints failed for {label}: {last_err}")


def fetch_osm():
    elements_by_key = {}

    def merge(resp):
        for el in resp.get("elements", []):
            elements_by_key[(el.get("type"), el.get("id"))] = el

    # 1. Full Ring Road major + medium arteries, parks, lakes/ponds & rivers
    arterial_q = f"""
    [out:json][timeout:45];
    (
      way["highway"~"^(trunk|trunk_link|primary|primary_link|secondary|secondary_link|tertiary|tertiary_link|unclassified)$"]({SOUTH},{WEST},{NORTH},{EAST});
      way["leisure"~"^(park|garden|pitch)$"]({SOUTH},{WEST},{NORTH},{EAST});
      way["natural"="water"]({SOUTH},{WEST},{NORTH},{EAST});
      way["waterway"="river"]({SOUTH},{WEST},{NORTH},{EAST});
    );
    out body;
    >;
    out skel qt;
    """
    merge(overpass_post(arterial_q, "Ring Road Arteries, Parks & Rivers", "arteries"))
    time.sleep(1.0)

    # 2. 2x2 tiled residential/living/pedestrian street grid across the whole Ring Road
    mid_lat = (SOUTH + NORTH) * 0.5
    mid_lon = (WEST + EAST) * 0.5
    road_tiles = [
        ("streets_sw", "Streets SW (Balkhu/Patan/Ekantakuna)", SOUTH, WEST, mid_lat, mid_lon),
        ("streets_se", "Streets SE (Baneshwor/Koteshwor/Gwarko)", SOUTH, mid_lon, mid_lat, EAST),
        ("streets_nw", "Streets NW (Kalanki/Swayambhu/Thamel/Balaju)", mid_lat, WEST, NORTH, mid_lon),
        ("streets_ne", "Streets NE (Narayanhiti/Chabahil/Boudha/Airport)", mid_lat, mid_lon, NORTH, EAST),
    ]
    for ckey, label, s, w, n, e in road_tiles:
        rq = f"""
        [out:json][timeout:45];
        (
          way["highway"~"^(residential|living_street|pedestrian)$"]({s},{w},{n},{e});
        );
        out body;
        >;
        out skel qt;
        """
        merge(overpass_post(rq, label, ckey))
        time.sleep(1.0)

    # 3. 3x3 tiled building footprints across the entire Ring Road
    lat_edges = [SOUTH + (NORTH - SOUTH) * i / 3.0 for i in range(4)]
    lon_edges = [WEST + (EAST - WEST) * j / 3.0 for j in range(4)]
    for i in range(3):
        for j in range(3):
            s, n = lat_edges[i], lat_edges[i + 1]
            w, e = lon_edges[j], lon_edges[j + 1]
            label = f"Buildings Tile ({i + 1},{j + 1})/3x3"
            bq = f"""
            [out:json][timeout:45];
            (
              way["building"]({s:.5f},{w:.5f},{n:.5f},{e:.5f});
            );
            out body;
            >;
            out skel qt;
            """
            try:
                merge(overpass_post(bq, label, f"bldg_{i}_{j}"))
            except Exception as err:
                print(f"    WARNING: skipped {label} after retries: {err}", flush=True)
            time.sleep(1.2)

    return {"elements": list(elements_by_key.values())}


def classify_road(hw: str, name: str):
    lname = name.lower()
    if hw in ("trunk", "trunk_link") or "ring road" in lname or "चक्रपथ" in name:
        return "main", 16.0
    if hw in ("primary", "primary_link"):
        return "main", 13.5
    if hw in ("secondary", "secondary_link"):
        return "main", 10.8
    if hw in ("tertiary", "tertiary_link", "unclassified"):
        return "secondary", 7.8
    if hw in ("residential", "living_street"):
        return "residential", 5.4
    if hw == "service":
        return "service", 3.8
    return "galli", 3.2


def estimate_height(tags: dict, seed: int) -> float:
    if "height" in tags:
        try:
            val = float(tags["height"].split()[0].replace("m", ""))
            return max(4.5, min(38.0, round(val, 1)))
        except ValueError:
            pass
    if "building:levels" in tags:
        try:
            levels = float(tags["building:levels"])
            return max(4.5, min(36.0, round(levels * 3.3, 1)))
        except ValueError:
            pass
    # Authentic Kathmandu 2.5 to 5.5 storey urban mix
    return round(7.5 + (seed % 5) * 3.1, 1)


def pick_style(tags: dict, seed: int) -> int:
    btype = tags.get("building", "")
    if btype in ("temple", "shrine", "religious") or tags.get("amenity") == "place_of_worship":
        return 4
    return seed % 4


def river_polyline_to_poly(pts, half_width=14.0):
    """Convert a river centerline polyline into a closed ribbon polygon."""
    if len(pts) < 2:
        return None
    left_pts = []
    right_pts = []
    for i, (x, z) in enumerate(pts):
        if i == 0:
            dx, dz = pts[1][0] - x, pts[1][1] - z
        elif i == len(pts) - 1:
            dx, dz = x - pts[-2][0], z - pts[-2][1]
        else:
            dx, dz = pts[i + 1][0] - pts[i - 1][0], pts[i + 1][1] - pts[i - 1][1]
        ln = math.hypot(dx, dz)
        if ln < 1e-4:
            continue
        nx, nz = -dz / ln, dx / ln
        left_pts.append((round(x + nx * half_width, 1), round(z + nz * half_width, 1)))
        right_pts.append((round(x - nx * half_width, 1), round(z - nz * half_width, 1)))
    if len(left_pts) < 2:
        return None
    poly = left_pts + list(reversed(right_pts))
    if polygon_area(poly) < 0:
        poly = list(reversed(poly))
    return poly


def main():
    osm = fetch_osm()
    nodes = {}
    for el in osm.get("elements", []):
        if el.get("type") == "node":
            nodes[el["id"]] = latlon_to_meters(el["lat"], el["lon"])

    # 28 Real Kathmandu Ring Road & Inner Valley Landmarks (exact GPS -> local meters)
    landmarks = [
        {"id": "baneshwor_chowk", "name": "New Baneshwor Chowk", "pos": [-22.9, 16.8]},
        {"id": "sansad_bhawan", "name": "Sansad Bhawan (Parliament)", "pos": [102.0, -58.0]},
        {"id": "akashe_pul", "name": "New Baneshwor Akashe Pul", "pos": [-68.0, 6.2]},
        {"id": "everest_hotel", "name": "The Everest Hotel", "pos": [-203.5, -104.1]},
        {"id": "eyeplex_mall", "name": "Eyeplex Mall (Baneshwor)", "pos": [61.5, -426.3]},
        {"id": "baneshwor_plaza", "name": "New Baneshwor Plaza", "pos": [-28.2, -198.1]},
        {"id": "civil_hospital", "name": "Civil Service Hospital", "pos": list(latlon_to_meters(27.6869, 85.3393))},
        {"id": "maitighar", "name": "Maitighar Mandala", "pos": [-1517.0, -673.0]},
        {"id": "singha_durbar", "name": "Singha Durbar", "pos": [-1346.0, -1101.2]},
        {"id": "durbar_marg", "name": "Durbar Marg", "pos": list(latlon_to_meters(27.7104, 85.3177))},
        {"id": "narayanhiti", "name": "Narayanhiti Palace", "pos": [-1756.0, -2852.0]},
        {"id": "nagpokhari", "name": "Nagpokhari", "pos": [-1130.0, -2790.0]},
        {"id": "naxal_bhagwati", "name": "Naxal Bhagwati Mandir", "pos": [-676.0, -2695.5]},
        {"id": "kamalpokhari", "name": "Kamalpokhari", "pos": [-1026.7, -2478.7]},
        {"id": "sajan_garage", "name": "Sajan's Garage (Baneshwor)", "pos": list(latlon_to_meters(27.6852, 85.3324))},
        # Inner Kathmandu Iconic Landmarks
        {"id": "dharahara", "name": "Dharahara Tower (Sundhara)", "pos": list(latlon_to_meters(27.7006, 85.3118))},
        {"id": "ghantaghar", "name": "Ghantaghar (Clock Tower)", "pos": list(latlon_to_meters(27.70751, 85.31682))},
        {"id": "ratna_park", "name": "Ratna Park", "pos": list(latlon_to_meters(27.7065, 85.3148))},
        {"id": "fun_park", "name": "Kathmandu Fun Park", "pos": [-1715.0, -1425.0]},
        {"id": "shahid_gate", "name": "Shahid Gate", "pos": [-2052.8, -1236.6]},
        {"id": "dashrath_stadium", "name": "Dashrath Rangasala Stadium", "pos": [-2062.1, -731.5]},
        {"id": "tripureshwor", "name": "Tripureshwor Chowk", "pos": [-2135.3, -610.0]},
        {"id": "thapathali", "name": "Thapathali Chowk", "pos": [-1790.0, -286.0]},
        {"id": "teku", "name": "Teku Chowk", "pos": [-3085.8, -762.5]},
        {"id": "kalimati", "name": "Kalimati Chowk", "pos": [-3566.8, -1115.0]},
        {"id": "kuleshwor", "name": "Kuleshwor", "pos": [-3610.8, -271.1]},
        {"id": "basantapur", "name": "Basantapur Durbar Square", "pos": list(latlon_to_meters(27.7042, 85.3066))},
        {"id": "asan", "name": "Asan Tole Bazaar", "pos": list(latlon_to_meters(27.7077, 85.3122))},
        {"id": "thamel", "name": "Thamel Chowk", "pos": list(latlon_to_meters(27.7154, 85.3123))},
        # Sacred World Heritage Stupas & Durbar Squares
        {"id": "swayambhunath", "name": "Swayambhunath Stupa", "pos": list(latlon_to_meters(27.7149, 85.2903))},
        {"id": "boudhanath", "name": "Boudhanath Great Stupa", "pos": list(latlon_to_meters(27.7215, 85.3620))},
        {"id": "pashupatinath", "name": "Pashupatinath Temple", "pos": list(latlon_to_meters(27.7104, 85.3487))},
        {"id": "patan_durbar", "name": "Patan Durbar Square", "pos": list(latlon_to_meters(27.6727, 85.3253))},
        # Full Ring Road (Chakra Path) Major Chowks & Airport
        {"id": "koteshwor", "name": "Koteshwor Chowk (Ring Road)", "pos": list(latlon_to_meters(27.6780, 85.3496))},
        {"id": "tinkune", "name": "Tinkune Park", "pos": list(latlon_to_meters(27.6855, 85.3490))},
        {"id": "airport", "name": "Tribhuvan Int'l Airport", "pos": list(latlon_to_meters(27.6966, 85.3591))},
        {"id": "chabahil", "name": "Chabahil Chowk (Ring Road)", "pos": list(latlon_to_meters(27.7166, 85.3468))},
        {"id": "maharajgunj", "name": "Narayan Gopal Chowk (Ring Road)", "pos": list(latlon_to_meters(27.7376, 85.3304))},
        {"id": "gongabu", "name": "Gongabu Bus Park (Ring Road)", "pos": list(latlon_to_meters(27.7355, 85.3156))},
        {"id": "balaju", "name": "Balaju Chowk (Ring Road)", "pos": list(latlon_to_meters(27.7324, 85.3036))},
        {"id": "kalanki", "name": "Kalanki Chowk (Ring Road)", "pos": list(latlon_to_meters(27.6933, 85.2816))},
        {"id": "balkhu", "name": "Balkhu Chowk (Ring Road)", "pos": list(latlon_to_meters(27.6844, 85.2974))},
        {"id": "ekantakuna", "name": "Ekantakuna (Ring Road)", "pos": list(latlon_to_meters(27.6669, 85.3099))},
        {"id": "satdobato", "name": "Satdobato Chowk (Ring Road)", "pos": list(latlon_to_meters(27.6588, 85.3248))},
        {"id": "gwarko", "name": "Gwarko Overpass (Ring Road)", "pos": list(latlon_to_meters(27.6669, 85.3324))},
    ]

    # Clear generic OSM footprints right where custom hero .glb monuments stand
    hero_clear_zones = [
        (latlon_to_meters(27.6904, 85.3353), 46.0),  # Sansad Bhawan
        (latlon_to_meters(27.6869, 85.3393), 34.0),  # Civil Hospital
        (latlon_to_meters(27.6943, 85.3219), 22.0),  # Maitighar Mandala
        (latlon_to_meters(27.6980, 85.3242), 62.0),  # Singha Durbar
        (latlon_to_meters(27.7150, 85.3183), 58.0),  # Narayanhiti Palace
        (latlon_to_meters(27.7006, 85.3118), 26.0),  # Dharahara Tower
        (latlon_to_meters(27.7063, 85.3156), 20.0),  # Ghantaghar
        ((-2052.8, -1236.6), 18.0),                  # Shahid Gate
        ((-2062.1, -731.5), 64.0),                   # Dashrath Rangasala Stadium
        (latlon_to_meters(27.7077, 85.3122), 18.0),  # Asan Temple
        (latlon_to_meters(27.7042, 85.3066), 24.0),  # Basantapur Temple
        (latlon_to_meters(27.6727, 85.3253), 24.0),  # Patan Durbar Temple
        (latlon_to_meters(27.7149, 85.2903), 38.0),  # Swayambhunath Stupa
        (latlon_to_meters(27.7215, 85.3620), 46.0),  # Boudhanath Stupa
        (latlon_to_meters(27.7104, 85.3487), 24.0),  # Pashupatinath Temple
    ]

    # High-detail hubs where we preserve smaller dense traditional buildings
    dense_hubs = [
        latlon_to_meters(27.6884, 85.3358),  # Baneshwor
        latlon_to_meters(27.7077, 85.3122),  # Asan / Thamel / Sundhara
        latlon_to_meters(27.6727, 85.3253),  # Patan
        latlon_to_meters(27.7215, 85.3620),  # Boudha
        latlon_to_meters(27.7149, 85.2903),  # Swayambhu
    ]

    def inside_hero_zone(cx, cz):
        for (hx, hz), rad in hero_clear_zones:
            if math.hypot(cx - hx, cz - hz) < rad:
                return True
        return False

    def near_dense_hub(cx, cz):
        for hx, hz in dense_hubs:
            if math.hypot(cx - hx, cz - hz) < 1100.0:
                return True
        return False

    roads = []
    raw_buildings = []  # (priority_score, building_dict)
    parks = []
    waters = []

    for el in osm.get("elements", []):
        if el.get("type") != "way":
            continue
        tags = el.get("tags", {})
        nd_ids = el.get("nodes", [])
        pts = [nodes[nid] for nid in nd_ids if nid in nodes]
        if len(pts) < 2:
            continue

        if "highway" in tags:
            name = tags.get("name", "")
            kind, width = classify_road(tags["highway"], name)
            spts = simplify_polyline(pts, 4.5 if kind in ("main", "secondary") else 6.0)
            if len(spts) >= 2:
                roads.append({
                    "kind": kind,
                    "width": width,
                    "name": name,
                    "pts": spts,
                })
        elif "building" in tags and len(pts) >= 4:
            if pts[0] == pts[-1]:
                pts = pts[:-1]
            if len(pts) < 3 or len(pts) > 16:
                continue
            area = abs(polygon_area(pts))
            cx, cz = poly_center(pts)
            min_area = 42.0 if near_dense_hub(cx, cz) else 72.0
            if area < min_area or area > 26000.0:
                continue
            if inside_hero_zone(cx, cz):
                continue
            if polygon_area(pts) < 0:
                pts = list(reversed(pts))
            seed = el["id"] % 997
            bdict = {
                "h": estimate_height(tags, seed),
                "style": pick_style(tags, seed),
                "pts": pts,
            }
            # Prioritize larger footprints + hub proximity if capping for 8GB RAM
            hub_bonus = 220.0 if near_dense_hub(cx, cz) else 0.0
            raw_buildings.append((area + hub_bonus, bdict))
        elif tags.get("leisure") in ("park", "garden", "pitch") and len(pts) >= 4:
            if pts[0] == pts[-1]:
                pts = pts[:-1]
            if len(pts) >= 3 and abs(polygon_area(pts)) >= 120.0:
                if polygon_area(pts) < 0:
                    pts = list(reversed(pts))
                parks.append({"name": tags.get("name", "Park"), "pts": pts})
        elif tags.get("natural") == "water" and len(pts) >= 4:
            if pts[0] == pts[-1]:
                pts = pts[:-1]
            if len(pts) >= 3 and abs(polygon_area(pts)) >= 80.0:
                if polygon_area(pts) < 0:
                    pts = list(reversed(pts))
                waters.append({"name": tags.get("name", "Pond"), "pts": pts})
        elif tags.get("waterway") == "river":
            rpts = simplify_polyline(pts, 12.0)
            rname = tags.get("name", "River")
            hw = 15.0 if "bagmati" in rname.lower() else 10.0
            rpoly = river_polyline_to_poly(rpts, hw)
            if rpoly and len(rpoly) >= 4:
                waters.append({"name": rname, "pts": rpoly})

    if len(raw_buildings) > MAX_BUILDINGS:
        print(f"  Trimming {len(raw_buildings)} buildings -> {MAX_BUILDINGS} largest/core footprints for 8GB RAM...")
        raw_buildings.sort(key=lambda pair: pair[0], reverse=True)
        raw_buildings = raw_buildings[:MAX_BUILDINGS]
    buildings = [b for _, b in raw_buildings]

    out = {
        "meta": {
            "name": "Kathmandu Valley (Full Ring Road - Chakra Path)",
            "center_lat": CENTER_LAT,
            "center_lon": CENTER_LON,
            "bounds": {
                "min_x": latlon_to_meters(SOUTH, WEST)[0],
                "max_x": latlon_to_meters(NORTH, EAST)[0],
                "min_z": latlon_to_meters(NORTH, EAST)[1],
                "max_z": latlon_to_meters(SOUTH, WEST)[1],
            },
        },
        "landmarks": landmarks,
        "roads": roads,
        "buildings": buildings,
        "parks": parks,
        "waters": waters,
    }

    out_path = os.path.join("assets", "maps", "act1_kathmandu.json")
    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(out, f, separators=(",", ":"))

    size_mb = os.path.getsize(out_path) / (1024.0 * 1024.0)
    print(f"Wrote {out_path} ({size_mb:.2f} MB)")
    print(f"  Bounds X:  {out['meta']['bounds']['min_x']} .. {out['meta']['bounds']['max_x']}")
    print(f"  Bounds Z:  {out['meta']['bounds']['min_z']} .. {out['meta']['bounds']['max_z']}")
    print(f"  Landmarks: {len(landmarks)}")
    print(f"  Roads:     {len(roads)}")
    print(f"  Buildings: {len(buildings)}")
    print(f"  Parks:     {len(parks)}")
    print(f"  Waters:    {len(waters)}")


if __name__ == "__main__":
    main()
