// Exceptions: try, catch, finally, the error types and their messages.
function attempt(f) {
  try { return f(); } catch (e) { return (e && e.constructor ? e.constructor.name : typeof e) + ": " + (e && e.message !== undefined ? e.message : e); }
}
console.log(attempt(() => null.x));
console.log(attempt(() => undefined.foo.bar));
console.log(attempt(() => { const o = {}; o.method(); }));
console.log(attempt(() => { let n; n(); }));
console.log(attempt(() => { const o = { a: {} }; o.a.b(); }));
console.log(attempt(() => { throw new RangeError("out of range"); }));
console.log(attempt(() => { throw "plain"; }));
console.log(attempt(() => { throw { message: "object" }; }));
console.log(attempt(() => new (function () {}.prototype.constructor)() && missingName));
console.log(attempt(() => 1n + 1));
console.log(attempt(() => Symbol() + ""));
console.log(attempt(() => new 5));
console.log(attempt(() => [].reduce((a, b) => a)));
console.log(attempt(() => "x".repeat(-1)));
console.log(attempt(() => new Array(-1)));
console.log(attempt(() => { "use strict"; Object.freeze([1]).push(2); }));
function order() {
  const log = [];
  try { log.push("try"); throw new Error("e"); }
  catch (e) { log.push("catch " + e.message); return log; }
  finally { log.push("finally"); }
}
console.log(order());
function override() { try { return "try"; } finally { return "finally"; } }
console.log(override());
function nested() {
  try { try { throw new TypeError("inner"); } finally { console.log("inner finally"); } }
  catch (e) { return e instanceof TypeError && e instanceof Error; }
}
console.log(nested());
const e = new Error("msg", { cause: "why" });
console.log(e.name, e.message, e.cause, String(e), e instanceof Error, Object.prototype.toString.call(e));
