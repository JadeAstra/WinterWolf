# typing's NamedTuple (class and functional forms, defaults, generic, its errors), TypedDict (total,
# Required, NotRequired, ReadOnly, inheritance, the key sets, the functional form, its errors) and
# NewType.
from typing import *
import typing


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


T = TypeVar("T")


def ob(c):
    return [getattr(b, "__name__", None) if callable(b) and not isinstance(b, type) and type(b).__name__ == "function" else b for b in c.__orig_bases__]

print("-- NamedTuple")


class Point(NamedTuple):
    x: int
    y: int = 0
    label: str = "p"

    def norm(self):
        return abs(self.x) + abs(self.y)

    @property
    def twice(self):
        return self.x * 2

    k = 5


p = Point(3, -4)
print(p, p.norm(), p.twice, p.k, Point.k, p._fields, p._field_defaults, Point.__annotations__, p._replace(x=1))
print(p._asdict(), Point._make([1, 2, "q"]), Point(1), Point(x=2, label="z"), p[0], p[-1], len(p), tuple(p), p == (3, -4, "p"))
print(isinstance(p, tuple), Point.__mro__, Point.__bases__, ob(Point), type(Point), Point.__module__, Point.__qualname__)
print(Point.__match_args__, hash(p) == hash((3, -4, "p")))
x, y, lab = p
print(x, y, lab, p.count(3), p.index(-4), p + (1,), p * 2 if False else "")
err(lambda: Point())
err(lambda: Point(1, z=2))

Emp = NamedTuple("Emp", [("name", str), ("id", int)])
Emp2 = NamedTuple("Emp2", (("a", list[int]),))
print(Emp("a", 1), Emp.__annotations__, Emp._fields, Emp._field_defaults, ob(Emp))
print(Emp2([1]), Emp2.__annotations__, Emp.__mro__, Emp.__module__, Emp.__name__)
E3 = NamedTuple("E3", [])
print(E3(), E3._fields, E3.__annotations__)


class G(NamedTuple, Generic[T]):
    val: T
    other: int = 1


print(G(1), G[int], G[int](2), G.__parameters__, G.__mro__, ob(G), G[str].__origin__ is G)

print("-- NamedTuple errors")


def klass(src):
    try:
        g = {"NamedTuple": NamedTuple, "TypedDict": TypedDict, "Generic": Generic, "T": T, "Required": Required,
             "NotRequired": NotRequired, "ReadOnly": ReadOnly, "ClassVar": ClassVar, "Final": Final, "int": int, "str": str,
             "dict": dict, "object": object, "Point": Point}
        exec(src, g)
        c = g["K"]
        print("made", c.__mro__, getattr(c, "_fields", None), getattr(c, "__required_keys__", None) and sorted(c.__required_keys__),
              getattr(c, "__optional_keys__", None) and sorted(c.__optional_keys__))
    except Exception as e:
        print(type(e).__name__ + ":", e)


klass("class K(NamedTuple):\n  a: int = 1\n  b: int")
klass("class K(NamedTuple):\n  a: int = 1\n  b: int = 2\n  c: str")
klass("class K(NamedTuple):\n  _a: int")
klass("class K(NamedTuple):\n  a: int\n  a2: 3")
klass("class K(NamedTuple, object):\n  a: int")
klass("class K(Point): pass")
klass("class K(NamedTuple, dict):\n  a: int")
klass("class K(NamedTuple):\n  a: int\n  def _replace(self): pass")
klass("class K(NamedTuple):\n  a: int\n  _fields = 3")
klass("class K(NamedTuple):\n  def __init__(self): pass")
klass("class K(NamedTuple):\n  class: int")
klass("class K(NamedTuple):\n  a: ClassVar[int]")
klass("class K(NamedTuple):\n  pass")
klass("class K(NamedTuple):\n  a: int\n  _private = 1")
err(lambda: NamedTuple("X", [("a", int)], b=str))
err(lambda: NamedTuple("X", [("a", 3)]))
err(lambda: NamedTuple("X", [("a", int, 1)]))
err(lambda: NamedTuple("X", [("def", int)]))
err(lambda: NamedTuple("X", [("a", int), ("a", str)]))
err(lambda: NamedTuple())
err(lambda: NamedTuple("X", 3))
err(lambda: NamedTuple("X", [("_a", int)]))
print(NamedTuple.__name__, type(NamedTuple).__name__, NamedTuple.__module__)

print("-- TypedDict")


class Movie(TypedDict):
    name: str
    year: int


class Movie2(Movie, total=False):
    extra: list[str]


class Movie3(Movie2):
    rating: NotRequired[float]
    must: Required[int]


m = Movie(name="x", year=1)
print(m, type(m), Movie(), Movie({"a": 1}, b=2), Movie.__required_keys__, Movie2.__optional_keys__, Movie2.__required_keys__)
print(Movie2.__total__, Movie.__total__, Movie.__annotations__, Movie2.__annotations__, type(Movie).__name__, Movie.__module__)
print(sorted(Movie3.__required_keys__), sorted(Movie3.__optional_keys__), Movie3.__total__, Movie3.__annotations__)
print(is_typeddict(Movie), is_typeddict(dict), is_typeddict(Movie2), is_typeddict(TypedDict), is_typeddict(m), Movie2.__mro__)
print(ob(Movie), ob(Movie2), Movie.__bases__, Movie3.__bases__, sorted(Movie3.__mutable_keys__), Movie3.__readonly_keys__)
err(lambda: isinstance({}, Movie))
err(lambda: issubclass(dict, Movie))
err(lambda: isinstance({}, TypedDict))

TD = TypedDict("TD", {"a": int, "b": NotRequired[str]})
TD2 = TypedDict("TD2", {"a": int, "in": str}, total=False)
TD3 = TypedDict("TD3", {})
print(TD.__required_keys__, TD.__optional_keys__, TD(a=1), TD2.__optional_keys__ == {"a", "in"}, TD2.__total__, TD3.__annotations__)
print(TD.__name__, TD.__qualname__, TD.__module__, ob(TD), TD.__annotations__, TD3.__required_keys__)


class Opt(TypedDict, total=False):
    a: Required[int]
    b: str
    c: ReadOnly[int]
    d: Required[ReadOnly[list[int]]]
    e: Annotated[NotRequired[int], "m"]
    f: NotRequired[Annotated[int, "n"]]


print(sorted(Opt.__required_keys__), sorted(Opt.__optional_keys__), sorted(Opt.__readonly_keys__), sorted(Opt.__mutable_keys__))
print(Opt.__annotations__)


class GTD(TypedDict, Generic[T]):
    item: T
    n: int


print(GTD[int], GTD.__parameters__, GTD.__mro__, ob(GTD), GTD[int](item=1, n=2), GTD.__required_keys__ == {"item", "n"})

klass("class K(TypedDict, dict): pass")
klass("class K(TypedDict, object): pass")
klass("class K(TypedDict):\n  a: 3")
klass("class K(TypedDict):\n  a: int\nclass K(K):\n  a: ReadOnly[int]")
klass("class K(TypedDict):\n  a: ReadOnly[int]\nclass K(K):\n  a: int")
klass("class K(TypedDict):\n  a: ClassVar[int]")
klass("class K(TypedDict):\n  a: Final[int]")
klass("class K(TypedDict, total=False):\n  a: int\nclass K(K, total=True):\n  b: int")
klass("class K(TypedDict):\n  a: int\n  def m(self): pass")
klass("class K(TypedDict, other=1):\n  a: int")
klass("class K(TypedDict):\n  a: int = 3")
err(lambda: TypedDict("X", {"a": 3}))
err(lambda: TypedDict("X", {"a": int}, b=str))
err(lambda: TypedDict())
err(lambda: TypedDict("X", {"a": int}, total=False, extra=1))
print(TypedDict.__name__, type(TypedDict).__name__, TypedDict.__module__)

print("-- NewType")
UserId = NewType("UserId", int)
Nested = NewType("Nested", UserId)
Dotted = NewType("a.b.Name", str)
print(UserId, UserId(5), UserId.__supertype__, UserId.__name__, UserId.__qualname__, type(UserId(5)), UserId.__module__, type(UserId))
print(Nested, Nested(3), Nested.__supertype__, Dotted, Dotted.__name__, Dotted.__qualname__, UserId | None, None | UserId, UserId | str)
print(Union[UserId, int], Optional[UserId], List[UserId], list[UserId], UserId.__reduce__(), UserId == UserId)
print(NewType("Q", list[int]), NewType("Q", list[int])([1]), NewType(name="N", tp=int), callable(UserId))
err(lambda: type("X", (UserId,), {}))
err(lambda: isinstance(3, UserId))
err(lambda: issubclass(int, UserId))
err(lambda: UserId(1, 2))
err(lambda: NewType("X"))
err(lambda: NewType("X", 3))
err(lambda: UserId[int])


class Base:
    pass


Derived = NewType("Derived", Base)
print(Derived(Base()).__class__.__name__, Derived.__supertype__)
