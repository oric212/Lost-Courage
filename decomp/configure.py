#!/usr/bin/env python3
"""Splits the executables with splat and writes build.ninja. Runs in the container:

    python scripts/extract.py                        (once, outside: puts the game's files into disc/)
    python scripts/dev.py python3 configure.py
    python scripts/dev.py ninja

Each target is split, rebuilt and compared with the original on its own; the build succeeds only if both are
byte-identical.
"""

import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "scripts"))
from toolchain import AS, CC, CC_AS_FLAGS, CC_FLAGS, LD, OBJCOPY, small_data  # noqa: E402

AS_FLAGS = "-EL -march=r5900 -mabi=eabi -G0 -no-pad-sections -Iinclude"
TARGETS = [
    {"name": "SLUS_214.41", "yaml": "config/SLUS_214.41.yaml", "asm": "asm", "original": "disc/SLUS_214.41.rom",
     "image": (0x100000, 0x3B3038), "auto": ""},
    {"name": "DBZP", "yaml": "config/DBZP.yaml", "asm": "asm/dbzp", "original": "disc/BIN/DBZP.BIN",
     # The original file ends inside a word; the linker fills that word up with one byte, which is cut off again.
     "image": (0x3B3100, 0x43058F), "auto": "dbzp_", "size": 513167},
]


def split_all():
    """Splits both images at once, into an empty asm/: files of an earlier division would be linked as well."""
    shutil.rmtree(ROOT / "asm", ignore_errors=True)
    for target in TARGETS:  # a result of the earlier division says nothing about this one
        for suffix in ("ok", "rom"):
            (ROOT / "build" / f"{target['name']}.{suffix}").unlink(missing_ok=True)
    runs = [subprocess.Popen([sys.executable, "-m", "splat", "split", t["yaml"]], cwd=ROOT, stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True) for t in TARGETS]
    outputs = [run.communicate()[0] for run in runs]
    for run, output in zip(runs, outputs):
        if run.returncode:
            sys.exit(output)


def linked_c_files(target):
    text = (ROOT / target["yaml"]).read_text()
    return [f"src/{name}.c" for name in re.findall(r"\[0x[0-9A-Fa-f]+, c, \"?([\w/]+)\"?\]", text)]


def asm_files(target):
    """The target's own whole-range files; per-function files (nonmatchings) are pulled in by C files."""
    other = [t["asm"] + "/" for t in TARGETS if t is not target and t["asm"].startswith(target["asm"] + "/")]
    found = [p.relative_to(ROOT).as_posix() for p in sorted((ROOT / target["asm"]).rglob("*.s"))]
    return [p for p in found if "nonmatchings/" not in p and not any(p.startswith(o) for o in other)]


def write_outside_symbols(target):
    """Defines every named symbol that lies outside the image: the two images call each other."""
    low, high = target["image"]
    lines = []
    for path in sorted((ROOT / "config" / "symbols").glob("*.txt")):
        for m in re.finditer(r"^(\w+) = 0x([0-9A-Fa-f]+);", path.read_text(), re.M):
            if not low <= int(m.group(2), 16) < high:
                lines.append(f"{m.group(1)} = 0x{m.group(2)};")
    # C files may also use functions and data of the other image that have no name yet.
    unnamed = {w for src in linked_c_files(target) for w in re.findall(r"\b(?:func|D)_[0-9A-F]{8}\b", (ROOT / src).read_text())}
    lines += [f"{w} = 0x{w[-8:]};" for w in sorted(unnamed) if not low <= int(w[-8:], 16) < high]
    path = f"build/{target['name']}_outside.ld"
    (ROOT / path).write_text("\n".join(lines) + "\n")
    return path


def main():
    (ROOT / "build").mkdir(exist_ok=True)
    tools = "scripts/cc.sh scripts/sony_as.py"
    headers = tools + " " + " ".join(p.relative_to(ROOT).as_posix() for p in sorted((ROOT / "include").rglob("*.*")))
    out = [
        f"rule as\n  command = {AS} {AS_FLAGS} $in -o $out\n  description = AS $in",
        # The compiler only writes assembly; the modern assembler turns it into an object.
        f"rule cc\n  command = sh {CC} $in $out.s {CC_FLAGS} $g && {AS} {CC_AS_FLAGS} $g "
        f"$out.s -o $out && python3 scripts/set_abi.py $out\n  description = CC $in",
        f"rule ld\n  command = {LD} -EL $scripts -Map $out.map -o $out\n  description = LD $out",
        f"rule rom\n  command = {OBJCOPY} -O binary --gap-fill=0x00 $in $out\n  description = ROM $out",
        f"rule rom_cut\n  command = {OBJCOPY} -O binary --gap-fill=0x00 $in $out && truncate -s $size $out\n"
        "  description = ROM $out",
        "rule check\n  command = cmp $in && touch $out\n  description = CHECK $in",
    ]
    split_all()
    for target in TARGETS:
        name, objects = target["name"], []
        for src in asm_files(target):
            objects.append(f"build/{src[:-2]}.o")
            out.append(f"build {objects[-1]}: as {src}")
        for src in linked_c_files(target):
            objects.append(f"build/{src[:-2]}.o")
            out.append(f"build {objects[-1]}: cc {src} | {headers}\n  g = {small_data(src)}")
        scripts = [f"build/{name}.ld", f"build/{target['auto']}undefined_funcs_auto.txt",
                   f"build/{target['auto']}undefined_syms_auto.txt", write_outside_symbols(target)]
        out += [
            f"build build/{name}.elf: ld | {' '.join(objects + scripts)}\n"
            f"  scripts = {' '.join('-T ' + s for s in scripts)}",
            f"build build/{name}.rom: rom_cut build/{name}.elf\n  size = {target['size']}" if "size" in target else
            f"build build/{name}.rom: rom build/{name}.elf",
            f"build build/{name}.ok: check build/{name}.rom {target['original']}",
            f"default build/{name}.ok",
        ]
    (ROOT / "build.ninja").write_text("\n\n".join(out) + "\n")


if __name__ == "__main__":
    main()
