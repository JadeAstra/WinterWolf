// Recursion: deep but finite, mutual, memoised, and past the stack's end.
function fib(n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }
const memo = {};
function fibm(n) { if (n < 2) return n; if (memo[n]) return memo[n]; return (memo[n] = fibm(n - 1) + fibm(n - 2)); }
console.log(fib(20), fibm(90), fibm(78) === 8944394323791464);
const isEven = (n) => n === 0 ? true : isOdd(n - 1), isOdd = (n) => n === 0 ? false : isEven(n - 1);
console.log(isEven(1000), isOdd(777));
function depth(n) { return n === 0 ? 0 : 1 + depth(n - 1); }
console.log(depth(5000));
function forever(n) { return forever(n + 1) + 1; }
try { forever(0); } catch (e) { console.log(e instanceof RangeError, e.message); }
function hanoi(n, from, to, via, moves) { if (n === 0) return moves; hanoi(n - 1, from, via, to, moves); moves.push(from + to); return hanoi(n - 1, via, to, from, moves); }
console.log(hanoi(4, "A", "C", "B", []).length, hanoi(2, "A", "C", "B", []).join(" "));
const perms = (xs) => xs.length <= 1 ? [xs] : xs.flatMap((x, i) => perms([...xs.slice(0, i), ...xs.slice(i + 1)]).map(p => [x, ...p]));
console.log(perms([1, 2, 3]).map(p => p.join("")).join(" "));
function ack(m, n) { return m === 0 ? n + 1 : n === 0 ? ack(m - 1, 1) : ack(m - 1, ack(m, n - 1)); }
console.log(ack(2, 3));
