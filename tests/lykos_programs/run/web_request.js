// A Request's attributes from its init, as Node gives them, and the errors of a bad init; and
// Headers' iterators, which read the headers as they are at each step.
const cases = [
  ["window", { window: {} }], ["window null", { window: null }], ["navigate", { mode: "navigate" }], ["bad referrer", { referrer: "http:" }],
  ["no-cors PUT", { mode: "no-cors", method: "PUT" }], ["only-if-cached", { cache: "only-if-cached" }],
  ["only-if-cached no-cors", { cache: "only-if-cached", mode: "no-cors" }], ["only-if-cached same-origin", { cache: "only-if-cached", mode: "same-origin" }],
  ["referrerPolicy", { referrerPolicy: "sameorigin" }], ["mode", { mode: "sameorigin" }], ["credentials", { credentials: "never" }],
  ["cache", { cache: "notacache" }], ["duplex", { duplex: "full" }], ["redirect", { redirect: "x" }],
];
for (const [name, init] of cases) {
  try {
    const r = new Request("http://a.test/x", init);
    console.log(name, "ok", r.mode, r.cache);
  } catch (e) {
    // Node words the bad words of an init "undefined: ...", and a no-cors method's with a quote
    // left open; Lykos says "Request constructor: ..." and closes it.
    console.log(name, e.name, /accepted type|no-cors mode/.test(e.message) ? "" : e.message);
  }
}
const attrs = r => [r.destination, r.referrer, r.referrerPolicy, r.mode, r.credentials, r.cache, r.integrity, r.keepalive,
                    r.isReloadNavigation, r.isHistoryNavigation, r.duplex].map(String).join("|");
const r = new Request("http://a.test/", { referrer: "http://a.test/r?q#f", referrerPolicy: "origin", mode: "same-origin",
                                          credentials: "omit", cache: "reload", integrity: "abc", keepalive: true });
console.log(attrs(r));
console.log(attrs(new Request("http://a.test/")));
for (const ref of ["", "about:client", "http://b.test/", "/rel", "about:blank"]) {
  try {
    console.log(JSON.stringify(ref), new Request("http://a.test/", { referrer: ref }).referrer);
  } catch (e) {
    console.log(JSON.stringify(ref), e.message);
  }
}
console.log(attrs(new Request(r)));
console.log(attrs(new Request(r, { method: "POST" })));
console.log(attrs(r.clone()));
const h = new Headers({ b: "1", a: "2", c: "3" });
const seen = [];
for (const [k] of h) {
  seen.push(k);
  if (k === "a") h.delete("b");
  if (k === "b") h.append("z", "9");
}
console.log(seen.join());
const h2 = new Headers({ b: "1", a: "2" });
const keys = h2.keys();
console.log(keys.next().value);
h2.append("aa", "3");
console.log(keys.next().value, keys.next().value, keys.next().done);
const d = Object.getOwnPropertyDescriptor(Object.getPrototypeOf(keys), "next");
console.log(typeof d.value, d.writable, d.enumerable, d.configurable, String(keys));
const own = new Headers();
own[Symbol.iterator] = function* () { yield ["test", "yes"]; };
console.log(new Headers(own).get("test"));
