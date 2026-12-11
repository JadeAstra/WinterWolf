// Template strings, plain and tagged.
const name = "world", n = 3;
console.log(`hello ${name}`, `${n} * 2 = ${n * 2}`, `nested ${`inner ${n}`}`, `multi
line`, `\u0041\x42\n`.length, `${{}}`, `${[1, 2]}`, `${null} ${undefined}`);
function tag(strings, ...values) { return { strings: [...strings], raw: strings.raw, values, frozen: Object.isFrozen(strings) }; }
console.log(tag`a${1}b${2}c`, tag``, tag`${"only"}`);
console.log(String.raw`C:\new\table ${n}`, String.raw({ raw: ["x", "y", "z"] }, 1, 2, 3), String.raw({ raw: "abc" }, "-", "+"));
const sites = [];
function remember(s) { sites.push(s); return s; }
for (let i = 0; i < 2; i++) remember`same site ${i}`;
remember`other site`;
console.log(sites[0] === sites[1], sites[0] === sites[2]);
console.log(tag`\unicode and \xbad`.strings, tag`\unicode`.raw);
const obj = { prefix: ">", fmt(s, ...v) { return this.prefix + s.map((x, i) => x + (v[i] ?? "")).join(""); } };
console.log(obj.fmt`x=${1}, y=${2}`);
const html = (s, ...v) => s.reduce((out, str, i) => out + str + (i < v.length ? String(v[i]) : ""), "");
console.log(typeof html);
const curried = (a) => (s, ...v) => a + s.join("|") + v.join(",");
console.log(curried("pre:")`one${1}two${2}three`);
console.log(`${1}${2}${3}`, `a${""}b`, `\`backtick\``, `$notsub {} $`, `\${escaped}`);
try { `${Symbol("s")}`; } catch (e) { console.log(e.message); }
console.log(`${{ toString() { return "custom"; } }}`, `${{ valueOf() { return 1; }, toString() { return "str wins"; } }}`);
