// The iteration protocols by hand: iterables, iterator objects, return() on early exit, spreading and destructuring them.
class Range {
  constructor(from, to) { this.from = from; this.to = to; }
  [Symbol.iterator]() {
    let cur = this.from; const last = this.to;
    return { next: () => cur <= last ? { value: cur++, done: false } : { value: undefined, done: true }, [Symbol.iterator]() { return this; } };
  }
}
console.log([...new Range(1, 5)], Array.from(new Range(3, 4)), Math.max(...new Range(1, 9)));
const [first, , third, ...others] = new Range(10, 15);
console.log(first, third, others);
let closed = 0;
const tracked = { [Symbol.iterator]() { let i = 0; return { next() { return { value: i++, done: false }; }, return() { closed++; return { done: true }; } }; } };
for (const x of tracked) { if (x > 2) break; }
const [a, b] = tracked;
try { for (const x of tracked) { throw new Error("stop"); } } catch (e) {}
console.log(closed, a, b);
const entries = Object.entries({ x: 1, y: 2 });
for (const [k, v] of entries) console.log(k, v);
const it = [1, 2, 3][Symbol.iterator]();
console.log(it.next(), [...it], it.next(), typeof it[Symbol.iterator], Object.prototype.toString.call(it));
const strIt = "ab"[Symbol.iterator]();
console.log(strIt.next(), strIt.next(), strIt.next(), Object.prototype.toString.call(strIt));
function* take(iterable, n) { for (const x of iterable) { if (n-- <= 0) return; yield x; } }
function* naturals() { let n = 0; while (true) yield n++; }
console.log([...take(naturals(), 5)], [...take("hello", 2)]);
const zip = (...its) => { const iters = its.map(i => i[Symbol.iterator]()); return { [Symbol.iterator]() { return this; }, next() { const rs = iters.map(i => i.next()); return rs.some(r => r.done) ? { done: true, value: undefined } : { done: false, value: rs.map(r => r.value) }; } }; };
console.log([...zip([1, 2, 3], "ab", new Range(7, 9))]);
try { for (const x of { notIterable: true }) {} } catch (e) { console.log(e.constructor.name, e.message); }
try { const [z] = {}; } catch (e) { console.log(e.message); }
