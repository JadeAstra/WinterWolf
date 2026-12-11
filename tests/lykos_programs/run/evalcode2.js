// eval and new Function: direct and indirect, scopes they see, var leaking, strict code, completion values, errors.
var g = "global";
function scopes() {
  var g = "local";
  const direct = eval("g"), indirect = (0, eval)("g"), viaName = globalThis.eval("g");
  return [direct, indirect, viaName];
}
console.log(scopes());
function leaks() { eval("var made = 1"); return typeof made; }
function strictNoLeak() { "use strict"; eval("var made = 1"); return typeof made; }
console.log(leaks(), strictNoLeak(), eval("'use strict'; var x9 = 1; typeof x9"), typeof x9);
console.log(eval("1; 2; if (true) { 3 } else { 4 }"), eval("for (var i = 0; i < 3; i++) i * 10"), eval("let q = 5"), eval(""), eval("{}"), eval("({})"), eval(42), eval([1]));
const add = new Function("a", "b = 10", "return a + b");
console.log(add(1), add(1, 2), add.length, add.name, typeof new Function("return this")());
const counter = new Function("let n = 0; return () => ++n")();
counter(); console.log(counter());
function closureInEval() { const secret = 41; return eval("(() => secret + 1)")(); }
console.log(closureInEval());
function argsInEval(a) { return eval("arguments.length + a"); }
console.log(argsInEval(5, 6));
class C { m() { return eval("this === c"); } }
const c = new C();
console.log(c.m());
for (const bad of ["1 +", "let let = 1", "return 1", "break", "new.target", "super.x", "await 1;"]) {
  try { eval(bad); console.log("ran", bad); } catch (e) { console.log(e.constructor.name, e.message); }
}
try { new Function("a", "b", "return a +"); } catch (e) { console.log(e.constructor.name, e.message); }
try { eval("undefinedThing"); } catch (e) { console.log(e.constructor.name, e.message); }
const fns = ["x", "x * 2", "x ** 2"].map(body => new Function("x", "return " + body));
console.log(fns.map(f => f(7)));
let shadowed = "outer";
{ let shadowed = "block"; console.log(eval("shadowed")); }
console.log(eval("var redeclared = 1; redeclared + 1"), redeclared);
