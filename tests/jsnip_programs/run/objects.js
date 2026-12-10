// Objects: literals, keys and their order, accessors, descriptors, prototypes.
const o = { b: 1, a: 2, 10: "ten", 2: "two", "x y": 3, [`comp${1}`]: 4 };
console.log(o, Object.keys(o), o["x y"], o.comp1, o[10], "a" in o, "z" in o, o.hasOwnProperty("b"));
o.c = 5; delete o.b; o.a += 10;
console.log(Object.entries(o), Object.values(o).length);
const acc = {
  _v: 1,
  get v() { return this._v * 10; },
  set v(x) { this._v = x; },
  method() { return "m" + this._v; },
  arrow: () => typeof this,
};
acc.v = 4;
console.log(acc.v, acc.method(), acc, Object.getOwnPropertyDescriptor(acc, "v").get.name);
const frozen = Object.freeze({ k: 1 });
frozen.k = 2;
console.log(frozen.k, Object.isFrozen(frozen), Object.isSealed({}), Object.isExtensible(frozen));
(function () { "use strict"; try { frozen.k = 3; } catch (e) { console.log(e.constructor.name + ": " + e.message); } })();
const proto = { greet() { return "hi " + this.name; } };
const child = Object.create(proto);
child.name = "kid";
console.log(child.greet(), Object.getPrototypeOf(child) === proto, proto.isPrototypeOf(child), child, Object.keys(child));
const d = {};
Object.defineProperty(d, "hidden", { value: 42, enumerable: false });
Object.defineProperty(d, "ro", { value: 1, writable: false, enumerable: true });
d.ro = 2;
console.log(d, d.hidden, JSON.stringify(Object.getOwnPropertyDescriptor(d, "ro")), Object.getOwnPropertyNames(d));
const spread = { ...o, extra: true, a: "over" };
console.log(spread);
const nullProto = Object.create(null);
nullProto.x = 1;
console.log(nullProto, "toString" in nullProto);
console.log(Object.assign({}, { a: 1 }, null, { b: 2 }), Object.fromEntries([["p", 1], ["q", 2]]));
const counter = { count: 0, inc() { this.count++; return this; } };
console.log(counter.inc().inc().count);
console.log({}.toString(), Object.prototype.toString.call([]), Object.prototype.toString.call(null), String(Object(true)));
const sym = Symbol("tag");
const withSym = { [sym]: 1, regular: 2 };
console.log(withSym, Object.keys(withSym), Object.getOwnPropertySymbols(withSym).length);
