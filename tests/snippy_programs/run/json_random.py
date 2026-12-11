# json written and read back over random values and options, and random damage to the text
# read again: what CPython 3.14 writes, reads, and says is wrong, and where.
import json, struct

seed = 20261211

def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n

pieces = ["a", "b", "Z", " ", "\"", "\\", "/", "\n", "\t", "\r", "\x00", "\x1f", "\x7f", "\x80", "é", "ü", "\u2028", "\uffff",
          "\U0001F600", "\ud800", "\udfff", "\ud83d", "{", "}", "[", "]", ":", ",", "0", "-", "e"]

def text():
    return "".join(pieces[draw(len(pieces))] for _ in range(draw(6)))

def number():
    k = draw(8)
    if k == 0:
        return draw(1000) - 500
    if k == 1:
        return (draw(1 << 30) << 40) * (1 if draw(2) else -1)
    if k == 2:
        return 10 ** draw(40) * (1 if draw(2) else -1)
    if k == 3:
        return (draw(100000) - 50000) / (draw(999) + 1)
    if k == 4:
        bits = (draw(1 << 32) << 32) | draw(1 << 32)
        f = struct.unpack("<d", struct.pack("<Q", bits))[0]
        return f
    if k == 5:
        return [0.0, -0.0, 1e16, 1e-5, 1e-7, 1e22, 5e-324, 1.7976931348623157e308, 0.1, 1/3][draw(10)]
    if k == 6:
        return [float("inf"), float("-inf"), float("nan")][draw(3)]
    return draw(2) == 0

def key():
    k = draw(10)
    if k < 6:
        return text()
    if k == 6:
        return draw(100) - 50
    if k == 7:
        return [1.5, -0.0, 1e20, float("inf"), float("nan")][draw(5)]
    if k == 8:
        return [True, False][draw(2)]
    return None

def value(depth):
    k = draw(10 if depth < 4 else 5)
    if k < 2:
        return text()
    if k < 4:
        return number()
    if k == 4:
        return None
    if k < 7:
        return [value(depth + 1) for _ in range(draw(4))]
    if k == 7:
        return tuple(value(depth + 1) for _ in range(draw(3)))
    return {key(): value(depth + 1) for _ in range(draw(4))}

def plain_keys(v):
    if isinstance(v, dict):
        return all(isinstance(k, str) for k in v) and all(plain_keys(x) for x in v.values())
    if isinstance(v, (list, tuple)):
        return all(plain_keys(x) for x in v)
    return True

def options():
    o = {}
    k = draw(6)
    if k == 1:
        o["indent"] = draw(4)
    elif k == 2:
        o["indent"] = ["", "\t", "--", " "][draw(4)]
    elif k == 3:
        o["separators"] = [(",", ":"), (" ,", " : "), (";", "=")][draw(3)]
    elif k == 4:
        o["indent"] = 1
        o["separators"] = (",", ": ")
    if draw(3) == 0:
        o["ensure_ascii"] = False
    if draw(4) == 0:
        o["allow_nan"] = False
    if draw(4) == 0:
        o["sort_keys"] = True
    return o

def show(f):
    try:
        return repr(f())
    except json.JSONDecodeError as e:
        return f"JSONDecodeError {e.msg!r} {e.pos} {e.lineno} {e.colno}"
    except (TypeError, ValueError) as e:
        return f"{type(e).__name__}: {e}"

def damage(s):
    if not s:
        return s
    at = draw(len(s) + 1)
    k = draw(3)
    if k == 0:
        return s[:at] + s[at + 1:]
    ins = ["", "x", "]", "}", ",", ":", "\"", "\\", "0", "-", ".", "e", " ", "\n", "nul", "tru", "[", "{", "1"][draw(19)]
    if k == 1:
        return s[:at] + ins + s[at:]
    return s[:at] + ins + s[at + 1:]

for i in range(1500):
    v = value(0)
    o = options()
    if o.get("sort_keys") and not plain_keys(v):
        del o["sort_keys"]
    try:
        s = json.dumps(v, **o)
    except (TypeError, ValueError) as e:
        print(i, o, f"{type(e).__name__}: {e}")
        continue
    print(i, o, repr(s))
    back = show(lambda: json.loads(s))
    print("  back", back)
    for _ in range(3):
        bad = damage(s)
        print("  ", repr(bad), show(lambda: json.loads(bad)))
