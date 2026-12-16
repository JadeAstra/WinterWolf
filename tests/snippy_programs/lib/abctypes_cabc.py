# collections.abc as CPython 3.14 gives it: the one-method ABCs answering by what the classes of a
# class's MRO hold (None refusing), only for themselves and not for their subclasses; and every
# mixin method on user classes, with the calls each makes to the user's methods logged, so that
# the order and number of calls is CPython's: Sequence, MutableSequence, Set, MutableSet,
# Mapping, MutableMapping, the views, Iterator, Generator, Coroutine, AsyncIterator and
# AsyncGenerator; Set's comparisons, operators with sets, frozensets and other iterables, and
# _hash; Mapping's equality.
import collections.abc as cabc
from collections.abc import *

log = []


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


def show(label, f):
    log.clear()
    try:
        r = f()
        print(label, "->", r, log)
    except Exception as e:
        print(label, "->", type(e).__name__ + ":", e, log)


# ---- The hooks ----
def meth(self, *a):
    return 0


names = ["__hash__", "__iter__", "__next__", "__reversed__", "__len__", "__contains__", "__call__", "__await__", "send", "throw",
         "close", "__aiter__", "__anext__", "asend", "athrow", "aclose", "__buffer__", "__getitem__"]
oneabcs = [Hashable, Iterable, Iterator, Reversible, Sized, Container, Collection, Callable, Awaitable, Coroutine, AsyncIterable,
           AsyncIterator, AsyncGenerator, Generator, Buffer, Sequence, Mapping, Set]
import random

rng = random.Random(5)
for i in range(40):
    chosen = [n for n in names if rng.random() < 0.45]
    nulled = [n for n in chosen if rng.random() < 0.15]
    ns = {n: (None if n in nulled else meth) for n in chosen}
    if "__hash__" not in chosen and rng.random() < 0.2:
        ns["__eq__"] = meth
    split = rng.random() < 0.5
    if split:
        half = dict(list(ns.items())[: len(ns) // 2])
        rest = dict(list(ns.items())[len(ns) // 2:])
        Base = type("B%d" % i, (), half)
        C = type("C%d" % i, (Base,), rest)
    else:
        C = type("C%d" % i, (), ns)
    print(C.__name__, sorted(ns), "".join("x" if issubclass(C, a) else "." for a in oneabcs))


class Over(Iterable):
    pass


class OnlyIter:
    def __iter__(self):
        return iter([])


print(issubclass(OnlyIter, Over), issubclass(OnlyIter, Iterable), issubclass(list, Over), issubclass(Over, Iterable))
err(lambda: Over())


class Blocked(OnlyIter):
    __iter__ = None


print(issubclass(Blocked, Iterable), isinstance(Blocked(), Iterable))
print(Iterable.__subclasshook__(OnlyIter), Iterable.__subclasshook__(int), Sized.__subclasshook__(list), Over.__subclasshook__(OnlyIter))
print(Collection.__subclasshook__(list), Reversible.__subclasshook__(dict), Iterator.__subclasshook__(type(iter([]))))
print(Hashable.__subclasshook__(list), Hashable.__subclasshook__(tuple), Generator.__subclasshook__(list))


# ---- Sequence ----
class LSeq(Sequence):
    def __init__(self, items):
        self.items = list(items)

    def __getitem__(self, i):
        log.append(("get", i))
        return self.items[i]

    def __len__(self):
        log.append("len")
        return len(self.items)


s = LSeq([5, 6, 7, 6])
show("iter", lambda: list(iter(s)))
show("contains", lambda: 6 in s)
show("contains no", lambda: 9 in s)
show("reversed", lambda: list(reversed(s)))
show("index", lambda: s.index(6))
show("index start", lambda: s.index(6, 2))
show("index neg", lambda: s.index(6, -2))
show("index neg big", lambda: s.index(5, -10))
show("index stop", lambda: s.index(7, 0, 2))
show("index stop neg", lambda: s.index(7, 0, -1))
show("index none", lambda: s.index(7, None, None))
show("index missing", lambda: s.index(9))
show("index far", lambda: s.index(5, 10))
show("index bad", lambda: s.index(5, "a"))
show("index float", lambda: s.index(5, 1.5))
show("count", lambda: s.count(6))
show("len", lambda: len(s))
show("bool", lambda: bool(s))
print(Sequence.__abstractmethods__ == frozenset({"__getitem__", "__len__"}), Sequence.__reversed__.__qualname__)
err(lambda: Sequence.__getitem__(s, 0))
err(lambda: Sequence.__len__(s))


class Endless(Sequence):
    def __getitem__(self, i):
        if i > 5:
            raise IndexError
        return i * 2

    def __len__(self):
        raise RuntimeError("no len")


print([x for x in Endless()], 8 in Endless(), Endless().index(6))
err(lambda: Endless().count(2))
err(lambda: list(reversed(Endless())))


# ---- MutableSequence ----
class LMSeq(MutableSequence):
    def __init__(self, items=()):
        self.items = list(items)

    def __getitem__(self, i):
        log.append(("get", i))
        return self.items[i]

    def __setitem__(self, i, v):
        log.append(("set", i, v))
        self.items[i] = v

    def __delitem__(self, i):
        log.append(("del", i))
        del self.items[i]

    def __len__(self):
        log.append("len")
        return len(self.items)

    def insert(self, i, v):
        log.append(("insert", i, v))
        self.items.insert(i, v)

    def __repr__(self):
        return "LM%r" % (self.items,)


m = LMSeq([1, 2, 3])
show("append", lambda: m.append(4))
show("extend", lambda: m.extend([5, 6]))
m.extend(m)
show("now", lambda: m.items)
show("pop", lambda: m.pop())
show("pop 0", lambda: m.pop(0))
show("pop kw", lambda: m.pop(index=1))
show("remove", lambda: m.remove(4))
show("remove missing", lambda: m.remove(99))
show("reverse", lambda: m.reverse())
show("iadd", lambda: m.__iadd__([7]))
show("clear", lambda: m.clear())
show("pop empty", lambda: m.pop())
m2 = LMSeq("abcde")
show("reverse odd", lambda: m2.reverse())
m2 += "xy"
print(m2)
show("extend gen", lambda: m2.extend(c for c in "pq"))
err(lambda: m2.extend(5))
err(lambda: MutableSequence.insert(m2, 0, 1))
err(lambda: MutableSequence.__setitem__(m2, 0, 1))
err(lambda: MutableSequence.__delitem__(m2, 0))
print(sorted(MutableSequence.__abstractmethods__))


# ---- Set ----
class LSet(Set):
    def __init__(self, items=()):
        self.items = []
        for x in items:
            if x not in self.items:
                self.items.append(x)

    def __contains__(self, x):
        log.append(("in", x))
        return x in self.items

    def __iter__(self):
        log.append("iter")
        return iter(self.items)

    def __len__(self):
        log.append("len")
        return len(self.items)

    def __repr__(self):
        return "LS%r" % (self.items,)


a = LSet([1, 2, 3])
b = LSet([2, 3, 4])
for label, f in [("le", lambda: a <= b), ("lt", lambda: a < b), ("ge", lambda: a >= b), ("gt", lambda: a > b), ("eq", lambda: a == b),
                 ("ne", lambda: a != b), ("le self", lambda: a <= LSet([3, 2, 1])), ("lt small", lambda: LSet([2]) < a),
                 ("gt small", lambda: a > LSet([2])), ("ge set", lambda: a >= {1, 2}), ("le set", lambda: a <= {1, 2, 3, 4}),
                 ("set le", lambda: {1} <= a), ("set lt", lambda: {1} < a), ("set eq", lambda: {1, 2, 3} == a), ("eq frozen", lambda: a == frozenset([1, 2, 3])),
                 ("le list", lambda: a <= [1, 2, 3]), ("eq list", lambda: a == [1, 2, 3]), ("ne list", lambda: a != [1, 2, 3]),
                 ("and", lambda: a & b), ("rand", lambda: {2, 9} & a), ("and list", lambda: a & [3, 3, 1]), ("rand list", lambda: [3, 3, 1] & a),
                 ("or", lambda: a | b), ("ror", lambda: {9} | a), ("or list", lambda: a | [4, 1]), ("ror list", lambda: [4, 1] | a),
                 ("sub", lambda: a - b), ("rsub", lambda: {1, 7} - a), ("sub list", lambda: a - [1]), ("rsub list", lambda: [1, 7, 7] - a),
                 ("xor", lambda: a ^ b), ("rxor", lambda: {1, 9} ^ a), ("xor list", lambda: a ^ [1, 9]), ("rxor list", lambda: [1, 9] ^ a),
                 ("and int", lambda: a & 3), ("or int", lambda: a | 3), ("sub int", lambda: a - 3), ("rsub int", lambda: 3 - a),
                 ("xor int", lambda: a ^ 3), ("lt int", lambda: a < 3), ("disjoint", lambda: a.isdisjoint([7, 8])),
                 ("disjoint no", lambda: a.isdisjoint([7, 2, 8])), ("disjoint int", lambda: a.isdisjoint(3)), ("hash", lambda: a._hash() == LSet([3, 1, 2])._hash()),
                 ("hash frozen", lambda: a._hash() == hash(frozenset([1, 2, 3]))), ("hash type", lambda: type(a._hash()).__name__),
                 ("unhashable", lambda: hash(a)), ("bool", lambda: bool(a)), ("and str", lambda: a & "ab")]:
    show(label, f)


class Wide(LSet):
    @classmethod
    def _from_iterable(cls, it):
        log.append("from")
        return frozenset(it)


w = Wide([1, 2])
show("wide and", lambda: w & [2, 3])
show("wide sub", lambda: w - [2])
show("wide rsub", lambda: [2, 5] - w)
show("wide xor", lambda: w ^ [2, 3])
show("wide or", lambda: w | [5])


class HSet(LSet):
    __hash__ = Set._hash


import random

rng = random.Random(11)
for i in range(60):
    pool = rng.choice([range(-5, 6), ["a", "b", "c", "dd", "", "zz"], [1.5, -0.0, 2**70, -1, -2, 10**20 + 1, True], [(1, 2), (), None, "t", 3]])
    xs = [rng.choice(list(pool)) for k in range(rng.randint(0, 6))]
    ys = [rng.choice(list(pool)) for k in range(rng.randint(0, 6))]
    h = HSet(xs)
    log.clear()
    print(sorted(map(repr, h.items)), hash(h) == hash(frozenset(xs)), h._hash(), hash(h) == HSet(reversed(xs))._hash(),
          sorted(map(repr, (h & ys).items)), sorted(map(repr, (h | ys).items)), sorted(map(repr, (h - ys).items)),
          sorted(map(repr, (h ^ set(ys)).items)), h <= set(ys), h < frozenset(ys), h == set(ys), h >= set(ys), h.isdisjoint(ys))
print(HSet()._hash(), HSet([0])._hash(), HSet([-1])._hash(), HSet([-1, -2])._hash(), HSet([2**61 - 1])._hash())


# ---- MutableSet ----
class LMSet(MutableSet):
    def __init__(self, items=()):
        self.items = list(items)

    def __contains__(self, x):
        log.append(("in", x))
        return x in self.items

    def __iter__(self):
        log.append("iter")
        return iter(list(self.items))

    def __len__(self):
        log.append("len")
        return len(self.items)

    def add(self, x):
        log.append(("add", x))
        if x not in self.items:
            self.items.append(x)

    def discard(self, x):
        log.append(("discard", x))
        if x in self.items:
            self.items.remove(x)

    def __repr__(self):
        return "LMS%r" % (self.items,)


ms = LMSet([1, 2, 3])
show("remove", lambda: ms.remove(2))
show("remove missing", lambda: ms.remove(9))
show("pop", lambda: ms.pop())
show("ior", lambda: ms.__ior__([5, 3]))
show("iand", lambda: ms.__iand__([3, 7]))
show("ixor", lambda: ms.__ixor__([3, 8, 8]))
show("ixor set", lambda: ms.__ixor__(LMSet([8, 1])))
show("isub", lambda: ms.__isub__([1]))
show("ixor self", lambda: ms.__ixor__(ms))
ms2 = LMSet([4, 5, 6])
show("isub self", lambda: ms2.__isub__(ms2))
ms3 = LMSet([4, 5, 6])
show("iand self", lambda: ms3.__iand__(ms3))
show("ior self", lambda: ms3.__ior__(ms3))
show("clear", lambda: ms3.clear())
show("pop empty", lambda: ms3.pop())
ms4 = LMSet([1])
ms4 |= [2]
ms4 &= {2, 3}
ms4 ^= [9]
ms4 -= [2]
print(ms4)
err(lambda: ms4.__ior__(5))
err(lambda: ms4.__iand__(5))
err(lambda: ms4.__ixor__(5))
err(lambda: ms4.__isub__(5))
err(lambda: MutableSet.add(ms4, 1))
err(lambda: MutableSet.discard(ms4, 1))
print(sorted(MutableSet.__abstractmethods__), sorted(Set.__abstractmethods__))


# ---- Mapping and its views ----
class LMap(Mapping):
    def __init__(self, d):
        self.d = dict(d)

    def __getitem__(self, k):
        log.append(("get", k))
        return self.d[k]

    def __iter__(self):
        log.append("iter")
        return iter(self.d)

    def __len__(self):
        log.append("len")
        return len(self.d)


mp = LMap({"a": 1, "b": 2})
for label, f in [("get", lambda: mp.get("a")), ("get missing", lambda: mp.get("z")), ("get default", lambda: mp.get("z", 5)),
                 ("get kw", lambda: mp.get("z", default=6)), ("in", lambda: "a" in mp), ("not in", lambda: "z" in mp),
                 ("keys", lambda: [k for k in mp.keys()]), ("items", lambda: [k for k in mp.items()]), ("values", lambda: [k for k in mp.values()]),
                 ("eq dict", lambda: mp == {"a": 1, "b": 2}), ("eq other", lambda: mp == {"a": 1}), ("eq map", lambda: mp == LMap({"b": 2, "a": 1})),
                 ("dict eq", lambda: {"a": 1, "b": 2} == mp), ("ne", lambda: mp != {"a": 1, "b": 2}), ("eq list", lambda: mp == [("a", 1)]),
                 ("keys repr", lambda: repr(mp.keys())[:14]), ("items len", lambda: len(mp.items())), ("values in", lambda: 2 in mp.values()),
                 ("values not in", lambda: 5 in mp.values()), ("items in", lambda: ("a", 1) in mp.items()), ("items wrong", lambda: ("a", 2) in mp.items()),
                 ("items missing", lambda: ("q", 1) in mp.items()), ("keys in", lambda: "b" in mp.keys()), ("keys and", lambda: mp.keys() & {"a", "x"}),
                 ("keys or", lambda: sorted(mp.keys() | ["c"])), ("keys sub", lambda: mp.keys() - {"a"}), ("keys eq", lambda: mp.keys() == {"a", "b"}),
                 ("items and", lambda: mp.items() & {("a", 1), ("b", 3)}), ("items eq", lambda: mp.items() == {("a", 1), ("b", 2)}),
                 ("keys le", lambda: mp.keys() <= {"a", "b", "c"}), ("reversed", lambda: reversed(mp)), ("len", lambda: len(mp)),
                 ("keys type", lambda: type(mp.keys() & {"a"}).__name__), ("items type", lambda: type(mp.items() | set()).__name__),
                 ("values eq", lambda: mp.values() == mp.values()), ("view mapping", lambda: mp.keys()._mapping is mp),
                 ("items in bad", lambda: 3 in mp.items()), ("items in short", lambda: ("a",) in mp.items()), ("items in long", lambda: ("a", 1, 2) in mp.items()),
                 ("keys hash", lambda: hash(mp.keys())), ("unhashable", lambda: hash(mp)), ("values set", lambda: isinstance(mp.values(), Set))]:
    show(label, f)
print(repr(KeysView({"q": 1})), repr(ItemsView({1: 2})), repr(ValuesView([1])), repr(MappingView("ab")), len(KeysView("abc")))
print(Mapping.__reversed__, Mapping.__hash__, MappingView.__slots__, KeysView.__slots__ if "__slots__" in KeysView.__dict__ else "-")
err(lambda: MappingView())
err(lambda: Mapping.__getitem__(mp, "a"))
print(type(KeysView(mp)).__name__, list(KeysView(mp)), list(ItemsView(mp)), list(ValuesView(mp)))


class LMMap(MutableMapping):
    def __init__(self, d=()):
        self.d = dict(d)

    def __getitem__(self, k):
        log.append(("get", k))
        return self.d[k]

    def __setitem__(self, k, v):
        log.append(("set", k, v))
        self.d[k] = v

    def __delitem__(self, k):
        log.append(("del", k))
        del self.d[k]

    def __iter__(self):
        log.append("iter")
        return iter(list(self.d))

    def __len__(self):
        log.append("len")
        return len(self.d)

    def __repr__(self):
        return "LMM%r" % (self.d,)


class KeysOnly:
    def keys(self):
        log.append("keys")
        return ["p", "q"]

    def __getitem__(self, k):
        log.append(("kget", k))
        return k * 2


mm = LMMap({"a": 1})
for label, f in [("update map", lambda: mm.update(LMap({"b": 2}))), ("update dict", lambda: mm.update({"c": 3})),
                 ("update keys", lambda: mm.update(KeysOnly())), ("update pairs", lambda: mm.update([("d", 4), ["e", 5]])),
                 ("update kw", lambda: mm.update(f=6)), ("update both", lambda: mm.update({"g": 7}, h=8)), ("update none", lambda: mm.update()),
                 ("update two", lambda: mm.update({}, {})), ("update bad pair", lambda: mm.update([(1, 2, 3)])), ("update int", lambda: mm.update(5)),
                 ("update self kw", lambda: mm.update(self=1)), ("update other kw", lambda: mm.update(other=2)),
                 ("setdefault", lambda: mm.setdefault("a", 9)), ("setdefault new", lambda: mm.setdefault("z", 9)), ("setdefault none", lambda: mm.setdefault("n")),
                 ("pop", lambda: mm.pop("a")), ("pop default", lambda: mm.pop("zz", 0)), ("pop missing", lambda: mm.pop("zz")),
                 ("pop kw", lambda: mm.pop("zz", default=1)), ("popitem", lambda: mm.popitem()), ("len", lambda: len(mm)),
                 ("clear", lambda: mm.clear()), ("popitem empty", lambda: mm.popitem()), ("setdefault kw", lambda: mm.setdefault("k", default=3))]:
    show(label, f)
print(sorted(MutableMapping.__abstractmethods__), sorted(Mapping.__abstractmethods__))


# ---- Iterators, generators, coroutines ----
class Count(Iterator):
    def __init__(self):
        self.n = 0

    def __next__(self):
        self.n += 1
        if self.n > 3:
            raise StopIteration
        return self.n


c = Count()
print(iter(c) is c, list(c), next(c, "done"))
err(lambda: Iterator.__next__(c))


class Gen(Generator):
    def __init__(self):
        self.sent = []

    def send(self, v):
        log.append(("send", v))
        self.sent.append(v)
        if len(self.sent) > 3:
            raise StopIteration(len(self.sent))
        return len(self.sent)

    def throw(self, typ, val=None, tb=None):
        log.append(("throw", typ.__name__ if isinstance(typ, type) else type(typ).__name__))
        if isinstance(typ, type) and issubclass(typ, GeneratorExit):
            raise typ
        return "thrown"


g = Gen()
show("next", lambda: next(g))
show("send", lambda: g.send(5))
show("list", lambda: list(g))
show("throw", lambda: g.throw(ValueError))
show("close", lambda: g.close())


class Stubborn(Gen):
    def throw(self, typ, val=None, tb=None):
        log.append("stubborn")
        return 1


show("stubborn close", lambda: Stubborn().close())


class Stops(Gen):
    def throw(self, typ, val=None, tb=None):
        log.append("stops")
        raise StopIteration


show("stops close", lambda: Stops().close())


class Other(Gen):
    def throw(self, typ, val=None, tb=None):
        raise KeyError("k")


show("other close", lambda: Other().close())
show("base throw", lambda: Generator.throw(g, ValueError))
show("base throw inst", lambda: Generator.throw(g, ValueError("v")))
show("base throw val", lambda: Generator.throw(g, ValueError, "w"))
show("base throw val inst", lambda: Generator.throw(g, ValueError, ValueError("x")))
show("base send", lambda: Generator.send(g, 1))
print(sorted(Generator.__abstractmethods__), isinstance(g, Iterator), iter(g) is g)


class Co(Coroutine):
    def send(self, v):
        return v

    def throw(self, typ, val=None, tb=None):
        log.append(("co throw", typ.__name__))
        raise typ

    def __await__(self):
        return iter([1, 2])


co = Co()
show("co close", lambda: co.close())
show("co base throw", lambda: Coroutine.throw(co, KeyError))
show("co base send", lambda: Coroutine.send(co, 3))
show("co await", lambda: list(co.__await__()))
show("await base", lambda: list(Awaitable.__await__(co)))
print(sorted(Coroutine.__abstractmethods__), isinstance(co, Awaitable), issubclass(Co, Awaitable))


class AIt(AsyncIterator):
    def __init__(self):
        self.n = 0

    async def __anext__(self):
        self.n += 1
        if self.n > 2:
            raise StopAsyncIteration
        return self.n


import asyncio


async def main():
    out = []
    async for v in AIt():
        out.append(v)
    ai = AIt()
    print(out, ai.__aiter__() is ai)


asyncio.run(main())


class AGen(AsyncGenerator):
    async def asend(self, v):
        log.append(("asend", v))
        if v == "stop":
            raise StopAsyncIteration
        return v

    async def athrow(self, typ, val=None, tb=None):
        log.append(("athrow", typ.__name__))
        raise typ


async def main2():
    ag = AGen()
    log.clear()
    print(await ag.__anext__(), await ag.asend(4), log)
    log.clear()
    print(await ag.aclose(), log)
    try:
        await AsyncGenerator.athrow(ag, KeyError)
    except KeyError as e:
        print("KeyError", repr(e))
    try:
        await AsyncGenerator.asend(ag, 1)
    except StopAsyncIteration as e:
        print("StopAsyncIteration", repr(e))


asyncio.run(main2())
print(sorted(AsyncGenerator.__abstractmethods__), sorted(AsyncIterator.__abstractmethods__), Buffer.__abstractmethods__)

print([n for n in cabc.__all__], cabc.Set.__module__, cabc.MutableMapping.__qualname__, type(Callable).__name__)
