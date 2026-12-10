# doctest's parser and output checker, checked against CPython: texts parsed into text and
# examples (prompts, continuation lines, expected output, blank lines, indentation, tracebacks
# wanted, option directives and their errors), each by hand and many made at random with a fixed
# seed; the checker's flags over random wants and gots; output_difference in each of its forms;
# Example, DocTest and TestResults themselves.
import doctest
import random
import sys

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)
parser = doctest.DocTestParser()


def show(text, name="N"):
    try:
        parts = parser.parse(text, name)
    except ValueError as e:
        print("  ValueError:", e)
        return
    out = []
    for x in parts:
        if isinstance(x, str):
            out.append("T" + repr(x))
        else:
            out.append("E(%r, %r, %r, %d, %d, %s)" % (x.source, x.want, x.exc_msg, x.lineno, x.indent, sorted(x.options.items())))
    print("  " + " | ".join(out))


print("== by hand")
HAND = [
    ">>> 1\n1", ">>> 1\n1\n\n>>> 2\n  2\n", "  >>> 1\n  1\n    >>> 2\n    2\n", "\t>>> 1\n\t1\n", ">>> if 1:\n...     2\n...\n2\n",
    ">>> x\n... y\n", ">>> x\n...y\n", ">>>\n", ">>> \n", ">>>x\n", "  >>> x\n ... y\n", "  >>> x\n  1\n 2\n", "  >>> x\n  1\n\n 2\n",
    ">>> x\n   \n", ">>> x\na\n   \nb\n", ">>> x\na\n>>>y\n", ">>> # just a comment\n>>> x # doctest: +ELLIPSIS\n",
    ">>> # doctest: +ELLIPSIS\n", ">>> # a\n... # b # doctest: +ELLIPSIS\n", ">>> x # doctest: +ELLIPSIS, -SKIP,+NORMALIZE_WHITESPACE\n",
    ">>> x # doctest: ELLIPSIS\n", ">>> x # doctest: +ELIPSIS\n", ">>> x # doctest: +\n", ">>> x # doctest:\n", ">>> x #doctest:+ELLIPSIS\n",
    ">>> x # DOCTEST: +ELLIPSIS\n", ">>> x = '# doctest: +ELLIPSIS'\n", ">>> x = '# doctest: +BAD' # doctest: +ELLIPSIS\n",
    ">>> x # doctest: +ELLIPSIS\n... y # doctest: -ELLIPSIS\n", ">>> x # doctest: +ELLIPSIS # doctest: +SKIP\n",
    ">>> x # doctest: +ELLIPSIS 'q'\n", ">>> x # doctest: +ELLIPSIS \"q\n", ">>> x #   doctest:   +SKIP   \n", ">>> x # doctest: +SKIP,,+ELLIPSIS\n",
    ">>> x # doctest: -FAIL_FAST +REPORT_NDIFF\n", ">>> x # doctest: +ELLIPSIS\t-SKIP\n", ">>> x #doctest:\n... +SKIP\n",
    ">>> x # doctest:\n... 'q'\n", ">>> x # doctest:\n", "text\n>>> x\nTraceback (most recent call last):\n  File x\nValueError: v\n  more\n",
    ">>> x\nTraceback (most recent call last):\nValueError: v\n", ">>> x\nTraceback (innermost last):\nValueError: v\n",
    ">>> x\n  Traceback (most recent call last):\n  ValueError: v\n", "  >>> x\n  Traceback (most recent call last):\n  ValueError: v\n",
    ">>> x\nTraceback (most recent call last):\n\nValueError: v\n", ">>> x\nout\nTraceback (most recent call last):\nValueError: v\n",
    ">>> x\nTraceback (most recent call last):  \n   1\nmod.Err: v\n", ">>> x\nTraceback (most recent call last): x\nValueError: v\n",
    ">>> x\nTraceback (most recent call last):\n  1 2\n_x: x\nValueError: x\n", ">>> x\nTraceback (most recent call last):\n  1 2\n  ValueError: x\n",
    ">>> x\nTraceback (most recent call last):\n  stack\n  more\n9: digit first\n", ">>> x\nTraceback (most recent call last):\n.x: v\nE: w\n",
    ">>> x\nTraceback (most recent call last):\n", ">>> x\nTraceback (most recent call last):\nValueError\n",
    ">>> x\r\n1\r\n", "   \n  a\n    >>> x\n    1\n", "a\n\n   >>> x # doctest: +SKIP\n   ... y\n   1\n   >>> z\nend", "\f>>> x\n",
    ">>> x\n\f1\n", ">>> x\n1\n... 2\n", ">>> x\n... 2\n>>> 3\n", ">>> x\n...\n", ">>> '''a\n... b'''\n", "x >>> 1\n", ">>>> 1\n", ">>> x  \n",
    "", "\n", "no examples at all\n", "  indented text\n    more\n", ">>> a\n>>> b\n>>> c\n1\n2\n", ">>> a\n1\n  \n2\n", "    >>> a\n    ...   b\n",
    "  >>> a\n  ...b\n", "  >>> a\n  ... \n  ...\n", " >>> a\n  ... b\n", ">>> a\n... b\n... c\nout1\nout2\n\ntext\n>>> d\n",
    ">>> print(1)  # doctest: +NORMALIZE_WHITESPACE\n1\n", "x\n\n\n>>> 1\n1\n\n\ny\n>>> 2\n", ">>> a\n<BLANKLINE>\nb\n", ">>> é\nü\n",
    "  >>> a\n  1\n\t>>> b\n", ">>> a\n...\tb\n", ">>> a\n... \tb\n",
]
for i, text in enumerate(HAND):
    print(i, repr(text))
    show(text)

print("== get_examples, get_doctest, names")
print([e.source for e in parser.get_examples(">>> 1\n1\n>>> # c\n>>> 2\n")])
print(parser.get_examples(">>> 1\n1\n", "nm")[0].lineno)
for args in [(">>> x # doctest: +NO\n", "my name"), (">>> x # doctest: +NO\n",)]:
    try:
        parser.get_examples(*args)
    except ValueError as e:
        print(e)
try:
    parser.get_doctest(">>> x # doctest: +NO\n", {}, None, None, None)
except ValueError as e:
    print(e)
t = parser.get_doctest(">>> 1\n1\n", {"a": 1}, "nm", "fn", 5)
print(t, repr(t), repr(t.docstring), t.globs, t.name, t.filename, t.lineno)
print(parser.get_doctest("", {}, "nm", None, None))
t2 = parser.get_doctest(">>> 1\n1\n>>> 2\n2\n", {}, "nm", "fn", 5)
print(t2, t == parser.get_doctest(">>> 1\n1\n", {"a": 1}, "nm", "fn", 5), t == t2, t != t2)
print(hash(t) == hash(parser.get_doctest(">>> 1\n1\n", {}, "nm", "fn", 5)))
a = parser.get_doctest("", {}, "a", "f", 3)
b = parser.get_doctest("", {}, "b", "f", 1)
c = parser.get_doctest("", {}, "a", "e", 9)
d = parser.get_doctest("", {}, "a", "f", None)
print([x.name + ":" + str(x.filename) + ":" + str(x.lineno) for x in sorted([a, b, c, d])])
g = {"k": [1]}
t3 = parser.get_doctest(">>> 1\n", g, "copy", None, 0)
print(t3.globs is g, t3.globs == g, t3.globs["k"] is g["k"])
try:
    doctest.DocTest("x", {}, "a", "b", 1, "d")
except AssertionError as e:
    print("AssertionError:", e)
t4 = doctest.DocTest([], {}, "made", None, None, None)
print(t4, t4.docstring, t4.examples)


class MyParser(doctest.DocTestParser):
    def parse(self, string, name="<string>"):
        print("MyParser.parse", repr(string[:8]), name)
        return super().parse(string, name)


mp = MyParser()
print(len(mp.get_examples(">>> 1\n1\n")), mp.get_doctest(">>> 1\n1\n", {}, "m", None, 0))

print("== Example")
e = doctest.Example("1", "1")
print(repr(e.source), repr(e.want), e.exc_msg, e.lineno, e.indent, e.options)
e2 = doctest.Example("x", "y", "z", 3, 4, {1: True})
print(repr(e2.exc_msg), e2.lineno, e2.indent, e2.options)
e3 = doctest.Example("x\n", "", exc_msg=None, lineno=7, options={})
print(repr(e3.want), e3.lineno)
print(e == e2, e != e2, e == doctest.Example("1\n", "1\n"), hash(e) == hash(doctest.Example("1\n", "1\n")), e == 1, e != "x")
print(doctest.Example("a", "b", lineno=1) == doctest.Example("a", "b", lineno=2))
print(doctest.Example("a", "b", options={8: True}) == doctest.Example("a", "b"))
try:
    doctest.Example("a")
except TypeError as ex:
    print("TypeError:", ex)

print("== TestResults")
r = doctest.TestResults(1, 2)
print(r, repr(r), r.skipped, r.failed, r.attempted, r._fields, r == (1, 2), len(r), tuple(r), r[0], r[1])
r = doctest.TestResults(1, 2, skipped=3)
print(r, r == (1, 2), len(r), tuple(r), r.skipped)
f, a = doctest.TestResults(4, 5, skipped=1)
print(f, a, isinstance(r, tuple))
for args, kw in [((1,), {}), ((1, 2, 3), {}), ((), {})]:
    try:
        doctest.TestResults(*args, **kw)
    except TypeError as ex:
        print("TypeError:", ex)

print("== constants")
print(doctest.COMPARISON_FLAGS, doctest.REPORTING_FLAGS, doctest.BLANKLINE_MARKER, doctest.ELLIPSIS_MARKER)
print(sorted(doctest.OPTIONFLAGS_BY_NAME.items(), key=lambda x: x[1]))
print(doctest.DONT_ACCEPT_TRUE_FOR_1, doctest.DONT_ACCEPT_BLANKLINE, doctest.NORMALIZE_WHITESPACE, doctest.ELLIPSIS, doctest.SKIP,
      doctest.IGNORE_EXCEPTION_DETAIL, doctest.REPORT_UDIFF, doctest.REPORT_CDIFF, doctest.REPORT_NDIFF,
      doctest.REPORT_ONLY_FIRST_FAILURE, doctest.FAIL_FAST)
print(doctest.DocTestRunner.DIVIDER)
print(doctest.master)
print(sorted(n for n in doctest.__all__))

print("== register_optionflag")
print(doctest.register_optionflag("NEW_ONE"), doctest.register_optionflag("NEW_ONE"), doctest.register_optionflag("ELLIPSIS"))
print(doctest.register_optionflag("ANOTHER"), doctest.OPTIONFLAGS_BY_NAME["ANOTHER"])
print(parser.get_examples(">>> 1 # doctest: +NEW_ONE, -ANOTHER\n")[0].options)
doctest.OPTIONFLAGS_BY_NAME["BY_HAND"] = 1 << 20
print(parser.get_examples(">>> 1 # doctest: +BY_HAND\n")[0].options)
print(doctest.register_optionflag("LATER"))
del doctest.OPTIONFLAGS_BY_NAME["BY_HAND"]
del doctest.OPTIONFLAGS_BY_NAME["LATER"]


# ---- Parsing at random ----

print("== parsing at random")
PIECES = [">>> x", ">>> print(1)", "... y", "...", "... ", "...z", "out", "more out", "", "   ", " ", "  >>> z", "  out", "    ... w",
          "Traceback (most recent call last):", "ValueError: v", "  File \"f\", line 1", "words", "# comment", ">>> # c",
          ">>> x  # doctest: +ELLIPSIS", ">>> x  # doctest: -SKIP, +NORMALIZE_WHITESPACE", ">>> x # doctest: +NOPE", ">>> # doctest: +SKIP",
          "<BLANKLINE>", ">>>", ">>>x", "\t>>> t", " >>> s", "Traceback (innermost last):", "Err", ">>> 'a#b'"]


def random_text():
    n = rng.randint(1, 9)
    indent = rng.choice(["", "", "  ", "    "])
    lines = []
    for i in range(n):
        piece = rng.choice(PIECES)
        if piece.strip() and rng.random() < 0.8:
            piece = indent + piece
        lines.append(piece)
    text = "\n".join(lines)
    if rng.random() < 0.7:
        text += "\n"
    return text


for i in range(300):
    text = random_text()
    print(i, repr(text))
    show(text, "R%d" % i)


# ---- The checker at random ----

print("== check_output by hand")
c = doctest.OutputChecker()
CASES = [
    ("1\n", "True\n", 0), ("1\n", "True\n", doctest.DONT_ACCEPT_TRUE_FOR_1), ("0\n", "False\n", 0), ("1\n", "False\n", 0), ("True\n", "1\n", 0),
    ("a\n<BLANKLINE>\nb\n", "a\n\nb\n", 0), ("a\n<BLANKLINE>\nb\n", "a\n\nb\n", doctest.DONT_ACCEPT_BLANKLINE),
    ("a\n<BLANKLINE>  \nb\n", "a\n  \nb\n", 0), ("a\n<BLANKLINE>x\nb\n", "a\n\nb\n", 0), ("<BLANKLINE>\n", "\n", 0), ("<BLANKLINE>\n", "   \n", 0),
    ("a b\n", "a   \n  b\n", doctest.NORMALIZE_WHITESPACE), ("a...z\n", "abcz\n", doctest.ELLIPSIS), ("aa...aa\n", "aaa\n", doctest.ELLIPSIS),
    ("...\n", "anything\n", doctest.ELLIPSIS), ("'\\xe9'\n", "'\xe9'\n", 0), ("x\n", "x  \n", 0), ("é\n", "\\xe9\n", 0),
    ("\\u20ac\n", "€\n", 0), ("\\U0001f600\n", "😀\n", 0), ("a\tb\n", "a b\n", doctest.NORMALIZE_WHITESPACE), ("ab\n", "a b\n", doctest.NORMALIZE_WHITESPACE),
    ("a ... b\n", "a\n x \nb\n", doctest.ELLIPSIS | doctest.NORMALIZE_WHITESPACE), ("a...b...c\n", "abc\n", doctest.ELLIPSIS),
    ("ab...bc\n", "abc\n", doctest.ELLIPSIS), ("X...b...\n", "aXbYc\n", doctest.ELLIPSIS), ("...b...\n", "aXbYc\n", doctest.ELLIPSIS),
    ("", "", 0), ("", "\n", 0), ("\n", "", 0), ("a\n", "a\n", 0), ("a\n<BLANKLINE>\n", "a\n\n", doctest.NORMALIZE_WHITESPACE),
    ("a\n<BLANKLINE>\nb\n", "a\n\nb\n", doctest.DONT_ACCEPT_BLANKLINE | doctest.NORMALIZE_WHITESPACE), ("x...\n", "x\n", doctest.ELLIPSIS),
    ("...x\n", "x\n", doctest.ELLIPSIS), ("......\n", "\n", doctest.ELLIPSIS), ("a....b\n", "a.b\n", doctest.ELLIPSIS),
    ("a\u3000b\n", "a b\n", doctest.NORMALIZE_WHITESPACE), ("a\x0cb\n", "a b\n", doctest.NORMALIZE_WHITESPACE),
]
for want, got, flags in CASES:
    print(repr(want), repr(got), flags, c.check_output(want, got, flags))

print("== check_output at random")
WANT_BITS = ["a", "b", "ab", "...", " ", "\n", "<BLANKLINE>\n", "  \n", "\t", "x", "...\n", "1", "True"]
GOT_BITS = ["a", "b", "ab", "ba", " ", "\n", "  \n", "\t", "x", "1", "True", "..."]
FLAG_SETS = [0, doctest.ELLIPSIS, doctest.NORMALIZE_WHITESPACE, doctest.ELLIPSIS | doctest.NORMALIZE_WHITESPACE,
             doctest.DONT_ACCEPT_BLANKLINE, doctest.DONT_ACCEPT_BLANKLINE | doctest.ELLIPSIS, doctest.DONT_ACCEPT_TRUE_FOR_1]
line = []
for i in range(600):
    want = "".join(rng.choice(WANT_BITS) for _ in range(rng.randint(0, 6))) + "\n"
    got = "".join(rng.choice(GOT_BITS) for _ in range(rng.randint(0, 6))) + "\n"
    if rng.random() < 0.1:
        got = want.replace("...", rng.choice(["", "q", "...", "a\nb"]))
    flags = rng.choice(FLAG_SETS)
    line.append("1" if c.check_output(want, got, flags) else "0")
    if len(line) == 60:
        print("".join(line))
        line = []

print("== output_difference")
DIFF_FLAGS = [0, doctest.REPORT_UDIFF, doctest.REPORT_CDIFF, doctest.REPORT_NDIFF, doctest.REPORT_NDIFF | doctest.DONT_ACCEPT_BLANKLINE,
              doctest.DONT_ACCEPT_BLANKLINE, doctest.REPORT_UDIFF | doctest.REPORT_CDIFF, doctest.REPORT_CDIFF | doctest.REPORT_NDIFF]
PAIRS = [("a\nB\nc\nd\nE\n", "a\nb\nc\nd\ne\n"), ("a\nc\n", "a\nb\n"), ("abd def\n", "abc def\n"), ("x\n<BLANKLINE>\nz\n", "x\n\ny\n"),
         ("x\n<BLANKLINE>\nq\nz\n", "x\n  \ny\nz\n"), ("", "one\n"), ("two\n", ""), ("", ""), ("a\nb\nd\n", "a\nb\nc\n"),
         ("a\nb\n", "a\nb\nc\n"), ("a\nb\n", "a\nb\nc\nd\n"), ("a\nb\nc\nd\n", "a\nb\n"), ("a\nb\nc\nd\ne\n", "a\nb\nc\nd\n"),
         ("1\n2\nX\n4\n5\n6\n7\nY\n9\n", "1\n2\n3\n4\n5\n6\n7\n8\n9\n"), ("abcXefgh\nxyz\n", "abcdefgh\nxyz\n"),
         ("a\nb\nc\nd\ne\n", "a  \nb\nc\nd\n"), ("1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n", "1\n2\nX\n4\n5\n6\n7\n8\n9\n10\nY\n12\n"),
         ("x\ny\n", "x\ny"), ("é\n", "ü\n"), ("  lead\nx\ny\n", "lead\nx\ny\n")]
for flags in DIFF_FLAGS:
    print("=== flags", flags)
    for want, got in PAIRS:
        print(c.output_difference(doctest.Example("f()", want), got, flags), end="")
        print("--")


class Lower(doctest.OutputChecker):
    def check_output(self, want, got, optionflags):
        return want.lower() == got.lower()


print(Lower().check_output("A\n", "a\n", 0), Lower().output_difference(doctest.Example("x", "A\n"), "b\n", 0), end="")
