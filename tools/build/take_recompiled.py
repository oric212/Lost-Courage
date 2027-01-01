"""Copies what this project needs of a built BT2-Recomp into recompiled/, which git ignores. Once: BT2-Recomp is not read after it.

    python tools/build/take_recompiled.py [BT2-Recomp's folder]    (without one: ../BT2-Recomp)

The paths stay as they are there. The build needs the recompiled code, its lists, paraLLEl-GS and xxHash. The recorded session
for tools/perf/bench.py comes along where there is one. Files that are already there and the same are not copied again.
"""
import concurrent.futures
import shutil
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TARGET = ROOT / "recompiled"
NEEDED = ["game/generated",
          "work/bt2-generation/extra-startup.cmake", "work/bt2-generation/overlays.cmake",
          "work/bt2-generation/bt2_extra_startup.h", "work/bt2-generation/bt2_overlays.h",
          "work/bt2-generation/candidates.csv",  # The map of functions: decomp/scripts/names_from_strings.py.
          "work/dependencies/parallel-gs-cc6184af7e0c", "work/dependencies/xxhash-e626a72bc232",
          "config/parallel_gs.lock.json"]
BENCHMARK = ["work/perf/bench60-20261215-115121/pad.txt", "build/probe/Release/saves/Card 2",
             "build/probe/Release/assets/struggle-buttons/xbox"]


def files(source, name):
    path = source / name
    if path.is_file():
        return [path]
    return [p for p in path.rglob("*") if p.is_file() and ".git" not in p.relative_to(path).parts]


def copy(source, path):
    target, state = TARGET / path.relative_to(source), path.stat()
    if target.is_file() and (target.stat().st_size, target.stat().st_mtime_ns) == (state.st_size, state.st_mtime_ns):
        return 0
    target.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(path, target)
    return 1


def main():
    source = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT.parent / "BT2-Recomp").resolve()
    missing = [name for name in NEEDED if not (source / name).exists()]
    if missing:
        sys.exit(f"{source} is not a built BT2-Recomp. Missing: {', '.join(missing)}")
    found = [p for name in NEEDED + [n for n in BENCHMARK if (source / n).exists()] for p in files(source, name)]
    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        copied = sum(pool.map(lambda p: copy(source, p), found))
    print(f"{TARGET}: {len(found)} files, {copied} of them copied now")


if __name__ == "__main__":
    main()
