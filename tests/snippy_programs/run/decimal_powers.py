# power, exp, ln and log10 against the decimal module's answers: whole powers by squaring (their
# underflow to zero, the shortcut far out of range), powers that are not whole, and the
# logarithms and exp at precisions up to 120.
import decimal, random, sys
from decimal import Decimal, Context

seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
rng = random.Random(seed)
ROUNDINGS = [decimal.ROUND_UP, decimal.ROUND_DOWN, decimal.ROUND_CEILING, decimal.ROUND_FLOOR, decimal.ROUND_HALF_UP,
             decimal.ROUND_HALF_DOWN, decimal.ROUND_HALF_EVEN, decimal.ROUND_05UP]
SIGNALS = [decimal.Clamped, decimal.DivisionByZero, decimal.Inexact, decimal.InvalidOperation, decimal.Overflow,
           decimal.Rounded, decimal.Subnormal, decimal.Underflow]

def number(most=6):
    digits = "".join(rng.choice("0123456789") for _ in range(rng.randint(1, most))).lstrip("0") or "1"
    return Decimal(f"{rng.choice(['', '', '-'])}{digits}E{rng.randint(-8, 4)}")

def context(rounding=None):
    prec = rng.choice([1, 2, 3, 5, 9, 16, 28, 40])
    emax = rng.choice([9, 20, 99, 999])
    return Context(prec=prec, rounding=rounding or rng.choice(ROUNDINGS), Emin=-rng.choice([9, 20, 99, 999]), Emax=emax,
                   clamp=rng.choice([0, 1]), traps=[])

def show(c, text, f):
    try:
        r = f()
    except Exception as e:
        print(text, type(e).__name__)
        return
    print(text, repr(r), ",".join(s.__name__ for s in SIGNALS if c.flags[s]))

for i in range(400):
    c = context()
    x = rng.choice([number(), Decimal(rng.choice(["2", "3", "7.3", "10", "0.3", "1.000", "-3", "0.999", "1.01", "-0.7"]))])
    n = Decimal(rng.choice([1, -1]) * rng.choice([1, 2, 3, 5, 9, 10, 17, 40, 99, 120, 500, 1000, 12345]))
    if rng.random() < 0.2:
        n = Decimal(f"{n}E{rng.randint(-1, 2)}").quantize(Decimal(1)) if abs(n) < 1000 else n
    show(c, f"{i} p={c.prec} {c.rounding[6:]} E={c.Emin},{c.Emax} cl={c.clamp} whole {x} ** {n}", lambda: c.power(x, n))

for i in range(300):
    c = context()
    x = abs(number()) or Decimal(2)
    y = Decimal(f"{rng.choice(['', '-'])}{rng.randint(1, 99999)}E-{rng.randint(1, 4)}")
    if y == y.to_integral_value():
        y += Decimal("0.37")
    show(c, f"{i} p={c.prec} {c.rounding[6:]} E={c.Emin},{c.Emax} cl={c.clamp} not whole {x} ** {y}", lambda: c.power(x, y))

for x, y in [("4", "0.5"), ("0.25", "-0.5"), ("1E+4", "0.5"), ("32", "0.2"), ("1", "0.5"), ("1.0", "-2.5"),
             ("1E-8", "0.5"), ("1024", "0.1"), ("9", "1.5"), ("1", "Infinity"), ("1.0", "-Infinity"), ("8", "0.333")]:
    for prec in [3, 9, 28]:
        c = Context(prec=prec, Emin=-5, Emax=5, traps=[])
        show(c, f"exact p={prec} {x} ** {y}", lambda: c.power(Decimal(x), Decimal(y)))

for i in range(300):
    c = context(decimal.ROUND_HALF_EVEN)
    c.prec = rng.choice([1, 3, 9, 16, 28, 50, 120])
    x = abs(number(12))
    if rng.random() < 0.2:
        x = Decimal(1) + Decimal(f"{rng.choice(['', '-'])}1E-{rng.randint(3, 40)}")
    f = rng.choice(["exp", "ln", "log10"])
    if f == "exp":
        x = x.copy_sign(Decimal(rng.choice([1, -1])))
        if x.adjusted() > 3: x = x.scaleb(-x.adjusted())
    show(c, f"{i} p={c.prec} E={c.Emin},{c.Emax} cl={c.clamp} {f}({x})", lambda: getattr(c, f)(x))
