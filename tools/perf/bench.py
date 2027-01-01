#!/usr/bin/env python3
"""Replays BT2-Recomp's recorded session (its docs/guides/RECIPES.md, "The benchmark") without a window, as fast as it
goes, and prints the time: python tools/perf/bench.py c|recompiled|recomp [pictures] [light|window]

c: this program; recompiled: this program without the C; recomp: BT2-Recomp's own, whose
built folder the variable BT2_RECOMP names. The first fight ends at picture 5300,
the third at 11000, the seventh at 24098. light: plain graphics, so
the game's code counts for more; window: at real speed on the second screen, silent, with the dropped frames.
Run one at a time. The logs go to build/bench/<name>/.

The recording is button presses by field, made with BT2-Recomp: it fits only while menus and loading take as long as
there. What this program does faster is switched off here (REPLAY). A run without its fights ends with an error; when
that happens after a change to menus or loading, compare "the main menu at field ..." in the logs: 1325 in BT2-Recomp."""
import ctypes
import os
import re
import shutil
import subprocess
import sys
import time
from ctypes import wintypes
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from player_folders import Folders
RELEASE = ROOT / "recompiled/build/probe/Release"  # The session's memory card and button pictures (take_recompiled.py).
SESSION = ROOT / "recompiled/work/perf/bench60-20261215-115121"

# Files take their fields again; and so does the archives' unpacker (recompiled in the place of the C: decomp's file.c).
REPLAY = {"BT2_FILES_AT_ONCE": "0", "BT2_GAME_OFF": "func_002B24C8"}
EARLIER = 9  # Fields: the C loads a save without reading its icon files (decomp's mc.c), so the main menu comes at field 1316.
FIGHT_PICTURES = {5300: 3384, 24098: 18000}  # Of the game's own; BT2-Recomp and this program draw the same number.

which, pictures, how = (sys.argv[1:] + ["5300", ""][len(sys.argv) - 2:])[:3]
if which == "recomp" and "BT2_RECOMP" not in os.environ:
    sys.exit("Set BT2_RECOMP to the folder of a built BT2-Recomp")
RECOMP = Path(os.environ.get("BT2_RECOMP", ROOT))
out = ROOT / "build/bench" / which
shutil.rmtree(out, ignore_errors=True)
out.mkdir(parents=True)
shutil.copytree(RELEASE / "saves/Card 2", out / "card")
env = {k: v for k, v in os.environ.items() if not k.startswith("BT2_")}
env.update(
    BT2_GPU_GS="on", BT2_HD_TEXTURES=str(ROOT / "data/textures/SLUS-21441-texture pack 2"), BT2_HD_BUTTONS="xbox",
    BT2_SUPER_SAMPLING="16", BT2_WIDESCREEN="1", BT2_SIXTY_FPS="1", BT2_BACKGROUND_BLUR="1", BT2_EDGE_FILTER="1",
    BT2_FAST_LOADING="1", BT2_QUICK_START="1", BT2_LOW_INPUT_LAG="1", BT2_STRUGGLE_BUTTONS="1",
    BT2_TEXTURE_OVERRIDES=str(RELEASE / "assets/struggle-buttons/xbox"), BT2_CARD_FOLDER=str(out / "card"),
    BT2_PROFILE_TOTALS="1", BT2_FRAME_LIMIT=pictures, BT2_PAD_SCRIPT=(SESSION / "pad.txt").read_text().strip())
if how == "light":
    for name in ("BT2_HD_TEXTURES", "BT2_HD_BUTTONS", "BT2_TEXTURE_OVERRIDES", "BT2_SIXTY_FPS", "BT2_EDGE_FILTER", "BT2_BACKGROUND_BLUR"):
        del env[name]
    env["BT2_SUPER_SAMPLING"] = "1"
if how == "window":
    env.update(BT2_VIEWER="1", BT2_VIEWER_CLOSE="1", BT2_AUDIO_DEVICE="1", BT2_MASTER_VOLUME="0", BT2_VARIABLE_REFRESH="1",
               BT2_WINDOW_AT="12000,12000", BT2_LATENCY_LOG=str(out / "latency.log"))
if which == "recomp":  # Its names for two settings (its runtime/game/game_main.cpp).
    env["BT2_GAME_PATCHES"] = "widescreen"
    if how != "light":
        env["BT2_DOF_STRENGTH"] = "25"
# Taken from the environment: the samples; the look of fights; the resolution without a window; the wait that keeps a
# fight's pictures even (in_between_frames.h); the graphics card's time; the new renderer (scene/scene_live.h).
for name in ("BT2_SUPER_SAMPLING", "BT2_ENERGY_LIGHT", "BT2_CONTACT_SHADOWS", "BT2_RICH_COLOURS", "BT2_SMOOTH_EFFECTS", "BT2_SCANOUT_QUAD",
             "BT2_EARLY_MARGIN_US", "BT2_GPU_TIMESTAMPS", "BT2_SCENE", "BT2_SCENE_SIZE", "BT2_SCENE_RATE", "BT2_SCENE_REST", "BT2_SCENE_SNAPSHOT",
             "BT2_SCENE_WAYS", "BT2_GPU_GS_SNAPSHOT", "BT2_VIF1_DUMP", "BT2_NATIVE_BLOOM"):
    if name in os.environ:
        env[name] = os.environ[name]
if which != "recomp":
    env.update(REPLAY)
if which == "recompiled":
    env["BT2_GAME_OFF"] = "all"
elif which != "recomp":
    steps = (step.split(":", 1) for step in env["BT2_PAD_SCRIPT"].split(","))
    env["BT2_PAD_SCRIPT"] = ",".join(f"{int(field) - EARLIER}:{buttons}" for field, buttons in steps)
program = RECOMP / "build/probe/Release/bt2-entry-probe.exe" if which == "recomp" else ROOT / "build/Release/LostCourage.exe"
disc = Folders(ROOT).disc()
start = time.perf_counter()
with open(out / "run.log", "w") as log:
    process = subprocess.Popen([str(program), str(out / "stop.json"), str(disc)], env=env, stdout=log, stderr=subprocess.STDOUT,
                               cwd=RECOMP if which == "recomp" else ROOT)
    code = process.wait()
seconds = time.perf_counter() - start
for end in ("ee", "iop"):  # The game's memory at the end, 34 MB a run: nothing here reads it.
    (out / f"stop.json.{end}.bin").unlink(missing_ok=True)
times = [wintypes.FILETIME() for _ in range(4)]
ctypes.windll.kernel32.GetProcessTimes(wintypes.HANDLE(int(process._handle)), *map(ctypes.byref, times))
processor = sum((t.dwHighDateTime << 32 | t.dwLowDateTime) / 1e7 for t in times[2:])
print(f"{which}: exit {code}, {seconds:.1f} s, {int(pictures) / seconds:.0f} pictures/s, processor {processor:.1f} s")
# The outline is drawn once for each picture of a fight, at every setting and in both programs, and nowhere else.
fights = max(map(int, re.findall(r"Native passes:.*ink-edges (\d+)", (out / "run.log").read_text(errors="replace"))), default=0)
expected = FIGHT_PICTURES.get(int(pictures))
print(f"{fights} pictures of fights" + (f" (the recording has {expected})" if expected else ""))
if code:
    sys.exit(f"The run failed: {out / 'run.log'}")
if not fights:
    sys.exit("NO FIGHT WAS REACHED: the time above means nothing. The first one begins at about picture 1,900; in a longer run the "
             "recorded presses no longer fit the menus (see the top of this file).")
if expected and abs(fights - expected) > expected // 50:
    sys.exit("THESE ARE NOT THE RECORDED FIGHTS: the time above cannot be compared with others (see the top of this file).")
