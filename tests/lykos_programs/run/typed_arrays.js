// ArrayBuffer, the typed arrays, DataView and Atomics: elements of each type, resizing, detaching,
// the methods, how the console shows them, and Uint8Array's base64 and hex.
{
const show = (...v) => console.log(JSON.stringify(v, (k, x) => typeof x === "bigint" ? x + "n" : Object.is(x, -0) ? "-0" : (typeof x === "number" && !isFinite(x)) ? String(x) : x));
const all = [Int8Array, Uint8Array, Uint8ClampedArray, Int16Array, Uint16Array, Int32Array, Uint32Array, Float16Array, Float32Array, Float64Array];
for (const C of all) {
  const a = new C([1.5, -1.5, 300, -300, 65537, NaN, Infinity, -0, 2.5, 0.1]);
  show(C.name, C.BYTES_PER_ELEMENT, Array.from(a));
}
show(Array.from(new BigInt64Array([1n, -1n, 2n ** 63n, 2n ** 64n + 5n])), Array.from(new BigUint64Array([1n, -1n, 2n ** 63n])));
const b = new ArrayBuffer(8);
const u8 = new Uint8Array(b), u16 = new Uint16Array(b, 2, 2), f64 = new Float64Array(b);
u16[0] = 0x1234; u16[1] = 0xABCD;
show(Array.from(u8), u16.byteOffset, u16.byteLength, u16.length, f64[0]);
const dv = new DataView(b);
show(dv.getUint16(2), dv.getUint16(2, true), dv.getInt32(0), dv.getFloat32(4, true), dv.getBigUint64(0), dv.getFloat16(2));
dv.setFloat64(0, Math.PI); show(Array.from(u8), dv.getFloat64(0));
dv.setFloat16(0, 1.5, true); dv.setBigInt64(0, -2n, true); show(Array.from(u8));
show(Object.keys(new Uint8Array(3)), "1" in u8, "8" in u8, "-0" in u8, "1.5" in u8, u8["-0"], u8.foo, Object.getOwnPropertyNames(new Int8Array(2)));
const t = new Int16Array([5, 1, 4, 2, 3]);
show(Array.from(t.sort()), Array.from(t.reverse()), Array.from(t.subarray(1, 3)), Array.from(t.slice(-2)), t.indexOf(3), t.lastIndexOf(9), t.includes(4), t.join("-"), t.at(-1));
show(Array.from(t.map(x => x * 2)), Array.from(t.filter(x => x % 2)), t.reduce((p, x) => p + x), t.reduceRight((p, x) => p + "" + x, ""), t.find(x => x > 3), t.findLastIndex(x => x < 3));
show(Array.from(t.fill(7, 1, -1)), Array.from(t.copyWithin(0, 3)), Array.from(t.toReversed()), Array.from(t.with(0, 100)), Array.from(t.toSorted((x, y) => y - x)));
show([...t.entries()], [...t.keys()], String(t), t.toLocaleString(), Object.prototype.toString.call(t), t[Symbol.toStringTag]);
const r = new ArrayBuffer(4, { maxByteLength: 16 });
const tr = new Uint8Array(r), tf = new Uint8Array(r, 0, 2), tracking = new Uint16Array(r, 2);
show(r.resizable, r.maxByteLength, tr.length, tracking.length);
r.resize(12); show(r.byteLength, tr.length, tf.length, tracking.length);
r.resize(1); show(tr.length, tf.length, tf.byteLength, tracking.length, tracking.byteOffset);
const x = new ArrayBuffer(4); const xv = new Uint8Array(x); xv[0] = 9;
const y = x.transfer(8); show(x.detached, x.byteLength, y.byteLength, new Uint8Array(y)[0], xv.length, xv[0], y.resizable);
show(Array.from(new Uint8Array(new Uint8Array([1, 2, 3]).buffer.slice(1))), ArrayBuffer.isView(xv), ArrayBuffer.isView(x));
const s = new Uint8Array([1, 2, 3, 4, 5]); s.set([9, 8], 3); s.set(s.subarray(0, 2), 1); show(Array.from(s));
const fs = new Float32Array([1, 2, 3]); new Uint8Array(fs.buffer).set(new Uint8Array(fs.buffer, 0, 4), 4); show(Array.from(fs));
show(Array.from(Uint8Array.from("123")), Array.from(Int8Array.of(1, 2, -3)), Array.from(Uint8Array.from([1, 2], x => x * 10)), Array.from(new Uint8Array({ length: 2, 0: 7 })));
class MyU8 extends Uint8Array { }
const m = new MyU8(4); show(m.constructor.name, m.map(x => 1).constructor.name, m.subarray(1) instanceof MyU8, Object.getPrototypeOf(Int8Array) === Object.getPrototypeOf(Uint8Array));
const ia = new Int32Array(new SharedArrayBuffer(16));
show(Atomics.add(ia, 0, 5), Atomics.sub(ia, 0, 2), Atomics.load(ia, 0), Atomics.exchange(ia, 1, 7), Atomics.compareExchange(ia, 1, 7, 9), Atomics.load(ia, 1), Atomics.and(ia, 1, 3), Atomics.or(ia, 1, 4), Atomics.xor(ia, 1, 1), Atomics.store(ia, 2, -0), Atomics.isLockFree(4));
show(Atomics.wait(ia, 0, 3, 0), Atomics.wait(ia, 0, 0, 0), Atomics.waitAsync(ia, 0, 0, 0), Atomics.notify(ia, 0, 1), Object.prototype.toString.call(Atomics));
const ub = new Uint32Array(1); ub[0] = -1; const cl = new Uint8ClampedArray(1); cl[0] = 254.5;
show(ub[0], cl[0], (cl[0] = 253.5, cl[0]), (cl[0] = -5, cl[0]), new Float16Array([65504, 65520, 1e-8, 5.96e-8])[1], Math.f16round(5e-8));
const sab = new SharedArrayBuffer(2, { maxByteLength: 4 }); sab.grow(4); show(sab.byteLength, sab.growable, Object.prototype.toString.call(sab));
show(JSON.stringify(new Uint8Array([1, 2])), Object.entries(new Int8Array([3])), Object.getOwnPropertyDescriptor(new Uint8Array([5]), "0"));
show(Reflect.set(new Uint8Array(1), 5, 1), Reflect.defineProperty(new Uint8Array(1), 0, { value: 3 }), Reflect.deleteProperty(new Uint8Array(1), 0), Reflect.deleteProperty(new Uint8Array(1), 3), Reflect.has(new Uint8Array(1), "-0"));
const proto = Object.create(new Uint8Array(2)); proto[0] = 5; proto[9] = 6; show(Object.keys(proto), proto[9]);
}
{
const u = new Uint8Array([1, 2, 255]);
console.log(u);
console.log(new Float64Array([1.5, -0, NaN]), new BigInt64Array([1n, -2n]));
console.log(new Int16Array(0), [new Uint8Array(2)], { a: new Int8Array([1]) });
console.log(new Uint8Array(150));
console.log(u.buffer);
console.log(new ArrayBuffer(60));
console.log(new SharedArrayBuffer(2));
console.log(new DataView(u.buffer, 1));
const r = new ArrayBuffer(2, { maxByteLength: 4 });
console.log(r, new Uint8Array(r));
const d = new ArrayBuffer(2); d.transfer(); console.log(d, new Uint8Array(2).subarray(1));
const x = new Uint8Array(2); x.foo = 1; console.log(x);
class Sub extends Uint16Array {} console.log(new Sub(2));
console.log(String(new Uint8Array([1, 2])), `${new Float32Array([0.1])}`);
console.log(new Float16Array([0.1, 1e5]));
}
{
function t(label, f) { try { const v = f(); console.log(label, "=>", v instanceof Uint8Array ? "[" + Array.from(v) + "]" : JSON.stringify(v)); } catch (e) { console.log(label, "!!", e.name + ": " + e.message); } }
const u = new Uint8Array([72, 101, 108, 108, 111, 255, 254, 0]);
t("toBase64", () => u.toBase64());
t("toBase64 url", () => u.toBase64({ alphabet: "base64url" }));
t("toBase64 omit", () => u.subarray(0, 4).toBase64({ omitPadding: true }));
t("toBase64 bad alpha", () => u.toBase64({ alphabet: "x" }));
t("toBase64 bad opts", () => u.toBase64(1));
t("toBase64 this", () => Uint8Array.prototype.toBase64.call(new Int8Array(1)));
t("toHex", () => u.toHex());
t("toHex this", () => Uint8Array.prototype.toHex.call([]));
t("fromBase64", () => Uint8Array.fromBase64("SGVs bG8=\n"));
t("fromBase64 url", () => Uint8Array.fromBase64("_-8", { alphabet: "base64url" }));
t("fromBase64 bad", () => Uint8Array.fromBase64("SGV*"));
t("fromBase64 one", () => Uint8Array.fromBase64("SGVsb"));
t("fromBase64 strict pad", () => Uint8Array.fromBase64("SGU", { lastChunkHandling: "strict" }));
t("fromBase64 strict bits", () => Uint8Array.fromBase64("SGV=", { lastChunkHandling: "strict" }));
t("fromBase64 stop", () => Uint8Array.fromBase64("SGVsbG8", { lastChunkHandling: "stop-before-partial" }));
t("fromBase64 bad lch", () => Uint8Array.fromBase64("", { lastChunkHandling: "x" }));
t("fromBase64 not string", () => Uint8Array.fromBase64(1));
t("fromBase64 after pad", () => Uint8Array.fromBase64("SG==x"));
t("fromBase64 url plus", () => Uint8Array.fromBase64("+/", { alphabet: "base64url" }));
t("fromHex", () => Uint8Array.fromHex("48656cFF"));
t("fromHex odd", () => Uint8Array.fromHex("486"));
t("fromHex bad", () => Uint8Array.fromHex("4g"));
t("fromHex not string", () => Uint8Array.fromHex(1));
const d = new Uint8Array(4);
t("setFromBase64", () => [d.setFromBase64("SGVsbG8="), Array.from(d)]);
t("setFromHex", () => [new Uint8Array(2).setFromHex("abcdef"), d.fill(0).setFromHex("0102zz"), Array.from(d)]);
t("setFromHex err", () => { try { d.fill(0).setFromHex("0102zz"); } catch (e) { return [e.name, e.message, Array.from(d)]; } });
t("lengths", () => [Uint8Array.fromBase64.length, Uint8Array.prototype.toBase64.length, Uint8Array.prototype.setFromBase64.length, Uint8Array.fromHex.length]);
}
