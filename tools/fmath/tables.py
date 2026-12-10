#!/usr/bin/env python3
# Makes src/fmath_tables.inc: the constants and tables of WinterWolf's own math functions
# (src/fmath.cpp), each worked out exactly here (Python's decimal and integers) and written as
# hexadecimal doubles, a value too fine for one double as two: its double and what is left.
#
#   python3 tools/fmath/tables.py > src/fmath_tables.inc
#
# Nothing here comes from another math library: pi by Machin's formula, logarithms and powers
# by decimal's own ln and exp (correctly rounded at the precision set), arctangents by their
# series.
import math
from decimal import Decimal, getcontext, localcontext
from fractions import Fraction
from math import factorial

getcontext().prec = 480


def atan_series(x):
    """atan(x) for |x| <= 1/2 by its series, to the context's precision."""
    x = Decimal(x)
    total, power, n, x2 = Decimal(0), x, 1, x * x
    eps = Decimal(10) ** -(getcontext().prec + 5)
    while abs(power) / n > eps:
        total += power / n if n % 4 == 1 else -power / n
        power *= x2
        n += 2
    return total


def atan(x):
    """atan(x) for 0 <= x <= 1: halved twice (atan x = 2 atan(x / (1 + sqrt(1 + x^2)))) first."""
    x = Decimal(x)
    halvings = 0
    while x > Decimal("0.25"):
        x = x / (1 + (1 + x * x).sqrt())
        halvings += 1
    return atan_series(x) * (2 ** halvings)


PI = 16 * atan_series(Decimal(1) / 5) - 4 * atan_series(Decimal(1) / 239)
LN2 = Decimal(2).ln()
LN10 = Decimal(10).ln()


def hexd(v):
    return float(v).hex() if not isinstance(v, float) else v.hex()


def dd(v):
    """A value as two doubles: its nearest double and the nearest double to what is left."""
    hi = float(v)
    lo = float(Decimal(v) - Decimal(hi))
    return hi, lo


def ddtext(v):
    hi, lo = dd(v)
    return "{%s, %s}" % (hi.hex(), lo.hex())


def rounded_bits(v, scale):
    """v rounded to a multiple of 2^-scale, exactly: the leading part of a split constant."""
    return Fraction(int((Decimal(v) * (Decimal(2) ** scale)).to_integral_value()), 2 ** scale)


def frac_to_decimal(f):
    return Decimal(f.numerator) / Decimal(f.denominator)


def bernoulli(n):
    """B(0) .. B(n) as fractions (Akiyama and Tanigawa's way; B(1) is +1/2 here, unused)."""
    a = [Fraction(0)] * (n + 1)
    out = []
    for m in range(n + 1):
        a[m] = Fraction(1, m + 1)
        for j in range(m, 0, -1):
            a[j - 1] = j * (a[j - 1] - a[j])
        out.append(a[0])
    return out


B = bernoulli(120)


def euler_gamma():
    """Euler's gamma by Euler and Maclaurin: H(N) - ln N - 1/2N + the sum of B(2j) / (2j N^2j)."""
    n = 1000
    total = sum(Decimal(1) / k for k in range(1, n + 1)) - Decimal(n).ln() - Decimal(1) / (2 * n)
    for j in range(1, 60):
        total += frac_to_decimal(B[2 * j]) / (2 * j * Decimal(n) ** (2 * j))
    return total


def zeta(s):
    """zeta(s) for a whole s >= 2 by Euler and Maclaurin: the sum to N - 1, then the rest's
    integral, half its first term and the Bernoulli terms."""
    n = 100
    total = sum(Decimal(1) / Decimal(k) ** s for k in range(1, n))
    total += Decimal(n) ** (1 - s) / (s - 1) + Decimal(1) / (2 * Decimal(n) ** s)
    rising = Fraction(s)  # s (s + 1) ... (s + 2j - 2)
    for j in range(1, 60):
        total += frac_to_decimal(B[2 * j] / factorial(2 * j) * rising) / Decimal(n) ** (s + 2 * j - 1)
        rising *= (s + 2 * j - 1) * (s + 2 * j)
    return total


def gamma_dec(x):
    """Gamma(x) for x > 0, to some 2^-290 of it: Gamma(z) / x (x + 1) ... (z - 1), z = x + n >= 60,
    ln Gamma(z) by Stirling's series to its 40th term (under 10^-89 there)."""
    with localcontext() as c:
        c.prec = 140
        z, product = Decimal(x), Decimal(1)
        while z < 60:
            product *= z
            z += 1
        lg = (z - Decimal("0.5")) * z.ln() - z + (2 * PI).ln() / 2
        for k in range(1, 41):
            lg += frac_to_decimal(B[2 * k]) / (2 * k * (2 * k - 1) * z ** (2 * k - 1))
        return lg.exp() / product


def solve(a, b):
    """a v = b by Gauss's elimination with the largest pivot (decimal)."""
    n = len(b)
    m = [row[:] + [b[i]] for i, row in enumerate(a)]
    for col in range(n):
        p = max(range(col, n), key=lambda r: abs(m[r][col]))
        m[col], m[p] = m[p], m[col]
        for r in range(col + 1, n):
            f = m[r][col] / m[col][col]
            for k in range(col, n + 1):
                m[r][k] -= f * m[col][k]
    v = [Decimal(0)] * n
    for r in range(n - 1, -1, -1):
        v[r] = (m[r][n] - sum(m[r][k] * v[k] for k in range(r + 1, n))) / m[r][r]
    return v


GAMMA_PIECES, GAMMA_DEGREE, GAMMA_BASES = 16, 11, (1, 6, 11, 16, 21, 26)


def gamma_pieces(base):
    """Gamma(base + t) for t in [0, 1] in 16 pieces, each a polynomial of degree 11 in u = t - c,
    c the piece's middle, through Gamma at 12 Chebyshev points of the piece. Checked here: within
    2^-66 of Gamma at 64 points a piece, its first four coefficients in two doubles and the
    others in one, as fmath.cpp uses them."""
    out = []
    with localcontext() as ctx:
        ctx.prec = 140
        n = GAMMA_DEGREE + 1
        h = Decimal(1) / (2 * GAMMA_PIECES)
        nodes = [(PI * (2 * j + 1) / (2 * n)) for j in range(n)]
        cosines = []
        for t in nodes:  # cos by its series, to the context's precision
            term, total, k = Decimal(1), Decimal(1), 0
            while abs(term) > Decimal(10) ** -150:
                k += 2
                term *= -t * t / (k * (k - 1))
                total += term
            cosines.append(total)
        worst = Decimal(0)
        for i in range(GAMMA_PIECES):
            c = (Decimal(i) + Decimal("0.5")) / GAMMA_PIECES
            vs = cosines  # v = u / h in [-1, 1]
            values = [gamma_dec(base + c + h * v) for v in vs]
            b = solve([[v ** k for k in range(n)] for v in vs], values)
            coeffs = [b[k] / h ** k for k in range(n)]
            pairs = [dd(a) if k <= 3 else (float(a), 0.0) for k, a in enumerate(coeffs)]
            for j in range(64):
                u = h * (2 * Decimal(j) / 63 - 1)
                p = sum((Decimal(hi) + Decimal(lo)) * u ** k for k, (hi, lo) in enumerate(pairs))
                g = gamma_dec(base + c + u)
                worst = max(worst, abs((p - g) / g))
            out.append(pairs)
        assert worst < Decimal(2) ** -66, worst
    return out, worst


def main():
    out = []
    w = out.append
    w("// Made by tools/fmath/tables.py: do not edit; run it again instead.")
    w("// Constants and tables of src/fmath.cpp, exact to the last bit given.")
    w("")

    # ---- pi ----
    PIO2 = PI / 2
    w("static constexpr DD kPi = %s;" % ddtext(PI))
    w("static constexpr DD kPiOver2 = %s;" % ddtext(PIO2))
    w("static constexpr DD kPiOver4 = %s;" % ddtext(PI / 4))
    # pi/2 in four parts, the first three of 33 bits at most: n times each of them exact for n < 2^20.
    p1 = rounded_bits(PIO2, 32)
    rest = PIO2 - frac_to_decimal(p1)
    p2 = rounded_bits(rest, 65)
    rest -= frac_to_decimal(p2)
    p3 = rounded_bits(rest, 98)
    rest -= frac_to_decimal(p3)
    p4 = float(rest)
    for name, part in (("kPio2Part1", p1), ("kPio2Part2", p2), ("kPio2Part3", p3)):
        assert part.numerator.bit_length() <= 33, name
        w("static constexpr double %s = %s;" % (name, float(part).hex()))
        assert Fraction(float(part)) == part
    w("static constexpr double kPio2Part4 = %s;" % p4.hex())
    w("static constexpr double kTwoOverPi = %s;" % float(2 / PI).hex())

    # 2/pi's bits after the point, 32 at a time, for reducing large arguments (Payne and Hanek).
    CHUNKS = 48
    two_over_pi = Decimal(2) / PI
    bits = int((two_over_pi * (Decimal(2) ** (32 * CHUNKS))).to_integral_value(rounding="ROUND_FLOOR"))
    chunks = [(bits >> (32 * (CHUNKS - 1 - i))) & 0xFFFFFFFF for i in range(CHUNKS)]
    w("static constexpr int kTwoOverPiChunks = %d;" % CHUNKS)
    w("static constexpr uint32_t kTwoOverPiBits[kTwoOverPiChunks] = {")
    for i in range(0, CHUNKS, 6):
        w("    " + ", ".join("0x%08X" % c for c in chunks[i:i + 6]) + ",")
    w("};")
    w("")

    # ---- ln 2, ln 10 ----
    w("static constexpr DD kLn2 = %s;" % ddtext(LN2))
    w("static constexpr DD kLn10 = %s;" % ddtext(LN10))
    w("static constexpr DD kInvLn2 = %s;" % ddtext(1 / LN2))
    w("static constexpr DD kInvLn10 = %s;" % ddtext(1 / LN10))
    # ln2/64 in three parts, the first two of 32 bits: n times each exact for |n| < 2^21.
    step = LN2 / 64
    l1 = rounded_bits(step, 38)
    rest = step - frac_to_decimal(l1)
    l2 = rounded_bits(rest, 70)
    rest -= frac_to_decimal(l2)
    for name, part in (("kLn2Over64Part1", l1), ("kLn2Over64Part2", l2)):
        assert part.numerator.bit_length() <= 32, name
        w("static constexpr double %s = %s;" % (name, float(part).hex()))
        assert Fraction(float(part)) == part
    w("static constexpr double kLn2Over64Part3 = %s;" % float(rest).hex())
    w("static constexpr double kSixtyFourOverLn2 = %s;" % float(64 / LN2).hex())
    w("")

    # ---- 2^(j/64) ----
    w("// 2^(j/64), j = 0 .. 63.")
    w("static constexpr DD kExp2Table[64] = {")
    for j in range(64):
        w("    %s," % ddtext((LN2 * j / 64).exp()))
    w("};")
    w("")

    # ---- ln(1 + j/128) ----
    w("// ln(1 + j/128), j = 0 .. 128.")
    w("static constexpr DD kLogTable[129] = {")
    for j in range(129):
        w("    %s," % ddtext((1 + Decimal(j) / 128).ln()))
    w("};")
    w("")

    # ---- 1 / (1 + j/128) ----
    w("// 1 / (1 + j/128), j = 0 .. 128.")
    w("static constexpr DD kLogInverseTable[129] = {")
    for j in range(129):
        w("    %s," % ddtext(Decimal(128) / (128 + j)))
    w("};")
    w("")

    # ---- atan(j/64) ----
    w("// atan(j/64), j = 0 .. 64.")
    w("static constexpr DD kAtanTable[65] = {")
    for j in range(65):
        w("    %s," % ddtext(atan(Decimal(j) / 64)))
    w("};")
    w("")

    # ---- 1/n! ----
    w("static constexpr DD kMinusOneSixth = %s;" % ddtext(Decimal(-1) / 6))
    w("static constexpr DD kOneTwentyFourth = %s;" % ddtext(Decimal(1) / 24))
    w("// 1/n!, n = 0 .. 24, each its nearest double.")
    w("static constexpr double kInvFactorial[25] = {")
    for n in range(25):
        w("    %s," % float(Fraction(1, factorial(n))).hex())
    w("};")
    w("// 1/n!, n = 0 .. 6, in two doubles: e^r's series where its terms need more than one.")
    w("static constexpr DD kInvFactorialDD[7] = {")
    for n in range(7):
        w("    %s," % ddtext(Decimal(1) / factorial(n)))
    w("};")
    w("")

    # ---- Gamma ----
    pi = PI
    euler = euler_gamma()
    w("// For gamma and ln gamma: ln(2 pi) / 2, ln pi, Euler's gamma and 1 less it.")
    w("static constexpr DD kHalfLn2Pi = %s;" % ddtext((2 * pi).ln() / 2))
    w("static constexpr DD kLnPi = %s;" % ddtext(pi.ln()))
    w("static constexpr DD kEulerGamma = %s;" % ddtext(euler))
    w("static constexpr DD kOneLessEulerGamma = %s;" % ddtext(1 - euler))
    w("// B(2k) / (2k (2k - 1)), k = 1 .. 14, B the Bernoulli numbers: Stirling's series for ln gamma.")
    w("static constexpr DD kStirling[14] = {")
    for k in range(1, 15):
        b = B[2 * k]
        w("    %s," % ddtext(Decimal(b.numerator) / Decimal(b.denominator) / (2 * k * (2 * k - 1))))
    w("};")
    w("// zeta(k) / k and (zeta(k) - 1) / k, k = 2 .. 29, for ln gamma's series near 1 and 2.")
    w("static constexpr double kZetaOverK[28] = {")
    for k in range(2, 30):
        w("    %s," % hexd(zeta(k) / k))
    w("};")
    w("static constexpr double kZetaLessOneOverK[28] = {")
    for k in range(2, 30):
        w("    %s," % hexd((zeta(k) - 1) / k))
    w("};")
    tables = [gamma_pieces(b) for b in GAMMA_BASES]
    worst = max(t[1] for t in tables)
    w("// Gamma(b + t) for b = %s and t in [0, 1], each in %d pieces: piece i, for t from i/%d to" % (", ".join(map(str, GAMMA_BASES)), GAMMA_PIECES, GAMMA_PIECES))
    w("// (i + 1)/%d, the coefficients of a polynomial in u = t - (i + 1/2)/%d (the first four in two" % (GAMMA_PIECES, GAMMA_PIECES))
    w("// doubles, the others' .lo 0), within 2^%.1f of it (checked at 64 points a piece)." % float(math.log2(worst)))
    w("static constexpr DD kGammaPieces[%d][%d][%d] = {" % (len(GAMMA_BASES), GAMMA_PIECES, GAMMA_DEGREE + 1))
    for pieces, _ in tables:
        w("    {")
        for pairs in pieces:
            w("        {" + ", ".join("{%s, %s}" % (hi.hex(), lo.hex()) for hi, lo in pairs) + "},")
        w("    },")
    w("};")
    w("// sin(pi j/64) and cos(pi j/64), j = 0 .. 16, for sin(pi x).")
    sines, cosines = [], []
    for j in range(17):
        a = PI * j / 64
        term, s, c, k = a, a, Decimal(1), 1
        cterm = Decimal(1)
        while abs(term) > Decimal(10) ** -200 or abs(cterm) > Decimal(10) ** -200:
            cterm *= -a * a / ((2 * k - 1) * (2 * k))
            term *= -a * a / ((2 * k) * (2 * k + 1))
            s += term
            c += cterm
            k += 1
        sines.append(s)
        cosines.append(c)
    w("static constexpr DD kSinPiTable[17] = {")
    for v in sines:
        w("    %s," % ddtext(v))
    w("};")
    w("static constexpr DD kCosPiTable[17] = {")
    for v in cosines:
        w("    %s," % ddtext(v))
    w("};")

    print("\n".join(out))


if __name__ == "__main__":
    main()
