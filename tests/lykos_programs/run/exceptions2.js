// Errors as objects: the hierarchy, names and messages, cause, toString, custom classes, rethrowing, thrown non-errors.
const kinds = [Error, TypeError, RangeError, SyntaxError, ReferenceError, EvalError, URIError];
for (const K of kinds) { const e = new K("msg"); console.log(K.name, e.name, String(e), e instanceof Error, Object.getPrototypeOf(K) === (K === Error ? Function.prototype : Error), Object.keys(e)); }
const withCause = new Error("outer", { cause: new TypeError("inner") });
console.log(withCause.cause.message, "cause" in new Error("x"), "cause" in new Error("x", {}), Object.getOwnPropertyDescriptor(withCause, "cause").enumerable);
console.log(String(new Error()), String(new Error("")), new Error(undefined).message === "", new Error(42).message, Error("no new") instanceof Error);
const e2 = new Error("m"); e2.name = "Custom"; console.log(String(e2));
const e3 = new Error("m"); e3.name = ""; console.log(String(e3));
console.log(Error.prototype.toString.call({ name: "Fake", message: "obj" }), Error.prototype.name, Error.prototype.message === "", TypeError.prototype.name);
class ValidationError extends Error {
  constructor(field, message) { super(message); this.name = "ValidationError"; this.field = field; }
}
class RequiredError extends ValidationError { constructor(field) { super(field, `${field} is required`); this.name = "RequiredError"; } }
function validate(user) { if (!user.name) throw new RequiredError("name"); if (user.age < 0) throw new ValidationError("age", "age must not be negative"); return "ok"; }
for (const u of [{ name: "a", age: 1 }, { age: 1 }, { name: "b", age: -1 }]) {
  try { console.log(validate(u)); } catch (e) {
    if (e instanceof RequiredError) console.log("required:", e.field, e.message);
    else if (e instanceof ValidationError) console.log("invalid:", e.field, String(e));
    else throw e;
  }
}
for (const thrown of [42, "text", null, undefined, { code: 1 }, [1, 2], Symbol("s")]) {
  try { throw thrown; } catch (e) { console.log(typeof e, e === thrown || (e !== e && thrown !== thrown)); }
}
function wrapper() { try { null.f(); } catch (e) { throw new Error("could not read settings", { cause: e }); } }
try { wrapper(); } catch (e) { console.log(e.message, "<-", e.cause.name); }
const err = new RangeError("r");
console.log(err.constructor === RangeError, Object.prototype.toString.call(err), typeof err.stack, err.stack.split("\n")[0]);
