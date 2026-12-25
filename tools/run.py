"""Runs the game.

    python tools/run.py --play                       play, with sound, keyboard and gamepad
    python tools/run.py --battle 0,1,0 --frames 2000  a computer-against-computer fight, no window

--recompiled runs without the C. The disc image comes from --disc, or is the one .iso in disc/ or ../BT2-Recomp/rom/.
"""
import argparse
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def find_disc():
    for folder in (ROOT / "disc", ROOT.parent / "BT2-Recomp/rom"):
        images = sorted(folder.glob("*.iso"))
        if images:
            return images[0]
    sys.exit("No disc image: put your .iso in disc/, or name it with --disc")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path)
    p.add_argument("--config", choices=("Release", "Debug"), default="Release")
    p.add_argument("--play", action="store_true")
    p.add_argument("--battle", help="stage and fighters, as BT2_START_BATTLE takes them")
    p.add_argument("--frames", type=int, help="stop after this many pictures")
    p.add_argument("--recompiled", action="store_true", help="run without the C")
    p.add_argument("--check", type=Path, help="compare the C functions that only compute with the recompiled ones; the report's path")
    p.add_argument("--calls", type=int, default=50, help="with --check: calls compared of each function")
    p.add_argument("--part", help="with --check: K/N, only every Nth function from the Kth on, for N runs at the same time")
    p.add_argument("--selftest", type=int, help="with --check: first compare every function on this many made-up arguments")
    p.add_argument("--hash", type=Path, help="write a hash of the game's memory per field, the main stack left out")
    p.add_argument("--name", default="run", help="name of the run's files in build/runs/; runs at the same time need their own")
    a = p.parse_args()
    env = dict(os.environ, BT2_GPU_GS="on")
    if a.play:
        env.update(BT2_HOST_INPUT="1", BT2_VIEWER="1", BT2_VIEWER_SCALE="integer", BT2_AUDIO_DEVICE="1")
    if a.battle:
        env["BT2_START_BATTLE"] = a.battle
    if a.frames is not None:
        env["BT2_FRAME_LIMIT"] = str(a.frames)
    if a.recompiled:
        env["BT2_GAME_OFF"] = "all"
    if a.check:
        env["BT2_NATIVE_CHECK"] = f"{a.check}:all:{a.calls}"
        env.setdefault("BT2_NATIVE_CHECK_LIST", str(ROOT / "build/game/pure.txt") + (f"*{a.part}" if a.part else ""))
    if a.selftest:
        env["BT2_GAME_SELFTEST"] = str(a.selftest)
    if a.hash:
        env.setdefault("BT2_STATE_HASH_SKIP", "1ff0-2000")
        env["BT2_STATE_HASH"] = str(a.hash)
    runs = ROOT / "build/runs"
    runs.mkdir(parents=True, exist_ok=True)
    program = ROOT / "build" / a.config / "bt2-native.exe"
    return subprocess.run([str(program), str(runs / f"{a.name}.json"), str(a.disc or find_disc())], cwd=ROOT, env=env).returncode


if __name__ == "__main__":
    sys.exit(main())
