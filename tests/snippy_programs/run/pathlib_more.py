# pathlib's pure paths further, checked against CPython: shares and devices on Windows, parents
# as a sequence, subclasses and with_segments, the arguments of each method and their errors,
# copies, hashing in sets and dicts, and paths given to os.path.
import copy
import ntpath
import os
import posixpath
from pathlib import PurePath, PurePosixPath, PureWindowsPath

P, W = PurePosixPath, PureWindowsPath

def attempt(f):
    try:
        return f()
    except Exception as e:
        return type(e).__name__ + ": " + str(e)

print("-- shares and devices")
for text in ["///x", "\\\\\\x\\y", "//x/", "//x//", "\\\\.\\UNC\\s\\h", "//?/unc/s", "\\\\?\\UNC\\s\\h", "\\\\?\\UNC\\s\\h\\", "\\\\?\\UNC",
             "\\\\?\\UNC\\", "//./c:/x", "//s//h", "//s/h//x", "\\\\?\\UNC\\\\h", "//?/c:", "//?/c:/", "//./nul", "//s/h/..", "c:/..",
             "//s/h/../x", "\\\\?\\GLOBALROOT\\Device\\x", "//S/H/x", "c:/a/../b/./", "C:", "c:\\", "\\c:\\x", "c::", "1:", "\u00e9:x"]:
    p = W(text)
    print(repr(text), repr(p), p.drive, p.root, p.anchor, p.parts, p.name, str(p.parent), p.is_absolute(), [str(x) for x in p.parents],
          str(p / "n"), str(p.joinpath("n", "m")), attempt(lambda: str(p.with_name("z"))))

print("-- parents")
for cls in (P, W):
    p = cls("/a/b/c/d")
    ps = p.parents
    print(len(ps), [str(x) for x in ps], str(ps[0]), str(ps[-1]), str(ps[-4]), [str(x) for x in ps[1:3]], [str(x) for x in ps[::-1]],
          [str(x) for x in ps[::2]], [str(x) for x in ps[-2:]], repr(ps), attempt(lambda: ps[4]), attempt(lambda: ps[-5]), attempt(lambda: ps["x"]),
          str(ps[True]), list(reversed([str(x) for x in ps])), cls("/a") in ps, cls("/x") in ps, ps.index(cls("/a")), ps.count(cls("/")))
    print(type(ps).__name__, len(cls("").parents), len(cls("a").parents), str(cls("a").parent), str(cls("").parent), cls("/").parent == cls("/"),
          [str(x) for x in cls("../..").parents])

print("-- subclasses")
class Tagged(PurePosixPath):
    def __init__(self, *args, tag=None):
        super().__init__(*args)
        self.tag = tag
    def with_segments(self, *args):
        return type(self)(*args, tag=self.tag)
t = Tagged("a/b.txt", tag=7)
print(repr(t), (t / "c").tag, t.parent.tag, [x.tag for x in t.parents], t.with_name("x").tag, t.with_suffix(".y").tag, t.with_stem("q").tag,
      t.relative_to("a").tag, t.joinpath("z").tag, ("q" / t).tag, type(t.parent).__name__, t.__reduce__())
class Plain(PureWindowsPath):
    pass
q = Plain("C:/x/y")
print(repr(q), repr(q.parent), repr(q / "z"), repr(q.relative_to("c:/")), q == W("c:/x/y"), hash(q) == hash(W("c:/X/Y")), type(q.parents[0]).__name__)
class Mixed(PurePath):
    parser = ntpath
m = Mixed("a/b")
print(str(m), repr(m), m == W("a/b"), m.parts, attempt(lambda: m < W("a")), attempt(lambda: m < P("a")))
class Odd(PurePosixPath):
    def with_segments(self, *args):
        return PureWindowsPath(*args)
o = Odd("a/b")
print(repr(o.parent), repr(o / "c"), repr(o.with_name("x")))
print(attempt(lambda: setattr(P("a"), "x", 1)), hasattr(P("a"), "__dict__"), t.__dict__ if hasattr(t, "__dict__") else None)

print("-- arguments")
for f in [lambda: P("a").relative_to(other="a"), lambda: P("/a/b").relative_to("/a/c", walk_up=True), lambda: P("a").relative_to("a", walk=True),
          lambda: P("a").relative_to("a", other="a"), lambda: P("a").is_relative_to(), lambda: P("a").is_relative_to(other="a"),
          lambda: P("a").with_name(), lambda: P("a").with_name(name="b"), lambda: P("a").with_name("b", "c"), lambda: P("a").with_suffix(suffix=".x"),
          lambda: P("a").with_stem(stem="z"), lambda: P("a").match(path_pattern="a", case_sensitive=True), lambda: P("a").full_match("a", case=1),
          lambda: P("a").joinpath(), lambda: P("a").joinpath(x="b"), lambda: P("a").as_posix(1), lambda: P("a").is_absolute(1),
          lambda: P("a").with_segments("b", "c"), lambda: P(), lambda: P("a", "b", "c"), lambda: PurePath("a", x=1),
          lambda: P("a").with_suffix(3), lambda: P("a.b").with_stem(3), lambda: P("a").with_stem(3), lambda: P("a").with_suffix(".b", ".c")]:
    r = attempt(f)
    print(r if isinstance(r, (str, bool)) else repr(r))

print("-- copies, sets, dicts, os.path")
p = P("a/b")
c1, c2 = copy.copy(p), copy.deepcopy(p)
print(repr(c1), repr(c2), c1 == p, c2 == p, type(c2).__name__, c1.__reduce__(), copy.copy(W("c:/x")).drive)
s = {P("a"), P("a/"), P("./a"), P("b"), W("A"), W("a"), W("a\\.")}
print(len(s), sorted(str(x) for x in s), {P("x"): 1}[P("x/")], {W("X"): 2}[W("x")], P("a") in {P("a/./")})
print(posixpath.join(P("a"), "b"), posixpath.join(P("/x"), P("y")), ntpath.join(W("c:/x"), "y"), os.fspath(P("q")), posixpath.basename(P("a/b.c")),
      ntpath.splitext(W("a/b.c")), str(P(os.fsencode("x").decode())))
print(P("a") / "b" == P("a/b"), P("a").__truediv__(3), P("a").__rtruediv__(3), P("a").__eq__("a"), P("a").__lt__(3), W("a").__eq__(P("a")))
print(P("a").__hash__() == hash("a"), W("A").__hash__() == hash("a"), str(P("a\x00b")), repr(W("a\tb")), bytes(W("\u00e9/x")))
