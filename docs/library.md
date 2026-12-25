# Standard library

The names are Kotlin's where Kotlin has one, so that code ported from it reads the same, with
one name for each thing: where WinterWolf keeps a name of its own (`upper`, `lower`, `join`, `size`,
`toFloat`), Kotlin's other one (`uppercase`, `joinToString`, `length`, `toDouble`) and WinterWolf's
old ones (`push`, `pop`, `each`, `has`, `len`, `str`) are compile errors saying what to write. Part
of the library is built into the runtime and the rest is written in WinterWolf itself
(`src/std/*.ww`), mostly as extension functions, and carried inside `ww.exe`.
`examples\words.ww` puts a good part of it to work on a piece of text.

**Functions:** `print(...)` (no line end; `end = "\n"` for one), `println(...)` (with one), both sent on at
once (`flush = false` leaves it to go with what follows), `write(...)` (no spaces, not sent at once), `input(prompt?)`,
`Range(end)` / `Range(start, end, step?)`,
`assert(cond, message?)` or `assert(cond) { message }`, `clock()`, `exit(code?)`, `hash(a, b, ...)`,
`Bytes(size | list)`, `with(object, lambda)`, `repeat(times) { index -> }`, `flush()`

**The program:** `Program.arguments` is what it was started with, after its file's name
(`["--fast", "in.txt"]` for `ww bank.ww --fast in.txt`), each as it was given: on Windows any characters, on Linux and macOS bytes that are not UTF-8 kept as a file name keeps them. `Program.name` is its name: its
file's, without `.ww` (`"bank"`), unless the program sets it (`Program.name = "Bank"` at
the start). `args()` is now `Program.arguments` (D184). `Program.environment["LOCALAPPDATA"]`
is an environment variable's value, or null where it is not set (on Windows, whatever the
case of its name, as the system has it); `Program.processId` is its own process id and
`System.hostName` the computer's name. In a sandbox there are no variables, the id is 1 and
the computer is called `sandbox`.
`Program.output` and `Program.errors` are its output and errors as Writers, and `Program.input` its
standard input as a Reader, read as bytes come (`read(count)`) or a line at a time; it reads ahead,
so a program reads its input by it or by `input()`, not both. In a sandbox it is at its end.

**The machine:** `System` says what belongs to the machine rather than the program:
`System.os` (`OperatingSystem.windows`, `linux` or `macos`), `System.architecture`
(`Architecture.x64` or `arm64`), `System.hostName`, `System.processors` (as
`availableProcessors()`) and `System.lineSeparator` (`"\r\n"` on Windows). `os` and
`architecture` are enums, so a `when` over them needs no `else`. A sandbox answers for its own machine: its paths'
system, x64, its host name and its cores.

**Each thread's own:** `ThreadLocal<T> { initial }` holds a value for each thread, made by
`initial` the first time a thread asks: `get()`, `set(value)`, `remove()`. A value goes with its
thread. In a parallel section `get()` gives the value of the thread that started it, and `set` is
an `IllegalStateException`.

**Checks:** `require(condition) { message }`, `check(condition) { message }`,
`requireNotNull(value)`, `checkNotNull(value)` and `error(message)` throw an
`IllegalArgumentException` (`require`, `requireNotNull`) or an `IllegalStateException`. The
message is a lambda, so it is only worked out when the check fails, and may be left out.

**Math:** `pi`, `e`, `sqrt`, `abs`, `floor`, `ceil`, `round`, `trunc`, `sign`, `min`, `max`,
`pow`, `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `atan2(y, x)`, `hypot(x, y)`, `log`,
`log10`, `log2`, `exp`, `random()`, `randomInt(lo, hi)`, `seed(n)`

## Numbers

| | |
| --- | --- |
| `n.coerceIn(low, high)`, `n.coerceIn(range)` | `n` if it lies between the two, else the nearer one |
| `n.coerceAtLeast(low)`, `n.coerceAtMost(high)` | the same with one bound |
| `x.roundToInt()` | the nearest whole number; a half goes up |
| `x.toInt()`, `n.toFloat()` | drop what is after the point; make a fraction of a whole number |
| `n.absoluteValue`, `n.sign` | read without brackets |
| `n.pow(e)`, `n.mod(d)` | `mod` is never negative for a positive divisor: `(-1).mod(5)` is 4 |
| `n.toString()`, `n.toString(16)`, `n.char` | as text, in another base (a float too: `255.5.toString(2)` is `11111111.1`); the character numbered `n` |
| `x.toFixed(2)`, `x.toPrecision(4)`, `x.toExponential(3)`, `x.toString(javaScript = true)` | in so many places, significant digits, or places in exponent form, rounded from the exact value with a tie away from zero (`2.345.toFixed(2)` is `2.35`, `1.005.toFixed(2)` `1.00`, as the floats are a little over and under); as JavaScript writes a number (`100`, `1e-7`, `NaN`) |
| `n.toByte()`, `n.toByteWrapped()` | as a byte: an error past 0 to 255, or the low 8 bits |
| `n.toUnsignedString(radix?)`, `a.compareUnsigned(b)`, `a.divideUnsigned(b)`, `a.remainderUnsigned(b)`, `s.parseUnsigned(radix?)` | an int's 64 bits as unsigned; `a >>> n` shifts zeros in |
| `n.toInt32Wrapped()`, `n.rotateLeft32(k)`, `n.rotateRight32(k)` | for 32-bit work ported from Kotlin: the low 32 bits as a signed number, and their rotations |
| `x.isNaN()`, `x.isInfinite()`, `x.isFinite()` | |
| `compareValues(a, b)`, `maxOf(a, b, ...)`, `minOf(a, b, ...)` | order numbers, strings, or objects by their own `compareTo`; `null` comes first |

WinterWolf has one type for whole numbers (64 bits) and one for fractions, so Kotlin's `toLong`,
`roundToLong` and `toDouble` are errors naming `toInt`, `roundToInt` and `toFloat`. Their limits
are `int.maxValue` (9223372036854775807), `int.minValue`, `float.maxValue`, `float.minValue`
(the most negative), `float.minPositive` (the smallest above 0, Kotlin's `Double.MIN_VALUE`),
`float.nan`, `float.positiveInfinity` and `float.negativeInfinity`, constants written in
place. Kotlin's `Int.MAX_VALUE` and the like are errors saying which of these to write.

An int sum, difference, product or quotient that does not fit in an int is an error, which
says so, rather than an answer wrapped round: `int.maxValue + 1` fails. `a &+ b`, `a &- b`
and `a &* b` wrap round where that is meant, as a hash does: `h = (31 &* h &+ c.code).toInt32Wrapped()`.
`hash(a, b, ...)` gives the hash of several values together, wrapping inside, so a class's
`hashCode` needs no loop of its own: `fun hashCode() : int => hash(x, y)`. It uses a class's
own `hashCode` for an object of one.

### Several numbers at once: Float4 and Float2

`Float4` is four float32s and `Float2` two floats, each a value whose operations do all of them at
once. They are for loops that have the same to do for many numbers.

```
val step = Float4.all(0.25)
for (i in 0..<xs.size / 4) {
  val at = Float4.read(xs, i * 4) + Float4.read(speeds, i * 4) * step
  at.above(edge).pick(edge, at).write(xs, i * 4)      // no further than the edge
}
```

| | |
| --- | --- |
| `Float4(1.0, 2.0, 3.0, 4.0)`, `Float4.of(1, 2, 3, 4)`, `Float4.all(0.5)`, `Float4.zero`, `Float4.one` | make one; `of` and `all` take ints too |
| `Float4.read(list, i)`, `v.write(list, i)` | the list's items from `i` on; past its end an error, with nothing written |
| `a + b`, `a - b`, `a * b`, `a / b`, `-a`, `a.abs()`, `a.sqrt()`, `Float4.min(a, b)`, `Float4.max(a, b)` | each with each; a plain number on either side counts for all |
| `v.x`, `v.y`, `v.z`, `v.w`, `v.sum()` | one of them; all added up |
| `a.below(b)`, `a.atMost(b)`, `a.above(b)`, `a.atLeast(b)`, `a.same(b)` | a `Mask4`, an answer for each |
| `m.pick(yes, no)`, `m.all`, `m.any`, `m.both(n)`, `m.either(n)`, `m.turned()` | each number from one of two by the answers; what the answers say together |
| `a.low(b)`, `a.high(b)`, `a.firsts(b)`, `a.lasts(b)` | turn rows into columns: of four rows, `a.low(b).firsts(c.low(d))` is every `x` |

`Float2` has the same, with `x` and `y`, a `List<float>` to read and write and a `Mask2`; of the
last row it has `firsts` and `lasts`. A `Float4`'s numbers are rounded to float32s after each
operation, as a `List<float32>`'s are, so a loop gives what it would give one number at a time.

## Strings

`size`, `lastIndex`, `indices` and `code` are read without brackets. Each
character is a `char`: what `s[i]`, `first()`, `get(i)` and a `for` give, and what the lambdas
of `filter { }`, `map { }` and the rest are passed.

| | |
| --- | --- |
| Parts | slices, `s[2..<5]`, `s[2..]`, `s[^3..]`; `take(n)`, `takeLast(n)`, `drop(n)`, `dropLast(n)`, `takeWhile { }`, `dropWhile { }`, `substringBefore(d)`, `substringAfter(d)`, `substringBeforeLast(d)`, `substringAfterLast(d)`, `removePrefix(p)`, `removeSuffix(s)`, `removeSurrounding(p, s?)`, `chunked(n)`, `lines()`, `split(sep?)` |
| Finding | `contains(s)`, `startsWith(s)`, `endsWith(s)`, `indexOf(s, startIndex?)`, `lastIndexOf(s)`, `indexOfFirst { }`, `indexOfLast { }`, `equals(s)`, `compareTo(s)`; all of these but the two with lambdas take `ignoreCase = true` |
| Changing | `upper()`, `lower()`, `trim()`, `trimStart()`, `trimEnd()` (each also with characters, `trim('x')`, or a test, `trimEnd { it == '/' }`), `trimIndent()`, `trimMargin()`, `replace(old, new, ignoreCase?)`, `replaceFirst(old, new)`, `replaceFirstChar { }`, `padStart(n, char?)`, `padEnd(n, char?)`, `repeat(n)`, `reversed()` |
| Asking | `isEmpty()`, `isNotEmpty()`, `isBlank()`, `isNotBlank()`, `isNullOrEmpty()`, `isNullOrBlank()`, `ifEmpty { }`, `ifBlank { }`, `orEmpty()` |
| Characters | `first()`, `last()`, `firstOrNull()`, `lastOrNull()`, `get(i)`, `getOrNull(i)`, `forEach { }`, `map { }`, `filter { }`, `any { }`, `all { }`, `none { }`, `count { }`, `toList()`; a string's `isAlpha()`, `isDigit()`, `isAlnum()`, `isSpace()` ask it of every character, and `isUpper()`, `isLower()` of every letter that has a case, as Python's do (`"A1".isUpper()` is true) |
| A char | `code`, `isLetter()`, `isDigit()`, `isLetterOrDigit()`, `isWhitespace()`, `isUpperCase()`, `isLowerCase()`, `upper()`, `lower()`, `digitToInt(radix?)`, `digitToIntOrNull(radix?)` |
| Converting | `toInt(radix?)`, `toIntOrNull(radix?)`, `toFloat()`, `toFloatOrNull()`, `toBoolean()`, `toBytes()`, `format(...)` |
| UTF-16 | `utf16Size`, `utf16UnitAt(p)`, `utf16Slice(from, to?)`, `utf16Position(i)`, `indexAtUtf16(p)`, `utf16Join(s)`, `stringFromUtf16(units)`: places counted as JavaScript, Java and Windows count them, a character past U+FFFF two units; a pair cut in two keeps its half alone (`charKeepingSurrogate`, a character past Unicode, 0x110000 and up, so no real character is taken for one), and `utf16Join` makes two such halves one again. At once for text with nothing past U+FFFF |

`get`, `s[i]` and a slice are errors for a position outside the string; `s[^1]` is the last
character. `toInt()` is an error for text that is not a number, and `toIntOrNull()` gives
`null`.

`format` fills a pattern in, with the items of Kotlin's `String.format`:

```ww
"%d items at %.2f each".format(3, 1.5)     // 3 items at 1.50 each
"%5d|%-5d|%05d".format(42, 42, 42)         //    42|42   |00042
"%,d bytes, %x, %s".format(1234567, 255, [1, 2])   // 1,234,567 bytes, ff, [1, 2]
```

`%d` whole number, `%x %X %o` in another base, `%f %e %g` fraction, `%s` anything as `print`
shows it, `%c` character, `%b` true or false, `%%` a percent sign, `%n` a line end. Between
the `%` and the letter may come `-` (left-justify), `0` (pad with zeros), `+`, `,` (thousands
separators), a width, `.` and a precision, and in front of those `2$` to pick a value by its
position.

**`StringBuilder`** puts a long text together a piece at a time, which `+=` on a string does
slowly because each one copies the string:

```ww
val out = StringBuilder()
for row in rows { out.append(row.name).append(": ").appendLine(row.total) }
println(out.toString())

val line = buildString { append("x = "); append(x) }    // the same in one expression
```

`append`, `appendLine`, `insert(i, x)`, `deleteAt(i)`, `deleteRange(from, to)`, `setLength(n)`,
`reverse()`, `clear()`, `size`, `sb[i]`, `sb[2..<5]`, `isEmpty()`, `toString()`.

## Regular expressions

`Regex` is Kotlin's, over patterns in Java's syntax with Java's meaning (M8): what a Kotlin
program writes runs the same, and gives the same matches.

```ww
val date = Regex("(?<year>\\d{4})-(\\d\\d)-(\\d\\d)")
val m = date.find("due 2026-11-06, paid") ?: return
println(m.value, m.range, m.groups["year"]?.value)        // 2026-11-06 4..13 2026
val (year, month, day) = m.destructured
"a1b22c333".split(Regex("\\d+"))                          // [a, b, c, ]
"John Smith".replace(Regex("(\\w+) (\\w+)"), "\$2, \$1")    // Smith, John
Regex("\\d+").replace("a1b22") { "<${it.value.size}>" }   // a<1>b<2>
for (word in Regex("\\w+").findAll(text)) { println(word.value) }
```

| | |
| --- | --- |
| Making one | `Regex(pattern)`, `Regex(pattern, RegexOption.ignoreCase)` or a set of options, `"\\d+".toRegex()`, `Regex.fromLiteral(text)`, `Regex.escape(text)`, `Regex.escapeReplacement(text)` |
| Options | `ignoreCase` (every letter, as Kotlin's; an inline `(?i)` is ASCII alone, as in Java, unless `(?iu)`), `multiline`, `dotMatchesAll`, `comments`, `literal`, `unixLines` |
| Asking | `matches(s)`, `matchesAt(s, i)`, `containsMatchIn(s)`, `find(s, from?)`, `findAll(s, from?)` (a sequence), `matchEntire(s)`, `matchAt(s, i)` |
| Changing | `replace(s, replacement)` with `$1`, `${name}` and `\$`; `replace(s) { match -> text }`; `replaceFirst(s, replacement)`; `split(s, limit?)` (empty pieces kept, as Kotlin's), `splitToSequence` |
| A match | `value`, `range`, `groupValues`, `groups[1]` and `groups["name"]` (a `MatchGroup` with `value` and `range`, or null for a group that took no part), `destructured`, `next()` |
| On a string | `s.matches(re)`, `s.contains(re)`, `s.replace(re, ...)`, `s.replaceFirst(re, ...)`, `s.split(re)` |

The patterns have Java's classes (`[a-z&&[^aeiou]]`, `\d`, `\w`, `\s`, `\p{Lu}`,
`\p{IsAlphabetic}`, POSIX `\p{Punct}`), groups (capturing, `(?:...)`, named), alternation,
greedy, lazy and possessive repeats, anchors (`^ $ \b \A \z \Z \G`), look-ahead and
look-behind, atomic groups, back references, inline options and `\Q...\E`. Positions are in
characters, so an emoji is one. `\d`, `\w`, `\s` and `\b` are ASCII, as in Java; `\p{L}` and
the other Unicode classes go by the system's tables, as `char.isLetter()` does, until the text
engine has Unicode data of its own. Not yet: scripts and blocks (`\p{IsLatin}`,
`\p{InGreek}`), `\X` and `RegexOption.canonEq`, which need that data. A pattern that is no
pattern is a `PatternSyntaxException` (an `IllegalArgumentException`) with Java's message.

The engine is C++ (`src/regex.cpp`): a pattern is compiled once into a small program, run by
backtracking on a stack of its own, so a long text cannot overflow the C++ stack. Where the
outcome from a branch point at a position cannot depend on anything else, a failure there is
remembered, so patterns such as `(a+)+$` that take exponential time in a simple engine answer
at once, as Java's do. `tests/regex_java.ww` checks 162 patterns against what Java 23
answers.

## Lists

`size`, `lastIndex` and `indices` are read without brackets. A list may be changed through a name
written `List<T>`, and only read through one written `view List<T>` (see "Changeable and view
collections").

| | |
| --- | --- |
| Making | `[1, 2]`, `listOf(...)`, `emptyList()`, `listOfNotNull(...)`, `List(n) { index -> }`, `buildList { add(1) }` |
| Adding and removing | `add(x)`, `add(i, x)`, `addAll(items)`, `addFirst(x)`, `remove(x)`, `removeAt(i)`, `removeFirst()`, `removeLast()`, `removeFirstOrNull()`, `removeLastOrNull()`, `removeAll { }`, `removeAll(items)`, `retainAll(...)`, `clear()`, `set(i, x)`, `fill(x)` |
| Reading | `get(i)`, `getOrNull(i)`, `getOrElse(i) { }`, `first()`, `last()`, `firstOrNull()`, `lastOrNull()`, `single()`, `singleOrNull()`, each of those six also with a condition (`first { it > 2 }`), `find { }`, `findLast { }`, `contains(x)`, `containsAll(items)`, `indexOf(x)`, `lastIndexOf(x)`, `indexOfFirst { }`, `indexOfLast { }` |
| Asking | `isEmpty()`, `isNotEmpty()`, `isNullOrEmpty()`, `any { }`, `all { }`, `none { }`, `count { }`, `ifEmpty { }` |
| Going through | `forEach { }`, `forEachIndexed { index, item -> }`, `onEach { }`, `withIndex()` |
| Another list | `map { }`, `mapIndexed { }`, `mapNotNull { }`, `flatMap { }`, `flatten()`, `filter { }`, `filterNot { }`, `filterNotNull()`, `filterIndexed { }`, `partition { }`, `take(n)`, `takeLast(n)`, `drop(n)`, `dropLast(n)`, `takeWhile { }`, `dropWhile { }`, slices (`xs[1..<3]`, `xs[2..]`, `xs[^2..]`), `chunked(n)`, `windowed(n, step?)`, `zip(other)`, `zipWithNext()`, `distinct()`, `distinctBy { }`, `plus(x)`, `minus(x)`, `reversed()`, `toList()`, `frozen()` |
| Order | `sorted()`, `sortedDescending()`, `sortedBy { }`, `sortedByDescending { }`, `sortedWith(comparator)` give a new list; `sort(comparator?)`, `sortBy { }`, `sortByDescending { }`, `sortByKeys(keys)`, `sortWith(comparator)`, `sortDescending()`, `reverse()`, `shuffle()` change the list; `shuffled()`, `random()` |
| A value | `sum()`, `sumOf { }`, `average()`, `max()`, `min()`, `maxOrNull()`, `minOrNull()`, `maxOf { }`, `minOf { }`, `maxBy { }`, `minBy { }`, `maxByOrNull { }`, `minByOrNull { }`, `fold(initial) { acc, item -> }`, `reduce { acc, item -> }`, `join(separator?, prefix?, postfix?, limit?, truncated?) { }` |
| A map or set | `associate { key to value }`, `associateBy { }`, `associateWith { }`, `groupBy { }`, `toMap()` (of pairs), `toSet()` |

**`+` on a collection** makes a new one, as in Kotlin: `xs + x` is the list with `x` added,
`xs + ys` with the items of `ys` (a list, a set or a range), and the same for a set; `map + (k to v)`
is the map with that entry, and `map + other` with the other's entries, which win. Which `+`
means goes by the left one's item type, so a `List<List<int>>` + `[2, 3]` adds the list as one
item. A collection on the left comes before text: `["a"] + "b"` is `["a", "b"]`, while
`"b" + ["a"]` is the text `b["a"]`. `var xs = [1]; xs += 2` makes the new list and keeps it.

`get`, `set`, `xs[i]` and a slice are errors for a position outside the list, and `getOrNull`
gives `null` for one; `xs[^1]` is the last item. `first()` and `max()` are errors on an empty list where `firstOrNull()` and
`maxOrNull()` give `null`. `sort` is stable.

A **comparator** is a function of two values that gives a negative number, zero or a positive
one. `compareBy({ it.size }, { it.name })` orders by the first selector and then the second,
`compareByDescending { }`, `naturalOrder()` and `reverseOrder()` make others, and a comparator
has `thenBy { }`, `thenByDescending { }`, `then(other)` and `reversed()`.

## Maps

`size`, `keys`, `values` and `entries` are read without brackets. Each shows the map as it is,
live, and cannot be changed through. `keys` and `entries` are sets; `values` is a `Values<V>`,
the values in the order of their keys, which may repeat and have no positions: `for`, `size`,
`contains`, `sum`, `filter`, `sortedBy` and the like work on it, and `toList()` gives a list of
them as they are, to index or to keep.
A `for` over a map gives its entries, each a `MapEntry` with a `key` and a `value`, which can be
taken apart: `for (name, age) in ages { ... }`. Entries, `Pair`, `Triple` and `IndexedValue`
are values, equal by what they hold.

| | |
| --- | --- |
| Making | `{"a": 1}`, `{:}`, `mapOf("a" to 1, ...)`, `emptyMap()`, `buildMap { put(k, v) }` |
| Reading | `map[key]`, `get(key, default?)`, `getValue(key)` (an error if it is not there), `getOrDefault(key, d)`, `getOrElse(key) { }`, `keys.contains(key)`, `key in map.keys`, `values.contains(v)`, `(key to value) in map` |
| Writing | `map[key] = v`, `put(key, v)` and `remove(key)` (both give what was there before), `set(key, v)`, `putAll(map or pairs)`, `getOrPut(key) { }`, `update(key, start) { old -> new }` (a missing key starts from `start`; gives the new value), `clear()` |
| Asking | `isEmpty()`, `isNotEmpty()`, `isNullOrEmpty()`, `any { }`, `all { }`, `none { }`, `count { }` |
| Going through | `forEach { entry -> }`, `forEach { (key, value) -> }`, `forEach { key, value -> }` |
| A list | `map { }`, `mapNotNull { }`, `flatMap { }`, `toList()` (of pairs) |
| Another map | `filter { }`, `filterNot { }`, `filterKeys { }`, `filterValues { }`, `mapValues { }`, `mapKeys { }`, `plus(pair or map)`, `minus(key)`, `toMap()`, `frozen()` |

Maps keep the order their keys were first added in; a missing key reads as `null`.

**What may be a key.** A value that cannot change. Two keys are the same key when they are
`==`: a number, a string, a char or a boolean by its value (`1` and `1.0` are one key, as are
`'c'` and `"c"`); a range, a value, a data object and a frozen list, map or set by what it
holds, so that an equal one finds the entry (a list that can change finds a frozen one); an
object whose class has its own `==` and `hashCode` by those; any other object as itself.

```ww
data Cell(val row : int, val column : int)
val colours = {:}
colours[Cell(1, 2)] = "red"
colours[Cell(1, 2)]                  // "red": an equal Cell is the same key
colours[1 to "header"] = "grey"      // a Pair is a value
colours[[1, 2].frozen()] = "a list"  // colours[[1, 2]] finds it
```

A list, map, set or `Bytes` that can change is not a key, nor an object whose `==` reads
something that can: a data class with a `var`, or a class whose `==` or `hashCode` reads a
`var` field (followed into the methods and getters it calls). The checker says so where it
can tell, and the program when it runs otherwise. A class with its own `==` has its own
`hashCode` too, and the other way round.

A map or a set keeps each key's hash, as Python's dict and Java's `HashMap` do: a key's
`hashCode` runs once as it goes in and once for each lookup, never as the map grows, and `==`
runs only on keys of the same hash.

## Sets and decks

A **`Set`** holds each value once, in the order the values were first added, and tells values
apart as a map tells keys apart.

```ww
val seen = Set<int>()                // or setOf(1, 2, 3), setOf(), items.toSet()
if (seen.add(id)) { ... }            // add gives true if it was not there before
id in seen        seen.remove(id)        seen.size
a + b        a - b        a.union(b)        a.intersect(b)        a.subtract(b)
setOf(1, 2) == setOf(2, 1)           // true: the same items, in any order
```

`add`, `addAll`, `remove`, `removeAll`, `retainAll`, `clear`, `contains`, `containsAll`,
`isEmpty`, `isNotEmpty`, `size`, `first`, `last`, `toList`, `toSet`, and from a list's methods
those that read: `forEach`, `map`, `filter`, `any`, `all`, `none`, `count`, `find`, `sum`,
`sumOf`, `maxOf`, `minOf`, `sorted`, `sortedBy`, `join`, `groupBy` and the like, each
giving a list where a list's gives one; `toSet()` and `frozen()`. A `for` loop sees the
set as it is: an item added while it runs is reached, and one removed is not. A set prints as
`{1, 2, 3}`.

A **`Deck`** is a queue open at both ends. Adding and removing are quick at the front as
well as the back, where a list is quick only at the back.

```ww
val queue = Deck()                   // or Deck(items)
queue.addLast(job)
val next = queue.removeFirst()       // removeFirstOrNull() when it may be empty
queue.addFirst(urgent)        queue.removeLast()        queue.first()        queue.last()
queue[0]        queue.size        queue.isEmpty()        for job in queue { ... }
```

## Grids

A `Grid<T>` is a rectangle of cells, `width` by `height`, each a `T`: the walls of a maze, the
heights of a terrain, an image's pixels. It is kept packed by its type as a list is: a `bool`
or a `byte` takes one byte a cell, a `float32` four, a `Color` four.

```ww
val walls = Grid<bool>(width = 64, height = 64)      // every cell false, the type's zero
walls[3, 4] = true
val heights = Grid<float32>(100, 100, fill = 1.0)
heights[10, 20] += 0.5
val part = heights[10..19, 0..<10]                   // a new grid of 10 by 10
heights[0..<10, 0..<10] = part.map { it * 2 }        // written into a part
val names = Grid<string>(3, 3, fill = "-")           // a grid of objects is given a fill
val tiles = Grid<Tile>(8, 8) { x, y -> Tile(x, y) }  // or each cell made from where it is
```

`fill` is one value, put in every cell. `generate` (the lambda after the call, or
`generate = { x, y -> ... }`) is called once a cell, row by row, with the cell's column and
row: a new object in each cell. A grid is given one or the other. A grid already made is filled
again the same ways, in place: `walls.fill(false)`, `tiles.generate { x, y -> Tile(x, y) }`.

A for loop goes through the cells row by row, with or without their columns and rows:

```ww
for cell in tiles { cell.draw() }
for (x, y) in walls.indices { if (walls[x, y]) { println("wall at $x, $y") } }
for (x, y, height) in heights.indices { total += height * x }
```

Where the grid's type is known, these are a pair of counted loops over the grid's own cells,
nothing made for a cell, as fast as the two `for` loops written out. `continue` goes on to the
next cell and `break` leaves, as in any loop. A list of lists goes the same way with
`rows.indices2D`, its rows as they are, of any length (a list's own `indices` is the range of its
places):

```ww
val rows = [["a", "b"], [], ["c"]]
for (x, y, item) in rows.indices2D { println("$item at $x in row $y") }   // a 0 0, b 1 0, c 0 2
```

| | |
| --- | --- |
| `grid[x, y]`, `grid[x, y] = v`, `get`, `set` | a cell; outside the grid an `IndexOutOfBoundsException` |
| `getOrNull(x, y)` | a cell, or null outside |
| `grid[xs, ys]`, `grid[xs, ys] = other` | a part by two ranges (`^1` counts from the end), as a new grid, or written from one |
| `width`, `height`, `size` | `size` is a `Size` |
| `map { }` | a grid of what each cell gives, of any type |
| `fill(value)`, `generate { x, y -> }` | every cell set, in place: to one value, or to what the lambda gives for its column and row |
| `toList()`, `toBytes()` | the cells row by row; `toBytes()` a copy of their storage, for numbers and value types |
| `for cell in grid`, `indices` | the cells row by row; `for (x, y)` or `for (x, y, cell) in grid.indices` with their places |
| `rows.indices2D` | on a `List<List<T>>`: `for (x, y)` or `for (x, y, item)` over its items, row by row |
| `insertRows(at, count = 1, fill?)`, `insertColumns(...)` | a new grid with rows or columns added; or `insertRows(at, rows)` with another grid's |
| `prependRows`, `appendRows`, `prependColumns`, `appendColumns` | the same at an edge |
| `removeRows(at, count = 1)`, `removeColumns(...)` | a new grid without them; `at` may be `^1` |
| `parallelRows { rows -> }` | the block on every core, each given rows of its own |
| `==`, `hashCode()`, `toString()` | by size and cells |

A grid's size is fixed for its life: adding or removing rows and columns gives a new grid,
`walls .= appendRows(2)`, and leaving that result unused is a compile error. Work across cores
goes by rows, so that no two pieces touch one cell.

## Ranges

`start`, `end`, `step`, `first`, `last` and `size` are read without brackets. A range has
`contains(n)`, `isEmpty()`, `toList()`, `reversed()`, `random()`, and the methods of a list
that go through it: `forEach`, `map`, `filter`, `any`, `all`, `none`, `count`, `sum`, `sumOf`,
`firstOrNull`, `join`.

## Files

A **`FilePath`** stands for a file or directory by its path, Java's `File` and `java.nio.file.Path`
in one (D107). Making one touches nothing. What is in the path itself is a property; what asks
the disk is a function, so a property never fails (D150).

```ww
val notes = FilePath("notes.txt")
if (notes.exists()) { println(notes.readText()) }
notes.writeText("first\n")
notes.appendText("second\n")
for line in notes.readLines() { ... }

val out = FilePath("out")
out.mkdir()                                               // and any directories above it
FilePath(out, "data.bin").writeBytes(Bytes([1, 2, 3]))       // a file inside a directory
for file in out.list() { println(file.name, file.size()) }
for file in FilePath("src").walk() { if (file.extension == "ww") { println(file.text) } }
```

| | |
| --- | --- |
| The path | `text` (also `toString()`, so `"$path"` works), `name`, `extension`, `nameWithoutExtension`, `parent` (a `FilePath`, null at the top), `absolute`, `resolve(child)` |
| On disk | `exists()`, `isFile()`, `isDirectory()`, `isReadable()`, `isWritable()`, `isExecutable()`, `size()`, `lastModified()` (an `Instant`), `canonical()`, `list()` (the `FilePath`s in a directory), `walk()` (every path below, as a sequence) |
| Text | `readText()`, `readLines()`, `forEachLine { }`, `useLines { lines -> }` (a sequence, read as it goes), `writeText(s)`, `appendText(s)` |
| Bytes | `readBytes()`, `writeBytes(b)`, `appendBytes(b)` |
| A piece at a time | `reader()`, `writer(append?)` |
| Changing | `mkdir(parents = true)`, `delete()`, `deleteIfExists()`, `deleteRecursively()`, `moveTo(path, overwrite?)`, `copyTo(path, overwrite?)`, `setWritable(b)`, `setLastModified(ms)` |
| New | `FilePath.createTempDirectory(prefix)`, `FilePath.createTempFile(prefix, suffix)` |
| Volumes | `FilePath.roots()` (each drive on Windows, `/` elsewhere), `totalSpace`, `freeSpace`, `usableSpace` (bytes on the volume a path is on) |

Each text call reads and writes UTF-8, or the character set given: `Charset.utf8`, `latin1`,
`ascii`, `utf16le`, `utf16be`, `utf16`, `windows1252` or `latin9` (`path.readText(Charset.latin1)`,
D127; `utf16` reads in the order a byte order mark says and writes big-endian after one, as
Java's "UTF-16"), and so do
`string.toBytes(charset)` and `bytes.decodeToString(charset)`. A character a set has no place
for is written as `?`, and bytes that spell no character are read as U+FFFD, but for half a UTF-16
pair alone, which is kept (`charKeepingSurrogate`) and written back as itself. On Windows a file name may hold such a half too, and comes back with it kept; on Linux and macOS a name, an argument or a variable may hold bytes that are not UTF-8, each kept as U+DC80 to U+DCFF (as Python's `surrogateescape` keeps it) and written back as that byte, so a file listed opens by the name listed. A path may hold
any characters. Each of `readText`, `writeText` and the like reads or writes the whole file.
`writeText(text, whole = true)` and `writeBytes(data, whole = true)` write the file whole or not
at all: a full disk or a program stopped midway leaves what was there, never a part. The text goes
to a file beside it, onto the disk, and that file over this one in one step, with the old one's
permissions; for what must not be lost, a document being saved.

`writeText(text, permissions = 0o600)` and `writeBytes(data, permissions = 0o600)` give the
file its permission bits before a byte is in it, made or there already, whatever the umask: a
key's file is never readable by others, not for a moment. On Windows, bits that give the
group and the others nothing make an access list of the owner's alone (`setPermissions` too).
Failing to read, write, make, move, copy, delete or list is an `IOException` saying why; a
directory already there is no failure for `mkdir`. Two Paths are `==` if their text is the
same.

Java's and Kotlin's names say what to write: `File` is `FilePath`, `Files.x(p)` is `p.x()`,
`parentFile` is `parent`, `absolutePath` is `absolute.text`, `listFiles()` is `list()`,
`mkdirs()` is `mkdir()`, `renameTo` is `moveTo`, `Charsets.UTF_8` is `Charset.utf8`, each as a
compile error.

## Every value

`toString()`, `equals(other)`, `hashCode()`, `compareTo(other)`, and the scope functions `let`, `also`,
`apply`, `run`, `takeIf` and `takeUnless`. A function has `invoke(...)`, so that
`callback?.invoke(x)` calls one that may be `null`.

## Weak references and cleaners

A `WeakReference(value)` does not keep its value alive: `get()` (or `value`) gives it while
something else keeps it, and `null` once the collector has freed it or `clear()` was called. A
`Cleaner<H> { held -> ... }` runs its action on the event loop once an object it watches has been
freed: `register(target, held)` watches `target` and gives a `Cleanable`, whose `cancel()` calls it
off (until the action has run, even after the target is gone). What is registered beside an
object is kept alive until then, so it may not hold the object itself, or the object is never
freed. When the collector runs is its own business: they are for caches and for tidying up after
what was forgotten, not for what a program must do. Lykos's `WeakRef` and `FinalizationRegistry`
are made on them.

```ww
val cache = WeakReference(picture)
val again = cache.get() ?: load()

val handles = Cleaner<FileHandle> { handle -> handle.close() }
handles.register(reader, reader.handle)
```
