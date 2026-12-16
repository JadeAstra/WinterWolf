// Typed numbers (the Lykos plan, J6): locals that are only ever numbers held as WinterWolf ints
// and floats. What must come out as the numbers would: -0, NaN, the infinities, whole numbers
// past 2^53, % of negative numbers, and the locals that may not be typed.
const out = [];
const show = (x) => out.push(Object.is(x, -0) ? "-0" : String(x));
function negZero() {
  let a = 0;
  let b = -a;
  let c = 0 * -1;
  let d = -4 % 2;
  let e = 5;
  e = e - 5;
  let f = -e;
  show(b); show(c); show(d); show(e); show(f); show(1 / b); show(b === 0); show(Object.is(b, 0));
}
negZero();
function bigSums() {
  let s = 0;
  for (let i = 0; i < 10; i++) s += 2 ** 52;
  let t = 9007199254740990;
  t += 1; t += 1; t += 1; t += 1;
  let u = 9007199254740992;
  u++;
  let m = 3037000499;
  let p = m * m;
  let q = 94906265 * 94906267;
  show(s); show(t); show(u); show(p); show(q); show(t === 9007199254740994);
}
bigSums();
function divisions() {
  let a = 7, b = 2, z = 0;
  show(a / b); show(a / z); show(-a / z); show(z / z); show(a % b); show(-a % b); show(a % -b);
  show(a % z); show(5.5 % 2); show(-5.5 % 2); show(z % 5); show(-z % 5);
  let f = 0.1;
  for (let i = 0; i < 3; i++) f = f + 0.2;
  show(f); show(f === 0.7000000000000001);
  let n = NaN;
  let g = 1;
  g = g / 0;
  show(g); show(g - g); show(g > 1e308);
}
divisions();
function compares() {
  let a = 1, b = 1.5, n = 0 / 0;
  show(a < b); show(a == b); show(n == n); show(n != n); show(n < 1); show(n >= 1); show(0 === -0);
  let k = 0;
  for (let i = 10; i > 0; i--) k += i;
  for (let j = 0; j <= 5; j += 1) k -= j;
  for (let h = 5; h >= -5; h -= 1) k += h * h;
  show(k);
}
compares();
// Not typed: a closure sees it, it is given a string, it is read before its declaration, it is in
// a switch, it is a parameter, its declaration repeats.
function untyped(p) {
  let a = 1;
  const read = () => a;
  a = a + 1;
  show(read());
  let s = 1;
  s = s + "x";
  show(s);
  try { show(early); } catch (e) { show(e.constructor.name); }
  let early = 5;
  switch (p) { case 1: let w = 2; w++; show(w); }
  p = p * 2;
  show(p);
  var r = 1;
  var r = 2.5;
  r *= 2;
  show(r);
  let o = 1;
  o += { valueOf() { return 41; } };
  show(o);
  let x = 1;
  [x] = [7];
  show(x);
  let y = 1;
  y ||= 5;
  y &&= 0;
  show(y);
}
untyped(1);
// A name a function inside takes for its own (the arrow's r) is no typed local anywhere, so a
// typed local given its value (piv) is not one either.
function shadowed(rows) {
  for (let col = 0; col < rows.length; col++) {
    let piv = col;
    for (let r = col + 1; r < rows.length; r++) if (rows[r] > rows[piv]) piv = r;
    show(piv);
  }
  show(rows.map((r, i) => r * i).join(","));
}
shadowed([3, 9, 4, 7]);
function counters() {
  let n = 0;
  const arr = [5, 6, 7];
  for (let i = 0; i < arr.length; i++) n += arr[i];
  let c = 0;
  while (c < 10) c = c + 3;
  let t = 0;
  for (var v = 0; v < 4; v++) { t += v; }
  show(n); show(c); show(t); show(v);
  let cond = n > 5 ? 1 : 2.5;
  show(cond * 2);
  let back = 10;
  back--;
  --back;
  show(back++); show(++back); show(back);
  let lit = 1e21;
  lit = lit + 1;
  show(lit);
  show(typeof back);
  let sum = 0;
  outer: for (let i = 0; i < 5; i++) { for (let j = 0; j < 5; j++) { if (j > i) continue outer; sum += i * j; } }
  show(sum);
  return `${n}/${c}/${t}`;
}
show(counters());
function gen() {
  function* g() { let k = 0; for (let i = 0; i < 3; i++) { k += i; yield k; } return k * 1.5; }
  const it = g();
  show([...it].join(","));
  let z = 2;
  async function a() { let q = 1; q = q * 3; return q; }
  return a();
}
gen().then(v => { show(v); console.log(out.join(" ")); });
