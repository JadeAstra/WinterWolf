# The order list.sort compares in, as CPython 3.14's: each comparison logged for lists of many
# shapes and sizes, with and without key and reverse; what a comparison that fails leaves in the
# list; the TypeError a list of mixed kinds gives; the list as seen from inside its sort.
LOG = []

class K:
    __slots__ = ("v", "i")
    def __init__(self, v, i):
        self.v = v
        self.i = i
    def __lt__(self, other):
        LOG.append((self.i, other.i))
        if len(LOG) == STOP[0]:
            raise LookupError("stop")
        return self.v < other.v

STOP = [0]
seed = 2024

def r(m):
    global seed
    seed = (seed * 1103515245 + 12345) % 2147483648
    return (seed >> 8) % m

M = 2147483647

def digest(pairs):
    h = 0
    for a, b in pairs:
        h = (h * 1000003 + a * 65537 + b) % M
    return h

def order(ids):
    h = 0
    for i in ids:
        h = (h * 1000003 + i) % M
    return h

def shapes(n):
    run = 1 + r(20)
    yield "rand", [r(max(n, 1) * 4) for _ in range(n)]
    yield "dups", [r(3) for _ in range(n)]
    yield "sorted", list(range(n))
    yield "revd", list(range(n, 0, -1))
    yield "saw", [i % run for i in range(n)]
    yield "sawdown", [run - i % run for i in range(n)]
    yield "pipe", [min(i, n - i) for i in range(n)]
    yield "runs", [(i // (1 + run)) * 100 + r(100) * r(2) for i in range(n)]

def sort_logged(vals, rev, usekey):
    LOG.clear()
    if usekey:
        items = list(range(len(vals)))
        try:
            items.sort(key=lambda v: K(vals[v], v), reverse=rev)
        except LookupError:
            pass
        return items
    ks = [K(v, i) for i, v in enumerate(vals)]
    try:
        ks.sort(reverse=rev)
    except LookupError:
        pass
    return [k.i for k in ks]

sizes = list(range(0, 34)) + [63, 64, 65, 100, 127, 128, 129, 257, 600, 2000]
for n in sizes:
    for shape, vals in shapes(n):
        for rev in (False, True):
            for usekey in (False, True):
                ids = sort_logged(vals, rev, usekey)
                print(n, shape, int(rev), int(usekey), len(LOG), digest(LOG), order(ids))
                if n <= 12 and shape == "rand" and not usekey:
                    print("   ", " ".join(f"{a}<{b}" for a, b in LOG))

# A comparison that fails: what it leaves in the list.
for n in list(range(2, 30)) + [65, 129, 600]:
    for shape, vals in shapes(n):
        for rev in (False, True):
            for at in (1, 2, n // 2, n, 2 * n, 4 * n):
                STOP[0] = at
                ids = sort_logged(vals, rev, at % 2 == 1)
                print("stop", n, shape, int(rev), at, len(LOG), order(ids))
STOP[0] = 0

# Mixed kinds: the pair the TypeError names, and the list after.
kinds = [1, "a", 2.5, (1,), None, b"x", [2], 3, "b"]
for t in range(60):
    l = [kinds[r(len(kinds))] for _ in range(3 + r(30))]
    try:
        l.sort(reverse=r(2) == 1)
        print("sorted", l)
    except TypeError as e:
        print("TypeError:", e, l)
for l in ([3, "a", 1], [1, 2, (1,), 3.5, "x", None], ["b", "a", 1, 0]):
    for rev in (False, True):
        try:
            sorted(l, reverse=rev)
        except TypeError as e:
            print("sorted:", e)

# The list from inside its sort: empty, and a change to it an error.
L = None
class Seen:
    def __init__(self, v):
        self.v = v
    def __lt__(self, other):
        print("inside", len(L), L)
        return self.v < other.v
    def __repr__(self):
        return f"Seen({self.v})"
L = [Seen(2), Seen(1)]
L.sort()
print(L)
class Grows:
    def __init__(self, v):
        self.v = v
    def __lt__(self, other):
        L.append(Grows(9))
        return self.v < other.v
    def __repr__(self):
        return f"Grows({self.v})"
L = [Grows(3), Grows(1), Grows(2)]
try:
    L.sort()
except ValueError as e:
    print("ValueError:", e)
print(L)
L = [3, 1, 2]
def key(v):
    print("key", v, len(L))
    return v
L.sort(key=key)
print(L)
L = [Grows(3), Grows(1)]
def stop(v):
    raise KeyError(v.v)
try:
    L.sort(key=stop)
except KeyError as e:
    print("KeyError:", e, L)
L = [1]
print(sorted(L, key=lambda v: print("one key", v)))
