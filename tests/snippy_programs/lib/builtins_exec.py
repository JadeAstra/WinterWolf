# exec, eval and compile: code compiled as the program runs, in the namespaces it is given.
import sys

# The namespaces: a dict given, the module's own where none is.
g = {}
exec("a = 1\nb = a + 1", g)
print(sorted(k for k in g if k != "__builtins__"), g["b"])
exec("c = 3")
print(c)
x = 10
exec("x += 1")
print(x)
print(eval("x * 2"), eval("a", {"a": 5}), eval("a + b", {"a": 1}, {"b": 2}))

# Locals and globals apart: functions and classes see the globals.
g, l = {"v": "global"}, {"v": "local"}
exec("""
w = v
def f():
    return v
class K:
    k = v
r = (w, f(), K.k, [v for _ in range(1)], list(v for _ in range(1)))
""", g, l)
print(l["r"], sorted(l), sorted(k for k in g if k != "__builtins__"))

# In a function: its locals seen, not changed.
def inside():
    y = 2
    exec("y = 3; z = 4")
    print(y, "z" in locals(), eval("y + 1"))
    ns = {}
    exec("y = 5", globals(), ns)
    print(ns)
inside()

# In a class body: its namespace.
class C:
    exec("w = 5")
    q = eval("w + 1")
print(C.w, C.q)

# Functions, classes, generators, closures, lambdas, super, made in exec'd code.
ns = {"__name__": "made"}
exec('''
import math
from functools import reduce
def gen(n):
    for i in range(n):
        yield i * i
def outer():
    k = 3
    def inner(m):
        return k * m
    return inner
class Base:
    def hello(self):
        return "base"
class Derived(Base):
    def hello(self):
        return "derived+" + super().hello()
sq = lambda t: t * t
total = reduce(lambda p, q: p + q, gen(4))
root = math.isqrt(50)
''', ns)
print(list(ns["gen"](4)), ns["outer"]()(5), ns["Derived"]().hello(), ns["sq"](7), ns["total"], ns["root"])
print(ns["Derived"].__module__, ns["gen"].__module__, ns["Derived"].__qualname__, repr(ns["Base"]))

# globals() is the module's: what is set in it is set in the module.
globals()["made_here"] = 42
print(made_here)
exec("from_exec = 7", globals())
print(from_exec)
del globals()["made_here"]
try:
    made_here
except NameError as e:
    print("NameError:", e)

# del, global and nonlocal in exec'd code.
g = {"t": 1}
exec("del t\ntry:\n    t\nexcept NameError as e:\n    msg = str(e)", g)
print(g["msg"], "t" in g)
g = {}
exec("def setg():\n    global gv\n    gv = 'set'\nsetg()", g)
print(g["gv"])

# compile(): code objects, run as often as wanted, in any namespace.
code = compile("n * 2", "<calc>", "eval")
print(type(code).__name__, code.co_filename, code.co_name, [eval(code, {"n": i}) for i in range(4)])
block = compile("acc.append(len(acc))", "<block>", "exec")
acc = []
for _ in range(3):
    exec(block)
print(acc)

# "single": the interactive prompt's statements, whose expressions are shown.
exec(compile("1 + 1", "<single>", "single"))
exec(compile("None", "<single>", "single"))
exec(compile("for i in range(3): i * 10" + chr(10), "<single>", "single"))
exec(compile("'text'", "<single>", "single"))
import builtins
print(builtins._)
shown = []
old = sys.displayhook
sys.displayhook = lambda v: shown.append(v)
exec(compile("[1, 2]", "<single>", "single"))
sys.displayhook = old
print(shown)

# print() follows sys.stdout.
class Grab:
    def __init__(self):
        self.parts = []
    def write(self, s):
        self.parts.append(s)
        return len(s)
    def flush(self):
        pass
grab = Grab()
sys.stdout = grab
print("caught", 1)
exec("print('from exec')")
sys.stdout = sys.__stdout__
print(grab.parts)

# Errors: what CPython says.
for src, mode in [("x = = 1", "exec"), ("x = 1", "eval"), ("a\nb", "single"), ("def f(:\n  pass", "exec"), ("if 1:\nprint(2)", "exec")]:
    try:
        compile(src, "<bad>", mode)
    except SyntaxError as e:
        print(type(e).__name__, e.msg, e.filename, e.lineno, repr(e.text), "|", e)
for bad in [lambda: exec(5), lambda: eval([]), lambda: exec("1", []), lambda: compile("1", "s", "nope"),
            lambda: eval("1", {}, 5), lambda: exec(), lambda: compile("1", "s")]:
    try:
        bad()
    except (TypeError, ValueError) as e:
        print(type(e).__name__, e)
try:
    exec("1 / 0")
except ZeroDivisionError as e:
    print("ZeroDivisionError", e)
try:
    eval("undefined_name")
except NameError as e:
    print("NameError", e)
d = {}
exec("pass", d)
print(list(d), eval("len('ab')", {"len": lambda s: 99}), eval("__name__"), eval("__name__", {}))

# A mapping of one's own as the locals.
class Upper(dict):
    def __getitem__(self, k):
        return k.upper()
print(eval("hello + ' ' + world", {}, Upper()))

# Code in code.
print(eval("eval('1 + 2') * 3"))
exec("exec('inner = 9')")
print(inner)

# An error in a function exec made: its traceback names <string>.
exec("def boom():\n    return 1 / 0\n", g)
g["boom"]()
