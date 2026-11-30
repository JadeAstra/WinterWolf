"""doctest's classes used directly: the parser, the finder, runners, the checker."""
import doctest
import io
import os
import sys

TEXT = """
Some words.

    >>> x = 1
    >>> x + 1
    2
    >>> print('a\\nb')    # doctest: +NORMALIZE_WHITESPACE, +ELLIPSIS
    a ...
    >>> for i in range(2):
    ...     print(i)
    0
    1
    >>> # only a comment
    >>> raise ValueError('v')
    Traceback (most recent call last):
      File "x", line 1
    ValueError: v

More words.
"""

parser = doctest.DocTestParser()
parts = parser.parse(TEXT, "TEXT")
print(len(parts), [type(p).__name__ for p in parts])
for e in parser.get_examples(TEXT):
    print(repr(e.source), repr(e.want), repr(e.exc_msg), e.lineno, e.indent, sorted(e.options.items()))

test = parser.get_doctest(TEXT, {"y": 2}, "TEXT", "text.txt", 10)
print(test)
print(test.name, test.filename, test.lineno, len(test.examples), test.globs)
print(doctest.Example("1", "1") == doctest.Example("1\n", "1\n"), doctest.Example("1", "") == doctest.Example("1", "x"))


def clean(text):
    return text.replace(__file__, "FILE")


# A runner of one test, its output to a list.
got = []
runner = doctest.DocTestRunner(verbose=False)
r = runner.run(parser.get_doctest(TEXT, {}, "TEXT", None, 0), out=got.append)
print(r, runner.tries, runner.failures, runner.skips)
print("".join(got) == "")

BAD = """
>>> 1 + 1
3
>>> print('x')
>>> 'é'
'e'
"""
got = []
runner = doctest.DocTestRunner(verbose=False)
r = runner.run(parser.get_doctest(BAD, {}, "BAD", None, 0), out=got.append)
print(r)
print("".join(got), end="")
print(runner.summarize(verbose=True))


# A runner that reports in its own words.
class Quiet(doctest.DocTestRunner):
    def report_failure(self, out, test, example, got):
        out("FAILED %r: wanted %r, got %r\n" % (example.source, example.want, got))

    def report_success(self, out, test, example, got):
        out("passed %r\n" % example.source)


got = []
q = Quiet(verbose=False)
q.run(parser.get_doctest(BAD, {}, "BAD", None, 0), out=got.append)
print("".join(got), end="")


# A checker with its own idea of equal.
class Lenient(doctest.OutputChecker):
    def check_output(self, want, got, optionflags):
        return want.strip().lower() == got.strip().lower()


got = []
lenient = doctest.DocTestRunner(checker=Lenient(), verbose=False)
print(lenient.run(parser.get_doctest(">>> 'ABC'\n'abc'\n", {}, "L", None, 0), out=got.append), got)

# The checker's flags.
c = doctest.OutputChecker()
print(c.check_output("1\n", "True\n", 0), c.check_output("1\n", "True\n", doctest.DONT_ACCEPT_TRUE_FOR_1))
print(c.check_output("a\n<BLANKLINE>\nb\n", "a\n\nb\n", 0), c.check_output("a\n<BLANKLINE>\nb\n", "a\n\nb\n", doctest.DONT_ACCEPT_BLANKLINE))
print(c.check_output("a b\n", "a   \n  b\n", doctest.NORMALIZE_WHITESPACE), c.check_output("a...z\n", "abcz\n", doctest.ELLIPSIS))
print(c.check_output("aa...aa\n", "aaa\n", doctest.ELLIPSIS), c.check_output("...\n", "anything\n", doctest.ELLIPSIS))
print(c.check_output("'\\xe9'\n", "'\xe9'\n", 0), c.check_output("x\n", "x  \n", 0))
ex = doctest.Example("f()", "a\n\nb\n")
print(c.output_difference(ex, "a\n   \nc\n", 0), end="")
print(c.output_difference(doctest.Example("f()", ""), "", 0), end="")

# A finder on one function, and its line numbers.


def documented(n):
    """Twice n.

    >>> documented(4)
    8
    """
    return n * 2


finder = doctest.DocTestFinder()
for t in finder.find(documented):
    print(t.name, t.lineno, clean(t.filename), [e.source for e in t.examples])
for t in doctest.DocTestFinder(exclude_empty=False).find(sys.modules[__name__], "api"):
    print(t.name, t.lineno, len(t.examples))

# The parser's complaints.
for text in [">>>x = 1\n", "  >>> x = 1\n   ...y\n", ">>> 1\n  2\n", ">>> 1  # doctest: +NOPE\n1\n", ">>> # doctest: +ELLIPSIS\n"]:
    try:
        parser.get_examples(text, "bad")
    except ValueError as e:
        print("ValueError:", e)

# register_optionflag, and the flags' names.
print(doctest.register_optionflag("MINE"), doctest.register_optionflag("MINE"), doctest.register_optionflag("ELLIPSIS"))
print(doctest.OPTIONFLAGS_BY_NAME["MINE"])

# FAIL_FAST stops at the first failure.
got = []
ff = doctest.DocTestRunner(verbose=False, optionflags=doctest.FAIL_FAST)
print(ff.run(parser.get_doctest(">>> 1\n2\n>>> 3\n4\n", {}, "FF", None, 0), out=got.append))

# DebugRunner raises.
dr = doctest.DebugRunner(verbose=False)
try:
    dr.run(parser.get_doctest(">>> 1\n2\n", {}, "DR", "f.txt", 3))
except doctest.DocTestFailure as e:
    print(type(e).__name__, e.example.source, repr(e.got), e.test.name)
try:
    dr.run(parser.get_doctest(">>> 1/0\n", {}, "DR2", "f.txt", 3))
except doctest.UnexpectedException as e:
    print(type(e).__name__, e.exc_info[0].__name__, e.exc_info[1])

# Globs: each docstring gets a copy; clear_globs leaves them when asked.
t = parser.get_doctest(">>> z = 5\n", {"a": 1}, "G", None, 0)
doctest.DocTestRunner(verbose=False).run(t, clear_globs=False)
print(sorted(k for k in t.globs if k != "__builtins__"))
doctest.DocTestRunner(verbose=False).run(t)
print(t.globs)

# testfile, relative to this file (written beside it), and by a path of its own.
path = os.path.join(os.path.dirname(__file__), "mod_doctest_file.txt.tmp")
with open(path, "w") as f:
    f.write("A text file.\n\n>>> 2 ** 10\n1024\n>>> 'x' * 3\n'xxx'\n")
print(doctest.testfile("mod_doctest_file.txt.tmp"))
print(doctest.testfile("mod_doctest_file.txt.tmp", verbose=True, name="file"))
print(doctest.testfile(path, module_relative=False, name="absolute"))
os.remove(path)

# A SyntaxError expected.
got = []
se = doctest.DocTestRunner(verbose=False)
print(se.run(parser.get_doctest(">>> 1 +\nTraceback (most recent call last):\nSyntaxError: invalid syntax\n", {}, "SE", None, 0), out=got.append))

# An exception with notes, and one raised from another.
NOTES = """
>>> e = ValueError('base')
>>> e.add_note('a note')
>>> raise e
Traceback (most recent call last):
ValueError: base
a note
>>> try:
...     1/0
... except ZeroDivisionError as z:
...     raise KeyError('k') from z
Traceback (most recent call last):
KeyError: 'k'
"""
got = []
print(doctest.DocTestRunner(verbose=False).run(parser.get_doctest(NOTES, {}, "NOTES", None, 0), out=got.append), got)
print(doctest.master is not None, type(doctest.master).__name__)
print(doctest.TestResults(1, 2), doctest.TestResults(1, 2, skipped=3), doctest.TestResults(0, 5).attempted)
# gc stress, built: leave out (each doctest example is compiled as it runs, uncached; built and run under GC stress it took the built check past its limit in the suite)
# gc stress: leave out (531 s under GC stress, eight at once, 2026-11-29: each example compiled afresh as the collector runs; doctest is run under GC stress by the real scripts)
