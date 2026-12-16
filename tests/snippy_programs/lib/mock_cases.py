# unittest.mock's core: Mock, NonCallableMock, call, ANY, sentinel, DEFAULT, return_value,
# side_effect, wraps, the records of calls, reset_mock, configure_mock, attach_mock, spec.
import re
from unittest import mock
from unittest.mock import Mock, MagicMock, NonCallableMock, NonCallableMagicMock, call, ANY, DEFAULT, sentinel


def r(x):
    return re.sub(r"id='\d+'", "id='X'", repr(x))


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", r(v))


print("-- reprs and names")
m = Mock()
print(r(m), r(m.foo), r(m.foo.bar), r(m()), r(m.foo()), r(m.foo().bar), r(m()()))
n = Mock(name="n")
print(r(n), r(n.x), r(n.x()), r(n.x().y), r(n.return_value))
print(r(Mock(name="a.b")), r(Mock(name="a.b").c))
print(r(MagicMock()), r(MagicMock(name="mm").attr), r(NonCallableMock()), r(NonCallableMagicMock(name="q")))
print(m.foo is m.foo, m.foo is not m.bar, m() is m(), m() is m.return_value, m.foo.bar is m.foo.bar)
print(type(m).__name__, type(m) is Mock, isinstance(m, Mock), isinstance(m, NonCallableMock), isinstance(m.foo, Mock))
print(type(MagicMock().foo).__name__, type(NonCallableMock().foo).__name__, type(NonCallableMagicMock().foo).__name__, type(MagicMock()()).__name__)
print(callable(m), callable(NonCallableMock()), callable(NonCallableMagicMock()))
show("call NonCallableMock", lambda: NonCallableMock()())
show("call NonCallableMagicMock", lambda: NonCallableMagicMock(name="x")())
print(r(sentinel.foo), sentinel.foo is sentinel.foo, sentinel.foo == sentinel.bar, sentinel.foo.name, DEFAULT is sentinel.DEFAULT, r(DEFAULT))
print(r(ANY), ANY == 1, 1 == ANY, ANY != 2, [ANY, 1] == [3, 1], ANY == None)
print(mock.FILTER_DIR)

print("-- dir")
m = Mock()
print(dir(m))
m.zeta
m.alpha.beta
m.own = 5
print(dir(m))
del m.zeta
print(dir(m))
show("deleted attr", lambda: m.zeta)
del m.own
show("deleted own", lambda: m.own)
show("delete again", lambda: delattr(m, "zeta"))
m.zeta = 3
print(m.zeta)
mm = MagicMock()
print(dir(mm) == dir(Mock()))

print("-- return_value")
m = Mock(return_value=3)
print(m(), m(1, 2), m.return_value)
m.return_value = sentinel.r
print(r(m()), r(m.return_value))
m = Mock()
rv = m.return_value
print(r(rv), m() is rv)
m.return_value.x.return_value = 7
print(m().x())
m = Mock(**{"return_value": 1, "a.return_value": 2, "a.b.side_effect": KeyError("k"), "c": 9})
print(m(), m.a(), m.c)
show("a.b()", lambda: m.a.b())
m.configure_mock(**{"d.e": 4, "f.return_value.g": 5, "return_value": 6})
print(m.d.e, m.f().g, m())
m.configure_mock(z=1)
print(m.z)

print("-- side_effect")
m = Mock(side_effect=KeyError)
show("class", lambda: m())
m = Mock(side_effect=KeyError("boom"))
show("instance", lambda: m(1))
print(m.call_count, r(m.call_args))
m = Mock(side_effect=[1, 2, ValueError("in list"), 4])
print(m(), m())
show("third", lambda: m())
print(m())
show("exhausted", lambda: m())
print(m.call_count)
m = Mock(side_effect=iter("ab"))
print(m(), m())
show("iter exhausted", lambda: m())
m = Mock(side_effect=lambda x, y=0: x + y)
print(m(1), m(1, y=5))
m = Mock(side_effect=lambda: DEFAULT, return_value=42)
print(m())
m = Mock(side_effect=lambda: None, return_value=42)
print(m())
m = Mock(return_value=1)
m.side_effect = [5, 6]
print(m(), m(), type(m.side_effect).__name__)
m.side_effect = None
print(m())
m.side_effect = (7, 8)
print(m(), m())
m.side_effect = None
print(r(m.side_effect), m())
m = Mock(side_effect=[DEFAULT, 1], return_value="rv")
print(m(), m())
m = Mock(side_effect=StopIteration)
show("StopIteration class", lambda: m())
m = Mock(side_effect=lambda *a, **k: (a, k))
print(m(1, b=2))
m = Mock(side_effect=sentinel.thing)
show("not callable not iterable", lambda: m())
m = Mock()
m.side_effect = 5
show("int side effect", lambda: m())

print("-- wraps")
def add(a, b=1):
    return a + b
w = Mock(wraps=add)
print(w(1), w(1, b=3), w.call_count, r(w.call_args_list))
w.return_value = 100
print(w(5))
class Obj:
    val = 3
    def meth(self, x):
        return x * 2
o = Obj()
w = Mock(wraps=o)
print(w.meth(4), r(w.meth), w.meth.call_count, r(w.mock_calls))
print(r(w.val))
w = Mock(wraps=add, side_effect=[10])
print(w(1))
w = Mock(wraps=add)
w.side_effect = lambda a, b=1: -1
print(w(2))
show("wraps missing attr", lambda: Mock(wraps=o).nothing())

print("-- records")
m = Mock()
print(m.called, m.call_count, m.call_args, m.call_args_list, m.mock_calls, m.method_calls)
m(1)
m(2, k="v")
m.a(3)
m.a.b(4)
m.c()(5)
m.d.return_value.e(6)
print(m.called, m.call_count, r(m.call_args), r(m.call_args_list))
print(r(m.mock_calls))
print(r(m.method_calls))
print(r(m.a.mock_calls), r(m.a.method_calls), r(m.c.mock_calls))
print(m.call_args.args, m.call_args.kwargs, m.call_args[0], m.call_args[1], len(m.call_args))
print(m.call_args == call(2, k="v"), m.call_args == ((2,), {"k": "v"}), m.call_args_list == [call(1), call(2, k="v")])
print(m.mock_calls[2] == call.a(3), m.mock_calls[2][0], m.mock_calls[2].args, type(m.call_args_list).__name__, type(m.mock_calls).__name__)
print(call(1) in m.call_args_list, call(9) in m.call_args_list, call.a.b(4) in m.mock_calls)
print([call.a(3), call.a.b(4)] in m.mock_calls if False else "")
print(r(m.call_args_list[0]), str(m.call_args_list))
print(m.mock_calls.count(call(1)), m.mock_calls.index(call.a(3)))
arg = [1]
m = Mock()
m(arg)
arg.append(2)
print(r(m.call_args))

print("-- call objects")
print(r(call), r(call(1, a=2)), r(call.foo(1).bar), r(call.x), r(call.x()), r(call()), r(call.x.y(1)), r(call(1)(2)))
print(tuple(call(1)), tuple(call), tuple(call.foo(1).bar), len(call(1)), tuple(call(1)(2)))
c = call.foo(1).bar(2).baz
print(r(c), r(c.call_list()), r(call(1).call_list()), r(call.a(1).b(2).call_list()))
print(call(1) == call(1), call(1) == call(2), call(1) != call(2), call.foo(1) == call.foo(1), call.foo(1) == call.bar(1))
print(call(1) == ((1,), {}), call(1) == ("", (1,), {}), call(1) == ("x", (1,), {}), call(1) == ((1,),), call() == ({},), call() == ())
print(call.foo(1) == ("foo", (1,), {}), call.foo(1) == ("bar", (1,), {}), call.foo(1) == ((1,), {}), call.foo() == ("foo",))
print(call(a=1) == ({"a": 1},), call(1) == 1, call(1) == [(1,), {}], call(1, 2) == call(1, 2, c=None))
print(call(ANY) == call(5), call(1, a=ANY) == call(1, a=[]), call.f(ANY) == call.f(2), call.f(ANY) == call.g(2))
print(call(1, a=2).args, call(1, a=2).kwargs, call.foo(3).args, call.foo(3)[0], call.foo(3)[1], call.foo(3)[2])
print(r(call(1, "a", x=[1], y=None)), str(call(1)), str(call.a.b))
print(r(call.count), r(call.count(1)), r(call.index(2)))
print(r(call(**{"a b": 1})), r(call(*range(3))))

print("-- reset_mock")
m = Mock(return_value=5, side_effect=[1, 2])
m.child(3)
m()
m.reset_mock()
print(m.called, m.call_count, m.mock_calls, m.child.called, m.return_value, type(m.side_effect).__name__)
m.reset_mock(return_value=True, side_effect=True)
print(r(m.return_value), m.side_effect)
m = Mock()
m.x.return_value = 3
m.x()
m.reset_mock(return_value=True)
print(r(m.x()), m.x.call_count)
m = Mock()
m.a = 1
m.reset_mock()
print(m.a)
m = Mock()
m.foo.side_effect = KeyError
m.reset_mock(side_effect=True)
print(r(m.foo()))
m = Mock()
m.foo = Mock(return_value=3)
m.reset_mock(return_value=True)
print(r(m.foo()))
m = Mock()
m.return_value = m
m()
m.reset_mock()
print(m.call_count)
show("reset_mock bad kw", lambda: Mock().reset_mock(color=1))
show("reset_mock positional", lambda: Mock().reset_mock(1, 2, 3))

print("-- attach_mock and children")
parent = Mock()
c1 = Mock(return_value=None)
c2 = Mock(name="named")
parent.attach_mock(c1, "child1")
parent.attach_mock(c2, "child2")
c1(1)
c2.x(2)
parent.child1.y()
print(r(c1), r(c2), r(parent.mock_calls), r(parent.method_calls))
p2 = Mock()
loose = Mock()
p2.loose = loose
loose(1)
p2.named = Mock(name="has_name")
p2.named(2)
print(r(loose), r(p2.mock_calls), r(p2.named))
p3 = Mock()
p3.attach_mock(c1, "again")
c1(9)
print(r(c1), r(p3.mock_calls), r(parent.mock_calls[-1:]))
m = Mock()
m.ret = m.return_value
print(r(m.ret))
m = Mock()
other = Mock()
m.side = other.return_value
print(r(m.side))
m = MagicMock()
m.attr = MagicMock()
m.attr()
print(r(m.mock_calls))

print("-- spec")
class Spec:
    cls_attr = 1
    def method(self, a, b=2):
        pass
    @property
    def prop(self):
        return 1
m = Mock(spec=Spec)
print(r(m), r(m.method), r(m.cls_attr), isinstance(m, Spec), r(m.__class__), r(m.prop))
show("missing", lambda: m.missing)
m.missing = 1
print(m.missing)
m = Mock(spec=["a", "b"])
print(r(m.a), r(m))
show("c", lambda: m.c)
m = Mock(spec_set=Spec)
show("set missing", lambda: setattr(m, "nope", 1))
m.method = 3
print(m.method, r(m))
show("get missing", lambda: m.nope)
m = Mock(spec=Spec())
print(r(m), isinstance(m, Spec))
m = Mock(spec=Spec)
m.method(1, 2, 3, 4)
print(r(m.method.call_args))
m = Mock(spec=add)
show("spec function", lambda: m(1, 2, 3))
print(r(m))
m = Mock()
m.mock_add_spec(["x"])
print(r(m.x))
show("after mock_add_spec", lambda: m.y)
m.mock_add_spec(["y"], spec_set=True)
show("after spec_set", lambda: setattr(m, "z", 1))
m.y = 1
print(m.y)
m = NonCallableMock(spec_set=["a"])
show("spec_set get", lambda: m.b)
show("unsafe assert_", lambda: Mock().assert_foo())
show("unsafe assret", lambda: Mock().assret_called())
show("unsafe asert", lambda: Mock().asert_called())
show("unsafe aseert", lambda: Mock().aseert_called())
show("unsafe assrt", lambda: Mock().assrt_called())
print(r(Mock(unsafe=True).assret_called()))
show("missing dunder", lambda: Mock().__foo__)
show("mock prefix", lambda: Mock()._mock_foo)
print(r(Mock()._private), r(Mock().__private))
show("spec typo", lambda: Mock(autospect=Spec))
show("spec typo 2", lambda: Mock(auto_spec=True))
show("spec typo 3", lambda: Mock(set_spec=Spec))

print("-- equality and hashing")
a, b = Mock(), Mock()
print(a == a, a == b, a != b, a != a, hash(a) == hash(a), {a: 1}[a], len({a, b, a}))
print(type(a).__eq__ is object.__eq__, a.__eq__(a), a.__eq__(b), a.__ne__(b))

print("-- configure_mock errors")
show("configure positional", lambda: Mock().configure_mock(1))
m = Mock()
m.configure_mock(**{"a.b.c": 3})
print(m.a.b.c)

print("-- name and parent")
m = Mock(name="m")
print(r(m.a.b.c()), r(m().a), r(m.a()()), r(m.a.return_value.b))
m = MagicMock(name="top")
print(r(m[1]), r(m.x[1]), r(len(m)), r(m.__getitem__))
print(r(Mock(name=None)), r(Mock(name="")))
