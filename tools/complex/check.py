#!/usr/bin/env python3
# Measures Complex's sixteen functions (src/std/complex.ww) two ways:
#
#   - against CPython's cmath, over every pair of awkward values (zeros of both signs, a
#     subnormal, values about 1, past exp's reach, infinities, NaN): the same exceptions, and
#     each part of each answer of the same kind (NaN, an infinity, a zero, a finite number, and
#     its sign). Both follow C11's Annex G; where it leaves a sign open, ww gives CPython's.
#   - against the true values, worked out here with Python's decimal (to over 100 digits, by
#     the functions' definitions and Kahan's identities), over those pairs and random ones: each
#     finite part's distance from the true value in ulps, ww's and, beside it, CPython's.
#
# Run in WSL with ww.exe from the Windows side (WSL runs it), or on Linux with ww:
#
#   python3 tools/complex/check.py <ww> [count per function] [seed]
#   python3 tools/complex/check.py --digests     (tests/complex_functions.ww's numbers)
import cmath
import math
import os
import random
import struct
import subprocess
import sys
import tempfile
from decimal import Decimal, localcontext

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "fmath"))
import check as fm  # noqa: E402  (sin, cos and atan to many digits, pi)

D = Decimal
PI = fm.PI_LONG
NAMES = ["sqrt", "exp", "log", "log10", "sin", "cos", "tan", "sinh", "cosh", "tanh", "asin", "acos", "atan",
         "asinh", "acosh", "atanh"]
INF, NAN = math.inf, math.nan
BASE = [0.0, 1e-310, 1e-200, 1e-8, 0.3, 0.5, 0.9, 1.0, 1.1, 2.0, 10.0, 100.0, 708.0, 710.0, 1e150, 1e300, 1.7e308]
GRID = BASE + [-x for x in BASE] + [INF, -INF, NAN]


def bits(x):
    return struct.unpack("<q", struct.pack("<d", x))[0]


def from_bits(b):
    return struct.unpack("<d", struct.pack("<q", b))[0]


def negative(x):
    return math.copysign(1.0, x) < 0


# ---- The true values. Each takes the parts as floats (their signs of zero read) and gives two
# Decimals; one past the reach of decimal (e^(1e300)) raises, and that case is left out. ----

def d_exp(x):
    return x.exp()


def d_sinh(x):
    if abs(x) < D("1e-12"):
        return x + x ** 3 / 6 + x ** 5 / 120
    return (x.exp() - (-x).exp()) / 2


def d_cosh(x):
    return (x.exp() + (-x).exp()) / 2


def d_atan2(y, x):
    """atan2 for y >= 0 (0 taken as +0) and x of either sign (0 taken as +0)."""
    if y == 0:
        return D(0) if x >= 0 else +PI
    return fm.t_atan2(y, x)


def d_asinh(v):
    if v < 0:
        return -d_asinh(-v)
    if v < D("1e-30"):
        return v - v ** 3 / 6
    return (v + (v * v + 1).sqrt()).ln()


def d_csqrt(a, b, below):
    """The principal square root of a + b i, b >= 0 its size, below whether its sign is -."""
    m = (a * a + b * b).sqrt()
    t = ((abs(a) + m) / 2).sqrt()
    if t == 0:
        return D(0), D(0)
    u = b / (2 * t)
    re, im = (t, u) if a >= 0 else (u, t)
    return re, -im if below else im


def t_sqrt(x, y):
    return d_csqrt(D(x), abs(D(y)), negative(y))


def t_exp(x, y):
    e = d_exp(D(x))
    return e * fm.t_cos(D(y)), e * fm.t_sin(D(y))


def t_log(x, y):
    X, Y = D(x), D(y)
    if Y == 0:
        im = D(0) if x > 0 or (x == 0 and not negative(x)) else +PI
    else:
        im = fm.t_atan2(abs(Y), X)
    return (X * X + Y * Y).ln() / 2, -im if negative(y) else im


def t_log10(x, y):
    re, im = t_log(x, y)
    ln10 = D(10).ln()
    return re / ln10, im / ln10


def t_sinh(x, y):
    X, Y = D(x), D(y)
    return d_sinh(X) * fm.t_cos(Y), d_cosh(X) * fm.t_sin(Y)


def t_cosh(x, y):
    X, Y = D(x), D(y)
    return d_cosh(X) * fm.t_cos(Y), d_sinh(X) * fm.t_sin(Y)


def t_tanh(x, y):
    X, Y = abs(D(x)), D(y)
    if X > 40:
        # (1 - w e^-2iy) / (1 + w e^-2iy), w = e^-2x.
        w = (-2 * X).exp()
        c, s = fm.t_cos(2 * Y), fm.t_sin(2 * Y)
        nr, ni, dr, di = 1 - w * c, w * s, 1 + w * c, -w * s
        n = dr * dr + di * di
        re, im = (nr * dr + ni * di) / n, (ni * dr - nr * di) / n
    else:
        den = d_cosh(2 * X) + fm.t_cos(2 * Y)
        re, im = d_sinh(2 * X) / den, fm.t_sin(2 * Y) / den
    return -re if negative(x) else re, im


def t_asinh(x, y):
    # ln(z + sqrt(z^2 + 1)) for both parts 0 or more; asinh is odd and conj(asinh z) = asinh(conj z).
    X, Y = abs(D(x)), abs(D(y))
    sr, si = d_csqrt(X * X - Y * Y + 1, 2 * X * Y, False)
    a, b = X + sr, Y + si
    re, im = (a * a + b * b).ln() / 2, d_atan2(b, a)
    return -re if negative(x) else re, -im if negative(y) else im


def t_acos(x, y):
    # Kahan's identities, for y of + sign; conj(acos z) = acos(conj z).
    X, Y = D(x), abs(D(y))
    ar, ai = d_csqrt(1 - X, Y, True)    # sqrt(1 - z)
    br, bi = d_csqrt(1 + X, Y, False)   # sqrt(1 + z)
    re = 2 * d_atan2(ar, br)
    im = d_asinh(br * ai - bi * ar)
    return re, -im if negative(y) else im


def t_acosh(x, y):
    X, Y = D(x), abs(D(y))
    ar, ai = d_csqrt(X - 1, Y, False)   # sqrt(z - 1)
    br, bi = d_csqrt(X + 1, Y, False)   # sqrt(z + 1)
    re = d_asinh(ar * br + ai * bi)
    im = 2 * d_atan2(ai, br)
    return re, -im if negative(y) else im


def t_atanh(x, y):
    X, Y = abs(D(x)), abs(D(y))
    re = ((((1 + X) ** 2 + Y * Y) / ((1 - X) ** 2 + Y * Y)).ln()) / 4
    g = 1 - X * X - Y * Y
    im = (d_atan2(2 * Y, g) if Y != 0 or g != 0 else D(0)) / 2
    return -re if negative(x) else re, -im if negative(y) else im


def rotated(f):
    """f'(z) = -i g(iz): sin from sinh, tan from tanh, asin from asinh, atan from atanh."""
    def h(x, y):
        a, b = f(-y, x)
        return b, -a
    return h


TRUE = {"sqrt": t_sqrt, "exp": t_exp, "log": t_log, "log10": t_log10, "sinh": t_sinh, "cosh": t_cosh,
        "tanh": t_tanh, "asinh": t_asinh, "acos": t_acos, "acosh": t_acosh, "atanh": t_atanh,
        "sin": rotated(t_sinh), "cos": lambda x, y: t_cosh(-y, x), "tan": rotated(t_tanh),
        "asin": rotated(t_asinh), "atan": rotated(t_atanh)}


def truth(name, x, y):
    with localcontext() as c:
        c.prec = 450
        re, im = TRUE[name](x, y)
        return +re, +im


# ---- Comparing ----

def kind(v):
    if v != v:
        return "nan"
    s = "-" if negative(v) else "+"
    if math.isinf(v):
        return s + "inf"
    return s + ("0" if v == 0 else "finite")


def ulps(got, true):
    if true == 0:
        return 0.0 if got == 0 else math.inf
    if abs(true) > D("1.7976931348623158e308"):
        return 0.0 if math.isinf(got) and (got > 0) == (true > 0) else math.inf
    if math.isinf(got) or got != got:
        return math.inf
    return float(abs((D(got) - true) / fm.ulp_of(true)))


def cpython(name, x, y):
    try:
        r = getattr(cmath, name)(complex(x, y))
        return r.real, r.imag
    except ValueError:
        return "domain"
    except OverflowError:
        return "range"


def wide(rng, lo, hi):
    v = (1 + rng.random()) * 2.0 ** rng.randint(lo, hi)
    return -v if rng.random() < 0.5 else v


def random_point(rng):
    k = rng.randrange(8)
    if k == 0:
        return rng.uniform(-3, 3), rng.uniform(-3, 3)
    if k == 1:
        return wide(rng, -40, 40), wide(rng, -40, 40)
    if k == 2:  # near the unit circle
        t = rng.uniform(-math.pi, math.pi)
        r = 1 + wide(rng, -50, -5)
        return r * math.cos(t), r * math.sin(t)
    if k == 3:  # near 1 or -1
        return rng.choice([1.0, -1.0]) + wide(rng, -50, -3), wide(rng, -60, -3)
    if k == 4:  # near i or -i
        return wide(rng, -60, -3), rng.choice([1.0, -1.0]) + wide(rng, -50, -3)
    if k == 5:  # one part 0
        return (rng.choice([0.0, -0.0]), wide(rng, -20, 20)) if rng.random() < 0.5 else (wide(rng, -20, 20), rng.choice([0.0, -0.0]))
    if k == 6:
        return wide(rng, 20, 600), wide(rng, -600, 600)
    return wide(rng, -600, -20), wide(rng, -600, -20)


KIND_CODES = {"nan": 1, "+inf": 4, "-inf": 5, "+0": 6, "-0": 7, "+finite": 8, "-finite": 9}


def digests():
    """For tests/complex_functions.ww: over the grid, each function's exceptions (domain 2, range
    3) and its answers' parts' kinds (the codes above) folded into one number as CPython gives
    them: h = (h * 1000003 + code) mod 1000000007."""
    out = []
    for name in NAMES:
        h = 0
        for a in GRID:
            for b in GRID:
                r = cpython(name, a, b)
                codes = [2] if r == "domain" else [3] if r == "range" else [KIND_CODES[kind(v)] for v in r]
                for c in codes:
                    h = (h * 1000003 + c) % 1000000007
        out.append(h)
    print(out)


def main():
    if sys.argv[1] == "--digests":
        digests()
        return
    ww = sys.argv[1]
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 500
    rng = random.Random(int(sys.argv[3]) if len(sys.argv) > 3 else 1)
    cases = [(n, a, b) for n in NAMES for a in GRID for b in GRID]
    grid_size = len(cases)
    for n in NAMES:
        for _ in range(count):
            a, b = random_point(rng)
            if n in ("exp", "sinh", "cosh", "sin", "cos"):
                a, b = math.fmod(a, 800.0), b  # past e^800 each is an overflow
            cases.append((n, a, b))
    with tempfile.NamedTemporaryFile("w", suffix=".txt", delete=False, dir=os.path.dirname(os.path.abspath(__file__))) as f:
        f.write("".join("%s %d %d\n" % (n, bits(a), bits(b)) for n, a, b in cases))
        path = f.name
    try:
        arg = path
        if ww.endswith(".exe") and path.startswith("/mnt/"):
            arg = subprocess.run(["wslpath", "-w", path], capture_output=True, text=True, check=True).stdout.strip()
        here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "answers.ww")
        if ww.endswith(".exe"):
            here = subprocess.run(["wslpath", "-w", here], capture_output=True, text=True, check=True).stdout.strip()
        out = subprocess.run([ww, here, arg], capture_output=True, text=True, check=True).stdout.split("\n")
    finally:
        os.unlink(path)
    out = [line for line in out if line.strip()]
    assert len(out) == len(cases), (len(out), len(cases))
    stats = {n: {"kinds": 0, "errors": 0, "worst": 0.0, "at": None, "py": 0.0, "pyat": None, "over1": 0, "n": 0,
                 "skipped": 0} for n in NAMES}
    shown = 0
    for i, ((name, x, y), line) in enumerate(zip(cases, out)):
        s = stats[name]
        got = line.strip() if line.strip() in ("domain", "range") else tuple(from_bits(int(v)) for v in line.split())
        want = cpython(name, x, y)
        if isinstance(got, str) or isinstance(want, str):
            if got != want:
                s["errors"] += 1
                if shown < 40:
                    shown += 1
                    print("  %s(%r, %r): ww %s, CPython %s" % (name, x, y, got, want))
            continue
        if any(kind(g) != kind(w) for g, w in zip(got, want)):
            s["kinds"] += 1
            if shown < 40:
                shown += 1
                print("  %s(%r, %r): ww %r, CPython %r" % (name, x, y, got, want))
        if not (math.isfinite(x) and math.isfinite(y)):
            continue
        try:
            true = truth(name, x, y)
        except Exception:
            s["skipped"] += 1
            continue
        s["n"] += 1
        for g, w, t in zip(got, want, true):
            if g == 0 and t == 0:
                continue
            e = ulps(g, t)
            if e > 1:
                s["over1"] += 1
            if e > s["worst"]:
                s["worst"], s["at"] = e, (x, y, g, float(t))
            ep = ulps(w, t)
            if ep > s["py"]:
                s["py"], s["pyat"] = ep, (x, y, w, float(t))
    print("grid of %d pairs and %d random points a function" % (len(GRID) ** 2, count))
    print("%-6s %6s %6s %6s %10s %8s %12s   ww's worst at" % ("", "kinds", "errors", "true", "worst ulp", "over 1", "CPython's"))
    for n in NAMES:
        s = stats[n]
        print("%-6s %6d %6d %6d %10.2f %8d %12.2f   %s" % (n, s["kinds"], s["errors"], s["n"], s["worst"], s["over1"], s["py"], s["at"]))


if __name__ == "__main__":
    main()
