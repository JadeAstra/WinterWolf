// MD5 (RFC 1321) and SHA-1 (FIPS 180-4): hashes long broken for security (collisions are made
// at will), kept for what still names them: checksums, old file formats, Python's hashlib (the
// Snippy plan, part 5.5). Written from the two specifications, in plain C++: no machine's
// instructions asked for, the same on every processor.

#include "crypto.h"

#include <cstring>

namespace ww {
namespace crypto {

namespace {

inline uint32_t rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
inline uint32_t load32le(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
inline void store32le(uint8_t* p, uint32_t v) { p[0] = uint8_t(v); p[1] = uint8_t(v >> 8); p[2] = uint8_t(v >> 16); p[3] = uint8_t(v >> 24); }

// The bytes not yet a whole block of 64, and the count of all taken in; the padding as both
// hashes have it (0x80, zeros, the length in bits in the last 8 bytes: little-endian for MD5,
// big-endian for SHA-1).
struct Blocks {
    uint8_t buffer[64];
    size_t held = 0;
    uint64_t total = 0;

    template <typename Compress>
    void take(const uint8_t* data, size_t size, Compress compress) {
        total += size;
        while (size > 0) {
            if (held == 0 && size >= 64) {
                compress(data);
                data += 64;
                size -= 64;
                continue;
            }
            const size_t now = size < 64 - held ? size : 64 - held;
            std::memcpy(buffer + held, data, now);
            held += now;
            data += now;
            size -= now;
            if (held == 64) {
                compress(buffer);
                held = 0;
            }
        }
    }
    template <typename Compress>
    void pad(bool bigEndian, Compress compress) {
        const uint64_t bits = total * 8;
        buffer[held++] = 0x80;
        if (held > 56) {
            std::memset(buffer + held, 0, 64 - held);
            compress(buffer);
            held = 0;
        }
        std::memset(buffer + held, 0, 56 - held);
        for (int i = 0; i < 8; i++) buffer[56 + i] = uint8_t(bigEndian ? bits >> (56 - 8 * i) : bits >> (8 * i));
        compress(buffer);
        held = 0;
    }
};

// MD5's per-round shifts and its constants (the integer part of 2^32 times abs(sin(i)), i from 1).
const int md5Shift[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20, 5, 9,  14, 20,
                          4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21, 6, 10, 15, 21};
const uint32_t md5K[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1,
    0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453,
    0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8, 0x676f02d9, 0x8d2a4c8a, 0xfffa3942,
    0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05,
    0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d,
    0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1, 0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};

void md5Block(uint32_t s[4], const uint8_t* p) {
    uint32_t m[16];
    for (int i = 0; i < 16; i++) m[i] = load32le(p + 4 * i);
    uint32_t a = s[0], b = s[1], c = s[2], d = s[3];
    for (int i = 0; i < 64; i++) {
        uint32_t f;
        int g;
        if (i < 16) {
            f = (b & c) | (~b & d);
            g = i;
        } else if (i < 32) {
            f = (d & b) | (~d & c);
            g = (5 * i + 1) % 16;
        } else if (i < 48) {
            f = b ^ c ^ d;
            g = (3 * i + 5) % 16;
        } else {
            f = c ^ (b | ~d);
            g = (7 * i) % 16;
        }
        const uint32_t t = d;
        d = c;
        c = b;
        b = b + rotl(a + f + md5K[i] + m[g], md5Shift[i]);
        a = t;
    }
    s[0] += a;
    s[1] += b;
    s[2] += c;
    s[3] += d;
    wipe(m, sizeof(m));
}

void sha1Block(uint32_t s[5], const uint8_t* p) {
    uint32_t w[80];
    for (int i = 0; i < 16; i++) w[i] = load32be(p + 4 * i);
    for (int i = 16; i < 80; i++) w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = s[0], b = s[1], c = s[2], d = s[3], e = s[4];
    for (int i = 0; i < 80; i++) {
        uint32_t f, k;
        if (i < 20) {
            f = (b & c) | (~b & d);
            k = 0x5a827999;
        } else if (i < 40) {
            f = b ^ c ^ d;
            k = 0x6ed9eba1;
        } else if (i < 60) {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8f1bbcdc;
        } else {
            f = b ^ c ^ d;
            k = 0xca62c1d6;
        }
        const uint32_t t = rotl(a, 5) + f + e + k + w[i];
        e = d;
        d = c;
        c = rotl(b, 30);
        b = a;
        a = t;
    }
    s[0] += a;
    s[1] += b;
    s[2] += c;
    s[3] += d;
    s[4] += e;
    wipe(w, sizeof(w));
}

class Md5 final : public Hash {
public:
    Md5() { reset(); }
    ~Md5() override {
        wipe(state_, sizeof(state_));
        wipe(&in_, sizeof(in_));
    }
    void update(const uint8_t* data, size_t size) override {
        in_.take(data, size, [this](const uint8_t* p) { md5Block(state_, p); });
    }
    void finish(uint8_t* out) override {
        in_.pad(false, [this](const uint8_t* p) { md5Block(state_, p); });
        for (int i = 0; i < 4; i++) store32le(out + 4 * i, state_[i]);
        reset();
    }
    void reset() override {
        state_[0] = 0x67452301;
        state_[1] = 0xefcdab89;
        state_[2] = 0x98badcfe;
        state_[3] = 0x10325476;
        in_.held = 0;
        in_.total = 0;
    }
    std::unique_ptr<Hash> clone() const override { return std::make_unique<Md5>(*this); }
    size_t size() const override { return 16; }
    size_t blockSize() const override { return 64; }
    HashKind kind() const override { return HashKind::Md5; }

private:
    uint32_t state_[4];
    Blocks in_;
};

class Sha1 final : public Hash {
public:
    Sha1() { reset(); }
    ~Sha1() override {
        wipe(state_, sizeof(state_));
        wipe(&in_, sizeof(in_));
    }
    void update(const uint8_t* data, size_t size) override {
        in_.take(data, size, [this](const uint8_t* p) { sha1Block(state_, p); });
    }
    void finish(uint8_t* out) override {
        in_.pad(true, [this](const uint8_t* p) { sha1Block(state_, p); });
        for (int i = 0; i < 5; i++) store32be(out + 4 * i, state_[i]);
        reset();
    }
    void reset() override {
        state_[0] = 0x67452301;
        state_[1] = 0xefcdab89;
        state_[2] = 0x98badcfe;
        state_[3] = 0x10325476;
        state_[4] = 0xc3d2e1f0;
        in_.held = 0;
        in_.total = 0;
    }
    std::unique_ptr<Hash> clone() const override { return std::make_unique<Sha1>(*this); }
    size_t size() const override { return 20; }
    size_t blockSize() const override { return 64; }
    HashKind kind() const override { return HashKind::Sha1; }

private:
    uint32_t state_[5];
    Blocks in_;
};

}  // namespace

std::unique_ptr<Hash> newLegacyHash(HashKind kind) {
    if (kind == HashKind::Md5) return std::make_unique<Md5>();
    if (kind == HashKind::Sha1) return std::make_unique<Sha1>();
    return nullptr;
}

void sha1Compress(uint32_t state[5], const uint8_t* data, size_t blocks) {
    for (; blocks > 0; blocks--, data += 64) sha1Block(state, data);
}

}  // namespace crypto
}  // namespace ww
