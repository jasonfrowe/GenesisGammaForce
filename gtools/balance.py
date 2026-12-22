#!/usr/bin/env python3
"""Weighs the weapons against the stages: how much of what comes does each one destroy?

A ship that can't be hit sweeps left and right along the bottom with one weapon held, every weapon
at every level asked for, in headless MAME (tools/play.sh), and the game's counters tell what
came and what was destroyed. It aims at nothing: this is what a weapon does with no effort.

    python3 gtools/balance.py [--rom DIR] [--levels 1,3] [--stages 1,3,8] [--weapons spread,vulcan] [--still] [--done 6]
    python3 gtools/balance.py --boss ...     how many seconds each stage's boss takes instead (- is over 100)

--rom is a folder with a copy of rom.bin and rom.out to compare with (default out/).
"""

import argparse
import os
import subprocess
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUTTONS = {"vulcan": "A", "homing": "B", "plasma": "AB", "spread": "C", "wide": "AC", "missile": "BC", "sword": "X"}
START, FRAMES, ACROSS = 260, 3000, 116  # most of a stage; the playfield at firing speed
BOSS_FRAMES = 6000


def script(weapon, level, stage, still, boss, done):
    lines = ["100 poke {difficulty} 00", "100 poke {no_cutscenes} 01", "100 poke {test_god} 01",
             f"100 poke {{first_stage}} {stage - 1:02x}", f"100 poke {{test_level}} {level:02x}", "120 tap P1 Start",
             f"200 poke {{stages_done}} {done:02x}"]
    lines += [f"{START} press P1 {b}" for b in BUTTONS[weapon]]
    end = START + (BOSS_FRAMES if boss else FRAMES)
    if boss:
        lines.append("100 poke {test_boss} 01")
    if not still:
        f, right = START - ACROSS // 2, True
        while f < end:
            lines += [f"{max(f, START)} press P1 {'Right' if right else 'Left'}",
                      f"{f + ACROSS} release P1 {'Right' if right else 'Left'}"]
            f, right = f + ACROSS, not right
    if boss:
        lines += [f"{f} peek {{stage_phase}} 1" for f in range(START, end, 30)]
    lines += [f"{end} peek {{{n}}} 2" for n in ("en_came", "en_killed", "en_killed_hp", "lag_frames")]
    lines.sort(key=lambda s: int(s.split()[0]))
    return "\n".join(lines + [f"{end + 200} exit"]) + "\n"


def run(job):
    rom, out, weapon, level, stage, still, boss, done = job
    d = out / f"{weapon}{level}s{stage}{'still' if still else ''}{'boss' if boss else ''}done{done}"
    src = out / f"{d.name}.txt"
    src.write_text(script(weapon, level, stage, still, boss, done))
    r = subprocess.run([str(ROOT / "tools/play.sh"), str(src), str(d)], capture_output=True, text=True,
                       env=dict(os.environ, ROM=str(rom / "rom.bin"), ELF=str(rom / "rom.out")))
    rows = [l.split() for l in (d / "play.txt").read_text().splitlines()] if r.returncode == 0 else []
    if boss and rows:
        fight = [int(x[0]) for x in rows[:-4] if x[2] == "03"]  # SP_BOSS
        return (weapon, level, stage), (len(fight) // 2 if fight and fight[-1] < BOSS_FRAMES + START - 60 else None)
    v = [int("".join(x[2:4]), 16) for x in rows]
    if len(v) != 4:
        raise RuntimeError(f"{d.name}: {r.stdout}{r.stderr}")
    return (weapon, level, stage), v


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--rom", type=Path, default=ROOT / "out", help="folder with rom.bin and rom.out")
    ap.add_argument("--boss", action="store_true", help="time the bosses")
    ap.add_argument("--levels", default="1,3")
    ap.add_argument("--stages", default="1,3,8")
    ap.add_argument("--weapons", default=",".join(BUTTONS))
    ap.add_argument("--still", action="store_true", help="the ship stays in the middle")
    ap.add_argument("--done", type=int, default=0, help="stages finished before this one: 3 and 6 toughen the enemies")
    ap.add_argument("--jobs", type=int, default=8)
    a = ap.parse_args()
    levels, stages = ([int(x) for x in s.split(",")] for s in (a.levels, a.stages))
    out = a.rom / "balance"
    out.mkdir(exist_ok=True)
    jobs = [(a.rom.resolve(), out.resolve(), w, l, s, a.still, a.boss, a.done) for w in a.weapons.split(",") for l in levels for s in stages]
    with ThreadPoolExecutor(a.jobs) as pool:
        res = dict(pool.map(run, jobs))
    if a.boss:
        print("seconds to destroy the boss of stage " + ", ".join(map(str, stages)))
        for w in a.weapons.split(","):
            for l in levels:
                print(f"{w:8} LV{l}  " + "  ".join(f"{res[w, l, s] or '-':>4}" for s in stages))
        return
    print("% of enemies destroyed / % of their HP rate, by stage " + ", ".join(map(str, stages)))
    for w in a.weapons.split(","):
        for l in levels:
            v = [res[w, l, s] for s in stages]
            print(f"{w:8} LV{l}  " + "  ".join(f"{100 * k // max(c, 1):3}%" for c, k, _, _ in v) +
                  f"   all {100 * sum(x[1] for x in v) // sum(x[0] for x in v):3}%  {sum(x[2] for x in v) * 60 / FRAMES / len(v):5.1f} HP/s"
                  f"  lag {[x[3] for x in v]}")


if __name__ == "__main__":
    main()
