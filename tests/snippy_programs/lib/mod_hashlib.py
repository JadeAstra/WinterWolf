# hashlib: every algorithm Snippy has on several inputs, taken in at once and in pieces, copies,
# digest() leaving the hash as it was, the SHAKEs' lengths, new() by name, file_digest,
# pbkdf2_hmac, bytes-like inputs, and the errors in CPython's words.
import hashlib
import io

names = ["md5", "sha1", "sha224", "sha256", "sha384", "sha512", "sha3_224", "sha3_256", "sha3_384", "sha3_512"]
inputs = [b"", b"abc", b"The quick brown fox jumps over the lazy dog", bytes(range(256)) * 9, b"a" * 55, b"a" * 56, b"a" * 64]
for name in names:
    ctor = getattr(hashlib, name)
    print(name, [ctor(data).hexdigest()[:12] for data in inputs])
    h = ctor()
    for i in range(0, 2304, 100):
        h.update(inputs[3][i:i + 100])
    print("  in pieces:", h.hexdigest() == ctor(inputs[3]).hexdigest(), h.digest_size, h.block_size, h.name)
for name in ["shake_128", "shake_256"]:
    s = getattr(hashlib, name)(b"abc")
    print(name, s.hexdigest(10), s.digest(3), len(s.hexdigest(100)), s.hexdigest(0), s.digest_size, s.block_size)

# digest() leaves the hash as it was; copy() goes on apart.
x = hashlib.sha256(b"ab")
y = x.copy()
x.update(b"c")
print(x.hexdigest() == hashlib.sha256(b"abc").hexdigest(), y.hexdigest() == hashlib.sha256(b"ab").hexdigest(),
      x.digest() == x.digest(), x.hexdigest() == x.digest().hex())

# new() by name, in any case and OpenSSL's spellings; data and string.
for name in ["md5", "SHA1", "Sha256", "sha-256", "SHA-512", "sha3-256", "SHA3-384", "shake128", "SHAKE256"]:
    print(name, hashlib.new(name, b"abc").name)
print(hashlib.new("sha256", data=b"abc").hexdigest()[:8], hashlib.sha256(string=b"abc").hexdigest()[:8],
      hashlib.md5(data=b"abc", usedforsecurity=False).hexdigest()[:8])

# Bytes-like inputs.
print(hashlib.md5(bytearray(b"abc")).hexdigest(), hashlib.md5(memoryview(b"abc")).hexdigest())

# file_digest, by name and by constructor.
print(hashlib.file_digest(io.BytesIO(b"abc" * 100000), "sha256").hexdigest()[:16],
      hashlib.file_digest(io.BytesIO(b""), hashlib.md5).hexdigest())

# pbkdf2_hmac.
print(hashlib.pbkdf2_hmac("sha256", b"password", b"salt", 1).hex())
print(hashlib.pbkdf2_hmac("sha1", b"password", b"salt", 2, dklen=20).hex())
print(hashlib.pbkdf2_hmac("sha512", b"pw", b"salt", 1000, 10).hex())

print(sorted(hashlib.algorithms_guaranteed & set(names)), type(hashlib.md5()).__name__, type(hashlib.shake_128()).__name__)
print(type(hashlib.md5()).__module__, repr(hashlib.md5())[:24], repr(hashlib.shake_256())[:31])

# Errors.
def t(f):
    try:
        print(repr(f()))
    except Exception as e:
        print(type(e).__name__ + ":", e)
t(lambda: hashlib.md5("abc"))
t(lambda: hashlib.sha1().update("x"))
t(lambda: hashlib.sha1().update(1))
t(lambda: hashlib.new("nope"))
t(lambda: hashlib.new())
t(lambda: hashlib.new("SHA3_384"))
t(lambda: hashlib.shake_128().digest())
t(lambda: hashlib.shake_128().hexdigest())
t(lambda: hashlib.sha256(b"a", data=b"b"))
t(lambda: hashlib.sha256().digest(1))
t(lambda: hashlib.pbkdf2_hmac("sha256", b"pw", b"salt", 0))
t(lambda: hashlib.pbkdf2_hmac("sha256", b"pw", b"salt", 1, dklen=0))
t(lambda: hashlib.pbkdf2_hmac("sha256", "pw", b"salt", 1))
