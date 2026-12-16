# + and += with bytes or bytearray on the left and something that is not bytes-like.
for a, b in ((b",", "x"), ("x", b","), (bytearray(b"a"), "x"), (b"a", 1), (b"a", [1]), (1, b"a"), (b"a", None),
             ("a", 1), ([1], "a"), ((1,), [1]), ([1], (1,)), (b"a", bytearray(b"b")), (bytearray(b"a"), b"b"),
             ([1], None), ((1,), "a"), (b"a", memoryview(b"m")), (memoryview(b"a"), "x"), (b"a", 1.5)):
    try:
        print(repr(a + b))
    except TypeError as e:
        print(e)
x = b"a"
try:
    x += "s"
except TypeError as e:
    print(e)
y = bytearray(b"a")
try:
    y += 5
except TypeError as e:
    print(e)
y += b"b"
y += memoryview(b"c")
print(y)


class R:
    def __radd__(self, other):
        return ("radd", other)


print(b"a" + R(), bytearray(b"q") + R())
y += R()
print(y)


class B(bytes):
    pass


class BA(bytearray):
    pass


for f in (lambda: B(b"a") + "x", lambda: BA(b"a") + 1, lambda: B(b"a") + b"b", lambda: BA(b"a") * 2, lambda: 2 * B(b"z"),
          lambda: b"a".__add__(b"b"), lambda: b"ab".__mul__(2), lambda: b"a" * R()):
    try:
        print(repr(f()))
    except TypeError as e:
        print(e)
z = B(b"q")
try:
    z += 5
except TypeError as e:
    print(e)
