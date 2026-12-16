# unittest.mock in use: subclasses of Mock, mocks as methods, mocks in TestCases with patch,
# context managers, iteration, isinstance with a spec, sentinel, ANY in lists.
import re
import unittest
import io
from unittest import mock
from unittest.mock import Mock, MagicMock, AsyncMock, NonCallableMock, patch, call, ANY, sentinel, DEFAULT, create_autospec
import _mock_target as target


def r(x):
    return re.sub(r"id='\d+'", "id='X'", repr(x))


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", r(v))


print("-- subclasses")
class Sub(Mock):
    def extra(self):
        return "extra"
s = Sub()
print(r(s), r(s.child), type(s.child).__mro__[1].__name__, s.extra(), r(s()))
class Named(MagicMock):
    def __init__(self, *args, **kwargs):
        super().__init__(*args, **kwargs)
        self.made = True
n = Named(name="nm")
print(r(n), n.made, r(n.a), n.a.made, len(n))
class NoCall(NonCallableMock):
    pass
print(r(NoCall().x))

print("-- mocks as attributes of classes")
class Service:
    fetch = Mock(return_value="fetched")
    def run(self):
        return self.fetch(1)
print(Service().run(), Service.fetch.call_args)
svc = Service()
svc.run = Mock(return_value="instance")
print(svc.run(), Service().run())

print("-- iteration and context managers")
m = MagicMock()
m.__iter__.return_value = [1, 2, 3]
print(list(m), list(m), [x for x in m])
m.__getitem__.side_effect = lambda k: k * 2
print(m[3], m["a"])
m.__contains__.return_value = True
print(5 in m)
cm = MagicMock()
cm.__enter__.return_value = "entered"
with cm as v:
    print(v)
print(r(cm.mock_calls))
def suppress():
    cm.__exit__.return_value = True
    with cm:
        raise ValueError("gone")
    return "suppressed"
print(suppress())
m = MagicMock()
m.__len__.return_value = 4
m.__bool__.return_value = False
print(len(m), bool(m), "yes" if m else "no")
m.__str__.return_value = "as str"
print(str(m), f"{m}")
m.__int__.return_value = 9
print(int(m))
m.__lt__.return_value = True
print(m < 1)

print("-- isinstance and specs")
d = Mock(spec=dict)
print(isinstance(d, dict), isinstance(d, Mock), isinstance(d, list), r(d.__class__))
l = MagicMock(spec=list)
print(isinstance(l, list), len(l), r(l.append(1)))
show("spec missing", lambda: l.nothing)
t = Mock(spec=target.Thing)
print(isinstance(t, target.Thing), r(t.method(1)))
show("spec missing 2", lambda: t.other)
t2 = Mock(spec_set=target.Thing)
show("spec_set new", lambda: setattr(t2, "zz", 1))
t2.attr = 5
print(t2.attr)

print("-- sentinel and ANY")
m = Mock(return_value=sentinel.result)
print(m() is sentinel.result, sentinel.result, sentinel.result is sentinel.result, sentinel.a is sentinel.b)
m = Mock()
m(1, [1, 2], {"k": object()})
m.assert_called_with(1, ANY, {"k": ANY})
print(m.call_args == call(ANY, ANY, ANY), [ANY, 2] == [1, 2], r(ANY))
print(DEFAULT, r(DEFAULT))

print("-- in a TestCase with patch")
class T(unittest.TestCase):
    @patch("_mock_target.greet")
    def test_greet(self, g):
        g.return_value = "x"
        self.assertEqual(target.use_greet(), "x")
        g.assert_called_once_with("x")

    @patch.object(target.Thing, "method", return_value=3)
    def test_method(self, m):
        self.assertEqual(target.Thing().method(1), 3)
        m.assert_called_once_with(1)

    def test_with(self):
        with patch("_mock_target.VALUE", 10):
            self.assertEqual(target.VALUE, 10)
        self.assertEqual(target.VALUE, 1)

    def test_fails(self):
        m = Mock()
        m(1)
        m.assert_called_with(2)

stream = io.StringIO()
result = unittest.TextTestRunner(stream=stream, verbosity=0).run(unittest.TestLoader().loadTestsFromTestCase(T))
print(result.testsRun, len(result.failures), len(result.errors))
print(result.failures[0][1].strip().splitlines()[-3:])

print("-- side effects in turn")
m = Mock(side_effect=[1, ValueError("two"), 3])
print(m())
show("second", m)
print(m())
show("exhausted", m)
m = Mock(side_effect=lambda x: x + 1)
print(m(1), m(5), m.call_args_list)
m.side_effect = None
m.return_value = "rv"
print(m(0))

print("-- attach_mock and method_calls")
parent = Mock()
child1 = Mock(return_value=None)
child2 = Mock(return_value=None)
parent.attach_mock(child1, "child1")
parent.attach_mock(child2, "child2")
child1(1)
child2(2)
print(parent.mock_calls, parent.method_calls)
manager = Mock()
manager.a.b(1)
manager.c(2)()
print(manager.method_calls, manager.mock_calls)
print(manager.mock_calls == [call.a.b(1), call.c(2), call.c()()])

print("-- create_autospec in use")
def add(a, b=2, *, c=3):
    return a + b + c
fake = create_autospec(add, return_value=10)
print(fake(1), fake(1, b=5, c=1), fake.call_args_list)
fake.assert_called_with(1, b=5, c=1)
fake.assert_any_call(1)
show("autospec bad kw", lambda: fake(1, d=4))
print(fake.mock.call_count, fake.call_count, fake.called)
fake.reset_mock()
print(fake.call_count)
print("done")
