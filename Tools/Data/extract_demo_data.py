# 从策划的 demo 里导出局外数据，写成 Data/*.csv。demo 更新后重跑一次。
# 用法：py -3 Tools/Data/extract_demo_data.py
# 成长树的价格和效果与配置表 (2) 一致；地图和前置关系只有 demo 里有。

import csv
import json
import os
import re
import sys

sys.stdout.reconfigure(encoding="utf-8")

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
DEMO = os.path.join(ROOT, "Docs", "参考", "碰撞猫-完整版-水大陆.html")
DATA = os.path.join(ROOT, "Data")

text = open(DEMO, encoding="utf-8").read()


def write(name, header, rows):
    with open(os.path.join(DATA, name + ".csv"), "w", encoding="utf-8", newline="") as f:
        writer = csv.writer(f, lineterminator="\n")
        writer.writerow(header)
        writer.writerows(rows)
    print(name, len(rows))


# 剧情：换行存成字面的 \n，读取时还原
story = []
block = text[text.index("const STORY={"): text.index("let storyOnDone")]
for match in re.finditer(r"(\w+):\{title:'([^']*)',text:'((?:[^'\\]|\\.)*)'\}", block):
    story.append([match.group(1), match.group(2), match.group(3)])
write("Story", ["Id", "Title", "Text"], story)

# 成长树
tree = []
block = text[text.index("const TREE_ITEMS=["): text.index("const BOSSES=")]
for line in block.splitlines():
    if "{id:" not in line:
        continue

    def field(name):
        found = re.search(name + r":'([^']*)'", line)
        return found.group(1) if found else ""

    def number(name):
        found = re.search(name + r":(-?[\d.]+)", line)
        return found.group(1) if found else "0"

    parents = re.search(r"parents:\[([^\]]*)\]", line).group(1).replace("'", "").replace(",", ";")
    tree.append(
        [field("id"), field("kind"), field("buff"), number("val"), field("label"), number("price"), parents, field("card"), field("elite"), number("x"), number("y")]
    )
write("Tree", ["Id", "Kind", "Buff", "Val", "Label", "Price", "Parents", "Card", "Elite", "X", "Y"], tree)

# 地图
map_json = re.search(r"const MAP_DATA=(\{.*?\});", text).group(1)
map_data = json.loads(map_json)
NUM_TO_LEVEL = {1: "b1", 2: "b2", 3: "b3", 4: "b4", 5: "b5", 6: "b6", 7: "b7", 8: "b8", 9: "b9", 10: "b10", 12: "b12"}
SPECIAL = {(8, 2): "ch1", (10, 3): "ch2", (10, 4): "ch3", (7, 3): "ev1", (10, 2): "ev2"}
PRE = {
    "b1": [], "b2": ["b1"], "b3": ["b2"], "b4": ["b3"],
    "ch1": ["b4"], "ev1": ["b4"],
    "b5": ["ch1", "ev1"], "b6": ["b5"],
    "b7": ["b6"], "ev2": ["b6"],
    "b8": ["b7", "ev2"], "b9": ["b8"],
    "b10": ["b9"], "ch2": ["b9"],
    "elite": ["b10"], "b12": ["b10", "ch2"],
    "ch3": ["b12"], "boss": ["ch3"],
}
BRANCH = {"ch1": 1, "ev1": 1, "b7": 2, "ev2": 2, "b10": 3, "ch2": 3}

cells = []
nodes = []
for cell in map_data["cells"]:
    col, row = cell["col"], cell["row"]
    if cell.get("terrain"):
        cells.append([f"{col}_{row}", col, row, cell["terrain"]])
    kind = cell.get("node")
    if not kind:
        continue
    num = cell.get("num", 0)
    if kind == "battle" and num == 13:  # demo 把第 13 格当第 1 关
        num = 1
    if kind == "battle" and num == 11:
        kind = "elite"
    level, suffix = "", ""
    if kind == "battle":
        level = suffix = NUM_TO_LEVEL[num]
    elif kind in ("elite", "boss"):
        level = suffix = kind
    elif kind in ("chest", "event"):
        suffix = SPECIAL[(col, row)]
    else:
        suffix = kind
    pre = ";".join("c1_" + p for p in PRE.get(suffix, []))
    nodes.append(["c1_" + suffix, kind, col, row, num, level, pre, BRANCH.get(suffix, 0)])
nodes.append(["c1_end", "end", 8, 4, 0, "", "", 0])
write("MapCells", ["Id", "Col", "Row", "Terrain"], cells)
write("MapNodes", ["Id", "Type", "Col", "Row", "Num", "Level", "Pre", "Branch"], nodes)

edges = [[f"e{i}", e["from"][0], e["from"][1], e["to"][0], e["to"][1]] for i, e in enumerate(map_data["edges"])]
edges.append([f"e{len(edges)}", 5, 1, 6, 2])
write("MapEdges", ["Id", "FromCol", "FromRow", "ToCol", "ToRow"], edges)

# 关卡提示
tips = dict(re.findall(r"(\w+):\{cols:.*?tip:'([^']*)'", text[text.index("// ===== 第1章"): text.index("const canvas=")], flags=re.S))
levels_path = os.path.join(DATA, "Levels.csv")
rows = list(csv.reader(open(levels_path, encoding="utf-8", newline="")))
if "Tip" not in rows[0]:
    rows[0].append("Tip")
    for row in rows[1:]:
        row.append(tips.get(row[0], ""))
    with open(levels_path, "w", encoding="utf-8", newline="") as f:
        csv.writer(f, lineterminator="\n").writerows(rows)
print("Tips", len(tips))
