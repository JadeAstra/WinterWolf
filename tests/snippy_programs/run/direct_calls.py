# Calls of a def's own function where it is in view (the Snippy speed plan, part 3): each is made
# directly only while the name still holds what the def made; anything else is called as before.

def add(a, b):
    return a + b

print(add(1, 2), add("a", "b"))

# The name given another value: the new one is called.
def use_add():
    return add(10, 20)

print(use_add())
saved = add
add = lambda a, b: a * b
print(use_add())
add = saved
print(use_add())

# None, and a name deleted: the errors CPython gives.
def callee(x):
    return x + 1

def caller():
    return callee(5)

callee = None
try:
    caller()
except TypeError as e:
    print("TypeError:", e)
del callee
try:
    caller()
except NameError as e:
    print("NameError:", e)

# The function looked up before its arguments are worked out.
def first(x):
    return ("first", x)

def second(x):
    return ("second", x)

def swap():
    global first
    first = second
    return 1

def order():
    return first(swap())

print(order())
print(order())

# Fewer arguments than parameters (defaults), more, and by name: called as before.
def with_default(a, b=7):
    return a * 10 + b

def defaults():
    return with_default(1), with_default(1, 2), with_default(b=3, a=4)

print(defaults())
try:
    with_default(1, 2, 3)
except TypeError as e:
    print("TypeError:", e)

# Nested functions, a def in a loop, a def made again.
def outer():
    def inner(n):
        return 0 if n == 0 else 1 + inner(n - 1)
    made = []
    for k in range(3):
        def step(x):
            return x + k
        made.append(step(100))
    return inner(50), made

print(outer())

def twice(x):
    return x * 2

def use_twice():
    return twice(21)

print(use_twice())

def twice(x):
    return x * 3

print(use_twice())

# A call of itself as the last step still runs out of stack, as CPython's does.
def forever(n):
    return forever(n + 1)

try:
    forever(0)
except RecursionError:
    print("RecursionError caught")

# Calls inside arguments of calls, a generator and a coroutine made directly.
def inc(x):
    return x + 1

def nested():
    return inc(inc(inc(inc(1)))), add(inc(1), add(inc(2), inc(3)))

print(nested())

def count(n):
    for i in range(n):
        yield i

def gen_use():
    return list(count(4))

print(gen_use())

import asyncio

async def slow(x):
    return x * 2

async def main():
    return await slow(21)

print(asyncio.run(main()))

# A parameter read before it is bound: UnboundLocalError, not the call.
def unbound():
    try:
        return add(y, 1)
    except UnboundLocalError as e:
        return "UnboundLocalError: " + str(e)
    y = 1

print(unbound())

# A traceback through calls made directly.
def deep3(x):
    return 1 // x

def deep2(x):
    return deep3(x)

def deep1(x):
    return deep2(x)

deep1(0)
