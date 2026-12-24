#!/usr/bin/env python3
"""Compiles one C file and compares each of its functions with the original, instruction by instruction.

Usage (in the container): python3 scripts/fdiff.py src/<area>/<module>.c [function ...]

A function is found in the original by its name in config/symbols/. Fields the linker fills in (call targets, halves
of addresses, $gp offsets) are left out of the comparison, so a file can be checked before it is linked; wrong
constants and wrong callees therefore only show in the linked build, whose byte comparison is the final word.
"""

import re
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "scripts"))
from toolchain import AS, CC, CC_AS_FLAGS, CC_FLAGS, OBJDUMP, small_data  # noqa: E402

IMAGES = [("disc/SLUS_214.41.rom", 0x100000), ("disc/BIN/DBZP.BIN", 0x3B3100)]
# Relocation type -> bits the linker fills in: 26, HI16, LO16, GPREL16, LITERAL.
RELOCATED = {4: 0x03FFFFFF, 5: 0xFFFF, 6: 0xFFFF, 7: 0xFFFF, 8: 0xFFFF}
SHT_SYMTAB, SHT_REL, STT_FUNC = 2, 9, 2


def run(command):
    done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if done.returncode:
        sys.exit(done.stderr or f"failed: {' '.join(command)}")
    return done.stdout


def compile_c(src):
    """Each source has its own folder, so several runs can go at the same time."""
    out = ROOT / "build" / "fdiff" / "_".join(Path(src).with_suffix("").parts)
    out.mkdir(parents=True, exist_ok=True)
    asm, obj, g = str(out / "code.s"), out / "code.o", small_data(src)
    run([CC, *CC_FLAGS.split(), g, "-S", src, "-o", asm])
    run([AS, *CC_AS_FLAGS.split(), g, "include/gcc_prelude.inc", asm, "-o", str(obj)])
    return obj


def read_object(data):
    """(.text bytes, {function: (offset, size)}, {offset: relocated bits}) of a 32-bit little-endian object."""
    shoff, = struct.unpack_from("<I", data, 0x20)
    count, names_index = struct.unpack_from("<HH", data, 0x30)
    sections = [struct.unpack_from("<10I", data, shoff + i * 40) for i in range(count)]

    def text_of(table, offset):
        start = table[4] + offset
        return data[start:data.index(b"\0", start)].decode()

    text = next(i for i, s in enumerate(sections) if text_of(sections[names_index], s[0]) == ".text")
    functions, masks = {}, {}
    for s in sections:
        if s[1] == SHT_SYMTAB:
            for at in range(s[4], s[4] + s[5], 16):
                name, value, size, info, _, shndx = struct.unpack_from("<IIIBBH", data, at)
                if info & 15 == STT_FUNC and shndx == text:
                    functions[text_of(sections[s[6]], name)] = (value, size)
        elif s[1] == SHT_REL and s[7] == text:
            for at in range(s[4], s[4] + s[5], 8):
                offset, info = struct.unpack_from("<II", data, at)
                masks[offset] = masks.get(offset, 0) | RELOCATED.get(info & 0xFF, 0)
    return data[sections[text][4]:sections[text][4] + sections[text][5]], functions, masks


def known_names():
    names = {}
    for path in (ROOT / "config" / "symbols").glob("*.txt"):
        for m in re.finditer(r"^(\w+) = 0x([0-9A-Fa-f]+);", path.read_text(), re.M):
            names[m.group(1)] = int(m.group(2), 16)
    return names


def original(address, size):
    path, base = next(i for i in reversed(IMAGES) if address >= i[1])
    with open(ROOT / path, "rb") as f:
        f.seek(address - base)
        return f.read(size)


def differing(ours, theirs, masks, start):
    """Indices of the instructions that differ outside relocated bits."""
    pairs = zip(struct.iter_unpack("<I", ours), struct.iter_unpack("<I", theirs))
    return [i for i, ((a,), (b,)) in enumerate(pairs) if (a ^ b) & ~masks.get(start + i * 4, 0) & 0xFFFFFFFF]


def disassemble(code, address, folder):
    raw = folder / "piece.bin"
    raw.write_bytes(code)
    listing = run([OBJDUMP, "-D", "-z", "-b", "binary", "-m", "mips:5900", "-EL", f"--adjust-vma={address:#x}", str(raw)])
    return [" ".join(line.split("\t")[2:]) for line in listing.splitlines() if re.match(r"\s*[0-9a-f]+:\t", line)]


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    obj = compile_c(sys.argv[1])
    text, functions, masks = read_object(obj.read_bytes())
    names, clean = known_names(), True
    for name, (start, size) in sorted(functions.items(), key=lambda item: item[1]):
        if sys.argv[2:] and name not in sys.argv[2:]:
            continue
        if name not in names:
            print(f"{name}: not in config/symbols/")
            clean = False
            continue
        ours, theirs = text[start:start + size], original(names[name], size)
        bad = differing(ours, theirs, masks, start)
        if not bad:
            print(f"{name}: OK ({size:#x} bytes)")
            continue
        clean = False
        print(f"{name}: {len(bad)} of {size // 4} instructions differ (original | ours)")
        left, right = (disassemble(code, names[name], obj.parent) for code in (theirs, ours))
        for i, (a, b) in enumerate(zip(left, right)):
            print(f"  {'!' if i in bad else ' '} {i * 4:4x}  {a:<36} | {b}")
    sys.exit(0 if clean else 1)


if __name__ == "__main__":
    main()
