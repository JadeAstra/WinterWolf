# pathlib's concrete paths, checked against CPython: what touches the disk, in a folder work.tmp
# of its own (removed at the end), every path printed relative to it with /, so that the output
# is the same on every system. mkdir, touch, the reads and writes, iterdir, glob, rglob, walk,
# the tests of a path's kind, stat, rename and replace, unlink, rmdir, copy, copy_into, move,
# move_into, samefile, resolve and absolute, info, subclasses of Path, and the errors of each.
import os
from pathlib import Path, PurePath, PurePosixPath, PureWindowsPath

def attempt(f):
    try:
        r = f()
        if isinstance(r, PurePath):
            return "path " + r.as_posix()
        return r
    except OSError as e:
        f1 = e.filename.replace(os.sep, "/") if isinstance(e.filename, str) else e.filename
        f2 = e.filename2.replace(os.sep, "/") if isinstance(e.filename2, str) else e.filename2
        return ("%s: %s %s %r %r" % (type(e).__name__, e.errno, e.strerror, f1, f2)).replace(os.getcwd() + os.sep, "").replace(os.getcwd().replace(os.sep, "/") + "/", "")
    except Exception as e:
        return (type(e).__name__ + ": " + str(e)).replace("PosixPath", "Path").replace("WindowsPath", "Path")

def rel(paths):
    return sorted(p.as_posix() for p in paths)

def tree(top="."):
    out = []
    for p in sorted(Path(top).rglob("*"), key=lambda q: q.as_posix()):
        out.append(p.as_posix() + ("/" if p.is_dir() else "=%d" % p.stat().st_size))
    return out

def remove_tree(top):
    for p in sorted(Path(top).rglob("*"), key=lambda q: -len(q.parts)):
        if p.is_dir():
            p.rmdir()
        else:
            p.unlink()
    Path(top).rmdir()

if os.path.exists("work.tmp"):
    remove_tree("work.tmp")
start = os.getcwd()
Path("work.tmp").mkdir()
os.chdir("work.tmp")
here = Path(".")
cwd = Path.cwd()

print("-- mkdir, touch")
print(attempt(lambda: Path("d1").mkdir()), attempt(lambda: Path("d1").mkdir()), attempt(lambda: Path("d1").mkdir(exist_ok=True)))
print(attempt(lambda: Path("d2/x/y").mkdir()), attempt(lambda: Path("d2/x/y").mkdir(parents=True)),
      attempt(lambda: Path("d2/x/y").mkdir(parents=True)), attempt(lambda: Path("d2/x/y").mkdir(parents=True, exist_ok=True)))
print(attempt(lambda: Path("d2/x/y/").mkdir(0o755, True, True)), attempt(lambda: Path("d3//z/./").mkdir(parents=True)))
print(attempt(lambda: Path("f1").touch()), attempt(lambda: Path("f1").touch()), attempt(lambda: Path("f1").touch(exist_ok=False)),
      attempt(lambda: Path("f1").mkdir(exist_ok=True)),
      attempt(lambda: Path("f1/x").touch()), attempt(lambda: Path("nod/x").touch()), attempt(lambda: Path("d1").touch(exist_ok=False)))
print(tree())

print("-- reads and writes")
print(attempt(lambda: Path("t.txt").write_text("one\ntwo\n")), attempt(lambda: Path("t.txt").read_text()),
      attempt(lambda: Path("t.txt").read_bytes()), attempt(lambda: Path("t.txt").write_text("a\nb", newline="\r\n")),
      attempt(lambda: Path("t.txt").read_bytes()), attempt(lambda: repr(Path("t.txt").read_text(newline=""))),
      attempt(lambda: Path("t.txt").read_text()))
print(attempt(lambda: Path("u.txt").write_text("\u00e9t\u00e9", encoding="utf-8")), attempt(lambda: Path("u.txt").read_bytes()),
      attempt(lambda: Path("u.txt").read_text(encoding="latin-1")), attempt(lambda: Path("u.txt").read_text(encoding="ascii")),
      attempt(lambda: Path("u.txt").read_text(encoding="ascii", errors="replace")), attempt(lambda: Path("u.txt").write_text("\u00e9", "ascii")),
      attempt(lambda: Path("u.txt").write_text("\u00e9x", "ascii", "ignore")), attempt(lambda: Path("u.txt").read_text()))
print(attempt(lambda: Path("b.bin").write_bytes(b"\x00\x01\xff")), attempt(lambda: Path("b.bin").read_bytes()),
      attempt(lambda: Path("b.bin").write_bytes(bytearray(b"xy"))), attempt(lambda: Path("b.bin").write_bytes(memoryview(b"xyz"))),
      attempt(lambda: Path("b.bin").read_bytes()), attempt(lambda: Path("b.bin").write_bytes("s")), attempt(lambda: Path("b.bin").write_bytes(3)),
      attempt(lambda: Path("b.bin").write_text(3)), attempt(lambda: Path("b.bin").write_text(b"x")), attempt(lambda: Path("b.bin").read_bytes()))
print(attempt(lambda: Path("nope").read_text()), attempt(lambda: Path("nope").read_bytes()), attempt(lambda: Path("d1").read_text()),
      attempt(lambda: Path("nod/x").write_text("x")), attempt(lambda: Path("d1").write_bytes(b"x")))
with Path("t.txt").open("w") as f:
    f.write("w")
with Path("t.txt").open(mode="a") as f:
    f.write("a")
with Path("t.txt").open("rb") as f:
    print(f.read(), type(f).__name__)
with Path("t.txt").open("r", -1, "utf-8") as f:
    print(f.read(), type(f).__name__, f.name.replace(os.sep, "/"))
print(attempt(lambda: Path("t.txt").open("q")), attempt(lambda: Path("nope").open()))

print("-- kinds, stat")
for name in ["t.txt", "d1", "nope", "f1", "d2/x", "t.txt/x", ".", ""]:
    p = Path(name)
    print(repr(name), p.exists(), p.exists(follow_symlinks=False), p.is_file(), p.is_dir(), p.is_file(follow_symlinks=False),
          p.is_dir(follow_symlinks=False), p.is_symlink(), p.is_junction(), p.is_fifo(), p.is_socket(), p.is_block_device(),
          p.is_char_device(), p.info.exists(), p.info.is_file(), p.info.is_dir(), p.info.is_symlink())
print(Path("t.txt").stat().st_size, Path("b.bin").stat().st_size, Path("t.txt").lstat().st_size, Path("t.txt").stat(follow_symlinks=False).st_size,
      Path("d1").stat().st_size >= 0, attempt(lambda: Path("nope").stat()), attempt(lambda: Path("nope").lstat()), Path("d1").is_mount())
import stat as st
print(st.S_ISDIR(Path("d1").stat().st_mode), st.S_ISREG(Path("t.txt").stat().st_mode), Path("t.txt").samefile("t.txt"),
      Path("t.txt").samefile(Path("./t.txt")), Path("t.txt").samefile("b.bin"), attempt(lambda: Path("t.txt").samefile("nope")),
      attempt(lambda: Path("nope").samefile("t.txt")), attempt(lambda: Path("t.txt").samefile(3)))
info = Path("t.txt").info
print(info.exists(), info.is_file(), Path("t.txt").info is info, Path("t.txt") .info is Path("t.txt").info)

print("-- iterdir")
print(rel(here.iterdir()), rel(Path("d2").iterdir()), rel(Path("d2/x/y").iterdir()), rel(Path("./d2/").iterdir()), rel(cwd.iterdir()) == rel(Path(p.name) for p in here.iterdir()) or "absolute")
print(attempt(lambda: rel(Path("nope").iterdir())), attempt(lambda: rel(Path("t.txt").iterdir())), type(here.iterdir()).__name__)
print(attempt(lambda: Path("nope").iterdir()), attempt(lambda: Path("t.txt").iterdir()))
print(sorted(str(x.relative_to(cwd)).replace(os.sep, "/") for x in cwd.iterdir()))

print("-- glob, rglob")
Path("g/a/b").mkdir(parents=True)
Path("g/.hid").mkdir()
for name in ["g/x.py", "g/Y.PY", "g/a/z.py", "g/a/b/w.py", "g/a/b/v.txt", "g/.hid/h.py", "g/.dot.py", "g/a/n.md"]:
    Path(name).write_text(name)
G = Path("g")
for pat in ["*", "*.py", "*.PY", "**/*.py", "**", "**/", "*/", "a/*", "a/**", "a/**/*.py", "**/b/*", "*/*/*", "?.py", "[xY]*", "[!x]*",
            ".*", "**/.*", "a/../*.py", "a/./b/*", "nope/*", "x.py", "a", "a/", "*/b", "**/**/*.py", "**/a", "a/**/", "**/*.md/"]:
    print(repr(pat), attempt(lambda: rel(G.glob(pat, case_sensitive=False))),
          attempt(lambda: rel(G.glob(pat, case_sensitive=True))))
for pat in ["*.py", "*", "b", "b/*", "*.PY", "", "a/*.py", "**"]:
    print("rglob", repr(pat), attempt(lambda: rel(G.rglob(pat, case_sensitive=True))), attempt(lambda: rel(G.rglob(pat, case_sensitive=False))))
print(rel(here.glob("g/*.py", case_sensitive=True)), rel(Path("g/a").glob("../*.py", case_sensitive=True)), rel(Path("./g/").glob("a/*")), type(G.glob("*")).__name__)
print(rel(x.relative_to(cwd) for x in cwd.glob("g/a/*")), rel(Path("g/x.py").glob("*")), rel(Path("nope").glob("*")))
for bad in [lambda: list(G.glob("/x")), lambda: list(G.glob("")), lambda: list(G.glob(".")),
            lambda: list(G.glob(3)), lambda: list(G.rglob("/x")), lambda: rel(G.glob(PurePosixPath("a/*")))]:
    print(attempt(bad))

print("-- walk")
for top, dirs, files in sorted((t.as_posix(), sorted(d), sorted(f)) for t, d, f in G.walk()):
    print("walk", top, dirs, files)
for top, dirs, files in G.walk(top_down=False):
    print("up", top.as_posix(), sorted(dirs), sorted(files))
for top, dirs, files in G.walk():
    dirs.sort()
    if "a" in dirs:
        dirs.remove("a")
    print("pruned", top.as_posix(), dirs, sorted(files))
for top, dirs, files in here.walk():
    if top.as_posix() == ".":
        print("here", sorted(dirs), sorted(files))
errors = []
print(list(Path("nope").walk()), list(Path("nope").walk(on_error=errors.append)), [type(e).__name__ for e in errors])
print(list(Path("t.txt").walk()), type(G.walk()).__name__)

print("-- rename, replace, unlink, rmdir")
print(attempt(lambda: Path("t.txt").rename("t2.txt")), Path("t.txt").exists(), Path("t2.txt").read_text())
print(attempt(lambda: Path("t2.txt").replace(Path("t3.txt"))), attempt(lambda: Path("t3.txt").replace("b.bin")), Path("b.bin").read_text())
print(attempt(lambda: Path("nope").rename("x")), attempt(lambda: Path("d1").rename("d1b")), attempt(lambda: Path("d1b").replace("d1")),
      attempt(lambda: Path("b.bin").rename(Path("d2/b.bin"))), Path("d2/b.bin").exists())
print(attempt(lambda: Path("d2/b.bin").unlink()), attempt(lambda: Path("d2/b.bin").unlink()), attempt(lambda: Path("d2/b.bin").unlink(missing_ok=True)),
      attempt(lambda: Path("d2/b.bin").unlink(True)), attempt(lambda: Path("nod/x").unlink(missing_ok=True)))
print(attempt(lambda: Path("d2").rmdir()), attempt(lambda: Path("nope").rmdir()), attempt(lambda: Path("u.txt").rmdir()),
      attempt(lambda: Path("d1").rmdir()), Path("d1").exists())
print(tree())

print("-- copy, copy_into, move, move_into")
Path("c").mkdir()
Path("c/s.txt").write_text("source")
print(attempt(lambda: Path("c/s.txt").copy("c/t.txt")), Path("c/t.txt").read_text(), attempt(lambda: Path("c/s.txt").copy(Path("c/t.txt"))),
      attempt(lambda: Path("c/s.txt").copy("c/s.txt")), attempt(lambda: Path("c/s.txt").copy("c/./s.txt")), attempt(lambda: Path("nope").copy("x")))
print(attempt(lambda: Path("c/s.txt").copy("nod/x")), attempt(lambda: Path("c/s.txt").copy("c")), attempt(lambda: Path("c/s.txt").copy_into("d2")),
      attempt(lambda: Path("c/s.txt").copy_into(Path("d2"))), attempt(lambda: Path("c/s.txt").copy_into("nod")),
      attempt(lambda: Path("c/s.txt").copy("c/u.txt", preserve_metadata=True)), abs(Path("c/u.txt").stat().st_mtime - Path("c/s.txt").stat().st_mtime) < 1)
print(attempt(lambda: G.copy("g2")), tree("g2"), attempt(lambda: G.copy("g2")), attempt(lambda: G.copy("g/a/inner")), attempt(lambda: G.copy("g")),
      attempt(lambda: G.copy_into("c")), rel(Path("c/g").rglob("*.py", case_sensitive=True)), attempt(lambda: Path(".").copy_into("c")), attempt(lambda: Path("/").copy_into("c")))
print(attempt(lambda: Path("c/u.txt").move("c/v.txt")), Path("c/u.txt").exists(), attempt(lambda: Path("c/v.txt").move("c/t.txt")), Path("c/t.txt").read_text(),
      attempt(lambda: Path("c/t.txt").move("c/t.txt")), attempt(lambda: Path("nope").move("x")), attempt(lambda: Path("c/t.txt").move_into("d2")),
      attempt(lambda: Path("d2/t.txt").move_into("nod")))
print(attempt(lambda: Path("g2").move("g3")), Path("g2").exists(), attempt(lambda: Path("g3").move_into("c")),
      attempt(lambda: Path("c/g").move("c/g3")), tree("c"))
print(attempt(lambda: Path("").copy("x")), attempt(lambda: Path("").move_into("c")), attempt(lambda: Path("c/s.txt").copy(3)))

print("-- resolve, absolute, cwd")
print(Path("c/s.txt").resolve() == cwd.resolve() / "c" / "s.txt", Path("c/../c/./s.txt").resolve().relative_to(cwd.resolve()).as_posix(),
      Path("nope/x").resolve().relative_to(cwd.resolve()).as_posix(), Path(".").resolve() == cwd.resolve(), Path("").resolve() == cwd.resolve(),
      attempt(lambda: Path("nope").resolve(strict=True).name), Path("c/s.txt").resolve(strict=True).name, Path("x/../..").resolve() == cwd.resolve().parent)
print(Path("a/b").absolute().relative_to(cwd).as_posix(), Path("a/..").absolute().relative_to(cwd).as_posix(), Path(".").absolute() == cwd,
      Path("").absolute() == cwd, cwd.absolute() is cwd or cwd.absolute() == cwd, cwd.is_absolute(), Path.cwd() == cwd, type(Path.cwd()) is type(Path("x")),
      Path("x").absolute().is_absolute())
print(Path("x").expanduser() == Path("x"), Path("~").expanduser() == Path.home(), Path("~/x").expanduser() == Path.home() / "x", Path.home().is_absolute(),
      Path("a/~").expanduser() == Path("a/~"))
u = (cwd / "c" / "s.txt").as_uri()
print(u.startswith("file:///"), u.endswith("/c/s.txt"), Path.from_uri(u) == cwd / "c" / "s.txt", attempt(lambda: Path("c").as_uri()),
      attempt(lambda: Path.from_uri("http://x/a")), attempt(lambda: Path.from_uri("file:a")), attempt(lambda: Path.from_uri("a")))
print(os.fspath(Path("c/s.txt")) == os.path.join("c", "s.txt"), str(Path("c/s.txt")) == os.path.join("c", "s.txt"), open(Path("c/s.txt")).read())

print("-- subclasses")
class Mine(type(Path())):
    pass
class Seg(Path):
    def __init__(self, *args, tag=None):
        super().__init__(*args)
        self.tag = tag
    def with_segments(self, *args):
        return type(self)(*args, tag=self.tag)
m = Mine("c")
print(type(m).__name__, [type(x).__name__ for x in m.iterdir()], [type(x).__name__ for x in m.glob("*")], type(m / "x").__name__,
      type(m.parent).__name__, type(m.absolute()).__name__, type(m.resolve()).__name__, type(Mine.cwd()).__name__)
s = Seg("c", tag="t")
print(type(s).__name__, s.tag, (s / "x").tag, s.parent.tag, [x.tag for x in s.iterdir()], [x.tag for x in s.glob("*.txt")],
      [t.tag for t, d, f in s.walk()], s.absolute().tag, s.with_name("z").tag, s.relative_to("c").tag)
print(isinstance(Path("x"), PurePath), isinstance(Path("x"), (PurePosixPath, PureWindowsPath)), Path("x") == PurePath("x"),
      type(Path("x")).__name__ in ("PosixPath", "WindowsPath"))

os.chdir(start)
remove_tree("work.tmp")
print(Path("work.tmp").exists(), "done")
