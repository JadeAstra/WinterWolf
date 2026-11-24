# dataclasses as CPython 3.14 has it: the methods a dataclass is given (__init__, __repr__,
# __eq__, the order ones, __hash__ by CPython's table, __match_args__, __replace__), field() with
# defaults, default_factory, init, repr, compare, hash, kw_only and metadata, KW_ONLY, InitVar
# and __post_init__, ClassVar left out, frozen classes, inheritance, slots, fields, asdict,
# astuple, replace, make_dataclass, is_dataclass, and the errors CPython gives.
import dataclasses
from dataclasses import dataclass, field, fields, asdict, astuple, replace, make_dataclass, is_dataclass, InitVar, KW_ONLY
from dataclasses import FrozenInstanceError
from typing import ClassVar, Any


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


@dataclass
class Point:
    x: int
    y: int = 0


p = Point(1, 2)
print(p, Point(3), p == Point(1, 2), p != Point(1, 3), p == (1, 2), Point.__match_args__, Point.__doc__)
print(Point.__hash__, Point.__dataclass_params__ if False else "", [f.name for f in fields(p)], fields(Point)[1].default)
print(asdict(p), astuple(p), replace(p, y=9), is_dataclass(p), is_dataclass(Point), is_dataclass(3), p.__replace__(x=0))
err(lambda: Point())
err(lambda: Point(1, 2, 3))
err(lambda: Point(1, z=3))
err(lambda: p < Point(2, 0))
err(lambda: replace(p, z=1))
err(lambda: fields(3))


@dataclass(order=True, frozen=True)
class Version:
    major: int
    minor: int = 0
    tag: str = field(default="", compare=False)


a, b = Version(1, 2), Version(1, 10, "rc")
print(a < b, a <= b, a > b, sorted([b, a]), hash(a) == hash(Version(1, 2, "x")), a == Version(1, 2, "other"))
err(lambda: setattr(a, "major", 3))
err(lambda: delattr(a, "minor"))
print(Version.__hash__ is not None, Version(2).__repr__(), replace(a, minor=5))


@dataclass
class Inventory:
    items: list[str] = field(default_factory=list)
    counts: dict = field(default_factory=dict, repr=False)
    secret: str = field(default="s", repr=False, compare=False)
    meta: int = field(default=1, metadata={"unit": "kg"})
    total: ClassVar[int] = 0


i1, i2 = Inventory(), Inventory()
i1.items.append("a")
print(i1, i2, i1.items is not i2.items, fields(Inventory)[3].metadata, len(fields(Inventory)), Inventory.total)
err(lambda: dataclass(type("Bad", (), {"__annotations__": {"x": list}, "x": []})))


@dataclass
class Base:
    a: int
    b: str = "b"


@dataclass
class Derived(Base):
    c: float = 1.5
    a: int = 7


print(Derived(), Derived(1, "q", 2.0), [f.name for f in fields(Derived)], Derived.__match_args__)


@dataclass
class KW:
    x: int
    _: KW_ONLY
    y: int = 2
    z: int = 3


@dataclass(kw_only=True)
class AllKW:
    p: int
    q: int = 0


print(KW(1, z=5), KW.__match_args__, AllKW(p=1), AllKW.__match_args__)
err(lambda: KW(1, 2))
err(lambda: AllKW(1))


@dataclass
class WithPost:
    a: int
    scale: InitVar[int] = 1
    b: int = field(init=False)

    def __post_init__(self, scale):
        self.b = self.a * scale


w = WithPost(3, 4)
print(w, w.b, [f.name for f in fields(w)], WithPost.__init__.__name__)


@dataclass(eq=False)
class NoEq:
    v: int


print(NoEq(1) == NoEq(1), NoEq.__hash__ is object.__hash__)


@dataclass(unsafe_hash=True)
class Hashy:
    v: int
    w: list = field(default_factory=list, hash=False)


print(hash(Hashy(5)) == hash(Hashy(5, [1])), Hashy.__hash__ is not None)


@dataclass
class Unhashable:
    v: int


print(Unhashable.__hash__)
err(lambda: hash(Unhashable(1)))


@dataclass(slots=True)
class Slotted:
    x: int
    y: int = 0


s = Slotted(1)
print(s, Slotted.__slots__, hasattr(s, "__dict__"))
err(lambda: setattr(s, "z", 1))


@dataclass(frozen=True, slots=True)
class FrozenSlot:
    v: int


print(FrozenSlot(3), hash(FrozenSlot(3)) == hash(FrozenSlot(3)))


@dataclass
class Node:
    value: int
    children: list["Node"] = field(default_factory=list)


n = Node(1, [Node(2), Node(3, [Node(4)])])
print(n, asdict(n))
loop = Node(0)
loop.children.append(loop)
print(loop)

C = make_dataclass("C", ["x", ("y", int), ("z", int, field(default=5))], namespace={"double": lambda self: self.x * 2})
print(C(1, 2), C(1, 2).double(), C.__module__ if False else "", [f.type for f in fields(C)], C.__doc__)
err(lambda: dataclass(type("E", (), {"__annotations__": {"a": int, "b": int}, "a": 1})))
err(lambda: field(default=1, default_factory=list))


@dataclass
class Opt:
    name: str
    tags: tuple = ()
    ratio: float = 0.5


print(Opt("n"), Opt.__init__.__doc__ if False else "", Opt.__eq__.__qualname__, Opt.__repr__.__qualname__, Opt.__init__.__qualname__)
print(type(dataclasses.MISSING).__name__, repr(fields(Opt)[0])[:60])


@dataclass
class Mixed:
    a: Any
    b: "int" = 3


print(Mixed(1), fields(Mixed)[1].type, astuple(Mixed([1, (2, 3)], 4)))
