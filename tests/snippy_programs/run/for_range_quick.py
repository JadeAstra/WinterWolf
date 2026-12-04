# A for statement over range() whose arguments are not all constants (o-range-big): counted in
# WinterWolf ints where range() gives ints within 2**62, its variable typed; else iterated, its
# variable a wide int. Each must give CPython's answers, past 2**63 too.

big = 2 ** 63

def show(label, f, *args):
    try:
        print(label, f(*args))
    except Exception as e:
        print(label, type(e).__name__, e)

# At the module (nothing typed) and in a function (typed), small and past 2**63.
for i in range(big - 2, big + 2):
    print("module", i)
def plain(a, b, step=1):
    out = []
    for i in range(a, b, step) if step != 1 else range(a, b):
        out.append(i)
    return out
def counted(a, b):
    out = []
    for i in range(a, b):
        out.append(i)
    return out
def down(a, b):
    out = []
    for i in range(a, b, -1):
        out.append(i)
    return out
for a, b in ((0, 4), (-3, 2), (big - 2, big + 1), (-big - 2, -big + 1), (2 ** 62 - 2, 2 ** 62 + 2), (-2 ** 62 - 1, -2 ** 62 + 2), (big * big, big * big + 2)):
    print(counted(a, b), down(b, a))
print(plain(0, 10, 3), plain(big, big + 10, 4), plain(10, 0, -4), counted(5, 2), down(2, 5))

# Typed locals that take values from the variable: a wide sum, a float, both ways.
def sums(n0, n):
    s = 0
    t = 0
    x = 0.0
    for i in range(n0, n):
        s += i
        t -= i * 2
        x = x * 0.5 + i
    return s, t, x
print(sums(0, 1000), sums(big - 3, big + 3), sums(-big - 3, -big + 3), sums(2 ** 62 - 3, 2 ** 62 + 3))
def overflowing(n):
    s = 9 * 10 ** 18
    d = -9 * 10 ** 18
    for i in range(n):
        s += i
        d -= i * 3
    return s, d
print(overflowing(10), overflowing(100_000))
def float_errors(n0, n):
    x = 0.0
    for i in range(n0, n):
        x = x + i * 0.5
    return x
show("float", float_errors, 0, 10)
show("float past", float_errors, 10 ** 400, 10 ** 400 + 2)

# A bounded int that depends on the variable, read after the loop: the variable not typed then.
def bounded(a, b):
    j = 0
    k = 0
    for i in range(a, b):
        j = i * 2
        k = i % 7
    return j, k
print(bounded(0, 10), bounded(big, big + 3), bounded(-big - 5, -big))

# break, else, continue and return, in both copies.
def flow(a, b, stop_at):
    out = []
    for i in range(a, b):
        if i == stop_at:
            break
        if i % 2:
            continue
        out.append(i)
    else:
        out.append("else")
    return out
def first_over(a, b, limit):
    for i in range(a, b):
        if i > limit:
            return i
    return None
print(flow(0, 6, 4), flow(0, 6, 99), flow(big, big + 6, big + 4), flow(big, big + 6, 0))
print(first_over(0, 10, 5), first_over(big, big + 10, big + 5), first_over(0, 3, 5))

# Nested loops: an inner range from the outer variable, each small or past 2**63.
def nested(a, b, inner):
    out = []
    for i in range(a, b):
        for j in range(i % 3):
            out.append((i - a, j))
        for k in range(inner, inner + 2):
            out.append(k - inner)
    return out
print(nested(0, 4, 0), nested(big, big + 4, 0), nested(0, 3, big), nested(big, big + 2, big))
def typed_inner(n):
    s = 0
    for i in range(n):
        for j in range(i % 7):
            s += j
        for j in range(-i, i, 3):
            s += j
    return s
print(typed_inner(100), typed_inner(1000))

# Bodies written twice: a def, a lambda, a comprehension, a class, try, a generator.
def bodies(a, b):
    out = []
    for i in range(a, b):
        def helper(v):
            return v * 2
        f = lambda v: v + 1
        out.append((helper(i - a), f(i - a), [j for j in range(2)]))
        class Local:
            n = 1
        out.append(Local.n)
        try:
            if i - a == 1:
                raise ValueError("one")
        except ValueError as e:
            out.append(str(e))
        finally:
            out.append("f")
    return out
print(bodies(0, 3) == [(0, 1, [0, 1]), 1, "f", (2, 2, [0, 1]), 1, "one", "f", (4, 3, [0, 1]), 1, "f"])
print(bodies(0, 3) == bodies(big, big + 3))
def gen(a, b):
    for i in range(a, b):
        yield i - a
        yield i
print(list(gen(0, 2)), list(gen(big, big + 2)))
def read_after(n):
    for i in range(n):
        pass
    return i
print(read_after(5), read_after(big + 1) if False else read_after(3))

# Errors and other kinds of argument.
class Idx:
    def __init__(self, v):
        self.v = v
    def __index__(self):
        return self.v
show("index", counted, Idx(2), Idx(5))
show("index big", counted, Idx(big), Idx(big + 2))
show("bool", counted, False, True)
show("float arg", counted, 0, 2.5)
show("str arg", counted, "a", 3)
show("none", counted, None, 3)
def typed_bounds():
    m = 4
    out = []
    for i in range(m * 2):
        out.append(i)
    for i in range(-m, m, 3):
        out.append(i)
    return out
print(typed_bounds())

# Comprehensions over range() not of constants: counted and typed, or iterated past 2**62.
def comp(a, b):
    return ([i - a for i in range(a, b)], [(i - a, j) for i in range(a, b) for j in range(i % 3)],
            {i % 4 for i in range(a, b) if i % 2}, [j - a for i in range(2) for j in range(a, a + 2)],
            [(i - a, j - a) for i in range(a, b) for j in range(a, i)])
print(comp(0, 4))
print(comp(big, big + 4))
print(comp(-big - 4, -big))
print([i for i in range(big - 1, big + 1)], [i * i for i in range(-3, 3, 2)], sum([i for i in range(10 ** 20, 10 ** 20 + 3)]))
n = 4
print([[j for j in range(i)] for i in range(n)], {i: i * 2 for i in range(n, 0, -1)}, [i for i in range(n) for i in range(i)])
