#!/usr/bin/env python3
"""
Bake CharacterArmature's static (rotation, scale=100) directly into the skeleton's
Root joint & joint translations so Raylib 5.5's LoadGLTF / LoadModelAnimationsGLTF
(which starts at skin.joints[0] and ignores parent node transforms) skins every
Quaternius character GLB with 100% anatomical accuracy!
"""
import glob
import json
import math
import os
import shutil
import struct


def quat_mul(a, b):
    ax, ay, az, aw = a
    bx, by, bz, bw = b
    return [
        aw * bx + ax * bw + ay * bz - az * by,
        aw * by - ax * bz + ay * bw + az * bx,
        aw * bz + ax * by - ay * bx + az * bw,
        aw * bw - ax * bx - ay * by - az * bz,
    ]


def quat_rot_vec(q, v):
    qx, qy, qz, qw = q
    vx, vy, vz = v
    # v' = v + 2 * cross(q.xyz, cross(q.xyz, v) + qw * v)
    tx = 2.0 * (qy * vz - qz * vy)
    ty = 2.0 * (qz * vx - qx * vz)
    tz = 2.0 * (qx * vy - qy * vx)
    return [
        vx + qw * tx + (qy * tz - qz * ty),
        vy + qw * ty + (qz * tx - qx * tz),
        vz + qw * tz + (qx * ty - qy * tx),
    ]


def bake_glb(path):
    with open(path, "rb") as f:
        magic, version, total_len = struct.unpack("<4sII", f.read(12))
        assert magic == b"glTF"
        json_len, json_type = struct.unpack("<II", f.read(8))
        assert json_type == 0x4E4F534A
        g = json.loads(f.read(json_len).decode("utf-8"))
        bin_len, bin_type = struct.unpack("<II", f.read(8))
        assert bin_type == 0x004E4942
        bin_data = bytearray(f.read(bin_len))

    # Find parent of skin.joints[0] (CharacterArmature)
    skin = g["skins"][0]
    joints = skin["joints"]
    joint_set = set(joints)
    root_joint = joints[0]

    parent_of = {}
    for pi, n in enumerate(g["nodes"]):
        for ch in n.get("children", []):
            parent_of[ch] = pi

    arm_idx = parent_of.get(root_joint)
    if arm_idx is None:
        print(f"[Skip] {path}: root joint has no parent")
        return

    arm = g["nodes"][arm_idx]
    s_arm = arm.get("scale", [1.0, 1.0, 1.0])
    q_arm = arm.get("rotation", [0.0, 0.0, 0.0, 1.0])
    t_arm = arm.get("translation", [0.0, 0.0, 0.0])

    s_factor = (s_arm[0] + s_arm[1] + s_arm[2]) / 3.0
    if abs(s_factor - 1.0) < 0.01 and abs(q_arm[3] - 1.0) < 0.01:
        print(f"[Skip] {path}: already baked (scale={s_arm}, rot={q_arm})")
        return

    print(f"[Bake] {path}: arm={arm.get('name')} scale={s_factor:.2f} rot={[round(x,3) for x in q_arm]}")

    # 1. Transform Root joint node TRS
    rn = g["nodes"][root_joint]
    rt = rn.get("translation", [0.0, 0.0, 0.0])
    rq = rn.get("rotation", [0.0, 0.0, 0.0, 1.0])
    new_rt = quat_rot_vec(q_arm, [rt[0] * s_factor, rt[1] * s_factor, rt[2] * s_factor])
    rn["translation"] = [new_rt[0] + t_arm[0], new_rt[1] + t_arm[1], new_rt[2] + t_arm[2]]
    rn["rotation"] = quat_mul(q_arm, rq)

    # 2. Scale all non-root joint node translations by s_factor
    for j in joints[1:]:
        jn = g["nodes"][j]
        if "translation" in jn:
            t = jn["translation"]
            jn["translation"] = [t[0] * s_factor, t[1] * s_factor, t[2] * s_factor]

    # 3. Transform animation buffer accessors targeting joints (avoid double-patching shared accessors!)
    patched_trans_root = set()
    patched_rot_root = set()
    patched_trans_child = set()

    def get_acc_slice(acc_idx):
        acc = g["accessors"][acc_idx]
        bv = g["bufferViews"][acc["bufferView"]]
        offset = bv.get("byteOffset", 0) + acc.get("byteOffset", 0)
        count = acc["count"]
        stride = bv.get("byteStride")
        return acc, offset, count, stride

    for anim in g.get("animations", []):
        for ch in anim.get("channels", []):
            tgt = ch.get("target", {})
            nid = tgt.get("node")
            p = tgt.get("path")
            if nid not in joint_set:
                continue
            acc_idx = anim["samplers"][ch["sampler"]]["output"]
            if nid == root_joint and p == "translation":
                if acc_idx in patched_trans_root:
                    continue
                patched_trans_root.add(acc_idx)
                acc, off, cnt, stride = get_acc_slice(acc_idx)
                step = stride if stride else 12
                mn = [1e9, 1e9, 1e9]
                mx = [-1e9, -1e9, -1e9]
                for i in range(cnt):
                    pos = off + i * step
                    vx, vy, vz = struct.unpack_from("<3f", bin_data, pos)
                    nv = quat_rot_vec(q_arm, [vx * s_factor, vy * s_factor, vz * s_factor])
                    nv = [nv[0] + t_arm[0], nv[1] + t_arm[1], nv[2] + t_arm[2]]
                    struct.pack_into("<3f", bin_data, pos, *nv)
                    for k in range(3):
                        mn[k] = min(mn[k], nv[k])
                        mx[k] = max(mx[k], nv[k])
                if "min" in acc:
                    acc["min"] = mn
                if "max" in acc:
                    acc["max"] = mx
            elif nid == root_joint and p == "rotation":
                if acc_idx in patched_rot_root:
                    continue
                patched_rot_root.add(acc_idx)
                acc, off, cnt, stride = get_acc_slice(acc_idx)
                step = stride if stride else 16
                for i in range(cnt):
                    pos = off + i * step
                    q = list(struct.unpack_from("<4f", bin_data, pos))
                    nq = quat_mul(q_arm, q)
                    l = math.sqrt(sum(c * c for c in nq)) or 1.0
                    nq = [c / l for c in nq]
                    struct.pack_into("<4f", bin_data, pos, *nq)
            elif nid != root_joint and p == "translation":
                if acc_idx in patched_trans_child:
                    continue
                patched_trans_child.add(acc_idx)
                acc, off, cnt, stride = get_acc_slice(acc_idx)
                step = stride if stride else 12
                mn = [1e9, 1e9, 1e9]
                mx = [-1e9, -1e9, -1e9]
                for i in range(cnt):
                    pos = off + i * step
                    vx, vy, vz = struct.unpack_from("<3f", bin_data, pos)
                    nv = [vx * s_factor, vy * s_factor, vz * s_factor]
                    struct.pack_into("<3f", bin_data, pos, *nv)
                    for k in range(3):
                        mn[k] = min(mn[k], nv[k])
                        mx[k] = max(mx[k], nv[k])
                if "min" in acc:
                    acc["min"] = mn
                if "max" in acc:
                    acc["max"] = mx

    # 4. Reset CharacterArmature to clean identity TRS!
    arm["scale"] = [1.0, 1.0, 1.0]
    arm["rotation"] = [0.0, 0.0, 0.0, 1.0]
    arm["translation"] = [0.0, 0.0, 0.0]

    # Write clean padded GLB
    json_bytes = json.dumps(g, separators=(",", ":")).encode("utf-8")
    while len(json_bytes) % 4 != 0:
        json_bytes += b" "
    while len(bin_data) % 4 != 0:
        bin_data += b"\x00"

    total = 12 + 8 + len(json_bytes) + 8 + len(bin_data)
    with open(path, "wb") as f:
        f.write(struct.pack("<4sII", b"glTF", 2, total))
        f.write(struct.pack("<II", len(json_bytes), 0x4E4F534A))
        f.write(json_bytes)
        f.write(struct.pack("<II", len(bin_data), 0x004E4942))
        f.write(bin_data)

    print(f"  -> Done! Root trans={[round(x,3) for x in rn['translation']]} rot={[round(x,3) for x in rn['rotation']]}")


if __name__ == "__main__":
    os.makedirs("/tmp/char_backup", exist_ok=True)
    for p in sorted(glob.glob("assets/models/char_*.glb")):
        bak = os.path.join("/tmp/char_backup", os.path.basename(p))
        if not os.path.exists(bak):
            shutil.copy2(p, bak)
        else:
            shutil.copy2(bak, p)
        bake_glb(p)
