// What acorn (the reference parser, ESTree's shape) and V8 (Node's engine) make of each file JSnip's
// reader is measured on (the JSnip plan, part J1): run by Node, never by ww. For each file and each
// way it is read (a sloppy script, a strict one, a module, CommonJS), one line of JSON:
//
//   {"f": path, "m": mode, "h": sha256 of acorn's tree as tools/jsnip/test262.ww dumps it}
//   {"f": path, "m": mode, "e": acorn's message, "v8": V8's message or null where V8 reads it}
//
// so that ww's side compares hashes, and a tree is dumped in full only for a file that differs
// (--dump). Node and acorn are downloads (tests/remote/README.md): Node's long-term release in
// WSL, acorn from npm's registry, neither kept in the repository.
//
//   node --experimental-vm-modules tools/jsnip/reference.mjs <acorn.mjs> test262 <test262 folder> <out.jsonl>
//   node --experimental-vm-modules tools/jsnip/reference.mjs <acorn.mjs> corpus <folder> <out.jsonl>
//   node tools/jsnip/reference.mjs <acorn.mjs> --dump <mode> <file>      one tree, in full
import * as fs from "node:fs";
import * as path from "node:path";
import * as crypto from "node:crypto";
import * as vm from "node:vm";

const [acornPath, what, ...rest] = process.argv.slice(2);
const acorn = await import(path.resolve(acornPath));

// The text read in a mode: a strict test with "use strict" before it, as test262's INTERPRETING.md
// says a runner gives it.
export function textFor(source, mode) { return mode === "strict" ? '"use strict";\n' + source : source; }

function parse(text, mode) {
  return acorn.parse(text, {
    ecmaVersion: "latest", sourceType: mode === "module" ? "module" : "script", locations: true,
    allowReturnOutsideFunction: mode === "commonjs", allowHashBang: true,
  });
}

// A float as its 64 bits in hex: exact, and needing no number written as text.
function bits(n) {
  const view = new DataView(new ArrayBuffer(8));
  view.setFloat64(0, n);
  return "#" + view.getBigUint64(0).toString(16).padStart(16, "0");
}

// The tree as one text: a node's place (its UTF-16 offsets, then line:column to line:column) after
// "{@", then its fields by name in order; strings as JSON writes them (lone surrogates \udxxx);
// numbers by their bits; a regular expression's or bigint's value null (its regex and bigint
// fields say what it is).
export function dump(v) {
  if (v === null || v === undefined) return "null";
  if (typeof v === "boolean") return String(v);
  if (typeof v === "number") return bits(v);
  if (typeof v === "bigint") return "null";
  if (typeof v === "string") return JSON.stringify(v);
  if (Array.isArray(v)) return "[" + v.map(dump).join(",") + "]";
  if (v instanceof RegExp) return "null";
  let s = "{";
  if (typeof v.type === "string") {
    s += "@" + v.start + "-" + v.end + "@" + v.loc.start.line + ":" + v.loc.start.column + "-" + v.loc.end.line + ":" + v.loc.end.column + " ";
  }
  const keys = Object.keys(v).filter(k => k !== "loc" && k !== "start" && k !== "end").sort();
  return s + keys.map(k => k + "=" + dump(v[k])).join(",") + "}";
}

// What V8 says of the text: null where it reads it, else its SyntaxError's message.
function v8(text, mode) {
  try {
    if (mode === "module") {
      new vm.SourceTextModule(text);
    } else if (mode === "commonjs") {
      vm.compileFunction(text, ["exports", "require", "module", "__filename", "__dirname"]);
    } else {
      new vm.Script(text);
    }
    return null;
  } catch (e) {
    return e instanceof SyntaxError || (e && e.name === "SyntaxError") ? e.message : "(" + e + ")";
  }
}

// A test262 file's modes, from its front matter's flags, as INTERPRETING.md gives them.
export function modesOf(source) {
  const meta = /\/\*---([\s\S]*?)---\*\//.exec(source);
  const flags = meta ? (/flags:\s*\[([^\]]*)\]/.exec(meta[1]) || [null, ""])[1].split(",").map(s => s.trim()) : [];
  if (flags.includes("module")) return ["module"];
  if (flags.includes("raw") || flags.includes("noStrict")) return ["sloppy"];
  if (flags.includes("onlyStrict")) return ["strict"];
  return ["sloppy", "strict"];
}

function line(out, file, mode, source) {
  const text = textFor(source, mode);
  let record;
  try {
    const tree = parse(text, mode);
    record = {f: file, m: mode, h: crypto.createHash("sha256").update(dump(tree), "utf8").digest("hex")};
  } catch (e) {
    if (!(e instanceof SyntaxError)) throw e;
    record = {f: file, m: mode, e: e.message, v8: v8(text, mode)};
  }
  if (record.h) {
    const said = v8(text, mode);
    if (said !== null) record.v8 = said;
  }
  out.push(JSON.stringify(record));
}

function walk(dir, found) {
  for (const entry of fs.readdirSync(dir, {withFileTypes: true}).sort((a, b) => a.name < b.name ? -1 : a.name > b.name ? 1 : 0)) {
    const p = path.join(dir, entry.name);
    if (entry.isDirectory()) walk(p, found);
    else if (/\.(js|mjs|cjs)$/.test(entry.name)) found.push(p);
  }
  return found;
}

// In the corpus, a .js file's kind from the package.json nearest above it ("type": "module").
function corpusMode(file) {
  if (file.endsWith(".mjs")) return "module";
  if (file.endsWith(".cjs")) return "commonjs";
  for (let dir = path.dirname(file); dir !== path.dirname(dir); dir = path.dirname(dir)) {
    const pkg = path.join(dir, "package.json");
    if (fs.existsSync(pkg)) {
      try { return JSON.parse(fs.readFileSync(pkg, "utf8")).type === "module" ? "module" : "commonjs"; } catch { return "commonjs"; }
    }
  }
  return "commonjs";
}

if (what === "--dump") {
  const [mode, file] = rest;
  console.log(dump(parse(textFor(fs.readFileSync(file, "utf8"), mode), mode)));
} else if (what === "test262" || what === "corpus") {
  const [root, outFile] = rest;
  const out = [];
  const top = what === "test262" ? path.join(root, "test") : root;
  for (const file of walk(top, [])) {
    const rel = path.relative(root, file).split(path.sep).join("/");
    const source = fs.readFileSync(file, "utf8");
    if (what === "test262" && rel.endsWith("_FIXTURE.js")) continue;
    for (const mode of what === "test262" ? modesOf(source) : [corpusMode(file)]) line(out, rel, mode, source);
  }
  fs.writeFileSync(outFile, out.join("\n") + "\n");
  console.log(`${out.length} lines written to ${outFile}`);
} else {
  console.error("usage: node tools/jsnip/reference.mjs <acorn.mjs> test262|corpus <folder> <out.jsonl> | --dump <mode> <file>");
  process.exit(2);
}
