# 汇总 Cat.Sim 的输出：每关的胜率、折返率、交战时间、敌人用卡次数。
# 用法：py -3 Tools/Data/sim_report.py <日志文件>

import collections
import re
import sys

sys.stdout.reconfigure(encoding="utf-8")

LINE = re.compile(
    r"SIM (\S+) seed=(\d+) steps=(\d+) events=\d+ crc=(\w+) result=(\d) stars=(\d) reward=(\d+) "
    r"moves=(\d+) back=(\d+) contact=(-?\d+) cards=(\d+) lost=(\d+)"
)
STEP_SECONDS = 0.14

rows = collections.OrderedDict()
for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
    match = LINE.search(line)
    if match:
        rows.setdefault(match.group(1), []).append(match.groups())

print("关卡 局数 胜 负 未结束 平均秒 敌移动 折返% 首次交战(秒) 敌用卡 我方阵亡 3星")
for level, runs in rows.items():
    wins = sum(1 for r in runs if r[4] == "1")
    loses = sum(1 for r in runs if r[4] == "2")
    moves = sum(int(r[7]) for r in runs)
    back = sum(int(r[8]) for r in runs)
    contacts = [int(r[9]) for r in runs if int(r[9]) >= 0]
    print(
        level,
        len(runs),
        wins,
        loses,
        len(runs) - wins - loses,
        round(sum(int(r[2]) for r in runs) / len(runs) * STEP_SECONDS),
        moves,
        f"{back / moves * 100:.1f}" if moves else "-",
        round(sum(contacts) / len(contacts) * STEP_SECONDS) if contacts else "-",
        round(sum(int(r[10]) for r in runs) / len(runs), 1),
        round(sum(int(r[11]) for r in runs) / len(runs), 1),
        sum(1 for r in runs if r[5] == "3"),
    )
