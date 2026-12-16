# json: dump and iterencode as a generator that makes each piece as it is asked for, separators
# that are not str, and ints past sys.set_int_max_str_digits.
import io
import json
import sys
import types
import collections.abc


def show(label, f):
    try:
        r = f()
        print(label, "->", r if not isinstance(r, str) or len(r) < 60 else len(r))
    except Exception as e:
        print(label, "->", type(e).__name__, e, getattr(e, "__notes__", None))


print("== big ints")
big = 10 ** 5000
for label, f in (("dumps", lambda: json.dumps(big)), ("list", lambda: json.dumps([1, big])),
                 ("dict value", lambda: json.dumps({"a": big})), ("dict key", lambda: json.dumps({big: 1})),
                 ("key in list", lambda: json.dumps([{big: 1}])), ("negative", lambda: json.dumps(-big)),
                 ("iterencode", lambda: "".join(json.JSONEncoder().iterencode([big]))),
                 ("iterencode key", lambda: list(json.JSONEncoder().iterencode([{big: 1}]))),
                 ("dump", lambda: json.dump({"x": [big]}, io.StringIO())),
                 ("indent", lambda: json.dumps([[big]], indent=1)),
                 ("sorted", lambda: json.dumps({"b": 1, "a": big}, sort_keys=True))):
    show(label, f)
print(len(json.dumps(10 ** 4299)), len(json.dumps({10 ** 4299: 1})), len(json.dumps(-10 ** 4299)))
sys.set_int_max_str_digits(5000)
print(len(json.dumps(10 ** 4999)))
show("over 5000", lambda: json.dumps(10 ** 5000))
sys.set_int_max_str_digits(0)
print(len(json.dumps(big)), len(json.dumps({big: big})))
sys.set_int_max_str_digits(4300)


class Big(int):
    pass


show("int subclass", lambda: json.dumps([Big(big)]))

print("== a generator")
calls = []


def dflt(o):
    calls.append(o)
    print("default", o)
    return str(o)


class X:
    def __init__(self, n):
        self.n = n

    def __repr__(self):
        return f"X{self.n}"


g = json.JSONEncoder(default=dflt).iterencode([X(1), [X(2), {"k": X(3)}], X(4)])
print(type(g).__name__, isinstance(g, types.GeneratorType), isinstance(g, collections.abc.Generator))
print(g.__name__, g.__qualname__, g.gi_running, g.gi_suspended)
print(repr(next(g)))
print(repr(next(g)))
print(g.gi_suspended)
print(repr(next(g)))
print("closing")
g.close()
print(list(g), calls)
g = json.JSONEncoder(default=dflt).iterencode([X(1), [X(2), {"k": X(3)}], X(4)])
print([p for p in g])

g = json.JSONEncoder().iterencode([[1, [2]], 3])
print(next(g), next(g), next(g))
try:
    g.throw(ValueError("boom"))
except ValueError as e:
    print("thrown", e, e.__notes__)
print(list(g))
g = json.JSONEncoder(indent=2).iterencode({"a": {"b": [1, 2]}, "c": 3})
print(next(g), repr(next(g)), next(g), next(g))
try:
    g.throw(KeyError("k"))
except KeyError as e:
    print("thrown", repr(e), getattr(e, "__notes__", None))

g = json.JSONEncoder().iterencode({"a": [1, 2]})
print(next(g), g.send(None), g.send(5), next(g))
g2 = json.JSONEncoder().iterencode([1])
print(g2.gi_frame is not None, g2.gi_suspended, list(g2), g2.gi_frame)
g3 = json.JSONEncoder().iterencode([X(1)])
print(next(g3))
try:
    next(g3)
except TypeError as e:
    print("TypeError", e, e.__notes__)
print(list(g3))
for o in (5, "s", None, [], {}, 1.5, [1.0, float("inf")]):
    print(repr(o), type(json.JSONEncoder().iterencode(o)).__name__, list(json.JSONEncoder().iterencode(o)))
print(type(json.JSONEncoder().iterencode([1], _one_shot=True)).__name__,
      json.JSONEncoder(indent=2).iterencode([1], _one_shot=True))
g = json.JSONEncoder(allow_nan=False).iterencode([1, [float("nan")]])
print(next(g))
try:
    print(next(g))
except ValueError as e:
    print("ValueError", e, e.__notes__)


class Seen(json.JSONEncoder):
    def iterencode(self, o, _one_shot=False):
        print("iterencode one_shot", _one_shot)
        return super().iterencode(o, _one_shot)


print(json.dumps([1], cls=Seen))
json.dump([1], io.StringIO(), cls=Seen)
print(Seen().encode([1]))


class Writes:
    def __init__(self):
        self.parts = []

    def write(self, s):
        if len(self.parts) == 3:
            raise OSError("full")
        self.parts.append(s)


w = Writes()
try:
    json.dump([1, [2, 3], 4], w)
except OSError as e:
    print("OSError", e, getattr(e, "__notes__", None), w.parts)

print("== separators that are not str")
for seps in ((1, ":"), (",", 2), (b",", ":"), (None, ":"), (",", None), (1, 2)):
    for ind in (None, 2):
        for o in ([1, 2], {"a": 1, "b": 2}, [[1], {"a": [2, 3]}], {"a": {"b": 1}}, [], {}, [[], 1], 5, (1, 2)):
            e = json.JSONEncoder(separators=seps, indent=ind)
            got = []
            try:
                for p in e.iterencode(o):
                    got.append(p)
                print(seps, ind, o, got)
            except Exception as x:
                print(seps, ind, o, got, type(x).__name__, x, getattr(x, "__notes__", None))
for seps in ((1, ":"), (",", 2), [",", ":"], ("; ", "= "), (",", b":")):
    for fn in ("dumps", "dump"):
        try:
            if fn == "dumps":
                r = json.dumps({"a": [1]}, separators=seps)
            else:
                s = io.StringIO()
                json.dump({"a": [1]}, s, separators=seps)
                r = s.getvalue()
            print(fn, seps, r)
        except Exception as e:
            print(fn, seps, type(e).__name__, e, getattr(e, "__notes__", None))
s = io.StringIO()
try:
    json.dump([1, 2], s, separators=(1, ":"))
except TypeError as e:
    print("dump", e, e.__notes__, repr(s.getvalue()))
