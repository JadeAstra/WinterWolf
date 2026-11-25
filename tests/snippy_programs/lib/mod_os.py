# os, os.path, errno, stat and sys's additions (the Snippy plan, part 5.3, step 6): the same output
# as CPython 3.14's on Linux, on every system. The path rules are tested through posixpath and
# ntpath themselves; what touches the disk works in a directory of its own, under its own name,
# so that what is printed is the same wherever it runs.
import os
import os.path
import posixpath
import ntpath
import errno
import stat
import sys

# ---- The rules of paths ----

print("-- posixpath")
for p in ["", "/", "//", "///", "a", "/a/b/", "a/b/c.txt", "//a//b", "/a/./b/../c", "../../a", "a/..", "/..", "/../a",
          ".bashrc", "a/.b.c", "a.b/c", "a/b.", "...", "a/./"]:
    print(repr(p), posixpath.split(p), posixpath.splitext(p), posixpath.normpath(p), posixpath.isabs(p),
          posixpath.basename(p), posixpath.dirname(p), posixpath.splitroot(p))
print(posixpath.join("a", "b", "c"), posixpath.join("a/", "/b", "c"), posixpath.join("", "a"), posixpath.join("a", ""), posixpath.join("/"))
print(posixpath.join(b"a", b"b"), posixpath.split(b"/x/y"), posixpath.normpath(b"a//b/../c"))
print(posixpath.relpath("/a/b/c", "/a/d"), posixpath.relpath("/a", "/a"), posixpath.relpath("/a/b", "/"), posixpath.relpath("/", "/a/b"))
print(posixpath.commonpath(["/a/b/c", "/a/b/d", "/a/bc"]), posixpath.commonpath(["a/b", "a/./b/c"]), posixpath.commonpath(["/a"]))
print(posixpath.commonprefix(["interspecies", "interstellar", "interstate"]), repr(posixpath.commonprefix([])),
      posixpath.commonprefix([["a", "b"], ["a", "c"]]))
print(posixpath.normcase("A/B"), posixpath.splitdrive("/a/b"))
for bad in [lambda: posixpath.commonpath([]), lambda: posixpath.commonpath(["/a", "b"]), lambda: posixpath.join("a", b"b"),
            lambda: posixpath.join("a", 3), lambda: posixpath.split(3), lambda: posixpath.relpath(""), lambda: posixpath.normpath(None)]:
    try:
        bad()
    except (TypeError, ValueError) as e:
        print(type(e).__name__, e)

print("-- ntpath")
for p in ["", "c:", "c:\\", "c:/", "c:a\\b", "\\a", "\\\\server\\share", "\\\\server\\share\\a\\b", "//server/share/x", "\\\\?\\c:\\x",
          "\\\\?\\UNC\\server\\share\\y", "\\\\.\\device\\z", "a/b\\c.txt", "c:\\a\\..\\..\\b", "..\\..\\a", "c:..\\a", "a\\.\\b\\", ".\\"]:
    print(repr(p), ntpath.splitroot(p), ntpath.split(p), ntpath.splitext(p), ntpath.normpath(p), ntpath.isabs(p))
print(ntpath.join("c:", "a"), ntpath.join("c:\\", "a"), ntpath.join("c:\\x", "d:y"), ntpath.join("c:\\x", "C:y"), ntpath.join("a", "\\b"),
      ntpath.join("\\\\server\\share", "x"), ntpath.join("c:x", "\\y"))
print(ntpath.normcase("C:/Users/A.TXT"), ntpath.splitdrive("c:\\x\\y"), ntpath.splitdrive("\\\\s\\h\\p"))
print(ntpath.relpath("c:\\a\\b\\c", "c:\\a\\d"), ntpath.relpath("C:\\A\\B", "c:\\a"), ntpath.commonpath(["c:\\a\\b", "C:/A/c"]))
for p in ["con", "nul.txt", "a\\aux", "x.", "ok", "a\\b ", "com1", "COM\u00b9", "a:b"]:
    print(repr(p), ntpath.isreserved(p))
for bad in [lambda: ntpath.relpath("c:\\a", "d:\\b"), lambda: ntpath.commonpath(["c:\\a", "d:\\a"]),
            lambda: ntpath.commonpath(["c:\\a", "c:a"]), lambda: ntpath.commonpath(["\\a", "a"]), lambda: ntpath.commonpath([])]:
    try:
        bad()
    except ValueError as e:
        print(type(e).__name__, e)

print("-- os")
print(os.path is (ntpath if os.name == "nt" else posixpath), os.sep == os.path.sep, os.curdir, os.pardir, os.extsep)
print(sys.modules["os.path"] is os.path, os.name in ("nt", "posix"), sys.platform in ("win32", "linux"))
print(os.fspath("x"), os.fspath(b"y"), os.fsencode("z"), os.fsdecode(b"w"))

class P:
    def __fspath__(self):
        return "from-p"

class Q:
    pass

print(os.fspath(P()), isinstance(P(), os.PathLike), isinstance(Q(), os.PathLike), issubclass(P, os.PathLike))
for bad in [lambda: os.fspath(3), lambda: os.fspath(Q())]:
    try:
        bad()
    except TypeError as e:
        print(type(e).__name__, e)

print("-- errno, stat")
print(errno.ENOENT, errno.EEXIST, errno.ENOTEMPTY, errno.errorcode[2], errno.errorcode[errno.EACCES], os.strerror(2), os.strerror(39))
print(stat.filemode(0o100644), stat.filemode(0o40755), stat.filemode(0o120777), stat.filemode(0o104755), stat.filemode(0o41777))
print(stat.S_ISDIR(0o40000), stat.S_ISREG(0o100000), stat.S_IMODE(0o100644), oct(stat.S_IFMT(0o100644)), stat.S_IRUSR | stat.S_IWUSR)

print("-- OSError")
for args in [(2, "No such"), (2, "No such", "f"), (17, "exists", "a", None, "b"), (13, "denied"), (39, "not empty"), (1,), ("x", "y")]:
    e = OSError(*args)
    print(type(e).__name__, e.args, e.errno, e.strerror, e.filename, e.filename2, str(e))

print("-- sys")
print(sys.version_info[:2], sys.version_info.major, sys.version_info.minor, sys.version_info >= (3, 8), type(sys.version_info).__name__)
print(sys.float_info.max, sys.float_info.epsilon, sys.float_info.mant_dig, sys.maxunicode, sys.getfilesystemencoding())
print(sys.int_info.bits_per_digit, isinstance(sys.argv, list), isinstance(sys.path, list), "os" in sys.stdlib_module_names)

# ---- On the disk ----

print("-- files")
base = os.environ.get("TEMP") or os.environ.get("TMP") or os.environ.get("TMPDIR") or "/tmp"
work = os.path.join(base, "snippy-os-%d" % os.getpid())
start = os.getcwd()
os.mkdir(work)
os.chdir(work)
print(os.path.basename(os.getcwd()) == os.path.basename(work), os.listdir(), os.listdir("."))

def write(name, text):
    with open(name, "w") as f:
        f.write(text)

os.makedirs(os.path.join("a", "b", "c"))
os.makedirs(os.path.join("a", "b"), exist_ok=True)
write(os.path.join("a", "one.txt"), "hello")
write(os.path.join("a", "b", "two.txt"), "hello, world")
write("top.txt", "")
print(sorted(os.listdir("a")), sorted(os.listdir(b"a")), os.path.exists("a"), os.path.isdir("a"), os.path.isfile("a"))
print(os.path.getsize(os.path.join("a", "b", "two.txt")), os.path.isfile("top.txt"), os.path.exists("nope"), os.path.islink("a"))

entries = sorted(os.scandir("a"), key=lambda e: e.name)
for e in entries:
    print(e.name, e.path == os.path.join("a", e.name), e.is_dir(), e.is_file(), e.is_symlink(), repr(e), e.stat().st_size if e.is_file() else "-")
with os.scandir() as it:
    print(sorted(e.name for e in it), sorted(e.path.replace(os.sep, "/") for e in os.scandir()))

for root, dirs, files in os.walk("a"):
    dirs.sort()
    print(root.replace(os.sep, "/"), dirs, sorted(files))
for root, dirs, files in os.walk("a", topdown=False):
    print(root.replace(os.sep, "/"), sorted(dirs), sorted(files))
for root, dirs, files in os.walk("a"):
    dirs.clear()
    print("pruned", root, sorted(files))
print(list(os.walk("nope")))
errors = []
list(os.walk("nope", onerror=errors.append))
print([type(e).__name__ for e in errors], errors[0].filename)

st = os.stat("top.txt")
print(stat.S_ISREG(st.st_mode), stat.S_ISDIR(os.stat("a").st_mode), st.st_size, len(st), isinstance(st, tuple), st[6], st.st_nlink >= 1)
os.utime("top.txt", (1000000000, 1500000000.25))
st = os.stat("top.txt")
print(st.st_atime, st.st_mtime, st.st_mtime_ns, st[8], os.path.getmtime("top.txt"))
os.utime("top.txt", ns=(5_000_000_000, 7_000_000_100))  # Windows keeps 100 ns steps
print(os.stat("top.txt").st_mtime_ns, os.stat("top.txt").st_atime_ns)
os.chmod("top.txt", 0o444)
print(oct(stat.S_IMODE(os.stat("top.txt").st_mode) & 0o222))
os.chmod("top.txt", 0o644)
print(oct(stat.S_IMODE(os.stat("top.txt").st_mode) & 0o200), os.access("top.txt", os.R_OK), os.access("nope", os.F_OK))
print(os.path.samefile("top.txt", os.path.join(".", "top.txt")), os.path.samefile("top.txt", os.path.join("a", "one.txt")))

os.rename("top.txt", "moved.txt")
print(os.path.exists("top.txt"), os.path.exists("moved.txt"))
write("other.txt", "x")
os.replace("other.txt", "moved.txt")
print(open("moved.txt").read(), sorted(os.listdir()))
os.renames("moved.txt", os.path.join("new", "deeper", "m.txt"))
print(sorted(os.listdir()), os.listdir(os.path.join("new", "deeper")))
os.renames(os.path.join("new", "deeper", "m.txt"), "back.txt")
print(sorted(os.listdir()))
os.truncate("back.txt", 0)
print(os.path.getsize("back.txt"))

print("-- errors")
def trying(f):
    try:
        f()
        print("no error")
    except OSError as e:
        print(type(e).__name__, e.errno, e.strerror, e.filename, e.filename2, "|", e)

trying(lambda: os.stat("nope"))
trying(lambda: os.remove("nope"))
trying(lambda: os.remove("a"))
trying(lambda: os.rmdir("back.txt"))
trying(lambda: os.rmdir("a"))
trying(lambda: os.mkdir("a"))
trying(lambda: os.mkdir("x/y"))
trying(lambda: os.makedirs("a"))
trying(lambda: os.listdir("back.txt"))
trying(lambda: os.listdir("nope"))
trying(lambda: os.chdir("nope"))
trying(lambda: os.chdir("back.txt"))
trying(lambda: os.rename("nope", "x"))
trying(lambda: os.rename("back.txt", "a"))
trying(lambda: os.rename("a", "back.txt"))
trying(lambda: os.path.getsize("nope"))
trying(lambda: open("nope"))
trying(lambda: os.utime("nope"))
for bad in [lambda: os.stat(None), lambda: os.remove(3.5), lambda: os.listdir(1.5), lambda: os.stat("a\0b"), lambda: os.utime("back.txt", (1, 2), ns=(1, 2)),
            lambda: os.utime("back.txt", 5)]:
    try:
        bad()
    except (TypeError, ValueError) as e:
        print(type(e).__name__, e)

print("-- environ")
os.environ["SNIPPY_OS_TEST"] = "one"
print(os.environ["SNIPPY_OS_TEST"], os.getenv("SNIPPY_OS_TEST"), "SNIPPY_OS_TEST" in os.environ, os.environ.get("SNIPPY_OS_NOPE", "dflt"))
os.environ.setdefault("SNIPPY_OS_TEST", "two")
os.environ.setdefault("SNIPPY_OS_TEST2", "two")
print(os.environ["SNIPPY_OS_TEST"], os.environ.pop("SNIPPY_OS_TEST2"), os.getenv("SNIPPY_OS_TEST2"), type(os.environ.copy()).__name__)
del os.environ["SNIPPY_OS_TEST"]
print(os.getenv("SNIPPY_OS_TEST"), os.getenv("SNIPPY_OS_TEST", 5), type(os.environ).__name__)
for bad in [lambda: os.environ["SNIPPY_OS_NOPE"], lambda: os.environ.__setitem__("A", 1), lambda: os.environ.__delitem__("SNIPPY_OS_NOPE")]:
    try:
        bad()
    except (KeyError, TypeError) as e:
        print(type(e).__name__, e)
os.environ["HOME"] = "/home/someone"
os.environ["USERPROFILE"] = "C:\\Users\\someone"
os.environ["SNIPPY_V"] = "vee"
print(posixpath.expanduser("~/x"), posixpath.expanduser("~"), posixpath.expanduser("x~"), ntpath.expanduser("~\\y"), ntpath.expanduser("~other\\y"))
print(posixpath.expandvars("$SNIPPY_V/${SNIPPY_V}/$NOPE_SNIPPY/${NOPE}/$/${x"), ntpath.expandvars("%SNIPPY_V%/$SNIPPY_V/'%SNIPPY_V%'/%%/$$/%NOPE%/%x"))

print("-- relative to here")
print(os.path.relpath(os.path.join(work, "a", "b")).replace(os.sep, "/"), os.path.relpath("a", "a/b").replace(os.sep, "/"),
      os.path.abspath("a") == os.path.join(work, "a"), os.path.isabs(os.path.abspath("x")), os.path.realpath("a") == os.path.realpath(os.path.join(work, "a")))

print("-- cleaning up")
os.remove("back.txt")
os.remove(os.path.join("a", "one.txt"))
os.remove(os.path.join("a", "b", "two.txt"))
os.removedirs(os.path.join("a", "b", "c"))
print(os.listdir())
os.chdir(start)
os.rmdir(work)
print(os.path.exists(work))
