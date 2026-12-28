# WinterWolf

WinterWolf is a self-contained, statically typed, object-oriented scripting language.
`ww script.ww` runs a script with nothing else installed, and a program built with
`ww build --exe` runs without `ww` at all. Source is compiled to bytecode and run on a virtual
machine, which makes machine code of its own for what runs often; the implementation is C++20.

```ww
class Animal {
  val name : string
  fun init(name : string) {
    this.name = name
  }
  fun speak() => "${this.name} makes a sound"
}

class Dog : Animal {
  override fun speak() => super.speak() + " - woof!"
}

for pet in [Animal("Generic"), Dog("Rex")] {
  println(pet.speak())
}
```

`ww` carries with it, with nothing to install:

- the standard library: text, collections, numbers, files, processes, sockets, images, JSON,
  and tasks, threads, workers and parallel sections;
- **Jade**, windows and widgets, on Windows and on Linux (Wayland);
- **Crypto** and **Web** (TLS and HTTP), and **Formula**, spreadsheet formulas;
- **Snippy**, a Python-like language that runs on the same virtual machine (`ww script.py`).

## Building

What to install, and every step, for both: [Building ww](docs/building.html).

Windows, with Visual Studio 2026 or 2022: the workload "Desktop development with C++" and its part "C++ Clang tools for Windows":

```
build.bat
```

Linux, with Clang 19 or later (GCC builds it too), CMake and Ninja:

```
CXX=clang++ cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

ARM64 and the rest: [Building and using ww](docs/tools.md).

The tests need the test data other projects publish, which the repository does not keep:
`ww tools/tests/fetch.ww` downloads it (once per checkout; see [Building and using ww](docs/tools.md)).

## Using it

```
ww                          start the shell
ww hello.ww                 run a script
ww check hello.ww           check its types, running nothing
ww test                     run the tests (@Test) in this folder
ww build hello.ww --exe     make a program of it that needs no ww
ww --help                   every command and option
```

## Documentation

| | |
| --- | --- |
| [The language](docs/language/README.md) | the guide, in nine chapters |
| [The standard library](docs/library.md) | numbers, text, collections, files |
| [Doing several things at once](docs/concurrency.md) | tasks, threads, workers, parallel sections |
| [Streams, processes, sockets](docs/system.md) | and functions of other libraries |
| [Windows and widgets: Jade](docs/jade.md), [graphics](docs/graphics.md) | |
| [Crypto](docs/crypto.md), [Web](docs/web.md), [Formula](docs/formula.md), [Snippy](docs/snippy.md), [Lykos](docs/lykos.md) | the other libraries |
| [Building and using ww](docs/tools.md) | commands, the cache, programs of their own |
| [Coming from Kotlin](docs/porting.md) | what is written differently |
| [How ww works, and its tests](docs/internals.md) | |
| [Limitations](docs/limitations.md) | |

`docs/language.html` is the reference: every keyword and the whole standard library;
`docs/formula.html` is the guide to `import Formula`. GitHub shows `.html` files as text: open them
from a copy of the repository.

`docs` holds the language's documentation and reference alone. The plans the work follows, what
is still to do (`plans/outstanding.html`) and the record of what was built and decided
(`plans/plans-and-gaps.html`, `plans/language-choices.html`) are in [plans](plans).

Programs to read and run are in [examples](examples).

## License

Apache License 2.0 with a runtime library exception: a program built with WinterWolf carries parts
of it (the runtime, the standard library, and Jade if it imports it), and may be distributed on any
terms, without the attribution the license otherwise asks for. The full text is in
[LICENSE](LICENSE).

WinterWolf's Unicode tables are made from Unicode's data files, under the
[Unicode License v3](LICENSE-Unicode.txt). It asks that its text go with the data, so the text is
built into `ww.exe` and into every program built with it: there is nothing to add to a program you
pass on. `ww --licenses` prints it, `ww --licenses <program>` prints it from a program ww built, and so does
that program itself where it is started with `WW_LICENSES=1` set; a program can show it too, as
`Program.licenses`.

Copyright 2026 Jade.
