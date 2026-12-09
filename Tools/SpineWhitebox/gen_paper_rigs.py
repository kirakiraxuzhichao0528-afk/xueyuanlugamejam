# -*- coding: utf-8 -*-
"""生成白盒用的 Spine 4.3 白纸片占位资源：猫、元素精灵、大本营。

输出到 Art/Spine/Whitebox/：paper.png、paper.atlas、cat.json、spirit.json、base.json。
纸片是白色带浅灰边，属性颜色在运行时染色。四肢不连躯干，和正式美术的拆法一致。

用法：py -3 Tools/SpineWhitebox/gen_paper_rigs.py
"""
import json
import math
import os
import struct
import zlib

SPINE_VERSION = "4.3.75"
ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT_DIR = os.path.join(ROOT, "Art", "Spine", "Whitebox")

ATLAS_W, ATLAS_H = 256, 128
SUPERSAMPLE = 4
PAPER = (255, 255, 255)
EDGE = (190, 190, 186)
INK = (60, 60, 58)
EDGE_PX = 2.0


# ---------- 形状（返回点到边界的有符号距离，负为内部，单位：像素） ----------

def sd_ellipse(px, py, cx, cy, rx, ry):
    nx, ny = (px - cx) / rx, (py - cy) / ry
    d = math.hypot(nx, ny)
    return (d - 1.0) * min(rx, ry)


def sd_round_rect(px, py, cx, cy, hw, hh, r):
    qx, qy = abs(px - cx) - hw + r, abs(py - cy) - hh + r
    ox, oy = max(qx, 0.0), max(qy, 0.0)
    return math.hypot(ox, oy) + min(max(qx, qy), 0.0) - r


def sd_diamond(px, py, cx, cy, hw, hh):
    return (abs(px - cx) / hw + abs(py - cy) / hh - 1.0) * min(hw, hh) * 0.7071


def sd_triangle_up(px, py, cx, cy, hw, hh):
    # 底边在下、尖朝上（图像坐标 y 向下）
    top, bottom = cy - hh, cy + hh
    t = (py - top) / (2 * hh)
    half = hw * max(t, 0.0)
    return max((abs(px - cx) - half) * 0.8, top - py, py - bottom)


# 区域：名字、在图集里的矩形 (x, y, w, h)、形状、是否只用墨色
REGIONS = [
    ("circle", (0, 0, 64, 64), lambda x, y: sd_ellipse(x, y, 32, 32, 30, 30), False),
    ("body", (64, 0, 56, 64), lambda x, y: sd_round_rect(x, y, 28, 32, 26, 30, 14), False),
    ("diamond", (120, 0, 64, 64), lambda x, y: sd_diamond(x, y, 32, 32, 30, 30), False),
    ("limb", (184, 0, 28, 40), lambda x, y: sd_ellipse(x, y, 14, 20, 12, 18), False),
    ("ear", (212, 0, 32, 32), lambda x, y: sd_triangle_up(x, y, 16, 16, 14, 14), False),
    ("tail", (0, 64, 20, 64), lambda x, y: sd_round_rect(x, y, 10, 32, 8, 30, 8), False),
    ("block", (20, 64, 64, 56), lambda x, y: sd_round_rect(x, y, 32, 28, 30, 26, 6), False),
    ("barrel", (84, 64, 48, 20), lambda x, y: sd_round_rect(x, y, 24, 10, 22, 8, 4), False),
    ("eye", (132, 64, 12, 12), lambda x, y: sd_ellipse(x, y, 6, 6, 5, 5), True),
]


def render_atlas():
    rgba = bytearray(ATLAS_W * ATLAS_H * 4)
    for _name, (rx, ry, rw, rh), sdf, ink in REGIONS:
        for j in range(rh):
            for i in range(rw):
                fill = edge = 0
                for sj in range(SUPERSAMPLE):
                    for si in range(SUPERSAMPLE):
                        x = i + (si + 0.5) / SUPERSAMPLE
                        y = j + (sj + 0.5) / SUPERSAMPLE
                        d = sdf(x, y)
                        if d <= 0:
                            fill += 1
                            if d > -EDGE_PX:
                                edge += 1
                n = SUPERSAMPLE * SUPERSAMPLE
                if fill == 0:
                    continue
                a = fill / n
                if ink:
                    col = INK
                else:
                    t = edge / fill
                    col = tuple(round(PAPER[k] * (1 - t) + EDGE[k] * t) for k in range(3))
                o = ((ry + j) * ATLAS_W + (rx + i)) * 4
                rgba[o:o + 4] = bytes((col[0], col[1], col[2], round(a * 255)))
    return rgba


def write_png(path, w, h, rgba):
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw += rgba[y * w * 4:(y + 1) * w * 4]

    def chunk(tag, data):
        c = struct.pack(">I", len(data)) + tag + data
        return c + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n"
    png += chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(bytes(raw), 9))
    png += chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def write_atlas(path):
    lines = ["paper.png", f"\tsize: {ATLAS_W}, {ATLAS_H}", "\tfilter: Linear, Linear"]
    for name, (x, y, w, h), _sdf, _ink in REGIONS:
        lines.append(name)
        lines.append(f"\tbounds: {x}, {y}, {w}, {h}")
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")


def region_size(name):
    for n, (_x, _y, w, h), _sdf, _ink in REGIONS:
        if n == name:
            return w, h
    raise KeyError(name)


# ---------- 骨骼数据 ----------

def att(region, x=0.0, y=0.0, scale=1.0, rotation=0.0):
    w, h = region_size(region)
    a = {"width": w, "height": h}
    if x:
        a["x"] = x
    if y:
        a["y"] = y
    if scale != 1.0:
        a["scaleX"] = scale
        a["scaleY"] = scale
    if rotation:
        a["rotation"] = rotation
    return a


def keys(prop, frames):
    """frames: [(time, value_or_dict)]。prop 为 rotate 时 value 是数；translate/scale 时是 (x, y)。"""
    out = []
    for t, v in frames:
        k = {}
        if t:
            k["time"] = round(t, 4)
        if prop == "rotate":
            if v:
                k["value"] = v
        else:
            x, y = v
            default = 1.0 if prop == "scale" else 0.0
            if x != default:
                k["x"] = x
            if y != default:
                k["y"] = y
        out.append(k)
    return out


def rgba_keys(frames):
    out = []
    for t, c in frames:
        k = {"color": c}
        if t:
            k["time"] = round(t, 4)
        out.append(k)
    return out


def skeleton(name, bones, slots, attachments, animations, height):
    return {
        "skeleton": {"hash": name, "spine": SPINE_VERSION, "x": -60, "y": 0, "width": 120,
                     "height": height, "images": "./", "audio": None},
        "bones": bones,
        "slots": slots,
        "skins": [{"name": "default", "attachments": attachments}],
        "animations": animations,
    }


def flash_and_fade(slot_names):
    hit = {s: {"rgba": rgba_keys([(0, "ff9a9aff"), (0.3, "ffffffff")])} for s in slot_names}
    die = {s: {"rgba": rgba_keys([(0, "ffffffff"), (0.5, "ffffff00")])} for s in slot_names}
    return hit, die


def build_cat():
    bones = [
        {"name": "root"},
        {"name": "body", "parent": "root", "y": 44},
        {"name": "head", "parent": "body", "y": 48},
        {"name": "ear_l", "parent": "head", "x": -17, "y": 24},
        {"name": "ear_r", "parent": "head", "x": 17, "y": 24},
        {"name": "arm_l", "parent": "body", "x": -36, "y": 4},
        {"name": "arm_r", "parent": "body", "x": 36, "y": 4},
        {"name": "leg_l", "parent": "root", "x": -14, "y": 10},
        {"name": "leg_r", "parent": "root", "x": 14, "y": 10},
        {"name": "tail", "parent": "body", "x": -24, "y": -14, "rotation": 35},
    ]
    order = [
        ("tail", "tail", "tail"), ("leg_l", "leg_l", "limb"), ("leg_r", "leg_r", "limb"),
        ("body", "body", "body"), ("ear_l", "ear_l", "ear"), ("ear_r", "ear_r", "ear"),
        ("head", "head", "circle"), ("eye_l", "head", "eye"), ("eye_r", "head", "eye"),
        ("arm_l", "arm_l", "limb"), ("arm_r", "arm_r", "limb"),
    ]
    slots = [{"name": s, "bone": b, "attachment": r} for s, b, r in order]
    attachments = {
        "tail": {"tail": att("tail", y=26)},
        "leg_l": {"limb": att("limb", scale=0.8)},
        "leg_r": {"limb": att("limb", scale=0.8)},
        "body": {"body": att("body", scale=0.85)},
        "ear_l": {"ear": att("ear", rotation=12)},
        "ear_r": {"ear": att("ear", rotation=-12)},
        "head": {"circle": att("circle", scale=0.9)},
        "eye_l": {"eye": att("eye", x=-10, y=2)},
        "eye_r": {"eye": att("eye", x=10, y=2)},
        "arm_l": {"limb": att("limb", scale=0.7)},
        "arm_r": {"limb": att("limb", scale=0.7)},
    }
    all_slots = [s for s, _b, _r in order]
    hit_slots, die_slots = flash_and_fade(all_slots)
    animations = {
        "idle": {"bones": {
            "body": {"translate": keys("translate", [(0, (0, 0)), (0.6, (0, 3)), (1.2, (0, 0))])},
            "head": {"rotate": keys("rotate", [(0, -3), (0.6, 3), (1.2, -3)])},
            "arm_l": {"translate": keys("translate", [(0, (0, 0)), (0.6, (0, 4)), (1.2, (0, 0))])},
            "arm_r": {"translate": keys("translate", [(0, (0, 4)), (0.6, (0, 0)), (1.2, (0, 4))])},
            "tail": {"rotate": keys("rotate", [(0, 0), (0.6, -12), (1.2, 0)])},
        }},
        "move": {"bones": {
            "body": {"translate": keys("translate", [(0, (0, 0)), (0.2, (0, 14)), (0.4, (0, 0))])},
            "leg_l": {"translate": keys("translate", [(0, (0, 0)), (0.2, (-4, 8)), (0.4, (0, 0))])},
            "leg_r": {"translate": keys("translate", [(0, (0, 0)), (0.2, (4, 8)), (0.4, (0, 0))])},
            "arm_l": {"translate": keys("translate", [(0, (0, 0)), (0.2, (-6, 8)), (0.4, (0, 0))])},
            "arm_r": {"translate": keys("translate", [(0, (0, 0)), (0.2, (6, 8)), (0.4, (0, 0))])},
        }},
        "attack": {"bones": {
            "body": {"translate": keys("translate", [(0, (0, 0)), (0.12, (-6, 0)), (0.2, (16, 2)), (0.35, (0, 0))])},
            "arm_r": {"translate": keys("translate", [(0, (0, 0)), (0.12, (-4, 0)), (0.2, (24, 6)), (0.35, (0, 0))])},
        }},
        "hit": {"slots": hit_slots, "bones": {
            "body": {"scale": keys("scale", [(0, (1.18, 0.82)), (0.3, (1.0, 1.0))])},
            "head": {"translate": keys("translate", [(0, (-6, -4)), (0.3, (0, 0))])},
        }},
        "die": {"slots": die_slots, "bones": {
            "root": {"scale": keys("scale", [(0, (1.0, 1.0)), (0.5, (1.3, 0.1))])},
        }},
        "merge": {"bones": {
            "root": {"scale": keys("scale", [(0, (1.0, 1.0)), (0.15, (1.35, 1.35)), (0.4, (1.0, 1.0))])},
            "head": {"rotate": keys("rotate", [(0, 0), (0.15, 15), (0.3, -10), (0.4, 0)])},
        }},
    }
    return skeleton("paper-cat", bones, slots, attachments, animations, 130)


def build_spirit():
    bones = [
        {"name": "root"},
        {"name": "core", "parent": "root", "y": 52},
        {"name": "shard_l", "parent": "core", "x": -40, "y": -6},
        {"name": "shard_r", "parent": "core", "x": 40, "y": -6},
    ]
    order = [("shard_l", "shard_l", "diamond"), ("shard_r", "shard_r", "diamond"),
             ("core", "core", "diamond"), ("eye_l", "core", "eye"), ("eye_r", "core", "eye")]
    slots = [{"name": s, "bone": b, "attachment": r} for s, b, r in order]
    attachments = {
        "shard_l": {"diamond": att("diamond", scale=0.35)},
        "shard_r": {"diamond": att("diamond", scale=0.35)},
        "core": {"diamond": att("diamond", scale=1.1)},
        "eye_l": {"eye": att("eye", x=-9, y=4)},
        "eye_r": {"eye": att("eye", x=9, y=4)},
    }
    hit_slots, die_slots = flash_and_fade([s for s, _b, _r in order])
    animations = {
        "idle": {"bones": {
            "core": {"translate": keys("translate", [(0, (0, 0)), (0.7, (0, 6)), (1.4, (0, 0))])},
            "shard_l": {"translate": keys("translate", [(0, (0, 0)), (0.7, (0, -6)), (1.4, (0, 0))]),
                        "rotate": keys("rotate", [(0, 0), (1.4, 360)])},
            "shard_r": {"translate": keys("translate", [(0, (0, -6)), (0.7, (0, 0)), (1.4, (0, -6))]),
                        "rotate": keys("rotate", [(0, 0), (1.4, -360)])},
        }},
        "move": {"bones": {
            "core": {"translate": keys("translate", [(0, (0, 0)), (0.2, (0, 12)), (0.4, (0, 0))]),
                     "rotate": keys("rotate", [(0, 0), (0.2, 8), (0.4, 0)])},
        }},
        "attack": {"bones": {
            "core": {"translate": keys("translate", [(0, (0, 0)), (0.12, (-8, 0)), (0.2, (20, 0)), (0.35, (0, 0))])},
            "shard_r": {"translate": keys("translate", [(0, (0, 0)), (0.2, (22, 0)), (0.35, (0, 0))])},
        }},
        "hit": {"slots": hit_slots, "bones": {
            "core": {"scale": keys("scale", [(0, (1.2, 0.8)), (0.3, (1.0, 1.0))])},
        }},
        "die": {"slots": die_slots, "bones": {
            "root": {"scale": keys("scale", [(0, (1.0, 1.0)), (0.5, (0.1, 1.4))])},
        }},
        "merge": {"bones": {
            "root": {"scale": keys("scale", [(0, (1.0, 1.0)), (0.15, (1.35, 1.35)), (0.4, (1.0, 1.0))])},
        }},
    }
    return skeleton("paper-spirit", bones, slots, attachments, animations, 120)


def build_base():
    bones = [
        {"name": "root"},
        {"name": "tower", "parent": "root", "y": 30},
        {"name": "barrel", "parent": "tower", "x": 34, "y": 18},
    ]
    order = [("barrel", "barrel", "barrel"), ("tower", "tower", "block")]
    slots = [{"name": s, "bone": b, "attachment": r} for s, b, r in order]
    attachments = {
        "barrel": {"barrel": att("barrel")},
        "tower": {"block": att("block", scale=1.1)},
    }
    hit_slots, die_slots = flash_and_fade([s for s, _b, _r in order])
    animations = {
        "idle": {"bones": {
            "barrel": {"rotate": keys("rotate", [(0, 0), (1.0, 6), (2.0, 0)])},
        }},
        "attack": {"bones": {
            "barrel": {"translate": keys("translate", [(0, (0, 0)), (0.08, (-12, 0)), (0.35, (0, 0))])},
            "tower": {"scale": keys("scale", [(0, (1.0, 1.0)), (0.08, (0.95, 1.05)), (0.35, (1.0, 1.0))])},
        }},
        "hit": {"slots": hit_slots, "bones": {
            "tower": {"translate": keys("translate", [(0, (-6, 0)), (0.1, (6, 0)), (0.3, (0, 0))])},
        }},
        "die": {"slots": die_slots, "bones": {
            "root": {"scale": keys("scale", [(0, (1.0, 1.0)), (0.5, (1.2, 0.05))])},
        }},
    }
    return skeleton("paper-base", bones, slots, attachments, animations, 100)


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    write_png(os.path.join(OUT_DIR, "paper.png"), ATLAS_W, ATLAS_H, render_atlas())
    write_atlas(os.path.join(OUT_DIR, "paper.atlas"))
    for name, data in (("cat", build_cat()), ("spirit", build_spirit()), ("base", build_base())):
        with open(os.path.join(OUT_DIR, name + ".json"), "w", encoding="utf-8", newline="\n") as f:
            json.dump(data, f, ensure_ascii=False, indent="\t")
    print("written to", OUT_DIR)


if __name__ == "__main__":
    main()
