#!/usr/bin/env python3
"""Names library functions after the names they print in their own error messages.

Usage: python scripts/names_from_strings.py [function map .csv] > config/symbols/lib_strings.txt

The map is a CSV with a Start column (BT2-Recomp's work/bt2-generation/candidates.csv by default).
A name is taken only when the evidence is one to one: the function refers to the start of the string, all
such strings in the function agree on one name, and no other function claims it. Rejected cases are listed
on stderr.
"""

import bisect
import collections
import csv
import re
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = 0x100000
TEXT_END = 0x33B67C
LIB_START = 0x2B2388  # behind the last function that uses $gp: only library code from here on
DATA = [(0x33F400, 0x36C144), (0x36C180, 0x383D98), (0x387680, 0x387E1C)]  # .data, .rodata, .sdata

# Where a message carries the name of the function that prints it.
PATTERNS = [
    re.compile(r"^(cvFs\w+) #\d+:"),
    re.compile(r"\(((?:adxf|ADXF|htCi|dvCi|mfCi|LSC)_?\w+)\)\s*$"),
    re.compile(r"^E\w+:? (?:Internal Error: )?((?:adxt|ADXT|adxf|adxsjd|adxstmf|mwPly|mwSfd|mwlSfd|MWSFD|MWSFCRE|MWSFSVR|mwsfcre)_?\w+)(?:\(\))?\s?[:;]"),
    re.compile(r"^E\w+: ((?:mwPly|adxt_|ADXT_|sfxcnv_|MWSFCRE_|MWSFSVR_|mw_sfd_)\w+)(?:\(\))?\s?[:;]"),
    re.compile(r"^(sce(?:Dbc|Gs|Mc|Cd|Sd|Mpeg)\w+)(?:\(\))?:? "),
    re.compile(r"^(_sceMpeg\w+|_picture\w+)(?:\(\d*\))?:? "),
    re.compile(r"Failed, \w+\(%d\) in (\w+)\.?$"),
]

# Sony's file calls each create a semaphore of their own name: SceStdioOpenSema belongs to sceOpen.
STDIO = re.compile(r"^SceStdio(Open|Close|Lseek|Read|Write|Ioctl|Ioctl2|Mkdir|Format|AddDrv|Dclose|Dread|Getstat|Chstat"
                   r"|Rename|Sync|Mount|Lseek64|Devctl|Symlink|Readlink)Sema$")


def function_starts(path):
    with open(path, newline="") as f:
        return sorted({int(r["Start"], 16) for r in csv.DictReader(f) if int(r["Start"], 16) < TEXT_END})


def string_at(image, addr):
    """The ASCII string that STARTS at addr (the byte in front of it is a terminator), or None."""
    if not any(lo <= addr < hi for lo, hi in DATA):
        return None
    off = addr - BASE
    if image[off - 1] != 0:
        return None
    text = image[off:image.index(b"\0", off)]
    return text.decode("ascii") if len(text) > 4 and all(c in (9, 10) or 32 <= c < 127 for c in text) else None


def string_refs(image, starts):
    """function -> strings whose address it builds with lui / addiu."""
    refs = collections.defaultdict(list)
    high, current = {}, None
    for addr in range(starts[0], TEXT_END, 4):
        func = starts[bisect.bisect_right(starts, addr) - 1]
        if func != current:
            high, current = {}, func
        word, = struct.unpack_from("<I", image, addr - BASE)
        op, rs, rt, imm = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
        if op == 0x09 and rs in high:
            text = string_at(image, high[rs] + (imm - 0x10000 if imm & 0x8000 else imm))
            if text:
                refs[func].append(text)
        # A register that is written again no longer holds the upper half of an address.
        if op == 0x0F:
            high[rt] = imm << 16
        elif op == 0x00:
            high.pop(word >> 11 & 31, None)
        elif 0x08 <= op <= 0x0E or op in (0x18, 0x19, 0x1A, 0x1B, 0x1E) or 0x20 <= op <= 0x27 or op == 0x37:
            high.pop(rt, None)
    return refs


def main():
    sys.stdout.reconfigure(newline="\n")
    path = Path(sys.argv[1]) if len(sys.argv) > 1 else \
        ROOT.parent.parent / "BT2-Recomp" / "work" / "bt2-generation" / "candidates.csv"
    image = (ROOT / "disc" / "SLUS_214.41.rom").read_bytes()
    claims, evidence = collections.defaultdict(set), {}
    for func, texts in string_refs(image, function_starts(path)).items():
        if func < LIB_START:
            continue
        for text in texts:
            name = next((m.group(1) for p in PATTERNS if (m := p.search(text))), None)
            if m := STDIO.match(text):
                name = "sce" + m.group(1)
            if name:
                claims[func].add(name)
                evidence.setdefault((func, name), text.strip())
    owners = collections.Counter(n for names in claims.values() for n in names)
    print("// Library functions named after the name in their own error message (scripts/names_from_strings.py).")
    kept = 0
    for func, names in sorted(claims.items()):
        if len(names) == 1 and owners[next(iter(names))] == 1:
            name = next(iter(names))
            print(f'// "{evidence[func, name]}"\n{name} = 0x{func:08X}; // type:func')
            kept += 1
        else:
            print(f"rejected 0x{func:08X}: {sorted(names)}", file=sys.stderr)
    print(f"{kept} names", file=sys.stderr)


if __name__ == "__main__":
    main()
