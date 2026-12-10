# unittest's asserts, one by one: each passing and failing, its standard message, the msg
# argument with longMessage on and off, a failureException of the program's own, the type
# equality functions, and the errors a wrong call raises.
import unittest
import re
import collections

class Case(unittest.TestCase):
    def runTest(self):
        pass

t = Case()

def show(*parts):
    print(re.sub(r"0x[0-9a-f]+", "0x?", " ".join(str(p) for p in parts)))

def check(label, f):
    try:
        r = f()
    except AssertionError as e:
        show(label, "| AssertionError:", str(e))
        return
    except Exception as e:
        print(label, "|", type(e).__name__ + ":", str(e))
        return
    print(label, "| ok", "" if r is None else repr(r))

class Odd:
    def __repr__(self):
        raise ValueError("no repr")
    def __eq__(self, other):
        return False
    __hash__ = object.__hash__

class Long:
    def __repr__(self):
        return "L" * 120

# ---- truth and identity ----
check("assertTrue 1", lambda: t.assertTrue(1))
check("assertTrue []", lambda: t.assertTrue([]))
check("assertTrue msg", lambda: t.assertTrue(0, "zero"))
check("assertTrue kw", lambda: t.assertTrue(expr="", msg="empty"))
check("assertFalse 0", lambda: t.assertFalse(0))
check("assertFalse [1]", lambda: t.assertFalse([1]))
check("assertFalse long", lambda: t.assertFalse("x" * 100))
check("assertIs", lambda: t.assertIs(None, None))
check("assertIs fail", lambda: t.assertIs([], []))
check("assertIs fail msg", lambda: t.assertIs(1, 2, "ids"))
check("assertIsNot", lambda: t.assertIsNot([], []))
check("assertIsNot fail", lambda: t.assertIsNot(None, None))
check("assertIsNone", lambda: t.assertIsNone(None))
check("assertIsNone fail", lambda: t.assertIsNone("x"))
check("assertIsNone fail long", lambda: t.assertIsNone("y" * 90))
check("assertIsNotNone", lambda: t.assertIsNotNone(0))
check("assertIsNotNone fail", lambda: t.assertIsNotNone(None, "must be"))

# ---- equality ----
check("assertEqual", lambda: t.assertEqual(1, 1.0))
check("assertEqual int", lambda: t.assertEqual(1, 2))
check("assertEqual mixed", lambda: t.assertEqual(1, "1"))
check("assertEqual msg", lambda: t.assertEqual(1, 2, "numbers"))
check("assertEqual msg obj", lambda: t.assertEqual(1, 2, msg=[1, 2]))
check("assertEqual None/0", lambda: t.assertEqual(None, 0))
check("assertEqual odd repr", lambda: t.assertEqual(Odd(), 1))
check("assertEqual long repr", lambda: t.assertEqual(Long(), 1))
check("assertEqual bytes", lambda: t.assertEqual(b"abc", b"abd"))
check("assertEqual float", lambda: t.assertEqual(0.1 + 0.2, 0.3))
check("assertEqual list/tuple", lambda: t.assertEqual([1], (1,)))
check("assertEqual str/bytes", lambda: t.assertEqual("a", b"a"))
check("assertNotEqual", lambda: t.assertNotEqual(1, 2))
check("assertNotEqual fail", lambda: t.assertNotEqual(1, 1.0))
check("assertNotEqual fail msg", lambda: t.assertNotEqual("a", "a", "same"))
check("assertNotEqual long", lambda: t.assertNotEqual("q" * 100, "q" * 100))

# ---- almost ----
check("assertAlmostEqual", lambda: t.assertAlmostEqual(1.00000001, 1.0))
check("assertAlmostEqual fail", lambda: t.assertAlmostEqual(1.0, 1.1))
check("assertAlmostEqual places", lambda: t.assertAlmostEqual(1.0, 1.04, places=1))
check("assertAlmostEqual places fail", lambda: t.assertAlmostEqual(1.0, 1.06, places=1))
check("assertAlmostEqual places 0", lambda: t.assertAlmostEqual(1.0, 1.6, 0))
check("assertAlmostEqual delta", lambda: t.assertAlmostEqual(10, 12, delta=2))
check("assertAlmostEqual delta fail", lambda: t.assertAlmostEqual(10, 13, delta=2))
check("assertAlmostEqual delta float", lambda: t.assertAlmostEqual(1.0, 1.5, delta=0.25, msg="close"))
check("assertAlmostEqual both", lambda: t.assertAlmostEqual(1, 2, places=1, delta=1))
check("assertAlmostEqual equal both", lambda: t.assertAlmostEqual(1, 1, places=1, delta=1))
check("assertAlmostEqual inf", lambda: t.assertAlmostEqual(float("inf"), float("inf")))
check("assertAlmostEqual nan", lambda: t.assertAlmostEqual(float("nan"), float("nan")))
check("assertAlmostEqual str", lambda: t.assertAlmostEqual("a", "b"))
check("assertAlmostEqual complex", lambda: t.assertAlmostEqual(1 + 1j, 1 + 1.0000001j))
check("assertAlmostEqual negative", lambda: t.assertAlmostEqual(-5.0, -5.5))
check("assertNotAlmostEqual", lambda: t.assertNotAlmostEqual(1.0, 1.1))
check("assertNotAlmostEqual fail", lambda: t.assertNotAlmostEqual(1.0, 1.00000001))
check("assertNotAlmostEqual same", lambda: t.assertNotAlmostEqual(3, 3))
check("assertNotAlmostEqual places", lambda: t.assertNotAlmostEqual(1.0, 1.04, places=1))
check("assertNotAlmostEqual delta", lambda: t.assertNotAlmostEqual(10, 12, delta=1))
check("assertNotAlmostEqual delta fail", lambda: t.assertNotAlmostEqual(10, 12, delta=3))
check("assertNotAlmostEqual delta same", lambda: t.assertNotAlmostEqual(5, 5, delta=3))
check("assertNotAlmostEqual both", lambda: t.assertNotAlmostEqual(1, 2, places=1, delta=1))

# ---- order ----
check("assertLess", lambda: t.assertLess(1, 2))
check("assertLess fail", lambda: t.assertLess(2, 1))
check("assertLess eq", lambda: t.assertLess(2, 2, "order"))
check("assertLess types", lambda: t.assertLess(1, "a"))
check("assertLessEqual", lambda: t.assertLessEqual(2, 2))
check("assertLessEqual fail", lambda: t.assertLessEqual(3, 2))
check("assertGreater", lambda: t.assertGreater("b", "a"))
check("assertGreater fail", lambda: t.assertGreater([1], [2]))
check("assertGreaterEqual", lambda: t.assertGreaterEqual(2, 2))
check("assertGreaterEqual fail", lambda: t.assertGreaterEqual({1}, {1, 2}))
check("assertGreater long", lambda: t.assertGreater("a" * 50, "b" * 50))

# ---- membership ----
check("assertIn", lambda: t.assertIn(1, [1, 2]))
check("assertIn fail", lambda: t.assertIn(3, [1, 2]))
check("assertIn str", lambda: t.assertIn("x", "abc", "letters"))
check("assertIn dict", lambda: t.assertIn("k", {"a": 1}))
check("assertIn long", lambda: t.assertIn(0, list(range(1, 60))))
check("assertIn not container", lambda: t.assertIn(1, 5))
check("assertNotIn", lambda: t.assertNotIn(3, [1, 2]))
check("assertNotIn fail", lambda: t.assertNotIn(1, [1, 2]))
check("assertNotIn fail str", lambda: t.assertNotIn("b", "abc"))

# ---- instances, classes, attributes ----
check("assertIsInstance", lambda: t.assertIsInstance(1, int))
check("assertIsInstance fail", lambda: t.assertIsInstance(1, str))
check("assertIsInstance tuple fail", lambda: t.assertIsInstance(1, (str, list)))
check("assertIsInstance msg", lambda: t.assertIsInstance("s", int, "kind"))
check("assertIsInstance bad cls", lambda: t.assertIsInstance(1, 5))
check("assertNotIsInstance", lambda: t.assertNotIsInstance(1, str))
check("assertNotIsInstance fail", lambda: t.assertNotIsInstance(True, int))
check("assertNotIsInstance tuple fail", lambda: t.assertNotIsInstance(True, (str, int, bool)))
check("assertIsSubclass", lambda: t.assertIsSubclass(bool, int))
check("assertIsSubclass tuple", lambda: t.assertIsSubclass(bool, (str, int)))
check("assertIsSubclass fail", lambda: t.assertIsSubclass(int, str))
check("assertIsSubclass tuple fail", lambda: t.assertIsSubclass(int, (str, bytes)))
check("assertIsSubclass not class", lambda: t.assertIsSubclass(1, int))
check("assertIsSubclass bad sup", lambda: t.assertIsSubclass(int, 1))
check("assertNotIsSubclass", lambda: t.assertNotIsSubclass(int, str))
check("assertNotIsSubclass fail", lambda: t.assertNotIsSubclass(bool, int))
check("assertNotIsSubclass tuple fail", lambda: t.assertNotIsSubclass(bool, (str, int)))
check("assertNotIsSubclass not class", lambda: t.assertNotIsSubclass("x", int))
check("assertHasAttr", lambda: t.assertHasAttr("s", "upper"))
check("assertHasAttr fail", lambda: t.assertHasAttr("s", "nope"))
check("assertHasAttr type fail", lambda: t.assertHasAttr(int, "nope"))
check("assertHasAttr module fail", lambda: t.assertHasAttr(re, "nope"))
check("assertHasAttr msg", lambda: t.assertHasAttr(Case, "zzz", "attr"))
check("assertNotHasAttr", lambda: t.assertNotHasAttr("s", "nope"))
check("assertNotHasAttr fail", lambda: t.assertNotHasAttr("s", "upper"))
check("assertNotHasAttr type fail", lambda: t.assertNotHasAttr(str, "upper"))
check("assertNotHasAttr module fail", lambda: t.assertNotHasAttr(re, "compile"))
check("assertNotHasAttr instance", lambda: t.assertNotHasAttr(t, "assertTrue"))

# ---- regular expressions ----
check("assertRegex", lambda: t.assertRegex("hello world", r"wor"))
check("assertRegex fail", lambda: t.assertRegex("hello", r"\d+"))
check("assertRegex compiled", lambda: t.assertRegex("abc", re.compile("z")))
check("assertRegex bytes", lambda: t.assertRegex(b"abc", b"z"))
check("assertRegex empty", lambda: t.assertRegex("abc", ""))
check("assertRegex msg", lambda: t.assertRegex("abc", "q", "pattern"))
check("assertNotRegex", lambda: t.assertNotRegex("hello", r"\d"))
check("assertNotRegex fail", lambda: t.assertNotRegex("abc123def", r"\d+"))
check("assertNotRegex compiled", lambda: t.assertNotRegex("abc", re.compile("b")))
check("assertNotRegex empty", lambda: t.assertNotRegex("abc", ""))

# ---- starts and ends ----
check("assertStartsWith", lambda: t.assertStartsWith("hello", "he"))
check("assertStartsWith fail", lambda: t.assertStartsWith("hello", "lo"))
check("assertStartsWith tuple fail", lambda: t.assertStartsWith("hello", ("x", "y")))
check("assertStartsWith bytes", lambda: t.assertStartsWith(b"hello", b"x"))
check("assertStartsWith mixed", lambda: t.assertStartsWith(b"hello", "h"))
check("assertStartsWith mixed2", lambda: t.assertStartsWith("hello", b"h"))
check("assertStartsWith int", lambda: t.assertStartsWith(5, "h"))
check("assertStartsWith long", lambda: t.assertStartsWith("x" * 100, "y"))
check("assertNotStartsWith", lambda: t.assertNotStartsWith("hello", "x"))
check("assertNotStartsWith fail", lambda: t.assertNotStartsWith("hello", "he"))
check("assertNotStartsWith tuple fail", lambda: t.assertNotStartsWith("hello", ("x", "hel", "h")))
check("assertEndsWith", lambda: t.assertEndsWith("hello", ("x", "lo")))
check("assertEndsWith fail", lambda: t.assertEndsWith("hello", "he", "ending"))
check("assertEndsWith list", lambda: t.assertEndsWith([1, 2], "h"))
check("assertNotEndsWith", lambda: t.assertNotEndsWith("hello", "x"))
check("assertNotEndsWith fail", lambda: t.assertNotEndsWith("hello", "llo"))
check("assertNotEndsWith bytes fail", lambda: t.assertNotEndsWith(bytearray(b"ab"), b"b"))

# ---- counts ----
check("assertCountEqual", lambda: t.assertCountEqual([1, 2, 2, 3], [3, 2, 1, 2]))
check("assertCountEqual fail", lambda: t.assertCountEqual([1, 2, 2], [1, 1, 2]))
check("assertCountEqual extra", lambda: t.assertCountEqual("aab", "abc"))
check("assertCountEqual unhashable", lambda: t.assertCountEqual([[1], [2], [2]], [[2], [3], [1]]))
check("assertCountEqual unhashable ok", lambda: t.assertCountEqual([[1], {2: 3}], [{2: 3}, [1]]))
check("assertCountEqual iterators", lambda: t.assertCountEqual(iter([1, 2]), (x for x in [2, 1])))
check("assertCountEqual msg", lambda: t.assertCountEqual([1], [2], "counts"))
check("assertCountEqual many", lambda: t.assertCountEqual(list(range(30)), list(range(5, 40))))

# ---- the messages: msg, longMessage, a class of failures of one's own ----
class Quiet(unittest.TestCase):
    longMessage = False
    def runTest(self):
        pass
q = Quiet()
check("short msg", lambda: q.assertEqual(1, 2, "only this"))
check("short no msg", lambda: q.assertEqual(1, 2))
check("short empty msg", lambda: q.assertEqual(1, 2, ""))
check("short assertIn", lambda: q.assertIn(1, [], "in"))
check("short assertTrue", lambda: q.assertTrue(False, "true"))
check("long empty msg", lambda: t.assertEqual(1, 2, ""))
check("long msg 0", lambda: t.assertEqual(1, 2, 0))
check("long msg percent", lambda: t.assertEqual(1, 2, "100% %s"))
check("long msg tuple", lambda: t.assertEqual(1, 2, (1, 2)))

class MyFailure(Exception):
    pass
class Own(unittest.TestCase):
    failureException = MyFailure
    def runTest(self):
        pass
o = Own()
try:
    o.assertEqual(1, 2)
except MyFailure as e:
    print("own failure:", type(e).__name__, e)
try:
    o.fail("by hand")
except MyFailure as e:
    print("own fail:", type(e).__name__, e)
try:
    o.assertRaises(KeyError, lambda: None)
except MyFailure as e:
    print("own raises:", type(e).__name__, e)
check("fail", lambda: t.fail())
check("fail msg", lambda: t.fail("why"))
check("fail obj", lambda: t.fail(42))

# ---- type equality functions ----
class Point:
    def __init__(self, x):
        self.x = x
    def __eq__(self, other):
        return self.x == other.x
    def __repr__(self):
        return "Point(%d)" % self.x

class WithFunc(unittest.TestCase):
    def runTest(self):
        pass
    def assertPointEqual(self, a, b, msg=None):
        if a.x != b.x:
            raise self.failureException("points differ by %d" % (a.x - b.x))
w = WithFunc()
w.addTypeEqualityFunc(Point, "assertPointEqual")
check("type func name", lambda: w.assertEqual(Point(1), Point(3)))
w.addTypeEqualityFunc(Point, lambda a, b, msg=None: print("compared", a, b, msg))
check("type func callable", lambda: w.assertEqual(Point(1), Point(3), "m"))
check("type func other type", lambda: w.assertEqual(Point(1), 5))

class MyList(list):
    pass
class MyDict(dict):
    pass
check("list subclass", lambda: t.assertEqual(MyList([1, 2]), MyList([1, 3])))
check("list vs subclass", lambda: t.assertEqual([1, 2], MyList([1, 3])))
check("dict subclass", lambda: t.assertEqual(MyDict(a=1), MyDict(a=2)))
check("frozenset", lambda: t.assertEqual(frozenset([1]), frozenset([2])))
check("set vs frozenset", lambda: t.assertEqual({1}, frozenset([2])))
check("str", lambda: t.assertEqual("abc", "abd"))
check("ordered dict", lambda: t.assertEqual(collections.OrderedDict(a=1), collections.OrderedDict(a=2)))

# ---- wrong calls ----
check("assertEqual one arg", lambda: t.assertEqual(1))
check("assertEqual too many", lambda: t.assertEqual(1, 1, "m", 4))
check("assertEqual bad kw", lambda: t.assertEqual(1, 1, mesg="x"))
check("assertTrue none", lambda: t.assertTrue())
check("assertIn kw", lambda: t.assertIn(member=1, container=[1]))
check("assertIsNone kw", lambda: t.assertIsNone(obj=None))
check("assertAlmostEqual kw", lambda: t.assertAlmostEqual(first=1.0, second=1.0, places=3))
check("assertDictEqual kw", lambda: t.assertDictEqual(d1={}, d2={}))
check("assertRegex kw", lambda: t.assertRegex(text="abc", expected_regex="b"))
check("assertCountEqual kw", lambda: t.assertCountEqual(first=[1], second=[1]))
check("assertSequenceEqual kw", lambda: t.assertSequenceEqual(seq1=[1], seq2=[1], seq_type=list))
check("fail kw", lambda: t.fail(msg="kw"))
check("skipTest", lambda: t.skipTest("reason"))
try:
    t.skipTest("why not")
except unittest.SkipTest as e:
    print("SkipTest", repr(e), e.args)
print(t.failureException, t.longMessage, t.maxDiff, Case.maxDiff)
print(issubclass(unittest.SkipTest, Exception), unittest.SkipTest.__mro__[1:])
