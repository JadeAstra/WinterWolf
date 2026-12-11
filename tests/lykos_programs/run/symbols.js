// Symbols: descriptions, registry, well-known symbols, as keys.
const s1 = Symbol("one"), s2 = Symbol("one"), s3 = Symbol();
console.log(s1 === s2, s1.toString(), s1.description, s3.description, String(s3), typeof s1);
console.log(Symbol.for("app") === Symbol.for("app"), Symbol.keyFor(Symbol.for("app")), Symbol.keyFor(s1));
const tagged = { [Symbol.toStringTag]: "Custom" };
console.log(Object.prototype.toString.call(tagged), String(tagged), tagged);
const prim = { [Symbol.toPrimitive](hint) { return hint === "number" ? 42 : "str:" + hint; } };
console.log(+prim, `${prim}`, prim + "", prim * 2);
const valueOf = { valueOf() { return 7; }, toString() { return "seven"; } };
console.log(valueOf + 1, `${valueOf}`, valueOf * 2, [valueOf] + "", String(valueOf));
class Even { static [Symbol.hasInstance](x) { return x % 2 === 0; } }
console.log(2 instanceof Even, 3 instanceof Even);
const o = { [s1]: "sym", regular: 1 };
console.log(o[s1], Object.keys(o), JSON.stringify(o), s1 in o);
try { s1 + ""; } catch (e) { console.log(e.message); }
try { `${s1}`; } catch (e) { console.log(e.message); }
console.log([Symbol.iterator, Symbol.asyncIterator].map(String));
