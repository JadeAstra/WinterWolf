# Snippy

Snippy is a Python-like language that runs on WinterWolf's virtual machine. It is a language of its own,
made for scripts inside WinterWolf programs, and not an implementation of any other: what it does is
checked against CPython 3.14 where the two are meant to agree, and where they differ it says so below.

## Running it

A file that ends in `.py` or `.snippy` is Snippy:

```
ww hello.py
ww build hello.py --exe
```

## From WinterWolf

```ww
val script = Script.compile("sum(n * n for n in range(5))\n", name = "squares.py")
println(script.start().value)        // prints: 30
```

A script's name says its language. `Script.compile(..., trusted = false)` makes a safe one, which reaches
no files, network or processes; `start(limits = Limits(steps = 100_000))` stops one that runs too long.

```ww
try {
  Script.compile("open('secret.txt')\n", name = "safe.py", trusted = false).start()
} catch (e : ScriptException) {
  println(e.message!!.split("\n").last().split(":")[0])   // prints: PermissionError
}
```

A script can be stepped through (`onStep`, in `Script.compile`, a `ScriptVM`'s compile or `Compiler.compile`):
before each of its own statements the program is given where it stands, the count so far, how deep in its
calls it is, and its variables with Python's names and reprs: a function's own, then what it uses of the
functions around it, then the module's. Giving false stops it there; no `except` or `finally` of the
script's sees that stop, and what it had printed by then is printed.

```ww
val shown : List<string> = []
try {
  Script.compile("x = 1\ny = x + 1\nz = y * 2\n", name = "steps.py", onStep = { step ->
    if (step.index == 3) { shown.add("line ${step.line}: ${step.variables().join(", ")}") }
    step.index < 3
  }).start()
} catch (e : ScriptStoppedException) {
  println(shown[0])        // prints: line 3: x = 1, y = 2
}
```

A WinterWolf program can import a Snippy file, `import "helper.py" as helper`, and call what it defines,
`helper.twice(4)`. A script can be given an object of the program's as its `api`, and asked to give one
back that fits an interface of the program's (`gives`).

## What it has

Functions with every kind of parameter, classes, decorators, comprehensions, generators, `async` and
`await`, pattern matching, exceptions and exception groups, `with`, type parameters, f-strings, and ints
of any size.

Modules: abc, annotationlib, argparse, asyncio, bisect, calendar, cmath, collections, collections.abc,
contextlib, dataclasses, datetime, decimal, difflib, doctest, enum, fnmatch, fractions, functools, glob,
hashlib, heapq, io, itertools, json, logging, math, operator, os, os.path, pathlib, pprint, queue, random,
re, statistics, string, struct, sys, textwrap, time, timeit, traceback, types, typing, unicodedata,
unittest, warnings and zlib. Some have parts left out; a module not here is a `ModuleNotFoundError`.

## Where it differs

- It is slower than CPython for most code: loops, calls, lists and floats about 5 times, dicts,
  sets, generators and strings 8 to 16, objects of classes about 25, raising an exception about 50
  (`bash bench/snippy/compare.sh <ww>`, each section in a process of its own, December 2026).
- A traceback has no `~~~^^^` under the part of a line that failed.
- `list.sort` gives the same order but makes other comparisons on the way.
- `id()` of two equal lists may be the same number.
- `enumerate`, `filter`, `map`, `reversed` and `zip` are functions, where CPython's are types.
- There are no threads, sockets or subprocesses in it.
- `math` and `cmath` are WinterWolf's own functions, the same on every system: `math`'s the
  nearest float or within an ulp (`math.gamma(0.5)` is `1.772453850905516`, the nearest to √π,
  where CPython gives `1.7724538509055159`), `cmath`'s within a few ulps; CPython's come from the
  system's C library, so a last digit may differ. Special values and errors are as CPython's.
