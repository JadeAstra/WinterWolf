# Exception groups as traceback draws them (CPython 3.11 on): a box for the group, a numbered one
# for each member, deeper for a group in a group, members raised with their own tracebacks, notes,
# a cause before the group, the 15 members a box shows and the depth it goes to. Paths are cut to
# FILE; the carets CPython 3.13 on draws under part of a line are left out (Snippy keeps no
# column ranges for them).
import os
import re
import sys
import traceback

def short(text):
    text = text.replace(os.path.abspath(__file__), "FILE").replace(__file__, "FILE")
    return re.sub(r"^[ |]*[~^][~^ ]*\n", "", text, flags=re.M)

def boom(n):
    raise ValueError(f"bad {n}")

def collect():
    errors = []
    for n in range(2):
        try:
            boom(n)
        except ValueError as e:
            errors.append(e)
    inner = ExceptionGroup("inner", [TypeError("t"), KeyError("k")])
    raise ExceptionGroup("outer", errors + [inner])

try:
    collect()
except ExceptionGroup as eg:
    eg.add_note("a note")
    print(short("".join(traceback.format_exception(eg))), end="")
    parts = traceback.format_exception(eg)
    print(len(parts), short(parts[0]), end="")

try:
    try:
        raise OSError("disk")
    except OSError as o:
        raise BaseExceptionGroup("base", [KeyboardInterrupt(), o]) from o
except BaseExceptionGroup as g:
    out = []
    class Sink:
        def write(self, s):
            out.append(s)
    traceback.print_exception(g, file=Sink())
    print(short("".join(out)), end="")

# More members than a box shows, and groups deeper than it draws.
many = ExceptionGroup("many", [ValueError(i) for i in range(17)])
print(short("".join(traceback.format_exception(many))), end="")
deep = ValueError("bottom")
for level in range(12):
    deep = ExceptionGroup(f"level {level}", [deep])
print(short("".join(traceback.format_exception(deep))), end="")

# Not chained: the group alone.
try:
    try:
        1 / 0
    except ZeroDivisionError:
        raise ExceptionGroup("while", [TypeError("x")])
except ExceptionGroup as e:
    print(short("".join(traceback.format_exception(e, chain=False))), end="")

raise ExceptionGroup("uncaught", [ValueError(1), TypeError(2)])
