// this: method calls, extracted methods, call/apply/bind, arrows, callbacks, sloppy vs strict.
"use strict";
const obj = { name: "obj", whoAmI() { return this === undefined ? "undefined" : this.name; }, arrow: () => typeof this, later() { return () => this.name; } };
const extracted = obj.whoAmI;
console.log(obj.whoAmI(), extracted(), extracted.call({ name: "called" }), extracted.apply({ name: "applied" }, []), obj.later()());
const bound = extracted.bind({ name: "bound" });
console.log(bound(), bound.call({ name: "ignored" }), bound.name, bound.length, new ((function F(a, b) { this.s = a + b; }).bind(null, 1))(2).s);
console.log(obj.arrow(), [1].map(function () { return this; }, "thisArg")[0], [1].map(function () { return this; })[0]);
function Counter() { this.count = 0; setTimeoutLike(() => { this.count++; }); }
function setTimeoutLike(fn) { fn(); }
console.log(new Counter().count);
const sloppy = new Function("return this === globalThis");
console.log(sloppy(), sloppy.call(5) === false, (function () { return typeof this; }).call(5));
class K { m() { return this; } static s() { return this === K; } }
const m = new K().m;
console.log(m(), K.s(), (0, K.s)());
const chain = { a: { b: { me() { return this === chain.a.b; } } } };
console.log(chain.a.b.me(), (chain.a.b.me)(), (0, chain.a.b.me)());
