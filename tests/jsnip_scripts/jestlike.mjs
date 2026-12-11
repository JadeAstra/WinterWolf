// A small runner in the manner of Jest, of our own (the JSnip plan, J5): enough of describe, it,
// expect, jest.fn and beforeEach for the tests of the scripts J5 runs, which were written for
// Jest. Node and ww run each test file with this alone, and their outputs are compared. It prints
// each test's name and whether it passed, a failure's message as this file words it, and a
// summary (no exit code: JSnip has no process, the plan's question 3).

const root = { name: "", children: [], tests: [], before: [], parent: null };
let current = root;

class Mismatch extends Error {}

function describe(name, body) {
  const d = { name: String(name), children: [], tests: [], before: [], parent: current };
  current.children.push({ kind: "describe", d });
  const saved = current;
  current = d;
  try { body(); } finally { current = saved; }
}

function it(name, body) {
  current.children.push({ kind: "test", name: String(name), body });
}

function beforeEach(body) { current.before.push(body); }

// ---- Showing values, the same in every engine ----

function show(v, depth = 0, seen = []) {
  if (v === null) return "null";
  if (v === undefined) return "undefined";
  const t = typeof v;
  if (t === "string") return JSON.stringify(v);
  if (t === "number") return Object.is(v, -0) ? "-0" : String(v);
  if (t === "bigint") return String(v) + "n";
  if (t === "boolean") return String(v);
  if (t === "symbol") return v.toString();
  if (t === "function") return "[Function " + (v.name || "anonymous") + "]";
  if (seen.includes(v)) return "[Circular]";
  if (depth > 3) return Array.isArray(v) ? "[Array]" : "[Object]";
  const inner = seen.concat([v]);
  if (Array.isArray(v)) {
    const items = [];
    for (let i = 0; i < v.length && i < 30; i += 1) items.push(i in v ? show(v[i], depth + 1, inner) : "<empty>");
    if (v.length > 30) items.push("... " + (v.length - 30) + " more");
    return "[" + items.join(", ") + "]";
  }
  if (v instanceof Map) return "Map {" + [...v].slice(0, 30).map(([k, x]) => show(k, depth + 1, inner) + " => " + show(x, depth + 1, inner)).join(", ") + "}";
  if (v instanceof Set) return "Set {" + [...v].slice(0, 30).map((x) => show(x, depth + 1, inner)).join(", ") + "}";
  if (v instanceof Date) return "Date(" + (isNaN(v.getTime()) ? "invalid" : v.toISOString()) + ")";
  if (v instanceof RegExp) return v.toString();
  if (v instanceof Error) return v.name + ": " + v.message;
  const proto = Object.getPrototypeOf(v);
  const name = proto === null ? "Object" : proto === Object.prototype ? "" : (proto.constructor && proto.constructor.name) || "Object";
  const keys = Object.keys(v).slice(0, 30);
  const body = keys.map((k) => k + ": " + show(v[k], depth + 1, inner)).join(", ");
  return (name ? name + " " : "") + "{" + body + "}";
}

// ---- Equality as Jest's toEqual has it: own enumerable properties, undefined ones ignored,
// a class not looked at ----

function equal(a, b, seen = []) {
  if (Object.is(a, b)) return true;
  if (typeof a !== "object" || typeof b !== "object" || a === null || b === null) return false;
  for (const [x, y] of seen) if (x === a && y === b) return true;
  const inner = seen.concat([[a, b]]);
  if (Array.isArray(a) !== Array.isArray(b)) return false;
  if (a instanceof Date || b instanceof Date) return a instanceof Date && b instanceof Date && Object.is(a.getTime(), b.getTime());
  if (a instanceof RegExp || b instanceof RegExp) return a instanceof RegExp && b instanceof RegExp && String(a) === String(b);
  if (a instanceof Map || b instanceof Map) {
    if (!(a instanceof Map && b instanceof Map) || a.size !== b.size) return false;
    for (const [k, x] of a) if (!b.has(k) || !equal(x, b.get(k), inner)) return false;
    return true;
  }
  if (a instanceof Set || b instanceof Set) {
    if (!(a instanceof Set && b instanceof Set) || a.size !== b.size) return false;
    for (const x of a) if (!b.has(x) && ![...b].some((y) => equal(x, y, inner))) return false;
    return true;
  }
  if (Array.isArray(a)) {
    if (a.length !== b.length) return false;
    for (let i = 0; i < a.length; i += 1) if (!equal(a[i], b[i], inner)) return false;
    return true;
  }
  const keys = (o) => Object.keys(o).filter((k) => o[k] !== undefined);
  const ka = keys(a);
  const kb = keys(b);
  if (ka.length !== kb.length) return false;
  for (const k of ka) if (!Object.prototype.hasOwnProperty.call(b, k) || !equal(a[k], b[k], inner)) return false;
  return true;
}

// ---- expect ----

function matchers(actual, negated) {
  const check = (ok, words) => {
    if (ok === negated) throw new Mismatch("expected " + show(actual) + (negated ? " not " : " ") + words);
  };
  const m = {
    toBe: (e) => check(Object.is(actual, e), "to be " + show(e)),
    toEqual: (e) => check(equal(actual, e), "to equal " + show(e)),
    toStrictEqual: (e) => check(equal(actual, e), "to equal " + show(e)),
    toBeNull: () => check(actual === null, "to be null"),
    toBeUndefined: () => check(actual === undefined, "to be undefined"),
    toBeDefined: () => check(actual !== undefined, "to be defined"),
    toBeTruthy: () => check(!!actual, "to be truthy"),
    toBeFalsy: () => check(!actual, "to be falsy"),
    toBeLessThan: (e) => check(actual < e, "to be less than " + show(e)),
    toBeGreaterThan: (e) => check(actual > e, "to be greater than " + show(e)),
    toBeLessThanOrEqual: (e) => check(actual <= e, "to be at most " + show(e)),
    toBeGreaterThanOrEqual: (e) => check(actual >= e, "to be at least " + show(e)),
    toBeCloseTo: (e, digits = 2) => check(Math.abs(e - actual) < Math.pow(10, -digits) / 2, "to be close to " + show(e) + " (" + digits + " digits)"),
    toContain: (e) => check(actual != null && actual.includes(e), "to contain " + show(e)),
    toHaveLength: (n) => check(actual != null && actual.length === n, "to have length " + n),
    toHaveBeenCalledTimes: (n) => {
      const calls = actual && actual.mock ? actual.mock.calls.length : -1;
      if ((calls === n) === negated) throw new Mismatch("expected the mock" + (negated ? " not " : " ") + "to be called " + n + " times, but it was called " + calls + " times");
    },
    toThrow: (e) => {
      let thrown = false;
      let error;
      try { actual(); } catch (x) { thrown = true; error = x; }
      let ok = thrown;
      if (thrown && e !== undefined) {
        const message = error && typeof error === "object" ? error.message : String(error);
        if (typeof e === "string") ok = String(message).includes(e);
        else if (e instanceof RegExp) ok = e.test(String(message));
        else if (typeof e === "function") ok = error instanceof e;
        else if (e && typeof e === "object") ok = message === e.message;
      }
      if (ok === negated) {
        throw new Mismatch("expected the function" + (negated ? " not " : " ") + "to throw" + (e === undefined ? "" : " " + show(e)) +
                           (thrown ? ", it threw " + show(error) : ", it threw nothing"));
      }
    },
  };
  return m;
}

function expect(actual) {
  const m = matchers(actual, false);
  m.not = matchers(actual, true);
  return m;
}

const jest = {
  fn(impl) {
    const mock = { calls: [], results: [] };
    const f = function (...args) {
      mock.calls.push(args);
      const value = impl ? impl.apply(this, args) : undefined;
      mock.results.push({ type: "return", value });
      return value;
    };
    f.mock = mock;
    return f;
  },
};

Object.assign(globalThis, { describe, it, test: it, expect, jest, beforeEach });

// ---- Running ----

let passed = 0;
let failed = 0;

async function runDescribe(d, path, befores) {
  const all = befores.concat(d.before);
  for (const c of d.children) {
    if (c.kind === "describe") {
      await runDescribe(c.d, path.concat([c.d.name]), all);
      continue;
    }
    const name = path.concat([c.name]).filter((s) => s !== "").join(" > ");
    try {
      for (const b of all) await b();
      await c.body();
      passed += 1;
      console.log("ok   " + name);
    } catch (e) {
      failed += 1;
      const words = e instanceof Mismatch ? e.message : "it threw " + show(e);
      console.log("FAIL " + name + ": " + words);
    }
  }
}

globalThis.__jestlikeRun = async function () {
  await runDescribe(root, [], []);
  console.log(passed + " passed, " + failed + " failed");

};
