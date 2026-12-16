# unittest.mock's magic methods: MagicMock's defaults, configuring them, magic methods on Mock.
import re
from unittest.mock import Mock, MagicMock, NonCallableMagicMock, AsyncMock, call, sentinel


def r(x):
    return re.sub(r"id='\d+'", "id='X'", repr(x))


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", r(v))


print("-- defaults")
m = MagicMock()
print(len(m), list(m), bool(m), int(m), float(m), m.__complex__(), m.__index__(), 3 in m)
print(str(m) == r(m) or re.sub(r"id='\d+'", "id='X'", str(m)), type(hash(m)).__name__, hash(m) == hash(m), m.__sizeof__() > 0)
show("lt", lambda: m < 1)
show("ge", lambda: m >= 1)
show("lt NotImplemented", lambda: m.__lt__(1))
print(m == m, m == 1, m != m, m != 1)
print(r(m + 1), r(1 + m), r(m - 1), r(m * 2), r(m / 2), r(m // 2), r(m % 2), r(m ** 2), r(-m), r(+m), r(abs(m)), r(~m))
print(r(m & 1), r(m | 1), r(m ^ 1), r(m << 1), r(m >> 1), r(m @ 1), r(divmod(m, 2)))
print(r(round(m)), r(m[0]), r(m["k"]))
import math
print(r(math.floor(m)), r(math.ceil(m)), r(math.trunc(m)))
x = MagicMock()
x += 1
print(r(x))
m[1] = 2
del m[3]
with m as entered:
    print(r(entered))
print(r(m.__enter__.return_value) == r(entered), m.__exit__.return_value)
import os
print(re.sub(r"\d+", "N", os.fspath(MagicMock())))

print("-- configuring")
m = MagicMock()
m.__len__.return_value = 5
m.__iter__.return_value = iter([1, 2])
m.__getitem__.side_effect = lambda k: k * 2
m.__contains__.return_value = True
m.__bool__.return_value = False
m.__int__.return_value = 7
m.__str__.return_value = "text"
m.__lt__.return_value = True
m.__eq__.return_value = 99
print(len(m), list(m), m[3], 5 in m, bool(m), int(m), str(m), m < 0, m == 1)
m.__iter__.return_value = [4, 5]
print(list(m), list(m))
m.__hash__.return_value = 12
print(hash(m))
m.__exit__.return_value = True
with m:
    raise ValueError("swallowed")
print("swallowed ok", m.__exit__.call_args[0][0], m.__exit__.call_args[0][1])
m = MagicMock()
m.__len__ = Mock(return_value=8)
print(len(m))
m.__getitem__ = lambda self, k: ("item", k)
print(m[1])
m.__len__ = lambda self: 11
print(len(m))
del m.__len__
show("deleted len", lambda: len(m))
show("deleted len attr", lambda: m.__len__)
m = MagicMock()
m.__eq__ = lambda self, other: True
print(m == 3, m != 3)
m = MagicMock()
m.__iter__ = lambda self: iter("xy")
print(list(m))
m = MagicMock()
m.__eq__.return_value = False
print(m == m)
m = MagicMock()
m.__ne__.return_value = False
print(m != 1)

print("-- magic on Mock")
m = Mock()
show("len Mock", lambda: len(m))
show("iter Mock", lambda: iter(m))
show("Mock getitem", lambda: m[0])
show("Mock __len__ attr", lambda: m.__len__)
m.__len__ = lambda self: 3
print(len(m))
m.__iter__ = Mock(return_value=iter([7]))
print(list(m))
m.__str__ = Mock(return_value="mstr")
print(str(m))
m.__getitem__ = Mock(side_effect=KeyError)
show("Mock getitem side_effect", lambda: m[1])
m.__lt__ = lambda self, other: "less"
print(m < 1)
m.__call__ = lambda self: "x"
print(r(m()))
show("unsupported magic", lambda: setattr(m, "__getattr__", lambda self, n: 1))
show("unsupported magic 2", lambda: setattr(m, "__setattr__", lambda *a: 1))
show("unsupported __new__", lambda: setattr(m, "__new__", lambda *a: 1))
show("unknown dunder", lambda: setattr(m, "__foo__", 1))
print(m.__foo__ if hasattr(m, "__foo__") else "no __foo__")
other = Mock()
print(hasattr(other, "__len__"), hasattr(m, "__len__"))
print(r(type(m)), r(type(other)), type(m) is type(other))

print("-- NonCallableMagicMock and spec")
n = NonCallableMagicMock()
print(len(n), list(n))
show("call it", lambda: n())
class WithLen:
    def __len__(self):
        return 1
s = MagicMock(spec=WithLen)
print(len(s))
show("spec no iter", lambda: iter(s))
show("spec no getitem", lambda: s[0])
s2 = MagicMock(spec=["__iter__"])
print(list(s2))
show("spec list no len", lambda: len(s2))
m = MagicMock()
m.mock_add_spec([])
show("after add_spec", lambda: len(m))

print("-- calls recorded")
m = MagicMock()
len(m)
m[1]
m["a"] = 2
str(m)
bool(m)
1 in m
int(m)
m == 1
m != 2
m + 1
-m
print(r(m.mock_calls))
print(r(m.method_calls))
m.reset_mock()
print(r(m.mock_calls), m.__len__.call_count)
p = MagicMock()
p.child.__len__.return_value = 4
print(len(p.child), r(p.mock_calls))

print("-- iteration, context and bool corners")
m = MagicMock()
m.__iter__.return_value = iter([1, 2, 3])
print(list(m), list(m))
m = MagicMock()
m.__iter__.side_effect = lambda: iter([9])
print(list(m), list(m))
m = MagicMock()
m.__enter__.return_value = sentinel.ctx
with m as v:
    print(r(v))
m.__bool__.return_value = 0
show("bool returns 0", lambda: bool(m))
m = MagicMock()
m.__len__.return_value = -1
show("len -1", lambda: len(m))
m = MagicMock()
m.__index__.return_value = 2
print([10, 20, 30][m])
m = MagicMock()
m.__int__.return_value = "s"
show("int returns str", lambda: int(m))
m = MagicMock()
m.__getitem__.return_value = 3
m.__setitem__.side_effect = TypeError("ro")
print(m[0])
show("setitem error", lambda: m.__setitem__(1, 2))
m = MagicMock()
m.__str__.return_value = "S"
print("%s" % m, f"{m!s}", format(m, "") if False else "")
m = MagicMock()
print(r(m.__aenter__), r(m.__aexit__), r(m.__aiter__), r(m.__anext__))
mm = MagicMock()
mm.__len__.return_value = 2
mm.configure_mock(**{"__iter__.return_value": iter([5])})
print(len(mm), list(mm))
mm2 = MagicMock(**{"__len__.return_value": 6})
print(len(mm2))
print(r(MagicMock(name="mm").__len__))
