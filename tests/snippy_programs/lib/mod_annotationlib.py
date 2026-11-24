# Annotations as CPython 3.14 keeps them (PEP 649 and 749) and annotationlib: a function's, a
# class body's and a module's worked out only when asked for, by their __annotate__; those inside
# an if or a loop counted once run; __annotations__ kept once made, set and deleted; the formats
# VALUE, FORWARDREF (names not found as ForwardRef, operations on them as their text) and STRING;
# ForwardRef and its evaluate; get_annotations with eval_str; call_annotate_function, type_repr,
# annotations_to_string and get_annotate_from_class_namespace.
import annotationlib
from annotationlib import Format, ForwardRef, get_annotations, call_annotate_function
import sys

FWD = Format.FORWARDREF
STR = Format.STRING


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


def own(o):
    return sorted(k for k in o.__dict__ if "ann" in k)


print(list(Format), Format.STRING == 4, Format(3).name)

mod_a: int = 1
flag = False
if flag:
    mod_b: str
else:
    mod_c: float
for _ in range(2):
    mod_d: "list[int]"


class C:
    a: int
    b: str = "s"
    (c): int = 1
    if flag:
        d: bytes
    e: "list[str]"
    f: dict[str, list[int]]
    g: Later
    h: tuple[int, ...]
    k: [int, str]

    def meth(self, x: int, *args: str, y: "float" = 1.0, **kw: bool) -> None:
        pass


class Later:
    pass


print(own(C))
print(C.__annotations__)
print(own(C), C.__annotate__.__name__, C.__annotate__.__qualname__, C.__annotate__.__module__)
print(C.__annotate__(1) == C.__annotations__, C.__annotations__ is C.__annotations__)
err(lambda: C.__annotate__(3))
err(lambda: C.__annotate__(format=1))
print(C.meth.__annotations__)
print(C.meth.__annotate__.__qualname__, C.meth.__annotate__ is C.meth.__annotate__)
print(get_annotations(C.meth, format=STR))
m = sys.modules[__name__]
print(m.__annotations__)
print(get_annotations(m, format=STR))


class Sub(C):
    pass


print(Sub.__annotations__, Sub.__annotate__, own(Sub))


class Plain:
    pass


print(Plain.__annotate__, Plain.__annotations__, own(Plain))
err(lambda: int.__annotations__)
err(lambda: int.__annotate__)


class Fwd:
    p: Missing
    q: list[Missing]
    r: Missing.attr
    s: Missing[int, "x"]
    t: dict[str, Missing2]
    u: Missing(1, k=2)
    v: -Missing
    w: Missing + 1
    x: Missing < 3
    y: int


err(lambda: Fwd.__annotations__)
fw = get_annotations(Fwd, format=FWD)
for k, v in fw.items():
    print(k, repr(v), type(v).__name__)
print(get_annotations(Fwd, format=STR))
print(fw["p"].__forward_arg__, fw["p"].__forward_is_class__, fw["p"].__owner__ is Fwd, fw["s"].__extra_names__)
print(fw["p"] == ForwardRef("Missing", is_class=True, owner=Fwd), fw["p"] == ForwardRef("Missing"), hash(fw["p"]) == hash(ForwardRef("Missing", is_class=True, owner=Fwd)))
Missing = list
print(fw["p"].evaluate(), fw["r"].evaluate(format=FWD) is fw["r"], fw["p"].evaluate(format=STR))
err(lambda: fw["r"].evaluate())
print(get_annotations(Fwd, format=FWD)["q"], get_annotations(Fwd, format=FWD)["p"])


def fn(a: int, b: "Unknown", c: list["Unknown"]) -> Unknown:
    pass


err(lambda: fn.__annotations__)
fwd_fn = get_annotations(fn, format=FWD)
print({k: v for k, v in fwd_fn.items() if k != "return"}, fwd_fn["return"].__forward_arg__, fwd_fn["return"].__owner__ is fn)
print(get_annotations(fn, format=STR))
print(get_annotations(fn, format=Format.VALUE) if False else "")
Unknown = dict
print(fn.__annotations__)
print(get_annotations(fn, eval_str=True))

r = ForwardRef("list[int]")
print(r, r.evaluate(), r.__forward_arg__, r.__forward_module__, r.__forward_is_argument__)
print(ForwardRef("x", module="annotationlib", owner=int, is_class=True))
print(ForwardRef("Format.STRING").evaluate(globals={"Format": Format}), ForwardRef("Q").evaluate(locals={"Q": 5}))
print(ForwardRef("Q").evaluate(format=FWD), ForwardRef("tuple[int, *Ts]").evaluate(locals={"Ts": (str, bytes)}))
err(lambda: ForwardRef("Nope").evaluate())
err(lambda: ForwardRef(3))
err(lambda: ForwardRef("x").evaluate(format=2))
for text in ["1 + 2 * 3", "-2 ** 2", "(1, 2)", "[1, 'a', b'x', None, True, ...]", "{'k': 1, 'j': {2}}", "len('abc')",
             "3 if 1 < 2 < 5 else 4", "not 0 and 'x' or 'y'", "0x1f + 0o7 + 0b11 + 1_000", "1.5e2 + 2j", "'a' 'b' r'\\n'",
             "dict(a=1, **{'b': 2})", "[*range(3), *'ab']", "int.__name__"]:
    try:
        print(repr(text), "->", repr(ForwardRef(text).evaluate()))
    except Exception as e:
        print(repr(text), "->", type(e).__name__)


class SetIt:
    a: int


print(SetIt.__annotations__)
SetIt.__annotate__ = lambda fmt: {"z": fmt}
print(own(SetIt), SetIt.__annotations__, own(SetIt))
err(lambda: setattr(SetIt, "__annotate__", 3))
SetIt.__annotate__ = None
print(own(SetIt), SetIt.__annotations__)
del SetIt.__annotations__
print(own(SetIt), SetIt.__annotate__)
err(lambda: delattr(SetIt, "__annotations__"))
SetIt.__annotations__ = {"w": 1}
print(SetIt.__annotations__, SetIt.__annotate__)


def g(a: int):
    pass


an = g.__annotate__
print(an(1), an.__defaults__, an.__code__.co_varnames)
err(lambda: an(4))
g.__annotate__ = None
print(g.__annotations__)
g.__annotate__ = lambda fm: {"r": fm}
print(g.__annotations__)
g.__annotations__ = {"k": 2}
print(g.__annotate__, g.__annotations__)
err(lambda: setattr(g, "__annotate__", 5))
err(lambda: setattr(g, "__annotations__", 5))
del g.__annotations__
print(g.__annotations__, g.__annotate__)
lam = lambda: 0
print(lam.__annotations__, lam.__annotate__)


def plain():
    pass


print(plain.__annotations__, plain.__annotate__)

print(call_annotate_function(C.__annotate__, Format.VALUE) == C.__annotations__)
print(call_annotate_function(Fwd.__annotate__, FWD, owner=Fwd)["y"])
print(call_annotate_function(lambda f: {"a": int, "b": list[str], "c": 3}, STR))
print(call_annotate_function(lambda f: {"a": f}, FWD))
err(lambda: call_annotate_function(C.__annotate__, 2))
err(lambda: call_annotate_function(C.__annotate__, 7))
print(annotationlib.type_repr(int), annotationlib.type_repr(Fwd), annotationlib.type_repr(...), annotationlib.type_repr(len),
      annotationlib.type_repr([1]), annotationlib.type_repr(fn))
print(annotationlib.annotations_to_string({"a": int, "b": "str", "c": list[int], "d": None}))
print(annotationlib.get_annotate_from_class_namespace({"__annotate__": 1}),
      annotationlib.get_annotate_from_class_namespace({"__annotate_func__": 2}),
      annotationlib.get_annotate_from_class_namespace({}))
err(lambda: get_annotations(3))
err(lambda: get_annotations(C, format=7))
err(lambda: get_annotations(C, format=STR, eval_str=True))
print(get_annotations(len), get_annotations(Plain))


class Meta(type):
    def __new__(mcls, name, bases, ns):
        print("meta sees", sorted(k for k in ns if "ann" in k), annotationlib.get_annotate_from_class_namespace(ns) is not None)
        return super().__new__(mcls, name, bases, ns)


class WithMeta(metaclass=Meta):
    z: int


print(WithMeta.__annotations__)
x1: int
x2: list
d = {}
d["k"]: int
print(m.__annotations__)
try:
    undefined_thing.attr: int
except NameError as e:
    print("NameError", e)
print(sorted(k for k in dir() if "ann" in k))
