# itertools.groupby: groups sharing the underlying iterator, what each next() pulls from it, and
# when the key function is called.
from itertools import groupby

log = []
def source(items):
    for x in items:
        log.append('pull %r' % (x,))
        yield x
def key(x):
    log.append('key %r' % (x,))
    return x // 10

def show(title, steps):
    log.clear()
    print('--', title)
    for s in steps:
        try:
            r = s()
        except StopIteration:
            r = 'StopIteration'
        except Exception as e:
            r = type(e).__name__ + ': ' + str(e)
        print('  ', repr(r) if not isinstance(r, list) else r, '|', ', '.join(log))
        log.clear()

data = [1, 2, 11, 12, 13, 21, 3, 4]
g = groupby(source(data), key)
show('outer only', [lambda: next(g)[0] for i in range(6)])

g = groupby(source(data), key)
first = []
def take_group():
    k, grp = next(g)
    first.append(grp)
    return k
show('a group after the outer moved on', [take_group, take_group, lambda: list(first[0]), lambda: list(first[1]), take_group, lambda: next(first[2]), lambda: list(first[2]), lambda: list(first[2])])

g = groupby(source(data), key)
show('group partly read, then the outer', [lambda: next(g)[0], lambda: None, lambda: next(g)[0]])
g = groupby(source(data), key)
k, grp = next(g)
show('read a group bit by bit', [lambda: next(grp), lambda: next(grp), lambda: next(grp), lambda: next(g)[0], lambda: next(grp)])

g = groupby(source(data), key)
k, grp = next(g)
show('group first, then the outer', [lambda: next(grp), lambda: next(g)[0], lambda: next(g)[0]])

g = groupby(source([]), key)
show('empty', [lambda: next(g), lambda: next(g)])
g = groupby(source([5]), key)
holder = []
show('one item', [lambda: holder.append(next(g)) or holder[0][0], lambda: list(holder[0][1]), lambda: next(g), lambda: list(holder[0][1])])
g = groupby(source([5, 6]), key)
k, grp = next(g)
show('outer exhausted while the group is live', [lambda: next(g), lambda: list(grp)])

print([(k, list(v)) for k, v in groupby('aaabccdaa')])
print([k for k, v in groupby('aaabccdaa')])
print([(k, len(list(v))) for k, v in groupby([1, 1.0, True, 2, 2.0], key=None)])
print([(k, list(v)) for k, v in groupby(iterable=[1, 2, 3, 4, 5], key=lambda x: x % 2)])
print(list(groupby([])))
groups = list(groupby('aabb'))
print([(k, list(v)) for k, v in groups])

class Odd:
    def __init__(self, v): self.v = v
    def __eq__(self, other):
        log.append('eq')
        return self.v == other.v
    def __repr__(self): return 'Odd(%r)' % self.v
log.clear()
print([(k, list(v)) for k, v in groupby([Odd(1), Odd(1), Odd(2)])], log)
class NeverEq:
    def __eq__(self, other): return False
    def __repr__(self): return 'N'
print([(k, list(v)) for k, v in groupby([NeverEq()] * 3)])

def badkey(x):
    if x == 3:
        raise ValueError('key of 3')
    return x
g = groupby([1, 1, 3, 4], badkey)
k, grp = next(g)
show('a key that raises', [lambda: list(grp), lambda: next(g)[0], lambda: next(g), lambda: next(g)])
def badsource():
    yield 1
    yield 1
    raise KeyError('source')
g = groupby(badsource())
k, grp = next(g)
show('a source that raises', [lambda: next(grp), lambda: next(grp), lambda: next(grp), lambda: next(g)])

for args, kw in [((), {}), ((5,), {}), (([1],), {'x': 1}), (([1], None, 3), {}), (([1],), {'key': 5})]:
    try:
        r = groupby(*args, **kw)
        print(type(r).__name__, [(k, list(v)) for k, v in r])
    except TypeError as e:
        print('TypeError:', e)
g = groupby('ab')
k, grp = next(g)
print(type(g).__name__, type(grp).__name__, iter(g) is g, iter(grp) is grp)

# A group read inside the key function's calls, and a groupby fed from itself.
it = iter([1, 2, 3, 4, 5, 6])
g = groupby(it, lambda x: x < 4)
k, grp = next(g)
print(k, next(it), list(grp), next(g)[0], list(it))

# Which side of == each comparison puts the group's key on.
class Side:
    def __init__(self, v): self.v = v
    def __eq__(self, other):
        log.append('%s==%s' % (self.v, other.v))
        return self.v[0] == other.v[0]
    def __repr__(self): return self.v
log.clear()
g = groupby([Side('a1'), Side('a2'), Side('b1'), Side('b2'), Side('c1')])
k, grp = next(g)
print(k, next(grp), next(grp), log)
log.clear()
print(next(g)[0], log)
log.clear()
print(next(g)[0], log)
log.clear()
k, grp = next(groupby([Side('x1'), Side('x2'), Side('y1')]))
print(list(grp), log)
for args, kw in [(([1],), {'iterable': [2]}), (([1], None), {'key': None}), ((), {'key': None}), ((), {'iterable': 'ab', 'key': None}), (([1], None), {'iterable': 2})]:
    try:
        print([(k, list(v)) for k, v in groupby(*args, **kw)])
    except TypeError as e:
        print('TypeError:', e)
