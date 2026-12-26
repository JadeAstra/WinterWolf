# Lykos

Lykos is a JavaScript-like language that runs on WinterWolf's virtual machine. It is a language of
its own, made for scripts inside WinterWolf programs and for the scripts of pages, and not an
implementation of any other: what it does is checked against ECMAScript's own tests (test262) and
against what Node prints (for programs of our own, and for scripts written for JavaScript: the
168 test files of javascript-algorithms, which run as they are), but it is written wholly in
WinterWolf (lib/Lykos), read, checked and translated into WinterWolf as a program starts. (It was
called JSnip until 2026-12-11.)

A file ending in `.js`, `.mjs`, `.cjs` or `.lykos` is Lykos's: `ww app.mjs` runs it and
`ww build --exe app.mjs` builds it into a program of its own. A `.mjs` file is a module, with
`import` and `export`; the others are scripts.

## From WinterWolf

```ww
val script = Script.compile("[1, 2, 3].map(x => x * x)", name = "squares.js")
println(script.start().value)        // prints: [1, 4, 9]
```

A script's name says its language, or `language = Language.lykos` does. `Script.compile`,
`ScriptVM.compile` and `Compiler.compile` take one as they take WinterWolf and Snippy: its function
and class declarations are what the program calls by name (`running.call("greet", ["you"])`, a
class made an object of), and its last statement's value what the run gives. Values cross as
WinterWolf's: arrays as lists, plain objects as maps of strings, Maps, Sets and numbers as they
are (a whole number an int), a Uint8Array as Bytes; the program's other objects reach the script
as host objects, whose methods it calls and whose fields it reads and sets.

What a script throws arrives as a `ScriptException` with its stack (`boom.js: TypeError: ... at
boom (boom.js:2)`). Its promises' jobs run before the program goes on, as a browser runs them
after each script. A safe script (`trusted = false`, the default for `Script.compile`) reaches no
files, network or processes: its `eval` is an `EvalError`, as where a page forbids code from
strings, and its `fetch` a network error. A script can be given an object of the program's as its
`api`, and asked to give one back that fits an interface of the program's (`gives`): the mods in
tests/scripts_mods.ww have one of Lykos's.

The scripts of one `ScriptVM`, and those compiled into the program, share their top level as a
page's scripts do: a second one declaring the same `let`, `const` or class is a SyntaxError, so a
script to be run again and again wants a `Script` of its own, or to be a module.

A script may be a module: one whose name ends in `.mjs`, or that uses `import`, `export` or an
`await` at its top level. Its top level is its own, what it exports is what the program calls by
name, and it gives no value. It imports the files the program gives it (`sources`, by `./name` or
by a bare name), the program's own objects and functions (`modules`), WinterWolf's libraries
(`ww:Crypto`) and the files of its folder; `import()` finds the same, but in a safe script only
those of `sources` and `modules` and what an `import` brought in.

```ww
val book = Script.compile("import { area } from './geo.mjs';\nimport { rate } from 'prices';\nexport const cost = r => area(r) * rate;\n",
                          name = "book.mjs", sources = {"geo.mjs": "export const area = r => r * r;"}, modules = {"prices": {"rate": 3}})
println(book.start().call("cost", [4]))     // prints: 48
```

The files of `sources` are the one compile's: they are run anew for each, and the next script of a
`ScriptVM` may give others by the same names. A map given in `modules` exports its entries, an object
its fields and methods, and either is its own `default`. A call that gives a promise gives what the
promise settles to once the jobs waiting have run (null where it has not settled), or throws what it
rejects with. An error that no code of a script's catches (a rejection no one handles, a timer's) is
printed as `Uncaught ...`, and the script and its `ScriptVM` go on, as a page does.

A script can be stepped through (`onStep`, in `Script.compile`, a `ScriptVM`'s compile or
`Compiler.compile`): before each of its own statements the program is given where it stands, the
count so far, how deep in its calls it is, and its variables, with the names JavaScript wrote and
their values as `console.log` shows them. Giving false stops it there; no `catch` or `finally` of
the script's sees that stop.

```ww
val seen : List<string> = []
try {
  Script.compile("let x = 1;\nlet y = x + 1;\nlet z = y * 2;\n", name = "steps.js", onStep = { step ->
    if (step.index == 3) { seen.add("line ${step.line}: ${step.variables().join(", ")}") }
    step.index < 3
  }).start()
} catch (e : ScriptStoppedException) {
  println(seen[0])         // prints: line 3: x = 1, y = 2
}
```

A block, a label, a function's declaration and a directive are no steps, and a loop is one, not one
a turn (its body's statements are). A `let`, `const` or class is among the variables once it has its
value; a `var` from the start of its scope, `undefined`, as it is in JavaScript. A function's
locals come first, then what it uses of the functions around it, then the top level; a function
under its own name is left out. What a timer or a promise calls is a step when it runs, one call
deep. `onStatement`, the simpler hook, is given the file and the line alone, and its stop runs the
script's `finally` blocks.

## Importing WinterWolf

A module imports a WinterWolf library by its name, with `ww:` before it, and a WinterWolf file by
its path:

```js
import { Sha256 } from "ww:Crypto";
import { scale, Point } from "./geo.ww";

const digest = Sha256.hash(new TextEncoder().encode("abc"));   // a Uint8Array
const p = new Point(3, 4);
console.log(p.length(), scale(2, 3), p instanceof Point);
```

A class is a constructor, its static methods its own, and its objects are `instanceof` it; a
function takes Lykos's values, a whole number given where it asks a float a float
(`parametersOf`, docs/language/reflection.md); an object (`object Units`) is a host object. A
library is imported by its names only: it has no namespace or default to give, and
`import * as C from "ww:Crypto"` is a SyntaxError.

## What it has

The language of ECMAScript 2025, strict and sloppy, with modules, `import()` and top-level
`await`, generators, async functions and iterators, classes with private names, destructuring,
Proxy and Reflect, typed arrays and `SharedArrayBuffer` with Atomics, WeakRef and
FinalizationRegistry, RegExp with Unicode sets, BigInt, and `eval` and `new Function`. The oldest
forms are there too, as browsers keep them (ECMA-262's Annex B): `with`, functions declared in
blocks of sloppy code being vars as well, `escape` and `unescape`, HTML-like comments, legacy
octal, `__proto__`, and an object like a page's `document.all` for a host to give.

What browsers and Node share: `console`, `setTimeout`, `setInterval`, `queueMicrotask`,
`structuredClone`, `TextEncoder` and `TextDecoder`, `URL` and `URLSearchParams`, `fetch` with
`Headers`, `Request` and `Response`, `crypto.getRandomValues`, `atob` and `btoa`, `Event`,
`CustomEvent` and `EventTarget`, `AbortController` and `AbortSignal` (with `AbortSignal.timeout`
and `any`, and fetch's `signal`), `navigator`, and `performance` with marks and measures and
`PerformanceObserver`. What
only a page has (`window`, `location`, `localStorage`, `XMLHttpRequest`, `requestAnimationFrame`,
a document) comes with pages.

## Pages

`Lykos.Page` runs a web page's scripts as a browser runs them. A page has a safe ScriptVM of its
own, which reaches nothing of the machine, and a browser's window around its scripts. What it
reaches outside goes through its host, a `PageHost`, whose members the program overrides:

```ww
import Lykos.Page.*

class Host : PageHost() {
  override fun output(line : string) { println("console: " + line) }
  override fun alert(message : string) { showDialog(message) }
}

val page = Page("https://example.com/app/", host = Host())
page.run(scriptText, "https://example.com/app/main.js")   // each <script>, in order
page.loaded()                                             // the window's load
page.frame()                                              // each frame shown
page.stop()
```

- **The window.** The global object is the window (`window`, `self`, `top` and `frames` are it,
  and its prototype is `Window.prototype`, an `EventTarget`). It has `location` and `history`
  (pushState and replaceState, hashchange and popstate), `localStorage` and `sessionStorage`,
  `XMLHttpRequest`, `requestAnimationFrame` and `requestIdleCallback`, `matchMedia`, `screen`,
  `innerWidth` and `devicePixelRatio`, `alert`, `confirm`, `prompt` and `open`, `postMessage`,
  `MessageChannel` and `reportError`; `event` is the event a listener runs for. Timers give numbers, as a browser's
  do, and there is no `process`. `location` is as the HTML Standard makes it: its members its own
  and fixed, its prototype not to be changed. An address of the page itself with another `#place` is gone to where
  it is, with a `hashchange` event; any other is `PageHost.navigate`'s. A timer's text is run as a script of the page's.
- **The network.** `fetch` and `XMLHttpRequest` go through `PageHost.fetch`, which by default is
  the program's own HTTP client. Before a request reaches it, the page's rules of origin are
  kept as a browser keeps them: its own origin freely, another's only where that one allows it
  by CORS, asked first with a preflight where a browser asks. What a browser keeps a page's
  request from saying (`Origin`, `Cookie`, `Host`, a `Sec-` or `Proxy-` name and the rest) never
  reaches the host, and a `no-cors` request carries only the four headers any origin may be sent.
  An XMLHttpRequest's `data:` URL, like fetch's, is read in the page. In a `WebView`, which has a
  document, `responseXML` and `responseType = 'document'` give the response as one, `send` takes
  one, and addresses are read against the page's `<base>`.
- **Storage.** `localStorage` starts as `PageHost.stored` gives it and goes to `PageHost.store`
  after each task that changed it, up to 5,000,000 characters. `sessionStorage` lasts as long as
  the Page. A page makes `StorageEvent`s of its own; none is fired, as a page is the only one of
  its origin.
- **Errors.** What no code of the page catches is the window's `error` event (`onerror`
  returning true cancels it), with the script's URL and line, a SyntaxError's too. A `<script>` with its words in the
  page has the page's URL, and `page.run(text, url, line)` counts its lines from where it begins in it. Then the host is
  told, and the page goes on. A rejection no code handles is an
  `unhandledrejection` event first, and one handled after that a `rejectionhandled` event.
- **What the host is told.** `PageHost.said` gets a `PageMessage` for each console line and each error: its `level` (`log`,
  `info`, `debug`, `warn`, `error`, `trace`, or `uncaught` for an error nothing caught), its text, and the address and line
  it came from. A host that does not override it is given the text alone, by `error` for what is `uncaught` and by `output`
  for the rest.
- **Functions of the program's.** `Page(..., given = {"notebook.value": { at : string -> 3 }})` lets the page's scripts call
  `notebook.value("A1")`. An exception thrown in one is an `Error` there, with its message.
- **Module scripts.** `page.runModule(text, url, line, sources, modules)` runs a `<script type="module">`. It can import the
  files of `sources` (`{"geo.mjs": "export const pi = 3"}`, as `import { pi } from "geo"`) and the program's own `modules`.
  Each module script has its own instance of what it imports.
- **eval.** A page's scripts have `eval` and `new Function`, as pages count on them. Their code is
  as safe as the rest: it reaches no files. A ScriptVM of the program's own does this when made
  with `compiles = true`.
- **The document is the host's.** `Page(..., dom = {"dom.ww": code})` runs WinterWolf code of the
  host's in the page's VM before its scripts. Its `fun install()` puts `document` and its nodes in
  place with Lykos's runtime: a node is a `JsEventTarget`, whose `eventParent` says where its
  events bubble. tests/lykos_page.ww has a small one, in which a click bubbles from a button
  through the document to the window. `page.send(kind, data)` hands that code something of the
  host's (a click it saw), and its `jsPageSend` hands the host something back (`PageHost.received`).
  `jsPageAsk` asks the host something and waits for the answer (`PageHost.asked`). Jade.Web has a whole document and a
  view to show it (docs/jade.md, "Pages whose scripts run").
- **Ending it.** `page.stop()` is the page left: its unload events, then its VM ended. `page.end()` ends it at once, from
  any thread, whatever its scripts are doing.
- **Frames.** The first `requestAnimationFrame` since the last frame is told of as `PageHost.received("frame", null)`.

### The web platform's tests

`tools/lykos/wpt.ww` runs the web platform's tests for what pages give (tests/remote/wpt, fetched
by `tools/tests/fetch.ww`), each test in a page of its own, in a sandbox, as every test of
downloaded code is run here. The document is Jade.Web's, without a view: nothing has a size or a place. A test that reaches
for a document is counted apart, as is one that needs WPT's own server (its Python handlers); `--documents` lists the
failures of the first.

```
ww tools/lykos/wpt.ww                    every test, counted by folder
ww tools/lykos/wpt.ww --only xhr --list 20
ww tools/lykos/wpt.ww --show dom/abort/event.any.js
```

## Where it differs

- A stack says the line of each call, not the column.
- `Intl` and `Temporal` are not there; `toLocaleString` and the like give what en-US gives.
- `localeCompare` compares in CLDR's root collation order (ww's `string.compareCollated`), what
  Node gives for en-US; no other language's order, as there is no `Intl.Collator`.
- `URL` makes a host name ASCII by UTS #46 with the URL Standard's flags (Web's `Idna`), as Node
  does, but for a label in Punycode that decodes to what UTS #46 refuses (`xn--a`): Node 26 takes
  it, Lykos refuses it, as the Standard does.
- `TextDecoder` knows UTF-8, UTF-16 and a few single-byte encodings, not every one the
  Encoding Standard lists.
- `fetch`'s Response has no `body` stream, and there is no `Blob` or `FormData`;
  `crypto.subtle` is not there.
- A script run through `Script` or a `ScriptVM` has no compiler kept for its `eval`, which says so
  (an EvalError where it is safe, a TypeError where it is trusted). A ScriptVM made with
  `compiles = true`, code compiled into the program (`Compiler.compile`) and programs `ww` runs
  have one. A safe script imports no JSON file.
- At the target of an event, capture listeners run before the others, as the DOM Standard and
  browsers have it; Node runs them in the order they were added. `Event.prototype` has the phase
  constants (`AT_TARGET` and the rest) as browsers' does; Node's has them only on `Event`.
- `navigator` says `[object Navigator]`, as a browser's does, and its `userAgent` is `Lykos`.
  `performance.toJSON()` gives only `timeOrigin`. `PerformanceObserver.supportedEntryTypes` is
  `mark` and `measure`, the entries performance makes here; Node lists its own kinds too.
- `AbortSignal.timeout` keeps a program going until it fires; Node's does not.
- A Request keeps the `mode`, `credentials`, `cache`, `referrer` and the rest it is given, as
  Node's does, but they change nothing of how it is fetched; a page sends no cookies. A bad one
  says "Request constructor: ..." where Node says "undefined: ...".
- `new Headers(record)` passes over a symbol key that is not enumerable, as WebIDL and browsers
  do; Node refuses it.
- In a page, a failed fetch says `Failed to fetch`, as a browser says it, and its `cause` says
  why; an error event's column is 0, as stacks carry no columns.
- A name a WinterWolf library does not have is an error of ww's compiler, whose column counts in
  the translated line, not in the import.
