# dataclasses, the decorator: what a class is given for each of dataclass()'s arguments and their
# combinations, field() and Field, KW_ONLY, InitVar, ClassVar, __post_init__, inheritance, the
# __hash__ table, the generated methods' behaviour, __doc__, __match_args__, descriptors, abstract
# methods, and the exact message of each error, with which error comes first where a class has
# several, and what a class holds after one.
import abc
import dataclasses
import typing
from dataclasses import dataclass, field, fields, InitVar, KW_ONLY, FrozenInstanceError, MISSING
from typing import ClassVar, Any, Optional

ADDR = hex(id(MISSING))


def clean(s):
    return str(s).replace(ADDR, "ADDR")


def err(label, f):
    try:
        r = f()
        print(label, "->", clean(r))
    except Exception as e:
        print(label, "!", type(e).__name__ + ":", clean(e))


def mk(ann, ns=None, bases=(), name="C"):
    d = dict(ns or {})
    d["__annotations__"] = ann
    return type(name, bases, d)


WATCH = ["__dataclass_fields__", "__dataclass_params__", "__init__", "__repr__", "__eq__", "__hash__", "__lt__", "__le__",
         "__gt__", "__ge__", "__setattr__", "__delattr__", "__match_args__", "__replace__"]


def held(c, *extra):
    return [k for k in WATCH + list(extra) if k in c.__dict__]


print("---- decorator forms")
@dataclass
class P:
    x: int
    y: int = 0


@dataclass()
class P2:
    x: int


@dataclass(init=True, repr=True)
class P3:
    x: int


print(P(1, 2), P2(1), P3(1), P.__doc__, P2.__doc__)
print(type(dataclass()).__name__, type(dataclass(None)).__name__, dataclass()(mk({"q": int})).__doc__)
print(dataclass(mk({"q": int}), init=False).__doc__, dataclass(None, frozen=True)(mk({"q": int})).__dataclass_params__)
err("two classes", lambda: dataclass(P, P))
err("unknown kw", lambda: dataclass(foo=1))
err("near kw", lambda: dataclass(frozn=True))
err("kw on class", lambda: dataclass(P, foo=1))
err("cls by name", lambda: dataclass(cls=P))
err("int", lambda: dataclass(3))
err("function", lambda: dataclass(lambda: 1))
err("module", lambda: dataclass(dataclasses))
err("builtin", lambda: dataclass(len))


class Plain:
    pass


err("instance", lambda: dataclass(Plain()))
err("wrap instance", lambda: dataclass(frozen=True)(Plain()))
print(dataclass(P) is P, dataclass(order=True)(P) is P)

print("---- _DataclassParams")
print(P.__dataclass_params__)
print(dataclass(mk({"a": int}), order=1, eq="yes", frozen=0, kw_only=[], match_args=None).__dataclass_params__)
pp = P.__dataclass_params__
print(type(pp).__name__, type(pp).__module__, pp.init, pp.order, pp.slots, pp.weakref_slot)

print("---- field()")
f = field()
print(clean(repr(f)))
print(clean(repr(field(default=1, init=False, repr=False, hash=True, compare=False, metadata={"u": 1}, kw_only=True, doc="d"))))
print(clean(repr(field(default_factory=list))))
print(field().metadata, type(field().metadata).__name__, field(metadata={"a": 1}).metadata["a"], field().metadata is field().metadata)
err("both", lambda: field(default=1, default_factory=list))
err("positional", lambda: field(1))
err("positional 2", lambda: field(1, 2))
err("unknown", lambda: field(foo=1))
err("near", lambda: field(defalt=1))
err("metadata int", lambda: field(metadata=5))
err("metadata list", lambda: field(metadata=[1]))
print(sorted(field.__kwdefaults__) if field.__kwdefaults__ else None)
print(field(metadata={}).metadata == {}, len(field(metadata={"a": 1, "b": 2}).metadata))
md = {"k": 1}
fm = field(metadata=md)
md["k"] = 2
print(fm.metadata["k"])
err("metadata set", lambda: fm.metadata.__setitem__("k", 3))

print("---- Field")
print(dataclasses.Field.__slots__)
print(dataclasses.Field.__module__, dataclasses.Field.__name__, dataclasses.Field[int])
err("Field()", lambda: dataclasses.Field())
err("Field 3", lambda: dataclasses.Field(1, 2, 3))
err("Field 10", lambda: dataclasses.Field(1, 2, 3, 4, 5, 6, 7, 8, 9, 10))
fo = dataclasses.Field(1, MISSING, True, True, None, True, None, False, None)
print(clean(repr(fo)))
fo2 = dataclasses.Field(default=1, default_factory=2, init=3, repr=4, hash=5, compare=6, metadata={1: 2}, kw_only=8, doc=9)
print(clean(repr(fo2)))
err("Field attr", lambda: setattr(fo, "other", 1))
fo.name = "renamed"
print(fo.name, fo.type, fo._field_type)
fr = field(default=1)
fr.default = fr
print(clean(repr(fr))[:60])

print("---- sentinels")
print(clean(repr(MISSING)), type(MISSING).__name__, type(KW_ONLY).__name__, clean(repr(KW_ONLY)).replace(hex(id(KW_ONLY)), "ADDR2"))
print(FrozenInstanceError.__mro__, FrozenInstanceError.__module__, issubclass(FrozenInstanceError, AttributeError))
print(dataclasses.__all__)

print("---- InitVar")
print(InitVar[int], InitVar[list[int]], InitVar["x"], InitVar[Optional[int]], InitVar[P], InitVar(int).type, InitVar.__slots__)
print(InitVar[int].type, type(InitVar[int]).__name__, InitVar[int] == InitVar[int], InitVar(3))
err("InitVar()", lambda: InitVar())
err("InitVar(1, 2)", lambda: InitVar(1, 2))
err("InitVar attr", lambda: setattr(InitVar(int), "other", 1))

print("---- the generated methods")
print(P.__init__.__name__, P.__init__.__qualname__, P.__repr__.__qualname__, P.__eq__.__qualname__, P.__init__.__module__)
print(P.__init__.__defaults__, P.__init__.__kwdefaults__, P.__init__.__annotations__)
print(P.__repr__.__annotations__, P.__eq__.__annotations__, P.__hash__)
err("missing", lambda: P())
err("too many", lambda: P(1, 2, 3))
err("unknown kw", lambda: P(1, z=3))
err("near kw", lambda: P(1, yy=2))
err("twice", lambda: P(1, x=2))
print(P(x=1, y=2), P(y=5, x=4), P(1) == P(1, 0), P(1) != P(1, 1), P(1) == (1, 0), P.__eq__(P(1), 1))
err("lt", lambda: P(1) < P(2))


class PS(P):
    pass


print(P(1) == PS(1), PS(1) == PS(1), PS(1), P.__eq__(P(1), PS(1)))


class Watch:
    def __init__(self, v):
        self.v = v

    def __eq__(self, o):
        print("eq", self.v, o.v)
        return self.v

    def __lt__(self, o):
        print("lt", self.v, o.v)
        return "less"

    def __le__(self, o):
        print("le", self.v, o.v)
        return "lesseq"

    def __hash__(self):
        return 7

    def __repr__(self):
        return f"W{self.v}"


@dataclass(order=True)
class Two:
    a: Any
    b: Any = 0


print(Two(Watch(0), Watch(1)) == Two(Watch(2), Watch(3)))
print(Two(Watch(5), Watch(1)) == Two(Watch(2), Watch(3)))
print(Two(Watch(5), Watch(0)) < Two(Watch(2), Watch(3)))
w = Watch(9)
print(Two(w, Watch(0)) <= Two(w, Watch(3)))
print(Two(w, Watch(1)) < Two(w, Watch(1)))
print(Two(1, 2) < Two(1, 3), Two(1, 2) <= Two(1, 2), Two(1, 2) > Two(1, 2), Two(2, 0) >= Two(1, 9), Two(1, 2) >= Two(1, 2))
print(Two.__lt__(Two(1), 1), Two(1).__ge__(Two(1)), sorted([Two(3, 1), Two(1, 5), Two(1, 2)]))
err("lt int", lambda: Two(1) < 1)
err("lt sub", lambda: Two(1) < type("Sub", (Two,), {})(2))
t1 = Two(1)
print(t1 == t1, Two.__eq__(t1, t1))


@dataclass(order=True)
class NoFields:
    pass


print(NoFields() == NoFields(), NoFields() < NoFields(), NoFields() <= NoFields(), NoFields.__match_args__, repr(NoFields()), NoFields.__doc__)


@dataclass(eq=False)
class NoEq:
    v: int


print(NoEq(1) == NoEq(1), NoEq.__hash__ is object.__hash__, "__eq__" in NoEq.__dict__, "__hash__" in NoEq.__dict__)


@dataclass(repr=False)
class NoRepr:
    v: int


print(repr(NoRepr(1)).startswith("<__main__.NoRepr object"), "__repr__" in NoRepr.__dict__)


@dataclass(init=False)
class NoInit:
    x: int
    y: int = 2


print(NoInit.__init__ is object.__init__, NoInit.__doc__, NoInit.__match_args__, NoInit().y)


@dataclass
class OwnMethods:
    x: int

    def __init__(self, a, b=1):
        self.x = a + b

    def __repr__(self):
        return "own repr"

    def __eq__(self, o):
        return "own eq"


print(OwnMethods(1), OwnMethods(1) == 3, OwnMethods.__doc__, OwnMethods.__match_args__, OwnMethods.__hash__)

print("---- repr")


@dataclass
class R:
    a: Any = None
    b: str = field(default="hidden", repr=False)
    c: Any = None


r = R([1], c="s")
print(r, repr(R(R(1))))
r.a = r
print(r)
r2 = R()
r3 = R(r2)
r2.a = r3
print(r2, r3)


class Outer:
    @dataclass
    class Inner:
        v: int


print(Outer.Inner(1), Outer.Inner.__qualname__, Outer.Inner.__repr__.__qualname__)


def local():
    @dataclass
    class Loc:
        v: int
    return Loc


L = local()
print(L(2), L.__init__.__qualname__)

print("---- __hash__ table")
for u in (False, True):
    for e in (False, True):
        for fz in (False, True):
            row = []
            for kind in ("none", "own", "none+eq", "none-alone", "own+eq"):
                ns = {}
                if kind == "own":
                    ns["__hash__"] = lambda s: 42
                if kind == "own+eq":
                    ns["__hash__"] = lambda s: 42
                    ns["__eq__"] = lambda s, o: True
                if kind == "none+eq":
                    ns["__hash__"] = None
                    ns["__eq__"] = lambda s, o: True
                if kind == "none-alone":
                    ns["__hash__"] = None
                C = mk({"x": int}, ns)
                try:
                    C = dataclass(C, unsafe_hash=u, eq=e, frozen=fz)
                    h = C.__dict__.get("__hash__", "absent")
                    row.append("absent" if h == "absent" else "None" if h is None else "own" if getattr(h, "__name__", "") == "<lambda>" else h.__qualname__)
                except TypeError as ex:
                    row.append("TypeError")
            print(u, e, fz, row)


@dataclass(unsafe_hash=True)
class Hashy:
    a: int
    b: list = field(default_factory=list, hash=False)
    c: int = field(default=0, compare=False)
    d: int = field(default=0, compare=False, hash=True)


print(hash(Hashy(1)) == hash((1, 0)), hash(Hashy(1, [2], 5, 3)) == hash((1, 3)))


@dataclass(frozen=True)
class FH:
    a: int
    b: Any = ()


print(hash(FH(1)) == hash((1, ())), hash(FH(1)) == hash(FH(1)), {FH(1), FH(1), FH(2)} == {FH(1), FH(2)})
err("unhashable field", lambda: hash(FH(1, [])))
err("unhashable class", lambda: hash(P(1)))


@dataclass(frozen=True)
class FHEmpty:
    pass


print(hash(FHEmpty()) == hash(()), FHEmpty.__hash__.__qualname__)

print("---- frozen")


@dataclass(frozen=True)
class F:
    a: int
    b: list = field(default_factory=list)


f1 = F(1)
err("assign field", lambda: setattr(f1, "a", 2))
err("assign new", lambda: setattr(f1, "zz", 2))
err("delete field", lambda: delattr(f1, "a"))
err("delete new", lambda: delattr(f1, "zz"))
err("object.__setattr__", lambda: object.__setattr__(f1, "a", 5) or f1)
try:
    f1.b = 1
except FrozenInstanceError as e:
    print(repr(e), e.args, isinstance(e, AttributeError), type(e).__module__)
print(F.__setattr__.__qualname__, F.__delattr__.__qualname__, F.__setattr__.__name__)
f1.b.append(3)
print(f1)


class FSub(F):
    pass


fs = FSub(1)
fs.extra = 3
print(fs.extra)
del fs.extra
err("sub field", lambda: setattr(fs, "a", 2))
err("sub del field", lambda: delattr(fs, "b"))
err("sub del missing", lambda: delattr(fs, "nothing"))


class FSub2(F):
    def __setattr__(self, n, v):
        print("FSub2 set", n)
        super().__setattr__(n, v)


fs2 = FSub2(1)
fs2.q = 5
print(fs2.q)
err("FSub2 field", lambda: setattr(fs2, "a", 5))


class LoudBase:
    def __setattr__(self, n, v):
        print("base set", n)
        object.__setattr__(self, n, v)

    def __delattr__(self, n):
        print("base del", n)
        object.__delattr__(self, n)


@dataclass(frozen=True)
class FB(LoudBase):
    a: int


class FBS(FB):
    pass


x = FBS(1)
x.q = 1
del x.q
err("FBS field", lambda: setattr(x, "a", 1))
err("FB new", lambda: setattr(FB(1), "q", 1))


@dataclass(frozen=True)
class FPost:
    x: int
    y: int = field(default=0, init=False)

    def __post_init__(self):
        object.__setattr__(self, "y", self.x * 2)


print(FPost(3))

print("---- frozen inheritance")


@dataclass(frozen=True)
class FrozenBase:
    a: int = 0


@dataclass
class ThawedBase:
    a: int = 0


err("thawed from frozen", lambda: dataclass(mk({"b": int}, {"b": 1}, (FrozenBase,))))
err("frozen from thawed", lambda: dataclass(mk({"b": int}, {"b": 1}, (ThawedBase,)), frozen=True))
err("frozen from frozen", lambda: dataclass(mk({"b": int}, {"b": 1}, (FrozenBase,)), frozen=True)())
err("thawed from thawed", lambda: dataclass(mk({"b": int}, {"b": 1}, (ThawedBase,)))())
err("mixed, thawed", lambda: dataclass(mk({}, {}, (FrozenBase, type("T2", (ThawedBase,), {})))))
err("mixed, frozen", lambda: dataclass(mk({}, {}, (type("T3", (FrozenBase,), {}), ThawedBase)), frozen=True))
err("plain base", lambda: dataclass(mk({"b": int}, {}, (Plain,)), frozen=True)(1))
err("plain over frozen", lambda: dataclass(mk({"c": int}, {"c": 2}, (type("Mid", (FrozenBase,), {}),)), frozen=True)())

print("---- inheritance")


@dataclass
class Base:
    x: Any = 15.0
    y: int = 0


@dataclass
class Derived(Base):
    z: int = 10
    x: int = 15


print(Derived(), [(f.name, f.type) for f in fields(Derived)], Derived.__doc__, Derived.__match_args__)


@dataclass
class KBase:
    x: Any = 15.0
    _: KW_ONLY
    y: int = 0
    w: int = 1


@dataclass
class KDerived(KBase):
    z: int = 10
    t: int = field(kw_only=True, default=0)


print(KDerived(1, 2, y=3, t=4), KDerived.__doc__, KDerived.__match_args__)


class NotDC(Base):
    extra: int = 9


@dataclass
class OverNotDC(NotDC):
    w: int = 0


print(OverNotDC(), [f.name for f in fields(OverNotDC)], OverNotDC.__doc__)


@dataclass
class Left:
    a: int = 1


@dataclass
class Right:
    b: int = 2


@dataclass
class Both(Left, Right):
    c: int = 3


print(Both(), Both.__doc__, [f.name for f in fields(Both)])


class DefaultsFromBase:
    v = 5


@dataclass
class TakesDefault(DefaultsFromBase):
    v: int


print(TakesDefault(), TakesDefault.__doc__)


@dataclass
class RedefNoDefault(Base):
    x: int


err("redefine without default", lambda: RedefNoDefault())
print(RedefNoDefault(1), RedefNoDefault.__doc__)
err("non-default after inherited default", lambda: dataclass(mk({"q": int}, {}, (Base,))))

print("---- KW_ONLY")


@dataclass
class K:
    a: int
    _: KW_ONLY
    b: int
    c: int = 3


print(K(1, b=2), K.__match_args__, K.__doc__, K.__init__.__kwdefaults__, [f.kw_only for f in fields(K)])
err("K positional", lambda: K(1, 2))
err("K missing", lambda: K(1))
err("K missing all", lambda: K())


@dataclass(kw_only=True)
class AllK:
    p: int
    q: int = 0
    r: int = field(default=1, kw_only=False)


print(AllK(5, p=1), AllK.__match_args__, AllK.__doc__, [f.kw_only for f in fields(AllK)])
err("AllK", lambda: AllK(1, 2))


@dataclass
class KwField:
    a: int = field(kw_only=True)
    b: int = 1
    c: int = field(kw_only=True, default=2)
    d: int = 3


print(KwField(a=0), KwField.__doc__, KwField.__match_args__)
err("two KW_ONLY", lambda: dataclass(mk({"a": KW_ONLY, "b": int, "c": KW_ONLY})))
C = dataclass(mk({"a": KW_ONLY, "b": int}, {"a": 3}))
print(C.a, C.__doc__)
C = dataclass(mk({"a": KW_ONLY, "b": int}, {"a": field(default=4)}))
print(clean(C.a))
C = dataclass(mk({"x": int, "k": KW_ONLY, "y": int}), kw_only=1)
print([f.kw_only for f in fields(C)], C.__doc__)

print("---- ClassVar")


@dataclass
class CV:
    a: int
    total: ClassVar[int] = 0
    plain: ClassVar = "p"
    lst: typing.ClassVar[list] = []


print(CV(1), CV.total, CV.plain, CV.lst, [f.name for f in fields(CV)], CV.__doc__, list(CV.__dataclass_fields__))
print(clean(CV.__dataclass_fields__["total"]))
err("ClassVar factory", lambda: dataclass(mk({"y": ClassVar[int]}, {"y": field(default_factory=list)})))
err("ClassVar kw_only", lambda: dataclass(mk({"y": ClassVar[int]}, {"y": field(kw_only=True)})))
err("ClassVar kw_only False", lambda: dataclass(mk({"y": ClassVar[int]}, {"y": field(kw_only=False, default=1)})))
err("ClassVar both", lambda: dataclass(mk({"y": ClassVar[int]}, {"y": field(kw_only=True, default_factory=list)})))
err("ClassVar no default", lambda: dataclass(mk({"y": ClassVar[int]}, {"y": field()})).__dict__.get("y", "gone"))
err("ClassVar field default", lambda: dataclass(mk({"y": ClassVar[int]}, {"y": field(default=7)})).y)
err("ClassVar replace", lambda: dataclasses.replace(CV(1), total=5))

print("---- InitVar fields")


@dataclass
class WithPost:
    a: int
    scale: InitVar[int] = 1
    b: int = field(init=False)
    off: InitVar[int] = field(default=0)

    def __post_init__(self, scale, off):
        print("post", scale, off)
        self.b = self.a * scale + off


w = WithPost(3, 4)
print(w, w.b, [f.name for f in fields(w)], WithPost.__doc__, WithPost.__match_args__, WithPost.scale, WithPost.off)
print(WithPost(1, off=5), clean(WithPost.__dataclass_fields__["scale"]))
err("InitVar attribute", lambda: WithPost(1).__dict__.get("scale", "not kept"))


@dataclass
class IVRequired:
    a: int
    iv: InitVar[int]

    def __post_init__(self, iv):
        print("post iv", iv)


print(IVRequired(1, 2), IVRequired.__match_args__, IVRequired.__doc__)
err("InitVar factory", lambda: dataclass(mk({"y": InitVar[int]}, {"y": field(default_factory=list)})))
err("InitVar kw_only", lambda: dataclass(mk({"y": InitVar[int]}, {"y": field(kw_only=True, default=3)})).__doc__)
err("InitVar mutable", lambda: dataclass(mk({"y": InitVar[list]}, {"y": []})).__doc__)
err("InitVar bare", lambda: dataclass(mk({"y": InitVar}, {"y": 1})).__doc__)


@dataclass
class NoPost:
    a: int
    iv: InitVar[int] = 0


print(NoPost(1, 2))
err("post missing args", lambda: dataclass(mk({"a": int, "iv": InitVar[int]}, {"__post_init__": lambda self: None}))(1, 2))

print("---- __post_init__")


class PostBase:
    def __post_init__(self):
        print("base post", type(self).__name__)


@dataclass
class InheritsPost(PostBase):
    a: int = 0


InheritsPost()


@dataclass
class PostOrder:
    a: list = field(default_factory=lambda: print("factory a") or [])
    b: int = field(default_factory=lambda: print("factory b") or 2, init=False)
    c: int = 3

    def __post_init__(self):
        print("post sees", self.a, self.b, self.c)


PostOrder()
PostOrder([1], 4)
p = PostOrder.__new__(PostOrder)
p.__post_init__ = lambda: print("instance post")
PostOrder.__init__(p, [], 0)


@dataclass(init=False)
class PostNoInit:
    a: int = 0

    def __post_init__(self):
        print("never")


PostNoInit()

print("---- defaults and factories")


@dataclass
class Defaults:
    a: list = field(default_factory=list)
    b: dict = field(default_factory=dict, repr=False)
    c: str = field(default="s", repr=False, compare=False)
    d: int = field(default=1, metadata={"unit": "kg"})
    e: list = field(default_factory=lambda: [1], init=False)
    f: int = field(default=5, init=False)
    g: Any = field(default=None, init=False)


d1, d2 = Defaults(), Defaults()
d1.a.append("x")
print(d1, d2, d1.a is not d2.a, d1.e is not d2.e, fields(Defaults)[3].metadata, Defaults.d, Defaults.f, "a" in Defaults.__dict__)
print(Defaults.__init__.__defaults__, Defaults.__doc__, d1.f, d1.g, d1.__dict__)
print(Defaults([1], {2: 3}, "t", 4))
err("init=False given", lambda: Defaults(e=1))


@dataclass
class FieldAttrs:
    x: int
    y: int = field(repr=False)
    z: int = field(repr=False, default=10)
    t: int = 20


print(hasattr(FieldAttrs, "x"), hasattr(FieldAttrs, "y"), FieldAttrs.z, FieldAttrs.t, FieldAttrs(1, 2))
err("mutable list", lambda: dataclass(mk({"x": list}, {"x": []})))
err("mutable dict", lambda: dataclass(mk({"x": dict}, {"x": {}})))
err("mutable set", lambda: dataclass(mk({"x": set}, {"x": set()})))
err("mutable bytearray", lambda: dataclass(mk({"x": Any}, {"x": bytearray()})))
err("mutable instance", lambda: dataclass(mk({"x": Any}, {"x": P(1)})))
err("field mutable", lambda: dataclass(mk({"x": list}, {"x": field(default=[])})))
err("tuple ok", lambda: dataclass(mk({"x": tuple}, {"x": ()}))())
err("frozen instance ok", lambda: dataclass(mk({"x": Any}, {"x": FH(1)}))())


class Unhash:
    __hash__ = None


err("own unhashable", lambda: dataclass(mk({"x": Any}, {"x": Unhash()})))


@dataclass
class SelfField:
    self: int
    x: int = 0


print(SelfField(1), SelfField(self=2), SelfField.__doc__, SelfField.__init__.__code__.co_varnames[:3] if hasattr(SelfField.__init__, "__code__") else "")

print("---- descriptors as defaults")


class Desc:
    def __init__(self, d):
        self.d = d

    def __set_name__(self, owner, name):
        print("set_name", owner.__name__, name)
        self.n = "_" + name

    def __get__(self, obj, t):
        if obj is None:
            return self.d
        return getattr(obj, self.n)

    def __set__(self, obj, v):
        print("desc set", v)
        setattr(obj, self.n, v)


@dataclass
class UD:
    x: int = Desc(10)


print(UD(), UD(3), fields(UD)[0].default, UD.__doc__)


class Desc2(Desc):
    def __get__(self, obj, t):
        if obj is None:
            raise AttributeError("no default")
        return getattr(obj, self.n)


@dataclass
class UD2:
    x: int = Desc2(10)


print(UD2(4), fields(UD2)[0].default is MISSING, UD2.__doc__)
err("UD2 no arg", lambda: UD2())


class Named:
    def __set_name__(self, owner, name):
        print("Named set_name", owner.__name__, name)

    def __repr__(self):
        return "Named()"


@dataclass(frozen=True)
class UD3:
    x: Any = field(default=Named())


print(UD3())

print("---- errors in order")
@dataclass(frozen=True)
class FB0:
    a: int = 0


@dataclass
class NB0:
    a: int = 0


combos = [
    ("order+mutable", lambda: dataclass(mk({"x": list}, {"x": []}), order=True, eq=False)),
    ("order+no annotation", lambda: dataclass(mk({}, {"y": field()}), order=True, eq=False)),
    ("order+frozen base", lambda: dataclass(mk({}, {}, (FB0,)), order=True, eq=False)),
    ("order+non-default", lambda: dataclass(mk({"x": int, "y": int}, {"x": 1}), order=True, eq=False)),
    ("non-default+__lt__", lambda: dataclass(mk({"x": int, "y": int}, {"x": 1, "__lt__": lambda s, o: 1}), order=True)),
    ("order+__lt__", lambda: dataclass(mk({}, {"__lt__": lambda s, o: 1}), order=True, eq=False)),
    ("no annotation+mutable", lambda: dataclass(mk({"x": list}, {"y": field(), "x": []}))),
    ("no annotation+frozen base", lambda: dataclass(mk({}, {"y": field()}, (FB0,)))),
    ("frozen base+non-default", lambda: dataclass(mk({"x": int, "y": int}, {"x": 1}, (FB0,)))),
    ("thawed base+non-default", lambda: dataclass(mk({"x": int, "y": int}, {"x": 1}, (NB0,)), frozen=True)),
    ("non-default+__hash__", lambda: dataclass(mk({"x": int, "y": int}, {"x": 1, "__hash__": lambda s: 1}), unsafe_hash=True)),
    ("__lt__+__setattr__", lambda: dataclass(mk({}, {"__lt__": lambda s, o: 1, "__setattr__": lambda s, n, v: 1}), order=True, frozen=True)),
    ("__setattr__+__hash__", lambda: dataclass(mk({}, {"__hash__": lambda s: 1, "__setattr__": lambda s, n, v: 1}), unsafe_hash=True, frozen=True)),
    ("__hash__+weakref_slot", lambda: dataclass(mk({}, {"__hash__": lambda s: 1}), unsafe_hash=True, weakref_slot=True)),
    ("weakref_slot+__slots__", lambda: dataclass(mk({}, {"__slots__": ()}), weakref_slot=True)),
    ("slots+__slots__", lambda: dataclass(mk({}, {"__slots__": ()}), slots=True)),
    ("__le__+__gt__", lambda: dataclass(mk({}, {"__le__": lambda s, o: 1, "__gt__": lambda s, o: 1}), order=True)),
    ("__ge__ alone", lambda: dataclass(mk({}, {"__ge__": lambda s, o: 1}), order=True)),
    ("__delattr__ alone", lambda: dataclass(mk({}, {"__delattr__": lambda s, n: 1}), frozen=True)),
    ("__setattr__ alone", lambda: dataclass(mk({}, {"__setattr__": lambda s, n, v: 1}), frozen=True)),
    ("mutable then ClassVar", lambda: dataclass(mk({"x": list, "y": ClassVar[int]}, {"x": [], "y": field(default_factory=list)}))),
    ("ClassVar then mutable", lambda: dataclass(mk({"y": ClassVar[int], "x": list}, {"x": [], "y": field(default_factory=list)}))),
    ("two KW_ONLY+mutable after", lambda: dataclass(mk({"x": list, "a": KW_ONLY, "c": KW_ONLY}, {"x": []}))),
    ("mutable after two KW_ONLY", lambda: dataclass(mk({"a": KW_ONLY, "c": KW_ONLY, "x": list}, {"x": []}))),
    ("two missing annotations", lambda: dataclass(mk({}, {"p": field(), "q": field()}))),
    ("weakref_slot alone", lambda: dataclass(mk({"x": int}), weakref_slot=True)),
]
for label, fn in combos:
    err(label, fn)

print("---- what a class holds after an error")
C = mk({"x": int, "z": int, "y": int}, {"x": 1, "z": field(default=2)})
err("non-default", lambda: dataclass(C))
print(held(C, "x", "z"), C.__dict__.get("z"), "__dataclass_params__" in C.__dict__)
C = mk({"z": int, "x": list}, {"x": [], "z": field(default=2)})
err("mutable", lambda: dataclass(C))
print(held(C, "x", "z"), clean(C.__dict__.get("z")))
C = mk({"x": int}, {"__lt__": 1})
err("__lt__", lambda: dataclass(C, order=True))
print(held(C), C.__dict__["__hash__"])
C = mk({"x": int}, {"__hash__": 1})
err("__hash__", lambda: dataclass(C, unsafe_hash=True))
print(held(C))
C = mk({"x": int})
err("weakref", lambda: dataclass(C, weakref_slot=True))
print(held(C), C.__doc__)
C = mk({"x": int})
err("order without eq", lambda: dataclass(C, order=True, eq=False))
print(held(C), C.__doc__)
C = mk({"x": int}, {"__setattr__": lambda s, n, v: None, "__lt__": 1})
err("__setattr__", lambda: dataclass(C, frozen=True))
print(held(C))

print("---- __doc__")


@dataclass
class DocAll:
    a: int
    b: list[int] = field(default_factory=list)
    c: Optional[int] = None
    d: "str" = "x"
    e: InitVar[int] = 3
    f: ClassVar[int] = 4
    g: typing.Union[int, str] = 5
    h: typing.List[int] = field(default=(1,), kw_only=True)
    i: typing.Callable[[int], str] = len
    j: Plain = field(default_factory=Plain, init=False)
    k: dict[str, list[int]] = None
    l: int | None = None
    m: Any = 1.5
    n: typing.Dict[str, int] = None
    o: Plain = None
    p: type[int] = int
    q: tuple[int, ...] = ()
    r: typing.Literal["a", 1] = "a"
    s: None = None
    t: dataclasses.Field = None
    u: typing.Tuple[()] = ()
    v: str = "it's"
    w: bytes = b"\x00"
    x: float = 1e100
    y: object = print
    z: float = float("-inf")

    def __post_init__(self, e):
        pass


print(DocAll.__doc__)


@dataclass
class DocInit:
    x: int

    def __init__(self, a: int, /, b: "str" = "q", *args: int, c, d: list = None, **kw: typing.Any) -> None:
        pass


print(DocInit.__doc__)


@dataclass
class DocInit2:
    x: int

    def __init__(self, *, k=1) -> int:
        pass


print(DocInit2.__doc__)


@dataclass
class DocInit3:
    x: int

    def __init__(this, *a, **k):
        pass


print(DocInit3.__doc__)


@dataclass
class DocInit4:
    x: int
    __init__ = lambda self, z=3: None


print(DocInit4.__doc__)


class InitBase:
    def __init__(self, p, q=2):
        pass


@dataclass(init=False)
class DocFromBase(InitBase):
    x: int


print(DocFromBase.__doc__)


@dataclass(init=False)
class DocFromDC(Base):
    w: int = 2


print(DocFromDC.__doc__)


@dataclass
class DocNew:
    x: int

    def __new__(cls, n, m=0):
        return object.__new__(cls)


print(DocNew.__doc__)


@dataclass(init=False)
class DocNew2:
    x: int

    def __new__(cls, n, m=0):
        return object.__new__(cls)


print(DocNew2.__doc__)


class NewBase:
    def __new__(cls, *a, **k):
        return object.__new__(cls)


@dataclass
class DocNew3(NewBase):
    x: int


@dataclass(init=False)
class DocNew4(NewBase):
    x: int


print(DocNew3.__doc__, DocNew4.__doc__)


@dataclass(init=False)
class DocInt(int):
    x: int = 0


@dataclass(init=False)
class DocExc(Exception):
    x: int = 0


print(DocInt.__doc__, DocExc.__doc__)


class Documented:
    "base doc"


@dataclass
class DocInherit(Documented):
    x: int = 1


@dataclass
class DocOwn:
    "own doc"
    x: int = 1


@dataclass
class DocEmpty:
    ""
    x: int = 1


print(repr(DocInherit.__doc__), repr(DocOwn.__doc__), repr(DocEmpty.__doc__))


@dataclass
class DocSub(DocOwn):
    y: int = 0


print(DocSub.__doc__)


@dataclass
class Fwd:
    x: "Undefined"
    y: "list[Undefined]" = None
    z: Undefined2 = None


print(Fwd.__doc__, fields(Fwd)[0].type, type(fields(Fwd)[0].type).__name__, fields(Fwd)[2].type)

print("---- __match_args__")


@dataclass
class MA:
    a: int
    b: int = field(init=False, default=0)
    c: InitVar[int] = 0
    d: int = field(kw_only=True, default=0)
    e: ClassVar[int] = 0
    f: int = 1


print(MA.__match_args__)


@dataclass(match_args=False)
class NoMA:
    a: int


@dataclass
class OwnMA:
    __match_args__ = ("z",)
    a: int


print(hasattr(NoMA, "__match_args__"), OwnMA.__match_args__)


@dataclass
class MASub(MA):
    g: int = 2


print(MASub.__match_args__)
match MA(5, f=7):
    case MA(a, c, f):
        print("matched", a, c, f)
match MA(5):
    case MA(a=5, b=0):
        print("matched kw")

print("---- string annotations")
import dataclasses as dc
import typing as t
CVAlias = ClassVar


@dataclass
class Text:
    a: "ClassVar[int]" = 1
    b: "typing.ClassVar[int]" = 2
    c: "t.ClassVar" = 3
    d: "  t . ClassVar[int]" = 4
    e: "CVAlias[int]" = 5
    f: "typing.Optional[int]" = 6
    g: "Final" = 7
    h: "InitVar[int]" = 8
    i: "dc.InitVar[int]" = 9
    j: "dataclasses.InitVar" = 10
    k: "List[ClassVar]" = 11
    l: "ClassVar" = 12
    m: "dc.ClassVar" = 13
    n: "typing.InitVar" = 14
    o: "1ClassVar" = 15
    p: "dataclasses.KW_ONLY"
    q: int = 16
    r: "Nope.ClassVar" = 17
    s: "" = 18
    u: "  " = 19


print([f.name for f in fields(Text)], Text.__match_args__)
print(Text.__doc__)


@dataclass
class TextKW:
    a: int
    k: "KW_ONLY"
    b: int


@dataclass
class TextKW2:
    a: int
    k: "dc . KW_ONLY"
    b: int


@dataclass
class TextKW3:
    a: int
    k: "typing.KW_ONLY"
    b: int = 0


print(TextKW.__doc__, TextKW2.__doc__, TextKW3.__doc__)

print("---- abstract methods")


class AB(abc.ABC):
    @abc.abstractmethod
    def __repr__(self):
        ...


@dataclass
class AC(AB):
    a: int


@dataclass(repr=False)
class AC2(AB):
    a: int


print(AC.__abstractmethods__, AC(1), AC2.__abstractmethods__)
err("abstract", lambda: AC2(1))


class ABEq(abc.ABC):
    @abc.abstractmethod
    def __eq__(self, o):
        ...

    @abc.abstractmethod
    def __lt__(self, o):
        ...


@dataclass(order=True)
class ACEq(ABEq):
    a: int = 0


print(ACEq.__abstractmethods__, ACEq() <= ACEq())

print("---- __replace__ and others set")


class HasReplace:
    def __replace__(self, **k):
        return "mine"


@dataclass
class InheritsReplace(HasReplace):
    a: int = 1


@dataclass
class OwnReplace:
    a: int = 1

    def __replace__(self, **k):
        return "own"


print(InheritsReplace().__replace__(a=4), InheritsReplace.__replace__.__name__, OwnReplace().__replace__(), dataclasses.replace(OwnReplace(), a=3))
print(P.__replace__ is InheritsReplace.__replace__, P.__replace__.__qualname__, P.__replace__.__module__)
err("__replace__ positional", lambda: P(1).__replace__(2))


class Meta(type):
    def __setattr__(cls, name, value):
        if name in ("__init__", "__repr__", "__hash__", "__doc__", "__match_args__", "x"):
            print("meta set", name)
        super().__setattr__(name, value)

    def __delattr__(cls, name):
        print("meta del", name)
        super().__delattr__(name)


class WithMeta(metaclass=Meta):
    y: int = field()
    x: int = field(default=3)


WithMeta = dataclass(WithMeta)
print(WithMeta(y=1), type(WithMeta).__name__, WithMeta.x, hasattr(WithMeta, "y"))
