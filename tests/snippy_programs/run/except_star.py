# except* (PEP 654): what each clause gets, what is raised at the end, contexts and tracebacks.
import sys
def show(label, f):
    try:
        f()
        print(label, "-> nothing")
    except BaseException as e:
        print(label, "->", repr(e), "ctx", repr(e.__context__), "cause", repr(e.__cause__))
        if isinstance(e, BaseExceptionGroup):
            for x in e.exceptions:
                print("   member", repr(x), "ctx", repr(x.__context__))

def t1():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2), KeyError(3)])
    except* KeyError as g:
        print("  keys", repr(g), repr(sys.exception()))
    except* ValueError as g:
        print("  values", repr(g))
def t2():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2), TypeError(3)])
    except* KeyError:
        print("  keys")
def t3():
    try:
        raise KeyError("naked")
    except* KeyError as g:
        print("  naked", repr(g), type(g).__name__)
def t4():
    try:
        raise KeyError("naked")
    except* ValueError:
        print("  no")
def t5():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2)])
    except* KeyError:
        raise
def t6():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2)])
    except* KeyError:
        raise RuntimeError("new")
def t7():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2), OSError(3)])
    except* KeyError:
        raise RuntimeError("new")
    except* ValueError:
        raise
def t8():
    try:
        raise KeyError("naked")
    except* KeyError:
        raise
def t9():
    try:
        raise KeyboardInterrupt()
    except* KeyboardInterrupt as g:
        print("  ki", repr(g), type(g).__name__)
def t10():
    try:
        raise ExceptionGroup("eg", [KeyError(1)])
    except* ExceptionGroup:
        pass
def t11():
    try:
        raise ExceptionGroup("eg", [KeyError(1)])
    except* (KeyError, ValueError) as g:
        print("  tuple", repr(g))
    else:
        print("  else")
    finally:
        print("  finally")
def t12():
    try:
        pass
    except* KeyError:
        pass
    else:
        print("  else ran")
def t13():
    try:
        raise ExceptionGroup("eg", [ExceptionGroup("inner", [KeyError(1), ValueError(2)]), KeyError(3)])
    except* KeyError as g:
        print("  nested", repr(g))
def t14():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2)])
    except* KeyError as g:
        raise g
def t15():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2)])
    except* KeyError:
        raise RuntimeError("a")
    except* ValueError:
        raise RuntimeError("b")
def t16():
    try:
        raise ExceptionGroup("eg", [KeyError(1)])
    except* 5:
        pass
def t17():
    for i in range(3):
        try:
            raise ExceptionGroup("eg", [KeyError(i)])
        except* KeyError as g:
            print("  loop", i, repr(g))
    print("  g after?", "g" in dir())
def t18():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2)])
    except* KeyError:
        raise ExceptionGroup("mine", [TypeError(9)])
for name in sorted([n for n in dir() if n.startswith("t") and n[1:].isdigit()], key=lambda n: int(n[1:])):
    show(name, globals()[name])
eg = ExceptionGroup("eg", [KeyError(1), ValueError(2)])
def t5():
    global orig
    try:
        raise eg
    except* KeyError:
        raise
try:
    t5()
except Exception as e:
    print("t5 same", e is eg)
def n1():
    try:
        raise KeyError("naked")
    except* KeyError:
        raise RuntimeError("r")
try:
    n1()
except BaseException as e:
    print("n1", repr(e), repr(e.__context__))
def n2():
    try:
        raise KeyError("naked")
    except* ValueError:
        pass
    except* KeyError as g:
        raise g
try:
    n2()
except BaseException as e:
    print("n2", repr(e), repr(e.__context__))
def n3():
    try:
        raise ExceptionGroup("eg", [KeyError(1), ValueError(2)])
    except* KeyError:
        pass
    except* ValueError:
        raise
try:
    n3()
except BaseException as e:
    print("n3", repr(e))
class MyEG(ExceptionGroup):
    def derive(self, excs):
        return MyEG(self.message + "!", excs)
def n4():
    try:
        raise MyEG("m", [KeyError(1), ValueError(2)])
    except* KeyError as g:
        print("n4 match", repr(g))
try:
    n4()
except BaseException as e:
    print("n4", repr(e))
def n5():
    try:
        raise ExceptionGroup("eg", [KeyError(1)])
    except* KeyError:
        try:
            raise TypeError("inner")
        except TypeError:
            pass
        raise
try:
    n5()
except BaseException as e:
    print("n5", repr(e))
class MyEG(ExceptionGroup):
    def derive(self, excs):
        return MyEG(self.message + "!", excs)
def two():
    try:
        raise MyEG("m", [KeyError(1), ValueError(2), TypeError(3)])
    except* KeyError:
        pass
    except* ValueError:
        pass
try:
    two()
except BaseException as e:
    print("two", repr(e))
import traceback
def a():
    raise ExceptionGroup("eg", [KeyError(1), ValueError(2)])
def kept():
    try:
        a()
    except* KeyError:
        raise
def new():
    try:
        a()
    except* KeyError:
        raise RuntimeError("x")
for f in (kept, new):
    try:
        f()
    except BaseException as e:
        print(f.__name__, [(fs.name, fs.lineno) for fs in traceback.extract_tb(e.__traceback__)])
        for x in e.exceptions:
            print("  ", repr(x), [(fs.name, fs.lineno) for fs in traceback.extract_tb(x.__traceback__)])
