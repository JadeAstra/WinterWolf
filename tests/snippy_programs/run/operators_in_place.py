# Operators the translator writes in place (the Snippy speed plan, part 2): an int or float case
# tested where it is used, the runtime's call for the rest. Each line here is CPython's: the edges
# of each int case's range (where Python's ints go on past 64 bits), the types the cases leave to
# the call, the order operands are worked out in, and variables something else may change.

MAX = 2**63 - 1
MIN = -2**63


def edges():
    a = MAX
    b = MIN
    one = 1
    print(a + 1, a + one, one + a, b - 1, b - one, a - b)
    print(a - (-1), b + (-1), -1 + b, a + 0, b - 0)
    print(2**62 + 2**62, (2**62 - 1) + (2**62 - 1), -(2**62) - 2**62)
    x = 2**62
    print(x + x, x - (-x), -x - x, x + x - 1)
    k = 3074457345618258602
    print(k * 3, (k + 1) * 3, -k * 3, -(k + 1) * 3, 3 * (k + 1), k * -3, (k + 1) * -3)
    m = 3037000499
    print(m * m, (m + 1) * (m + 1), -m * m, m * -m)
    print(a * 0, 0 * b, a * 1, b * 1, b * -1, 1 * b)
    print(-a, -b, -(b + 1), -one)
    i = 2**100
    print(i + 1, 1 + i, i - 1, i * 2, i % 7, i // 3, -i, i & 255, i | 1, i ^ 1, i > 5, i == i)


def mixed():
    i = 7
    f = 2.5
    t = True
    n = None
    print(i + f, f + i, i - f, f - i, i * f, f * i, i / f, f / i, i / 2, 7 / 7, i // 2, f // 2, i % 3, f % 2)
    print(i + 0.5, 0.5 + i, i * 0.5, 0.5 * i, i - 0.5, 0.5 - i, i / 0.5, f + 1, f * 3, f - 1, 1 - f, f / 2)
    print(t + 1, 1 + t, t * 3.0, -t, t + t, t & 1, t | 2, t ^ True, t == 1, t < 2, 1.0 == t)
    print(i == 7.0, f == 2.5, i < f, f < i, i <= 7.0, 7.0 >= i, i != 7.0, 2**53 + 1 == 2.0**53 + 1, 2**53 + 1 > 2.0**53)
    try:
        print(i + n)
    except TypeError as e:
        print("TypeError:", e)
    try:
        print(i < "a")
    except TypeError as e:
        print("TypeError:", e)
    print(i == n, i != n, "7" == i, i == "7")
    big = 2**64
    print(big * 0.5, big + 0.5, big / 2, big == 2.0**64, big > 1e19)


def divisions():
    for a in (7, -7, 0):
        for b in (3, -3):
            print(a, b, a // b, a % b, a / b, divmod(a, b))
    for a in (7.5, -7.5):
        for b in (2, -2.0):
            print(a, b, a // b, a % b, a / b)
    for z in (0, 0.0, -0.0):
        for a in (1, 1.5):
            for name, op in (("/", lambda x, y: x / y), ("//", lambda x, y: x // y), ("%", lambda x, y: x % y)):
                try:
                    print(a, name, z, op(a, z))
                except ZeroDivisionError as e:
                    print(a, name, z, "ZeroDivisionError:", e)
    x = 10
    try:
        print(x / 0)
    except ZeroDivisionError as e:
        print("ZeroDivisionError:", e)
    try:
        print(x % 0)
    except ZeroDivisionError as e:
        print("ZeroDivisionError:", e)
    y = 1.0
    try:
        print(y / 0.0)
    except ZeroDivisionError as e:
        print("ZeroDivisionError:", e)


def floats():
    a = 0.1
    b = 0.2
    print(a + b, a * 3, b - a, 1e308 * 10, -1e308 * 10, a / 3)
    inf = float("inf")
    nan = float("nan")
    print(inf - inf, inf * 0, nan == nan, nan != nan, nan < 1, 1 < nan, nan > nan, nan == 1)
    z = 0.0
    nz = -0.0
    print(z * -1, nz + z, z + nz, nz - z, -z, -nz, nz * 2, z == nz, nz < z)
    x = 3.0
    print(x == 3, x < 4, 3 == x, x > 2, x <= 2, x >= 3, -x, x + 1, x * 2 + 1)


def strings():
    s = "ab"
    t = "cd"
    print(s + t, t + s, s + "", "" + s, s == "ab", s != "ab", s == t, "x" == s, s + "!" + t)
    acc = ""
    for c in "hello":
        acc += c
        acc = acc + "."
    print(acc, s < t, s * 2, 2 * s)
    try:
        print(s + 1)
    except TypeError as e:
        print("TypeError:", e)


class Loud:
    def __init__(self, v):
        self.v = v

    def __repr__(self):
        return f"Loud({self.v})"

    def __add__(self, o):
        print("add", self.v, o)
        return self.v + (o.v if isinstance(o, Loud) else o)

    def __radd__(self, o):
        print("radd", o, self.v)
        return o + self.v

    def __lt__(self, o):
        print("lt", self.v, o)
        return self.v < o

    def __mul__(self, o):
        return "mul"

    def __neg__(self):
        return "neg"

    def __bool__(self):
        print("bool", self.v)
        return self.v != 0


class MyInt(int):
    def __add__(self, o):
        return "MyInt+"

    def __mod__(self, o):
        return "MyInt%"


def objects():
    a = Loud(1)
    b = Loud(2)
    print(a + b, a + 5, 5 + a, a < 3, 3 > a, a * 2, -a)
    if a:
        print("a true")
    z = Loud(0)
    if not z:
        print("z false")
    n = MyInt(5)
    print(n + 1, n % 2, n * 2, n - 1, 1 + n, n < 6, -n)
    x = 4
    x += Loud(3)
    print(x)


def order():
    def f(v):
        print("f", v)
        return v
    print(f(1) + f(2) * f(3))
    print(f(1) < f(2) < f(3), f(3) < f(2) < f(1))
    print(f(2.5) * f(2) - f(1))
    x = 1
    print(x + (x := 5), x)
    y = 2
    print((y := 3) + y, y)
    s = 10
    s += (s := 1)
    print(s)
    t = 1
    t = t * 2 + t * 3
    print(t)


def captured():
    c = 1

    def bump():
        nonlocal c
        c += 10
        return c
    print(c + bump(), c)
    print(bump() + c, c)
    c += bump()
    print(c)
    d = 3
    g = lambda: d * 2
    print(d + g(), g() + d, -d, d < g())
    total = 0
    vals = [w := 2, w * 3]
    print(vals, w + 1)
    gen = (q * 2 for q in range(3))
    print(sum(gen), [(e := k) + e for k in range(3)], e)


def unbound():
    try:
        x += 1
    except UnboundLocalError as e:
        print("UnboundLocalError:", e)
    try:
        print(y + 1)
        y = 0
    except UnboundLocalError as e:
        print("UnboundLocalError:", e)
    try:
        print(-z)
        z = 0
    except UnboundLocalError as e:
        print("UnboundLocalError:", e)


def loops():
    s = 0
    for i in range(1000):
        s += i * 3 % 7
    x = 0.0
    for i in range(1000):
        x = x * 0.999 + i * 0.5
    n = 0
    while n < 10:
        n += 3
    m = 5
    while m:
        m -= 1
    f = 2**62
    for _ in range(3):
        f += f
    g = 1.5
    for _ in range(3):
        g *= 2
    h = 7
    h //= 2
    h %= 3
    h *= -4
    h -= 1
    h &= 0xFF
    h |= 0x100
    h ^= 1
    print(s, x, n, m, f, g, h)


edges()
mixed()
divisions()
floats()
strings()
objects()
order()
captured()
unbound()
loops()

# The module's own variables are no locals: each read once into a val.
gs = 0
for gi in range(100):
    gs += gi * gi % 13
gf = 0.5
gf = gf * 3 - gs / 4
print(gs, gf, gs > gf, -gs, gs + MAX, MIN - gs)
