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
print(script.start().value)        // prints: 30
```

A script's name says its language. `Script.compile(..., trusted = false)` makes a safe one, which reaches
no files, network or processes; `start(limits = Limits(steps = 100_000))` stops one that runs too long.

```ww
try {
  Script.compile("open('secret.txt')\n", name = "safe.py", trusted = false).start()
} catch (e : ScriptException) {
  print(e.message!!.split("\n").last().split(":")[0])   // prints: PermissionError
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

- It is slower than CPython for most code: loops, calls and lists about 5 times, dicts, sets,
  generators and strings 10 to 15, objects of classes about 30, raising an exception about 50
  (bench/snippy/sections.py, December 2026).
- An int of more than 4,300 digits is turned into text, where CPython refuses (its
  `sys.int_info` says the limit all the same).
- A traceback has no `~~~^^^` under the part of a line that failed.
- `list.sort` gives the same order but makes other comparisons on the way.
- `id()` of two equal lists may be the same number.
- `enumerate`, `filter`, `map`, `reversed` and `zip` are functions, where CPython's are types.
- There are no threads, sockets or subprocesses in it.
