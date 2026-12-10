# textwrap, case by case, checked against CPython: TextWrapper with each option, wrap, fill,
# shorten, dedent and indent; hyphens, em-dashes, long words, tabs, sentence endings, placeholders,
# whitespace-only and non-ASCII text; subclasses; and the errors, in CPython's words.
import textwrap as tw

def t(label, f):
    try:
        r = f()
    except Exception as e:
        r = type(e).__name__ + ": " + str(e)
    print(label, repr(r))

# The public attributes.
T = tw.TextWrapper
print(repr(T.wordsep_re.pattern), T.wordsep_re.flags)
print(repr(T.wordsep_simple_re.pattern), T.wordsep_simple_re.flags)
print(repr(T.sentence_end_re.pattern), T.sentence_end_re.flags)
print(T.unicode_whitespace_trans)
print(sorted(tw.__all__), T.__module__, T.__name__, T.__qualname__, repr(T))
w = T()
print(sorted(vars(w).items()))
w = T(30, "> ", "  ", False, False, True, False, False, False, 4, max_lines=3, placeholder="...")
print(sorted(vars(w).items()))
print(tw.wrap.__name__, tw.fill.__name__, tw.shorten.__name__, tw.dedent.__name__, tw.indent.__name__)

# Plain wrapping at many widths.
text = "The quick brown fox jumps over the lazy dog; pack my box with five dozen liquor jugs."
for width in [1, 2, 3, 5, 8, 10, 13, 20, 40, 100]:
    t(f"wrap {width}", lambda: tw.wrap(text, width))
    t(f"fill {width}", lambda: tw.fill(text, width=width, initial_indent="* ", subsequent_indent="    "))

# Hyphens and em-dashes.
for s in ["well-known self-contained e-mail", "a-b-c-d-e-f", "ab-cd-ef-gh", "x-1 1-x 12-34 a1-b2", "foo_bar-baz qux-",
          "-lead trail- -both-", "un--usual em--dash ---three", "word--word, word -- word", "Hello--world and so--on -- here",
          "'quoted'--x \"q\"--y ?--z !--w &--v .--u ,--t", "a--", "--b", "----", "a-b--c-d", "été-hiver naïve-café",
          "日本-語 Ω-Ω-Ω", "x²-y² 1½-2½", "under_score-dash _-_", "re-re-re-re-re-entry", "a-bb-ccc-dddd"]:
    for width in [1, 2, 3, 4, 6, 9, 14]:
        t(f"hy {width} {s!r}", lambda: (tw.wrap(s, width), tw.wrap(s, width, break_on_hyphens=False),
                                       tw.wrap(s, width, break_long_words=False)))

# Each chunk on a line of its own: width 1, words kept whole, whitespace kept.
for s in ["a-b-c x--y well-known", "  lead\tand\n trail  ", "a b c　d", "--a-- b--", "x-y-z--w 9-a a-9-a"]:
    t(f"chunks {s!r}", lambda: tw.wrap(s, 1, break_long_words=False, drop_whitespace=False, replace_whitespace=False,
                                      expand_tabs=False))

# Long words.
for s in ["supercalifragilisticexpialidocious", "a supercalifragilisticexpialidocious b", "abc  xxxxxxx", "abc- xxxxxxx",
          "aa-bb-cc-dd", "aaaa-bbbb-cccc", "---abc---def", "a---------b", "x xxxxxxxxxx-yyyyyyyy"]:
    for width in [1, 2, 3, 4, 5, 7, 10]:
        t(f"long {width} {s!r}", lambda: (tw.wrap(s, width), tw.wrap(s, width, drop_whitespace=False),
                                         tw.wrap(s, width, break_on_hyphens=False), tw.wrap(s, width, break_long_words=False)))

# Tabs and whitespace.
for s in ["a\tb\tc", "tab\there and\tthere", "\tlead", "x\t\ty", "a\nb\rc\x0bd\x0ce", "a b c", " \t \n ",
          "", " ", "   ", "\n", "a  \n  ", "  lead and trail  "]:
    for kw in [{}, {"expand_tabs": False}, {"replace_whitespace": False}, {"expand_tabs": False, "replace_whitespace": False},
               {"tabsize": 3}, {"tabsize": 0}, {"drop_whitespace": False}, {"drop_whitespace": False, "tabsize": 2}]:
        t(f"ws {s!r} {kw}", lambda: (tw.wrap(s, 4, **kw), tw.wrap(s, 40, **kw)))

# Sentence endings.
for s in ["one. Two. three", "Mr. Smith. Hi! Ok? \"No.\" 'x.' A. b", "one.\ntwo", "end.  Two spaces. x", "a. b", "Dr. X. Y? z!",
          "e.g. this", "U.S.A. is", "q?\" next", "x.' y", "ABC. Def", "1. 2."]:
    t(f"fse {s!r}", lambda: (tw.wrap(s, 100, fix_sentence_endings=True), tw.wrap(s, 6, fix_sentence_endings=True),
                             tw.wrap(s, 100, fix_sentence_endings=True, replace_whitespace=False)))

# max_lines and the placeholder.
long = "Hello there, how are you this fine morning? I am well, thank you very much."
for width in [5, 6, 8, 10, 12, 15, 20, 30, 80]:
    for max_lines in [1, 2, 3]:
        for placeholder in [" [...]", "...", "", " ~", "  …", "[...] "]:
            t(f"ml {width} {max_lines} {placeholder!r}", lambda: tw.wrap(long, width, max_lines=max_lines, placeholder=placeholder))
for kw in [{"initial_indent": "> "}, {"subsequent_indent": "...."}, {"initial_indent": "1234", "subsequent_indent": "12"},
           {"drop_whitespace": False}, {"break_long_words": False}]:
    for width in [6, 9, 12]:
        t(f"ml kw {width} {kw}", lambda: tw.wrap(long, width, max_lines=2, **kw))
t("ml exact", lambda: tw.wrap("aaa bbb ccc", 7, max_lines=2))
t("ml rest blank", lambda: tw.wrap("aaa bbb   ", 7, max_lines=1))
t("ml rest blank 2", lambda: tw.wrap("aaa bbb   ", 7, max_lines=1, drop_whitespace=False))
t("ml prev line", lambda: tw.wrap("aa bb cccccccccc", 5, max_lines=2, placeholder="..."))
t("ml prev line 2", lambda: tw.wrap("aaaaa bbbbbbbbbb", 5, max_lines=2, placeholder="..."))
t("ml one long", lambda: tw.wrap("aaaaaaaaaaaaaaaa", 5, max_lines=1, placeholder="..."))
t("ml 1.5", lambda: tw.wrap("x y z", 1, max_lines=1.5))
t("ml 2.0", lambda: tw.wrap("aaaa bbb ccc ddd", width=4, max_lines=2.0))
t("ml True", lambda: tw.wrap("aaaa bbb ccc ddd", width=4, max_lines=True))
t("ml 0", lambda: tw.wrap("x y z", width=5, max_lines=0))
t("ml -1", lambda: tw.wrap("x y z", width=1, max_lines=-1))
t("ml str", lambda: tw.wrap("aaaa bbb ccc ddd", width=4, max_lines="2"))
t("ph int", lambda: tw.wrap("aaaa bbb ccc ddd", width=4, max_lines=2, placeholder=5))
t("ph int no ml", lambda: tw.wrap("aaaa bbb ccc ddd", width=4, placeholder=5))
t("ph too large", lambda: tw.wrap("abc abc", 4, max_lines=1, placeholder=" [......]"))
t("ph too large empty", lambda: tw.wrap("", 3, max_lines=1, placeholder="xxxxxxxxxxx"))
t("ph indent", lambda: tw.wrap("abc abc", 6, max_lines=2, subsequent_indent="xxx", placeholder="....."))
t("ph indent 1", lambda: tw.wrap("abc abc", 6, max_lines=1, subsequent_indent="xxx", placeholder="....."))

# Indents.
for ii, si in [("", ""), ("> ", ""), ("", "  "), ("xxxx", "yy"), ("*", "**"), ("toolongindent", "")]:
    for width in [1, 3, 5, 10]:
        t(f"indent {ii!r} {si!r} {width}", lambda: tw.wrap("a b c dd eee ffff", width, initial_indent=ii, subsequent_indent=si))
for s, width, kw in [("ab", 1, dict(subsequent_indent="*", drop_whitespace=False)), ("ab cd", 1, dict(subsequent_indent="*")),
                     ("abc", 1, dict(initial_indent="*")), ("abc", 1, dict(initial_indent="**")),
                     ("abc", 1, dict(initial_indent="**", drop_whitespace=False)), ("ab c", 1, dict(subsequent_indent="*", drop_whitespace=False)),
                     ("ab", 1, dict(subsequent_indent="*", drop_whitespace=False, max_lines=3)), ("abc def", 2, dict(subsequent_indent="**")),
                     ("a b c", 2, dict(subsequent_indent="**", drop_whitespace=False)), ("\xa0b", 2, dict(initial_indent="**"))]:
    t(f"indent wide {s!r} {width} {kw}", lambda: tw.wrap(s, width, **kw))
t("indent empty", lambda: tw.wrap("", 5, initial_indent="> "))
t("indent int", lambda: tw.wrap("aaa", width=4, initial_indent=5))
t("indent int empty", lambda: tw.wrap("", width=4, initial_indent=5))

# Widths of other kinds.
t("width True", lambda: tw.wrap("a b", width=True))
t("width 5.0", lambda: tw.wrap("abc def", 5.0))
t("width 5.0 long", lambda: tw.wrap("abcdefgh def", 5.0))
t("width 2.5", lambda: tw.wrap("aaaa bbb", width=2.5))
t("width 3.5 hyphen", lambda: tw.wrap("aa-aa bbb", width=3.5))
t("width 0.5", lambda: tw.wrap("aaaa bbb", width=0.5))
t("width 0.0", lambda: tw.wrap("aaaa bbb", width=0.0))
t("width 0", lambda: tw.wrap("", 0))
t("width -1", lambda: tw.wrap("abc", -1))
t("width None", lambda: tw.wrap("abc", None))
t("width 7.5 ml", lambda: tw.wrap("aaa bbb ccc ddd", 7.5, max_lines=2, placeholder=".."))
t("width big", lambda: tw.wrap("a b c " * 5, 10**6))

# Options read as Python reads them.
t("boh 1", lambda: tw.wrap("aa-bb-cc-dd", 5, break_on_hyphens=1))
t("boh 0", lambda: tw.wrap("aa-bb-cc-dd", 5, break_on_hyphens=0))
t("boh ''", lambda: tw.wrap("aa-bb-cc-dd", 5, break_on_hyphens=""))
t("dw ''", lambda: tw.wrap("a b", width=40, drop_whitespace="", initial_indent=" "))
t("dw 0", lambda: tw.wrap(" a b ", width=40, drop_whitespace=0))
t("blw None", lambda: tw.wrap("abcdefgh", 3, break_long_words=None))
t("tabsize str", lambda: tw.wrap("abc", tabsize="x"))
t("tabsize -1", lambda: tw.wrap("a\tb", 20, tabsize=-1))
t("tabsize 3 no replace", lambda: tw.wrap("a\tb", width=40, tabsize=3, replace_whitespace=False))
t("no expand no replace", lambda: tw.wrap("a\tb\nc d", width=3, expand_tabs=False, replace_whitespace=False))

# Non-ASCII text.
for s in ["naïve café résumé über", "日本語のテキストを折り返す", "Ünïcödé-wörds ärë hërë", "emoji 😀😀😀 here 🎉-🎉",
          "Ελληνικά κείμενα εδώ", "mixed ASCII and ünïcode—dash"]:
    for width in [2, 4, 7, 12]:
        t(f"uni {width} {s!r}", lambda: tw.wrap(s, width))

# fill, shorten.
t("fill", lambda: tw.fill("a b c", 1, initial_indent="xx"))
t("fill 2", lambda: tw.fill("a b c", 2, initial_indent="xx"))
t("fill 3", lambda: tw.fill("a b c", 3, initial_indent="xxx", subsequent_indent="yyyy"))
t("fill empty", lambda: tw.fill("", 3))
for s in ["Hello  world!   How are you today?", "Hi there", "a b c d e f", "  hello   world  ", "hello world  how",
          "x", "", "   ", "one two three four five six seven eight nine ten", "supercalifragilistic word"]:
    for width in [3, 6, 7, 11, 12, 20, 40]:
        t(f"shorten {width} {s!r}", lambda: (tw.shorten(s, width), tw.shorten(s, width, placeholder="..")))
t("shorten kw", lambda: tw.shorten(text="hello there you", width=10, placeholder="..."))
t("shorten ii", lambda: tw.shorten("hello there you", 12, initial_indent="> "))
t("shorten max_lines", lambda: tw.shorten("x y z", 5, max_lines=2))
t("shorten no width", lambda: tw.shorten("x y z"))
t("shorten 3 args", lambda: tw.shorten("x", 5, 6))
t("shorten int", lambda: tw.shorten(5, 3))
t("shorten small", lambda: tw.shorten("x y z", width=3))

# dedent.
for s in ["    one\n      two\n    three\n", "\t  x\n\t  y\n\n   \n\t z", "  \n  ", "x\n  y", "\x0c x\n\x0c y", "   \n  x",
          "   x\n   y", "  a\r\n  b", "  a\x0b  b", "  a\n\t\n  b", " \tx\n\t y", "  x\n  \n   ", "\n\n", "   ", "  \n \n",
          "  a  \n  b\t\n", "  a\n\x0c\n  b", "  a\n \x0c \n  b", "  a\n　\n  b", "  a\r  b", "  a\r\n\r\n  b", "", "x",
          "\t\ta\n\t\tb", "\ta\n        b", "    a\n  b\n      c", "  hello\n  world\n", "no indent\n  some", "  \n  a\n  ",
          "  a\n\n\n  b\n"]:
    t(f"dedent {s!r}", lambda: tw.dedent(s))
t("dedent int", lambda: tw.dedent(5))
t("dedent None", lambda: tw.dedent(None))
t("dedent bytes", lambda: tw.dedent(b"  x"))
t("dedent none", lambda: tw.dedent())
t("dedent kw", lambda: tw.dedent(text="  x"))
t("dedent 2", lambda: tw.dedent("a", "b"))

# indent.
for s in ["a\n\nb\n", "a\nb", "a\n \n \nb\r\nc\x0bd\x85e ", "", "\n", "  \n", "x", "a\r\rb", "one\ntwo\n\n"]:
    t(f"indent {s!r}", lambda: (tw.indent(s, "> "), tw.indent(s, "+", lambda line: True), tw.indent(s, "", None),
                               tw.indent(s, "#", lambda line: "a" in line)))
t("indent int", lambda: tw.indent(5, ">"))
t("indent prefix int", lambda: tw.indent("a", 5))
t("indent prefix int 2", lambda: tw.indent("a\nb", 5, lambda l: l == "b"))
t("indent prefix int 3", lambda: tw.indent("a\nb\nc", 5, lambda l: l != "a\n"))
t("indent prefix int empty", lambda: tw.indent("", 5))
t("indent prefix None", lambda: tw.indent("a", None))
t("indent bytes", lambda: tw.indent(b"a\nb", b">"))
t("indent pred no args", lambda: tw.indent("a\nb", ">", lambda: 1))
t("indent pred 0", lambda: tw.indent("a\nb", ">", lambda l: 0))
t("indent pred int", lambda: tw.indent("a\nb", ">", 5))
t("indent kw", lambda: tw.indent("a\nb", prefix=">", predicate=None))
t("indent bad kw", lambda: tw.indent("a\nb", ">", foo=1))
t("indent 4", lambda: tw.indent("a", ">", None, 4))
t("indent 1", lambda: tw.indent("a"))

# Arguments.
t("wrap int", lambda: tw.wrap(5))
t("wrap None", lambda: tw.wrap(None))
t("wrap bytes", lambda: tw.wrap(b"abc"))
t("wrap 3 args", lambda: tw.wrap("x", 5, 6))
t("wrap none", lambda: tw.wrap())
t("wrap bad kw", lambda: tw.wrap("x", foo=1))
t("wrap twice", lambda: tw.wrap("x", 5, width=3))
t("wrap text kw", lambda: tw.wrap(text="x y", width=1))
t("wrap text twice", lambda: tw.wrap("x", text="y"))
t("wrap int no munge", lambda: tw.wrap(5, width=4, expand_tabs=False, replace_whitespace=False))
t("fill 3 args", lambda: tw.fill("x", 5, 6))
t("init 12", lambda: T(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11))
t("init kw", lambda: T(foo=1))
t("init typo", lambda: T(widht=1))
t("init twice", lambda: T(1, width=2))
t("init positional", lambda: T(5, "> ", "  ", True, True, True, True, True, True, 4).wrap("Hello there. You are\there. ok"))
w = T(width=10)
t("method 2", lambda: w.wrap("abc", 4))
t("method 0", lambda: w.wrap())
t("method kw", lambda: w.wrap(text="hello world"))
t("method fill kw", lambda: w.fill(text="hello world again"))
w.width = 0
t("width set 0", lambda: w.wrap("abc"))
w.width = 6
t("width set 6", lambda: w.wrap("abc def ghi"))
w.foo = 1
print(sorted(vars(w)))

# Subclasses.
class W(T):
    unicode_whitespace_trans = {ord('a'): 'Z', 9: 32, 10: 32}
t("own trans", lambda: W(width=10).wrap("a\tbanana\x0bcat"))
class W2(T):
    def wrap(self, text):
        return ["X", text]
t("own wrap", lambda: W2().fill("abc"))
class W3(T):
    wordsep_simple_re = __import__("re").compile(r"(,)")
t("own simple re", lambda: W3(width=3, break_on_hyphens=False).wrap("ab,cd,ef gh"))
class W4(T):
    sentence_end_re = __import__("re").compile(r"[A-Z]\.\Z")
t("own sentence re", lambda: W4(fix_sentence_endings=True).wrap("A. b. C. d"))
w = T(width=8)
w.wordsep_re = __import__("re").compile(r"(\s+|\w+)")
t("own wordsep", lambda: w.wrap("ab cd-ef gh"))
class W5(T):
    def __init__(self, **kw):
        super().__init__(**kw)
        self.width = 4
t("own init", lambda: W5(width=50).wrap("aa bb cc"))
print(issubclass(W, T), isinstance(W(), T), type(W()).__mro__[1].__name__)
for v in [True, 1, "yes", 0, None]:
    t(f"boh split {v!r}", lambda: tw.wrap("aaa-bbb ccc", 5, break_on_hyphens=v, break_long_words=False))
