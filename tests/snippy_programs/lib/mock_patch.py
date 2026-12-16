# unittest.mock's patch family: patch, patch.object, patch.dict, patch.multiple, start/stop,
# stopall, as decorators of functions and classes and as context managers.
import io
import re
import unittest
from unittest import mock
from unittest.mock import patch, Mock, MagicMock, sentinel, DEFAULT, PropertyMock, NonCallableMagicMock
import _mock_target as target
from _mock_target import Thing


def r(x):
    return re.sub(r"id='\d+'", "id='X'", repr(x))


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"<module '(\w+)' from '[^']*'>", r"<module '\1'>", re.sub(r"id='\d+'", "id='X'", str(e))))
    else:
        print(label, "=", r(v))


print("-- patch as a context manager")
with patch("_mock_target.greet") as g:
    g.return_value = "patched"
    print(r(g), target.greet("a"), target.use_greet(), g.call_count)
print(target.greet("a"))
with patch("_mock_target.VALUE", 42) as v:
    print(v, target.VALUE)
print(target.VALUE)
with patch("_mock_target.greet", new=lambda n: "new " + n) as g:
    print(target.use_greet(), g("z"))
with patch("_mock_target.greet", return_value="kw") as g:
    print(target.use_greet())
with patch("_mock_target.greet", side_effect=ValueError("se")):
    show("side_effect kw", target.use_greet)
with patch("_mock_target.greet", new_callable=NonCallableMagicMock) as g:
    print(r(g))
with patch("_mock_target.greet", new_callable=lambda: "made") as g:
    print(g, target.greet)
with patch("_mock_target.Thing") as T:
    T.return_value.method.return_value = 9
    print(r(target.Thing), target.Thing().method(1), r(Thing))
with patch("_mock_target.Thing.attr", "other"):
    print(Thing.attr)
print(Thing.attr)
with patch("os.getcwd", return_value="/nowhere") as gc:
    import os
    print(os.getcwd())
print(os.getcwd() != "/nowhere")
p = patch("_mock_target.greet")
print(type(p).__name__, p.attribute, p.new is DEFAULT, r(p.getter()) == r(target), p.is_local if hasattr(p, "is_local") else "")

print("-- patch errors")
show("no dot", lambda: patch("greet"))
show("missing module", lambda: patch("no_such_module_x.y").start())
def missing():
    with patch("_mock_target.nothing"):
        pass
show("missing attr", missing)
def created():
    with patch("_mock_target.nothing", create=True) as n:
        print(r(n), r(target.nothing))
    print(hasattr(target, "nothing"))
created()
show("new and new_callable", lambda: patch("_mock_target.greet", new=1, new_callable=Mock))
show("spec and autospec", lambda: patch("_mock_target.greet", spec=True, autospec=True).start())
show("target not str", lambda: patch(42))
def stop_unstarted():
    p = patch("_mock_target.greet")
    return p.stop()
show("stop unstarted", stop_unstarted)

print("-- patch as a decorator")
@patch("_mock_target.greet")
def deco(g):
    g.return_value = "deco"
    return target.use_greet(), r(g)
print(deco())
print(target.use_greet())
@patch("_mock_target.VALUE", 5)
def deco_new():
    return target.VALUE
print(deco_new(), target.VALUE)
@patch("_mock_target.greet")
@patch("_mock_target.Thing")
def stacked(T, g):
    return r(T), r(g)
print(stacked())
@patch("_mock_target.greet")
def with_args(a, b, g, c=3):
    return a, b, r(g), c
print(with_args(1, 2))
@patch("_mock_target.greet", return_value=7)
def deco_kw(g):
    return target.greet("q")
print(deco_kw())
@patch("_mock_target.greet")
def raises(g):
    raise KeyError("inside")
show("decorated raises", raises)
print(target.use_greet())
print(deco.__name__, stacked.__name__, hasattr(deco, "patchings"), len(stacked.patchings))
@patch.object(Thing, "method", return_value="obj")
def obj_deco(m):
    return Thing().method(1), r(m)
print(obj_deco())

print("-- patch on a class")
@patch("_mock_target.greet", return_value="cls")
class Tests:
    def test_one(self, g):
        return target.greet("x"), r(g)
    def test_two(self, g):
        return g.call_count
    def helper(self):
        return target.greet("y")
t = Tests()
print(t.test_one(), t.test_two(), t.helper())
@patch("_mock_target.greet", return_value="cls")
class Case(unittest.TestCase):
    def test_a(self, g):
        print("in test_a", target.greet("z"))
    def setUp(self):
        print("setUp", target.greet("s"))
suite = unittest.TestLoader().loadTestsFromTestCase(Case)
unittest.TextTestRunner(stream=io.StringIO()).run(suite)
old_prefix = patch.TEST_PREFIX
print(old_prefix)
patch.TEST_PREFIX = "check"
@patch("_mock_target.VALUE", 77)
class Prefixed:
    def check_it(self):
        return target.VALUE
    def test_it(self):
        return target.VALUE
print(Prefixed().check_it(), Prefixed().test_it())
patch.TEST_PREFIX = old_prefix

print("-- patch.object")
with patch.object(Thing, "method") as m:
    m.return_value = 3
    print(Thing().method(5), r(m), m.call_args)
print(Thing().method(5))
with patch.object(Thing, "cm", return_value="pcm"):
    print(Thing.cm())
print(Thing.cm(), Thing.sm(2))
with patch.object(Thing, "sm", side_effect=lambda y: -y):
    print(Thing.sm(3))
print(Thing.sm(3))
with patch.object(Thing, "prop", new_callable=PropertyMock) as pm:
    pm.return_value = "mocked prop"
    print(Thing().prop, r(pm), pm.call_count)
print(Thing().prop)
with patch.object(target, "VALUE", 10):
    print(target.VALUE)
inst = Thing()
with patch.object(inst, "method", return_value="inst"):
    print(inst.method(1), Thing().method(1))
print(inst.method(1), "method" in inst.__dict__)
show("object missing", lambda: patch.object(Thing, "nope").start())
show("object no attr", lambda: patch.object(Thing))
d = {"k": 1}
show("object on dict", lambda: patch.object(d, "k", 2).start())

print("-- start and stop")
p = patch("_mock_target.greet", return_value="started")
g = p.start()
print(target.greet("a"), r(g))
p.stop()
print(target.greet("a"))
show("stop twice", p.stop)
p1 = patch("_mock_target.VALUE", 100)
p2 = patch.object(Thing, "attr", "stopall")
p1.start()
p2.start()
print(target.VALUE, Thing.attr)
patch.stopall()
print(target.VALUE, Thing.attr)
p = patch("_mock_target.VALUE", 3)
print(p.start(), target.VALUE)
p.stop()
p = patch("_mock_target.VALUE", 4)
with p:
    print(target.VALUE)
with p:
    print(target.VALUE)
print(target.VALUE)
nested = patch("_mock_target.VALUE", 8)
nested.start()
show("start twice", nested.start)
print(target.VALUE)
nested.stop()
print(target.VALUE)
patch.stopall()
print(target.VALUE)

print("-- patch.dict")
d = {"a": 1}
with patch.dict(d, {"b": 2}):
    print(d)
print(d)
with patch.dict(d, {"a": 5}, clear=True):
    print(d)
print(d)
with patch.dict(d, c=3, a=9):
    print(d)
print(d)
with patch.dict(d, [("x", 1)]):
    print(d)
with patch.dict(d) as same:
    d["new"] = 1
    print(same is d, d)
print(d)
with patch.dict("_mock_target.CONFIG", {"a": 100}):
    print(target.CONFIG)
print(target.CONFIG)
with patch.dict("os.environ", {"MOCK_TEST_VAR": "yes"}):
    print(os.environ["MOCK_TEST_VAR"])
print("MOCK_TEST_VAR" in os.environ)
@patch.dict(d, {"deco": True})
def dict_deco():
    return dict(d)
print(dict_deco(), d)
@patch.dict(d, {"cls": 1})
class DictTests:
    def test_x(self):
        return dict(d)
    def other(self):
        return dict(d)
print(DictTests().test_x(), DictTests().other())
pd = patch.dict(d, {"s": 1})
pd.start()
print(d)
pd.stop()
print(d)
pd = patch.dict(d, {"s2": 1})
pd.start()
patch.stopall()
print(d)
def dict_raises():
    with patch.dict(d, {"tmp": 1}):
        raise ValueError("in dict")
show("dict raises", dict_raises)
print(d)
show("dict bad values", lambda: patch.dict(d, 5).start())
class Mapping:
    def __init__(self):
        self.data = {"m": 1}
    def __getitem__(self, k):
        return self.data[k]
    def __setitem__(self, k, v):
        self.data[k] = v
    def __delitem__(self, k):
        del self.data[k]
    def keys(self):
        return list(self.data)
    def __iter__(self):
        return iter(self.data)
    def copy(self):
        return dict(self.data)
    def update(self, other):
        self.data.update(other)
    def clear(self):
        self.data.clear()
mp = Mapping()
with patch.dict(mp, {"n": 2}):
    print(mp.data)
print(mp.data)

print("-- patch.multiple")
with patch.multiple("_mock_target", greet=DEFAULT, VALUE=DEFAULT) as values:
    print(sorted(values), r(values["greet"]), r(target.VALUE))
print(target.VALUE, target.greet("m"))
with patch.multiple(Thing, attr="multi", method=DEFAULT) as values:
    print(Thing.attr, sorted(values), r(values["method"]))
print(Thing.attr)
with patch.multiple("_mock_target", VALUE=50, CONFIG={}) as values:
    print(target.VALUE, target.CONFIG, values)
@patch.multiple("_mock_target", greet=DEFAULT)
def multi_deco(greet):
    return r(greet)
print(multi_deco())
@patch.multiple("_mock_target", greet=DEFAULT, VALUE=DEFAULT)
def multi_deco2(**kw):
    return sorted(kw)
print(multi_deco2())
show("multiple none", lambda: patch.multiple("_mock_target"))
with patch.multiple("_mock_target", greet=DEFAULT, new_callable=NonCallableMagicMock) as values:
    print(r(values["greet"]))
@patch("_mock_target.VALUE", 1)
@patch.multiple("_mock_target", greet=DEFAULT)
def mixed(greet):
    return r(greet), target.VALUE
print(mixed())
@patch.multiple("_mock_target", greet=DEFAULT)
@patch("_mock_target.Thing")
def mixed2(T, greet):
    return r(T), r(greet)
print(mixed2())

print("-- patch with spec and autospec")
with patch("_mock_target.Thing", spec=True) as T:
    print(r(T), r(target.Thing))
    show("spec missing attr", lambda: T.nothing)
    print(r(T.method))
with patch("_mock_target.greet", autospec=True) as g:
    g.return_value = "auto"
    print(target.greet("a"), r(g) if False else "", g.call_args)
    show("autospec bad call", lambda: target.greet())
    show("autospec bad call 2", lambda: target.greet(1, 2))
with patch("_mock_target.Thing", autospec=True) as T:
    obj = target.Thing()
    print(r(obj), r(obj.method))
    obj.method(3)
    show("autospec method bad", lambda: obj.method())
    show("autospec missing", lambda: obj.missing)
    print(r(T.mock_calls))
with patch.object(Thing, "method", autospec=True) as m:
    t = Thing()
    t.method(1)
    print(r(m.call_args) == r(mock.call(t, 1)), m.call_count)
with patch("_mock_target.Thing", spec_set=True) as T:
    show("spec_set", lambda: setattr(T, "zzz", 1))
with patch("_mock_target.greet", spec=["a"]) as g:
    print(r(g.a))
    show("spec list", lambda: g.b)
with patch("_mock_target.greet", new_callable=Mock, spec=["c"]) as g:
    print(r(g.c))

print("-- patch returns and DEFAULT")
p = patch("_mock_target.greet", new=sentinel.new)
print(r(p.start()), r(target.greet))
p.stop()
with patch("_mock_target.VALUE") as v:
    print(r(v), type(v).__name__)
with patch("_mock_target.greet", MagicMock(return_value=1)) as g:
    print(target.greet(), r(g))
