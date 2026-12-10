# warnings, case by case, checked against CPython: warn (category, stacklevel, source,
# skip_file_prefixes), warn_explicit (registry, module, module_globals), the filters (simplefilter
# and filterwarnings with each action, message and module patterns, lineno, append), resetwarnings,
# the registries (__warningregistry__, onceregistry, the version that resets them), showwarning's
# and formatwarning's text, catch_warnings, WarningMessage, and the errors in CPython's words.
# Warnings are printed with their files' names only, so that CPython's and Snippy's compare.
import io
import os
import sys
import warnings
import _warn_helper

def t(label, f):
    try:
        r = f()
    except Exception as e:
        r = type(e).__name__ + ": " + str(e)
    print(label, repr(r))

def base(name):
    return os.path.basename(name) if isinstance(name, str) else name

def shown(message, category, filename, lineno, file=None, line=None):
    print(f"  shown: {message!r} {getattr(category, '__name__', category)} {base(filename)}:{lineno} {file!r} {line!r}")

def registry(g):
    reg = g.get("__warningregistry__", {})
    return sorted(tuple(x.__name__ if isinstance(x, type) else x for x in k) + (v,) for k, v in reg.items() if k != "version")

original_show = warnings.showwarning
original_format = warnings.formatwarning
warnings.showwarning = shown

# The module.
print(warnings.__all__)
print(sorted(k for k in vars(warnings) if not k.startswith("_") and k not in ("sys", "re")))
print(warnings.filters)
print(warnings.defaultaction, warnings.onceregistry)
print(warnings.catch_warnings.__name__, warnings.WarningMessage.__name__, warnings.deprecated.__name__)
print("__warningregistry__" in globals())

# "default": once per place; a DeprecationWarning shown from __main__, other modules' ignored.
warnings.warn("twice")
for i in range(3):
    warnings.warn("in a loop", RuntimeWarning)
warnings.warn(DeprecationWarning("old"))
warnings.warn("pending", PendingDeprecationWarning)
warnings.warn("import", ImportWarning)
warnings.warn("resource", ResourceWarning)
warnings.warn("plain")
warnings.warn("plain")
print(registry(globals()))
_warn_helper.here("from the helper")
_warn_helper.here("from the helper")
_warn_helper.here("deprecated in the helper", DeprecationWarning)
print(registry(vars(_warn_helper)))

# Each action: the same text twice from one place, again from another, with another category.
for action in ["default", "module", "once", "always", "all", "ignore"]:
    warnings.resetwarnings()
    warnings.simplefilter(action)
    print(action)
    for i in range(2):
        warnings.warn(f"{action} a")
        warnings.warn(f"{action} b", RuntimeWarning)
    warnings.warn(f"{action} a")
    warnings.warn(f"{action} a", RuntimeWarning)
    def inner():
        warnings.warn(f"{action} a")
    inner()
    inner()
    _warn_helper.here(f"{action} a")
    _warn_helper.here(f"{action} a")
    print(" ", registry(globals()))
    print(" ", registry(vars(_warn_helper)))
    print(" ", sorted((k[0], k[1].__name__, v) for k, v in warnings.onceregistry.items()))
warnings.onceregistry.clear()

# A change to the filters starts the registries again.
warnings.resetwarnings()
warnings.simplefilter("default")
def again():
    warnings.warn("once per place")
again()
again()
warnings.filterwarnings("ignore", message="nothing like it")
again()
again()
with warnings.catch_warnings():
    again()
again()

# "error": the warning raised, the instance given or one made of the category.
warnings.simplefilter("error")
e = UserWarning("an instance")
try:
    warnings.warn(e)
except UserWarning as x:
    print("raised the same", x is e)
try:
    warnings.warn("made", RuntimeWarning)
except RuntimeWarning as x:
    print("raised", repr(x), x.args)
class MyWarning(UserWarning):
    def __init__(self, a, b=2):
        super().__init__(a, b)
try:
    warnings.warn("mine", MyWarning)
except MyWarning as x:
    print("raised", repr(x), x.args)
try:
    warnings.warn(MyWarning("q", 3), RuntimeWarning)
except MyWarning as x:
    print("raised", repr(x), x.args)
try:
    warnings.warn(ValueError, UserWarning)
except UserWarning as x:
    print("raised", repr(x.args[0]))

# Messages that are not text.
warnings.resetwarnings()
warnings.simplefilter("always")
for m in [5, None, ValueError("v"), UserWarning("u"), UserWarning("u", "more"), UserWarning(), MyWarning("q", 3), ("a", 1)]:
    t(f"message {m!r}", lambda: warnings.warn(m))
t("instance and another category", lambda: warnings.warn(UserWarning("u"), RuntimeWarning))
t("keywords", lambda: warnings.warn(message="kw", category=SyntaxWarning, stacklevel=1))
for c in [UserWarning, DeprecationWarning, SyntaxWarning, RuntimeWarning, FutureWarning, BytesWarning, UnicodeWarning,
          EncodingWarning, Warning, MyWarning]:
    t(f"category {c.__name__}", lambda: warnings.warn("c", c))

# filterwarnings: by message (from its start, any case), by category, by module (from its start,
# case kept), by line, appended.
warnings.resetwarnings()
warnings.simplefilter("always")
warnings.filterwarnings("error", message="abc")
t("ABCdef", lambda: warnings.warn("ABCdef"))
t("xabc", lambda: warnings.warn("xabc"))
t("ABC instance", lambda: warnings.warn(UserWarning("ABC", "more")))
t("abc runtime", lambda: warnings.warn("abc", RuntimeWarning))
t("message 5", lambda: warnings.warn(5))
warnings.resetwarnings()
warnings.simplefilter("always")
warnings.filterwarnings("error", message="a.c$")
t("a.c$ axc", lambda: warnings.warn("AXC"))
t("a.c$ axcd", lambda: warnings.warn("axcd"))
for pattern in ["__main__", "__mai", "__main__x", "__MAIN__", "_warn", "_warn_helper$", "_warn_helper.x"]:
    warnings.resetwarnings()
    warnings.simplefilter("always")
    warnings.filterwarnings("error", module=pattern)
    t(f"module {pattern}", lambda: warnings.warn("in main"))
    t(f"module {pattern} helper", lambda: _warn_helper.here("in helper"))
warnings.resetwarnings()
warnings.simplefilter("always")
warnings.filterwarnings("error", category=RuntimeWarning)
t("category runtime", lambda: warnings.warn("r", RuntimeWarning))
t("category user", lambda: warnings.warn("u"))
t("category sub", lambda: warnings.warn("s", MyWarning))
warnings.filterwarnings("error", category=UserWarning)
t("category sub 2", lambda: warnings.warn("s", MyWarning))
warnings.resetwarnings()
warnings.simplefilter("always")
with warnings.catch_warnings(record=True) as log:
    warnings.warn("where")
here = log[0].lineno
warnings.filterwarnings("error", lineno=here + 4)
warnings.filterwarnings("ignore", lineno=here + 5)
t("line before", lambda: warnings.warn("before"))
t("line of the filter", lambda: warnings.warn("on it"))
t("line ignored", lambda: warnings.warn("ignored"))
t("line after", lambda: warnings.warn("after"))
warnings.resetwarnings()
warnings.filterwarnings("ignore", message="noisy")
warnings.filterwarnings("error", category=ResourceWarning)
warnings.filterwarnings("always", module="__main__")
warnings.filterwarnings("ignore", lineno=9999, append=True)
print([(f[0], f[1] and f[1].pattern, f[1] and f[1].flags & 2, f[2].__name__, f[3] and f[3].pattern, f[4]) for f in warnings.filters])
warnings.warn("NOISY message")
warnings.warn("quiet message")
warnings.warn("quiet message")
t("resource", lambda: warnings.warn("leak", ResourceWarning))

# Adding a filter again: put first, or (appended) left where it is.
warnings.resetwarnings()
warnings.filterwarnings("ignore", "abc")
warnings.filterwarnings("ignore", "abc")
warnings.filterwarnings("ignore", "abc", append=True)
warnings.simplefilter("error", append=True)
warnings.simplefilter("error", append=True)
print(len(warnings.filters), [f[0] for f in warnings.filters])
warnings.simplefilter("error")
print(len(warnings.filters), [f[0] for f in warnings.filters])
warnings.simplefilter("ignore", RuntimeWarning, 3)
warnings.simplefilter("ignore", RuntimeWarning, 3, True)
warnings.filterwarnings("always", "x", UserWarning, "m", 7, True)
print(warnings.filters[0], warnings.filters[-1][0], warnings.filters[-1][2], warnings.filters[-1][4], len(warnings.filters))
warnings.simplefilter("ignore", lineno=True)
print(warnings.filters[0])

# The filters list changed by hand.
warnings.resetwarnings()
warnings.simplefilter("always")
warnings.filters.insert(0, ("loud", None, Warning, None, 0))
t("unknown action", lambda: warnings.warn("x"))
warnings.filters[0] = ("ignore", None, Warning, None)
t("4-tuple", lambda: warnings.warn("x"))
warnings.filters[0] = ["error", None, Warning, None, 0]
t("list item", lambda: warnings.warn("x"))
warnings.filters[0] = 5
t("int item", lambda: warnings.warn("x"))
warnings.filters[0] = (5, None, Warning, None, 0)
t("int action", lambda: warnings.warn("x"))
warnings.filters[0] = ("error", "abc", Warning, None, 0)
t("str message equal", lambda: warnings.warn("abc"))
t("str message longer", lambda: warnings.warn("abcd"))
warnings.filters[0] = ("error", None, Warning, "__main__", 0)
t("str module equal", lambda: warnings.warn("main"))
warnings.filters[0] = ("error", None, Warning, "__mai", 0)
t("str module start", lambda: warnings.warn("mai"))
warnings.filters[0] = ("error", None, (RuntimeWarning, UserWarning), None, 0)
t("category tuple", lambda: warnings.warn("tuple"))
warnings.filters[0] = ("error", None, 5, None, 0)
t("category 5", lambda: warnings.warn("cat 5"))
warnings.filters[0] = ("error", 5, Warning, None, 0)
t("message 5", lambda: warnings.warn("msg 5"))
warnings.filters = [("error", None, Warning, None, 0)]
t("a new list", lambda: warnings.warn("replaced"))
warnings.filters = (("error", None, Warning, None, 0),)
t("a tuple", lambda: warnings.warn("tuple filters"))
t("simplefilter on a tuple", lambda: warnings.simplefilter("ignore"))
warnings.filters = None
t("filters None", lambda: warnings.warn("none"))
del warnings.filters
t("filters gone", lambda: warnings.warn("gone"))
warnings.filters = []
warnings.defaultaction = "error"
t("defaultaction error", lambda: warnings.warn("x"))
warnings.defaultaction = "loud"
t("defaultaction loud", lambda: warnings.warn("x"))
warnings.defaultaction = 5
t("defaultaction 5", lambda: warnings.warn("x"))
del warnings.defaultaction
t("defaultaction gone", lambda: warnings.warn("x"))
warnings.defaultaction = "default"
warnings.resetwarnings()
warnings.simplefilter("always")

# Errors.
t("category int", lambda: warnings.warn("x", int))
t("category 5", lambda: warnings.warn("x", 5))
t("category str", lambda: warnings.warn("x", "UserWarning"))
t("category Exception", lambda: warnings.warn("x", Exception))
t("stacklevel str", lambda: warnings.warn("x", stacklevel="2"))
t("stacklevel float", lambda: warnings.warn("x", stacklevel=2.0))
t("source", lambda: warnings.warn("x", source=5))
t("5 positional", lambda: warnings.warn("x", UserWarning, 1, None, 5))
t("prefixes list", lambda: warnings.warn("x", skip_file_prefixes=["a"]))
t("prefixes int", lambda: warnings.warn("x", skip_file_prefixes=(5,)))
t("no message", lambda: warnings.warn())
t("bad keyword", lambda: warnings.warn("x", foo=1))
t("action", lambda: warnings.filterwarnings("loud"))
t("action 5", lambda: warnings.filterwarnings(5))
t("message 5", lambda: warnings.filterwarnings("ignore", message=5))
t("category int", lambda: warnings.filterwarnings("ignore", category=int))
t("category 5", lambda: warnings.filterwarnings("ignore", category=5))
t("category instance", lambda: warnings.filterwarnings("ignore", category=UserWarning()))
t("module 1", lambda: warnings.filterwarnings("ignore", module=1))
t("lineno -1", lambda: warnings.filterwarnings("ignore", lineno=-1))
t("lineno str", lambda: warnings.filterwarnings("ignore", lineno="1"))
t("lineno float", lambda: warnings.filterwarnings("ignore", lineno=1.0))
t("bad pattern", lambda: warnings.filterwarnings("ignore", message="("))
t("no action", lambda: warnings.filterwarnings())
t("7 positional", lambda: warnings.filterwarnings("ignore", "", Warning, "", 0, False, 1))
t("bad keyword", lambda: warnings.filterwarnings("ignore", foo=1))
t("simple action", lambda: warnings.simplefilter("loud"))
t("simple lineno -1", lambda: warnings.simplefilter("ignore", lineno=-1))
t("simple lineno str", lambda: warnings.simplefilter("ignore", lineno="x"))
t("simple none", lambda: warnings.simplefilter())
t("simple 5 positional", lambda: warnings.simplefilter("ignore", Warning, 0, False, 1))
t("reset 1", lambda: warnings.resetwarnings(1))
print(len(warnings.filters))

# warn_explicit.
warnings.resetwarnings()
warnings.simplefilter("always")
t("explicit", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3))
t("explicit lineno str", lambda: warnings.warn_explicit("e", UserWarning, "f.py", "3"))
t("explicit lineno float", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3.7))
t("explicit lineno None", lambda: warnings.warn_explicit("e", UserWarning, "f.py", None))
t("explicit lineno -3", lambda: warnings.warn_explicit("e", UserWarning, "f.py", -3))
t("explicit filename int", lambda: warnings.warn_explicit("e", UserWarning, 5, 3))
t("explicit filename None", lambda: warnings.warn_explicit("e", UserWarning, None, 3))
t("explicit category int", lambda: warnings.warn_explicit("e", int, "f.py", 3))
t("explicit category None", lambda: warnings.warn_explicit("e", None, "f.py", 3))
t("explicit message 5", lambda: warnings.warn_explicit(5, UserWarning, "f.py", 3))
t("explicit instance", lambda: warnings.warn_explicit(UserWarning("an instance"), None, "made_up.py", 7))
t("explicit registry 5", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3, registry=5))
t("explicit registry list", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3, registry=[]))
t("explicit globals 5", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3, module_globals=5))
t("explicit globals", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3, module_globals={"__name__": "qq"}))
t("explicit 2 args", lambda: warnings.warn_explicit("e", UserWarning))
t("explicit 9 args", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3, 1, 2, 3, 4, 5))
t("explicit source", lambda: warnings.warn_explicit("e", UserWarning, "f.py", 3, source="s"))
warnings.simplefilter("default")
reg = {}
warnings.warn_explicit("explicit", UserWarning, "made_up.py", 42, registry=reg)
warnings.warn_explicit("explicit", UserWarning, "made_up.py", 42, registry=reg)
warnings.warn_explicit("explicit", UserWarning, "made_up.py", 43, registry=reg)
print(sorted((k[0], k[1].__name__, k[2], v) for k, v in reg.items() if k != "version"), type(reg["version"]).__name__)
warnings.warn_explicit("no registry", UserWarning, "made_up.py", 42)
warnings.warn_explicit("no registry", UserWarning, "made_up.py", 42)
for name, module in [("abc.PY", "none"), ("abc.py", "none"), ("abc.Py", "none"), ("dir/abc.py", "none"), ("abc.pyc", "none"), (".py", "none"), ("abc", "none"), ("abc.py", None),
                     ("", "none"), ("g.py", "abc"), ("g.py", "abcd"), ("g.py", "xabc")]:
    warnings.resetwarnings()
    warnings.simplefilter("always")
    warnings.filterwarnings("error", module="abc$")
    warnings.filterwarnings("error", module="abc.PY")
    kw = {} if module == "none" else {"module": None} if module is None else {"module": module}
    t(f"explicit module of {name!r} {module!r}", lambda: warnings.warn_explicit("m", UserWarning, name, 1, **kw))
warnings.resetwarnings()
warnings.simplefilter("always")

# stacklevel and skip_file_prefixes.
warnings.warn("level 0", stacklevel=0)
warnings.warn("level -5", stacklevel=-5)
warnings.warn("far", stacklevel=50)
def two_up():
    warnings.warn("from the caller", stacklevel=2)
def deeper():
    two_up()
two_up()
deeper()
def three():
    warnings.warn("three", stacklevel=3)
three()
_warn_helper.caller("helper's caller")
_warn_helper.caller("helper itself", 1)
_warn_helper.through("through 2", 2)
_warn_helper.through("through 3", 3)
_warn_helper.through("through 4", 4)
here_dir = os.path.dirname(os.path.abspath(__file__))
t("prefixes none", lambda: warnings.warn("x", skip_file_prefixes=()))
t("prefixes elsewhere", lambda: warnings.warn("x", skip_file_prefixes=("/nonexistent",)))
t("prefixes here", lambda: warnings.warn("x", skip_file_prefixes=(here_dir,)))
t("prefixes helper", lambda: _warn_helper.through("skip", 1) if False else warnings.warn("y", skip_file_prefixes=(os.path.join(here_dir, "_warn"),)))
print("sys registry", "__warningregistry__" in vars(sys))
warnings.resetwarnings()
warnings.simplefilter("default")
warnings.warn("far once", stacklevel=50)
warnings.warn("far once", stacklevel=50)
warnings.resetwarnings()
warnings.simplefilter("always")

# showwarning and formatwarning, CPython's: to a file, the line read from the source, a line given.
warnings.showwarning = original_show
out = io.StringIO()
warnings.showwarning("shown to a file", UserWarning, "somewhere.py", 12, out)
warnings.showwarning("m", UserWarning, "somewhere.py", 12, out, "  the line  ")
warnings.showwarning("m", UserWarning, "somewhere.py", 12, out, "")
warnings.showwarning(UserWarning("inst"), UserWarning, "somewhere.py", 12, out, None)
t("showwarning line int", lambda: warnings.showwarning(5, RuntimeWarning, 7, "x", out, 9))
t("showwarning line str", lambda: warnings.showwarning(5, RuntimeWarning, 7, "x", out, "9"))
print(repr(out.getvalue()))
t("format", lambda: warnings.formatwarning("formatted", UserWarning, "f.py", 3, "  a line  "))
t("format no line", lambda: warnings.formatwarning("no line", RuntimeWarning, "nowhere.py", 1))
t("format category None", lambda: warnings.formatwarning("m", None, "f.py", 1))
t("format category 5", lambda: warnings.formatwarning("m", 5, "f.py", 1))
t("format category str", lambda: warnings.formatwarning("m", "UserWarning", "f.py", 1))
t("format line 5", lambda: warnings.formatwarning("m", UserWarning, "f.py", 1, 5))
t("format line bytes", lambda: warnings.formatwarning("m", UserWarning, "f.py", 1, line=b"x"))
t("format source line", lambda: warnings.formatwarning("m", UserWarning, __file__, 3).replace(__file__, "<file>"))
t("format past the end", lambda: warnings.formatwarning("m", UserWarning, __file__, 3000).replace(__file__, "<file>"))
t("format lineno str", lambda: warnings.formatwarning("m", UserWarning, __file__, "3").replace(__file__, "<file>"))
t("format lineno 0", lambda: warnings.formatwarning("m", UserWarning, __file__, 0).replace(__file__, "<file>"))
t("format filename None", lambda: warnings.formatwarning("m", UserWarning, None, 1))
t("format 2 args", lambda: warnings.formatwarning("m", UserWarning))
t("show 2 args", lambda: warnings.showwarning("m", UserWarning))
t("format keywords", lambda: warnings.formatwarning(message="m", category=UserWarning, filename="a", lineno=2, line="q"))
t("format 6 args", lambda: warnings.formatwarning("m", UserWarning, "a", 2, "q", 6))
old_stderr = sys.stderr
sys.stderr = io.StringIO()
warnings.warn("to stderr")
warnings.warn("to stderr with a source", source=object())
_warn_helper.here("helper to stderr")
captured, sys.stderr = sys.stderr.getvalue(), old_stderr
print(captured.replace(__file__, "<file>").replace(_warn_helper.__file__, "<helper>"))
def fw(*a, **k):
    print("fw", [base(x) for x in a], k)
    return "F\n"
warnings.formatwarning = fw
sys.stderr = io.StringIO()
warnings.warn("my format")
captured, sys.stderr = sys.stderr.getvalue(), old_stderr
print(repr(captured))
warnings.formatwarning = 5
sys.stderr = io.StringIO()
t("format 5", lambda: warnings.warn("bad format"))
captured, sys.stderr = sys.stderr.getvalue(), old_stderr
print(repr(captured))
warnings.formatwarning = original_format
sys.stderr = None
warnings.warn("no stderr")
sys.stderr = old_stderr
class Refuses:
    def __init__(self, error):
        self.error = error
    def write(self, s):
        raise self.error("refused")
sys.stderr = Refuses(OSError)
warnings.warn("OSError swallowed")
sys.stderr = Refuses(ValueError)
t("ValueError passed on", lambda: warnings.warn("ValueError"))
sys.stderr = old_stderr
def own(*a, **k):
    print("own", a[0], base(a[2]), a[3:], k)
warnings.showwarning = own
warnings.warn("to own")
warnings.showwarning = 5
t("showwarning 5", lambda: warnings.warn("x"))
warnings.showwarning = None
t("showwarning None", lambda: warnings.warn("x"))
warnings.showwarning = shown

# WarningMessage.
m = warnings.WarningMessage(UserWarning("m"), UserWarning, "x.py", 1)
print(str(m))
print(repr(m))
m = warnings.WarningMessage("m", None, "x.py", "1", 5, "ln", "src")
print(str(m))
print(repr(m), m.source, m.file, m._category_name)
print(warnings.WarningMessage._WARNING_DETAILS, sorted(vars(m)))
t("message 1 arg", lambda: warnings.WarningMessage("m"))
t("message 8 args", lambda: warnings.WarningMessage("m", 1, 2, 3, 4, 5, 6, 7))
t("message keywords", lambda: str(warnings.WarningMessage(message="m", category=UserWarning, filename="f", lineno=2)))
t("message category 5", lambda: warnings.WarningMessage("m", 5, "f", 1))
class Sub(warnings.WarningMessage):
    pass
print(repr(Sub("m", UserWarning, "f", 1)))
print(warnings.WarningMessage("a", UserWarning, "f", 1) == warnings.WarningMessage("a", UserWarning, "f", 1))

# catch_warnings.
cw = warnings.catch_warnings(record=True)
print(repr(cw), repr(warnings.catch_warnings()), repr(warnings.catch_warnings(module=warnings)), repr(warnings.catch_warnings(module=sys)))
t("exit first", lambda: cw.__exit__(None, None, None))
print(cw.__enter__())
t("enter twice", lambda: cw.__enter__())
print(cw.__exit__(None, None, None))
t("exit twice", lambda: cw.__exit__(None, None, None))
t("positional", lambda: warnings.catch_warnings(True))
t("bad keyword", lambda: warnings.catch_warnings(foo=1))
t("bad action", lambda: repr(warnings.catch_warnings(action="loud")))
t("bad action entered", lambda: warnings.catch_warnings(action="loud").__enter__())
print(len(warnings.filters))
before = list(warnings.filters)
with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    warnings.warn("one")
    warnings.warn("two", SyntaxWarning)
    warnings.showwarning("shown by hand", UserWarning, "hand.py", 5)
    print(len(caught), [str(w.message) for w in caught], [w.category.__name__ for w in caught])
    w = caught[0]
    print(type(w).__name__, base(w.filename), w.lineno, w.file, w.line, w.source)
    print(warnings.showwarning is original_show)
print(warnings.filters == before, warnings.showwarning is shown)
with warnings.catch_warnings(record=True, action="always", category=RuntimeWarning, lineno=0, append=True) as log:
    print(warnings.filters[-1], len(warnings.filters) - len(before))
    warnings.warn("r", RuntimeWarning)
    warnings.warn("r", RuntimeWarning)
    warnings.warn("u")
    print([str(w.message) for w in log])
with warnings.catch_warnings() as x:
    print(x)
with warnings.catch_warnings(action="ignore"):
    warnings.warn("not shown")
with warnings.catch_warnings(action="error", category=RuntimeWarning):
    t("error inside", lambda: warnings.warn("an error inside", RuntimeWarning))
    t("user inside", lambda: warnings.warn("a user warning inside"))
with warnings.catch_warnings(record=True) as log:
    warnings.simplefilter("always")
    warnings.showwarning = own
    warnings.warn("own while recording")
    print(len(log))
print(warnings.showwarning is shown)
with warnings.catch_warnings(record=True) as outer:
    warnings.simplefilter("always")
    warnings.warn("outer 1")
    with warnings.catch_warnings(record=True) as inner_log:
        warnings.warn("inner")
    warnings.warn("outer 2")
    print([str(w.message) for w in outer], [str(w.message) for w in inner_log])
try:
    with warnings.catch_warnings():
        warnings.simplefilter("ignore")
        raise KeyError("k")
except KeyError as x:
    print("passed through", repr(x), warnings.filters == before)
warnings.warn("after all that")
