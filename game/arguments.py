"""The order in which a call's arguments are evaluated: left to right, as the PS2's compiler does.

C leaves it open, and the PC's compiler goes from right to left: f(rand(), rand()) would swap the two numbers. Where
at least two arguments do something, order() has them evaluated into variables of their own first."""
import re

TOKEN = re.compile(r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|[A-Za-z_]\w*|(?:0[xX][\da-fA-F.]+(?:[pP][-+]?\d+)?|\.?\d(?:[eE][-+]?\d|[\w.])*)\w*'
                   r'|->|\+\+|--|<<=|>>=|[-+*/%&|^]=|[=!<>]=|&&|\|\||<<|>>|#[^\n]*|\s+|.', re.S)
NOT_CALLED = set("if while for switch return sizeof do else case goto __attribute__ __asm__ asm volatile const __alignof__ __typeof__ "
                 "struct union enum void int char short long float double signed unsigned".split())
SETS = set("= += -= *= /= %= &= |= ^= <<= >>= ++ --".split())


def solid(tokens, at, step):
    at += step
    while 0 <= at < len(tokens) and (tokens[at].isspace() or tokens[at].startswith("#")):
        at += step
    return at


def closing(tokens, at):
    depth = 0
    for i in range(at, len(tokens)):
        depth += (tokens[i] in "([{") - (tokens[i] in ")]}")
        if not depth:
            return i
    raise ValueError("unbalanced")


def opening(tokens, at):
    depth = 0
    for i in range(at, -1, -1):
        depth += (tokens[i] in ")]}") - (tokens[i] in "([{")
        if not depth:
            return i
    raise ValueError("unbalanced")


def callee(tokens, paren):
    """Where the expression begins that the parenthesis at `paren` calls; None when it is no call."""
    at = solid(tokens, paren, -1)
    if at < 0 or not (re.match(r"[A-Za-z_]", tokens[at]) or tokens[at] in (")", "]")) or tokens[at] in NOT_CALLED:
        return None
    if tokens[at] == ")":  # (*f)(x) and ((type)f)(x) are calls; (type)(x), if (a) (b) are not.
        start = opening(tokens, at)
        inside = [t for t in tokens[start + 1:at] if not t.isspace()]
        before = solid(tokens, start, -1)
        if inside[:1] not in (["*"], ["("]) or (before >= 0 and re.match(r"[A-Za-z_]", tokens[before])):
            return None
        return start
    while True:
        if tokens[at] == "]":
            at = solid(tokens, opening(tokens, at), -1)
            continue
        if tokens[at] == ")":
            at = opening(tokens, at)
        before = solid(tokens, at, -1)
        if before >= 0 and tokens[before] in (".", "->"):
            at = solid(tokens, before, -1)
            continue
        if before >= 0 and re.match(r"[A-Za-z_]", tokens[before]) and tokens[before] not in ("return", "else", "case", "do"):
            return None  # A declaration.
        return at


def acts(tokens):
    """Whether an expression calls or sets something."""
    return any(t in SETS or (t == "(" and callee(tokens, i) is not None) for i, t in enumerate(tokens))


def order(text, count=[0]):
    tokens, out, depth, at = TOKEN.findall(text), [], 0, 0
    begun = len(tokens)

    def expression(tokens):
        """The same with every call inside put in order."""
        done, i = [], 0
        while i < len(tokens):
            if tokens[i] != "(":
                done.append(tokens[i])
                i += 1
                continue
            end = closing(tokens, i)
            inner = tokens[i + 1:end]
            start = callee(done + ["("], len(done))
            if start is None:
                done += ["(", *expression(inner), ")"]
                i = end + 1
                continue
            arguments, now, level = [], [], 0
            for t in inner:
                level += (t in "([{") - (t in ")]}")
                if t == "," and not level:
                    arguments.append(now)
                    now = []
                else:
                    now.append(t)
            arguments.append(now)
            acting = [n for n, a in enumerate(arguments) if acts(a)]
            arguments = [expression(a) for a in arguments]
            if len(acting) > 1:
                count[0] += 1
                places = []
                for n in range(acting[-1] + 1):
                    if re.fullmatch(r"\s*-?\s*[\d.][\w.+-]*\s*|\s*\".*\"\s*", "".join(arguments[n]), re.S):
                        continue
                    name = f"in_order_{count[0]}_{n}"
                    places.append(f"__auto_type {name} = {''.join(arguments[n]).strip()}; ")
                    arguments[n] = [name]
                function = "".join(done[start:])
                done[start:] = ["({ " + "".join(places) + function + "(" + ", ".join("".join(a).strip() for a in arguments) + "); })"]
            else:
                done += ["(", ",".join("".join(a) for a in arguments), ")"]
            i = end + 1
        return done

    while at < len(tokens):  # Function bodies only.
        if tokens[at] == "{" and tokens[solid(tokens, at, -1)] == ")":
            end = closing(tokens, at)
            out += expression(tokens[at:end + 1])
            at = end + 1
        else:
            out.append(tokens[at])
            at += 1
    return "".join(out)
