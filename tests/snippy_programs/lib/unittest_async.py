# unittest's IsolatedAsyncioTestCase: the order it runs setUp, asyncSetUp, the test,
# asyncTearDown, tearDown and the cleanups (sync and async) in, enterAsyncContext, the errors in
# each part, subtests, skips, expected failures, the loop each test runs on, debug(), and runs
# through TextTestRunner and unittest.main.
import asyncio
import io
import os
import re
import sys
import unittest
import warnings

CWD = os.path.dirname(os.path.abspath(__file__))


def clean(s):
    s = str(s)
    for c in (repr(CWD)[1:-1], CWD):
        s = s.replace(c, 'CWD')
    s = s.replace('\\\\', '/').replace('\\', '/')
    return re.sub(r'in \d+\.\d+s', 'in Xs', s)


events = []
pending = []


class ACM:
    def __init__(self, name, fail_enter=False, swallow=False):
        self.name = name
        self.fail_enter = fail_enter
        self.swallow = swallow

    async def __aenter__(self):
        events.append(('aenter', self.name))
        await asyncio.sleep(0)
        if self.fail_enter:
            raise LookupError('cannot enter ' + self.name)
        return 'value of ' + self.name

    async def __aexit__(self, t, v, tb):
        events.append(('aexit', self.name, t.__name__ if t else None))
        return self.swallow


class SyncCM:
    def __enter__(self):
        return 'sync'

    def __exit__(self, *a):
        return False


class Order(unittest.IsolatedAsyncioTestCase):
    def setUp(self):
        events.append('setUp')
        self.addCleanup(self.sync_cleanup, 'first')

    async def asyncSetUp(self):
        events.append('asyncSetUp')
        self.addAsyncCleanup(self.async_cleanup, 'second', extra=1)
        value = await self.enterAsyncContext(ACM('ctx'))
        events.append(('entered', value))
        self.addCleanup(self.sync_cleanup, 'third')

    def sync_cleanup(self, name):
        events.append(('sync cleanup', name))

    async def async_cleanup(self, name, extra=None):
        await asyncio.sleep(0)
        events.append(('async cleanup', name, extra))

    async def asyncTearDown(self):
        events.append('asyncTearDown')

    def tearDown(self):
        events.append('tearDown')

    async def test_async(self):
        events.append('test_async')
        await asyncio.sleep(0.001)

    def test_sync(self):
        events.append('test_sync')

    async def test_fails(self):
        events.append('test_fails')
        self.assertEqual([1, 2], [1, 3])

    async def test_errors(self):
        events.append('test_errors')
        await asyncio.sleep(0)
        {}['missing']

    async def test_cleanups_in_test(self):
        self.addAsyncCleanup(self.async_cleanup, 'from test')
        self.addCleanup(lambda: events.append('lambda cleanup'))
        self.addCleanup(lambda: self.async_cleanup('lambda gives a coroutine'))
        events.append('test_cleanups_in_test')


def run_one(cls, name, result=None):
    events.clear()
    result = result if result is not None else unittest.TestResult()
    with warnings.catch_warnings(record=True) as caught:
        warnings.simplefilter('always')
        cls(name).run(result)
    print(name, events)
    for w in caught:
        if 'never awaited' not in str(w.message):
            print('  warning:', w.category.__name__, clean(w.message))
    return result


def tb_lines(tb):
    # A traceback's lines, those of CPython's own library (asyncio's, unittest's) and the marks under
    # a line left out: CPython shows them, Snippy does not.
    out = []
    skip = False
    for line in clean(tb).rstrip('\n').split('\n'):
        if line.startswith('  File '):
            skip = 'CWD' not in line
        elif not line.startswith('    '):
            skip = False
        if skip or set(line.strip()) <= set('~^') and line.strip():
            continue
        out.append(line)
    return out


def show(result):
    print('  run', result.testsRun, 'ok' if result.wasSuccessful() else 'not ok')
    for kind in ('errors', 'failures'):
        for t, tb in getattr(result, kind):
            print('  %s: %s' % (kind, t))
            for line in tb_lines(tb):
                print('    |', line)
    for t, why in result.skipped:
        print('  skipped:', t, why)
    for t, tb in result.expectedFailures:
        print('  expected failure:', t, clean(tb).rstrip('\n').split('\n')[-1])
    for t in result.unexpectedSuccesses:
        print('  unexpected success:', t)


print('--- the order of the parts')
for name in ['test_async', 'test_sync', 'test_fails', 'test_errors', 'test_cleanups_in_test']:
    show(run_one(Order, name))


class Broken(unittest.IsolatedAsyncioTestCase):
    where = ''

    def setUp(self):
        events.append('setUp')
        if self.where == 'setUp':
            raise ValueError('in setUp')

    async def asyncSetUp(self):
        events.append('asyncSetUp')
        self.addAsyncCleanup(self.cleanup)
        if self.where == 'asyncSetUp':
            raise ValueError('in asyncSetUp')
        if self.where == 'skip':
            self.skipTest('skipped in asyncSetUp')

    async def cleanup(self):
        events.append('cleanup')
        if self.where == 'cleanup':
            raise OSError('in cleanup')

    async def test_it(self):
        events.append('test_it')
        if self.where == 'test':
            raise ValueError('in the test')

    async def asyncTearDown(self):
        events.append('asyncTearDown')
        if self.where == 'asyncTearDown':
            raise KeyError('in asyncTearDown')

    def tearDown(self):
        events.append('tearDown')
        if self.where == 'tearDown':
            raise KeyError('in tearDown')


print('--- errors in each part')
for where in ['setUp', 'asyncSetUp', 'skip', 'test', 'asyncTearDown', 'tearDown', 'cleanup']:
    Broken.where = where
    print('where:', where)
    show(run_one(Broken, 'test_it'))


class Contexts(unittest.IsolatedAsyncioTestCase):
    async def test_two(self):
        a = await self.enterAsyncContext(ACM('a'))
        b = await self.enterAsyncContext(ACM('b', swallow=True))
        events.append((a, b))
        raise RuntimeError('after entering')

    async def test_enter_fails(self):
        await self.enterAsyncContext(ACM('bad', fail_enter=True))

    async def test_wrong_kinds(self):
        for cm in (object(), SyncCM(), 42):
            try:
                await self.enterAsyncContext(cm)
            except TypeError as e:
                events.append(str(e))
        try:
            self.enterContext(ACM('sync use'))
        except TypeError as e:
            events.append(str(e))
        coro = self.enterAsyncContext(ACM('never'))
        events.append(type(coro).__name__)
        coro.close()
        try:
            self.addAsyncCleanup()
        except TypeError as e:
            events.append(str(e))
        try:
            await self.enterAsyncContext()
        except TypeError as e:
            events.append(str(e))

    async def test_sync_context_too(self):
        events.append(self.enterContext(SyncCM()))


print('--- enterAsyncContext')
for name in ['test_two', 'test_enter_fails', 'test_wrong_kinds', 'test_sync_context_too']:
    show(run_one(Contexts, name))


class Loops(unittest.IsolatedAsyncioTestCase):
    seen = []

    def setUp(self):
        try:
            asyncio.get_running_loop()
            events.append('a loop runs in setUp')
        except RuntimeError as e:
            events.append(('setUp', str(e)))
        self.loop = asyncio.get_event_loop()

    async def asyncSetUp(self):
        events.append(('asyncSetUp on the same loop', asyncio.get_running_loop() is self.loop))

    async def test_tasks(self):
        async def forever():
            try:
                await asyncio.sleep(100)
            finally:
                events.append('forever cancelled')

        async def quick():
            events.append('quick ran')
            return 5

        self.task = asyncio.create_task(forever())
        q = asyncio.create_task(quick())
        events.append(('awaited', await q))
        await asyncio.sleep(0)
        Loops.seen.append(self.loop)

    async def test_gather(self):
        async def double(x):
            await asyncio.sleep(0.001 * x)
            return 2 * x

        events.append(await asyncio.gather(double(3), double(1), double(2)))
        Loops.seen.append(self.loop)

    def tearDown(self):
        events.append(('tearDown loop', asyncio.get_event_loop() is self.loop))


print('--- each test on a loop of its own')
show(run_one(Loops, 'test_tasks'))
show(run_one(Loops, 'test_gather'))
print('two loops:', len(Loops.seen), Loops.seen[0] is not Loops.seen[1])
try:
    asyncio.get_running_loop()
except RuntimeError as e:
    print('after the tests:', e)
print(asyncio.run(asyncio.sleep(0, 'asyncio.run still works')))


class Kinds(unittest.IsolatedAsyncioTestCase):
    async def test_sub(self):
        for i in range(4):
            with self.subTest(i=i):
                await asyncio.sleep(0)
                self.assertNotEqual(i % 2, 1)

    @unittest.expectedFailure
    async def test_xfail(self):
        self.assertTrue(False)

    @unittest.expectedFailure
    async def test_xpass(self):
        pass

    @unittest.skip('skipped by decorator')
    async def test_skipped(self):
        events.append('never')

    async def test_skip_inside(self):
        await asyncio.sleep(0)
        self.skipTest('skipped inside')

    async def test_returns(self):
        return 7

    def test_sync_returns_coroutine(self):
        async def c():
            events.append('never awaited')
        pending.append(c())
        return pending[-1]

    async def test_async_mock_like(self):
        class Awaitable:
            def __call__(self):
                c = self.go()
                pending.append(c)
                return c

            async def go(self):
                events.append('callable object awaited')

        self.addCleanup(Awaitable())


print('--- subtests, skips, expected failures, values given back')
for name in ['test_sub', 'test_xfail', 'test_xpass', 'test_skipped', 'test_skip_inside', 'test_returns',
             'test_sync_returns_coroutine', 'test_async_mock_like']:
    show(run_one(Kinds, name))


print('--- an AsyncMock as a cleanup and as asyncSetUp')
from unittest.mock import AsyncMock, Mock


class Mocked(unittest.IsolatedAsyncioTestCase):
    cleanup = AsyncMock(return_value=3)
    plain = Mock(return_value=4)

    async def test_m(self):
        self.addCleanup(Mocked.cleanup, 1, k=2)
        self.addCleanup(Mocked.plain, 'p')
        self.addAsyncCleanup(Mocked.cleanup, 'async')


show(run_one(Mocked, 'test_m'))
print(Mocked.cleanup.await_count, Mocked.cleanup.await_args_list, Mocked.plain.call_args_list)
Mocked.asyncSetUp = AsyncMock()
show(run_one(Mocked, 'test_m'))
print(Mocked.asyncSetUp.await_count, Mocked.cleanup.await_count)
with warnings.catch_warnings():
    warnings.simplefilter('ignore')
    print(asyncio.iscoroutinefunction(Mocked.cleanup), asyncio.iscoroutinefunction(Mocked.plain),
          asyncio.iscoroutinefunction(Order('test_sync').asyncSetUp), asyncio.iscoroutinefunction(Order.asyncSetUp),
          asyncio.iscoroutinefunction(Order('test_sync').setUp))


class NotAsync(unittest.IsolatedAsyncioTestCase):
    def asyncSetUp(self):
        events.append('sync asyncSetUp')

    async def test_x(self):
        events.append('never')


print('--- an asyncSetUp that is not async')
show(run_one(NotAsync, 'test_x'))

print('--- debug()')
events.clear()
Loops('test_tasks').debug()
print(events)
Broken.where = 'test'
events.clear()
try:
    Broken('test_it').debug()
except ValueError as e:
    print('debug raised', e, events)
Broken.where = 'asyncSetUp'
events.clear()
try:
    Broken('test_it').debug()
except ValueError as e:
    print('debug raised', e, events)

print('--- the class')
print(unittest.IsolatedAsyncioTestCase.__module__, unittest.IsolatedAsyncioTestCase.__qualname__)
print([c.__name__ for c in unittest.IsolatedAsyncioTestCase.__mro__])
print(unittest.IsolatedAsyncioTestCase.loop_factory, issubclass(Order, unittest.TestCase))
print(Order('test_async'), repr(Order('test_async')), Order('test_async').id())
print(Order('test_async') == Order('test_async'), Order('test_async') == Order('test_sync'))
print(sorted(n for n in vars(unittest.IsolatedAsyncioTestCase) if not n.startswith('_')))
for n in ['asyncSetUp', 'asyncTearDown']:
    c = getattr(Kinds('test_sub'), n)()
    print(n, type(c).__name__, getattr(Kinds, n).__qualname__)
    c.close()

print('--- fixtures of the class, and a suite through TextTestRunner')


class WithClass(unittest.IsolatedAsyncioTestCase):
    @classmethod
    def setUpClass(cls):
        events.append('setUpClass')

    @classmethod
    def tearDownClass(cls):
        events.append('tearDownClass')

    async def test_a(self):
        events.append('a')

    async def test_b(self):
        events.append('b')
        self.fail('b fails')


events.clear()
stream = io.StringIO()
suite = unittest.TestSuite([WithClass('test_a'), WithClass('test_b'), Kinds('test_sub'), Broken('test_it')])
result = unittest.TextTestRunner(stream=stream, verbosity=2).run(suite)
print(events)
print('\n'.join(tb_lines(stream.getvalue())))
stream = io.StringIO()
loader = unittest.TestLoader()
result = unittest.TextTestRunner(stream=stream, verbosity=1, failfast=True).run(loader.loadTestsFromTestCase(Kinds))
print('\n'.join(tb_lines(stream.getvalue())))

print('--- unittest.main')
out = io.StringIO()
try:
    unittest.main(argv=['prog', '-v', 'Order.test_async', 'Kinds.test_sub'], exit=False,
                  testRunner=unittest.TextTestRunner(stream=out, verbosity=2))
except SystemExit as e:
    print('exit', e.code)
print('\n'.join(tb_lines(out.getvalue())))
for c in pending:
    c.close()
print('done')
