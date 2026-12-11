// More classes: static inheritance, new.target, Symbol.species-free subclassing of built-ins, accessors on statics, fields order.
class Base {
  static registry = [];
  static register(x) { this.registry.push(x); return this; }
  constructor() { this.kind = new.target.name; this.order = ["base"]; }
}
class Child extends Base {
  field = this.order.push("field");
  constructor() { super(); this.order.push("child ctor"); }
}
console.log(new Child().order, new Child().kind, new Base().kind, Child.register(1) === Child, Base.registry, Object.hasOwn(Child, "registry"));
class MyArray extends Array { sum() { return this.reduce((a, b) => a + b, 0); } }
const ma = MyArray.from([1, 2, 3]);
console.log(ma.sum(), ma instanceof MyArray, ma.length, Array.isArray(ma), MyArray.of(4, 5).sum());
class MyError extends Error { constructor(m, code) { super(m); this.name = "MyError"; this.code = code; } }
const err = new MyError("bad", 7);
console.log(err.message, err.code, err instanceof Error, String(err), Object.prototype.toString.call(err));
function NoNew() { return new.target === undefined ? "called" : "constructed"; }
console.log(NoNew(), new NoNew() instanceof NoNew);
class Abstract { constructor() { if (new.target === Abstract) throw new TypeError("abstract"); } }
class Concrete extends Abstract {}
try { new Abstract(); } catch (e) { console.log(e.message); }
console.log(new Concrete() instanceof Abstract);
try { Child(); } catch (e) { console.log(e.constructor.name, e.message); }
const Anon = class {}; const Named = class Inner { who() { return Inner.name; } };
console.log(Anon.name, Named.name, new Named().who(), typeof Inner);
class Temp { static #count = 0; static next() { return ++Temp.#count; } static { Temp.started = "static block ran"; } }
console.log(Temp.next(), Temp.next(), Temp.started);
class P { #x = 1; static has(o) { return #x in o; } }
console.log(P.has(new P()), P.has({}));
class Getters { static get answer() { return 42; } get [Symbol.toStringTag]() { return "G"; } }
console.log(Getters.answer, String(new Getters()));
