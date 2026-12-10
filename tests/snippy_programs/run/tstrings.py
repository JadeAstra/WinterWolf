# t-strings (Python 3.14): what a t-string makes, string.templatelib's Template and
# Interpolation, its fields' values kept as they are, their text, conversion and spec; joining
# templates, making them by hand, convert, matching an Interpolation, and rendering one.
from string.templatelib import Template, Interpolation, convert
import string.templatelib as tl

x, y = 10, "hi"
t = t"a{x}b{y!r:>5}c"
print(type(t), type(t).__module__, type(t).__name__, type(t).__qualname__)
print(t)
print(repr(t))
print(t.strings, t.interpolations, t.values)
print(list(t))
i = t.interpolations[1]
print(i, i.value, i.expression, i.conversion, i.format_spec, type(i).__module__)
print(Interpolation.__match_args__)

# Empty pieces kept in strings, left out when iterated; = and nested specs; the field's text.
print(t"", t"".strings, list(t""))
print(t"{x}{y}".strings, list(t"{x}{y}"))
print(t"{x=}".strings, t"{x=}".interpolations)
print(t"{x=:>4}".interpolations, t"{x=!s}".interpolations)
print(t"{x:{y}}".interpolations, t"{x:>{x}}".interpolations)
print(t"{ x + 1 }".interpolations)
print(t"{x != 1:>3}".interpolations, t"{x != y != 1:}".interpolations, t"{(x != 1)!r:}".interpolations)
print(t"{x:{{}}}".interpolations, t"{x:{y}{{a}}}".interpolations)

# Joining.
print(t"a" t"b", (t"a" t"{x}").strings)
print(t + t"z", (t + t"{x}").strings)
print(t"a" + t"b{1}c" + t"{2}")
for bad in [lambda: t + "s", lambda: "s" + t, lambda: t * 2, lambda: t"a" < t"b", lambda: len(t), lambda: t[0],
            lambda: Template("a", 1), lambda: Template(t"x"), lambda: Template(strings=("a",)),
            lambda: Interpolation(), lambda: Interpolation(1, 5), lambda: Interpolation(1, "e", "x"),
            lambda: Interpolation(1, "e", 5), lambda: Interpolation(1, "e", None, 5),
            lambda: Interpolation(1, "e", None, "", 9), lambda: Interpolation(1, bogus=2),
            lambda: convert(1, "x"), lambda: convert(1, 5), lambda: convert(1), lambda: tuple(Interpolation(1, "e"))]:
    try:
        print(bad())
    except Exception as e:
        print(type(e).__name__, e)

# Made by hand.
print(Template("a", "b", Interpolation(1, "z"), Interpolation(2, "w"), "c"))
print(Template().strings, Template(Interpolation(1)).strings, Template("", Interpolation(1), "", Interpolation(2), "").strings)
print(Interpolation(1), Interpolation(1, "e", "r", "x"), Interpolation(1, conversion="s"))
print(Interpolation(value=1, expression="q", format_spec=">3"), Interpolation(None, "", None, ""))
print(convert(1, None), convert("a", "r"), convert("é", "a"), convert(3, "s"))
print(t == t, t == t"a{x}b{y!r:>5}c", i == i, Interpolation(1) == Interpolation(1))
match i:
    case Interpolation(value, expr, conv, spec):
        print("match", value, expr, conv, spec)

# Read-only.
for target, name in [(t, "strings"), (i, "value")]:
    try:
        setattr(target, name, 3)
    except Exception as e:
        print(type(e).__name__, e)
print(isinstance(t, Template), Template.__module__, [n for n in dir(tl) if not n.startswith("_")])
print(f"{t}")
print(str(t) == repr(t), bool(t""), bool(t"a"))

def render(t):
    out = []
    for part in t:
        if isinstance(part, str):
            out.append(part)
        else:
            out.append(format(convert(part.value, part.conversion), part.format_spec))
    return "".join(out)

print(render(t"{x:05d}|{y!r}|{3.14159:.2f}|{x!a:>{x}}|"))
print(t"{x}".__class__.__name__, Interpolation.__name__)
print(sorted(n for n in dir(Template) if not n.startswith("__")), sorted(n for n in dir(Interpolation) if not n.startswith("__")))

# Fields run once, in order, when the t-string is made.
seen = []
def note(v):
    seen.append(v)
    return v
made = t"{note(1)}{note(2)!s:{note(3)}}"
print(seen, made.values, made.interpolations[1].format_spec)
