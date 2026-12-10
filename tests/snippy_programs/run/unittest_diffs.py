# What assertEqual and the asserts like it say where things differ: the diffs of strings (one
# line and many), lists, tuples, other sequences, dicts and sets; long reprs shortened, over a
# random spread of lengths and common beginnings; maxDiff, and the messages with msg given.
import random
import unittest

class Case(unittest.TestCase):
    def runTest(self):
        pass

t = Case()

def message(f):
    try:
        f()
    except AssertionError as e:
        return str(e)
    except Exception as e:
        return type(e).__name__ + ": " + str(e)
    return "no failure"

def check(label, f):
    print("--", label)
    print(message(f))

# ---- strings ----
check("one line", lambda: t.assertEqual("one line", "one lime"))
check("lines", lambda: t.assertEqual("one\ntwo\nthree\n", "one\nto\nthree\n"))
check("lines no end", lambda: t.assertEqual("one\ntwo", "one\ntwo\nthree"))
check("first ends", lambda: t.assertEqual("a\nb\n", "a\nc"))
check("second ends", lambda: t.assertEqual("a\nb", "a\nc\n"))
check("first empty", lambda: t.assertEqual("", "abc"))
check("second empty", lambda: t.assertEqual("abc\n", ""))
check("first empty lines", lambda: t.assertEqual("", "a\nb"))
check("only line ends", lambda: t.assertEqual("\n", "\n\n"))
print("-- crlf", repr(message(lambda: t.assertEqual("a\r\nb", "a\nb"))))
print("-- cr", repr(message(lambda: t.assertEqual("a\rb\n", "a\nb\n"))))
print("-- ls", repr(message(lambda: t.assertEqual("x y", "x\ny"))))
check("tabs", lambda: t.assertEqual("a\tb", "a    b"))
check("unicode", lambda: t.assertEqual("café", "cafe"))
check("long one line", lambda: t.assertEqual("a" * 100, "a" * 99 + "b"))
check("long both", lambda: t.assertEqual("x" * 50 + "abc" + "y" * 50, "x" * 50 + "abd" + "y" * 50))
check("msg", lambda: t.assertEqual("abc", "abd", "words"))
check("multiline msg", lambda: t.assertMultiLineEqual("a\nb", "a\nc", "msg here"))
check("multiline not str", lambda: t.assertMultiLineEqual(1, "x"))
check("multiline not str 2", lambda: t.assertMultiLineEqual("x", b"x"))
check("multiline equal", lambda: t.assertMultiLineEqual("same\n", "same\n"))
check("very long", lambda: t.assertEqual("a" * 70000, "a" * 69999 + "b"))
check("very long lines", lambda: t.assertEqual("ab\n" * 30000, "ab\n" * 29999 + "ac\n"))
check("many lines", lambda: t.assertEqual("\n".join(str(i) for i in range(100)), "\n".join(str(i) for i in range(1, 101))))

# ---- lists and tuples ----
check("list element", lambda: t.assertEqual([1, 2, 3], [1, 2, 4]))
check("list longer", lambda: t.assertEqual([1, 2], [1, 2, 3]))
check("list shorter", lambda: t.assertEqual([1, 2, 3, 4], [1, 2]))
check("list empty", lambda: t.assertEqual([], [1]))
check("list nested", lambda: t.assertEqual([[1, 2], {"a": 1}], [[1, 2], {"a": 2}]))
check("list long items", lambda: t.assertEqual(["x" * 100, 1], ["x" * 100, 2]))
check("list long differing", lambda: t.assertEqual(["x" * 100 + "a"], ["x" * 100 + "b"]))
check("list many", lambda: t.assertEqual(list(range(30)), list(range(30)) + [99]))
check("list msg", lambda: t.assertListEqual([1], [2], "lists"))
check("list not list", lambda: t.assertListEqual((1,), [1]))
check("list not list 2", lambda: t.assertListEqual([1], "x"))
check("tuple", lambda: t.assertEqual((1, 2, 3), (1,)))
check("tuple element", lambda: t.assertTupleEqual((1, "a"), (1, "b")))
check("tuple not tuple", lambda: t.assertTupleEqual([1], (1,)))
check("sequence", lambda: t.assertSequenceEqual([1, 2], (1, 3)))
check("sequence same", lambda: t.assertSequenceEqual([1, 2], (1, 2)))
check("sequence typed", lambda: t.assertSequenceEqual([1, 2], [1, 3], seq_type=list))
check("sequence typed bad", lambda: t.assertSequenceEqual([1], (1,), seq_type=list))
check("sequence typed bad 2", lambda: t.assertSequenceEqual((1,), [1], seq_type=tuple))
check("sequence no length", lambda: t.assertSequenceEqual(5, [1]))
check("sequence no length 2", lambda: t.assertSequenceEqual([1], 5))
check("sequence str", lambda: t.assertSequenceEqual("abc", "abd"))
check("sequence range", lambda: t.assertSequenceEqual(range(3), range(4)))
check("sequence msg", lambda: t.assertSequenceEqual([1], [2], "seq"))
check("sequence unhashable", lambda: t.assertSequenceEqual([[1]], [[2]]))

class Unindexable:
    def __len__(self):
        return 2
    def __eq__(self, other):
        return False
    def __repr__(self):
        return "Unindexable()"
check("sequence unindexable", lambda: t.assertSequenceEqual(Unindexable(), [1, 2]))
check("sequence unindexable 2", lambda: t.assertSequenceEqual([1, 2], Unindexable()))
check("sequence unindexable 3", lambda: t.assertSequenceEqual([1, 2, 3], Unindexable()))

# ---- dicts ----
check("dict", lambda: t.assertEqual({"a": 1, "b": [1, 2]}, {"a": 1, "b": [1, 3]}))
check("dict keys", lambda: t.assertEqual({"a": 1}, {"b": 1}))
check("dict empty", lambda: t.assertEqual({}, {"k": "v"}))
check("dict big", lambda: t.assertEqual({i: str(i) * 5 for i in range(20)}, {i: str(i) * 5 for i in range(1, 21)}))
check("dict msg", lambda: t.assertDictEqual({1: 2}, {1: 3}, "dicts"))
check("dict not dict", lambda: t.assertDictEqual([], {}))
check("dict not dict 2", lambda: t.assertDictEqual({}, []))
check("dict long", lambda: t.assertEqual({"k": "v" * 100}, {"k": "w" * 100}))

# ---- sets ----
check("set", lambda: t.assertEqual({1, 2, 3}, {2, 3, 4}))
check("set first only", lambda: t.assertEqual({1, 2}, {2}))
check("set second only", lambda: t.assertSetEqual({2}, {2, "x"}))
check("set frozen", lambda: t.assertSetEqual(frozenset([1]), {1}))
check("set msg", lambda: t.assertSetEqual({1}, {2}, "sets"))
check("set not set", lambda: t.assertSetEqual([1], {1}))
check("set not set 2", lambda: t.assertSetEqual({1}, [1]))
check("set not set 3", lambda: t.assertSetEqual({1}, 5))
check("set strings", lambda: t.assertEqual({"a"}, {"b"}))

# ---- maxDiff ----
t.maxDiff = 20
check("maxDiff list", lambda: t.assertEqual(list(range(10)), list(range(11))))
check("maxDiff str", lambda: t.assertEqual("a\nb\nc\nd\n", "a\nb\nx\nd\n"))
check("maxDiff dict", lambda: t.assertEqual({1: 1, 2: 2}, {1: 1, 2: 3}))
check("maxDiff count", lambda: t.assertCountEqual([1, 2, 3, 4], [5, 6, 7, 8]))
check("maxDiff set", lambda: t.assertEqual({1, 2, 3, 4}, {5, 6, 7, 8}))
t.maxDiff = 0
check("maxDiff 0", lambda: t.assertEqual([1], [2]))
t.maxDiff = None
check("maxDiff None", lambda: t.assertEqual(list(range(3)), list(range(4))))
check("maxDiff None many", lambda: t.assertEqual(list(range(60)), list(range(1, 61))))
t.maxDiff = 640
t.longMessage = False
check("short list", lambda: t.assertEqual([1], [2], "only"))
check("short str", lambda: t.assertEqual("a\nb", "a\nc", "only"))
check("short dict", lambda: t.assertEqual({1: 2}, {1: 3}, "only"))
t.longMessage = True

# ---- long reprs shortened: random lengths and common beginnings ----
rng = random.Random(7)
for i in range(120):
    common = rng.choice([0, 1, 3, 5, 10, 20, 40, 60, 75, 80, 90, 120, 200])
    rest1 = rng.choice([0, 1, 3, 5, 8, 12, 20, 40, 60, 80, 100])
    rest2 = rng.choice([0, 1, 3, 5, 8, 12, 20, 40, 60, 80, 100])
    head = "".join(rng.choice("abc") for _ in range(common))
    a = head + "x" + "".join(rng.choice("de") for _ in range(rest1))
    b = head + "y" + "".join(rng.choice("fg") for _ in range(rest2))
    kind = rng.choice(["str", "list", "bytes", "tuple"])
    if kind == "str":
        text = message(lambda: t.assertEqual(a, b)).split("\n")[0]
    elif kind == "list":
        text = message(lambda: t.assertEqual([a, 1], [b, 1])).split("\n")
        text = " | ".join(text[:5])
    elif kind == "bytes":
        text = message(lambda: t.assertEqual(a.encode(), b.encode()))
    else:
        text = message(lambda: t.assertEqual((1, a), (1, b))).split("\n")
        text = " | ".join(text[:5])
    print(i, kind, common, rest1, rest2, text)
