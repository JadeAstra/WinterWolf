// ML-DSA (FIPS 204, August 2024): the module-lattice digital signature algorithm, ML-DSA-44, -65 and
// -87, written from the standard (the projects' needs plan, part 7). Polynomials of 256
// coefficients mod q = 8380417, kept in [0, q) as unsigned words; the NTT with ζ = 1753; H and G
// on the SHAKE256 and SHAKE128 of sha3.cpp.
//
// Constant-time where secrets are: arithmetic mod q by multiplication (a 64-bit product reduced by
// a division by the constant q, which compilers make a multiplication), Decompose and Power2Round
// by arithmetic, no table index or branch on a secret coefficient. What depends on secrets and
// may show is what FIPS 204 lets show: how many rounds signing's rejection loop took. The checks of
// a round (the norms, the hint's count) are made on the whole round, not stopping at the first
// coefficient past its bound.

#include "crypto.h"

namespace ww {
namespace crypto {

namespace {

constexpr int kN = 256;
constexpr uint32_t kQ = 8380417;
constexpr int kD = 13;

struct Poly {
    uint32_t c[kN];
};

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
inline uint32_t mulq(uint32_t a, uint32_t b) { return uint32_t(uint64_t(a) * b % kQ); }
// A value in (-q, q) as one in [0, q).
inline uint32_t fromSigned(int32_t v) { return uint32_t(v + int32_t(kQ & (0u - (uint32_t(v) >> 31)))); }
// r mod± q: in [-(q-1)/2, (q-1)/2].
inline int32_t centered(uint32_t r) {
    int32_t v = int32_t(r);
    v -= int32_t(kQ & (0u - (uint32_t(int32_t((kQ - 1) / 2) - v) >> 31)));
    return v;
}

// ζ^BitRev8(k) mod q, k = 0..255 (Appendix B).
struct Zetas {
    uint32_t z[256];
    Zetas() {
        for (int k = 0; k < 256; k++) {
            int rev = 0;
            for (int b = 0; b < 8; b++) rev |= ((k >> b) & 1) << (7 - b);
            uint64_t v = 1;
            for (int e = 0; e < rev; e++) v = v * 1753 % kQ;
            z[k] = uint32_t(v);
        }
    }
};
const Zetas& zetas() {
    static const Zetas made;
    return made;
}

// NTT (Algorithm 41), in place.
void ntt(Poly& w) {
    const uint32_t* z = zetas().z;
    int m = 0;
    for (int len = 128; len >= 1; len /= 2) {
        for (int start = 0; start < kN; start += 2 * len) {
            const uint32_t zeta = z[++m];
            for (int j = start; j < start + len; j++) {
                const uint32_t t = mulq(zeta, w.c[j + len]);
                w.c[j + len] = subq(w.c[j], t);
                w.c[j] = addq(w.c[j], t);
            }
        }
    }
}

// NTT⁻¹ (Algorithm 42), in place: f = 256⁻¹ mod q = 8347681.
void inverseNtt(Poly& w) {
    const uint32_t* z = zetas().z;
    int m = 256;
    for (int len = 1; len < kN; len *= 2) {
        for (int start = 0; start < kN; start += 2 * len) {
            const uint32_t zeta = kQ - z[--m];
            for (int j = start; j < start + len; j++) {
                const uint32_t t = w.c[j];
                w.c[j] = addq(t, w.c[j + len]);
                w.c[j + len] = mulq(zeta, subq(t, w.c[j + len]));
            }
        }
    }
    for (int j = 0; j < kN; j++) w.c[j] = mulq(8347681, w.c[j]);
}

// a ∘ b added to `to` (in the NTT's domain, coefficient by coefficient).
void multiplyAdd(Poly& to, const Poly& a, const Poly& b) {
    for (int j = 0; j < kN; j++) to.c[j] = addq(to.c[j], mulq(a.c[j], b.c[j]));
}
void multiply(Poly& to, const Poly& a, const Poly& b) {
    for (int j = 0; j < kN; j++) to.c[j] = mulq(a.c[j], b.c[j]);
}

struct Params {
    int k, l, eta, tau, lambda, omega;
    uint32_t gamma1, gamma2;
    int beta() const { return tau * eta; }
    int gamma1Bits() const { return gamma1 == (1u << 17) ? 18 : 20; }  // 1 + bitlen(γ1 - 1)
    int w1Bits() const { return gamma2 == (kQ - 1) / 88 ? 6 : 4; }     // bitlen((q-1)/(2γ2) - 1)
    int etaBits() const { return eta == 2 ? 3 : 4; }                   // bitlen(2η)
};
// level 44, 65 or 87.
Params paramsOf(int level) {
    if (level == 44) return {4, 4, 2, 39, 128, 80, 1u << 17, (kQ - 1) / 88};
    if (level == 65) return {6, 5, 4, 49, 192, 55, 1u << 19, (kQ - 1) / 32};
    return {8, 7, 2, 60, 256, 75, 1u << 19, (kQ - 1) / 32};
}

// SHAKE256 of the parts, `size` bytes of it.
void h(uint8_t* out, size_t size, std::initializer_list<std::pair<const uint8_t*, size_t>> parts) {
    auto x = newHash(HashKind::Shake256, size);
    for (const auto& [p, n] : parts) x->update(p, n);
    x->squeeze(out, size);
}

// RejNTTPoly (Algorithm 30): a polynomial in the NTT's domain from SHAKE128 of ρ ‖ s ‖ r (public).
void rejNttPoly(const uint8_t rho[32], uint8_t s, uint8_t r, Poly& a) {
    uint8_t in[34];
    std::memcpy(in, rho, 32);
    in[32] = s;
    in[33] = r;
    auto g = newHash(HashKind::Shake128, 0);
    g->update(in, 34);
    uint8_t block[168];
    int have = 0;
    while (have < kN) {
        g->squeeze(block, sizeof(block));
        for (int at = 0; at + 3 <= int(sizeof(block)) && have < kN; at += 3) {
            const uint32_t v = block[at] | (uint32_t(block[at + 1]) << 8) | (uint32_t(block[at + 2] & 0x7F) << 16);
            if (v < kQ) a.c[have++] = v;
        }
    }
}

// ExpandA (Algorithm 32): Â[r][s], row by row.
void expandA(const Params& p, const uint8_t rho[32], Poly* a) {
    for (int r = 0; r < p.k; r++)
        for (int s = 0; s < p.l; s++) rejNttPoly(rho, uint8_t(s), uint8_t(r), a[r * p.l + s]);
}

// RejBoundedPoly (Algorithm 31): coefficients in [-η, η] from SHAKE256 of ρ' ‖ r (two bytes). The
// rejection takes a time that follows the secret seed's output, as FIPS 204 means it to.
void rejBoundedPoly(const Params& p, const uint8_t rhoPrime[64], uint16_t r, Poly& a) {
    uint8_t in[66];
    std::memcpy(in, rhoPrime, 64);
    in[64] = uint8_t(r);
    in[65] = uint8_t(r >> 8);
    auto x = newHash(HashKind::Shake256, 0);
    x->update(in, 66);
    uint8_t block[136];
    int have = 0;
    while (have < kN) {
        x->squeeze(block, sizeof(block));
        for (int at = 0; at < int(sizeof(block)) && have < kN; at++) {
            for (int half = 0; half < 2 && have < kN; half++) {
                const uint32_t b = half == 0 ? block[at] & 15u : block[at] >> 4;
                if (p.eta == 2 && b < 15) {
                    a.c[have++] = fromSigned(2 - int32_t(b % 5));
                } else if (p.eta == 4 && b < 9) {
                    a.c[have++] = fromSigned(4 - int32_t(b));
                }
            }
        }
    }
    wipe(in, sizeof(in));
    wipe(block, sizeof(block));
}

// ExpandMask (Algorithm 34): y's l polynomials, coefficients in (-γ1, γ1].
void expandMask(const Params& p, const uint8_t rho[64], int kappa, Poly* y) {
    const int bits = p.gamma1Bits();
    uint8_t in[66], out[640];
    std::memcpy(in, rho, 64);
    for (int r = 0; r < p.l; r++) {
        const int n = kappa + r;
        in[64] = uint8_t(n);
        in[65] = uint8_t(n >> 8);
        h(out, size_t(32 * bits), {{in, 66}});
        // BitUnpack(v, γ1 - 1, γ1): γ1 minus each `bits`-bit number, the low bit first.
        uint64_t acc = 0;
        int held = 0, at = 0;
        for (int j = 0; j < kN; j++) {
            while (held < bits) {
                acc |= uint64_t(out[at++]) << held;
                held += 8;
            }
            const uint32_t v = uint32_t(acc & ((1u << bits) - 1));
            acc >>= bits;
            held -= bits;
            y[r].c[j] = fromSigned(int32_t(p.gamma1) - int32_t(v));
        }
    }
    wipe(out, sizeof(out));
}

// SampleInBall (Algorithm 29): τ coefficients ±1, the rest 0, from c̃ (public once signed).
void sampleInBall(const Params& p, const uint8_t* cTilde, Poly& c) {
    auto x = newHash(HashKind::Shake256, 0);
    x->update(cTilde, size_t(p.lambda / 4));
    uint8_t s[8];
    x->squeeze(s, 8);
    uint64_t signs = 0;
    for (int i = 0; i < 8; i++) signs |= uint64_t(s[i]) << (8 * i);
    std::memset(c.c, 0, sizeof(c.c));
    for (int i = kN - p.tau; i < kN; i++) {
        uint8_t j;
        do {
            x->squeeze(&j, 1);
        } while (j > i);
        c.c[i] = c.c[j];
        c.c[j] = (signs & 1) ? kQ - 1 : 1;
        signs >>= 1;
    }
}

// Power2Round (Algorithm 35), on t's coefficient in [0, q): t1 and t0 (t0 in (-2^12, 2^12]).
inline void power2Round(uint32_t r, uint32_t& r1, int32_t& r0) {
    r1 = (r + (1u << (kD - 1)) - 1) >> kD;
    r0 = int32_t(r) - int32_t(r1 << kD);
}

// Decompose (Algorithm 36) of r in [0, q), by arithmetic: r1 and r0 = r mod± 2γ2, (q - 1) taken as
// r1 = 0, r0 = -1.
inline void decompose(const Params& p, uint32_t r, uint32_t& r1, int32_t& r0) {
    int32_t a1 = (int32_t(r) + 127) >> 7;
    if (p.gamma2 == (kQ - 1) / 32) {
        a1 = (a1 * 1025 + (1 << 21)) >> 22;
        a1 &= 15;
    } else {
        a1 = (a1 * 11275 + (1 << 23)) >> 24;
        a1 ^= ((43 - a1) >> 31) & a1;
    }
    int32_t a0 = int32_t(r) - a1 * 2 * int32_t(p.gamma2);
    a0 -= (((int32_t(kQ) - 1) / 2 - a0) >> 31) & int32_t(kQ);
    r1 = uint32_t(a1);
    r0 = a0;
}
inline uint32_t highBits(const Params& p, uint32_t r) {
    uint32_t r1;
    int32_t r0;
    decompose(p, r, r1, r0);
    return r1;
}

// UseHint (Algorithm 40).
inline uint32_t useHint(const Params& p, uint32_t hint, uint32_t r) {
    uint32_t r1;
    int32_t r0;
    decompose(p, r, r1, r0);
    if (hint == 0) return r1;
    const uint32_t m = (kQ - 1) / (2 * p.gamma2);
    return r0 > 0 ? (r1 + 1) % m : (r1 + m - 1) % m;
}

// ‖w‖∞ ≥ bound for any coefficient of the polynomials, looked at whole: 1 or 0.
uint32_t pastBound(const Poly* w, int count, uint32_t bound) {
    uint32_t past = 0;
    for (int i = 0; i < count; i++)
        for (int j = 0; j < kN; j++) {
            const int32_t v = centered(w[i].c[j]);
            const uint32_t a = uint32_t(v < 0 ? -v : v);
            past |= uint32_t(bound - 1 - a) >> 31;  // a ≥ bound
        }
    return past;
}

// The bits of each coefficient, the low bit first, `bits` each (SimpleBitPack and BitPack's form).
void packBits(const uint32_t* v, int count, int bits, uint8_t* out) {
    uint64_t acc = 0;
    int held = 0;
    size_t at = 0;
    for (int j = 0; j < count; j++) {
        acc |= uint64_t(v[j]) << held;
        held += bits;
        while (held >= 8) {
            out[at++] = uint8_t(acc);
            acc >>= 8;
            held -= 8;
        }
    }
}
void unpackBits(const uint8_t* in, int count, int bits, uint32_t* v) {
    uint64_t acc = 0;
    int held = 0;
    size_t at = 0;
    for (int j = 0; j < count; j++) {
        while (held < bits) {
            acc |= uint64_t(in[at++]) << held;
            held += 8;
        }
        v[j] = uint32_t(acc & ((1u << bits) - 1));
        acc >>= bits;
        held -= bits;
    }
}

// BitPack(w, a, b) (Algorithm 17): b - w for each coefficient, `bits` each.
void bitPack(const Poly& w, uint32_t b, int bits, uint8_t* out) {
    uint32_t v[kN];
    for (int j = 0; j < kN; j++) v[j] = uint32_t(int32_t(b) - centered(w.c[j]));
    packBits(v, kN, bits, out);
    wipe(v, sizeof(v));
}
// BitUnpack (Algorithm 19): false where a value is past a + b (the encoding's own check).
bool bitUnpack(const uint8_t* in, uint32_t a, uint32_t b, int bits, Poly& w) {
    uint32_t v[kN];
    unpackBits(in, kN, bits, v);
    uint32_t bad = 0;
    for (int j = 0; j < kN; j++) {
        bad |= (a + b - v[j]) >> 31;  // v > a + b
        w.c[j] = fromSigned(int32_t(b) - int32_t(v[j]));
    }
    wipe(v, sizeof(v));
    return bad == 0;
}

struct PublicKey {
    uint8_t rho[32];
    Poly t1[8];
};

// pkDecode (Algorithm 23).
void pkDecode(const Params& p, const uint8_t* pk, PublicKey& key) {
    std::memcpy(key.rho, pk, 32);
    for (int i = 0; i < p.k; i++) unpackBits(pk + 32 + 320 * i, kN, 10, key.t1[i].c);
}

struct SecretKey {
    uint8_t rho[32], key[32], tr[64];
    Poly s1[7], s2[8], t0[8];
};

size_t skSizeOf(const Params& p) { return size_t(128 + 32 * ((p.k + p.l) * p.etaBits() + kD * p.k)); }

// skDecode (Algorithm 25): false where a coefficient of s1 or s2 is outside [-η, η] (FIPS 204's
// own skDecode takes any; a key so made signs nothing that verifies, and is refused here).
bool skDecode(const Params& p, const uint8_t* sk, SecretKey& key) {
    std::memcpy(key.rho, sk, 32);
    std::memcpy(key.key, sk + 32, 32);
    std::memcpy(key.tr, sk + 64, 64);
    const uint8_t* at = sk + 128;
    const int e = p.etaBits();
    bool good = true;
    for (int i = 0; i < p.l; i++, at += 32 * e) good &= bitUnpack(at, uint32_t(p.eta), uint32_t(p.eta), e, key.s1[i]);
    for (int i = 0; i < p.k; i++, at += 32 * e) good &= bitUnpack(at, uint32_t(p.eta), uint32_t(p.eta), e, key.s2[i]);
    for (int i = 0; i < p.k; i++, at += 32 * kD) bitUnpack(at, (1u << (kD - 1)) - 1, 1u << (kD - 1), kD, key.t0[i]);
    return good;
}

// w1Encode (Algorithm 28).
void w1Encode(const Params& p, const Poly* w1, uint8_t* out) {
    const int bits = p.w1Bits();
    for (int i = 0; i < p.k; i++) packBits(w1[i].c, kN, bits, out + 32 * bits * i);
}

// The signature's hint (HintBitPack, Algorithm 20, and its unpacking, Algorithm 21: false where it is
// not one the packing makes, the positions not rising or the rest not zero).
void hintPack(const Params& p, const Poly* hint, uint8_t* out) {
    std::memset(out, 0, size_t(p.omega + p.k));
    int index = 0;
    for (int i = 0; i < p.k; i++) {
        for (int j = 0; j < kN; j++)
            if (hint[i].c[j] != 0) out[index++] = uint8_t(j);
        out[p.omega + i] = uint8_t(index);
    }
}
bool hintUnpack(const Params& p, const uint8_t* in, Poly* hint) {
    int index = 0;
    for (int i = 0; i < p.k; i++) {
        std::memset(hint[i].c, 0, sizeof(hint[i].c));
        const int end = in[p.omega + i];
        if (end < index || end > p.omega) return false;
        const int first = index;
        for (; index < end; index++) {
            if (index > first && in[index - 1] >= in[index]) return false;
            hint[i].c[in[index]] = 1;
        }
    }
    for (int i = index; i < p.omega; i++)
        if (in[i] != 0) return false;
    return true;
}

}  // namespace

size_t mldsaPublicKeySize(int level) { return size_t(32 + 320 * paramsOf(level).k); }
size_t mldsaSecretKeySize(int level) { return skSizeOf(paramsOf(level)); }
size_t mldsaSignatureSize(int level) {
    const Params p = paramsOf(level);
    return size_t(p.lambda / 4 + 32 * p.l * p.gamma1Bits() + p.omega + p.k);
}

// ML-DSA.KeyGen_internal (Algorithm 6): the public and secret keys from the 32-byte seed ξ.
void mldsaKeyGen(int level, const uint8_t xi[32], uint8_t* pk, uint8_t* sk) {
    const Params p = paramsOf(level);
    uint8_t seed[34], expanded[128];
    std::memcpy(seed, xi, 32);
    seed[32] = uint8_t(p.k);
    seed[33] = uint8_t(p.l);
    h(expanded, 128, {{seed, 34}});
    const uint8_t* rho = expanded;
    const uint8_t* rhoPrime = expanded + 32;
    const uint8_t* key = expanded + 96;
    std::vector<Poly> a(size_t(p.k * p.l));
    expandA(p, rho, a.data());
    Poly s1[7], s2[8], s1Hat[7];
    for (int r = 0; r < p.l; r++) rejBoundedPoly(p, rhoPrime, uint16_t(r), s1[r]);
    for (int r = 0; r < p.k; r++) rejBoundedPoly(p, rhoPrime, uint16_t(r + p.l), s2[r]);
    for (int r = 0; r < p.l; r++) {
        s1Hat[r] = s1[r];
        ntt(s1Hat[r]);
    }
    // t = NTT⁻¹(Â ∘ ŝ1) + s2, then t1 and t0.
    Poly t0[8];
    std::memcpy(pk, rho, 32);
    for (int i = 0; i < p.k; i++) {
        Poly t{};
        for (int j = 0; j < p.l; j++) multiplyAdd(t, a[size_t(i * p.l + j)], s1Hat[j]);
        inverseNtt(t);
        uint32_t t1[kN];
        for (int c = 0; c < kN; c++) {
            int32_t low;
            power2Round(addq(t.c[c], s2[i].c[c]), t1[c], low);
            t0[i].c[c] = fromSigned(low);
        }
        packBits(t1, kN, 10, pk + 32 + 320 * i);
        wipe(&t, sizeof(t));
    }
    // sk = ρ ‖ K ‖ tr ‖ s1 ‖ s2 ‖ t0, tr = H(pk, 64).
    std::memcpy(sk, rho, 32);
    std::memcpy(sk + 32, key, 32);
    h(sk + 64, 64, {{pk, mldsaPublicKeySize(level)}});
    uint8_t* at = sk + 128;
    const int e = p.etaBits();
    for (int i = 0; i < p.l; i++, at += 32 * e) bitPack(s1[i], uint32_t(p.eta), e, at);
    for (int i = 0; i < p.k; i++, at += 32 * e) bitPack(s2[i], uint32_t(p.eta), e, at);
    for (int i = 0; i < p.k; i++, at += 32 * kD) bitPack(t0[i], 1u << (kD - 1), kD, at);
    wipe(seed, sizeof(seed));
    wipe(expanded, sizeof(expanded));
    wipe(s1, sizeof(s1));
    wipe(s2, sizeof(s2));
    wipe(s1Hat, sizeof(s1Hat));
    wipe(t0, sizeof(t0));
}

// The public key of a secret key, rebuilt (t = NTT⁻¹(Â ∘ NTT(s1)) + s2, its t1 and t0), and the key
// checked by it: s1 and s2 inside [-η, η], t0 the one t gives, tr the hash of the public key (K,
// which only signing uses and nothing is made from, cannot be checked). False, with pk written all
// the same, where it fails. For a key taken in without its seed (PKCS#8's expandedKey), which
// nothing else would check.
bool mldsaPublicKeyOf(int level, const uint8_t* sk, uint8_t* pk) {
    const Params p = paramsOf(level);
    SecretKey key;
    uint32_t bad = skDecode(p, sk, key) ? 0 : 1;
    std::vector<Poly> a(size_t(p.k * p.l));
    expandA(p, key.rho, a.data());
    for (int j = 0; j < p.l; j++) ntt(key.s1[j]);
    std::memcpy(pk, key.rho, 32);
    for (int i = 0; i < p.k; i++) {
        Poly t{};
        for (int j = 0; j < p.l; j++) multiplyAdd(t, a[size_t(i * p.l + j)], key.s1[j]);
        inverseNtt(t);
        uint32_t t1[kN];
        for (int c = 0; c < kN; c++) {
            int32_t low;
            power2Round(addq(t.c[c], key.s2[i].c[c]), t1[c], low);
            bad |= fromSigned(low) ^ key.t0[i].c[c];
        }
        packBits(t1, kN, 10, pk + 32 + 320 * i);
        wipe(&t, sizeof(t));
    }
    uint8_t tr[64];
    h(tr, 64, {{pk, mldsaPublicKeySize(level)}});
    const bool same = equal(tr, key.tr, 64);
    wipe(&key, sizeof(key));
    return bad == 0 && same;
}

// ML-DSA.Sign_internal (Algorithm 7) of M' = `prefix` ‖ `message`, or of the 64-byte μ given
// (`givenMu`, FIPS 204's μ computed elsewhere: its line 6), as mldsaSign and mldsaSignMu say.
static bool signWith(int level, const uint8_t* sk, const uint8_t* prefix, size_t prefixSize, const uint8_t* message, size_t messageSize,
                     const uint8_t* givenMu, const uint8_t rnd[32], uint8_t* signature) {
    const Params p = paramsOf(level);
    SecretKey key;
    if (!skDecode(p, sk, key)) {
        wipe(&key, sizeof(key));
        return false;
    }
    for (int i = 0; i < p.l; i++) ntt(key.s1[i]);
    for (int i = 0; i < p.k; i++) {
        ntt(key.s2[i]);
        ntt(key.t0[i]);
    }
    std::vector<Poly> a(size_t(p.k * p.l));
    expandA(p, key.rho, a.data());
    uint8_t mu[64], rhoPrime[64];
    if (givenMu != nullptr) {
        std::memcpy(mu, givenMu, 64);
    } else {
        h(mu, 64, {{key.tr, 64}, {prefix, prefixSize}, {message, messageSize}});
    }
    h(rhoPrime, 64, {{key.key, 32}, {rnd, 32}, {mu, 64}});
    const size_t cSize = size_t(p.lambda / 4);
    std::vector<uint8_t> w1Bytes(size_t(32 * p.k * p.w1Bits()));
    Poly y[7], z[7], w[8], w1[8], cs2[8], ct0[8], hint[8], c;
    for (int kappa = 0;; kappa += p.l) {
        expandMask(p, rhoPrime, kappa, y);
        // w = NTT⁻¹(Â ∘ NTT(y)), w1 = HighBits(w).
        Poly yHat[7];
        for (int j = 0; j < p.l; j++) {
            yHat[j] = y[j];
            ntt(yHat[j]);
        }
        for (int i = 0; i < p.k; i++) {
            Poly t{};
            for (int j = 0; j < p.l; j++) multiplyAdd(t, a[size_t(i * p.l + j)], yHat[j]);
            inverseNtt(t);
            w[i] = t;
            for (int n = 0; n < kN; n++) w1[i].c[n] = highBits(p, t.c[n]);
        }
        w1Encode(p, w1, w1Bytes.data());
        h(signature, cSize, {{mu, 64}, {w1Bytes.data(), w1Bytes.size()}});
        sampleInBall(p, signature, c);
        ntt(c);
        // z = y + NTT⁻¹(ĉ ∘ ŝ1); r0 = LowBits(w - NTT⁻¹(ĉ ∘ ŝ2)).
        for (int j = 0; j < p.l; j++) {
            Poly t;
            multiply(t, c, key.s1[j]);
            inverseNtt(t);
            for (int n = 0; n < kN; n++) z[j].c[n] = addq(y[j].c[n], t.c[n]);
        }
        uint32_t reject = pastBound(z, p.l, p.gamma1 - uint32_t(p.beta()));
        Poly r[8];
        for (int i = 0; i < p.k; i++) {
            multiply(cs2[i], c, key.s2[i]);
            inverseNtt(cs2[i]);
            for (int n = 0; n < kN; n++) {
                r[i].c[n] = subq(w[i].c[n], cs2[i].c[n]);
                uint32_t r1;
                int32_t r0;
                decompose(p, r[i].c[n], r1, r0);
                const uint32_t a0 = uint32_t(r0 < 0 ? -r0 : r0);
                reject |= uint32_t(p.gamma2 - uint32_t(p.beta()) - 1 - a0) >> 31;  // |r0| ≥ γ2 - β
            }
        }
        // h = MakeHint(-ct0, w - cs2 + ct0), and ‖ct0‖∞ < γ2, at most ω ones.
        int ones = 0;
        for (int i = 0; i < p.k; i++) {
            multiply(ct0[i], c, key.t0[i]);
            inverseNtt(ct0[i]);
            for (int n = 0; n < kN; n++) {
                const uint32_t v = addq(r[i].c[n], ct0[i].c[n]);
                const uint32_t made = highBits(p, v) != highBits(p, subq(v, ct0[i].c[n])) ? 1 : 0;
                hint[i].c[n] = made;
                ones += int(made);
            }
        }
        reject |= pastBound(ct0, p.k, p.gamma2);
        wipe(r, sizeof(r));
        wipe(yHat, sizeof(yHat));
        if (reject != 0 || ones > p.omega) continue;
        // σ = c̃ ‖ BitPack(z, γ1 - 1, γ1) ‖ HintBitPack(h).
        const int bits = p.gamma1Bits();
        uint8_t* at = signature + cSize;
        for (int j = 0; j < p.l; j++, at += 32 * bits) bitPack(z[j], p.gamma1, bits, at);
        hintPack(p, hint, at);
        break;
    }
    wipe(&key, sizeof(key));
    wipe(y, sizeof(y));
    wipe(z, sizeof(z));
    wipe(w, sizeof(w));
    wipe(cs2, sizeof(cs2));
    wipe(ct0, sizeof(ct0));
    wipe(rhoPrime, sizeof(rhoPrime));
    wipe(mu, sizeof(mu));
    return true;
}

// ML-DSA.Sign_internal (Algorithm 7) of M' = `prefix` ‖ `message` (the external function's 0, the
// context's length and the context), with `rnd` (32 random bytes, or zeros for the deterministic
// form); false where the secret key is not one (its s1 or s2 out of range).
bool mldsaSign(int level, const uint8_t* sk, const uint8_t* prefix, size_t prefixSize, const uint8_t* message, size_t messageSize, const uint8_t rnd[32], uint8_t* signature) {
    return signWith(level, sk, prefix, prefixSize, message, messageSize, nullptr, rnd, signature);
}

// The same from μ itself (64 bytes, SHAKE256(tr ‖ M', 64), computed elsewhere): FIPS 204's
// external μ.
bool mldsaSignMu(int level, const uint8_t* sk, const uint8_t mu[64], const uint8_t rnd[32], uint8_t* signature) {
    return signWith(level, sk, nullptr, 0, nullptr, 0, mu, rnd, signature);
}

// ML-DSA.Verify_internal (Algorithm 8) of M' = `prefix` ‖ `message`, or of the μ given.
static bool verifyWith(int level, const uint8_t* pk, const uint8_t* prefix, size_t prefixSize, const uint8_t* message, size_t messageSize,
                       const uint8_t* givenMu, const uint8_t* signature, size_t signatureSize) {
    const Params p = paramsOf(level);
    if (signatureSize != mldsaSignatureSize(level)) return false;
    PublicKey key;
    pkDecode(p, pk, key);
    const size_t cSize = size_t(p.lambda / 4);
    const int bits = p.gamma1Bits();
    Poly z[7], hint[8];
    const uint8_t* at = signature + cSize;
    for (int j = 0; j < p.l; j++, at += 32 * bits) bitUnpack(at, p.gamma1 - 1, p.gamma1, bits, z[j]);
    if (!hintUnpack(p, at, hint)) return false;
    if (pastBound(z, p.l, p.gamma1 - uint32_t(p.beta())) != 0) return false;
    std::vector<Poly> a(size_t(p.k * p.l));
    expandA(p, key.rho, a.data());
    uint8_t mu[64];
    if (givenMu != nullptr) {
        std::memcpy(mu, givenMu, 64);
    } else {
        uint8_t tr[64];
        h(tr, 64, {{pk, mldsaPublicKeySize(level)}});
        h(mu, 64, {{tr, 64}, {prefix, prefixSize}, {message, messageSize}});
    }
    Poly c;
    sampleInBall(p, signature, c);
    ntt(c);
    for (int j = 0; j < p.l; j++) ntt(z[j]);
    // w'Approx = NTT⁻¹(Â ∘ ẑ - ĉ ∘ NTT(t1 · 2^d)), w1' = UseHint(h, w'Approx).
    Poly w1[8];
    for (int i = 0; i < p.k; i++) {
        Poly t{}, t1 = key.t1[i];
        for (int j = 0; j < p.l; j++) multiplyAdd(t, a[size_t(i * p.l + j)], z[j]);
        for (int n = 0; n < kN; n++) t1.c[n] = t1.c[n] << kD;  // below q: t1 < 2^10
        ntt(t1);
        for (int n = 0; n < kN; n++) t.c[n] = subq(t.c[n], mulq(c.c[n], t1.c[n]));
        inverseNtt(t);
        for (int n = 0; n < kN; n++) w1[i].c[n] = useHint(p, hint[i].c[n], t.c[n]);
    }
    std::vector<uint8_t> w1Bytes(size_t(32 * p.k * p.w1Bits()));
    w1Encode(p, w1, w1Bytes.data());
    uint8_t cAgain[64];
    h(cAgain, cSize, {{mu, 64}, {w1Bytes.data(), w1Bytes.size()}});
    return equal(cAgain, signature, cSize);
}

bool mldsaVerify(int level, const uint8_t* pk, const uint8_t* prefix, size_t prefixSize, const uint8_t* message, size_t messageSize, const uint8_t* signature, size_t signatureSize) {
    return verifyWith(level, pk, prefix, prefixSize, message, messageSize, nullptr, signature, signatureSize);
}

// The same for μ itself, as for mldsaSignMu.
bool mldsaVerifyMu(int level, const uint8_t* pk, const uint8_t mu[64], const uint8_t* signature, size_t signatureSize) {
    return verifyWith(level, pk, nullptr, 0, nullptr, 0, mu, signature, signatureSize);
}

}  // namespace crypto
}  // namespace ww
