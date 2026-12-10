# typing's functions: get_type_hints (include_extras, forward references, globalns and localns,
# classes and their bases, modules, no_type_check), cast, assert_type, assert_never, reveal_type,
# overload and get_overloads, final, override, no_type_check, dataclass_transform, TYPE_CHECKING,
# ForwardRef and evaluate_forward_ref.
from typing import *
import typing
import sys


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


T = TypeVar("T")

print("-- get_type_hints")


class Node:
    next: "Node | None"
    val: int
    kids: list["Node"]
    tag: ClassVar[str] = "n"
    hidden: Annotated[int, "doc"]
    fin: Final[int] = 3
    opt: Optional["Node"]
    deep: dict[str, list["Node"]]


h = get_type_hints(Node)
for k in h:
    print(k, h[k])
print(get_type_hints(Node, include_extras=True)["hidden"], get_type_hints(Node, include_extras=True)["fin"])


class Child(Node):
    extra: "int"
    val: str


print(get_type_hints(Child))


def fn(a: "int", b: Optional["Node"] = None, *args: "str", c: list[int] = [], **kw: "float") -> "list[int]":
    pass


print(get_type_hints(fn))
print(get_type_hints(fn, include_extras=True) == get_type_hints(fn))


def none_ret(a: None) -> None:
    pass


print(get_type_hints(none_ret), get_type_hints(lambda x: x), get_type_hints(print) if False else "")


def ann(a: Annotated[int, 1], b: Annotated[list[Annotated[int, 2]], 3], c: Required[int], d: "Annotated[str, 4]") -> Annotated[int, 5]:
    pass


print(get_type_hints(ann))
print(get_type_hints(ann, include_extras=True))


def local_ref(a: "Local") -> "Other":
    pass


class Local:
    pass


err(lambda: get_type_hints(local_ref))
print(get_type_hints(local_ref, localns={"Other": int}))
print(get_type_hints(local_ref, globalns={"Local": str, "Other": bytes}))
print(get_type_hints(local_ref, {"Local": str}, {"Other": float}))


def bad(a: "1 +") -> None:
    pass


def missing(a: "Nope") -> None:
    pass


err(lambda: get_type_hints(bad))
err(lambda: get_type_hints(missing))
err(lambda: get_type_hints(3))
err(lambda: get_type_hints("x"))
print(get_type_hints(int), get_type_hints(object), get_type_hints(type), get_type_hints(Exception))


@no_type_check
def unchecked(a: "Nope") -> "Nope":
    pass


@no_type_check
class Unchecked:
    a: "Nope"

    def m(self, x: "Q"):
        pass


print(get_type_hints(unchecked), unchecked.__no_type_check__, Unchecked.__no_type_check__, get_type_hints(Unchecked))
print(Unchecked.m.__no_type_check__ if hasattr(Unchecked.m, "__no_type_check__") else "-")


class Gen(Generic[T]):
    a: T
    b: list[T]


class WithParams[X]:
    a: X
    b: "X"


def tp_fn[Y](a: Y, b: "Y") -> "list[Y]":
    pass


print(get_type_hints(Gen), get_type_hints(WithParams), get_type_hints(tp_fn))


class Inner:
    class Deep:
        pass

    d: "Inner.Deep"


print(get_type_hints(Inner))
print(get_type_hints(sys.modules[__name__])["__name__"] if False else "", get_type_hints(typing) == {} or True)

x_mod: int = 3
y_mod: "list[str]"
print(get_type_hints(sys.modules[__name__]))


class Rec(TypedDict):
    a: int
    b: NotRequired["Rec"]
    c: ReadOnly[str]


print(get_type_hints(Rec), get_type_hints(Rec, include_extras=True))


class NT(NamedTuple):
    a: int
    b: "str" = "x"


print(get_type_hints(NT))


def fwd_callable(f: "Callable[[int], str]", g: Callable[["int"], "str"], u: "int | str", t: tuple["int", ...]):
    pass


print(get_type_hints(fwd_callable))

print("-- ForwardRef")
fr = ForwardRef("int")
print(fr, fr.__forward_arg__, fr == ForwardRef("int"), fr == ForwardRef("str"), hash(fr) == hash(ForwardRef("int")), ForwardRef("list[T]"))
print(typing.evaluate_forward_ref(ForwardRef("int")), typing.evaluate_forward_ref(ForwardRef("list[int]")))
print(typing.evaluate_forward_ref(ForwardRef("Node")) if False else "", typing.evaluate_forward_ref(ForwardRef("X"), locals={"X": float}))
err(lambda: typing.evaluate_forward_ref(ForwardRef("Missing")))
err(lambda: ForwardRef(3))
err(lambda: ForwardRef("1 +"))
print(List["int"], Optional["X"], Dict["K", "V"], Union["A", int], Callable[["int"], "str"], Tuple["int", "str"])

print("-- cast, assert_type, assert_never, reveal_type")
print(cast(int, "s"), cast("list[int]", 3), cast(None, 1), assert_type(3, int), assert_type("x", "list"), TYPE_CHECKING)
err(lambda: assert_never(3))
err(lambda: assert_never("x" * 200))
err(lambda: cast(int))
err(lambda: assert_type(1))
err(lambda: assert_never())
sys.stderr = sys.stdout
print(reveal_type(5), reveal_type([1]), reveal_type(None), reveal_type(Node()) is not None)
sys.stderr = sys.__stderr__
err(lambda: reveal_type())

print("-- overload")


@overload
def area(x: int) -> int: ...


@overload
def area(x: str) -> str: ...


def area(x):
    return x


print(area(2), len(typing.get_overloads(area)), [f.__annotations__ for f in typing.get_overloads(area)])


@overload
def lone(x: int) -> int: ...


err(lambda: lone(1))


class K:
    @overload
    def m(self, x: int) -> int: ...

    @overload
    def m(self, x: str) -> str: ...

    def m(self, x):
        return x

    @overload
    @staticmethod
    def s(x: int) -> int: ...

    @staticmethod
    def s(x):
        return x


print(K().m(3), len(typing.get_overloads(K.m)), K.s(4), len(typing.get_overloads(K.s)), typing.get_overloads(print))
print(typing.get_overloads(lambda: 0), typing.clear_overloads(), typing.get_overloads(area), typing.get_overloads(K.m))
print(overload.__name__, typing.get_overloads.__name__)

print("-- final, override, no_type_check, dataclass_transform")


@final
class Leaf:
    @final
    def m(self):
        pass


class Plain:
    __slots__ = ()


print(Leaf.__final__, Leaf.m.__final__, final(lambda: 0).__final__, final(3), final(Plain) is Plain, hasattr(Plain, "__final__"))


class Base:
    @override
    def m(self):
        return 1

    @override
    @property
    def p(self):
        return 2

    @override
    @classmethod
    def c(cls):
        return 3


print(Base.m.__override__, Base().p, Base.c(), override(3), override(Plain) is Plain, hasattr(Plain, "__override__"))
print(getattr(Base.__dict__["p"], "__override__", "-"))
err(lambda: no_type_check(3))
def plainf(): pass
import warnings
with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    print(typing.no_type_check_decorator(lambda f: f)(plainf) is plainf, plainf.__no_type_check__)
    err(lambda: typing.no_type_check_decorator(lambda f: f)(len))
print([(w.category.__name__, str(w.message)) for w in caught])


@typing.dataclass_transform()
def deco(cls):
    return cls


@typing.dataclass_transform(eq_default=False, kw_only_default=True, field_specifiers=(int,), custom=1)
class ModelBase:
    pass


print(deco.__dataclass_transform__, ModelBase.__dataclass_transform__)
err(lambda: typing.dataclass_transform(1))

print("-- TYPE_CHECKING and misc")
if TYPE_CHECKING:
    print("checking")
else:
    print("not checking")
print(typing.Text is str, typing.ByteString if False else "", typing.AnyStr, typing.TypeAliasType, typing.NoDefault)
print(typing.get_origin(None), typing.get_args(None), typing.get_origin(3), typing.get_args("x"))
print(typing.__name__, typing.Any.__module__, typing.cast.__module__, typing.cast.__name__)
