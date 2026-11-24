// The names of WinterWolf's characters (Unicode 16.0's, the same on every system): each
// character's name (Unicode's Name property, the names it works out from the code point
// included), a character found by its name or one of its aliases, and the named sequences. The
// table is src/unicode_names.inc, made by tools/unicode/make_names.ww; its layout is said there.

#include "unicode.h"

#include <cstdio>
#include <mutex>
#include <string_view>
#include <unordered_map>

namespace ww::unicode {

namespace {

#include "unicode_names.inc"

constexpr uint32_t kHangulBase = 0xAC00;
constexpr int kHangulV = 21, kHangulT = 28;
const char* const kJamoL[] = {"G", "GG", "N", "D", "DD", "R", "M", "B", "BB", "S", "SS", "", "J", "JJ", "C", "K", "T", "P", "H"};
const char* const kJamoV[] = {"A", "AE", "YA", "YAE", "EO", "E", "YEO", "YE", "O", "WA", "WAE", "OE", "YO", "U", "WEO", "WE", "WI",
                              "YU", "EU", "YI", "I"};
const char* const kJamoT[] = {"", "G", "GG", "GS", "N", "NJ", "NH", "D", "L", "LG", "LM", "LB", "LS", "LT", "LP", "LH", "M", "B",
                              "BS", "S", "SS", "NG", "J", "C", "K", "T", "P", "H"};

std::string hexOf(uint32_t c) {
    char buf[16];
    std::snprintf(buf, sizeof buf, "%04X", c);
    return buf;
}

const NameRange* derivedRange(uint32_t c) {
    for (const NameRange& r : kNameRange)
        if (c >= r.first && c <= r.last) return &r;
    return nullptr;
}

std::string derivedName(uint32_t c, const NameRange& r) {
    if (r.prefix >= 0) return std::string(kNamePrefix[r.prefix]) + hexOf(c);
    const uint32_t s = c - kHangulBase;
    return std::string("HANGUL SYLLABLE ") + kJamoL[s / (kHangulV * kHangulT)] + kJamoV[(s % (kHangulV * kHangulT)) / kHangulT] +
           kJamoT[s % kHangulT];
}

// A stored name, decoded from its block: each entry its low byte, its word count, its words.
std::string storedName(uint32_t c) {
    if (c >= 0x110000) return {};
    const uint32_t block = c >> 8;
    uint32_t at = kNameBlock[block];
    const uint32_t end = kNameBlock[block + 1];
    while (at < end) {
        const uint32_t low = kNameData[at++];
        const int count = kNameData[at++];
        std::string name;
        for (int i = 0; i < count; i++) {
            uint32_t w = kNameData[at++];
            if (w >= 0x80) w = (((w & 0x7F) << 8) | kNameData[at++]) + 128;
            if (low == (c & 0xFF)) {
                if (i > 0) name += ' ';
                name.append(kNameWords + kNameWordStart[w], kNameWordStart[w + 1] - kNameWordStart[w]);
            }
        }
        if (low == (c & 0xFF)) return name;
        if (low > (c & 0xFF)) break;
    }
    return {};
}

// Every name stored, and the Hangul syllables', to its code point: made the first time a name is
// looked for.
const std::unordered_map<std::string, uint32_t>& namesToCodes() {
    static const std::unordered_map<std::string, uint32_t> map = [] {
        std::unordered_map<std::string, uint32_t> m;
        m.reserve(46000);
        for (uint32_t block = 0; block < 0x1100; block++) {
            uint32_t at = kNameBlock[block];
            const uint32_t end = kNameBlock[block + 1];
            while (at < end) {
                const uint32_t c = (block << 8) | kNameData[at++];
                const int count = kNameData[at++];
                std::string name;
                for (int i = 0; i < count; i++) {
                    uint32_t w = kNameData[at++];
                    if (w >= 0x80) w = (((w & 0x7F) << 8) | kNameData[at++]) + 128;
                    if (i > 0) name += ' ';
                    name.append(kNameWords + kNameWordStart[w], kNameWordStart[w + 1] - kNameWordStart[w]);
                }
                m.emplace(std::move(name), c);
            }
        }
        for (const NameRange& r : kNameRange)
            if (r.prefix < 0)
                for (uint32_t c = r.first; c <= r.last; c++) m.emplace(derivedName(c, r), c);
        return m;
    }();
    return map;
}

std::string upperAscii(std::string_view name) {
    std::string s(name);
    for (char& ch : s)
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    return s;
}

}  // namespace

std::string name(uint32_t c) {
    if (const NameRange* r = derivedRange(c)) return derivedName(c, *r);
    return storedName(c);
}

int64_t codeNamed(std::string_view given, bool aliases) {
    const std::string name = upperAscii(given);
    // A name worked out from the code point: its prefix, then the code point as name() writes it.
    for (int p = 0; p < static_cast<int>(sizeof kNamePrefix / sizeof kNamePrefix[0]); p++) {
        const std::string_view prefix = kNamePrefix[p];
        if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0) continue;
        const std::string digits = name.substr(prefix.size());
        if (digits.size() > 6) return -1;
        uint32_t c = 0;
        for (char ch : digits) {
            if (!((ch >= '0' && ch <= '9') || (ch >= 'A' && ch <= 'F'))) return -1;
            c = c * 16 + static_cast<uint32_t>(ch <= '9' ? ch - '0' : ch - 'A' + 10);
        }
        if (hexOf(c) != digits) return -1;
        const NameRange* r = derivedRange(c);
        return r != nullptr && r->prefix == p ? static_cast<int64_t>(c) : -1;
    }
    const auto& map = namesToCodes();
    const auto found = map.find(name);
    if (found != map.end()) return found->second;
    if (aliases)
        for (const NameAlias& a : kNameAlias)
            if (name == a.name) return a.code;
    return -1;
}

std::vector<uint32_t> namedSequence(std::string_view given) {
    const std::string name = upperAscii(given);
    for (const NamedSequence& s : kNamedSequence)
        if (name == s.name) return std::vector<uint32_t>(s.codes, s.codes + s.count);
    return {};
}

}  // namespace ww::unicode
