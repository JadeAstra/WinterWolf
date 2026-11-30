# timeit: statements as text and as callables, setup, globals, timeit's own names, repeat,
# autorange, a Timer subclass, the code it builds, and the errors in CPython's words. Times differ
# from run to run, so what is printed is what they are, not their values.
import timeit

t = timeit.timeit("x = sum(range(10))", number=1000)
print(type(t).__name__, t > 0)
print(timeit.timeit(lambda: sorted([3, 1, 2]), number=100) > 0)

# The statement runs as many times as asked, the setup once.
count = []
def tick():
    count.append(1)
timeit.timeit("tick()", setup="count.clear()", globals=globals(), number=7)
print(len(count))
timeit.timeit(tick, setup=lambda: count.append("setup"), number=3)
print(count)

# Where the code runs: in the globals given, else in timeit's own (from __main__ import ...).
def f(n):
    return n * 2
print(timeit.timeit("f(3)", globals=globals(), number=10) >= 0, timeit.timeit("f(3)", setup="from __main__ import f", number=10) >= 0)
try:
    timeit.timeit("f(3)", number=1)
except NameError as e:
    print("NameError", e)
print(timeit.timeit("Timer", number=1) >= 0)   # timeit's own names are there

r = timeit.repeat("1 + 1", repeat=3, number=10)
print(len(r), all(isinstance(x, float) for x in r), len(timeit.repeat("pass", number=1)))
tm = timeit.Timer("y = [i for i in range(5)]")
trials = []
n, taken = tm.autorange(lambda number, time_taken: trials.append(number))
# The first trial is one run; how many follow depends on how fast the machine is (one run may take
# the 0.2 s itself on a loaded one under GC stress).
print(n >= 1, taken >= 0.2, trials[0], all(t >= 1 for t in trials), trials[-1] == n)

# The function it builds, as text.
print(timeit.Timer("a = 1\nb = 2", "import os").src)
print(timeit.Timer(tick, tick).src)
print(timeit.reindent("a\nb", 4))

# A subclass: repeat and autorange go through its own timeit.
class Counting(timeit.Timer):
    calls = 0
    def timeit(self, number=1000000):
        Counting.calls += 1
        return 1.0
c = Counting("pass")
print(c.repeat(4, 10), c.autorange(), Counting.calls)

# Errors.
for stmt, setup in [("return", "pass"), ("x = (", "pass"), ("pass", "yield 1"), (5, "pass"), ("pass", None)]:
    try:
        timeit.Timer(stmt, setup)
    except SyntaxError as e:
        print("SyntaxError", e.msg, e.filename)
    except ValueError as e:
        print("ValueError", e)
bad = timeit.Timer("1/0")
try:
    bad.timeit(1)
except ZeroDivisionError:
    import io
    out = io.StringIO()
    bad.print_exc(out)
    print(out.getvalue().splitlines()[-1])
print(timeit.default_number, timeit.default_repeat, timeit.dummy_src_name, timeit.default_timer.__name__, sorted(timeit.__all__))
