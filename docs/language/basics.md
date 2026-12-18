# Basics

```ww
val limit = 10           // immutable: assigning to it again is a compile error
var count = 3            // mutable
var picked : string?     // null until given a value

// Types: null, bool, int (64-bit), float, char, byte, string, list, map, range, function,
// class, instance
println(7 / 2, 7 / 2.0, 7 % 3)        // 3 3.5 1   (int / int truncates)
println("Hi $count, or ${count + 1}") // string interpolation
println(1 == 1.0, "a" + 1)            // true a1
```

## Strings

Strings use double quotes and build text from code with `$`:

```ww
"hello $name"                        // a variable
"hello ${car.name}"                  // any expression goes in braces
"hello ${session.getUser().name}"
"total: ${price * quantity}"
```

`$name` takes just the variable name, so `"$car.name"` is the car followed by the text
`.name`; use `${car.name}` for anything longer than one name. Values appear as `print` shows
them, and an object's `toString()` is used if it has one. A `$` that is not followed by a
name or `{` is an ordinary dollar sign (`"$5"`); write `\$` to keep one in front of a name
(`"\$name"`).

A string in three quotes is raw: it runs to the next three quotes, over as many lines as it
likes, and quotes and backslashes in it are just text. `$name` and `${...}` still work. With
`$$` in front, `$$name` and `$${...}` are read and a lone `$` is text, for text full of dollar
signs; each more `$` in front lets one more in a row be text:

```ww
val price = $$"""cost: $5, total: $$total"""     // cost: $5, total: 12
```
`trimIndent()` takes away the indentation its lines share and `trimMargin()` everything up to
a `|` at the start of each line, so that the text can be indented with the code around it:

```ww
val path = """C:\temp\new "file".txt"""
val css = """
    .button {
        color: $colour;
    }
""".trimIndent()
```

**A string is text**: a sequence of characters, where a character is one Unicode code point.
Every position counts characters, never bytes, so a string can be cut anywhere without
cutting a character in half:

```ww
val s = "naïve café"
s.size                   // 10
s[2]                     // 'ï': a char
s[6..]                   // "café": a slice (see "Positions and slices")
s.indexOf("é")           // 9, as s.indexOf('é')
s.upper()                // "NAÏVE CAFÉ": all letters, not only the ASCII ones
for c in s { ... }       // loops 10 times, c a char
```

A string is kept at the narrowest width its widest character needs: one byte a character
when all are below 256 (all of ASCII and Latin-1), two when all are below 65,536, four
otherwise, as Python keeps its strings. So `s[i]`, a slice and `size` go straight to
the place, whatever the text. The UTF-8 a file, the console or the text engine takes is made
when first asked for and kept.

**A char is one character**, what `s[i]` gives, written in single quotes: `'a'`, `'é'`,
`'😀'`, `'\n'`, `'\u{1F600}'`. Single quotes are for one character only; text takes double
quotes. A character outside the basic plane, such as an emoji, is one char. One made of
several code points (a letter followed by a combining accent, a flag) is several.

```ww
'c' + 'a' + 't'          // "cat": two chars added are a string
'a' + 1                  // 'b': a char and an int, a char
'z' - 'a'                // 25: two chars apart, an int
'é'.code                 // 233, the char's number; 233.char is the char again
'c' == "c"               // true: a char equals the string of it alone, and is the same map key
'x'.isLetter()   '7'.isDigit()   ' '.isWhitespace()   'a'.upper()   'f'.digitToInt(16)
```

A result that is not a character is an error, and so is comparing a char with a string known
when compiling to be of another length (`c == "ab"`). A char goes where a char is asked for:
`val c : char = 5` is an error. Where Kotlin takes a `Char` or a `String`, so does WinterWolf:
`s.split(',')`, `s.indexOf('x')`, `s.padStart(3, '0')`.

**`Bytes` is for data that is not text**: a fixed number of bytes, each a `byte`, a number
from 0 to 255, that can be changed in place.

```ww
val b = Bytes(16)                    // sixteen zeros
val c = Bytes([1, 2, 255])           // from a list; Bytes(b) copies
c[0] = 7                             // read and written by position: c[0] is a byte
c.size        c + b        c[1..<3]        c.toList()        c.fill(0)
"héllo".toBytes()                    // the text as UTF-8: 6 bytes
c.decodeToString()                   // and back
for byte in c { ... }
FilePath("photo.png").readBytes()        // files give and take bytes (see Files)
```

Two `Bytes` are `==` if they hold the same bytes. In a type it is written `Bytes`.

A `byte` is a kind of value of its own, so `x is byte` means something. Arithmetic on bytes
gives an int, as it never loses anything; an int is made a byte again with `toByte()`, an
error past 0 to 255, or `toByteWrapped()`, which keeps the low 8 bits. An int constant that
fits needs neither: `val b : byte = 200`, `c[0] = 7`.

```ww
c[0] = (c[0] + 1).toByte()           // c[0] + 1 is an int
c.int16(0)   c.uint32(4, bigEndian = true)   c.float32(8)       // 16- and 32-bit numbers in the bytes
c.putInt32(4, -5)   c.putUint16(0, 65535, bigEndian = true)     // and written
c.int64(0)   c.putFloat64(8, 2.5)                                 // 64-bit ones too
```

## Keywords as names

A keyword is only a keyword where it could be one. Where nothing but a name can come, it is
a name: after a dot, as a field, method, property or enum entry being declared, as the name
of an argument, and as a key in a map.

```ww
enum Key { if, else, in, class }
class Token(val class : string, var in : int = 0) {
  fun is(other : Token) : bool => this.class == other.class
}

Key.if        token.class        token.is(other)        Token(class = "word")        {in: 1}
```

On its own a keyword keeps its meaning, so inside the class above the field is written
`this.class`. `op`, `static`, `get`, `set`, `data`, `enum`, `interface`, `object`, `vararg`,
`as`, `private`, `internal` and `finally` are not keywords at all: each means
something only in the one place it belongs, and is an ordinary name everywhere else.

## Variables and types

Variables are declared with `val` (immutable) or `var` (mutable). A variable takes its type
from its first value, or from a type written after its name:

```ww
val name = "WinterWolf"           // a string
var total = 0                // an int
var ratio : Number = 1       // int or float
var owner : Person? = null   // "?" also allows null
var pet : Animal = Dog()     // a class type accepts its subclasses
var best : Score?            // no value yet: null until given one

total = "many"               // error: 'total' is an int; it cannot be given a string
total += 0.5                 // error: 'total' is an int; this makes it a float
```

A variable keeps its type for life. One that starts as `null`, or has no value yet, has its
type written, since there is nothing to take it from. `any` holds any value, and what it
holds is used through a cast (`x as Box`) or a test (`if (x is Box) { x.open() }`).

Types are checked when the program is compiled, and a program the checker finds a mistake
in does not run: each mistake is listed, as a compile error is. `ww check` lists them
without running anything. A cast is checked as the program runs, and a wrong one raises a
catchable `ClassCastException`.

Type names: `int`, `float`, `Number`, `string`, `char`, `byte`, `bool`, `List`, `Map`, `Set`,
`Range`, `Index`, `Function`, `Bytes`, `frozen List`, `frozen Map`, `frozen Set`, `any`, or the name
of a class, interface or enum (`Event.Click` for one declared inside another class). Without `?`, a typed variable must be initialized and can
never be null. A name that names no type is a compile error; Kotlin's `Int`, `String` and
`Boolean` are said as `int`, `string` and `bool`.

A class of the program's own may have a built-in type's name (`Range`, `Index`, `Values`,
`Bytes`): where it is in reach, the name means the program's class, in types as in calls, as
a file's own names come first. The built-in type is still there by its uses (`0..<3`, `^1`,
`map.values`) and by its full name, `ww.Range` (D184).

**Storage widths.** `int16`, `int32`, `uint16`, `uint32` and `float32` keep a number in less
room where it is kept: in a list (`List<int16>`, 2 bytes an item), in a value type's field
(`value Vertex(val x : int32, val y : int32)`, 8 bytes) and in an object's field. Read, one is
an `int` (a `float` for `float32`), and arithmetic is always on 64-bit ints and floats. Storing
a number that does not fit is an error (40000 into an `int16`, -1 into a `uint32`);
`toInt16Wrapped()`, `toUint16Wrapped()`, `toInt32Wrapped()` and `toUint32Wrapped()` keep the
low bits where that is meant. A `float32` keeps the nearest 32-bit float.

A `byte` goes where an `int` or a `Number` does, and is an int there: in a variable, a
parameter, a field, a result, a list of ints, an index, and `Math`'s functions. So a colour's
parts, which are bytes, add up as ints: `val total : int = color.red + color.green`.

A type can say more: what a list or map holds, and what a function takes and gives back.

```ww
val names : List<string> = []
var index : Map<string, List<int>> = {:}
fun forAll(action : (int) -> unit) { ... }         // unit: gives nothing back
var onChange : ((Settings) -> unit)? = null        // a function, or null
fun build(block : Grid.() -> unit) { ... }         // a function run on a Grid
```

These are checked when compiling: `names.add(1)` is an error. When the program runs, only the
outer type is checked: that `names` is a list, that `action` is a function.

**Union types.** `string | TextModel` takes either. It is used after `is` (or a `when`) says
which it is; without that, only what every one of its types has. A `when` over it covers each
type or has an `else`. `null` among them makes it nullable, and a union is what two values of
unrelated types have in common: `flag ? 1 : "one"` is an `int | string`. Nothing of a union is
kept when the program runs, so it is not tested as a whole with `is`.

```ww
fun length(source : string | TextModel) : int => when (source) {
  is string -> source.size
  is TextModel -> source.text.size
}
```

**Names for types.** `type` gives a type a name, another way of writing it and not a new
type; it may have type parameters, and may refer to itself inside another type:

```ww
type Grid = List<List<int>>
type Table<T> = Map<string, List<T>>
type Json = int | float | string | bool | List<Json> | Map<string, Json>
```

**Types with conditions.** `where` after a type's name gives it conditions its values must
meet (D192). They are written as a `with` block's would be, on the value: its members by
their names, the value itself `it`.

```ww
type Board = Grid<int> where width == 9 and height == 9
type Digit = int where it in 0..9
type Short<T> = List<T> where size <= 3
type SmallDigit = Digit where it < 5        // a Digit's condition, and its own

fun solve(board : Board) { ... }            // no check of its size needed in here
```

A value is held to them as it enters the type: given for a parameter, returned as a result,
given to a typed variable or field (`=`, `+=`, `++` and the field's first value alike), or cast
with `as`. One that does not meet them throws an IllegalArgumentException that says which:
`solve()'s board must be a Board (width == 9 and height == 9); it is a grid of 8 by 9`. `is`,
`as?` and `when` test them too, and null meets them (whether it may be one is the type's `?`).
Only the value is checked, when it enters: a Board whose grid is changed later is not checked
again, and the items of a `List<Digit>` are not checked one by one. Such a type is declared at
the top of a file.

A type's name, called, makes the class it names: `Board()` is a `Grid<int>`, and `Rows(2, 3)` of
`type Rows = Grid<int>` is `Grid<int>(2, 3)`. Where the call gives no argument by position, a
condition's `name == value` gives a parameter it leaves out, so `Board()` is
`Grid<int>(width = 9, height = 9)` and `Board(fill = 7)` fills it; what is made is held to the
conditions, as everything entering the type is. A type that names no class to make, such as
`List<string>`, is not called.

A `val` fixes the variable, not the object: a list held in a `val` can still be changed.

**Changeable and view collections.** A list, map or set may be changed through a name whose
type is written plainly, and only read through one written `view` (D193):

```ww
fun show(items : view List<Component>) { ... }     // reads: takes a List<Button> as well
fun fill(into : List<Component>) { ... }           // changes: takes only a list of exactly that type
fun addButton(into : List<accepts Button>)         // takes a list of Button or of any type above it
val made = [ok, cancel]                            // what you make is yours to change
```

`view` is written where it does something: on a parameter that only reads, so that a list of a
narrower type or a frozen one goes there too, and on a field or result that hands out a list
its class keeps changing. A local is written plainly. `view` reaches every collection inside:
in `view List<List<int>>` the inner lists may only be read too. The objects a view collection
holds are as they are: through `view List<Car>` a car may still be changed, but not taken out
of or put in the list. A value type's items are the list's own content, so in a loop over a
view list of values the item may only be read, as is the `it` of `forEach`. An object may be
named `view` as well (D195, see [classes](classes.md#objects-that-only-read-view)).
`toList()`, `toMap()` and `toSet()` make a copy that can be changed; no cast makes what may
only be read changeable. Standard-library functions that only read a collection they are
given take it `view`, so a frozen one or one of a narrower type goes there too. Through `accepts Button`, adding takes a Button and reading gives
`any?`. A view map or set goes where one of wider types is read; a changeable one only at its
own. A function declared on a plain receiver (`fun List<int>.push(x : int)`, the standard
library's `addFirst` and `parallelSort`) may change it, so it is called only through a name that
may change it; one that only reads is declared on a view receiver (`fun <T> view List<T>.second()
: T`).

**Is it open?** `is` and `as` check the type alone, and what they give may only be read
(D194): `x is List<int>` is true for any list of ints, a frozen one too, and `x as List<int>`
gives a name that reads it. A `*` stands for any type, null too: `x is Map<*, *>` is true for
any map, the `Map<string, any?>` that `Json.read` makes as well. Whether it can be changed is
asked apart:

```ww
if (x is List<int>) { println(x.size) }            // any list of ints; read it
if (x is open List<int>) { x.add(1) }              // one that can be changed through x
if (x is closed List<int>) { ... }                 // one that cannot: frozen, or x is a view
val items = x as open List<int>                    // to change it; a frozen one throws
if (x is open) { ... }                             // anything that can be changed through x
if (x is frozen) { ... }                           // what nobody may change (D196)
```

`x is open` is true of a list, map, set or `Bytes` that is not frozen, reached through a name
that may change it, and of an object whose class has a `var` field or a setter, private ones
too. `x is closed` is true of everything else but null: a frozen collection, one reached
through a `view` name, strings, numbers, booleans, chars, ranges, functions, and objects
whose fields are all `val`. Both are false for null. Through a `view` name a collection is
never open, which the compiler knows: `as open` on one is an error, and on a frozen one
throws a ClassCastException when the program runs (`as? open` gives null). `closed` is
written after `is` alone, and `open` after `is` and `as`; `view` is never written there.

**Frozen collections.** `frozen()` makes a copy nobody may change, the lists, maps and sets
inside it frozen too. Its type is written with the word `frozen` (D196), as `view` is:

```ww
val days : frozen List<string> = ["Mon", "Tue"].frozen()
val grid : frozen List<List<int>> = [[1, 2], [3]].frozen()   // its lists frozen too
fun count(xs : view List<string>) : int => xs.size
count(days)                                         // a frozen one goes where a view one is read
if (x is frozen) { ... }                            // a list, map, set or Bytes nobody may change
if (x is frozen Map<string, int>) { ... }           // that, and of the type
```

Three words say how a collection may change: written plainly (or `open` after `is` and
`as`), through this name; `view`, not through this name, though its owner may; `frozen`, by
nobody, ever. So a `frozen List` goes wherever a `view List` is asked for, never where one to
change is; it is a map key where what it holds can be, and is sent to a worker with no copy.
Changing one is an error, at compile time where the type says so and otherwise when the
program runs. `x as frozen List<int>` checks that it is one, and throws where it is not; only
`frozen()` makes one. `frozen` is written before `List`, `Map` or `Set`, and only in a type:
`.frozen()` and a name `frozen` mean what they did.

A list nothing else holds is frozen where it is, with nothing copied: one just made
(`[1, 2].frozen()`, `xs.map { it * 2 }.frozen()`), or a function's local variable given a list
just made, then only added to, changed and read (`v.add(x)`, `v[i] = x`, `v.sort()`, `v.size`,
`for (x in v)`), with `v.frozen()` the last use of it. Passing `v` to anything, keeping it,
capturing it in a lambda that may run later, or using it after `frozen()` makes it a copy, as
any other `frozen()` is; what the program sees is the same either way. `ww check --explain-frozen
<file>` says of each `frozen()` on a list which it is, and for a copy, why.

Maps and sets are frozen where they are the same way: one just made (`{"a": 1}.frozen()`,
`xs.toSet().frozen()`, `xs.associateBy { it.id }.frozen()`), or a local variable given one just made,
then only added to, changed and read (`m[k] = v`, `m[k, default = 0]++`, `m.getOrPut(k) { v }`,
`m.remove(k)`, `s.add(x)`, `x in s`, `for (e in m)`), with `frozen()` the last use. A map's `keys`,
`values` and `entries` are views of the map that live on, so using one makes the `frozen()` a copy.

```ww
fun squares(n : int) : frozen List<int> {
  val out : List<int> = []
  for (i in 0..<n) { out.add(i * i) }
  return out.frozen()                               // frozen where it is: nothing copied
}
```

### Constants

`const` declares a value known when the program is compiled, written into each place that
reads it, so reading it costs nothing:

```ww
const cols = 40
const rows = cols * 2              // other constants, and arithmetic on them
const title = "Grid $rows x $cols" // text joined from them
object Limits { const most = rows + 1 }
class Board { static const cells = rows * cols }
```

Its value is worked out from literals (numbers, text, `true` and `false`) and other
constants, with arithmetic, joining and comparisons on them, exactly as the program would
work them out when running: an int that does not fit is an error, `/` on two ints drops the fraction. Anything
else is a compile error saying what is not constant (`'limit' is not a constant`, `a call is
made when the program runs`). A constant may name one declared further down, but not
itself. It may be declared anywhere a `val` may: at the top level, in an object, in a class,
an interface, an enum, a data or a value class (one value for the type, read as `Board.cells`
or by its bare name inside), in a class's static code, and in a function's block or a lambda,
where it is that block's. Kotlin's `const val` is written `const` alone, and the error says so.

An expression made only of literals and constants is worked out when compiling too, wherever
it is (`rows * 2 + 1`); one that would fail, such as a division by zero, is left to fail when
the program runs. So is a `val` whose value is constant and the same for every read: one at
the top level, in an object, in static code or in a function (`val margin = 8`). A `val` of
each object is not, since a subclass may give it another value; and a read that an access
word refuses is still refused. `Math.pi` and `Math.e` are constants.
