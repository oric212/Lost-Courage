#!/usr/bin/env python3
"""Runs many scenes with the new renderer beside the original, and compares their pictures.

    python tools/check/scene_sweep.py fights|story|towns|screens [--part 0/4] [--jobs 1]
    python tools/check/scene_sweep.py case <VAR=value> ...

The scenes are tools/check/sweep.py's. No window, no sound. Every --every-th picture is taken from both renderers in the
same run, brought to 640 x 448 and compared in blocks of 16 x 16. The rows go to build/scenesweep/<what>.tsv: the scene, the
exit code, steps, steps the new renderer could not draw and why, pipelines it lacked, pictures compared, and the worst
picture's flip, mean difference and worst block (of 255). The worst pictures stand beside it as .png: original, new, difference.
"""
import argparse
import concurrent.futures
import os
import re
import shutil
import subprocess
import sys
import threading
from pathlib import Path

import numpy as np
from PIL import Image

import sweep

sys.path.insert(0, str(sweep.ROOT / "tools"))
import quiet
from player_folders import Folders

ROOT = sweep.ROOT
OUT = ROOT / "build/scenesweep"
DISC = Folders(ROOT, ROOT.parent / "BT2-Recomp").disc()
PROGRAM = OUT / "program" / ("LostCourage.exe" if os.name == "nt" else "lost-courage")  # A copy: the build can go on beside the sweep.
LOOKS = "BT2_ENERGY_LIGHT", "BT2_CONTACT_SHADOWS", "BT2_RICH_COLOURS", "BT2_BACKGROUND_BLUR"


def picture(path):
    return np.asarray(Image.open(path).convert("RGB").resize((640, 448), Image.BOX), dtype=np.float32)


def difference(a, b):
    """The mean over the picture, and the block whose mean colour is furthest off (edges and fine detail fall out)."""
    blocks = np.abs((a - b).reshape(28, 16, 40, 16, 3).mean((1, 3))).mean(2)
    return float(np.abs(a - b).mean()), float(blocks.max())


def run(env, frames, every, looks):
    text = " ".join(env.values())
    name = "sc-" + "".join(c if c.isalnum() else "_" for c in text) + "-looks" * looks
    shots = OUT / name
    shots.mkdir(parents=True, exist_ok=True)
    flips = range(every, min(frames, 12000), every)
    # Relative to the program's folder: an entry's path must not hold another colon.
    # The original is taken at the next flip too: in fights both name a step's picture by the same flip, elsewhere the original
    # shows at flip N + 1 what the new renderer calls N (seen 2026-12-27 over nine flips each of three scenes).
    entries = lambda kind, last: ";".join(f"{f + k}:build/scenesweep/{name}/{kind}{f + k}.ppm" for f in flips for k in range(last + 1))
    base = {k: v for k, v in os.environ.items() if not k.startswith("BT2_")}
    base |= {"BT2_MASTER_VOLUME": "0", "BT2_FIXED_CLOCK": "1", "BT2_RUN_AHEAD": "1", "PYTHONDONTWRITEBYTECODE": "1",
             "BT2_SCENE": "1", "BT2_SCENE_RATE": "30", "BT2_SCENE_REST": "0", "BT2_SCENE_WAYS": "1", "BT2_SCENE_SIZE": "1280x896",
             "BT2_SCENE_SNAPSHOT": entries("n", 0), "BT2_GPU_GS_SNAPSHOT": entries("o", 1), "BT2_WIDESCREEN": "1"}
    # As the game draws it; or with the PC's looks, which the original has from 4x on.
    base |= {**dict.fromkeys(LOOKS, "1"), "BT2_SUPER_SAMPLING": "4"} if looks else {"BT2_SMOKE": "0"}
    log = OUT / f"{name}.log"
    with open(log, "w") as f:
        code = subprocess.run([str(PROGRAM), str(ROOT / f"build/runs/{name}.json"), str(DISC)], cwd=ROOT, env=base | {"BT2_GPU_GS": "on", "BT2_FRAME_LIMIT": str(frames)} | env, stdout=f, stderr=subprocess.STDOUT).returncode
    said = log.read_text(encoding="utf8", errors="replace")
    steps = re.search(r"New renderer: (\d+) steps \((\d+) not drawable", said)
    if "everything runs recompiled" in said:
        sys.exit(f"The game's C was not found: {log}")
    why = re.findall(r"not drawable: (.*)", said) + re.findall(r"new renderer stopped: (.*)", said) + re.findall(r"drawn without its texture, (left out: .*)", said)
    ways = re.search(r"New ways to draw [^:]*:(.*)", said)
    found = []
    for f in flips:
        originals, new = [o for o in (shots / f"o{f}.ppm", shots / f"o{f + 1}.ppm") if o.exists()], shots / f"n{f}.ppm"
        if originals and new.exists():
            y = picture(new)
            found.append(min(((*difference(x, y)[::-1], f, x, y) for x in map(picture, originals)), key=lambda r: r[1]))  # The same moment has the smaller mean; by the worst block a fault in one place chose the wrong one.
    found.sort(key=lambda r: -r[0])
    for block, _, f, x, y in found[:2]:
        Image.fromarray(np.hstack([x, y, np.clip(np.abs(x - y) * 4, 0, 255)]).astype(np.uint8)).save(OUT / f"{name}-{f}.png")
    for f in shots.iterdir():
        f.unlink()
    shots.rmdir()
    for end in ("", ".ee.bin", ".iop.bin"):
        (ROOT / f"build/runs/{name}.json{end}").unlink(missing_ok=True)
    worst = [f"{r[2]}:{r[1]:.1f}:{r[0]:.0f}" for r in found[:4]]
    return [text, str(code), *(steps.groups() if steps else ("-", "-")), "; ".join(why) or "-", ways[1].strip() if ways and ways[1].strip() else "-", str(len(found)), " ".join(worst)]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=("story", "towns", "fights", "screens", "case"))
    p.add_argument("set", nargs="*", metavar="VAR=value")
    p.add_argument("--part", default="0/1")
    p.add_argument("--jobs", type=int, default=1)
    p.add_argument("--frames", type=int)
    p.add_argument("--every", type=int, default=150)
    p.add_argument("--looks", action="store_true", help="with the PC's looks: blast lighting, soft shadows, vivid colours, finer smoke, lighter blur; rows go to <what>-looks.tsv")
    p.add_argument("--again", action="store_true")
    p.add_argument("--fresh", action="store_true", help="copy the built program first (always, when there is no copy)")
    a = p.parse_args()
    quiet.enter()
    for folder in (OUT, ROOT / "build/runs"):
        folder.mkdir(parents=True, exist_ok=True)
    built = ROOT / "build/Release" / PROGRAM.name
    if a.fresh or not PROGRAM.exists() or not (OUT / "game").exists():
        PROGRAM.parent.mkdir(exist_ok=True)
        for f in (built, built.with_suffix(".pdb")):
            if f.exists():
                shutil.copy2(f, PROGRAM.parent)
        # Its C lies beside the program's folder (runtime/native/game_block.cpp); without it the recompiled game runs.
        shutil.copytree(ROOT / "build/game", OUT / "game", dirs_exist_ok=True)
    k, n = map(int, a.part.split("/"))
    cases = [(dict(s.split("=", 1) for s in a.set), 6000)] if a.what == "case" else list(getattr(sweep, a.what)())[k::n]
    table = OUT / f"{a.what}{'-looks' * a.looks}.tsv"
    done = {r.split("\t")[0] for r in table.read_text(encoding="utf8").splitlines()} if table.exists() and a.what != "case" and not a.again else set()
    cases = [c for c in cases if " ".join(c[0].values()) not in done]
    lock = threading.Lock()

    def one(case):
        row = run(case[0], a.frames or case[1], a.every, a.looks)
        with lock:
            with open(table, "a", encoding="utf8") as f:
                f.write("\t".join(row) + "\n")
            print("  ".join(row), flush=True)

    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        list(pool.map(one, cases))


if __name__ == "__main__":
    main()
