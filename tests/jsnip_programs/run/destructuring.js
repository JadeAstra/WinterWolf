// Destructuring: arrays, objects, defaults, rest, nesting, in params and loops, swaps.
const [a, b = 2, ...rest] = [1, undefined, 3, 4];
console.log(a, b, rest);
const { x, y: why = "dflt", z: { deep } = { deep: "d" }, ...others } = { x: 1, w: 9, v: 8 };
console.log(x, why, deep, others);
let p = 1, q = 2;
[p, q] = [q, p];
console.log(p, q);
const [, second, , fourth] = "abcd";
console.log(second, fourth);
function f({ name, tags = [] } = {}, [first, ...more] = []) { return [name, tags, first, more]; }
console.log(f(), f({ name: "n", tags: [1] }, [1, 2, 3]));
for (const [k, v] of [["a", 1], ["b", 2]]) console.log(k, v);
for (const { id, ...r } of [{ id: 1, n: "x" }]) console.log(id, r);
const obj = {};
({ a: obj.first, b: obj["second"] } = { a: "A", b: "B" });
console.log(obj);
const [[n1, n2], { m }] = [[1, 2], { m: 3 }];
console.log(n1 + n2 + m);
try { const { u } = null; } catch (e) { console.log(e.constructor.name, e.message); }
try { const [v] = {}; } catch (e) { console.log(e.constructor.name, e.message); }
const key = "dyn";
const { [key]: dynVal } = { dyn: 42 };
console.log(dynVal);
let calls = 0;
const { lazy = ++calls } = { lazy: 0 };
const { lazy2 = ++calls } = {};
console.log(lazy, lazy2, calls);
const arrows = [{ v: 1 }, { v: 2 }].map(({ v }) => v * 10);
console.log(arrows);
