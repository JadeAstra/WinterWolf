# Deferred annotations (PEP 649 and 749) and annotationlib's formats: what __annotate__ gives for
# classes, functions and modules, names not defined yet, annotations inside if and loops, the
# VALUE, FORWARDREF and STRING formats and how often each runs the annotations (their side
# effects counted), call_annotate_function with the compiler's functions and with our own,
# get_annotations with every argument, annotations_to_string, type_repr and
# get_annotate_from_class_namespace, and their errors.
import annotationlib
from annotationlib import Format, ForwardRef, get_annotations, call_annotate_function, call_evaluate_function
import sys
import functools
import re

V, VF, F, S = Format.VALUE, Format.VALUE_WITH_FAKE_GLOBALS, Format.FORWARDREF, Format.STRING


def scrub(s):
    return re.sub(r" at 0x[0-9a-f]+", "", str(s))


def err(f):
    try:
        r = f()
        print("  ->", scrub(r))
    except Exception as e:
        print("  !", type(e).__name__ + ":", scrub(e))


def show(o, fmt=F, **kw):
    try:
        d = get_annotations(o, format=fmt, **kw)
        print("  {")
        for k, v in d.items():
            print("   ", k, scrub(repr(v)), getattr(v, "__extra_names__", None) if isinstance(v, ForwardRef) else "")
        print("  }")
    except BaseException as e:
        print("  !", type(e).__name__ + ":", scrub(e))


def tick(label, x=None):
    print("    tick", label, type(x).__name__)
    return x


def boom(exc, x=None):
    print("    boom", exc.__name__, type(x).__name__)
    raise exc("b")


print("-- Format")
print(list(Format), [int(f) for f in Format], Format(2).name, Format["STRING"], Format.VALUE == 1, isinstance(Format.STRING, int))
print(repr(Format.FORWARDREF), str(Format.FORWARDREF), Format.FORWARDREF.value, Format.__module__, Format.__name__)
err(lambda: Format(5))
err(lambda: Format(0))

print("-- class annotations")


class A:
    a: int
    b: "str"
    c: list[int] = []
    d: tick("d", dict)


print(sorted(k for k in A.__dict__ if "annot" in k))
print(A.__annotations__)
print(sorted(k for k in A.__dict__ if "annot" in k))
print(A.__annotations__ is A.__annotations__, type(A.__annotate__).__name__, A.__annotate__.__name__, A.__annotate__.__qualname__)
print(A.__annotate__(1) == A.__annotations__, A.__annotate__(V) is A.__annotations__)
err(lambda: A.__annotate__(2))
err(lambda: A.__annotate__(3))
err(lambda: A.__annotate__(4))
err(lambda: A.__annotate__(5))
err(lambda: A.__annotate__(0))
err(lambda: A.__annotate__())
err(lambda: A.__annotate__(1, 2))
show(A, V)
show(A, F)
show(A, S)

print("-- functions")


def f1(a: int, b: "str" = "x", *args: tick("args", tuple), c: list[int], **kw: bool) -> None:
    pass


print(f1.__annotations__)
print(f1.__annotate__.__name__, f1.__annotate__.__qualname__)
show(f1, S)
show(f1, F)


def outer():
    T = int

    def inner(x: T, y: list[T], z: Later) -> T:
        pass
    return inner


inner = outer()
print(inner.__annotate__.__qualname__)
err(lambda: inner.__annotations__)
show(inner, F)
show(inner, S)


class Later:
    pass


print(inner.__annotations__)


class M:
    def meth(self, x: "M", y: int = 0) -> "list[M]":
        pass

    @staticmethod
    def st(x: int) -> str:
        pass

    @classmethod
    def cm(cls, x: Undefined1) -> None:
        pass

    @property
    def pr(self) -> int:
        return 1


print(M.meth.__annotations__, M.st.__annotations__, M.pr.fget.__annotations__)
err(lambda: M.cm.__annotations__)
show(M.cm, F)
show(M().meth, S)
lam = lambda x: x
print(lam.__annotations__, lam.__annotate__)


def plain():
    pass


print(plain.__annotations__, plain.__annotate__, get_annotations(plain), get_annotations(plain, format=S))

print("-- conditional annotations")
flag = False


class Cond:
    a: int
    if flag:
        b: Undef1
    c: Undef2
    if not flag:
        d: str
    for i in range(2):
        e: int
    while False:
        f: int
    try:
        g: int
    except Exception:
        h: int
    with open(__file__) as fh:
        j: bytes
    match 3:
        case 3:
            k: float
        case _:
            l: complex


show(Cond, F)
show(Cond, S)
err(lambda: Cond.__annotations__)

print("-- side effects: how often each format runs the annotations")
for exc in [NameError, AttributeError, TypeError, ZeroDivisionError, KeyError, Exception]:
    print(exc.__name__)

    class A1:
        a: tick("a", int)
        b: boom(exc)
        c: tick("c", int)
    show(A1)

    class B1:
        a: tick("a", Undef)
        b: boom(exc, Undef)
        c: tick("c", int)
    show(B1)
for exc in [NameError, TypeError]:
    class A2:
        a: tick("a", int)
        b: boom(exc)
    print("string", exc.__name__)
    show(A2, S)


class Fine:
    a: tick("a", int)
    b: tick("b", list[str])


print("fine string")
show(Fine, S)
print("fine forwardref")
show(Fine, F)
print("fine value")
show(Fine, V)


class Partly:
    a: tick("a", int)
    b: tick("b", Undef)


print("partly forwardref")
show(Partly, F)
print("partly string")
show(Partly, S)
print("partly call_annotate_function")
print(call_annotate_function(Partly.__annotate__, F))
print(call_annotate_function(Partly.__annotate__, S))
print(call_annotate_function(Partly.__annotate__, F, owner=Partly))


class Zero:
    a: int
    b: 1 / 0


show(Zero, F)
show(Zero, S)
show(Zero, V)


class Mixed:
    a: int
    b: len(Undef)
    c: Undef2
    d: list[int]
    e: Undef3[int, str]
    f: dict[str, Undef4]
    g: len(int)
    h: int.nope
    i: Undef5.attr[int]


show(Mixed, F)
show(Mixed, S)

print("-- annotate functions of our own")


def ann(format):
    print("    ann called", format)
    if format > 2:
        raise NotImplementedError
    return {"a": int, "b": list[str]}


def ann2(format):
    print("    ann2 called", format)
    if format > 1:
        raise NotImplementedError
    return {"a": int, "b": "x", "c": None}


def ann3(format):
    print("    ann3 called", format)
    if format == 1:
        return {"a": Undefined}
    raise NotImplementedError


def ann4(format):
    print("    ann4 called", format)
    return {"f": format}


def ann5(format):
    return [1, 2]


for a in (ann, ann2, ann3, ann4, ann5):
    for fmt in (1, 2, 3, 4):
        print(a.__name__, fmt)
        err(lambda: call_annotate_function(a, fmt))
err(lambda: call_annotate_function(ann, 0))
err(lambda: call_annotate_function(ann, 5))
err(lambda: call_annotate_function(ann, "x"))
err(lambda: call_annotate_function(ann4, V, owner=int))
err(lambda: call_annotate_function(ann4))
err(lambda: call_annotate_function(ann4, 1, 2))
err(lambda: call_annotate_function(3, 1))
err(lambda: call_annotate_function(ann4, 1, bogus=2))


class P:
    pass


P.__annotate__ = ann3
for fmt in (1, 3, 4):
    print("P", fmt)
    show(P, fmt)

print("-- setting and deleting")


class SetIt:
    a: int


print(SetIt.__annotations__)
SetIt.__annotate__ = ann4
print(SetIt.__annotations__, SetIt.__annotate__ is ann4)
err(lambda: setattr(SetIt, "__annotate__", 3))
SetIt.__annotate__ = None
print(SetIt.__annotations__, SetIt.__annotate__)
SetIt.__annotations__ = {"w": 1}
print(SetIt.__annotations__, SetIt.__annotate__)
show(SetIt, S)
show(SetIt, F)
del SetIt.__annotations__
print(SetIt.__annotate__, SetIt.__annotations__)
SetIt.__annotations__ = {"z": int, "y": "list[int]", "x": list[int], "u": ...}
show(SetIt, S)


def g(a: int):
    pass


g.__annotations__ = {"k": list[int]}
print(g.__annotate__, g.__annotations__)
show(g, S)
g.__annotate__ = ann4
print(g.__annotations__)
err(lambda: setattr(g, "__annotations__", 5))
err(lambda: setattr(g, "__annotate__", 5))
del g.__annotations__
print(g.__annotations__, g.__annotate__)

print("-- get_annotations")
err(lambda: get_annotations(3))
err(lambda: get_annotations("abc"))
err(lambda: get_annotations(None))
err(lambda: get_annotations(A, format=7))
err(lambda: get_annotations(A, format=0))
err(lambda: get_annotations(A, format=VF))
err(lambda: get_annotations(A, format=S, eval_str=True))
err(lambda: get_annotations(A, format=F, eval_str=True))
err(lambda: get_annotations(A, V))
err(lambda: get_annotations())
err(lambda: get_annotations(A, bogus=1))
print(get_annotations(len), get_annotations(int), get_annotations(P.__init__), get_annotations(functools.partial(f1)))


class Strs:
    a: "int"
    b: "list[Strs]"
    c: "X"
    d: int
    X = float


print(get_annotations(Strs, eval_str=True))
print(get_annotations(Strs, eval_str=True, locals={"X": bytes}))
print(get_annotations(Strs, eval_str=True, globals={"Strs": 1, "int": 2, "list": list}))
err(lambda: get_annotations(Strs, eval_str=True, globals={}, locals={}))


def fs(a: "int", b: "Strs", c: 3) -> "None":
    pass


print(get_annotations(fs, eval_str=True))


@functools.wraps(fs)
def wrapper(*args):
    pass


print(get_annotations(wrapper), get_annotations(wrapper, eval_str=True))


class Gen[T]:
    a: "T"
    b: "list[T]"


print(get_annotations(Gen, eval_str=True))


def gf[T](x: "T") -> "list[T]":
    pass


print(get_annotations(gf, eval_str=True))


class Obj:
    __annotations__ = {"q": "int"}


print(get_annotations(Obj()), get_annotations(Obj(), eval_str=True))


class BadAnn:
    @property
    def __annotations__(self):
        return [1]


err(lambda: get_annotations(BadAnn()))


class BadAnnotate:
    def __annotate__(self, fmt):
        return 5


err(lambda: get_annotations(BadAnnotate()))


class NoneAnn:
    pass


na = NoneAnn()
na.__annotations__ = None
err(lambda: get_annotations(na))
err(lambda: get_annotations(na, format=S))


class K2:
    __annotations__ = {"b": "x", "c": list[int]}

    def __annotate__(self, f):
        print("    K2 annotate", f)
        return {"a": f}


for fmt in (1, 3, 4):
    err(lambda: get_annotations(K2(), format=fmt))


def ann6(f):
    print("    ann6", f)
    raise NotImplementedError


def ann7(f):
    print("    ann7", f)
    if f == 2:
        return {"a": int}
    raise NotImplementedError


def ann9(f):
    print("    ann9", f)
    if f <= 2:
        return 5
    raise NotImplementedError


for fmt in (1, 3, 4, 0, 5):
    err(lambda: call_annotate_function(ann6, fmt))
for fmt in (1, 3, 4):
    err(lambda: call_annotate_function(ann7, fmt))
for fmt in (1, 3):
    err(lambda: call_annotate_function(ann9, fmt))

print("-- modules")
m = sys.modules[__name__]
x1: int
x2: "list[int]"
x3: Undefined_m
if flag:
    x4: str
print(sorted(k for k in get_annotations(m, format=S).items()))
fwd = get_annotations(m, format=F)
print(sorted(fwd), fwd["x1"], fwd["x2"], type(fwd["x3"]).__name__, fwd["x3"].__forward_arg__, fwd["x3"].__owner__ is m)
err(lambda: m.__annotations__)
print(type(m.__annotate__).__name__, m.__annotate__.__name__, m.__annotate__.__qualname__)
Undefined_m = complex
print(sorted(m.__annotations__.items(), key=str))
d = {}
d["k"]: int
try:
    undefined_thing.attr: int
except NameError as e:
    print("NameError", e)
(paren): int
print(sorted(m.__annotations__))

print("-- annotations_to_string, type_repr, get_annotate_from_class_namespace")
print(annotationlib.annotations_to_string({"a": int, "b": "str", "c": list[int], "d": None, "e": ..., "f": 3, "g": A, "h": len, "i": [int], "j": int | None, "k": type(None)}))
err(lambda: annotationlib.annotations_to_string([1]))
err(lambda: annotationlib.annotations_to_string(3))
for v in [int, A, ..., None, len, f1, [1], "s", 3, list[int], int | str, type(None), A.meth if False else M.meth, sys, Format, Format.VALUE, (1, ...), print, dict.get, type]:
    print(" ", annotationlib.type_repr(v))
print(annotationlib.get_annotate_from_class_namespace({"__annotate__": 1}),
      annotationlib.get_annotate_from_class_namespace({"__annotate_func__": 2}),
      annotationlib.get_annotate_from_class_namespace({"__annotate__": 1, "__annotate_func__": 2}),
      annotationlib.get_annotate_from_class_namespace({}))
err(lambda: annotationlib.get_annotate_from_class_namespace(3))
err(lambda: annotationlib.get_annotate_from_class_namespace([]))


class Meta(type):
    def __new__(mcls, name, bases, ns):
        an = annotationlib.get_annotate_from_class_namespace(ns)
        print("  meta sees", name, sorted(k for k in ns if "annot" in k), an is not None)
        if an is not None:
            print("  ", an(1), call_annotate_function(an, S))
        return super().__new__(mcls, name, bases, ns)


class WithMeta(metaclass=Meta):
    z: int
    y: "Later"


class NoAnnMeta(metaclass=Meta):
    pass


print(WithMeta.__annotations__)

print("-- call_evaluate_function")
type Al = list[Undef_al]
err(lambda: Al.__value__)
ev = Al.evaluate_value
print(type(ev).__name__)
err(lambda: call_evaluate_function(ev, V))
err(lambda: call_evaluate_function(ev, F))
err(lambda: call_evaluate_function(ev, S))
err(lambda: call_evaluate_function(ev, VF))
err(lambda: call_evaluate_function(lambda f: f, S))
err(lambda: call_evaluate_function(lambda f: int, S))


def evl(f):
    if f > 1:
        raise NotImplementedError
    return int


err(lambda: call_evaluate_function(evl, S))
err(lambda: call_evaluate_function(evl, F))
print(annotationlib.__all__)
