// The built-ins rewritten for J3: arrays (holes, species, sorting), strings, JSON and URIs.
const sparse = [1, , 3];
sparse[10] = 11;
console.log(sparse.length, sparse.indexOf(undefined), sparse.includes(undefined), Object.keys(sparse));
console.log(sparse.map((x) => x * 2), sparse.flat(), [..."ab"].entries().next());
console.log([5, 1, 10, 2].sort(), [5, 1, 10, 2].toSorted((a, b) => a - b), [3, 2, 1].toReversed(), [1, 2, 3].with(1, 9));
console.log([1, [2, [3, [4]]]].flat(Infinity), [[1, 2], [3]].flatMap((x) => x), Array.from({ length: 3 }, (_, i) => i * i));
console.log([1, 2, 3, 4].findLast((x) => x % 2), [1, 2, 3].reduceRight((a, b) => a + b), [1, 2, 3].copyWithin(0, 1), Array.of(7, 8));
const arr = [1, 2, 3];
arr.length = 1;
console.log(arr, Object.getOwnPropertyDescriptor(arr, "length"), [,"x"].at(-2));
class MyArray extends Array {}
const mine = MyArray.from([1, 2, 3]).filter((x) => x > 1);
console.log(mine instanceof MyArray, mine, [].concat([1], 2, [[3]]));
const stable = [{ k: 1, v: "a" }, { k: 0, v: "b" }, { k: 1, v: "c" }, { k: 0, v: "d" }].sort((a, b) => a.k - b.k);
console.log(stable.map((o) => o.v).join(""));

console.log("Hello".padStart(8, "*"), "x".repeat(3), " trim ".trim() + "|", "a-b-c".split("-", 2), "abc".at(-1));
console.log("Straße".toUpperCase(), "İ".toLowerCase().length, "a,b".replaceAll(",", ";"), "aXbX".replace("X", (m, i) => i));
console.log("😀x".length, [..."😀x"].length, "😀".codePointAt(0), String.fromCodePoint(0x1f600, 65), "abc".localeCompare("abd"));
console.log("$1 and $&".replace("and", "[$&]"), "abc".replace("b", "$`$'"), "tag".concat(1, null), String.raw`a\n${1}`);
console.log("\uD800".isWellFormed(), "\uD800x".toWellFormed() === "�x", "a1b2".split(""));

const data = { name: "Ada", born: 1815, tags: ["math", "code"], nested: { ok: true, n: null } };
console.log(JSON.stringify(data), JSON.stringify(data, null, 2));
console.log(JSON.stringify({ a: 1, b: [1, 2], c: "x" }, ["a", "c"]), JSON.stringify({ a: 5, b: 6 }, (k, v) => (k === "a" ? undefined : v)));
console.log(JSON.parse('{"a":[1,2,{"b":null}],"c":"\u00e9"}', (k, v) => (typeof v === "number" ? v * 10 : v)));
console.log(JSON.stringify({ toJSON() { return "custom"; } }), JSON.stringify(" \ud800"), JSON.stringify(1e21), JSON.stringify([NaN, -0, Infinity]));
try { JSON.parse("{bad json}"); } catch (e) { console.log(e.name, e.message); }
const cyc = { a: 1 }; cyc.self = cyc;
try { JSON.stringify(cyc); } catch (e) { console.log(e.name, e.message.split("\n")[0]); }
console.log(JSON.rawJSON?.("1e1000") && JSON.stringify({ big: JSON.rawJSON("12345678901234567890") }));

console.log(encodeURIComponent("a b&c/é😀"), encodeURI("http://x.y/a b?q=1#f"), decodeURIComponent("%E2%82%AC%20"));
try { decodeURIComponent("%E0%A4%A"); } catch (e) { console.log(e.name, e.message); }
console.log(Math.f16round(1.337), Math.max(), Math.hypot(3, 4), Number("0x1f"), (255).toString(2), (0.1 + 0.2).toFixed(2), Number.parseFloat("3.5e2x"));
console.log(Object.fromEntries(new Map([["a", 1]])), Object.entries({ x: 1, y: [2] }), Error.isError(new TypeError()));
