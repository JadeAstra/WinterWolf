# statistics.kde and kde_random, checked against CPython 3.14: every kernel and alias, density and
# cumulative estimates over a grid and at random points, bandwidths from tiny to huge, data that
# changes after the estimate is made, the argument checks and their messages, and random draws
# with seeds. The quartic and triweight kernels' draws are rounded to 6 places (see the note there).
import math
import random
import statistics as st
from decimal import Decimal as D
from fractions import Fraction as F

rng = random.Random(21)


def bell():
    # Roughly normal, from random() alone (gauss() rests on sin, cos and log, whose last digits
    # are not what this file tests).
    return rng.random() + rng.random() + rng.random() - 1.5


kernels = ["normal", "gauss", "logistic", "sigmoid", "rectangular", "uniform", "triangular", "parabolic", "epanechnikov", "quartic", "biweight", "triweight", "cosine"]


# The kernels whose values rest on sin, tan, atan, exp and cosh: ww's own math functions can differ
# from the C library's in the last digit, which is not what this file tests, so their values are
# compared to 14 significant digits.
def libm(kernel, v):
    if kernel not in ("logistic", "sigmoid", "cosine"):
        return v
    if isinstance(v, float):
        return float("%.14g" % v)
    if isinstance(v, (tuple, list)):
        return type(v)(libm(kernel, w) for w in v)
    return v


def show(label, f):
    try:
        r = f()
        if isinstance(r, list):
            print(label, "->", "[" + ", ".join("%s %r" % (type(v).__name__, v) for v in r) + "]")
        else:
            print(label, "->", type(r).__name__, repr(r))
    except Exception as e:
        print(label, "->", type(e).__name__ + ":", e)


sample = [-2.1, -1.3, -0.4, 1.9, 5.1, 6.2]
print("== grid")
for kernel in kernels:
    f = st.kde(sample, h=1.5, kernel=kernel)
    g = st.kde(sample, h=1.5, kernel=kernel, cumulative=True)
    print(kernel, f.__name__, g.__name__, f.__qualname__, f.__doc__, "|", g.__doc__)
    for x in [-8, -3.6, -2.1, -0.6, 0, 0.35, 1.9, 3.4, 5.1, 7.7, 20, F(1, 3), True]:
        print("  ", x, repr(libm(kernel, f(x))), repr(libm(kernel, g(x))))

print("== random points")
for i in range(200):
    kernel = rng.choice(kernels)
    n = rng.randint(1, 12)
    scale = rng.choice([1, 1, 10, 0.01, 1000])
    data = [bell() * scale for j in range(n)] if rng.random() < 0.8 else [rng.randint(-5, 5) for j in range(n)]
    h = rng.choice([0.1, 0.5, 1, 2, 3.7]) * scale
    x = rng.uniform(-3, 3) * scale
    f = st.kde(data, h, kernel)
    g = st.kde(data, h, kernel, cumulative=True)
    show("%s %d %r %r" % (kernel, n, h, x), lambda: libm(kernel, (f(x), g(x), f(data[0]), g(data[-1] + h))))

print("== edges")
for kernel in kernels:
    for h in [1e-300, 1e300, math.inf, 0.5]:
        show("  %s h=%r" % (kernel, h), lambda: (st.kde([0, 1], h, kernel)(0.25), st.kde([0, 1], h, kernel, cumulative=True)(0.25)))
    show("  %s far" % kernel, lambda: (st.kde([0, 1], 1, kernel)(1000), st.kde([0, 1], 1, kernel, cumulative=True)(-1000), st.kde([0, 1], 1, kernel, cumulative=True)(1000)))
    show("  %s at the support's edge" % kernel, lambda: (st.kde([0], 1, kernel)(1), st.kde([0], 1, kernel)(-1), st.kde([0], 1, kernel, cumulative=True)(1), st.kde([0], 1, kernel, cumulative=True)(-1)))
    show("  %s nan" % kernel, lambda: (st.kde([0], 1, kernel)(math.nan), st.kde([0], 1, kernel, cumulative=True)(math.nan)))
    show("  %s inf" % kernel, lambda: (st.kde([0], 1, kernel)(math.inf), st.kde([0], 1, kernel, cumulative=True)(-math.inf)))
    show("  %s decimal" % kernel, lambda: st.kde([0], 1, kernel)(D(1)))
    show("  %s decimal cdf" % kernel, lambda: st.kde([0], 1, kernel, cumulative=True)(D(1)))
    show("  %s str" % kernel, lambda: st.kde([0], 1, kernel)("x"))
    show("  %s mixed data" % kernel, lambda: st.kde([0, F(1, 2), D(1)], 1, kernel)(0.5))
    show("  %s huge" % kernel, lambda: st.kde([10**400], 1, kernel)(0))
    show("  %s h fraction" % kernel, lambda: st.kde([0, 3], F(1, 2), kernel)(0.25))
    show("  %s x int data int" % kernel, lambda: st.kde([0, 3], 2, kernel)(1))

print("== live data")
for kernel in ["normal", "triangular", "cosine"]:
    data = [1.0, 2.0, 3.0]
    f = st.kde(data, 1, kernel)
    g = st.kde(data, 1, kernel, cumulative=True)
    a = (f(2), g(2))
    data.append(2.5)
    b = (f(2), g(2))
    data[0] = 2.1
    c = (f(2), g(2))
    data[:] = [10.0, 11.0, 12.0, 13.0]
    d = (f(11), g(11))
    data.clear()
    show("  " + kernel, lambda: (a, b, c, d))
    show("  %s emptied" % kernel, lambda: f(1))

print("== checks")
for args, kw in [(([],), {"h": 1}), (([1, 2],), {"h": 0}), (([1, 2],), {"h": -1}), (([1, 2],), {"h": "1"}), (([1, 2], 1, "x"), {}), (([1, 2], 1, 5), {}),
                 ((iter([1, 2]), 1), {}), ((5, 1), {}), ((["a"], 1), {}), (([F(1, 2)], 1), {}), (([D(1)], 1), {}), (([True], 1), {}), (([1, "a"], 1), {}),
                 (([1], math.nan), {}), (([1], -0.0), {}), (([1], F(-1, 2)), {}), (([1], 1, "Normal"), {}), (([1], 1), {"kernel": None}), (([1],), {}),
                 (([1], 1, "normal", True), {}), (([1], 1), {"cumulative": 1}), (([1], 1), {"x": 1}), (([], 0, "x"), {}), (([1], 0, "x"), {}),
                 (((1, 2), 1), {}), ((range(3), 1), {}), (([1.5], D(1)), {})]:
    shown = tuple("an iterator" if hasattr(a, "__next__") else a for a in args)
    show("kde%r %r" % (shown, kw), lambda: st.kde(*args, **kw)(1))
    # (Seeded, so that the draw repeats.)
    show("kde_random%r %r" % (shown, kw), lambda: st.kde_random(*args, **{"seed": 1, **kw})())
show("kde_random seed list", lambda: st.kde_random([1], 1, seed=[1]))
show("kde_random seed dict", lambda: st.kde_random([], 1, seed={}))
r = st.kde_random([1, 2], 1, seed=1)
show("kde_random names", lambda: (r.__name__, r.__qualname__, r.__doc__, st.kde_random([1], F(1, 2), "cosine").__doc__))

print("== kde_random")
# CPython draws the quartic and triweight kernels through an approximation of their inverse
# cumulative functions; here they are exact to a float, so their draws are compared to 6 places.
for kernel in kernels:
    rough = kernel in ("quartic", "biweight", "triweight")
    for seed in [1, 8675309, "s", 2.5, b"b", -3]:
        r = st.kde_random([-2.5, 0, 1, 7.25], 1.5, kernel, seed=seed)
        draws = [r() for i in range(8)]
        print(kernel, repr(seed), [round(v, 6) if rough else libm(kernel, v) for v in draws])
data = [1, 2, 3]
r = st.kde_random(data, 0.5, seed=4)
first = r()
data.append(100)
show("live data", lambda: (first, [round(r(), 12) for i in range(6)]))
data.clear()
show("emptied", lambda: r())
show("int data, int h", lambda: st.kde_random([1, 2], 2, "rectangular", seed=3)())
show("fraction h", lambda: st.kde_random([1, 2], F(1, 2), "rectangular", seed=3)())
show("decimal h", lambda: st.kde_random([1, 2], D(1), "rectangular", seed=3)())
show("mixed data", lambda: [st.kde_random([1, D(2), "a"], 1, "triangular", seed=s)() for s in range(5)])
random.seed(5)
r1 = st.kde_random([1, 2], 1)
show("no seed differs from seeded module random", lambda: type(r1()).__name__)
show("many", lambda: sum(st.kde_random(sample, 1.0, "parabolic", seed=10)() for i in range(2)) and [round(v, 10) for v in [st.kde_random(sample, 2.0, k, seed=99)() for k in ["sigmoid", "logistic", "cosine", "parabolic", "triangular"]]])
