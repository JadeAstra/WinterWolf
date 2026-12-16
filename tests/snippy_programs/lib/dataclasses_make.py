# dataclasses: make_dataclass() with every form of field and every argument, its errors, its
# annotations; slots=True and weakref_slot=True (the class made again, __slots__ with field docs,
# inherited slots, __getstate__ / __setstate__, super() and __class__ in its methods, frozen and
# slotted together), and the order a metaclass sees attributes set in.
import dataclasses
import typing
import annotationlib
from dataclasses import dataclass, field, fields, make_dataclass, InitVar, KW_ONLY, MISSING
from typing import ClassVar, Any

ADDR = hex(id(MISSING))


def err(label, f):
    try:
        r = f()
        print(label, "->", str(r).replace(ADDR, "ADDR"))
    except Exception as e:
        print(label, "!", type(e).__name__ + ":", str(e).replace(ADDR, "ADDR"))


print("---- make_dataclass: fields")
C = make_dataclass("C", ["a", ("b", int), ("c", "str", field(default="x")), ("d", list, field(default_factory=list))])
print(C, C.__name__, C.__qualname__, C.__module__, C.__doc__, C(1, 2))
print(C.__annotations__, [f.type for f in fields(C)], fields(C)[0].type is typing.Any)
print(annotationlib.get_annotations(C, format=annotationlib.Format.STRING))
print(annotationlib.get_annotations(C, format=annotationlib.Format.FORWARDREF))
print(annotationlib.get_annotations(C, format=annotationlib.Format.VALUE))
print(C.__annotate__(1), C.__annotate__(3), C.__annotate__(4))
err("annotate 2", lambda: C.__annotate__(2))
C2 = make_dataclass("C2", [("x", int, 5)])
print(C2(), C2.x, C2.__doc__)
err("mutable third", lambda: make_dataclass("X", [("a", int, [])]))
print(make_dataclass("S", "ab").__doc__, make_dataclass("S", iter(["p", "q"])).__doc__, make_dataclass("S", ()).__doc__)
print(make_dataclass("G", [("x", "typing.Any")]).__doc__, make_dataclass("H", ["a", ("b", typing.Any)]).__doc__)
print(make_dataclass("I", [("x", InitVar[int]), ("y", ClassVar[int], field(default=4))]).__doc__)
print(make_dataclass("J", [("k", KW_ONLY), ("x", int)]).__doc__, make_dataclass("J2", [("x", int, field(kw_only=True))]).__doc__)
print(make_dataclass("K", ["match", "_", "type", "case"]).__doc__)
print(make_dataclass("M", [["a", int], ("b", int, field(default=1, repr=False))])(2))

print("---- make_dataclass: errors")
err("int item", lambda: make_dataclass("X", ["a", 3]))
err("one-tuple", lambda: make_dataclass("X", [("a",)]))
err("four-tuple", lambda: make_dataclass("X", [("a", int, 1, 2)]))
err("empty tuple", lambda: make_dataclass("X", [()]))
err("int name", lambda: make_dataclass("X", [(3, int)]))
err("spaced name", lambda: make_dataclass("X", ["a b"]))
err("empty name", lambda: make_dataclass("X", [""]))
err("digit name", lambda: make_dataclass("X", ["1a"]))
err("keyword", lambda: make_dataclass("X", ["class"]))
err("keyword None", lambda: make_dataclass("X", [("None", int)]))
err("duplicate", lambda: make_dataclass("X", ["a", ("a", int)]))
err("duplicate keyword", lambda: make_dataclass("X", ["for", "for"]))
err("duplicate after bad", lambda: make_dataclass("X", ["a", "a", 3]))
err("fields None", lambda: make_dataclass("X", None))
err("fields int", lambda: make_dataclass("X", 5))
err("no args", lambda: make_dataclass())
err("one arg", lambda: make_dataclass("X"))
err("three positional", lambda: make_dataclass("X", [], ()))
err("unknown kw", lambda: make_dataclass("X", [], foo=1))
err("near kw", lambda: make_dataclass("X", [], frozn=True))
err("decorator None", lambda: make_dataclass("E", ["q"], decorator=None))
err("non-default after default", lambda: make_dataclass("E", [("a", int, field(default=1)), "b"]))
err("name not identifier", lambda: make_dataclass("not ident", []))
err("order without eq", lambda: make_dataclass("E", [], order=True, eq=False))

print("---- make_dataclass: arguments")
B = make_dataclass("B", [("x", int, field(default=0))], frozen=True)
D = make_dataclass("D", [("y", int, field(default=1))], bases=(B,), namespace={"z": 3, "__doc__": "dd", "m": lambda self: self.y},
                   frozen=True, order=True, module="mymod")
print(D(), D.__mro__, D.z, D.__doc__, D.__module__, D().m(), D() < D(1, 2), D.__dataclass_params__)
for kw in [{"init": False}, {"repr": False}, {"eq": False}, {"order": True}, {"unsafe_hash": True}, {"frozen": True},
           {"match_args": False}, {"kw_only": True}, {"slots": True}, {"slots": True, "weakref_slot": True}]:
    E = make_dataclass("E", ["p", ("q", int, field(default=2))], **kw)
    print(kw, E.__dataclass_params__, E.__doc__, getattr(E, "__match_args__", None), getattr(E, "__slots__", None), E.__hash__ is None)


def deco(cls, **kw):
    print("deco", cls.__name__, kw)
    return dataclass(cls, **kw)


E = make_dataclass("E", ["q"], decorator=deco, slots=True, kw_only=True)
print(E(q=1), E.__slots__)
print(make_dataclass("E", ["q"], decorator=lambda c, **k: 5))
E = make_dataclass("E", [("q", int, field(default=1))], namespace={"q": 7, "r": 8})
print(E.q, E.r, E())


class Meta(type):
    def __new__(m, name, bases, ns, **kw):
        print("Meta", name, sorted(k for k in ns if not k.startswith("__")))
        return super().__new__(m, name, bases, ns)


class MB(metaclass=Meta):
    pass


F = make_dataclass("F", ["a", ("b", int, field(default=2))], bases=(MB,), namespace={"k": 1})
print(type(F).__name__, F(1), F.k)


def in_function():
    return make_dataclass("Local", ["v"])


print(in_function().__module__, in_function().__qualname__, in_function()(1))
print(make_dataclass("N", [], module=None).__module__, make_dataclass("N", [], module="x.y").__module__)

print("---- slots")


@dataclass(slots=True)
class S:
    a: int
    b: int = 2
    c: ClassVar[int] = 5
    d: InitVar[int] = 1
    e: int = field(default=9, init=False)

    def __post_init__(self, d):
        pass


s = S(1)
print(S.__slots__, s, S.c, s.e, S.__qualname__, S.__doc__, hasattr(s, "__dict__"), "c" in S.__dict__)
err("new attribute", lambda: setattr(s, "z", 1))
print(S.__dataclass_params__.slots, dataclasses.is_dataclass(S), [f.name for f in fields(S)])


@dataclass(slots=True)
class SDoc:
    a: int = field(default=0, doc="the a")
    b: int = 0
    c: ClassVar[int] = field(default=1, doc="not a slot")


print(SDoc.__slots__, fields(SDoc)[0].doc, fields(SDoc)[1].doc)


@dataclass(slots=True, weakref_slot=True)
class SDocW:
    a: int = field(default=0, doc="A")


print(SDocW.__slots__)


@dataclass(slots=True, weakref_slot=True)
class SW:
    a: int


print(SW.__slots__, SW(1))


class Base:
    __slots__ = ("a",)


@dataclass(slots=True)
class SB(Base):
    a: int
    b: int


print(SB.__slots__, SB(1, 2), SB.__doc__)


class Base2:
    __slots__ = "a"


@dataclass(slots=True)
class SB2(Base2):
    a: int
    b: int


print(SB2.__slots__)


class Base3:
    __slots__ = {"a": "doc"}


@dataclass(slots=True)
class SB3(Base3):
    a: int
    b: int


print(SB3.__slots__)


@dataclass(slots=True)
class SBase:
    a: int


@dataclass(slots=True)
class SSub(SBase):
    b: int


print(SSub.__slots__, SSub(1, 2))


@dataclass(slots=True, weakref_slot=True)
class WSub(SW):
    b: int = 0


class HasWeak:
    pass


@dataclass(slots=True, weakref_slot=True)
class WSub2(HasWeak):
    b: int = 0


@dataclass(slots=True)
class OverPlain(HasWeak):
    b: int = 0


print(WSub.__slots__, WSub2.__slots__, OverPlain.__slots__, hasattr(OverPlain(), "__dict__"))
err("own __slots__", lambda: dataclass(type("X", (), {"__slots__": (), "__annotations__": {}}), slots=True))
err("weakref_slot alone", lambda: dataclass(type("X", (), {"__annotations__": {}}), weakref_slot=True))

print("---- slots: the class made again")


@dataclass(slots=True)
class Sup(SBase):
    c: int = 0

    def get(self):
        return super().__repr__()

    def cls(self):
        return __class__

    @property
    def p(self):
        return super().__repr__()

    @classmethod
    def cm(cls):
        return __class__

    @staticmethod
    def sm():
        return __class__


print(Sup(1).get(), Sup(1).cls() is Sup, Sup(1).p, Sup.cm() is Sup, Sup.sm() is Sup)


class ISBase:
    def __init_subclass__(cls, **kw):
        print("init_subclass", cls.__name__, kw)


@dataclass(slots=True)
class IS(ISBase):
    a: int


class ISBase2:
    def __init_subclass__(cls, flag):
        print("init_subclass2", cls.__name__, flag)


def with_args():
    @dataclass(slots=True)
    class IS2(ISBase2, flag=1):
        a: int
    return IS2


err("init_subclass arguments", with_args)


class LoudMeta(type):
    def __setattr__(cls, name, value):
        print("set", name, str(value if not callable(value) or isinstance(value, type) else getattr(value, "__qualname__", "?")).replace(ADDR, "ADDR"))
        super().__setattr__(name, value)

    def __delattr__(cls, name):
        print("del", name)
        super().__delattr__(name)


class LM(metaclass=LoudMeta):
    y: int = field()
    x: int = field(default=3)

    def __post_init__(self):
        pass


LM2 = dataclass(LM, slots=True, frozen=True)
print(type(LM2).__name__, LM2 is LM, LM2.__slots__, LM2(1))
for kw in [{}, {"unsafe_hash": True}, {"eq": False}, {"order": True}, {"init": False, "repr": False, "match_args": False}]:
    print("==", kw)

    class LM3(metaclass=LoudMeta):
        y: int = field()
        x: int = field(default=3)

    dataclass(LM3, **kw)

print("---- frozen and slotted")


@dataclass(frozen=True, slots=True)
class FS:
    a: int
    b: list = field(default_factory=list)


fs = FS(1, [2])
print(fs, fs.__getstate__(), FS.__getstate__.__name__, FS.__setstate__.__qualname__, hash(FS(1, ())) == hash((1, ())))
g = FS.__new__(FS)
g.__setstate__([5, 6])
print(g)
err("assign field", lambda: setattr(fs, "a", 2))
err("assign new", lambda: setattr(fs, "zz", 1))
err("delete new", lambda: delattr(fs, "zz"))


class FSSub(FS):
    pass


err("subclass new", lambda: setattr(FSSub(1), "q", 2))
err("subclass field", lambda: setattr(FSSub(1), "a", 2))


@dataclass(frozen=True, slots=True)
class FS2(FS):
    c: int = 0


err("FS2 new", lambda: setattr(FS2(1), "zz", 1))
err("FS2 field", lambda: setattr(FS2(1), "c", 1))


@dataclass(frozen=True, slots=True)
class FSOwn:
    a: int

    def __getstate__(self):
        return "own"


print(FSOwn(1).__getstate__(), "__setstate__" in FSOwn.__dict__, FSOwn.__setstate__.__name__)


@dataclass(slots=True)
class NotFrozen:
    a: int


print("__getstate__" in NotFrozen.__dict__, "__setstate__" in NotFrozen.__dict__)


@dataclass(slots=True)
class RR:
    x: Any = None


rr = RR()
rr.x = rr
print(rr)
