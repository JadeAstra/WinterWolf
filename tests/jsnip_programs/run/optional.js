// Optional chaining and nullish coalescing.
const o = { a: { b: { c: 1 } }, f() { return this.a; }, arr: [1, [2]] };
const n = null;
console.log(o?.a?.b?.c, n?.a, n?.a.b.c, o.x?.y, o.f?.().b, o.g?.(), n?.[0], o.arr?.[1]?.[0], o.arr?.[5]?.[0]);
console.log(n ?? "dflt", 0 ?? "x", "" ?? "x", false ?? "x", undefined ?? null ?? "last", (n?.x) ?? "chained");
let calls = 0;
const side = () => { calls++; return null; };
console.log(side()?.[calls++], calls);
let v = null;
v ??= 5; v ||= 6; v &&= v + 1;
const obj = { x: 0, y: null };
obj.x ||= 10; obj.y ??= 20; obj.z &&= 30;
console.log(v, obj);
console.log(o.f?.call({ a: "other" }), typeof o?.missing?.());
try { o.missing(); } catch (e) { console.log(e.message); }
try { n.prop; } catch (e) { console.log(e.message); }
try { undefined.prop; } catch (e) { console.log(e.message); }
try { o.a.missing.deeper; } catch (e) { console.log(e.message); }
try { null[Symbol.iterator]; } catch (e) { console.log(e.message); }
try { (void 0)(); } catch (e) { console.log(e.message); }
