# The quick ways of the Snippy speed plan's part 9: keys all ints, all floats with no NaN, or all
# strs are sorted by WinterWolf's own stable sort; the key of a plain def or lambda is called at
# once. Everything else goes the long way. Each must give CPython's order, ties included.

# Ints, floats and strs, each way round.
ints = [5, -3, 0, 2**62, -2**63, 7, 5, 0, -1]
print(sorted(ints), sorted(ints, reverse=True))
floats = [2.5, -0.0, 0.0, -1e300, 1e-300, float("inf"), float("-inf"), 0.0, -0.0]
print(sorted(floats), sorted(floats, reverse=True))
print([repr(x) for x in sorted([0.0, -0.0, 0.0, -0.0])], [repr(x) for x in sorted([0.0, -0.0, 0.0, -0.0], reverse=True)])
strs = ["b", "", "B", "ab", "a", "￿", "\U0001f600", "é", "é", "Z", "aa", "퟿", ""]
print([ord(s[0]) if s else -1 for s in sorted(strs)])
print([ord(s[0]) if s else -1 for s in sorted(strs, reverse=True)])

# Ties keep their order, with a key and reversed (stable both ways).
pairs = [(1, "a"), (0, "b"), (1, "c"), (2, "d"), (0, "e"), (1, "f")]
print(sorted(pairs, key=lambda p: p[0]))
print(sorted(pairs, key=lambda p: p[0], reverse=True))
print(sorted(pairs, key=lambda p: float(p[0])), sorted(pairs, key=lambda p: str(p[0]), reverse=True))
words = ["pear", "fig", "apple", "kiwi", "date", "plum", "lime"]
print(sorted(words, key=len), sorted(words, key=len, reverse=True))

# In place, and what sort gives back.
xs = [3, 1, 2]
print(xs.sort(), xs)
xs.sort(reverse=True)
print(xs)
ys = ["b", "a"]
ys.sort(key=lambda s: s)
print(ys)

# Keys the long way: mixed ints and floats, a NaN, bools, big ints, tuples, None in among,
# str subclasses, objects with __lt__.
print(sorted([3, 1.5, 2, 0.5, 2.0, 2]))
print(sorted([2**64, 5, -2**70, 3]), sorted([2**64, 2**65 + 1, 2**64 - 1]))
print(sorted([True, False, True, 0, 1]))
print(sorted([(2, "b"), (1, "z"), (2, "a")]))
nan = float("nan")
print(sorted([3.0, 1.0, 2.0]), len(sorted([3.0, nan, 1.0])))
class Word(str):
    pass
print(sorted([Word("b"), "a", Word("c")]))
class Rank:
    def __init__(self, n):
        self.n = n
    def __lt__(self, other):
        return self.n > other.n
    def __repr__(self):
        return "Rank(%d)" % self.n
print(sorted([Rank(1), Rank(3), Rank(2)]))
try:
    sorted([1, "a"])
except TypeError as e:
    print("TypeError", e)
try:
    sorted([1, None])
except TypeError as e:
    print("TypeError", e)
try:
    sorted(["a", 2], key=lambda v: v)
except TypeError as e:
    print("TypeError", e)

# Keys from every kind of callable: a def with a default (not a plain one), a builtin, a bound
# method, a class, a callable object, functools.cmp_to_key.
def by(v, plus=0):
    return -v + plus
print(sorted([1, 3, 2], key=by))
print(sorted(["b", "A", "c"], key=str.lower), sorted([-3, 1, -2], key=abs))
table = {"x": 3, "y": 1, "z": 2}
print(sorted(table, key=table.get), sorted(table, key=table.__getitem__, reverse=True))
print(sorted(["10", "9", "100"], key=int))
class Neg:
    def __call__(self, v):
        return -v
print(sorted([1, 3, 2], key=Neg()))
import functools
print(sorted([3, 1, 2], key=functools.cmp_to_key(lambda a, b: b - a)))
def kw_only(v, *, scale=2):
    return v * scale
print(sorted([2, -1, 3], key=kw_only))

# A key that raises: the error, the list as it was.
zs = [3, 1, 2]
def bad(v):
    if v == 2:
        raise ValueError("no 2")
    return v
try:
    zs.sort(key=bad)
except ValueError as e:
    print("ValueError", e, zs)

# Empty, one, all equal, already sorted, reversed, many.
print(sorted([]), sorted([7]), sorted([4, 4, 4]), sorted(range(5)), sorted(range(5, 0, -1)))
many = [(i * 7919) % 1009 for i in range(3000)]
s = sorted(many)
print(s[:5], s[-5:], all(s[i] <= s[i + 1] for i in range(len(s) - 1)))
by_last = sorted(range(3000), key=lambda i: many[i] % 10)
print(by_last[:8], by_last[-4:])
print(sorted("hello world"), sorted({3, 1, 2}), sorted({"b": 1, "a": 2}), sorted((3, 1)))
