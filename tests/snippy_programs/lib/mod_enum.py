# enum as CPython 3.14 gives it: Enum, IntEnum, StrEnum, Flag, IntFlag and ReprEnum, auto and
# its numbering, aliases, member and nonmember, _ignore_, _missing_, _order_, members with
# __new__ and __init__ of their own, the functional API, unique, verify, global_enum, the flag
# boundaries, and the errors with CPython's words.
import enum
from enum import Enum, IntEnum, StrEnum, Flag, IntFlag, ReprEnum, auto, unique, verify, member, nonmember
from enum import FlagBoundary, STRICT, CONFORM, EJECT, KEEP, UNIQUE, CONTINUOUS, NAMED_FLAGS, EnumCheck, EnumType, EnumMeta


def err(f):
    try:
        r = f()
        print("no error:", repr(r))
    except Exception as e:
        print(type(e).__name__ + ":", e)


class Color(Enum):
    RED = 1
    GREEN = 2
    BLUE = 3
    CRIMSON = 1

print(Color.RED, repr(Color.RED), Color.RED.name, Color.RED.value, type(Color.RED).__name__)
print(list(Color), len(Color), Color(2), Color["BLUE"], Color.CRIMSON, Color.CRIMSON is Color.RED)
print(Color.RED in Color, 1 in Color, 4 in Color, "RED" in Color, Color.RED == 1, Color.RED == Color.RED, Color.RED != Color.BLUE)
print(repr(Color), str(Color), Color.__name__, Color.__qualname__, Color.__module__, isinstance(Color.RED, Color), isinstance(Color, EnumType))
print(list(Color.__members__), list(Color.__members__.items())[3], Color.__members__["CRIMSON"])
print(repr(Color.__members__))
print(list(reversed(Color)), [m.value for m in Color], Color._member_names_, sorted(Color._value2member_map_))
print(hash(Color.RED) == hash("RED"), {Color.RED: "r", Color.GREEN: "g"}[Color.CRIMSON], bool(Color.RED), bool(Color))
print(f"{Color.RED}|{Color.GREEN!r}|{Color.BLUE:>12}|{Color.BLUE:<12}|", format(Color.RED, ""), "%s %r" % (Color.RED, Color.RED))
print(Color.RED.__class__ is Color, type(Color) is EnumType, EnumMeta is EnumType, Color.RED._name_, Color.RED._value_, Color.RED._sort_order_)
err(lambda: Color(7))
err(lambda: Color["PURPLE"])
err(lambda: setattr(Color, "RED", 5))
err(lambda: delattr(Color, "RED"))
err(lambda: Color.RED < Color.GREEN)
err(lambda: Color())
Color.extra = 5
print(Color.extra, "extra" in Color.__members__)
del Color.extra
print(hasattr(Color, "extra"))


def describe(c):
    match c:
        case Color.RED:
            return "red"
        case Color.GREEN | Color.BLUE:
            return "cool"
    return "?"

print(describe(Color.RED), describe(Color.BLUE), describe(Color.CRIMSON), describe(3))
import copy
print(copy.copy(Color.RED) is Color.RED, copy.deepcopy([Color.GREEN])[0] is Color.GREEN)


class Shape(Enum):
    SQUARE = 2
    DIAMOND = 1
    CIRCLE = 3
    ALIAS_FOR_SQUARE = 2

    def describe(self):
        return self.name, self.value

    def __str__(self):
        return "my custom str! {0}".format(self.value)

    @classmethod
    def favorite(cls):
        return cls.CIRCLE

    @property
    def doubled(self):
        return self.value * 2

    size = nonmember(10)
    _ignore_ = ["temp"]
    temp = 99

print(Shape.SQUARE.describe(), str(Shape.DIAMOND), Shape.favorite(), Shape.CIRCLE.doubled, Shape.size, list(Shape))
print(hasattr(Shape, "temp"), Shape.ALIAS_FOR_SQUARE, Shape(2).name, [n for n, m in Shape.__members__.items() if n != m.name])
err(lambda: unique(Shape))


class Auto(Enum):
    A = auto()
    B = auto()
    C = 10
    D = auto()
    E = auto()

print(list(Auto), [m.value for m in Auto], repr(auto()), repr(auto(5)))


class Strs(StrEnum):
    ALPHA = auto()
    Beta = auto()
    GAMMA = "g"

print(list(Strs), Strs.ALPHA, repr(Strs.Beta), Strs.GAMMA.upper(), Strs.ALPHA == "alpha", isinstance(Strs.ALPHA, str), f"{Strs.Beta}!", len(Strs.ALPHA))
print(Strs("g"), Strs.ALPHA + "x", "-".join(Strs), str(Strs.GAMMA), format(Strs.GAMMA, ">3"))


class Gen(Enum):
    def _generate_next_value_(name, start, count, last_values):
        return name[::-1] + str(count)
    NORTH = auto()
    SOUTH = auto()

print(list(Gen), Gen.SOUTH.value)


class Num(IntEnum):
    ONE = 1
    TWO = 2
    THREE = 3

print(Num.ONE, repr(Num.TWO), str(Num.THREE), Num.ONE + 1, Num.TWO * Num.THREE, Num.THREE > Num.ONE, Num.ONE == 1, Num(2), sorted([Num.THREE, Num.ONE]))
print(f"{Num.TWO}|{Num.TWO:04d}|{Num.TWO!r}", "%d %s %r" % (Num.ONE, Num.ONE, Num.ONE), int(Num.THREE), [1, 2, 3, 4][Num.TWO], hash(Num.ONE) == hash(1), isinstance(Num.ONE, int))
print(Num.ONE.real, Num.TWO.bit_length(), -Num.ONE, Num.THREE // 2, list(range(Num.THREE)), {1: "a"}[Num.ONE], Num.ONE in Num, 2 in Num)
err(lambda: Num(5))
err(lambda: Num("1"))


class Perm(Flag):
    R = 4
    W = 2
    X = 1
    RWX = 7

print(Perm.R, repr(Perm.R | Perm.W), Perm.R | Perm.W, Perm.RWX, repr(Perm.RWX), list(Perm), list(Perm.RWX), len(Perm.R | Perm.X))
print(Perm.R in Perm.RWX, Perm.W in (Perm.R | Perm.X), bool(Perm(0)), repr(Perm(0)), str(Perm(0)), Perm(6), Perm(3).name, Perm.RWX.name, Perm(0).name)
print(repr(~Perm.R), repr(Perm.RWX & ~Perm.W), repr(Perm.R ^ Perm.RWX), repr(Perm.R & Perm.W), Perm(5) is Perm(5), Perm.R | Perm.R is Perm.R)
print(Perm._flag_mask_, Perm._singles_mask_, Perm._all_bits_, Perm._boundary_, Perm._member_names_, list(Perm.__members__))
err(lambda: Perm(8))
err(lambda: Perm.R | 1)
err(lambda: 1 in Perm.R)
err(lambda: Perm("r"))


class Color2(Flag):
    RED = auto()
    GREEN = auto()
    BLUE = auto()
    WHITE = RED | GREEN | BLUE

print(list(Color2), [m.value for m in Color2], Color2.WHITE, repr(Color2.RED | Color2.GREEN), repr(~Color2.RED), Color2.BLUE in Color2.WHITE)


class Bits(IntFlag):
    A = 1
    B = 2
    C = 4

print(Bits.A | Bits.B, repr(Bits.A | Bits.B), repr(Bits.A | 8), Bits.A | 8, repr(~Bits.A), Bits.B + 1, Bits.C == 4, repr(Bits(0)), str(Bits(0)), repr(Bits(9)))
print(repr(Bits.A & 3), repr(3 | Bits.B), isinstance(Bits.A | Bits.B, Bits), isinstance(Bits.A | Bits.B, int), list(Bits(7)), len(Bits(7)), f"{Bits.C}|{Bits.C:x}", repr(Bits(-1)))


class Conf(Flag, boundary=CONFORM):
    A = 1
    B = 2
    D = 8

class Ej(Flag, boundary=EJECT):
    A = 1
    B = 2

class Kp(Flag, boundary=KEEP):
    A = 1
    B = 2

print(repr(Conf(7)), repr(Conf(16)), repr(Ej(5)), type(Ej(5)).__name__, repr(Ej(3)), repr(Kp(5)), Kp(5), repr(~Kp.A), Kp._boundary_)
print(list(FlagBoundary), FlagBoundary.STRICT, repr(STRICT), STRICT is FlagBoundary.STRICT, KEEP == "keep")


class Planet(Enum):
    MERCURY = (3.303e+23, 2.4397e6)
    EARTH = (5.976e+24, 6.37814e6)

    def __init__(self, mass, radius):
        self.mass = mass
        self.radius = radius

    @property
    def surface_gravity(self):
        G = 6.67300E-11
        return G * self.mass / (self.radius * self.radius)

print(Planet.EARTH.value, Planet.EARTH.mass, round(Planet.EARTH.surface_gravity, 3), repr(Planet.MERCURY), Planet((5.976e+24, 6.37814e6)))


class Coordinate(bytes, Enum):
    def __new__(cls, value, label, unit):
        obj = bytes.__new__(cls, [value])
        obj._value_ = value
        obj.label = label
        obj.unit = unit
        return obj
    PX = (0, "P.X", "km")
    VY = (3, "V.Y", "km/s")

print(Coordinate.PX, Coordinate(3).label, Coordinate.VY.unit, Coordinate["PX"].value, bytes(Coordinate.VY))


class Ordered(Enum):
    _order_ = "A B C"
    A = 1
    B = 2
    C = 3

print(list(Ordered))
err(lambda: Enum("Bad", [("A", 1), ("B", 2)], module=__name__) and None)


def make_bad_order():
    class Bad(Enum):
        _order_ = "B A"
        A = 1
        B = 2

err(make_bad_order)


def make_dup():
    class Dup(Enum):
        A = 1
        A = 2

err(make_dup)


def make_sunder():
    class Sun(Enum):
        _foo_ = 1

err(make_sunder)


def make_extend():
    class More(Color):
        PINK = 17

err(make_extend)


def make_mro():
    class M(Enum):
        mro = 1

err(make_mro)


class Missing(Enum):
    A = "a"
    B = "b"

    @classmethod
    def _missing_(cls, value):
        if isinstance(value, str):
            for m in cls:
                if m.value == value.lower():
                    return m
        return None

print(Missing("A"), Missing("b"))
err(lambda: Missing("c"))


class BadMissing(Enum):
    A = 1

    @classmethod
    def _missing_(cls, value):
        return 5

err(lambda: BadMissing(2))


class Base(Enum):
    def hello(self):
        return "hello " + self.name.lower()

class Derived(Base):
    X = 1
    Y = 2

print(Derived.X.hello(), list(Derived), isinstance(Derived.Y, Base), Derived.__mro__[1].__name__)

Animal = Enum("Animal", "ANT BEE CAT")
print(list(Animal), Animal.BEE.value, repr(Animal), Animal.__module__)
Fruit = Enum("Fruit", [("APPLE", 5), ("PEAR", 7)])
print(list(Fruit), Fruit(7))
Veg = Enum("Veg", {"KALE": "k", "LEEK": "l"})
print(list(Veg), Veg.LEEK.value)
Seq = IntEnum("Seq", "A, B, C", start=10)
print(list(Seq), Seq.C + 0)
Fl = Flag("Fl", "P Q R")
print(list(Fl), repr(Fl.P | Fl.R))
St = Enum("St", ["X", "Y"], type=str)
print(repr(St.X), St.Y == "2")
err(lambda: Enum("E2"))
Empty = Enum("Empty", ())
print(list(Empty), len(Empty))


@unique
class Uni(Enum):
    A = 1
    B = 2

print(list(Uni))


def make_verify(checks, values, base=Enum):
    def go():
        ns = {}
        for i, v in enumerate(values):
            ns["M" + str(i)] = v
        return verify(*checks)(base("V", ns))
    return go

err(make_verify([UNIQUE], [1, 2, 1]))
err(make_verify([CONTINUOUS], [1, 2, 5]))
err(make_verify([CONTINUOUS], [1, 2, 3]))
err(make_verify([CONTINUOUS], [1, 2, 16], Flag))
err(make_verify([NAMED_FLAGS], [1, 2, 11], Flag))
print(list(EnumCheck), repr(UNIQUE), enum.show_flag_values(13), enum.show_flag_values(Perm.RWX))


class Weekday(IntEnum):
    MON = 0
    TUE = 1

enum.global_enum(Weekday)
print(repr(Weekday.MON), str(Weekday.TUE), f"{Weekday.TUE}")


class Opt(Flag):
    A = 1
    B = 2

enum.global_enum(Opt)
print(repr(Opt.A), repr(Opt.A | Opt.B), str(Opt.B), repr(Opt(0)))


class WithMember(Enum):
    A = 1
    fn = member(lambda: 7)

print([m.name for m in WithMember], WithMember.fn.value())


def make_repr_enum():
    class R(ReprEnum):
        A = 1

err(make_repr_enum)


class Mixed(float, Enum):
    HALF = 0.5
    QUARTER = 0.25

print(Mixed.HALF, repr(Mixed.QUARTER), Mixed.HALF + 1, f"{Mixed.HALF}", Mixed(0.25))


class Values(Enum):
    LIST = [1, 2]
    DICT = {"a": 1}

print(Values([1, 2]), Values({"a": 1}).name, [1, 2] in Values, Values.LIST.value)


class Init(Enum):
    X = 1
    Y = 2

    def __init__(self, v):
        self.square = v * v

print(Init.Y.square, Init(1).square)


class Sub(IntEnum):
    @classmethod
    def first(cls):
        return next(iter(cls))

class SubSub(Sub):
    P = 5
    Q = 6

print(SubSub.first(), dir(SubSub.P)[:3], issubclass(SubSub, Sub), issubclass(SubSub, int))
print(Perm.R.value, Perm["W"], Color.RED.__objclass__ is Color, enum.EnumDict is not None, sorted(m.name for m in Color))
print(Color._missing_(5), Num._value_repr_ is not None, Perm._numeric_repr_(5), Animal.ANT < Animal.BEE if False else "skip")

print(dir(Color))
print(dir(Color.RED), dir(Shape.SQUARE))
print(dir(Perm.R)[:6], dir(Strs)[:5])


class Field(Enum):
    name = 1
    value = 2
    other = 3

print(Field.name, Field.value, Field.name.name, Field.value.value, Field.other.name, list(Field))


class Prop(Enum):
    A = 1

    @enum.property
    def twice(self):
        return self._value_ * 2

print(Prop.A.twice)
err(lambda: Prop.twice)


class Alias(Enum):
    ONE = 1
    TWO = 2

Alias.ONE._add_alias_("UNO")
Alias.TWO._add_value_alias_(22)
print(Alias.UNO, Alias(22), Alias["UNO"] is Alias.ONE, list(Alias.__members__))
err(lambda: Alias.TWO._add_value_alias_(1))

ed = enum.EnumDict("Thing")
ed["A"] = 1
ed["_ignore_"] = "x"
ed["b"] = 2
print(ed.member_names, dict(ed), isinstance(ed, dict))
err(lambda: ed.__setitem__("A", 3))
Big = Flag("Big", [("LOW", 1), ("HIGH", 1 << 70)])
print(repr(Big.LOW | Big.HIGH), Big(1 << 70).name, len(Big.LOW | Big.HIGH))
print(enum.bin(10), enum.bin(-10), enum.bin(5, 8), enum.bin(~0))
