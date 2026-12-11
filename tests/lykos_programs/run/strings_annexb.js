// Annex B's String.prototype methods (substr, the HTML methods, trimLeft and trimRight), and a lone
// surrogate written by the console (U+FFFD, as Node writes it).
const s = "a\"b";
console.log("abc".substr(1), "abc".substr(-2, 1), "abc".substr(1, -1), "abc".substr(-Infinity, 2), "abc".substr(NaN, Infinity), "𝒳x".substr(1));
console.log(s.anchor('x"y'), "t".big(), "t".blink(), "t".bold(), "t".fixed(), "t".fontcolor("red"), "t".fontsize(7));
console.log("t".italics(), "t".link("u"), "t".small(), "t".strike(), "t".sub(), "t".sup(), "t".anchor());
console.log(String.prototype.trimLeft === String.prototype.trimStart, String.prototype.trimRight.name, " x ".trimLeft() + "|", "|" + " x ".trimRight());
console.log(String.prototype.substr.length, String.prototype.anchor.length, String.prototype.big.length, Object.getOwnPropertyDescriptor(String.prototype, "trimLeft").enumerable);
try { String.prototype.bold.call(null); } catch (e) { console.log(e.message); }
try { String.prototype.substr.call(undefined); } catch (e) { console.log(e.message); }
console.log("\uD800|" + "a\uDC00b");
console.log(["\uD803"], { k: "\uDBFF" });
console.log("%s", "\uD804");
