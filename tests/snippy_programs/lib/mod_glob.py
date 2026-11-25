# fnmatch and glob (the Snippy plan, part 5.3, step 6): the same output as CPython 3.14's on
# Linux, on every system. Paths found are printed with / and sorted, as the order a directory is
# listed in is the system's; names are matched in case (fnmatchcase) where the system would decide.
import fnmatch
import glob
import os

print("-- fnmatch")
for pat in ["*", "*.py", "a*b*c", "?x?", "[abc]", "[!abc]", "[a-z]", "[z-a]", "[]]", "[!]]", "[!]", "[", "[a-c-e]",
            "[a--b]", "[^x]", "[[x]", "[a&&b]", "[a~~b]", "[a|b]", "a.b+c(d)", "***x", "[-a]", "[a-]", "[\\]", "*a*b*", "x[*]y", "tab\there"]:
    print(repr(pat), repr(fnmatch.translate(pat)))
names = ["a.py", "b.PY", "c.txt", ".hidden.py", "abc", "a/b.py", "x*y", "]", "-", "^"]
for pat in ["*.py", "*", "?.*", "[ab]*", "[!a]*", "*/*", "x[*]y", "[]]", "[!]]", "[-a]", "[^x]", "a*", ".*"]:
    print(repr(pat), [n for n in names if fnmatch.fnmatchcase(n, pat)], fnmatch.filter(["abc", "xyz"], pat), fnmatch.filterfalse(["abc", "xyz"], pat))
print(fnmatch.fnmatch("abc", "a?c"), fnmatch.fnmatch("abc", "a?d"), fnmatch.fnmatchcase(b"abc", b"a*"), fnmatch.fnmatchcase(b"\xe9", b"?"))
print(fnmatch.fnmatchcase("a\nb", "a?b"), fnmatch.fnmatchcase("a\nb", "a*"), fnmatch.fnmatchcase("ABC", "abc"))
for bad in [lambda: fnmatch.fnmatchcase("a", b"a"), lambda: fnmatch.fnmatchcase(b"a", "a"), lambda: fnmatch.fnmatchcase(1, "a"),
            lambda: fnmatch.fnmatch(1, "a")]:
    try:
        print(bad())
    except TypeError as e:
        print("TypeError:", e)
print(sorted(fnmatch.__all__))

print("-- glob.translate")
for pat in ["*", "*.py", "**", "**/*.py", "src/**/*.py", "a/**", "**/x", "*/*/", ".hidden/*", "[ab]?/*.txt"]:
    for rec in (False, True):
        for hid in (False, True):
            print(repr(pat), rec, hid, repr(glob.translate(pat, recursive=rec, include_hidden=hid, seps="/")),
                  repr(glob.translate(pat, recursive=rec, include_hidden=hid, seps=("\\", "/"))))
print(glob.has_magic("a*"), glob.has_magic("ab"), glob.has_magic(b"a[b"), glob.escape("a*b?[c]"), glob.escape(b"x?"), glob.magic_check.pattern)

print("-- glob")
base = os.environ.get("TEMP") or os.environ.get("TMP") or os.environ.get("TMPDIR") or "/tmp"
work = os.path.join(base, "snippy-glob-%d" % os.getpid())
start = os.getcwd()
os.mkdir(work)
os.chdir(work)
made = ["a.py", "b.txt", ".hidden.py", "sub/x.py", "sub/y.txt", "sub/.h/z.py", "sub/deep/w.py", "e[1].txt", "sub/deep/more/v.py"]
for f in made:
    d = os.path.dirname(f)
    if d and not os.path.isdir(d):
        os.makedirs(d)
    open(f, "w").close()

def shown(paths):
    return sorted(p.replace(os.sep, "/") if isinstance(p, str) else p.replace(os.sep.encode(), b"/") for p in paths)

for pat in ["*", "*.py", "**", "**/*.py", "sub/*", "sub/**", "*/", "**/", "sub/**/*.py", "?.py", "[ab].*", "e[[]1].txt", ".*",
            "sub/.h/*", "sub/deep/*/v.py", "nothere", "sub", "sub/", "**/deep", "su?/x.py", "*/*.txt", "", "./*.py", "sub/../a.py"]:
    print(repr(pat), shown(glob.glob(pat)), shown(glob.glob(pat, recursive=True)), shown(glob.glob(pat, recursive=True, include_hidden=True)))
print(shown(glob.glob("*.py", root_dir="sub")), shown(glob.glob("**/*.py", root_dir="sub", recursive=True)), shown(glob.glob(b"sub/*.py")))
print(shown(glob.glob(os.path.join(work, "sub", "*.txt"))) == [os.path.join(work, "sub", "y.txt").replace(os.sep, "/")])
it = glob.iglob("sub/*.txt")
print(next(iter(it)).replace(os.sep, "/"), list(it), shown(glob.iglob("*.txt")))
for bad in [lambda: glob.glob("*", True), lambda: glob.glob(3), lambda: glob.glob()]:
    try:
        print(bad())
    except TypeError as e:
        print("TypeError:", e)
print(sorted(glob.__all__))

for f in made:
    os.remove(f)
for d in ["sub/deep/more", "sub/deep", "sub/.h", "sub"]:
    os.rmdir(d)
os.chdir(start)
os.rmdir(work)
print("done")
