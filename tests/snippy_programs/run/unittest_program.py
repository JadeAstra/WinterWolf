# unittest.main (TestProgram) with an argv of its own: test names, -v, -q, -f, -b, -k, --durations,
# defaultTest, exit=False, a runner and a loader of the program's own, a module given by name, the
# exit codes (0, 1, 5 when nothing ran, 2 for a bad option), and -h. Its report goes to stderr,
# which is caught and printed; the time is shown as 0.000s.
import io
import re
import sys
import unittest

def tidy(text):
    text = re.sub(r"\d+\.\d+s", "0.000s", text)
    text = re.sub(r'File "[^"]*[/\\]([^"/\\]+)"', r'File "\1"', text)
    return "\n".join(line for line in text.split("\n") if not re.fullmatch(r"\s*[~^]+\s*", line))

class Small(unittest.TestCase):
    def test_ok(self):
        pass
    def test_also(self):
        print("also ran")
    def test_third_one(self):
        pass

class Fails(unittest.TestCase):
    def test_bad(self):
        print("printed by test_bad")
        self.assertEqual("a", "b")
    def test_good(self):
        pass

def main(argv, label=None, **kwargs):
    print("==", label or " ".join(argv[1:]), re.sub(r"0x[0-9a-f]+", "0x?", str(kwargs)) if kwargs else "")
    old_err, old_out = sys.stderr, sys.stdout
    sys.stderr = io.StringIO()
    sys.stdout = io.StringIO()
    code = "none"
    prog = None
    try:
        prog = unittest.main(module=kwargs.pop("module", sys.modules[__name__]), argv=argv, **kwargs)
    except SystemExit as e:
        code = e.code
    finally:
        err, out = sys.stderr.getvalue(), sys.stdout.getvalue()
        sys.stderr, sys.stdout = old_err, old_out
    print("exit", code)
    if prog is not None:
        print("program", type(prog).__name__, prog.result.wasSuccessful(), prog.result.testsRun, prog.verbosity, prog.failfast, prog.buffer,
              prog.testNames, prog.testNamePatterns, prog.exit)
    if out:
        print("[stdout]")
        print(tidy(out), end="")
    print("[stderr]")
    print(tidy(err), end="")

main(["prog", "Small"])
main(["prog", "-v", "Small.test_ok"])
main(["prog", "--verbose", "Small.test_ok", "Small.test_also"])
main(["prog", "-q", "Small"])
main(["prog", "--quiet", "Fails"])
main(["prog", "-k", "also", "Small"])
main(["prog", "-k", "*third*", "-k", "test_ok", "-v", "Small"])
main(["prog", "-k", "nothing_matches", "Small"])
main(["prog", "Small"], label="the patterns are kept by the default loader")
unittest.defaultTestLoader.testNamePatterns = None
main(["prog", "Fails"])
main(["prog", "-f", "-v", "Fails", "Small"])
main(["prog", "--failfast", "Fails.test_bad", "Fails.test_bad"])
main(["prog", "-b", "Fails", "Small.test_also"])
main(["prog", "--buffer", "-v", "Small.test_also"])
main(["prog", "Fails.test_bad", "Small"], exit=False)
main(["prog", "Small.test_ok"], exit=False, verbosity=2)
main(["prog", "Small.test_ok"], exit=False, verbosity=0)
main(["prog", "Small.nope"])
main(["prog", "Nope"])
main(["prog"], defaultTest="Small.test_ok")
main(["prog"], defaultTest=["Small.test_ok", "Fails.test_good"])
main(["prog", "Small.test_also"], defaultTest="Fails")
main(["prog", "-v", "Small.test_ok"], failfast=True, buffer=True, exit=False)
main(["prog", "Small.test_ok"], label="module by name", module="__main__", exit=False)

class Loud(unittest.TextTestRunner):
    def run(self, test):
        print("Loud runner", test.countTestCases(), self.verbosity, file=sys.stderr)
        return super().run(test)
main(["prog", "-v", "Small.test_ok"], testRunner=Loud)
main(["prog", "Small.test_ok"], testRunner=Loud(stream=sys.stderr, verbosity=0))
class Plain:
    def run(self, test):
        result = unittest.TestResult()
        test(result)
        print("Plain ran", result.testsRun, file=sys.stderr)
        return result
main(["prog", "Small.test_ok"], testRunner=Plain)
class Reverse(unittest.TestLoader):
    sortTestMethodsUsing = staticmethod(lambda a, b: (a < b) - (a > b))
main(["prog", "-v", "Small"], testLoader=Reverse())
main(["prog", "-v", "--durations", "0", "Small.test_ok"], exit=False)
main(["prog", "--durations", "x", "Small"])
main(["prog", "--nope"])
main(["prog", "-v", "-q", "Small.test_ok"])
main(["prog", "-h"])

class OnlyOne(unittest.TestCase):
    def test_one(self):
        pass
import types
only = types.SimpleNamespace(OnlyOne=OnlyOne, Small=Small, helper=main, number=5)
main(["prog"], label="the whole module", module=only)
main(["prog", "-v"], label="the whole module, verbose", exit=False, module=only)
main(["prog", "-v", "OnlyOne"], label="a name in it", exit=False, module=only)
