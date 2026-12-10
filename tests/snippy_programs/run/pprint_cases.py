# pprint over each kind it lays out, with every setting: width, indent, depth, compact, sort_dicts,
# underscore_numbers; the module's functions and PrettyPrinter's methods, a subclass's format(),
# recursion, readability, and the errors in CPython's words. Ids are written as "N".
import collections
import dataclasses
import io
import pprint
import re
import sys
import types

def show(text):
    print(re.sub(r"at 0x[0-9a-f]+", "at 0x", re.sub(r"id=\d+", "id=N", text)))

def each(obj, widths=(80, 30, 12, 1), **kw):
    for w in widths:
        print(f"-- width={w} {kw}")
        show(pprint.pformat(obj, width=w, **kw))

# ---- dicts: sorted or not, indent, compact (no effect on dicts), long keys, values laid out ----
d = {"beta": [1, 2, 3], "alpha": {"x": (1, 2), "y": "why"}, "gamma": list(range(12)), "delta": None}
each(d)
each(d, widths=(40, 20), indent=4)
each(d, widths=(40,), sort_dicts=False)
each(d, widths=(25,), indent=3, compact=True)
each({"a key that is far longer than the width": "and a value that is long too", "b": 1}, widths=(30,))
each({(1, 2): "tuple key", frozenset({3}): "frozenset key"}, widths=(20,))
each({i: chr(97 + i) * i for i in range(8)}, widths=(30,))
print(pprint.pformat({}), pprint.pformat({1: {}}, width=1), pprint.pformat({1: {2: {3: {}}}}, width=5))

# ---- lists and tuples: compact packs, indent pads after the bracket ----
nums = list(range(40))
each(nums, widths=(40, 10))
each(nums, widths=(40, 10), compact=True)
each(nums, widths=(40,), indent=4, compact=True)
each(nums, widths=(40,), indent=0)
each(tuple(range(15)), widths=(20,))
each(tuple(range(15)), widths=(20,), compact=True)
each(("a single item that is long",), widths=(10,))
each((["a nested list inside a one-item tuple", 2],), widths=(20,))
each([[1, 2, [3, 4, [5, 6, [7, 8]]]], "x" * 30], widths=(15,))
each([["ab", "cd"] * 6, ("ef",) * 7], widths=(25,), compact=True)
each([[]] * 5 + [()] * 3, widths=(8,), compact=True)
each(["word " * 10, "x"], widths=(20,), compact=True)

# ---- depth: dicts {...}, lists [...], tuples (...), and readability ----
deep = {"l": [1, [2, [3, [4]]]], "t": (1, (2, (3,))), "d": {"a": {"b": {"c": {}}}}, "s": {1, 2}, "e": []}
for depth in [1, 2, 3, 4]:
    print(f"-- depth {depth}")
    print(pprint.pformat(deep, depth=depth))
    print(pprint.pformat(deep, depth=depth, width=20))
print(pprint.pformat([(1,), (1, 2), [], ()], depth=1), pprint.pformat([(1,), (1, 2)], depth=2))
print(pprint.pformat(collections.OrderedDict(a=[1, [2]]), depth=1), pprint.pformat(collections.deque([[1]]), depth=1))

# ---- sets and frozensets: sorted, mixed types by type name ----
each(set(range(30, 0, -3)), widths=(80, 20))
each(frozenset("abcdefghijkl"), widths=(80, 20))
each(frozenset(), widths=(1,))
each({1, "a", 2.5, None, (1,), b"x"}, widths=(15,))
each({3, 1.5, True, 2}, widths=(5,))
class MySet(set):
    pass
class MyFrozen(frozenset):
    pass
each(MySet(range(12)), widths=(80, 20))
each(MyFrozen(range(12)), widths=(80, 20))
each([{"a", "b"}, frozenset({"c"})], widths=(10,))

# ---- strings: split at spaces, by lines, a tuple's brackets at the top level only ----
text = "Lorem ipsum dolor sit amet, consectetur adipiscing elit, sed do eiusmod tempor incididunt."
each(text, widths=(80, 30, 15, 5))
each([text], widths=(30,))
each({"k": text}, widths=(30,))
each("line one\nline two that is longer\n\nline four\n", widths=(15,))
each("no_spaces_at_all_in_this_one_at_all", widths=(10,))
each("tabs\tand\ttabs\tand\ttabs", widths=(10,))
each("quote's \"both\" kinds and \\ backslash " * 2, widths=(20,))
each("ünïcödé text with é and ß " * 3, widths=(25,))
each("   leading spaces and trailing   ", widths=(10,))
each("", widths=(1,))
each(["x" * 10, "y y y y y y y y y y y"], widths=(9,), compact=True)
class MyStr(str):
    pass
each(MyStr("a subclass of str with spaces in it"), widths=(15,))

# ---- bytes and bytearray ----
each(bytes(range(32)), widths=(80, 30, 10))
each(b"hello world, this is bytes", widths=(12,))
each(b"abcd", widths=(1,))
each(b"abcde", widths=(1,))
each([b"0123456789abcdef"], widths=(10,))
each(bytearray(b"0123456789abcdefghij"), widths=(80, 20, 1))
each(bytearray(), widths=(1,))
each({"b": bytearray(b"xyz" * 8)}, widths=(20,))

# ---- numbers, underscore_numbers ----
big = [12345678, -9876543210, 3.25, 10**25, True, False, 0, -1, 1e20, complex(1, 2)]
print(pprint.pformat(big), pprint.pformat(big, underscore_numbers=True))
class MyInt(int):
    pass
class OwnInt(int):
    def __repr__(self):
        return "OwnInt!"
print(pprint.pformat([MyInt(1234567), OwnInt(5)], underscore_numbers=True))
print(pprint.pformat({10**6: 10**7}, underscore_numbers=True, width=5))
print(pprint.saferepr(10**8), pprint.PrettyPrinter(underscore_numbers=True).pformat(10**8))

# ---- the collections ----
od = collections.OrderedDict((f"k{i}", list(range(i))) for i in range(6))
each(od, widths=(80, 30))
each(od, widths=(30,), sort_dicts=False, indent=2)
each(collections.OrderedDict(), widths=(1,))
dd = collections.defaultdict(list, {"z": [1] * 10, "a": "text"})
each(dd, widths=(80, 30))
each(dd, widths=(30,), indent=3)
each(collections.defaultdict(None, {1: 2, 3: 4}), widths=(10,))
each(collections.defaultdict(int), widths=(1,))
cnt = collections.Counter("mississippi missouri")
each(cnt, widths=(80, 20))
each(cnt, widths=(20,), indent=4)
each(collections.Counter(), widths=(1,))
cm = collections.ChainMap({"a": 1, "b": list(range(10))}, {}, {"c": "see"})
each(cm, widths=(80, 30))
each(collections.ChainMap(), widths=(1,))
each(collections.ChainMap({}), widths=(1,))
each(collections.ChainMap({"x": 1}), widths=(5,))
each(collections.deque("abcdefghijklmnop"), widths=(80, 20))
each(collections.deque(range(12), maxlen=12), widths=(80, 20))
each(collections.deque([], maxlen=3), widths=(1,))
each(collections.deque(range(12), maxlen=20), widths=(20,), compact=True)
each(collections.UserDict({"b": 2, "a": list(range(10))}), widths=(80, 20))
each(collections.UserList(range(20)), widths=(80, 20))
each(collections.UserString("some text in a user string"), widths=(80, 10))
each(collections.UserDict(), widths=(1,))
class MyOD(collections.OrderedDict):
    pass
class MyCounter(collections.Counter):
    pass
class MyDeque(collections.deque):
    pass
class MyDD(collections.defaultdict):
    pass
class MyCM(collections.ChainMap):
    pass
class MyUD(collections.UserDict):
    pass
for o in [MyOD(a=list(range(10))), MyCounter("abcabcab"), MyDD(list, a=list(range(10))),
          MyCM({"a": list(range(10))}), MyUD(a=list(range(10)))]:
    each(o, widths=(20,))

# ---- SimpleNamespace, mappingproxy, dataclasses ----
ns = types.SimpleNamespace(alpha=1, beta=list(range(15)), gamma="g", delta={"x": 1})
each(ns, widths=(80, 30))
each(ns, widths=(30,), indent=4)
each(types.SimpleNamespace(), widths=(1,))
class MyNS(types.SimpleNamespace):
    pass
each(MyNS(a=list(range(15))), widths=(20,))
selfns = types.SimpleNamespace(a=1)
selfns.me = selfns
show(pprint.pformat(selfns))
show(pprint.pformat(selfns, width=5))
mp = types.MappingProxyType({"b": list(range(10)), "a": 1})
each(mp, widths=(80, 20))
each(types.MappingProxyType({}), widths=(1,))

@dataclasses.dataclass
class Point:
    x: int
    y: int
    note: str = "a note that is long enough to split"
    secret: list = dataclasses.field(default_factory=lambda: [1, 2, 3], repr=False)
@dataclasses.dataclass
class Empty:
    pass
@dataclasses.dataclass(repr=False)
class NoRepr:
    a: int = 1
@dataclasses.dataclass
class Tree:
    name: str
    kids: list = dataclasses.field(default_factory=list)
@dataclasses.dataclass
class OwnRepr:
    a: list
    def __repr__(self):
        return "OwnRepr(" + "x" * 30 + ")"
each(Point(1, 2), widths=(80, 30, 10))
each(Point(1, 2), widths=(30,), indent=4)
each([Point(3, 4)], widths=(20,))
each(Empty(), widths=(1,))
each([Empty(), Empty()], widths=(5,))
show(pprint.pformat(NoRepr(), width=5))
each(Tree("root", [Tree("a", [Tree("a1")]), Tree("b")]), widths=(80, 30))
each(OwnRepr(list(range(30))), widths=(10,))
loopy = Tree("loop")
loopy.kids.append(loopy)
show(pprint.pformat(loopy))
show(pprint.pformat(loopy, width=10))
print(pprint.isreadable(Point(1, 2)), pprint.isrecursive(loopy))

# ---- subclasses of the builtins: by their base where they keep its __repr__ ----
class L(list):
    pass
class T(tuple):
    pass
class D(dict):
    pass
class LR(list):
    def __repr__(self):
        return "LR" + list.__repr__(self)
class DR(dict):
    def __repr__(self):
        return "DR!"
for o in [L(range(20)), T(range(20)), D(a=list(range(20))), LR(range(20)), DR(a=1)]:
    each(o, widths=(80, 20))

# ---- objects with their own reprs, classes, functions ----
class Thing:
    def __repr__(self):
        return "Thing(" + "t" * 40 + ")"
each([Thing(), Thing()], widths=(30,))
print(pprint.pformat([int, str, None, Ellipsis, NotImplemented]))
print(pprint.isreadable([int]), pprint.isreadable([None, 1.5, "s", b"b", bytearray(b"x"), True, 1j]))

# ---- recursion ----
a = [1, 2]
a.append(a)
b = {"k": 1}
b["self"] = b
b["list"] = [b]
t = (a, a)
for obj in [a, b, t, [a, b], {"x": a}]:
    show(pprint.pformat(obj))
    show(pprint.pformat(obj, width=10))
    show(pprint.saferepr(obj))
    print(pprint.isrecursive(obj), pprint.isreadable(obj))
shared = [1, 2]
notloop = [shared, shared, {"a": shared}]
print(pprint.pformat(notloop), pprint.isrecursive(notloop), pprint.isreadable(notloop))
s = set()
od2 = collections.OrderedDict()
od2["me"] = od2
show(pprint.pformat(od2, width=5))

# ---- saferepr, isreadable, isrecursive ----
class Plain:
    pass
for obj in [{"b": 2, "a": 1}, {1, 2}, [1, (2, 3)], "s", 1.5, None, {"a": Plain()}, (1,), (), [], {}, b"x",
            [float("nan"), float("inf")], collections.OrderedDict(a=1), {2: [], 1: ()}]:
    print(re.sub(r"0x[0-9a-f]+", "0x", pprint.saferepr(obj)), pprint.isreadable(obj), pprint.isrecursive(obj))
print(pprint.saferepr({"z": {"y": {"x": 1}}}))

# ---- PrettyPrinter: arguments, methods, stream ----
out = io.StringIO()
p = pprint.PrettyPrinter(2, 30, 3, out, compact=True, sort_dicts=False, underscore_numbers=True)
p.pprint({"z": list(range(20)), "a": 10**6, "n": [[[["deep"]]]]})
print(out.getvalue(), end="")
print(p.pformat([1, 2]), p.isreadable([1, 2]), p.isrecursive(a), p.isreadable(a))
print(p.format([1, 2], {}, 0, 0), p.format({"b": 1, "a": 2}, {}, 1, 1), p.format(12345, {}, 0, 0))
pprint.pprint([1, 2], out)
pprint.pprint([3, 4], stream=out, width=3)
print(repr(out.getvalue()[-20:]))
pprint.pp({"b": 1, "a": 2})
pprint.pp({"b": 1, "a": 2}, sort_dicts=True)
pprint.pp({"b": 1, "a": list(range(30))}, None, 2, 40)
pprint.pprint({"b": 1, "a": 2}, sort_dicts=False)
print(pprint.pformat(object=[1], width=1), end="|\n")
pprint.pprint(object=[2])

class Upper(pprint.PrettyPrinter):
    def format(self, object, context, maxlevels, level):
        if isinstance(object, str):
            return repr(object.upper()), True, False
        return super().format(object, context, maxlevels, level)
print(Upper().pformat(["one", ("two", {"three": "four"})]))
print(Upper(width=10).pformat(["one", ("two", {"three": "four"})]))
class Hidden(pprint.PrettyPrinter):
    def format(self, object, context, maxlevels, level):
        if isinstance(object, int) and object > 100:
            return "<big>", False, False
        return pprint.PrettyPrinter.format(self, object, context, maxlevels, level)
h = Hidden(width=20)
print(h.pformat([1, 1000, [2000, 3]]), h.isreadable([1, 1000]), h.isreadable([1, 2]))
class Counting(pprint.PrettyPrinter):
    calls = 0
    def format(self, object, context, maxlevels, level):
        Counting.calls += 1
        return super().format(object, context, maxlevels, level)
cp = Counting(width=10)
cp.pformat([[1, 2], [3, 4]])
print(Counting.calls > 0)

# ---- errors ----
for args, kw in [((-1,), {}), ((), {"depth": 0}), ((), {"depth": -2}), ((), {"width": 0}), ((), {"indent": "x"}),
                 ((), {"bogus": 1}), ((1, 2, 3, None, 5), {}), ((), {"width": "w"})]:
    try:
        pprint.PrettyPrinter(*args, **kw)
        print("no error", args, kw)
    except (ValueError, TypeError) as e:
        print(type(e).__name__, e)
for f in [lambda: pprint.pformat(), lambda: pprint.pformat(1, 2, 3, 4, 5), lambda: pprint.pformat(1, bogus=2),
          lambda: pprint.pprint([1], None, 1, 80, None, 6), lambda: pprint.saferepr(), lambda: pprint.isreadable(1, 2)]:
    try:
        f()
    except TypeError as e:
        print("TypeError", e)
print(pprint.pformat([1, 2], width=-5), pprint.pformat("ab cd", width=-1))
print(pprint.pformat([1, [2, 3]], indent=0, width=1))
print(pprint.pformat({"a": [1, 2]}, indent=0, width=1))
print(sorted(pprint.__all__), pprint.PrettyPrinter.__name__, type(pprint.PrettyPrinter()).__module__)
for f in [lambda: pprint.pformat(1, 2, indent=3), lambda: pprint.pformat(1, widht=5), lambda: pprint.PrettyPrinter(indent=-1, width="w"),
          lambda: pprint.PrettyPrinter(depth="x"), lambda: pprint.PrettyPrinter(width=2.5).pformat(list(range(5))),
          lambda: pprint.pp(), lambda: pprint.pp(1, bogus=1), lambda: pprint.PrettyPrinter(1, indent=2),
          lambda: pprint.PrettyPrinter(compact=1, sort_dicts=0).pformat({"b": [1] * 30, "a": 1}),
          lambda: pprint.PrettyPrinter(depth=2.5).pformat([[[[1]]]]), lambda: pprint.pformat([1], object=2)]:
    try:
        print(repr(f()))
    except (TypeError, ValueError) as e:
        print(type(e).__name__, e)
