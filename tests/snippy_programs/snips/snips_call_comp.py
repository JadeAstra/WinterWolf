# A port of Snips' SnippyCallAndCompTest.kt (the Snippy plan, part 5.4, step 5): default values,
# keyword arguments, built-ins counting their arguments, and comprehensions. Each assertion prints
# its value; where Snips' answer is not Python's, Python's answer is the one kept.
# sqrt, log and clip are Snips built-ins: sqrt and log come from math here, clip is written below.

from math import sqrt, log


def clip(x, lo, hi):
    # Snips' built-in clip(x, lo, hi): x limited to lo..hi.
    return lo if x < lo else hi if x > hi else x


def err(thunk):
    # What Snips shows as "#ERR!": the error's kind and message, and the program goes on.
    try:
        v = thunk()
        print("no error:", repr(v))
    except Exception as e:
        print(type(e).__name__ + ":", e)


def syntax():
    # Mistakes refused where they are written, a SyntaxError as the script is read: the host's to
    # see, in tests/snippy_snips_host.ww (each of Snips' snippets there with its line).
    print("SyntaxError: in tests/snippy_snips_host.ww")


# ---- default parameter values ----

def aParameterMayHaveADefault():
    print("-- aParameterMayHaveADefault")

    def f(a, b=10):
        return a + b
    print(f(1))
    print(f(1, 2))


def severalDefaultsMayBeFilledFromTheLeft():
    print("-- severalDefaultsMayBeFilledFromTheLeft")

    def f(a, b=2, c=3):
        return a * 100 + b * 10 + c
    print((f(1), f(1, 9), f(1, 9, 8)))


def aLambdaTakesDefaultsToo():
    print("-- aLambdaTakesDefaultsToo")
    f = lambda a, b=10: a + b
    print(f(1))
    print(f(1, 2))


def aDefaultIsFreshEachCallRatherThanSharedAcrossThem():
    print("-- aDefaultIsFreshEachCallRatherThanSharedAcrossThem")

    def add(x, acc=[]):
        acc.append(x)
        return acc
    # Snips: ([1], [2]) (a default made at each call); Python: ([1, 2], [1, 2]) (one list, made once)
    print((add(1), add(2)))


n = 7


def f_n(a=n):
    return a


def aDefaultSeesTheScopeTheFunctionWasDefinedIn():
    print("-- aDefaultSeesTheScopeTheFunctionWasDefinedIn")
    print(f_n())


def aParameterWithoutADefaultMayNotFollowOneWithIt():
    print("-- aParameterWithoutADefaultMayNotFollowOneWithIt")
    syntax()


def aMissingRequiredArgumentSaysWhichOne():
    print("-- aMissingRequiredArgumentSaysWhichOne")

    def f(a, b):
        return a
    err(lambda: f(1))
    try:
        f(1)
    except TypeError as e:
        print("'b'" in str(e))


def anUnexpectedKeywordArgumentNamesItself():
    print("-- anUnexpectedKeywordArgumentNamesItself")

    def f(a):
        return a
    err(lambda: f(a=1, zz=2))
    try:
        f(a=1, zz=2)
    except TypeError as e:
        print("zz" in str(e))


# ---- keyword arguments ----

def anArgumentMayBeGivenByName():
    print("-- anArgumentMayBeGivenByName")

    def f(a, b):
        return a - b
    print(f(a=5, b=2))


def namedArgumentsMayBeGivenInAnyOrder():
    print("-- namedArgumentsMayBeGivenInAnyOrder")

    def f(a, b):
        return a - b
    print(f(b=2, a=5))


def positionalAndNamedArgumentsMix():
    print("-- positionalAndNamedArgumentsMix")

    def f(a, b):
        return a - b
    print(f(5, b=2))

    def g(a, b, c=100):
        return a - b + c
    print(g(5, b=2))


def aNamedArgumentOverridesJustThatDefault():
    print("-- aNamedArgumentOverridesJustThatDefault")

    def box(w, h=1, d=1):
        return w * h * d
    print((box(2), box(2, d=5), box(2, h=3, d=5)))


def theWaysOfGettingItWrongAreEachRefused():
    print("-- theWaysOfGettingItWrongAreEachRefused")

    def f(a, b):
        return a

    def g(a):
        return a
    err(lambda: f(1, 2, c=3))                              # no such parameter
    err(lambda: f(1, a=2))                                 # two values for one parameter
    syntax()                                               # positional after keyword
    err(lambda: g(1, 2))                                   # more positionals than parameters


def aMethodTakesNamedArgumentsToo():
    print("-- aMethodTakesNamedArgumentsToo")

    class Box:
        def __init__(self, w, h=1):
            self.w = w
            self.h = h

        def area(self, scale=1):
            return self.w * self.h * scale
    b = Box(3, h=2)
    print((b.area(), b.area(scale=10)))


def aBuiltinTakesItsDocumentedParameterByName():
    print("-- aBuiltinTakesItsDocumentedParameterByName")
    print(int('ff', base=16))
    print(round(3.14159, ndigits=2))
    print(sum([1, 2, 3], start=10))


def sortedTakesKeyAndReverse():
    print("-- sortedTakesKeyAndReverse")
    print(sorted([1, 2, 3], key=lambda n: -n))
    print(sorted([1, 2, 3], reverse=True))
    print(sorted(['ccc', 'a', 'bb'], key=len))
    print(sorted(['a', 'ccc', 'bb'], key=len, reverse=True))


def sortedIsStableAndReverseDoesNotFlipTies():
    print("-- sortedIsStableAndReverseDoesNotFlipTies")
    print(sorted(['bb', 'aa', 'c'], key=len, reverse=True))


def aLaterNamedArgumentMayBeGivenWithoutTheOneBeforeIt():
    print("-- aLaterNamedArgumentMayBeGivenWithoutTheOneBeforeIt")
    print(sorted([1, 2, 3], reverse=True))
    print(sorted([3, 1, 2], reverse=False))


def aBuiltinIsAValueLikeAnyOtherFunction():
    print("-- aBuiltinIsAValueLikeAnyOtherFunction")
    f = len
    print(f([1, 2]))

    def ap(f, x):
        return f(x)
    print(ap(len, [1, 2]))
    print([abs(n) * abs(n) for n in [-1, 2, -3]])


def rangeTakesItsArgumentsOnlyByPosition():
    print("-- rangeTakesItsArgumentsOnlyByPosition")
    err(lambda: list(range(stop=3)))
    print(list(range(3)))


def aBuiltinRefusesANameItDoesNotHave():
    print("-- aBuiltinRefusesANameItDoesNotHave")
    err(lambda: sorted([1, 2], nosuch=1))
    err(lambda: len([1, 2], x=1))


# ---- built-ins count their arguments ----

def aBuiltinGivenTooManyArgumentsSaysSo():
    print("-- aBuiltinGivenTooManyArgumentsSaysSo")
    err(lambda: len([1, 2], 99))
    err(lambda: abs(-3, 99))
    err(lambda: sqrt(4, 99))
    err(lambda: reversed([1, 2], 99))
    err(lambda: ord('a', 99))


def aBuiltinGivenTooFewSaysSoToo():
    print("-- aBuiltinGivenTooFewSaysSoToo")
    err(lambda: clip(1, 2))
    err(lambda: isinstance(1))
    err(lambda: min())


def theArgumentsBuiltinsDoTakeStillWork():
    print("-- theArgumentsBuiltinsDoTakeStillWork")
    print(list(range(1, 6, 2)))
    print(list(range(3)))
    print(min(3, 1, 2))
    print(sum([1, 2, 3]))
    print(complex(1, 2))
    print(list())
    print(log(100, 10))
    print(clip(5, 1, 3), clip(0, 1, 3), clip(2, 1, 3))


# ---- comprehensions ----

def aListComprehensionBuildsAList():
    print("-- aListComprehensionBuildsAList")
    print([n * 2 for n in [1, 2, 3]])


def anIfClauseFiltersIt():
    print("-- anIfClauseFiltersIt")
    print([n for n in [1, 2, 3, 4] if n % 2 == 0])
    print([n for n in [1, 2, 3, 4] if n % 2 == 0 if n > 2])


def clausesNestLeftToRight():
    print("-- clausesNestLeftToRight")
    print([x for r in [[1, 2], [3, 4]] for x in r])
    print([x for r in [[1, 2], [3, 4]] for x in r if x % 2 == 0])


def aComprehensionCanUnpackWhatItWalks():
    print("-- aComprehensionCanUnpackWhatItWalks")
    print([a + b for a, b in [(1, 2), (3, 4)]])


def theSetAndDictFormsExist():
    print("-- theSetAndDictFormsExist")
    print({n for n in [1, 1, 2]})
    print({k: v for k, v in [('a', 1), ('b', 2)]})
    print({n: n * n for n in [1, 2]})


def aGeneratorFormWorksWhereverAnIterableDoes():
    print("-- aGeneratorFormWorksWhereverAnIterableDoes")
    print(sum(n for n in [1, 2, 3]))
    print(list((n for n in [1, 2])))
    print(sum((n for n in [1, 2, 3])))


def comprehensionsNest():
    print("-- comprehensionsNest")
    print([[a for a in r] for r in [[1], [2]]])


x = 'kept'
y = [x for x in [1, 2, 3]]


def theLoopVariableDoesNotLeakOut():
    print("-- theLoopVariableDoesNotLeakOut")
    print(repr(x))
    print(y)


base = 10


def aComprehensionSeesTheNamesAroundIt():
    print("-- aComprehensionSeesTheNamesAroundIt")
    print([base + n for n in [1, 2]])


def aComprehensionMayCallAnythingCallable():
    print("-- aComprehensionMayCallAnythingCallable")
    ops = [lambda x: x + 1, lambda x: x * 2]
    print([f(10) for f in ops])

    def sq(n):
        return n * n
    print([sq(n) for n in [1, 2]])


def anEmptyIterableGivesAnEmptyResult():
    print("-- anEmptyIterableGivesAnEmptyResult")
    print([n for n in []])
    print([n for n in [1, 2] if False])


def theOrdinaryBracketFormsStillMeanWhatTheyDid():
    print("-- theOrdinaryBracketFormsStillMeanWhatTheyDid")
    print([1, 2])
    print({1, 2})
    print({'a': 1})
    print((1, 2))
    print((1 + 2))
    print({})


aParameterMayHaveADefault()
severalDefaultsMayBeFilledFromTheLeft()
aLambdaTakesDefaultsToo()
aDefaultIsFreshEachCallRatherThanSharedAcrossThem()
aDefaultSeesTheScopeTheFunctionWasDefinedIn()
aParameterWithoutADefaultMayNotFollowOneWithIt()
aMissingRequiredArgumentSaysWhichOne()
anUnexpectedKeywordArgumentNamesItself()
anArgumentMayBeGivenByName()
namedArgumentsMayBeGivenInAnyOrder()
positionalAndNamedArgumentsMix()
aNamedArgumentOverridesJustThatDefault()
theWaysOfGettingItWrongAreEachRefused()
aMethodTakesNamedArgumentsToo()
aBuiltinTakesItsDocumentedParameterByName()
sortedTakesKeyAndReverse()
sortedIsStableAndReverseDoesNotFlipTies()
aLaterNamedArgumentMayBeGivenWithoutTheOneBeforeIt()
aBuiltinIsAValueLikeAnyOtherFunction()
rangeTakesItsArgumentsOnlyByPosition()
aBuiltinRefusesANameItDoesNotHave()
aBuiltinGivenTooManyArgumentsSaysSo()
aBuiltinGivenTooFewSaysSoToo()
theArgumentsBuiltinsDoTakeStillWork()
aListComprehensionBuildsAList()
anIfClauseFiltersIt()
clausesNestLeftToRight()
aComprehensionCanUnpackWhatItWalks()
theSetAndDictFormsExist()
aGeneratorFormWorksWhereverAnIterableDoes()
comprehensionsNest()
theLoopVariableDoesNotLeakOut()
aComprehensionSeesTheNamesAroundIt()
aComprehensionMayCallAnythingCallable()
anEmptyIterableGivesAnEmptyResult()
theOrdinaryBracketFormsStillMeanWhatTheyDid()
