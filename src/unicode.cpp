// WinterWolf's own Unicode data: see unicode.h.

#include "unicode.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "builtins.h"
#include "value.h"

namespace ww::unicode {

namespace {

struct UnicodeRecord {
    uint8_t category;
    uint16_t properties;
    int32_t upper, lower, title;
    uint16_t special;  // 1 + the special casing's number, 0 for none
    int8_t digit;      // the decimal digit's value, -1 for none
    int32_t fold;      // the case folding where it is one character
};
struct UnicodeSpecial {
    uint16_t lowerAt, lowerLength, titleAt, titleLength, upperAt, upperLength, foldAt, foldLength;
};

#include "unicode_data.inc"

const UnicodeRecord& recordOf(uint32_t c) {
    if (isKeptSurrogate(c)) c = c - kKeptSurrogateBase + 0xD800;  // a lone surrogate kept: a surrogate (Cs)
    else if (c > 0x10FFFF) c = 0x10FFFF;  // nothing past Unicode is assigned (U+10FFFF is not)
    return kUnicodeRecord[kUnicodeEntry[static_cast<size_t>(kUnicodeBlock[c >> 7]) * 128 + (c & 127)]];
}

uint32_t moved(uint32_t c, int32_t by) { return c > 0x10FFFF ? c : static_cast<uint32_t>(static_cast<int64_t>(c) + by); }

// Whether the Σ at `i` ends a word: a cased letter before it, past any case-ignorable ones, and
// none after it (Unicode's Final_Sigma, as Java's toLowerCase takes it).
bool finalSigma(const std::u32string& s, size_t i) {
    bool before = false;
    for (size_t k = i; k > 0; k--) {
        const uint32_t c = static_cast<uint32_t>(s[k - 1]);
        if (has(c, kCaseIgnorable)) continue;
        before = has(c, kCased);
        break;
    }
    if (!before) return false;
    for (size_t k = i + 1; k < s.size(); k++) {
        const uint32_t c = static_cast<uint32_t>(s[k]);
        if (has(c, kCaseIgnorable)) continue;
        return !has(c, kCased);
    }
    return true;
}

// The character's full mappings, put on the end of `out`.
void appendSpecial(std::u32string& out, uint16_t at, uint16_t length) {
    for (uint16_t k = 0; k < length; k++) out.push_back(static_cast<char32_t>(kUnicodeSpecialChars[at + k]));
}
void appendUpper(std::u32string& out, uint32_t c) {
    const UnicodeRecord& r = recordOf(c);
    if (r.special != 0) appendSpecial(out, kUnicodeSpecial[r.special - 1].upperAt, kUnicodeSpecial[r.special - 1].upperLength);
    else out.push_back(static_cast<char32_t>(moved(c, r.upper)));
}
void appendTitle(std::u32string& out, uint32_t c) {
    const UnicodeRecord& r = recordOf(c);
    if (r.special != 0) appendSpecial(out, kUnicodeSpecial[r.special - 1].titleAt, kUnicodeSpecial[r.special - 1].titleLength);
    else out.push_back(static_cast<char32_t>(moved(c, r.title)));
}
void appendFold(std::u32string& out, uint32_t c) {
    const UnicodeRecord& r = recordOf(c);
    if (r.special != 0 && kUnicodeSpecial[r.special - 1].foldLength != 0) appendSpecial(out, kUnicodeSpecial[r.special - 1].foldAt, kUnicodeSpecial[r.special - 1].foldLength);
    else out.push_back(static_cast<char32_t>(moved(c, r.fold)));
}
// The character at `i` of `s` in lower case: a capital sigma that ends a word as ς.
void appendLower(std::u32string& out, const std::u32string& s, size_t i) {
    const uint32_t c = static_cast<uint32_t>(s[i]);
    const UnicodeRecord& r = recordOf(c);
    if (r.special != 0) appendSpecial(out, kUnicodeSpecial[r.special - 1].lowerAt, kUnicodeSpecial[r.special - 1].lowerLength);
    else if (c == 0x3A3 && finalSigma(s, i)) out.push_back(U'ς');
    else out.push_back(static_cast<char32_t>(moved(c, r.lower)));
}

bool isAscii(const std::string& s) {
    for (unsigned char c : s)
        if (c >= 0x80) return false;
    return true;
}

std::u32string fromUtf8(const std::string& s) {
    const Characters text = Characters::fromUtf8(s);
    std::u32string out;
    out.reserve(text.size());
    for (size_t i = 0; i < text.size(); i++) out.push_back(static_cast<char32_t>(text[i]));
    return out;
}
std::string toUtf8(const std::u32string& s) {
    std::string out;
    out.reserve(s.size());
    for (char32_t c : s) appendUtf8(out, static_cast<uint32_t>(c));
    return out;
}

}  // namespace

Category category(uint32_t c) { return static_cast<Category>(recordOf(c).category); }
bool has(uint32_t c, Property p) { return (recordOf(c).properties & p) != 0; }

char major(Category k) {
    switch (k) {
        case Category::Lu: case Category::Ll: case Category::Lt: case Category::Lm: case Category::Lo: return 'L';
        case Category::Mn: case Category::Mc: case Category::Me: return 'M';
        case Category::Nd: case Category::Nl: case Category::No: return 'N';
        case Category::Pc: case Category::Pd: case Category::Ps: case Category::Pe: case Category::Pi: case Category::Pf: case Category::Po: return 'P';
        case Category::Sm: case Category::Sc: case Category::Sk: case Category::So: return 'S';
        case Category::Zs: case Category::Zl: case Category::Zp: return 'Z';
        default: return 'C';
    }
}

bool isLetter(uint32_t c) { return major(category(c)) == 'L'; }
bool isDigit(uint32_t c) { return category(c) == Category::Nd; }
bool isLetterOrDigit(uint32_t c) { return isLetter(c) || isDigit(c); }
bool isUpperCase(uint32_t c) { return has(c, kUppercase); }
bool isLowerCase(uint32_t c) { return has(c, kLowercase); }
bool isTitleCase(uint32_t c) { return category(c) == Category::Lt; }
bool isCased(uint32_t c) { return has(c, kCased); }
bool isCaseIgnorable(uint32_t c) { return has(c, kCaseIgnorable); }
bool isIdStart(uint32_t c) { return has(c, kIdStart); }
bool isIdContinue(uint32_t c) { return has(c, kIdContinue); }

const std::vector<uint32_t>& casedCodePoints() {
    static const std::vector<uint32_t> found = [] {
        const auto cased = [](const UnicodeRecord& r) {
            return (r.properties & kCased) != 0 || r.upper != 0 || r.lower != 0 || r.title != 0 || r.special != 0 || r.fold != 0;
        };
        // Which of the table's distinct blocks of 128 have any: most share one block with none.
        constexpr size_t kBlocks = sizeof(kUnicodeEntry) / sizeof(kUnicodeEntry[0]) / 128;
        std::vector<int8_t> blockHas(kBlocks, -1);
        std::vector<uint32_t> out;
        for (uint32_t b = 0; b < 0x110000 / 128; b++) {
            const size_t block = kUnicodeBlock[b];
            if (blockHas[block] < 0) {
                blockHas[block] = 0;
                for (size_t k = 0; k < 128; k++)
                    if (cased(kUnicodeRecord[kUnicodeEntry[block * 128 + k]])) blockHas[block] = 1;
            }
            if (blockHas[block] == 0) continue;
            for (uint32_t k = 0; k < 128; k++)
                if (cased(kUnicodeRecord[kUnicodeEntry[block * 128 + k]])) out.push_back(b * 128 + k);
        }
        return out;
    }();
    return found;
}
bool isAlphabetic(uint32_t c) { return has(c, kAlphabetic); }
bool isSpaceChar(uint32_t c) { return major(category(c)) == 'Z'; }
bool isWhitespace(uint32_t c) {
    if (c == 0xA0 || c == 0x2007 || c == 0x202F) return false;
    return (c >= 9 && c <= 13) || (c >= 0x1C && c <= 0x1F) || isSpaceChar(c);
}

int decimalValue(uint32_t c) { return recordOf(c).digit; }

uint32_t toUpper(uint32_t c) { return moved(c, recordOf(c).upper); }
uint32_t toLower(uint32_t c) { return moved(c, recordOf(c).lower); }
uint32_t toTitle(uint32_t c) { return moved(c, recordOf(c).title); }

uint32_t simpleFold(uint32_t c) {
    const UnicodeRecord& r = recordOf(c);
    if (r.special == 0 || kUnicodeSpecial[r.special - 1].foldLength == 0) return moved(c, r.fold);  // a C line, or none
    // A full folding (an F line): the S line beside it, where there is one, else the character itself.
    if ((c >= 0x1F88 && c <= 0x1F8F) || (c >= 0x1F98 && c <= 0x1F9F) || (c >= 0x1FA8 && c <= 0x1FAF)) return c - 8;
    switch (c) {
        case 0x1E9E: return 0xDF;
        case 0x1FBC: return 0x1FB3;
        case 0x1FCC: return 0x1FC3;
        case 0x1FFC: return 0x1FF3;
        case 0x1FD3: return 0x390;
        case 0x1FE3: return 0x3B0;
        case 0xFB05: return 0xFB06;
        default: return c;
    }
}

std::u32string upper(const std::u32string& s) {
    std::u32string out;
    out.reserve(s.size());
    for (char32_t c : s) appendUpper(out, static_cast<uint32_t>(c));
    return out;
}

std::u32string lower(const std::u32string& s) {
    std::u32string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) appendLower(out, s, i);
    return out;
}

std::u32string foldCase(const std::u32string& s) {
    std::u32string out;
    out.reserve(s.size());
    for (char32_t c : s) appendFold(out, static_cast<uint32_t>(c));
    return out;
}

// CPython's do_title: a character after a cased one lowered, any other put in title case.
std::u32string title(const std::u32string& s) {
    std::u32string out;
    out.reserve(s.size());
    bool previousCased = false;
    for (size_t i = 0; i < s.size(); i++) {
        const uint32_t c = static_cast<uint32_t>(s[i]);
        if (previousCased) appendLower(out, s, i);
        else appendTitle(out, c);
        previousCased = isCased(c);
    }
    return out;
}

// CPython's do_capitalize (since 3.8): the first character in title case, the rest lowered.
std::u32string capitalize(const std::u32string& s) {
    std::u32string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        if (i == 0) appendTitle(out, static_cast<uint32_t>(s[i]));
        else appendLower(out, s, i);
    }
    return out;
}

// CPython's do_swapcase: upper case lowered, lower case raised, anything else as it is.
std::u32string swapCase(const std::u32string& s) {
    std::u32string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); i++) {
        const uint32_t c = static_cast<uint32_t>(s[i]);
        if (isUpperCase(c)) appendLower(out, s, i);
        else if (isLowerCase(c)) appendUpper(out, c);
        else out.push_back(static_cast<char32_t>(c));
    }
    return out;
}

std::string upper(const std::string& s) {
    if (isAscii(s)) {
        std::string out = s;
        for (char& c : out)
            if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 32);
        return out;
    }
    return toUtf8(upper(fromUtf8(s)));
}

std::string lower(const std::string& s) {
    if (isAscii(s)) {
        std::string out = s;
        for (char& c : out)
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
        return out;
    }
    return toUtf8(lower(fromUtf8(s)));
}

std::string foldCase(const std::string& s) { return isAscii(s) ? lower(s) : toUtf8(foldCase(fromUtf8(s))); }
std::string title(const std::string& s) { return toUtf8(title(fromUtf8(s))); }
std::string capitalize(const std::string& s) { return toUtf8(capitalize(fromUtf8(s))); }
std::string swapCase(const std::string& s) { return toUtf8(swapCase(fromUtf8(s))); }

// ---- Normalization (UAX #15) ----

namespace {

#include "unicode_norm.inc"

constexpr uint32_t kSBase = 0xAC00, kLBase = 0x1100, kVBase = 0x1161, kTBase = 0x11A7;
constexpr uint32_t kLCount = 19, kVCount = 21, kTCount = 28, kNCount = kVCount * kTCount, kSCount = kLCount * kNCount;

uint8_t combiningClass(uint32_t c) {
    const auto* end = std::end(unicode_norm::kNormClass);
    const auto* f = std::lower_bound(std::begin(unicode_norm::kNormClass), end, c, [](const unicode_norm::Class& e, uint32_t x) { return e.c < x; });
    return f != end && f->c == c ? f->ccc : 0;
}

// `c` fully decomposed (its mapping's code points decomposed in turn), onto `out`.
void decompose(uint32_t c, bool compat, std::u32string& out) {
    if (c >= kSBase && c < kSBase + kSCount) {
        const uint32_t s = c - kSBase;
        out.push_back(static_cast<char32_t>(kLBase + s / kNCount));
        out.push_back(static_cast<char32_t>(kVBase + (s % kNCount) / kTCount));
        if (s % kTCount != 0) out.push_back(static_cast<char32_t>(kTBase + s % kTCount));
        return;
    }
    const auto* end = std::end(unicode_norm::kNormDecomposition);
    const auto* f = std::lower_bound(std::begin(unicode_norm::kNormDecomposition), end, c,
                                     [](const unicode_norm::Decomposition& e, uint32_t x) { return e.c < x; });
    if (f == end || f->c != c || (f->compat && !compat)) {
        out.push_back(static_cast<char32_t>(c));
        return;
    }
    for (uint32_t k = 0; k < f->count; k++) decompose(unicode_norm::kNormChars[f->first + k], compat, out);
}

// The primary composite of `a` and `b`, or 0.
uint32_t compose(uint32_t a, uint32_t b) {
    if (a >= kLBase && a < kLBase + kLCount && b >= kVBase && b < kVBase + kVCount)
        return kSBase + ((a - kLBase) * kVCount + (b - kVBase)) * kTCount;
    if (a >= kSBase && a < kSBase + kSCount && (a - kSBase) % kTCount == 0 && b > kTBase && b < kTBase + kTCount) return a + (b - kTBase);
    const auto* end = std::end(unicode_norm::kNormComposition);
    const auto* f = std::lower_bound(std::begin(unicode_norm::kNormComposition), end, std::pair<uint32_t, uint32_t>{a, b},
                                     [](const unicode_norm::Composition& e, const std::pair<uint32_t, uint32_t>& x) {
                                         return e.first < x.first || (e.first == x.first && e.second < x.second);
                                     });
    return f != end && f->first == a && f->second == b ? f->composite : 0;
}

}  // namespace

uint8_t canonicalClass(uint32_t c) { return c < 0x300 ? 0 : combiningClass(c); }
uint32_t canonicalJoined(uint32_t a, uint32_t b) { return compose(a, b); }
std::u32string codePoints(const std::string& s) { return fromUtf8(s); }

bool canonicalParts(uint32_t c, uint32_t& a, uint32_t& b) {
    b = 0;
    if (c < 0xC0) return false;
    if (c >= kSBase && c < kSBase + kSCount) {
        const uint32_t s = c - kSBase, tail = s % kTCount;
        a = tail != 0 ? c - tail : kLBase + s / kNCount;
        b = tail != 0 ? kTBase + tail : kVBase + (s % kNCount) / kTCount;
        return true;
    }
    const auto* end = std::end(unicode_norm::kNormDecomposition);
    const auto* f = std::lower_bound(std::begin(unicode_norm::kNormDecomposition), end, c,
                                     [](const unicode_norm::Decomposition& e, uint32_t x) { return e.c < x; });
    if (f == end || f->c != c || f->compat || f->count == 0) return false;
    a = unicode_norm::kNormChars[f->first];
    if (f->count > 1) b = unicode_norm::kNormChars[f->first + 1];
    return true;
}

std::u32string normalize(const std::u32string& s, bool compose_, bool compat) {
    // Decomposed, then each run of characters whose class is not 0 put in order of class (a sort
    // that keeps the order of those of one class).
    std::u32string d;
    d.reserve(s.size());
    for (char32_t c : s) decompose(static_cast<uint32_t>(c), compat, d);
    for (size_t i = 1; i < d.size(); i++) {
        const uint8_t cc = combiningClass(static_cast<uint32_t>(d[i]));
        if (cc == 0) continue;
        size_t j = i;
        while (j > 0) {
            const uint8_t before = combiningClass(static_cast<uint32_t>(d[j - 1]));
            if (before == 0 || before <= cc) break;
            std::swap(d[j - 1], d[j]);
            j--;
        }
    }
    if (!compose_) return d;
    // Composed: each character joined to the last starter before it where nothing between them
    // blocks it (a character of class 0, or of a class not below its own).
    std::u32string out;
    out.reserve(d.size());
    size_t starter = std::u32string::npos;
    uint8_t lastClass = 0;
    for (char32_t ch : d) {
        const uint32_t c = static_cast<uint32_t>(ch);
        const uint8_t cc = combiningClass(c);
        if (starter != std::u32string::npos) {
            const bool blocked = out.size() - 1 != starter && (lastClass == 0 || lastClass >= cc);
            if (!blocked) {
                if (const uint32_t joined = compose(static_cast<uint32_t>(out[starter]), c)) {
                    out[starter] = static_cast<char32_t>(joined);
                    continue;
                }
            }
        }
        if (cc == 0) starter = out.size();
        lastClass = cc;
        out.push_back(ch);
    }
    return out;
}

std::string normalize(const std::string& s, bool compose_, bool compat) {
    if (isAscii(s)) return s;
    return toUtf8(normalize(fromUtf8(s), compose_, compat));
}

// ---- Collation: UTS #10 with CLDR's root order ----

namespace {

#include "unicode_collation.inc"

using namespace unicode_collation;

// A collation element: primary * 2^14 + secondary * 2^5 + tertiary.
uint32_t primaryOf(uint32_t e) { return e >> 14; }
uint32_t secondaryOf(uint32_t e) { return (e >> 5) & 0x1FF; }
uint32_t tertiaryOf(uint32_t e) { return e & 0x1F; }

// The elements the table gives code point c, added to out; false where it names none.
bool singleElements(uint32_t c, std::vector<uint32_t>& out) {
    const auto* end = kCollRuns + std::size(kCollRuns);
    const auto* at = std::upper_bound(kCollRuns, end, c, [](uint32_t v, const CollRun& r) { return v < (r.key >> 5); });
    if (at == kCollRuns) return false;
    --at;
    const uint32_t first = at->key >> 5;
    if (c >= first + at->count) return false;
    if (at->count > 1) {
        out.push_back(kCollElements[at->element] + (c - first) * 16384u);
    } else {
        out.insert(out.end(), kCollElements + at->element, kCollElements + at->element + (at->key & 31));
    }
    return true;
}

// The contraction that is exactly seq, or null.
const CollContraction* contraction(const char32_t* seq, size_t n) {
    size_t lo = 0, hi = std::size(kCollContractions);
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        const CollContraction& k = kCollContractions[mid];
        int c = 0;
        for (size_t i = 0; i < n && i < k.length && c == 0; ++i) {
            const uint32_t a = kCollContractionChars[k.chars + i], b = static_cast<uint32_t>(seq[i]);
            c = a < b ? -1 : a > b ? 1 : 0;
        }
        if (c == 0) c = k.length < n ? -1 : k.length > n ? 1 : 0;
        if (c == 0) return &k;
        if (c < 0) lo = mid + 1; else hi = mid;
    }
    return nullptr;
}

// True when a contraction begins with code point c.
bool startsContraction(uint32_t c) {
    size_t lo = 0, hi = std::size(kCollContractions);
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (kCollContractionChars[kCollContractions[mid].chars] < c) lo = mid + 1; else hi = mid;
    }
    return lo < std::size(kCollContractions) && kCollContractionChars[kCollContractions[lo].chars] == c;
}

// The implicit elements of a code point the table does not name (UTS #10 section 10.1).
void implicitElements(uint32_t c, std::vector<uint32_t>& out) {
    uint32_t aaaa = 0xFBC0 + (c >> 15), bbbb = (c & 0x7FFF) | 0x8000;
    const auto* end = kCollImplicit + std::size(kCollImplicit);
    const auto* at = std::upper_bound(kCollImplicit, end, c, [](uint32_t v, const CollImplicit& r) { return v < r.first; });
    if (at != kCollImplicit && c <= (at - 1)->last) {
        const CollImplicit& r = *(at - 1);
        if (r.from < 0) {
            aaaa = r.base + (c >> 15);
        } else {
            aaaa = r.base;
            bbbb = (c - static_cast<uint32_t>(r.from)) | 0x8000;
        }
    }
    out.push_back(aaaa * 16384u + 0x20u * 32u + 2u);
    out.push_back(bbbb * 16384u);
}

void addElements(const char32_t* seq, size_t n, const CollContraction* k, std::vector<uint32_t>& out) {
    if (k) {
        out.insert(out.end(), kCollElements + k->element, kCollElements + k->element + k->elements);
    } else if (!singleElements(static_cast<uint32_t>(seq[0]), out)) {
        implicitElements(static_cast<uint32_t>(seq[0]), out);
    }
    (void)n;
}

// The collation elements of text (UTS #10 S1 and S2: NFD, then the longest match at each place,
// contiguous and then with the unblocked non-starters that follow it).
std::vector<uint32_t> collationElements(const std::u32string& text) {
    std::u32string s = normalize(text, false, false);
    std::vector<uint32_t> out;
    out.reserve(s.size() + 4);
    std::u32string seq;
    size_t i = 0;
    while (i < s.size()) {
        const uint32_t c = static_cast<uint32_t>(s[i]);
        if (!startsContraction(c)) {
            if (!singleElements(c, out)) implicitElements(c, out);
            ++i;
            continue;
        }
        // S2.1: the longest contiguous match.
        size_t length = 1;
        const CollContraction* match = nullptr;
        for (size_t n = std::min<size_t>(s.size() - i, 8); n >= 2; --n) {
            if (const CollContraction* k = contraction(s.data() + i, n)) {
                match = k;
                length = n;
                break;
            }
        }
        seq.assign(s, i, length);
        // S2.1.1 to S2.1.3: each non-starter after it, not blocked from it, that makes a longer match.
        size_t j = i + length;
        uint8_t lastSkipped = 0;
        while (j < s.size()) {
            const uint8_t cc = combiningClass(static_cast<uint32_t>(s[j]));
            if (cc == 0) break;
            if (cc > lastSkipped) {
                seq.push_back(s[j]);
                if (const CollContraction* k = contraction(seq.data(), seq.size())) {
                    match = k;
                    s.erase(j, 1);
                    continue;
                }
                seq.pop_back();
            }
            lastSkipped = cc;
            ++j;
        }
        addElements(seq.data(), seq.size(), match, out);
        i += length;
    }
    return out;
}

}  // namespace

int compareCollated(const std::u32string& a, const std::u32string& b) {
    if (a == b) return 0;
    const std::vector<uint32_t> x = collationElements(a), y = collationElements(b);
    // Level by level, each the nonzero weights of that level in order.
    uint32_t (*levels[3])(uint32_t) = {primaryOf, secondaryOf, tertiaryOf};
    for (auto weight : levels) {
        size_t i = 0, j = 0;
        while (true) {
            while (i < x.size() && weight(x[i]) == 0) ++i;
            while (j < y.size() && weight(y[j]) == 0) ++j;
            if (i == x.size() || j == y.size()) {
                if (i != x.size()) return 1;
                if (j != y.size()) return -1;
                break;
            }
            const uint32_t p = weight(x[i]), q = weight(y[j]);
            if (p != q) return p < q ? -1 : 1;
            ++i;
            ++j;
        }
    }
    return 0;
}

int compareCollated(const std::string& a, const std::string& b, uint32_t keptSurrogates) {
    if (a == b) return 0;
    auto points = [keptSurrogates](const std::string& text) {
        std::u32string p = fromUtf8(text);
        for (char32_t& ch : p) {
            const uint32_t c = static_cast<uint32_t>(ch);
            if (keptSurrogates && c >= keptSurrogates && c < keptSurrogates + 0x800) ch = static_cast<char32_t>(c - keptSurrogates + 0xD800);
        }
        return p;
    };
    return compareCollated(points(a), points(b));
}

}  // namespace ww::unicode
