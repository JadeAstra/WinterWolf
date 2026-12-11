# How ww works, and its tests

## How it works

```
source ──lexer──▶ tokens ──parser──▶ AST ──compiler──▶ bytecode ──▶ VM ──▶ native code,
                                                          │                for what runs often
                                                          └── ww build ──▶ .wwc file
                                                                           or an .exe
```

| File | Role |
| --- | --- |
| `src/lexer.*` | Tokens, including string interpolation and significant line breaks |
| `src/parser.*`, `src/ast.h` | Recursive-descent parser producing the syntax tree |
| `src/compiler.*` | Scope resolution, closures and code generation; module loading |
| `src/bytecode.*` | Instruction set, bytecode verifier, disassembler, `.wwc` reader/writer |
| `src/value.*` | Values and heap objects (strings, lists, maps, classes, closures...) |
| `src/vm.*` | Interpreter loop, calls, exceptions, mark-and-sweep garbage collector |
| `src/native/*` | Native code for what runs often, x86-64 and ARM64: the emitters, registers, regions, SSA |
| `src/checker.cpp` | The types, checked when a program is compiled |
| `src/builtins.cpp`, `src/stdlib.cpp` | Standard library, the part built into the runtime |
| `src/threads.cpp` | Threads and the lock they share, locks for programs, the event loop, tasks and the generators sequences run on |
| `src/io.cpp` | Streams, processes and sockets |
| `src/worker.cpp` | Workers: a second runtime on its own thread, and the copying of messages |
| `src/parallel.cpp` | Parallel sections: an interpreter for each core on one heap, and who owns what |
| `src/text/face.*` | A font file read: names, the character map, widths, quadratic outlines |
| `src/text/cff.*`, `variation.*` | Cubic outlines (a program for each glyph); variable fonts |
| `src/text/color.*`, `bitmaps.*` | Colour emoji: layers and paints, and the kind that are pictures |
| `src/text/raster.*` | An outline turned into an antialiased picture |
| `src/text/fonts.*`, `system.cpp` | The fonts there are, matching and fallback; the one file written per system (which font files are installed) |
| `src/text/engine.*`, `api.cpp` | A font at a size: the measuring rule, hinting, drawing; the built-in the library is written on |
| `src/image/png.*` | PNG files, with the compression they use |
| `src/std/*.ww` | Standard library, the part written in WinterWolf; packed into `ww.exe` by the build (`cmake/embed.cmake`) and loaded before every program |
| `src/jade/platform.h`, `platform_win.cpp`, `platform_linux.cpp` | Jade's native layer, the part written per system (Win32, Wayland): a window, its events, the clipboard, the tray |
| `src/jade/render.*`, `gl.*` | Drawing with OpenGL: one small record for each shape, the glyph atlas, pictures on the card |
| `src/jade/api.cpp` | The built-in the Jade library is written on; where layout units become pixels |
| `lib/Jade/*.ww` | The Jade library: its native layer, the types it takes from the JDK, components, the grid, the widgets, and the window with what it makes of the keyboard and the pointer |
| `lib/Crypto`, `lib/Web`, `lib/Formula`, `lib/Snippy` | The other libraries carried in ww, written in WinterWolf (Crypto's speed pieces in `src/crypto`) |
| `src/main.cpp` | Command line, the shell, and building standalone programs |

Every function is checked by the verifier before it can run, whether it came from the
compiler or from a `.wwc` file: operands must be in range and the stack depth consistent on
every path. That is also where each function's stack requirement is computed.

A standalone program is a copy of `ww.exe` with the compiled bytecode attached to the end
of the file, followed by its size and a marker. On startup ww looks at the last bytes of
its own file; when the marker is there it runs the attached program instead of reading the
command line. `ww.exe` is linked with the static C++ runtime so that such a copy has no
DLLs to bring along. An icon is written into the copy's resources before the bytecode is
attached.

## Tests

```
build\ww.exe tests\runner\run.ww
```

The test runner is a WinterWolf program with a window: every check of the suite in a table, with its
status, a mark for each way it is run and the time it took, kept up to date as the checks run.
Choose one to see what it gave; run them all, the failed ones, the ones shown or the one chosen;
show only the failed, the running or the passed, or find one by name; and choose the ww to
test, the ways, how many run at once and a stress setting. It tests the `ww` that runs it,
unless told another.

Each `tests\*.ww` file states its expected output in `// expect:` comments. The runner
executes every test five ways (from source, again from the program the first run kept, again
from the units it kept, from a compiled `.wwc`, and built into an `.exe`) and expects the
same result from each. A last check builds a program with `--icon` and looks for the icon in
the result.

`--console` prints what failed instead, and ends with `<n> passed, <m> failed`.
`--parallel 24` runs 24 checks at a time,
each in a directory and with a cache of its own; a check that fails is run again alone, and
reported only if it fails again (one that passes alone is listed as such). `--ways script` runs
only some of the five ways, which is enough under the stress settings below: they look for
faults in the runtime, which do not depend on how the program was loaded. `--stress` runs the
suite, then once more under each stress setting, one way; `--setting gc-stress` (or
`copy-reads`, `thread-stress`, `native-results`) runs it under one.

```
build\ww.exe tests\runner\run.ww --console --parallel 24
build\ww.exe tests\runner\run.ww --console --parallel 24 --stress
build\ww.exe tests\runner\run.ww --console --parallel 24 --ways script --setting gc-stress
```

`// expect error output:` is for a program that finishes normally having reported an error
(one that ended a thread, say).

`tests\check\*.ww` are checked with `ww check`, a `// check:` comment on each line that
must be reported (and a `// frozen: here` or `// frozen: copies: <why>` comment on the line of
a `frozen()`, what `ww check --explain-frozen` must say of it); `tests\shell\*.shell` are typed
into the shell; and `tests\testing\*.ww`
are run with `ww test`, their `// expect:` lines what it prints.

The tests of fonts and text use fonts every Windows since 10 has, and test what must hold
whatever the version of a font: that drawing lands where measuring says, not particular
numbers. The PNG pictures in `tests\png.ww` were written by Windows' own PNG writer.

Setting `WW_THREAD_STRESS=1` makes the threads of a program change places at every
opportunity, which is how the code that threads share is tested. `WW_CORES=n` gives
parallel sections `n` cores whatever the machine has.

Setting the environment variable `WW_GC_STRESS=1` makes the VM collect garbage at every
opportunity, which is slow but useful for finding memory bugs when changing the VM.
