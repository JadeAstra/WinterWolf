# unittest: TestCase and its asserts (their messages, diffs of lists, dicts, sets and lines,
# longMessage, maxDiff), setUp/tearDown, class and module fixtures, cleanups, skips, expected
# failures, subTest, assertRaises/Warns/Logs as calls and as with, FunctionTestCase, TestSuite,
# TestLoader (names, prefixes, patterns, sorting), TestResult, TextTestRunner at each verbosity,
# failfast, buffer, durations, and unittest.main with its arguments. The runner's time is shown as
# T, and a traceback's frames are left out (their files differ, and CPython 3.14 draws carets).
import io
import re
import sys
import unittest
import warnings
import logging

def tidy(text):
    text = re.sub(r"in \d+\.\d+s", "in Ts", text)
    out, skipping = [], False
    for line in text.split("\n"):
        if line.startswith("Traceback (most recent call last):"):
            out.append(line)
            skipping = True
            continue
        if skipping and (line.startswith(" ") or line == ""):
            continue
        skipping = False
        out.append(line)
    return "\n".join(out)

def run(*tests, verbosity=2, **kwargs):
    stream = io.StringIO()
    suite = unittest.TestSuite()
    for t in tests:
        if isinstance(t, type):
            suite.addTests(unittest.defaultTestLoader.loadTestsFromTestCase(t))
        else:
            suite.addTest(t)
    result = unittest.TextTestRunner(stream=stream, verbosity=verbosity, **kwargs).run(suite)
    print(tidy(stream.getvalue()), end="")
    return result

def message(f):
    try:
        f()
    except AssertionError as e:
        return str(e)
    return "no failure"

# ---- A passing case, its names, and the asserts that pass ----
class Calc(unittest.TestCase):
    """The calculator's tests."""
    def setUp(self):
        self.values = [1, 2, 3]
        print("setUp", self._testMethodName)
    def tearDown(self):
        print("tearDown", self._testMethodName)
    def test_sum(self):
        """Sums are right.

        More words here."""
        self.assertEqual(sum(self.values), 6)
        self.assertTrue(self.values)
        self.assertFalse([])
        self.assertIn(2, self.values)
        self.assertNotIn(5, self.values)
        self.assertIs(None, None)
        self.assertIsNot(self.values, [1, 2, 3])
        self.assertIsNone(None)
        self.assertIsNotNone(0)
        self.assertIsInstance(1, int)
        self.assertIsInstance(1, (str, int))
        self.assertNotIsInstance(1, str)
        self.assertAlmostEqual(0.1 + 0.2, 0.3)
        self.assertAlmostEqual(1.0, 1.05, delta=0.1)
        self.assertNotAlmostEqual(1.0, 1.1)
        self.assertGreater(2, 1)
        self.assertGreaterEqual(2, 2)
        self.assertLess(1, 2)
        self.assertLessEqual(2, 2)
        self.assertNotEqual(1, 2)
        self.assertCountEqual([1, 2, 2, 3], [3, 2, 1, 2])
        self.assertRegex("hello world", r"wor")
        self.assertNotRegex("hello", r"\d")
        self.assertListEqual([1], [1])
        self.assertTupleEqual((1,), (1,))
        self.assertSetEqual({1, 2}, {2, 1})
        self.assertDictEqual({"a": 1}, {"a": 1})
        self.assertMultiLineEqual("a\nb", "a\nb")
        self.assertSequenceEqual([1, 2], (1, 2))
        self.assertIsSubclass(bool, int)
        self.assertNotIsSubclass(int, str)
        self.assertHasAttr(self, "values")
        self.assertNotHasAttr(self, "nothing")
        self.assertStartsWith("hello", "he")
        self.assertEndsWith("hello", ("x", "lo"))
        self.assertNotStartsWith("hello", "x")
        self.assertNotEndsWith("hello", "x")
    def test_raises(self):
        with self.assertRaises(ZeroDivisionError) as cm:
            1 / 0
        print("caught", type(cm.exception).__name__, cm.exception)
        self.assertRaises(KeyError, lambda: {}["k"])
        self.assertRaises(ValueError, int, "x")
        with self.assertRaisesRegex(ValueError, r"invalid literal"):
            int("y")
        with self.assertWarns(UserWarning) as w:
            warnings.warn("careful", UserWarning)
        print("warned", w.warning, w.lineno > 0)
        with self.assertWarnsRegex(DeprecationWarning, "old"):
            warnings.warn("old thing", DeprecationWarning)
        with self.assertLogs("calc", level="INFO") as logs:
            logging.getLogger("calc").info("first")
            logging.getLogger("calc.sub").warning("second")
        print("logged", logs.output, len(logs.records))
        with self.assertNoLogs("calc", level="ERROR"):
            logging.getLogger("calc").warning("not an error")
    def helper(self):
        pass

calc = Calc("test_sum")
print(calc, repr(calc), calc.id(), calc.shortDescription(), calc.countTestCases(), calc == Calc("test_sum"), calc == Calc("test_raises"))
print(Calc("test_raises").shortDescription(), hash(calc) == hash(Calc("test_sum")))
try:
    Calc("test_none")
except ValueError as e:
    print("ValueError:", e)
result = run(Calc)
print(result, result.wasSuccessful(), result.testsRun)

# ---- Failure messages ----
t = unittest.TestCase()
print(message(lambda: t.assertEqual(1, 2)))
print(message(lambda: t.assertEqual(1, 2, "with words")))
print(message(lambda: t.assertEqual("a" * 100, "a" * 99 + "b")))
print(message(lambda: t.assertEqual([1, 2, 3], [1, 2, 4])))
print(message(lambda: t.assertEqual([1, 2], [1, 2, 3])))
print(message(lambda: t.assertEqual((1, 2, 3), (1,))))
print(message(lambda: t.assertEqual({"a": 1, "b": [1, 2]}, {"a": 1, "b": [1, 3]})))
print(message(lambda: t.assertEqual({1, 2, 3}, {2, 3, 4})))
print(message(lambda: t.assertEqual("one\ntwo\nthree\n", "one\nto\nthree\n")))
print(message(lambda: t.assertEqual("one line", "one lime")))
print(message(lambda: t.assertSequenceEqual([1, 2], [1, 3], seq_type=list)))
print(message(lambda: t.assertSequenceEqual([1], (1,), seq_type=list)))
print(message(lambda: t.assertCountEqual([1, 2, 2], [1, 1, 2])))
print(message(lambda: t.assertCountEqual([[1], [2]], [[2], [3]])))
print(message(lambda: t.assertTrue(0)))
print(message(lambda: t.assertFalse("x")))
print(message(lambda: t.assertIn(5, [1, 2])))
print(message(lambda: t.assertNotIn(1, [1, 2])))
print(message(lambda: t.assertIs(1, None)))
print(message(lambda: t.assertIsNot(None, None)))
print(message(lambda: t.assertIsNone(5)))
print(message(lambda: t.assertIsNotNone(None)))
print(message(lambda: t.assertIsInstance(1, str)))
print(message(lambda: t.assertIsInstance(1, (str, list))))
print(message(lambda: t.assertNotIsInstance(1, (str, int))))
print(message(lambda: t.assertAlmostEqual(1.0, 1.1)))
print(message(lambda: t.assertAlmostEqual(1.0, 1.5, delta=0.25)))
print(message(lambda: t.assertNotAlmostEqual(1.0, 1.0 + 1e-9)))
print(message(lambda: t.assertGreater(1, 2)))
print(message(lambda: t.assertLessEqual(3, 2)))
print(message(lambda: t.assertNotEqual(1, 1)))
print(message(lambda: t.assertRegex("abc", r"\d+")))
print(message(lambda: t.assertNotRegex("abc123", r"\d+")))
print(message(lambda: t.assertRaises(ValueError, lambda: None)))
print(message(lambda: t.assertRaises(ValueError).__exit__(None, None, None)))
print(message(lambda: t.assertDictEqual([], {})))
print(message(lambda: t.assertMultiLineEqual(1, "x")))
print(message(lambda: t.assertIsSubclass(int, str)))
print(message(lambda: t.assertHasAttr(1, "nope")))
print(message(lambda: t.assertStartsWith("hello", ("x", "y"))))
print(message(lambda: t.assertEndsWith("x" * 100, "y")))
print(message(lambda: t.fail("by hand")))
print(message(lambda: t.fail()))
t.longMessage = False
print(message(lambda: t.assertEqual(1, 2, "only this")))
t.longMessage = True
t.maxDiff = 20
print(message(lambda: t.assertEqual(list(range(10)), list(range(11)))))
t.maxDiff = None
print(message(lambda: t.assertEqual(list(range(3)), list(range(4)))))
try:
    t.assertAlmostEqual(1, 2, places=1, delta=1)
except TypeError as e:
    print("TypeError:", e)
try:
    t.assertRaises(5)
except TypeError as e:
    print("TypeError:", e)
try:
    t.assertRaises(ValueError, nope=1)
except TypeError as e:
    print("TypeError:", e)

# ---- Failures, errors, skips, expected failures, subtests, in a run ----
@unittest.skip("not ready")
class Later(unittest.TestCase):
    def test_x(self):
        pass

class Mixed(unittest.TestCase):
    def test_a_fail(self):
        self.assertEqual(1 + 1, 3)
    def test_b_error(self):
        raise RuntimeError("broken")
    @unittest.skip("skipped on purpose")
    def test_c_skip(self):
        pass
    @unittest.skipIf(True, "always")
    def test_d_skipif(self):
        pass
    @unittest.skipUnless(True, "never")
    def test_e_skipunless(self):
        pass
    def test_f_skiptest(self):
        self.skipTest("from inside")
    @unittest.expectedFailure
    def test_g_expected(self):
        self.assertTrue(False)
    @unittest.expectedFailure
    def test_h_unexpected(self):
        pass
    def test_i_subtests(self):
        for i in range(4):
            with self.subTest(i=i):
                self.assertEqual(i % 2, 0)
        with self.subTest("labelled", kind="x"):
            with self.subTest(depth=2):
                raise KeyError("deep")
    def test_j_cleanup(self):
        self.addCleanup(print, "cleanup", 1)
        self.addCleanup(lambda: print("cleanup", 2))
    def test_k_fail_message(self):
        self.assertIn("x", "abc", "the letters")

result = run(Mixed, Later)
print(len(result.failures), len(result.errors), len(result.skipped), len(result.expectedFailures), len(result.unexpectedSuccesses))
print([str(test) for test, reason in result.skipped], [reason for test, reason in result.skipped])
print([str(test) for test, err in result.failures])
print(result.errors[0][1].splitlines()[-1], result.failures[0][1].splitlines()[-1])
result = run(Mixed, verbosity=1)
result = run(Mixed, verbosity=0)
result = run(Mixed("test_a_fail"), Mixed("test_b_error"), Calc("test_sum"), verbosity=2, failfast=True)

# ---- Fixtures: class and module, and their failures ----
events = []
class Fixtures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        events.append("setUpClass")
        cls.addClassCleanup(events.append, "classCleanup")
    @classmethod
    def tearDownClass(cls):
        events.append("tearDownClass")
    def test_one(self):
        events.append("one")
    def test_two(self):
        events.append("two")

class BrokenClass(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        raise ValueError("class setup broke")
    def test_never(self):
        events.append("never")

class SkippedClass(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        raise unittest.SkipTest("skip the class")
    def test_never(self):
        events.append("never")

result = run(Fixtures, BrokenClass, SkippedClass)
print(events, [str(t) for t, e in result.errors], [str(t) for t, r in result.skipped])

# ---- FunctionTestCase, suites, the loader ----
def plain_test():
    """A plain function as a test."""
    assert 1 + 1 == 2
ft = unittest.FunctionTestCase(plain_test, setUp=lambda: print("ft setUp"), tearDown=lambda: print("ft tearDown"))
print(ft, repr(ft).split(" tec=")[0], ft.id(), ft.shortDescription())
run(ft)
suite = unittest.TestSuite([Calc("test_sum"), unittest.TestSuite([Calc("test_raises")])])
print(suite.countTestCases(), len(list(suite)), repr(unittest.TestSuite()), suite == unittest.TestSuite([Calc("test_sum"), unittest.TestSuite([Calc("test_raises")])]))
try:
    suite.addTest(5)
except TypeError as e:
    print("TypeError:", e)
try:
    suite.addTest(Calc)
except TypeError as e:
    print("TypeError:", e)
try:
    suite.addTests("abc")
except TypeError as e:
    print("TypeError:", e)
loader = unittest.TestLoader()
print(loader.getTestCaseNames(Mixed))
loader.testMethodPrefix = "test_a"
print(loader.getTestCaseNames(Mixed))
loader = unittest.TestLoader()
loader.sortTestMethodsUsing = lambda a, b: (a < b) - (a > b)
print(loader.getTestCaseNames(Calc))
loader = unittest.TestLoader()
loader.testNamePatterns = ["*_raises"]
print(loader.getTestCaseNames(Calc))
loader = unittest.TestLoader()
s = loader.loadTestsFromName("Calc.test_sum", sys.modules[__name__])
print(s, s.countTestCases())
s = loader.loadTestsFromNames(["Calc", "Mixed.test_a_fail"], sys.modules[__name__])
print(s.countTestCases())
s = loader.loadTestsFromName("Calc.nope", sys.modules[__name__])
print(s.countTestCases(), len(loader.errors), loader.errors[0].splitlines()[0])
s = loader.loadTestsFromModule(sys.modules[__name__])
print(s.countTestCases())
try:
    loader.loadTestsFromTestCase(unittest.TestSuite)
except TypeError as e:
    print("TypeError:", e)

# ---- A result and runner of the program's own; buffer; durations ----
class Tally(unittest.TestResult):
    def startTest(self, test):
        super().startTest(test)
        print("start", test.id())
    def addSuccess(self, test):
        super().addSuccess(test)
        print("success", test._testMethodName)
r = Tally()
Calc("test_sum").run(r)
print(r, r.testsRun, r.wasSuccessful())
class Noisy(unittest.TestCase):
    def test_out(self):
        print("printed inside")
        sys.stderr.write("to stderr\n")
        self.fail("noisy")
    def test_quiet(self):
        print("not shown")
run(Noisy, buffer=True)
stream = io.StringIO()
unittest.TextTestRunner(stream=stream, verbosity=2, durations=0).run(unittest.TestSuite([Calc("test_sum")]))
print(re.sub(r"\d+\.\d+s", "Ts", stream.getvalue()).count("Slowest test durations"))

# ---- unittest.main ----
class Small(unittest.TestCase):
    def test_ok(self):
        pass
    def test_also(self):
        pass
def main(argv, **kwargs):
    old = sys.stderr
    sys.stderr = io.StringIO()
    code = None
    try:
        prog = unittest.main(module=sys.modules[__name__], argv=argv, **kwargs)
        print("returned", prog.result.wasSuccessful(), prog.verbosity)
    except SystemExit as e:
        code = e.code
    finally:
        text, sys.stderr = sys.stderr.getvalue(), old
    print("exit", code)
    print(tidy(text), end="")
main(["prog", "Small"])
main(["prog", "-v", "Small.test_ok"])
main(["prog", "-q", "-k", "also", "Small"])
main(["prog", "Mixed.test_a_fail", "Small"], exit=False)
main(["prog", "-k", "nothing_matches", "Small"])
old_out = sys.stdout
sys.stdout = io.StringIO()
try:
    unittest.main(module=sys.modules[__name__], argv=["prog", "-h"])
except SystemExit as e:
    help_code = e.code
help_text, sys.stdout = sys.stdout.getvalue(), old_out
print("help exit", help_code)
print(help_text, end="")
print(unittest.SkipTest.__module__, unittest.TestCase.__module__, unittest.TextTestRunner.__module__, unittest.TestProgram is unittest.main)
