# pprint over random nested data from a fixed seed: lists, tuples, dicts, sets, frozensets, strings
# with spaces and line ends, bytes, bytearrays, numbers, deques, OrderedDicts, Counters, defaultdicts
# and namespaces, each laid out at several widths with a random indent, depth, compact,
# sort_dicts and underscore_numbers; each with its readability and saferepr.
import collections
import pprint
import random
import sys
import types

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 11)
WORDS = ["a", "an", "the", "quick", "brown", "fox", "jumps", "over", "lazy", "dog", "x" * 12, "end.\n", "tab\there", "é"]

def scalar():
    k = rng.randrange(9)
    if k == 0:
        return rng.randint(-10**rng.randint(1, 15), 10**rng.randint(1, 15))
    if k == 1:
        return rng.choice([0.5, -2.25, 1e100, 3.0, float("inf")])
    if k == 2:
        return rng.choice([None, True, False])
    if k == 3:
        return bytes(rng.randrange(256) for i in range(rng.randint(0, 20)))
    if k == 4:
        return bytearray(rng.randrange(97, 123) for i in range(rng.randint(0, 14)))
    if k == 5:
        return complex(rng.randint(-3, 3), rng.randint(-3, 3))
    return " ".join(rng.choice(WORDS) for i in range(rng.randint(0, 9)))

def key():
    k = rng.randrange(4)
    if k == 0:
        return rng.randint(-50, 50)
    if k == 1:
        return rng.choice(WORDS[:10]) + str(rng.randrange(10))
    if k == 2:
        return (rng.randrange(5), rng.choice("abc"))
    return rng.choice([None, 1.5, "k"])

def value(depth):
    if depth > 3 or rng.random() < 0.3:
        return scalar()
    n = rng.randint(0, 6)
    k = rng.randrange(12)
    if k < 3:
        return [value(depth + 1) for i in range(n)]
    if k == 3:
        return tuple(value(depth + 1) for i in range(rng.choice([0, 1, 1, n])))
    if k < 6:
        return {key(): value(depth + 1) for i in range(n)}
    if k == 6:
        return set(rng.randint(-99, 99) for i in range(n)) if rng.random() < 0.5 else set(rng.choice(WORDS) for i in range(n))
    if k == 7:
        return frozenset(key() for i in range(n)) if rng.random() < 0.3 else frozenset(range(n * 3))
    if k == 8:
        return collections.deque((value(depth + 1) for i in range(n)), maxlen=rng.choice([None, n, n + 2]))
    if k == 9:
        return collections.OrderedDict((rng.choice(WORDS) + str(i), value(depth + 1)) for i in range(n))
    if k == 10:
        return collections.Counter(rng.choice("abcdefg") for i in range(n * 3))
    return types.SimpleNamespace(**{f"f{i}": value(depth + 1) for i in range(n)})

for case in range(45):
    obj = value(0)
    print(f"==== case {case}: {pprint.isreadable(obj)} {pprint.isrecursive(obj)}")
    print(pprint.saferepr(obj))
    for width in rng.sample([1, 7, 15, 24, 40, 60, 80, 120], 3):
        kw = {"width": width}
        if rng.random() < 0.4:
            kw["indent"] = rng.randint(0, 4)
        if rng.random() < 0.3:
            kw["depth"] = rng.randint(1, 4)
        if rng.random() < 0.4:
            kw["compact"] = True
        if rng.random() < 0.3:
            kw["sort_dicts"] = False
        if rng.random() < 0.2:
            kw["underscore_numbers"] = True
        print(f"-- {kw}")
        print(pprint.pformat(obj, **kw))
