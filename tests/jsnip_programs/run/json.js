// JSON.stringify.
console.log(JSON.stringify({ a: 1, b: [1, "two", null, true], c: { d: undefined, e: () => 1, f: NaN, g: -0 } }));
console.log(JSON.stringify([undefined, function () {}, Symbol()]), JSON.stringify("q\"uo\nte\u0001"), JSON.stringify(undefined), JSON.stringify(null));
console.log(JSON.stringify({ nested: { list: [1, { x: 2 }] } }, null, 2));
console.log(JSON.stringify([1, [2, []], {}], null, "--"));
console.log(JSON.stringify({ toJSON() { return { replaced: true }; } }));
console.log(JSON.stringify({ big: 1e21, small: 1e-7, int: 42, neg: -3.5 }));
const circ = {}; circ.self = circ;
try { JSON.stringify(circ); } catch (e) { console.log(e.constructor.name); }
try { JSON.stringify({ n: 1n }); } catch (e) { console.log(e.message); }
console.log(JSON.stringify(Object.create({ inherited: 1 }, { own: { value: 2, enumerable: true } })));
