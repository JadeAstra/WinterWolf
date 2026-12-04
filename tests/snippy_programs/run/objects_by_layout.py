# Objects' attributes kept by layout (the Snippy speed plan, part 4): the objects of a class given
# the same names in the same order share one layout, and each place in a program that reads, sets
# or calls an attribute remembers the last layout it met. Everything here is as CPython does it.
import copy


class Point:
    def __init__(self, x, y):
        self.x = x
        self.y = y

    def norm1(self):
        return abs(self.x) + abs(self.y)


# Two orders of the same names: two layouts, one place reading both in turn.
def make(i):
    p = Point(0, 0)
    if i % 2:
        q = Point.__new__(Point)
        q.y = i
        q.x = -i
        return q
    p.x = i
    p.y = -i
    return p


total = 0
for i in range(10):
    p = make(i)
    total += p.x * 10 + p.y + p.norm1()
print("two orders", total, list(make(1).__dict__), list(make(2).__dict__))

# __dict__ asked for: from then on the object's own dict, both ways.
p = Point(1, 2)
d = p.__dict__
d["z"] = 3
print(p.z, p.x)
p.w = 4
print(d, vars(p) is d)
del d["x"]
try:
    p.x
except AttributeError as e:
    print("AttributeError:", e)

# A name deleted, and given again; deleting one it does not have.
p = Point(5, 6)
del p.x
print(hasattr(p, "x"), p.__dict__)
p.x = 7
print(p.__dict__, p.norm1())
try:
    del p.nothing
except AttributeError as e:
    print("AttributeError:", e)


# A class's value read through its objects, then shadowed, changed on the class, deleted again.
class Counter:
    count = 0
    limit = [1, 2]

    def bump(self):
        self.count += 1
        return self.count


a, b = Counter(), Counter()
print(a.count, a.bump(), a.bump(), b.count, a.limit is Counter.limit)
Counter.count = 10
print(a.count, b.count, b.bump())
del a.count
print(a.count, a.__dict__)


# A method, then an object's own value of its name, then the class's method changed.
class Greeter:
    def hello(self):
        return "class hello"


g = Greeter()
calls = []
for k in range(4):
    if k == 2:
        g.hello = lambda: "own hello"
    calls.append(g.hello())
print(calls)
h = Greeter()
print(h.hello())
Greeter.hello = lambda self: "new class hello"
print(h.hello(), g.hello())
del g.hello
print(g.hello())


# __class__ given another class.
class Cat:
    def speak(self):
        return "meow " + self.name


class Dog:
    def speak(self):
        return "woof " + self.name


pet = Cat()
pet.name = "rex"
out = [pet.speak()]
pet.__class__ = Dog
out.append(pet.speak())
pet.name = "max"
out.append(pet.speak())
print(out, type(pet).__name__, pet.__dict__)


# Many names: past what a layout holds; and many layouts of one class.
class Bag:
    pass


big = Bag()
for i in range(100):
    setattr(big, "a%d" % i, i)
print(len(big.__dict__), big.a0, big.a99, sum(getattr(big, "a%d" % i) for i in range(100)))
bags = []
for i in range(1500):
    o = Bag()
    setattr(o, "n%d" % i, i)
    o.common = i
    bags.append(o)
print(sum(o.common for o in bags), getattr(bags[1234], "n1234"), list(vars(bags[7])))

# Copies keep their own values.
p = Point([1], 2)
c1 = copy.copy(p)
c2 = copy.deepcopy(p)
c1.y = 20
c2.x.append(9)
print(p.x, p.y, c1.x is p.x, c1.y, c2.x, c2.__dict__)


# A property decides over an object's own value; __getattr__ for what is missing.
class Temp:
    def __init__(self):
        self._c = 0

    @property
    def c(self):
        return self._c

    @c.setter
    def c(self, v):
        self._c = v * 2

    def __getattr__(self, name):
        return "missing " + name


t = Temp()
t.c = 5
seen = []
for _ in range(3):
    seen.append((t.c, t.other))
print(seen, t.__dict__)


# __slots__: no __dict__, only those names.
class Slotted:
    __slots__ = ("a", "b")

    def __init__(self):
        self.a = 1


s = Slotted()
s.b = 2
print(s.a, s.b, hasattr(s, "__dict__"))
try:
    s.c = 3
except AttributeError as e:
    print("AttributeError:", e)
try:
    object().x = 1
except AttributeError as e:
    print("AttributeError:", e)


# A subclass's objects, the base's __init__ giving the names; a place meeting two classes.
class Base:
    def __init__(self, v):
        self.v = v

    def get(self):
        return self.v


class Sub(Base):
    def __init__(self, v):
        super().__init__(v)
        self.extra = v * 2

    def get(self):
        return self.v + self.extra


items = [Base(1), Sub(2), Base(3), Sub(4)]
print([o.get() for o in items], [o.v for o in items], sorted(vars(items[1])))

# An exception's attributes of its own.
e = ValueError("bad")
e.code = 5
e.code += 1
print(e.code, e.args, e.__dict__)

# Methods with defaults, *args and keywords called the same way.
class Calls:
    def d(self, x=1, y=2):
        return x + y

    def v(self, *args):
        return len(args)

    def k(self, a, *, b=3):
        return a * b


cs = Calls()
print(cs.d(), cs.d(5), cs.d(5, 6), cs.v(), cs.v(1, 2, 3), cs.k(2), cs.k(2, b=4))
try:
    cs.d(1, 2, 3)
except TypeError as e:
    print("TypeError:", e)

# getattr, setattr, hasattr, delattr, dir.
o = Bag()
setattr(o, "p", 1)
o.q = 2
print(getattr(o, "p"), getattr(o, "r", "none"), hasattr(o, "q"), [n for n in dir(o) if not n.startswith("_")])
delattr(o, "p")
print(vars(o))

# abs() of each kind.
class Neg:
    def __abs__(self):
        return "abs called"


print(abs(-3), abs(3), abs(-2.5), abs(True), abs(-(2 ** 63)), abs(-(2 ** 70)), abs(Neg()), abs(-0.0))
try:
    abs("x")
except TypeError as e:
    print("TypeError:", e)
