# Every set method and operator against CPython: frozenset and set receivers, none, one or two
# arguments of each kind (list, tuple, dict, frozenset, set, iterator); the result's order, then
# after members taken out and added, and pop(). Drawn by a generator of our own.
seed = 99
def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n
def mkset(frozen=False):
    s = set(draw(200) for _ in range(draw(50)))
    for _ in range(draw(12)): s.discard(draw(200))
    for _ in range(draw(4)): s.add(draw(400) - 100)
    return frozenset(s) if frozen else s
def arg():
    k = draw(6)
    items = [draw(200) for _ in range(draw(50))]
    if k == 0: return items
    if k == 1: return tuple(items)
    if k == 2: return dict.fromkeys(items)
    if k == 3: return frozenset(items)
    if k == 4: return mkset()
    return iter(items)
names = ["union", "intersection", "difference", "symmetric_difference", "update", "intersection_update", "difference_update",
         "symmetric_difference_update", "issubset", "issuperset", "isdisjoint", "copy", "or", "and", "sub", "xor", "ior", "iand", "isub", "ixor"]
for case in range(400):
    frozen = draw(4) == 0
    s = mkset(frozen)
    name = names[draw(len(names))]
    if name in ("update", "intersection_update", "difference_update", "symmetric_difference_update", "ior", "iand", "isub", "ixor") and frozen:
        continue
    nargs = 1 if name in ("symmetric_difference", "symmetric_difference_update", "issubset", "issuperset", "isdisjoint") else draw(3)
    if name == "copy": nargs = 0
    if name in ("or", "and", "sub", "xor", "ior", "iand", "isub", "ixor"):
        o = mkset(draw(2) == 0)
        r = {"or": lambda: s | o, "and": lambda: s & o, "sub": lambda: s - o, "xor": lambda: s ^ o}.get(name)
        if r: out = r()
        else:
            if name == "ior": s |= o
            elif name == "iand": s &= o
            elif name == "isub": s -= o
            else: s ^= o
            out = s
    else:
        args = [arg() for _ in range(nargs)]
        out = getattr(s, name)(*args)
        if out is None: out = s
    if isinstance(out, (set, frozenset)):
        print(case, name, type(out).__name__, list(out))
        for _ in range(3): out.discard(draw(200)) if isinstance(out, set) else None
        if isinstance(out, set):
            out.add(draw(300)); print(" ", list(out), out.pop() if out else None, list(out))
    else:
        print(case, name, out)
