# Where a SyntaxError is, from its start to its end, as compile() gives it: lineno, offset,
# end_lineno and end_offset. At a token, its own end; over an expression, the expression; at a
# line's end, one column; some with no end of their own (-1 or 0), as CPython has them.
B = chr(92)
cases = [
    "x = (1,", "a b", "f'{a!}'", "x = 1 B y", "  x = 1", "def f():\nx", "print 1", "t'{lambda: 0}'",
    "if x:\n\ty\n        z", "x = $", "x = 1 B", "if x:\nB\n", "x = 1 # c\n)", "f(**a, *b)", "x = 1 if y",
    "a + 1 = 2", "f() += 1", "x: int = yield", "{1: 2, 3}", "try:\n    pass\nx = 1", "try:\n    pass",
    "x = 007", "x = '''a", "x = 'a", "f'{x!z}'", "f'{x!}'", "f'{x:{'", "f'{lambda x:{x}}'",
    "f'{lambda x:{x}y}'", "f'{lambda x:{x!r}}'", "x = 'B x1g'", "x = 'abB U0011ffff'", "x = f'aB N{bogus}b{1}'",
    "x = b'aB x'", "x = 'éB x1'", "x = f'''a\nB x1{1}\n'''", "x = 'B N{'", "x = 'a' 'B N{bogus}'",
]
for src in cases:
    src = src.replace("B ", B)
    try:
        compile(src, "<s>", "exec")
        print(repr(src), "no error")
    except SyntaxError as e:
        print(repr(src), type(e).__name__, e.msg, (e.lineno, e.offset, e.end_lineno, e.end_offset))
