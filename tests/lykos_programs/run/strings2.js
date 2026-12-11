// More string methods: padding, trimming, searching, slicing, case, replace, split with limits, at, code points.
const s = "  Hello, World  ";
console.log([s.trim(), s.trimStart(), s.trimEnd()], "5".padStart(3, "0"), "ab".padEnd(5, "xy"), "abc".padStart(2), "x".repeat(3), "".repeat(0));
console.log("banana".indexOf("an"), "banana".lastIndexOf("an"), "banana".indexOf("an", 2), "banana".includes("nan"), "banana".startsWith("ban"), "banana".endsWith("na", 4));
console.log("hello".slice(1, -1), "hello".slice(-3), "hello".substring(3, 1), "hello".at(-1), "hello".at(10), "hello".charAt(1), "hello"[4]);
console.log("Straße".toUpperCase(), "İ".toLowerCase().length, "MiXeD".toLowerCase(), "title case words".split(" ").map(w => w[0].toUpperCase() + w.slice(1)).join(" "));
console.log("a-b-c".replace("-", "+"), "a-b-c".replaceAll("-", "+"), "a-b-c".split("-", 2), "abc".split(""), "".split(","), "a,,b".split(","), "x".split("x"));
console.log("aXbXc".replace("X", (m) => m.toLowerCase()), "price: $5".replace("$5", "$$10"), "abc".replace("b", "[$&]"), "abc".replace("b", "$`|$'"));
console.log("😀a".length, [..."😀a"].length, "😀".codePointAt(0), "😀".charCodeAt(0), String.fromCodePoint(128512) === "😀", "😀a".at(0) === "\ud83d");
console.log("abc".localeCompare("abd"), "a".localeCompare("a"), ["b", "a", "C"].sort(), "abc" < "abD", "z".concat(1, [2, 3]), "ab".split("").reverse().join(""));
console.log("line1\nline2\r\nline3".split("\n").length, "tab\there".length, JSON.stringify("q\"\\\u2028"));
