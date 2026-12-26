#!/usr/bin/env python3
"""Runs a command of the build environment in its container, with the project at /bt2.

Usage: python scripts/dev.py python3 configure.py
       python scripts/dev.py ninja
       python scripts/dev.py python3 scripts/fdiff.py src/<area>/<module>.c [function ...]
"""

import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

if len(sys.argv) < 2:
    sys.exit(__doc__)
sys.exit(subprocess.run(["docker", "run", "--rm", "--network", "none", "-v", f"{ROOT}:/bt2", "-w", "/bt2",
                         "bt2-decomp", *sys.argv[1:]]).returncode)
