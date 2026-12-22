// The part of src/fmath.cpp that rests on the exact product of two doubles, and that programs call most: exp, ln and pow. Compiled
// twice there (0.9.50384), WW_FUSED 0 and 1: with the product's rest found by Dekker's splitting, and by a fused multiply and add, on a
// processor that has one. Either way the rest is exact (away from the ends of a double's range, which none of these come near), so
// the results are the same to the bit; tests/own_math.ww holds both to the same sums. (Its functions renamed the second time, by macros:
// the two forms take the same DD, so a namespace would not keep them apart.)

// a x b as two doubles, exactly.
#if WW_FUSED
inline DD twoProd(double a, double b) {
    const double p = a * b;
    return {p, __builtin_fma(a, b, -p)};
}
#else
inline DD twoProd(double a, double b) {
    const double p = a * b;
    double ah, al, bh, bl;
    split(a, ah, al);
    split(b, bh, bl);
    return {p, ((ah * bh - p) + ah * bl + al * bh) + al * bl};
}
#endif

inline DD mul(DD a, DD b) {
    DD p = twoProd(a.hi, b.hi);
    p.lo += a.hi * b.lo + a.lo * b.hi;
    return quickTwoSum(p.hi, p.lo);
}

// e^(zh + zl) as 2^m times a value from about 0.99 to 2.02, for |zh| <= 746: z = n ln2/64 + r,
// |r| <= ln2/128, so e^z = 2^(n/64) e^r, 2^(n/64) = 2^m 2^(j/64) from the table, and e^r by
// its series to r^6 (what is left is under 2^-64 of it).
DD expCore(double zh, double zl, int& m) {
    const double dn = nearestInt(zh * kSixtyFourOverLn2);
    const int n = static_cast<int>(dn);
    const int j = n & 63;
    m = (n - j) / 64;
    // z - n ln2/64, the first two parts of ln2/64 times n exact, and z - n part1 exact (the two
    // are within a factor of 2 of each other).
    const double a = zh - dn * kLn2Over64Part1;
    DD r = twoSum(a, -dn * kLn2Over64Part2);
    r.lo += zl - dn * kLn2Over64Part3;
    r = quickTwoSum(r.hi, r.lo);
    const double x = r.hi;
    const double x2 = x * x;
    const double q = x2 * ((kInvFactorial[2] + x * kInvFactorial[3]) +
                           x2 * ((kInvFactorial[4] + x * kInvFactorial[5]) + x2 * kInvFactorial[6]));
    const DD p = quickTwoSum(x, r.lo + q);  // e^r - 1
    const DD t = kExp2Table[j];
    return add(t, mul(t, p));
}

// ln(1 + r) for |r| <= 2^-8 + a little, r as two doubles: its series to r^10 (what is left is
// under 2^-80 of it), r and r^2 / 2 kept exact.
DD log1pSmall(double rh, double rl) {
    const DD r2 = twoProd(rh, rh);
    // (Estrin's way: pairs worked out side by side, the chain of steps short.)
    const double a2 = r2.hi, a4 = a2 * a2;
    const double tail = rh * a2 *
                        (((1.0 / 3 - rh * 0.25) + a2 * (0.2 - rh * (1.0 / 6))) +
                         a4 * ((1.0 / 7 - rh * 0.125) + a2 * (1.0 / 9 - rh * 0.1)));
    DD s = twoSum(rh, -0.5 * r2.hi);
    s.lo += ((rl - 0.5 * r2.lo) - rh * rl) + tail;
    return quickTwoSum(s.hi, s.lo);
}

// ln x as two doubles, for x > 0 finite: x = 2^k m with 1 <= m < 2, F = 1 + j/128 the nearest
// to m, so ln x = k ln2 + ln F + ln(1 + (m - F) / F).
DD logCore(double x) {
    int k = 0;
    if (x < 0x1p-1022) {
        x *= 0x1p54;
        k = -54;
    }
    const uint64_t b = bitsOf(x);
    k += static_cast<int>((b >> 52) & 0x7FF) - 1023;
    const double m = fromBits((b & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull);
    const int j = static_cast<int>((m - 1.0) * 128.0 + 0.5);
    const double d = m - (1.0 + j / 128.0);  // exact
    // (m - F) / F as two doubles: d times 1/F from the table.
    const DD inverse = kLogInverseTable[j];
    DD q = twoProd(d, inverse.hi);
    q.lo += d * inverse.lo;
    q = quickTwoSum(q.hi, q.lo);
    const DD lp = log1pSmall(q.hi, q.lo);
    DD klog = twoProd(static_cast<double>(k), kLn2.hi);
    klog.lo += static_cast<double>(k) * kLn2.lo;
    return add(add(quickTwoSum(klog.hi, klog.lo), kLogTable[j]), lp);
}

// |x|^y for |x| = ax above 0 and finite, y finite and not 0, times `sign`.
double power(double ax, double y, double sign) {
    // |x|^y = e^(y ln|x|), y ln|x| as two doubles.
    const DD l = logCore(ax);
    const double zh = y * l.hi;
    if (zh > 710.0) return sign * kInf;
    if (zh < -746.0) return sign * 0.0;
    DD z = twoProd(y, l.hi);
    z.lo += y * l.lo;
    z = quickTwoSum(z.hi, z.lo);
    int m;
    const DD v = expCore(z.hi, z.lo, m);
    return sign * scale2(v.hi, m);
}

double expOf(double x) {
    int m;
    const DD v = expCore(x, 0.0, m);
    return roundScaled(v, m);  // once, where the answer is subnormal too
}
