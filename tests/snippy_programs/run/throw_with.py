# throw() and athrow()'s arguments, and with / async with on the wrong kind of object (with the hint).
import warnings
warnings.filterwarnings("ignore", category=DeprecationWarning)
import contextlib, asyncio
def g():
    yield 1
it = g(); next(it)
for bad in ("text", 5, None, KeyError, KeyError(1)):
    try:
        it2 = g(); next(it2)
        it2.throw(bad)
    except BaseException as e:
        print(type(e).__name__, e)
try:
    with contextlib.AsyncExitStack() as s:
        pass
except BaseException as e:
    print(type(e).__name__, e)
async def m():
    try:
        async with contextlib.ExitStack() as s:
            pass
    except BaseException as e:
        print(type(e).__name__, e)
    try:
        async with object() as s:
            pass
    except BaseException as e:
        print(type(e).__name__, e)
asyncio.run(m())
try:
    with object():
        pass
except BaseException as e:
    print(type(e).__name__, e)
class A:
    async def __aenter__(self): pass
    async def __aexit__(self, *a): pass
try:
    with A():
        pass
except BaseException as e:
    print(type(e).__name__, e)
import collections
class OnlyAexit:
    async def __aexit__(self, *a): pass
class OnlyAenter:
    async def __aenter__(self): pass
class Both:
    def __enter__(self): pass
    async def __aenter__(self): pass
    async def __aexit__(self, *a): pass
class NoEnter:
    def __exit__(self, *a): pass
    async def __aenter__(self): pass
    async def __aexit__(self, *a): pass
for c in (OnlyAexit, OnlyAenter, Both, NoEnter, collections.OrderedDict):
    try:
        with c():
            pass
    except TypeError as e:
        print(e)
class Sub(collections.OrderedDict): pass
Sub.__module__ = "x.y"
try:
    with Sub(): pass
except TypeError as e:
    print(e)
def g():
    yield 1
for args in [("text",), (int,), (KeyError, "x"), (KeyError(1), "x"), (KeyError, None), (KeyError, KeyError(5)), (KeyError, ValueError(5)), (KeyError(1), None)]:
    it = g(); next(it)
    try:
        it.throw(*args)
    except BaseException as e:
        print(args, type(e).__name__, repr(e))
async def c():
    pass
co = c()
try:
    co.throw("text")
except BaseException as e:
    print("coro", type(e).__name__, e)
def g():
    yield 1
it = g(); next(it)
try:
    it.throw(KeyError, (1, 2))
except KeyError as e:
    print(repr(e))
async def ag():
    yield 1
import asyncio
async def m():
    a = ag()
    await a.__anext__()
    try:
        await a.athrow("t")
    except TypeError as e:
        print(e)
    a = ag()
    await a.__anext__()
    try:
        await a.athrow(KeyError, "v")
    except KeyError as e:
        print(repr(e))
asyncio.run(m())
co.close()
