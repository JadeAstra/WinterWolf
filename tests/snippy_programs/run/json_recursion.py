# A value inside itself with check_circular=False, and one nested past the stack: a RecursionError
# that can be caught, from dumps, dump and iterencode alike, and json works on after it. (The
# message and its notes are left out: CPython's C encoder's tell its C stack's size.)
import io
import json

a = []
a.append(a)
d = {}
d["k"] = d
deep = []
for i in range(100000):
    deep = [deep]
# Each option once. Snippy's json goes on until ww's stack ends, far past CPython's 1,000 levels:
# an indent's text grows with each level, so it is tried with dumps alone (dump took 5 s).
try:
    json.dumps(a, check_circular=False, indent=1)
except RecursionError as e:
    print("list dumps indent", type(e).__name__)
for v, name, kws in ((a, "list", ({},)), (d, "dict", ({}, {"sort_keys": True})),
                     ([1, {"x": a}], "inner", ({}, {"default": str}))):
    for kw in kws:
        for how, f in (("dumps", lambda: json.dumps(v, check_circular=False, **kw)),
                       ("dump", lambda: json.dump(v, io.StringIO(), check_circular=False, **kw)),
                       ("iterencode", lambda: list(json.JSONEncoder(check_circular=False, **kw).iterencode(v)))):
            try:
                f()
                print(name, how, kw, "no error")
            except RecursionError as e:
                print(name, how, kw, type(e).__name__)
for how, f in (("dumps", lambda: json.dumps(deep)), ("dump", lambda: json.dump(deep, io.StringIO()))):
    try:
        f()
    except RecursionError as e:
        print("deep", how, type(e).__name__)
class O:
    pass
try:
    json.dumps(O(), check_circular=False, default=lambda x: [x])
except RecursionError as e:
    print("default", type(e).__name__)
# With the check, CPython's ValueError.
try:
    json.dumps(a)
except ValueError as e:
    print(e)
print(json.dumps({"after": [1, 2.5, None]}))
