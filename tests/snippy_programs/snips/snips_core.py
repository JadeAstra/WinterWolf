# A port of Snips' SnippyTest.kt (the Snippy plan, part 5.4, step 5): core language checks.
# Snips evaluates each snippet as a fresh module and shows its last value Snips-style; here each
# value is printed as Python gives it. Where Snips' answer is not Python's, Python's is kept.


def err(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__, e)


print("-- callWithWrongArgumentCountErrors")
def f0():
    return 1
err(lambda: f0(3))
def g0(a, b):
    return a + b
err(lambda: g0(1))
def h0(a, b):
    return a + b
print(h0(1, 2))

print("-- arithmeticAndPrecedence")
print(1 + 2 * 3)
print((1 + 2) * 3)
print(2 ** 3)
print(-2 - 3)
print(7 % 3)
print(7 // 2)
print(5 / 2)
print(0.1 + 0.2)  # Snips: 0.3 (display rounding); Python: 0.30000000000000004

print("-- comparisonsAndBooleans")
print(3 > 2)
print(3 < 2)
print(2 == 2)
print(0.1 + 0.2 == 0.3)
print(1.0 == 1)
print(not 0)
print(not 5)
print(1 and 2)
print(0 or 5)
print(0 and undefined_name)

print("-- conditionalExpression")
print("yes" if 3 > 2 else "no")
print("yes" if 3 < 2 else "no")
print(2 * 3 if 1 else 9)
print(undefined if 0 else 42)

print("-- stringsAndLists")
print("hello " + "world")
print("abc" * 2)
print("hello"[1])
print("hello"[-1])
print(len("hello"))
print(len([10, 20, 30]))
print([10, 20, 30][2])
print(len([1, 2] + [3, 4]))
print(len([0] * 3))

print("-- ifElifElse")
x = 5
if x > 10:
    r = "big"
elif x > 3:
    r = "medium"
else:
    r = "small"
print(r)

print("-- whileWithBreak")
i = 0
total = 0
while True:
    i = i + 1
    if i > 5:
        break
    total = total + i
print(total)

print("-- forWithRangeAndContinue")
total = 0
for x in range(10):
    if x % 2 == 0:
        continue
    total = total + x
print(total)

print("-- forOverList")
s = 0
for v in [3, 4, 5]:
    s = s + v
print(s)

print("-- rangeWithStartStopStep")
s = 0
for x in range(2, 8, 2):
    s = s + x
print(s)

print("-- recursionFactorial")
def fact(n):
    if n <= 1:
        return 1
    return n * fact(n - 1)
print(fact(5))

print("-- recursionFibonacci")
def fib(n):
    if n < 2:
        return n
    return fib(n - 1) + fib(n - 2)
print(fib(10))

print("-- nestedFunctionClosesOverEnclosingScope")
def outer():
    a = 10
    def inner():
        return a + 1
    return inner()
print(outer())

print("-- singleLineSuite")
def f1(x):
    if x: return 1
    return 0
print(f1(7))

print("-- moduleExposesFunctionsForCallsFromCells")
# Snips loads the script as a module and calls into it from a cell; here the names are this module's.
def area(w, h):
    return w * h
tax = 0.2
print(area(6.0, 7.0))  # Snips: 42; Python: 42.0
print(tax)
print("area" in globals())
err(lambda: missing())  # Snips: #NAME?

print("-- builtinsAndEngineFunctions")
print(abs(-3))
err(lambda: sqrt(16))  # Snips: 4 (its engine's sqrt); Python: no builtin sqrt
import math
print(math.sqrt(16))
print(sum([1, 2, 3]))
print(int(2.9))
print(bool("x"))
print(repr(str(42)))

print("-- errorsSurfaceAsErrorValues")
err(lambda: undefined)  # Snips: #NAME?
err(lambda: 1 / 0)  # Snips: #DIV/0!
err(lambda: "a"[10])  # Snips: #ERR!

# parseErrorBecomesErrorValue: a script that cannot be read is the host's to see, in
# tests/snippy_snips_host.ww.

print("-- infiniteLoopIsTerminatedByStepLimit")
# Snips: its step limit (10 000) stops `while True: x = 1` with an error; Python has no step
# limit, so the loop here counts its own steps and raises at the same point.
def runaway():
    steps = 0
    while True:
        x = 1
        steps += 1
        if steps >= 10000:
            raise RuntimeError("step limit")
err(runaway)

print("-- runawayRecursionIsTerminatedByDepthLimit")
# Snips: its depth limit (50) gives an error; Python: RecursionError at its own limit.
def rec(n):
    return rec(n + 1)
try:
    rec(0)
except RecursionError as e:
    print(type(e).__name__)
