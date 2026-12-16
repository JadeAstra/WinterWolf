# random's distributions: for many seeds and parameters, the values each gives and how many
# words of the generator it used, checked against CPython 3.14. Each line holds one
# distribution's values for a run of seeds.
import random
from fractions import Fraction

def run(name, f, seeds, short=False):
    out = []
    for s in seeds:
        r = random.Random(s)
        v = f(r)
        out.append("%.15g" % v if short else repr(v))
        out.append(r.getstate()[1][-1])
    print(name, " ".join(str(x) for x in out))

seeds = range(40)
params = {
    "normalvariate": [(), (0, 1), (10, 2), (-3.5, 0.01), (1e10, 1e-5), (0, -1), (5, 0), (2, 3)],
    "gauss": [(), (0, 1), (10, 2), (-3.5, 0.01), (0, -1), (5, 0)],
    "lognormvariate": [(0, 1), (1, 0.5), (-2, 2), (3, 0.1)],
    "expovariate": [(), (1,), (2,), (0.01,), (-1.5,), (1e6,), (Fraction(1, 3),)],
    "vonmisesvariate": [(0, 1), (1, 2), (-10, 3), (100, 0.5), (3, 1e-6), (3, 1.1e-6), (2, 50), (0, 1e-3), (6, 0), (1, 700), (Fraction(1, 2), 4)],
    "gammavariate": [(2, 1), (1, 1), (0.5, 1), (0.1, 3), (7.5, 0.5), (1.0000001, 2), (0.999, 1), (100, 1), (1e-3, 1), (3, 2.5), (1e6, 1e-6), (Fraction(3, 2), 1)],
    "betavariate": [(2, 3), (0.5, 0.5), (1, 1), (5, 0.2), (0.01, 0.01), (30, 40)],
    "paretovariate": [(1,), (3,), (0.7,), (-2,), (1.5,), (20,), (0.05,)],
    "weibullvariate": [(1, 2), (3, 0.7), (0.5, 5), (2, -1.5), (1, 1), (10, 0.1)],
    "binomialvariate": [(), (1, 0.3), (10, 0.3), (100, 0.5), (10, 0.9), (1000, 0.01), (1000, 0.3), (50, 0.21), (1, 0.9),
                        (2, 0.5), (30, 1 / 3), (10**6, 0.4), (500, 0.99), (0, 0.5), (3, 1e-20), (25, 0.4), (20, 0.5),
                        (19, 0.5), (21, 0.5), (10**9, 1e-8), (10**9, 0.5), (40, 0.25), (10**12, 0.3), (10, 0), (10, 1),
                        (10.0, 0.5), (100.0, 0.5), (100.5, 0.3), (10, Fraction(1, 3)), (True, 0.5), (False, 0.5)],
    "uniform": [(0, 1), (-5, 5), (Fraction(1, 3), Fraction(2, 3)), (2**70, 2**70 + 2**20)],
    "triangular": [(), (0, 10, 3), (5, 1), (0, 1, 0), (0, 1, 1), (-2, 2, 1.5)],
}
for name, plist in params.items():
    for p in plist:
        # paretovariate through pow, whose last bit glibc rounds otherwise than correctly at times.
        run(name + repr(p), lambda r: getattr(r, name)(*p), seeds, name == "paretovariate")

# gauss keeps its second value for the next call; a seed or setstate drops it.
r = random.Random(3)
print("gauss pairs", [r.gauss() for i in range(7)], r.gauss_next)
r.seed(3)
print("after seed", r.gauss_next, r.gauss())
st = r.getstate()
a = [r.gauss() for i in range(3)]
r.setstate(st)
print("gauss state", a == [r.gauss() for i in range(3)], st[2])

# Many draws of the slower paths, summed.
r = random.Random(99)
fmt = lambda x: "%.12g" % x
print("binomial sums", sum(r.binomialvariate(100, 0.37) for i in range(400)), sum(r.binomialvariate(30, 0.2) for i in range(400)),
      sum(r.binomialvariate(10**7, 0.123) for i in range(100)), sum(r.binomialvariate(80, 0.75) for i in range(200)))
print("gamma sums", fmt(sum(r.gammavariate(0.3, 1) for i in range(500))), fmt(sum(r.gammavariate(4.5, 2) for i in range(500))))
print("vonmises sums", fmt(sum(r.vonmisesvariate(1, 4) for i in range(500))), fmt(sum(r.vonmisesvariate(2, 0.05) for i in range(500))))
# (sums to 12 digits: a sine or log one bit apart from glibc's would show in the 16th)
print("normal sums", fmt(sum(r.normalvariate() for i in range(1000))), fmt(sum(r.gauss() for i in range(1000))))
print("state after", r.getstate()[1][-1], r.random())
