# Errors

```ww
class NotFound(what : string) : Exception(what + " not found")

try {
  throw NotFound("key")
} catch (e) {
  println(e.message, e is NotFound)
}
```

Only a `Throwable` is thrown, in Java's tree, which Kotlin code uses (D35). It has a `message`,
which may be null, and the `cause` it came from, if any. Errors that came while it was on its
way are set aside for it in `suppressed`, as Java keeps them: `addSuppressed(e)` adds one, and
an uncaught error shows them under its trace.

- **`Error`** is what the VM cannot go on from: `StackOverflowError`, `OutOfMemoryError` (a
  list, a string or a buffer larger than the system can give; the program can catch it and go
  on), `AssertionError` from `assert`, `NotImplementedError` from `TODO()`.
- **`Exception`** is everything else. `RuntimeException` and the classes under it are mistakes
  in the program: `ArithmeticException` (division by zero, an int that does not fit),
  `IndexOutOfBoundsException`, `NullPointerException` (`!!` on null), `ClassCastException`,
  `IllegalArgumentException` (`require`), `NumberFormatException`, `IllegalStateException`
  (`check`, `error()`), `UnsupportedOperationException`, `NoSuchElementException`,
  `ConcurrentModificationException`, and `InterruptedException` and `CancellationException`, so
  that waiting needs no `try`. The program's own errors usually extend one of these.
- **Every other `Exception`** is checked: `IOException`, `TimeoutException`,
  `ExecutionException`, and a program's own class extending `Exception`.

The VM's own errors are of these classes; an uncaught one prints its class, its message and a
stack trace, and the program exits with code 70.

A `catch` can be for one class, and several can follow a `try`, tried in order; what none of
them takes carries on outwards, and one that an earlier clause already takes is an error. A
bare `catch (e)` takes every `Exception`, and not an `Error`, which is caught only where it is
named, `catch (e : Error)` or `catch (e : Throwable)` (D151). A `finally` block runs however the
`try` is left: at its end, by an error, or by `return`, `break` or `continue`.

```ww
fun load(path : string) : Config? {
  val file = open(path)
  try {
    return parse(file)
  } catch (e : NotFound) {
    return null
  } catch (e) {                 // any other Exception
    log("cannot read $path: $e")
    throw e                     // what parse could throw, of the Exceptions: no more
  } finally {
    file.close()                // runs in every case, after the value to return is worked out
  }
}
```

**Checked exceptions are worked out by the compiler** (D35). Nothing is written inside a
program: the compiler follows each checked exception from where it is thrown, through every
call, to where it is caught. It is an error only where one reaches something that cannot pass
it on:

- a lambda kept to be called later (a stored callback, a thread's or a task's body, a field of a
  function type): it may throw only what its type says, so it catches what it can meet;
- a method taking the place of another, a property's getter or setter taking the place of one
  above, or a class fitting an interface, an `extend`'s getters too: it throws no more than the
  one it replaces says (D51, D53);
- a static or lazy starting value, and a function used as a value, which throws what it writes;
- a library's public function, which says what it throws.

Reading a property calls its getter, and assigning it (`=`, `+=`, `++`) its setter: what they
may throw goes where a call's would. `x = v` reads nothing, so a getter is not called by it.

A function that calls a lambda it was given throws what that lambda throws, so
`paths.map { readText(it) }` needs nothing, and its caller handles the `IOException`. A `throw e`
of a catch clause's variable throws again only what the `try` could throw, of that class. At
the top of a script an uncaught exception is reported when it happens.

`throws`, after the result type, says what a function may throw, with `|` between several
(D54), and after `get()` or `set(v)` for a property's. It is required on a library's public
functions and on a method with no body; anywhere
else it is a check, an error if the body can throw anything else, and room for overrides to
throw what it names. A function type says it the same way:

```ww
fun fetch(url : string) : Bytes throws IOException | TimeoutException { ... }
interface Loader { fun load(name : string) : string throws IOException }
val onSave : () -> unit throws IOException = { file.writeText(text) }
```

**`use { }`** runs its block on something to close, and closes it afterwards, however the block
ends: `FilePath(p).reader().use { it.readText() }` (D113). Where the block fails and `close()` then
fails too, the block's error goes on, with `close()`'s set aside in its `suppressed`. It is for an `AutoCloseable`, which the
standard library's streams and sockets are; a class of someone else's that has a `close()` is
fitted to it with `extend`. Like the other functions taking a lambda, it is copied in where it
is called. `AutoCloseable.close()` may throw an `IOException`, as Java's `Closeable` does, and a
class's own `close()` may throw less: `use` throws what the block throws and what the `close()`
of the object's own type throws (M6.7, 8.5i), so a stream's `use` needs no `try` for its
closing, and one on any `AutoCloseable` does.
