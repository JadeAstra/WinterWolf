# Each place that reads, sets or calls an attribute keeps what it last found (Snippy, 2026-12-02):
# what it keeps must give way to every change a class or an object may make, as CPython's caches do.


class P:
    def __init__(self, x):
        self.x = x

    def get(self):
        return "method"


def read(o):
    return o.x


def call(o):
    return o.get()


def put(o, v):
    o.x = v


p = P(1)
out = []
for i in range(3):
    out.append(read(p))
    out.append(call(p))
print(out)

# An object's own attribute of the method's name hides the method; taken away, the method is back.
p.get = lambda: "own"
print(call(p))
del p.get
print(call(p))

# The class changed after the place kept it: a method replaced, a property added.
P.get = lambda self: "replaced"
print(call(p))
P.x = property(lambda self: "property", lambda self, v: out.append(("set", v)))
print(read(p))
put(p, 5)
print(out[-1], p.__dict__)
del P.x
print(read(p))

# __setattr__ and __getattr__ added to the class later.
def setattr_(self, name, v):
    object.__setattr__(self, name, v * 10)
P.__setattr__ = setattr_
put(p, 2)
print(read(p))
del P.__setattr__
put(p, 3)
print(read(p))
P.__getattr__ = lambda self, name: "missing " + name
q = P(0)
del q.x
print(read(q))
del P.__getattr__

# __class__ changed: the same place meets another class.
class Q:
    x = "class Q's"

    def get(self):
        return "Q's method"

r = P(7)
print(read(r), call(r))
r.__class__ = Q
print(read(r), call(r))
del r.x
print(read(r))

# Many classes through one place, and a subclass overriding.
class Base:
    def get(self):
        return "base"

class Sub(Base):
    def get(self):
        return "sub " + super().get()

class Other:
    def __init__(self):
        self.get = lambda: "other's own"

print([call(o) for o in [Base(), Sub(), Other(), Base(), P(1), Sub()]])

# Slots, and a class made by the three-argument type().
class S:
    __slots__ = ("x",)
    def __init__(self):
        self.x = "slot"

s = S()
print(read(s))
try:
    put(s, 1)
    s.y = 2
except AttributeError as e:
    print("AttributeError", e)
T = type("T", (), {"get": lambda self: "made by type()"})
print(call(T()))

# Exceptions made the plain way, and others.
class E(ValueError):
    pass

class F(ValueError):
    def __init__(self, a, b):
        super().__init__(a + b)
        self.extra = b

for make in [lambda: ValueError(), lambda: ValueError(1, 2), lambda: E("e"), lambda: F(1, 2), lambda: OSError(2, "gone", "f.txt"), lambda: KeyError("k")]:
    e = make()
    print(type(e).__name__, e.args, str(e), getattr(e, "extra", None), getattr(e, "filename", None))

# An __init__ that gives a value.
class G:
    def __init__(self):
        return 3

try:
    G()
except TypeError as e:
    print(e)

# Floats past the largest, as percentages.
print(f"{1e307:%}", f"{-1e307:.2%}", f"{1e306:.0%}"[:5])
