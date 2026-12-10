# pathlib's pure paths over fixed and random paths, checked against CPython: PurePosixPath and
# PureWindowsPath both, so that the output is the same on every system. Parsing (drives, shares,
# roots, //, ., .., trailing separators), the parts and the names, parents, joining, with_name,
# with_stem and with_suffix and their errors, relative_to and is_relative_to, str, repr, bytes,
# equality, ordering and hashing, is_absolute, is_reserved, as_uri.
import random
import sys
import warnings
from pathlib import PurePath, PurePosixPath, PureWindowsPath

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)
P, W = PurePosixPath, PureWindowsPath

HEADS = ["", "", "", "/", "//", "///", "\\", "\\\\", "c:", "C:\\", "c:/", "\\\\srv\\sh", "//srv/sh/", "\\\\srv\\sh\\",
         "\\\\?\\UNC\\srv\\sh", "\\\\?\\c:\\", "\\\\.\\dev", "//?/unc/s/x", "\\\\srv", "//x", "./", "../", "~/"]
NAMES = ["a", "b", "c.txt", "d.tar.gz", ".e", "f.", "..", ".", "", "x:y", "C:", "srv", "UNC", "con", "NUL.txt", "a b",
         "\u00e9t\u00e9", "..g", "h..i", ".j.k", "l.m.", "AUX", "com1.x", "lpt9", "q?", "p*", "z", "...", "a.b c"]
SEPS = ["/", "/", "\\", "//", "\\\\", "/./"]

def rand_path():
    n = rng.randint(0, 4)
    text = rng.choice(HEADS)
    for i in range(n):
        if i:
            text += rng.choice(SEPS)
        text += rng.choice(NAMES)
    if rng.random() < 0.2:
        text += rng.choice(["/", "\\", "//"])
    return text

def show(p):
    return (repr(p), str(p), p.parts, p.drive, p.root, p.anchor, p.name, p.stem, p.suffix, p.suffixes, str(p.parent),
            p.is_absolute(), p.as_posix(), [str(x) for x in p.parents])

def attempt(f):
    try:
        return f()
    except Exception as e:
        return type(e).__name__ + ": " + str(e)

print("-- fixed")
FIXED = ["", ".", "..", "a", "/", "//", "///", "////", "/a/b/", "a//b", "a/./b", "a/../b", "./a", "../a", "a/.", "a/..",
         "c:", "c:\\", "c:/", "c:a", "c:\\a\\", "C:/A/B", "\\a", "\\\\srv\\sh", "\\\\srv\\sh\\", "\\\\srv\\sh\\x",
         "//srv/sh", "//srv/sh/x/", "\\\\srv", "\\\\srv\\", "\\\\?\\c:\\x", "\\\\?\\UNC\\srv\\sh\\x", "\\\\.\\pipe\\x",
         "\\\\?\\", "\\\\?\\c:", "x/c:y", "c:y/z", "a.tar.gz", ".bashrc", "a/b.", "a/.b.c", "...", "a..b", ". ", " a ",
         "~", "~/x", "a:b", "con", "con.txt", "a\\b", "a/b\\c", "\u00e9/\u00df.TXT"]
for text in FIXED:
    for cls in (P, W):
        print(cls.__name__[4], repr(text), *show(cls(text)))

print("-- random")
for i in range(260):
    text = rand_path()
    print("P", repr(text), *show(P(text)))
    print("W", repr(text), *show(W(text)))

print("-- several arguments")
for i in range(120):
    args = [rand_path() for j in range(rng.randint(0, 4))]
    cls = rng.choice([P, W])
    a = cls(*args)
    b = cls().joinpath(*args)
    c = cls()
    for x in args:
        c = c / x
    print(cls.__name__[4], args, str(a), a.parts, str(b) == str(a), str(c) == str(a), a == b, a == c)
print(str(P("a") / "b" / P("c")), str("x" / P("y")), str(P("a").joinpath("b", "c")), str(P("/a") / "/b"), str(W("c:/a") / "d:b"),
      str(W("c:/a") / "c:b"), str(W("c:/a") / "C:b"), str(W("c:/a") / "\\b"), str(W("//s/h/a") / "\\b"), str(W("c:") / "x"),
      str(W("//s/h") / "x"), str(P("a", P("b"))), str(P("a", W("b\\c"))), str(W("a", P("b/c"))), str(P(W("c:/x"))),
      str(W(P("//a/b/c"))))
for bad in [lambda: P("a", 3), lambda: P(b"x"), lambda: P("a") / 3, lambda: 3 / P("a"), lambda: P("a").joinpath(None),
            lambda: W(1.5), lambda: P("a") / [1]]:
    print(attempt(bad))

print("-- with_name, with_stem, with_suffix")
NEW_NAMES = ["x", "x.py", ".x", "x.", "", ".", "..", "a/b", "a\\b", "c:", "c:x", " ", "...", "x.y.z", "\u00e9"]
SUFFIXES = [".py", "", ".", "py", "..py", ".a.b", "/x", ".a/b", ".a\\b", ". ", ".\u00e9"]
for i in range(150):
    text = rand_path()
    cls = rng.choice([P, W])
    p = cls(text)
    n = rng.choice(NEW_NAMES)
    s = rng.choice(SUFFIXES)
    print(cls.__name__[4], repr(text), repr(n), repr(s), attempt(lambda: str(p.with_name(n))), attempt(lambda: str(p.with_stem(n))),
          attempt(lambda: str(p.with_suffix(s))))
for bad in [lambda: P("a").with_name(3), lambda: P("a").with_suffix(None), lambda: P("a").with_stem(None),
            lambda: P("a.b").with_stem(""), lambda: P("a").with_stem(""), lambda: P("").with_suffix(".x"), lambda: P("/").with_name("x"),
            lambda: W("c:/").with_stem("x"), lambda: P("a").with_name(P("b"))]:
    print(attempt(bad))

print("-- relative_to, is_relative_to")
RELS = ["", ".", "a", "a/b", "a/b/c", "/", "/a", "/a/b", "/a/b/c", "/a/x", "a/x/y", "../a", "a/..", "/a/../b", "b",
        "c:", "c:/", "c:/a", "C:/A/b", "c:a", "d:/a", "//s/h/a", "//S/H", "\\a"]
for i in range(220):
    cls = rng.choice([P, W])
    x, y = rng.choice(RELS), rng.choice(RELS)
    walk = rng.random() < 0.5
    print(cls.__name__[4], repr(x), repr(y), walk, attempt(lambda: str(cls(x).relative_to(y, walk_up=walk))),
          cls(x).is_relative_to(y), cls(x).is_relative_to(cls(y)))
print(attempt(lambda: P("a").relative_to()), attempt(lambda: P("a").relative_to("a", "b")),
      attempt(lambda: P("/a/b").relative_to(other="/a")), attempt(lambda: P("a").relative_to(3)),
      attempt(lambda: P("a").is_relative_to(3)), attempt(lambda: str(P("/a/b").relative_to(W("/a")))))

print("-- equality, ordering, hashing")
CMP = ["a", "A", "a/b", "a/B", "a\\b", "/a", "a/", "./a", "b", "a/b/c", "", ".", "c:/a", "C:/A", "c:a", "a b", "a.b", "a-b", "a0", "\u00e9"]
for i in range(150):
    x, y = rng.choice(CMP), rng.choice(CMP)
    for cls in (P, W):
        a, b = cls(x), cls(y)
        print(cls.__name__[4], repr(x), repr(y), a == b, a != b, a < b, a <= b, a > b, a >= b, hash(a) == hash(b))
print(P("a") == W("a"), P("a") != W("a"), P("a") == "a", W("a") == "a", P("a") == PurePath("a") or W("a") == PurePath("a"),
      hash(P("a")) == hash(W("a")), len({P("a"), P("a/"), P("./a"), W("A"), W("a")}))
for bad in [lambda: P("a") < W("a"), lambda: P("a") < "a", lambda: P("a") >= 3, lambda: sorted([P("a"), W("b")])]:
    print(attempt(bad))
print([str(x) for x in sorted([W("b"), W("A/c"), W("a"), W("a/B"), W("C:/x"), W("c:")])],
      [str(x) for x in sorted([P("b"), P("A/c"), P("a"), P("a/B"), P("/x"), P("")])])

print("-- str, repr, bytes, os.fspath")
import os
for text in ["a/b", "c:\\x\\y", "\u00e9", "a'b", 'a"b', "", "//s/h/"]:
    for cls in (P, W):
        p = cls(text)
        print(cls.__name__[4], repr(p), str(p), bytes(p), os.fspath(p), p.__fspath__(), p.__reduce__())
print(isinstance(P("a"), os.PathLike), isinstance(PurePath("a"), (P, W)), type(PurePath("a")) in (P, W))

print("-- is_absolute, is_reserved, as_uri")
with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    for text in ["con", "CON", "con.txt", "con .txt", "nul", "c:/x/nul", "c:/x/nul.txt", "aux.", "com1", "COM9", "com0", "COM\u00b9", "lpt1",
                 "conin$", "conout$", "a/b", "", "/", "a.", "a ", "x/a:b", "a*b", "a?", "a\"", "a<b", "//s/h", "c:", "lpt1/x", "x/lpt1"]:
        print(repr(text), P(text).is_reserved(), W(text).is_reserved(), P(text).is_absolute(), W(text).is_absolute())
    print(len(caught), sorted(set(str(w.message) for w in caught)), set(w.category.__name__ for w in caught))
with warnings.catch_warnings(record=True) as caught:
    warnings.simplefilter("always")
    for text in ["/", "/a/b", "/a b/%c/\u00e9", "//a/b", "///a", "/a#b?c"]:
        print(repr(text), attempt(lambda: P(text).as_uri()))
    for text in ["c:/", "c:/a b/c", "//srv/sh/x y", "\\\\?\\c:\\x", "\\\\?\\UNC\\srv\\sh\\x", "c:/\u00e9", "c:", "c:a", "/a", "a", "\\\\.\\pipe\\x"]:
        print(repr(text), attempt(lambda: W(text).as_uri()))
    print(attempt(lambda: P("a").as_uri()), attempt(lambda: P("").as_uri()))
    print(len(caught), sorted(set(str(w.message) for w in caught)))
