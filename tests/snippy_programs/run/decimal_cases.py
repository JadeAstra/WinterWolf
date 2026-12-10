# decimal over random operands and contexts, checked against CPython: every operation of a
# Context, with each of the eight roundings, precisions from 1 to 34, exponent limits small enough
# for subnormal results and overflow, clamp, and the flags each raises; the conversions, the text
# forms and format specs, comparisons and hashes; and the trapped signals' exceptions.
import decimal
import random
import sys
from decimal import Decimal, Context

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 3)
ROUNDINGS = [decimal.ROUND_UP, decimal.ROUND_DOWN, decimal.ROUND_CEILING, decimal.ROUND_FLOOR, decimal.ROUND_HALF_UP,
             decimal.ROUND_HALF_DOWN, decimal.ROUND_HALF_EVEN, decimal.ROUND_05UP]
SIGNALS = [decimal.Clamped, decimal.DivisionByZero, decimal.Inexact, decimal.InvalidOperation, decimal.Overflow,
           decimal.Rounded, decimal.Subnormal, decimal.Underflow, decimal.FloatOperation]

def digits(lo, hi):
    n = rng.randint(lo, hi)
    s = "".join(rng.choice("0123456789") for _ in range(n))
    if rng.random() < 0.3 and n > 1:
        # Runs of nines and zeros and fives, where rounding carries and ties are.
        s = s[: rng.randint(0, n - 1)]
        s += rng.choice("905") * (n - len(s))
    return s or "0"

def operand(small=False):
    k = rng.random()
    sign = rng.choice(["", "-"])
    if k < 0.04:
        return Decimal(sign + "Infinity")
    if k < 0.06:
        return Decimal(sign + "NaN" + rng.choice(["", "1", "123", "000045"]))
    if k < 0.07:
        return Decimal(sign + "sNaN" + rng.choice(["", "7", "98765432109876543210987654321098765432"]))
    if k < 0.14:
        return Decimal(sign + "0E" + str(rng.randint(-40, 40)))
    if small:
        return Decimal(sign + digits(1, 3) + "E" + str(rng.randint(-3, 2)))
    return Decimal(sign + digits(1, rng.choice([3, 8, 20, 40])) + "E" + str(rng.randint(-45, 45)))

def context():
    prec = rng.choice([1, 2, 3, 5, 9, 16, 28, 34])
    emax = rng.choice([9, 20, 50, 999999])
    emin = rng.choice([-9, -20, -50, -999999])
    return Context(prec=prec, rounding=rng.choice(ROUNDINGS), Emin=emin, Emax=emax, clamp=rng.choice([0, 0, 1]), traps=[])

def flags(c):
    return ",".join(s.__name__ for s in SIGNALS if c.flags[s])

def show(c, name, f):
    try:
        r = f()
    except Exception as e:
        r = type(e).__name__ + ": " + str(e)
    print(name, repr(r) if not isinstance(r, tuple) else tuple(map(repr, r)), flags(c))

UNARY = ["abs", "minus", "plus", "sqrt", "exp", "ln", "log10", "logb", "next_minus", "next_plus", "normalize",
         "to_integral_exact", "to_integral_value", "number_class", "to_sci_string", "to_eng_string", "is_normal",
         "is_subnormal", "copy_abs", "copy_negate", "canonical", "is_canonical"]
BINARY = ["add", "subtract", "multiply", "divide", "divide_int", "remainder", "remainder_near", "divmod", "compare",
          "compare_signal", "compare_total", "compare_total_mag", "max", "min", "max_mag", "min_mag", "quantize",
          "same_quantum", "next_toward", "copy_sign"]

print("-- operations")
for trial in range(1500):
    c = context()
    a = operand()
    b = operand()
    name = rng.choice(UNARY + BINARY + BINARY + ["power", "scaleb", "rotate", "shift", "fma", "logical", "powmod", "create"])
    head = f"{trial} p={c.prec} {c.rounding[6:]} E={c.Emin},{c.Emax} cl={c.clamp}"
    if name in UNARY:
        if name in ("exp", "ln", "log10") and a.is_finite() and a.adjusted() > 6:
            a = a.scaleb(-a.adjusted())
        show(c, f"{head} {name}({a})", lambda: getattr(c, name)(a))
    elif name in BINARY:
        if name == "quantize" and b.is_finite():
            b = Decimal((0, (1,), rng.randint(-30, 30)))
        show(c, f"{head} {name}({a}, {b})", lambda: getattr(c, name)(a, b))
    elif name == "power":
        if rng.random() < 0.5:
            b = Decimal(rng.randint(-12, 12)) if rng.random() < 0.6 else Decimal(rng.choice(["0.5", "-0.5", "1.5", "2.25", "0.1", "-3.7"]))
        if a.is_finite() and a.adjusted() > 8:
            a = a.scaleb(-a.adjusted())
        if b.is_finite() and b.adjusted() > 3:
            b = b.scaleb(-b.adjusted())
        show(c, f"{head} power({a}, {b})", lambda: c.power(a, b))
    elif name in ("scaleb", "rotate", "shift"):
        b = Decimal(rng.randint(-40, 40)) if rng.random() < 0.85 else b
        show(c, f"{head} {name}({a}, {b})", lambda: getattr(c, name)(a, b))
    elif name == "fma":
        x = operand()
        show(c, f"{head} fma({a}, {b}, {x})", lambda: c.fma(a, b, x))
    elif name == "logical":
        x = Decimal("".join(rng.choice("01") for _ in range(rng.randint(1, c.prec))))
        y = Decimal("".join(rng.choice("01") for _ in range(rng.randint(1, c.prec)))) if rng.random() < 0.9 else b
        op = rng.choice(["logical_and", "logical_or", "logical_xor"])
        show(c, f"{head} {op}({x}, {y})", lambda: getattr(c, op)(x, y))
        show(c, f"{head} logical_invert({x})", lambda: c.logical_invert(x))
    elif name == "powmod":
        x, y, m = Decimal(rng.randint(-10**6, 10**6)), Decimal(rng.randint(0, 50)), Decimal(rng.randint(-1000, 1000))
        show(c, f"{head} power({x}, {y}, {m})", lambda: c.power(x, y, m))
    else:
        text = rng.choice(["", "-", "+"]) + digits(1, 45) + rng.choice(["", "." + digits(1, 10)]) + rng.choice(["", "e" + str(rng.randint(-60, 60))])
        show(c, f"{head} create_decimal({text!r})", lambda: c.create_decimal(text))

print("-- text and formats")
for trial in range(400):
    a = operand()
    spec = rng.choice(["", "f", ".3f", ".0f", "e", ".2e", "E", "g", ".3g", "G", "%", ".1%", ",", ",.2f", "_.3f", ">20.4", "<15", "^12.3e",
                       "+.5", " .2f", "010.3f", "z.2f", "#.0f", "n", ".10n", "-^30,.6f", "08,.1f"])
    try:
        r = format(a, spec)
    except Exception as e:
        r = type(e).__name__
    print(repr(a), str(a), a.to_eng_string(), repr(spec), repr(r))

print("-- conversions and comparisons")
for trial in range(400):
    a = operand()
    b = operand()
    out = [repr(a)]
    for f in (lambda: int(a), lambda: float(a), lambda: a.as_integer_ratio(), lambda: a.as_tuple(), lambda: round(a), lambda: round(a, 2),
              lambda: round(a, -3), lambda: hash(a) if not a.is_nan() else "nan", lambda: a == b, lambda: a < b, lambda: a <= b, lambda: a == float(b) if b.is_finite() else None,
              lambda: a.compare(b), lambda: a.adjusted(), lambda: bool(a), lambda: a.is_signed(), lambda: a.number_class()):
        try:
            out.append(repr(f()))
        except Exception as e:
            out.append(type(e).__name__)
    print(" ".join(out))
for trial in range(100):
    x = rng.choice([0.1, -2.5, 1e300, 5e-324, float("inf"), float("-inf"), 123456789.123, rng.random() * 10 ** rng.randint(-20, 20)])
    c = context()
    show(c, f"from_float({x!r}) p={c.prec} {c.rounding[6:]}", lambda: (Decimal.from_float(x), c.create_decimal_from_float(x)))

print("-- traps")
for trial in range(150):
    c = context()
    c.traps[rng.choice(SIGNALS[:8])] = True
    if rng.random() < 0.5:
        c.traps[rng.choice(SIGNALS[:8])] = True
    a = operand()
    b = operand()
    name = rng.choice(["add", "multiply", "divide", "sqrt", "ln", "quantize", "power", "divide_int"])
    try:
        r = getattr(c, name)(a) if name in ("sqrt", "ln") else getattr(c, name)(a, b)
        print(name, a, b, repr(r), flags(c))
    except decimal.DecimalException as e:
        print(name, a, b, "raised", type(e).__name__, sorted(k.__name__ for k in type(e).__mro__ if k.__module__ == "decimal"), flags(c))
