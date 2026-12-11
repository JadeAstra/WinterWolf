// Iterator helpers: lazy chains over generators, early closing, and the eager methods.
function* naturals() { let n = 1; try { while (true) yield n++; } finally { console.log("naturals closed at", n); } }
console.log(naturals().map(x => x * x).filter(x => x % 2).take(5).toArray());
console.log(naturals().drop(3).take(3).reduce((a, b) => a + b));
console.log(naturals().some(x => x > 4), naturals().every(x => x < 3), naturals().find(x => x % 7 === 0));
console.log([..."abc"].values().flatMap(c => [c, c.toUpperCase()]).toArray().join(""));
const words = Iterator.from({ i: 0, next() { return this.i < 3 ? { value: "w" + this.i++, done: false } : { value: undefined, done: true }; } });
console.log(words instanceof Iterator, words.toArray());
console.log(Iterator.concat([1, 2], new Set([3]), "xy".split("")).toArray());
const h = naturals().map(x => x);
console.log(h.next(), h.return(), h.next(), String(h));
const counts = new Map();
["a", "b", "a", "c", "a"].values().forEach(w => counts.set(w, (counts.get(w) ?? 0) + 1));
console.log([...counts], Object.prototype.toString.call(h));
try { [1].values().map(1); } catch (e) { console.log(e.constructor.name, e.message); }
try { [1].values().take(-1); } catch (e) { console.log(e.constructor.name, e.message); }
try { new Iterator(); } catch (e) { console.log(e.constructor.name, e.message); }
class Count extends Iterator { constructor(n) { super(); this.n = n; } next() { return this.n > 0 ? { value: this.n--, done: false } : { done: true, value: undefined }; } }
console.log(new Count(4).map(x => x * 10).toArray(), Iterator.prototype[Symbol.toStringTag]);
