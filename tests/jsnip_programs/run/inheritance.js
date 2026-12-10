// Inheritance with classes: super calls, super properties, overriding, static inheritance, mixins, instanceof chains, toString.
class Animal {
  static count = 0;
  constructor(name) { this.name = name; Animal.count++; }
  speak() { return `${this.name} makes a sound`; }
  get description() { return `an animal called ${this.name}`; }
  static create(name) { return new this(name); }
  toString() { return `[${this.constructor.name} ${this.name}]`; }
}
class Dog extends Animal {
  constructor(name, breed) { super(name); this.breed = breed; }
  speak() { return super.speak() + " (woof)"; }
  get description() { return super.description + ", a " + (this.breed ?? "mutt"); }
}
class Puppy extends Dog { speak() { return super.speak().replace("woof", "yip"); } }
const d = new Dog("rex", "collie"), p = Puppy.create("bit");
console.log(d.speak(), p.speak(), d.description, p.description, String(p), `${d}`, Animal.count, Puppy.count);
console.log(p instanceof Puppy, p instanceof Dog, p instanceof Animal, Object.getPrototypeOf(Puppy) === Dog, Puppy.create === Animal.create);
const Serializable = (Base) => class extends Base { serialize() { return JSON.stringify(this); } };
const Named = (Base) => class extends Base { get label() { return "#" + this.name; } };
class Cat extends Serializable(Named(Animal)) { constructor(name) { super(name); this.lives = 9; } }
const cat = new Cat("tom");
console.log(cat.serialize(), cat.label, cat.speak(), cat instanceof Animal, Object.getPrototypeOf(Cat.prototype).constructor.name);
class Temperature {
  #c;
  constructor(c) { this.#c = c; }
  static fromF(f) { return new this((f - 32) * 5 / 9); }
  valueOf() { return this.#c; }
  [Symbol.toPrimitive](hint) { return hint === "string" ? `${this.#c.toFixed(1)}C` : this.#c; }
}
class Reading extends Temperature { constructor(c, where) { super(c); this.where = where; } }
const r = Reading.fromF(212);
console.log(`${r}`, r + 0, r > 99, r instanceof Reading, r.where);
class Base2 { method() { return "base"; } }
class Derived2 extends Base2 { method() { return "derived"; } callBase() { return super.method(); } arrowSuper() { return (() => super.method())(); } }
console.log(new Derived2().method(), new Derived2().callBase(), new Derived2().arrowSuper());
try { class Bad extends Animal { constructor() { } } new Bad(); } catch (e) { console.log(e.constructor.name, e.message); }
try { class Bad2 extends 5 {} } catch (e) { console.log(e.constructor.name, e.message); }
class NullBase extends null { static make() { return Object.create(NullBase.prototype); } }
console.log(Object.getPrototypeOf(NullBase.prototype), typeof NullBase.make());
