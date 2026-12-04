# The quick ways of the Snippy speed plan's part 10: a call by keyword of a def in view calls its
# function at once, its defaults kept as the def made them; any other call by keyword binds as its
# site bound the function it called last. Each must give CPython's answers and errors.

def show(label, f):
    try:
        print(label, f())
    except Exception as e:
        print(label, type(e).__name__, e)

# A def in view: by position, by name, in any order, with defaults and keyword-only parameters.
def g(a, b=1, *, c=2, d):
    return (a, b, c, d)
print(g(1, d=4), g(1, 2, d=4), g(d=4, a=1), g(1, c=3, d=4, b=9), g(b=5, d=6, a=7, c=8))
show("missing", lambda: g(1))
show("missing kw-only", lambda: g(1, 2, c=3))
show("unknown", lambda: g(1, d=2, e=3))
show("twice", lambda: g(1, a=2, d=3))
show("too many", lambda: g(1, 2, 3, d=4))
def po(a, b, /, c=3):
    return (a, b, c)
print(po(1, 2), po(1, 2, c=4))
show("positional only by name", lambda: po(1, b=2))

# Arguments worked out in the order written, whatever the parameters' order.
def said(x):
    print("  said", x)
    return x
print(g(said(1), d=said(4), c=said(3)), g(d=said("d"), a=said("a")))
def unbound_arg():
    print(g(1, d=later))
    later = 2
show("unbound argument", unbound_arg)
def unbound_name():
    print(nothing_yet(said("never")))
    def nothing_yet(x):
        return x
show("name not yet bound", unbound_name)

# Defaults made once, as the def runs; a mutable one shared; made again with each def.
made = []
def mk(n):
    made.append(n)
    return n
def h(x, y=mk(10), *, z=mk(20)):
    return x + y + z
print(h(1), h(1, z=0), made)
def acc(x, into=[]):
    into.append(x)
    return into
print(acc(1), acc(2), acc(3, into=[]), acc(4))
fs = []
for i in range(3):
    def k(x, step=i, *, scale=i * 10):
        return x * scale + step
    fs.append(k)
    print("made", k(1), k(1, step=5), k(x=2, scale=1))
print([f(1) for f in fs], [f(1, scale=2) for f in fs])

# __defaults__ and __kwdefaults__ set: calls in view see them.
def dd(a, b=1, *, c=2):
    return (a, b, c)
print(dd(0), dd(0, c=5))
dd.__defaults__ = (100,)
print(dd(0), dd(0, c=5))
dd.__kwdefaults__ = {"c": 200}
print(dd(0), dd(0, b=3))
dd.__defaults__ = None
show("defaults gone", lambda: dd(0))
print(dd(0, 1), dd(0, b=1, c=2))

# The name given another value, None, deleted, rebound by an argument.
def r(a, *, k=1):
    return ("r", a, k)
print(r(1, k=2))
saved = r
r = lambda a, k=0: ("lambda", a, k)
print(r(1, k=2))
r = saved
print(r(1, k=3))
def rebinder():
    global r
    r = lambda a, k=0: ("rebound", a, k)
    return 5
print(r(1, k=rebinder()))
print(r(1, k=0))
r = None
show("None", lambda: r(1, k=2))
del r
show("deleted", lambda: r(1, k=2))

# Recursion, generators and coroutines by keyword.
def fact(n, *, acc=1):
    return acc if n <= 1 else fact(n - 1, acc=acc * n)
print(fact(10), fact(n=5, acc=2))
def deep(n, *, depth=0):
    return deep(n, depth=depth + 1)
try:
    deep(1)
except RecursionError:
    print("RecursionError")
def gen(n, *, step=1):
    for i in range(0, n, step):
        yield i
print(list(gen(6, step=2)), list(gen(n=3)))
import asyncio
async def co(x, *, y=2):
    return x * y
print(asyncio.run(co(3, y=5)))

# A nested def called by the function around it, and by keyword from a loop.
def outer(n):
    def inner(a, *, b=1):
        return a * b
    return sum(inner(i, b=2) for i in range(n)) + inner(b=3, a=n)
print(outer(4))

# Calls by keyword of what is not a def in view: one defined below, called through a name given
# different functions in turn, with other defaults, of more than six parameters, with **kwargs.
def caller(f, n):
    return [f(i, y=n) for i in range(3)]
def below(x, y=0):
    return x + y
def other(x, y=0, z=7):
    return (x, y, z)
print(caller(below, 10), caller(other, 1), caller(below, 2))
def maker(base):
    def add(x, y=base):
        return x + y
    return add
adders = [maker(1), maker(2)]
for f in adders + adders:
    print(f(1), f(x=1), f(1, y=0), end=" ")
print()
def seven(a, b, c, d, e, f, g=7):
    return a + b + c + d + e + f + g
print(seven(1, 2, 3, 4, 5, 6, g=0), seven(1, 2, 3, 4, 5, f=6))
def anyk(a, **kw):
    return (a, sorted(kw.items()))
def starred(*a, k=0):
    return (a, k)
print(anyk(1, x=2, y=3), starred(1, 2, k=3))
def site_errors(f):
    return f(1, y=2)
print(site_errors(below))
show("site, unknown name", lambda: site_errors(lambda x, z=0: x))
show("site, twice", lambda: site_errors(lambda y, x=0: y))
print(site_errors(lambda x, *, y: (x, y)))

# Methods by keyword: plain, inherited, overridden, classmethods, staticmethods, a function held by
# the object, a class changed between calls, a builtin's.
class A:
    def m(self, x, *, scale=1):
        return ("A.m", x * scale)
    @classmethod
    def cm(cls, x, *, tag="c"):
        return (cls.__name__, x, tag)
    @staticmethod
    def sm(x, *, tag="s"):
        return ("sm", x, tag)
class B(A):
    def m(self, x, *, scale=2):
        return ("B.m", x * scale, super().m(x, scale=scale))
a, b = A(), B()
for o in [a, b, a]:
    print(o.m(3), o.m(3, scale=10), o.m(x=1), o.cm(1, tag="t"), o.sm(2, tag="u"), o.sm(x=4))
a.m = lambda x, scale=0: ("own", x, scale)
print(a.m(1, scale=5), b.m(1, scale=5))
del a.m
print(a.m(1, scale=5))
def replaced(self, x, *, scale=-1):
    return ("replaced", x, scale)
A.m = replaced
print(a.m(1), a.m(1, scale=4), b.m(1, scale=4))
show("method, unknown", lambda: a.m(1, size=2))
show("method missing", lambda: a.nothing(said("never"), k=1))
items = [3, 1, 2]
items.sort(key=lambda v: -v, reverse=True)
print(items, "a,b".split(sep=","), {"k": 1}.get("k"), sorted([2, 1], reverse=True))
class Call:
    def __call__(self, x, *, k=0):
        return ("called", x, k)
print(Call()(1, k=2))
class Holder:
    pass
hd = Holder()
hd.f = below
print(hd.f(1, y=5))
class Prop:
    @property
    def m(self):
        return lambda x, k=0: ("from property", x, k)
print(Prop().m(1, k=3))

# Classes made by keyword: a plain __init__, one with __new__, one whose __init__ returns a value,
# exceptions, dataclasses.
class P:
    def __init__(self, x, y=0, *, z=1):
        self.v = (x, y, z)
print(P(1).v, P(1, z=3).v, P(y=2, x=1).v, P(1, 2, z=3).v)
show("init, unknown", lambda: P(1, w=2))
class N:
    def __new__(cls, *a, **k):
        o = super().__new__(cls)
        o.made = (a, sorted(k.items()))
        return o
    def __init__(self, x, *, y=0):
        self.y = y
n = N(1, y=2)
print(n.made, n.y)
class Bad:
    def __init__(self, *, x=0):
        return 5
show("init returns", lambda: Bad(x=1))
class Err(Exception):
    def __init__(self, msg, *, code=0):
        super().__init__(msg)
        self.code = code
e = Err("boom", code=3)
print(e, e.code, e.args)
from dataclasses import dataclass
@dataclass
class D:
    x: int
    y: int = 0
print(D(1, y=2), D(y=3, x=4))
class NoInit:
    pass
show("no init, keyword", lambda: NoInit(x=1))
