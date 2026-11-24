# typing as CPython 3.14 has it: the special forms and their reprs, the generic aliases of the
# builtins and of collections.abc (List, Dict, Iterable[int]...), Optional and Union, Literal,
# Annotated, TypeVar, ParamSpec and TypeVarTuple, Generic classes and their substitution,
# PEP 695 (def f[T], class C[T], type X = ...), Protocol and runtime_checkable, NamedTuple and
# TypedDict, NewType, cast, overload, final, get_origin, get_args and get_type_hints.
import typing
from typing import (Any, Optional, Union, List, Dict, Tuple, Set, FrozenSet, Callable, Iterable, Iterator, Sequence, Mapping,
                    Literal, Final, ClassVar, Annotated, TypeVar, Generic, Protocol, runtime_checkable, NamedTuple, TypedDict,
                    NewType, cast, overload, final, get_origin, get_args, get_type_hints, Type, NoReturn, Never, Self,
                    ParamSpec, TypeVarTuple, Concatenate, Unpack, Required, NotRequired, TypeAlias, LiteralString,
                    TYPE_CHECKING, AnyStr, SupportsInt, SupportsAbs, assert_never, assert_type, reveal_type, TypeGuard,
                    TypeIs, override, DefaultDict, Counter, Deque, OrderedDict, Generator, ReadOnly, is_typeddict)
import collections


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


print(Any, Optional[int], Union[int, str], Union[int], Optional[Union[int, str]], List[int], Dict[str, List[int]], Tuple[int, ...])
print(Tuple[()], Set[str], FrozenSet[int], Callable[[int], str], Callable[..., None], Iterable[int], Mapping[str, Any], Type[int])
print(List, Dict, Callable, Tuple, Iterable, Literal[1, "a", None], Final[int], ClassVar[list[int]], Annotated[int, "meta", 3])
print(NoReturn, Never, Self, LiteralString, TypeAlias, Generator[int, None, None], Generator[int], DefaultDict[str, int], Deque[int])
print(type(List[int]).__name__, List[int].__origin__, List[int].__args__, get_origin(List[int]), get_args(Dict[str, int]))
print(get_origin(int | str), get_args(int | str), get_origin(Union[int, str]), get_args(Optional[int]), get_origin(Literal[1]))
print(get_args(Callable[[int, str], bool]), get_origin(Callable[[int], str]), get_args(Annotated[int, "x"]), get_origin(int), get_args(int))
print(Union[int, str] == (int | str), Optional[int] == (int | None), List[int] == list[int], List[int] == List[int], Literal[1, 2] == Literal[2, 1])
print(Union[int, Union[str, int]], Union[int, None, str], Literal[1, Literal[2, 3]], Annotated[Annotated[int, 1], 2])
print(isinstance([], List), isinstance({}, typing.Mapping), issubclass(list, Sequence), isinstance(3, Any) if False else "")
err(lambda: isinstance([], List[int]))
err(lambda: Union[()])
err(lambda: Optional[int, str])
err(lambda: Final[int, str])
err(lambda: List[int, str])
err(lambda: Any())
err(lambda: Literal())
err(lambda: Annotated[int])
err(lambda: type(type("A2", (Any,), {})()).__name__)

T = TypeVar("T")
KT = TypeVar("KT", bound=str)
N = TypeVar("N", int, float)
C = TypeVar("C", covariant=True)
D = TypeVar("D", default=int)
print(T, KT, N, C, T.__name__, KT.__bound__, N.__constraints__, C.__covariant__, D.__default__, T.__default__, T.has_default())
print(List[T], Dict[KT, T], List[T][int], Dict[str, T][int], Callable[[T], KT][int, str], List[T].__parameters__, Dict[KT, T].__parameters__)
print(list[T][int], dict[str, T].__parameters__, (T | None)[int], tuple[T, ...][str])
err(lambda: List[T][int, str])
err(lambda: TypeVar("X", int))
err(lambda: TypeVar("X", covariant=True, contravariant=True))
P = ParamSpec("P")
Ts = TypeVarTuple("Ts")
print(P, P.args, P.kwargs, Ts, Unpack[Ts], tuple[*Ts], Callable[P, int], Callable[Concatenate[int, P], str], Callable[P, T][[int], str])


class Box(Generic[T]):
    def __init__(self, item: T):
        self.item = item

    def get(self) -> T:
        return self.item


b = Box[int](3)
print(Box[int], Box[int].__origin__ is Box, b.get(), b.__orig_class__, Box.__parameters__, Box.__orig_bases__, Box.__mro__)
err(lambda: Box[int, str])
err(lambda: Generic[int])
err(lambda: type(Generic()).__name__)


class Pair(Generic[KT, T]):
    pass


class StrPair(Pair[str, T]):
    pass


print(Pair[str, int], StrPair.__parameters__, StrPair[bytes], StrPair.__orig_bases__)


def first[X](items: list[X]) -> X:
    return items[0]


class Stack[E]:
    def __init__(self):
        self.items: list[E] = []


type Vec = list[float]
type Matrix[R] = list[list[R]]
print(first([5]), first.__type_params__, Stack.__type_params__, Stack.__parameters__, Stack[int], Stack.__mro__)
print(Vec, Vec.__value__, Vec.__name__, Matrix, Matrix.__type_params__, Matrix[int], type(Vec).__name__, Matrix[int].__value__)
X0 = first.__type_params__[0]
print(X0, type(X0).__name__, X0.__name__, first.__annotations__)


class Closable(Protocol):
    def close(self) -> None: ...


@runtime_checkable
class Sized2(Protocol):
    def __len__(self) -> int: ...


class F:
    def close(self):
        pass


print(isinstance([1], Sized2), isinstance(3, Sized2), issubclass(dict, Sized2), Closable.__protocol_attrs__ if hasattr(Closable, "__protocol_attrs__") else "")
err(lambda: isinstance(F(), Closable))
err(lambda: Closable())
print(isinstance(3, SupportsInt), isinstance("x", SupportsInt), isinstance(-2, SupportsAbs), typing.is_protocol(Sized2), typing.get_protocol_members(Sized2))


class Point(NamedTuple):
    x: int
    y: int = 0
    label: str = "p"

    def norm(self):
        return abs(self.x) + abs(self.y)


p = Point(3, -4)
print(p, p.norm(), p._fields, p._field_defaults, Point.__annotations__, p._replace(x=1), p._asdict(), Point._make([1, 2, "q"]))
print(isinstance(p, tuple), Point.__mro__, Point.__bases__, [b.__name__ for b in Point.__orig_bases__])
Emp = NamedTuple("Emp", [("name", str), ("id", int)])
print(Emp("a", 1), Emp.__annotations__, Emp._fields)
err(lambda: Point())


class Movie(TypedDict):
    name: str
    year: int


class Movie2(Movie, total=False):
    extra: list[str]


m = Movie(name="x", year=1)
print(m, type(m), Movie.__required_keys__, Movie2.__optional_keys__, Movie2.__required_keys__, Movie2.__total__, Movie.__annotations__)
print(is_typeddict(Movie), is_typeddict(dict), Movie2.__mro__, [b.__name__ for b in Movie.__orig_bases__])
TD = TypedDict("TD", {"a": int, "b": NotRequired[str]})
print(TD.__required_keys__, TD.__optional_keys__, TD(a=1))


class Opt(TypedDict, total=False):
    a: Required[int]
    b: str
    c: ReadOnly[int]


print(sorted(Opt.__required_keys__), sorted(Opt.__optional_keys__), Opt.__readonly_keys__, Opt.__mutable_keys__)
err(lambda: isinstance({}, Movie))

UserId = NewType("UserId", int)
print(UserId, UserId(5), UserId.__supertype__, UserId.__name__, type(UserId(5)), UserId.__module__)
err(lambda: type("X", (UserId,), {}))
print(cast(int, "s"), cast("list[int]", 3), assert_type(3, int), TYPE_CHECKING, AnyStr, AnyStr.__constraints__)


@overload
def area(x: int) -> int: ...


@overload
def area(x: str) -> str: ...


def area(x):
    return x


print(area(2), len(typing.get_overloads(area)))


@final
class Leaf:
    pass


print(Leaf.__final__, final(lambda: 0).__final__)
err(lambda: assert_never(3))


class Node:
    next: "Node | None"
    val: int
    kids: list["Node"]
    tag: ClassVar[str] = "n"
    hidden: Annotated[int, "doc"]


print(get_type_hints(Node))
print(get_type_hints(Node, include_extras=True)["hidden"])


def fn(a: "int", b: Optional["Node"] = None) -> "list[int]":
    pass


print(get_type_hints(fn))
print(typing.ForwardRef("int"), typing.Text, typing.Hashable, typing.Sized, typing.ByteString if False else "", typing.Pattern, typing.Match)
print(Self, typing.Required[int], typing.NotRequired[str], TypeGuard[int], TypeIs[str], Unpack[Ts], typing.NoDefault)
print(typing.dataclass_transform()(Box) is Box, override(lambda: 1).__override__, reveal_type(5))
print(Counter[str], OrderedDict[str, int], typing.ChainMap[str, int], typing.AsyncIterator[int], typing.Awaitable[str])
print(sorted(n for n in typing.__all__)[:20])
