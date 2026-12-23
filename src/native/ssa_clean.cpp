// What one step before answers, left out (emitter plan part 9, step 9.2; ssa.h's cleanUp).
//
// On the region's description, after part 8's pass and before the graph is made: which slots hold the same
// value is followed through the region (`Facts::holds`, each slot's value by a number: a copy of a slot the
// same number, a write a new one; on every way there), with what is known of each value then:
//   - the classes it was checked to be of (a class check, clsflag, on whose way on its jump was not taken):
//     a later check of the same value for the same class is answered, and left out with its jump;
//   - the fields read of it (getpi, getpf; and those the region holds, hgetpi, hgetpf), into a register of the
//     pass's own: a later read of the same field, nothing between that may write a field, is a move from it;
// and then a copy of a slot (copyslot) that nothing reads but steps that may read the slot it copies and the
// ways out (where it is made instead, last of their stores: such a copy is made for a check of `this`, then for
// a field read of it, at each method body put in place) is left out.
// A way in knows nothing; neither does a step whose slots are not known, nor, of fields, one that may write one.
#include "ssa.h"
#include "ssa_graph.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace ww::native::ssa {

namespace {

// A field read: of which value (-1: one the region holds), by which step's family, and where (the place's
// cache word: the object's layout and the field's place in it; or a held field's own).
using FieldKey = std::tuple<int, std::string, int64_t, int64_t>;

struct Facts {
    std::map<int, int> holds;                    // slot -> its value's number
    std::set<std::pair<int, int64_t>> classes;   // (value, the global holding the class) checked
    std::map<FieldKey, Reg> fields;              // a field read, and the pass's register holding it
    bool operator==(const Facts& o) const { return holds == o.holds && classes == o.classes && fields == o.fields; }
};

// Steps that write no field of any object and change no list (beside those whose slots are not known).
bool writesNoField(const Step& s) {
    // (Nor changes a list: an item added makes `while (rows.size < n) { rows.add(0.0) }` another size each time round, 0.9.50408.)
    if (s.stem.rfind("push", 0) == 0 || s.stem.rfind("hpush", 0) == 0) return false;
    static const std::set<std::string> writing = {"setpi", "setpf", "setpv", "setpb", "setpc", "hsetpi", "hsetpf", "putp", "boxi", "boxf", "boxc", "boxiv",
                                                  "mkobj", "mkobjat", "mkobjq", "pusho", "rcntae", "rcntai", "rcntde", "rcntdi", "boxb", "mkbox", "mkvalat", "plcat", "plcmk", "setplacev",
                                                  "boxq", "boxm", "boxn", "dstq", "dstm", "dstn", "itmsq", "itmsm", "itmsn", "mkdest", "dsti", "dstf", "dstb", "dsts", "boxs", "setitem", "itmsi", "itmsb", "itmsf", "itmss", "setplaceref", "inlsi", "inlsb", "inlsf", "inlss"};
    return writing.count(s.stem) == 0;
}
// Steps that read their one slot by `slot` alone, which may read another slot holding the same value.
bool readsSlotOnly(const Step& s) {
    return s.stem == "clsflag" || s.stem == "getpi" || s.stem == "getpf" || s.stem == "notnull" || s.stem == "isnull";
}
// A Float4, a Float2 or a mask read whole (0.9.50408): what its slot holds, by its class.
bool wholeRead(const Step& s) { return s.stem == "valpq" || s.stem == "valpm" || s.stem == "valpn"; }
// A read of a field of what a slot of the frame holds.
bool readsHeld(const Step& s) { return s.stem == "getpi" || s.stem == "getpf" || wholeRead(s); }
// A field read's key, or false where it has none (its cache not filled, or not a number's).
bool fieldKey(const Step& s, int value, FieldKey& key) {
    if (wholeRead(s)) {
        key = FieldKey{value, s.stem, s.ki, s.slot2};
        return true;
    }
    if (s.stem == "getpi" || s.stem == "getpf") {
        if (s.ki == 0) return false;
        const uint64_t seen = reinterpret_cast<const std::atomic<uint64_t>*>(static_cast<intptr_t>(s.ki))->load(std::memory_order_relaxed);
        if (seen == 0 || (seen & 0x80) == 0) return false;
        key = FieldKey{value, s.stem, static_cast<int64_t>(seen >> 16), 0};
        return true;
    }
    if (s.stem == "hgetpi" || s.stem == "hgetpf") {
        key = FieldKey{-1, s.stem, s.ki, s.slot};
        return true;
    }
    return false;
}

class Cleaner {
public:
    explicit Cleaner(Region& r) : r_(r) {}

    int run() {
        if (r_.ins.empty()) return 0;
        if (!follow()) return 0;
        int left = answer();
        left += dropCopies();
        return left;
    }

private:
    Region& r_;
    std::vector<Facts> in_;
    std::vector<bool> reached_;
    std::map<std::tuple<int, int, int>, int> numbers_;  // (instruction, step, slot) -> the value it gave the slot
    std::map<std::pair<int, int>, Reg> own_;            // a field read's register of the pass's own, by its step
    int nextOwn_ = -3000000;  // (below the first tier's own registers, above part 8's)

    Instruction& at(int i) { return r_.ins[static_cast<size_t>(i)]; }

    // The value slot `slot` holds at step k of instruction i (k -1: as the instruction starts): the one known,
    // or a number of its own for what it held there.
    int valueAt(Facts& st, int i, int k, int slot) {
        if (auto h = st.holds.find(slot); h != st.holds.end()) return h->second;
        const int v = fresh(st, i, k, slot);
        st.holds[slot] = v;
        return v;
    }
    // A number of its own for the value slot `slot` is given at step k of instruction i, nothing known of it (one
    // a time round before had, in this state, is another).
    int fresh(Facts& st, int i, int k, int slot) {
        auto [n, added] = numbers_.emplace(std::make_tuple(i, k, slot), static_cast<int>(numbers_.size()));
        const int v = n->second;
        forget(st, v);
        return v;
    }
    static void forget(Facts& st, int v) {
        for (auto h = st.holds.begin(); h != st.holds.end();) h = h->second == v ? st.holds.erase(h) : std::next(h);
        for (auto c = st.classes.begin(); c != st.classes.end();) c = c->first == v ? st.classes.erase(c) : std::next(c);
        for (auto f = st.fields.begin(); f != st.fields.end();) f = std::get<0>(f->first) == v ? st.fields.erase(f) : std::next(f);
    }
    Reg ownFor(int i, int k, uint8_t cls) {
        auto found = own_.find({i, k});
        if (found != own_.end()) return found->second;
        const Reg reg{nextOwn_--, cls};
        own_.emplace(std::make_pair(i, k), reg);
        return reg;
    }

    // Step k of instruction i, its part in what is known (`st` before it, after it once done).
    void transfer(Facts& st, int i, int k, const Step& s) {
        if (s.stem == "copyslot") {
            const int v = valueAt(st, i, k, static_cast<int>(s.slot2));
            st.holds[static_cast<int>(s.slot)] = v;
            return;
        }
        std::vector<int> reads, writes;
        if (!slotsOf(s, reads, writes)) {
            st = Facts{};
            return;
        }
        FieldKey key;
        int value = -1;
        const bool field = readsHeld(s) ? (value = valueAt(st, i, k, static_cast<int>(s.slot)), fieldKey(s, value, key))
                                                                    : fieldKey(s, -1, key);
        if (!writesNoField(s)) st.fields.clear();
        for (const int w : writes) st.holds[w] = fresh(st, i, k, w);
        if (field && !s.defs.empty()) {
            const Reg reg = ownFor(i, k, s.defs[0].cls);
            for (auto f = st.fields.begin(); f != st.fields.end();) f = f->second == reg ? st.fields.erase(f) : std::next(f);
            if (st.fields.count(key) == 0) st.fields[key] = reg;
        }
    }

    void meet(int to, const Facts& st, bool& changed) {
        const size_t k = static_cast<size_t>(to);
        if (!reached_[k]) {
            reached_[k] = true;
            in_[k] = st;
            changed = true;
            return;
        }
        Facts& now = in_[k];
        Facts both;
        for (const auto& [slot, v] : now.holds)
            if (auto o = st.holds.find(slot); o != st.holds.end() && o->second == v) both.holds[slot] = v;
        for (const auto& c : now.classes)
            if (st.classes.count(c) != 0) both.classes.insert(c);
        for (const auto& [key, reg] : now.fields)
            if (auto o = st.fields.find(key); o != st.fields.end() && o->second == reg) both.fields[key] = reg;
        if (!(both == now)) {
            now = std::move(both);
            changed = true;
        }
    }

    // Walks instruction i from what is known as it starts: `each(k, st)` before each step k (with what is known
    // there), and `each(-1, st)` at its end.
    template <typename Each>
    void walk(int i, Each each) {
        Facts st = in_[static_cast<size_t>(i)];
        Instruction& x = at(i);
        int checked = -1;          // the value the step before checked the class of, its jump next
        int64_t checkedClass = 0;
        Reg checkFlag{};
        for (int k = 0; k < static_cast<int>(x.steps.size()); k++) {
            const Step& s = x.steps[static_cast<size_t>(k)];
            each(k, st);
            const int wasChecked = checked;
            checked = -1;
            if (s.stem == "clsflag" && !s.defs.empty()) {
                checked = valueAt(st, i, k, static_cast<int>(s.slot));
                checkedClass = s.ki;
                checkFlag = s.defs[0];
            }
            Facts after = st;
            transfer(after, i, k, s);
            if (s.jumpTo >= 0) jumpTo_(s.jumpTo, after);
            // On past a jump on a class check's answer, not taken: of that class.
            if (s.stem == "jfalse" && wasChecked >= 0 && s.uses.size() == 1 && s.uses[0] == checkFlag) {
                bool same = false;
                for (const auto& [slot, v] : after.holds) same = same || v == wasChecked;
                if (same) after.classes.insert({wasChecked, checkedClass});
            }
            st = std::move(after);
        }
        each(-1, st);
        if (x.fallExit < 0 && x.fallsThrough && i + 1 < static_cast<int>(r_.ins.size())) jumpTo_(i + 1, st);
    }
    // On to instruction `to` with what is known: met there while following (afterwards nothing).
    bool following_ = false, changed_ = false;
    void jumpTo_(int to, const Facts& st) {
        if (following_ && to >= 0 && to < static_cast<int>(r_.ins.size())) meet(to, st, changed_);
    }

    bool follow() {
        in_.assign(r_.ins.size(), Facts{});
        reached_.assign(r_.ins.size(), false);
        following_ = true;
        // Every way in, and where a way out comes back and a call returns: nothing known.
        std::vector<int> starts{0};
        for (const Entry& e : r_.entries) starts.push_back(e.ins);
        for (const Instruction& x : r_.ins) {
            if (x.resumeIns >= 0) starts.push_back(x.resumeIns);
            if (x.inlineIns >= 0) starts.push_back(x.inlineIns);
            for (const auto& more : x.more)
                if (more.second >= 0) starts.push_back(more.second);
            for (const Exit& e : x.exits)
                if (e.toEntry >= 0) starts.push_back(e.toEntry);
        }
        for (int round = 0; round < 64; round++) {
            changed_ = false;
            for (const int e : starts) meet(e, Facts{}, changed_);
            for (int i = 0; i < static_cast<int>(r_.ins.size()); i++) {
                if (!at(i).known || !reached_[static_cast<size_t>(i)]) continue;
                walk(i, [](int, const Facts&) {});
            }
            if (!changed_) {
                following_ = false;
                return true;
            }
        }
        following_ = false;
        return false;
    }

    // Class checks answered and field reads made moves: how many steps left out.
    int answer() {
        struct Use {
            int i, k;
            Reg from;
        };
        std::vector<std::pair<int, int>> answered;  // (instruction, the check's step), its jump the next
        std::vector<Use> moves;
        std::set<std::pair<int, int>> giving;       // field reads whose register a later one reads
        std::map<Reg, std::pair<int, int>> givenBy;
        for (const auto& [where, reg] : own_) givenBy[reg] = where;
        for (int i = 0; i < static_cast<int>(r_.ins.size()); i++) {
            Instruction& x = at(i);
            if (!x.known || !reached_[static_cast<size_t>(i)]) continue;
            walk(i, [&](int k, const Facts& before) {
                if (k < 0) return;
                const Step& s = x.steps[static_cast<size_t>(k)];
                Facts st = before;
                if (s.stem == "clsflag" && !s.defs.empty() && k + 1 < static_cast<int>(x.steps.size())) {
                    const Step& j = x.steps[static_cast<size_t>(k) + 1];
                    const auto h = st.holds.find(static_cast<int>(s.slot));
                    bool readAfter = false;  // (the flag read by no step after the jump)
                    for (size_t m = static_cast<size_t>(k) + 2; m < x.steps.size(); m++)
                        for (const Reg& u : x.steps[m].uses) readAfter = readAfter || u == s.defs[0];
                    if (j.stem == "jfalse" && j.uses.size() == 1 && j.uses[0] == s.defs[0] && !readAfter && h != st.holds.end() &&
                        st.classes.count({h->second, s.ki}) != 0)
                        answered.push_back({i, k});
                    return;
                }
                FieldKey key;
                int value = -1;
                if (readsHeld(s)) {
                    const auto h = st.holds.find(static_cast<int>(s.slot));
                    if (h == st.holds.end()) return;
                    value = h->second;
                }
                if (s.defs.size() != 1 || !fieldKey(s, value, key)) return;
                const auto f = st.fields.find(key);
                if (f == st.fields.end() || f->second.cls != s.defs[0].cls) return;
                const auto by = givenBy.find(f->second);
                if (by == givenBy.end() || by->second == std::make_pair(i, k)) return;
                moves.push_back(Use{i, k, f->second});
                giving.insert(by->second);
            });
        }
        // Each instruction's steps made again: a check answered and its jump gone, a read answered a move, a read
        // whose register a later one reads followed by a move to it.
        std::map<int, std::vector<std::pair<int, int>>> byIns;  // instruction -> (step, what: 0 gone, 1 move, 2 give)
        for (const auto& [i, k] : answered) {
            byIns[i].push_back({k, 0});
            byIns[i].push_back({k + 1, 0});
        }
        std::map<std::pair<int, int>, Reg> moveFrom;
        for (const Use& u : moves) {
            byIns[u.i].push_back({u.k, 1});
            moveFrom[{u.i, u.k}] = u.from;
        }
        for (const auto& [i, k] : giving) byIns[i].push_back({k, 2});
        int left = 0;
        for (auto& [i, marks] : byIns) {
            Instruction& x = at(i);
            std::map<int, int> what;  // (a check's step or its jump gone wins; a read giving its register is kept, not a move)
            for (const auto& [k, w] : marks) {
                auto found = what.find(k);
                if (found == what.end()) what[k] = w;
                else if (w == 0 || found->second == 0) found->second = 0;
                else found->second = 2;
            }
            std::vector<Step> steps;
            for (int k = 0; k < static_cast<int>(x.steps.size()); k++) {
                const Step& s = x.steps[static_cast<size_t>(k)];
                const auto w = what.find(k);
                if (w == what.end()) {
                    steps.push_back(s);
                } else if (w->second == 0) {
                    left++;
                } else if (w->second == 1) {
                    steps.push_back(move(s.defs[0], moveFrom.at({i, k})));
                    left++;
                } else {
                    steps.push_back(s);
                    steps.push_back(move(own_.at({i, k}), s.defs[0]));
                }
            }
            x.steps = std::move(steps);
        }
        return left;
    }
    static Step move(const Reg& to, const Reg& from) {
        Step m;
        m.stem = to.cls == Float ? "movf" : "movi";
        m.named = {to, from};
        m.uses = {from};
        m.defs = {to};
        return m;
    }

    // ---- Copies nothing reads ----

    // What is known before each step, the steps as they are now (after answer()).
    std::vector<std::vector<Facts>> before_;
    void knownBefore() {
        before_.assign(r_.ins.size(), {});
        for (int i = 0; i < static_cast<int>(r_.ins.size()); i++) {
            Instruction& x = at(i);
            if (!x.known || !reached_[static_cast<size_t>(i)]) continue;
            before_[static_cast<size_t>(i)].assign(x.steps.size() + 1, Facts{});
            walk(i, [&](int k, const Facts& st) { before_[static_cast<size_t>(i)][k < 0 ? x.steps.size() : static_cast<size_t>(k)] = st; });
        }
    }
    static bool same(const Facts& st, int a, int b) {
        const auto x = st.holds.find(a), y = st.holds.find(b);
        return x != st.holds.end() && y != st.holds.end() && x->second == y->second;
    }

    // Whether the copy into slot d of slot s at step k of instruction i may be left out: every step that may read
    // d before it is written again one that may read s (`redirect`), every way out that may see it one it can be
    // made at (`exits`).
    bool unread(int i, int k, int d, int s, std::vector<std::pair<int, int>>& redirect, std::set<std::pair<int, int>>& exits) {
        std::set<std::pair<int, int>> seen;
        std::vector<std::pair<int, int>> work{{i, k + 1}};
        auto why = [&](int line) {
            static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
            if (traced) std::fprintf(stderr, "clean %s: the copy into %d of %d at %u kept (%d)\n", r_.name.c_str(), d, s, at(i).at, line);
            return false;
        };
        // A way out from step m of instruction j (m: x.steps.size() for the instruction's end) taken, `st` known there.
        // (`writing`: from a step that writes d or s, which may have written it as it leaves: only where the way out sees no d.)
        auto out = [&](int j, int e, const Facts& st, bool writing) -> bool {
            const Instruction& x = at(j);
            if (x.call != nullptr) return why(__LINE__);
            const Exit& ex = x.exits[static_cast<size_t>(e)];
            if (ex.leaves != nullptr) return why(__LINE__);
            for (const Step& store : ex.stores) {
                std::vector<int> reads, writes;
                if (!slotsOf(store, reads, writes)) return why(__LINE__);
                if (std::find(reads.begin(), reads.end(), d) != reads.end()) return why(__LINE__);
                if (std::find(writes.begin(), writes.end(), d) != writes.end()) return true;
            }
            if (ex.toEntry >= 0) {
                for (const Entry& en : r_.entries)
                    if (en.ins == ex.toEntry)
                        for (const Load& l : en.loads)
                            if (l.reg.slot == d) return why(__LINE__);
                work.push_back({ex.toEntry, 0});
                return true;
            }
            if (d >= ex.top) return true;
            if (writing || s >= ex.top || !same(st, d, s)) return why(__LINE__);
            exits.insert({j, e});
            return true;
        };
        while (!work.empty()) {
            const auto [j, m] = work.back();
            work.pop_back();
            if (j < 0 || j >= static_cast<int>(r_.ins.size()) || !seen.insert({j, m}).second) continue;
            const Instruction& x = at(j);
            if (!x.known || before_[static_cast<size_t>(j)].empty()) return why(__LINE__);
            if (x.call != nullptr) return why(__LINE__);
            const Facts& st = before_[static_cast<size_t>(j)][static_cast<size_t>(std::min<size_t>(static_cast<size_t>(m), x.steps.size()))];
            if (m >= static_cast<int>(x.steps.size())) {
                if (x.fallExit >= 0) {
                    if (!out(j, x.fallExit, st, false)) return why(__LINE__);
                } else if (x.fallsThrough) {
                    work.push_back({j + 1, 0});
                }
                continue;
            }
            const Step& t = x.steps[static_cast<size_t>(m)];
            std::vector<int> reads, writes;
            if (!slotsOf(t, reads, writes)) return why(__LINE__);
            const bool readsD = std::find(reads.begin(), reads.end(), d) != reads.end();
            const bool writesD = std::find(writes.begin(), writes.end(), d) != writes.end();
            const bool writesS = std::find(writes.begin(), writes.end(), s) != writes.end();
            if (readsD) {
                if (!readsSlotOnly(t) || t.slot != d || !same(st, d, s)) return why(__LINE__);
                redirect.push_back({j, m});
            }
            for (const int e : {t.exit, t.jumpExit})
                if (e >= 0 && !out(j, e, st, writesD || writesS)) return why(__LINE__);
            if (writesD) continue;
            if (t.jumpTo >= 0) work.push_back({t.jumpTo, t.pastTest ? 1 : 0});
            work.push_back({j, m + 1});
        }
        return true;
    }

    int dropCopies() {
        knownBefore();
        int left = 0;
        for (int i = 0; i < static_cast<int>(r_.ins.size()); i++) {
            for (int k = 0; k < static_cast<int>(at(i).steps.size()); k++) {
                if (!at(i).known || before_[static_cast<size_t>(i)].empty()) break;
                const Step& c = at(i).steps[static_cast<size_t>(k)];
                if (c.stem != "copyslot" || c.exit >= 0 || c.jumpExit >= 0) continue;
                const int d = static_cast<int>(c.slot), s = static_cast<int>(c.slot2);
                if (d == s) continue;
                std::vector<std::pair<int, int>> redirect;
                std::set<std::pair<int, int>> exits;
                if (!unread(i, k, d, s, redirect, exits)) continue;
                for (const auto& [j, m] : redirect) at(j).steps[static_cast<size_t>(m)].slot = s;
                for (const auto& [j, e] : exits) {
                    Step copy;
                    copy.stem = "copyslot";
                    copy.slot = d;
                    copy.slot2 = s;
                    at(j).exits[static_cast<size_t>(e)].stores.insert(at(j).exits[static_cast<size_t>(e)].stores.begin(), copy);  // (first: from s as it is in memory, before the stores write it)
                }
                Instruction& x = at(i);
                x.steps.erase(x.steps.begin() + k);
                before_[static_cast<size_t>(i)].erase(before_[static_cast<size_t>(i)].begin() + k);
                k--;
                left++;
            }
        }
        return left;
    }
};

}  // namespace

int cleanUp(Region& r) {
    static const bool on = [] {
        const char* asked = std::getenv("WW_CLEAN");
        return asked == nullptr || std::string(asked) != "0";
    }();
    if (!on) return 0;
    static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
    const int left = Cleaner(r).run();
    if (traced && left > 0) std::fprintf(stderr, "clean %s: %d steps left out\n", r.name.c_str(), left);
    return left;
}

// ---- On the graph (part 9.3) ----

namespace {

// Steps of registers alone, which read nothing else and never leave: the same from the same values.
bool registersAlone(const std::string& stem) {
    static const std::set<std::string> pure = {
        "movi",  "movf",  "setik", "setfk", "cvtif", "andi",  "ori",   "xori",  "andik", "orik",  "xorik", "shlik", "shrik", "ushrik",
        "shli",  "shri",  "ushri", "ushr32", "waddi", "wsubi", "wmuli", "waddik", "wsubik", "wmulik", "addwi", "addwik", "mini", "maxi",
        "addf",  "subf",  "mulf",  "divf",  "addfk", "subfk", "mulfk", "divfk", "addfkr", "subfkr", "mulfkr", "divfkr", "modf", "modfk", "modfkr", "mathf", "mathff", "negf", "absf",
        "vand", "vandn", "vor", "vnot", "vfirsts", "vlasts", "v4low", "v4high", "v4of", "m4bits", "m2bits", "v4add", "v4sub", "v4mul", "v4div", "v4min", "v4max", "v4neg", "v4abs", "v4sqrt", "v4lt", "v4le", "v4eq", "v4all", "v4lane", "v4sum", "v2add", "v2sub", "v2mul", "v2div", "v2min", "v2max", "v2neg", "v2abs", "v2sqrt", "v2lt", "v2le", "v2eq", "v2all", "v2lane", "v2sum",
        "minf",  "maxf",  "sqrtf", "tof32", "ltii",  "leii",  "gtii",  "geii",  "eqii",  "ltik",  "leik",  "gtik",  "geik",  "eqik",  "ltff",
        "leff",  "gtff",  "geff",  "eqff",  "ltfk",  "lefk",  "gtfk",  "gefk",  "eqfk"};
    return pure.count(stem) != 0;
}

class GraphCleaner {
public:
    explicit GraphCleaner(Graph& g) : g_(g), r_(*g.region) {}

    int run() {
        int left = numberValues();
        left += dropUnread();
        left += hoist();
        left += checkRows();
        left += uncheckFitting();
        return left;
    }

private:
    Graph& g_;
    const Region& r_;

    // ---- What does not change in a loop, done before it (part 9.4) ----

    // Each loop entered from a way in's block alone (through, at most, one block of tests that write nothing in
    // memory): its steps whose values come from before it, done in that block after its loads. A step that may
    // leave only where it runs every time round, and leaving then as the way in's checks do: back to the VM at
    // the way in, the frame as it came (a miss).
    int hoist() {
        static const bool on = [] {
            const char* asked = std::getenv("WW_HOIST");
            return asked == nullptr || std::string(asked) != "0";
        }();
        if (!on) return 0;
        int moved = 0;
        const size_t nb = g_.blocks.size();
        for (size_t h = 0; h < nb; h++) {
            const Block& head = g_.blocks[h];
            if (head.kind != BlockKind::Code || head.order < 0) continue;
            // Its ways back (from blocks it dominates), and the one way into it from before.
            std::vector<int> latches, before;
            for (const int p : head.preds) {
                if (g_.blocks[static_cast<size_t>(p)].order >= 0 && dominates(g_, static_cast<int>(h), p)) latches.push_back(p);
                else before.push_back(p);
            }
            if (latches.empty() || before.size() != 1) continue;
            int entry = before[0], testsBlock = -1;
            if (g_.blocks[static_cast<size_t>(entry)].kind != BlockKind::Entry) {
                const Block& tests = g_.blocks[static_cast<size_t>(entry)];
                if (tests.kind != BlockKind::Code || tests.preds.size() != 1 || !writesNothing(tests)) continue;
                entry = tests.preds[0];
                testsBlock = before[0];
                if (g_.blocks[static_cast<size_t>(entry)].kind != BlockKind::Entry || g_.blocks[static_cast<size_t>(entry)].succs.size() != 1) continue;
            }
            if (g_.blocks[static_cast<size_t>(entry)].succs.size() != 1) continue;
            // The loop: what reaches a way back without passing its head.
            std::vector<char> in(nb, 0);
            in[h] = 1;
            std::vector<int> work = latches;
            bool closed = true;
            while (!work.empty()) {
                const int b = work.back();
                work.pop_back();
                if (in[static_cast<size_t>(b)]) continue;
                in[static_cast<size_t>(b)] = 1;
                if (!dominates(g_, static_cast<int>(h), b)) closed = false;
                for (const int p : g_.blocks[static_cast<size_t>(b)].preds) work.push_back(p);
            }
            if (!closed) continue;
            moved += hoistFrom(static_cast<int>(h), entry, latches, in);
            moved += proveBounds(static_cast<int>(h), entry, testsBlock, latches, in);
        }
        return moved;
    }
    // ---- Overflow checks where the result fits (part 10.3) ----

    // The range of each whole number value where it is known without a loop's phis (a constant, a value masked by
    // a constant, a shift right, a size, and what checked or wrapping steps with a constant make of those); a checked
    // add, subtract or multiply by a constant whose result is then known to fit made the wrapping one, its way out
    // dropped.
    int uncheckFitting() {
        static const bool on = [] {
            const char* asked = std::getenv("WW_FITS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        if (!on) return 0;
        struct Range {
            bool known = false;
            __int128 lo = 0, hi = 0;
        };
        std::vector<Range> range(g_.values.size());
        const __int128 kMin = INT64_MIN, kMax = INT64_MAX;
        auto of = [&](int v) -> Range { return v >= 0 && static_cast<size_t>(v) < range.size() ? range[static_cast<size_t>(v)] : Range{}; };
        int unchecked = 0;
        for (const int b : g_.rpo) {
            for (const int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind != NodeKind::Step || n.step == nullptr || n.defs.size() != 1) continue;
                if (static_cast<size_t>(n.defs[0]) >= range.size()) continue;
                const std::string& s = n.step->stem;
                const __int128 k = n.step->ki;
                Range r;
                const Range a = n.uses.empty() ? Range{} : of(n.uses[0]);
                if (s == "setik") {
                    r = Range{true, k, k};
                } else if (s == "movi") {
                    r = a;
                } else if (s == "andik" && k >= 0) {
                    r = Range{true, 0, a.known && a.lo >= 0 ? std::min(a.hi, k) : k};
                } else if (s == "ushrik" && k > 0 && k < 64) {
                    r = Range{true, 0, (static_cast<__int128>(1) << (64 - static_cast<int>(k))) - 1};
                } else if ((s == "shrik") && a.known && k >= 0 && k < 64) {
                    r = Range{true, a.lo >> static_cast<int>(k), a.hi >> static_cast<int>(k)};
                } else if (s == "sizew" || s == "hsizew") {
                    r = Range{true, 0, kMax};
                } else if (a.known && (s == "addik" || s == "waddik" || s == "subik" || s == "wsubik" || s == "mulik" || s == "wmulik")) {
                    __int128 lo, hi;
                    if (s == "addik" || s == "waddik") {
                        lo = a.lo + k;
                        hi = a.hi + k;
                    } else if (s == "subik" || s == "wsubik") {
                        lo = a.lo - k;
                        hi = a.hi - k;
                    } else {
                        // (Products of bounds of at most 2^63 by a constant of at most 2^63 fit in 127 bits.)
                        lo = std::min(a.lo * k, a.hi * k);
                        hi = std::max(a.lo * k, a.hi * k);
                    }
                    if (lo >= kMin && hi <= kMax) {
                        r = Range{true, lo, hi};
                        // A checked one whose result fits: the wrapping one, nothing checked.
                        if ((s == "addik" || s == "subik" || s == "mulik") && n.exitState >= 0 && n.step->named.size() == 2) {
                            Step w = *n.step;
                            w.stem = "w" + s;
                            w.exit = -1;
                            g_.ownSteps.push_back(std::move(w));
                            n.step = &g_.ownSteps.back();
                            FrameState& old = g_.states[static_cast<size_t>(n.exitState)];
                            old.uses.clear();
                            old.node = -1;
                            n.exitState = -1;
                            unchecked++;
                        }
                    }
                }
                range[static_cast<size_t>(n.defs[0])] = r;
            }
        }
        static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
        if (traced && unchecked > 0) std::fprintf(stderr, "clean %s: %d overflow checks left out where the result fits\n", r_.name.c_str(), unchecked);
        return unchecked;
    }

    // ---- A row of items checked once (0.9.50382) ----

    // WW_ROWS=0: neither this nor checked arithmetic done once; a function's name (`World2D.push`): in it alone.
    bool rowsOn() const {
        static const char* const asked = std::getenv("WW_ROWS");
        if (asked == nullptr) return true;
        return std::string(asked) != "0" && r_.name.rfind(asked, 0) == 0;
    }
    // Whole number arithmetic that leaves only where its result does not fit.
    bool checkedArithmetic(const Node& n) const {
        if (n.kind != NodeKind::Step || n.step == nullptr || n.exitState < 0 || n.jumpState >= 0 || n.defs.size() != 1) return false;
        const Step& s = *n.step;
        if (s.jumpTo >= 0 || s.jumpExit >= 0 || s.defs.size() != 1) return false;
        return s.stem == "addik" || s.stem == "subik" || s.stem == "mulik" || s.stem == "addi" || s.stem == "subi" || s.stem == "muli" || s.stem == "inci" ||
               s.stem == "deci";
    }
    // Node `n` leaves nowhere now.
    void dropState(Node& n) {
        if (n.exitState < 0) return;
        FrameState& old = g_.states[static_cast<size_t>(n.exitState)];
        old.uses.clear();
        old.node = -1;
        n.exitState = -1;
    }
    // Whether every way on from block `d` comes to block `b` (or leaves for the VM on the way).
    bool alwaysComesTo(int d, int b) const {
        if (d == b) return true;
        std::vector<char> been(g_.blocks.size(), 0);
        std::vector<int> work = g_.blocks[static_cast<size_t>(d)].succs;
        if (work.empty()) return false;
        while (!work.empty()) {
            const int x = work.back();
            work.pop_back();
            if (x == b || been[static_cast<size_t>(x)]) continue;
            been[static_cast<size_t>(x)] = 1;
            const Block& blk = g_.blocks[static_cast<size_t>(x)];
            if (x == d || blk.succs.empty() || blk.order < 0 || !dominates(g_, d, x)) return false;
            work.insert(work.end(), blk.succs.begin(), blk.succs.end());
        }
        return true;
    }
    // Items of one held list at one value plus constants, `v[r + 3]`, `v[r + 7]` (a row of a table kept as one list):
    // the lowest and the highest checked where the first is read, and the rest, those of blocks every way on comes to
    // too, then checking nothing, the constant in the item's address and the additions left out where nothing else reads
    // them. Leaving there is always right: the VM goes on from that instruction and says what is wrong where it is.
    int checkRows() {
        if (!rowsOn()) return 0;
        struct Item {
            int id = -1, block = -1;
            size_t pos = 0;
            int64_t c = 0;
            bool write = false;
            int more = 0;           // how many items past it are read or written with it
            size_t use = 0;         // which of the step's uses the index is
            std::vector<int> adds;  // the checked additions on its way
            bool done = false;
        };
        std::map<std::pair<int64_t, int>, std::vector<Item>> rows;  // (list, the value) -> its items, in order
        std::set<int64_t> anew;  // lists looked at anew in the middle of the region
        std::map<int64_t, bool> four;  // whether a list is one of float32s, read four at a time
        std::map<int, size_t> place;
        for (const int b : g_.rpo) {
            const Block& blk = g_.blocks[static_cast<size_t>(b)];
            for (size_t k = 0; k < blk.nodes.size(); k++) {
                const int id = blk.nodes[k];
                place[id] = k;
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind != NodeKind::Step || n.step == nullptr) continue;
                const Step& s = *n.step;
                // (A list of values' look has the list's number in slot2's low byte, the others in ki; lookp a field.)
                if (s.stem.rfind("look", 0) == 0 && s.stem.rfind("lookp", 0) != 0 && !blk.preds.empty())
                    anew.insert(s.stem.rfind("looki", 0) == 0 ? s.slot2 & 0xFF : s.ki);
                const bool wide = s.stem == "hidxv4" || s.stem == "hidxv2" || s.stem == "hsetv4" || s.stem == "hsetv2";  // (several items from one on, 0.9.50408)
                const bool write = s.stem == "hsetf" || s.stem == "hsetv4" || s.stem == "hsetv2";
                if (s.proven || n.exitState < 0 || (!write && !wide && s.stem != "hidxf" && s.stem != "hidxw") || s.named.size() != 2) continue;
                Item it;
                it.id = id, it.block = b, it.pos = k, it.write = write;
                if (wide) it.c = s.ki, it.more = s.stem == "hidxv4" || s.stem == "hsetv4" ? 3 : 1;
                four[s.slot] = four[s.slot] || it.more == 3;
                bool found = false;
                for (size_t u = 0; u < s.uses.size() && u < n.uses.size(); u++)
                    if (s.uses[u] == s.named[1]) it.use = u, found = true;
                if (!found) continue;
                int v = n.uses[it.use];
                for (int depth = 0; depth < 8; depth++) {
                    const Node* d = defOf(v);
                    if (d == nullptr || d->kind != NodeKind::Step || d->step == nullptr || d->uses.size() != 1 || d->defs.size() != 1) break;
                    const std::string& t = d->step->stem;
                    const int64_t by = t == "inci" ? 1 : t == "movi" ? 0 : d->step->ki;
                    if (by < -(int64_t{1} << 20) || by > (int64_t{1} << 20)) break;
                    if (t == "addik" || t == "waddik" || t == "addwik" || t == "inci") it.c += by;
                    else if (t == "subik" || t == "wsubik") it.c -= by;
                    else if (t != "movi") break;
                    if (d->exitState >= 0) it.adds.push_back(g_.values[static_cast<size_t>(v)].def);
                    v = d->uses[0];
                }
                rows[{s.slot, v}].push_back(std::move(it));
            }
        }
        // Checks to put in: before which node of which block.
        std::map<int, std::vector<int>> before;
        int checked = 0, folded = 0;
        for (auto& [key, items] : rows) {
            const bool alone = anew.count(key.first) != 0;
            for (size_t first = 0; first < items.size(); first++) {
                if (items[first].done) continue;
                const int d = items[first].block;
                std::vector<Item*> row;
                for (size_t k = first; k < items.size(); k++) {
                    Item& x = items[k];
                    if (x.done) continue;
                    if (x.block == d ? !alone || k == first : !alone && dominates(g_, d, x.block) && alwaysComesTo(d, x.block)) row.push_back(&x);
                }
                if (row.size() == 1 && row[0]->c == 0 && row[0]->more == 0) {
                    row[0]->done = true;
                    continue;
                }
                const bool once = row.size() > 1;
                if (once) {
                    int64_t lo = INT64_MAX, hi = INT64_MIN;
                    bool writes = false;
                    int at = items[first].id;
                    for (const Item* x : row) {
                        lo = std::min(lo, x->c), hi = std::max(hi, x->c + x->more);
                        writes = writes || x->write;
                        // (Before the first of the additions too, which are then sure to fit.)
                        if (x->block != d) continue;
                        for (const int a : x->adds)
                            if (const Node& add = g_.nodes[static_cast<size_t>(a)]; add.exitState >= 0 && add.block == d && place.at(a) < place.at(at)) at = a;  // (another list's row may have it checked)
                    }
                    const FrameState state = g_.states[static_cast<size_t>(g_.nodes[static_cast<size_t>(at)].exitState)];
                    for (const int64_t c : {lo, hi}) {
                        const Reg r = ownReg();
                        g_.ownSteps.push_back(made("hchkat", {r}, {r}, {}, c, key.first, (writes ? 2 : 1) + (four[key.first] ? 2 : 0)));
                        Node n;
                        n.kind = NodeKind::Step;
                        n.block = d;
                        n.step = &g_.ownSteps.back();
                        n.uses = {key.second};
                        const int id = static_cast<int>(g_.nodes.size());
                        FrameState fs = state;
                        fs.node = id;
                        g_.states.push_back(std::move(fs));
                        n.exitState = static_cast<int>(g_.states.size()) - 1;
                        g_.nodes.push_back(std::move(n));
                        before[at].push_back(id);
                        checked++;
                        if (lo == hi) break;
                    }
                    for (const Item* x : row)
                        for (const int a : x->adds) {
                            Node& n = g_.nodes[static_cast<size_t>(a)];
                            if (n.exitState < 0 || (n.block == d ? place.at(a) < place.at(at) : !dominates(g_, d, n.block))) continue;
                            Step s = *n.step;
                            s.stem = s.stem == "subik" ? "wsubik" : "waddik";
                            if (n.step->stem == "inci") {  // (in place, one register named: two, as the others)
                                const Reg from = ownReg();
                                s.ki = 1;
                                s.named = {s.defs[0], from};
                                s.uses = {from};
                            }
                            s.exit = -1;
                            g_.ownSteps.push_back(std::move(s));
                            n.step = &g_.ownSteps.back();
                            dropState(n);
                        }
                }
                for (Item* x : row) {
                    x->done = true;
                    Node& n = g_.nodes[static_cast<size_t>(x->id)];
                    Step s = *n.step;
                    const Reg r = ownReg();
                    if (x->more == 0) s.stem = s.stem == "hidxf" ? "hidxof" : s.stem == "hidxw" ? "hidxow" : "hsetof";
                    s.ki = x->c;
                    s.named[1] = r;
                    s.uses[x->use] = r;
                    n.uses[x->use] = key.second;
                    if (once) {
                        s.proven = true;
                        s.exit = -1;
                        dropState(n);
                    }
                    g_.ownSteps.push_back(std::move(s));
                    n.step = &g_.ownSteps.back();
                    folded++;
                }
            }
        }
        if (folded == 0) return 0;
        for (Block& blk : g_.blocks) {
            std::vector<int> nodes;
            for (const int id : blk.nodes) {
                auto f = before.find(id);
                if (f != before.end()) nodes.insert(nodes.end(), f->second.begin(), f->second.end());
                nodes.push_back(id);
            }
            blk.nodes = std::move(nodes);
        }
        g_.copiesPropagated = true;
        dropUnread();
        static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
        if (traced) std::fprintf(stderr, "clean %s: %d items of rows, %d checks for them\n", r_.name.c_str(), folded, checked);
        return folded;
    }

    // ---- Bounds checked once before a loop (part 10) ----

    // A step of the graph's own appended to block `b`: its values made new (registers `defs` of its step), reading
    // `uses`; leaving, where `leaves`, as part 9.4's steps do (the frame as it came, a miss).
    int appendStep(int b, Step s, const std::vector<int>& uses, bool leaves, int entry) {
        g_.ownSteps.push_back(std::move(s));
        const Step& st = g_.ownSteps.back();
        Node n;
        n.kind = NodeKind::Step;
        n.block = b;
        n.step = &st;
        n.uses = uses;
        const int id = static_cast<int>(g_.nodes.size());
        for (const Reg& d : st.defs) {
            g_.values.push_back(Value{d, id});
            n.defs.push_back(static_cast<int>(g_.values.size()) - 1);
        }
        if (leaves) {
            FrameState fs;
            fs.exit = backExit(entry);
            fs.node = id;
            g_.states.push_back(std::move(fs));
            n.exitState = static_cast<int>(g_.states.size()) - 1;
        }
        g_.nodes.push_back(std::move(n));
        g_.blocks[static_cast<size_t>(b)].nodes.push_back(id);
        return id;
    }
    // The way out of the graph's own back to the VM at a way in, the frame as it came (a miss).
    std::map<int, const Exit*> backs_;
    const Exit* backExit(int entry) {
        auto found = backs_.find(entry);
        if (found != backs_.end()) return found->second;
        const Entry& way = r_.entries[static_cast<size_t>(g_.blocks[static_cast<size_t>(entry)].entry)];
        Exit e;
        e.at = way.at;
        e.top = way.top;
        e.miss = true;
        g_.ownExits.push_back(std::move(e));
        backs_[entry] = &g_.ownExits.back();
        return backs_[entry];
    }
    int nextReg_ = -7000000;  // (registers of the pass's own, below part 9.2's)
    Reg ownReg() { return Reg{nextReg_--, Int}; }
    static Step made(const char* stem, Few<Reg> named, Few<Reg> uses, Few<Reg> defs, int64_t ki = 0, int64_t slot = 0,
                     int64_t slot2 = 0) {
        Step s;
        s.stem = stem;
        s.named = std::move(named);
        s.uses = std::move(uses);
        s.defs = std::move(defs);
        s.ki = ki;
        s.slot = slot;
        s.slot2 = slot2;
        return s;
    }
    const Node* defOf(int v) const {
        const int d = g_.values[static_cast<size_t>(v)].def;
        return d >= 0 ? &g_.nodes[static_cast<size_t>(d)] : nullptr;
    }
    bool isStep(const Node* n, const char* stem) const { return n != nullptr && n->kind == NodeKind::Step && n->step != nullptr && n->step->stem == stem; }

    // A loop entered through a block of tests (`tests`, skipping it where its count is 0 or less) whose head has a
    // count going down by one to 0 and a counter going up by one beside it: each round the counter is between its
    // value as the loop starts and that plus the count less one. Each held list read or written by the counter plus
    // a constant in a step that runs every round: the lowest and highest such index checked against the list once,
    // before the loop, and those steps then checking nothing; the index's own arithmetic then unchecked.
    int proveBounds(int head, int entry, int tests, const std::vector<int>& latches, const std::vector<char>& in) {
        static const bool on = [] {
            const char* asked = std::getenv("WW_BOUNDS");
            return asked == nullptr || std::string(asked) != "0";
        }();
        if (!on || tests < 0 || latches.size() != 1) return 0;
        const Block& h = g_.blocks[static_cast<size_t>(head)];
        const int latch = latches[0];
        int fromBefore = -1, fromLatch = -1;
        for (size_t k = 0; k < h.preds.size(); k++) {
            if (h.preds[k] == tests) fromBefore = static_cast<int>(k);
            if (h.preds[k] == latch) fromLatch = static_cast<int>(k);
        }
        if (fromBefore < 0 || fromLatch < 0) return 0;
        // The latch's test: on while the count's next value is above 0.
        const std::vector<int>& lnodes = g_.blocks[static_cast<size_t>(latch)].nodes;
        if (lnodes.empty()) return 0;
        const Node& back = g_.nodes[static_cast<size_t>(lnodes.back())];
        if (!isStep(&back, "loopgtik") || back.step->ki != 0 || back.uses.size() != 1) return 0;
        // The count: a phi of the head whose value from the latch is that value, made by deci of the phi.
        int count = -1, count0 = -1, counter = -1, counter0 = -1;
        int step = 0;
        for (const int id : h.nodes) {
            const Node& p = g_.nodes[static_cast<size_t>(id)];
            if (p.kind != NodeKind::Phi || p.defs.size() != 1 || p.uses.size() != h.preds.size()) continue;
            const int next = p.uses[static_cast<size_t>(fromLatch)], init = p.uses[static_cast<size_t>(fromBefore)];
            const Node* d = defOf(next);
            if (d == nullptr || d->uses.size() != 1 || d->uses[0] != p.defs[0]) continue;
            // (Done every round: its block on every way to the latch.)
            if (!dominates(g_, d->block, latch) || !in[static_cast<size_t>(d->block)]) continue;
            if (isStep(d, "deci") && next == back.uses[0]) {
                count = p.defs[0];
                count0 = init;
            } else if (isStep(d, "addwik") && (d->step->ki == 1)) {
                counter = p.defs[0];
                counter0 = init;
                step = 1;
            }
        }
        if (count < 0 || counter < 0 || step != 1) return 0;
        // The tests block skips the loop where the count is 0 or less.
        bool skips = false;
        for (const int id : g_.blocks[static_cast<size_t>(tests)].nodes) {
            const Node& t = g_.nodes[static_cast<size_t>(id)];
            if (isStep(&t, "jngtik") && t.step->ki == 0 && t.uses.size() == 1 && t.uses[0] == count0) skips = true;
        }
        if (!skips) return 0;
        // The values read before the loop made in the way in's block or before it.
        auto before = [&](int v) {
            const int d = g_.values[static_cast<size_t>(v)].def;
            if (d < 0) return false;
            const int b = g_.nodes[static_cast<size_t>(d)].block;
            return b == entry || dominates(g_, b, entry);
        };
        if (!before(count0) || !before(counter0)) return 0;
        // The counter plus a constant: through moves and constant adds and subtracts; false where v is not one.
        auto offsetOf = [&](int v, int64_t& c, std::vector<int>& adds) {
            c = 0;
            for (int depth = 0; depth < 8; depth++) {
                if (v == counter) return true;
                const Node* d = defOf(v);
                if (d == nullptr || d->kind != NodeKind::Step || d->step == nullptr || d->uses.size() != 1) return false;
                const std::string& s = d->step->stem;
                const int64_t k = d->step->ki;
                if (k < -(int64_t{1} << 20) || k > (int64_t{1} << 20)) return false;
                if (s == "movi") {
                } else if (s == "addwik") {
                    c += k;
                } else if (s == "addik" || s == "waddik") {
                    c += k;
                    if (s == "addik") adds.push_back(d->defs[0]);
                } else if (s == "subik" || s == "wsubik") {
                    c -= k;
                    if (s == "subik") adds.push_back(d->defs[0]);
                } else {
                    return false;
                }
                v = d->uses[0];
            }
            return false;
        };
        // Each held list's reads and writes so: (list, word) -> the lowest and highest constant, and the steps.
        struct Use {
            int64_t lo = INT64_MAX, hi = INT64_MIN;
            std::vector<int> steps;
            std::vector<int> adds;
        };
        std::map<std::pair<int64_t, int>, Use> lists;
        for (size_t b = 0; b < g_.blocks.size(); b++) {
            if (!in[b] || g_.blocks[b].order < 0 || !dominates(g_, static_cast<int>(b), latch)) continue;
            for (const int id : g_.blocks[b].nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind != NodeKind::Step || n.step == nullptr) continue;
                const std::string& s = n.step->stem;
                const bool write = s == "hsetwi" || s == "hsetwb" || s == "hsetf" || s == "hsetbool";
                const bool read = s == "hidxw" || s == "hidxf" || s == "hidxbool" || s == "hidxv";
                if (!write && !read) continue;
                // The index: the register its name gives first (bools) or second, among what it reads.
                const size_t named = s == "hidxbool" || s == "hsetbool" || s == "hidxv" ? 0 : 1;
                if (n.step->named.size() <= named) continue;
                const Reg ix = n.step->named[named];
                int at = -1;
                for (size_t u = 0; u < n.step->uses.size(); u++)
                    if (n.step->uses[u] == ix) at = static_cast<int>(u);
                if (at < 0 || static_cast<size_t>(at) >= n.uses.size()) continue;
                int64_t c = 0;
                std::vector<int> adds;
                if (!offsetOf(n.uses[static_cast<size_t>(at)], c, adds)) continue;
                Use& u = lists[{n.step->slot, write ? 2 : 1}];
                u.lo = std::min(u.lo, c);
                u.hi = std::max(u.hi, c);
                u.steps.push_back(id);
                u.adds.insert(u.adds.end(), adds.begin(), adds.end());
            }
        }
        if (lists.empty()) return 0;
        // Before the loop: the counter as it starts plus the lowest at least 0; it plus the count plus the highest (the
        // highest index plus one) at most the list's size.
        int proven = 0;
        const Reg c0 = g_.values[static_cast<size_t>(count0)].reg, i0 = g_.values[static_cast<size_t>(counter0)].reg;
        for (auto& [which, u] : lists) {
            const Reg size = ownReg();
            const int sizeNode = appendStep(entry, made("hsizew", {size}, {}, {size}, 0, which.first, which.second), {}, false, entry);
            appendStep(entry, made("chkgek", {i0}, {i0}, {}, -u.lo), {counter0}, true, entry);
            const Reg end = ownReg();
            const int copy = appendStep(entry, made("movi", {end, i0}, {i0}, {end}), {counter0}, false, entry);
            int top = appendStep(entry, made("addi", {end, end, c0}, {end, c0}, {end}), {g_.nodes[static_cast<size_t>(copy)].defs[0], count0}, true, entry);
            Reg topReg = end;
            if (u.hi != 0) {
                const Reg plus = ownReg();
                top = appendStep(entry, made("addik", {plus, end}, {end}, {plus}, u.hi), {g_.nodes[static_cast<size_t>(top)].defs[0]}, true, entry);
                topReg = plus;
            }
            appendStep(entry, made("chkle", {topReg, size}, {topReg, size}, {}), {g_.nodes[static_cast<size_t>(top)].defs[0], g_.nodes[static_cast<size_t>(sizeNode)].defs[0]},
                       true, entry);
            for (const int id : u.steps) {
                Node& n = g_.nodes[static_cast<size_t>(id)];
                Step s = *n.step;
                s.proven = true;
                // (Its index its only check, but where it writes an int into bytes, hsetwi: then no way out.)
                const bool more = s.stem == "hsetwi";
                if (!more) s.exit = -1;
                g_.ownSteps.push_back(std::move(s));
                n.step = &g_.ownSteps.back();
                if (!more && n.exitState >= 0) {
                    FrameState& old = g_.states[static_cast<size_t>(n.exitState)];
                    old.uses.clear();
                    old.node = -1;
                    n.exitState = -1;
                }
                proven++;
            }
            // The index's own adds and subtracts, within the list every round: unchecked.
            for (const int v : u.adds) {
                Node& n = g_.nodes[static_cast<size_t>(g_.values[static_cast<size_t>(v)].def)];
                if (n.step->stem != "addik" && n.step->stem != "subik") continue;
                Step s = *n.step;
                s.stem = s.stem == "addik" ? "waddik" : "wsubik";
                s.exit = -1;
                g_.ownSteps.push_back(std::move(s));
                n.step = &g_.ownSteps.back();
                if (n.exitState >= 0) {
                    FrameState& old = g_.states[static_cast<size_t>(n.exitState)];
                    old.uses.clear();
                    old.node = -1;
                    n.exitState = -1;
                }
            }
        }
        g_.copiesPropagated = true;
        static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
        if (traced) std::fprintf(stderr, "clean %s: %d list reads and writes checked before the loop at block %d\n", r_.name.c_str(), proven, head);
        return proven;
    }

    // Whether a block's steps write nothing in memory (its tests before a loop).
    bool writesNothing(const Block& b) const {
        for (const int id : b.nodes) {
            const Node& n = g_.nodes[static_cast<size_t>(id)];
            if (n.kind == NodeKind::Phi) continue;
            if (n.kind != NodeKind::Step || n.step == nullptr) return false;
            std::vector<int> reads, writes;
            if (!slotsOf(*n.step, reads, writes) || !writes.empty() || !writesNoField(*n.step)) return false;
        }
        return true;
    }
    int hoistFrom(int head, int entry, const std::vector<int>& latches, const std::vector<char>& in) {
        // What the loop does: the slots it writes in memory; whether it may write a field or change a list (or call).
        std::set<int> written;
        bool fieldsChange = false;
        std::vector<int> body;  // its nodes, in order
        for (const int b : g_.rpo) {
            if (!in[static_cast<size_t>(b)]) continue;
            for (const int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                body.push_back(id);
                if (n.kind != NodeKind::Step || n.step == nullptr) continue;
                if (n.ins >= 0 && r_.ins[static_cast<size_t>(n.ins)].call != nullptr) fieldsChange = true;
                std::vector<int> reads, writes;
                if (!slotsOf(*n.step, reads, writes)) {
                    fieldsChange = true;
                    written.insert(-1);  // (any)
                }
                if (!writesNoField(*n.step)) fieldsChange = true;
                written.insert(writes.begin(), writes.end());
            }
        }
        // The values made in the loop (but those moved out).
        std::vector<char> inside(g_.values.size(), 0);
        for (const int id : body)
            for (const int v : g_.nodes[static_cast<size_t>(id)].defs) inside[static_cast<size_t>(v)] = 1;
        std::vector<int> moving;
        for (const int id : body) {
            Node& n = g_.nodes[static_cast<size_t>(id)];
            if (n.kind != NodeKind::Step || n.step == nullptr || n.defs.size() != 1 || n.jumpState >= 0) continue;
            const Step& s = *n.step;
            if (s.jumpTo >= 0 || s.jumpExit >= 0 || isFlag(n.defs[0])) continue;
            // (Each value it reads made in the way in's block or before it, or by a step moved there.)
            bool fromBefore = true;
            for (const int u : n.uses) {
                const int def = g_.values[static_cast<size_t>(u)].def;
                const int at = def >= 0 ? g_.nodes[static_cast<size_t>(def)].block : -1;
                const bool movedThere = def >= 0 && std::find(moving.begin(), moving.end(), def) != moving.end();
                fromBefore = fromBefore && !inside[static_cast<size_t>(u)] && (movedThere || (at >= 0 && (at == entry || dominates(g_, at, entry))));
            }
            if (!fromBefore) continue;
            const bool leaves = n.exitState >= 0;
            bool may = false;
            // (Not a constant or a move, which cost nothing in the loop and would hold a register through it: gaussian 5% slower.)
            const bool free = s.stem == "setik" || s.stem == "setfk" || s.stem == "movi" || s.stem == "movf";
            if (free) {
                may = false;
            } else if (!leaves && registersAlone(s.stem)) {
                may = true;
            } else if (s.stem == "clsflag" && !leaves) {
                may = written.count(-1) == 0 && written.count(static_cast<int>(s.slot)) == 0;
            } else if (s.stem == "hgetpi" || s.stem == "hgetpf") {
                may = !fieldsChange;
            } else if (s.stem == "getpi" || s.stem == "getpf" || s.stem == "sizew" || wholeRead(s)) {
                may = !fieldsChange && written.count(-1) == 0 && written.count(static_cast<int>(s.slot)) == 0;
            } else if (s.stem == "addi" || s.stem == "subi" || s.stem == "muli" || s.stem == "addik" || s.stem == "subik" || s.stem == "mulik" ||
                       s.stem == "negi") {
                may = true;
            }
            if (!may) continue;
            // (One that may leave: where it runs every time round.)
            if (leaves) {
                bool everyRound = true;
                for (const int l : latches) everyRound = everyRound && dominates(g_, n.block, l);
                if (!everyRound) continue;
            }
            moving.push_back(id);
            inside[static_cast<size_t>(n.defs[0])] = 0;
        }
        if (moving.empty()) return 0;
        const Entry& way = r_.entries[static_cast<size_t>(g_.blocks[static_cast<size_t>(entry)].entry)];
        const Exit* back = nullptr;
        for (const int id : moving) {
            Node& n = g_.nodes[static_cast<size_t>(id)];
            Block& from = g_.blocks[static_cast<size_t>(n.block)];
            std::erase(from.nodes, id);
            g_.blocks[static_cast<size_t>(entry)].nodes.push_back(id);
            n.block = entry;
            n.ins = -1;
            n.at = -1;
            if (n.exitState >= 0) {
                FrameState& old = g_.states[static_cast<size_t>(n.exitState)];  // (left from no node now)
                old.uses.clear();
                old.node = -1;
                if (back == nullptr) {
                    Exit e;
                    e.at = way.at;
                    e.top = way.top;
                    e.miss = true;
                    g_.ownExits.push_back(std::move(e));
                    back = &g_.ownExits.back();
                }
                FrameState fs;
                fs.exit = back;
                fs.node = id;
                g_.states.push_back(std::move(fs));
                n.exitState = static_cast<int>(g_.states.size()) - 1;
            }
        }
        static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
        if (traced) std::fprintf(stderr, "clean %s: %zu steps done before the loop at block %d\n", r_.name.c_str(), moving.size(), head);
        return static_cast<int>(moving.size());
    }

    bool plain(const Node& n) const {
        if (n.kind != NodeKind::Step || n.step == nullptr || n.exitState >= 0 || n.jumpState >= 0) return false;
        const Step& s = *n.step;
        return s.jumpTo < 0 && s.jumpExit < 0 && s.exit < 0 && s.defs.size() == 1 && n.defs.size() == 1;
    }
    bool isFlag(int v) const {
        const Reg& reg = g_.values[static_cast<size_t>(v)].reg;
        return reg.slot == r_.flagSlot && reg.cls == Int;
    }
    // The constant a value is (setik, setfk), or false.
    bool constant(int v, int64_t& i, double& f, bool& isFloat) const {
        const int def = g_.values[static_cast<size_t>(v)].def;
        if (def < 0) return false;
        const Node& n = g_.nodes[static_cast<size_t>(def)];
        if (n.kind != NodeKind::Step || n.step == nullptr || !n.uses.empty()) return false;
        if (n.step->stem == "setik") {
            i = n.step->ki;
            isFloat = false;
            return true;
        }
        if (n.step->stem == "setfk") {
            f = n.step->kf;
            isFloat = true;
            return true;
        }
        return false;
    }
    // Node `id` made a float constant.
    void makeConstant(int id, double value) {
        Node& n = g_.nodes[static_cast<size_t>(id)];
        Step s;
        s.stem = "setfk";
        s.kf = value;
        s.named = {n.step->defs[0]};
        s.defs = {n.step->defs[0]};
        g_.ownSteps.push_back(std::move(s));
        n.step = &g_.ownSteps.back();
        n.uses.clear();
    }
    // A float step worked out where what it reads is constant: true where it was.
    bool fold(int id) {
        Node& n = g_.nodes[static_cast<size_t>(id)];
        const std::string stem = n.step->stem;
        int64_t i = 0;
        double a = 0, b = 0;
        bool fa = false, fb = false;
        if (stem == "cvtif" && n.uses.size() == 1 && constant(n.uses[0], i, a, fa) && !fa) {
            makeConstant(id, static_cast<double>(i));
            return true;
        }
        const bool two = stem == "addf" || stem == "subf" || stem == "mulf";
        if (two && n.uses.size() == 2 && constant(n.uses[0], i, a, fa) && fa && constant(n.uses[1], i, b, fb) && fb) {
            makeConstant(id, stem == "addf" ? a + b : stem == "subf" ? a - b : a * b);
            return true;
        }
        const bool withK = stem == "addfk" || stem == "subfk" || stem == "mulfk";
        if (withK && n.uses.size() == 1 && constant(n.uses[0], i, a, fa) && fa) {
            const double k = n.step->kf;
            makeConstant(id, stem == "addfk" ? a + k : stem == "subfk" ? a - k : a * k);
            return true;
        }
        return false;
    }

    // Each step of registers alone that one dominating it does with the same values: its value that one's.
    int numberValues() {
        using Key = std::tuple<std::string, int64_t, uint64_t, int64_t, int64_t, std::vector<int>>;
        std::map<Key, std::vector<std::pair<int, int>>> seen;  // -> (value, block)
        std::vector<int> same(g_.values.size());
        for (size_t v = 0; v < same.size(); v++) same[v] = static_cast<int>(v);
        std::vector<char> gone(g_.nodes.size(), 0);
        int left = 0;
        for (const int b : g_.rpo) {
            for (const int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                Node& n = g_.nodes[static_cast<size_t>(id)];
                for (int& u : n.uses) u = same[static_cast<size_t>(u)];
                // (Not a move: copies are the registers' to leave out, ssa_registers.cpp's propagateCopies; two copies of
                // one value made one gave a checked add the same register twice, which it cannot undo in place: 8% slower.)
                // (Arithmetic that leaves where it does not fit too: done once with these values, it fits, 0.9.50382.)
                const bool checkedOnce = rowsOn() && checkedArithmetic(n);
                if (!checkedOnce && (!plain(n) || !registersAlone(n.step->stem) || isFlag(n.defs[0]) || n.step->stem == "movi" || n.step->stem == "movf")) continue;
                if (!checkedOnce && fold(id)) left++;
                const Step& s = *n.step;
                uint64_t kf = 0;
                std::memcpy(&kf, &s.kf, sizeof kf);
                Key key{s.stem, s.ki, kf, s.slot, s.slot2, n.uses};
                auto& list = seen[key];
                int found = -1;
                for (const auto& [v, where] : list)
                    if (dominates(g_, where, b) && g_.values[static_cast<size_t>(v)].reg.cls == g_.values[static_cast<size_t>(n.defs[0])].reg.cls) found = v;
                if (found >= 0) {
                    same[static_cast<size_t>(n.defs[0])] = found;
                    gone[static_cast<size_t>(id)] = 1;
                    dropState(n);
                    left++;
                } else {
                    list.push_back({n.defs[0], b});
                }
            }
        }
        bool any = false;
        for (char c : gone) any = any || c != 0;
        if (!any) return left;
        for (Node& n : g_.nodes)
            for (int& u : n.uses) u = same[static_cast<size_t>(u)];
        for (FrameState& fs : g_.states)
            for (auto& list : fs.uses)
                for (int& u : list) u = same[static_cast<size_t>(u)];
        for (Block& blk : g_.blocks) std::erase_if(blk.nodes, [&](int id) { return gone[static_cast<size_t>(id)] != 0; });
        g_.copiesPropagated = true;
        return left;
    }

    // Steps of registers alone, and class checks, whose value nothing reads: left out, until none is.
    int dropUnread() {
        int left = 0;
        for (bool again = true; again;) {
            again = false;
            std::vector<int> reads(g_.values.size(), 0);
            for (const Block& blk : g_.blocks)
                for (const int id : blk.nodes)
                    for (const int u : g_.nodes[static_cast<size_t>(id)].uses) reads[static_cast<size_t>(u)]++;
            for (const FrameState& fs : g_.states)
                for (const auto& list : fs.uses)
                    for (const int u : list) reads[static_cast<size_t>(u)]++;
            for (Block& blk : g_.blocks) {
                const size_t before = blk.nodes.size();
                std::erase_if(blk.nodes, [&](int id) {
                    const Node& n = g_.nodes[static_cast<size_t>(id)];
                    if (!plain(n) || (!registersAlone(n.step->stem) && n.step->stem != "clsflag")) return false;
                    return reads[static_cast<size_t>(n.defs[0])] == 0;
                });
                if (blk.nodes.size() != before) {
                    left += static_cast<int>(before - blk.nodes.size());
                    again = true;
                }
            }
        }
        return left;
    }
};

}  // namespace

int cleanGraph(Graph& g) {
    static const bool on = [] {
        const char* asked = std::getenv("WW_CLEAN");
        return asked == nullptr || std::string(asked) != "0";
    }();
    if (!on || g.region == nullptr) return 0;
    static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
    const int left = GraphCleaner(g).run();
    if (traced && left > 0) std::fprintf(stderr, "clean %s: %d nodes left out or worked out\n", g.region->name.c_str(), left);
    return left;
}

}  // namespace ww::native::ssa
