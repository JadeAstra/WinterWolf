# contextlib.ExitStack: callback, push, enter_context (and its TypeError), pop_all, close, the
# order callbacks run in and what they are given, exceptions raised in callbacks and the chains of
# __context__ they leave, with and without an exception being handled around the stack.
import random
import sys
from contextlib import ExitStack, contextmanager, suppress, nullcontext


def chain(e, depth=0):
    if e is None:
        return "-"
    if depth > 8:
        return "..."
    out = "%s(%s)" % (type(e).__name__, ", ".join(repr(a) for a in e.args))
    if e.__cause__ is not None:
        out += " cause=" + chain(e.__cause__, depth + 1)
    if e.__suppress_context__:
        out += " [suppressed]"
    if e.__context__ is not None:
        out += " ctx=" + chain(e.__context__, depth + 1)
    return out


def attempt(label, f):
    try:
        r = f()
        print(label, "->", repr(r))
    except BaseException as e:
        print(label, "raised", chain(e))
        return e


def name(x):
    return None if x is None else type(x).__name__


print("== callback")
with ExitStack() as stack:
    got = stack.callback(print, "callback", 1, sep="-")
    print("callback returns its function:", got is print)
    stack.callback(print, "runs", "first", end="!\n")


@contextmanager
def tag(n):
    print("  enter", n)
    try:
        yield n.upper()
    finally:
        print("  exit", n)


with ExitStack() as stack:
    @stack.callback
    def decorated():
        print("  decorated callback")
    print("decorated is the function:", decorated.__name__)
    for n in "xyz":
        print("entered", stack.enter_context(tag(n)))


def takes(*args, **kwds):
    print("  takes", args, sorted(kwds.items()))
    return True   # a callback's result is not looked at


with suppress(ZeroDivisionError):
    with ExitStack() as stack:
        stack.callback(takes, 1, callback=2, self=3)
        stack.callback(takes)
        1 / 0
print("callback's True did not suppress (else no ZeroDivisionError reached suppress)")
attempt("callback()", lambda: ExitStack().callback())
attempt("callback(callback=f)", lambda: ExitStack().callback(callback=print))
attempt("callback(1)", lambda: ExitStack().callback(1))
s = ExitStack()
s.callback(1)
attempt("closing a stack with callback(1)", lambda: s.close())

print("== push")


def watcher(label, result=None):
    def exit(*details):
        print("  %s saw" % label, name(details[0]), details[1], details[2] is not None, "sys.exception:", name(sys.exception()))
        return result
    return exit


with ExitStack() as stack:
    w = watcher("plain")
    print("push returns it:", stack.push(w) is w)
    stack.push(watcher("swallower", True))
    raise ValueError("swallowed")
print("after the swallowed ValueError")


class CM:
    def __init__(self, label, result=None):
        self.label = label
        self.result = result

    def __enter__(self):
        print("  entered", self.label)
        return self.label

    def __exit__(self, t, v, tb):
        print("  %s __exit__" % self.label, name(t), v)
        return self.result


with ExitStack() as stack:
    c = CM("pushed", True)
    print("push of a CM returns it:", stack.push(c) is c)
    raise KeyError("k")
print("after the pushed CM swallowed it")

# An object whose __exit__ is only on the instance is pushed as a callable itself.


class Callable:
    def __init__(self):
        self.__exit__ = lambda *a: print("  instance __exit__, never called")

    def __call__(self, *details):
        print("  called as a callback", name(details[0]))


with ExitStack() as stack:
    stack.push(Callable())
attempt("push()", lambda: ExitStack().push())
s = ExitStack()
s.push(5)
attempt("closing a stack with push(5)", lambda: s.close())

print("== enter_context")
with ExitStack() as stack:
    print(stack.enter_context(CM("one")), stack.enter_context(CM("two")), stack.enter_context(nullcontext(7)))


class OnlyEnter:
    def __enter__(self):
        print("  OnlyEnter entered (should not be)")


class OnlyExit:
    def __exit__(self, *a):
        pass


class Holder:
    class Inner:
        pass


for thing in [object(), 5, "text", OnlyEnter(), OnlyExit(), Holder.Inner(), CM, ExitStack]:
    attempt("enter_context(%s)" % name(thing), lambda: ExitStack().enter_context(thing))
e = attempt("enter_context(object()) again", lambda: ExitStack().enter_context(object()))
print("its cause and context:", chain(e.__cause__), chain(e.__context__), e.__suppress_context__)
attempt("enter_context()", lambda: ExitStack().enter_context())


class BadEnter:
    def __enter__(self):
        raise OSError("cannot enter")

    def __exit__(self, *a):
        print("  BadEnter __exit__ (should not be)")


with ExitStack() as stack:
    stack.callback(print, "  the earlier callback still runs")
    attempt("enter_context(BadEnter())", lambda: stack.enter_context(BadEnter()))

print("== order, pop_all, close")
with ExitStack() as stack:
    for i in range(4):
        stack.callback(print, "  callback", i)
    moved = stack.pop_all()
    print("left with none:", type(moved).__name__)
print("the first stack is left")
moved.close()
moved.close()
print("closed twice")


class MyStack(ExitStack):
    pass


with MyStack() as stack:
    stack.callback(print, "  in MyStack")
    other = stack.pop_all()
print(type(other).__name__)
other.close()

# A callback that pushes another one while the stack is being left.
with ExitStack() as stack:
    def first():
        print("  first, pushing late")
        stack.callback(print, "  late")
    stack.callback(print, "  earliest")
    stack.callback(first)

# The same stack entered again after it is left.
stack = ExitStack()
with stack:
    stack.callback(print, "  round one")
with stack:
    stack.callback(print, "  round two")
print("enter gives the stack:", stack.__enter__() is stack)
print("__exit__ of nothing ->", stack.__exit__(None, None, None))
stack.push(watcher("w", True))
print("__exit__ swallowing ->", stack.__exit__(ValueError, ValueError("v"), None))
stack.push(watcher("w", True))
print("__exit__ swallowing nothing ->", stack.__exit__(None, None, None))
stack.push(watcher("w", False))
print("__exit__ not swallowing ->", stack.__exit__(ValueError, ValueError("v"), None))
print("close ->", stack.close())
attempt("ExitStack(1)", lambda: ExitStack(1))
attempt("pop_all(1)", lambda: ExitStack().pop_all(1))
print(sorted(vars(ExitStack())), type(ExitStack()._exit_callbacks).__name__)

print("== exceptions raised in callbacks")


def raiser(exc):
    def cb(*details):
        print("  raising", chain(exc), "given", name(details[1]) if details else "nothing", "sys.exception:", name(sys.exception()))
        raise exc
    return cb


def run(label, pushes, body=None, outer=None):
    def go():
        with ExitStack() as stack:
            for p in pushes:
                stack.push(p)
            if body is not None:
                raise body
    try:
        if outer is not None:
            try:
                raise outer
            except BaseException:
                go()
        else:
            go()
        print(label, ": nothing raised")
    except BaseException as e:
        print(label, ":", chain(e))
        return e


run("one raises", [raiser(KeyError(1))])
run("one raises, body raised", [raiser(KeyError(1))], ValueError("body"))
run("two raise", [raiser(KeyError(1)), raiser(KeyError(2))])
run("two raise, body raised", [raiser(KeyError(1)), raiser(KeyError(2))], ValueError("body"))
run("three raise, body raised", [raiser(KeyError(1)), raiser(KeyError(2)), raiser(KeyError(3))], ValueError("body"))
run("raise then swallow", [watcher("swallower", True), raiser(KeyError(1))], ValueError("body"))
run("swallow then raise", [raiser(KeyError(1)), watcher("swallower", True)], ValueError("body"))
run("swallow, raise, watch", [watcher("last"), raiser(KeyError(1)), watcher("swallower", True)], ValueError("body"))
run("outer, one raises", [raiser(KeyError(1))], None, OSError("outer"))
run("outer, one raises, body", [raiser(KeyError(1))], ValueError("body"), OSError("outer"))
run("outer, two raise", [raiser(KeyError(1)), raiser(KeyError(2))], None, OSError("outer"))
run("outer, two raise, body", [raiser(KeyError(1)), raiser(KeyError(2))], ValueError("body"), OSError("outer"))
run("outer, body only", [watcher("w")], ValueError("body"), OSError("outer"))
run("outer, swallowed", [watcher("w", True)], ValueError("body"), OSError("outer"))

# A callback raising the exception it was given, and one raising the outer one.
body = ValueError("body")
run("re-raises what it was given", [raiser(body)], body)
body = ValueError("body")
run("re-raises it, then another", [raiser(KeyError(1)), raiser(body)], body)
outer = OSError("outer")
run("raises the outer one", [raiser(outer)], None, outer)
outer = OSError("outer")
run("raises the outer one, body", [raiser(outer)], ValueError("body"), outer)
first = KeyError("first")
run("raises the same one twice", [raiser(first), raiser(first)], ValueError("body"))


# A callback whose exception has a chain of its own.
def chained(*details):
    try:
        raise LookupError("inner")
    except LookupError:
        raise TypeError("outer of the two")


def chained_from(*details):
    try:
        raise LookupError("inner")
    except LookupError as e:
        raise TypeError("from") from e


def chained_none(*details):
    try:
        raise LookupError("inner")
    except LookupError:
        raise TypeError("from None") from None


def handled_inside(*details):
    try:
        raise LookupError("handled")
    except LookupError:
        pass
    raise TypeError("after handling")


def fresh_context(*details):
    e = TypeError("context cleared")
    try:
        raise e
    except TypeError:
        pass
    e.__context__ = None
    raise e


def set_context(*details):
    e = TypeError("context preset")
    e.__context__ = IndexError("preset")
    raise e


for cb in [chained, chained_from, chained_none, handled_inside, fresh_context, set_context]:
    run(cb.__name__, [cb])
    run(cb.__name__ + ", body", [cb], ValueError("body"))
    run(cb.__name__ + ", after another", [cb, raiser(KeyError(1))], ValueError("body"))
    run(cb.__name__ + ", outer", [cb, raiser(KeyError(1))], ValueError("body"), OSError("outer"))
    run(cb.__name__ + ", outer, no body", [cb, raiser(KeyError(1))], None, OSError("outer"))

# Nested ExitStacks, and an ExitStack inside a with that raises.
try:
    with ExitStack() as a:
        a.callback(raiser(KeyError("a")))
        with ExitStack() as b:
            b.callback(raiser(KeyError("b")))
            raise ValueError("body")
except BaseException as e:
    print("nested stacks:", chain(e))


@contextmanager
def gen_raising(exc):
    yield
    raise exc


try:
    with ExitStack() as stack:
        stack.enter_context(gen_raising(KeyError("gen1")))
        stack.enter_context(gen_raising(KeyError("gen2")))
except BaseException as e:
    print("generator contexts raising:", chain(e))

try:
    with ExitStack() as stack:
        stack.enter_context(gen_raising(KeyError("gen1")))
        stack.enter_context(tag("swallow-free"))
        raise ValueError("body")
except BaseException as e:
    print("generator context and body:", chain(e))

# close() with callbacks that raise, outside any with.
s = ExitStack()
s.callback(raiser(KeyError(1)))
s.callback(raiser(KeyError(2)))
attempt("close raising", lambda: s.close())
try:
    raise OSError("handled")
except OSError:
    s = ExitStack()
    s.callback(raiser(KeyError(1)))
    s.callback(raiser(KeyError(2)))
    attempt("close raising while handling", lambda: s.close())

# What __exit__ called by hand gives and raises.
s = ExitStack()
s.push(raiser(KeyError(1)))
v = ValueError("given")
attempt("__exit__ by hand", lambda: s.__exit__(ValueError, v, None))
print("  given one's context:", chain(v.__context__))
s = ExitStack()
s.push(watcher("w", True))
attempt("__exit__(None, v, None)", lambda: s.__exit__(None, ValueError("value only"), None))
s = ExitStack()
s.push(watcher("w", True))
attempt("__exit__(ValueError, None, None)", lambda: s.__exit__(ValueError, None, None))
s = ExitStack()
attempt("__exit__()", lambda: s.__exit__())
for args in [(None,), (None, None), (None, None, None, None), (ValueError, ValueError("v")), (1, 2, 3)]:
    s = ExitStack()
    s.push(lambda *d: print("  given", len(d), [name(x) for x in d]))
    attempt("__exit__%r" % (args,), lambda: s.__exit__(*args))
    s = ExitStack()
    s.push(raiser(KeyError("k")))
    attempt("__exit__%r, raising" % (args,), lambda: s.__exit__(*args))
s = ExitStack()
s.callback(print, "  plain callback")
attempt("__exit__(1, 2, 3) with a callback", lambda: s.__exit__(1, 2, 3))
attempt("__exit__(1, 2, 3) of an empty stack", lambda: ExitStack().__exit__(1, 2, 3))
attempt("__exit__(None, 2, 3) of an empty stack", lambda: ExitStack().__exit__(None, 2, 3))

print("== random stacks")
rng = random.Random(1234)
for case in range(150):
    pushes = []
    plan = []
    for i in range(rng.randrange(1, 5)):
        k = rng.randrange(4)
        if k == 0:
            pushes.append(watcher("w%d" % i))
            plan.append("w")
        elif k == 1:
            pushes.append(watcher("s%d" % i, True))
            plan.append("s")
        elif k == 2:
            pushes.append(raiser(KeyError(i)))
            plan.append("r")
        else:
            pushes.append(chained)
            plan.append("c")
    body = ValueError("body") if rng.random() < 0.5 else None
    outer = OSError("outer") if rng.random() < 0.3 else None
    saved = sys.stdout
    import io
    sys.stdout = io.StringIO()
    try:
        e = run("x", pushes, body, outer)
    finally:
        sys.stdout = saved
    print(case, "".join(plan), "body" if body else "-", "outer" if outer else "-", "->", chain(e) if e is not None else "nothing")

print("== argument errors")
attempt("close(1)", lambda: ExitStack().close(1))
attempt("__enter__(1)", lambda: ExitStack().__enter__(1))
attempt("__exit__(x=1)", lambda: ExitStack().__exit__(None, None, None, x=1))
attempt("push(1, 2)", lambda: ExitStack().push(1, 2))
attempt("push(exit=f)", lambda: type(ExitStack().push(exit=print)).__name__)
attempt("push(ext=f)", lambda: ExitStack().push(ext=print))
attempt("enter_context(cm=nullcontext())", lambda: ExitStack().enter_context(cm=nullcontext(3)))
attempt("enter_context(1, 2)", lambda: ExitStack().enter_context(1, 2))
attempt("pop_all(x=1)", lambda: ExitStack().pop_all(x=1))
attempt("ExitStack(x=1)", lambda: ExitStack(x=1))
