# os.walk, makedirs, removedirs and renames, and the errors of paths that run into a file, as
# CPython 3.14 on Linux has them. Everything happens in a folder the program makes under the
# system's temporary folder and removes at the end; what is printed names paths relative to it,
# with "/" between names, so that it is the same wherever it runs.
import os
import stat
import io
from pathlib import Path

base = os.environ.get("TEMP") or os.environ.get("TMP") or os.environ.get("TMPDIR") or "/tmp"
work = os.path.join(base, "snippy-os6-%d" % os.getpid())
start = os.getcwd()
os.mkdir(work)
os.chdir(work)


def slashed(x):
    if isinstance(x, bytes):
        return x.replace(os.sep.encode(), b"/")
    return x.replace(os.sep, "/")


def message(e):
    # str(e), its file names with "/" between names (repr doubles a backslash).
    return str(e).replace("\\\\", "/")


def write(name, text="x"):
    with open(name, "w") as f:
        f.write(text)


def trying(label, f):
    try:
        r = f()
        print(label, "ok", r if not isinstance(r, (str, bytes)) else slashed(r))
    except OSError as e:
        print(label, type(e).__name__, e.errno, e.strerror, slashed(e.filename) if e.filename else e.filename,
              slashed(e.filename2) if e.filename2 else e.filename2, "|", message(e))
    except (TypeError, ValueError, OverflowError) as e:
        print(label, type(e).__name__, "|", e)


def tree(top):
    # Every path below top, sorted, "/" after directories.
    out = []
    for root, dirs, files in os.walk(top):
        for d in dirs:
            out.append(slashed(os.path.join(root, d)) + "/")
        for f in files:
            out.append(slashed(os.path.join(root, f)))
    return sorted(out)


# ---- walk ----

print("-- walk top down")
os.makedirs(os.path.join("t", "b", "b2", "b3"))
os.makedirs(os.path.join("t", "a", "a1"))
os.makedirs(os.path.join("t", "c"))
os.makedirs(os.path.join("t", "d", "d1"))
for name in ["t/f1", "t/f2", "t/a/fa", "t/a/a1/fa1", "t/b/b2/fb2", "t/c/fc", "t/d/d1/fd1"]:
    write(name.replace("/", os.sep))
for root, dirs, files in os.walk("t"):
    dirs.sort()
    print(slashed(root), dirs, sorted(files))
print("reversed")
for root, dirs, files in os.walk("t"):
    dirs.sort(reverse=True)
    print(slashed(root), dirs, sorted(files))
print("pruned")
for root, dirs, files in os.walk("t"):
    dirs.sort()
    if "b" in dirs:
        dirs.remove("b")
    if "a1" in dirs:
        del dirs[:]
    print(slashed(root), dirs, sorted(files))
print("replaced")
for root, dirs, files in os.walk("t"):
    if slashed(root) == "t":
        dirs[:] = ["d", "c"]
    print(slashed(root), sorted(dirs), sorted(files))

print("-- walk, what the caller adds")
errors = []
for root, dirs, files in os.walk("t", onerror=errors.append):
    if slashed(root) == "t":
        dirs[:] = ["c", "f1", "nope", "new"]
        os.mkdir(os.path.join("t", "new"))
        write(os.path.join("t", "new", "fnew"))
    print(slashed(root), sorted(dirs), sorted(files))
for e in errors:
    print(type(e).__name__, e.errno, slashed(e.filename), message(e))
os.remove(os.path.join("t", "new", "fnew"))
os.rmdir(os.path.join("t", "new"))

print("-- walk, a directory gone before it is reached")
errors = []
for root, dirs, files in os.walk("t", onerror=errors.append):
    dirs.sort()
    if slashed(root) == "t":
        os.rename(os.path.join("t", "c"), os.path.join("t", "c-moved"))
    print(slashed(root), dirs, sorted(files))
print([(type(e).__name__, slashed(e.filename)) for e in errors])
os.rename(os.path.join("t", "c-moved"), os.path.join("t", "c"))

print("-- walk bottom up")
# One directory below another: the order is fixed whatever order the system lists them in.
os.makedirs(os.path.join("u", "v", "w", "x"))
write(os.path.join("u", "v", "fv"))
write(os.path.join("u", "v", "w", "x", "fx"))
for root, dirs, files in os.walk("u", topdown=False):
    print(slashed(root), dirs, files)
for root, dirs, files in os.walk("u", False):
    dirs.clear()   # changes nothing bottom up
    print(slashed(root), files)
# Wider: each directory after everything below it, and what is below it given together.
got = [(slashed(r), sorted(d), sorted(f)) for r, d, f in os.walk("t", topdown=False)]
print(sorted(got))
roots = [g[0] for g in got]
print(all(roots.index(r) > roots.index(s) for r in roots for s in roots if s.startswith(r + "/")))
print(roots[-1])
below = {}
for i, r in enumerate(roots):
    under = [s for s in roots if s.startswith(r + "/")]
    below[r] = sorted(roots[i - len(under):i]) == sorted(under)
print(sorted(below.items()))

print("-- walk, kinds of top")
print([(slashed(r), d, f) for r, d, f in os.walk("u/")])
print([(slashed(r), d, f) for r, d, f in os.walk("u/", topdown=False)])
print([(slashed(r), d, f) for r, d, f in os.walk(b"u")])
print([(slashed(r), d, f) for r, d, f in os.walk(b"u", topdown=False)])


class P:
    def __init__(self, v):
        self.v = v

    def __fspath__(self):
        return self.v

    def __repr__(self):
        return "P(%r)" % (self.v,)


print([(slashed(r), d, f) for r, d, f in os.walk(P("u"))])
print([(slashed(r), d, f) for r, d, f in os.walk(Path("u"))][0])
print([(slashed(r), d, f) for r, d, f in os.walk(os.path.join("u", "v", "w", "x"))])
print([(slashed(r), d, f) for r, d, f in os.walk("u", followlinks=True)] == [(slashed(r), d, f) for r, d, f in os.walk("u")])
print(list(os.walk("nope")), list(os.walk("t/f1")), list(os.walk("")), list(os.walk("nope", topdown=False)))
g = os.walk(3)
print(type(g).__name__)
trying("walk 3", lambda: next(g))
trying("walk None", lambda: next(os.walk(None)))
trying("walk no top", lambda: os.walk())
trying("walk bad keyword", lambda: os.walk(".", bad=1))
print(type(os.walk(".", "x", None, False)).__name__, type(os.walk(top=".", topdown=False)).__name__)

print("-- walk errors")
errors = []
print(list(os.walk("nope", onerror=errors.append)), list(os.walk("t/f1", onerror=errors.append)), list(os.walk("", onerror=errors.append)))
print(list(os.walk(b"nope", onerror=errors.append)), list(os.walk("nope", False, errors.append)))
for e in errors:
    print(type(e).__name__, e.errno, e.strerror, slashed(e.filename), "|", message(e))


def raising(e):
    raise e


g = os.walk("nope", onerror=raising)
trying("raised", lambda: next(g))
try:
    next(g)
except StopIteration:
    print("finished after raising")
g = os.walk("u", onerror=raising)
print(slashed(next(g)[0]))
os.rename(os.path.join("u", "v"), os.path.join("u", "v2"))
trying("gone", lambda: next(g))
os.rename(os.path.join("u", "v2"), os.path.join("u", "v"))
calls = []
print(sorted(slashed(r) for r, d, f in os.walk("t", onerror=lambda e: calls.append(1)) if d.append("zz") is None), len(calls))
try:
    for r, d, f in os.walk("nope", onerror=lambda e: 1 / 0):
        pass
except ZeroDivisionError as e:
    print("ZeroDivisionError", e)
try:
    for r, d, f in os.walk("t"):
        d[:] = [3]
except TypeError as e:
    print("TypeError", e)

# Links: where the system lets the program make them, what is printed is checked here against
# what CPython gives; elsewhere the same lines are printed.
print("-- walk and links")
try:
    os.symlink(os.path.join("..", "u"), os.path.join("t", "lnk"), target_is_directory=True)
    links = True
except OSError:
    links = False
if links:
    plain = [(slashed(r), sorted(d), sorted(f)) for r, d, f in os.walk("t")]
    followed = [(slashed(r), sorted(d), sorted(f)) for r, d, f in os.walk("t", followlinks=True)]
    up = [slashed(r) for r, d, f in os.walk("t", topdown=False)]
    upf = [slashed(r) for r, d, f in os.walk("t", topdown=False, followlinks=True)]
    print(any("lnk" in x[1] for x in plain), not any(x[0].startswith("t/lnk") for x in plain))
    print(sorted(x[0] for x in followed if x[0].startswith("t/lnk")))
    print("t/lnk" not in up, sorted(r for r in upf if r.startswith("t/lnk")))
    os.remove(os.path.join("t", "lnk"))
else:
    print(True, True)
    print(['t/lnk', 't/lnk/v', 't/lnk/v/w', 't/lnk/v/w/x'])
    print(True, ['t/lnk', 't/lnk/v', 't/lnk/v/w', 't/lnk/v/w/x'])

# ---- makedirs ----

print("-- makedirs")
os.makedirs(os.path.join("m", "a", "b"))
print(tree("m"))
trying("again", lambda: os.makedirs(os.path.join("m", "a", "b")))
trying("exist_ok", lambda: os.makedirs(os.path.join("m", "a", "b"), exist_ok=True))
trying("exist_ok positional", lambda: os.makedirs(os.path.join("m", "a"), 0o777, True))
trying("exist_ok 1", lambda: os.makedirs("m", exist_ok=1))
write(os.path.join("m", "file"))
trying("file there", lambda: os.makedirs(os.path.join("m", "file")))
trying("file there, exist_ok", lambda: os.makedirs(os.path.join("m", "file"), exist_ok=True))
trying("under a file", lambda: os.makedirs(os.path.join("m", "file", "x", "y")))
trying("under a file, exist_ok", lambda: os.makedirs(os.path.join("m", "file", "x"), exist_ok=True))
trying("trailing", lambda: os.makedirs("m/c/d/"))
trying("dot", lambda: os.makedirs("m/e/."))
trying("dot there", lambda: os.makedirs("m/e/."))
trying("dot there, exist_ok", lambda: os.makedirs("m/e/.", exist_ok=True))
trying("dots", lambda: os.makedirs("m/f/./g/../h"))
trying("dotdot", lambda: os.makedirs("m/i/.."))
trying("empty", lambda: os.makedirs(""))
trying("empty, exist_ok", lambda: os.makedirs("", exist_ok=True))
trying("dot alone", lambda: os.makedirs("."))
trying("dot alone, exist_ok", lambda: os.makedirs(".", exist_ok=True))
trying("bytes", lambda: os.makedirs(b"m/j/k"))
trying("pathlike", lambda: os.makedirs(P("m/l/m")))
trying("path", lambda: os.makedirs(Path("m") / "n" / "o"))
trying("path under a file", lambda: os.makedirs(Path("m/file/z")))
trying("keywords", lambda: os.makedirs(name="m/p", mode=0o755, exist_ok=False))
trying("mode", lambda: os.makedirs("m/q/r", 0o700))
print(stat.S_ISDIR(os.stat("m/q/r").st_mode), oct(stat.S_IMODE(os.stat("m/q/r").st_mode) & 0o700), oct(stat.S_IMODE(os.stat("m/q").st_mode) & 0o700))
trying("mode -1", lambda: os.makedirs("m/s", mode=-1))
trying("mode str", lambda: os.makedirs("m/t", "x"))
trying("mode float", lambda: os.makedirs("m/t", 1.5))
trying("mode big", lambda: os.makedirs("m/t", 2 ** 70))
trying("int", lambda: os.makedirs(3))
trying("None", lambda: os.makedirs(None))
trying("no name", lambda: os.makedirs())
trying("bad keyword", lambda: os.makedirs("m/u", bad=1))
trying("nul", lambda: os.makedirs("m/v\0w"))
print(tree("m"))
trying("mkdir mode str", lambda: os.mkdir("m/t", "x"))
trying("mkdir three", lambda: os.mkdir("m/t", 0o700, None))
trying("mkdir dir_fd", lambda: os.mkdir("m/t", 0o700, dir_fd=None))
trying("mkdir trailing", lambda: os.mkdir("m/w/"))
trying("mkdir dot", lambda: os.mkdir("m/w/./"))
print(os.path.isdir("m/t"), os.path.isdir("m/w"))

# ---- removedirs ----

print("-- removedirs")
os.makedirs("r/a/b/c")
write("r/a/keep")
trying("stops at a", lambda: os.removedirs("r/a/b/c"))
print(tree("r"))
os.makedirs("r/a/b/c")
trying("trailing", lambda: os.removedirs("r/a/b/c/"))
print(tree("r"))
os.remove("r/a/keep")
os.makedirs("r/x/y")
trying("all of it", lambda: os.removedirs(os.path.join("r", "x", "y")))
print(os.path.exists("r"), sorted(os.listdir()))
os.makedirs("r/a/b")
write("r/a/b/f")
trying("not empty", lambda: os.removedirs("r/a/b"))
trying("a file", lambda: os.removedirs("r/a/b/f"))
trying("missing", lambda: os.removedirs("r/a/nope"))
trying("under a file", lambda: os.removedirs("r/a/b/f/g"))
trying("empty", lambda: os.removedirs(""))
trying("None", lambda: os.removedirs(None))
trying("no name", lambda: os.removedirs())
os.remove("r/a/b/f")
trying("bytes", lambda: os.removedirs(b"r/a/b"))
print(os.path.exists("r"))
os.makedirs("r/a/b")
trying("path", lambda: os.removedirs(Path("r/a/b")))
os.makedirs("r/a/b")
trying("keyword", lambda: os.removedirs(name="r/a/b"))
os.makedirs("r/./a/b")
trying("dot", lambda: os.removedirs("r/./a/b"))
print(tree("r"), os.path.exists("r"))
trying("r", lambda: os.removedirs("r"))
print(os.path.exists("r"))

# ---- renames ----

print("-- renames")
write("one", "1")
trying("into new folders", lambda: os.renames("one", "n1/n2/one"))
print(tree("n1"))
trying("back, pruning", lambda: os.renames("n1/n2/one", "one"))
print(os.path.exists("n1"), os.path.exists("one"))
os.makedirs("o1/o2")
write("o1/stay")
os.renames("one", "o1/o2/one")
trying("pruning stops", lambda: os.renames("o1/o2/one", "p1/one"))
print(tree("o1"), tree("p1"))
trying("a directory", lambda: os.renames("p1", "q1/q2/p1"))
print(tree("q1"), os.path.exists("p1"))
trying("missing", lambda: os.renames("nope", "s1/s2/x"))
print(tree("s1"))
os.removedirs("s1/s2")
trying("onto a directory", lambda: os.renames("o1/stay", "q1"))
trying("under a file", lambda: os.renames("o1/stay", "o1/stay/x"))
trying("into a file's folder", lambda: os.renames("o1/stay", "q1/q2/p1/one/x"))
trying("bytes", lambda: os.renames(b"o1/stay", b"t1/stay"))
trying("paths", lambda: os.renames(Path("t1/stay"), Path("t2/t3/stay")))
trying("keywords", lambda: os.renames(old="t2/t3/stay", new="stay"))
trying("missing new", lambda: os.renames("stay"))
trying("None old", lambda: os.renames(None, "x"))
trying("None new", lambda: os.renames("stay", None))
trying("trailing", lambda: os.renames("stay", "u1/"))
trying("same", lambda: os.renames("stay", "stay"))
print(tree("."))
for d in ["o1", "q1/q2/p1", "q1/q2", "q1"]:
    if os.path.isdir(d) and not os.listdir(d):
        os.rmdir(d)
for f in ["q1/q2/p1/one", "stay"]:
    if os.path.exists(f):
        os.remove(f)
os.removedirs("q1/q2/p1")
print(sorted(os.listdir()))

# ---- What runs into a file, and other errors as Linux gives them ----

print("-- a path under a file")
write("f")
os.makedirs("d/e")
write("d/e/h")
os.mkdir("emp")
for name, f in [("mkdir", lambda: os.mkdir("f/x")), ("stat", lambda: os.stat("f/x")), ("lstat", lambda: os.lstat("f/x")),
                ("utime", lambda: os.utime("f/x")), ("chmod", lambda: os.chmod("f/x", 0o644)), ("listdir", lambda: os.listdir("f/x")),
                ("listdir file", lambda: os.listdir("f")), ("scandir", lambda: os.scandir("f/x")), ("scandir file", lambda: os.scandir("f")),
                ("chdir", lambda: os.chdir("f/x")), ("chdir file", lambda: os.chdir("f")), ("remove", lambda: os.remove("f/x")),
                ("rmdir", lambda: os.rmdir("f/x")), ("rmdir file", lambda: os.rmdir("f")), ("truncate", lambda: os.truncate("f/x", 0)),
                ("access", lambda: os.access("f/x", os.F_OK)), ("deep", lambda: os.stat("d/e/h/i/j")), ("missing", lambda: os.stat("q/x")),
                ("mkdir missing", lambda: os.mkdir("q/x")), ("dot", lambda: os.stat("f/.")), ("dotdot", lambda: os.stat("f/..")),
                ("trailing", lambda: os.stat("f/")), ("trailing dir", lambda: os.stat("d/") is not None),
                ("trailing missing", lambda: os.stat("nope/")), ("missing then dotdot", lambda: os.stat("nope/../f")),
                ("open", lambda: open("f/x")), ("open w", lambda: open("f/x", "w")), ("open trailing", lambda: open("f/")),
                ("open trailing w", lambda: open("f/", "w")), ("open new trailing w", lambda: open("new/", "w")),
                ("open dir w", lambda: open("d", "w")), ("open missing w", lambda: open("nope/x", "w")),
                ("open deep", lambda: open("d/e/h/z")), ("open bytes", lambda: open(b"f/x", "rb")), ("open path", lambda: open(Path("f/x"))),
                ("stat bytes", lambda: os.stat(b"f/x")), ("stat path", lambda: os.stat(Path("f/x"))),
                ("pathlib stat", lambda: Path("f/x").stat()), ("pathlib mkdir", lambda: Path("f/x").mkdir()),
                ("pathlib iterdir", lambda: list(Path("f").iterdir()))]:
    trying(name, f)
print(os.path.exists("f/x"), os.path.isdir("f/x"), os.path.isfile("f/"), os.path.exists("f/."), os.path.lexists("f/x"))

print("-- empty paths")
for name, f in [("stat", lambda: os.stat("")), ("lstat", lambda: os.lstat("")), ("listdir", lambda: os.listdir("")),
                ("mkdir", lambda: os.mkdir("")), ("rmdir", lambda: os.rmdir("")), ("remove", lambda: os.remove("")),
                ("rename src", lambda: os.rename("", "x")), ("rename dst", lambda: os.rename("f", "")), ("utime", lambda: os.utime("")),
                ("chdir", lambda: os.chdir("")), ("scandir", lambda: os.scandir("")), ("access", lambda: os.access("", os.F_OK)),
                ("chmod", lambda: os.chmod("", 0o644)), ("open", lambda: open(""))]:
    trying(name, f)

print("-- rmdir")
trying("dot", lambda: os.rmdir("."))
trying("emp/.", lambda: os.rmdir("emp/."))
trying("dotdot", lambda: os.rmdir("d/e/.."))
trying("emp/e/..", lambda: os.rmdir("emp/../emp"))
trying("trailing file", lambda: os.rmdir("f/"))
trying("remove trailing file", lambda: os.remove("f/"))
trying("remove dir", lambda: os.remove("d"))
trying("rmdir full", lambda: os.rmdir("d"))
trying("emp/", lambda: os.rmdir("emp/"))
os.mkdir("emp")

print("-- rename")
write("g")
for name, f in [("missing src, dst under a file", lambda: os.rename("nope", "f/x")),
                ("src under a file", lambda: os.rename("f/x", "nope/y")),
                ("dir to under a file", lambda: os.rename("d", "f/x")),
                ("into itself, a file there", lambda: os.rename("d", "d/e/h")),
                ("into itself, under a file", lambda: os.rename("d", "d/e/h/z")),
                ("into itself", lambda: os.rename("d", "d/e")),
                ("into itself, new", lambda: os.replace("d", "d/z")),
                ("into itself, missing", lambda: os.rename("d", "d/z/w")),
                ("into itself, trailing", lambda: os.replace("d", "d/e/")),
                ("into itself, src trailing", lambda: os.replace("d/", "d/./e/q")),
                ("into itself, dotdot", lambda: os.rename("d", "d/../d/e2")),
                ("dir onto file", lambda: os.rename("d", "f")),
                ("file onto dir", lambda: os.rename("f", "d")),
                ("file onto empty dir", lambda: os.rename("f", "emp")),
                ("dir onto full dir", lambda: os.rename("emp", "d")),
                ("onto its parent", lambda: os.replace("d/e", "d")),
                ("missing, deep", lambda: os.rename("nope", "d/e/h/z")),
                ("src's folder missing", lambda: os.rename("nope/x", "f/y")),
                ("dst's folder missing", lambda: os.rename("d", "nope/x")),
                ("file to trailing", lambda: os.rename("f", "nope/")),
                ("missing to trailing", lambda: os.rename("nope", "q/")),
                ("dir onto file trailing", lambda: os.rename("emp", "f/")),
                ("file trailing", lambda: os.rename("f/", "g")),
                ("file onto file trailing", lambda: os.replace("f", "g/")),
                ("same file", lambda: os.rename("f", "f")),
                ("same dir", lambda: os.replace("d", "d")),
                ("same dir, other spelling", lambda: os.replace("d", "d/../d")),
                ("dirs with trailing", lambda: os.rename("emp/", "emp2/")),
                ("back", lambda: os.rename("emp2", "emp/")),
                ("dir onto empty dir", lambda: os.rename("emp", "d/e2")),
                ("file onto file", lambda: os.rename("g", "f"))]:
    trying(name, f)
print(tree("."))

print("-- open and Path")
write("pf", "text")
with open(Path("pf")) as fh:
    print(repr(fh.name), repr(fh.buffer.name), repr(fh.buffer.raw.name), fh.read())
with open(Path("pf"), "rb") as fh:
    print(repr(fh.name), repr(fh))
with open(Path("pf"), "rb", buffering=0) as fh:
    print(repr(fh.name), repr(fh))
with open(Path("pf"), encoding="utf-8") as fh:
    print(repr(fh))
with open(P("pf")) as fh:
    print(repr(fh.name))
with open(P(b"pf"), "rb") as fh:
    print(repr(fh.name))
with io.open(Path("pf")) as fh:
    print(repr(fh.name))
with io.FileIO(Path("pf")) as fh:
    print(fh.name == Path("pf"), isinstance(fh.name, Path))
with open(b"pf") as fh:
    print(repr(fh.name))

# ---- Cleaning up ----

print("-- cleaning up")


def remove_tree(top):
    for root, dirs, files in os.walk(top, topdown=False):
        for f in files:
            os.remove(os.path.join(root, f))
        for d in dirs:
            os.rmdir(os.path.join(root, d))
    os.rmdir(top)


os.chdir(start)
remove_tree(work)
print(os.path.exists(work))
