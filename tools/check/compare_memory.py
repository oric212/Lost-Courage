#!/usr/bin/env python3
"""Compares the game's memory at the end of two runs (tools/run.py leaves it in build/runs/<name>.json.ee.bin).

Prints the words that differ with the variable they belong to; the main stack is left out."""
import argparse
import bisect
import re
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("runs", nargs=2, metavar="name")
    p.add_argument("--range", default="0-1FF0000", help="hexadecimal, the end not included")
    p.add_argument("--show", type=int, default=40)
    p.add_argument("--decomp", type=Path, default=ROOT.parent / "bt2-decomp")
    a = p.parse_args()
    x, y = ((ROOT / f"build/runs/{n}.json.ee.bin").read_bytes() for n in a.runs)
    names = {}
    for f in (a.decomp / "config/symbols").glob("*.txt"):
        for n, at in re.findall(r"(?m)^(\w+)\s*=\s*0x([0-9A-Fa-f]+);", f.read_text(encoding="utf8")):
            names[int(at, 16)] = n
    starts = sorted(names)
    first, end = (int(v, 16) for v in a.range.split("-"))
    count = 0
    for at in range(first, end, 4):
        if x[at:at + 4] == y[at:at + 4]:
            continue
        count += 1
        if count <= a.show:
            i = bisect.bisect(starts, at) - 1
            name = f"{names[starts[i]]}+{at - starts[i]:x}" if i >= 0 and at < 0x3B4000 else ""
            print(f"{at:07x} {x[at:at + 4][::-1].hex()} {y[at:at + 4][::-1].hex()}  "
                  + " ".join(f"{v:.6g}" for v in struct.unpack("<2f", x[at:at + 4] + y[at:at + 4])), name)
    print(f"{count} words differ")


main()
