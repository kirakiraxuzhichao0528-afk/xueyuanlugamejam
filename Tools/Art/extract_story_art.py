# 剧情图：从美术给的五个 zip 里按剧情节点取图、改名、缩小，写进 Art/Story/，并把图的顺序写进 Data/Story.csv 的 Images 列。
# 同时生成剧情界面用的纸张底图和撕边字幕条（Art/UI/StoryPaper.png、StoryCaption.png）。
# 用法：py -3 Tools/Art/extract_story_art.py <放五个 zip 的目录>
# zip：b1前置剧情.zip、b2前置剧情.zip、b4.zip、战斗b9前置.zip、单张，都有命名.zip。
# 单张包里文件名带的编号（宝箱5、随机事件6、技能树7、15宝箱、16精英、18宝箱）是剧情出场顺序，和 Story.csv 的顺序一致。

import csv
import io
import os
import sys
import zipfile

import numpy as np
from PIL import Image, ImageFilter

Image.MAX_IMAGE_PIXELS = None
sys.stdout.reconfigure(encoding="utf-8")

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
STORY_DIR = os.path.join(ROOT, "Art", "Story")
UI_DIR = os.path.join(ROOT, "Art", "UI")
STORY_CSV = os.path.join(ROOT, "Data", "Story.csv")
MAX_HEIGHT = 1080

SINGLE = "单张，都有命名.zip"
# 剧情 Id → [(zip, 文件名)]，按播放顺序
STORY_IMAGES = {
    "c1_b1": [("b1前置剧情.zip", name) for name in ["IMG_6890.png", "IMG_6891.png", "IMG_6892.png", "IMG_6893.png", "IMG_6894.png", "IMG_6895.png", "IMG_6896.png", "IMG_6897.png", "IMG_6899.jpg"]],
    "c1_b2": [("b2前置剧情.zip", name) for name in ["IMG_6921.png", "IMG_6922.png", "IMG_6923.png", "IMG_6924.png"]],
    "c1_b3": [(SINGLE, "b3.png")],
    # 先是空大陆，再出现地图节点；文件名的数字顺序是反的
    "c1_b4": [("b4.zip", "IMG_6949.png"), ("b4.zip", "IMG_6945.png")],
    "c1_ch1": [(SINGLE, "宝箱5.png")],
    "c1_ev1": [(SINGLE, "随机事件6.png")],
    "tree_unlock": [(SINGLE, "技能树7.png")],
    "c1_b5": [(SINGLE, "战斗b5前置.png")],
    "c1_b6": [(SINGLE, "战斗b6前置.png")],
    "c1_b7": [(SINGLE, "战斗b7前置.png")],
    "c1_ev2": [(SINGLE, "随机事件火掉水里.png")],
    "c1_b8": [(SINGLE, "战斗b8前置.png")],
    "c1_b9": [("战斗b9前置.zip", name) for name in ["IMG_6938.png", "IMG_6939.png", "IMG_6940.png"]],
    "c1_b10": [(SINGLE, "战斗b10前置.png")],
    "c1_ch2": [(SINGLE, "15宝箱.png")],
    "c1_elite": [(SINGLE, "16精英.png")],
    "c1_b12": [(SINGLE, "b12前置剧情.png")],
    "c1_ch3": [(SINGLE, "18宝箱.png")],
    "c1_boss": [(SINGLE, "boss.png")],
}

# 纸的颜色取自标题页纸页的亮处
PAPER = (226, 214, 190)
CAPTION = (241, 232, 213)


def zip_name(info):
    if info.flag_bits & 0x800:
        return info.filename
    try:
        return info.filename.encode("cp437").decode("gbk")
    except UnicodeError:
        return info.filename


def noise(height, width, scale, rng):
    """平滑的随机起伏，0 附近，大致在 -1~1。"""
    small = rng.standard_normal((max(2, height // scale), max(2, width // scale))).astype(np.float32)
    image = Image.fromarray(small, "F").resize((width, height), Image.BICUBIC)
    return np.asarray(image) / 2.0


def paper(height, width, color, rng):
    base = np.zeros((height, width, 3), np.float32) + np.array(color, np.float32)
    shade = noise(height, width, 160, rng) * 6 + noise(height, width, 40, rng) * 4 + rng.standard_normal((height, width)).astype(np.float32) * 2.5
    return base + shade[..., None]


def make_paper_art():
    rng = np.random.default_rng(7)
    # 底图：纸色带细微起伏，四角稍暗
    h, w = 1080, 1920
    image = paper(h, w, PAPER, rng)
    yy, xx = np.mgrid[0:h, 0:w].astype(np.float32)
    vignette = ((xx / w - 0.5) ** 2 + (yy / h - 0.5) ** 2) * 60
    image -= vignette[..., None]
    Image.fromarray(np.clip(image, 0, 255).astype(np.uint8), "RGB").save(os.path.join(UI_DIR, "StoryPaper.png"))

    # 字幕条：浅一点的纸，上下撕边，边缘一圈更白的纸纤维，下面压一层软影子
    h, w, margin = 300, 1700, 24
    card = paper(h, w, CAPTION, rng)
    alpha = np.zeros((h, w), np.float32)
    top = margin + 6 + noise(1, w, 18, rng)[0] * 7 + noise(1, w, 3, rng)[0] * 2
    bottom = h - margin - 6 + noise(1, w, 18, rng)[0] * 7 + noise(1, w, 3, rng)[0] * 2
    left = margin + 4 + noise(h, 1, 18, rng)[:, 0] * 4
    right = w - margin - 4 + noise(h, 1, 18, rng)[:, 0] * 4
    ys = np.arange(h)[:, None]
    xs = np.arange(w)[None, :]
    inside = ys >= top[None, :]
    inside &= ys <= bottom[None, :]
    inside &= xs >= left[:, None]
    inside &= xs <= right[:, None]
    alpha[inside] = 1.0
    alpha = np.asarray(Image.fromarray((alpha * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(0.8))) / 255.0
    edge = np.asarray(Image.fromarray((alpha * 255).astype(np.uint8), "L").filter(ImageFilter.MinFilter(9))) / 255.0
    fiber = np.clip(alpha - edge, 0, 1)
    card += fiber[..., None] * 18
    shadow = np.asarray(Image.fromarray((alpha * 255).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(8)).transform((w, h), Image.AFFINE, (1, 0, -3, 0, 1, -7))) / 255.0
    out = np.zeros((h, w, 4), np.float32)
    out[..., :3] = card * alpha[..., None] + np.array((60, 45, 30), np.float32) * (1 - alpha[..., None])
    out[..., 3] = np.maximum(alpha, shadow * 0.28) * 255
    Image.fromarray(np.clip(out, 0, 255).astype(np.uint8), "RGBA").save(os.path.join(UI_DIR, "StoryCaption.png"))


def main():
    folder = sys.argv[1]
    os.makedirs(STORY_DIR, exist_ok=True)
    archives = {}
    for name in {zip_file for items in STORY_IMAGES.values() for zip_file, _ in items}:
        archive = zipfile.ZipFile(os.path.join(folder, name))
        archives[name] = {os.path.basename(zip_name(info)): info for info in archive.infolist()}, archive

    for old in os.listdir(STORY_DIR):
        if old.startswith("Story_") and old.endswith(".png"):
            os.remove(os.path.join(STORY_DIR, old))
    lists = {}
    for story, items in STORY_IMAGES.items():
        names = []
        for index, (zip_file, file_name) in enumerate(items, start=1):
            infos, archive = archives[zip_file]
            image = Image.open(io.BytesIO(archive.read(infos[file_name])))
            # 漫画页是透明底，铺白再存
            flat = Image.new("RGB", image.size, (255, 255, 255))
            flat.paste(image.convert("RGBA"), (0, 0), image.convert("RGBA"))
            if flat.height > MAX_HEIGHT:
                flat = flat.resize((round(flat.width * MAX_HEIGHT / flat.height), MAX_HEIGHT), Image.LANCZOS)
            asset = f"Story_{story}_{index}"
            flat.save(os.path.join(STORY_DIR, asset + ".png"))
            names.append(asset)
        lists[story] = names
        print(story, len(names), flat.size)

    rows = list(csv.reader(open(STORY_CSV, encoding="utf-8")))
    header = rows[0]
    if "Images" not in header:
        header.append("Images")
        for row in rows[1:]:
            row.append("")
    column = header.index("Images")
    known = {row[0] for row in rows[1:]}
    missing = [story for story in lists if story not in known]
    if missing:
        raise SystemExit("Story.csv 里没有这些剧情：" + ", ".join(missing))
    for row in rows[1:]:
        row[column] = ";".join(lists.get(row[0], []))
    with open(STORY_CSV, "w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(rows)

    make_paper_art()
    print("paper ok")


if __name__ == "__main__":
    main()
