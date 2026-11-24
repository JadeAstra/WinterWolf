# types as CPython 3.14 has it: the names of the builtin types, X | Y unions (types.UnionType, the
# same as typing.Union): flattened, without repeats, None as NoneType, compared without order,
# used by isinstance and issubclass; GenericAlias (list[int]) with its origin, arguments and
# parameters; SimpleNamespace, MappingProxyType, new_class, prepare_class, resolve_bases,
# get_original_bases, DynamicClassAttribute and coroutine.
import types


def err(f):
    try:
        r = f()
        print("no error:", r)
    except Exception as e:
        print(type(e).__name__ + ":", e)


def f():
    pass


def g():
    yield 1


async def c():
    pass


class K:
    def m(self):
        pass


print(types.FunctionType is type(f), types.LambdaType is type(f), types.GeneratorType is type(g()), types.BuiltinFunctionType is type(len))
co = c()
print(types.CoroutineType is type(co), types.MethodType is type(K().m), types.ModuleType is type(types), types.NoneType is type(None))
co.close()
print(types.EllipsisType is type(...), types.NotImplementedType is type(NotImplemented), types.BuiltinMethodType is types.BuiltinFunctionType)
print(types.FunctionType.__name__, types.GeneratorType.__name__, types.ModuleType.__name__, types.MethodType.__name__, types.CodeType.__name__)

u = int | str
print(u, type(u).__name__, type(u).__module__, u.__args__, int | str | None, (int | None).__args__)
print(int | int, int | str | int, (int | str) | (bytes | int), list[int] | None, None | int, int | list)
print(u == (str | int), u == (int | str), hash(u) == hash(str | int), u == int, (int | None) == (None | int))
print(isinstance(3, int | str), isinstance(3.0, int | str), isinstance(None, int | None), issubclass(bool, int | str))
err(lambda: isinstance(3, int | list[int]))
err(lambda: int | 3)
err(lambda: 3 | int)
err(lambda: int | "str")
print(type(int | str) is types.UnionType, types.UnionType.__name__, (int | str).__origin__ if hasattr(int | str, "__origin__") else "-")
print(repr(int | None), str(int | dict[str, int] | None), (int | str).__parameters__)

ga = list[int]
print(ga, type(ga) is types.GenericAlias, ga.__origin__, ga.__args__, ga.__parameters__, ga == list[int], ga != list[str])
print(dict[str, list[int]], tuple[int, ...], tuple[()], list[int](range(3)), ga("ab"), type(list[int]()).__name__)
print(hash(ga) == hash(list[int]), dict[str, int].__args__, isinstance([], list), list[int].append, types.GenericAlias(list, (int,)))
err(lambda: isinstance([], list[int]))
err(lambda: issubclass(list, list[int]))


class MyList(list[int]):
    pass


print(MyList.__bases__, MyList.__orig_bases__, types.get_original_bases(MyList), MyList([1, 2]))

ns = types.SimpleNamespace(a=1, b="x")
ns.c = [3]
print(ns, ns.a, ns == types.SimpleNamespace(a=1, b="x", c=[3]), vars(ns), types.SimpleNamespace({"z": 1}, y=2))
del ns.b
print(ns, repr(types.SimpleNamespace()), hasattr(ns, "b"))
err(lambda: types.SimpleNamespace(1))

mp = types.MappingProxyType({"k": 1, "j": 2})
print(mp, mp["k"], len(mp), list(mp), mp.get("z", 0), "j" in mp, mp.copy(), type(mp).__name__, mp | {"q": 3})
err(lambda: mp.__setitem__("k", 2))
err(lambda: types.MappingProxyType([1]))


def body(ns):
    ns["x"] = 5
    ns["hello"] = lambda self: "hi"


N = types.new_class("N", (object,), {}, body)
print(N.__name__, N.x, N().hello(), N.__module__)
meta, ns2, kw = types.prepare_class("P", (int,), {"metaclass": type, "k": 1})
print(meta, ns2, kw)
print(types.resolve_bases((int, list[str])), types.resolve_bases((int,)))


class D:
    @types.DynamicClassAttribute
    def name(self):
        return "inst"


print(D().name, type(D.__dict__["name"]).__name__)
print(sorted(n for n in dir(types) if not n.startswith("_"))[:12])
