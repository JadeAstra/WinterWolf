# abc as CPython 3.14 gives it: abstract methods worked out at class creation (own, inherited,
# overridden, by property, classmethod and staticmethod), the errors for making an abstract class
# (one name and several, sorted), register as a call and a decorator with its errors, virtual
# subclasses through isinstance and issubclass, __subclasshook__'s three answers and a wrong one,
# what the caches remember and when a registration clears them (seen through the calls a hook
# gets), a metaclass of ABCMeta's with checks of its own, get_cache_token,
# update_abstractmethods and _dump_registry.
import abc
from abc import ABC, ABCMeta, abstractmethod


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


class Base(ABC):
    @abstractmethod
    def zeta(self):
        pass

    @abstractmethod
    def alpha(self):
        pass

    @abstractmethod
    def mid(self):
        pass


err(lambda: Base())


class One(Base):
    def zeta(self):
        pass

    def alpha(self):
        pass


err(lambda: One())


class Two(Base):
    def mid(self):
        pass


err(lambda: Two())
print(sorted(Two.__abstractmethods__), type(Two.__abstractmethods__).__name__)


class Done(One):
    def mid(self):
        return "mid"


print(Done().mid(), Done.__abstractmethods__, type(Done.__abstractmethods__).__name__, bool(Done.__abstractmethods__))


class Again(Done):
    @abstractmethod
    def mid(self):
        pass


err(lambda: Again())


class NoneOut(Base):
    zeta = alpha = mid = None


print(NoneOut.__abstractmethods__, type(NoneOut()).__name__)


class Plain(ABC):
    pass


print(Plain.__abstractmethods__, type(Plain()).__name__, ABC.__abstractmethods__, type(ABC()).__name__)
err(lambda: ABCMeta("X"))
err(lambda: ABCMeta("X", (), {}, 3))
X = ABCMeta("X", (), {"f": abstractmethod(lambda self: 0)})
err(lambda: X())
print(type(X).__name__, X.__module__, X.__qualname__, sorted(X.__abstractmethods__))


class WithKw(ABC):
    def __init_subclass__(cls, flag=None, **kw):
        super().__init_subclass__(**kw)
        cls.flag = flag


class Kid(WithKw, flag=7):
    pass


print(Kid.flag, hasattr(WithKw, "flag"))


# Abstract descriptors.
class Desc(ABC):
    @property
    @abstractmethod
    def p(self):
        pass

    @classmethod
    @abstractmethod
    def cm(cls):
        pass

    @staticmethod
    @abstractmethod
    def sm():
        pass

    @property
    def concrete(self):
        return 1

    @concrete.setter
    @abstractmethod
    def concrete(self, v):
        pass


print(sorted(Desc.__abstractmethods__))
print(Desc.__dict__["p"].__isabstractmethod__, Desc.__dict__["cm"].__isabstractmethod__, Desc.__dict__["sm"].__isabstractmethod__,
      Desc.__dict__["concrete"].__isabstractmethod__)
err(lambda: Desc())


class Abstracts(ABC):
    @abc.abstractproperty
    def ap(self):
        pass

    @abc.abstractclassmethod
    def acm(cls):
        return "acm"

    @abc.abstractstaticmethod
    def asm():
        return "asm"


print(sorted(Abstracts.__abstractmethods__), Abstracts.acm(), Abstracts.asm())
print(abc.abstractproperty.__name__, abc.abstractclassmethod.__name__, isinstance(Abstracts.__dict__["acm"], classmethod))


def fn():
    pass


print(abstractmethod(fn) is fn, fn.__isabstractmethod__)
err(lambda: abstractmethod(3))
err(lambda: abstractmethod())


# __subclasshook__ and the caches, seen through the hook's calls.
calls = []


class Hooked(ABC):
    @classmethod
    def __subclasshook__(cls, C):
        calls.append((cls.__name__, C.__name__))
        if cls is not Hooked:
            return NotImplemented
        if "yes" in C.__dict__:
            return True
        if "no" in C.__dict__:
            return False
        return NotImplemented


class Yes:
    yes = 1


class No:
    no = 1


class Neither:
    pass


class SubHooked(Hooked):
    pass


for c in [Yes, No, Neither, Yes, No, Neither, SubHooked]:
    print(c.__name__, issubclass(c, Hooked), isinstance(c(), Hooked), calls)
    calls.clear()
print(issubclass(Yes, SubHooked), calls)
calls.clear()
Hooked.register(int)
print(issubclass(No, Hooked), issubclass(Neither, Hooked), issubclass(int, Hooked), issubclass(bool, Hooked), calls)
calls.clear()
print(isinstance(3, Hooked), isinstance(True, SubHooked), calls)
calls.clear()


class Bad(ABC):
    @classmethod
    def __subclasshook__(cls, C):
        return 1


err(lambda: issubclass(int, Bad))
err(lambda: isinstance(3, Bad))


class BadNone(ABC):
    @classmethod
    def __subclasshook__(cls, C):
        return None


err(lambda: issubclass(int, BadNone))
err(lambda: issubclass(3, Hooked))
err(lambda: issubclass("x", ABC))
err(lambda: isinstance(3, (Hooked, 4)))


# register.
class Reg(ABC):
    pass


class RegKid(Reg):
    pass


print(Reg.register(list) is list, issubclass(list, Reg), isinstance([], Reg), issubclass(list, RegKid), Reg in list.__mro__)


@Reg.register
class Virtual:
    pass


print(Virtual.__name__, issubclass(Virtual, Reg), isinstance(Virtual(), Reg), Virtual.__mro__)


class VirtualKid(Virtual):
    pass


print(issubclass(VirtualKid, Reg), isinstance(VirtualKid(), Reg), issubclass(Reg, Virtual))
err(lambda: Reg.register(3))
err(lambda: Reg.register(Reg))
err(lambda: RegKid.register(Reg))
err(lambda: Reg.register(RegKid))
err(lambda: Reg.register())
print(Reg.register(RegKid) is RegKid, Reg.register(list) is list)


class Reg2(ABC):
    pass


Reg2.register(Reg)
print(issubclass(RegKid, Reg2), issubclass(list, Reg2), isinstance([], Reg2), issubclass(Virtual, Reg2), issubclass(int, Reg2))
err(lambda: Reg.register(Reg2))
t0 = abc.get_cache_token()
Reg.register(dict)
t1 = abc.get_cache_token()
Reg.register(dict)
t2 = abc.get_cache_token()
Reg.register(RegKid)
t3 = abc.get_cache_token()
print(type(t0).__name__, t1 - t0, t2 - t1, t3 - t2, issubclass(dict, Reg))


# Registration after a negative answer: the negative cache is dropped.
class Late(ABC):
    @classmethod
    def __subclasshook__(cls, C):
        calls.append(C.__name__)
        return NotImplemented


class Thing:
    pass


print(issubclass(Thing, Late), issubclass(Thing, Late), calls)
calls.clear()
Late.register(Thing)
print(issubclass(Thing, Late), issubclass(Thing, Late), calls)
calls.clear()
Late._abc_caches_clear()
print(issubclass(Thing, Late), calls)
calls.clear()
Late._abc_registry_clear()
print(issubclass(Thing, Late), calls)
calls.clear()
Late._abc_caches_clear()
print(issubclass(Thing, Late), calls)
calls.clear()




# A metaclass of ABCMeta's.
class Meta(ABCMeta):
    def __instancecheck__(cls, inst):
        print("meta instancecheck", cls.__name__)
        return super().__instancecheck__(inst)

    def __subclasscheck__(cls, sub):
        print("meta subclasscheck", cls.__name__, sub.__name__)
        return super().__subclasscheck__(sub)


class M(metaclass=Meta):
    pass


M.register(float)
print(isinstance(1.5, M), issubclass(float, M), isinstance(3, M))


# update_abstractmethods.
class Upd(ABC):
    def a(self):
        pass


Upd.b = abstractmethod(lambda self: None)
print(Upd.__abstractmethods__, Upd().__class__.__name__)
print(abc.update_abstractmethods(Upd) is Upd, sorted(Upd.__abstractmethods__))
err(lambda: Upd())
Upd.b = lambda self: None
abc.update_abstractmethods(Upd)
print(Upd.__abstractmethods__, type(Upd()).__name__)


class NotAbc:
    x = abstractmethod(lambda self: 0)


print(abc.update_abstractmethods(NotAbc) is NotAbc, hasattr(NotAbc, "__abstractmethods__"), type(NotAbc()).__name__)


class UpdKid(Upd):
    pass


Upd.c = abstractmethod(lambda self: None)
abc.update_abstractmethods(Upd)
print(sorted(Upd.__abstractmethods__), UpdKid.__abstractmethods__)
abc.update_abstractmethods(UpdKid)
print(sorted(UpdKid.__abstractmethods__))
err(lambda: abc.update_abstractmethods(3))


# __abstractmethods__ set by hand.
class Hand:
    pass


Hand.__abstractmethods__ = frozenset({"q", "p"})
err(lambda: Hand())
Hand.__abstractmethods__ = ()
print(type(Hand()).__name__)
del Hand.__abstractmethods__
err(lambda: Hand.__abstractmethods__)
err(lambda: int.__abstractmethods__)

# _dump_registry, written to a file.
import io


class Dump(ABC):
    pass


Dump.register(int)
issubclass(int, Dump)
issubclass(str, Dump)
buf = io.StringIO()
Dump._dump_registry(buf)
lines = buf.getvalue().splitlines()
print(lines[0], lines[1].split(":")[0], [l.split(":")[0] for l in lines[2:]], len(lines))
print(lines[2].split(": ", 1)[1].startswith("{<weakref"), lines[5].split(": ")[1].isdigit())
print(type(Dump._abc_impl).__name__, ABCMeta.__module__, ABC.__module__, ABC.__doc__.split("\n")[0])
print(abc.ABCMeta.register.__name__, abc.ABCMeta.__instancecheck__.__name__, abc.ABCMeta.__subclasscheck__.__name__)
print(sorted(n for n in dir(abc) if not n.startswith("_")))
