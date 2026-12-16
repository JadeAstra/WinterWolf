# statistics' edges, checked against CPython 3.14: empty and short data, infinities and NaNs (as
# floats and Decimals), the types results keep (bools, int and float subclasses, Fractions,
# Decimals, objects with as_integer_ratio), given means of every type, weights, zero and negative
# values, iterators, every StatisticsError message, and the argument checks.
import math
import statistics as st
from decimal import Decimal as D, localcontext
from fractions import Fraction as F

inf, nan = math.inf, math.nan


def show(label, f):
    try:
        r = f()
        if isinstance(r, list):
            print(label, "->", "[" + ", ".join("%s %r" % (type(v).__name__, v) for v in r) + "]")
        else:
            print(label, "->", type(r).__name__, repr(r))
    except Exception as e:
        text = "(two types)" if str(e).startswith("don't know how to coerce") else str(e)
        print(label, "->", type(e).__name__ + ":", text, e.args if type(e) is st.StatisticsError and len(e.args) > 1 else "")


class MyFloat(float):
    pass


class MyInt(int):
    pass


class MyFraction(F):
    pass


class Ratio:
    def __repr__(self):
        return "Ratio()"

    def as_integer_ratio(self):
        return (3, 2)


class OddInt(int):
    def as_integer_ratio(self):
        return (5, 2)


datasets = [
    ("ints", [1, 2, 3, 4]), ("ints odd", [1, 2, 4]), ("ints whole mean", [1, 2, 3]), ("bools", [True, False, True]), ("two bools", [True, True]),
    ("int float", [1, 2.5]), ("fraction int", [F(1, 3), 2]), ("fraction float", [F(1, 3), 0.5]), ("decimal int", [D("1.5"), 2]),
    ("decimals", [D(1), D(2), D(2)]), ("myfloats", [MyFloat(1.5), MyFloat(2)]), ("myints", [MyInt(1), MyInt(4)]), ("myints whole", [MyInt(2), MyInt(4)]),
    ("myint int", [MyInt(1), 2]), ("myfloat int", [MyFloat(1), 2]), ("int myfloat", [3, MyFloat(2)]), ("myint myfloat", [MyInt(1), MyFloat(2)]),
    ("myfraction", [MyFraction(1, 2), 1]), ("fraction myfraction", [F(1), MyFraction(1, 2)]), ("myfraction float", [MyFraction(1, 2), 0.5]),
    ("myint bool", [MyInt(2), True]), ("bool int", [True, 2]),
    ("int inf", [1, inf]), ("inf -inf", [inf, -inf]), ("inf inf", [inf, inf]), ("-inf -inf", [-inf, -inf]), ("int nan", [1, nan]), ("nan inf", [nan, inf]),
    ("inf -inf 1", [inf, -inf, 1]), ("fraction inf", [F(1, 2), inf]), ("myfloat inf", [MyFloat(inf), 1]), ("myfloat nan", [MyFloat(nan), 2]),
    ("dec inf", [D("Infinity"), D(1)]), ("dec nan", [D("NaN"), D(1)]), ("dec inf -inf", [D("Inf"), D("-Inf")]), ("dec -inf 2", [D("-Inf"), D(2)]),
    ("dec nan inf", [D("NaN"), D("Inf")]), ("dec snan", [D("sNaN"), D(1)]), ("dec 1 inf nan", [D(1), D("Inf"), D("NaN")]),
    ("huge floats", [1e308, 1e308]), ("huge ints", [10**400, 3]), ("huge ints even", [10**400, 4]), ("tiny fraction", [F(1, 10**400), 3]),
    ("tiny floats", [1e-300, 3e-300]), ("subnormal", [5e-324, 0.0, 0.0]), ("decimal tiny", [D("1E-500"), D(3)]), ("decimal huge", [D("1E+500"), D(3)]),
    ("ratio objects", [Ratio(), Ratio()]), ("odd ints", [OddInt(1), OddInt(1)]),
    ("strings", ["a"]), ("complex", [1 + 2j]), ("none", [None]), ("one", [5]), ("zeros", [0, 0]), ("dec ones", [D(1), D(1)]), ("dec 1.00", [D("1.00"), D("1.00")]),
    ("fraction ones", [F(1), F(1)]),
]
for name, data in datasets:
    print("==", name)
    for fname in ["mean", "fmean", "median", "median_low", "median_high", "pvariance", "variance", "pstdev", "stdev", "geometric_mean", "harmonic_mean", "mode"]:
        show("  " + fname, lambda: getattr(st, fname)(data))

print("== given means")
for data, c in [([1, 2, 3], 2), ([1, 2, 3], 2.0), ([1, 2, 3], F(2)), ([1, 2, 3], D(2)), ([D(1), D(2)], 1.5), ([1, 2], F(3, 2)), ([1, 2], 7),
                ([1, 2, 3], nan), ([1, 2, 3], inf), ([1.5, 2, 3], "x"), ([1.5, 2, 3], None), ([1.5, 2, 3], D(1)), ([D(1), D(2)], F(1)), ([F(1), F(2)], 1.5),
                ([F(1), F(2)], MyFloat(1.5)), ([F(1), F(2)], F(3, 2)), ([1, 2], D(1)), ([D(1), 2], 1), ([D(1), 2], True), ([1.0, 2.0, 4.0], 0),
                ([inf, inf], 1), ([-inf, -inf], 1), ([inf, -inf, 1], 1), ([nan, inf], 1), ([D("Inf"), D("-Inf")], 1), ([MyFloat(inf), 1], 1),
                ([inf, inf], inf), ([-inf, -inf], inf), ([OddInt(1), OddInt(1)], 1), ([OddInt(1), OddInt(1)], inf), ([1e308, -1e308], 0)]:
    for fname in ["pvariance", "variance", "pstdev", "stdev"]:
        show("  %s(%r, %r)" % (fname, data, c), lambda: getattr(st, fname)(data, c))
show("pvariance mu keyword", lambda: st.pvariance([1, 2], mu=1))
show("variance xbar keyword", lambda: st.variance([1, 2], xbar=1))
show("pstdev mu keyword", lambda: st.pstdev([1, 2], mu=1))
show("stdev xbar keyword", lambda: st.stdev([1, 2], xbar=1))
show("variance mu keyword", lambda: st.variance([1, 2], mu=1))

print("== decimal contexts")
with localcontext() as ctx:
    ctx.prec = 5
    show("mean", lambda: st.mean([D(1), D(2), D(2)]))
    show("variance", lambda: st.variance([D(1), D(2), D(2), D("1.123456")]))
    show("stdev", lambda: st.stdev([D(1), D(2), D(2), D("1.123456")]))
    show("harmonic_mean", lambda: st.harmonic_mean([D(1), D(2), D(7)]))
for data in [[D(0), D(10)], [D(0), D(200)], [D("0.0"), D("0.2")], [D("0.00"), D("0.02")], [D(0), D(2000000)], [D(0), D(2)], [D(1), D(4), D(1), D(4), D(1)],
             [D(1), D(2), D(3), D(4), D(5), D(6), D(7)], [D(5)], [D(10)**30, D(3)]]:
    show("pstdev %r" % data, lambda: st.pstdev(data))
    show("stdev %r" % data, lambda: st.stdev(data))

print("== iterators and generators")
show("mean iter", lambda: st.mean(iter([1, 2, 3])))
show("mean gen", lambda: st.mean(x for x in [1, 2]))
show("variance iter", lambda: st.variance(iter([1, 2, 3])))
show("median iter", lambda: st.median(iter([3, 1, 2])))
show("fmean iter", lambda: st.fmean(iter([1, 2])))
show("fmean iter weights", lambda: st.fmean(iter([1, 2]), iter([3, 4])))
show("harmonic_mean iter", lambda: st.harmonic_mean(iter([1, 2, 4])))
show("harmonic_mean iter weights", lambda: st.harmonic_mean([1, 2, 3], iter([1, 1, 1])))
show("geometric_mean iter", lambda: st.geometric_mean(iter([1, 4])))
show("mode iter empty", lambda: st.mode(iter([])))
show("multimode iter", lambda: st.multimode(iter("abcabc")))
show("quantiles iter", lambda: st.quantiles(iter([1, 2, 3]), n=4))
show("median_grouped iter", lambda: st.median_grouped(iter([3, 1, 2])))
show("range", lambda: (st.mean(range(10)), st.median(range(10)), st.pstdev(range(10)), st.quantiles(range(1, 11))))

print("== median_grouped")
for args in [([1, 2, 2, 3],), ([F(1, 2), F(1, 2), F(3, 2)],), ([D(1), D(2), D(2)],), ([D(1), D(2), D(2)], D(1)), ([1, 2, 2], F(1, 3)), ([1, 2, 2], "x"),
             (["a", "b"],), ([],), ([5],), ([5], 0), ([1, 1, 1], 2), ([inf, 1],), ([nan, 1, 2],), ([True, False, True],), ([1, 3, 3, 5, 7], 2),
             ([1, 3, 3, 5, 7], -2), ([10**400, 10**400],), ([1.1, 2.2, 2.2, 3.3], 1.1), ([1, 2, 2, 3], None), (["1", "2", "2"], "2"),
             ([52, 52, 53, 54],), ([25] * 172 + [35] * 484 + [45] * 387 + [55] * 22 + [65] * 6, 10)]:
    show("median_grouped%r" % (args,) if len(repr(args)) < 80 else "median_grouped(long)", lambda: st.median_grouped(*args))
show("median_grouped interval keyword", lambda: st.median_grouped([1, 2, 2, 3], interval=2))

print("== quantiles")
for args, kw in [(([1, 2, 3, 4, 5],), {}), (([F(1, 3), F(1, 2), F(2, 3)],), {"n": 3}), (([D(1), D(2), D(4)],), {"n": 3}),
                 (([D(1), D(2), D(4)],), {"n": 3, "method": "inclusive"}), (([1.5, 2, 3],), {"n": 3}), (([1, 2],), {"n": 1}), (([1, 2],), {"n": 0}),
                 (([1, 2],), {"n": -1}), (([1, 2],), {"n": 2.0}), (([1, 2],), {"n": "2"}), (([],), {"n": 3}), (([7],), {"n": 3}), ((["a"],), {"n": 3}),
                 ((["a", "b"],), {"n": 3}), (([1, 2],), {"method": "x"}), (([],), {"method": "x"}), (([7],), {"method": "x"}), (([1, 2], 4), {}),
                 (([1, 2],), {"n": True}), (([1, 2, 3],), {"n": 4, "method": "inclusive"}), (([1, 2],), {"n": 4, "method": "exclusive"}),
                 (([1.1, 2.2, 3.3, 4.4],), {"n": 7}), (([inf, 1, 2],), {"n": 4}), (([],), {"n": 0}), (([1, 2],), {"m": 3}),
                 (([10**30, 1, 5],), {"n": 3}), (([MyFloat(1), MyFloat(2)],), {"n": 3})]:
    show("quantiles%r %r" % (args, kw), lambda: st.quantiles(*args, **kw))
show("quantiles percentiles", lambda: st.quantiles(range(1, 11), n=100)[:12])

print("== mode and multimode")
for data in [[1, 2, 2, 1], [[1], [1]], [], [1, 1.0, True, 2, 2], "aabbbc", "", [nan, nan, 1], [1, 2, 3], ["red", "blue", "blue", "red", "green", "red", "red"],
             [F(1, 2), 0.5, 2, 2], [(1, 2), (1, 2), (3,)], [None, None, 0]]:
    show("mode %r" % (data,), lambda: st.mode(data))
    show("multimode %r" % (data,), lambda: st.multimode(data))
show("mode nan gen", lambda: st.mode(nan for i in range(3)))

print("== geometric_mean")
for data in [[0, 1], [0, inf], [inf, 0], [0, nan], [nan, -1], [-1, nan], [0, -1], [1, 2, 3], [F(1, 3), F(1, 2)], [D(1), D(3)], [1e-320, 1e-320],
             [10**400, 1], [], ["a"], [-0.0, 1], [0.0], [True, True], [2**1100, 2**1000], [54, 24, 36], [1, nan], [inf, -inf], [D("NaN"), 1],
             [D("Inf"), D(1)], [1 + 2j], [-2, 3], [3, -2]]:
    show("geometric_mean %r" % (data,), lambda: st.geometric_mean(data))

print("== harmonic_mean")
for d, w in [([1, 2, 4], None), ([1, 2, 4], [1, 2, 3]), ([1, 2, 4], [0, 0, 1]), ([1, 2, 4], [0, 0, 0]), ([1, 0, 4], [1, 1, 1]), ([1, 0, -4], [1, 1, 1]),
             ([1, -2, 0], None), ([0, -2], None), ([1, 2], [1, -1]), ([1, 2], [1]), ([1], [2]), ([5], None), ([-5], None), ([0], None),
             ([F(1, 3), F(1, 5)], [2, 3]), ([F(1, 3), F(1, 5)], None), ([D(1), D(2)], [D(1), D(3)]), ([2.5, 1], [1, 1]), ([], None),
             ([1, 2], [F(1, 2), F(1, 3)]), ([1, 2], [0.5, 0.25]), ([1, 2], [True, False]), ([0, 2], [0, 1]), ([2, 0], [1, 0]), ([inf, 2], None),
             ([nan, 2], None), ([1, 2], [nan, 1]), ([1, 2], [inf, 1]), (["a"], None), (["a", "b"], None), ([1, "b"], None), ([D(1)], None),
             ([F(1, 2)], [3]), ([0.0, 1], None), ([1e-320, 1], None), ([0, 2], [1, -1]), ([1, -2], [1, 0]), ([-1, 2], [0, 1]), ([2, 1], [-1, 0]),
             ([2, 1], [1, "a"]), ([2, "a"], [1, 1]), ([2, 1], [1, 2, 3]), ([], []), ([D(0), D(1)], None), ([D(1), D(2)], [1, 1]), ([40, 60], None),
             ([40, 60], [5, 30]), ([MyFloat(2), 4], None), ([1, 2], [MyFloat(1), 1])]:
    show("harmonic_mean(%r, %r)" % (d, w), lambda: st.harmonic_mean(d, w))
show("harmonic_mean weights keyword", lambda: st.harmonic_mean([1, 2, 4], weights=[1, 2, 3]))

print("== fmean")
for d, w in [([1, 2, 4], None), ([1, 2, 4], [1, 2, 3]), ([], None), ([], []), ([1], [0]), ([1, 2], [1, -1]), ([1, 2], [1]), ([F(1, 3), D(1)], None),
             ([inf, 1], None), (["a"], None), ([1, 2], ["a", 1]), ([1e308, 1e308], [1, 1]), ([1, 2], [1e308, 1e308]), ([True, 2], [True, False]),
             ([], [1]), ([1], []), ([F(1, 3), F(1, 6)], [1, 2]), ([D(1), D(2)], [1, 2]), ([1, 2], [D(1), D(2)]), ([1, 2.5], [3, 4]),
             ([10**30, 1], [10**30, 1]), ([1, nan], [1, 1]), ([1, 2], [nan, 1]), ([1, inf], [1, 0]), ([0.1] * 10, [0.3] * 10), ([1e308, 1e308], None),
             ([inf, -inf], None), ([3.5, 4.0, 5.25], None)]:
    show("fmean(%r, %r)" % (d, w), lambda: st.fmean(d, w))
show("fmean weights keyword", lambda: st.fmean([1, 2], weights=[3, 4]))
# Sums of products mixing ints, bools and floats, as math.sumprod makes them: runs of int products,
# runs of float products, and Python's own + from the first product that fits neither.
B = 2 ** 53
for d, w in [([B, 1, 0.5], [1, 1, 1]), ([0.5, B, 1, 1], [1, 1, 1, 1]), ([True, 1, 1e-30, 3.0], [-B, -0.5, 0.1, 1]),
             ([1, 1, 1e-30, 3.0], [-B, -0.5, 0.1, 1]), ([-B - 7, 1.0, 1.0], [1, float(B), 1.0]), ([2 ** 62, 2, 0.5], [2, 1, 1]),
             ([1.6, 1, 1, 1.0], [1.0, -B, -1, float(B)]), ([1e16, -1, 1.0], [1, 3.0, True]), ([1e308, 1e308, -1e308], [1, 1, 1]),
             ([-2 ** 63, 5e-314, 2], [0, 1e30, 5e-324]), ([F(1, 3), 0.5, B], [1, 2, 1]), ([10 ** 400, 1.0], [1, 2.0])]:
    show("fmean %r %r" % (d, w), lambda: st.fmean(d, w))
    show("linear_regression proportional %r %r" % (d, w), lambda: st.linear_regression(d, w, proportional=True))

print("== pairs")
for x, y in [([1, 2, 3], [1, 2, 4]), ([F(1, 3), F(1, 2), 1], [1, 2, 4]), ([D(1), D(2), D(3)], [1, 2, 4]), ([1, 2], [1]), ([1], [1]), ([], []), ([1, 1], [2, 2]),
             ([1, 2, 3], [3, 3, 3]), (["a", "b"], [1, 2]), ([inf, 1], [1, 2]), ([nan, 1], [1, 2]), (iter([1, 2, 3]), [1, 2, 3]), ([10**400, 1], [1, 2]),
             ([True, False, True], [1, 2, 3]), ([0.1, 0.2, 0.3], [0.3, 0.2, 0.4]), ([1e200, -1e200], [1e200, -1e200]), ([0, 0], [1, 2]),
             ([1e-200, 2e-200, 3e-200], [1e-200, 3e-200, 2e-200]), ([1e200, 2e200, 3e200], [1e200, 3e200, 2e200]), ([1e-300, 2e-300, 3e-300], [1e-300, 3e-300, 2e-300]),
             ([1, 2, 3, 4], [1, 2, 3, inf]), ([3, 1, 2, 2, 5], [1, 1, 2, 3, 3]), (["b", "a", "c"], ["x", "y", "z"]), ([1, 2, 3], [3, 2, 1]),
             ([1e-160, 2e-160, 3e-160], [1e-160, 3e-160, 2e-160]), ([1e150, 2e150, 3e150], [1e150, 3e150, 2e150]), ([5e-324, 1e-323, 0.0], [0.0, 5e-324, 1e-323]),
             ([1.5e-162, -2e-162, 4e-163], [3e-162, -1e-162, 2e-163]), ([1, 2, 3], [1.5, 1.5, 1.5]), ((1, 2, 3), (2, 4, 7)), (range(5), range(0, 10, 2))]:
    print(" ", repr(x)[:60] if not hasattr(x, "__next__") else "an iterator", repr(y)[:60])
    show("    covariance", lambda: st.covariance(x, y))
    show("    correlation", lambda: st.correlation(x, y))
    show("    correlation ranked", lambda: st.correlation(x, y, method="ranked"))
    show("    linear_regression", lambda: st.linear_regression(x, y))
    show("    linear_regression proportional", lambda: st.linear_regression(x, y, proportional=True))
show("correlation method x", lambda: st.correlation([1, 2], [1, 2], method="x"))
show("correlation short method x", lambda: st.correlation([1], [1, 2], method="x"))
show("correlation positional method", lambda: st.correlation([1, 2], [1, 2], "ranked"))
show("linear_regression positional", lambda: st.linear_regression([1, 2], [1, 2], True))
show("linear_regression proportional=1", lambda: st.linear_regression([1, 2], [1, 2], proportional=1))
show("linear_regression x zero proportional", lambda: st.linear_regression([0, 0], [1, 2], proportional=True))
lr = st.linear_regression([1, 2], [3, 5])
show("LinearRegression", lambda: (lr.slope, lr.intercept, lr[0], tuple(lr), type(lr).__name__, type(lr).__module__, lr._fields, type(lr) is st.LinearRegression))
show("covariance keyword", lambda: st.covariance(x=[1, 2], y=[1, 2]))

print("== names")
show("StatisticsError", lambda: (st.StatisticsError.__name__, st.StatisticsError.__module__, issubclass(st.StatisticsError, ValueError), st.StatisticsError.__mro__[1].__name__))
show("raise", lambda: (_ for _ in ()).throw(st.StatisticsError("x", 1)))
show("all", lambda: sorted(n for n in ["NormalDist", "StatisticsError", "correlation", "covariance", "fmean", "geometric_mean", "harmonic_mean", "kde", "kde_random",
                                       "linear_regression", "mean", "median", "median_grouped", "median_high", "median_low", "mode", "multimode", "pstdev",
                                       "pvariance", "quantiles", "stdev", "variance"] if hasattr(st, n)))
show("mean()", lambda: st.mean())
show("mean(1, 2)", lambda: st.mean([1], [2]))
show("mean(x=)", lambda: st.mean(data=[1]))
show("median(None)", lambda: st.median(None))
show("mean(5)", lambda: st.mean(5))
