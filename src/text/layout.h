// The text engine: the tables a font carries for choosing and placing glyphs (OpenType layout).
//
// GSUB says which glyphs to put in place of which (a joined form, a ligature, a conjunct), GPOS
// where to put them (kerning, a mark on its base), and GDEF what each glyph is (a base, a
// ligature, a mark). GSUB and GPOS hold numbered lookups, each a rule of one kind; features
// name sets of them ('liga', 'init'), and each script and language says which features it has.
//
// A Plan is the features wanted for one script in one font, made into lists of lookups to run in
// order, with pauses between where a script's own rules step in (shape.cpp). The characters
// being shaped are in a Buffer, in the order they are read; right-to-left text is turned round
// after everything else.
#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "../unicode.h"
#include "characters.h"
#include "face.h"

namespace ww::text {

// One glyph being shaped, and the character it came from.
struct Glyph {
    uint32_t character = 0;
    int glyph = 0;
    uint32_t mask = 0;      // the features it takes part in, by the plan's bits
    uint32_t cluster = 0;   // the first character of the text it stands for

    // What the character was.
    unicode::Category category = unicode::Category::Cn;
    uint8_t order = 0;      // its combining class, changed to the order marks are drawn in
    bool ignorable = false; // no picture of its own; passed over by lookups
    bool hidden = false;    // the same, but lookups that substitute must see it
    bool continues = false; // part of the cluster before it
    uint8_t space = 0;      // a space the font has no glyph for: which (shape.cpp)

    // What the glyph is, by GDEF: kBase, kLigature or kMark, and its class of marks above.
    enum : uint16_t { kBase = 2, kLigature = 4, kMark = 8 };
    uint16_t is = 0;
    bool substituted = false, ligated = false, multiplied = false;

    // Which ligature it is or belongs to (0 none), and which part of it: for the ligature
    // itself how many parts it has, for a mark the part it is on.
    uint32_t ligature = 0;
    uint8_t part = 0;
    bool whole = false;     // the ligature itself

    // What a script's own rules keep: a syllable's number and kind, a category, a place.
    uint8_t syllable = 0, syllableKind = 0;
    uint8_t kind = 0, place = 0;

    // Where it goes, in the font's units, y growing upwards.
    int xAdvance = 0, yAdvance = 0, xOffset = 0, yOffset = 0;
    int attachedTo = 0;     // how far away the glyph is that this one moves with
    enum Attachment : uint8_t { None, ToBase, Cursive } attachment = None;

    int parts() const { return (is & kLigature) != 0 && whole ? part : 1; }
    int partOn() const { return whole ? 0 : part; }
    bool joiner() const { return character == 0x200D; }
    bool nonJoiner() const { return character == 0x200C; }
    bool passedOver() const { return ignorable && !substituted; }
    bool unicodeMark() const {
        return category == unicode::Category::Mn || category == unicode::Category::Mc || category == unicode::Category::Me;
    }
};

// The glyphs being shaped. A pass over them reads `in` from `at` and writes `out`; finish() makes
// what was written what is read.
class Buffer {
public:
    std::vector<Glyph> in, out;
    size_t at = 0;
    bool writing = false;
    bool rightToLeft = false;
    uint32_t lastLigature = 0;
    int64_t budget = 0;     // how many more steps a font may take: a bad one could go on for ever
    int64_t tries = 0;      // and how many more of its rules may be tried, which ends the steps too

    size_t size() const { return in.size(); }
    Glyph& now() { return in[at]; }
    // How many come before the place reached, and how many there are from it on.
    size_t behind() const { return writing ? out.size() : at; }
    size_t ahead() const { return in.size() - at; }
    std::vector<Glyph>& past() { return writing ? out : in; }

    void start() {
        out.clear();
        out.reserve(in.size() + 8);
        writing = true;
        at = 0;
    }
    void finish() {
        out.insert(out.end(), in.begin() + static_cast<ptrdiff_t>(at), in.end());
        in.swap(out);
        out.clear();
        writing = false;
        at = 0;
    }
    void next() {
        if (writing) out.push_back(in[at]);
        at++;
    }
    void skip() { at++; }
    // Moves to a place counted from the start of what was written.
    void moveTo(size_t place);
    // Writes a copy of the glyph now, as another character or glyph.
    Glyph& put(const Glyph& g) {
        out.push_back(g);
        return out.back();
    }
    // One cluster of the glyphs from `from` up to `to`, in what is read or what was written.
    void join(size_t from, size_t to);
    void joinWritten(size_t from, size_t to);
    // Drops the glyph now; its cluster goes to a neighbour.
    void drop();
};

// What one feature asks, as it is added to a plan.
enum FeatureFlags : unsigned {
    kEverywhere = 1,         // on for all the text; otherwise only where a script's rules set its bit
    kHasFallback = 2,        // kept in the plan though the font lacks it: we do it ourselves
    kSeesNonJoiner = 4,      // a zero-width non-joiner is matched, not passed over
    kSeesJoiner = 8,         // the same for the joiner
    kSeesJoiners = 12,
    kWithinSyllable = 16,    // matches nothing beyond the syllable
};

struct Plan;
struct Shaping;  // the font and what a script's rules keep: shape.h
using Pause = void (*)(const Plan&, const Shaping&, Buffer&);

// A lookup to run, for the glyphs whose mask meets this one.
struct LookupUse {
    uint16_t index = 0;
    uint32_t mask = 0;
    bool passNonJoiner = true, passJoiner = true, withinSyllable = false;
};

// What of GSUB, GPOS and GDEF a face has, read once.
class Layout {
public:
    explicit Layout(const Face& face);

    bool has(int table) const { return tables_[table].at != 0; }
    // A script in a table: its place, by the first of `tags` the table has, or else the table's
    // default ('DFLT', and by an old custom 'latn'). `chosen` is the tag found, `exact` whether it
    // was one asked for. 0 for none.
    size_t script(int table, const std::vector<uint32_t>& tags, uint32_t& chosen, bool& exact) const;
    size_t language(size_t script, uint32_t tag) const;
    // A feature of a language's: its place in the list of features, or -1.
    int feature(int table, size_t language, uint32_t tag) const;
    int requiredFeature(size_t language) const;
    uint32_t featureTag(int table, int feature) const;
    void lookupsOf(int table, int feature, const Coords& coords, std::vector<uint16_t>& out) const;
    int lookupCount(int table) const;

    // Runs one lookup over the whole of the text.
    void run(int table, const LookupUse& use, const Coords& coords, Buffer& buffer) const;
    // Whether a lookup would put something in place of exactly these glyphs.
    bool wouldSubstitute(uint16_t lookup, const int* glyphs, size_t count, bool nothingAround) const;

    bool hasClasses() const { return classes_ != 0; }
    uint16_t propertiesOf(int glyph) const;
    bool inMarkSet(int set, int glyph) const;

    // The older way fonts kern, the `kern` table: how much a pair is moved. 0 for none.
    bool hasKern() const { return !kern_.empty(); }
    int kern(int left, int right) const;

    float delta(size_t device, const Coords& coords) const;

    // A quick no to whether a glyph starts a lookup: three small sets it must be in all of.
    struct Digest {
        uint64_t a = 0, b = 0, c = 0;
        void add(int glyph);
        void addRange(int from, int to);
        bool may(int glyph) const;
    };

private:
    friend struct Run;
    struct Table {
        size_t at = 0, scripts = 0, features = 0, lookups = 0, variations = 0;
        std::vector<Digest> digests;
    };
    struct KernPart {
        size_t at = 0;
        int pairs = 0;
        bool classes = false;
    };
    Reader file_;
    Table tables_[2];
    size_t classes_ = 0, markClasses_ = 0, markSets_ = 0, store_ = 0;
    std::vector<KernPart> kern_;

    // `most` is how many more glyphs of the font's lists may be read for digests.
    Digest digestOf(int table, int lookup, int64_t& most) const;
};

enum { kGsub = 0, kGpos = 1 };

// The features of one script in one font, made into lookups to run.
struct Plan {
    uint32_t script = 0;                        // 'Arab'
    bool rightToLeft = false;
    uint32_t chosen[2] = {0, 0};                // the script tag each table was read by
    bool found[2] = {false, false};
    uint32_t everywhere = 0;                    // the mask every glyph starts with

    struct Wanted {
        uint32_t tag;
        unsigned flags;
        uint32_t value;
        int stage[2];
    };
    struct Feature {
        uint32_t tag;
        uint32_t mask;
        uint32_t one;                           // its bit for "on"
        bool fallback;                          // the font lacks it
        int index[2];
        int stage[2];
        unsigned flags;
    };
    struct Stage {
        size_t end;                             // how many lookups there are by its end
        Pause pause;
    };
    std::vector<Wanted> wanted;
    std::vector<Feature> features;              // by tag
    std::vector<LookupUse> lookups[2];
    std::vector<Stage> stages[2];
    std::vector<std::pair<int, Pause>> pauses[2];
    int stage[2] = {0, 0};

    void enable(uint32_t tag, unsigned flags = 0, uint32_t value = 1) { add(tag, flags | kEverywhere, value); }
    void disable(uint32_t tag) { add(tag, kEverywhere, 0); }
    void add(uint32_t tag, unsigned flags = 0, uint32_t value = 1) { wanted.push_back({tag, flags, value, {stage[0], stage[1]}}); }
    void pause(Pause then = nullptr) {
        pauses[kGsub].emplace_back(stage[kGsub], then);
        stage[kGsub]++;
    }

    void choose(const Layout& layout, const std::vector<uint32_t>& tags);
    void compile(const Layout& layout, const Coords& coords);
    const Feature* feature(uint32_t tag) const;
    uint32_t mask(uint32_t tag) const;          // its bit for "on", 0 where neither font nor we have it
    // Whether a feature's lookups at its stage would substitute these glyphs.
    bool wouldSubstitute(const Layout& layout, uint32_t tag, const int* glyphs, size_t count, bool nothingAround) const;

    void run(int table, const Layout& layout, const Shaping& shaping, Buffer& buffer) const;

private:
    size_t language_[2] = {0, 0};
};

// Every mark and joined letter moved to where what it hangs from went.
void settleAttachments(Buffer& buffer);

}  // namespace ww::text
