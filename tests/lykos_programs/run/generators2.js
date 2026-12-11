// More generators: passing values in, throw() and return() from outside, delegation with yield*, infinite ones, as methods.
function* dialogue() { const name = yield "name?"; const age = yield `hello ${name}, age?`; return `${name} is ${age}`; }
const d = dialogue();
console.log(d.next().value, d.next("ann").value, d.next(30), d.next());
function* guarded() { try { yield 1; yield 2; } catch (e) { yield "caught " + e; } finally { console.log("cleanup"); } }
const g1 = guarded(); console.log(g1.next(), g1.throw("boom"), g1.next());
const g2 = guarded(); console.log(g2.next(), g2.return("early"), g2.next());
const g3 = guarded(); try { g3.throw(new Error("before start")); } catch (e) { console.log(e.message); }
function* inner() { const x = yield "inner1"; yield "inner got " + x; return "inner done"; }
function* outer() { const r = yield* inner(); yield "outer got " + r; yield* [7, 8]; yield* "ab"; }
const o = outer();
console.log(o.next().value, o.next("X").value, [...o]);
function* fibs() { let [a, b] = [0, 1]; for (;;) { yield a; [a, b] = [b, a + b]; } }
const first = []; for (const f of fibs()) { if (f > 100) break; first.push(f); }
console.log(first.join(" "));
const tree = { v: 1, kids: [{ v: 2, kids: [{ v: 4, kids: [] }] }, { v: 3, kids: [] }] };
function* walk(n, depth = 0) { yield "  ".repeat(depth) + n.v; for (const k of n.kids) yield* walk(k, depth + 1); }
console.log([...walk(tree)].join("\n"));
class Bag { constructor(...xs) { this.xs = xs; } *[Symbol.iterator]() { yield* this.xs; } *pairs() { for (let i = 0; i + 1 < this.xs.length; i += 2) yield [this.xs[i], this.xs[i + 1]]; } }
const bag = new Bag(1, 2, 3, 4, 5);
console.log([...bag], [...bag.pairs()], Math.max(...bag));
const gen = (function* () {})();
console.log(typeof gen.next, gen[Symbol.iterator]() === gen, Object.prototype.toString.call(gen), gen.next());
function* self() { const me = yield; try { me.next(); } catch (e) { yield e.constructor.name + ": " + e.message; } }
const s = self(); s.next(); console.log(s.next(s).value);
const lazy = { *map(it, f) { for (const x of it) yield f(x); }, *filter(it, p) { for (const x of it) if (p(x)) yield x; }, *take(it, n) { for (const x of it) { if (n-- <= 0) return; yield x; } } };
console.log([...lazy.take(lazy.filter(lazy.map(fibs(), x => x * 3), x => x % 2 === 0), 5)]);
