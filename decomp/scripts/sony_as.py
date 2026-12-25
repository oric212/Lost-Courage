#!/usr/bin/env python3
"""Rewrites the compiler's assembly so that the modern assembler encodes it as Sony's did.

Usage: python3 scripts/sony_as.py <file.s> [-G0]   (changes the file; run on ee-gcc's output)

Each rule names the function that proves it. Add one only for a proven case. Instructions written as data are left
alone by the assembler: it puts no nop around them and never moves them into a delay slot, as Sony's did.
"""

import itertools
import re
import struct
import sys

NO_SMALL_DATA = "-G0" in sys.argv[2:]
R, F = r"\$(\d+|sp|fp)", r"\$f(\d+)"
NUMBERS = {"sp": 29, "fp": 30}
COMPARE = {"eq": 0x32, "lt": 0x34, "le": 0x36}


def gpr(name):
    return NUMBERS.get(name) or int(name)


def move_c1(opcode, rt, fs):
    return f".word {opcode | rt << 16 | fs << 11:#x}"


def load_constant(m):
    """li.s: a constant whose low half is zero is built in $1; others come from .lit4, as with both assemblers."""
    bits, = struct.unpack("<I", struct.pack("<f", float(m.group(2))))
    if not bits or bits & 0xFFFF and not NO_SMALL_DATA:
        return m.group(0).strip()
    if bits & 0xFFFF:
        # Without small data there is no .lit4: both halves are built in $1, no nop behind (SceneIntro_Step).
        return (f".set noat\n\tlui\t$1,{bits >> 16:#x}\n\tori\t$1,$1,{bits & 0xFFFF:#x}\n"
                f"\t{move_c1(0x44800000, 1, int(m.group(1)))}\n\t.set at")
    return f".set noat\n\tlui\t$1,{bits >> 16:#x}\n\t{move_c1(0x44800000, 1, int(m.group(1)))}\n\t.set at"


def load_double(m):
    """li.d into a whole register: the constant stands in .rodata, on 8 bytes, and is read through $1."""
    bits, = struct.unpack("<Q", struct.pack("<d", float(m.group(2))))
    if not bits & 0xFFFF or not bits >> 16 & 0xFFFF:
        return f"dli\t${m.group(1)},{bits:#x}"  # short enough to be built (genrand_real1)
    label = f"$LD{next(DOUBLES)}"
    return (f".rdata\n\t.align 3\n{label}:\n\t.dword {bits:#x}\n\t.text\n\t.set noat\n\tlui\t$1,%hi({label})\n"
            f"\tld\t${m.group(1)},%lo({label})($1)\n\t.set at")


DOUBLES = itertools.count()
RULES = [
    # 64-bit constants (NodeSwarm_Init, StageFx_AddCloud).
    (rf"li\.d\s+{R},(\S+)", load_double),
    # `move` was daddu, everywhere.
    (rf"move\s+{R},{R}", lambda m: f"daddu\t${m.group(1)},${m.group(2)},$0"),
    # The modern assembler refuses cvt.w.s for this processor (Adx_BgmVolume).
    (rf"cvt\.w\.s\s+{F},{F}", lambda m: f".word {0x46000024 | int(m.group(2)) << 11 | int(m.group(1)) << 6:#x}"),
    # No nop between these and a neighbour that uses the register (Adx_VoiceVolume, Adx_BgmVolume).
    (rf"mtc1\s+{R},{F}", lambda m: move_c1(0x44800000, gpr(m.group(1)), int(m.group(2)))),
    (rf"mfc1\s+{R},{F}", lambda m: move_c1(0x44000000, gpr(m.group(1)), int(m.group(2)))),
    # No nop between a comparison and its branch (Battle_DecideWinner).
    (rf"c\.(eq|lt|le)\.s\s+{F},{F}",
     lambda m: f".word {0x46000000 | COMPARE[m.group(1)] | int(m.group(3)) << 16 | int(m.group(2)) << 11:#x}"),
    # This processor takes the source of sqrt.s from the second field (StgCol_UpdateFighter).
    (rf"sqrt\.s\s+{F},{F}", lambda m: f".word {0x46000004 | int(m.group(2)) << 16 | int(m.group(1)) << 6:#x}"),
    # The code of `break` went into the second of its two fields (Battle_LoadFaces: the check for a division by zero).
    (r"break\s+(\d+)", lambda m: f"break\t0,{m.group(1)}"),
    (rf"li\.s\s+{F},(\S+)", load_constant),
]
RULES = [(re.compile(rf"^\s*{pattern}\s*(#.*)?$"), result) for pattern, result in RULES]


# A constant loaded right behind a filled delay slot stays in front of the next call, whose own slot gets a nop
# (Menu_DrawName; the same at 0x1602C0) or jump (FigureFly_Update). Loaded behind anything else it goes into the slot (0x12FDDC).
LOAD_CALL = re.compile(r"(\.set\treorder\n\s*li\.s\s[^\n]*\n)(\s*(?:jal|b|j)\s[^\n]*\n)")


# The same with a label in between, if the filled slot was that of a call (Limb_StepLink); behind a branch the constant
# goes into the slot (FigureDash_Next).
LABEL_CALL = re.compile(r"(\n\s*jal\s[^\n]*\n[^\n]*\n\s*\.set\tmacro\n\s*\.set\treorder\n\n\$L\d+:\n\s*li\.s\s[^\n]*\n)"
                        r"(\s*jal\s[^\n]*\n)")


# After an aligned label, a constant loaded in front of a jump stays out of the delay slot (StageFx_AddHit).
LOAD_JUMP = re.compile(r"(\.p2align 3,,7\n\$L\d+:\n\s*li\.s\s[^\n]*\n)(\s*(?:j|b)\s[^\n]*\n)")


# The same for a `move` in front of the return (ModelNode_Alloc). RULES has made it a daddu.
MOVE_RETURN = re.compile(r"(\.p2align 3,,7\n\$L\d+:\n\s*daddu\s[^\n]*\n)(\s*j\s+\$31[^\n]*\n)")


# The same in front of a branch (func_00227E60). Only the constant is held fast: the assembler fills the slot.
LOAD_BRANCH = re.compile(r"(\.set\treorder\n)(\s*li\.s\s[^\n]*\n)(?=\s*(?:bne|beq)\s)")


def keep_load_branch(m):
    if ".set noat" in m.group(2):
        return m.group(0)
    return f"{m.group(1)}\t.set\tnoreorder\n{m.group(2)}\t.set\treorder\n"


def keep_load(m):
    if ".set noat" in m.group(1):
        return m.group(0)
    return f"{m.group(1)}\t.set\tnoreorder\n{m.group(2)}\tnop\n\t.set\treorder\n"


def rewrite(line):
    for pattern, result in RULES:
        m = pattern.match(line)
        if m:
            return "\t" + result(m)
    return line


def main():
    with open(sys.argv[1], encoding="latin-1", newline="\n") as f:
        lines = f.read().split("\n")
    with open(sys.argv[1], "w", encoding="latin-1", newline="\n") as f:
        text = LOAD_BRANCH.sub(keep_load_branch, "\n".join(map(rewrite, lines)))
        text = MOVE_RETURN.sub(keep_load, text)
        f.write(LOAD_JUMP.sub(keep_load, LOAD_CALL.sub(keep_load, LABEL_CALL.sub(keep_load, text))))


if __name__ == "__main__":
    main()
