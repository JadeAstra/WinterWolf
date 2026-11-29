# warnings: the default filters, each action, the registry that keeps a warning from coming twice,
# stacklevel, catch_warnings (recording, its own filters, put back after), showwarning and
# formatwarning replaced, warn_explicit, and the errors in CPython's words. Warnings go to stdout
# here, their files named without their folders, so that what CPython and Snippy print compare.
import io
import os
import sys
import warnings

def shown(message, category, filename, lineno, file=None, line=None):
    print(f"  shown: {os.path.basename(filename)}:{lineno}: {category.__name__}: {message}")
original_show = warnings.showwarning
warnings.showwarning = shown

print(warnings.filters)
print(warnings.defaultaction, warnings.onceregistry)

# "default": once per place; a DeprecationWarning shown from __main__, others' ignored.
warnings.warn("twice")
for i in range(3):
    warnings.warn("in a loop", RuntimeWarning)
warnings.warn(DeprecationWarning("old"))
warnings.warn("pending", PendingDeprecationWarning)
warnings.warn("plain")
warnings.warn("plain")

# stacklevel: the caller's place, two up, or past the stack.
def helper():
    warnings.warn("from the caller", stacklevel=2)
def deeper():
    helper()
helper()
deeper()
def far():
    warnings.warn("far", stacklevel=50)
far()

# The actions.
for action in ["always", "once", "module", "ignore", "default", "all"]:
    warnings.resetwarnings()
    warnings.simplefilter(action)
    print(action)
    for i in range(2):
        warnings.warn(f"{action} a")
    warnings.warn(f"{action} a")
warnings.simplefilter("error")
try:
    warnings.warn("as an error", FutureWarning)
except FutureWarning as e:
    print("raised", type(e).__name__, e)
try:
    warnings.warn(ValueError, UserWarning)
except UserWarning as e:
    print("raised", repr(e.args[0]))

# filterwarnings: by message (start, any case), by category, by module, by line, appended.
warnings.resetwarnings()
warnings.filterwarnings("ignore", message="noisy")
warnings.filterwarnings("error", category=ResourceWarning)
warnings.filterwarnings("always", module="__main__")
warnings.filterwarnings("ignore", lineno=9999, append=True)
print([(f[0], f[1] and f[1].pattern, f[2].__name__, f[3] and f[3].pattern, f[4]) for f in warnings.filters])
warnings.warn("NOISY message")
warnings.warn("quiet message")
warnings.warn("quiet message")
try:
    warnings.warn("leak", ResourceWarning)
except ResourceWarning as e:
    print("raised", e)
warnings.simplefilter("always")
warnings.simplefilter("always")          # the same one again: moved to the front, not added
print(len(warnings.filters), warnings.filters[0])

# catch_warnings: recorded, with its own filter, and the filters put back after.
before = list(warnings.filters)
with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    warnings.warn("one")
    warnings.warn("two", SyntaxWarning)
    print(len(caught), [str(w.message) for w in caught], [w.category.__name__ for w in caught])
    w = caught[0]
    print(type(w).__name__, os.path.basename(w.filename), w.lineno, w.file, w.line, w.source)
print(warnings.filters == before, warnings.showwarning is shown)
with warnings.catch_warnings(action="ignore"):
    warnings.warn("not shown")
with warnings.catch_warnings(record=True, action="error", category=UserWarning) as log:
    try:
        warnings.warn("an error inside")
    except UserWarning as e:
        print("raised", e, log)
cw = warnings.catch_warnings(record=True)
print(repr(cw), repr(warnings.catch_warnings()))
try:
    cw.__exit__(None, None, None)
except RuntimeError as e:
    print("RuntimeError", e)
cw.__enter__()
try:
    cw.__enter__()
except RuntimeError as e:
    print("RuntimeError", e)
cw.__exit__(None, None, None)

# The standard showwarning and formatwarning: a file, its line from the source, a line given.
warnings.showwarning = original_show
out = io.StringIO()
warnings.showwarning("shown to a file", UserWarning, "somewhere.py", 12, out)
print(repr(out.getvalue()))
print(repr(warnings.formatwarning("formatted", UserWarning, "f.py", 3, "  a line  ")))
print(repr(warnings.formatwarning("no line", RuntimeWarning, "nowhere.py", 1)))
here = warnings.formatwarning("this line", UserWarning, __file__, 3)
print(here.replace(__file__, "<file>"))
# A formatwarning of the program's own, used by the standard showwarning.
warnings.formatwarning = lambda m, c, f, l, line=None: f"[{c.__name__}] {m}\n"
old_stderr = sys.stderr
sys.stderr = io.StringIO()
warnings.simplefilter("always")
warnings.warn("with my format")
captured, sys.stderr = sys.stderr.getvalue(), old_stderr
print(repr(captured))

# warn_explicit: the place given, a registry of the program's own.
warnings.showwarning = shown
registry = {}
warnings.simplefilter("default")
warnings.warn_explicit("explicit", UserWarning, "made_up.py", 42, registry=registry)
warnings.warn_explicit("explicit", UserWarning, "made_up.py", 42, registry=registry)
print(sorted(k for k in registry if k != "version"))
warnings.warn_explicit(UserWarning("an instance"), None, "made_up.py", 7)

# WarningMessage.
m = warnings.WarningMessage(UserWarning("m"), UserWarning, "x.py", 1)
print(str(m))
print(repr(m)[:30], m._WARNING_DETAILS)

# Errors.
def t(f):
    try:
        f()
    except Exception as e:
        print(type(e).__name__ + ":", e)
t(lambda: warnings.warn("x", int))
t(lambda: warnings.warn("x", "UserWarning"))
t(lambda: warnings.simplefilter("loud"))
t(lambda: warnings.filterwarnings("ignore", message=5))
t(lambda: warnings.filterwarnings("ignore", category=int))
t(lambda: warnings.filterwarnings("ignore", module=1))
t(lambda: warnings.simplefilter("ignore", lineno=-1))
t(lambda: warnings.simplefilter("ignore", lineno="1"))
t(lambda: warnings.warn("x", skip_file_prefixes=["a"]))
t(lambda: warnings.warn())
warnings.showwarning = 5
t(lambda: warnings.warn("x"))
