# random: seeds of each kind and version, getstate and setstate and their round trips, copies,
# and what Random's subclasses override (random() alone, getrandbits() alone, both, seed, the
# class's VERSION), checked against CPython 3.14.
import random, copy, warnings
warnings.simplefilter("ignore")

def words(r):
    st = r.getstate()[1]
    return (st[0], st[1], st[311], st[623], st[624])

R = random.Random
# Seeds: ints by their absolute value, floats by their hash, str/bytes/bytearray by SHA-512 (version 2).
for a in [0, 1, -1, 5, -5, 2**32 - 1, 2**32, 2**32 + 1, 2**64, -2**64, 2**100 + 12345, 10**200, 2**19937 + 3, True, False,
          0.0, -0.0, 1.0, -1.0, 3.5, -3.5, 1e300, -1e300, float("inf"), float("-inf"), 2.0**80, 1e-300,
          "", "a", "abc", "hello world", "\xe9\u20ac\U0001f600", "\x00",
          b"", b"abc", b"\xff\x00\x80", bytearray(b"abc"), bytearray()]:
    r = R(a)
    print(repr(a)[:40] if not isinstance(a, int) or a.bit_length() < 1000 else "big", words(r), r.random(), r.getrandbits(40))
print("int seeds alike", words(R(5)) == words(R(-5)), words(R(3)) == words(R(3.0)), words(R(1)) == words(R(True)),
      words(R("abc")) == words(R(b"abc")) == words(R(bytearray(b"abc"))))

# Versions: 1 for str and bytes (the older narrower seeding), any other but 2 hashes them.
for a in ["", "a", "abc", "hello world", "\xe9\u20acx", "\x00", "\xff" * 50, b"", b"abc", b"\xe9\xff", 77, 7.5]:
    out = []
    for v in [1, 2, 3, 0, -1, True, 1.0, 2.0, "x", None]:
        r = R()
        r.seed(a, v)
        out.append(words(r)[1])
    print("versions", repr(a)[:20], out)
r = R()
r.seed("abc", version=1)
print("v1 keyword", words(r))

# getstate: its shape; setstate brings back the stream, gauss's kept value with it.
r = R(2024)
st = r.getstate()
print("state", type(st).__name__, len(st), st[0], type(st[1]).__name__, len(st[1]), st[1][-1], st[2])
a = [r.random() for i in range(1000)]
r.setstate(st)
print("round trip", a == [r.random() for i in range(1000)])
r.gauss()
st = r.getstate()
print("gauss kept", st[2], r.gauss() == st[2])
r.setstate(st)
print("gauss back", r.gauss() == st[2], r.gauss_next)
r2 = R()
r2.setstate(r.getstate())
print("copied state", r2.random() == r.random(), r2.getstate() == r.getstate())

# setstate's odd states: version 2's words wrap, a word past 32 bits is cut to them, an index of 0.
z = tuple([0] * 624 + [624])
r = R()
r.setstate((3, z, None))
print("zero state", [r.random() for i in range(3)], [r.getrandbits(32) for i in range(3)], r.randrange(10), r.getrandbits(100))
r.setstate((3, tuple([1] * 624 + [0]), None))
print("index 0", [r.getrandbits(32) for i in range(3)])
r.setstate((3, tuple([1] * 624 + [624]), None))
print("all ones", [r.getrandbits(32) for i in range(3)])
r.setstate((3, tuple(range(624)) + (600,), None))
print("index 600", [r.getrandbits(32) for i in range(30)][-3:], r.getstate()[1][-1])
r.setstate((3, tuple([2**32 + 5] + [0] * 623 + [624]), None))
print("cut word", r.getstate()[1][0])
r.setstate((3, tuple([True] + [0] * 623 + [True]), None))
print("bool words", r.getstate()[1][0], r.getstate()[1][-1])
r.setstate((2, tuple([-1, 2**40 + 3] + [0] * 622 + [624]), 0.25))
print("version 2", r.getstate()[1][:2], r.getstate()[1][-1], r.getstate()[2])
r.setstate([3, R(9).getstate()[1], None])
print("list state", r.random() == R(9).random())
r.setstate((3.0, R(9).getstate()[1], "g"))
print("float version", r.getstate()[2])

# Copies have their own generator.
r = R(11)
r.random()
c = copy.copy(r)
d = copy.deepcopy(r)
print("copies", r.random() == c.random() == d.random(), type(c).__name__, c.random() == d.random(), r.getstate() == c.getstate())
print("dict", sorted(r.__dict__), r.__dict__["gauss_next"])

# Subclasses: which of random() and getrandbits() each function uses.
log = []
class Bits(R):
    def getrandbits(self, k):
        log.append("bits%d" % k)
        return super().getrandbits(k)
class Floats(R):
    def random(self):
        log.append("random")
        return super().random()
class Both(R):
    def random(self):
        log.append("random")
        return super().random()
    def getrandbits(self, k):
        log.append("bits%d" % k)
        return super().getrandbits(k)
class FloatsOverBits(Bits):
    def random(self):
        log.append("random")
        return super().random()
class BitsOverFloats(Floats):
    def getrandbits(self, k):
        log.append("bits%d" % k)
        return super().getrandbits(k)
class Inherits(Floats):
    pass
class Mixin:
    def random(self):
        log.append("mixin random")
        self.turn = (getattr(self, "turn", 0) + 0.37) % 1.0
        return self.turn
class Mixed(Mixin, R):
    pass
class Late(R):
    pass
def late_random(self):
    log.append("late random")
    self.turn = (getattr(self, "turn", 0) + 0.37) % 1.0
    return self.turn
Late.random = late_random

calls = [("random", lambda r: r.random()), ("getrandbits", lambda r: r.getrandbits(7)), ("randbytes", lambda r: r.randbytes(3)),
         ("randrange", lambda r: r.randrange(1000)), ("randint", lambda r: r.randint(1, 6)), ("choice", lambda r: r.choice("abcdef")),
         ("shuffle", lambda r: r.shuffle([1, 2, 3, 4])), ("sample", lambda r: r.sample(range(50), 3)),
         ("choices", lambda r: r.choices("abc", k=2)), ("uniform", lambda r: r.uniform(0, 1)), ("gauss", lambda r: r.gauss()),
         ("binomialvariate", lambda r: r.binomialvariate(5, 0.3)), ("randrange big", lambda r: r.randrange(2**60))]
for cls in [R, Bits, Floats, Both, FloatsOverBits, BitsOverFloats, Inherits, Mixed, Late]:
    for name, f in calls:
        log.clear()
        r = cls(3)
        log.clear()
        try:
            v = f(r)
        except Exception as e:
            v = type(e).__name__
        print(cls.__name__, name, repr(v), log[:12])

# seed and __init__: __init__ calls the class's own seed with its one argument, then sets gauss_next.
class OwnSeed(R):
    def seed(self, *args, **kw):
        log.append(("seed", args, kw))
log.clear()
o = OwnSeed(7)
print("own seed", log, o.__dict__)
log.clear()
OwnSeed()
print("own seed none", log)
class SeedThenSuper(R):
    def seed(self, a=None, version=2):
        log.append(("seed", a, version))
        super().seed(a, version)
log.clear()
s = SeedThenSuper("abc")
print("seed then super", log, s.random() == R("abc").random())
class NoInit(R):
    def __init__(self):
        pass
n = NoInit()
print("no init", n.random(), n.getrandbits(9), n.randrange(5))
try:
    n.getstate()
except AttributeError as e:
    print("no init getstate", e)
n.gauss_next = None
print("no init state", n.getstate()[1][:2], n.getstate()[1][-1])
class Versioned(R):
    VERSION = 7
v = Versioned(1)
print("version", v.getstate()[0])
for st in [(7, v.getstate()[1], None), (3, v.getstate()[1], None)]:
    try:
        v.setstate(st)
        print("setstate ok", st[0])
    except ValueError as e:
        print("setstate", e)
class Init(R):
    def __init__(self, x, extra):
        super().__init__(x)
        self.extra = extra
i = Init(5, "e")
print("init", i.random() == R(5).random(), i.extra, sorted(i.__dict__))
print("isinstance", isinstance(i, R), issubclass(random.SystemRandom, R), R.VERSION, i.VERSION)

# SystemRandom: no state, but every function works from its numbers.
s = random.SystemRandom()
print("system", 0 <= s.random() < 1, 0 <= s.randrange(10) < 10, len(s.randbytes(5)), s.getrandbits(0), 0 <= s.getrandbits(100) < 2**100,
      s.seed(5), s.seed(), len(s.sample(range(100), 5)), sorted(s.sample("abc", 3)), 0 <= s.gauss() + 100, s.choice("a"), random.SystemRandom(5).randint(1, 1))
print("module attrs", random.NV_MAGICCONST, random.TWOPI, random.LOG4, random.SG_MAGICCONST, random.BPF, random.RECIP_BPF)
print("names", random.Random.__name__, random.Random.__module__, random.SystemRandom.__name__, type(random.Random(1)).__name__)
