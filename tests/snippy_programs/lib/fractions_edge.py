# fractions.Fraction's edges, checked against CPython 3.14: construction from every kind of value
# and its errors, the string forms, arithmetic with each type, pow, rounding, conversions,
# comparisons, hashes, format specs, limit_denominator, subclasses, copies and the classmethods.
import copy
import math
import operator
from decimal import Decimal as D
from fractions import Fraction as F


def show(label, f):
    try:
        r = f()
        print(label, "->", type(r).__name__, repr(r))
    except Exception as e:
        print(label, "->", type(e).__name__ + ":", e)


print("== construction")
show("F()", lambda: F())
show("F(7)", lambda: F(7))
show("F(-7, 21)", lambda: F(-7, 21))
show("F(7, -21)", lambda: F(7, -21))
show("F(0, -5)", lambda: F(0, -5))
show("F(True)", lambda: F(True))
show("F(True, 2)", lambda: F(True, 2))
show("F(3, True)", lambda: F(3, True))
show("F(10**30, 10**28)", lambda: F(10**30, 10**28))
show("F(F(1, 7), 5)", lambda: F(F(1, 7), 5))
show("F(5, F(1, 7))", lambda: F(5, F(1, 7)))
show("F(F(1, 7), F(2, 3))", lambda: F(F(1, 7), F(2, 3)))
show("F(1, 0)", lambda: F(1, 0))
show("F(0, 0)", lambda: F(0, 0))
show("F(F(1, 2), 0)", lambda: F(F(1, 2), 0))
show("F(1.5, 2)", lambda: F(1.5, 2))
show("F(1, 2.0)", lambda: F(1, 2.0))
show("F('1', 2)", lambda: F("1", 2))
show("F(D(1), 2)", lambda: F(D(1), 2))
show("F(None)", lambda: F(None))
show("F([1])", lambda: F([1]))
show("F(1j)", lambda: F(1j))
show("F(1, None)", lambda: F(1, None))
show("F(numerator=3, denominator=6)", lambda: F(numerator=3, denominator=6))
show("F(denominator=6)", lambda: F(denominator=6))
show("F(1, 2, 3)", lambda: F(1, 2, 3))
show("F(x=1)", lambda: F(x=1))
for v in [0.0, -0.0, 0.5, 1.1, -2.75, 1e-300, 5e-324, 1e300, 2.0**60, math.pi, 0.1 + 0.2]:
    show("F(%r)" % v, lambda: F(v))
for v in [math.inf, -math.inf, math.nan]:
    show("F(%r)" % v, lambda: F(v))
for v in ["1.47", "-0", "0.000", "1e10", "-1E-10", "1e+3", "12_345.678_9", "1_0/2_0", "Infinity", "inf", "nan", "D(Infinity)", "sNaN"]:
    try:
        d = D(v)
    except Exception:
        continue
    show("F(D(%r))" % v, lambda: F(d))
show("F(D('-0E+5'))", lambda: F(D("-0E+5")))
show("F(D('123E-2'))", lambda: F(D("123E-2")))
show("F(D('1E+3'))", lambda: F(D("1E+3")))

print("== strings")
for s in ["3", "-3", "+3", " 3 ", "\t-3/4\n", "3/4", "-3/4", "+3/4", "03/004", "3/-4", "3 /4", "3/ 4", "3//4", "/4", "3/",
          "1.5", ".5", "5.", "-.5", "+5.", ".", "-", "", " ", "1e3", "1E3", "1e-3", "1.5e+2", "-1.5E-2", "1e", "e3", "1.e3", ".1e3",
          "1_000", "1__000", "_1000", "1000_", "1_000.5", "1.5_5", "1._5", "1e1_0", "1_0/3", "10/3_0", "1.5/2", "1/2.5", "1e3/2",
          "inf", "-inf", "nan", "Infinity", "0x10", "0b11", "1j", "1/0", "-0/5", "0/-5", "00", "0.0e0", "1 2", "١٢", "١/٢", "１/２",
          "1.0000000000000000000001", "12345678901234567890/98765432109876543210", "3\u00a0", "\u20033"]:
    show("F(%r)" % s, lambda: F(s))

print("== attributes and conversions")
x = F(-7, 3)
show("numerator", lambda: x.numerator)
show("denominator", lambda: x.denominator)
show("_numerator", lambda: x._numerator)
show("_denominator", lambda: x._denominator)
show("real", lambda: x.real)
show("imag", lambda: x.imag)
show("conjugate", lambda: x.conjugate())
show("as_integer_ratio", lambda: x.as_integer_ratio())
show("is_integer", lambda: (x.is_integer(), F(4, 2).is_integer(), F(0).is_integer()))
show("str", lambda: (str(x), str(F(5)), str(F(0)), str(F(-5, 1))))
show("repr", lambda: (repr(x), repr(F(5))))
show("int", lambda: (int(F(-7, 3)), int(F(7, 3)), int(F(-6, 3)), int(F(10**30 + 1, 3))))
show("float", lambda: (float(F(1, 3)), float(F(-2, 3)), float(F(10**400, 10**399)), float(F(1, 10**400))))
show("float huge", lambda: float(F(10**400, 3)))
show("complex", lambda: complex(F(1, 4)))
show("bool", lambda: (bool(F(0)), bool(F(1, 9)), bool(F(-1, 9))))
show("trunc floor ceil", lambda: [(math.trunc(F(n, 4)), math.floor(F(n, 4)), math.ceil(F(n, 4))) for n in [-9, -8, -7, -1, 0, 1, 7, 8, 9]])
show("index", lambda: operator.index(F(4)))
show("hex", lambda: hex(F(4)))
show("abs neg pos", lambda: (abs(F(-3, 4)), -F(3, 4), +F(-3, 4), -F(0)))

print("== round")
for v in [F(5, 2), F(7, 2), F(-5, 2), F(-7, 2), F(1, 2), F(-1, 2), F(3, 2), F(22, 7), F(-22, 7), F(10**20 + 1, 2)]:
    show("round(%s)" % v, lambda: round(v))
    for nd in [-2, -1, 0, 1, 2, 5]:
        show("round(%s, %d)" % (v, nd), lambda: round(v, nd))
show("round(F(1234567, 1000), -3)", lambda: round(F(1234567, 1000), -3))
show("round(F(1500), -3)", lambda: round(F(1500), -3))
show("round(F(2500), -3)", lambda: round(F(2500), -3))
show("round(F(1,3), None)", lambda: round(F(1, 3), None))
show("round(F(1,3), 1.5)", lambda: round(F(1, 3), 1.5))
show("round(F(1,3), '1')", lambda: round(F(1, 3), "1"))
show("F.__round__ kw", lambda: F(7, 3).__round__(ndigits=1))

print("== arithmetic")
a, b = F(3, 4), F(-5, 6)
others = [2, -3, True, 0, 10**25, 0.5, -0.0, 2.5e-310, math.inf, math.nan, 1 + 2j, -1j, F(1, 3), F(0), D("1.5"), "x", None, [1]]
for o in others:
    for name, op in [("+", operator.add), ("-", operator.sub), ("*", operator.mul), ("/", operator.truediv), ("//", operator.floordiv),
                     ("%", operator.mod), ("divmod", divmod)]:
        if name == "*" and isinstance(o, (str, list)):
            continue  # a sequence repeated: the words are the sequence's, not Fraction's
        show("%r %s %r" % (a, name, o), lambda: op(a, o))
        show("%r %s %r" % (o, name, b), lambda: op(o, b))
show("F(1,2)/F(0)", lambda: F(1, 2) / F(0))
show("F(1,2)//F(0)", lambda: F(1, 2) // F(0))
show("F(1,2)%F(0)", lambda: F(1, 2) % F(0))
show("divmod(F(1,2), F(0))", lambda: divmod(F(1, 2), F(0)))
show("F(-7,2)//2", lambda: F(-7, 2) // 2)
show("F(-7,2)%2", lambda: F(-7, 2) % 2)
show("F(7,2)%-2", lambda: F(7, 2) % -2)
show("divmod(F(-7,2), F(2,3))", lambda: divmod(F(-7, 2), F(2, 3)))
show("divmod(F(7,2), -1.5)", lambda: divmod(F(7, 2), -1.5))
show("F(7,2) % 1.5", lambda: F(7, 2) % 1.5)
show("5 % F(3,2)", lambda: 5 % F(3, 2))
show("sum", lambda: sum(F(1, n) for n in range(1, 20)))
show("in place", lambda: [(z := F(1, 3)), z.__iadd__ if hasattr(z, "__iadd__") else None])

print("== pow")
for base in [F(2, 3), F(-2, 3), F(0), F(1), F(-1), F(4, 9), F(-8, 27), F(10**10, 3)]:
    for e in [0, 1, 2, 3, -1, -2, -3, True, False, F(1, 2), F(-1, 2), F(2), F(-2), F(3, 1), F(2, 3), 0.5, -0.5, 2.0, 1j, 0.5 + 0.5j]:
        show("(%r) ** %r" % (base, e), lambda: base ** e)
for base in [2, -8, 0, 1, 2.0, -8.0, 0.0, 2j, 10**20, True, D(4)]:
    for e in [F(1, 2), F(2), F(-2), F(1, 3), F(0), F(-1, 3)]:
        show("%r ** %r" % (base, e), lambda: base ** e)
show("pow(F(2), 3, 5)", lambda: pow(F(2), 3, 5))
show("pow(F(2), F(3), 5)", lambda: pow(F(2), F(3), 5))
show("pow(2, F(3), 5)", lambda: pow(2, F(3), 5))
show("F(2)**'x'", lambda: F(2) ** "x")
show("'x'**F(2)", lambda: "x" ** F(2))
show("F(2)**D(2)", lambda: F(2) ** D(2))
show("F(1,2)**1000", lambda: F(1, 2) ** 1000 == F(1, 2**1000))
show("F(3,2)**-50", lambda: F(3, 2) ** -50)
show("F(2)**(10**30) huge float", lambda: F(2) ** 1e30)
show("F(10**400)**0.5", lambda: F(10**400) ** 0.5)
show("2.0**F(10**400)", lambda: 2.0 ** F(10**400, 3))

print("== comparisons")
vals = [F(1, 2), F(-1, 2), F(0), F(2, 1), F(10**30, 3)]
cmp_with = [0, 1, 2, -1, True, 0.5, -0.5, 0.0, 2.0, math.inf, -math.inf, math.nan, 0.5 + 0j, 0.5 + 1j, F(1, 2), D("0.5"), D("1"), D("NaN"), "x", None]
for v in vals:
    for w in cmp_with:
        res = []
        for op in [operator.eq, operator.ne, operator.lt, operator.le, operator.gt, operator.ge]:
            try:
                res.append(op(v, w))
            except Exception as e:
                res.append(type(e).__name__)
        print("cmp", repr(v), repr(w), res)
show("F < 'x' message", lambda: F(1, 2) < "x")
show("'x' >= F message", lambda: "x" >= F(1, 2))
show("sorted", lambda: sorted([F(1, 3), 0.25, 1, F(-1, 2), True, 0.3333333333333333]))
show("max min", lambda: (max(F(1, 3), 0.3333), min(F(1, 3), 0.34)))

print("== hash")
for v in [F(1, 2), F(-1, 2), F(3), F(-1), F(0), F(1, 3), F(-1, 3), F(10**30, 7), F(1, 2**61 - 1), F(2**61 - 1, 1), F(5, 2**61 - 1), F(1, 2**62), F(7, 10**20)]:
    show("hash(%r)" % v, lambda: (hash(v), hash(v) == hash(float(v)) if abs(v) < 10**300 else None))
show("dict keys", lambda: {F(1, 2): "a", 0.5: "b", F(2): "c", 2: "d"})
show("set", lambda: len({F(1, 2), 0.5, F(2, 4), D("0.5")}))

print("== format")
specs = ["", "s", "10", "<10", ">10", "^10", "*^11", "=10", "+", "-", " ", "z", "#", "0", "010", "+010", "_", ",", "10_", ",.2f",
         "f", ".0f", ".1f", ".2f", "#.0f", "+.3f", " .3f", "z.1f", "10.3f", "<10.3f", "^12.3f", "=+12.3f", "012.3f", "0=12.3f", "x<12.3f",
         ",.3f", "_.3f", ",f", ".30f", "F", ".2F",
         "e", ".0e", "#.0e", ".3e", "E", ".3E", "+.2e", "12.2e", "012.2e", ",.2e",
         "g", ".0g", ".1g", ".3g", "#.3g", "#g", ".10g", "G", ".3G", "+g", "012g", ",g", ",.10g", "_g",
         "%", ".0%", ".2%", "#.0%", "+.1%", "10.1%", ",.1%",
         "d", "n", "x", "b", "c", "r", ".2", ".2s", "10.2", "+s", "#s", "=", "z,"]
nums = [F(1, 3), F(-2, 3), F(0), F(-0), F(5), F(-5), F(1234567, 8), F(-1, 1000000), F(10**20, 3), F(1, 8), F(5, 2), F(-1, 200),
        F(999999, 1000000), F(-1, 3000)]
for sp in specs:
    out = []
    for n in nums:
        try:
            out.append(format(n, sp))
        except Exception as e:
            out.append(type(e).__name__ + ": " + str(e))
    print("format %r" % sp, out)
show("f-string", lambda: f"{F(22, 7):.4f}|{F(22, 7)!r}|{F(22, 7)!s:>8}|{F(1, 3):g}")
show("'%s' %", lambda: "%s %r" % (F(1, 3), F(1, 3)))
show("'%.2f' %", lambda: "%.2f" % F(1, 3))

print("== limit_denominator")
for v in [F(3141592653589793, 10**15), F(math.pi), F(math.e), F(1, 3), F(-1, 3), F(0), F(5), F(3, 7), F(-355, 113), F(1, 10**12), F(10**12 - 1, 10**12)]:
    show("%r" % v, lambda: [v.limit_denominator(m) for m in [1, 2, 3, 7, 10, 100, 113, 1000, 10**6]])
show("limit_denominator()", lambda: F(math.pi).limit_denominator())
show("limit_denominator(0)", lambda: F(1, 3).limit_denominator(0))
show("limit_denominator(-1)", lambda: F(1, 3).limit_denominator(-1))
show("limit_denominator(1.5)", lambda: F(1, 3).limit_denominator(1.5))
show("limit_denominator('2')", lambda: F(1, 3).limit_denominator("2"))
show("limit_denominator(True)", lambda: F(1, 3).limit_denominator(True))
show("limit_denominator(max_denominator=2)", lambda: F(1, 3).limit_denominator(max_denominator=2))
show("limit_denominator(10**30)", lambda: F(math.pi).limit_denominator(10**30))
show("ties", lambda: [F(1, 4).limit_denominator(2), F(3, 4).limit_denominator(2), F(-1, 4).limit_denominator(2), F(1, 6).limit_denominator(4)])

print("== classmethods")
show("from_float(0.1)", lambda: F.from_float(0.1))
show("from_float(3)", lambda: F.from_float(3))
show("from_float(True)", lambda: F.from_float(True))
show("from_float(inf)", lambda: F.from_float(math.inf))
show("from_float(nan)", lambda: F.from_float(math.nan))
show("from_float('x')", lambda: F.from_float("x"))
show("from_float(D(1))", lambda: F.from_float(D(1)))
show("from_float(F(1,2))", lambda: F.from_float(F(1, 2)))
show("from_decimal(D('1.25'))", lambda: F.from_decimal(D("1.25")))
show("from_decimal(3)", lambda: F.from_decimal(3))
show("from_decimal(1.5)", lambda: F.from_decimal(1.5))
show("from_decimal(D('inf'))", lambda: F.from_decimal(D("inf")))
show("from_decimal(D('nan'))", lambda: F.from_decimal(D("nan")))
show("from_decimal('1')", lambda: F.from_decimal("1"))
show("from_number(1.25)", lambda: F.from_number(1.25))
show("from_number(3)", lambda: F.from_number(3))
show("from_number(F(1,3))", lambda: F.from_number(F(1, 3)))
show("from_number(D('1.5'))", lambda: F.from_number(D("1.5")))
show("from_number('1')", lambda: F.from_number("1"))
show("from_number(1j)", lambda: F.from_number(1j))
show("from_number(inf)", lambda: F.from_number(math.inf))
show("from_number(True)", lambda: F.from_number(True))

print("== subclasses")
class MyF(F):
    pass
m = MyF(3, 6)
show("MyF(3, 6)", lambda: m)
show("str", lambda: str(m))
show("type ops", lambda: [type(r).__name__ for r in [m + 1, 1 + m, m * m, -m, +m, abs(m), m ** 2, m.limit_denominator(1), round(m, 1), copy.copy(m), MyF(m)]])
show("MyF.from_float", lambda: MyF.from_float(0.75))
show("MyF.from_decimal", lambda: MyF.from_decimal(D("0.75")))
show("MyF.from_number", lambda: MyF.from_number(0.75))
show("MyF('1/3')", lambda: MyF("1/3"))
m.extra = 5
show("extra attr", lambda: m.extra)
show("isinstance", lambda: (isinstance(m, F), isinstance(F(1), MyF)))
class Weird(F):
    def __repr__(self):
        return "Weird!"
show("Weird", lambda: (repr(Weird(1, 2)), str(Weird(1, 2))))

print("== copies")
z = F(-5, 3)
show("copy", lambda: (copy.copy(z), copy.copy(z) is z, copy.deepcopy(z), copy.deepcopy(z) is z))
show("reduce", lambda: z.__reduce__())
show("attr set", lambda: setattr(z, "y", 1))
show("slots", lambda: F.__slots__)
show("module", lambda: (F.__module__, F.__name__, F.__qualname__))
