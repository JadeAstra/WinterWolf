# A float is the same object as itself where CPython compares items (a NaN in a list is found,
# counted, removed; [x] == [x]), while == stays IEEE's (x == x is False) and match's values use ==.
# (Snippy's floats are values: a float is taken as the same object as one with the same bits, so
# two NaNs made apart, which are two objects in CPython, are left out here.)
import math
import operator
from collections import deque, Counter, OrderedDict

x = float("nan")
print(x is x, x == x, x != x, x is not x)
print([x] == [x], [x] <= [x], [x] >= [x], [x] != [x], (x,) == (x,), (1, x) != (1, x), [x, 1] < [x, 2], [[x]] == [[x]])
print(x in [x], x in (x,), x in {x}, x in {x: 1}, x in frozenset([x]), x in deque([x]), x not in [x])
print([x, 1, x].count(x), [1, x].index(x), (1, x).index(x), (x, x).count(x))
l = [1, x, 2]
l.remove(x)
print(l)
print({x: 1}[x], {x: 1}.get(x), {"k": x} == {"k": x}, {x} == {x}, {x: x} == {x: x}, deque([x]) == deque([x]), deque([x]).count(x))
s = {x}
s.discard(x)
print(s, len({x, x}))
d = {x: "a"}
d[x] = "b"
print(len(d), list(d.values()), d.pop(x), d)
print(operator.contains([x], x), operator.countOf([x, x], x), operator.indexOf([1, x], x), operator.eq(x, x), operator.is_(x, x))
print(math.nan is math.nan, [math.nan] == [math.nan], math.nan in [math.nan], math.nan == math.nan)
print(Counter([x, x])[x], list(OrderedDict([(x, 1)]).keys()) == [x])

a = 0.0
b = -0.0
print(a is b, a == b, [a] == [b], b is b, a is a)
f = 1e300 * 1e300
g = f
print(f is g, [f] == [g])

match x:
    case math.nan:
        print("matched nan")
    case _:
        print("nan does not match itself")
match [x]:
    case [y] if y is x:
        print("bound the same nan")

class Odd:
    def __eq__(self, other):
        return False
o = Odd()
match o:
    case o.__class__():
        print("class pattern")
print(o == o, [o] == [o], o in [o])

# Where CPython's library compares values with == (a Counter's ==, a dataclass's, NormalDist's,
# unittest's assertEqual), the same NaN is not equal to itself; where it compares items, it is.
from dataclasses import dataclass
from statistics import NormalDist
import unittest

@dataclass
class D:
    v: float

print(D(x) == D(x), Counter({"a": x}) == Counter({"a": x}), OrderedDict([(x, 1)]) == OrderedDict([(x, 1)]),
      NormalDist(x, 1) == NormalDist(x, 1), Counter({"a": x}) <= Counter({"a": x}))
t = unittest.TestCase()
for name, f in (("assertEqual", lambda: t.assertEqual(x, x)), ("assertListEqual", lambda: t.assertListEqual([x], [x])),
                ("assertAlmostEqual", lambda: t.assertAlmostEqual(x, x)), ("assertNotEqual", lambda: t.assertNotEqual(x, x)),
                ("assertIn", lambda: t.assertIn(x, [x])), ("assertCountEqual", lambda: t.assertCountEqual([x], [x])),
                ("assertDictEqual", lambda: t.assertDictEqual({1: x}, {1: x})), ("assertTupleEqual", lambda: t.assertTupleEqual((x,), (x,)))):
    try:
        f()
        print(name, "ok")
    except AssertionError as e:
        print(name, "AssertionError", e)
