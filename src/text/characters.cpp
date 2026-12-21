// What is known of each character, clusters and direction: see characters.h.

#include "characters.h"

#include <algorithm>
#include <iterator>

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

const CharacterKind& kindOf(uint32_t c) {
    static_assert(sizeof(CharacterKind) == sizeof(CharacterKindRow));
    if (c > 0x10FFFF) c = 0xFFFD;
    // The last run that starts at or before the character: every kind's place is below 2048.
    const uint32_t* run = std::upper_bound(std::begin(kCharacterRuns), std::end(kCharacterRuns), c * 2048 + 2047) - 1;
    return reinterpret_cast<const CharacterKind&>(kCharacterKinds[*run % 2048]);
}

uint32_t scriptOf(uint32_t c) {
    const char(&name)[5] = kScriptTags[kindOf(c).script];
    const uint32_t s = tag(name);
    return s == tag("Zzzz") || s == tag("Zyyy") || s == tag("Zinh") ? 0 : s;
}

uint32_t mirrored(uint32_t c) {
    const MirrorPair* found = std::lower_bound(std::begin(kMirrored), std::end(kMirrored), c, [](const MirrorPair& p, uint32_t x) { return p.from < x; });
    return found != std::end(kMirrored) && found->from == c ? found->to : c;
}

int bracketOf(uint32_t c, uint32_t& other) {
    const Bracket* found = std::lower_bound(std::begin(kBrackets), std::end(kBrackets), c, [](const Bracket& p, uint32_t x) { return p.from < x; });
    if (found == std::end(kBrackets) || found->from != c) return 0;
    other = found->to;
    return found->opens ? 1 : 2;
}

bool defaultIgnorable(uint32_t c) {
    if (c < 0xAD) return false;
    if (c == 0xAD || c == 0x34F || c == 0x61C || c == 0x17B4 || c == 0x17B5 || c == 0xFEFF) return true;
    if (c < 0x180B) return false;
    return c <= 0x180F || (c >= 0x200B && c <= 0x200F) || (c >= 0x202A && c <= 0x202E) || (c >= 0x2060 && c <= 0x206F) || (c >= 0xFE00 && c <= 0xFE0F) ||
           (c >= 0xFFF0 && c <= 0xFFF8) || (c >= 0x1D173 && c <= 0x1D17A) || (c >= 0xE0000 && c <= 0xE0FFF);
}

std::vector<bool> clusterStarts(const std::u32string& text) {
    std::vector<bool> starts(text.size(), true);
    // What came before the place looked at: whether an emoji and what extends it (and a joiner
    // after that), how many flag halves in a row, and a consonant with its marks and whether one
    // of them links it to the next.
    enum { None, Pictures, Joined } emoji = None;
    int flags = 0;
    enum { NoConsonant, Consonant, Linked } conjunct = NoConsonant;
    Break before = Break::Control;
    for (size_t i = 0; i < text.size(); i++) {
        const CharacterKind& k = kindOf(static_cast<uint32_t>(text[i]));
        const Break b = k.cluster;
        const auto control = [](Break x) { return x == Break::Control || x == Break::CR || x == Break::LF; };
        if (i > 0) {
            bool joined = false;
            if (before == Break::CR && b == Break::LF) joined = true;
            else if (control(before) || control(b)) joined = false;
            else if (before == Break::L && (b == Break::L || b == Break::V || b == Break::LV || b == Break::LVT)) joined = true;
            else if ((before == Break::LV || before == Break::V) && (b == Break::V || b == Break::T)) joined = true;
            else if ((before == Break::LVT || before == Break::T) && b == Break::T) joined = true;
            else if (b == Break::Extend || b == Break::ZWJ || b == Break::SpacingMark || before == Break::Prepend) joined = true;
            else if (conjunct == Linked && k.conjunct == Conjunct::Consonant) joined = true;
            else if (emoji == Joined && k.more != More::None) joined = true;
            else if (before == Break::RegionalIndicator && b == Break::RegionalIndicator && flags % 2 == 1) joined = true;
            starts[i] = !joined;
        }
        flags = b == Break::RegionalIndicator ? flags + 1 : 0;
        if (k.more != More::None && b != Break::RegionalIndicator) emoji = Pictures;
        else if (emoji == Pictures && b == Break::ZWJ) emoji = Joined;
        else if (!(emoji == Pictures && b == Break::Extend)) emoji = None;
        if (k.conjunct == Conjunct::Consonant) conjunct = Consonant;
        else if (conjunct != NoConsonant && k.conjunct == Conjunct::Linker) conjunct = Linked;
        else if (!(conjunct != NoConsonant && k.conjunct == Conjunct::Extend)) conjunct = NoConsonant;
        before = b;
    }
    return starts;
}

// ---- Direction ----

namespace {

constexpr int kDeepest = 125;

bool isolateStart(Bidi b) { return b == Bidi::LRI || b == Bidi::RLI || b == Bidi::FSI; }
bool removed(Bidi b) { return b == Bidi::LRE || b == Bidi::RLE || b == Bidi::LRO || b == Bidi::RLO || b == Bidi::PDF || b == Bidi::BN; }
bool neutral(Bidi b) { return b == Bidi::B || b == Bidi::S || b == Bidi::WS || b == Bidi::ON || isolateStart(b) || b == Bidi::PDI; }

// One paragraph: P2 to L1 of UAX #9, on the characters from `from` to `to`.
struct Paragraph {
    const std::u32string& text;
    const size_t from, to;
    std::vector<Bidi>& kinds;       // as they are found, and as the rules change them
    std::vector<uint8_t>& levels;
    std::vector<size_t> partner;    // an isolate's start and its end, each the other's; `to` for none

    // The first letter with a direction, isolates passed over: 0, 1, or 2 for none.
    int firstStrong(size_t at, size_t end) const {
        for (; at < end; at++) {
            const Bidi b = kinds[at];
            if (b == Bidi::L) return 0;
            if (b == Bidi::R || b == Bidi::AL) return 1;
            if (isolateStart(b)) {
                at = partner[at - from];
                if (at >= end) return 2;
            }
        }
        return 2;
    }

    void matchIsolates() {
        partner.assign(to - from, to);
        std::vector<size_t> open;
        for (size_t i = from; i < to; i++) {
            if (isolateStart(kinds[i])) open.push_back(i);
            else if (kinds[i] == Bidi::PDI && !open.empty()) {
                partner[open.back() - from] = i;
                partner[i - from] = open.back();
                open.pop_back();
            }
        }
    }

    // X1 to X8: the level each embedding, override and isolate gives what is in it.
    void explicitLevels(uint8_t base) {
        struct Status {
            uint8_t level;
            Bidi override;  // ON for none
            bool isolate;
        };
        std::vector<Status> stack{{base, Bidi::ON, false}};
        int isolatesOver = 0, embeddingsOver = 0, isolates = 0;
        const auto nextOdd = [&] { return (stack.back().level + 1) | 1; };
        const auto nextEven = [&] { return (stack.back().level + 2) & ~1; };
        for (size_t i = from; i < to; i++) {
            const Bidi b = kinds[i];
            const auto overridden = [&] {
                if (stack.back().override != Bidi::ON) kinds[i] = stack.back().override;
            };
            switch (b) {
                case Bidi::RLE: case Bidi::LRE: case Bidi::RLO: case Bidi::LRO: {
                    levels[i] = stack.back().level;
                    const int next = b == Bidi::RLE || b == Bidi::RLO ? nextOdd() : nextEven();
                    if (next <= kDeepest && isolatesOver == 0 && embeddingsOver == 0)
                        stack.push_back({static_cast<uint8_t>(next), b == Bidi::RLO ? Bidi::R : b == Bidi::LRO ? Bidi::L : Bidi::ON, false});
                    else if (isolatesOver == 0) embeddingsOver++;
                    break;
                }
                case Bidi::RLI: case Bidi::LRI: case Bidi::FSI: {
                    levels[i] = stack.back().level;
                    bool right = b == Bidi::RLI;
                    if (b == Bidi::FSI) right = firstStrong(i + 1, partner[i - from]) == 1;
                    overridden();
                    const int next = right ? nextOdd() : nextEven();
                    if (next <= kDeepest && isolatesOver == 0 && embeddingsOver == 0) {
                        isolates++;
                        stack.push_back({static_cast<uint8_t>(next), Bidi::ON, true});
                    } else {
                        isolatesOver++;
                    }
                    break;
                }
                case Bidi::PDI:
                    if (isolatesOver > 0) {
                        isolatesOver--;
                    } else if (isolates > 0) {
                        embeddingsOver = 0;
                        while (!stack.back().isolate) stack.pop_back();
                        stack.pop_back();
                        isolates--;
                    }
                    levels[i] = stack.back().level;
                    overridden();
                    break;
                case Bidi::PDF:
                    levels[i] = stack.back().level;
                    if (isolatesOver > 0) break;
                    if (embeddingsOver > 0) embeddingsOver--;
                    else if (!stack.back().isolate && stack.size() >= 2) stack.pop_back();
                    break;
                case Bidi::B: levels[i] = base; break;
                case Bidi::BN: levels[i] = stack.back().level; break;
                default:
                    levels[i] = stack.back().level;
                    overridden();
            }
        }
    }

    // W1 to N2 and I1 to I2 for one isolating run sequence: `at`, the characters of it.
    void resolve(const std::vector<size_t>& at, Bidi before, Bidi after, uint8_t level) {
        const size_t n = at.size();
        const auto kind = [&](size_t k) -> Bidi& { return kinds[at[k]]; };
        // W1: a mark is as what it is on.
        Bidi last = before;
        for (size_t k = 0; k < n; k++) {
            if (kind(k) == Bidi::NSM) kind(k) = isolateStart(last) || last == Bidi::PDI ? Bidi::ON : last;
            last = kind(k);
        }
        // W2, W3, W7 are by the last strong letter; W4 to W6 by what is on each side.
        Bidi strong = before;
        for (size_t k = 0; k < n; k++) {
            if (kind(k) == Bidi::R || kind(k) == Bidi::L || kind(k) == Bidi::AL) strong = kind(k);
            else if (kind(k) == Bidi::EN && strong == Bidi::AL) kind(k) = Bidi::AN;
        }
        for (size_t k = 0; k < n; k++)
            if (kind(k) == Bidi::AL) kind(k) = Bidi::R;
        for (size_t k = 1; k + 1 < n; k++) {
            const Bidi was = kind(k - 1), next = kind(k + 1);
            if (kind(k) == Bidi::ES && was == Bidi::EN && next == Bidi::EN) kind(k) = Bidi::EN;
            else if (kind(k) == Bidi::CS && was == next && (was == Bidi::EN || was == Bidi::AN)) kind(k) = was;
        }
        for (size_t k = 0; k < n;) {
            if (kind(k) != Bidi::ET) {
                k++;
                continue;
            }
            size_t end = k;
            while (end < n && kind(end) == Bidi::ET) end++;
            const bool number = (k > 0 && kind(k - 1) == Bidi::EN) || (end < n && kind(end) == Bidi::EN);
            for (; k < end; k++) kind(k) = number ? Bidi::EN : Bidi::ON;
        }
        strong = before;
        for (size_t k = 0; k < n; k++) {
            Bidi& b = kind(k);
            if (b == Bidi::ES || b == Bidi::CS) b = Bidi::ON;
            if (b == Bidi::R || b == Bidi::L) strong = b;
            else if (b == Bidi::EN && strong == Bidi::L) b = Bidi::L;
        }
        brackets(at, before, level);
        // N1, N2: neutral characters go as what is on both sides, or as the level does.
        const auto side = [](Bidi b) { return b == Bidi::EN || b == Bidi::AN ? Bidi::R : b; };
        const Bidi own = level % 2 == 1 ? Bidi::R : Bidi::L;
        for (size_t k = 0; k < n;) {
            if (!neutral(kind(k))) {
                k++;
                continue;
            }
            size_t end = k;
            while (end < n && neutral(kind(end))) end++;
            const Bidi left = k > 0 ? side(kind(k - 1)) : before, right = end < n ? side(kind(end)) : after;
            for (; k < end; k++) kind(k) = left == right ? left : own;
        }
        for (size_t k = 0; k < n; k++) {
            const Bidi b = kind(k);
            if (level % 2 == 0) levels[at[k]] = static_cast<uint8_t>(level + (b == Bidi::R ? 1 : b == Bidi::AN || b == Bidi::EN ? 2 : 0));
            else levels[at[k]] = static_cast<uint8_t>(level + (b == Bidi::L || b == Bidi::EN || b == Bidi::AN ? 1 : 0));
        }
    }

    // N0: a pair of brackets goes one way, by what is between them.
    void brackets(const std::vector<size_t>& at, Bidi before, uint8_t level) {
        struct Open {
            uint32_t closes;
            size_t k;
        };
        std::vector<Open> open;
        std::vector<std::pair<size_t, size_t>> pairs;
        // The angle brackets have two sets of numbers for the same signs.
        const auto same = [](uint32_t c) { return c == 0x2329 ? 0x3008u : c == 0x232A ? 0x3009u : c; };
        for (size_t k = 0; k < at.size(); k++) {
            if (kinds[at[k]] != Bidi::ON) continue;
            const uint32_t c = static_cast<uint32_t>(text[at[k]]);
            uint32_t other = 0;
            const int side = bracketOf(c, other);
            if (side == 1) {
                if (open.size() == 63) {
                    pairs.clear();
                    break;
                }
                open.push_back({same(other), k});
            } else if (side == 2) {
                for (size_t o = open.size(); o-- > 0;) {
                    if (open[o].closes != same(c)) continue;
                    pairs.emplace_back(open[o].k, k);
                    open.resize(o);
                    break;
                }
            }
        }
        std::sort(pairs.begin(), pairs.end());
        const Bidi own = level % 2 == 1 ? Bidi::R : Bidi::L;
        const auto strongOf = [&](size_t k) {
            const Bidi b = kinds[at[k]];
            return b == Bidi::EN || b == Bidi::AN || b == Bidi::R ? Bidi::R : b == Bidi::L ? Bidi::L : Bidi::ON;
        };
        for (const auto& [first, second] : pairs) {
            bool ownInside = false, otherInside = false;
            for (size_t k = first + 1; k < second; k++) {
                const Bidi b = strongOf(k);
                if (b == own) ownInside = true;
                else if (b != Bidi::ON) otherInside = true;
            }
            Bidi goes = Bidi::ON;
            if (ownInside) {
                goes = own;
            } else if (otherInside) {
                Bidi context = before;
                for (size_t k = first; k-- > 0;) {
                    const Bidi b = strongOf(k);
                    if (b == Bidi::ON) continue;
                    context = b;
                    break;
                }
                goes = context != own ? context : own;
            }
            if (goes == Bidi::ON) continue;
            for (const size_t bracket : {first, second}) {
                kinds[at[bracket]] = goes;
                // The marks on a bracket go with it.
                for (size_t k = bracket + 1; k < at.size() && kindOf(static_cast<uint32_t>(text[at[k]])).bidi == Bidi::NSM; k++) kinds[at[k]] = goes;
            }
        }
    }

    uint8_t run(Direction direction) {
        matchIsolates();
        uint8_t base = direction == Direction::RightToLeft ? 1 : 0;
        if (direction == Direction::ByText) base = firstStrong(from, to) == 1 ? 1 : 0;
        const std::vector<Bidi> original(kinds.begin() + static_cast<ptrdiff_t>(from), kinds.begin() + static_cast<ptrdiff_t>(to));
        explicitLevels(base);

        // X9, X10: the level runs, those an isolate parts joined again into one sequence.
        std::vector<std::vector<size_t>> runs;
        std::vector<size_t> runOf(to - from, 0);
        for (size_t i = from; i < to; i++) {
            if (removed(original[i - from])) continue;
            if (runs.empty() || levels[runs.back().back()] != levels[i]) runs.emplace_back();
            runs.back().push_back(i);
            runOf[i - from] = runs.size() - 1;
        }
        const std::vector<uint8_t> explicitOnes(levels);
        const auto directionAt = [](int level) { return level % 2 == 1 ? Bidi::R : Bidi::L; };
        for (size_t r = 0; r < runs.size(); r++) {
            const size_t first = runs[r].front();
            if (original[first - from] == Bidi::PDI && partner[first - from] != to) continue;  // goes on from the isolate's start
            std::vector<size_t> sequence;
            for (size_t next = r;;) {
                sequence.insert(sequence.end(), runs[next].begin(), runs[next].end());
                const size_t end = sequence.back();
                if (!isolateStart(original[end - from]) || partner[end - from] == to) break;
                next = runOf[partner[end - from] - from];
            }
            const uint8_t level = explicitOnes[first];
            int before = base, after = base;
            for (size_t i = first; i-- > from;) {
                if (removed(original[i - from])) continue;
                before = explicitOnes[i];
                break;
            }
            const size_t end = sequence.back();
            if (!isolateStart(original[end - from])) {
                for (size_t i = end + 1; i < to; i++) {
                    if (removed(original[i - from])) continue;
                    after = explicitOnes[i];
                    break;
                }
            }
            resolve(sequence, directionAt(std::max<int>(before, level)), directionAt(std::max<int>(after, level)), level);
        }
        // L1: what ends the paragraph, a tab, and the spaces before either, go as the paragraph.
        bool ending = true;
        std::vector<bool> settled(to - from, false);
        for (size_t i = to; i-- > from;) {
            const Bidi b = original[i - from];
            if (b == Bidi::B || b == Bidi::S) ending = true;
            else if (!removed(b) && b != Bidi::WS && !isolateStart(b) && b != Bidi::PDI) ending = false;
            if (ending) {
                levels[i] = base;
                settled[i - from] = true;
            }
        }
        // What the rules pass over is given the level of what comes before it, so that it parts nothing.
        for (size_t i = from; i < to; i++)
            if (removed(original[i - from]) && !settled[i - from]) levels[i] = i > from ? levels[i - 1] : base;
        return base;
    }
};

}  // namespace

bool needsBidi(const std::u32string& text) {
    for (const char32_t c : text) {
        if (c < 0x590) continue;
        switch (kindOf(static_cast<uint32_t>(c)).bidi) {
            case Bidi::R: case Bidi::AL: case Bidi::AN: case Bidi::RLE: case Bidi::RLO: case Bidi::RLI: case Bidi::LRE: case Bidi::LRO: case Bidi::LRI: case Bidi::FSI:
                return true;
            default: break;
        }
    }
    return false;
}

std::vector<uint8_t> bidiLevels(const std::u32string& text, Direction base, uint8_t& baseLevel) {
    std::vector<uint8_t> levels(text.size(), 0);
    std::vector<Bidi> kinds(text.size());
    for (size_t i = 0; i < text.size(); i++) kinds[i] = kindOf(static_cast<uint32_t>(text[i])).bidi;
    baseLevel = base == Direction::RightToLeft ? 1 : 0;
    for (size_t from = 0; from < text.size();) {
        size_t to = from;
        while (to < text.size() && kinds[to] != Bidi::B) to++;
        if (to < text.size()) to++;
        Paragraph paragraph{text, from, to, kinds, levels, {}};
        const uint8_t level = paragraph.run(base);
        if (from == 0) baseLevel = level;
        from = to;
    }
    return levels;
}

std::vector<int> visualOrder(const std::vector<uint8_t>& levels) {
    std::vector<int> order(levels.size());
    for (size_t i = 0; i < order.size(); i++) order[i] = static_cast<int>(i);
    int highest = 0, lowestOdd = 255;
    for (const uint8_t l : levels) {
        highest = std::max<int>(highest, l);
        if (l % 2 == 1) lowestOdd = std::min<int>(lowestOdd, l);
    }
    for (int level = highest; level >= lowestOdd; level--) {
        for (size_t i = 0; i < levels.size();) {
            if (levels[i] < level) {
                i++;
                continue;
            }
            size_t end = i;
            while (end < levels.size() && levels[end] >= level) end++;
            std::reverse(order.begin() + static_cast<ptrdiff_t>(i), order.begin() + static_cast<ptrdiff_t>(end));
            i = end;
        }
    }
    return order;
}

}  // namespace ww::text
