# pprint: what fits on a line as repr, what does not laid out by its kind, at several widths,
# indents, depths, compact or not, sorted or not; every kind CPython lays out, subclasses with and
# without a __repr__ of their own, strings and bytes split, recursion, a format() of a subclass's,
# and the errors in CPython's words. Ids, which differ from run to run, are written as "N".
import collections
import dataclasses
import io
import pprint
import re
import types

def show(text):
    print(re.sub(r"id=\d+", "id=N", text))

data = {"name": "widget", "tags": ["alpha", "beta", "gamma"] * 4,
        "dims": {"w": 10, "h": 20, "d": list(range(14))}, "z": (1, 2), 3: "int key", 2.5: None}
for width in [80, 60, 40, 20, 1]:
    print(f"-- width {width}")
    show(pprint.pformat(data, width=width))
print("-- indent 4, compact")
show(pprint.pformat(data, width=40, indent=4, compact=True))
print("-- not sorted")
pprint.pp(data, width=50)
print("-- depth")
pprint.pprint(data, depth=1)
pprint.pprint(data, depth=2, width=40)
pprint.pprint([[[["deep"]]], (((1,),),)], depth=2)

# Mixed keys sort by type name where < fails; sets and frozensets sorted the same way.
pprint.pprint({1: "a", "b": 2, (3,): 3, None: 4, 2.5: 5}, width=30)
pprint.pprint(set(range(25)), width=40)
pprint.pprint(frozenset({"x", "y", "zz" * 10, 3}), width=30)
pprint.pprint({"z", 1, None, (2,)}, width=20)

# Tuples, empty and single.
pprint.pprint(((), (1,), [], {}, set(), frozenset(), "", b""))
pprint.pprint(("only one item, long enough to be laid out on lines of its own",), width=30)

# Strings: split at words, by lines, in brackets at the top level only.
long_text = "The quick brown fox jumps over the lazy dog. " * 4
pprint.pprint(long_text, width=40)
pprint.pprint({"text": long_text.strip(), "lines": "first line\nsecond line\nthird line that is quite long indeed\n"}, width=40)
pprint.pprint(["averyveryverylongwordwithnospacesatallinsideitjustletters", "x"], width=20)

# bytes and bytearray, in pieces of four.
pprint.pprint(b"abcdefghijklmnopqrstuvwxyz" * 3, width=30)
pprint.pprint(bytearray(b"0123456789" * 6), width=30)
pprint.pprint({"blob": bytes(range(40))}, width=40)

# The collections' kinds.
od = collections.OrderedDict((f"key{i}", i * i) for i in range(8))
pprint.pprint(od, width=40)
dd = collections.defaultdict(list, {"a": [1, 2, 3], "b": list(range(12))})
pprint.pprint(dd, width=40)
pprint.pprint(collections.Counter("abracadabra" * 3), width=30)
pprint.pprint(collections.ChainMap({"a": 1, "b": list(range(10))}, {"c": 3}), width=30)
pprint.pprint(collections.deque(range(20)), width=30)
pprint.pprint(collections.deque(range(20), maxlen=25), width=30)
pprint.pprint(collections.UserDict({"k": list(range(15))}), width=30)
pprint.pprint(collections.UserList(list(range(30))), width=30)
pprint.pprint(collections.UserString("word " * 20), width=30)
pprint.pprint([collections.OrderedDict(), collections.Counter(), collections.deque(), collections.defaultdict(int)])
pprint.pprint(types.SimpleNamespace(a=1, b=list(range(20)), c="text"), width=40)
pprint.pprint(types.MappingProxyType({"x": list(range(20))}), width=40)

# Dataclasses: field by field where their repr is dataclass's.
@dataclasses.dataclass
class Point:
    x: int
    y: int
    label: str = "a label that is long enough"
    hidden: list = dataclasses.field(default_factory=list, repr=False)
@dataclasses.dataclass
class Own:
    value: list
    def __repr__(self):
        return "Own(...)"
pprint.pprint(Point(1, 2), width=30)
pprint.pprint([Point(i, i * 2) for i in range(2)], width=50)
pprint.pprint(Own(list(range(40))), width=20)

# Subclasses: laid out as their base where they keep its __repr__, by their own where they have one.
class MyList(list):
    pass
class LoudList(list):
    def __repr__(self):
        return "LoudList!"
class MyDict(dict):
    pass
pprint.pprint(MyList(range(30)), width=30)
pprint.pprint(LoudList(range(30)), width=30)
pprint.pprint(MyDict(a=list(range(20))), width=30)

# Numbers, with underscores.
pprint.pprint([10**12, -1234567, 3.5, True, 2**70], underscore_numbers=True)
pprint.pprint({"big": 10**20}, underscore_numbers=True, width=10)

# Recursion.
loop = [1, 2]
loop.append(loop)
d = {"self": None}
d["self"] = d
show(pprint.pformat(loop))
show(pprint.pformat(d))
show(pprint.pformat([loop, list(range(30))], width=30))
show(pprint.saferepr(loop))
print(pprint.isrecursive(loop), pprint.isreadable(loop), pprint.isreadable(data), pprint.isreadable(object()))
print(pprint.saferepr({"b": 1, "a": [3, 2]}), pprint.saferepr("plain"))

# PrettyPrinter, its stream, its methods, a format() of a subclass's.
out = io.StringIO()
pp = pprint.PrettyPrinter(width=30, stream=out, indent=2)
pp.pprint(list(range(20)))
print(out.getvalue(), end="")
print(pp.pformat({"a": 1}), pp.isrecursive(loop), pp.isreadable([1, 2]), pp.format([1, 2], {}, 0, 0))
class Upper(pprint.PrettyPrinter):
    def format(self, object, context, maxlevels, level):
        if isinstance(object, str):
            return repr(object.upper()), True, False
        return super().format(object, context, maxlevels, level)
print(Upper().pformat(["one", ("two", {"three": "four"})]))
pprint.pprint({"stream": "given"}, stream=out)
print(repr(out.getvalue().splitlines()[-1]))

# Errors.
for kwargs in [{"indent": -1}, {"depth": 0}, {"width": 0}, {"indent": "x"}]:
    try:
        pprint.PrettyPrinter(**kwargs)
    except (ValueError, TypeError) as e:
        print(type(e).__name__, e)
print(sorted(pprint.__all__))
