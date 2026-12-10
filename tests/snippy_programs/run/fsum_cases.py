# math.fsum: the exact sum rounded once, checked bit for bit (float.hex) on sums made to be hard:
# half-way cases between two floats (to even, and pushed off it by a tiny rest of either sign),
# cancellation down to subnormals, values spread over the whole exponent range, and the special
# values and errors: NaN, the infinities, both infinities, a sum on the way past the largest float.
import math
import random

def show(xs):
    try:
        r = math.fsum(xs)
        return r.hex() if not math.isnan(r) else "nan"
    except Exception as e:
        return type(e).__name__ + ": " + str(e)

M = 2.0 ** 53
cases = [
    [], [0.0], [-0.0], [-0.0, -0.0], [0.0, -0.0], [0.1] * 10, [1e100, 1.0, -1e100, 1e-100, 1e50, -1.0, -1e50],
    [1.0, 2.0 ** -53], [1.0, 2.0 ** -53, 2.0 ** -106], [1.0, 2.0 ** -53, -2.0 ** -106], [1.0 + 2.0 ** -52, 2.0 ** -53],
    [1.0 + 2.0 ** -52, 2.0 ** -53, -2.0 ** -200], [-1.0, -2.0 ** -53, -2.0 ** -1000], [2.0 ** 1023, 2.0 ** 1023],
    [1.7976931348623157e308, 1e292], [1.7976931348623157e308, 9.979201547673598e291], [1.7976931348623157e308, 9.979201547673599e291],
    [1e308, 1e308, -1e308], [-1e308, -1e308, 1e308, 1e308], [1.7976931348623157e308, -1.7976931348623157e308, 1.7976931348623157e308],
    [float("inf"), 1.0], [float("-inf"), 1e308, 1e308], [float("inf"), float("-inf")], [float("nan"), 1.0], [float("inf"), float("nan")],
    [float("inf"), float("inf")], [1e308, 1e308, float("inf")], [float("inf"), 1e308, 1e308], [5e-324, 5e-324], [5e-324, -5e-324, 1e-320],
    [2.0 ** -1074, 2.0 ** -1022, -2.0 ** -1022], [M, 1.0, -0.5], [M, 1.0, 0.5], [M, 1.0, 0.5, 2.0 ** -60], [M, 1.0, 0.5, -2.0 ** -60],
    [M, -1.0, -0.5], [-M, 1.0, 0.5], [M + 2, 1.0], [M + 2, -1.0], [M, 1.0], [M, -1.0, 2.0 ** -1074], [M, -1.0, -2.0 ** -1074],
    [1, 2, 3], [True, 2.5], [10 ** 20, 0.5], [1e16, 1.0, 1e-16],
    # A NaN or an infinity begins the finite sum again: only what comes after it can overflow.
    [1e308, float("inf"), 1e308], [1e308, float("nan"), 1e308], [1e308, 1e308, -1e308, float("inf")],
    [1e308, float("inf"), float("-inf"), 1e308], [1e308, float("-inf"), 1e308, 1e308], [float("nan"), float("inf"), float("-inf")],
    [float("inf"), float("-inf"), float("nan")], [float("-inf"), float("nan")], [1e308, float("nan"), 1e308, 1e308],
]
for xs in cases:
    print(show(xs))
for bad in [[1, "a"], [2 ** 1100], None, 5, [complex(1, 1)]]:
    print(show(bad))

rng = random.Random(1234)
def pick():
    k = rng.random()
    if k < 0.3:
        return rng.uniform(-1, 1) * 2.0 ** rng.randint(-60, 60)
    if k < 0.5:
        return math.ldexp(rng.choice([-1, 1]) * rng.randint(1, 2 ** 53 - 1), rng.randint(-1074, 970))
    if k < 0.7:
        return rng.choice([-1, 1]) * 2.0 ** rng.randint(-1074, 1023)
    return rng.choice([-1, 1]) * rng.randint(0, 2 ** 53) * 2.0 ** rng.randint(-80, 0)

for n in range(3000):
    size = rng.randint(1, 12)
    xs = [pick() for _ in range(size)]
    if n % 3 == 0:
        # A half-way case: two floats a ulp apart and the half between them, plus a tiny rest or none.
        a = pick()
        if math.isfinite(a) and a != 0:
            u = math.ulp(a)
            xs = [a, u / 2] + ([] if n % 2 else [rng.choice([-1, 1]) * u * 2.0 ** -rng.randint(1, 900)])
            rng.shuffle(xs)
    if n % 11 == 0:
        # Specials among them, and big floats around them.
        xs = xs + [rng.choice([float("inf"), float("-inf"), float("nan"), 1e308, -1e308, 1.7976931348623157e308]) for _ in range(rng.randint(1, 4))]
        rng.shuffle(xs)
    if n % 7 == 0:
        # Cancellation: the floats and their negatives, with a little left over.
        xs = xs + [-x for x in xs] + [pick() * 2.0 ** -rng.randint(0, 200)]
        rng.shuffle(xs)
    print(show(xs))
