// The short way of exp, ln and pow (src/fmath_powers.inc) beside the full way, bit for bit, over random arguments of every kind, on every
// processor of the computer, with a fused multiply and add and without; and what a call of each takes.
//
//   clang-cl /O2 /std:c++20 /EHsc /I src tools\fmath\short.cpp && short [millions, 200]
//   clang++ -O2 -std=c++20 -pthread -I src tools/fmath/short.cpp -o short && ./short
#include "../../src/fmath.cpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <random>
#include <thread>
#include <vector>

#if defined(__clang__)
#pragma clang fp contract(off)
#endif

namespace ww::fmath {
namespace {

struct Kind {
    const char* name;
    double (*quick)(double, double);
    double (*full)(double, double);
};

// (Reached by pointers, so that neither is made part of the loop.)
double fullLn(double x, double) { return logCore(x).hi; }
double fullExp(double, double y) {
    int m;
    const DD v = expCore(y, 0.0, m);
    return roundScaled(v, m);
}
double fullPow(double x, double y) {  // as power() was before the short way
    const DD l = logCore(x);
    const double zh = y * l.hi;
    if (zh > 710.0) return kInf;
    if (zh < -746.0) return 0.0;
    DD z = twoProd(y, l.hi);
    z.lo += y * l.lo;
    z = quickTwoSum(z.hi, z.lo);
    int m;
    const DD v = expCore(z.hi, z.lo, m);
    return scale2(v.hi, m);
}
const Kind kKinds[] = {
    {"ln", [](double x, double) { return logOf(x); }, fullLn},
    {"exp", [](double, double y) { return expOf(y); }, fullExp},
    {"pow", [](double x, double y) { return power(x, y, 1.0); }, fullPow},
#if (defined(__x86_64__) || defined(__aarch64__)) && defined(__clang__)
    {"ln, fused", [](double x, double) { return logOfFused(x); }, fullLn},
    {"exp, fused", [](double, double y) { return expOfFused(y); }, fullExp},
    {"pow, fused", [](double x, double y) { return powerFused(x, y, 1.0); }, fullPow},
#endif
};
constexpr int kKindCount = static_cast<int>(sizeof kKinds / sizeof kKinds[0]);

double unit(std::mt19937_64& g) { return static_cast<double>(g() >> 11) * 0x1p-53; }

// Arguments: x of any size, near 1 and at the ends; y small, large, whole and halves.
void arguments(std::mt19937_64& g, double& x, double& y) {
    switch (g() % 6) {
        case 0: x = 1.0 + (unit(g) - 0.5) * pow2(-static_cast<int>(g() % 53)); break;
        case 1: x = fromBits(g() & 0x7FFFFFFFFFFFFFFFull); break;
        case 2: x = fromBits(((1023 + g() % 8 - 4) << 52) | (g() & 0xFFFFFFFFFFFFFull)); break;
        case 3: x = static_cast<double>(1 + g() % 100000); break;
        case 4: x = (1.0 + static_cast<double>(g() % 129) / 128.0) * (1.0 + (unit(g) - 0.5) * 0x1p-30); break;
        default: x = unit(g) * 100.0; break;
    }
    if (!(x > 0.0) || !(x < kInf)) x = 3.0;
    switch (g() % 6) {
        case 0: y = (unit(g) - 0.5) * 6.0; break;
        case 1: y = (unit(g) - 0.5) * 1480.0; break;
        case 2: y = static_cast<double>(static_cast<int>(g() % 41) - 20) * 0.5; break;
        case 3: y = (unit(g) - 0.5) * pow2(-static_cast<int>(g() % 50)); break;
        case 4: y = (static_cast<double>(static_cast<int>(g() % 128)) - 64.0) * 0x1.62e42fefa39efp-7 + (unit(g) - 0.5) * 0x1p-20; break;
        default: y = (unit(g) - 0.5) * 60.0; break;
    }
    if (y == 0.0) y = 0.25;
}

int run(long long millions) {
    std::vector<double> xs(1024), ys(1024);
    std::mt19937_64 g(5);
    for (int i = 0; i < 1024; ++i) {
        xs[static_cast<size_t>(i)] = 0.01 + unit(g) * 40.0;
        ys[static_cast<size_t>(i)] = unit(g) * 4.0 - 2.0;
    }
    double kept = 0;
    const auto timed = [&](double (*g)(double, double)) {
        double (*volatile f)(double, double) = g;
        double best = 1e9;
        for (int r = 0; r < 30; ++r) {
            const auto t = std::chrono::steady_clock::now();
            for (size_t i = 0; i < 400000; ++i) kept += f(xs[i & 1023], ys[i & 1023]);
            best = std::min(best, std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count());
        }
        return best / 400000 * 1e9;
    };
    for (const Kind& k : kKinds) std::printf("%-11s %6.2f ns, the full way %6.2f\n", k.name, timed(k.quick), timed(k.full));
    std::atomic<long long> differ[kKindCount] = {};
    std::atomic<long long> left = millions;
    std::vector<std::thread> threads;
    for (unsigned n = std::max(1u, std::thread::hardware_concurrency()); n > 0; --n) {
        threads.emplace_back([&] {
            for (long long part; (part = left.fetch_sub(1)) > 0;) {
                std::mt19937_64 own(static_cast<uint64_t>(part) * 7919u);
                for (int i = 0; i < 1000000; ++i) {
                    double x, y;
                    arguments(own, x, y);
                    for (int k = 0; k < kKindCount; ++k) {
                        const double a = kKinds[k].quick(x, y), b = kKinds[k].full(x, y);
                        if (bitsOf(a) != bitsOf(b) && differ[k].fetch_add(1) == 0) std::printf("%s of %a, %a: %a, the full way %a\n", kKinds[k].name, x, y, a, b);
                    }
                }
            }
        });
    }
    for (std::thread& t : threads) t.join();
    long long all = 0;
    for (int k = 0; k < kKindCount; ++k) all += differ[k];
    std::printf("%lld million arguments, %d forms: %lld differ (%g)\n", millions, kKindCount, all, kept > 0 ? 1.0 : 0.0);
    return all == 0 ? 0 : 1;
}

}  // namespace
}  // namespace ww::fmath

int main(int argc, char** argv) { return ww::fmath::run(argc > 1 ? std::atoll(argv[1]) : 200); }
