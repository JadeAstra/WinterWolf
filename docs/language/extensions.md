# Extension functions

A function can be added to a type from outside, to a class of your own or to a built-in
type. It is declared with the type in front of its name, and called like a method:

```ww
fun Shape.describe() => "$name of area ${area()}"    // bare names are the shape's members
fun string.shout() => upper() + "!"
fun int.isEven() => this % 2 == 0
fun List.second() => this[1]
fun string?.orEmpty() => this == null ? "" : this    // with ?, null takes it too
fun any.tag() => "<" + this + ">"                    // every value

Shape("dot", 1, 1).describe()        "hi".shout()        4.isEven()        null.orEmpty()
```

A property is added the same way, with a getter and no field: read without brackets, as a
member property is. Either may have type parameters, written before the type, and the type may
name what it holds:

```ww
val int.seconds : Duration
  get() => Duration(this, 0)
val <T> List<List<T>>.indices2D : ListCells<T>    // the standard library's, on a list of lists
  get() => ListCells(this)
fun <T> List<T>.middle() : T => this[size / 2]

5.seconds        [[1, 2], [3]].indices2D        ["a", "b", "c"].middle()
```

Inside, `this` is the value the function was called on. The types are a class, an interface,
an enum, or `int`, `float`, `Number`, `string`, `bool`, `List`, `Map`, `Range`, `Function`,
`Bytes` and `any`. A member of the same name always comes first, so an extension cannot change what
a type already does. An extension function is in reach where a name of its folder is: in its
folder and in the files that import it, with the access words; the standard library's are
everywhere, and a program's own come before them. Two in reach of one file with one name,
receiver and parameters are an error (D187), at the declaration if the file has it, or else at
the import that brings in the second: nothing written could say which a call means. A call runs
the one in reach of the file it is written in, also where it is found as the program runs
(D188): two libraries may each give `string` a `shout()`, each called by its own files, and the
standard library's functions call their own whatever a program declares. Which class's runs is
told by the value's class, as for a method.

**`extend`** fits a class someone else wrote to an interface of yours. Names that differ are
bridged by getters in it, and the interface's methods the class lacks are written in it as
`fun`s (D186); nothing the class has is replaced. A class that lacks something the interface
asks for is an error at the `extend`. It may also add fields to the class (D157), with or
without an interface, shown below.

```ww
interface Weighed { val weight : int; val name : string }
extend Person : Weighed                  // Person has both already
extend Car, Truck : Weighed {            // several in one line
  val name : string
    get() => model
}
val loads : List<Weighed> = [Person("Ann", 60), Car("Mini", 1200)]

interface Shape { fun area() : float }
extend Rect : Shape {
  fun area() : float => width * height   // the interface's method, written for Rect
}
```

A `fun` in an `extend` is one of the interface's methods, with its parameters (as the extend
gives a generic interface its types: `Keeper<string>`), and gives what that gives. It is
written without `override`, since the type has none to replace. A function the interface does
not ask for is an extension function instead (`fun Rect.perimeter()`).

An `extend` holds where its folder's names do, as an extension function does. The same one
twice is one; two that say different things are an error, and so are two from different
folders, each with getters or funs, anywhere in the program (D187, D188): a value fits an
interface in one way, whichever file made it fit. A class written in the program
itself implements the interface instead.

An `extend` may add fields to a class (D157): `var` or `val`, each with a starting value, which
is made for each object the first time its field is read. Every object of the class and of the
classes below it has them, where the extend is in reach; they are kept beside the object, not
in it, so the class and the code compiled for it stay as they are, and they go when the object
does. They are not for a value type, a data class, an enum, an interface or a built-in type,
whose objects are made and compared by their own fields, and a name the class has is not
replaced. The funs of an extend of the class read them by bare name, as fields.

```ww
extend Button {
  var tag : string? = null
  var clicks = 0
  val notes : open List<string> = []     // a list of its own for each button
}
ok.tag = "primary"
ok.clicks++
println(ok.tag, cancel.tag)                // primary null
```

A built-in type is fitted the same way (D185): `int`, `float`, `string`, `bool`, `char`, `byte`,
`Bytes`, `Range`, `List`, `Map` and `Set`. Written with what it holds, the extend is for those
collections only: `extend List<int> : Totalled` fits a list made to hold ints, and not a
`List<any>` that happens to hold them; `List` alone fits every list. Its members are then the
type's own too, so `"abc".weight` and `[1, 2].total` read them, and `string#.interfaces` lists
them.

```ww
extend string : Weighed {
  val weight : int
    get() => size
}
extend List<int> : Totalled {
  val total : int
    get() => sum()
}
extend string : Shape {
  fun area() : float => size * 1.0
}
val loads : List<Weighed> = ["crate", Car("Mini", 1200)]
```
