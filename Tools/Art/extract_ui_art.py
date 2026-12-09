# 拆美术第二批资产（主页、城堡两档、召唤按钮、局内设置页），写进 Art/UI/、Art/Level/ 和 Data/UiLayout.csv、Data/Castles.csv。
# 用法：py -3 Tools/Art/extract_ui_art.py <美术资源1.zip>
# 主页的滤镜层是「线性光」混合，界面系统做不出来，所以整张合成后再按按钮的形状抠出来，颜色和效果图一致。

import csv
import io
import os
import sys
import zipfile

import numpy as np
from PIL import Image
from psd_tools import PSDImage

Image.MAX_IMAGE_PIXELS = None
sys.stdout.reconfigure(encoding="utf-8")

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
UI_DIR = os.path.join(ROOT, "Art", "UI")
LEVEL_DIR = os.path.join(ROOT, "Art", "Level")
DATA_DIR = os.path.join(ROOT, "Data")

# 城堡 PSD 的画布是 2360 宽，关卡 PSD 是 3840 宽，同一座大城堡的尺寸正好差这个比例。
CASTLE_SCALE = 3840.0 / 2360.0

# 召唤按钮在战斗画面上的位置（关卡画布坐标），放在我方传送门右边。美术没给，是占位布局。
SUMMON_ORIGIN = (700.0, 1400.0)
SUMMON_SCALE = 1.3


def zip_name(info):
    if info.flag_bits & 0x800:
        return info.filename
    try:
        return info.filename.encode("cp437").decode("gbk")
    except UnicodeError:
        return info.filename


def open_psd(archive, suffix):
    for info in archive.infolist():
        if zip_name(info).endswith(suffix):
            return PSDImage.open(io.BytesIO(archive.read(info)))
    raise SystemExit("zip 里没有 " + suffix)


def read_png(archive, suffix):
    for info in archive.infolist():
        if zip_name(info).endswith(suffix):
            return Image.open(io.BytesIO(archive.read(info))).convert("RGBA")
    raise SystemExit("zip 里没有 " + suffix)


def layers(psd):
    return [layer for layer in psd.descendants() if not layer.is_group()]


def save(image, folder, name):
    image.save(os.path.join(folder, name + ".png"))


def main():
    archive = zipfile.ZipFile(sys.argv[1])
    os.makedirs(UI_DIR, exist_ok=True)
    layout = []  # Id, Space, X, Y, W, H

    # ---------- 主页：合成整张，取景框内是画面；每个按钮按自己的形状从合成图上抠
    home = open_psd(archive, "主界面.psd")
    frame = None
    for layer in layers(home):
        if layer.name == "取景框":
            frame = layer.topil().getchannel("A").getbbox()
            layer.visible = False
    composite = home.composite(force=True).convert("RGBA")
    fl, ft, fr, fb = frame
    fw, fh = fr - fl, fb - ft
    save(composite.crop(frame), UI_DIR, "HomeBg")
    layout.append(["HomeBg", "home", 0, 0, 1, 1])
    buttons = {"远征": "HomeMap", "升级成长树": "HomeTree", "图鉴": "HomeCodex", "设置": "HomeSettings", "书": "HomeBook", "元素碎片": "HomeCoins"}
    for layer in layers(home):
        if layer.name not in buttons:
            continue
        mask = layer.topil().getchannel("A")
        box = mask.getbbox()
        cut = composite.crop(box)
        cut.putalpha(mask.crop(box))
        save(cut, UI_DIR, buttons[layer.name])
        layout.append([buttons[layer.name], "home", (box[0] - fl) / fw, (box[1] - ft) / fh, (box[2] - box[0]) / fw, (box[3] - box[1]) / fh])

    # ---------- 局内设置页：整张画布就是屏幕
    settings = open_psd(archive, "局内设置页.psd")
    width, height = settings.size
    exits = []
    backdrop = Image.new("RGBA", settings.size, (0, 0, 0, 0))
    for layer in layers(settings):
        if layer.name == "背景":
            continue
        image = layer.topil().convert("RGBA")
        box = image.getchannel("A").getbbox()
        if layer.name in ("底图", "猫", "音量调钮", "音量调节条"):
            # 不能点的部分合成一张底板。音量调钮其实是喇叭图标，音量才是滑块。
            backdrop.alpha_composite(image)
            continue
        name = {"重开按钮": "SettingsRestart", "音量": "SettingsKnob"}.get(layer.name)
        if layer.name == "退出按钮":
            exits.append((box, image))
            continue
        save(image.crop(box), UI_DIR, name)
        layout.append([name, "settings", box[0] / width, box[1] / height, (box[2] - box[0]) / width, (box[3] - box[1]) / height])
        if layer.name == "音量调节条":
            pass
    # 两个同名的「退出按钮」：靠下的是回家，右上角的是关闭
    exits.sort(key=lambda item: item[0][1])
    for (box, image), name in zip(exits, ["SettingsClose", "SettingsHome"]):
        save(image.crop(box), UI_DIR, name)
        layout.append([name, "settings", box[0] / width, box[1] / height, (box[2] - box[0]) / width, (box[3] - box[1]) / height])
    back_box = backdrop.getchannel("A").getbbox()
    save(backdrop.crop(back_box), UI_DIR, "SettingsBg")
    layout.append(["SettingsBg", "settings", back_box[0] / width, back_box[1] / height, (back_box[2] - back_box[0]) / width, (back_box[3] - back_box[1]) / height])
    for layer in layers(settings):
        if layer.name == "音量调节条":
            box = layer.topil().getchannel("A").getbbox()
            layout.append(["SettingsBar", "settings", box[0] / width, box[1] / height, (box[2] - box[0]) / width, (box[3] - box[1]) / height])

    # ---------- 召唤按钮：一组设计好的排列，整体搬到战斗画面上
    for file, name in [("火猫召唤按钮.png", "SummonFire"), ("草猫召唤按钮.png", "SummonWind"), ("水猫召唤按钮.png", "SummonWater"), ("城堡升级按钮.png", "SummonUpgrade")]:
        image = read_png(archive, file)
        box = image.getchannel("A").getbbox()
        save(image.crop(box), UI_DIR, name)
        layout.append([name, "canvas", SUMMON_ORIGIN[0] + box[0] * SUMMON_SCALE, SUMMON_ORIGIN[1] + box[1] * SUMMON_SCALE, (box[2] - box[0]) * SUMMON_SCALE, (box[3] - box[1]) * SUMMON_SCALE])

    with open(os.path.join(DATA_DIR, "UiLayout.csv"), "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["Id", "Space", "X", "Y", "W", "H"])
        writer.writerows(layout)

    # ---------- 城堡：PSD 里敌方小城堡的图层也叫「猫一城堡」「猫一投影」，按位置改名：画布右半边的是敌方
    castle_psd = open_psd(archive, "城堡优化(2).psd")
    found = {}
    for layer in layers(castle_psd):
        image = layer.topil()
        if image is None or layer.name in ("背景", "图层 1"):
            continue
        image = image.convert("RGBA")
        box = image.getchannel("A").getbbox()
        if not box:
            continue
        side = "player" if (box[0] + box[2]) / 2 < castle_psd.size[0] / 2 else "enemy"
        tier = 2 if "二" in layer.name else 1
        part = "shadow" if "投影" in layer.name else "body"
        fixed = ("猫" if side == "player" else "敌") + ("二" if tier == 2 else "一") + ("投影" if part == "shadow" else "城堡")
        if fixed != layer.name:
            print("改名：", layer.name, "→", fixed)
        found[(side, tier, part)] = (box, image)

    rows = []
    for (side, tier, part), (box, image) in sorted(found.items()):
        name = f"Castle{'Cat' if side == 'player' else 'Enemy'}{tier}{'Shadow' if part == 'shadow' else ''}"
        crop = image.crop(box)
        scaled = crop.resize((round(crop.width * CASTLE_SCALE), round(crop.height * CASTLE_SCALE)), Image.LANCZOS)
        save(scaled, LEVEL_DIR, name)
        body_box = found[(side, tier, "body")][0]
        # 画出来的角：我方取最靠右下的像素，敌方取最靠左下的像素（沿对角线最远的那个点）。
        alpha = np.asarray(found[(side, tier, "body")][1].getchannel("A")) > 128
        ys, xs = np.nonzero(alpha)
        score = ys + xs if side == "player" else ys - xs
        pick = int(np.argmax(score))
        corner_x, bottom = int(xs[pick]), int(ys[pick])
        rows.append([
            name, side, tier, part,
            round((box[0] - body_box[0]) * CASTLE_SCALE, 1), round((box[1] - body_box[1]) * CASTLE_SCALE, 1),
            scaled.width, scaled.height,
            round((corner_x - body_box[0]) * CASTLE_SCALE, 1), round((bottom - body_box[1]) * CASTLE_SCALE, 1),
        ])
        print(name, box, "corner", corner_x, bottom)
    with open(os.path.join(DATA_DIR, "Castles.csv"), "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        # OffsetX/Y：相对城堡主体左上角；CornerX/Y：主体上要卡住凸出格的那个角
        writer.writerow(["Id", "Side", "Tier", "Part", "OffsetX", "OffsetY", "W", "H", "CornerX", "CornerY"])
        writer.writerows(rows)
    for row in layout:
        print(row)


if __name__ == "__main__":
    main()
