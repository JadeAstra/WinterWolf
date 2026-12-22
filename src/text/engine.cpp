// A font at a size, measuring and drawing: see engine.h.

#include "engine.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <map>
#include <tuple>

#include "bitmaps.h"
#include "color.h"

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

namespace {

int roundHalfUp(float v) { return static_cast<int>(std::floor(v + 0.5f)); }

struct FontKey {
    const Face* face;
    const FontBook* book;
    int size64, scale64, weight;
    bool fakeBold, fakeItalic, hinting;
    bool operator<(const FontKey& o) const {
        return std::tie(face, book, size64, scale64, weight, fakeBold, fakeItalic, hinting) <
               std::tie(o.face, o.book, o.size64, o.scale64, o.weight, o.fakeBold, o.fakeItalic, o.hinting);
    }
};

std::mutex& cacheMutex() {
    static std::mutex m;
    return m;
}

std::map<FontKey, std::shared_ptr<Font>>& cache() {
    static auto* fonts = new std::map<FontKey, std::shared_ptr<Font>>();  // never torn down: threads may still draw at exit
    return *fonts;
}

}  // namespace

bool invisible(uint32_t cp) {
    if (cp < 0x20 || (cp >= 0x7F && cp < 0xA0)) return true;
    if (cp == 0xAD || cp == 0x34F || cp == 0x61C || cp == 0x180E || cp == 0xFEFF) return true;
    if (cp >= 0x200B && cp <= 0x200F) return true;   // zero-width space and joiners, direction marks
    if (cp >= 0x202A && cp <= 0x202E) return true;   // direction embeddings
    if (cp >= 0x2060 && cp <= 0x206F) return true;   // word joiner, invisible operators, isolates
    if (cp >= 0xFE00 && cp <= 0xFE0F) return true;   // variation selectors
    if (cp >= 0xE0000 && cp <= 0xE0FFF) return true; // tags and more variation selectors
    return false;
}

uint32_t nextCodepoint(std::string_view text, size_t& at) {
    const auto byte = [&](size_t i) { return static_cast<uint8_t>(text[i]); };
    const uint8_t first = byte(at++);
    if (first < 0x80) return first;
    int more = 0;
    uint32_t cp = 0, least = 0;
    if ((first & 0xE0) == 0xC0) {
        more = 1;
        cp = first & 0x1F;
        least = 0x80;
    } else if ((first & 0xF0) == 0xE0) {
        more = 2;
        cp = first & 0x0F;
        least = 0x800;
    } else if ((first & 0xF8) == 0xF0) {
        more = 3;
        cp = first & 0x07;
        least = 0x10000;
    } else {
        return 0xFFFD;
    }
    for (int i = 0; i < more; i++) {
        if (at >= text.size() || (byte(at) & 0xC0) != 0x80) return 0xFFFD;
        cp = (cp << 6) | (byte(at++) & 0x3F);
    }
    if (cp < least || cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) return 0xFFFD;
    return cp;
}

std::shared_ptr<Font> Font::get(const std::string& family, const FontRequest& request) {
    const Match match = FontBook::installed().match(family, request.weight, request.italic);
    if (!match) return nullptr;
    return of(match, request);
}

std::shared_ptr<Font> Font::of(const Match& match, const FontRequest& asked, std::shared_ptr<FontBook> book) {
    if (!match) return nullptr;
    FontRequest request = asked;
    request.size = std::clamp(request.size, 1.0f, 2048.0f);
    request.scale = std::clamp(request.scale, 0.25f, 16.0f);
    const int weight = match.face->variable() ? match.weight : match.face->weight();
    const FontKey key{match.face.get(), book.get(), roundHalfUp(request.size * 64), roundHalfUp(request.scale * 64), weight, match.fakeBold, match.fakeItalic, request.hinting};

    std::lock_guard<std::mutex> hold(cacheMutex());
    auto found = cache().find(key);
    if (found != cache().end()) return found->second;

    std::shared_ptr<Font> font(new Font());
    Font& f = *font;
    f.face_ = match.face;
    f.book_ = std::move(book);
    f.request_ = request;
    f.request_.weight = weight;
    f.fakeBold_ = match.fakeBold;
    f.fakeItalic_ = match.fakeItalic;
    f.ppem_ = request.size * request.scale;
    f.unit_ = f.ppem_ / static_cast<float>(f.face_->unitsPerEm());
    // A variable font is set to the weight asked for, and to the cut meant for this size if
    // it has several (an "optical size" axis, which is in points: three quarters of a pixel).
    if (f.face_->variable()) f.coords_ = f.face_->instance(static_cast<float>(match.weight), 100, request.size * 0.75f);
    f.boldExtra_ = f.fakeBold_ ? std::max(1, roundHalfUp(f.ppem_ / 24.0f)) : 0;

    f.ascent_ = roundHalfUp(f.face_->ascent(f.coords_) * f.unit_);
    f.descent_ = roundHalfUp(f.face_->descent(f.coords_) * f.unit_);
    f.lineGap_ = std::max(0, roundHalfUp(f.face_->lineGap(f.coords_) * f.unit_));

    // The hinting rule. The baseline is on a pixel edge already. The x-height and the
    // capital height are moved to the nearest whole pixel and what lies between is stretched
    // to fit, so the flat tops and bottoms of letters fall on pixel edges and stay sharp.
    // Nothing is moved sideways, and what hangs below the baseline is left as it is.
    f.xScaled_ = f.face_->xHeight(f.coords_) * f.unit_;
    f.capScaled_ = f.face_->capHeight(f.coords_) * f.unit_;
    f.xSnapped_ = std::max(1.0f, std::round(f.xScaled_));
    f.capSnapped_ = std::max(f.xSnapped_ + 1.0f, std::round(f.capScaled_));
    const bool fits = request.hinting && f.xScaled_ > 0 && f.capScaled_ > f.xScaled_;
    if (!fits) {
        f.xSnapped_ = f.xScaled_;
        f.capSnapped_ = f.capScaled_;
    }
    f.xHeight_ = roundHalfUp(f.xSnapped_);
    f.capHeight_ = roundHalfUp(f.capSnapped_);
    const int glyphs = std::max(0, f.face_->glyphCount());
    f.advances_ = std::make_unique<std::atomic<int>[]>(static_cast<size_t>(glyphs));
    for (int g = 0; g < glyphs; g++) f.advances_[static_cast<size_t>(g)].store(INT_MIN, std::memory_order_relaxed);
    f.pageCount_ = (glyphs + kPage - 1) / kPage;
    f.pages_ = std::make_unique<std::atomic<std::atomic<GlyphImage*>*>[]>(static_cast<size_t>(f.pageCount_));

    cache()[key] = font;
    return font;
}

Font::~Font() {
    for (KeptPlan* p = plans_.load(std::memory_order_acquire); p != nullptr;) {
        KeptPlan* next = p->next;
        delete p;
        p = next;
    }
    for (int p = 0; p < pageCount_; p++) {
        std::atomic<GlyphImage*>* page = pages_[static_cast<size_t>(p)].load(std::memory_order_acquire);
        if (page == nullptr) continue;
        for (int k = 0; k < kPage; k++) delete page[k].load(std::memory_order_acquire);
        delete[] page;
    }
}

int Font::advance(int glyph) {
    if (glyph < 0 || glyph >= face_->glyphCount()) return 0;
    std::atomic<int>& known = advances_[static_cast<size_t>(glyph)];
    int width = known.load(std::memory_order_relaxed);
    if (width == INT_MIN) {
        const float units = face_->advance(glyph, coords_);
        width = std::max(0, roundHalfUp(units * unit_));
        if (width > 0) width += boldExtra_;
        known.store(width, std::memory_order_relaxed);
    }
    return width;
}

Font* Font::fontFor(uint32_t codepoint, int& glyph) {
    glyph = face_->glyphIndex(codepoint);
    return glyph != 0 ? this : another(codepoint, false, glyph);
}

// A character this font lacks, or has only in black where a coloured one is wanted.
Font* Font::another(uint32_t codepoint, bool colored, int& glyph) {
    const uint64_t key = codepoint | (colored ? 1ull << 32 : 0);
    {
        std::lock_guard<std::mutex> hold(mutex_);
        auto known = others_.find(key);
        if (known != others_.end()) {
            glyph = known->second.glyph;
            return known->second.font != nullptr ? known->second.font.get() : this;
        }
    }
    // Looked for with this font's lock released: the font found may be asked for its own.
    Other other;
    FontBook& book = book_ != nullptr ? *book_ : FontBook::installed();
    const Match match = book.fallback(codepoint, request_.weight >= 600 || fakeBold_ ? 700 : request_.weight, face_->italic() || fakeItalic_, colored);
    if (match && match.face.get() != face_.get()) {
        other.font = of(match, request_, book_);
        other.glyph = other.font != nullptr ? other.font->face().glyphIndex(codepoint) : 0;
        if (other.glyph == 0) other.font = nullptr;
    }
    std::lock_guard<std::mutex> hold(mutex_);
    others_[key] = other;
    glyph = other.glyph;
    return other.font != nullptr ? other.font.get() : this;
}

int Font::charWidth(uint32_t codepoint) {
    if (invisible(codepoint)) return 0;
    int glyph = 0;
    Font* font = fontFor(codepoint, glyph);
    return font->advance(glyph);
}

// ---- Lines ----

Font* Font::fontForCluster(const std::u32string& text, size_t from, size_t to) {
    int glyph = 0;
    const uint32_t first = static_cast<uint32_t>(text[from]);
    if (to == from + 1) return invisible(first) ? this : fontFor(first, glyph);
    // Whether a font can draw all of it, the marks as well or as one character with the letter.
    const auto hasAll = [&](const Face& face) {
        uint32_t whole = first;
        bool missing = !invisible(first) && !face.has(first);
        for (size_t i = from + 1; i < to; i++) {
            const uint32_t c = static_cast<uint32_t>(text[i]);
            if (invisible(c)) continue;
            if (const uint32_t joined = unicode::canonicalJoined(whole, c); joined != 0 && face.has(joined)) {
                whole = joined;
                missing = false;
                continue;
            }
            if (!face.has(c)) missing = true;
        }
        return !missing;
    };
    // An emoji is wanted in colour where the text says so, or is of several emoji in one.
    bool colored = false;
    for (size_t i = from + 1; i < to; i++) {
        const uint32_t c = static_cast<uint32_t>(text[i]);
        if (c == 0xFE0F || (c >= 0x1F3FB && c <= 0x1F3FF)) colored = true;
        if (c == 0xFE0E) colored = false;
    }
    if (colored && !face_->hasColor()) {
        Font* font = another(first, true, glyph);
        if (font != this) return font;
    }
    if (hasAll(*face_)) return this;
    for (size_t i = from; i < to; i++) {
        const uint32_t c = static_cast<uint32_t>(text[i]);
        if (invisible(c)) continue;
        Font* font = fontFor(c, glyph);
        if (font != this && hasAll(*font->face_)) return font;
    }
    return fontFor(first, glyph);
}

const ShapePlan& Font::planFor(uint32_t script, bool rightToLeft) {
    KeptPlan* head = plans_.load(std::memory_order_acquire);
    for (KeptPlan* p = head; p != nullptr; p = p->next)
        if (p->script == script && p->rightToLeft == rightToLeft) return *p->plan;
    // Two threads may make the same one at once: both are good, and the first found is used.
    auto* made = new KeptPlan{script, rightToLeft, ShapePlan::make(Shaping{*face_, face_->layout(), coords_}, script, rightToLeft), head};
    while (!plans_.compare_exchange_weak(made->next, made, std::memory_order_acq_rel, std::memory_order_acquire)) {
    }
    return *made->plan;
}

std::shared_ptr<Line> Font::shapeLine(std::string_view utf8, const LineStyle& style) {
    auto line = std::make_shared<Line>();
    line->text = std::string(utf8);
    line->style = style;
    const Direction direction = style.direction;
    std::u32string& text = line->characters_;
    text.reserve(utf8.size());
    uint32_t highest = 0;
    bool steers = false;  // a control character
    for (size_t at = 0; at < utf8.size();) {
        const uint32_t c = nextCodepoint(utf8, at);
        steers = steers || c < 0x20 || (c >= 0x7F && c < 0xA0);
        highest = std::max(highest, c);
        text.push_back(static_cast<char32_t>(c));
    }
    const size_t count = text.size();
    if (count == 0) {
        line->level = direction == Direction::RightToLeft ? 1 : 0;
        return line;
    }

    // Which way each character runs. A line of letters that all run to the right needs no more.
    if (direction == Direction::RightToLeft || (highest >= 0x590 && needsBidi(text))) line->levels = bidiLevels(text, direction, line->level);
    const std::vector<uint8_t>& levels = line->levels;
    std::vector<bool> starts;
    if (highest >= 0x300 || steers) {
        starts = clusterStarts(text);
        line->plain = std::find(starts.begin(), starts.end(), false) == starts.end();
    }
    // A control character is not drawn: it is as a space of no width.
    if (steers)
        for (char32_t& c : text)
            if ((c < 0x20 && !(c == '\t' && style.tab > 0)) || (c >= 0x7F && c < 0xA0)) c = 0x200B;

    // Text drawn together: of one direction, one script and one font. Letters of no script of
    // their own (spaces, digits, signs) go with those before them, or after them at the start.
    struct Item {
        size_t from, to;
        uint32_t script;
        Font* font;
        uint8_t level;
        int room;  // what a tab or an object takes, 0 for text
    };
    std::vector<Item> items;
    uint32_t script = 0;
    size_t object = 0;  // how many objects came before
    for (size_t from = 0; from < count;) {
        size_t to = from + 1;
        if (!line->plain)
            while (to < count && !starts[to]) to++;
        uint32_t own = 0;
        for (size_t i = from; i < to && own == 0; i++) own = scriptOf(static_cast<uint32_t>(text[i]));
        const uint8_t level = levels.empty() ? 0 : levels[from];
        const int room = text[from] == '\t' ? style.tab : text[from] != 0xFFFC ? 0 : object < style.objects.size() ? style.objects[object] : style.object;
        if (!style.objects.empty()) object += static_cast<size_t>(std::count(text.begin() + static_cast<ptrdiff_t>(from), text.begin() + static_cast<ptrdiff_t>(to), char32_t{0xFFFC}));
        if (room > 0) {
            items.push_back({from, to, script, this, level, room});
            from = to;
            continue;
        }
        Font* font = fontForCluster(text, from, to);
        if (own != 0) {
            if (script == 0)
                for (Item& item : items) item.script = own;
            script = own;
        }
        if (!items.empty() && items.back().room == 0 && items.back().level == level && items.back().font == font && items.back().script == script) items.back().to = to;
        else items.push_back({from, to, script, font, level, 0});
        from = to;
    }
    // Those that differed only until the first script was known are one again.
    size_t kept = 0;
    for (size_t i = 1; i < items.size(); i++) {
        Item& last = items[kept];
        if (last.room == 0 && items[i].room == 0 && last.level == items[i].level && last.font == items[i].font && last.script == items[i].script) last.to = items[i].to;
        else items[++kept] = items[i];
    }
    items.resize(kept + 1);

    // In the order they are drawn (UAX #9, L2): from the highest level down, turned round.
    if (!levels.empty()) {
        uint8_t high = 0;
        for (const Item& item : items) high = std::max(high, item.level);
        for (uint8_t level = high; level > 0; level--)
            for (size_t from = 0; from < items.size();) {
                size_t to = from;
                while (to < items.size() && items[to].level >= level) to++;
                std::reverse(items.begin() + static_cast<ptrdiff_t>(from), items.begin() + static_cast<ptrdiff_t>(to));
                from = to + 1;
            }
    }

    int pen = 0;
    std::vector<ShapedGlyph> shaped;
    line->runs_.reserve(items.size());
    line->glyphs.reserve(count);
    for (const Item& item : items) {
        Font& font = *item.font;
        const bool rightToLeft = (item.level & 1) != 0;
        if (item.room > 0) {
            const auto first = static_cast<uint32_t>(item.from);
            line->runs_.push_back({first, static_cast<uint32_t>(item.to), line->glyphs.size(), line->glyphs.size() + 1, pen, pen + item.room, rightToLeft});
            line->glyphs.push_back({this, face_->glyphIndex(' '), pen, 0, item.room, first});
            pen += item.room;
            continue;
        }
        shaped.clear();
        shape(font.planFor(item.script, rightToLeft), Shaping{*font.face_, font.face_->layout(), font.coords_}, text, item.from, item.to, shaped);
        Line::Run run{static_cast<uint32_t>(item.from), static_cast<uint32_t>(item.to), line->glyphs.size(), 0, pen, 0, rightToLeft};
        // A mark is placed from where its letter is, not from the pen, which was rounded past it.
        int letterPen = pen;
        int since = 0;  // the font's units from there
        for (const ShapedGlyph& g : shaped) {
            PlacedGlyph placed;
            placed.font = &font;
            placed.glyph = g.glyph;
            placed.character = g.cluster;
            const bool mark = g.advance == 0 && since != 0;
            if (!mark) {
                letterPen = pen;
                since = 0;
            }
            placed.x = letterPen + roundHalfUp(static_cast<float>(since + g.x) * font.unit_);
            placed.up = g.y == 0 ? 0 : roundHalfUp(static_cast<float>(g.y) * font.unit_);
            if (g.advance != 0) {
                placed.advance = roundHalfUp(static_cast<float>(g.advance) * font.unit_);
                if (g.advance > 0) placed.advance += font.boldExtra_;
            }
            since += g.advance;
            pen += placed.advance;
            line->glyphs.push_back(placed);
        }
        run.lastGlyph = line->glyphs.size();
        run.right = pen;
        line->runs_.push_back(run);
    }
    line->width = pen;
    return line;
}

const std::vector<Place>& Line::places() const {
    std::call_once(placed_, [this] {
        const size_t count = characters_.size();
        std::vector<Place>& places = places_;
        places.assign(count + 1, Place());
        const std::vector<bool> starts = clusterStarts(characters_);
        std::vector<int> room(count, 0);
        for (const Run& run : runs_) {
            // What each group of glyphs takes, by the first of the characters it stands for.
            struct Group {
                uint32_t character;
                int left, right;
            };
            std::vector<Group> groups;
            int pen = run.left;
            for (size_t g = run.firstGlyph; g < run.lastGlyph; g++) {
                const PlacedGlyph& glyph = glyphs[g];
                if (groups.empty() || groups.back().character != glyph.character) groups.push_back({glyph.character, pen, pen});
                pen += glyph.advance;
                groups.back().right = pen;
            }
            if (run.rightToLeft) std::reverse(groups.begin(), groups.end());
            int reached = run.rightToLeft ? run.right : run.left;
            size_t next = 0;
            for (uint32_t i = run.from; i < run.to;) {
                if (next >= groups.size() || i < groups[next].character) {
                    places[i].start = places[i].end = reached;  // drawn by nothing
                    i++;
                    continue;
                }
                const Group& group = groups[next++];
                const uint32_t to = next < groups.size() ? groups[next].character : run.to;
                // Letters melted into one glyph share its room evenly.
                int parts = 0;
                for (uint32_t k = i; k < to; k++) parts += (k == i || starts[k]) && !invisible(static_cast<uint32_t>(characters_[k])) ? 1 : 0;
                if (parts == 0) parts = 1;
                const int width = group.right - group.left;
                int part = 0;
                const auto edge = [&](int p) { return run.rightToLeft ? group.right - width * p / parts : group.left + width * p / parts; };
                for (uint32_t k = i; k < to; k++) {
                    const bool begins = (k == i || starts[k]) && (k == i || !invisible(static_cast<uint32_t>(characters_[k]))) && part < parts;
                    places[k].start = edge(part);
                    if (begins) part++;
                    places[k].end = edge(part);
                    room[k] = std::abs(places[k].end - places[k].start);
                }
                reached = edge(parts);
                i = to;
            }
        }
        int along = 0;
        for (size_t i = 0; i < count; i++) {
            places[i].along = along;
            along += room[i];
        }
        Place& last = places[count];
        last.along = along;
        last.start = last.end = (level & 1) != 0 ? 0 : width;
    });
    return places_;
}

std::span<const PlacedGlyph> Line::among(uint32_t from, uint32_t to) const {
    if (from == 0 && to >= characters_.size()) return glyphs;
    if (!levels.empty()) return glyphs;
    // All to the right: in the order of their characters.
    const auto at = [&](uint32_t character) {
        return std::lower_bound(glyphs.begin(), glyphs.end(), character, [](const PlacedGlyph& g, uint32_t c) { return g.character < c; });
    };
    const auto first = at(from), last = to > from ? at(to) : first;
    return {first, last};
}

int Line::caret(size_t character) const {
    const std::vector<Place>& all = places();
    const size_t count = characters_.size();
    const auto levelOf = [&](size_t i) { return levels.empty() ? level : levels[i]; };
    const uint8_t before = character == 0 ? level : levelOf(character - 1), after = character >= count ? level : levelOf(character);
    const bool rightToLeft = (level & 1) != 0;
    if (after <= before) return character >= count ? (rightToLeft ? 0 : width) : all[character].start;
    return character == 0 ? (rightToLeft ? width : 0) : all[character - 1].end;
}

namespace {

// The lines a thread asked for last. When as many are kept as may be, the older half goes.
struct KeptLines {
    struct Key {
        const Font* font;
        LineStyle style;
        std::string_view text;
        bool operator==(const Key&) const = default;
    };
    struct Hash {
        size_t operator()(const Key& k) const {
            size_t objects = 0;
            for (int o : k.style.objects) objects = objects * 31 + static_cast<size_t>(o);
            return std::hash<std::string_view>()(k.text) ^ objects * 8191 ^ (reinterpret_cast<size_t>(k.font) >> 4) * 0x9E3779B97F4A7C15ull ^ static_cast<size_t>(k.style.direction) ^
                   static_cast<size_t>(k.style.tab) * 31 ^ static_cast<size_t>(k.style.object) * 1021;
        }
    };
    using Lines = std::unordered_map<Key, std::shared_ptr<const Line>, Hash>;
    static constexpr size_t kMost = 1024, kLongest = 4096;
    Lines young, old;
    // The last one too long to be among them, which is drawn and measured a part at a time.
    const Font* longFont = nullptr;
    std::shared_ptr<const Line> longLine;

    void keep(const Font* font, std::shared_ptr<const Line> line) {
        if (young.size() >= kMost) {
            old.swap(young);
            young.clear();
        }
        const std::string_view text = line->text;  // the key's text is the line's own
        const LineStyle style = line->style;
        young.emplace(Key{font, style, text}, std::move(line));
    }
    std::shared_ptr<const Line> find(const Font* font, const LineStyle& style, std::string_view text) {
        const Key key{font, style, text};
        if (const auto at = young.find(key); at != young.end()) return at->second;
        const auto at = old.find(key);
        if (at == old.end()) return nullptr;
        std::shared_ptr<const Line> line = at->second;
        old.erase(at);
        keep(font, line);
        return line;
    }
};

KeptLines& keptLines() {
    static thread_local KeptLines lines;
    return lines;
}

}  // namespace

std::shared_ptr<const Line> Font::line(std::string_view utf8, const LineStyle& style) {
    KeptLines& kept = keptLines();
    if (utf8.size() > KeptLines::kLongest) {
        if (kept.longFont != this || kept.longLine == nullptr || kept.longLine->style != style || kept.longLine->text != utf8) {
            kept.longLine = shapeLine(utf8, style);
            kept.longFont = this;
        }
        return kept.longLine;
    }
    if (auto known = kept.find(this, style, utf8)) return known;
    std::shared_ptr<const Line> made = shapeLine(utf8, style);
    kept.keep(this, made);
    return made;
}

const GlyphImage& Font::image(int glyph, uint32_t foreground) {
    const ColorTables* color = face_->color();
    const bool colored = color != nullptr && color->has(glyph);
    if (!colored && glyph >= 0 && glyph < face_->glyphCount()) {
        // Found without a lock; a page or a picture two threads make at once is kept once.
        std::atomic<std::atomic<GlyphImage*>*>& pageSlot = pages_[static_cast<size_t>(glyph / kPage)];
        std::atomic<GlyphImage*>* page = pageSlot.load(std::memory_order_acquire);
        if (page == nullptr) {
            auto* made = new std::atomic<GlyphImage*>[kPage]();
            if (pageSlot.compare_exchange_strong(page, made, std::memory_order_acq_rel, std::memory_order_acquire)) page = made;
            else delete[] made;
        }
        std::atomic<GlyphImage*>& slot = page[glyph % kPage];
        GlyphImage* known = slot.load(std::memory_order_acquire);
        if (known != nullptr) return *known;
        auto made = std::make_unique<GlyphImage>(render(glyph, foreground));
        if (slot.compare_exchange_strong(known, made.get(), std::memory_order_acq_rel, std::memory_order_acquire)) return *made.release();
        return *known;
    }
    const uint64_t key = static_cast<uint64_t>(static_cast<uint32_t>(glyph)) | (colored ? static_cast<uint64_t>(foreground) << 32 : 0);
    {
        std::lock_guard<std::mutex> hold(mutex_);
        auto known = images_.find(key);
        if (known != images_.end()) return *known->second;
    }
    auto made = std::make_unique<GlyphImage>(render(glyph, foreground));
    std::lock_guard<std::mutex> hold(mutex_);
    auto& slot = images_[key];
    if (slot == nullptr) slot = std::move(made);  // another thread may have made the same meanwhile
    return *slot;
}

bool Font::outline(int glyph, Path& out) const {
    out.clear();
    if (!face_->outline(glyph, coords_, out)) return false;
    const float slant = fakeItalic_ ? 0.2f : 0.0f;
    for (size_t i = 0; i + 1 < out.points.size(); i += 2) {
        const float y = out.points[i + 1] * unit_;
        out.points[i] = out.points[i] * unit_ + y * slant;
        out.points[i + 1] = y;
    }
    return !out.empty();
}

GlyphImage Font::render(int glyph, uint32_t foreground) const {
    if (const ColorTables* color = face_->color(); color != nullptr && color->has(glyph)) {
        GlyphImage image = color->render(*face_, glyph, coords_, unit_, foreground);
        if (!image.empty()) return image;
    }
    if (const BitmapGlyphs* pictures = face_->bitmaps(); pictures != nullptr) {
        GlyphImage image = pictures->render(glyph, ppem_);
        if (!image.empty()) return image;
    }
    Path path;
    if (!face_->outline(glyph, coords_, path)) return GlyphImage();

    const float xScaled = xScaled_, capScaled = capScaled_, xSnapped = xSnapped_, capSnapped = capSnapped_;
    const bool fit = xSnapped != xScaled || capSnapped != capScaled;
    const float slant = fakeItalic_ ? 0.2f : 0.0f;
    for (size_t i = 0; i + 1 < path.points.size(); i += 2) {
        float y = path.points[i + 1] * unit_;
        if (fit && y > 0) {
            if (y <= xScaled) y = y * xSnapped / xScaled;
            else if (y <= capScaled) y = xSnapped + (y - xScaled) * (capSnapped - xSnapped) / (capScaled - xScaled);
            else y = capSnapped + (y - capScaled);
        }
        path.points[i] = path.points[i] * unit_ + y * slant;
        path.points[i + 1] = y;
    }
    GlyphImage image = rasterize(path);
    if (boldExtra_ > 0 && !image.empty()) {
        // A bold the family does not have: every stroke made thicker to the right.
        GlyphImage wide = image;
        wide.width = image.width + boldExtra_;
        wide.pixels.assign(static_cast<size_t>(wide.width) * static_cast<size_t>(wide.height), 0);
        for (int row = 0; row < image.height; row++) {
            const uint8_t* from = &image.pixels[static_cast<size_t>(row) * static_cast<size_t>(image.width)];
            uint8_t* to = &wide.pixels[static_cast<size_t>(row) * static_cast<size_t>(wide.width)];
            for (int col = 0; col < image.width; col++)
                for (int k = 0; k <= boldExtra_; k++) to[col + k] = std::max(to[col + k], from[col]);
        }
        return wide;
    }
    return image;
}

void drawGlyph(uint8_t* rgba, int width, int height, const GlyphImage& image, int x, int baseline, uint32_t color) {
    if (image.empty()) return;
    const int left = x + image.left, top = baseline - image.top;
    const int fromCol = std::max(0, -left), toCol = std::min(image.width, width - left);
    const int fromRow = std::max(0, -top), toRow = std::min(image.height, height - top);
    if (fromCol >= toCol || fromRow >= toRow) return;
    const uint32_t red = (color >> 24) & 0xFF, green = (color >> 16) & 0xFF, blue = (color >> 8) & 0xFF, alpha = color & 0xFF;

    for (int row = fromRow; row < toRow; row++) {
        uint8_t* d = rgba + (static_cast<size_t>(top + row) * static_cast<size_t>(width) + static_cast<size_t>(left + fromCol)) * 4;
        for (int col = fromCol; col < toCol; col++, d += 4) {
            // The glyph's colour here, multiplied by its alpha, and that alpha: of 255.
            uint32_t sr, sg, sb, sa;
            if (image.color) {
                const uint8_t* s = &image.pixels[(static_cast<size_t>(row) * static_cast<size_t>(image.width) + static_cast<size_t>(col)) * 4];
                if (s[3] == 0) continue;
                sr = s[0] * alpha / 255;
                sg = s[1] * alpha / 255;
                sb = s[2] * alpha / 255;
                sa = s[3] * alpha / 255;
            } else {
                const uint32_t coverage = image.pixels[static_cast<size_t>(row) * static_cast<size_t>(image.width) + static_cast<size_t>(col)];
                if (coverage == 0) continue;
                sa = (coverage * alpha + 127) / 255;
                if (sa != 0 && (sa == 255 || d[3] == 0)) {
                    // Nothing shows through, or there is nothing underneath: the colour itself.
                    d[0] = static_cast<uint8_t>(red);
                    d[1] = static_cast<uint8_t>(green);
                    d[2] = static_cast<uint8_t>(blue);
                    d[3] = static_cast<uint8_t>(sa);
                    continue;
                }
                sr = (red * sa + 127) / 255;
                sg = (green * sa + 127) / 255;
                sb = (blue * sa + 127) / 255;
            }
            if (sa == 0) continue;
            const uint32_t da = d[3];
            if (sa == 255 || da == 0) {
                // Nothing shows through, or there is nothing underneath.
                d[0] = static_cast<uint8_t>(sa == 255 ? sr : sr * 255 / sa);
                d[1] = static_cast<uint8_t>(sa == 255 ? sg : sg * 255 / sa);
                d[2] = static_cast<uint8_t>(sa == 255 ? sb : sb * 255 / sa);
                d[3] = static_cast<uint8_t>(sa);
                continue;
            }
            // Source over, on colours not multiplied by their alpha.
            const uint32_t under = da * (255 - sa);                 // of 255 * 255
            const uint32_t outA = sa * 255 + under;                 // of 255 * 255
            d[0] = static_cast<uint8_t>(std::min<uint32_t>(255, (sr * 255 * 255 + d[0] * under + outA / 2) / outA));
            d[1] = static_cast<uint8_t>(std::min<uint32_t>(255, (sg * 255 * 255 + d[1] * under + outA / 2) / outA));
            d[2] = static_cast<uint8_t>(std::min<uint32_t>(255, (sb * 255 * 255 + d[2] * under + outA / 2) / outA));
            d[3] = static_cast<uint8_t>((outA + 127) / 255);
        }
    }
}

int drawText(uint8_t* rgba, int width, int height, Font& font, std::string_view utf8, int x, int baseline, uint32_t color) {
    const std::shared_ptr<const Line> line = font.line(utf8);
    for (const PlacedGlyph& g : line->glyphs) {
        if (x + g.x > width + 4096 || x + g.x + g.advance < -4096) continue;  // far outside
        drawGlyph(rgba, width, height, g.font->image(g.glyph, color), x + g.x, baseline - g.up, color);
    }
    return line->width;
}

}  // namespace ww::text
