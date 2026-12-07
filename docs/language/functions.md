# Functions and lambdas

## Functions

```ww
fun add(a : int, b : int) : int { return a + b }
fun square(x : float) : float => x * x     // expression body
val twice = fun(f : (int) -> int) => fun(v : int) => f(f(v))    // anonymous functions and closures
```

Functions are values, capture variables from enclosing scopes, and must be called with
exactly as many arguments as they declare.

A function may refer to the variable it is being stored in, which is how a lambda calls itself
and how a callback names the thing it was registered as:

```ww
val factorial = fun(n) => n <= 1 ? 1 : n * factorial(n - 1)
val timer = EventLoop.every(1.seconds, fun() { timer.cancel() })
```

That is the one way a variable can appear in its own initial value: `val x = x + 1` is a
compile error, and a function that runs before the variable has its value fails with
`'x' is used before it has a value`.

Parameters and the return value can be typed, with the same types as variables:

```ww
fun area(width : Number, height : Number) : Number => width * height
fun find(name : string, pets : List) : Animal? { ... }     // may return null
val double = fun(n : int) : int => n * 2                   // lambdas too

area(3, "4")     // error: argument 'height' of area() must be number, got string
```

Arguments can be passed by name, in any order, after any positional ones:

```ww
fun connect(host : string, port : int, secure : bool) { ... }

connect("example.org", secure = true, port = 443)
```

This works for functions, lambdas, methods and constructors, and for the built-in functions
(`"abc".padStart(size = 5, padChar = '.')`), whose parameters are named in their
declarations in the standard library.
Because `name = value` inside a call now means a named argument, an assignment used as an
argument needs its own parentheses: `f((x = 1))`.

A parameter can have a default value, which makes that argument optional:

```ww
fun greet(name : string, greeting : string = "Hello") : string => "$greeting, $name!"

greet("Ann")                      // Hello, Ann!
greet("Ann", "Hi")
greet(greeting = "Hi", name = "Ann")
```

A default is computed on each call that needs it and may use the parameters before it. A
parameter without a default may follow one with: it is then given by name, and a call that
leaves it out is an error.

A `vararg` parameter takes any number of arguments and receives them as a list. In a call,
`*list` passes the elements of a list as arguments of their own, to any function:

```ww
fun total(vararg numbers : int) : int {     // the type is that of each argument
  var sum = 0
  for n in numbers { sum += n }
  return sum
}

total()                           // 0
total(1, 2, 3)                    // 6
val more = [4, 5]
total(1, *more, 6)                // 16
println(*more)                      // 4 5

fun chart(vararg series : List<float>, title : string = "") { ... }
chart(a, b, title = "Sales")      // what comes after a vararg parameter is passed by name
```

A function has at most one `vararg` parameter. Passed by name it takes the list itself:
`total(numbers = more)`.

**Bundles of named arguments.** Named arguments that go together can be kept as a bundle,
made with `params(...)` and passed with `...`. Each goes to the parameter of its name and
is checked there as if it were written at the call:

```ww
fun label(text : string, size : int = 12, bold : bool = false, color : string = "black") { ... }

val heading = params(size = 18, bold = true)
label("Title", ...heading)                  // label("Title", size = 18, bold = true)
label("Smaller", ...heading, size = 14)     // a name written at the call wins
val warning = heading + params(color = "orange")
val quiet = heading.copy(bold = false)
Font("Segoe UI", ...heading)                // any function with those names

fun twice(text : string, style : params(size : int, bold : bool)) => label(text, ...style)
```

A bundle's type is its names and their types, `params(size : int, bold : bool)`. A name the
function has no parameter for, or a value of the wrong type, is a compile error at the call.
A bundle is for functions not designed together; functions that are take an options class.

Every parameter has its type written: `fun log(level : int, message)` is an error, `'message'
has no type`. A lambda's parameters need none, taking theirs from where it is passed
(`names.map { it.size }`). A return type left out is worked out from the body. Arguments
and results are checked when compiling; a function declared to return a non-nullable type
that reaches its end without returning a value raises an error when it runs. Methods, static
methods, initializers and operators take types the same way (an initializer has no return
type).

### A name with several forms

A function can be declared more than once under one name, as long as each form differs from
the others in its parameters' types or in how many there are (D56). A call means the most
specific form its arguments fit:

```ww
fun area(r : float) : float => 3.0 * r * r
fun area(w : float, h : float) : float => w * h

fun describe(x : int) => "an int"
fun describe(x : string) => "a string"
fun describe(x : any?) => "something"   // takes anything, so it is chosen last

area(2.0)                         // the first form
area(2.0, 3.0)                    // the second
describe(1)                       // an int
describe(true)                    // something
```

Where the arguments' types are known when compiling, the form is chosen then and called
directly. Where they are not (an argument without a type, or of type `any`), the call
chooses when it runs, by the values it is given. A type parameter of a form's own may be
anything (or anything its bound allows), so a form with a type in its place is more specific:
with `fun <U> pick(x : U)` and `fun pick(x : int)`, `pick(3)` means the second, and
`List<int>` comes before `List<T>`, for a parameter or an extension's receiver. Between two
forms that fit as well, one without type parameters comes first (`fun f(x : Number)` before
`fun <T : Number> f(x : T)`), then one without a `vararg`, then one that leaves fewer
parameters to their defaults. A call that no form takes, or that two fit as well
(`pair(1, 1)` with `pair(a : int, b : Number)` and `pair(a : Number, b : int)`), is an error
that lists the forms; two forms with the same parameters' types are a compile error. A form's
own type parameters count by their places, not their names, as no call could tell them apart: `fun <U> first(xs : List<U>)` and
`fun <V> first(xs : List<V>)` are one form written twice.

Methods, static methods, operators and extension functions have forms in the same way. A
subclass may override one form and add others: an override has the parameters of the form it
takes the place of, and a method with other parameters is another form, written without
`override`. So `override fun <V> pick(x : V) : V` overrides `fun <U> pick(x : U) : U`, and
without `override` it is an error to write it.
Extension functions for one type are told apart by the receiver's type too, type arguments
included, so `List<int>` and `List<float>` can each have a `total()`. A list does not carry
its element type when the program runs, so such forms are chosen only when compiling, where
the list's type has to be known.

### Infix functions

A member or an extension function with one parameter, marked `infix`, can be called with its
name between the two values, as Kotlin has it (D72):

```ww
infix fun string.repeatedTimes(n : int) : string => this.repeat(n)
"ab" repeatedTimes 3                  // "ababab", the same as "ab".repeatedTimes(3)
```

It binds less tightly than arithmetic and the ranges and more tightly than `?:`, comparisons,
`in` and `is`, from left to right: `1 + 2 to 3 * 4` is `(1 + 2) to (3 * 4)`. The name is on the
line its left side ends on. Calling a function not marked infix that way is an error, and so
is an infix function with other than one parameter, or with a default for it. `to`, `downTo`
and `step` are the standard library's infix functions; a range made with them is made in place,
and a `for` over one counts through it with nothing made.

### Inline functions

`inline fun` is copied into each call, with the lambdas given to it (D59). A bare `return` in
such a lambda leaves the function the call is in, `break` and `continue` reach the loops
around the call, `return@name` leaves the lambda alone, and no lambda is made:

```ww
inline fun <T> List<T>.each(action : (T) -> unit) {
  for (x in this) { action(x) }
}
fun firstOver(items : List<int>, limit : int) : int {
  items.each { if (it > limit) { return it } }     // leaves firstOver
  return -1
}
```

A lambda parameter that the body only calls, or passes on to another inline function that
does, is copied in; one the body keeps or passes elsewhere is made as usual, and a bare
`return` in a lambda given for it is the usual error. So there is no `noinline` or
`crossinline`. The body's names are those of the file and class it is written in, its
variables its own, and it keeps its rights where it is copied, and only there: a private inline
member may use the class's private fields wherever it is called, while the rest of the function
it is copied into, and a lambda written at the call, keep their own. An inline function cannot call itself,
directly or through others, cannot be declared inside another function, and an inline member
cannot be overridden. One with a `vararg` is copied in with the list it is given, made at the
call, and so is a static one, `Class.f()`. A call giving a list with `*` is copied in where the
list goes to the vararg; spread over the parameters before it, where the parameter each item
goes to is known only when the call runs, it is an ordinary call. The standard library's functions that take a lambda and run it there
and then are inline: `forEach`, `map`, `filter`, `any`, `first`, `fold`, `sumOf` and the rest
for lists, maps and sets, the scope functions, `repeat`, `buildList` and `buildMap`.

### Tail calls

A function that calls itself as its last step starts again in the same frame instead, so
recursion of that shape never runs out of stack (D29). This holds for a top-level function,
an extension, a function declared inside another, a generic one giving itself its own type
parameters again, and a method calling itself where no subclass overrides it; on another
receiver too (`n.next.last()`, 8.4c), the next round running on it, where the function has no
lambda or function inside it that might keep its `this`. The call may be `return f(...)`, an
expression body, a branch of `? :` or what follows `?:`, or what a branch of `if` or `when`
gives, in what is returned. Inside a `try` it stays a call, as
with Kotlin's `tailrec`: as a loop, an error from a deeper round would pass by the handlers of
the rounds above it. `tail fun` asks for it: a call of itself that is not its last step is then a
compile error saying why (Kotlin's `tailrec` is written `tail`). An error's trace counts the
repeats in place of the frames saved: `at sum (list.ww:5), 10,001 times`.

```ww
fun sum(n : int, acc : int = 0) : int => n == 0 ? acc : sum(n - 1, acc + n)
tail fun gcd(a : int, b : int) : int => b == 0 ? a : gcd(b, a % b)
sum(1000000)                          // no stack overflow
```

## Lambdas

A function can be written in braces where a value is expected. Its value is its last
expression:

```ww
val add = { a, b -> a + b }
val double = { it * 2 }              // with no parameter list, the one argument is called `it`
val answer = { -> 42 }               // an empty list, said: takes nothing, and has no `it`
val nothing = {}                     // does nothing; the empty map is written {:}

[1, 2, 3].map { it * 2 }             // after a call, the lambda is its last argument
button("OK") { save() }              // after the other arguments, too
spinner(3, max = 20) { update(it) }
pairs.map { (name, score) -> "$name: $score" }    // (a, b) takes an argument apart
```

A lambda written after a call goes to the function's last parameter, whatever came before it,
and the parameters in between take their defaults: `names.join { it.upper() }` leaves
the separator alone. This holds for functions, methods and extension functions alike, as in
Kotlin. A function that can be given one lambda or two has a form for each (see "A name with
several forms"), so that the lambda after the call is always the last parameter of the form
it means:

```ww
fun <T, K> List<T>.groupBy(keySelector : (T) -> K) : Map<K, List<T>> { ... }
fun <T, K, V> List<T>.groupBy(keySelector : (T) -> K, valueTransform : (T) -> V) : Map<K, List<V>> { ... }
words.groupBy { it.size }                        // the lambda is keySelector
words.groupBy({ it.size }) { it.upper() }        // keySelector, then valueTransform
```

Whether a lambda without a parameter list has an `it` is decided by the function type it is
given: given `() -> unit` it has none, and `it` in it is that of a lambda around it. A lambda
that uses `it` inside another that uses its own is an error asking for one of them to be named
(`rows.forEach { row -> row.cells.forEach { println(it) } }`), since the inner would hide the
outer (D55).

**A lambda where an interface is expected.** An interface with exactly one abstract method,
whatever default methods it has besides, takes a lambda, as in Java (D28): the lambda becomes
an object of the interface whose method runs it. Kotlin's `fun interface` is written
`interface`, and `Action { ... }`, the interface's name and a lambda, makes one too:

```ww
interface Action { fun run(x : int) : int }
fun use(a : Action) : int => a.run(3)
use { it * 2 }                            // 6
val tens = Action { it * 10 }
```

Where overloads take a function type and an interface, a lambda goes to the function type;
where they take two such interfaces, the call is an error until the lambda says which.

In the condition of an `if`, `while` or `for` a `{` opens the body, so a call there that takes
a lambda goes in parentheses: `if (items.any { it > 1 }) { ... }`. A parameter list may be
broken after a comma. What tells a lambda from a map is what follows the brace: a key and a
`:` make a map (`{"a": 1}`), `{:}` is the empty map, anything else is a lambda.

**A lambda can be run on an object**, whose members are then in reach by their bare names.
This is what builds a layout or fills in an object:

```ww
val panel = Panel().apply {          // apply runs the lambda on the panel and gives the panel
  title = "Settings"
  gap = 4
  row("first")                       // a method of the panel
}
with(panel) { row("second") }
```

A name in such a lambda is looked for among its own variables and those of the functions
around it first, then on the object, then (in a lambda inside another) on the objects of the
lambdas around it, and last among the globals. `this` in it is the object it runs on (D58), and
the object of a class around the code, or of a block given to a function, is `this@Name` (D57):

```ww
class Form(val name : string) {
  fun title() : string => Panel().run { this.title + " of " + this@Form.name }
}
grid { listOf(1, 2).forEach { this@grid.add(it) } }    // the grid, from a lambda inside its block
fun Box.twice() : int => this@twice.n * 2              // an extension's receiver, by its name
```

A value of a function type run on an object, `Panel.() -> unit`, is called on one as Kotlin
has it: `block(panel)` or `panel.block()`, or `block()` alone where the code runs on a Panel
(in a Panel's method, or in a block run on one). Inside a block run on an object, a bare name is
that object's member first, then a member of the class the code is written in, then a name of
the program's.

Every value has `let`, `also`, `apply`, `run`, `takeIf` and `takeUnless`, and `with(x) { }`
runs a block on `x`:

| | the lambda gets the value as | the result is |
| --- | --- | --- |
| `x.let { ... }` | `it` | the lambda's value |
| `x.also { ... }` | `it` | `x` |
| `x.takeIf { ... }` | `it` | `x` if the lambda gives true, else `null` |
| `x.takeUnless { ... }` | `it` | `x` if the lambda gives false, else `null` |
| `x.run { ... }` | the object it runs on | the lambda's value |
| `x.apply { ... }` | the object it runs on | `x` |
| `with(x) { ... }` | the object it runs on | the lambda's value |

With `?.` they are the usual way to do something only when a value is there:
`user?.let { greet(it) }`. They are inline functions of the standard library.

`run { ... }` alone makes a value in place from statements: its last expression is the value,
`return@run x` gives one sooner, and a plain `return` leaves the function it is written in.
No lambda is made.

```ww
val config = run {
  val text = path.readText()
  if (text.isEmpty()) { return@run Config.defaults }
  Json.read<Config>(text)
}
```

**`return` in a lambda.** A lambda given to an inline function is copied in with it, as part
of the function it is written in (see "Inline functions"): the scope functions, `forEach`,
`map`, `filter` and the like are inline. A `return` there leaves that function, and `break` and
`continue` reach a loop around it:

```ww
fun find(node : Node, name : string) : Node? {
  for child in node.children { child.find(name)?.let { return it } }   // leaves find()
  return null
}
```

In any other lambda a plain `return` is a compile error, because it could not leave the
function it is written in. `return@name` leaves the lambda itself, with a value if one is
given; the name is that of the function the lambda is passed to, or one written before the
lambda:

```ww
items.forEach { if it.hidden { return@forEach }; show(it) }   // on to the next item
val pick = larger@ { a, b -> if a > b { return@larger a }; b }
```

`fun(x) { ... }` is unchanged: it is a function, and `return` returns from it.
