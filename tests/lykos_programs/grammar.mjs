// Every part of the grammar Lykos reads, in one module (tests/lykos_read.ww compares the tree
// with acorn's: grammar.mjs.dump, made by tools/lykos/reference.mjs --dump module).
import def, { a as b, "string name" as c, d } from "./other.mjs";
import * as everything from "./other.mjs" with { type: "json" };
import "./side.mjs";
export { b as e, c as "f g" };
export * from "./x.mjs";
export * as h from "./y.mjs";
export const k = 1, [l, m = 2] = [3], { n, o: { p }, ...q } = {};
export default class extends Object {}
export function f1() {}
export async function* f2() {}

let x = 0x1F + 0o17 + 0b101 + 1_000.5e-3 + .5 + 5. + 10n + 0xFFn;
var y = 'single\x41B\u{1F600}\
continued', z = "double\t\0";
const tpl = `a${x}b${`nested ${y}`}c`, tag = String.raw`\unicode ${z}`;
const re = /ab+c/giu, re2 = /[\p{L}--\p{Lu}]/v, re3 = /(?<year>\d{4})-(?<m>\d\d)|(?<year>x)/d, re4 = /(?i:a)b/;

label: for (let i = 0, j; i < 10; i++, j--) {
  if (i === 3) continue label; else if (i > 7) break label;
  for (const key in { a: 1 }) {}
  for (const [k1, v1] of new Map()) {}
  for await (const chunk of stream()) {}
  do { x -= 1 } while (x > 0)
  while (false);
}
switch (x) {
  case 1: { let s = 1; break; }
  case 2:
  default: x ??= 2;
}
try { throw new Error("e") } catch ({ message }) { void message } finally { debugger; }
try {} catch {}

function* gen(a, b = 1, ...rest) { yield a; yield* rest; return yield; }
async function af() { await x; for await (const v of []) {} using u = null; await using w = null; }
const arrow = async (p, { q } = {}, [r]) => ({ p, q, r });
const short = v => v * 2, nothing = () => {};

class Shape extends (Object) {
  #secret = 1;
  static #count = 0;
  static instances = [];
  accessorLike;
  static { Shape.#count++; }
  constructor(...args) { super(...args); new.target; }
  get area() { return this.#secret; }
  set area(v) { this.#secret = v; }
  static async *[Symbol.iterator]() {}
  #method() { return #secret in this; }
  'quoted'() {}
  42() {}
}

const obj = {
  __proto__: null, a, b: 1, [x + 1]: 2, ...spread,
  method() {}, get g() { return 1 }, set s(v) {}, async am() {}, *gm() {}, async *agm() {},
  "str": 3, 4: 4, 5n: 5,
};
const [first, , third = 3, ...others] = arr;
({ a: obj.a, b: [obj.b] } = obj);

x = (a?.b?.[c]?.(d) ?? e) || f && g | h ^ i & j == k != l === m !== n < o > p <= q >= r instanceof s in t;
x = u << 1 >> 2 >>> 3 + 4 - 5 * 6 / 7 % 8 ** 2 ** 3;
x = !a, ~b, -c, +d, typeof e, void f, delete obj.g, ++x, x++, --x, x--;
x += 1; x -= 1; x *= 1; x /= 1; x %= 1; x **= 1; x <<= 1; x >>= 1; x >>>= 1; x &= 1; x |= 1; x ^= 1;
x &&= 1; x ||= 1;
x = a ? b : c ? d : e;
x = (1, 2, 3);
x = new Date;
x = new new Foo()();
x = import("./lazy.mjs", { with: { type: "json" } });
x = import.meta.url;
x = tag`a${b}c`;
x = a.b.c().d[e]`f`;
