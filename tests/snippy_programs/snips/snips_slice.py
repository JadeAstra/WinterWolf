# A port of Snips' SnippySliceTest.kt (the Snippy plan, part 5.4, step 5):
# reading slices, assigning through them, and slices reaching __getitem__.
# Where Snips' answer is not Python's, Python's answer is the one kept.


def err(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__, e)


print("-- aSliceTakesARunOfAList")
print(repr([1, 2, 3, 4][1:3]))
print(repr([1, 2, 3, 4][:]))

print("-- eitherEndMayBeLeftOut")
print(repr([1, 2, 3, 4][:2]))
print(repr([1, 2, 3, 4][2:]))

print("-- aNegativeBoundCountsFromTheEnd")
print(repr([1, 2, 3, 4][-2:]))
print(repr([1, 2, 3, 4][:-1]))
print(repr([1, 2, 3, 4][-3:-1]))

print("-- boundsAreClampedRatherThanRefused")
print(repr([1, 2, 3][:99]))
print(repr([1, 2, 3][99:]))
print(repr([1, 2, 3][-99:]))
print(repr([1, 2, 3][2:1]))
print(repr([][0:5]))

print("-- aStepSkips")
print(repr([1, 2, 3, 4, 5][::2]))
print(repr([1, 2, 3, 4, 5][1::2]))
print(repr([1, 2, 3, 4, 5][1:5:2]))

print("-- aNegativeStepWalksBackwards")
print(repr([1, 2, 3, 4][::-1]))
print(repr([1, 2, 3, 4][::-2]))
print(repr([1, 2, 3, 4][2:0:-1]))

print("-- aZeroStepHasNoMeaning")
# Snips: #VALUE!; Python: ValueError
err(lambda: [1, 2, 3][::0])

print("-- aSliceGivesBackTheSameKindOfThing")
print(repr([1, 2, 3][0:2]))
print(repr((1, 2, 3)[0:2]))
print(repr('abcd'[0:2]))

print("-- stringsSliceTheSameWay")
print(repr('abcd'[::-1]))
print(repr('abcd'[1:]))
print(repr('abcd'[::2]))
print(repr('abcd'[2:1]))

print("-- aSliceIsACopyAndNotAWindow")
xs = [1, 2, 3]
ys = xs[:]
ys[0] = 99
print(repr(xs))
print(repr(ys))

print("-- plainIndexingIsUnchanged")
print(repr([1, 2, 3][1]))
print(repr([1, 2, 3][-1]))
print(repr('abc'[1]))
print(repr({'a': 1}['a']))
# Snips: #ERR!; Python: IndexError
err(lambda: [1, 2, 3][9])

print("-- aSliceCanBeComputed")
n = 1
m = 3
print(repr([1, 2, 3, 4][n:m]))
xs = [1, 2, 3, 4, 5]
print(repr(xs[len(xs) - 3:]))

print("-- sliceWorksWithTheOtherThingsAddedAlongsideIt")
def top(xs, n=2):
    return sorted(xs, reverse=True)[0:n]
print(repr(top([3, 1, 4, 1, 5], n=3)))
xs = [1, 2, 3]
print(repr([xs[i:i + 2] for i in [0, 1]]))

print("-- aRunOfAListCanBeReplaced")
xs = [1, 2, 3, 4]
xs[1:3] = [9, 8]
print(repr(xs))

print("-- aStepOneSliceMayChangeTheLength")
xs = [1, 2, 3, 4]
xs[1:3] = [9]
print(repr(xs))
xs = [1, 2, 3, 4]
xs[1:3] = [9, 8, 7]
print(repr(xs))
xs = [1, 2, 3, 4]
xs[1:3] = []
print(repr(xs))
xs = [1, 2]
xs[1:1] = [9]
print(repr(xs))
xs = [1, 2]
xs[0:0] = [9]
print(repr(xs))

print("-- anExtendedSliceMustMatchLengths")
xs = [1, 2, 3]
xs[::2] = [9, 8]
print(repr(xs))
# Snips: #VALUE! for the next two; Python: ValueError
xs = [1, 2, 3]
try:
    xs[::2] = [9]
    print(repr(xs))
except Exception as e:
    print(type(e).__name__, e)
xs = [1, 2, 3]
try:
    xs[::2] = [9, 8, 7]
    print(repr(xs))
except Exception as e:
    print(type(e).__name__, e)

print("-- theRightHandSideMayBeAnyIterable")
xs = [1, 2, 3]
xs[1:] = (9, 8)
print(repr(xs))
xs = [1, 2, 3]
xs[1:] = 'ab'
print(repr(xs))

print("-- whatCannotBeAssignedThroughStillCannotBe")
# Snips: #VALUE! for each; Python: TypeError
t = (1, 2, 3)
try:
    t[0:2] = [9, 8]
    print(repr(t))
except Exception as e:
    print(type(e).__name__, e)
s = 'abc'
try:
    s[0:2] = 'xy'
    print(repr(s))
except Exception as e:
    print(type(e).__name__, e)

print("-- aUserClassReceivesTheSliceAndCanReadIt")
class Probe:
    def __getitem__(self, k):
        return (k.start, k.stop, k.step)
print(repr(Probe()[1:9:2]))

print("-- anOmittedPartReadsAsNone")
print(repr(Probe()[:5]))

print("-- aPlainIndexStillReachesGetitemUnchanged")
class Probe2:
    def __getitem__(self, k):
        return k * 10
print(repr(Probe2()[4]))
