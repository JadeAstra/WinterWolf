# Reflection and annotations

## Reflection

`#` after a name or a value gives a class, a `Class` (D48): `Image#` is the class named Image,
`x#` the class of the object x, `Box<int>#` the class with type arguments, and `int#` and
`[1, 2]#` the built-in types. It binds as tightly as a dot, so `user.address#` and `items[0]#`
mean what they look like, and a list of classes reads `[Circle#, Square#]`.

```ww
class Person(val name : string, var age : int) {
  fun greet(other : string) : string => "hello $other"
}

val p = Person("Ann", 17)
p# == Person#                       // true
Person#.fields                      // [name : string, age : int]
Person#.field("age")!!.set(p, 18)   // p.age is 18
Person#.method("greet")!!.call(p, "Bob")   // "hello Bob"
Person#.constructors[0].call("Cy", 40)     // a new Person
```

A class has `name`, `superclass`, `interfaces` (those an `extend` fitted it to included),
`typeArguments`, `kinds` (an enum class's, D39), `fields`, `methods`, `constructors`,
`annotations`, and `field(name)`, `method(name)` and `annotation<T>()` to find one; and
`isInstance(x)`. Its members are those it inherits too, those of the classes above first. A
field has `name`, `type`, `isMutable`, `get(obj)` and `set(obj, value)`; a method `name`,
`parameters`, `result` and `call(obj, ...)`; a constructor `parameters` and `call(...)`. A
property is a field, and reading or setting it runs its getter or setter. A class's own
static members are listed apart, as Kotlin lists a companion's: `staticFields` and
`staticMethods`, found with `staticField(name)` and `staticMethod(name)`, read, set and called
with no object (`get()`, `call(null, ...)`), each saying `isStatic`. Of a method with several
forms, `method("scale", float#, float#)` gives the one with those parameters (G44).

**Only what the code may use is listed** (D38): a class's private members are listed to its
own code and to no other, as the access words say anywhere. **What a method called by its name
throws arrives wrapped** in an `InvocationTargetException`, Java's name, the original in
`cause` (D49); it is checked, so the code calling by name handles it, or says it throws it. A
call the member cannot take (too few arguments, one of the wrong type, an object of another
class) is an `IllegalArgumentException` of its own.

**A class is found by a name only among those the program lists** (D50):
`Class.namedFrom(json["kind"], [Circle#, Square#])` gives the one named so, or null. There is no
lookup by a name alone, so a name read from a file can only reach what the program allowed, and
the compiler knows every class reflection can reach. A built program keeps a class's
descriptions only where a `#` may reach it: for `x#`, the classes of the type `x` has, those
below and above them, and those its type arguments name (every class for an `any`); its
methods and constructors only where they are asked for, as `x#.methods`, or `methods`,
`method` or `constructors` asked of a Class passed on.

`x.class`, `Image.class` and `Image.className` are gone, for `x#`, `Image#` and `Image#.name`;
`class` may be a member's name (`token.class`), and `type(x)` is gone for `x#.name`. Null has a class
as well, as Python's `NoneType`: `null#` is the built-in class `null`, so `x#.name` is `"null"` when `x` is. A type as the
program runs is always a `Class`: `items.itemType`, `map.keyType` and `map.valueType` give one, as
do `Box<int>#.typeArguments` and a field's `type`, so `items.itemType == int#` (D162).

**Where a class comes from** is its `origin` (D184): `"ww"` for the built-in types and the
standard library's classes (`List#.origin`, `Deck#.origin`), a library's name for its classes
(`Button#.origin` is `"Jade"`), and the program's name, `Program.name`, for the program's own.
So a program's `Range` and the built-in one, both named `"Range"`, are told apart by it.

**Functions and classes handed around as values.** `parametersOf(f)` lists a function's
parameters, each a `FunctionParameter` with `name`, `type` (as written, `"float"`, `"Point?"`)
and `isOptional`: the types are kept for a public function declared at the top of a file and
for a name's forms, and are null for others (a lambda's, a private function's); a function not
written in WinterWolf gives null. `callFunction(f, args)` calls one with its arguments in a
list, and `asClass(x)` gives the class a value is when the value is a class itself (`Point`
handed on as a value), null for anything else. Lykos's imports of WinterWolf code are made of
them (docs/lykos.md).

```ww
fun scale(x : float, times : int = 2) : float => x * times
parametersOf(scale)!!.map { it.type }   // ["float", "int"]
callFunction(scale, [1.5, 4])           // 6.0
val handed : any? = Person
asClass(handed)?.name                   // "Person"; asClass(p) is null
```

## Annotations

An annotation is declared like a class, with the values it holds in its header, and written
with `@` on a class, a function, a field or a parameter (D153):

```ww
annotation JsonField(val name : string = "", val optional : bool = false)

class User(@JsonField("user_id") val id : int, val name : string)

for (f in User#.fields) {
  val json = f.annotation<JsonField>()
  println(json?.name ?: f.name)       // user_id, then name
}
```

What it is given is checked as a call to it is, and has to be known when compiling: numbers,
text, a class (`Box#`), an enum's entry, another annotation, or a list of those. Annotations are
data: they compare and print by their values (`JsonField(name="user_id", optional=false)`), and
nothing is made from them but what reflection reads. Kotlin's annotations for the JVM are errors
that say what WinterWolf writes in their place: `@Synchronized` a `Lock`, `@JvmStatic` the
`static { }` block, `@Throws` `throws`, `@Volatile` and `@Suppress` nothing.
