# statistics' functions of two inputs over random data, checked against CPython 3.14 to the last
# digit: covariance, correlation (linear and ranked, ties among the ranks), linear_regression
# (and proportional), at scales from tiny to huge where the square root of a product needs care.
import random
import statistics as st
import sys
from fractions import Fraction as F

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 8)


def bell():
    # Roughly normal, from random() alone (gauss() rests on sin, cos and log, whose last digits
    # are not what this file tests).
    return rng.random() + rng.random() + rng.random() - 1.5


def show(name, f):
    try:
        r = f()
        print("  %s: %s %r" % (name, type(r).__name__, r))
    except Exception as e:
        print("  %s: %s %s" % (name, type(e).__name__, e))


def values(n, scale):
    kind = rng.random()
    if kind < 0.15:
        return [rng.randint(-20, 20) for i in range(n)]
    if kind < 0.25:
        return [F(rng.randint(-30, 30), rng.randint(1, 9)) for i in range(n)]
    if kind < 0.35:
        return [rng.choice([1, 2, 2, 3, 3, 3]) * scale for i in range(n)]
    return [bell() * scale for i in range(n)]


for case in range(220):
    n = rng.choice([2, 2, 3, 4, 5, 6, 8, 10, 15])
    scale = 10.0 ** rng.choice([0, 0, 0, 1, -3, 5, -80, -100, -150, -160, -165, 100, 150, 155, 160, 200, -200, 300])
    x = values(n, scale)
    if rng.random() < 0.5:
        y = [v * rng.uniform(-2, 2) + bell() * scale for v in values(n, scale)] if rng.random() < 0.5 else values(n, scale)
    else:
        y = [rng.uniform(0.5, 1.5) * v + (bell() * 0.1) * scale if not isinstance(v, F) else v * 2 + 1 for v in x]
    print("case", case, x, y)
    show("covariance", lambda: st.covariance(x, y))
    show("correlation", lambda: st.correlation(x, y))
    show("correlation ranked", lambda: st.correlation(x, y, method="ranked"))
    show("linear_regression", lambda: st.linear_regression(x, y))
    show("linear_regression proportional", lambda: st.linear_regression(x, y, proportional=True))
    if rng.random() < 0.3:
        show("correlation swapped", lambda: st.correlation(y, x))
        show("linear_regression swapped", lambda: st.linear_regression(y, x))
