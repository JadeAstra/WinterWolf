// The tables a font carries for choosing and placing glyphs: see layout.h.
//
// Everything is read from the font's bytes as it is needed. A read outside them gives 0 (Reader),
// so a damaged font chooses wrong glyphs at worst; a Buffer's budget ends one that would go on
// for ever, and kDeepest one whose lookups call each other round in a circle.

#include "layout.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "shape.h"
#include "variation.h"

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

namespace {

constexpr int kDeepest = 64;          // lookups calling lookups
constexpr size_t kLongest = 64;       // glyphs one rule may match
constexpr uint32_t kGlobalBit = 1u << 31;

enum LookupFlag : uint32_t {
    kRightToLeft = 0x0001,
    kIgnoreAny = 0x000E,              // bases, ligatures, marks: the bits Glyph::is has them in
    kUseMarkSet = 0x0010,
    kMarkClass = 0xFF00,
};

int rounded(float v) { return static_cast<int>(std::floor(v + 0.5f)); }

// A glyph's place in a list of glyphs (a Coverage table), or -1.
int covered(const Reader& r, size_t at, int glyph) {
    const uint32_t g = static_cast<uint32_t>(glyph);
    const int count = r.u16(at + 2);
    if (r.u16(at) == 1) {
        int low = 0, high = count - 1;
        while (low <= high) {
            const int mid = (low + high) / 2;
            const uint32_t v = r.u16(at + 4 + 2 * static_cast<size_t>(mid));
            if (v == g) return mid;
            if (v < g) low = mid + 1;
            else high = mid - 1;
        }
    } else if (r.u16(at) == 2) {
        int low = 0, high = count - 1;
        while (low <= high) {
            const int mid = (low + high) / 2;
            const size_t range = at + 4 + 6 * static_cast<size_t>(mid);
            if (g < r.u16(range)) high = mid - 1;
            else if (g > r.u16(range + 2)) low = mid + 1;
            else return r.u16(range + 4) + static_cast<int>(g - r.u16(range));
        }
    }
    return -1;
}

// A glyph's class by a ClassDef table; 0 for one it does not list.
int classOf(const Reader& r, size_t at, int glyph) {
    const uint32_t g = static_cast<uint32_t>(glyph);
    if (r.u16(at) == 1) {
        const uint32_t first = r.u16(at + 2);
        return g >= first && g - first < r.u16(at + 4) ? r.u16(at + 6 + 2 * static_cast<size_t>(g - first)) : 0;
    }
    if (r.u16(at) == 2) {
        int low = 0, high = r.u16(at + 2) - 1;
        while (low <= high) {
            const int mid = (low + high) / 2;
            const size_t range = at + 4 + 6 * static_cast<size_t>(mid);
            if (g < r.u16(range)) high = mid - 1;
            else if (g > r.u16(range + 2)) low = mid + 1;
            else return r.u16(range + 4);
        }
    }
    return 0;
}

int bitsOf(uint32_t v) {
    int n = 0;
    for (; v != 0; v &= v - 1) n++;
    return n;
}

}  // namespace

// ---- The text being shaped ----

void Buffer::moveTo(size_t place) {
    if (!writing) {
        at = std::min(place, in.size());
        return;
    }
    if (out.size() < place) {
        const size_t count = std::min(place - out.size(), in.size() - at);
        out.insert(out.end(), in.begin() + static_cast<ptrdiff_t>(at), in.begin() + static_cast<ptrdiff_t>(at + count));
        at += count;
    } else if (out.size() > place) {
        // Back again: what was written is to be read once more.
        const size_t count = out.size() - place;
        if (at < count) {
            in.insert(in.begin(), count - at, Glyph());
            at = count;
        }
        at -= count;
        std::copy(out.begin() + static_cast<ptrdiff_t>(place), out.end(), in.begin() + static_cast<ptrdiff_t>(at));
        out.resize(place);
    }
}

void Buffer::join(size_t from, size_t to) {
    if (to > in.size() || to < from + 2) return;
    uint32_t cluster = in[from].cluster;
    for (size_t i = from + 1; i < to; i++) cluster = std::min(cluster, in[i].cluster);
    while (to < in.size() && in[to - 1].cluster == in[to].cluster) to++;
    while (at < from && in[from - 1].cluster == in[from].cluster) from--;
    if (writing && at == from && in[from].cluster != cluster) {
        const uint32_t was = in[from].cluster;
        for (size_t i = out.size(); i > 0 && out[i - 1].cluster == was; i--) out[i - 1].cluster = cluster;
    }
    for (size_t i = from; i < to; i++) in[i].cluster = cluster;
}

void Buffer::joinWritten(size_t from, size_t to) {
    if (to > out.size() || to < from + 2) return;
    uint32_t cluster = out[from].cluster;
    for (size_t i = from + 1; i < to; i++) cluster = std::min(cluster, out[i].cluster);
    while (from > 0 && out[from - 1].cluster == out[from].cluster) from--;
    while (to < out.size() && out[to - 1].cluster == out[to].cluster) to++;
    if (to == out.size()) {
        const uint32_t was = out[to - 1].cluster;
        for (size_t i = at; i < in.size() && in[i].cluster == was; i++) in[i].cluster = cluster;
    }
    for (size_t i = from; i < to; i++) out[i].cluster = cluster;
}

void Buffer::drop() {
    const uint32_t cluster = in[at].cluster;
    const bool lives = (at + 1 < in.size() && in[at + 1].cluster == cluster) || (!out.empty() && out.back().cluster == cluster);
    if (!lives) {
        if (!out.empty()) {
            const uint32_t was = out.back().cluster;
            if (cluster < was)
                for (size_t i = out.size(); i > 0 && out[i - 1].cluster == was; i--) out[i - 1].cluster = cluster;
        } else if (at + 1 < in.size()) {
            join(at, at + 2);
        }
    }
    at++;
}

// ---- What a face has ----

void Layout::Digest::add(int glyph) {
    const uint32_t g = static_cast<uint32_t>(glyph);
    a |= 1ull << (g & 63);
    b |= 1ull << ((g >> 4) & 63);
    c |= 1ull << ((g >> 9) & 63);
}

void Layout::Digest::addRange(int from, int to) {
    if (to < from) return;
    const auto fill = [&](uint64_t& set, int shift) {
        const uint32_t first = static_cast<uint32_t>(from) >> shift, last = static_cast<uint32_t>(to) >> shift;
        if (last - first >= 63) {
            set = ~0ull;
            return;
        }
        for (uint32_t k = first; k <= last; k++) set |= 1ull << (k & 63);
    };
    fill(a, 0);
    fill(b, 4);
    fill(c, 9);
}

bool Layout::Digest::may(int glyph) const {
    const uint32_t g = static_cast<uint32_t>(glyph);
    return ((a >> (g & 63)) & (b >> ((g >> 4) & 63)) & (c >> ((g >> 9) & 63)) & 1) != 0;
}

Layout::Layout(const Face& face) : file_(face.bytes()) {
    const Reader& r = file_;
    size_t at = 0, length = 0;
    if (face.table(tag("GDEF"), at, length) && r.u16(at) == 1) {
        const auto part = [&](size_t field) { return r.u16(at + field) != 0 ? at + r.u16(at + field) : 0; };
        const int minor = r.u16(at + 2);
        classes_ = part(4);
        markClasses_ = part(10);
        if (minor >= 2) markSets_ = part(12);
        if (minor >= 3 && r.u32(at + 14) != 0) store_ = at + r.u32(at + 14);
    }
    // Far more than any real font lists. A damaged one can claim thousands of millions.
    int64_t most = int64_t{1} << 22;
    for (int t = 0; t < 2; t++) {
        if (!face.table(t == kGsub ? tag("GSUB") : tag("GPOS"), at, length) || r.u16(at) != 1) continue;
        Table& table = tables_[t];
        table.at = at;
        table.scripts = at + r.u16(at + 4);
        table.features = at + r.u16(at + 6);
        table.lookups = at + r.u16(at + 8);
        if (r.u16(at + 2) >= 1 && r.u32(at + 10) != 0) table.variations = at + r.u32(at + 10);
        const int count = r.u16(table.lookups);
        table.digests.reserve(static_cast<size_t>(count));
        for (int k = 0; k < count; k++) table.digests.push_back(digestOf(t, k, most));
    }
    if (face.table(tag("kern"), at, length) && r.u16(at) == 0) {
        size_t part = at + 4;
        for (int k = 0, n = r.u16(at + 2); k < n && part + 14 <= at + length; k++) {
            const int coverage = r.u16(part + 4), format = coverage >> 8;
            // Horizontal kerning only: not minimum values, nor pairs moved up and down.
            if ((coverage & 7) == 1 && (format == 0 || format == 2)) kern_.push_back({part, r.u16(part + 6), format == 2});
            part += std::max<size_t>(r.u16(part + 2), 6);
        }
    }
}

int Layout::kern(int left, int right) const {
    const Reader& r = file_;
    int total = 0;
    for (const KernPart& part : kern_) {
        if (part.classes) {
            const auto of = [&](size_t table, int glyph) {
                const int first = r.u16(table), count = r.u16(table + 2);
                return glyph >= first && glyph < first + count ? static_cast<int>(r.u16(table + 4 + 2 * static_cast<size_t>(glyph - first))) : 0;
            };
            // The classes are written as how far into the table the number is.
            const size_t offset = static_cast<size_t>(of(part.at + r.u16(part.at + 8), left)) + static_cast<size_t>(of(part.at + r.u16(part.at + 10), right));
            if (offset >= r.u16(part.at + 12)) total += r.i16(part.at + offset);
            continue;
        }
        const uint32_t pair = (static_cast<uint32_t>(left) << 16) | static_cast<uint32_t>(right);
        int low = 0, high = part.pairs - 1;
        while (low <= high) {
            const int mid = (low + high) / 2;
            const size_t at = part.at + 14 + 6 * static_cast<size_t>(mid);
            const uint32_t v = r.u32(at);
            if (v == pair) {
                total += r.i16(at + 4);
                break;
            }
            if (v < pair) low = mid + 1;
            else high = mid - 1;
        }
    }
    return total;
}

Layout::Digest Layout::digestOf(int table, int lookup, int64_t& most) const {
    const Reader& r = file_;
    const size_t list = tables_[table].lookups;
    const size_t at = list + r.u16(list + 2 + 2 * static_cast<size_t>(lookup));
    Digest digest;
    for (int k = 0, n = r.u16(at + 4); k < n; k++) {
        size_t sub = at + r.u16(at + 6 + 2 * static_cast<size_t>(k));
        int type = r.u16(at);
        if (type == (table == kGsub ? 7 : 9)) {
            type = r.u16(sub + 2);
            sub += r.u32(sub + 4);
        }
        const bool context = type == (table == kGsub ? 5 : 7), chain = type == (table == kGsub ? 6 : 8);
        size_t coverage = sub + r.u16(sub + 2);
        if (context && r.u16(sub) == 3) coverage = sub + r.u16(sub + 6);
        if (chain && r.u16(sub) == 3) coverage = sub + r.u16(sub + 6 + 2 * static_cast<size_t>(r.u16(sub + 2)));
        const int count = r.u16(coverage + 2);
        most -= count + 1;
        if (most <= 0) {
            // Too many to read: any glyph may be among them, and each is looked for when shaping.
            digest.a = digest.b = digest.c = ~uint64_t{0};
            return digest;
        }
        for (int g = 0; g < count; g++) {
            if (r.u16(coverage) == 1) digest.add(r.u16(coverage + 4 + 2 * static_cast<size_t>(g)));
            else if (r.u16(coverage) == 2) digest.addRange(r.u16(coverage + 4 + 6 * static_cast<size_t>(g)), r.u16(coverage + 6 + 6 * static_cast<size_t>(g)));
        }
    }
    return digest;
}

size_t Layout::script(int table, const std::vector<uint32_t>& tags, uint32_t& chosen, bool& exact) const {
    const Reader& r = file_;
    const Table& t = tables_[table];
    exact = false;
    chosen = 0;
    if (t.at == 0) return 0;
    const auto find = [&](uint32_t wanted) -> size_t {
        for (int k = 0, n = r.u16(t.scripts); k < n; k++) {
            const size_t record = t.scripts + 2 + 6 * static_cast<size_t>(k);
            if (r.u32(record) == wanted) return t.scripts + r.u16(record + 4);
        }
        return 0;
    };
    for (const uint32_t wanted : tags) {
        if (const size_t found = find(wanted)) {
            chosen = wanted;
            exact = true;
            return found;
        }
    }
    for (const uint32_t wanted : {tag("DFLT"), tag("dflt"), tag("latn")}) {
        if (const size_t found = find(wanted)) {
            chosen = wanted;
            return found;
        }
    }
    return 0;
}

size_t Layout::language(size_t script, uint32_t wanted) const {
    const Reader& r = file_;
    if (script == 0) return 0;
    for (int k = 0, n = r.u16(script + 2); wanted != 0 && k < n; k++) {
        const size_t record = script + 4 + 6 * static_cast<size_t>(k);
        if (r.u32(record) == wanted) return script + r.u16(record + 4);
    }
    return r.u16(script) != 0 ? script + r.u16(script) : 0;
}

uint32_t Layout::featureTag(int table, int feature) const { return file_.u32(tables_[table].features + 2 + 6 * static_cast<size_t>(feature)); }

int Layout::requiredFeature(size_t language) const {
    if (language == 0 || file_.u16(language + 2) == 0xFFFF) return -1;
    return file_.u16(language + 2);
}

int Layout::feature(int table, size_t language, uint32_t wanted) const {
    if (language == 0) return -1;
    for (int k = 0, n = file_.u16(language + 4); k < n; k++) {
        const int index = file_.u16(language + 6 + 2 * static_cast<size_t>(k));
        if (index < file_.u16(tables_[table].features) && featureTag(table, index) == wanted) return index;
    }
    return -1;
}

int Layout::lookupCount(int table) const { return static_cast<int>(tables_[table].digests.size()); }

void Layout::lookupsOf(int table, int feature, const Coords& coords, std::vector<uint16_t>& out) const {
    const Reader& r = file_;
    const Table& t = tables_[table];
    size_t at = t.features + r.u16(t.features + 2 + 6 * static_cast<size_t>(feature) + 4);
    // A variable font may give a feature other lookups in part of its range.
    const uint32_t variations = t.variations != 0 && !coords.empty() ? std::min<uint32_t>(r.u32(t.variations + 4), 4096) : 0;
    for (uint32_t k = 0; k < variations; k++) {
        const size_t record = t.variations + 8 + 8 * static_cast<size_t>(k);
        const size_t conditions = t.variations + r.u32(record);
        bool holds = true;
        for (int c = 0, count = r.u32(record) != 0 ? r.u16(conditions) : 0; c < count && holds; c++) {
            const size_t condition = conditions + r.u32(conditions + 2 + 4 * static_cast<size_t>(c));
            const size_t axis = r.u16(condition + 2);
            const float place = axis < coords.size() ? coords[axis] : 0;
            holds = r.u16(condition) == 1 && place >= r.f2dot14(condition + 4) && place <= r.f2dot14(condition + 6);
        }
        if (!holds) continue;
        const size_t substitutes = t.variations + r.u32(record + 4);
        for (int s = 0, count = r.u32(record + 4) != 0 ? r.u16(substitutes + 4) : 0; s < count; s++) {
            const size_t other = substitutes + 6 + 6 * static_cast<size_t>(s);
            if (r.u16(other) == feature) at = substitutes + r.u32(other + 2);
        }
        break;
    }
    for (int k = 0, n = r.u16(at + 2); k < n; k++) {
        const uint16_t index = r.u16(at + 4 + 2 * static_cast<size_t>(k));
        if (index < t.digests.size()) out.push_back(index);
    }
}

uint16_t Layout::propertiesOf(int glyph) const {
    switch (classOf(file_, classes_, glyph)) {
        case 1: return Glyph::kBase;
        case 2: return Glyph::kLigature;
        case 3: return static_cast<uint16_t>(Glyph::kMark | (markClasses_ != 0 ? classOf(file_, markClasses_, glyph) << 8 : 0));
        default: return 0;
    }
}

bool Layout::inMarkSet(int set, int glyph) const {
    if (markSets_ == 0 || set >= file_.u16(markSets_ + 2)) return false;
    return covered(file_, markSets_ + file_.u32(markSets_ + 4 + 4 * static_cast<size_t>(set)), glyph) >= 0;
}

// What a variable font adds to a number at a place on its axes. A table of nudges for small
// sizes, which the same field may hold instead, is not used: they are for hinted outlines.
float Layout::delta(size_t device, const Coords& coords) const {
    const Reader& r = file_;
    if (store_ == 0 || coords.empty() || r.u16(device + 4) != 0x8000) return 0;
    return itemDelta(r, store_, r.u16(device), r.u16(device + 2), coords);
}

// ---- Running a lookup ----

struct Run {
    const Layout& layout;
    const Reader& r;
    const Coords& coords;
    Buffer& b;
    const int table;
    const uint32_t mask;
    const bool passNonJoiner, passJoiner, withinSyllable;
    uint32_t flags = 0;       // the lookup's flags, and above them the set of marks it sees
    int deep = 0;
    size_t lastBase = SIZE_MAX, lastBaseUntil = 0;

    using Match = bool (*)(const Run&, int glyph, size_t base, uint32_t value);
    static bool sameGlyph(const Run&, int glyph, size_t, uint32_t value) { return static_cast<uint32_t>(glyph) == value; }
    static bool sameClass(const Run& run, int glyph, size_t base, uint32_t value) { return classOf(run.r, base, glyph) == static_cast<int>(value); }
    static bool sameCoverage(const Run& run, int glyph, size_t base, uint32_t value) { return covered(run.r, base + value, glyph) >= 0; }

    // The places a rule matched, for each lookup calling another.
    static std::vector<size_t>& places(int deep) {
        static thread_local std::vector<size_t> kept[kDeepest];
        return kept[deep];
    }

    // Whether the lookup looks at a glyph at all, by its flags.
    bool seen(const Glyph& g, uint32_t with) const {
        if ((g.is & with & kIgnoreAny) != 0) return false;
        if ((g.is & Glyph::kMark) != 0) {
            if ((with & kUseMarkSet) != 0) return layout.inMarkSet(static_cast<int>(with >> 16), g.glyph);
            if ((with & kMarkClass) != 0) return (with & kMarkClass) == (g.is & kMarkClass);
        }
        return true;
    }

    // The way from one glyph of a rule to the next, over those the lookup passes. `around` is for
    // what stands before and after what a rule changes.
    struct Walk {
        const Run& run;
        const uint32_t with;
        const bool around;
        size_t at;
        uint8_t syllable = 0;
        Match match = nullptr;
        size_t base = 0;

        Walk(const Run& r, size_t from, bool context, uint32_t flags) : run(r), with(flags), around(context), at(from) {
            if (run.withinSyllable && run.b.at < run.b.in.size()) syllable = run.b.in[run.b.at].syllable;
        }
        enum Seen { No, Yes, Maybe };
        // Whether it is passed over: Maybe for one with no picture, which is matched if it is
        // what the rule asks for and passed if not.
        Seen passes(const Glyph& g) const {
            if (!run.seen(g, with)) return Yes;
            const bool nonJoiner = run.table == kGpos || (around && run.passNonJoiner), joiner = around || run.passJoiner;
            if (g.passedOver() && (nonJoiner || !g.nonJoiner()) && (joiner || !g.joiner()) && (run.table == kGpos || !g.hidden)) return Maybe;
            return No;
        }
        enum Step { Matched, NotMatched, Passed };
        Step step(const Glyph& g, uint32_t value) const {
            const Seen pass = passes(g);
            if (pass == Yes) return Passed;
            Seen fits = Maybe;
            if ((!around && (g.mask & run.mask) == 0) || (syllable != 0 && syllable != g.syllable)) fits = No;
            else if (match != nullptr) fits = match(run, g.glyph, base, value) ? Yes : No;
            if (fits == Yes || (fits == Maybe && pass == No)) return Matched;
            return pass == No ? NotMatched : Passed;
        }
        bool next(uint32_t value = 0) {
            const std::vector<Glyph>& in = run.b.in;
            while (at + 1 < in.size()) {
                const Step s = step(in[++at], value);
                if (s != Passed) return s == Matched;
            }
            return false;
        }
        bool previous(uint32_t value = 0) {
            const std::vector<Glyph>& past = run.b.past();
            while (at > 0) {
                const Step s = step(past[--at], value);
                if (s != Passed) return s == Matched;
            }
            return false;
        }
    };

    size_t u16(size_t at) const { return r.u16(at); }

    // -- Putting glyphs in place of others --

    // What a glyph is once it was put in place of another: `guess` for a font that does not say.
    void become(Glyph& g, int glyph, uint16_t guess, bool ligature, bool component) const {
        g.substituted = true;
        if (ligature) {
            g.ligated = true;
            g.multiplied = false;
        }
        if (component) g.multiplied = true;
        if (layout.hasClasses()) g.is = layout.propertiesOf(glyph);
        else if (guess != 0) g.is = guess;
        g.glyph = glyph;
    }
    void replace(int glyph) {
        become(b.now(), glyph, 0, false, false);
        b.next();
    }

    bool matchInput(size_t count, size_t values, Match match, size_t base, size_t& end, int* parts = nullptr) {
        if (count == 0 || count > kLongest) return false;
        std::vector<size_t>& found = places(deep);
        Walk walk(*this, b.at, false, flags);
        walk.match = match;
        walk.base = base;
        found.assign(1, b.at);
        const Glyph& first = b.now();
        const uint32_t firstLigature = first.ligature;
        const int firstPart = first.partOn();
        int total = first.parts();
        enum { NotLooked, MayPass, MayNot } itself = NotLooked;
        for (size_t k = 1; k < count; k++) {
            if (!walk.next(r.u16(values + 2 * (k - 1)))) return false;
            const Glyph& g = b.in[walk.at];
            found.push_back(walk.at);
            const int part = g.partOn();
            if (firstLigature != 0 && firstPart != 0) {
                // The first is on a part of a ligature: the rest must be on the same part, unless
                // the lookup passes over that ligature itself.
                if (firstLigature != g.ligature || firstPart != part) {
                    if (itself == NotLooked) {
                        itself = MayNot;
                        const std::vector<Glyph>& past = b.past();
                        for (size_t j = b.behind(); j > 0 && past[j - 1].ligature == firstLigature; j--) {
                            if (past[j - 1].partOn() != 0) continue;
                            if (walk.passes(past[j - 1]) == Walk::Yes) itself = MayPass;
                            break;
                        }
                    }
                    if (itself == MayNot) return false;
                }
            } else if (g.ligature != 0 && part != 0 && g.ligature != firstLigature) {
                return false;  // on a part of a ligature the first does not belong to
            }
            total += g.parts();
        }
        end = walk.at + 1;
        if (parts != nullptr) *parts = total;
        return true;
    }

    bool matchBehind(size_t count, size_t values, Match match, size_t base) const {
        Walk walk(*this, b.behind(), true, flags);
        walk.match = match;
        walk.base = base;
        for (size_t k = 0; k < count; k++)
            if (!walk.previous(r.u16(values + 2 * k))) return false;
        return true;
    }
    bool matchAhead(size_t count, size_t values, Match match, size_t base, size_t from) const {
        Walk walk(*this, from - 1, true, flags);
        walk.match = match;
        walk.base = base;
        for (size_t k = 0; k < count; k++)
            if (!walk.next(r.u16(values + 2 * k))) return false;
        return true;
    }

    bool ligate(size_t end, int glyph, int parts) {
        const std::vector<size_t>& found = places(deep);
        b.join(b.at, end);
        // Marks alone make a mark, which keeps what it is on; a base and marks make a base,
        // which marks after it are on as before; anything else is a ligature.
        bool base = (b.in[found[0]].is & Glyph::kBase) != 0, marks = (b.in[found[0]].is & Glyph::kMark) != 0;
        for (size_t k = 1; k < found.size(); k++)
            if ((b.in[found[k]].is & Glyph::kMark) == 0) base = marks = false;
        const bool whole = !base && !marks;
        const uint32_t id = whole ? ++b.lastLigature : 0;
        Glyph made = b.now();
        uint32_t lastId = made.ligature;
        int lastParts = made.parts(), partsSoFar = lastParts;
        if (whole) {
            made.ligature = id;
            made.whole = true;
            made.part = static_cast<uint8_t>(std::min(parts, 255));
            if (made.category == unicode::Category::Mn) made.category = unicode::Category::Lo;
        }
        become(made, glyph, whole ? Glyph::kLigature : 0, true, false);
        b.put(made);
        b.at++;
        const auto onPart = [&](Glyph& g) {
            int part = g.partOn();
            if (part == 0) part = lastParts;
            g.ligature = id;
            g.whole = false;
            g.part = static_cast<uint8_t>(std::min(partsSoFar - lastParts + std::min(part, lastParts), 255));
        };
        for (size_t k = 1; k < found.size(); k++) {
            while (b.at < found[k]) {
                if (whole) onPart(b.now());
                b.next();
            }
            lastId = b.now().ligature;
            lastParts = b.now().parts();
            partsSoFar += lastParts;
            b.at++;
        }
        if (!marks && lastId != 0) {
            for (size_t k = b.at; k < b.in.size() && b.in[k].ligature == lastId; k++) {
                if (b.in[k].partOn() == 0) break;
                onPart(b.in[k]);
            }
        }
        return true;
    }

    // Whether one more rule may be tried: a damaged font can claim 65535 of them at every place.
    bool mayTry() {
        if (--b.tries > 0) return true;
        b.budget = 0;
        return false;
    }

    bool substitute(int type, size_t sub) {
        const int format = r.u16(sub);
        const int glyph = b.now().glyph;
        if (type == 5) return context(sub);
        if (type == 6) return chain(sub);
        if (type < 1 || type > 8 || type == 7) return false;
        const int index = covered(r, sub + u16(sub + 2), glyph);
        if (index < 0) return false;
        const size_t k = static_cast<size_t>(index);
        if (type == 1) {
            if (format == 1) {
                replace((glyph + r.i16(sub + 4)) & 0xFFFF);
                return true;
            }
            if (format != 2 || k >= u16(sub + 4)) return false;
            replace(r.u16(sub + 6 + 2 * k));
            return true;
        }
        if (format != 1) return false;
        if (type == 8) {
            if (deep != 0) return false;
            const size_t behind = u16(sub + 4), aheadAt = sub + 6 + 2 * behind, ahead = u16(aheadAt), to = aheadAt + 2 + 2 * ahead;
            if (k >= u16(to)) return false;
            if (!matchBehind(behind, sub + 6, sameCoverage, sub) || !matchAhead(ahead, aheadAt + 2, sameCoverage, sub, b.at + 1)) return false;
            become(b.now(), r.u16(to + 2 + 2 * k), 0, false, false);
            return true;
        }
        if (k >= u16(sub + 4)) return false;
        const size_t set = sub + u16(sub + 6 + 2 * k);
        const size_t count = u16(set);
        if (type == 2) {
            if (count == 1) {
                replace(r.u16(set + 2));
            } else if (count == 0) {
                b.drop();
            } else {
                const Glyph was = b.now();
                for (size_t n = 0; n < count; n++) {
                    Glyph g = was;
                    // Its parts are numbered as a ligature's are, unless it is on one already.
                    if (was.ligature == 0) {
                        g.whole = false;
                        g.part = static_cast<uint8_t>(std::min<size_t>(n, 255));
                    }
                    become(g, r.u16(set + 2 + 2 * n), (was.is & Glyph::kLigature) != 0 ? Glyph::kBase : 0, false, true);
                    b.put(g);
                }
                b.at++;
                b.budget -= static_cast<int64_t>(count);
            }
            return true;
        }
        if (type == 3) {
            // Which of the others: the number the feature's bits hold, from 1.
            int shift = 0;
            while (((mask >> shift) & 1) == 0) shift++;
            const size_t which = (mask & b.now().mask) >> shift;
            if (which == 0 || which > count) return false;
            replace(r.u16(set + 2 * which));
            return true;
        }
        for (size_t n = 0; n < count && mayTry(); n++) {
            const size_t ligature = set + u16(set + 2 + 2 * n);
            const size_t length = u16(ligature + 2);
            if (length == 0) continue;
            if (length == 1) {
                replace(r.u16(ligature));
                return true;
            }
            size_t end = 0;
            int parts = 0;
            if (matchInput(length, ligature + 4, sameGlyph, 0, end, &parts)) return ligate(end, r.u16(ligature), parts);
        }
        return false;
    }

    // -- Rules by what is around --

    // The lookups a rule names, each run at its own place among what the rule matched.
    void follow(size_t end, size_t count, size_t records) {
        std::vector<size_t>& found = places(deep);
        const ptrdiff_t shift = static_cast<ptrdiff_t>(b.behind()) - static_cast<ptrdiff_t>(b.at);
        ptrdiff_t last = static_cast<ptrdiff_t>(end) + shift;
        for (size_t& p : found) p = static_cast<size_t>(static_cast<ptrdiff_t>(p) + shift);
        for (size_t k = 0; k < count && b.budget > 0; k++) {
            const size_t which = u16(records + 4 * k);
            if (which >= found.size()) continue;
            const ptrdiff_t before = static_cast<ptrdiff_t>(b.behind() + b.ahead());
            if (static_cast<ptrdiff_t>(found[which]) >= before) continue;
            b.moveTo(found[which]);
            if (!nested(r.u16(records + 4 * k + 2))) continue;
            ptrdiff_t grown = static_cast<ptrdiff_t>(b.behind() + b.ahead()) - before;
            if (grown == 0) continue;
            // The text got longer or shorter there: the places after it move.
            last += grown;
            if (last < static_cast<ptrdiff_t>(found[which])) {
                grown += static_cast<ptrdiff_t>(found[which]) - last;
                last = static_cast<ptrdiff_t>(found[which]);
            }
            size_t next = which + 1;
            if (grown > 0) {
                if (found.size() + static_cast<size_t>(grown) > kLongest) break;
                found.insert(found.begin() + static_cast<ptrdiff_t>(next), static_cast<size_t>(grown), 0);
                next += static_cast<size_t>(grown);
            } else {
                const size_t gone = std::min(static_cast<size_t>(-grown), found.size() - next);
                grown = -static_cast<ptrdiff_t>(gone);
                found.erase(found.begin() + static_cast<ptrdiff_t>(next), found.begin() + static_cast<ptrdiff_t>(next + gone));
            }
            for (size_t j = which + 1; j < next; j++) found[j] = found[j - 1] + 1;
            for (; next < found.size(); next++) found[next] = static_cast<size_t>(static_cast<ptrdiff_t>(found[next]) + grown);
        }
        b.moveTo(static_cast<size_t>(std::max<ptrdiff_t>(last, 0)));
    }

    bool nested(int lookup) {
        if (deep + 1 >= kDeepest || lookup >= layout.lookupCount(table) || b.at >= b.in.size() || --b.budget <= 0) return false;
        const uint32_t was = flags;
        deep++;
        const bool did = apply(lookup);
        deep--;
        flags = was;
        return did;
    }

    bool context(size_t sub) {
        const int format = r.u16(sub), glyph = b.now().glyph;
        size_t end = 0;
        if (format == 3) {
            const size_t count = u16(sub + 2);
            if (count == 0 || covered(r, sub + u16(sub + 6), glyph) < 0) return false;
            if (!matchInput(count, sub + 8, sameCoverage, sub, end)) return false;
            follow(end, u16(sub + 4), sub + 6 + 2 * count);
            return true;
        }
        const int index = covered(r, sub + u16(sub + 2), glyph);
        if (index < 0 || (format != 1 && format != 2)) return false;
        const size_t classes = sub + u16(sub + 4);
        const size_t which = format == 1 ? static_cast<size_t>(index) : static_cast<size_t>(classOf(r, classes, glyph));
        const size_t sets = format == 1 ? sub + 4 : sub + 6;
        if (which >= u16(sets) || u16(sets + 2 + 2 * which) == 0) return false;
        const size_t set = sub + u16(sets + 2 + 2 * which);
        for (size_t k = 0, n = u16(set); k < n && mayTry(); k++) {
            const size_t rule = set + u16(set + 2 + 2 * k), count = u16(rule);
            if (!matchInput(count, rule + 4, format == 1 ? sameGlyph : sameClass, classes, end)) continue;
            follow(end, u16(rule + 2), rule + 4 + 2 * (count - 1));
            return true;
        }
        return false;
    }

    bool chain(size_t sub) {
        const int format = r.u16(sub), glyph = b.now().glyph;
        size_t end = 0;
        if (format == 3) {
            const size_t behind = u16(sub + 2), inputAt = sub + 4 + 2 * behind, input = u16(inputAt);
            const size_t aheadAt = inputAt + 2 + 2 * input, ahead = u16(aheadAt), records = aheadAt + 2 + 2 * ahead;
            if (input == 0 || covered(r, sub + u16(inputAt + 2), glyph) < 0) return false;
            if (!matchInput(input, inputAt + 4, sameCoverage, sub, end)) return false;
            if (!matchAhead(ahead, aheadAt + 2, sameCoverage, sub, end) || !matchBehind(behind, sub + 4, sameCoverage, sub)) return false;
            follow(end, u16(records), records + 2);
            return true;
        }
        const int index = covered(r, sub + u16(sub + 2), glyph);
        if (index < 0 || (format != 1 && format != 2)) return false;
        const size_t behindClasses = sub + u16(sub + 4), inputClasses = sub + u16(sub + 6), aheadClasses = sub + u16(sub + 8);
        const size_t which = format == 1 ? static_cast<size_t>(index) : static_cast<size_t>(classOf(r, inputClasses, glyph));
        const size_t sets = format == 1 ? sub + 4 : sub + 10;
        if (which >= u16(sets) || u16(sets + 2 + 2 * which) == 0) return false;
        const size_t set = sub + u16(sets + 2 + 2 * which);
        const Match match = format == 1 ? sameGlyph : sameClass;
        for (size_t k = 0, n = u16(set); k < n && mayTry(); k++) {
            const size_t rule = set + u16(set + 2 + 2 * k), behind = u16(rule);
            const size_t inputAt = rule + 2 + 2 * behind, input = u16(inputAt);
            if (input == 0) continue;
            const size_t aheadAt = inputAt + 2 + 2 * (input - 1), ahead = u16(aheadAt), records = aheadAt + 2 + 2 * ahead;
            if (!matchInput(input, inputAt + 2, match, inputClasses, end)) continue;
            if (!matchAhead(ahead, aheadAt + 2, match, aheadClasses, end) || !matchBehind(behind, rule + 2, match, behindClasses)) continue;
            follow(end, u16(records), records + 2);
            return true;
        }
        return false;
    }

    // -- Placing glyphs --

    static size_t sizeOf(int format) { return 2 * static_cast<size_t>(bitsOf(static_cast<uint32_t>(format & 0xFF))); }

    // One record of how a glyph is moved: the fields `format` says, in order.
    void move(Glyph& g, int format, size_t base, size_t at) const {
        const auto field = [&](int bit) -> int {
            if ((format & bit) == 0) return 0;
            at += 2;
            return r.i16(at - 2);
        };
        g.xOffset += field(1);
        g.yOffset += field(2);
        g.xAdvance += field(4);
        field(8);  // for lines that run downwards
        const auto change = [&](int bit) -> int {
            if ((format & bit) == 0) return 0;
            at += 2;
            const size_t device = u16(at - 2);
            return device != 0 ? rounded(layout.delta(base + device, coords)) : 0;
        };
        g.xOffset += change(0x10);
        g.yOffset += change(0x20);
        g.xAdvance += change(0x40);
    }

    void anchor(size_t at, float& x, float& y) const {
        x = r.i16(at + 2);
        y = r.i16(at + 4);
        if (r.u16(at) == 3) {
            if (u16(at + 6) != 0) x += static_cast<float>(rounded(layout.delta(at + u16(at + 6), coords)));
            if (u16(at + 8) != 0) y += static_cast<float>(rounded(layout.delta(at + u16(at + 8), coords)));
        }
    }

    // A mark put where its anchor meets the one its class has on the glyph at `to`.
    bool attach(size_t marks, size_t mark, size_t anchors, size_t row, size_t classCount, size_t to) {
        if (mark >= u16(marks) || row >= u16(anchors)) return false;
        const size_t record = marks + 2 + 4 * mark, markClass = u16(record);
        if (markClass >= classCount) return false;
        const size_t offset = u16(anchors + 2 + 2 * (row * classCount + markClass));
        if (offset == 0) return false;
        float markX, markY, baseX, baseY;
        anchor(marks + u16(record + 2), markX, markY);
        anchor(anchors + offset, baseX, baseY);
        Glyph& g = b.now();
        g.xOffset = rounded(baseX - markX);
        g.yOffset = rounded(baseY - markY);
        g.attachment = Glyph::ToBase;
        g.attachedTo = static_cast<int>(to) - static_cast<int>(b.at);
        b.at++;
        return true;
    }

    // The first of the glyphs one was split into takes the marks, not those after it; but one
    // after a mark in such a row does again.
    static bool takesMarks(const std::vector<Glyph>& in, size_t at) {
        const Glyph& g = in[at];
        if (!g.multiplied || g.partOn() == 0 || at == 0) return true;
        const Glyph& before = in[at - 1];
        return (before.is & Glyph::kMark) != 0 || !before.multiplied || g.ligature != before.ligature || g.partOn() != before.partOn() + 1;
    }

    // The last glyph before this one that is no mark and takes marks; SIZE_MAX for none.
    size_t baseBefore(bool ligatures, size_t bases) {
        Walk walk(*this, b.at, false, Glyph::kMark);
        if (lastBaseUntil > b.at) {
            lastBaseUntil = 0;
            lastBase = SIZE_MAX;
        }
        for (size_t j = b.at; j > lastBaseUntil; j--) {
            if (walk.step(b.in[j - 1], 0) != Walk::Matched) continue;
            if (!ligatures && !takesMarks(b.in, j - 1) && covered(r, bases, b.in[j - 1].glyph) < 0) continue;
            lastBase = j - 1;
            break;
        }
        lastBaseUntil = b.at;
        return lastBase;
    }

    bool place(int type, size_t sub) {
        const int format = r.u16(sub);
        const int glyph = b.now().glyph;
        if (type == 7) return context(sub);
        if (type == 8) return chain(sub);
        const int index = covered(r, sub + u16(sub + 2), glyph);
        if (index < 0) return false;
        const size_t k = static_cast<size_t>(index);
        if (type == 1) {
            const int values = r.u16(sub + 4);
            if (format == 1) move(b.now(), values, sub, sub + 6);
            else if (format == 2 && k < u16(sub + 6)) move(b.now(), values, sub, sub + 8 + k * sizeOf(values));
            else return false;
            b.at++;
            return true;
        }
        if (type == 2) return pair(format, sub, k);
        if (format != 1) return false;
        if (type == 3) return cursive(sub, k);
        if (type == 4 || type == 5) {
            const size_t bases = sub + u16(sub + 4), to = baseBefore(type == 5, bases);
            if (to == SIZE_MAX) return false;
            const int on = covered(r, bases, b.in[to].glyph);
            if (on < 0) return false;
            const size_t classCount = u16(sub + 6), marks = sub + u16(sub + 8), array = sub + u16(sub + 10);
            if (type == 4) return attach(marks, k, array, static_cast<size_t>(on), classCount, to);
            if (static_cast<size_t>(on) >= u16(array)) return false;
            const size_t ligature = array + u16(array + 2 + 2 * static_cast<size_t>(on)), parts = u16(ligature);
            if (parts == 0) return false;
            // On the part it was on when the ligature was made, or else on the last.
            const Glyph& mark = b.now();
            size_t part = parts - 1;
            if (b.in[to].ligature != 0 && b.in[to].ligature == mark.ligature && mark.partOn() > 0)
                part = std::min(parts, static_cast<size_t>(mark.partOn())) - 1;
            return attach(marks, k, ligature, part, classCount, to);
        }
        if (type == 6) {
            Walk walk(*this, b.at, false, flags & ~static_cast<uint32_t>(kIgnoreAny));
            if (!walk.previous()) return false;
            const Glyph& below = b.in[walk.at];
            if ((below.is & Glyph::kMark) == 0) return false;
            const Glyph& mark = b.now();
            const int partA = mark.partOn(), partB = below.partOn();
            // Both on the same glyph, or the same part of one; or one of them a ligature itself.
            const bool together = mark.ligature == below.ligature ? mark.ligature == 0 || partA == partB
                                                                  : (mark.ligature != 0 && partA == 0) || (below.ligature != 0 && partB == 0);
            if (!together) return false;
            const int on = covered(r, sub + u16(sub + 4), below.glyph);
            if (on < 0) return false;
            return attach(sub + u16(sub + 8), k, sub + u16(sub + 10), static_cast<size_t>(on), u16(sub + 6), walk.at);
        }
        return false;
    }

    // Two glyphs next to each other, moved by a rule for the pair: kerning.
    bool pair(int format, size_t sub, size_t k) {
        Walk walk(*this, b.at, false, flags);
        if (!walk.next()) return false;
        const int first = r.u16(sub + 4), second = r.u16(sub + 6);
        Glyph& other = b.in[walk.at];
        size_t base = sub, at = 0;
        if (format == 1) {
            if (k >= u16(sub + 8)) return false;
            base = sub + u16(sub + 10 + 2 * k);
            const size_t record = 2 + sizeOf(first) + sizeOf(second);
            int low = 0, high = r.u16(base) - 1;
            while (low <= high && at == 0) {
                const int mid = (low + high) / 2;
                const size_t here = base + 2 + record * static_cast<size_t>(mid);
                if (r.u16(here) < other.glyph) low = mid + 1;
                else if (r.u16(here) > other.glyph) high = mid - 1;
                else at = here + 2;
            }
            if (at == 0) return false;
        } else if (format == 2) {
            const size_t secondClass = static_cast<size_t>(classOf(r, sub + u16(sub + 10), other.glyph));
            if (secondClass == 0) return false;
            const size_t firstClass = static_cast<size_t>(classOf(r, sub + u16(sub + 8), b.now().glyph));
            if (firstClass >= u16(sub + 12) || secondClass >= u16(sub + 14)) return false;
            at = sub + 16 + (firstClass * u16(sub + 14) + secondClass) * (sizeOf(first) + sizeOf(second));
        } else {
            return false;
        }
        move(b.now(), first, base, at);
        move(other, second, base, at + sizeOf(first));
        b.at = walk.at + (second != 0 ? 1 : 0);
        return true;
    }

    // Letters joined end to end: each starts where the one before it ends, up and down too.
    bool cursive(size_t sub, size_t k) {
        if (k >= u16(sub + 4) || u16(sub + 6 + 4 * k) == 0) return false;
        Walk walk(*this, b.at, false, flags);
        if (!walk.previous()) return false;
        const int before = covered(r, sub + u16(sub + 2), b.in[walk.at].glyph);
        if (before < 0 || static_cast<size_t>(before) >= u16(sub + 4) || u16(sub + 8 + 4 * static_cast<size_t>(before)) == 0) return false;
        const size_t i = walk.at, j = b.at;
        float exitX, exitY, entryX, entryY;
        anchor(sub + u16(sub + 8 + 4 * static_cast<size_t>(before)), exitX, exitY);
        anchor(sub + u16(sub + 6 + 4 * k), entryX, entryY);
        Glyph &first = b.in[i], &second = b.in[j];
        if (!b.rightToLeft) {
            first.xAdvance = rounded(exitX) + first.xOffset;
            const int d = rounded(entryX) + second.xOffset;
            second.xAdvance -= d;
            second.xOffset -= d;
        } else {
            const int d = rounded(exitX) + first.xOffset;
            first.xAdvance -= d;
            first.xOffset -= d;
            second.xAdvance = rounded(entryX) + second.xOffset;
        }
        size_t child = i, parent = j;
        int up = rounded(entryY - exitY);
        if ((flags & kRightToLeft) == 0) {
            std::swap(child, parent);
            up = -up;
        }
        // One that hung from another already: that chain is turned round, so that all of it now
        // hangs from this.
        turnRound(child, parent);
        b.in[child].attachment = Glyph::Cursive;
        b.in[child].attachedTo = static_cast<int>(parent) - static_cast<int>(child);
        b.in[child].yOffset = up;
        if (b.in[parent].attachedTo == -b.in[child].attachedTo) {
            b.in[parent].attachedTo = 0;
            b.in[parent].yOffset = 0;
        }
        b.at++;
        return true;
    }
    void turnRound(size_t i, size_t parent) {
        // Along the chain first, then back over it, each link given to the glyph it led to.
        std::vector<size_t> chain{i};
        while (b.in[chain.back()].attachedTo != 0 && b.in[chain.back()].attachment == Glyph::Cursive) {
            const size_t next = static_cast<size_t>(static_cast<ptrdiff_t>(chain.back()) + b.in[chain.back()].attachedTo);
            b.in[chain.back()].attachedTo = 0;
            if (next == parent || next >= b.in.size()) break;
            chain.push_back(next);
        }
        for (size_t k = chain.size(); k-- > 1;) {
            Glyph& to = b.in[chain[k]];
            to.yOffset = -b.in[chain[k - 1]].yOffset;
            to.attachedTo = static_cast<int>(chain[k - 1]) - static_cast<int>(chain[k]);
            to.attachment = Glyph::Cursive;
        }
    }

    // -- A lookup at the glyph now --

    size_t lookupAt(int lookup) const {
        const size_t list = layout.tables_[table].lookups;
        return list + u16(list + 2 + 2 * static_cast<size_t>(lookup));
    }
    uint32_t flagsOf(size_t at) const {
        const uint32_t plain = r.u16(at + 2);
        return (plain & kUseMarkSet) != 0 ? plain | static_cast<uint32_t>(r.u16(at + 6 + 2 * u16(at + 4))) << 16 : plain;
    }

    bool apply(int lookup) {
        const size_t at = lookupAt(lookup);
        const int type = r.u16(at);
        flags = flagsOf(at);
        for (size_t k = 0, count = u16(at + 4); k < count && mayTry(); k++) {
            size_t sub = at + u16(at + 6 + 2 * k);
            int kind = type;
            if (kind == (table == kGsub ? 7 : 9)) {
                kind = r.u16(sub + 2);
                sub += r.u32(sub + 4);
            }
            if (table == kGsub ? substitute(kind, sub) : place(kind, sub)) return true;
        }
        return false;
    }
};

void Layout::run(int table, const LookupUse& use, const Coords& coords, Buffer& buffer) const {
    const Digest& digest = tables_[table].digests[use.index];
    // Most lookups have nothing to say of most texts.
    const auto may = [&](const Glyph& g) { return digest.may(g.glyph) && (g.mask & use.mask) != 0; };
    if (buffer.budget <= 0 || std::none_of(buffer.in.begin(), buffer.in.end(), may)) return;

    Run run{*this, file_, coords, buffer, table, use.mask, use.passNonJoiner, use.passJoiner, use.withinSyllable};
    const size_t at = run.lookupAt(use.index);
    const uint32_t flags = run.flagsOf(at);
    int type = file_.u16(at);
    if (type == 7 && table == kGsub) type = file_.u16(at + file_.u16(at + 6) + 2);
    const auto starts = [&](const Glyph& g) { return may(g) && run.seen(g, flags); };

    if (table == kGsub && type == 8) {
        // From the end back, in place.
        for (size_t k = buffer.in.size(); k-- > 0;) {
            buffer.at = k;
            if (starts(buffer.in[k])) run.apply(use.index);
        }
        buffer.at = 0;
        return;
    }
    if (table == kGsub) buffer.start();
    else buffer.at = 0;
    while (buffer.at < buffer.in.size() && --buffer.budget > 0)
        if (!(starts(buffer.now()) && run.apply(use.index))) buffer.next();
    if (table == kGsub) buffer.finish();
    else buffer.at = 0;
}

bool Layout::wouldSubstitute(uint16_t lookup, const int* glyphs, size_t count, bool nothingAround) const {
    if (count == 0 || !tables_[kGsub].digests[lookup].may(glyphs[0])) return false;
    const Reader& r = file_;
    const size_t list = tables_[kGsub].lookups;
    const size_t at = list + r.u16(list + 2 + 2 * static_cast<size_t>(lookup));
    for (size_t k = 0, n = r.u16(at + 4); k < n; k++) {
        size_t sub = at + r.u16(at + 6 + 2 * k);
        int type = r.u16(at);
        if (type == 7) {
            type = r.u16(sub + 2);
            sub += r.u32(sub + 4);
        }
        const int format = r.u16(sub);
        const auto rest = [&](size_t values, auto matches) {
            for (size_t g = 1; g < count; g++)
                if (!matches(glyphs[g], r.u16(values + 2 * (g - 1)))) return false;
            return true;
        };
        const auto byGlyph = [](int g, int value) { return g == value; };
        const auto byCoverage = [&](int g, int value) { return covered(r, sub + static_cast<size_t>(value), g) >= 0; };
        if (type >= 1 && type <= 4) {
            const int index = covered(r, sub + r.u16(sub + 2), glyphs[0]);
            if (index < 0) continue;
            if (type != 4) {
                if (count == 1) return true;
                continue;
            }
            const size_t set = sub + r.u16(sub + 6 + 2 * static_cast<size_t>(index));
            for (size_t l = 0, sets = r.u16(set); l < sets; l++) {
                const size_t ligature = set + r.u16(set + 2 + 2 * l);
                if (r.u16(ligature + 2) == count && rest(ligature + 4, byGlyph)) return true;
            }
        } else if (type == 5 || type == 6) {
            const bool chained = type == 6;
            if (format == 3) {
                const size_t behind = chained ? r.u16(sub + 2) : 0;
                const size_t input = chained ? sub + 4 + 2 * behind : sub + 2, first = chained ? input + 2 : sub + 6;
                if (r.u16(input) != count || covered(r, sub + r.u16(first), glyphs[0]) < 0) continue;
                if (chained && nothingAround && (behind != 0 || r.u16(first + 2 * count) != 0)) continue;
                if (rest(first + 2, byCoverage)) return true;
                continue;
            }
            const int index = covered(r, sub + r.u16(sub + 2), glyphs[0]);
            if (index < 0 || (format != 1 && format != 2)) continue;
            const size_t classes = sub + r.u16(sub + (chained ? 6 : 4));
            const auto byClass = [&](int g, int value) { return classOf(r, classes, g) == value; };
            const size_t which = static_cast<size_t>(format == 1 ? index : classOf(r, classes, glyphs[0]));
            const size_t sets = sub + (format == 1 ? 4u : chained ? 10u : 6u);
            if (which >= r.u16(sets) || r.u16(sets + 2 + 2 * which) == 0) continue;
            const size_t set = sub + r.u16(sets + 2 + 2 * which);
            for (size_t l = 0, rules = r.u16(set); l < rules; l++) {
                const size_t rule = set + r.u16(set + 2 + 2 * l), behind = chained ? r.u16(rule) : 0;
                const size_t input = chained ? rule + 2 + 2 * behind : rule, values = chained ? input + 2 : input + 4;
                if (r.u16(input) != count) continue;
                if (chained && nothingAround && (behind != 0 || r.u16(values + 2 * (count - 1)) != 0)) continue;
                if (format == 1 ? rest(values, byGlyph) : rest(values, byClass)) return true;
            }
        }
    }
    return false;
}

void settleAttachments(Buffer& buffer) {
    std::vector<Glyph>& in = buffer.in;
    // Each after what it hangs from, however long the chain.
    std::vector<size_t> chain;
    for (size_t start = 0; start < in.size(); start++) {
        chain.clear();
        for (size_t i = start; in[i].attachedTo != 0 && chain.size() <= in.size();) {
            const ptrdiff_t to = static_cast<ptrdiff_t>(i) + in[i].attachedTo;
            chain.push_back(i);
            if (to < 0 || static_cast<size_t>(to) >= in.size()) break;
            i = static_cast<size_t>(to);
        }
        for (size_t k = chain.size(); k-- > 0;) {
            const size_t i = chain[k];
            Glyph& g = in[i];
            const ptrdiff_t to = static_cast<ptrdiff_t>(i) + g.attachedTo;
            if (g.attachedTo == 0 || to < 0 || static_cast<size_t>(to) >= in.size()) continue;
            g.attachedTo = 0;
            const size_t j = static_cast<size_t>(to);
            g.yOffset += in[j].yOffset;
            if (g.attachment != Glyph::ToBase) continue;
            g.xOffset += in[j].xOffset;
            if (j >= i) continue;
            if (!buffer.rightToLeft)
                for (size_t n = j; n < i; n++) g.xOffset -= in[n].xAdvance;
            else
                for (size_t n = j + 1; n <= i; n++) g.xOffset += in[n].xAdvance;
        }
    }
}

// ---- A plan ----

void Plan::choose(const Layout& layout, const std::vector<uint32_t>& tags) {
    for (int t = 0; t < 2; t++) language_[t] = layout.language(layout.script(t, tags, chosen[t], found[t]), 0);
}

void Plan::compile(const Layout& layout, const Coords& coords) {
    everywhere = kGlobalBit;
    // One entry for each feature: asked for twice, the first asking says how it sees joiners and
    // the earlier stage when it runs, and the last whether it is on.
    std::stable_sort(wanted.begin(), wanted.end(), [](const Wanted& a, const Wanted& b) { return a.tag < b.tag; });
    std::vector<Wanted> each;
    for (const Wanted& w : wanted) {
        if (each.empty() || each.back().tag != w.tag) {
            each.push_back(w);
            continue;
        }
        Wanted& e = each.back();
        if ((w.flags & kEverywhere) != 0) {
            e.flags |= kEverywhere;
            e.value = w.value;
        } else {
            e.flags &= ~static_cast<unsigned>(kEverywhere);
            e.value = std::max(e.value, w.value);
        }
        e.flags |= w.flags & kHasFallback;
        for (int t = 0; t < 2; t++) e.stage[t] = std::min(e.stage[t], w.stage[t]);
    }

    int required[2], requiredStage[2] = {0, 0}, bit = 0;
    for (int t = 0; t < 2; t++) required[t] = layout.requiredFeature(language_[t]);
    for (const Wanted& w : each) {
        int bits = 0;
        if (!((w.flags & kEverywhere) != 0 && w.value == 1))
            while ((w.value >> bits) != 0) bits++;
        if (w.value == 0 || bit + bits > 31) continue;
        Feature f{w.tag, kGlobalBit, kGlobalBit, false, {-1, -1}, {w.stage[0], w.stage[1]}, w.flags};
        bool has = false;
        for (int t = 0; t < 2; t++) {
            if (required[t] >= 0 && layout.featureTag(t, required[t]) == w.tag) requiredStage[t] = w.stage[t];
            f.index[t] = layout.feature(t, language_[t], w.tag);
            has = has || f.index[t] >= 0;
        }
        if (!has && (w.flags & kHasFallback) == 0) continue;
        f.fallback = !has;
        if (bits > 0) {
            f.mask = ((1u << bits) - 1) << bit;
            f.one = 1u << bit;
            if ((w.flags & kEverywhere) != 0) everywhere |= w.value << bit;
            bit += bits;
        }
        features.push_back(f);
    }

    pause();
    pauses[kGpos].emplace_back(stage[kGpos], nullptr);
    stage[kGpos]++;
    std::vector<uint16_t> of;
    for (int t = 0; t < 2; t++) {
        size_t begin = 0, next = 0;
        std::vector<LookupUse>& uses = lookups[t];
        for (int s = 0; s < stage[t]; s++) {
            const auto take = [&](int feature, uint32_t mask, unsigned flags) {
                of.clear();
                layout.lookupsOf(t, feature, coords, of);
                for (const uint16_t index : of) uses.push_back({index, mask, (flags & kSeesNonJoiner) == 0, (flags & kSeesJoiner) == 0, (flags & kWithinSyllable) != 0});
            };
            if (required[t] >= 0 && requiredStage[t] == s) take(required[t], kGlobalBit, 0);
            for (const Feature& f : features)
                if (f.stage[t] == s && f.index[t] >= 0) take(f.index[t], f.mask, f.flags);
            // By their numbers in the font, each once.
            std::stable_sort(uses.begin() + static_cast<ptrdiff_t>(begin), uses.end(), [](const LookupUse& a, const LookupUse& b) { return a.index < b.index; });
            size_t kept = begin;
            for (size_t k = begin; k < uses.size(); k++) {
                if (kept > begin && uses[kept - 1].index == uses[k].index) {
                    uses[kept - 1].mask |= uses[k].mask;
                    uses[kept - 1].passNonJoiner &= uses[k].passNonJoiner;
                    uses[kept - 1].passJoiner &= uses[k].passJoiner;
                } else {
                    uses[kept++] = uses[k];
                }
            }
            uses.resize(kept);
            begin = kept;
            while (next < pauses[t].size() && pauses[t][next].first == s) stages[t].push_back({kept, pauses[t][next++].second});
        }
    }
}

const Plan::Feature* Plan::feature(uint32_t wantedTag) const {
    const auto at = std::lower_bound(features.begin(), features.end(), wantedTag, [](const Feature& f, uint32_t t) { return f.tag < t; });
    return at != features.end() && at->tag == wantedTag ? &*at : nullptr;
}

uint32_t Plan::mask(uint32_t wantedTag) const {
    const Feature* f = feature(wantedTag);
    return f != nullptr ? f->one : 0;
}

bool Plan::wouldSubstitute(const Layout& layout, uint32_t wantedTag, const int* glyphs, size_t count, bool nothingAround) const {
    const Feature* f = feature(wantedTag);
    if (f == nullptr) return false;
    const size_t s = static_cast<size_t>(f->stage[kGsub]);
    if (s >= stages[kGsub].size()) return false;
    for (size_t k = s == 0 ? 0 : stages[kGsub][s - 1].end; k < stages[kGsub][s].end; k++)
        if (layout.wouldSubstitute(lookups[kGsub][k].index, glyphs, count, nothingAround)) return true;
    return false;
}

void Plan::run(int table, const Layout& layout, const Shaping& shaping, Buffer& buffer) const {
    size_t next = 0;
    for (const Stage& s : stages[table]) {
        for (; next < s.end; next++) layout.run(table, lookups[table][next], shaping.coords, buffer);
        if (s.pause != nullptr) s.pause(*this, shaping, buffer);
    }
}

}  // namespace ww::text
