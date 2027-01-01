"""Runs the game.

    python tools/run.py --play                       play, with sound, keyboard and gamepad
                                                     (Share + Options, or Escape: the menu with every setting)
    python tools/run.py --battle 0,1,0 --frames 2000  a computer-against-computer fight, no window

--recompiled runs without the C. The disc image is found in data/, or named with --disc; tools/player_folders.py says
what lies where.
"""
import argparse
import os
import signal
import subprocess
import sys
from pathlib import Path

from player_folders import Folders, NoDisc

ROOT = Path(__file__).resolve().parent.parent
FOLDERS = Folders(ROOT, ROOT.parent / "BT2-Recomp")


def player_files():
    """For --play: the variables naming the player's settings, memory card and texture pack."""
    env = {"BT2_PLAYER_SETTINGS": str(FOLDERS.settings), "BT2_CARD_FOLDER": str(FOLDERS.card())}
    pack = FOLDERS.texture_pack()
    if pack:
        env["BT2_TEXTURE_PACK"] = str(pack)
    return env


STOPS = {  # runtime/host/stop_reasons.h, and the system's own (Linux: minus the signal).
    9: "The game stopped on an internal error.",
    10: "The graphics card stopped answering. Try less super-sampling or no HD textures (Graphics), or a newer driver.",
    11: "The game stopped making progress and was ended.",
    0xC0000005: "The game crashed.",
    **({-n: "The game crashed." for n in (signal.SIGSEGV, signal.SIGBUS, signal.SIGILL, signal.SIGFPE, signal.SIGABRT)} if os.name != "nt" else {}),
}


def play(command, env):
    """A player's run: its messages go to user/last-run.log. Says why it stopped when it did not end by the player."""
    log = ROOT / "user/last-run.log"
    while True:
        with open(log, "w", encoding="utf-8") as f:
            code = subprocess.run(command, cwd=ROOT, env=env, stdout=f, stderr=subprocess.STDOUT).returncode
        # 6: the menu's "Title screen". 7 and 8: its "Online battle". 2 and 4: one ended. The game starts again, straight to its title.
        if code not in (2, 4, 6, 7, 8):
            break
        env = {k: v for k, v in env.items() if k not in ("BT2_NET", "BT2_ONLINE")} | {"BT2_QUICK_TITLE": "1"}
        if code in (7, 8):
            env["BT2_ONLINE"] = "host" if code == 7 else "join"
    if code:
        lines = [x for x in log.read_text(encoding="utf-8", errors="replace").splitlines() if "failed" in x or "rror" in x]
        print(STOPS.get(code & 0xFFFFFFFF if os.name == "nt" else code, f"The game stopped (code {code})."), *lines[-2:], f"All its messages: {log}", sep="\n")
    return code


def drop_old_memory(runs, keep=20):
    """The game's memory at a run's end (<name>.json.ee.bin and .iop.bin, 34 MB) stays for the newest runs only."""
    ends = {}
    for f in runs.glob("*.json.?*.bin"):
        try:
            ends.setdefault(f.name.rsplit(".", 2)[0], []).append((f.stat().st_mtime, f))
        except OSError:  # Another run took it away.
            pass
    for files in sorted(ends.values(), key=max, reverse=True)[keep:]:
        for _, f in files:
            try:
                f.unlink(missing_ok=True)
            except OSError:  # In use: the next run takes it.
                pass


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
    p.add_argument("--no-pictures", action="store_true", help="draw nothing: compares the game's logic where there is no graphics card")
    p.add_argument("--hash", type=Path, help="write a hash of the game's memory per field, the main stack left out")
    p.add_argument("--name", default="run", help="name of the run's files in build/runs/; runs at the same time need their own")
    a = p.parse_args()
    if a.play and a.no_pictures:
        p.error("--play needs the pictures")
    env = dict(os.environ, BT2_GPU_GS="off" if a.no_pictures else "on")
    if a.play:
        FOLDERS.prepare()
    try:
        disc = a.disc or FOLDERS.disc()
    except NoDisc as e:
        sys.exit(str(e))
    if a.play:
        env.update(BT2_HOST_INPUT="1", BT2_VIEWER="1", BT2_AUDIO_DEVICE="1", **player_files())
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
    program = ROOT / "build" / a.config / ("LostCourage.exe" if os.name == "nt" else "lost-courage")
    if not program.is_file():
        sys.exit(f"Not built yet: {program} (README.md, Build and play)")
    command = [str(program), str(runs / f"{a.name}.json"), str(disc)]
    if a.play:
        return play(command, env)
    # A windowed program is given its outputs only when they are named.
    code = subprocess.run(command, cwd=ROOT, env=env, stdout=sys.stdout, stderr=sys.stderr).returncode
    drop_old_memory(runs)
    return code


if __name__ == "__main__":
    sys.exit(main())
