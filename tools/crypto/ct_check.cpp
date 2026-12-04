// A timing test of the primitives in src/crypto (networking plan, part 2), in the way of dudect
// (Reparaz, Balasch, Verbauwhede, "Dude, is my code constant time?", 2017): each primitive is
// timed many times on inputs of two classes, a fixed secret and a random one, taken in random
// order, and Welch's t-test asks whether the two classes' times differ. |t| above 4.5 says they
// may (a leak to look for); below it, no difference was found in that many runs. The times are
// cropped at several percentiles too, as dudect does, so that the noise of the machine's other
// work in the slow tail does not hide a difference in the body.
//
// Built against the primitives alone (no VM), with the processor's instructions and without:
//
//   clang++ -O2 -std=c++17 -I src tools/crypto/ct_check.cpp src/crypto/{common,sha2,sha3,mac,argon2,aes_gcm,tls_cbc,chacha_poly,curve25519,ec,rsa,legacy,mlkem}.cpp -o ct_check
//   ./ct_check [runs]

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <random>
#include <string>
#include <vector>

#include <x86intrin.h>

#include "crypto/crypto.h"

using namespace ww::crypto;

// The system's secure random numbers, which src/crypto/random.cpp gives ww: here, for RSA's salts and
// primes only, a stand-in.
namespace ww {
bool secureRandomFill(uint8_t* out, size_t size) {
    static std::mt19937_64 made(7);
    for (size_t i = 0; i < size; i++) out[i] = static_cast<uint8_t>(made());
    return true;
}
}  // namespace ww

namespace {

std::mt19937_64 chance(20261120);

void randomBytes(uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; i++) p[i] = static_cast<uint8_t>(chance());
}

struct Welch {
    double n[2] = {0, 0}, mean[2] = {0, 0}, m2[2] = {0, 0};
    void add(int cls, double x) {
        n[cls]++;
        const double d = x - mean[cls];
        mean[cls] += d / n[cls];
        m2[cls] += d * (x - mean[cls]);
    }
    double t() const {
        const double v0 = m2[0] / (n[0] - 1), v1 = m2[1] / (n[1] - 1);
        return (mean[0] - mean[1]) / std::sqrt(v0 / n[0] + v1 / n[1]);
    }
};

// `prepare(cls, i)` makes the i-th input of its class, untimed; `run(i)` is timed.
double measure(const char* name, size_t runs, const std::function<void(int, size_t)>& prepare, const std::function<void(size_t)>& run) {
    std::vector<int> classes(runs);
    std::vector<uint64_t> times(runs);
    for (size_t i = 0; i < runs; i++) {
        classes[i] = static_cast<int>(chance() & 1);
        prepare(classes[i], i);
    }
    for (size_t i = 0; i < runs / 20; i++) run(i);  // warm the caches and the branch predictors
    for (size_t i = 0; i < runs; i++) {
        unsigned aux;
        const uint64_t start = __rdtscp(&aux);
        run(i);
        const uint64_t end = __rdtscp(&aux);
        times[i] = end - start;
    }
    std::vector<uint64_t> sorted = times;
    std::sort(sorted.begin(), sorted.end());
    double worst = 0;
    std::string detail;
    for (double keep : {1.0, 0.9, 0.75, 0.5}) {
        const uint64_t limit = sorted[static_cast<size_t>((runs - 1) * keep)];
        Welch w;
        for (size_t i = 0; i < runs; i++)
            if (times[i] <= limit) w.add(classes[i], static_cast<double>(times[i]));
        const double t = w.t();
        if (std::fabs(t) > std::fabs(worst)) worst = t;
        char part[64];
        std::snprintf(part, sizeof part, " %3.0f%%: %6.2f", keep * 100, t);
        detail += part;
    }
    std::printf("%-44s |t| at most %5.2f  %s  (median %llu cycles)%s\n", name, std::fabs(worst), std::fabs(worst) > 4.5 ? "LOOK" : "ok  ",
                static_cast<unsigned long long>(sorted[runs / 2]), detail.c_str());
    return std::fabs(worst);
}

}  // namespace

int main(int argc, char** argv) {
    const size_t runs = argc > 1 ? std::strtoull(argv[1], nullptr, 10) : 400000;
    std::printf("%zu runs each; the processor has AES-NI %d, PCLMULQDQ %d, SHA %d\n", runs, cpu().aes, cpu().clmul, cpu().sha);
    double worst = 0;
    std::vector<std::vector<uint8_t>> in(runs, std::vector<uint8_t>(64));
    std::vector<std::vector<uint8_t>> keys(runs, std::vector<uint8_t>(32));
    uint8_t out[128], tag[16];
    uint8_t key[32], nonce[12] = {};
    randomBytes(key, 32);
    // Class 0: zeros, the fixed input; class 1: random.
    auto data = [&](int cls, size_t i) {
        if (cls == 0) std::fill(in[i].begin(), in[i].end(), 0);
        else randomBytes(in[i].data(), in[i].size());
    };
    auto secretKey = [&](int cls, size_t i) {
        if (cls == 0) std::fill(keys[i].begin(), keys[i].end(), 0);
        else randomBytes(keys[i].data(), keys[i].size());
    };

    for (int pass = 0; pass < 2; pass++) {
        setPortable(pass == 1);
        const char* way = pass == 1 ? "portable" : "instructions";
        std::printf("-- %s\n", way);
        const Aes aes(key, 32);
        std::unique_ptr<Aead> gcm = newAesGcm(key, 32), chacha = newChaCha20Poly1305(key, 32);
        std::string label;
        auto named = [&](const char* what) {
            label = std::string(what) + " (" + way + ")";
            return label.c_str();
        };
        worst = std::max(worst, measure(named("AES-256 block, the data"), runs, data, [&](size_t i) { aes.encrypt(in[i].data(), out); }));
        worst = std::max(worst, measure(named("AES key schedule, the key"), runs / 4, secretKey, [&](size_t i) { Aes made(keys[i].data(), 32); }));
        worst = std::max(worst, measure(named("AES-256-GCM seal of 64 bytes, the data"), runs / 2, data,
                                        [&](size_t i) { gcm->seal(nonce, 12, nullptr, 0, in[i].data(), 64, out, tag); }));
        worst = std::max(worst, measure(named("SHA-256 of 64 bytes, the data"), runs, data, [&](size_t i) {
            std::unique_ptr<Hash> h = newHash(HashKind::Sha256);
            h->update(in[i].data(), 64);
            h->finish(out);
        }));
        // TLS 1.2's CBC records (the projects' needs plan, part 9): opening one of 320 bytes behind
        // its IV, for each MAC, with the padding at its shortest against a random length (and the
        // longest), a good padding against a bad one, a bad padding against a bad MAC.
        for (HashKind kind : {HashKind::Sha1, HashKind::Sha256, HashKind::Sha384}) {
            const size_t macSize = kind == HashKind::Sha1 ? 20 : kind == HashKind::Sha256 ? 32 : 48;
            const char* macName = kind == HashKind::Sha1 ? "SHA-1" : kind == HashKind::Sha256 ? "SHA-256" : "SHA-384";
            uint8_t macKey[48];
            randomBytes(macKey, sizeof macKey);
            const uint8_t header[11] = {0, 0, 0, 0, 0, 0, 0, 7, 23, 3, 3};
            const TlsCbc cbc(key, 32, kind, macKey);
            const size_t length = 320;
            std::vector<std::vector<uint8_t>> records(runs / 4, std::vector<uint8_t>(16 + length));
            std::vector<uint8_t> opened(length);
            // A record made by hand with `padding` bytes of padding, the padding or the MAC spoilt.
            auto make = [&](size_t i, size_t padding, bool badPadding, bool badMac) {
                uint8_t* rec = records[i].data();
                uint8_t* body = rec + 16;
                const size_t data = length - macSize - padding - 1;
                randomBytes(rec, 16 + data);
                std::unique_ptr<Hash> h = kind == HashKind::Sha1 ? newLegacyHash(kind) : newHash(kind);
                Hmac m(*h, macKey, macSize);
                const uint8_t prefix[13] = {0, 0, 0, 0, 0, 0, 0, 7, 23, 3, 3, uint8_t(data >> 8), uint8_t(data)};
                m.update(prefix, 13);
                m.update(body, data);
                m.finish(body + data);
                if (badMac) body[data] ^= 1;
                for (size_t k = 0; k <= padding; k++) body[data + macSize + k] = uint8_t(padding);
                if (badPadding) body[data + macSize] ^= 1;
                const Aes aes(key, 32);
                const uint8_t* chain = rec;
                for (size_t at = 0; at < length; at += 16) {
                    for (size_t k = 0; k < 16; k++) body[at + k] ^= chain[k];
                    aes.encrypt(body + at, body + at);
                    chain = body + at;
                }
            };
            auto open = [&](size_t i) {
                volatile long long got = cbc.open(header, records[i].data(), 16 + length, opened.data());
                (void)got;
            };
            char name[96];
            std::snprintf(name, sizeof name, "TLS CBC open, %s: padding 0 or 1-255", macName);
            worst = std::max(worst, measure(named(name), runs / 4, [&](int cls, size_t i) { make(i, cls == 0 ? 0 : 1 + chance() % 255, false, false); }, open));
            std::snprintf(name, sizeof name, "TLS CBC open, %s: padding 0 or 255", macName);
            worst = std::max(worst, measure(named(name), runs / 4, [&](int cls, size_t i) { make(i, cls == 0 ? 0 : 255, false, false); }, open));
            std::snprintf(name, sizeof name, "TLS CBC open, %s: padding good or bad", macName);
            worst = std::max(worst, measure(named(name), runs / 4, [&](int cls, size_t i) { make(i, 1 + chance() % 255, cls == 1, false); }, open));
            std::snprintf(name, sizeof name, "TLS CBC open, %s: bad padding or bad MAC", macName);
            worst = std::max(worst, measure(named(name), runs / 4, [&](int cls, size_t i) { make(i, 1 + chance() % 255, cls == 0, cls == 1); }, open));
        }
        if (pass == 1) continue;  // what follows has no instructions of the processor's
        // Public keys (part 3): the secret scalar or seed fixed or random.
        worst = std::max(worst, measure("X25519, the private key", runs / 8, secretKey, [&](size_t i) { x25519(out, keys[i].data(), key); }));
        worst = std::max(worst, measure("Ed25519 sign, the seed", runs / 16, secretKey, [&](size_t i) { ed25519Sign(out, keys[i].data(), in[0].data(), 32); }));
        uint8_t point[65];
        {
            uint8_t d[32];
            randomBytes(d, 32);
            d[0] = 1;
            p256Public(point, d);
        }
        // A P-256 key below n: the fixed class 1 (not 0, which is no key), the random one top-bit clear.
        auto p256Key = [&](int cls, size_t i) {
            secretKey(cls, i);
            if (cls == 0) keys[i][31] = 1;
            keys[i][0] &= 0x7F;
        };
        worst = std::max(worst, measure("P-256 ECDH, the private key", runs / 32, p256Key, [&](size_t i) { p256Ecdh(out, keys[i].data(), point); }));
        std::unique_ptr<Hash> sha = newHash(HashKind::Sha256);
        worst = std::max(worst, measure("P-256 ECDSA sign, the private key", runs / 32, p256Key,
                                        [&](size_t i) { p256Sign(out, out + 32, keys[i].data(), in[0].data(), 32, *sha); }));
        static RsaKey rsaKey;
        static bool made = false;
        std::string why;
        if (!made) made = rsaGenerate(2048, 65537, rsaKey, why);
        worst = std::max(worst, measure("RSA-2048 sign (PKCS#1, CRT), the message", runs / 400, data, [&](size_t i) {
            std::vector<uint8_t> signature;
            std::string failure;
            rsaSign(rsaKey, HashKind::Sha256, in[i].data(), 64, false, 0, HashKind::Sha256, signature, failure);
        }));
        // ML-KEM-768 (the projects' needs plan, part 6). Decapsulation of a good ciphertext against
        // one that implicit rejection answers (what a forger probes); key generation and
        // encapsulation with their secret (sigma, the message) fixed or random.
        {
            const int k = 3;
            std::vector<uint8_t> ek(mlkemEncapsulationKeySize(k)), dk(mlkemDecapsulationKeySize(k)), good(mlkemCiphertextSize(k));
            uint8_t d[32], z[32], m[32], secret[32];
            randomBytes(d, 32);
            randomBytes(z, 32);
            randomBytes(m, 32);
            mlkemKeyGen(k, d, z, ek.data(), dk.data());
            mlkemEncaps(k, ek.data(), m, secret, good.data());
            const size_t n = runs / 16;
            std::vector<std::vector<uint8_t>> cts(n, std::vector<uint8_t>(good.size()));
            auto goodOrForged = [&](int cls, size_t i) {
                cts[i] = good;
                if (cls == 1) randomBytes(cts[i].data(), cts[i].size());
            };
            worst = std::max(worst, measure("ML-KEM-768 decaps, good or rejected", n, goodOrForged,
                                            [&](size_t i) { mlkemDecaps(k, dk.data(), cts[i].data(), out); }));
            std::vector<uint8_t> ek2(ek.size()), dk2(dk.size()), c2(good.size());
            // Key generation with ρ held: d makes ρ as well as σ, and ρ is public (in the
            // encapsulation key), with SampleNTT's rejection sampling taking a time that follows it
            // by design; a fixed d against a random one differs by that alone (|t| in the hundreds,
            // 2026-12-04). σ, the secret, fixed or random.
            worst = std::max(worst, measure("ML-KEM-768 key generation, sigma (rho held)", n, secretKey,
                                            [&](size_t i) { mlkemPkeKeyGen(k, d, keys[i].data(), ek2.data(), dk2.data()); }));
            worst = std::max(worst, measure("ML-KEM-768 encaps, the message", n, secretKey,
                                            [&](size_t i) { mlkemEncaps(k, ek.data(), keys[i].data(), out, c2.data()); }));
        }
        worst = std::max(worst, measure("ChaCha20-Poly1305 seal of 64 bytes, the key", runs / 4, secretKey, [&](size_t i) {
            std::unique_ptr<Aead> c = newChaCha20Poly1305(keys[i].data(), 32);
            c->seal(nonce, 12, nullptr, 0, in[0].data(), 64, out, tag);
        }));
        worst = std::max(worst, measure("ChaCha20-Poly1305 seal of 64 bytes, the data", runs, data,
                                        [&](size_t i) { chacha->seal(nonce, 12, nullptr, 0, in[i].data(), 64, out, tag); }));
        worst = std::max(worst, measure("SHA-512 of 64 bytes, the data", runs, data, [&](size_t i) {
            std::unique_ptr<Hash> h = newHash(HashKind::Sha512);
            h->update(in[i].data(), 64);
            h->finish(out);
        }));
        worst = std::max(worst, measure("SHA3-256 of 64 bytes, the data", runs, data, [&](size_t i) {
            std::unique_ptr<Hash> h = newHash(HashKind::Sha3_256);
            h->update(in[i].data(), 64);
            h->finish(out);
        }));
        worst = std::max(worst, measure("HMAC-SHA256, the key", runs / 4, secretKey, [&](size_t i) {
            std::unique_ptr<Hash> h = newHash(HashKind::Sha256);
            Hmac m(*h, keys[i].data(), 32);
            m.update(in[0].data(), 16);
            m.finish(out);
        }));
        worst = std::max(worst, measure("BLAKE2b of 64 bytes, the data", runs, data, [&](size_t i) { blake2b(out, 64, in[i].data(), 64); }));
        // Comparing: equal against unequal at the first byte; and a tag wrong at its first byte
        // against one wrong at its last.
        uint8_t reference[32];
        randomBytes(reference, 32);
        auto nearly = [&](int cls, size_t i) {
            std::copy(reference, reference + 32, in[i].begin());
            if (cls == 0) in[i][0] ^= 1;
        };
        worst = std::max(worst, measure("equal(32 bytes), equal or not at byte 0", runs, nearly,
                                        [&](size_t i) { volatile bool same = equal(in[i].data(), reference, 32); (void)same; }));
        uint8_t sealed[64], goodTag[16];
        chacha->seal(nonce, 12, nullptr, 0, reference, 32, sealed, goodTag);
        std::vector<std::vector<uint8_t>> tags(runs, std::vector<uint8_t>(16));
        auto wrongTag = [&](int cls, size_t i) {
            std::copy(goodTag, goodTag + 16, tags[i].begin());
            tags[i][cls == 0 ? 0 : 15] ^= 1;
        };
        worst = std::max(worst, measure("ChaCha20-Poly1305 open, tag wrong at 0 or 15", runs / 2, wrongTag,
                                        [&](size_t i) { chacha->open(nonce, 12, nullptr, 0, sealed, 32, tags[i].data(), out); }));
        gcm->seal(nonce, 12, nullptr, 0, reference, 32, sealed, goodTag);
        worst = std::max(worst, measure("AES-256-GCM open, tag wrong at 0 or 15", runs / 2, wrongTag,
                                        [&](size_t i) { gcm->open(nonce, 12, nullptr, 0, sealed, 32, tags[i].data(), out); }));
    }
    std::printf("largest |t|: %.2f%s\n", worst, worst > 4.5 ? " (look at the lines marked LOOK)" : "");
    // A control: a comparison that stops at the first difference, which this test must find.
    uint8_t reference[32];
    randomBytes(reference, 32);
    auto nearly = [&](int cls, size_t i) {
        std::copy(reference, reference + 32, in[i].begin());
        if (cls == 0) in[i][0] ^= 1;
    };
    measure("control: a comparison that stops early (must LOOK)", runs, nearly, [&](size_t i) {
        volatile bool same = true;
        for (size_t k = 0; k < 32; k++)
            if (in[i][k] != reference[k]) {
                same = false;
                break;
            }
        (void)same;
    });
    return 0;
}
