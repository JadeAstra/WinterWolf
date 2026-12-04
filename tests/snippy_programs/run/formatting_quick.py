# The Snippy speed plan's part 7: a constant % format taken apart by the translator, a constant
# f-string spec taken apart once, ints written without a BigInt. The edges of each, against
# CPython: every kind of value, the ways that fall back, and their errors.


def show(label, f):
    try:
        print(label, repr(f()))
    except Exception as e:
        print(label, type(e).__name__, e)


class S:
    def __str__(self):
        return "S!"

    def __repr__(self):
        return "S?"


class MyStr(str):
    def __str__(self):
        return "mystr"


class MyInt(int):
    def __str__(self):
        return "myint"

    def __format__(self, spec):
        return "fmt[" + spec + "]"


class RMod:
    def __repr__(self):
        return "RMod()"

    def __rmod__(self, other):
        return "rmod(" + other + ")"


class RStr(str):
    def __rmod__(self, other):
        return "rstr(" + other + ")"


class Fmt:
    def __repr__(self):
        return "Fmt()"

    def __format__(self, spec):
        return "<" + spec + ">"


big = 2 ** 70
values = [0, 7, -7, 2 ** 63 - 1, -2 ** 63, big, -big, True, False, 1.5, -0.0, None, "ab", "", (), (1,), (1, 2),
          [1, 2], {"a": 1}, S(), MyStr("q"), MyInt(5), b"by"]

print("-- % with one conversion")
for v in values:
    show("s", lambda: "w%s." % v)
    show("d", lambda: "w%d." % v)
    show("i", lambda: "%i" % v)
show("rmod", lambda: "x%s" % RMod())
from collections import namedtuple
Pair = namedtuple("Pair", "a b")


class Tup(tuple):
    pass


show("named tuple", lambda: "%d-%s" % Pair(1, "x"))
show("named tuple, one", lambda: "%s" % Pair(1, "x"))
show("tuple subclass", lambda: "%s|%s" % Tup((3, 4)))
show("tuple subclass empty", lambda: "abc" % Tup())
show("str subclass rmod", lambda: "x%s" % RStr("y"))
show("str subclass in a tuple", lambda: "x%s" % (RStr("y"),))
show("str subclass, nothing converted", lambda: "abc" % MyStr("q"))
show("percent only", lambda: "%d%%" % 5)
show("no conversion", lambda: "abc" % 5)
show("no conversion, empty tuple", lambda: "abc" % ())
show("lone percent", lambda: "abc%" % 5)
show("dict for %s", lambda: "%s" % {"k": 1})
show("bytes left", lambda: b"%d" % 5)

print("-- % with a tuple written out")
show("two", lambda: "%s-%d" % ("a", 3))
show("two typed wrong", lambda: "%s-%d" % ("a", "b"))
show("too few", lambda: "%s-%d" % ("a",))
show("too many", lambda: "%s" % ("a", "b"))
show("starred", lambda: "%s-%s" % (*[1, 2],))
show("one in a tuple", lambda: "%s" % (5,))
show("a tuple in a tuple", lambda: "%s" % ((1, 2),))
show("three", lambda: "%s%s%s" % (1, "", -2))
show("escapes", lambda: "$%s\\n\"{}%%\t%d" % ("$x", 1))
t1 = (9,)
t2 = (8, 9)
show("tuple held", lambda: "%s" % t1)
show("tuple held, two", lambda: "%s %s" % t2)
show("tuple held, one of two", lambda: "%s" % t2)
order = []


def note(x):
    order.append(x)
    return x


show("order", lambda: "%s %d %s" % (note("a"), note(2), note(None)))
print(order)
print("-- % not taken apart")
show("width", lambda: "%5d|%-5s|" % (42, "ab"))
show("key", lambda: "%(a)s" % {"a": 1})
show("float", lambda: "%.3f %e %g" % (1.0 / 3, 12345.678, 0.0001))
show("repr", lambda: "%r %a" % ("é", "é"))
show("hex", lambda: "%x %X %#o" % (255, 255, 8))


def typed_percent():
    out = []
    for i in range(-3, 4):
        x = i * 0.5
        n = i * i
        out.append("%d:%s:%s:%d" % (i, n, x, x))
        out.append("n=%d" % n)
    return out


print(typed_percent())

print("-- f-strings with a constant spec")
specs = [">6", "<6", "^7", "=+8", "*^9", "06", "+", " ", ",", "_", "x", "#x", "X", "#o", "b", "#b", "c", "d", "n",
         ".2f", "10.3f", "+.1f", "e", ".3e", "g", ".4g", "%", ".1%", "z.1f", "#.0f", ",.2f", "08.2f", "s", ".2", "10",
         ".2s", "=6", "z", "#", "0", "-^5"]
for v in [0, 42, -42, 255, 2 ** 63 - 1, -2 ** 63, big, True, 3.14159, -0.0, -0.001, float("nan"), float("inf"),
          -float("inf"), 1e300, 123456.789, "hey", None, Fmt(), MyInt(3), S()]:
    row = []
    for s in specs:
        try:
            row.append(format(v, s))
        except Exception as e:
            row.append(type(e).__name__)
    print(repr(v), row)
for v in [42, 3.5, "s", True, big, Fmt(), MyInt(2), None]:
    show("f >6", lambda: f"[{v:>6}]")
    show("f .2f", lambda: f"[{v:.2f}]")
    show("f x", lambda: f"[{v:#x}]")
    show("f !r >8", lambda: f"[{v!r:>8}]")
    show("f !s ^8", lambda: f"[{v!s:^8}]")
    show("f !a", lambda: f"[{v!a:5}]")
    show("f bad spec", lambda: f"[{v:abc}]")
    show("f precision on int", lambda: f"[{v:.2d}]")
w = 7
show("f nested spec", lambda: f"[{42:>{w}}]")
show("f nested spec 2", lambda: f"[{3.14159:{w}.{2}f}]")
show("f two fields", lambda: f"{1}{'a'}{2.5:.1f}{None}")
show("f escapes", lambda: f"$x {{}} \\ \" {1:>3}$")
show("f debug", lambda: f"{w=} {w=:>4} {w=!r}")
show("f only text", lambda: f"plain")
show("f one field", lambda: f"{w:03}")
show("f large width", lambda: f"{1:>40}|")
show("f huge width", lambda: f"{1:>9999999999999999999}")
show("f empty spec", lambda: f"{w:}")


def typed_fields():
    out = []
    total = 0
    for i in range(-2, 3):
        total += i * 1000
        x = i * 0.25
        out.append(f"{i}|{i!r}|{i:>4}|{i:+}|{x}|{x:.3f}|{total:,}|{i=}")
    return out


print(typed_fields())


def wide():
    s = 0
    for i in range(70):
        s = s * 3 + i
    return f"{s} {s:>10} %d" % 1 + " %d" % s


print(wide())
