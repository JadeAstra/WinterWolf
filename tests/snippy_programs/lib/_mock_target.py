# A module for mock_patch.py to patch.
VALUE = 1
CONFIG = {"a": 1, "b": 2}


def greet(name):
    return "hello " + name


def use_greet():
    return greet("x")


class Thing:
    attr = "class attr"

    def method(self, x):
        return x + 1

    @classmethod
    def cm(cls):
        return "cm"

    @staticmethod
    def sm(y):
        return y * 2

    @property
    def prop(self):
        return "prop"
