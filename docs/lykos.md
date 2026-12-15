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
`Headers`, `Request` and `Response`, and `crypto.getRandomValues`. What a page's scripts expect of
a browser besides (`window`, `atob`, `localStorage`, events) comes with pages.

## Where it differs

- A stack says the line of each call, not the column.
- `Intl` and `Temporal` are not there; `toLocaleString` and the like give what en-US gives.
- `localeCompare` compares in CLDR's root collation order (ww's `string.compareCollated`), what
  Node gives for en-US; no other language's order, as there is no `Intl.Collator`.
- `URL` makes a host name ASCII by UTS #46 with the URL Standard's flags (Web's `Idna`), as Node
  does, but for a label in Punycode that decodes to what UTS #46 refuses (`xn--a`): Node 26 takes
  it, Lykos refuses it, as the Standard does.
- Text with a code point from U+10F800 to U+10FFFF (the end of plane 16's private use) counts as
  lone surrogates: ww keeps a lone surrogate (U+D800 to U+DFFF) as one of those code points, so
  `"\u{10FFFD}"` and `"\uDFFD"` are the same string.
- `TextDecoder` knows UTF-8, UTF-16 and a few single-byte encodings, not every one the
  Encoding Standard lists.
- `fetch`'s Response has no `body` stream, and there is no `Blob`, `FormData` or `AbortSignal`
  yet; `crypto.subtle` is not there.
- A script run through `Script` or `ScriptVM` has no compiler kept for its `eval`, which says so
  (a TypeError); code compiled into the program (`Compiler.compile`) and programs `ww` runs have
  one. A Lykos script takes no modules of the host's and no `onStatement` hook yet.
- A name a WinterWolf library does not have is an error of ww's compiler, whose column counts in
  the translated line, not in the import.
