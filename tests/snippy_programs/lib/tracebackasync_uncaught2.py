# An exception group nothing catches, written to standard error (its frames and last line
# compared), raised inside a recursion so that its frames repeat.
def r(e):
    try:
        raise e
    except BaseException as x:
        return x

def down(n):
    if n == 0:
        raise ExceptionGroup("bottom", [r(ValueError(1)), r(TypeError(2))])
    down(n - 1)

def start():
    try:
        down(7)
    except ExceptionGroup as g:
        raise KeyError("while handling") from None

try:
    start()
except KeyError as k:
    print("caught", repr(k), k.__suppress_context__)
down(5)
