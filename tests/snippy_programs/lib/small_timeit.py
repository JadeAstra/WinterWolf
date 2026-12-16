# timeit.Timer's construction: stmt and setup as strings or callables, the source it makes, the
# code checked before it is put in a function, its errors, and the globals argument.
import timeit
from timeit import Timer

def counter():
    t = [0.0]
    def timer():
        t[0] += 1.0
        return t[0]
    return timer

def show(*args, **kw):
    try:
        t = Timer(*args, **kw)
        print(repr(t.src))
        print('  ', sorted(vars(t)), t.timeit(3))
        return t
    except Exception as e:
        print(type(e).__name__ + ':', e)
        if isinstance(e, SyntaxError):
            # (The text of an error the compiler finds after parsing is left out.)
            shown = repr(e.text) if isinstance(e, IndentationError) or e.msg == 'invalid syntax' else '-'
            print('  ', e.filename, e.lineno, e.offset, shown)

show('x = 1', timer=counter())
show('x = 1', 'y = 2', counter())
show('a = b * 2', 'b = 21\nc = 3', counter())
show('for i in range(2):\n    pass\nz = 1', 'import math\nif True:\n    w = 1', counter())
show(stmt='pass', setup='pass', timer=counter())
show(lambda: None, timer=counter())
show(lambda: None, lambda: None, counter())
show('x = 1', lambda: None, counter())
show(lambda: None, 'y = 2', counter())
show(5)
show('pass', 5)
show(5, 6)
show(None)
show('pass', None)
show(b'pass')
show('return 1')
show('yield 1')
show('break')
show('continue')
show('pass', 'break')
show('pass', 'return')
show('x = ')
show('pass', 'x = ')
show('  x = 1')
show('x = 1', '  y = 2')
show('if True:\nx = 1')
show('pass', 'def f():\n')
show('nonlocal x')
show('return', lambda: None)
show('x = 1\nreturn', lambda: None)
show(lambda: None, 'return')
show(lambda: None, 'x = (')
show('x = (', 'y = (')
show(5, 'y = (')
show('y = (', 5)
show('for i in []:\n    break\nwhile False:\n    continue', timer=counter())
show('def f():\n    break')
show('class C:\n    continue')
show('for i in []:\n    pass\nelse:\n    break')
show('while True:\n    def g():\n        break')
show('async def h():\n    async for i in x:\n        break\n    break')
show('x = [1 for i in [] if (lambda: 1)()]\nif x:\n    break')
show('global x\nx = 1', timer=counter())
show('x = y', 'y = 1', counter())
show('import sys; s = sys.maxsize', timer=counter())
show('x = 1  # a comment', '# setup comment', counter())
show('"""doc\nstring"""', timer=counter())
show('\n\nx = 1\n\n', '\n', counter())
show('x = 1\\\n + 2', timer=counter())

# globals
g = {'value': 41}
t = Timer('result = value + 1', globals=g, timer=counter())
print(t.timeit(2), sorted(k for k in g if k != '__builtins__'), 'result' in g)
t = Timer('global out; out = value * 2', globals=g, timer=counter())
t.timeit(1)
print(g['out'])
try:
    Timer('missing_name', timer=counter()).timeit(1)
except NameError as e:
    print('NameError:', e)
try:
    Timer('value', timer=counter()).timeit(1)
except NameError as e:
    print('NameError:', e)
module_value = 7
t = Timer('global seen; seen = module_value', timer=counter())
try:
    t.timeit(1)
except NameError as e:
    print('NameError:', e)
t = Timer('global seen; seen = len', timer=counter())
t.timeit(1)
print('seen' in globals(), timeit.seen)
t = Timer('seen2 = module_value', globals=globals(), timer=counter())
t.timeit(1)
print('seen2' in globals())
for bad in [5, [], 'x']:
    try:
        Timer('pass', globals=bad)
    except TypeError as e:
        print('TypeError:', e)
calls = []
t = Timer(lambda: calls.append('stmt'), lambda: calls.append('setup'), counter(), globals={})
print(t.timeit(2), calls)
print(t.repeat(2, 1), calls)

# Arguments
for args, kw in [((), {'stm': 'pass'}), (('pass', 'pass', counter(), None, 5), {}), (('pass',), {'stmt': 'pass'}), ((), {})]:
    try:
        t = Timer(*args, **kw)
        print(repr(t.src)[:60])
    except TypeError as e:
        print('TypeError:', e)
print(timeit.timeit('x = 1', number=5, timer=counter()), timeit.repeat('x = 1', 'y = 1', counter(), 3, 2))
print(timeit.timeit(lambda: None, number=0, timer=counter()))
print(repr(timeit.template), timeit.dummy_src_name, repr(timeit.reindent('a\nb\n c', 3)))
t = Timer('x = 1', timer=counter())
print(t.autorange(), t.timer is not None, callable(t.inner))
