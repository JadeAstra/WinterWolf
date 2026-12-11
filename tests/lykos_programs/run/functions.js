// Functions: this, call, apply, bind, arguments, defaults, rest and spread, names.
function show() { return this === undefined ? "undefined" : this === globalThis ? "global" : typeof this; }
function strictShow() { "use strict"; return this === undefined ? "undefined" : typeof this; }
const holder = { show, strictShow };
console.log(show(), strictShow(), holder.show(), holder.strictShow(), show.call(5), strictShow.call(5), strictShow.call(null));
function sum(...xs) { return xs.reduce((a, b) => a + b, 0); }
console.log(sum(), sum(1, 2, 3), sum(...[4, 5], 6), sum.apply(null, [7, 8]), Math.max(...[3, 9, 2]));
const bound = sum.bind(null, 100);
console.log(bound(1), bound.name, bound.length, sum.name, sum.length, (function (a, b = 1, c) {}).length, ((...r) => r).length);
function args() { return [arguments.length, arguments[0], Array.from(arguments), typeof arguments]; }
console.log(args(), args(1, "two"), (function () { return arguments; })(1, 2));
function defaults(a, b = a * 2, c = () => a + b) { a = 10; return [a, b, c()]; }
console.log(defaults(1), defaults(1, 1), defaults(1, undefined, undefined));
const named = function inner() { return typeof inner; };
console.log(named(), named.name, typeof inner, (() => {}).name, (function () {}).name);
const fact = function f(n) { return n <= 1 ? 1 : n * f(n - 1); };
console.log(fact(10), fact(20), fact(25));
const obj = { name: "obj", regular() { return [this.name, (() => this.name)()]; } };
console.log(obj.regular(), obj.regular.call({ name: "other" }));
function Point(x, y) { this.x = x; this.y = y; }
Point.prototype.norm = function () { return Math.sqrt(this.x * this.x + this.y * this.y); };
const p = new Point(3, 4);
console.log(p, p.norm(), p instanceof Point, p.constructor === Point, Object.keys(p), typeof Point.prototype);
function Factory() { return { made: true }; }
console.log(new Factory(), new Point(1, 2).constructor.name);
console.log(String(sum).slice(0, 8), typeof Function.prototype, Function.prototype.call.length);
const compose = (...fns) => x => fns.reduceRight((v, f) => f(v), x);
console.log(compose(x => x + 1, x => x * 2)(5));
function deep(n) { return n === 0 ? 0 : 1 + deep(n - 1); }
console.log(deep(2000));
