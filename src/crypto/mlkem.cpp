// ML-KEM (FIPS 203, August 2024): the module-lattice key encapsulation mechanism, for k = 2, 3
// and 4 (ML-KEM-512, -768 and -1024), written from the standard (the projects' needs plan, part 6).
// Polynomials of 256 coefficients mod q = 3329, kept in [0, q); the NTT with ζ = 17; G, H, J,
// the PRF and the XOF on the SHA-3 and SHAKE of sha3.cpp.
//
// Constant-time where secrets are: no branch or table index depends on a secret coefficient,
// message bit or key byte. Reduction is by multiplication (Barrett), never by division, and
// decapsulation's implicit rejection picks K or K̄ by a mask. The only branches on data are on
// public data: SampleNTT's rejection of the matrix's candidates, and the checks of the inputs.

#include "crypto.h"

namespace ww {
namespace crypto {

namespace {

constexpr int kN = 256;
constexpr uint32_t kQ = 3329;

// x mod q for x < 2^32: floor(x / q) estimated as (x * floor(2^32 / q)) >> 32, which is low by at
// most one, then one conditional subtraction by mask.
inline uint32_t reduce(uint32_t x) {
    const uint32_t t = uint32_t((uint64_t(x) * 1290167u) >> 32);
    uint32_t r = x - t * kQ;
    r -= kQ;
    r += kQ & (0u - (r >> 31));
    return r;
}
inline uint32_t addq(uint32_t a, uint32_t b) {
    uint32_t r = a + b - kQ;
    r += kQ & (0u - (r >> 31));
    return r;
}
inline uint32_t subq(uint32_t a, uint32_t b) {
    uint32_t r = a - b;
    r += kQ & (0u - (r >> 31));
    return r;
}
inline uint32_t mulq(uint32_t a, uint32_t b) { return reduce(a * b); }

// floor(n / q) for n < 2^25, exactly: (n * ceil(2^36 / q)) >> 36 is exact below 2^36 / 1655.
inline uint32_t divq(uint32_t n) { return uint32_t((uint64_t(n) * 20642679u) >> 36); }

struct Poly {
    uint16_t c[kN];
};

// ζ^BitRev7(i) mod q, i = 0..127 (§4.3), and ζ^(2·BitRev7(i)+1) for the base case products.
struct Zetas {
    uint16_t ntt[128];
    uint16_t gamma[128];
    Zetas() {
        for (int i = 0; i < 128; i++) {
            int rev = 0;
            for (int b = 0; b < 7; b++) rev |= ((i >> b) & 1) << (6 - b);
            uint32_t z = 1;
            for (int e = 0; e < rev; e++) z = z * 17 % kQ;
            ntt[i] = uint16_t(z);
            gamma[i] = uint16_t(z * z % kQ * 17 % kQ);
        }
    }
};
const Zetas& zetas() {
    static const Zetas table;
    return table;
}

// Algorithm 9.
void ntt(Poly& f) {
    const Zetas& z = zetas();
    int i = 1;
    for (int len = 128; len >= 2; len /= 2) {
        for (int start = 0; start < kN; start += 2 * len) {
            const uint32_t zeta = z.ntt[i++];
            for (int j = start; j < start + len; j++) {
                const uint32_t t = mulq(zeta, f.c[j + len]);
                f.c[j + len] = uint16_t(subq(f.c[j], t));
                f.c[j] = uint16_t(addq(f.c[j], t));
            }
        }
    }
}

// Algorithm 10.
void inverseNtt(Poly& f) {
    const Zetas& z = zetas();
    int i = 127;
    for (int len = 2; len <= 128; len *= 2) {
        for (int start = 0; start < kN; start += 2 * len) {
            const uint32_t zeta = z.ntt[i--];
            for (int j = start; j < start + len; j++) {
                const uint32_t t = f.c[j];
                f.c[j] = uint16_t(addq(t, f.c[j + len]));
                f.c[j + len] = uint16_t(mulq(zeta, subq(f.c[j + len], t)));
            }
        }
    }
    for (int j = 0; j < kN; j++) f.c[j] = uint16_t(mulq(f.c[j], 3303));  // 128^-1 mod q
}

// Algorithms 11 and 12: out += f ∘ g, in the NTT domain.
void multiplyAdd(Poly& out, const Poly& f, const Poly& g) {
    const Zetas& z = zetas();
    for (int i = 0; i < 128; i++) {
        const uint32_t a0 = f.c[2 * i], a1 = f.c[2 * i + 1], b0 = g.c[2 * i], b1 = g.c[2 * i + 1];
        const uint32_t c0 = addq(mulq(a0, b0), mulq(mulq(a1, b1), z.gamma[i]));
        const uint32_t c1 = addq(mulq(a0, b1), mulq(a1, b0));
        out.c[2 * i] = uint16_t(addq(out.c[2 * i], c0));
        out.c[2 * i + 1] = uint16_t(addq(out.c[2 * i + 1], c1));
    }
}

void add(Poly& f, const Poly& g) {
    for (int j = 0; j < kN; j++) f.c[j] = uint16_t(addq(f.c[j], g.c[j]));
}

// Algorithm 5: d bits a coefficient, little-endian bits.
void encode(const Poly& f, int d, uint8_t* out) {
    uint32_t acc = 0;
    int bits = 0;
    size_t at = 0;
    for (int j = 0; j < kN; j++) {
        acc |= uint32_t(f.c[j]) << bits;
        bits += d;
        while (bits >= 8) {
            out[at++] = uint8_t(acc);
            acc >>= 8;
            bits -= 8;
        }
    }
}

// Algorithm 6: d bits a coefficient; for d = 12 the value as it is (up to 4095: the caller checks
// it against q where it must), for d < 12 mod 2^d.
void decode(const uint8_t* in, int d, Poly& f) {
    uint32_t acc = 0;
    int bits = 0;
    size_t at = 0;
    const uint32_t mask = (1u << d) - 1;
    for (int j = 0; j < kN; j++) {
        while (bits < d) {
            acc |= uint32_t(in[at++]) << bits;
            bits += 8;
        }
        f.c[j] = uint16_t(acc & mask);
        acc >>= d;
        bits -= d;
    }
}

// Compress_d and Decompress_d (§4.2.1): round(2^d / q · x) mod 2^d, round(q / 2^d · y).
void compress(Poly& f, int d) {
    const uint32_t mask = (1u << d) - 1;
    for (int j = 0; j < kN; j++) f.c[j] = uint16_t(divq((uint32_t(f.c[j]) << d) + kQ / 2) & mask);
}
void decompress(Poly& f, int d) {
    for (int j = 0; j < kN; j++) f.c[j] = uint16_t((uint32_t(f.c[j]) * kQ + (1u << (d - 1))) >> d);
}

// Algorithm 8: the centred binomial distribution from 64η bytes.
void sampleCbd(const uint8_t* bytes, int eta, Poly& f) {
    for (int i = 0; i < kN; i++) {
        uint32_t x = 0, y = 0;
        for (int j = 0; j < eta; j++) {
            const int b = 2 * i * eta + j, c = 2 * i * eta + eta + j;
            x += (bytes[b / 8] >> (b % 8)) & 1;
            y += (bytes[c / 8] >> (c % 8)) & 1;
        }
        f.c[i] = uint16_t(subq(x, y));
    }
}

// PRF_η(s, b) (§4.1): SHAKE256(s ‖ b), 64η bytes, sampled at once.
void samplePrf(const uint8_t s[32], uint8_t b, int eta, Poly& f) {
    uint8_t in[33], out[64 * 3];
    std::memcpy(in, s, 32);
    in[32] = b;
    auto shake = newHash(HashKind::Shake256, 0);
    shake->update(in, 33);
    shake->squeeze(out, size_t(64 * eta));
    sampleCbd(out, eta, f);
    wipe(in, sizeof(in));
    wipe(out, sizeof(out));
}

// Algorithm 7: Â[i][j] from SHAKE128(ρ ‖ j ‖ i), candidates of 12 bits below q kept (ρ is public).
void sampleNtt(const uint8_t rho[32], uint8_t j, uint8_t i, Poly& f) {
    uint8_t in[34];
    std::memcpy(in, rho, 32);
    in[32] = j;
    in[33] = i;
    auto xof = newHash(HashKind::Shake128, 0);
    xof->update(in, 34);
    uint8_t block[168];
    int have = 0;
    while (have < kN) {
        xof->squeeze(block, sizeof(block));
        for (int at = 0; at + 3 <= int(sizeof(block)) && have < kN; at += 3) {
            const uint32_t d1 = block[at] | (uint32_t(block[at + 1] & 15) << 8);
            const uint32_t d2 = (block[at + 1] >> 4) | (uint32_t(block[at + 2]) << 4);
            if (d1 < kQ) f.c[have++] = uint16_t(d1);
            if (d2 < kQ && have < kN) f.c[have++] = uint16_t(d2);
        }
    }
}

void hashOf(HashKind kind, const uint8_t* a, size_t aSize, const uint8_t* b, size_t bSize, uint8_t* out) {
    auto h = newHash(kind, kind == HashKind::Shake256 ? 32 : 0);
    h->update(a, aSize);
    if (bSize > 0) h->update(b, bSize);
    h->finish(out);
}

struct Params {
    int k, eta1, du, dv;
};
Params paramsOf(int k) {
    switch (k) {
        case 2: return {2, 3, 10, 4};
        case 3: return {3, 2, 10, 4};
        default: return {4, 2, 11, 5};
    }
}

// K-PKE.Encrypt (Algorithm 14), its ê already decoded as t̂.
void pkeEncrypt(const Params& p, const Poly* tHat, const uint8_t rho[32], const uint8_t m[32], const uint8_t r[32], uint8_t* c) {
    const int k = p.k;
    Poly yHat[4], u[4], v{}, e2, mu;
    uint8_t n = 0;
    for (int i = 0; i < k; i++) {
        samplePrf(r, n++, p.eta1, yHat[i]);
        ntt(yHat[i]);
    }
    for (int i = 0; i < k; i++) {
        Poly e1;
        samplePrf(r, n++, 2, e1);
        u[i] = Poly{};
        for (int j = 0; j < k; j++) {
            Poly a;
            sampleNtt(rho, uint8_t(i), uint8_t(j), a);  // Â[j][i] = SampleNTT(ρ ‖ i ‖ j): Âᵀ
            multiplyAdd(u[i], a, yHat[j]);
        }
        inverseNtt(u[i]);
        add(u[i], e1);
    }
    samplePrf(r, n, 2, e2);
    for (int j = 0; j < k; j++) multiplyAdd(v, tHat[j], yHat[j]);
    inverseNtt(v);
    add(v, e2);
    decode(m, 1, mu);
    decompress(mu, 1);
    add(v, mu);
    for (int i = 0; i < k; i++) {
        compress(u[i], p.du);
        encode(u[i], p.du, c + size_t(i) * 32 * p.du);
    }
    compress(v, p.dv);
    encode(v, p.dv, c + size_t(k) * 32 * p.du);
    wipe(yHat, sizeof(yHat));
    wipe(&e2, sizeof(e2));
    wipe(&mu, sizeof(mu));
    wipe(&v, sizeof(v));
}

// K-PKE.Decrypt (Algorithm 15).
void pkeDecrypt(const Params& p, const uint8_t* dkPke, const uint8_t* c, uint8_t m[32]) {
    const int k = p.k;
    Poly w{}, v;
    for (int i = 0; i < k; i++) {
        Poly u, s;
        decode(c + size_t(i) * 32 * p.du, p.du, u);
        decompress(u, p.du);
        ntt(u);
        decode(dkPke + size_t(i) * 384, 12, s);
        // A decapsulation key passed the hash check, so its coefficients came from encoding values
        // below q; reduced all the same, so that no wrong key can carry one past q into the sums.
        for (int j = 0; j < kN; j++) s.c[j] = uint16_t(reduce(s.c[j]));
        multiplyAdd(w, s, u);
        wipe(&s, sizeof(s));
    }
    inverseNtt(w);
    decode(c + size_t(k) * 32 * p.du, p.dv, v);
    decompress(v, p.dv);
    for (int j = 0; j < kN; j++) w.c[j] = uint16_t(subq(v.c[j], w.c[j]));
    compress(w, 1);
    encode(w, 1, m);
    wipe(&w, sizeof(w));
}

// The encapsulation key's t̂, decoded; false where a coefficient is not below q (the modulus check,
// §7.2).
bool decodeT(const Params& p, const uint8_t* ek, Poly* tHat) {
    uint32_t bad = 0;
    for (int i = 0; i < p.k; i++) {
        decode(ek + size_t(i) * 384, 12, tHat[i]);
        for (int j = 0; j < kN; j++) bad |= (kQ - 1 - tHat[i].c[j]) >> 31;
    }
    return bad == 0;
}

}  // namespace

size_t mlkemEncapsulationKeySize(int k) { return size_t(384 * k + 32); }
size_t mlkemDecapsulationKeySize(int k) { return size_t(768 * k + 96); }
size_t mlkemCiphertextSize(int k) {
    const Params p = paramsOf(k);
    return size_t(32 * (p.du * k + p.dv));
}

// ML-KEM.KeyGen_internal (Algorithms 16 and 13).
void mlkemKeyGen(int k, const uint8_t d[32], const uint8_t z[32], uint8_t* ek, uint8_t* dk) {
    uint8_t seed[33], g[64];
    std::memcpy(seed, d, 32);
    seed[32] = uint8_t(k);
    hashOf(HashKind::Sha3_512, seed, 33, nullptr, 0, g);
    mlkemPkeKeyGen(k, g, g + 32, ek, dk);
    const size_t ekSize = mlkemEncapsulationKeySize(k);
    std::memcpy(dk + 384 * k, ek, ekSize);
    hashOf(HashKind::Sha3_256, ek, ekSize, nullptr, 0, dk + 384 * k + ekSize);
    std::memcpy(dk + 384 * k + ekSize + 32, z, 32);
    wipe(seed, sizeof(seed));
    wipe(g, sizeof(g));
}

// K-PKE.KeyGen (Algorithm 13) from ρ and σ, what G makes of d: the matrix from ρ (public, and
// SampleNTT's rejection sampling takes a time that follows it, as FIPS 203 means it to), the
// secret and error vectors from σ, in constant time.
void mlkemPkeKeyGen(int k, const uint8_t rho[32], const uint8_t sigma[32], uint8_t* ek, uint8_t* dkPke) {
    const Params p = paramsOf(k);
    Poly sHat[4], tHat[4];
    uint8_t n = 0;
    for (int i = 0; i < k; i++) {
        samplePrf(sigma, n++, p.eta1, sHat[i]);
        ntt(sHat[i]);
    }
    for (int i = 0; i < k; i++) {
        Poly e;
        samplePrf(sigma, n++, p.eta1, e);
        ntt(e);
        tHat[i] = e;
        for (int j = 0; j < k; j++) {
            Poly a;
            sampleNtt(rho, uint8_t(j), uint8_t(i), a);  // Â[i][j] = SampleNTT(ρ ‖ j ‖ i)
            multiplyAdd(tHat[i], a, sHat[j]);
        }
        wipe(&e, sizeof(e));
    }
    for (int i = 0; i < k; i++) {
        encode(tHat[i], 12, ek + size_t(i) * 384);
        encode(sHat[i], 12, dkPke + size_t(i) * 384);
    }
    std::memcpy(ek + 384 * k, rho, 32);
    wipe(sHat, sizeof(sHat));
}

// ML-KEM.Encaps_internal (Algorithm 17), with the encapsulation key's checks (§7.2): false, with
// nothing written, where it fails them.
bool mlkemEncaps(int k, const uint8_t* ek, const uint8_t m[32], uint8_t key[32], uint8_t* c) {
    const Params p = paramsOf(k);
    Poly tHat[4];
    if (!decodeT(p, ek, tHat)) return false;
    const size_t ekSize = mlkemEncapsulationKeySize(k);
    uint8_t h[32], g[64];
    hashOf(HashKind::Sha3_256, ek, ekSize, nullptr, 0, h);
    hashOf(HashKind::Sha3_512, m, 32, h, 32, g);
    pkeEncrypt(p, tHat, ek + 384 * k, m, g + 32, c);
    std::memcpy(key, g, 32);
    wipe(g, sizeof(g));
    return true;
}

// The encapsulation key's modulus check (§7.2): every coefficient of t̂ below q.
bool mlkemCheckEncapsulationKey(int k, const uint8_t* ek) {
    Poly tHat[4];
    return decodeT(paramsOf(k), ek, tHat);
}

// The decapsulation key's check (§7.3): H(ek) inside it is the hash of the ek inside it.
bool mlkemCheckDecapsulationKey(int k, const uint8_t* dk) {
    const size_t ekSize = mlkemEncapsulationKeySize(k);
    uint8_t h[32];
    hashOf(HashKind::Sha3_256, dk + 384 * k, ekSize, nullptr, 0, h);
    return equal(h, dk + 384 * k + ekSize, 32);
}

// ML-KEM.Decaps_internal (Algorithm 18): K, or where the ciphertext is not the one this key's
// re-encryption gives, K̄ = J(z ‖ c), chosen by a mask (implicit rejection).
void mlkemDecaps(int k, const uint8_t* dk, const uint8_t* c, uint8_t key[32]) {
    const Params p = paramsOf(k);
    const size_t ekSize = mlkemEncapsulationKeySize(k), cSize = mlkemCiphertextSize(k);
    const uint8_t* ek = dk + 384 * k;
    const uint8_t* h = ek + ekSize;
    const uint8_t* z = h + 32;
    uint8_t m[32], g[64], kBar[32];
    pkeDecrypt(p, dk, c, m);
    hashOf(HashKind::Sha3_512, m, 32, h, 32, g);
    hashOf(HashKind::Shake256, z, 32, c, cSize, kBar);
    Poly tHat[4];
    decodeT(p, ek, tHat);  // checked when the key was taken in
    std::vector<uint8_t> again(cSize);
    pkeEncrypt(p, tHat, ek + 384 * k, m, g + 32, again.data());
    // 0xFF where the ciphertexts match, 0 where not; no branch on it.
    uint8_t diff = 0;
    for (size_t i = 0; i < cSize; i++) diff |= uint8_t(again[i] ^ c[i]);
    const uint8_t same = uint8_t((uint32_t(diff) - 1) >> 8);
    for (int i = 0; i < 32; i++) key[i] = uint8_t((g[i] & same) | (kBar[i] & ~same));
    wipe(m, sizeof(m));
    wipe(g, sizeof(g));
    wipe(kBar, sizeof(kBar));
    wipe(again.data(), again.size());
}

}  // namespace crypto
}  // namespace ww
