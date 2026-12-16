# contextlib, the sync half: contextmanager (normal exits, exceptions thrown in and swallowed,
# re-raised or replaced, StopIteration and RuntimeError inside, generators that do not yield,
# yield twice or yield again after a throw, the messages), use as decorators (ContextDecorator),
# closing, nullcontext, suppress (with exception groups), redirect_stdout/redirect_stderr, chdir,
# the abstract classes (their MRO, subclass hook and abstract methods) and every error message.
import contextlib
import io
import os
import sys
from contextlib import contextmanager, suppress, closing, nullcontext, ContextDecorator


def chain(e, depth=0):
    """What an exception is and what it was raised from or during, as one line."""
    if e is None or depth > 6:
        return "-"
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


print("== contextmanager: normal exit")
events = []


@contextmanager
def tag(name, *, upper=True):
    """Wraps a block in a tag."""
    events.append("<%s>" % name)
    try:
        yield name.upper() if upper else name
    finally:
        events.append("</%s>" % name)


with tag("a") as got:
    events.append(got)
with tag("b", upper=False) as got:
    events.append(got)
print(events)
print(tag.__name__, tag.__qualname__, tag.__doc__, tag.__wrapped__.__name__, tag.__module__)
print(type(tag).__name__, callable(tag))
cm = tag("c")
print(type(cm).__name__, type(cm).__module__, type(cm).__qualname__, cm.__doc__)
print(sorted(vars(cm)), cm.args, cm.kwds, cm.func is tag.__wrapped__)
with cm as v:
    print("in c:", v)
print(sorted(vars(cm)))
print(isinstance(cm, contextlib.AbstractContextManager), isinstance(cm, ContextDecorator))


@contextmanager
def nodoc():
    yield 5


print(nodoc().__doc__)
print(nodoc.__doc__)
print(contextmanager.__name__, contextmanager.__doc__.splitlines()[0])

# __exit__ called with no exception gives False.
cm = tag("d")
cm.__enter__()
print("__exit__ ->", cm.__exit__(None, None, None))

print("== contextmanager: exceptions thrown in")


@contextmanager
def swallow(kind):
    try:
        yield "s"
    except kind as e:
        print("  generator caught", chain(e))


with swallow(ValueError):
    raise ValueError("bad")
print("after swallowing ValueError")
attempt("swallow ValueError, KeyError raised", lambda: exec("with swallow(ValueError):\n raise KeyError('k')", globals()))

# Calling __exit__ with each result.
cm = swallow(ValueError)
cm.__enter__()
print("__exit__ swallowed ->", cm.__exit__(ValueError, ValueError("x"), None))
cm = swallow(ValueError)
cm.__enter__()
print("__exit__ with a class only ->", cm.__exit__(ValueError, None, None))


@contextmanager
def reraise():
    try:
        yield
    except Exception as e:
        print("  reraising", chain(e))
        raise


original = KeyError("orig")
try:
    with reraise():
        raise original
except KeyError as e:
    print("same object:", e is original, chain(e))


@contextmanager
def replace(new, how):
    try:
        yield
    except Exception as e:
        if how == "plain":
            raise new
        if how == "from":
            raise new from e
        if how == "from None":
            raise new from None


for how in ["plain", "from", "from None"]:
    try:
        with replace(TypeError("new"), how):
            raise ValueError("old")
    except BaseException as e:
        print(how, ":", chain(e))


@contextmanager
def passthrough():
    yield "p"


for exc in [ValueError("v"), KeyError("k"), RuntimeError("r"), StopIteration("s"), GeneratorExit(),
            KeyboardInterrupt(), SystemExit(3), ExceptionGroup("eg", [ValueError(1)])]:
    try:
        with passthrough():
            raise exc
    except BaseException as e:
        print("passthrough", type(exc).__name__, "same:", e is exc, chain(e))

# An exception class given (raise ValueError), made inside.
try:
    with passthrough():
        raise ValueError
except ValueError as e:
    print("class raised:", chain(e))

print("== contextmanager: StopIteration inside")


@contextmanager
def catches_stop(how):
    try:
        yield
    except StopIteration as e:
        print("  caught", chain(e))
        if how == "return":
            return
        if how == "reraise":
            raise
        if how == "new":
            raise StopIteration("new one")
        if how == "runtime":
            raise RuntimeError("from the generator")


for how in ["return", "reraise", "new", "runtime"]:
    s = StopIteration("body")
    try:
        with catches_stop(how):
            raise s
        print(how, ": swallowed")
    except BaseException as e:
        print(how, ":", "same" if e is s else "other", chain(e))


class MyStop(StopIteration):
    pass


s = MyStop("mine")
try:
    with passthrough():
        raise s
except BaseException as e:
    print("StopIteration subclass:", e is s, chain(e))

# A StopIteration raised by next() in the body.
try:
    with passthrough():
        next(iter([]))
except StopIteration as e:
    print("from next():", chain(e))

# A RuntimeError whose cause is the StopIteration thrown in, made by the generator itself.
s = StopIteration("thrown")


@contextmanager
def runtime_from():
    try:
        yield
    except StopIteration as e:
        raise RuntimeError("wrapped") from e


try:
    with runtime_from():
        raise s
except BaseException as e:
    print("RuntimeError from it:", e is s, chain(e))

# A RuntimeError in the body, and one made from another in the generator.
r = RuntimeError("body")
try:
    with reraise():
        raise r
except RuntimeError as e:
    print("RuntimeError reraised:", e is r, chain(e))
try:
    with replace(RuntimeError("other"), "from"):
        raise RuntimeError("first")
except RuntimeError as e:
    print("RuntimeError replaced:", chain(e))

print("== contextmanager: generators that misbehave")


@contextmanager
def never():
    if False:
        yield


@contextmanager
def twice():
    try:
        yield 1
        yield 2
    finally:
        print("  twice closed")


@contextmanager
def again_after_throw():
    try:
        yield 1
    except ValueError:
        print("  yielding again")
        try:
            yield 2
        finally:
            print("  again closed")


@contextmanager
def raises_before():
    raise KeyError("before")
    yield


@contextmanager
def raises_after():
    yield
    raise KeyError("after")


@contextmanager
def stop_before():
    raise StopIteration("early")
    yield


@contextmanager
def returns_value():
    yield
    return 42


def not_a_generator():
    return 5


def body_none():
    pass


def body_raise():
    raise ValueError("in body")


for gen in [never, twice, again_after_throw, raises_before, raises_after, stop_before, returns_value]:
    for body in [body_none, body_raise]:
        def run():
            with gen():
                body()
            return "done"
        e = attempt("%s/%s" % (gen.__name__, body.__name__), run)
        if e is not None:
            print("   cause:", chain(e.__cause__), "suppress:", e.__suppress_context__)

attempt("not a generator", lambda: type(contextmanager(not_a_generator)()).__name__)
attempt("not a generator, with", lambda: exec("with contextmanager(not_a_generator)(): pass", globals()))
attempt("contextmanager()", lambda: contextmanager())
attempt("contextmanager(1)", lambda: type(contextmanager(1)).__name__)
attempt("contextmanager(1)()", lambda: contextmanager(1)())

# Entered twice: the generator has run once.
cm = passthrough()
with cm:
    pass
attempt("entered again", lambda: cm.__enter__())

# __exit__ with odd arguments.
cm = passthrough()
cm.__enter__()
attempt("__exit__ with another exception's value", lambda: cm.__exit__(KeyError, ValueError("v"), None))

print("== contextmanager as a decorator")
events.clear()


@tag("call")
def work(x, y=1):
    """Doubles."""
    events.append(x * 2 + y)
    return x + y


print(work(3), work(4, y=10), events)
print(work.__name__, work.__doc__, work.__wrapped__.__name__)

events.clear()


@tag("deep")
def recurse(n):
    return 0 if n == 0 else 1 + recurse(n - 1)


print(recurse(3), events)


@swallow(ZeroDivisionError)
def divide(a, b):
    return a / b


print(divide(6, 3), divide(1, 0))
attempt("decorated, not swallowed", lambda: divide("a", 1))


class Res:
    def __init__(self, name):
        self.name = name

    @contextmanager
    def opened(self, mode):
        print("  open", self.name, mode)
        yield self
        print("  close", self.name)

    @tag("method")
    def act(self, n):
        return self.name * n


with Res("file").opened("r") as r:
    print("using", r.name)
events.clear()
print(Res("ab").act(2), events)


class Timed(ContextDecorator):
    def __init__(self, name):
        self.name = name

    def __enter__(self):
        print("  start", self.name)
        return self

    def __exit__(self, *exc):
        print("  end", self.name, exc[0].__name__ if exc[0] else None)
        return exc[0] is KeyError


@Timed("job")
def job(fail=None):
    print("  job")
    if fail:
        raise fail
    return "done"


print(job())
print(job(KeyError("k")))
attempt("Timed, ValueError", lambda: job(ValueError("v")))
print(job.__name__, Timed("x")._recreate_cm().name)


class Fresh(ContextDecorator):
    made = 0

    def __init__(self):
        self.n = Fresh.made
        Fresh.made += 1

    def _recreate_cm(self):
        return Fresh()

    def __enter__(self):
        print("  enter", self.n)

    def __exit__(self, *exc):
        print("  exit", self.n)


@Fresh()
def f():
    return "f"


print(f(), f())

print("== suppress")
with suppress(KeyError, IndexError):
    [][1]
print("suppressed IndexError")
with suppress(LookupError):
    {}["x"]
print("suppressed a subclass")
with suppress((KeyError, (IndexError,))):
    [][0]
print("suppressed by a nested tuple")
with suppress():
    pass
attempt("suppress(KeyError), ZeroDivisionError", lambda: exec("with suppress(KeyError):\n 1/0", globals()))
attempt("suppress(), ValueError", lambda: exec("with suppress():\n raise ValueError(1)", globals()))
attempt("suppress(1), ValueError", lambda: exec("with suppress(1):\n raise ValueError(1)", globals()))
with suppress(1):
    pass
print("suppress(1) with nothing raised")
s = suppress(ValueError)
print(sorted(vars(s)), s._exceptions)
print("__exit__ nothing ->", repr(s.__exit__(None, None, None)))
print("__exit__ match ->", repr(s.__exit__(ValueError, ValueError(), None)))
print("__exit__ no match ->", repr(s.__exit__(KeyError, KeyError(), None)))
attempt("suppress(x=1)", lambda: suppress(x=1))
# The same object used twice, and nested.
s = suppress(ValueError)
with s:
    raise ValueError
with s:
    with s:
        raise ValueError
print("reused")

print("== suppress with exception groups")


def group_case(label, types, eg):
    try:
        with suppress(*types):
            raise eg
        print(label, ": all suppressed")
    except BaseException as e:
        print(label, ":", type(e).__name__, repr(e.message), repr(e.exceptions) if isinstance(e, BaseExceptionGroup) else "",
              "same:", e is eg, "ctx:", type(e.__context__).__name__, e.__context__ is eg)


group_case("all match", [ValueError], ExceptionGroup("eg", [ValueError(1), ValueError(2)]))
group_case("some match", [ValueError], ExceptionGroup("eg", [ValueError(1), TypeError(2)]))
group_case("none match", [KeyError], ExceptionGroup("eg", [ValueError(1), TypeError(2)]))
group_case("nested", [ValueError], ExceptionGroup("outer", [ValueError(1), ExceptionGroup("inner", [ValueError(2), TypeError(3)])]))
group_case("nested all", [ValueError, TypeError], ExceptionGroup("outer", [ValueError(1), ExceptionGroup("inner", [TypeError(3)])]))
group_case("group type", [ExceptionGroup], ExceptionGroup("eg", [ValueError(1)]))
group_case("base group", [Exception], BaseExceptionGroup("beg", [ValueError(1), KeyboardInterrupt()]))
group_case("base group all", [BaseException], BaseExceptionGroup("beg", [KeyboardInterrupt()]))
group_case("lookup", [LookupError], ExceptionGroup("eg", [KeyError(1), IndexError(2), ValueError(3)]))


class MyGroup(ExceptionGroup):
    def derive(self, excs):
        return MyGroup(self.message + "!", excs)


group_case("subclass", [ValueError], MyGroup("mine", [ValueError(1), TypeError(2)]))
group_case("no types", [], ExceptionGroup("eg", [ValueError(1)]))

print("== closing")


class Thing:
    def __init__(self, name):
        self.name = name

    def close(self):
        print("  closed", self.name)


with closing(Thing("t1")) as t:
    print("got", t.name)
attempt("closing, raised inside", lambda: exec("with closing(Thing('t2')):\n raise ValueError('inside')", globals()))
c = closing(Thing("t3"))
print(sorted(vars(c)), c.thing.name, repr(c.__exit__(None, None, None)))
print(closing(thing=Thing("kw")).thing.name)
attempt("closing()", lambda: closing())
attempt("closing(1, 2)", lambda: closing(1, 2))
attempt("closing(1)", lambda: exec("with closing(1): pass", globals()))


class BadClose:
    def close(self):
        raise OSError("close failed")


attempt("closing, close raises", lambda: exec("with closing(BadClose()): pass", globals()))
attempt("closing, close raises after", lambda: exec("with closing(BadClose()):\n raise ValueError('body')", globals()))

print("== nullcontext")
with nullcontext(42) as v:
    print("nullcontext", v)
with nullcontext() as v:
    print("nullcontext", v)
with nullcontext(enter_result="kw") as v:
    print("nullcontext", v)
n = nullcontext([1])
print(sorted(vars(n)), n.enter_result, repr(n.__exit__(None, None, None)), repr(n.__exit__(ValueError, ValueError(), None)))
attempt("nullcontext, raised inside", lambda: exec("with nullcontext():\n raise ValueError('x')", globals()))
attempt("nullcontext(1, 2)", lambda: nullcontext(1, 2))
attempt("nullcontext(x=1)", lambda: nullcontext(x=1))
attempt("nullcontext(1, enter_result=2)", lambda: nullcontext(1, enter_result=2))

print("== redirect_stdout, redirect_stderr")
buf = io.StringIO()
with contextlib.redirect_stdout(buf) as got:
    print("into the buffer")
    print("same object:", got is buf)
    with contextlib.redirect_stdout(io.StringIO()):
        print("lost")
    print("again")
print(repr(buf.getvalue()))
err = io.StringIO()
with contextlib.redirect_stderr(err):
    print("warning!", file=sys.stderr)
    sys.stderr.write("written\n")
print(repr(err.getvalue()))
# The same object entered twice, nested.
first = io.StringIO()
r = contextlib.redirect_stdout(first)
with r:
    print("one")
    with r:
        print("two")
    print("three")
print(repr(first.getvalue()), sorted(vars(r)), r._old_targets)
print(sys.stdout is sys.__stdout__)
# Set back after an exception.
buf = io.StringIO()
try:
    with contextlib.redirect_stdout(buf):
        print("before")
        raise ValueError("inside redirect")
except ValueError as e:
    print("caught", e, repr(buf.getvalue()))
print(sys.stdout is sys.__stdout__)
with contextlib.redirect_stdout(None):
    seen = sys.stdout
print("inside it was", seen, sys.stdout is sys.__stdout__)
r = contextlib.redirect_stdout(new_target=io.StringIO())
print(type(r._new_target).__name__, r._stream, contextlib.redirect_stderr(None)._stream)
attempt("redirect_stdout()", lambda: contextlib.redirect_stdout())
attempt("redirect_stderr(1, 2)", lambda: contextlib.redirect_stderr(1, 2))
print(repr(r.__exit__(None, None, None)) if False else "skipped")

print("== chdir")
start = os.getcwd()
os.makedirs("cl_dir.tmp/inner", exist_ok=True)
with contextlib.chdir("cl_dir.tmp") as got:
    print(os.path.basename(os.getcwd()), got)
    with contextlib.chdir("inner"):
        print(os.path.basename(os.getcwd()))
    print(os.path.basename(os.getcwd()))
print(os.getcwd() == start)
c = contextlib.chdir(os.path.abspath("cl_dir.tmp"))
with c:
    with c:
        print("nested same:", os.path.basename(os.getcwd()))
    print(os.path.basename(os.getcwd()), len(c._old_cwd))
print(os.getcwd() == start, sorted(vars(c)), os.path.basename(c.path), c._old_cwd)
try:
    with contextlib.chdir("cl_dir.tmp"):
        raise ValueError("inside chdir")
except ValueError:
    print("restored after error:", os.getcwd() == start)
attempt("chdir to nowhere", lambda: exec("with contextlib.chdir('nowhere.tmp'): pass", globals()))
print(os.getcwd() == start)
attempt("chdir()", lambda: contextlib.chdir())
os.rmdir("cl_dir.tmp/inner")
os.rmdir("cl_dir.tmp")

print("== the abstract classes")
ACM = contextlib.AbstractContextManager
AACM = contextlib.AbstractAsyncContextManager
for t in [ACM, AACM, ContextDecorator, contextlib.AsyncContextDecorator, contextlib._GeneratorContextManager,
          contextlib._AsyncGeneratorContextManager, suppress, closing, contextlib.aclosing, nullcontext,
          contextlib.redirect_stdout, contextlib.redirect_stderr, contextlib.chdir, contextlib.ExitStack,
          contextlib.AsyncExitStack]:
    print(t.__name__, [b.__name__ for b in t.__mro__], type(t).__name__, sorted(getattr(t, "__abstractmethods__", ["-"])))
print(ACM.__doc__, "|", AACM.__doc__, "|", ContextDecorator.__doc__)
print(ACM.__slots__, AACM.__slots__, ACM.__module__)


class Has:
    def __enter__(self):
        return self

    def __exit__(self, *a):
        pass


class OnlyEnter:
    def __enter__(self):
        pass


class OnlyExit:
    def __exit__(self, *a):
        pass


class NoneEnter(Has):
    __enter__ = None


class AsyncHas:
    async def __aenter__(self):
        return self

    async def __aexit__(self, *a):
        pass


class AsyncNone(AsyncHas):
    __aexit__ = None


for c in [Has, OnlyEnter, OnlyExit, NoneEnter, AsyncHas, AsyncNone, int, io.StringIO, type(open)]:
    print(c.__name__, issubclass(c, ACM), issubclass(c, AACM))
print(isinstance(io.StringIO(), ACM), isinstance(Has(), ACM), isinstance(1, ACM), isinstance(nullcontext(), AACM))
print(ACM.__subclasshook__(Has), ACM.__subclasshook__(OnlyEnter), AACM.__subclasshook__(AsyncHas), AACM.__subclasshook__(Has))
attempt("AbstractContextManager()", lambda: ACM())
attempt("AbstractAsyncContextManager()", lambda: AACM())
print(ACM[int], AACM[str, int], type(ACM[int]).__name__)


class Mine(ACM):
    def __exit__(self, *exc):
        print("  Mine exit", super().__exit__(*exc))


with Mine() as m:
    print("Mine enter gives itself:", type(m).__name__)
print(Mine.__subclasshook__(Has), issubclass(Has, Mine), isinstance(Mine(), ACM), hasattr(Mine(), "__dict__"))


class NoExit(ACM):
    pass


attempt("NoExit()", lambda: NoExit())


class Registered:
    pass


ACM.register(Registered)
print("registered:", issubclass(Registered, ACM), isinstance(Registered(), ACM))
print(ACM.__enter__(5), ACM.__exit__(5, None, None, None))

print("== module")
print(sorted(contextlib.__all__))
print(sorted(n for n in dir(contextlib) if not n.startswith("_") and n[0].islower() and n not in ("abc", "os", "sys", "deque", "wraps")))
print(contextlib.__name__)

print("== argument errors")
gcm = passthrough()
attempt("_GeneratorContextManager.__exit__()", lambda: gcm.__exit__())
attempt("_GeneratorContextManager.__exit__(1)", lambda: gcm.__exit__(1))
attempt("_GeneratorContextManager.__exit__(1, 2)", lambda: gcm.__exit__(1, 2))
attempt("_GeneratorContextManager.__exit__(1, 2, 3, 4)", lambda: gcm.__exit__(1, 2, 3, 4))
attempt("_GeneratorContextManager.__exit__(x=1)", lambda: gcm.__exit__(None, None, None, x=1))
attempt("_GeneratorContextManager.__enter__(1)", lambda: gcm.__enter__(1))
attempt("_GeneratorContextManager(f)", lambda: contextlib._GeneratorContextManager(passthrough.__wrapped__))
attempt("_GeneratorContextManager(f, (), {}, 1)", lambda: contextlib._GeneratorContextManager(passthrough.__wrapped__, (), {}, 1))
attempt("_GeneratorContextManager(func=f, args=(), kwds={})", lambda: type(contextlib._GeneratorContextManager(func=passthrough.__wrapped__, args=(), kwds={})).__name__)
attempt("suppress().__exit__(1)", lambda: suppress().__exit__(1))
attempt("suppress().__exit__(exctype=None, excinst=None, exctb=None)", lambda: suppress().__exit__(exctype=None, excinst=None, exctb=None))
attempt("suppress().__enter__(1)", lambda: suppress().__enter__(1))
attempt("closing(t).__exit__(k=1)", lambda: closing(Thing("k")).__exit__(k=1))
attempt("closing(t).__exit__(1, 2, 3, 4, 5)", lambda: closing(Thing("five")).__exit__(1, 2, 3, 4, 5))
attempt("nullcontext().__exit__(a=1)", lambda: nullcontext().__exit__(a=1))
attempt("nullcontext().__enter__(1)", lambda: nullcontext().__enter__(1))
attempt("chdir('.').__exit__(x=1)", lambda: contextlib.chdir(".").__exit__(x=1))
attempt("redirect_stdout(1).__exit__()", lambda: contextlib.redirect_stdout(1).__exit__())
attempt("AbstractContextManager.__exit__(x)", lambda: ACM.__exit__(5))
attempt("AbstractContextManager.__enter__(x, 1)", lambda: ACM.__enter__(5, 1))
attempt("ContextDecorator()()", lambda: ContextDecorator()())
attempt("ContextDecorator()(f, g)", lambda: ContextDecorator()(print, print))
attempt("ContextDecorator()(func=f)", lambda: ContextDecorator()(func=print).__name__)
attempt("contextmanager(f, g)", lambda: contextmanager(print, print))
attempt("contextmanager(func=f)", lambda: contextmanager(func=passthrough.__wrapped__).__name__)
attempt("contextmanager(fnc=f)", lambda: contextmanager(fnc=print))


class Stream(contextlib._RedirectStream):
    _stream = "stderr"


buf = io.StringIO()
with Stream(buf):
    print("to the subclass's stream", file=sys.stderr)
print(repr(buf.getvalue()), Stream.__mro__[1].__name__)
