#!/usr/bin/env python3
"""Compares the order in which each function calls others: the PS2's code against the C as compiled (build/game).

C leaves some orders open, so the two compilers may differ; game/arguments.py settles it for arguments. Prints the
functions where two calls on a stretch without jumps have changed places."""
import argparse
import json
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def pairs(calls):
    """Which function is called before which other one in the same stretch without a jump."""
    out, stretch = set(), []
    for call in [*calls, "|"]:
        if call == "|":
            out |= {(x, y) for i, x in enumerate(stretch) for y in stretch[i + 1:] if x != y}
            stretch = []
        else:
            stretch.append(call)
    return out


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--decomp", type=Path, default=ROOT.parent / "bt2-decomp")
    a = p.parse_args()
    main_, overlay = (a.decomp / "disc" / n for n in ("SLUS_214.41.rom", "BIN/DBZP.BIN"))
    images = [(0x100000, main_.read_bytes()), (0x3B3100, overlay.read_bytes())]
    calls = json.loads((ROOT / "build/game/calls.json").read_text())
    names, functions = {}, []
    for line in (ROOT / "build/game/game.txt").read_text().splitlines():
        w = line.split()
        if w[0] in ("function", "calls"):
            names[int(w[1], 16)] = w[4]
        if w[0] == "function":
            functions.append((int(w[1], 16), w[4], w[7]))
    starts = sorted(names)
    after = dict(zip(starts, starts[1:]))
    found = 0
    for address, name, file in functions:
        base, image = next(((b, i) for b, i in images if b <= address < b + len(i)), (0, b""))
        ps2, labels, end = [], set(), min(after.get(address, address), address + 0x8000)
        words = [struct.unpack_from("<I", image, at - base)[0] for at in range(address, end, 4)]
        for n, word in enumerate(words):
            op = word >> 26
            if op in (4, 5, 6, 7, 20, 21, 22, 23, 1) or (op == 17 and word >> 21 & 31 == 8):
                labels |= {n + 1 + (word & 0xFFFF) - (0x10000 if word & 0x8000 else 0), n + 2}
            elif op == 2:
                labels |= {((word & 0x3FFFFFF) * 4 - address) // 4, n + 2}
        for n, word in enumerate(words):
            if n in labels:
                ps2.append("|")
            target = (word & 0x3FFFFFF) << 2
            if word >> 26 == 3 or (word >> 26 == 2 and not address <= target < end):
                ps2.append(names.get(target, f"func_{target:08X}"))
            elif word >> 26 == 0 and word & 0x3F == 9:
                ps2.append("*")
        theirs, ours = pairs(ps2), pairs(calls.get(name, []))
        swapped = sorted((x, y) for x, y in theirs if (y, x) not in theirs and (y, x) in ours and (x, y) not in ours)
        if swapped:
            found += 1
            print(f"{file} {name}: " + ", ".join(f"{x} before {y}" for x, y in swapped[:6]))
    print(f"{found} of {len(functions)} functions call in another order")


main()
