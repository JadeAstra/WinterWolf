// Shaping every other script written by syllables, by one set of rules for all of them: Tibetan,
// Sinhala, Javanese, Balinese, Tai Tham and some seventy more. (Microsoft's name for the scheme
// is the Universal Shaping Engine.)
//
// What a character is in a syllable comes from Unicode's own data about it, so a script newer than
// this code needs only newer tables. The joined scripts among them (Mongolian, N'Ko) get their
// letters' forms as Arabic's do; in the others a syllable's form is by its place in the word.

#include <algorithm>
#include <iterator>

#include "shape.h"

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

namespace {

// What a character is in a syllable: a base, a sign that goes over it (Abv), under (Blw), after
// (Pst) or before (Pre), by sort: F final consonants, M medial ones, CM what changes a consonant,
// V vowels, VM what changes a vowel, SM signs on symbols, FM what ends the syllable.
enum Kind : uint8_t {
    O = 0, B, N = 4, GB, CGJ, SUB = 11, H, HN, ZWNJ, WJ = 16, R = 18, VPre = 22, VMPre, FAbv, FBlw, FPst, MAbv, MBlw, MPst, MPre, CMAbv, CMBlw, VAbv, VBlw, VPst,
    VMAbv = 37, VMBlw, VMPst, SMAbv = 41, SMBlw, CS, IS, FMAbv, FMBlw, FMPst, Sk, G, J, SB, SE, HVM, HM, HR, RK,
};

constexpr uint64_t bit(int kind) { return 1ull << kind; }

// Characters whose sort is not what their categories say: letters of scripts Unicode's data says
// nothing of, signs that go above but are written after those below, and the like. As fonts are
// made for them, which is as Microsoft's additions to Unicode's data have it.
struct Differing {
    uint32_t from, to;
    Kind kind;
};
constexpr Differing kDiffering[] = {
    {0x07EB, 0x07F3, VMAbv}, {0x07FD, 0x07FD, VMAbv}, {0x0859, 0x085B, CMBlw}, {0x0F00, 0x0F01, B}, {0x0F04, 0x0F06, B}, {0x0F71, 0x0F71, CMBlw},
    {0x0F72, 0x0F72, VBlw}, {0x0F74, 0x0F74, VAbv}, {0x0F7A, 0x0F7D, VBlw}, {0x0F7F, 0x0F7F, O}, {0x0F80, 0x0F80, VBlw}, {0x0F86, 0x0F87, VMAbv},
    {0x1800, 0x1800, B}, {0x1880, 0x1884, GB}, {0x1885, 0x1886, CMAbv}, {0x18A9, 0x18A9, CMBlw}, {0x193A, 0x193A, VMAbv}, {0x1A18, 0x1A18, VAbv},
    {0x1A7B, 0x1A7C, VMAbv}, {0x1A7F, 0x1A7F, VMBlw}, {0x1CF8, 0x1CF9, VMAbv}, {0x2D30, 0x2D67, B}, {0x2D6F, 0x2D6F, B}, {0x2D7F, 0x2D7F, H},
    {0xA9BE, 0xA9BE, MPst}, {0xAA29, 0xAA29, VMAbv}, {0xAA35, 0xAA35, MAbv}, {0xAAB0, 0xAAB0, VBlw}, {0xAAB2, 0xAAB3, VBlw}, {0xAAB4, 0xAAB4, VAbv},
    {0xAAB7, 0xAAB8, VBlw}, {0xAABE, 0xAABE, VBlw}, {0x10570, 0x105BC, B}, {0x10A0C, 0x10A0C, VPst}, {0x10A0D, 0x10A0D, VMBlw},
    {0x10A38, 0x10A38, CMBlw}, {0x10AC6, 0x10AC6, B}, {0x10ACB, 0x10ACC, B}, {0x10AE2, 0x10AE3, B}, {0x10AE5, 0x10AE6, CMBlw},
    {0x10D24, 0x10D26, VMAbv}, {0x10D27, 0x10D27, CMAbv}, {0x10D30, 0x10D39, B}, {0x10D4A, 0x10D65, B}, {0x10D69, 0x10D6D, VAbv},
    {0x10D6F, 0x10D85, B}, {0x10E80, 0x10EA9, B}, {0x10EAB, 0x10EAC, VAbv}, {0x10EB0, 0x10EB1, B}, {0x10F45, 0x10F45, B}, {0x10F46, 0x10F50, VMBlw},
    {0x10F82, 0x10F85, CMBlw}, {0x11127, 0x11129, VBlw}, {0x1112A, 0x1112B, VAbv}, {0x1112D, 0x1112D, VBlw}, {0x11130, 0x11130, VBlw},
    {0x11131, 0x11132, VAbv}, {0x11134, 0x11134, CMAbv}, {0x111DA, 0x111DA, B}, {0x11302, 0x11303, VMAbv}, {0x113CE, 0x113CE, VMAbv},
    {0x113CF, 0x113CF, CMBlw}, {0x114C1, 0x114C1, VMAbv}, {0x11942, 0x11942, MPst}, {0x11A3B, 0x11A3E, SUB}, {0x16AC0, 0x16AC9, B},
    {0x16B00, 0x16B2F, B}, {0x16B30, 0x16B36, VMAbv}, {0x16F00, 0x16F4A, B}, {0x16F4F, 0x16F4F, CMBlw}, {0x16F51, 0x16F87, VBlw},
    {0x16F8F, 0x16F92, VMBlw}, {0x1BC00, 0x1BC99, B}, {0x1BC9D, 0x1BC9E, CMBlw}, {0x1E100, 0x1E12C, B}, {0x1E130, 0x1E136, VMAbv},
    {0x1E137, 0x1E149, B}, {0x1E14E, 0x1E14F, B}, {0x1E290, 0x1E2AD, B}, {0x1E2AE, 0x1E2AE, VMAbv}, {0x1E2C0, 0x1E2EB, B}, {0x1E2EC, 0x1E2EF, VMAbv},
    {0x1E2F0, 0x1E2F9, B}, {0x1E4D0, 0x1E4EB, B}, {0x1E4EC, 0x1E4EF, VAbv}, {0x1E4F0, 0x1E4F9, B}, {0x1E5D0, 0x1E5ED, B}, {0x1E5EE, 0x1E5EF, VBlw},
    {0x1E5F0, 0x1E5FA, B}, {0x1E944, 0x1E94A, CMAbv}, {0x1E94B, 0x1E959, B},
};

Kind kindOfCharacter(uint32_t c) {
    using unicode::Category;
    const CharacterKind& k = kindOf(c);
    const Category category = unicode::category(c);
    const bool letter = category == Category::Lo, mark = category == Category::Mn || category == Category::Mc || category == Category::Me;
    Syllabic s = k.syllabic;
    Positional p = k.positional;
    if (c >= 0x1CE2 && c <= 0x1CE8) s = Syllabic::CantillationMark;
    if (c == 0x1CED) s = Syllabic::ToneMark;
    if (c == 0x0F18 || c == 0x0F19 || c == 0x0F3E || c == 0x0F3F) s = Syllabic::VowelDependent;

    // Egyptian: the signs, what joins them into groups, and what opens and closes one.
    if ((c >= 0x13000 && c <= 0x1342F) || (c >= 0x1343C && c <= 0x1343F) || (c >= 0x13441 && c <= 0x13446) || (c >= 0x13460 && c <= 0x143FF)) return G;
    if (c == 0x13437) return SB;
    if (c == 0x13438) return SE;
    if (c >= 0x13430 && c <= 0x1343B) return J;
    if (c == 0x13440) return HR;
    if (c >= 0x13447 && c <= 0x13455) return HM;
    if (c == 0x1A60) return Sk;
    if (c == 0x0DCA) return HVM;
    if (c >= 0x1B6B && c <= 0x1B73) return SMAbv;
    if (c == 0x2015 || c == 0x2022 || (c >= 0x25FB && c <= 0x25FE) || c == 0x25CC) return GB;
    const Differing* differs = std::upper_bound(std::begin(kDiffering), std::end(kDiffering), c, [](uint32_t v, const Differing& d) { return v < d.from; });
    if (differs != std::begin(kDiffering) && c <= (differs - 1)->to) return (differs - 1)->kind;
    if (s == Syllabic::Joiner || (defaultIgnorable(c) && mark)) return CGJ;
    if (s == Syllabic::NonJoiner) return ZWNJ;
    if (defaultIgnorable(c) && s == Syllabic::Other && c != 0x115F && c != 0x1160 && c != 0x3164 && c != 0xFFA0 && !(c >= 0x1BCA0 && c <= 0x1BCA3)) return WJ;

    // Which side, for the sorts that have sides.
    const bool top = p == Positional::Top, bottom = p == Positional::Bottom, right = p == Positional::Right, left = p == Positional::Left;
    const auto finals = [&] { return top ? FAbv : bottom ? FBlw : FPst; };
    const auto medials = [&] { return top ? MAbv : right ? MPst : left || p == Positional::TopAndBottomAndLeft ? MPre : MBlw; };
    const auto changes = [&] { return top ? CMAbv : CMBlw; };
    const auto vowels = [&] {
        switch (p) {
            case Positional::Top: case Positional::TopAndBottom: case Positional::TopAndBottomAndRight: case Positional::TopAndRight: return VAbv;
            case Positional::Bottom: case Positional::Overstruck: case Positional::BottomAndRight: return VBlw;
            case Positional::Left: case Positional::TopAndLeft: case Positional::TopAndLeftAndRight: case Positional::LeftAndRight: return VPre;
            default: return VPst;
        }
    };
    const auto vowelSigns = [&] { return top ? VMAbv : right ? VMPst : left ? VMPre : VMBlw; };

    switch (s) {
        case Syllabic::Number: case Syllabic::Consonant: case Syllabic::ConsonantHeadLetter: case Syllabic::ToneLetter: case Syllabic::VowelIndependent: return B;
        case Syllabic::Avagraha: return letter ? B : O;
        case Syllabic::BrahmiJoiningNumber: return N;
        case Syllabic::ConsonantPlaceholder: return GB;
        case Syllabic::ConsonantFinal: return letter ? B : finals();
        case Syllabic::ConsonantSucceedingRepha: return finals();
        case Syllabic::SyllableModifier: return top ? FMAbv : bottom ? FMBlw : FMPst;
        case Syllabic::ConsonantMedial: return letter ? B : medials();
        case Syllabic::ConsonantInitialPostfixed: return medials();
        case Syllabic::Nukta: case Syllabic::GeminationMark: case Syllabic::ConsonantKiller: return changes();
        case Syllabic::ConsonantSubjoined: return letter ? B : SUB;
        case Syllabic::ConsonantWithStacker: return CS;
        case Syllabic::Virama: return H;
        case Syllabic::InvisibleStacker: return IS;
        case Syllabic::NumberJoiner: return HN;
        case Syllabic::ConsonantPrecedingRepha: case Syllabic::ConsonantPrefixed: return R;
        case Syllabic::PureKiller: return vowels();
        case Syllabic::ReorderingKiller: return RK;
        case Syllabic::Vowel: case Syllabic::VowelDependent: return letter ? B : vowels();
        case Syllabic::ToneMark: case Syllabic::CantillationMark: case Syllabic::RegisterShifter: case Syllabic::Visarga: return vowelSigns();
        case Syllabic::Bindu: return letter ? B : vowelSigns();
        default: break;
    }
    return k.joining != Joining::U && k.joining != Joining::T ? B : O;
}

enum Syllable { ViramaEnds, SakotEnds, Standard, NumberJoins, Numeral, SymbolSyllable, Hieroglyphs, NoSyllable, Broken, OtherSyllable };

const Grammar& grammar() {
    static const Grammar made(
        {{"O", O}, {"B", B}, {"N", N}, {"GB", GB}, {"SUB", SUB}, {"H", H}, {"HN", HN}, {"ZWNJ", ZWNJ}, {"R", R}, {"CS", CS}, {"IS", IS}, {"Sk", Sk}, {"G", G}, {"J", J}, {"SB", SB}, {"SE", SE},
         {"HVM", HVM}, {"HM", HM}, {"HR", HR}, {"RK", RK}, {"FAbv", FAbv}, {"FBlw", FBlw}, {"FPst", FPst}, {"MAbv", MAbv}, {"MBlw", MBlw}, {"MPst", MPst}, {"MPre", MPre}, {"CMAbv", CMAbv},
         {"CMBlw", CMBlw}, {"VAbv", VAbv}, {"VBlw", VBlw}, {"VPst", VPst}, {"VPre", VPre}, {"VMAbv", VMAbv}, {"VMBlw", VMBlw}, {"VMPst", VMPst}, {"VMPre", VMPre}, {"SMAbv", SMAbv},
         {"SMBlw", SMBlw}, {"FMAbv", FMAbv}, {"FMBlw", FMBlw}, {"FMPst", FMPst}},
        {{"h", "(H | HVM | IS | Sk)"},
         {"changes", "CMAbv* CMBlw* ((h B | SUB) CMAbv* CMBlw*)*"},
         {"medials", "MPre? MAbv? MBlw? MPst?"},
         {"vowels", "(VPre* VAbv* VBlw* VPst* | H)"},
         {"vowel_signs", "HVM? VMPre* VMAbv* VMBlw* VMPst*"},
         {"finals", "FAbv* FBlw* FPst*"},
         {"final_signs", "(FMAbv* FMBlw* | FMPst?)"},
         {"start", "(R | CS)? (B | GB)"},
         {"middle", "changes medials vowels vowel_signs (Sk B)*"},
         {"tail", "middle finals final_signs"},
         {"number_join_tail", "(HN N)* HN"},
         {"numeral_tail", "(HN N)+"},
         {"symbol_tail", "(SMAbv+ SMBlw* | SMBlw+)"},
         {"virama_tail", "changes (IS | RK)"},
         {"sakot_tail", "middle Sk"},
         {"any_tail", "(tail | sakot_tail | symbol_tail | virama_tail)"}},
        {{"virama", "start virama_tail ZWNJ?"},
         {"sakot", "start sakot_tail ZWNJ?"},
         {"standard", "start tail ZWNJ?"},
         {"number_joins", "N number_join_tail ZWNJ?"},
         {"numeral", "N numeral_tail? ZWNJ?"},
         {"symbol", "(O | GB | SB) any_tail? ZWNJ?"},
         {"hieroglyphs", "SB* G HR? HM? SE* (J SB* (G HR? HM? SE*)?)* ZWNJ?"},
         {"alone", "FMPst"},
         {"broken", "R? (any_tail | number_join_tail | numeral_tail) ZWNJ?"}});
    return made;
}

void findSyllables(Buffer& b) {
    // What only steers the joining of others is no part of the rules, nor is a non-joiner before a mark.
    std::vector<uint8_t> kinds;
    std::vector<size_t> places;
    const auto counts = [&](size_t i) { return b.in[i].kind != CGJ; };
    for (size_t i = 0; i < b.in.size(); i++) {
        if (!counts(i)) continue;
        if (b.in[i].kind == ZWNJ) {
            size_t next = i + 1;
            while (next < b.in.size() && !counts(next)) next++;
            if (next < b.in.size() && b.in[next].unicodeMark()) continue;
        }
        kinds.push_back(b.in[i].kind);
        places.push_back(i);
    }
    // What comes before the first of them is in syllable 0.
    int serial = 1;
    for (size_t from = 0; from < kinds.size();) {
        int kind = OtherSyllable;
        size_t length = grammar().match(kinds.data() + from, kinds.size() - from, kind);
        if (length == 0) {
            length = 1;
            kind = OtherSyllable;
        }
        const size_t end = from + length < places.size() ? places[from + length] : b.in.size();
        for (size_t i = places[from]; i < end; i++) {
            b.in[i].syllable = static_cast<uint8_t>(serial);
            b.in[i].syllableKind = static_cast<uint8_t>(kind == NoSyllable ? OtherSyllable : kind);
        }
        if (++serial == 256) serial = 1;
        from += length;
    }
}

template <class Work>
void eachSyllable(Buffer& b, Work work) {
    for (size_t from = 0; from < b.in.size();) {
        const size_t to = syllableEnd(b, from);
        work(from, to);
        from = to;
    }
}

void setUp(const Plan& plan, const Shaping&, Buffer& b) {
    findSyllables(b);
    if (const uint32_t rphf = plan.mask(tag("rphf")); rphf != 0) {
        eachSyllable(b, [&](size_t from, size_t to) {
            const size_t limit = b.in[from].kind == R ? 1 : std::min<size_t>(3, to - from);
            for (size_t i = from; i < from + limit; i++) b.in[i].mask |= rphf;
        });
    }
    if (joinsLetters(plan.script)) return;
    // A syllable's form by its place among those that touch it: alone, first, middle, last.
    enum { Isol, Init, Medi, Fina, None };
    const uint32_t masks[] = {plan.mask(tag("isol")), plan.mask(tag("init")), plan.mask(tag("medi")), plan.mask(tag("fina"))};
    const uint32_t all = masks[0] | masks[1] | masks[2] | masks[3];
    if (all == 0) return;
    size_t before = 0;
    int form = None;
    eachSyllable(b, [&](size_t from, size_t to) {
        const int kind = b.in[from].syllableKind;
        const auto set = [&](size_t i, size_t end) {
            for (; i < end; i++) b.in[i].mask = (b.in[i].mask & ~all) | masks[form];
        };
        if (kind == Hieroglyphs || kind == OtherSyllable) {
            form = None;
        } else {
            const bool joined = form == Fina || form == Isol;
            if (joined) {
                form = form == Fina ? Medi : Init;
                set(before, from);
            }
            form = joined ? Fina : Isol;
            set(from, to);
        }
        before = from;
    });
}

void forgetSubstituted(const Plan&, const Shaping&, Buffer& b) {
    for (Glyph& g : b.in) g.substituted = false;
}

// What the font made a hook of goes where one written as a character does; what it made a form to
// stand before the letter, as a vowel sign there.
void noteReph(const Plan& plan, const Shaping& s, Buffer& b) {
    if (const uint32_t rphf = plan.mask(tag("rphf")); rphf != 0) {
        eachSyllable(b, [&](size_t from, size_t to) {
            for (size_t i = from; i < to && (b.in[i].mask & rphf) != 0; i++) {
                if (!b.in[i].substituted) continue;
                b.in[i].kind = R;
                break;
            }
        });
    }
    forgetSubstituted(plan, s, b);
}
void notePref(const Plan&, const Shaping&, Buffer& b) {
    eachSyllable(b, [&](size_t from, size_t to) {
        for (size_t i = from; i < to; i++) {
            if (!b.in[i].substituted) continue;
            b.in[i].kind = VPre;
            break;
        }
    });
}

void order(const Plan&, const Shaping& s, Buffer& b) {
    insertCircles(s, b, Broken, B, R, -1);
    constexpr uint64_t after = bit(FAbv) | bit(FBlw) | bit(FPst) | bit(FMAbv) | bit(FMBlw) | bit(FMPst) | bit(MAbv) | bit(MBlw) | bit(MPst) | bit(MPre) | bit(VAbv) | bit(VBlw) | bit(VPst) |
                               bit(VPre) | bit(VMAbv) | bit(VMBlw) | bit(VMPst) | bit(VMPre);
    const auto halant = [&](size_t i) { return !b.in[i].ligated && (bit(b.in[i].kind) & (bit(H) | bit(HVM) | bit(IS))) != 0; };
    eachSyllable(b, [&](size_t from, size_t to) {
        const int kind = b.in[from].syllableKind;
        if (kind != ViramaEnds && kind != SakotEnds && kind != Standard && kind != SymbolSyllable && kind != Broken) return;
        // A hook at the start goes back to just before what follows the base.
        if (b.in[from].kind == R && to - from > 1) {
            for (size_t i = from + 1; i < to; i++) {
                const bool follows = (bit(b.in[i].kind) & after) != 0 || halant(i);
                if (!follows && i != to - 1) continue;
                moveGlyph(b, from, follows ? i - 1 : i);
                break;
            }
        }
        // What stands before the letter comes forward: to the start, or to the last virama.
        size_t front = from;
        for (size_t i = from; i < to; i++) {
            if (halant(i)) front = i + 1;
            else if ((b.in[i].kind == VPre || b.in[i].kind == VMPre) && b.in[i].partOn() == 0 && front < i) moveGlyph(b, i, front);
        }
    });
}

void features(Plan& plan) {
    constexpr unsigned own = kSeesJoiner | kWithinSyllable;
    plan.pause(setUp);
    for (const uint32_t f : {tag("locl"), tag("ccmp"), tag("nukt")}) plan.enable(f, kWithinSyllable);
    plan.enable(tag("akhn"), own);
    plan.pause(forgetSubstituted);
    plan.add(tag("rphf"), own);
    plan.pause(noteReph);
    plan.enable(tag("pref"), own);
    plan.pause(notePref);
    for (const uint32_t f : {tag("rkrf"), tag("abvf"), tag("blwf"), tag("half"), tag("pstf"), tag("vatu"), tag("cjct")}) plan.enable(f, own);
    plan.pause(order);
    for (const uint32_t f : {tag("isol"), tag("init"), tag("medi"), tag("fina")}) plan.add(f);
    plan.pause(forgetSyllables);
    for (const uint32_t f : {tag("abvs"), tag("blws"), tag("haln"), tag("pres"), tag("psts")}) plan.enable(f, kSeesJoiner);
}

void masks(const Plan& plan, const Shaping&, Buffer& b) {
    if (joinsLetters(plan.script)) joinLetters(plan, b);
    for (Glyph& g : b.in) g.kind = kindOfCharacter(g.character);
}

}  // namespace

const Rules& universalRules() {
    static const Rules rules = [] {
        Rules r;
        r.features = features;
        r.before = partVowels;
        r.masks = masks;
        r.joined = [](const Plan&, uint32_t a, uint32_t d) { return unicode::major(unicode::category(a)) == 'M' ? 0 : unicode::canonicalJoined(a, d); };
        r.keepsWhole = Rules::No;
        r.markWidths = Rules::DropFirst;
        r.placesMarks = false;
        return r;
    }();
    return rules;
}

}  // namespace ww::text
