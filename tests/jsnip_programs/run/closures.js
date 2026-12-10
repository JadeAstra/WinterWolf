// Closures: counters, loops, functions made in functions.
function counter() {
  let n = 0;
  return { inc: () => ++n, get: () => n };
}
const c1 = counter(), c2 = counter();
c1.inc(); c1.inc(); c2.inc();
console.log(c1.get(), c2.get());
const fs = [];
for (let i = 0; i < 3; i++) fs.push(() => i);
console.log(fs.map(f => f()));
const gs = [];
for (var j = 0; j < 3; j++) gs.push(() => j);
console.log(gs.map(f => f()));
const hs = [];
for (let i = 0; i < 6; i++) { if (i % 2) continue; hs.push(() => i * 10); i++; }
console.log(hs.map(f => f()));
const adders = [1, 2, 3].map(x => y => x + y);
console.log(adders[2](10));
const once = (f => { let done = false, r; return (...a) => done ? r : (done = true, r = f(...a)); })(x => x * 2);
console.log(once(5), once(7));
console.log((function () { return typeof this; })(), (function () { "use strict"; return typeof this; })());
function make() { var items = []; for (var k = 0; k < 3; k++) { (function (k) { items.push(function () { return k; }); })(k); } return items; }
console.log(make().map(f => f()));
let x = 1;
{ let x = 2; { let x = 3; console.log(x); } console.log(x); }
console.log(x);
const fib = n => n < 2 ? n : fib(n - 1) + fib(n - 2);
console.log(fib(20));
function outer() { const v = "outer"; function inner() { return v; } return inner; }
console.log(outer()());
