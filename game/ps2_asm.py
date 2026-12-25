"""Turns the PS2 assembly inside the C into PC assembly (docs/plan.md, "How it works").

prepare() changes the operands of the C's asm statements so that GCC accepts them; it then passes their text through to its
own assembly unread, with its registers filled in. translate() replaces those lines there. The PS2's registers that the
text names lie in the runtime's CPU context, which recompiled code uses too: matrices kept in the vector unit between
calls are the same for both.

r13 points to the context, r14 and xmm11 to xmm15 are for passing values; the C is compiled to leave them alone. The
vector unit rounds toward zero and has no denormals, as the processor is set while C runs.
"""
import re

# Offsets checked in runtime/native/game_block.cpp.
FRAME = {"context": 128, "vu0_memory": 152, "vu0_random": 160, "vu0_status": 168, "condition": 176}
CONTEXT = {"r": 0, "vi": 1280, "f": 584, "vf": 720, "acc": 1232, "q": 1248, "clip": 1312}
GENERAL = {}
for _full, _long, _word, _byte in [("rax", "eax", "ax", "al"), ("rbx", "ebx", "bx", "bl"), ("rcx", "ecx", "cx", "cl"), ("rdx", "edx", "dx", "dl"),
                                   ("rsi", "esi", "si", "sil"), ("rdi", "edi", "di", "dil"), ("rbp", "ebp", "bp", "bpl")] + \
                                  [(f"r{n}", f"r{n}d", f"r{n}w", f"r{n}b") for n in range(8, 15)]:
    for _name in (_full, _long, _word, _byte):
        GENERAL["%" + _name] = "%" + _long
WORDS = {0x4A2103BD: "vsqrt $Q,$vf1x", 0x4A2203BD: "vsqrt $Q,$vf2x", 0x4A2503BD: "vsqrt $Q,$vf5x"}
LANES = "xyzw"


class Unknown(Exception):
    pass


def statements(text):
    """(start, end) of each asm statement's parentheses."""
    for m in re.finditer(r"\b(?:__asm__|asm)\b\s*(?:volatile|__volatile__)?\s*\(", text):
        depth, quoted, at = 0, False, m.end() - 1
        while True:
            c = text[at]
            if c == "\\" and quoted:
                at += 2
                continue
            if c == '"':
                quoted = not quoted
            elif not quoted:
                depth += (c == "(") - (c == ")")
                if not depth:
                    break
            at += 1
        yield m.end(), at


def prepare(text):
    out, end = [], 0
    for start, stop in statements(text):
        body, parts, quoted, depth, last, at = text[start:stop], [], False, 0, 0, 0
        while at < len(body):
            c = body[at]
            if c == "\\" and quoted:
                at += 2
                continue
            if c == '"':
                quoted = not quoted
            elif not quoted:
                depth += (c in "([") - (c in ")]")
                if c == ":" and not depth:
                    parts.append(body[last:at])
                    last = at + 1
            at += 1
        parts.append(body[last:])
        for n in range(1, min(3, len(parts))):
            parts[n] = re.sub(r'"([=+&]*)f"', r'"\1x"', parts[n])
        if len(parts) > 1:
            # A result may be written before the last operand is read; the PS2's compiler happened to choose other registers.
            parts[1] = re.sub(r'"=([rx])"', r'"=&\1"', parts[1])
            if '"=' in parts[1] and "%0" not in parts[0]:
                parts[0] = parts[0].replace("$f0", "%0")  # The result's register, written by its number.
        if len(parts) > 3:
            kept = [c for c in re.findall(r'"([^"]*)"', parts[3]) if not c.startswith("$")]
            parts[3] = ", ".join(f'"{c}"' for c in kept)
            if not kept:
                parts.pop()
        if len(parts) > 1 and '"memory"' not in body:
            # The text reads and writes through addresses, which GCC would not know: it dropped values that were stored for it
            # (the planet of StgBreak_DrawModel, 2026-12-25). The PS2's compiler kept them.
            parts += [""] * (3 - len(parts))
            parts[3:] = [", ".join(parts[3:] + ['"memory"'])]
        out += [text[end:start], " : ".join(parts)]
        end = stop
    return "".join(out) + text[end:]


class Translator:
    def __init__(self):
        self.lines, self.noreorder, self.flags, self.labels = [], False, False, 0

    def out(self, *lines):
        self.lines += ["\t" + line for line in lines]

    # Operands.
    def gpr(self, n):
        return f"{CONTEXT['r'] + 16 * int(n)}(%r13)"

    def load(self, operand):
        """A 32-bit operand into r14d, its sign into the rest of r14."""
        if operand == "$0":
            self.out("xorl %r14d, %r14d")
        elif operand.startswith("$"):
            self.out(f"movq {self.gpr(operand[1:])}, %r14")
        elif operand in GENERAL and operand[1:] in ("rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp") + tuple(f"r{n}" for n in range(8, 13)):
            self.out(f"movq {operand}, %r14")
        elif operand in GENERAL:
            self.out(f"movslq {GENERAL[operand]}, %r14")
        else:
            raise Unknown(operand)

    def store(self, operand):
        if operand == "$0":
            return
        if operand.startswith("$"):
            self.out(f"movq %r14, {self.gpr(operand[1:])}")
        elif operand in GENERAL:
            full = operand[1:] in ("rax", "rbx", "rcx", "rdx", "rsi", "rdi", "rbp") + tuple(f"r{n}" for n in range(8, 13))
            self.out(f"movq %r14, {operand}" if full else f"movl %r14d, {GENERAL[operand]}")
        else:
            raise Unknown(operand)

    def address(self, operand, align=0):
        m = re.match(r"(-?\w*)\((\S+)\)$", operand)
        if not m:
            raise Unknown(operand)
        self.load(m[2])
        offset = int(m[1] or "0", 0)
        if offset:
            self.out(f"addl ${offset}, %r14d")
        else:
            self.out("movl %r14d, %r14d")
        if align:
            self.out(f"andl ${-align}, %r14d")
        return "(%r14)"

    def f_get(self, operand, xmm):
        self.out(f"movss {operand if operand.startswith('%xmm') else self.f(operand)}, {xmm}")

    def f_put(self, xmm, operand):
        self.out(f"movss {xmm}, {operand if operand.startswith('%xmm') else self.f(operand)}")

    def f(self, operand):
        m = re.match(r"\$f(\d+)$", operand)
        if not m:
            raise Unknown(operand)
        return f"{CONTEXT['f'] + 4 * int(m[1])}(%r13)"

    def vf(self, operand):
        if operand == "$ACC":
            return f"{CONTEXT['acc']}(%r13)"
        m = re.match(r"\$vf(\d+)$", operand)
        if not m:
            raise Unknown(operand)
        return f"{CONTEXT['vf'] + 16 * int(m[1])}(%r13)"

    def lane(self, operand, xmm):
        """One lane, as $vf5x names it, into all four."""
        n = LANES.index(operand[-1])
        self.out(f"pshufd ${n * 0x55}, {self.vf(operand[:-1])}, {xmm}")

    def put(self, xmm, operand, mask):
        """The lanes of the mask of xmm into a vector register."""
        if operand == "$vf0":
            return
        if mask == "xyzw":
            self.out(f"movaps {xmm}, {self.vf(operand)}")
            return
        bits = sum(1 << LANES.index(c) for c in mask)
        self.out(f"movaps {self.vf(operand)}, %xmm11", f"blendps ${bits}, {xmm}, %xmm11", f"movaps %xmm11, {self.vf(operand)}")

    def status(self, xmm, mask):
        """Zero and sign of the result's lanes into the status flags, with their lasting copies."""
        bits = sum(1 << LANES.index(c) for c in mask)
        self.out(f"movq {FRAME['vu0_status']}(%r15), %r14", "andw $0xFC0, (%r14)", "xorps %xmm11, %xmm11", f"cmpeqps {xmm}, %xmm11",
                 "push %rax", "movmskps %xmm11, %eax", f"testl ${bits}, %eax", "jz 771f", "orw $0x41, (%r14)", "771:",
                 "xorps %xmm11, %xmm11", f"cmpnleps {xmm}, %xmm11", "movmskps %xmm11, %eax", f"testl ${bits}, %eax", "jz 771f",
                 "orw $0x82, (%r14)", "771:", "pop %rax")

    def arithmetic(self, op, mask, args):
        m = re.match(r"v(madd|msub|add|sub|mul)(a?)([xyzwq]?)$", op)
        name, to_acc, by = m.groups()
        target, left, right = args
        if (target == "$ACC") != bool(to_acc):
            raise Unknown(op)
        self.out(f"movaps {self.vf(left)}, %xmm15")
        if by == "q":
            self.out(f"movss {CONTEXT['q']}(%r13), %xmm14", "shufps $0, %xmm14, %xmm14")
        elif by:
            self.lane(right, "%xmm14")
        else:
            self.out(f"movaps {self.vf(right)}, %xmm14")
        if name in ("madd", "msub"):
            self.out("mulps %xmm14, %xmm15", f"movaps {self.vf('$ACC')}, %xmm13", f"{'addps' if name == 'madd' else 'subps'} %xmm15, %xmm13")
            result = "%xmm13"
        else:
            self.out(f"{name}ps %xmm14, %xmm15")
            result = "%xmm15"
        if self.flags:
            if name not in ("add", "sub") or to_acc or by == "q":
                raise Unknown(op + " sets flags that are read")
            self.status(result, mask)
        self.put(result, target, mask)

    def quotient(self):
        """xmm15 / xmm14 into Q: by zero, the largest number with the quotient's sign."""
        self.out("movaps %xmm15, %xmm13", "xorps %xmm14, %xmm13", "andps ee_sign, %xmm13", "divss %xmm14, %xmm15", "andps ee_magnitude, %xmm15",
                 "minss ee_largest, %xmm15", "orps %xmm13, %xmm15", f"movss %xmm15, {CONTEXT['q']}(%r13)")

    def one(self, line):
        m = re.match(r"([a-z][a-z0-9]*(?:\.[a-z]+)*)\s*(.*)$", line)
        if not m:
            raise Unknown(line)
        op, args = m[1], [a.strip() for a in re.split(r",(?![^(]*\))", m[2])] if m[2] else []
        base, _, mask = op.partition(".")
        if op in ("nop", "vnop", "vwaitq"):
            return
        if re.match(r"v(madd|msub|add|sub|mul)a?[xyzwq]?$", base) and base != "vaddi":
            return self.arithmetic(base, mask or "xyzw", args)
        if base in ("lqc2", "lq", "sqc2", "sq"):
            memory = self.address(args[1], 16)
            where = self.vf(args[0]) if base.endswith("c2") else self.gpr(args[0][1:])
            if base[0] == "l":
                if args[0] not in ("$vf0", "$0"):
                    self.out(f"movaps {memory}, %xmm15", f"movups %xmm15, {where}")
            else:
                self.out("xorps %xmm15, %xmm15" if args[0] == "$0" else f"movups {where}, %xmm15", f"movaps %xmm15, {memory}")
        elif base == "qmtc2":
            if args[0] == "$0":
                self.out("xorps %xmm15, %xmm15")
            elif args[0].startswith("$"):
                self.out(f"movups {self.gpr(args[0][1:])}, %xmm15")
            else:
                raise Unknown(line)
            self.put("%xmm15", args[1], "xyzw")
        elif base == "qmfc2":
            self.out(f"movaps {self.vf(args[1])}, %xmm15")
            if args[0].startswith("$"):
                self.out(f"movups %xmm15, {self.gpr(args[0][1:])}")
            else:
                raise Unknown(line)
        elif base in ("cfc2", "ctc2"):
            n = int(re.match(r"\$vi(\d+)$", args[1])[1])
            if n == 16:
                self.out(f"movq {FRAME['vu0_status']}(%r15), %r14")
                if base == "cfc2":
                    self.out("movzwl (%r14), %r14d")
                    self.store(args[0])
                elif args[0] == "$0":
                    self.out("andw $0x3F, (%r14)")
                else:
                    raise Unknown(line)
            elif base == "cfc2" and n in (18, 22):
                self.out(f"movslq {CONTEXT['clip' if n == 18 else 'q']}(%r13), %r14")
                self.store(args[0])
            elif n < 16 and base == "cfc2":
                self.out(f"movzwl {CONTEXT['vi'] + 2 * n}(%r13), %r14d")
                self.store(args[0])
            elif 0 < n < 16:
                self.load(args[0])
                self.out(f"movw %r14w, {CONTEXT['vi'] + 2 * n}(%r13)")
            else:
                raise Unknown(line)
        elif base == "viaddi":
            a, b = (int(re.match(r"\$vi(\d+)$", x)[1]) for x in args[:2])
            self.out(f"movzwl {CONTEXT['vi'] + 2 * b}(%r13), %r14d", f"addl ${int(args[2], 0)}, %r14d", f"movw %r14w, {CONTEXT['vi'] + 2 * a}(%r13)")
        elif base == "vmfir":
            n = int(re.match(r"\$vi(\d+)$", args[1])[1])
            self.out(f"movswl {CONTEXT['vi'] + 2 * n}(%r13), %r14d", "movd %r14d, %xmm15", "pshufd $0, %xmm15, %xmm15")
            self.put("%xmm15", args[0], mask)
        elif base in ("vsqi", "vlqd"):
            n = CONTEXT["vi"] + 2 * int(re.search(r"\$vi(\d+)", args[1])[1])
            if base == "vlqd":
                self.out(f"decw {n}(%r13)")
            self.out(f"movzbl {n}(%r13), %r14d", "shll $4, %r14d", f"addq {FRAME['vu0_memory']}(%r15), %r14")
            if mask != "xyzw":
                raise Unknown(line)
            if base == "vlqd":
                self.out("movups (%r14), %xmm15")
                self.put("%xmm15", args[0], mask)
            else:
                self.out(f"movaps {self.vf(args[0])}, %xmm15", "movups %xmm15, (%r14)", f"incw {n}(%r13)")
        elif base == "vmove":
            self.out(f"movaps {self.vf(args[1])}, %xmm15")
            self.put("%xmm15", args[0], mask)
        elif base == "vmr32":
            self.out(f"pshufd $0x39, {self.vf(args[1])}, %xmm15")
            self.put("%xmm15", args[0], mask)
        elif base in ("vmaxx", "vminix"):
            self.lane(args[2], "%xmm14")
            self.out(f"movaps {self.vf(args[1])}, %xmm15", f"{'maxps' if base == 'vmaxx' else 'minps'} %xmm14, %xmm15")
            self.put("%xmm15", args[0], mask)
        elif base in ("vopmula", "vopmsub"):
            self.out(f"pshufd $0xC9, {self.vf(args[1])}, %xmm15", f"pshufd $0xD2, {self.vf(args[2])}, %xmm14", "mulps %xmm14, %xmm15")
            if base == "vopmsub":
                self.out(f"movaps {self.vf('$ACC')}, %xmm14", "subps %xmm15, %xmm14", "movaps %xmm14, %xmm15")
            self.put("%xmm15", args[0], "xyz")
        elif base.startswith("vftoi"):
            self.out(f"movaps {self.vf(args[1])}, %xmm15", f"mulps ps2_scale_{base[5:]}, %xmm15", "cvttps2dq %xmm15, %xmm15")
            self.put("%xmm15", args[0], mask)
        elif base.startswith("vitof"):
            self.out(f"cvtdq2ps {self.vf(args[1])}, %xmm15", f"mulps ps2_part_{base[5:]}, %xmm15")
            self.put("%xmm15", args[0], mask)
        elif base in ("vdiv", "vsqrt", "vrsqrt"):
            self.lane(args[-1], "%xmm14")
            if base == "vdiv":
                self.lane(args[1], "%xmm15")
                self.quotient()
                return
            self.out("andps ee_magnitude, %xmm14", "sqrtss %xmm14, %xmm14")
            if base == "vsqrt":
                self.out(f"movss %xmm14, {CONTEXT['q']}(%r13)")
            else:
                self.lane(args[1], "%xmm15")
                self.quotient()
        elif base == "vclipw":
            # Six flags, x+ x- y+ y- z+ z-, moved in behind the earlier ones.
            self.lane(args[1], "%xmm14")
            self.out("andps ee_magnitude, %xmm14", f"movaps {self.vf(args[0])}, %xmm15", f"movl {CONTEXT['clip']}(%r13), %r14d",
                     "shll $6, %r14d", "andl $0xFFFFFF, %r14d")
            for lane in range(3):
                self.out(f"pshufd ${lane * 0x55}, %xmm15, %xmm13", "comiss %xmm14, %xmm13", "jbe 771f", f"orl ${1 << 2 * lane}, %r14d", "771:",
                         "xorps ee_sign, %xmm13", "comiss %xmm14, %xmm13", "jbe 771f", f"orl ${2 << 2 * lane}, %r14d", "771:")
            self.out(f"movl %r14d, {CONTEXT['clip']}(%r13)")
        elif base == "vrinit":
            self.lane(args[1], "%xmm15")
            self.out("andps ps2_random_bits, %xmm15", "orps ps2_one, %xmm15", f"movq {FRAME['vu0_random']}(%r15), %r14", "movss %xmm15, (%r14)")
        elif base == "vrnext":
            self.out(f"movq {FRAME['vu0_random']}(%r15), %r14", "push %rax", "push %rcx", "movl (%r14), %eax", "movl %eax, %ecx", "shrl $18, %ecx",
                     "xorl %eax, %ecx", "shrl $4, %ecx", "andl $1, %ecx", "leal (%ecx,%eax,2), %eax", "andl $0x7FFFFF, %eax",
                     "orl $0x3F800000, %eax", "movl %eax, (%r14)", "pop %rcx", "pop %rax", "movss (%r14), %xmm15", "shufps $0, %xmm15, %xmm15")
            self.put("%xmm15", args[0], mask)
        elif base in ("pextlw", "pextuw", "pcpyld", "pcpyud"):
            low, high = (args[2], args[1]) if base != "pcpyud" else (args[1], args[2])
            for a, x in ((low, "%xmm15"), (high, "%xmm14")):
                self.out("xorps %s, %s" % (x, x) if a == "$0" else f"movups {self.gpr(a[1:])}, {x}")
            self.out({"pextlw": "punpckldq", "pextuw": "punpckhdq", "pcpyld": "punpcklqdq", "pcpyud": "punpckhqdq"}[base] + " %xmm14, %xmm15",
                     f"movups %xmm15, {self.gpr(args[0][1:])}")
        elif base == "mtc1":
            if args[0] == "$0":
                self.out("xorps %xmm15, %xmm15")
            else:
                self.load(args[0])
                self.out("movd %r14d, %xmm15")
            self.f_put("%xmm15", args[1])
        elif base == "mfc1":
            self.f_get(args[1], "%xmm15")
            self.out("movd %xmm15, %r14d", "movslq %r14d, %r14")
            self.store(args[0])
        elif op in ("add.s", "sub.s", "div.s"):
            self.f_get(args[1], "%xmm11")
            source = args[2] if args[2].startswith("%xmm") else self.f(args[2])
            self.out(f'EE_DIV "{source}", %xmm11' if op == "div.s" else f'EE_ALIGN {op[:3]}ss "{source}", %xmm11')
            self.f_put("%xmm11", args[0])
        elif op in ("neg.s", "mov.s"):
            self.f_get(args[1], "%xmm15")
            if op == "neg.s":
                self.out("xorps ee_sign, %xmm15")
            self.f_put("%xmm15", args[0])
        elif op == "c.lt.s":
            self.f_get(args[0], "%xmm15")
            self.f_get(args[1], "%xmm14")
            self.out("comiss %xmm15, %xmm14", f"seta {FRAME['condition']}(%r15)")
        elif base in ("addi", "addiu", "andi", "ori", "sll", "dsll", "lui", "li", "move", "la", "lw", "sw", "lwc1"):
            self.plain(base, args)
        elif base == "jal" and args == ["Vu0_SinCos"]:
            # The angle is the function's first float argument, which is still in its register.
            self.out(f"movss %xmm0, {CONTEXT['f'] + 48}(%r13)", *(f"push %{r}" for r in ("rax", "rcx", "rdx", "rsi", "rdi", "r8", "r9", "r10", "r11")),
                     "call Vu0_SinCos", *(f"pop %{r}" for r in ("r11", "r10", "r9", "r8", "rdi", "rsi", "rdx", "rcx", "rax")),
                     f"movq {FRAME['context']}(%r15), %r13")
        else:
            raise Unknown(line)

    def plain(self, op, args):
        if op == "lwc1":
            m = re.match(r"%gp_rel\((\w+)\)\(\$28\)$", args[1])
            if not m:
                raise Unknown(args[1])
            self.out(f"movss {m[1]}, %xmm15")
            self.f_put("%xmm15", args[0])
            return
        if op in ("lw", "sw"):
            memory = self.address(args[1])
            if op == "lw":
                self.out(f"movslq {memory}, %r14")
                self.store(args[0])
            else:
                self.out("push %rax", f"movl {self.gpr(args[0][1:])}, %eax", f"movl %eax, {memory}", "pop %rax")
            return
        if op == "la":
            m = re.match(r"(\w+)(?:\((\$\w+)\))?$", args[1])
            self.load(m[2] or "$0")
            self.out(f"addl ${m[1]}, %r14d", "movslq %r14d, %r14")
        elif op in ("li", "lui"):
            value = int(args[1], 0) << (16 if op == "lui" else 0)
            self.out(f"movl ${value}, %r14d", "movslq %r14d, %r14")
        elif op == "move":
            self.load(args[1])
        else:
            self.load(args[1])
            value = int(args[2], 0)
            self.out({"addi": f"addl ${value}, %r14d", "addiu": f"addl ${value}, %r14d", "andi": f"andl ${value}, %r14d",
                      "ori": f"orq ${value}, %r14", "sll": f"shll ${value}, %r14d", "dsll": f"shlq ${value}, %r14"}[op])
            if op in ("addi", "addiu", "sll"):
                self.out("movslq %r14d, %r14")
        self.store(args[0])

    def block(self, text):
        """One asm statement."""
        lines = [x.strip() for x in re.split(r"[\n;]", re.sub(r"(?s)/\*.*?\*/|\t", " ", text))]
        lines = [x for x in lines if x and not x.startswith("#")]
        # Labels stand alone.
        split = []
        for x in lines:
            m = re.match(r"(\w+):\s*(.*)$", x)
            split += [m[1] + ":", m[2]] if m and m[2] else [x]
        reads = [n for n, x in enumerate(split) if x.startswith("cfc2") and "$vi16" in x]
        self.out(f"movq {FRAME['context']}(%r15), %r13")
        at = 0
        while at < len(split):
            x = split[at]
            # The status flags are kept only from where a block clears them to where it reads them, as the runtime does.
            self.flags = any("$vi16" in y for y in split[:at]) and any(n > at for n in reads)
            at += 1
            if x in (".set noreorder", ".set reorder"):
                self.noreorder = x == ".set noreorder"
            elif x.startswith(".set") or x.startswith((".align", ".globl")):
                continue
            elif x.startswith(".word"):
                value = int(x.split()[1], 0)
                if value not in WORDS:
                    raise Unknown(x)
                self.one(WORDS[value])
            elif x.endswith(":"):
                self.lines.append(x)
            elif re.match(r"(b|j|beq|bne|beqz|bnez|bc1f|bc1t)\s", x):
                op, rest = x.split(None, 1)
                args = [a.strip() for a in rest.split(",")]
                jump = "jmp"
                if op in ("beq", "bne", "beqz", "bnez"):
                    self.load(args[0])
                    other = args[1] if len(args) == 3 else "$0"
                    if other == "$0":
                        self.out("testl %r14d, %r14d")
                    elif other.startswith("$"):
                        self.out(f"cmpl {self.gpr(other[1:])}, %r14d")
                    else:
                        self.out(f"cmpl {GENERAL[other]}, %r14d")
                    self.out(f"set{'e' if op.startswith('beq') else 'ne'} {FRAME['condition'] + 1}(%r15)")
                    jump = f"cmpb $0, {FRAME['condition'] + 1}(%r15)"
                elif op in ("bc1f", "bc1t"):
                    self.out(f"movb {FRAME['condition']}(%r15), %r14b", f"movb %r14b, {FRAME['condition'] + 1}(%r15)")
                    jump = f"cmpb $0, {FRAME['condition'] + 1}(%r15)"
                if self.noreorder:  # The instruction behind a branch runs before it jumps.
                    self.one(split[at])
                    at += 1
                if jump != "jmp":
                    self.out(jump)
                    jump = "je" if op == "bc1f" else "jne"
                self.out(f"{jump} {args[-1]}")
            else:
                self.one(x)


CONSTANTS = """
.section .rodata
.balign 16
.globl ps2_scale_0, ps2_scale_4, ps2_scale_12, ps2_part_0, ps2_part_4, ps2_part_12, ps2_random_bits, ps2_one
ps2_scale_0: .float 1, 1, 1, 1
ps2_scale_4: .float 16, 16, 16, 16
ps2_scale_12: .float 4096, 4096, 4096, 4096
ps2_part_0: .float 1, 1, 1, 1
ps2_part_4: .float 0.0625, 0.0625, 0.0625, 0.0625
ps2_part_12: .float 0.000244140625, 0.000244140625, 0.000244140625, 0.000244140625
ps2_random_bits: .long 0x7FFFFF, 0x7FFFFF, 0x7FFFFF, 0x7FFFFF
ps2_one: .float 1, 1, 1, 1
.text
"""


def translate(text):
    """GCC's assembly with its asm statements translated, and the functions with something that is not known."""
    out, problems, function = [], {}, ""
    pieces = re.split(r"(?ms)^#APP\n(.*?)^#NO_APP\n", text)
    for n, piece in enumerate(pieces):
        if n % 2 == 0:
            out.append(piece)
            names = re.findall(r"(?m)^(\w+):$", piece)
            function = names[-1] if names else function
            continue
        code = re.sub(r"(?m)^# .*\n?", "", piece)
        if re.search(r"(?m)^\s*\.section|^\s*\.globl|^\w+: \.word", code):  # Data beside the functions.
            out.append(re.sub(r"\.word\b", ".long", code) + "\n")
            continue
        translator = Translator()
        try:
            translator.block(code)
            out.append("\n".join(translator.lines) + "\n")
        except (Unknown, KeyError, ValueError, TypeError) as e:
            problems.setdefault(function, str(e))
            out.append("\tud2\n")
    return "".join(out), problems
