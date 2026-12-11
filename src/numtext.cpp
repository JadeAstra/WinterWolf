// Numbers as text in JavaScript's forms, for Lykos and useful anywhere: toFixed, toPrecision and
// toExponential, a float's digits in another radix, and toString(javaScript = true). toFixed,
// toPrecision and toExponential round the number's exact value, a tie away from zero, as
// JavaScript's do ("if there are two such n, pick the larger n"); an int is rounded from its own
// digits, all of them. tests/number_forms.ww checks them against Node.
#include <algorithm>
#include <bit>
#include <charconv>
#include <cmath>
#include <string>

#include "builtins.h"
#include "vm.h"

namespace ww {

namespace {

constexpr char kDigitChars[] = "0123456789abcdefghijklmnopqrstuvwxyz";

// A number's decimal digits without its sign: d1.d2d3... times 10^exponent, no zeros at the end;
// none at all for zero.
struct Digits {
    std::string text;
    int exponent = 0;
};

// "d.ddde+XX" or "de-XX", as std::to_chars writes in scientific form.
Digits fromScientific(const char* begin, const char* end) {
    Digits d;
    const char* e = std::find(begin, end, 'e');
    for (const char* p = begin; p < e; ++p) {
        if (*p != '.') d.text += *p;
    }
    const char* power = e + 1;
    if (power < end && *power == '+') ++power;  // from_chars takes a minus, not a plus
    std::from_chars(power, end, d.exponent);
    while (!d.text.empty() && d.text.back() == '0') d.text.pop_back();
    return d;
}

// Every digit of a positive finite double's exact value. A fraction of k bits has k decimal
// places (2^-k is 5^k / 10^k), so the digits end there; asking to_chars for no more than that
// (and a digit or two over, which come out as zeros) keeps it from writing hundreds of zeros.
Digits exactDigits(double x) {
    int binaryExponent = 0;
    const double fraction = std::frexp(x, &binaryExponent);
    const uint64_t mantissa = static_cast<uint64_t>(std::ldexp(fraction, 53));
    const int lowest = binaryExponent - 53 + std::countr_zero(mantissa);
    const int places = lowest < 0 ? -lowest : 0;
    const int lead = static_cast<int>(std::floor(std::log10(x)));
    const int precision = std::clamp(lead + places + 2, 1, 780);
    char buffer[800];
    const auto written = std::to_chars(buffer, buffer + sizeof buffer, x, std::chars_format::scientific, precision);
    return fromScientific(buffer, written.ptr);
}

// The fewest digits that read back as the double.
Digits shortestDigits(double x) {
    char buffer[64];
    const auto written = std::to_chars(buffer, buffer + sizeof buffer, x, std::chars_format::scientific);
    return fromScientific(buffer, written.ptr);
}

Digits wholeDigits(uint64_t n) {
    Digits d;
    if (n == 0) return d;
    d.text = std::to_string(n);
    d.exponent = static_cast<int>(d.text.size()) - 1;
    while (d.text.back() == '0') d.text.pop_back();
    return d;
}

// The number's exact digits, and whether it is below zero (-0.0 is not, as in JavaScript).
Digits exactOf(Value v, bool& negative) {
    if (v.isInt()) {
        negative = v.as.i < 0;
        return wholeDigits(negative ? uint64_t{0} - static_cast<uint64_t>(v.as.i) : static_cast<uint64_t>(v.as.i));
    }
    const double x = v.toDouble();
    negative = x < 0;
    return x == 0 ? Digits{} : exactDigits(std::fabs(x));
}

// Rounded to its first `count` digits, half up (the digits are exact, so a 5 is at least half).
// With count 0 the number rounds to one unit of its first digit's place above, or to zero;
// below 0, to zero.
void roundTo(Digits& d, int count) {
    if (static_cast<int>(d.text.size()) <= count) return;
    if (count < 0) {
        d = Digits{};
        return;
    }
    const bool up = d.text[count] >= '5';
    d.text.resize(count);
    if (up) {
        while (!d.text.empty() && d.text.back() == '9') d.text.pop_back();
        if (d.text.empty()) {
            d.text = "1";
            d.exponent += 1;
        } else {
            d.text.back() += 1;
        }
    }
    while (!d.text.empty() && d.text.back() == '0') d.text.pop_back();
    if (d.text.empty()) d = Digits{};
}

// The digit for 10^place.
char digitAt(const Digits& d, int place) {
    const int i = d.exponent - place;
    return i >= 0 && i < static_cast<int>(d.text.size()) ? d.text[i] : '0';
}

std::string fixedText(const Digits& d, int places) {
    std::string text;
    if (d.text.empty() || d.exponent < 0) {
        text = "0";
    } else {
        for (int place = d.exponent; place >= 0; --place) text += digitAt(d, place);
    }
    if (places > 0) {
        text += '.';
        for (int place = -1; place >= -places; --place) text += digitAt(d, place);
    }
    return text;
}

// `count` digits, the first before the point, and the power of ten: 1.50e+3.
std::string exponentText(const Digits& d, int count) {
    std::string text(1, digitAt(d, d.exponent));
    if (count > 1) {
        text += '.';
        for (int i = 1; i < count; ++i) text += digitAt(d, d.exponent - i);
    }
    text += d.exponent < 0 ? "e-" : "e+";
    text += std::to_string(std::abs(d.exponent));
    return text;
}

int64_t placesArgument(VM& vm, Value v, int64_t least, const char* what) {
    const int64_t n = vm.toInt(v, what);
    if (n < least || n > 100) {
        throw vm.runtimeError(Thrown::IllegalArgumentException, std::string(what) + " is from " + std::to_string(least) + " to 100, not " + std::to_string(n));
    }
    return n;
}

// nan, inf and -inf as the number writes them otherwise.
bool notFinite(Value v, std::string& text) {
    if (v.isInt() || std::isfinite(v.toDouble())) return false;
    text = formatFloat(v.toDouble());
    return true;
}

}  // namespace

std::string javaScriptNumberText(double x) {
    if (std::isnan(x)) return "NaN";
    if (std::isinf(x)) return x < 0 ? "-Infinity" : "Infinity";
    if (x == 0) return "0";
    const std::string sign = x < 0 ? "-" : "";
    const Digits d = shortestDigits(std::fabs(x));
    const int k = static_cast<int>(d.text.size());
    const int n = d.exponent + 1;  // where the point goes, after n digits
    if (k <= n && n <= 21) return sign + d.text + std::string(n - k, '0');
    if (0 < n && n <= 21) return sign + d.text.substr(0, n) + "." + d.text.substr(n);
    if (-6 < n && n <= 0) return sign + "0." + std::string(-n, '0') + d.text;
    return sign + exponentText(d, k);
}

// A float's digits in base `radix` as JavaScript writes them: the whole part in full, the
// digits past a float's 53 bits as zeros, and the fraction until its digits say no more than the
// float holds, that is until what is left is under half the gap to the next float up (scaled
// with each digit), the last digit rounded half to even, a carry going back through the digits.
std::string radixNumberText(double x, int radix, bool javaScriptWords) {
    if (!std::isfinite(x)) return javaScriptWords ? javaScriptNumberText(x) : formatFloat(x);
    const bool negative = x < 0;
    if (negative) x = -x;
    double whole = std::floor(x);
    double fraction = x - whole;
    double delta = std::max(0.5 * (std::nextafter(x, INFINITY) - x), std::nextafter(0.0, 1.0));
    std::string fractionDigits;
    if (fraction >= delta) {
        do {
            fraction *= radix;
            delta *= radix;
            const int digit = static_cast<int>(fraction);
            fractionDigits += kDigitChars[digit];
            fraction -= digit;
            if ((fraction > 0.5 || (fraction == 0.5 && (digit & 1))) && fraction + delta > 1) {
                while (true) {
                    if (fractionDigits.empty()) {
                        whole += 1;
                        break;
                    }
                    const char last = fractionDigits.back();
                    const int value = last > '9' ? last - 'a' + 10 : last - '0';
                    if (value + 1 < radix) {
                        fractionDigits.back() = kDigitChars[value + 1];
                        break;
                    }
                    fractionDigits.pop_back();
                }
                break;
            }
        } while (fraction >= delta);
    }
    std::string wholeDigits;
    // Past 2^53 a float's low digits in any radix are not there: zeros, as JavaScript writes them.
    while (whole / radix >= 9007199254740992.0) {
        whole /= radix;
        wholeDigits += '0';
    }
    do {
        const double remainder = std::fmod(whole, radix);
        wholeDigits += kDigitChars[static_cast<int>(remainder)];
        whole = (whole - remainder) / radix;
    } while (whole > 0);
    std::reverse(wholeDigits.begin(), wholeDigits.end());
    std::string text = negative ? "-" + wholeDigits : wholeDigits;
    if (!fractionDigits.empty()) text += "." + fractionDigits;
    return text;
}

void registerNumberForms(VM& vm) {
    const BuiltinType T = BuiltinType::Number;
    // So many places past the point, 0 to 100: 2.345.toFixed(2) is "2.35".
    vm.defineMethod(T, "toFixed", 0, 1, [](VM& vm, Value self, int argc, Value* args) -> Value {
        const int places = static_cast<int>(argc > 0 && !args[0].isNull() ? placesArgument(vm, args[0], 0, "toFixed's places") : 0);
        std::string text;
        if (notFinite(self, text)) return vm.str(text);
        bool negative = false;
        Digits d = exactOf(self, negative);
        if (!d.text.empty()) roundTo(d, d.exponent + 1 + places);
        return vm.str((negative ? "-" : "") + fixedText(d, places));
    });
    // So many significant digits, 1 to 100, in exponent form where the number is under 1e-6 or
    // has more whole digits than that: 123.456.toPrecision(4) is "123.5", 123456.0.toPrecision(2)
    // "1.2e+5".
    vm.defineMethod(T, "toPrecision", 1, 1, [](VM& vm, Value self, int, Value* args) -> Value {
        const int count = static_cast<int>(placesArgument(vm, args[0], 1, "toPrecision's digits"));
        std::string text;
        if (notFinite(self, text)) return vm.str(text);
        bool negative = false;
        Digits d = exactOf(self, negative);
        roundTo(d, count);
        const std::string sign = negative ? "-" : "";
        if (d.exponent < -6 || d.exponent >= count) return vm.str(sign + exponentText(d, count));
        return vm.str(sign + fixedText(d, count - 1 - d.exponent));
    });
    // In exponent form with so many places, 0 to 100, or as many as the number needs:
    // 1234.5.toExponential(1) is "1.2e+3", 1234.5.toExponential() "1.2345e+3".
    vm.defineMethod(T, "toExponential", 0, 1, [](VM& vm, Value self, int argc, Value* args) -> Value {
        const bool given = argc > 0 && !args[0].isNull();
        const int places = given ? static_cast<int>(placesArgument(vm, args[0], 0, "toExponential's places")) : 0;
        std::string text;
        if (notFinite(self, text)) return vm.str(text);
        bool negative = false;
        Digits d;
        if (given || self.isInt()) {
            d = exactOf(self, negative);
        } else {
            const double x = self.toDouble();
            negative = x < 0;
            if (x != 0) d = shortestDigits(std::fabs(x));
        }
        int count = std::max(1, static_cast<int>(d.text.size()));
        if (given) {
            count = places + 1;
            roundTo(d, count);
        }
        return vm.str((negative ? "-" : "") + exponentText(d, count));
    });
}

}  // namespace ww
