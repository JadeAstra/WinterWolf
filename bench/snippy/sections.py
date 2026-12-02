# Snippy's speed beside CPython's, kind by kind (bench/snippy/compare.sh runs it in both): each
# section the same work in both, timed inside, best of three; "name ms" a line. Each takes about a
# tenth of a second in CPython 3.14.
import time


def timed(name, fn):
    best = None
    for _ in range(3):
        t = time.perf_counter()
        fn()
        took = time.perf_counter() - t
        best = took if best is None or took < best else best
    print(name, round(best * 1000, 2))


def int_loop():
    s = 0
    for i in range(1_500_000):
        s += i * 3 % 7
    return s


def float_loop():
    x = 0.0
    for i in range(1_000_000):
        x = x * 0.999 + i * 0.5
    return x


def f(a, b):
    return a + b


def calls():
    s = 0
    for i in range(700_000):
        s = f(s, i)
    return s


def kw_calls():
    def g(a, b=1, *, c=2):
        return a + b + c
    s = 0
    for i in range(300_000):
        s += g(i, c=3)
    return s


class Point:
    def __init__(self, x, y):
        self.x = x
        self.y = y

    def norm1(self):
        return abs(self.x) + abs(self.y)


def methods():
    p = Point(3, -4)
    s = 0
    for _ in range(500_000):
        s += p.norm1()
    return s


def objects():
    s = 0
    for i in range(300_000):
        p = Point(i, i + 1)
        s += p.x + p.y
    return s


def attributes():
    p = Point(1, 2)
    for i in range(700_000):
        p.x = p.y + i
    return p.x


def closures():
    def make(k):
        return lambda v: v + k
    add = make(3)
    s = 0
    for i in range(500_000):
        s = add(s)
    return s


def recursion():
    def fib(n):
        return n if n < 2 else fib(n - 1) + fib(n - 2)
    return fib(24)


def lists():
    xs = []
    for i in range(500_000):
        xs.append(i)
    s = 0
    for i in range(len(xs)):
        s += xs[i]
    return s


def comprehensions():
    s = 0
    for _ in range(20):
        s += sum([i * i for i in range(30_000) if i % 3])
    return s


def dicts():
    d = {}
    for i in range(300_000):
        d[i % 1000] = d.get(i % 1000, 0) + 1
    return len(d)


def str_dicts():
    words = ["w%d" % (i % 500) for i in range(200_000)]
    counts = {}
    for w in words:
        counts[w] = counts.get(w, 0) + 1
    return len(counts)


def sets():
    s = set()
    for i in range(300_000):
        s.add(i % 5000)
    n = 0
    for i in range(300_000):
        if i in s:
            n += 1
    return n


def generators():
    def gen(n):
        for i in range(n):
            yield i * 2
    return sum(gen(600_000))


def strings():
    out = []
    for i in range(150_000):
        out.append(str(i))
    s = ",".join(out)
    return len(s.split(",")) + s.count("9") + len(s.upper())


def fstrings():
    n = 0
    for i in range(200_000):
        n += len(f"{i}: {i * 0.5:.2f} [{i:>6}]")
    return n


def exceptions():
    n = 0
    for i in range(100_000):
        try:
            if i % 2:
                raise ValueError(i)
        except ValueError:
            n += 1
    return n


def sorting():
    xs = [(i * 7919) % 100_003 for i in range(200_000)]
    ys = sorted(xs)
    zs = sorted(xs, key=lambda v: -v)
    return ys[0] + zs[0]


def bigints():
    x = 1
    for i in range(1, 2000):
        x = x * i + 1
    return x.bit_length()


def tuples_unpack():
    s = 0
    pairs = [(i, i + 1) for i in range(200_000)]
    for a, b in pairs:
        s += a * b
    return s


import sys
sections = [("int loop", int_loop), ("float loop", float_loop), ("calls", calls), ("keyword calls", kw_calls),
                 ("methods", methods), ("objects made", objects), ("attributes set", attributes), ("closures", closures),
                 ("recursion", recursion), ("lists", lists), ("comprehensions", comprehensions), ("dicts", dicts),
                 ("str dicts", str_dicts), ("sets", sets), ("generators", generators), ("strings", strings),
                 ("f-strings", fstrings), ("exceptions", exceptions), ("sorting", sorting), ("bigints", bigints),
                 ("tuples unpacked", tuples_unpack)]
# One section by its name (each in a process of its own, as compare runs them: what native code a
# section's functions get can depend on what ran before), or all of them, in order.
for name, fn in sections:
    if len(sys.argv) < 2 or sys.argv[1] == name:
        timed(name, fn)
