# dataclasses: fields(), is_dataclass(), asdict() and astuple() on nested and recursive containers
# (what is copied, what is kept, which constructors are called and with what, the factories),
# and replace() with its errors.
import copy
import dataclasses
from collections import namedtuple, defaultdict, OrderedDict, Counter, deque
from dataclasses import dataclass, field, fields, asdict, astuple, replace, is_dataclass, InitVar, MISSING
from typing import ClassVar, Any

ADDR = hex(id(MISSING))


def err(label, f):
    try:
        r = f()
        print(label, "->", str(r).replace(ADDR, "ADDR"))
    except Exception as e:
        print(label, "!", type(e).__name__ + ":", str(e).replace(ADDR, "ADDR"))


@dataclass
class In:
    a: Any


@dataclass(frozen=True)
class FIn:
    a: Any


@dataclass
class Out:
    x: Any
    y: Any = None


print("---- fields()")


@dataclass
class Mixed:
    a: int
    b: InitVar[int] = 0
    c: ClassVar[int] = 1
    d: int = field(default=2, repr=False, init=False)


print([f.name for f in fields(Mixed)], [f.name for f in fields(Mixed(1))], type(fields(Mixed)).__name__, list(Mixed.__dataclass_fields__))
print(fields(Mixed)[0] is Mixed.__dataclass_fields__["a"], fields(Mixed) == fields(Mixed(5)))
err("fields int", lambda: fields(3))
err("fields class", lambda: fields(int))
err("fields none", lambda: fields())
err("fields two", lambda: fields(Mixed, Mixed))
err("fields kw", lambda: fields(class_or_instance=Mixed))


class Fake:
    __dataclass_fields__ = {"q": Mixed.__dataclass_fields__["a"], "r": Mixed.__dataclass_fields__["c"]}


print([f.name for f in fields(Fake)], is_dataclass(Fake), is_dataclass(Fake()))


class NotDC(Mixed):
    pass


print([f.name for f in fields(NotDC)], is_dataclass(NotDC))

print("---- is_dataclass()")
print(is_dataclass(Mixed), is_dataclass(Mixed(1)), is_dataclass(3), is_dataclass(int), is_dataclass(None), is_dataclass(list[Mixed]), is_dataclass(type))
err("is_dataclass none", lambda: is_dataclass())
err("is_dataclass kw", lambda: is_dataclass(obj=Mixed))

print("---- asdict / astuple basics")
p = Out(1, "s")
print(asdict(p), astuple(p), asdict(Mixed(1)), astuple(Mixed(1)))
err("asdict class", lambda: asdict(Out))
err("asdict int", lambda: asdict(3))
err("astuple int", lambda: astuple(3))
err("astuple class", lambda: astuple(Out))
err("asdict kw", lambda: asdict(Out(1), foo=1))
err("asdict near", lambda: asdict(Out(1), dict_factor=dict))
err("asdict two", lambda: asdict(Out(1), dict))
err("asdict none", lambda: asdict())
err("astuple two", lambda: astuple(Out(1), tuple))
err("astuple none", lambda: astuple())
err("asdict obj kw", lambda: asdict(obj=Out(1)))

print("---- nesting")
n = Out([In(1), (In(2), [In(3)])], {"k": In(4), (1, 2): [In(5)]})
print(asdict(n))
print(astuple(n))
print(asdict(Out(Out(Out(1)))), astuple(Out(Out(Out(1)))))
print(asdict(Out(FIn(FIn(1)), {1: FIn(3)})))
print(astuple(Out(FIn(FIn(1)), {FIn(2): FIn(3)})))

print("---- copying")
lst = [1, [2]]
dct = {"a": [1]}
st = {1, 2}
o = Out(lst, dct)
d = asdict(o)
print(d["x"] is lst, d["x"][1] is lst[1], d["y"] is dct, d["y"]["a"] is dct["a"])
t = astuple(o)
print(t[0] is lst, t[0][1] is lst[1], t[1] is dct)
d = asdict(Out(st, (1, 2)))
print(d, d["x"] is st, type(d["y"]).__name__)
s = "text"
b = b"bytes"
fn = len
rng = range(3)
d = asdict(Out([s, b, fn, rng, None, True, 1.5, 2j, ..., NotImplemented, int, property()]))
print(d["x"][0] is s, d["x"][1] is b, d["x"][2] is fn, d["x"][3] is rng, d["x"][4:10], d["x"][10] is int)


class CopyMe:
    def __init__(self, v):
        self.v = v

    def __deepcopy__(self, memo):
        print("deepcopy", self.v)
        return CopyMe(self.v + 100)

    def __repr__(self):
        return f"CopyMe({self.v})"


print(asdict(Out(CopyMe(1), [CopyMe(2)])), astuple(Out(CopyMe(3))))


class Plain:
    def __init__(self, v):
        self.v = v


pl = Plain([1])
d = asdict(Out(pl))
print(d["x"] is pl, d["x"].v, d["x"].v is pl.v)
dq = deque([In(1)])
d = asdict(Out(dq, OrderedDict(a=In(2))))
print(d, d["x"] is dq)
print(asdict(Out(Counter("aab"))))


class MyInt(int):
    pass


d = asdict(Out(MyInt(3), True))
print(d, type(d["x"]).__name__)

print("---- subclasses of the containers")


class L(list):
    def __init__(self, *a):
        print("L init", [type(x).__name__ for x in a])
        super().__init__(*a)


class T(tuple):
    def __new__(cls, *a):
        print("T new", [type(x).__name__ for x in a])
        return super().__new__(cls, *a)


class D(dict):
    def __init__(self, *a):
        print("D init", [type(x).__name__ for x in a])
        super().__init__(*a)


class DF(defaultdict):
    def __init__(self, *a):
        print("DF init", [type(x).__name__ for x in a])
        super().__init__(*a)


o = Out(L([1, In(2)]), T((3, In(4))))
print(asdict(o))
print(astuple(o))
o = Out(D({"k": In(1)}), DF(list, {"k": [In(2)]}))
print(asdict(o))
print(astuple(o))
print(type(asdict(o)["x"]).__name__, type(asdict(o)["y"]).__name__, asdict(o)["y"].default_factory)
dd = defaultdict(int, {1: In(1)})
r = asdict(Out(dd))["x"]
print(type(r).__name__, r.default_factory, r, r[7], r is dd)


class Lazy(list):
    def __init__(self, it):
        print("Lazy init sees", type(it).__name__)
        got = []
        for v in it:
            print("Lazy got", v)
            got.append(v)
        super().__init__(got)


def loud(x):
    print("factory", x)
    return dict(x)


print(asdict(Out(Lazy([In(1), In(2)])), dict_factory=loud))
NT = namedtuple("NT", "a b")
print(asdict(Out(NT(In(1), [In(2)]))), astuple(Out(NT(In(1), [In(2)]))))
print(type(asdict(Out(NT(1, 2)))["x"]).__name__)


class TF(tuple):
    _fields = ("p",)

    def __new__(cls, *a):
        print("TF new", len(a))
        return super().__new__(cls, a)


tf = TF(1, In(2))
print(asdict(Out(tf)))
print(astuple(Out(tf)))


class Iter(list):
    def __iter__(self):
        print("Iter iter")
        return super().__iter__()


class Items(dict):
    def items(self):
        print("Items items")
        return super().items()

    def keys(self):
        print("Items keys")
        return super().keys()

    def __getitem__(self, k):
        print("Items getitem")
        return super().__getitem__(k)


print(asdict(Out(Iter([In(1)]), Items({1: In(2)}))))
print(astuple(Out(Iter([In(1)]), Items({1: In(2)}))))


class DDLoud(defaultdict):
    def items(self):
        print("DDLoud items")
        return super().items()

    def __setitem__(self, k, v):
        print("DDLoud setitem", k)
        super().__setitem__(k, v)


print(asdict(Out(DDLoud(int, {1: In(3), 2: 4}))))
print(astuple(Out(DDLoud(int, {1: In(3)}))))


class FakeDF(dict):
    default_factory = list

    def __init__(self, *a):
        print("FakeDF init", a)
        super().__init__()


print(asdict(Out(FakeDF({1: 2}))), astuple(Out(FakeDF({1: 2}))))


@dataclass
class LD(list):
    q: int = 0


v = LD(5)
v.append(1)
print(asdict(Out(v)), astuple(Out(v)))

print("---- factories")


def fac(x):
    print("dict factory got", type(x).__name__, x)
    return dict(x)


def tfac(x):
    print("tuple factory got", type(x).__name__, x)
    return tuple(x)


print(asdict(Out(In(1), {(2,): In(3)}), dict_factory=fac))
print(astuple(Out(In(1), {"a": In(3)}), tuple_factory=tfac))
print(asdict(Out(1, 2), dict_factory=OrderedDict), asdict(Out(1, 2), dict_factory=list), astuple(Out(1, [2]), tuple_factory=list))
print(asdict(Out(In(1)), dict_factory=lambda kv: [k for k, v in kv]))
err("bad dict_factory", lambda: asdict(Out(1), dict_factory=None))
err("bad tuple_factory", lambda: astuple(Out(1), tuple_factory=3))
err("factory raises", lambda: asdict(Out(1), dict_factory=lambda kv: 1 / 0))

print("---- the order fields are read in")


@dataclass(frozen=True)
class Loud:
    a: Any

    def __getattribute__(self, n):
        if n == "a":
            print("get a")
        return object.__getattribute__(self, n)


print(asdict(Out(Loud(Loud(1)), Loud(2))))
print(astuple(Out(Loud(Loud(1)), Loud(2))))

print("---- recursion")
l = []
l.append(l)
err("list in itself", lambda: asdict(Out(l)))
o = Out(1)
o.y = o
err("dataclass in itself", lambda: asdict(o))
err("dataclass in itself, astuple", lambda: astuple(o))
shared = [In(1)]
d = asdict(Out(shared, shared))
print(d, d["x"] is d["y"])

print("---- replace()")


@dataclass
class R:
    a: int
    b: int = field(default=2, init=False)
    c: InitVar[int] = 5
    d: InitVar[int] = field(default=6)

    def __post_init__(self, c, d):
        print("post", c, d)


r = R(1)
print(replace(r, a=3), replace(r, c=9), r.__replace__(d=1), copy.replace(r, a=7))
err("init=False", lambda: replace(r, b=3))
err("unknown", lambda: replace(r, z=3))
err("near", lambda: replace(r, aa=3))
err("positional", lambda: replace(r, 1))
err("method positional", lambda: r.__replace__(1))
err("none", lambda: replace())
err("obj kw", lambda: replace(obj=r))
err("class", lambda: replace(R, a=1))
err("int", lambda: replace(3))
err("int kw", lambda: replace(3, a=1))


@dataclass
class Q:
    a: int
    iv: InitVar[int]

    def __post_init__(self, iv):
        print("Q post", iv)


q = Q(1, 2)
err("InitVar required", lambda: replace(q, a=3))
err("InitVar required, method", lambda: q.__replace__())
err("InitVar given", lambda: replace(q, iv=3))
err("obj as change", lambda: replace(q, obj=1, iv=1))
err("self as change", lambda: q.__replace__(self=1, iv=1))
err("init=False checked before InitVar", lambda: replace(R(1), b=1, zz=2))


@dataclass
class SelfNamed:
    obj: int
    self: int = 0


print(replace(SelfNamed(1), obj=5), replace(SelfNamed(1), self=5), SelfNamed(1).__replace__(self=5, obj=2))


@dataclass
class OwnInit:
    a: int = 0
    b: int = 0

    def __init__(self, **kw):
        print("init", kw)
        self.a = kw.get("a")
        self.b = kw.get("b")


oi = OwnInit(a=1, b=2)
replace(oi, b=5)
replace(oi, b=5, a=3)


@dataclass(frozen=True)
class FR:
    a: int
    b: list = field(default_factory=list)


fr = FR(1, [2])
fr2 = replace(fr, a=5)
print(fr2, fr2.b is fr.b, replace(fr) == fr, replace(fr) is fr)


@dataclass
class CVR:
    a: int
    k: ClassVar[int] = 3


err("ClassVar change", lambda: replace(CVR(1), k=4))


class Sub(R):
    pass


print(type(replace(Sub(1), a=2)).__name__)


class Prop:
    @property
    def a(self):
        print("read a")
        return 10


@dataclass
class ReadsThrough:
    a: int = 0
    z: int = 1


rt = ReadsThrough()
print(replace(rt, z=2))
