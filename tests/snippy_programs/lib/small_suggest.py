# "Did you mean" in an unexpected keyword argument's message: which parameter is suggested.
import random
KEYWORDS = {"if", "in", "is", "as", "or", "and", "not", "def", "del", "for", "try", "None", "True", "False", "elif", "else", "from", "pass", "with", "class", "break", "raise", "while", "yield", "async", "await", "global", "import", "lambda", "return", "assert", "except", "finally", "continue", "nonlocal"}

def call(cands, name):
    ns = {}
    exec("def f(*, " + ", ".join(cands) + "): pass", ns)
    try:
        ns['f'](**{name: 1})
    except TypeError as e:
        return str(e)
    return "no error"

fixed = [
    (["apple"], "appel"), (["apple"], "aple"), (["apple"], "Apple"), (["apple"], "APPLE"),
    (["ab"], "ba"), (["abc"], "abd"), (["abc"], "xyz"), (["a"], "b"), (["a"], "A"),
    (["ab"], "aB"), (["ab"], "AB"), (["abc"], "ABC"), (["abcd"], "ABCD"), (["abcd"], "abxy"),
    (["abcde"], "abxye"), (["abcdef"], "abxyef"), (["abcdefgh"], "abxyzfgh"),
    (["abd", "abe"], "abc"), (["abe", "abd"], "abc"), (["xyz", "abd"], "abc"),
    (["éé"], "éÉa"), (["aé"], "a"), (["中中"], "中"), (["ab中"], "ab"), (["éa"], "Éa"),
    (["a" * 45], "a" * 44 + "b"), (["x" + "a" * 45 + "y"], "x" + "b" * 45 + "y"),
    (["a" * 150 + "b" * 41], "a" * 150), (["a" * 150], "a" * 150 + "b" * 41),
    (["a" * 70 + "b" * 41 + "a" * 80], "a" * 150), (["a" * 70 + "b" * 40 + "a" * 80], "a" * 150),
    (["a" * 70 + "b" * 39 + "a" * 80], "a" * 110 + "c" * 39 + "a" * 40),
    (["key", "reverse"], "kye"), (["key", "reverse"], "revers"), (["key", "reverse"], "x"),
    (["maxsize", "typed"], "maxsiz"), (["sep", "end", "file", "flush"], "fluhs"),
    (["value_", "_value"], "value"), (["Value", "VALUE"], "value"), (["a_b", "a__b"], "ab"),
    (["x1", "x2", "x3"], "x4"), (["x1", "x2", "x3"], "X1"), (["start", "stop", "step"], "stat"),
]
for c, n in fixed:
    m = call(c, n)
    print(m[:70] + " ... " + m[-30:] if len(m) > 110 else m)

# Near the limit of 750 names.
for count in [748, 749, 750, 751]:
    cands = ["zzz%04d" % i for i in range(count - 1)] + ["apple"]
    print(count, call(cands, "appel"))

rnd = random.Random(20261215)
def mutate(s, alpha):
    s = list(s)
    for k in range(rnd.randint(0, 4)):
        op = rnd.randint(0, 3)
        if op == 0 and s:
            del s[rnd.randrange(len(s))]
        elif op == 1:
            s.insert(rnd.randint(0, len(s)), rnd.choice(alpha))
        elif op == 2 and s:
            s[rnd.randrange(len(s))] = rnd.choice(alpha)
        elif s:
            i = rnd.randrange(len(s))
            s[i] = s[i].swapcase()
    r = "".join(s)
    if not r or r[0].isdigit():
        r = "a" + r
    return r

for alpha, longest, rounds in [("abcAB_", 6, 300), ("abcdefghijABCDEFGHIJ", 12, 300), ("aAéÉ中bB", 9, 250),
                               ("ab", 45, 120), ("abcdeABCDE", 50, 120), ("xyXY01_", 20, 200)]:
    for t in range(rounds):
        base = "".join(rnd.choice(alpha) for i in range(rnd.randint(1, longest)))
        cands = [c for c in dict.fromkeys(mutate(base, alpha) for k in range(rnd.randint(1, 6))) if c not in KEYWORDS]
        name = mutate(base, alpha)
        if not cands or name in cands:
            continue
        msg = call(cands, name)
        at = msg.find("Did you mean '")
        print(name, "->", msg[at + 14:-2] if at >= 0 else "-")
