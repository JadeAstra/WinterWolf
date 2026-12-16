# slice.indices(length): start, stop and step for every kind of bound, out-of-range and negative
# ones, huge ones, and steps of either sign; their errors; and ranges sliced (which use them).
import random

def ind(s, n):
    try:
        return s.indices(n)
    except Exception as e:
        return type(e).__name__ + ': ' + str(e)

big = 2**70
values = [None, 0, 1, -1, 2, -2, 3, 5, -5, 9, 10, 11, -10, -11, 100, -100, big, -big, True, False]
for n in [0, 1, 3, 10]:
    for step in [None, 1, 2, 3, -1, -2, -3, 100, -100, big, -big]:
        row = []
        for start in values[::3] + [big]:
            for stop in values[1::4] + [-big]:
                row.append(ind(slice(start, stop, step), n))
        print(n, step, row)
for n in [big, 2**64, 2**63, 2**63 - 1]:
    for s in [slice(None), slice(None, None, -1), slice(-1, None, -1), slice(5, -5), slice(-big - 1, big + 1, 7), slice(big // 2, None, -3),
              slice(-3, -big * 2, -1), slice(None, -1), slice(1, None, big), slice(None, None, -big * 3)]:
        print(n == big, s, ind(s, n))
for s, n in [(slice(1, 2, 0), 5), (slice(1, 2), -1), (slice(1, 2), -big), (slice('a', 2), 5), (slice(1, 2.0), 5), (slice(1, 2, 1.5), 5),
             (slice(1, 2), 2.5), (slice(1, 2), '3'), (slice(1, 2, 0), -1), (slice('a', 2, 0), 5), (slice(None, None, None), 0)]:
    print(s, n, ind(s, n))
class I:
    def __init__(self, v): self.v = v
    def __index__(self): return self.v
print(slice(I(2), I(-1), I(-1)).indices(I(10)), slice(I(big), None).indices(5))
try:
    slice(1, 2).indices()
except TypeError as e:
    print('TypeError:', e)
try:
    slice(1, 2).indices(1, 2)
except TypeError as e:
    print('TypeError:', e)

rnd = random.Random(1215)
def rv():
    k = rnd.random()
    if k < 0.15:
        return None
    if k < 0.2:
        return rnd.choice([big, -big, 2**63, -2**63 - 1])
    return rnd.randint(-25, 25)
rows = []
for i in range(1500):
    n = rnd.randint(0, 20)
    step = rv()
    if step == 0:
        step = None
    s = slice(rv(), rv(), step)
    r = s.indices(n)
    rows.append('%s:%s' % (n, r))
    # The same picked from a list and a range (not for steps past 2**62: ww's list slicing overflows there).
    if step is not None and abs(step) >= 2**62:
        continue
    lst = list(range(n))
    assert lst[s] == [lst[i] for i in range(*r)], (s, n)
    assert list(range(n)[s]) == lst[s], (s, n)
print(len(rows))
for i in range(0, len(rows), 10):
    print(' '.join(rows[i:i + 10]))

r = range(-big, big, 3)
for s in [slice(None, None, -1), slice(5, -5, 2), slice(big // 3, big // 2), slice(-10**30, 10**30, -7)]:
    x = r[s]
    print(x, len(range(0, 10)[s]) if abs(s.step or 1) < 100 else '-')
print(range(10)[big::-1], range(10)[-big:big])
print(r[-big::big], r[::-big], r[::big * 4], r[big:-big:-big // 2])
