"""doctest's finder and its functions, checked against CPython.

The finder over this module (classes, methods, static and class methods, properties, cached
properties, nested classes, functions made by decorators, __test__), with each of its options;
the line numbers it finds; testmod, run_docstring_examples, testsource and script_from_examples.

>>> 1 + 1
2
"""
import doctest
import functools
import os
import sys


def clean(text):
    lines = text.replace(__file__, "FILE").replace(os.path.dirname(os.path.abspath(__file__)) + os.sep, "HERE/").split("\n")
    return "\n".join(line for line in lines if not (line.strip() and set(line.strip()) <= set("~^")))


# What the program writes, this file's path and the lines of carets left out (doctest's reports
# write to sys.stdout as it is when they run).
class Cleaning:
    encoding = "utf-8"

    def __init__(self, real):
        self.real = real

    def write(self, s):
        return self.real.write(clean(s))

    def flush(self):
        self.real.flush()


sys.stdout = Cleaning(sys.stdout)


def deco(f):
    @functools.wraps(f)
    def w(*a):
        return f(*a)
    return w


@deco
def wrapped():
    """
    >>> wrapped()
    """


def nodoc():
    pass


def emptydoc():
    ""


class A:
    """Class A.
    >>> A.x
    3
    """
    x = 3

    def m(self):
        """>>> 4
        4"""

    @staticmethod
    def s():
        '''
        >>> 5
        5
        '''

    @classmethod
    def c(cls):
        r"""
        >>> 6
        6
        """

    @property
    def p(self):
        """
        >>> 7
        7
        """

    @functools.cached_property
    def cp(self):
        """
        >>> 8
        8
        """

    class B:
        """
        >>> 9
        9
        """
        def bm(self):
            """>>> 10
            10
            """
    lam = lambda self: None
    lam.__doc__ = ">>> 11\n11\n"

    def nodoc(self):
        pass


class C(A):
    """>>> 12
    12"""


class Outer:
    class D:
        """>>> 13
        13
        """


class D:
    """>>> 14
    14
    """


class    Spaced :
    'one-line doc >>> no'


def odd(): return 1
odd.__doc__ = "set later"


def failing(n):
    """
    >>> failing(1)
    2
    >>> failing(2)
    Traceback (most recent call last):
    ValueError: two
    >>> failing(3) # doctest: +ELLIPSIS
    'th...'
    >>> undefined_name
    """
    if n == 2:
        raise KeyError("two")
    return "three" if n == 3 else n


alias = A.m
from os.path import join

__test__ = {"t1": ">>> 15\n15\n", "t2": A, "t3": nodoc, "z": "no examples", "fail": ">>> 16\n17\n"}

me = sys.modules[__name__]
finder = doctest.DocTestFinder()


def show(tests):
    for t in tests:
        print(t.name, t.lineno, len(t.examples), t.filename == __file__, ' '.join(t.docstring.split())[:20], [e.lineno for e in t.examples])


print("== default")
show(finder.find(me))
print("== exclude_empty=False")
show(doctest.DocTestFinder(exclude_empty=False).find(me))
print("== recurse=False")
show(doctest.DocTestFinder(recurse=False).find(me, "mod"))
print("== a class")
show(finder.find(A))
print("== module=False")
for t in finder.find(A, module=False):
    print(t.name, t.lineno, len(t.examples), t.filename, sorted(t.globs))
print("== verbose")
for t in doctest.DocTestFinder(verbose=True).find(A, "A"):
    print(t.name)
print("== globs")
ts = finder.find(wrapped, globs={"g": 1}, extraglobs={"h": 2})
print([sorted(t.globs) for t in ts])
ts = finder.find(wrapped, globs={"g": 1, "__name__": "nm"})
print([sorted(t.globs.items()) for t in ts])
ts = finder.find(wrapped, extraglobs={"wrapped": 5, "__name__": "x"})
print([(t.globs["wrapped"], t.globs["__name__"]) for t in ts])
ts = finder.find(wrapped)
print([("wrapped" in t.globs, t.globs["__name__"], t.globs is globals(), "finder" in t.globs) for t in ts])
ts = finder.find(me)
print(len(set(id(t.globs) for t in ts)) == len(ts))
print("== odd objects")
try:
    finder.find(42)
except ValueError as e:
    print("ValueError:", e)
print([t.name for t in finder.find(42, "num")])
print([t.name for t in finder.find("a string >>> no", "s")])
print([(t.name, t.lineno, t.filename) for t in finder.find(">>> 1\n1\n", "s")])
print([t.name for t in finder.find(lambda: 0, "lam")])
print("== another module")
import _dt_helper
import _dt_empty


def where(t):
    return os.path.basename(t.filename) if t.filename else t.filename


print([(t.name, t.lineno, where(t), len(t.examples)) for t in finder.find(_dt_helper)])
print([(t.name, t.lineno, where(t), len(t.examples)) for t in doctest.DocTestFinder(exclude_empty=False).find(_dt_helper)])
print([(t.name, t.lineno, where(t), len(t.examples)) for t in finder.find(_dt_helper.H)])
print([(t.name, t.lineno, where(t), len(t.examples)) for t in finder.find(_dt_helper.helper, module=me)])
print([(t.name, t.lineno, where(t), len(t.examples)) for t in finder.find(_dt_empty)])
print([(t.name, t.lineno, where(t), len(t.examples)) for t in doctest.DocTestFinder(exclude_empty=False).find(_dt_empty)])
saved_test = _dt_helper.__test__
for table in [{1: "x"}, {"k": 5}, {"k": None}, {"k": ">>> 3\n3\n", "m": _dt_empty, "f": _dt_helper.helper}]:
    _dt_helper.__test__ = table
    try:
        print([(t.name, t.lineno, where(t), len(t.examples)) for t in finder.find(_dt_helper)])
    except ValueError as e:
        print("ValueError:", e)
_dt_helper.__test__ = saved_test
r = doctest.testmod(_dt_helper)
print(r)
r = doctest.testmod(_dt_helper, verbose=True)
print(r)


class P(doctest.DocTestParser):
    def get_doctest(self, string, globs, name, filename, lineno):
        print("P.get_doctest", name, lineno, repr(string[:6]))
        return super().get_doctest(string, globs, name, filename, lineno)


print([t.name for t in doctest.DocTestFinder(parser=P()).find(A.B, "B")])


class MyFinder(doctest.DocTestFinder):
    pass


print([t.name for t in MyFinder().find(A.B, "B")])

print("== testmod")
r = doctest.testmod()
print(r)
r = doctest.testmod(verbose=True, optionflags=doctest.ELLIPSIS)
print(r)
r = doctest.testmod(report=False)
print(r)
r = doctest.testmod(name="renamed", verbose=False, exclude_empty=True)
print(r)
r = doctest.testmod(me, extraglobs={"undefined_name": None}, optionflags=doctest.IGNORE_EXCEPTION_DETAIL)
print(r)
r = doctest.testmod(me, globs={"__name__": "__main__"})
print(r)
r = doctest.testmod(optionflags=doctest.REPORT_ONLY_FIRST_FAILURE)
print(r)
try:
    doctest.testmod(raise_on_error=True)
except doctest.DocTestFailure as e:
    print("DocTestFailure", e.test.name, repr(e.example.source), repr(e.got))
except doctest.UnexpectedException as e:
    print("UnexpectedException", e.test.name, repr(e.example.source), e.exc_info[1])
try:
    doctest.testmod(42)
except TypeError as e:
    print("TypeError:", e)
print(type(doctest.master).__name__, doctest.master.tries, doctest.master.failures)
doctest.master = None
print(doctest.testmod(A.B.__dict__["bm"]) if False else "skip")

print("== run_docstring_examples")


def f():
    """
    >>> f()
    1
    >>> g
    7
    >>> f() + 1
    3
    """
    return 1


doctest.run_docstring_examples(f, {"f": f, "g": 7})
doctest.run_docstring_examples(f, {"f": f, "g": 7}, verbose=True)
doctest.run_docstring_examples(f, {"f": f, "g": 7}, name="Named")
doctest.run_docstring_examples(f, {"f": f, "g": 7}, optionflags=doctest.REPORT_NDIFF)
print(doctest.run_docstring_examples(">>> 1\n2\n", {}))
doctest.run_docstring_examples(">>> 1\n1\n", {}, True)
doctest.run_docstring_examples(A, {"A": A})
doctest.run_docstring_examples(A, {}, name="A")

print("== testsource and script_from_examples")


def sample():
    """Text.

    >>> sample()
    3
    """
    return 3


print(repr(doctest.testsource(me, "__main__.sample")))
print(repr(doctest.testsource(me, "__main__.A.B")))
try:
    doctest.testsource(me, "nope")
except ValueError as e:
    print("ValueError", e.args)
print(repr(doctest.script_from_examples(r"""
Some text here
that spans lines.

    >>> x = 1   # set x
    >>> x + 1
    2
    >>> print('a\nb')
    a
    b

More text.
    >>> for i in range(2):
    ...     print(i)
    0
    1
    >>> raise ValueError('v')
    Traceback (most recent call last):
    ValueError: v

Ending text""")))
for s in ["a\n>>> 1\n1\n\nEnd", "a\n>>> 1\n1\n\nEnd\n", "a\n>>> 1\n1\nEnd\n", ">>> 1\n1\n\n\n\nEnd\n\n\n", "\n\n\nStart\n\n>>> 1\n",
          ">>> 1\n\n#\n# \n#  x\n", ">>> 1  \n1  \n  \n", "  a\n    >>> 1\n    1\n\n  b\n",
          ">>> raise ValueError\nTraceback (most recent call last):\nValueError\n", ">>> 1\n<BLANKLINE>\n", "x\n  \n y\n>>> 1\n",
          ">>> if 1:\n...   2\n2\n", "\n", "", ">>> 1", "a\r\nb\r\n>>> 1\r\n1\r\n", "\t>>> 1\n\t1\n", "a  \n>>> 1\n", ">>> # c\n>>> 1\n",
          "  a\n    >>> 1\n    1\n  b\n", ">>>x\n"]:
    try:
        print(repr(s), "->", repr(doctest.script_from_examples(s)))
    except ValueError as e:
        print(repr(s), "-> ValueError:", e)
print(doctest.script_from_examples(">>> 1\n1\n"))
