# The quick ways of the Snippy speed plan's part 8 (list.append, set.add, dict.get, `in`, d[k] = v
# and d[k] op= v), and what must still go the long way: subclasses, objects with methods of the
# same names, frozensets, unhashable keys, keys equal across types, and the errors.


def show(label, f):
    try:
        print(label, f())
    except Exception as e:
        print(label, type(e).__name__, e)


# append: lists, a list subclass with its own append, an object with one, what has none.
class LoggingList(list):
    def append(self, x):
        print("  LoggingList.append", x)
        super().append(x * 10)


class Appender:
    def __init__(self):
        self.got = []

    def append(self, x):
        self.got.append(("a", x))
        return "returned"

    def add(self, x):
        return "add " + repr(x)

    def get(self, k, d=None):
        return ("get", k, d)


a = []
r = a.append(1)
print("append", a, r)
ll = LoggingList([1])
ll.append(2)
print("subclass", ll, type(ll).__name__)
ap = Appender()
print("own append", ap.append(5), ap.got)
show("tuple append", lambda: (1, 2).append(3))
show("str append", lambda: "ab".append("c"))
show("append no args", lambda: [].append())
show("append two args", lambda: [].append(1, 2))
loops = []
for i in range(5):
    loops.append(i * i)
print("loop", loops)
aliased = loops.append
aliased(99)
print("bound", loops)

# add: sets, frozensets, a set subclass, an object with add.
s = set()
for v in [3, 1, 3, -1, 2**61 - 1, 2**61, 2**64, -2**63, 0, True, 1.0, "x", (1, 2)]:
    s.add(v)
print("set", sorted(s, key=repr), len(s))
show("frozenset add", lambda: frozenset([1]).add(2))
show("unhashable add", lambda: set().add([1]))
show("unhashable add dict", lambda: set().add({}))


class LoudSet(set):
    def add(self, x):
        print("  LoudSet.add", x)
        super().add(x)


ls = LoudSet()
print("empty set subclass", ls, repr(ls), str(ls))
ls.add(4)
print("set subclass", ls, 4 in ls)


class Frozen(frozenset):
    pass


print("frozenset subclass", Frozen([2]), Frozen(), repr(frozenset([3])), "%s" % LoudSet([5]))
print("own add", ap.add(7))


class Key:
    def __init__(self, v):
        self.v = v

    def __hash__(self):
        return hash(self.v)

    def __eq__(self, o):
        return isinstance(o, Key) and o.v == self.v or o == self.v

    def __repr__(self):
        return "Key(%r)" % (self.v,)


ks = {Key(1), Key(2)}
ks.add(Key(1))
print("own hash", len(ks), Key(2) in ks, 1 in ks, 3 in ks)
big = set(range(0, 20000, 7))
print("many", len(big), 7 in big, 8 in big, 19999 in big, 19998 in big, -7 in big)
hs = {2**61 - 1, 2**61 - 2, -1, -2}
print("hash edges", sorted(hs), 2**61 - 1 in hs, 0 in hs, -1 in hs, -2 in hs, hash(-1), hash(2**61 - 1), hash(2**61))

# get: dicts, a dict subclass with __missing__ (get does not call it), an own get.
d = {1: "one", "a": "A", (1, 2): "pair", None: "none", 2.5: "f"}
print("get", d.get(1), d.get("a"), d.get((1, 2)), d.get(None), d.get(2.5), d.get(9), d.get(9, "dflt"))
print("get equal keys", d.get(True), d.get(1.0), d.get(1 + 0j))
show("get unhashable", lambda: d.get([1]))
show("get no args", lambda: d.get())
show("get three args", lambda: d.get(1, 2, 3))


class Defaulting(dict):
    def __missing__(self, k):
        return "missing " + repr(k)


dd = Defaulting(x=1)
print("subclass get", dd.get("y"), dd["y"], dd.get("x"))


class OwnGet(dict):
    def get(self, k, d=None):
        return "OwnGet " + repr(k)


print("own get on subclass", OwnGet().get(3), OwnGet().get(3, 4))
print("own get", ap.get(1), ap.get(1, 2))
show("list get", lambda: [1].get(0))

# in: dict, set, frozenset, list, tuple, str, range, a class with __contains__, iteration only.
print("in", 1 in d, True in d, 1.0 in d, "a" in d, "b" in d, (1, 2) in d, None in d, 2 not in d)
print("in set", 3 in s, 3.0 in s, "x" in s, (1, 2) in s, "y" in s, True in s, 4 not in s)
fs = frozenset({1, "a"})
print("in frozenset", 1 in fs, "a" in fs, 2 in fs, True in fs)
print("in list", 2 in [1, 2], 2.0 in [1, 2], "2" in [1, 2], [1] in [[1]])
print("in str", "b" in "abc", "" in "abc", "bd" in "abcd", "x" not in "abc")
print("in range", 3 in range(5), 5 in range(5), 3.0 in range(5))
show("unhashable in dict", lambda: [1] in d)
show("unhashable in set", lambda: {} in s)
show("int in str", lambda: 1 in "abc")


class Box:
    def __contains__(self, x):
        print("  Box.__contains__", x)
        return x == 7


class Counted:
    def __iter__(self):
        return iter([1, 2, 3])


print("own contains", 7 in Box(), 8 in Box())
print("by iteration", 2 in Counted(), 5 in Counted())


class KeepingDict(dict):
    def __contains__(self, k):
        return k == "always"


print("dict subclass contains", "always" in KeepingDict(), "x" in KeepingDict(x=1))

# d[k] = v and d[k] op= v: dicts, lists, subclasses, missing keys.
c = {}
for w in ["a", "b", "a", "c", "a"]:
    c[w] = c.get(w, 0) + 1
print("counts", c)
n = {}
for i in range(-3, 4):
    n[i % 3] = n.get(i % 3, 0) + i
print("int counts", n)
n[True] = "t"
n[2.0] = "two"
print("equal keys", n)
lst = [0, 0, 0]
lst[1] = 5
lst[-1] += 2
print("list items", lst)
show("list out of range", lambda: lst.__setitem__(5, 1))
try:
    lst[7] += 1
except IndexError as e:
    print("list aug", e)
try:
    c["zz"] += 1
except KeyError as e:
    print("missing aug", repr(e))
dd["q"] += "!"
print("missing aug subclass", dd)


class Noisy(dict):
    def __setitem__(self, k, v):
        print("  Noisy.__setitem__", k, v)
        super().__setitem__(k, v)

    def __getitem__(self, k):
        print("  Noisy.__getitem__", k)
        return super().__getitem__(k)


nz = Noisy(a=1)
nz["a"] += 1
nz["b"] = 2
print("noisy", nz)
try:
    {}[[1]] = 2
except TypeError as e:
    print("unhashable set", e)
t = (1, 2)
try:
    t[0] = 3
except TypeError as e:
    print("tuple set", e)
st = "abc"
try:
    st[0] += "x"
except TypeError as e:
    print("str aug", e)
m = {"k": [1]}
m["k"] += [2]
print("list in dict aug", m)
big_d = {}
for i in range(3000):
    big_d[i * 7919 % 4096] = i
print("big dict", len(big_d), big_d[0], big_d.get(4095), big_d.get(5000, "none"))
sd = {}
for i in range(300):
    sd["k%d" % (i % 37)] = sd.get("k%d" % (i % 37), 0) + 1
print("str dict", len(sd), sd["k0"], sd["k36"], list(sd)[:3])
mixed = {}
mixed[1] = "int"
mixed["1"] = "str"
mixed[(1,)] = "tuple"
mixed[1.5] = "float"
mixed[1] = "int again"
print("mixed", mixed)

# Keys equal across kinds: a str, int, float or None and a key of another type equal to it are
# one key, whichever went in first, as CPython's.
from fractions import Fraction
eq = {1: "int", "s": "str", 0.5: "half", None: "none"}
print("found", eq.get(Fraction(1)), eq.get(Key(1)), eq.get(Key("s")), eq.get(1 + 0j), eq.get(Fraction(1, 2)), eq.get(Key(None)))
print("in", Fraction(1) in eq, Key(2) in eq, 2 + 0j in eq, Key("t") in eq)
eq[Fraction(1)] = "set by Fraction"
eq[Key("s")] = "set by Key"
eq[1 + 0j] = "set by complex"
print("updated", eq, len(eq))
other = {Key(1): "k", (1, 2): "t", Fraction(3): "f"}
print("other way", other.get(1), other.get(1.0), other.get(True), other.get(3), 3 in other, 4 in other, other.get((1, 2)))
other[1] = "set by int"
other[3.0] = "set by float"
other[True] = "set by bool"
print("other way set", list(other.values()), len(other))
del other[1]
print("deleted", 1 in other, Key(1) in other, len(other))
other[1] = "again"
print("again", list(other.keys())[-1] == 1, other[Key(1)], len(other))
few = {"a": 1}
few[Key("a")] = 2
few[Key("b")] = 3
print("few", few.get("a"), few.get("b"), len(few))
for i in range(40):
    few["x%d" % i] = i
few[Key("x7")] = "seven"
print("many", few["x7"], few.get(Key("x39")), len(few))
for i in range(30):
    del few["x%d" % i]
print("compacted", few.get(Key("x35")), few.get("b"), few.get(Key("a")), len(few))
cp = few.copy()
cp[Key("x36")] = "copied"
print("copy", cp["x36"], few["x36"], len(cp))
