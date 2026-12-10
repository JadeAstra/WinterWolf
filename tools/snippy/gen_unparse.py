# Writes a program of random expressions, for checking Snippy's pyUnparse against ast.unparse
# (tools/snippy/unparse.py writes what CPython makes of each). Every kind of expression, nested
# at random, with parentheses put in at random where they change nothing, so that the writer
# must work out which ones are needed. Only those CPython compiles are kept.
#
#   python3.14 gen_unparse.py <count> <seed> > corpus.py
import sys, warnings

warnings.simplefilter("ignore")
seed = int(sys.argv[2])

def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n

def pick(xs):
    return xs[draw(len(xs))]

NAMES = ["a", "b", "x", "y", "self", "_", "λ", "f", "g"]
NUMBERS = ["0", "1", "42", "10**3", "0x1F", "0o17", "0b101", "1_000_000", "123456789012345678901234567890",
           "1.5", ".5", "5.", "1e10", "1e-7", "1.5e300", "1e400", "1_0.2_5", "0.1", "2j", "1.5j", "1e400j",
           "0j", "3.14159", "1e16", "1e15", "12345678901234567.0", "0e0", "0xdead_beef"]
STRINGS = ["'a'", '"b"', "''", "'it\\'s'", '"say \\"hi\\""', "'both \\' and \"'", "'\\n\\t\\r'", "'\\x00\\x7f\\x80'",
           "'é ü 中'", "'\\u200b'", "'\\U0001F600'", "'\\\\'", "r'raw\\d'", "b'bytes'", "b'\\xff\\x00'", "rb'\\d'",
           "'''tri\nple'''", '"""x"y"""', "'a' 'b'", "'a' \"b'\"", "b'a' b'b'", "'\\N{BULLET}'", "'\\ud800'",
           "'\\x1b[0m'", "'\\x7f'", "'\\xa0'", "'\\u2028'", "'tab\\there'", "\"'\"", "'\"'", "'\\'\"'"]
CONSTS = ["True", "False", "None", "..."]

def atom(depth):
    k = draw(10)
    if k < 3:
        return pick(NAMES)
    if k < 5:
        return pick(NUMBERS)
    if k < 7:
        return pick(STRINGS)
    if k < 8:
        return pick(CONSTS)
    if k < 9:
        return fstring(depth)
    return "(" + expr(depth) + ")"

def spec(depth):
    k = draw(6)
    if k == 0:
        return ""
    if k == 1:
        return ":>10"
    if k == 2:
        return ":{" + expr(depth) + "}"
    if k == 3:
        return ":.{" + pick(NAMES) + "}f"
    if k == 4:
        return ":%Y-%m-%d"
    return ":" + pick(["x", "08.3f", "{w}{p}", "^{n}", "!<5", "#"])

def fstring(depth):
    quote = pick(["'", '"', "'''", '"""'])
    prefix = pick(["f", "f", "F", "rf", "fr", "t", "t", "rt", "T"])
    parts = []
    for _ in range(draw(4) + 1):
        k = draw(8)
        if k < 2:
            parts.append(pick(["text", " ", "a b", "{{", "}}", "{{x}}", "\\n", "é", "50%", "\\t", "\\\\", "\\x41"]))
        else:
            inner = expr(depth + 2) if draw(2) else pick(NAMES)
            # Quotes inside a field: any, since 3.12.
            if draw(6) == 0:
                inner = pick(["'q'", '"q"', "f'{x}'", "a['k']", '"\\n"'])
            if inner.lstrip().startswith("{"):
                inner = " " + inner
            debug = "=" if draw(6) == 0 else ""
            conv = pick(["", "", "", "!r", "!s", "!a"])
            parts.append("{" + inner + debug + conv + spec(depth + 2) + "}")
    body = "".join(parts)
    if quote in body or (len(quote) == 1 and "\n" in body) or body.endswith(quote[0]):
        quote = '"""' if '"""' not in body and not body.endswith('"') else "'''"
    if "r" in prefix.lower() and "\\" in body:
        prefix = prefix.replace("r", "").replace("R", "")
    return prefix + quote + body + quote

def args(depth):
    out = []
    for _ in range(draw(4)):
        k = draw(8)
        if k < 4:
            out.append(expr(depth + 1))
        elif k == 4:
            out.append("*" + unary(depth + 1))
        elif k == 5:
            out.append(pick(["k", "key", "n"]) + "=" + expr(depth + 1))
        elif k == 6:
            out.append("**" + unary(depth + 1))
        else:
            out.append(expr(depth + 1) + " for " + pick(NAMES) + " in " + pick(NAMES))
    return ", ".join(out)

def params():
    k = draw(10)
    choices = ["", "x", "x, y", "x=1", "x, y=2", "*args", "*, k", "*, k=1", "**kw", "x, /", "x, /, y",
               "x=(1, 2), *a, k, **kw", "a, b=lambda: 0, *c, d=None, **e", "*a, k=1", "x, /, *, y"]
    return pick(choices)

def comp(depth):
    out = []
    for i in range(draw(2) + 1):
        target = pick(["x", "(x, y)", "x, y", "[a, b]", "x.y", "a[0]", "*x, y"])
        if target == "*x, y" and draw(2):
            target = "x"
        out.append(pick([" for ", " for ", " async for "]) + target + " in " + orexpr(depth + 1))
        for _ in range(draw(3) if draw(2) else 0):
            out.append(" if " + orexpr(depth + 1))
    return "".join(out)

def primary(depth):
    if depth > 6:
        return atom(depth + 3)
    k = draw(14)
    base = atom(depth + 1)
    if k < 4:
        return base
    if k < 6:
        return primary(depth + 1) + "." + pick(["y", "real", "__class__", "λ"])
    if k < 8:
        return primary(depth + 1) + "(" + args(depth) + ")"
    if k < 10:
        sl = pick(["0", "i", "a:b", ":", "::2", "a:b:c", ":-1", "a, b", "a:b, c", "()", "a,", "*a", "*a, b", "..., 0",
                   "x := 1", "(x := 1)", "(a, b)", "lambda: 0", "a if b else c", "yield"])
        if sl == "yield":
            sl = "0"
        if draw(3) == 0:
            sl = expr(depth + 1)
        return primary(depth + 1) + "[" + sl + "]"
    if k < 11:
        return "[" + ", ".join(expr(depth + 1) for _ in range(draw(4))) + pick(["", ","]) * (draw(3) == 0) + "]"
    if k < 12:
        n = draw(4)
        items = [pick(["", "*"]) * (draw(4) == 0) + expr(depth + 1) for _ in range(n)]
        if n == 1:
            return "(" + items[0] + ",)"
        return "(" + ", ".join(items) + ")"
    if k < 13:
        items = []
        for _ in range(draw(4)):
            if draw(4) == 0:
                items.append("**" + orexpr(depth + 1))
            else:
                items.append(expr(depth + 1) + ": " + expr(depth + 1))
        return "{" + ", ".join(items) + "}"
    kind = draw(5)
    elt = expr(depth + 1)
    if kind == 0:
        return "[" + elt + comp(depth) + "]"
    if kind == 1:
        return "{" + elt + comp(depth) + "}"
    if kind == 2:
        return "{" + expr(depth + 1) + ": " + elt + comp(depth) + "}"
    if kind == 3:
        return "(" + elt + comp(depth) + ")"
    return "{" + ", ".join(expr(depth + 1) for _ in range(draw(3) + 1)) + "}"

def power(depth):
    base = primary(depth)
    if draw(8) == 0:
        base = "await " + base
    if draw(5) == 0:
        return base + " ** " + unary(depth + 1)
    return base

def unary(depth):
    k = draw(10)
    if k < 2:
        return pick(["-", "+", "~", "- -", "-+"]) + unary(depth + 1)
    return power(depth)

BINOPS = ["+", "-", "*", "/", "//", "%", "@", "<<", ">>", "&", "^", "|", "**"]
CMPS = ["<", ">", "==", ">=", "<=", "!=", "in", "not in", "is", "is not"]

def arith(depth):
    if depth > 5 or draw(3) == 0:
        return unary(depth)
    return arith(depth + 1) + " " + pick(BINOPS) + " " + arith(depth + 1)

def comparison(depth):
    out = arith(depth)
    for _ in range(draw(3) if draw(3) == 0 else 0):
        out += " " + pick(CMPS) + " " + arith(depth + 1)
    return out

def notexpr(depth):
    if draw(8) == 0:
        return "not " + notexpr(depth + 1)
    return comparison(depth)

def orexpr(depth):
    if depth > 5 or draw(3) != 0:
        return notexpr(depth)
    return orexpr(depth + 1) + pick([" and ", " or "]) + orexpr(depth + 1)

def expr(depth=0):
    k = draw(20)
    if depth > 7:
        return atom(depth)
    if k == 0:
        return orexpr(depth + 1) + " if " + orexpr(depth + 1) + " else " + expr(depth + 1)
    if k == 1:
        p = params()
        return "lambda" + (" " + p if p else "") + ": " + expr(depth + 1)
    if k == 2:
        return "(" + pick(NAMES[:4]) + " := " + expr(depth + 1) + ")"
    if k == 3:
        return "(yield" + pick(["", " " + expr(depth + 1), " from " + orexpr(depth + 1)]) + ")"
    return orexpr(depth)

def statement():
    e = expr()
    k = draw(6)
    if k == 0:
        return e
    if k == 1:
        return "_ = " + pick([e, e + ", " + expr(), "*" + pick(NAMES) + ", " + e])
    if k == 2:
        return "f(" + args(0) + ")"
    if k == 3:
        return "assert " + e
    if k == 4:
        return "return " + e
    return "_ = " + e

count = int(sys.argv[1])
out = ["# Random expressions (made by gen_unparse.py, seed %d), each as ast.unparse writes it in the" % int(sys.argv[2]),
       "# .unparse file beside this one. Never run: only read."]
made = 0
tries = 0
while made < count and tries < count * 30:
    tries += 1
    s = statement()
    where = pick(["", "def g():\n    ", "async def h():\n    "])
    src = where + s.replace("\n", "\n    " if where else "\n")
    if s.startswith("return") and not where:
        continue
    try:
        compile(src, "<gen>", "exec")
    except (SyntaxError, ValueError, OverflowError, MemoryError, RecursionError):
        continue
    # Left out where ast.unparse itself fails on a part (a t-string no quote can hold).
    import ast
    # And where a t-string field's text (its str) is not its expression: CPython cuts it short at
    # the ! of a != in some fields.
    try:
        cut = False
        for node in ast.walk(ast.parse(src)):
            if isinstance(node, ast.expr):
                ast.unparse(node)
            if isinstance(node, ast.Interpolation):
                if ast.dump(ast.parse(node.str.strip(), mode="eval").body) != ast.dump(node.value):
                    cut = True
        if cut:
            continue
    except Exception:
        continue
    out.append(src)
    made += 1
print("\n".join(out))
