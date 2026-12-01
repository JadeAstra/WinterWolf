# Limitations

Each was tried against ww 0.9.5148 (2026-12-01), unless it says otherwise.

**The language**

- A loop's variable cannot be given a type: `for x : int in items` is an error.
- `if` always needs its braces, also as a value: `if wide { 200 } else { 100 }`.
- A class has one initializer: there are no secondary constructors.
- A class declared inside another does not belong to one object of the outer class (there is no
  `inner`), and an inherited static member needs the class name in front (`Base.max`).
- Top-level variables get their values in order (file by file for a folder), so one cannot be
  used by a statement that runs earlier, unless it is `lazy`.

**Text and graphics**

- Text is one glyph for each character, left to right, with no kerning and no ligatures. Scripts
  whose letters join or change places (Arabic, Hebrew's direction, Devanagari, Thai's marks) and
  emoji made of several characters are not laid out yet (`src/text/engine.h`).
- Emoji drawn as SVG are not read, and the styles a variable font names along axes other than
  weight are not families (not tried again).
- Drawing on a window or a surface is done from the main thread only; an image's canvas draws on
  any thread (not tried again).
- Jade needs OpenGL 3.3, and on Linux a Wayland desktop.

**Running**

- WinterWolf code runs on several cores at once only in a parallel section, on the items of one
  list, or in workers, which share nothing. Threads take turns.
- There is no macOS build that has been tried, and on Windows on ARM programs run in the virtual
  machine alone (not tried again).
- Bytecode files are verified when loaded, but that is a consistency check rather than a
  security sandbox (for that: [sandboxes](language/testing.md)). Run only `.wwc` files you trust.

**Programs of their own (`ww build --exe`)**

- They carry the runtime: 6.6 MB for a `print("hi")` and 9.3 MB for one that imports Jade, on
  Windows; 16.5 MB for the first on Linux, which leaves out nothing of the runtime.
- They carry no version information, and since they are unsigned Windows may ask for confirmation
  the first time one downloaded from the internet is run. The script inside is stored as bytecode,
  not encrypted.
- `--icon` takes `.ico` files only. Explorer remembers icons, so a program rebuilt with a different
  icon can show its old one there for a while.
