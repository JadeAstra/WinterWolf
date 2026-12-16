# random: for many seeds, what each way of drawing integers and choices gives, and how far it
# moves the generator (getstate's index after it), checked against CPython 3.14.
import random

def index_of(r):
    return r.getstate()[1][-1]

def line(*parts):
    print(" ".join(str(p) for p in parts))

seeds = [0, 1, 2, 3, 7, 42, 99, 123, 1000, 2**31, 2**32 - 1, 2**32, 2**64 + 5, -17, 31337]
for s in seeds:
    r = random.Random(s)
    line("seed", s, [r.random() for i in range(3)])
    line("  bits", [r.getrandbits(k) for k in (0, 1, 5, 31, 32, 33, 63, 64, 65, 100, 128)], index_of(r))
    line("  bytes", r.randbytes(0), r.randbytes(1), r.randbytes(3), r.randbytes(4), r.randbytes(9), index_of(r))
    line("  randrange", [r.randrange(10) for i in range(6)], [r.randrange(1, 7) for i in range(6)], index_of(r))
    line("  steps", r.randrange(0, 100, 7), r.randrange(100, 0, -7), r.randrange(-50, 50, 3), r.randrange(5, -5, -1),
         r.randrange(-10, -2), r.randrange(3, 4), r.randrange(1, 2, 5), r.randrange(10, 9, -100), index_of(r))
    line("  huge", r.randrange(2**100), r.randrange(-2**80, 2**80), r.randrange(10**30, 10**31, 10**20),
         r.randrange(2**70, -2**70, -3**20), r.randint(-2**65, 2**65), r.randrange(2**53), r.randrange(2**53 + 1), index_of(r))
    line("  randint", [r.randint(1, 6) for i in range(8)], r.randint(5, 5), r.randint(-3, 3), r.randint(0, 2**32), index_of(r))
    line("  choice", [r.choice("abcdefg") for i in range(8)], r.choice([None]), r.choice(range(10, 1000, 7)),
         r.choice((1, 2)), r.choice(b"xyz"), index_of(r))
    items = list(range(12))
    r.shuffle(items)
    one = ["only"]
    r.shuffle(one)
    empty = []
    r.shuffle(empty)
    line("  shuffle", items, one, empty, index_of(r))
    line("  sample", r.sample(range(10), 4), r.sample("abcdefghij", 10), r.sample(range(1000), 6), r.sample(range(30), 0),
         r.sample([1, 2, 3], 3), index_of(r))
    line("  sample counts", r.sample(["red", "blue"], counts=[4, 2], k=5), r.sample("abc", 3, counts=[0, 5, 1]),
         r.sample(range(3), 2, counts=[10**6, 1, 2]), r.sample("xy", 0, counts=[0, 0]), index_of(r))
    line("  choices", r.choices("abc", k=5), r.choices(range(7), [1, 0, 0, 3, 0, 0, 1], k=6),
         r.choices("abcd", cum_weights=[1, 2, 10, 11], k=4), r.choices([1, 2], k=0), r.choices("ab", k=-3), r.choices("z"), index_of(r))
    line("  choices floats", r.choices("abc", [0.1, 0.2, 0.7], k=4), r.choices("abc", [0, 0, 1e-300], k=2),
         r.choices("abcd", [2.5, 1e10, 3, 0], k=3), index_of(r))
    line("  uniform", r.uniform(1, 10), r.uniform(10, 1), r.uniform(-1.5, 1.5), r.uniform(3, 3), r.uniform(0, 2**60), index_of(r))
    line("  triangular", r.triangular(), r.triangular(0, 10, 3), r.triangular(5, 1), r.triangular(5, 1, 2), r.triangular(1, 1, 1),
         r.triangular(2, 2), r.triangular(0, 1, 0), r.triangular(0, 1, 1), r.triangular(-1, 1, None), r.triangular(2, 3, 7), index_of(r))

# Sampling: where the pool gives way to the set of chosen indexes (both draw differently).
for n, k in [(21, 5), (22, 5), (85, 6), (86, 6), (85, 21), (86, 21), (277, 22), (278, 22), (1045, 100), (1046, 100), (1046, 0)]:
    r = random.Random(n * 1000 + k)
    got = r.sample(range(n), k)
    line("sample", n, k, got[:8], len(got), len(set(got)), index_of(r))

# A sample of a sample: sub-slices are samples too, and the population is left as it was.
pop = list("abcdefghijklmnopqrstuvwxyz")
r = random.Random(5)
s = r.sample(pop, 26)
line("full sample", "".join(s), "".join(pop), sorted(s) == pop)

# Module functions share one generator.
random.seed(2024)
line("module", random.random(), random.randrange(100), random.choice("xyz"), random.sample(range(5), 2),
     random.choices("ab", k=3), random.getrandbits(20), random.randbytes(2), random.randint(1, 3), random.uniform(0, 1))
x = list(range(5))
random.shuffle(x)
line("module shuffle", x)

# Long streams: the generator past several refills of its 624 words.
r = random.Random(12345)
total = 0
for i in range(5000):
    total ^= r.getrandbits(32)
line("xor of 5000 words", total, index_of(r))
r = random.Random(54321)
acc = 0.0
for i in range(3000):
    acc += r.random()
line("sum of 3000 floats", acc)
r = random.Random(777)
line("randbelow streams", [r.randrange(n) for n in (1, 2, 3, 4, 5, 6, 7, 8, 9, 15, 16, 17, 31, 32, 33, 1000, 1023, 1024, 1025)])
line("big randbelow", [r.randrange(2**k + 1) for k in (31, 32, 33, 63, 64, 65, 127, 128, 200)])
