# Modules

**A folder is a namespace.** The files of one folder share their top-level names: a function,
class or variable declared in one is in reach of the others, with no import. Other folders
see nothing of it until they import it:

```ww
import Shapes              // the folder Shapes: its names are written Shapes.Circle
import Shapes.*            // the same, and its names can be written bare as well: Circle
import Jade.Chart          // the folder Jade/Chart: Jade.Chart.Axis
import Jade as Ui          // under a name of your own: Ui.Button
import Shapes.Circle       // a file, Shapes/Circle.ww: loads that one file
import Shapes.{Circle, area as circleArea}   // these of its names bare as well (D190)
import "../shared/util" as Util    // a path that is not made of plain names goes in quotes
```

- **`import Shapes` makes you say `Shapes.`** in front of everything you use from it. That
  keeps a file's own names and the library's apart, and shows where each name comes from.
- **`import Shapes.*` brings in every name the file may see**: the public ones, and the
  `internal` ones if the file belongs to the same library. Private names never. The name
  `Shapes.Circle` still works, for the cases below.
- **`import Shapes.{Circle, area}` brings in the names it picks** (D190), each bare as well
  as `Shapes.Circle`; `{area as circleArea}` gives one another name in this file. A name picked
  must be one the file could see with `.*`: one the folder does not have, or another library's
  `internal` one, is an error at the name. A name the braces leave out is written `Shapes.area`.
- An import counts for the file that writes it, and only that file. It is not passed on: what
  the folder itself imported stays its own business.
- A bare name means one thing (D187). A name the file's folder declares that a `.*` import
  brings in too is an error at the declaration, if the file has it, or else at the import;
  so is one two imports both pick with braces, at the second. Import it without `.*` or leave
  it out of the braces and write `Shapes.title`, or give one another name. The standard
  library's names are not counted: a program's own come before them.
- Two `.*` imports may both bring in a name (D191): the imports are not an error, and
  `Jade.Button` and `Blah.Button` say which; only a bare `Button` is, where it is written. A
  name picked with braces is the one its bare use means, over those `.*` brings in.
- A name with an import in front works in types too (`fun show(b : Ui.Block)`).
- A library may hold an object called like itself. `Jade.Button` is then the library's class,
  and what the library has no name for, `Jade.requestRepaint()`, is looked for on the object.
- A name can be declared only once in a folder.

**How names are written.** Libraries (folders) and classes, enums, interfaces and objects
are in Title case: `Jade`, `Jade.Chart`, `ListBox`. Functions, methods, fields, variables and
constants and enum entries are in camelCase: `openWindow`, `windowOpener`, `Color.black`,
`Fill.horizontal`. Types are in Title case too (`List`, `Map`, `Number`, `Bytes`), except a fixed
set of basic ones, which are lowercase: `bool`, `char`, `byte`, `int`, `float`, the storage widths,
`string`, `any`, `nothing` and `unit`. The language does not
enforce this; it is how everything that comes with it is named.
- Built-in names (`print`, `Exception`, the types) are in reach everywhere.

Three words say who may see a top-level declaration:

```ww
private fun helper() { ... }      // this file only
internal val cache = {:}          // this library: its folder and those under it
fun open() { ... }                // everyone who imports the folder
```

A library is a folder directly inside `lib`, with everything below it, so `Jade` and
`Jade/Chart` can share `internal` names that programs using them cannot see. The folders of
a program count as one library.

An import is looked for next to the importing file, then in a `lib` folder beside `ww.exe`
where there is one, then among the libraries `ww.exe` carries inside itself, and nowhere else.
The libraries that come with WinterWolf, such as `Jade`, are inside `ww.exe`, so `ww.exe`
alone runs and builds a program that imports them. A library in a `lib` folder beside it is
used in place of the one of that name inside it, whole (a newer `Jade` without building ww
again); `ww --version` says which each is. `ww lib` writes the libraries `ww.exe` carries
into that folder as files, so that someone with only `ww.exe` can change them; a library
already there is left as it is unless `ww lib --replace` (files added to it are kept), and
`ww lib <folder>` writes them anywhere else, to read. A module that cannot be found is said at
once: `cannot find module 'Jade'`. An import means one thing (D189): where a file `pages.ww`
and a folder `pages` sit side by side, `import pages` is an error naming both, and
`import "pages.ww"` or `import "pages/"` says which; so is a folder or file of the program's
own named as a library (`jade/` beside `import Jade`), which only renaming it settles. The case
of the names is not looked at. A file importing its own folder (`pages.ww`'s `import pages.*`)
means the folder.

**Order.** Within a file, and across the files of a folder that is imported as a whole, the
order of declarations does not matter. Before anything else runs, the imports are loaded, the
functions defined and the classes set up, each after the classes it extends. A class's static
fields and an enum's entries are worked out the first time one of them is asked for, or when
the program reaches the class, whichever comes first. Everything else, top-level variables
and statements, runs in the order written, and for a folder file by file in alphabetical
order: a top-level variable can be used by a function at any time, but not by a statement
that runs before the variable's own line.
