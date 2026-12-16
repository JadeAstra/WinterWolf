# str() with an encoding or errors: CPython's TypeErrors and LookupErrors where they do not fit.
cases = [
    (-2, True), (-2, "utf-8"), (b"ab", True), (b"ab", 1), (b"ab", "utf-8", 5), (b"ab", None),
    (b"ab", "utf-8", None), (bytearray(b"ab"), "ascii"), (memoryview(b"ab"), "ascii"), ("ab", "utf-8"),
    (b"ab", "no-such"), (b"\xff", "utf-8", "no-such"), (b"\xff", "utf-8", "replace"), (b"ab", "utf-8", "strict", 1),
    (1.5, "utf-8"), (None, "utf-8"), ([1], "utf-8"),
]
for args in cases:
    try:
        print(repr(str(*args)))
    except (TypeError, LookupError, UnicodeError) as e:
        print(type(e).__name__, e)
for kw in ({"object": b"ab", "encoding": "ascii"}, {"encoding": "ascii"}, {"errors": "strict"}, {"object": 5},
           {"object": 5, "errors": "strict"}, {"object": b"x", "encoding": 3}, {"bad": 1}, {"object": b"ab", "errors": 2}):
    try:
        print(repr(str(**kw)))
    except (TypeError, LookupError) as e:
        print(type(e).__name__, e)
class S(str):
    pass
for args in ((b"ab", "ascii"), (-2, True), (b"ab", 1)):
    try:
        v = S(*args)
        print(type(v).__name__, repr(v))
    except TypeError as e:
        print(type(e).__name__, e)
