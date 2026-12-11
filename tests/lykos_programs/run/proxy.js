const log = [];
const target = { a: 1, b: 2 };
const p = new Proxy(target, {
  get(t, k, r) { log.push("get " + String(k)); return Reflect.get(t, k, r); },
  has(t, k) { log.push("has " + String(k)); return k in t; },
  ownKeys(t) { log.push("ownKeys"); return Reflect.ownKeys(t); },
  set(t, k, v, r) { log.push("set " + String(k)); return Reflect.set(t, k, v, r); },
  deleteProperty(t, k) { log.push("delete " + String(k)); return delete t[k]; },
});
console.log(p.a, "a" in p, Object.keys(p));
p.c = 3; delete p.a;
console.log(JSON.stringify(target), log.join(","));
const f = new Proxy(function (x) { return x * 2; }, { apply(t, th, args) { return t(...args) + 1; } });
console.log(f(5), typeof f, Array.isArray(new Proxy([], {})));
const { proxy, revoke } = Proxy.revocable({}, {});
revoke();
try { proxy.x; } catch (e) { console.log(e.constructor.name + ": " + e.message); }
const frozen = Object.freeze({ k: 1 });
try { new Proxy(frozen, { get() { return 2; } }).k; } catch (e) { console.log(e.message); }
class A { constructor(x) { this.x = x; } }
const PA = new Proxy(A, { construct(t, args, nt) { return new t(args[0] + 10); } });
console.log(new PA(1).x, Reflect.construct(A, [7]).x, Reflect.ownKeys({ z: 1, [Symbol.iterator]: 0 }).length);
console.log(Reflect.has({ q: 1 }, "q"), Reflect.getPrototypeOf([]) === Array.prototype, Object.prototype.toString.call(new Proxy([], {})));
try { Reflect.get(1, "a"); } catch (e) { console.log(e.message); }
