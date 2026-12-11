// The arguments object: mapped in sloppy functions with plain parameters, unmapped otherwise.
function mapped(a, b) { arguments[0] = "changed"; b = "b too"; return [a, arguments[1], arguments.length]; }
console.log(mapped(1, 2), mapped(1));
function extra(a) { arguments[1] = "x"; a = 5; return [arguments.length, arguments[0], arguments[1]]; }
console.log(extra(1, 2, 3));
function unmappedDefault(a = 0) { arguments[0] = 9; return a; }
function unmappedStrict(a) { "use strict"; a = 3; return arguments[0]; }
function unmappedRest(a, ...r) { a = 4; return arguments[0]; }
console.log(unmappedDefault(1), unmappedStrict(1), unmappedRest(1, 2));
function dup(x, x) { arguments[1] = "second"; return [x, arguments[0]]; }
console.log(dup(1, 2));
function deleted(a) { delete arguments[0]; arguments[0] = "new"; return [a, arguments[0]]; }
console.log(deleted(1));
function frozen(a) { Object.defineProperty(arguments, "0", { writable: false }); a = 2; return [a, arguments[0]]; }
console.log(frozen(1));
function redefined(a) { Object.defineProperty(arguments, "0", { value: "via define" }); return a; }
console.log(redefined(1));
function closure(a) { const get = () => a; arguments[0] = "seen by closure"; return get(); }
console.log(closure(1));
function shape() { return [typeof arguments, Array.isArray(arguments), Object.prototype.toString.call(arguments), Array.from(arguments), [...arguments], arguments.callee === shape]; }
console.log(shape(1, "two"));
function show() { return arguments; }
console.log(show(1, { a: 2 }), show());
const arrow = function () { return (() => arguments[0])(); };
console.log(arrow("outer's"));
function sum() { let t = 0; for (let i = 0; i < arguments.length; i++) t += arguments[i]; return t; }
console.log(sum(1, 2, 3, 4), sum.apply(null, [5, 6]), Math.max.apply(Math, [1, 9, 3]));
function strictCallee() { "use strict"; try { return arguments.callee; } catch (e) { return e.constructor.name; } }
console.log(strictCallee());
