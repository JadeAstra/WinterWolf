// Property sites, direct calls and global sites (the Lykos plan, J6): what must stop a kept place
// from being used: a setter or a read-only property put on a prototype later, an object that may
// not grow, a prototype changed, a proxy, an error, a typed array, a global deleted or made a getter.
function P(x) { this.x = x; }
const log = [];
for (let i = 0; i < 3; i++) log.push(new P(i).x);
// A setter on the prototype, after the site has added x three times.
Object.defineProperty(P.prototype, "x", { set(v) { log.push("set " + v); }, get() { return "got"; }, configurable: true });
const p = new P(7);
log.push(p.x, Object.keys(p).length);
delete P.prototype.x;
// Read-only on the prototype.
Object.defineProperty(P.prototype, "x", { value: "ro", writable: false, configurable: true });
const q = new P(8);
log.push(q.x, Object.keys(q).length);
delete P.prototype.x;
log.push(new P(9).x);
// Not extensible, frozen.
function setY(o, v) { o.y = v; return o.y; }
setY({}, 1); setY({}, 2);
const ne = Object.preventExtensions({});
log.push(setY(ne, 3));
const fr = Object.freeze({ y: 1 });
log.push(setY(fr, 4));
const ok = { y: 1 }; setY(ok, 5); setY(ok, 6); log.push(ok.y);
// The prototype changed.
function getZ(o) { return o.z; }
const base1 = { z: "one" }, base2 = { z: "two" };
const c = Object.create(base1);
log.push(getZ(c), getZ(c));
Object.setPrototypeOf(c, base2);
log.push(getZ(c));
base2.z = "two again";
log.push(getZ(c));
c.z = "own";
log.push(getZ(c), getZ(Object.create(base2)));
// A proxy, an error, a typed array, a string.
const px = new Proxy({ z: "target" }, { get(t, k) { return "trap " + String(k); } });
log.push(getZ(px));
const e = new Error("m"); e.z = "err";
log.push(getZ(e), getZ({ z: 1 }));
function getStack(o) { return typeof o.stack; }
log.push(getStack({ stack: 1 }), getStack(new Error("x")), getStack({ stack: "s" }));
function getInf(o) { return o.Infinity; }
log.push(getInf({ Infinity: 1 }), getInf(new Uint8Array(2)));
// A getter on the prototype, read by a site.
class G { get v() { return "getter"; } }
function getV(o) { return o.v; }
log.push(getV(new G()), getV({ v: "plain" }), getV(new G()));
// Methods replaced on the prototype.
class M { m() { return 1; } }
const mo = new M();
function callM(o) { return o.m(); }
log.push(callM(mo), callM(mo));
M.prototype.m = function () { return 2; };
log.push(callM(mo));
mo.m = () => 3;
log.push(callM(mo), callM(new M()));
// Globals shadowed later.
log.push(typeof Math.abs);
globalThis.Math2 = 5;
function readMath2() { return Math2; }
log.push(readMath2());
globalThis.Math2 = 6;
log.push(readMath2());
delete globalThis.Math2;
try { readMath2(); } catch (err) { log.push(err.constructor.name); }
Object.defineProperty(globalThis, "Math2", { get() { return "getter"; }, configurable: true });
log.push(readMath2());
// Direct calls: arity, this, arguments-free functions, constructors.
function two(a, b) { return [a, b, typeof this]; }
log.push(JSON.stringify(two()), JSON.stringify(two(1)), JSON.stringify(two(1, 2, 3)));
"use strict";
const obj = { two };
log.push(JSON.stringify(obj.two(1, 2)));
function K(a) { this.a = a; }
log.push(new K(4).a, [3, 1, 2].sort((a, b) => a - b).join(), [1, 2, 3].map(x => x * 2).join(), [1, 2, 3].reduce((a, b) => a + b));
class C2 { constructor(a) { this.a = a; } }
try { C2(1); } catch (err) { log.push(err.message); }
console.log(log.join(" | "));
// A typed array's length, read without its getter while that is the getter it comes to; each way
// round that read as the getter would have it.
{
  const lens = [];
  const len = (t) => { const r = []; for (let i = 0; i < 3; i++) r.push(t.length); return r.join("/"); };
  const ta = new Uint8Array(4);
  lens.push(len(ta));
  class Longer extends Uint16Array { get length() { return 99; } }
  lens.push(len(new Longer(2)));
  const own = new Int8Array(3);
  Object.defineProperty(own, "length", { value: "own" });
  lens.push(len(own), len(ta));
  const child = Object.create(ta);
  try { len(child); } catch (e) { lens.push(e.constructor.name); }
  const proto = Object.getPrototypeOf(Uint8Array.prototype);
  const getter = Object.getOwnPropertyDescriptor(proto, "length").get;
  Object.defineProperty(proto, "length", { get() { return "redefined"; }, configurable: true });
  lens.push(len(ta));
  Object.defineProperty(proto, "length", { get: getter, configurable: true });
  lens.push(len(ta));
  delete proto.length;
  lens.push(len(ta));
  Object.defineProperty(proto, "length", { get: getter, configurable: true });
  lens.push(len(ta));
  Object.setPrototypeOf(ta, { length: "data" });
  lens.push(len(ta));
  Object.setPrototypeOf(ta, Uint8Array.prototype);
  ta.buffer.transfer();
  lens.push(len(ta));
  console.log(lens.join(" "));
}
