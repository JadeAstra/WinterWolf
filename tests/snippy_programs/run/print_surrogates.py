# Lone surrogates written to sys.stdout (an error, none of the text written) and sys.stderr
# (backslashreplace), print writing its parts one by one, and sys.stdout set to None. (Standard
# output's surrogates here are below \udc80: under the C.UTF-8 locale CPython's stdout lets
# \udc80-\udcff out as bytes.)
import contextlib
import io
import sys

for s in ("a\ud800b", "\udbff", "x\U0001F600\udc00", "\ud83d\ude00"):
    try:
        print(s)
    except UnicodeEncodeError as e:
        print("print", e, e.encoding, e.start, e.end, ascii(e.object), e.reason)
    try:
        n = sys.stdout.write(s + "\n")
        print("wrote", n)
    except UnicodeEncodeError as e:
        print("write", e)
    print(s, file=sys.stderr)
    sys.stderr.write(s + "|\udcff\n")
for args, kw in ((("ok", "\ud800", "end"), {}), (("a", "b"), {"sep": "\ud801"}), (("a",), {"end": "\ud802\n"}),
                 (("x", "y"), {"sep": "-", "end": "!\n", "flush": True}), (("p", "\ud803q"), {"file": None})):
    try:
        print(*args, **kw)
    except UnicodeEncodeError as e:
        print()
        print("multi", e)
print("\ud800\udcff", file=sys.stderr, end="#\n")
b = io.StringIO()
print("\ud800", "\udcff", file=b)
print(ascii(b.getvalue()))
try:
    sys.stdout.writelines(["one\n", "t\ud800wo\n", "three\n"])
except UnicodeEncodeError as e:
    print("writelines", e)
print(sys.stderr.errors, sys.stdout.encoding)

saved = sys.stdout
sys.stdout = None
print("not shown")
print("not shown either", flush=True, sep="-")
sys.stdout = saved
print("back")
with contextlib.redirect_stdout(None):
    print("silenced")
print("after", sys.stdout is saved)
