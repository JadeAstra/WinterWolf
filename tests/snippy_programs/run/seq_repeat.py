# * and += / *= between sequences and other objects: the reflected method's turn, __index__ counts, CPython's messages.
class R: pass
class L(list): pass
for a, b in (("ab", R()), ([1], R()), ((1,), R()), (b"a", R()), (bytearray(b"a"), R()), (2.5, "ab"), ("ab", 2.5), (R(), "ab"), ("a", "b"), (L([1]), R()), (R(), L()), (None, b"x"), (b"x", None), (2.5, [1])):
    try: print(a * b)
    except TypeError as e: print(e)
x = [1]
try: x *= R()
except TypeError as e: print(e)
y = bytearray(b"a")
try: y *= R()
except TypeError as e: print(e)
class RR:
    def __radd__(self, o): return ("radd", type(o).__name__)
    def __rmul__(self, o): return ("rmul", type(o).__name__)
class I:
    def __index__(self): return 2
class IR(I):
    def __rmul__(self, o): return "rmul wins"
x = [1]; x += RR(); print(x)
x = [1]; x *= RR(); print(x)
x = [1]; x *= I(); print(x)
x = [1]; x *= IR(); print(x)
y = bytearray(b"a"); y *= I(); print(y)
y = bytearray(b"a"); y *= RR(); print(y)
print("ab" * I(), [0] * I(), I() * (1,), b"q" * I())
x = [1]; x += (2, 3); print(x)
try:
    x = [1]; x += 5
except TypeError as e: print(e)
class R2:
    def __radd__(self, o): return ("radd", type(o).__name__)
    def __rmul__(self, o): return ("rmul", type(o).__name__)
for a in ("x", [1], (1,), b"a", bytearray(b"a"), 1, 1.5, {1}, frozenset(), {"a": 1}, 1j, memoryview(b"a")):
    for f in (lambda: a + R2(), lambda: a * R2()):
        try: print(f())
        except Exception as e: print(type(e).__name__, str(e)[:60])
