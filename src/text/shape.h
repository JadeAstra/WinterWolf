// The text engine: shaping, the characters of one script turned into glyphs in their places.
//
// For most scripts a character is a glyph, and this only joins ligatures, kerns, and puts marks
// on their letters. Arabic's letters have a form for each place in a word; the Indic scripts put
// parts of a syllable before the letter they follow and melt letters together. What a font does
// of this is in its tables (layout.h); what it does not is here: which letters join, where a
// syllable starts and ends, which part of it goes where. Each script or family of scripts has
// its Rules, called at set points on the way:
//
//   characters   made ready (Rules::before), each given a glyph, with marks put in order and
//                a letter and its mark made one character where the font has that
//   substitution the font's features, in stages, the script's own rules between them (pauses)
//   placing      each glyph's width, the font's kerning and marks, the marks' own widths dropped
//
// Which characters are shaped together (one script, one font, one direction) is for the caller:
// engine.cpp. Everything here is in the font's units and in the order the text is read; the
// result is in the order it is drawn, from the left.
//
// The rules are those the scripts' OpenType specifications give; where they leave a choice, what
// HarfBuzz does, which browsers and most systems draw text by. tests/text_shape.ww holds results
// checked against it.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "characters.h"
#include "face.h"
#include "layout.h"

namespace ww::text {

// The font at a place on its axes, and what a script's rules worked out for the plan.
struct Shaping {
    const Face& face;
    const Layout& layout;
    const Coords& coords;
};

// How a script is shaped, where it is not as Latin is. A null member does nothing.
struct Rules {
    void (*features)(Plan&) = nullptr;    // those it needs, with its pauses
    void (*overrides)(Plan&) = nullptr;   // after the usual ones
    void (*before)(const Plan&, const Shaping&, Buffer&) = nullptr;
    void (*masks)(const Plan&, const Shaping&, Buffer&) = nullptr;
    // One step of taking a character apart or putting two together, in place of Unicode's.
    bool (*parts)(uint32_t c, uint32_t& a, uint32_t& b) = nullptr;
    uint32_t (*joined)(const Plan&, uint32_t a, uint32_t b) = nullptr;
    // Marks already in the order of their classes, put in the order they are drawn.
    void (*marks)(Buffer&, size_t from, size_t to) = nullptr;
    // Whether a character the font has is left as it is: always, where no mark is on it, or never.
    // Everything in its place, in the order it is drawn, with what draws nothing gone.
    void (*after)(const Shaping&, std::vector<Glyph>& glyphs) = nullptr;
    enum Whole : uint8_t { No, Yes, Always } keepsWhole = Yes;
    enum Widths : uint8_t { Keep, DropFirst, DropLast } markWidths = DropLast;
    uint32_t placing = 0;                 // GPOS is used only if it has this script
    bool kerns = true;                    // by the font's older table of pairs, where GPOS has no kerning
    bool placesMarks = true;              // marks are placed by their shapes where the font does not say
};

// Everything to shape one script in one font, made once and kept (Font::planFor).
struct ShapePlan {
    Plan plan;
    const Rules* rules = nullptr;
    uint32_t fraction = 0, numerator = 0, denominator = 0, rightMirror = 0;
    bool places = false, kerns = false, zeroes = false, marksByShape = false;

    static std::unique_ptr<ShapePlan> make(const Shaping& shaping, uint32_t script, bool rightToLeft);
};

struct ShapedGlyph {
    int glyph = 0;
    uint32_t cluster = 0;    // the first character of the text it stands for, counted from the start of the text
    int advance = 0, x = 0, y = 0;
};

// Shapes `text` from `from` to `to`, all of one script and direction, and adds the glyphs to `out`.
void shape(const ShapePlan& plan, const Shaping& shaping, const std::u32string& text, size_t from, size_t to, std::vector<ShapedGlyph>& out);

// -- For the rules of each script --

const Rules& arabicRules();
const Rules& indicRules();
const Rules& khmerRules();
const Rules& myanmarRules();
const Rules& universalRules();

// The forms of joined letters set on the glyphs' masks: Arabic's and those of like scripts.
void joinLetters(const Plan& plan, Buffer& buffer);
bool joinsLetters(uint32_t script);
void joiningFeatures(Plan& plan);

// Moves the glyph at `from` to `to` in what is read, the ones between closing up; all one cluster.
void moveGlyph(Buffer& buffer, size_t from, size_t to);
// Puts the glyphs from `from` to `to` in the order of their places, those of one place as they were.
void sortByPlace(Buffer& buffer, size_t from, size_t to);
// A dotted circle at the start of every syllable of kind `broken`, for its marks to stand on:
// after a glyph of kind `after`, if there is one. The circle is of kind `circle`, at `place`.
void insertCircles(const Shaping& shaping, Buffer& buffer, int broken, int circle, int after, int place);
// Vowels that must not follow one another, kept apart by a dotted circle.
void partVowels(const Plan& plan, const Shaping& shaping, Buffer& buffer);
// Where the syllable that starts at `from` ends.
size_t syllableEnd(const Buffer& buffer, size_t from);
void forgetSyllables(const Plan& plan, const Shaping& shaping, Buffer& buffer);

// The syllables of a script as rules over kinds of characters, written as "C N? (H C)*": names,
// ( ) | ? * +. A name is a kind of character or one of the parts given before it.
class Grammar {
public:
    struct Name {
        const char* name;
        int kind;
    };
    struct Part {
        const char* name;
        const char* rule;
    };
    Grammar(std::vector<Name> kinds, std::vector<Part> parts, std::vector<Part> rules);
    // The longest run from the start that a rule takes, and which rule (the first of those that
    // take as much); 0 where none does.
    size_t match(const uint8_t* kinds, size_t count, int& rule) const;

private:
    struct State {
        int16_t next[64];
        int rule;
    };
    std::vector<State> states_;
};

}  // namespace ww::text
