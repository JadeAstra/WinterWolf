# fractions.Fraction over random values, checked against CPython 3.14: construction from ints,
# floats, strings and Decimals, the arithmetic with every type, powers (negative and fractional
# exponents too), comparisons, hashes, rounding, limit_denominator, float conversion and formats.
import math
import random
from decimal import Decimal as D
from fractions import Fraction as F

rng = random.Random(31)


def show(label, f):
    try:
        r = f()
        print(label, "->", type(r).__name__, repr(r))
    except Exception as e:
        print(label, "->", type(e).__name__ + ":", e)


def a_fraction():
    k = rng.random()
    if k < 0.1:
        return F(rng.randint(-10**40, 10**40), rng.randint(1, 10**40))
    if k < 0.2:
        return F(rng.randint(-5, 5))
    if k < 0.3:
        return F(rng.random()) * rng.choice([1, -1])
    return F(rng.randint(-1000, 1000), rng.randint(1, 1000))


def other():
    k = rng.random()
    if k < 0.3:
        return rng.randint(-20, 20)
    if k < 0.4:
        return rng.randint(-10**25, 10**25)
    if k < 0.6:
        return rng.uniform(-100, 100) * 10.0 ** rng.randint(-5, 5)
    if k < 0.65:
        return complex(rng.uniform(-3, 3), rng.uniform(-3, 3))
    if k < 0.7:
        return rng.choice([True, False])
    return a_fraction()


print("== arithmetic")
for i in range(260):
    a = a_fraction()
    b = other()
    out = []
    for name, f in [("+", lambda: a + b), ("-", lambda: a - b), ("*", lambda: a * b), ("/", lambda: a / b), ("//", lambda: a // b), ("%", lambda: a % b),
                    ("divmod", lambda: divmod(a, b)), ("r+", lambda: b + a), ("r-", lambda: b - a), ("r*", lambda: b * a), ("r/", lambda: b / a),
                    ("r//", lambda: b // a), ("r%", lambda: b % a), ("rdivmod", lambda: divmod(b, a)), ("<", lambda: a < b), ("==", lambda: a == b),
                    (">=", lambda: a >= b)]:
        try:
            out.append("%s %r" % (name, f()))
        except Exception as e:
            out.append("%s %s: %s" % (name, type(e).__name__, e))
    print(repr(a), repr(b), "|", "; ".join(out))

print("== powers")
for i in range(150):
    a = a_fraction() if rng.random() < 0.8 else F(rng.randint(-9, 9), rng.randint(1, 9))
    if rng.random() < 0.1:
        a = abs(a)
    e = rng.choice([rng.randint(-6, 6), F(rng.randint(-6, 6), rng.choice([1, 2, 3])), rng.uniform(-3, 3), 0.5, -1, 0, 2, complex(0.5, 1), F(1, 2), F(-1, 3)])
    b = rng.choice([2, -2, 3, 0.5, -1.5, F(9, 4), F(-1, 8)])
    show("%r ** %r" % (a, e), lambda: a ** e)
    show("%r ** %r" % (b, a if a.denominator < 5 else F(1, 2)), lambda: b ** (a if a.denominator < 5 else F(1, 2)))

print("== conversions")
for i in range(150):
    a = a_fraction()
    out = []
    for name, f in [("float", lambda: float(a)), ("int", lambda: int(a)), ("round", lambda: round(a)), ("round2", lambda: round(a, 2)), ("round-1", lambda: round(a, -1)),
                    ("floor", lambda: math.floor(a)), ("ceil", lambda: math.ceil(a)), ("trunc", lambda: math.trunc(a)), ("hash", lambda: hash(a)),
                    ("ratio", lambda: a.as_integer_ratio()), ("isint", lambda: a.is_integer()), ("str", lambda: str(a)), ("abs", lambda: abs(a)), ("neg", lambda: -a),
                    ("bool", lambda: bool(a)), ("hash eq", lambda: hash(a) == hash(float(a)) if float(a) == a else None)]:
        try:
            out.append("%s %r" % (name, f()))
        except Exception as e:
            out.append("%s %s: %s" % (name, type(e).__name__, e))
    print(repr(a), "|", "; ".join(out))

print("== construction")
for i in range(120):
    k = rng.random()
    if k < 0.25:
        x = rng.uniform(-1e6, 1e6) * 10.0 ** rng.randint(-300, 300)
    elif k < 0.45:
        x = "%s%d.%d%s" % (rng.choice(["", "-", "+", " "]), rng.randint(0, 999), rng.randint(0, 999), rng.choice(["", "e5", "E-7", "e+2"]))
    elif k < 0.6:
        x = "%d/%d" % (rng.randint(-99, 99), rng.randint(0, 99))
    elif k < 0.8:
        x = D("%d.%dE%d" % (rng.randint(-999, 999), rng.randint(0, 999), rng.randint(-30, 30)))
    else:
        x = rng.random()
    show("F(%r)" % (x,), lambda: F(x))
    if isinstance(x, float):
        show("  from_float", lambda: F.from_float(x))
        show("  limit_denominator", lambda: F(x).limit_denominator())
    if isinstance(x, D):
        show("  from_decimal", lambda: F.from_decimal(x))

print("== limit_denominator")
for i in range(300):
    k = rng.random()
    if k < 0.3:
        a = F(rng.random())
    elif k < 0.5:
        a = F(rng.randint(-10**12, 10**12), rng.randint(1, 10**12))
    elif k < 0.7:
        a = F(rng.choice([math.pi, math.e, math.sqrt(2), 1 / 3, 0.1, -math.pi, 2 ** 0.5 - 1]))
    else:
        q = rng.randint(1, 30)
        a = F(rng.randint(-200, 200), q) + F(rng.choice([1, -1]), rng.randint(10**6, 10**9))
    m = rng.choice([1, 2, 3, 5, 7, 10, 30, 100, 113, 1000, 10**6, 10**12, rng.randint(1, 500)])
    show("%r.limit_denominator(%d)" % (a, m), lambda: a.limit_denominator(m))
for m in range(1, 13):
    show("ties %d" % m, lambda: [F(k, 2 * m * (m + 1)).limit_denominator(m) for k in range(1, 8)])

print("== formats")
specs = ["", "f", ".3f", "e", ".2e", "g", ".10g", "%", ".1%", ",.2f", "_.4f", "+.3f", " .3f", "z.2f", "#.0f", "15.4f", "<15.4f", "*^15.4f", "015.4f",
         "E", "G", ".0e", ".30f", ".1g", "#g", "=+12.3f", ">10", "<10", "^10", ",", "_", "#", "+", "z.0f", ".0%", "#.0e", ",.0f"]
for i in range(70):
    a = a_fraction() if rng.random() < 0.8 else F(rng.choice([1, -1]) * rng.randint(0, 10**9), 10 ** rng.randint(0, 12))
    picked = rng.sample(specs, 6)
    out = []
    for s in picked:
        try:
            out.append("%r %r" % (s, format(a, s)))
        except Exception as e:
            out.append("%r %s: %s" % (s, type(e).__name__, e))
    print(repr(a), "|", "; ".join(out))
