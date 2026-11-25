# A port of Snips' SnippyLambdaUnpackTest.kt (the Snippy plan, part 5.4, step 5):
# lambda, tuple unpacking, functions as values, `is`, and int(x, base).
# Where Snips' answer is not Python's, Python's answer is the one kept.


def err(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__, e)


print("-- aLambdaIsCalledLikeAnyOtherFunction")
double = lambda x: x * 2
print(repr(double(3)))

print("-- aLambdaTakesNoArgumentsOrSeveral")
seven = lambda: 7
print(repr(seven()))
add = lambda a, b: a + b
print(repr(add(4, 5)))
m = lambda a, b, c: a * b * c
print(repr(m(2, 3, 4)))

print("-- aLambdaClosesOverWhereItWasWritten")
def adder(n):
    return lambda x: x + n
add5 = adder(5)
print(repr(add5(10)))

print("-- aLambdaIsAValueAndSoCanBePassedAround")
def apply_twice(f, x):
    return f(f(x))
print(repr(apply_twice(lambda n: n * 3, 2)))

print("-- aLambdaBodyIsOneExpressionAndMayBeATernary")
size = lambda n: 'big' if n > 10 else 'small'
print(repr(size(50)))
print(repr(size(2)))

print("-- aLambdaCanBeCalledStraightOutOfWhereItIsStored")
ops = [lambda x: x + 1, lambda x: x * 2]
print(repr(ops[0](10)))
print(repr(ops[1](10)))
d = {'add': lambda a, b: a + b}
print(repr(d['add'](3, 4)))

print("-- aFunctionThatReturnsAFunctionCanBeCalledTwiceOver")
def adder2(n):
    return lambda x: x + n
print(repr(adder2(5)(10)))

print("-- callingSomethingThatIsNotCallableSaysSo")
xs = [1, 2]
# Snips: #VALUE!; Python: TypeError
err(lambda: xs[0](3))

print("-- lambdasKeptInAListAreWalkedLikeAnyOtherItems")
ops = [lambda x: x + 1, lambda x: x * 2]
out = []
for f in ops:
    out.append(f(10))
print(repr(out))

print("-- aNamedFunctionCanBeGivenAnotherName")
def square(n):
    return n * n
g = square
print(repr(g(7)))

print("-- aNamedFunctionCanBePassedAsAnArgument")
def apply(f, x):
    return f(x)
print(repr(apply(square, 6)))

print("-- severalNamesAreAssignedAtOnce")
a, b = 1, 2
print(repr(a + b))
a, b, c = 1, 2, 3
print(repr((a, b, c)))

print("-- theRightHandSideMayBeAnyIterable")
a, b = [1, 2]
print(repr(a + b))
a, b = (1, 2)
print(repr(a + b))
a, b = 'ab'
print(repr(a + b))

print("-- aSwapNeedsNoTemporary")
a = 1
b = 2
a, b = b, a
print(repr((a, b)))

print("-- theCountsMustMatch")
# Snips: #ERR! for each; Python: ValueError, ValueError, TypeError
try:
    a, b = 1, 2, 3
    print(repr((a, b)))
except Exception as e:
    print(type(e).__name__, e)
try:
    a, b, c = 1, 2
    print(repr((a, b, c)))
except Exception as e:
    print(type(e).__name__, e)
try:
    a, b = 5
    print(repr((a, b)))
except Exception as e:
    print(type(e).__name__, e)

print("-- aLoopUnpacksEachItemItWalks")
total = 0
for a, b in [(1, 2), (3, 4)]:
    total = total + a * b
print(repr(total))

print("-- aDictIsWalkedByKeyAndValue")
d = {'a': 1, 'b': 2}
out = []
for k, v in d.items():
    out.append(k + str(v))
print(repr(out))

print("-- aSingleLoopVariableStillWalksWholeItems")
out = []
for p in [(1, 2), (3, 4)]:
    out.append(p)
print(repr(out))

print("-- unpackingIntoAnIndexOrAnAttributeWorksToo")
xs = [0, 0]
xs[0], xs[1] = 9, 8
print(repr(xs))

print("-- aTrailingCommaStillMakesATuple")
t = 1,
print(repr(t))

print("-- isAsksWhetherTwoNamesAreTheSameObject")
x = None
print(repr(x is None))
x = 0
print(repr(x is None))
x = 5
print(repr(x is not None))

print("-- isIsIdentityAndNotEquality")
a = [1, 2]
b = a
print(repr(a is b))
a = [1, 2]
b = [1, 2]
print(repr(a is b))
a = [1, 2]
b = [1, 2]
print(repr(a == b))

print("-- theBooleanSingletonsCompareAsSingletons")
print(repr((1 == 1) is True))
print(repr((1 == 2) is False))

print("-- isBindsLikeTheOtherComparisons")
x = None
print(repr(x is None and 1 < 2))
x = 1
print(repr(x is None or 1 > 2))

print("-- intReadsAStringInTheBaseItIsGiven")
print(repr(int('ff', 16)))
print(repr(int('FF', 16)))
print(repr(int('101', 2)))
print(repr(int('77', 8)))
print(repr(int('z', 36)))

print("-- intStillDefaultsToBaseTen")
print(repr(int('42')))
print(repr(int('42', 10)))
print(repr(int('-42')))
print(repr(int(7.9)))

print("-- aRadixPrefixIsAcceptedWhenItAgreesWithTheBase")
print(repr(int('0xff', 16)))
print(repr(int('0xff', 0)))
print(repr(int('0b101', 0)))
print(repr(int('42', 0)))
print(repr(int('-0xff', 16)))

print("-- aBadBaseOrABadDigitIsRefused")
# Snips: #VALUE! for each; Python: ValueError
err(lambda: int('ff', 1))
err(lambda: int('ff', 99))
err(lambda: int('ff'))
err(lambda: int('2', 2))
