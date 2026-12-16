# struct's half floats ('e'): packing (rounding to nearest, ties to even; overflow; NaN and
# infinity; signed zeros; subnormals) and unpacking every bit pattern.
import struct, math, random

def pk(x, order='<'):
    try:
        return struct.pack(order + 'e', x).hex()
    except (OverflowError, struct.error, TypeError) as e:
        return type(e).__name__ + ': ' + str(e)

for x in [0.0, -0.0, 1.0, -1.0, 0.5, 2.0, 65504.0, -65504.0, 65519.99, 65520.0, -65520.0, 65536.0, 1e5, 1e300, -1e300,
          float('inf'), float('-inf'), float('nan'), 6.103515625e-05, 6.097555160522461e-05, 5.960464477539063e-08,
          2.9802322387695312e-08, 2.9802322387695313e-08, 2.98023223876953e-08, 4.4703483581542969e-08, 8.940696716308594e-08,
          1e-8, 1e-300, -1e-300, 5e-324, 1.0009765625, 1.00048828125, 1.00146484375, 1.000732421875, 2049.0, 2051.0, 2050.0, 4097.0,
          0.1, 0.2, 0.3, 1/3, math.pi, -math.e, 1234.5678, 3.0e-5, 65503.99, 65488.0, 65487.99, 65504.00000000001, True, 7, -3, 2**70]:
    print(repr(x), pk(x), pk(x, '>'))
for bad in ['1', None, [1.0], 1j]:
    print(repr(bad), pk(bad))
class F:
    def __float__(self): return 2.5
class I:
    def __index__(self): return 3
print(pk(F()), pk(I()))

# Every bit pattern unpacked (NaNs' payloads shown by repacking).
out = []
for h in range(0, 65536, 1):
    v = struct.unpack('<e', h.to_bytes(2, 'little'))[0]
    if h % 97 == 0 or (h & 0x7c00) in (0, 0x7c00) and h % 7 == 0:
        out.append('%04x %r %s' % (h, v, struct.pack('<e', v).hex() if v == v else '-'))
print(len(out))
for line in out:
    print(line)
print(struct.unpack('>e', bytes([0x7c, 0x00])), struct.unpack('>e', bytes([0xfc, 0x00])), struct.unpack('>e', bytes([0x7e, 0x01])))
print(struct.unpack('>e', bytes([0x80, 0x00])), struct.unpack('>e', bytes([0x00, 0x01])), struct.unpack('>e', bytes([0x83, 0xff])))
# (NaNs' signs and payloads are left out: ww's floats keep neither.)
nan = struct.unpack('<e', bytes([0x01, 0x7e]))[0]
print(nan, math.isnan(nan), struct.pack('<e', float('nan')).hex())

# Round trips, and random doubles packed.
rnd = random.Random(1215)
bad = 0
for i in range(3000):
    h = rnd.randrange(65536)
    if (h & 0x7c00) == 0x7c00 and (h & 0x3ff):
        continue
    v = struct.unpack('<e', h.to_bytes(2, 'little'))[0]
    if struct.pack('<e', v) != h.to_bytes(2, 'little'):
        bad += 1
print('round trips that failed:', bad)
lines = []
for i in range(600):
    e = rnd.randint(-30, 17)
    m = rnd.random() * 2 - 1
    x = math.ldexp(m, e)
    if rnd.random() < 0.3:
        # Near a tie: a half's halfway point, nudged.
        h = rnd.randrange(0x7c00)
        lo = struct.unpack('<e', h.to_bytes(2, 'little'))[0]
        hi = struct.unpack('<e', (h + 1).to_bytes(2, 'little'))[0]
        x = (lo + hi) / 2
        x = rnd.choice([x, math.nextafter(x, 0), math.nextafter(x, math.inf)])
    lines.append(pk(x))
print(' '.join(lines))
print(struct.calcsize('e'), struct.calcsize('<e'), struct.calcsize('@ee'), struct.calcsize('be'), struct.pack('<ee', 1.5, -2.25).hex(), struct.unpack('<2e', b'\x00\x3c\x00\xc0'))
s = struct.Struct('>3e')
print(s.pack(1, 2, 3).hex(), s.unpack(s.pack(0.1, 1e-7, 6e4)))
try:
    s.pack(1, 2, 1e6)
except OverflowError as e:
    print('OverflowError:', e)
print(struct.unpack_from('<e', b'\x00\x00\x00\x3c', 2))
for v in [2**63-1, 2**63, 2**64, -2**63-1, 65504, 65519, 65520, 2**53+1, 2**1100, -2**1100, 10**400, True, False]:
    print(v if v < 10**30 else 'big', pk(v))
class Ix:
    def __index__(self): return 2**70
class Fl:
    def __float__(self): return 1e300
class IntSub(int): pass
for v in [Ix(), Fl(), IntSub(2**70), IntSub(5), IntSub(-70000)]:
    print(type(v).__name__, pk(v))
