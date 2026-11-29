# logging: loggers in their hierarchy, levels and their names, handlers and formatters (the three
# styles, times, the caller's place), filters, propagation, disable, the last resort, basicConfig,
# LoggerAdapter, records made by hand, a program's own handler, formatter and record factory, and
# the errors in CPython's words. What would go to stderr is caught; exceptions are shown by their
# last line (CPython 3.14 draws carets in its tracebacks, which Snippy does not).
import io
import logging
import sys

def caught(f):
    old, sys.stderr = sys.stderr, io.StringIO()
    try:
        f()
        return sys.stderr.getvalue()
    finally:
        sys.stderr = old

# Before any configuration: the last resort, WARNING and up, the message alone.
print(repr(caught(lambda: logging.getLogger("early").warning("careful %s", "now"))))
print(repr(caught(lambda: logging.getLogger("early").info("not shown"))))
print(logging.lastResort, logging.getLogger().handlers)

# The hierarchy.
a = logging.getLogger("app")
ab = logging.getLogger("app.db.pool")      # before its parent
ad = logging.getLogger("app.db")
print(repr(a), repr(ab), ab.parent is ad, ad.parent is a, a.parent is logging.root, logging.getLogger("app") is a)
print(a.getChild("db") is ad, sorted(l.name for l in a.getChildren()), logging.getLogger() is logging.root, logging.getLogger("root") is logging.root)

# Levels.
print(logging.getLevelName(logging.WARNING), logging.getLevelName(25), logging.getLevelName("ERROR"), logging.getLevelName("NOPE"))
logging.addLevelName(25, "NOTICE")
print(logging.getLevelName(25), logging.getLevelName("NOTICE"), sorted(logging.getLevelNamesMapping().items())[:3])
a.setLevel("INFO")
print(a.level, ad.getEffectiveLevel(), ad.isEnabledFor(logging.DEBUG), ad.isEnabledFor(logging.INFO), repr(ad))

# A handler to stdout, with the caller's place in the format.
out = logging.StreamHandler(sys.stdout)
out.setFormatter(logging.Formatter("%(levelname)-8s %(name)s %(funcName)s:%(lineno)d %(module)s | %(message)s"))
a.addHandler(out)
def work():
    ad.info("in a function %d", 1)
work()
ad.warning("with a mapping %(n)s and %(m)s", {"n": 1, "m": "two"})
ad.debug("not shown: below INFO")
ad.log(25, "at a level of its own")
ad.info("from %s", "a helper", stacklevel=1)
try:
    {}["missing"]
except KeyError:
    old_format = out.formatter.formatException
    out.formatter.formatException = lambda ei: "  (" + ei[0].__name__ + ": " + str(ei[1]) + ")"
    ad.exception("failed")
    ad.error("also failed", exc_info=True)
    out.formatter.formatException = old_format
print(repr(out), out.level, out.name, out.terminator == "\n")

# Propagation: a handler on the root sees what reaches it unless propagate is off.
root_out = logging.StreamHandler(sys.stdout)
root_out.setFormatter(logging.Formatter("ROOT %(name)s: %(message)s"))
logging.root.addHandler(root_out)
ad.info("seen twice")
a.propagate = False
ad.info("seen once")
a.propagate = True

# Filters: a Filter by name, a function, a filter that changes the record.
only_pool = logging.Filter("app.db.pool")
out.addFilter(only_pool)
ad.info("filtered out")
ab.info("through the filter")
out.removeFilter(only_pool)
def shout(record):
    record.msg = str(record.msg).upper()
    return True
a.addFilter(shout)
a.info("a logger's own filter")
a.removeFilter(shout)
class Odd(logging.Filter):
    def filter(self, record):
        return record.args and record.args[0] % 2 == 1
out.addFilter(Odd())
for i in range(4):
    a.info("number %d", i)
out.filters.clear()
print(logging.Filter("app").filter(logging.makeLogRecord({"name": "app.db"})), logging.Filter("app").filter(logging.makeLogRecord({"name": "apple"})))

# Formatters: the three styles, defaults, times, validation.
rec = logging.LogRecord("n.x", logging.INFO, "/some/where/file.py", 42, "hello %s", ("you",), None, func="fn")
print(rec.getMessage(), rec.filename, rec.module, rec.levelname, rec.funcName, repr(rec))
print(logging.Formatter("%(name)s/%(lineno)d/%(message)s").format(rec))
print(logging.Formatter("{name}/{levelname:>8}/{message}", style="{").format(rec))
print(logging.Formatter("${name}/${message}", style="$").format(rec))
print(logging.Formatter("%(user)s: %(message)s", defaults={"user": "nobody"}).format(rec))
print(logging.Formatter().format(rec), logging.Formatter(None, None, "{").format(rec))
rec.created = 1700000000.25
rec.msecs = 250.0
print(logging.Formatter("%(asctime)s", datefmt="%Y").format(rec), len(logging.Formatter("%(asctime)s").format(rec)))
class Brackets(logging.Formatter):
    def formatMessage(self, record):
        return "[" + super().formatMessage(record) + "]"
print(Brackets("%(message)s").format(rec))
for args in [("no fields here",), ("{oops", None, "{"), ("{}", None, "{"), ("{a!x}", None, "{"), ("{a:zz}", None, "{"), ("$", None, "$"), ("no fields", None, "$"), ("$a $", None, "$"), ("%(x)s", None, "#")]:
    try:
        logging.Formatter(*args)
    except ValueError as e:
        print("ValueError", e)

# disable.
logging.disable(logging.WARNING)
ad.warning("disabled")
ad.error("still shown")
logging.disable(logging.NOTSET)

# A handler of the program's own, and LoggerAdapter.
class ListHandler(logging.Handler):
    def __init__(self):
        super().__init__()
        self.seen = []
    def emit(self, record):
        self.seen.append((record.levelname, self.format(record)))
lh = ListHandler()
lh.setFormatter(logging.Formatter("%(message)s [%(ip)s]"))
lh.setLevel(logging.WARNING)
svc = logging.getLogger("svc")
svc.propagate = False
svc.addHandler(lh)
adapter = logging.LoggerAdapter(svc, {"ip": "10.0.0.1"})
adapter.warning("from %s", "the adapter")
adapter.info("below the handler's level")
adapter.error("an error")
print(lh.seen, repr(adapter), repr(lh))
svc.warning("with extra", extra={"ip": "1.2.3.4"})
print(lh.seen[-1])
try:
    svc.warning("bad extra", extra={"msg": 1})
except KeyError as e:
    print("KeyError", e)

# basicConfig: once; force; its errors.
logging.root.handlers.clear()
stream = io.StringIO()
logging.basicConfig(stream=stream, level=logging.INFO, format="%(levelname)s:%(message)s")
logging.info("first")
logging.basicConfig(stream=io.StringIO(), format="ignored")
logging.info("second")
logging.basicConfig(stream=stream, format="forced %(message)s", force=True)
logging.warning("third")
print(repr(stream.getvalue()), logging.root.level)
for kwargs in [{"stream": stream, "filename": "x"}, {"handlers": [], "stream": stream}, {"style": "?"}, {"nonsense": 1}]:
    try:
        logging.basicConfig(force=True, **kwargs)
    except ValueError as e:
        print("ValueError", e)

# A record factory and logger class of the program's own.
old_factory = logging.getLogRecordFactory()
def factory(*args, **kwargs):
    r = old_factory(*args, **kwargs)
    r.custom = "made here"
    return r
logging.setLogRecordFactory(factory)
logging.root.handlers.clear()
logging.basicConfig(stream=sys.stdout, format="%(custom)s: %(message)s", force=True)
logging.warning("with a custom field")
logging.setLogRecordFactory(old_factory)
class MyLogger(logging.Logger):
    pass
logging.setLoggerClass(MyLogger)
print(type(logging.getLogger("made.after")).__name__, type(logging.getLogger("app")).__name__)
logging.setLoggerClass(logging.Logger)

# Errors.
def t(f):
    try:
        f()
    except Exception as e:
        print(type(e).__name__ + ":", e)
t(lambda: a.setLevel("LOUD"))
t(lambda: a.setLevel([1]))
t(lambda: a.log("INFO", "level not an int"))
t(lambda: a.info("x", nonsense=1))
t(lambda: logging.getLogger(5))
t(lambda: logging.setLoggerClass(int))
t(lambda: logging.Handler().emit(rec))
