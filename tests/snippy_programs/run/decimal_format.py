# Decimal's format() against the decimal module's answers: random specs, written well or not,
# over numbers of every kind, in contexts of each rounding and with capitals or without.
import decimal, random, sys
from decimal import Decimal, localcontext

seed = int(sys.argv[1]) if len(sys.argv) > 1 else 1
rng = random.Random(seed)
ROUNDINGS = [decimal.ROUND_UP, decimal.ROUND_DOWN, decimal.ROUND_CEILING, decimal.ROUND_FLOOR, decimal.ROUND_HALF_UP,
             decimal.ROUND_HALF_DOWN, decimal.ROUND_HALF_EVEN, decimal.ROUND_05UP]

def number():
    kind = rng.random()
    if kind < 0.06:
        return Decimal(rng.choice(["Infinity", "-Infinity", "NaN", "-NaN", "NaN123", "-sNaN7", "sNaN"]))
    digits = "".join(rng.choice("0123456789") for _ in range(rng.randint(1, 12)))
    if kind < 0.2:
        digits = "0"
    return Decimal(f"{rng.choice(['', '-'])}{digits}E{rng.randint(-14, 10)}")

def part(choices, chance=0.3):
    return rng.choice(choices) if rng.random() < chance else ""

def spec():
    s = ""
    if rng.random() < 0.3:
        s += part(["*", "0", "x", "é", " ", "<"], 0.6) + rng.choice("<>=^")
    s += part("+- ")
    s += part(["z"], 0.15)
    s += part(["#"], 0.15)
    s += part(["0"], 0.25)
    s += part([str(rng.randint(0, 30))], 0.5)
    s += part([",", "_"], 0.25)
    if rng.random() < 0.5:
        s += "." + part([str(rng.randint(0, 12))], 0.85) + part([",", "_"], 0.15)
    s += part(list("eEfFgGn%"), 0.75)
    if rng.random() < 0.05:
        s = s[:rng.randint(0, len(s))] + rng.choice("xd,._0#z") + s[rng.randint(0, len(s)):]
    return s

for i in range(1500):
    x = number()
    s = spec()
    with localcontext() as c:
        c.rounding = rng.choice(ROUNDINGS)
        c.capitals = rng.choice([0, 1])
        try:
            out = repr(format(x, s))
        except Exception as e:
            out = f"{type(e).__name__}: {e}"
        print(i, c.rounding[6:], c.capitals, repr(x), repr(s), out)
