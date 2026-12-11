// Map and Set: insertion order, SameValueZero, changes while iterating, the set algebra.
const m = new Map([["one", 1], [2, "two"], [NaN, "not a number"], [-0, "zero"]]);
console.log(m.size, m.get(NaN), m.get(0), m.has(+0), m.get("2"));
m.set({ id: 1 }, "object key").set(3n, "bigint");
for (const [k, v] of m) {
  if (k === "one") { m.delete(2); m.set("added", "while iterating"); }
  console.log(typeof k, String(k), "=>", v);
}
console.log([...m.keys()].length, m);

const wordCounts = new Map();
for (const w of "the quick fox and the lazy dog and the cat".split(" ")) {
  wordCounts.set(w, (wordCounts.get(w) ?? 0) + 1);
}
console.log([...wordCounts].sort((a, b) => b[1] - a[1] || a[0].localeCompare(b[0])).slice(0, 3));

const a = new Set([1, 2, 3, 4]), b = new Set([3, 4, 5]);
console.log(a.union(b), a.intersection(b), a.difference(b), a.symmetricDifference(b));
console.log(a.isSubsetOf(new Set([1, 2, 3, 4, 5])), a.isSupersetOf(new Set([1])), a.isDisjointFrom(new Set([9])));
const s = new Set(["x"]);
for (const v of s) { if (s.size < 4) s.add(v + "x"); }
console.log(s, [...s.entries()][1]);

console.log(Map.groupBy([1, 2, 3, 4, 5, 6], (n) => (n % 3 === 0 ? "fizz" : "other")));
console.log(Object.groupBy(["apple", "avocado", "banana"], (w) => w[0]));

const meta = new WeakMap();
const node = { name: "n1" };
meta.set(node, { visits: 0 });
meta.get(node).visits++;
console.log(meta.get(node), meta.has({}), meta, new WeakSet([node]).has(node));
const cache = new Map();
console.log(cache.getOrInsertComputed("k", (k) => k.toUpperCase()), cache.getOrInsert("k", "other"), cache);
const ref = new WeakRef(node);
console.log(ref.deref() === node, Object.prototype.toString.call(ref));
try { new Set(5); } catch (e) { console.log(e.constructor.name, e.message); }
