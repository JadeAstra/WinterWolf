# unittest.mock's AsyncMock: awaiting, return_value, side_effect, the assert_awaited family,
# async magic methods of MagicMock and AsyncMock, patch of async functions.
import asyncio
import re
from unittest.mock import AsyncMock, MagicMock, Mock, call, patch, sentinel


def r(x):
    return re.sub(r"id='\d+'", "id='X'", repr(x))


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", r(v))


async def ashow(label, aw):
    try:
        v = await aw
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", r(v))


async def main():
    print("-- awaiting")
    m = AsyncMock()
    print(r(m), r(m.child))
    coro = m(1, k=2)
    print(type(coro).__name__, m.called, m.call_count, m.await_count)
    v = await coro
    print(r(v), m.await_count, r(m.await_args), r(m.await_args_list), r(m.call_args))
    m.return_value = 5
    print(await m())
    m.side_effect = KeyError("ak")
    await ashow("side_effect exc", m())
    m.side_effect = [1, 2]
    print(await m(), await m())
    await ashow("exhausted", m())
    async def coro_fn(x):
        return x * 10
    m.side_effect = coro_fn
    print(await m(3))
    m.side_effect = lambda x: x + 1
    print(await m(3))
    m.side_effect = None
    m.return_value = sentinel.r
    print(r(await m()))
    print("-- assert_awaited family")
    a = AsyncMock()
    show("awaited none", a.assert_awaited)
    show("awaited_once none", a.assert_awaited_once)
    show("awaited_with none", lambda: a.assert_awaited_with(1))
    show("awaited_once_with none", lambda: a.assert_awaited_once_with(1))
    show("any_await none", lambda: a.assert_any_await(1))
    show("has_awaits none", lambda: a.assert_has_awaits([call(1)]))
    show("not_awaited none", a.assert_not_awaited)
    c = a(1)
    show("called not awaited", a.assert_called_once)
    show("awaited before", a.assert_awaited)
    await c
    await a(2, x=3)
    show("awaited", a.assert_awaited)
    show("awaited_once", a.assert_awaited_once)
    show("awaited_with ok", lambda: a.assert_awaited_with(2, x=3))
    show("awaited_with bad", lambda: a.assert_awaited_with(1))
    show("awaited_once_with", lambda: a.assert_awaited_once_with(2, x=3))
    show("any_await ok", lambda: a.assert_any_await(1))
    show("any_await bad", lambda: a.assert_any_await(9))
    show("has_awaits ok", lambda: a.assert_has_awaits([call(1), call(2, x=3)]))
    show("has_awaits bad", lambda: a.assert_has_awaits([call(2, x=3), call(1)]))
    show("has_awaits any_order", lambda: a.assert_has_awaits([call(2, x=3), call(1)], any_order=True))
    show("has_awaits any_order bad", lambda: a.assert_has_awaits([call(5)], any_order=True))
    show("not_awaited", a.assert_not_awaited)
    print(a.await_count, r(a.await_args_list), r(a.mock_calls))
    a.reset_mock()
    print(a.await_count, a.await_args, a.await_args_list)
    n = AsyncMock(name="named")
    await n()
    await n()
    show("named awaited_once", n.assert_awaited_once)
    print("-- children of AsyncMock")
    p = AsyncMock()
    c1 = p.method()
    print(r(p.method), type(c1).__name__)
    c1.close()
    await p.method(4)
    print(r(p.mock_calls), p.method.await_count)
    p.method.return_value = "child rv"
    print(await p.method())
    print("-- MagicMock async magics")
    mm = MagicMock()
    async with mm as v:
        print(r(v))
    print(r(mm.mock_calls))
    mm.__aenter__.return_value = "entered"
    async with mm as v:
        print(v)
    mm = MagicMock()
    mm.__aiter__.return_value = [1, 2, 3]
    print([x async for x in mm])
    mm = MagicMock()
    print([x async for x in mm])
    am = AsyncMock()
    async with am as v:
        print(r(v))
    am.__aiter__.return_value = iter("ab")
    print([x async for x in am])
    print(r(am.__aenter__), r(am.__len__), len(am))
    show("AsyncMock exit", lambda: am.__aexit__.assert_awaited_once())
    print("-- spec of an async function")
    async def target_fn(a, b=2):
        return a
    sm = Mock(spec=target_fn)
    print(r(sm), type(sm).__name__ if False else "")
    m2 = MagicMock(spec=target_fn)
    print(r(m2), type(m2(1)).__name__ if False else "")
    class Svc:
        async def fetch(self, x):
            return x
        def sync(self):
            return 1
    s = MagicMock(spec=Svc)
    print(r(s.fetch), r(s.sync))
    print(await s.fetch(1) is s.fetch.return_value)
    s2 = AsyncMock(spec=Svc)
    print(r(s2.fetch), r(s2.sync))
    print("-- wraps and patch")
    async def real(x):
        return "real " + str(x)
    w = AsyncMock(wraps=real)
    print(await w(1))
    with patch(__name__ + ".helper") as h:
        print(r(h))
        print(r(await helper()))
    print(await helper())
    with patch(__name__ + ".helper", new_callable=AsyncMock) as h:
        h.return_value = "patched"
        print(await helper())
    print("-- concurrency")
    g = AsyncMock(side_effect=lambda i: i * i)
    print(await asyncio.gather(g(1), g(2), g(3)))
    print(g.await_count, r(g.await_args_list))


async def helper():
    return "helper"


asyncio.run(main())
print("-- outside a loop")
m = AsyncMock()
c = m()
print(m.call_count, m.await_count)
c.close()
print(asyncio.run(AsyncMock(return_value=3)()))
