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
#include "native.h"
#include "flat.h"
#include "ssa.h"
#include "ssa_graph.h"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
#include <bit>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ww::native::ssa {

namespace {

// A field read: of which value (-1: one the region holds), by which step's family, and where (the place's
// cache word: the object's layout and the field's place in it; or a held field's own).
using FieldKey = std::tuple<int, std::string, int64_t, int64_t>;

struct Facts {
    FlatMap<int, int> holds;                     // slot -> its value's number
    FlatSet<std::pair<int, int64_t>> classes;  // (value, the global holding the class) checked
    FlatMap<FieldKey, Reg> fields;               // a field read, and the pass's register holding it
    int flag = -1;                               // the slot whose bool the flag's register holds too, -1 none (0.10.00002)
    FlatMap<int, uint32_t> small;                // a value kept in itself (a Color): its type's number
    FlatSet<int> unset;                          // a value copied out of a list (hidxsm) whose item is still as it was then
    FlatMap<int, int64_t> items;                 // a Ref to an item of a list looked at once, in it (hiref): which list, until one may change
    bool operator==(const Facts& o) const { return holds == o.holds && classes == o.classes && fields == o.fields && flag == o.flag && small == o.small && items == o.items && unset == o.unset; }
};

// Steps that write no field of any object and change no list (beside those whose slots are not known).
bool writesNoField(const Step& s) {
    // (Nor changes a list: an item added makes `while (rows.size < n) { rows.add(0.0) }` another size each time round, 0.9.50408.)
    if (s.stem.rfind("push", 0) == 0 || s.stem.rfind("hpush", 0) == 0) return false;
    if (s.stem == "callnat" && reinterpret_cast<const native::NativeStaticCall*>(static_cast<intptr_t>(s.ret))->shortens) return false;  // (0.10.00002)
    static const std::set<std::string> writing = {"setpi", "setpf", "setpv", "setpb", "setpc", "setuv", "hsetpi", "hsetpf", "putp", "boxi", "boxf", "boxc", "boxiv",
                                                  "mkobj", "mkobjat", "mkobjq", "pusho", "boxb", "mkbox", "mkvalat", "plcat", "plcmk", "setplacev",
                                                  "boxq", "boxm", "boxn", "dstq", "dstm", "dstn", "itmsq", "itmsm", "itmsn", "mkdest", "dsti", "dstf", "dstb", "dsts", "boxs", "setitem", "itmsi", "itmsb", "itmsf", "itmss", "setplaceref", "inlsi", "inlsb", "inlsf", "inlss"};
    return writing.count(s.stem) == 0;
}
// Steps that read their one slot by `slot` alone, which may read another slot holding the same value.
bool readsSlotOnly(const Step& s) {
    return s.stem == "clsflag" || s.stem == "getpi" || s.stem == "getpf" || s.stem == "notnull" || s.stem == "isnull";
}
// A Float4, a Float2 or a mask read whole (0.9.50408): what its slot holds, by its class.
bool wholeRead(const Step& s) { return s.stem == "valpq" || s.stem == "valpm" || s.stem == "valpn"; }
// A field of a value of a value type read, one kept in the value itself or not.
bool readsSmall(const Step& s) { return s.stem == "valpb" || s.stem == "valph" || s.stem == "valpw" || s.stem == "valpi" || s.stem == "valpf" || s.stem == "valps"; }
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

bool registersAlone(const std::string& stem);
// Steps that leave the items of every list as they are, for certain.
bool keepsItems(const Step& s) {
    static const std::set<std::string_view> also = {"copyslot", "mksm", "putsm", "chkcl", "hplacei", "hiref", "getg", "clsflag", "keepl", "isnull", "notnull", "notflag", "noflag", "loadflag", "nullslot",
                                                    "poisonslot", "settrue", "setfalse", "setnull", "packb", "absi", "negi", "inci", "deci", "floori", "ceili", "roundi", "cvtfi", "hsizew", "sizew", "addi", "subi",
                                                    "muli", "addik", "addikr", "subik", "subikr", "mulik", "mulikr", "divi", "divik", "modi", "modik", "jump", "jfalse", "jtrue", "hldsm"};
    if (registersAlone(s.stem) || also.count(s.stem) != 0) return true;
    static const char* const starts[] = {"hidx", "valp", "hvalp", "load", "store", "home", "chk", "hchk", "jn", "jlt", "jle", "jgt", "jge", "jeq", "look"};
    for (const char* const p : starts)
        if (s.stem.rfind(p, 0) == 0) return true;
    return false;
}

class Cleaner {
public:
    explicit Cleaner(Region& r) : r_(r) {}

    int run() {
        if (r_.ins.empty()) return 0;
        threadJumps();
        if (!follow()) return 0;
        int left = answer();
        left += keepSmall();
        left += dropCopies();
        left += dropBools();
        return left;
    }

private:
    Region& r_;
    std::vector<Facts> in_;
    std::vector<bool> reached_;
    // The instructions something new has come to since follow() last walked them: the others would give on what they gave before.
    std::vector<bool> again_;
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
        st.small.erase(v);
        st.unset.erase(v);
        st.items.erase(v);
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
        const int flag = st.flag;
        if (s.stem == "copyslot") {
            if (flag == static_cast<int>(s.slot)) st.flag = -1;
            const int v = valueAt(st, i, k, static_cast<int>(s.slot2));
            st.holds[static_cast<int>(s.slot)] = v;
            return;
        }
        std::vector<int> reads, writes;
        if (!slotsOf(s, reads, writes)) {
            st = Facts{};
            return;
        }
        // (The flag: what is stored from it or loaded into it, until it or the slot is written.)
        const Reg flagReg{r_.flagSlot, Int};
        const bool calls = s.stem.rfind("callnat", 0) == 0 || s.stem.rfind("ncall", 0) == 0 || s.stem.rfind("inl", 0) == 0;
        if (s.stem == "storeb" || s.stem == "loadflag") st.flag = static_cast<int>(s.slot);
        else if (calls || std::find(s.defs.begin(), s.defs.end(), flagReg) != s.defs.end() || std::find(writes.begin(), writes.end(), flag) != writes.end()) st.flag = -1;
        FieldKey key;
        int value = -1;
        const bool field = readsHeld(s) ? (value = valueAt(st, i, k, static_cast<int>(s.slot)), fieldKey(s, value, key))
                                                                    : fieldKey(s, -1, key);
        if (!writesNoField(s)) st.fields.clear(), st.items.clear();
        if (calls) st.items.clear();
        if (calls || !keepsItems(s)) st.unset.clear();
        for (const int w : writes) st.holds[w] = fresh(st, i, k, w);
        if (s.stem == "hiref" && writes.size() == 1) st.items[st.holds[writes[0]]] = s.slot;
        // (A colour copied out of a list, or made of its parts.)
        if ((s.stem == "hidxsm" || s.stem == "mksm") && writes.size() == 1) st.small[st.holds[writes[0]]] = static_cast<uint32_t>(static_cast<uint64_t>(s.slot2) >> 32);
        if (s.stem == "hidxsm" && writes.size() == 1) st.unset.insert(st.holds[writes[0]]);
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
            again_[k] = true;
            changed = true;
            return;
        }
        // (What does not hold of both taken out.)
        Facts& now = in_[k];
        bool less = false;
        if (now.flag != st.flag && now.flag != -1) now.flag = -1, less = true;
        auto keep = [&less](auto& all, auto&& holds) {
            for (auto it = all.begin(); it != all.end();) {
                if (holds(*it)) ++it;
                else it = all.erase(it), less = true;
            }
        };
        auto same = [](const auto& there) {
            return [&there](const auto& e) {
                const auto o = there.find(e.first);
                return o != there.end() && o->second == e.second;
            };
        };
        keep(now.holds, same(st.holds));
        keep(now.classes, [&](const auto& c) { return st.classes.count(c) != 0; });
        keep(now.fields, same(st.fields));
        keep(now.small, same(st.small));
        keep(now.unset, [&](int v) { return st.unset.count(v) != 0; });
        keep(now.items, same(st.items));
        if (less) {
            again_[k] = true;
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
            // (In place: copied for each step, they were a tenth of the time making a region took, 0.10.00058.)
            Facts& after = st;
            transfer(after, i, k, s);
            if (s.jumpTo >= 0) jumpTo_(s.jumpTo, after);
            // On past a jump on a class check's answer, not taken: of that class.
            if (s.stem == "jfalse" && wasChecked >= 0 && s.uses.size() == 1 && s.uses[0] == checkFlag) {
                bool same = false;
                for (const auto& [slot, v] : after.holds) same = same || v == wasChecked;
                if (same) after.classes.insert({wasChecked, checkedClass});
            }
        }
        each(-1, st);
        if (x.fallExit < 0 && x.fallsThrough && i + 1 < static_cast<int>(r_.ins.size())) jumpTo_(i + 1, st);
    }
    // On to instruction `to` with what is known: met there while following (afterwards nothing).
    bool following_ = false, changed_ = false;
    void jumpTo_(int to, const Facts& st) {
        if (following_ && to >= 0 && to < static_cast<int>(r_.ins.size())) meet(to, st, changed_);
    }

    // A jump on a bool to a jump on the same one (`a and b`, whose first answer jumps to where the whole is asked): on to where that one
    // goes, so that each comparison is a jump of its own (jumpOnComparisons), its answer never made. WW_JUMPS_TWICE=1: as before.
    void threadJumps() {
        static const bool twice = std::getenv("WW_JUMPS_TWICE") != nullptr;
        if (twice) return;
        const int n = static_cast<int>(r_.ins.size());
        for (int i = 0; i < n; i++) {
            if (!at(i).known) continue;
            for (Step& s : at(i).steps) {
                for (int hops = 0; hops < 8; hops++) {
                    if ((s.stem != "jfalse" && s.stem != "jtrue") || s.uses.size() != 1 || s.jumpTo < 0 || s.jumpTo >= n || s.pastTest || s.jumpTo == i) break;
                    const Instruction& to = at(s.jumpTo);
                    if (!to.known || to.call != nullptr || to.steps.empty()) break;
                    const Step& next = to.steps[0];
                    if ((next.stem != "jfalse" && next.stem != "jtrue") || next.uses.size() != 1 || !(next.uses[0] == s.uses[0])) break;
                    if (next.stem != s.stem) {  // (not taken there: past it)
                        if (to.steps.size() > 1) s.pastTest = true;
                        else if (to.fallsThrough && to.fallExit < 0 && s.jumpTo + 1 < n) s.jumpTo++;
                        else break;
                    } else if (next.jumpTo >= 0) {
                        s.pastTest = next.pastTest;
                        s.jumpTo = next.jumpTo;
                    } else if (next.jumpExit >= 0) {
                        Exit out = to.exits[static_cast<size_t>(next.jumpExit)];
                        at(i).exits.push_back(std::move(out));
                        s.jumpExit = static_cast<int>(at(i).exits.size()) - 1;
                        s.jumpTo = -1;
                    } else {
                        break;
                    }
                }
            }
        }
    }

    bool follow() {
        in_.assign(r_.ins.size(), Facts{});
        reached_.assign(r_.ins.size(), false);
        again_.assign(r_.ins.size(), false);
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
                if (!at(i).known || !again_[static_cast<size_t>(i)]) continue;
                again_[static_cast<size_t>(i)] = false;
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
        std::vector<std::pair<int, int>> loaded;    // loads of a bool the flag holds
        std::vector<std::pair<int, int>> whole;     // keepl of a value kept in itself: it is its own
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
                const Facts& st = before;
                // (A bool just stored from the flag: `a or b`, whose answer is stored on each way and loaded where they meet, 12 instructions
                // each. WW_FLAG_AGAIN=1: loaded, as before.)
                static const bool flagAgain = std::getenv("WW_FLAG_AGAIN") != nullptr;
                // (A value kept in itself, known to be: its kind and type looked at no more. WW_SMALL_AGAIN=1: as before.)
                static const bool smallAgain = std::getenv("WW_SMALL_AGAIN") != nullptr;
                if (s.stem == "keepl" || s.stem == "hsetsm" || s.stem.rfind("hvalp", 0) == 0 || readsSmall(s)) {
                    const auto h = st.holds.find(static_cast<int>(s.stem == "hsetsm" ? s.slot2 & 0xFFFFFF : s.slot));
                    const auto known = h == st.holds.end() ? st.small.end() : st.small.find(h->second);
                    const auto item = h == st.holds.end() ? st.items.end() : st.items.find(h->second);
                    if (!smallAgain && item != st.items.end() && s.stem == "keepl") whole.push_back({i, k});
                    else if (!smallAgain && item != st.items.end() && s.stem.rfind("hvalp", 0) == 0 && s.ki == item->second) x.steps[static_cast<size_t>(k)].sure = true;
                    if (s.stem.rfind("hvalp", 0) == 0) return;
                    if (!smallAgain && known != st.small.end()) {
                        if (s.stem == "keepl") whole.push_back({i, k});
                        else if (known->second == static_cast<uint32_t>(static_cast<uint64_t>(s.slot2) >> 32)) x.steps[static_cast<size_t>(k)].sure = true;
                    }
                    return;
                }
                if (s.stem == "loadflag") {
                    if (!flagAgain && st.flag >= 0 && st.flag == static_cast<int>(s.slot) && s.jumpTo < 0 && s.jumpExit < 0) loaded.push_back({i, k});
                    return;
                }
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
        for (const auto& [i, k] : loaded) byIns[i].push_back({k, 0});
        for (const auto& [i, k] : whole) byIns[i].push_back({k, 0});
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
            Many<Step> steps;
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
    // made at (`exits`). With `flag` a bool stored from the flag: read by nothing, and made at a way out where the flag still holds it.
    bool unread(int i, int k, int d, int s, std::vector<std::pair<int, int>>& redirect, std::set<std::pair<int, int>>& exits, bool flag = false) {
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
            if (writing || (flag ? st.flag != d : s >= ex.top || !same(st, d, s))) return why(__LINE__);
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
                if (flag || !readsSlotOnly(t) || t.slot != d || !same(st, d, s)) return why(__LINE__);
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

    // ---- Small values (a Color) in registers (0.10.00014) ----

    // A value of eight bytes or fewer copied out of a list (hidxsm) or made (mksm) into a slot, then read a part at a time or set in a list: its
    // slot written for nothing but the ways out. Here it is a register of the pass's own, or, copied out of an item nothing changes before the
    // last read of it, that item: its index checked once, each part read where it is. A way out where the VM would see a slot holding it puts it
    // there first (putsm, which never leaves). A Ref to an item (hiref) whose parts are read is no slot either: its index alone, while the list
    // itself is as it was, the item read as it is then. Followed from where it is made through every slot it is copied to; any step not known that reads
    // one, or a place it is come to from elsewhere too, and it is as it was. WW_SMALL_IN_SLOTS=1: all as before; WW_TRACE_CLEAN: why.
    struct Small {
        std::vector<std::pair<int, int>> copies, reads, sets;
        std::vector<std::tuple<int, int, int, int>> outs;  // (instruction, its step or -1 its end, 0 its exit or 1 its jump's, the slot)
        bool whole = true;                                 // the item as it was at each of them
    };
    // Every use of value `v`, put in slot `d` by step k of instruction i: false where one is not known.
    bool followSmall(int i, int k, int d, int v, bool place, bool ref, Small& found) {
        std::set<std::tuple<int, int, int>> seen;
        std::vector<std::tuple<int, int, int>> work{{i, k + 1, d}};
        const auto why = [&](int j, int line, const std::string& step = "") {
            static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
            if (traced) std::fprintf(stderr, "clean %s: the small value of %s at %u stays in its slot %d (%d, at %u: %s)\n", r_.name.c_str(), at(i).steps[static_cast<size_t>(k)].stem.c_str(), at(i).at, d, line, at(j).at, step.c_str());
            return false;
        };
        while (!work.empty()) {
            const auto [j, m, e] = work.back();
            work.pop_back();
            if (j < 0 || j >= static_cast<int>(r_.ins.size()) || !seen.insert({j, m, e}).second) continue;
            const Instruction& x = at(j);
            if (!x.known || before_[static_cast<size_t>(j)].empty() || x.call != nullptr) return why(j, __LINE__);
            const Facts& st = before_[static_cast<size_t>(j)][std::min(static_cast<size_t>(m), x.steps.size())];
            const auto h = st.holds.find(e);
            const bool has = h != st.holds.end() && h->second == v, asItWas = ref ? st.items.count(v) != 0 : st.unset.count(v) != 0;
            // A way out: whether what it writes back, the VM or the way back in may read the slot.
            const auto out = [&](int step, int which, int number, bool writing) {
                const Exit& ex = x.exits[static_cast<size_t>(number)];
                if (ex.leaves != nullptr) return why(j, __LINE__);
                bool wanted = ex.toEntry >= 0 || e < ex.top;
                for (const Step& store : ex.stores) {
                    std::vector<int> reads, writes;
                    if (!slotsOf(store, reads, writes)) return why(j, __LINE__);
                    if (std::find(reads.begin(), reads.end(), e) != reads.end()) {
                        wanted = true;
                        break;
                    }
                    if (std::find(writes.begin(), writes.end(), e) != writes.end()) {
                        wanted = false;
                        break;
                    }
                }
                if (!wanted) return true;
                if (!has || writing || (ref && !asItWas)) return why(j, __LINE__);
                found.whole = found.whole && asItWas;
                found.outs.push_back({j, step, which, e});
                return true;
            };
            if (m >= static_cast<int>(x.steps.size())) {
                if (x.fallExit >= 0) {
                    if (!out(-1, 0, x.fallExit, false)) return false;
                } else if (x.fallsThrough) {
                    work.push_back({j + 1, 0, e});
                }
                continue;
            }
            const Step& t = x.steps[static_cast<size_t>(m)];
            std::vector<int> reads, writes;
            if (!slotsOf(t, reads, writes)) return why(j, __LINE__);
            const bool writesIt = std::find(writes.begin(), writes.end(), e) != writes.end();
            if (std::find(reads.begin(), reads.end(), e) != reads.end()) {
                if (!has || place) return why(j, __LINE__);
                if (t.stem == "copyslot" && t.slot2 == e && t.slot != e && t.exit < 0 && t.jumpExit < 0) {
                    found.copies.push_back({j, m});
                    work.push_back({j, m + 1, static_cast<int>(t.slot)});
                } else if (ref) {
                    static const std::set<std::string_view> parts{"hvalpb", "hvalpi", "hvalpf", "hvalps"};
                    if (parts.count(t.stem) == 0 || !t.sure || t.slot != e || t.ki != at(i).steps[static_cast<size_t>(k)].slot || !asItWas) return why(j, __LINE__, t.stem);
                    found.reads.push_back({j, m});
                } else if (readsSmall(t) && t.sure && t.slot == e && (t.stem == "valpb" || t.stem == "valpi" || t.stem == "valpf" || t.stem == "valps")) {
                    found.reads.push_back({j, m});
                } else if (t.stem == "hsetsm" && t.sure && registerSize((t.slot2 >> 24) & 0xFF) && t.ki <= INT32_MAX) {
                    found.sets.push_back({j, m});
                } else {
                    return why(j, __LINE__, t.stem + (t.sure ? ", sure" : ""));
                }
                found.whole = found.whole && (t.stem == "copyslot" || asItWas);
            }
            if (t.exit >= 0 && !out(m, 0, t.exit, writesIt)) return false;
            if (t.jumpExit >= 0 && !out(m, 1, t.jumpExit, writesIt)) return false;
            if (writesIt) continue;
            if (t.jumpTo >= 0) work.push_back({t.jumpTo, t.pastTest ? 1 : 0, e});
            work.push_back({j, m + 1, e});
        }
        return true;
    }
    static bool registerSize(int64_t n) { return n == 1 || n == 2 || n == 4 || n == 8; }
    static Step step(const char* stem, Few<Reg> named, Few<Reg> uses, Few<Reg> defs, int64_t ki, int64_t slot, int64_t slot2) {
        Step s;
        s.stem = stem;
        s.named = std::move(named), s.uses = std::move(uses), s.defs = std::move(defs);
        s.ki = ki, s.slot = slot, s.slot2 = slot2;
        return s;
    }

    int keepSmall() {
        static const bool off = std::getenv("WW_SMALL_IN_SLOTS") != nullptr;
        if (off) return 0;
        bool any = false;
        for (const Instruction& x : r_.ins)
            for (const Step& s : x.steps) any = any || (x.known && (s.stem == "hidxsm" || s.stem == "mksm" || s.stem == "hiref"));
        if (!any) return 0;
        knownBefore();
        std::map<std::pair<int, int>, std::vector<Step>> instead;            // a step -> those in its place
        std::map<std::tuple<int, int, int>, std::vector<Step>> before;       // a way out -> what is put in slots first
        int kept = 0;
        for (int i = 0; i < static_cast<int>(r_.ins.size()); i++) {
            if (!at(i).known || before_[static_cast<size_t>(i)].empty()) continue;
            for (int k = 0; k < static_cast<int>(at(i).steps.size()); k++) {
                const Step s = at(i).steps[static_cast<size_t>(k)];
                const bool copied = s.stem == "hidxsm", made = s.stem == "mksm", place = s.stem == "hplacei", ref = s.stem == "hiref";
                if ((!copied && !made && !place && !ref) || s.named.size() != 1 || s.jumpTo >= 0 || s.jumpExit >= 0) continue;
                if (copied && (!registerSize(s.slot2 & 0xFF) || s.ki < 1 || s.ki > INT32_MAX)) continue;
                std::vector<int> reads, writes;
                if (!slotsOf(s, reads, writes) || writes.size() != 1) continue;
                const Facts& after = before_[static_cast<size_t>(i)][static_cast<size_t>(k) + 1];
                const auto h = after.holds.find(writes[0]);
                if (h == after.holds.end()) continue;
                Small found;
                if (!followSmall(i, k, writes[0], h->second, place, ref, found) || (ref && found.reads.empty())) continue;
                kept++;
                const Reg own{nextOwn_--, Int};  // the value, or the index of its item
                const auto putBefore = [&](const Step& put, int where) {
                    for (const auto& [j, m, which, e] : found.outs) {
                        Step p = put;
                        if (place || ref) p.slot2 = e;
                        else p.slot2 = where < 0 ? static_cast<int64_t>(static_cast<uint64_t>(put.slot2) | static_cast<uint64_t>(e)) : put.slot2 | static_cast<int64_t>(e) << 8;
                        before[{j, m, which}].push_back(p);
                    }
                };
                std::vector<Step>& here = instead[{i, k}];
                if (place) {
                    // (A place at an item for a value that is not made there: the check alone, and the place where the VM may ask for it.)
                    if (found.outs.empty()) continue;  // (nothing: the step that sets the item checks it)
                    Step check = step("hchkat", {s.named[0]}, {s.named[0]}, {}, 0, s.slot, 2);
                    check.exit = s.exit;
                    here.push_back(check);
                    here.push_back(move(own, s.named[0]));
                    Step put = step("hplacei", {own}, {own}, {}, s.ki, s.slot, 0);
                    put.proven = true;
                    putBefore(put, -1);
                    continue;
                }
                if (ref) {
                    Step check = step("hchkat", {s.named[0]}, {s.named[0]}, {}, 0, s.slot, 1);
                    check.exit = s.exit;
                    here.push_back(check);
                    here.push_back(move(own, s.named[0]));
                    for (const auto& [j, m] : found.copies) instead[{j, m}];
                    for (const auto& [j, m] : found.reads) {
                        const Step& t = at(j).steps[static_cast<size_t>(m)];
                        const uint64_t what = static_cast<uint64_t>(t.slot2);
                        Step part = step(t.stem == "hvalpb" ? "hidxpb" : t.stem == "hvalpi" ? "hidxpi" : t.stem == "hvalpf" ? "hidxpf" : "hidxps", {t.named[0], own}, {own}, {t.named[0]}, 0, s.slot,
                                         static_cast<int64_t>((what >> 16 & 0xFFFF) << 32 | (what & 0xFFFF)));
                        part.proven = true;
                        instead[{j, m}].push_back(part);
                    }
                    Step put = step("hiref", {own}, {own}, {}, s.ki, s.slot, 0);
                    put.proven = true;
                    putBefore(put, -1);
                    continue;
                }
                const uint64_t id = static_cast<uint64_t>(s.slot2) >> 32;
                const bool where = copied && found.whole && !found.reads.empty();  // (each part read in the item itself)
                bool registers = true;  // (a float's bits are asked of no whole number's register)
                for (const auto& [j, m] : found.reads) {
                    const std::string& t = at(j).steps[static_cast<size_t>(m)].stem;
                    registers = registers && (t == "valpb" || t == "valpi");
                }
                if (!where && !registers) {
                    kept--;
                    instead.erase({i, k});
                    continue;
                }
                for (const auto& [j, m] : found.copies) instead[{j, m}];
                if (where) {
                    Step check = step("hchkat", {s.named[0]}, {s.named[0]}, {}, 0, s.slot, 1);
                    check.exit = s.exit;
                    here.push_back(check);
                    here.push_back(move(own, s.named[0]));
                } else if (copied) {
                    Step load = step("hldsm", {own, s.named[0]}, {s.named[0]}, {own}, s.ki, s.slot, s.slot2 & 0xFF);
                    load.exit = s.exit;
                    here.push_back(load);
                } else {
                    Step check = step("chkcl", {}, {}, {}, s.ki, s.slot, 0);
                    check.exit = s.exit;
                    here.push_back(check);
                    here.push_back(move(own, s.named[0]));
                }
                for (const auto& [j, m] : found.reads) {
                    const Step& t = at(j).steps[static_cast<size_t>(m)];
                    std::vector<Step>& now = instead[{j, m}];
                    const Reg to = t.named[0];
                    const int64_t offset = t.slot2 & 0xFFFFFFFF;
                    if (where) {
                        Step part = step(t.stem == "valpb" ? "hidxpb" : t.stem == "valpi" ? "hidxpi" : t.stem == "valpf" ? "hidxpf" : "hidxps", {to, own}, {own}, {to}, 0, s.slot,
                                         s.ki << 32 | offset);
                        part.proven = true;
                        now.push_back(part);
                    } else if (t.stem == "valpi") {
                        now.push_back(move(to, own));
                    } else {
                        if (offset > 0) now.push_back(step("ushrik", {to, own}, {own}, {to}, 8 * offset, 0, 0));
                        now.push_back(step("andik", {to, offset > 0 ? to : own}, {offset > 0 ? to : own}, {to}, 255, 0, 0));
                    }
                }
                for (const auto& [j, m] : found.sets) {
                    const Step& t = at(j).steps[static_cast<size_t>(m)];
                    std::vector<Step>& now = instead[{j, m}];
                    Reg value = own;
                    if (where) {
                        value = Reg{nextOwn_--, Int};
                        Step load = step("hldsm", {value, own}, {own}, {value}, s.ki, s.slot, s.slot2 & 0xFF);
                        load.proven = true;
                        now.push_back(load);
                    }
                    Step set = step("hstsm", {value, t.named[0]}, {value, t.named[0]}, {}, t.ki, t.slot, (t.slot2 >> 24) & 0xFF);
                    set.exit = t.exit;
                    now.push_back(set);
                }
                if (where) {
                    Step put = step("hidxsm", {own}, {own}, {}, s.ki, s.slot, static_cast<int64_t>(id << 32) | (s.slot2 & 0xFF));
                    put.proven = true;
                    putBefore(put, 0);
                } else {
                    putBefore(step("putsm", {own}, {own}, {}, 0, -1, static_cast<int64_t>(id << 32)), -1);
                }
            }
        }
        // The ways out first, each step's its own (others of the instruction may leave by the same one, before the value is there).
        for (const auto& [out, puts] : before) {
            const auto& [j, m, which] = out;
            Instruction& x = at(j);
            int number = m < 0 ? x.fallExit : which == 0 ? x.steps[static_cast<size_t>(m)].exit : x.steps[static_cast<size_t>(m)].jumpExit;
            Exit ex = x.exits[static_cast<size_t>(number)];
            for (const Step& p : puts) ex.stores.insert(ex.stores.begin(), p);
            x.exits.push_back(std::move(ex));
            number = static_cast<int>(x.exits.size()) - 1;
            if (m < 0) {
                x.fallExit = number;
                continue;
            }
            Step& s = x.steps[static_cast<size_t>(m)];
            const int was = which == 0 ? s.exit : s.jumpExit;
            (which == 0 ? s.exit : s.jumpExit) = number;
            if (const auto now = instead.find({j, m}); now != instead.end() && which == 0)
                for (Step& t : now->second)
                    if (t.exit == was) t.exit = number;
        }
        for (auto it = instead.rbegin(); it != instead.rend(); ++it) {  // (each instruction's last first)
            Many<Step>& steps = at(it->first.first).steps;
            const auto place = steps.begin() + it->first.second;
            steps.erase(place);
            steps.insert(steps.begin() + it->first.second, it->second.begin(), it->second.end());
        }
        static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
        if (traced && kept > 0) std::fprintf(stderr, "clean %s: %d small values kept in registers or read where they are\n", r_.name.c_str(), kept);
        return kept;
    }

    // Bools stored from the flag that nothing reads then (0.10.00002).
    int dropBools() {
        knownBefore();
        int left = 0;
        for (int i = 0; i < static_cast<int>(r_.ins.size()); i++) {
            for (int k = 0; k < static_cast<int>(at(i).steps.size()); k++) {
                if (!at(i).known || before_[static_cast<size_t>(i)].empty()) break;
                const Step c = at(i).steps[static_cast<size_t>(k)];
                if (c.stem != "storeb" || c.exit >= 0 || c.jumpExit >= 0 || c.jumpTo >= 0) continue;
                const int d = static_cast<int>(c.slot);
                std::vector<std::pair<int, int>> redirect;
                std::set<std::pair<int, int>> exits;
                if (!unread(i, k, d, -2, redirect, exits, true)) continue;
                for (const auto& [j, e] : exits) {
                    auto& stores = at(j).exits[static_cast<size_t>(e)].stores;
                    if (std::none_of(stores.begin(), stores.end(), [&](const Step& x) { return x.stem == "storeb" && x.slot == d; })) stores.push_back(c);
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
        "shli",  "shri",  "ushri", "ushr32", "waddi", "wsubi", "wmuli", "waddik", "wsubik", "wmulik", "addwi", "addwik", "mini", "maxi", "wnegi", "pickltk", "pickeqk", "pickf",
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
        left += jumpOnComparisons();
        left += hoist();
        left += checkRows();
        left += dropAsked();
        if (const int fit = uncheckFitting(); fit > 0) left += fit + dropUnread();  // (an addition kept only for its check)
        left += choose();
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

    // The range of each whole number value, and a checked add, subtract or multiply whose result is then known to fit made the wrapping one, its
    // way out dropped. Known (0.10.00002): a constant, a size, an item of a list of 16- or 32-bit numbers, a masked, shifted or divided number, what
    // is made of those; round a loop too, a phi's what comes to it, worked out until it holds; less by the comparisons and the checked
    // indexes on the way to where it is read. What a loop counts by a constant has gone round kRoundsAtMost times at most (a year, a round each
    // cycle), whatever its end is. WW_FITS=0: none; WW_FITS=1: as before, no loop's phis, comparisons, items nor numbers of two values.
    using Wide = __int128;  // (worked with alone, never kept: memory of new's is at 8 bytes, not 16)
    struct Range {
        int64_t lo = 1, hi = 0;  // (as made: nothing comes here)
        bool none() const { return lo > hi; }
        bool operator==(const Range&) const = default;
    };
    static constexpr int64_t kLeast = INT64_MIN, kMostInt = INT64_MAX, kSizeAtMost = int64_t{1} << 56, kRoundsAtMost = int64_t{1} << 57;
    // Two bounds worked out: as they are where both fit, else any (`fitting`); or each brought to what fits (`within`).
    static Range fitting(Wide lo, Wide hi) { return lo < kLeast || hi > kMostInt ? kAny : Range{static_cast<int64_t>(lo), static_cast<int64_t>(hi)}; }
    static int64_t within(Wide x) { return static_cast<int64_t>(std::clamp<Wide>(x, kLeast, kMostInt)); }
    static constexpr Range kAny{kLeast, kMostInt};
    enum class Does : uint8_t { Other, Constant, Copy, Mask, UnsignedRight, Right, Divide, Rest, Neg, Size, Part, Item16, Item16u, Item32, Item32u, Few, AddK, SubK, MulK, Add, Sub, Mul, Up, Down, Least, Most };
    struct Fact {  // a value beside another (or a constant), from a place on
        int block = -1;
        size_t pos = 0;  // (after this node of it; 0: from its start)
        char is = 0;     // '<', '>', '=': at most, at least, equal to
        int other = -1;
        int64_t k = 0;   // (added to the other, or by itself)
    };
    static Does doesOf(const std::string& s) {
        static const std::unordered_map<std::string_view, Does> all = {
            {"setik", Does::Constant}, {"movi", Does::Copy}, {"andik", Does::Mask}, {"ushrik", Does::UnsignedRight}, {"shrik", Does::Right}, {"divik", Does::Divide},
            {"modik", Does::Rest}, {"negi", Does::Neg}, {"wnegi", Does::Neg}, {"sizew", Does::Size}, {"hsizew", Does::Size}, {"valpb", Does::Part}, {"hvalpb", Does::Part}, {"hidxpb", Does::Part}, {"hidxn16s", Does::Item16}, {"hidxnk16s", Does::Item16}, {"hidxn16u", Does::Item16u},
            {"hidxnk16u", Does::Item16u}, {"hidxn32s", Does::Item32}, {"hidxnk32s", Does::Item32}, {"hidxo32", Does::Item32}, {"hidxn32u", Does::Item32u},
            {"hidxnk32u", Does::Item32u}, {"lzcnti", Does::Few}, {"tzcnti", Does::Few}, {"popcnti", Does::Few}, {"addik", Does::AddK}, {"waddik", Does::AddK},
            {"addwik", Does::AddK}, {"subik", Does::SubK}, {"wsubik", Does::SubK}, {"mulik", Does::MulK}, {"wmulik", Does::MulK}, {"addi", Does::Add}, {"waddi", Does::Add},
            {"addwi", Does::Add}, {"subi", Does::Sub}, {"wsubi", Does::Sub}, {"muli", Does::Mul}, {"wmuli", Does::Mul}, {"inci", Does::Up}, {"deci", Does::Down},
            {"mini", Does::Least}, {"maxi", Does::Most}};
        const auto found = all.find(s);
        return found == all.end() ? Does::Other : found->second;
    }
    // What a jump on a comparison says: of its first value beside its second (or its constant), where it jumps; '!' (not equal) says nothing.
    static char saysOf(const std::string& s, bool& constant) {
        size_t at = s.rfind("loop", 0) == 0 ? 4 : s.size() == 5 && s[0] == 'j' ? 1 : s.size() == 6 && s[0] == 'j' && s[1] == 'n' ? 2 : 0;
        if (at == 0 || s.size() != at + 4 || s[at + 2] != 'i' || (s[at + 3] != 'i' && s[at + 3] != 'k')) return 0;
        constant = s[at + 3] == 'k';
        const std::string_view op = std::string_view(s).substr(at, 2);
        char c = op == "lt" ? '<' : op == "le" ? 'l' : op == "gt" ? '>' : op == "ge" ? 'g' : op == "eq" ? '=' : op == "ne" ? '!' : 0;
        return at == 2 && c != 0 ? otherwiseOf(c) : c;
    }
    static char otherwiseOf(char c) { return c == '<' ? 'g' : c == 'l' ? '>' : c == '>' ? 'l' : c == 'g' ? '<' : c == '=' ? '!' : '='; }

    int uncheckFitting() {
        static const int way = [] {
            const char* asked = std::getenv("WW_FITS");
            return asked == nullptr ? 3 : std::atoi(asked);
        }();
        if (way == 0) return 0;
        const bool whole = way != 1;
        // (A value's one-byte field is 0 to 255, 0.10.00014: a share of two of them, (a * b + 127) / 255, neither overflows nor is less than 0 nor
        // needs its answer looked at before it is made a byte. WW_FITS=2: as before.)
        const bool parts = way != 1 && way != 2;
        // The nodes that say anything of a whole number, in the order the code runs, and whether there is anything to win.
        struct Item {
            int id;
            size_t pos;
            Does does;
        };
        std::vector<Item> items;
        int toWin = 0;
        // (Of a row checked at both its ends, checkRows, the check at its low end: for nothing where its index is known not to be below it.)
        const auto twin = [&](const std::vector<int>& nodes, size_t k) {
            if (k + 1 >= nodes.size()) return false;
            const Node& n = g_.nodes[static_cast<size_t>(nodes[k])];
            const Node& next = g_.nodes[static_cast<size_t>(nodes[k + 1])];
            return n.kind == NodeKind::Step && next.kind == NodeKind::Step && n.step != nullptr && next.step != nullptr && n.step->stem == "hchkat" && next.step->stem == "hchkat" &&
                   n.step->slot == next.step->slot && n.step->ki <= next.step->ki && n.uses.size() == 1 && n.uses == next.uses;
        };
        for (const int b : g_.rpo) {
            const std::vector<int>& nodes = g_.blocks[static_cast<size_t>(b)].nodes;
            for (size_t k = 0; k < nodes.size(); k++) {
                const Node& n = g_.nodes[static_cast<size_t>(nodes[k])];
                if (whole && twin(nodes, k)) toWin++;
                if (parts && n.kind == NodeKind::Step && n.step != nullptr && (n.step->stem == "chkbyte" || n.step->stem == "divik" || n.step->stem == "modik")) toWin++;
                if (n.defs.size() != 1 || static_cast<size_t>(n.defs[0]) >= g_.values.size()) continue;
                if (n.kind == NodeKind::Phi) {
                    if (whole && g_.values[static_cast<size_t>(n.defs[0])].reg.cls == 0) items.push_back({nodes[k], k, Does::Other});
                } else if (n.kind == NodeKind::Step && n.step != nullptr) {
                    const Does d = doesOf(n.step->stem);
                    if (d == Does::Other || (d == Does::Part && !parts) || (!whole && (d == Does::Divide || d == Does::Rest || (d >= Does::Part && d <= Does::Few) || d >= Does::Add || n.step->stem == "addwik"))) continue;
                    items.push_back({nodes[k], k, d});
                    if (n.exitState >= 0 && (d == Does::Neg || d == Does::AddK || d == Does::SubK || d == Does::MulK || (d >= Does::Add && d <= Does::Up))) toWin++;
                }
            }
        }
        if (toWin == 0) return 0;
        std::vector<Range> range(g_.values.size(), kAny);
        for (const Item& it : items) range[static_cast<size_t>(g_.nodes[static_cast<size_t>(it.id)].defs[0])] = Range{};
        std::vector<std::vector<Fact>> facts(whole ? g_.values.size() : 0);
        if (whole) factsOnTheWay(facts);
        // A value's range where it is read: at node `pos` of block `b`.
        auto by = [&](Range r, const Fact& f) {
            Range o{f.k, f.k};
            if (f.other >= 0) {
                o = range[static_cast<size_t>(f.other)];
                if (o.none()) return Range{};
                o = Range{within(static_cast<Wide>(o.lo) + f.k), within(static_cast<Wide>(o.hi) + f.k)};
            }
            if (f.is != '>') r.hi = std::min(r.hi, o.hi);
            if (f.is != '<') r.lo = std::max(r.lo, o.lo);
            return r;
        };
        auto read = [&](int v, int b, size_t pos) -> Range {
            if (v < 0 || static_cast<size_t>(v) >= range.size()) return kAny;
            Range r = range[static_cast<size_t>(v)];
            if (!whole) return r;
            for (const Fact& f : facts[static_cast<size_t>(v)])
                if (!r.none() && (f.block == b ? f.pos <= pos : dominates(g_, f.block, b))) r = by(r, f);
            return r;
        };
        // (What a jump at `p`'s end says of a value on its way to `b`.)
        auto along = [&](int v, int p, int b) -> Range {
            const Block& from = g_.blocks[static_cast<size_t>(p)];
            Range r = read(v, p, from.nodes.size() + 1);
            std::vector<std::pair<int, Fact>> said;
            if (!r.none()) saidBetween(p, b, said);
            for (const auto& [of, f] : said)
                if (of == v && !r.none()) r = by(r, f);
            return r;
        };
        // What an add, a subtract or a multiply comes to: whether anything comes there, and all of it fits.
        auto worked = [&](const Node& n, Does d, size_t pos, bool& fits) -> Range {
            fits = false;
            const Range a = read(n.uses[0], n.block, pos);
            const Range c = n.uses.size() > 1 ? read(n.uses[1], n.block, pos) : Range{n.step->ki, n.step->ki};
            if (a.none() || c.none()) return Range{};
            Wide lo = a.lo, hi = a.hi;
            switch (d) {
                case Does::AddK: case Does::Add: lo += c.lo, hi += c.hi; break;
                case Does::SubK: case Does::Sub: lo -= c.hi, hi -= c.lo; break;
                case Does::Up: lo += 1, hi += 1; break;
                case Does::Down: lo -= 1, hi -= 1; break;
                default: {  // (products of numbers of at most 2^63 fit in 127 bits)
                    const Wide w = lo * c.lo, x = lo * c.hi, y = hi * c.lo, z = hi * c.hi;
                    lo = std::min({w, x, y, z}), hi = std::max({w, x, y, z});
                }
            }
            fits = lo >= kLeast && hi <= kMostInt;
            return fitting(lo, hi);
        };
        auto give = [&](const Item& it) -> Range {
            const Node& n = g_.nodes[static_cast<size_t>(it.id)];
            if (n.kind == NodeKind::Phi) {
                const Block& blk = g_.blocks[static_cast<size_t>(n.block)];
                if (n.uses.size() != blk.preds.size()) return kAny;
                Range r;
                for (size_t k = 0; k < n.uses.size(); k++) {
                    if (g_.blocks[static_cast<size_t>(blk.preds[k])].order < 0) continue;
                    const Range a = along(n.uses[k], blk.preds[k], n.block);
                    if (a.none()) continue;
                    r = r.none() ? a : Range{std::min(r.lo, a.lo), std::max(r.hi, a.hi)};
                }
                return r;
            }
            const int64_t k = n.step->ki;
            const Does d = it.does;
            bool fits;
            if (d == Does::Constant) return Range{k, k};
            if (d == Does::Size) return Range{0, whole ? kSizeAtMost : kMostInt};
            if (d == Does::Part) return Range{0, 255};
            if (d == Does::Item16) return Range{-32768, 32767};
            if (d == Does::Item16u) return Range{0, 65535};
            if (d == Does::Item32) return Range{INT32_MIN, INT32_MAX};
            if (d == Does::Item32u) return Range{0, UINT32_MAX};
            if (d == Does::Few) return Range{0, 64};
            if (n.uses.empty()) return kAny;
            if (d >= Does::AddK && d <= Does::Down) return n.uses.size() > 2 ? kAny : worked(n, d, it.pos, fits);
            const Range a = read(n.uses[0], n.block, it.pos);
            if (a.none()) return a;
            if (d == Does::Copy) return a;
            if (d == Does::Mask) return k >= 0 ? Range{0, a.lo >= 0 ? std::min(a.hi, k) : k} : kAny;
            if (d == Does::UnsignedRight) return k <= 0 || k > 63 ? kAny : a.lo >= 0 ? Range{a.lo >> k, a.hi >> k} : Range{0, static_cast<int64_t>(~uint64_t{0} >> k)};
            if (d == Does::Right) return k >= 0 && k < 64 ? Range{a.lo >> k, a.hi >> k} : kAny;
            if (d == Does::Divide) return k > 0 ? Range{a.lo < 0 ? (a.lo + 1) / k - 1 : a.lo / k, a.hi / k} : kAny;  // (however it rounds)
            if (d == Does::Rest) return k > 0 ? Range{a.lo >= 0 ? 0 : 1 - k, a.lo >= 0 ? std::min(k - 1, a.hi) : k - 1} : kAny;
            if (d == Does::Neg) return a.lo > kLeast ? Range{-a.hi, -a.lo} : kAny;
            if (n.uses.size() != 2) return kAny;
            const Range c = read(n.uses[1], n.block, it.pos);
            if (c.none()) return c;
            return d == Does::Least ? Range{std::min(a.lo, c.lo), std::min(a.hi, c.hi)} : Range{std::max(a.lo, c.lo), std::max(a.hi, c.hi)};
        };
        // Until it holds: a bound that still moves after a few times round is any; then twice more, each made less where it is.
        std::vector<uint8_t> moved(whole ? g_.values.size() : 0, 0);
        // (A loop's phi that only counts: where it starts, and as far as it can have come. The rest of what comes to it, once all is settled.)
        std::map<int, Counts> counted;
        if (whole)
            for (const Item& it : items)
                if (Counts by; g_.nodes[static_cast<size_t>(it.id)].kind == NodeKind::Phi && countsBy(it.id, by)) counted[it.id] = by;
        auto come = [&](int id, const Counts& by) -> Range {
            const Node& n = g_.nodes[static_cast<size_t>(id)];
            const Block& blk = g_.blocks[static_cast<size_t>(n.block)];
            Range r;
            for (size_t k = 0; k < n.uses.size(); k++) {
                if (g_.blocks[static_cast<size_t>(blk.preds[k])].order < 0 || dominates(g_, n.block, blk.preds[k])) continue;
                const Range a = along(n.uses[k], blk.preds[k], n.block);
                if (!a.none()) r = r.none() ? a : Range{std::min(r.lo, a.lo), std::max(r.hi, a.hi)};
            }
            if (r.none()) return r;
            const Wide lo = r.lo + static_cast<Wide>(by.lo) * kRoundsAtMost, hi = r.hi + static_cast<Wide>(by.hi) * kRoundsAtMost;
            // (Where no step of it wraps, one that would not fit leaves, so that what it cannot come to one way says nothing of the other.)
            return by.wraps ? fitting(lo, hi) : Range{within(lo), within(hi)};
        };
        bool settled = false;
        for (int round = 0; round < 40 && !settled; round++) {
            settled = true;
            for (const Item& it : items) {
                const Node& n = g_.nodes[static_cast<size_t>(it.id)];
                const size_t v = static_cast<size_t>(n.defs[0]);
                const auto counts = counted.find(it.id);
                Range r = counts != counted.end() ? come(it.id, counts->second) : give(it);
                Range& was = range[v];
                if (r.none()) continue;
                if (!was.none()) r = Range{std::min(r.lo, was.lo), std::max(r.hi, was.hi)};
                if (r == was) continue;
                if (n.kind == NodeKind::Phi && counts == counted.end() && ++moved[v] > 3) {
                    if (!was.none() && r.lo < was.lo) r.lo = kLeast;
                    if (!was.none() && r.hi > was.hi) r.hi = kMostInt;
                }
                if (r == was) continue;
                was = r;
                settled = false;
            }
            if (!whole) break;
        }
        if (whole) {
            if (!settled) return 0;
            for (int round = 0; round < 2; round++)
                for (const Item& it : items) {
                    Range& was = range[static_cast<size_t>(g_.nodes[static_cast<size_t>(it.id)].defs[0])];
                    const Range r = give(it);
                    if (!r.none()) was = Range{std::max(r.lo, was.lo), std::min(r.hi, was.hi)};
                }
        }
        int unchecked = 0;
        for (const Item& it : items) {
            Node& n = g_.nodes[static_cast<size_t>(it.id)];
            const Does d = it.does;
            if (n.kind != NodeKind::Step || n.exitState < 0 || !(d == Does::Neg || d == Does::AddK || d == Does::SubK || d == Does::MulK || (d >= Does::Add && d <= Does::Up))) continue;
            bool fits = false;
            if (d == Does::Neg) {
                if (n.uses.size() != 1) continue;
                const Range of = read(n.uses[0], n.block, it.pos);
                fits = !of.none() && of.lo > kLeast;
            } else {
                worked(n, d, it.pos, fits);
            }
            if (!fits) continue;
            Step w = *n.step;
            if (d == Does::Up) {  // (in place, one register named: two, as the others)
                if (w.defs.size() != 1) continue;
                const Reg from = ownReg();
                w.stem = "waddik";
                w.ki = 1;
                w.named = {w.defs[0], from};
                w.uses = {from};
            } else {
                if (w.stem[0] == 'w' || w.stem == "addwi" || w.named.size() != (d >= Does::Add ? 3u : 2u)) continue;
                if (d >= Does::Add) w.proven = true;  // (the wrapping ones of two values work in place; these name three registers)
                else w.stem = "w" + w.stem;
            }
            w.exit = -1;
            g_.ownSteps.push_back(std::move(w));
            n.step = &g_.ownSteps.back();
            dropState(n);
            unchecked++;
        }
        // (A number that is not below 0, and below 2^31, divided by a constant: by one multiplication, with no regard to signs.)
        if (parts)
            for (const Item& it : items) {
                Node& n = g_.nodes[static_cast<size_t>(it.id)];
                if (n.kind != NodeKind::Step || n.uses.size() != 1 || n.step->proven || n.step->ki < 1 || n.step->ki > INT32_MAX || (n.step->stem != "divik" && n.step->stem != "modik")) continue;
                const Range r = read(n.uses[0], n.block, it.pos);
                if (r.none() || r.lo < 0 || r.hi > INT32_MAX) continue;
                Step w = *n.step;
                w.proven = true;
                g_.ownSteps.push_back(std::move(w));
                n.step = &g_.ownSteps.back();
                unchecked++;
            }
        int ends = 0;
        if (whole)
            for (const int b : g_.rpo) {
                std::vector<int>& nodes = g_.blocks[static_cast<size_t>(b)].nodes;
                std::vector<size_t> out;
                for (size_t k = 0; k < nodes.size(); k++) {
                    Node& n = g_.nodes[static_cast<size_t>(nodes[k])];
                    const bool isByte = parts && n.kind == NodeKind::Step && n.step != nullptr && n.step->stem == "chkbyte" && n.uses.size() == 1 && n.defs.empty();
                    if (!isByte && !twin(nodes, k)) continue;
                    const Range r = read(n.uses[0], b, k);
                    if (isByte) {
                        if (!r.none() && r.lo >= 0 && r.hi <= 255) out.push_back(k);
                    } else if (!r.none() && static_cast<Wide>(r.lo) + n.step->ki >= 0) out.push_back(k);
                }
                for (size_t k = out.size(); k-- > 0;) {  // (from the last on; the facts' places are not asked for again)
                    Node& n = g_.nodes[static_cast<size_t>(nodes[out[k]])];
                    if (n.exitState >= 0) dropState(n);
                    n.uses.clear();
                    nodes.erase(nodes.begin() + static_cast<std::ptrdiff_t>(out[k]));
                    ends++;
                }
            }
        unchecked += ends;
        if (unchecked > 0) g_.copiesPropagated = true;  // (an own register read for a value, as the rows')
        static const bool traced = std::getenv("WW_TRACE_CLEAN") != nullptr;
        if (traced) std::fprintf(stderr, "clean %s: %d of %d overflow checks left out where the result fits, %d of rows' low ends among them\n", r_.name.c_str(), unchecked, toWin, ends);
        return unchecked;
    }
    // Whether a phi of a loop's head changes, each time round, by a constant alone, or one of a few: the least (0 at most) and the most (0 at
    // least) it changes by.
    struct Counts {
        int64_t lo = 0, hi = 0;
        bool wraps = false;  // (one of a program's own wrapping adds among its steps; a `for`'s, addwik, never comes past its last)
    };
    bool countsBy(int id, Counts& by) const {
        const Node& n = g_.nodes[static_cast<size_t>(id)];
        const Block& blk = g_.blocks[static_cast<size_t>(n.block)];
        if (n.uses.size() != blk.preds.size()) return false;
        by = Counts{};
        bool any = false;
        for (size_t k = 0; k < n.uses.size(); k++) {
            const int p = blk.preds[k];
            if (g_.blocks[static_cast<size_t>(p)].order < 0 || !dominates(g_, n.block, p)) continue;
            any = true;
            if (!changesBy(n.uses[k], n.defs[0], Range{0, 0}, by, 0)) return false;
        }
        return any && by.lo >= -(1 << 20) && by.hi <= (1 << 20);
    }
    bool changesBy(int v, int from, Range so, Counts& by, int depth) const {
        if (v == from) {
            by.lo = std::min(by.lo, so.lo), by.hi = std::max(by.hi, so.hi);
            return true;
        }
        if (depth > 12 || v < 0) return false;
        const Node* const d = defOf(v);
        if (d == nullptr || d->uses.empty()) return false;
        if (d->kind == NodeKind::Phi) {
            if (d->uses.size() > 4) return false;
            for (const int u : d->uses)
                if (!changesBy(u, from, so, by, depth + 4)) return false;
            return true;
        }
        if (d->kind != NodeKind::Step || d->step == nullptr || d->defs.size() != 1) return false;
        const Does does = doesOf(d->step->stem);
        if ((does == Does::AddK || does == Does::SubK) && (d->step->ki < -(1 << 20) || d->step->ki > (1 << 20))) return false;
        const int64_t k = does == Does::AddK ? d->step->ki : does == Does::SubK ? -d->step->ki : does == Does::Up ? 1 : does == Does::Down ? -1 : 0;
        if (k == 0 && does != Does::Copy) return false;
        by.wraps = by.wraps || d->step->stem[0] == 'w';
        return changesBy(d->uses[0], from, Range{so.lo + k, so.hi + k}, by, depth + 1);
    }
    // What the jump at the end of block `p` says of values, on its way to block `b`.
    void saidBetween(int p, int b, std::vector<std::pair<int, Fact>>& said) const {
        const Block& from = g_.blocks[static_cast<size_t>(p)];
        if (from.nodes.empty() || from.jumpTo == from.fallTo || from.succs.size() != 2) return;
        const Node& n = g_.nodes[static_cast<size_t>(from.nodes.back())];
        if (n.kind != NodeKind::Step || n.step == nullptr || n.step->jumpTo < 0 || (b != from.jumpTo && b != from.fallTo)) return;
        says(n, b == from.jumpTo, said);
    }
    static void says(const Node& n, bool jumps, std::vector<std::pair<int, Fact>>& said) {
        bool constant = false;
        char c = saysOf(n.step->stem, constant);
        if (c == 0 || n.uses.size() != (constant ? 1u : 2u)) return;
        if (!jumps) c = otherwiseOf(c);
        if (c == '!') return;
        // (A constant at the very end of what fits: nothing said of it, one less or more than which does not fit.)
        const int64_t k = n.step->ki;
        if (constant && (k == kLeast || k == kMostInt)) return;
        auto put = [&](int v, char is, int other, int64_t by) { said.push_back({v, Fact{-1, 0, is, other, by}}); };
        const int a = n.uses[0], o = constant ? -1 : n.uses[1];
        if (a < 0 || (!constant && o < 0)) return;
        const int64_t at = constant ? k : 0;
        if (c == '=') {
            put(a, '=', o, at);
            if (!constant) put(o, '=', a, 0);
        } else if (c == '<' || c == 'l') {
            put(a, '<', o, at - (c == '<' ? 1 : 0));
            if (!constant) put(o, '>', a, c == '<' ? 1 : 0);
        } else {
            put(a, '>', o, at + (c == '>' ? 1 : 0));
            if (!constant) put(o, '<', a, c == '>' ? -1 : 0);
        }
    }
    // A fact put down, and what it says of the value that one is made of: where `i * 3 + 1` has been found within a list, i is not below 0, nor
    // more than a third of the longest there can be, so that `i * 12` fits too.
    void know(std::vector<std::vector<Fact>>& facts, int v, Fact f) const {
        facts[static_cast<size_t>(v)].push_back(f);
        if (f.other >= 0) return;
        for (const char is : {'<', '>'}) {
            if (f.is != '=' && f.is != is) continue;
            int64_t k = f.k;
            int x = v;
            for (int depth = 0; depth < 8; depth++) {
                const Node* const d = defOf(x);
                if (d == nullptr || d->kind != NodeKind::Step || d->step == nullptr || d->uses.size() != 1 || d->uses[0] < 0) break;
                const Does does = doesOf(d->step->stem);
                const int64_t by = d->step->ki;
                // (Not of one that wraps, whose answer may be another's.)
                if (does != Does::Copy && d->exitState < 0) break;
                if (does == Does::AddK || does == Does::SubK || does == Does::Up || does == Does::Down) {
                    const Wide to = does == Does::AddK ? static_cast<Wide>(k) - by : does == Does::SubK ? static_cast<Wide>(k) + by : does == Does::Up ? static_cast<Wide>(k) - 1 : static_cast<Wide>(k) + 1;
                    if (to < kLeast || to > kMostInt) break;
                    k = static_cast<int64_t>(to);
                } else if (does == Does::MulK && by > 0) {
                    const int64_t down = k / by - (k % by < 0 ? 1 : 0);  // (rounded down; up for what it is at least)
                    k = is == '<' || k % by == 0 ? down : down + 1;
                } else if (does != Does::Copy) {
                    break;
                }
                x = d->uses[0];
                facts[static_cast<size_t>(x)].push_back(Fact{f.block, f.pos, is, -1, k});
            }
        }
    }
    // What is known of a value from a place on: by a comparison that a block's only way in passed, or that leaves the region otherwise, and by an
    // index checked to be within a list.
    void factsOnTheWay(std::vector<std::vector<Fact>>& facts) const {
        std::vector<std::pair<int, Fact>> said;
        for (const int b : g_.rpo) {
            const Block& blk = g_.blocks[static_cast<size_t>(b)];
            if (blk.preds.size() == 1 && g_.blocks[static_cast<size_t>(blk.preds[0])].order >= 0) {
                said.clear();
                saidBetween(blk.preds[0], b, said);
                for (auto& [v, f] : said) {
                    f.block = b;
                    know(facts, v, f);
                }
            }
            for (size_t k = 0; k < blk.nodes.size(); k++) {
                const Node& n = g_.nodes[static_cast<size_t>(blk.nodes[k])];
                if (n.kind != NodeKind::Step || n.step == nullptr || n.step->jumpTo >= 0) continue;
                const Step& s = *n.step;
                if (s.jumpExit >= 0 && n.jumpState >= 0) {
                    said.clear();
                    says(n, false, said);
                    for (auto& [v, f] : said) {
                        f.block = b;
                        f.pos = k + 1;
                        know(facts, v, f);
                    }
                } else if (s.stem == "chkgek" && n.uses.size() == 1) {  // (before a loop whose items it proves within their list, proveBounds)
                    know(facts, n.uses[0], Fact{b, k + 1, '>', -1, s.ki});
                } else if (s.stem == "chkle" && n.uses.size() == 2) {
                    know(facts, n.uses[0], Fact{b, k + 1, '<', n.uses[1], 0});
                } else if (n.exitState >= 0 && !s.proven) {
                    // (Those with a constant added to the index, and those of the index alone.)
                    static const std::set<std::string_view> added = {"hchkat", "hidxof", "hidxow", "hidxos", "hidxo32", "hidxv4", "hidxv2", "hsetv4", "hsetv2"};
                    static const std::set<std::string_view> alone = {"hidxf", "hidxw", "hidxn32s", "hidxn32u", "hidxn16s", "hidxn16u", "hidxn32f", "hsetf", "hsetn32f"};
                    const bool plus = added.count(s.stem) != 0;
                    if (!plus && alone.count(s.stem) == 0) continue;
                    const Reg index = s.stem == "hchkat" ? s.named[0] : s.named[1];
                    const int64_t at = plus ? s.ki : 0;
                    for (size_t u = 0; u < s.uses.size() && u < n.uses.size(); u++) {
                        if (!(s.uses[u] == index) || n.uses[u] < 0) continue;
                        // (Both added as they wrap: with a small constant the value itself lies there.)
                        if (at < -(int64_t{1} << 40) || at > (int64_t{1} << 40)) break;
                        know(facts, n.uses[u], Fact{b, k + 1, '>', -1, -at});
                        know(facts, n.uses[u], Fact{b, k + 1, '<', -1, kSizeAtMost - at});
                        break;
                    }
                }
            }
        }
    }

    // ---- A list asked to be no bytes once (0.10.00002) ----

    // Slots no step of the region writes, asked again whether they hold bytes (chklist, each read of whole numbers) where every way there
    // asked it: not asked again. WW_ASKED_AGAIN=1: as before.
    int dropAsked() {
        static const bool off = std::getenv("WW_ASKED_AGAIN") != nullptr;
        if (off) return 0;
        std::set<int> written;
        for (const int b : g_.rpo)
            for (const int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind != NodeKind::Step || n.step == nullptr) continue;
                std::vector<int> reads, writes;
                if (!slotsOf(*n.step, reads, writes)) return 0;
                written.insert(writes.begin(), writes.end());
            }
        std::map<int, std::vector<int>> asked;  // slot -> the blocks it was asked in
        int left = 0;
        for (const int b : g_.rpo) {
            std::vector<int>& nodes = g_.blocks[static_cast<size_t>(b)].nodes;
            std::erase_if(nodes, [&](int id) {
                Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind != NodeKind::Step || n.step == nullptr || n.step->stem != "chklist" || written.count(static_cast<int>(n.step->slot)) != 0) return false;
                std::vector<int>& before = asked[static_cast<int>(n.step->slot)];
                for (const int x : before)
                    if (x == b || dominates(g_, x, b)) {
                        dropState(n);
                        left++;
                        return true;
                    }
                before.push_back(b);
                return false;
            });
        }
        return left;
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
        static const bool float32s = std::getenv("WW_ROWS_FLOAT32_ALONE") == nullptr;  // (=1: each of a List<float32>'s checked by itself, as before)
        // Lists of 32-bit whole numbers, looked at as nothing else (lookns).
        std::set<int64_t> int32s, others;
        for (const int b : g_.rpo)
            for (const int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind != NodeKind::Step || n.step == nullptr || n.step->stem.rfind("look", 0) != 0 || n.step->stem.rfind("lookp", 0) == 0) continue;
                const Step& s = *n.step;
                if (s.stem == "lookns" || s.stem == "looknsh") int32s.insert(s.ki);
                else others.insert(s.stem == "looki" || s.stem == "lookih" || s.stem == "lookit" ? s.slot2 & 0xFF : s.ki);
            }
        for (const int64_t k : others) int32s.erase(k);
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
                    anew.insert(s.stem == "looki" || s.stem == "lookih" || s.stem == "lookit" ? s.slot2 & 0xFF : s.ki);
                const bool wide = s.stem == "hidxv4" || s.stem == "hidxv2" || s.stem == "hsetv4" || s.stem == "hsetv2";  // (several items from one on, 0.10.00002)
                const bool single = float32s && (s.stem == "hidxn32f" || s.stem == "hsetn32f");  // (of a List<float32>, 0.10.00002)
                const bool thin = (s.stem == "hidxn32s" || s.stem == "hsetni32s") && int32s.count(s.slot) != 0;  // (of a List<int32>, 0.10.00002)
                const bool ints = s.stem == "hsetwi" && s.slot2 == native::kIntsAlone;  // (its index its only way out)
                const bool write = s.stem == "hsetf" || ints || s.stem == "hsetv4" || s.stem == "hsetv2" || (single && s.stem == "hsetn32f") || (thin && s.stem == "hsetni32s");
                if (s.proven || n.exitState < 0 || (!write && !wide && !single && !thin && s.stem != "hidxf" && s.stem != "hidxw") || s.named.size() != 2) continue;
                Item it;
                it.id = id, it.block = b, it.pos = k, it.write = write;
                if (wide) it.c = s.ki, it.more = s.stem == "hidxv4" || s.stem == "hsetv4" ? 3 : 1;
                four[s.slot] = four[s.slot] || it.more == 3 || single || thin;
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
        auto putCheck = [&](const char* stem, const std::vector<int>& values, int64_t c, int64_t list, int64_t word, int d, int at, FrameState fs) {
            std::vector<Reg> regs;
            for (size_t k = 0; k < values.size(); k++) regs.push_back(ownReg());
            g_.ownSteps.push_back(made(stem, regs, regs, {}, c, list, word));
            Node n;
            n.kind = NodeKind::Step;
            n.block = d;
            n.step = &g_.ownSteps.back();
            n.uses = values;
            const int id = static_cast<int>(g_.nodes.size());
            fs.node = id;
            g_.states.push_back(std::move(fs));
            n.exitState = static_cast<int>(g_.states.size()) - 1;
            g_.nodes.push_back(std::move(n));
            before[at].push_back(id);
            checked++;
        };
        // Rows from their value itself on, each to be checked at both its ends: four of one list's in one block at once, by the four values or-ed
        // together (0.10.00002, step hchkall): Frostfang's solver reads eight bodies' numbers in each round. WW_ROWS_APART=1: each by itself.
        struct Both {
            int value, at;
            int64_t hi;
            FrameState state;
        };
        std::map<std::tuple<int, int64_t, int64_t>, std::vector<Both>> both;  // (block, list, word)
        static const bool apart = std::getenv("WW_ROWS_APART") != nullptr;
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
                if (row.size() == 1 && row[0]->c == 0 && row[0]->more == 0 && int32s.count(key.first) == 0) {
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
                    // (Four of a List<float32>'s: where the first may be, one comparison.)
                    const bool fours = four[key.first] && hi - lo == 3;
                    // (A row that starts at a whole multiple of m, its last item less than m past that: where it starts below 0, at -m at most, its
                    // last is below 0 too, so the last's check finds it. `placing[body * 24 + 5]`. WW_ROWS_BOTH_ENDS=1: both checked.)
                    static const bool bothEnds = std::getenv("WW_ROWS_BOTH_ENDS") != nullptr;
                    const Node* const start = defOf(key.second);
                    const bool multiple = !bothEnds && lo >= 0 && start != nullptr && start->kind == NodeKind::Step && start->step != nullptr &&
                                          start->step->stem == "mulik" && start->step->ki > hi;
                    const int64_t word = (writes ? 2 : 1) + (fours ? 4 : four[key.first] ? 2 : 0);
                    if (!apart && !fours && !multiple && lo == 0 && hi > 0) {
                        both[{d, key.first, word}].push_back({key.second, at, hi, state});
                    } else {
                        for (const int64_t c : {lo, hi}) {
                            if (multiple && !fours && c != hi) continue;
                            putCheck("hchkat", {key.second}, c, key.first, word, d, at, state);
                            if (lo == hi || fours) break;
                        }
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
                    if (x->more == 0) s.stem = s.stem == "hidxf" ? "hidxof" : s.stem == "hidxw" ? "hidxow" : s.stem == "hidxn32f" ? "hidxos" : s.stem == "hsetn32f" ? "hsetos" : s.stem == "hidxn32s" ? "hidxo32" : s.stem == "hsetni32s" ? "hseto32" : s.stem == "hsetwi" ? "hsetow" : "hsetof";
                    s.ki = x->c;
                    s.named[1] = r;
                    s.uses[x->use] = r;
                    n.uses[x->use] = key.second;
                    if (once) {
                        s.proven = true;
                        if (s.stem != "hseto32") {  // (which leaves where what is set does not fit)
                            s.exit = -1;
                            dropState(n);
                        }
                    }
                    g_.ownSteps.push_back(std::move(s));
                    n.step = &g_.ownSteps.back();
                    folded++;
                }
            }
        }
        for (auto& [where, list] : both) {
            const auto& [d, which, word] = where;
            std::stable_sort(list.begin(), list.end(), [&](const Both& x, const Both& y) { return place.at(x.at) < place.at(y.at); });
            for (size_t k = 0; k < list.size();) {
                // (Where the first of them is asked for the other three have to be there.)
                bool four = k + 4 <= list.size();
                int64_t hi = 0;
                for (size_t j = k; four && j < k + 4; j++) {
                    hi = std::max(hi, list[j].hi);
                    const int def = g_.values[static_cast<size_t>(list[j].value)].def;
                    if (def < 0 || g_.nodes[static_cast<size_t>(def)].block != d) continue;  // (come into the block with it, or a round's own)
                    const auto p = place.find(def);
                    if (p == place.end() || p->second >= place.at(list[k].at)) four = false;
                }
                if (four) {
                    putCheck("hchkall", {list[k].value, list[k + 1].value, list[k + 2].value, list[k + 3].value}, hi, which, word, d, list[k].at, list[k].state);
                    k += 4;
                    continue;
                }
                for (const int64_t c : {int64_t{0}, list[k].hi}) putCheck("hchkat", {list[k].value}, c, which, word, d, list[k].at, list[k].state);
                k++;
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
                const bool more = s.stem == "hsetwi" && s.slot2 != native::kIntsAlone;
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
        std::set<int> written, otherwise;  // (otherwise: read by a step that is no read of a Float4, a Float2 or a mask whole)
        static const bool wholeOnce = std::getenv("WW_WHOLE_READ_EACH") == nullptr;  // (=1: one read on some ways round only stays there, as before)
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
                if (!wholeRead(*n.step)) otherwise.insert(reads.begin(), reads.end());
            }
        }
        // The values made in the loop (but those moved out).
        std::vector<char> inside(g_.values.size(), 0);
        for (const int id : body)
            for (const int v : g_.nodes[static_cast<size_t>(id)].defs) inside[static_cast<size_t>(v)] = 1;
        std::vector<int> moving;
        std::map<std::tuple<std::string, int64_t, int64_t, int64_t>, int> wholes;  // a Float4, a Float2 or a mask read whole -> its value
        std::map<int, int> same;  // read again -> the value it is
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
                // (A Float4's slot nothing in the loop asks about, `is` or against null, holds one on every way: read before it, once.)
                if (wholeOnce && wholeRead(s) && otherwise.count(static_cast<int>(s.slot)) == 0) everyRound = true;
                if (!everyRound) continue;
            }
            inside[static_cast<size_t>(n.defs[0])] = 0;
            if (wholeOnce && wholeRead(s)) {
                const auto [at, first] = wholes.insert({{s.stem, s.slot, s.ki, s.slot2}, n.defs[0]});
                if (!first) {
                    same[n.defs[0]] = at->second;
                    dropState(n);
                    std::erase(g_.blocks[static_cast<size_t>(n.block)].nodes, id);
                    continue;
                }
            }
            moving.push_back(id);
        }
        if (moving.empty()) return 0;
        if (!same.empty()) {
            auto is = [&](int& u) {
                if (const auto it = same.find(u); it != same.end()) u = it->second;
            };
            for (Node& n : g_.nodes)
                for (int& u : n.uses) is(u);
            for (FrameState& fs : g_.states)
                for (auto& list : fs.uses)
                    for (int& u : list) is(u);
            g_.copiesPropagated = true;
        }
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

    // A choice of one value or another by a comparison (? :, an if that gives a variable another value), each way to it a few quick steps of
    // registers alone: both worked out and one taken (pickltk, pickeqk, mini, maxi), where a jump is guessed by the processor, some 15 to 20
    // cycles lost each time it is wrong (0.10.00049: gradient3, 32 such choices by a hash's bits, 120 ns to 40). A way seldom gone (or nearly
    // always), as the region counted, stays a jump, which is guessed. WW_CHOICES_JUMP=1: as before. How many.
    // (And of floats, and by a comparison of two values or of floats, 0.10.00058: the answer in the flag, a float picked by it (pickf), or the
    // lesser or the greater of the two compared (minf, maxf) where that is what is picked, NaN and -0 as the comparison has them; and a number's
    // size, `x < 0 ? -x : x` (absi), which leaves for the VM where -x does. WW_CHOICES_FEW=1: none of these.)
    int choose() {
        static const bool off = std::getenv("WW_CHOICES_JUMP") != nullptr;
        if (off) return 0;
        static const std::set<std::string, std::less<>> quick = {"movi", "setik", "andi", "ori", "xori", "andik", "orik", "xorik", "shlik", "shrik", "ushrik", "ushr32", "waddi", "wsubi",
                                                                 "waddik", "wsubik", "addwi", "addwik", "mini", "maxi", "wnegi", "pickltk", "pickeqk"};
        static const std::set<std::string, std::less<>> quickFloat = {"movf", "setfk", "addf", "subf", "mulf", "addfk", "subfk", "mulfk", "addfkr", "subfkr", "mulfkr", "negf", "absf", "minf", "maxf", "pickf"};
        static const bool few = std::getenv("WW_CHOICES_FEW") != nullptr;
        std::vector<char> flagAfter;  // whether a value of the flag's is read past each block's end; empty: not worked out since the last change
        int chosen = 0;
        for (bool again = true; again;) {
            again = false;
            for (const int a : g_.rpo) {
                Block& from = g_.blocks[static_cast<size_t>(a)];
                if (from.order < 0 || from.nodes.empty() || from.succs.size() != 2 || from.jumpTo < 0 || from.fallTo < 0 || from.jumpTo == from.fallTo) continue;
                const Node& jump = g_.nodes[static_cast<size_t>(from.nodes.back())];
                if (jump.kind != NodeKind::Step || jump.step == nullptr || jump.step->jumpTo < 0 || jump.exitState >= 0 || jump.jumpState >= 0 || !jump.defs.empty()) continue;
                bool constant = false;
                const bool onFlag = jump.step->stem == "jtrue" || jump.step->stem == "jfalse";
                char c = onFlag ? (jump.step->stem == "jtrue" ? '!' : '=') : jump.step->stem[0] == 'j' ? saysOf(jump.step->stem, constant) : 0;
                // (Of floats: what it asks, and whether it jumps where that does not hold, which is not the opposite asked, as NaN is neither.)
                bool otherwise = false;
                const char cf = c == 0 && !few ? saysOfFloats(jump.step->stem, constant, otherwise) : 0;
                if ((c == 0 && cf == 0) || jump.uses.size() != (constant || onFlag ? 1u : 2u)) continue;
                int64_t k = onFlag ? 0 : jump.step->ki;
                // Where the two ways meet, each through a block of its own or straight there.
                // (The node of a way that does no more than `-x` of the x compared with 0, checked: its place, or -1.)
                auto sizeAt = [&](int b) {
                    if (few || !constant || c == 0 || onFlag) return -1;
                    const bool taken = b == from.jumpTo;
                    const char is = taken ? c : otherwiseOf(c);
                    if (!(is == '<' && (k == 0 || k == 1)) && !(is == 'l' && (k == 0 || k == -1))) return -1;
                    int at = -1;
                    for (const int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                        const Node& n = g_.nodes[static_cast<size_t>(id)];
                        if (n.kind != NodeKind::Step || n.step == nullptr) return -1;
                        if (n.step->stem == "jump" && n.exitState < 0 && n.jumpState < 0) continue;
                        if (at >= 0 || n.step->stem != "negi" || n.exitState < 0 || n.jumpState >= 0 || n.uses.size() != 1 || n.defs.size() != 1 || same(n.uses[0]) != same(jump.uses[0])) return -1;
                        at = id;
                    }
                    return at;
                };
                auto arm = [&](int b) {  // (where it goes on to, or -1: not one)
                    const Block& x = g_.blocks[static_cast<size_t>(b)];
                    if (x.kind != BlockKind::Code || x.preds.size() != 1 || x.succs.size() != 1 || x.nodes.size() > 4) return -1;
                    if (sizeAt(b) >= 0) return x.succs[0];
                    int works = 0;
                    for (const int id : x.nodes) {
                        const Node& n = g_.nodes[static_cast<size_t>(id)];
                        if (n.kind == NodeKind::Step && n.step != nullptr && n.step->stem == "jump" && id == x.nodes.back() && n.exitState < 0 && n.jumpState < 0) continue;
                        if (!plain(n) || isFlag(n.defs[0]) || (quick.count(n.step->stem) == 0 && (few || quickFloat.count(n.step->stem) == 0) && !(n.step->proven && (n.step->stem == "addi" || n.step->stem == "subi")))) return -1;
                        if (n.step->stem != "movi" && n.step->stem != "setik" && n.step->stem != "movf" && n.step->stem != "setfk" && ++works > 2) return -1;
                    }
                    return x.succs[0];
                };
                const int j = from.jumpTo, f = from.fallTo, jOn = arm(j), fOn = arm(f);
                const int meet = jOn >= 0 && (jOn == fOn || jOn == f) ? jOn : fOn == j ? j : -1;
                if (meet < 0 || meet == a || g_.blocks[static_cast<size_t>(meet)].kind != BlockKind::Code) continue;
                Block& to = g_.blocks[static_cast<size_t>(meet)];
                const int byJump = j == meet ? a : j, byFall = f == meet ? a : f;
                size_t jumpAt = to.preds.size(), fallAt = to.preds.size();
                for (size_t p = 0; p < to.preds.size(); p++) {
                    if (to.preds[p] == byJump) jumpAt = p;
                    if (to.preds[p] == byFall) fallAt = p;
                }
                if (jumpAt == to.preds.size() || fallAt == to.preds.size() || jumpAt == fallAt) continue;
                const int size = sizeAt(j) >= 0 ? sizeAt(j) : sizeAt(f);
                std::vector<int> phis;
                bool fits = true;
                int picks = 0;
                bool floats = false;
                for (const int id : to.nodes) {
                    const Node& n = g_.nodes[static_cast<size_t>(id)];
                    if (n.kind != NodeKind::Phi) break;
                    if (n.uses[jumpAt] != n.uses[fallAt]) {
                        picks++;
                        const uint8_t cls = g_.values[static_cast<size_t>(n.defs[0])].reg.cls;
                        for (const int v : {n.uses[jumpAt], n.uses[fallAt], n.defs[0]}) fits = fits && g_.values[static_cast<size_t>(v)].reg.cls == cls && !isFlag(v);
                        floats = floats || cls == Float;
                    }
                    fits = fits && !isFlag(n.defs[0]);
                    phis.push_back(id);
                }
                if (!fits || picks < 1 || picks > 2 || (few && floats)) continue;
                // (How often each way was gone, where the region counted.)
                auto often = [&](int b) {
                    const int i = g_.blocks[static_cast<size_t>(b)].ins;
                    return i >= 0 && static_cast<size_t>(i) < r_.perRound.size() ? r_.perRound[static_cast<size_t>(i)] : -1.0;
                };
                const double all = from.ins >= 0 ? often(a) : -1.0;
                bool guessed = false;
                for (const int b : {j, f})
                    if (const double p = b == meet ? -1.0 : often(b); all > 0 && p >= 0 && (p < 0.05 * all || p > 0.95 * all)) guessed = true;
                if (guessed) continue;
                // The comparison as one of the two there are, whether what the jump's way gives is taken where it holds.
                int left = jump.uses[0], right = constant || onFlag ? -1 : jump.uses[1];
                bool jumps = true, equal = false;
                // (Or the answer in the flag, `jumps` where it is what makes it jump.)
                bool byFlag = false;
                const Step* const asked = jump.step;
                auto least = [&](int x, int y) {  // (the lesser or the greater of the two floats compared: '<', '>', else 0)
                    if ((cf != '<' && cf != '>') || g_.values[static_cast<size_t>(x)].reg.cls != Float) return char{0};
                    const int yes = same(otherwise ? y : x), no = same(otherwise ? x : y), l = same(left);
                    auto isRight = [&](int v) {
                        if (right >= 0) return v == same(right);
                        int64_t i = 0;
                        double d = 0;
                        bool isFloat = false;
                        return this->constant(v, i, d, isFloat) && isFloat && std::bit_cast<uint64_t>(d) == std::bit_cast<uint64_t>(asked->kf);
                    };
                    if (yes == l && isRight(no)) return cf;
                    if (no == l && isRight(yes)) return cf == '<' ? '>' : '<';
                    return char{0};
                };
                if (size >= 0) {
                    // The one value picked: x's size.
                    const Node& negated = g_.nodes[static_cast<size_t>(size)];
                    if (picks != 1) continue;
                    for (const int id : phis) {
                        const Node& n = g_.nodes[static_cast<size_t>(id)];
                        const int x = n.uses[jumpAt], y = n.uses[fallAt];
                        if (x != y && !(x == negated.defs[0] && same(y) == same(left)) && !(y == negated.defs[0] && same(x) == same(left))) fits = false;
                    }
                    if (!fits) continue;
                } else if (cf != 0) {
                    byFlag = true;
                    jumps = !otherwise;
                } else if (onFlag) {
                    byFlag = floats;
                    jumps = byFlag ? c == '!' : c == '=';
                    equal = true;
                } else if (floats && !few) {
                    byFlag = true;
                    jumps = c != '!';
                } else if (right < 0) {
                    if (c == 'l' || c == '>') {
                        if (k == INT64_MAX) continue;
                        k++;
                        c = c == 'l' ? '<' : 'g';
                    }
                    jumps = c == '<' || c == '=';
                    equal = c == '=' || c == '!';
                } else if (c != '=' && c != '!') {
                    // (Of two values, the lesser or the greater of them alone.)
                    for (const int id : phis) {
                        const Node& n = g_.nodes[static_cast<size_t>(id)];
                        const int x = n.uses[jumpAt], y = n.uses[fallAt];
                        if (x != y && !(same(x) == same(left) && same(y) == same(right)) && !(same(x) == same(right) && same(y) == same(left))) fits = false;
                    }
                    if (!fits) {
                        if (few) continue;
                        byFlag = true;
                    }
                } else {
                    if (few) continue;
                    byFlag = true;
                    jumps = c != '!';
                }
                // (The flag is one: no value of it read past here.)
                if (byFlag && !onFlag) {
                    bool all = true;
                    for (const int id : phis) {
                        const Node& n = g_.nodes[static_cast<size_t>(id)];
                        const int x = n.uses[jumpAt], y = n.uses[fallAt];
                        all = all && (x == y || least(x, y) != 0);
                    }
                    if (all) byFlag = false;
                    if (byFlag) {
                        if (flagAfter.empty()) flagAfter = flagsReadAfter();
                        if (flagAfter[static_cast<size_t>(a)] != 0) continue;
                    }
                }
                // What each way works out, then the choices, in the first block.
                from.nodes.pop_back();
                for (const int b : {j, f}) {
                    if (b == meet) continue;
                    Block& x = g_.blocks[static_cast<size_t>(b)];
                    for (const int id : x.nodes) {
                        Node& n = g_.nodes[static_cast<size_t>(id)];
                        if (n.step->stem == "jump" || id == size) continue;
                        n.block = a;
                        from.nodes.push_back(id);
                    }
                    x.nodes.clear();
                    x.preds.clear();
                    x.succs.clear();
                }
                // (Where no other way comes there: one block from here on, the values themselves where the phis were read.)
                const bool alone = to.preds.size() == 2;
                std::vector<int> picked;
                if (byFlag && !onFlag) {
                    static const std::map<char, std::array<const char*, 4>> asks = {{'<', {"ltii", "ltik", "ltff", "ltfk"}}, {'l', {"leii", "leik", "leff", "lefk"}},
                                                                                    {'>', {"gtii", "gtik", "gtff", "gtfk"}}, {'g', {"geii", "geik", "geff", "gefk"}},
                                                                                    {'=', {"eqii", "eqik", "eqff", "eqfk"}}, {'!', {"eqii", "eqik", "eqff", "eqfk"}}};
                    const uint8_t cls = cf != 0 ? Float : Int;
                    const Reg one{nextReg_--, cls}, two{nextReg_--, cls}, flag{r_.flagSlot, Int};
                    const char* const stem = asks.at(cf != 0 ? cf : c)[(cf != 0 ? 2u : 0u) + (right < 0 ? 1u : 0u)];
                    Step ask = right < 0 ? made(stem, {one}, {one}, {flag}, k) : made(stem, {one, two}, {one, two}, {flag});
                    ask.kf = asked->kf;
                    g_.ownSteps.push_back(std::move(ask));
                    Node n;
                    n.kind = NodeKind::Step;
                    n.block = a;
                    n.step = &g_.ownSteps.back();
                    n.uses = right < 0 ? std::vector<int>{left} : std::vector<int>{left, right};
                    const int node = static_cast<int>(g_.nodes.size());
                    left = static_cast<int>(g_.values.size());
                    g_.values.push_back(Value{flag, node});
                    n.defs = {left};
                    g_.nodes.push_back(std::move(n));
                    from.nodes.push_back(node);
                }
                for (const int id : phis) {
                    const int x = g_.nodes[static_cast<size_t>(id)].uses[jumpAt], y = g_.nodes[static_cast<size_t>(id)].uses[fallAt];
                    if (x == y) {
                        picked.push_back(x);
                        continue;
                    }
                    const Reg was = ownReg(), other = ownReg(), of = ownReg();
                    Node n;
                    n.kind = NodeKind::Step;
                    n.block = a;
                    if (const char is = least(x, y); is != 0) {
                        const Reg one{was.slot, Float}, two{other.slot, Float};
                        g_.ownSteps.push_back(made(is == '<' ? "minf" : "maxf", {one, two}, {one, two}, {one}));
                        n.uses = {otherwise ? x : y, otherwise ? y : x};  // (what is picked where it does not hold, then where it does)
                    } else if (size >= 0) {
                        const Node& negated = g_.nodes[static_cast<size_t>(size)];
                        Step whole = *negated.step;
                        whole.stem = "absi";
                        whole.named = {was};
                        whole.uses = {was};
                        whole.defs = {was};
                        g_.ownSteps.push_back(std::move(whole));
                        n.uses = {left};
                        n.exitState = negated.exitState;
                        n.ins = negated.ins;
                        n.at = negated.at;
                    } else if (byFlag && g_.values[static_cast<size_t>(x)].reg.cls == Float) {
                        const Reg one{was.slot, Float}, two{other.slot, Float}, flag{r_.flagSlot, Int};
                        g_.ownSteps.push_back(made("pickf", {one, two}, {one, two, flag}, {one}));
                        n.uses = {jumps ? y : x, jumps ? x : y, left};
                    } else if (byFlag) {
                        g_.ownSteps.push_back(made("pickeqk", {was, other, of}, {was, other, of}, {was}, 0));
                        n.uses = {jumps ? x : y, jumps ? y : x, left};
                    } else if (right >= 0) {
                        const bool less = (c == '<' || c == 'l') == (same(x) == same(left));
                        g_.ownSteps.push_back(made(less ? "mini" : "maxi", {was, other}, {was, other}, {was}));
                        n.uses = {y, x};
                    } else {
                        g_.ownSteps.push_back(made(equal ? "pickeqk" : "pickltk", {was, other, of}, {was, other, of}, {was}, k));
                        n.uses = {jumps ? y : x, jumps ? x : y, left};
                    }
                    n.step = &g_.ownSteps.back();
                    const int node = static_cast<int>(g_.nodes.size()), phi = g_.nodes[static_cast<size_t>(id)].defs[0];
                    const int v = alone ? phi : static_cast<int>(g_.values.size());
                    if (alone) g_.values[static_cast<size_t>(v)].def = node;
                    else g_.values.push_back(Value{Reg(g_.values[static_cast<size_t>(phi)].reg), node});
                    if (n.exitState >= 0) g_.states[static_cast<size_t>(n.exitState)].node = node;
                    n.defs = {v};
                    g_.nodes.push_back(std::move(n));
                    from.nodes.push_back(node);
                    picked.push_back(v);
                }
                if (alone) {
                    for (size_t p = 0; p < phis.size(); p++) {
                        const int was = g_.nodes[static_cast<size_t>(phis[p])].defs[0], is = picked[p];
                        if (was == is) continue;
                        for (Node& n : g_.nodes) std::replace(n.uses.begin(), n.uses.end(), was, is);
                        for (FrameState& fs : g_.states)
                            for (auto& list : fs.uses) std::replace(list.begin(), list.end(), was, is);
                    }
                    for (size_t p = phis.size(); p < to.nodes.size(); p++) {
                        g_.nodes[static_cast<size_t>(to.nodes[p])].block = a;
                        from.nodes.push_back(to.nodes[p]);
                    }
                    from.succs = to.succs;
                    from.jumpTo = to.jumpTo;
                    from.fallTo = to.fallTo;
                    for (const int s : to.succs) std::replace(g_.blocks[static_cast<size_t>(s)].preds.begin(), g_.blocks[static_cast<size_t>(s)].preds.end(), meet, a);
                    to.nodes.clear();
                    to.preds.clear();
                    to.succs.clear();
                } else {
                    for (size_t p = 0; p < phis.size(); p++) {
                        Node& n = g_.nodes[static_cast<size_t>(phis[p])];
                        n.uses[jumpAt] = picked[p];
                        n.uses.erase(n.uses.begin() + static_cast<std::ptrdiff_t>(fallAt));
                    }
                    to.preds[jumpAt] = a;
                    to.preds.erase(to.preds.begin() + static_cast<std::ptrdiff_t>(fallAt));
                    from.succs = {meet};
                    from.jumpTo = -1;
                    from.fallTo = meet;
                }
                g_.copiesPropagated = true;
                orderAgain(g_);
                flagAfter.clear();
                chosen++;
                again = true;
                break;
            }
        }
        return chosen > 0 ? chosen + dropUnread() : 0;
    }
    // What a jump on floats asks (jltff, jnltfk), as saysOf; `otherwise`: it jumps where that does not hold.
    static char saysOfFloats(const std::string& s, bool& constant, bool& otherwise) {
        const size_t at = s.size() == 5 && s[0] == 'j' ? 1 : s.size() == 6 && s[0] == 'j' && s[1] == 'n' ? 2 : 0;
        if (at == 0 || s[at + 2] != 'f' || (s[at + 3] != 'f' && s[at + 3] != 'k')) return 0;
        const std::string_view op = std::string_view(s).substr(at, 2);
        const char c = op == "lt" ? '<' : op == "le" ? 'l' : op == "gt" ? '>' : op == "ge" ? 'g' : op == "eq" ? '=' : 0;
        if (c == 0) return 0;
        constant = s[at + 3] == 'k';
        otherwise = at == 2;
        return c;
    }
    // Whether a value of the flag's is read past the end of each block.
    std::vector<char> flagsReadAfter() const {
        std::vector<char> after(g_.blocks.size(), 0);
        std::vector<std::vector<int>> readIn(g_.values.size());  // each of the flag's values: the blocks it is read in, a phi's at the end of the one before
        std::vector<std::pair<int, int>> ends;
        auto read = [&](int v, int block) {
            if (v >= 0 && isFlag(v) && block >= 0) readIn[static_cast<size_t>(v)].push_back(block);
        };
        for (size_t b = 0; b < g_.blocks.size(); b++)
            for (const int id : g_.blocks[b].nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                for (size_t u = 0; u < n.uses.size(); u++) {
                    if (n.uses[u] < 0 || !isFlag(n.uses[u])) continue;
                    if (n.kind == NodeKind::Phi) ends.push_back({n.uses[u], g_.blocks[b].preds[u]});
                    else read(n.uses[u], static_cast<int>(b));
                }
                for (const int state : {n.exitState, n.jumpState})
                    if (state >= 0)
                        for (const auto& list : g_.states[static_cast<size_t>(state)].uses)
                            for (const int v : list) read(v, static_cast<int>(b));
            }
        std::vector<int> todo;
        std::vector<char> seen;
        auto from = [&](int v, const std::vector<int>& blocks, const std::vector<int>& endOf) {
            const int def = g_.values[static_cast<size_t>(v)].def, made = def < 0 ? -1 : g_.nodes[static_cast<size_t>(def)].block;
            seen.assign(g_.blocks.size(), 0);
            auto before = [&](int b) {
                for (const int p : g_.blocks[static_cast<size_t>(b)].preds) {
                    after[static_cast<size_t>(p)] = 1;
                    if (p != made && !seen[static_cast<size_t>(p)]) seen[static_cast<size_t>(p)] = 1, todo.push_back(p);
                }
            };
            for (const int b : blocks)
                if (b != made) before(b);
            for (const int b : endOf) {
                after[static_cast<size_t>(b)] = 1;
                if (b != made) before(b);
            }
            while (!todo.empty()) {
                const int b = todo.back();
                todo.pop_back();
                before(b);
            }
        };
        for (size_t v = 0; v < readIn.size(); v++)
            if (!readIn[v].empty()) from(static_cast<int>(v), readIn[v], {});
        for (const auto& [v, b] : ends) from(v, {}, {b});
        return after;
    }
    // The value a value is a copy of.
    int same(int v) const {
        for (int step = 0; step < 16; step++) {
            const int def = g_.values[static_cast<size_t>(v)].def;
            if (def < 0) return v;
            const Node& n = g_.nodes[static_cast<size_t>(def)];
            if (n.kind != NodeKind::Step || n.step == nullptr || (n.step->stem != "movi" && n.step->stem != "movf") || n.uses.size() != 1) return v;
            v = n.uses[0];
        }
        return v;
    }

    // A jump on a comparison's answer, of its own block and read by nothing else, turned round or not (`a != b`): one jump on the comparison
    // (0.10.00002; the first tier joins those of two instructions in a row alone, and none of floats turned round). How many.
    int jumpOnComparisons() {
        static const bool off = std::getenv("WW_JUMPS_APART") != nullptr;
        if (off) return 0;
        std::vector<int> reads(g_.values.size(), 0);
        for (const Block& blk : g_.blocks)
            for (const int id : blk.nodes)
                for (const int u : g_.nodes[static_cast<size_t>(id)].uses) reads[static_cast<size_t>(u)]++;
        for (const FrameState& fs : g_.states)
            for (const auto& list : fs.uses)
                for (const int u : list) reads[static_cast<size_t>(u)]++;
        static const std::set<std::string> compares = {"ltii", "leii", "gtii", "geii", "eqii", "ltik", "leik", "gtik", "geik", "eqik",
                                                       "ltff", "leff", "gtff", "geff", "eqff", "ltfk", "lefk", "gtfk", "gefk", "eqfk"};
        static const std::map<std::string, std::string> otherwise = {{"lt", "jnge"}, {"le", "jngt"}, {"gt", "jnle"}, {"ge", "jnlt"}, {"eq", "jeq"}};
        int joined = 0;
        for (Block& blk : g_.blocks) {
            if (blk.order < 0) continue;
            for (const int id : blk.nodes) {
                Node& jump = g_.nodes[static_cast<size_t>(id)];
                if (jump.kind != NodeKind::Step || jump.step == nullptr || jump.uses.size() != 1 || (jump.step->stem != "jfalse" && jump.step->stem != "jtrue")) continue;
                bool holds = jump.step->stem == "jtrue";
                int v = jump.uses[0];
                const Node* from = nullptr;
                while (reads[static_cast<size_t>(v)] == 1 && g_.values[static_cast<size_t>(v)].def >= 0) {
                    const Node& d = g_.nodes[static_cast<size_t>(g_.values[static_cast<size_t>(v)].def)];
                    if (d.block != jump.block || !plain(d)) break;
                    if (d.step->stem == "notflag" && d.uses.size() == 1) {
                        holds = !holds;
                        v = d.uses[0];
                        continue;
                    }
                    if (compares.count(d.step->stem) != 0) from = &d;
                    break;
                }
                if (from == nullptr) continue;
                const Step& c = *from->step;
                const std::string what = c.stem.substr(0, 2), of = c.stem.substr(2);
                Step s = *jump.step;
                s.stem = (!holds ? "jn" + what : of[0] == 'f' ? "j" + what : otherwise.at(what)) + of;
                s.named = c.named;
                s.uses = c.uses;
                s.ki = c.ki;
                s.kf = c.kf;
                jump.uses = from->uses;
                g_.ownSteps.push_back(std::move(s));
                jump.step = &g_.ownSteps.back();
                joined++;
            }
        }
        return joined + (joined > 0 ? dropUnread() : 0);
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
                    if (!plain(n) || (!registersAlone(n.step->stem) && n.step->stem != "clsflag" && n.step->stem != "notflag" && !(n.step->proven && doesOf(n.step->stem) >= Does::Add))) return false;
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
