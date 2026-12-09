# Crypto

`import Crypto.*` gives a program hashes, message authentication, encryption, key agreement,
signatures, certificates and TLS. It is carried in `ww`, with nothing to install: the arithmetic is
C++ of ww's own, on the processor's AES and SHA instructions where it has them, and constant-time
where a secret is in it. Every declaration is described by the comment above it in `lib/Crypto`
(`ww lib` writes the files out).

## Hashes

```ww
import Crypto.*

println(Sha256.hash("hello".toBytes()).toHex())
// prints: 2cf24dba5fb0a30e26e83b2ac5b9e29e1b161e5c1fa7425e73043362938b9824

val h = Sha512()                        // or a piece at a time
for (part in ["hel", "lo"]) { h.update(part.toBytes()) }
println(h.digest().toHex().take(16))      // prints: 9b71d224bd62f378
println(Sha3.hash("hello".toBytes(), bits = 256).size)   // prints: 32
```

`Sha224`, `Sha256`, `Sha384`, `Sha512`, `Sha3`, `Shake` (as many bytes as wanted) and `Blake2b`.
`Md5` and `Sha1` are there for the formats that name them, and are broken: never for security.

## Messages nobody else can make: HMAC

```ww
import Crypto.*

val key = "a secret key".toBytes()
val tag = Hmac.mac(Sha256(), key, "the message".toBytes())
println(Hmac(Sha256(), key).update("the message".toBytes()).verify(tag))   // prints: true
println(Hmac(Sha256(), key).update("another".toBytes()).verify(tag))       // prints: false
```

`verify` compares in a time that does not say how much matched; `Secrets.equal` does so for any bytes.

## Keeping a message secret

An AEAD cipher encrypts, and makes any change to what it encrypted found. A nonce must never be used
twice with one key.

```ww
import Crypto.*

val key = SecureRandom.bytes(32)
val cipher = AesGcm(key)                // or ChaCha20Poly1305(key)
val nonce = SecureRandom.bytes(12)
val sealed = cipher.seal(nonce, "secret".toBytes())
println(cipher.open(nonce, sealed)!!.decodeToString())   // prints: secret
sealed[0] = (sealed[0].toInt() ^ 1).toByte()
println(cipher.open(nonce, sealed))                      // prints: null
```

## Passwords, and keys from secrets

```ww
import Crypto.*

val stored = Argon2id.encode("correct horse", iterations = 1, memory = 8192)   // what to keep
println(Argon2id.verify(stored, "correct horse"), Argon2id.verify(stored, "wrong"))   // prints: true false
```

The defaults (3 passes over 64 MB) are the ones to use; the example asks for less to be quick.
`Pbkdf2` is for what was stored with it, and `Hkdf` makes keys from a secret that is already random.

## Agreement and signatures

```ww
import Crypto.*

val mine = X25519PrivateKey.generate()
val theirs = X25519PrivateKey.generate()
println(Secrets.equal(mine.agree(theirs.publicKey), theirs.agree(mine.publicKey)))   // prints: true

val signer = Ed25519PrivateKey.generate()
val signature = signer.sign("a message".toBytes())
println(signer.publicKey.verify("a message".toBytes(), signature))   // prints: true
println(signer.publicKey.verify("changed".toBytes(), signature))     // prints: false
```

`P256PrivateKey` and `P384PrivateKey` (ECDH and ECDSA) and `RsaPrivateKey` (signatures) are the other
kinds. `PrivateKeys` and `PublicKeys` read and write any of them as PEM or DER, with a password or
without, and `Pkcs12` reads and writes `.p12` files.

### Post-quantum key exchange: ML-KEM

X25519 and the NIST curves could be broken by a large quantum computer, and traffic recorded now could
be read then. ML-KEM (FIPS 203) is believed safe against one. One side makes a key pair and gives out
its encapsulation key; the other encapsulates to it, getting a 32-byte shared secret and a ciphertext
to send back; the first decapsulates the ciphertext and has the same secret.

```ww
import Crypto.*

val (decapsulationKey, encapsulationKey) = MlKem768.generate()       // also MlKem512, MlKem1024
val (secret, ciphertext) = encapsulationKey.encapsulate()             // the other side
println(Secrets.equal(decapsulationKey.decapsulate(ciphertext), secret))   // prints: true
```

A key pair is kept smallest as its 64-byte `seed` (`MlKem768.fromSeed(seed)` makes it again);
`MlKem768.encapsulationKey(bytes)` and `.decapsulationKey(bytes)` read keys and check them as FIPS 203
asks. A ciphertext that was changed decapsulates to a secret no one else has, never an error, so the
handshake or message it protects fails further on. ML-KEM-768 is what TLS uses beside X25519;
ML-KEM-1024 is what the NSA's CNSA 2.0 asks for.

### Post-quantum signatures: ML-DSA

ML-DSA (FIPS 204) signs as Ed25519 and ECDSA do, and is believed safe against a quantum computer.
Its keys and signatures are large (ML-DSA-65: a 1,952-byte public key, 3,309-byte signatures), and
it is quick.

```ww
import Crypto.*

val key = MlDsa65.generate()                              // also MlDsa44, MlDsa87
val message = "hello".toBytes()
val signature = key.sign(message)
println(key.publicKey.verify(message, signature))         // prints: true
```

Each signature is new unless `sign(message, deterministic = true)`; a `context` of up to 255 bytes
binds a signature to its use, and verify must be given the same one. A key is kept smallest as its
32-byte `seed` (`MlDsa65.fromSeed(seed)`), which is how `PrivateKeys` writes it as PKCS#8 (RFC 9881;
the expanded key, and both together, are read too, and checked). `Certificate.make` makes and checks
certificates with ML-DSA keys, and TLS 1.3 signs with them (not TLS 1.2, which has no ML-DSA): for
private PKI now, as no public CA issues them yet. ML-DSA-87 is what CNSA 2.0 asks for.

A key need not see the message it signs. `publicKey.messageRepresentative(message, context)` gives
FIPS 204's μ, the 64 bytes a signature is made from; `privateKey.signMu(mu)` signs them and
`publicKey.verifyMu(mu, signature)` checks them, the same signatures `sign` and `verify` give. So a
program sends a signing server 64 bytes rather than the document, and a message too large to hold is
hashed as it comes, `publicKey.messageHasher(context)` taking it in pieces. `signMu` signs whatever
64 bytes it is given, without knowing what they stand for: whoever may call it is trusted as far as
the key. A program that has the message calls `sign`.

```ww
val mu = key.publicKey.messageRepresentative(message)        // where the message is
val signature = key.signMu(mu)                               // where the key is
println(key.publicKey.verify(message, signature))            // prints: true
```

## Certificates and TLS

A `Certificate` is read from PEM or DER, or made with `Certificate.make`: a program can be its own
CA, with a root, CAs under it, and leaves for its servers and clients. A `TrustStore` says which are
trusted: the system's roots, or those given. `TlsSocket` is a TLS connection (1.2 and 1.3), both
ends: `TlsSocket.connect` checks the server's certificate, and `TlsSocket.server` answers with an
identity of its own. For HTTP over it, see [Web](web.md), which does this by itself.

```
import Crypto.*

val rootKey = P256PrivateKey.generate()
val root = Certificate.make(rootKey, "CN=Example Root, O=Example", isCa = true, validFor = 3650.days)
val serverKey = P256PrivateKey.generate()
val server = Certificate.make(serverKey, "CN=mail.example.test", names = ["mail.example.test", "192.0.2.7"],
                              issuer = root, issuerKey = rootKey)
println(TrustStore([root]).verify([server], "mail.example.test").size)   // prints: 2
```

A leaf is for TLS servers and clients both unless `extendedKeyUsage` says otherwise, so the same CA
can give the program's clients their certificates (`TlsServerOptions(clientTrust = TrustStore([root]))`
takes them). `DistinguishedName.parse` reads a name as RFC 4514 writes it; `Certificate.selfSigned`
is the short way to a certificate two programs pin (`TrustStore.pinned`).

`TrustStore.none` checks nothing: the connection is encrypted, and no one is known to be who they say.
It is for where no one can be (mail servers delivering to each other, opportunistic TLS), never a
default; the program can still look at `peerCertificates` itself.

TLS 1.3 here is post-quantum by default: a client offers X25519MLKEM768 (ML-KEM-768 and X25519
together, so the secret stands while either holds, as Chrome, Firefox and OpenSSL 3.5 do) with an
x25519 share beside it, and a server chooses a post-quantum group wherever the client takes one;
`TlsSocket.group` says which was used. A peer without one still connects classically. Options'
`groups` change that: `TlsGroups.postQuantum` requires post-quantum (TLS 1.3 only, as TLS 1.2 has
no post-quantum exchange), and `TlsGroups.cnsa2` is CNSA 2.0's ML-KEM-1024 alone, with
TLS_AES_256_GCM_SHA384. Requiring them suits a program's own peers; most servers on the internet
have only X25519MLKEM768, and many none.

```
val required = TlsClientOptions(groups = TlsGroups.postQuantum)   // a classical server is refused
```

The cipher suites are modern only by default: TLS 1.3's, and TLS 1.2's with ECDHE and AES-GCM or
ChaCha20-Poly1305. Options' `legacySuites = true` adds TLS 1.2's older ones, ECDHE with AES-CBC and
an HMAC (SHA-1, SHA-256 or SHA-384), after every other, so they are used only where the peer has
nothing newer: mail servers configured long ago, which would otherwise send in the clear. Their
records are checked in a time that does not depend on their padding (against Lucky 13). They are
for opportunistic mail alone, never HTTPS, and need TLS 1.2 allowed. With them on, a TLS 1.2 peer
without the extended master secret (RFC 7627; OpenSSL before 1.1.0) is taken too, where it is
refused otherwise; `TlsSocket.extendedMasterSecret` is then false, worth a line in a log.

```
val forMail = TlsClientOptions(trust = TrustStore.none, legacySuites = true)
```

## JSON Web Signatures and certificate requests

`Jws.sign(key, header, payload)` signs as JWS's flattened JSON (RFC 7515) with ES256, ES384, RS256 or
EdDSA, as ACME and many web APIs ask; `Jws.read` reads one back and `verify(key)` checks it. `Jwk.of`
writes a public key as a JSON Web Key and `Jwk.read` reads one; `Jwk.thumbprint` is RFC 7638's.
`CertificateRequest.make(key, names)` is the PKCS #10 request a CA signs (ACME's finalize takes its
`der`); `CertificateRequest(der)` reads one, its `names` and `isSigned`. `Certificate.make` takes
`extensions` of the program's own beside those it writes itself, as TLS-ALPN-01's acmeIdentifier.

```
val key = P256PrivateKey.generate()
val signed = Jws.sign(key, {"nonce": "abc"}, "{\"hello\":1}")
println(Jws.read(signed).verify(key.publicKey))                              // prints: true
println(CertificateRequest.make(key, ["mail.example.com"]).subject)          // prints: CN=mail.example.com
```
