# Classes

```ww
class Shape(val name : string) {             // header: a field, set when the object is made
  var visible : bool = true                  // field with an initial value

  fun area() : Number { return 0 }
  fun describe() : string => "${this.name}: ${this.area()}"
  static {
    fun unit() : Shape => Square(1)          // called as Shape.unit()
  }
}

class Square(val side : Number) : Shape("square") {    // single inheritance
  override fun area() : Number => this.side * this.side
}

val s = Square(3)
println(s.describe(), s is Shape, type(s)) // square: 9 true Square
```

## Class headers

The parentheses after the class name list what an object is made from:

```ww
class Student(var name : string, var grade : int)      // a complete class; no body needed

class Vec2(val x : Number, val y : Number) {           // the same as declaring x and y in the body
  fun length() : float => Math.sqrt(this.x * this.x + this.y * this.y)
}

class Dog(name : string, val breed : string) : Animal(name, 4)

val ann = Student("Ann", 9)
```

- An entry with `val` or `var` declares a field, exactly as in the class body.
- An entry without them (`name` in `Dog`) is only a parameter, typically one to hand on to the
  superclass.
- `: Animal(name, 4)` passes arguments to the superclass initializer; they can be any
  expressions over the header's names.
- A class that does not write its own `init` gets one that takes the header's entries in
  order, initializes the superclass, and assigns the fields. Types are checked as usual.

An entry can have a default value, which makes that argument optional:

```ww
class Config(val host : string = "localhost", var port : int = 8080)

Config()                      // localhost, 8080
Config("example.org")         // example.org, 8080
Config("example.org", 443)
```

A default is computed afresh for each object that needs it, and may use the entries before
it (`val height : Number = width`). To skip an earlier entry, pass the later one by name:
`Config(port = 21)`. As with a function, an entry without a default may follow one with: it
is then given by name or as a lambda after the call, `MenuItem("New") { save() }` for
`class MenuItem(val label : string, val enabled : bool = true, val onClick : () -> unit)`,
and a call that gives it nothing is an error.

A class that needs more than that writes `fun init(...)`. The header's fields are then plain
declarations that `init` has to assign (a default there is just the field's initial value),
and `init` calls `super.init(...)` itself; the header cannot have bare parameters or
superclass arguments in that case.

**Other ways to make one.** A class or a value type with a header can have more ways to be
made, each handing the header what it needs: `constructor(...) : this(...)`, with a body that
runs after it where there is more to do. A call uses the one its arguments fit, chosen as
among a function's forms; one they fit exactly wins over one that needs a number made smaller
(an int constant taken as a `byte`).

```ww
class Temperature(val kelvin : float) {
  constructor(celsius : int) : this(celsius + 273.15)
  constructor(degrees : float, scale : string) : this(scale == "F" ? (degrees - 32) * 5 / 9 + 273.15 : degrees + 273.15)
}

class Account(val owner : string, var balance : int = 0) {
  constructor(owner : string, opening : List<int>) : this(owner) {
    for (amount in opening) { balance += amount }
  }
}

Temperature(20)
Temperature(212.0, "F")
Account("Ada", [10, 20])
```

In a value type the body changes the value being made.

## Fields

Fields are declared in the class body with `val` or `var`, like variables: the type and the
initial value are both optional.

```ww
class Account {
  val owner : string            // no initial value: init must set it
  var balance : Number = 0
  val history : List = []       // a fresh list for every instance
  var manager : Person? = null  // class types may name a class declared later
  var note : any?               // anything, starts as null
}

account.balance = "lots"   // compile error: 'balance' is a Number; it cannot be given a string
account.owner = "eve"      // error when it runs: cannot assign to val field 'owner' of Account
```

- Initial values are computed for each new instance before `init` runs, superclass fields
  first. They can use `this` and fields declared above them.
- A typed field is checked on every assignment, wherever it is made.
- A `val` field can be assigned only once: by its initial value, or else in `init`.
- A field with no initial value that is a `val`, or whose type excludes null, must be assigned
  by `init` or be listed in the class header; leaving such a field unset is an error.
- A subclass cannot redeclare a field of its superclass.
- `lateinit var parent : Window` is given its value after the object is made. Its type is
  written and is not null, so it is used with no `!!`; reading it before it has a value is an
  error. It is for a field that holds an object: an `int`, a `bool` or a value type always has
  a value.
- `lazy val total = compute()` works its value out when it is first read, once, and keeps it;
  `lazy var` likewise, and may be given a value first, in which case its starting value is
  never worked out. For fields, statics and top-level values. A starting value that fails is
  tried again at the next read; one that needs itself is an error; threads reading it at once
  wait for the one value. A read after the first costs what reading a field does.

Every field is declared, in the header or the body (R24). A class has exactly the fields it
and its superclasses declare, and assigning to any other name is an error, reported when the
program is compiled (`Account has no field 'balanse'; fields must be declared in the class
with val or var`), which catches misspellings; a class that declares none has none.
Subclasses add fields by declaring them. `Throwable` declares `message` and `cause`, so an
exception class that carries more data declares it:

```ww
class HttpError : Exception {
  val status : int
  fun init(status : int, message : string) {
    super.init(message)
    this.status = status
  }
}
```

Methods are declared with `fun`, exactly like functions. A hand-written initializer is the method named
`init`, and a static method is written `static fun`. An operator is declared with `op` alone
(`op +(other)`), without `fun`.

A `toString()` method controls how an instance prints. Classes can overload operators:

```ww
class Vec {
  val x : float
  val y : float
  fun init(x : float, y : float) { this.x = x; this.y = y }
  op +(o : Vec) : Vec => Vec(this.x + o.x, this.y + o.y)
  op ==(o : any?) : bool => o is Vec and this.x == o.x and this.y == o.y
  op -() => Vec(-this.x, -this.y)             // unary minus
  op [](i) => i == 0 ? this.x : this.y
}
```

Overloadable: `+ - * / %`, `<< >>`, `& | ^`, unary `-` and `~`, `==`, `< <= > >=`, `[]`, `[]=`.
`!=` is the negation of `==`, and `++` and `--` use `+` and `-`. Without an `==` operator,
an instance is equal only to itself.

An index may have several parts: `op [](x : int, y : int)` is read as `board[3, 4]`, and
`op []=(x : int, y : int, value : T)` is what `board[3, 4] = v` calls. `board[x, y] += 1`
and `board[x, y]++` work the parts out once. The standard library's `Grid` and `Image` are
indexed so.

`==` compares by value. Two lists are equal if they hold equal items in the same order, two
maps if they have the same keys with equal values, and that goes all the way down, using an
object's own `==` where its class has one. `contains`, `indexOf` and `remove` on a list find
an item the same way. `===` and `!==` ask a different question, whether two names refer to
the very same object:

```ww
val a = [1, 2]
val b = [1, 2]
println(a == b, a === b, a === a)     // true false true
```

Numbers, booleans and strings have no identity apart from their value, so for them `===` is
the same as `==`.

## Properties

A property looks like a field from outside but runs code: its `get()` when it is read, its
`set(value)` when it is assigned, written under it as Kotlin writes them (`get name()` as a
member of its own is an error showing this form):

```ww
class Temperature(var celsius : Number) {
  var fahrenheit : Number
    get() => this.celsius * 9 / 5 + 32
    set(value) { this.celsius = (value - 32) * 5 / 9 }
}

val t = Temperature(100)
println(t.fahrenheit)      // 212
t.fahrenheit = 32        // runs the setter; t.celsius is now 0
t.fahrenheit += 18       // reads, adds, assigns
```

A property can have just a getter (a `val`, which cannot be assigned). Getters and setters
take the property's type, are inherited, and a subclass replaces a property
whole, reaching the one above with `super.name` and `super.name = value`. A setter is the
place to check a value or react to a change before storing it. `get` and `set` are only
special under a property, so they remain usable as names (`map.get(key)`).

## Names inside a class

Inside a class, `this.` can be left off. A bare name is looked for among the function's own
variables, then the members of the object, then the static members of the class, then the
globals:

```ww
class Account(val owner : string, var balance : int = 0) {
  val history : List<int> = []

  fun deposit(amount : int) : string {
    balance += amount                   // this.balance
    history.add(amount)                 // this.history
    return describe()                   // this.describe()
  }
  fun describe() => "$owner has $balance"
  fun rename(owner : string) { this.owner = owner }   // the parameter hides the field: say this.
}
```

A function or a lambda written inside a method reaches the object the same way. In a lambda
that is run on another object (`panel.apply { ... }`) that object's members come first, then
those of the object the method belongs to.

A name that none of these declares is an error when the program is checked: a misspelling, or a
name of another file that is not imported. Where the name is in reach only some other way, the
error says how: `NsShapes.PI_ISH` after an import without `.*`, or that it is private to its file.

A field's initial value can use the entries of the class header and the fields above it:

```ww
class Box(val width : int, val height : int) {
  val area = width * height
  val label = "$area square"
}
```

That holds for a class whose initializer is the one made from its header. With a hand-written
`init`, initial values are given before `init` runs, so they cannot depend on what it sets.

A field or property and a method may share a name. Reading the name gives the value and
calling it runs the method, which is how a setter that can be chained is written:

```ww
class Component {
  var tooltip : string? = null
  fun tooltip(text : string) {
    tooltip = text
    return this
  }
}
Component().tooltip("Save")       // the method
component.tooltip                 // the field
```

## A property that keeps a value

A property given an initial value keeps one, and its accessors reach it as `field`:

```ww
class Panel {
  var gap : int = 4
    set(value) {
      field = value                        // store it
      repaint()                            // and react
    }

  var title = "untitled"
    get() => field.upper()

  val area : int                           // nothing stored: worked out each time
    get() => width * height
}
```

Reading and assigning `panel.gap` go through the accessors, from inside the class as well. A
property has a stored value when it is given an initial one; an accessor that is not written
is then the plain one. The accessors take the property's type.

## Objects that only read: view

An object, like a collection, may only be read through a name written `view` (D195): its
fields are not assigned through it, and only methods that read are called. It is so at every
level: what is read through a view name, a field's object or list, is view too.

```ww
class Car(val name : string) {
  var speed = 0
  val engine = Engine()
  view fun describe() : string => "$name at $speed"   // only reads: may be called through a view name
  fun honk() { ... }                                 // may change: not through a view name
}

fun show(car : view Car) {
  println(car.describe())
  car.speed = 1           // error: car may only be read through this name
  car.engine.rev()        // error: car.engine is a view Engine, as what is read through car is
}
```

What a method does is worked out where it cannot be replaced: a private method, a method of an
`object`, a top-level or extension function, and a value type's. A method a subclass may
replace only reads if it is written `view fun`, which the compiler checks, as it does every
override of one (written `override fun`); a method with no body, in an interface or abstract
class, likewise. C++ called with no declaration counts as changing unless the compiler's table
lists it, and `external view fun` declares C++ that only reads what it is given. A getter only
reads, which is checked, so a property needs no word.

A getter or view fun may still keep a cache that no one else sees: a field written
`private cache var` (or `val`) may be assigned, and what it holds changed, where only reading.
A single value made on first read is a `lazy val` instead:

```ww
class Text(val content : string) {
  private cache var starts : List<int>? = null     // made once, by a body that only reads
  view fun lineStarts() : view List<int> { ... }
  lazy val words : int = run { content.split(" ").size }
}
```

What a body that only reads returns may be made from `this` as it is: `get() => Driver(this)`
hands the object to the call whose result it returns. `view` on a value type is an error: a
value is copied wherever it goes. Two extension functions may differ only by `view` on their
receiver, and one that may change is chosen where it can be (`List<T>.parallelStream()` gives
a stream that changes the list's items, `view List<T>.parallelStream()` one that only looks).

## Abstract classes, override and init blocks

```ww
abstract class Shape(val name : string) {
  abstract fun area()                      // for a subclass to write
  abstract val sides : int
  fun describe() => "$name, area ${area()}"
}

class Square(val side : int) : Shape("square") {
  override fun area() => side * side
  override val sides = 4

  init {                                   // runs when an object is made
    register(this)
  }
}
```

- An abstract class is never created itself, and a class that extends it has to supply what
  it left `abstract`, or be abstract too. `sealed` is not a keyword: a fixed set of kinds is an
  `enum class` (see Enum classes).
- `override` says that a member takes the place of one the class would otherwise have: a
  method, field or property of its superclass, one that comes with an interface, or one that
  an interface or abstract class asks for. The word is required for all of these, and it is
  an error where there is nothing of that name to replace. So a method can neither replace
  another by accident nor miss the one it was meant to replace through a misspelt name.
  `toString` and `==` can always be written with it, and `init` never needs it.
- An override gives what the member it replaces gives, or something narrower, since code that
  uses it through the class or interface above counts on that: `fun parent() : Ruler` may
  override `fun parent() : Measured?`, and `override val label : int` is an error where the
  interface has `val label : string`. A `var` is overridden with its own type, as it may be
  written through either. Where a type parameter is asked for, the same one is given:
  `override fun next() : int` is an error for `fun next() : T` in `class Gen<T> : Source<T>`,
  and `List<int>` for `List<U>`, since code that calls through the type above gets what it
  put in that place.
- An override that leaves out a parameter's default value takes the one of the method it
  overrides, as Kotlin's does: `override fun open(title : string, onResult : (string?) -> unit)`
  under `fun open(title : string = "Open", onResult : ...)` is called as `open { }` through
  either type. The default is worked out in the override, so the parameters before it keep
  the names they have above (it is an error where they do not). An override may also write a
  default of its own, which is then the one used, whatever the call goes through.
- `init { }` blocks run when an object is made, after the header's entries are set, in order
  with the initial values of the fields around them. A class has either such blocks or a
  hand-written `fun init`, not both.
- The access words say whose code may use a member. Using one from anywhere else is an
  error: `'secret' is private in class Box: only code written in that class can use it`.
  `ww check` says so before the program runs wherever the code is written in no class at
  or below the one that declares the member (and, for `internal`, in another library); where
  it is, the object's own class decides, and the program says so when the line runs (a
  subclass using a protected member on another subclass's object, say).

  | In front of a member | Who may use it |
  | --- | --- |
  | `private` | code written in the class, on any object of the class, in a lambda in one of its methods too; and a class declared inside it |
  | `protected` | that, and code written in a subclass, on objects of that subclass |
  | `internal` | code of the same library (a program is one library; so is Jade) |
  | `public`, or nothing | everyone |

  ```ww
  class Meter {
    private var ticks = 0              // Meter's own
    protected fun format(n) => "$n"    // Meter's and its subclasses'
    var reading = 0
      private set                      // read by all, assigned by Meter only
    fun tick() { ticks += 1; reading = ticks }
  }
  ```

  - `private set`, `protected set` or `internal set` under a property says who may assign
    to it, with the setter written after it (`private set(value) { ... }`) or with none.
    Assigning from elsewhere: `'reading' cannot be assigned here: its setter is private in
    class Meter, ...`.
  - A subclass does not reach what is private above it, by `this`, by `super` or by a bare
    name, and neither does an extension function. It may declare the member again,
    `private override`, and then shares it: private to both classes.
  - `override` alone leaves a protected or internal member as it was above; what was
    private above becomes a new, open member of the subclass. `public override` opens any.
    What is open above cannot be restricted below.
  - A subclass uses a protected member on its own objects and those of classes below it,
    not on an object of the class above or of another subclass.
  - Static members and classes declared inside follow the same rules: `private static val`,
    a `protected fun` in a `static { }` block, `private class Inner`.
  - In a block that runs on an object (`box.apply { ... }`, a builder's `grid { ... }`)
    a bare name does not mean a member of that object which the block's code may not use:
    it is the program's own function or variable of that name. So what a builder keeps to
    itself cannot hide a name of the program's.
  - A data object is still printed, compared, copied and taken apart with all its fields.
- `open` and `final` are not keywords: every class can be subclassed and every member overridden, so either one in front of a declaration is an error.

## Static members

A static member belongs to the class rather than to each object, and is reached through the
class. A class's static members are all in its one `static { }` block, as a Kotlin class's are
in its companion object (`static` in front of a member, a second block or a `companion object`
is an error saying so):

```ww
class Color(val r : int, val g : int, val b : int) {
  static {
    val black = Color(0, 0, 0)              // may be an instance of the class itself
    var created : int = 0
    val max = 255
    fun gray(level : int) : Color => Color(level, level, level)
    fun clamp(n : int) : int => n < 0 ? 0 : n > max ? max : n
    val count : int                         // a static property
      get() => created
  }
}

Color.black        Color.gray(128)        Color.created += 1
```

A static field gets its value once, when the class is declared, in the order the fields are
written. A `static val` cannot be assigned again and a typed static field only takes values
of its type. Inside the class a static member is reached by its bare name (`clamp(n)`,
`max`), from methods and from other static members alike; elsewhere through the class. A
subclass sees its superclass's static members through its own name (`Sub.max`), though not
by a bare name. The block holds declarations only (`val`, `var`, `fun`, `const`, and
properties); it is not code that runs. A `const` may also be written straight in the class's
body (an interface's, an enum's, a data or value type's): it is the class's static one all the
same, `Limits.most` outside and `most` inside.

## Objects

`object` declares a class together with its one instance, and the name stands for that
instance:

```ww
object Settings {
  var volume = 5
  val loud : bool
    get() => this.volume > 7
  fun raise(by : int = 1) { this.volume += by }
}

Settings.raise(3)
println(Settings.volume, Settings.loud)     // 8 true
```

An object has fields, properties and methods like any class, may extend one
(`object Origin : Shape("point") { ... }`) and may have an `init`, which takes no arguments.
It is made when it is first used, as in Kotlin, with a `lazy val`'s rules: one object for all
threads, and a failure leaves it unmade for the next use to try again. One declared inside a
function is made where it is written.

An object can also be made on the spot, with no name, where a value is expected. It sees the
variables around it, and inside a method the members of that method's object as well:

```ww
button.onClick(object : Listener {
  override fun clicked(x : int, y : int) { count += 1 }
})
val origin = object { val x = 0; val y = 0 }
```

Its supertypes may have type arguments, `object : Comparator<Point> { ... }`. In a generic
function, one written with the function's type parameter, `object : Holder<T> { ... }`, is of
that call's `T`.

## Interfaces

An interface lists what a class promises to have. A method written without a body, or a
`val` / `var`, is for the class to supply; a method or property with a body comes along with
the interface:

```ww
interface Shape {
  fun area() : Number                          // the class writes this
  val name : string                            // and has a field or getter called name
  fun describe() => "$name of area ${area()}"  // every Shape gets this
}

class Circle(val r : float) : Shape {
  override val name = "circle"
  override fun area() => 3.14159 * r * r
}

Circle(1).describe()
Circle(1) is Shape                             // true; also as, when, and declared types
```

After the `:` a class lists at most one superclass and any number of interfaces, in any
order: `class Button(text) : Component(text), Clickable, Focusable`. A class that lacks
something an interface requires is an error where the class is declared. A method the class
or its superclass has takes the place of one that comes with an interface. Interfaces extend
other interfaces (`interface Control : Clickable, Focusable`), may be empty (a marker to test
for with `is`), may have static members, and are implemented by objects and enums too. An
interface holds no values and is never created.

## Classes inside classes

A class, enum, interface or object can be declared in the body of a class. It is a static
member of that class and is reached through it:

```ww
class Event(val source : any) {
  class Click(source : any, val x : int, val y : int) : Event(source)   // may extend the class it is in
  class Key(source : any, val code : int) : Event(source)
  enum Phase { capture, target, bubble }
}

val e = Event.Click("button", 3, 4)
e is Event.Click                       // also in declared types: fun route(e : Event.Click)
Event.Phase.bubble
```

Inside the outer class the short name is enough (`Click(...)`, `Phase`), and a class declared
inside sees the outer class's static members and its other inner classes by their bare names.
It does not belong to any one object of the outer class: an object it needs is passed to it.
Two classes can each have an inner class of the same name (`DrawOp.Text`, `Doc.Text`).

## Data classes

`data` declares a class that is all about the fields in its header:

```ww
data Point(val x : int, val y : int)

val p = Point(1, 2)
println(p)                     // Point(x=1, y=2)
p == Point(1, 2)             // true: equal when the header fields are (=== still tells them apart)
p.copy(y = 9)                // Point(x=1, y=9): a new object with some fields changed
val (x, y) = p               // comes apart into its header fields, in order
```

Every entry of the header is a field (`val` or `var`). Otherwise it is an ordinary class: it
can have a body, default values, a superclass, interfaces and static members, and an `==`,
`toString` or `copy` written in the body replaces the one it would be given. Fields declared
in the body take no part in equality or printing. Objects of an ordinary class are only equal
to themselves.

A data class is extended only by a data class, whose header starts with its parent's fields
and passes them up; each has its own `==`, `hashCode`, `toString`, `copy` and parts, and `==`
needs the same class on both sides:

```ww
data Point3(val x : int, val y : int, val z : int) : Point(x, y)
Point3(1, 2, 3) == Point(1, 2)          // false: another class
```

## Value types

`value` declares a data class whose values are what they hold: they have no identity, and
change only through the place that holds them.

```ww
value Point(val x : int, val y : int) {
    op +(o : Point) : Point => Point(x + o.x, y + o.y)
}
value Rect(val origin : Point, val width : int, val height : int)

val p = Point(1, 2)
p + Point(3, 4)              // Point(x=4, y=6)
p == Point(1, 2)             // true; === is an error: there is no identity to compare
p.copy(x = 5)                // Point(x=5, y=2), the way to a changed value
val r = Rect(p, 10, 20)      // holds its Point in place
r.origin.x                   // 1
```

Everything a data class has, a value type has: printing, `==`, `copy`, coming apart, a body
with methods, properties and fields worked out from the header, and interfaces. It extends no
class, and no class extends it. A field is given its value when the value is made, in the
header or where it is declared in the body; a `var` field changes only through a place (below).
A value is kept in its type's fixed layout, each field at a set place; one value type holds
another in place, so it cannot hold itself except where that field may be null. Where a value
is kept depends on its size, and the program sees no difference:

- **A value of at most 8 bytes that holds no object** (`value Rgba(val argb : int)`, a
  `Meters` of one `float`, a few `bool`s) is kept in the value itself, as an `int` is: making,
  passing and keeping one allocates nothing.
- **A field of a larger value type** in an object of a class is kept inside the object: a
  component's `bounds` is 32 bytes of the component, given a new value by copying the bytes in,
  or by building the new one there (`bounds = Rect(x, y, w, h)`). So is one whose type is worked
  out (`var bounds = other.bounds`), and one that may be null (`var damage : Rect? = null`),
  which marks null in its slot. An object made before such a field's value type exists keeps
  its value in a box.
- **Anywhere else** a larger value is kept in a box of its own, one allocation of 56 bytes for a
  `Point` where an object of a class takes 80.

A list made to hold values keeps them one after another, each at its own width: a
`List<Point>` 16 bytes a point in one block of memory, a `List<int>` or `List<float>` 8 bytes
an item, a `List<bool>` one byte; a `List<int?>` or `List<Point?>` the same, with a bit per
item for null. Nothing about the list changes for the program: every list function works on it,
and an item read from it is a value as any other.

```ww
val pts : List<Point> = []
pts.add(Point(1, 2))         // written straight into the list: no Point is made on its own
pts.add(0, Point(0, 0))      // the same, at a position
pts[0].x                     // read where it is
pts.sortBy { it.x }          // each key worked out once, each point moved once
val list : List<any> = pts
list.add("text")             // an error: a List<Point> keeps only points
```

A value changes through the place that holds it: a `var` variable, a `var` field of an object,
an item of a list, or a lambda's parameter. Its `var` fields are assigned there, and its
`mutating` methods, which may change `this`, are called there. Nothing else that held the same
value sees the change: values are copied, not shared.

```ww
value Ball(var x : float, var dx : float) {
    mutating fun move() { x += dx }
    fun moved() : Ball => Ball(x + dx, dx)
}

var b = Ball(0.0, 1.5)
val before = b
b.x = 10.0                   // b changes; before is still Ball(x=0.0, dx=1.5)
b.move()
val balls : List<Ball> = [Ball(0.0, 1.0), Ball(5.0, -1.0)]
balls[0].move()              // the item, where it is in the list
balls.forEach { it.move() }  // every item, where it is
balls[1] = balls[1].moved()  // the new ball built in the item
balls.replaceAll { it.moved() }   // each item replaced by a moved copy, built where it was
val first = balls[0]
first.move()                 // an error: first is a val, not a place
```

Reading a value does not copy it where nothing can change it meanwhile: `pts[i]`, a loop's
item and a lambda's `it` are read where they are in the list when the checker sees that
nothing which may remove, insert, sort or replace items of such a list runs while they are in
use. In use means: for an item used at once (`pts[i].x`, `f(pts[i])`), its statement; for one
kept in a variable, the loop it is in, or the whole function when it may outlive the loop. A
`sortBy` after a loop leaves the loop's reads alone. A value kept in a field of an object is
read where it is the same way, judged by the whole function, except where nothing at all runs
between the read and its use: a field of it read at once (`box.p.x`), or the field given back
by a return, alone or as either side of `a ?: b` or `c ? a : b` (G70). Otherwise, and wherever a value is kept
(in a field, a list, a variable a lambda holds), it is copied. The program sees no difference
but the time and the memory; with `WW_COPY_READS=1` every read is a copy, for testing that.

`forEach { }`, `forEachIndexed { }` and `onEach { }` hand the lambda each item where it is, so a
change made through `it` changes the item, as in a parallel section; a lambda that may change a
list of the item's type, or gives `it` to a variable outside itself, is given a copy instead. On a
list that may hold null, `it?.move()` and `pts[i]?.move()` pass by the null items and change the
others where they are. `filter`, `map`, `count`, `any`, `sumOf`, `first` and the like read the
items where they are too, within a fifth of the loop written out by hand, unless the lambda may change a
list, keeps the item or gives it back (then each item is copied, as it is handed over); what
`first` and `find` give is a copy.

Larger values kept in variables, arguments and results without a box come in the rest of M6.6
([value-lists.html](../value-lists.html)).

## Taking values apart

`val (a, b) = value` declares a variable for each part of a list or of a data object, and
`_` skips a part. The same works for the variable of a `for` loop:

```ww
val (low, high) = minMax(readings)          // a function returning [low, high]
val (_, second) = ["a", "b", "c"]
for (name, score) in [["Ann", 3], ["Bo", 5]] { ... }
for (key, value) in settings { ... }               // a map's entries
```

Asking for more parts than there are is an error.

`a to b` makes a `Pair`, two values that travel together; `Triple(a, b, c)` holds three. Both
are data classes, with `first`, `second` (and `third`), and come apart like any other:

```ww
val entry = "width" to 200               // Pair("width", 200)
val (key, value) = entry
tabs("General" to general, "Advanced" to advanced)
```

## Enums

An enum is a type with a fixed set of values, its entries:

```ww
enum Way { up, down, left, right }

Way.left.name            // "left"
Way#.name                // "Way": `#` gives a class (see Reflection)
Way.left.ordinal         // 2: its place in the list
Way.entries              // [up, down, left, right]
```

An entry prints as its name, entries are compared with `==`, and no others can be made. An
entry can have any name but `entries`, even `name` (`SortKey.name` is then that entry, and
`SortKey.size.name` still the name of the entry `size`).

`entries`, `name` and `ordinal` are only spoken for inside an enum. A member of an enum with
one of those names clashes with what the enum is given and is an error, unless it says
`override` and keeps the shape of what it replaces, a property of the same type:

```ww
enum Level {
  low, mid, high, hidden
  override val name : string
    get() => "level " + super.name
  static {
    override val entries : List
      get() => super.entries.filter { it != hidden }
    fun all() => super.entries
  }
}
```

Inside the enum, `super.entries`, `super.name` and `super.ordinal` are the ones every enum is
given, whatever has been put in their place. From outside there is only `Level.entries`: what
the enum chooses to show. Like
a class, an enum can have a header, fields, methods, properties and static members; the
entries come first, with their arguments:

```ww
enum Planet(val mass : float, val radius : float) {
  mercury(3.303e23, 2.4397e6),
  earth(5.976e24, 6.37814e6);

  val gravity : float
    get() => 6.673e-11 * mass / (radius * radius)
  fun heavierThan(other : Planet) : bool => mass > other.mass
}
```

**Where the destination is declared as the enum, an entry can be written by its bare name**,
because there it can mean nothing else:

```ww
var t : Way = up                    // a variable or field of that type, declared or assigned
t = down
if t == left { ... }                // the other side of == or !=
fun turn(way : Way) : Way {         // a parameter, and a function's result
  return when (way) {               // the branches of a when on such a value
    up -> right
    else -> up
  }
}
turn(left)
cell(label, fill = horizontal)      // by name too: the parameter says which enum
```

With no such destination the full name is needed: `val x = up`, `println(up)` and
`items.add(up)` are errors, since nothing says which enum is meant. They are found when the
program is checked, unless the function called, or the type of its parameter, is known only
when it runs. A name that already means something (a variable, a member of the class, a
global) keeps that meaning, so the bare name of an entry is only ever tried last. The
destination decides, so two enums may share entry names. For an argument, the name is settled
as it reaches the parameter, and a name that is not an entry of the parameter's enum is an
error there.

**Every `when` over an enum, an enum class, an enum interface or a bool covers every kind**
(and `null`, for one that may be null) or has an `else`, whether it gives a value or not.

## Enum classes

`enum class` is a fixed set of kinds, Kotlin's `sealed class`: the classes and objects that
extend it, in its braces or outside them in the same file only. `enum interface` is the same
for an interface. A kind can be written by its bare name wherever the enum class is expected,
as an enum's entries can:

```ww
enum class Event {
  class Click(val x : int, val y : int) : Event()
  class Key(val code : int) : Event()
  object Close : Event()
}

fun describe(e : Event) : string => when (e) {     // every kind, or an else
  is Click -> "click at ${e.x},${e.y}"
  is Key -> "key ${e.code}"
  Close -> "close"
}
val first : Event = Click(1, 2)
```

An enum class is only made as one of its kinds. Kotlin's `enum class Color { RED, GREEN }`, a
list of entries, is an `enum` here, and the error says so; `sealed` is not a word.
