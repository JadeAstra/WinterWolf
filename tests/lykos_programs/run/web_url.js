// URL and URLSearchParams, the URL Standard's (J4).
const show = (label, f) => { try { console.log(label, f()); } catch (e) { console.log(label, "threw", e.constructor.name, e.message, e.code ?? ""); } };
const parts = u => [u.href, u.origin, u.protocol, u.username, u.password, u.host, u.hostname, u.port, u.pathname, u.search, u.hash];
for (const [s, b] of [
  ["https://user:pa ss@EXAMPLE.com:443/a/./b/../c?q=1 2#f g"],
  ["HTTP://example.com:8080"],
  ["../x?y#z", "http://h/a/b/c"],
  ["//other/p", "https://h/"],
  ["file:///C:/dir/../f.txt"],
  ["file://host/share/f"],
  ["mailto:Someone@Example.com"],
  ["javascript:alert(1)"],
  ["http://[::1]:80/"],
  ["http://[2001:db8::0:1]/"],
  ["http://192.168.0.257/"],
  ["http://0x7f.1/"],
  ["http://münchen.de/ä?ö#ü"],
  ["http://EXAMPLE.com/%7e?%7e"],
  ["  http://h/\t\na b  "],
  ["http:\\h\p"],
  ["data:text/plain,hi there"],
  ["blob:https://a.b/uuid"],
  ["ws://h:80/"],
  ["non-special://h:1/p"],
  ["sc:/a/b"],
  ["http://h/?a=b&c"],
  ["http://a b/"],
  ["nope"],
  ["http://h:99999/"],
  ["http://[::1/"],
  ["http://xn--mnchen-3ya.de/"],
  ["http://h/p", "not a base"],
]) show(JSON.stringify([s, b]), () => parts(b === undefined ? new URL(s) : new URL(s, b)));
show("canParse", () => [URL.canParse("x"), URL.canParse("x:"), URL.canParse("/a", "http://h"), URL.parse("bad"), String(URL.parse("http://H"))]);
show("set", () => { const u = new URL("http://h/p?q#f"); u.protocol = "https"; u.host = "x.org:81"; u.pathname = "a b"; u.search = "?k=v w"; u.hash = "h"; u.port = "443"; u.username = "u@"; u.password = "p:"; return u.href; });
show("set port bad", () => { const u = new URL("http://h/"); u.port = "12ab"; u.protocol = "foo"; u.hostname = "a/b"; return u.href; });
show("json", () => [JSON.stringify(new URL("http://h")), new URL("http://h").toJSON(), Object.prototype.toString.call(new URL("http://h"))]);
show("sp", () => { const p = new URLSearchParams("?a=1&b=x+y&a=%20&c"); p.append("d", "é &="); p.set("b", "z"); p.delete("c"); return [p.toString(), p.get("a"), p.getAll("a"), p.has("a", "1"), p.size, [...p], p.get("nope")]; });
show("sp init", () => [String(new URLSearchParams({ x: 1, y: "two" })), String(new URLSearchParams([["k", "v"], ["k", "w"]])), String(new URLSearchParams(new Map([["m", "n"]])))]);
show("sp sort", () => { const p = new URLSearchParams("z=1&a=2&b=3&a=1"); p.sort(); return p.toString(); });
show("sp bad", () => new URLSearchParams([["a"]]));
show("sp linked", () => { const u = new URL("http://h/?a=1"); u.searchParams.append("b", "2 3"); const s1 = u.href; u.search = "c=4"; return [s1, u.searchParams.get("c"), u.searchParams === u.searchParams]; });
show("sp str", () => [Object.prototype.toString.call(new URLSearchParams()), Object.prototype.toString.call(new URLSearchParams().entries())]);
show("sp foreach", () => { const out = []; new URLSearchParams("a=1&b=2").forEach((v, k, o) => out.push(k + v)); return out; });
console.log(new URL("https://a.b/p?x=1#h"));
console.log(new URLSearchParams("a=1&b=2"), new URLSearchParams());
console.log({ nested: new URL("http://h/") });
for (const [s, b] of [["http://h/a^b|c{d}e`f"], ["http://h/?a'b\"c<d>"], ["foo://h/?a'b"], ["data:x ?q"], ["http://h/%2e%2E/x/./%2e"], ["file:///C|/x"], ["file:c:/x", "file:///d:/y"], ["http://1.2.3.4.5/"], ["http://[1:2:3:4:5:6:1.2.3.4]/"], ["http://ü.com"], ["http://xn--ls8h.la/"], ["http://example.com./"], ["http://a.b%2Ec/"], ["http://%41.com/"], ["http://h:65535/"], ["http://h:0080/"], ["?q", "http://h/p"], ["#f", "http://h/p?q"], ["", "http://h/p?q#f"]]) {
  show(JSON.stringify([s, b]), () => new URL(s, b).href);
}
show("descriptors", () => [Object.keys(URL.prototype), Object.getOwnPropertyDescriptor(URL.prototype, "href").enumerable, URL.length, URLSearchParams.length]);
// Hosts made ASCII by UTS #46 (IdnaMappingTable, NFC, joiners, bidi, Punycode). (Node 26 takes
// xn--a.com and xn--ab-.com, which UTS #46 refuses: Lykos refuses them, as the URL Standard does.)
for (const s of ["http://Faß.DE/", "http://ＡＢＣ。com/", "http://a­b.com/", "http://ﬁ.com/", "http://①.com/", "http://a‍b.com/", "http://क्‍.com/", "http://ب‌ب.com/", "http://a‌b.com/", "http://xn--bcher-KVA.example/", "http://אב.com/", "http://א1.com/", "http://1א.com/", "http://a.א.com/", "http://́a.com/", "http://ä.com/", "http://ab--c.com/", "http://-a-.com/", "http://\u{1F600}.com/", "http://a⒈.com/", "http://�.com/", "http://\u0080.com/"]) {
  show(JSON.stringify(s), () => new URL(s).host);
}
