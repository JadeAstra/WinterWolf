# Core cases: complex has no int/float conversions, classmethod and staticmethod objects with
# attributes of their own, a lambda's frame name, types.ModuleType, globals() deletions, the
# reprs of builtins, exit/quit/help, a bound method's missing attribute.
import sys, types, traceback, builtins, math


IMAG = 1j


def t(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__ + ':', e)


print('-- complex')
for name in ['__int__', '__float__', '__index__', '__trunc__', '__floor__', '__ceil__', '__round__', '__divmod__',
             '__rdivmod__', '__floordiv__', '__rfloordiv__', '__mod__', '__rmod__', '__complex__', '__abs__', '__add__',
             '__pow__', '__neg__', '__bool__', '__getnewargs__', '__truediv__', '__rtruediv__']:
    print(name, hasattr(complex, name), hasattr(1j, name), name in dir(complex))
t(lambda: int(1 + 2j)); t(lambda: int(complex(3, 0))); t(lambda: float(1j)); t(lambda: round(1j)); t(lambda: round(1j, 2))
t(lambda: complex.__int__); t(lambda: (1j).__int__()); t(lambda: (1j).__float__); t(lambda: math.trunc(1j)); t(lambda: math.floor(1j))
t(lambda: math.ceil(2j)); t(lambda: 1j // 2); t(lambda: 2 // 1j); t(lambda: 1j % 2); t(lambda: 2 % 1j); t(lambda: divmod(1j, 2))
t(lambda: divmod(2, 1j)); t(lambda: abs(3 + 4j)); t(lambda: 1j ** 2); t(lambda: (2j).__mul__(2)); t(lambda: (2j).__rtruediv__(1))
t(lambda: 1j < 2); t(lambda: [k for k in dir(complex) if not k.startswith('_') and k not in ('real', 'imag')]); t(lambda: operator_index(1j))
t(lambda: '%d' % 1j); t(lambda: '%f' % 1j); t(lambda: range(1j)); t(lambda: [1, 2][IMAG]); t(lambda: int.__new__(int, 1j))
t(lambda: (1+2j).__getnewargs__()); t(lambda: complex(1j)); t(lambda: (1j).__complex__())


class Cx(complex):
    def __int__(self):
        return 7
t(lambda: int(Cx(1, 2)))


def operator_index(x):
    import operator
    return operator.index(x)


print('-- classmethod and staticmethod attributes')


def f(x):
    "f doc"
    return x
f.tag = 'T'
for kind in (classmethod, staticmethod):
    o = kind(f)
    t(lambda: o.tag); t(lambda: o.__doc__); t(lambda: o.__name__); t(lambda: o.__qualname__); t(lambda: o.__module__)
    t(lambda: o.__wrapped__ is f); t(lambda: o.__func__ is f); t(lambda: o.__dict__); t(lambda: o.__isabstractmethod__)
    o.x = 1
    t(lambda: o.x); t(lambda: sorted(o.__dict__)); t(lambda: hasattr(f, 'x')); t(lambda: vars(o)['x'])
    t(lambda: o.missing)
    del o.x
    t(lambda: o.x)

    def delete_again():
        del o.x
    t(delete_again)

    def set_dict():
        o.__dict__ = {'y': 2}
        return o.y, o.__dict__
    t(set_dict)

    def set_bad_dict():
        o.__dict__ = 5
    t(set_bad_dict)

    def del_dict():
        del o.__dict__
    t(del_dict)
    for ro in ('__func__', '__wrapped__', '__isabstractmethod__'):
        def set_ro():
            setattr(o, ro, len)
        t(set_ro)

        def del_ro():
            delattr(o, ro)
        t(del_ro)

    def rename():
        o2 = kind(f)
        o2.__name__ = 'renamed'
        return o2.__name__, f.__name__, o2.__qualname__
    t(rename)
    t(lambda: type(o).__name__)
    t(lambda: setattr(o, 'z', 3) or getattr(o, 'z'))
    t(lambda: sorted(kind(len).__dict__))
    t(lambda: kind(len).__name__)
    t(lambda: kind(len).__module__)


def later():
    pass
cm = classmethod(later)
later.__doc__ = 'set after'
t(lambda: cm.__doc__)
t(lambda: classmethod(later).__doc__)


class C:
    @classmethod
    def m(cls):
        "m doc"
        return cls.__name__

    @staticmethod
    def s():
        "s doc"
        return 's'
    m.extra = 5
    s.extra = 6
t(lambda: C.__dict__['m'].extra); t(lambda: C.__dict__['s'].extra); t(lambda: C.m.__doc__); t(lambda: C.s.__doc__)
t(lambda: C.__dict__['m'].__doc__); t(lambda: C.m.extra); t(lambda: C.s.extra); t(lambda: C.m()); t(lambda: C.s())
t(lambda: repr(C.__dict__['s'])[:30]); t(lambda: repr(C.__dict__['m'])[:30]); t(lambda: C.__dict__['m'].__name__)
t(lambda: C.__dict__['m'].__qualname__); t(lambda: C().m()); t(lambda: C().s())


class D2:
    def f(self):
        pass
for g in [lambda: D2().f.nope, lambda: C.m.nope, lambda: C().m.nope, lambda: C.s.nope]:
    try:
        g()
    except AttributeError as e:
        print(e, e.name, type(e.obj).__name__)
try:
    D2().f.nope = 1
except AttributeError as e:
    print(e, e.name)

print('-- a lambda in a method')


class D:
    def m(self):
        g = lambda: 1 / 0
        return g

    def n(self):
        h = lambda: [1 / 0 for x in [1]]
        return h

    def o(self):
        def inner():
            return 1 / 0
        return inner

    def p(self):
        return lambda: (lambda: 1 / 0)

    k = staticmethod(lambda: 1 / 0)
    q = (lambda: 1 / 0)


def top():
    return lambda: 1 / 0


g = D().m()
print(g.__name__, g.__qualname__, D().n().__qualname__, g.__code__.co_name, g.__code__.co_qualname)
print(D().p().__qualname__, D().p()().__qualname__, D.k.__qualname__, D.q.__qualname__, top().__qualname__)
for fn in [D().m(), D().n(), D().o(), D().p()(), top(), D.k, D.q, lambda: 1 / 0]:
    try:
        fn()
    except ZeroDivisionError:
        print([fr.name for fr in traceback.extract_tb(sys.exc_info()[2])])
try:
    D().m()()
except ZeroDivisionError:
    print([l for l in traceback.format_exc().splitlines() if l.strip().startswith('File')][-1].split(', ')[-1])

print('-- types.ModuleType')
m = types.ModuleType('mymod')
print(m, m.__name__, m.__doc__, sorted(vars(m)), repr(m), str(m))
m2 = types.ModuleType('m2', 'the doc')
print(m2.__doc__, m2.__spec__, m2.__loader__, m2.__package__, m2.__name__)
t(lambda: types.ModuleType()); t(lambda: types.ModuleType(5)); t(lambda: types.ModuleType('a', 'b', 'c'))
t(lambda: types.ModuleType(name='kw', doc='d').__doc__); t(lambda: types.ModuleType('kw', doc='d2').__doc__)
t(lambda: types.ModuleType(doc='d')); t(lambda: types.ModuleType('a', name='b')); t(lambda: types.ModuleType('a', 'b', doc='c'))
t(lambda: types.ModuleType('a', other=1)); t(lambda: types.ModuleType(None)); t(lambda: types.ModuleType(b'x'))
t(lambda: types.ModuleType('a', None).__doc__); t(lambda: types.ModuleType('a', 5).__doc__); t(lambda: types.ModuleType(''))
m.x = 1
print(m.x, isinstance(m, types.ModuleType), type(m) is type(sys), type(m).__name__)
t(lambda: m.nothing)
del m.x
t(lambda: m.x)


def del_again():
    del m.x
t(del_again)
m.__doc__ = 'changed'
print(m.__doc__, sorted(vars(m)))
exec('def hello():\n    return "hi from " + __name__\nvalue = 41 + 1', m.__dict__)
print(m.hello(), m.value, m.hello.__module__, sorted(k for k in vars(m) if not k.startswith('__')))
print(types.ModuleType('a') == types.ModuleType('a'), dir(types.ModuleType('d'))[:3])

print('-- del globals()[name]')
zz = 1
del globals()['zz']
t(lambda: zz)
try:
    print(zz)
except NameError as e:
    print('NameError', e)
try:
    del globals()['nope']
except KeyError as e:
    print('KeyError', e)
globals()['made'] = 3
print(made)
del globals()['made']
print('made' in globals())


def make_global():
    global made2
    made2 = 1
make_global()
del globals()['made2']
t(lambda: made2)
x1 = 5


def drop_x1():
    global x1
    del x1
drop_x1()
try:
    print(x1)
except NameError as e:
    print('NameError', e)
y1 = 2


def drop_y1():
    del globals()['y1']
drop_y1()
try:
    print(y1)
except NameError as e:
    print('NameError', e)
y2 = 2
gl = globals()
del gl['y2']
try:
    print(y2)
except NameError as e:
    print('NameError', e)
z1 = 3
print(globals().pop('z1'))
try:
    print(z1)
except NameError as e:
    print('NameError', e)
t(lambda: globals().pop('z1'))
print(globals().pop('z1', 'default'))
w1 = 4


def read_w1():
    return w1
del globals()['w1']
t(read_w1)
for k in ['q1', 'q2']:
    globals()[k] = k
del globals()['q1']
print('q1' in globals(), q2)
v = 1
globals().update({'v': 9})
print(v, globals().setdefault('v', 5), globals().get('v'))
ns = {}
exec("a = 1\ndel globals()['a']\nprint('a' in globals())", ns)
exec("b = 1\ndel globals()['b']\ntry:\n    b\nexcept NameError as e:\n    print(e)", {})
exec("c = 1\ndel c\ntry:\n    c\nexcept NameError as e:\n    print(e)")
t(lambda: c)
try:
    del zz
except NameError as e:
    print('NameError', e)

print('-- builtins')
for name in sorted(dir(builtins)):
    value = getattr(builtins, name)
    if isinstance(value, type) or name in ('copyright', 'credits', 'license', '__build_class__', 'map', 'filter', 'zip', 'enumerate', 'reversed'):
        continue
    if name.startswith('__') and name not in ('__import__', '__build_class__'):
        continue
    print(name, repr(value), str(value), type(value).__name__)
print(repr(builtins.len) == repr(len), len is builtins.len, [len, abs], {'f': print})
print(f"{len!r} {len!s} {len}", '%r %s' % (len, len), format(len), ascii(len))
print(len.__self__ is builtins, type(len.__self__).__name__, len.__module__, len.__name__, len.__qualname__)
print(repr(len.__self__), print.__self__ is builtins, abs.__self__.__name__)
print(repr(math.sqrt), math.sqrt.__self__ is math, math.sqrt.__module__, math.floor.__qualname__, math.sqrt.__name__)
print(repr(exit), repr(quit), repr(help), str(exit), exit.name, quit.name, exit.eof, callable(exit), callable(help))
print(type(exit).__name__, type(help).__name__, type(exit).__module__, type(quit) is type(exit))
try:
    exit(3)
except SystemExit as e:
    print('SystemExit', e.code)
try:
    quit()
except SystemExit as e:
    print('SystemExit', e.code)
try:
    exit('bye')
except SystemExit as e:
    print('SystemExit', e.code)
t(lambda: exit(1, 2))
t(lambda: exit.nope)
print(help.__call__ is not None)
print(repr(int.from_bytes)[:40], repr(dict.fromkeys)[:40], repr(float.fromhex)[:40], repr(bytes.fromhex)[:38])
print(repr(int.__add__), repr(type.__call__), repr(str.__len__), repr(list.__getitem__),
      repr(dict.__getitem__), repr(dict.__contains__), repr(set.__contains__), repr(str.__contains__), repr(list.__iter__))
print(repr(str.upper), repr(list.append), repr(int.__format__), repr(float.__round__), repr(list.__reversed__), repr(int.__eq__))
print(repr((1).__add__)[:32], repr("".__len__)[:32], repr([].__getitem__)[:38], repr({}.__getitem__)[:38], repr([].append)[:37])
print(repr("".upper)[:34], repr((1).__format__)[:36], repr((1.5).__round__)[:37])
