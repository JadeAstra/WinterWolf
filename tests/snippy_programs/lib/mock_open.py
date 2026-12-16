# unittest.mock's mock_open: reading, lines, iteration, writing, read_data, patched open.
import re
from unittest.mock import mock_open, patch, call, MagicMock, Mock

# Snippy compiles a call of a builtin that the module never binds straight to the builtin, so the
# module binds open itself, and its open is what is patched.
open = open


def r(x):
    return re.sub(r"id='\d+'", "id='X'", repr(x))


def show(label, f):
    try:
        v = f()
    except BaseException as e:
        print(label, "->", type(e).__name__ + ":", re.sub(r"id='\d+'", "id='X'", str(e)))
    else:
        print(label, "=", r(v))


m = mock_open(read_data="line1\nline2\nline3")
print(r(m))
with patch("__main__.open", m):
    with open("f.txt") as f:
        print(r(f), repr(f.read()))
    with open("f.txt") as f:
        print(repr(f.readline()), repr(f.readline()), repr(f.readline()), repr(f.readline()))
    with open("f.txt") as f:
        print(f.readlines())
    with open("f.txt") as f:
        print([line for line in f])
    with open("f.txt") as f:
        print(repr(f.readline()), f.readlines())
    with open("f.txt") as f:
        print(repr(f.read(3)), repr(f.read()) if False else "")
    with open("f.txt") as f:
        print(list(f))
    with open("f.txt") as f:
        print(next(f), next(f))
print(r(m.mock_calls))
print(m.call_count, r(m.call_args_list))
m.assert_called_with("f.txt")
h = m.return_value
print(r(h), r(h.read), h.read.call_count, h.readline.call_count)
print(r(m()), m() is h)

print("-- writing")
m = mock_open()
with patch("__main__.open", m):
    with open("out.txt", "w") as f:
        f.write("hello")
        f.write(" world")
        f.writelines(["a", "b"])
m.assert_called_once_with("out.txt", "w")
handle = m()
print(r(handle.write.call_args_list), r(handle.writelines.call_args))
handle.write.assert_any_call("hello")
print(r(m.mock_calls))

print("-- read_data reset per open")
m = mock_open(read_data="abc")
with patch("__main__.open", m):
    a = open("x")
    print(repr(a.read()), repr(a.read()))
    b = open("x")
    print(repr(b.read()))
m = mock_open(read_data="")
with patch("__main__.open", m):
    with open("e") as f:
        print(repr(f.read()), repr(f.readline()), f.readlines(), list(f))
m = mock_open(read_data="no newline")
with patch("__main__.open", m):
    with open("e") as f:
        print(f.readlines())
    with open("e") as f:
        print(list(f))
m = mock_open(read_data="a\n\nb\n")
with patch("__main__.open", m):
    with open("e") as f:
        print(f.readlines())
m = mock_open(read_data=b"bytes\ndata")
with patch("__main__.open", m):
    with open("b", "rb") as f:
        print(f.read())
    with open("b", "rb") as f:
        print(f.readline(), f.readlines())
    with open("b", "rb") as f:
        print(list(f))

print("-- configuring the handle")
m = mock_open(read_data="data")
m.return_value.read.return_value = "override"
with patch("__main__.open", m):
    print(open("x").read())
m = mock_open(read_data="1\n2\n")
m.return_value.readline.side_effect = ["first\n", "second\n"]
with patch("__main__.open", m):
    f = open("x")
    print(f.readline(), f.readline())
m = mock_open()
m.return_value.__iter__.return_value = iter(["it1", "it2"])
print(list(m()))

print("-- mock_open on an existing mock")
existing = MagicMock()
mo = mock_open(existing, read_data="xyz")
print(mo is existing, mo().read())
mo2 = mock_open(read_data="q")
mo2.read_data = "changed"
print(mo2().read())
with patch("__main__.open", mock_open(read_data="ctx")) as mocked:
    with open("p") as f:
        print(f.read())
    mocked.assert_called_once_with("p")
print(r(mocked.return_value.__enter__.return_value) == r(mocked.return_value))
m = mock_open(read_data="x\ny\n")
with patch("__main__.open", m):
    f = open("i")
    for line in f:
        print(repr(line))
    f.close()
    f.close.assert_called_once_with()
    print(r(f.close.mock_calls))
print("done")
