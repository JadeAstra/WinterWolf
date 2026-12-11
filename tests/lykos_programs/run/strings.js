// Strings: joining, comparing, their methods, UTF-16.
const s = "Hello, World";
console.log(s.length, s[0], s.charAt(4), s.charCodeAt(1), s.at(-1), s.slice(-5), s.substring(5, 2), s.indexOf("o"), s.lastIndexOf("o"));
console.log(s.toUpperCase(), s.toLowerCase(), s.includes("World"), s.startsWith("Hell"), s.endsWith("d"), s.split(", "), s.split(""), s.split());
console.log("ab".repeat(3), "5".padStart(3, "0"), "5".padEnd(4, "-+"), "  x  ".trim() + "|", "a-b-c".replace("-", "+"), "a-b-c".replaceAll("-", "+"));
console.log("a" < "b", "B" < "a", "10" < "9", 10 < 9, "abc" == "abc", "1" + 2 + 3, 1 + 2 + "3", "3" * "4", "10" / 4, "5" - 2, +"", -"x");
const emoji = "😀x";
console.log(emoji.length, emoji[0] === "\ud83d", emoji.codePointAt(0), emoji.charCodeAt(0), [...emoji].length, String.fromCodePoint(128512), String.fromCharCode(72, 105));
console.log(`multi
line`, `nested ${`inner ${1 + 1}`}`, `${[1, 2]}`, `${{}}`, `${null} ${undefined} ${true}`);
console.log("tab\there", 'quote"s', "back\\slash", "unié", "\x41");
console.log(["a", "b"].join("-"), String([1, [2, 3]]), String({}), String(null), String(Symbol("s")), "x".concat(1, 2));
let t = "";
for (const ch of "abc") t = ch + t;
console.log(t, "abc".split("").reverse().join(""), "Ab".localeCompare("Ab"), "a,b,,c".split(","), "a,b".split(",", 1));
console.log("%s is %d years and %i", "Bob", 42.5, 42.5, "extra", { a: 1 });
console.log("100%", "%", "%%", "%o");
console.log("%c styled", "color: red");
