# The quick ways of the Snippy speed plan's part 11: a comprehension's or generator expression's
# loop over range() counted in a WinterWolf int, its variable typed where nothing else binds or
# sees it; and builtins called by name only where nothing here binds the name. Each must give
# CPython's answers and errors.

def show(label, f):
    try:
        print(label, f())
    except Exception as e:
        print(label, type(e).__name__, e)

# Each shape of range, each kind of comprehension.
print([i for i in range(5)], [i for i in range(2, 6)], [i for i in range(10, 0, -3)], [i for i in range(-5, 5, 2)])
print([i for i in range(0)], [i for i in range(5, 2)], [i for i in range(2, 5, -1)], {i % 3 for i in range(10)})
print({i: i * i for i in range(4)}, sorted({-i for i in range(3)}), [i for i in range(True, 3)])
n, step = 7, 2
print([i for i in range(n)], [i for i in range(1, n, step)], [i for i in range(n, 0, -step)])
show("step 0", lambda: [i for i in range(1, 5, 0)])
show("float", lambda: [i for i in range(1.5)])
show("str", lambda: [i for i in range("3")])
class Idx:
    def __index__(self):
        return 3
print([i for i in range(Idx())], sum(i for i in range(Idx())))

# Arithmetic on the variable: past what a WinterWolf int holds, divisions, errors.
print([i * i for i in range(3037000499, 3037000502)])
print([i + 2 ** 62 for i in range(2 ** 62 - 2, 2 ** 62 + 1)])
big = 2 ** 63
print([i for i in range(big - 2, big + 2)], [i - big for i in range(big, big + 2)])
print([i // 2 for i in range(-3, 3)], [i % 3 for i in range(-3, 3)], [i / 2 for i in range(3)], [-i for i in range(3)])
print([i ** 2 for i in range(4)], [i << 62 for i in range(3)], [i & 1 for i in range(4)], [~i for i in range(2)])
show("divide by 0", lambda: [1 // i for i in range(2)])
print([i == 1.0 for i in range(3)], [i < 1.5 for i in range(3)], [str(i) for i in range(3)], [i for i in range(5) if i % 2 if i > 1])

# Where the first range's arguments are worked out: around the comprehension.
x = 3
print([x for x in range(x)], [x * 2 for x in range(x, x + 2)], x)
def first_once():
    print("  made")
    return 3
print([i for i in range(first_once())], list(i for i in range(first_once())))

# Nested: one loop in another, the inner range from the outer variable, the same name bound twice,
# a tuple's names, the variable seen by an inner comprehension or lambda, a walrus.
print([(i, j) for i in range(3) for j in range(i)], [j for i in range(3) for j in "ab"[:i]])
print([x for x in range(3) for x in range(x)], [(a, b) for a, b in enumerate(range(10, 13))])
print([[i * j for j in range(3)] for i in range(3)], [f() for f in [lambda: i for i in range(3)]])
print([y := i * 2 for i in range(3)], y, [(i, k) for i in range(2) for k in range(i, 3) if k != i])
def in_function():
    total = [i * i for i in range(4)]
    return total, sum(total), [i for i in range(4)][-1]
print(in_function())
class InClass:
    items = [i * 2 for i in range(3)]
    sq = {i: i * i for i in range(3)}
print(InClass.items, InClass.sq)

# Generator expressions: summed, taken from in steps, ended early, nested, a range made at once.
print(sum(i * i for i in range(30) if i % 3), max(i % 7 for i in range(20)), list(i for i in range(3, 0, -1)))
g = (i * 10 for i in range(4))
print(next(g), next(g), list(g), list(g))
g = ((i, j) for i in range(3) for j in range(i, 3) if (i + j) % 2)
print(list(g))
g = (j for i in range(3) for j in "xy")
print(list(g), list(x for x in range(x)))
show("made at once", lambda: (i for i in range("a")))
g = (i for i in range(5))
print(next(g), g.close(), list(g))
def gen_in_gen():
    return list(sum(j for j in range(i)) for i in range(5))
print(gen_in_gen(), sorted(i for i in range(big - 1, big + 1)))

# Builtins by name only where nothing here binds the name: a local, an enclosing function's, a
# class body's, a parameter, a global given later.
def own_range():
    range = lambda n: ["own"]
    out = [i for i in range(3)]
    for i in range(2):
        out.append(i)
    return out, list(j for j in range(1))
print(own_range())
def outer_len():
    len = lambda s: 99
    def inner():
        return len("abc"), [len(c) for c in "ab"]
    return inner()
print(outer_len())
def param(max=min):
    return max(1, 2)
print(param(), param(lambda a, b: "given"))
class ClassBody:
    abs = staticmethod(lambda v: "ClassBody.abs")
    got = abs(-3)
    str = lambda v: "own str"
    also = [abs(-1) for _ in range(1)]
print(ClassBody.got, ClassBody.also, ClassBody.str(1))
def later():
    return sorted([3, 1, 2])
print(later())
sorted = lambda xs: "global sorted"
print(later())
del sorted
print(later())

# staticmethod objects are called as their functions are (Python 3.10 on).
sm = staticmethod(lambda a, b=2: a + b)
print(sm(1), sm(1, b=5), callable(sm), callable(classmethod(len)))
