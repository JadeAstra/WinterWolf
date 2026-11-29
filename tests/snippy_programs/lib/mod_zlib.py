# zlib: the checksums, and data compressed and decompressed back (what compress gives is valid
# zlib data, not zlib's own bytes, so it is read back rather than printed).
import zlib

for data in [b"", b"Hello World", b"a" * 1000, bytes(range(256))]:
    print(zlib.crc32(data), zlib.adler32(data), hex(zlib.crc32(data, 12345)), zlib.adler32(data, 7))
print(zlib.crc32(b"World", zlib.crc32(b"Hello ")) == zlib.crc32(b"Hello World"))
text = b"the quick brown fox jumps over the lazy dog " * 50
for level in [-1, 0, 1, 6, 9]:
    packed = zlib.compress(text, level)
    print(level, zlib.decompress(packed) == text, packed[:2] == zlib.compress(b"x", level)[:2], len(packed) < len(text) or level == 0)
raw = zlib.compress(text, 6, -15)
print(zlib.decompress(raw, -15) == text)
gz = zlib.compress(text, 6, 31)
print(gz[:2], zlib.decompress(gz, 31) == text, zlib.decompress(gz, 47) == text)
# Data CPython's zlib made, read back.
print(zlib.decompress(b"x\x9c\xcbH\xcd\xc9\xc9W(\xcf/\xcaI\x01\x00\x1a\x0b\x04]"))
c = zlib.compressobj(9)
parts = c.compress(b"abc" * 100) + c.compress(b"xyz" * 100) + c.flush()
print(zlib.decompress(parts) == b"abc" * 100 + b"xyz" * 100)
d = zlib.decompressobj()
print(d.decompress(parts) == b"abc" * 100 + b"xyz" * 100, d.eof)
try:
    zlib.decompress(b"not zlib data")
except zlib.error as e:
    print("zlib.error", str(e).startswith("Error -3 while decompressing data"))
print(zlib.MAX_WBITS, zlib.Z_BEST_COMPRESSION, zlib.DEFLATED, issubclass(zlib.error, Exception))
