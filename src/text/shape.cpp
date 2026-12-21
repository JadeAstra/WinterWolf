// Shaping: see shape.h. The way every script goes, and the scripts with few rules of their own.

#include "shape.h"

#include <algorithm>
#include <cmath>

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

using unicode::Category;

namespace {

int rounded(float v) { return static_cast<int>(std::floor(v + 0.5f)); }

// ---- Characters ----

// The order the marks on a letter are put in: Unicode's combining classes, changed for the
// scripts whose marks are not drawn in that order.
uint8_t markOrder(uint32_t c) {
    if (c == 0x1A60) return 254;  // Tai Tham's joiner of letters: after any tone
    if (c == 0x0FC6) return 254;  // a Tibetan sign below: after any vowel
    if (c == 0x0F39) return 127;  // and one above: before U+0F74
    const uint8_t order = unicode::canonicalClass(c);
    switch (order) {
        // Hebrew: the dot in the letter, those that tell shin from sin, then the vowels.
        case 10: return 22;
        case 11: return 15;
        case 12: return 16;
        case 13: return 17;
        case 14: return 23;
        case 15: return 18;
        case 16: return 19;
        case 17: return 20;
        case 18: return 21;
        case 19: return 14;
        case 20: return 24;
        case 21: return 12;
        case 22: return 25;
        case 23: return 13;
        case 24: return 10;
        case 25: return 11;
        // Arabic: the doubling sign before the vowels.
        case 27: case 28: case 29: case 30: case 31: case 32: return static_cast<uint8_t>(order + 1);
        case 33: return 27;
        case 84: return 4;           // Telugu's length marks: before a virama
        case 91: return 5;
        case 103: return 3;          // Thai's vowels below
        case 130: return 132;        // Tibetan's
        case 132: return 131;
        default: return order;
    }
}

void describe(Glyph& g) {
    const uint32_t c = g.character;
    g.category = unicode::category(c);
    g.order = c < 0x300 ? 0 : markOrder(c);
    g.ignorable = defaultIgnorable(c);
    // Lookups that substitute see these, though nothing is drawn for them: Mongolian's choosers
    // of a form, the letters of a flag's tag, and the joiner that keeps marks from being ordered.
    g.hidden = (c >= 0x180B && c <= 0x180D) || c == 0x180F || (c >= 0xE0020 && c <= 0xE007F) || c == 0x034F;
    g.continues = g.unicodeMark();
}

// Marks and what else belongs to the character before it.
void findClusters(Buffer& b) {
    std::vector<Glyph>& in = b.in;
    const auto pictographic = [](uint32_t c) { return kindOf(c).more != More::None && !(c >= 0x1F1E6 && c <= 0x1F1FF); };
    const auto flag = [](uint32_t c) { return c >= 0x1F1E6 && c <= 0x1F1FF; };
    for (size_t i = 0; i < in.size(); i++) {
        Glyph& g = in[i];
        const uint32_t c = g.character;
        describe(g);
        if (c < 0x80) continue;
        if (c >= 0x1F3FB && c <= 0x1F3FF) {
            g.continues = true;
        } else if (i > 0 && flag(c)) {
            if (flag(in[i - 1].character) && !in[i - 1].continues) g.continues = true;
        } else if (c == 0x200D) {
            g.continues = true;
            if (i + 1 < in.size() && pictographic(in[i + 1].character)) {
                describe(in[++i]);
                in[i].continues = true;
            }
        } else if (c == 0xFF9E || c == 0xFF9F || (c >= 0xE0020 && c <= 0xE007F)) {
            g.continues = true;
        }
    }
    for (size_t from = 0; from < in.size();) {
        size_t to = from + 1;
        while (to < in.size() && in[to].continues) to++;
        b.join(from, to);
        from = to;
    }
}

// A space a font lacks, made from its ordinary one: how wide each is, as a part of the em.
enum SpaceKind : uint8_t { NoSpace = 0, PlainSpace = 100, FourEighteenths, DigitWide, StopWide, NarrowSpace };
uint8_t spaceKind(uint32_t c) {
    switch (c) {
        case 0x0020: case 0x00A0: return PlainSpace;
        case 0x2000: case 0x2002: return 2;
        case 0x2001: case 0x2003: case 0x3000: return 1;
        case 0x2004: return 3;
        case 0x2005: return 4;
        case 0x2006: return 6;
        case 0x2007: return DigitWide;
        case 0x2008: return StopWide;
        case 0x2009: return 5;
        case 0x200A: return 16;
        case 0x202F: return NarrowSpace;
        case 0x205F: return FourEighteenths;
        default: return NoSpace;
    }
}

bool selector(uint32_t c) { return (c >= 0xFE00 && c <= 0xFE0F) || (c >= 0xE0100 && c <= 0xE01EF); }

// Each character given a glyph. One the font lacks is taken apart into a letter and its marks,
// marks are put in order, and what the font has as one character is put together.
struct Normalizer {
    const ShapePlan& plan;
    const Shaping& s;
    Buffer& b;

    int glyphOf(uint32_t c) const { return s.face.glyphIndex(c); }
    void keep(int glyph) {
        b.now().glyph = glyph;
        b.next();
    }
    void write(uint32_t c, int glyph) {
        Glyph g = b.now();
        g.character = c;
        g.glyph = glyph;
        describe(g);
        b.put(g);
    }
    bool parts(uint32_t c, uint32_t& a, uint32_t& d) const {
        return plan.rules->parts != nullptr ? plan.rules->parts(c, a, d) : unicode::canonicalParts(c, a, d);
    }

    // The parts of a character written, if the font has them all.
    bool apart(uint32_t c, bool shortest) {
        uint32_t a = 0, d = 0;
        if (!parts(c, a, d)) return false;
        const int second = d != 0 ? glyphOf(d) : 0;
        if (d != 0 && second == 0) return false;
        const int first = glyphOf(a);
        if (!(shortest && first != 0) && apart(a, shortest)) {
            if (d != 0) write(d, second);
            return true;
        }
        if (first == 0) return false;
        write(a, first);
        if (d != 0) write(d, second);
        return true;
    }

    void one(bool shortest) {
        const uint32_t c = b.now().character;
        const int glyph = glyphOf(c);
        if (shortest && glyph != 0) return keep(glyph);
        if (apart(c, shortest)) {
            b.skip();
            return;
        }
        if (glyph != 0) return keep(glyph);
        if (const uint8_t space = spaceKind(c); space != NoSpace) {
            if (const int plain = glyphOf(0x20); plain != 0) {
                b.now().space = space;
                return keep(plain);
            }
        }
        // The one character that is another but for where a line may break.
        if (c == 0x2011 && glyphOf(0x2010) != 0) return keep(glyphOf(0x2010));
        keep(0);
    }

    // A character with a variation selector: its own glyph for the two, or each as it is.
    void withSelector(size_t end) {
        while (b.at + 1 < end) {
            if (!selector(b.in[b.at + 1].character)) {
                keep(glyphOf(b.now().character));
                continue;
            }
            if (const int glyph = s.face.variantIndex(b.now().character, b.in[b.at + 1].character); glyph != 0) {
                b.join(b.at, b.at + 2);
                b.now().glyph = glyph;
                b.next();
                b.skip();
            } else {
                keep(glyphOf(b.now().character));
                keep(glyphOf(b.now().character));
            }
            while (b.at < end && selector(b.now().character)) keep(glyphOf(b.now().character));
        }
        if (b.at < end) keep(glyphOf(b.now().character));
    }

    void run() {
        const bool whole = plan.rules->keepsWhole != Rules::No;
        const size_t count = b.size();
        bool simple = true;
        b.start();
        while (b.at < count) {
            size_t end = b.at + 1;
            while (end < count && !b.in[end].unicodeMark()) end++;
            if (end < count) end--;  // the last is the letter the marks are on
            while (b.at < end) one(whole);
            if (b.at == count) break;
            simple = false;
            end = b.at + 1;
            while (end < count && b.in[end].unicodeMark()) end++;
            bool chosen = false;
            for (size_t i = b.at; i < end; i++) chosen = chosen || selector(b.in[i].character);
            if (chosen) withSelector(end);
            while (b.at < end) one(plan.rules->keepsWhole == Rules::Always);
        }
        b.finish();
        if (simple) return;

        // The marks on each letter, put in order.
        std::vector<Glyph>& in = b.in;
        for (size_t from = 0; from < in.size(); from++) {
            if (in[from].order == 0) continue;
            size_t to = from + 1;
            while (to < in.size() && in[to].order != 0) to++;
            if (to - from <= 32) {
                for (size_t i = from + 1; i < to; i++) {
                    size_t j = i;
                    while (j > from && in[j - 1].order > in[i].order) j--;
                    if (j != i) moveGlyph(b, i, j);
                }
                if (plan.rules->marks != nullptr) plan.rules->marks(b, from, to);
            }
            from = to;
        }
        if (plan.rules->keepsWhole == Rules::Always) return;
        // The joiner that keeps marks from being ordered is passed over where it kept none.
        for (size_t i = 1; i + 1 < in.size(); i++)
            if (in[i].character == 0x034F && (in[i + 1].order == 0 || in[i - 1].order <= in[i + 1].order)) in[i].hidden = false;

        // Put together where the font has the whole.
        b.start();
        size_t letter = 0;
        b.next();
        while (b.at < in.size()) {
            const Glyph& g = b.now();
            if (g.unicodeMark() && (letter == b.out.size() - 1 || b.out.back().order < g.order)) {
                const uint32_t a = b.out[letter].character;
                const uint32_t c = plan.rules->joined != nullptr ? plan.rules->joined(plan.plan, a, g.character) : unicode::canonicalJoined(a, g.character);
                if (const int glyph = c != 0 ? glyphOf(c) : 0; glyph != 0) {
                    b.next();
                    b.joinWritten(letter, b.out.size());
                    b.out.pop_back();
                    Glyph& made = b.out[letter];
                    made.character = c;
                    made.glyph = glyph;
                    describe(made);
                    continue;
                }
            }
            b.next();
            if (b.out.back().order == 0) letter = b.out.size() - 1;
        }
        b.finish();
    }
};

// ---- Marks a font says nothing of ----

// Where a mark stands to its letter, by Unicode's combining class.
struct Stand {
    enum Across : uint8_t { Middle, Left, Right, Between } across = Middle;
    enum Up : uint8_t { Same, Above, Below } up = Same;
    bool touching = false;
    bool operator==(const Stand&) const = default;
};

Stand standOf(uint32_t c) {
    using S = Stand;
    const uint8_t order = unicode::canonicalClass(c);
    if ((c & ~0x7Fu) == 0x0E00) {  // Thai: over or under the right of the letter
        if (order == 0) return c == 0x0E31 || (c >= 0x0E34 && c <= 0x0E37) || c == 0x0E47 || (c >= 0x0E4C && c <= 0x0E4E) ? Stand{S::Right, S::Above} : Stand{};
        return {S::Right, order == 107 ? S::Above : S::Below};
    }
    if (c == 0x0F39 || c == 0x0FC6) return {};  // two of Tibetan, nearest to the letter and furthest under it: as the font draws them
    if ((c & ~0x7Fu) == 0x0E80) return {S::Middle, c == 0x0EBC || order == 118 ? S::Below : S::Above};  // Lao
    switch (order) {
        case 10: case 11: case 12: case 13: case 14: case 15: case 16: case 17: case 18: case 20: case 22:  // Hebrew vowels
        case 29: case 32: case 129: case 132: case 220: return {S::Middle, S::Below};
        case 19: case 25: case 228: return {S::Left, S::Above};
        case 24: case 232: return {S::Right, S::Above};
        case 23: case 214: return {S::Middle, S::Above, true};
        case 26: case 27: case 28: case 30: case 31: case 33: case 34: case 35: case 36: case 130: case 230: return {S::Middle, S::Above};
        case 200: return {S::Left, S::Below, true};
        case 202: return {S::Middle, S::Below, true};
        case 216: return {S::Right, S::Above, true};
        case 218: return {S::Left, S::Below};
        case 222: return {S::Right, S::Below};
        case 233: return {S::Between, S::Below};
        case 234: return {S::Between, S::Above};
        default: return {};
    }
}

// Placed by their shapes: over, under or beside the letter, those on one side one after another.
void placeMarksByShape(const Shaping& s, Buffer& b) {
    struct Box {
        float left = 0, bottom = 0, right = 0, top = 0;
    };
    const auto boxOf = [&](int glyph) {
        Box box;
        Path path;
        if (s.face.outline(glyph, s.coords, path)) path.bounds(box.left, box.bottom, box.right, box.top);
        return box;
    };
    const float gap = static_cast<float>(s.face.unitsPerEm() / 16);
    std::vector<Glyph>& in = b.in;
    for (size_t base = 0; base < in.size(); base++) {
        if (in[base].unicodeMark() || base + 1 >= in.size() || !(in[base + 1].unicodeMark() || in[base + 1].passedOver())) continue;
        Box letter = boxOf(in[base].glyph);
        // Across, the letter's whole width, which serves for letters that draw nothing too.
        letter.left = 0;
        letter.right = s.face.advance(in[base].glyph, s.coords);
        Box over = letter;
        // How far back the letter is from the pen, which has passed it in text to the right.
        int back = b.rightToLeft ? 0 : in[base].xAdvance;
        Stand last;
        size_t i = base + 1;
        for (; i < in.size() && (in[i].unicodeMark() || in[i].passedOver()); i++) {
            Glyph& g = in[i];
            if (g.passedOver()) continue;
            const Stand stand = standOf(g.character);
            if (g.order == 0 && stand.up == Stand::Same) {
                back += b.rightToLeft ? -g.xAdvance : g.xAdvance;
                continue;
            }
            if (!(stand == last)) over = letter;
            last = stand;
            const Box mark = boxOf(g.glyph);
            const float width = mark.right - mark.left;
            float x = 0, y = 0;
            switch (stand.across) {
                case Stand::Middle: x = over.left + std::trunc((over.right - over.left - width) / 2) - mark.left; break;
                case Stand::Left: x = over.left - mark.left; break;
                case Stand::Right: x = over.right - mark.right; break;
                case Stand::Between: x = (b.rightToLeft ? over.left : over.right) - std::trunc(width / 2) - mark.left; break;
            }
            const float space = stand.touching ? 0 : gap;
            if (stand.up == Stand::Below) {
                y = std::min(0.0f, over.bottom - space - mark.top);
                over.bottom = mark.bottom + y;
            } else if (stand.up == Stand::Above) {
                y = over.top + space - mark.bottom;
                if (y < 0) y -= std::trunc(y / 2);  // not brought all the way down onto a low letter
                over.top = mark.top + y;
            }
            g.xAdvance = 0;
            g.xOffset = rounded(x) - back;
            g.yOffset = rounded(y);
        }
        base = i - 1;
    }
}

// ---- Which features, and the order of it all ----

uint32_t lowered(uint32_t script) { return script | 0x20000000; }

std::vector<uint32_t> scriptTags(uint32_t script) {
    struct Newer {
        uint32_t script, tag;
    };
    static const Newer newer[] = {{tag("Beng"), tag("bng2")}, {tag("Deva"), tag("dev2")}, {tag("Gujr"), tag("gjr2")}, {tag("Guru"), tag("gur2")}, {tag("Knda"), tag("knd2")},
                                  {tag("Mlym"), tag("mlm2")}, {tag("Orya"), tag("ory2")}, {tag("Taml"), tag("tml2")}, {tag("Telu"), tag("tel2")}, {tag("Mymr"), tag("mym2")}};
    std::vector<uint32_t> tags;
    for (const Newer& n : newer) {
        if (n.script != script) continue;
        if (script != tag("Mymr")) tags.push_back((n.tag & ~0xFFu) | '3');
        tags.push_back(n.tag);
    }
    if (script == tag("Hira")) tags.push_back(tag("kana"));
    else if (script == tag("Laoo")) tags.push_back(tag("lao "));
    else if (script == tag("Yiii")) tags.push_back(tag("yi  "));
    else if (script == tag("Nkoo")) tags.push_back(tag("nko "));
    else if (script == tag("Vaii")) tags.push_back(tag("vai "));
    else if (script != 0) tags.push_back(lowered(script));
    return tags;
}

const Rules& plainRules() {
    static const Rules rules;
    return rules;
}

// -- Hebrew --

uint32_t joinedHebrew(const Plan& plan, uint32_t a, uint32_t b) {
    if (const uint32_t c = unicode::canonicalJoined(a, b)) return c;
    // Letters with a dot or a vowel are characters of their own that Unicode does not put
    // together; a font that places no marks may still have them.
    if (plan.mask(tag("mark")) != 0) return 0;
    static const uint16_t dotted[] = {0xFB30, 0xFB31, 0xFB32, 0xFB33, 0xFB34, 0xFB35, 0xFB36, 0,      0xFB38, 0xFB39, 0xFB3A, 0xFB3B, 0xFB3C, 0,
                                      0xFB3E, 0,      0xFB40, 0xFB41, 0,      0xFB43, 0xFB44, 0,      0xFB46, 0xFB47, 0xFB48, 0xFB49, 0xFB4A};
    switch (b) {
        case 0x5B4: return a == 0x5D9 ? 0xFB1D : 0;
        case 0x5B7: return a == 0x5F2 ? 0xFB1F : a == 0x5D0 ? 0xFB2E : 0;
        case 0x5B8: return a == 0x5D0 ? 0xFB2F : 0;
        case 0x5B9: return a == 0x5D5 ? 0xFB4B : 0;
        case 0x5BC: return a >= 0x5D0 && a <= 0x5EA ? dotted[a - 0x5D0] : a == 0xFB2A ? 0xFB2C : a == 0xFB2B ? 0xFB2D : 0;
        case 0x5BF: return a == 0x5D1 ? 0xFB4C : a == 0x5DB ? 0xFB4D : a == 0x5E4 ? 0xFB4E : 0;
        case 0x5C1: return a == 0x5E9 ? 0xFB2A : a == 0xFB49 ? 0xFB2C : 0;
        case 0x5C2: return a == 0x5E9 ? 0xFB2B : a == 0xFB49 ? 0xFB2D : 0;
        default: return 0;
    }
}

// A vowel, then sheva or hiriq, then meteg: the last two change places.
void hebrewMarks(Buffer& b, size_t from, size_t to) {
    for (size_t i = from + 2; i < to; i++) {
        const int a = b.in[i - 2].order, c = b.in[i - 1].order, d = b.in[i].order;
        if ((a == 20 || a == 21) && (c == 22 || c == 23) && (d == 25 || d == 220)) {
            b.join(i - 1, i + 1);
            std::swap(b.in[i - 1], b.in[i]);
            return;
        }
    }
}

const Rules& hebrewRules() {
    static const Rules rules = [] {
        Rules r;
        r.joined = joinedHebrew;
        r.marks = hebrewMarks;
        r.placing = tag("hebr");
        return r;
    }();
    return rules;
}

// -- Thai and Lao --

// The vowel "am" is a ring over the letter and a stroke after it: written apart, the ring put
// before the tone marks that stand above it.
void beforeThai(const Plan&, const Shaping&, Buffer& b) {
    const auto am = [](uint32_t c) { return (c & ~0x80u) == 0x0E33; };
    const auto above = [](uint32_t c) {
        const uint32_t t = c & ~0x80u;
        return (t >= 0x0E34 && t <= 0x0E37) || (t >= 0x0E47 && t <= 0x0E4E) || t == 0x0E31 || t == 0x0E3B;
    };
    if (std::none_of(b.in.begin(), b.in.end(), [&](const Glyph& g) { return am(g.character); })) return;
    b.start();
    while (b.at < b.in.size()) {
        const uint32_t c = b.now().character;
        if (!am(c)) {
            b.next();
            continue;
        }
        Glyph ring = b.now(), stroke = b.now();
        ring.character = c - 0x0E33 + 0x0E4D;
        ring.category = Category::Mn;
        ring.continues = true;
        stroke.character = c - 1;
        describe(stroke);
        b.put(ring);
        b.put(stroke);
        b.skip();
        const size_t end = b.out.size();
        size_t from = end - 2;
        while (from > 0 && above(b.out[from - 1].character)) from--;
        if (from < end - 2) {
            b.joinWritten(from, end);
            std::rotate(b.out.begin() + static_cast<ptrdiff_t>(from), b.out.begin() + static_cast<ptrdiff_t>(end - 2), b.out.begin() + static_cast<ptrdiff_t>(end - 1));
        } else if (from > 0) {
            b.joinWritten(from - 1, end);
        }
    }
    b.finish();
}

const Rules& thaiRules() {
    static const Rules rules = [] {
        Rules r;
        r.before = beforeThai;
        r.kerns = false;
        r.placesMarks = false;
        return r;
    }();
    return rules;
}

// -- Korean --

// A syllable of separate letters is the one character it makes, where the font has that; else
// each letter gets the form of its place in the syllable.
enum Jamo : uint8_t { NoJamo, Lead, Vowel, Tail };

void hangulFeatures(Plan& plan) {
    plan.add(tag("ljmo"));
    plan.add(tag("vjmo"));
    plan.add(tag("tjmo"));
}

void beforeHangul(const Plan&, const Shaping& s, Buffer& b) {
    constexpr uint32_t kS = 0xAC00, kL = 0x1100, kV = 0x1161, kT = 0x11A7;
    const auto lead = [](uint32_t c) { return (c >= 0x1100 && c <= 0x115F) || (c >= 0xA960 && c <= 0xA97C); };
    const auto vowel = [](uint32_t c) { return (c >= 0x1160 && c <= 0x11A7) || (c >= 0xD7B0 && c <= 0xD7C6); };
    const auto tail = [](uint32_t c) { return (c >= 0x11A8 && c <= 0x11FF) || (c >= 0xD7CB && c <= 0xD7FB); };
    const auto oldLead = [&](uint32_t c) { return c >= kL && c < kL + 19; };
    const auto oldVowel = [&](uint32_t c) { return c >= kV && c < kV + 21; };
    const auto oldTail = [&](uint32_t c) { return c > kT && c < kT + 28; };
    const auto syllable = [&](uint32_t c) { return c >= kS && c < kS + 11172; };
    const auto tone = [](uint32_t c) { return c == 0x302E || c == 0x302F; };
    const auto has = [&](uint32_t c) { return s.face.has(c); };
    const auto put = [&](uint32_t c, uint8_t kind) {
        Glyph g = b.now();
        g.character = c;
        g.kind = kind;
        describe(g);
        b.put(g);
    };
    b.start();
    size_t start = 0, end = 0;  // the last syllable written
    const size_t count = b.in.size();
    while (b.at < count) {
        const uint32_t c = b.now().character;
        if (tone(c)) {
            // A tone mark goes before its syllable, or stands on a circle where there is none.
            if (start < end && end == b.out.size()) {
                b.next();
                const int wide = s.face.glyphIndex(c);
                if (wide == 0 || s.face.advance(wide, s.coords) != 0) {
                    b.joinWritten(start, end + 1);
                    std::rotate(b.out.begin() + static_cast<ptrdiff_t>(start), b.out.end() - 1, b.out.end());
                }
            } else if (has(0x25CC)) {
                const int wide = s.face.glyphIndex(c);
                const bool before = wide == 0 || s.face.advance(wide, s.coords) != 0;
                put(before ? c : 0x25CC, NoJamo);
                put(before ? 0x25CC : c, NoJamo);
                b.skip();
            } else {
                b.next();
            }
            start = end = b.out.size();
            continue;
        }
        start = b.out.size();
        const uint32_t v = b.at + 1 < count ? b.in[b.at + 1].character : 0;
        if (lead(c) && vowel(v)) {
            const uint32_t t = b.at + 2 < count && tail(b.in[b.at + 2].character) ? b.in[b.at + 2].character : 0;
            const size_t letters = t != 0 ? 3 : 2;
            b.join(b.at, b.at + letters);
            if (oldLead(c) && oldVowel(v) && (t == 0 || oldTail(t))) {
                const uint32_t whole = kS + ((c - kL) * 21 + (v - kV)) * 28 + (t != 0 ? t - kT : 0);
                if (has(whole)) {
                    put(whole, NoJamo);
                    b.at += letters;
                    end = start + 1;
                    continue;
                }
            }
            b.now().kind = Lead;
            b.next();
            b.now().kind = Vowel;
            b.next();
            if (t != 0) {
                b.now().kind = Tail;
                b.next();
            }
            end = b.out.size();
            b.joinWritten(start, end);
            continue;
        }
        if (syllable(c)) {
            const uint32_t t = (c - kS) % 28;
            const bool ownTail = t != 0, thenTail = !ownTail && oldTail(v);
            if (thenTail && has(c + (v - kT))) {
                b.join(b.at, b.at + 2);
                put(c + (v - kT), NoJamo);
                b.at += 2;
                end = start + 1;
                continue;
            }
            // Taken apart where the font lacks it, or a tail follows that it cannot take whole.
            const uint32_t l = kL + (c - kS) / 588, w = kV + ((c - kS) % 588) / 28;
            const bool tailNext = !ownTail && tail(v);
            if ((!has(c) || tailNext) && has(l) && has(w) && (!ownTail || has(kT + t))) {
                if (tailNext) b.join(b.at, b.at + 2);
                put(l, Lead);
                put(w, Vowel);
                if (ownTail) put(kT + t, Tail);
                b.skip();
                if (tailNext) {
                    b.now().kind = Tail;
                    b.next();
                }
                end = b.out.size();
                b.joinWritten(start, end);
                continue;
            }
            b.next();
            end = has(c) ? start + 1 : start;
            continue;
        }
        b.next();
        end = start;
    }
    b.finish();
}

void hangulMasks(const Plan& plan, const Shaping&, Buffer& b) {
    const uint32_t masks[] = {0, plan.mask(tag("ljmo")), plan.mask(tag("vjmo")), plan.mask(tag("tjmo"))};
    for (Glyph& g : b.in) g.mask |= masks[g.kind & 3];
}

const Rules& hangulRules() {
    static const Rules rules = [] {
        Rules r;
        r.features = hangulFeatures;
        // The forms of letters in a syllable are not to be changed again by what is around them.
        r.overrides = [](Plan& plan) { plan.disable(tag("calt")); };
        r.before = beforeHangul;
        r.masks = hangulMasks;
        r.markWidths = Rules::Keep;
        r.placesMarks = false;
        r.keepsWhole = Rules::Always;
        return r;
    }();
    return rules;
}

const Rules& rulesFor(const Plan& plan) {
    const uint32_t script = plan.script, chosen = plan.chosen[kGsub];
    const bool plain = chosen == 0 || chosen == tag("DFLT") || chosen == tag("dflt") || chosen == tag("latn");
    if (script == tag("Arab")) return arabicRules();
    if (script == tag("Syrc")) return chosen != 0 && chosen != tag("DFLT") ? arabicRules() : plainRules();
    if (script == tag("Hebr")) return hebrewRules();
    if (script == tag("Thai") || script == tag("Laoo")) return thaiRules();
    if (script == tag("Hang")) return hangulRules();
    if (script == tag("Khmr")) return khmerRules();
    if (script == tag("Mymr")) return plain || chosen == tag("mymr") ? plainRules() : myanmarRules();
    for (const uint32_t indic : {tag("Beng"), tag("Deva"), tag("Gujr"), tag("Guru"), tag("Knda"), tag("Mlym"), tag("Orya"), tag("Taml"), tag("Telu")})
        if (script == indic) return plain ? plainRules() : (chosen & 0xFF) == '3' ? universalRules() : indicRules();
    // Every other script whose letters change place or form: those with characters Unicode says
    // are more than letters.
    static const uint32_t universal[] = {
        tag("Tibt"), tag("Mong"), tag("Sinh"), tag("Buhd"), tag("Hano"), tag("Tglg"), tag("Tagb"), tag("Limb"), tag("Tale"), tag("Bugi"), tag("Khar"), tag("Sylo"),
        tag("Tfng"), tag("Bali"), tag("Nkoo"), tag("Phag"), tag("Cham"), tag("Kali"), tag("Lepc"), tag("Rjng"), tag("Saur"), tag("Sund"), tag("Egyp"), tag("Java"),
        tag("Kthi"), tag("Mtei"), tag("Lana"), tag("Tavt"), tag("Batk"), tag("Brah"), tag("Mand"), tag("Cakm"), tag("Shrd"), tag("Takr"), tag("Dupl"), tag("Gran"),
        tag("Khoj"), tag("Sind"), tag("Mahj"), tag("Mani"), tag("Modi"), tag("Hmng"), tag("Phlp"), tag("Sidd"), tag("Tirh"), tag("Ahom"), tag("Adlm"), tag("Bhks"),
        tag("Marc"), tag("Newa"), tag("Gonm"), tag("Soyo"), tag("Zanb"), tag("Dogr"), tag("Gong"), tag("Rohg"), tag("Maka"), tag("Medf"), tag("Sogo"), tag("Sogd"),
        tag("Elym"), tag("Nand"), tag("Hmnp"), tag("Wcho"), tag("Chrs"), tag("Diak"), tag("Kits"), tag("Yezi"), tag("Cpmn"), tag("Ougr"), tag("Tnsa"), tag("Toto"),
        tag("Vith"), tag("Kawi"), tag("Nagm"), tag("Gara"), tag("Gukh"), tag("Krai"), tag("Onao"), tag("Sunu"), tag("Tutg"), tag("Todr"), tag("Berf"), tag("Sidt"),
        tag("Tayo"), tag("Tols")};
    for (const uint32_t u : universal)
        if (script == u) return plain ? plainRules() : universalRules();
    return plainRules();
}

void turnRound(std::vector<Glyph>& in, size_t from, size_t to) { std::reverse(in.begin() + static_cast<ptrdiff_t>(from), in.begin() + static_cast<ptrdiff_t>(to)); }

}  // namespace

// ---- What the scripts' own files use ----

void moveGlyph(Buffer& b, size_t from, size_t to) {
    if (from == to) return;
    b.join(std::min(from, to), std::max(from, to) + 1);
    const auto at = [&](size_t i) { return b.in.begin() + static_cast<ptrdiff_t>(i); };
    if (from > to) std::rotate(at(to), at(from), at(from + 1));
    else std::rotate(at(from), at(from + 1), at(to + 1));
}

void sortByPlace(Buffer& b, size_t from, size_t to) {
    for (size_t i = from + 1; i < to; i++) {
        size_t j = i;
        while (j > from && b.in[j - 1].place > b.in[i].place) j--;
        moveGlyph(b, i, j);
    }
}

size_t syllableEnd(const Buffer& b, size_t from) {
    size_t to = from + 1;
    while (to < b.in.size() && b.in[to].syllable == b.in[from].syllable) to++;
    return to;
}

void forgetSyllables(const Plan&, const Shaping&, Buffer& b) {
    for (Glyph& g : b.in) g.syllable = 0;
}

void insertCircles(const Shaping& s, Buffer& b, int broken, int circle, int after, int place) {
    if (std::none_of(b.in.begin(), b.in.end(), [&](const Glyph& g) { return g.syllableKind == broken; })) return;
    const int glyph = s.face.glyphIndex(0x25CC);
    if (glyph == 0) return;
    b.start();
    int last = 0;
    while (b.at < b.in.size()) {
        const Glyph& g = b.now();
        if (g.syllable == last || g.syllableKind != broken) {
            b.next();
            continue;
        }
        last = g.syllable;
        Glyph made;
        made.character = 0x25CC;
        made.glyph = glyph;
        describe(made);
        made.is = s.layout.propertiesOf(glyph);
        made.cluster = g.cluster;
        made.mask = g.mask;
        made.syllable = g.syllable;
        made.syllableKind = g.syllableKind;
        made.kind = static_cast<uint8_t>(circle);
        if (place >= 0) made.place = static_cast<uint8_t>(place);
        while (after >= 0 && b.at < b.in.size() && b.now().syllable == last && b.now().kind == after) b.next();
        b.put(made);
    }
    b.finish();
}

// ---- All of it, in order ----

std::unique_ptr<ShapePlan> ShapePlan::make(const Shaping& s, uint32_t script, bool rightToLeft) {
    auto made = std::make_unique<ShapePlan>();
    Plan& plan = made->plan;
    plan.script = script;
    plan.rightToLeft = rightToLeft;
    plan.choose(s.layout, scriptTags(script));
    made->rules = &rulesFor(plan);
    const Rules& rules = *made->rules;

    plan.enable(tag("rvrn"));
    plan.pause();
    if (rightToLeft) {
        plan.enable(tag("rtla"));
        plan.add(tag("rtlm"));
    } else {
        plan.enable(tag("ltra"));
        plan.enable(tag("ltrm"));
    }
    for (const uint32_t f : {tag("frac"), tag("numr"), tag("dnom")}) plan.add(f);
    if (rules.features != nullptr) rules.features(plan);
    for (const uint32_t f : {tag("abvm"), tag("blwm"), tag("ccmp"), tag("locl"), tag("rlig"), tag("calt"), tag("clig"), tag("curs"), tag("dist"), tag("liga"), tag("rclt")}) plan.enable(f);
    for (const uint32_t f : {tag("mark"), tag("mkmk")}) plan.enable(f, kSeesJoiners);
    plan.enable(tag("kern"), kHasFallback);
    if (rules.overrides != nullptr) rules.overrides(plan);
    plan.compile(s.layout, s.coords);

    made->fraction = plan.mask(tag("frac"));
    made->numerator = plan.mask(tag("numr"));
    made->denominator = plan.mask(tag("dnom"));
    made->rightMirror = plan.mask(tag("rtlm"));
    made->places = s.layout.has(kGpos) && (rules.placing == 0 || rules.placing == plan.chosen[kGpos]);
    const Plan::Feature* kerning = plan.feature(tag("kern"));
    made->kerns = rules.kerns && s.layout.hasKern() && !(made->places && kerning != nullptr && kerning->index[kGpos] >= 0);
    made->zeroes = rules.markWidths != Rules::Keep;
    made->marksByShape = !made->places && rules.placesMarks;
    return made;
}

void shape(const ShapePlan& plan, const Shaping& s, const std::u32string& text, size_t from, size_t to, std::vector<ShapedGlyph>& out) {
    if (from >= to) return;
    Buffer b;
    b.budget = std::max<int64_t>(static_cast<int64_t>(to - from) * 1024, 16384);
    b.tries = std::max<int64_t>(static_cast<int64_t>(to - from), 16) * 65536;
    b.rightToLeft = plan.plan.rightToLeft;
    b.in.resize(to - from);
    for (size_t i = from; i < to; i++) {
        Glyph& g = b.in[i - from];
        g.character = static_cast<uint32_t>(text[i]);
        g.cluster = static_cast<uint32_t>(i);
        g.mask = plan.plan.everywhere;
    }
    findClusters(b);
    if (plan.rules->before != nullptr) plan.rules->before(plan.plan, s, b);

    // Signs that point the other way in right-to-left text.
    if (b.rightToLeft) {
        for (Glyph& g : b.in) {
            const uint32_t c = mirrored(g.character);
            if (c != g.character && s.face.has(c)) g.character = c;
            else g.mask |= plan.rightMirror;
        }
    }
    Normalizer{plan, s, b}.run();

    // A fraction written with its own slash: the digits before it above, those after it below.
    if (plan.fraction != 0 || (plan.numerator != 0 && plan.denominator != 0)) {
        const auto digit = [&](size_t i) { return b.in[i].category == Category::Nd; };
        for (size_t i = 0; i < b.in.size(); i++) {
            if (b.in[i].character != 0x2044) continue;
            size_t first = i, end = i + 1;
            while (first > 0 && digit(first - 1)) first--;
            while (end < b.in.size() && digit(end)) end++;
            if (first == i || end == i + 1) continue;
            const uint32_t before = b.rightToLeft ? plan.denominator : plan.numerator, after = b.rightToLeft ? plan.numerator : plan.denominator;
            for (size_t k = first; k < end; k++) b.in[k].mask |= plan.fraction | (k < i ? before : k > i ? after : 0);
            i = end - 1;
        }
    }
    if (plan.rules->masks != nullptr) plan.rules->masks(plan.plan, s, b);

    // Which glyphs are marks: by the font, or by the characters where it does not say.
    const bool classes = s.layout.hasClasses();
    for (Glyph& g : b.in) {
        g.is = classes ? s.layout.propertiesOf(g.glyph) : g.category == Category::Mn && !g.ignorable ? Glyph::kMark : Glyph::kBase;
        g.ligature = 0;
        g.part = 0;
        g.whole = false;
    }
    plan.plan.run(kGsub, s.layout, s, b);

    // Placing. The widths first.
    const auto unseen = [](const Glyph& g) { return g.ignorable && !g.substituted; };
    const int em = s.face.unitsPerEm();
    for (Glyph& g : b.in) {
        g.xAdvance = rounded(s.face.advance(g.glyph, s.coords));
        if (g.space == NoSpace || g.ligated) continue;
        const auto widthOf = [&](std::initializer_list<uint32_t> of) {
            for (const uint32_t c : of)
                if (const int glyph = s.face.glyphIndex(c); glyph != 0) return rounded(s.face.advance(glyph, s.coords));
            return g.xAdvance;
        };
        if (g.space <= 16) g.xAdvance = (em + g.space / 2) / g.space;
        else if (g.space == FourEighteenths) g.xAdvance = em * 4 / 18;
        else if (g.space == DigitWide) g.xAdvance = widthOf({'0', '1', '2', '3', '4', '5', '6', '7', '8', '9'});
        else if (g.space == StopWide) g.xAdvance = widthOf({'.', ','});
        else if (g.space == NarrowSpace) g.xAdvance /= 2;
    }
    const auto dropMarks = [&](bool back) {
        for (Glyph& g : b.in) {
            if ((g.is & Glyph::kMark) == 0) continue;
            if (back) g.xOffset -= g.xAdvance;
            g.xAdvance = 0;
        }
    };
    // A font with no rules for marks draws them back over the letter before: kept so, without the width.
    const bool back = !plan.places && !b.rightToLeft;
    if (plan.rules->markWidths == Rules::DropFirst) dropMarks(back);
    if (plan.places) plan.plan.run(kGpos, s.layout, s, b);
    if (plan.kerns) {
        // The older way: each pair of letters by a table, in the order they are drawn.
        const uint32_t mask = plan.plan.mask(tag("kern"));
        if (b.rightToLeft) turnRound(b.in, 0, b.in.size());
        for (size_t i = 0; i < b.in.size();) {
            size_t j = i + 1;
            while (j < b.in.size() && ((b.in[j].is & Glyph::kMark) != 0 || unseen(b.in[j]))) j++;
            if (j < b.in.size() && (b.in[i].mask & mask) != 0 && (b.in[j].mask & mask) != 0) {
                const int k = s.layout.kern(b.in[i].glyph, b.in[j].glyph);
                const int first = k >> 1, second = k - first;
                b.in[i].xAdvance += first;
                b.in[j].xAdvance += second;
                b.in[j].xOffset += second;
            }
            i = j;
        }
        if (b.rightToLeft) turnRound(b.in, 0, b.in.size());
    }
    if (plan.rules->markWidths == Rules::DropLast) dropMarks(back);
    for (Glyph& g : b.in)
        if (unseen(g)) g.xAdvance = g.xOffset = g.yOffset = 0;  // what draws nothing takes no room
    settleAttachments(b);
    if (plan.marksByShape) placeMarksByShape(s, b);
    if (b.rightToLeft) turnRound(b.in, 0, b.in.size());

    // What draws nothing is left out, and its place in the text goes to a glyph beside it.
    size_t kept = 0;
    for (size_t i = 0; i < b.in.size(); i++) {
        const Glyph& g = b.in[i];
        if (!unseen(g)) {
            if (kept != i) b.in[kept] = g;
            kept++;
            continue;
        }
        if (i + 1 < b.in.size() && b.in[i + 1].cluster == g.cluster) continue;
        if (kept > 0) {
            const uint32_t was = b.in[kept - 1].cluster;
            if (g.cluster >= was) continue;
            for (size_t j = kept; j > 0 && b.in[j - 1].cluster == was; j--) b.in[j - 1].cluster = g.cluster;
        } else if (i + 1 < b.in.size()) {
            b.join(i, i + 2);
        }
    }
    b.in.resize(kept);
    if (plan.rules->after != nullptr) plan.rules->after(s, b.in);
    out.reserve(out.size() + b.in.size());
    for (const Glyph& g : b.in) out.push_back({g.glyph, g.cluster, g.xAdvance, g.xOffset, g.yOffset});
}

}  // namespace ww::text
