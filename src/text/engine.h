// The text engine: a font at a size, measuring, and drawing.
//
// Everything here is in device pixels, the pixels of the picture or screen being drawn on.
// A font is made for a size in logical pixels and a scale (1 on an ordinary screen, 1.5 or 2
// on a dense one); the two multiplied are how many device pixels its em is.
//
// Measuring and drawing go by one rule:
//
//   - A line is shaped (shape.h): its glyphs chosen, put in the order they are drawn, kerned and
//     marked. A glyph's advance is what the font then gives it, scaled to the size in device
//     pixels and rounded to a whole device pixel.
//   - A line's width is the sum of its glyphs' advances, and each glyph is drawn where the
//     advances before it add up to. So measuring and drawing use the same whole numbers,
//     and a caret placed by measuring is where the text was drawn, exactly.
//   - Sizes in logical pixels are these divided by the scale. Rounding happens once, in
//     device pixels, never in logical ones: on a screen at 2x a glyph may be 13 device
//     pixels wide, which is 6.5 logical ones, and a line of them does not grow loose.
//
// So what a part of a line takes is not always what it would take alone: "AV" may be narrower
// than "A" and "V". Whoever wants a place inside a line asks the line (Line::places).
#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "characters.h"
#include "face.h"
#include "fonts.h"
#include "raster.h"
#include "shape.h"

namespace ww::text {

class Font;

// One glyph of a line of text, placed.
struct PlacedGlyph {
    Font* font = nullptr;    // the font asked for, or another one that has the character
    int glyph = 0;
    int x = 0;               // where its origin is, from the left of the line
    int up = 0;              // and how far above the baseline: a mark on a letter
    int advance = 0;
    uint32_t character = 0;  // the first character of the text it stands for, counted from its start
};

// Where a character is in a line. A cluster (what a caret goes over in one step) takes room
// between two edges; its further characters are where it ends, and take none.
struct Place {
    int along = 0;           // the room the text before it takes, in the order it is read
    int start = 0, end = 0;  // where it starts and ends as it is read: end is left of start in right-to-left text
};

// How a line is laid out, beyond its font.
struct LineStyle {
    Direction direction = Direction::ByText;
    int tab = 0;             // the room a tab takes, in device pixels, and
    int object = 0;          // the room an object takes that stands among the letters (U+FFFC)
    std::vector<int> objects{};  // where each has its own: the k-th's; those past them take `object`
    bool operator==(const LineStyle&) const = default;
};

// A line of text, shaped: its glyphs in the order they are drawn, from the left.
struct Line {
    std::string text;
    LineStyle style;
    int width = 0;
    uint8_t level = 0;       // the line's direction: odd is right to left
    std::vector<PlacedGlyph> glyphs;

    // One for each character and one for the end, worked out when first asked for.
    const std::vector<Place>& places() const;
    // Each character's direction; empty where all of the line runs to the right.
    std::vector<uint8_t> levels;
    // Whether every character is a place a caret may stand before.
    bool plain = true;
    const std::u32string& characters() const { return characters_; }
    // Where a caret stands that is before a character, or at the end. Between text of two
    // directions there are two places it could be; it is where text of the line's own direction
    // would go on, so that each place a caret can have in the text is one of its own in the line.
    int caret(size_t character) const;
    // The glyphs that stand for the characters from one up to another. Those of the span given
    // back are all of them, but in a line of mixed direction others may stand among them.
    std::span<const PlacedGlyph> among(uint32_t from, uint32_t to) const;

private:
    friend class Font;
    struct Run {             // text shaped together, in the order drawn
        uint32_t from, to;
        size_t firstGlyph, lastGlyph;
        int left, right;
        bool rightToLeft;
    };
    std::vector<Run> runs_;
    std::u32string characters_;
    mutable std::vector<Place> places_;
    mutable std::once_flag placed_;
};

struct FontRequest {
    float size = 12;        // logical pixels to the em
    float scale = 1;        // device pixels to a logical one
    int weight = 400;
    bool italic = false;
    bool hinting = true;
};

class Font {
public:
    // The font for a family and a style: FontBook::match on the installed fonts, so there
    // is always one unless the machine has no fonts at all (then null).
    static std::shared_ptr<Font> get(const std::string& family, const FontRequest& request);
    // The same for a font already chosen. Asking twice gives the same Font. A character it
    // lacks is looked for in `book`, the fonts it was chosen from: the installed ones if null.
    static std::shared_ptr<Font> of(const Match& match, const FontRequest& request, std::shared_ptr<FontBook> book = nullptr);

    const Face& face() const { return *face_; }
    const std::shared_ptr<Face>& sharedFace() const { return face_; }
    const FontRequest& request() const { return request_; }
    const Coords& coords() const { return coords_; }
    float pixelsPerEm() const { return ppem_; }
    bool fakeBold() const { return fakeBold_; }
    bool fakeItalic() const { return fakeItalic_; }

    // -- The line, in device pixels --
    int ascent() const { return ascent_; }      // from the baseline up
    int descent() const { return descent_; }    // from the baseline down
    int lineGap() const { return lineGap_; }    // extra between lines
    int height() const { return ascent_ + descent_ + lineGap_; }
    int xHeight() const { return xHeight_; }
    int capHeight() const { return capHeight_; }

    // -- Measuring --
    int advance(int glyph);
    // A character's width, in whichever font has it.
    int charWidth(uint32_t codepoint);
    int width(std::string_view utf8) { return line(utf8)->width; }
    // A line of text, shaped. Each thread keeps those it asked for last: a text is drawn again
    // and again, and measured before.
    std::shared_ptr<const Line> line(std::string_view utf8, const LineStyle& style = {});
    // The font that has a character and its glyph there: this one, or another found for it.
    // The missing-glyph box of this font if no font has the character.
    Font* fontFor(uint32_t codepoint, int& glyph);

    // -- Drawing --
    // A glyph's picture. `foreground` (0xRRGGBBAA) matters only to a colour glyph that uses
    // the colour of the text for part of itself. The picture is kept; the reference is good
    // for as long as the font is.
    const GlyphImage& image(int glyph, uint32_t foreground = 0x000000FF);
    // A glyph's outline in device pixels, y growing upwards, from its origin: as its picture is
    // drawn but not fitted to pixels (N3: text through a transform). False for a glyph with none.
    bool outline(int glyph, Path& out) const;

    ~Font();
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

private:
    Font() = default;

    std::shared_ptr<Face> face_;
    std::shared_ptr<FontBook> book_;  // where a character it lacks is looked for; null: the installed fonts
    FontRequest request_;
    Coords coords_;
    float ppem_ = 0, unit_ = 0;  // unit_: device pixels for one unit of the font
    bool fakeBold_ = false, fakeItalic_ = false;
    int boldExtra_ = 0;
    int ascent_ = 0, descent_ = 0, lineGap_ = 0, xHeight_ = 0, capHeight_ = 0;
    // The hinting rule: where the x-height and the capital height are, and where they go.
    float xScaled_ = 0, capScaled_ = 0, xSnapped_ = 0, capSnapped_ = 0;

    // What any thread reads without a lock, so that the cores of a parallel section drawing
    // text in one font never wait for each other (G64): each glyph's width, INT_MIN until it is
    // worked out (two threads working one out at once find the same); and an ordinary glyph's
    // picture by its number, in pages of kPage made as they are first needed. A picture, once
    // there, stays for as long as the font.
    static constexpr int kPage = 256;
    std::unique_ptr<std::atomic<int>[]> advances_;
    std::unique_ptr<std::atomic<std::atomic<GlyphImage*>*>[]> pages_;
    int pageCount_ = 0;
    // The rest, under the lock: colour glyphs' pictures, by glyph and the text's colour, and
    // what was found for the characters this font lacks.
    std::mutex mutex_;
    std::unordered_map<uint64_t, std::unique_ptr<GlyphImage>> images_;
    struct Other {
        std::shared_ptr<Font> font;  // null: this font
        int glyph = 0;
    };
    std::unordered_map<uint64_t, Other> others_;
    // How each script is shaped in this font, each made when first needed and kept: a list that
    // is only added to at its head, read without a lock.
    struct KeptPlan {
        uint32_t script;
        bool rightToLeft;
        std::unique_ptr<ShapePlan> plan;
        KeptPlan* next;
    };
    std::atomic<KeptPlan*> plans_{nullptr};
    const ShapePlan& planFor(uint32_t script, bool rightToLeft);
    // The font for what a caret goes over in one step, which is drawn from one font if one has
    // all of it.
    Font* fontForCluster(const std::u32string& text, size_t from, size_t to);
    Font* another(uint32_t codepoint, bool colored, int& glyph);
    std::shared_ptr<Line> shapeLine(std::string_view utf8, const LineStyle& style);

    GlyphImage render(int glyph, uint32_t foreground) const;
};

// Characters that take no room and are not drawn: control characters, and the marks that
// only steer how other characters join or which way text runs.
bool invisible(uint32_t codepoint);

// The next character of UTF-8 text from `at`, which is moved past it. A byte that is not
// UTF-8 is read as U+FFFD.
uint32_t nextCodepoint(std::string_view text, size_t& at);

// Draws a line of text into a picture of `width` by `height` pixels, four bytes each (red,
// green, blue, alpha; the colours not multiplied by the alpha), with its start at `x` and
// its baseline at `baseline`. `color` is 0xRRGGBBAA. Returns the line's width.
int drawText(uint8_t* rgba, int width, int height, Font& font, std::string_view utf8, int x, int baseline, uint32_t color);

// One glyph's picture laid onto such a picture, its origin at (x, baseline).
void drawGlyph(uint8_t* rgba, int width, int height, const GlyphImage& image, int x, int baseline, uint32_t color);

}  // namespace ww::text
