# doctest's runner, checked against CPython: examples run and compared under each option flag,
# given as arguments and as directives; the failure reports' exact text (Expected and Got, the
# unified, context and ndiff diffs, exceptions raised and wanted); REPORT_ONLY_FIRST_FAILURE and
# FAIL_FAST; skipped examples; verbose output; summarize and merge; runners and checkers made by
# subclassing; DebugRunner's exceptions; the examples' globals.
import doctest
import io
import sys

parser = doctest.DocTestParser()


def clean(text):
    # The lines of carets under a traceback's lines, which Snippy does not draw.
    lines = text.split("\n")
    return "\n".join(line for line in lines if not (line.strip() and set(line.strip()) <= set("~^")))


def run(text, flags=0, verbose=False, name="D", filename=None, lineno=0, globs=None, runner=None):
    got = []
    r = runner if runner is not None else doctest.DocTestRunner(verbose=verbose, optionflags=flags)
    res = r.run(parser.get_doctest(text, globs if globs is not None else {}, name, filename, lineno), out=got.append)
    print(clean("".join(got)), end="")
    print(res)
    return r


print("== diffs")
M = r"""
>>> print('a\nb\nc\nd\ne')
a
B
c
d
E
"""
for f in [doctest.REPORT_UDIFF, doctest.REPORT_CDIFF, doctest.REPORT_NDIFF]:
    run(M, f)
S = r"""
>>> print('a\nb')
a
c
>>> print('abc def')
abd def
>>> print('x\n\ny')
x
<BLANKLINE>
z
>>> print('x\n  \ny\nz')
x
<BLANKLINE>
q
z
>>> print('one')
>>> 1+1
>>> print('a  \nb\nc\nd')
a
b
c
d
e
"""
for f in [0, doctest.REPORT_UDIFF, doctest.REPORT_CDIFF, doctest.REPORT_NDIFF, doctest.REPORT_NDIFF | doctest.DONT_ACCEPT_BLANKLINE,
          doctest.DONT_ACCEPT_BLANKLINE, doctest.REPORT_UDIFF | doctest.REPORT_CDIFF, doctest.REPORT_CDIFF | doctest.REPORT_NDIFF]:
    print("=== flags", f)
    run(S, f, filename="s.txt", lineno=10)
run(">>> print('1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9')  # doctest: +REPORT_UDIFF\n1\n2\nX\n4\n5\n6\n7\nY\n9\n")
run(">>> print('1\\n2\\n3\\n4\\n5\\n6\\n7\\n8\\n9')  # doctest: +REPORT_CDIFF\n1\n2\nX\n4\n5\n6\n7\nY\n9\n")
run(">>> print('abcdefgh\\nxyz')  # doctest: +REPORT_NDIFF\nabcXefgh\nxyz\n")
run(">>> print('a\\nb\\nc') # doctest: +REPORT_UDIFF\na\nb\nd\n>>> print('a\\nb\\nc') # doctest: -REPORT_UDIFF\na\nb\nd\n", doctest.REPORT_UDIFF)

print("== exceptions")
EXC = [
    ">>> raise ValueError('x')\nTraceback (most recent call last):\nValueError: x\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last):\nValueError: y\n",
    ">>> raise ValueError('x')\nTraceback (innermost last):\n  junk\nValueError: x\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last):\n  File stuff\n    more\nValueError: ...\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last):   \n  \nValueError: x\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last): extra\nValueError: x\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last):\n  1 2\n_x: x\nValueError: x\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last):\n  1 2\n  ValueError: x\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last):\n",
    ">>> print(1); raise ValueError('x')\n1\nTraceback (most recent call last):\nValueError: x\n",
    ">>> print(1); raise ValueError('x')\nTraceback (most recent call last):\nValueError: x\n",
    ">>> raise KeyError('a') from None\nTraceback (most recent call last):\nKeyError: 'a'\n",
    ">>> class E(Exception): pass\n>>> raise E('a')\nTraceback (most recent call last):\nE: a\n",
    ">>> class E(Exception): pass\n>>> raise E('a')\nTraceback (most recent call last):\n__main__.E: a\n",
    ">>> e = ValueError('x'); e.add_note('n1'); e.add_note('n2'); raise e\nTraceback (most recent call last):\nValueError: x\nn1\nn2\n",
    ">>> e = ValueError('x'); e.add_note('n1'); raise e\nTraceback (most recent call last):\nValueError: x\n",
    ">>> def f():\n...     raise ValueError('in f')\n>>> f()\n",
    ">>> def g():\n...     return h()\n>>> def h():\n...     raise KeyError('deep')\n>>> g()\nTraceback (most recent call last):\nKeyError: 'shallow'\n",
    ">>> raise ValueError('multi\\nline')\nTraceback (most recent call last):\nValueError: multi\nline\n",
    ">>> raise ValueError('multi\\nline')\nTraceback (most recent call last):\nValueError: multi\nother\n",
    ">>> raise SystemExit(3)\nTraceback (most recent call last):\nSystemExit: 3\n",
    ">>> raise SystemExit(3)\n",
    ">>> raise SyntaxError('m')\nTraceback (most recent call last):\nSyntaxError: m\n",
    ">>> raise SyntaxError()\nTraceback (most recent call last):\nSyntaxError: m\n",
    ">>> raise IndentationError('m', ('f.py', 3, 4, 'abc def'))\nTraceback (most recent call last):\nIndentationError: m\n",
    ">>> 1 +\nTraceback (most recent call last):\nSyntaxError: invalid syntax\n",
    ">>> 1 +\nTraceback (most recent call last):\nSyntaxError: wrong\n",
    ">>> try:\n...     {}['k']\n... except KeyError as k:\n...     raise ValueError('v') from k\nTraceback (most recent call last):\nValueError: v\n",
    ">>> try:\n...     {}['k']\n... except KeyError as k:\n...     raise ValueError('v') from k\nTraceback (most recent call last):\nValueError: w\n",
    ">>> try:\n...     {}['k']\n... except KeyError:\n...     raise ValueError('v')\n",
    ">>> raise ExceptionGroup('g', [ValueError(1)])\nTraceback (most recent call last):\nExceptionGroup: g (1 sub-exception)\n",
    ">>> import json; json.loads('{')\nTraceback (most recent call last):\njson.decoder.JSONDecodeError: Expecting property name enclosed in double quotes: line 1 column 2 (char 1)\n",
]
for text in EXC:
    print("---", repr(text))
    run(text)
print("== IGNORE_EXCEPTION_DETAIL")
IGN = [
    ">>> raise ValueError('a:b')\nTraceback (most recent call last):\nfoo.ValueError: zz\n",
    ">>> raise ValueError('a:b')\nTraceback (most recent call last):\nValueError\n",
    ">>> raise ValueError\nTraceback (most recent call last):\nValueError: x\n",
    ">>> raise ValueError('multi\\nline')\nTraceback (most recent call last):\nValueError: multi\nother\n",
    ">>> raise ValueError('x')\nTraceback (most recent call last):\nTypeError: x\n",
    ">>> import json; json.loads('{')\nTraceback (most recent call last):\nJSONDecodeError: x\n",
    ">>> import json; json.loads('{')\nTraceback (most recent call last):\nother.mod.JSONDecodeError: x\n",
    ">>> raise SyntaxError('m')\nTraceback (most recent call last):\nSyntaxError: q\n",
    ">>> 1 +\nTraceback (most recent call last):\nSyntaxError: wrong\n",
    ">>> raise ValueError('a.b: c')\nTraceback (most recent call last):\nValueError: a.b\n",
    ">>> raise KeyError('k')  # doctest: -IGNORE_EXCEPTION_DETAIL\nTraceback (most recent call last):\nKeyError: 'j'\n",
]
for text in IGN:
    print("---", repr(text))
    run(text, doctest.IGNORE_EXCEPTION_DETAIL)
run(">>> raise ValueError('x')  # doctest: +IGNORE_EXCEPTION_DETAIL\nTraceback (most recent call last):\nValueError: y\n")
run(">>> raise ValueError('x')  # doctest: +ELLIPSIS\nTraceback (most recent call last):\nValueError: ...\n")
run(">>> raise ValueError('xyz')  # doctest: +ELLIPSIS\nTraceback (most recent call last):\nValueError: ...z\n")

print("== output")
run(">>> print('x', end='')\nx\n>>> print('y', end='')\nz\n>>> print('a\\nb', end='')\na\nb\n")
run(">>> 'é'\n'\\xe9'\n>>> print('é')\nX\n>>> print('\\u20ac\\U0001F600')\nY\n>>> print('é')\né\n")
run(">>> None\n>>> 3\n3\n>>> x = 4\n>>> x\n4\n>>> _\n4\n>>> [x, _]\n[4, 4]\n")
run(">>> True\n1\n>>> False\n0\n>>> True # doctest: +DONT_ACCEPT_TRUE_FOR_1\n1\n>>> 1\nTrue\n")
run(">>> print('a\\n\\nb')\na\n<BLANKLINE>\nb\n>>> print('a\\n\\nb') # doctest: +DONT_ACCEPT_BLANKLINE\na\n<BLANKLINE>\nb\n")
run(">>> print('a\\n  \\nb')\na\n<BLANKLINE>  \nb\n>>> print('<BLANKLINE>')\n<BLANKLINE>\n>>> print('')\n<BLANKLINE>\n")
run(">>> print('a  b\\tc\\n d')  # doctest: +NORMALIZE_WHITESPACE\na b c d\n>>> print('ab') # doctest: +NORMALIZE_WHITESPACE\na b\n")
run(">>> print('a\\n\\nb')  # doctest: +NORMALIZE_WHITESPACE\na <BLANKLINE> b\n")
run(">>> print(list(range(20)))  # doctest: +ELLIPSIS, +NORMALIZE_WHITESPACE\n[0,   1, ...,\n 19]\n")
run(">>> print('abc') # doctest: +ELLIPSIS\na...b...c\n>>> print('abc') # doctest: +ELLIPSIS\nab...bc\n>>> print('aXbYc') # doctest:+ELLIPSIS\nX...b...\n")
run(">>> for i in range(3):\n...     print(i)\n0\n1\n2\n>>> if True:\n...     'yes'\n'yes'\n")
run(">>> import sys\n>>> sys.stdout.write('w\\n')\nw\n2\n>>> print('s', file=sys.stdout)\ns\n")
run(">>> x = 1\n>>> x\n1\n>>> y\n", globs={"y": 5})
run(">>> 1; 2\n1\n2\n>>> class C:\n...     def __repr__(self): return 'C!'\n>>> C()\nC!\n")

print("== REPORT_ONLY_FIRST_FAILURE, FAIL_FAST, SKIP")
run(">>> raise KeyError(1)\n>>> 2\n2\n>>> 3\n4\n", doctest.REPORT_ONLY_FIRST_FAILURE)
run(">>> 1\n2\n>>> raise KeyError(1)\n>>> 3\n4\n>>> 5\n5\n", doctest.REPORT_ONLY_FIRST_FAILURE, verbose=True)
run(">>> 1\n2\n>>> 3 # doctest: +REPORT_ONLY_FIRST_FAILURE\n4\n>>> 5\n6\n>>> 7\n8\n")
run(">>> 1 # doctest: +REPORT_ONLY_FIRST_FAILURE\n2\n>>> 3 # doctest: -REPORT_ONLY_FIRST_FAILURE\n4\n>>> 5\n6\n")
run(">>> 1 # doctest: +REPORT_ONLY_FIRST_FAILURE\n1\n>>> 3\n4\n>>> 5\n6\n")
run(">>> 1 # doctest: +REPORT_ONLY_FIRST_FAILURE\n2\n>>> 3 # doctest: +SKIP\n4\n>>> 5\n6\n")
run(">>> 1 # doctest: +FAIL_FAST\n2\n>>> 3\n4\n")
run(">>> 1\n2\n>>> 3 # doctest: +FAIL_FAST\n4\n>>> 5\n6\n")
run(">>> 1\n1\n>>> 3 # doctest: +FAIL_FAST\n3\n>>> 5\n6\n>>> 7\n8\n")
run(">>> 1\n2\n>>> 3\n4\n", doctest.FAIL_FAST | doctest.REPORT_ONLY_FIRST_FAILURE)
run(">>> 1\n2\n>>> 3 # doctest: -FAIL_FAST\n4\n>>> 5\n6\n", doctest.FAIL_FAST)
run(">>> 1\n1\n>>> 3 # doctest: -FAIL_FAST\n4\n>>> 5\n6\n>>> 7\n8\n", doctest.FAIL_FAST)
run(">>> 1 # doctest: +SKIP\n2\n>>> 3\n3\n>>> raise ValueError # doctest: +SKIP\n", verbose=True)
run(">>> 1\n2\n>>> 3\n4\n", doctest.SKIP)
run(">>> 1 # doctest: -SKIP\n2\n>>> 3\n4\n", doctest.SKIP, verbose=True)
run(">>> 1 # doctest: +SKIP, +FAIL_FAST\n2\n>>> 3\n4\n")

print("== verbose")
T = """
>>> 1
1
>>> print('a')  # doctest: +SKIP
b
>>> 2
3
>>> x = 5
>>> raise ValueError('q')
>>> for i in range(2):
...     i
0
1
"""
r = run(T, verbose=True, name="T", filename="t.txt", lineno=0)
print(r.tries, r.failures, r.skips, r.optionflags, r.original_optionflags)
print("--summ v")
print(r.summarize())
print("--summ nv")
print(r.summarize(verbose=False))
r2 = doctest.DocTestRunner(verbose=False, optionflags=doctest.ELLIPSIS)
run(">>> 1\n1\n", runner=r2, name="A")
run("no examples", runner=r2, name="B")
run(">>> 1\n1\n>>> 2 # doctest: +SKIP\n", runner=r2, name="C")
run(">>> 1\n1\n>>> 2 # doctest: +SKIP\n", runner=r2, name="C")
run(">>> 'abc'\n'a...'\n", runner=r2, name="Ell")
print(r2.optionflags, r2.original_optionflags)
print(r2.summarize(True))
print(r2.summarize(False))
print(r2.summarize())
r3 = doctest.DocTestRunner(verbose=False)
run(">>> 1 # doctest: +SKIP\n1\n", runner=r3, name="S")
print(r3.summarize(True))
r.merge(r2)
print(r.summarize(True))
r4 = doctest.DocTestRunner(verbose=False)
print(r4.summarize(True))
print(r4.summarize(False))
r5 = doctest.DocTestRunner(verbose=False)
run(">>> 1\n2\n", runner=r5, name="one")
run(">>> 1\n2\n>>> 1\n2\n", runner=r5, name="two")
run(">>> 1\n1\n", runner=r5, name="three")
run("", runner=r5, name="four")
run("", runner=r5, name="five")
print(r5.summarize(True))
saved_argv = sys.argv
sys.argv = ["prog", "-v"]
rv = doctest.DocTestRunner()
sys.argv = saved_argv
run(">>> 1\n1\n", runner=rv)
run(">>> 1\n1\n", runner=doctest.DocTestRunner())

print("== out and sys.stdout")
saved = sys.stdout
sys.stdout = buf = io.StringIO()
res = doctest.DocTestRunner(verbose=False).run(parser.get_doctest(">>> 1\n2\n>>> print('p')\np\n", {}, "W", None, 0))
back = sys.stdout is buf
sys.stdout = saved
print(back, res)
print(buf.getvalue(), end="")
print(sys.stdout is saved, sys.displayhook is sys.__displayhook__)


def hook(v):
    print("hook", v)


sys.displayhook = hook
run(">>> 5\n5\n")
print(sys.displayhook is hook)
sys.displayhook = sys.__displayhook__

print("== subclasses")


class Quiet(doctest.DocTestRunner):
    def report_failure(self, out, test, example, got):
        out("FAILED %r: wanted %r, got %r\n" % (example.source, example.want, got))

    def report_success(self, out, test, example, got):
        out("passed %r %r\n" % (example.source, got))

    def report_start(self, out, test, example):
        out("start %r %s\n" % (example.source, test.name))

    def report_unexpected_exception(self, out, test, example, exc_info):
        out("boom %r %s %s\n" % (example.source, exc_info[0].__name__, exc_info[1]))


run(">>> 1\n2\n>>> 3\n3\n>>> raise KeyError('k')\n>>> print('x')\n", runner=Quiet(verbose=False))


class Lenient(doctest.OutputChecker):
    def check_output(self, want, got, optionflags):
        print("check", repr(want), repr(got), optionflags)
        return want.strip().lower() == got.strip().lower()

    def output_difference(self, example, got, optionflags):
        return "DIFF %r %r\n" % (example.want, got)


run(">>> 'ABC'\n'abc'\n>>> 1 # doctest: +ELLIPSIS\n2\n>>> raise KeyError('K')\nTraceback (most recent call last):\nkeyerror: 'k'\n",
    runner=doctest.DocTestRunner(checker=Lenient(), verbose=False))

print("== DebugRunner")
dr = doctest.DebugRunner(verbose=False)
t = parser.get_doctest(">>> x = 1\n>>> x\n2\n>>> y = 3\n", {"a": 1}, "DR", "f.txt", 3)
try:
    dr.run(t)
except doctest.DocTestFailure as e:
    print(type(e).__name__, repr(e.example.source), repr(e.got), e.test.name, str(e), sorted(k for k in t.globs if k != "__builtins__"))
    print(e.args[0] is t, e.args[1] is e.example, e.args[2])
t = parser.get_doctest(">>> x = 1\n>>> raise KeyError('dr')\n", {}, "DR2", "f.txt", 3)
try:
    dr.run(t)
except doctest.UnexpectedException as e:
    print(type(e).__name__, e.exc_info[0].__name__, e.exc_info[1], type(e.exc_info[2]).__name__, str(e), sorted(k for k in t.globs if k != "__builtins__"))
t = parser.get_doctest(">>> x = 1\n>>> x\n1\n", {}, "DR3", "f.txt", 3)
print(dr.run(t), t.globs)
t = parser.get_doctest(">>> x = 1\n>>> x\n1\n", {}, "DR3", "f.txt", 3)
print(dr.run(t, clear_globs=False), sorted(k for k in t.globs if k != "__builtins__"))
dr2 = doctest.DebugRunner(verbose=True)
got = []
t = parser.get_doctest(">>> x = 1\n>>> x\n2\n", {}, "DR4", None, 0)
try:
    dr2.run(t, out=got.append)
except doctest.DocTestFailure as e:
    print("".join(got), repr(e.got))
print(dr2.tries, dr2.failures, dr.tries, dr.failures, sys.stdout is saved)
t = parser.get_doctest(">>> raise ValueError('ok')\nTraceback (most recent call last):\nValueError: ok\n", {}, "DR5", None, 0)
print(dr.run(t))
f = doctest.DocTestFailure(t, t.examples[0], "got")
print(str(f), f.got, f.test is t)
u = doctest.UnexpectedException(t, t.examples[0], (1, 2, 3))
print(str(u), u.exc_info)

print("== globs")
t = parser.get_doctest(">>> z = 5\n", {"a": 1}, "G", None, 0)
doctest.DocTestRunner(verbose=False).run(t, clear_globs=False)
print(sorted(k for k in t.globs if k != "__builtins__"))
doctest.DocTestRunner(verbose=False).run(t)
print(t.globs)
g = {"n": 0}
t = parser.get_doctest(">>> n += 1\n>>> n\n1\n", g, "G2", None, 0)
doctest.DocTestRunner(verbose=False).run(t)
print(g)
t = parser.get_doctest(">>> 7\n7\n", {}, "U", None, 0)
doctest.DocTestRunner(verbose=False).run(t)
import builtins
print(builtins._ if hasattr(builtins, "_") else "no _")
print(sys.stdout is saved)
print("== NameError suggestions")
run(">>> value = 1\n>>> valeu\n>>> math.pi\n>>> lenn([])\n>>> zzzzzz\n>>> def f():\n...     return valeuu\n>>> f()\n"
    ">>> import sys as sy\n>>> sys\n>>> x = undefined_name_long\n>>> _value\n>>> Value\n>>> valeu # doctest: +ELLIPSIS\nTraceback (most recent call last):\nNameError: ...valeu...\n")
# gc stress: leave out (each doctest example is compiled afresh as it runs; the collector learns nothing more from these)
