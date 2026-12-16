# traceback's frames: a recursion's repeated frames counted, extract_tb and extract_stack with
# limits, walk_tb and walk_stack, StackSummary.extract, from_list, format, format_frame_summary,
# FrameSummary's line, locals and tuple form, format_tb, print_tb, format_stack, print_list. Paths
# are cut to FILE and carets left out.
import io
import os
import re
import traceback

def short(text):
    text = text.replace(os.path.abspath(__file__), "FILE").replace(__file__, "FILE")
    return re.sub(r"^[ |]*[~^][~^ ]*\n", "", text, flags=re.M)

def f(n):
    if n == 0:
        raise ValueError("deep")
    f(n - 1)

for k in (0, 1, 2, 3, 4, 5, 10):
    try:
        f(k)
    except ValueError as e:
        print(k, [short(p) for p in traceback.format_exception(e)[1:-1]])
        print(len(traceback.extract_tb(e.__traceback__)), [short(p) for p in traceback.format_tb(e.__traceback__)][-2:])

def g(n):
    if n == 0:
        return traceback.extract_stack()
    return g(n - 1)

s = g(6)
print([short(p) for p in s.format()[-5:]], len(s), type(s).__name__)

def h(n, m):
    if n == 0:
        raise KeyError(m)
    if n % 2:
        h(n - 1, m)
    else:
        h(n - 1, m)

try:
    h(9, 1)
except KeyError as e:
    print(short("".join(traceback.format_exception(e))), end="")
    print([x.lineno for x in traceback.extract_tb(e.__traceback__, limit=3)])
    print([x.lineno for x in traceback.extract_tb(e.__traceback__, limit=-3)])
    print([x.lineno for x in traceback.extract_tb(e.__traceback__, limit=0)])
    print([(fr.f_code.co_name, n) for fr, n in traceback.walk_tb(e.__traceback__)][:3])
    out = io.StringIO()
    traceback.print_tb(e.__traceback__, limit=2, file=out)
    print(short(out.getvalue()), end="")
    ss = traceback.StackSummary.extract(traceback.walk_tb(e.__traceback__))
    print([(x.name, x.lineno, x.line) for x in ss][:3])
    print([(x.name, x.lineno) for x in traceback.StackSummary.extract(traceback.walk_tb(e.__traceback__), limit=2)])
    print([(x.name, x.lineno) for x in traceback.StackSummary.extract(traceback.walk_tb(e.__traceback__), limit=-2)])
    print([(x.name, repr(x.line)) for x in traceback.StackSummary.extract(traceback.walk_tb(e.__traceback__), lookup_lines=False)][:2])
    print(short(traceback.format_exc(limit=2)), end="")
    print(short(traceback.format_exc(limit=-2)), end="")

fs = traceback.FrameSummary("x.py", 10, "func", line="  pass  ")
print(repr(fs.line), list(fs), fs.lineno, fs.end_lineno, fs.colno, fs.locals, len(fs), fs[2], repr(fs))
print(fs == ("x.py", 10, "func", "pass"), fs == traceback.FrameSummary("x.py", 10, "func", line="pass"), fs == 5)
fs2 = traceback.FrameSummary("x.py", 10, "func", lookup_line=False)
print(repr(fs2.line), list(fs2))
print(traceback.StackSummary.from_list([fs2, ("a", 1, "b", "c")]).format())
ss = traceback.StackSummary.from_list([("a", 1, "b", "c")])
print(ss.format_frame_summary(ss[0]), type(ss).__mro__[1:])
fs3 = traceback.FrameSummary("x.py", 10, "func", line="pass", locals={"a": 1, "b": "x"})
print(fs3.locals, traceback.StackSummary.from_list([fs3]).format())
print(traceback.format_list([("a.py", 3, "f", "x = 1"), ("b.py", 9, "g", ""), ("c.py", 1, "h", None)]))
same = [("a.py", 3, "f", "x = 1")] * 6 + [("a.py", 4, "f", "y")]
print(traceback.format_list(same))
out = io.StringIO()
traceback.print_list(same[:2], file=out)
print(repr(out.getvalue()))

def w():
    return [(fr.f_code.co_name, n > 0) for fr, n in traceback.walk_stack(None)]
def w2():
    return w()
print(w2()[:3])
def w3():
    return traceback.StackSummary.extract(traceback.walk_stack(None))
print([(x.name, x.line) for x in w3()][:2])
def where():
    return traceback.format_stack(limit=2)
print([short(p) for p in where()])
def where2():
    return traceback.extract_stack(limit=1)
print([(x.name, x.line) for x in where2()])
