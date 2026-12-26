#!/usr/bin/env python3
"""Gives an object the ELF flags of the original executable (0x20924001).

Compiled code is assembled with another ABI tag than the split assembly (see CC_AS_FLAGS in toolchain.py), and the
linker refuses to mix the two.
"""

import struct
import sys

with open(sys.argv[1], "r+b") as f:
    f.seek(0x24)
    f.write(struct.pack("<I", 0x20924001))
