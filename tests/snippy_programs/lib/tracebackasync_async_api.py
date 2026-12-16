# asyncio's combinators and their order of events: gather (results in order, return_exceptions,
# a failure, cancelling the gather, the same awaitable twice, futures already done), wait
# (FIRST_COMPLETED, FIRST_EXCEPTION, ALL_COMPLETED, timeout), wait_for (timeouts, a timeout of 0,
# an inner task that swallows cancellation), timeout() and timeout_at() (reschedule, expired,
# nested), TaskGroup (all well, a failure cancelling the rest, an ExceptionGroup, the parent
# cancelled), shield, sleep(0) and sleep with a result, call_later, as_completed, and queues,
# events, locks and semaphores waking in order.
import asyncio

def show(*a):
    print(*a)

def names(tasks):
    return sorted(t.get_name() for t in tasks)

async def step(tag, n=1, result=None):
    for i in range(n):
        show(tag, "step", i)
        await asyncio.sleep(0)
    return result if result is not None else tag

async def fail(tag, n=0, exc=ValueError):
    for i in range(n):
        await asyncio.sleep(0)
    show(tag, "raising")
    raise exc(tag)

async def gather_cases():
    show("== gather")
    show(await asyncio.gather(step("a", 2), step("b", 1), step("c", 0)))
    show(await asyncio.gather())
    show(await asyncio.gather(fail("f1", 1), step("ok", 3), return_exceptions=True))
    try:
        await asyncio.gather(step("slow", 4), fail("f2", 1))
    except ValueError as e:
        show("gather raised", e)
    await asyncio.sleep(0)
    await asyncio.sleep(0)
    await asyncio.sleep(0)
    loop = asyncio.get_running_loop()
    f = loop.create_future()
    f.set_result("ready")
    coro = step("twice", 1)
    show(await asyncio.gather(f, coro, coro, f))
    show("-- cancelling a gather")
    g = asyncio.gather(step("g1", 5), step("g2", 5))
    await asyncio.sleep(0)
    show("cancel gather", g.cancel("stop"))
    try:
        await g
    except asyncio.CancelledError as e:
        show("gather cancelled", e.args, g.cancelled())
    show("-- a child cancelled")
    t1 = asyncio.create_task(step("c1", 3))
    t2 = asyncio.create_task(step("c2", 1))
    g = asyncio.gather(t1, t2, return_exceptions=True)
    await asyncio.sleep(0)
    t1.cancel("child")
    show(await g)
    t1 = asyncio.create_task(step("d1", 3))
    t2 = asyncio.create_task(step("d2", 1))
    g = asyncio.gather(t1, t2)
    await asyncio.sleep(0)
    t1.cancel("child2")
    try:
        await g
    except asyncio.CancelledError as e:
        show("gather gave", e.args, t2.done())
    show("-- cancelled gather whose child swallows")
    async def deaf():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show("deaf swallowed")
        return "deaf"
    g = asyncio.gather(deaf(), step("e", 2))
    await asyncio.sleep(0)
    g.cancel()
    try:
        show("gather result", await g)
    except asyncio.CancelledError as e:
        show("gather cancelled anyway", e.args)

async def wait_cases():
    show("== wait")
    ts = [asyncio.create_task(step(f"w{i}", i), name=f"w{i}") for i in range(3)]
    done, pending = await asyncio.wait(ts, return_when=asyncio.FIRST_COMPLETED)
    show(names(done), names(pending))
    done, pending = await asyncio.wait(ts)
    show(names(done), names(pending))
    ts = [asyncio.create_task(step("x0", 3), name="x0"), asyncio.create_task(fail("x1", 1), name="x1"),
          asyncio.create_task(step("x2", 5), name="x2")]
    done, pending = await asyncio.wait(ts, return_when=asyncio.FIRST_EXCEPTION)
    show(names(done), names(pending))
    done, pending = await asyncio.wait(ts, return_when=asyncio.ALL_COMPLETED)
    show(names(done), names(pending), [t.exception() for t in ts if t.get_name() == "x1"])
    done, pending = await asyncio.wait([ts[0]], return_when=asyncio.FIRST_COMPLETED)
    show("already done", names(done), names(pending))
    slow = asyncio.create_task(asyncio.sleep(10), name="slow")
    done, pending = await asyncio.wait([slow], timeout=0.01)
    show("timeout", names(done), names(pending))
    slow.cancel()
    unawaited = step("c")
    for bad in ([], [unawaited]):
        try:
            await asyncio.wait(bad)
        except (ValueError, TypeError) as e:
            show(type(e).__name__, e)
    unawaited.close()
    try:
        await asyncio.wait(ts, return_when="sometimes")
    except ValueError as e:
        show("ValueError", e)
    await asyncio.sleep(0)

async def wait_for_cases():
    show("== wait_for")
    show(await asyncio.wait_for(step("in", 2), timeout=5))
    show(await asyncio.wait_for(step("none", 1), None))
    try:
        await asyncio.wait_for(asyncio.sleep(10), timeout=0.01)
    except TimeoutError as e:
        show("TimeoutError", repr(e), type(e.__cause__).__name__, e.__context__ is e.__cause__)
    try:
        await asyncio.wait_for(step("zero", 2), timeout=0)
    except TimeoutError as e:
        show("TimeoutError at 0", repr(e))
    f = asyncio.get_running_loop().create_future()
    f.set_result("done before")
    show(await asyncio.wait_for(f, timeout=0))
    t = asyncio.create_task(step("tz", 1))
    try:
        await asyncio.wait_for(t, timeout=-1)
    except TimeoutError:
        show("negative timeout", t.cancelled())
    async def current():
        return asyncio.current_task().get_name()
    show("runs in", await asyncio.wait_for(current(), 5), asyncio.current_task().get_name())
    async def deaf():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show("deaf swallowed")
            await asyncio.sleep(0)
        return "deaf result"
    try:
        show("wait_for gave", await asyncio.wait_for(deaf(), timeout=0.01))
    except TimeoutError:
        show("TimeoutError anyway")
    try:
        await asyncio.wait_for(fail("wf", 1), 5)
    except ValueError as e:
        show("ValueError through wait_for", e)

async def timeout_cases():
    show("== timeout")
    loop = asyncio.get_running_loop()
    async with asyncio.timeout(None) as cm:
        show(repr(cm.when()), cm.expired())
        await step("t0", 1)
    show(cm.expired())
    try:
        async with asyncio.timeout(0.01) as cm:
            await asyncio.sleep(10)
    except TimeoutError as e:
        show("timed out", cm.expired(), type(e.__cause__).__name__, asyncio.current_task().cancelling())
    try:
        async with asyncio.timeout(0) as cm:
            show("inside zero")
            await asyncio.sleep(0)
            show("not reached")
    except TimeoutError:
        show("zero timed out", cm.expired())
    try:
        async with asyncio.timeout(-5):
            show("inside negative")
    except TimeoutError:
        show("not raised")
    show("negative without an await passes")
    async with asyncio.timeout(10) as cm:
        cm.reschedule(None)
        show(cm.when())
        await step("t1", 1)
    try:
        async with asyncio.timeout(None) as cm:
            cm.reschedule(loop.time() + 0.01)
            await asyncio.sleep(10)
    except TimeoutError:
        show("rescheduled timed out")
    try:
        async with asyncio.timeout_at(loop.time() + 0.01) as cm:
            await asyncio.sleep(10)
    except TimeoutError:
        show("timeout_at timed out")
    try:
        async with asyncio.timeout(0.01) as outer:
            try:
                async with asyncio.timeout(10) as inner:
                    await asyncio.sleep(10)
            except TimeoutError:
                show("inner should not")
            show("inner left by cancellation?")
    except TimeoutError:
        show("outer timed out", outer.expired(), inner.expired())
    try:
        async with asyncio.timeout(10) as outer:
            try:
                async with asyncio.timeout(0.01) as inner:
                    await asyncio.sleep(10)
            except TimeoutError:
                show("inner timed out", inner.expired(), outer.expired())
            await step("after inner", 1)
    except TimeoutError:
        show("outer should not")
    try:
        async with asyncio.timeout(0.01):
            try:
                await asyncio.sleep(10)
            except asyncio.CancelledError:
                show("swallowed inside timeout")
            await asyncio.sleep(0)
            show("after swallowing")
    except TimeoutError:
        show("TimeoutError though swallowed")
    t = asyncio.timeout(1)
    try:
        t.reschedule(5)
    except RuntimeError as e:
        show("RuntimeError", e)
    try:
        async with asyncio.timeout(0.01):
            raise KeyError("body")
    except KeyError as e:
        show("body's error kept", e)

async def taskgroup_cases():
    show("== TaskGroup")
    async with asyncio.TaskGroup() as tg:
        a = tg.create_task(step("ga", 2))
        b = tg.create_task(step("gb", 1), name="named-b")
        show("created", a.get_name() != "", b.get_name())
    show("results", a.result(), b.result())
    try:
        async with asyncio.TaskGroup() as tg:
            tg.create_task(step("s1", 5))
            tg.create_task(fail("bad", 1))
            tg.create_task(step("s2", 1))
            show("body done")
    except ExceptionGroup as eg:
        show(repr(eg), [repr(e) for e in eg.exceptions])
    try:
        async with asyncio.TaskGroup() as tg:
            tg.create_task(fail("e1", 1, KeyError))
            tg.create_task(fail("e2", 1, TypeError))
            tg.create_task(step("e3", 3))
    except ExceptionGroup as eg:
        show("both", [repr(e) for e in eg.exceptions])
    try:
        async with asyncio.TaskGroup() as tg:
            tg.create_task(step("b1", 3))
            await asyncio.sleep(0)
            raise ValueError("body failed")
    except ExceptionGroup as eg:
        show("body", repr(eg), [repr(e) for e in eg.exceptions])
    async def deaf():
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show("deaf member swallowed")
            await asyncio.sleep(0)
        show("deaf member ends")
    try:
        async with asyncio.TaskGroup() as tg:
            tg.create_task(deaf())
            tg.create_task(fail("trigger", 1))
    except ExceptionGroup as eg:
        show("with deaf", [repr(e) for e in eg.exceptions])
    try:
        tg.create_task(step("late"))
    except RuntimeError as e:
        show("RuntimeError", "is finished" in str(e))
    tg2 = asyncio.TaskGroup()
    try:
        tg2.create_task(step("early"))
    except RuntimeError as e:
        show("RuntimeError", "has not been entered" in str(e))
    show("-- parent cancelled")
    async def parent():
        try:
            async with asyncio.TaskGroup() as tg:
                tg.create_task(step("p1", 5))
                tg.create_task(sleeperish("p2"))
                await asyncio.sleep(10)
        except asyncio.CancelledError as e:
            show("parent got CancelledError", e.args)
            raise
    async def sleeperish(tag):
        try:
            await asyncio.sleep(10)
        except asyncio.CancelledError:
            show(tag, "cancelled")
            raise
    p = asyncio.create_task(parent())
    await asyncio.sleep(0)
    await asyncio.sleep(0)
    p.cancel("stop parent")
    try:
        await p
    except asyncio.CancelledError as e:
        show("parent cancelled", e.args, p.cancelled())
    show("-- nested groups")
    try:
        async with asyncio.TaskGroup() as outer:
            async def sub():
                async with asyncio.TaskGroup() as inner:
                    inner.create_task(fail("deep", 1))
                    inner.create_task(step("deep ok", 3))
            outer.create_task(sub())
            outer.create_task(step("outer ok", 4))
    except ExceptionGroup as eg:
        show(repr(eg))
        show(repr(eg.exceptions[0]), [repr(e) for e in eg.exceptions[0].exceptions])

async def shield_cases():
    show("== shield")
    inner = asyncio.create_task(step("shielded", 3, "inner result"))
    async def guard():
        return await asyncio.shield(inner)
    g = asyncio.create_task(guard())
    await asyncio.sleep(0)
    g.cancel("guard")
    try:
        await g
    except asyncio.CancelledError as e:
        show("guard cancelled", e.args, inner.done())
    show("inner", await inner)
    done = asyncio.get_running_loop().create_future()
    done.set_result(7)
    show(asyncio.shield(done) is done)
    inner = asyncio.create_task(fail("shield fails", 1))
    try:
        await asyncio.shield(inner)
    except ValueError as e:
        show("through shield", e)
    inner = asyncio.create_task(step("sc", 2))
    outer = asyncio.shield(inner)
    inner.cancel()
    try:
        await outer
    except asyncio.CancelledError:
        show("outer cancelled with inner", outer.cancelled())

async def sleep_cases():
    show("== sleep and call_later")
    loop = asyncio.get_running_loop()
    show(await asyncio.sleep(0, "zero result"), await asyncio.sleep(0.001, result="timed result"))
    order = []
    # Each due from one start: timed from its own line, a pause between two lines put "at 0.015"
    # after "late 0.03" once under load (2026-12-16); due times from one start keep their order
    # however late the loop comes to them.
    start = loop.time()
    loop.call_at(start + 0.03, order.append, "late 0.03")
    loop.call_at(start + 0.01, order.append, "late 0.01")
    h = loop.call_later(0.02, order.append, "cancelled 0.02")
    loop.call_at(start + 0.015, order.append, "at 0.015")
    loop.call_soon(order.append, "soon")
    h.cancel()
    await asyncio.sleep(0.06)
    show(order, h.cancelled())
    # Each wakes when its turn is given, a, b, then c, not by a clock: under load, tasks due
    # 10 ms apart came out of order (a task started late, or all of them past due at once).
    turns = {t: asyncio.Event() for t in "abc"}
    async def sleeper(tag):
        await turns[tag].wait()
        show("woke", tag)
        return tag
    async def turn_giver(tags):
        for t in tags:
            turns[t].set()
            await asyncio.sleep(0)
            await asyncio.sleep(0)
    show((await asyncio.gather(sleeper("c"), sleeper("a"), sleeper("b"), turn_giver("abc")))[:3])
    show("-- sleep(0) rounds")
    async def ticker(tag, n):
        for i in range(n):
            loop.call_soon(show, "callback", tag, i)
            show(tag, i)
            await asyncio.sleep(0)
    await asyncio.gather(ticker("x", 3), ticker("y", 2), ticker("z", 1))

async def as_completed_cases():
    show("== as_completed")
    # As above: each ends when its turn is given, not by a clock.
    turns = {}
    async def sleeper(tag):
        turns.setdefault(tag, asyncio.Event())
        await turns[tag].wait()
        return tag
    async def turn_giver(tags):
        for t in tags:
            await asyncio.sleep(0)
            turns.setdefault(t, asyncio.Event()).set()
            await asyncio.sleep(0)
    giver = asyncio.create_task(turn_giver("abc"))
    for f in asyncio.as_completed([sleeper("b"), sleeper("a"), sleeper("c")]):
        show("got", await f)
    await giver
    giver = asyncio.create_task(turn_giver("xy"))
    async for t in asyncio.as_completed([sleeper("y"), sleeper("x")]):
        show("async got", await t)
    await giver
    try:
        for f in asyncio.as_completed([sleeper("never")], timeout=0.01):
            await f
    except TimeoutError:
        show("as_completed timed out")

async def sync_cases():
    show("== queues, events, locks")
    q = asyncio.Queue(maxsize=2)
    async def producer():
        for i in range(5):
            await q.put(i)
            show("put", i, q.qsize())
        await q.put(None)
    async def consumer(tag):
        while True:
            item = await q.get()
            q.task_done()
            if item is None:
                show(tag, "stops")
                return
            show(tag, "got", item)
            await asyncio.sleep(0)
    await asyncio.gather(producer(), consumer("c1"))
    await q.join()
    show("joined", q.empty(), q.full())
    try:
        q.get_nowait()
    except asyncio.QueueEmpty:
        show("QueueEmpty")
    q.put_nowait(1)
    q.put_nowait(2)
    try:
        q.put_nowait(3)
    except asyncio.QueueFull:
        show("QueueFull")
    getter = asyncio.create_task(asyncio.Queue().get())
    await asyncio.sleep(0)
    getter.cancel()
    try:
        await getter
    except asyncio.CancelledError:
        show("get cancelled")
    ev = asyncio.Event()
    async def waiter(tag):
        show(tag, "waits")
        show(tag, "woke", await ev.wait())
    ws = [asyncio.create_task(waiter(t)) for t in ("e1", "e2", "e3")]
    await asyncio.sleep(0)
    ws[1].cancel()
    show("set")
    ev.set()
    show(ev.is_set())
    await asyncio.gather(*ws, return_exceptions=True)
    show(await ev.wait())
    ev.clear()
    show(ev.is_set())
    lock = asyncio.Lock()
    async def locker(tag):
        async with lock:
            show(tag, "has the lock", lock.locked())
            await asyncio.sleep(0)
            show(tag, "lets go")
    await asyncio.gather(locker("l1"), locker("l2"), locker("l3"))
    show(lock.locked())
    try:
        lock.release()
    except RuntimeError as e:
        show("RuntimeError", e)
    sem = asyncio.Semaphore(2)
    async def worker(tag):
        async with sem:
            show(tag, "in", sem.locked())
            await asyncio.sleep(0)
            await asyncio.sleep(0)
            show(tag, "out")
    await asyncio.gather(*(worker(f"s{i}") for i in range(4)))
    await lock.acquire()
    t = asyncio.create_task(lock.acquire())
    await asyncio.sleep(0)
    t.cancel()
    try:
        await t
    except asyncio.CancelledError:
        show("acquire cancelled", lock.locked())
    lock.release()
    show(lock.locked(), await lock.acquire(), lock.locked())
    lock.release()

async def main():
    await gather_cases()
    await wait_cases()
    await wait_for_cases()
    await timeout_cases()
    await taskgroup_cases()
    await shield_cases()
    await sleep_cases()
    await as_completed_cases()
    await sync_cases()
    show("tasks left", len(asyncio.all_tasks()))

asyncio.run(main())
