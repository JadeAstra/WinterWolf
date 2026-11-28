// The SSE2 intrinsics steps.cpp's loop templates use, for a processor without them (ARM64,
// emitter plan part 5): each lane by lane in plain C++, giving to the bit what x86 gives (maxpd
// and minpd picking as their comparisons do, NaN included; cvttpd2dq's 0x80000000 for a NaN or a
// number out of range; the shifts past their width zero or the sign). What the templates compute
// is then the same on both processors, as the VM's answers are. The compiler makes vector code of
// most of these where it can.
#pragma once

#include <cmath>
#include <cstdint>
#include <cstring>

namespace ww::native::sse {

template <int Kind>
struct Vec128 {
    alignas(16) uint8_t b[16];
};
using m128i = Vec128<0>;
using m128d = Vec128<1>;
using m128 = Vec128<2>;

template <typename T, typename V>
inline void lanes(const V& v, T (&out)[16 / sizeof(T)]) {
    std::memcpy(out, v.b, 16);
}
template <typename V, typename T>
inline V make(const T (&in)[16 / sizeof(T)]) {
    V v;
    std::memcpy(v.b, in, 16);
    return v;
}
template <typename To, typename From>
inline To cast(const From& f) {
    To t;
    std::memcpy(t.b, f.b, 16);
    return t;
}
inline uint64_t dbits(double d) {
    uint64_t u;
    std::memcpy(&u, &d, 8);
    return u;
}
inline double bitsd(uint64_t u) {
    double d;
    std::memcpy(&d, &u, 8);
    return d;
}

// ---- Doubles ----
inline m128d set1_pd(double x) { return make<m128d>({x, x}); }
inline m128d set_pd(double hi, double lo) { return make<m128d>({lo, hi}); }
inline m128d setzero_pd() { return make<m128d>({0.0, 0.0}); }
inline m128d set_sd(double x) { return make<m128d>({x, 0.0}); }
inline double cvtsd_f64(m128d v) {
    double l[2];
    lanes(v, l);
    return l[0];
}
inline m128d loadu_pd(const double* p) {
    m128d v;
    std::memcpy(v.b, p, 16);
    return v;
}
inline void storeu_pd(double* p, m128d v) { std::memcpy(p, v.b, 16); }
template <typename F>
inline m128d each(m128d a, m128d b, F f) {
    double x[2], y[2];
    lanes(a, x), lanes(b, y);
    return make<m128d>({f(x[0], y[0]), f(x[1], y[1])});
}
inline m128d mul_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return x * y; }); }
inline m128d add_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return x + y; }); }
inline m128d div_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return x / y; }); }
// maxpd: the first where it is greater, else the second (a NaN on either side gives the second).
inline m128d max_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return x > y ? x : y; }); }
inline m128d min_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return x < y ? x : y; }); }
inline m128d cmpunord_pd(m128d a, m128d b) {
    return each(a, b, [](double x, double y) { return bitsd(std::isnan(x) || std::isnan(y) ? ~uint64_t{0} : 0); });
}
inline m128d cmpge_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return bitsd(x >= y ? ~uint64_t{0} : 0); }); }
inline m128d or_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return bitsd(dbits(x) | dbits(y)); }); }
inline m128d and_pd(m128d a, m128d b) { return each(a, b, [](double x, double y) { return bitsd(dbits(x) & dbits(y)); }); }
inline int movemask_pd(m128d v) {
    uint64_t l[2];
    lanes(v, l);
    return static_cast<int>((l[0] >> 63) | (l[1] >> 63) << 1);
}
inline m128d unpacklo_pd(m128d a, m128d b) {
    double x[2], y[2];
    lanes(a, x), lanes(b, y);
    return make<m128d>({x[0], y[0]});
}
inline m128d unpackhi_pd(m128d a, m128d b) {
    double x[2], y[2];
    lanes(a, x), lanes(b, y);
    return make<m128d>({x[1], y[1]});
}
inline m128d sqrt_sd(m128d a, m128d b) {
    double x[2], y[2];
    lanes(a, x), lanes(b, y);
    return make<m128d>({std::sqrt(y[0]), x[1]});
}
// cvtdq2pd: the low two ints made doubles.
inline m128d cvtepi32_pd(m128i v) {
    int32_t l[4];
    lanes(v, l);
    return make<m128d>({static_cast<double>(l[0]), static_cast<double>(l[1])});
}
// cvttpd2dq: each double cut toward 0 to an int, 0x80000000 where it is a NaN or does not fit; the
// high two lanes 0.
inline int32_t cutToInt32(double d) {
    if (!(d > -2147483649.0 && d < 2147483648.0)) return INT32_MIN;
    return static_cast<int32_t>(d);
}
inline m128i cvttpd_epi32(m128d v) {
    double l[2];
    lanes(v, l);
    return make<m128i>({cutToInt32(l[0]), cutToInt32(l[1]), int32_t{0}, int32_t{0}});
}

// ---- Whole numbers ----
inline m128i setzero_si128() { return make<m128i>({uint64_t{0}, uint64_t{0}}); }
inline m128i set1_epi32(int32_t x) { return make<m128i>({x, x, x, x}); }
inline m128i set_epi64x(int64_t hi, int64_t lo) { return make<m128i>({lo, hi}); }
inline m128i setr_epi16(int16_t a, int16_t b, int16_t c, int16_t d, int16_t e, int16_t f, int16_t g, int16_t h) {
    return make<m128i>({a, b, c, d, e, f, g, h});
}
inline m128i cvtsi32_si128(int32_t x) { return make<m128i>({x, int32_t{0}, int32_t{0}, int32_t{0}}); }
inline m128i loadu_si128(const m128i* p) {
    m128i v;
    std::memcpy(v.b, p, 16);
    return v;
}
inline m128i loadl_epi64(const m128i* p) {
    m128i v{};
    std::memcpy(v.b, p, 8);
    return v;
}
inline void storeu_si128(m128i* p, m128i v) { std::memcpy(p, v.b, 16); }
inline void store_si128(m128i* p, m128i v) { std::memcpy(p, v.b, 16); }
inline void stream_si128(m128i* p, m128i v) { std::memcpy(p, v.b, 16); }
inline void storel_epi64(m128i* p, m128i v) { std::memcpy(p, v.b, 8); }
inline void sfence() {}
inline m128i or_si128(m128i a, m128i b) {
    uint64_t x[2], y[2];
    lanes(a, x), lanes(b, y);
    return make<m128i>({x[0] | y[0], x[1] | y[1]});
}
inline m128i and_si128(m128i a, m128i b) {
    uint64_t x[2], y[2];
    lanes(a, x), lanes(b, y);
    return make<m128i>({x[0] & y[0], x[1] & y[1]});
}
inline m128i slli_epi32(m128i v, int n) {
    uint32_t l[4];
    lanes(v, l);
    for (uint32_t& x : l) x = n > 31 || n < 0 ? 0 : x << n;
    return make<m128i>(l);
}
inline m128i srli_epi32(m128i v, int n) {
    uint32_t l[4];
    lanes(v, l);
    for (uint32_t& x : l) x = n > 31 || n < 0 ? 0 : x >> n;
    return make<m128i>(l);
}
inline m128i slli_epi64(m128i v, int n) {
    uint64_t l[2];
    lanes(v, l);
    for (uint64_t& x : l) x = n > 63 || n < 0 ? 0 : x << n;
    return make<m128i>(l);
}
inline m128i srli_epi64(m128i v, int n) {
    uint64_t l[2];
    lanes(v, l);
    for (uint64_t& x : l) x = n > 63 || n < 0 ? 0 : x >> n;
    return make<m128i>(l);
}
// psrad by the count in the low 64 bits of `count`: past 31, each lane its sign.
inline m128i sra_epi32(m128i v, m128i count) {
    int32_t l[4];
    uint64_t c[2];
    lanes(v, l), lanes(count, c);
    const int n = c[0] > 31 ? 31 : static_cast<int>(c[0]);
    for (int32_t& x : l) x = x >> n;
    return make<m128i>(l);
}
// psrldq: the bytes moved n places toward the first, zeros after.
inline m128i srli_si128(m128i v, int n) {
    m128i out{};
    if (n < 16) std::memcpy(out.b, v.b + n, static_cast<size_t>(16 - n));
    return out;
}
inline m128i cmpeq_epi32(m128i a, m128i b) {
    uint32_t x[4], y[4];
    lanes(a, x), lanes(b, y);
    for (int k = 0; k < 4; k++) x[k] = x[k] == y[k] ? ~0u : 0u;
    return make<m128i>(x);
}
inline m128i add_epi32(m128i a, m128i b) {
    uint32_t x[4], y[4];
    lanes(a, x), lanes(b, y);
    for (int k = 0; k < 4; k++) x[k] += y[k];
    return make<m128i>(x);
}
inline m128i subs_epu8(m128i a, m128i b) {
    m128i out;
    for (int k = 0; k < 16; k++) out.b[k] = a.b[k] > b.b[k] ? static_cast<uint8_t>(a.b[k] - b.b[k]) : 0;
    return out;
}
inline m128i max_epu8(m128i a, m128i b) {
    m128i out;
    for (int k = 0; k < 16; k++) out.b[k] = a.b[k] > b.b[k] ? a.b[k] : b.b[k];
    return out;
}
// pmaddwd: each pair of signed 16-bit products added into a 32-bit lane (wrapping, as x86's).
inline m128i madd_epi16(m128i a, m128i b) {
    int16_t x[8], y[8];
    lanes(a, x), lanes(b, y);
    uint32_t out[4];
    for (int k = 0; k < 4; k++)
        out[k] = static_cast<uint32_t>(int32_t{x[2 * k]} * y[2 * k]) + static_cast<uint32_t>(int32_t{x[2 * k + 1]} * y[2 * k + 1]);
    return make<m128i>(out);
}
// pmuludq: lanes 0 and 2, unsigned, multiplied into 64 bits.
inline m128i mul_epu32(m128i a, m128i b) {
    uint32_t x[4], y[4];
    lanes(a, x), lanes(b, y);
    return make<m128i>({uint64_t{x[0]} * y[0], uint64_t{x[2]} * y[2]});
}
inline m128i shuffle_epi32(m128i v, int imm) {
    uint32_t l[4];
    lanes(v, l);
    return make<m128i>({l[imm & 3], l[(imm >> 2) & 3], l[(imm >> 4) & 3], l[(imm >> 6) & 3]});
}
template <typename T>
inline m128i unpackLo(m128i a, m128i b) {
    constexpr int n = 16 / sizeof(T);
    T x[n], y[n], out[n];
    lanes(a, x), lanes(b, y);
    for (int k = 0; k < n / 2; k++) out[2 * k] = x[k], out[2 * k + 1] = y[k];
    return make<m128i>(out);
}
template <typename T>
inline m128i unpackHi(m128i a, m128i b) {
    constexpr int n = 16 / sizeof(T);
    T x[n], y[n], out[n];
    lanes(a, x), lanes(b, y);
    for (int k = 0; k < n / 2; k++) out[2 * k] = x[n / 2 + k], out[2 * k + 1] = y[n / 2 + k];
    return make<m128i>(out);
}
inline m128i unpacklo_epi8(m128i a, m128i b) { return unpackLo<uint8_t>(a, b); }
inline m128i unpackhi_epi8(m128i a, m128i b) { return unpackHi<uint8_t>(a, b); }
inline m128i unpacklo_epi16(m128i a, m128i b) { return unpackLo<uint16_t>(a, b); }
inline m128i unpackhi_epi16(m128i a, m128i b) { return unpackHi<uint16_t>(a, b); }
inline m128i unpacklo_epi32(m128i a, m128i b) { return unpackLo<uint32_t>(a, b); }
inline m128i unpackhi_epi32(m128i a, m128i b) { return unpackHi<uint32_t>(a, b); }
inline m128i unpacklo_epi64(m128i a, m128i b) { return unpackLo<uint64_t>(a, b); }

// ---- Floats of 32 bits (only as bits here) ----
inline m128 castsi128_ps(m128i v) { return cast<m128>(v); }
inline m128i castps_si128(m128 v) { return cast<m128i>(v); }
inline int movemask_ps(m128 v) {
    uint32_t l[4];
    lanes(v, l);
    return static_cast<int>((l[0] >> 31) | (l[1] >> 31) << 1 | (l[2] >> 31) << 2 | (l[3] >> 31) << 3);
}
inline m128 shuffle_ps(m128 a, m128 b, int imm) {
    uint32_t x[4], y[4];
    lanes(a, x), lanes(b, y);
    return make<m128>({x[imm & 3], x[(imm >> 2) & 3], y[(imm >> 4) & 3], y[(imm >> 6) & 3]});
}

}  // namespace ww::native::sse

// steps.cpp's names for them, as <emmintrin.h> gives them.
using __m128i = ww::native::sse::m128i;
using __m128d = ww::native::sse::m128d;
using __m128 = ww::native::sse::m128;
#define _MM_SHUFFLE(z, y, x, w) (((z) << 6) | ((y) << 4) | ((x) << 2) | (w))
#define WW_SSE_NAME(n) ww::native::sse::n
#define _mm_set1_pd WW_SSE_NAME(set1_pd)
#define _mm_set_pd WW_SSE_NAME(set_pd)
#define _mm_setzero_pd WW_SSE_NAME(setzero_pd)
#define _mm_set_sd WW_SSE_NAME(set_sd)
#define _mm_cvtsd_f64 WW_SSE_NAME(cvtsd_f64)
#define _mm_loadu_pd WW_SSE_NAME(loadu_pd)
#define _mm_storeu_pd WW_SSE_NAME(storeu_pd)
#define _mm_mul_pd WW_SSE_NAME(mul_pd)
#define _mm_add_pd WW_SSE_NAME(add_pd)
#define _mm_div_pd WW_SSE_NAME(div_pd)
#define _mm_max_pd WW_SSE_NAME(max_pd)
#define _mm_min_pd WW_SSE_NAME(min_pd)
#define _mm_cmpunord_pd WW_SSE_NAME(cmpunord_pd)
#define _mm_cmpge_pd WW_SSE_NAME(cmpge_pd)
#define _mm_or_pd WW_SSE_NAME(or_pd)
#define _mm_and_pd WW_SSE_NAME(and_pd)
#define _mm_movemask_pd WW_SSE_NAME(movemask_pd)
#define _mm_unpacklo_pd WW_SSE_NAME(unpacklo_pd)
#define _mm_unpackhi_pd WW_SSE_NAME(unpackhi_pd)
#define _mm_sqrt_sd WW_SSE_NAME(sqrt_sd)
#define _mm_cvtepi32_pd WW_SSE_NAME(cvtepi32_pd)
#define _mm_cvttpd_epi32 WW_SSE_NAME(cvttpd_epi32)
#define _mm_setzero_si128 WW_SSE_NAME(setzero_si128)
#define _mm_set1_epi32 WW_SSE_NAME(set1_epi32)
#define _mm_set_epi64x WW_SSE_NAME(set_epi64x)
#define _mm_setr_epi16 WW_SSE_NAME(setr_epi16)
#define _mm_cvtsi32_si128 WW_SSE_NAME(cvtsi32_si128)
#define _mm_loadu_si128 WW_SSE_NAME(loadu_si128)
#define _mm_loadl_epi64 WW_SSE_NAME(loadl_epi64)
#define _mm_storeu_si128 WW_SSE_NAME(storeu_si128)
#define _mm_store_si128 WW_SSE_NAME(store_si128)
#define _mm_stream_si128 WW_SSE_NAME(stream_si128)
#define _mm_storel_epi64 WW_SSE_NAME(storel_epi64)
#define _mm_sfence WW_SSE_NAME(sfence)
#define _mm_or_si128 WW_SSE_NAME(or_si128)
#define _mm_and_si128 WW_SSE_NAME(and_si128)
#define _mm_slli_epi32 WW_SSE_NAME(slli_epi32)
#define _mm_srli_epi32 WW_SSE_NAME(srli_epi32)
#define _mm_slli_epi64 WW_SSE_NAME(slli_epi64)
#define _mm_srli_epi64 WW_SSE_NAME(srli_epi64)
#define _mm_sra_epi32 WW_SSE_NAME(sra_epi32)
#define _mm_srli_si128 WW_SSE_NAME(srli_si128)
#define _mm_cmpeq_epi32 WW_SSE_NAME(cmpeq_epi32)
#define _mm_add_epi32 WW_SSE_NAME(add_epi32)
#define _mm_subs_epu8 WW_SSE_NAME(subs_epu8)
#define _mm_max_epu8 WW_SSE_NAME(max_epu8)
#define _mm_madd_epi16 WW_SSE_NAME(madd_epi16)
#define _mm_mul_epu32 WW_SSE_NAME(mul_epu32)
#define _mm_shuffle_epi32 WW_SSE_NAME(shuffle_epi32)
#define _mm_unpacklo_epi8 WW_SSE_NAME(unpacklo_epi8)
#define _mm_unpackhi_epi8 WW_SSE_NAME(unpackhi_epi8)
#define _mm_unpacklo_epi16 WW_SSE_NAME(unpacklo_epi16)
#define _mm_unpackhi_epi16 WW_SSE_NAME(unpackhi_epi16)
#define _mm_unpacklo_epi32 WW_SSE_NAME(unpacklo_epi32)
#define _mm_unpackhi_epi32 WW_SSE_NAME(unpackhi_epi32)
#define _mm_unpacklo_epi64 WW_SSE_NAME(unpacklo_epi64)
#define _mm_castsi128_ps WW_SSE_NAME(castsi128_ps)
#define _mm_castps_si128 WW_SSE_NAME(castps_si128)
#define _mm_movemask_ps WW_SSE_NAME(movemask_ps)
#define _mm_shuffle_ps WW_SSE_NAME(shuffle_ps)
