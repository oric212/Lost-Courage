#!/usr/bin/env python3
"""Compiles one C file and compares each of its functions with the original, instruction by instruction.

Usage (in the container): python3 scripts/fdiff.py src/<area>/<module>.c [function ...]

NON_MATCHING is defined, so the C of near-misses is compared; the linked build uses their original assembly. The C of
a near-miss can change the code of functions behind it, so a function that differs is compared again as it is linked,
without NON_MATCHING; one whose original assembly is linked (INCLUDE_ASM) never counts by that.

A function is found in the original by its name in config/symbols/. Fields the linker fills in (call targets, halves
of addresses, $gp offsets) are filled in here for symbols whose address is known (config/symbols/, func_ and D_
names) and left out of the comparison for the rest (strings, tables, unnamed data). The linked build's byte
comparison stays the final word.
"""

import difflib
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
R_26, R_HI16, R_LO16, R_GPREL16 = 4, 5, 6, 7
GP = 0x38BDF0


def run(command):
    done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    if done.returncode:
        sys.exit(done.stderr or f"failed: {' '.join(command)}")
    return done.stdout


def compile_c(src, *defines):
    """Each source has its own folder, so several runs can go at the same time."""
    out = ROOT / "build" / "fdiff" / "_".join(Path(src).with_suffix("").parts) / ("" if defines else "linked")
    out.mkdir(parents=True, exist_ok=True)
    asm, obj, g = str(out / "code.s"), out / "code.o", small_data(src)
    run(["sh", CC, src, asm, *CC_FLAGS.split(), g, *defines])
    run([AS, *CC_AS_FLAGS.split(), g, asm, "-o", str(obj)])
    return obj


def address_of(name, names):
    m = re.fullmatch(r"(?:func|D)_([0-9A-F]{8})", name)
    return int(m.group(1), 16) if m else names.get(name)


def fill_in(code, offset, kind, address):
    """Puts a known address into an instruction; False if this kind cannot be filled in on its own."""
    word, = struct.unpack_from("<I", code, offset)
    addend = (word & 0xFFFF) - ((word & 0x8000) << 1)
    if kind == R_26:
        word = word & 0xFC000000 | ((word & 0x03FFFFFF) + (address >> 2)) & 0x03FFFFFF
    elif kind == R_LO16:
        word = word & 0xFFFF0000 | (address + addend) & 0xFFFF
    elif kind == R_GPREL16:
        word = word & 0xFFFF0000 | (address + addend - GP) & 0xFFFF
    else:
        return False
    struct.pack_into("<I", code, offset, word)
    return True


def read_object(data, names):
    """(.text bytes, {function: (offset, size)}, {offset: unknown bits}) of a 32-bit little-endian object."""
    shoff, = struct.unpack_from("<I", data, 0x20)
    count, names_index = struct.unpack_from("<HH", data, 0x30)
    sections = [struct.unpack_from("<10I", data, shoff + i * 40) for i in range(count)]

    def text_of(table, offset):
        start = table[4] + offset
        return data[start:data.index(b"\0", start)].decode()

    text = next(i for i, s in enumerate(sections) if text_of(sections[names_index], s[0]) == ".text")
    code = bytearray(data[sections[text][4]:sections[text][4] + sections[text][5]])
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
                symbols = sections[s[6]]
                symbol = text_of(sections[symbols[6]], struct.unpack_from("<I", data, symbols[4] + (info >> 8) * 16)[0])
                address = address_of(symbol, names)
                if address is None or not fill_in(code, offset, info & 0xFF, address):
                    masks[offset] = masks.get(offset, 0) | RELOCATED.get(info & 0xFF, 0)
    return bytes(code), functions, masks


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


def matching_as_linked(src, names):
    """The functions compiled from C in the linked build that are equal to the original there."""
    source = (ROOT / src).read_text(encoding="utf-8")
    if "NON_MATCHING" not in source:
        return set()
    try:
        obj = compile_c(src)
    except SystemExit:  # the original assembly of a file that is not linked yet does not exist
        return set()
    text, functions, masks = read_object(obj.read_bytes(), names)
    return {name for name, (start, size) in functions.items()
            if name in names and not re.search(rf'INCLUDE_ASM\("[^"]*", {name}\)', source)
            and not differing(text[start:start + size], original(names[name], size), masks, start)}


def disassemble(code, address, folder):
    raw = folder / "piece.bin"
    raw.write_bytes(code)
    listing = run([OBJDUMP, "-D", "-z", "-b", "binary", "-m", "mips:5900", "-EL", f"--adjust-vma={address:#x}", str(raw)])
    return [" ".join(line.split("\t")[2:]) for line in listing.splitlines() if re.match(r"\s*[0-9a-f]+:\t", line)]


def show(left, right, relocated):
    """Prints the differing stretches with the listings aligned, so one extra instruction does not mark all after it."""
    def key(line):
        return re.sub(r"(?<![a-z0-9])-?(0x)?[0-9a-f]+(?![a-z0-9])", "#", line)

    def constant(line, i):
        return None if i in relocated or line.startswith(("b", "j")) else line

    rows = []
    for tag, a0, a1, b0, b1 in difflib.SequenceMatcher(None, [*map(key, left)], [*map(key, right)], False).get_opcodes():
        for k in range(max(a1 - a0, b1 - b0)):
            i, j = a0 + k if a0 + k < a1 else None, b0 + k if b0 + k < b1 else None
            same = tag == "equal" and (constant(right[j], j) is None or left[i] == right[j])
            rows.append((same, i, "" if i is None else left[i], "" if j is None else right[j]))
    near = {n for m, row in enumerate(rows) if not row[0] for n in range(m - 2, m + 3)}
    last = None
    for n, (same, i, a, b) in enumerate(rows):
        if n not in near:
            continue
        if last is not None and n != last + 1:
            print("    ...")
        last = n
        print(f"  {' ' if same else '!'} {'' if i is None else format(i * 4, 'x'):>4}  {a:<36} | {b}")


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    obj = compile_c(sys.argv[1], "-DNON_MATCHING")
    names, clean, linked = known_names(), True, None
    text, functions, masks = read_object(obj.read_bytes(), names)
    for name, (start, size) in sorted(functions.items(), key=lambda item: item[1]):
        if sys.argv[2:] and name not in sys.argv[2:]:
            continue
        if name not in names:
            print(f"{name}: not in config/symbols/")
            clean = False
            continue
        ours, theirs = text[start:start + size], original(names[name], size)
        bad = differing(ours, theirs, masks, start)
        if bad and linked is None:
            linked = matching_as_linked(sys.argv[1], names)
        if not bad or name in linked:
            print(f"{name}: OK ({size:#x} bytes)")
            continue
        clean = False
        print(f"{name}: {len(bad)} of {size // 4} instructions differ (original | ours)")
        left, right = (disassemble(code, names[name], obj.parent) for code in (theirs, ours))
        show(left, right, {(at - start) // 4 for at in masks})
    sys.exit(0 if clean else 1)


if __name__ == "__main__":
    main()
