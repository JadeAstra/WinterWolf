# contextlib's async half: asynccontextmanager (with async with, as a decorator, errors thrown in),
# aclosing, AsyncExitStack (async contexts, async exit callbacks, the sync ones it has too),
# AbstractAsyncContextManager.
import asyncio
import contextlib
from contextlib import asynccontextmanager, aclosing, AsyncExitStack

log = []

@asynccontextmanager
async def tag(name):
    """An async tag."""
    log.append(f"<{name}>")
    try:
        await asyncio.sleep(0)
        yield name.upper()
    finally:
        log.append(f"</{name}>")

@asynccontextmanager
async def catching():
    try:
        yield
    except ValueError as e:
        print("caught in generator:", e)

@asynccontextmanager
async def never():
    if False:
        yield

@asynccontextmanager
async def twice():
    yield 1
    yield 2

async def ticks():
    for i in range(3):
        yield i
    print("ticks closed early" if False else "ticks done")

class Res:
    def __init__(self):
        self.closed = False
    async def aclose(self):
        self.closed = True

async def main():
    async with tag("a") as got:
        log.append(got)
    print(log, tag.__name__, tag.__doc__)

    async with catching():
        raise ValueError("bad")
    try:
        async with catching():
            raise KeyError("k")
    except KeyError as e:
        print("KeyError went on:", e)
    try:
        async with never():
            pass
    except RuntimeError as e:
        print("RuntimeError:", e)
    try:
        async with twice():
            pass
    except RuntimeError as e:
        print("RuntimeError:", e)

    log.clear()
    @tag("call")
    async def work(x):
        log.append(x)
        return x * 2
    print(await work(5), await work(6), log)

    r = Res()
    async with aclosing(r) as got:
        print("aclosing gives it:", got is r, r.closed)
    print("closed after:", r.closed)

    log.clear()
    async with AsyncExitStack() as stack:
        for n in ["x", "y"]:
            print("entered", await stack.enter_async_context(tag(n)))
        async def later(what):
            print("async callback", what)
        stack.push_async_callback(later, "one")
        stack.callback(print, "sync callback")
        print("inside", log)
    print(log)

    async def swallow(*exc):
        print("swallowed", exc[0].__name__)
        return True
    async with AsyncExitStack() as stack:
        stack.push_async_exit(swallow)
        raise ValueError("gone")
    print("after swallowed")

    async with AsyncExitStack() as stack:
        stack.push_async_callback(later, "moved")
        moved = stack.pop_all()
    print("left the first stack")
    await moved.aclose()

    try:
        async with AsyncExitStack() as stack:
            await stack.enter_async_context(object())
    except TypeError as e:
        print("TypeError:", e)

    class Mine(contextlib.AbstractAsyncContextManager):
        async def __aexit__(self, *exc):
            print("Mine aexit")
    async with Mine() as m:
        print("Mine aenter gives itself:", type(m).__name__)
    print(issubclass(contextlib._AsyncGeneratorContextManager, contextlib.AbstractAsyncContextManager))

asyncio.run(main())
