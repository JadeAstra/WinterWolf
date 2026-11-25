# A port of Snips' SnippyCollectionsTest.kt (the Snippy plan, part 5.4, step 5): tuples, dicts,
# sets and frozensets, bitwise ints, clip and aggregates, each value printed as Python's repr.
# Where Snips' answer is not Python's, Python's answer is the one kept.


def err(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__, e)


print("-- tupleLiteralsAndSingleton")
print(repr((1, 2, 3)))
print(repr((1,)))
print(repr((1)))
print(repr(()))
print(repr((1, 2) + (3, 4)))
print(repr((10, 20, 30)[0] + (1, 2)[1] - 7))

print("-- dictLiteralsLookupAndMutation")
print(repr({"a": 1, "b": 2}))
print(repr({}))
print(repr({"a": 1, "b": 2}["b"]))
d = {"x": 1}
d["y"] = 2
d["x"] += 10
print(repr(d))
print(repr({"a": 1}.get("z", 99)))
print(repr("a" in {"a": 1}))
print(repr(list({"a": 1, "b": 2}.values())))

print("-- dictKeysCollideAcrossNumericTowerLikePython")
print(repr({1: "hit"}[1.0]))
print(repr(len({1: "a", 2.0: "b"})))

print("-- setLiteralsConstructorAndMath")
print(repr(len({1, 2, 3, 3, 2})))
print(repr(set()))
print(repr(len(set())))
print(repr({1, 2} | {3, 4}))
print(repr({1, 2, 3} & {2, 4}))
print(repr({1, 2, 3} - {2}))
print(repr({1, 2, 3} ^ {2, 3, 4}))
print(repr({1, 2} <= {1, 2, 3}))
print(repr(3 in {1, 2, 3}))

print("-- setMutationMethods")
s = {1, 2}
s.add(3)
s.discard(1)
print(repr(s))

print("-- frozensetIsImmutableButSupportsMath")
print(repr(frozenset([1, 2, 3, 1])))
print(repr(frozenset()))
print(repr(frozenset([1, 2]) | frozenset([2, 3])))

print("-- bitwiseOperatorsOnInts")
print(repr(5 | 2))
print(repr(5 & 3))
print(repr(5 ^ 3))

print("-- bitwiseShiftOperators")
print(repr(1 << 4))
print(repr(256 >> 2))
print(repr(3 << 4))
print(repr(1 + 2 << 4))
print(repr(3 << 1 + 1))
print(repr(6 >> 2 & 1))

print("-- clipClampsToRange")
# Snips: clip is shared with its formula language (5, 0, 10, 2.5); Python has no builtin clip.
err(lambda: clip(5, 0, 10))
err(lambda: clip(-3, 0, 10))
err(lambda: clip(42, 0, 10))
err(lambda: clip(2.5, 0, 10))

print("-- aggregatesOverACollection")
print(repr(sum((1, 2, 3))))
print(repr(max({1, 2, 3})))
