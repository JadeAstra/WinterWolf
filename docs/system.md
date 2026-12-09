# Streams, processes, sockets and foreign functions

## Readers, writers, processes and sockets

Anything here that waits is an ordinary call, and the same one everywhere:

- on a thread it blocks that thread, and the others go on;
- in a task on the main thread it sets the task aside, and the event loop goes on;
- on the main thread outside a task it blocks the main thread.

That holds for a `FilePath`'s `readText`, `writeText` and the like as well. (A socket's reads and
writes block their thread wherever they run.)

**A `Reader`** reads, and **a `Writer`** writes, a piece at a time, bytes and text alike (D119).
Each reads ahead or writes through a buffer of its own, so there is nothing to wrap it in.

```ww
FilePath("log.txt").reader().use { input ->              // use closes it afterwards
  while (true) { val line = input.readLine(); if (line == null) { break }; handle(line) }
}
FilePath("out.txt").writer(append = true).use { it.println("one more line") }
FilePath("big.csv").useLines { lines -> lines.filter { it.startsWith("2026") }.count() }
```

| | |
| --- | --- |
| `Reader` | `readLine()` (null at the end), `readLines()`, `forEachLine { }`, `lineSequence()`, `useLines { }`, `readText()`, `read(count?)` (bytes; null at the end), `readBytes()`, `close()`, `use { }` |
| `Writer` | `write(text or bytes)`, `println(x)`, `println(x)`, `newLine()`, `append(x)`, `flush()`, `close()`, `use { }` |

Both take a `Charset` (`path.reader(Charset.utf16le)`), UTF-8 if none is given. A line read
lazily, through `lineSequence()` or `useLines`, that fails throws an `UncheckedIOException`,
its `cause` the `IOException`, since a sequence's lambda cannot throw a checked one.

**A process** is another program started from this one (D91):

```ww
val result = Process.run("git", "status", "--short", directory = project)   // to its end
if (result.exitCode == 0) { println(result.output) } else { println(result.error) }

val python = Process("python", "-u", "server.py", error = toOutput)
python.input.println("{\"cmd\": \"ping\"}")                 // what it reads
println(python.output.readLine())                             // what it writes
python.kill()
```

`Process(command..., directory, environment, input, output, error, charset)` starts one: the
command as separate words or one list; `environment` a map of variables added to this
program's own (null takes one out); `input`, `output` and `error` each `pipe` (the default),
`inherit` (the same place as this program's own), `discard`, or a `FilePath` to read from or
write to, and for `error` also `toOutput`, into the output. Written bare, they need no
`Stream.` in front. A started program has `input` (a `Writer`), `output` and `error`
(`Reader`s), each there when it is a pipe; `waitFor()` (the exit code), `waitFor(timeout)`
(null if it is still running), `exitCode` (null while it runs), `isAlive`, `pid`, `kill()`.
Started with `stoppable = true`, in a process group of its own, it can be asked to end with
`stop()`, as the system asks at shutdown: SIGTERM on Linux, Ctrl-Break on Windows. A program with
exit hooks (`Program.onExit`, in concurrency.md) runs them first; `waitFor(timeout)` then
`kill()` is the usual way to end one that does not. Ctrl-C at the console no longer reaches a
program so started.
`Process.run(...)` takes the same arguments, runs the program to its end, reading its output
and errors at the same time, and gives a `ProcessResult`: `exitCode`, `output` and `error` as
text. Its input is `discard` unless another is given. `Process.currentCommand()` is what
started this program, so that it can start another of itself.

**Sockets** are TCP connections (D120):

```ww
Socket("example.org", 80).use { socket ->                  // or Socket().connect(host, port, timeout = 5.seconds)
  socket.writer.write("GET / HTTP/1.0\r\nHost: example.org\r\n\r\n")
  println(socket.reader.readLine())
}

val server = ServerSocket(8080, bindAddress = "127.0.0.1")   // port 0: the system picks one, see localPort
while (true) {
  val client = server.accept()                             // a Socket
  thread { serve(client) }
}
```

`reader`, `writer`, `close()`, `isClosed`, `localPort`, `remoteAddress`, `port`,
`readTimeout` (how long a read waits, a `Duration`; past it the read throws a
`SocketTimeoutException`), `shutdownOutput()`. Closing a socket, reader or writer that a
thread is waiting on gets that thread out, with an `IOException`, which is what every failure
to read, write, connect or start a program is.

## Foreign functions

A program can call a function of a library of the system's (a DLL on Windows, a shared library
on Linux) with whole numbers, pointers and text, and read and write the structures it takes in
blocks of native memory (M8):

```ww
val kernel32 = Library("kernel32")                 // loaded once; an IOException if it is not there
val getPerformanceInfo = kernel32.function("K32GetPerformanceInfo", [CType.pointer, CType.int32], CType.int32)
Memory(104).use { info ->                          // native memory, all zero
  info.putInt32(0, 104)
  if (getPerformanceInfo.call(info, 104) != 0) { println("commit:", info.int64(8) * info.int64(80)) }
}
println(Foreign.lastError)                           // GetLastError, read at once after the call (errno on Linux)
```

- `library.function(name, params, result)` finds a function, an `IllegalArgumentException` where
  there is none, and `call(...)` calls it. The types are `CType.int8` to `int64` and their
  unsigned forms, `pointer` (a `Memory`, an address or null), `wideString` and `utf8String`
  (text handed over with a 0 after it, for the length of the call) and `void` for no result.
  Results come back as an `int` cut to their type. Floats are not passed yet.
- A **`Memory(size)`** is read and written at offsets as `Bytes` is (`int32`, `uint16`, `int64`,
  `pointer`, `putInt32`..., `bytes`, `string16`, `putString16`, `string8`), and every access is
  checked against its size. `address` is where it is, so a pointer the system gave back into it
  is an offset: `pointer - memory.address`. `use { }` or `close()` frees it; one nobody closed is
  freed when the collector finds it unused.
- While a foreign function runs, the program's other threads go on.
- What a foreign function does with what it is given is not checked: a wrong declaration or a
  bad pointer can end the program, as it would in C. A sandbox refuses all of it.

A **`ForeignCallback`** is an address foreign code can call, which runs a function of the
program: a comparator for `qsort`, what `EnumWindows` calls for each window.

```ww
val numbers = Memory(8 * 3)
for (i in 0 ..< 3) { numbers.putInt64(8 * i, [30, 10, 20][i]) }
val byValue = ForeignCallback([CType.pointer, CType.pointer], CType.int32) { a, b ->
  val x = numbers.int64(a - numbers.address)     // each pointer is a place in the memory
  val y = numbers.int64(b - numbers.address)
  x < y ? -1 : x > y ? 1 : 0
}
Library("msvcrt").function("qsort", [CType.pointer, CType.int64, CType.int64, CType.pointer])
  .call(numbers, 3, 8, byValue)                  // a callback is passed for a pointer
byValue.close()                                  // once nothing will call it any more
```

- It takes numbers and pointers, at most 8, each given to the body as an `int` cut to its type,
  and gives one: the number the body gives, a `bool` as 1 or 0, nothing as 0. The body takes as
  many arguments as there are parameters, checked as the callback is made.
- It runs on the thread that made the foreign call it arrives in, while that call waits. Arriving
  on any other thread (one the system calls a console handler or a signal on, one the foreign code
  started) it ends the program with a message naming where the callback was made, rather than what
  C leaves undefined; so does one called after `close()`, unless another callback has taken its
  place by then.
- An error its body does not catch never goes into the foreign code's frames: it is reported as a
  thread's is (to `Program.onUncaughtError`, or reported and the exit code 70) and the callback
  gives 0. `exit()` in a body ends the program there, its exit hooks first.
- A program has 256 open at once at most, and the 257th is an `IllegalStateException` that says
  what to do: write `ForeignCallback.slots = 512` (or `1024`) in the program's code, with a
  number. `ww build` reads it there, and keeps that many in the program it makes; a program that
  makes no callback keeps none (each 256 is about 20 KB). On Linux a built program keeps the parts
  a callback's come after too (`cmake/left_out.ld`), since only the end of its code can be cut.
- A call through one costs about 0.1 µs (100,000 calls from `qsort`, a body that adds one). No
  memory is made executable for it: the addresses are a table of small functions compiled into
  `ww`. A sandbox refuses it.
