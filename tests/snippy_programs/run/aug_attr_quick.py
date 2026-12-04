# o.name op= v through the attribute sites, as o.name = o.name op v goes: class values, properties,
# __setattr__, __getattr__, __slots__, __iadd__, modules and classes as receivers.

class C:
    n = 10           # a class value: += makes the object's own
    def __init__(self):
        self.m = 1
o = C()
o.n += 5
o.m *= 7
print(o.n, C.n, o.m, sorted(vars(o)))
C.n -= 1
print(C.n, o.n)

class P:
    def __init__(self):
        self._v = 2
    @property
    def v(self):
        print("  get")
        return self._v
    @v.setter
    def v(self, x):
        print("  set", x)
        self._v = x
p = P()
p.v += 3
p.v **= 2
print(p._v)

class S:
    def __setattr__(self, name, value):
        print("  setattr", name, value)
        object.__setattr__(self, name, value)
    def __getattr__(self, name):
        print("  getattr", name)
        return 100
s = S()
s.k += 1
s.k += 1
print(s.k)

class L:
    __slots__ = ("a",)
l = L()
l.a = [1]
l.a += [2]
print(l.a)
try:
    l.b += 1
except AttributeError as e:
    print("AttributeError", e)

class Acc:
    def __init__(self):
        self.items = []
    def __iadd__(self, x):
        self.items.append(x)
        return self
class H:
    def __init__(self):
        self.acc = Acc()
h = H()
a0 = h.acc
h.acc += 3
h.acc += 4
print(h.acc is a0, h.acc.items)

import math as mod
mod.counter = 0
for i in range(5):
    mod.counter += i
print(mod.counter)

class K:
    total = 0
for i in range(4):
    K.total += i
print(K.total)

# Many rounds: the sites kept, and a second class through the same site.
class A:
    def __init__(self):
        self.n = 0
    def add(self, a):
        self.n += a
        return self.n
class B(A):
    pass
x, y = A(), B()
for i in range(1000):
    x.add(i)
    y.add(2)
print(x.n, y.n)
