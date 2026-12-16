# map, filter, zip, enumerate and reversed are types, as CPython's: isinstance, type(),
# subclasses with their own methods, and the same errors as before.
import itertools

for t in (map, filter, zip, enumerate, reversed):
    print(t, type(t), t.__name__, t.__qualname__, t.__module__, isinstance(t, type), t.__mro__)

m = map(str, [1, 2])
print(type(m) is map, isinstance(m, map), type(m).__name__, iter(m) is m, list(m))
print(isinstance(filter(None, [0, 1]), filter), isinstance(zip(), zip), isinstance(enumerate([]), enumerate))
print(type(reversed([1])).__name__, isinstance(reversed([1]), reversed), type(reversed(range(3))).__name__)
print(repr(map(str, [])).startswith("<map object at 0x"), repr(zip()).startswith("<zip object at 0x"))
print(issubclass(map, object), issubclass(bool, map), isinstance(m, (int, map)))
print(callable(map), "__next__" in dir(map), "__iter__" in vars(filter))

class Seq:
    def __len__(self): return 3
    def __getitem__(self, i): return i * 10

r = reversed(Seq())
print(type(r) is reversed, isinstance(r, reversed), list(r))

match map(abs, [-1]):
    case map():
        print("matched map")
match enumerate("a"):
    case zip():
        print("wrong")
    case enumerate():
        print("matched enumerate")

# Made by keyword where CPython takes one.
print(list(enumerate(iterable="ab", start=1)), list(zip("ab", "cd", strict=True)))

# Subclasses.
class MyMap(map):
    pass

mm = MyMap(lambda x: x * 2, [1, 2, 3])
print(type(mm).__name__, isinstance(mm, map), iter(mm) is mm, type(iter(mm)).__name__, list(mm))
print(repr(MyMap(str, [])).startswith("<__main__.MyMap object at 0x"))

class Pairs(zip):
    def __repr__(self):
        return "Pairs!"

p = Pairs("ab", "cd")
p.note = "kept"
print(repr(p), list(p), p.note, vars(p))

class Counted(enumerate):
    def __init__(self, it, start=0):
        self.first = start

c = Counted("xy", 5)
print(c.first, list(c))

class Hundreds(filter):
    def __next__(self):
        return super().__next__() * 100

print(list(Hundreds(None, [0, 1, 2])))
h = Hundreds(None, [3])
print(next(h), next(h, "end"))
for v in Hundreds(lambda x: x > 1, [1, 2, 3]):
    print("for", v)

class Back(reversed):
    def __new__(cls, seq):
        print("new", cls.__name__)
        return super().__new__(cls, seq)

print(list(Back([1, 2, 3])))
print(MyMap.__mro__, MyMap.__bases__)

class Count(itertools.count):
    def __next__(self):
        return super().__next__() * 100

ci = Count(5)
print(type(ci).__name__, isinstance(ci, itertools.count), type(iter(ci)).__name__, next(ci), next(ci))

class Chain(itertools.chain):
    pass

ch = Chain("ab", "c")
ch.x = 1
print(list(ch), ch.x)

# The errors, as before.
for f in (lambda: map(str), lambda: map(), lambda: filter(None), lambda: filter(None, [], []),
          lambda: enumerate(), lambda: zip(1), lambda: reversed(), lambda: reversed(1, 2),
          lambda: reversed(5), lambda: map(str, [], x=1), lambda: filter(func=None),
          lambda: reversed(seq=[1]), lambda: enumerate([], x=1), lambda: zip(x=1),
          lambda: MyMap(str), lambda: list(zip("ab", "c", strict=True))):
    try:
        f()
    except (TypeError, ValueError) as e:
        print(type(e).__name__, e)
try:
    map[int]
except TypeError as e:
    print(e)

# map's strict (Python 3.14), as zip's.
for args in (([1], [1, 2]), ([1, 2], [1]), ([1, 2], [3, 4]), ([1, 2], [], [3]), ([1], [2], [3, 4])):
    try:
        print(list(map(lambda *a: a, *args, strict=True)))
    except ValueError as e:
        print(e)
print(list(map(lambda *a: a, [1], [1, 2], strict=False)), list(MyMap(lambda *a: a, "ab", "cd", strict=True)))
try:
    map(str, strict=True)
except TypeError as e:
    print(e)
