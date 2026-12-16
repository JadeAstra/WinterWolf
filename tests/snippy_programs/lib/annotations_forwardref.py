# annotationlib.ForwardRef: making one (its arguments and their errors), its attributes, repr,
# ==, hash and |, and evaluate with each of globals, locals, type_params, owner and format: where
# each name is looked for, in what order (a cell, the extra names, locals, the type parameters, the
# owner's namespace, globals, the module, builtins), what the FORWARDREF format gives back where a
# name is missing or the text fails, and every error.
import re
import types
import typing
import annotationlib
from annotationlib import Format, ForwardRef, get_annotations

F, S, V = Format.FORWARDREF, Format.STRING, Format.VALUE


def scrub(s):
    return re.sub(r" at 0x[0-9a-f]+", "", str(s))


def err(f):
    try:
        r = f()
        print("  ->", scrub(repr(r)))
    except Exception as e:
        print("  !", type(e).__name__ + ":", scrub(e))


def mk(arg="x", **kw):
    r = ForwardRef(arg)
    for k, v in kw.items():
        setattr(r, k, v)
    return r


r = ForwardRef("int")
print(repr(r), r.__forward_arg__, r.__arg__, r.__forward_module__, r.__forward_is_argument__, r.__forward_is_class__, r.__owner__, r.__globals__, r.__cell__, r.__code__, r.__ast_node__, r.__extra_names__)
err(lambda: r.__stringifier_dict__)
err(lambda: ForwardRef("a b").__forward_code__)
err(lambda: ForwardRef("a b"))
err(lambda: ForwardRef(""))
err(lambda: ForwardRef("1+"))
err(lambda: ForwardRef("x").evaluate(locals={"x": 1}))
err(lambda: ForwardRef("a b").evaluate())
err(lambda: ForwardRef("").evaluate())
err(lambda: ForwardRef("x = 1").evaluate())
err(lambda: ForwardRef("*tuple[int, str]").evaluate())
err(lambda: ForwardRef("*x").evaluate(locals={"x": [1, 2]}))
err(lambda: ForwardRef(b"x"))
err(lambda: ForwardRef(None))
err(lambda: ForwardRef())
err(lambda: ForwardRef("x", "y"))
err(lambda: ForwardRef("x", bogus=1))
print(repr(ForwardRef("x", module="m")), repr(ForwardRef("x", is_class=True)), repr(ForwardRef("x", owner=int)), repr(ForwardRef("x", module="m", owner=int, is_class=True, is_argument=False)))
print(repr(ForwardRef("x", is_class=1)), repr(ForwardRef("x", is_class=0)), repr(ForwardRef("x", owner=0)), repr(ForwardRef("x", module=0)))
print(repr(ForwardRef("'q'")), repr(ForwardRef('a"b')))
print(ForwardRef("x") == ForwardRef("x"), ForwardRef("x") == ForwardRef("y"), ForwardRef("x") == "x", ForwardRef("x") != ForwardRef("x"))
print(ForwardRef("x", module="m") == ForwardRef("x"), ForwardRef("x", owner=int) == ForwardRef("x"), ForwardRef("x", is_class=True) == ForwardRef("x"), ForwardRef("x", is_argument=False) == ForwardRef("x"))
print(ForwardRef("x", owner=int) == ForwardRef("x", owner=int), ForwardRef("x", is_class=1) == ForwardRef("x", is_class=True))
print(hash(ForwardRef("x")) == hash(ForwardRef("x")), hash(ForwardRef("x", module="m")) == hash(ForwardRef("x")), hash(ForwardRef("x", is_class=True)) == hash(ForwardRef("x")), hash(ForwardRef("x", owner=int)) == hash(ForwardRef("x")))
print(len({ForwardRef("x"), ForwardRef("x"), ForwardRef("y")}))
err(lambda: hash(ForwardRef("x", owner=[])))
err(lambda: hash(ForwardRef("x", module=[])))
print(ForwardRef("x") | int, int | ForwardRef("x"), ForwardRef("x") | None, ForwardRef("x") | ForwardRef("y"))
print(typing.Optional[ForwardRef("x")], list[ForwardRef("x")], typing.List["x"])
err(lambda: ForwardRef("x") | 3)
err(lambda: class_sub())
def class_sub():
    class Sub(ForwardRef): pass
err(class_sub)
print("evaluate")
err(lambda: ForwardRef("int").evaluate())
err(lambda: ForwardRef("list[int]").evaluate(format=V))
err(lambda: ForwardRef("list[int]").evaluate(format=S))
err(lambda: ForwardRef("list[Undef]").evaluate(format=S))
err(lambda: ForwardRef("list[Undef]").evaluate(format=F))
err(lambda: ForwardRef("Undef").evaluate(format=F))
err(lambda: ForwardRef("Undef").evaluate())
err(lambda: ForwardRef("x").evaluate(format=2))
err(lambda: ForwardRef("x").evaluate(format=5))
err(lambda: ForwardRef("x").evaluate(format="a"))
err(lambda: ForwardRef("x").evaluate(1))
err(lambda: ForwardRef("x").evaluate(bogus=1))
err(lambda: ForwardRef("x").evaluate(globals={"x": 1}))
err(lambda: ForwardRef("x").evaluate(locals={"x": 2}, globals={"x": 1}))
err(lambda: ForwardRef("x").evaluate(globals={"x": 1}, locals={}))
err(lambda: ForwardRef("len").evaluate(globals={}))
err(lambda: ForwardRef("len").evaluate(globals={"__builtins__": {}}))
err(lambda: ForwardRef("len").evaluate(globals={"__builtins__": {"len": 5}}))
err(lambda: ForwardRef("x").evaluate(locals={"x": 2}))
T = typing.TypeVar("T")
err(lambda: ForwardRef("T").evaluate(type_params=(T,)))
err(lambda: ForwardRef("T").evaluate(type_params=(T,), locals={"T": 3}))
err(lambda: ForwardRef("T").evaluate(type_params=(T,), globals={"T": 3}))
err(lambda: ForwardRef("T").evaluate(type_params=[T]))
err(lambda: ForwardRef("T").evaluate(type_params=()))
err(lambda: ForwardRef("T").evaluate(type_params=3))
class Own:
    X = 7
    Y = 8
class Own2[TT]:
    pass
def fown[UU](): pass
err(lambda: ForwardRef("X").evaluate(owner=Own))
err(lambda: ForwardRef("X").evaluate(owner=Own, locals={"X": 1}))
err(lambda: ForwardRef("X").evaluate(owner=Own, globals={"X": 1}))
err(lambda: ForwardRef("X", owner=Own).evaluate())
err(lambda: ForwardRef("X", owner=Own, is_class=True).evaluate())
err(lambda: ForwardRef("TT", owner=Own2).evaluate())
err(lambda: ForwardRef("TT").evaluate(owner=Own2))
err(lambda: ForwardRef("UU").evaluate(owner=fown))
err(lambda: ForwardRef("Own").evaluate(owner=fown))
err(lambda: ForwardRef("Own").evaluate(owner=3))
err(lambda: ForwardRef("T").evaluate(owner=3))
err(lambda: ForwardRef("Format").evaluate(owner=fown))
err(lambda: ForwardRef("Format", module="annotationlib").evaluate())
err(lambda: ForwardRef("Format", module="nonexistent_mod").evaluate())
err(lambda: ForwardRef("T", module="annotationlib").evaluate(globals={"T": 1}))
err(lambda: ForwardRef("x").evaluate(locals=3))
err(lambda: ForwardRef("x").evaluate(globals=3))
err(lambda: ForwardRef("x").evaluate(locals={"x": 1}, format=S))
err(lambda: ForwardRef("x + 1").evaluate(locals={"x": 1}))
err(lambda: ForwardRef("x + Undef").evaluate(locals={"x": 1}, format=F))
err(lambda: ForwardRef("x[Undef]").evaluate(locals={"x": list}, format=F))
err(lambda: ForwardRef("1/0").evaluate(format=F))
err(lambda: ForwardRef("len(3)").evaluate(format=F))
err(lambda: ForwardRef("int.nope").evaluate(format=F))
err(lambda: ForwardRef("int.nope").evaluate())
err(lambda: ForwardRef("Undef.nope").evaluate(format=F))
err(lambda: ForwardRef("list[Undef]").evaluate(format=F).__args__[0].__extra_names__)
err(lambda: ForwardRef("dict[int, Undef]").evaluate(format=F).__args__[1])
err(lambda: ForwardRef("Undef[int]").evaluate(format=F).__extra_names__)
err(lambda: ForwardRef("Undef[int]", owner=Own, is_class=True, module="m").evaluate(format=F))
class C2:
    a: Undef[int]
fw = get_annotations(C2, format=F)["a"]
print(repr(fw), fw.__extra_names__)
err(lambda: fw.evaluate())
err(lambda: fw.evaluate(locals={"Undef": list}))
Undef = dict
err(lambda: fw.evaluate())
err(lambda: fw.evaluate(format=S))
err(lambda: fw.__forward_arg__)
print(fw == ForwardRef("Undef[__annotationlib_name_1__]", is_class=True, owner=C2))
err(lambda: ForwardRef("tuple[*Ts]").evaluate(locals={"Ts": typing.TypeVarTuple("Ts")}))
err(lambda: ForwardRef("x").evaluate(globals={"x": 1}, locals=None, type_params=None, owner=None, format=1))
a = ForwardRef("x")
for n in ["__arg__", "__forward_arg__", "__extra_names__", "__globals__", "__cell__", "__owner__", "__forward_is_class__", "__forward_module__", "__code__", "__ast_node__", "__forward_is_argument__", "zz"]:
    def setit():
        setattr(a, n, {"k": 1} if n != "__arg__" else "y")
        return getattr(a, n)
    print(n); err(setit)
print(repr(a))
g1 = {}
print(mk(__extra_names__={"a": 1}) == mk(__extra_names__={"a": 1}), mk(__extra_names__={"a": 1}) == mk(), mk(__extra_names__={}) == mk(), mk(__extra_names__={"a": 1, "b": 2}) == mk(__extra_names__={"b": 2, "a": 1}))
print(mk(__globals__=g1) == mk(__globals__=g1), mk(__globals__={}) == mk(__globals__={}), mk(__globals__=g1) == mk())
print(mk(__cell__=g1) == mk(__cell__=g1), mk(__cell__={}) == mk(__cell__={}))
print(mk(__forward_is_argument__=False) == mk(), mk(__code__=1) == mk(), mk(__ast_node__=1) == mk())
print(hash(mk(__extra_names__={"a": 1})) == hash(mk(__extra_names__={"a": 1})), hash(mk(__extra_names__={"a": 1})) == hash(mk()), hash(mk(__extra_names__={})) == hash(mk()))
print(hash(mk(__globals__=g1)) == hash(mk(__globals__=g1)))
err(lambda: hash(mk(__extra_names__={"a": []})))
print(mk(__extra_names__={"a": 1}).evaluate(locals={"x": 5}))
err(lambda: mk(__extra_names__={"x": 9}).evaluate(locals={"x": 5}))
err(lambda: mk(__extra_names__={"x": 9}).evaluate(globals={"x": 5}))
err(lambda: mk(__globals__={"x": 3}).evaluate())
err(lambda: mk(__globals__={"x": 3}).evaluate(globals={"x": 4}))
err(lambda: mk(__globals__={"x": 3}, __forward_module__="annotationlib").evaluate())
err(lambda: mk(__forward_module__="annotationlib", __owner__=int).evaluate(globals={"x": 4}))
err(lambda: mk(__cell__=3).evaluate())
import types
err(lambda: mk(__arg__=None).evaluate())
err(lambda: repr(mk(__arg__=None)))
err(lambda: mk(__arg__=None).__forward_arg__)
err(lambda: mk(__arg__=None).__forward_arg__)
err(lambda: mk(__arg__=None).evaluate(locals={"q": 1}))
err(lambda: mk(__arg__=5).__forward_arg__)
err(lambda: mk(__arg__=5).evaluate())
err(lambda: repr(mk(__arg__=5)))
class Own:
    x = 11
err(lambda: mk(__owner__=Own).evaluate())
err(lambda: mk(__owner__=Own, __forward_is_class__=True).evaluate())
err(lambda: mk(__owner__=Own).evaluate(owner=int))
err(lambda: mk().evaluate(owner=Own, locals={}))
err(lambda: mk().evaluate(owner=Own, locals={"y": 1}))
def f(): pass
f.__type_params__ = ()
class P[x]: pass
err(lambda: mk().evaluate(owner=P))
err(lambda: mk().evaluate(owner=P, locals={"x": 1}))
err(lambda: mk().evaluate(owner=P, type_params=()))
err(lambda: ForwardRef("x").evaluate(owner=P, type_params=None))
class Q:
    __type_params__ = 5
err(lambda: mk().evaluate(owner=Q))
class R:
    __type_params__ = "ab"
err(lambda: mk().evaluate(owner=R))
print(mk(__cell__={1: 2}) == mk(__cell__={3: 4}), mk(__cell__=None) == mk(__cell__=3))
print(mk(__owner__=[1]) == mk(__owner__=[1]), mk(__forward_module__=[1]) == mk(__forward_module__=[1]))
for s in ["None", "True", "False", "if", "__builtins__", "Ellipsis", "print", "x.y", " x", "x ", "(x)", "é", "NotImplemented", "__debug__"]:
    print(repr(s)); err(lambda: ForwardRef(s).evaluate())
    err(lambda: ForwardRef(s).evaluate(locals={"x": 1, "None": 2, "if": 3, "é": 4, "True": 5}))
r = ForwardRef("Undef")
print(r.evaluate(format=F) is r)
r = ForwardRef("Undef.x")
print(r.evaluate(format=F) is r)
r = ForwardRef("list[Undef]")
x = r.evaluate(format=F)
print(x, x.__args__[0].__forward_is_class__, x.__args__[0].__owner__, x.__args__[0].__forward_module__)
r = ForwardRef("list[Undef]", module="annotationlib", is_class=True, owner=int)
x = r.evaluate(format=F)
print(x, x.__args__[0].__forward_is_class__, x.__args__[0].__owner__, x.__args__[0].__forward_module__)
r = ForwardRef("Undef", module="annotationlib", is_class=True, owner=int)
x = r.evaluate(format=F)
print(x is r, repr(x))
r = ForwardRef("Undef + 1", module="annotationlib", is_class=True, owner=int)
x = r.evaluate(format=F)
print(x is r, repr(x))
r = ForwardRef("Undef + int", module="annotationlib", is_class=True, owner=int)
x = r.evaluate(format=F)
print(x is r, repr(x), x.__extra_names__)
x = ForwardRef("Undef + int").evaluate(format=F)
print(repr(x), x.__extra_names__)
x = ForwardRef("Undef + int").evaluate(format=F, owner=str)
print(repr(x), x.__extra_names__)
x = ForwardRef("(Undef, int)").evaluate(format=F)
print(repr(x))
x = ForwardRef("Undef(int, k=str)[...]").evaluate(format=F)
print(repr(x), x.__extra_names__)
x = ForwardRef("Undef").evaluate(format=F, locals={"Undef": 3})
print(repr(x))
x = ForwardRef("Undef + Undef2").evaluate(format=F)
print(repr(x), x.__extra_names__)
x = ForwardRef("Undef[1:2]").evaluate(format=F)
print(repr(x))
x = ForwardRef("Undef if int else str").evaluate(format=F)
print(repr(x))
x = ForwardRef("[Undef, int]").evaluate(format=F)
print(repr(x))
x = ForwardRef("Undef.a.b").evaluate(format=F)
print(repr(x))
x = ForwardRef("Undef | None").evaluate(format=F)
print(repr(x))
x = ForwardRef("int | Undef").evaluate(format=F)
print(repr(x))
x = ForwardRef("'abc'").evaluate(format=F)
print(repr(x))
x = ForwardRef("Undef['abc']").evaluate(format=F)
print(repr(x))
x = ForwardRef("Undef[b'abc']").evaluate(format=F)
print(repr(x), x.__extra_names__)
print("-- more texts evaluated")
for text in ["1 + 2 * 3", "-2 ** 2", "(1, 2)", "[1, 'a', b'x', None, True, ...]", "{'k': 1, 'j': {2}}", "len('abc')",
             "3 if 1 < 2 < 5 else 4", "not 0 and 'x' or 'y'", "0x1f + 0o7 + 0b11 + 1_000", "1.5e2 + 2j", "'a' 'b' r'\\n'",
             "dict(a=1, **{'b': 2})", "[*range(3), *'ab']", "int.__name__", "list[int] | None", "tuple[int, ...]",
             "typing.Optional[int]", "dict[str, list[tuple[int, str]]]", "1 if", "x y", "(", ")", "[1, 2", "1 +", "a.", "a[",
             "print(1, sep='')", "  int", "int  ", "int\n", "\tint", "# c", "int # c", "b'a' b'b'", "'a' b'b'",
             "{1, 2} | {3}", "~5", "5 // 2 % 3", "2 ** -1", "1 < 2 > 1", "1 not in [2]", "x := 1",
             "await x", "yield", "*int", "**int", "int,", "(int,)", "()", "[]", "{}", "{**{}}", "{*()}", "None.__class__",
             "...", "Ellipsis", "__debug__", "True + True", "'\\x41\\u0042\\x43'", "1_0.0_1", "1e-3",
             "0", "00", "01", "1__0", "0x", "1.", ".5", "1j * 1j", "3 .real", 
             "int if True else str", "slice(1, 2)", "range(3)[1:]", "'abc'[::-1]", "{'a': 1}['a']", "[1][0]", "a[1:2, ::3]"]:
    try:
        print(repr(text), "->", repr(ForwardRef(text).evaluate(globals={"typing": typing, "a": type("Keys", (), {"__getitem__": lambda self, k: repr(k)})()})))
    except Exception as e:
        print(repr(text), "->", type(e).__name__, e if type(e).__name__ != "SyntaxError" else "")
print("-- evaluate of what FORWARDREF made")


class Holder:
    a: Missing[int]
    b: list[Missing2]
    c: Missing3.attr
    d: Missing4 | None


fw = get_annotations(Holder, format=F)
for k, v in fw.items():
    print(k, repr(v))
err(lambda: fw["a"].evaluate())
err(lambda: fw["a"].evaluate(format=F) is fw["a"])
err(lambda: fw["a"].evaluate(format=S))
err(lambda: fw["c"].evaluate(format=F) is fw["c"])
err(lambda: fw["b"].__args__[0].evaluate(format=F) is fw["b"].__args__[0])
Missing = dict
Missing2 = int
err(lambda: fw["a"].evaluate())
err(lambda: fw["b"].__args__[0].evaluate())
err(lambda: fw["d"].evaluate())
err(lambda: fw["d"].evaluate(locals={"Missing4": str}))
err(lambda: fw["d"].evaluate(globals={"Missing4": str}))
err(lambda: fw["a"] == ForwardRef("Missing[__annotationlib_name_1__]", is_class=True, owner=Holder))
err(lambda: fw["a"] == fw["a"])
err(lambda: hash(fw["a"]) == hash(fw["a"]))
err(lambda: fw["c"] == ForwardRef("Missing3.attr", is_class=True, owner=Holder))
err(lambda: fw["a"].__globals__ is None)
err(lambda: fw["a"].__forward_is_argument__)
err(lambda: ForwardRef("Missing").__globals__)
err(lambda: typing.get_type_hints(Holder))
err(lambda: typing.evaluate_forward_ref(ForwardRef("list[int]")))
err(lambda: typing.evaluate_forward_ref(ForwardRef("list[Undef9]")))
err(lambda: typing.evaluate_forward_ref(ForwardRef("list[Undef9]"), format=F))
err(lambda: typing.evaluate_forward_ref(ForwardRef("list[Undef9]"), format=S))
err(lambda: typing.evaluate_forward_ref(ForwardRef("T"), type_params=(typing.TypeVar("T"),)))
