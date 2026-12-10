# enum's plain enumerations as CPython 3.14 gives them: Enum, IntEnum, StrEnum, ReprEnum and
# mixins; auto and _generate_next_value_; aliases, unique and verify; member, nonmember and
# enum.property; _missing_, _ignore_, _order_; __init__ and __new__ with tuples as values and
# _value_ set in __new__; iteration, len, in, reversed and __members__; str, repr and format of
# each kind; comparisons and hashes; dir(); and the errors with CPython's words.
import enum
from enum import Enum, IntEnum, StrEnum, ReprEnum, auto, unique, verify, member, nonmember
from enum import UNIQUE, CONTINUOUS, EnumType, EnumMeta, EnumCheck
from dataclasses import dataclass


def err(f):
    try:
        r = f()
        print("  ok:", repr(r))
    except Exception as e:
        print("  " + type(e).__name__ + ":", e)


def show(*xs):
    print(*xs)


# ---- the basics ----

class Color(Enum):
    RED = 1
    GREEN = 2
    BLUE = 3

show(Color.RED, repr(Color.RED), str(Color.GREEN), format(Color.BLUE), f"{Color.BLUE:>14}|{Color.RED:<10}|{Color.GREEN:^11}|")
show(Color.RED.name, Color.RED.value, Color.RED._name_, Color.RED._value_, Color.RED._sort_order_, Color.BLUE._sort_order_)
show(list(Color), len(Color), list(reversed(Color)), Color(1), Color["GREEN"], Color(Color.BLUE))
show(Color.RED in Color, 1 in Color, 5 in Color, "RED" in Color, None in Color, [1] in Color)
show(Color.RED == Color.RED, Color.RED != Color.GREEN, Color.RED == 1, Color.RED is Color(1), Color.RED.__class__ is Color)
show(hash(Color.RED) == hash("RED"), hash(Color.RED) == hash(Color.RED), {Color.RED: 1}[Color.RED], len({Color.RED, Color.RED, Color.BLUE}))
show(repr(Color), str(Color), Color.__name__, Color.__qualname__, Color.__module__, type(Color) is EnumType, EnumMeta is EnumType)
show(list(Color.__members__), type(Color.__members__).__name__, Color.__members__["RED"], len(Color.__members__))
show(Color._member_names_, Color._member_map_, Color._value2member_map_, Color._member_type_, Color._value_repr_)
show(bool(Color), bool(Color.RED), isinstance(Color.RED, Enum), issubclass(Color, Enum), Color.RED.__objclass__ is Color)
show(sorted(Color, key=lambda m: -m.value), max(Color, key=lambda m: m.value), [m.name for m in Color])
err(lambda: Color.RED < Color.GREEN)
err(lambda: Color.RED + 1)
err(lambda: Color(4))
err(lambda: Color("RED"))
err(lambda: Color["PINK"])
err(lambda: Color[1])
err(lambda: Color())
err(lambda: Color(1, 2))
err(lambda: Color(value=2))
err(lambda: setattr(Color, "RED", 4))
err(lambda: delattr(Color, "GREEN"))
err(lambda: setattr(Color.RED, "name", "x"))
err(lambda: setattr(Color.RED, "value", 4))
err(lambda: setattr(Color.RED, "_value_", 4) or Color.RED.value)
Color.RED._value_ = 1
Color.note = "a note"
show(Color.note, "note" in Color.__members__, hasattr(Color, "note"))
del Color.note
show(hasattr(Color, "note"))
Color.RED.extra = 5
show(Color.RED.extra, Color(1).extra)
err(lambda: Color.__members__.__setitem__("X", 1))


# ---- aliases and unique ----

class Shade(Enum):
    DARK = 1
    LIGHT = 2
    BLACK = 1
    WHITE = 2
    GREY = 3

show(list(Shade), len(Shade), Shade.BLACK, Shade.BLACK is Shade.DARK, Shade(1).name, Shade["WHITE"], list(Shade.__members__))
show([(n, m.name) for n, m in Shade.__members__.items()], Shade._member_names_, Shade.BLACK in Shade)
err(lambda: unique(Shade))
err(lambda: verify(UNIQUE)(Shade))
err(lambda: unique(Color) is Color)

@unique
class Only(Enum):
    A = 1
    B = 2

show(list(Only))


# ---- auto and _generate_next_value_ ----

class Auto(Enum):
    A = auto()
    B = auto()
    C = 10
    D = auto()
    E = 5
    F = auto()

show([(m.name, m.value) for m in Auto], repr(auto()), repr(auto(7)), auto(3).value)


class Lower(StrEnum):
    ALPHA = auto()
    Beta = auto()
    GAMMA = "gee"

show(list(Lower), [m.value for m in Lower], repr(Lower.Beta), str(Lower.ALPHA), f"{Lower.GAMMA}|{Lower.GAMMA:>5}|{Lower.ALPHA!r}")


class Named(Enum):
    def _generate_next_value_(name, start, count, last_values):
        return (name.lower(), start, count, list(last_values))
    NORTH = auto()
    SOUTH = auto()
    EAST = 7
    WEST = auto()

show([m.value for m in Named])


def mixed():
    class Mixed(Enum):
        A = auto()
        B = "x"
        C = auto()
    return [m.value for m in Mixed]

err(mixed)


def strvalues():
    class S(Enum):
        A = "a"
        B = auto()
    return list(S)

err(strvalues)


def late_gnv():
    class L(Enum):
        A = auto()
        def _generate_next_value_(name, start, count, last_values):
            return 9
    return list(L)

err(late_gnv)


class Tupled(Enum):
    A = auto(), auto()
    B = auto(), "b"
    C = 9, auto()

show([m.value for m in Tupled])


class Pairs(Enum):
    ONE = auto()
    TWO = auto()
    UNO = 1

show(list(Pairs), Pairs.UNO is Pairs.ONE)


class IntAuto(IntEnum):
    A = auto()
    B = auto()
    C = 100
    D = auto()

show([int(m) for m in IntAuto], IntAuto.D + 0)


# ---- member, nonmember, enum.property, descriptors ----

class Things(Enum):
    A = 1
    B = 2
    limit = nonmember(10)
    fn = member(lambda: "called")
    lam = lambda self: "method " + self.name
    _private = 5

    def method(self):
        return self.value * 10

    @classmethod
    def cm(cls):
        return cls.__name__

    @staticmethod
    def sm():
        return "static"

    @property
    def double(self):
        return self.value * 2

    class Inner:
        pass

show([m.name for m in Things], Things.limit, Things.fn.value(), Things.A.lam(), Things._private, Things.A.method(), Things.cm(), Things.sm(), Things.B.double)
show(Things.Inner.__name__, isinstance(Things.Inner, type), "Inner" in Things.__members__)
show(repr(member(3))[:19], repr(nonmember(4))[:22], member(3).value, nonmember(4).value)


class Fields(Enum):
    name = 1
    value = 2
    other = 3

show(Fields.name, Fields.value, Fields.name.name, Fields.name.value, Fields.value.value, Fields.value.name, list(Fields))


class Prop(Enum):
    A = 1
    B = 2

    @enum.property
    def twice(self):
        return self._value_ * 2

    @enum.property
    def label(self):
        return "<" + self._name_ + ">"

show(Prop.A.twice, Prop.B.label)
err(lambda: Prop.twice)
err(lambda: setattr(Prop.A, "twice", 5))
err(lambda: delattr(Prop.A, "twice"))


# ---- _missing_, _ignore_, _order_ ----

class Loose(Enum):
    ONE = "one"
    TWO = "two"

    @classmethod
    def _missing_(cls, value):
        if isinstance(value, str):
            for m in cls:
                if m.value == value.lower():
                    return m
        if value == 0:
            return 5
        if value == 1:
            raise KeyError("one")
        return None

show(Loose("ONE"), Loose("Two"))
err(lambda: Loose("three"))
err(lambda: Loose(0))
err(lambda: Loose(1))
err(lambda: Loose._missing_("x"))
show(Color._missing_(9), Enum._missing_(3))


class Ignored(Enum):
    _ignore_ = "tmp i"
    A = 1
    tmp = 2
    i = 3
    B = 4

show(list(Ignored), hasattr(Ignored, "tmp"), hasattr(Ignored, "_ignore_"))


class Ordered(Enum):
    _order_ = "A B C"
    A = 1
    B = 2
    C = 3
    D = 1

show(list(Ordered), hasattr(Ordered, "_order_"))


class Ordered2(Enum):
    __order__ = ["X", "Y"]
    X = 1
    Y = 2

show(list(Ordered2))


def bad_order():
    class Bad(Enum):
        _order_ = "B A"
        A = 1
        B = 2

err(bad_order)


def bad_ignore():
    class Bad(Enum):
        A = 1
        _ignore_ = "A"

err(bad_ignore)


# ---- __init__ and __new__ ----

class Planet(Enum):
    MERCURY = (3.303e+23, 2.4397e6)
    EARTH = (5.976e+24, 6.37814e6)

    def __init__(self, mass, radius):
        self.mass = mass
        self.radius = radius

    @property
    def gravity(self):
        return round(6.673e-11 * self.mass / (self.radius * self.radius), 3)

show(Planet.EARTH.value, Planet.EARTH.mass, Planet.EARTH.gravity, repr(Planet.MERCURY), Planet((5.976e+24, 6.37814e6)).name)


class Coord(bytes, Enum):
    def __new__(cls, value, label, unit):
        obj = bytes.__new__(cls, [value])
        obj._value_ = value
        obj.label = label
        obj.unit = unit
        return obj
    PX = (0, "P.X", "km")
    VY = (3, "V.Y", "km/s")

show(Coord.PX, Coord(3).label, Coord.VY.unit, bytes(Coord.VY), Coord["PX"].value)


class Ordinal(Enum):
    def __new__(cls, label):
        obj = object.__new__(cls)
        obj._value_ = len(cls.__members__) + 1
        obj.label = label
        return obj
    FIRST = "1st"
    SECOND = "2nd"

show([(m.name, m.value, m.label) for m in Ordinal], Ordinal(2))


class NoValue(Enum):
    def __new__(cls, *args):
        obj = object.__new__(cls)
        obj.args = args
        return obj
    A = 1, 2
    B = 3

show([(m.name, m.value, m.args) for m in NoValue])


class Both(Enum):
    def __new__(cls, n, word):
        obj = object.__new__(cls)
        obj._value_ = n
        return obj

    def __init__(self, n, word):
        self.word = word

    A = 1, "one"
    B = 2, "two"

show(Both(2).word, Both.A.value, repr(Both.B))


class IntWithNew(IntEnum):
    def __new__(cls, value, doc):
        obj = int.__new__(cls, value)
        obj._value_ = value
        obj.doc = doc
        return obj
    LOW = 1, "low one"
    HIGH = 9, "high one"

show(IntWithNew.HIGH, repr(IntWithNew.LOW), IntWithNew.LOW.doc, IntWithNew(9).name, IntWithNew.LOW + 1)


def no_value_set():
    class NV(Enum):
        def __init__(self, *a):
            pass
        A = 1
    return NV.A.value

err(no_value_set)


# ---- mixins ----

class Num(IntEnum):
    ONE = 1
    TWO = 2
    THREE = 3

show(Num.ONE, repr(Num.TWO), str(Num.THREE), format(Num.TWO), f"{Num.TWO:03d}|{Num.TWO:x}|{Num.ONE!s}|{Num.ONE!r}", "%d %s %r %i" % (Num.ONE, Num.ONE, Num.ONE, Num.TWO))
show(Num.ONE + 1, Num.TWO * Num.THREE, Num.THREE > Num.ONE, Num.ONE == 1, Num.ONE < 2, sorted([Num.THREE, 0, Num.ONE]), int(Num.THREE), [5, 6, 7][Num.TWO])
show(hash(Num.ONE) == hash(1), {1: "a"}[Num.ONE], {Num.ONE: "b"}[1], 2 in Num, Num(2), Num.TWO.real, -Num.ONE, Num.THREE // 2, Num.ONE.bit_length())
show(isinstance(Num.ONE, int), type(Num.ONE + 1), type(Num.TWO.value), Num._member_type_, Num.__mro__)
err(lambda: Num(5))
err(lambda: Num("1"))
err(lambda: Num(1.0))
show(Num(True) if False else Num(1.0 == 1.0))


class Txt(StrEnum):
    A = "alpha"
    B = "beta"

show(Txt.A, repr(Txt.B), str(Txt.A), format(Txt.A, ">8"), Txt.A.upper(), Txt.A == "alpha", "x" + Txt.B, len(Txt.A), Txt("beta"), "-".join(Txt))
show(Txt.A < Txt.B, hash(Txt.A) == hash("alpha"), isinstance(Txt.A, str), Txt.A[0], Txt.__mro__)
err(lambda: Txt("gamma"))


def bad_str():
    class S(StrEnum):
        A = 1
    return S.A

err(bad_str)


def bad_str2():
    class S(StrEnum):
        A = "a", "b", "c", "d"
    return S.A

err(bad_str2)


def str_bytes():
    class S(StrEnum):
        A = b"abc", "ascii"
    return S.A, repr(S.A)

err(str_bytes)


class Fl(float, Enum):
    HALF = 0.5
    QUARTER = 0.25

err(lambda: format(Fl.HALF, ".3f"))
show(Fl.HALF, repr(Fl.QUARTER), str(Fl.HALF), f"{Fl.HALF}", Fl.HALF + 1, Fl(0.25), Fl.HALF > Fl.QUARTER)


class Rf(float, ReprEnum):
    HALF = 0.5

show(Rf.HALF, repr(Rf.HALF), str(Rf.HALF), format(Rf.HALF, ".2f"))


class StrMix(str, Enum):
    A = "aa"
    B = "bb"

show(StrMix.A, repr(StrMix.A), str(StrMix.A), format(StrMix.A), f"{StrMix.B}", StrMix.A + "!", StrMix.A == "aa")


class IntMix(int, Enum):
    A = 1
    B = 2

show(IntMix.A, repr(IntMix.A), str(IntMix.A), format(IntMix.A), f"{IntMix.B:>4}", IntMix.A + 1)


@dataclass
class Spec:
    size: int
    label: str


class Sizes(Spec, Enum):
    SMALL = 1, "s"
    LARGE = 9, "l"

show(repr(Sizes.SMALL), Sizes.LARGE.size, Sizes.LARGE.label, Sizes.SMALL.value, str(Sizes.LARGE), Sizes._member_type_.__name__)


@dataclass(repr=False)
class Plain:
    a: int


class NoRepr(Plain, Enum):
    X = 4

show(repr(NoRepr.X)[:20], NoRepr.X.a)


class Point:
    def __init__(self, x, y):
        self.x = x
        self.y = y

    def __repr__(self):
        return "Point(%r, %r)" % (self.x, self.y)


class Corners(Point, Enum):
    ORIGIN = 0, 0
    UNIT = 1, 1

show(repr(Corners.ORIGIN), Corners.UNIT.x, Corners.UNIT.value, str(Corners.UNIT), Corners._member_type_)


class Base:
    def hello(self):
        return "hello " + self.name


class Greet(Base, Enum):
    HI = 1

show(Greet.HI.hello(), Greet._member_type_, repr(Greet.HI))


class TupleEnum(tuple, Enum):
    A = (1, 2)
    B = (3,)

show(TupleEnum.A, repr(TupleEnum.B), TupleEnum.A[0], len(TupleEnum.A), TupleEnum((3,)))


def repr_enum_alone():
    class R(ReprEnum):
        A = 1

err(repr_enum_alone)


def two_types():
    class T(int, str, Enum):
        A = 1

err(two_types)


def wrong_order():
    class W(Enum, int):
        A = 1

err(wrong_order)


# ---- subclassing ----

class Behaviour(Enum):
    def describe(self):
        return self.name.lower() + "!"

    @classmethod
    def first(cls):
        return next(iter(cls))


class Sub(Behaviour):
    P = 5
    Q = 6

show(Sub.P.describe(), Sub.first(), isinstance(Sub.Q, Behaviour), list(Behaviour), len(Behaviour), Sub.__mro__[1].__name__)


def extend():
    class More(Color):
        PINK = 17

err(extend)


def extend_int():
    class More(Num):
        FOUR = 4

err(extend_int)


class EmptyInt(IntEnum):
    pass


class FromEmpty(EmptyInt):
    X = 1

show(list(FromEmpty), FromEmpty.X + 1, repr(FromEmpty.X))


# ---- errors while making ----

def dup_name():
    class D(Enum):
        A = 1
        A = 2

err(dup_name)


def dup_method():
    class D(Enum):
        A = 1
        def A(self):
            pass

err(dup_method)


def sunder():
    class S(Enum):
        _foo_ = 1

err(sunder)


def mro_name():
    class M(Enum):
        mro = 1

err(mro_name)


def empty_name():
    return Enum("E", [("", 1)])

err(empty_name)


def no_members_call():
    class N(Enum):
        pass
    return N(1)

err(no_members_call)


def bad_value_init():
    class B(Enum):
        A = 1
        def __init__(self, x):
            raise ValueError("no " + str(x))

err(bad_value_init)


# ---- dir ----

show(dir(Color))
show(dir(Color.RED))
show(dir(Things.A))
show(dir(Num)[:12], len(dir(Num)) > 50)
show(dir(Num.ONE)[:10])
show(dir(Prop.A), dir(Fields.name))
show(dir(Ordinal))


# ---- verify ----

def made(base, values, *checks):
    ns = {("M%d" % i): v for i, v in enumerate(values)}
    return verify(*checks)(base("V", ns))

err(lambda: made(Enum, [1, 2, 3], UNIQUE, CONTINUOUS))
err(lambda: made(Enum, [1, 2, 2], UNIQUE))
err(lambda: made(Enum, [1, 3, 6], CONTINUOUS))
err(lambda: made(Enum, [5], CONTINUOUS))
err(lambda: made(IntEnum, [10, 14], CONTINUOUS))
err(lambda: made(Enum, list(range(0, 400, 3)), CONTINUOUS))
err(lambda: verify(UNIQUE)(int))
show(list(EnumCheck), repr(enum.CONTINUOUS), str(enum.NAMED_FLAGS), enum.UNIQUE.value)


# ---- global_enum and friends ----

class Weekday(IntEnum):
    MON = 0
    TUE = 1

enum.global_enum(Weekday)
show(repr(Weekday.MON), str(Weekday.TUE), f"{Weekday.TUE}", format(Weekday.MON, "d"), MON is Weekday.MON)


class Mood(Enum):
    HAPPY = 1
    SAD = 2

enum.global_enum(Mood)
show(repr(Mood.HAPPY), str(Mood.SAD), format(Mood.SAD), SAD)


class Upd(IntEnum):
    U = 3

enum.global_enum(Upd, update_str=True)
show(repr(Upd.U), str(Upd.U))
show(enum.global_enum_repr(Color.RED), enum.global_str(Color.RED), enum.pickle_by_enum_name(Color.RED, 2)[1], enum.pickle_by_global_name(Color.RED, 2))
show(Color.RED.__reduce_ex__(4), Num.ONE.__reduce_ex__(2))
import copy
show(copy.copy(Color.RED) is Color.RED, copy.deepcopy({"c": Color.GREEN})["c"] is Color.GREEN)


# ---- _add_alias_, _add_value_alias_ ----

class Al(Enum):
    ONE = 1
    TWO = 2

Al.ONE._add_alias_("UNO")
Al.TWO._add_value_alias_(22)
show(Al.UNO, Al(22), Al["UNO"] is Al.ONE, list(Al.__members__), list(Al), Al._value2member_map_)
err(lambda: Al.TWO._add_value_alias_(1))
err(lambda: Al.TWO._add_alias_("ONE"))
Al.ONE._add_value_alias_(1)
show(Al(1))


# ---- match ----

def kind(c):
    match c:
        case Color.RED:
            return "red"
        case Color.GREEN | Color.BLUE:
            return "cool"
        case Num.TWO:
            return "two"
    return "?"

show(kind(Color.RED), kind(Color.BLUE), kind(2), kind(Num.TWO), kind(1))


# ---- EnumDict ----

ed = enum.EnumDict("Thing")
ed["A"] = 1
ed["_ignore_"] = "x y"
ed["b"] = 2
ed["x"] = 3
ed["__dunder__"] = 4
ed["_Thing__p"] = 5
show(sorted(ed.member_names), sorted(dict(ed).items(), key=str), isinstance(ed, dict))
err(lambda: ed.__setitem__("A", 3))
err(lambda: ed.__setitem__("_bad_", 3))
ed.update({"C": 7}, D=8)
show(sorted(ed.member_names))


# ---- misc ----

show(Enum.__members__, len(Enum), list(Enum), repr(Enum), repr(IntEnum), repr(StrEnum), repr(ReprEnum), IntEnum.__mro__)
show(Color.RED.__hash__() == hash("RED"), Color.__len__(), Color.__contains__(Color.RED), Color.__getitem__("RED"))
show(type(Color.__members__), sorted(Color.__members__.keys()), Color.__dict__["RED"] is Color.RED if "RED" in Color.__dict__ else "nokey")
show(Num.__dict__.get("__str__") is not None, Num.__format__ is int.__format__)
