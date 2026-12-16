// Lykos's speed beside Node's, Snippy's and WinterWolf's, kind by kind (bench/lykos/compare.ww):
// the sections of bench/snippy/sections.py, each the same work written as JavaScript writes it,
// timed inside, best of three; "name ms" a line (--results: and what it gave). One section by its
// name (each in a process of its own, as compare.ww runs them), or all of them, in order. Node runs
// a copy whose clock is its own (compare.ww makes it).
import { nowMs, wanted } from "./clock.ww";

function timed(name, fn) {
  let best = Infinity;
  let result;
  for (let i = 0; i < 3; i++) {
    const t = nowMs();
    result = fn();
    const took = nowMs() - t;
    if (took < best) best = took;
  }
  console.log(name, Math.round(best * 100) / 100, wanted() === "--results" ? String(result) : "");
}

function intLoop() {
  let s = 0;
  for (let i = 0; i < 1_500_000; i++) s += i * 3 % 7;
  return s;
}

function floatLoop() {
  let x = 0.0;
  for (let i = 0; i < 1_000_000; i++) x = x * 0.999 + i * 0.5;
  return x;
}

function f(a, b) { return a + b; }

function calls() {
  let s = 0;
  for (let i = 0; i < 700_000; i++) s = f(s, i);
  return s;
}

// Python's keyword arguments are an options object here, as JavaScript passes them.
function kwCalls() {
  function g(a, b = 1, { c = 2 } = {}) { return a + b + c; }
  let s = 0;
  for (let i = 0; i < 300_000; i++) s += g(i, undefined, { c: 3 });
  return s;
}

class Point {
  constructor(x, y) { this.x = x; this.y = y; }
  norm1() { return Math.abs(this.x) + Math.abs(this.y); }
}

function methods() {
  const p = new Point(3, -4);
  let s = 0;
  for (let i = 0; i < 500_000; i++) s += p.norm1();
  return s;
}

function objects() {
  let s = 0;
  for (let i = 0; i < 300_000; i++) {
    const p = new Point(i, i + 1);
    s += p.x + p.y;
  }
  return s;
}

function attributes() {
  const p = new Point(1, 2);
  for (let i = 0; i < 700_000; i++) p.x = p.y + i;
  return p.x;
}

function closures() {
  const make = k => v => v + k;
  const add = make(3);
  let s = 0;
  for (let i = 0; i < 500_000; i++) s = add(s);
  return s;
}

function recursion() {
  const fib = n => n < 2 ? n : fib(n - 1) + fib(n - 2);
  return fib(24);
}

function lists() {
  const xs = [];
  for (let i = 0; i < 500_000; i++) xs.push(i);
  let s = 0;
  for (let i = 0; i < xs.length; i++) s += xs[i];
  return s;
}

// A list comprehension is filter and map here, and sum a reduce.
function comprehensions() {
  let s = 0;
  for (let k = 0; k < 20; k++) {
    const xs = [];
    for (let i = 0; i < 30_000; i++) xs.push(i);
    s += xs.filter(i => i % 3).map(i => i * i).reduce((a, b) => a + b, 0);
  }
  return s;
}

function dicts() {
  const d = new Map();
  for (let i = 0; i < 300_000; i++) d.set(i % 1000, (d.get(i % 1000) ?? 0) + 1);
  return d.size;
}

// Counting words in a plain object, as scripts most often do.
function strDicts() {
  const words = [];
  for (let i = 0; i < 200_000; i++) words.push("w" + (i % 500));
  const counts = {};
  for (const w of words) counts[w] = (counts[w] ?? 0) + 1;
  return Object.keys(counts).length;
}

function sets() {
  const s = new Set();
  for (let i = 0; i < 300_000; i++) s.add(i % 5000);
  let n = 0;
  for (let i = 0; i < 300_000; i++) if (s.has(i)) n++;
  return n;
}

function generators() {
  function* gen(n) { for (let i = 0; i < n; i++) yield i * 2; }
  let s = 0;
  for (const v of gen(600_000)) s += v;
  return s;
}

function strings() {
  const out = [];
  for (let i = 0; i < 150_000; i++) out.push(String(i));
  const s = out.join(",");
  return s.split(",").length + (s.split("9").length - 1) + s.toUpperCase().length;
}

// f"{i}: {i * 0.5:.2f} [{i:>6}]" as a template literal.
function templates() {
  let n = 0;
  for (let i = 0; i < 200_000; i++) n += `${i}: ${(i * 0.5).toFixed(2)} [${String(i).padStart(6)}]`.length;
  return n;
}

function exceptions() {
  let n = 0;
  for (let i = 0; i < 100_000; i++) {
    try {
      if (i % 2) throw new RangeError(String(i));
    } catch (e) {
      if (e instanceof RangeError) n++; else throw e;
    }
  }
  return n;
}

function sorting() {
  const xs = [];
  for (let i = 0; i < 200_000; i++) xs.push((i * 7919) % 100_003);
  const ys = xs.slice().sort((a, b) => a - b);
  const zs = xs.slice().sort((a, b) => b - a);
  return ys[0] + zs[0];
}

function bigints() {
  let x = 1n;
  for (let i = 1n; i < 2000n; i++) x = x * i + 1n;
  return x.toString(2).length;
}

function pairsUnpacked() {
  const pairs = [];
  for (let i = 0; i < 200_000; i++) pairs.push([i, i + 1]);
  let s = 0;
  for (const [a, b] of pairs) s += a * b;
  return s;
}

const sections = [["int loop", intLoop], ["float loop", floatLoop], ["calls", calls], ["keyword calls", kwCalls],
  ["methods", methods], ["objects made", objects], ["attributes set", attributes], ["closures", closures],
  ["recursion", recursion], ["lists", lists], ["comprehensions", comprehensions], ["dicts", dicts],
  ["str dicts", strDicts], ["sets", sets], ["generators", generators], ["strings", strings],
  ["f-strings", templates], ["exceptions", exceptions], ["sorting", sorting], ["bigints", bigints],
  ["tuples unpacked", pairsUnpacked]];
const one = wanted();
for (const [name, fn] of sections) {
  if (one === "" || one === "--results" || one === name) timed(name, fn);
}
