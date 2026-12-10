# logging's Formatter and LogRecord: the %, { and $ styles and their classes, validate's errors,
# defaults, times (record times fixed, gmtime as the converter), formatException and
# formatStack, BufferingFormatter, and LogRecord's attributes: args as a mapping, getMessage and
# its errors, the file and module made from the path, repr.
import io
import logging
import sys
import time

def t(f):
    try:
        r = f()
        print("->", repr(r))
    except Exception as e:
        print(type(e).__name__ + ":", e)

def made(*args, **kwargs):
    try:
        f = logging.Formatter(*args, **kwargs)
        print("ok", repr(f._fmt), type(f._style).__name__, f.usesTime(), f.datefmt)
    except Exception as e:
        print(type(e).__name__ + ":", e)

print("== validate, % style")
for fmt in ["%(a)s", "%(a)", "%(a)5.2f", "%(a)-#05d", "%(a)*d", "%%(a)s", "%(a)q", "%(a)r %(b)a", "x %(asctime)s", "%(a)S", "%(a)ld",
            "%s", "%(a.b)s", "%(_)s", "%(a)%", "%(a)s %(b)", "%(a)s%", "% (a)s", "%(a)s %(b)k", "%(a)0s", "%(a) s", "%(a)+s", "%(a).s",
            "%(a).*s", "%(a)10.5d", "%(a)#x", "%(é)s", "%()s", "%(a)i", "%(a)u", "%(a)o", "%(a)X", "%(a)E", "%(a)G", "%(a)c", "%(a)  -+#0 12.3e",
            "", "no fields here", "%(a)12", "%(a).5", "%((a))s", "%(a)%%"]:
    made(fmt)
print("== validate, { style")
for s in ["z", "+z.2f", ">{w}.{p}", "{b}{c}", "{0}", "{b.c}", "{}", "x", "xx", "x>", ">x", "^", "=", "<<", "0", "00", "010", "0,", ",_", "_,", ",",
          "_", ".", ".2", ".{p}", "{p}.", "#", "##", "#0", "0#", "+-", " ", "-", "+#0", "b", "c", "d", "e", "E", "f", "F", "g", "G", "n", "o", "s",
          "X", "%", "B", "D", "i", "r", "dd", "10d", "10.3", ".3,", "10,.3f", "é>5", "\n>5", "{>5", "}>5", "a<5", "5<", "<5", "1_000", "-z#0",
          "+,", " 5", ".,", "10.d", "{w}", "{w}{p}", "0{w}", "{0}.{1}", "a", "", ">", "x<+#010,.3e", "=^", "  "]:
    made("{a:" + s + "}", style="{")
for n in ["a", "_a", "1a", "12", "a1", "é", "a.1", "a.b", "a[0]", "a[]", "a[x]]", "a[x][y]", "a.b[0].c", "a .b", "a[ ]", "a.", ".a", "a..b", "A",
          "0.x", "0[1]", "a[{]", "a[!]", "a b", "a-b", "", "a[0", "[0]", "a[x].y.z[1][2]", "a!r", "a!s", "a!a", "a!x", "a!rr", "a!", "a!r:>3", "a!R",
          "a:", "a!r:", "a!:"]:
    made("{" + n + "}", style="{")
for fmt in ["{a", "a}", "{{a}}", "{{", "}}", "{a}}", "{{a}", "{a}{b", "x{a}y{b}z", "{a{b}}", "{a:{b:{c}}}", "{", "}", "{}", "{asctime}",
            "{ asctime}", "{asctime!r:>30}", "{message} {asctime}"]:
    made(fmt, style="{")
print("== validate, $ style")
for fmt in ["$a", "${a}", "$$", "$$a", "$", "a$", "${a", "$1", "${asctime}", "$asctime", "$ a", "${ a}", "$é", "${é}", "$_", "$A", "${a}b",
            "$a.b", "${a.b}", "$a$", "$a $$", "$$$a", "${}", "$asctimex", "${asctime}x", "x$asctime", "$a_1", "${a_1}", "${1a}", ""]:
    made(fmt, style="$")
print("== construction")
made()
made(None)
made(None, None, "{")
made(None, style="$")
made("x", style="%", validate=False)
made("{a", style="{", validate=False)
made("$", style="$", validate=False)
made("x", style=1)
made("x", style="#")
made("x", style="%%")
made("%(a)s", defaults={"a": 1})
made("%(a)s", None, "%", True, defaults=None)
made("%(a)s", None, "%", True, None)
made(fmt="%(a)s", datefmt="%Y", style="%", validate=True, defaults={})
made(1)
made(b"%(a)s")
made("%(a)s", nonsense=1)
made("%(asctime)s", "%H")
made("", validate=True)
made("", style="{")
made("", style="$")
f = logging.Formatter("%(message)s")
print(sorted(vars(f)), f._style._fmt, f._style._defaults, f._style.default_format, f._style.asctime_format, f._style.asctime_search)
for cls in [logging.PercentStyle, logging.StrFormatStyle, logging.StringTemplateStyle]:
    print(cls.__name__, cls.default_format, cls.asctime_format, cls.asctime_search)
print(logging.Formatter.default_time_format, logging.Formatter.default_msec_format, logging.Formatter.converter is time.localtime)

print("== formatting")
rec = logging.LogRecord("n.x", logging.INFO, "/some/where/file.py", 42, "hello %s", ("you",), None, func="fn")
rec.created = 1700000000.123456
rec.msecs = 123.0
rec.relativeCreated = 5.5
rec.thread = 1
rec.threadName = "T"
rec.process = 2
rec.processName = "P"
print(rec.getMessage(), rec.filename, rec.module, rec.levelname, rec.funcName, repr(rec), str(rec))
print(logging.Formatter("%(name)s/%(lineno)d/%(message)s").format(rec))
print(logging.Formatter("{name}/{levelname:>8}/{message}", style="{").format(rec))
print(logging.Formatter("${name}/${message}/$levelname", style="$").format(rec))
print(logging.Formatter("%(user)s: %(message)s", defaults={"user": "nobody"}).format(rec))
print(logging.Formatter().format(rec), logging.Formatter(None, None, "{").format(rec), logging.Formatter(style="$").format(rec))
print(logging.Formatter("%(levelno)x %(name)r %(args)s %(pathname)s %(relativeCreated)s %(thread)s %(threadName)s %(process)s %(processName)s").format(rec))
print(logging.Formatter("{lineno:05d} {name!r} {args[0]} {msg} {exc_info} {stack_info}", style="{").format(rec))
print(logging.Formatter("$lineno $$ ${name}x", style="$").format(rec))
print(logging.Formatter("%(message)s", defaults={"message": "default"}).format(rec))
print(logging.Formatter("{a} {b}", style="{", defaults={"a": 1, "b": 2}).format(rec))
print(logging.Formatter("$a", style="$", defaults={"a": "x"}).format(rec))
print(logging.Formatter("%(name)s", defaults={"name": "not this"}).format(rec))
t(lambda: logging.Formatter("%(nope)s").format(rec))
t(lambda: logging.Formatter("{nope}", style="{").format(rec))
t(lambda: logging.Formatter("${nope}", style="$").format(rec))
t(lambda: logging.Formatter("%(a)s %(b)s", defaults={"a": 1}).format(rec))
t(lambda: logging.Formatter("%(a)s", defaults={}).format(rec))
t(lambda: logging.Formatter("%(lineno)d").format(logging.makeLogRecord({"lineno": "x"})))
t(lambda: logging.Formatter("{name.nope}", style="{").format(rec))
t(lambda: logging.Formatter("{args[5]}", style="{").format(rec))
t(lambda: logging.Formatter("{lineno:x<+#010,.3e}", style="{").format(rec))
t(lambda: logging.Formatter("{name:d}", style="{").format(rec))
t(lambda: logging.Formatter("%(lineno)s", validate=False).format(rec))
t(lambda: logging.Formatter("no fields", validate=False).format(rec))
t(lambda: logging.Formatter("%(name)", validate=False).format(rec))
t(lambda: logging.Formatter("{name", style="{", validate=False).format(rec))
t(lambda: logging.Formatter("$", style="$", validate=False).format(rec))
fs = logging.Formatter("%(message)s")
print(fs._style.format(rec), fs.formatMessage(rec), fs.usesTime(), fs._style.usesTime())
st = logging.PercentStyle("%(name)s", defaults={"q": 1})
print(st._fmt, st._defaults, st.format(rec), st.validate(), st.usesTime())
t(lambda: logging.PercentStyle("x").validate())
t(lambda: logging.PercentStyle(None)._fmt)
t(lambda: logging.StrFormatStyle(None)._fmt)
t(lambda: logging.StringTemplateStyle(None)._fmt)
t(lambda: logging.StringTemplateStyle("$x")._tpl.template)
t(lambda: logging.StringTemplateStyle("$x", defaults={"x": 1}).format(rec))
t(lambda: logging.StrFormatStyle("{x}", defaults={"x": 2}).format(rec))
t(lambda: logging.PercentStyle(""). _fmt)
t(lambda: logging.PercentStyle("x", {}))
t(lambda: logging.PercentStyle())
t(lambda: logging.StrFormatStyle("{a").validate())
t(lambda: logging.StringTemplateStyle("$").validate())
t(lambda: logging.StringTemplateStyle("${asctime}").usesTime())
t(lambda: logging.StringTemplateStyle("$asctime").usesTime())
t(lambda: logging.StrFormatStyle("{asctime:>5}").usesTime())
t(lambda: logging.PercentStyle("%(asctime)").usesTime())
class Brackets(logging.Formatter):
    def formatMessage(self, record):
        return "[" + super().formatMessage(record) + "]"
print(Brackets("%(message)s").format(rec))
class Upper(logging.Formatter):
    def format(self, record):
        return super().format(record).upper()
print(Upper("%(name)s %(message)s").format(rec))
print("message" in vars(rec), rec.message)

print("== times")
f = logging.Formatter("%(asctime)s %(message)s")
f.converter = time.gmtime
print(f.format(rec), f.usesTime(), rec.asctime)
f2 = logging.Formatter("%(asctime)s|%(msecs)03d", datefmt="%d/%m/%Y %H:%M")
f2.converter = time.gmtime
print(f2.format(rec), rec.asctime)
class F3(logging.Formatter):
    converter = time.gmtime
    default_time_format = "%H:%M:%S"
    default_msec_format = "%s.%03d"
print(F3("{asctime} {message}", style="{").format(rec))
class F4(F3):
    default_msec_format = None
print(F4("${asctime}", style="$").format(rec), F4("$asctime", style="$").format(rec))
t(lambda: F4().formatTime(rec, "%Y"))
t(lambda: F4().formatTime(rec))
t(lambda: F4().formatTime(rec, ""))
t(lambda: F4().formatTime(rec, None))
t(lambda: F4().formatTime(rec, datefmt="%j"))
t(lambda: F4().formatTime(datefmt="%j"))
class F5(F3):
    default_msec_format = "%s~%d"
t(lambda: F5().formatTime(rec))
class F6(F3):
    default_msec_format = "%s"
t(lambda: F6().formatTime(rec))
def conv(secs):
    print("converter given", secs)
    return time.gmtime(secs)
f7 = logging.Formatter("%(asctime)s")
f7.converter = conv
print(f7.format(rec))
class F8(logging.Formatter):
    def converter(self, secs):
        print("a method converter given", secs)
        return time.gmtime(0)
print(F8("%(asctime)s").format(rec))
rec.created = 0.0
rec.msecs = 999.0
print(F3().formatTime(rec), F3().formatTime(rec, "%Y-%m-%dT%H:%M:%S"))
rec.created = 1700000000.123456
rec.msecs = 123.0
for n in ["created", "msecs", "relativeCreated"]:
    r = logging.LogRecord("t", 10, "p", 1, "m", None, None)
    print(n, type(getattr(r, n)).__name__)
r = logging.LogRecord("t", 10, "p", 1, "m", None, None)
print(r.msecs == int(r.msecs), 0 <= r.msecs < 1000, abs(r.created - time.time()) < 60, r.relativeCreated > 0, r.msecs == (r.created * 1000) % 1000 // 1)

print("== exceptions and stacks")
try:
    raise ValueError("bad")
except ValueError:
    ei = sys.exc_info()
fe = logging.Formatter("%(message)s")
text = fe.formatException(ei)
print(text.splitlines()[0], text.splitlines()[-1], text.endswith("\n"))
r2 = logging.LogRecord("n", 40, "p", 1, "failed", None, ei)
out = fe.format(r2)
print(out.splitlines()[0], out.splitlines()[-1], r2.exc_text == text)
r2.exc_text = "cached"
print(repr(fe.format(r2)))
r2.exc_text = None
r2.exc_info = None
print(repr(fe.format(r2)), r2.exc_text)
r3 = logging.LogRecord("n", 40, "p", 1, "failed\n", None, (None, None, None))
t(lambda: logging.Formatter().format(r3))
r4 = logging.LogRecord("n", 20, "p", 1, "m", None, None, sinfo="Stack line")
print(repr(fe.format(r4)))
r4.exc_text = "EXC\n"
print(repr(fe.format(r4)))
r4.exc_text = "EXC"
r4.stack_info = ""
print(repr(fe.format(r4)))
print(repr(fe.formatStack("abc")), repr(fe.formatStack(None)))
class OwnExc(logging.Formatter):
    def formatException(self, ei):
        return "<" + ei[0].__name__ + ": " + str(ei[1]) + ">"
    def formatStack(self, s):
        return "{" + s + "}"
r5 = logging.LogRecord("n", 40, "p", 1, "msg", None, ei, sinfo="S")
print(repr(OwnExc("%(levelname)s %(message)s").format(r5)), repr(r5.exc_text))
print(repr(logging.Formatter("%(message)s").format(r5)))
try:
    try:
        {}["k"]
    except KeyError as e:
        raise RuntimeError("wrapped") from e
except RuntimeError:
    ei2 = sys.exc_info()
lines = fe.formatException(ei2).splitlines()
print([l for l in lines if not l.startswith(" ")])
t(lambda: fe.formatException((None, None, None)))
t(lambda: fe.formatException((ValueError, ValueError("v"), None)))

print("== BufferingFormatter")
bf = logging.BufferingFormatter()
recs = [logging.makeLogRecord({"msg": "a"}), logging.makeLogRecord({"msg": "b %s", "args": (1,)})]
print(repr(bf.format(recs)), repr(bf.format([])), bf.linefmt is logging._defaultFormatter, bf.formatHeader(recs), bf.formatFooter(recs))
class Boxed(logging.BufferingFormatter):
    def formatHeader(self, records):
        return "[%d:" % len(records)
    def formatFooter(self, records):
        return "]"
print(repr(Boxed(logging.Formatter("<%(message)s>")).format(recs)), repr(Boxed().format([])))
print(repr(logging.BufferingFormatter(linefmt=logging.Formatter("%(message)s;")).format(recs)))

print("== LogRecord")
t(lambda: logging.LogRecord())
t(lambda: logging.LogRecord("n", 1, "p", 1, "m", (), None, None, None, 5))
t(lambda: logging.LogRecord("n", 1, "p", 1, "m", (), None, extra=5).msg)
t(lambda: logging.LogRecord(name="n", level=1, pathname="p", lineno=1, msg="m", args=(), exc_info=None, func="f", sinfo="s").funcName)
for msg, args in [("m %s", [1]), ("m %s", "abc"), ("m %(a)s", {"a": 1}), ("m", 0), ("%s %s", (1, {"a": 2})), ("m %(a)s", ({"a": 1},)),
                  ("m %s", ([1],)), ("m", None), ("m %s", ({},)), (42, ()), (42, (1,)), ("%d%%", (5,)),
                  ("m %s %s", (1,)), ("m", (1,)), ("m %d", ("x",)), ("%(a)s", ({"b": 1},)), (None, None), ("x %r", ("q",)),
                  ("%(a)s %(a)r", ({"a": "z"},)), ("m %s", (None,)), ("%s", ((1, 2),)), ("m %(a)s %(b)s", {"a": 1, "b": 2}), ("m %(a)s", [{"a": 1}]), ("m %s", {})]:
    print(repr(msg), repr(args), end=" ")
    try:
        r = logging.LogRecord("n", 1, "p", 1, msg, args, None)
    except Exception as e:
        print(type(e).__name__ + ":", e)
        continue
    print("args:", repr(r.args), end=" ")
    t(lambda: r.getMessage())
import collections
t(lambda: logging.LogRecord("n", 1, "p", 1, "m %(a)s", (collections.OrderedDict(a=1),), None).args)
class M(collections.abc.Mapping):
    def __getitem__(self, k):
        return k.upper()
    def __iter__(self):
        return iter(["a"])
    def __len__(self):
        return 1
r = logging.LogRecord("n", 1, "p", 1, "%(x)s %(y)s", (M(),), None)
print(type(r.args).__name__, r.getMessage())
class Empty(M):
    def __len__(self):
        return 0
r = logging.LogRecord("n", 1, "p", 1, "%s", (Empty(),), None)
print(type(r.args).__name__)
for path in ["/x/y.py", "", "noext", "a/b.c.py", "/a/.hidden", "/a/b.tar.gz", "/a/b/", ".py", "a.", "/", "x/.", "..", "a/b..py"]:
    r = logging.LogRecord("n", 1, path, 1, "m", None, None)
    print(repr(path), repr(r.filename), repr(r.module))
for path in [None, 5, b"/x/y.py"]:
    r = logging.LogRecord("n", 1, path, 1, "m", None, None)
    print(repr(path), repr(r.filename), repr(r.module), repr(r.pathname))
for level in [20, "INFO", 99, 25.0, None, "x"]:
    r = logging.LogRecord("n", level, "p", 1, "m", None, None)
    print(repr(level), repr(r.levelname), repr(r.levelno))
r = logging.LogRecord("n", 20, "p", 1, "m", None, None)
print(sorted(vars(r)))
print(r.exc_info, r.exc_text, r.stack_info, r.funcName, r.taskName, r.threadName, r.processName, type(r.thread).__name__, type(r.process).__name__)
r.extra_attr = 1
print(repr(r), "extra_attr" in r.__dict__)
print(repr(logging.LogRecord(5, 6, 7, 8, 9, None, None)))
print(logging.LogRecord("n", 20, "p", 1, "m", None, None, None, None).funcName)

print("== odd formats and styles")
made(1, style="{")
made(b"{a}", style="{")
made(1, style="$")
made(b"$a", style="$")
made(0)
made([], style="{")
made(1, validate=False)
t(lambda: logging.Formatter(1, validate=False).format(logging.makeLogRecord({})))
made(style=["%"])
made("%(a)ſ")
made("%(a)ı")
made("%(a)İ")
made("{a:ſ}", style="{")
made("{a:K}", style="{")
made("{a:d\n}", style="{")
made("{a\n}", style="{")
made("{a:\n}", style="{")
made("{a:5\n\n}", style="{")
made("{a:٣}", style="{")
made("%(a)٣d")
made("{a.٣}", style="{")
made("{a:{é}}", style="{")
made("{a!r!s}", style="{")
made("{a!", style="{")
made("{a!r", style="{")
made("{a:", style="{")
made("{a[}", style="{")
made("{a[x}]}", style="{")
made("{!r}", style="{")
made("{:>5}", style="{")
made("{:>5}{a}", style="{")
made("{a}{:zz}", style="{")
made("{a}{!x}", style="{")
made("${a}\n", style="$")
made("%(a)s\n")
logging._STYLES["#"] = (logging.PercentStyle, "#%(message)s")
made(style="#")
made("x", style="?")
del logging._STYLES["#"]
f = logging.Formatter("%(message)s")
f._style = logging.StrFormatStyle("{name}!")
t(lambda: f.format(logging.makeLogRecord({"name": "N"})))
print(f._fmt)
class FS(logging.Formatter):
    def usesTime(self):
        return True
    def formatTime(self, record, datefmt=None):
        return "TIME"
r = logging.makeLogRecord({"msg": "m"})
print(FS("%(message)s").format(r), r.asctime, r.message)
t(lambda: logging.Handler(levle=1))
t(lambda: logging.getLogger("q").warning("x", extras={}))
t(lambda: logging.getLogger("q").warning("x", stack_inf=True))
t(lambda: logging.getLogger("q").warning("x", msg="y"))
t(lambda: logging.getLogger("q").warning("x", level=1))
t(lambda: logging.Formatter("x", defaultz=1))
t(lambda: logging.LogRecord("n", 1, "p", 1, "m", (), None, nme=1).msg)
t(lambda: logging.Formatter("%(message)s", "%H", "%", True, None, 5))
t(lambda: logging.Formatter().format())
t(lambda: logging.Formatter().formatTime())
t(lambda: logging.Formatter().formatException())

print("== methods replaced on classes and objects")
sink = io.StringIO()
h = logging.StreamHandler(sink)
lg = logging.getLogger("patched")
lg.propagate = False
lg.addHandler(h)
lg.setLevel(1)
def show(label):
    lg.info("value %s", 1)
    print(label, repr(sink.getvalue()))
    sink.seek(0)
    sink.truncate()
f = logging.Formatter("%(levelname)s %(message)s")
h.setFormatter(f)
show("plain")
f.usesTime = lambda: True
f.formatTime = lambda record, datefmt=None: "T"
f._style._fmt = "%(asctime)s %(message)s"
show("own usesTime")
del f.usesTime, f.formatTime
f._style._fmt = "%(levelname)s %(message)s"
f.formatMessage = lambda record: "FM " + record.message
show("own formatMessage")
del f.formatMessage
saved = logging.Formatter.format
logging.Formatter.format = lambda self, record: "CLASS " + record.getMessage()
show("class format")
logging.Formatter.format = saved
show("put back")
saved = logging.PercentStyle.format
logging.PercentStyle.format = lambda self, record: "STYLE " + record.message
show("style format")
logging.PercentStyle.format = saved
saved = logging.LogRecord.getMessage
logging.LogRecord.getMessage = lambda self: "GM " + str(self.msg)
show("record getMessage")
logging.LogRecord.getMessage = saved
saved = logging.Logger.makeRecord
def mr(self, *a, **k):
    r = saved(self, *a, **k)
    r.msg = "MR " + r.msg
    return r
logging.Logger.makeRecord = mr
show("makeRecord")
logging.Logger.makeRecord = saved
saved = logging.Filterer.filter
logging.Filterer.filter = lambda self, record: record.levelno > 20
show("filter refuses")
logging.Filterer.filter = saved
h.handle = lambda record: print("own handle", record.msg)
show("own handle")
del h.handle
saved = logging.Handler.format
logging.Handler.format = lambda self, record: "HF " + record.getMessage()
show("handler format")
logging.Handler.format = saved
logging.StreamHandler.flush = lambda self: print("class flush")
show("flush")
del logging.StreamHandler.flush
