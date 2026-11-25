# A port of Snips' SnippyLanguageTest.kt (the Snippy plan, part 5.4, step 5): bitwise precedence,
# round, the collections.abc mixins, isinstance/iter/next, exact floats, the collection cap and the
# sandbox's builtins. Where Snips' answer is not Python's, Python's answer is the one kept.
from collections.abc import MutableSequence, MutableMapping, MutableSet, Iterator, Iterable


def err(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__, e)


print("-- bitwiseOperatorsTakePythonPrecedence")
print(repr(1 + 2 << 1))
print(repr(6 & 3 << 1 >> 2))
print(repr(1 | 2 ^ 3 & 1))
print(repr(1 | 2 == 3))
print(repr(-1 << 3))

print("-- roundRoundsLikePython")
print(repr(round(2.5)))
print(repr(round(3.5)))
print(repr(round(-2.5)))
print(repr(round(3.14159, 2)))
print(repr(round(2.7) == 3 and isinstance(round(2.7), int)))

print("-- everyAbcMixinSuppliesItsMethods")
# Snips has the collections.abc classes as builtins; Python imports them (above).
class L0(MutableSequence):
    def __init__(self):
        self.xs = []
    def __len__(self):
        return len(self.xs)
    def __getitem__(self, i):
        return self.xs[i]
    def insert(self, i, x):
        self.xs.insert(i, x)
err(L0)  # as written; Snips makes it, Python needs __setitem__ and __delitem__ too
class L(L0):
    def __setitem__(self, i, x):
        self.xs[i] = x
    def __delitem__(self, i):
        del self.xs[i]
l = L()
l.append(1)
l.extend([2, 3])
print(repr(l.xs))
print(repr(2 in l))

class M0(MutableMapping):
    def __init__(self):
        self.d = {}
    def __getitem__(self, k):
        return self.d[k]
    def __setitem__(self, k, v):
        self.d[k] = v
    def __iter__(self):
        return iter(self.d)
    def __len__(self):
        return len(self.d)
err(M0)  # as written; Snips makes it, Python needs __delitem__ too
class M(M0):
    def __delitem__(self, k):
        del self.d[k]
m = M()
m["a"] = 1
m.update({"b": 2})
m.setdefault("c", 3)
m.setdefault("a", 99)
# Snips shows the views as lists; Python's views show the mapping's address, so they are listed.
print(repr(list(m.keys())))
print(repr(list(m.values())))
print(repr(list(m.items())))
print(repr(m.get('z', 0)))
print(repr('b' in m))

class S0(MutableSet):
    def __init__(self):
        self.xs = []
    def __iter__(self):
        return iter(self.xs)
    def __len__(self):
        return len(self.xs)
    def add(self, x):
        if x not in self.xs:
            self.xs.append(x)
err(S0)  # as written; Snips makes it, Python needs __contains__ and discard too
class S(S0):
    def __contains__(self, x):
        return x in self.xs
    def discard(self, x):
        if x in self.xs:
            self.xs.remove(x)
s = S()
# Snips: s.update([1, 2, 2, 3]) adds each; Python's MutableSet has no update (|= is its way).
err(lambda: s.update([1, 2, 2, 3]))
s |= [1, 2, 2, 3]
print(repr(s.xs))
# Snips: s.issubset(...) and s.isdisjoint(...); Python's Set has isdisjoint but no issubset (<= is its way).
err(lambda: s.issubset([1, 2, 3, 4]))
print(repr(s <= {1, 2, 3, 4}))
print(repr(s.isdisjoint([7, 8])))
print(repr(3 in s))

class Count(Iterator):
    def __init__(self):
        self.n = 0
    def __next__(self):
        self.n = self.n + 1
        if self.n > 3:
            raise StopIteration()
        return self.n
c = Count()
print(repr(list(c)))
c = Count()
print(repr(isinstance(c, Iterable)))

print("-- isinstanceKnowsTheBuiltinTypesAndIterAndNextWork")
print(repr(isinstance(3, int) and isinstance(2.5, float) and isinstance('a', str)))
print(repr(isinstance([1], list) and isinstance({}, dict) and isinstance((1,), tuple)))
print(repr(isinstance(True, int) and isinstance(True, bool)))
print(repr(isinstance(3, str) or isinstance('3', int) or isinstance(1.0, int)))
print(repr(isinstance(3, (str, int))))
it = iter([1, 2, 3])
print(repr([next(it), next(it)]))
it = iter([])
print(repr(next(it, 'done')))
print(repr(list(iter({'a': 1, 'b': 2}))))

print("-- snippyFloatsCompareExactlyWhereACellIsFuzzy")
print(repr(0.1 + 0.2 == 0.3))
# Snips: a cell's =0.1 + 0.2 = 0.3 is TRUE (fuzzy); there is no cell here, only Python's exact answer.

print("-- aCollectionPastTheCapIsRefused")
# Snips: with maxCollection = 10, the last three are errors; Python has no cap, so they are made.
print(repr(len([0] * 10)))
print(repr(len([0] * 11)))
xs = []
for i in range(20):
    xs.append(i)
print(repr(len(xs)))
print(repr(len([i for i in range(20)])))

print("-- theBuiltinsOfferNoWayOut")
# Snips: none of these names is there, each is an error. Python has them; the ones that would
# touch files, processes or the console are only looked at, never called. What Snips means, that
# none reaches outside, is a safe script on the VM: tests/snippy_snips_host.ww runs each there, and
# eval, exec, compile, subprocess and socket, which Snippy leaves out, with them.
err(lambda: callable(open))
err(lambda: __import__('os').__name__)
err(lambda: type(globals()).__name__)
err(lambda: type(locals()).__name__)
err(lambda: getattr(1, 'real'))
err(lambda: callable(input))
err(lambda: callable(breakpoint))
try:
    import os
    print(repr(callable(os.system)))
except Exception as e:
    print(type(e).__name__, e)
