# warnings.deprecated, checked against CPython: on functions, methods, classes (made, and
# subclassed) and exceptions; its category (None for none) and stacklevel; the attributes it sets;
# and its errors. Then warnings that are errors, raised through calls, their tracebacks' last line.
import os
import warnings

def t(label, f):
    try:
        r = f()
    except Exception as e:
        r = type(e).__name__ + ": " + str(e)
    print(label, repr(r))

def shown(message, category, filename, lineno, file=None, line=None):
    print(f"  shown: {message!r} {category.__name__} {os.path.basename(filename)}:{lineno}")
warnings.showwarning = shown
warnings.simplefilter("always")

D = warnings.deprecated
t("message 5", lambda: D(5))
t("no message", lambda: D())
t("2 positional", lambda: D("a", "b"))
t("bad keyword", lambda: D("a", foo=1))
t("message keyword", lambda: D(message="a"))
t("category 5", lambda: type(D("a", category=5)).__name__)
t("stacklevel str", lambda: type(D("a", stacklevel="x")).__name__)
t("on 5", lambda: D("a")(5))
t("on 5, no category", lambda: D("a", category=None)(5))
t("on a str", lambda: D("a")("text"))
d = D("use g", category=FutureWarning, stacklevel=1)
print(d.message, d.category, d.stacklevel, type(d).__name__, type(d).__module__ in ("warnings", "_py_warnings"))

@D("old f")
def f(a, b=2):
    "doc of f"
    return a + b
print(f(1), f(1, b=5), f.__name__, f.__doc__, f.__deprecated__, f.__wrapped__.__name__, f.__wrapped__.__deprecated__, f.__qualname__)
print(type(f).__name__, callable(f))

@D("no warning", category=None)
def quiet():
    return 7
print(quiet(), quiet.__deprecated__, hasattr(quiet, "__wrapped__"), quiet.__name__)

@D("old class")
class C:
    def __init__(self, x):
        self.x = x
print(C(3).x, C.__deprecated__, C.__name__, type(C.__dict__["__new__"]).__name__, type(C.__dict__["__init_subclass__"]).__name__)
print(C.__new__.__deprecated__, C.__init_subclass__.__deprecated__)
class Sub(C):
    pass
print(Sub(4).x, Sub.__deprecated__)

@D("no init")
class Plain:
    pass
print(type(Plain()).__name__)
t("no init, an argument", lambda: Plain(1))
t("no init, a keyword", lambda: Plain(a=1))

@D("with new")
class WithNew:
    def __new__(cls, *a):
        print("new", a)
        return super().__new__(cls)
    def __init__(self, *a):
        print("init", a)
WithNew(1, 2)

@D("init_subclass")
class Hook:
    def __init_subclass__(cls, **kw):
        print("subclass", cls.__name__, kw)
class HookSub(Hook, flag=1):
    pass
Hook()

@D("an exception")
class OldError(Exception):
    pass
t("exception", lambda: OldError("x"))
t("raised", lambda: (_ for _ in ()).throw(OldError("y")))

def calls_f():
    return f(1)
calls_f()

@D("level 2", stacklevel=2)
def level2():
    pass
def calls_level2():
    level2()
calls_level2()

class M:
    @D("method")
    def m(self):
        return "m"
    @D("static")
    @staticmethod
    def s():
        return "s"
    @property
    @D("property")
    def p(self):
        return "p"
print(M().m(), M.s(), M().p)

@D("future", category=FutureWarning)
def fut():
    return "fut"
print(fut())

class MyDep(DeprecationWarning):
    pass
@D("mine", category=MyDep)
def mine():
    return 1
mine()

lam = D("lambda")(lambda x: x * 2)
print(lam(4))

# Filters see these as any other warning.
warnings.resetwarnings()
warnings.simplefilter("ignore")
print(f(2), C(5).x)
warnings.resetwarnings()
warnings.simplefilter("default")
for i in range(3):
    f(i)
warnings.simplefilter("error")
t("f as an error", lambda: f(1))
t("class as an error", lambda: C(1))
t("lambda as an error", lambda: lam(1))

# An error from a warning, through two calls, ends the program.
def outer():
    middle()
def middle():
    warnings.warn("the end", RuntimeWarning)
print("last")
outer()
