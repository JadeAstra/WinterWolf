// Shaping the scripts of India that have rules of their own (Devanagari, Bengali, Gurmukhi,
// Gujarati, Oriya, Tamil, Telugu, Kannada, Malayalam), Khmer and Myanmar.
//
// They are written by syllables. A syllable has one main letter, its base; consonants before it
// lose their own vowel and take a half form, those after it go under or behind it, a "ra" at the
// start becomes a hook over it (reph), and some vowel signs that are read after the letter are
// drawn before it. So the characters are parted into syllables (Grammar), each given the place in
// the syllable it is drawn in (Place), and moved there; the font's features then make the forms,
// and what depends on which forms came of it is moved once more.

#include <algorithm>

#include "shape.h"

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

namespace {

// What a character is in a syllable.
enum Kind : uint8_t {
    X = 0, C, V, N, H, ZWNJ, ZWJ, M, SM, A, Placeholder, Circle, RS, MPst, Repha, Ra, CM, Symbol, CS,
    VAbv = 20, VBlw, VPre, VPst, Robatic = 25, Xgroup, Ygroup,
    VS = 30, As = 32, MH = 35, MR, MW, MY, PT, ML = 41,
};

// Where in a syllable it is drawn, in order.
enum Place : uint8_t {
    Start = 0, BecomesReph, PreMatra, PreConsonant, Base, AfterMain, Above, BeforeSub, Below, AfterSub, BeforePost, Post, AfterPost, Sign, End,
};

constexpr uint64_t bit(int kind) { return 1ull << kind; }
constexpr uint64_t kConsonants = bit(C) | bit(CS) | bit(Ra) | bit(CM) | bit(V) | bit(Placeholder) | bit(Circle);
constexpr uint64_t kMyanmarConsonants = bit(C) | bit(CS) | bit(Ra) | bit(V) | bit(Placeholder) | bit(Circle);
constexpr uint64_t kJoiners = bit(ZWJ) | bit(ZWNJ);
constexpr uint64_t kMatras = bit(M) | bit(MPst);

// A glyph several melted into is none of them any more.
bool any(const Glyph& g, uint64_t kinds) { return !g.ligated && (bit(g.kind) & kinds) != 0; }

Kind kindOfCharacter(uint32_t c) {
    // Where Unicode's syllable categories and what fonts are made for differ.
    if (c >= 0xFE00 && c <= 0xFE0F) return VS;
    if ((c >= 0x1CE2 && c <= 0x1CE8) || c == 0x1CED) return A;
    if ((c >= 0xA8F2 && c <= 0xA8F7) || (c >= 0x1CE9 && c <= 0x1CEC) || (c >= 0x1CEE && c <= 0x1CF1)) return Symbol;
    if ((c >= 0x1069 && c <= 0x106D) || c == 0x1063 || c == 0x1064 || c == 0xAA7B) return PT;
    if ((c >= 0x1087 && c <= 0x108D) || (c >= 0x109A && c <= 0x109C) || c == 0x1038 || c == 0x108F) return SM;
    if (c >= 0x25FB && c <= 0x25FE) return Placeholder;
    switch (c) {
        case 0x2015: case 0x2022: case 0x09FC: case 0x0C80: case 0x0D04: case 0x17D9: case 0x104A: return Placeholder;
        case 0x25CC: return Circle;
        case 0x0930: case 0x09B0: case 0x09F0: case 0x0A30: case 0x0AB0: case 0x0B30: case 0x0BB0: case 0x0C30: case 0x0CB0: case 0x0D30:
        case 0x179A: case 0x1004: case 0x101B: case 0x105A: return Ra;
        case 0x0953: case 0x0954: case 0x11301: case 0x11302: case 0x11303: return SM;
        case 0x0A40: return MPst;
        case 0x0A72: case 0x0A73: case 0x1CF5: case 0x1CF6: case 0x104E: return C;
        case 0x0A51: return M;
        case 0x0AFB: case 0x0B55: case 0x1133B: case 0x1133C: return N;
        case 0x17CC: case 0x17C9: case 0x17CA: return Robatic;
        case 0x17C6: case 0x17CB: case 0x17CD: case 0x17CE: case 0x17CF: case 0x17D0: case 0x17D1: return Xgroup;
        case 0x17C7: case 0x17C8: case 0x17DD: case 0x17D3: return Ygroup;
        case 0x1032: case 0x1036: return A;
        case 0x103A: return As;
        case 0x103E: return MH;
        case 0x1060: return ML;
        case 0x103C: return MR;
        case 0x103D: case 0x1082: return MW;
        case 0x103B: case 0x105E: case 0x105F: return MY;
        default: break;
    }
    switch (kindOf(c).syllabic) {
        case Syllabic::Avagraha: return Symbol;
        case Syllabic::Bindu: case Syllabic::GeminationMark: case Syllabic::SyllableModifier: case Syllabic::Visarga: return SM;
        case Syllabic::CantillationMark: return A;
        case Syllabic::Consonant: case Syllabic::ConsonantDead: case Syllabic::ConsonantHeadLetter: case Syllabic::ConsonantInitialPostfixed: return C;
        case Syllabic::ConsonantFinal: case Syllabic::ConsonantMedial: case Syllabic::ConsonantSubjoined: case Syllabic::ConsonantSucceedingRepha: return CM;
        case Syllabic::ConsonantKiller: case Syllabic::PureKiller: case Syllabic::VowelDependent: return M;
        case Syllabic::ConsonantPlaceholder: case Syllabic::BrahmiJoiningNumber: case Syllabic::Number: case Syllabic::NumberJoiner: return Placeholder;
        case Syllabic::ConsonantPrecedingRepha: return Repha;
        case Syllabic::ConsonantWithStacker: return CS;
        case Syllabic::InvisibleStacker: case Syllabic::Virama: return H;
        case Syllabic::Joiner: return ZWJ;
        case Syllabic::NonJoiner: return ZWNJ;
        case Syllabic::Nukta: case Syllabic::ToneMark: return N;
        case Syllabic::RegisterShifter: return RS;
        case Syllabic::Vowel: case Syllabic::VowelIndependent: return V;
        default: return X;
    }
}

enum Side { SideNone, SidePre, SideAbove, SideBelow, SidePost, SideMain };
Side sideOf(uint32_t c) {
    switch (kindOf(c).positional) {
        case Positional::Left: case Positional::VisualOrderLeft: return SidePre;
        case Positional::Top: case Positional::TopAndLeft: return SideAbove;
        case Positional::Bottom: case Positional::TopAndBottom: case Positional::TopAndBottomAndLeft: case Positional::BottomAndLeft: return SideBelow;
        case Positional::NotApplicable: return SideNone;
        case Positional::Overstruck: return SideMain;
        default: return SidePost;
    }
}

// Where a vowel sign goes among what surrounds the base, script by script.
Place matraPlace(uint32_t c, Side side) {
    const uint32_t block = c >> 7;  // each of these scripts has 128 characters: 0x12 is Devanagari's
    const bool telugu = block == 0x18, kannada = block == 0x19;
    switch (side) {
        case SidePre: return PreMatra;
        case SidePost:
            if (telugu) return c <= 0x0C42 ? BeforeSub : AfterSub;
            if (kannada) return c < 0x0CC3 || c > 0x0CD6 ? BeforeSub : AfterSub;
            return block == 0x12 ? AfterSub : block >= 0x13 && block <= 0x1A ? AfterPost : AfterSub;
        case SideAbove:
            if (telugu || kannada) return BeforeSub;
            return block == 0x14 ? AfterPost : block == 0x16 ? AfterMain : AfterSub;
        case SideBelow:
            if (telugu || kannada) return BeforeSub;
            return block == 0x14 || block == 0x15 || block == 0x17 || block == 0x1A ? AfterPost : AfterSub;
        default: return AfterMain;
    }
}

Place placeOfCharacter(uint32_t c, Kind kind) {
    if ((bit(kind) & kConsonants) != 0) return Base;
    if ((bit(kind) & kMatras) != 0) return c == 0x0A51 ? Below : matraPlace(c, sideOf(c));
    if (c == 0x0B01) return BeforeSub;
    if (kind == SM || kind == A || kind == Symbol) return Sign;
    return End;
}

// The syllables: a number to each glyph's, and its kind.
void findSyllables(Buffer& b, const Grammar& grammar, int other) {
    std::vector<uint8_t> kinds(b.in.size());
    for (size_t i = 0; i < b.in.size(); i++) kinds[i] = b.in[i].kind;
    int serial = 1;
    for (size_t from = 0; from < kinds.size();) {
        int kind = other;
        size_t length = grammar.match(kinds.data() + from, kinds.size() - from, kind);
        if (length == 0) {
            length = 1;
            kind = other;
        }
        for (size_t i = from; i < from + length; i++) {
            b.in[i].syllable = static_cast<uint8_t>(serial);
            b.in[i].syllableKind = static_cast<uint8_t>(kind);
        }
        if (++serial == 256) serial = 1;
        from += length;
    }
}

void reverse(Buffer& b, size_t from, size_t to) { std::reverse(b.in.begin() + static_cast<ptrdiff_t>(from), b.in.begin() + static_cast<ptrdiff_t>(to)); }

// Vowel signs before the letter are drawn in the order opposite to the one they are read in, each
// with what is on it.
void turnMatras(Buffer& b, size_t first, size_t last, uint64_t matras) {
    if (first >= last) return;
    reverse(b, first, last + 1);
    size_t from = first;
    for (size_t k = first; k <= last; k++) {
        if ((bit(b.in[k].kind) & matras) == 0) continue;
        reverse(b, from, k + 1);
        from = k + 1;
    }
}

// ---- The scripts of India ----

enum IndicSyllable { ConsonantSyllable, VowelSyllable, StandaloneCluster, SymbolCluster, BrokenCluster, OtherCluster };

const Grammar& indicGrammar() {
    static const Grammar grammar(
        {{"C", C}, {"V", V}, {"N", N}, {"H", H}, {"ZWNJ", ZWNJ}, {"ZWJ", ZWJ}, {"M", M}, {"SM", SM}, {"A", A}, {"PLACEHOLDER", Placeholder}, {"CIRCLE", Circle}, {"RS", RS}, {"MPst", MPst},
         {"Repha", Repha}, {"Ra", Ra}, {"CM", CM}, {"Symbol", Symbol}, {"CS", CS}},
        {{"c", "(C | Ra)"},
         {"n", "((ZWNJ? RS)? (N N?)?)"},
         {"z", "(ZWJ | ZWNJ)"},
         {"reph", "(Ra H | Repha)"},
         {"cn", "c ZWJ? n?"},
         {"matra_group", "z* (M | SM? MPst) N? H?"},
         {"tail", "(z? SM SM? ZWNJ?)? A*"},
         {"halant_group", "(z? H (ZWJ N?)?)"},
         {"final_halant", "(halant_group | H ZWNJ)"},
         {"halant_or_matra", "(final_halant | matra_group*)"},
         {"rest", "(halant_group cn)* CM? halant_or_matra tail"}},
        {{"consonant", "(Repha | CS)? cn rest"},
         {"vowel", "reph? V n? (ZWJ | rest)"},
         {"standalone", "((Repha | CS)? PLACEHOLDER | reph? CIRCLE) n? rest"},
         {"symbol", "Symbol N? tail"},
         {"broken", "reph? n? rest"}});
    return grammar;
}

struct IndicScript {
    uint32_t script;
    uint32_t virama;
    Place reph;
    enum { Implied, WithJoiner, OwnCharacter } rephBy;  // how a "ra" asks to be a hook
    bool belowBefore;                                   // letters before the base may go below too
};

const IndicScript& scriptOfPlan(const Plan& plan) {
    static const IndicScript scripts[] = {
        {tag("Deva"), 0x094D, BeforePost, IndicScript::Implied, true},   {tag("Beng"), 0x09CD, AfterSub, IndicScript::Implied, true},
        {tag("Guru"), 0x0A4D, BeforeSub, IndicScript::Implied, true},    {tag("Gujr"), 0x0ACD, BeforePost, IndicScript::Implied, true},
        {tag("Orya"), 0x0B4D, AfterMain, IndicScript::Implied, true},    {tag("Taml"), 0x0BCD, AfterPost, IndicScript::Implied, true},
        {tag("Telu"), 0x0C4D, AfterPost, IndicScript::WithJoiner, false}, {tag("Knda"), 0x0CCD, AfterPost, IndicScript::Implied, false},
        {tag("Mlym"), 0x0D4D, AfterMain, IndicScript::OwnCharacter, true},
    };
    for (const IndicScript& s : scripts)
        if (s.script == plan.script) return s;
    return scripts[0];
}

// One syllable's work, with what it asks of the plan.
struct Indic {
    const Plan& plan;
    const Shaping& s;
    Buffer& b;
    const IndicScript& script;
    // Fonts made to the first specification have the script's older tag, and order things otherwise.
    const bool old;
    const uint32_t rphf, pref, blwf, half, abvf, pstf, init;

    Indic(const Plan& p, const Shaping& sh, Buffer& buffer)
        : plan(p), s(sh), b(buffer), script(scriptOfPlan(p)), old((p.chosen[kGsub] & 0xFF) != '2'), rphf(p.mask(tag("rphf"))), pref(p.mask(tag("pref"))),
          blwf(p.mask(tag("blwf"))), half(p.mask(tag("half"))), abvf(p.mask(tag("abvf"))), pstf(p.mask(tag("pstf"))), init(p.mask(tag("init"))) {}

    Glyph& at(size_t i) { return b.in[i]; }
    bool would(uint32_t feature, const int* glyphs, size_t count) const {
        return plan.wouldSubstitute(s.layout, feature, glyphs, count, !old && script.script != tag("Mlym"));
    }

    // Where a consonant goes when it is not the base: by what the font has a form for.
    void placeConsonants() {
        const int virama = s.face.glyphIndex(script.virama);
        if (virama == 0) return;
        for (Glyph& g : b.in) {
            if (g.place != Base) continue;
            const int glyphs[3] = {virama, g.glyph, virama};
            const auto either = [&](uint32_t feature) { return would(feature, glyphs, 2) || would(feature, glyphs + 1, 2); };
            if (either(tag("blwf")) || either(tag("vatu"))) g.place = Below;
            else if (either(tag("pstf")) || either(tag("pref"))) g.place = Post;
        }
    }

    // Before the font's forms are made.
    void first(size_t start, size_t end) {
        if (script.script == tag("Knda") && start + 3 <= end && any(at(start), bit(Ra)) && any(at(start + 1), bit(H)) && any(at(start + 2), bit(ZWJ))) {
            b.join(start + 1, start + 3);
            std::swap(at(start + 1), at(start + 2));
        }

        // The base: the last consonant with no form below or behind another.
        size_t base = end, limit = start;
        bool reph = false;
        if (rphf != 0 && start + 3 <= end &&
            ((script.rephBy == IndicScript::Implied && !any(at(start + 2), kJoiners)) || (script.rephBy == IndicScript::WithJoiner && at(start + 2).kind == ZWJ))) {
            const int glyphs[3] = {at(start).glyph, at(start + 1).glyph, at(start + 2).glyph};
            if (would(tag("rphf"), glyphs, 2) || (script.rephBy == IndicScript::WithJoiner && would(tag("rphf"), glyphs, 3))) {
                limit += 2;
                while (limit < end && any(at(limit), kJoiners)) limit++;
                base = start;
                reph = true;
            }
        } else if (script.rephBy == IndicScript::OwnCharacter && at(start).kind == Repha) {
            limit += 1;
            while (limit < end && any(at(limit), kJoiners)) limit++;
            base = start;
            reph = true;
        }
        bool below = false;
        for (size_t i = end; i > limit;) {
            i--;
            if (any(at(i), kConsonants)) {
                base = i;
                if (at(i).place != Below && (at(i).place != Post || below)) break;
                if (at(i).place == Below) below = true;
            } else if (start < i && at(i).kind == ZWJ && at(i - 1).kind == H) {
                break;  // a half form asked for
            }
        }
        if (reph && base == start && limit - base <= 2) reph = false;  // there is no other: the "ra" is the base

        for (size_t i = start; i < base; i++) at(i).place = std::min<uint8_t>(PreConsonant, at(i).place);
        if (base < end) at(base).place = Base;
        if (reph) at(start).place = BecomesReph;

        // The older way: the first virama after the base goes behind the last consonant.
        if (old) {
            const bool once = script.script == tag("Knda");
            for (size_t i = base + 1; i < end; i++) {
                if (at(i).kind != H) continue;
                size_t j = end - 1;
                while (j > i && !any(at(j), kConsonants) && !(once && at(j).kind == H)) j--;
                if (at(j).kind != H && j > i) std::rotate(b.in.begin() + static_cast<ptrdiff_t>(i), b.in.begin() + static_cast<ptrdiff_t>(i + 1), b.in.begin() + static_cast<ptrdiff_t>(j + 1));
                break;
            }
        }

        // What has no place of its own goes with what is before it.
        uint8_t last = Start;
        for (size_t i = start; i < end; i++) {
            Glyph& g = at(i);
            if ((bit(g.kind) & (kJoiners | bit(N) | bit(RS) | bit(CM) | bit(H))) != 0) {
                g.place = last;
                if (g.kind == H && g.place == PreMatra) {
                    // But a virama does not go with a vowel sign to the front.
                    for (size_t j = i; j > start; j--) {
                        if (at(j - 1).place == PreMatra) continue;
                        g.place = at(j - 1).place;
                        break;
                    }
                }
            } else if (g.place != Sign) {
                if (g.kind == MPst && i > start && at(i - 1).kind == SM) at(i - 1).place = g.place;
                last = g.place;
            }
        }
        // A consonant after the base takes along what is before it, from the last consonant or vowel on.
        size_t from = base;
        for (size_t i = base + 1; i < end; i++) {
            if (any(at(i), kConsonants)) {
                for (size_t j = from + 1; j < i; j++)
                    if (at(j).place < Sign) at(j).place = at(i).place;
                from = i;
            } else if ((bit(at(i).kind) & kMatras) != 0) {
                from = i;
            }
        }

        // Everything to its place. Which glyphs then share a cluster: those that changed places
        // with each other, from the base on.
        std::vector<size_t> was(end - start);
        for (size_t i = 0; i < was.size(); i++) was[i] = i;
        std::stable_sort(was.begin(), was.end(), [&](size_t x, size_t y) { return at(start + x).place < at(start + y).place; });
        const std::vector<Glyph> before(b.in.begin() + static_cast<ptrdiff_t>(start), b.in.begin() + static_cast<ptrdiff_t>(end));
        for (size_t i = 0; i < was.size(); i++) at(start + i) = before[was[i]];
        size_t firstMatra = end, lastMatra = end;
        base = end;
        for (size_t i = start; i < end; i++) {
            if (at(i).place == Base) {
                base = i;
                break;
            }
            if (at(i).place != PreMatra) continue;
            if (firstMatra == end) firstMatra = i;
            lastMatra = i;
        }
        turnMatras(b, firstMatra, lastMatra, kMatras);
        if (old || end - start > 127) {
            b.join(base, end);
        } else {
            std::vector<bool> seen(was.size(), false);
            for (size_t i = base; i < end; i++) {
                if (seen[i - start]) continue;
                size_t low = i, high = i;
                for (size_t j = start + was[i - start]; j != i; j = start + was[j - start]) {
                    low = std::min(low, j);
                    high = std::max(high, j);
                    if (seen[j - start]) break;
                    seen[j - start] = true;
                }
                b.join(std::max(base, low), high + 1);
            }
        }

        // Which features each takes part in.
        for (size_t i = start; i < end && at(i).place == BecomesReph; i++) at(i).mask |= rphf;
        for (size_t i = start; i < base; i++) at(i).mask |= half | (!old && script.belowBefore ? blwf : 0);
        for (size_t i = base + 1; i < end; i++) at(i).mask |= blwf | abvf | pstf;
        if (old && script.script == tag("Deva")) {
            // A "ra" under a half form.
            for (size_t i = start; i + 1 < base; i++) {
                if (at(i).kind != Ra || at(i + 1).kind != H || (i + 2 != base && at(i + 2).kind == ZWJ)) continue;
                at(i).mask |= blwf;
                at(i + 1).mask |= blwf;
            }
        }
        if (pref != 0 && base + 2 < end) {
            for (size_t i = base + 1; i + 1 < end; i++) {
                const int glyphs[2] = {at(i).glyph, at(i + 1).glyph};
                if (!would(tag("pref"), glyphs, 2)) continue;
                at(i).mask |= pref;
                at(i + 1).mask |= pref;
                break;
            }
        }
        // A non-joiner keeps what is before it from taking a half form.
        for (size_t i = start + 1; i < end; i++) {
            if (!any(at(i), kJoiners)) continue;
            size_t j = i;
            do {
                j--;
                if (at(i).kind == ZWNJ) at(j).mask &= ~half;
            } while (j > start && !any(at(j), kConsonants));
        }
    }

    static bool melted(const Glyph& g) { return g.ligated && !g.multiplied; }

    // After they are made.
    void last(size_t start, size_t end, int virama) {
        if (virama != 0) {
            // A virama that was melted and split again is a virama.
            for (size_t i = start; i < end; i++) {
                Glyph& g = at(i);
                if (g.glyph != virama || !g.ligated || !g.multiplied) continue;
                g.kind = H;
                g.ligated = g.multiplied = false;
            }
        }
        const bool noHalves = script.script == tag("Mlym") || script.script == tag("Taml");
        bool tryPref = pref != 0;
        size_t base = start;
        for (; base < end; base++) {
            if (at(base).place < Base) continue;
            if (tryPref && base + 1 < end) {
                for (size_t i = base + 1; i < end; i++) {
                    if ((at(i).mask & pref) == 0) continue;
                    if (!(at(i).substituted && melted(at(i)))) {
                        // It might have gone before the base, but the font made no such form.
                        base = i;
                        while (base < end && any(at(base), bit(H))) base++;
                        if (base < end) at(base).place = Base;
                        tryPref = false;
                    }
                    break;
                }
                if (base == end) break;
            }
            if (script.script == tag("Mlym")) {
                // Past letters that did not take the form below they could have had.
                for (size_t i = base + 1; i < end; i++) {
                    while (i < end && any(at(i), kJoiners)) i++;
                    if (i == end || !any(at(i), bit(H))) break;
                    i++;
                    while (i < end && any(at(i), kJoiners)) i++;
                    if (i < end && any(at(i), kConsonants) && at(i).place == Below) {
                        base = i;
                        at(base).place = Base;
                    }
                }
            }
            if (start < base && at(base).place > Base) base--;
            break;
        }
        if (base == end && start < base && any(at(base - 1), bit(ZWJ))) base--;
        if (base < end)
            while (start < base && any(at(base), bit(N) | bit(H))) base--;

        // A vowel sign before the letter comes nearer to it, past the letters whose virama shows.
        if (start + 1 < end && start < base) {
            size_t to = base == end ? base - 2 : base - 1;
            if (!noHalves) {
                while (true) {
                    while (to > start && !any(at(to), kMatras | bit(H))) to--;
                    if (any(at(to), bit(H)) && at(to).place != PreMatra) {
                        if (to + 1 < end && at(to + 1).kind == ZWJ && to > start) {
                            to--;
                            continue;
                        }
                    } else {
                        to = start;
                    }
                    break;
                }
            }
            if (start < to && at(to).place != PreMatra) {
                for (size_t i = to; i > start; i--) {
                    if (at(i - 1).place != PreMatra) continue;
                    const size_t from = i - 1;
                    if (from < base && base <= to) base--;
                    std::rotate(b.in.begin() + static_cast<ptrdiff_t>(from), b.in.begin() + static_cast<ptrdiff_t>(from + 1), b.in.begin() + static_cast<ptrdiff_t>(to + 1));
                    b.join(to, std::min(end, base + 1));
                    to--;
                }
            } else {
                for (size_t i = start; i < base; i++) {
                    if (at(i).place != PreMatra) continue;
                    b.join(i, std::min(end, base + 1));
                    break;
                }
            }
        }

        // The hook that "ra" became goes over the base or behind it. One written as two characters
        // must have become one; one that is a character must not have melted into another.
        if (start + 1 < end && at(start).place == BecomesReph && (at(start).kind == Repha) != melted(at(start))) {
            const size_t to = rephTo(start, base, end);
            moveGlyph(b, start, to);
            if (start < base && base <= to) base--;
        }

        // A "ra" that goes before the base, by the same way as vowel signs do.
        if (tryPref && base + 1 < end) {
            for (size_t i = base + 1; i < end; i++) {
                if ((at(i).mask & pref) == 0) continue;
                if (melted(at(i))) {
                    size_t to = base;
                    if (!noHalves)
                        while (to > start && !any(at(to - 1), kMatras | bit(H))) to--;
                    if (to > start && any(at(to - 1), bit(H)) && to < end && any(at(to), kJoiners)) to++;
                    moveGlyph(b, i, to);
                    if (to <= base && base < i) base++;
                }
                break;
            }
        }

        // A vowel sign that starts a word has a form for it.
        if (at(start).place == PreMatra) {
            const auto wordGoesOn = [&] {
                const char major = unicode::major(at(start - 1).category);
                return major == 'L' || major == 'M' || major == 'C';
            };
            if (start == 0 || !wordGoesOn()) at(start).mask |= init;
        }
    }

    size_t rephTo(size_t start, size_t base, size_t end) {
        // After the first virama that shows, and a joiner behind it.
        const auto afterVirama = [&](size_t& to) {
            to = start + 1;
            while (to < base && !any(at(to), bit(H))) to++;
            if (to >= base) return false;
            if (to + 1 < base && any(at(to + 1), kJoiners)) to++;
            return true;
        };
        size_t to = 0;
        if (script.reph != AfterPost) {
            if (afterVirama(to)) return to;
            if (script.reph == AfterMain) {
                to = base;
                while (to + 1 < end && at(to + 1).place <= AfterMain) to++;
                if (to < end) return to;
            }
            if (script.reph == AfterSub) {
                to = base;
                while (to + 1 < end && at(to + 1).place != Post && at(to + 1).place != AfterPost && at(to + 1).place != Sign) to++;
                if (to < end) return to;
            }
        }
        if (afterVirama(to)) return to;
        to = end - 1;
        while (to > start && at(to).place == Sign) to--;
        // Before a virama that is on a vowel sign.
        if (any(at(to), bit(H))) {
            const size_t whole = to;
            for (size_t i = base + 1; i < whole; i++)
                if ((bit(at(i).kind) & kMatras) != 0) to--;
        }
        return to;
    }
};

void indicSyllables(const Plan&, const Shaping&, Buffer& b) { findSyllables(b, indicGrammar(), OtherCluster); }

void indicFirst(const Plan& plan, const Shaping& s, Buffer& b) {
    Indic indic(plan, s, b);
    indic.placeConsonants();
    insertCircles(s, b, BrokenCluster, Circle, Repha, End);
    for (size_t from = 0; from < b.in.size();) {
        const size_t to = syllableEnd(b, from);
        const int kind = b.in[from].syllableKind;
        if (kind == ConsonantSyllable || kind == VowelSyllable || kind == StandaloneCluster || kind == BrokenCluster) indic.first(from, to);
        from = to;
    }
}

void indicLast(const Plan& plan, const Shaping& s, Buffer& b) {
    Indic indic(plan, s, b);
    const int virama = s.face.glyphIndex(indic.script.virama);
    for (size_t from = 0; from < b.in.size();) {
        const size_t to = syllableEnd(b, from);
        indic.last(from, to, virama);
        from = to;
    }
}

void indicFeatures(Plan& plan) {
    constexpr unsigned own = kSeesJoiners | kWithinSyllable;
    plan.pause(indicSyllables);
    plan.enable(tag("locl"), kWithinSyllable);
    plan.enable(tag("ccmp"), kWithinSyllable);
    plan.pause(indicFirst);
    struct Basic {
        uint32_t tag;
        bool everywhere;
    };
    for (const Basic& f : {Basic{tag("nukt"), true}, Basic{tag("akhn"), true}, Basic{tag("rphf"), false}, Basic{tag("rkrf"), true}, Basic{tag("pref"), false}, Basic{tag("blwf"), false},
                           Basic{tag("abvf"), false}, Basic{tag("half"), false}, Basic{tag("pstf"), false}, Basic{tag("vatu"), true}, Basic{tag("cjct"), true}}) {
        plan.add(f.tag, own | (f.everywhere ? kEverywhere : 0u));
        plan.pause();
    }
    plan.pause(indicLast);
    plan.add(tag("init"), own);
    for (const uint32_t f : {tag("pres"), tag("abvs"), tag("blws"), tag("psts"), tag("haln")}) plan.enable(f, own);
}

void setKinds(const Plan&, const Shaping&, Buffer& b) {
    for (Glyph& g : b.in) {
        const Kind kind = kindOfCharacter(g.character);
        g.kind = kind;
        g.place = placeOfCharacter(g.character, kind);
    }
}

bool indicParts(uint32_t c, uint32_t& a, uint32_t& d) {
    // Letters that are drawn whole, though Unicode takes them apart.
    if (c == 0x0931 || c == 0x09DC || c == 0x09DD || c == 0x0B94) return false;
    return unicode::canonicalParts(c, a, d);
}

// A vowel sign in two parts, on both sides of its letter, is not put together again.
uint32_t joinedLetters(const Plan&, uint32_t a, uint32_t d) {
    if (unicode::major(unicode::category(a)) == 'M') return 0;
    if (a == 0x09AF && d == 0x09BC) return 0x09DF;
    return unicode::canonicalJoined(a, d);
}

// ---- Khmer ----

enum KhmerSyllable { KhmerConsonant, KhmerBroken, KhmerOther };

const Grammar& khmerGrammar() {
    static const Grammar grammar({{"C", C}, {"V", V}, {"H", H}, {"ZWNJ", ZWNJ}, {"ZWJ", ZWJ}, {"PLACEHOLDER", Placeholder}, {"CIRCLE", Circle}, {"Ra", Ra}, {"VAbv", VAbv}, {"VBlw", VBlw},
                                  {"VPre", VPre}, {"VPst", VPst}, {"Robatic", Robatic}, {"Xgroup", Xgroup}, {"Ygroup", Ygroup}},
                                 {{"c", "(C | Ra | V)"},
                                  {"joiner", "(ZWJ | ZWNJ)"},
                                  {"cn", "c (joiner? Robatic)?"},
                                  {"x", "(joiner* Xgroup)*"},
                                  {"matra", "VPre? x VBlw? x (joiner? VAbv)? x VPst?"},
                                  {"tail", "x matra x (H c)? Ygroup*"},
                                  {"rest", "Robatic? (H cn)* (H | tail)"}},
                                 {{"consonant", "(cn | PLACEHOLDER | CIRCLE) rest"}, {"broken", "rest"}});
    return grammar;
}

void khmerSyllables(const Plan&, const Shaping&, Buffer& b) { findSyllables(b, khmerGrammar(), KhmerOther); }

void khmerOrder(const Plan& plan, const Shaping& s, Buffer& b) {
    insertCircles(s, b, KhmerBroken, Circle, -1, -1);
    const uint32_t pref = plan.mask(tag("pref")), cfar = plan.mask(tag("cfar")), after = plan.mask(tag("blwf")) | plan.mask(tag("abvf")) | plan.mask(tag("pstf"));
    for (size_t start = 0; start < b.in.size();) {
        const size_t end = syllableEnd(b, start);
        if (b.in[start].syllableKind == KhmerOther) {
            start = end;
            continue;
        }
        for (size_t i = start + 1; i < end; i++) b.in[i].mask |= after;
        int subscripts = 0;
        for (size_t i = start + 1; i < end; i++) {
            if (b.in[i].kind == H && subscripts <= 2 && i + 1 < end) {
                subscripts++;
                if (b.in[i + 1].kind != Ra) continue;
                // A "ro" under the letter is drawn before it.
                b.in[i].mask |= pref;
                b.in[i + 1].mask |= pref;
                b.join(start, i + 2);
                std::rotate(b.in.begin() + static_cast<ptrdiff_t>(start), b.in.begin() + static_cast<ptrdiff_t>(i), b.in.begin() + static_cast<ptrdiff_t>(i + 2));
                for (size_t j = i + 2; j < end; j++) b.in[j].mask |= cfar;
                subscripts = 2;
            } else if (b.in[i].kind == VPre) {
                moveGlyph(b, i, start);
            }
        }
        start = end;
    }
}

void khmerFeatures(Plan& plan) {
    plan.pause(khmerSyllables);
    plan.pause(khmerOrder);
    plan.enable(tag("locl"), kWithinSyllable);
    plan.enable(tag("ccmp"), kWithinSyllable);
    for (const uint32_t f : {tag("pref"), tag("blwf"), tag("abvf"), tag("pstf"), tag("cfar")}) plan.add(f, kSeesJoiners | kWithinSyllable);
    plan.pause(forgetSyllables);
    for (const uint32_t f : {tag("pres"), tag("abvs"), tag("blws"), tag("psts")}) plan.enable(f, kSeesJoiners);
}

Kind vowelKind(uint32_t c, Kind kind) {
    if (kind != M) return kind;
    switch (sideOf(c)) {
        case SidePre: return VPre;
        case SideAbove: return VAbv;
        case SideBelow: return VBlw;
        case SidePost: return VPst;
        default: return kind;
    }
}

void setVowelKinds(const Plan&, const Shaping&, Buffer& b) {
    for (Glyph& g : b.in) g.kind = vowelKind(g.character, kindOfCharacter(g.character));
}

bool khmerParts(uint32_t c, uint32_t& a, uint32_t& d) {
    // The vowel signs of two parts: the one before the letter, and the rest.
    if (c == 0x17BE || c == 0x17BF || c == 0x17C0 || c == 0x17C4 || c == 0x17C5) {
        a = 0x17C1;
        d = c;
        return true;
    }
    return unicode::canonicalParts(c, a, d);
}

// ---- Myanmar ----

enum MyanmarSyllable { MyanmarConsonant, MyanmarJoiner, MyanmarBroken, MyanmarOther };

const Grammar& myanmarGrammar() {
    static const Grammar grammar({{"C", C}, {"IV", V}, {"DB", N}, {"H", H}, {"ZWNJ", ZWNJ}, {"ZWJ", ZWJ}, {"SM", SM}, {"A", A}, {"GB", Placeholder}, {"CIRCLE", Circle}, {"Ra", Ra}, {"CS", CS},
                                  {"VAbv", VAbv}, {"VBlw", VBlw}, {"VPre", VPre}, {"VPst", VPst}, {"VS", VS}, {"As", As}, {"MH", MH}, {"MR", MR}, {"MW", MW}, {"MY", MY}, {"PT", PT}, {"ML", ML}},
                                 {{"j", "(ZWJ | ZWNJ)"},
                                  {"kinzi", "(Ra As H)"},
                                  {"c", "(C | Ra)"},
                                  {"medials", "MY? As? MR? ((MW MH? ML? | MH ML? | ML) As?)?"},
                                  {"vowels", "(VPre VS?)* VAbv* VBlw* A* (DB As?)?"},
                                  {"after", "VPst MH? ML? As* VAbv* A* (DB As?)?"},
                                  {"tone", "(SM | PT A* DB? As?)"},
                                  {"complex", "As* medials vowels after* tone* j?"},
                                  {"tail", "(H (c | IV) VS?)* (H | complex)"}},
                                 {{"consonant", "(kinzi | CS)? (c | IV | GB | CIRCLE) VS? tail"}, {"joiner", "j"}, {"broken", "kinzi? VS? tail"}});
    return grammar;
}

void myanmarSyllables(const Plan&, const Shaping&, Buffer& b) { findSyllables(b, myanmarGrammar(), MyanmarOther); }

void myanmarOrder(const Plan&, const Shaping& s, Buffer& b) {
    insertCircles(s, b, MyanmarBroken, Circle, -1, -1);
    for (size_t start = 0; start < b.in.size();) {
        const size_t end = syllableEnd(b, start);
        const int syllable = b.in[start].syllableKind;
        if (syllable != MyanmarConsonant && syllable != MyanmarBroken) {
            start = end;
            continue;
        }
        const auto kind = [&](size_t i) { return b.in[i].kind; };
        const bool reph = start + 3 <= end && kind(start) == Ra && kind(start + 1) == As && kind(start + 2) == H;
        const size_t limit = reph ? start + 3 : start;
        size_t base = reph ? start : limit;
        for (size_t i = limit; i < end; i++) {
            if (!any(b.in[i], kMyanmarConsonants)) continue;
            base = i;
            break;
        }
        size_t i = start;
        for (; i < limit; i++) b.in[i].place = AfterMain;
        for (; i < base; i++) b.in[i].place = PreConsonant;
        if (i < end) b.in[i++].place = Base;
        uint8_t place = AfterMain;
        for (; i < end; i++) {
            Glyph& g = b.in[i];
            if (g.kind == MR) {
                g.place = PreConsonant;
            } else if (g.kind == VPre) {
                g.place = PreMatra;
            } else if (g.kind == VS) {
                g.place = b.in[i - 1].place;
            } else if (place == AfterMain && g.kind == VBlw) {
                g.place = place = Below;
            } else if (place == Below && g.kind == A) {
                g.place = BeforeSub;
            } else if (place == Below && g.kind == VBlw) {
                g.place = place;
            } else if (place == Below) {
                g.place = place = AfterSub;
            } else {
                g.place = place;
            }
        }
        sortByPlace(b, start, end);
        size_t firstMatra = end, lastMatra = end;
        for (i = start; i < end; i++) {
            if (b.in[i].place != PreMatra) continue;
            if (firstMatra == end) firstMatra = i;
            lastMatra = i;
        }
        turnMatras(b, firstMatra, lastMatra, bit(VPre));
        start = end;
    }
}

void myanmarFeatures(Plan& plan) {
    plan.pause(myanmarSyllables);
    plan.enable(tag("locl"), kWithinSyllable);
    plan.enable(tag("ccmp"), kWithinSyllable);
    plan.pause(myanmarOrder);
    for (const uint32_t f : {tag("rphf"), tag("pref"), tag("blwf"), tag("pstf")}) {
        plan.enable(f, kSeesJoiner | kWithinSyllable);
        plan.pause();
    }
    plan.pause(forgetSyllables);
    for (const uint32_t f : {tag("pres"), tag("abvs"), tag("blws"), tag("psts")}) plan.enable(f, kSeesJoiner);
}

}  // namespace

// Vowels that Unicode writes as one character, written as two: kept apart, so that it shows.
void partVowels(const Plan& plan, const Shaping&, Buffer& b) {
    struct Pair {
        uint32_t letter, first, last;  // the signs that may not follow it
    };
    static const Pair pairs[] = {
        {0x0905, 0x093A, 0x093B}, {0x0905, 0x0945, 0x0946}, {0x0905, 0x0949, 0x094C}, {0x0905, 0x094F, 0x094F}, {0x0905, 0x0956, 0x0957}, {0x0905, 0x093E, 0x093E}, {0x0906, 0x093A, 0x093A}, {0x0906, 0x0945, 0x0948},
        {0x0909, 0x0941, 0x0941}, {0x090F, 0x0945, 0x0947}, {0x0985, 0x09BE, 0x09BE}, {0x098B, 0x09C3, 0x09C3}, {0x098C, 0x09E2, 0x09E2}, {0x0A05, 0x0A3E, 0x0A3E},
        {0x0A05, 0x0A48, 0x0A48}, {0x0A05, 0x0A4C, 0x0A4C}, {0x0A72, 0x0A3F, 0x0A40}, {0x0A72, 0x0A47, 0x0A47}, {0x0A73, 0x0A41, 0x0A42}, {0x0A73, 0x0A4B, 0x0A4B},
        {0x0A85, 0x0ABE, 0x0ABE}, {0x0A85, 0x0AC5, 0x0AC5}, {0x0A85, 0x0AC7, 0x0AC9}, {0x0A85, 0x0ACB, 0x0ACC}, {0x0AC5, 0x0ABE, 0x0ABE}, {0x0B05, 0x0B3E, 0x0B3E},
        {0x0B85, 0x0BC2, 0x0BC2}, {0x0B0F, 0x0B57, 0x0B57}, {0x0B13, 0x0B57, 0x0B57}, {0x0C12, 0x0C4C, 0x0C4C}, {0x0C12, 0x0C55, 0x0C55}, {0x0C3F, 0x0C55, 0x0C55}, {0x0C46, 0x0C55, 0x0C55},
        {0x0C4A, 0x0C55, 0x0C55}, {0x0C89, 0x0CBE, 0x0CBE}, {0x0C8B, 0x0CBE, 0x0CBE}, {0x0C92, 0x0CCC, 0x0CCC}, {0x0D07, 0x0D57, 0x0D57}, {0x0D09, 0x0D57, 0x0D57},
        {0x0D0E, 0x0D46, 0x0D46}, {0x0D12, 0x0D3E, 0x0D3E}, {0x0D12, 0x0D57, 0x0D57}, {0x0D85, 0x0DCF, 0x0DD1}, {0x0D8B, 0x0DDF, 0x0DDF}, {0x0D8D, 0x0DD8, 0x0DD8},
        {0x0D8F, 0x0DDF, 0x0DDF}, {0x0D91, 0x0DCA, 0x0DCA}, {0x0D91, 0x0DD9, 0x0DDA}, {0x0D91, 0x0DDC, 0x0DDE}, {0x0D94, 0x0DDF, 0x0DDF}, {0x11005, 0x11038, 0x11038},
        {0x1100B, 0x1103E, 0x1103E}, {0x1100F, 0x11042, 0x11042}, {0x11200, 0x1122C, 0x1122C}, {0x11200, 0x11231, 0x11231}, {0x11200, 0x11233, 0x11233}, {0x11206, 0x1122C, 0x1122C},
        {0x1122C, 0x11230, 0x11231}, {0x11240, 0x1122E, 0x1122E}, {0x112B0, 0x112E0, 0x112E0}, {0x112B0, 0x112E5, 0x112E8}, {0x11481, 0x114B0, 0x114B0}, {0x1148B, 0x114BA, 0x114BA},
        {0x1148D, 0x114BA, 0x114BA}, {0x114AA, 0x114B5, 0x114B6}, {0x11600, 0x11639, 0x1163A}, {0x11601, 0x11639, 0x1163A}, {0x11680, 0x116AD, 0x116AD}, {0x11680, 0x116B4, 0x116B5},
        {0x11686, 0x116B2, 0x116B2}};
    static const uint32_t scripts[] = {tag("Deva"), tag("Beng"), tag("Guru"), tag("Gujr"), tag("Orya"), tag("Taml"), tag("Telu"), tag("Knda"), tag("Mlym"), tag("Sinh"),
                                       tag("Brah"), tag("Khoj"), tag("Sind"), tag("Tirh"), tag("Modi"), tag("Takr")};
    if (std::find(std::begin(scripts), std::end(scripts), plan.script) == std::end(scripts)) return;
    std::vector<Glyph> out;
    bool parted = false;
    for (size_t i = 0; i < b.in.size(); i++) {
        const uint32_t c = b.in[i].character, before = i > 0 ? b.in[i - 1].character : 0;
        bool apart = c == 0x0907 && before == 0x094D && i > 1 && b.in[i - 2].character == 0x0930;
        for (const Pair& p : pairs) apart = apart || (p.letter == before && c >= p.first && c <= p.last);
        apart = apart && !parted;  // one circle does for three in a row
        parted = apart;
        if (apart) {
            if (out.empty()) out.assign(b.in.begin(), b.in.begin() + static_cast<ptrdiff_t>(i));
            Glyph circle = b.in[i];
            circle.character = 0x25CC;
            circle.category = unicode::category(0x25CC);
            circle.order = 0;
            circle.continues = false;
            out.push_back(circle);
        }
        if (!out.empty()) out.push_back(b.in[i]);
    }
    if (!out.empty()) b.in.swap(out);
}

const Rules& indicRules() {
    static const Rules rules = [] {
        Rules r;
        r.features = indicFeatures;
        r.overrides = [](Plan& plan) {
            plan.disable(tag("liga"));
            plan.pause(forgetSyllables);
        };
        r.before = partVowels;
        r.masks = setKinds;
        r.parts = indicParts;
        r.joined = joinedLetters;
        r.keepsWhole = Rules::No;
        r.markWidths = Rules::Keep;
        r.placesMarks = false;
        return r;
    }();
    return rules;
}

const Rules& khmerRules() {
    static const Rules rules = [] {
        Rules r;
        r.features = khmerFeatures;
        r.overrides = [](Plan& plan) {
            plan.enable(tag("clig"));
            plan.disable(tag("liga"));
        };
        r.masks = setVowelKinds;
        r.parts = khmerParts;
        r.joined = [](const Plan&, uint32_t a, uint32_t d) { return unicode::major(unicode::category(a)) == 'M' ? 0 : unicode::canonicalJoined(a, d); };
        r.keepsWhole = Rules::No;
        r.markWidths = Rules::Keep;
        r.placesMarks = false;
        return r;
    }();
    return rules;
}

const Rules& myanmarRules() {
    static const Rules rules = [] {
        Rules r;
        r.features = myanmarFeatures;
        r.masks = setVowelKinds;
        r.keepsWhole = Rules::No;
        r.markWidths = Rules::DropFirst;
        r.placing = tag("mym2");
        r.placesMarks = false;
        return r;
    }();
    return rules;
}

}  // namespace ww::text
