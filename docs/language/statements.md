# Statements and control flow

## Statements and expressions

Statements end at the end of the line; `;` separates statements on one line. A line break
inside `( )` or `[ ]` is ignored, and a line may continue with any operator except `-`, `(`
or `[`, which start a new statement. Comments are `// ...` and `/* ... */`.

Only `null` and `false` are falsy. Logical and/or are the words `and` and `or`; they stop as
soon as the answer is known and give back one of their operands (`name or "unknown"`).
`!x` is logical not, and `cond ? a : b` is the conditional expression.

Operators, from the ones that bind tightest:

| Operators | |
| --- | --- |
| `f()` `a[i]` `a.b` `a?.b` `a!!` | after their operand |
| `-x` `!x` `~x` | before their operand; `~` flips every bit of an int |
| `as` `as?` | `value as Type` |
| `*` `/` `%` | |
| `+` `-` | |
| `<<` `>>` | shift the bits of an int left or right |
| `&` | bitwise and |
| `^` | bitwise exclusive or |
| `\|` | bitwise or |
| `..` `..<` | ranges: `a..b` includes `b`; `a..<b` stops before it (Kotlin's `a until b` is an error that says so) |
| `?:` | `a ?: b` is `a`, or `b` when `a` is null |
| `<` `<=` `>` `>=` `is` `!is` `in` `!in` | |
| `==` `!=` `===` `!==` | equal in value; `===` is "the very same object" |
| `and` | |
| `or` | |
| `? :` | |
| `=` `+=` `-=` `*=` `/=` `%=` `<<=` `>>=` `&=` `\|=` `^=` `.=` | assignment |

`x .= f(...)` is `x = x.f(...)`: a method that gives a new value, put back where the old one
was. The place is written once and worked out once, so a long one is not written twice:

```ww
name .= trim()
p.tags[i] .= trim().upper()
grid .= appendRows(2)        // a grid's new rows are a new grid
```

What the call gives must fit the place: `word .= size` on a string is an error, as `word =
word.size` would be.

The bit operators work on ints. They bind more tightly than comparisons, so `flags & mask != 0`
tests the masked bits, with no parentheses needed. `>>` keeps the sign of a negative number,
and shifting by a negative amount is an error.

`++` and `--` add or subtract one from a variable, a field or an element:

```ww
count++
this.total--
items[i]++
```

They are statements, not expressions: each stands on its own and has no value, so
`val n = count++` and `list[i++]` are compile errors, and there is no `++count`. Change the
target on one line and use it on the next. The operator goes on the same line as its target.

`is` tests what a value is, against a class or one of the built-in type names, and `in` asks
a list, string, set or range whether it holds a value, and a map whether it holds an entry:

```ww
shape is Circle       shape !is Circle      // Circle or a subclass of it
x is int              x is string           // also float, Number, bool, List, Map, Set, Range, Function
x is Shape?                                 // a Shape, or null
3 in [1, 2, 3]        "ell" in "hello"      n !in 1..10
"key" in settings.keys        ("key" to 1) in settings       // a key, or a whole entry
```

`a in b` calls `b.contains(a)`, so a class joins in by having a `contains` method. `as`
insists that a value has a type and gives the value back; `as?` gives `null` when it does not:

```ww
val circle = shape as Circle                // runtime error unless shape is a Circle
val radius = (shape as? Circle)?.radius ?: 0
```

**Positions and slices.** A position counts from 0; `^k` counts from the end, `^1` being the
last item. A range of positions takes a slice, a new list (or string, or bytes) of those
items; either end may be left out, or both for a copy of the whole:

```ww
items[0]          items[^1]          items[^2]        // the first, the last, the one before it
items[1..<3]      items[2..]         items[..^2]      // 1 and 2; from 2 on; all but the last
text[^3..]        items[..]                          // a string's last three characters; a copy of all
val last = ^1                                        // a position is a value, of type Index
```

A position or a slice outside what is there is an error: `-1` is not a way to say "from the
end" (`items[-1]` with a literal is a compile error naming `items[^1]`). `getOrNull(i)` gives
`null` instead, and `take(n)` and `drop(n)` take as many as there are.

Three operators deal with `null`:

```ww
user?.name                  // the name, or null when user is null
user?.rename("Sam")         // not called, and its arguments not worked out, when user is null
user?.address?.city         // each step that may be null needs its own ?.
user?.visits += 1           // assignments are skipped the same way
title ?: "Untitled"         // title, unless it is null
user!!.name                 // insists: a runtime error if user is null
```

`?:` only looks for `null`: `0 ?: 1` is `0` and `"" ?: "x"` is `""`, where `or` would move on
to the right-hand side for `false` as well.

`return`, `throw`, `break` and `continue` can be written where a value is expected, which with
`?:` gives the usual way to stop when something is missing:

```ww
val user = find(id) ?: return           // leave the function
val port = config["port"] ?: throw IllegalStateException("no port configured")
for line in lines {
  val entry = parse(line) ?: continue   // on to the next line
  ...
}
```

## Control flow

```ww
if n < 0 { ... } else if n == 0 { ... } else { ... }
while i < 10 { i += 1 }
for x in [1, 2, 3] { ... }      // also strings (characters), sets, ranges, maps (entries)
for i in 1..10 { ... }          // 1 to 10: a range includes its end
for i in 0..<10 { ... }         // 0 to 9;  range(10, 0, -2) steps
break    continue
```

`when` picks one branch out of several. With a subject, a branch lists the values it takes,
or tests the subject with `is` or `in`; without one, each branch is a condition:

```ww
when (key) {                              // the parentheses are optional, as for if
  "q", "x" -> quit()                      // either value
  in "0123456789" -> digit(key)           // also !in
  is Shortcut -> key.run()                // also !is
  else -> println("unknown key")
}

val size = when {
  n == 0 -> "none"
  n < 10 -> "a few"
  else -> "many"
}
```

Values are compared with `==`. A `when` has a value, that of the branch taken, so it can be
assigned, returned or used inside a larger expression; with no `else` and no branch taken the
value is `null`. A branch is one statement, or after the arrow a `{ }` block with variables of
its own, whose last expression is the branch's value. `when (val n = text.size) { ... }`
gives the subject a name for the branches to use.

`is`, `!is`, `in` and `!in` are the operators that cannot begin a continuation line: at the
start of a line they open a new branch.

`if` and `try` have a value too, that of the block that ran, which is the block's last
expression. The braces stay:

```ww
val width = if wide { 200 } else { 100 }
val port = try { int(text) } catch (e) { 8080 }
val label = if count == 0 {
  "nothing"
} else {
  val rest = count - 1
  "one and $rest more"
}
```

An `if` with no `else` gives `null` when its condition is false. A `finally` block still
runs, and does not change the value.

More about loops:

```ww
for i in 10 downTo 1 { ... }             // counting down, 1 included
for i in 0..100 step 10 { ... }          // every tenth; also after ..< and downTo
do { line = read() } while line != null  // the block runs before the first test

rows@ for row in grid {                  // a name for the loop
  for cell in row {
    if cell == null { continue@rows }    // on to the next row
    if cell == wanted { break@rows }     // out of both loops
  }
}

for (key, value) in scores { ... }       // the parts of each item: a map's entries, a data class
for cell in tiles { ... }                // a Grid's cells, row by row
for (x, y) in tiles.indices { ... }      // each column and row; (x, y, cell) the cell too
for (x, y, item) in rows.indices2D { ... }   // a list of lists, its rows of any length
```

A loop over a grid's cells, its `indices` or a list of lists' `indices2D` is one loop: `continue`
goes on to the next cell and `break` leaves. Where the type is known it is made the pair of
counted loops it stands for, with nothing made for a cell.
