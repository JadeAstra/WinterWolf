# statistics' averages and spreads over random data of every kind, checked against CPython 3.14
# to the last digit and the type: ints (small and past 64 bits), bools, floats (tiny, huge and
# subnormal ones too), Fractions, Decimals (in contexts of a few precisions and roundings), a float
# subclass, and mixes of ints with each; the means, medians, mode, the four spreads with and
# without a given mean, quantiles and median_grouped.
import random
import statistics as st
import sys
from decimal import Decimal as D, localcontext, ROUND_HALF_EVEN, ROUND_DOWN, ROUND_UP, ROUND_HALF_UP
from fractions import Fraction as F

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 6)


class MyFloat(float):
    pass


def show(name, f):
    try:
        r = f()
        if isinstance(r, list):
            print("  %s: [%s]" % (name, ", ".join("%s %r" % (type(v).__name__, v) for v in r)))
        else:
            print("  %s: %s %r" % (name, type(r).__name__, r))
    except Exception as e:
        # Which of two types CPython names first where it cannot mix them follows the order of
        # a set of types, which changes from run to run: only that it could not is shown.
        text = "(two types)" if str(e).startswith("don't know how to coerce") else str(e)
        print("  %s: %s %s" % (name, type(e).__name__, text))


def a_float():
    k = rng.random()
    if k < 0.1:
        return rng.uniform(-1e-300, 1e-300) * rng.choice([1, 1e-15])
    if k < 0.2:
        return rng.uniform(-1e300, 1e300)
    if k < 0.3:
        return float(rng.randint(-20, 20)) / rng.choice([1, 2, 4, 8])
    if k < 0.35:
        return rng.choice([0.1, 0.2, 0.3, 0.7, 1.1, 2.2, 3.3])
    return rng.uniform(-100, 100) * 10.0 ** rng.randint(-8, 8)


def an_int():
    k = rng.random()
    if k < 0.15:
        return rng.randint(-10**30, 10**30)
    if k < 0.2:
        return rng.choice([True, False])
    return rng.randint(-50, 50)


def a_fraction():
    return F(rng.randint(-200, 200), rng.randint(1, 60))


def a_decimal():
    digits = "".join(rng.choice("0123456789") for i in range(rng.randint(1, 12)))
    return D(rng.choice(["", "-"]) + digits + "E" + str(rng.randint(-8, 3)))


def dataset():
    kind = rng.choice(["int", "float", "fraction", "decimal", "int+float", "int+fraction", "int+decimal", "fraction+float", "myfloat", "smallint"])
    n = rng.choice([1, 2, 2, 3, 4, 5, 6, 7, 9, 12, 20])
    out = []
    for i in range(n):
        if kind == "int":
            out.append(an_int())
        elif kind == "smallint":
            out.append(rng.randint(0, 6))
        elif kind == "float":
            out.append(a_float())
        elif kind == "fraction":
            out.append(a_fraction())
        elif kind == "decimal":
            out.append(a_decimal())
        elif kind == "myfloat":
            out.append(MyFloat(a_float()) if rng.random() < 0.7 else rng.randint(-5, 5))
        else:
            first, second = kind.split("+")
            pick = rng.choice([first, second])
            out.append({"int": an_int, "float": a_float, "fraction": a_fraction, "decimal": a_decimal}[pick]())
    return kind, out


def positive(data):
    return [abs(x) for x in data]


for case in range(110):
    kind, data = dataset()
    print("case", case, kind, data)
    show("mean", lambda: st.mean(data))
    show("fmean", lambda: st.fmean(data))
    show("median", lambda: st.median(data))
    show("median_low", lambda: st.median_low(data))
    show("median_high", lambda: st.median_high(data))
    show("mode", lambda: st.mode(data))
    show("multimode", lambda: st.multimode(data))
    show("pvariance", lambda: st.pvariance(data))
    show("variance", lambda: st.variance(data))
    show("pstdev", lambda: st.pstdev(data))
    show("stdev", lambda: st.stdev(data))
    pos = positive(data)
    show("geometric_mean", lambda: st.geometric_mean(pos))
    show("harmonic_mean", lambda: st.harmonic_mean(pos))
    if rng.random() < 0.5:
        w = [rng.choice([0, 1, 2, 3, F(1, 2), 0.25]) for x in data]
        show("harmonic_mean w", lambda: st.harmonic_mean(pos, weights=w))
        w2 = [rng.choice([1, 2, 0.5, 3.75, 10]) for x in data]
        show("fmean w", lambda: st.fmean(data, weights=w2))
    if rng.random() < 0.4 and len(data) > 0:
        m = rng.choice([data[0], data[-1], 0, 1])
        show("pvariance mu", lambda: st.pvariance(data, m))
        show("variance xbar", lambda: st.variance(data, m))
        show("pstdev mu", lambda: st.pstdev(data, m))
        show("stdev xbar", lambda: st.stdev(data, m))
    if kind in ("int", "smallint", "float", "fraction", "int+float"):
        iv = rng.choice([1, 2, 0.5, 3])
        show("median_grouped", lambda: st.median_grouped(data, iv))
    n = rng.randint(1, 8)
    show("quantiles %d" % n, lambda: st.quantiles(data, n=n))
    show("quantiles %d inclusive" % n, lambda: st.quantiles(data, n=n, method="inclusive"))
    if kind == "decimal" and rng.random() < 0.7:
        prec = rng.randint(1, 12)
        rounding = rng.choice([ROUND_HALF_EVEN, ROUND_DOWN, ROUND_UP, ROUND_HALF_UP])
        with localcontext() as c:
            c.prec = prec
            c.rounding = rounding
            print(" context", prec, rounding)
            show("mean", lambda: st.mean(data))
            show("median", lambda: st.median(data))
            show("pvariance", lambda: st.pvariance(data))
            show("variance", lambda: st.variance(data))
            show("pstdev", lambda: st.pstdev(data))
            show("stdev", lambda: st.stdev(data))
            show("harmonic_mean", lambda: st.harmonic_mean(pos))
            show("quantiles", lambda: st.quantiles(data, n=3))

# Squares of Decimals near ties: the correction step of the square root under each rounding.
for case in range(60):
    prec = rng.randint(1, 7)
    rounding = rng.choice([ROUND_HALF_EVEN, ROUND_DOWN, ROUND_UP, ROUND_HALF_UP])
    data = [D(rng.randint(-60, 60)) / D(rng.choice([1, 10, 100, 7, 3])) for i in range(rng.randint(2, 5))]
    with localcontext() as c:
        c.prec = prec
        c.rounding = rounding
        print("dsqrt", prec, rounding, data, st.stdev(data), st.pstdev(data))
