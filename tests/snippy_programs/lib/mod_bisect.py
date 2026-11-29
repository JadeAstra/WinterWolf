# bisect: left and right, insort, lo and hi, key, sequences that are not lists, the comparisons in
# CPython's order, and the errors in its words.
import bisect

a = [1, 2, 2, 2, 5, 8]
for x in [0, 1, 2, 3, 5, 8, 9]:
    print(x, bisect.bisect_left(a, x), bisect.bisect_right(a, x), bisect.bisect(a, x))
print(bisect.bisect_left(a, 2, 2), bisect.bisect_left(a, 2, 0, 2), bisect.bisect_right(a, 2, 1, 3), bisect.bisect_left(a, 2, hi=None))
print(bisect.bisect_left(a, 2, 0, -1), bisect.bisect_left(a, 2, 4, 2), bisect.bisect_right(a, 9, lo=6))

# A grade table, as the bisect documentation has it.
def grade(score, breakpoints=[60, 70, 80, 90], grades="FDCBA"):
    return grades[bisect.bisect(breakpoints, score)]
print([grade(s) for s in [33, 99, 77, 70, 89, 90, 100]])

# insort, left and right: where equal items go.
s = []
for x in [5, 2, 8, 2, 5, 1]:
    bisect.insort(s, x)
print(s)
pairs = [(1, "a"), (3, "c")]
bisect.insort_left(pairs, (2, "b")); bisect.insort_right(pairs, (3, "a")); bisect.insort(pairs, (0, "z"), 0, 0)
print(pairs)

# key: the list's items keyed, x not; insort keys x itself.
records = [("ann", 21), ("bob", 30), ("cat", 30), ("dan", 45)]
print(bisect.bisect_left(records, 30, key=lambda r: r[1]), bisect.bisect_right(records, 30, key=lambda r: r[1]))
bisect.insort(records, ("eve", 30), key=lambda r: r[1])
bisect.insort_left(records, ("fay", 30), key=lambda r: r[1])
print(records)

# Not lists: a tuple, a str, a range, an object with __len__, __getitem__ and insert.
print(bisect.bisect_left((1, 3, 5), 4), bisect.bisect_right("abcde", "c"), bisect.bisect_left(range(0, 100, 10), 35))
class Seq:
    def __init__(self): self.d = []
    def __len__(self): return len(self.d)
    def __getitem__(self, i):
        print("  get", i)
        return self.d[i]
    def insert(self, i, x):
        print("  insert", i, x)
        self.d.insert(i, x)
q = Seq()
for x in [5, 2, 8]:
    bisect.insort(q, x)
print(q.d, bisect.bisect_left(q, 6))
class L(list):
    def insert(self, i, x):
        print("  L.insert", i, x)
        super().insert(i, x)
l = L([1, 3])
bisect.insort(l, 2)
print(l)

# The comparisons made, each one written down.
log = []
class V:
    def __init__(self, v): self.v = v
    def __lt__(self, other):
        log.append(f"{self.v}<{other.v}")
        return self.v < other.v
vs = [V(x) for x in [1, 3, 5, 7, 9, 11]]
print(bisect.bisect_left(vs, V(7)), bisect.bisect_right(vs, V(7)), log)

# Errors, in CPython's words.
def t(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__ + ":", e)
t(lambda: bisect.bisect_left(a, 2, -1))
t(lambda: bisect.bisect_left(a, 2, 0, 10))
t(lambda: bisect.bisect_left(a, 2, 1.0))
t(lambda: bisect.bisect_left(a, 2, "a"))
t(lambda: bisect.bisect_left(None, 2))
t(lambda: bisect.bisect_left([1, 2, 3], x=2, a=[1]))
t(lambda: bisect.bisect_left())
t(lambda: bisect.bisect_left([1]))
t(lambda: bisect.bisect_left([1], 1, 0, 1, 1, 9))
t(lambda: bisect.bisect_left([1], 1, foo=2))
t(lambda: bisect.bisect_left([1], 1, hi=-5))
t(lambda: bisect.insort((1, 2), 2))
t(lambda: bisect.bisect_left([1, "a"], 2))
print(bisect.bisect is bisect.bisect_right, bisect.insort is bisect.insort_right, bisect.bisect_left.__name__)
