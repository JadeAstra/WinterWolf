# Random annotations (a fixed seed), each the one annotation of a class made by exec, written out
# by annotationlib's STRING and FORWARDREF formats: names defined and not, constants, operators of
# every precedence, calls, subscripts, slices, attributes, displays and starred items, so that the
# text of each operation and its parentheses are checked widely.
import random
import re
from annotationlib import Format, ForwardRef, get_annotations

F, S = Format.FORWARDREF, Format.STRING
rng = random.Random(649)
NAMES = ["int", "str", "list", "dict", "tuple", "Undef", "Missing", "A", "B", "X"]
CONSTS = ["0", "1", "-2", "3.5", "1e300 * 1e300", "'s'", "b'b'", "None", "True", "...", "2j", "10 ** 30", "()"]
BIN = ["+", "-", "*", "/", "//", "%", "**", "@", "<<", ">>", "&", "|", "^"]
CMP = ["<", ">", "==", "!=", "<=", ">="]
UN = ["-", "+", "~"]


def expr(depth):
    if depth <= 0 or rng.random() < 0.2:
        return rng.choice(NAMES) if rng.random() < 0.75 else rng.choice(CONSTS)
    k = rng.randrange(13)
    d = depth - 1
    if k == 0:
        return expr(d) + " " + rng.choice(BIN) + " " + expr(d)
    if k == 1:
        return "(" + expr(d) + " " + rng.choice(BIN) + " " + expr(d) + ")"
    if k == 2:
        return rng.choice(UN) + expr(d)
    if k == 3:
        return expr(d) + " " + rng.choice(CMP) + " " + expr(d)
    if k == 4:
        return rng.choice(NAMES) + "." + rng.choice(["a", "b", "real", "mro"])
    if k == 5:
        return rng.choice(NAMES) + "[" + ", ".join(expr(d) for i in range(rng.randrange(1, 4))) + "]"
    if k == 6:
        return rng.choice(NAMES) + "(" + ", ".join(expr(d) for i in range(rng.randrange(0, 3))) + (", k=" + expr(d) if rng.random() < 0.3 else "") + ")"
    if k == 7:
        lo = expr(d) if rng.random() < 0.6 else ""
        hi = expr(d) if rng.random() < 0.6 else ""
        st = (":" + expr(d)) if rng.random() < 0.3 else ""
        return rng.choice(NAMES) + "[" + lo + ":" + hi + st + "]"
    if k == 8:
        return "[" + ", ".join(expr(d) for i in range(rng.randrange(0, 3))) + "]"
    if k == 9:
        return "(" + ", ".join(expr(d) for i in range(rng.randrange(2, 4))) + ")"
    if k == 10:
        return rng.choice(NAMES) + "[*" + rng.choice(NAMES) + "]"
    if k == 11:
        return "(" + expr(d) + ")"
    return rng.choice(NAMES) + "[" + expr(d) + "][" + expr(d) + "]"


def show(v):
    if isinstance(v, ForwardRef):
        return "FR(" + v.__forward_arg__ + (", " + str(v.__extra_names__) if v.__extra_names__ else "") + ")"
    return re.sub(r" at 0x[0-9a-f]+", "", repr(v))


seen = 0
for i in range(420):
    e = expr(rng.randrange(1, 5))
    # Left out: what turns on more than annotations (int and str subscripted, int.real, the repr
    # of a bound builtin method, bytes in an operation with an object, str() and dict() given
    # arguments).
    if re.search(r"\b(int|str)\[|\.real|\.mro|b'b' [-+*/%@<>&|^]|\b(str|dict)\([^)]", e):
        continue
    src = "class C:\n    X = 7\n    q: " + e + "\n"
    ns = {}
    try:
        exec(src, ns)
    except SyntaxError:
        continue
    out = []
    for fmt in (S, F):
        try:
            out.append(show(get_annotations(ns["C"], format=fmt)["q"]))
        except Exception as ex:
            out.append("! " + type(ex).__name__)
    print(e, "=>", " | ".join(out))
