"""Paths and flags of the game's compiler, shared by configure.py and fdiff.py.

Expected from Tenkaichi3Decomp's notes on BT3, which has the same engine and the same CRI library version; for BT2
they are confirmed only when the first functions match (docs/open_questions.md).
"""

CC = "toolchain/ee-gcc2.96/bin/ee-gcc"
CC_FLAGS = "-O2 -fno-strict-aliasing -Iinclude"
BINUTILS = "toolchain/binutils/mips-ps2-decompals-"
AS, LD, OBJCOPY, OBJDUMP = (BINUTILS + tool for tool in ("as", "ld", "objcopy", "objdump"))

# o64: arithmetic on 32-bit pointers assembles to addiu / addu, as with Sony's assembler.
CC_AS_FLAGS = "-EL -march=r5900 -mabi=o64 -no-pad-sections -mno-pdr -Iinclude"

# Folders whose code does not use $gp: the CRI library and the menu overlay (measured: DBZP.BIN has no $gp access).
NO_SMALL_DATA = ("src/cri/", "src/menu/")


def small_data(src):
    return "-G0" if str(src).replace("\\", "/").startswith(NO_SMALL_DATA) else "-G8"
