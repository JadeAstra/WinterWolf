# string.Template: its pattern as the class makes it, subclasses' overrides, substitute,
# safe_substitute, get_identifiers and is_valid, their errors included.
import string, re
from string import Template as T

def show(f, *a, **k):
    try:
        r = f(*a, **k)
        print(repr(r))
    except Exception as e:
        print(type(e).__name__ + ":", e.args if type(e) is ValueError and len(e.args) > 1 and not isinstance(e.args[1], str) and False else e)

print(repr(T.pattern.pattern))
print(T.pattern.flags, T.flags == re.IGNORECASE, repr(T.idpattern), T.braceidpattern, repr(T.delimiter))
print(type(T.__dict__['pattern']).__name__, 'pattern' in T.__dict__)

class A(T): delimiter = '%'
print(repr(A.pattern.pattern), A.pattern.flags, 'pattern' in A.__dict__)
class B(T):
    idpattern = '[a-z]+'
    braceidpattern = '[A-Z]+'
print(repr(B.pattern.pattern))
class C(T): flags = 0
print(C.pattern.flags)
class D(T): pattern = r'@(?:(?P<escaped>@)|(?P<named>\w+)|{(?P<braced>\w+)}|(?P<invalid>))'
print(D.pattern.pattern, D.pattern.flags, type(D.__dict__['pattern']).__name__)
class E(T): delimiter = '$$'
print(repr(E.pattern.pattern))
class E2(T): delimiter = '.*'
print(repr(E2.pattern.pattern))
class F(T): flags = re.VERBOSE
print(F.pattern.flags)
class F2(F): pass
print(F2.pattern.flags, F2.pattern.pattern == F.pattern.pattern, 'pattern' in F2.__dict__)
class F3(D): delimiter = '#'
print(F3.pattern.pattern == D.pattern.pattern, repr(F3.pattern.pattern[:20]))
try:
    class G(T): pattern = 5
except Exception as e:
    print(type(e).__name__, e)
try:
    class G2(T): idpattern = '(unclosed'
except Exception as e:
    print(type(e).__name__, e)
try:
    class G3(T): delimiter = 5
except Exception as e:
    print(type(e).__name__)
pre = re.compile(r'%(?P<named>[a-z]+)|%(?P<escaped>%)|%{(?P<braced>[a-z]+)}|%(?P<invalid>)')
try:
    class H(T): pattern = pre
except ValueError as e:
    print(e)
class H3(T):
    pattern = pre.pattern
    flags = 0
print(H3('%a %% %{b} x').substitute(a=1, b=2))
try:
    class H4(T): flags = None
except TypeError as e:
    print(e)
class H5(T): flags = re.ASCII
print(H5.pattern.flags, H5('$ä').safe_substitute())

# substitute and safe_substitute
s = T('$who likes $what; ${who}s too, $$5 and $')
show(s.substitute, who='tim', what='kung pao')
show(s.safe_substitute, who='tim', what='kung pao')
show(s.safe_substitute, {'who': 'ann'})
show(T('$who likes $what').substitute, {'who': 'ann', 'what': 'tea'}, what='coffee')
show(T('$who likes $what').substitute, {'who': 'ann'})
show(T('$who likes $what').safe_substitute)
show(T('$who').substitute, {'who': 1}, {'who': 2})
show(T('$who').substitute, {}, {})
show(T('$who').safe_substitute, {}, {})
show(T('${a}${b}').substitute, a=[1, 2], b=None)
show(T('$a$b').substitute, a=1.5, b=(1,))
show(T('$1 dollar').substitute)
show(T('$1 dollar').safe_substitute)
show(T('cost: $').substitute)
show(T('line one\nline two $\nthree').substitute)
show(T('line one\nline two\n  ${bad name}').substitute)
show(T('\n\n$').substitute)
show(T('${').substitute)
show(T('${a').safe_substitute, a=1)
show(T('$A $a').substitute, a='low', A='up')
show(C('$A $a').substitute, a='low', A='up')
show(C('$A $a').safe_substitute, a='low')
show(T('$ä').substitute)
show(T('$_x_1 ${_y}').substitute, _x_1='p', _y='q')
show(A('%x and %{y} and %% and %').safe_substitute, x=1)
show(A('$x %x').substitute, x=2)
show(E('$$x $$$$ $x').substitute, x=3)
show(E2('.*a .*.* x.*').safe_substitute, a=3)
show(B('$abc ${ABC} ${abc}').safe_substitute, abc=1, ABC=2)
show(D('@x @{y} @@ @').safe_substitute, x=1, y=2)

class M:
    def __getitem__(self, k):
        if k == 'x':
            return 'from-M'
        raise KeyError(k)
show(T('$x').substitute, M())
show(T('$y').substitute, M())
show(T('$y $x').safe_substitute, M())
class Bad:
    def __getitem__(self, k):
        raise IndexError(k)
show(T('$y').safe_substitute, Bad())
show(T('$y').substitute, 5)
show(T('$y').safe_substitute, 5)
t = T(template='$a')
print(t.template, t.substitute(a=9))
show(T)
show(T, 'a', 'b')
print(repr(T(5).template))
show(T(5).substitute)
t = T('$x')
t.template = '$y'
show(t.substitute, y=8)

# get_identifiers and is_valid
for text in ['', 'plain', '$a $b ${a} $c $$ $b', '$a $', '$$ $$', '${a} ${b', '$a$b$a', '$1', '${ x}', '$__ $_0']:
    tt = T(text)
    print(repr(text), tt.get_identifiers(), tt.is_valid())
print(B('$abc ${ABC} $ABC ${abc}').get_identifiers(), C('$A $a ${A}').get_identifiers())
print(D('@x @{y} @').get_identifiers(), D('@x @{y} @').is_valid())

class U(T):
    pattern = r'\$(?P<named>[a-z]+)|\$(?P<other>!)'
show(U('$a').substitute, a=1)
show(U('$!').substitute)
show(U('$!').safe_substitute)
show(U('$!').get_identifiers)
show(U('$!').is_valid)
show(U('$a').get_identifiers)
class U2(T):
    pattern = r'\$(?P<named>[a-z]+)|\$(?P<escaped>\$)|\$(?P<braced>!)'
show(U2('$a $$ $!').safe_substitute, a=1)
class W(T):
    pattern = r'\$(?P<named>[a-z]+)|\$(?P<escaped>\$)|\$\{(?P<braced>[a-z]+)\}|\$(?P<invalid>)|(?P<other>\#)'
for f in [lambda t: t.substitute(a=1), lambda t: t.safe_substitute(a=1), lambda t: t.get_identifiers(), lambda t: t.is_valid()]:
    try:
        print(repr(f(W('$a ${a} $$ # x'))))
    except ValueError as e:
        print(len(e.args), e.args[0], e.args[1] is W.pattern)
for f in [lambda t: t.get_identifiers(), lambda t: t.is_valid()]:
    try:
        print(repr(f(W('$ # x'))))
    except ValueError as e:
        print(len(e.args), e.args[0], e.args[1] is W.pattern)
class V(T):
    pattern = r'\$(?P<named>[a-z]*)|\$(?P<escaped>\$)|\$(?P<braced>%)|\$(?P<invalid>)'
show(V('$ x').substitute, **{'': 'empty'})
show(V('$ x').get_identifiers)
show(V('$%').substitute, **{'%': 'pct'})
print(sorted(k for k in vars(T) if not k.startswith('_')))
class NL(T):
    pattern = r'\$(?P<named>[a-z]+)|\$(?P<escaped>\$)|\$\{(?P<braced>[a-z]+)\}|[\n\r\x0c\x85\u2028](?P<invalid>)'
for text in ['ab\ncd', 'a\r\nb', 'x\x0cy', 'a\u2028b', 'a\rb', '\n', '$a\n\n', 'one\x0btwo\x1cthree\x1d\x1e\nfour']:
    show(NL(text).substitute, a=1)
    show(NL(text).safe_substitute)
show(T('a\x0bb\x1c$').substitute)
show(T('a\r\n\r\n$').substitute)
show(T('\u2029\x85 $').substitute)
class I1(T): braceidpattern = ''
print(repr(I1.pattern.pattern.split('\n')[4]))
class I2(T): idpattern = 5
print(repr(I2.pattern.pattern[90:200]), I2('$5 ${5}').safe_substitute({'5': 'five'}))
class I3(T): idpattern = r'[a-z]+'; braceidpattern = None
print(I3('${abc}x $abc').substitute(abc=1))
class I4(T):
    idpattern = None
print(repr(I4.pattern.pattern[90:200]))
class U4(T):
    pattern = r'\$(?P<named>[a-z]+)|\$(?P<escaped>\$)|\$\{(?P<braced>[a-z]+)\}'
class U5(T):
    pattern = r'\$(?P<named>[a-z]+)|\$\{(?P<braced>[a-z]+)\}|\$(?P<invalid>)'
class U6(T):
    pattern = r'\$(?P<invalid>)|\$(?P<named>[a-z]+)'
for cls in [U4, U5, U6]:
    for text in ['$$', '$ ', '$a', '${b}']:
        for f in ['get_identifiers', 'is_valid', 'substitute', 'safe_substitute']:
            try:
                print(cls.__name__, repr(text), f, repr(getattr(cls(text), f)(a=1, b=2) if 'sub' in f else getattr(cls(text), f)()))
            except Exception as e:
                print(cls.__name__, repr(text), f, type(e).__name__, e.args[0])
class H6(T): flags = None
print(H6.pattern.flags, H6('$A').safe_substitute(a=1))
for f in [0, False, '', [], 'x', 1.5]:
    try:
        class H(T): flags = f
        print(repr(f), H.pattern.flags)
    except Exception as e: print(repr(f), type(e).__name__, e)
