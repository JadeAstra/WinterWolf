# Doing several things at once

A program has five ways of having more than one thing in hand: **tasks**, functions that can
stop in the middle to wait for something and go on later without holding a thread; the
**event loop**, which runs small jobs one after another on the main thread; **threads**,
which share everything and take turns; **workers**, which share nothing and run on other
cores; and **parallel sections**, where every core works on the items of one list. Reading
and writing are written the same way in all of them. `examples\watch.ww` and
`examples\questions.ww` use them together.

**When a program ends.** A program is over when its script has run to the end, every thread
that is not a daemon has finished, and the event loop has nothing left to wait for: no job,
no timer that has not been cancelled, no reading or writing still going on. An error that
nothing catches ends the program if it happens in the script or in a job of the event loop;
on another thread it ends that thread, with a report, and the program goes on.

**A time says its unit.** Every wait takes a `Duration`, never a bare number:
`16.milliseconds`, `1.5.seconds`, `2.minutes`, `250.microseconds`, `3.days` (D90). Durations
add, subtract, multiply and divide, compare and sort, read back as `inMilliseconds`,
`inSeconds` and the rest (or `inWholeMilliseconds`), and print as Kotlin prints them: `1.5s`,
`1m 30s`, `16ms`. `Thread.sleep(100)` is a compile error that says to write
`100.milliseconds`.

**Moments and calendars.** An `Instant` is a moment (`Instant.now()`, `path.lastModified()`),
kept in UTC. `LocalDate`, `LocalTime` and `LocalDateTime` are a day, a time of day and the two
together as the system's time zone shows them, named and written as java.time has them:
`LocalDateTime.now().format("yyyyMMdd-HHmmss")` with Java's pattern letters, `instant.toLocalDateTime()`
and `local.toInstant()`, `LocalTime.now().copy(nanosecond = 0)` printing `14:30:05`. A sandbox's
zone is UTC.

**Dates moved and read.** As java.time moves them: `plusDays`, `plusWeeks`, `plusMonths`,
`plusYears` and their `minus` forms on a date (a month on from January 31 is February's last day),
the same down to `plusNanoseconds` on a `LocalDateTime`, and round the clock on a `LocalTime`;
`withYear`, `withMonth` and `withDayOfYear`. The days Java's `TemporalAdjusters` find are methods:
`firstDayOfMonth()`, `lastDayOfMonth()`, `firstDayOfNextMonth()`, the same for the year,
`next(DayOfWeek.monday)`, `nextOrSame`, `previous`, `previousOrSame`, `firstInMonth`,
`lastInMonth` and `dayOfWeekInMonth(-1, DayOfWeek.friday)` (the last Friday). `daysUntil`,
`monthsUntil` and `yearsUntil` count the whole days, months and years to another date, as
`ChronoUnit.DAYS.between` does; `date.atTime(9, 30)` and `atStartOfDay()` add a time. `parse`
and `parseOrNull` read ISO 8601 as `toString` writes it, or text by the pattern letters `format`
writes with: `LocalDate.parse("20261106", "yyyyMMdd")`,
`LocalDateTime.parse("6 Nov 2026, 14:30", "d MMM yyyy, HH:mm")`. A year is -999999999 to
999999999; a date moved past that is an `ArithmeticException`. `tools/dates/check.sh` compares
37,600 moves and 1,155 parses with Java's.

**Time zones.** `TimeZone.of("Europe/Oslo")` is a zone of IANA's database. On Linux and the other
Unixes it is the system's own copy, the files of `/usr/share/zoneinfo` (or `$TZDIR`), read by
WinterWolf itself. Windows' own copy, the ICU in Windows, can be years old (2022g on a Windows 11
updated in December 2026), so ww.exe carries IANA's database (26 KB, refreshed with
`ww tools/tzdata/make.ww`) and uses it there unless ICU's is as new; a Unix with no zoneinfo
folder uses it too. `TimeZone.dataSource()` says which: `"files"`, `"icu"` or `"carried"`.
`instant.toLocalDateTime(zone)` and `local.toInstant(zone)` go between moments and the
zone's calendar; a time the clocks skip is taken as the same time after the skip, one they pass
twice as the earlier (`zone.offsetsAt(local)` gives none, one or two offsets). `offsetAt`,
`isDaylightTime`, `nextTransition` and `previousTransition` answer for a moment; `TimeZone.system()`
is the system's zone (UTC in a sandbox, which still reads the database), `TimeZone.availableIds()`
its names and `TimeZone.dataVersion()` the database's version. `zone.canonicalId` is the zone's
own name where it was made with another (a link: `TimeZone("US/Eastern").canonicalId` is
`"America/New_York"`), as the database ww carries has its links. Fixed offsets are zones too:
`TimeZone("+05:30")`, `TimeZone("UTC-3")`; a `UtcOffset` prints as ISO 8601 does (`+01:00`, `Z`).

## Tasks

A task is a function that can set itself aside in the middle of a call and be taken up again
later, where it was. Code that asks one thing and then another, each answered through a
callback, reads from top to bottom:

```ww
// Something that answers later: prompt returns at once, and calls back with the answer.
suspend fun ask(question : string) : string => suspendTask { resume -> dialog.prompt(question) { answer -> resume(answer) } }

task {
  val name = ask("Name?")                 // the task is set aside here until the answer comes
  val colour = ask("Favourite colour, $name?")
  save(name, colour)
}
```

- `task { ... }` starts a task. It runs at once, as far as the first place it has to wait,
  and gives a `Job` of what the block returns (Kotlin's `async`): `then { }` runs with the
  result on the event loop, `get()` waits for it. An error the block does not catch is kept in
  the job, for `get()` to throw and `onError { }` to hear.
- `suspendTask { resume -> ... }` sets the task aside and hands the block a function to
  resume it with. Calling `resume(value)` gives the task its answer and takes it up again,
  there and then; `resume.fail(error)` raises an error in it instead. It is resumed once. If
  it is resumed before the block has returned, the task just goes on.
- `delay(time)` waits without holding the main thread.
- A function that may set a task aside is marked `suspend`, and is called like any other:
  there is no `await` at the call. It is called only where waiting is possible: from another
  suspend function, at the top level of the script, in the lambda given to `task`, `thread`
  or a pool's `submit` (their parameters have the type `suspend () -> ...`), and in a lambda
  that a function runs there and then, such as `map`, `forEach`, `let`, `apply` or a function
  of the program's own that only calls it, which may wait where that call may. Anywhere else
  the call is a compile error saying why and what to write: `'load' calls 'fetch', which may
  wait, so 'load' may wait too: mark it 'suspend fun load()', or run the call in a task of its
  own: task { fetch() }`.
- A task holds no thread while it waits, and is not tied to one: it goes on, on whichever
  thread resumes it.
- `Result` and `runCatching { ... }` are Kotlin's: `isSuccess`, `getOrNull()`,
  `exceptionOrNull()`, `getOrThrow()`, `getOrElse { }`, `onSuccess { }`, `onFailure { }`.

`examples\dots.ww` is a small game written as tasks, and `examples\bounce_tasks.ww`
animates balls with them.

Nothing waits where an answer is wanted at once: in a getter or a setter, `toString`, `==`,
`hashCode`, the making of an object, a static value, a sort's comparison, a parallel section
or a sequence's block. A suspend call there is a compile error saying so, and so is one in a
lambda kept to run later, where nothing would wait for it: one given to `EventLoop.post`, or
kept in a variable without a suspend type (`val step : suspend () -> unit = { ... }` has
one). An override is a suspend function when what it overrides is. Reading and writing files,
sockets and other programs' streams is not marked: in a task on the main thread it sets the
task aside while the work is done elsewhere, and anywhere else it waits on its thread.

A task can be set aside anywhere in the program's own code, however many calls deep. On a
thread that is not running a task, a suspend function simply waits on that thread. On the main
thread outside a task, a job's `get()` and a task scope run the event loop while they wait, so
that the tasks and timers they wait on go on; `suspendTask` there is an error when it runs,
because the main thread waiting would stop the loop that brings the answer.

**Jobs.** A `Job<T>` is a result to come, from `task`, `thread` or a pool, or made by hand as
`Job<T>()` and given its value with `complete(value)` or `fail(error)`:

| | |
| --- | --- |
| reading it | `get()` (waits; throws `ExecutionException` with the error as `cause`, or `CancellationException`), `get(timeout)` (`TimeoutException`), `getOrNull()`, `isDone`, `failed`, `isCancelled` |
| hearing of it | `then { value -> }`, `onError { error -> }`, both run on the event loop |
| ending it | `complete(value)`, `fail(error)`, `cancel(interrupt = false)`; with `interrupt = true` a task stops where it next waits, with a `CancellationException`, and a thread is interrupted |
| several | `Job.all(jobs)` is a job of all their results, in order; `Job.any(jobs)` of the first to succeed, failing with the last error if all fail |

**Task scopes.** The tasks and threads started in a scope are its own (Kotlin's structured
concurrency, M6.7): the scope ends only once all of them have, and where one fails, it cancels
the rest and throws that failure where it ends, so a `try` around it takes it.

```ww
val both = taskScope {
  val page = task { fetch(pageAddress) }
  val picture = task { fetch(pictureAddress) }
  page.get() + picture.get()
}
```

`task { }` and `thread { }` in the block start the scope's own; `add(job)` makes another job one
of them, a pool's `submit { }`. Where a job fails or the block throws, the scope cancels the other
jobs, waits for them, and throws the first failure as it was thrown, any later ones in its
`suppressed`; a cancelled job is no failure, and a scope that is cancelling starts nothing more.
The block itself goes on until it ends. `cancel()` cancels the scope by hand, which then throws a
`CancellationException`. What a scope may throw, the checker works out: what its block throws,
and what the blocks of its tasks and threads throw, counted where the scope ends, so that
`taskScope { task { file.readText() } }` throws an `IOException`, and a `try` around the
`task { }` inside does not take it.

## Sequences

A sequence gives its items one at a time, as they are asked for: nothing is worked out ahead
and nothing is kept, so a sequence can be endless (D98).

```ww
val squares = generateSequence(1) { it + 1 }.map { it * it }
println(squares.filter { it % 3 == 0 }.take(5).toList())      // [9, 36, 81, 144, 225]

val fibonacci = sequence {
  var a = 0
  var b = 1
  while (true) {
    yield(a)
    val next = a + b
    a = b
    b = next
  }
}
```

`sequence { }` runs its block as far as the next `yield` each time an item is asked for, on a
stack of its own that starts small and grows, so thousands can be alive at once. The block
waits nowhere but at `yield` and `yieldAll`; anything else that may wait is a compile error
there. A suspend function of `SequenceScope`'s own may yield for it.

| | |
| --- | --- |
| making one | `sequence { }`, `generateSequence(seed) { next }`, `generateSequence { next }` (until null), `sequenceOf(...)`, `emptySequence()`, and `asSequence()` on a list, a range, a set or a string |
| a new sequence, worked out as it is gone over | `map`, `mapIndexed`, `mapNotNull`, `filter`, `filterNot`, `flatMap`, `take`, `takeWhile`, `drop`, `dropWhile`, `onEach`, `distinct`, `distinctBy`, `+` |
| asking for the items | `toList`, `toSet`, `forEach`, a `for` loop, `first`, `firstOrNull`, `find`, `last`, `elementAt`, `count`, `any`, `all`, `none`, `fold`, `reduce`, `sum`, `sumOf`, `join` |

Each time a sequence is gone over, it starts again from the beginning.

## The event loop

```ww
EventLoop.post { refresh() }                    // run this on the main thread, soon; from any thread
val tick = EventLoop.every(1.seconds) { println("tick") }
EventLoop.after(5.5.seconds) { tick.cancel() }  // once, after a time
EventLoop.isLoopThread
```

There is one loop, on the main thread. It starts when the script has run to its end, and
runs the posted jobs and the timers one at a time. `post` is how a thread hands a result to
the main thread, which is where a window's contents have to be changed from. A script that
has something to do after the loop is idle calls `EventLoop.run()` itself.

**Microtasks.** `EventLoop.microtask { }` runs a job as soon as what runs on the main thread now
has ended: before the next posted job, timer or window event, after the microtasks already
waiting. The loop runs every microtask waiting, and those they queue, before each thing it runs
and before it starts, so those the script queues run before anything it posted. It is
JavaScript's `queueMicrotask`, which Lykos's promises are made on: a task resumed from a
microtask (`suspendTask { resume -> EventLoop.microtask { resume(value) } }`) goes on in that
same turn, as an `await` does. `EventLoop.runMicrotasks()` runs them by hand, for code that calls
into a script itself, as a browser does after each listener. Each runs under the sandbox it was
queued in; one that always queues another keeps the loop from anything else, as in JavaScript.

## Threads

```ww
val loading = thread(name = "loader") { load(file) }    // a Job of what the block gives
loading.then { shown = it }                              // on the event loop, when it is done

val worker = Thread("loader") { load(file) }           // made, and started by hand
worker.isDaemon = true            // a daemon does not keep the program alive
worker.start()
worker.join(timeout = 500.milliseconds)
Thread.sleep(250.milliseconds)
```

A wait ends at its time or a little after. One of 40 milliseconds or less is true to about a millisecond on every
system: on Windows, whose own clock ticks 64 times a second, a finer one is asked for while such a wait lasts.

An error nobody catches ends the thread it happens on, and the program goes on. A `Thread`
reports it there and then; `thread { }` gives it to its job, as `task { }` does, and a job's
error is reported only if nothing asks for it (by `get`, `then`, `onError` and the like), once
nothing can: when the job is collected, or as the program ends, with where it was thrown. Either
report makes the program's exit code 70 when it ends, as an error in the script itself does at
once.
`Program.onUncaughtError = { error -> ... }` takes them in place of the report, and the exit
code is then the program's own.

**Exit hooks** run as the program ends (the projects' needs plan, part 3):

```ww
val server = HttpServer(8080, router).start()
Program.onExit { server.stop() }                       // 10 seconds at most
val hook = Program.onExit(limit = 2.seconds) { log.flush() }
hook.remove()                                           // not run after all
```

They run at the end of the script (once the event loop has nothing left), at `exit()`, after an
error nothing caught, and when the system asks the program to end: SIGTERM, SIGINT (Ctrl-C) and
SIGHUP on Linux; Ctrl-C, Ctrl-Break, the console closed, logoff and shutdown on Windows. One
after another, in the order added, each on a thread of its own while the program's other threads
go on, so that a server can finish the answer it is giving. One still running after its `limit`
is left and the next is run; an error one throws goes to `onUncaughtError` or is reported, and
the next is run. Then the program ends, with the exit code it would have had: after a signal
128 + its number (143 for SIGTERM, 130 for SIGINT), on Windows 0xC000013A, as Ctrl-C gives. A hook
that calls `exit(code)` ends there and sets the code; the hooks after it still run. `exit()` on
another thread while they run waits for them, and a second signal ends the program at once.
Windows gives a program about 5 seconds once its console is closed, and at logoff and
shutdown, then ends it whatever its hooks are doing. A sandbox, a script and a worker add none:
their host ends them.

Threads share everything: a variable or an object is the same one on every thread. One
thread runs WinterWolf code at a time, and they change places at calls and at the ends of loop
bodies. So a thread never sees a list or a map half changed, and a race between threads can
give a wrong answer but cannot damage the program; but two steps that belong together are
not done as one unless a lock makes them so. WinterWolf code does not get faster on several cores:
threads are for blocking work and ported code, and workers and parallel sections use the
cores. What runs side by side is the waiting: a thread that is reading, sleeping or waiting
for a lock leaves the others free.

| | |
| --- | --- |
| `thread(name?, daemon?) { }` | starts a thread, and gives a `Job` of what the block returns; an error it does not catch fails the job and is reported |
| `Thread` | `Thread(name?) { task }`, `start()`, `join(timeout?)` (false if the time ran out), `isAlive`, `isDaemon`, `name`, `interrupt()`, `isInterrupted`; a class may extend it and override `run()` |
| on the running thread | `Thread.currentThread()`, `Thread.sleep(time)`, `Thread.interrupted()`, `Thread.yield()` |
| `Lock` | `useKey { }`: runs the block holding the key; no other thread holds it meanwhile, and it is given back however the block ends |
| `LockBox(value)` | data reached only with the key: `counts.useKey { it["clicks"] = 1 }` |
| `waitUntil(timeout?) { condition }` | inside `useKey`: gives the key back until the condition holds, checked again whenever another thread gives a key back. Java's `wait` and `notify`, with no notify to forget |
| `Channel<T>(capacity = n)` | items handed from one thread or task to another, in order: `send`, `receive`, `receive(timeout)`, `trySend`, `tryReceive`, `close()`, and a `for` over it until it is closed and empty. `Channel<T>.unbounded()` holds any number; capacity 0 makes each send wait for a receive |
| `Countdown(n)` | `countDown()`, `await(timeout?)`, `count` |
| `Atomic(value)` | `get()`, `set(v)`, `exchange(v)`, `compareAndSet(expected, v)`, `update { }`, and `increment()`, `decrement()`, `add(n)` on an int, each done in one step |

```ww
val jobs = Channel<() -> int>.unbounded()
val results = LockBox<List<int>>([])
repeat(3) { thread { for job in jobs { val done = job(); results.useKey { it.add(done) } } } }
```

`useKey` is inline, so a `return` inside its block leaves the function around it, the key
given back on the way out. A thread that has the key may take it again.

**Interrupting.** `thread.interrupt()` marks a thread. If it is waiting (in `sleep`, `join`,
`waitUntil`, a channel), the wait ends with an `InterruptedException`; if it is working, it
finds out when it asks `Thread.currentThread().isInterrupted`. That is how a job that runs
too long is stopped: it checks now and then.

**Thread pools** keep threads that take jobs from a queue:

```ww
val pool = ThreadPool(threads = 4)
val total = pool.submit { sum(numbers) }        // a Job
total.get(timeout = 2.seconds)                  // TimeoutException if it takes longer
total.cancel(interrupt = true)                  // and interrupt the thread working on it
pool.every(5.seconds) { autosave() }
pool.close()                                    // its threads keep the program alive until then
```

`after(delay) { }` runs a job once after a time, `closeNow()` cancels what has not started, and
`JobQueue(name)` is a pool of one thread, running its jobs in order.

Kotlin's and Java's names (`Future`, `CompletableFuture`, `Executors`, `BlockingQueue`,
`CountDownLatch`, `AtomicInteger`, `TimeUnit`, `synchronized`, `ReentrantLock`,
`startCoroutine`, `suspendCoroutine`) are compile errors that name what WinterWolf has in their
place.

## Workers

A worker is a second copy of the runtime, on a thread of its own, running a script of its
own. Unlike a thread it runs at the same time as the program that started it, on another
core: four workers do four jobs in the time one takes. The price is that a worker shares
nothing with the program, not a variable and not an object. The two exchange messages.

```ww
// In the program:
val worker = Worker("primes.ww")              // the script, next to this file
worker.onMessage = { count -> println("the worker found", count) }
worker.post({"upTo": 100000})

// In primes.ww. Worker.parent is the program that started it.
Worker.parent!!.onMessage = { job -> Worker.parent!!.post(countPrimes(job["upTo"])) }
```

- **The script** is named by a string written in the call itself. It is compiled into the
  program there, so a program built into an executable takes its workers with it. Its names
  are its own: it does not see the program's functions and variables, nor clash with them.
  It can `import` what it needs, as any file can.
- **A message** can hold numbers, strings, booleans, `null`, `bytes`, objects of data classes
  and values of value types, and lists, maps and sets of those. Anything else is refused where
  it is sent. What arrives is a copy: changing it does nothing to the original. A list or map
  keeps its type (`List<int>` arrives as a `List<int>`), and a list kept packed goes as one
  block of memory.
- **Data classes and value types** are made again on the other side by their constructors,
  from their header fields. Their class must be declared at the top level of a file that both
  sides import (`import records.*` in the program and in the worker's script): a worker runs
  the same program, and the message names the class by where it is declared. An object of an
  ordinary class is refused, since the worker could only have a copy and not the object; make
  it a data class, or send its fields.
- **Frozen data is shared, not copied** (D97). A `frozen()` list, map or set holding only
  numbers, text and other frozen data is put once outside every heap, and each worker it is
  sent to reads that one copy in place: a large table sent to eight workers costs one copy,
  not eight. It is freed when the last side to hold it lets go.
- **Bytes can be handed over**: `worker.post(buffer, handOver = true)` moves the buffer into
  the message, and the sender is left with an empty one, so that only one side has it.
- **Messages arrive on the event loop** of the side they are sent to, one at a time, in the
  order they were sent. A worker has an event loop, threads and tasks of its own.
- `worker.terminate()` stops a worker whatever it is doing, at its next call or loop round.
  In the worker, `Worker.parent!!.close()` says it is finished. `worker.isAlive` asks.
- **An error** that nothing catches in a worker ends that worker. The program is told through
  `worker.onError = { description -> ... }`, and without one the error is reported as an
  uncaught error is.
- A worker keeps the program alive until it ends, unless it was made as
  `Worker("script.ww", isDaemon = true)`.
- A worker has no windows: what belongs to the user interface stays with the main program.

Copying has a cost, which decides what a worker is good for. Work that takes much longer
than its data takes to copy gains a core. Work that is quick for each item, on many items,
does not: moving five thousand balls takes 0.6 ms, and so does copying them to a worker and
back.

## Parallel sections

The items of a list worked on by every core of the machine at once: the objects themselves,
not copies of them as a worker gets, and at the same time, not in turns as threads work.

```ww
balls.parallelStream().forEach { it.move(width, height, steps) }
val totals = orders.parallelStream().map { priceOf(it) }.toList()
val big = files.parallelStream().filter { it.size > limit }.toList()
```

The items are dealt out to the cores, each core runs the lambda on its share, and the call
returns when all are done. On work that takes a while for each item the gain is large:
`examples\parallel.ww` counts primes 16 times as fast on a machine with 24 cores, eight
fast and sixteen slower ones.

That several cores can run on the same objects safely rests on one rule, which the runtime
holds every core to:

- **A core may change the item it was given, and anything it makes itself.**
- **Everything else it may read and not change**: the variables around the lambda, other
  lists, maps and objects, and whatever an item holds that is an object of its own.
- Another core's item it may not even look into, since that core may be changing it. (Asking
  whether two values are the same object is not looking: `items.indexOf(it)` is fine.) To
  read every item from every core, go over the positions instead:
  `items.indices.parallelStream()`.

A lambda that keeps to the rule runs on every core. One that does not gets an error the
first time it tries, which says what it tried to change. It never damages anything:

```ww
val moved = []
balls.parallelStream().forEach { it.move(w, h, 1); moved.add(it) }
// Error: a parallel section changes only the item it was given and what it makes itself:
//        this list is shared with the other cores, so here it can be read and not changed
```

So a section hands its results back by returning them, and they are put together afterwards:

| | |
| --- | --- |
| `forEach { }` | runs the lambda on every item |
| `replaceAll { }` | replaces every item of the list by what the lambda gives for it |
| `map { }`, `mapNotNull { }`, `filter { }`, `flatMap { }` | give a stream to go on from; `toList()`, `toSet()`, `sorted()` end it. The order of the items is kept |
| `sumOf { }`, `maxOf { }`, `minOf { }`, `count { }`, `any { }`, `all { }`, `none { }`, `reduce { }` | one value from all the items; `reduce`'s operation is dealt out to the cores, so it must be associative. A stream has no `fold`, which could only go over the items in order on one core: `list.fold` does that |
| `gather(into, each, merge)` | each core fills a container of its own (`into`), item by item (`each`), and the containers are merged at the end (`merge`) |

`list.parallelStream()` and `range.parallelStream()` start one; `availableProcessors()` says
how many cores a section has. A `view` list's stream only looks (D195): it has no
`replaceAll`, and over a list of values its `forEach` reads each item; the objects a view list
holds may still be changed by its `forEach`, as they may through the list itself.

**What every core may change.** Some things are made to be changed by many cores at once,
each change done whole (D85, D92, D94):

```ww
val hits = Atomic(0)
val seen = SharedSet<string>()
val byKind = SharedMap<string, int>()
pages.parallelStream().forEach { page ->
  hits.increment()
  for link in page.links { seen.add(link) }
  byKind.update(page.kind) { (it ?: 0) + 1 }
}

class Body {
  atomic var hits = 0           // changed in a section through +=, -=, = max(...), = min(...), compareAndSet
}
```

There is no shared list: cores adding as they finish would give a different order each run.

**Sections inside sections, and functions at once** (D96). A section may start another, and
`parallel({ a() }, { b() })` runs a few functions at once and gives their results in order; the
cores share the work out between them as they come free. A list split with `splitAt` gives two
views that never overlap, each one function's to write, so divide and conquer is written in
place; `parallelSort()` sorts a list that way.

```ww
fun increment(view : ListSpan<int>) {
  if (view.size < 1000) { for i in view.indices { view[i] += 1 } }
  else { view.splitAt(view.size / 2) { left, right -> parallel({ increment(left) }, { increment(right) }) } }
}
numbers.splitAt(numbers.size / 2) { left, right -> parallel({ increment(left) }, { increment(right) }) }
```

- An item's own fields can be assigned, and an item that is a list or a map can be changed.
  What an item *holds* was not dealt out and is shared: to change it, put something the core
  has made in its place (`it.history = it.history + [entry]`).
- The same object cannot be in a stream twice.
- A list of values (`List<Ball>` with `value Ball`) is dealt out by position: each core is
  given its own part of the list, and the items where they are. `forEach { it.move() }`
  changes them there, `replaceAll { it.moved() }` builds each new one there, and nothing is
  copied. A core looks only into its own part: `balls[0]` read from another core's part is an
  error, and so is a built-in function given the whole list.
- Nothing waits in a section: sleeping, locks, reading and writing, and setting a task aside
  are errors there, and neither does a section touch a window.
- An error in the lambda stops the section and comes out of the call.
- Starting the cores costs about 0.04 ms, so a section pays from a few hundred quick items,
  or a few slow ones.

**A buffer or a list in parts.** `bytes`, or any list, can be shared out by position: each
core gets the positions of one part, and may write those and no others.

```ww
pixels.parallelChunks { positions -> for i in positions { pixels[i] = shade(i) } }
```
