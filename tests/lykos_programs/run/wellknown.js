const money = { amount: 5, [Symbol.toPrimitive](hint) { return hint === "number" ? this.amount : hint === "string" ? "$" + this.amount : "default:" + this.amount; } };
console.log(+money, `${money}`, money + "", money * 2, String(money), [money] + "", money == "default:5");
class Even { static [Symbol.hasInstance](n) { return n % 2 === 0; } }
console.log(2 instanceof Even, 3 instanceof Even);
class Tagged { get [Symbol.toStringTag]() { return "Tagged!"; } }
console.log(Object.prototype.toString.call(new Tagged()), String(new Tagged()), Object.prototype.toString.call(null), Object.prototype.toString.call([]), Object.prototype.toString.call(() => 1));
const s1 = Symbol("desc"), s2 = Symbol.for("shared"), s3 = Symbol.for("shared");
console.log(s1.toString(), s1.description, s2 === s3, Symbol.keyFor(s2), Symbol.keyFor(s1), typeof Symbol.iterator, Symbol.iterator.toString(), Symbol().description);
try { s1 + ""; } catch (e) { console.log(e.constructor.name, e.message); }
try { new Symbol(); } catch (e) { console.log(e.constructor.name, e.message); }
const obj = { [s1]: 1, regular: 2 };
console.log(Object.keys(obj), JSON.stringify(obj), obj[s1], s1 in obj, Object.getOwnPropertySymbols(obj).map(String));
const countdown = { from: 3, [Symbol.iterator]: function* () { for (let i = this.from; i > 0; i--) yield i; } };
console.log([...countdown], Array.from(countdown, x => x * 10));
const wrapped = Object(Symbol("boxed"));
console.log(typeof wrapped, wrapped.description, wrapped instanceof Symbol);
