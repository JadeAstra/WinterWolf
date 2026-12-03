# heapq: every function, the heap's items where CPython puts them, the comparisons it makes in its
# order, nsmallest/nlargest/merge with keys, ties and odd sizes, and the errors in CPython's words.
import heapq

# Pushes and pops: a heap sort, and the heap's shape on the way.
h = []
for x in [5, 1, 8, 3, 9, 2, 7, 4, 6, 0]:
    heapq.heappush(h, x)
    print(h)
print([heapq.heappop(h) for _ in range(10)], h)

# heapify, replace, pushpop; tuples as (priority, task).
data = [9, 8, 7, 6, 5, 4, 3, 2, 1, 0]
heapq.heapify(data)
print(data)
print(heapq.heapreplace(data, 10), data)
print(heapq.heappushpop(data, -1), data)
print(heapq.heappushpop(data, 5), data)
tasks = []
for t in [(3, "write"), (1, "test"), (5, "ship"), (2, "plan"), (1, "fix")]:
    heapq.heappush(tasks, t)
print(tasks, [heapq.heappop(tasks)[1] for _ in range(5)])

# The max heaps, new in 3.14.
m = [3, 1, 4, 1, 5, 9, 2, 6, 5, 3]
heapq.heapify_max(m)
print(m)
heapq.heappush_max(m, 7)
print(m, heapq.heappop_max(m), heapq.heappop_max(m), m)
print(heapq.heapreplace_max(m, 0), m, heapq.heappushpop_max(m, 100), heapq.heappushpop_max(m, 1), m)

# The comparisons made, each one written down: the same ones, in the same order, as CPython's.
log = []
class V:
    def __init__(self, v): self.v = v
    def __lt__(self, other):
        log.append(f"{self.v}<{other.v}")
        return self.v < other.v
    def __repr__(self): return f"V{self.v}"
vs = [V(x) for x in [6, 2, 9, 4, 1, 7, 3]]
heapq.heapify(vs)
print(vs, log)
log.clear()
heapq.heappush(vs, V(0)); heapq.heappop(vs); heapq.heappushpop(vs, V(5)); heapq.heapreplace(vs, V(8))
print(vs, log)
log.clear()
# (Not the comparisons of nsmallest and nlargest: their last step is list.sort, whose comparisons
# are its own, not heapq's; plans/outstanding.html, o-snippy-55.)
print(heapq.nsmallest(3, [V(x) for x in [5, 3, 8, 1, 9, 2]]), heapq.nlargest(2, [V(x) for x in [5, 3, 8, 1]]))

# A subclass of list is a list.
class L(list): pass
l = L([3, 1, 2])
heapq.heapify(l)
heapq.heappush(l, 0)
print(type(l).__name__, l, heapq.heappop(l), l)

# nsmallest and nlargest: n of 0, 1, more than there are, negative; keys; ties keep their order;
# an iterator (no len); a generator.
nums = [4, 1, 7, 3, 8, 3, 9, 1]
for n in [0, 1, 2, 3, 8, 20, -1]:
    print(n, heapq.nsmallest(n, nums), heapq.nlargest(n, nums))
words = ["kiwi", "fig", "banana", "apple", "date", "plum", "cherry"]
print(heapq.nsmallest(3, words, key=len), heapq.nlargest(3, words, key=len), heapq.nlargest(1, words, key=len))
print(heapq.nsmallest(2, iter(nums)), heapq.nlargest(3, (x * x for x in nums)), heapq.nsmallest(1, []), heapq.nlargest(2, iter([])))
pairs = [(1, "b"), (1, "a"), (0, "z"), (1, "c")]
print(heapq.nsmallest(3, pairs, key=lambda p: p[0]), heapq.nlargest(3, pairs, key=lambda p: p[0]))

# merge: sorted inputs, keys, reverse, empty ones, and taken one at a time as they are asked for.
print(list(heapq.merge([1, 3, 5, 7], [0, 2, 4, 8], [5, 10, 15, 20], [], [25])))
print(list(heapq.merge(["dog", "horse"], ["cat", "fish", "kangaroo"], key=len)))
print(list(heapq.merge([7, 5, 1], [8, 2], [9], reverse=True)))
print(list(heapq.merge()), list(heapq.merge([], [])), list(heapq.merge([1, 1], [1], key=lambda v: 0)))
def noisy(name, items):
    for i in items:
        print("  ", name, "gives", i)
        yield i
g = heapq.merge(noisy("a", [1, 4]), noisy("b", [2, 3]))
print(type(g).__name__, next(g))
print(next(g), list(g))

# Errors, in CPython's words.
def t(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__ + ":", e)
t(lambda: heapq.heappop([]))
t(lambda: heapq.heapreplace([], 1))
t(lambda: heapq.heappop_max([]))
t(lambda: heapq.heappushpop([], 1))
t(lambda: heapq.heappush((1,), 2))
t(lambda: heapq.heapify("abc"))
t(lambda: heapq.heappush([1], "a"))
t(lambda: heapq.heappush())
t(lambda: heapq.heappush([], 1, 2))
t(lambda: heapq.heappush(heap=[], item=1))
t(lambda: heapq.heappop())
t(lambda: heapq.heapify([], []))
t(lambda: heapq.nsmallest(1))
t(lambda: heapq.nsmallest())
t(lambda: heapq.merge([1], foo=1))
t(lambda: heapq.nsmallest(2.5, [3, 1, 2]))
print(sorted(heapq.__all__))
