"""Examples that fail, each way doctest reports."""
import sys
import io


def wrong():
    """
    >>> wrong()
    41
    >>> print("a\\nb")
    a
    c
    >>> 1 + 1
    >>> print("x")   # doctest: +ELLIPSIS
    y...
    >>> print("")
    <BLANKLINE>
    >>> print("text")  # doctest: +SKIP
    other
    """
    return 42


def boom():
    """
    >>> boom()
    'fine'
    >>> raise KeyError('k')
    >>> 1 / 0
    Traceback (most recent call last):
    ValueError: wrong kind
    >>> raise TypeError("detail one")  # doctest: +IGNORE_EXCEPTION_DETAIL
    Traceback (most recent call last):
    TypeError: detail two
    >>> raise TypeError("detail one")
    Traceback (most recent call last):
    TypeError: detail two
    """
    raise ValueError("inside boom")


def first_only():
    """
    >>> 1  # doctest: +REPORT_ONLY_FIRST_FAILURE
    2
    >>> 3
    4
    """


class Err(Exception):
    pass


def custom():
    """
    >>> raise Err("mine")
    Traceback (most recent call last):
    __main__.Err: mine
    >>> raise Err("mine")
    Traceback (most recent call last):
    Err: mine
    >>> print(1); print(2)
    1
    """


def clean(text):
    # The file's path, which differs from machine to machine, and the lines of carets under a
    # traceback's lines, which Snippy does not draw.
    lines = text.replace(__file__, "FILE").split("\n")
    return "\n".join(line for line in lines if not (line.strip() and set(line.strip()) <= set("~^")))


if __name__ == "__main__":
    import doctest
    saved = sys.stdout
    sys.stdout = buf = io.StringIO()
    r = doctest.testmod()
    sys.stdout = saved
    print(clean(buf.getvalue()), end="")
    print(r)
    sys.stdout = buf = io.StringIO()
    r = doctest.testmod(verbose=True, optionflags=doctest.ELLIPSIS)
    sys.stdout = saved
    print(clean(buf.getvalue()), end="")
    print(r)
    sys.stdout = buf = io.StringIO()
    r = doctest.testmod(report=False)
    sys.stdout = saved
    print(clean(buf.getvalue())[-300:], end="")
    print(r)
    print(sorted(doctest.OPTIONFLAGS_BY_NAME.items(), key=lambda kv: kv[1]))
    print(doctest.ELLIPSIS, doctest.SKIP, doctest.FAIL_FAST, doctest.COMPARISON_FLAGS, doctest.REPORTING_FLAGS)
# gc stress: leave out (245 s by itself under GC stress, each of its examples compiled afresh as the collector runs at every step: its part past 600 s with the suite's other checks; doctest is run under GC stress by the real scripts and the other doctest programs)
