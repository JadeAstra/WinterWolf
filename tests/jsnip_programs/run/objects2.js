// Object literals: shorthand, computed keys, methods with super, __proto__, spread copying getters' values, key order, duplicates.
const name = "n", value = 1;
const base = { greet() { return "base greet"; }, shared: "from base" };
const o = {
  name, value,
  ["key_" + value]: "computed",
  __proto__: base,
  greet() { return "own, then " + super.greet(); },
  dup: 1, dup: 2,
  2: "two", 1: "one", b: "b", a: "a",
  get upper() { return this.name.toUpperCase(); },
};
console.log(o, o.greet(), o.shared, Object.keys(o), o.upper);
const copy = { ...o, extra: true };
console.log(copy, Object.getOwnPropertyDescriptor(copy, "upper"), Object.getPrototypeOf(copy) === Object.prototype);
const merged = { ...{ a: 1, b: 2 }, ...{ b: 3, c: 4 }, ...null, ...undefined, ..."hi", ...[9] };
console.log(merged);
const protoAsKey = { ["__proto__"]: 5 }, protoShorthand = (() => { const __proto__ = 6; return { __proto__ }; })();
console.log(Object.keys(protoAsKey), protoAsKey.__proto__, Object.keys(protoShorthand), protoShorthand.__proto__);
const counter = { count: 0, inc() { this.count++; return this; } };
console.log(counter.inc().inc().count);
const nested = { level1: { level2: { level3: "deep" } } };
const { level1: { level2 } } = nested;
level2.level3 = "changed through a reference";
console.log(nested.level1.level2.level3);
const keyed = {}; const k1 = { toString() { return "k"; } };
keyed[k1] = "object as key"; keyed[1.0] = "number"; keyed[true] = "bool";
console.log(keyed, keyed["k"], keyed["1"]);
const methods = { regular: function () { return typeof this; }, arrow: () => typeof this, short() { return typeof this; } };
console.log(methods.regular(), methods.arrow(), methods.short(), "prototype" in methods.short, "prototype" in methods.regular);
try { new methods.short(); } catch (e) { console.log(e.constructor.name, e.message); }
console.log({ a: 1 } === { a: 1 }, JSON.stringify({ b: 1, a: 2 }) === JSON.stringify({ a: 2, b: 1 }), Object.entries({ x: [1], y: { z: 2 } }));
