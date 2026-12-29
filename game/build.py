"""Compiles the game's C for the PC and links it into one block (docs/plan.md, "How it works").

    python game/build.py [--decomp decomp]

Writes build/game/game.bin (the block, for address 0x04000000) and build/game/game.txt (its functions). Compiling runs
in a container with GCC; the source tree is only read.
"""
import argparse
import os
import re
import subprocess
import sys
from fractions import Fraction
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import arguments
import ps2_asm  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
IMAGE = "bt3-port-release:jammy"  # Any image with GCC (x32) and Python 3 does.
BASE = 0x04000000
DATA = 0x190000
# The runtime's own functions for the C (decomp/include/sys/hw.h), at addresses behind main RAM: game_block.cpp answers there.
HARDWARE = {"Hw_Read32": 0x02000000, "Hw_Write32": 0x02000004, "Hw_Read64": 0x02000008, "Hw_Write64": 0x0200000C, "Pc_WaitStep": 0x02000010}
FLAGS = ["-mx32", "-O2", "-std=gnu89", "-w", "-frounding-math", "-fno-strict-aliasing", "-fwrapv", "-ffp-contract=off", "-fno-math-errno",
         "-fno-pic", "-fcf-protection=none", "-fno-stack-protector", "-fno-asynchronous-unwind-tables", "-mno-red-zone",
         "-ffixed-r15", *(f"-ffixed-xmm{n}" for n in range(11, 16)), "-ffixed-r13", "-ffixed-r14", "-mno-sse3", "-mindirect-branch=thunk-extern", "-fno-tree-loop-distribute-patterns", "-fno-common", 
         # The compiler's own results for constant arguments differ in the last bit from the game's math functions.
         *(f"-fno-builtin-{f}{end}" for end in ("", "f") for f in ("sin", "cos", "tan", "asin", "acos", "atan", "atan2", "exp", "log", "log10",
                                                                    "pow", "fmod", "floor", "ceil")),
         # Every call goes through the function's own name, so that a function can be switched to the recompiled one.
         "-fno-inline-small-functions", "-fno-inline-functions", "-fno-inline-functions-called-once", "-fno-partial-inlining", "-fno-ipa-cp",
         "-fno-ipa-sra", "-fno-ipa-ra", "-fno-ipa-icf", "-fno-ipa-pure-const", "-fno-ipa-modref", "-fno-ipa-vrp", "-fno-optimize-sibling-calls",
         "-DBT2_PC", "-DPERMUTER", "-Iinclude", "-Isrc", "-include", "/native/game/types_pc.h"]


# The PS2's float unit, as runtime/ee/ps2_fpu.cpp models it for the recompiled code. The C runs with rounding toward zero
# and denormals as zero, which makes multiplications right; the others are replaced in the compiler's assembly. None of
# this touches the processor's flags, which may be in use around it. xmm11 to xmm15 are kept free for it.
FLOAT_MACROS = """
.macro EE_ALIGN op src dst
    movss \\src, %xmm15
    movaps \\dst, %xmm14
    psrld $23, %xmm14
    pand ee_exponent, %xmm14
    movaps %xmm15, %xmm13
    psrld $23, %xmm13
    pand ee_exponent, %xmm13
    movaps %xmm14, %xmm12
    psubusw %xmm13, %xmm12
    psubusw ee_one, %xmm12
    psubusw %xmm14, %xmm13
    psubusw ee_one, %xmm13
    movaps %xmm12, %xmm14
    pcmpgtw ee_23, %xmm14
    pand ee_64, %xmm14
    por %xmm14, %xmm12
    pcmpeqd %xmm14, %xmm14
    pslld %xmm12, %xmm14
    andps %xmm14, %xmm15
    movaps %xmm13, %xmm14
    pcmpgtw ee_23, %xmm14
    pand ee_64, %xmm14
    por %xmm14, %xmm13
    pcmpeqd %xmm14, %xmm14
    pslld %xmm13, %xmm14
    andps %xmm14, \\dst
    \\op %xmm15, \\dst
.endm
.macro EE_DIV src dst
    movss \\src, %xmm15
    movaps \\dst, %xmm14
    xorps %xmm15, %xmm14
    andps ee_sign, %xmm14
    ldmxcsr ee_nearest
    divss %xmm15, \\dst
    ldmxcsr ee_chop
    andps ee_magnitude, \\dst
    minss ee_largest, \\dst
    orps %xmm14, \\dst
.endm
.macro EE_SQRT src dst
    movss \\src, %xmm15
    andps ee_magnitude, %xmm15
    ldmxcsr ee_nearest
    sqrtss %xmm15, \\dst
    ldmxcsr ee_chop
.endm
.macro EE_TO_INT src dst
    movss \\src, %xmm15
    movaps ee_2_31, %xmm14
    cmpleps %xmm15, %xmm14
    cvttps2dq %xmm15, %xmm15
    pxor %xmm14, %xmm15
    movd %xmm15, \\dst
.endm
"""
FLOAT_CONSTANTS = """
.section .rodata
.balign 16
.globl ee_exponent, ee_one, ee_23, ee_64, ee_sign, ee_magnitude, ee_largest, ee_2_31, ee_nearest, ee_chop
ee_exponent: .long 0xFF, 0, 0, 0
ee_one: .long 1, 0, 0, 0
ee_23: .long 23, 0, 0, 0
ee_64: .long 64, 0, 0, 0
ee_sign: .long 0x80000000, 0x80000000, 0x80000000, 0x80000000
ee_magnitude: .long 0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF, 0x7FFFFFFF
ee_largest: .long 0x7F7FFFFF, 0x7F7FFFFF, 0x7F7FFFFF, 0x7F7FFFFF
ee_2_31: .long 0x4F000000, 0x4F000000, 0x4F000000, 0x4F000000
ee_nearest: .long 0x9FC0
ee_chop: .long 0xFFC0
.text
"""


def rewrite_floats(text):
    """The assembly with the PS2's float operations, and the operations that are not handled."""
    left = set()

    def one(m):
        op, args = m[1], m[2]
        src, dst = re.match(r"(.*),\s*(%\w+)$", args).groups()
        if op in ("addss", "subss"):
            new = f"EE_ALIGN {op} "
        elif op in ("divss", "sqrtss"):
            new = {"divss": "EE_DIV ", "sqrtss": "EE_SQRT "}[op]
        elif op == "cvttss2sil" or op == "cvttss2si" and not re.match(r"%r(\w\w|\d+)$", dst):
            new = "EE_TO_INT "
        else:
            if op != "mulss":
                left.add(op)
            return m[0]
        # The operand goes in quotes: an address holds commas.
        return f'\t{new}"{src}", {dst}'
    out = re.sub(r"(?m)^\t((?:add|sub|mul|div|sqrt|rcp|rsqrt)[sp][sd]|cvtt?ss2sil?q?|cvtt?sd2sil?q?)\t([^\n]*)$", one, text)
    return FLOAT_MACROS + out, left


def cut(value):
    """A positive number's float, its further digits cut off."""
    if not value:
        return value
    unit = Fraction(2) ** -149
    while value >= unit * 2 ** 24:
        unit *= 2
    return value // unit * unit


NUMBER = r"(?:\d+\.\d*|\.\d+)(?:[eE][-+]?\d+)?[fF]"
WHOLE = r"(?:0[xX][0-9a-fA-F]+|\d+)(?![\w.])"
VALUE = rf"(?:\(f32\)\s*(?:\(\s*{WHOLE}\s*\)|{WHOLE})|{NUMBER})"


def cut_constants(text):
    """The game's compiler cuts float constants off, also calculated ones (`1.0f / 511.0f`); GCC rounds them. (Compared over all
    552 literals of the source and 240 expressions.) The preprocessed C gets them as exact numbers."""
    def read(t):
        inner = re.sub(r"\(f32\)|[()\s]", "", t)
        return cut(Fraction(int(inner, 0)) if inner[-1] not in "fF" or inner[:2] in ("0x", "0X") else Fraction(inner.rstrip("fF")))

    def write(v):
        return float(v).hex() + "f"

    def one(m):
        if m[1]:  # A string or character.
            return m[0]
        if m[3] is None:
            return write(read(m[2])) if m[2][0] != "(" else m[0]
        parts = re.split(r"([*/])", m[2] + m[3])
        value = read(parts[0])
        for op, other in zip(parts[1::2], parts[2::2]):
            value = cut(value * read(other) if op == "*" else value / read(other))
        return write(value)
    # Several constants in a row are one only where no factor stands before or a call or index behind them.
    string = r""""(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'"""
    chain = re.compile(rf"({string})|(?<![\w.])({VALUE})((?:\s*[*/]\s*{VALUE})+)?")
    out, end = [], 0
    for m in chain.finditer(text):
        before = text[max(0, m.start() - 40):m.start()].rstrip()[-1:] if m[3] else ""
        if m[3] and before in "*/)":
            piece = re.sub(rf"(?<![\w.]){NUMBER}", lambda n: write(read(n[0])), m[0])
        else:
            piece = one(m)
        out += [text[end:m.start()], piece]
        end = m.end()
    return "".join(out) + text[end:]


def symbols(decomp):
    out = {}
    for f in sorted((decomp / "config/symbols").glob("*.txt")):
        for name, address in re.findall(r"(?m)^(\w+)\s*=\s*0x([0-9A-Fa-f]+);", f.read_text(encoding="utf8")):
            out[name] = int(address, 16)
    return out


def kind(type_, stars, array):
    """One letter for how a value travels: p (address), i, b, B, h, H (up to 32 bits), l (64), f (float), v (none), ? (not known)."""
    if stars or array or type_ in ("VuVec", "VuMtx"):
        return "p"
    return {"void": "v", "f32": "f", "float": "f", "s64": "l", "u64": "l", "u128": "?", "double": "?", "u8": "b", "s8": "B",
            "char": "B", "u16": "h", "s16": "H", "s32": "i", "u32": "i", "int": "i"}.get(type_, "?")


def signatures(decomp):
    """name -> return kind + argument kinds; the definition's where there is one."""
    call = re.compile(r"(?m)^((?:extern |static |__inline__ |inline )*[A-Za-z_][\w ]*?[ *]+)(\w+)\(([^;{}()]*(?:\([^()]*\)[^;{}()]*)*)\)"
                      r"\s*(?:__attribute__[^;{]*)?([;{])")
    text = {f: re.sub(r"(?s)/\*.*?\*/|//[^\n]*", "", f.read_text(encoding="utf8"))
            for d in ("include", "src") for f in sorted((decomp / d).rglob("*.[ch]"))}
    pointers = {n for t in text.values() for n in re.findall(r"typedef[^;{}]*\(\*(\w+)\)", t)}
    arrays = {n for t in text.values() for n in re.findall(r"typedef[^;{}]*?\b(\w+)\s*(?:\[[^]]*\])+\s*(?:__attribute__[^;]*)?;", t)}
    pointers |= arrays | {n for t in text.values() for n in re.findall(r"typedef[^;{}()]*\*\s*(\w+)\s*;", t)}
    pointers |= {n for t in text.values() for n in re.findall(r"typedef\s+struct[^;{}]*\{[^{}]*\}\s*\*\s*(\w+)\s*;", t)}
    numbers = {n: kind(k, "", "") for t in text.values() for k, n in re.findall(r"typedef\s+(\w+)\s+(\w+)\s*;", t)}
    numbers = {n: k for n, k in numbers.items() if k != "?" and kind(n, "", "") == "?"}
    numbers |= {"short": "H", "unsigned short": "h", "unsigned char": "b", "unsigned int": "i", "unsigned": "i"}
    found, adapters = {}, {}
    for t in text.values():
        for ret, name, args, end in call.findall(t):
            words = re.sub(r"\b(extern|static|__inline__|inline|const|struct)\b", "", ret)
            if ret.split()[0] in ("return", "else", "typedef") or name in ("if", "while", "for", "switch", "sizeof"):
                continue
            word = words.replace("*", "").strip()
            sig = "p" if word in pointers else numbers.get(word) or kind(word, "*" in words, "")
            place, passed, whole = ["void" if sig == "?" else ret.replace("static", "").replace("__inline__", "").strip()], [], sig == "?"
            if sig == "?":
                place += ["u64" if word == "double" else f"{word} *result"]
            for a in re.split(r",(?![^(]*\))", " ".join(args.split())):
                full = a.strip()
                a = re.sub(r"\b(const|struct)\b ?", "", a.strip())
                if a in ("", "void"):
                    continue
                if a == "...":
                    sig += "l" * 8  # As many as may come; 64-bit floats do not pass.
                    continue
                if "(*" in a:
                    sig += "p"
                    continue
                m = re.match(r"^(\w+)\s*(\**)\s*(\w+)?\s*((?:\[[^]]*\])*)$", a)
                k = "?" if not m else "p" if m[1] in pointers else kind(m[1], m[2], m[4]) if m[2] or m[4] else numbers.get(m[1]) or kind(m[1], "", "")
                sig += k
                if k == "?" and m and not m[2] and not m[4] and m[1] != "double":
                    whole = True
                    place.append(f"{m[1]} *a{len(sig)}")
                    passed.append(f"*a{len(sig)}")
                else:
                    place.append(full)
                    passed.append(m[3] or "" if m else "?")
            if end == "{" and whole and "?" not in passed:
                adapters[name] = adapter(name, word, sig, place, passed)
            if end == "{" or name not in found:
                found[name] = sig
    return found, adapters


def given_address(arguments, place):
    """Whether a declaration has an address at that place."""
    a = arguments.split(",")
    return place >= 0 and place < len(a) and bool(re.search(r"\*|\[|\bVuVec\b|\bVuMtx\b", a[place]))


def adapter(name, word, sig, place, passed):
    """The PS2 passes and returns a structure by its address, the PC by its value. Returns the signature of a function
    that stands between the two, its C, and the place of the first whole argument."""
    ret, *args = place
    call = f"{name}({', '.join(passed)})"
    if sig[0] != "?":
        body = call + ";" if sig[0] == "v" else f"return {call};"
    elif word == "double":
        ret, args = "u64", args[1:]
        body = f"union {{ double number; u64 bits; }} result; result.number = {call}; return result.bits;"
    else:
        body = f"*result = {call};"
    kinds = {"double": "l"}.get(word, "vp") if sig[0] == "?" else sig[0]
    return kinds + sig[1:].replace("?", "p"), f"{ret} adapter_{name}({', '.join(args) or 'void'}) {{ {body} }}\n", sig[1:].find("?")


PURE = set("memcpy memset memmove memcmp strlen strcpy strcmp strcat strncpy strncmp strchr sinf cosf tanf acosf asinf atanf atan2f sqrtf "
           "fabsf floorf ceilf fmodf powf expf logf fptodp dptofp abs rand srand sprintf".split())


def call_tree(text):
    """function -> what it calls; "*" for a call by address, "|" between stretches without a jump."""
    out, now = {}, None
    for line in text.split("\n"):
        if m := re.match(r"([A-Za-z_]\w*):", line):
            now = out.setdefault(m[1], {})
        elif now is not None and (re.match(r"\.L\w+:", line) or re.match(r"\s*j\w+\s+\.", line)):
            now[len(now)] = "|"  # Another stretch begins.
        if now is not None and (m := re.match(r"\s*(?:call|jmp)\s+(\S+)", line)):
            if "indirect_thunk" in m[1] or m[1].startswith("*"):
                if "indirect_thunk" in m[1] and line.split()[0] == "jmp":
                    continue  # A switch.
                now[len(now)] = "*"
            elif not m[1].startswith("."):
                now[len(now)] = m[1]
    return {f: list(to.values()) for f, to in out.items()}


def ps2_addresses(text, functions):
    """Where a function's address is a value (not called), it is the PS2's, which recompiled code and the game's own
    tables know: the C calls it back through the runtime."""
    out = []
    for line in text.split("\n"):
        if re.match(r"\s*(mov|cmp|lea|push|cmov|add|sub|\.long|\.quad)", line):
            line = re.sub(r"(?<![\w.])(\$?)([A-Za-z_]\w*)(?![\w(])", lambda m: f"{m[1]}ps2_at_{m[2]}" if m[2] in functions else m[0], line)
        # Calls go through the function's slot, which the runtime can turn to another function (game_block.cpp).
        out.append(re.sub(r"^(\s*(?:call|jmp)\s+)([A-Za-z_]\w*)\s*$", lambda m: f"{m[1]}slot_{m[2]}" if m[2] in functions else m[0], line))
    return "\n".join(out)


def in_process(name):
    return compile_one(name)


def inside(argv):
    """The part that runs in the container: compile and link."""
    import multiprocessing
    import json
    job = json.loads(Path("/out/job.json").read_text())
    syms, sigs, files = job["symbols"], job["signatures"], job["files"]
    tmp = Path("/tmp/game")
    tmp.mkdir()
    calls = {}
    untranslated, called = {}, {n for n in set(job["functions"]) | sigs.keys() if n in syms or re.match(r"func_[0-9A-F]{8}$", n)}

    def compile_(name):
        o = tmp / (name.replace("/", "_") + ".o")
        r = subprocess.run(["gcc", *FLAGS, "-E", "/native/game/library.c" if name == "library" else f"src/{name}.c", "-o", "-"], capture_output=True, text=True, cwd="/decomp")
        source = r.stdout
        if r.returncode == 0:
            r = subprocess.run(["gcc", *(x for x in FLAGS if x != "-include" and not x.endswith("types_pc.h")), "-x", "cpp-output", "-S", "-",
                                "-o", "-"], input=ps2_asm.prepare(arguments.order(cut_constants(r.stdout))) + "".join(
                                    c for f, (_, c, _) in job["adapters"].items() if re.search(rf"(?m)^[\w \*]*\b{f}\([^;{{]*\{{", r.stdout)), capture_output=True, text=True, cwd="/decomp")
        if r.returncode == 0:
            text, left = rewrite_floats(r.stdout)
            if left:
                print(f"{name}: float operations not as on the PS2:", *sorted(left))
            text, problems = ps2_asm.translate(text)
            for function, why in problems.items():
                print(f"{name}: {function} has PS2 assembly that is not translated: {why}")
            tree = call_tree(text)
            text = ps2_addresses(text, called)
            # A file may declare that a function takes the address of what it takes whole. On the PS2 that is the same.
            for f in job["adapters"]:
                if f"slot_{f}" in text and (m := re.search(rf"(?m)^\w[\w \*]*\b{f}\(([^;{{]*)\);", source)) and given_address(m[1], job["adapters"][f][2]):
                    print(f"{name}: calls {f} with an address")
                    text = re.sub(rf"\bslot_{f}\b", f"adapter_{f}", text)
            o.with_suffix(".s").write_text(text)
            r = subprocess.run(["gcc", "-mx32", "-c", str(o.with_suffix(".s")), "-o", str(o)], capture_output=True, text=True)
        return (name, str(o), r.returncode, r.stderr), *((problems, tree) if not r.returncode or "text" in locals() else ({}, {}))
    global compile_one
    compile_one = compile_
    done = []
    with multiprocessing.get_context("fork").Pool(12) as pool:
        for result, problems, tree in pool.imap(in_process, files, chunksize=4):
            done.append(result)
            untranslated.update(problems)
            calls[result[0]] = tree
    bad = [d for d in done if d[2]]
    for name, _, _, err in bad:
        print(f"{name}: does not compile\n" + "\n".join(err.split("\n")[:4]))
    if bad:
        return 1
    functions, data, undefined, twice = {}, set(), set(), []
    for name, o, _, _ in done:
        for line in subprocess.check_output(["nm", o], text=True).splitlines():
            t, s = line.split()[-2:]
            if t == "T":
                if s in functions:
                    twice.append(s)
                functions[s] = name
            elif t in "DBCRG":
                data.add(s)
            elif t == "U":
                undefined.add(s)
            elif t in "dbr" and not s.startswith("."):
                print(f"{name}: {s} is local to the file; it stays in the block")
    undefined -= functions.keys() | data
    assign, stubs, table, missing, undefined_slots = [], [], [], [], []
    for s in sorted(data | undefined):
        if s.startswith("slot_"):
            undefined_slots.append(s[5:])
            continue
        if s.startswith("ps2_at_") and s[7:] in syms:
            assign.append(f"{s} = {syms[s[7:]]:#x};")
            continue
        if s.startswith(("__x86_indirect_thunk_", "ee_", "ps2_")):
            continue
        unnamed = re.match(r"(?:D|func)_([0-9A-F]{8})$", s)
        if unnamed:
            syms.setdefault(s, int(unnamed[1], 16))
        if s not in syms and s in data:
            continue  # It stays in the block, as unnamed constants do.
        if s not in syms:
            missing.append(s)
        elif s in undefined and (s in sigs or s in job["functions"]):
            stubs.append(s)
        else:
            assign.append(f"{s} = {syms[s]:#x};")
    for s, name in sorted(functions.items()):
        if s.startswith("adapter_"):
            continue
        if m := re.match(r"func_([0-9A-F]{8})$", s):
            syms.setdefault(s, int(m[1], 16))
        sig = job["adapters"][s][0] if s in job["adapters"] else sigs.get(s, "?")
        if s not in syms or "?" in sig or s in files[name] or s in untranslated:
            why = "no address" if s not in syms else "switched off" if s in files[name] else "its assembly" if s in untranslated else "its values are not of a kind the bridge passes"
            print(f"{name}: {s} stays recompiled ({why})")
            if s in syms:
                stubs.append(s)
        else:
            table.append((syms[s], s, sig))
    own = {s for _, s, _ in table}
    for s in undefined_slots:
        if s in own:
            continue
        if s not in syms and re.match(r"func_[0-9A-F]{8}$", s):
            syms[s] = int(s[5:], 16)
        (stubs if s in syms else missing).append(s)
    stubs = sorted(set(stubs))
    if missing:
        print("No address in config/symbols:", *missing)
        return 1
    # A call to a recompiled function: its address in r11, then the runtime's entry (the word at the block's start).
    text = [".section .head,\"ax\"\n.globl native_callout_at\nnative_callout_at: .quad 0\n"
            # The runtime calls C through here: the return address on the game's stack is then the same in every run.
            "native_return_at: .quad 0\n .balign 16\n call *%%r11\n jmp *native_return_at\n"
            "indirect: cmp $%d,%%r11d\n jae 1f\n jmp *native_callout_at\n1: jmp *%%r11\n.text\n" % BASE]
    for s in stubs:
        text.append(f".globl stub_{s}\nstub_{s}: mov ${syms[s]},%r11d\n jmp *native_callout_at\n")
        assign.append(f"{s} = stub_{s};")
    for s in undefined_slots:
        if s not in own:
            assign.append(f"slot_{s} = stub_{s};")
    # The runtime takes a field of time to have passed after so many calls of the main thread; the slots count for it.
    text.append(".section .slots,\"ax\"\n")
    text += [f".balign 16\n.globl slot_{s}\nslot_{s}: incl 184(%r15)\n jmp {s}\n" for s in sorted(own)]
    text.append(".balign 16\n.text\n")  # The runtime writes over all 16 bytes of a slot, of the last one too.
    regs = {r: r[1:] if r.startswith("r1") else "e" + r[1:] for r in ("rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp")}
    for r, e in regs.items():
        text.append(f".globl __x86_indirect_thunk_{r}\n__x86_indirect_thunk_{r}:\n.globl __x86_indirect_thunk_{e}\n__x86_indirect_thunk_{e}: mov %{e},%r11d\n jmp indirect\n")
    for n in range(8, 15):
        text.append(f".globl __x86_indirect_thunk_r{n}\n__x86_indirect_thunk_r{n}: mov %r{n}d,%r11d\n jmp indirect\n")
    (tmp / "stubs.s").write_text("".join(text) + FLOAT_CONSTANTS + ps2_asm.CONSTANTS)
    subprocess.check_call(["gcc", "-mx32", "-c", str(tmp / "stubs.s"), "-o", str(tmp / "stubs.o")])
    # Variables lie where the PS2 has them: an assignment here goes before the C's own definition.
    (tmp / "game.ld").write_text("SECTIONS {\n . = %#x;\n .text : { *(.head) *(.slots) *(.text*) }\n . = %#x;\n data_start = .;\n"
                                 " .data : { *(.rodata*) *(.data*) *(.lit4) *(.bss*) }\n data_end = .;\n"
                                 " /DISCARD/ : { *(.comment) *(.note*) *(.eh_frame) }\n}\n%s\n" % (BASE, DATA, "\n".join(assign)))
    subprocess.check_call(["ld", "-m", "elf32_x86_64", "-T", str(tmp / "game.ld"), "-e", str(BASE), "-z", "noexecstack",
                           "-o", "/out/game.elf", str(tmp / "stubs.o"), *[d[1] for d in done]])
    subprocess.check_call(["objcopy", "-O", "binary", "-j", ".text", "/out/game.elf", "/out/game.bin"])
    # Constants without a PS2 address go over PS2 code that runs from C: recompiled code and transfers can read them there.
    subprocess.check_call(["objcopy", "-O", "binary", "-j", ".data", "--set-section-flags", ".data=alloc,contents", "/out/game.elf", "/out/data.bin"])
    at = {s: int(a, 16) for a, _, s in (x.split() for x in subprocess.check_output(["nm", "/out/game.elf"], text=True).splitlines())}
    covered = [a for a, *_ in table]
    recompiled = [syms[s] for s in job["functions"] if s in syms and s not in own and at["data_start"] - 0x400 < syms[s] < at["data_end"]]
    if recompiled or not min(covered) < DATA < at["data_end"] < max(covered):
        print("The constants' place holds functions that run recompiled:", *map(hex, recompiled))
        return 1
    image, length = Path("/out/data.bin").read_bytes(), at["data_end"] - DATA
    Path("/out/data.bin").write_bytes(image[-length:].ljust(length, b"\0"))  # objcopy may begin at address 0.
    lines = [f"data {at['data_start']:x}"]
    lines += [f"function {a:x} {at['adapter_' + s if s in job['adapters'] else s]:x} {sig} {s} {at['slot_' + s]:x} {at[s]:x} {functions[s]}{' whole' * (s in job['adapters'])}" for a, s, sig in sorted(table)]
    lines += [f"calls {syms[s]:x} 0 {sigs[s] if '?' not in sigs.get(s, '?') else 'i' * 9} {s}" for s in sorted(syms) if s in sigs or s in job["functions"]]
    # What only computes, down to the last function it calls: the checks can run it twice (runtime/probe/native_check.cpp).
    Path("/out/calls.json").write_text(json.dumps({f: to for t in calls.values() for f, to in t.items()}))
    tree = {f: set(to) - {"|"} for t in calls.values() for f, to in t.items()}
    # nearly.txt: the same, but for calls by address, which may lead anywhere.
    impure = {f for f, to in tree.items() if any(x not in tree and x not in PURE and x != "*" and not x.startswith("sceVu0") for x in to)}
    for by_address, list_ in (False, "nearly.txt"), (True, "pure.txt"):
        impure |= {f for f, to in tree.items() if by_address and "*" in to}
        while more := {f for f, to in tree.items() if f not in impure and to & impure}:
            impure |= more
        Path("/out", list_).write_text("\n".join(s for _, s, _ in sorted(table) if s in tree and s not in impure) + "\n")
    Path("/out/game.txt").write_text("\n".join(lines) + "\n")
    print(f"{len(table)} functions of {len(files)} files, {len(stubs)} calls out, {Path('/out/game.bin').stat().st_size} bytes")
    return 0


def main():
    import json
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--decomp", type=Path, default=ROOT / "decomp")
    decomp = p.parse_args().decomp.resolve()
    files = {}
    for line in (ROOT / "game/files.txt").read_text(encoding="utf8").splitlines():
        words = line.split("#")[0].split()
        if words:
            files[words[0]] = [w[1:] for w in words[1:]]
    out = ROOT / "build/game"
    out.mkdir(parents=True, exist_ok=True)
    marked = [n for f in (decomp / "config/symbols").glob("*.txt") for n in re.findall(r"(?m)^(\w+)\s*=.*type:func", f.read_text(encoding="utf8"))]
    found, adapters = signatures(decomp)
    (out / "job.json").write_text(json.dumps({"symbols": symbols(decomp) | HARDWARE, "signatures": found, "adapters": adapters, "files": files, "functions": marked}))
    user = ["--user", f"{os.getuid()}:{os.getgid()}"] if os.name == "posix" else []  # On Linux the files would be root's.
    sys.exit(subprocess.run(["docker", "run", "--rm", "--network", "none", *user, "-v", f"{decomp}:/decomp:ro", "-v", f"{ROOT}:/native:ro",
                             "-v", f"{out}:/out", IMAGE, "python3", "/native/game/build.py", "--inside"]).returncode)


if __name__ == "__main__":
    sys.exit(inside(sys.argv)) if "--inside" in sys.argv else main()
