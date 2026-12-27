"""The changes this project makes to paraLLEl-GS, kept as cmake/parallel-gs.patch. The build works on a copy of BT2-Recomp's
paraLLEl-GS in build/renderer (CMakeLists.txt makes it and applies the patch). After an edit there:
    python tools/build/renderer_patch.py    compiles the copy's shaders and writes the patch
Needs glslc (the Vulkan SDK) and git."""
import hashlib, os, re, shutil, subprocess, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
COPY = ROOT / "build/renderer"
ORIGINAL = Path(os.environ.get("BT2_RECOMP", ROOT.parent / "BT2-Recomp")) / "work/dependencies/parallel-gs-cc6184af7e0c"
PATCH = ROOT / "cmake/parallel-gs.patch"
# Header, its array, the shader, its stage and definitions.
SHADERS = [("ubershader_replacement.hpp", "ubershader_replacement_spirv", "ubershader.comp", "comp", []),
           ("triangle_setup_replacement.hpp", "triangle_setup_replacement_spirv", "triangle_setup.comp", "comp", []),
           ("sample_circuit_scanout.hpp", "sample_circuit_scanout_spirv0", "sample_circuit.frag", "frag", ["-DPROMOTED=0"]),
           ("sample_circuit_scanout.hpp", "sample_circuit_scanout_spirv1", "sample_circuit.frag", "frag", ["-DPROMOTED=1"])]


def glslc():
    found = shutil.which("glslc")
    sdk = os.environ.get("VULKAN_SDK")
    if not found and sdk:
        found = str(Path(sdk) / "Bin/glslc.exe")
    return found or sys.exit("glslc not found: install the Vulkan SDK")


def compile_shaders():
    folder = COPY / "gs/shaders"
    for header, array, source, stage, defines in SHADERS:
        out = COPY / "words.txt"
        subprocess.run([glslc(), "--target-env=vulkan1.1", "-O", f"-fshader-stage={stage}", *defines, "-I.",
                        "-I../../Granite/assets/shaders/inc", source, "-mfmt=num", "-o", str(out)], cwd=folder, check=True)
        words = [int(w, 16) for w in re.findall(r"0x[0-9a-fA-F]+", out.read_text())]
        out.unlink()
        lines = ["\t" + " ".join(f"0x{w:08x}u," for w in words[i:i + 8]) for i in range(0, len(words), 8)]
        path = folder / header
        text = path.read_bytes().decode()
        end = "\r\n" if "\r\n" in text else "\n"
        new, count = re.subn(r"(" + array + r"\[\]\s*=\s*\{\s*?\n)(.*?)(\};)",
                             lambda m: m[1] + end.join(lines) + end + m[3], text, flags=re.S)
        assert count == 1, array
        if new != text:
            path.write_bytes(new.encode())
            print("compiled", array)


def write_patch():
    parts = []
    for path in sorted([*(COPY / "gs").rglob("*"), *(COPY / "Granite/vulkan").rglob("*")]):
        name = path.relative_to(COPY).as_posix()
        if path.is_file() and path.read_bytes() != (ORIGINAL / name).read_bytes():
            diff = subprocess.run(["git", "diff", "--no-index", "--no-color", "--src-prefix=", "--dst-prefix=", "--",
                                   str(ORIGINAL / name), str(path)], capture_output=True).stdout
            body = diff[diff.index(b"\n@@") + 1:]
            parts.append(f"diff --git a/{name} b/{name}\n--- a/{name}\n+++ b/{name}\n".encode() + body)
            print("changed", name)
    PATCH.write_bytes(b"".join(parts))
    (COPY / "patched.txt").write_text(hashlib.sha256(PATCH.read_bytes()).hexdigest())  # The copy is up to date.


if __name__ == "__main__":
    compile_shaders()
    write_patch()
