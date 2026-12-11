// Classes: constructors, methods, accessors, static members, inheritance, super, fields, private names.
class Animal {
  static count = 0;
  legs = 4;
  #secret = "hidden";
  constructor(name) { this.name = name; Animal.count++; }
  speak() { return `${this.name} makes a sound`; }
  get description() { return `${this.name} with ${this.legs} legs`; }
  set nickname(v) { this._nick = v.toUpperCase(); }
  reveal() { return this.#secret; }
  static create(name) { return new this(name); }
  #privateMethod() { return "pm:" + this.name; }
  callPrivate() { return this.#privateMethod(); }
  static isAnimal(x) { return #secret in x; }
}
class Dog extends Animal {
  legs = 4;
  constructor(name, breed) { super(name); this.breed = breed; }
  speak() { return super.speak() + " (woof)"; }
  get description() { return "Dog: " + super.description; }
  toString() { return `Dog(${this.name})`; }
}
class Bird extends Animal { legs = 2; fly = () => this.name + " flies"; }
const a = new Animal("generic");
const d = new Dog("Rex", "lab");
const b = Bird.create("Tweety");
console.log(a.speak(), d.speak(), b.speak(), b.fly());
console.log(a.description, d.description, b.description);
d.nickname = "rexy";
console.log(d._nick, d.reveal(), d.callPrivate(), Animal.count, Dog.count, Animal.isAnimal(d), Animal.isAnimal({}));
console.log(a, d, b);
console.log(d instanceof Dog, d instanceof Animal, Object.getPrototypeOf(Dog) === Animal, typeof Animal, Animal.name, Dog.length, `${d}`);
console.log(Animal, Dog, class {}, class Named {});
console.log(Object.getOwnPropertyNames(Animal.prototype), Object.keys(d));
try { Animal("x"); } catch (e) { console.log(e.message); }
try { d.reveal.call({}); } catch (e) { console.log(e.message); }
class Base { constructor() { this.kind = new.target.name; } }
class Derived extends Base {}
console.log(new Derived().kind, new Base().kind);
class NoSuper extends Base { constructor() { } }
try { new NoSuper(); } catch (e) { console.log(e.constructor.name, e.message); }
class Twice extends Base { constructor() { super(); super(); } }
try { new Twice(); } catch (e) { console.log(e.message); }
class Counter {
  static #instances = 0;
  #n = 0;
  static { Counter.label = "counter"; }
  constructor() { Counter.#instances++; }
  inc() { this.#n++; return this; }
  get value() { return this.#n; }
  static get instances() { return Counter.#instances; }
}
const c = new Counter().inc().inc();
new Counter();
console.log(c.value, Counter.instances, Counter.label, c);
class MyError extends Error {
  constructor(msg) { super(msg); this.name = "MyError"; }
}
try { throw new MyError("custom"); } catch (e) { console.log(e instanceof MyError, e instanceof Error, e.name, e.message, String(e)); }
class List extends Array { sum() { return this.reduce((x, y) => x + y, 0); } }
const l = new List();
l.push(1, 2, 3);
console.log(l.sum(), l.length, Array.isArray(l), l instanceof List);
const key = "dynamic";
class Computed { [key]() { return "computed"; } static [key + "S"] = 5; ["str" + "ing"] = "field"; }
console.log(new Computed().dynamic(), Computed.dynamicS, new Computed().string, Computed.prototype.dynamic.name);
const Anon = class { who() { return "anon"; } };
console.log(Anon.name, new Anon().who());
class Point { constructor(x, y) { Object.assign(this, { x, y }); } add(o) { return new Point(this.x + o.x, this.y + o.y); } }
console.log(new Point(1, 2).add(new Point(3, 4)));
const objWithSuper = { __proto__: { hi() { return "proto hi"; } }, hi() { return super.hi() + "!"; } };
console.log(objWithSuper.hi());
