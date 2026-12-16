# Comparing lists and tuples: the first pair not equal compared by the same operator, its result as it is.
class R:
    def __init__(self, n): self.n = n
    def __eq__(self, o): print("eq", self.n, getattr(o, "n", o)); return isinstance(o, R) and self.n == o.n
    def __lt__(self, o): print("lt", self.n, o.n); return "LT"
    def __gt__(self, o): print("gt", self.n, o.n); return "GT"
    def __le__(self, o): print("le", self.n, o.n); return NotImplemented
    def __ge__(self, o): print("ge", self.n, o.n); return 0
    __hash__ = None
for a, b in (([R(1), R(2)], [R(1), R(3)]), ((R(5),), (R(6),)), ([R(1)], [R(1), R(2)])):
    for name, f in (("<", lambda: a < b), ("<=", lambda: a <= b), (">", lambda: a > b), (">=", lambda: a >= b)):
        try:
            print(name, repr(f()))
        except TypeError as e:
            print(name, "TypeError", e)
print(max([[R(1)], [R(2)]], key=lambda l: l[0].n)[0].n)
print([1, 2] < [1, 3], (1, 2) >= (1, 2), [1] > [], [float("nan")] < [float("nan")], [1, "a"] < [1, "b"])
try:
    [1, 2] < [1, "x"]
except TypeError as e:
    print(e)
