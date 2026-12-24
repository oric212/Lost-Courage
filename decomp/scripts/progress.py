#!/usr/bin/env python3
"""Reports how much of BT2's own code is decompiled: the bytes of linked C files, less what they still take from
assembly with INCLUDE_ASM. Library code is not counted. Says so when the last build did not match."""

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# The game's own code in each image (docs/text_map.md).
GAME = {"SLUS_214.41": (0x100258, 0x2B2388), "DBZP": (0x3B3100, 0x421300)}


def assembly_bytes(source):
    """Size of the functions a C file includes from asm/nonmatchings/."""
    total = 0
    for folder, name in re.findall(r"^INCLUDE_ASM\(\"([^\"]+)\", *(\w+)\);", source.read_text(), re.M):
        listing = (ROOT / folder / f"{name}.s").read_text()
        total += int(re.search(r"^nonmatching \S+, 0x([0-9A-Fa-f]+)", listing, re.M).group(1), 16)
    return total


def main():
    for name, (low, high) in GAME.items():
        link_map, done = ROOT / "build" / f"{name}.elf.map", 0
        if link_map.exists():
            line = r"^ \.text\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+build/(src/\S+)\.o$"
            for address, size, stem in re.findall(line, link_map.read_text(), re.M):
                if low <= int(address, 16) < high:
                    done += int(size, 16) - assembly_bytes(ROOT / f"{stem}.c")
        state = "byte-identical" if (ROOT / "build" / f"{name}.ok").exists() else "NOT BUILT OR NOT MATCHING"
        print(f"{name}: {done:#x} of {high - low:#x} bytes in C ({100 * done / (high - low):.2f}%), build: {state}")


if __name__ == "__main__":
    main()
