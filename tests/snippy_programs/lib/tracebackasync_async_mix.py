# asyncio's combinators interleaved at random (a fixed seed): gather, wait, wait_for, shield,
# TaskGroup and timeout(0) over small coroutines that step with sleep(0), fail, or swallow a
# cancellation, while the main task cancels some of them (with messages) at chosen rounds. Every
# event and every outcome is logged in order; no timer with a real delay is used.
import asyncio
import random

def outcome(x):
    if isinstance(x, BaseException):
        if isinstance(x, BaseExceptionGroup):
            return type(x).__name__ + "[" + ", ".join(outcome(e) for e in x.exceptions) + "]"
        return type(x).__name__ + repr(x.args)
    return repr(x)

def scenario(seed):
    rnd = random.Random(seed)
    log = []

    async def leaf(name, steps, mode):
        log.append(f"{name} start")
        try:
            for i in range(steps):
                await asyncio.sleep(0)
                log.append(f"{name} step {i}")
            if mode == "fail":
                log.append(f"{name} raises")
                raise ValueError(name)
            return name
        except asyncio.CancelledError as e:
            log.append(f"{name} cancelled{e.args}")
            if mode == "deaf":
                await asyncio.sleep(0)
                log.append(f"{name} goes on")
                return name + " (deaf)"
            raise
        finally:
            log.append(f"{name} finally")

    def make_leaf(tag):
        return leaf(tag, rnd.randint(0, 3), rnd.choice(["ok", "ok", "fail", "deaf"]))

    async def combo(kind, tag):
        log.append(f"{tag} {kind} begins")
        try:
            if kind == "gather":
                flag = rnd.random() < 0.5
                r = await asyncio.gather(*(make_leaf(f"{tag}.{i}") for i in range(rnd.randint(1, 3))), return_exceptions=flag)
            elif kind == "wait":
                ts = [asyncio.create_task(make_leaf(f"{tag}.{i}"), name=f"{tag}.{i}") for i in range(rnd.randint(1, 3))]
                when = rnd.choice([asyncio.FIRST_COMPLETED, asyncio.FIRST_EXCEPTION, asyncio.ALL_COMPLETED])
                done, pending = await asyncio.wait(ts, return_when=when)
                r = (sorted(t.get_name() for t in done), sorted(t.get_name() for t in pending))
                for t in done:
                    if not t.cancelled():
                        t.exception()
                for t in pending:
                    t.cancel()
            elif kind == "wait_for":
                r = await asyncio.wait_for(make_leaf(f"{tag}.0"), rnd.choice([None, 0, 10]))
            elif kind == "shield":
                inner = asyncio.create_task(make_leaf(f"{tag}.0"))
                try:
                    r = await asyncio.shield(inner)
                except asyncio.CancelledError:
                    log.append(f"{tag} shield cancelled, inner done={inner.done()}")
                    raise
            elif kind == "group":
                async with asyncio.TaskGroup() as tg:
                    ts = [tg.create_task(make_leaf(f"{tag}.{i}")) for i in range(rnd.randint(1, 3))]
                r = [t.result() for t in ts]
            elif kind == "timeout0":
                async with asyncio.timeout(0):
                    r = await make_leaf(f"{tag}.0")
            else:
                async with asyncio.timeout(None) as cm:
                    if rnd.random() < 0.5:
                        cm.reschedule(asyncio.get_running_loop().time() - 1)
                    r = await make_leaf(f"{tag}.0")
            log.append(f"{tag} {kind} gave {outcome(r)}")
            return r
        except BaseException as e:
            log.append(f"{tag} {kind} raised {outcome(e)}")
            raise

    async def main():
        # Exceptions of tasks no one asks about are not reported (CPython would, as they are freed).
        asyncio.get_running_loop().set_exception_handler(lambda loop, context: None)
        kinds = ["gather", "wait", "wait_for", "shield", "group", "timeout0", "timeout_none"]
        tops = []
        for i in range(rnd.randint(1, 4)):
            tops.append(asyncio.create_task(combo(rnd.choice(kinds), f"c{i}")))
        for r in range(8):
            for i, t in enumerate(tops):
                if rnd.random() < 0.12 and not t.done():
                    msg = rnd.choice([None, f"stop c{i}"])
                    log.append(f"main cancels c{i} ({msg}) -> {t.cancel(msg)}")
            await asyncio.sleep(0)
        for r in range(10):
            await asyncio.sleep(0)
        results = await asyncio.gather(*tops, return_exceptions=True)
        log.append("results " + ", ".join(outcome(x) for x in results))
        for r in range(4):
            await asyncio.sleep(0)

    asyncio.run(main())
    return log

for seed in range(80):
    print(f"--- scenario {seed}")
    for line in scenario(seed):
        print(line)
