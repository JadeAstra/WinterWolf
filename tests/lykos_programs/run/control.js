// Control flow: if, loops, labels, switch.
for (let i = 0; i < 15; i++) {
  if (i % 15 === 0) console.log("FizzBuzz");
  else if (i % 3 === 0) console.log("Fizz");
  else if (i % 5 === 0) console.log("Buzz");
  else console.log(i);
}
let n = 0;
while (true) { if (++n > 5) break; }
do { n--; } while (n > 2);
console.log(n);
outer: for (let a = 0; a < 3; a++) {
  for (let b = 0; b < 3; b++) {
    if (b === 1) continue outer;
    if (a === 2) break outer;
    console.log("ab", a, b);
  }
}
block: { console.log("in"); if (n) break block; console.log("never"); }
function kind(x) {
  switch (typeof x) {
    case "number":
      if (x > 10) return "big";
    case "bigint":
      return "numeric";
    case "string": { return "text"; }
    default:
      return "other";
    case "boolean":
      return "bool";
  }
}
console.log(kind(1), kind(100), kind(1n), kind("s"), kind(true), kind(null));
let out = [];
for (let i = 0; i < 4; i++) { switch (i) { case 1: continue; case 2: out.push("two"); break; default: out.push(i); } }
console.log(out);
const obj = { a: 1, b: 2, c: 3 };
for (const k in obj) console.log(k, obj[k]);
for (const k in [7, 8]) console.log(typeof k, k);
for (const [k, v] of Object.entries(obj)) console.log(k + "=" + v);
let count = 0;
for (;;) { if (count++ >= 3) break; }
console.log(count);
let w = 0;
do { w++; if (w < 3) continue; break; } while (true);
console.log(w);
for (var q = 0, r = 10; q < r; q += 3, r -= 3);
console.log(q, r);
