# asyncio's cancellation: cancel(msg) before a task starts, while it sleeps, while it awaits a
# future or another task; the message as await and result() give it; cancelling() and
# uncancel(); a task that swallows it; CancelledError through try/finally with an await in the
# finally; a task cancelling itself; futures' states and InvalidStateError; done callbacks'
# order and remove_done_callback; call_soon handles cancelled; tasks' names.
import asyncio

log = []

def show(*a):
    print(*a)

async def sleeper(name, n=1):
    try:
        for i in range(n):
            await asyncio.sleep(0)
        await asyncio.get_running_loop().create_future()
    except asyncio.CancelledError as e:
        show(name, "got CancelledError", e.args)
        raise
    finally:
        show(name, "finally")

async def message_cases():
    show("== messages")
    t = asyncio.create_task(sleeper("a"))
    await asyncio.sleep(0)
    show(t.cancel("boom"), t.cancelling(), t.done())
    try:
        await t
    except asyncio.CancelledError as e:
        show("await gave", e.args)
    for i in range(2):
        try:
            t.result()
        except asyncio.CancelledError as e:
            show("result gave", e.args)
    try:
        t.exception()
    except asyncio.CancelledError as e:
        show("exception gave", e.args)
    show(t.cancelled(), t.done(), t.cancel(), t.cancelling(), t.uncancel(), t.uncancel(), t.cancelling())

    show("== before it starts")
    t = asyncio.create_task(sleeper("b"))
    show(t.cancel("early"), t.cancel("again"), t.cancelling())
    try:
        await t
    except asyncio.CancelledError as e:
        show("await gave", e.args)
    try:
        t.result()
    except asyncio.CancelledError as e:
        show("result gave", e.args)

    show("== no message")
    t = asyncio.create_task(sleeper("c", 2))
    await asyncio.sleep(0)
    t.cancel()
    try:
        await t
    except asyncio.CancelledError as e:
        show("await gave", e.args, repr(e))

async def swallow_cases():
    show("== swallowed")
    async def swallower():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show("swallowed, cancelling", asyncio.current_task().cancelling())
        await asyncio.sleep(0)
        show("still running")
        return "finished anyway"
    t = asyncio.create_task(swallower())
    await asyncio.sleep(0)
    t.cancel()
    show(await t, t.cancelled(), t.cancelling())

    show("== uncancelled")
    async def uncanceller():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            me = asyncio.current_task()
            show("uncancel", me.cancelling(), me.uncancel(), me.cancelling())
        await asyncio.sleep(0)
        return "ok"
    t = asyncio.create_task(uncanceller())
    await asyncio.sleep(0)
    t.cancel()
    show(await t)

    show("== cancelled twice, swallowed once")
    async def twice():
        for i in range(3):
            try:
                await asyncio.sleep(10)
            except asyncio.CancelledError as e:
                show("round", i, e.args, asyncio.current_task().cancelling())
                if i == 1:
                    raise
    t = asyncio.create_task(twice())
    await asyncio.sleep(0)
    t.cancel("one")
    await asyncio.sleep(0)
    t.cancel("two")
    await asyncio.sleep(0)
    show(t.done(), t.cancelled(), t.cancelling())

    show("== cancel while it is ready to run")
    async def busy():
        for i in range(3):
            show("busy", i)
            await asyncio.sleep(0)
    t = asyncio.create_task(busy())
    await asyncio.sleep(0)
    t.cancel("ready")
    t.cancel("ready again")
    try:
        await t
    except asyncio.CancelledError as e:
        show("await gave", e.args, t.cancelling())

    show("== swallowed then cancelled again before its next await")
    async def stubborn():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show("first swallowed", asyncio.current_task().cancelling())
        show("between")
        try:
            await asyncio.sleep(0)
        except asyncio.CancelledError as e:
            show("second", e.args)
            return "kept going"
        return "not cancelled again"
    t = asyncio.create_task(stubborn())
    await asyncio.sleep(0)
    t.cancel("x")
    t.cancel("y")
    show(await t, t.cancelling())

async def finally_cases():
    show("== try/finally with awaits")
    async def cleanup():
        try:
            await asyncio.sleep(10)
        finally:
            show("cleaning")
            await asyncio.sleep(0)
            show("cleaned")
    t = asyncio.create_task(cleanup())
    await asyncio.sleep(0)
    t.cancel()
    try:
        await t
    except asyncio.CancelledError:
        show("cleanup cancelled", t.cancelled())

    show("== finally raises something else")
    async def other():
        try:
            await asyncio.sleep(10)
        finally:
            raise ValueError("from finally")
    t = asyncio.create_task(other())
    await asyncio.sleep(0)
    t.cancel()
    try:
        await t
    except ValueError as e:
        show("ValueError", e, t.cancelled())


    show("== cancels itself")
    async def selfish():
        me = asyncio.current_task()
        show("cancel self", me.cancel("me"))
        show("still here")
        try:
            await asyncio.sleep(0)
        except asyncio.CancelledError as e:
            show("self", e.args)
            raise
    t = asyncio.create_task(selfish())
    try:
        await t
    except asyncio.CancelledError as e:
        show("selfish", e.args)

    show("== cancel a task waiting on a task")
    inner = asyncio.create_task(sleeper("inner"))
    async def outer():
        try:
            return await inner
        except asyncio.CancelledError as e:
            show("outer got", e.args)
            raise
    o = asyncio.create_task(outer())
    await asyncio.sleep(0)
    await asyncio.sleep(0)
    o.cancel("from main")
    try:
        await o
    except asyncio.CancelledError as e:
        show("outer gave", e.args, inner.cancelled(), o.cancelled())

    show("== inner swallows, outer cancelled anyway")
    async def deaf():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show("deaf swallowed")
        return "deaf done"
    inner = asyncio.create_task(deaf())
    o = asyncio.create_task(outer())
    await asyncio.sleep(0)
    await asyncio.sleep(0)
    o.cancel()
    try:
        show("outer result", await o)
    except asyncio.CancelledError as e:
        show("outer cancelled", e.args)
    show(inner.result(), o.cancelled())

async def future_cases():
    show("== futures")
    loop = asyncio.get_running_loop()
    f = loop.create_future()
    show(repr(f), f.cancel("fm"), repr(f), f.cancel(), f.cancelled(), f.done())
    try:
        f.result()
    except asyncio.CancelledError as e:
        show("result", e.args)
    try:
        f.set_result(1)
    except asyncio.InvalidStateError as e:
        show("InvalidStateError", e)
    f2 = loop.create_future()
    try:
        f2.result()
    except asyncio.InvalidStateError as e:
        show("InvalidStateError", e)
    try:
        f2.exception()
    except asyncio.InvalidStateError as e:
        show("InvalidStateError", e)
    f2.set_result(5)
    show(repr(f2), f2.result(), f2.exception())
    try:
        f2.set_exception(ValueError())
    except asyncio.InvalidStateError as e:
        show("InvalidStateError", e)
    f3 = loop.create_future()
    f3.set_exception(ValueError("v"))
    show(repr(f3), repr(f3.exception()))
    try:
        f3.result()
    except ValueError as e:
        show("raised", e)
    f4 = loop.create_future()
    f4.set_exception(StopIteration())
    show(repr(f4.exception()), repr(f4.exception().__cause__))
    f5 = loop.create_future()
    f5.set_exception(KeyError)
    show(repr(f5), repr(f5.exception()))
    show(f5.get_loop() is loop, asyncio.isfuture(f5), asyncio.isfuture(5))

    show("== done callbacks")
    f = loop.create_future()
    def cb(tag):
        def run(fut):
            show("cb", tag, fut.result() if not fut.cancelled() else "cancelled")
        return run
    a, b = cb("a"), cb("b")
    f.add_done_callback(a)
    f.add_done_callback(b)
    f.add_done_callback(a)
    f.add_done_callback(cb("c"))
    show("removed", f.remove_done_callback(a), f.remove_done_callback(a))
    loop.call_soon(show, "soon before")
    f.set_result("r")
    loop.call_soon(show, "soon after")
    f.add_done_callback(cb("late"))
    show("set, nothing run yet")
    await asyncio.sleep(0)
    show("one round")
    await asyncio.sleep(0)

    show("== handles")
    h1 = loop.call_soon(show, "h1")
    h2 = loop.call_soon(show, "h2")
    h3 = loop.call_soon(show, "h3", "with", "args")
    h2.cancel()
    show(h2.cancelled(), h1.cancelled())
    await asyncio.sleep(0)
    h1.cancel()
    show(h1.cancelled())

    show("== awaiting a future in two tasks")
    f = loop.create_future()
    async def waiter(n):
        try:
            show("waiter", n, await f)
        except asyncio.CancelledError as e:
            show("waiter", n, "cancelled", e.args)
    ts = [asyncio.create_task(waiter(n)) for n in range(3)]
    await asyncio.sleep(0)
    ts[1].cancel("only one")
    await asyncio.sleep(0)
    show(f.cancelled(), f.done())
    f2 = loop.create_future()
    async def waiter2(n):
        try:
            show("waiter2", n, await f2)
        except asyncio.CancelledError as e:
            show("waiter2", n, "cancelled", e.args)
    ts2 = [asyncio.create_task(waiter2(n)) for n in range(2)]
    await asyncio.sleep(0)
    f2.cancel("future itself")
    await asyncio.sleep(0)
    if not f.done():
        f.set_result("value")
    await asyncio.gather(*ts, *ts2)

async def name_cases():
    show("== names")
    t = asyncio.create_task(asyncio.sleep(0), name="named")
    t2 = asyncio.create_task(asyncio.sleep(0))
    show(t.get_name(), t2.get_name(), asyncio.current_task().get_name())
    t.set_name(42)
    show(repr(t.get_name()))
    await asyncio.gather(t, t2)
    show(len(asyncio.all_tasks()), asyncio.current_task() in asyncio.all_tasks(), t in asyncio.all_tasks())
    show(t.get_coro().__name__ if hasattr(t.get_coro(), "__name__") else "?", t.done(), t.result())

async def main():
    await message_cases()
    await swallow_cases()
    await finally_cases()
    await future_cases()
    await name_cases()
    return "main done"

show(asyncio.run(main()))

async def second():
    show("second run", asyncio.current_task().get_name())
    t = asyncio.create_task(asyncio.sleep(0))
    show(t.get_name())
    await t
    loop = asyncio.get_running_loop()
    loop.call_soon(show, "left over 1")
    def chain(n):
        show("chain", n)
        if n < 6:
            loop.call_soon(chain, n + 1)
    loop.call_soon(chain, 0)
    async def lingering():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show("lingering cancelled at shutdown")
            await asyncio.sleep(0)
            show("lingering after its await")
            raise
    asyncio.create_task(lingering())
    await asyncio.sleep(0)
    show("second returns")
    return "second done"

show(asyncio.run(second()))

async def third():
    show("third run", asyncio.current_task().get_name())
    raise KeyError("from main")

try:
    asyncio.run(third())
except KeyError as e:
    show("asyncio.run raised", repr(e))

async def cancelled_main():
    asyncio.current_task().cancel("main cancelled")
    await asyncio.sleep(0)

try:
    asyncio.run(cancelled_main())
except asyncio.CancelledError as e:
    show("asyncio.run raised CancelledError", e.args)
show(asyncio.CancelledError.__module__, asyncio.InvalidStateError.__module__, asyncio.TimeoutError is TimeoutError,
     issubclass(asyncio.CancelledError, BaseException), issubclass(asyncio.CancelledError, Exception))
