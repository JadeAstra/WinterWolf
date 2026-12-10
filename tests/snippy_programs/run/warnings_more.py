# More of warnings, checked against CPython: where a warning comes from (functions, lambdas,
# comprehensions, generators, class bodies, exec'd code, another module skipped by its file),
# messages of every kind of text, Warning subclasses with their own str, and recording nested.
import os
import warnings
import _warn_helper

def shown(message, category, filename, lineno, file=None, line=None):
    print(f"  shown: {message!r} {category.__name__} {os.path.basename(filename)}:{lineno}")
warnings.showwarning = shown
warnings.simplefilter("always")

f = lambda: warnings.warn("from a lambda")
f()
[warnings.warn(f"in a comprehension {i}") for i in range(2)]
def gen():
    warnings.warn("in a generator")
    yield 1
    warnings.warn("in a generator again")
    yield 2
print(list(gen()))
class Body:
    warnings.warn("in a class body")
    def method(self):
        warnings.warn("in a method")
Body().method()
def outer():
    def inner():
        warnings.warn("two up from inner", stacklevel=2)
    inner()
outer()
exec("warnings.warn('from exec')")
exec("import warnings\nwarnings.warn('from exec with its own globals', stacklevel=1)", {"__name__": "given"})
_warn_helper.skipping("skipped to the caller")
_warn_helper.skipping_deep("skipped past the helper")
_warn_helper.skipping_deep("skipped past the helper, level 2", 2)
_warn_helper.skipping_deep("skipped past the helper, level 3", 3)

for text in ["ünïcödé", "日本語", "😀", "", " ", "a\nb", "tab\there", "x" * 200]:
    warnings.warn(text)

class Custom(UserWarning):
    def __str__(self):
        return "custom text"
warnings.warn(Custom("ignored"))
with warnings.catch_warnings(record=True) as log:
    warnings.simplefilter("default")
    warnings.warn(Custom("a"))
    warnings.warn(Custom("b"))
    warnings.warn("custom text", Custom)
    print([(str(w.message), w.category.__name__) for w in log])
class Outer:
    class Inner(warnings.WarningMessage):
        pass
print(repr(Outer.Inner("m", UserWarning, "f.py", 1)))
class Parent(Warning): pass
class Child(Parent): pass
warnings.filterwarnings("error", category=Parent)
try:
    warnings.warn("child", Child)
except Parent as e:
    print("caught", type(e).__name__, e)
warnings.resetwarnings()
warnings.simplefilter("always")

with warnings.catch_warnings(record=True) as a:
    with warnings.catch_warnings():
        warnings.simplefilter("error")
        try:
            warnings.warn("error in the inner")
        except UserWarning as e:
            print("inner error", e)
        warnings.simplefilter("always")
        warnings.warn("recorded by the outer")
    with warnings.catch_warnings(record=True) as b:
        warnings.warn("recorded by b")
    warnings.warn("recorded by a")
print([str(w.message) for w in a], [str(w.message) for w in b])
