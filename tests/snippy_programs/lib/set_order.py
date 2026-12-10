# The order of a set's members (as iteration, printing and pop() give it) and frozenset's hash,
# against CPython's, after every kind of change: made from many sources, grown, shrunk, members
# taken away and put back, and each operator and method; the steps drawn by a generator of our
# own (a fixed linear congruential sequence) over ints, negative and large ones, floats, strings,
# tuples and frozensets.
seed = 20261211


def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n


def value():
    kind = draw(9)
    if kind < 3:
        return draw(64) - 8
    if kind == 3:
        return draw(1 << 40) * (1 if draw(2) else -1)
    if kind == 4:
        return draw(2000) / 8
    if kind == 5:
        return "s" + str(draw(40))
    if kind == 6:
        return (draw(5), "t" + str(draw(4)))
    if kind == 7:
        return 2 ** draw(70) + draw(3) - 1
    return frozenset(range(draw(4)))


def source():
    n = draw(30)
    k = draw(4)
    items = [value() for _ in range(n)]
    if k == 0:
        return items
    if k == 1:
        return set(items)
    if k == 2:
        return frozenset(items)
    return dict.fromkeys(items)


def show(label, s):
    print(label, list(s), len(s))


for case in range(40):
    a = set(source())
    b = set(source())
    for step in range(12):
        op = draw(22)
        try:
            if op == 0:
                a.add(value())
            elif op == 1:
                a.discard(value())
            elif op == 2 and a:
                print("pop", a.pop())
            elif op == 3:
                a.update(source())
            elif op == 4:
                a = a | b
            elif op == 5:
                a = a & b
            elif op == 6:
                a = a - b
            elif op == 7:
                a = a ^ b
            elif op == 8:
                a |= b
            elif op == 9:
                a &= b
            elif op == 10:
                a -= b
            elif op == 11:
                a ^= b
            elif op == 12:
                a = a.union(source(), source())
            elif op == 13:
                a = a.intersection(source())
            elif op == 14:
                a = a.difference(source(), source())
            elif op == 15:
                a = a.symmetric_difference(source())
            elif op == 16:
                a.intersection_update(source())
            elif op == 17:
                a.difference_update(source())
            elif op == 18:
                a.symmetric_difference_update(source())
            elif op == 19:
                a = a.copy()
                for _ in range(draw(40)):
                    a.add(value())
            elif op == 20:
                for x in list(a)[: draw(len(a) + 1)]:
                    a.remove(x)
            else:
                b, a = a, set(b)
        except KeyError as e:
            print("KeyError", e)
        show(op, a)
    f = frozenset(a)
    print("hash", hash(f), hash(frozenset(b)), f == frozenset(list(a)), hash(f) == hash(frozenset(reversed(list(a)))))
    print("str", a, {x for x in b if isinstance(x, int)})

# Large sets: growth past every size, then emptied in steps and refilled.
s = set()
for k in range(5000):
    s.add((k * 7919) % 100003)
    if k % 499 == 0:
        print(k, list(s)[:20], len(s))
for k in range(0, 5000, 3):
    s.discard((k * 7919) % 100003)
print(list(s)[:40], len(s))
while len(s) > 1000:
    s.pop()
print(list(s)[:40], len(s))
for k in range(3000):
    s.add(-k)
print(list(s)[:40], len(s), hash(frozenset(s)))
print(hash(frozenset()), hash(frozenset([0])), hash(frozenset([-1])), hash(frozenset([(1, 2)])))
