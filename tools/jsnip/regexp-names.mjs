// Writes lib/JSnip/RegExpNames.ww: the Unicode property names and values a regular expression's
// \p{...} may give, taken from acorn's source (the reference reader, tests/remote/README.md), so
// that JSnip's reader takes the names acorn takes. Run by Node, never by ww:
//
//   node tools/jsnip/regexp-names.mjs <acorn.mjs> lib/JSnip/RegExpNames.ww
import * as fs from "node:fs";

const [acornPath, outPath] = process.argv.slice(2);
const src = fs.readFileSync(acornPath, "utf8");
const pick = name => new RegExp("var " + name + " = \"([^\"]*)\"").exec(src)[1];

const binary = pick("ecma9BinaryProperties") + " Extended_Pictographic EBase EComp EMod EPres ExtPict";
let scripts = pick("ecma9ScriptValues");
for (const n of [10, 11, 12, 13]) {
  scripts += " " + new RegExp("var ecma" + n + "ScriptValues = ecma" + (n - 1) + "ScriptValues \\+ \"([^\"]*)\"").exec(src)[1];
}
scripts += " " + pick("scriptValuesAddedInUnicode");

function set(name, comment, words) {
  const lines = [];
  let line = "";
  for (const w of [...new Set(words.split(" ").filter(w => w))]) {
    if (line.length + w.length + 1 > 104) { lines.push(line); line = ""; }
    line += (line ? " " : "") + w;
  }
  lines.push(line);
  return comment + "\ninternal val " + name + " : FrozenSet<string> = (\n  \"" + lines.join(" \" +\n  \"") +
    "\").split(\" \").toSet().frozen()\n";
}

const version = JSON.parse(fs.readFileSync(acornPath.replace(/dist[\\/]acorn\.mjs$/, "package.json"), "utf8")).version;
let text = "// The names a regular expression's \\p{...} may give (ECMAScript's tables of Unicode properties and\n" +
  "// their values, as acorn " + version + " lists them, for Unicode 17), which RegExpSyntax.ww checks names against.\n" +
  "// Made from acorn's lists by tools/jsnip/regexp-names.mjs; JSnip's part J3, which matches by them,\n" +
  "// brings the characters too.\n\n";
text += set("__jsRegExpBinary", "// Binary properties: \\p{Alphabetic}.", binary) + "\n";
text += set("__jsRegExpCategories", "// General_Category's values: \\p{Lu}, \\p{General_Category=Letter}.", pick("unicodeGeneralCategoryValues")) + "\n";
text += set("__jsRegExpScripts", "// Script's and Script_Extensions's values: \\p{Script=Greek}.", scripts) + "\n";
text += set("__jsRegExpStringProperties", "// Properties of strings, only with the v flag: \\p{RGI_Emoji}.", pick("ecma14BinaryPropertiesOfStrings"));
fs.writeFileSync(outPath, text);
