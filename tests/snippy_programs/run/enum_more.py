# More of enum as CPython 3.14 gives it: flags whose multi-bit members have bits of no member of
# their own, a member __new__ that calls Enum.__new__, NAMED_FLAGS with negative aliases,
# enum.property's getter, setter and deleter, a program's own _iter_member_, ordering methods,
# the dir() of members with attributes of their own, and aliases in dir() and __members__.
import enum
from enum import Enum, IntEnum, Flag, IntFlag, auto, verify, NAMED_FLAGS, KEEP, STRICT


def err(f):
    try:
        r = f()
        print("  ok:", repr(r))
    except Exception as e:
        print("  " + type(e).__name__ + ":", e)


def show(*xs):
    print(*xs)


class Partial(Flag):
    A = 1
    B = 2
    ABD = 11

show(list(Partial.ABD), Partial._flag_mask_, Partial._singles_mask_, Partial._all_bits_, repr(Partial.ABD), str(Partial.ABD))
err(lambda: Partial(9))
err(lambda: Partial(4))
err(lambda: Partial(8))
err(lambda: list(Partial(11)))
err(lambda: repr(Partial(10)))
err(lambda: repr(~Partial.A))
err(lambda: verify(NAMED_FLAGS)(Partial))
err(lambda: verify(NAMED_FLAGS)(Flag("V", [("A", 1), ("N", -1)])))


def enum_new():
    class S(Enum):
        def __new__(cls, v):
            return Enum.__new__(cls, v)
        A = 1
    return S.A

err(enum_new)


class Doubled(Enum):
    A = 1
    B = 2

    def _get(self):
        return self._value_ * 2

    def _set(self, v):
        print("set", self.name, v)

    def _del(self):
        print("del", self.name)

    twice = enum.property(_get, _set, _del, "twice the value")

show(Doubled.A.twice, Doubled.__dict__["twice"].__doc__)
Doubled.B.twice = 7
del Doubled.A.twice
p = enum.property(lambda self: 1)
q = p.getter(lambda self: 2).setter(lambda self, v: None)
show(type(q).__name__, q.fget(None), q.fset is not None, q.fdel, p.__doc__)


class Ordered(Flag):
    A = 1
    B = 2
    C = 4

    @classmethod
    def _iter_member_(cls, value):
        return reversed(list(cls._iter_member_by_value_(value)))

show(list(Ordered(7)), repr(Ordered(7)), repr(Ordered(5)))


class Size(Enum):
    S = 1
    M = 2
    L = 3

    def __lt__(self, other):
        if self.__class__ is other.__class__:
            return self.value < other.value
        return NotImplemented

show(sorted([Size.L, Size.S, Size.M]), Size.S < Size.L, max(Size), min(Size))
err(lambda: Size.S > 2)


class Planet(Enum):
    EARTH = (1, 2)

    def __init__(self, mass, radius):
        self.mass = mass
        self.radius = radius
        self._hidden = 0

show(dir(Planet.EARTH), Planet.EARTH.mass)


class Al(Enum):
    A = 1
    B = 2
    C = 1

show(dir(Al), list(Al.__members__.items()), len(Al.__members__), "C" in Al.__members__)


class FlAl(Flag):
    X = 1
    Y = 2
    XY = 3
    NONE = 0

show(dir(FlAl), list(FlAl.__members__), [m.name for m in FlAl.__members__.values()])


class Z(IntEnum):
    ZERO = 0
    ONE = 1

show(bool(Z.ZERO), bool(Z.ONE), Z.ZERO or "falsy", [Z.ONE] * 2, Z.ONE in [1], 1 in [Z.ONE], Z(0) is Z.ZERO)


class Kp(IntFlag, boundary=KEEP):
    A = 1
    B = 2

show(Kp(3) | 8, repr(Kp(3) | 8), repr(Kp.A & 9), repr(~Kp(9)), Kp(1 << 10).name, len(Kp(1 << 10)), list(Kp(1 << 10)))
err(lambda: Kp.A | 1.5)
err(lambda: Kp.A | "x")


class S(Flag, boundary=STRICT):
    A = 1
    B = 4

err(lambda: S(2))
err(lambda: S(5) ^ S(1))
show(repr(S(5) ^ S.A), repr(S.A | S.B), repr(~S(5)))


class Hash(Enum):
    A = 1

show(hash(Hash.A) == hash("A"), {Hash.A, Hash.A} == {Hash.A}, Hash.A in {Hash.A: 1})


class Zeroless(Flag):
    A = 1
    B = 2

z = Zeroless(0)
show(repr(z), str(z), z.name, z.value, bool(z), list(z), len(z), z is Zeroless(0), format(z), hash(z) == hash(None))
show(repr(Zeroless.A & Zeroless.B), Zeroless.A & Zeroless.B is z)


class Strings(Enum):
    def _generate_next_value_(name, start, count, last_values):
        return name.title()
    APPLE_PIE = auto()
    PEAR = auto()

show([m.value for m in Strings])


class WithNone(Enum):
    NOTHING = None
    SOMETHING = 1

show(WithNone(None), WithNone.NOTHING.value, None in WithNone, repr(WithNone.NOTHING))


class Floats(Enum):
    ONE = 1.0
    ALSO_ONE = 1
    TRUE = True

show(list(Floats), Floats(1), Floats(True), Floats.TRUE is Floats.ONE, list(Floats.__members__))


class Nested(Enum):
    A = 1

    class Config:
        x = 1

    B = 2

show(list(Nested), Nested.Config.x)
