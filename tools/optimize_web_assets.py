#!/usr/bin/env python3
"""
Optimize Kathmandu: Broken Meter assets for fast WebGL2 / Emscripten web delivery.
- Removes unused legacy police_jeep.glb (replaced by nepal_police_van.glb)
- Downscales embedded 2K-4K textures inside heavy vehicle GLBs to 512x512 JPEG/PNG
- Resizes assets/textures/*.jpg to 512x512 Q82 (matching runtime resolution)
- Compacts assets/maps/act1_kathmandu.json (0.1m precision + minified JSON)
"""

import json
import os
import struct
import subprocess
import tempfile


def optimize_glb_textures(path: str, max_dim: int = 512, quality: int = 82) -> None:
    if not os.path.exists(path):
        return
    orig_size = os.path.getsize(path)
    with open(path, "rb") as f:
        data = f.read()

    magic, version, total_len = struct.unpack_from("<III", data, 0)
    assert magic == 0x46546C67 and version == 2, f"Not a valid GLB 2.0: {path}"

    pos = 12
    json_len, json_type = struct.unpack_from("<II", data, pos)
    assert json_type == 0x4E4F534A
    gltf = json.loads(data[pos + 8 : pos + 8 + json_len].decode("utf-8"))
    pos += 8 + json_len

    if pos >= len(data):
        return
    bin_len, bin_type = struct.unpack_from("<II", data, pos)
    assert bin_type == 0x004E4942
    bin_data = data[pos + 8 : pos + 8 + bin_len]

    images = gltf.get("images", [])
    bvs = gltf.get("bufferViews", [])
    if not images:
        return

    # Map bufferView index -> replacement bytes + mimeType
    bv_to_img = {}
    for idx, img in enumerate(images):
        if "bufferView" in img:
            bv_idx = img["bufferView"]
            bv_to_img.setdefault(bv_idx, []).append(idx)

    new_chunks = bytearray()
    new_bvs = []
    with tempfile.TemporaryDirectory() as tmp:
        for bv_idx, bv in enumerate(bvs):
            old_off = bv.get("byteOffset", 0)
            old_len = bv["byteLength"]
            raw = bin_data[old_off : old_off + old_len]

            if bv_idx in bv_to_img and old_len > 24000:
                img_idx = bv_to_img[bv_idx][0]
                mime = images[img_idx].get("mimeType", "image/png")
                ext = ".jpg" if "jpeg" in mime else ".png"
                in_file = os.path.join(tmp, f"in_{bv_idx}{ext}")
                with open(in_file, "wb") as tf:
                    tf.write(raw)

                # Check if image actually uses alpha transparency
                has_alpha = False
                if ext == ".png":
                    res = subprocess.run(
                        ["magick", "identify", "-format", "%[opaque]", in_file],
                        capture_output=True, text=True
                    )
                    has_alpha = (res.stdout.strip().lower() == "false")

                out_ext = ".png" if has_alpha else ".jpg"
                out_mime = "image/png" if has_alpha else "image/jpeg"
                out_file = os.path.join(tmp, f"out_{bv_idx}{out_ext}")

                cmd = ["magick", in_file, "-resize", f"{max_dim}x{max_dim}>"]
                if has_alpha:
                    cmd += ["-strip", "PNG8:" + out_file]
                else:
                    cmd += ["-strip", "-quality", str(quality), out_file]
                r = subprocess.run(cmd, capture_output=True)
                if r.returncode == 0 and os.path.exists(out_file):
                    opt_bytes = open(out_file, "rb").read()
                    if len(opt_bytes) < len(raw):
                        raw = opt_bytes
                        for ii in bv_to_img[bv_idx]:
                            images[ii]["mimeType"] = out_mime

            # 4-byte align each bufferView cleanly
            while len(new_chunks) % 4 != 0:
                new_chunks.append(0)
            new_bv = dict(bv)
            new_bv["byteOffset"] = len(new_chunks)
            new_bv["byteLength"] = len(raw)
            new_chunks.extend(raw)
            new_bvs.append(new_bv)

    while len(new_chunks) % 4 != 0:
        new_chunks.append(0)

    gltf["bufferViews"] = new_bvs
    gltf["buffers"] = [{"byteLength": len(new_chunks)}]

    json_bytes = json.dumps(gltf, separators=(",", ":")).encode("utf-8")
    while len(json_bytes) % 4 != 0:
        json_bytes += b" "

    total = 12 + 8 + len(json_bytes) + 8 + len(new_chunks)
    out = bytearray()
    out.extend(struct.pack("<III", 0x46546C67, 2, total))
    out.extend(struct.pack("<II", len(json_bytes), 0x4E4F534A))
    out.extend(json_bytes)
    out.extend(struct.pack("<II", len(new_chunks), 0x004E4942))
    out.extend(new_chunks)

    if len(out) < orig_size:
        with open(path, "wb") as f:
            f.write(out)
        print(f"  [GLB] {os.path.basename(path):24s}: {orig_size/1e6:5.2f} MB -> {len(out)/1e6:5.2f} MB")
    else:
        print(f"  [GLB] {os.path.basename(path):24s}: kept {orig_size/1e6:5.2f} MB")


def optimize_textures() -> None:
    tex_dir = "assets/textures"
    for fn in sorted(os.listdir(tex_dir)):
        if not fn.lower().endswith((".jpg", ".jpeg", ".png")):
            continue
        p = os.path.join(tex_dir, fn)
        orig = os.path.getsize(p)
        tmp = p + ".opt.jpg"
        r = subprocess.run(
            ["magick", p, "-resize", "512x512>", "-strip", "-quality", "82", tmp],
            capture_output=True
        )
        if r.returncode == 0 and os.path.exists(tmp):
            new_sz = os.path.getsize(tmp)
            if new_sz < orig:
                os.replace(tmp, p)
                print(f"  [TEX] {fn:24s}: {orig/1e3:6.1f} KB -> {new_sz/1e3:5.1f} KB")
            else:
                os.remove(tmp)


def round_floats(obj):
    if isinstance(obj, float):
        v = round(obj, 1)
        return int(v) if v.is_integer() else v
    if isinstance(obj, list):
        return [round_floats(x) for x in obj]
    if isinstance(obj, dict):
        return {k: round_floats(v) for k, v in obj.items()}
    return obj


def optimize_map_json() -> None:
    p = "assets/maps/act1_kathmandu.json"
    if not os.path.exists(p):
        return
    orig = os.path.getsize(p)
    with open(p, "r", encoding="utf-8") as f:
        data = json.load(f)
    compacted = round_floats(data)
    out_str = json.dumps(compacted, separators=(",", ":"))
    with open(p, "w", encoding="utf-8") as f:
        f.write(out_str)
    new_sz = os.path.getsize(p)
    print(f"  [MAP] act1_kathmandu.json     : {orig/1e6:5.2f} MB -> {new_sz/1e6:5.2f} MB")


def main() -> None:
    print("Optimizing KTM: Broken Meter assets for WebGL2...")
    unused = "assets/models/police_jeep.glb"
    if os.path.exists(unused):
        sz = os.path.getsize(unused)
        os.remove(unused)
        print(f"  [DEL] {os.path.basename(unused):24s}: removed unused ({sz/1e6:.2f} MB saved)")

    for glb in [
        "assets/models/pulsar_bike.glb",
        "assets/models/maruti_taxi.glb",
        "assets/models/thug_suv.glb",
    ]:
        optimize_glb_textures(glb, max_dim=512, quality=82)

    optimize_textures()
    optimize_map_json()


if __name__ == "__main__":
    main()
