# A port of Snips' SnippyExceptAugTest.kt (the Snippy plan, part 5.4, step 5):
# `except SomeError:` with built-in exception classes, and augmented assignment
# evaluating its target once. Each snippet runs in its own function, as Snips ran
# each in a fresh module. Where Snips' answer is not Python's, Python's is kept.


def run(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__, e)


print("-- aMissingKeyIsCaughtAsAKeyError")
def t1():
    d = {'a': 1}
    try:
        d['zz']
    except KeyError:
        r = 'caught'
    return r
run(t1)

print("-- anOutOfRangeIndexIsCaughtAsAnIndexError")
def t2a():
    xs = [1]
    try:
        xs[9]
    except IndexError:
        r = 'caught'
    return r
run(t2a)
def t2b():
    t = (1,)
    try:
        t[9]
    except IndexError:
        r = 'caught'
    return r
run(t2b)
def t2c():
    s = 'a'
    try:
        s[9]
    except IndexError:
        r = 'caught'
    return r
run(t2c)

print("-- aMissingAttributeIsCaughtAsAnAttributeError")
def t3():
    class B:
        pass
    try:
        B().nope
    except AttributeError:
        r = 'caught'
    return r
run(t3)

print("-- aClauseOnlyCatchesItsOwnKind")
# Snips: #ERR!; Python: the IndexError escapes the try
def t4():
    xs = [1]
    try:
        xs[9]
    except KeyError:
        r = 'wrong'
    return r
run(t4)

print("-- theFirstMatchingClauseWinsRatherThanTheFirstWritten")
def t5():
    d = {}
    try:
        d['q']
    except IndexError:
        r = 'idx'
    except KeyError:
        r = 'key'
    return r
run(t5)

print("-- aBroadClauseStillCatchesASpecificFailure")
def t6():
    d = {}
    try:
        d['q']
    except Exception:
        r = 'caught'
    return r
run(t6)

print("-- theShapesThatAlreadyWorkedStillDo")
def t7a():
    d = {}
    try:
        d['q']
    except:
        r = 'caught'
    return r
run(t7a)
def t7b():
    try:
        raise ValueError('x')
    except ValueError:
        r = 'caught'
    return r
run(t7b)
def t7c():
    try:
        1/0
    except ZeroDivisionError:
        r = 'caught'
    return r
run(t7c)

print("-- theCaughtExceptionCanBeBound")
def t8():
    d = {}
    try:
        d['q']
    except KeyError as e:
        r = 'caught'
    return r
run(t8)

print("-- finallyStillRunsAfterAMatchedClause")
def t9():
    log = []
    try:
        {}['q']
    except KeyError:
        log.append('c')
    finally:
        log.append('f')
    return log
run(t9)

print("-- aTryThatDoesNotFailRunsNoHandler")
def t10():
    d = {'a': 1}
    try:
        d['a']
    except KeyError:
        r = 'wrong'
    r = 'no error'
    return r
run(t10)

print("-- anIndexExpressionIsEvaluatedOnce")
def t11():
    calls = []
    def idx():
        calls.append(1)
        return 0
    xs = [10]
    xs[idx()] += 5
    return (xs[0], len(calls))
run(t11)

print("-- anAttributeBaseIsEvaluatedOnce")
def t12():
    calls = []
    class B:
        def __init__(self):
            self.v = 1
    def mk(b):
        calls.append(1)
        return b
    b = B()
    mk(b).v += 5
    return (b.v, len(calls))
run(t12)

print("-- anAdvancingIndexWritesWhereItRead")
def t13():
    n = [0]
    def nxt():
        n[0] = n[0] + 1
        return n[0]
    xs = [0, 10, 20, 30]
    xs[nxt()] += 5
    return xs
run(t13)

print("-- theOrdinaryFormsAreUnaffected")
def t14a():
    x = 1
    x += 2
    return x
run(t14a)
def t14b():
    d = {'a': 1}
    d['a'] += 4
    return d
run(t14b)
def t14c():
    m = [[1, 2]]
    m[0][1] += 9
    return m
run(t14c)
def t14d():
    class B:
        def __init__(self):
            self.v = 2
    b = B()
    b.v += 3
    return b.v
run(t14d)

print("-- theOtherOperatorsTakeTheSamePath")
def t15a():
    xs = [10]
    xs[0] -= 3
    return xs
run(t15a)
def t15b():
    d = {'a': 3}
    d['a'] *= 4
    return d
run(t15b)
def t15c():
    xs = [[1]]
    xs[0] += [2]
    return xs
run(t15c)
def t15d():
    d = {'k': 'a'}
    d['k'] += 'b'
    return d
run(t15d)

print("-- augmentingSomethingAbsentStillFails")
def t16a():
    d = {}
    try:
        d['a'] += 1
    except KeyError:
        r = 'caught'
    return r
run(t16a)
def t16b():
    class B:
        pass
    try:
        B().nope += 1
    except AttributeError:
        r = 'caught'
    return r
run(t16b)
