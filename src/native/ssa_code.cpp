// The SSA tier's machine code (emitter plan part S, step S.3): the code laid out with its registers
// (ssa_registers.cpp's Code) written as the encoders' steps, the same steps as the first tier's
// (regions.cpp's make), each named by its stem and the registers it is given.
#include <algorithm>
#include <cstdio>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "layout.h"
#include "native.h"
#include "ssa.h"
#include "ssa_graph.h"

#include <atomic>
#include <cstdlib>
#include <set>
#include <string_view>
#include <unordered_map>
#include <unordered_set>

namespace ww::native::ssa {

namespace {
// Which slots hold, at each place in a region's code, an object this core may read (0.10.00002): one a read of its field found so, on every way
// there, the slot not written since. A call may give the object to another core: none after it. (Before, known only up to the next jump, and to
// the next step not in a short list: a step of Frostfang's deck read fields at 329 places once or twice, most of `this`, each asked anew.)
class Readable {
public:
    Readable(const Graph& g, const Code& c) {
        bool reads = false;
        for (const Piece& pc : c.pieces)
            for (const MOp& m : pc.ops) reads = reads || (m.kind == MOp::Kind::Step && fieldRead(g.nodes[static_cast<size_t>(m.node)].step->stem));
        for (const Piece& pc : c.pieces)
            for (const MOp& m : pc.ops) {
                if (m.kind != MOp::Kind::Step) continue;
                const Step& s = *g.nodes[static_cast<size_t>(m.node)].step;
                if ((fieldRead(s.stem) || s.stem == "lookp" || s.stem == "setpi" || s.stem == "setpf" || s.stem == "setpb") && s.ki != 0)
                    seen_.emplace(&s, reinterpret_cast<const std::atomic<uint64_t>*>(static_cast<intptr_t>(s.ki))->load(std::memory_order_relaxed));
                if (!fieldRead(s.stem) || s.ki == 0 || shapeOf(s) == 0) continue;
                // (Not in a body put in place, whose misses are its caller's, nor where they do not have the regions made again.)
                const int state = g.nodes[static_cast<size_t>(m.node)].exitState;
                const Exit* const out = state >= 0 ? g.states[static_cast<size_t>(state)].exit : nullptr;
                const bool mixed = std::atomic_ref<uint64_t>(mixedPlace(reinterpret_cast<const void*>(static_cast<intptr_t>(s.ki)))).load(std::memory_order_relaxed) != 0;
                const bool may = out != nullptr && out->classMiss && out->leaves == nullptr && !mixed;
                if (mixed) mixed_.insert(s.slot);
                const auto [at, made] = pins_.emplace(&s, may);
                if (!made) at->second = at->second && may;
            }
        in_.resize(c.pieces.size());
        acts_.resize(c.pieces.size());
        if (!reads) return;
        // (Whether this function's first slot, a method's object, stays what it is through all of it.)
        for (const Piece& pc : c.pieces)
            for (const MOp& m : pc.ops) {
                const Step* s = m.kind == MOp::Kind::Step ? g.nodes[static_cast<size_t>(m.node)].step : m.kind == MOp::Kind::FrameStore ? &g.states[static_cast<size_t>(m.state)].exit->stores[static_cast<size_t>(m.store)] : nullptr;
                if (s == nullptr || s->stem.rfind("callnat", 0) == 0) continue;
                if (s->stem == "copyslot") {
                    if (s->slot == 0) firstStays_ = false;
                } else if (!slotsOf(*s, reads_, writes_) || std::find(writes_.begin(), writes_.end(), 0) != writes_.end()) {
                    firstStays_ = false;
                }
            }
        std::map<int, size_t> at;
        for (size_t k = 0; k < c.pieces.size(); k++) at[c.pieces[k].label] = k;
        std::vector<char> falls(c.pieces.size(), 1);
        for (size_t k = 0; k < c.pieces.size(); k++) {
            for (size_t i = 0; i < c.pieces[k].ops.size(); i++) {
                const MOp& m = c.pieces[k].ops[i];
                // (What it writes first, where it jumps too; what it finds only where it goes on.)
                const int found = writes(g, m, k, i);
                for (const int to : {m.jump, m.exit})
                    if (to >= 0)
                        if (const auto p = at.find(to); p != at.end()) acts_[k].push_back({Act::Goes, i, static_cast<int64_t>(p->second), 0});
                if (found >= 0) {
                    const Step& s = *g.nodes[static_cast<size_t>(m.node)].step;
                    acts_[k].push_back({Act::Read, i, found, pins(s) ? shapeOf(s) : 0});
                }
            }
            if (!c.pieces[k].ops.empty()) {
                const MOp& last = c.pieces[k].ops.back();
                falls[k] = last.kind != MOp::Kind::Jump && last.kind != MOp::Kind::Ret && last.goesOn;
            }
        }
        // (Every slot at a piece not come to yet: met with what is known on each way in, till nothing changes.)
        std::vector<char> met(c.pieces.size(), 0), waits(c.pieces.size(), 0);
        std::vector<size_t> next;
        auto meet = [&](size_t to, const std::vector<int64_t>& now) {
            bool changed = !met[to];
            if (!met[to]) {
                met[to] = 1;
                in_[to] = now;
            } else {
                const size_t had = in_[to].size();
                std::erase_if(in_[to], [&](int64_t s) { return std::find(now.begin(), now.end(), s) == now.end(); });
                changed = in_[to].size() != had;
            }
            if (changed && !waits[to]) {
                waits[to] = 1;
                next.push_back(to);
            }
        };
        for (const int l : c.entryLabels)
            if (const auto p = at.find(l); p != at.end()) meet(p->second, {});
        while (!next.empty()) {
            const size_t k = next.back();
            next.pop_back();
            waits[k] = 0;
            std::vector<int64_t> now = in_[k];
            for (const Act& x : acts_[k])
                if (x.kind == Act::Goes) meet(static_cast<size_t>(x.slot), now);
                else apply(x, now);
            if (falls[k] && k + 1 < c.pieces.size()) meet(k + 1, now);
        }
        for (size_t k = 0; k < c.pieces.size(); k++)
            if (!met[k]) in_[k].clear();
    }
    // The code gone through in order: a piece begun, and each of its operations done.
    void begin(size_t piece) {
        piece_ = piece;
        act_ = 0;
        now_ = in_[piece];
    }
    void done(size_t op) {
        const std::vector<Act>& acts = acts_[piece_];
        for (; act_ < acts.size() && acts[act_].op <= op; act_++)
            if (acts[act_].kind != Act::Goes) apply(acts[act_], now_);
    }
    bool knows(int64_t slot) const { return std::find(now_.begin(), now_.end(), slot) != now_.end(); }
    // Whether that slot holds an object of a class for certain, one this core may read or not.
    bool holdsOne(int64_t slot) const { return knows(slot | kOne); }
    // The word of a field's place in the program, as it was when this was made: what is known of the slots goes by it.
    uint64_t seen(const Step& s) const {
        const auto at = seen_.find(&s);
        return at == seen_.end() ? 0 : at->second;
    }
    // Whether that slot holds an object of the very layout the step's place saw.
    bool shaped(const Step& s) const { return shapeOf(s) != 0 && knows(s.slot | shapeOf(s)); }
    // Whether a read makes sure of it for those after it: one whose place saw objects of one class alone.
    bool pins(const Step& s) const {
        const auto at = pins_.find(&s);
        return at != pins_.end() && at->second && mixed_.count(s.slot) == 0;
    }


private:
    struct Act {
        enum Kind : uint8_t { Goes, Read, Written, Copied, None } kind;
        size_t op;
        int64_t slot, from;
    };
    std::vector<std::vector<int64_t>> in_;
    std::vector<std::vector<Act>> acts_;
    std::vector<int64_t> now_;
    size_t piece_ = 0, act_ = 0;
    bool firstStays_ = true;
    std::unordered_map<const Step*, uint64_t> seen_;
    std::unordered_map<const Step*, bool> pins_;
    std::unordered_set<int64_t> mixed_;  // slots a read of which met objects of more than one layout: none makes sure there (Drift's moveBullets:
                                         // each place in turn missed till its regions were made again, three times, then no more)
    static constexpr int64_t kOne = int64_t{1} << 32;  // (beside a slot's number: that it holds an object of a class)

    static bool fieldRead(const std::string& s) { return s == "getpv" || s == "getpi" || s == "getpf"; }
    // The layout a step's place saw, as it is noted beside a slot's number (above kOne's bit); 0 for none.
    int64_t shapeOf(const Step& s) const {
        static const bool each = std::getenv("WW_SHAPE_EACH") != nullptr;
        const uint64_t w = seen(s);
        return each || (w >> 63) != 0 ? 0 : static_cast<int64_t>((w >> 32) << 33);
    }
    static bool ofSlot(int64_t v, int64_t slot) { return static_cast<uint32_t>(v) == static_cast<uint32_t>(slot); }
    void apply(const Act& x, std::vector<int64_t>& now) const {
        auto in = [&](int64_t v) { return std::find(now.begin(), now.end(), v) != now.end(); };
        auto put = [&](int64_t v, bool has) {
            const auto at = std::find(now.begin(), now.end(), v);
            if (has && at == now.end()) now.push_back(v);
            else if (!has && at != now.end()) now.erase(at);
        };
        switch (x.kind) {
            case Act::None: {  // (a call: what it does with the object is not known, but the first slot is still the object it was)
                const bool first = firstStays_ && in(kOne);
                std::erase_if(now, [&](int64_t v) { return !first || v == 0 || !ofSlot(v, 0); });
                return;
            }
            case Act::Read:
                put(x.slot, true), put(x.slot | kOne, true);
                if (x.from != 0) {  // (its layout)
                    std::erase_if(now, [&](int64_t v) { return ofSlot(v, x.slot) && (v >> 33) != 0; });
                    now.push_back(x.slot | x.from);
                }
                return;
            case Act::Copied: {
                if (x.slot == x.from) return;
                std::erase_if(now, [&](int64_t v) { return ofSlot(v, x.slot); });
                for (size_t k = 0, n = now.size(); k < n; k++)
                    if (ofSlot(now[k], x.from)) now.push_back(now[k] - x.from + x.slot);
                return;
            }
            default: std::erase_if(now, [&](int64_t v) { return ofSlot(v, x.slot); }); return;
        }
    }
    // What an operation writes, noted; the slot it finds an object in that this core may read, or -1.
    int writes(const Graph& g, const MOp& m, size_t k, size_t i) {
        const Step* s = nullptr;
        switch (m.kind) {
            case MOp::Kind::Step: s = g.nodes[static_cast<size_t>(m.node)].step; break;
            case MOp::Kind::FrameStore: s = &g.states[static_cast<size_t>(m.state)].exit->stores[static_cast<size_t>(m.store)]; break;
            case MOp::Kind::Call:
            case MOp::Kind::Inline:
            case MOp::Kind::Leave: acts_[k].push_back({Act::None, i, 0, 0}); return -1;
            default: return -1;
        }
        if (s == nullptr) return -1;
        if (s->stem == "copyslot") {
            acts_[k].push_back({Act::Copied, i, s->slot, s->slot2});
            return -1;
        }
        if (s->stem.rfind("callnat", 0) == 0 || !slotsOf(*s, reads_, writes_)) {
            acts_[k].push_back({Act::None, i, 0, 0});
            return -1;
        }
        for (const int w : writes_) acts_[k].push_back({Act::Written, i, w, 0});
        const int64_t from = fieldRead(s->stem) && s->ki != 0 ? s->slot : s->stem == "jninst" ? reinterpret_cast<const native::CallInfo*>(static_cast<intptr_t>(s->ki))->f : -1;
        return std::find(writes_.begin(), writes_.end(), static_cast<int>(from)) == writes_.end() ? static_cast<int>(from) : -1;
    }
    std::vector<int> reads_, writes_;
};
}  // namespace

// Which float registers may be read after each operation (0.10.00002): that a value loaded for the next step alone is that step's own to read
// from memory (native::Step::takes).
class Wanted {
public:
    explicit Wanted(const Code& c) : code_(c), in_(c.pieces.size(), 0), after_(c.pieces.size()) {
        for (size_t k = 0; k < c.pieces.size(); k++) at_[c.pieces[k].label] = k;
        for (bool more = true; more;) {
            more = false;
            for (size_t k = c.pieces.size(); k-- > 0;) {
                const uint32_t now = through(k, nullptr);
                if (now != in_[k]) in_[k] = now, more = true;
            }
        }
        for (size_t k = 0; k < c.pieces.size(); k++) through(k, &after_[k]);
    }
    bool after(size_t piece, size_t place, int reg) const { return (after_[piece][place] >> reg & 1) != 0; }

private:
    const Code& code_;
    std::map<int, size_t> at_;
    std::vector<uint32_t> in_;
    std::vector<std::vector<uint32_t>> after_;
    static uint32_t bit(int loc) { return loc >= 0 && !isCell(loc) && locCls(loc) == Float ? uint32_t{1} << locIndex(loc) : 0; }
    uint32_t come(int label) const { return label < 0 ? 0 : in_[at_.at(label)]; }
    uint32_t through(size_t k, std::vector<uint32_t>* after) const {
        const Many<MOp>& ops = code_.pieces[k].ops;
        if (after != nullptr) after->assign(ops.size(), 0);
        uint32_t live = k + 1 < code_.pieces.size() ? in_[k + 1] : 0;
        for (size_t o = ops.size(); o-- > 0;) {
            const MOp& m = ops[o];
            if (m.kind == MOp::Kind::Jump || m.kind == MOp::Kind::Ret || (m.kind == MOp::Kind::Step && !m.goesOn)) live = 0;
            if (after != nullptr) (*after)[o] = live;
            for (const auto& [l, v] : m.writes) live &= ~bit(l);
            if (m.kind == MOp::Kind::Move || m.kind == MOp::Kind::SlotLoad) live &= ~bit(m.dst);
            if (m.kind == MOp::Kind::Move) live |= bit(m.src);
            for (const auto& [l, v] : m.reads) live |= bit(l);
            live |= come(m.jump) | come(m.exit);
        }
        return live;
    }
};

std::vector<std::pair<uint32_t, void*>> emit(const Graph& g, const Code& c, std::vector<std::string>* names) {
    const Region& r = *g.region;
    Assembler a;
    a.contextSlot = r.contextSlot;
    a.name = r.name + " (ssa)";
    std::map<int, int> label;  // the code's labels, the assembler's
    for (const Piece& pc : c.pieces) label[pc.label] = a.label();
    bool anew = true;  // (the next step may be come to from elsewhere)
    auto add = [&](const std::string& n) -> native::Step& {
        if (names != nullptr) names->push_back(n);
        native::Step& st = a.add(n);
        st.fresh = std::exchange(anew, false);
        return st;
    };
    auto regName = [](const std::string& stem, const std::vector<int>& regs) {
        std::string s = stem;
        for (int k : regs) s += "_" + std::to_string(k);
        return s;
    };
    auto fill = [](native::Step& st, const ssa::Step& s) {
        st.ki = s.ki;
        st.kf = s.kf;
        st.slot = s.slot;
        st.slot2 = s.slot2;
        st.ret = s.ret;
        st.proven = s.proven;
        st.sure = s.sure;
    };
    // (Which slots hold an object this core may read: Readable. WW_FIELDS_UNSEEN=1: none known.)
    static const bool unseen = std::getenv("WW_FIELDS_UNSEEN") != nullptr;
    Readable readable(g, c);
    auto fieldRead = [&](native::Step& st, const ssa::Step& s) {
        const uint64_t seen = readable.seen(s);  // (a read, a look before a loop, a number or a bool written: none of any other)
        if (seen == 0) return;
        static const bool setLong = std::getenv("WW_SET_FIELD_LONG") != nullptr;
        if (setLong && s.stem.rfind("setp", 0) == 0) return;
        st.seen = seen;
        st.readable = readable.knows(s.slot);
        st.one = readable.holdsOne(s.slot);
        st.shaped = readable.shaped(s);
        st.pins = readable.pins(s) && !st.shaped;
    };
    // The list whose items' address the last of these steps left in the steps' own register, and steps that leave it there (0.10.00002):
    // Frostfang's solver reads twenty Float4s of one row, their address read from the context again for each. WW_BASE_EACH=1: as before.
    static const bool baseEach = std::getenv("WW_BASE_EACH") != nullptr;
    // (And the slot whose object a read of its field left there.)
    int64_t holds = -1;
    // Steps that change no list, nor where one's items are (0.10.00002): the address stays where the step's own code leaves that register alone, which
    // the code written tells. WW_BASE_SHORT=1: lost by all but `leaves`, as before.
    static const bool shortList = std::getenv("WW_BASE_SHORT") != nullptr;
    static const std::unordered_set<std::string_view> passes{
        "addi", "subi", "muli", "addik", "subik", "mulik", "waddi", "wsubi", "wmuli", "waddik", "wsubik", "wmulik", "addwi", "addwik", "inci", "deci", "negi", "divik", "modik", "andi", "ori",
        "xori", "andik", "orik", "xorik", "shlik", "shrik", "ushrik", "mini", "maxi", "wnegi", "pickltk", "pickeqk", "pickf", "setik", "setfk", "addf", "subf", "mulf", "divf", "addfk", "subfk", "mulfk", "divfk", "negf", "absf", "sqrtf",
        "minf", "maxf", "itof", "eqik", "eqii", "eqfk", "eqff", "notflag", "loadflag", "jfalse", "jtrue", "jltii", "jleii", "jgtii", "jgeii", "jeqii", "jneii", "jltik", "jleik", "jgtik", "jgeik", "jeqik",
        "jneik", "jnltii", "jnleii", "jngtii", "jngeii", "jneqii", "jnneii", "jnltik", "jnleik", "jngtik", "jngeik", "jneqik", "jnneik", "jltff", "jleff", "jgtff", "jgeff", "jeqff", "jneff", "jltfk",
        "jlefk", "jgtfk", "jgefk", "jeqfk", "jnefk", "jnltff", "jnleff", "jngtff", "jngeff", "jneqff", "jnneff", "jnltfk", "jnlefk", "jngtfk", "jngefk", "jneqfk", "jnnefk", "storei", "storef", "loadi",
        "loadf", "chkf", "chkint", "rcntae", "rcntai", "rcntde", "rcntdi", "v2neg", "v4neg", "v2abs", "v4abs", "v2lane", "v4lane", "v2sum", "v4sum", "v2all", "v4all", "v2lt", "v2le", "v2eq", "v4eq",
        "v2div", "v4div", "v2sqrt", "v4sqrt", "v4of", "vnot"};
    auto kept = [](native::Step& st) -> native::Step& {
        if (!baseEach) st.base = native::Step::Base::Kept;
        return st;
    };
    bool zeroed = false;  // (the step before set a slot to null: its nothing is in a register still)
    auto keepsBase = [&](native::Step* st, std::string_view stem) {
        if (st != nullptr && (stem == "getpv" || stem == "getpi" || stem == "getpf")) {
            // (As steps_x64.cpp's seenField: read by the layout in the code, unless kept as another kind of number.)
            const uint64_t w = st->seen;
            const bool here = (w >> 32) != 0 && (w >> 63) == 0 && (stem == "getpv" || (w & 0x80) == 0 || (w & 3) == (stem == "getpi" ? 2u : 3u));
            st->held = !baseEach && here && st->readable && holds == st->slot;
            holds = here && !(stem == "getpv" && st->slot2 == st->slot) ? st->slot : -1;
            return;
        }
        static const std::set<std::string_view> through{"hidxv4", "hidxv2", "hsetv4", "hsetv2", "hidxof", "hsetof", "hidxos", "hsetos", "hidxo32", "hseto32", "hidxow", "hsetow", "hidxw", "hidxf", "hsetf",
                                                        "hidxpb", "hidxpi", "hidxpf", "hidxps", "hldsm", "hstsm"};
        static const std::set<std::string_view> leaves{"homesf", "homelf", "homesi", "homeli", "movi", "movf", "v4low", "v4high", "vfirsts", "vlasts", "vand", "vandn", "vor",
                                                       "v4add", "v4sub", "v4mul", "v4min", "v4max", "v4lt", "v4le", "v4neg", "v2add", "v2sub", "v2mul", "v2min", "v2max"};
        using Base = native::Step::Base;
        const bool stays = stem == "hchkat" || stem == "hchkall" || leaves.count(stem) != 0;
        if (!baseEach) st->base = through.count(stem) != 0 ? Base::Reads : stays ? Base::Kept : !shortList && passes.count(stem) != 0 ? Base::Passed : Base::Lost;
        if (!stays) holds = -1;
    };
    // A step of two float registers whose second the step before has just loaded, nothing after it reading that one (WW_LOAD_APART=1: not).
    static const bool loadApart = std::getenv("WW_LOAD_APART") != nullptr;
    const bool taking = !WW_ARM64 && !loadApart && native::emitting() && native::processor().avx;
    std::optional<Wanted> wanted;
    if (taking) wanted.emplace(c);
    static const std::set<std::string_view> takers{"addf", "subf", "mulf", "divf", "v4add", "v4sub", "v4mul", "v4div", "v4min", "v4max", "v4eq", "v4lt", "v4le", "v2add", "v2sub",
                                                   "v2mul", "v2div", "v2min", "v2max", "v2eq", "v2lt", "v2le", "vand", "vandn", "vor", "v4low", "v4high", "vfirsts", "vlasts"};
    static const std::set<std::string_view> turned{"v4add", "v4mul", "v4eq", "v2add", "v2mul", "v2eq", "vand", "vor"};
    static const std::set<std::string_view> loads{"hidxv4", "hidxv2", "hidxf", "hidxfk", "hidxof", "loadf", "getpf"};
    int loadedReg = -1;  // (the float register the step before may have loaded last)
    for (size_t piece = 0; piece < c.pieces.size(); piece++) {
        const Piece& pc = c.pieces[piece];
        loadedReg = -1;
        a.at(label.at(pc.label));
        readable.begin(piece);
        holds = -1;
        anew = true;
        zeroed = false;
        for (size_t place = 0; place < pc.ops.size(); place++) {
            const MOp& m = pc.ops[place];
            if (place > 0) readable.done(place - 1);
            if (m.kind != MOp::Kind::Step && m.kind != MOp::Kind::Move) holds = -1;
            const bool nothing = std::exchange(zeroed, false);
            const int before = std::exchange(loadedReg, -1);
            switch (m.kind) {
                case MOp::Kind::Step: {
                    const ssa::Step& s = *g.nodes[static_cast<size_t>(m.node)].step;
                    // (A move to the register it is in: nothing.)
                    if ((s.stem == "movi" || s.stem == "movf") && m.regs.size() == 2 && m.regs[0] == m.regs[1]) break;
                    std::vector<int> regs = m.regs;
                    bool takes = false;
                    if (taking && before >= 0 && regs.size() == 3 && m.jump < 0 && m.exit < 0 && takers.count(s.stem) != 0) {
                        if (regs[1] == before && regs[2] != before && turned.count(s.stem) != 0) std::swap(regs[1], regs[2]);
                        takes = regs[2] == before && regs[1] != before && (regs[0] == before || !wanted->after(piece, place, before));
                        if (!takes) regs = m.regs;
                    }
                    if (taking && loads.count(s.stem) != 0) loadedReg = m.regs[0];
                    native::Step& st = add(regName(s.stem, regs));
                    st.takes = takes;
                    fill(st, s);
                    if (!unseen) fieldRead(st, s);
                    keepsBase(&st, s.stem);
                    if (s.stem == "nullslot") st.based = nothing, zeroed = true;
                    if (m.jump >= 0) st.jump = label.at(m.jump);
                    if (m.exit >= 0) st.exit = label.at(m.exit);
                    break;
                }
                case MOp::Kind::Move: {
                    if (m.src == m.dst) break;  // (a value become a phi's where it is)
                    const bool fromCell = isCell(m.src), toCell = isCell(m.dst);
                    const int cls = fromCell ? locCls(m.dst) : locCls(m.src);
                    const bool f = cls == Float;
                    if (fromCell && toCell) {
                        // (One cell to another, as a cycle broken through cell 31 may leave: through the
                        // step's own scratch register, none of the region's.)
                        holds = -1;
                        native::Step& st = add("homecopy");
                        st.slot = locIndex(m.dst);
                        st.slot2 = locIndex(m.src);
                    } else if (!fromCell && !toCell) {
                        kept(add(std::string(f ? "movf_" : "movi_") + std::to_string(locIndex(m.dst)) + "_" + std::to_string(locIndex(m.src))));
                    } else if (fromCell) {
                        kept(add(std::string(f ? "homelf_" : "homeli_") + std::to_string(locIndex(m.dst)))).slot = locIndex(m.src);
                        if (f) loadedReg = locIndex(m.dst);
                    } else {
                        kept(add(std::string(f ? "homesf_" : "homesi_") + std::to_string(locIndex(m.src)))).slot = locIndex(m.dst);
                    }
                    break;
                }
                case MOp::Kind::SlotLoad: {
                    const Load& l = *g.nodes[static_cast<size_t>(m.node)].load;
                    add(std::string(l.reg.cls == Float ? "loadf_" : "loadi_") + std::to_string(locIndex(m.dst))).slot = l.reg.slot;
                    break;
                }
                case MOp::Kind::Check: {
                    const Load& l = *g.nodes[static_cast<size_t>(m.node)].load;
                    native::Step& st = add(checkOf(g, g.nodes[static_cast<size_t>(m.node)]));
                    st.slot = l.reg.slot;
                    st.exit = label.at(m.exit);
                    break;
                }
                case MOp::Kind::FrameStore: {
                    const ssa::Step& s = g.states[static_cast<size_t>(m.state)].exit->stores[static_cast<size_t>(m.store)];
                    native::Step& st = add(regName(s.stem, m.regs));
                    fill(st, s);
                    if (s.stem == "nullslot") st.based = nothing, zeroed = true;
                    break;
                }
                case MOp::Kind::Jump: add("jump").jump = label.at(m.jump); break;
                case MOp::Kind::Ret:
                    // (Where another region of the function's has a way in there, on into that one: step link, 0.10.00002.)
                    if (const void* const cell = (static_cast<uint64_t>(m.ret) >> 48) == 0 && native::linkFor ? native::linkFor(static_cast<uint32_t>(m.ret)) : nullptr; cell != nullptr)
                        add("link").ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(cell));
                    add("ret").ret = m.ret;
                    break;
                case MOp::Kind::Call: {
                    // (Through a table of each class's method, part 7.4: ncallv.)
                    // (A callee with places, 0.9.50277: where they start found first, plcnext, where the context has it not yet.)
                    if (static_cast<const native::CallInfo*>(m.call)->placeCount > 0) add("plcnext");
                    // (One that makes an object and calls its class's initializer on it, 0.9.50277: the object made first, mkblank.)
                    if (const native::CallInfo* const made = static_cast<const native::CallInfo*>(m.call); made->makes != nullptr) {
                        native::Step& blank = add("mkblank");
                        blank.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(made->makes));
                        blank.slot = made->calleeAt;
                        blank.slot2 = made->calleeAt + made->calleeEnd;
                        blank.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(made->blank));
                    }
                    native::Step& st = add(static_cast<const native::CallInfo*>(m.call)->table != nullptr ? "ncallv" : "ncall");
                    st.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(m.call));
                    st.jump = label.at(m.jump);
                    if (m.exit >= 0) st.exit = label.at(m.exit);  // (a chain's VM call, past the other classes' checks)
                    break;
                }
                case MOp::Kind::Inline: {  // (emitter plan part 7)
                    native::Step& st = add("inl");
                    st.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(m.call));
                    st.jump = label.at(m.jump);
                    if (m.exit >= 0) st.exit = label.at(m.exit);
                    break;
                }
                case MOp::Kind::Leave: {
                    native::Step& st = add("nleft");
                    st.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(m.call));
                    st.slot2 = m.ret;
                    break;
                }
            }
        }
    }
    void* code = a.finish({});
    if (code == nullptr) return {};
    std::vector<std::pair<uint32_t, void*>> out;
    for (size_t e = 0; e < r.entries.size(); e++)
        if (r.entries[e].way) out.emplace_back(r.entries[e].at, a.address(label.at(c.entryLabels[e])));
    return out;
}

}  // namespace ww::native::ssa
