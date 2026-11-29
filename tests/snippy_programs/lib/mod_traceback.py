# traceback: format_exc, print_exc, format_exception(_only), print_exception, extract_tb,
# format_tb, walk_tb, extract_stack, format_list, FrameSummary, StackSummary,
# TracebackException, and a traceback's tb_lineno and tb_next. Paths are cut to the file's
# last name, as each machine has its own; the carets CPython 3.13 on draws under part of a line
# are left out (Snippy keeps no column ranges for them).
import io
import os
import re
import sys
import traceback

def short(text):
    text = text.replace(os.path.abspath(__file__), "FILE").replace(__file__, "FILE")
    return re.sub(r"^ *[~^][~^ ]*\n", "", text, flags=re.M)

def inner(x):
    raise ValueError("bad value %d" % x)

def outer(x):
    inner(x + 1)

try:
    outer(1)
except ValueError:
    print(short(traceback.format_exc()), end="")

try:
    outer(2)
except ValueError as e:
    parts = traceback.format_exception(e)
    print(len(parts), [short(p) for p in parts])
    print(traceback.format_exception_only(e))
    print(traceback.format_exception_only(type(e), e))
    tb = e.__traceback__
    lines = []
    while tb is not None:
        lines.append(tb.tb_lineno)
        tb = tb.tb_next
    print(lines)
    summary = traceback.extract_tb(e.__traceback__)
    print(type(summary).__name__, len(summary))
    for fs in summary:
        print(os.path.basename(fs.filename), fs.lineno, fs.name, repr(fs.line))
    name, line, func, text = summary[-1]
    print(line, func, text)
    print([short(s) for s in traceback.format_tb(e.__traceback__)])
    print([short(s) for s in traceback.format_tb(e.__traceback__, limit=1)])
    print([(f.f_code.co_name, n) for f, n in traceback.walk_tb(e.__traceback__)])
    out = io.StringIO()
    traceback.print_exception(e, file=out)
    print(short(out.getvalue()), end="")
    out = io.StringIO()
    traceback.print_tb(e.__traceback__, file=out)
    print(short(out.getvalue()), end="")

# Chained: the cause, or the context, first; or not, with chain=False.
def chained():
    try:
        {}["missing"]
    except KeyError as k:
        raise RuntimeError("lookup failed") from k

try:
    chained()
except RuntimeError as e:
    print(short("".join(traceback.format_exception(e))), end="")
    print(short("".join(traceback.format_exception(e, chain=False))), end="")

def during():
    try:
        1 / 0
    except ZeroDivisionError:
        raise TypeError("while handling")

try:
    during()
except TypeError as e:
    print(short("".join(traceback.format_exception(e))), end="")

# Notes, and print_exc to a file.
try:
    e = ValueError("noted")
    e.add_note("first note")
    e.add_note("second note")
    raise e
except ValueError:
    out = io.StringIO()
    traceback.print_exc(file=out)
    print(short(out.getvalue()), end="")

# No exception being handled.
print(repr(traceback.format_exc()))

# The stack where it is asked for.
def where():
    return traceback.extract_stack()

stack = where()
print([(f.name, f.lineno) for f in stack][-2:])
print([short(s) for s in traceback.format_list([("a.py", 3, "f", "x = 1"), ("b.py", 9, "g", "")])])

# TracebackException.
try:
    outer(5)
except ValueError as e:
    te = traceback.TracebackException.from_exception(e)
    print(te.exc_type_str, str(te), len(te.stack))
    print(list(te.format_exception_only()))
    print(short("".join(te.format())), end="")
    print(te.stack[0].name, te.stack[-1].lineno)

fs = traceback.FrameSummary("x.py", 10, "func", line="pass")
print(fs, list(fs), fs == ("x.py", 10, "func", "pass"))
ss = traceback.StackSummary.from_list([("x.py", 1, "f", "a = 1")])
print(ss.format())
