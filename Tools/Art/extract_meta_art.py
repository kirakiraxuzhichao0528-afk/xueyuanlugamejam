# 拆「关卡外美术资源」里的地图、成长树、图鉴三张 PSD 和胜负面板的底板，写进 Art/UI/ 和 Data/UiLayout.csv；
# 同时按关卡美术的图层算出战斗界面文字和按钮的位置（space=battle，关卡画布坐标）。界面位置都在这里定，C++ 里不写坐标（照 taptap 的 prepare_ui）。
# 用法：py -3 Tools/Art/extract_meta_art.py <关卡外美术资源 目录>
#
# 地图（2026-11-11 定）：美术画的路线和配置表对不上（22 格 vs 我们 19 个节点，分岔也不同），规则不动：
#   - 背景上画死的白箭头用程序抹掉，箭头改由界面按我们的路线画，箭头图从美术图上裁一支；
#   - 节点放在美术的格子上（对应关系见 NODE_HEX），用不上的 3 个格子从格子层里擦掉；
#   - 家、宝箱、问号、感叹号、锁链、星光、Boss 粉光都用美术的图，相对格子的偏移照美术原图。
# 位置都按取景框换算成 0~1 的比例写进 UiLayout.csv：
#   mapnode：节点中心；mapicon：图标中心相对节点中心的偏移和图标大小；map/tree/codex：整张图或按钮的框。

import csv
import os
import sys

import numpy as np
from PIL import Image, ImageFilter
from psd_tools import PSDImage
from scipy import ndimage

Image.MAX_IMAGE_PIXELS = None
sys.stdout.reconfigure(encoding="utf-8")

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
UI_DIR = os.path.join(ROOT, "Art", "UI")
LAYOUT = os.path.join(ROOT, "Data", "UiLayout.csv")
SPACES = {"map", "mapnode", "mapicon", "tree", "codex", "battle"}  # result 由 extract_result_art.py 管

# 美术格子的编号：按格子中心 x 坐标排序后的序号（2026-11-11 对过编号图）
HEX_CENTERS = [(349, 491), (450, 655), (582, 521), (664, 701), (768, 865), (779, 536), (894, 712), (976, 877), (1104, 1104), (1125, 716), (1257, 561),
               (1353, 1024), (1365, 725), (1467, 864), (1485, 546), (1574, 1008), (1594, 709), (1717, 847), (1806, 1027), (1813, 679), (1947, 843), (2061, 1008)]
# 我们的节点 → 美术格子。顺着美术原来的箭头尽量对上：b3→b4 往回折、b4 后分岔再合到 b5、b6 后分岔再合到 b8，都和美术一致
NODE_HEX = {
    "c1_start": 0, "c1_b1": 1, "c1_b2": 2, "c1_b3": 5, "c1_b4": 3, "c1_ch1": 6, "c1_ev1": 4, "c1_b5": 7, "c1_b6": 9,
    "c1_b7": 10, "c1_ev2": 12, "c1_b8": 14, "c1_b9": 16, "c1_ch2": 17, "c1_b10": 19, "c1_elite": 20, "c1_b12": 18,
    "c1_ch3": 15, "c1_boss": 8,
}
UNUSED_HEX = [11, 13, 21]
# 图标层 → 名字、它在美术原图里压着的格子（用来算偏移）
ICONS = {
    "家": ("MapIconHome", 0),
    "宝箱1": ("MapIconChest", 6),
    "随机事件1": ("MapIconEvent", 3),
    "精英关": ("MapIconElite", 21),
    "boss关": ("MapIconBoss", 8),
    "未解锁关卡": ("MapIconLock", 1),
}
# 不在 PSD 里、单独给的图：文件名 → 名字、压着的格子
LOOSE_ICONS = {"已完成关卡.png": ("MapIconDone", 1), "点光图层-boss关.png": ("MapIconBossGlow", 8)}


def layer(psd, name):
    for item in psd.descendants():
        if item.name == name:
            return item
    raise SystemExit("PSD 里没有图层 " + name)


def full(psd, item):
    """图层放回整张画布大小。"""
    canvas = Image.new("RGBA", psd.size, (0, 0, 0, 0))
    image = item.composite(force=True) if item.is_group() else item.topil()
    canvas.alpha_composite(image.convert("RGBA"), (item.left, item.top))
    return canvas


def frame_of(psd, name, inset):
    box = layer(psd, name).topil().getchannel("A").getbbox()
    item = layer(psd, name)
    return (box[0] + item.left + inset, box[1] + item.top + inset, box[2] + item.left - inset, box[3] + item.top - inset)


def norm_rect(box, frame):
    fl, ft, fr, fb = frame
    fw, fh = fr - fl, fb - ft
    return [(box[0] - fl) / fw, (box[1] - ft) / fh, (box[2] - box[0]) / fw, (box[3] - box[1]) / fh]


def save_cut(image, name):
    box = image.getchannel("A").getbbox()
    image.crop(box).save(os.path.join(UI_DIR, name + ".png"))
    return box


def remove_arrows(image):
    """把背景上细细的白箭头抹掉：找出近白、面积小的笔画，用旁边的颜色填上再稍微糊一下。返回 (新图, 一支箭头的剪影)。"""
    rgb = np.asarray(image.convert("RGB")).astype(np.float32)
    low = rgb.min(axis=2)
    spread = rgb.max(axis=2) - low
    white = (low > 200) & (spread < 40)
    height, width = white.shape
    island = np.zeros_like(white)
    island[330:1260, 230:2230] = True
    labels, count = ndimage.label(ndimage.binary_dilation(white & island, iterations=2))
    mask = np.zeros_like(white)
    best = None
    for index, region in enumerate(ndimage.find_objects(labels), start=1):
        h = region[0].stop - region[0].start
        w = region[1].stop - region[1].start
        area = int((labels[region] == index).sum())
        if 20 < area < 6000 and max(h, w) < 220:
            mask[region] |= labels[region] == index
            # 留一支最扁长的横向直箭头当素材；弯箭头面积大，排除掉
            if w > 45 and area < 1300 and (best is None or w / h > best[1]):
                best = (region, w / h, index)
    mask = ndimage.binary_dilation(mask, iterations=4)
    _, (iy, ix) = ndimage.distance_transform_edt(mask, return_indices=True)
    filled = rgb[iy, ix]
    blurred = np.asarray(Image.fromarray(filled.astype(np.uint8)).filter(ImageFilter.GaussianBlur(5))).astype(np.float32)
    out = rgb.copy()
    out[mask] = blurred[mask]
    result = Image.fromarray(out.astype(np.uint8), "RGB").convert("RGBA")
    result.putalpha(image.getchannel("A"))

    arrow = None
    if best:
        region = best[0]
        top, left = max(0, region[0].start - 6), max(0, region[1].start - 6)
        bottom, right = min(height, region[0].stop + 6), min(width, region[1].stop + 6)
        alpha = np.clip((low[top:bottom, left:right] - 165.0) / 70.0, 0, 1)
        alpha *= ndimage.binary_dilation(labels[top:bottom, left:right] == best[2], iterations=3)
        cut = np.zeros((bottom - top, right - left, 4), np.uint8)
        cut[..., :3] = 250
        cut[..., 3] = (alpha * 255).astype(np.uint8)
        arrow = Image.fromarray(cut, "RGBA")
        # 统一成箭头朝右：箭头那头笔画多
        columns = cut[..., 3].astype(np.float32).sum(axis=0)
        half = len(columns) // 2
        if columns[:half].sum() > columns[half:].sum():
            arrow = arrow.transpose(Image.FLIP_LEFT_RIGHT)
    return result, arrow, int(mask.sum())


def build_map(folder, rows):
    psd = PSDImage.open(os.path.join(folder, "地图", "地图.psd"))
    frame = frame_of(psd, "已插入图像", 8)  # 「已插入图像」是取景框的紫线，不画
    ground = Image.new("RGBA", psd.size, (0, 0, 0, 255))
    ground.alpha_composite(full(psd, layer(psd, "背景")))
    land, arrow, painted = remove_arrows(full(psd, layer(psd, "地图")))
    ground.alpha_composite(land)
    print("map arrows removed px", painted)

    # 格子层：擦掉用不上的格子
    tiles = full(psd, layer(psd, "关卡"))
    alpha = np.asarray(tiles.getchannel("A")) > 10
    labels, _ = ndimage.label(ndimage.binary_dilation(alpha, iterations=3))
    erase = np.zeros_like(alpha)
    for index in UNUSED_HEX:
        x, y = HEX_CENTERS[index]
        label = labels[y, x]
        if label == 0:
            raise SystemExit(f"格子 {index} 中心不在格子层上")
        erase |= labels == label
    tile_array = np.asarray(tiles).copy()
    tile_array[ndimage.binary_dilation(erase, iterations=4), 3] = 0
    ground.alpha_composite(Image.fromarray(tile_array, "RGBA"))
    ground.crop(frame).convert("RGB").save(os.path.join(UI_DIR, "MapBg.png"))
    rows.append(["MapBg", "map", 0, 0, 1, 1])

    fl, ft, fr, fb = frame
    fw, fh = fr - fl, fb - ft
    for node, index in NODE_HEX.items():
        x, y = HEX_CENTERS[index]
        rows.append(["MapNode_" + node, "mapnode", (x - fl) / fw, (y - ft) / fh, 0, 0])

    def icon(image, name, hex_index):
        box = save_cut(image, name)
        cx, cy = (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
        hx, hy = HEX_CENTERS[hex_index]
        rows.append([name, "mapicon", (cx - hx) / fw, (cy - hy) / fh, (box[2] - box[0]) / fw, (box[3] - box[1]) / fh])

    for layer_name, (name, hex_index) in ICONS.items():
        icon(full(psd, layer(psd, layer_name)), name, hex_index)
    for file_name, (name, hex_index) in LOOSE_ICONS.items():
        icon(Image.open(os.path.join(folder, "地图", file_name)).convert("RGBA"), name, hex_index)
    exit_box = save_cut(full(psd, layer(psd, "退出")), "MapExit")
    rows.append(["MapExit", "map"] + norm_rect(exit_box, frame))
    if arrow is not None:
        arrow.save(os.path.join(UI_DIR, "MapArrow.png"))
        rows.append(["MapArrow", "mapicon", 0, 0, arrow.width / fw, arrow.height / fh])
        print("arrow", arrow.size)


def build_tree(folder, rows):
    psd = PSDImage.open(os.path.join(folder, "成长树", "成长树.psd"))
    frame = frame_of(psd, "图层 1", 6)  # 「图层 1」是取景框的紫线
    ground = Image.new("RGBA", psd.size, (0, 0, 0, 255))
    for name in ("背景", "底图", "新建组"):
        ground.alpha_composite(full(psd, layer(psd, name)))
    ground.crop(frame).convert("RGB").save(os.path.join(UI_DIR, "TreeBg.png"))
    rows.append(["TreeBg", "tree", 0, 0, 1, 1])
    for layer_name, name in [("攻击", "TreeAtk"), ("生命", "TreeHp"), ("速度", "TreeSpeed"), ("加卡", "TreeCard"), ("叶", "TreeWind"), ("火", "TreeFire"), ("水", "TreeWater"), ("退出", "TreeExit")]:
        box = save_cut(full(psd, layer(psd, layer_name)), name)
        rows.append([name, "tree"] + norm_rect(box, frame))


def build_codex(folder, rows):
    psd = PSDImage.open(os.path.join(folder, "图鉴", "图鉴.psd"))
    frame = frame_of(psd, "取景框", 6)
    ground = Image.new("RGBA", psd.size, (0, 0, 0, 255))
    for name in ("背景", "底图", "卷轴底图", "卷轴上"):
        ground.alpha_composite(full(psd, layer(psd, name)))
    ground.crop(frame).convert("RGB").save(os.path.join(UI_DIR, "CodexBg.png"))
    rows.append(["CodexBg", "codex", 0, 0, 1, 1])
    # 卷轴纸面（写字的范围）
    paper = full(psd, layer(psd, "卷轴底图")).getchannel("A").getbbox()
    rows.append(["CodexPaper", "codex"] + norm_rect(paper, frame))
    box = save_cut(full(psd, layer(psd, "退出按钮")), "CodexExit")
    rows.append(["CodexExit", "codex"] + norm_rect(box, frame))


def build_result(folder, rows):
    """胜负面板：借局内设置页的纸底和猫（2026-11-11 定），按钮用设置页的「重开」「回家」和标题页的开始按钮。
    设置页画布 3840×2160 就是整个屏幕，位置写成屏幕比例。"""
    psd = PSDImage.open(os.path.join(folder, "设置页", "局内设置页.psd"))
    width, height = psd.size
    ground = Image.new("RGBA", psd.size, (0, 0, 0, 0))
    for name in ("底图", "猫"):
        ground.alpha_composite(full(psd, layer(psd, name)))
    box = save_cut(ground, "ResultBg")

    def screen(name, x, y, w, h):
        rows.append([name, "result", x / width, y / height, w / width, h / height])

    screen("ResultBg", *box[:2], box[2] - box[0], box[3] - box[1])
    # 纸面上方写标题和明细；猫在左下，按钮放右下，不压猫
    screen("ResultTitle", 900, 420, 2000, 170)
    screen("ResultText", 900, 610, 2000, 560)
    screen("ResultRetry", 1720, 1340, 704, 282)
    screen("ResultHome", 2470, 1260, 580, 434)
    screen("ResultContinue", 2480, 1280, 573, 421)


def build_battle(rows):
    """战斗界面的文字和按钮位置。关卡美术里本来就画了放字的地方：左上信息页、右下信息页（右边被魔杖和手压着）。
    相机只看得到画布中间 ViewW×ViewH 的一块，文字要落在看得见的部分。"""
    data = os.path.join(ROOT, "Data")
    art = {row["Id"]: row for row in csv.DictReader(open(os.path.join(data, "ArtLayers.csv"), encoding="utf-8"))}
    view = {row["Id"]: float(row["Value"]) for row in csv.DictReader(open(os.path.join(data, "View.csv"), encoding="utf-8"))}
    left = view["CenterX"] - view["ViewW"] / 2
    top = view["CenterY"] - view["ViewH"] / 2

    def rect(name):
        row = art[name]
        return float(row["X"]), float(row["Y"]), float(row["W"]), float(row["H"])

    def put(name, x, y, w, h):
        rows.append([name, "battle", round(x, 1), round(y, 1), round(w, 1), round(h, 1)])

    # 左上信息页：避开右上角的回形针，从看得见的上沿往下留一点
    x, y, w, h = rect("InfoTopLeft")
    visible_left, visible_top = max(x, left), max(y, top)
    put("BattleInfo", visible_left + 45, visible_top + 40, (x + w * 0.74) - (visible_left + 45), (y + h * 0.9) - (visible_top + 40))
    # 右下信息页：魔杖从信息页左边 30% 处斜着压下来，文字只用左边一列
    x, y, w, h = rect("InfoBottomRight")
    wand_x, _, _, _ = rect("Wand")
    put("BattleUnit", x + 28, y + 46, wand_x - (x + 28) - 6, min(y + h, view["CenterY"] + view["ViewH"] / 2) - (y + 46) - 30)
    # 操作提示：书下面、棋盘上沿之间的一条，不加底，直接写字（带描边）
    _, book_y, _, book_h = rect("BookPage")
    # 2026-11-19：引导文案变长（最多三行），加宽加高；字超出棋盘上沿也不挡操作
    put("BattleHint", 920, book_y + book_h + 70, 2000, 200)
    # 交换卡：放在高地书签右边、暂停按钮左边的空当
    hx, hy, hw, hh = rect("BtnHigh")
    px, _, _, _ = rect("BtnPause")
    put("BattleSwap", hx + hw + 10, hy + 20, px - (hx + hw) - 20, hh + 20)
    # 传送带三格（从上往下），提示条，进关提示的「知道了」
    # 传送带：美术的三格图转成竖的，放在原来传送带的位置（左下），三格各占三分之一
    strip_x, strip_y, strip_w, strip_h = 490, 1268, 210, 635
    put("BattleBeltStrip", strip_x, strip_y, strip_w, strip_h)
    for index in range(3):
        put(f"BattleBelt{index}", strip_x, strip_y + index * strip_h / 3, strip_w, strip_h / 3)
    put("BattleToast", 1320, 1560, 1200, 150)
    put("BattleGuideOk", 1720, 760, 400, 294)


def main():
    folder = sys.argv[1]
    rows = []
    build_map(folder, rows)
    build_tree(folder, rows)
    build_codex(folder, rows)
    build_battle(rows)
    existing = [row for row in csv.reader(open(LAYOUT, encoding="utf-8")) if row and (row[0] == "Id" or row[1] not in SPACES)]
    with open(LAYOUT, "w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(existing + rows)
    for row in rows:
        print(row[0], row[1], [round(v, 3) for v in row[2:]])


if __name__ == "__main__":
    main()
