// Sloppy-mode rules against strict ones: this, assignment to undeclared names, arguments, delete, read-only writes, duplicate parameters.
function sloppyThis() { return typeof this; }
function strictThis() { "use strict"; return typeof this; }
console.log(sloppyThis(), strictThis(), sloppyThis.call(5), strictThis.call(5), sloppyThis.call(null), strictThis.call(null));
function leak() { leaked = "global now"; }
leak();
console.log(leaked, globalThis.leaked, delete globalThis.leaked, typeof leaked);
function strictLeak() { "use strict"; try { notDeclared = 1; } catch (e) { return e.constructor.name + ": " + e.message; } }
console.log(strictLeak());
function args(a, b) { arguments[0] = "changed"; b = "b changed"; return [a, arguments[1], arguments.length]; }
function strictArgs(a, b) { "use strict"; arguments[0] = "changed"; b = "b changed"; return [a, arguments[1], arguments.length]; }
console.log(args(1, 2), strictArgs(1, 2), args(1));
function callee() { return typeof arguments.callee; }
function strictCallee() { "use strict"; try { return arguments.callee; } catch (e) { return e.constructor.name; } }
console.log(callee(), strictCallee());
const frozen = Object.freeze({ x: 1 });
function sloppyWrite() { frozen.x = 2; return frozen.x; }
function strictWrite() { "use strict"; try { frozen.x = 2; } catch (e) { return e.message; } }
console.log(sloppyWrite(), strictWrite());
var globalVar = 1;
console.log(delete globalVar, typeof globalVar, delete Object.prototype, (function () { "use strict"; try { delete Object.prototype; } catch (e) { return e.message; } })());
function dup(a, a) { return a; }
console.log(dup(1, 2), dup.length);
console.log((function () { return this === globalThis; })(), (() => this === globalThis)(), typeof globalThis);
console.log(eval("var fromEval = 3; fromEval"), typeof fromEval, (function () { "use strict"; eval("var inner = 1"); return typeof inner; })());
console.log(0 === -0, (function () { return 010; }).toString().includes("010") ? "octal kept in source" : "", 010, 0o10, 08.5);
