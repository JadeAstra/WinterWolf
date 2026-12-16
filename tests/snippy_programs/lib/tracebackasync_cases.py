# Exception groups and chains as traceback writes them: the boxes a group is drawn in, members
# numbered, the limits on how many members and how deep, notes, causes and contexts inside groups,
# exceptions shared between members or chains (each written once, in the order CPython chooses),
# cycles, chain=False, limit; format_exception_only with messages of several lines, notes of all
# kinds, SyntaxError's lines, show_group; TracebackException's attributes and limits. Paths are cut
# to FILE; the carets CPython 3.13 on draws under part of a line are left out.
import io
import os
import re
import sys
import traceback

def short(text):
    text = text.replace(os.path.abspath(__file__), "FILE").replace(__file__, "FILE")
    return re.sub(r"^[ |]*[~^][~^ ]*\n", "", text, flags=re.M)

def show(title, e, **kw):
    print("==", title)
    print(short("".join(traceback.format_exception(e, **kw))), end="")

def tshow(title, e, **kw):
    print("==", title)
    print(short("".join(traceback.TracebackException.from_exception(e, **kw).format())), end="")

def parts(e, **kw):
    return [short(p) for p in traceback.format_exception(e, **kw)]

def r(e):
    try:
        raise e
    except BaseException as x:
        return x

def EG(msg, members):
    return ExceptionGroup(msg, members)

# ---- Shapes of groups ----
show("flat", EG("flat", [ValueError(1), TypeError(2)]))
show("nested last", EG("a", [EG("b", [ValueError(1)])]))
show("nested first", EG("a", [EG("b", [ValueError(1)]), TypeError(2)]))
show("three deep", EG("a", [ValueError(1), EG("b", [ValueError(1), EG("c", [KeyError(3)])])]))
show("nested middle", EG("a", [ValueError(1), EG("b", [KeyError(2), EG("c", [OSError(3)]), TypeError(4)]), ValueError(5)]))
show("base group", BaseExceptionGroup("base", [KeyboardInterrupt(), ValueError("v")]))
show("one member", EG("one", [ValueError()]))

def raiser():
    raise EG("in", [r(ValueError(1)), r(EG("deep", [r(KeyError(2))]))])

try:
    raiser()
except ExceptionGroup as g:
    caught = g
show("raised", caught)
show("raised limit 0", caught, limit=0)
show("raised limit 1", caught, limit=1)
show("raised limit -1", caught, limit=-1)
print(parts(caught))
print(len(parts(caught)), len(parts(caught, limit=0)))

# ---- Chains inside and around groups ----
e = ValueError("m"); e.__cause__ = TypeError("cause")
show("member with cause", EG("a", [e]))
e = ValueError("m"); e.__context__ = TypeError("ctx")
show("member with context", EG("a", [e, KeyError("k")]))
e = ValueError("m"); e.__context__ = EG("ctx", [TypeError("x")])
show("member with group context (last)", EG("a", [e]))
e = ValueError("m"); e.__context__ = EG("ctx", [TypeError("x")])
show("member with group context (first)", EG("a", [e, KeyError("k")]))
e = ValueError("m"); e.__context__ = TypeError("hidden"); e.__suppress_context__ = True
show("member with suppressed context", EG("a", [e]))
g = EG("a", [ValueError(1)]); g.__cause__ = EG("c", [KeyError(2)])
show("group caused by group", g)
g = EG("a", [ValueError(1)]); g.__context__ = OSError("before")
show("group with context", g)
show("group with context, chain=False", g, chain=False)
e = ValueError("m"); e.__cause__ = TypeError("cause")
show("member with cause, chain=False", EG("a", [e]), chain=False)

def during():
    try:
        raiser()
    except ExceptionGroup:
        raise TypeError("after")

try:
    during()
except TypeError as t:
    show("raised while handling a group", t)

def from_group():
    try:
        1 / 0
    except ZeroDivisionError as z:
        raise EG("from", [r(KeyError("k")), z]) from z

try:
    from_group()
except ExceptionGroup as g:
    show("group from its own member", g)

# ---- Notes and messages ----
g = EG("a", [r(ValueError("multi\nline"))])
g.add_note("note1\nnote2")
g.add_note("")
g.add_note("trailing\n")
show("notes and lines", g)
print(parts(g))
g = EG("m\nn", [ValueError("x")])
g.__notes__ = ("tuple note", 7)
show("group message of two lines", g)
m = ValueError("noted"); m.add_note("member note")
show("member notes", EG("a", [m, EG("b", [m])]))
class Loud(ExceptionGroup):
    def __str__(self):
        return "loud!"
show("group subclass with __str__", Loud("q", [ValueError(1)]))
class Quiet(Exception):
    def __str__(self):
        return ""
show("member with empty str", EG("a", [Quiet("x"), ValueError("")]))
class Broken(Exception):
    def __str__(self):
        raise RuntimeError("no")
show("member whose str fails", EG("a", [Broken()]))

# ---- Limits ----
for n in (15, 16, 17, 30):
    show(f"{n} members", EG("w", [ValueError(i) for i in range(n)]))
for w in (0, 1, 2):
    tshow(f"max_group_width={w}", EG("w", [ValueError(i) for i in range(4)]), max_group_width=w)
for levels in (9, 10, 11, 12):
    deep = ValueError("bottom")
    for level in range(levels):
        deep = EG(f"level {level}", [deep])
    show(f"{levels} levels", deep)
nest = EG("w", [EG("x", [ValueError(1)]), EG("y", [EG("z", [ValueError(2)])]), KeyError(3)])
for d in (0, 1, 2, 3):
    tshow(f"max_group_depth={d}", nest, max_group_depth=d)
h = EG("h", [ValueError(1)]); h.__cause__ = KeyError("hc")
tshow("cut group keeps its chain", EG("g", [h, TypeError(2)]), max_group_depth=1)
m = TypeError("m"); m.__context__ = EG("ctxg", [ValueError(1)])
tshow("cut group in a context", EG("g", [m]), max_group_depth=1)
tshow("width and depth", EG("g", [EG("h", [ValueError(i) for i in range(5)]) for j in range(3)]), max_group_width=2, max_group_depth=2)

# ---- Shared exceptions and cycles ----
v = ValueError("same")
show("same member twice", EG("dup", [v, v]))
c = KeyError("c")
a = ValueError("a"); a.__cause__ = c
b = TypeError("b"); b.__cause__ = c
show("shared cause", EG("shared", [a, b]))
c = KeyError("c")
ms = [ValueError(i) for i in range(3)]
for x in ms:
    x.__cause__ = c
show("three share a cause", EG("g", ms))
c = KeyError("c")
X = OSError("X"); X.__cause__ = c
a = ValueError("a"); a.__cause__ = c
g = EG("g", [a]); g.__cause__ = X
show("group's cause and member share", g)
m = ValueError("m")
g = EG("g", [m]); g.__cause__ = m
show("member is also the cause", g)
m1 = ValueError("m1"); m2 = TypeError("m2"); m1.__cause__ = m2
show("sibling as cause", EG("g", [m1, m2]))
m1 = ValueError("m1"); m2 = TypeError("m2"); m2.__cause__ = m1
show("sibling as cause, later", EG("g", [m1, m2]))
c = KeyError("c")
a = ValueError("a"); a.__cause__ = c
b = TypeError("b"); b.__context__ = c
show("cause and context share", EG("g", [a, b]))
c = KeyError("c")
a = ValueError("a"); a.__cause__ = c
b = TypeError("b"); b.__cause__ = c
show("shared across nesting", EG("g", [EG("h", [a]), b]))
show("shared across nesting, other order", EG("g", [b, EG("h", [a])]))
c = KeyError("c")
a2 = ValueError("a2"); a2.__cause__ = c
a = ValueError("a"); a.__cause__ = a2
b = TypeError("b"); b.__cause__ = c
show("shared deep in a chain", EG("g", [a, b]))
d = OSError("d")
a = ValueError("a"); a.__cause__ = KeyError("c"); a.__context__ = d
b = TypeError("b"); b.__context__ = d
show("suppressed context shared (compact)", EG("g", [b, a]))
tshow("suppressed context shared (not compact)", EG("g", [b, a]))
tshow("suppressed context shared (not compact, other order)", EG("g", [a, b]))
c = KeyError("c")
ms = [ValueError(i) for i in range(4)]
for x in ms:
    x.__cause__ = c
tshow("hidden members share a cause", EG("g", ms), max_group_width=2)
z = KeyError("z")
c1 = ValueError("c1"); c1.__cause__ = z
c2 = TypeError("c2"); c2.__cause__ = z
e = OSError("e"); e.__cause__ = c1; e.__context__ = c2
tshow("cause and context share (not compact)", e)
tshow("cause and context share (compact)", e, compact=True)
z = KeyError("z")
ctx = OSError("ctx"); ctx.__cause__ = z
mem = ValueError("mem"); mem.__cause__ = z
g = EG("g", [mem]); g.__context__ = ctx
tshow("group context and member share", g)
g = EG("g", [ValueError(1)])
x = TypeError("x"); x.__context__ = g
g2 = EG("g2", [x])
g.__context__ = g2
show("cycle through groups", g2)
a = ValueError("a"); b = TypeError("b"); a.__context__ = b; b.__context__ = a
show("cycle of contexts", a)
a = ValueError("a"); a.__cause__ = a
show("own cause", a)
inner = ValueError("inner")
g = EG("g", [inner]); inner.__context__ = g
show("member's context is the group", g)

# ---- print_exception, format_exc, print_exc ----
out = io.StringIO()
traceback.print_exception(caught, file=out)
print(short(out.getvalue()), end="")
out = io.StringIO()
traceback.print_exception(caught, limit=0, file=out, chain=False)
print(short(out.getvalue()), end="")
try:
    raiser()
except ExceptionGroup:
    print(short(traceback.format_exc()), end="")
    print(short(traceback.format_exc(limit=0)), end="")
    out = io.StringIO()
    traceback.print_exc(file=out)
    print(len(short(out.getvalue()).splitlines()))

# ---- format_exception_only ----
for e in [ValueError("a\nb"), ValueError("a\n"), ValueError("\n"), ValueError(""), ValueError("x\r\ny"),
          KeyError("a\nb"), ValueError(1, 2), KeyError(), KeyError(1, 2), OSError(2, "No such", "f"),
          Quiet(), Broken(), ValueError("\n\nx\n\n")]:
    print(traceback.format_exception_only(e))
e = r(ValueError("m\nn")); e.add_note("n1\nn2"); e.add_note("n3\n"); e.__notes__.append(5)
print(traceback.format_exception_only(e))
print(parts(e))
for n in ["s", 5, {1: 2}, b"ab", ["a\nb", "c"], [], None, ("x",), range(2), 3.5]:
    e = ValueError("x"); e.__notes__ = n
    print(repr(n), traceback.format_exception_only(e))
class BadRepr:
    def __repr__(self):
        raise RuntimeError
class BadStr:
    def __str__(self):
        raise RuntimeError
e = ValueError("x"); e.__notes__ = BadRepr()
print(traceback.format_exception_only(e))
e = ValueError("x"); e.__notes__ = [BadStr(), "ok"]
print(traceback.format_exception_only(e))
class Mod(Exception):
    pass
Mod.__module__ = "pkg.mod"
class Outer:
    class Inner(Exception):
        pass
print(traceback.format_exception_only(Mod("m")), traceback.format_exception_only(Outer.Inner("i")))
print(traceback.format_exception_only(None), traceback.format_exception_only(ValueError, None))
print(traceback.format_exception_only(ValueError, ValueError(3)))
print(traceback.format_exception_only(type(e), e))
try:
    traceback.format_exception_only(5)
except Exception as ex:
    print("not an exception")

g = r(EG("m\nn", [r(ValueError("a\nb")), ValueError("x")]))
g.add_note("gn1\ngn2"); g.add_note("")
print(traceback.format_exception_only(g))
print(traceback.format_exception_only(g, show_group=True))
inner_noted = ValueError("m\nn"); inner_noted.add_note("n1")
print(traceback.format_exception_only(EG("o", [EG("i", [ValueError(1)]), inner_noted]), show_group=True))
deep = ValueError("bottom")
for level in range(4):
    deep = EG(f"level {level}", [deep, KeyError(level)])
print(traceback.format_exception_only(deep, show_group=True))
print(traceback.format_exception_only(EG("w", [ValueError(i) for i in range(17)]), show_group=True))
print(traceback.format_exception_only(ValueError("plain"), show_group=True))

# ---- SyntaxError's lines ----
try:
    compile("x y", "<s>", "exec")
except SyntaxError as e:
    print(traceback.format_exception_only(e))
for args in [("msg",), (), ("msg", ("f.py", 3, 2, "abc def\n", 3, 5)), ("msg", ("f.py", 3, None, None)),
             ("msg\nmore", ("f.py", 3, 2, "  abc def")), (None, ("f", 1, 1, "x")), ("m", (None, 2, 1, "x")),
             ("m", ("f", 2, 0, "xyz")), ("m", ("f", 2, 9, "xyz")), ("m", ("f", 2, 4, "xyz")),
             ("m", ("f", 2, 2, "x\tyz", 2, 4)), ("m", ("f", 2, 2, "xyz", 3, 4)), ("m", ("f", 2, 2, "xyz\n\n", 2, 2)),
             ("m", ("f", 2, 5, "   \tabc", 2, 7)), ("m", ("f", 2, 3, "ab\fcd", 2, 4))]:
    print(traceback.format_exception_only(SyntaxError(*args)))
print(traceback.format_exception_only(IndentationError("bad", ("f.py", 1, 1, "x"))))
s = SyntaxError("m", ("f", 2, 2, "xyz", 2, 3)); s.add_note("note")
print(traceback.format_exception_only(s))
show("syntax error in a group", EG("g", [SyntaxError("m", ("f", 2, 2, "xyz", 2, 3)), ValueError(1)]))

# ---- TracebackException ----
g = r(EG("tg", [r(ValueError(1)), EG("sub", [KeyError(2)])]))
g.add_note("tn")
te = traceback.TracebackException.from_exception(g)
print(te.exc_type_str, te.exc_type_qualname, te.exc_type_module, str(te), len(te.stack))
print(len(te.exceptions), [x.exc_type_str for x in te.exceptions], te.exceptions[0].exceptions, len(te.exceptions[1].exceptions))
print(te.__notes__, te.__cause__, te.__context__, te.__suppress_context__, te.max_group_width, te.max_group_depth)
print(short("".join(te.format())), end="")
print(short("".join(te.format(chain=False))), end="")
print(list(te.format_exception_only()), list(te.format_exception_only(show_group=True)))
print(te == traceback.TracebackException.from_exception(g), te.exceptions[0] == te.exceptions[0])
out = io.StringIO()
te.print(file=out)
print(len(short(out.getvalue())), out.getvalue() == "".join(te.format()))
te2 = traceback.TracebackException(type(g), g, g.__traceback__, max_group_width=1, max_group_depth=1, limit=0)
print(short("".join(te2.format())), end="")
try:
    during()
except TypeError as t:
    te3 = traceback.TracebackException.from_exception(t)
    print(te3.__context__.exc_type_str, te3.__cause__, len(te3.__context__.exceptions))
    print(short("".join(te3.format())), end="")
print(traceback.TracebackException.from_exception(ValueError("v")).exceptions)
te4 = traceback.TracebackException.from_exception(SyntaxError("m", ("f", 2, 2, "xyz", 2, 3)))
print(te4.filename, te4.lineno, te4.text, te4.offset, te4.end_offset, te4.msg, list(te4.format_exception_only()))
