// Prototype chains: constructor functions, Object.create, instanceof, inheritance by hand, shadowing.
function Animal(name) { this.name = name; }
Animal.prototype.speak = function () { return this.name + " makes a sound"; };
Animal.prototype.legs = 4;
function Bird(name) { Animal.call(this, name); }
Bird.prototype = Object.create(Animal.prototype);
Bird.prototype.constructor = Bird;
Bird.prototype.legs = 2;
Bird.prototype.speak = function () { return Animal.prototype.speak.call(this) + ", tweet"; };
const b = new Bird("robin"), a = new Animal("cat");
console.log(b.speak(), a.speak(), b.legs, a.legs, b instanceof Bird, b instanceof Animal, a instanceof Bird, b.constructor.name);
console.log(Object.getPrototypeOf(b) === Bird.prototype, Animal.prototype.isPrototypeOf(b), b.hasOwnProperty("legs"), "legs" in b);
b.legs = 1;
console.log(b.legs, Bird.prototype.legs, delete b.legs, b.legs);
const base = { greet() { return "base " + this.id; } };
const derived = Object.create(base, { id: { value: 7, enumerable: true } });
console.log(derived.greet(), Object.keys(derived), derived);
const bare = Object.create(null);
bare.x = 1;
console.log(typeof bare.toString, Object.keys(bare), "x" in bare);
function Shape() {}
Shape.prototype.area = function () { return 0; };
class Square extends Shape { constructor(s) { super(); this.s = s; } area() { return this.s ** 2; } }
console.log(new Square(3).area(), new Square(2) instanceof Shape, Object.getPrototypeOf(Square) === Shape, Square.prototype.__proto__ === Shape.prototype);
console.log(typeof Animal.prototype, Animal.prototype.constructor === Animal, (() => 1).prototype, Object.getOwnPropertyNames(function f(a) {}).sort());
Array.prototype.last = function () { return this[this.length - 1]; };
console.log([1, 2, 3].last(), Object.keys([1]));
delete Array.prototype.last;
