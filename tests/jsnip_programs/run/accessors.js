// Getters and setters: in object literals, classes, defineProperty; inherited; static.
const temp = { _c: 20, get f() { return this._c * 9 / 5 + 32; }, set f(v) { this._c = (v - 32) * 5 / 9; } };
temp.f = 212;
console.log(temp._c, temp.f, Object.getOwnPropertyDescriptor(temp, "f").set !== undefined, temp);
class Box {
  #v = 0;
  static #made = 0;
  constructor(v) { this.#v = v; Box.#made++; }
  get value() { return this.#v; }
  set value(v) { if (v < 0) throw new RangeError("negative"); this.#v = v; }
  static get made() { return Box.#made; }
}
const b = new Box(3);
b.value = 7;
try { b.value = -1; } catch (e) { console.log(e.message); }
new Box(1);
console.log(b.value, Box.made, Object.keys(b), "value" in b, b.hasOwnProperty("value"));
const counter = {};
let reads = 0;
Object.defineProperty(counter, "n", { get() { return ++reads; }, enumerable: false, configurable: true });
console.log(counter.n, counter.n, Object.keys(counter), JSON.stringify(counter), counter);
const child = Object.create(temp);
child.f = 32;
console.log(child._c, temp._c, Object.keys(child));
const onlyGet = { get x() { return 1; } };
onlyGet.x = 2;
console.log(onlyGet.x);
(function () { "use strict"; try { onlyGet.x = 3; } catch (e) { console.log(e.constructor.name, e.message); } })();
class Sub extends Box { get value() { return "sub:" + super.value; } }
const s = new Sub(9);
console.log(s.value, Object.getOwnPropertyNames(Box.prototype), typeof Object.getOwnPropertyDescriptor(Box.prototype, "value").get);
