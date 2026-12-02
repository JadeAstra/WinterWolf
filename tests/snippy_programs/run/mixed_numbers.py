# An int and a float together in arithmetic and comparisons, as CPython gives them: the int made a
# float for +, -, * and / (the nearest, rounded once), compared exactly (2**53 + 1 is more than
# 2.0**53), and the rest of Python's rules on the way (a float's NaN and infinities, zero divisors,
# bool as an int, ints past 64 bits).
big = 2 ** 53
vals = [0, 1, -1, 3, 7, big - 1, big, big + 1, -big - 1, 2 ** 62, -(2 ** 63), 2 ** 63, 10 ** 20, True, False]
floats = [0.0, -0.0, 0.5, 1.0, -2.5, 3.0, 1e-300, 1e300, float(big), float(big) + 2, float("inf"), float("-inf"), float("nan"), 2.0 ** 63]
out = []
for i in vals:
    for f in floats:
        row = []
        for op in (lambda a, b: a + b, lambda a, b: a - b, lambda a, b: a * b, lambda a, b: a / b,
                   lambda a, b: a < b, lambda a, b: a <= b, lambda a, b: a > b, lambda a, b: a >= b, lambda a, b: a == b):
            for x, y in ((i, f), (f, i)):
                try:
                    row.append(repr(op(x, y)))
                except (ZeroDivisionError, OverflowError) as e:
                    row.append(type(e).__name__)
        out.append(" ".join(row))
for a in vals:
    for b in vals:
        try:
            out.append(repr(a / b))
        except ZeroDivisionError:
            out.append("ZeroDivisionError")
print(len(out))
for line in out:
    print(line)
