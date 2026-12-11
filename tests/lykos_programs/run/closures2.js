// Closures: factories, private state, partial application, memoisation, once, compose, curried functions.
const makeCounter = (start = 0, step = 1) => { let n = start; return { next: () => (n += step), reset() { n = start; } }; };
const c1 = makeCounter(), c2 = makeCounter(10, 5);
c1.next(); c1.next(); c2.next();
console.log(c1.next(), c2.next()); c1.reset(); console.log(c1.next());
const once = (f) => { let done = false, value; return (...args) => done ? value : (done = true, value = f(...args)); };
const init = once((x) => { console.log("initialising with", x); return x * 2; });
console.log(init(4), init(100));
const memo = (f) => { const cache = {}; let misses = 0; const g = (n) => n in cache ? cache[n] : (misses++, cache[n] = f(n)); g.misses = () => misses; return g; };
const slowSquare = memo((n) => n * n);
[3, 3, 4, 3, 4].forEach(slowSquare);
console.log(slowSquare(4), slowSquare.misses());
const compose = (...fns) => (x) => fns.reduceRight((acc, f) => f(acc), x);
const pipe = (...fns) => (x) => fns.reduce((acc, f) => f(acc), x);
const inc = (x) => x + 1, dbl = (x) => x * 2;
console.log(compose(inc, dbl)(5), pipe(inc, dbl)(5));
const curry = (f) => { const c = (...args) => args.length >= f.length ? f(...args) : (...more) => c(...args, ...more); return c; };
const add3 = curry((a, b, c) => a + b + c);
console.log(add3(1)(2)(3), add3(1, 2)(3), add3(1)(2, 3), add3(1, 2, 3));
const partial = (f, ...preset) => (...rest) => f(...preset, ...rest);
console.log(partial(Math.max, 5)(1, 2), partial((a, b) => a / b, 1)(4));
function makeAdders() { const out = []; for (let i = 0; i < 3; i++) { out.push((x) => x + i); } return out; }
console.log(makeAdders().map((f) => f(10)));
let shared = 0;
const incShared = () => ++shared, readShared = () => shared;
incShared(); incShared();
console.log(readShared());
const bank = (() => { let balance = 100; return { deposit(x) { balance += x; return this; }, withdraw(x) { if (x > balance) throw new Error("insufficient"); balance -= x; return this; }, get balance() { return balance; } }; })();
console.log(bank.deposit(50).withdraw(30).balance, Object.keys(bank));
try { bank.withdraw(1000); } catch (e) { console.log(e.message, bank.balance); }
