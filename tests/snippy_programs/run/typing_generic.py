# typing's Generic: subscripting a generic class, substituting type variables (with bounds,
# constraints and defaults, ParamSpec and TypeVarTuple), the classes' __parameters__ and
# __orig_bases__, PEP 695's class C[T] and def f[T], and each of Generic's errors.
from typing import *
import typing
import collections.abc


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


T = TypeVar("T")
U = TypeVar("U")
V = TypeVar("V")
B = TypeVar("B", bound=int)
C = TypeVar("C", int, str)
D = TypeVar("D", default=int)
E = TypeVar("E", default=str)
P = ParamSpec("P")
Q = ParamSpec("Q", default=[int, str])
Ts = TypeVarTuple("Ts")
Ts2 = TypeVarTuple("Ts2", default=Unpack[tuple[int, str]])


class Box(Generic[T]):
    def __init__(self, item=None):
        self.item = item


class Pair(Generic[T, U]):
    pass


class Sub(Box[int]):
    pass


class Sub2(Pair[str, T]):
    pass


class Mixed(Box[T], Pair[T, U]):
    pass


class Explicit(Box[T], Pair[T, U], Generic[U, T]):
    pass


print("-- classes")
for c in (Box, Pair, Sub, Sub2, Mixed, Explicit):
    print(c.__name__, c.__parameters__, c.__orig_bases__ if "__orig_bases__" in c.__dict__ else "-", c.__mro__)
print(Box[int], Box[T], Box[list[T]], Pair[int, str], Pair[T, int], Sub2[bytes], Mixed[int, str], Explicit[int, str])
print(Box[int].__origin__, Box[int].__args__, Box[int].__parameters__, Pair[T, list[U]].__parameters__, get_origin(Box[int]), get_args(Pair[int, str]))
print(Box[int] == Box[int], Box[int] == Box[str], Box[int] != Box[int], hash(Box[int]) == hash(Box[int]), Box[T][int] == Box[int])
print(Pair[T, U][int, str], Pair[T, T][int], Pair[T, list[U]][int, str], Pair[T, U][U, T], Pair[T, U][list[V], V][int])
b = Box[int](3)
print(b.item, b.__orig_class__, type(b), Box[int]().item, isinstance(b, Box), issubclass(Sub, Box))
print(Box[int].__name__, Box[int].__qualname__, Box[int].__module__, Box[int].__init__ is Box.__init__)
err(lambda: isinstance(b, Box[int]))
err(lambda: issubclass(Sub, Box[int]))
err(lambda: Box[int, str])
err(lambda: Pair[int])
err(lambda: Pair[int, str, bytes])
err(lambda: Sub[int])
err(lambda: Box[int][str])
err(lambda: Box[3])
err(lambda: Box[()])
err(lambda: Pair[int, str][int])
err(lambda: Box[ClassVar[int]])
err(lambda: Box[Final[int]])
err(lambda: Box[Generic])

print("-- Generic's errors")
err(lambda: Generic[int])
err(lambda: Generic[T, int])
err(lambda: Generic[T, T])
err(lambda: Generic[()])
err(lambda: Generic[T][int])
err(lambda: Protocol[int])
err(lambda: Protocol[()])
err(lambda: Protocol[T, T])
err(lambda: type(Generic()).__name__)
err(lambda: type(Generic[T]()).__name__)
err(lambda: isinstance(1, Generic[T]))
err(lambda: Generic[Ts])
err(lambda: Generic[P])
print(Generic[T], Generic[T, U], Generic[P], Generic[Unpack[Ts]], Generic[*Ts], Protocol[T], Generic[T].__parameters__, get_args(Generic[T, P]))
print(Generic.__mro__, Generic.__module__, Protocol.__mro__, type(Generic), type(Protocol).__name__)


def make(name, bases):
    def body(ns):
        return ns
    try:
        c = type(name, bases, {})
        print("made", c, c.__parameters__)
    except Exception as e:
        print(type(e).__name__ + ":", e)


def klass(src):
    try:
        g = {"Generic": Generic, "Box": Box, "Pair": Pair, "T": T, "U": U, "V": V, "D": D, "E": E, "Ts": Ts, "P": P, "Protocol": Protocol,
             "Unpack": Unpack, "Q": Q, "list": list, "dict": dict}
        exec(src, g)
        c = g["K"]
        print("made", c.__mro__, c.__parameters__)
    except Exception as e:
        print(type(e).__name__ + ":", e)


klass("class K(Generic): pass")
klass("class K(Generic[T], Generic[U]): pass")
klass("class K(Box[T], Generic[U]): pass")
klass("class K(Pair[T, U], Generic[T]): pass")
klass("class K(Generic[T], Box[T]): pass")
klass("class K(Box, Generic[T]): pass")
klass("class K(Box[int], Generic[T]): pass")
klass("class K(Pair[U, T]): pass")
klass("class K(dict[T, U], Box[T]): pass")
klass("class K(list[T]): pass")
klass("class K(Generic[D, T]): pass")
klass("class K(Generic[T, D, E]): pass")
klass("class K(Generic[*Ts, D]): pass")
klass("class K(Generic[*Ts, T]): pass")
klass("class K(Generic[T, *Ts, P]): pass")
klass("class K(Generic[Ts]): pass")
klass("class K(Box[T], Protocol): pass")
klass("class K(Protocol[T], Generic[T]): pass")
klass("class K(Generic[T], Protocol[T]): pass")
klass("class K[X](Generic[X]): pass")
klass("class K[X](Generic[T]): pass")
klass("class K[X](Box[X]): pass")

print("-- bounds, constraints, defaults")
print(B, C, D, E, B.__bound__, C.__constraints__, D.__default__, E.__default__, D.has_default(), T.has_default(), T.__default__)
print(Box[B][bool], Box[C][int], Box[C][bytes], Box[B][str])


class WithDef(Generic[T, D]):
    pass


class WithDefs(Generic[D, E]):
    pass


print(WithDef[int], WithDef[int, str], WithDefs[()] if False else "", WithDefs[bytes], WithDefs[bytes, int], WithDef.__parameters__)
err(lambda: WithDef[()])
err(lambda: WithDef[int, str, bytes])
err(lambda: WithDefs[int, str, bytes])
print(Pair[T, D].__parameters__, Pair[T, D][int, str])
err(lambda: TypeVar("X", int))
err(lambda: TypeVar("X", int, bound=str))
err(lambda: TypeVar("X", covariant=True, contravariant=True))
err(lambda: TypeVar("X", bound=3))
err(lambda: TypeVar("X", int, 3))
err(lambda: Box[T][Ts])

print("-- ParamSpec")


class Fn(Generic[P, T]):
    pass


class Fn1(Generic[P]):
    pass


class FnQ(Generic[T, Q]):
    pass


print(Fn[[int, str], bool], Fn[..., int], Fn[P, int], Fn[Concatenate[int, P], str], Fn[[], int], Fn.__parameters__)
print(Fn1[int, str], Fn1[[int, str]], Fn1[int], Fn1[...], Fn1[[]], Fn1[int, str].__args__, Fn1[int].__args__)
print(FnQ[int], FnQ[int, [str]], FnQ[int, ...], Fn[[int], T][str], Fn[P, T][[int], str], Fn[Concatenate[int, P], T][[str], bytes])
print(Callable[P, T][[int, str], bool], Callable[P, T][..., int], Callable[Concatenate[int, P], T][[str], bool], Callable[P, T][Q, int])
print(Callable[Concatenate[int, P], T][Concatenate[str, Q], bytes], Callable[[T], U][int, str], Callable[[T, U], V][int, str, bytes])
print(P.args, P.kwargs, P.args.__origin__, P.kwargs.__origin__, get_origin(P.args), P.args == P.args, P.args == P.kwargs, Q.__default__)
err(lambda: Fn[int, str])
err(lambda: Fn[int, str, bool])
err(lambda: Fn[[int]])
err(lambda: Callable[P, T][int, str])
err(lambda: Callable[P, T][3, int])
err(lambda: Fn1[3])

print("-- TypeVarTuple")


class Arr(Generic[*Ts]):
    pass


class Arr2(Generic[T, *Ts]):
    pass


class Arr3(Generic[T, *Ts, U]):
    pass


class ArrD(Generic[*Ts2]):
    pass


print(Arr[()], Arr[int], Arr[int, str], Arr[*tuple[int, ...]], Arr2[int], Arr2[int, str, bytes], Arr3[int, str], Arr3[int, str, bytes, float])
print(Arr.__parameters__, Arr2.__parameters__, Arr3[int, *Ts, str], ArrD[()], ArrD[int])
err(lambda: Arr3[int, *tuple[str, ...]])
err(lambda: Arr3[*tuple[str, ...], int])
print(Arr[int, str].__args__, Arr2[int, *tuple[str, ...]].__args__, tuple[*Ts][int, str], tuple[T, *Ts][int], tuple[*Ts, T][int, str])
print(Tuple[T, *Ts][int, str, bytes], Tuple[Unpack[Ts]][int], Callable[[*Ts], T][int, str, bytes], Callable[[T, *Ts], U][int, str, bytes])
print(Ts, Unpack[Ts], [*Ts], Ts.__name__, Ts.__default__, Ts2.__default__, Ts2.has_default(), Arr[*Ts].__parameters__)
err(lambda: Arr3[int])
err(lambda: Generic[*Ts, *Ts2])
err(lambda: Arr[*Ts, *Ts2] if False else Arr3[*tuple[int, ...], *tuple[str, ...]])
err(lambda: Box[*Ts])
err(lambda: Box[Unpack[Ts]])
err(lambda: tuple[*Ts][*tuple[int, ...], *tuple[int, ...]])

print("-- substitution in builtins and abc")
print(list[T][int], dict[T, U][str, int], dict[str, T][int], list[tuple[T, U]][int, str], type[T][int], collections.abc.Iterable[T][str])
print(collections.abc.Callable[[T], U][int, str], collections.abc.Callable[P, T][[int], str], collections.abc.Callable[P, T][..., str])
print(List[T][int], Dict[T, List[U]][str, int], Tuple[T, U][int, str], Tuple[T, ...][int], Type[T][int], Iterable[Tuple[T, U]][int, str])
print(Optional[T][int], Union[T, U][int, str], Union[T, int][str], Union[T, U][int, int], (T | None)[str], (T | U)[int, int])
print(Annotated[T, "x"][int], Annotated[list[T], 1][int], ClassVar[T] if False else "", Final[T][int] if False else "")
print(Literal[1] | T, List[Optional[T]][int], Mapping[T, U][int, T][str], Iterable[T][Iterable[U]][int])
err(lambda: list[T][int, str])
err(lambda: List[T][()])

print("-- PEP 695")


class Stack[X]:
    def push(self, x: X) -> None:
        pass


class Two[K, W: int, *Rest]:
    pass


class Bounded[X: (int, str), Y: int = bool]:
    pass


class Spec[**PP]:
    pass


def ident[X](x: X) -> X:
    return x


def multi[A, *As, **Ps](a: A) -> A:
    return a


print(Stack.__type_params__, Stack.__parameters__, Stack[int], Stack.__mro__, Stack.__orig_bases__, Stack[int]().push(1))
print(Two.__type_params__, Two[int, bool], Two[int, bool, str, bytes], Two.__parameters__)
print(Bounded.__type_params__, Bounded[int], Bounded[str, int], [p.__constraints__ for p in Bounded.__type_params__][0])
print(Bounded.__type_params__[1].__bound__, Bounded.__type_params__[1].__default__, Spec[[int]], Spec[int, str], Spec.__type_params__)
print(ident.__type_params__, ident(5), multi.__type_params__, [type(p).__name__ for p in multi.__type_params__])
print([p.__infer_variance__ for p in Two.__type_params__[:2]], ident.__type_params__[0].__name__, Stack.__type_params__[0] is Stack.__parameters__[0])
err(lambda: Stack[int, str])
err(lambda: Two[int])
err(lambda: Bounded[()])
