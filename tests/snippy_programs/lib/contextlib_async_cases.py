# contextlib, the async half: asynccontextmanager (normal exits, exceptions thrown in and swallowed,
# re-raised or replaced, StopAsyncIteration and StopIteration inside, generators that do not yield,
# yield twice or yield again after athrow, the messages), AsyncContextDecorator, aclosing,
# nullcontext with async with, and AsyncExitStack (its sync and async callbacks, enter_context and
# enter_async_context with their TypeErrors, pop_all, aclose, chains of __context__).
import asyncio
import sys
import contextlib
from contextlib import asynccontextmanager, aclosing, AsyncExitStack, AsyncContextDecorator, nullcontext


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


def name(x):
    return None if x is None else type(x).__name__


async def attempt(label, coro_fn):
    try:
        r = await coro_fn()
        print(label, "->", repr(r))
    except BaseException as e:
        print(label, "raised", chain(e))
        return e


events = []


@asynccontextmanager
async def tag(name, *, upper=True):
    """An async tag."""
    events.append("<%s>" % name)
    try:
        await asyncio.sleep(0)
        yield name.upper() if upper else name
    finally:
        events.append("</%s>" % name)


@asynccontextmanager
async def swallow(kind):
    try:
        yield "s"
    except kind as e:
        print("  generator caught", chain(e))


@asynccontextmanager
async def reraise():
    try:
        yield
    except BaseException as e:
        print("  reraising", chain(e))
        raise


@asynccontextmanager
async def replace(new, how):
    try:
        yield
    except Exception as e:
        if how == "plain":
            raise new
        if how == "from":
            raise new from e
        if how == "from None":
            raise new from None


@asynccontextmanager
async def passthrough():
    yield "p"


@asynccontextmanager
async def catches(kind, how):
    try:
        yield
    except kind as e:
        print("  caught", chain(e))
        if how == "return":
            return
        if how == "reraise":
            raise
        if how == "new":
            raise kind("new one")
        if how == "runtime":
            raise RuntimeError("from the generator")


@asynccontextmanager
async def never():
    if False:
        yield


@asynccontextmanager
async def twice():
    try:
        yield 1
        yield 2
    finally:
        print("  twice closed")


@asynccontextmanager
async def again_after_throw():
    try:
        yield 1
    except ValueError:
        print("  yielding again")
        try:
            yield 2
        finally:
            print("  again closed")


@asynccontextmanager
async def raises_before():
    raise KeyError("before")
    yield


@asynccontextmanager
async def raises_after():
    yield
    raise KeyError("after")


@asynccontextmanager
async def stop_before():
    raise StopAsyncIteration("early")
    yield


@asynccontextmanager
async def stop_iter_before():
    raise StopIteration("early sync")
    yield


async def body_none():
    pass


async def body_raise():
    raise ValueError("in body")


async def main():
    print("== asynccontextmanager: normal exit")
    async with tag("a") as got:
        events.append(got)
    async with tag("b", upper=False) as got:
        events.append(got)
    print(events)
    print(tag.__name__, tag.__doc__, tag.__wrapped__.__name__)
    cm = tag("c")
    print(type(cm).__name__, cm.__doc__, sorted(vars(cm)), cm.args, cm.kwds)
    async with cm as v:
        print("in c:", v)
    print(sorted(vars(cm)))
    cm = passthrough()
    print(await cm.__aenter__(), "__aexit__ ->", await cm.__aexit__(None, None, None))
    print(asynccontextmanager.__name__, type(asynccontextmanager).__name__)

    print("== asynccontextmanager: exceptions thrown in")
    async with swallow(ValueError):
        raise ValueError("bad")
    print("after swallowing")
    try:
        async with swallow(ValueError):
            raise KeyError("k")
    except KeyError as e:
        print("KeyError went on:", chain(e))
    cm = swallow(ValueError)
    await cm.__aenter__()
    print("__aexit__ with a class only ->", await cm.__aexit__(ValueError, None, None))
    original = KeyError("orig")
    try:
        async with reraise():
            raise original
    except KeyError as e:
        print("same object:", e is original, chain(e))
    for how in ["plain", "from", "from None"]:
        try:
            async with replace(TypeError("new"), how):
                raise ValueError("old")
        except BaseException as e:
            print(how, ":", chain(e))
    for exc in [ValueError("v"), RuntimeError("r"), StopIteration("s"), StopAsyncIteration("sa"), GeneratorExit(),
                KeyboardInterrupt(), ExceptionGroup("eg", [ValueError(1)])]:
        try:
            async with passthrough():
                raise exc
        except BaseException as e:
            print("passthrough", type(exc).__name__, "same:", e is exc, chain(e))

    print("== asynccontextmanager: StopIteration and StopAsyncIteration inside")
    for kind in [StopIteration, StopAsyncIteration]:
        for how in ["return", "reraise", "new", "runtime"]:
            s = kind("body")
            try:
                async with catches(kind, how):
                    raise s
                print(kind.__name__, how, ": swallowed")
            except BaseException as e:
                print(kind.__name__, how, ":", "same" if e is s else "other", chain(e))
    r = RuntimeError("body")
    try:
        async with reraise():
            raise r
    except RuntimeError as e:
        print("RuntimeError reraised:", e is r, chain(e))

    print("== asynccontextmanager: generators that misbehave")
    for gen in [never, twice, again_after_throw, raises_before, raises_after, stop_before, stop_iter_before]:
        for body in [body_none, body_raise]:
            async def run():
                async with gen():
                    await body()
                return "done"
            e = await attempt("%s/%s" % (gen.__name__, body.__name__), run)
            if e is not None:
                print("   cause:", chain(e.__cause__), "suppress:", e.__suppress_context__)
    cm = passthrough()
    async with cm:
        pass
    await attempt("entered again", lambda: cm.__aenter__())

    def not_async_gen():
        return 5
    await attempt("not an async generator", lambda: asynccontextmanager(not_async_gen)().__aenter__())
    try:
        asynccontextmanager()
    except TypeError as e:
        print("asynccontextmanager():", e)

    print("== as decorators")
    events.clear()

    @tag("call")
    async def work(x):
        """Doubles."""
        events.append(x)
        return x * 2
    print(await work(5), await work(6), events, work.__name__, work.__doc__)

    @swallow(ZeroDivisionError)
    async def divide(a, b):
        return a / b
    print(await divide(6, 3), await divide(1, 0))

    class Timed(AsyncContextDecorator):
        async def __aenter__(self):
            print("  start")
            return self

        async def __aexit__(self, *exc):
            print("  end", name(exc[1]))
            return exc[0] is KeyError

    @Timed()
    async def job(fail=None):
        if fail:
            raise fail
        return "done"
    print(await job(), await job(KeyError("k")))
    await attempt("Timed, ValueError", lambda: job(ValueError("v")))

    print("== aclosing, nullcontext")

    class Res:
        def __init__(self):
            self.closed = False

        async def aclose(self):
            print("  aclose called")
            self.closed = True
    r = Res()
    async with aclosing(r) as got:
        print("aclosing gives it:", got is r, r.closed)
    print("closed after:", r.closed, sorted(vars(aclosing(r))))
    try:
        async with aclosing(Res()):
            raise ValueError("inside aclosing")
    except ValueError as e:
        print("went on:", e)

    async def ticks():
        try:
            for i in range(10):
                yield i
        finally:
            print("  ticks finalized")
    async with aclosing(ticks()) as t:
        async for i in t:
            if i == 2:
                break
    print("after the async for")
    try:
        aclosing()
    except TypeError as e:
        print("aclosing():", e)
    await attempt("aclosing(1)", lambda: aclosing(1).__aexit__(None, None, None))
    async with nullcontext(9) as v:
        print("async nullcontext", v)
    n = nullcontext()
    print(await n.__aenter__(), await n.__aexit__(None, None, None))

    print("== AsyncExitStack")
    events.clear()
    async with AsyncExitStack() as stack:
        for n in ["x", "y"]:
            print("entered", await stack.enter_async_context(tag(n)))

        async def later(what, **kw):
            print("  async callback", what, sorted(kw.items()))
            return True
        print(stack.push_async_callback(later, "one", callback=1) is later)
        print(stack.callback(print, "  sync callback") is print)
        print(stack.enter_context(nullcontext("sync cm")))
        print("inside", events)
    print(events)

    async def swallow_exit(*exc):
        print("  swallowed", name(exc[1]), "sys.exception:", name(sys.exception()))
        return True

    async with AsyncExitStack() as stack:
        print(stack.push_async_exit(swallow_exit) is swallow_exit)
        raise ValueError("gone")
    print("after swallowed")

    class ACM:
        def __init__(self, label, result=None):
            self.label = label
            self.result = result

        async def __aenter__(self):
            print("  aentered", self.label)
            return self.label

        async def __aexit__(self, t, v, tb):
            print("  %s __aexit__" % self.label, name(v))
            return self.result

    async with AsyncExitStack() as stack:
        a = ACM("pushed", True)
        print(stack.push_async_exit(a) is a)
        raise KeyError("k")
    print("after the pushed ACM")

    async with AsyncExitStack() as stack:
        stack.push_async_callback(later, "moved")
        moved = stack.pop_all()
        print(type(moved).__name__)
    print("left the first stack")
    await moved.aclose()
    await moved.aclose()

    for thing in [object(), 5, ACM, nullcontext]:
        await attempt("enter_async_context(%s)" % name(thing), lambda: AsyncExitStack().enter_async_context(thing))
    e = await attempt("enter_async_context(object())", lambda: AsyncExitStack().enter_async_context(object()))
    print("  cause and context:", chain(e.__cause__), chain(e.__context__), e.__suppress_context__)

    class SyncOnly:
        def __enter__(self):
            return self

        def __exit__(self, *a):
            pass
    await attempt("enter_async_context(SyncOnly())", lambda: AsyncExitStack().enter_async_context(SyncOnly()))
    try:
        AsyncExitStack().enter_context(ACM("async only"))
    except TypeError as e:
        print("enter_context(ACM):", chain(e))
    for meth in ["enter_async_context", "push_async_exit", "push_async_callback"]:
        try:
            r = getattr(AsyncExitStack(), meth)()
            if asyncio.iscoroutine(r):
                await r
        except TypeError as e:
            print(meth + "():", e)
    try:
        AsyncExitStack(1)
    except TypeError as e:
        print("AsyncExitStack(1):", e)
    c = AsyncExitStack().aclose()
    print("aclose gives a coroutine:", asyncio.iscoroutine(c))
    await c

    print("== AsyncExitStack: exceptions raised in callbacks")

    def raiser(exc, is_async):
        if is_async:
            async def cb(*details):
                print("  async raising", chain(exc), "given", name(details[1]) if details else "nothing", "sys.exception:", name(sys.exception()))
                raise exc
        else:
            def cb(*details):
                print("  raising", chain(exc), "given", name(details[1]) if details else "nothing", "sys.exception:", name(sys.exception()))
                raise exc
        return cb

    async def run(label, pushes, body=None, outer=None):
        async def go():
            async with AsyncExitStack() as stack:
                for p, is_async in pushes:
                    if is_async:
                        stack.push_async_exit(p)
                    else:
                        stack.push(p)
                if body is not None:
                    raise body
        try:
            if outer is not None:
                try:
                    raise outer
                except BaseException:
                    await go()
            else:
                await go()
            print(label, ": nothing raised")
        except BaseException as e:
            print(label, ":", chain(e))

    for a in [False, True]:
        for b in [False, True]:
            await run("two raise %s %s" % (a, b), [(raiser(KeyError(1), a), a), (raiser(KeyError(2), b), b)])
            await run("two raise, body %s %s" % (a, b), [(raiser(KeyError(1), a), a), (raiser(KeyError(2), b), b)], ValueError("body"))
            await run("two raise, body, outer %s %s" % (a, b), [(raiser(KeyError(1), a), a), (raiser(KeyError(2), b), b)], ValueError("body"), OSError("outer"))
            await run("two raise, outer %s %s" % (a, b), [(raiser(KeyError(1), a), a), (raiser(KeyError(2), b), b)], None, OSError("outer"))
    await run("raise then swallow", [(swallow_exit, True), (raiser(KeyError(1), True), True)], ValueError("body"))
    await run("swallow then raise", [(raiser(KeyError(1), True), True), (swallow_exit, True)], ValueError("body"))
    first = KeyError("first")
    await run("same one twice", [(raiser(first, True), True), (raiser(first, False), False)], ValueError("body"))

    s = AsyncExitStack()
    s.push_async_callback(raiser(KeyError(1), True))
    s.callback(raiser(KeyError(2), False))
    await attempt("aclose raising", lambda: s.aclose())
    s = AsyncExitStack()
    await attempt("__aexit__()", lambda: s.__aexit__())
    s = AsyncExitStack()
    s.push_async_exit(swallow_exit)
    await attempt("__aexit__(None, v, None)", lambda: s.__aexit__(None, ValueError("v"), None))
    s = AsyncExitStack()
    s.push_async_exit(lambda *a: print("  not awaitable"))
    await attempt("push_async_exit of a sync function", lambda: s.aclose())



asyncio.run(main())
