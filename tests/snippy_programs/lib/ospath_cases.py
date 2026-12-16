# posixpath and ntpath, as CPython 3.14 on Linux has them: the functions over many paths (fixed
# ones and ones a seeded random generator makes), expanduser with the environment set and unset
# through os.environ, commonprefix, commonpath, relpath, normpath, the split functions and
# ntpath.isreserved. Nothing here touches the disk.
import os
import posixpath
import ntpath
import random


def show(label, f):
    try:
        print(label, repr(f()))
    except (TypeError, ValueError, KeyError, AttributeError) as e:
        print(label, type(e).__name__, "|", e)


class P:
    def __init__(self, v):
        self.v = v

    def __fspath__(self):
        return self.v

    def __repr__(self):
        return "P(%r)" % (self.v,)


# ---- Fixed paths ----

print("-- posixpath, fixed")
fixed = ["", "/", "//", "///", "////", "a", "a/", "a//", "/a", "//a", "///a", "/a/b/", "a/b/c.txt", "//a//b", "/a/./b/../c", "../../a",
         "a/..", "/..", "/../a", "//..", ".bashrc", "a/.b.c", "a.b/c", "a/b.", "...", "a/./", ".", "..", "./", "../", "a/b/..",
         "a\\b", "c:\\x", "c:x", "~", "~/x", "a/b/../../..", "/a/b/../../..", "a//b//./c/", ".a.", "..a", "a..", "a.b.", ". ",
         "/.", "/./", "x/.ext", "x/..ext", "x/...ext", "/a.b/c", "a b/c d.e f"]
for p in fixed:
    print(repr(p), posixpath.split(p), posixpath.splitext(p), posixpath.splitroot(p), posixpath.splitdrive(p))
    print("   ", repr(posixpath.normpath(p)), posixpath.isabs(p), repr(posixpath.basename(p)), repr(posixpath.dirname(p)),
          repr(posixpath.normcase(p)))
for args in [("a", "b", "c"), ("a/", "/b", "c"), ("", "a"), ("a", ""), ("/",), ("", ""), ("a", "", "b"), ("/a", "b/", "/c/", "d"),
             ("a//", "b"), ("//", "a"), ("a", "./b"), ("..", ".."), ("a", "b\\c")]:
    print(args, repr(posixpath.join(*args)))
print(posixpath.join(b"a", b"b"), posixpath.split(b"/x/y"), posixpath.normpath(b"a//b/../c"), posixpath.splitext(b"a.b"),
      posixpath.splitroot(b"//x"), posixpath.basename(b"a/b"), posixpath.dirname(b"a/b"))
print(posixpath.join(P("a"), "b"), posixpath.split(P("a/b")), posixpath.normpath(P("a/../b")), posixpath.splitext(P("x.y")))

print("-- ntpath, fixed")
fixed_nt = ["", "c:", "C:", "c:\\", "c:/", "c:a\\b", "c:a/b/", "\\a", "/a", "\\\\server\\share", "\\\\server\\share\\a\\b", "//server/share/x",
            "\\\\server", "\\\\server\\", "\\\\?\\c:\\x", "\\\\?\\UNC\\server\\share\\y", "\\\\.\\device\\z", "//?/c:/x", "a/b\\c.txt",
            "c:\\a\\..\\..\\b", "..\\..\\a", "c:..\\a", "a\\.\\b\\", ".\\", "\\", "\\\\", "\\\\\\", "c:\\..", "\\\\s\\h\\..\\x", "a.b\\c",
            "a\\.b", "...", "c:.x", "c:\\a.b.c", "\\\\server\\share\\", "c:\\\\a", "a\\\\b\\\\", "1:\\x", "cc:\\x", "\\??\\c:\\x",
            "\\\\?\\c:", "\\\\?\\", "c:\\a\\b\\..\\..\\..", "a\\b\\..\\..\\..", "\\a\\b\\..\\..\\.."]
for p in fixed_nt:
    print(repr(p), ntpath.splitroot(p), ntpath.split(p), ntpath.splitext(p), ntpath.splitdrive(p))
    print("   ", repr(ntpath.normpath(p)), ntpath.isabs(p), repr(ntpath.basename(p)), repr(ntpath.dirname(p)), repr(ntpath.normcase(p)))
for args in [("c:", "a"), ("c:\\", "a"), ("c:\\x", "d:y"), ("c:\\x", "C:y"), ("a", "\\b"), ("\\\\server\\share", "x"), ("c:x", "\\y"),
             ("a", "b", "c"), ("", "a"), ("a", ""), ("c:", ""), ("c:", "\\"), ("a/", "b"), ("c:/x", "/y"), ("\\\\s\\h", "\\x"),
             ("c:a", "D:b", "c"), ("x", "c:"), ("c:\\x", "c:"), ("a", "b/", "c\\")]:
    print(args, repr(ntpath.join(*args)))
print(ntpath.join(b"c:", b"a"), ntpath.splitroot(b"\\\\s\\h\\p"), ntpath.normpath(b"c:/a/../b"), ntpath.normcase(b"A/B"))

# ---- Random paths ----

rng = random.Random(6006)
parts = ["a", "bc", ".", "..", "", "x.y", ".z", "~", "a.b.c", "...", " ", "d e", "z."]


def make_path(seps, starts):
    n = rng.randint(0, 5)
    out = rng.choice(starts)
    for i in range(n):
        out += rng.choice(parts)
        if i < n - 1 or rng.random() < 0.3:
            out += rng.choice(seps)
    return out


print("-- posixpath, random")
for i in range(250):
    p = make_path(["/", "/", "//", "///"], ["", "", "/", "//", "///", "./", "../"])
    print(repr(p), repr(posixpath.normpath(p)), posixpath.split(p), posixpath.splitext(p), posixpath.splitroot(p))

print("-- ntpath, random")
for i in range(250):
    p = make_path(["\\", "/", "\\\\", "\\/"], ["", "", "c:", "C:\\", "\\", "/", "\\\\srv\\shr\\", "//srv/shr", "\\\\?\\c:\\", ".\\"])
    print(repr(p), repr(ntpath.normpath(p)), ntpath.split(p), ntpath.splitext(p), ntpath.splitroot(p))

print("-- posixpath.relpath")
for i in range(120):
    a = make_path(["/"], ["/"])
    b = make_path(["/"], ["/"])
    show(repr(a) + " " + repr(b), lambda: posixpath.relpath(a, b))
for args in [("/a/b/c", "/a/d"), ("/a", "/a"), ("/a/b", "/"), ("/", "/a/b"), ("/a/b/", "/a/b/c/"), ("//a", "/a"), ("/a/../b", "/b"),
             (b"/a/b", b"/a"), (P("/x/y"), "/x"), ("/x/y", P("/x"))]:
    show(repr(args), lambda: posixpath.relpath(*args))
for bad in [("",), ("", "/a"), (b"", b"/a"), ("/a", b"/b"), (b"/a", "/b"), (3,), ("/a", 3), (None,), ("/a", None, None)]:
    show("bad " + repr(bad), lambda: posixpath.relpath(*bad))

print("-- ntpath.relpath")
for i in range(80):
    a = make_path(["\\", "/"], ["c:\\", "C:/"])
    b = make_path(["\\", "/"], ["c:\\", "C:\\", "d:\\"])
    show(repr(a) + " " + repr(b), lambda: ntpath.relpath(a, b))
for args in [("c:\\a\\b\\c", "c:\\a\\d"), ("C:\\A\\B", "c:\\a"), ("\\\\s\\h\\a", "\\\\s\\h\\b"), ("\\\\s\\h\\a", "\\\\S\\H"),
             ("\\\\s\\h\\a", "\\\\t\\h\\a"), ("c:\\a", "d:\\a"), (b"c:\\a\\b", b"c:\\")]:
    show(repr(args), lambda: ntpath.relpath(*args))

print("-- posixpath.commonpath")
for i in range(100):
    absolute = rng.random() < 0.5
    group = [make_path(["/", "//"], ["/"] if absolute else ["", "./"]) for k in range(rng.randint(1, 4))]
    if rng.random() < 0.1:
        group.append("/x" if not absolute else "x")
    show(repr(group), lambda: posixpath.commonpath(group))
for args in [[], ["/a"], ["a"], [""], ["", ""], ["/", "/"], ["/a", "/b"], ["a", "b"], ["/a/b/c", "/a/b/d", "/a/bc"], ["a/b", "a/./b/c"],
             [b"/a/b", b"/a/c"], ["/a", b"/a"], [b"/a", "/a"], ("/p/q", "/p/r"), [P("/a/b"), "/a/c"], [3],
             ["/a", 3], None, 3, ["/a/b/", "/a/b"], ["//a", "/a"], ["/a/..", "/a"], [".", "a"], ["..", "a"], ["../a", "../b"]]:
    show(repr(args), lambda: posixpath.commonpath(args))

show("iterator", lambda: posixpath.commonpath(iter(["/a/b", "/a/c"])))
print("-- ntpath.commonpath")
for i in range(80):
    group = [make_path(["\\", "/"], ["c:\\", "C:/"]) for k in range(rng.randint(1, 4))]
    show(repr(group), lambda: ntpath.commonpath(group))
for args in [[], ["c:\\a\\b", "C:/A/c"], ["c:\\a", "d:\\a"], ["c:\\a", "c:a"], ["\\a", "a"], ["c:a\\b", "c:a\\c"], ["\\\\s\\h\\a", "\\\\s\\h\\b"],
             ["a\\b", "a/c"], [b"c:\\a\\b", b"c:\\a\\c"], ["c:\\", "c:\\"], ["c:", "c:"]]:
    show(repr(args), lambda: ntpath.commonpath(args))

# ---- commonprefix ----

print("-- commonprefix")
for m in [[], ["abc"], ["abc", "abd", "ab"], ["", "a"], ("x/y", "x/z"), [b"ab", b"ac"], [["a", "b"], ["a", "c"]], [("a", "b"), ("a", "b", "c")],
          [[1, 2], [1, 3]], "abc", "aaa", ["a/b/c", "a/b"], [[], [1]], [P("abc"), P("abd")], [P("abc"), "abd"], ["a", b"a"], [b"a", "a"],
          [1, 2], set(), {"ab", "ac"}, [["a"], "ab"], ["ab", ["a"]], None, 3, [P(3)], [P("x")], ["C:\\a", "c:\\A"], {"k": 1},
          {0: "ab", 1: "ac"}, ["abc", "ab", "abcd"], [("a", 1), ("a", "b")], [[1, "a"], [1, 2]], ["a", None], [None, "a"], range(3),
          ["\U0001F600a", "\U0001F600b"], [bytearray(b"ab"), bytearray(b"ac")], (), "", [""], ["same", "same"], ["Abc", "abc"],
          [(1, 2, 3), (1, 2, 4), (1, 5)], [[1.0, 2], [1, 2]], ["interspecies", "interstellar", "interstate"]]:
    show(repr(m), lambda: posixpath.commonprefix(m))
show("generator", lambda: posixpath.commonprefix(x for x in ["a"]))
show("ntpath", lambda: ntpath.commonprefix(["c:\\ab", "c:\\ac"]))
for i in range(60):
    group = ["".join(rng.choice("ab/") for k in range(rng.randint(0, 6))) for j in range(rng.randint(1, 4))]
    print(group, repr(posixpath.commonprefix(group)), repr(posixpath.commonprefix([g.encode() for g in group])))


class Order:
    calls = []   # its != calls, which commonprefix makes item by item

    def __init__(self, n):
        self.n = n

    def __lt__(self, other):
        return self.n < other.n

    def __gt__(self, other):
        return self.n > other.n

    def __eq__(self, other):
        return self.n == other.n

    def __ne__(self, other):
        Order.calls.append((self.n, other.n, "!="))
        return self.n != other.n

    def __repr__(self):
        return "O%d" % self.n


print(posixpath.commonprefix([[Order(1), Order(2)], [Order(1), Order(3)], [Order(1), Order(2), Order(4)]]), Order.calls)

# ---- expanduser ----

print("-- posixpath.expanduser")
for k in ["HOME", "USERPROFILE", "HOMEPATH", "HOMEDRIVE", "USERNAME"]:
    os.environ.pop(k, None)
os.environ["HOME"] = "/h/u/"
for p in ["~", "~/", "~/x", "~//x", "~x", "~x/y", "x~", "", "/~", "~\\x", "~~", "~/~", " ~", b"~/b", b"~", b"~x/y"]:
    print(repr(p), repr(posixpath.expanduser(p)))
print(repr(posixpath.expanduser(P("~/p"))), repr(posixpath.expanduser(P(b"~/p"))))
for h in ["", "/", "//", "///", "rel", "rel/", "/a//", "/a/b", "~", "/x\\"]:
    os.environ["HOME"] = h
    print(repr(h), [posixpath.expanduser(p) for p in ["~", "~/", "~/x", "~x", "~/../y"]], posixpath.expanduser(b"~/y"))
del os.environ["HOME"]
print(repr(posixpath.expanduser("~nosuchuserzz/x")), repr(posixpath.expanduser("x/~")), repr(posixpath.expanduser(b"~nosuchuserzz")))
for bad in [3, None, 1.5, ["~"]]:
    show("bad " + repr(bad), lambda: posixpath.expanduser(bad))

print("-- ntpath.expanduser")
paths = ["~", "~\\", "~/x", "~\\x\\y", "~bob", "~bob\\x", "~bob/x", "~me\\x", "x~", "", "~~", "~/", "~bob/", b"~\\b", b"~bob/b"]


def nt_line(label):
    print(label, [ntpath.expanduser(p) for p in paths])


nt_line("none")
os.environ["HOMEPATH"] = "\\Users\\me"
nt_line("homepath")
os.environ["HOMEDRIVE"] = "D:"
nt_line("homedrive")
os.environ["USERNAME"] = "me"
nt_line("username")
os.environ["USERPROFILE"] = "C:\\Users\\me\\"
nt_line("profile/")
os.environ["USERPROFILE"] = "C:\\Users\\me"
nt_line("profile")
os.environ["USERNAME"] = "bob"
nt_line("username bob")
os.environ["USERPROFILE"] = "C:\\Users\\other"
nt_line("profile other")
os.environ["USERPROFILE"] = "C:/Users/me"
os.environ["USERNAME"] = "me"
nt_line("slashes")
os.environ["USERPROFILE"] = ""
nt_line("empty")
os.environ["USERPROFILE"] = "C:\\"
nt_line("root")
os.environ["USERPROFILE"] = "me"
nt_line("relative")
del os.environ["USERNAME"]
os.environ["USERPROFILE"] = "C:\\Users\\me"
nt_line("no username")
del os.environ["USERPROFILE"]
nt_line("homepath again")
del os.environ["HOMEDRIVE"]
os.environ["HOMEPATH"] = "x"
nt_line("homepath alone")
print(repr(ntpath.expanduser(P("~\\p"))))
for bad in [3, None]:
    show("bad " + repr(bad), lambda: ntpath.expanduser(bad))
for k in ["HOMEPATH"]:
    os.environ.pop(k, None)

# ---- isreserved ----

print("-- ntpath.isreserved")
names = ["con", "CON", "con.txt", "con .txt", "con  ", "nul:", "NUL.tar.gz", "conin$", "CONOUT$.x", "conin", "com0", "com1", "COM9", "com10",
         "lpt1", "lpt\u00b9", "LPT\u00b2.txt", "com\u00b3", "com\u2074", "a.", "a ", ".", "..", "...", " ", "", "a:b", "a*b", "a?", "a\"b",
         "a<b", "a>b", "a|b", "a\x01b", "a\x1fb", "a\x7fb", "ok", "prn", "aux", "clock$", "c:\\con", "c:con", "\\\\server\\share\\con",
         "\\\\server\\con\\x", "a/b/nul", "a\\nul\\b", "a/./b", "a/../b", "x/.", "x/..", "x/ ", "c:\\", "c:", "\\\\?\\c:\\con", "//./nul",
         "a/b.", "con/", "dir\\", "conout$ ", " con", "con\u00a0", "x\\a:b", "ab:", "x:y:z", "con.", "con..txt", "CON .", "con\t", "nul .",
         "con . txt", "com1 .txt", "conin$ .x", "Con.Txt", "cOnOuT$", "lpt9.", "lpt0", "com\u00b9\u00b9", "\u00b9", "nul\\", "a\\con.b\\c",
         "\\\\?\\UNC\\s\\h\\nul", "\\\\.\\con", "c:/a/aux", "c:\\a\\ ", "c:\\a\\.", "c:\\a\\..", "x\x00"]
for n in names:
    show(repr(n), lambda: ntpath.isreserved(n))
print(ntpath.isreserved(b"con"), ntpath.isreserved(b"a:b"), ntpath.isreserved(b"x/a."), ntpath.isreserved(P("c:/con")), ntpath.isreserved(P(b"nul")))
for bad in [3, None]:
    show("bad " + repr(bad), lambda: ntpath.isreserved(bad))
print(hasattr(posixpath, "isreserved"))
alphabet = ["c", "o", "n", "u", "l", "p", "t", "a", "x", "1", "0", "\u00b9", "\u00b2", "4", "$", ".", " ", ":", "*", "\x01", "/", "\\", "i", "r"]
bits = []
for i in range(1500):
    word = "".join(rng.choice(alphabet) for k in range(rng.randint(0, 7)))
    if rng.random() < 0.4:
        word = rng.choice(["con", "nul", "com", "lpt", "aux", "prn", "conin$", "conout$"]) + word[:rng.randint(0, 3)]
    bits.append("1" if ntpath.isreserved(word) else "0")
for i in range(0, len(bits), 100):
    print("".join(bits[i:i + 100]))

# ---- expandvars, now that the environment is known ----

print("-- expandvars")
os.environ["SNIPPY_V"] = "vee"
os.environ["SNIPPY_W"] = "$SNIPPY_V"
for p in ["$SNIPPY_V", "${SNIPPY_V}", "$SNIPPY_V/x", "$NOPE_SNIPPY", "${NOPE}", "$", "${x", "$$SNIPPY_V", "a$SNIPPY_V.b", "$SNIPPY_W",
          "$SNIPPY_V$SNIPPY_V", "${SNIPPY_V}x", "$1", "%SNIPPY_V%", "x$", "${}", "$ {SNIPPY_V}"]:
    print(repr(p), repr(posixpath.expandvars(p)), repr(ntpath.expandvars(p)), repr(posixpath.expandvars(p.encode())))
for p in ["%SNIPPY_V%", "%NOPE%", "%%", "%x", "'%SNIPPY_V%'", "'$SNIPPY_V", "%SNIPPY_V%%SNIPPY_V%", "$$", "a-%SNIPPY_V%-b",
          "${SNIPPY_V}%", "%SNIPPY-V%"]:
    print(repr(p), repr(ntpath.expandvars(p)), repr(ntpath.expandvars(p.encode())))
