// Calls whose last argument is an object literal, to functions whose parameter there is an object
// pattern (JsFunc.kw, jsCallKw): the literal's values passed as they are, the object never made.
// Every case here must print what Node prints: where the object could be seen it is made (a getter
// on Object.prototype), and where the function does not take the values so, it is passed as ever.
const out = [];
const log = (...a) => out.push(a.map(String).join(" "));

// Names given, left out, in another order, and given but not read.
function g(a, b = 1, { c = 2, d = "d" } = {}) { return [a, b, c, d].join(","); }
log("all", g(0, undefined, { c: 3, d: 4 }));
log("some", g(0, 5, { d: 4 }));
log("order", g(0, 5, { d: 4, c: 3 }));
log("extra", g(0, 5, { e: 9, c: 3 }));
log("none", g(0, 5, {}));
log("absent", g(0), g(0, 2), g(0, 2, undefined));
log("undefined given", g(0, 5, { c: undefined }));

// A name left out is read from Object.prototype, as the object would find it.
Object.prototype.c = "from Object.prototype";
log("inherited", g(0, 5, { d: 4 }));
delete Object.prototype.c;
log("inherited gone", g(0, 5, { d: 4 }));
function h({ toString, valueOf, hasOwnProperty }) { return [typeof toString, typeof valueOf, typeof hasOwnProperty].join(","); }
log("Object.prototype's own", h({ valueOf: 1 }));

// A getter on Object.prototype sees the object: one object, the literal's own keys, its values.
let seen = [];
Object.defineProperty(Object.prototype, "q", { configurable: true, get() { seen.push(this); return Object.keys(this).join("+"); } });
Object.defineProperty(Object.prototype, "r", { configurable: true, get() { seen.push(this); return this.a + this.b; } });
function k({ a, q, r, b }) { return [a, q, r, b].join(","); }
log("getter", k({ a: 1, b: 2, z: 3 }), seen.length, seen[0] === seen[1], Object.getPrototypeOf(seen[0]) === Object.prototype);
seen = [];
log("getter again", k({ b: "y", a: "x" }), seen.length, seen[0] === seen[1]);
delete Object.prototype.q;
delete Object.prototype.r;
function proto({ __proto__: p, constructor: c }) { return [p === Object.prototype, c === Object].join(","); }
log("__proto__", proto({ x: 1 }));

// Literals that are not plain: a getter, a method, a spread, __proto__, a computed key, five keys.
function m({ a, b }) { return [a, typeof b].join(","); }
log("literal getter", m({ a: 1, get b() { return 2; } }));
log("literal method", m({ a: 1, b() { return super.toString === Object.prototype.toString; } }));
log("literal spread", m({ ...{ a: 1 }, b: 2 }));
log("literal __proto__", m({ __proto__: { a: "inherited a" }, b: 2 }));
const key = "a";
log("literal computed", m({ [key]: 1, b: 2 }));
log("literal five", m({ a: 1, b: 2, c: 3, d: 4, e: 5 }));
log("string key", m({ "a": "quoted", "b-c": 2 }));

// Functions that do not take the values so: a rest in the pattern, arguments, a plain name, more
// than three parameters, a generator, an async function, a bound function, a class's constructor.
function rest({ a, ...others }) { return a + ":" + Object.keys(others).join("+"); }
log("rest", rest({ a: 1, b: 2, c: 3 }));
function args({ a }) { return [a, typeof arguments[0], arguments[0].a].join(","); }
log("arguments", args({ a: 1 }));
function named(o) { o.added = true; return o; }
const made = named({ a: 1 });
log("plain name", made.a, made.added, Object.keys(made).join("+"));
function four(a, b, c, { d }) { return d; }
log("four parameters", four(1, 2, 3, { d: 4 }));
function* gen({ a, b = 2 }) { yield a; yield b; }
log("generator", [...gen({ a: 1 })].join(","));
async function asy({ a }) { return a; }
asy({ a: "async" }).then((v) => log("async", v));
const bound = g.bind(null, 7);
log("bound", bound(8, { c: 9 }));
class C { constructor({ a, b = "b" }) { this.v = a + b; } method(x, { y }) { return this.v + x + y; } }
const c = new C({ a: "a" });
log("constructor", c.v, "method", c.method(1, { y: 2 }));
const obj = { m({ a }) { return [this === obj, a].join(","); } };
log("object method", obj.m({ a: 1 }));

// The pattern somewhere else than the literal; a pattern first.
function first({ a }, b) { return a + "," + b; }
log("pattern first", first({ a: 1 }, 2), first({ a: 1 }));
function second(a, { b }) { return a + "," + b; }
log("literal first", (() => { try { return second({ b: 1 }); } catch (e) { return e.constructor.name + ": " + e.message; } })());

// A site that calls two functions in turn, and a default that calls through the same site again.
function p1({ a, b }) { return "p1 " + a + b; }
function p2({ b, z = "z", a }) { return "p2 " + a + b + z; }
const sites = [];
for (const f of [p1, p2, p1, p2]) sites.push(f({ a: 1, b: 2 }));
log("two functions", sites.join(" | "));
// (One site: outer's default calls through it again, with a function of other names, before
// outer has read its last name.)
function viaSite(f, v) { return f({ b: "B", c: v }); }
function p3({ c, b }) { return "p3 " + b + c; }
function outer({ b, a = viaSite(p3, "inner"), c, d = "d" }) { return [a, b, c, d].join(","); }
log("reentered", viaSite(outer, "outer"), viaSite(p3, "again"), viaSite(outer, "outer again"));

// A function reassigned between calls, and an argument that reassigns it.
let f = function ({ a }) { return "first " + a; };
const calls = [];
for (let i = 0; i < 3; i++) {
  calls.push(f({ a: i }));
  f = i % 2 === 0 ? function (o) { return "plain " + o.a; } : function ({ a, b = "-" }) { return "second " + a + b; };
}
log("reassigned", calls.join(" | "));
let target = function ({ a }) { return "old " + a; };
log("callee first", target({ a: (target = function ({ a }) { return "new " + a; }, 1) }), target({ a: 2 }));

// The order things are worked out in, and names given to functions in the literal.
const order = [];
const t = (x) => { order.push(x); return x; };
function ord(a, b, { c, d }) { return [a, b, c, d].join(""); }
log("order of", ord(t("a"), t("b"), { c: t("c"), d: t("d") }), order.join(""));
function names({ fn, arrow, cls }) { return [fn.name, arrow.name, cls.name].join(","); }
log("names", names({ fn: function () {}, arrow: () => 1, cls: class {} }));

// Nested patterns, a pattern's own default, and its dead zone.
function nested({ a: { b, c = "c" }, d: [e, f2 = "f"] }) { return [b, c, e, f2].join(","); }
log("nested", nested({ a: { b: 1 }, d: [2] }));
function dz({ a = b, b }) { return a; }
log("dead zone", (() => { try { return dz({ b: 1 }); } catch (e) { return e.constructor.name + ": " + e.message; } })(), dz({ a: "given", b: 1 }));
function whole({ a } = { a: "whole default" }) { return a; }
log("whole default", whole(), whole({}), whole({ a: 1 }));
log("primitive", (function ({ length }) { return length; })("abc"));
// (Only the class: V8 words this one "of 'object null'", Lykos "of 'null'".)
log("null", (() => { try { return (function ({ a }) { return a; })(null); } catch (e) { return e.constructor.name; } })());
log("length", (function ({ a }, b = 1) {}).length, (function (a, { b }) {}).length);
log("toString", (function ({ a = 1 }) { return a; }).toString());

// Many calls, each passing its own values.
let sum = 0;
function add({ x, y = 1 }) { return x + y; }
for (let i = 0; i < 1000; i++) sum += add(i % 2 ? { x: i } : { x: i, y: 2 });
log("sum", sum);

setTimeout(() => { for (const l of out) console.log(l); }, 0);
