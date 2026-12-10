# Writes a file of broken programs, for checking where Snippy's reader places its syntax errors
# against CPython (tools/snippy/errors.py says what CPython makes of each): pieces of the given
# programs, a few lines each, with one change of their tokens at random (one taken out, doubled,
# put in from a list of likely mistakes, or two swapped). Only those ast.parse refuses are kept,
# cases between lines of ===.
#
#   python3.14 gen_errors.py <count> <seed> <program.py>... > errors.txt
import ast, io, random, sys, tokenize, warnings

warnings.simplefilter("ignore")
count, seed, files = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3:]
rng = random.Random(seed)

lines = []
for f in files:
    lines.extend(open(f, encoding="utf-8").read().split("\n"))

INSERTS = ["(", ")", "[", "]", "{", "}", ":", "=", ",", ".", ";", "*", "**", "+", "-", "@", "->", ":=", "==",
           "!=", "!", "if", "else", "elif", "for", "in", "not", "is", "and", "or", "lambda", "return", "yield",
           "await", "async", "del", "import", "from", "as", "def", "class", "pass", "with", "try", "except",
           "finally", "while", "global", "nonlocal", "assert", "raise", "True", "None", "1", "1x", "0b2", "07",
           "1_", "1e", "0x", "'", '"', "'''", "f'", "f'{", "t'{x", "b'é'", "\\", "\\ ", "\t", "  ", "$", "?", "`",
           "...", "print", "x", "_", "match", "case", "type", "1.2.3", "u'", "rb'", "\n", "\n  ", "#"]


def tokens(text):
    try:
        return [t for t in tokenize.generate_tokens(io.StringIO(text).readline)
                if t.type not in (tokenize.ENDMARKER, tokenize.DEDENT, tokenize.INDENT)]
    except (tokenize.TokenError, SyntaxError, IndentationError):
        return None


def offset(text, row, col):
    starts = [0]
    for line in text.split("\n"):
        starts.append(starts[-1] + len(line) + 1)
    return starts[row - 1] + col


def mutate(text):
    ts = tokens(text)
    if not ts:
        return None
    t = rng.choice(ts)
    a, b = offset(text, *t.start), offset(text, *t.end)
    how = rng.randrange(4)
    if how == 0:
        return text[:a] + text[b:]
    if how == 1:
        return text[:a] + text[a:b] + text[a:b] + text[b:]
    if how == 2:
        ins = rng.choice(INSERTS)
        sep = rng.choice(["", " "])
        at = rng.choice([a, b])
        return text[:at] + sep + ins + sep + text[at:]
    u = rng.choice(ts)
    c, d = offset(text, *u.start), offset(text, *u.end)
    if c < a:
        a, b, c, d = c, d, a, b
    if c < b:
        return None
    return text[:a] + text[c:d] + text[b:c] + text[a:b] + text[d:]


out = []
seen = set()
while len(out) < count:
    i = rng.randrange(len(lines))
    n = rng.randrange(1, 5)
    piece = "\n".join(lines[i:i + n])
    if "===" in piece or not piece.strip():
        continue
    # The piece from its first line's indentation, so that it can stand alone.
    first = piece.split("\n")[0]
    cut = len(first) - len(first.lstrip())
    piece = "\n".join(l[cut:] if l[:cut].strip() == "" else l for l in piece.split("\n")) + "\n"
    broken = mutate(piece)
    if broken is None or broken in seen or "\n===\n" in broken or "\r" in broken:
        continue
    try:
        ast.parse(broken, "<case>")
        continue
    except SyntaxError:
        pass
    except Exception:
        continue
    seen.add(broken)
    out.append(broken.rstrip("\n") if rng.randrange(3) == 0 else broken)
sys.stdout.write("\n===\n".join(out))
