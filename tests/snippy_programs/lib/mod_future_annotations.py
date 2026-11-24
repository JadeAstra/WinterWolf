# `from __future__ import annotations` as CPython 3.14 has it: every annotation kept as its text
# (as CPython's compiler writes it back), a class's __annotations__ filled as its body runs (no
# __annotate__), the module's a global dict, a function's given by its __annotate__; and the
# __future__ module's features.
from __future__ import annotations
import __future__
import annotationlib
import sys

print(__annotations__)
x: tuple[int, ...] = ()
y: "quoted"
print(__annotations__)


class C:
    a: list[int]
    b: Undefined | None = 3
    c: "str"
    d: dict[str, 'q']
    if False:
        e: int
    f: lambda x: x + 1
    g: Callable[[int, *Ts], str]
    h: -1 ** 2
    k: a.b[c]
    m: not x
    n: 1 if x else 2
    o: f"{x!r:>{y}}"
    p: {1: 2, **z}
    q: [i for i in range(3) if i]
    r: x[1:2, ::3]


print(C.__annotations__)
print(C.__annotate__, sorted(k for k in C.__dict__ if "ann" in k))


def f(a: int, *b: str, c: "x" = 1, **d: dict[str, int]) -> None:
    pass


print(f.__annotations__, f.__annotate__.__qualname__, f.__annotate__(1) == f.__annotations__)
print(annotationlib.get_annotations(C, format=annotationlib.Format.STRING))
print(annotationlib.get_annotations(C, format=annotationlib.Format.FORWARDREF) == C.__annotations__)
print(annotationlib.get_annotations(f, eval_str=True))
print(sys.modules[__name__].__annotations__ is __annotations__)

print(__future__.annotations, __future__.annotations.getMandatoryRelease(), __future__.annotations.compiler_flag)
print(__future__.all_feature_names)
print(__future__.division.getOptionalRelease(), __future__.CO_FUTURE_ANNOTATIONS, type(__future__.division).__name__)
print(sorted(k for k in dir() if "ann" in k))
