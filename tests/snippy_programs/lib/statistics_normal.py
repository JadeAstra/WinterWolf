# statistics.NormalDist, checked against CPython 3.14 to the last digit: construction and its
# checks, the properties, pdf, cdf, inv_cdf (across the central part and both tails), zscore,
# quantiles, overlap, from_samples, samples with a seed, the arithmetic with constants and other
# NormalDists (subclasses too), equality, hashing, copies, slots and the error messages.
import copy
import math
import random
import statistics as st
from decimal import Decimal as D
from fractions import Fraction as F
from statistics import NormalDist as N

rng = random.Random(11)


def show(label, f):
    try:
        r = f()
        if isinstance(r, list):
            print(label, "->", "[" + ", ".join("%s %r" % (type(v).__name__, v) for v in r) + "]")
        else:
            print(label, "->", type(r).__name__, repr(r))
    except Exception as e:
        print(label, "->", type(e).__name__ + ":", e)


class SubN(N):
    pass


print("== construction")
for args in [(), (1,), (1, 2), (F(1, 3), D("2.5")), (True, False), (-0.0, -0.0), (1, -1), (1, "2"), ("1", 2), (None,), (1, None), (math.inf, math.inf),
             (math.nan, 1), (1, math.nan), (10**400,), (1, 2, 3), (2**53 + 1, 1)]:
    show("N%r" % (args,), lambda: N(*args))
show("N(mu=3)", lambda: N(mu=3))
show("N(sigma=3)", lambda: N(sigma=3))
show("N(x=3)", lambda: N(x=3))
show("SubN(1, 2)", lambda: SubN(1, 2))
n = N(100, 15)
show("properties", lambda: (n.mean, n.median, n.mode, n.stdev, n.variance))
show("N(1, 3).variance", lambda: N(1, 3).variance)
show("N(1, 0.1).variance", lambda: N(1, 0.1).variance)
show("slots", lambda: N.__slots__)
show("dict", lambda: n.__dict__)
show("set attribute", lambda: setattr(n, "x", 1))
show("set _mu", lambda: (setattr(copy.copy(n), "_mu", 5)))
show("getstate", lambda: n.__getstate__())
m = N(0, 1)
m.__setstate__((3, 4))
show("setstate", lambda: (m, m.mean))
show("names", lambda: (N.__name__, N.__module__, N.__qualname__))
show("mean property read only", lambda: setattr(n, "mean", 1))

print("== pdf cdf zscore")
for d in [N(), N(100, 15), N(-3, 0.25), N(0, 1e-300), N(1e300, 1e300), SubN(2, 3)]:
    for x in [0, 1, -1, 0.5, 100, 115, 85, -3.25, 1e-300, 1e300, 40, -40, F(1, 3), True, math.inf, -math.inf, math.nan, 2**60]:
        show("  %r x=%r pdf" % (d, x), lambda: d.pdf(x))
        show("  %r x=%r cdf" % (d, x), lambda: d.cdf(x))
        show("  %r x=%r zscore" % (d, x), lambda: d.zscore(x))
for x in [D(1), "1", None]:
    show("pdf %r" % (x,), lambda: N().pdf(x))
    show("cdf %r" % (x,), lambda: N().cdf(x))
    show("zscore %r" % (x,), lambda: N().zscore(x))
z = N(1, 0)
for meth in ["pdf", "cdf", "zscore", "inv_cdf"]:
    show("sigma 0 " + meth, lambda: getattr(z, meth)(0.5))
show("sigma 0 quantiles", lambda: z.quantiles())
show("sigma 0 overlap", lambda: z.overlap(N()))
show("overlap sigma 0", lambda: N().overlap(z))
show("sigma 0 zscore str", lambda: z.zscore("x"))

print("== inv_cdf")
ps = [0.5, 0.1, 0.9, 0.025, 0.975, 0.425, 0.575, 0.4249999, 0.5750001, 1e-10, 1 - 1e-10, 1e-300, 5e-324, 0.99999999999999989, 1e-16, 0.3, 0.7,
      F(1, 3), D("0.2"), True, 0, 1, -0.5, 1.5, math.nan, "0.5", None, 0.07, 0.93, 1e-5, 0.999999]
for p in ps:
    show("inv_cdf %r" % (p,), lambda: N().inv_cdf(p))
    show("inv_cdf %r N(100, 15)" % (p,), lambda: N(100, 15).inv_cdf(p))
for i in range(300):
    k = rng.random()
    if k < 0.3:
        p = rng.random()
    elif k < 0.5:
        p = rng.uniform(0.42, 0.58)
    elif k < 0.75:
        p = 10.0 ** rng.uniform(-300, -1)
    else:
        p = 1 - 10.0 ** rng.uniform(-16, -1)
    mu = rng.choice([0, 1.5, -100, 1e10])
    sigma = rng.choice([1, 0.5, 3, 1e-3])
    print("inv_cdf", repr(p), mu, sigma, repr(N(mu, sigma).inv_cdf(p)), repr(N(mu, sigma).cdf(p * 4 - 2)), repr(N(mu, sigma).pdf(p * 4 - 2)))

print("== quantiles and overlap")
show("quantiles", lambda: N(100, 15).quantiles())
show("quantiles 10", lambda: N().quantiles(10))
show("quantiles n=1", lambda: N().quantiles(n=1))
show("quantiles n=0", lambda: N().quantiles(n=0))
show("quantiles n=2.5", lambda: N().quantiles(2.5))
show("quantiles n=-2", lambda: N().quantiles(-2))
for a, b in [(N(2.4, 1.6), N(3.2, 2.0)), (N(), N()), (N(), N(1)), (N(0, 1), N(0, 2)), (N(0, 2), N(0, 1)), (N(5, 1), N(-5, 1)), (N(0, 1), N(100, 1)),
             (N(0, 1), N(1, 1e-10)), (N(0, 1), N(0, 1.0000001)), (SubN(1, 2), N(2, 3)), (N(1e300, 1), N(-1e300, 1)), (N(0, 1e-300), N(1e-300, 1e-300))]:
    show("overlap %r %r" % (a, b), lambda: a.overlap(b))
show("overlap 5", lambda: N().overlap(5))
show("overlap None", lambda: N().overlap(None))
for i in range(60):
    a = N(rng.uniform(-5, 5), rng.uniform(0.1, 4))
    b = N(rng.uniform(-5, 5), rng.choice([a.stdev, rng.uniform(0.1, 4)]))
    print("overlap", a, b, repr(a.overlap(b)), repr(b.overlap(a)))

print("== arithmetic")
a, b = N(10, 3), N(-2, 4)
s = SubN(1, 2)
for label, f in [("a + b", lambda: a + b), ("a - b", lambda: a - b), ("a + 5", lambda: a + 5), ("5 + a", lambda: 5 + a), ("a - 5", lambda: a - 5),
                 ("5 - a", lambda: 5 - a), ("a * 2", lambda: a * 2), ("2 * a", lambda: 2 * a), ("a * -2", lambda: a * -2), ("a / 2", lambda: a / 2),
                 ("a / -4", lambda: a / -4), ("2 / a", lambda: 2 / a), ("a * b", lambda: a * b), ("a / b", lambda: a / b), ("-a", lambda: -a), ("+a", lambda: +a),
                 ("a / 0", lambda: a / 0), ("a + 'x'", lambda: a + "x"), ("a + F(1,3)", lambda: a + F(1, 3)),
                 ("a * F(1,3)", lambda: a * F(1, 3)), ("a + D(1)", lambda: a + D(1)), ("a * D(2)", lambda: a * D(2)), ("a + True", lambda: a + True),
                 ("s + 1", lambda: s + 1), ("1 + s", lambda: 1 + s), ("1 - s", lambda: 1 - s), ("s - 1", lambda: s - 1), ("s * 2", lambda: s * 2),
                 ("s / 2", lambda: s / 2), ("-s", lambda: -s), ("+s", lambda: +s), ("s + a", lambda: s + a), ("a + s", lambda: a + s),
                 ("a + None", lambda: a + None), ("a * inf", lambda: a * math.inf), ("a * 0", lambda: a * 0), ("a * -0.0", lambda: a * -0.0),
                 ("a ** 2", lambda: a ** 2), ("a % 2", lambda: a % 2), ("a // 2", lambda: a // 2), ("a + [1]", lambda: a + [1]),
                 ("N(1, 3e200) + N(1, 4e200)", lambda: N(1, 3e200) + N(1, 4e200)), ("N(0, 3) - N(0, 4)", lambda: N(0, 3) - N(0, 4)),
                 ("a * 10**400", lambda: a * 10**400), ("a + 10**400", lambda: a + 10**400)]:
    show(label, f)
print("== compare and hash")
show("eq", lambda: (N(1, 2) == N(1, 2), N(1, 2) == N(1, 3), N(1, 2) == SubN(1, 2), N(1, 2) == 5, N(1, 2) != N(1, 2), N(1.0, 2) == N(1, 2.0)))
show("hash", lambda: (hash(N(1, 2)) == hash((1.0, 2.0)), hash(N()) == hash(N(0, 1)), hash(SubN(1, 2)) == hash(N(1, 2))))
show("lt", lambda: N() < N())
show("bool", lambda: bool(N(0, 0)))
show("set", lambda: len({N(), N(0, 1), N(1, 1), SubN(1, 1)}))
show("copy", lambda: (copy.copy(n), copy.deepcopy(n), type(copy.copy(s)).__name__, copy.copy(n) is n))
show("repr subclass", lambda: repr(SubN(F(1, 2), 3)))
show("str", lambda: str(N(1, 2)))

print("== from_samples and samples")
for data in [[1, 2, 3, 4], [1.5, 2.5, 10.25], [F(1, 3), F(1, 2), 2], [D(1), D(2), D(4)], [5], [], iter([1, 2, 3]), (x * 0.5 for x in range(7)), [2.5, 2.5],
             [True, False], ["a", "b"], [1e308, -1e308]]:
    show("from_samples", lambda: N.from_samples(data))
show("SubN.from_samples", lambda: SubN.from_samples([1, 2, 3]))
show("from_samples instance", lambda: n.from_samples([1, 2, 4]))
for seed in [0, 1, 42, 12345, 2**80, -7, 3.5, "seed", b"by", None]:
    if seed is None:
        continue
    show("samples seed %r" % (seed,), lambda: N(100, 15).samples(5, seed=seed))
show("samples SubN", lambda: SubN(0, 1).samples(3, seed=9))
show("samples 0", lambda: N().samples(0, seed=1))
show("samples -1", lambda: N().samples(-1, seed=1))
show("samples 2.5", lambda: N().samples(2.5, seed=1))
show("samples seed list", lambda: N().samples(2, seed=[1]))
show("samples positional seed", lambda: N().samples(2, 1))
random.seed(77)
show("samples module random", lambda: N(5, 2).samples(4))
show("samples sigma 0", lambda: N(5, 0).samples(2, seed=3))
show("samples big", lambda: [round(v, 9) for v in N(0, 1).samples(200, seed=5)][-5:])
