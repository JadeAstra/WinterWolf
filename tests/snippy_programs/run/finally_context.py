# The context of what a finally block raises: what was on its way out.
import sys
def show(label, f):
    try:
        r = f()
        print(label, "->", r)
    except BaseException as e:
        print(label, "->", repr(e), "ctx", repr(e.__context__), "ctx2", repr(e.__context__.__context__ if e.__context__ else None))
def f1():
    try:
        raise KeyError("k")
    finally:
        raise ValueError("v")
def f2():
    try:
        return 1
    finally:
        print("  exc in finally:", sys.exception())
def f3():
    try:
        raise KeyError("k")
    finally:
        print("  exc in finally:", repr(sys.exception()))
def f4():
    try:
        try:
            raise KeyError("k")
        finally:
            raise ValueError("v")
    finally:
        raise TypeError("t")
def f6():
    try:
        raise KeyError("k")
    except KeyError:
        raise ValueError("v")
    finally:
        raise TypeError("t")
def f7():
    try:
        raise KeyError("k")
    finally:
        try:
            raise ValueError("v")
        except ValueError as e:
            print("  inner ctx", repr(e.__context__))
def g():
    try:
        yield 1
    finally:
        raise ValueError("in gen finally")
def f8():
    it = g()
    next(it)
    it.throw(KeyError("thrown"))
def f9():
    it = g()
    next(it)
    it.close()
for n in sorted([n for n in dir() if n[0] == "f" and n[1:].isdigit()], key=lambda n: int(n[1:])):
    show(n, globals()[n])
