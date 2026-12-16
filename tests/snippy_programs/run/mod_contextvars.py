# contextvars as CPython's: ContextVar, Token, Context and copy_context; each asyncio task runs
# in a copy of the context it was made in, and call_soon's context=.
import asyncio
import contextvars
from contextvars import ContextVar, Context, Token, copy_context

def r(o):
    # A repr with its address taken out.
    s = repr(o)
    while " at 0x" in s:
        i = s.index(" at 0x")
        j = i + 6
        while j < len(s) and s[j] in "0123456789abcdef":
            j += 1
        s = s[:i] + s[j:]
    return s

print(sorted(n for n in dir(contextvars) if not n.startswith("_")))
v = ContextVar("v")
w = ContextVar("w", default=7)
print(v.name, w.name, r(v), r(w), w.get(), w.get(8), v.get(9))
try:
    v.get()
except LookupError as e:
    print("LookupError", r(e.args[0]), e.args[0] is v)
t = v.set(1)
print(v.get(), r(t), t.var is v, t.old_value is Token.MISSING, r(Token.MISSING), isinstance(t, Token))
t2 = v.set(2)
print(v.get(), t2.old_value)
v.reset(t2)
print(v.get())
try:
    v.reset(t2)
except RuntimeError as e:
    print("RuntimeError", r(e))
try:
    w.reset(t)
except ValueError as e:
    print("ValueError", r(e))
v.reset(t)
print(v.get("gone"))
with v.set(5) as tk:
    print("in with", v.get(), tk.var is v)
print("after with", v.get("gone"))

ctx = copy_context()
print(type(ctx).__name__, len(ctx), v in ctx, w in ctx, list(ctx.keys()) == [])
v.set("outer")
print(v in ctx, ctx.get(v, "no"), copy_context()[v], len(copy_context()))

def inside(a, b=0):
    v.set("inner")
    w.set(a + b)
    return v.get(), w.get(), copy_context()[v]

print(ctx.run(inside, 1, b=2))
print(v.get(), w.get(), ctx[v], ctx[w], sorted((k.name, x) for k, x in ctx.items()), sorted(k.name for k in ctx), len(ctx))
try:
    ctx[ContextVar("x")]
except KeyError as e:
    print("KeyError", r(e.args[0]))
c2 = ctx.copy()
c2.run(v.set, "copied")
print(ctx[v], c2[v], sorted(x for x in c2.values() if isinstance(x, str)))
def nested():
    ctx.run(lambda: None)
try:
    ctx.run(nested)
except RuntimeError as e:
    print("RuntimeError", r(e))
empty = Context()
print(len(empty), empty.run(lambda: v.get("none in empty")))
try:
    ctx.run()
except TypeError as e:
    print("TypeError", e)
for bad in (lambda: ContextVar(), lambda: ContextVar(1), lambda: ContextVar("a", 2), lambda: Context(1), lambda: v.set(),
            lambda: v.reset(1), lambda: ctx[1], lambda: Token(), lambda: v.get(1, 2)):
    try:
        bad()
    except (TypeError, RuntimeError) as e:
        print(type(e).__name__, e)
try:
    class Sub(ContextVar):
        pass
except TypeError as e:
    print("TypeError", e)
print(ContextVar("a") == ContextVar("a"), hash(v) == hash(v), {v: 1}[v])

async def worker(name, n):
    v.set(name)
    await asyncio.sleep(0)
    return name, v.get(), n.get()

async def main():
    n = ContextVar("n", default="dflt")
    v.set("main")
    n.set("from main")
    res = await asyncio.gather(worker("a", n), worker("b", n))
    print(res, v.get())
    t = asyncio.create_task(worker("c", n), context=empty.copy())
    print(await t, v.get())
    loop = asyncio.get_running_loop()
    done = asyncio.Event()
    def cb(tag):
        print("callback", tag, v.get("unset"))
        done.set()
    side = Context()
    side.run(v.set, "side")
    loop.call_soon(cb, "with context", context=side)
    await done.wait()
    done.clear()
    loop.call_soon(cb, "plain")
    await done.wait()
    print(asyncio.current_task().get_context()[v], t.get_context()[v])

asyncio.run(main())
print(v.get())
