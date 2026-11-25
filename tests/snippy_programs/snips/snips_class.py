# A port of Snips' SnippyClassTest.kt (the Snippy plan, part 5.4, step 5): user classes, dunder
# dispatch, inheritance, exceptions and the collections.abc mixins. Each assertion prints its value;
# where Snips' answer is not Python's, Python's answer is the one kept. Snips has Sequence as a
# global name; here it is imported from collections.abc.

from collections.abc import Sequence


def classInitMethodsAndAttributes():
    print("-- classInitMethodsAndAttributes")

    class Counter:
        def __init__(self, start):
            self.n = start

        def inc(self):
            self.n = self.n + 1

        def value(self):
            return self.n
    c = Counter(10)
    c.inc()
    c.inc()
    print(c.value())


class Vec:
    def __init__(self, x, y):
        self.x = x
        self.y = y

    def __add__(self, o):
        return Vec(self.x + o.x, self.y + o.y)

    def __eq__(self, o):
        return self.x == o.x and self.y == o.y

    def __repr__(self):
        return "Vec(" + str(self.x) + ", " + str(self.y) + ")"


def dunderOperatorsAndStr():
    print("-- dunderOperatorsAndStr")
    print(repr(Vec(1, 2) + Vec(3, 4)))          # __add__ then __repr__
    print((Vec(1, 2) + Vec(3, 4)) == Vec(4, 6))  # __eq__
    print(Vec(1, 2) == Vec(9, 9))


def inheritanceAndIsinstance():
    print("-- inheritanceAndIsinstance")

    class Animal:
        def speak(self):
            return "..."

    class Dog(Animal):
        def speak(self):
            return "woof"
    d = Dog()
    print(repr(d.speak()))
    print(isinstance(d, Animal))
    print(issubclass(Dog, Animal))


def dunderLenAndGetitemAndContains():
    print("-- dunderLenAndGetitemAndContains")

    class Box:
        def __init__(self, items):
            self.items = items

        def __len__(self):
            return len(self.items)

        def __getitem__(self, i):
            return self.items[i]
    b = Box([10, 20, 30])
    print(len(b))
    print(b[1])


def exceptionsRaiseTryExcept():
    print("-- exceptionsRaiseTryExcept")

    def safe_div(a, b):
        try:
            return a / b
        except ZeroDivisionError:
            return -1
    print(safe_div(10, 0))


class MyError(Exception):
    pass


def check(x):
    if x < 0:
        raise MyError()
    return x


try:
    check(-5)
except MyError:
    result = "caught"


def userRaiseAndCustomException():
    print("-- userRaiseAndCustomException")
    print(repr(result))


log = []
try:
    log.append("body")
    raise ValueError("x")
except ValueError:
    log.append("except")
finally:
    log.append("finally")


def finallyAlwaysRuns():
    print("-- finallyAlwaysRuns")
    print(log)


# ---- collections.abc mixins ----

class Evens(Sequence):
    def __init__(self, n):
        self.n = n

    def __len__(self):
        return self.n

    def __getitem__(self, i):
        # Snips' test returns i * 2 for every i and its Sequence stops at __len__. Python's Sequence
        # walks __getitem__ until an IndexError, so without this check iterating, `5 in e` and
        # count() would never end there; the check makes it the four-element sequence meant.
        if i >= self.n:
            raise IndexError(i)
        return i * 2


class EvensAsWritten(Sequence):
    # The test's own class: __getitem__ never raises IndexError.
    def __init__(self, n):
        self.n = n

    def __len__(self):
        return self.n

    def __getitem__(self, i):
        return i * 2


def sequenceMixinGivesIterationContainsIndexCount():
    print("-- sequenceMixinGivesIterationContainsIndexCount")
    e = Evens(4)
    out = []
    for v in e:
        out.append(v)
    print(out)          # __iter__ from Sequence
    print(4 in e)       # __contains__ from Sequence
    print(5 in e)
    print(e.index(4))   # index() from Sequence
    print(e.count(2))   # count() from Sequence
    # Snips: iterating EvensAsWritten(4) gives [0, 2, 4, 6] (it stops at __len__);
    # Python: it goes on past len, here cut off after six.
    w = EvensAsWritten(4)
    out = []
    for v in w:
        if len(out) == 6:
            break
        out.append(v)
    print(out)
    print(4 in w)
    print(w.index(4))


def importLineIsANoOp():
    print("-- importLineIsANoOp")
    # Snips: the import line does nothing (the names are already global); Python: it is a real import.
    from collections.abc import Sequence

    class S(Sequence):
        def __len__(self):
            return 2

        def __getitem__(self, i):
            return i
    print(len(S()))


classInitMethodsAndAttributes()
dunderOperatorsAndStr()
inheritanceAndIsinstance()
dunderLenAndGetitemAndContains()
exceptionsRaiseTryExcept()
userRaiseAndCustomException()
finallyAlwaysRuns()
sequenceMixinGivesIterationContainsIndexCount()
importLineIsANoOp()
