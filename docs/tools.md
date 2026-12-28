# Building and using ww

## Building

What to install on each, and every step: [Building ww](building.html).

Windows with Visual Studio 2026 or 2022 (the workload "Desktop development with C++" and its part
"C++ Clang tools for Windows"):

```
build.bat
```

This finds Visual Studio's clang-cl and lld-link, configures with the CMake and Ninja that ship
with Visual Studio, and produces `build\ww.exe`, which carries the standard library and `lib`
inside itself. Microsoft's own compiler (`cl.exe`) does not build ww.

Beside it the build makes `build\ff.exe` (`build/ff` on Linux): all of ww.exe, and Frostfang, the
library for games and 3D (`docs/frostfang.md`), which ww.exe has none of. A program that imports
Frostfang runs and is built with ff; any other runs under either, and `ff build` makes it the size
`ww build` does. The test runner runs Frostfang's tests under the ff beside the ww it tests.

Linux with Clang 19 or later (GCC builds it too), CMake and Ninja:

```
CXX=clang++ cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build/ww tools/tests/fetch.ww
build/ww tests/runner/run.ww --parallel 16
```

The tests use other projects' published test data (Project Wycheproof's, NIST's ACVP vectors,
x509-limbo's), and Snippy's tests run third-party Python scripts; none of it is kept in the
repository. It all lives in `tests/remote`, nothing of which is in the repository;
`tools/tests/README.md` says where each comes from, and its license. `ww tools/tests/fetch.ww` downloads it once per checkout (about 80 MB, from the
fixed commits and versions in `tools/tests/sources.json`, each file checked against its SHA-256),
and again when that list changes; `--check` only says what is missing. The test runner stops at
once, naming it, while any is missing. The Unicode Character Database files `tools/unicode`
makes WinterWolf's Unicode tables from are fetched into `tests/remote` too, and so is test262,
ECMAScript's conformance suite (about 90 MB more, one archive), which no suite test reads:
`tools/lykos/test262.ww` measures Lykos's reader on it, against reference results made as
`tools/tests/README.md` says.

Windows (Jade, on a Wayland desktop) and `ww build --exe` work there too. A test of something only
Windows has says so in a line `// windows only: <why>` and is passed over. macOS has the same code
as Linux but has not been tried.

ARM64 builds too: for aarch64 Linux, with native code, built on x86-64 Linux with Clang and run
under QEMU (`cmake/aarch64-linux.cmake` says how); for Windows on ARM, where programs run in the VM
alone, with clang-cl and `--target=arm64-pc-windows-msvc` (Visual Studio's ARM64
C++ build tools needed; the build skips the steps that run the new ww, which an x64 machine
cannot).

## Usage

```
ww                                 start the interactive shell
ww <file> [args...]                run a source (.ww) or bytecode (.wwc) file
ww build <file> [-o <out.wwc>]     compile a source file to a bytecode file
ww build <file> --exe [-o <app.exe>] [--windowed] [--icon <file.ico>]
                                   compile it into a program of its own
ww check <file>                    check a source file's types, running nothing
ww check --explain-frozen <file>   and say which frozen() calls freeze a list, map or set where it is
ww drive <file> <steps file>       run a program with its windows hidden, worked by the steps
ww drive <file> -e "<steps>"       (click "OK", type "text", key ctrl+a, show, picture a.png...)
ww dap                             the debugger, for an editor (VS Code): see docs/debugger.md
ww test [<file or folder>...]      run the tests (@Test) of the files, or of the files in
                                   the folders that have some (the current one if none)
ww dis <file>                      list the bytecode of a source or bytecode file
ww doc <file>... [-o <page.html>]  a reference page of the files' declarations, from the
                                   comments above them (--template, --missing)
ww lib [<folder>] [--replace]      write the libraries ww carries (Jade) out as files, to
                                   change them; --std <folder>: the standard library's, to read
ww --version                       the version, and where each library comes from
ww --licenses [<program>]          ww's licence, and Unicode's, whose data it carries; or those of a
                                   program ww build --exe made
ww --help [<command or option>]    every command and option; more on one of them
```

`ww --help` lists every command and option, one line each; `ww --help build`, `ww --help --exe`
or `ww --help settings` (the `WW_...` environment variables) says more of one.

`ww doc` describes each declaration by the `//` comment written directly above it; a comment
standing on its own (a blank line after it) is a heading, `// ---- Part ----` or `// -- Group --`,
or text between them. Private and internal names are left out. `--missing` lists the
declarations with no comment, and `--template page.html` puts the reference into a page of
one's own where it says `<!-- ww doc -->`. [docs/language.html](language.html), every
keyword and the whole standard library, is made that way:

```
ww doc src/std/*.ww --template docs/language-template.html -o docs/language.html
```

The guide to `import Formula`, [docs/formula.html](formula.html), is made the same way from
docs/formula-template.html (the command is at its top), and its function reference,
[docs/formula-functions.html](formula-functions.html), by `ww tools/formula/functions.ww`.

Code written before D193, with `open List<int>` and `toOpenList()`, is brought up to date by
`ww tools/convert/open-to-view.ww <files or folders>`: `open` dropped, `toOpenList()` and the
like made `toList()`, and `view` written where code only reads what it is given or hands out
what its class keeps. Where a call still does not fit, `ww check` with `WW_VIEW_FIXES=<file>`
set writes down each written type that, made `view`, would let it fit, each cast whose result
is changed (`as open List<int>`, D194), each `view` that stops a change, and each method
whose body, and every override's, only reads, where `view fun` would let it be called through
a view name or from a getter (D195);
`ww tools/convert/open-to-view.ww --fixes <file>` puts in or takes out the word. With
`WW_VIEW_NOADD` set as well, only the last two are written down.

`ww build` bundles the file and everything it imports into one `.wwc`, which runs without
the sources. Exit codes: 0 success, 65 compile error, 66 file not found, 70 uncaught runtime
error, or whatever the script passes to `exit()`.

The shell checks each input as a file is checked, with what earlier inputs declared and
imported in reach: a mistake is a compile error, and the input is taken back. A function
declared again takes the place of the one before.

Running a script keeps the program it compiled for the next run, in a cache of this machine's
own (`%LOCALAPPDATA%\WinterWolf\cache` on Windows, `~/.cache/ww` elsewhere, or the folder
`WW_CACHE` names; never beside the script). A run with nothing changed starts from it,
without reading, checking or compiling: "nothing changed" is each file's size and time, then
its text where those differ, for the script and everything it imports, the files of each
folder it imports, and `ww.exe` itself. A damaged entry counts as missing; past 500 MB the
entries used longest ago go first; deleting the cache costs one slower start. With
`WW_TIMES` set, ww says how long the program took to be ready, and on what.

When something has changed, only what it touches is compiled again. Each file, or each folder
imported whole, is kept compiled with its file's summary: what it declares, with what other
files learn from its function bodies (a result type not written; whether a lambda passed in
runs there and then). Another file is compiled again only if it changed itself or a summary it
depends on did, so an edit inside a function's body compiles that file alone, and the bodies
of what is put back are not checked again. Files are parsed a few at a time, on threads of
their own. The standard library is compiled when `ww.exe` is built, as the build's last
step, and carried in it: no run compiles or checks it.

### Standalone programs

`ww build --exe` turns a script into an executable of its own:

```
ww build examples\bank.ww --exe                        makes examples\bank.exe
ww build examples\bounce.ww --windowed -o Bounce.exe   a GUI app with no console window
ww build app.ww --windowed --icon app.ico              app.exe, with an icon of its own
```

The result is one file holding the WinterWolf runtime and the compiled script with everything it
imports, the `Jade` library included. It needs neither `ww.exe`, the sources nor `lib` to
run, so it can be copied to another machine as it is.

What the program can never reach is left out of it: the functions, classes and extension
functions of the standard library, of Jade and of the script that nothing it runs names, and
the parts of the runtime no program needs to run (the compiler, the checker and the shell),
and Jade's window, drawing and text engine, Tensor, WebP, Crypto and the names of characters when
nothing left in the program uses them. A `println("hi")` built is 6.2 MB, and a Jade app about 9 MB (Windows,
December 2026).

A built program runs as its own process, named after its file: `Todo.exe` is listed as
`Todo.exe` in Task Manager, never as `ww.exe`, so two WinterWolf apps running side by side are
told apart by name. Rename the file and the process name follows.

- Every command-line argument goes to the script and shows up in `Program.arguments`; a built program has
  no `build`, `dis` or other ww commands.
- `--windowed` is for GUI apps: starting the program opens no console window. `print` output
  then goes nowhere unless it is redirected, and an uncaught error is shown in a message box
  instead of being printed.
- Without `--windowed` the program is a console program, with `print`, `input()` and exit
  codes working as they do under `ww`.
- `--icon app.ico` gives the program an icon: Explorer, the taskbar and Task Manager show it
  for the file, and the program's windows carry it in their title bars. It takes an `.ico`
  file, which can hold the picture in several sizes (16, 32, 48 and 256 pixels cover what
  Windows asks for). Without it the program has the plain default icon.
- Asking for a name ending in `.exe` with `-o`, or for an icon, implies `--exe`.

**Licences.** A built program carries tables made from Unicode's data, whose licence asks that its text go
with them. The text is inside the program, so there is no file to add when it is passed on. It is shown by:

- `ww --licenses app.exe`, which reads it out of the file without running the program;
- the program itself, started with the environment variable `WW_LICENSES=1` set: it says why it
  does not run, prints the text, says how to have it run as usual, and does nothing else. A `--windowed` program prints it in the console it was started from, or shows it in a box;
- `Program.licenses`, the text in the program, to put in an About window or behind an option of its own:

```ww
if (Program.arguments.contains("--licenses")) { println(Program.licenses); exit(0) }
```

WinterWolf's own licence asks for no notice in a program built with it.

**Data files.** A program's data files (its icons, its translations, a table it starts from) go
in a folder named `resources` beside its main file, and the program reads them with
`Program.resource("lang/de.lang")` (bytes), `Program.resourceText(...)` (text) and
`Program.resourceNames`:

```
app/
  app.ww                 val german = Program.resourceText("lang/de.lang")!!
  resources/
    icon.svg
    lang/de.lang
    lang/en.lang
```

Run from its source (`ww app.ww`), the program reads the folder as it is, so an edit to a file
is seen at the next read. `ww build` packs every file under the folder into what it makes, an
executable or a `.wwc`, and the built program reads its data files from itself alone: the folder
need not be copied with it, and a `resources` folder beside it where it runs is not looked at.
Names are paths in the folder with `/` between folders, matched exactly, capitals too (on
Windows as well, as the packed names are). The files are part of the program's file and are
read into memory with it as it starts: for a few megabytes of icons and text, not a game's
gigabytes of levels, which belong in files beside it.
