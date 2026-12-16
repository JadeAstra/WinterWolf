# functools: total_ordering (which methods it makes from which, the calls each makes, and
# NotImplemented), and lru_cache's keys (which calls share an entry, typed or not) and cache_info.
import functools
from functools import total_ordering, lru_cache, cache

log = []
ROOTS = ['__lt__', '__le__', '__gt__', '__ge__']

def make(roots, result, eq):
    ns = {}
    for r in roots:
        def m(self, other, r=r):
            log.append(r)
            return result
        ns[r] = m
    def ne(self, other):
        log.append('__ne__')
        return not eq if eq is not NotImplemented else NotImplemented
    def eqf(self, other):
        log.append('__eq__')
        return eq
    ns['__eq__'] = eqf
    ns['__ne__'] = ne
    ns['__hash__'] = None
    return total_ordering(type('K', (), ns))

OPS = {'__lt__': lambda a, b: a < b, '__le__': lambda a, b: a <= b, '__gt__': lambda a, b: a > b, '__ge__': lambda a, b: a >= b}
for roots in [['__lt__'], ['__le__'], ['__gt__'], ['__ge__'], ['__lt__', '__gt__'], ['__ge__', '__le__'], ['__gt__', '__ge__'], ROOTS]:
    for result in [True, False, 0, 3, '', 'x', NotImplemented, None]:
        for eq in [True, False]:
            K = make(roots, result, eq)
            made = sorted(op for op in ROOTS if op not in roots)
            out = []
            for op in ROOTS:
                log.clear()
                # A direct call of the method (NotImplemented comes back as it is).
                try:
                    r = getattr(K, op)(K(), K())
                except Exception as e:
                    r = type(e).__name__
                out.append(f"{op[2:4]}={r!r}:{','.join(x[2:4] for x in log)}")
            print(roots, repr(result), eq, ' '.join(out))

# The operators themselves, with a NotImplemented root: the reflected method is tried.
@total_ordering
class N:
    def __init__(self, v): self.v = v
    def __lt__(self, other):
        if not isinstance(other, N): return NotImplemented
        return self.v < other.v
    def __eq__(self, other):
        if not isinstance(other, N): return NotImplemented
        return self.v == other.v
    __hash__ = None
for a, b in [(N(1), N(2)), (N(2), N(1)), (N(1), N(1))]:
    print(a < b, a <= b, a > b, a >= b, a == b, a != b)
for op in [lambda: N(1) < 5, lambda: N(1) <= 5, lambda: N(1) > 5, lambda: N(1) >= 5, lambda: 5 < N(1), lambda: 5 >= N(1)]:
    try:
        print(op())
    except TypeError as e:
        print("TypeError:", e)
print(N.__le__(N(1), 5), N.__gt__(N(1), 5), N.__ge__(N(1), 5))

# Which methods count as defined: inherited ones count, object's do not.
class Base:
    def __gt__(self, other): return 'base-gt'
@total_ordering
class Sub(Base):
    pass
print(sorted(k for k in ('__lt__', '__le__', '__gt__', '__ge__') if k in Sub.__dict__))
@total_ordering
class Sub2(Base):
    def __le__(self, other): return True
print(sorted(k for k in ('__lt__', '__le__', '__gt__', '__ge__') if k in Sub2.__dict__))
class Plain: pass
for cls in [Plain, type('E', (), {'__eq__': lambda s, o: True})]:
    try:
        total_ordering(cls)
    except ValueError as e:
        print("ValueError:", e)
try:
    total_ordering(5)
except Exception as e:
    print(type(e).__name__)
class LtNone:
    __lt__ = None
try:
    total_ordering(LtNone)
    print(sorted(k for k in ('__lt__', '__le__', '__gt__', '__ge__') if k in LtNone.__dict__))
except Exception as e:
    print(type(e).__name__, e)
print(total_ordering(N) is N)
@total_ordering
class S(str):
    pass
print(sorted(k for k in ('__lt__', '__le__', '__gt__', '__ge__') if k in S.__dict__), S('a') < S('b'))
@total_ordering
class Num(int):
    def __lt__(self, other): return 'own-lt'
print(sorted(k for k in ('__lt__', '__le__', '__gt__', '__ge__') if k in Num.__dict__), Num(1) > Num(0))

# ---- lru_cache keys ----
calls = []
def counting(typed, maxsize=None):
    @lru_cache(maxsize=maxsize, typed=typed)
    def f(*args, **kw):
        calls.append((args, tuple(sorted(kw.items()))))
        return len(calls)
    return f

for typed in [False, True]:
    f = counting(typed)
    calls.clear()
    seq = [((1,), {}), ((1.0,), {}), ((True,), {}), ((1,), {}), (('1',), {}), ((), {'a': 1}), ((), {'a': 1.0}),
           ((), {'a': 1, 'b': 2}), ((), {'b': 2, 'a': 1}), ((1, 2), {}), (((1, 2),), {}), ((1,), {'b': 2}),
           ((1, 'b', 2), {}), ((1, 2.0), {}), ((frozenset([1]),), {}), ((None,), {}), ((None,), {}),
           ((2**70,), {}), ((float(2**70),), {}), ((-0.0,), {}), ((0,), {}), ((0.0,), {}), ((False,), {}),
           (('a', 'b'), {}), (('a',), {'b': 'b'}), ((1+0j,), {}), ((1,), {})]
    out = []
    for args, kw in seq:
        out.append(f(*args, **kw))
    print('typed' if typed else 'untyped', out, f.cache_info())
    try:
        f([1])
    except TypeError as e:
        print("TypeError:", e)
    try:
        f(a={})
    except TypeError as e:
        print("TypeError:", e)
    print(f.cache_info(), f.cache_parameters())
    f.cache_clear()
    print(f.cache_info())

# A key whose tuple looks like a flattened keyword call.
@lru_cache
def g(*args, **kw):
    calls.append(1)
    return (args, kw)
calls.clear()
print(g(1, 'a', 2), g(1, a=2), g(1, 'a', 2), g(1, a=2), len(calls))

# maxsize and order of eviction
for maxsize in [0, 1, 2, 3, -5]:
    f = counting(False, maxsize)
    calls.clear()
    out = [f(x) for x in [1, 2, 1, 3, 1, 2, 4, 1, 3]]
    print(maxsize, out, f.cache_info(), f.cache_parameters())

# Hashing done once per call: an object counting its hashes.
class H:
    hashes = 0
    def __init__(self, v): self.v = v
    def __hash__(self):
        H.hashes += 1
        return hash(self.v)
    def __eq__(self, other):
        return isinstance(other, H) and self.v == other.v
@lru_cache(maxsize=None)
def h1(x): return x.v
@lru_cache(maxsize=None)
def h2(x, y=0): return x.v
for fn, args in [(h1, (H(1),)), (h1, (H(1),)), (h2, (H(1), 2)), (h2, (H(1), 2))]:
    H.hashes = 0
    fn(*args)
    print(fn.__name__, H.hashes, fn.cache_info().hits)

# A cache entry made by a recursive call of the same key during the call.
@lru_cache(maxsize=2)
def rec(n):
    if n > 0:
        rec(n - 1)
    return n
print([rec(n) for n in [3, 3, 0, 5]], rec.cache_info())

# Arguments of lru_cache itself.
for args, kw in [((), {}), ((None,), {}), ((10, True), {}), ((), {'maxsize': 4, 'typed': 1}), (('x',), {}),
                 ((1.5,), {}), ((), {'size': 3}), ((-1,), {}), ((True,), {})]:
    try:
        d = lru_cache(*args, **kw)
        w = d(lambda x: x)
        print(args, kw, w.cache_parameters(), w(3), w.cache_info())
    except TypeError as e:
        print(args, kw, "TypeError:", e)
w = lru_cache(lambda x: x * 2)
print(w(4), w.cache_info(), w.cache_parameters())
try:
    lru_cache(maxsize=4)(5)
except TypeError as e:
    print("TypeError:", e)
c = cache(lambda: 7)
print(c(), c(), c.cache_info(), c.cache_parameters())
print(type(c.cache_info()).__name__, c.cache_info()._fields, c.cache_info().hits)

# The same key cached by a call inside the call: which value stays, and what is returned.
for maxsize in [None, 10, 1]:
    depth = [0]
    @lru_cache(maxsize=maxsize)
    def inner(n):
        depth[0] += 1
        d = depth[0]
        if d == 1:
            inner(n)
        return 'depth%d' % d
    print(maxsize, inner(1), inner(1), inner.cache_info())
    depth[0] = 0
    @lru_cache(maxsize=maxsize)
    def inner2(n):
        depth[0] += 1
        d = depth[0]
        if d == 1:
            inner2(n)
            inner2(n + 1)
        return 'depth%d' % d
    print(maxsize, inner2(1), inner2(2), inner2(1), inner2.cache_info())

# An exception in the call caches nothing.
@lru_cache(maxsize=4)
def boom(x):
    calls.append(x)
    raise ValueError(x)
calls.clear()
for i in range(2):
    try:
        boom(1)
    except ValueError as e:
        print("ValueError", e)
print(boom.cache_info(), calls)

# The wrapper's attributes.
@lru_cache
def named(a, b=2):
    "doc of named"
    return a + b
print(named.__name__, named.__qualname__, named.__doc__, named.__wrapped__(1), named(1), named(1, 2), named(1, b=2), named(a=1, b=2), named.cache_info())
class Meth:
    @lru_cache(maxsize=None)
    def m(self, x):
        return x * 2
    __hash__ = object.__hash__
mm = Meth()
print(mm.m(2), mm.m(2), Meth.m.cache_info(), Meth.m(mm, 2), Meth.m.cache_info())

ident = lambda x: x
for args, kw in [((ident,), {'typed': 1}), ((ident, True), {}), ((ident, 1), {}), ((ident,), {'typed': True}), ((), {'maxsize': ident}),
                 ((True,), {'typed': 'yes'}), ((2**70,), {}), ((-2**70,), {}), ((None, None), {}), ((5, 6, 7), {}), ((), {'typed': True})]:
    try:
        r = lru_cache(*args, **kw)
        print(len(args), kw if 'maxsize' not in kw else 'maxsize=ident', 'wrapper' if hasattr(r, 'cache_parameters') else 'decorator', r.cache_parameters() if hasattr(r, 'cache_parameters') else '-')
        if not hasattr(r, 'cache_parameters'):
            w = r(ident)
            print('  ', w.cache_parameters(), w.cache_info(), w(5), w(5), w.cache_info())
    except Exception as e:
        print(len(args), kw, type(e).__name__, e)
