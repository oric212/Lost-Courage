#!/usr/bin/env python3
"""Lists where the rebuilt images differ from the originals, word by word and with the nearest named symbol.

Usage: python scripts/romdiff.py [number of words to show, 40 by default]
"""

import bisect
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
IMAGES = [("build/SLUS_214.41.rom", "disc/SLUS_214.41.rom", 0x100000), ("build/DBZP.rom", "disc/BIN/DBZP.BIN", 0x3B3100)]


def main():
    limit = int(sys.argv[1]) if sys.argv[1:] else 40
    names = sorted((int(m.group(2), 16), m.group(1)) for path in (ROOT / "config" / "symbols").glob("*.txt")
                   for m in re.finditer(r"^(\w+) = 0x([0-9A-Fa-f]+);", path.read_text(encoding="utf-8"), re.M))
    clean = True
    for built, original, base in IMAGES:
        if not (ROOT / built).exists():
            sys.exit(f"{built} was not built")
        ours, theirs = (ROOT / built).read_bytes(), (ROOT / original).read_bytes()
        bad = [i for i in range(0, max(len(ours), len(theirs)), 4) if ours[i:i + 4] != theirs[i:i + 4]]
        clean &= not bad
        print(f"{built}: " + (f"{len(bad)} words differ, sizes {len(theirs):#x} | {len(ours):#x}" if bad else "identical"))
        for i in bad[:limit]:
            near = names[max(bisect.bisect(names, (base + i, "~")) - 1, 0)]
            word = [int.from_bytes(data[i:i + 4], "little") for data in (theirs, ours)]
            print(f"  {base + i:#x}  {word[0]:08x} | {word[1]:08x}  {near[1]}+{base + i - near[0]:#x}")
    sys.exit(0 if clean else 1)


if __name__ == "__main__":
    main()
