# raise T(a) made and raised in one, except T matched by its class first (the Snippy speed plan,
# part 12): each kind of T, the order things are worked out in, contexts, and matching.
import traceback

def show(label, f):
    try:
        f()
    except BaseException as e:
        print(label, type(e).__name__, e.args, repr(e.__context__), e.__cause__)

def say(v):
    print("  arg", v)
    return v

class MyError(ValueError):
    pass
class WithInit(Exception):
    def __init__(self, a):
        super().__init__("made", a)
        self.a = a
class WithNew(Exception):
    def __new__(cls, a):
        print("  new", a)
        return super().__new__(cls, a)
class NotExc:
    def __init__(self, a):
        self.a = a
def maker(a):
    return KeyError(a)

def r1(): raise ValueError(say(1))
def r2(): raise MyError(say(2))
def r3(): raise WithInit(say(3))
def r4(): raise WithNew(say(4))
def r5(): raise NotExc(say(5))
def r6(): raise maker(say(6))
def r7(): raise OSError(say(7))
def r8(): raise KeyError(say("k"))
def r9(): raise StopIteration(say(9))
def r10(): raise (lambda a: IndexError(a))(say(10))
def r11(): raise undefined_name(say(11))
for i, f in enumerate([r1, r2, r3, r4, r5, r6, r7, r8, r9, r10, r11]):
    show(i + 1, f)

# A class name rebound: the one at the raise.
def rebound():
    ValueError = TypeError
    raise ValueError("x")
show("rebound", rebound)

# Raised while handling another: its context.
def during():
    try:
        raise ValueError("first")
    except ValueError:
        raise KeyError("second")
show("during", during)
def during_from():
    try:
        raise ValueError("first")
    except ValueError as e:
        raise KeyError("second") from e
show("from", during_from)
def nested():
    try:
        try:
            raise ValueError(1)
        except ValueError:
            raise TypeError(2)
    except TypeError:
        raise IndexError(3)
show("nested", nested)

# Matching: own class, base classes, tuples, a class not an exception's, a bare except.
for t in [ValueError, Exception, BaseException, (KeyError, ValueError), (KeyError, IndexError), LookupError]:
    try:
        try:
            raise ValueError(t.__name__ if isinstance(t, type) else len(t))
        except t:
            print("caught by", t if isinstance(t, tuple) else t.__name__)
    except ValueError as e:
        print("passed", e)
try:
    try:
        raise ValueError(1)
    except int:
        print("no")
except TypeError as e:
    print("TypeError", e)
try:
    raise MyError(5)
except ValueError as e:
    print("base caught", type(e).__name__, e)

# The traceback's line, where it was raised and through a call.
def inner():
    raise ValueError("deep")
def outer():
    inner()
try:
    outer()
except ValueError as e:
    tb = traceback.extract_tb(e.__traceback__)
    print([(f.name, f.lineno) for f in tb])

# Many rounds: the class's way kept, then a class made later through the same raise.
def many(cls):
    n = 0
    for i in range(1000):
        try:
            if i % 2:
                raise cls(i)
        except Exception as e:
            n += 1
    return n
print(many(ValueError), many(MyError), many(WithInit))

# An error the runtime raises in an except block: the one handled its context.
def runtime_in_handler():
    try:
        raise ValueError("handled")
    except ValueError:
        return 1 + "a"
show("runtime", runtime_in_handler)
def key_in_handler():
    try:
        raise ValueError("handled")
    except ValueError:
        return {}["missing"]
show("key", key_in_handler)

# In place, as CPython words it.
for op in ["+=", "-=", "*=", "**=", "@=", "//=", "<<=", "|=", "%="]:
    for a, b in [(1, "a"), ("a", 1), ([1], 2.5), ((1,), 2.5)]:
        try:
            x = a
            if op == "+=": x += b
            elif op == "-=": x -= b
            elif op == "*=": x *= b
            elif op == "**=": x **= b
            elif op == "@=": x @= b
            elif op == "//=": x //= b
            elif op == "<<=": x <<= b
            elif op == "|=": x |= b
            else: x %= b
        except TypeError as e:
            print(op, repr(a), repr(b), "->", e)

# Uncaught at last: its context's traceback shown first.
def last():
    try:
        raise ValueError("inner")
    except ValueError:
        n = 0
        n += "x"
last()
