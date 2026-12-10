# Decimal from text, and back to text both ways (to_sci_string's str() and to_eng_string), against
# the decimal module's answers.
import random, sys
from decimal import Decimal, Context, getcontext
getcontext().traps[__import__("decimal").InvalidOperation] = False

TEXTS = ["1", "-1", "+1", "1.", ".5", "-.5", "1.e5", "1e", "e5", ".", "-", "+", "", " 1 ", "\t2\n", "1 2", "1_000", "1__000", "_1", "1_",
         "1._5", "1_.5", "1e1_0", "0x10", "1e+", "1e-", "1E+999999999999999999999", "1e-999999999999999999999", "Inf", "-inf", "INFINITY",
         "infinit", "Infinityx", "nan", "-NaN", "NaN123", "NaN0123", "nan1_2", "sNaN", "-snan45", "snan-1", "NaN.1", "qNaN", "١٢٣", "1.5e٣",
         "\u00a01\u00a0", "\u20031", "00012.3400", "-0", "-0.0e-3", "0e5", "1e0005", "+.0", "１２", "1e+1", "1E-1", "1.0.0", "--1", "1 e5"]
for t in TEXTS:
    d = Decimal(t)
    print(repr(t), repr(d), d.to_eng_string())
rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 1)
for i in range(600):
    digits = "".join(rng.choice("0123456789") for _ in range(rng.randint(1, 9)))
    if rng.random() < 0.2: digits = "0" * rng.randint(1, 3)
    d = Decimal(f"{rng.choice(['', '-'])}{digits}E{rng.randint(-14, 14)}")
    c = Context(capitals=rng.choice([0, 1]))
    print(i, repr(d), str(d), d.to_eng_string(), c.to_sci_string(d), c.to_eng_string(d))
for x in [0.1, -2.5, 5.0, 1e300, -1e-300, 5e-324, 2.0 ** 60, float("inf"), float("-inf"), -0.0, 0.0, 1 / 3, 123456789.125]:
    print(repr(x), repr(Decimal(x)), repr(Decimal.from_float(x)))
