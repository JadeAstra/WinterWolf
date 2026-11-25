# A port of Snips' SnippyTowerTest.kt (the Snippy plan, part 5.4, step 5): the numeric tower,
# mutable lists, methods, membership and assignment forms. Snips shows values Snips-style; here
# each is printed as Python gives it. Where Snips' answer is not Python's, Python's is kept.

print("-- intStaysIntFloatStaysFloat")
print(repr(2 ** 100))
print(repr(7 // 2))
print(repr(7 % 2))
print(repr(5 / 2))
print(repr(6 / 2))
print(repr(0.1 + 0.2))  # Snips: 0.3 (display rounding); Python: 0.30000000000000004

print("-- floorDivAndModFollowPythonSigns")
print(repr(-7 // 2))
print(repr(-7 % 2))

print("-- complexArithmetic")
print(repr((1+2j) + (3+4j)))
print(repr((1+2j) * (1+2j)))
print(repr(abs(3+4j)))

print("-- typeReflectsTheTower")
# Snips shows the bare name (int); Python prints the class.
print(type(3))
print(type(3.0))
print(type(3j))
print(type(True))
print(type("x"))

print("-- listMutationAndMethods")
xs = [1, 2, 3]
xs.append(4)
xs[0] = 10
xs.insert(1, 99)
xs.pop()
print(sum(xs))

print("-- augmentedAssignmentScalarAndIndexed")
x = 10
x += 5
print(x)
ys = [1, 2]
ys[0] += 99
print(ys[0])

print("-- membershipOperator")
print(3 in [1, 2, 3])
print(5 not in [1, 2, 3])
print("ell" in "hello")
print("z" in "hello")

print("-- stringMethods")
print("hello".upper())
print("-".join(["a", "b", "c"]))
print(len("a,b,c".split(",")))
print("hello".startswith("he"))

print("-- sortedAndReversedAndMinMax")
print(min([3, 1, 2]))
print(max([3, 1, 2]))
print(sorted([3, 1, 2]))

print("-- functionBuildsAndReturnsAList")
def squares(n):
    out = []
    for i in range(n):
        out.append(i * i)
    return out
print(squares(5))
