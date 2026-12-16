# An exception group nothing catches, written where sys.stderr now points (here to standard
# output, paths cut to FILE and carets left out): its box, members raised in their own frames, a
# member with a cause, a group in a member's context, notes, a cause before the group.
import os
import re
import sys

class ToOut:
    def write(self, s):
        s = s.replace(os.path.abspath(__file__), "FILE").replace(__file__, "FILE")
        sys.stdout.write(re.sub(r"^[ |]*[~^][~^ ]*\n", "", s, flags=re.M))
    def flush(self):
        pass

def r(e):
    try:
        raise e
    except BaseException as x:
        return x

def deep(n):
    if n == 0:
        raise KeyError("deep")
    deep(n - 1)

def caught(f, *a):
    try:
        f(*a)
    except BaseException as x:
        return x

m = r(ValueError("member\nof two lines"))
m.__cause__ = r(TypeError("its cause"))
c = ValueError("with context")
c.__context__ = ExceptionGroup("context group", [OSError("o"), r(KeyError("k"))])
g = ExceptionGroup("top", [m, caught(deep, 6), ExceptionGroup("inner", [c]), ZeroDivisionError("z")])
g.add_note("a note\nof two lines")
print("before")
sys.stderr = ToOut()
try:
    raise RuntimeError("the cause")
except RuntimeError as cause:
    raise g from cause
