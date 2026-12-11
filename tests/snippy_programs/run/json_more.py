# json's pieces, writes, subclasses, hooks, attributes and encodings, as CPython 3.14 gives them.
import json, io, enum, decimal, collections
import json.decoder, json.encoder
from json import JSONEncoder, JSONDecoder, JSONDecodeError

def show(f):
    try:
        return repr(f())
    except JSONDecodeError as e:
        return f"JSONDecodeError {e.msg!r} {e.pos} {e.lineno} {e.colno}"
    except Exception as e:
        return f"{type(e).__name__}: {e}"

class W:
    def __init__(self):
        self.calls = []
    def write(self, s):
        self.calls.append(s)

# The pieces iterencode gives and dump writes, for each shape and option.
values = [{"a": [1, 2.5, None, {"b": True}], "c": "d", "e": [], "f": {}}, [], {}, [[]], [{}], "s", 1, None, [1, [2, [3, []]]],
          {"x": {"y": {}}}, (1, 2), [float("inf")], {1: 2, None: 3}]
optionSets = [{}, {"indent": 2}, {"indent": 0}, {"indent": "\t"}, {"separators": (",", ":")}, {"sort_keys": True}, {"indent": 1, "separators": (";", "=")}]
for v in values:
    for o in optionSets:
        w = W()
        try:
            json.dump(v, w, **o)
            it = list(JSONEncoder(**o).iterencode(v))
            print(repr(v), o, w.calls, it == w.calls, json.dumps(v, **o) == "".join(it))
        except TypeError as e:
            print(repr(v), o, w.calls, type(e).__name__, e)

# Subclasses: written as their base type writes them.
class E(enum.IntEnum):
    A = 1
class Fl(enum.IntFlag):
    R = 4
class F(float):
    def __repr__(self): return "FF"
    def __str__(self): return "SS"
class I(int):
    def __repr__(self): return "II"
    def __str__(self): return "IS"
class S(str):
    def __str__(self): return "STR"
    def __repr__(self): return "REPR"
class D(dict):
    def items(self): return [("z", 9)]
    def keys(self): return ["z"]
    def __iter__(self): return iter(["z"])
class D2(dict):
    pass
class L(list):
    def __iter__(self): return iter([9])
class T(tuple):
    def __iter__(self): return iter([8])
class B(int):
    pass
nan = float("nan")
odd = [E.A, Fl.R, F(1.5), F(nan), I(7), S("s"), D(a=1), D2(b=2), L([1, 2]), T((1, 2)), B(0), True,
       {E.A: 1, F(2.5): 2, I(3): 3, B(5): 5}, {S("k"): 4, I(3): 3}, collections.OrderedDict([("q", 1), ("p", 2)]),
       collections.defaultdict(int, {"d": 1}), collections.Counter("aab"), collections.UserDict({"u": 1}), collections.UserList([1]),
       collections.deque([1]), collections.namedtuple("P", "x y")(1, 2)]
for v in odd:
    w = W()
    print(type(v).__name__, show(lambda: json.dumps(v)), show(lambda: json.dumps(v, indent=1)), show(lambda: json.dump(v, w) or "".join(w.calls)),
          show(lambda: json.dumps(v, sort_keys=True)), show(lambda: json.dumps(v, allow_nan=False)))

# default: what it is given, what it gives, and what it raises.
seen = []
def d1(o):
    seen.append(type(o).__name__)
    if isinstance(o, set):
        return sorted(o)
    if isinstance(o, complex):
        return {"re": o.real, "im": o.imag}
    if isinstance(o, bytes):
        return o.decode()
    raise TypeError(f"no form for {type(o).__name__}")
print(show(lambda: json.dumps([{1, 2}, 3j, b"x", frozenset()], default=d1)), seen)
print(show(lambda: json.dumps([object.__new__(object)], default=lambda o: o)))
print(show(lambda: json.dumps({"a": decimal.Decimal("1.5")})), show(lambda: json.dumps({"a": decimal.Decimal("1.5")}, default=str)))
print(show(lambda: json.dumps({(1, 2): 3})), show(lambda: json.dumps({(1, 2): 3}, skipkeys=True)), show(lambda: json.dumps({b"k": 1})),
      show(lambda: json.dumps({1j: 1}, skipkeys=True)), show(lambda: json.dumps({"a": 1, 2: 3}, sort_keys=True)))
print(show(lambda: json.dumps({nan: 1, float("inf"): 2, float("-inf"): 3})), show(lambda: json.dumps({nan: 1}, allow_nan=False)))
print(show(lambda: json.dumps(float("inf"), allow_nan=False)), show(lambda: json.dumps([float("-inf")], allow_nan=False)))
class Loop:
    pass
loop = Loop()
print(show(lambda: json.dumps(loop, default=lambda o: o)), show(lambda: json.dumps(loop, default=lambda o: [o])))
d = {}
d["me"] = d
print(show(lambda: json.dumps(d)), show(lambda: json.dumps([d], indent=2)))
shared = [1]
print(show(lambda: json.dumps([shared, shared, {"s": shared}])))

# Indents and separators of every kind.
for indent in [None, 0, 1, -1, 3, "", "ab", True, False, 2.0]:
    print(repr(indent), show(lambda: json.dumps({"a": [1, {}], "b": []}, indent=indent)))
for seps in [None, (",", ":"), ("", ""), (" , ", " : "), [";", "="], (",",), (1, 2)]:
    print(repr(seps), show(lambda: json.dumps({"a": [1, 2]}, separators=seps)), show(lambda: json.dumps({"a": [1, 2]}, indent=1, separators=seps)))

# Encoder and decoder objects.
e = JSONEncoder()
print(e.skipkeys, e.ensure_ascii, e.check_circular, e.allow_nan, e.sort_keys, e.indent, repr(e.item_separator), repr(e.key_separator))
e2 = JSONEncoder(skipkeys=True, ensure_ascii=False, check_circular=False, allow_nan=False, sort_keys=True, indent=4, separators=(",", "="), default=lambda o: type(o).__name__)
print(e2.skipkeys, e2.ensure_ascii, e2.check_circular, e2.allow_nan, e2.sort_keys, e2.indent, repr(e2.item_separator), repr(e2.key_separator), e2.default(1))
print(show(lambda: e.encode({"é": [1]})), show(lambda: e2.encode({"é": [object()]})), show(lambda: JSONEncoder(indent=2).encode([])))
print(show(lambda: JSONEncoder(1)), show(lambda: JSONEncoder(skipkeys=1, indnt=2)), show(lambda: e.default(1)), show(lambda: e.default(Loop())))
class Upper(JSONEncoder):
    def encode(self, o):
        return super().encode(o).upper()
class Pieces(JSONEncoder):
    def iterencode(self, o, _one_shot=False):
        for p in super().iterencode(o, _one_shot):
            yield "<" + p + ">"
class Sets(JSONEncoder):
    def default(self, o):
        if isinstance(o, set):
            return sorted(o)
        return super().default(o)
w = W()
json.dump({"a": {1}}, w, cls=Sets)
print(json.dumps({"a": "b"}, cls=Upper), json.dumps([1, {"a": 2}], cls=Pieces), json.dumps({"s": {2, 1}}, cls=Sets), w.calls, show(lambda: json.dumps(object(), cls=Sets)))
w = W()
json.dump([1, 2], w, cls=Pieces)
print(w.calls)

dec = JSONDecoder()
print(dec.strict, dec.object_hook, dec.object_pairs_hook, dec.parse_float, dec.parse_int is int, dec.parse_constant("NaN"), dec.parse_constant("-Infinity"), dec.memo if hasattr(dec, "memo") else "-")
print(show(lambda: dec.decode("[1, 2]")), show(lambda: dec.decode(" [1] x")), show(lambda: dec.raw_decode("[1] x")), show(lambda: dec.raw_decode(" [1]")),
      show(lambda: dec.raw_decode("ab[1]", 2)), show(lambda: dec.raw_decode("[1]", 5)), show(lambda: dec.raw_decode("[1]", -1)), show(lambda: dec.decode(b"[1]")))
d3 = JSONDecoder(object_hook=lambda o: ("hook", o), object_pairs_hook=lambda p: ("pairs", p), parse_float=decimal.Decimal, parse_int=float,
                 parse_constant=lambda c: "C" + c, strict=False)
print(show(lambda: d3.decode('{"a": [1, 2.50, NaN, -Infinity, "x\ty", {}]}')), d3.strict)
print(show(lambda: json.loads('{"a": 1}', object_hook=lambda o: 1 / 0)), show(lambda: json.loads("[1.5]", parse_float=lambda s: int(s))),
      show(lambda: json.loads("[NaN]", parse_constant=lambda c: [][1])), show(lambda: json.loads("[12]", parse_int=None)))
class Twice(JSONDecoder):
    def decode(self, s, *args):
        v = super().decode(s, *args)
        return [v, v]
class Hooked(JSONDecoder):
    def __init__(self, **kw):
        super().__init__(object_hook=self.make, **kw)
    def make(self, o):
        return sorted(o)
print(json.loads("[1]", cls=Twice), json.loads('{"b": 1, "a": {"d": 2, "c": 3}}', cls=Hooked), show(lambda: json.loads("[1]", cls=Hooked, strict=False)))
print(show(lambda: json.loads("[1]", object_hook=dict, cls=Hooked)))

# Reading from files, bytes and every encoding JSON may come in.
print(json.load(io.StringIO('{"f": [1]}')), show(lambda: json.load(io.BytesIO(b'{"b": 2}'))), show(lambda: json.load(io.StringIO(""))))
doc = '{"é": ["\U0001F600", 1]}'
for enc in ["utf-8", "utf-8-sig", "utf-16", "utf-16-le", "utf-16-be", "utf-32", "utf-32-le", "utf-32-be"]:
    print(enc, show(lambda: json.loads(doc.encode(enc))), show(lambda: json.loads("7".encode(enc))), show(lambda: json.loads(bytearray(doc.encode(enc)))))
for b in [b"", b"\xff", b"\xef\xbb\xbf", b"\xef\xbb\xbf[1]", b"\xfe\xff\x00[\x00]", b"[\xff]", b"\x00\x00\x00", b"\"\xc3\"", b"1\x00", b"\x001"]:
    print(repr(b), show(lambda: json.loads(b)))
print(show(lambda: json.loads("\ufeff[1]")), show(lambda: json.loads(5)), show(lambda: json.loads(None)), show(lambda: json.loads(["[1]"])), show(lambda: json.load(5)))
print(show(lambda: json.loads(memoryview(b"[1]"))))

# The helpers json.decoder and json.encoder name.
print(show(lambda: json.decoder.scanstring('"abc" tail', 1)), show(lambda: json.decoder.scanstring('"a\\u00e9\\n" x', 1)), show(lambda: json.decoder.scanstring('"abc', 1)),
      show(lambda: json.decoder.scanstring('"a\tb"', 1, False)), show(lambda: json.decoder.scanstring('"a\tb"', 1, True)))
print(json.encoder.encode_basestring("a\"é\n\U0001F600"), json.encoder.encode_basestring_ascii("a\"é\n\U0001F600\ud800"), show(lambda: json.encoder.encode_basestring(1)))
print(json.decoder.JSONArray.__name__ if hasattr(json.decoder, "JSONArray") else "-", json.decoder.WHITESPACE.pattern if hasattr(json.decoder, "WHITESPACE") else "-")
print(show(lambda: JSONDecodeError("m", "ab\ncd", 4)), JSONDecodeError("m", "ab\ncd", 4).args, JSONDecodeError("m", "ab\ncd", 4).doc, show(lambda: JSONDecodeError("m", "x")))

r = JSONDecodeError("m", "ab\ncd", 4).__reduce__()
err = r[0](*r[1])
print(type(err).__name__, err, err.msg, err.pos, err.lineno, err.colno)

# Deep, but not past what both keep.
for depth in [50, 900, 2000]:
    a = json.loads("[" * depth + "]" * depth)
    n = 0
    while a:
        a = a[0]
        n += 1
    o = json.loads('{"k":' * depth + "0" + "}" * depth)
    print(depth, n, len(json.dumps(json.loads("[" * depth + "]" * depth))), len(json.dumps(o, indent=1)))
