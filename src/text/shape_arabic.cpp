// Shaping letters that join: Arabic, Syriac, and the scripts written after their manner.

#include <algorithm>
#include <cmath>
#include <iterator>

#include "shape.h"

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

namespace {

// The forms of a letter: alone, at a word's end, in its middle, at its start. Syriac's alaph has
// two more ends (after a letter that does not join, and after dalath or rish) and another middle.
enum Form : uint8_t { Isol, Fina, Fin2, Fin3, Medi, Med2, Init, NoForm };
constexpr uint32_t kForms[] = {tag("isol"), tag("fina"), tag("fin2"), tag("fin3"), tag("medi"), tag("med2"), tag("init")};

// What to do at a letter, by how it joins and what came before it: the form the one before
// turns out to have, this one's so far, and where that leaves us.
struct Step {
    uint8_t before, now, next;
};
// Across: joins nothing, joins after it, on both sides, before it, alaph, dalath or rish.
constexpr Step kSteps[][6] = {
    // 0: before was nothing that joins
    {{NoForm, NoForm, 0}, {NoForm, Isol, 2}, {NoForm, Isol, 2}, {NoForm, Isol, 1}, {NoForm, Isol, 1}, {NoForm, Isol, 6}},
    // 1: a letter that does not join after it
    {{NoForm, NoForm, 0}, {NoForm, Isol, 2}, {NoForm, Isol, 2}, {NoForm, Isol, 1}, {NoForm, Fin2, 5}, {NoForm, Isol, 6}},
    // 2: one that would, alone so far
    {{NoForm, NoForm, 0}, {NoForm, Isol, 2}, {Init, Fina, 3}, {Init, Fina, 1}, {Init, Fina, 4}, {Init, Fina, 6}},
    // 3: one that would, joined to what is before it
    {{NoForm, NoForm, 0}, {NoForm, Isol, 2}, {Medi, Fina, 3}, {Medi, Fina, 1}, {Medi, Fina, 4}, {Medi, Fina, 6}},
    // 4: an alaph at the end of what joins
    {{NoForm, NoForm, 0}, {NoForm, Isol, 2}, {Med2, Isol, 2}, {Med2, Isol, 1}, {Med2, Fin2, 5}, {Med2, Isol, 6}},
    // 5: an alaph in one of its two other ends
    {{NoForm, NoForm, 0}, {NoForm, Isol, 2}, {Isol, Isol, 2}, {Isol, Isol, 1}, {Isol, Fin2, 5}, {Isol, Isol, 6}},
    // 6: dalath or rish
    {{NoForm, NoForm, 0}, {NoForm, Isol, 2}, {NoForm, Isol, 2}, {NoForm, Isol, 1}, {NoForm, Fin3, 5}, {NoForm, Isol, 6}},
};

// The Syriac abbreviation mark, a line over the word it is written before: the font splits it
// into parts, every second one to be repeated until the line is as long as the word. What each
// part is, kept in Glyph::kind until the widths are known.
enum Stretch : uint8_t { NoStretch, Fixed, Repeated };

void noteStretch(const Plan&, const Shaping&, Buffer& b) {
    for (Glyph& g : b.in)
        if (g.multiplied) g.kind = g.partOn() % 2 != 0 ? Repeated : Fixed;
}

bool inWord(const Glyph& g) {
    using unicode::Category;
    const char major = unicode::major(g.category);
    return g.ignorable || g.category == Category::Lm || g.category == Category::Lo || major == 'M' || major == 'N' || major == 'S' || g.category == Category::Cn || g.category == Category::Co;
}

void stretch(const Shaping& s, std::vector<Glyph>& glyphs) {
    if (std::none_of(glyphs.begin(), glyphs.end(), [](const Glyph& g) { return g.kind != NoStretch; })) return;
    const auto widthOf = [&](const Glyph& g) { return static_cast<int>(std::floor(s.face.advance(g.glyph, s.coords) + 0.5f)); };
    std::vector<Glyph> out;  // from the last to the first
    for (size_t i = glyphs.size(); i > 0;) {
        if (glyphs[i - 1].kind == NoStretch) {
            out.push_back(glyphs[--i]);
            continue;
        }
        const size_t end = i;
        int fixed = 0, repeated = 0, parts = 0, word = 0;
        while (i > 0 && glyphs[i - 1].kind != NoStretch) {
            i--;
            if (glyphs[i].kind == Repeated) {
                repeated += widthOf(glyphs[i]);
                parts++;
            } else {
                fixed += widthOf(glyphs[i]);
            }
        }
        for (size_t k = i; k > 0 && glyphs[k - 1].kind == NoStretch && inWord(glyphs[k - 1]); k--) word += glyphs[k - 1].xAdvance;
        // How many more of each repeated part, and by how much they overlap to fit exactly.
        int left = word - fixed, more = 0, overlap = 0;
        if (repeated > 0) {
            more = left > repeated ? left / repeated - 1 : 0;
            if (left > repeated * (more + 1)) {
                more++;
                const int excess = (more + 1) * repeated - left;
                if (excess > 0) {
                    overlap = excess / (more * parts);
                    left = 0;
                }
            }
            more = std::min(more, 1000);  // a font's parts may be as narrow as it likes
        }
        int x = left / 2;
        for (size_t k = end; k > i; k--) {
            Glyph g = glyphs[k - 1];
            const int width = widthOf(g);
            g.xAdvance = 0;
            for (int n = 0; n <= (g.kind == Repeated ? more : 0); n++) {
                x -= width - (n > 0 ? overlap : 0);
                g.xOffset = x;
                out.push_back(g);
            }
        }
    }
    std::reverse(out.begin(), out.end());
    glyphs.swap(out);
}

void arabicFeatures(Plan& plan) {
    plan.enable(tag("stch"));
    plan.pause(noteStretch);
    plan.enable(tag("ccmp"), kSeesJoiner);
    plan.enable(tag("locl"), kSeesJoiner);
    plan.pause();
    joiningFeatures(plan);
    // A joiner keeps letters from melting together here, as a non-joiner does.
    plan.enable(tag("rlig"), kSeesJoiner | kHasFallback);
    plan.pause();
    plan.enable(tag("calt"), kSeesJoiner);
    plan.pause();
    plan.enable(tag("rclt"), kSeesJoiner);
    plan.enable(tag("liga"), kSeesJoiner);
    plan.enable(tag("clig"), kSeesJoiner);
    plan.enable(tag("mset"), kSeesJoiner);
}

void arabicMasks(const Plan& plan, const Shaping&, Buffer& b) { joinLetters(plan, b); }

// The small signs that change a letter, which go next to it before the vowels.
bool changesLetter(uint32_t c) {
    static const uint16_t signs[] = {0x0654, 0x0655, 0x0658, 0x06DC, 0x06E3, 0x06E7, 0x06E8, 0x08CA, 0x08CB, 0x08CD, 0x08CE, 0x08CF, 0x08D3, 0x08F3};
    return std::binary_search(std::begin(signs), std::end(signs), c);
}

void arabicMarks(Buffer& b, size_t from, size_t to) {
    size_t start = from, i = from;
    for (const int order : {220, 230}) {
        while (i < to && b.in[i].order < order) i++;
        if (i == to) break;
        if (b.in[i].order > order) continue;
        size_t end = i;
        while (end < to && b.in[end].order == order && changesLetter(b.in[end].character)) end++;
        if (end == i) continue;
        b.join(start, end);
        const auto at = [&](size_t k) { return b.in.begin() + static_cast<ptrdiff_t>(k); };
        std::rotate(at(start), at(i), at(end));
        // Still in order, for what asks whether anything was kept out of it.
        for (size_t k = start; k < start + (end - i); k++) b.in[k].order = order == 220 ? 25 : 26;
        start += end - i;
        i = end;
    }
}

}  // namespace

void joiningFeatures(Plan& plan) {
    for (const uint32_t form : kForms) {
        const bool syriac = (form & 0xFF) == '2' || (form & 0xFF) == '3';
        plan.add(form, kSeesJoiner | (plan.script == tag("Arab") && !syriac ? kHasFallback : 0u));
        plan.pause();
    }
}

bool joinsLetters(uint32_t script) {
    for (const uint32_t s : {tag("Adlm"), tag("Arab"), tag("Chrs"), tag("Rohg"), tag("Mand"), tag("Mani"), tag("Mong"), tag("Nkoo"), tag("Ougr"), tag("Phag"), tag("Phlp"), tag("Sogd"), tag("Syrc")})
        if (s == script) return true;
    return false;
}

void joinLetters(const Plan& plan, Buffer& b) {
    std::vector<uint8_t> forms(b.in.size(), NoForm);
    size_t before = SIZE_MAX;
    int state = 0;
    for (size_t i = 0; i < b.in.size(); i++) {
        int column = 0;
        switch (kindOf(b.in[i].character).joining) {
            case Joining::T: continue;  // passed over, as marks are
            case Joining::U: column = 0; break;
            case Joining::L: column = 1; break;
            case Joining::D: column = 2; break;
            case Joining::R: column = 3; break;
            case Joining::Alaph: column = 4; break;
            case Joining::DalathRish: column = 5; break;
        }
        const Step& step = kSteps[state][column];
        if (step.before != NoForm && before != SIZE_MAX) forms[before] = step.before;
        forms[i] = step.now;
        before = i;
        state = step.next;
    }
    // Mongolian's choosers of a form take part in what their letter does.
    for (size_t i = 1; i < b.in.size(); i++) {
        const uint32_t c = b.in[i].character;
        if ((c >= 0x180B && c <= 0x180D) || c == 0x180F) forms[i] = forms[i - 1];
    }
    uint32_t masks[NoForm + 1] = {};
    for (int f = 0; f < NoForm; f++) masks[f] = plan.mask(kForms[f]);
    for (size_t i = 0; i < b.in.size(); i++) b.in[i].mask |= masks[forms[i]];
}

const Rules& arabicRules() {
    static const Rules rules = [] {
        Rules r;
        r.features = arabicFeatures;
        r.masks = arabicMasks;
        r.marks = arabicMarks;
        r.after = stretch;
        return r;
    }();
    return rules;
}

}  // namespace ww::text
