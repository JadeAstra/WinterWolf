# abc as CPython 3.14 gives it: ABCMeta and ABC, abstractmethod on methods, class methods,
# static methods and properties, the abstract methods a class inherits and overrides,
# instantiation refused with CPython's words, register and virtual subclasses,
# __subclasshook__, the caches, update_abstractmethods and get_cache_token.
import abc
from abc import ABC, ABCMeta, abstractmethod


def err(f):
    try:
        r = f()
        print("no error:", type(r).__name__)
    except Exception as e:
        print(type(e).__name__ + ":", e)


class Shape(ABC):
    @abstractmethod
    def area(self):
        ...

    @abstractmethod
    def perimeter(self):
        return 0

    def describe(self):
        return f"{type(self).__name__} with area {self.area()}"


print(sorted(Shape.__abstractmethods__), type(Shape.__abstractmethods__).__name__, type(Shape) is ABCMeta, Shape.area.__isabstractmethod__)
err(lambda: Shape())


class Half(Shape):
    def area(self):
        return 1

err(lambda: Half())
print(sorted(Half.__abstractmethods__))


class Square(Half):
    def __init__(self, side):
        self.side = side

    def area(self):
        return self.side ** 2

    def perimeter(self):
        return super().perimeter() + 4 * self.side

sq = Square(3)
print(sq.describe(), sq.perimeter(), Square.__abstractmethods__, isinstance(sq, Shape), issubclass(Square, ABC))


class Props(ABC):
    @property
    @abstractmethod
    def size(self):
        ...

    @classmethod
    @abstractmethod
    def make(cls):
        ...

    @staticmethod
    @abstractmethod
    def helper():
        ...

print(sorted(Props.__abstractmethods__), Props.__dict__["size"].__isabstractmethod__, Props.__dict__["make"].__isabstractmethod__)
err(lambda: Props())


class PropsDone(Props):
    size = 3

    @classmethod
    def make(cls):
        return cls()

    @staticmethod
    def helper():
        return "h"

print(PropsDone.make().size, PropsDone.helper(), PropsDone.__abstractmethods__)


class Meta(metaclass=ABCMeta):
    @abstractmethod
    def go(self):
        pass

err(lambda: Meta())
print(Meta.__abstractmethods__, ABC.__abstractmethods__, ABC.__slots__, ABCMeta.__name__, repr(ABCMeta))


class Sized(ABC):
    @classmethod
    def __subclasshook__(cls, C):
        if cls is Sized:
            return any("__len__" in B.__dict__ for B in C.__mro__)
        return NotImplemented

print(isinstance([], Sized), isinstance(3, Sized), issubclass(dict, Sized), issubclass(int, Sized))


class Drawable(ABC):
    pass

print(Drawable.register(tuple) is tuple, issubclass(tuple, Drawable), isinstance((1,), Drawable), isinstance([], Drawable))


@Drawable.register
class Point:
    pass

print(issubclass(Point, Drawable), isinstance(Point(), Drawable), Drawable not in Point.__mro__, Point.__name__)


class SubDraw(Drawable):
    pass

print(issubclass(tuple, SubDraw), issubclass(SubDraw, Drawable), issubclass(bool, Drawable))
err(lambda: Drawable.register(3))
err(lambda: SubDraw.register(Drawable))
token = abc.get_cache_token()
Drawable.register(list)
print(abc.get_cache_token() > token, type(token).__name__, issubclass(list, Drawable))


class Later(ABC):
    def run(self):
        pass

Later.run = abstractmethod(lambda self: None)
print(Later.__abstractmethods__, abc.update_abstractmethods(Later) is Later, sorted(Later.__abstractmethods__))
err(lambda: Later())


def plain(self):
    pass

print(getattr(plain, "__isabstractmethod__", "none"), abstractmethod(plain) is plain, plain.__isabstractmethod__)


class Old(ABC):
    @abc.abstractclassmethod
    def a(cls):
        pass

    @abc.abstractstaticmethod
    def b():
        pass

    @abc.abstractproperty
    def c(self):
        pass

print(sorted(Old.__abstractmethods__))


class Mixed(Square, Drawable):
    pass

print(Mixed(2).area(), isinstance(Mixed(1), Drawable), type(Mixed).__name__)


class NotAbc:
    @abstractmethod
    def f(self):
        pass

print(NotAbc().f(), hasattr(NotAbc, "__abstractmethods__"))
err(lambda: type("X", (Shape,), {})())
print(abc.ABCMeta._dump_registry is not None, hasattr(Drawable, "_abc_impl"))
Drawable._abc_registry_clear()
print(issubclass(tuple, Drawable), isinstance((), Drawable))
