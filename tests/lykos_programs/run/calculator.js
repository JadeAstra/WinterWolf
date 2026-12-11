// A tokenizer and recursive-descent parser for arithmetic, evaluating with variables and functions, and its errors.
function tokenize(src) {
  const tokens = []; let i = 0;
  while (i < src.length) {
    const ch = src[i];
    if (ch === " ") { i++; continue; }
    if ((ch >= "0" && ch <= "9") || ch === ".") { let j = i; while (j < src.length && ((src[j] >= "0" && src[j] <= "9") || src[j] === ".")) j++; tokens.push({ t: "num", v: parseFloat(src.slice(i, j)) }); i = j; continue; }
    if ((ch >= "a" && ch <= "z") || ch === "_") { let j = i; while (j < src.length && ((src[j] >= "a" && src[j] <= "z") || src[j] === "_")) j++; tokens.push({ t: "id", v: src.slice(i, j) }); i = j; continue; }
    if ("+-*/^(),=".includes(ch)) { tokens.push({ t: ch }); i++; continue; }
    throw new SyntaxError(`unexpected '${ch}' at ${i}`);
  }
  tokens.push({ t: "end" });
  return tokens;
}
function parse(tokens) {
  let p = 0;
  const peek = () => tokens[p], take = (t) => { if (tokens[p].t !== t) throw new SyntaxError(`expected ${t}, found ${tokens[p].t}`); return tokens[p++]; };
  const primary = () => {
    const tk = peek();
    if (tk.t === "num") { p++; return { k: "num", v: tk.v }; }
    if (tk.t === "id") { p++; if (peek().t === "(") { p++; const args = [expr()]; while (peek().t === ",") { p++; args.push(expr()); } take(")"); return { k: "call", f: tk.v, args }; } return { k: "var", n: tk.v }; }
    if (tk.t === "(") { p++; const e = expr(); take(")"); return e; }
    if (tk.t === "-") { p++; return { k: "neg", e: unary() }; }
    throw new SyntaxError(`unexpected ${tk.t}`);
  };
  const unary = () => primary();
  const power = () => { const b = unary(); if (peek().t === "^") { p++; return { k: "^", l: b, r: power() }; } return b; };
  const term = () => { let l = power(); while (peek().t === "*" || peek().t === "/") { const op = tokens[p++].t; l = { k: op, l, r: power() }; } return l; };
  const expr = () => { let l = term(); while (peek().t === "+" || peek().t === "-") { const op = tokens[p++].t; l = { k: op, l, r: term() }; } return l; };
  const stmt = () => { if (peek().t === "id" && tokens[p + 1].t === "=") { const n = tokens[p].v; p += 2; return { k: "set", n, e: expr() }; } return expr(); };
  const s = stmt(); take("end"); return s;
}
const env = { pi: Math.PI }, fns = { max: Math.max, min: Math.min, sqrt: Math.sqrt, hyp: (a, b) => Math.hypot(a, b) };
function evaluate(n) {
  switch (n.k) {
    case "num": return n.v;
    case "var": if (!(n.n in env)) throw new ReferenceError(`${n.n} is not defined`); return env[n.n];
    case "set": return (env[n.n] = evaluate(n.e));
    case "neg": return -evaluate(n.e);
    case "call": if (!fns[n.f]) throw new TypeError(`${n.f} is not a function`); return fns[n.f](...n.args.map(evaluate));
    case "+": return evaluate(n.l) + evaluate(n.r);
    case "-": return evaluate(n.l) - evaluate(n.r);
    case "*": return evaluate(n.l) * evaluate(n.r);
    case "/": return evaluate(n.l) / evaluate(n.r);
    case "^": return evaluate(n.l) ** evaluate(n.r);
  }
}
for (const line of ["1 + 2 * 3", "(1 + 2) * 3", "2 ^ 3 ^ 2", "-2 ^ 2", "x = 4", "y = x * 2 + 1", "hyp(3, x)", "max(1, y, 3) / 2", "sqrt(2) * sqrt(2)", "z + 1", "2 * (3", "foo(1)", "3 $ 4", "pi * 2"]) {
  try { console.log(line.padEnd(18), "=", evaluate(parse(tokenize(line)))); } catch (e) { console.log(line.padEnd(18), "!", e.name + ": " + e.message); }
}
console.log(JSON.stringify(parse(tokenize("a = 1 + b * 2"))));
