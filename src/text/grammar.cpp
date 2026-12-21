// Syllables by rule: see Grammar in shape.h.
//
// The rules are made into a machine with a state for every set of places in them one could be at,
// so matching a syllable is one step a character.

#include <algorithm>
#include <cstring>
#include <map>
#include <set>

#include "shape.h"

#include "../section_window.h"  // last: this file's own code goes in its section (D161)

namespace ww::text {

namespace {

// The places in the rules, and the ways between them: by a kind of character, or freely.
struct Net {
    struct Place {
        int kind = -1, to = -1;
        std::vector<int> freely;
        int ends = -1;  // the rule that is complete here
    };
    std::vector<Place> places;
    const std::map<std::string, int>& kinds;
    const std::map<std::string, std::string>& parts;

    int add() {
        places.emplace_back();
        return static_cast<int>(places.size()) - 1;
    }
    struct Piece {
        int from, to;
    };

    // One rule read: choices, each a run of things, each with what may follow it (? * +).
    Piece read(const char*& s) {
        const int from = add(), to = add();
        while (true) {
            Piece run{add(), -1};
            run.to = run.from;
            while (true) {
                while (*s == ' ') s++;
                if (*s == '\0' || *s == ')' || *s == '|') break;
                Piece one{};
                if (*s == '(') {
                    s++;
                    one = read(s);
                    s++;
                } else {
                    const char* start = s;
                    while (*s != '\0' && std::strchr(" ()|?*+", *s) == nullptr) s++;
                    const std::string name(start, s);
                    if (const auto kind = kinds.find(name); kind != kinds.end()) {
                        one = {add(), add()};
                        places[static_cast<size_t>(one.from)].kind = kind->second;
                        places[static_cast<size_t>(one.from)].to = one.to;
                    } else {
                        const char* rule = parts.at(name).c_str();
                        one = read(rule);
                    }
                }
                for (; *s == '?' || *s == '*' || *s == '+'; s++) {
                    const Piece around{add(), add()};
                    freely(around.from, one.from);
                    freely(one.to, around.to);
                    if (*s != '+') freely(around.from, around.to);
                    if (*s != '?') freely(one.to, one.from);
                    one = around;
                }
                freely(run.to, one.from);
                run.to = one.to;
            }
            freely(from, run.from);
            freely(run.to, to);
            if (*s != '|') break;
            s++;
        }
        return {from, to};
    }
    void freely(int from, int to) { places[static_cast<size_t>(from)].freely.push_back(to); }

    void reach(std::set<int>& at) const {
        std::vector<int> look(at.begin(), at.end());
        while (!look.empty()) {
            const int p = look.back();
            look.pop_back();
            for (const int to : places[static_cast<size_t>(p)].freely)
                if (at.insert(to).second) look.push_back(to);
        }
    }
};

}  // namespace

Grammar::Grammar(std::vector<Name> kinds, std::vector<Part> parts, std::vector<Part> rules) {
    std::map<std::string, int> kindOfName;
    for (const Name& k : kinds) kindOfName[k.name] = k.kind;
    std::map<std::string, std::string> partOfName;
    for (const Part& p : parts) partOfName[p.name] = p.rule;
    Net net{{}, kindOfName, partOfName};
    std::set<int> start;
    for (size_t k = 0; k < rules.size(); k++) {
        const char* rule = rules[k].rule;
        const Net::Piece piece = net.read(rule);
        net.places[static_cast<size_t>(piece.to)].ends = static_cast<int>(k);
        start.insert(piece.from);
    }
    net.reach(start);
    std::map<std::set<int>, int> known{{start, 0}};
    std::vector<std::set<int>> sets{start};
    for (size_t s = 0; s < sets.size(); s++) {
        State state;
        state.rule = -1;
        for (int kind = 0; kind < 64; kind++) state.next[kind] = -1;
        std::map<int, std::set<int>> by;
        for (const int p : sets[s]) {
            const Net::Place& place = net.places[static_cast<size_t>(p)];
            if (place.ends >= 0) state.rule = state.rule < 0 ? place.ends : std::min(state.rule, place.ends);
            if (place.kind >= 0) by[place.kind].insert(place.to);
        }
        for (auto& [kind, to] : by) {
            net.reach(to);
            const auto [found, made] = known.emplace(to, static_cast<int>(sets.size()));
            if (made) sets.push_back(to);
            state.next[kind] = static_cast<int16_t>(found->second);
        }
        states_.push_back(state);
    }
}

size_t Grammar::match(const uint8_t* kinds, size_t count, int& rule) const {
    size_t longest = 0;
    int state = 0;
    for (size_t k = 0; k < count; k++) {
        state = kinds[k] < 64 ? states_[static_cast<size_t>(state)].next[kinds[k]] : -1;
        if (state < 0) break;
        if (states_[static_cast<size_t>(state)].rule >= 0) {
            longest = k + 1;
            rule = states_[static_cast<size_t>(state)].rule;
        }
    }
    return longest;
}

}  // namespace ww::text
