# difflib over random inputs, checked against CPython line for line: SequenceMatcher's matching
# blocks, opcodes, grouped opcodes, ratios and longest matches (junk, and autojunk's popular items
# in sequences of 200 and more), ndiff on lines that are nearly alike (the "?" lines, tabs, junk),
# unified and context diffs, restore, and close matches.
import difflib
import random

rng = random.Random(11)

def word(alphabet, lo, hi):
    return "".join(rng.choice(alphabet) for _ in range(rng.randint(lo, hi)))

def junkOf(chars):
    return None if not chars else (lambda c: c in chars)

for trial in range(150):
    alphabet = rng.choice(["ab", "abc", "abcd ", "abcdefgh", "xy z"])
    a = word(alphabet, 0, 30)
    b = word(alphabet, 0, 30)
    if trial % 5 == 0:
        b = a[:rng.randint(0, len(a))] + word(alphabet, 0, 5) + a[rng.randint(0, len(a)):]
    junk = rng.choice(["", "", " ", "a", "bz"])
    s = difflib.SequenceMatcher(junkOf(junk), a, b, autojunk=rng.random() < 0.5)
    print(repr(a), repr(b), repr(junk))
    print(" ", s.get_matching_blocks())
    print(" ", s.get_opcodes())
    print(" ", [list(g) for g in s.get_grouped_opcodes(rng.randint(0, 3))])
    print(" ", repr(s.ratio()), repr(s.quick_ratio()), repr(s.real_quick_ratio()), sorted(s.bjunk), sorted(s.bpopular))
    for _ in range(3):
        alo = rng.randint(0, len(a)); ahi = rng.randint(alo, len(a))
        blo = rng.randint(0, len(b)); bhi = rng.randint(blo, len(b))
        print(" ", (alo, ahi, blo, bhi), s.find_longest_match(alo, ahi, blo, bhi))

# Long sequences: autojunk's popular items (more than 1% of 200 or more), with and without junk.
for trial in range(20):
    n = rng.choice([150, 199, 200, 201, 260, 400])
    common = rng.choice(["e", "ee", "e "])
    def longOne():
        return "".join(rng.choice(common) if rng.random() < 0.3 else rng.choice("abcdefghijklmnopqrstuvwxyz") for _ in range(n))
    a = longOne()
    b = a[: n // 3] + longOne()[: n // 4] + a[n // 2 :] if trial % 2 else longOne()
    for auto in [True, False]:
        s = difflib.SequenceMatcher(junkOf(rng.choice(["", " ", "q"])), a, b, autojunk=auto)
        print(n, auto, len(b), sorted(s.bpopular), sorted(s.bjunk), s.get_matching_blocks()[:12], len(s.get_opcodes()), repr(s.ratio()))
    s = difflib.SequenceMatcher(None, list(a), list(b))
    print(" list", s.get_opcodes()[:8])

# ndiff: lines nearly alike, so that close pairs are found and marked.
words = ["alpha", "beta", "gamma", "delta", "\tindented", "  spaced  ", "#", "", "x = 1", "x == 1", "print(x)", "print(y)", "tab\there"]
def edit(line):
    k = rng.random()
    if not line or k < 0.3:
        return line
    i = rng.randint(0, len(line) - 1)
    if k < 0.55:
        return line[:i] + rng.choice("xyz \t") + line[i + 1 :]
    if k < 0.75:
        return line[:i] + line[i + 1 :]
    if k < 0.9:
        return line[:i] + rng.choice("abc#\t ") + line[i:]
    return rng.choice(words)
for trial in range(100):
    a = [rng.choice(words) + "\n" for _ in range(rng.randint(0, 9))]
    b = [edit(line[:-1]) + "\n" for line in a if rng.random() < 0.85]
    for _ in range(rng.randint(0, 2)):
        b.insert(rng.randint(0, len(b)), rng.choice(words) + "\n")
    if trial % 4 == 1:
        rng.shuffle(b)
    lj = rng.choice([None, difflib.IS_LINE_JUNK])
    cj = rng.choice([difflib.IS_CHARACTER_JUNK, None, lambda c: c in "x"])
    d = list(difflib.ndiff(a, b, lj, cj))
    print(repr("".join(d)))
    assert list(difflib.restore(d, 1)) == a and list(difflib.restore(d, 2)) == b
    n = rng.randint(0, 3)
    print(repr("".join(difflib.unified_diff(a, b, "old", "new", "t1", "t2" if trial % 2 else "", n=n))))
    print(repr("".join(difflib.context_diff(a, b, "old", "new", "" if trial % 3 else "t1", "t2", n=n))))
    lines = [l[:-1] for l in a]
    print(repr(list(difflib.unified_diff(lines, [l[:-1] for l in b], lineterm="", n=n))))
    print(repr(list(difflib.context_diff(lines, [l[:-1] for l in b], lineterm=""))))

# Close matches.
vocab = [word("aeiourst", 2, 8) for _ in range(60)]
for trial in range(60):
    w = word("aeiourst", 1, 8)
    print(w, difflib.get_close_matches(w, vocab, n=rng.randint(1, 5), cutoff=rng.choice([0.0, 0.3, 0.6, 0.8])))

# The order of what difflib asks of junk functions: functions that log what they are asked.
calls = []
class Tok:
    def __init__(self, v):
        self.v = v
    def __eq__(self, other):
        calls.append(f"{self.v}={other.v}")
        return self.v == other.v
    def __hash__(self):
        calls.append("h" + self.v)
        return hash(self.v)
    def __repr__(self):
        return self.v
for trial in range(60):
    a = [Tok(c) for c in word("abcd", 0, 10)]
    b = [Tok(c) for c in word("abcd", 0, 10)]
    calls.clear()
    s = difflib.SequenceMatcher(lambda t: calls.append("j" + t.v) or t.v == "d", a, b)
    # (Not the order of == and hash: Snippy's dicts ask them at other times than CPython's.)
    print(s.get_opcodes(), " ".join(c for c in calls if c.startswith("j")))
    calls.clear()
for trial in range(60):
    a = [rng.choice(words) + "\n" for _ in range(rng.randint(0, 6))]
    b = [edit(line[:-1]) + "\n" for line in a]
    d = list(difflib.ndiff(a, b, lambda l: calls.append("L" + repr(l)) or l.strip() == "", lambda c: calls.append("C" + repr(c)) or c == " "))
    print(repr("".join(d)), " ".join(calls))
    calls.clear()
