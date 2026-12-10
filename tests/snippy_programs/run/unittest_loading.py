# Finding tests and putting them together: TestLoader (from a case, a module, names and dotted
# names, bad names and what it keeps of them, the method prefix, sorting, name patterns, its suite
# class, load_tests), TestSuite and BaseTestSuite (nesting, counting, adding, equality, what a run
# leaves), FunctionTestCase, and the ids, str and repr of cases.
import functools
import io
import re
import sys
import unittest

def tidy(text):
    text = re.sub(r" in \d+\.\d+s", " in 0.000s", text)
    text = re.sub(r'File "[^"]*[/\\]([^"/\\]+)"', r'File "\1"', text)
    text = re.sub(r"0x[0-9a-f]+", "0x?", text)
    return "\n".join(line for line in text.split("\n") if not re.fullmatch(r"\s*[~^]+\s*", line))

def run(suite, verbosity=2):
    stream = io.StringIO()
    result = unittest.TextTestRunner(stream=stream, verbosity=verbosity).run(suite)
    print(tidy(stream.getvalue()), end="")
    return result

def names(suite):
    out = []
    for t in suite:
        if isinstance(t, unittest.TestSuite):
            out.append(names(t))
        else:
            out.append(t.id() if t is not None else None)
    return out

def check(label, f):
    try:
        r = f()
    except Exception as e:
        print(label, "|", type(e).__name__ + ":", re.sub(r"0x[0-9a-f]+", "0x?", str(e)))
        return
    print(label, "|", re.sub(r"0x[0-9a-f]+", "0x?", str(r)))

class Calc(unittest.TestCase):
    """Calculator tests."""
    value = 5
    test_attribute = 7
    def test_add(self):
        """Adds."""
        self.assertEqual(1 + 1, 2)
    def test_sub(self):
        self.assertEqual(2 - 1, 1)
    def testCamel(self):
        pass
    def test_raises(self):
        pass
    def helper(self):
        pass
    def check_x(self):
        pass

class Child(Calc):
    def test_child(self):
        pass

class OnlyRunTest(unittest.TestCase):
    def runTest(self):
        pass

class Nothing(unittest.TestCase):
    def helper(self):
        pass

class Outer:
    class Inner(unittest.TestCase):
        def test_inner(self):
            pass

def suite_maker():
    return unittest.TestSuite([Calc("test_add")])

def case_maker():
    return Calc("test_sub")

def not_a_test_maker():
    return 42

prebuilt = unittest.TestSuite([Calc("test_raises")])
not_callable = 17
module = sys.modules[__name__]

# ---- cases: ids, str, repr, equality ----
c = Calc("test_add")
print(c.id(), str(c), repr(c), c.countTestCases(), c.shortDescription())
print(c == Calc("test_add"), c != Calc("test_sub"), c == Child("test_add"), hash(c) == hash(Calc("test_add")), c == 5)
print(Outer.Inner("test_inner").id(), str(Outer.Inner("test_inner")), repr(Outer.Inner("test_inner")))
print(OnlyRunTest().id(), str(OnlyRunTest()))
print(unittest.TestCase().id(), repr(unittest.TestCase()))
check("no such method", lambda: Calc("test_none"))
check("no such method kw", lambda: Calc(methodName="nope"))
check("runTest missing", lambda: str(Nothing()))
check("method attr", lambda: Calc("test_attribute"))
print(Calc("test_add")._testMethodName, Calc("test_add")._testMethodDoc, Calc("test_sub")._testMethodDoc)

# ---- FunctionTestCase ----
def plain_test():
    """A plain function.

    More."""
    print("plain ran")
def failing_test():
    raise AssertionError("plain failure")
ft_setUp = lambda: print("ft setUp")
ft_tearDown = lambda: print("ft tearDown")
ft = unittest.FunctionTestCase(plain_test, setUp=ft_setUp, tearDown=ft_tearDown)
print(ft, ft.id(), ft.shortDescription(), ft.countTestCases(), re.sub(r"0x[0-9a-f]+", "0x?", repr(ft)))
fd = unittest.FunctionTestCase(failing_test, description="described")
print(fd, fd.shortDescription())
print(ft == unittest.FunctionTestCase(plain_test, setUp=ft_setUp, tearDown=ft_tearDown), ft == unittest.FunctionTestCase(plain_test))
print(hash(unittest.FunctionTestCase(plain_test)) == hash(unittest.FunctionTestCase(plain_test)))
lam = unittest.FunctionTestCase(lambda: None)
print(lam, lam.id(), lam.shortDescription())
run(unittest.TestSuite([ft, fd, unittest.FunctionTestCase(plain_test, setUp=failing_test)]))

# ---- the loader ----
loader = unittest.TestLoader()
print(loader.getTestCaseNames(Calc), loader.getTestCaseNames(Child), loader.getTestCaseNames(Nothing))
print(names(loader.loadTestsFromTestCase(Calc)))
print(names(loader.loadTestsFromTestCase(OnlyRunTest)), names(loader.loadTestsFromTestCase(Nothing)))
print(names(loader.loadTestsFromTestCase(unittest.TestCase)), names(loader.loadTestsFromTestCase(unittest.FunctionTestCase)))
check("suite class", lambda: loader.loadTestsFromTestCase(unittest.TestSuite))
check("not a class", lambda: loader.loadTestsFromTestCase(5))
loader.testMethodPrefix = "check"
print(loader.getTestCaseNames(Calc))
loader.testMethodPrefix = "test"
loader.sortTestMethodsUsing = lambda a, b: (a < b) - (a > b)
print(loader.getTestCaseNames(Calc))
loader.sortTestMethodsUsing = None
print(loader.getTestCaseNames(Calc))
loader.sortTestMethodsUsing = lambda a, b: len(a) - len(b)
print(loader.getTestCaseNames(Calc))
loader = unittest.TestLoader()
for patterns in [["*_raises"], ["*add*", "*Camel"], ["__main__.Calc.test_sub"], ["Calc"], ["*Child*"], []]:
    loader.testNamePatterns = patterns
    print(patterns, loader.getTestCaseNames(Calc), loader.getTestCaseNames(Child))
loader = unittest.TestLoader()
print(loader.testMethodPrefix, loader.testNamePatterns, loader.suiteClass is unittest.TestSuite, loader.errors)
print(isinstance(unittest.defaultTestLoader, unittest.TestLoader), unittest.TestLoader.sortTestMethodsUsing("a", "b"), unittest.TestLoader.sortTestMethodsUsing("b", "a"), unittest.TestLoader.sortTestMethodsUsing(1, 1))

s = loader.loadTestsFromName("Calc.test_add", module)
print(names(s), type(s).__name__)
for name in ["Calc", "Outer.Inner", "Outer.Inner.test_inner", "suite_maker", "case_maker", "prebuilt", "Child.test_add"]:
    print(name, names(loader.loadTestsFromName(name, module)))
check("not a test maker", lambda: loader.loadTestsFromName("not_a_test_maker", module))
check("not callable", lambda: loader.loadTestsFromName("not_callable", module))
check("helper method", lambda: names(loader.loadTestsFromName("Calc.helper", module)))
print(names(loader.loadTestsFromName("__main__.Calc.test_sub")))
print(names(loader.loadTestsFromNames(["Calc.test_add", "Child"], module)))
print(loader.errors)
for bad in ["Calc.nope", "nope", "Calc.test_add.nope"]:
    s = loader.loadTestsFromName(bad, module)
    t = list(s)[0]
    print(bad, type(t).__name__, t.id(), str(t), re.sub(r"0x[0-9a-f]+", "0x?", repr(t)), s.countTestCases(), len(loader.errors))
    print("  ", loader.errors[-1].splitlines()[0], "|", loader.errors[-1].splitlines()[-1])
    r = unittest.TestResult()
    s.run(r)
    print("  ", len(r.errors), r.errors[0][1].splitlines()[-1])
s = loader.loadTestsFromName("no_such_module_here")
t = list(s)[0]
print(type(t).__name__, t.id(), loader.errors[-1].splitlines()[0], "|", loader.errors[-1].splitlines()[-1])
r = unittest.TestResult()
s.run(r)
print(r.errors[0][1].splitlines()[-1].replace("\\n", "|"))
s = loader.loadTestsFromName("__main__.nope")
print(names(s), loader.errors[-1].splitlines()[0], "|", loader.errors[-1].splitlines()[-1])
s = loader.loadTestsFromNames(["Calc.zzz", "Calc.test_add"], module)
print(names(s), len(loader.errors))

s = loader.loadTestsFromModule(module)
print(names(s))
print(s.countTestCases())
check("module extra arg", lambda: loader.loadTestsFromModule(module, False))
check("module bad kw", lambda: loader.loadTestsFromModule(module, use_load_tests=False))

def load_tests(loader, tests, pattern):
    print("load_tests called", type(loader).__name__, tests.countTestCases(), pattern)
    suite = unittest.TestSuite()
    suite.addTest(Calc("test_add"))
    return suite
print(names(loader.loadTestsFromModule(module)))
print(names(loader.loadTestsFromModule(module, pattern="p*")))
def load_tests(loader, tests, pattern):
    raise RuntimeError("load_tests broke")
s = loader.loadTestsFromModule(module)
t = list(s)[0]
print(type(t).__name__, t.id(), loader.errors[-1].splitlines()[0], "|", loader.errors[-1].splitlines()[-1])
del load_tests
print(names(loader.loadTestsFromName("Calc", module)))

class MySuite(unittest.TestSuite):
    pass
loader = unittest.TestLoader()
loader.suiteClass = MySuite
print(type(loader.loadTestsFromTestCase(Calc)).__name__, type(loader.loadTestsFromNames(["Calc"], module)).__name__)
print(type(list(loader.loadTestsFromNames(["Calc"], module))[0]).__name__)

# ---- suites ----
suite = unittest.TestSuite([Calc("test_add"), unittest.TestSuite([Calc("test_sub"), unittest.TestSuite()]), ft])
print(suite.countTestCases(), len(list(suite)), names(suite))
print(suite == unittest.TestSuite([Calc("test_add"), unittest.TestSuite([Calc("test_sub"), unittest.TestSuite()]), ft]), suite == unittest.TestSuite(), suite != 5)
print(re.sub(r"0x[0-9a-f]+", "0x?", repr(unittest.TestSuite([Calc("test_add")]))))
print(repr(unittest.TestSuite()), repr(unittest.BaseTestSuite()))
check("addTest int", lambda: suite.addTest(5))
check("addTest class", lambda: suite.addTest(Calc))
check("addTest suite class", lambda: suite.addTest(unittest.TestSuite))
check("addTests str", lambda: suite.addTests("abc"))
check("addTests int", lambda: suite.addTests(5))
class CallableTest:
    def __call__(self, result):
        print("a callable as a test", type(result).__name__)
    def countTestCases(self):
        return 0
suite.addTest(CallableTest())
suite.addTests(Calc(n) for n in ["test_raises", "testCamel"])
print(suite.countTestCases())
r = run(suite)
print(list(suite)[:2], suite.countTestCases())
b = unittest.BaseTestSuite([Calc("test_add"), Calc("test_sub")])
r = unittest.TestResult()
b.run(r)
print(r.testsRun, list(b), b.countTestCases())
s = unittest.TestSuite([Calc("test_add"), Calc("test_sub")])
s.debug()
print("debug done", names(s))
s = unittest.TestSuite([Calc("test_add")])
print(s(unittest.TestResult()).testsRun)
check("suite debug fails", lambda: unittest.TestSuite([unittest.FunctionTestCase(failing_test)]).debug())
check("case debug fails", lambda: unittest.FunctionTestCase(failing_test).debug())
print(isinstance(unittest.TestSuite(), unittest.BaseTestSuite), unittest.TestSuite.__mro__[1].__name__)
print(unittest.TestCase.__module__, unittest.TestSuite.__module__, unittest.TestLoader.__module__, unittest.TestResult.__module__,
      unittest.TextTestRunner.__module__, unittest.TextTestResult.__module__, unittest.FunctionTestCase.__module__, unittest.main.__module__,
      unittest.SkipTest.__module__, unittest.BaseTestSuite.__module__)
print(unittest.TestCase.__name__, unittest.TestCase.__qualname__, unittest.TestProgram is unittest.main)
print(sorted(n for n in unittest.__all__))

def load_tests(loader, tests, pattern):
    raise RuntimeError("load_tests broke again")
run(loader.loadTestsFromModule(module))
del load_tests
run(loader.loadTestsFromNames(["Calc.nope", "no_such_module_here.x"], module))

# ---- the signals functions ----
r = unittest.TestResult()
unittest.registerResult(r)
print(unittest.removeResult(r), unittest.removeResult(r), unittest.removeResult(unittest.TestResult()))
print(unittest.removeHandler())
@unittest.removeHandler
def guarded(x):
    return x * 2
print(guarded(21), guarded.__name__)
