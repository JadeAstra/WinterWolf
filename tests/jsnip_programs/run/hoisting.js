// Hoisting and scopes: var and function hoisting, let in blocks, shadowing, closures over loop variables, the dead zone.
console.log(typeof hoisted, hoistedFn(), typeof notYet);
var hoisted = 1;
function hoistedFn() { return "fn hoisted"; }
var notYet = function () {};
{ let inner = "block"; var leaks = "var leaks"; console.log(inner); }
console.log(typeof inner, leaks);
const fns = [];
for (var i = 0; i < 3; i++) fns.push(() => i);
const fns2 = [];
for (let j = 0; j < 3; j++) fns2.push(() => j);
console.log(fns.map(f => f()), fns2.map(f => f()));
let shadow = "outer";
{ let shadow = "inner"; console.log(shadow); }
console.log(shadow);
function tdz() { try { return before; } catch (e) { return e.constructor.name + ": " + e.message; } let before = 1; }
console.log(tdz());
try { classUse(); } catch (e) { console.log(e.message); }
function classUse() { return new Later(); }
class Later {}
console.log(classUse() instanceof Later);
function params(a, b = a * 2, c = () => a + b) { a = 10; return [a, b, c()]; }
console.log(params(1));
switch (1) { case 1: let inSwitch = "switch scope"; console.log(inSwitch); }
const counter = (() => { let c = 0; return { inc: () => ++c, get: () => c }; })();
counter.inc(); counter.inc();
console.log(counter.get(), typeof c);
if (true) { function inBlock() { return "block fn"; } console.log(inBlock()); }

