// Object's functions: keys, values, entries, assign, freeze, seal, defineProperty, fromEntries, groupBy-free.
const o = { b: 2, a: 1, 10: "ten", 2: "two", [Symbol("s")]: "sym" };
console.log(Object.keys(o), Object.values(o), Object.entries(o), Object.getOwnPropertyNames(o), Object.getOwnPropertySymbols(o).length);
const target = { x: 1 };
const r = Object.assign(target, { y: 2 }, null, { x: 3 }, "hi");
console.log(r === target, target);
const frozen = Object.freeze({ k: 1, inner: { m: 2 } });
frozen.k = 9; frozen.inner.m = 3; delete frozen.k;
console.log(frozen, Object.isFrozen(frozen), Object.isFrozen(frozen.inner), Object.isSealed(frozen), Object.isExtensible(frozen));
const sealed = Object.seal({ s: 1 });
sealed.s = 2; sealed.t = 3; delete sealed.s;
console.log(sealed, Object.isSealed(sealed));
const d = {};
Object.defineProperty(d, "hidden", { value: 1 });
Object.defineProperties(d, { shown: { value: 2, enumerable: true }, w: { value: 3, writable: true, enumerable: true } });
d.hidden = 5; d.w = 6;
console.log(d, d.hidden, Object.getOwnPropertyDescriptor(d, "hidden"), Object.getOwnPropertyDescriptors({ q: 1 }));
console.log(Object.fromEntries([["a", 1], ["b", [2]]]), Object.fromEntries(Object.entries({ x: 1, y: 2 }).map(([k, v]) => [k.toUpperCase(), v * 10])));
console.log(Object.is(NaN, NaN), Object.is(0, -0), Object.is("a", "a"), Object.getPrototypeOf([]) === Array.prototype, Object.getPrototypeOf(Object.create(null)));
const proto = { greet() { return "hi " + this.name; } };
const p = Object.setPrototypeOf({ name: "p" }, proto);
console.log(p.greet(), proto.isPrototypeOf(p), Object.prototype.hasOwnProperty.call(p, "greet"), Object.hasOwn(p, "name"));
try { Object.defineProperty(frozen, "z", { value: 1 }); } catch (e) { console.log(e.constructor.name, e.message); }
try { Object.defineProperty(1, "z", {}); } catch (e) { console.log(e.constructor.name, e.message); }
console.log(Object.keys("str"), Object.entries([7, 8]), Object.assign({}, [1, 2]), Object.keys(Object.create({ inherited: 1 })));
