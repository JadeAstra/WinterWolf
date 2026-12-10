#pragma once

#include <cstdint>
#include <cstring>

// WinterWolf's own math functions (o-complex-linux): the same bits on every system and every
// processor, where each system's C library gives its own last digit. Each is within an ulp of
// the true value, almost always the nearest double (tools/fmath/check.py measures them against
// Python's decimal). Special values (NaN, infinities, zeros and their signs) as C's Annex F
// asks. Built of nothing but +, -, *, / and sqrt, with no multiply and add fused into one step
// (src/fmath.cpp turns that off), so x86-64 and ARM64 give the same. All of them are
// WinterWolf's own; other libraries are only what they are measured against.
namespace ww::fmath {

double sin(double x);
double cos(double x);
double tan(double x);
double asin(double x);
double acos(double x);
double atan(double x);
double atan2(double y, double x);

double exp(double x);
double expm1(double x);
double log(double x);      // the natural logarithm
double log2(double x);     // exact at powers of 2
double log10(double x);    // exact at powers of 10
double log1p(double x);
double logBase(double x, double base);  // ln x / ln base, worked out as one

double sinh(double x);
double cosh(double x);
double tanh(double x);
double asinh(double x);
double acosh(double x);
double atanh(double x);

double pow(double x, double y);
double hypot(double x, double y);
// For Complex (src/std/complex.ww): ln sqrt(x^2 + y^2) (log10 with base10), its digits kept
// where x^2 + y^2 is near 1; atan2(y, x) / ln 10, rounded once from atan2's; and 1 - x^2 - y^2,
// rounded once (nearly), its digits kept where it is near 0.
double logHypot(double x, double y, bool base10 = false);
double argBase10(double x, double y);
double oneLessSquares(double x, double y);

// plans/math-plan.html (0.9.5078): what Snippy's math computed by itself, now ww's.
double cbrt(double x);                         // the nearest float; an exact cube's root exactly
double gamma(double x);                        // Stirling's series; NaN at 0 > whole x, ±inf at ±0
double lnGamma(double x);                      // ln |gamma(x)|; inf at 0 >= whole x
double erf(double x);                          // the nearest float
double erfc(double x);                         // 1 - erf(x), the nearest float
double fma(double a, double b, double c);      // a * b + c rounded once
double ieeeRemainder(double x, double y);      // x - n y, n the whole number nearest x / y, ties to even
double hypot(const double* values, size_t count);  // the length of a vector, the nearest float

// x × 2^e, rounded once (only where the result is subnormal or past the largest float does it
// round at all); NaN, infinities and zeros as they are. C's ldexp, Java's Math.scalb.
double ldexp(double x, int64_t e);
// x as m × 2^e with 0.5 <= |m| < 1, m's sign x's; e is set. 0, NaN and infinities are given back
// as they are with e 0. C's frexp: exact, subnormals too.
double frexp(double x, int64_t& e);

// A float's bits as a program may see them (written as bytes, hashed, compared by an atomic):
// every NaN the one quiet NaN, 0x7FF8000000000000 (0x7FC00000 for 32 bits), whatever made it.
// x86 and ARM make NaNs with other bits (0.0 / 0.0 has its sign set on x86 and not on ARM), and
// the arithmetic is left to the processor; where the bits come out, they are made the same.
inline uint64_t canonicalBits(double d) {
    if (d != d) return 0x7FF8000000000000ull;
    uint64_t bits;
    std::memcpy(&bits, &d, sizeof bits);
    return bits;
}

inline uint32_t canonicalBits(float f) {
    if (f != f) return 0x7FC00000u;
    uint32_t bits;
    std::memcpy(&bits, &f, sizeof bits);
    return bits;
}

}  // namespace ww::fmath
