# collections.abc as CPython 3.14 has it: the one-method ABCs answering by what a class's
# __dict__ holds (None refusing), the builtins registered where CPython registers them, the mixin
# methods of Sequence, MutableSequence, Set, MutableSet, Mapping and MutableMapping on classes that
# give only the abstract ones, the views, the abstract methods a class must give, and
# Callable[...] as CPython writes it.
import collections.abc as cabc
from collections.abc import (Hashable, Iterable, Iterator, Reversible, Sized, Container, Collection, Callable,
                             Sequence, MutableSequence, Set, MutableSet, Mapping, MutableMapping, Generator,
                             Awaitable, Coroutine, AsyncIterable, AsyncIterator, AsyncGenerator, KeysView,
                             ItemsView, ValuesView, MappingView, Buffer)
import collections


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


def gen():
    yield 1


async def coro():
    pass


async def agen():
    yield 1


values = [1, 1.5, "s", b"b", bytearray(b"x"), [1], (1,), {1: 2}, {1}, frozenset(), range(3), None, len, gen(), iter([]),
          {}.keys(), {}.items(), {}.values(), memoryview(b"m"), object(), int, lambda: 0, zip(), reversed([1])]
abcs = [Hashable, Iterable, Iterator, Reversible, Sized, Container, Collection, Callable, Sequence, MutableSequence, Set,
        MutableSet, Mapping, MutableMapping, Generator, Buffer, KeysView, ItemsView, ValuesView, MappingView]
for a in abcs:
    print(a.__name__.ljust(15), "".join("x" if isinstance(v, a) else "." for v in values))
c = coro()
print(isinstance(c, Awaitable), isinstance(c, Coroutine), isinstance(agen(), AsyncGenerator), isinstance(agen(), AsyncIterator))
c.close()
print(issubclass(list, Sequence), issubclass(dict, Mapping), issubclass(str, MutableSequence), issubclass(tuple, Hashable))
print(Sequence.__abstractmethods__, sorted(MutableSequence.__abstractmethods__), sorted(MutableMapping.__abstractmethods__))
print(sorted(Set.__abstractmethods__), sorted(Generator.__abstractmethods__), Sized.__module__, Iterable.__qualname__, repr(Mapping))


class NoHash:
    __hash__ = None


class Iter:
    def __iter__(self):
        return iter([1, 2])


class Rev(Iter):
    def __reversed__(self):
        return iter([2, 1])


print(isinstance(NoHash(), Hashable), isinstance(Iter(), Iterable), isinstance(Iter(), Reversible), isinstance(Rev(), Reversible))
print(isinstance(collections.OrderedDict(), MutableMapping), isinstance(collections.deque(), MutableSequence),
      isinstance(collections.Counter(), Mapping), isinstance(collections.defaultdict(), dict))


class Seq(Sequence):
    def __init__(self, *items):
        self.items = list(items)

    def __getitem__(self, i):
        return self.items[i]

    def __len__(self):
        return len(self.items)


s = Seq(3, 1, 4, 1, 5)
print(list(s), 4 in s, 9 in s, list(reversed(s)), s.index(1), s.index(1, 2), s.count(1), len(s))
err(lambda: s.index(9))
err(lambda: Seq.__abstractmethods__ and Sequence())


class MSeq(MutableSequence):
    def __init__(self):
        self.items = []

    def __getitem__(self, i):
        return self.items[i]

    def __setitem__(self, i, v):
        self.items[i] = v

    def __delitem__(self, i):
        del self.items[i]

    def __len__(self):
        return len(self.items)

    def insert(self, i, v):
        self.items.insert(i, v)

    def __repr__(self):
        return f"MSeq({self.items})"


m = MSeq()
m.append(1)
m.extend([2, 3, 4])
m += [5]
print(m, m.pop(), m.pop(0), m)
m.reverse()
m.remove(3)
print(m)
m.clear()
print(m, len(m))
err(lambda: m.pop())


class FSet(Set):
    def __init__(self, it=()):
        self.items = []
        for x in it:
            if x not in self.items:
                self.items.append(x)

    def __contains__(self, x):
        return x in self.items

    def __iter__(self):
        return iter(self.items)

    def __len__(self):
        return len(self.items)

    def __repr__(self):
        return f"FSet({self.items})"


a, b = FSet([1, 2, 3]), FSet([2, 3, 4])
print(a & b, a | b, a - b, a ^ b, a <= b, FSet([2]) < a, a == FSet([3, 2, 1]), a.isdisjoint([7]), a & {2, 9})
print(a == {1, 2, 3}, {1, 2, 3} == a, a - [1], [9, 2] - a if False else "", hash(a._hash()) == a._hash())


class MSet(MutableSet):
    def __init__(self, it=()):
        self.items = set(it)

    def __contains__(self, x):
        return x in self.items

    def __iter__(self):
        return iter(sorted(self.items))

    def __len__(self):
        return len(self.items)

    def add(self, v):
        self.items.add(v)

    def discard(self, v):
        self.items.discard(v)


ms = MSet([5, 3])
ms |= [1]
ms -= [3]
ms ^= [5, 7]
print(sorted(ms), ms.pop(), sorted(ms))
ms.remove(7)
err(lambda: ms.remove(7))
ms.clear()
print(len(ms))


class Map(Mapping):
    def __init__(self, **kw):
        self.d = kw

    def __getitem__(self, k):
        return self.d[k]

    def __iter__(self):
        return iter(self.d)

    def __len__(self):
        return len(self.d)

    def __repr__(self):
        return "Map()"


mp = Map(a=1, b=2)
print(mp.get("a"), mp.get("z", 0), "a" in mp, "z" in mp, list(mp.keys()), list(mp.items()), list(mp.values()), mp == {"a": 1, "b": 2})
print(mp.keys(), type(mp.items()).__name__, ("a", 1) in mp.items(), 2 in mp.values(), mp.keys() & {"a", "q"}, len(mp.values()))
print(Mapping.__reversed__, isinstance(mp.keys(), Set), isinstance(mp.values(), Set))


class MMap(MutableMapping):
    def __init__(self):
        self.d = {}

    def __getitem__(self, k):
        return self.d[k]

    def __setitem__(self, k, v):
        self.d[k] = v

    def __delitem__(self, k):
        del self.d[k]

    def __iter__(self):
        return iter(self.d)

    def __len__(self):
        return len(self.d)


mm = MMap()
mm.update({"x": 1}, y=2)
mm.update([("z", 3)])
print(dict(mm), mm.setdefault("w", 4), mm.pop("x"), mm.pop("q", None), mm.popitem(), dict(mm))
err(lambda: mm.pop("q"))
mm.clear()
print(len(mm))
err(lambda: Mapping())
err(lambda: MutableSequence())


class Half(Sequence):
    def __len__(self):
        return 0


err(lambda: Half())
print(Callable[[int, str], bool], Callable[..., int], Callable[[], None], Callable[[int], list[str]])
cg = Callable[[int, str], bool]
print(cg.__args__, cg.__origin__, type(cg).__name__, Iterable[int], Mapping[str, int], Iterable[int].__origin__ is Iterable)
err(lambda: Callable[int, str])
err(lambda: Callable[int])
print(isinstance(len, Callable), callable(Callable), Iterator.__iter__.__qualname__, sorted(cabc.__all__)[:5])


class It(Iterator):
    def __init__(self):
        self.n = 0

    def __next__(self):
        self.n += 1
        if self.n > 3:
            raise StopIteration
        return self.n


print(list(It()), iter(It()).__class__.__name__)
