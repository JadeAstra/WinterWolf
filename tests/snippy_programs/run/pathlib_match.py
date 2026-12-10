# pathlib's match and full_match over random paths and patterns, checked against CPython, for
# PurePosixPath and PureWindowsPath: *, ?, [..], [!..], **, anchors, case_sensitive, hidden
# names, and the errors of empty patterns.
import random
import sys
from pathlib import PurePosixPath, PureWindowsPath

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 7)
P, W = PurePosixPath, PureWindowsPath

NAMES = ["a", "b", "A", "ab", "a.py", "B.PY", ".h", ".h.py", "x.tar.gz", "c", "d.txt", "[x]", "*", "a b", "\u00e9.py"]
PIECES = ["*", "?", "**", "a", "*.py", "*.PY", "[ab]", "[!a]*", "?.*", ".*", "*.*", "[a-c]", "[]x]", "[!]]", "a*", "*b",
          "x.*.gz", "**.py", "*.tar.*", "[*]", "[?]", "\u00e9*", "?b", "[x]"]
HEADS = ["", "", "", "/", "c:/", "C:\\", "//s/h/", "\\\\S\\H\\", "c:"]

def rand_path():
    return rng.choice(HEADS) + "/".join(rng.choice(NAMES) for i in range(rng.randint(0, 4)))

def rand_pattern():
    head = rng.choice(HEADS) if rng.random() < 0.25 else ""
    tail = rng.choice(["", "", "", "/", "\\"])
    return head + rng.choice(["/", "/", "\\", "//"]).join(rng.choice(PIECES) for i in range(rng.randint(1, 4))) + tail

def attempt(f):
    try:
        return f()
    except Exception as e:
        return type(e).__name__ + ": " + str(e)

for i in range(700):
    cls = rng.choice([P, W])
    path = rand_path()
    pat = rand_pattern()
    p = cls(path)
    cs = rng.choice([None, True, False])
    if cs is None:
        print(cls.__name__[4], repr(path), repr(pat), attempt(lambda: p.match(pat)), attempt(lambda: p.full_match(pat)))
    else:
        print(cls.__name__[4], repr(path), repr(pat), cs, attempt(lambda: p.match(pat, case_sensitive=cs)),
              attempt(lambda: p.full_match(pat, case_sensitive=cs)))

print("-- fixed")
for path, pat in [("a/b/c.py", "**/*.py"), ("a/b/c.py", "*.py"), ("a/b/c.py", "a/**"), ("a", "**"), ("", "**"), ("", ""), ("", "*"),
                  ("a/b", "a/**/b"), ("a/b", "a/**/**/b"), ("a/x/y/b", "a/**/b"), ("/a/b", "/**"), ("/a/b", "**"), ("a/b", "**/"),
                  ("a", "."), ("a", "./a"), ("a/b", "a/./b"), ("a/b", "a/../b"), (".", "."), ("a", "a/"), ("a/b", "*/"), ("a/b", "**/b/"),
                  ("a/.h", "a/*"), ("a/.h", "a/.*"), ("/a/b/c.py", "/b/*.py"), ("/a/b/c.py", "/*/*/*.py"), ("a/b", "a//b")]:
    for cls in (P, W):
        print(cls.__name__[4], repr(path), repr(pat), attempt(lambda: cls(path).match(pat)), attempt(lambda: cls(path).full_match(pat)),
              attempt(lambda: cls(path).match(cls(pat))), attempt(lambda: cls(path).full_match(cls(pat))))
print(attempt(lambda: P("a").match(3)), attempt(lambda: P("a").full_match(None)), attempt(lambda: P("a").match()),
      attempt(lambda: P("a").match("a", True)), attempt(lambda: P("a").match(path_pattern="a")), attempt(lambda: P("a").full_match(pattern="a")),
      attempt(lambda: W("A").match(P("a"))), attempt(lambda: P("a").match(W("a"))))
