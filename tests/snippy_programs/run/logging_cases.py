# logging: the logger tree (dotted names made before and after their parents, placeholders,
# propagation, getChild and getChildren), levels (by name and number, the effective level, the
# cache, disabled, disable), handlers (StreamHandler, NullHandler, FileHandler, a program's own,
# filters as objects and as functions, handleError's report, the last resort), LoggerAdapter,
# basicConfig, the module's own functions, the record factory, captureWarnings, shutdown, reprs,
# and the errors in CPython's words. What goes to stderr is caught and printed; a traceback's
# indented lines are left out (they name CPython's own files).
import io
import logging
import os
import re
import sys
import warnings

def t(f):
    try:
        r = f()
        print("->", repr(r))
    except Exception as e:
        print(type(e).__name__ + ":", e)

def caught(f):
    old, sys.stderr = sys.stderr, io.StringIO()
    try:
        f()
        return sys.stderr.getvalue()
    finally:
        sys.stderr = old

def heads(text):
    return [re.sub(r"^.*[/\\]([^/\\]+\.py:)", r"\1", line) for line in text.splitlines() if not line.startswith(" ")]

def tidy(text):
    return re.sub(r'File "[^"]*[/\\]', 'File "', text)

root = logging.root

print("== the last resort")
print(repr(caught(lambda: logging.getLogger("early").warning("careful %s", "now"))))
print(repr(caught(lambda: logging.getLogger("early").error("%d%%", 50))))
print(repr(caught(lambda: logging.getLogger("early").info("not shown"))))
print(logging.lastResort, logging.lastResort.level, logging.lastResort is logging._defaultLastResort, root.handlers)
print(logging.lastResort.stream is sys.stderr, type(logging.lastResort).__name__, logging.lastResort.formatter)
logging.lastResort = None
print(repr(caught(lambda: logging.getLogger("none1").warning("a"))))
print(repr(caught(lambda: logging.getLogger("none2").warning("b"))), root.manager.emittedNoHandlerWarning)
logging.raiseExceptions = False
root.manager.emittedNoHandlerWarning = False
print(repr(caught(lambda: logging.getLogger("none3").warning("c"))))
logging.raiseExceptions = True
logging.lastResort = logging._defaultLastResort
root.manager.emittedNoHandlerWarning = False
logging.lastResort.setLevel(logging.ERROR)
print(repr(caught(lambda: logging.getLogger("early").warning("below the last resort"))))
logging.lastResort.setLevel(logging.WARNING)

print("== the tree")
print(repr(root), root.name, root.parent, root.level, root.propagate, root.disabled, type(root).__name__)
print(logging.getLogger() is root, logging.getLogger("") is root, logging.getLogger("root") is root, logging.getLogger(None) is root, logging.getLogger(0) is root)
pool = logging.getLogger("app.db.pool")
d = root.manager.loggerDict
print(sorted(n for n in d if n.startswith("app")), type(d["app"]).__name__, type(d["app.db"]).__name__, pool.parent is root)
print([l.name for l in d["app.db"].loggerMap], [l.name for l in d["app"].loggerMap])
app = logging.getLogger("app")
print(pool.parent is app, app.parent is root, sorted(c.name for c in app.getChildren()))
db = logging.getLogger("app.db")
print(pool.parent is db, db.parent is app, sorted(c.name for c in app.getChildren()), sorted(c.name for c in db.getChildren()))
web_http = logging.getLogger("app.web.http")
web_ws = logging.getLogger("app.web.ws")
print([l.name for l in d["app.web"].loggerMap], web_http.parent is app)
web = logging.getLogger("app.web")
print(web_http.parent is web, web_ws.parent is web, web.parent is app, sorted(c.name for c in web.getChildren()), sorted(c.name for c in app.getChildren()))
deep = logging.getLogger("z1.z2.z3.z4")
z2 = logging.getLogger("z1.z2")
print(deep.parent is z2, z2.parent is root, [l.name for l in d["z1.z2.z3"].loggerMap], [l.name for l in d["z1"].loggerMap])
z1 = logging.getLogger("z1")
print(z2.parent is z1, deep.parent is z2, sorted(c.name for c in z1.getChildren()), sorted(c.name for c in z2.getChildren()))
z3 = logging.getLogger("z1.z2.z3")
print(deep.parent is z3, z3.parent is z2, sorted(c.name for c in z2.getChildren()))
print(app.getChild("db") is db, app.getChild("x.y").name, app.getChild("x.y").parent is app, root.getChild("top").name, root.getChild("top").parent is root)
print(sorted(c.name for c in root.getChildren()))
print(logging.getLogger("app") is app, logging.getLogger("app.db.pool") is pool, app.manager is root.manager, logging.Logger.manager is root.manager, logging.Logger.root is root)
rx = logging.getLogger("ro.x")
ro = logging.getLogger("ro")
print(rx.parent.name, ro.parent.name)
rtx = logging.getLogger("rootx.y")
rt = logging.getLogger("rootx")
print(rtx.parent.name, rt.parent.name)
for n in ["a..b", ".lead", "trail.", "x...y", "m.n..o.p", "q.", "q"]:
    print(repr(n), logging.getLogger(n).parent.name)
for k in sorted(d):
    if k[:1] in "a.tmxq" and not k.startswith("app"):
        v = d[k]
        print(repr(k), type(v).__name__, sorted(x.name for x in v.loggerMap) if isinstance(v, logging.PlaceHolder) else "")
t(lambda: logging.getLogger(5))
t(lambda: logging.getLogger(b"x"))
t(lambda: root.manager.getLogger(None))
t(lambda: app.getChild(5))
ph = logging.PlaceHolder(app)
ph.append(db)
ph.append(app)
print([l.name for l in ph.loggerMap], list(ph.loggerMap.values()))

print("== levels")
print(logging.CRITICAL, logging.FATAL, logging.ERROR, logging.WARNING, logging.WARN, logging.INFO, logging.DEBUG, logging.NOTSET)
for x in [50, 40, 30, 20, 10, 0, 5, 5.0, 50.0, True, False, "INFO", "WARN", "FATAL", "NOPE", None, (1,), (1, 2), "", "info"]:
    print(repr(x), end=" ")
    t(lambda: logging.getLevelName(x))
print(sorted(logging.getLevelNamesMapping().items()), logging.getLevelNamesMapping() is logging._nameToLevel)
m = logging.getLevelNamesMapping()
m["CHANGED"] = 1
print("CHANGED" in logging._nameToLevel, sorted(logging._levelToName.items()))
logging.addLevelName(25, "NOTICE")
logging.addLevelName(5, "TRACE")
print(logging.getLevelName(25), logging.getLevelName("NOTICE"), logging.getLevelName(5), logging.getLevelName("TRACE"))
logging.addLevelName(25, "NOTE")
print(logging.getLevelName(25), logging.getLevelName("NOTICE"), logging.getLevelName("NOTE"))
logging.addLevelName("odd", 7)
print(logging.getLevelName("odd"), logging.getLevelName(7))
lv = logging.getLogger("lv")
for v in [15, "DEBUG", "WARN", "FATAL", "NOTICE", "TRACE", -5, 2 ** 70, True, 0]:
    lv.setLevel(v)
    print(repr(v), repr(lv.level), lv.getEffectiveLevel(), logging.getLevelName(lv.getEffectiveLevel()))
for v in ["debug", None, 1.5, (1,), "10", [1], "odd"]:
    t(lambda: lv.setLevel(v))
print(logging._checkLevel("INFO"), logging._checkLevel(17))
t(lambda: logging._checkLevel("nope"))
lv.setLevel(0)
print(repr(lv), lv.getEffectiveLevel())
app.setLevel("INFO")
print(app.level, db.getEffectiveLevel(), pool.getEffectiveLevel(), repr(pool), repr(app))
print(pool.isEnabledFor(logging.DEBUG), pool.isEnabledFor(logging.INFO), pool.isEnabledFor(25), sorted(pool._cache.items()))
db.setLevel(logging.ERROR)
print(pool._cache, pool.isEnabledFor(logging.INFO), pool.isEnabledFor(logging.ERROR), sorted(pool._cache.items()))
db.setLevel(logging.NOTSET)
logging.disable()
print(pool._cache, pool.isEnabledFor(50), pool.isEnabledFor(51), root.manager.disable, root.manager._disable)
logging.disable(logging.NOTSET)
logging.disable("WARNING")
print(root.manager.disable, pool.isEnabledFor(30), pool.isEnabledFor(31))
logging.disable(level=0)
root.manager.disable = "INFO"
print(root.manager.disable)
t(lambda: setattr(root.manager, "disable", "x"))
t(lambda: logging.disable("x"))
t(lambda: logging.disable(None))
logging.disable(0)
pool.disabled = True
print(pool.isEnabledFor(50), pool.disabled)
pool.disabled = False

print("== handlers")
out = logging.StreamHandler(sys.stdout)
out.setFormatter(logging.Formatter("%(levelname)-8s %(name)s %(funcName)s:%(lineno)d %(module)s | %(message)s"))
app.addHandler(out)
app.addHandler(out)
print(len(app.handlers), repr(out), out.level, out.name, repr(out.terminator), out.stream is sys.stdout, out.formatter._fmt)
def work():
    db.info("in a function %d", 1)
work()
db.warning("with a mapping %(n)s and %(m)s", {"n": 1, "m": "two"})
db.debug("not shown: below INFO")
db.log(25, "at a level of its own")
db.info("one %s two %r three %d", "a", "b", 3)
db.info(["not", "a", "string"])
db.info("100%")
db.info("%s", "args ignored? no")
db.critical("critical")
db.fatal("fatal")
db.error("error")
db.exception("exception with no exception")
root_out = logging.StreamHandler(sys.stdout)
root_out.setFormatter(logging.Formatter("ROOT %(name)s: %(message)s"))
root.addHandler(root_out)
db.info("seen twice")
app.propagate = False
db.info("seen once")
app.propagate = True
db.propagate = False
db.info("not seen at all: db's own handlers are none")
db.propagate = True
print(app.hasHandlers(), pool.hasHandlers(), logging.getLogger("lonely").hasHandlers())
root.removeHandler(root_out)
root.removeHandler(root_out)
print(logging.getLogger("lonely").hasHandlers(), root.handlers)
out.setLevel(logging.WARNING)
db.info("below the handler's level")
db.warning("at the handler's level")
out.setLevel("NOTSET")
app.removeHandler(out)
print(app.handlers)

print("== filters")
sink = io.StringIO()
fh = logging.StreamHandler(sink)
fh.setFormatter(logging.Formatter("%(name)s: %(message)s"))
app.addHandler(fh)
only_pool = logging.Filter("app.db.pool")
fh.addFilter(only_pool)
fh.addFilter(only_pool)
print(len(fh.filters))
db.info("filtered out")
pool.info("through the filter")
fh.removeFilter(only_pool)
fh.removeFilter(only_pool)
def shout(record):
    record.msg = str(record.msg).upper()
    return True
app.addFilter(shout)
app.info("a logger's own filter")
db.info("a child's record is not filtered by its parent logger")
app.removeFilter(shout)
class Odd(logging.Filter):
    def filter(self, record):
        return record.args and record.args[0] % 2 == 1
fh.addFilter(Odd())
for i in range(4):
    app.info("number %d", i)
fh.filters.clear()
class Swap:
    def filter(self, record):
        return logging.makeLogRecord({"name": "swapped", "msg": "new " + record.msg, "levelno": record.levelno})
fh.addFilter(Swap())
app.info("old")
fh.filters.clear()
app.addFilter(lambda r: logging.makeLogRecord({"name": "byapp", "msg": "made by app's filter", "levelno": 20}))
app.info("x")
app.filters.clear()
app.addFilter(lambda r: 0)
app.info("dropped by a zero")
app.filters.clear()
print(repr(sink.getvalue()))
for name, rname in [("a.b", "a.b"), ("a.b", "a.bc"), ("a.b", "a.b.c"), ("a.b", "a"), ("", "x"), ("a", "b.a"), ("a.b", "a.c"), ("a", "a."), ("ab", "a")]:
    print(repr(name), repr(rname), logging.Filter(name).filter(logging.makeLogRecord({"name": rname})))
f = logging.Filter(name="q")
print(f.name, f.nlen, logging.Filter().name, logging.Filter().nlen)
t(lambda: logging.Filter(None))
t(lambda: logging.Filter("a", "b"))
flt = logging.Filterer()
print(flt.filters, flt.filter(logging.makeLogRecord({"msg": "kept"})).msg)
flt.addFilter(lambda r: "yes")
print(flt.filter(logging.makeLogRecord({"msg": "kept again"})).msg)
flt.addFilter(lambda r: [])
print(flt.filter(logging.makeLogRecord({"msg": "no"})))

print("== a program's own handler")
class ListHandler(logging.Handler):
    def __init__(self, level=logging.NOTSET):
        super().__init__(level)
        self.seen = []
    def emit(self, record):
        self.seen.append((record.levelname, self.format(record)))
lh = ListHandler("WARNING")
svc = logging.getLogger("svc")
svc.propagate = False
svc.addHandler(lh)
svc.warning("no formatter: %s", "the default one")
svc.info("below")
lh.setFormatter(logging.Formatter("%(levelname)s/%(message)s"))
svc.error("with one")
print(lh.seen, repr(lh), lh.level, lh.formatter is not None)
print(lh.handle(logging.makeLogRecord({"msg": "handled directly", "levelno": 0, "levelname": "ANY"})).msg, lh.seen[-1])
lh.addFilter(lambda r: False)
print(lh.handle(logging.makeLogRecord({"msg": "filtered"})), len(lh.seen))
lh.filters.clear()
t(lambda: logging.Handler().emit(None))
t(lambda: logging.Handler().handle(logging.makeLogRecord({})))
t(lambda: logging.Handler("INFO").level)
t(lambda: logging.Handler(level="X"))
t(lambda: logging.Handler(5, 6))
t(lambda: logging.StreamHandler(sys.stdout, 1))
t(lambda: logging.Handler(nonsense=1))
print(logging.Handler().format(logging.makeLogRecord({"msg": "default format"})), logging._defaultFormatter._fmt)
h = logging.Handler()
print(h.flush(), h.close(), h._closed, h.acquire(), h.release(), h.createLock())
t(lambda: h.release())
h.acquire()
h.acquire()
h.release()
h.release()
with h.lock:
    print("in the lock")
print(h.get_name(), h.name)
h.name = "one"
h2 = logging.Handler()
h2.set_name("two")
print(h.get_name(), logging.getHandlerByName("one") is h, sorted(logging.getHandlerNames()), type(logging.getHandlerNames()).__name__)
h.name = "uno"
print(sorted(logging.getHandlerNames()), logging.getHandlerByName("one"))
h.close()
print(sorted(logging.getHandlerNames()), h._closed, h.name)
h2.close()
print(sorted(logging.getHandlerNames()))

print("== handleError")
class Bad:
    def __repr__(self):
        raise RuntimeError("no repr")
class Raising(logging.Handler):
    def emit(self, record):
        try:
            raise ValueError("boom")
        except Exception:
            self.handleError(record)
bh = logging.getLogger("bh")
bh.propagate = False
bh.addHandler(Raising())
print(heads(caught(lambda: bh.warning("plain %s", "args"))))
print(heads(caught(lambda: bh.warning("x %s", Bad()))))
print(heads(caught(lambda: bh.warning("mapping %(a)s", {"a": 1}))))
bh.handlers.clear()
bad = logging.StreamHandler(sys.stdout)
bh.addHandler(bad)
print(heads(caught(lambda: bh.warning("hi %s %s", 1))))
print(heads(caught(lambda: bh.warning("hi %d", "x"))))
print(heads(caught(lambda: bh.warning("hi", 1))))
print(heads(caught(lambda: bh.warning("%(missing)s", {"a": 1}))))
bad.setFormatter(logging.Formatter("%(nofield)s"))
print(heads(caught(lambda: bh.warning("field"))))
bad.setFormatter(None)
class NoWrite:
    pass
bad.setStream(NoWrite())
print(heads(caught(lambda: bh.warning("no write"))))
logging.raiseExceptions = False
print(repr(caught(lambda: bh.warning("quiet %s %s", 1))))
logging.raiseExceptions = True
bh.handlers.clear()
r = logging.makeLogRecord({"msg": "m %s", "args": (1, 2)})
old_err, sys.stderr = sys.stderr, io.StringIO()
try:
    logging.Handler().handleError(r)
except Exception as e:
    print(type(e).__name__, e)
v = sys.stderr.getvalue()
sys.stderr = old_err
print(repr(v))

print("== StreamHandler and NullHandler")
s1 = io.StringIO()
sh = logging.StreamHandler(s1)
print(repr(sh), sh.setStream(s1))
s2 = io.StringIO()
print(sh.setStream(s2) is s1, sh.stream is s2)
sh.terminator = "|"
sh.emit(logging.makeLogRecord({"msg": "t"}))
sh.handle(logging.makeLogRecord({"msg": "u"}))
print(repr(s2.getvalue()), repr(s1.getvalue()))
class Named:
    name = 5
    def write(self, s):
        print("Named got", repr(s))
print(repr(logging.StreamHandler(Named())), repr(logging.StreamHandler(sys.stdout)), repr(logging.StreamHandler()), repr(logging.StreamHandler(stream=None)))
logging.StreamHandler(Named()).emit(logging.makeLogRecord({"msg": "to Named"}))
class Flushing:
    def __init__(self):
        self.text = ""
        self.quiet = False
    def write(self, s):
        self.text += s
    def flush(self):
        if not self.quiet:
            print("flushed")
fsink = Flushing()
fs = logging.StreamHandler(fsink)
fs.emit(logging.makeLogRecord({"msg": "x"}))
fs.flush()
fsink.quiet = True
print(repr(fsink.text))
nh = logging.NullHandler()
print(repr(nh), nh.handle(r), nh.emit(r), nh.createLock(), nh.level)
lg = logging.getLogger("withnull")
lg.addHandler(nh)
print(repr(caught(lambda: lg.warning("goes nowhere"))))

print("== FileHandler")
name = "logging_cases_file.tmp"
fhd = logging.FileHandler(name, "w")
print(os.path.basename(fhd.baseFilename), os.path.isabs(fhd.baseFilename), fhd.mode, fhd.encoding, fhd.errors, fhd.delay, fhd.stream is not None, repr(fhd.terminator))
print(repr(fhd).startswith("<FileHandler "), repr(fhd).endswith(name + " (NOTSET)>"))
fhd.setFormatter(logging.Formatter("%(levelname)s %(message)s"))
fl = logging.getLogger("file")
fl.propagate = False
fl.addHandler(fhd)
fl.warning("one")
fl.error("two %d", 2)
fhd.close()
print(fhd.stream, fhd._closed)
fl.warning("not written: closed, mode w")
with open(name) as f:
    print(repr(f.read()))
fhd2 = logging.FileHandler(name, delay=True, encoding="utf-8")
print(fhd2.stream, fhd2.mode, fhd2.encoding, fhd2.delay)
fhd2.emit(logging.makeLogRecord({"msg": "delayed"}))
print(fhd2.stream is not None)
fhd2.close()
fhd2.emit(logging.makeLogRecord({"msg": "after close, mode a: opened again"}))
fhd2.close()
fhd2.close()
with open(name) as f:
    print(repr(f.read()))
fhd3 = logging.FileHandler(name, mode="wb", delay=True)
print(fhd3.encoding, fhd3.errors)
fhd3.close()
fhd4 = logging.FileHandler(filename=name, mode="a", encoding=None, delay=False, errors="strict")
print(fhd4.encoding, fhd4.errors)
fhd4.close()
t(lambda: logging.FileHandler())
t(lambda: logging.FileHandler(name, "a", None, False, None, 1))
os.remove(name)

print("== LoggerAdapter")
lh2 = ListHandler()
lh2.setFormatter(logging.Formatter("%(levelname)s %(message)s [%(ip)s]"))
svc.handlers = [lh2]
svc.setLevel(1)
adapter = logging.LoggerAdapter(svc, {"ip": "10.0.0.1"})
adapter.warning("from %s", "the adapter")
adapter.debug("debug")
adapter.info("info")
adapter.error("error")
adapter.critical("critical")
adapter.log(25, "log")
try:
    1 / 0
except ZeroDivisionError:
    adapter.exception("exception", exc_info=False)
print(lh2.seen, repr(adapter))
lh2.seen.clear()
svc.warning("with extra", extra={"ip": "1.2.3.4"})
adapter.warning("adapter's extra wins", extra={"ip": "9.9.9.9"})
merging = logging.LoggerAdapter(svc, {"ip": "1.1.1.1", "x": 1}, merge_extra=True)
merging.warning("merged", extra={"ip": "2.2.2.2"})
merging.warning("not merged: none given")
print(lh2.seen)
class Tagged(logging.LoggerAdapter):
    def process(self, msg, kwargs):
        return "[%s] %s" % (self.extra["id"], msg), kwargs
lh2.setFormatter(logging.Formatter("%(levelname)s %(message)s"))
lh2.seen.clear()
tg = Tagged(svc, {"id": 7})
tg.info("hi %d", 3)
tg.log(5, "low")
svc.setLevel(30)
tg.info("not enabled: process is not called")
print(lh2.seen)
a2 = logging.LoggerAdapter(svc, {"x": 1, "y": 2}, merge_extra=True)
print(a2.process("m", {"extra": {"y": 3, "z": 4}}), a2.process("m", {}), logging.LoggerAdapter(svc, {"x": 1}).process("m", {"extra": {"y": 3}}))
a3 = logging.LoggerAdapter(svc)
print(a3.extra, a3.merge_extra, a3.process("m", {"a": 1}), a3.name, a3.manager is svc.manager, a3.isEnabledFor(5), a3.getEffectiveLevel(), a3.hasHandlers())
a3.setLevel(40)
print(svc.level, repr(a3))
t(lambda: setattr(a3, "name", "x"))
a3.manager = 5
print(a3.manager, svc.manager)
svc.manager = root.manager
print(logging.LoggerAdapter[int], type(logging.LoggerAdapter(svc, merge_extra=1).merge_extra))
t(lambda: logging.LoggerAdapter())
t(lambda: logging.LoggerAdapter(svc, {}, True, 1))
t(lambda: logging.LoggerAdapter(svc, nonsense=1))
t(lambda: logging.LoggerAdapter(svc, {}).info())
t(lambda: logging.LoggerAdapter(svc, {}).log())
print(sorted(k for k in vars(logging.LoggerAdapter) if not k.startswith("__")))
svc.setLevel(0)
lh2.seen.clear()
a3._log(30, "through _log %s", ("arg",))
print(lh2.seen)
print(heads(caught(lambda: a3.warn("deprecated"))), lh2.seen[-1])

print("== the logger's methods")
lg = logging.getLogger("meth")
lg.propagate = False
lg.setLevel(1)
lh3 = ListHandler()
lh3.setFormatter(logging.Formatter("%(levelname)s:%(funcName)s:%(message)s"))
lg.addHandler(lh3)
t(lambda: lg.log("INFO", "level not an int"))
logging.raiseExceptions = False
t(lambda: lg.log("INFO", "ignored"))
logging.raiseExceptions = True
t(lambda: lg.log(20.0, "a float level"))
t(lambda: lg.log(True, "a bool level"))
t(lambda: lg.info("x", nonsense=1))
t(lambda: lg.info())
t(lambda: lg.log(20))
t(lambda: lg.log())
t(lambda: lg.makeRecord("n", 10, "f", 1, "m"))
t(lambda: lg.findCaller(False, 1, 3))
print(heads(caught(lambda: lg.warn("deprecated warn"))), lh3.seen[-1])
lg.info("stacklevel", stacklevel=1)
def helper():
    lg.info("from helper, stacklevel 2", stacklevel=2)
def caller():
    helper()
caller()
lg.info("stacklevel far", stacklevel=50)
print(lh3.seen[-3:])
def where():
    fn, lno, func, sinfo = lg.findCaller()
    return os.path.basename(fn), lno, func, sinfo
print(where())
fn, lno, func, sinfo = lg.findCaller(True)
print(os.path.basename(fn), lno, func, tidy(sinfo))
r = lg.makeRecord("given", 30, "/p/q.py", 9, "made %s", ("by makeRecord",), None, "fn", {"k": "v"}, "SINFO")
print(r.name, r.levelno, r.levelname, r.pathname, r.filename, r.module, r.lineno, r.getMessage(), r.funcName, r.k, r.stack_info, r.exc_info)
for extra in [{"asctime": 1}, {"message": 1}, {"lineno": 1}, {"msg": 1}, {"custom": 1}, {}, [], 5, None]:
    t(lambda: lg.makeRecord("n", 10, "f", 1, "m", (), None, extra=extra).__dict__.get("custom", "-"))
t(lambda: lg.warning("bad extra", extra={"name": "x"}))
t(lambda: lg.warning("message extra", extra={"message": "x"}))
class MyLogger(logging.Logger):
    def makeRecord(self, *args, **kwargs):
        rv = super().makeRecord(*args, **kwargs)
        rv.mine = True
        return rv
logging.setLoggerClass(MyLogger)
print(logging.getLoggerClass() is MyLogger, type(logging.getLogger("made.after")).__name__, type(logging.getLogger("app")).__name__)
print(type(logging.getLogger("made")).__name__, logging.getLogger("made.after").parent.name)
logging.setLoggerClass(logging.Logger)
t(lambda: logging.setLoggerClass(int))
t(lambda: logging.setLoggerClass(5))
t(lambda: root.manager.setLoggerClass(int))
root.manager.setLoggerClass(MyLogger)
print(type(logging.getLogger("via.manager")).__name__, root.manager.loggerClass is MyLogger)
root.manager.loggerClass = None
own = logging.Logger("standalone", "DEBUG")
print(repr(own), own.parent, own.manager is root.manager, own.level, own.handlers, own.filters, own.propagate, own.disabled, own._cache)
t(lambda: logging.Logger())
t(lambda: logging.Logger("n", "NOPE"))
rl = logging.RootLogger(10)
print(repr(rl), rl.name)
t(lambda: logging.RootLogger())

print("== exc_info and stack_info")
ex = logging.getLogger("ex")
ex.propagate = False
es = io.StringIO()
eh = logging.StreamHandler(es)
ex.addHandler(eh)
try:
    raise ValueError("bad")
except ValueError as e:
    exc = e
    ei = sys.exc_info()
    ex.exception("in except")
    ex.error("exc_info true", exc_info=True)
ex.error("with an instance", exc_info=exc)
ex.error("with a tuple", exc_info=ei)
ex.error("true, none being handled", exc_info=True)
ex.error("false", exc_info=False)
ex.error("zero", exc_info=0)
ex.error("a string", exc_info="yes")
ex.exception("exception outside except")
print(heads(es.getvalue()))
es.seek(0)
es.truncate()
ex.error("stack", stack_info=True)
def inner():
    ex.warning("deep", stack_info=True, stacklevel=2)
inner()
def outer():
    ex.warning("both", stack_info=True, exc_info=exc)
outer()
print(tidy(es.getvalue()))

print("== basicConfig")
root.handlers.clear()
root.setLevel(logging.WARNING)
t(lambda: logging.basicConfig(1))
t(lambda: logging.basicConfig(nonsense=1, other=2))
print(root.handlers)
t(lambda: logging.basicConfig(stream=sys.stdout, nonsense=1))
print(root.handlers, root.level)
t(lambda: logging.basicConfig(force=True, style="{", format="{levelname}|{message}", stream=sys.stdout, level="DEBUG", datefmt="%H"))
print(root.handlers, root.handlers[0].formatter._fmt, root.handlers[0].formatter.datefmt, root.level)
logging.debug("dbg %s", 1)
cfg = "logging_cases_cfg.tmp"
t(lambda: logging.basicConfig(force=True, filename=cfg, filemode="w", format="%(message)s", encoding="utf-8", errors="strict"))
h = root.handlers[0]
print(type(h).__name__, h.mode, h.encoding, h.errors)
logging.warning("to the file")
t(lambda: logging.basicConfig(force=True, filename=cfg, filemode="a"))
h = root.handlers[0]
print(type(h).__name__, h.mode, h.encoding, h.errors, h.formatter._fmt)
t(lambda: logging.basicConfig(force=True, filename=cfg, filemode="ab"))
h = root.handlers[0]
print(type(h).__name__, h.mode, h.encoding, h.errors)
t(lambda: logging.basicConfig(force=True, stream=sys.stdout))
with open(cfg) as f:
    print(repr(f.read()))
os.remove(cfg)
own1 = logging.StreamHandler(sys.stdout)
own1.setFormatter(logging.Formatter("own %(message)s"))
own2 = logging.StreamHandler(sys.stdout)
t(lambda: logging.basicConfig(force=True, handlers=[own1, own2], format="cfg %(message)s"))
logging.error("both")
t(lambda: logging.basicConfig(force=True, handlers=None, stream=sys.stdout, format="%(levelname)s %(name)s %(message)s"))
t(lambda: logging.basicConfig(force=True, stream=None, format="%(message)s"))
print(root.handlers)
t(lambda: logging.basicConfig(force=True, stream=sys.stdout, filename="x"))
t(lambda: logging.basicConfig(force=True, handlers=[], stream=sys.stdout))
t(lambda: logging.basicConfig(force=True, handlers=[], filename="x"))
t(lambda: logging.basicConfig(force=True, filename="", stream=None))
t(lambda: logging.basicConfig(force=True, filename=None))
print(root.handlers, root.handlers[0].formatter._fmt)
t(lambda: logging.basicConfig(force=True, format="x", style="{"))
print(root.handlers)
t(lambda: logging.basicConfig(force=True, style="?"))
t(lambda: logging.basicConfig(force=True, stream=sys.stdout, level="NOPE"))
print(root.handlers)
t(lambda: logging.basicConfig(force=True, stream=sys.stdout, level=None, format=None))
print(root.handlers[0].formatter._fmt)
t(lambda: logging.basicConfig(stream=sys.stdout, format="ignored", level=1, nonsense=2))
print(root.level, root.handlers[0].formatter._fmt)
t(lambda: logging.basicConfig(force=True, handlers=[own1], stream=None))
t(lambda: logging.basicConfig(force=False, handlers=5))
t(lambda: logging.basicConfig(force=True, handlers=5))
print(root.handlers)
t(lambda: logging.basicConfig(force=True, stream=sys.stdout, format="%(message)s", style="$"))
t(lambda: logging.basicConfig(force=True, stream=sys.stdout, format="$message", style="$"))
logging.warning("dollar")
t(lambda: logging.basicConfig(force=True, stream=sys.stdout, style="$"))
logging.warning("dollar default")
t(lambda: logging.basicConfig(force=True, stream=sys.stdout, style="{"))
logging.warning("brace default")

print("== the module's functions")
root.handlers.clear()
root.setLevel(logging.WARNING)
text = caught(lambda: logging.info("not shown"))
print(repr(text), root.handlers)
root.handlers.clear()
def calls():
    logging.warning("w %s", 1)
    logging.log(40, "l")
    logging.fatal("f")
    logging.critical("c")
    logging.error("e")
    logging.debug("d")
    logging.info("i")
    try:
        raise KeyError("k")
    except KeyError:
        logging.exception("ex")
    logging.exception("ex2", exc_info=False)
print(heads(caught(calls)), root.handlers)
root.handlers.clear()
print(heads(caught(lambda: logging.warn("ww"))))
root.handlers.clear()
t(lambda: logging.log("x", "y"))
print(root.handlers)
logging.raiseExceptions = False
t(lambda: logging.log("x", "y"))
logging.raiseExceptions = True
t(lambda: logging.info())
t(lambda: logging.getLogger("q").info())
t(lambda: logging.getLogger("q").log(20))
t(lambda: logging.info("x", nonsense=1))
root.handlers.clear()

print("== record factory and makeLogRecord")
old_factory = logging.getLogRecordFactory()
print(old_factory is logging.LogRecord, logging._logRecordFactory is logging.LogRecord)
def factory(*args, **kwargs):
    print("factory got", len(args), sorted(kwargs))
    rv = old_factory(*args, **kwargs)
    rv.custom = "made here"
    return rv
logging.setLogRecordFactory(factory)
logging.basicConfig(stream=sys.stdout, format="%(custom)s: %(message)s", force=True)
logging.warning("with a custom field")
mr = logging.makeLogRecord({"a": 1})
print(mr.custom, mr.a)
logging.setLogRecordFactory(old_factory)
print(root.manager.logRecordFactory)
root.manager.setLogRecordFactory(factory)
print(root.manager.logRecordFactory is factory, logging.getLogRecordFactory() is old_factory)
root.manager.logRecordFactory = None
t(lambda: logging.makeLogRecord({"msg": "a %s", "args": (1,), "levelname": "X", "zz": 3}).__dict__["zz"])
mr = logging.makeLogRecord({})
print(mr.name, mr.levelno, mr.levelname, repr(mr.pathname), repr(mr.filename), repr(mr.module), mr.lineno, repr(mr.msg), mr.args, mr.funcName, mr.stack_info, mr.exc_info, mr.exc_text)
t(lambda: logging.makeLogRecord(None))
t(lambda: logging.makeLogRecord([("msg", "x")]).msg)
t(lambda: logging.makeLogRecord())
logging.setLogRecordFactory(lambda *a, **k: 5)
t(lambda: logging.makeLogRecord({}))
logging.setLogRecordFactory(old_factory)
root.handlers.clear()

print("== captureWarnings")
ws = io.StringIO()
wh = logging.StreamHandler(ws)
wh.setFormatter(logging.Formatter("%(name)s %(levelname)s [%(message)s]"))
root.addHandler(wh)
original = warnings.showwarning
logging.captureWarnings(True)
print(warnings.showwarning is original, logging._warnings_showwarning is original)
warnings.warn("careful")
pw = logging.getLogger("py.warnings")
print(pw.handlers, pw.propagate)
warnings.warn("again", DeprecationWarning)
warnings.showwarning("explicit", UserWarning, "f.py", 3, file=sys.stdout)
warnings.showwarning("explicit, no file", UserWarning, "g.py", 4)
warnings.showwarning("with a line", UserWarning, "h.py", 5, None, "the line")
logging.captureWarnings(True)
print(logging._warnings_showwarning is original)
logging.captureWarnings(False)
print(warnings.showwarning is original, logging._warnings_showwarning)
logging.captureWarnings(False)
print(re.sub(r"\[[^\]]*[/\\]", "[", ws.getvalue()))
root.removeHandler(wh)

print("== shutdown")
class Closing(logging.Handler):
    def emit(self, record):
        pass
    def flush(self):
        print("flush", self.name)
    def close(self):
        print("close", self.name)
        super().close()
c1 = Closing()
c1.name = "c1"
c2 = Closing()
c2.name = "c2"
logging.shutdown([lambda: c1, lambda: None, lambda: c2])
class NoFlushOnClose(Closing):
    flushOnClose = False
c3 = NoFlushOnClose()
c3.name = "c3"
logging.shutdown([lambda: c3])
class Failing(Closing):
    def flush(self):
        raise OSError("cannot flush")
c4 = Failing()
c4.name = "c4"
logging.shutdown([lambda: c4])
class Failing2(Closing):
    def flush(self):
        raise KeyError("other")
c5 = Failing2()
c5.name = "c5"
t(lambda: logging.shutdown([lambda: c5]))
logging.raiseExceptions = False
t(lambda: logging.shutdown([lambda: c5]))
logging.raiseExceptions = True
print(type(logging._handlerList).__name__, len(logging._handlerList) > 0, all(callable(w) for w in logging._handlerList))
t(lambda: logging.shutdown([c1]))
t(lambda: logging.shutdown([]))

print("== the module")
print(logging.BASIC_FORMAT, logging.raiseExceptions, logging.logThreads, logging.logProcesses, logging.logMultiprocessing, logging.logAsyncioTasks)
print(sorted(logging._STYLES), [v[1] for k, v in sorted(logging._STYLES.items())], [v[0].__name__ for k, v in sorted(logging._STYLES.items())])
print(sorted(logging.__all__))
for n in ["Logger", "RootLogger", "Handler", "StreamHandler", "FileHandler", "NullHandler", "Formatter", "Filter", "Filterer", "LogRecord", "LoggerAdapter", "Manager", "PlaceHolder", "PercentStyle", "StrFormatStyle", "StringTemplateStyle", "BufferingFormatter"]:
    c = getattr(logging, n)
    print(n, c.__module__, [b.__name__ for b in c.__bases__])
print(issubclass(logging.FileHandler, logging.StreamHandler), issubclass(logging.Logger, logging.Filterer), issubclass(logging.Handler, logging.Filterer), issubclass(logging._StderrHandler, logging.StreamHandler))
# Nothing more at exit, where CPython shuts every handler down.
for cls in (Closing, Failing, Failing2):
    cls.flush = lambda self: None
Closing.close = lambda self: None
