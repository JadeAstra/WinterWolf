# contextlib: contextmanager (as a with, a decorator and a method), suppress, closing,
# nullcontext, redirect_stdout/stderr, chdir, ExitStack and the abstract classes.
import contextlib
import io
import os
import sys
from contextlib import contextmanager, suppress, closing, nullcontext, ExitStack

log = []

@contextmanager
def tag(name):
    """Wraps a block in a tag."""
    log.append("<%s>" % name)
    try:
        yield name.upper()
    finally:
        log.append("</%s>" % name)

with tag("a") as got:
    log.append(got)
print(log)
print(tag.__name__, tag.__doc__, tag.__wrapped__.__name__)

# An exception in the block reaches the generator, which may deal with it.
@contextmanager
def catching():
    try:
        yield
    except ValueError as e:
        print("caught in generator:", e)

with catching():
    raise ValueError("bad")
print("after catching")

try:
    with catching():
        raise KeyError("k")
except KeyError as e:
    print("KeyError went on:", e)

# The generator must yield once, and stop.
@contextmanager
def never():
    if False:
        yield

try:
    with never():
        pass
except RuntimeError as e:
    print("RuntimeError:", e, e.__suppress_context__)

@contextmanager
def twice():
    yield 1
    yield 2

try:
    with twice():
        pass
except RuntimeError as e:
    print("RuntimeError:", e)

# A StopIteration raised in the block.
@contextmanager
def plain():
    yield

try:
    with plain():
        raise StopIteration("stop")
except StopIteration as e:
    print("StopIteration went on:", e)

# Used as a decorator, made afresh for each call.
log.clear()
@tag("call")
def work(x):
    log.append(x * 2)
    return x + 1

print(work(3), work(4), log)

# On a method.
class Res:
    def __init__(self, name):
        self.name = name
    @contextmanager
    def opened(self, mode):
        print("open", self.name, mode)
        yield self
        print("close", self.name)

with Res("file").opened("r") as r:
    print("using", r.name)

# suppress
with suppress(KeyError, IndexError):
    [][1]
print("suppressed IndexError")
try:
    with suppress(KeyError):
        1 / 0
except ZeroDivisionError:
    print("ZeroDivisionError not suppressed")
with suppress():
    pass
try:
    with suppress(ValueError):
        raise ExceptionGroup("eg", [ValueError(1), TypeError(2)])
except ExceptionGroup as eg:
    print("rest of group:", repr(eg.exceptions))

# closing
class Thing:
    def close(self):
        print("Thing closed")

with closing(Thing()) as t:
    print("got", type(t).__name__)

# nullcontext
with nullcontext(42) as v:
    print("nullcontext", v)
with nullcontext() as v:
    print("nullcontext", v)

# redirect_stdout, redirect_stderr
buf = io.StringIO()
with contextlib.redirect_stdout(buf):
    print("into the buffer")
    with contextlib.redirect_stdout(io.StringIO()):
        print("lost")
    print("again")
print(repr(buf.getvalue()))
err = io.StringIO()
with contextlib.redirect_stderr(err):
    print("warning!", file=sys.stderr)
print(repr(err.getvalue()))

# chdir
start = os.getcwd()
os.makedirs("cl_dir.tmp", exist_ok=True)
with contextlib.chdir("cl_dir.tmp"):
    print(os.path.basename(os.getcwd()))
print(os.getcwd() == start)
os.rmdir("cl_dir.tmp")

# ExitStack
with ExitStack() as stack:
    for n in ["x", "y", "z"]:
        print("entered", stack.enter_context(tag(n)))
    stack.callback(print, "callback", 1, sep="-")
print(log[-6:])

def suppressor(*exc):
    print("suppressor saw", exc[0].__name__)
    return True

with ExitStack() as stack:
    stack.push(suppressor)
    raise ValueError("gone")
print("after suppressed")

# A callback that raises replaces the exception; the old one is its context.
def boom(*exc):
    raise KeyError("from callback")

try:
    with ExitStack() as stack:
        stack.push(boom)
        raise ValueError("first")
except KeyError as e:
    print("KeyError", e, "context", repr(e.__context__))

# pop_all
with ExitStack() as stack:
    stack.callback(print, "moved callback")
    moved = stack.pop_all()
print("left the first stack")
moved.close()

try:
    with ExitStack() as stack:
        stack.enter_context(object())
except TypeError as e:
    print("TypeError:", e)

# Subclassing AbstractContextManager and ContextDecorator.
class Mine(contextlib.AbstractContextManager):
    def __exit__(self, *exc):
        print("Mine exit")

with Mine() as m:
    print("Mine enter gives itself:", type(m).__name__)

class Timed(contextlib.ContextDecorator):
    def __enter__(self):
        print("start")
        return self
    def __exit__(self, *exc):
        print("end")
        return False

@Timed()
def job():
    print("job")
    return "done"

print(job())
print(issubclass(contextlib._GeneratorContextManager, contextlib.AbstractContextManager))
