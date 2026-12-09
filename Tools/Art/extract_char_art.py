# 拆角色、碎片和标题页的 PSD，写进 Art/Units/、Art/UI/ 和 Data/UiLayout.csv。
# 用法：py -3 Tools/Art/extract_char_art.py <角色 PSD 所在目录> <初始界面.psd>
# 角色目录里应有：初始.psd（三只 Lv1 猫）、火/水/风.psd（上 Lv2、下 Lv3）、主角.psd、货币.psd、怪.psd（九只元素怪）。
# 每个角色出三张同尺寸的图：平常、受击、闭眼。没有表情层的角色三张一样。
# 图的四周留一圈透明边，材质画描边、做摆动时不会被裁掉；脚底在图的下边往上 PAD 像素处。

import csv
import glob
import os
import sys

import numpy as np

from PIL import Image
from psd_tools import PSDImage

Image.MAX_IMAGE_PIXELS = None
sys.stdout.reconfigure(encoding="utf-8")

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
UNIT_DIR = os.path.join(ROOT, "Art", "Units")
UI_DIR = os.path.join(ROOT, "Art", "UI")
DATA_DIR = os.path.join(ROOT, "Data")
MAX_HEIGHT = 512  # 贴图最大高度（不含留边），够在战场上用
PAD = 16  # 四周的透明边，像素；改了要同步 PaperUnitActor 里的 ArtPad

# 眼睛的图层组：平常显示哪个，受击、闭眼时换成哪个
EYE_NORMAL = {"睜眼", "睁眼", "常目", "泪"}
EYE_HIT = "受击"
EYE_BLINK = "闭眼"

# 元素怪的图层顺序固定（PSD 里同名层很多，只能按顺序认；第 0 层是背景），按画面认的元素和等级：
# 每个元素 3 只，最简单的是 Lv1，细长的 Lv2，带装饰的 Lv3
MONSTER_LAYERS = {
    1: ("fire", 3), 2: ("fire", 2), 3: ("fire", 1),
    4: ("water", 3), 5: ("water", 2), 6: ("water", 1),
    7: ("wind", 3), 8: ("wind", 2), 9: ("wind", 1),
}


def find_psd(folder, name):
    found = glob.glob(os.path.join(folder, "**", name), recursive=True)
    if not found:
        raise SystemExit("找不到 " + name)
    return PSDImage.open(found[0])


def child(group, name):
    for layer in group:
        if layer.name == name:
            return layer
    return None


def render(group, size):
    """把图层组按当前可见性合成到整张画布上。"""
    canvas = Image.new("RGBA", size, (0, 0, 0, 0))
    image = group.composite(force=True)
    if image is not None:
        canvas.alpha_composite(image.convert("RGBA"), (group.left, group.top))
    return canvas


def eye_variants(group, size):
    """平常、受击、闭眼三种。眼睛组不存在时三张都用平常。"""
    groups = {layer.name: layer for layer in group if layer.is_group()}
    normal = [groups[name] for name in groups if name in EYE_NORMAL]
    hit, blink = groups.get(EYE_HIT), groups.get(EYE_BLINK)

    def show(target):
        for layer in normal:
            layer.visible = target is None
        for layer in (hit, blink):
            if layer is not None:
                layer.visible = layer is target
        return render(group, size)

    images = [show(None), show(hit) if hit else None, show(blink) if blink else None]
    show(None)
    return [image if image is not None else images[0] for image in images]


def save_unit(unit_id, side, element, level, images):
    box = None
    for image in images:
        bb = image.getchannel("A").getbbox()
        if bb:
            box = bb if box is None else (min(box[0], bb[0]), min(box[1], bb[1]), max(box[2], bb[2]), max(box[3], bb[3]))
    crops = [image.crop(box) for image in images]
    scale = min(1.0, MAX_HEIGHT / crops[0].height)
    size = (max(1, round(crops[0].width * scale)), max(1, round(crops[0].height * scale)))
    for suffix, image in zip(["", "_Hit", "_Blink"], crops):
        padded = Image.new("RGBA", (size[0] + PAD * 2, size[1] + PAD * 2), (0, 0, 0, 0))
        padded.alpha_composite(image.resize(size, Image.LANCZOS), (PAD, PAD))
        padded.save(os.path.join(UNIT_DIR, unit_id + suffix + ".png"))
    print(unit_id, side, element, level, size)


def main():
    folder, title_path = sys.argv[1], sys.argv[2]
    os.makedirs(UNIT_DIR, exist_ok=True)

    # 我方 Lv1：初始.psd 里的三个组
    first = find_psd(folder, "初始.psd")
    for name, element in [("火", "fire"), ("水", "water"), ("风", "wind")]:
        group = child(first, name)
        save_unit(f"Cat_{element}_1", "player", element, 1, eye_variants(group, first.size))

    # 我方 Lv2、Lv3：上面一只是 Lv2，下面一只是 Lv3
    for file, element, prefix in [("火.psd", "fire", "火"), ("水.psd", "water", "水"), ("风.psd", "wind", "风")]:
        psd = find_psd(folder, file)
        for index, level in [(1, 2), (2, 3)]:
            group = child(psd, f"{prefix}{index}")
            save_unit(f"Cat_{element}_{level}", "player", element, level, eye_variants(group, psd.size))

    # 主角：受击用「惊头」，闭眼用「闭眼」，都替换「平常头」
    hero = find_psd(folder, "主角.psd")
    normal_head = child(hero, "平常头")
    shock = child(hero, "惊头")
    closed = child(hero, "闭眼")

    def hero_with(head):
        normal_head.visible = head is None
        for layer in (shock, closed):
            layer.visible = layer is head
        return hero.composite(force=True, layer_filter=lambda layer: layer.is_visible() and layer.name != "背景").convert("RGBA")

    hero_images = [hero_with(None), hero_with(shock), hero_with(closed)]
    hero_with(None)
    save_unit("Hero", "player", "hero", 1, hero_images)

    # 元素怪：九张，没有表情
    monster = find_psd(folder, "怪.psd")
    layers = [layer for layer in monster if not layer.is_group()]
    for index, (element, level) in MONSTER_LAYERS.items():
        layer = layers[index]
        image = Image.new("RGBA", monster.size, (0, 0, 0, 0))
        image.alpha_composite(layer.topil().convert("RGBA"), (layer.left, layer.top))
        save_unit(f"Monster_{element}_{level}", "enemy", element, level, [image, image, image])

    # 脚下的软影子：白色径向渐变，材质里染黑；铺到地上时压扁成椭圆
    n = 128
    yy, xx = np.mgrid[0:n, 0:n]
    radius = np.sqrt((xx - n / 2 + 0.5) ** 2 + (yy - n / 2 + 0.5) ** 2) / (n / 2)
    shadow = np.zeros((n, n, 4), np.uint8)
    shadow[..., :3] = 255
    shadow[..., 3] = (np.clip(1.0 - radius, 0.0, 1.0) ** 1.5 * 255).astype(np.uint8)
    Image.fromarray(shadow, "RGBA").save(os.path.join(UNIT_DIR, "Shadow.png"))

    # 元素碎片图标
    coin = find_psd(folder, "货币.psd")
    image = coin.composite(force=True, layer_filter=lambda layer: layer.is_visible() and layer.name != "背景").convert("RGBA")
    image = image.crop(image.getchannel("A").getbbox())
    image.thumbnail((256, 256), Image.LANCZOS)
    image.save(os.path.join(UI_DIR, "IconShard.png"))

    # 标题页：底图加纸页合成背景；标题字和开始按钮单独出，位置写进 UiLayout
    title = PSDImage.open(title_path)
    frame = child(title, "取景框参考").topil().getchannel("A").getbbox()
    fl, ft, fr, fb = frame
    fw, fh = fr - fl, fb - ft
    layout_rows = []
    background = Image.new("RGBA", title.size, (0, 0, 0, 255))
    for name in ("背景", "底图", "纸页"):
        layer = child(title, name)
        background.alpha_composite(layer.topil().convert("RGBA"), (layer.left, layer.top))
    background.crop(frame).convert("RGB").save(os.path.join(UI_DIR, "TitleBg.png"))
    layout_rows.append(["TitleBg", "home", 0, 0, 1, 1])
    for name, asset in [("新建组", "TitleLogo"), ("开始按钮", "TitleStart")]:
        layer = child(title, name)
        image = Image.new("RGBA", title.size, (0, 0, 0, 0))
        image.alpha_composite(layer.composite(force=True).convert("RGBA"), (layer.left, layer.top))
        box = image.getchannel("A").getbbox()
        image.crop(box).save(os.path.join(UI_DIR, asset + ".png"))
        layout_rows.append([asset, "home", (box[0] - fl) / fw, (box[1] - ft) / fh, (box[2] - box[0]) / fw, (box[3] - box[1]) / fh])

    layout_path = os.path.join(DATA_DIR, "UiLayout.csv")
    existing = [row for row in csv.reader(open(layout_path, encoding="utf-8")) if row and not row[0].startswith("Title")]
    with open(layout_path, "w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(existing + layout_rows)
    for row in layout_rows:
        print(row)


if __name__ == "__main__":
    main()
