# Testing and sandboxes

## Testing

`ww test` runs the functions written `@Test` (D153), each of which passes unless it throws:

```ww
@Test fun adds() { assertEquals(4, 2 + 2) }
@Test @Timeout(500.milliseconds) fun quick() { ... }      // fails, stopped, after half a second
@Test fun writes(@TempDir dir : FilePath) { FilePath(dir, "a.txt").writeText("hi") }
```

Around each test run the functions written `@BeforeTest` and `@AfterTest`, and around all of a
file's tests those written `@BeforeAll` and `@AfterAll`. A test may be a method of a class, made
anew for each of its tests, as `@BeforeTest` and `@AfterTest` may; a class's own `@BeforeAll` and
`@AfterAll` are static, as they run where there is no object of it. The checks are Kotlin's: `assertEquals`, `assertNotEquals`,
`assertTrue`, `assertFalse`, `assertNull`, `assertNotNull`, `assertSame`, `assertContains`,
`assertFails`, `assertFailsWith<T>` and `fail`, each throwing an `AssertionError`. Each file is
run as a program of its own; `ww test` says which tests failed, with what they threw and
where, and exits with 1 if any did.

Each test runs in a sandbox of its own (below), made empty for it, with what runs around it: it
reaches none of the system's files, programs or network, its sleeps take no real time, and
`Sandbox.current` is its sandbox. `@BeforeAll` and `@AfterAll` run in a sandbox of the file's,
and the file's own code on the real system, as a program's does. `@RealHost` on a test or a class
runs it on the real system instead; `@Sandboxed` says what its sandbox is to be like:

```ww
@Test fun faults() {
  FilePath("/data.txt").writeText("12345")
  Sandbox.current!!.faults.add(Fault.read("/data.txt"))
  assertFailsWith<IOException> { FilePath("/data.txt").readText() }
}
@Test @Sandboxed(paths = PathStyle.windows, fontsFrom = "fonts") fun windows() { ... }
@Test @RealHost fun realNetwork() { ... }
```

## Sandboxes

`Sandbox.run { ... }` runs a block in a world of its own (M6.6.2), which the block's code, and
the threads, tasks and workers it starts, reach in place of the system: nothing outside it is
touched, and the rare failures can be made to happen on purpose. Any program may use one, for a
test or a dry run:

```ww
Sandbox.run {
  FilePath("/data").mkdir()                                  // files kept in memory
  FilePath("/data/a.txt").writeText("1")
  faults.add(Fault.list("/data", after = 0))             // the next list fails half way
  processes.add("git") { p -> p.output.write("ok\n") }   // Process("git", ...) runs this
  network.host("example.test", 80) { peer -> peer.send("HTTP/1.1 200 OK\r\n\r\n") }
  Thread.sleep(5.minutes)                                // at once: its clock moves instead
}
val changes = Sandbox.run(copyFrom = FilePath("project")) { build(); files.changes() }   // a dry run
```

- **Files**: a tree in memory, with Linux's paths by default on every machine, or Windows'
  (`paths = PathStyle.windows`, names compared without case). `copyFrom` starts it with a copy of
  a real directory, and `files.changes()` says what was made, changed and deleted. `diskSize`
  makes a full disk possible.
- **Faults**: `faults.add(Fault.read(path, after = 4))` and the like make an operation fail as
  the system's would, with its message: list, read, write, open, delete, move, copy, mkdir, any,
  and connect for a host.
- **Time and randomness**: its clock moves only when the program waits, jumping to the next
  thing due, and `advance(time)` moves it by hand; its wall clock starts at 2000-01-01. Its
  randomness starts from `seed`, 1 unless given.
- **Programs**: only those added with `processes.add(name) { process -> ... }`, each run on a
  thread of its own, given its arguments, environment and input, writing output and errors and
  ending with `exitCode`, or never (`waitForever()`).
- **The network**: a connection is to a host added with `network.host(name, port) { peer -> ... }`,
  a far side written in WinterWolf that can answer, reset (`peer.reset()`) or go silent
  (`peer.waitForever()`, when a read's `readTimeout` is up at once); a `ServerSocket` listens on a
  port of the sandbox's own, which `network.connect(port)` reaches.
- **Machines**: `network.machine("www.test") { ... }` runs its block as another computer on the
  sandbox's network, a sandboxed computer of its own (its own files, programs, faults,
  randomness, screen, clipboard, browser and wall clock, taking `Sandbox.run`'s settings), at the
  next free address of 192.0.2.N and 2001:db8::N or one given. The program is the first machine,
  at 192.0.2.1; the machines reach each other's ports and datagram sockets by address or name,
  and threads a machine starts stay on it. They share only the network and time passing.
- **Names, by DNS**: every name looked up in a sandbox (`Dns.lookup`, `Dns.reverse`,
  `Dns.query`, a connection by name) is a DNS query of the machine's name servers. Unless set,
  that is the sandbox's own name server, at 192.0.2.53, which answers its machines' and hosts'
  addresses and the names of those addresses, and records the test adds
  (`network.records.add("example.test", DnsMx(10, "mail.example.test"))`). `network.queries`
  lists what it was asked, by which machine. `Fault.lookup(name)` makes it not answer, the
  resolver's wait gone by at once on the sandbox's clock; `Fault.lookup(name, answer =
  DnsRcode.servFail)` makes it answer that; `Fault.datagrams(host, every = 2)` loses datagrams on
  the way. A name server the test runs on a machine answers in its place once
  `network.nameServers` names it.
- **The browser**: `System.browse(address)` opens the address in the sandbox's own browser,
  never the system's. `browser.opened` lists every address it was given, and a browser the test
  adds with `browser.onOpen { address -> ... }` runs with each one, on a thread of its own inside
  the sandbox. There it reaches the sandbox's own web server, names and ports, as a person's
  browser would, so that a program serving a page and opening it is tested whole.
- **Fonts and the clipboard**: the system's installed fonts, or with `fontsFrom` only those of a
  folder, so that text measures the same on every machine; a clipboard of its own.

A deployment in one sandbox, each part where it would really be (tests/sandbox_web.ww):

```ww
import Web.*

Sandbox.run(hostName = "app.test") {
  network.machine("www.test") { HttpServer(80, router).start() }
  network.machine("ns1.test") { NameServer(zone).start(53) }   // a name server of the test's
  network.nameServers = [network.address("ns1.test")]            // the program asks ns1
  val pages = Channel<string>(1)
  browser.onOpen { address -> pages.send(HttpClient().get(address).body.decodeToString()) }
  runApp()                          // looks www.shop.test up by DNS, opens it with System.browse
  println(pages.receive())
}
```

A wait for another thread with a time limit still takes real time, as does a resolver's wait
for an answer lost on the way, and a sandbox has no symbolic links.
