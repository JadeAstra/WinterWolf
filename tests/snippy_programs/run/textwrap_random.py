# textwrap over random texts and options, checked against CPython: words with hyphens and
# em-dashes, long words, punctuation and sentence ends, tabs and every kind of whitespace,
# non-ASCII letters and digits, at widths from 1 to 40, with every TextWrapper option mixed; and
# dedent and indent over random lines.
import random
import sys
import textwrap as tw

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 7)

WORDS = ["a", "an", "the", "word", "hello", "world", "supercalifragilistic", "antidisestablishment", "well-known",
         "e-mail", "self-contained", "x--y", "--", "-", "---", "1-2", "12-34", "ab-cd-ef", "a-b-c-d", "re-re-entry",
         "naïve", "café", "日本語", "über-cool", "end.", "Hi!", "ok?", '"No."', "'x.'", "Mr.", "a_b-c", "²-ab",
         "foo—bar", "--lead", "trail--", "a--b--c", "x-", "-y", "9-a", "a-9", "q?--r", "w!--v", "x,--y", "Ωμέγα-άλφα",
         "😀", "😀-😀", "ß-ẞ", "1½-2", "x1-y2", "abc.", "e.g.", "U.S.A.", "it's", "(paren)", "[br-acket]"]
SEPS = [" ", " ", " ", " ", "  ", "\t", "\n", " \t ", "\x0b", "\x0c", "\r", " ", "　", "   ", "\n\n", "\t\t"]
INDENTS = ["", "", "", "> ", "  ", "*", "....", "long indent "]
PLACEHOLDERS = [" [...]", "...", "", " ~", "  …", "[..]  "]

def text():
    n = rng.randint(0, 14)
    parts = []
    if rng.random() < 0.2:
        parts.append(rng.choice(SEPS))
    for i in range(n):
        if i:
            parts.append(rng.choice(SEPS))
        parts.append(rng.choice(WORDS))
    if rng.random() < 0.2:
        parts.append(rng.choice(SEPS))
    return "".join(parts)

def options():
    kw = {}
    for name in ["expand_tabs", "replace_whitespace", "fix_sentence_endings", "break_long_words", "drop_whitespace",
                 "break_on_hyphens"]:
        if rng.random() < 0.3:
            kw[name] = rng.random() < 0.5
    if rng.random() < 0.3:
        kw["initial_indent"] = rng.choice(INDENTS)
    if rng.random() < 0.3:
        kw["subsequent_indent"] = rng.choice(INDENTS)
    if rng.random() < 0.2:
        kw["tabsize"] = rng.randint(0, 8)
    if rng.random() < 0.3:
        kw["max_lines"] = rng.randint(1, 4)
        if rng.random() < 0.6:
            kw["placeholder"] = rng.choice(PLACEHOLDERS)
    return kw

def show(label, f):
    try:
        r = f()
    except Exception as e:
        r = type(e).__name__ + ": " + str(e)
    print(label, repr(r))

for case in range(1300):
    s = text()
    kw = options()
    width = rng.choice([1, 2, 3, 4, 5, 6, 8, 10, 12, 15, 20, 25, 30, 40])
    # An indent longer than the width can make CPython's wrap loop for ever (an empty piece of
    # a cut word that never fits); such widths are left to textwrap_cases.py's safe texts.
    width = max(width, len(kw.get("initial_indent", "")), len(kw.get("subsequent_indent", "")))
    show(f"{case} {width} {s!r} {kw}", lambda: tw.wrap(s, width, **kw))

# Chunks: width 1 with words kept whole and whitespace kept gives each chunk a line.
for case in range(300):
    s = text()
    show(f"chunks {s!r}", lambda: tw.wrap(s, 1, break_long_words=False, drop_whitespace=False, expand_tabs=False,
                                         replace_whitespace=False, break_on_hyphens=rng.random() < 0.8))

for case in range(200):
    s = text()
    width = rng.randint(3, 30)
    show(f"shorten {width} {s!r}", lambda: tw.shorten(s, width, placeholder=rng.choice(PLACEHOLDERS)))

LEADS = ["", " ", "  ", "    ", "\t", "\t ", " \t", "\x0c", " "]
BODIES = ["x", "abc", "", " ", "  y  ", "\t", "z\r", "\x0b", "　"]
for case in range(300):
    lines = [rng.choice(LEADS) + rng.choice(LEADS) + rng.choice(BODIES) for i in range(rng.randint(0, 5))]
    s = "\n".join(lines)
    if rng.random() < 0.3:
        s += "\n"
    show(f"dedent {s!r}", lambda: tw.dedent(s))
    show(f"indent {s!r}", lambda: (tw.indent(s, "| "), tw.indent(s, "+", lambda line: len(line) % 2 == 0)))
