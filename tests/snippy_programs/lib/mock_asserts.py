# unittest.mock's assert methods and their messages.
import re
from unittest.mock import Mock, MagicMock, NonCallableMock, call, ANY, sentinel, create_autospec


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", re.sub(r"id='\d+'", "id='X'", repr(v)))


m = Mock()
show("assert_called none", m.assert_called)
show("assert_called_once none", m.assert_called_once)
show("assert_not_called none", m.assert_not_called)
show("assert_called_with none", lambda: m.assert_called_with(1))
show("assert_called_once_with none", lambda: m.assert_called_once_with(1))
show("assert_any_call none", lambda: m.assert_any_call(1))
show("assert_has_calls none", lambda: m.assert_has_calls([call(1)]))
show("assert_has_calls empty", lambda: m.assert_has_calls([]))
m(1, 2, a="x")
show("assert_called", m.assert_called)
show("assert_called_once", m.assert_called_once)
show("assert_not_called", m.assert_not_called)
show("with ok", lambda: m.assert_called_with(1, 2, a="x"))
show("with bad", lambda: m.assert_called_with(1, 2, a="y"))
show("with bad args", lambda: m.assert_called_with(3))
show("with ANY", lambda: m.assert_called_with(ANY, 2, a=ANY))
show("once_with ok", lambda: m.assert_called_once_with(1, 2, a="x"))
show("once_with bad", lambda: m.assert_called_once_with(1))
m()
show("assert_called_once twice", m.assert_called_once)
show("assert_not_called twice", m.assert_not_called)
show("once_with twice", lambda: m.assert_called_once_with())
show("any ok", lambda: m.assert_any_call(1, 2, a="x"))
show("any bad", lambda: m.assert_any_call(5))
show("any bad kw", lambda: m.assert_any_call(x=5))
show("has ok", lambda: m.assert_has_calls([call(1, 2, a="x"), call()]))
show("has wrong order", lambda: m.assert_has_calls([call(), call(1, 2, a="x")]))
show("has any_order", lambda: m.assert_has_calls([call(), call(1, 2, a="x")], any_order=True))
show("has missing", lambda: m.assert_has_calls([call(9)]))
show("has missing any_order", lambda: m.assert_has_calls([call(9), call()], any_order=True))
show("has repeated any_order", lambda: m.assert_has_calls([call(), call()], any_order=True))
show("has tuple form", lambda: m.assert_has_calls([((1, 2), {"a": "x"})]))

n = Mock(name="named")
show("named called", n.assert_called)
show("named once_with", lambda: n.assert_called_once_with(1))
n(1)
n(2)
show("named once", n.assert_called_once)
show("named not_called", n.assert_not_called)
show("named with", lambda: n.assert_called_with(3))
show("named any", lambda: n.assert_any_call(3))
show("named has", lambda: n.assert_has_calls([call(1), call(3)]))

p = Mock()
p.child.method(1)
p.child.method(2, k=3)
show("child once", p.child.method.assert_called_once)
show("child with", lambda: p.child.method.assert_called_with(9))
show("child has", lambda: p.child.method.assert_has_calls([call(5)]))
show("parent has", lambda: p.assert_has_calls([call.child.method(1), call.child.method(2, k=3)]))
show("parent has bad", lambda: p.assert_has_calls([call.child.method(2)]))
show("parent has bad any", lambda: p.assert_has_calls([call.child.method(2)], any_order=True))
show("parent not called", p.assert_not_called)
show("parent mock_calls", lambda: p.mock_calls)
q = Mock()
q()
q.a()
show("not_called with calls", q.assert_not_called)

big = Mock()
for i in range(3):
    big(i, "x" * 10)
show("big once", big.assert_called_once)
show("big with", lambda: big.assert_called_with("y"))

# The message when the expectation itself raises on comparison.
class Bad:
    def __eq__(self, other):
        raise ValueError("cmp")
b = Mock()
b(1)
show("eq raising", lambda: b.assert_called_with(Bad()))

# Equality via ANY and nested structures.
c = Mock()
c([1, 2], {"a": (3, 4)})
show("nested ANY", lambda: c.assert_called_with([ANY, 2], {"a": ANY}))
show("nested bad", lambda: c.assert_called_with([1, 3], {"a": (3, 4)}))

# Mock with a spec of a function: calls matched by signature.
def f(a, b, c=3):
    pass
s = Mock(spec=f)
s(1, 2)
show("spec sig match", lambda: s.assert_called_with(a=1, b=2))
show("spec sig match 2", lambda: s.assert_called_with(1, b=2, c=3))
show("spec sig mismatch", lambda: s.assert_called_with(1, 3))
show("spec any_call", lambda: s.assert_any_call(1, b=2))
show("spec has_calls", lambda: s.assert_has_calls([call(a=1, b=2)]))
af = create_autospec(f)
af(1, 2)
show("autospec sig match", lambda: af.assert_called_once_with(1, 2, 3))
show("autospec sig mismatch", lambda: af.assert_called_once_with(2, 2))
show("autospec bad call", lambda: af(1))
show("autospec bad call kw", lambda: af(1, 2, d=4))
show("autospec has bad", lambda: af.assert_has_calls([call(1, 2, 4)]))

# Assertions return None, call_args after a reset.
r = Mock()
r(1)
print(r.assert_called_with(1), r.assert_called_once(), r.assert_any_call(1))
r.reset_mock()
show("after reset", lambda: r.assert_called_with(1))

# Names of arguments in messages, keyword reprs.
k = Mock()
k("s", b"b", 1.5, None, [1], {"z": 1}, key=object)
show("reprs", lambda: k.assert_called_with())
show("assert_called_with no args no calls", lambda: Mock().assert_called_with())
show("magic once", lambda: MagicMock().__len__.assert_called_once())
mm = MagicMock()
len(mm)
len(mm)
show("magic twice", mm.__len__.assert_called_once)
show("magic calls", lambda: mm.mock_calls)
show("NonCallableMock asserts", lambda: NonCallableMock().assert_not_called())
show("assert_has_calls not list", lambda: Mock().assert_has_calls(call(1)))
