# unittest as a test file is written: TestCases, module fixtures, a helper that fails deep in
# the test's own code, and unittest.main() at the end, which runs them all, writes the report
# to stderr and exits 1 for the failure (its traceback's frames are the test's code alone).
import unittest

log = []

def setUpModule():
    log.append("setUpModule")

def tearDownModule():
    log.append("tearDownModule")
    print("log:", log)

def check_positive(n):
    if n <= 0:
        raise ValueError("not positive: %d" % n)
    return n

class TestNumbers(unittest.TestCase):
    def test_positive(self):
        self.assertEqual(check_positive(3), 3)

    def test_negative(self):
        with self.assertRaisesRegex(ValueError, "not positive"):
            check_positive(-1)

    def test_deep_failure(self):
        self.helper([1, 2, 3])

    def helper(self, items):
        for item in items:
            self.assertLess(item, 3, "item %d" % item)

class TestStrings(unittest.TestCase):
    def setUp(self):
        log.append("setUp " + self._testMethodName)

    def test_upper(self):
        self.assertEqual("abc".upper(), "ABC")

    def test_error_in_code(self):
        check_positive(0)

    @unittest.skip("later")
    def test_later(self):
        pass

if __name__ == "__main__":
    unittest.main(verbosity=2)
