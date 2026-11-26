"""A module whose examples all pass.

>>> 1 + 1
2
>>> x = 5
>>> x * 2
10
"""
from functools import lru_cache


def add(a, b):
    """Add two numbers.

    >>> add(2, 3)
    5
    >>> add('a', 'b')
    'ab'
    >>> [add(i, i) for i in range(4)]
    [0, 2, 4, 6]
    """
    return a + b


def no_tests():
    """Just words."""
    return None


def undocumented():
    return 1


@lru_cache
def fib(n):
    """
    >>> fib(10)
    55
    >>> fib(30)
    832040
    """
    return n if n < 2 else fib(n - 1) + fib(n - 2)


def prints():
    """
    >>> prints()
    one
    two
    <BLANKLINE>
    four
    >>> print("a   b")   # doctest: +NORMALIZE_WHITESPACE
    a b
    >>> print(list(range(30)))   # doctest: +ELLIPSIS
    [0, 1, ..., 29]
    >>> None
    >>> 3 > 2
    True
    """
    print("one")
    print("two")
    print()
    print("four")


def raises(n):
    """
    >>> raises(0)
    Traceback (most recent call last):
        ...
    ValueError: n must be positive
    >>> raises(-1)  # doctest: +IGNORE_EXCEPTION_DETAIL
    Traceback (most recent call last):
    ValueError: something else
    >>> raises(2)
    2
    >>> {}['k']
    Traceback (most recent call last):
    KeyError: 'k'
    >>> int('x')
    Traceback (most recent call last):
      ...
    ValueError: invalid literal for int() with base 10: 'x'
    """
    if n <= 0:
        raise ValueError("n must be positive")
    return n


class Stack:
    """A stack.

    >>> s = Stack()
    >>> s.push(1)
    >>> s.push(2)
    >>> s.pop()
    2
    >>> len(s)
    1
    """

    def __init__(self):
        """
        >>> Stack().items
        []
        """
        self.items = []

    def push(self, x):
        self.items.append(x)

    def pop(self):
        """
        >>> s = Stack(); s.push('a'); s.pop()
        'a'
        """
        return self.items.pop()

    def __len__(self):
        return len(self.items)

    @staticmethod
    def make(*xs):
        """
        >>> Stack.make(1, 2).items
        [1, 2]
        """
        s = Stack()
        for x in xs:
            s.push(x)
        return s

    @classmethod
    def empty(cls):
        """
        >>> Stack.empty().items
        []
        """
        return cls()

    @property
    def top(self):
        """
        >>> Stack.make(4, 5).top
        5
        """
        return self.items[-1]

    class Inner:
        """
        >>> Stack.Inner.value
        7
        """
        value = 7


def multi():
    """
    >>> for i in range(3):
    ...     print(i)
    0
    1
    2
    >>> def g(x):
    ...     return x * 3
    >>> g(4)
    12
    >>> class C:
    ...     pass
    >>> C.__name__
    'C'
    >>> import math
    >>> math.floor(2.5)
    2
    >>> _
    2
    """


__test__ = {"extra": """
>>> add(10, 20)
30
"""}


if __name__ == "__main__":
    import doctest
    print(doctest.testmod())
    r = doctest.testmod(verbose=True)
    print(r, r.failed, r.attempted)
    doctest.run_docstring_examples(add, globals())
    doctest.run_docstring_examples(add, globals(), verbose=True, name="add")
    print("done")
