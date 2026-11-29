# difflib: SequenceMatcher on strings, lists and other hashable items (junk, autojunk, the
# attributes it keeps), Match, the three ratios, opcodes and their groups, get_close_matches,
# Differ and ndiff (character marks, tabs kept, junk), unified_diff and context_diff (dates,
# context, lineterm), restore, IS_LINE_JUNK, IS_CHARACTER_JUNK, and the errors.
import difflib

s = difflib.SequenceMatcher(None, "abxcd", "abcd")
print(s.ratio(), s.quick_ratio(), s.real_quick_ratio())
print(s.get_opcodes())
print(s.get_matching_blocks(), s.matching_blocks is s.get_matching_blocks())
s = difflib.SequenceMatcher(None, "qabxcd", "abycdf")
for tag, i1, i2, j1, j2 in s.get_opcodes():
    print("{:7}   a[{}:{}] --> b[{}:{}] {!r:>8} --> {!r}".format(tag, i1, i2, j1, j2, s.a[i1:i2], s.b[j1:j2]))
m = s.find_longest_match(0, 6, 0, 6)
print(m, m.a, m.size, type(m).__name__, s.find_longest_match())
s = difflib.SequenceMatcher(lambda x: x == " ", "private Thread currentThread;", "private volatile Thread currentThread;")
print(round(s.ratio(), 3), s.bjunk, s.bpopular, sorted(s.b2j)[:5], s.b2j["T"])
print(difflib.SequenceMatcher(None, " abcd", "abcd abcd").find_longest_match(0, 5, 0, 9))
print(difflib.SequenceMatcher(lambda x: x == " ", " abcd", "abcd abcd").find_longest_match(0, 5, 0, 9))

# Popular items, and autojunk off.
b = "a" * 150 + "bcd" * 50
print(sorted(difflib.SequenceMatcher(None, "abcd" * 10, b).bpopular), round(difflib.SequenceMatcher(None, "abcd" * 10, b).ratio(), 6))
print(difflib.SequenceMatcher(None, "abcd" * 10, b, autojunk=False).bpopular, round(difflib.SequenceMatcher(None, "abcd" * 10, b, False).ratio(), 6))

# Lists, tuples, numbers (1 == 1.0 == True), and the sequences changed.
s = difflib.SequenceMatcher(None, [1, 2, 3, 4, 5], (1.0, 3, 4, True, 6))
print(s.get_opcodes(), s.ratio())
s.set_seq2([2, 3, 4])
print(s.get_opcodes(), s.b)
s.set_seqs("kitten", "sitting")
print(s.get_opcodes(), round(s.ratio(), 4))
s.set_seq1("sitting")
print(s.ratio(), s.get_opcodes())
lines_a = ["def f():\n", "    return 1\n", "\n", "print(f())\n"]
lines_b = ["def f():\n", "    return 2\n", "\n", "\n", "print(f())\n"]
s = difflib.SequenceMatcher(difflib.IS_LINE_JUNK, lines_a, lines_b)
print(s.get_opcodes(), s.bjunk)
text_a = "\n".join("line %d" % i for i in range(30))
text_b = text_a.replace("line 5", "line five").replace("line 22\n", "")
s = difflib.SequenceMatcher(None, text_a.splitlines(), text_b.splitlines())
print(list(s.get_grouped_opcodes(1)))
print(list(difflib.SequenceMatcher(None, "", "").get_grouped_opcodes()), difflib.SequenceMatcher(None, "", "").ratio())

# Close matches.
print(difflib.get_close_matches("appel", ["ape", "apple", "peach", "puppy"]))
print(difflib.get_close_matches("wheel", ["while", "wheat", "whale", "shell", "wheels"], n=2, cutoff=0.5))
print(difflib.get_close_matches("pyhton", ["python", "pithon", "typhon", "java"], 3, 0.0))
print(difflib.get_close_matches([1, 2, 3], [[1, 2], [3, 2, 1], (1, 2, 3, 4)]))
for args in [("x", [], 0), ("x", [], 1, 1.5)]:
    try:
        difflib.get_close_matches(*args)
    except ValueError as e:
        print("ValueError:", e)

# ndiff and Differ.
a = "one\ntwo\nthree\n".splitlines(keepends=True)
b = "ore\ntree\nemu\n".splitlines(keepends=True)
diff = list(difflib.ndiff(a, b))
print("".join(diff), end="")
print("".join(difflib.restore(diff, 1)), end="")
print("".join(difflib.restore(diff, 2)), end="")
print(list(difflib.ndiff(["\tIndented line\n"], ["\tIndented lime\n"])))
d = difflib.Differ()
print(list(d.compare(["1. Beautiful is better than ugly.\n", "2. Explicit is better than implicit.\n", "3. Simple is better than complex.\n",
                      "4. Complex is better than complicated.\n"],
                     ["1. Beautiful is better than ugly.\n", "3.   Simple is better than complex.\n", "4. Complicated is better than complex.\n",
                      "5. Flat is better than nested.\n"])))
print(list(difflib.ndiff(["a b c\n"], ["a  b c\n"], charjunk=None)), list(difflib.ndiff(["a b c\n"], ["a  b c\n"])))
print(list(difflib.ndiff(["x\n", "#\n", "y\n"], ["x\n", "y\n", "#\n"], linejunk=difflib.IS_LINE_JUNK)))
print(list(difflib.ndiff(["abc"], ["xyz"])), list(difflib.ndiff([], ["new\n"])))
try:
    list(difflib.restore(diff, 3))
except ValueError as e:
    print("ValueError:", e)

# unified_diff and context_diff.
s1 = ["bacon\n", "eggs\n", "ham\n", "guido\n"]
s2 = ["python\n", "eggy\n", "hamster\n", "guido\n"]
print("".join(difflib.unified_diff(s1, s2, fromfile="before.py", tofile="after.py")), end="")
print("".join(difflib.context_diff(s1, s2, fromfile="before.py", tofile="after.py")), end="")
big1 = ["line %d\n" % i for i in range(20)]
big2 = list(big1)
big2[3] = "changed\n"
del big2[15]
print("".join(difflib.unified_diff(big1, big2, "a", "b", "2026-01-01", "2026-01-02", n=2)), end="")
print("".join(difflib.context_diff(big1, big2, "a", "b", n=1)), end="")
print(list(difflib.unified_diff(["a", "b"], ["a", "c"], lineterm="")))
print(list(difflib.unified_diff(s1, s1)), list(difflib.context_diff([], ["x\n"])), list(difflib.unified_diff([], [])))
for args in [([1], ["a"]), ("abc", ["a"]), (["a"], ["b"], 5)]:
    try:
        list(difflib.unified_diff(*args))
    except TypeError as e:
        print("TypeError:", e)

# The junk functions.
print(difflib.IS_LINE_JUNK("\n"), difflib.IS_LINE_JUNK("  #   \n"), difflib.IS_LINE_JUNK("hello\n"), difflib.IS_LINE_JUNK("x", lambda s: None))
print(difflib.IS_CHARACTER_JUNK(" "), difflib.IS_CHARACTER_JUNK("\t"), difflib.IS_CHARACTER_JUNK("\n"), difflib.IS_CHARACTER_JUNK("x", "xyz"))
print(difflib.Match(1, 2, 3), difflib.Match._fields)
