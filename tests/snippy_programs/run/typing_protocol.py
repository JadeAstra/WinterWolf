# typing's Protocol and runtime_checkable: what isinstance and issubclass say of protocols with
# methods and with data members, their errors, is_protocol and get_protocol_members, protocols that
# inherit, generic protocols, instantiating them, and the Supports* protocols.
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


class Closable(Protocol):
    def close(self) -> None: ...


@runtime_checkable
class RClosable(Protocol):
    def close(self) -> None: ...


@runtime_checkable
class HasX(Protocol):
    x: int


@runtime_checkable
class HasXAndM(Protocol):
    x: int

    def m(self) -> int: ...


@runtime_checkable
class Both(RClosable, Protocol):
    def open(self) -> None: ...


@runtime_checkable
class GenProto(Protocol[T]):
    def get(self) -> T: ...


class NotAProtocol(RClosable):
    def close(self):
        return "closed"


class File:
    def close(self):
        pass

    def open(self):
        pass


class XHolder:
    x = 1


class XInst:
    def __init__(self):
        self.x = 3


class NoneClose:
    close = None


class Getter:
    def get(self):
        return 1


print("-- isinstance")
print(isinstance(File(), RClosable), isinstance(1, RClosable), isinstance(File(), Both), isinstance(NotAProtocol(), Both))
print(isinstance(XHolder(), HasX), isinstance(XInst(), HasX), isinstance(File(), HasX), isinstance(NoneClose(), RClosable))
print(isinstance(XInst(), HasXAndM), isinstance(Getter(), GenProto), isinstance(3, GenProto), isinstance(NotAProtocol(), RClosable))
print(isinstance(open, RClosable) if False else "", isinstance(File, RClosable), isinstance(type, HasX))
err(lambda: isinstance(File(), Closable))
err(lambda: isinstance(File(), GenProto[int]))
err(lambda: isinstance(File(), Protocol))

print("-- issubclass")
print(issubclass(File, RClosable), issubclass(int, RClosable), issubclass(File, Both), issubclass(NotAProtocol, RClosable))
print(issubclass(Getter, GenProto), issubclass(NoneClose, RClosable), issubclass(Both, RClosable), issubclass(RClosable, Both))
err(lambda: issubclass(File, Closable))
err(lambda: issubclass(XHolder, HasX))
err(lambda: issubclass(XHolder, HasXAndM))
err(lambda: issubclass(File(), RClosable))
err(lambda: issubclass(1, Closable))
err(lambda: issubclass(File, GenProto[int]))
print(issubclass(Closable, Protocol), issubclass(RClosable, Protocol), issubclass(int, Protocol), issubclass(File, Protocol))

print("-- the classes")
for c in (Closable, RClosable, HasX, HasXAndM, Both, GenProto, NotAProtocol):
    print(c.__name__, c._is_protocol, c._is_runtime_protocol, sorted(c.__protocol_attrs__), typing.is_protocol(c), c.__mro__)
for c in (RClosable, HasX, HasXAndM, Both, GenProto):
    print(c.__name__, sorted(c.__non_callable_proto_members__), sorted(typing.get_protocol_members(c)))
print(typing.is_protocol(Protocol), typing.is_protocol(int), typing.is_protocol(Generic), typing.is_protocol(typing.SupportsInt))
print(GenProto.__parameters__, GenProto[int], GenProto.__orig_bases__, type(Closable), type(Closable).__name__)
err(lambda: typing.get_protocol_members(int))
err(lambda: typing.get_protocol_members(Protocol))
err(lambda: runtime_checkable(int))
err(lambda: runtime_checkable(NotAProtocol))
err(lambda: runtime_checkable(3))

print("-- instantiating")
err(lambda: Closable())
err(lambda: RClosable())
err(lambda: type(Protocol()).__name__)
print(NotAProtocol().close())


class Impl(RClosable):
    def __init__(self, v):
        self.v = v

    def close(self):
        return self.v


class ImplNoInit(Both):
    def close(self):
        return 1

    def open(self):
        return 2


print(Impl(5).close(), ImplNoInit().close(), ImplNoInit().open(), isinstance(Impl(1), RClosable), Impl.__mro__)


class WithInit(Protocol):
    def __init__(self, a):
        self.a = a

    def m(self): ...


class Concrete(WithInit):
    def m(self):
        return self.a


print(Concrete(4).m(), Concrete(4).a)

print("-- what a protocol may inherit")


def klass(src):
    try:
        g = {"Protocol": Protocol, "RClosable": RClosable, "File": File, "Generic": Generic, "T": T, "collections": collections,
             "Iterable": Iterable, "Sized": typing.Sized, "int": int, "object": object, "GenProto": GenProto}
        exec(src, g)
        c = g["K"]
        print("made", c.__mro__, c._is_protocol, sorted(c.__protocol_attrs__) if c._is_protocol else "")
    except Exception as e:
        print(type(e).__name__ + ":", e)


klass("class K(File, Protocol): pass")
klass("class K(int, Protocol): pass")
klass("class K(RClosable, File, Protocol): pass")
klass("class K(collections.abc.Iterable, Protocol): pass")
klass("class K(collections.abc.Sized, Protocol):\n  def other(self): ...")
klass("class K(collections.abc.Sequence, Protocol): pass")
klass("class K(Iterable[T], Protocol): pass")
klass("class K(object, Protocol): pass")
klass("class K(Protocol, Generic[T]): pass")
klass("class K(GenProto[int], Protocol): pass")
klass("class K(Protocol):\n  a: int\n  b: str = 'x'\n  def f(self): ...\n  @property\n  def p(self): ...\n  @classmethod\n  def c(cls): ...\n  @staticmethod\n  def s(): ...")
klass("class K(Protocol):\n  __slots__ = ()\n  def __len__(self): ...\n  def __iter__(self): ...")

print("-- Supports*")
for p in (typing.SupportsInt, typing.SupportsFloat, typing.SupportsComplex, typing.SupportsBytes, typing.SupportsIndex,
          typing.SupportsAbs, typing.SupportsRound):
    print(p.__name__, sorted(p.__protocol_attrs__), p._is_runtime_protocol, p.__parameters__,
          [isinstance(v, p) for v in (1, 2.5, "s", b"b", [1], True)])
print(isinstance(1j, typing.SupportsComplex), isinstance(1j, typing.SupportsAbs), isinstance(1j, typing.SupportsBytes))
print(typing.SupportsAbs[int], typing.SupportsRound[float], issubclass(int, typing.SupportsIndex), issubclass(float, typing.SupportsIndex))
err(lambda: typing.SupportsInt[int])


class MyInt:
    def __int__(self):
        return 7


print(isinstance(MyInt(), typing.SupportsInt), issubclass(MyInt, typing.SupportsInt), int(MyInt()))

print("-- abc protocols in typing")
print(isinstance([], typing.Iterable), isinstance(3, typing.Iterable), isinstance(iter([]), typing.Iterator), isinstance([], typing.Sized))
print(issubclass(list, typing.Collection), issubclass(dict, typing.Mapping), issubclass(int, typing.Hashable), issubclass(list, typing.Hashable))
print(isinstance(len, typing.Callable), isinstance((x for x in []), typing.Generator), isinstance({}.keys(), typing.KeysView))
