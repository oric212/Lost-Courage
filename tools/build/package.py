"""Packages the built program as a release, like BT2-Recomp's (the player's guides: docs/guides/release/).

    python tools/build/package.py                          dist/Lost-Courage-v<version>.zip, from build/Release
    python tools/build/package.py --linux <Release folder> dist/Lost-Courage-v<version>-linux-x64.tar.gz, from a Linux build
                                                           with SDL's library and license beside it (lib/, SDL3-LICENSE.txt)

The version is CMakeLists.txt's. The folder holds the program, the compiled C of the game (game/), the libraries they need,
empty folders for the player's own files, the guides and the licenses. Nothing of the disc goes in: no image, executable,
texture, sound, save or setting. Anything that is not on the list below is refused.
"""
import argparse
import json
import re
import shutil
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RECOMPILED = ROOT / "recompiled"
GUIDES = ROOT / "docs/guides/release"
CRT = ("msvcp140.dll", "msvcp140_atomic_wait.dll", "vcruntime140.dll", "vcruntime140_1.dll")
GAME = ("game.bin", "data.bin", "game.txt")  # What runtime/native/game_block.cpp loads.
GLIBC = (2, 35)  # Ubuntu 22.04's, the build container's.
DATA_NOTE = ("Put your own disc image of the game here (Dragon Ball Z: Budokai Tenkaichi 2, USA, SLUS-21441), as an .iso file.\n"
             "The game finds it here, under any name.\n")
TEXTURE_NOTE = ("HD textures (optional): put a PCSX2 texture pack for the game here, in a folder of its own:\n"
                "  data/textures/<pack name>/replacements/...\nThen switch on \"HD textures\" in the game's menu, under Graphics.\n")


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, capture_output=True, text=True, check=True).stdout.strip()


def guide(name, system, version):
    """A guide's text: lines that begin with [windows] or [linux] are for that system only."""
    lines = []
    for line in (GUIDES / name).read_text(encoding="utf-8").splitlines():
        mark = re.match(r"\[(windows|linux)\] ?", line)
        if not mark or mark[1] == system:
            lines.append(line[mark.end():] if mark else line)
    return "\n".join(lines).replace("<version>", version) + "\n"


def notices(linux):
    work = RECOMPILED / "work/dependencies"
    lock = json.loads((RECOMPILED / "config/parallel_gs.lock.json").read_text(encoding="utf-8"))["parallel-gs"]
    gs, xx = next(work.glob("parallel-gs-*")), next(work.glob("xxhash-*"))
    parts = [("paraLLEl-GS", f"{lock['repository']} at {lock['revision']}, changed (see SOURCE.txt). LGPL-3.0.", gs / "COPYING.LGPLv3"),
             ("Granite (part of paraLLEl-GS)", "MIT.", gs / "Granite/LICENSE"),
             ("volk (part of Granite)", "MIT.", gs / "Granite/third_party/volk/LICENSE.md"),
             ("Vulkan headers (part of Granite)", "Apache-2.0 or MIT.", gs / "Granite/third_party/khronos/vulkan-headers/LICENSE.md"),
             ("xxHash", "BSD 2-Clause (the library), compiled into the program.", xx / "LICENSE")]
    if linux:
        parts += [("SDL 3 (lib/libSDL3.so.0)", "Simple DirectMedia Layer, unchanged. zlib license.", linux / "SDL3-LICENSE.txt"),
                  ("GNU C++ library and GCC runtime (linked into the program)", "GPL-3.0 with the GCC Runtime Library Exception.", None)]
    else:
        parts.append((f"Microsoft Visual C++ runtime ({', '.join(CRT)})", "Distributed under the Visual Studio redistributable terms.", None))
    text = "Third-party components in this release\n=======================================\n"
    for name, about, path in parts:
        text += f"\n\n{name}\n{'-' * len(name)}\n{about}\n"
        if path:
            text += "\n" + path.read_text(encoding="utf-8", errors="replace")
    return text


def source():
    return (f"Source code: {git('remote', 'get-url', 'origin').removesuffix('.git')} at commit {git('rev-parse', 'HEAD')} (GPL-3.0, LICENSE.txt).\n"
            "paraLLEl-GS (LGPL-3.0) is built from its repository with the patches that BT2-Recomp's config/parallel_gs.lock.json names\n"
            "(https://github.com/oric212/BT2-Recomp) and then cmake/parallel-gs.patch of this source; README.md there says how to build it all.\n")


def redistributable():
    sys.path.insert(0, str(ROOT / "tools/build"))
    from msvc import installation
    folders = sorted((Path(installation()) / "VC/Redist/MSVC").glob("*/x64/Microsoft.VC*.CRT"))
    if not folders:
        sys.exit("Visual Studio has no x64 C runtime redistributable files (VC/Redist/MSVC)")
    return folders[-1]


def glibc_needed(program):
    found = re.findall(rb"GLIBC_(\d+\.\d+(?:\.\d+)?)\0", program.read_bytes())
    return max((tuple(int(n) for n in v.split(b".")) for v in found), default=(0,))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--linux", type=Path, metavar="RELEASE", help="the Linux build's Release folder")
    p.add_argument("--allow-changes", action="store_true", help="for a trial: package with changes that are not committed")
    a = p.parse_args()
    if not a.allow_changes and git("status", "--porcelain"):
        sys.exit("There are changes that are not committed: SOURCE.txt would name the wrong source (--allow-changes for a trial)")
    version = "v" + re.search(r"project\(LostCourage VERSION ([\d.]+)", (ROOT / "CMakeLists.txt").read_text(encoding="utf-8"))[1]
    system, built = ("linux", a.linux.resolve()) if a.linux else ("windows", ROOT / "build/Release")
    program = "lost-courage" if a.linux else "LostCourage.exe"
    if f"Lost Courage {version}".encode() not in (built / program).read_bytes():
        sys.exit(f"{built / program} is not {version}: build it again")
    files = {program: built / program}
    if a.linux:
        files["lib/libSDL3.so.0"] = built / "lib/libSDL3.so.0"
        for name, path in files.items():
            if glibc_needed(path) > GLIBC:
                sys.exit(f"{name} needs a glibc newer than {GLIBC}: build it in the container")
    else:
        crt = redistributable()
        files |= {name: crt / name for name in CRT}
    files |= {f"game/{name}": ROOT / "build/game" / name for name in GAME}
    texts = {"README.txt": guide("README.md", system, version), "SAVES.txt": guide("SAVES.md", system, version),
             "ONLINE-SETUP.txt": guide("ONLINE_SETUP.md", system, version), "LICENSE.txt": (ROOT / "LICENSE").read_text(encoding="utf-8"),
             "THIRD-PARTY-NOTICES.txt": notices(built if a.linux else None), "SOURCE.txt": source(),
             "data/PUT YOUR GAME HERE.txt": DATA_NOTE, "data/textures/PUT HD TEXTURE PACKS HERE.txt": TEXTURE_NOTE}
    out = ROOT / "dist"
    name = f"Lost-Courage-{version}" + ("-linux-x64" if a.linux else "")
    folder, packed = out / name, out / (name + (".tar.gz" if a.linux else ".zip"))
    if folder.exists():
        shutil.rmtree(folder)
    for target, path in files.items():
        (folder / target).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, folder / target)
    for target, text in texts.items():
        (folder / target).parent.mkdir(parents=True, exist_ok=True)
        (folder / target).write_text(text, encoding="utf-8", newline="\n" if a.linux else "\r\n")
    packed.unlink(missing_ok=True)
    if a.linux:
        def entry(info):  # The same owner and rights wherever it is packed; Windows has no executable bit.
            info.uid = info.gid = 0
            info.uname = info.gname = ""
            info.mode = 0o755 if info.isdir() or info.name == f"{name}/{program}" else 0o644
            return info
        with tarfile.open(packed, "w:gz") as archive:
            archive.add(folder, arcname=name, filter=entry)
    else:
        with zipfile.ZipFile(packed, "w", zipfile.ZIP_DEFLATED) as archive:
            for path in sorted(folder.rglob("*")):
                if path.is_file():
                    archive.write(path, Path(name) / path.relative_to(folder))
    print(f"{packed} ({packed.stat().st_size / 2**20:.0f} MB, {len(files) + len(texts)} files)")


if __name__ == "__main__":
    main()
