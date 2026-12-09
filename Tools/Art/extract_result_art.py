# 结算页（胜负面板）：从美术的「补充」包（结算页.psd 和单张 png）切图，位置写进 Data/UiLayout.csv（space=result，屏幕比例）。
# 用法：py -3 Tools/Art/extract_result_art.py <补充 目录>
#       py -3 Tools/Art/extract_result_art.py --relayout   只按 UiLayout.csv 里已有的图位置重算数字、星星的摆放，不切图
# 结算页.psd 画布 3840×2160 就是整个屏幕。星星一张图只画了一颗，按关卡星数横排三颗（实心 / 空心）。另外切传送带（转成竖的）。
# 2026-11-19 试玩反馈改了右边的排法：星星一行（后面跟「基础×倍率=」）、魔法石一行，两行缩小、前面一道粉色竖线；
# 下面是碎片大字。输了也给碎片，碎片图标和数放在重来、回家的上面。

import csv
import os
import sys

Image = None
W, H = 3840.0, 2160.0

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
UI_DIR = os.path.join(ROOT, "Art", "UI")
LAYOUT = os.path.join(ROOT, "Data", "UiLayout.csv")

FILES = {
    "底图(10).png": "ResultBg",
    "胜利猫.png": "ResultCatWin",
    "失败猫.png": "ResultCatLose",
    "星星.png": "ResultStar",
    "空星.png": "ResultStarEmpty",
    "魔法石.png": "ResultStone",
    "元素碎片.png": "ResultCoin",
    "退出(4).png": "ResultNext",
}
# 这些图的位置由下面的 layout 重算，不用切图时的原位置
MOVED = ("ResultStar", "ResultStarEmpty", "ResultStone")


def layout(boxes, star_aspect, stone_aspect, put):
    """boxes 里要有 ResultCoin、ResultNext（像素，x0 y0 x1 y1）。只依赖这两张图的位置和图的宽高比，重跑结果不变。"""
    cx0, cy0, cx1, cy1 = boxes["ResultCoin"]
    left = cx0 + 110          # 粉色竖线的位置
    top = cy0 - 380           # 星星那一行的上沿
    row_h = 130               # 两行缩小后的图标高
    put("ResultBar", left, top, 18, row_h * 2 + 70)
    star_w = row_h * star_aspect
    for index in range(3):
        put(f"ResultStar{index}", left + 50 + index * (star_w + 10), top + 5, star_w, row_h)
    # 星星右边背景上画着一支双向箭头，算式让开它
    put("ResultFormula", left + 50 + 3 * (star_w + 10) + 110, top + 22, 800, 110)
    stone_w = row_h * stone_aspect
    put("ResultStone", left + 50, top + 190, stone_w, row_h)
    put("ResultStoneText", left + 50 + stone_w + 30, top + 205, 1000, 110)
    # 碎片：图标不动，数字在右边
    put("ResultCoinText", cx1 + 50, cy0 + 20, 900, cy1 - cy0 - 40)
    # 输了：碎片放在重来、回家上面
    put("ResultLoseCoin", cx0, cy0 - 320, cx1 - cx0, cy1 - cy0)
    put("ResultLoseCoinText", cx1 + 50, cy0 - 300, 900, cy1 - cy0 - 40)
    # 输了：重来（设置页的重开）、回家（设置页的回家），放在「继续」那块
    nx0, ny0, nx1, ny1 = boxes["ResultNext"]
    put("ResultRetry", nx0 - 380, ny0 + 120, 560, 224)
    put("ResultHome", nx0 + 280, ny0 + 40, 420, 314)


def read_layout():
    return [row for row in csv.reader(open(LAYOUT, encoding="utf-8")) if row]


def write_layout(rows):
    existing = [row for row in read_layout() if row[0] == "Id" or row[1] != "result"]
    with open(LAYOUT, "w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(existing + rows)
    for row in rows:
        print(row[0], [round(v, 3) for v in row[2:]])


def main():
    rows = []

    def put(name, x, y, w, h):
        rows.append([name, "result", x / W, y / H, w / W, h / H])

    if sys.argv[1] == "--relayout":
        old = {row[0]: [float(v) for v in row[2:6]] for row in read_layout() if len(row) > 5 and row[1] == "result"}

        def box(name):
            x, y, w, h = old[name]
            return (x * W, y * H, (x + w) * W, (y + h) * H)

        boxes = {name: box(name) for name in ("ResultCoin", "ResultNext")}
        star = old["ResultStar0"]
        stone = old["ResultStone"]
        for name in FILES.values():
            if name not in MOVED and name in old:
                x0, y0, x1, y1 = box(name)
                put(name, x0, y0, x1 - x0, y1 - y0)
        layout(boxes, star[2] * W / (star[3] * H), stone[2] * W / (stone[3] * H), put)
        write_layout(rows)
        return

    from PIL import Image as Pil
    Pil.MAX_IMAGE_PIXELS = None
    sys.stdout.reconfigure(encoding="utf-8")
    folder = sys.argv[1]
    boxes = {}
    for file, name in FILES.items():
        image = Pil.open(os.path.join(folder, file)).convert("RGBA")
        bbox = image.getchannel("A").getbbox()
        image.crop(bbox).save(os.path.join(UI_DIR, name + ".png"))
        boxes[name] = bbox
        if name not in MOVED:
            put(name, bbox[0], bbox[1], bbox[2] - bbox[0], bbox[3] - bbox[1])
    star = boxes["ResultStarEmpty"]
    stone = boxes["ResultStone"]
    layout(boxes, (star[2] - star[0]) / (star[3] - star[1]), (stone[2] - stone[0]) / (stone[3] - stone[1]), put)

    # 传送带：美术给的是横排三格，我们的传送带在左边竖着放，转 90 度（位置在 extract_meta_art.py 的 BattleBeltStrip）
    belt = Pil.open(os.path.join(folder, "传送带.png")).convert("RGBA")
    belt = belt.crop(belt.getchannel("A").getbbox()).transpose(Pil.ROTATE_90)
    belt.save(os.path.join(UI_DIR, "BeltStrip.png"))
    write_layout(rows)


if __name__ == "__main__":
    main()
