// switch: fall-through, default in the middle, strict comparison, blocks, return and break from loops inside.
function kind(x) {
  switch (typeof x) {
    case "number": if (Number.isInteger(x)) return "int";
    case "bigint": return "number-ish";
    case "string":
    case "symbol": return "text-ish";
    default: return "other";
    case "undefined": return "nothing";
  }
}
console.log([1, 1.5, 2n, "s", Symbol(), null, undefined, {}].map(kind).join(" "));
function fall(n) { const out = []; switch (n) { case 1: out.push(1); case 2: out.push(2); break; case 3: out.push(3); default: out.push("d"); case 4: out.push(4); } return out.join(""); }
console.log(fall(1), fall(2), fall(3), fall(4), fall(9));
switch ("1") { case 1: console.log("loose"); break; case "1": console.log("strict"); break; }
let evaluated = [];
const probe = (v) => { evaluated.push(v); return v; };
switch (3) { case probe(1): case probe(2): break; case probe(3): evaluated.push("hit"); case probe(4): break; }
console.log(evaluated);
outer: for (let i = 0; i < 3; i++) { switch (i) { case 1: continue outer; case 2: break outer; } console.log("loop", i); }
const NaNcase = (() => { switch (NaN) { case NaN: return "matched"; default: return "NaN never matches"; } })();
console.log(NaNcase);
switch (0) { case -0: console.log("-0 matches 0"); }
function days(m) { switch (m) { case 2: return 28; case 4: case 6: case 9: case 11: return 30; default: return 31; } }
console.log(Array.from({ length: 12 }, (_, i) => days(i + 1)).reduce((a, b) => a + b));
