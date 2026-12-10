# Numbers' hashes (floats from any bits, ints at the edges, tuples, complex), float divmod, //
# and %, and complex powers with whole exponents, against CPython; drawn by a generator of our own.
import struct
seed = 4242
def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n
def bits64():
    return (draw(1 << 32) << 32) | draw(1 << 32)
def anyfloat():
    k = draw(6)
    if k == 0:
        return struct.unpack("<d", struct.pack("<Q", bits64()))[0]
    if k == 1:
        return (draw(2000001) - 1000000) / (1 + draw(1000))
    if k == 2:
        return float(draw(1 << 30) - (1 << 29)) * 2.0 ** (draw(200) - 100)
    if k == 3:
        return [0.0, -0.0, 1e-320, -5e-324, 1.5, -2.5, 1e308, -1e308, 2.0 ** 63, 2.0 ** 61, 2.0 ** 61 - 1024][draw(11)]
    if k == 4:
        return struct.unpack("<d", struct.pack("<Q", bits64() & 0x800FFFFFFFFFFFFF))[0]
    return draw(100) * 0.1 - 5
for i in range(1000):
    x = anyfloat()
    if x != x:
        continue
    print(repr(x), hash(x))
for i in range(1000):
    a, b = anyfloat(), anyfloat()
    if a != a or b != b or b == 0.0:
        continue
    try:
        q, r = divmod(a, b)
        print(repr(a), repr(b), repr(q), repr(r), repr(a // b), repr(a % b))
    except Exception as e:
        print(repr(a), repr(b), type(e).__name__, e)
def anyhashable(depth=0):
    k = draw(6)
    if k == 0 and depth < 3:
        return tuple(anyhashable(depth + 1) for _ in range(draw(5)))
    if k == 1:
        return anyfloat()
    if k == 2:
        return "s" + str(draw(100))
    if k == 3:
        return complex(anyfloat(), anyfloat())
    if k == 4:
        return draw(1 << 40) - (1 << 39)
    return (1 << draw(100)) * (1 if draw(2) else -1)
for i in range(600):
    t = tuple(anyhashable() for _ in range(draw(6)))
    if any(x != x for x in t if isinstance(x, float)) or "nan" in repr(t):
        continue
    print(hash(t))
for i in range(300):
    a = complex(draw(41) / 4 - 5, draw(41) / 4 - 5)
    b = complex(draw(13) - 6, 0)
    try:
        print(repr(a), repr(b), repr(a ** b))
    except Exception as e:
        print(repr(a), repr(b), type(e).__name__, e)
print(hash(-2**63), hash(-2**63 + 1), hash(2**63 - 1), hash(-1), hash(-2), hash(2**61 - 1), hash(-(2**61 - 1)), hash(2**61), hash(float(-2**63)))
print(divmod(-0.0, 5.0), divmod(0.0, -5.0), divmod(-0.0, -5.0), divmod(5.0, float("inf")), divmod(-5.0, float("inf")))
