# heapq step by step: every comparison each function makes, in order (items whose < is logged),
# every key called, and where the heap's items end up; over random sizes and values with many
# ties, NaN among floats, keys, reverse merges, iterators that run out early, and errors raised
# from inside a comparison. nsmallest and nlargest sort what they keep, and Snippy's sort compares
# in another order than CPython's (the same answers where the order is consistent): for them the
# answers and the keys called, not the comparisons.
import heapq
import random

log = []

class Item:
    __slots__ = ("v", "tag")
    def __init__(self, v, tag):
        self.v = v
        self.tag = tag
    def __lt__(self, other):
        log.append(f"{self.tag}<{other.tag}")
        return self.v < other.v
    def __repr__(self):
        return f"{self.v}{self.tag}"

def items(values):
    return [Item(v, chr(97 + i % 26) + str(i // 26)) for i, v in enumerate(values)]

def flush(label, result):
    print(label, result, " ".join(log))
    log.clear()

def flushKeys(label, result):
    print(label, result, " ".join(e for e in log if e.startswith("key:")))
    log.clear()

rng = random.Random(7)
for trial in range(250):
    size = rng.randint(0, 24)
    span = rng.choice([2, 3, 5, 50])
    values = [rng.randint(0, span) for _ in range(size)]
    h = items(values)
    heapq.heapify(h)
    flush("heapify", h)
    for v in [rng.randint(0, span) for _ in range(rng.randint(0, 4))]:
        heapq.heappush(h, Item(v, "p"))
        flush("push", h)
    for _ in range(rng.randint(0, 4)):
        if h:
            flush("pop", (heapq.heappop(h), h))
    for v in [rng.randint(0, span) for _ in range(2)]:
        if h:
            flush("replace", (heapq.heapreplace(h, Item(v, "r")), h))
        flush("pushpop", (heapq.heappushpop(h, Item(v, "q")), h))
    m = items(values)
    heapq.heapify_max(m)
    flush("heapify_max", m)
    heapq.heappush_max(m, Item(rng.randint(0, span), "P"))
    flush("push_max", m)
    if m:
        flush("pop_max", (heapq.heappop_max(m), m))
    if m:
        flush("replace_max", (heapq.heapreplace_max(m, Item(rng.randint(0, span), "R")), m))
    flush("pushpop_max", (heapq.heappushpop_max(m, Item(rng.randint(0, span), "Q")), m))
    n = rng.choice([0, 1, 2, 3, size // 2, size, size + 1, -1])
    flushKeys("nsmallest", heapq.nsmallest(n, items(values)))
    flushKeys("nlargest", heapq.nlargest(n, items(values)))
    flushKeys("nsmallest-iter", heapq.nsmallest(n, iter(items(values))))
    flushKeys("nlargest-iter", heapq.nlargest(n, iter(items(values))))
    def key(it):
        log.append("key:" + it.tag)
        return Item(it.v % 3, it.tag)
    flushKeys("nsmallest-key", heapq.nsmallest(n, iter(items(values)), key=key))
    flushKeys("nlargest-key", heapq.nlargest(n, items(values), key=key))
    parts = [sorted(items([rng.randint(0, span) for _ in range(rng.randint(0, 5))]), key=lambda i: i.v) for _ in range(rng.randint(0, 4))]
    log.clear()
    flush("merge", list(heapq.merge(*parts)))
    flush("merge-key", list(heapq.merge(*[iter(p) for p in parts], key=key)))
    flush("merge-rev", list(heapq.merge(*[p[::-1] for p in parts], reverse=True)))
    flush("merge-rev-key", list(heapq.merge(*[sorted(p, key=lambda i: i.v % 3, reverse=True) for p in parts], key=key, reverse=True)))

# NaN among floats: where a heap and the n best come out.
nan = float("nan")
for values in [[3.0, nan, 1.0, 2.0], [nan, 0.5, nan, -1.0, 2.0, nan], [1.0, 2.0, nan, 0.0, nan, 3.0, -2.0]]:
    h = list(values)
    heapq.heapify(h)
    print(h, [heapq.heappop(h) for _ in range(len(values))])
    print([heapq.nsmallest(1, values), heapq.nlargest(1, values)])
    print(list(heapq.merge(values[:2], values[2:])), list(heapq.merge(values[:2], values[2:], reverse=True)))

# A comparison that raises part way: what is left in the heap.
class Bad:
    def __init__(self, v):
        self.v = v
    def __lt__(self, other):
        if self.v == 13 or other.v == 13:
            raise ValueError("thirteen")
        return self.v < other.v
    def __repr__(self):
        return str(self.v)
for values in [[5, 3, 13, 1, 8, 2], [1, 2, 3, 13], [13, 1], [4, 9, 2, 7, 13, 6, 1]]:
    h = [Bad(v) for v in values]
    try:
        heapq.heapify(h)
    except ValueError as e:
        print("heapify", e, h)
    h = [Bad(v) for v in sorted(v for v in values if v != 13)]
    try:
        heapq.heappush(h, Bad(13))
    except ValueError as e:
        print("push", e, h)
    try:
        print(heapq.nsmallest(2, [Bad(v) for v in values]))
    except ValueError as e:
        print("nsmallest", e)
    try:
        print(list(heapq.merge([Bad(v) for v in values[:2]], [Bad(v) for v in values[2:]])))
    except ValueError as e:
        print("merge", e)

# Odd arguments: n of another type, keys that raise, things that are not iterable.
def boom(x):
    if x == 3:
        raise KeyError(x)
    return x
for call in [lambda: heapq.nsmallest("a", [1, 2]), lambda: heapq.nsmallest(2.0, [1, 2, 3]), lambda: heapq.nsmallest(5.0, [1, 2]),
             lambda: heapq.nsmallest(None, [1]), lambda: heapq.nsmallest(True, [3, 1]), lambda: heapq.nlargest(1.0, [3, 1]),
             lambda: heapq.nsmallest(2.0, iter([4, 1, 3])), lambda: heapq.nsmallest(2, 5), lambda: heapq.nlargest(2, [1, 2, 3, 4], key=boom),
             lambda: heapq.nsmallest(1, [1, 3], key=boom), lambda: heapq.nsmallest(1, []), lambda: heapq.nlargest(0, iter([1])),
             lambda: heapq.nsmallest(-3, iter([1, 2])), lambda: heapq.nsmallest(2, "hello"), lambda: heapq.nlargest(3, {5: 1, 2: 0, 9: 3}),
             lambda: heapq.nsmallest(2, [1, 2], None), lambda: heapq.nsmallest(n=2, iterable=[4, 3, 5]), lambda: heapq.nsmallest(2),
             lambda: heapq.nsmallest(), lambda: heapq.nsmallest(1, [1], None, 4), lambda: heapq.nsmallest(1, [1], bogus=3),
             lambda: list(heapq.merge([1, 3], 5)), lambda: list(heapq.merge()), lambda: list(heapq.merge([2], [1], [3], key=None)),
             lambda: list(heapq.merge([1, 2], [1, 2], bogus=1)), lambda: list(heapq.merge([5, 3], [4, 1], key=boom, reverse=True)),
             lambda: list(heapq.merge(iter([1, 4, 9]), (x for x in [2, 3]), [], [0, 10])), lambda: next(heapq.merge([1], [2])).__class__,
             lambda: type(heapq.merge([1])).__name__, lambda: heapq.nsmallest(3, [(1, "b"), (1, "a"), (0, "z"), (1, "a")])]:
    try:
        print(call())
    except Exception as e:
        print(type(e).__name__, e)
