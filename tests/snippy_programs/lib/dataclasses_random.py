# dataclasses: classes made at random (a fixed seed) from fields of every kind (plain, with
# defaults, factories, field() options, ClassVar, InitVar, KW_ONLY), with or without a dataclass
# base, methods of their own and any of dataclass()'s arguments; for each, the error it gives or
# what it was given (__doc__, __match_args__, __slots__, __hash__), an object made from it, its
# repr, comparisons, hash, fields, asdict, astuple and replace.
import random
import re
import dataclasses
from dataclasses import dataclass, field, fields, asdict, astuple, replace, InitVar, KW_ONLY, MISSING
from typing import ClassVar

rng = random.Random(20261215)
ADDR = hex(id(MISSING))
FLAGS = ["init", "repr", "eq", "order", "unsafe_hash", "frozen", "match_args", "kw_only", "slots", "weakref_slot"]


def show(x):
    return str(x).replace(ADDR, "ADDR")


@dataclass
class BaseThawed:
    b0: int = 100


@dataclass(frozen=True)
class BaseFrozen:
    b0: int = 200


@dataclass
class BaseRequired:
    b1: int


def make_case(n):
    ann = {}
    ns = {}
    names = []
    kinds = []
    count = rng.randrange(0, 6)
    for i in range(count):
        name = "f%d" % i
        roll = rng.random()
        if roll < 0.06:
            ann["_k%d" % i] = KW_ONLY
            continue
        if roll < 0.14:
            ann[name] = ClassVar[int]
            kind = "cv"
        elif roll < 0.24:
            ann[name] = InitVar[int]
            kind = "iv"
        elif roll < 0.32:
            ann[name] = "int"
            kind = "f"
        else:
            ann[name] = int
            kind = "f"
        d = rng.random()
        if d < 0.35:
            pass
        elif d < 0.55:
            ns[name] = rng.randrange(10)
        elif d < 0.57:
            ns[name] = []
        else:
            opts = {}
            o = rng.random()
            if o < 0.3:
                opts["default"] = rng.randrange(10)
            elif o < 0.5:
                opts["default_factory"] = (lambda v=rng.randrange(10): v)
            for key in ("init", "repr", "compare"):
                if rng.random() < 0.2:
                    opts[key] = False
            if rng.random() < 0.15:
                opts["hash"] = rng.choice([True, False])
            if rng.random() < 0.2:
                opts["kw_only"] = rng.choice([True, False])
            if rng.random() < 0.1:
                opts["doc"] = "doc %d" % i
            if rng.random() < 0.03:
                opts["default"] = 1
                opts["default_factory"] = list
            try:
                ns[name] = field(**opts)
            except ValueError as e:
                return None, "field(): " + str(e)
        names.append(name)
        kinds.append(kind)
    if rng.random() < 0.015:
        ns["stray"] = field(default=1)
    extras = []
    for meth in ("__eq__", "__hash__", "__lt__", "__setattr__", "__repr__", "__init__", "__match_args__"):
        if rng.random() < 0.05:
            extras.append(meth)
            if meth == "__hash__":
                ns[meth] = rng.choice([None, lambda self: 1])
            elif meth == "__match_args__":
                ns[meth] = ("own",)
            elif meth == "__slots__":
                ns[meth] = ()
            elif meth == "__init__":
                ns[meth] = lambda self, *a, **k: None
            elif meth == "__setattr__":
                ns[meth] = lambda self, n, v: object.__setattr__(self, n, v)
            elif meth == "__repr__":
                ns[meth] = lambda self: "own repr"
            else:
                ns[meth] = lambda self, o: NotImplemented
    ivs = [nm for nm, k in zip(names, kinds) if k == "iv"]
    if ivs and rng.random() < 0.7:
        ns["__post_init__"] = lambda self, *a: None
    flags = {}
    for flag in FLAGS:
        if rng.random() < 0.15:
            flags[flag] = not dataclass.__kwdefaults__[flag]
    if flags.get("weakref_slot") and rng.random() < 0.8:
        flags["slots"] = True
    base = rng.choice([(), (), (), (), (), (), (BaseThawed,), (BaseFrozen,), (BaseRequired,)])
    if flags.get("slots"):
        base = ()  # (Snippy's slots make no descriptors that would hide a base's class attributes)
    if base == (BaseFrozen,) and rng.random() < 0.7:
        flags["frozen"] = True
    ns["__annotations__"] = ann
    desc = "%s %s base=%s extras=%s ns=%s" % (list(ann.items()), flags, [b.__name__ for b in base], extras,
                                              sorted(k for k in ns if not k.startswith("__")))
    try:
        cls = dataclass(type("K%d" % n, base, ns), **flags)
    except (TypeError, ValueError) as e:
        return None, desc + "\n  ! " + type(e).__name__ + ": " + str(e)
    return cls, desc


def build(cls):
    if not cls.__dataclass_params__.init:
        return [], {}
    pos, kw = [], {}
    for f in cls.__dataclass_fields__.values():
        if repr(f._field_type) == "_FIELD_CLASSVAR" or not f.init:
            continue
        v = rng.randrange(10)
        if f.default is not MISSING or f.default_factory is not MISSING:
            if rng.random() < 0.5:
                continue
            kw[f.name] = v
        elif f.kw_only:
            kw[f.name] = v
        else:
            pos.append(v)
    return pos, kw


def clean(s):
    return re.sub(r" at 0x[0-9a-f]+", "", str(s)).replace("<class 'int'>", "int")


def safe(label, fn):
    try:
        print(" ", label, clean(fn()))
    except Exception as e:
        print(" ", label, "!", type(e).__name__ + ":", clean(e))


def rel(a, b):
    out = []
    for op in ("==", "!=", "<", "<=", ">", ">="):
        try:
            out.append(str(eval("a %s b" % op)))
        except Exception as e:
            out.append(type(e).__name__)
    try:
        out.append(str(hash(a) == hash(b)))
    except Exception as e:
        out.append(type(e).__name__ + ": " + str(e))
    return " ".join(out)


for n in range(330):
    cls, desc = make_case(n)
    print("case", n, clean(desc))
    if cls is None:
        continue
    print("  doc:", cls.__doc__, "| match:", getattr(cls, "__match_args__", "-"), "| slots:", getattr(cls, "__slots__", "-"),
          "| hash:", "None" if cls.__hash__ is None else "object" if cls.__hash__ is object.__hash__ else "made" if
          getattr(cls.__hash__, "__qualname__", "").endswith("K%d.__hash__" % n) else "other")
    print("  fields:", [(f.name, f.init, f.repr, f.compare, f.hash, clean(f.kw_only)) for f in fields(cls)])
    pos, kw = build(cls)
    try:
        a = cls(*pos, **kw)
        b = cls(*pos, **kw)
    except Exception as e:
        print("  make", pos, kw, "!", type(e).__name__ + ":", e)
        continue
    safe("made %s %s ->" % (pos, kw), lambda: repr(a))
    safe("compare", lambda: rel(a, b))
    safe("asdict", lambda: asdict(a))
    safe("astuple", lambda: astuple(a))
    changes = {}
    for f in fields(cls):
        if f.init and rng.random() < 0.5:
            changes[f.name] = rng.randrange(10)
    if rng.random() < 0.1 and fields(cls):
        changes[fields(cls)[0].name] = 0
        changes["nope"] = 1
    safe("replace %s ->" % changes, lambda: repr(replace(a, **changes)))
    if fields(cls) and cls.__dataclass_params__.frozen:
        safe("set", lambda: setattr(a, fields(cls)[0].name, 1))
