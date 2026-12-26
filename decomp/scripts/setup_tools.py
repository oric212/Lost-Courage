#!/usr/bin/env python3
"""Downloads the compiler and the assembler into toolchain/ and builds the Docker image.

Usage: python scripts/setup_tools.py          shows what would be downloaded
       python scripts/setup_tools.py --go     downloads, checks, unpacks, builds the image
"""

import hashlib
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "toolchain"

# folder, address, size in bytes, sha256 (ee-gcc's publisher gives none: this is the file downloaded on 2026-12-24)
DOWNLOADS = [
    ("ee-gcc2.96", "https://github.com/decompme/compilers/releases/download/compilers/ee-gcc2.96.tar.xz",
     2754768, "0590d2ca9da8f5903889d66761220d14b47a8d14ba987ca53db84a1650a1fd0a"),
    ("binutils", "https://github.com/decompals/binutils-mips-ps2-decompals/releases/download/v0.10/"
     "binutils-mips-ps2-decompals-linux-x86-64.tar.gz",
     7547265, "9fe31ea3ee1a37536f9f0e2e12c668e7c3cb99e59f5154bd2f1fc4762473094c"),
]


def main():
    go = "--go" in sys.argv[1:]
    for folder, url, size, sha in DOWNLOADS:
        print(f"{url}\n    {size:,} bytes -> toolchain/{folder}/")
        if not go or (TOOLS / folder).exists():
            continue
        with urllib.request.urlopen(url, timeout=60) as reply:
            data = reply.read()
        digest = hashlib.sha256(data).hexdigest()
        print(f"    sha256 {digest}")
        if len(data) != size or (sha and digest != sha):
            sys.exit("    not the expected file: nothing was unpacked")
        archive = TOOLS / url.rsplit("/", 1)[1]
        archive.parent.mkdir(exist_ok=True)
        archive.write_bytes(data)
        with tarfile.open(archive) as tar:
            tar.extractall(TOOLS / folder, filter="data")
    print("Docker image bt2-decomp: ubuntu:24.04, 32-bit libc, ninja, python3, splat64[mips] 0.50.0")
    if go:
        subprocess.run(["docker", "build", "-t", "bt2-decomp", "-f", str(ROOT / "docker" / "Dockerfile"), str(TOOLS)], check=True)


if __name__ == "__main__":
    main()
