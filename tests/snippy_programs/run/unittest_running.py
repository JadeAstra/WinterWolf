# Tests run: setUp, tearDown, cleanups and enterContext; subTest (passing, failing, nested, with
# params); skips, expected failures and unexpected successes; class and module fixtures and the
# errors in them; the result's lists and counts; failfast; each verbosity; buffer; the reports'
# tracebacks (their frames, chained exceptions, notes). The runner's time is shown as 0.000s, a
# frame's file by its name alone, and CPython's carets under a line are left out.
import io
import re
import sys
import types
import unittest
import warnings

def tidy(text):
    text = re.sub(r" in \d+\.\d+s", " in 0.000s", text)
    text = re.sub(r'File "[^"]*[/\\]([^"/\\]+)"', r'File "\1"', text)
    text = re.sub(r"0x[0-9a-f]+", "0x?", text)
    return "\n".join(line for line in text.split("\n") if not re.fullmatch(r"\s*[~^]+\s*", line))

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
    counts(result)
    return result

def counts(result):
    print("::", result.testsRun, len(result.failures), len(result.errors), len(result.skipped),
          len(result.expectedFailures), len(result.unexpectedSuccesses), result.wasSuccessful(), result.shouldStop)

events = []

def helper(n):
    if n > 2:
        raise ValueError("too big: %d" % n)
    return n

def deeper(n):
    return helper(n + 1) + 1

# ---- setUp, tearDown, cleanups, enterContext ----
class Ctx:
    def __init__(self, name):
        self.name = name
    def __enter__(self):
        events.append("enter " + self.name)
        return self.name.upper()
    def __exit__(self, *info):
        events.append("exit %s %s" % (self.name, info[0].__name__ if info[0] else None))
        return False

class Order(unittest.TestCase):
    def setUp(self):
        events.append("setUp " + self._testMethodName)
        self.addCleanup(events.append, "cleanup from setUp")
    def tearDown(self):
        events.append("tearDown " + self._testMethodName)
    def test_a_plain(self):
        events.append("test")
        def note(*a, **k):
            events.append("cleanup %r %r" % (a, k))
        self.addCleanup(note, 1, 2, key="v")
    def test_b_context(self):
        got = self.enterContext(Ctx("one"))
        events.append("got " + got)
    def test_c_fail_then_cleanups(self):
        def divide():
            return 1 / 0
        self.addCleanup(divide)
        self.addCleanup(events.append, "runs anyway")
        self.fail("failed")
    def test_d_cleanup_errors(self):
        def bad(n):
            raise KeyError("cleanup %d" % n)
        self.addCleanup(bad, 1)
        self.addCleanup(bad, 2)
    def test_e_doCleanups(self):
        self.addCleanup(events.append, "early")
        print("doCleanups", self.doCleanups())
        events.append("after doCleanups")
    def test_f_not_a_context(self):
        try:
            self.enterContext(5)
        except TypeError as e:
            print("TypeError:", e)
            raise ValueError("not a context") from None

run(Order)
print(events)
events.clear()

class SetUpFails(unittest.TestCase):
    def setUp(self):
        self.addCleanup(events.append, "cleanup after failed setUp")
        raise RuntimeError("setUp broke")
    def tearDown(self):
        events.append("never tearDown")
    def test_x(self):
        events.append("never test")

class TearDownFails(unittest.TestCase):
    def tearDown(self):
        raise RuntimeError("tearDown broke")
    def test_fails_too(self):
        self.assertEqual(1, 2)
    def test_ok(self):
        events.append("ran")

run(SetUpFails, TearDownFails)
print(events)
events.clear()

# ---- tracebacks ----
class Tracebacks(unittest.TestCase):
    def test_a_deep(self):
        deeper(5)
    def test_b_chained(self):
        try:
            helper(9)
        except ValueError as e:
            raise KeyError("again") from e
    def test_c_context(self):
        try:
            {}["missing"]
        except KeyError:
            helper(4)
    def test_d_notes(self):
        e = TypeError("with notes")
        e.add_note("a note")
        raise e
    def test_e_helper_fails(self):
        self.check_all([1, 2, 3])
    def check_all(self, items):
        for item in items:
            self.assertLess(item, 3, "item %d" % item)
    def test_f_raises_other(self):
        self.assertRaises(KeyError, helper, 1)
    def test_g_in_with(self):
        with self.assertRaises(KeyError):
            helper(8)
    def test_h_lambda(self):
        def f():
            return [][3]
        f()
    def test_i_suppressed(self):
        try:
            helper(5)
        except ValueError:
            raise RuntimeError("no context") from None
    def test_j_assert(self):
        assert 1 == 2, "plain assert"

run(Tracebacks)

# ---- subTest ----
class Subs(unittest.TestCase):
    def test_a_pass(self):
        for i in range(3):
            with self.subTest(i=i):
                self.assertLess(i, 5)
    def test_b_fail(self):
        for i in range(4):
            with self.subTest(i=i):
                self.assertEqual(i % 2, 0)
        events.append("after subtests")
    def test_c_nested(self):
        with self.subTest("outer", a=1, b=2):
            with self.subTest(b=3, c=4):
                raise KeyError("deep")
    def test_d_msg_only(self):
        with self.subTest("just words"):
            self.fail("words")
        with self.subTest():
            self.fail("nothing given")
        with self.subTest(msg="as keyword", x=[1, 2]):
            self.fail("kw")
        with self.subTest(None):
            self.fail("None given")
    def test_e_skip_inside(self):
        with self.subTest(n=1):
            self.skipTest("skipped subtest")
        with self.subTest(n=2):
            pass
    def test_f_error_after(self):
        with self.subTest(k="v"):
            pass
        raise ValueError("after the subtests")
    def test_g_param_order(self):
        with self.subTest(z=1, a=2):
            with self.subTest(m=3, z=4):
                self.fail("order")
    @unittest.expectedFailure
    def test_h_expected(self):
        with self.subTest(e=1):
            self.fail("expected")
    def test_i_mixed(self):
        with self.subTest(i=1):
            self.fail("first")
        self.fail("outside")

run(Subs)
print(events)
events.clear()
run(Subs("test_b_fail"), verbosity=1)
run(Subs("test_b_fail"), Subs("test_a_pass"), verbosity=2, failfast=True)
print(events)
events.clear()
sub = None
class Peek(unittest.TestCase):
    def test_peek(self):
        global sub
        with self.subTest("m", p=1):
            self.fail("peek")
result = unittest.TestResult()
Peek("test_peek").run(result)
sub = result.failures[0][0]
print(type(sub).__name__, str(sub), sub.id(), sub.params, sub.test_case, sub.shortDescription(), sub.failureException.__name__)
print(repr(sub).split(" at ")[0])

# ---- skips, expected failures, unexpected successes ----
@unittest.skip("the class")
class SkipClass(unittest.TestCase):
    def test_x(self):
        events.append("never")
    def test_y(self):
        pass

class Skips(unittest.TestCase):
    @unittest.skip("plain")
    def test_a(self):
        events.append("never a")
    @unittest.skipIf(1 < 2, "if true")
    def test_b(self):
        pass
    @unittest.skipIf(False, "if false")
    def test_c(self):
        events.append("c ran")
    @unittest.skipUnless(False, "unless false")
    def test_d(self):
        pass
    @unittest.skipUnless(True, "unless true")
    def test_e(self):
        events.append("e ran")
    def test_f(self):
        self.skipTest("from the test")
    def test_g(self):
        raise unittest.SkipTest("raised")
    @unittest.expectedFailure
    def test_h(self):
        self.assertTrue(False)
    @unittest.expectedFailure
    def test_i(self):
        raise KeyError("an error is a failure too")
    @unittest.expectedFailure
    def test_j(self):
        pass
    @unittest.skip
    def test_k(self):
        pass
    @unittest.skip("")
    def test_l(self):
        pass

class SkipInSetUp(unittest.TestCase):
    def setUp(self):
        self.skipTest("setUp skips")
    def tearDown(self):
        events.append("tearDown after skip")
    def test_x(self):
        pass

@unittest.expectedFailure
class ExpectedClass(unittest.TestCase):
    def test_fails(self):
        self.fail("x")
    def test_passes(self):
        pass

class ExpectedTearDown(unittest.TestCase):
    def tearDown(self):
        raise ValueError("tearDown")
    @unittest.expectedFailure
    def test_x(self):
        pass

r = run(SkipClass, Skips, SkipInSetUp, ExpectedClass, ExpectedTearDown)
print(events)
events.clear()
print([(str(t), why) for t, why in r.skipped])
print([str(t) for t in r.unexpectedSuccesses], [str(t) for t, e in r.expectedFailures])
print(r.expectedFailures[0][1].splitlines()[-1])
print(Skips.test_a.__unittest_skip__, Skips.test_a.__unittest_skip_why__, SkipClass.__unittest_skip__, Skips.test_h.__unittest_expecting_failure__)
print(Skips.test_a.__name__, Skips.test_c.__name__, getattr(Skips.test_c, "__unittest_skip__", "none"))
run(Skips, verbosity=1)
run(Skips, verbosity=0)
run(Skips("test_j"), Skips("test_a"), Skips("test_b"), failfast=True)

# ---- class and module fixtures ----
def fake_module(name, **functions):
    m = types.SimpleNamespace(__name__=name)
    for k, v in functions.items():
        setattr(m, k, v)
    sys.modules[name] = m
    return m

def in_module(cls, name):
    cls.__module__ = name
    return cls

class Fixtures(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        events.append("setUpClass")
        cls.addClassCleanup(events.append, "class cleanup")
        cls.shared = cls.enterClassContext(Ctx("class"))
    @classmethod
    def tearDownClass(cls):
        events.append("tearDownClass")
    def test_one(self):
        events.append("one " + self.shared)
    def test_two(self):
        events.append("two")

class BrokenSetUpClass(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.addClassCleanup(events.append, "cleanup of broken")
        raise ValueError("class setup broke")
    def test_never(self):
        events.append("never")

class BrokenCleanup(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        def bad():
            raise KeyError("class cleanup broke")
        cls.addClassCleanup(bad)
        raise ValueError("and setUpClass")
    def test_never(self):
        pass

class BrokenTearDownClass(unittest.TestCase):
    @classmethod
    def tearDownClass(cls):
        raise RuntimeError("tearDownClass broke")
    @classmethod
    def setUpClass(cls):
        def bad():
            raise TypeError("cleanup after tearDownClass")
        cls.addClassCleanup(bad)
    def test_ok(self):
        events.append("ok")

class SkipInSetUpClass(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        raise unittest.SkipTest("whole class skipped")
    def test_x(self):
        pass

r = run(Fixtures, BrokenSetUpClass, BrokenCleanup, BrokenTearDownClass, SkipInSetUpClass)
print(events)
events.clear()
print([str(t) for t, e in r.errors], [repr(t) for t, e in r.errors][:1], [str(t) for t, w in r.skipped])
holder = r.errors[0][0]
print(type(holder).__name__, holder.id(), holder.shortDescription(), holder.countTestCases(), holder.description)

fake_module("goodmod", setUpModule=lambda: events.append("setUpModule good"),
            tearDownModule=lambda: events.append("tearDownModule good"))
def broken_setup():
    unittest.addModuleCleanup(events.append, "module cleanup of bad")
    raise OSError("module setup broke")
fake_module("badmod", setUpModule=broken_setup, tearDownModule=lambda: events.append("never tearDownModule"))
def broken_teardown():
    raise LookupError("module teardown broke")
fake_module("tdmod", tearDownModule=broken_teardown)
def skip_module():
    raise unittest.SkipTest("module skipped")
fake_module("skipmod", setUpModule=skip_module)
def cleanup_module():
    unittest.addModuleCleanup(events.append, "cleanup", "two")
    unittest.addModuleCleanup(lambda: 1 / 0)
    events.append("entered " + unittest.enterModuleContext(Ctx("module")))
fake_module("cleanmod", setUpModule=cleanup_module)

class G1(unittest.TestCase):
    def test_g(self):
        events.append("G1")
in_module(G1, "goodmod")
G2 = in_module(type("G2", (unittest.TestCase,), {"test_h": lambda self: events.append("G2")}), "goodmod")
B1 = in_module(type("B1", (unittest.TestCase,), {"test_b": lambda self: events.append("never B1")}), "badmod")
T1 = in_module(type("T1", (unittest.TestCase,), {"test_t": lambda self: events.append("T1")}), "tdmod")
S1 = in_module(type("S1", (unittest.TestCase,), {"test_s": lambda self: events.append("never S1")}), "skipmod")
C1 = in_module(type("C1", (unittest.TestCase,), {"test_c": lambda self: events.append("C1")}), "cleanmod")
r = run(G1, G2, B1, T1, S1, C1, G1)
print(events)
events.clear()
print([str(t) for t, e in r.errors], [str(t) for t, w in r.skipped])
for t, e in r.errors:
    print(t, "|", e.splitlines()[-1])
unittest.addModuleCleanup(events.append, "by hand")
unittest.doModuleCleanups()
print(events)
events.clear()
try:
    unittest.enterModuleContext(5)
except TypeError as e:
    print("TypeError:", e)
try:
    Fixtures.enterClassContext(object())
except TypeError as e:
    print("TypeError:", e)

# ---- failfast ----
class Ordered(unittest.TestCase):
    def test_a(self):
        pass
    def test_b(self):
        raise ValueError("error first")
    def test_c(self):
        self.fail("never reached")
run(Ordered, failfast=True)
class Ordered2(unittest.TestCase):
    def test_a(self):
        self.fail("first fails")
    def test_b(self):
        pass
r = run(Ordered2, Ordered, failfast=True, verbosity=1)
print(r.failfast, r.shouldStop)

# ---- buffer ----
class Noisy(unittest.TestCase):
    def test_a_out(self):
        print("printed inside")
        sys.stderr.write("to stderr\n")
        self.fail("noisy")
    def test_b_quiet(self):
        print("not shown")
    def test_c_no_newline(self):
        sys.stdout.write("no newline")
        raise KeyError("k")
    def test_d_stderr(self):
        sys.stderr.write("only stderr")
        self.fail("err")
    def test_e_sub(self):
        with self.subTest(i=1):
            print("in subtest")
            self.fail("sub")
real_out = sys.stdout
r = run(Noisy, buffer=True)
print(sys.stdout is real_out, r.buffer)
class NoisyClass(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        print("class output")
        raise ValueError("noisy class")
    def test_x(self):
        pass
run(NoisyClass, buffer=True)

# ---- verbosity and descriptions ----
class Described(unittest.TestCase):
    def test_doc(self):
        """First line of the doc.

        More lines."""
    def test_doc_fail(self):
        """  Indented first line.  """
        self.fail("doc")
    def test_no_doc(self):
        pass
    def test_empty_doc(self):
        """"""
run(Described)
run(Described, descriptions=False)
run(Described, verbosity=1)
run(Described, verbosity=0)
run(Described, verbosity=3)
print(Described("test_doc").shortDescription(), Described("test_no_doc").shortDescription(), repr(Described("test_empty_doc").shortDescription()))
r = run()
r = run(Described("test_doc"))

# ---- running a case by hand ----
class ByHand(unittest.TestCase):
    def test_ok(self):
        events.append("ok")
    def test_fail(self):
        self.fail("by hand")
    def test_value(self):
        return 5
r = ByHand("test_ok").run()
print(type(r).__name__, r.testsRun, r.wasSuccessful())
r = unittest.TestResult()
ByHand("test_fail")(r)
counts(r)
print(r.failures[0][1].splitlines()[-1])
print(repr(r).replace(type(r).__module__, "M"))
ByHand("test_ok").debug()
try:
    ByHand("test_fail").debug()
except AssertionError as e:
    print("debug raised", e)
with warnings.catch_warnings(record=True) as seen:
    warnings.simplefilter("always")
    ByHand("test_value").run(unittest.TestResult())
print([(w.category.__name__, re.sub(r"0x[0-9a-f]+", "0x?", str(w.message))) for w in seen])
print(events)
events.clear()

class Recorder(unittest.TestResult):
    def startTestRun(self):
        print("startTestRun")
    def stopTestRun(self):
        print("stopTestRun")
    def startTest(self, test):
        super().startTest(test)
        print("startTest", test)
    def stopTest(self, test):
        super().stopTest(test)
        print("stopTest", test)
    def addSuccess(self, test):
        print("addSuccess", test)
    def addFailure(self, test, err):
        super().addFailure(test, err)
        print("addFailure", test, err[0].__name__, err[1], err[2] is not None)
    def addError(self, test, err):
        super().addError(test, err)
        print("addError", test, err[0].__name__, err[1])
    def addSkip(self, test, reason):
        print("addSkip", test, reason)
    def addExpectedFailure(self, test, err):
        print("addExpectedFailure", test, err[0].__name__)
    def addUnexpectedSuccess(self, test):
        print("addUnexpectedSuccess", test)
    def addSubTest(self, test, subtest, err):
        print("addSubTest", test, subtest, None if err is None else err[0].__name__)
    def addDuration(self, test, elapsed):
        print("addDuration", test, type(elapsed).__name__)
rec = Recorder()
unittest.TestSuite([ByHand("test_ok"), ByHand("test_fail"), Skips("test_a"), Skips("test_h"), Skips("test_j"), Subs("test_b_fail"),
                    Tracebacks("test_d_notes")]).run(rec)
counts(rec)
events.clear()
rec = Recorder()
ByHand("test_ok").run(rec)

class Bare:
    def __init__(self):
        self.shouldStop = False
        self.failfast = False
    def startTest(self, test):
        print("bare start", test)
    def stopTest(self, test):
        print("bare stop", test)
    def addSuccess(self, test):
        print("bare success", test)
    def addFailure(self, test, err):
        print("bare failure", test, err[1])
    def addError(self, test, err):
        print("bare error", test, err[1])
with warnings.catch_warnings(record=True) as seen:
    warnings.simplefilter("always")
    unittest.TestSuite([ByHand("test_ok"), Skips("test_a"), Skips("test_h"), Skips("test_j"), Subs("test_b_fail")]).run(Bare())
print([(w.category.__name__, str(w.message)) for w in seen])
events.clear()

r = unittest.TestResult()
print(r.failfast, r.buffer, r.tb_locals, r.shouldStop, r.testsRun, r.errors, r.collectedDurations)
r.stop()
print(r.shouldStop)
r = unittest.TestResult(io.StringIO(), True, 2)
print(r.testsRun)
r = unittest.TextTestResult(io.StringIO(), True, 2)
print(r.showAll, r.dots, r.descriptions, r.separator1 == "=" * 70, r.separator2 == "-" * 70, r.durations)
r = unittest.TextTestResult(io.StringIO(), False, 1, durations=3)
print(r.showAll, r.dots, r.durations)

# ---- durations ----
stream = io.StringIO()
unittest.TextTestRunner(stream=stream, verbosity=2, durations=0).run(unittest.TestSuite([ByHand("test_ok")]))
print(re.sub(r"\d+\.\d+s", "0.000s", stream.getvalue()))
stream = io.StringIO()
unittest.TextTestRunner(stream=stream, verbosity=2, durations=5).run(unittest.TestSuite([]))
print(re.sub(r"\d+\.\d+s", "0.000s", stream.getvalue()))

# ---- failures raised while handling another exception: the chain in the report ----
class Chains(unittest.TestCase):
    def test_a_set(self):
        self.assertSetEqual({1}, 5)
    def test_b_set2(self):
        self.assertSetEqual(5, {1})
    def test_c_subclass(self):
        self.assertIsSubclass(1, int)
    def test_d_starts(self):
        self.assertStartsWith(5, "x")
    def test_e_raises_other(self):
        with self.assertRaises(ValueError):
            raise TypeError("x")
    def test_f_raises_regex(self):
        with self.assertRaisesRegex(ValueError, "z"): raise ValueError("x")
    def test_g_warns_regex(self):
        with self.assertWarnsRegex(UserWarning, "z"): warnings.warn("x")
    def test_h_count(self):
        self.assertCountEqual([[1]], [[2]])
    def test_i_sequence(self):
        self.assertSequenceEqual(5, [1])
    def test_k_in_except(self):
        try:
            {}["k"]
        except KeyError:
            self.assertEqual(1, 2)
    def test_l_not_subclass(self):
        self.assertNotIsSubclass("x", int)
run(Chains)
