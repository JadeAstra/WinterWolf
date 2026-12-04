# o.m(args) looks m up before it works out the arguments, as CPython does (o-method-order): an
# argument that prints, raises, or changes the class, the object or a module is seen after the
# lookup, and the method looked up is the one called.

def show(label, f):
    try:
        print(label, f())
    except Exception as e:
        print(label, type(e).__name__, e)

def say(v):
    print("  arg", v)
    return v

class C:
    def m(self, a):
        return ("C.m", a)
    def two(self, a, b):
        return ("C.two", a, b)
    def three(self, a, b, c):
        return ("C.three", a, b, c)

o = C()
# A missing method: AttributeError before the argument is worked out.
show("missing", lambda: o.nope(say(1)))
show("missing 2", lambda: o.nope(say(1), say(2)))
show("none", lambda: None.nope(say(3)))
show("list", lambda: [].nope(say(4)))
show("str", lambda: "ab".nope(say(5)))
show("int", lambda: (5).nope(say(6)))
show("dict", lambda: {}.nope(say(7)))
show("list ok", lambda: [3, 1].index(say(1)))
show("str ok", lambda: "a,b".split(say(",")))

# An argument that replaces the method on the class: the one looked up first is called.
def replace():
    C.m = lambda self, a: ("new m", a)
    return "r"
print(o.m(replace()), o.m(say("again")))
def restore():
    del C.m
    C.m = lambda self, a: ("C.m again", a)
    return "s"
print(o.m(restore()), o.m(1))
# An argument that gives the object a value of the name, shadowing the method.
def shadow():
    o.two = lambda a, b: ("own", a, b)
    return "t"
print(o.two(shadow(), say(2)), o.two(1, 2))
del o.two
print(o.two(say(1), 2), o.three(say(1), say(2), say(3)))
# Deleting the method in an argument: the one looked up still called.
class D:
    def m(self, a):
        return ("D.m", a)
d = D()
def drop():
    del D.m
    return "gone"
print(d.m(drop()))
show("after drop", lambda: d.m(say(1)))

# A module's function rebound by an argument.
import math as mod
mod.f = lambda a: ("mod.f", a)
def rebind():
    mod.f = lambda a: ("mod.f new", a)
    return "x"
print(mod.f(rebind()), mod.f(say(1)))

# Static, class and object-held functions, __getattr__, a property giving a callable, a bound method.
class E:
    s = staticmethod(lambda a: ("static", a))
    @classmethod
    def k(cls, a):
        return ("class", cls.__name__, a)
    def __getattr__(self, name):
        return lambda a: ("getattr", name, a)
    @property
    def p(self):
        return lambda a: ("property", a)
e = E()
e.held = lambda a: ("held", a)
print(e.s(say(1)), e.k(say(2)), e.held(say(3)), e.whatever(say(4)), e.p(say(5)))
print(E.s(say(6)), E.k(say(7)))

# The quick methods: append, add and get, on their own types and on others of the name.
xs = []
xs.append(say(1))
xs.append(len(xs))
s = set()
s.add(say("a"))
dd = {"k": 1}
print(xs, s, dd.get(say("k")), dd.get(say("z"), say(0)))
class Own:
    def append(self, a):
        return ("own append", a)
    def get(self, a, b=None):
        return ("own get", a, b)
w = Own()
print(w.append(say(1)), w.get(say(2)), w.get(say(3), say(4)))
show("append missing", lambda: (5).append(say(1)))
def swap():
    Own.append = lambda self, a: ("swapped", a)
    return 9
print(w.append(swap()), w.append(say(1)))

# Many calls through one site: the quick way kept where nothing changes.
class Acc:
    def __init__(self):
        self.n = 0
    def add(self, a):
        self.n += a
        return self.n
acc = Acc()
for i in range(1000):
    acc.add(abs(i - 500))
print(acc.n, sum(abs(i - 500) for i in range(1000)))
