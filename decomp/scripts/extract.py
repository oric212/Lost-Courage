#!/usr/bin/env python3
"""Puts the user's own game executables into disc/ and checks them.

Usage: python scripts/extract.py [folder holding SLUS_214.41 and BIN/DBZP.BIN]

Without a folder it looks in port/rom/ and then in ../BT2-Recomp/rom/. Nothing under disc/ is ever committed.
Writes disc/SLUS_214.41.rom: the loaded bytes from 0x100000 on, so that file offset = address - 0x100000.
"""

import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DISC = ROOT / "disc"
BASE = 0x100000
PAD_TO = 0x387E80  # end of .sdata (0x387E1C) rounded up to the 128-byte alignment of .sbss

# The ELF hash is the one BT2-Recomp pins in port/config/retail_revision.json.
FILES = {
    "SLUS_214.41": "f7e5ba8e74657b8533c3a0fedff45de0d052be3a23fe4c475059ef888a81f03e",
    "BIN/DBZP.BIN": None,
}


def load_image(elf):
    """The PT_LOAD segments of a 32-bit little-endian ELF as one flat image starting at BASE."""
    phoff, = struct.unpack_from("<I", elf, 0x1C)
    phentsize, phnum = struct.unpack_from("<HH", elf, 0x2A)
    image = bytearray(PAD_TO - BASE)
    for i in range(phnum):
        kind, offset, vaddr, _, filesz = struct.unpack_from("<5I", elf, phoff + i * phentsize)
        if kind == 1 and filesz:
            image[vaddr - BASE:vaddr - BASE + filesz] = elf[offset:offset + filesz]
    if len(image) != PAD_TO - BASE:
        sys.exit("a segment reaches past the expected end of .sdata")
    return bytes(image)


def main():
    places = [Path(sys.argv[1])] if len(sys.argv) > 1 else [ROOT / "port" / "rom", ROOT.parent / "BT2-Recomp" / "rom"]
    source = next((p for p in places if (p / "SLUS_214.41").is_file()), None)
    if source is None:
        sys.exit("SLUS_214.41 not found in: " + ", ".join(map(str, places)))
    for name, want in FILES.items():
        data = (source / name).read_bytes()
        digest = hashlib.sha256(data).hexdigest()
        if want and digest != want:
            sys.exit(f"{name}: not the USA release this project targets (sha256 {digest})")
        out = DISC / name
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_bytes(data)
        print(f"{name}: {len(data)} bytes, sha256 {digest}{' (checked)' if want else ''}")
    rom = load_image((DISC / "SLUS_214.41").read_bytes())
    (DISC / "SLUS_214.41.rom").write_bytes(rom)
    print(f"SLUS_214.41.rom: {len(rom):#x} bytes, sha1 {hashlib.sha1(rom).hexdigest()}")


if __name__ == "__main__":
    main()
