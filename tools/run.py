"""Runs the game.

    python tools/run.py --play                       play, with sound, keyboard and gamepad
                                                     (Share + Options, or Escape: the menu with every setting)
    python tools/run.py --battle 0,1,0 --frames 2000  a computer-against-computer fight, no window

--recompiled runs without the C. The disc image comes from --disc, or is the one .iso in disc/ or ../BT2-Recomp/rom/.
"""
import argparse
import os
import shutil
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


def player_files():
    """The player's settings, memory card and texture pack, for --play: the variables naming them.

    They lie in user/, which git ignores. The first start copies the settings and the memory card of ../BT2-Recomp, when
    they are there; the originals are only read."""
    user, recomp = ROOT / "user", ROOT.parent / "BT2-Recomp"
    release = recomp / "build/probe/Release"
    (user / "cards").mkdir(parents=True, exist_ok=True)
    settings = user / "settings"
    if not settings.exists():
        old = recomp / "user/settings"
        if old.exists():
            shutil.copy2(old, settings)
        else:
            settings.write_text("", encoding="utf-8")
    values = dict(line.split("=", 1) for line in settings.read_text(encoding="utf-8").splitlines() if "=" in line)
    name = {k.strip(): v.strip() for k, v in values.items()}.get("memory_card", "")
    if not name:
        cards = sorted(p.name for p in (user / "cards").iterdir() if p.is_dir())
        name = cards[0] if cards else "Card 1"
    card = user / "cards" / name
    if not card.exists():
        old = release / "saves" / name
        if old.is_dir():
            shutil.copytree(old, card)
        else:
            card.mkdir()
    env = {"BT2_PLAYER_SETTINGS": str(settings), "BT2_CARD_FOLDER": str(card)}
    packs = sorted(p for p in (user / "textures").glob("*") if p.is_dir()) or \
        sorted(p for p in (release / "data/textures").glob("SLUS-21441*") if p.is_dir())
    if packs:
        env["BT2_TEXTURE_PACK"] = str(packs[0])
    return env


STOPS = {  # runtime/host/stop_reasons.h, and Windows' own.
    9: "The game stopped on an internal error.",
    10: "The graphics card stopped answering. Try less super-sampling or no HD textures (Graphics), or a newer driver.",
    11: "The game stopped making progress and was ended.",
    0xC0000005: "The game crashed.",
}


def play(command, env):
    """A player's run: its messages go to user/last-run.log. Says why it stopped when it did not end by the player."""
    log = ROOT / "user/last-run.log"
    while True:
        with open(log, "w", encoding="utf-8") as f:
            code = subprocess.run(command, cwd=ROOT, env=env, stdout=f, stderr=subprocess.STDOUT).returncode
        if code != 6:  # 6: the menu's "Title screen", the game starts again, straight to its title.
            break
        env = dict(env, BT2_QUICK_TITLE="1")
    if code not in (0, 2, 4):  # 2 and 4: an online battle ended.
        lines = [x for x in log.read_text(encoding="utf-8", errors="replace").splitlines() if "failed" in x or "rror" in x]
        print(STOPS.get(code & 0xFFFFFFFF, f"The game stopped (code {code})."), *lines[-2:], f"All its messages: {log}", sep="\n")
    return code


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
    program = ROOT / "build" / a.config / "bt2-native.exe"
    command = [str(program), str(runs / f"{a.name}.json"), str(a.disc or find_disc())]
    if a.play:
        return play(command, env)
    return subprocess.run(command, cwd=ROOT, env=env).returncode


if __name__ == "__main__":
    sys.exit(main())
