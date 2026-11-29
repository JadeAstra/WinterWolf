# queue: Queue, LifoQueue, PriorityQueue and SimpleQueue from one thread (Snippy has no threads):
# order, sizes, maxsize, the nowait forms, timeouts, task_done, shutdown, a subclass keeping its
# items its own way, and the errors in CPython's words.
import queue

q = queue.Queue()
for x in "abc":
    q.put(x)
print(q.qsize(), q.empty(), q.full(), q.maxsize, list(q.queue), type(q.queue).__name__)
print(q.get(), q.get_nowait(), q.qsize(), q.unfinished_tasks)

lq = queue.LifoQueue()
pq = queue.PriorityQueue()
for x in [(3, "c"), (1, "a"), (2, "b"), (1, "aa")]:
    lq.put(x)
    pq.put(x)
print([lq.get() for _ in range(4)], pq.queue[:1], [pq.get() for _ in range(4)])

# A bounded queue: full, put_nowait refused, a put that waits a moment then gives up.
b = queue.Queue(maxsize=2)
b.put(1); b.put(2)
print(b.full(), b.qsize())
for f in [lambda: b.put_nowait(3), lambda: b.put(3, block=False), lambda: b.put(3, timeout=0.05), lambda: b.put(3, True, 0)]:
    try:
        f()
    except queue.Full as e:
        print("Full", repr(e), type(e).__module__)
e = queue.Queue()
for f in [e.get_nowait, lambda: e.get(False), lambda: e.get(timeout=0.01), lambda: e.get(True, 0)]:
    try:
        f()
    except queue.Empty as x:
        print("Empty", repr(x), type(x).__module__, type(x).__qualname__)
try:
    e.get(timeout=-1)
except ValueError as x:
    print("ValueError", x)

# task_done and join.
t = queue.Queue()
t.put("job"); t.put("job2")
t.get(); t.task_done(); t.get(); t.task_done()
t.join()
print(t.unfinished_tasks)
try:
    t.task_done()
except ValueError as x:
    print("ValueError", x)

# shutdown: puts refused, gets drain what is there, then refused; immediate empties it.
s = queue.Queue()
s.put(1); s.put(2)
s.shutdown()
for f in [lambda: s.put(3), s.get, s.get, s.get]:
    try:
        print(f())
    except queue.ShutDown as x:
        print("ShutDown", repr(x))
s2 = queue.Queue()
for i in range(3): s2.put(i)
s2.shutdown(immediate=True)
print(s2.qsize(), s2.unfinished_tasks, s2.is_shutdown)

# A subclass keeping its items its own way, as CPython's _init/_put/_get allow.
class SortedQueue(queue.Queue):
    def _init(self, maxsize):
        self.queue = []
    def _put(self, item):
        self.queue.append(item)
        self.queue.sort(reverse=True)
    def _get(self):
        return self.queue.pop()
sq = SortedQueue()
for x in [5, 1, 4, 2]:
    sq.put(x)
print([sq.get() for _ in range(4)], isinstance(sq, queue.Queue))

# SimpleQueue.
sim = queue.SimpleQueue()
sim.put(1); sim.put_nowait(2); sim.put(3, block=False)
print(sim.qsize(), sim.empty(), sim.get(), sim.get_nowait(), sim.get(timeout=1))
try:
    sim.get(block=False)
except queue.Empty:
    print("Empty")

# Breadth-first search, as scripts use a queue.
graph = {"a": ["b", "c"], "b": ["d"], "c": ["d", "e"], "d": ["f"], "e": ["f"], "f": []}
seen, order, todo = {"a"}, [], queue.Queue()
todo.put("a")
while not todo.empty():
    node = todo.get()
    order.append(node)
    for nxt in graph[node]:
        if nxt not in seen:
            seen.add(nxt)
            todo.put(nxt)
print(order)

print(queue.Queue[int], queue.SimpleQueue[str], sorted(queue.__all__))
print(issubclass(queue.Empty, Exception), issubclass(queue.PriorityQueue, queue.Queue), queue.Queue.__module__)
