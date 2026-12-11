// Code made at run time: indirect eval and new Function.
const top = "top-level const";
let counter = 0;
var shared = "a var";
const geval = eval;
console.log(geval("1 + 2"), geval("shared"), geval("top"), geval("typeof undefinedThing"), geval("counter++, counter"), counter);
geval("var madeByEval = 42; function evalFn() { return 'from eval'; }");
console.log(madeByEval, evalFn(), typeof globalThis.madeByEval);
console.log(geval("let local = 1; local + 1"), typeof local);
console.log(geval("1; if (true) {}"), geval("2; {}"), geval("3; var z;"), geval("for (let i = 0; i < 3; i++) i * 10"), geval(""), geval(5), geval({ a: 1 }));
const add = new Function("a", "b", "return a + b");
console.log(add(2, 3), add.length, add.name, String(add).includes("anonymous"), Function("return this")() === globalThis);
const multi = new Function("a, b", "c", "return [a, b, c].join('-')");
console.log(multi(1, 2, 3), new Function("return top + ' seen'")(), new Function()());
try { new Function("a", "return a +"); } catch (e) { console.log(e.constructor.name); }
try { new Function("/*", "*/){"); } catch (e) { console.log(e.constructor.name, e.message); }
try { geval("let x = ;"); } catch (e) { console.log(e.constructor.name); }
try { geval("throw new RangeError('thrown inside')"); } catch (e) { console.log(e.constructor.name, e.message); }
try { geval("top = 1"); } catch (e) { console.log(e.constructor.name, e.message); }
const before = Object.keys(globalThis).includes("madeByEval");
for (let i = 0; i < 3; i++) console.log(geval("'loop ' + " + i));
console.log(before, geval("'use strict'; var strictVar = 1; strictVar"), typeof strictVar);
const gen = new (Object.getPrototypeOf(function* () {}).constructor)("n", "yield n; yield n * 2;");
console.log([...gen(4)]);
console.log(geval("(function () { return typeof this; })()"), geval("this === globalThis"));
