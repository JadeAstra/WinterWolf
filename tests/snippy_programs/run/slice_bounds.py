# Slices' start, stop and step: a value with __index__, a float or a str refused in CPython's words, a
# step past what an int holds taken as the largest, over lists, strs, tuples, bytes and ranges.
class I:
    def __index__(s): return 1
class B:
    def __index__(s): raise KeyError('x')
for f in [lambda: [1,2,3][I():], lambda: [1,2,3][B():], lambda: [1,2,3][::I()], lambda: [1,2,3][::2.0], lambda: [1,2,3][::0], lambda: [1,2,3][::2**70], lambda: [1,2,3][2**70:], lambda: slice(1.5).indices(3), lambda: slice(None,None,'a').indices(3), lambda: [1,2,3][::-2**70], lambda: "abc"[::2**70], lambda: [1,2][:5.0], lambda: [1,2][1.0:], lambda: [1,2][::2.0], lambda: "ab"[:1.5], lambda: (1,2)[:"x"], lambda: b"ab"[None:2.0], lambda: range(5)[:2.0], lambda: (lambda i: [1,2][i])(1.0)]:
    try: print(f())
    except Exception as e: print(type(e).__name__, e)
