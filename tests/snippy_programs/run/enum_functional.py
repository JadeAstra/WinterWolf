# enum's functional API and the class machinery as CPython 3.14 gives them: names as a string, a
# list, pairs and a mapping; module, qualname, type, start and boundary; what __init_subclass__
# and __set_name__ see; EnumType's own methods; custom reprs (_value_repr_, _numeric_repr_,
# _repr_ names, a mixin's __repr__ and __str__); and the errors with CPython's words.
import enum
from enum import Enum, IntEnum, StrEnum, Flag, IntFlag, auto, EnumType, CONFORM, KEEP


def err(f):
    try:
        r = f()
        print("  ok:", repr(r))
    except Exception as e:
        print("  " + type(e).__name__ + ":", e)


def show(*xs):
    print(*xs)


def describe(e):
    return (e.__name__, e.__qualname__, e.__module__, [(m.name, m.value) for m in e], list(e.__members__), type(e).__name__)


show(describe(Enum("Animal", "ANT BEE CAT")))
show(describe(Enum("Animal", "ANT,BEE, CAT")))
show(describe(Enum("Animal", "  ANT   BEE ")))
show(describe(Enum("Animal", ["ANT", "BEE"])))
show(describe(Enum("Animal", ("ANT", "BEE"))))
show(describe(Enum("Animal", [("ANT", 5), ("BEE", 7), ("ALIAS", 5)])))
show(describe(Enum("Animal", (("ANT", "a"), ("BEE", "b")))))
show(describe(Enum("Animal", {"ANT": [1], "BEE": [2]})))
show(describe(Enum("Animal", "ANT BEE", start=10)))
show(describe(Enum("Animal", "ANT BEE", start=0)))
show(describe(Enum("Animal", "ANT BEE", module="zoo")))
show(describe(Enum("Animal", "ANT BEE", qualname="Zoo.Animal")))
show(describe(Enum("Animal", "ANT BEE", module="zoo", qualname="Zoo.Animal")))
show(describe(Enum("Animal", names="ANT BEE")))
show(describe(Enum(value="Animal", names="ANT BEE")))
show(describe(Enum("Animal", "ANT BEE", type=int)), int(Enum("A2", "X Y", type=int).Y))
show(describe(Enum("Animal", ["ANT", "BEE"], type=str)))
show(describe(IntEnum("Seq", "A, B, C", start=10)))
show(describe(StrEnum("Words", "ONE TWO")))
show(describe(StrEnum("Words", [("ONE", "1"), ("TWO", "2")])))
show(describe(Flag("Fl", "P Q R")))
show(describe(Flag("Fl", "P Q R", boundary=KEEP)), Flag("Fl", "P", boundary=KEEP)._boundary_)
show(describe(IntFlag("IFl", "P Q R", start=8)))
show(describe(Enum("Empty", ())), describe(Enum("Empty2", [])), describe(Enum("Empty3", {})))
show(describe(Enum("Gen", iter([("A", 1), ("B", 2)]))))
show(describe(Enum("Gen", ["ANT", ("BEE", 2)])) if False else "skip mixed")

Animal = Enum("Animal", "ANT BEE CAT")
show(Animal.BEE, repr(Animal.CAT), Animal(1), Animal["CAT"], repr(Animal), str(Animal), Animal.ANT in Animal)


class Base(Enum):
    def describe(self):
        return "I am " + self.name


Derived = Base("Derived", "X Y")
show(Derived.X.describe(), isinstance(Derived.Y, Base), Derived.__mro__[1].__name__)


class Auto(Enum):
    def _generate_next_value_(name, start, count, last_values):
        return name * 2


A2 = Auto("A2", "P Q")
show([m.value for m in A2])
NamesFromList = Enum("NamesFromList", [["A", 1], ["B", 2]])
show(describe(NamesFromList))

err(lambda: Enum("E"))
err(lambda: Enum())
err(lambda: Enum("E", "A", "extra"))
err(lambda: Enum("E", "A B", bogus=1))
err(lambda: Enum("E", [("A",)]))
err(lambda: Enum("E", [("A", 1, 2)]))
err(lambda: Enum("E", 5))
err(lambda: Enum("E", "A A"))
err(lambda: Enum("E", "_x_ B"))
err(lambda: Enum("E", "mro"))
err(lambda: Enum("E", ["A", "B"], type=5))
err(lambda: Animal("Other", "X Y"))
err(lambda: IntEnum("Bad", [("A", "x")]))
err(lambda: Enum("E", "A", value="F"))
show(Animal(2, None) if False else "skip")
err(lambda: Animal(1, 2))


# ---- __init_subclass__ and __set_name__ ----

class Watch(Enum):
    def __init_subclass__(cls, **kw):
        super().__init_subclass__()
        print("init_subclass", cls.__name__, list(cls.__members__), sorted(kw.items()))


class Watched(Watch, tag="t"):
    X = 1
    Y = 2


class Namer:
    def __set_name__(self, owner, name):
        print("set_name", owner.__name__, name, list(owner.__members__))

    def __get__(self, obj, objtype=None):
        return "got " + ("member" if obj is not None else "class")


class Named(Enum):
    A = 1
    n = Namer()
    B = 2

show(Named.n, Named.A.n, list(Named))


class Meta(EnumType):
    def __call__(cls, *args, **kw):
        print("Meta.__call__", args)
        return super().__call__(*args, **kw)


class ViaMeta(Enum, metaclass=Meta):
    A = 1
    B = 2

show(ViaMeta(2), type(ViaMeta).__name__, isinstance(ViaMeta, EnumType))


class Prepared(EnumType):
    @classmethod
    def __prepare__(metacls, cls, bases, **kw):
        d = super().__prepare__(cls, bases, **kw)
        d["EXTRA"] = 99
        return d


class WithExtra(Enum, metaclass=Prepared):
    A = 1

show(list(WithExtra))


# ---- reprs ----

class Hexed(IntEnum):
    _numeric_repr_ = hex
    A = 255

show(repr(Hexed.A), str(Hexed.A))


class Shown(Enum):
    def __repr__(self):
        return "Shown(%s)" % self._name_
    A = 1

show(repr(Shown.A), str(Shown.A), format(Shown.A))


class Valued(Enum):
    A = 1

Valued._value_repr_ = lambda v: "v" + str(v)
show(repr(Valued.A))


class StrOnly(Enum):
    def __str__(self):
        return "S:" + self.name
    A = 1

show(repr(StrOnly.A), str(StrOnly.A), format(StrOnly.A), f"{StrOnly.A:>6}", "%s" % StrOnly.A)


class Formatted(Enum):
    def __format__(self, spec):
        return "F[" + spec + "]"
    A = 1

show(format(Formatted.A, "x"), f"{Formatted.A:abc}", str(Formatted.A))


class HexInt(int):
    def __repr__(self):
        return hex(self)


class HexEnum(HexInt, Enum):
    A = 26
    B = 27

show(repr(HexEnum.A), str(HexEnum.B), format(HexEnum.A), HexEnum.A + 1)


class Labelled:
    def __str__(self):
        return "labelled"


class Lab(Labelled, Enum):
    A = 1

show(str(Lab.A), repr(Lab.A))


class Rep(Enum):
    _repr_html_ = lambda self: "<b>" + self.name + "</b>"
    A = 1

show(Rep.A._repr_html_(), list(Rep))


class Desc(Enum):
    A = 1
    B = 2

    @property
    def value(self):
        return "overridden"

show(Desc.A.value, Desc.A._value_, Desc(2))


# ---- class attributes and EnumType methods ----

class Color(Enum):
    RED = 1
    GREEN = 2

show(EnumType.__len__(Color), EnumType.__contains__(Color, Color.RED), list(EnumType.__iter__(Color)), list(EnumType.__reversed__(Color)))
show(EnumType.__getitem__(Color, "RED"), EnumType.__repr__(Color), EnumType.__bool__(Color), Color.__class__.__name__)
show(Color._new_member_ is object.__new__, Color._use_args_, Color._member_type_ is object, Color._hashable_values_, Color._unhashable_values_)
show(sorted(k for k in vars(Color) if k.startswith("_") and k.endswith("_") and not k.startswith("__")))
show(sorted(k for k in vars(Flag("F", "A")) if k.startswith("_") and k.endswith("_") and not k.startswith("__")))


class Unhashable(Enum):
    A = [1]
    B = {"k": 2}
    C = [1]

show(list(Unhashable), Unhashable([1]), Unhashable({"k": 2}), [1] in Unhashable, Unhashable.C is Unhashable.A, Unhashable._unhashable_values_)
err(lambda: Unhashable([3]))


class Sets(Enum):
    A = frozenset([1])
    B = {1, 2}

show(Sets(frozenset([1])), Sets({1, 2}), {1, 2} in Sets)
show(Color.RED.__eq__(Color.RED), Color.RED.__eq__(1), Color.RED.__ne__(Color.GREEN), Color.RED.__lt__(Color.GREEN))
show(Enum.__dict__["name"].__class__.__name__, type(Color.__dict__.get("_value2member_map_")).__name__)
err(lambda: Color.__new__(Color, 9))
show(Color.__new__(Color, 1), Enum.__new__(Color, 2))
err(lambda: type("X", (Enum,), {"A": 1}))
X = EnumType("X", (Enum,), enum.EnumDict("X")) if False else None
err(lambda: Color.mro())
show(Color.__doc__, Color.RED.__doc__, Enum.__doc__ is not None)
show(isinstance(Color, type), issubclass(EnumType, type), Color.__bases__, Color.__subclasses__())
show(sorted(set(dir(Enum)) - set(dir(object))))
