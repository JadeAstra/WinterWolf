# Braces in an f-string's format spec: the spec has no doubled braces (a { opens a field inside
# it, a } closes the field), but once a field inside the spec has closed, {{ reads as one {.
# Each spec shown as the object's __format__ is given it.
class Shows:
    def __format__(self, spec):
        return "<" + spec + ">"

x = Shows()
y = 2
a = 5
b = 6
cases = [
    "f'{x:.{y}f}}}'", "f'{x:>10}}}'", "f'{x:}}}'", "f'{x:{{}}}'", "f'{x:a}}b}'", "f'{x:{{a}}b}'",
    "f'{x:a{{b}}c}'", "f'{x:a}}}}'", "f'{x:{{}}}}}'", "f'{x:a}}}}}'", "f'{x:{{{y}}}}'", "f'{x:{y}}}}'",
    "f'{x:}}}}}'", "f'{x:{{}}{{}}}'", "f'{x:a{{}}}}}'", "f'{x:a{{b}}}}c}'", "f'{x:{y:{{}}}}'",
    "f'{x:\\x41}'", "f'{x:{y}{{}'", "f'{x:{y}a{{}'", "f'{x:{y}{{b}}c}'", "f'{x:{y}{{{y}}'",
    "f'{x:{y}{{{{}'", "f'{x:{y}}}'", "f'{x:{y}{{a{{}'", "f'{x:{y}{y}{{}'", "f'{x:{y} {{}'",
    "f'{x:{y}\\x41{{}'", "f'{x:{y:{y}{{}}}'", "f'{x:a{y}{{}'", "f'{x!r:{y}{{}'", "f'{x:{y}{{}}}'",
    "f'{x:{{}}}' f'{x:{y}{{}'",
]
for src in cases:
    try:
        print(src, eval(src))
    except SyntaxError as e:
        print(src, "SyntaxError:", e.msg)
    except Exception as e:
        print(src, type(e).__name__, e)

