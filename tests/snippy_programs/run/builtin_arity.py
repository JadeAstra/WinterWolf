# What each builtin function says when a call gives it too few or too many arguments, or a keyword
# it takes none of (found porting Snips' tests, the Snippy plan, part 5.4, step 5): CPython's words,
# "takes exactly one argument", "expected 2 arguments", "takes no keyword arguments" and the rest.
import builtins
from collections.abc import Sequence

names = ["abs", "aiter", "all", "anext", "any", "ascii", "bin", "callable", "chr", "delattr", "dir", "divmod",
         "format", "getattr", "globals", "hasattr", "hash", "hex", "id", "isinstance", "issubclass", "iter", "len",
         "locals", "max", "min", "next", "oct", "ord", "pow", "repr", "round", "setattr", "sorted", "sum", "vars"]


class O:
    pass


def attempt(f, *args, **kw):
    try:
        f(*args, **kw)
        return "ok"
    except TypeError as e:
        return str(e)
    except Exception as e:
        return type(e).__name__


for n in names:
    f = getattr(builtins, n)
    print(n, "|", " | ".join([attempt(f, *[O()] * k) for k in range(5)] + [attempt(f, O(), nosuch=1)]))

# reversed is a type in CPython: its words are a type's.
print("reversed |", attempt(reversed), "|", attempt(reversed, [1, 2], 99), "|", attempt(reversed, [1], nosuch=1))
# sorted lists the items first, then gives the keywords to list.sort, whose name its errors carry.
print(attempt(sorted, [1, 2], nosuch=1))
print(attempt(sorted, O(), nosuch=1))
print(attempt(pow, 1.5, 2, 3), "|", attempt(pow, 2, 3, 1.5))
print(attempt(round, 1.5, O()), "|", attempt(round, O(), 2))


# A Sequence's `in` goes through iter() and stops at the first match: this one never ends.
class Evens(Sequence):
    def __len__(self):
        return 4

    def __getitem__(self, i):
        return i * 2


e = Evens()
print(4 in e, e.index(6), e[3])
