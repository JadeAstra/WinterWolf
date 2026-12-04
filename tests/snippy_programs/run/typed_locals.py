# Locals that are only ever ints or only ever floats (the Snippy speed plan, part 6): the edges
# where Python's ints have no end, divisions by zero, comparisons of ints and floats, and locals
# that must stay as they were (read before bound, seen by others).


def sums():
    s = 0
    for i in range(1000):
        s += i * 3 % 7
    t = 0
    for i in range(10, 0, -3):
        t = t + i
    print(s, t, type(s).__name__)


def wide_add():
    s = 0
    for i in range(5):
        s += 4611686018427387903
    print(s, type(s).__name__)
    s = 7
    print(s)
    s -= 9
    print(s)


def wide_sub():
    s = 0
    for i in range(5):
        s -= 4611686018427387903
    print(s)
    for i in range(5):
        s += 4611686018427387903
    print(s, s == 0)


def wide_mul():
    p = 1
    for i in range(70):
        p *= -3
    print(p)
    q = 1
    for i in range(1, 30):
        q = q * i
    print(q)


def counter():
    i = 0
    n = 0
    while i < 10:
        i += 1
        n += i
    print(i, n)


def floats():
    x = 0.0
    for i in range(1000):
        x = x * 0.999 + i * 0.5
    print(x)
    y = 0.1 + 0.2
    print(y)
    z = 0.5
    z += 3
    print(z, type(z).__name__)
    w = -0.0
    if w:
        print("true")
    else:
        print("false", w)
    big = 1152921504606846977
    print(big * 1.0, big + 0.5, big - 0.25)


def divisions():
    a = 7
    b = 2
    print(a / b, -a / b, a % 3, -a % 3, a // 2)
    c = 0
    try:
        print(a / c)
    except ZeroDivisionError as e:
        print("ZeroDivisionError:", e)
    f = 1.5
    g = 0.0
    try:
        print(f / g)
    except ZeroDivisionError as e:
        print("ZeroDivisionError:", e)
    try:
        print(a / g)
    except ZeroDivisionError as e:
        print("ZeroDivisionError:", e)
    h = 5
    h = h / 2
    print(h)
    k = 9007199254740993
    m = 3
    print(k / m, k % 1000, k // 1000)


def comparisons():
    a = 9007199254740993
    f = 9007199254740992.0
    print(a == f, a > f, a - 1 == f)
    b = 3
    g = 3.0
    print(b == g, b < g, b <= g, b != g)
    n = 0
    for i in range(20):
        if i % 3 == 0 and i > 4:
            n += 1
    print(n)
    while b:
        b -= 1
    print(b)


def edges():
    x = -9223372036854775807 - 1
    print(x)
    y = -x
    print(y)
    a = 3037000500
    b = a * a
    print(b)
    c = 9223372036854775807
    c += 1
    print(c)
    n: int = 5
    n += 2
    print(n)


def unbound(c):
    if c:
        x = 1
    return x


def loop_var_after():
    for i in range(3):
        pass
    print(i)
    for j in range(0):
        pass
    try:
        print(j)
    except UnboundLocalError as e:
        print("UnboundLocalError:", e)


def seen_by_others():
    s = 0
    for i in range(5):
        s += i
    print(locals())
    t = 0

    def add(k):
        nonlocal t
        t += k
    for i in range(4):
        add(i)
    print(t)
    u = 1
    f = lambda: u * 2
    u = 10
    print(f())


def to_max():
    s = 0
    for i in range(3):
        s += 3074457345618258602
    s += 1
    print(s, s - 1, s + 1, s == 9223372036854775807)
    s -= 1
    print(s)
    s = 1
    print(s)


def countdown():
    k = 0
    for k in range(9223372036854775807, 9223372036854775804, -1):
        print(k)
    k += 1
    print(k)


def gen(n):
    s = 0
    for i in range(n):
        s += i * i
        yield s


sums()
wide_add()
wide_sub()
wide_mul()
counter()
floats()
divisions()
comparisons()
edges()
print(unbound(True))
try:
    unbound(False)
except UnboundLocalError as e:
    print("UnboundLocalError:", e)
loop_var_after()
seen_by_others()
print(list(gen(6)))
to_max()
countdown()
