# random: subclasses whose random() gives numbers chosen here, to see each function's steps where
# a seeded stream rarely goes: the bounds of rejection, the floor of a log, a zero, a one.
import random, warnings

class Scripted(random.Random):
    def __init__(self, values):
        self.values = list(values)
        self.used = 0
        super().__init__(1)
    def random(self):
        self.used += 1
        return self.values.pop(0)

def show(label, values, f):
    s = Scripted(values)
    try:
        v = f(s)
    except Exception as e:
        v = "%s: %s" % (type(e).__name__, e)
    print(label, repr(v), "used", s.used)

# randbelow from random() alone: the limit below which a draw is kept, and the value's reduction.
for n in (1, 2, 3, 5, 7, 10, 1000003, 2**52 + 1, 2**53 - 1):
    show("randrange(%d)" % n, [1 - 2**-53, 1 - 2 * 2**-53, 1 - 3 * 2**-53, 1 - 5 * 2**-53, 0.5, 0.25, 0.123456789, 0.0], lambda s: [s.randrange(n) for i in range(3)])
with warnings.catch_warnings(record=True) as w:
    warnings.simplefilter("always")
    show("randrange(2**53)", [0.5], lambda s: s.randrange(2**53))
    show("randrange(2**60)", [0.3], lambda s: s.randrange(2**60))
    show("randrange(2**53 + 1)", [0.3], lambda s: s.randrange(2**53 + 1))
    show("randrange(10**400)", [0.3], lambda s: s.randrange(10**400))
    print([(x.category.__name__, str(x.message)) for x in w])
show("choice", [0.3, 0.6, 0.9], lambda s: s.choice("abcd"))
show("shuffle", [0.3, 0.6, 0.9, 0.1, 0.2], lambda s: (lambda x: (s.shuffle(x), x)[1])([1, 2, 3, 4]))
show("sample", [0.3, 0.6, 0.9, 0.1, 0.2], lambda s: s.sample(range(10), 3))
show("randint", [0.999, 0.0], lambda s: [s.randint(1, 6), s.randint(1, 6)])
show("choices", [0.0, 0.5, 0.99999], lambda s: s.choices("abc", k=3))
show("choices w", [0.0, 0.5, 1 - 2**-53], lambda s: s.choices("abc", [1, 1, 0], k=3))
show("choices cum", [0.0, 0.25, 0.5, 0.75], lambda s: s.choices("abcd", cum_weights=[1, 2, 3, 4], k=4))
show("uniform", [0.0, 1 - 2**-53], lambda s: [s.uniform(1, 2), s.uniform(1, 2)])
show("triangular", [0.0, 0.5, 0.3, 0.7, 1 - 2**-53], lambda s: [s.triangular(0, 1, 0.3) for i in range(5)])
show("expovariate", [0.0, 0.5], lambda s: [s.expovariate(2), s.expovariate(2)])
show("paretovariate", [0.0, 0.5, 1 - 2**-53], lambda s: [s.paretovariate(2) for i in range(3)])
show("paretovariate overflow", [1 - 2**-53], lambda s: s.paretovariate(0.001))
show("weibullvariate", [0.0, 0.5], lambda s: [s.weibullvariate(1, 2), s.weibullvariate(1, 2)])
show("weibullvariate zero", [0.0], lambda s: s.weibullvariate(1, -1))
show("normalvariate", [0.0, 0.0, 0.5, 0.5], lambda s: s.normalvariate())
show("normalvariate 2", [0.9, 0.3, 0.1, 0.9], lambda s: s.normalvariate())
show("gauss", [0.0, 0.0, 0.25, 0.5], lambda s: [s.gauss() for i in range(4)])
show("lognormvariate", [0.9, 0.3, 0.1, 0.9], lambda s: s.lognormvariate(1, 1))
show("lognormvariate big", [1 - 2**-53, 0.0], lambda s: s.lognormvariate(700, 1))
show("vonmises", [0.0, 0.0, 0.6], lambda s: s.vonmisesvariate(1, 1))
show("vonmises 2", [0.5, 0.5, 0.4], lambda s: s.vonmisesvariate(1, 1))
show("vonmises 3", [0.9, 0.99, 0.1, 0.1, 0.9], lambda s: s.vonmisesvariate(-1, 100))
show("vonmises uniform", [0.25], lambda s: s.vonmisesvariate(1, 0))
show("gamma big", [1e-8, 0.99999999, 0.5, 0.5], lambda s: s.gammavariate(3, 1))
show("gamma one", [0.0, 0.5], lambda s: [s.gammavariate(1, 2), s.gammavariate(1, 2)])
show("gamma small", [0.0, 0.0, 0.99, 0.0, 0.5, 0.5], lambda s: s.gammavariate(0.5, 1))
show("gamma small 2", [0.9, 0.9, 0.95, 0.01], lambda s: s.gammavariate(0.5, 1))
show("beta zero", [0.0], lambda s: s.betavariate(1, 1))
show("binomial one", [0.29, 0.31, 0.3], lambda s: [s.binomialvariate(1, 0.3) for i in range(3)])
show("binomial zero u", [0.0], lambda s: s.binomialvariate(5, 0.3))
show("binomial btrs zero", [0.0], lambda s: s.binomialvariate(100, 0.5))
show("binomial btrs edge", [0.5, 0.5, 0.0001, 0.5, 0.9999, 0.5, 0.3, 0.95, 0.3, 0.02], lambda s: s.binomialvariate(100, 0.5))
show("binomial btrs v0", [0.6, 0.0, 0.3, 0.9], lambda s: s.binomialvariate(100, 0.5))
show("binomial inf", [0.6, 0.6], lambda s: s.binomialvariate(float("inf"), 0.5))
show("binomial inf 2", [0.3, 0.6], lambda s: s.binomialvariate(float("inf"), 0.5))
show("binomial nan n", [0.3], lambda s: s.binomialvariate(float("nan"), 0.5))
show("binomial nan p", [0.3], lambda s: s.binomialvariate(10, float("nan")))
show("binomial p>0.5", [0.1, 0.5, 0.9, 0.2], lambda s: s.binomialvariate(10.0, 0.9))
show("binomial big n", [0.4, 0.5, 0.6, 0.7], lambda s: s.binomialvariate(2**70, 0.5))
show("binomial huge n", [0.4, 0.5, 0.6, 0.7], lambda s: s.binomialvariate(10**30, 0.25))

# The geometric way's floor of log2(u) / log2(1 - p), where the natural log would give one more.
for p, u in [(0.5, 0.12500000000000003), (0.5, 0.06250000000000001), (0.5, 0.015625000000000007), (0.25, 0.31640625000000006),
             (0.25, 0.23730468750000006), (0.25, 0.10011291503906253), (0.25, 0.05631351470947267)]:
    for n in range(1, 12):
        if n * p < 10:
            show("geometric %r %r %d" % (p, u, n), [u, 1e-300, 1e-300], lambda s: s.binomialvariate(n, p))

# A random() that gives other numbers than floats.
show("random int", [0, 0, 0], lambda s: [s.randrange(10), s.choice("ab"), s.uniform(1, 2)])
show("random True", [True, False], lambda s: [s.random(), s.expovariate()])
