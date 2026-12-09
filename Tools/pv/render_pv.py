# 碰撞猫 60 秒宣传片渲染。做法照 taptap 项目的 Tools/pv/render_pv.py（逐帧画、卡拍、ffmpeg 合成），
# 画面换成碰撞猫的美术，滤镜换成水彩纸纹（不用 CRT 扫描线）。
#
#   py -3 Tools/pv/render_pv.py --preview     每个镜头出两张单帧拼成 E:/epic/xueyuanlu_build/PV/preview_sheet.png
#   py -3 Tools/pv/render_pv.py --frame 12.3  只出第 12.3 秒那一帧 → frame.png
#   py -3 Tools/pv/render_pv.py               渲染整片 → CatClash_PV_60s.mp4（带音乐）
#
# 改时间 / 文案只改下面的 SHOTS 表；时间单位是拍。配乐是局内音乐 BgmBattle（130.6 BPM，一拍 0.4594 秒，
# 第一拍在 0.193 秒），从第 28 小节（51.65 秒）截 60 秒：前 16 拍是铺垫，第 16 拍起进高能段，尾部能量回落接标题。
# 实机截图在 E:/epic/xueyuanlu_build/PV/shots（编辑器里 -CatClean -DevShot 截的，不进仓库）。
# 字幕文案取自配置表 (5) 版的关卡前剧情；大字卡只用玩法词。
import argparse
import math
import random
import subprocess
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art"
OUT = Path("E:/epic/xueyuanlu_build/PV")
SHOT_DIR = OUT / "shots"

W, H, FPS = 1920, 1080, 30
BEAT = 0.4594436
MUSIC = ART / "Audio" / "BgmBattle.mp3"
MUSIC_START = 51.65
DURATION = 60.0

PAPER = (241, 232, 213)
CREAM = (226, 214, 190)
PINK = (236, 72, 120)
SKY = (108, 190, 235)
YELLOW = (252, 208, 86)
INK = (58, 46, 40)
WHITE = (255, 255, 255)
FIRE = (226, 92, 74)
WATER = (66, 150, 210)
WIND = (110, 170, 90)

# ---------------------------------------------------------------- 分镜表
# (开始拍, 拍数, 镜头函数名, 参数)
SHOTS = [
    (0, 8, "title_intro", {}),
    (8, 8, "comic", {"pages": [1, 2, 3, 4, 5, 6, 7, 9], "subtitle": "主角猫猫向外逃跑，遇到一座元素精灵建造的大本营"}),
    (16, 4, "collide", {"text": "碰撞！", "sub": "PENGZHUANG"}),
    (20, 12, "merge", {"steps": [("fire", 1, FIRE), ("water", 2, WATER), ("wind", 2, WIND)], "text": "合成", "sub": "HECHENG"}),
    (32, 16, "pip", {"items": [("b1.png", "第一关", "STAGE 01"), ("b5.png", "第五关", "STAGE 05"),
                               ("b9.png", "第九关", "STAGE 09"), ("boss.png", "水之龙", "BOSS")]}),
    (48, 8, "cards", {"text": "地形卡！", "sub": "DIXINGKA"}),
    (56, 8, "monsters", {"text": "元素精灵", "bg_char": "敌"}),
    (64, 12, "screens", {"items": [("map.png", "大陆地图"), ("tree.png", "成长树"), ("home.png", "主页")]}),
    (76, 8, "story", {"items": ["Story_c1_b5_1", "Story_c1_b7_1"], "subtitle": "猫猫们开始建立大本营，大家一致团结起来对付元素精灵"}),
    (84, 8, "burst", {"text": "推倒大本营！", "sub": "TUIDAO DABENYING", "bg": "b9.png"}),
    (92, 8, "story", {"items": ["Story_c1_boss_1"], "subtitle": "直面盘踞水堡垒的水之龙，主角猫猫发誓要和同伴一起，夺回猫猫王国的水大陆"}),
    (100, 12, "victory", {}),
    (112, 99, "title_end", {}),
]

# ---------------------------------------------------------------- 小工具（大部分照搬 taptap）
_cache = {}


def img(path, mode="RGBA"):
    key = (str(path), mode)
    if key not in _cache:
        _cache[key] = Image.open(path).convert(mode)
    return _cache[key]


def art(folder, name, mode="RGBA"):
    return img(ART / folder / (name + ".png"), mode)


def font(kind, size):
    key = ("font", kind, size)
    if key not in _cache:
        if kind == "serif":
            f = ImageFont.truetype("C:/Windows/Fonts/NotoSerifSC-VF.ttf", size)
            f.set_variation_by_axes([900])
        elif kind == "sans":
            f = ImageFont.truetype("C:/Windows/Fonts/NotoSansSC-VF.ttf", size)
            f.set_variation_by_axes([700])
        else:  # 游戏里用的 IPix 像素字
            f = ImageFont.truetype(str(ROOT / "Content" / "Fonts" / "IPix.ttf"), size)
        _cache[key] = f
    return _cache[key]


def clamp(x, a=0.0, b=1.0):
    return max(a, min(b, x))


def ease_out(x):
    x = clamp(x)
    return 1 - (1 - x) ** 3


def ease_back(x):
    x = clamp(x)
    c = 1.9
    return 1 + (c + 1) * (x - 1) ** 3 + c * (x - 1) ** 2


def lerp(a, b, x):
    return a + (b - a) * x


def beat_pulse(lb, k=6.0):
    return math.exp(-(lb % 1.0) * k)


def fit_cover(im, w, h, zoom=1.0, cx=0.5, cy=0.5):
    s = max(w / im.width, h / im.height) * zoom
    nw, nh = int(im.width * s), int(im.height * s)
    big = im.resize((nw, nh), Image.BILINEAR)
    x = int(clamp(cx * nw - w / 2, 0, nw - w))
    y = int(clamp(cy * nh - h / 2, 0, nh - h))
    return big.crop((x, y, x + w, y + h))


def fit_height(im, h):
    return im.resize((max(1, int(im.width * h / im.height)), h), Image.LANCZOS)


def paste_center(base, im, cx, cy, scale=1.0, angle=0.0, alpha=1.0):
    if scale != 1.0:
        im = im.resize((max(1, int(im.width * scale)), max(1, int(im.height * scale))), Image.BILINEAR)
    if angle:
        im = im.rotate(angle, resample=Image.BICUBIC, expand=True)
    if alpha < 1.0:
        im = im.copy()
        im.putalpha(im.getchannel("A").point(lambda v: int(v * alpha)))
    base.alpha_composite(im, (int(cx - im.width / 2), int(cy - im.height / 2)))


def text_layer(text, fnt, fill, stroke=0, stroke_fill=None, spacing=0):
    pad = stroke + 4
    if spacing:
        widths = [int(fnt.size * 0.5) if c == " " else fnt.getbbox(c)[2] for c in text]
        tw = sum(widths) + spacing * (len(text) - 1)
    else:
        tw = fnt.getbbox(text)[2]
    asc, desc = fnt.getmetrics()
    lay = Image.new("RGBA", (tw + pad * 2, asc + desc + pad * 2), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    if spacing:
        x = pad
        for c, cw in zip(text, widths):
            if c != " ":
                d.text((x, pad), c, font=fnt, fill=fill, stroke_width=stroke, stroke_fill=stroke_fill)
            x += cw + spacing
    else:
        d.text((pad, pad), text, font=fnt, fill=fill, stroke_width=stroke, stroke_fill=stroke_fill)
    return lay


def tint(layer, color):
    out = Image.new("RGBA", layer.size, color + (0,))
    out.putalpha(layer.getchannel("A"))
    return out


def chroma_text(base, text, fnt, cx, cy, main=INK, off=10, scale=1.0, stroke=0, stroke_fill=None):
    """大字卡：主色字 + 天蓝 / 粉色两份错位（taptap 的手法，换成碰撞猫的粉和天蓝）。"""
    lay = text_layer(text, fnt, main + (255,), stroke=stroke, stroke_fill=stroke_fill)
    for col, dx in ((SKY, -off), (PINK, off)):
        paste_center(base, tint(lay, col), cx + dx, cy + off * 0.3 * (1 if dx > 0 else -1), scale, alpha=0.9)
    paste_center(base, lay, cx, cy, scale)


def paper_bg(offset=0.0):
    """游戏剧情页同款纸底（StoryPaper），轻轻平移。"""
    key = "paper"
    if key not in _cache:
        _cache[key] = fit_cover(art("UI", "StoryPaper", "RGB"), W + 80, H + 80).convert("RGBA")
    o = int(offset) % 80
    return _cache[key].crop((o, o // 2, o + W, o // 2 + H)).copy()


def sparkles(base, t, color=WHITE, n=14, seed=3):
    rnd = random.Random(seed)
    d = ImageDraw.Draw(base)
    for i in range(n):
        x, y = rnd.uniform(60, W - 60), rnd.uniform(60, H - 60)
        ph = rnd.uniform(0, math.tau)
        s = (math.sin(t * 4 + ph) * 0.5 + 0.5) * 18 + 6
        d.polygon([(x, y - s), (x + s * 0.22, y - s * 0.22), (x + s, y), (x + s * 0.22, y + s * 0.22),
                   (x, y + s), (x - s * 0.22, y + s * 0.22), (x - s, y), (x - s * 0.22, y - s * 0.22)], fill=color)


def subtitle(base, text, alpha=1.0):
    """底部字幕：剧情页那种撕边纸条做底，墨色字。"""
    if not text or alpha <= 0:
        return
    lay = text_layer(text, font("sans", 36), INK + (255,), spacing=3)
    strip = art("UI", "StoryCaption")
    bw, bh = lay.width + 140, lay.height + 70
    box = strip.resize((bw, bh), Image.BILINEAR)
    box.alpha_composite(lay, (70, 34))
    if alpha < 1:
        box.putalpha(box.getchannel("A").point(lambda v: int(v * alpha)))
    base.alpha_composite(box, ((W - bw) // 2, H - bh - 40))


def kinetic(base, text, x, y, lb, start, step, size=120, fill=INK, stroke_fill=WHITE, box=PINK):
    """逐字蹦出，最新的两个字套粉色细框（taptap 的手法）。"""
    fnt = font("serif", size)
    shown = [i for i in range(len(text)) if lb >= start + i * step]
    newest = shown[-1] if shown else -1
    cur = 0
    for i, ch in enumerate(text):
        cw = fnt.getbbox(ch)[2] + 8
        if i in shown:
            k = (lb - (start + i * step)) / 0.35
            sc = lerp(1.6, 1.0, ease_back(k))
            lay = text_layer(ch, fnt, fill + (255,), stroke=6, stroke_fill=stroke_fill + (255,))
            cx, cy = x + cur + cw / 2, y + size * 0.62
            paste_center(base, lay, cx, cy, sc, alpha=clamp(k * 2))
            if box and i >= newest - 1:
                hw, hh = size * 0.56 * sc, size * 0.62 * sc
                ImageDraw.Draw(base).rectangle((cx - hw, cy - hh, cx + hw, cy + hh), outline=box + (255,), width=3)
        cur += cw


def speed_lines(base, t, colors, center=(W / 2, H / 2), n=64, r0=300, seed=0):
    rnd = random.Random(seed + int(t * FPS / 2))
    d = ImageDraw.Draw(base)
    cx, cy = center
    R = math.hypot(W, H)
    for i in range(n):
        a = rnd.uniform(0, math.tau)
        wdt = rnd.uniform(0.004, 0.022)
        r1 = r0 + rnd.uniform(0, 160)
        pts = [(cx + math.cos(a) * r1, cy + math.sin(a) * r1),
               (cx + math.cos(a - wdt) * R, cy + math.sin(a - wdt) * R),
               (cx + math.cos(a + wdt) * R, cy + math.sin(a + wdt) * R)]
        d.polygon(pts, fill=colors[i % len(colors)])


def framed(im, w, border=14, shadow=True):
    """截图加白边、粉色角标、投影（taptap 的画中画）。"""
    key = ("framed", id(im), w, border, shadow)
    if key in _cache:
        return _cache[key]
    s = w / im.width
    pic = im.resize((w, int(im.height * s)), Image.LANCZOS).convert("RGBA")
    fw, fh = pic.width + border * 2, pic.height + border * 2
    pad = 40
    out = Image.new("RGBA", (fw + pad * 2, fh + pad * 2), (0, 0, 0, 0))
    if shadow:
        sh = Image.new("RGBA", out.size, (0, 0, 0, 0))
        ImageDraw.Draw(sh).rounded_rectangle((pad + 14, pad + 18, pad + fw + 14, pad + fh + 18), 16, fill=(60, 40, 40, 90))
        out.alpha_composite(sh.filter(ImageFilter.GaussianBlur(10)))
    d = ImageDraw.Draw(out)
    d.rounded_rectangle((pad, pad, pad + fw, pad + fh), 14, fill=WHITE)
    out.alpha_composite(pic, (pad + border, pad + border))
    L = 46
    for (x, y, sx, sy) in ((pad - 10, pad - 10, 1, 1), (pad + fw + 10, pad - 10, -1, 1),
                           (pad - 10, pad + fh + 10, 1, -1), (pad + fw + 10, pad + fh + 10, -1, -1)):
        d.line([(x, y), (x + L * sx, y)], fill=PINK, width=6)
        d.line([(x, y), (x, y + L * sy)], fill=PINK, width=6)
    _cache[key] = out
    return out


def pixel_dissolve(a, b, k, block=60, seed=7):
    if k <= 0:
        return a
    if k >= 1:
        return b
    gw, gh = W // block + 1, H // block + 1
    rnd = np.random.default_rng(seed).random((gh, gw))
    m = (rnd < k).astype(np.uint8) * 255
    mask = Image.fromarray(m, "L").resize((gw * block, gh * block), Image.NEAREST).crop((0, 0, W, H))
    return Image.composite(b, a, mask)


def unit(name):
    return art("Units", name)


# ---------------------------------------------------------------- 镜头
def title_scene(t, zoom, logo_k, start_k):
    base = fit_cover(art("UI", "TitleBg", "RGB"), W, H, zoom).convert("RGBA")
    logo = art("UI", "TitleLogo")
    start = art("UI", "TitleStart")
    if logo_k > 0:
        paste_center(base, logo, W * 0.64, H * 0.33, lerp(0.5, 0.82, ease_back(logo_k)) + 0.01 * math.sin(t * 3), alpha=clamp(logo_k * 3))
    if start_k > 0:
        paste_center(base, start, W * 0.71, H * 0.72, lerp(0.4, 0.62, ease_back(start_k)), alpha=clamp(start_k * 3))
    return base


def shot_title_intro(t, lb, p, a):
    base = title_scene(t, lerp(1.12, 1.02, ease_out(p)), (lb - 2) / 0.6, (lb - 5) / 0.6)
    sparkles(base, t, n=10, seed=2)
    return base


def shot_comic(t, lb, p, a):
    """第 1 关漫画逐帧翻：同一页一格格长出来，每拍换一张。"""
    base = paper_bg(t * 20)
    i = min(len(a["pages"]) - 1, int(lb))
    page = fit_height(art("Story", f"Story_c1_b1_{a['pages'][i]}", "RGB"), 900)
    paste_center(base, framed(page, page.width, border=0), W / 2 + 260, H / 2 - 30, 1.0 + 0.02 * beat_pulse(lb), angle=-1.5)
    subtitle(base, a["subtitle"], clamp(lb / 0.4))
    return base


def shot_collide(t, lb, p, a):
    """碰撞：两只猫从左右冲过来撞在一起，撞上的那一拍白闪 + 集中线 + 大字。"""
    base = Image.new("RGBA", (W, H), PINK + (255,))
    hit = 1.0
    if lb >= hit:
        speed_lines(base, t, [WHITE, YELLOW, WHITE, SKY], r0=320)
    k = ease_out(lb / hit)
    left, right = unit("Cat_fire_1"), unit("Cat_fire_1").transpose(Image.FLIP_LEFT_RIGHT)
    if lb < hit:
        paste_center(base, left, lerp(-200, W / 2 - 150, k), H / 2 + 60, 0.9)
        paste_center(base, right, lerp(W + 200, W / 2 + 150, k), H / 2 + 60, 0.9)
    else:
        sq = 1 + 0.25 * beat_pulse(lb - hit, 5)
        paste_center(base, unit("Cat_fire_2"), W / 2, H / 2 + 80, 1.05 * sq)
        sc = lerp(1.6, 1.0, ease_back((lb - hit) / 0.35))
        chroma_text(base, a["text"], font("serif", 230), W / 2, H / 2 - 250, off=8 + 10 * beat_pulse(lb), scale=sc,
                    stroke=8, stroke_fill=WHITE + (255,))
        paste_center(base, text_layer(a["sub"], font("pixel", 40), WHITE + (255,), spacing=10), W / 2, H - 120)
        if lb - hit < 0.4:
            base.alpha_composite(Image.new("RGBA", (W, H), WHITE + (int(220 * (1 - (lb - hit) / 0.4)),)))
    return base


def shot_merge(t, lb, p, a):
    """合成：每 4 拍一组，同色同级两只猫贴到一起 → 闪一下 → 升一级。"""
    i = min(len(a["steps"]) - 1, int(lb / 4))
    element, level, color = a["steps"][i]
    local = lb - i * 4
    base = Image.new("RGBA", (W, H), color + (255,))
    sparkles(base, t, color=WHITE, n=18, seed=10 + i)
    paste_center(base, text_layer("合", font("serif", 900), WHITE + (255,)), 520 + local * 20, H / 2 + 30, 1.0, alpha=0.3)
    me = unit(f"Cat_{element}_{level}")
    up = unit(f"Cat_{element}_{level + 1}")
    if local < 1.5:
        k = ease_out(local / 1.5)
        paste_center(base, me, lerp(780, 1110, k), 560, 0.95)
        paste_center(base, me.transpose(Image.FLIP_LEFT_RIGHT), lerp(1640, 1310, k), 560, 0.95)
    else:
        pop = lerp(1.5, 1.0, ease_back((local - 1.5) / 0.4)) * (1 + 0.06 * beat_pulse(local))
        paste_center(base, up, 1210, 560, 1.1 * pop)
        if local - 1.5 < 0.35:
            base.alpha_composite(Image.new("RGBA", (W, H), WHITE + (int(230 * (1 - (local - 1.5) / 0.35)),)))
        paste_center(base, text_layer(f"Lv{level} > Lv{level + 1}", font("pixel", 60), WHITE + (255,), spacing=6), 1210, 930)
    kinetic(base, a["text"], 120, 120, lb, 0.2, 0.5, size=150, box=WHITE)
    paste_center(base, text_layer(a["sub"], font("pixel", 40), WHITE + (255,), spacing=10), 330, 360)
    return base


def _pip_frame(t, lb, a, idx, local):
    path, name, stage = a["items"][idx]
    base = paper_bg(t * 25)
    paste_center(base, text_layer(stage.split()[-1], font("pixel", 480), CREAM + (255,)), 1300 - local * 80, H / 2, 1.0)
    shot = framed(img(SHOT_DIR / path, "RGB"), 1200)
    paste_center(base, shot, 1180 + local * 30, 560, lerp(0.94, 1.0, ease_out(local * 4)) + local * 0.03, angle=-3 if idx % 2 == 0 else 3)
    paste_center(base, text_layer(stage, font("pixel", 40), PINK + (255,), spacing=6), 250, 340)
    kinetic(base, name, 90, 400, local * 4, 0.1, 0.4, size=104)
    return base


def shot_pip(t, lb, p, a):
    per = 4
    idx = min(len(a["items"]) - 1, int(lb / per))
    local = (lb - idx * per) / per
    cur = _pip_frame(t, lb, a, idx, local)
    k = (lb - idx * per) / 0.4
    if idx > 0 and k < 1:
        cur = pixel_dissolve(_pip_frame(t, lb, a, idx - 1, 1.0), cur, ease_out(k), seed=idx)
    return cur


def shot_cards(t, lb, p, a):
    """地形卡：五张书签一拍落一张，身后是对应的地形块。"""
    base = paper_bg(t * 20)
    cards = [("BtnWater", "TileWaterHigh"), ("BtnLava", "TileLavaHigh"), ("BtnHigh", "TileHighHigh"),
             ("BtnGrass", "TileGrassHigh"), ("BtnRift", "TileRiftHigh")]
    for i, (card, tile) in enumerate(cards):
        k = (lb - 0.5 - i * 0.9) / 0.5
        if k <= 0:
            continue
        x = 360 + i * 300
        paste_center(base, art("Level", tile), x, 760, 0.55 * lerp(0.5, 1.0, ease_back(k)), alpha=clamp(k * 2))
        y = lerp(-200, 520, ease_back(k)) + 6 * math.sin(t * 3 + i)
        paste_center(base, art("Level", card), x, y, 1.15, angle=(-6, 4, -3, 5, -4)[i])
    sc = lerp(1.5, 1.0, ease_back((lb - 5) / 0.35))
    if lb >= 5:
        chroma_text(base, a["text"], font("serif", 200), W / 2, 190, off=8 + 10 * beat_pulse(lb), scale=sc,
                    stroke=8, stroke_fill=WHITE + (255,))
        paste_center(base, text_layer(a["sub"], font("pixel", 40), PINK + (255,), spacing=10), W / 2, 320)
    return base


def shot_monsters(t, lb, p, a):
    """元素精灵：九只一拍几只地蹦出来。"""
    base = Image.new("RGBA", (W, H), (46, 62, 96, 255))
    sparkles(base, t, color=(150, 180, 230), n=20, seed=40)
    paste_center(base, text_layer(a["bg_char"], font("serif", 900), WHITE + (255,)), W / 2, H / 2 + 40, 1.0, alpha=0.08)
    order = [("fire", 1), ("water", 1), ("wind", 1), ("fire", 2), ("water", 2), ("wind", 2), ("fire", 3), ("water", 3), ("wind", 3)]
    for i, (element, level) in enumerate(order):
        k = (lb - i * 0.6) / 0.4
        if k <= 0:
            continue
        col, row = i % 3, i // 3
        x = W / 2 + (col - 1) * 420 + (row - 1) * 60
        y = 330 + row * 260
        bob = 8 * math.sin(t * 4 + i)
        paste_center(base, unit(f"Monster_{element}_{level}"), x, y + bob, 0.42 * lerp(0.4, 1.0, ease_back(k)))
    kinetic(base, a["text"], 80, 860, lb, 5.4, 0.35, size=110, fill=WHITE, stroke_fill=(46, 62, 96), box=PINK)
    return base


def shot_screens(t, lb, p, a):
    per = 4
    i = min(len(a["items"]) - 1, int(lb / per))
    local = lb - i * per
    path, label = a["items"][i]
    z = 1.06 + 0.04 * beat_pulse(local) + local * 0.01
    base = fit_cover(img(SHOT_DIR / path, "RGB"), W, H, z).convert("RGBA")
    lay = text_layer(label, font("serif", 120), WHITE + (255,), stroke=10, stroke_fill=INK + (255,))
    k = local / 0.35
    paste_center(base, lay, 360 + i * 40, H - 200, lerp(1.5, 1.0, ease_back(k)), angle=(-4, 3, -2)[i], alpha=clamp(k * 2))
    return base


def shot_story(t, lb, p, a):
    n = len(a["items"])
    per = 8 / n
    i = min(n - 1, int(lb / per))
    local = (lb - i * per) / per
    pic = art("Story", a["items"][i], "RGB")
    base = fit_cover(pic, W, H, lerp(1.04, 1.14, local), 0.5 + 0.05 * (1 if i % 2 else -1) * local, 0.5).convert("RGBA")
    subtitle(base, a["subtitle"], clamp(lb / 0.4))
    return base


def shot_burst(t, lb, p, a):
    bg = img(SHOT_DIR / a["bg"], "RGB")
    base = fit_cover(bg, W, H, 1.15 + 0.06 * beat_pulse(lb, 5)).convert("RGBA")
    base.alpha_composite(Image.new("RGBA", (W, H), PINK + (110,)))
    speed_lines(base, t, [WHITE + (230,), YELLOW + (230,), WHITE + (200,), SKY + (230,)], r0=380)
    castle = art("Level", "CastleEnemy2")
    k = clamp((lb - 3) / 2)
    paste_center(base, castle, W / 2, H / 2 + 120 + 600 * k * k, 0.7, angle=lerp(0, 25, k), alpha=1 - clamp((k - 0.7) / 0.3))
    sc = lerp(1.5, 1.0, ease_back(lb / 0.35))
    chroma_text(base, a["text"], font("serif", 180), W / 2, H / 2 - 240, off=8 + 10 * beat_pulse(lb), scale=sc,
                stroke=8, stroke_fill=WHITE + (255,))
    paste_center(base, text_layer(a["sub"], font("pixel", 40), WHITE + (255,), spacing=10), W / 2, H - 110)
    return base


def shot_victory(t, lb, p, a):
    """结算：胜利猫 + 三颗星一拍一颗 + 碎片。"""
    base = paper_bg(t * 20)
    panel = art("UI", "ResultBg")
    paste_center(base, panel, W / 2, H / 2, 0.62)
    paste_center(base, art("UI", "ResultCatWin"), 700, 560, 0.55 * (1 + 0.04 * beat_pulse(lb)))
    for i in range(3):
        k = (lb - 1 - i) / 0.4
        if k > 0:
            paste_center(base, art("UI", "ResultStar"), 1060 + i * 190, 400, 0.5 * lerp(1.8, 1.0, ease_back(k)), angle=(-8, 0, 8)[i])
    k = (lb - 4.5) / 0.4
    if k > 0:
        paste_center(base, art("UI", "ResultCoin"), 1110, 650, 0.62 * lerp(0.5, 1.0, ease_back(k)))
        n = int(clamp((lb - 4.5) / 3) * 180)
        paste_center(base, text_layer(f"+{n}", font("pixel", 110), PINK + (255,), spacing=4), 1400, 650)
    sparkles(base, t, color=YELLOW, n=16, seed=60)
    return base


def shot_title_end(t, lb, p, a):
    base = title_scene(t, lerp(1.08, 1.0, ease_out(lb / 4)), 1.0, 1.0)
    if lb < 0.6:
        base.alpha_composite(Image.new("RGBA", (W, H), WHITE + (int(255 * (1 - lb / 0.6)),)))
    sparkles(base, t, n=12, seed=70)
    return base


SHOT_FN = {k[5:]: v for k, v in globals().items() if k.startswith("shot_")}


# ---------------------------------------------------------------- 后期：水彩纸纹 + 切镜时轻微错位（不用 CRT）
_grain = None


def post(im, t, cut_age):
    global _grain
    if _grain is None:
        rng = np.random.default_rng(5)
        low = np.asarray(Image.fromarray((rng.random((H // 8, W // 8)) * 255).astype(np.uint8)).resize((W, H), Image.BICUBIC), np.float32) / 255
        fine = rng.normal(0, 1, (H, W)).astype(np.float32)
        _grain = (1.0 + (low - 0.5) * 0.03 + fine * 0.005)[:, :, None]
    a = np.asarray(im.convert("RGB")).astype(np.float32)
    if cut_age < 2:  # 刚切镜的两帧：红蓝轻微错开
        off = 6
        a[:, :, 0] = np.roll(a[:, :, 0], off, axis=1)
        a[:, :, 2] = np.roll(a[:, :, 2], -off, axis=1)
    a *= _grain
    return Image.fromarray(np.clip(a, 0, 255).astype(np.uint8), "RGB")


def render(t):
    lb_all = t / BEAT
    for i, (st, n, fn, args) in enumerate(SHOTS):
        if st <= lb_all < st + n or i == len(SHOTS) - 1:
            lb = lb_all - st
            im = SHOT_FN[fn](t, lb, clamp(lb / n), args)
            cut_age = int(lb * BEAT * FPS) if i > 0 else 99
            break
    # 纸张轻微抖动：每拍开头挪 1~2 像素
    jitter = int(round(2 * beat_pulse(lb_all, 8)))
    if jitter:
        im = im.transform(im.size, Image.AFFINE, (1, 0, -jitter, 0, 1, jitter * 0.5))
    im = post(im, t, cut_age)
    if t > DURATION - 1.2:
        im = Image.blend(im, Image.new("RGB", (W, H)), clamp((t - (DURATION - 1.2)) / 1.2))
    return im


def preview():
    OUT.mkdir(parents=True, exist_ok=True)
    times = []
    for st, n, fn, _ in SHOTS:
        n = min(n, DURATION / BEAT - st)
        for f in (0.3, 0.8):
            times.append((st + n * f) * BEAT)
    thumbs = []
    for t in times:
        thumbs.append(render(t).resize((480, 270), Image.LANCZOS))
        print(f"{t:5.2f}s", flush=True)
    cols = 4
    sheet = Image.new("RGB", (cols * 480, (len(thumbs) + cols - 1) // cols * 290), (30, 30, 30))
    d = ImageDraw.Draw(sheet)
    for i, (th, t) in enumerate(zip(thumbs, times)):
        x, y = (i % cols) * 480, (i // cols) * 290
        sheet.paste(th, (x, y))
        d.text((x + 6, y + 272), f"{t:5.2f}s", fill=(255, 255, 255), font=font("sans", 14))
    sheet.save(OUT / "preview_sheet.png")
    print(OUT / "preview_sheet.png")


def full():
    import imageio_ffmpeg
    OUT.mkdir(parents=True, exist_ok=True)
    silent = OUT / "PV_silent.mp4"
    n = int(DURATION * FPS)
    w = imageio_ffmpeg.write_frames(str(silent), (W, H), fps=FPS, codec="libx264", quality=9, pix_fmt_out="yuv420p", macro_block_size=8)
    w.send(None)
    for f in range(n):
        w.send(render(f / FPS).tobytes())
        if f % 60 == 0:
            print(f"{f}/{n}", flush=True)
    w.close()
    out = OUT / "CatClash_PV_60s.mp4"
    subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-y", "-i", str(silent), "-ss", str(MUSIC_START), "-t", str(DURATION), "-i", str(MUSIC),
                    "-map", "0:v", "-map", "1:a", "-c:v", "libx264", "-preset", "slow", "-crf", "20", "-maxrate", "16M", "-bufsize", "32M",
                    "-pix_fmt", "yuv420p", "-movflags", "+faststart", "-c:a", "aac", "-b:a", "256k",
                    "-af", f"afade=t=in:d=0.15,afade=t=out:st={DURATION - 1.8}:d=1.8", "-shortest", str(out)], check=True)
    silent.unlink()
    print(out)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--preview", action="store_true")
    ap.add_argument("--frame", type=float)
    args = ap.parse_args()
    if args.preview:
        preview()
    elif args.frame is not None:
        OUT.mkdir(parents=True, exist_ok=True)
        render(args.frame).save(OUT / "frame.png")
        print(OUT / "frame.png")
    else:
        full()
