"""A module of tests for doctest_finder.py and doctest_suite.py.

>>> 2 * 3
6
"""
from os.path import join


def helper(x):
    """
    >>> helper(2)
    4
    """
    return x * 2


def undocumented():
    pass


class H:
    """>>> H().v
    1
    """
    v = 1

    def wrong(self):
        """
        >>> H().v
        2
        """


__test__ = {"extra": ">>> 1\n2\n"}
