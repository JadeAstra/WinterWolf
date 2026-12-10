// Spread and rest in calls, arrays and objects; arguments; default parameter scopes.
function f(a, b, ...rest) { return { a, b, rest, n: arguments.length }; }
console.log(f(...[1, 2, 3, 4]), f(..."xy"));
const merged = { ...{ a: 1, b: 2 }, ...null, ...undefined, ...{ b: 3 }, ..."hi", ...[9] };
console.log(merged);
const copy = [...[1, , 3]];
console.log(copy, copy.length, 1 in copy);
const { a, ...restObj } = { a: 1, b: 2, c: 3 };
console.log(a, restObj);
const max = (...nums) => nums.length ? Math.max(...nums) : -Infinity;
console.log(max(), max(1, 5, 3));
function sloppyArgs(x) { x = 10; return arguments[0]; }
function strictArgs(x) { "use strict"; x = 10; return arguments[0]; }
console.log(sloppyArgs(1), strictArgs(1));
const nested = [[1, 2], [3, [4, 5]]];
console.log([].concat(...nested), [...nested[1][1], ...nested[0]]);
console.log(String.fromCharCode(...[72, 105]), new Array(...[3]).length, Array.of(...[3]));
