# 从美术的关卡 PSD 拆出场景分层，并由格子贴图反算透视相机。
# 用法：py -3 Tools/Art/extract_level_art.py <关卡psd.psd>
# 输出：Art/Level/*.png（按不透明范围裁剪）、Data/ArtLayers.csv、Data/Boards.csv、Data/View.csv
# PSD 所有层都在同一张 3840×2160 画布上，CSV 里的坐标都是画布坐标。

import csv
import math
import os
import sys

import numpy as np
from PIL import Image, ImageFilter
from psd_tools import PSDImage

Image.MAX_IMAGE_PIXELS = None
sys.stdout.reconfigure(encoding="utf-8")

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
OUT_DIR = os.path.join(ROOT, "Art", "Level")
DATA_DIR = os.path.join(ROOT, "Data")

# PSD 层名（同名层用「组名/层名」）→ (资源名, 用途, 分组)。
# 用途：screen 贴屏幕；grid 贴地面、按棋盘换；tile 贴地面、按地形摆；ui 由界面画。
# 分组：显示条件。player_base 只在有我方大本营时显示，player_belt 只在有传送带时显示。
LAYERS = {
    "地": ("Ground", "screen", ""),
    "远山": ("Mountain", "screen", ""),
    "10x8": ("Grid10x8", "grid", ""),
    "8x6": ("Grid8x6", "grid", ""),
    "5x3": ("Grid5x3", "grid", ""),
    "水下": ("TileWaterLow", "tile", "water"),
    "水上": ("TileWaterHigh", "tile", "water"),
    "草下": ("TileGrassLow", "tile", "grass"),
    "草上": ("TileGrassHigh", "tile", "grass"),
    "火下": ("TileLavaLow", "tile", "lava"),
    "火中": ("TileLavaMid", "tile", "lava"),
    "火上": ("TileLavaHigh", "tile", "lava"),
    "高地下": ("TileHighLow", "tile", "high"),
    "高地上": ("TileHighHigh", "tile", "high"),
    "裂缝下": ("TileRiftLow", "tile", "rift"),
    "裂缝上": ("TileRiftHigh", "tile", "rift"),
    "猫城堡投影": ("CatCastleShadow", "screen", "player_base"),
    "猫城堡": ("CatCastle", "screen", "player_base"),
    "猫炮台/猫炮台投影": ("CatCannonShadow", "screen", "player_cannon"),
    "猫炮台/猫炮台下": ("CatCannonBack", "screen", "player_cannon"),
    "猫炮台/猫炮台上": ("CatCannonFront", "screen", "player_cannon"),
    "敌方城堡投影": ("EnemyCastleShadow", "screen", "enemy_base"),
    "敌方传送门投影": ("EnemyPortalShadow", "screen", "enemy_belt"),
    "敌方传送门下": ("EnemyPortalBack", "screen", "enemy_belt"),
    "敌方传送门上": ("EnemyPortalFront", "screen", "enemy_belt"),
    "右树": ("TreeRight", "screen", ""),
    "敌方城堡": ("EnemyCastle", "screen", "enemy_base"),
    "敌方炮台/炮台投影": ("EnemyCannonShadow", "screen", "enemy_cannon"),
    "敌方炮台/炮台后": ("EnemyCannonBack", "screen", "enemy_cannon"),
    "敌方炮台/炮台前": ("EnemyCannonFront", "screen", "enemy_cannon"),
    "地上小草": ("GroundFlowers", "screen", ""),
    "左树/树投影": ("TreeLeftShadow", "screen", ""),
    "左树/树后": ("TreeLeftBack", "screen", ""),
    "左树/树前": ("TreeLeftFront", "screen", ""),
    "右草垛/草垛投影": ("HayShadow", "screen", ""),
    "右草垛/草垛": ("Hay", "screen", ""),
    "猫传送门/猫传送门投影": ("CatPortalShadow", "front", "player_belt"),
    "猫传送门/猫传送门下": ("CatPortalBack", "front", "player_belt"),
    "猫传送门/猫传送门上": ("CatPortalFront", "front", "player_belt"),
    "前景草/前景草投影": ("ForegroundShadow", "front", ""),
    "前景草/前景草下": ("ForegroundBack", "front", ""),
    "前景草/前景草上": ("ForegroundFront", "front", ""),
    "书皮": ("BookCover", "front", ""),
    "火按钮": ("BtnLava", "ui", ""),
    "裂谷按钮": ("BtnRift", "ui", ""),
    "水地按钮": ("BtnWater", "ui", ""),
    "高地按钮": ("BtnHigh", "ui", ""),
    "草按钮": ("BtnGrass", "ui", ""),
    "书页": ("BookPage", "front", ""),
    "暂停按钮": ("BtnPause", "ui", ""),
    "撤回按钮": ("BtnUndo", "ui", ""),
    "左上信息栏": ("InfoTopLeft", "front", ""),
    "右下信息栏": ("InfoBottomRight", "front", ""),
    "法棒": ("Wand", "front", ""),
    "主角手": ("HeroHand", "front", ""),
}

# 2.5D 摆放。floor 贴在地面上（投影、花草、整块地）；stand 站在地上，FootY 是它的脚在画布上的 y，
# 决定它离相机多远；hud 贴在相机上（书和信息页），不随相机移动而错开。没列出来的层是棋盘、地形块或按钮。
FLOOR_LAYERS = {
    "Ground", "GroundFlowers", "CatCastleShadow", "CatCannonShadow", "EnemyCastleShadow", "EnemyPortalShadow",
    "EnemyCannonShadow", "TreeLeftShadow", "HayShadow", "CatPortalShadow", "ForegroundShadow",
}
STAND_FOOT = {
    "Mountain": 615, "TreeRight": 694, "EnemyPortalBack": 740, "EnemyPortalFront": 740,
    "EnemyCastle": 1028, "EnemyCannonBack": 1157, "EnemyCannonFront": 1157,
    "CatCastle": 1176, "CatCannonBack": 1315, "CatCannonFront": 1315,
    "Hay": 1464, "TreeLeftBack": 1515, "TreeLeftFront": 1515,
    "CatPortalBack": 1610, "CatPortalFront": 1610, "ForegroundBack": 2114, "ForegroundFront": 2114,
}
HUD_LAYERS = {"BookCover", "BookPage", "InfoTopLeft", "InfoBottomRight", "Wand", "HeroHand"}

# 棋盘：格子贴图、第 0 列第 0 行的左上角、单格大小。量自各层格线。
BOARDS = [
    # Id, 贴图, X0, Y0, CellW, CellH, 我方城堡微调 DX DY, 敌方城堡微调 DX DY（画布像素，正数向右向下）
    ("10x8", "Grid10x8", 1139.0, 670.0, 156.6, 145.75, 0, 0, 0, 0),
    ("8x6", "Grid8x6", 1004.0, 478.0, 229.625, 213.17, 0, 0, 0, 0),
    ("5x3", "Grid5x3", 1463.0, 910.0, 229.4, 212.33, 0, 0, 0, 0),
    # b1：截 5x3 最右边一格加凸出格
    ("1x1", "Grid1x1", 2380.0, 1121.0, 230.0, 212.0, 0, 0, 0, 0),
]
GRID1X1_CROP = (2330, 1070, 2900, 1385)

# 地形块摆在 8x6 的格子上（第 2 行），列的左边界如下。贴到别的棋盘时按单格大小缩放。
TILE_CELLS = {"water": 1466.0, "grass": 1696.0, "lava": 1926.0, "high": 2156.0, "rift": 2383.0}
TILE_CELL_Y = 1113.0
TILE_CELL_W = 230.0
TILE_CELL_H = 214.0

# 相机标定：8x6 层的外框（含外圈一格，10 列 8 行）对应 格子角度参考 层的四角。
FLAT_CORNERS = [(776.0, 264.0), (3071.0, 264.0), (776.0, 1977.0), (3071.0, 1977.0)]
REF_CORNERS_GUESS = [(1018.0, 611.0), (2822.0, 611.0), (769.0, 1903.0), (3071.0, 1897.0)]


def walk(group, prefix=""):
    for layer in group:
        if layer.is_group():
            # 名字叫「新建组」的组不算路径
            next_prefix = "" if layer.name == "新建组" else layer.name + "/"
            yield from walk(layer, next_prefix)
        else:
            yield prefix + layer.name, layer


def homography(src, dst):
    rows = []
    for (x, y), (u, v) in zip(src, dst):
        rows.append([x, y, 1, 0, 0, 0, -u * x, -u * y, -u])
        rows.append([0, 0, 0, x, y, 1, -v * x, -v * y, -v])
    _, _, vt = np.linalg.svd(np.array(rows))
    return vt[-1].reshape(3, 3) / vt[-1][-1]


def refine_corners(reference):
    # 在猜测位置附近找格线最密的横线，再取这条横线上格线的左右端点。
    arr = np.asarray(reference).astype(float)
    r, g, b, a = arr[..., 0], arr[..., 1], arr[..., 2], arr[..., 3]
    mask = (a > 40) & (g - b > 25)
    result = []
    for x_guess, y_guess in REF_CORNERS_GUESS:
        y0, y1 = int(y_guess) - 25, int(y_guess) + 25
        x0, x1 = int(x_guess) - 90, int(x_guess) + 90
        window = mask[y0:y1, x0:x1]
        y = y0 + int(np.argmax(window.sum(axis=1))) if window.sum() > 0 else int(y_guess)
        result.append((x_guess, float(y)))
    return result


def solve_camera(H, cx, cy, y_scale):
    # 平面坐标（y 乘 y_scale 后）到屏幕的单应，分解成针孔相机。焦距由 |r1|=|r2| 解出。
    T = np.array([[1.0, 0, -cx], [0, 1.0, -cy], [0, 0, 1.0]])
    S = np.diag([1.0, 1.0 / y_scale, 1.0])
    H2 = T @ H @ S
    a, b, c = H2[:, 0]
    d, e, g = H2[:, 1]
    f = math.sqrt((d * d + e * e - a * a - b * b) / (c * c - g * g))
    A = np.diag([1 / f, 1 / f, 1.0]) @ H2
    s = 2.0 / (np.linalg.norm(A[:, 0]) + np.linalg.norm(A[:, 1]))
    r1, r2, t = s * A[:, 0], s * A[:, 1], s * A[:, 2]
    if t[2] < 0:
        r1, r2, t = -r1, -r2, -t
    r3 = np.cross(r1, r2)
    R = np.column_stack([r1, r2, r3])
    C = -R.T @ t
    return f, R, C, float(np.dot(r1, r2))


def main():
    psd_path = sys.argv[1]
    os.makedirs(OUT_DIR, exist_ok=True)
    psd = PSDImage.open(psd_path)
    layers = list(walk(psd))
    by_name = {name: layer for name, layer in layers}

    rows = []
    missing = [name for name in LAYERS if name not in by_name]
    if missing:
        raise SystemExit("PSD 里找不到这些层：" + ", ".join(missing))

    priority = 0
    for name, layer in layers:
        spec = LAYERS.get(name)
        if not spec:
            print("跳过", name)
            continue
        asset, kind, group = spec
        foot = STAND_FOOT.get(asset, 0)
        if asset in FLOOR_LAYERS:
            kind = "floor"
        elif asset in STAND_FOOT:
            kind = "stand"
        elif asset in HUD_LAYERS:
            kind = "hud"
        image = layer.topil().convert("RGBA")
        left, top, right, bottom = image.getchannel("A").getbbox()
        image.crop((left, top, right, bottom)).save(os.path.join(OUT_DIR, asset + ".png"))
        priority += 1
        cell_x = TILE_CELLS.get(group, 0.0) if kind == "tile" else 0.0
        rows.append([asset, kind, group, left, top, right - left, bottom - top, priority, cell_x, foot])
        print(asset, kind, group, (left, top, right - left, bottom - top))
        if asset == "Grid5x3":
            # 给 b1 用的小棋盘：截出来后把边缘羽化
            cl, ct, cr, cb = GRID1X1_CROP
            crop = image.crop(GRID1X1_CROP)
            edge = Image.new("L", crop.size, 0)
            edge.paste(255, (24, 24, crop.size[0] - 24, crop.size[1] - 24))
            edge = edge.filter(ImageFilter.GaussianBlur(14))
            alpha = np.minimum(np.asarray(crop.getchannel("A")), np.asarray(edge)).astype(np.uint8)
            crop.putalpha(Image.fromarray(alpha))
            crop.save(os.path.join(OUT_DIR, "Grid1x1.png"))
            rows.append(["Grid1x1", "grid", "", cl, ct, cr - cl, cb - ct, priority, 0.0, 0])

    with open(os.path.join(DATA_DIR, "ArtLayers.csv"), "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["Id", "Kind", "Group", "X", "Y", "W", "H", "Order", "CellX", "FootY"])
        writer.writerows(rows)

    with open(os.path.join(DATA_DIR, "Boards.csv"), "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["Id", "Texture", "X0", "Y0", "CellW", "CellH", "PlayerDX", "PlayerDY", "EnemyDX", "EnemyDY"])
        writer.writerows(BOARDS)

    finder = by_name["取景框参考"].topil().convert("RGBA").getchannel("A").getbbox()
    view_w, view_h = finder[2] - finder[0], finder[3] - finder[1]
    cx, cy = (finder[0] + finder[2]) / 2, (finder[1] + finder[3]) / 2
    print("取景框", finder, view_w, view_h, view_w / view_h)

    corners = refine_corners(by_name["格子角度参考"].topil().convert("RGBA"))
    # 参考图左右对称，上下两条边取平均，相机就没有偏航和滚转。
    top = (corners[0][1] + corners[1][1]) / 2
    bottom = (corners[2][1] + corners[3][1]) / 2
    corners = [(corners[0][0], top), (corners[1][0], top), (corners[2][0], bottom), (corners[3][0], bottom)]
    print("参考四角", corners)
    H = homography(FLAT_CORNERS, corners)

    for y_scale in (1.0, TILE_CELL_W / TILE_CELL_H):
        f_px, R, C, ortho = solve_camera(H, cx, cy, y_scale)
        forward = R.T @ np.array([0, 0, 1.0])
        pitch = math.degrees(math.asin(abs(forward[2])))
        print(f"y_scale={y_scale:.4f} f={f_px:.1f} 俯角={pitch:.2f} 视野={math.degrees(2 * math.atan(view_w / 2 / f_px)):.2f} 高={abs(C[2]):.0f} ortho={ortho:.2e}")

    # 用格子为正方形的那一组：世界里单位的比例才对。
    y_scale = TILE_CELL_W / TILE_CELL_H
    f_px, R, C, _ = solve_camera(H, cx, cy, y_scale)
    forward = R.T @ np.array([0, 0, 1.0])
    pitch = math.degrees(math.asin(abs(forward[2])))
    # 世界坐标：画布 x → +Y，画布 y → -X（乘 y_scale），地面 Z=0，相机在 +Z。
    cam_x, cam_y, cam_z = -C[1], C[0], abs(C[2])

    # 自检：相机按 UE 的方式投回画布，和参考四角比较。
    theta = math.radians(pitch)
    for (x, y), (u, v) in zip(FLAT_CORNERS, corners):
        world = np.array([-y * y_scale, x, 0.0]) - np.array([cam_x, cam_y, cam_z])
        fwd = np.array([math.cos(theta), 0.0, -math.sin(theta)])
        up = np.array([math.sin(theta), 0.0, math.cos(theta)])
        depth = world @ fwd
        pu = cx + f_px * world[1] / depth
        pv = cy - f_px * (world @ up) / depth
        print("相机重投影误差", round(pu - u, 1), round(pv - v, 1))

    with open(os.path.join(DATA_DIR, "View.csv"), "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(["Id", "Value"])
        writer.writerow(["YScale", round(y_scale, 6)])
        writer.writerow(["Focal", round(f_px, 3)])
        writer.writerow(["CenterX", cx])
        writer.writerow(["CenterY", cy])
        writer.writerow(["ViewW", view_w])
        writer.writerow(["ViewH", view_h])
        writer.writerow(["CamX", round(cam_x, 3)])
        writer.writerow(["CamY", round(cam_y, 3)])
        writer.writerow(["CamZ", round(cam_z, 3)])
        writer.writerow(["Pitch", round(pitch, 4)])
        writer.writerow(["FovH", round(math.degrees(2 * math.atan(view_w / 2 / f_px)), 4)])
        writer.writerow(["TileCellY", TILE_CELL_Y])
        writer.writerow(["TileCellW", TILE_CELL_W])
        writer.writerow(["TileCellH", TILE_CELL_H])
        # 相机：跟随鼠标的幅度（世界单位）、开场推镜头
        writer.writerow(["SwayX", 70.0])
        writer.writerow(["SwayY", 40.0])
        writer.writerow(["IntroPush", 400.0])
        writer.writerow(["IntroSeconds", 0.9])
        # 城堡主体画出来的角：白色的右下角、黑色的左下角。图层外框比它大，所以是量出来的。
        writer.writerow(["CatCastleCornerX", 1134.0])
        writer.writerow(["CatCastleCornerY", 1176.0])
        writer.writerow(["EnemyCastleCornerX", 2862.0])
        writer.writerow(["EnemyCastleCornerY", 1028.0])

    # 自检：相机投回去和单应应该一致。
    for (x, y), (u, v) in zip(FLAT_CORNERS, corners):
        p = H @ np.array([x, y, 1.0])
        print("四角重投影误差", round(p[0] / p[2] - u, 2), round(p[1] / p[2] - v, 2))


if __name__ == "__main__":
    main()
