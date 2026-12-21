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

- Text is not laid out from top to bottom (Mongolian, and Chinese and Japanese so written, run
  from left to right). `Font.breakLines` does not know the words of Thai, Lao, Khmer and Burmese,
  which are written without spaces: a line breaks between their letters where nothing else fits.
  A caret in text of both directions is drawn once, where text of the line's own direction would
  go on. A font's optional features (small capitals, old-style figures) cannot be asked for, and
  a script's forms for one language in particular are not chosen.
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

- They carry the runtime: 6.2 MB for a `println("hi")` and 9.2 MB for one that imports Jade, on
  Windows; 6.0 and 8.5 MB on Linux.
- They carry no version information, and since they are unsigned Windows may ask for confirmation
  the first time one downloaded from the internet is run. The script inside is stored as bytecode,
  not encrypted.
- `--icon` takes `.ico` files only. Explorer remembers icons, so a program rebuilt with a different
  icon can show its old one there for a while.
