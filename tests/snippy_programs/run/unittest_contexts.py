# assertRaises, assertRaisesRegex, assertWarns, assertWarnsRegex, assertLogs and assertNoLogs, as
# context managers and as calls: what they keep (the exception, the warning and where it was
# raised, the records), their failure messages, msg, the errors of a wrong call, and what they put
# back when they end (the warning filters, the logger's handlers, level and propagate).
import functools
import logging
import os
import re
import unittest
import warnings

class Case(unittest.TestCase):
    def runTest(self):
        pass

t = Case()

def check(label, f):
    try:
        r = f()
    except AssertionError as e:
        print(label, "| AssertionError:", re.sub(r"0x[0-9a-f]+", "0x?", str(e)))
        return
    except Exception as e:
        print(label, "|", type(e).__name__ + ":", str(e))
        return
    except BaseException as e:
        print(label, "| base", type(e).__name__ + ":", str(e))
        return
    print(label, "| ok", "" if r is None else type(r).__name__)

def raiser(kind, *args, **kwargs):
    raise kind(*args, *kwargs.values())

def quiet():
    return 5

# ---- assertRaises ----
with t.assertRaises(ZeroDivisionError) as cm:
    1 / 0
print("exception", type(cm.exception).__name__, cm.exception, cm.exception.__traceback__ is None, cm.expected)
with t.assertRaises((KeyError, IndexError)) as cm:
    [][1]
print("tuple caught", type(cm.exception).__name__)
with t.assertRaises(LookupError) as cm:
    {}["k"]
print("base caught", type(cm.exception).__name__, repr(cm.exception))
with t.assertRaises(SystemExit) as cm:
    raise SystemExit(3)
print("SystemExit", cm.exception.code)
with t.assertRaises(KeyboardInterrupt):
    raise KeyboardInterrupt
print("KeyboardInterrupt caught")
check("not raised", lambda: t.assertRaises(ValueError).__exit__(None, None, None))
def ctx_not_raised():
    with t.assertRaises(ValueError):
        pass
def ctx_tuple_not_raised():
    with t.assertRaises((ValueError, TypeError)):
        pass
def ctx_msg():
    with t.assertRaises(ValueError, msg="needed"):
        pass
def ctx_other():
    with t.assertRaises(ValueError):
        raise TypeError("other kind")
def ctx_bad_kw():
    with t.assertRaises(ValueError, nope=1):
        pass
check("ctx not raised", ctx_not_raised)
check("ctx tuple not raised", ctx_tuple_not_raised)
check("ctx msg", ctx_msg)
check("ctx other", ctx_other)
check("ctx bad kw", ctx_bad_kw)
check("call", lambda: t.assertRaises(ValueError, int, "x"))
check("call kwargs", lambda: t.assertRaises(ValueError, raiser, ValueError, "a", b="c"))
check("call not raised", lambda: t.assertRaises(ValueError, quiet))
check("call lambda", lambda: t.assertRaises(ValueError, lambda: None))
check("call partial", lambda: t.assertRaises(ValueError, functools.partial(quiet)))
check("call builtin", lambda: t.assertRaises(ValueError, len, "abc"))
check("call other", lambda: t.assertRaises(ValueError, raiser, KeyError, "k"))
check("call msg kw", lambda: t.assertRaises(TypeError, quiet, msg="passed on"))
check("call returns", lambda: t.assertRaises(ValueError, int, "q"))
check("bad type", lambda: t.assertRaises(5))
check("bad type str", lambda: t.assertRaises("ValueError", quiet))
check("bad tuple", lambda: t.assertRaises((ValueError, 5), quiet))
check("not exception", lambda: t.assertRaises(int, quiet))
check("no args", lambda: t.assertRaises())
check("subclass", lambda: t.assertRaises(Exception, raiser, ValueError, "v"))
class Mine(Exception):
    pass
check("own not raised", lambda: t.assertRaises(Mine, quiet))
check("callable not callable", lambda: t.assertRaises(ValueError, 5))

# ---- assertRaisesRegex ----
with t.assertRaisesRegex(ValueError, r"invalid literal") as cm:
    int("y")
print("regex", cm.exception, cm.expected_regex.pattern)
check("regex mismatch", lambda: t.assertRaisesRegex(ValueError, r"^nothing", int, "z"))
check("regex compiled", lambda: t.assertRaisesRegex(ValueError, __import__("re").compile("lit"), int, "z"))
check("regex not raised", lambda: t.assertRaisesRegex(ValueError, "x", quiet))
check("regex search", lambda: t.assertRaisesRegex(KeyError, "k", raiser, KeyError, "kk"))
def regex_msg():
    with t.assertRaisesRegex(ValueError, "abc", msg="regex words"):
        raise ValueError("xyz")
check("regex msg", regex_msg)
check("regex no pattern", lambda: t.assertRaisesRegex(ValueError))
check("regex empty", lambda: t.assertRaisesRegex(ValueError, "", int, "x"))
check("regex other", lambda: t.assertRaisesRegex(ValueError, "x", raiser, TypeError, "x"))

# ---- assertWarns ----
with t.assertWarns(UserWarning) as cm:
    warnings.warn("careful", UserWarning)
print("warning", type(cm.warning).__name__, cm.warning, os.path.basename(cm.filename), cm.lineno, len(cm.warnings))
with t.assertWarns(DeprecationWarning) as cm:
    warnings.warn("first", UserWarning)
    warnings.warn("second", DeprecationWarning)
    warnings.warn("third", DeprecationWarning)
print("which", cm.warning, len(cm.warnings), [str(w.message) for w in cm.warnings])
with t.assertWarns((RuntimeWarning, UserWarning)) as cm:
    warnings.warn("rt", RuntimeWarning)
print("tuple", cm.warning)
with t.assertWarns(Warning) as cm:
    warnings.warn("plain")
print("base", type(cm.warning).__name__)
def warner(text, category=UserWarning):
    warnings.warn(text, category)
    return "returned"
check("call", lambda: t.assertWarns(UserWarning, warner, "w"))
check("call not triggered", lambda: t.assertWarns(UserWarning, quiet))
check("call other", lambda: t.assertWarns(UserWarning, warner, "w", DeprecationWarning))
def warns_none():
    with t.assertWarns(UserWarning):
        pass
def warns_msg():
    with t.assertWarns(UserWarning, msg="wanted"):
        pass
def warns_raise():
    with t.assertWarns(UserWarning):
        raise KeyError("inside")
def warns_bad_kw():
    with t.assertWarns(UserWarning, bad=1):
        pass
check("ctx not triggered", warns_none)
check("ctx msg", warns_msg)
check("ctx raise", warns_raise)
check("ctx bad kw", warns_bad_kw)
check("bad type", lambda: t.assertWarns(ValueError))
check("bad type 2", lambda: t.assertWarns(5, quiet))
check("tuple not triggered", lambda: t.assertWarns((UserWarning, RuntimeWarning), quiet))
check("no args", lambda: t.assertWarns())
with t.assertWarnsRegex(DeprecationWarning, "old") as cm:
    warnings.warn("old thing", DeprecationWarning)
print("warns regex", cm.warning)
check("warns regex mismatch", lambda: t.assertWarnsRegex(UserWarning, "^x", warner, "abc"))
check("warns regex not triggered", lambda: t.assertWarnsRegex(UserWarning, "x", quiet))
def warns_regex_two():
    with t.assertWarnsRegex(UserWarning, "two") as cm:
        warnings.warn("one")
        warnings.warn("two")
    print("second matched", cm.warning)
check("warns regex second", warns_regex_two)
check("warns regex no pattern", lambda: t.assertWarnsRegex(UserWarning))
print("filters kept", len(warnings.filters) > 0)
with warnings.catch_warnings(record=True) as seen:
    warnings.simplefilter("always")
    with t.assertWarns(UserWarning):
        warnings.warn("caught inside")
    warnings.warn("after", UserWarning)
print("after", [str(w.message) for w in seen])

# ---- assertLogs and assertNoLogs ----
log = logging.getLogger("app")
with t.assertLogs("app", level="INFO") as cm:
    log.info("first")
    logging.getLogger("app.sub").warning("second %d", 2)
    log.debug("not caught")
print("logs", cm.output, len(cm.records), cm.records[0].getMessage(), cm.records[1].name)
print(type(cm).__name__, cm._fields if hasattr(cm, "_fields") else None)
with t.assertLogs() as cm:
    logging.getLogger("other").error("to the root")
print("root", cm.output)
with t.assertLogs(log, logging.DEBUG) as cm:
    log.debug("debugging")
print("logger object", cm.output)
with t.assertLogs("app", "WARNING") as cm:
    log.info("no")
    log.critical("yes")
print("level name", cm.output)
check("no logs", lambda: t.assertLogs("app").__enter__() and None)
def logs_none():
    with t.assertLogs("app"):
        log.debug("too low")
def logs_none_root():
    with t.assertLogs(level="ERROR"):
        logging.getLogger("x").warning("too low")
def logs_msg():
    with t.assertLogs("app", msg="logged") if False else t.assertLogs("app"):
        pass
def logs_raise():
    with t.assertLogs("app"):
        log.info("before")
        raise ValueError("inside the logs")
check("logs none", logs_none)
check("logs none root", logs_none_root)
check("logs raise", logs_raise)
def nologs_ok():
    with t.assertNoLogs("app", level="ERROR") as cm:
        log.warning("only a warning")
    print("nologs value", cm)
def nologs_fail():
    with t.assertNoLogs("app"):
        log.info("one")
        log.error("two")
def nologs_root():
    with t.assertNoLogs():
        logging.getLogger("q").info("root got it")
check("nologs ok", nologs_ok)
check("nologs fail", nologs_fail)
check("nologs root", nologs_root)
check("logs bad level", lambda: t.assertLogs("app", "NOPE").__enter__())
log.setLevel(logging.ERROR)
log.propagate = True
before = (list(log.handlers), log.level, log.propagate)
with t.assertLogs("app", "DEBUG"):
    print("inside", log.level, log.propagate, len(log.handlers), type(log.handlers[0]).__name__)
    log.debug("d")
print("restored", (list(log.handlers), log.level, log.propagate) == before)
handler = logging.StreamHandler()
log.addHandler(handler)
with t.assertLogs("app"):
    log.error("e")
print("handlers back", log.handlers == [handler])
log.removeHandler(handler)
with t.assertLogs("fmt") as cm:
    logging.getLogger("fmt").warning("%s and %r", "x", "y")
print("format", cm.output)
check("logs extra args", lambda: t.assertLogs("a", "INFO", 3))
check("nologs kw", lambda: t.assertNoLogs(logger="app", level="INFO").__class__.__name__)
