# fnmatch, glob and pathlib's glob over random patterns, checked against CPython: the regular
# expressions fnmatch.translate and glob.translate make (with both kinds of separators, recursive
# and include_hidden), what they match, and the paths glob.glob and Path.glob find in a tree made
# here (sorted, with /, as the order a directory is listed in is the system's).
import fnmatch
import glob
import os
import pathlib
import random
import sys

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)

def pattern(alphabet, lo, hi):
    return "".join(rng.choice(alphabet) for _ in range(rng.randint(lo, hi)))

print("-- fnmatch")
for trial in range(500):
    pat = pattern(["a", "b", "z", "*", "*", "?", "[", "]", "!", "-", "^", "\\", ".", "/", "&", "~", "|", "a-c", "[!", "[]", "**"], 0, 7)
    names = [pattern("abz.-/^]!\n\\", 0, 5) for _ in range(12)]
    t = fnmatch.translate(pat)
    print(repr(pat), repr(t), [n for n in names if fnmatch.fnmatchcase(n, pat)])

print("-- glob.translate")
for trial in range(300):
    pat = pattern(["a", "b", "*", "**", "?", "[ab]", "[!a]", "/", "/", "\\", ".", ".h", "**/", "/**"], 0, 6)
    rec = rng.random() < 0.5
    hid = rng.random() < 0.5
    seps = rng.choice(["/", ("\\", "/"), "\\", ":/"])
    t = glob.translate(pat, recursive=rec, include_hidden=hid, seps=seps)
    import re
    r = re.compile(t)
    paths = [pattern(["a", "b", "/", ".", ".h", "\\", "ab", ":"], 0, 6) for _ in range(12)]
    print(repr(pat), rec, hid, repr(seps), repr(t), [p for p in paths if r.match(p)])

print("-- glob.escape")
for trial in range(60):
    p = pattern(["a", "*", "?", "[", "]", "/", "b."], 0, 6).lstrip("/")   # (// starts a drive on Windows)
    print(repr(p), repr(glob.escape(p)), glob.has_magic(p))

print("-- glob.glob")
base = os.environ.get("GLOBBASE") or os.environ.get("TEMP") or os.environ.get("TMP") or os.environ.get("TMPDIR") or "/tmp"
work = os.path.join(base, "snippy-globr-%d" % os.getpid())
start = os.getcwd()
os.mkdir(work)
os.chdir(work)
files = ["a.py", "b.txt", "ab", ".h.py", ".hd/x.py", "d/x.py", "d/y.txt", "d/.z", "d/e/w.py", "d/e/f/v.py", "d/e/.g/u.py",
         "e/a.py", "e/e/e.txt", "x[1].txt", "r[x]/r.py"]
for f in files:
    os.makedirs(os.path.dirname(f) or ".", exist_ok=True)
    open(f, "w").close()
os.makedirs("empty/inner", exist_ok=True)

# A pattern that stays inside the tree: not from the root, and no .. above where it starts (** as
# no directory at all), nor after a name that may not be there.
def inside(pat, depth):
    if pat.startswith("/"):
        return False
    before = "x"
    for part in pat.split("/"):
        if part == "..":
            # Only after a wildcard, which matches directories that are there alone: Linux finds no
            # nope/.. where nope is not there, Windows takes the .. away from the text first.
            depth -= 1
            if depth < 0 or not glob.has_magic(before):
                return False
        elif part not in ("", ".", "**"):
            depth += 1
        before = part
    return True

def tryPattern(depth):
    while True:
        pat = "/".join(rng.choice(parts) for _ in range(rng.randint(1, 4)))
        if inside(pat, depth):
            return pat

def show(paths):
    return sorted(p.replace("\\", "/") for p in paths)

parts = ["*", "**", "?", "d", "e", "f", "*.py", "*.txt", "[de]", "[!d]*", ".*", ".hd", "x*", "a.py", "nope", "..", ".", "", "empty", "inner",
         "r[[]x]", "x[[]1].txt", "r?x?"]
for trial in range(300):
    rec = rng.random() < 0.6
    hid = rng.random() < 0.3
    root = rng.choice([None, None, "d", "e", "nope"])
    pat = tryPattern(0 if root is None else 1)
    try:
        got = glob.glob(pat, recursive=rec, include_hidden=hid, root_dir=root)
        print(repr(pat), rec, hid, root, show(got))
    except Exception as e:
        print(repr(pat), rec, hid, root, type(e).__name__)
    got2 = list(glob.iglob(pat, recursive=rec, include_hidden=hid, root_dir=root))
    assert sorted(got2) == sorted(got)

print("-- Path.glob")
top = pathlib.Path(".")
for trial in range(300):
    where = rng.choice(["", "d", "e", "d/e"])
    pat = tryPattern(len(where.split("/")) if where else 0)
    p = top / where if where else top
    try:
        print(repr(pat), repr(where), show(str(x) for x in p.glob(pat)))
    except Exception as e:
        print(repr(pat), repr(where), type(e).__name__, e)
    if rng.random() < 0.3 and ".." not in pat:
        try:
            print("  rglob", show(str(x) for x in p.rglob(pat)))
        except Exception as e:
            print("  rglob", type(e).__name__, e)
for pat in ["*", "**", "**/*.py", "d/**", "*/", "**/", "d/e/../*", "./*", "d//x.py"]:
    print("full", repr(pat), show(x.relative_to(pathlib.Path(work)).as_posix() for x in pathlib.Path(work).glob(pat)))
if os.environ.get("GLOBBASE"):
    # The order found in, where both list one folder the same way.
    print("order")
    for pat in ["**", "**/*.py", "*/**", "**/", "*/*", "d/**/*", "**/e/*", "*/**/*.py", "**/.*", "**/**"]:
        for rec in (False, True):
            print(repr(pat), rec, [x.replace("\\", "/") for x in glob.glob(pat, recursive=rec, include_hidden=not rec)])
        print("  path", [x.relative_to(top).as_posix() if x != top else "." for x in top.glob(pat)])
        print("  rglob", [x.as_posix() for x in pathlib.Path("d").rglob(pat.replace("**/", ""))])
print("match")
for trial in range(150):
    pat = "/".join(rng.choice(["*", "**", "a", "d", "*.py", "?", "[de]"]) for _ in range(rng.randint(1, 3)))
    path = "/".join(rng.choice(["a", "d", "e", "x.py", "ab"]) for _ in range(rng.randint(1, 4)))
    pp = pathlib.PurePosixPath(path)
    print(repr(pat), repr(path), pp.full_match(pat), pp.match(pat) if "**" not in pat else "-")
os.chdir(start)
for d, dirs, names in os.walk(work, topdown=False):
    for n in names:
        os.remove(os.path.join(d, n))
    os.rmdir(d)
