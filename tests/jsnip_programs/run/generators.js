// Generators: yield, next with values, return and throw, yield*, iteration protocols.
function* count(n) { for (let i = 0; i < n; i++) yield i; return "done"; }
const g = count(3);
console.log(g.next(), g.next(), g.next(), g.next(), g.next());
console.log([...count(5)], Array.from(count(3)), Math.max(...count(4)));
function* echo() { let received = []; while (true) { const v = yield received.length; if (v === undefined) break; received.push(v); } return received; }
const e = echo();
console.log(e.next(), e.next("a"), e.next("b"), e.next());
function* withFinally() { try { yield 1; yield 2; } finally { console.log("cleanup"); } }
const w = withFinally();
console.log(w.next(), w.return("early"), w.next());
for (const v of withFinally()) { console.log("got", v); break; }
function* catcher() { while (true) { try { yield "waiting"; } catch (err) { console.log("caught", err); } } }
const c = catcher();
console.log(c.next(), c.throw("boom"), c.throw("again"));
function* inner() { const x = yield "inner1"; yield "inner got " + x; return "inner result"; }
function* outer() { const r = yield* inner(); yield r; yield* [10, 20]; yield* "ab"; }
const o = outer();
console.log(o.next(), o.next("X"), o.next(), o.next(), o.next(), o.next(), o.next(), o.next(), o.next());
function* fib() { let [a, b] = [0, 1]; for (;;) { yield a; [a, b] = [b, a + b]; } }
const first = [];
for (const f of fib()) { if (f > 100) break; first.push(f); }
console.log(first);
const obj = { *items() { yield* Object.keys(this); }, a: 1, b: 2 };
console.log([...obj.items()]);
class Tree {
  constructor(v, ...kids) { this.v = v; this.kids = kids; }
  *[Symbol.iterator]() { yield this.v; for (const k of this.kids) yield* k; }
}
console.log([...new Tree(1, new Tree(2, new Tree(3)), new Tree(4))]);
const iterable = { [Symbol.iterator]() { let i = 0; return { next: () => ({ value: i, done: i++ >= 3 }), return() { console.log("closed"); return {}; } }; } };
for (const x of iterable) { console.log(x); if (x === 1) break; }
const [p, q] = iterable;
console.log(p, q);
console.log(typeof count, count.constructor.name === "GeneratorFunction", Object.prototype.toString.call(g), g[Symbol.iterator]() === g, count(1));
function* gen2() { yield 1; }
const g2 = gen2();
g2.next();
console.log(g2.next(), g2.next());
try { const bad = gen2(); bad.next(); bad.throw(new Error("thrown in")); } catch (err) { console.log("outside", err.message); }
function* lazy() { console.log("started"); yield; }
const l = lazy();
console.log("before");
l.next();
console.log(count, [count(0)]);
