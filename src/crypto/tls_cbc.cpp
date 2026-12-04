// TLS 1.2's CBC records (RFC 5246 6.2.3.2; the projects' needs plan, part 9): MAC, then encrypt.
//
// A record is opened by decrypting it, reading the padding's length from its last byte, taking the
// padding and the MAC off and checking the MAC over what is left. Done plainly, each step's time
// follows the padding: a padding check that stops at the first wrong byte, and above all an HMAC
// over a plaintext whose length the padding sets, one compression more or less. Lucky 13
// (AlFardan and Paterson, 2013) read plaintexts back from those differences. Here every step takes
// a time set by the record's size alone, as BoringSSL's and s2n's do:
//
//   - the padding is checked over the last 256 bytes (or the whole record), each byte under a mask
//     that says whether it is padding;
//   - the inner hash of the HMAC is run over every block the plaintext could end in, the padding
//     of the hash (0x80, zeros, the length) made under masks, and the state kept from the block it
//     really ends in, chosen by mask;
//   - the MAC is read out of the record from where the padding says it is through masks over the
//     place it could be, then turned into order by rotations chosen by mask;
//   - a bad padding goes on as if the padding were one byte, through the same work, and fails at
//     the same last comparison as a bad MAC.
//
// The only branches and memory reads that differ are on the record's size, which the peer and
// anyone watching already know.

#include "crypto.h"

namespace ww {
namespace crypto {

namespace {

// Masks: all ones or all zeros, made by arithmetic; the barrier keeps the compiler from turning a
// mask back into a branch.
inline uint64_t barrier(uint64_t x) {
#if defined(__GNUC__) || defined(__clang__)
    __asm__("" : "+r"(x));
#endif
    return x;
}
inline uint64_t msbMask(uint64_t x) { return barrier(0 - (x >> 63)); }
inline uint64_t ltMask(uint64_t a, uint64_t b) { return msbMask(a ^ ((a ^ b) | ((a - b) ^ b))); }
inline uint64_t eqMask(uint64_t a, uint64_t b) {
    const uint64_t x = a ^ b;
    return msbMask(~x & (x - 1));
}
inline uint64_t pick(uint64_t mask, uint64_t a, uint64_t b) { return (mask & a) | (~mask & b); }

inline void storeWord(uint8_t* p, uint32_t v) { store32be(p, v); }
inline void storeWord(uint8_t* p, uint64_t v) { store64be(p, v); }

// HMAC over one of the three hashes, by its compression function: W the state's word, Block the
// bytes it takes at a time, LengthBytes the length field's size, Digest the MAC's size.
template <typename W, size_t Block, size_t LengthBytes, size_t Digest, void (*Compress)(W*, const uint8_t*, size_t)>
struct Engine {
    static constexpr size_t Words = 8;  // SHA-1 uses the first five

    // The states after the key's inner and outer blocks (K xor ipad, K xor opad).
    static void keyStates(const W* start, const uint8_t* key, size_t keySize, W* inner, W* outer) {
        uint8_t pad[Block];
        for (size_t i = 0; i < Block; i++) pad[i] = uint8_t((i < keySize ? key[i] : 0) ^ 0x36);
        std::memcpy(inner, start, sizeof(W) * Words);
        Compress(inner, pad, 1);
        for (size_t i = 0; i < Block; i++) pad[i] ^= 0x36 ^ 0x5c;
        std::memcpy(outer, start, sizeof(W) * Words);
        Compress(outer, pad, 1);
        wipe(pad, sizeof(pad));
    }

    static void digestOf(const W* state, uint8_t* out) {
        uint8_t all[Words * sizeof(W)];
        for (size_t i = 0; i < Words; i++) storeWord(all + i * sizeof(W), state[i]);
        std::memcpy(out, all, Digest);
        wipe(all, sizeof(all));
    }

    // The HMAC of a message of `m` bytes: `prefix` (13: the sequence number, type, version and
    // length) and then `data`. `m` may be secret, between `mMin` and `mMax`, which are not: the
    // time is set by those two alone. `data` has mMax - 13 bytes to read.
    static void mac(const W* inner, const W* outer, const uint8_t prefix[13], const uint8_t* data, uint64_t m, size_t mMin, size_t mMax, uint8_t* out) {
        W state[Words];
        std::memcpy(state, inner, sizeof(state));
        // The blocks wholly before mMin are the plaintext's for certain: hashed as they are.
        const size_t publicBlocks = mMin / Block;
        uint8_t block[Block];
        if (publicBlocks > 0) {
            std::memcpy(block, prefix, 13);
            std::memcpy(block + 13, data, Block - 13);
            Compress(state, block, 1);
            Compress(state, data + Block - 13, publicBlocks - 1);
        }
        // The rest: every block the message could end in, its padding made under masks, and the
        // state of the block it ends in kept. The key's block before the message counts in the
        // length, and leaves the message's blocks where they would be without it.
        const uint64_t last = (m + LengthBytes) / Block;
        const size_t lastMost = (mMax + LengthBytes) / Block;
        const uint64_t bits = (uint64_t(Block) + m) * 8;
        W kept[Words] = {};
        for (size_t i = publicBlocks; i <= lastMost; i++) {
            const uint64_t isLast = eqMask(i, last);
            for (size_t j = 0; j < Block; j++) {
                const size_t t = i * Block + j;
                uint64_t b = t < 13 ? prefix[t] : t < mMax ? data[t - 13] : 0;
                b &= ltMask(t, m);
                b |= 0x80 & eqMask(t, m);
                if (j >= Block - LengthBytes) {
                    const size_t k = Block - 1 - j;  // the length's byte k from its end
                    b = pick(isLast, k < 8 ? (bits >> (8 * k)) & 0xFF : 0, b);
                }
                block[j] = uint8_t(b);
            }
            Compress(state, block, 1);
            for (size_t w = 0; w < Words; w++) kept[w] = W(pick(isLast, state[w], kept[w]));
        }
        // The outer hash, over the inner digest: one block, nothing secret in its shape.
        uint8_t innerDigest[Digest];
        digestOf(kept, innerDigest);
        std::memset(block, 0, Block);
        std::memcpy(block, innerDigest, Digest);
        block[Digest] = 0x80;
        const uint64_t outerBits = (uint64_t(Block) + Digest) * 8;
        for (size_t k = 0; k < 8; k++) block[Block - 1 - k] = uint8_t(outerBits >> (8 * k));
        std::memcpy(state, outer, sizeof(state));
        Compress(state, block, 1);
        digestOf(state, out);
        wipe(state, sizeof(state));
        wipe(kept, sizeof(kept));
        wipe(block, sizeof(block));
        wipe(innerDigest, sizeof(innerDigest));
    }
};

using Sha1Mac = Engine<uint32_t, 64, 8, 20, sha1Compress>;
using Sha256Mac = Engine<uint32_t, 64, 8, 32, sha256Compress>;
using Sha384Mac = Engine<uint64_t, 128, 16, 48, sha512Compress>;

const uint32_t kSha1Start[8] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0, 0, 0, 0};
const uint32_t kSha256Start[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
const uint64_t kSha384Start[8] = {0xcbbb9d5dc1059ed8ULL, 0x629a292a367cd507ULL, 0x9159015a3070dd17ULL, 0x152fecd8f70e5939ULL,
                                  0x67332667ffc00b31ULL, 0x8eb44a8768581511ULL, 0xdb0c2e0d64f98fa7ULL, 0x47b5481dbefa4fa4ULL};

}  // namespace

// The HMAC's key, as the states after its two blocks.
struct TlsCbc::Mac {
    uint32_t inner32[8], outer32[8];
    uint64_t inner64[8], outer64[8];
    ~Mac() {
        wipe(inner32, sizeof(inner32));
        wipe(outer32, sizeof(outer32));
        wipe(inner64, sizeof(inner64));
        wipe(outer64, sizeof(outer64));
    }
};

TlsCbc::TlsCbc(const uint8_t* key, size_t keySize, HashKind mac, const uint8_t* macKey)
    : aes_(key, keySize), kind_(mac), macSize_(mac == HashKind::Sha1 ? 20 : mac == HashKind::Sha256 ? 32 : 48), mac_(std::make_unique<Mac>()) {
    if (kind_ == HashKind::Sha1) Sha1Mac::keyStates(kSha1Start, macKey, macSize_, mac_->inner32, mac_->outer32);
    else if (kind_ == HashKind::Sha256) Sha256Mac::keyStates(kSha256Start, macKey, macSize_, mac_->inner32, mac_->outer32);
    else Sha384Mac::keyStates(kSha384Start, macKey, macSize_, mac_->inner64, mac_->outer64);
}

TlsCbc::~TlsCbc() = default;

void TlsCbc::seal(const uint8_t header[11], const uint8_t iv[16], const uint8_t* in, size_t size, uint8_t* out) const {
    uint8_t* body = out + 16;
    if (in != body) std::memmove(body, in, size);
    std::memcpy(out, iv, 16);
    uint8_t prefix[13];
    std::memcpy(prefix, header, 11);
    prefix[11] = uint8_t(size >> 8);
    prefix[12] = uint8_t(size);
    macOf(prefix, body, 13 + size, 13 + size, 13 + size, body + size);
    const size_t filled = size + macSize_;
    const size_t padding = 15 - filled % 16;  // the padding's bytes, each that number, and one more
    for (size_t i = 0; i <= padding; i++) body[filled + i] = uint8_t(padding);
    const size_t total = filled + padding + 1;
    const uint8_t* chain = iv;
    for (size_t i = 0; i < total; i += 16) {
        for (size_t k = 0; k < 16; k++) body[i + k] ^= chain[k];
        aes_.encrypt(body + i, body + i);
        chain = body + i;
    }
}

long long TlsCbc::open(const uint8_t header[11], const uint8_t* in, size_t size, uint8_t* out) const {
    const size_t macSize = macSize_;
    // What the size alone says: whole blocks behind the IV, room for the MAC and a padding byte.
    if (size < 32 || size % 16 != 0) return -1;
    const size_t length = size - 16;
    if (length < macSize + 1) return -1;

    uint8_t chain[16], saved[16];
    std::memcpy(chain, in, 16);
    for (size_t i = 0; i < length; i += 16) {
        std::memcpy(saved, in + 16 + i, 16);
        aes_.decrypt(saved, out + i);
        for (size_t k = 0; k < 16; k++) out[i + k] ^= chain[k];
        std::memcpy(chain, saved, 16);
    }

    // The padding: its length in the last byte, and each of that many bytes before it the same.
    const uint64_t padding = out[length - 1];
    uint64_t good = ~ltMask(length, macSize + padding + 1);
    const size_t toCheck = length < 256 ? length : 256;
    uint64_t wrong = 0;
    for (size_t i = 0; i < toCheck; i++) wrong |= ~ltMask(padding, i) & (out[length - 1 - i] ^ padding);
    good &= eqMask(wrong, 0);
    // A bad padding is taken as one byte, and all that follows done the same.
    const uint64_t dataSize = length - macSize - pick(good, padding + 1, 1);
    const size_t dataMost = length - macSize - 1;
    const size_t dataLeast = length >= macSize + 256 ? length - macSize - 256 : 0;

    // The MAC the record carries, from where the padding says it starts.
    uint8_t rotated[48] = {};
    uint64_t offset = 0;
    const size_t scanFrom = dataLeast;
    for (size_t i = scanFrom, j = 0; i < length; i++, j = j + 1 == macSize ? 0 : j + 1) {
        const uint64_t inside = ~ltMask(i, dataSize) & ltMask(i, dataSize + macSize);
        rotated[j] |= uint8_t(out[i] & inside);
        offset |= j & eqMask(i, dataSize);
    }
    uint8_t carried[48], turned[48];
    std::memcpy(carried, rotated, macSize);
    for (size_t step = 1; step < macSize; step <<= 1) {
        const uint64_t take = eqMask(offset & step, step);
        for (size_t k = 0; k < macSize; k++) turned[k] = carried[(k + step) % macSize];
        for (size_t k = 0; k < macSize; k++) carried[k] = uint8_t(pick(take, turned[k], carried[k]));
    }

    // The MAC it should have.
    uint8_t prefix[13];
    std::memcpy(prefix, header, 11);
    prefix[11] = uint8_t(dataSize >> 8);
    prefix[12] = uint8_t(dataSize);
    uint8_t expected[48];
    macOf(prefix, out, 13 + dataSize, 13 + dataLeast, 13 + dataMost, expected);
    uint64_t differ = 0;
    for (size_t k = 0; k < macSize; k++) differ |= uint64_t(carried[k] ^ expected[k]);
    good &= eqMask(differ, 0);

    wipe(chain, sizeof(chain));
    wipe(saved, sizeof(saved));
    wipe(rotated, sizeof(rotated));
    wipe(carried, sizeof(carried));
    wipe(turned, sizeof(turned));
    wipe(expected, sizeof(expected));
    return static_cast<long long>(pick(good, dataSize, ~uint64_t(0)));
}

void TlsCbc::macOf(const uint8_t prefix[13], const uint8_t* data, uint64_t m, size_t mMin, size_t mMax, uint8_t* out) const {
    const Mac& keys = *mac_;
    if (kind_ == HashKind::Sha1) Sha1Mac::mac(keys.inner32, keys.outer32, prefix, data, m, mMin, mMax, out);
    else if (kind_ == HashKind::Sha256) Sha256Mac::mac(keys.inner32, keys.outer32, prefix, data, m, mMin, mMax, out);
    else Sha384Mac::mac(keys.inner64, keys.outer64, prefix, data, m, mMin, mMax, out);
}

}  // namespace crypto
}  // namespace ww
