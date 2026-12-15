# Web

`import Web.*` gives a program an HTTP/1.1 client and server, WebSockets, URLs and cookies, over TCP
or TLS ([Crypto](crypto.md)). Every declaration is described by the comment above it in `lib/Web`.

## A server and a client

```ww
import Web.*

val router = HttpRouter()
  .get("/hello/{name}") { request -> HttpResponse.text("hello ${request.pathParameter("name")}") }
  .post("/items") { request -> HttpResponse.json({"got": request.json()}, 201) }
val server = HttpServer(0, router).start()      // 0: any free port
val base = "http://127.0.0.1:${server.port}"

val client = HttpClient()
println(client.get("$base/hello/wolf").text)      // prints: hello wolf
val made = client.post("$base/items", HttpBody.json({"name": "wolf"}))
println(made.status, made.text)                   // prints: 201 {"got": {"name": "wolf"}}
println(client.get("$base/none").status)          // prints: 404
client.close()
server.stop()
```

A response of 4xx or 5xx is a response like any other; what goes wrong on the way (a host not found, a
timeout) is an `IOException`. The client keeps connections for use again, follows redirects, decodes
gzip, and keeps cookies where it is given a `CookieJar`. `download` writes a large body to a file as it
comes. A redirect from `https://` to `http://` is not followed (an `HttpException`), as what was asked
for encrypted would go in the clear; `HttpClient(allowInsecureRedirects = true)` follows it.

## What a server does

A `HttpRouter` takes `get`, `post`, `put`, `delete` and `patch` (or `route`, for any method); `{name}` in
a pattern takes one segment of the path. `files("/static", FilePath("static"))` serves a folder, and
nothing outside it. A handler runs on a thread of the server's pool; what it throws becomes a 500, or
an `HttpException`'s own status. Bodies are `text`, `html`, `json`, `bytes`, `redirect`, or `stream`,
written as it is made. With `tls = TlsServerOptions(identity)` it is an HTTPS server; with
`tls = { current }`, a function, the options are asked for at each new connection, so a certificate
renewed is taken without a restart.

So that a few slow clients cannot hold every thread, a request has `requestTimeout` (30 seconds unless
given) from its first byte to the end of its body (a new connection's from its accepting, its TLS
handshake within it), and a response `responseTimeout` (60 seconds; each chunk of a `stream`) for a
client that will not read it; past one the connection is closed. Null turns one off. Between requests
on a kept connection only `idleTimeout` counts. `maxConnectionsPerAddress` caps the connections open
from one address, closing one more at once; it is off unless given, as clients behind one proxy share
an address, so a server facing the internet sets it:

```ww
val server = HttpServer(443, router, tls = { current }, maxConnectionsPerAddress = 8).start()
```

## WebSockets

```ww
import Web.*

val router = HttpRouter().webSocket("/echo") { socket, request ->
  for (message in socket) { socket.send("echo: ${message.text}") }
}
val server = HttpServer(0, router).start()
val socket = WebSocket.connect("ws://127.0.0.1:${server.port}/echo")
socket.send("hello")
println(socket.receive()!!.text)          // prints: echo: hello
socket.close()
server.stop()
```

## Certificates from Let's Encrypt (ACME)

`AcmeClient` gets certificates from Let's Encrypt, or any CA that speaks ACME (RFC 8555): an account
made (or found again) by its key, an order for the names, each name proved, a request for a new key,
and the chain, given as a `TlsIdentity` for `TlsServerOptions`. A name is proved by
`AcmeChallenge.http(router)` (HTTP-01: a route answered on port 80), `AcmeChallenge.tlsAlpn()`
(TLS-ALPN-01: a certificate shown on port 443 to the CA alone, beside the server's own) or
`AcmeChallenge.dns { name, value -> ... }` (DNS-01: a TXT record the program publishes, the only way to
a wildcard). The key is P-256 unless given (RSA by choice); `profile` names one of `acme.profiles()`.
What the CA refuses, a rate limit among them, is an `AcmeException` with its words and `retryAfter`;
a nonce it refuses is tried again by itself.

```ww
import Web.*
import Crypto.*

val acme = AcmeClient(AcmeClient.letsEncrypt, accountKey, contact = ["mailto:admin@example.com"], agreeToTerms = true)
val router = HttpRouter()
HttpServer(80, router).start()
val identity = acme.certificate(["example.com", "www.example.com"], AcmeChallenge.http(router))
HttpServer(443, app, tls = TlsServerOptions(identity)).start()
```

`AcmeRenewal` keeps one renewed: when the CA suggests (ARI, RFC 9773), else at two thirds of its life,
naming the certificate it replaces. Each is saved in a folder (the key owner-only), read again at the
next start, and given to the program, which a server asking for its options at each connection takes
at once, connections already open kept:

```ww
var current = TlsServerOptions(placeholder)
val alpn = AcmeChallenge.tlsAlpn()
HttpServer(443, app, tls = alpn.serving { current }).start()
AcmeRenewal(acme, ["example.com"], alpn, FilePath("certs")) { id -> current = TlsServerOptions(id) }.start()
```

Try a program against `AcmeClient.letsEncryptStaging` first: its certificates are trusted by nothing,
and its limits are far higher.

## Page templates

A file `Name.ww.html` is HTML read as WinterWolf code: the function `Name`, giving `Html`. `${expr}`
puts a value in, escaped for where it lands (between tags, or in a quoted attribute); null puts in
nothing, and an `Html` value goes in as it is. `@param`, `@import`, `@if`, `@for`, `@while` and
`@{ ... }` are WinterWolf's own; `@* ... *@` is a comment, `@@` an @.

```
@* pages/Users.ww.html *@
@param title : string
@param users : List<string>
<h1>${title}</h1>
@if (users.isEmpty()) {
  <p>No users yet.</p>
} else {
  <ul>
  @for (u in users) {
    <li class="user">${u}</li>
  }
  </ul>
}
```

```ww
import Web.*
import pages.*          // the folder's templates, with its .ww files
val page = Users("Users", ["Ann", "Bob"])
HttpResponse.html(page.text)
```

Each value is escaped for where it lands, as the template is compiled:

| Where | How |
|---|---|
| between tags, in a quoted attribute | `& < > " '` as entities |
| the start of a URL attribute (`href`, `src`, `action`...) | only http, https, mailto or a relative URL; any other scheme becomes `#unsafe` |
| further in a URL (`href="/users/${id}"`) | percent-encoded |
| inside `<script>`, in an `on...` attribute | as JSON, always one value, nothing in it able to end the script |
| inside `<style>`, in a `style` attribute | a number, or a CSS string with everything but letters and digits escaped |

A value in a tag outside quotes (`<div ${x}>`, `<a href=${x}>`), in an HTML comment, and a closing
tag with nothing open to close are compile errors.

A wrong name or type is a compile error at the template's own line and column. A template is
compiled into the program, so a built program needs none beside it. (Components and live
components follow; plans/templates-plan.html.)

## URLs

```ww
import Web.*

val url = Url.parse("https://example.com/search?q=wolf%20pack#top")
println(url.host, url.queryParameter("q"), url.effectivePort)   // prints: example.com wolf pack 443
println(url.resolve("../about"))                                // prints: https://example.com/about
println(UrlEncoding.encode("a b/c"))                            // prints: a%20b%2Fc
```

A host name written in another script is made into what DNS carries by `Idna` (UTS #46, Unicode
17.0): each character mapped by Unicode's IDNA table (case folded, compatibility forms made plain,
some dropped, some refused), the name put in NFC, each label checked (no mark first, joiners only
where they may stand, right-to-left labels by the bidi rule) and written as `xn--` and its Punycode
where it is not ASCII. Null where the name is refused. The options are UTS #46's flags; the
defaults are the URL Standard's. (`Url.parse` still takes only ASCII host names: give it what
`Idna.toAscii` makes.)

```ww
import Web.*

println(Idna.toAscii("Bücher.example"), Idna.toAscii("ＡＢＣ。com"))   // prints: xn--bcher-kva.example abc.com
println(Idna.toUnicode("xn--bcher-kva.example"))                    // prints: bücher.example
println(Idna.toAscii("a\u{200D}b.com"))                              // prints: null
println(Idna.toAscii("faß.de"), Idna.toAscii("faß.de", transitional = true))   // prints: xn--fa-hia.de fass.de
```
