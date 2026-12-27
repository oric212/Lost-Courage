#!/usr/bin/env python3
"""Runs many scenes twice, from the C and recompiled, and compares how they end.

    python tools/check/sweep.py story [--part 0/4]    every story part: map, scenes, fight, results
    python tools/check/sweep.py towns                 the story maps' towns, their fights and the shop
    python tools/check/sweep.py fights                every fighter, on every stage
    python tools/check/sweep.py screens               the main menu's screens, with the fights they start
    python tools/check/sweep.py case <VAR=value> ...  one scene

Nothing is drawn and nobody plays: the computer has both sides. A scene is equal when both runs reach the same end with the
same fights, results and rewards, and their memory differs in no more than the usual leftovers. The rows go to
build/sweep/<name>.tsv, finished scenes are not run again without --again. The story's parts come from the disc:

    python ../BT2-Recomp/tools/ps2recomp/story_scenes.py --disc <iso> --executable decomp/disc/SLUS_214.41 --output build/sweep/scenes.json
"""
import argparse
import concurrent.futures
import json
import os
import subprocess
import sys
import threading
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import quiet
SCENES = ROOT / "build/sweep/scenes.json"
MEMORY = 0x3B4000, 0x1939000  # The game's data, without the stacks.

LEFTOVERS = 2000  # Words that differ in runs that play alike: unused stack copied into drawing lists, counters of loading.


def story():
    for p in json.loads(SCENES.read_text(encoding="utf8")):
        start = f"{p['episode']},{p['part']}"
        if p["story_marker"] is not None:
            yield {"BT2_START_EPISODE": f"{start},marker:{p['story_marker']}"}, 40000
        elif p.get("direct_story"):
            yield {"BT2_START_EPISODE": start}, 40000


def towns():
    seen = set()
    for p in json.loads(SCENES.read_text(encoding="utf8")):
        for marker, scene in sorted(p["markers"].items(), key=lambda m: int(m[0])):
            if scene != p["first_scene"] + 1 and scene not in seen:
                seen.add(scene)
                yield {"BT2_START_EPISODE": f"{p['episode']},{p['part']},marker:{marker}"}, 40000


def fights():
    for n in range(65):
        yield {"BT2_START_BATTLE": f"{n},{129 - n},{n % 16}", "BT2_START_BATTLE_CPU_LEVEL": str(2 + n % 6)}, 5000


def screens():
    for mode in (5, 6, 10, 24, 30, 38, 43, 48, 53, 61):
        yield {"BT2_START_SCREEN": str(mode)}, 6000


def run(name, env, frames, recompiled):
    env = {**{k: v for k, v in os.environ.items() if not k.startswith("BT2_")}, **env, "BT2_MASTER_VOLUME": "0", "BT2_FIXED_CLOCK": "1", "PYTHONDONTWRITEBYTECODE": "1"}
    command = [sys.executable, str(ROOT / "tools/run.py"), "--no-pictures", "--name", name, "--frames", str(frames)]
    with open(ROOT / f"build/sweep/{name}.log", "w") as log:
        code = subprocess.run(command + ["--recompiled"] * recompiled, env=env, stdout=log, stderr=subprocess.STDOUT).returncode
    report = json.loads((ROOT / f"build/runs/{name}.json").read_text(encoding="utf8")) if code == 0 else {}
    end = {k[8:]: v for k, v in report.items() if k.startswith("starter_") and k != "starter_confirmations"}
    return code, report.get("gs_display_flips"), end


def differing(a, b):
    x, y = (memoryview((ROOT / f"build/runs/{n}.json.ee.bin").read_bytes())[MEMORY[0]:MEMORY[1]].cast("I") for n in (a, b))
    return sum(p != q for p, q in zip(x, y))


def compare(env, frames, keep):
    text = " ".join(v for v in env.values())
    name = "sw-" + "".join(c if c.isalnum() else "_" for c in text)
    files = [ROOT / f"build/runs/{name}-{m}.json{e}" for m in "cr" for e in ("", ".ee.bin", ".iop.bin")]
    for f in files:
        f.unlink(missing_ok=True)
    (cc, cf, ce), (rc, rf, re_) = run(name + "-c", env, frames, False), run(name + "-r", env, frames, True)
    words = differing(name + "-c", name + "-r") if cc == rc == 0 else -1
    parts = [k for k in {*ce, *re_} if ce.get(k) != re_.get(k)]
    result = "stop" if cc or rc else "other end" if parts else "other time" if cf != rf else "other memory" if words > LEFTOVERS else "equal"
    if not keep:
        for f in files:
            if result == "equal" or f.suffix == ".bin":
                f.unlink(missing_ok=True)
    fought = "".join("+" if b.get("cleared") else "-" for b in ce.get("battles", []))
    return [text, result, f"{cc}/{rc}", f"{cf}/{rf}", str(words), fought, ",".join(sorted(parts))]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("what", choices=("story", "towns", "fights", "screens", "case"))
    p.add_argument("set", nargs="*", metavar="VAR=value")
    p.add_argument("--part", default="0/1", help="K/N: only every Nth scene from the Kth on")
    p.add_argument("--jobs", type=int, default=1, help="scenes at the same time, about 0.4 GB each")
    p.add_argument("--frames", type=int)
    p.add_argument("--again", action="store_true")
    p.add_argument("--keep", action="store_true", help="keep the memory of both runs for compare_memory.py")
    a = p.parse_args()
    quiet.enter()
    (ROOT / "build/sweep").mkdir(parents=True, exist_ok=True)
    k, n = map(int, a.part.split("/"))
    cases = [(dict(s.split("=", 1) for s in a.set), 6000)] if a.what == "case" else list(globals()[a.what]())[k::n]
    table = ROOT / f"build/sweep/{a.what}.tsv"
    done = {r.split("\t")[0] for r in table.read_text(encoding="utf8").splitlines()} if table.exists() and not a.again else set()
    if a.what != "case":
        cases = [c for c in cases if " ".join(c[0].values()) not in done]
    lock, counts = threading.Lock(), {}

    def one(case):
        row = compare(case[0], a.frames or case[1], a.keep)
        with lock:
            counts[row[1]] = counts.get(row[1], 0) + 1
            with open(table, "a", encoding="utf8") as f:
                f.write("\t".join(row) + "\n")
            print("  ".join(row), flush=True)

    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        list(pool.map(one, cases))
    print(counts)
    return set(counts) - {"equal"} != set()


if __name__ == "__main__":
    sys.exit(main())
