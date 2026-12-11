// Direct eval: the caller's variables, this, arguments; var declarations reaching the caller.
var g = "global var";
let topLet = "top let";
function reads(a) { const local = "local"; let changing = 1; eval("changing = changing + a"); return eval("[a, local, changing, g, topLet, typeof notThere]"); }
console.log(reads(10));
function declares() { eval("var made = 'by eval'; function madeFn() { return made + '!'; }"); return [made, madeFn(), typeof made]; }
console.log(declares(), typeof made);
function shadowing() { var x = "outer x"; { let y = "block y"; eval("x = x + ' changed'"); console.log(eval("y")); } return x; }
console.log(shadowing());
function strictOne() { "use strict"; eval("var hidden = 1"); return typeof hidden; }
console.log(strictOne());
function thisAndArgs() { return eval("[this.tag, arguments.length, arguments[1]]"); }
console.log(thisAndArgs.call({ tag: "the this" }, "a", "b", "c"));
function constant() { const k = 1; try { eval("k = 2"); } catch (e) { return e.constructor.name + ": " + e.message; } }
console.log(constant());
function tdz() { try { eval("early"); } catch (e) { return e.constructor.name + ": " + e.message; } let early = 1; }
console.log(tdz());
function conflict() { let c = 1; { try { eval("var c = 2"); } catch (e) { return e.constructor.name + ": " + e.message; } } }
console.log(conflict());
function nested() { eval("var deep = 'deep var'"); return (() => deep)(); }
console.log(nested());
function evalInEval() { var v = 1; eval("eval('v = v + 41')"); return v; }
console.log(evalInEval());
const indirect = eval;
function notDirect() { var onlyHere = 1; try { return indirect("onlyHere"); } catch (e) { return e.constructor.name; } }
console.log(notDirect());
function del() { eval("var gone = 1"); const before = typeof gone; delete gone; return [before, typeof gone]; }
console.log(del());
eval("var atTop = 'top-level eval var'");
console.log(atTop, globalThis.atTop);
function returnsEvalFn() { return eval("(function (p) { return p * 2; })"); }
console.log(returnsEvalFn()(21), eval("1 + 1"), eval("let q = 5; q * q"), eval(7));
function params(p = 1) { var q = 2; eval("var p2 = p + q"); return p2; }
console.log(params());
const obj = { m() { return eval("this === obj"); } };
console.log(obj.m());
