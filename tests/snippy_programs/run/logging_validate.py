# logging.Formatter's validation of its format string in each style, on format strings made at
# random (a fixed seed) from pieces that make fields, specs, conversions and their mistakes; each
# line the string and what Formatter made of it (whether it uses the time) or its error.
import logging
import random

rng = random.Random(20261210)
c = rng.choice

def percent():
    s = c(["", "x", "%%", "é", "%", "("])
    s += "%(" + c(["a", "b_1", "asctime", "", "a.b", "é", "a b", "message"]) + c([")", ")", ")", "", "))"])
    s += "".join(c("#0- +") for i in range(rng.randint(0, 2)))
    s += c(["", "", "5", "12", "*", "x"])
    s += c(["", "", ".", ".3", ".*", ".x"])
    s += c(list("diouxXeEfFgGcrsa%") + ["q", "l", "", "S", "i", "ld"])
    return s + c(["", "", " %(b)s", "%", "%(", " x"])

def brace():
    spec = c(["", "", ">", "<", "x>", "^", "=", "é<", "\n>", "<<", "{>"]) + c(["", "", "+", "-", " ", "+-"]) + c(["", "", "", "z"])
    spec += c(["", "", "#", "##"]) + c(["", "", "0", "00"]) + c(["", "5", "10", "{w}", "{}", "{w.x}", "1_0"])
    spec += c(["", "", ",", "_", ",_"]) + c(["", "", ".2", ".", ".{p}", ".{}"]) + c(["", "", "d", "f", "s", "x", "%", "i", "r", "dd", "Z", "E"])
    s = c(["", "", "x", "{{", "}}", "}", "{"]) + "{" + c(["a", "0", "", "a.b", "a[0]", "a[]", "a.", "é", "a b", "1a", "asctime", "a[x][y]", "a..b", "{", "a[0].b"])
    s += c(["", "", "", "!r", "!s", "!a", "!x", "!", "!rr", "!R"])
    s += c(["", "", ":" + spec, ":" + spec, ":"])
    return s + c(["}", "}", "}", "", "}}"]) + c(["", "", " {b}", "{", "}", " x"])

def dollar():
    pieces = ["$", "{", "}", "a", "_", "1", "é", " ", ".", "$$", "${a}", "$a", "asctime", "${asctime}", "x", "A"]
    return "".join(c(pieces) for i in range(rng.randint(1, 7)))

for style, make in [("%", percent), ("{", brace), ("$", dollar)]:
    seen = set()
    while len(seen) < 450:
        fmt = make()
        if fmt in seen:
            continue
        seen.add(fmt)
        try:
            f = logging.Formatter(fmt, style=style)
            print(style, repr(fmt), "ok", f.usesTime())
        except ValueError as e:
            print(style, repr(fmt), "ValueError:", e)
