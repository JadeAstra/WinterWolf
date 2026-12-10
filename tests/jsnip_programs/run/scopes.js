// Hoisting, the dead zone, shadowing.
console.log(typeof hoisted, typeof later, v);
function hoisted() { return 1; }
var v = 5;
var later = function () {};
try { console.log(tdz); } catch (e) { console.log(e.name, e.message); }
let tdz = 1;
try { useBefore(); } catch (e) { console.log(e.constructor.name, e.message); }
function useBefore() { return k; }
const k = 2;
console.log(useBefore());
try { const c = 1; c = 2; } catch (e) { console.log(e.message); }
try { undeclared; } catch (e) { console.log(e instanceof ReferenceError, e.message); }
implicitGlobal = 7;
console.log(implicitGlobal, globalThis.implicitGlobal);
(function () { "use strict"; try { strictGlobal = 1; } catch (e) { console.log(e.message); } })();
function shadow(a) { var a; return a; }
console.log(shadow(3));
function params(a, b = a + 1, ...rest) { return [a, b, rest, arguments.length]; }
console.log(params(1), params(1, 2, 3, 4), params.length);
switch (1) { case 0: let s = "zero"; break; case 1: try { console.log(s); } catch (e) { console.log(e.message); } }
