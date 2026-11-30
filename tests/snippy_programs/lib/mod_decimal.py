# decimal: Decimal from str, int, float, tuple and Decimal; its str, repr, eng string, as_tuple
# and integer ratio; arithmetic at a context's precision and rounding (every rounding mode),
# division, //, %, divmod, remainder_near, powers (integer, fractional, modular), sqrt, exp, ln,
# log10, quantize, normalize, to_integral, the comparisons with int, float and Fraction, hashes
# alike with int and float, the predicates, the logical and digit operations, next_plus and the
# like, format specs, the context (getcontext, setcontext, localcontext, Context, the three
# named contexts, flags and traps as signal dicts, Etiny and Etop, the Context's methods), the
# signals raised when trapped with their conditions, and the errors in CPython's words.
import decimal
from decimal import *
from fractions import Fraction
import math

def show(f):
    try:
        r = f()
    except Exception as e:
        r = "%s: %s" % (type(e).__name__, e)
    print(r)

D = Decimal
setcontext(Context())
c = getcontext()
print(repr(c))

# ---- Making them ----
for v in ["1.5", "-0.00120", "1e10", "1E-7", "  3.14  ", "1_000.5", "+.5", "5.", "-0", "0e-30", "inf", "-Infinity", "nan", "NaN123", "-sNaN7", "123456789012345678901234567890.123"]:
    d = D(v)
    print(repr(d), str(d), d.as_tuple(), d.adjusted() if d.is_finite() else None)
for v in [0, -7, 10 ** 30, (0, (1, 2, 3), -2), (1, (0, 0, 4), 3), (0, (), "F"), (1, (5,), "n"), [0, [9], 2], D("2.5")]:
    print(repr(D(v)))
print(D(0.1), D(-2.5), D(1e100) == D("1e100"), D.from_float(0.25), D.from_float(5), D(float("inf")), D(float("-nan")))
print(D.from_number(3), D.from_number(0.5))
for bad in ["abc", "1.2.3", "", "1e", "--1", "1 2"]:
    show(lambda: D(bad))
for bad in [(2, (1,), 0), (0, (10,), 0), (0, (1,), "x"), (0, (1,)), 1j, [1, 2], None]:
    show(lambda: D(bad))
print(D("1.30").to_eng_string(), D("123E+8").to_eng_string(), D("0.000001234").to_eng_string(), D("-1E-10").to_eng_string(), D("0E+4").to_eng_string())
print(D("1.25").as_integer_ratio(), D("-0.75").as_integer_ratio(), D("1e3").as_integer_ratio(), D(0).as_integer_ratio())
show(lambda: D("nan").as_integer_ratio())
show(lambda: D("inf").as_integer_ratio())

# ---- Arithmetic at the context's precision ----
a, b = D("1.1"), D("2.205")
print(a + b, a - b, a * b, a / b, b / a, -a, +b, abs(-a), a + 1, 1 + a, 2 * a, a / 4, 7 / a)
print(D(1) / 3, D(2) / 3, D(1) / 7, D(10) / 4, D("1.00") / D("2"), D(100) / D("1E2"), D("1E3") / 10)
print(D(7) // 2, D(-7) // 2, D(7) % 3, D(-7) % 3, D(7) % -3, divmod(D(-7), 2), D("7.5") // D("2.1"), D("7.5") % D("2.1"))
print(D(10).remainder_near(3), D(11).remainder_near(3), D(-10).remainder_near(3), D("18").remainder_near(D("4")))
print(D(2) ** 10, D(2) ** -2, D("1.5") ** 3, D(2) ** D("0.5"), D(9) ** D("0.5"), D(-2) ** 3, D("0.5") ** 2, D(10) ** 30, D(4) ** D("1.5"))
print(pow(D(3), 4, 5), pow(D(7), 100, 13), D(2).sqrt(), D(16).sqrt(), D("0.25").sqrt(), D("1E-6").sqrt(), D(0).sqrt(), D(-0).sqrt())
print(D(1).exp(), D(-1).exp(), D(0).exp(), D(10).ln(), D(1).ln(), D("0.5").ln(), D(100).log10(), D(2).log10(), D("0.001").log10())
print(D("123.456").quantize(D("0.01")), D("123.455").quantize(D("0.01")), D("123.445").quantize(D("0.01")), D(5).quantize(D("1e1")), D("1.5").quantize(D(1)))
print(D("1.20000").normalize(), D("0.00").normalize(), D("1200").normalize(), D("-1.0E+3").normalize())
print(D("2.5").to_integral_value(), D("3.5").to_integral(), D("-2.5").to_integral_exact(), D("2.7").to_integral_value(rounding=ROUND_DOWN))
print(D("1.234").fma(2, 3), D(5).max(3), D(5).min(D("5.0")), D(-5).max_mag(3), D(-5).min_mag(3), D(5).compare(3), D(3).compare(5), D(3).compare(D("3.0")))
print(D(5).copy_sign(-1), D(-5).copy_abs(), D(5).copy_negate(), D("1.5").scaleb(2), D("12345").rotate(2), D("12345").shift(-2), D("12345").shift(2))
print(D(1).next_plus(), D(1).next_minus(), D(1).next_toward(2), D(1).next_toward(0), D("1.5").logb(), D(1000).logb())
print(D(1101).logical_and(D(1011)), D(1101).logical_or(D(1011)), D(1101).logical_xor(D(1011)), D(1101).logical_invert())
print(D("1.5").same_quantum(D("2.5")), D("1.5").same_quantum(D("2.50")), D(1).compare_total(D("1.0")), D("nan").compare_total(D(1)), D(-1).compare_total_mag(D(1)))
print(round(D("2.567"), 2), round(D("2.5")), round(D("3.5")), math.floor(D("-2.5")), math.ceil(D("2.1")), int(D("-7.9")), float(D("1.25")), complex(D(2)))
print(D("3.7").__trunc__(), D(5).real, D(5).imag, D(5).conjugate(), D(5).radix(), D(5).canonical(), D(5).is_canonical())

# ---- Every rounding mode ----
for mode in [ROUND_UP, ROUND_DOWN, ROUND_CEILING, ROUND_FLOOR, ROUND_HALF_UP, ROUND_HALF_DOWN, ROUND_HALF_EVEN, ROUND_05UP]:
    c.rounding = mode
    c.prec = 3
    print(mode, [str(+D(x)) for x in ["1.235", "1.225", "-1.235", "1.2501", "1.20", "1.201", "-1.209", "1.051", "1.001"]], D(2) / 3, D(-2) / 3)
c.rounding = ROUND_HALF_EVEN
c.prec = 28

# ---- Special values ----
inf, nan = D("inf"), D("nan")
print(inf + 1, -inf * 2, 1 / inf, inf / -3, nan + 1, nan * 0, D(0) * -1, D("-0") + D("0"), D("-0") - D("0"))
print(inf.is_infinite(), nan.is_nan(), D("snan").is_snan(), D("nan").is_qnan(), D(0).is_zero(), D("-1").is_signed(), D(1).is_finite(), D(1).is_normal(), D("1e-999999").is_normal(), D("1e-1000000").is_subnormal())
print([D(x).number_class() for x in ["inf", "-inf", "nan", "snan", "0", "-0", "1", "-1", "1e-1000000"]])
print(nan == nan, nan != nan, D(1) == D("1.0"), D("0") == D("-0"))
for f in [lambda: inf - inf, lambda: inf * 0, lambda: D(0) / 0, lambda: D(1) / 0, lambda: D(-1).sqrt(), lambda: D(-1).ln(), lambda: D(0).ln(), lambda: nan < 1, lambda: D("snan") + 1, lambda: D(2) ** D("0.5") ** D(-1), lambda: D(-2) ** D("0.5"), lambda: D(0) ** 0, lambda: D(1) % 0, lambda: D(1) // 0, lambda: D(0) // 0, lambda: D(1).quantize(D("1e-30")), lambda: D("1e30").quantize(D(1)), lambda: pow(D("1.5"), 2, 5)]:
    show(f)

# ---- Comparisons and hashes with other numbers ----
print(D(1) == 1, D("1.5") == 1.5, D("0.1") == 0.1, D("0.5") == Fraction(1, 2), D(1) < 2, D(1) <= 1.0, D(3) > Fraction(5, 2), 2 > D("1.9"))
print(hash(D(7)) == hash(7), hash(D("1.5")) == hash(1.5), hash(D("0.1")) == hash(0.1), hash(D("-0")) == hash(0), hash(D("1e2")) == hash(100), hash(D("inf")) == hash(float("inf")))
print(sorted([D("1.5"), D("-2"), D("0.5"), D(1)]), max(D(1), D("1.0")), min(D(2), D(-3)), sum([D("0.1")] * 10))
show(lambda: D(1) + 1.5)
show(lambda: D(1) < "x")
show(lambda: hash(D("snan")))

# ---- Format ----
for spec in ["", ".2f", "10.3f", "<10", ">10", "^10", "=+10.2f", "e", ".3e", "E", "g", ".3g", "%", ".1%", ",", ",.2f", "_.3f", "010.2f", "+", " ", "z.1f", "#.0f", ".0f", "F", "G", ".2"]:
    print(repr(spec), format(D("-1234.5678"), spec), format(D("0.000123"), spec), format(D("1e20"), spec), format(D("-0.0"), spec))
print(f"{D('inf'):>8}", f"{D('nan'):%}", f"{D('12.5')}", f"{D(1)/3:.5}", "%s %r" % (D("1.0"), D("2")))
show(lambda: format(D(1), "x"))
show(lambda: format(D(1), "0<10"))

# ---- The context ----
print(c.prec, c.rounding, c.Emin, c.Emax, c.capitals, c.clamp, c.Etiny(), c.Etop(), c.radix())
print(BasicContext.prec, ExtendedContext.rounding, DefaultContext.prec, MAX_PREC, MAX_EMAX, MIN_EMIN, MIN_ETINY)
with localcontext() as ctx:
    ctx.prec = 5
    print(D(1) / 7, ctx is getcontext())
print(D(1) / 7)
with localcontext(prec=3, rounding=ROUND_UP):
    print(D(1) / 7)
with localcontext(ExtendedContext) as ctx:
    print(D(1) / 0, D(0) / 0, ctx.flags[DivisionByZero], ctx.flags[InvalidOperation])
print(getcontext() is c)
c2 = Context(prec=6, rounding=ROUND_DOWN, traps=[DivisionByZero], flags=[], Emin=-99, Emax=99, capitals=0, clamp=1)
print(repr(c2), c2.divide(D(2), D(3)), c2.add(1, 2), c2.multiply(D("1.5"), 2), c2.power(2, 10), c2.sqrt(2), c2.create_decimal("3.14159265"), c2.create_decimal_from_float(0.1))
print(c2.to_sci_string(D("1E+10")), c2.to_eng_string(D("1E+10")), c2.create_decimal("1e100"), repr(c2))
show(lambda: c2.divide(1, 0))
print(repr(c2.flags), list(c2.traps.values()))
c2.clear_flags()
c2.clear_traps()
print(c2.divide(1, 0), c2.flags[DivisionByZero], len(c2.flags), DivisionByZero in c2.flags, c2.copy().prec)
setcontext(ExtendedContext)
print(getcontext() is ExtendedContext, getcontext().prec)
setcontext(c)
c.traps[Inexact] = True
show(lambda: D(1) / 3)
c.traps[Inexact] = False
c.traps[FloatOperation] = True
show(lambda: D(0.5))
show(lambda: D(1) < 0.5)
print(D(1) == 0.5)
c.traps[FloatOperation] = False
c.clear_flags()
print(D(1) / 3, c.flags[Inexact], c.flags[Rounded], c.flags[DivisionByZero])
for f in [lambda: setattr(c, "prec", 0), lambda: setattr(c, "prec", "x"), lambda: setattr(c, "rounding", "BAD"), lambda: setattr(c, "Emax", -1), lambda: setattr(c, "capitals", 3),
          lambda: setattr(c, "clamp", 2), lambda: localcontext(nope=1), lambda: c.traps.__setitem__("x", 1), lambda: c.flags["x"], lambda: Context(prec=0), lambda: setattr(c, "flags", {})]:
    show(f)
for cls in [DecimalException, Clamped, InvalidOperation, ConversionSyntax, DivisionByZero, DivisionImpossible, DivisionUndefined, Inexact, InvalidContext, Rounded, Subnormal, Overflow, Underflow, FloatOperation]:
    print(cls.__name__, [b.__name__ for b in cls.__bases__])
print(issubclass(DivisionByZero, ZeroDivisionError), issubclass(FloatOperation, TypeError), issubclass(DecimalException, ArithmeticError))
print(DecimalTuple(0, (1,), 0), D("1.5").as_tuple().digits, ROUND_HALF_EVEN, decimal.HAVE_THREADS, decimal.HAVE_CONTEXTVAR)
c.prec = 9
c.Emax = 9
c.Emin = -9
show(lambda: D("9e9") * 100)
print(c.flags[Overflow])
c.traps[Overflow] = False
print(D("9e9") * 100, D("1e-9") / 1000, D("1e-15") / 1000)
c.traps[Underflow] = True
show(lambda: D("1e-9") / D("1e9"))
# gc stress: leave out (663 s under GC stress, eight programs at once on the AMD computer, 2026-11-29: Decimal's arithmetic in Python classes; picked for the round once the lib folder had the exception groups' and async contextlib's programs)
