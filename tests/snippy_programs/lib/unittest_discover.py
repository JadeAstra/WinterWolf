# unittest's test discovery: TestLoader.discover over folders made here (packages, load_tests,
# patterns, files that fail to import or skip), its errors, and unittest.main's discover.
import io
import os
import re
import sys
import unittest

ROOT = '_disc_tree'
CWD = os.getcwd()


def clean(s):
    s = str(s)
    for c in (repr(CWD)[1:-1], CWD):
        s = s.replace(c, 'CWD')
    s = s.replace('\\\\', '/').replace('\\', '/')
    return re.sub(r'in \d+\.\d+s', 'in Xs', s)


def rm(p):
    if os.path.isdir(p):
        for n in os.listdir(p):
            rm(os.path.join(p, n))
        os.rmdir(p)
    elif os.path.exists(p):
        os.remove(p)


def build(tree, base):
    os.makedirs(base, exist_ok=True)
    for k, v in tree.items():
        p = os.path.join(base, k)
        if isinstance(v, dict):
            build(v, p)
        else:
            with open(p, 'w') as f:
                f.write(v)


def ids(suite):
    out = []
    for t in suite:
        out.append(ids(t) if isinstance(t, unittest.TestSuite) else t.id())
    return out


def flat(suite):
    for t in suite:
        if isinstance(t, unittest.TestSuite):
            yield from flat(t)
        else:
            yield t


def case(cls, *names, extra=''):
    body = ''.join('    def %s(self): pass\n' % n for n in names) or '    pass\n'
    return 'import unittest\n%sclass %s(unittest.TestCase):\n%s' % (extra, cls, body)


def last_line(lines):
    # (A SyntaxError's own lines, which CPython's traceback shows and Snippy's does not, left out.)
    last = lines[-1]
    return last.split(' (')[0] if last.startswith('SyntaxError') else last


def show_errors(loader):
    print('errors:', len(loader.errors))
    for e in loader.errors:
        lines = clean(e).rstrip('\n').split('\n')
        print('  first:', lines[0])
        for line in lines[1:-1]:
            if line.startswith('  File "CWD') and ', in ' in line:
                print('  frame:', line.strip())
        print('  last:', last_line(lines))


rm(ROOT)

print('--- a flat folder')
build({'test_alpha.py': case('Alpha', 'test_one', 'test_two'),
       'test_beta.py': case('Beta', 'test_b'),
       'helper_gamma.py': case('Gamma', 'test_g'),
       'test-dash.py': case('Dash', 'test_d'),
       'test_notes.txt': 'not python\n',
       '9test.py': case('Nine', 'test_n'),
       'nopkg': {'test_inner.py': case('Inner', 'test_i')},
       'pkgone': {'__init__.py': '', 'test_p1.py': case('P1', 'test_p'),
                  'deeper': {'__init__.py': case('InInit', 'test_init'), 'test_p2.py': case('P2', 'test_q')}}},
      ROOT + '/flat')
loader = unittest.TestLoader()
print(loader._top_level_dir, sorted(vars(loader)))
suite = loader.discover(ROOT + '/flat')
print(ids(suite))
print(suite.countTestCases(), loader.errors, loader._top_level_dir)
print(clean(os.path.abspath(ROOT + '/flat')) in [clean(p) for p in sys.path])
for t in flat(suite):
    print(repr(t), '|', t.id(), '|', str(t))
print(type(suite).__name__, [type(s).__name__ for s in suite])

print('--- patterns')
for pattern in ['*.py', 'test_b*.py', 'test_?????.py', '*_gamma.py', 'nothing*']:
    loader = unittest.TestLoader()
    print(pattern, ids(loader.discover(ROOT + '/flat', pattern=pattern)))
print(ids(unittest.TestLoader().discover(ROOT + '/flat', 'test_alpha.py')))
print(ids(unittest.defaultTestLoader.discover(start_dir=ROOT + '/flat', pattern='test_beta.py')))

print('--- a package as the start, from a top-level folder')
loader = unittest.TestLoader()
print(ids(loader.discover(ROOT + '/flat/pkgone', top_level_dir=ROOT + '/flat')))
print(ids(loader.discover(ROOT + '/flat/pkgone/deeper', top_level_dir=ROOT + '/flat')))
print(ids(loader.discover('pkgone.deeper')))
print(loader._top_level_dir)

print('--- test methods selected by name')
loader = unittest.TestLoader()
loader.testNamePatterns = ['*two*', '*_b']
print(ids(loader.discover(ROOT + '/flat')))
loader = unittest.TestLoader()
loader.testMethodPrefix = 'test_o'
print(ids(loader.discover(ROOT + '/flat', pattern='test_alpha.py')))

print('--- modules that fail to import')
build({'test_imp.py': 'import no_such_module_here\n',
       'test_raise.py': 'def boom():\n    raise ValueError("boom at import")\nboom()\n',
       'test_syntax.py': 'x = 1\ndef f(:\n    pass\n',
       'test_skip.py': 'import unittest\nraise unittest.SkipTest("not today")\n',
       'test_good.py': case('Good', 'test_fine'),
       'test_exit.py': 'raise SystemExit(3)\n',
       'brokenpkg': {'__init__.py': 'raise RuntimeError("package broken")\n', 'test_never.py': case('Never', 'test_x')},
       'skippkg': {'__init__.py': 'import unittest\nraise unittest.SkipTest("package skipped")\n', 'test_never2.py': case('Never2', 'test_x')}},
      ROOT + '/fail')
loader = unittest.TestLoader()
suite = loader.discover(ROOT + '/fail')
print(ids(suite))
show_errors(loader)
for t in flat(suite):
    print(repr(t), '|', t.id(), '|', t.shortDescription())
ft = [t for t in flat(suite) if t.id().endswith("test_imp")][0]
skipped = [t for t in flat(suite) if "ModuleSkipped" in t.id()]
result = unittest.TestResult()
suite.run(result)
print(result.testsRun, len(result.errors), len(result.failures), [(t.id(), r) for t, r in result.skipped])
for t, tb in result.errors:
    lines = clean(tb).rstrip('\n').split('\n')
    print(t.id(), '|', lines[0], '|', last_line(lines))
try:
    ft.test_imp()
except ImportError as e:
    print('raised', type(e).__name__, clean(e).split('\n')[0])
try:
    ft.other
except AttributeError as e:
    print('AttributeError', e)
print(type(ft).__name__, type(ft).__module__, isinstance(ft, unittest.TestCase))
print([(type(t).__name__, type(t).__module__, t._testMethodName) for t in skipped])

print('--- load_tests')
PKG_LT = '''import os
print("package init ran:", __name__)
def load_tests(loader, tests, pattern):
    print("package load_tests:", type(loader).__name__, tests.countTestCases(), pattern)
    more = loader.discover(start_dir=os.path.dirname(__file__), pattern=pattern)
    tests.addTests(more)
    return tests
'''
MOD_LT = '''import unittest
class Many(unittest.TestCase):
    def test_a(self): pass
    def test_b(self): pass
    def test_c(self): pass
def load_tests(loader, tests, pattern):
    print("module load_tests:", tests.countTestCases(), pattern)
    return unittest.TestSuite([Many('test_c'), Many('test_a')])
'''
BAD_LT = '''import unittest
class Kept(unittest.TestCase):
    def test_k(self): pass
def load_tests(loader, tests, pattern):
    raise KeyError("load_tests failed")
'''
NONE_LT = '''import unittest
class Gone(unittest.TestCase):
    def test_g(self): pass
def load_tests(loader, tests, pattern):
    print("returning other:", pattern)
    return unittest.TestSuite()
'''
build({'ltpkg': {'__init__.py': PKG_LT, 'test_in_lt.py': case('InLt', 'test_l'),
                 'sub': {'__init__.py': '', 'test_sub_lt.py': case('SubLt', 'test_s')}},
       'test_modlt.py': MOD_LT, 'test_badlt.py': BAD_LT, 'test_nonelt.py': NONE_LT,
       'plainpkg': {'__init__.py': 'def load_tests(loader, tests, pattern):\n    print("plain load_tests", pattern)\n    return tests\n',
                    'test_ignored.py': case('Ignored', 'test_i')}},
      ROOT + '/lt')
loader = unittest.TestLoader()
suite = loader.discover(ROOT + '/lt')
print(suite.countTestCases())
for s in suite:
    print('  ', s if not isinstance(s, unittest.TestSuite) else ids(s))
show_errors(loader)
loader = unittest.TestLoader()
print(ids(loader.discover(ROOT + '/lt', pattern='test_mod*.py')))

print('--- start folders that cannot be used')
build({'np': {'test_np.py': case('Np', 'test_x')}, 'outside': {'__init__.py': '', 'test_o.py': case('O', 'test_o')},
       'top': {'test_t.py': case('Tt', 'test_t')}}, ROOT + '/bad')
tries = [((ROOT + '/missing',), {}), ((ROOT + '/bad/top/test_t.py',), {}), ((ROOT + '/bad/np',), {'top_level_dir': ROOT + '/bad'}),
         ((ROOT + '/bad/outside',), {'top_level_dir': ROOT + '/bad/top'}), (('sys',), {}), (('no.such.dotted',), {}),
         ((), {}), ((ROOT + '/bad/top', 'x', None, 'extra'), {}), ((ROOT + '/bad/top',), {'bogus': 1})]
for args, kwargs in tries:
    loader = unittest.TestLoader()
    try:
        r = loader.discover(*args, **kwargs)
        print('ok', ids(r))
    except Exception as e:
        print(type(e).__name__, '|', clean(e), '|', clean(loader._top_level_dir) if loader._top_level_dir else None)
loader = unittest.TestLoader()
loader._top_level_dir = os.path.abspath(ROOT + '/bad')
try:
    loader.discover(ROOT + "/bad/top")
except ImportError as e:
    print("ImportError", clean(e), clean(loader._top_level_dir))
loader._top_level_dir = os.path.abspath(ROOT + "/bad/top")
print(ids(loader.discover(ROOT + "/bad/top")), clean(loader._top_level_dir))
r = unittest.TestLoader().discover(ROOT + '/bad/top', top_level_dir=ROOT + '/bad/top')
print(ids(r))

print('--- imports between the files found')
build({'imppkg': {'__init__.py': 'SHARED = []\n', 'helper.py': 'V = 41\n',
                  'test_uses.py': 'import unittest\nfrom imppkg import helper\nimport imppkg.helper\nfrom . import helper as h2\nfrom .helper import V\n'
                                  'import imppkg as top\ntop.SHARED.append(1)\n'
                                  'class Uses(unittest.TestCase):\n    def test_v(self):\n        self.assertEqual(helper.V + 1, 42)\n'
                                  '        self.assertEqual(h2.V, V)\n        self.assertIs(imppkg.helper, helper)\n'}}, ROOT + '/imp')
loader = unittest.TestLoader()
suite = loader.discover(ROOT + '/imp')
print(ids(suite), loader.errors)
result = unittest.TestResult()
suite.run(result)
print(result.testsRun, result.errors, result.failures)
import imppkg
print(imppkg.SHARED, imppkg.__name__, imppkg.__package__, clean(imppkg.__file__), [clean(p) for p in imppkg.__path__])
print(imppkg.test_uses.__name__, imppkg.test_uses.__package__, imppkg.helper.V, sys.modules['imppkg.test_uses'] is imppkg.test_uses)

print('--- the same module name found twice')
build({'test_twice.py': case('Twice', 'test_1')}, ROOT + '/dupa')
build({'test_twice.py': case('Twice', 'test_2')}, ROOT + '/dupb')
print(ids(unittest.TestLoader().discover(ROOT + '/dupa')))
try:
    unittest.TestLoader().discover(ROOT + '/dupb')
except ImportError as e:
    print('ImportError', clean(e))

print('--- unittest.main discovers')
build({'test_m1.py': case('M1', 'test_pass') + '    def test_fail(self): self.assertEqual(1, 2)\n',
       'check_m2.py': case('M2', 'test_other'),
       'mpkg': {'__init__.py': '', 'test_m3.py': case('M3', 'test_three')}}, ROOT + '/main')


def run_main(argv, **kw):
    out = io.StringIO()
    err = io.StringIO()
    old = sys.stdout, sys.stderr
    sys.stdout, sys.stderr = out, err
    code = None
    prog = None
    try:
        prog = unittest.main(module=None, argv=argv, exit=False,
                             testRunner=unittest.TextTestRunner(stream=err, verbosity=kw.pop('verbosity', 1)), **kw)
    except SystemExit as e:
        code = e.code
    except Exception as e:
        code = type(e).__name__ + ": " + clean(e)
    finally:
        sys.stdout, sys.stderr = old
    print('argv', argv[1:], 'exit', code)
    if prog is not None:
        print('  run:', prog.result.testsRun, 'start', clean(getattr(prog, 'start', '-')), 'pattern', getattr(prog, 'pattern', '-'),
              'top', clean(getattr(prog, 'top', '-')))
    for line in clean(out.getvalue()).split('\n'):
        print('  out|', line)
    for line in clean(err.getvalue()).split('\n'):
        if not line.startswith('  File') and not line.startswith('    '):
            print('  err|', line)


run_main(['prog', 'discover', '-s', ROOT + '/main'])
run_main(['prog', 'discover', '-s', ROOT + '/main', '-p', 'check_*.py'], verbosity=2)
run_main(['prog', 'discover', ROOT + '/main', 'test_m*.py'], verbosity=2)
run_main(['prog', 'DISCOVER', '--start-directory', ROOT + '/main/mpkg', '--top-level-directory', ROOT + '/main', '--pattern', '*.py'], verbosity=2)
run_main(['prog', 'discover', '-s', ROOT + '/main', '-k', 'pass', '-k', 'three'], verbosity=2)
run_main(['prog', 'discover', '-s', ROOT + '/main', '-v', '-f'])
run_main(['prog', 'discover', '-s', ROOT + '/main', '-q', '-b'])
run_main(['prog', 'discover', '-h'])
run_main(['prog', '-h'])
run_main(['prog', 'discover', 'a', 'b', 'c', 'd'])
run_main(['prog', 'discover', '--bogus'])
run_main(['prog', 'discover', '-s', ROOT + '/nowhere'])
os.chdir(ROOT + '/main')
try:
    run_main(['prog'])
    run_main(['prog'], testLoader=unittest.TestLoader())
    run_main(['prog', '-v'], verbosity=2, testLoader=unittest.TestLoader())
finally:
    os.chdir(CWD)

rm(ROOT)
print('done')
