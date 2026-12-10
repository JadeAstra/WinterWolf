// Labels, switch and loop corners, comma, void, in, delete, typeof.
let log = [];
a: b: for (let i = 0; i < 3; i++) { for (let j = 0; j < 3; j++) { if (j === 2) continue a; if (i === 2) break b; log.push(i + "" + j); } }
console.log(log.join(" "));
lbl: { log = ["in block"]; if (log.length) break lbl; log.push("unreached"); }
console.log(log);
let k = 0;
while (k < 10) { k++; switch (k % 3) { case 0: continue; case 1: if (k > 5) break; k++; } }
console.log(k);
const fns = [];
for (let i = 0; i < 3; i++) { switch (i) { case 0: fns.push(() => "zero" + i); break; default: fns.push(() => "other" + i); } }
console.log(fns.map(f => f()));
console.log((1, 2, 3), void 0, void "x", typeof void 0, "x" in { x: 1 }, 0 in [5], 1 in [5]);
const d = { p: 1, q: 2 };
console.log(delete d.p, d, delete d.nothing, delete [1, 2][0]);
let x = 0;
const y = (x++, x++, x);
console.log(x, y);
outer: for (const a of [1, 2, 3]) { inner: for (const b of [1, 2, 3]) { if (b === 2) continue outer; if (a === 3) break outer; console.log(a, b); } }
let dw = 0;
do dw++; while (dw < 5);
console.log(dw);
for (var vi = 0; vi < 2; vi++) {}
console.log(vi);
console.log([1, 2, 3].map((n) => { switch (n) { case 1: return "one"; case 2: { return "two"; } default: return "many"; } }));
