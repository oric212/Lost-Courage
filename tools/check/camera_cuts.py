"""Looks for camera cuts that the pictures in between would blend: camera_cuts.py [fighter...] (all: none given).

Each fighter does its large attacks by itself (BT2_DEBUG_ATTACK=all, decomp/src/battle/debug_attack.c), without a window
and sound, one at a time at the lowest priority (quiet.py). The program writes how far the camera goes in each step and whether it took that for a cut (BT2_CAMERA_LOG). A
step far larger than those just before and after it that was no cut is reported. "Too slow": see debug_attack.c.
"""
import os, re, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import quiet
from player_folders import Folders

OUT = ROOT / "build/camera-cuts"
FIGHTERS = 129
LINE = re.compile(r"^Camera (\S+) (\S+) (\d) (\w+) (\w+)", re.M)


def run(fighter):
    log, report = OUT / f"{fighter}.log", OUT / f"{fighter}.json"
    env = {k: v for k, v in os.environ.items() if not k.startswith("BT2_")} | {
        "BT2_MASTER_VOLUME": "0", "BT2_FIXED_CLOCK": "1", "BT2_RUN_AHEAD": "1", "BT2_GPU_GS": "on", "BT2_SCENE": "1",
        "BT2_SCENE_RATE": "60", "BT2_SCENE_REST": "1", "BT2_SCENE_SIZE": "480x270", "BT2_WIDESCREEN": "1",
        "BT2_START_BATTLE": f"{fighter},0,3", "BT2_START_BATTLE_PLAYER": "1", "BT2_START_BATTLE_CPU_LEVEL": "0",
        "BT2_DEBUG_ATTACK": "all", "BT2_CAMERA_LOG": "1", "BT2_FRAME_LIMIT": "6200"}
    with open(log, "w") as f:
        try:
            code = subprocess.run([str(ROOT / "build/Release/LostCourage.exe"), str(report), str(Folders(ROOT, ROOT.parent / "BT2-Recomp").disc())],
                                  cwd=ROOT, env=env, stdout=f, stderr=subprocess.STDOUT, timeout=120).returncode
        except subprocess.TimeoutExpired:
            code = "too slow"
    for part in OUT.glob(f"{fighter}.json*"):
        part.unlink()
    # The way in units and the turn in radians, both as one number, as in CamAnim_GetWay.
    steps = []
    for way, least, cut, old, new in LINE.findall(log.read_text(errors="replace")):
        turn = max(0.0, 2 * (1 - float(least))) ** 0.5
        steps.append((float(way) + 10 * turn, cut == "1", old, new))
    missed = []
    for n in range(2, len(steps) - 2):
        size, cut, old, new = steps[n]
        around = max(s[0] for s in steps[n - 2:n] + steps[n + 1:n + 3] if not s[1]) if any(not s[1] for s in steps[n - 2:n] + steps[n + 1:n + 3]) else 0
        if not cut and size > 1 and size > 4 * around:
            missed.append(f"step {n}: {size:.1f}, around it {around:.2f}, shot {old} to {new}")
    return fighter, code, len(steps), sum(s[1] for s in steps), missed


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    fighters = [int(a) for a in sys.argv[1:]] or range(FIGHTERS)
    quiet.enter()
    for fighter, code, steps, cuts, missed in map(run, fighters): # One at a time.
        print(f"{fighter}: {code}, {steps} steps, {cuts} cuts, {len(missed)} not taken for one", flush=True)
        for line in missed:
            print("   ", line, flush=True)


main()
