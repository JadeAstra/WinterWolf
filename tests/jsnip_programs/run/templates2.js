// Template literals: nesting, expressions, line ends, escapes, String.raw, tags that build things.
const user = { name: "Ann", items: ["pen", "ink"] };
console.log(`${user.name} has ${user.items.length} item${user.items.length === 1 ? "" : "s"}: ${user.items.map((i, n) => `${n + 1}. ${i}`).join(", ")}`);
console.log(`multi
line
  kept`, `tab\there`, `A\x42\u{43}`, `\``, `$`, `$\{not}`, `${"$"}{x}`, `${1}${2}`, `${[1, 2]}`, `${{}}`, `${null} ${undefined}`);
console.log(String.raw`a\nb${1 + 1}\t`, String.raw`A`.length, String.raw({ raw: ["x", "y", "z"] }, 1, 2, 3));
const html = (strings, ...values) => strings.reduce((out, s, i) => out + s + (i < values.length ? String(values[i]).replace("<", "&lt;").replace(">", "&gt;") : ""), "");
console.log(html`<p>${"<b>bold</b>"} and ${42}</p>`);
const units = (strings, ...values) => strings.raw.map((s, i) => s + (i < values.length ? values[i] + "px" : "")).join("");
console.log(units`width: ${10}; height: ${20};`);
const sameSite = (s) => s;
const sites = []; for (let i = 0; i < 2; i++) sites.push(sameSite`x`);
console.log(sites[0] === sites[1], sameSite`x` === sameSite`x`, Object.isFrozen(sites[0]), Array.isArray(sites[0].raw));
const tagged = (s, ...v) => ({ s: [...s], raw: [...s.raw], v });
console.log(tagged`a${1}\n${2}c`, tagged`\unicode`.s[0], tagged`\unicode`.raw[0]);
const fn = function () { return this.prefix + arguments[0][0]; };
console.log(fn.call({ prefix: ">" }, ["called"]), { prefix: "#", fn }.fn`tag on method`);
console.log(`${`${`deep`}`}`, `a${`b${`c`}d`}e`, typeof `${1}`, `${1 + 1 === 2}`);
