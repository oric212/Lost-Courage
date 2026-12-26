#!/usr/bin/env python3
"""Compares every function of all C files with the original, several files at a time (fdiff.py for each).

Usage (in the container): python3 scripts/check.py        prints only what does not match, and a count
"""

import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def check(source):
    done = subprocess.run([sys.executable, "scripts/fdiff.py", source], cwd=ROOT, capture_output=True, text=True)
    lines = done.stdout.splitlines()
    return sum(": OK (" in line for line in lines), [f"{source}: {line}" for line in lines + done.stderr.splitlines()
                                                    if line[:1].strip() and ": OK (" not in line]


def main():
    sources = [p.relative_to(ROOT).as_posix() for p in sorted((ROOT / "src").rglob("*.c"))]
    with ThreadPoolExecutor(min(16, os.cpu_count() or 8)) as pool:
        results = list(pool.map(check, sources))
    for _, problems in results:
        print("\n".join(problems), end="\n" if problems else "")
    print(f"{sum(count for count, _ in results)} functions OK in {len(sources)} files")


if __name__ == "__main__":
    main()
