# What annotationlib's STRING and FORWARDREF formats make of an annotation's expression: each is
# worked out with names not found standing for themselves (every name, in the STRING format), and
# the text built as operators, calls, subscripts and attributes meet them: precedence and
# parentheses, constants of every kind, slices, starred items, displays, the extra names a
# FORWARDREF keeps for values that cannot be written, in the order they are made; and what the
# objects standing for names do when a program's own code is handed one.
import re
from annotationlib import Format, ForwardRef, get_annotations, call_annotate_function

F, S = Format.FORWARDREF, Format.STRING


def scrub(s):
    return re.sub(r" at 0x[0-9a-f]+", "", str(s))


exprs = '''a + b * c
(a + b) * c
a - (b - c)
a - b - c
a ** b ** c
(a ** b) ** c
-a ** b
(-a) ** b
a ** -b
-(-a)
~-a
+a
a | b & c ^ d
(a | b) & c
a << b >> c
a << (b >> c)
a @ b
a // b % c
a % (b // c)
a < b
(a < b) < c
a < (b < c)
a == b
a != b
a >= b
a <= b
a > b
1 < a
1 == a
(a + b).c
(a + b)[c]
(a + b)(c)
(-a).b
a[b + c]
a[b, c + d]
a[b:c]
a[b:c, d]
a[:, None]
a(b=c + d)
a(*b)
a(*(b + c))
[*a]
(*a,)
{*a}
a[*b]
a[*b, c]
a[()]
a["x"]
a + "s"
a(1)(2)
a.b(c).d[e]
a ** -1
(-1) ** a
a + (-1)
-1 + a
a - -1
a[-1]
a * (1+2j)
a * 2j
a * -2j
a + (1e309-1e309)
a + 1e309
a + -1e309
a * (1e309j)
a + 2**100
a[{b: c}]
{a: b}
[a, 'x']
(a,)
(a, *b)
a[b][c]
a[b](c)
(a + b) ** c
a ** (b + c)
a * (b * c)
a * b * c
a - (b + c)
(a - b) + c
a / (b / c)
-(a + b)
-(a ** b)
(a ** b).c
a[b ** c]
a[-b]
a(-b, *c, d=-e)
(a < b) + c
a + (b < c)
-(a < b)
a[b < c]
a[b:c:d]
a[::b]
a[b::]
a[b + c:]
a[b < c:d]
a[(b, c)]
a[(b, c), d]
a[[b, c]]
a[b, ]
a[1:2, 3]
a(b)[c].d(e=f)
a((b, c))
a([b], {c: d})
a(b=(c, d))
a(*b, *c, d=e)
a(b, c=1, *d)
a.b.c.d
a[b](*c)
a[1.5]
a[0.1]
a[1e16]
a[1e-7]
a[1.0]
a[-0.0]
a[123456789012345678901234567890]
a | None
None | a
a | 1
a[a | b]
a ^ b ^ c
a ^ (b ^ c)
a & b | c
a & (b | c)
a + b if c else d
a(lambda: 1) if 0 else a((1, 2))
a[{b, c}]
a[{1: (2, 3)}]
a[(1,)]
a[1,]
a[(1, (2,))]
a.b + c.d
a.b[c.d]
a[b.c:d.e]
'''.strip().split("\n")
for i, e in enumerate(exprs):
    ns = {}
    src = "class C:\n    a_: " + e + "\n"
    try:
        exec(src, ns)
        r = get_annotations(ns["C"], format=S)["a_"]
        print(e, "->", r)
    except Exception as ex:
        print(e, "-> !", type(ex).__name__, ex)
exprs += '''a[...]
a(...)
a + ...
(a, ...)
[...]
a[b'x']
b'x'
a[lambda: 1]
a[frozenset()]
a[set()]
a[{}]
a[[]]
a[True, None, False]
a[int]
a[int, b]
a(int, k=str)
int + a
a + int
a[list[int]]
a[int | None]
a[(int, b)]
a[[int]]
a[{int: b}]
a[{b: int}]
a[int:b]
a[b:int:3]
a.int
a[a[int]]
[a, int]
(a, int)
{a: int}
list[a]
dict[a, int]
a == int
a < int
int < a
a in int
a if int else b
not a
a and int
int or a
-a
a[-1:-2]
a[1:2:-1]
a(1, 2.5, 'x', b'y', None, True, ..., 3j)
a ** 2 ** 3
a[1][2:3][4, 5]
(a)
((a))
a.__name__
a.__class__.__name__
a.b.__forward_arg__
str
len(a) if False else 1
a(b)(c)(d)
a[a][a]
a.mro'''.split("\n")

print("-- STRING and FORWARDREF of each")
for e in exprs:
    ns = {}
    src = "class C:\n    q: " + e + "\n"
    try:
        exec(src, ns)
    except Exception as ex:
        print(e, "-> compile", type(ex).__name__)
        continue
    out = []
    for fmt in (S, F):
        try:
            r = get_annotations(ns["C"], format=fmt)["q"]
            if isinstance(r, ForwardRef):
                out.append("FR(" + scrub(r.__forward_arg__) + (", " + scrub(r.__extra_names__) if r.__extra_names__ else "") + ")")
            else:
                out.append(scrub(repr(r)))
        except Exception as ex:
            out.append("! " + type(ex).__name__ + ": " + scrub(ex))
    print(e, "->", " | ".join(out))

print("-- extra names counted across one class")


class Many:
    a: Undef[int]
    b: int
    c: Undef(str, k=bytes)
    d: Undef2[...]
    e: Undef3 + int
    f: list[Undef4]
    g: Undef5[b"x", int]


for k, v in get_annotations(Many, format=F).items():
    print(k, repr(v), v.__extra_names__ if isinstance(v, ForwardRef) else "")
for k, v in get_annotations(Many, format=F).items():
    print(k, repr(v))


def fn(a: Undef[int], b: Undef[str], c: int) -> Undef[bytes]:
    pass


for k, v in get_annotations(fn, format=F).items():
    print(k, scrub(repr(v)), v.__extra_names__ if isinstance(v, ForwardRef) else "")
print(get_annotations(fn, format=S))

print("-- the objects that stand for names, handed to a program's code")


class Probe:
    def __class_getitem__(cls, a):
        print("  type", type(a).__name__, type(a).__module__, type(a).__qualname__)
        print("  repr", repr(a), "str", str(a))
        for name, f in [("bool", lambda: bool(a)), ("len", lambda: len(a)), ("hash", lambda: hash(a) == hash(a)),
                        ("eq", lambda: (a == 1, type(a == 1).__name__)), ("ne", lambda: a != 1), ("iter", lambda: list(a)),
                        ("contains", lambda: 1 in a), ("format", lambda: format(a, "")), ("fstring", lambda: f"{a}"),
                        ("int", lambda: int(a)), ("isinstance", lambda: isinstance(a, ForwardRef)),
                        ("attr", lambda: (a.foo, a._x, a.__forward_arg__)), ("call", lambda: a(1, 2, k=3)),
                        ("ops", lambda: (a + 1, 1 + a, a < 1, 1 < a, -a, a[1], a[1:2], a @ a, a // 2, 2 % a)),
                        ("not", lambda: not a), ("is", lambda: a is a), ("isnot", lambda: a is not None),
                        ("arg", lambda: (a.__arg__, a.__forward_is_class__, a.__forward_module__, a.__extra_names__, a.__cell__, a.__code__)),
                        ("owner", lambda: a.__owner__ is Uses), ("argument", lambda: a.__forward_is_argument__),
                        ("setattr", lambda: setattr(a, "zz", 5)), ("in dict", lambda: {a: 1}[a]), ("in set", lambda: len({a, a})),
                        ("tuple", lambda: (a, a)), ("list", lambda: [a, *a]), ("abs", lambda: abs(a)), ("round", lambda: round(a)),
                        ("divmod", lambda: divmod(a, 2)), ("iadd", lambda: a.__iadd__(1)),
                        ("str format", lambda: "%s" % a), ("str format2", lambda: "%s" % (a,)), ("getattr dunder", lambda: a.__doc__),
                        ("dir", lambda: "__class__" in dir(a)), ("bool and", lambda: a and 3), ("bool or", lambda: a or 3)]:
            try:
                print("  " + name, scrub(f()))
            except Exception as e:
                print("  " + name, "!", type(e).__name__, scrub(e))
        return "made"


class Uses:
    q: Probe[x]


print(get_annotations(Uses, format=F))


class Echo:
    def __class_getitem__(cls, a):
        print("  echo", type(a).__name__, repr(a), a.__ast_node__ if type(a).__name__ == "_Stringifier" and a.__ast_node__ == "x" else "")
        return a


class Uses2:
    q: Echo[x.y + 1]
    r: Echo[x][Echo[y]]
    s: Echo[x]


print(get_annotations(Uses2, format=F))
print(get_annotations(Uses2, format=S))

print("-- strings and constants")


class Consts:
    a: "x"
    b: "list[Undef]"
    c: 'a "quoted" text'
    d: 3
    e: None
    f: ...
    g: (1, ...)
    h: [...]
    i: {1: ...}
    j: -1
    k: 1 + 2j
    l: "s" "t"
    m: (Undef, ...)
    n: ["x"]
    o: True
    p: 1.5
    r: b"x"
    s: [1, "a"]
    t: (1, 2)
    u: 2 ** 100
    v: 1e300 * 1e300
    w: -(1e300 * 1e300)
    y: (1e300 * 1e300) - (1e300 * 1e300) if False else 0.0
    z: ()


print(get_annotations(Consts, format=S))
for k, v in get_annotations(Consts, format=F).items():
    print(k, repr(v))
print("-- operations a string or number can do with them")


class StrOps:
    a: "abc" + Undef
    b: Undef + "abc"
    d: Undef["abc", 1]
    e: "abc" % Undef
    f: 3 * Undef
    g: Undef * 3
    h: Undef[[1, 2]]
    i: (1, 2) + Undef


for fmt in (S, F):
    for k, v in get_annotations(StrOps, format=fmt).items():
        print(k, repr(v))
print("-- f-strings, and keywords given by a mapping")


class Fmt:
    a: f"{Undef}"


for fmt in (S, F):
    try:
        print(get_annotations(Fmt, format=fmt))
    except Exception as e:
        print("!", type(e).__name__, e)

print("-- values inside displays, STRING and FORWARDREF")
src_d = '''class C:
    a: x == [1e300*1e300, ...]
    b: x == (1e300*1e300, ...)
    c: x == {1e300*1e300, ...}
    d: x == {1e300*1e300: ...}
    e: x == [int, ...]
    f: x == (int, ...)
    g: x == [b'b', 1e300*1e300, [...], (...,)]
    h: x == (b'b', 1e300*1e300, [...], (...,))
    i: x[[...], (...,)]
    j: x(..., [...])
    k: x == ...
    l: x == [y, ...]
    m: x == (y, ...)
    n: x == set()
    o: x == [y + z]
    p: x == (y or z, )
    q: x == [(y, ...)]
    r: x == ([y, ...],)
    s: x == frozenset()
    t: x == {y: ...}
    u: x == {...: y}
'''
ns = {}
exec(src_d, ns)
for k, v in get_annotations(ns["C"], format=Format.STRING).items(): print(k, v)
for k, v in get_annotations(ns["C"], format=Format.FORWARDREF).items(): print(k, v, getattr(v, "__extra_names__", None))
