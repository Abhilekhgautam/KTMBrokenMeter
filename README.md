# Kathmandu: Broken Meter — Baneshwor to Narayanhiti

A lightweight **C++20 + Raylib** GTA: Chinatown Wars–style 2.5D/3D open-world game set on **real OpenStreetMap streets and buildings of Kathmandu**, starting right at **New Baneshwor Chowk** and stretching across **Sansad Bhawan**, **Civil Hospital**, **Maitighar Mandala**, **Singha Durbar**, **Durbar Marg**, and **Narayanhiti Palace**.

Built to run smoothly at 60 FPS on low-end laptops (**8 GB RAM, Intel UHD 620 integrated graphics**).

## Real Kathmandu Map & Hero 3D Landmarks
- **Real OpenStreetMap Corridor** (`assets/maps/act1_kathmandu.json`): **28,284 real Kathmandu buildings**, **1,918 real roads**, **65 parks**, and **26 water bodies**, spatially split into **350m × 350m GPU chunks** so only nearby blocks draw on Intel UHD 620.
- **Sculpted Binary `.glb` Landmarks** (`assets/models/`):
  - **Sansad Bhawan (Federal Parliament / BICC)** right across from New Baneshwor Chowk
  - **Civil Service Hospital** (Minbhawan / New Baneshwor) with glowing red **+** emblem (also acts as Bikram's hospital respawn!)
  - **Maitighar Mandala** circular stepped monument
  - **Singha Durbar** grand white neoclassical Rana Palace, courtyard & main gate archway
  - **Narayanhiti Palace Museum** modernist palace & tall central stepped tower at north Durbar Marg
  - **Sajan's Garage** (Baneshwor side street) & **Durbar Marg Welcome Arch**
- **6 Sculpted Nepali Vehicles** (`.glb`): Bikram's Maruti 800 Taxi, Ratna Park/Baneshwor Microbus, Khane Pani Water Tanker, Pulsar 220F, Nepal Police Patrol Jeep, Black Scorpio SUV.
- **Dynamic Dusk & Load-Shedding Facades**: UV-mapped windows across all 28,284 buildings glow warm gold at dusk and snap dark into dim inverter tube lights during **Load-Shedding (`L`)**.

## Act 1 Story Missions (Starting at New Baneshwor Chowk)
1. **Repossession at Baneshwor Chowk**: Fight off 2 loan-shark goons outside Sansad Bhawan trying to seize Baba's Maruti taxi.
2. **Mission 1 — Night Shift**: Drive past Maitighar Mandala & Singha Durbar to Durbar Marg (near Narayanhiti) to pick up Kancha's club manager, survive a sudden **Load-Shedding** power cut & Black Scorpio chase, and race back to Sajan's Garage.
3. **Mission 2 — Dry Season**: Hijack a guarded rival **Water Tanker** outside **Civil Hospital** and haul it past Baneshwor & Maitighar to Kancha's **Singha Durbar** depot.
4. **Mission 3 — Route War**: Smash 3 rival **Microbuses** hogging New Baneshwor Chowk outside Sansad Bhawan, then grab a stolen **Pulsar 220F** and escape DSP Kiran's 3-star Nepal Police chase back to Sajan's Garage!
5. **Act 1 Finale & Free Roam**: Pratap Jung doubles your interest overnight and summons you to Durbar Marg—unlocking full Kathmandu Free Roam + repeatable Broken Meter taxi jobs.

## Controls

| Key | Action |
| :--- | :--- |
| `W A S D` / Arrows | Walk / Drive |
| `F` | Enter / Exit / Hijack nearest vehicle |
| `SPACE` / Left Click | Punch / Smash Microbus (on foot) / Handbrake Drift (driving) |
| `X` / Right Click | Nepali double-tone horn |
| `1` – `5` | Quick Visit: `1` Baneshwor/Sansad, `2` Civil Hospital, `3` Maitighar, `4` Singha Durbar, `5` Narayanhiti Palace |
| `SHIFT` | Sprint on foot |
| `Q` / `E` & Scroll | Rotate & Zoom camera |
| `L` | Toggle **Load-Shedding** (power cut + bright headlight beams) |
| `M` | Toggle Taxi Meter (inside Maruti Taxi) |
| `U` / `J` / `K` | Toggle Kathmandu FM Radio / Next station / Next track |
| `N` | Mute / Unmute audio |
| `R` | Free repair at Sajan's Garage |
| `F9` | Jump to next Act 1 mission |
| `H` | Show / Hide controls |

## Custom Kathmandu FM Radio Music
Drop `.mp3`, `.ogg`, `.wav`, or `.flac` files into `assets/music/` (or organize subdirectories as separate tunable FM stations). On the **WebGL2** build, any tracks in `assets/music/` are bundled automatically at build time, and players can also click **`+ FM MUSIC`** or drag-and-drop audio files directly onto the browser window at runtime.

## Build & Run (Native Desktop)

```bash
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
./build/KTMBrokenMeter
```

## Build & Run (WebGL2 / Browser)

Requires the [Emscripten SDK (`emsdk`)](https://emscripten.org/docs/getting_started/downloads.html):

```bash
# Build into build-web/ and stage static files in _site/
./tools/build_web.sh

# Build and immediately serve locally at http://127.0.0.1:8080/
./tools/build_web.sh --serve
```

The staged `_site/` folder (`index.html`, `KTMBrokenMeter.js`, `KTMBrokenMeter.wasm`, `KTMBrokenMeter.data`, `.nojekyll`) is ready for any static host or GitHub Pages (automated via `.github/workflows/deploy-pages.yml`).

