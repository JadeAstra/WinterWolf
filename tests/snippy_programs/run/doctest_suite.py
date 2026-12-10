# doctest with unittest, and testfile, checked against CPython: DocTestSuite and DocFileSuite (their
# cases' names, descriptions and failure messages, setUp and tearDown, globs and extraglobs, option
# flags and set_unittest_reportflags, skipped and empty tests); DocTestCase made by hand; testfile
# relative to this program and by a path of its own, with its options.
import doctest
import io
import os
import sys
import unittest


def clean(text):
    lines = text.replace(__file__, "FILE").replace(path, "PATH").replace(here + os.sep, "HERE/").split("\n")
    return "\n".join(line for line in lines if not (line.strip() and set(line.strip()) <= set("~^")))


here = os.path.dirname(os.path.abspath(__file__))
path = os.path.join(here, "dfs.txt.tmp")


class Cleaning:
    encoding = "utf-8"

    def __init__(self, real):
        self.real = real

    def write(self, s):
        return self.real.write(clean(s))

    def flush(self):
        self.real.flush()


sys.stdout = Cleaning(sys.stdout)


def bad():
    """
    >>> 1 + 1
    3
    >>> print('a\\nb\\nc')
    a
    B
    c
    """


def boom():
    """
    >>> boom()
    """
    raise KeyError("k")


def ell():
    """
    >>> print('a\\nb\\nc\\nd')
    a
    ...
    x
    """


def nm():
    """
    >>> print(__name__, sorted(k for k in globals() if k in ('bad', 'extra', 'g', 'h', 'nm')))
    x
    """


class K:
    """>>> K.v
    1
    """
    v = 1

    def skipped(self):
        """>>> 1 # doctest: +SKIP
        2
        """

    def good(self):
        """>>> K().v + 1
        2
        """


__test__ = {"empty": "no examples here"}


def results(suite):
    res = unittest.TestResult()
    suite.run(res)
    print(res.testsRun, len(res.failures), len(res.errors), [(str(t), r) for t, r in res.skipped])
    for t, tb in res.failures + res.errors:
        print("====", t)
        print(clean(tb))
    return res


print("== DocTestSuite")
suite = doctest.DocTestSuite()
print(suite.countTestCases(), type(suite).__name__, isinstance(suite, unittest.TestSuite))
for t in suite:
    print(type(t).__name__, isinstance(t, unittest.TestCase), t.id(), str(t), repr(t), t.shortDescription(), t.countTestCases())
results(suite)
print(suite.countTestCases())
print("== optionflags")
results(doctest.DocTestSuite(optionflags=doctest.ELLIPSIS | doctest.REPORT_UDIFF))
print(doctest.set_unittest_reportflags(doctest.REPORT_NDIFF))
results(doctest.DocTestSuite(optionflags=doctest.ELLIPSIS))
results(doctest.DocTestSuite(optionflags=doctest.ELLIPSIS | doctest.REPORT_CDIFF))
print(doctest.set_unittest_reportflags(0))
try:
    doctest.set_unittest_reportflags(doctest.ELLIPSIS)
except ValueError as e:
    print("ValueError", e.args)
print(doctest.set_unittest_reportflags(doctest.REPORT_ONLY_FIRST_FAILURE))
results(doctest.DocTestSuite())
doctest.set_unittest_reportflags(0)
print("== setUp, tearDown, globs")


def setUp(t):
    print("setUp", type(t).__name__, t.name, sorted(k for k in t.globs if k in ("g", "h", "extra", "bad")))
    t.globs["extra"] = 5


def tearDown(t):
    print("tearDown", t.name, sorted(k for k in t.globs if k in ("g", "h", "extra")))


results(doctest.DocTestSuite(sys.modules[__name__], setUp=setUp, tearDown=tearDown, globs={"g": 1}, extraglobs={"h": 2}))
results(doctest.DocTestSuite("__main__", extraglobs={"h": 2}))
finder = doctest.DocTestFinder(exclude_empty=False)
s = doctest.DocTestSuite(test_finder=finder)
print(s.countTestCases(), [str(t) for t in s])
print("== empty and odd modules")
import _dt_empty
import _dt_helper
s = doctest.DocTestSuite(_dt_empty)
print(s.countTestCases())
results(s)
s = doctest.DocTestSuite(_dt_helper)
print([(str(t), t.id()) for t in s])
results(s)
s = doctest.DocTestSuite("_dt_helper", optionflags=doctest.REPORT_NDIFF)
results(s)
try:
    doctest.DocTestSuite(42)
except TypeError as e:
    print("TypeError:", e)

print("== DocTestCase by hand")
p = doctest.DocTestParser()
for name, filename, lineno, text in [("hand", None, None, ">>> 1\n2\n"), ("a.b.c", "file.py", 5, ">>> 1\n2\n"), ("x.y", "f.py", 0, ">>> raise KeyError('z')\n"),
                                     ("ok", None, 0, ">>> q = 5\n>>> q\n5\n"), ("empty", "file.py", 5, ""),
                                     ("some", "file.py", 5, ">>> 1 # doctest: +SKIP\n>>> 2\n2\n"), ("all", "file.py", 5, ">>> 1 # doctest: +SKIP\n>>> 2 # doctest: +SKIP\n")]:
    t = p.get_doctest(text, {"q": 1}, name, filename, lineno)
    c = doctest.DocTestCase(t)
    print(c.id(), "|", str(c), "|", repr(c), "|", c.shortDescription(), c.countTestCases())
    results(unittest.TestSuite([c]))
    print(sorted(k for k in t.globs if k != "__builtins__"), t.globs.get("q"))
t = p.get_doctest(">>> 1\n2\n", {}, "eq", "file.py", 5)
print(doctest.DocTestCase(t) == doctest.DocTestCase(t), doctest.DocTestCase(t) != doctest.DocTestCase(t), hash(doctest.DocTestCase(t)) == hash(doctest.DocTestCase(t)))
print(doctest.DocTestCase(t) == doctest.DocTestCase(t, optionflags=doctest.ELLIPSIS), doctest.DocTestCase(t) == 5)
c = doctest.DocTestCase(p.get_doctest(">>> print('a\\nb\\nc\\nd')\na\nb\nc\nX\n", {}, "flags", None, 0), optionflags=doctest.REPORT_NDIFF)
results(unittest.TestSuite([c]))
c = doctest.DocTestCase(p.get_doctest(">>> 1\n2\n", {}, "fmt", "f.py", 2))
print(c.format_failure("WHAT"))


class Lower(doctest.OutputChecker):
    def check_output(self, want, got, optionflags):
        return want.lower() == got.lower()


c = doctest.DocTestCase(p.get_doctest(">>> 'A'\n'a'\n", {}, "chk", None, 0), checker=Lower())
results(unittest.TestSuite([c]))
buf = io.StringIO()
unittest.TextTestRunner(stream=buf, verbosity=2).run(doctest.DocTestSuite())
lines = buf.getvalue().split("\n")
print(clean("\n".join(line for line in lines if not line.startswith("Ran "))))

print("== DocFileSuite")
path = os.path.join(here, "dfs.txt.tmp")
with open(path, "w") as f:
    f.write("A file.\n\n>>> 1 + 1\n2\n>>> 2 + 2\n5\n>>> __file__ == FULL\nTrue\n>>> sorted(k for k in globals() if not k.startswith('__b'))\n[]\n")
s = doctest.DocFileSuite("dfs.txt.tmp", globs={"FULL": path})
for t in s:
    print(type(t).__name__, t.id(), clean(str(t)), clean(repr(t)), t.shortDescription())
results(s)
s = doctest.DocFileSuite(path, module_relative=False, globs={"FULL": path}, optionflags=doctest.REPORT_NDIFF)
results(s)
s = doctest.DocFileSuite("dfs.txt.tmp", "dfs.txt.tmp", globs={"FULL": path}, setUp=setUp, tearDown=tearDown)
print(s.countTestCases())
results(s)
for args, kw in [(("missing.tmp",), {}), ((path,), {"package": "x", "module_relative": False}), (("/abs/x.txt",), {})]:
    try:
        doctest.DocFileSuite(*args, **kw)
    except (ValueError, OSError) as e:
        print(type(e).__name__, clean(str(e)) if isinstance(e, ValueError) else "")

print("== testfile")
with open(path, "w", encoding="utf-8") as fh:
    fh.write("Words. é\n\n>>> a\n1\n>>> 'é'\n'é'\n>>> b\n3\n>>> __name__\n'__main__'\n")
print(doctest.testfile("dfs.txt.tmp", extraglobs={"a": 1, "b": 2}))
print(doctest.testfile("dfs.txt.tmp", globs={"a": 1, "b": 3}, verbose=True))
print(doctest.testfile("dfs.txt.tmp", globs={"a": 1, "b": 3, "__name__": "x"}, report=False, name="other"))
try:
    doctest.testfile("dfs.txt.tmp", globs={"a": 1, "b": 2}, raise_on_error=True)
except doctest.DocTestFailure as e:
    print("DocTestFailure", clean(str(e)), repr(e.got))
print(doctest.testfile(path, module_relative=False, globs={"a": 1, "b": 2}, optionflags=doctest.REPORT_NDIFF))
for args, kw in [((path,), {"module_relative": False, "package": "x"}), (("/abs/x.txt",), {}), (("nonexistent.txt.tmp",), {})]:
    try:
        doctest.testfile(*args, **kw)
    except (ValueError, OSError) as e:
        print(type(e).__name__, clean(str(e)) if isinstance(e, ValueError) else "")


class P(doctest.DocTestParser):
    def get_doctest(self, string, globs, name, filename, lineno):
        print("P.get_doctest", name, lineno, string[:6])
        return super().get_doctest(string, globs, name, filename, lineno)


print(doctest.testfile("dfs.txt.tmp", globs={"a": 1, "b": 3}, parser=P()))
print(type(doctest.master).__name__, doctest.master.tries, doctest.master.failures)
with open(path, "w", encoding="latin-1") as fh:
    fh.write(">>> 'é'\n'é'\n")
print(doctest.testfile("dfs.txt.tmp", encoding="latin-1"))
with open(path, "w", newline="") as fh:
    fh.write(">>> 1\r\n1\r\n>>> 2\r\n3\r\n")
print(doctest.testfile("dfs.txt.tmp"))
os.remove(path)
# gc stress: leave out (each doctest example is compiled afresh as it runs)
