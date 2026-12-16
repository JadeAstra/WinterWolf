# types' class-making functions and DynamicClassAttribute as CPython 3.14 gives them: new_class
# with bases, keywords, a metaclass (given, derived, conflicting, a function), __prepare__ and
# exec_body, __mro_entries__ resolved and __orig_bases__ kept; prepare_class, resolve_bases and
# get_original_bases with their errors; DynamicClassAttribute read through instances and the
# class, set, deleted, its getter/setter/deleter copies, its doc and abstractness.
import types
import abc
import re


def noaddr(x):
    return re.sub(r" at 0x[0-9a-f]+", "", str(x))


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


# ---- new_class ----
def body(ns):
    ns["x"] = 5
    ns["hi"] = lambda self: "hi"


A = types.new_class("A")
print(A, A.__bases__, A.__module__, A.__qualname__, type(A).__name__, A.__dict__.get("__orig_bases__", "-"))
B = types.new_class("B", (A,), None, body)
print(B.__bases__, B.x, B().hi(), B.__module__)
C = types.new_class("C", (int,), {}, None)
print(C(3) + 1, C.__mro__)
err(lambda: types.new_class("D", [A], {}, None))



class Meta(type):
    log = []

    @classmethod
    def __prepare__(mcls, name, bases, **kw):
        Meta.log.append(("prepare", name, bases, kw))
        return {"prepared": True}

    def __new__(mcls, name, bases, ns, **kw):
        Meta.log.append(("new", name, sorted(ns), kw))
        return super().__new__(mcls, name, bases, ns)

    def __init__(cls, name, bases, ns, **kw):
        Meta.log.append(("init", name))
        super().__init__(name, bases, ns)


M = types.new_class("M", (), {"metaclass": Meta, "flag": 1}, lambda ns: ns.update(y=2))
print(type(M).__name__, M.prepared, M.y, Meta.log, M.__module__)
Meta.log.clear()
N = types.new_class("N", (M,), {"other": 3})
print(type(N).__name__, Meta.log)


class Meta2(type):
    pass


err(lambda: types.new_class("X", (M,), {"metaclass": Meta2}))


class MetaSub(Meta):
    pass


Meta.log.clear()
S = types.new_class("S", (M,), {"metaclass": MetaSub})
print(type(S).__name__, [e[0] for e in Meta.log])


def factory(name, bases, ns, **kw):
    return ("made", name, bases, sorted(k for k in ns if not k.startswith("__")), kw)


print(types.new_class("F", (int,), {"metaclass": factory, "q": 1}, lambda ns: ns.__setitem__("z", 0)))


class Entries:
    def __init__(self, *bases):
        self.bases = bases

    def __mro_entries__(self, bases):
        print("mro_entries", len(bases))
        return self.bases


E = types.new_class("E", (Entries(A, Entries), int), {})
print(E.__bases__, noaddr(E.__orig_bases__), noaddr(types.get_original_bases(E)))
E2 = types.new_class("E2", (Entries(),), {})
print(E2.__bases__, noaddr(E2.__orig_bases__))


class BadEntries:
    def __mro_entries__(self, bases):
        return [int]


err(lambda: types.new_class("Bad", (BadEntries(),), {}))
err(lambda: types.new_class("Bad", (3,), {}))
err(lambda: types.new_class("Bad", 3, {}))
err(lambda: types.new_class())
err(lambda: types.new_class("Bad", (), {"metaclass": Meta, 1: 2}))
err(lambda: types.new_class("Bad", (), [("a", 1)]))
print(types.new_class("Kw", bases=(A,), kwds={}, exec_body=body).x)
G = types.new_class("G", (list[int],))
print(G.__bases__, G.__orig_bases__, G([1, 2]))

# ---- resolve_bases ----
print(types.resolve_bases((A, int)), types.resolve_bases([A]), types.resolve_bases(()))
r = (A, int)
print(types.resolve_bases(r) is r)
lst = [A, Entries(int)]
print(types.resolve_bases(lst), type(types.resolve_bases(lst)).__name__)
print(types.resolve_bases((list[int], dict[str, int])))
err(lambda: types.resolve_bases((BadEntries(),)))
err(lambda: types.resolve_bases(3))
print(types.resolve_bases((1, "s")))


class TypeWithEntries(type):
    def __mro_entries__(cls, bases):
        return (int,)


TE = TypeWithEntries("TE", (), {})
print(types.resolve_bases((TE,)))

# ---- prepare_class ----
print(types.prepare_class("P"))
print(types.prepare_class("P", (int,), {"metaclass": type, "k": 1}))
print(types.prepare_class("P", (M,)))
Meta.log.clear()
meta, ns, kw = types.prepare_class("P", (M,), {"z": 2})
print(meta.__name__, ns, kw, Meta.log)
kwds = {"metaclass": Meta, "a": 1}
types.prepare_class("P", (), kwds)
print(kwds)
print(noaddr(types.prepare_class("P", (), {"metaclass": factory})))
err(lambda: types.prepare_class("P", (M,), {"metaclass": Meta2}))
err(lambda: types.prepare_class())


class BadPrep(type):
    @classmethod
    def __prepare__(mcls, name, bases, **kw):
        return [1]


err(lambda: types.prepare_class("P", (), {"metaclass": BadPrep}))
err(lambda: types.new_class("P", (), {"metaclass": BadPrep}))


class NoPrep:
    def __call__(self, *a):
        return a


print(types.prepare_class("P", (), {"metaclass": NoPrep()})[1:])
print(types.prepare_class("P", (3,)))

# ---- get_original_bases ----


class Plain(list[str], A):
    pass


print(types.get_original_bases(Plain), types.get_original_bases(A), types.get_original_bases(int), types.get_original_bases(object))
err(lambda: types.get_original_bases(3))
err(lambda: types.get_original_bases(list[int]))


class Sub(Plain):
    pass


print(types.get_original_bases(Sub), Sub.__orig_bases__)
from typing import Generic, TypeVar, NamedTuple, TypedDict

T = TypeVar("T")


class Gen(Generic[T]):
    pass


class NT(NamedTuple):
    a: int


print(types.get_original_bases(Gen), types.get_original_bases(NT)[0].__name__)

# ---- DynamicClassAttribute ----
log = []


class Color:
    def __init__(self):
        self._v = "red"

    @types.DynamicClassAttribute
    def value(self):
        "The value's doc."
        log.append("get")
        return self._v

    @value.setter
    def value(self, v):
        log.append(("set", v))
        self._v = v

    @value.deleter
    def value(self):
        log.append("del")
        self._v = None


c = Color()
print(c.value, log)
c.value = "blue"
print(c.value, log)
del c.value
print(c.value, log)
err(lambda: Color.value)
dca = Color.__dict__["value"]
print(type(dca).__name__, dca.__doc__, dca.overwrite_doc, dca.__isabstractmethod__, dca.fget.__name__, dca.fset.__name__, dca.fdel.__name__)


class RO:
    @types.DynamicClassAttribute
    def v(self):
        return 1


r = RO()
print(r.v)
err(lambda: setattr(r, "v", 2))
err(lambda: delattr(r, "v"))
print(RO.__dict__["v"].fset, RO.__dict__["v"].__doc__)


class WithDoc:
    v = types.DynamicClassAttribute(lambda self: 3, None, None, "given doc")


print(WithDoc().v, WithDoc.__dict__["v"].__doc__, WithDoc.__dict__["v"].overwrite_doc)


def g1(self):
    "first"
    return 1


def g2(self):
    "second"
    return 2


d1 = types.DynamicClassAttribute(g1)
d2 = d1.getter(g2)
print(d1.__doc__, d2.__doc__, d2.overwrite_doc, d2 is d1, d2.fget is g2)
d3 = types.DynamicClassAttribute(g1, doc="mine")
d4 = d3.getter(g2)
print(d3.__doc__, d4.__doc__, d4.overwrite_doc)
d5 = types.DynamicClassAttribute(lambda self: 0)
print(d5.__doc__, d5.getter(g2).__doc__)
d6 = types.DynamicClassAttribute()
print(d6.fget, d6.overwrite_doc)


class Empty:
    e = types.DynamicClassAttribute()


err(lambda: Empty().e)


class Abs(abc.ABC):
    @types.DynamicClassAttribute
    @abc.abstractmethod
    def v(self):
        pass


print(Abs.__dict__["v"].__isabstractmethod__, type(Abs.v).__name__, sorted(Abs.__abstractmethods__))
err(lambda: Abs())


class Fallback:
    v = "class value"


class Meta3(type):
    @property
    def v(cls):
        return "meta " + cls.__name__


class Enumish(metaclass=Meta3):
    @types.DynamicClassAttribute
    def v(self):
        return "instance"


print(Enumish().v, Enumish.v)


class SubDca(types.DynamicClassAttribute):
    pass


sd = SubDca(g1).setter(lambda self, v: None)
print(type(sd).__name__, sd.__doc__, sd.overwrite_doc)
sd2 = SubDca(g1, None, None, "x")
print(sd2.getter(g2).__doc__, type(sd2.deleter(g1)).__name__)
print(sorted(n for n in dir(types.DynamicClassAttribute) if not n.startswith("__")))
