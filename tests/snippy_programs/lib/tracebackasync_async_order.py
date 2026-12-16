# asyncio's order of events, for many interleavings made at random (a fixed seed): tasks that
# sleep(0), await futures and each other, set futures' results and exceptions, cancel each other
# (with messages, some swallowing it, some uncancelling), schedule call_soon callbacks and done
# callbacks, and make tasks of their own. Every event is logged in the order it happens; no timers
# are used, so the order depends on the loop alone.
import asyncio
import random

def scenario(seed):
    rnd = random.Random(seed)
    log = []
    nfut = rnd.randint(1, 4)
    nwork = rnd.randint(1, 5)
    kinds = ["sleep0", "sleep0", "await", "set", "fail", "soon", "cancel", "done_cb", "child", "await_task", "yield_many"]
    plans = []
    for i in range(nwork):
        ops = []
        for k in range(rnd.randint(0, 6)):
            kind = rnd.choice(kinds)
            ops.append((kind, rnd.randrange(nfut), rnd.randrange(nwork), rnd.random() < 0.5, rnd.randint(1, 3)))
        plans.append((ops, rnd.choice(["raise", "swallow", "uncancel"])))

    async def main():
        loop = asyncio.get_running_loop()
        futs = [loop.create_future() for i in range(nfut)]
        tasks = []

        def cb(name):
            def done(f):
                state = "cancelled" if f.cancelled() else ("exc " + repr(f.exception()) if f.exception() else "result " + repr(f.result()))
                log.append(f"done_cb {name}: {state}")
            return done

        async def child(i, n):
            log.append(f"child of w{i} start")
            for k in range(n):
                await asyncio.sleep(0)
                log.append(f"child of w{i} step {k}")
            return f"child{i}"

        async def worker(i, ops, on_cancel):
            log.append(f"w{i} start")
            for kind, fi, wi, flag, n in ops:
                try:
                    if kind == "sleep0":
                        await asyncio.sleep(0)
                        log.append(f"w{i} woke")
                    elif kind == "await":
                        v = await futs[fi]
                        log.append(f"w{i} got f{fi}={v!r}")
                    elif kind == "set":
                        if not futs[fi].done():
                            futs[fi].set_result(f"from w{i}")
                            log.append(f"w{i} set f{fi}")
                    elif kind == "fail":
                        if not futs[fi].done():
                            futs[fi].set_exception(ValueError(f"w{i}"))
                            log.append(f"w{i} failed f{fi}")
                    elif kind == "soon":
                        loop.call_soon(log.append, f"soon from w{i}")
                        if flag:
                            h = loop.call_soon(log.append, f"never from w{i}")
                            h.cancel()
                    elif kind == "cancel":
                        if wi < len(tasks):
                            r = tasks[wi].cancel(f"by w{i}" if flag else None)
                            log.append(f"w{i} cancel w{wi} -> {r} ({tasks[wi].cancelling()})")
                        if flag and not futs[fi].done():
                            log.append(f"w{i} cancel f{fi} -> {futs[fi].cancel()}")
                    elif kind == "done_cb":
                        futs[fi].add_done_callback(cb(f"f{fi} by w{i}"))
                        if wi < len(tasks):
                            tasks[wi].add_done_callback(cb(f"w{wi} by w{i}"))
                    elif kind == "child":
                        c = asyncio.create_task(child(i, n))
                        if flag:
                            log.append(f"w{i} awaited child: {await c}")
                    elif kind == "await_task":
                        if wi < i:
                            r = await tasks[wi]
                            log.append(f"w{i} awaited w{wi}: {r!r}")
                    elif kind == "yield_many":
                        for k in range(n):
                            await asyncio.sleep(0)
                        log.append(f"w{i} after {n} sleeps")
                except asyncio.CancelledError as e:
                    t = asyncio.current_task()
                    log.append(f"w{i} CancelledError{e.args} at {kind} ({t.cancelling()})")
                    if on_cancel == "raise":
                        raise
                    if on_cancel == "uncancel":
                        log.append(f"w{i} uncancel -> {t.uncancel()}")
                except ValueError as e:
                    log.append(f"w{i} ValueError {e} at {kind}")
            log.append(f"w{i} end")
            return f"w{i}"

        for i, (ops, on_cancel) in enumerate(plans):
            tasks.append(asyncio.create_task(worker(i, ops, on_cancel)))
            if rnd.random() < 0.3:
                await asyncio.sleep(0)
                log.append(f"main yielded after w{i}")
        # Whatever is still waiting on a future is let go, one future a round.
        for k in range(12):
            await asyncio.sleep(0)
        for i, f in enumerate(futs):
            if not f.done():
                f.set_result(f"late {i}")
                log.append(f"main set f{i}")
                await asyncio.sleep(0)
        results = await asyncio.gather(*tasks, return_exceptions=True)
        log.append("futures " + repr([("cancelled" if f.cancelled() else repr(f.exception() or f.result())) for f in futs]))
        log.append("results " + repr([r if isinstance(r, str) else type(r).__name__ + repr(r.args) for r in results]))
        log.append("states " + repr(["cancelled" if t.cancelled() else "done" for t in tasks]))

    asyncio.run(main())
    return log

for seed in range(60):
    print(f"--- scenario {seed}")
    for line in scenario(seed):
        print(line)
