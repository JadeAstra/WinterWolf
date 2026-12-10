# enum's flags as CPython 3.14 gives them: Flag and IntFlag, auto's powers of two, aliases and
# multi-bit members, the four boundaries (STRICT, CONFORM, EJECT, KEEP), the operators (|, &, ^, ~
# and their reflected forms), iteration, len, bool and in, str, repr and format of members,
# composites, zero, negative values and pseudo-members, verify's NAMED_FLAGS and CONTINUOUS,
# show_flag_values, bin, global_enum on flags; then random operations from a fixed seed.
import enum
import random
from enum import Flag, IntFlag, auto, verify, FlagBoundary, STRICT, CONFORM, EJECT, KEEP, NAMED_FLAGS, CONTINUOUS, UNIQUE


def err(f):
    try:
        r = f()
        print("  ok:", repr(r))
    except Exception as e:
        print("  " + type(e).__name__ + ":", e)


def show(*xs):
    print(*xs)


class Perm(Flag):
    R = 4
    W = 2
    X = 1
    RWX = 7
    NONE = 0

show(Perm.R, repr(Perm.R), str(Perm.R | Perm.W), repr(Perm.R | Perm.W), format(Perm.R | Perm.X), f"{Perm.W:>10}|{Perm.RWX!r}")
show(list(Perm), len(Perm), list(Perm.__members__), Perm._member_names_, list(reversed(Perm)))
show(list(Perm.RWX), len(Perm.RWX), len(Perm.NONE), list(Perm.NONE), bool(Perm.NONE), bool(Perm.X), Perm.NONE, repr(Perm.NONE))
show(Perm(0), repr(Perm(0)), Perm(0) is Perm.NONE, Perm(6), repr(Perm(6)), Perm(6).name, Perm(6).value, Perm(7) is Perm.RWX, Perm.RWX.name)
show(Perm.R in Perm.RWX, Perm.W in (Perm.R | Perm.X), Perm.NONE in Perm.R, Perm.R in Perm, 4 in Perm, 8 in Perm, 6 in Perm, "R" in Perm)
show(repr(~Perm.R), repr(~Perm.RWX), repr(~Perm.NONE), repr(~(Perm.R | Perm.W)), repr(Perm.RWX & ~Perm.W), repr(Perm.R ^ Perm.RWX), repr(Perm.R & Perm.W))
show(Perm.R | Perm.R is Perm.R, (Perm.R | Perm.W) is (Perm.W | Perm.R), Perm(5) is Perm(5), ~~Perm.R is Perm.R)
show(Perm._flag_mask_, Perm._singles_mask_, Perm._all_bits_, Perm._boundary_, repr(Perm._boundary_), Perm._member_type_)
show(Perm.R.value, Perm["W"], Perm(4).name, hash(Perm.R) == hash("R"), Perm.R == 4, Perm.R != Perm.W, sorted(Perm._value2member_map_))
show(Perm.R._sort_order_, Perm.RWX._sort_order_, (Perm.R | Perm.W)._name_, (Perm.R | Perm.W)._value_)
err(lambda: Perm(8))
err(lambda: Perm(-1))
err(lambda: Perm(15))
err(lambda: Perm("r"))
err(lambda: Perm(1.0))
err(lambda: Perm.R | 1)
err(lambda: 1 | Perm.R)
err(lambda: Perm.R & "x")
err(lambda: 1 in Perm.R)
err(lambda: Perm.R < Perm.W)
err(lambda: Perm["R|W"])


class Color(Flag):
    RED = auto()
    GREEN = auto()
    BLUE = auto()
    WHITE = RED | GREEN | BLUE
    YELLOW = RED | GREEN

show(list(Color), [m.value for m in Color], Color.WHITE, repr(Color.YELLOW), repr(Color.RED | Color.BLUE), repr(~Color.RED), list(Color.WHITE))
show(list(Color.__members__), Color(3), Color(3) is Color.YELLOW, repr(Color(5)), Color(7).name, repr(~Color.WHITE), repr(~Color.YELLOW))


class Gaps(Flag):
    A = 1
    C = 4
    E = 16

show(list(Gaps), repr(~Gaps.A), Gaps._flag_mask_, Gaps._singles_mask_, Gaps._all_bits_)
err(lambda: Gaps(2))
err(lambda: Gaps(3))
err(lambda: Gaps(32))


class Disorder(Flag):
    C = 4
    A = 1
    B = 2

show(list(Disorder), list(Disorder(7)), repr(Disorder(7)), repr(Disorder(5)), str(Disorder(6)))


class Multi(Flag):
    A = 1
    B = 2
    AB = 3
    C = 4
    BC = 6

show(list(Multi), repr(Multi(7)), repr(Multi(6)), repr(Multi(5)), list(Multi(7)), Multi._member_names_)


# ---- IntFlag ----

class Bits(IntFlag):
    A = 1
    B = 2
    C = 4

show(Bits.A | Bits.B, repr(Bits.A | Bits.B), repr(Bits.A | 8), Bits.A | 8, repr(~Bits.A), Bits.B + 1, Bits.C == 4, repr(Bits(0)), str(Bits(0)), repr(Bits(9)))
show(repr(Bits.A & 3), repr(3 | Bits.B), repr(5 & Bits.C), repr(Bits.A ^ 3), repr(6 ^ Bits.A), isinstance(Bits.A | Bits.B, Bits), isinstance(Bits.A | Bits.B, int))
show(list(Bits(7)), len(Bits(7)), f"{Bits.C}|{Bits.C:x}|{Bits.C:04b}|{Bits.A | Bits.B}", repr(Bits(-1)), repr(Bits(-2)), repr(~Bits(0)), str(~Bits.B))
show(format(Bits.A), str(Bits.B), Bits(5), Bits(5).name, repr(Bits(16)), Bits(16).name, repr(Bits(17)), Bits(17).name, Bits.A + Bits.B, type(Bits.A + Bits.B))
show(Bits.A in Bits(3), 1 in Bits, 9 in Bits, Bits.A < Bits.B, sorted([Bits.C, Bits.A]), hash(Bits.A) == hash(1), {1: "one"}[Bits.A], -Bits.A, Bits.B * 3)
show(Bits._boundary_, Bits._flag_mask_, Bits._all_bits_, Bits._member_type_, Bits.__mro__)
show(repr(Bits.A | Bits.B | 64), repr(~(Bits.A | 64)), list(Bits(255)), len(Bits(255)))
err(lambda: Bits("1"))
err(lambda: Bits.A in 3)


class Big(IntFlag):
    X = 1 << 40
    Y = 1 << 70

show(repr(Big.X | Big.Y), Big(1 << 70).name, len(Big.X | Big.Y), repr(~Big.X), repr(Big(3)), repr(Big(-1)))


# ---- boundaries ----

class Strict(Flag, boundary=STRICT):
    A = 1
    B = 2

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

class IntStrict(IntFlag, boundary=STRICT):
    A = 1
    B = 2

class IntConf(IntFlag, boundary=CONFORM):
    A = 1
    B = 2

class IntEj(IntFlag, boundary=EJECT):
    A = 1
    B = 2

show(repr(Conf(7)), repr(Conf(16)), repr(Conf(-1)), repr(~Conf.A), repr(Conf(0)), Conf._boundary_)
show(repr(Ej(5)), type(Ej(5)).__name__, repr(Ej(3)), repr(~Ej.A), repr(Ej(-1)), Ej._boundary_)
show(repr(Kp(5)), Kp(5), Kp(5).name, repr(~Kp.A), repr(Kp(-1)), repr(Kp(12)), list(Kp(7)), len(Kp(7)), Kp._boundary_)
show(repr(IntConf(7)), repr(IntConf(-1)), repr(IntEj(7)), type(IntEj(7)).__name__, repr(~IntEj.A), repr(~IntConf.A), repr(~IntStrict.A))
err(lambda: Strict(4))
err(lambda: Strict(-1))
err(lambda: Strict(7))
err(lambda: IntStrict(4))
err(lambda: IntStrict(-3))
show(repr(Strict.A | Strict.B), repr(~Strict.A), repr(Strict(0)))
show(list(FlagBoundary), FlagBoundary.STRICT, repr(STRICT), STRICT is FlagBoundary.STRICT, KEEP == "keep", str(EJECT), format(CONFORM), FlagBoundary("conform"))


# ---- verify, show_flag_values, bin ----

def made(base, values, *checks):
    ns = {("M%d" % i): v for i, v in enumerate(values)}
    return verify(*checks)(base("V", ns))

err(lambda: made(Flag, [1, 2, 4], CONTINUOUS, NAMED_FLAGS, UNIQUE))
err(lambda: made(Flag, [1, 2, 16], CONTINUOUS))
err(lambda: made(Flag, [2, 64], CONTINUOUS))
err(lambda: made(Flag, [1, 2, 11], NAMED_FLAGS))
err(lambda: made(Flag, [1, 2, 4, 3, 7], NAMED_FLAGS))
err(lambda: made(Flag, [1, 8, 3, 12], NAMED_FLAGS))
err(lambda: made(Flag, [1, 16, 3, 6, 12], NAMED_FLAGS))
err(lambda: made(Flag, [1, 2, 3], UNIQUE))
err(lambda: made(IntFlag, [1, 4], CONTINUOUS))
show(enum.show_flag_values(13), enum.show_flag_values(0), enum.show_flag_values(Perm.RWX), enum.show_flag_values(1 << 65))
err(lambda: enum.show_flag_values(-3))
show(enum.bin(10), enum.bin(-10), enum.bin(5, 8), enum.bin(~0), enum.bin(0), enum.bin(1), enum.bin(-1), enum.bin(-128, 4), enum.bin(255, 4))


# ---- global_enum on flags ----

class Opt(Flag):
    A = 1
    B = 2
    C = 4

enum.global_enum(Opt)
show(repr(Opt.A), repr(Opt.A | Opt.B), str(Opt.B), str(Opt.A | Opt.C), repr(Opt(0)), str(Opt(0)), repr(~Opt.A))


class KOpt(IntFlag, boundary=KEEP):
    P = 1
    Q = 2

enum.global_enum(KOpt)
show(repr(KOpt.P), repr(KOpt.P | KOpt.Q), repr(KOpt(5)), str(KOpt(5)), repr(KOpt(0)), repr(KOpt(8)), str(KOpt.Q))


# ---- functional flags ----

F = Flag("F", "P Q R")
show(list(F), [m.value for m in F], repr(F.P | F.R), F._boundary_)
IF = IntFlag("IF", [("LOW", 1), ("HIGH", 1 << 70)], boundary=CONFORM)
show(repr(IF.LOW | IF.HIGH), IF(1 << 70).name, len(IF.LOW | IF.HIGH), repr(IF(6)), IF._boundary_)
G = Flag("G", "A B C", start=4)
show([m.value for m in G])
err(lambda: Flag("Bad", [("A", "x"), ("B", 1)]))


class NegFlag(Flag):
    A = 1
    B = 2
    NEG = -1

show(list(NegFlag), NegFlag.NEG.value, list(NegFlag.__members__), NegFlag._flag_mask_, NegFlag._all_bits_)
err(lambda: NegFlag(3))
err(lambda: ~NegFlag.A)
err(lambda: NegFlag(-1))


class StrFlag(Flag):
    A = "a"
    B = "b"

show(list(StrFlag), StrFlag._flag_mask_, repr(StrFlag.A))
err(lambda: StrFlag.A | StrFlag.B)


def bad_auto():
    class B(Flag):
        A = "x"
        B = auto()
    return list(B)

err(bad_auto)


class Mixed(Flag):
    A = auto()
    B = 8
    C = auto()

show([m.value for m in Mixed])


# ---- random operations ----

rng = random.Random(5)
classes = [Perm, Color, Gaps, Multi, Bits, Conf, Ej, Kp, IntConf, IntEj, Disorder]
for _ in range(400):
    cls = rng.choice(classes)
    members = list(cls.__members__.values())
    a = rng.choice(members)
    k = rng.random()
    if k < 0.2:
        v = rng.randint(-20, 40)
        try:
            r = cls(v)
            print(cls.__name__, v, "->", repr(r), str(r), r.name, list(r), len(r), bool(r))
        except Exception as e:
            print(cls.__name__, v, "->", type(e).__name__, e)
        continue
    b = rng.choice(members + [rng.randint(-5, 20)])
    op = rng.choice(["|", "&", "^", "~", "in"])
    try:
        if op == "|":
            r = a | b
        elif op == "&":
            r = a & b
        elif op == "^":
            r = a ^ b
        elif op == "~":
            r = ~a
        else:
            r = b in a
        print(cls.__name__, repr(a), op, repr(b), "->", repr(r), str(r), (list(r), len(r)) if isinstance(r, Flag) else "")
    except Exception as e:
        print(cls.__name__, repr(a), op, repr(b), "->", type(e).__name__, e)
