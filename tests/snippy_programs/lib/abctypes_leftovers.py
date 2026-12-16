# Step 5's leftovers, as CPython 3.14 gives them: a class with a base twice, a deque and an
# OrderedDict that hold themselves, subclasses of deque with and without an __init__ of their
# own, namedtuple's error messages, and repr(object()).
import collections
from collections import deque, OrderedDict, namedtuple, defaultdict


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


# A base twice.
class A:
    pass


class A2(A):
    pass


def dup(*bases):
    class B(*bases):
        pass
    return B


err(lambda: dup(A, A))
err(lambda: dup(int, int))
err(lambda: dup(A, A2, A))
err(lambda: dup(object, object))
err(lambda: type("T", (A, A), {}))
err(lambda: type("T", (A2, A), {}).__mro__)
err(lambda: dup(A, A2))

# A deque that holds itself.
d = deque([1, 2])
d.append(d)
print(repr(d), str(d), d[2] is d, len(d))
d2 = deque([d])
print(d2)
e = deque(maxlen=3)
e.append(e)
e.append([e, 4])
print(e)
f = deque()
g = deque([f])
f.append(g)
print(f, g)
lst = [d]
print(lst)

# An OrderedDict that holds itself.
o = OrderedDict(a=1)
o["self"] = o
print(repr(o), str(o))
o2 = OrderedDict()
o2[1] = [o2, {"k": o2}]
print(o2)
p = OrderedDict(x=OrderedDict())
p["x"]["back"] = p
print(p)
dd = defaultdict(list)
dd["me"] = dd
print(dd)
c = collections.Counter(a=2)
print(c, OrderedDict(), OrderedDict(k=OrderedDict()))


class OD(OrderedDict):
    pass


od = OD(z=1)
od["s"] = od
print(od, OD(), OD(q=OD()))


# deque subclasses.
class D(deque):
    pass


x = D([1, 2, 3], 5)
print(x, repr(x), x.maxlen, type(x).__name__, isinstance(x, deque), len(x), list(x), x[1])
x.append(x)
print(x)
y = D("abc", maxlen=2)
print(y, D(), D(maxlen=0), D(iterable=[7]))
print(type(D([1]) * 2).__name__, type(D([1]) + D([2])).__name__, type(D([1]).copy()).__name__)
print(D([1]) * 2, D([1]) + deque([2]), D([1], 4).copy())
err(lambda: D(1))
err(lambda: D([1], -1))
err(lambda: D([1], 2, 3))
err(lambda: D(foo=1))


class D2(deque):
    def __init__(self, items, label):
        super().__init__(items)
        self.label = label


z = D2([1, 2], "lbl")
z.appendleft(0)
print(z, z.label, z.maxlen, z.pop(), z)


class D3(deque):
    def __init__(self, *a, **k):
        super().__init__(*a, **k)
        self.n = len(self)

    def __repr__(self):
        return f"D3<{list(self)}>"


w = D3(range(4), maxlen=3)
print(w, w.n, [w], str(w), w.maxlen)


class D4(deque):
    def append(self, v):
        super().append(v * 10)


q = D4()
q.append(1)
q.extend([2])
print(q, q == deque([10, 2]), deque([10, 2]) == q, q < deque([11]))
r = deque([1, 2])
r.__init__([3])
print(r)
r.__init__([4, 5, 6], 2)
print(r, r.maxlen)
D2.__init__(z, "q", "new")
print(z, z.label)

# namedtuple's errors.
for args, kw in [(("P", "x x"), {}), (("P", "1x"), {}), (("P", "def"), {}), (("1P", "x"), {}), (("P", "_x"), {}),
                 (("P", ["a", 3]), {}), (("P", "a, b, a"), {}), (("class", "a"), {}), (("P", "a b"), {"defaults": [1, 2, 3]}),
                 (("P", "a"), {"defaults": 5}), (("P", ""), {}), (("P", "a-b"), {}), (("P", "a b"), {"rename": True, "verbose": 1}),
                 (("P", ["x", "_y", "def", "x", "1"]), {"rename": True}), (("P",), {}), ((3, "a"), {}), (("P", 3), {}),
                 (("P", "a b"), {"defaults": iter([1])}), (("P", "a"), {"module": "mymod"})]:
    try:
        T = namedtuple(*args, **kw)
        print("made", T.__name__, T._fields, T._field_defaults, T.__module__)
    except Exception as ex:
        print(type(ex).__name__ + ":", ex)

P = namedtuple("P", "x y")
for fn in [lambda: P(1), lambda: P(1, 2, 3), lambda: P(1, z=2), lambda: P(1, x=2), lambda: P._make([1]), lambda: P._make([1, 2, 3]),
           lambda: P(1, 2)._replace(z=3), lambda: P(1, 2)._replace(z=3, w=4), lambda: P(), lambda: P(1, 2)._replace(1),
           lambda: P(1, 2).x, lambda: P(1, 2).q, lambda: P(1, 2).__replace__(x=5), lambda: P._make(iter([1, 2])),
           lambda: P(y=1, x=2), lambda: P(1, 2)._asdict(), lambda: setattr(P(1, 2), "x", 3), lambda: setattr(P(1, 2), "z", 3)]:
    err(fn)
Q = namedtuple("Q", "a b c d")
err(lambda: Q())
err(lambda: Q(1))
err(lambda: Q(1, 2, 3, 4, 5, 6))
err(lambda: Q(1, 2, 3, 4, b=2))
print(P.__doc__, P.x.__doc__, P.y.__doc__, repr(P(1, [2])), P(1, 2) == (1, 2))

# repr(object()).
s = repr(object())
print(s[:17], s.endswith(">"), str(object())[:17], object().__repr__()[:17], object.__repr__(A())[:20])


class Mod:
    __module__ = "builtins"


class Mod2:
    pass


Mod2.__module__ = "elsewhere"
print(repr(Mod())[:14], repr(Mod2())[:21], repr(A())[:20])

# More of a deque subclass: hashing, copies, += and its own attributes.
import copy
dq = D([1, 2, 3], 4)
print(list(iter(dq)), list(reversed(dq)), len(dq), bool(D()), 2 in dq, dq == [1, 2, 3], dq == D([1, 2, 3]), D.__mro__)
err(lambda: hash(dq))
err(lambda: hash(deque()))
print(deque.__hash__, type(copy.copy(dq)).__name__, copy.copy(dq), type(copy.deepcopy(dq)).__name__, copy.deepcopy(dq))
dq += [9]
dq.label = 3
print(type(dq).__name__, dq, dq.label, vars(dq))
