# unittest.mock's create_autospec, seal and PropertyMock.
import re
from unittest.mock import create_autospec, seal, PropertyMock, Mock, MagicMock, NonCallableMagicMock, call, patch, sentinel, ANY


def r(x):
    return re.sub(r"id='\d+'", "id='X'", repr(x))


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", r(v))


def func(a, b, c=3, *args, d, e=5, **kwargs):
    return "real"


class Base:
    base_attr = 0
    def base_method(self):
        pass


class Klass(Base):
    attr = 1
    other = "s"
    def __init__(self, x, y=2):
        self.x = x
    def method(self, p, q=0):
        return p
    @classmethod
    def cmethod(cls, z):
        return z
    @staticmethod
    def smethod(w):
        return w
    @property
    def prop(self):
        return "p"


print("-- functions")
f = create_autospec(func)
print(type(f).__name__, f.__name__, callable(f))
print(r(f(1, 2, d=4)), r(f.mock), f.called, f.call_count, r(f.call_args))
f.return_value = "rv"
print(f(1, 2, 3, 4, d=1, z=9))
show("missing arg", lambda: f(1))
show("missing kwonly", lambda: f(1, 2))
show("too many", lambda: create_autospec(lambda x: 0)(1, 2))
show("bad kw", lambda: create_autospec(lambda x: 0)(y=1))
show("multiple values", lambda: create_autospec(lambda x: 0)(1, x=2))
f.assert_called_with(1, 2, 3, 4, d=1, z=9)
show("assert by name", lambda: f.assert_any_call(a=1, b=2, d=4))
show("assert mismatch", lambda: f.assert_called_with(1, 2, d=1))
f.side_effect = ValueError("side")
show("side effect", lambda: f(1, 2, d=0))
f.reset_mock()
print(f.call_count, r(f.mock_calls))
print(r(f.return_value) if False else "", hasattr(f, "assert_called_once_with"))
g = create_autospec(func, return_value=10)
print(g(0, 0, d=0))
show("attribute of autospecced function", lambda: g.nothing)
print(r(g.mock_calls), r(g.method_calls))
lam = create_autospec(lambda: 1)
print(lam.__name__, r(lam()))
h = create_autospec(func, name="named")
print(r(h.mock))

print("-- classes")
K = create_autospec(Klass)
print(r(K), type(K).__name__)
inst = K(1)
print(r(inst), r(K.return_value) == r(inst))
show("class bad init", lambda: K())
show("class bad init 2", lambda: K(1, 2, 3))
print(r(inst.method), r(inst.method(1)), r(inst.attr), r(inst.base_method))
show("instance method bad", lambda: inst.method())
show("instance method extra", lambda: inst.method(1, 2, 3))
show("instance missing", lambda: inst.nope)
show("class missing", lambda: K.nope)
print(r(K.cmethod(1)), r(K.smethod(2)))
show("classmethod bad", lambda: K.cmethod())
show("staticmethod bad", lambda: K.smethod(1, 2))
print(r(K.method), r(K.attr))
show("unbound method bad", lambda: K.method(1))
print(r(K.method(inst, 1)))
print(r(K.mock_calls))
print(r(inst.mock_calls))
print(isinstance(inst, Klass), isinstance(K, type) if False else "")
show("instance not callable", lambda: inst())
print(r(inst.prop), r(K.prop))
inst.x = 5
print(inst.x)
K.attr = 9
print(K.attr)
I = create_autospec(Klass, instance=True)
print(r(I))
show("instance=True not callable", lambda: I())
print(r(I.method(1)))
show("instance=True method bad", lambda: I.method())
S = create_autospec(Klass, spec_set=True)
show("spec_set new attr", lambda: setattr(S, "newattr", 1))
S.attr = 3
print(S.attr)
print(r(create_autospec(Klass).method.return_value))
inst.method.return_value = "m"
print(inst.method(0))
inst.method.assert_called_with(0)
show("method assert by name", lambda: inst.method.assert_called_with(p=0))

print("-- objects and modules")
obj = Klass(1)
o = create_autospec(obj)
print(r(o), r(o.method(1)), r(o.x))
show("object not callable", lambda: o())
import json
j = create_autospec(json)
print(r(j), r(j.dumps(1)))
show("module missing", lambda: j.nothing)
with patch("json.loads", autospec=True) as loads:
    loads.return_value = {"x": 1}
    print(json.loads("{}"), r(loads.call_args))
spec_list = create_autospec([1, 2])
print(r(spec_list), r(spec_list.append(1)))
show("list missing", lambda: spec_list.nothing)
n = create_autospec(5)
print(r(n))
d = create_autospec({})
print(r(d), r(d.get("k")))

print("-- seal")
m = Mock()
m.a.b = 1
m.c.return_value = 2
seal(m)
print(m.a.b, m.c())
show("sealed new attr", lambda: m.z)
show("sealed child new attr", lambda: m.a.zz)
show("sealed return new attr", lambda: m.c().x)
show("sealed set new", lambda: setattr(m, "new", 3))
m.a.b = 5
print(m.a.b)
show("sealed call", lambda: m())
mm = MagicMock()
mm.x.y.return_value = 1
seal(mm)
print(mm.x.y())
show("sealed len", lambda: len(mm))
show("sealed magic new", lambda: mm.q)
named = Mock(name="nm")
named.attr
seal(named)
show("sealed named", lambda: named.other)
show("sealed named child", lambda: named.attr.deeper)
ret = Mock()
ret.return_value.thing = 1
seal(ret)
show("sealed return chain", lambda: ret().other)
show("sealed return chain call", lambda: ret.foo())
w = Mock(wraps=Klass(1))
seal(w)
print(r(w.method(1)) if False else "")
p = Mock()
p.attach_mock(Mock(), "attached")
seal(p)
show("sealed attached", lambda: p.attached.x)

print("-- PropertyMock")
class Holder:
    @property
    def value(self):
        return "real"
with patch.object(Holder, "value", new_callable=PropertyMock) as pm:
    pm.return_value = 3
    h = Holder()
    print(h.value, h.value)
    h.value = 7
    print(r(pm.mock_calls))
    pm.assert_called_with(7)
pm = PropertyMock(return_value="direct")
print(r(pm), pm())
type(m2 := MagicMock()).prop = PropertyMock(return_value=8)
print(m2.prop)
pm = PropertyMock(side_effect=[1, 2])
class H2:
    v = pm
print(H2().v, H2().v)
print(r(pm.call_args_list))
m3 = MagicMock()
p3 = PropertyMock(return_value=4)
type(m3).size = p3
print(m3.size, r(m3.mock_calls), r(p3.mock_calls))
