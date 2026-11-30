# pathlib (the Snippy plan, part 5.3, step 6): the same output as CPython 3.14's on Linux, on every
# system. Pure paths are tested as PurePosixPath and PureWindowsPath both; what touches the disk
# works in a directory of its own and prints its paths relative to it, with /.
import os
import pathlib
from pathlib import PurePath, PurePosixPath, PureWindowsPath, Path, UnsupportedOperation

print("-- pure paths")
P, W = PurePosixPath, PureWindowsPath
for cls in (P, W):
    for args in [(), ("",), (".",), ("a",), ("/a/b/",), ("a", "b", "c"), ("a", "/b", "c"), ("a//b/./c/..",), ("//a/b",), ("///a",),
                 ("c:\\x\\y",), ("c:x",), ("\\\\server\\share\\x",), ("//server/share",), ("x/c:y",), ("a.tar.gz",), (".bashrc",), ("a/b.",)]:
        p = cls(*args)
        print(cls.__name__, args, repr(p), str(p), p.parts, repr(p.drive), repr(p.root), repr(p.anchor), repr(p.name), repr(p.stem),
              repr(p.suffix), p.suffixes, str(p.parent), p.is_absolute(), p.as_posix())
p = P("/usr/lib/python3/os.py")
print(list(p.parents), [str(x) for x in p.parents[1:3]], str(p.parents[-1]), len(p.parents), repr(p.parents))
try:
    p.parents[4]
except IndexError as e:
    print("IndexError:", e)
print(P("a") / "b" / P("c"), "x" / P("y"), P("a").joinpath("b", "c"), P("/a") / "/b", W("c:/a") / "d:b", W("c:/a") / "c:b")
print(P("a/b.txt").with_name("c.py"), P("a/b.txt").with_stem("z"), P("a/b.txt").with_suffix(".md"), P("a/b.txt").with_suffix(""), W("c:/a/b").with_name("x"))
for bad in [lambda: P("a").with_name(""), lambda: P("a").with_name("x/y"), lambda: P("/").with_name("x"), lambda: P("a").with_suffix("md"),
            lambda: P("a.b").with_stem(""), lambda: P("").with_suffix(".x"), lambda: W("a").with_name("x\\y")]:
    try:
        print(bad())
    except ValueError as e:
        print("ValueError:", e)
print(P("/a/b/c").relative_to("/a"), P("/a/b/c").relative_to(P("/a/b/c")), P("/a/b").relative_to("/a/c", walk_up=True), P("a/b").relative_to("a/x/y", walk_up=True))
for bad in [lambda: P("/a/b").relative_to("/c"), lambda: P("/a").relative_to("b", walk_up=True), lambda: P("/a/b").relative_to("/a/../c", walk_up=True)]:
    try:
        print(bad())
    except ValueError as e:
        print("ValueError:", e)
print(P("/a/b").is_relative_to("/a"), P("/a/b").is_relative_to("/c"), W("C:/A/b").is_relative_to("c:/a"))
print(P("a") == P("a"), P("a") == P("b"), P("a") == W("a"), W("A/b") == W("a\\B"), P("A") == P("a"), P("a") == "a", P("a/b") < P("a/c"), P("a/b") < P("a/b/c"),
      sorted([P("b"), P("a/c"), P("a")]), hash(W("A")) == hash(W("a")))
try:
    P("a") < W("a")
except TypeError as e:
    print("TypeError:", e)
print(P("/a/b/c.py").match("*.py"), P("/a/b/c.py").match("b/*.py"), P("/a/b/c.py").match("/b/*.py"), P("/a/b/c.py").match("/*/*/*.py"), W("C:/a/B.PY").match("*.py"),
      P("a/B.PY").match("*.py"), P("a/B.PY").match("*.py", case_sensitive=False))
print(P("a/b/c.py").full_match("**/*.py"), P("a/b/c.py").full_match("*.py"), P("a/b/c.py").full_match("a/**"), P("a").full_match("**"), W("C:\\a\\b.txt").full_match("c:/A/*.TXT"))
try:
    P("a").match("")
except ValueError as e:
    print("ValueError:", e)
print(str(P("a", P("b"))), os.fspath(P("x/y")), bytes(P("x")), P("a", W("b\\c")))
for bad in [lambda: P("a", 3), lambda: P(b"x"), lambda: P("a") / 3]:
    try:
        print(bad())
    except (TypeError, ValueError) as e:
        print(type(e).__name__ + ":", e)
print(isinstance(P("a"), os.PathLike), isinstance(PurePath("a"), (P, W)), issubclass(pathlib.PosixPath, P), issubclass(pathlib.WindowsPath, W))
print(P.parser.__name__, W.parser.__name__, sorted(pathlib.__all__), issubclass(UnsupportedOperation, NotImplementedError))

class Mine(PurePosixPath):
    def with_segments(self, *args):
        return Mine(*args)
m = Mine("a/b")
print(type(m.parent).__name__, type(m / "c").__name__, type(m.with_name("z")).__name__, [type(x).__name__ for x in m.parents])

print("-- paths on the disk")
base = os.environ.get("TEMP") or os.environ.get("TMP") or os.environ.get("TMPDIR") or "/tmp"
work = Path(base, "snippy-pathlib-%d" % os.getpid())
start = Path.cwd()
work.mkdir()
os.chdir(work)
here = Path(".")
print(type(here).__name__ in ("PosixPath", "WindowsPath"), Path.cwd() == work, here.absolute() == work, Path("x").absolute() == work / "x")

def rel(paths):
    return sorted(p.as_posix() for p in paths)

print(Path("a.txt").write_text("hello"), Path("a.txt").read_text(), Path("b.bin").write_bytes(b"\x00\x01"), Path("b.bin").read_bytes())
Path("sub/deep").mkdir(parents=True)
Path("sub/deep").mkdir(parents=True, exist_ok=True)
Path("sub/x.py").touch()
Path("sub/deep/y.py").write_text("")
Path("sub/.h.py").write_text("")
for bad in [lambda: Path("sub").mkdir(), lambda: Path("q/r").mkdir(), lambda: Path("a.txt").mkdir(exist_ok=True), lambda: Path("nope").read_text(),
            lambda: Path("nope").unlink(), lambda: Path("sub").rmdir(), lambda: Path("a.txt").write_text(3), lambda: Path("a.txt").write_bytes("s"),
            lambda: Path("sub").touch(exist_ok=False)]:
    try:
        print(bad())
    except OSError as e:
        print(type(e).__name__ + ":", e.errno, e.strerror, repr(e.filename.replace(os.sep, "/")))
    except TypeError as e:
        print(type(e).__name__ + ":", e)
Path("nope").unlink(missing_ok=True)
print(Path("a.txt").exists(), Path("nope").exists(), Path("sub").is_dir(), Path("sub").is_file(), Path("a.txt").is_file(), Path("a.txt").is_dir(follow_symlinks=False),
      Path("a.txt").is_symlink(), Path("a.txt").is_fifo(), Path("a.txt").is_socket(), Path("a.txt").is_block_device(), Path("a.txt").stat().st_size, Path("nope").is_file())
print(rel(here.iterdir()), rel(Path("sub").iterdir()), type(here.iterdir()).__name__)
print(rel(here.glob("*")), rel(here.glob("**/*.py")), rel(here.rglob("*.py")), rel(Path("sub").glob("**")), rel(here.glob("**/")), rel(here.glob("sub/*/")))
print(rel(here.glob("*.TXT", case_sensitive=True)), rel(here.glob("*.TXT", case_sensitive=False)), rel(Path("sub").glob("../*.txt")), type(here.glob("*")).__name__)
for bad in [lambda: list(here.glob("/x")), lambda: list(here.glob("")), lambda: list(here.glob("."))]:
    try:
        print(bad())
    except (NotImplementedError, ValueError) as e:
        print(type(e).__name__ + ":", e)
for top, dirs, files in sorted((t.as_posix(), sorted(d), sorted(f)) for t, d, f in here.walk()):
    print("walk", top, dirs, files)
for top, dirs, files in Path("sub").walk(top_down=False):
    print("up", top.as_posix(), sorted(dirs), sorted(files))
for top, dirs, files in here.walk():
    if "deep" in dirs:
        dirs.remove("deep")
    print("pruned", top.as_posix(), sorted(dirs), sorted(files))
info = Path("a.txt").info
print(repr(info).endswith("Path.info>"), info.exists(), info.is_file(), info.is_dir(), info.is_symlink(), Path("nope").info.exists())
print(Path("a.txt").samefile("a.txt"), Path("a.txt").samefile(Path("b.bin")), Path("a.txt").resolve() == work.resolve() / "a.txt")
print(Path("a.txt").rename("c.txt").as_posix(), Path("c.txt").replace(Path("a.txt")).as_posix(), rel(here.glob("*.txt")))
print(Path("a.txt").copy("d.txt").as_posix(), Path("d.txt").read_text(), Path("sub").copy("sub2").as_posix(), rel(Path("sub2").rglob("*")))
print(Path("d.txt").copy_into("sub2").as_posix(), Path("sub2/d.txt").move("e.txt").as_posix(), Path("e.txt").move_into("sub2").as_posix(), rel(Path("sub2").glob("*.txt")))
for bad in [lambda: Path("sub").copy("sub/inner"), lambda: Path("a.txt").copy("a.txt")]:
    try:
        print(bad())
    except OSError as e:
        print(type(e).__name__ + ":", e.errno, e.strerror, e.filename.replace(os.sep, "/"), e.filename2.replace(os.sep, "/"))
with Path("a.txt").open() as f:
    print(f.read())
with Path("a.txt").open("a") as f:
    f.write("!")
print(Path("a.txt").read_text(), Path("~").expanduser() == Path.home(), Path("x").expanduser() == Path("x"), Path.home().is_absolute())
print(Path(work, "a.txt").as_uri().startswith("file:///"), Path.from_uri(Path(work, "a.txt").as_uri()) == work / "a.txt")
for bad in [lambda: Path("a").as_uri(), lambda: Path.from_uri("http://x/a"), lambda: Path.from_uri("file:a")]:
    try:
        print(bad())
    except ValueError as e:
        print("ValueError:", e)
try:
    (pathlib.WindowsPath if os.name != "nt" else pathlib.PosixPath)("x")
except UnsupportedOperation as e:
    print("UnsupportedOperation:", str(e).replace("WindowsPath", "the other").replace("PosixPath", "the other"))

for p in sorted(here.rglob("*"), key=lambda p: -len(p.parts)):
    if p.is_dir():
        p.rmdir()
    else:
        p.unlink()
os.chdir(start)
work.rmdir()
print(work.exists(), "done")
# gc stress: leave out (660 s under GC stress, eight programs at once on the AMD computer, 2026-11-29: pathlib's classes over os and fnmatch; picked for the round once the lib folder had two more programs)
