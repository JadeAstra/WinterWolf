# The name a call error gives a function, a method, a builtin and a library class's method.
import json
def f(a=0): pass
class C:
    def m(self, a=0): pass
for g in [f, C().m, C.m, dict(a=1).update, print, json.JSONDecoder().__init__, sorted, len]:
    try:
        g(a=1, **{"a": 2})
    except TypeError as e:
        print(e)
