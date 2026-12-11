// RegExp: matching as ECMAScript says (groups, look-arounds, backreferences, case folding, u and v),
// the methods and their symbols, the legacy statics, and V8's messages for bad patterns.
{
const show = (...v) => console.log(JSON.stringify(v.length === 1 ? v[0] : v));
show(/(z)((a+)?(b+)?(c))*/.exec("zaacbbbcac"));
show(/(a*)*/.exec("b"));
show(/(a*)b\1+/.exec("baaaac"));
show(/(?<=(\d+)(\d+))$/.exec("1053"));
show(/(?<=\$\d+\.)\d+/.exec("cost $10.53"));
show(/(?<!abc)\w\w\w/.exec("abcdef"));
show(/K/iu.test("k"), /K/i.test("k"));
show(/[a-z]+/i.exec("ABC"));
show(/(?<a>x)|(?<a>y)/.exec("y").groups);
show(/\k<a>(?<a>b)/.exec("b"));
show(/\1(a)/.exec("aa"));
show(/./u.exec("😀"), /./.exec("😀"), /^.$/u.test("😀"), /^.$/.test("😀"));
show(/\p{Lu}+/u.exec("abCDe"));
show(/[\p{L}--[a-z]]+/v.exec("abCDe"));
show(/(?i:a)b/g[Symbol.match]("Ab AB ab"));
show(/x*/.exec(""));
show(/a|ab/.exec("abc"));
show(/((a)|b)+/.exec("ab"));
show(/(?<=(?<a>\w){3})f/.exec("abcdef"));
show(/[\q{abc|d}x]+/v.exec("zabcdxq"));
show(/\u{1F600}/u.exec("a😀"), /\ud83d/.exec("a😀"), /\ud83d/u.exec("a😀"));
show(/a{,5}/.exec("a{,5}"), /\c1/.exec("\\c1"), /[\c1]/.exec("\x11"), /\8/.exec("8"), /\101/.exec("A"));
show("2024-05-06".replace(/(?<y>\d+)-(?<m>\d+)-(?<d>\d+)/, "$<d>/$<m>/$<y> ($1$2$3) [$&] $$"));
show("aaa".replace(/a/g, (m, i) => i));
show("a,b;;c".split(/[,;]/), "a,b".split(/(,)/), "abc".split(/(?:)/), "".split(/a/), "test".split(/(?:)/, 2));
show([..."a1b22c333".matchAll(/\d+/g)].map((m) => m[0] + "@" + m.index));
show("xAx".search(/a/i), /a/g.flags, String(/a\/b[/]/gimsuy), new RegExp("/").source, RegExp("a", "dg").flags);
show(/(?<y>\d{4})-(?<m>\d\d)/d.exec("on 2024-05!").indices, /(?<y>\d{4})/d.exec("2024").indices.groups);
const r = /a/g; r.lastIndex = 2; show(r.exec("aaaa").index, r.lastIndex);
show(/(b)(c)/.exec("abcd") && [RegExp.$1, RegExp.$2, RegExp.lastMatch, RegExp["$`"], RegExp["$'"], RegExp.input, RegExp.lastParen]);
console.log(/a/g, [/b/i], Object.prototype.toString.call(/a/));
try { new RegExp("("); } catch (e) { console.log(e.name, e.message); }
try { new RegExp("a", "gg"); } catch (e) { console.log(e.name, e.message); }
show(RegExp.escape("a.b*c$ -_x0"));
show(/^\s+|\s+$/g[Symbol.replace]("  hi  ", ""), /\bfoo\b/.test("a foo b"), /\Bfoo/.test("afoo"));
show(/^b/m.exec("a\nb"), /a$/m.exec("a\nb"), /a.b/s.test("a\nb"), /a.b/.test("a\nb"));
show(/(a)?b\1/.exec("b"), /(?:(a)|b)\1c/.exec("bc"));
show(/[^]/.exec("\n"), /[]/.test("a"), /\s/.test("﻿"), /\w/iu.test("ſ"), /\W/iu.test("ſ"));
show(/ß/iu.test("ẞ"), /ſ/i.test("s"), /ſ/iu.test("S"), /[a-z]/i.test("K"), /[a-z]/iu.test("K"));
}
{
const show = (...v) => console.log(JSON.stringify(v.length === 1 ? v[0] : v));
const a300 = "a".repeat(300);
show(new RegExp("^a{300}$").test(a300), new RegExp("^a{301}$").test(a300), new RegExp("^a{2,250}").exec(a300)[0].length);
show(new RegExp("^a{2,250}?").exec(a300)[0].length, new RegExp("(a{150})+").exec(a300)[0].length);
show(new RegExp("^(?:(a)|b){0,200}$").exec("ab" + "b".repeat(150)));
show(new RegExp("(?:(x)|){150}").exec("xx"), new RegExp("(?:a|()){150}").exec("aa"));
show(new RegExp("b{9007199254740991}", "u").test("b"), /a{2147483648,2147483647}/.test("a"));
show(/(?:a?){2,}/.exec("aa"), /(a?){3}/.exec("a"), /(?:(a)|b|)*c/.exec("abc"));
show(/(?=(a+))a*b\1/.exec("baaabac"), /(?=(a+))/.exec("baaabac"), /(.*?)a(?!(a+)b\2c)\2(.*)/.exec("baaabaac"));
show(/(?<=a(?<b>.)c)d/.exec("abcd").groups, /(?<!(\d))x/.exec("1x x"));
show(/(?<=\1(a))b/.exec("aab"), /(?<=(a)\1)b/.exec("aab"));
show("aBc".replace(/b/i, "[$`|$'|$&]"), "abc".replace(/(?<x>b)/, "$<x>$<y>|$1$01$10"));
show("x".replace(/x/, "$0"), "abc".replace(/(b)/g, "$11"), "abcdefghijkl".replace(/(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)/, "$11-$10-$1"));
class R extends RegExp { exec(s) { const r = super.exec(s); if (r) r[0] = r[0].toUpperCase(); return r; } }
show("abab".replace(new R("a", "g"), "[$&]"), new R("b").test("abc"), "a-b-c".split(new R("-")));
show(Object.keys(/a/), /a/.lastIndex, Object.getOwnPropertyDescriptor(/a/, "lastIndex"));
const sticky = /a/y; show(sticky.test("ba"), sticky.lastIndex, (sticky.lastIndex = 1, sticky.test("ba")), sticky.lastIndex);
show("𝒳𝒴".split(/(?:)/u), "𝒳𝒴".split(""), "𝒳".match(/./gu), "𝒳".match(/./g).length);
show("aaa".lastIndexOf("a"), "x".padStart(3, "ab"), /[\u{1F600}-\u{1F64F}]/u.test("😃"), /^[^x]$/u.test("😃"), /^[^x]$/.test("😃"));
show(/\b/u.exec("é"), /\w/.test("é"), /[\s\S]/.test(" "), /\cJ/.test("\n"), /[\b]/.test("\b"));
show(/(?:)/g[Symbol.split]("abc", 2), "A1B2".match(/[a-z]\d/gi), "aaaa".match(/aa/g));
show(RegExp.prototype.toString.call({ source: "x", flags: "y" }), new RegExp(/ab/g, "i").flags, new RegExp(/ab/g).global);
show(RegExp.prototype.flags, Object.prototype.toString.call(RegExp.prototype), String(RegExp.prototype));
show(/[\d-z]/.test("-"), /[%--]/.test("&"), /\p{ASCII_Hex_Digit}/u.test("f"), /\P{Ll}/u.test("a"));
const it = "a1b2".matchAll(/\d/g); show(Object.prototype.toString.call(it), [...it].length);
show(/a/[Symbol.matchAll].name, RegExp.length, RegExp.name, RegExp.prototype.exec.length);
show(/(?<a>.)(?<b>.)/.exec("xy").groups, Object.getPrototypeOf(/(?<a>.)/.exec("x").groups));
}
{
function t(label, f) {
  try { const v = f(); console.log(label, "=>", typeof v === "string" ? JSON.stringify(v) : String(v)); }
  catch (e) { console.log(label, "!!", e.constructor.name + ": " + e.message); }
}
const d = (k) => Object.getOwnPropertyDescriptor(RegExp.prototype, k);
t("exec on {}", () => RegExp.prototype.exec.call({}, "a"));
t("exec on 1", () => RegExp.prototype.exec.call(1, "a"));
t("test on {}", () => RegExp.prototype.test.call({}, "a"));
t("test on 1", () => RegExp.prototype.test.call(1, "a"));
t("toString on 1", () => RegExp.prototype.toString.call(1));
t("global on {}", () => d("global").get.call({}));
t("global on 1", () => d("global").get.call(1));
t("global on proto", () => d("global").get.call(RegExp.prototype));
t("source on {}", () => d("source").get.call({}));
t("source on proto", () => d("source").get.call(RegExp.prototype));
t("flags on 1", () => d("flags").get.call(1));
t("flags on {}", () => d("flags").get.call({}));
t("match on 1", () => RegExp.prototype[Symbol.match].call(1, "a"));
t("replace on 1", () => RegExp.prototype[Symbol.replace].call(1, "a"));
t("search on 1", () => RegExp.prototype[Symbol.search].call(1, "a"));
t("split on 1", () => RegExp.prototype[Symbol.split].call(1, "a"));
t("matchAll on 1", () => RegExp.prototype[Symbol.matchAll].call(1, "a"));
t("bad flags", () => new RegExp("a", "gg"));
t("bad flags uv", () => new RegExp("a", "uv"));
t("bad pattern", () => new RegExp("(", "g"));
t("bad pattern2", () => new RegExp("a**"));
t("exec returns 1", () => { const r = /a/; r.exec = () => 1; return r.test("a"); });
t("compile flags", () => /a/.compile(/b/, "g"));
t("escape 1", () => RegExp.escape(1));
t("escape", () => RegExp.escape("a.b*c$ -_x0"));
t("source /", () => new RegExp("/").source);
t("source [/]", () => new RegExp("[/]").source);
t("source nl", () => new RegExp("\n").source);
t("source esc /", () => new RegExp("\\/").source);
t("source empty", () => new RegExp("").source);
t("toString", () => String(/a\/b/gimsuy));
t("flags", () => new RegExp("a", "dgimsvy").flags);
t("matchAll non-g", () => "a".matchAll(/a/));
t("replaceAll non-g", () => "a".replaceAll(/a/, ""));
t("lastIndex ro", () => { const r = /a/g; Object.defineProperty(r, "lastIndex", { writable: false }); return r.exec("b"); });
t("lastIndex ro2", () => { const r = /a/y; Object.defineProperty(r, "lastIndex", { writable: false, value: 0 }); return r.exec("a"); });
t("species ctor", () => Object.getOwnPropertyDescriptor(RegExp, Symbol.species).get.name);
t("Symbol.match name", () => RegExp.prototype[Symbol.match].name);
t("legacy $1", () => { /(b)(c)/.exec("abcd"); return [RegExp.$1, RegExp.$2, RegExp.lastMatch, RegExp["$`"], RegExp["$'"], RegExp.input, RegExp.lastParen].join(","); });
t("legacy keys", () => Object.getOwnPropertyNames(RegExp).join(","));
t("ctor call", () => RegExp(/a/g) === RegExp(/a/g));
t("groups", () => JSON.stringify(/(?<y>\d{4})-(?<m>\d\d)/d.exec("on 2024-05!")));
t("indices", () => JSON.stringify(/(?<y>\d{4})-(?<m>\d\d)/d.exec("on 2024-05!").indices.groups));
t("keys", () => Object.keys(/(?<y>\d{4})/d.exec("2024")).join(","));
t("tag", () => Object.prototype.toString.call(/a/));
t("named ctor", () => new RegExp("(?<a>x)\\k<b>"));
t("v class", () => new RegExp("[a&&&b]", "v"));
t("v bad", () => new RegExp("[(]", "v"));
t("u brace", () => new RegExp("{", "u"));
t("u a{", () => new RegExp("a{", "u"));
t("u ]", () => new RegExp("]", "u"));
t("u \\c", () => new RegExp("\\c", "u"));
t("u \\2", () => new RegExp("\\2(a)", "u"));
t("u \\00", () => new RegExp("\\00", "u"));
t("u [\\a]", () => new RegExp("[\\a]", "u"));
t("u \\a", () => new RegExp("\\a", "u"));
t("u [\\d-a]", () => new RegExp("[\\d-a]", "u"));
t("u \\x1", () => new RegExp("\\x1", "u"));
t("u \\u{110000}", () => new RegExp("\\u{110000}", "u"));
t("(?<a)", () => new RegExp("(?<a)"));
t("(?i-i:a)", () => new RegExp("(?i-i:a)"));
t("(?-:a)", () => new RegExp("(?-:a)"));
t("(?ii:a)", () => new RegExp("(?ii:a)"));
t("(?i)", () => new RegExp("(?i)"));
t("(?x:a)", () => new RegExp("(?x:a)"));
t("(?--i:a)", () => new RegExp("(?--i:a)"));
t("\\p{Foo}", () => new RegExp("\\p{Foo}", "u"));
t("[\\p{Foo}]", () => new RegExp("[\\p{Foo}]", "u"));
t("[^\\q{ab}]", () => new RegExp("[^\\q{ab}]", "v"));
t("big", () => new RegExp("a{2147483648}").test("a"));
t("big2", () => new RegExp("a{0,2147483648}").test("a"));
t("big3", () => new RegExp("a{2147483648,2147483647}"));
t("\\k<a> no group u", () => new RegExp("\\k<a>", "u"));
t("\\k no names", () => new RegExp("\\k").test("k"));
t("(?<a>)\\k", () => new RegExp("(?<a>.)\\k"));
t("dup", () => new RegExp("(?<a>.)(?<a>.)"));
t("(?<=a)*", () => new RegExp("(?<=a)*"));
t("(?=a)*", () => new RegExp("(?=a)*").test(""));
t("(?=a)* u", () => new RegExp("(?=a)*", "u"));
}
{
const cases = [["(?i-m-s:a)", ""], ["(?ii:a)", ""], ["(?i-i:a)", ""], ["(?-:a)", ""], ["(?i-:a)", ""], ["(?x:a)", ""], ["(?i", ""], ["(?i:", ""],
  ["{", "u"], ["a{", "u"], ["{1}", "u"], ["}", "u"], ["a|{", "u"], ["({)", "u"], ["(?:{)", "u"], ["{", "v"],
  ["[\\p{L}--\\p{Foo}]", "v"], ["\\p{Foo}", "v"], ["[\\p{Lu}&&\\P{Foo}]", "v"], ["[\\P{Foo}]", "u"], ["[\\p{Lu", "u"], ["\\p{Lu", "u"],
  ["[\\p{Script=Foo}]", "u"], ["\\c0", "v"], ["[\\c0]", "u"], ["(?<a\\u{110000}>.)", ""], ["(?<a\\uD800>.)", "u"],
  ["\\k<a\\u{110000}>(?<a>.)", "u"], ["\\P{RGI_Emoji}", "v"], ["[\\P{RGI_Emoji}]", "v"]];
for (const [p, f] of cases) {
  let a = "ok", b = "ok";
  try { new RegExp(p, f); } catch (e) { a = e.message.replace(/^.*: /, ""); }
  try { eval("/" + p + "/" + f); } catch (e) { b = e.message.replace(/^.*: /, ""); }
  console.log(p, f, "|", a, "|", b);
}
}
{
const cases = [["(?<a\\u{zz}>.)", ""], ["(?<a\\uzz>.)", ""], ["(?<a\\u{110000}>.)", "u"], ["(?<a\\u{41>.)", "u"], ["(?<a\\u12>.)", "u"], ["(?<a\\x41>.)", "u"],
  ["(?<a\\u{FFFFFFFFF}>.)", ""], ["(?<\\u{110000}>.)", ""], ["^{", "u"], ["^{1}", "u"], ["\\b{", "u"], ["(?=a){", "u"], ["(?=a){1}", "u"], ["a{1}{", "u"], ["a{1}{1}", "u"],
  ["a**", "u"], ["a{1}{", ""], ["(?ms-i", ""], ["(?-", ""], ["(?i-s", ""], ["(?-i)", ""], ["(?--i:a)", ""]];
for (const [p, f] of cases) {
  let a = "ok", b = "ok";
  try { new RegExp(p, f); } catch (e) { a = e.message.replace(/^.*: /, ""); }
  try { eval("/" + p + "/" + f); } catch (e) { b = e.message.replace(/^.*: /, ""); }
  console.log(p, f, "|", a, "|", b);
}
}
