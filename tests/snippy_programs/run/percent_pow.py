# %d, %i, %u, %x, %o and %c with Fractions, objects with __int__ or __index__, floats and bools; three-argument pow with NotImplemented and __rpow__.
from fractions import Fraction
class I:
    def __int__(self): return 7
class X:
    def __index__(self): return 5
class P:
    def __pow__(self, o, m=None): return NotImplemented
class Q:
    def __rpow__(self, o, m=None): return "rpow"
for f in ("%d", "%i", "%u", "%x", "%o", "%c", "%5.2d"):
    for v in (Fraction(7, 3), I(), X(), 3.7, True):
        try:
            print(f, type(v).__name__, repr(f % v))
        except Exception as e:
            print(f, type(v).__name__, type(e).__name__, e)
for a in [(P(), 2, 3), (2, Q(), 3), (2, 3, Q()), (Fraction(2), 2, 3)]:
    try:
        print(pow(*a))
    except Exception as e:
        print(type(e).__name__, e)
