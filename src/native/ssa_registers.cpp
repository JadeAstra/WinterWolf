// The SSA tier's registers (emitter plan part S, step S.2): each value of a region's graph given a
// register, or a cell of the region's where there are too few, by linear scan over the graph laid
// out in the code's order; then the code laid out with them (ssa_graph.h's Code), moves where a
// value's place changes, and a check that walks that code.
//
// How (Wimmer and Mössenböck, "Optimized Interval Splitting in a Linear Scan Register Allocator",
// 2005; Wimmer and Franz, "Linear Scan Register Allocation on SSA Form", 2010):
//   - The blocks laid out as the code will be: the first way in, the code in order (a way on from
//     an instruction the VM comes back in at, in its place), the ways back in that jumps go to,
//     the other ways in. Each block's start, and each node, a place; a node reads at an even
//     place (2k) and writes at the odd one after (2k+1).
//   - Where each value is live, as ranges of places, and where it is used (a step's operands and
//     answers want a register there; a way out's frame state and a phi only want it somewhere).
//   - A step that changes a value in place (a register it both reads and writes, as inci does)
//     has its answer given the register its operand is in: the two are one interval (a "web").
//     Where the operand is wanted after the step, a copy of it is made first, which the step
//     then changes.
//   - The flag's values are always in its register (the region's i9).
//   - A step that writes its answer before it may leave (native::writesBeforeLeaving): what its
//     way out reads is kept live past the write, so that it gets no register of theirs.
//   - The scan: each interval in the order it starts, given a register free for all of it, or
//     for its start (the rest split off to be given one later); where none is free, the one used
//     furthest ahead (it or another) is split there and kept in its cell till just before its
//     next use that wants a register. A value kept in its cell anywhere is written there each
//     time it is made, so that going into the cell is never a move.
//   - Then the moves: where a value's place changes within a block, before the node there;
//     between blocks, on each edge, the value where the edge leaves to where it arrives, and
//     each phi its value from that way, as moves done at once (in a circle, one through the
//     last cell).
#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "native.h"
#include "ssa.h"
#include "ssa_graph.h"

namespace ww::native::ssa {

namespace {

[[noreturn]] void refuse(const std::string& why) { throw std::runtime_error(why); }
constexpr int kNever = INT_MAX;
// The last cell is the one a circle of moves goes through.
constexpr int kSwapCell = kRegionHomes - 1;

struct Range {
    int from, to;  // both included
};
struct Use {
    int pos;
    bool needsReg;
    // A wish, not a need: where a value carried round a loop and used in it is wanted in a register
    // at the loop's end (its use in the next time round, which the order of places does not show).
    bool soft = false;
};
struct Interval {
    int web = -1;
    int cls = 0;
    std::vector<Range> ranges;
    std::vector<Use> uses;
    int reg = -1;         // its register, or -1
    bool fixed = false;   // the flag's
    bool inCell = false;  // kept in its web's cell
    int start() const { return ranges.front().from; }
    int end() const { return ranges.back().to; }
    bool covers(int p) const {
        for (const Range& r : ranges) {
            if (p < r.from) return false;
            if (p <= r.to) return true;
        }
        return false;
    }
    // The first place both cover.
    int intersect(const Interval& o) const {
        size_t i = 0, j = 0;
        while (i < ranges.size() && j < o.ranges.size()) {
            const int lo = std::max(ranges[i].from, o.ranges[j].from), hi = std::min(ranges[i].to, o.ranges[j].to);
            if (lo <= hi) return lo;
            if (ranges[i].to < o.ranges[j].to) i++;
            else j++;
        }
        return kNever;
    }
    int lastRegUseBefore(int p) const {
        int last = -1;
        for (const Use& u : uses)
            if (u.pos < p && u.needsReg && !u.soft) last = u.pos;
        return last;
    }
    int nextRegUse(int p) const {
        for (const Use& u : uses)
            if (u.pos >= p && u.needsReg && !u.soft) return u.pos;
        return kNever;
    }
    int nextWant(int p) const {  // (wishes too)
        for (const Use& u : uses)
            if (u.pos >= p && u.needsReg) return u.pos;
        return kNever;
    }
};

int evenAtMost(int p) { return p & ~1; }

// What a step's family is called by (its stem with no registers): for writesBeforeLeaving.
bool writesFirst(const Node& n) { return n.kind == NodeKind::Step && n.step != nullptr && writesBeforeLeaving(n.step->stem); }

struct PMove {
    int src, dst, value, asValue;
};

class Allocator {
public:
    Allocator(Graph& g, bool checking) : g_(g), r_(*g.region), checking_(checking) {}

    void run(Code& out) {
        static const bool trace = std::getenv("WW_SSA_TRACE") != nullptr;
        auto said = [&](const char* what) {
            if (trace) std::fprintf(stderr, "ssa registers %s: %s\n", r_.name.c_str(), what);
        };
        layoutBlocks();
        numberPositions();
        liveness();
        if (propagateCopies()) {
            numberPositions();
            liveness();
        }
        said("live");
        if (insertCopies()) {
            numberPositions();
            liveness();
        }
        said("copies");
        makeWebs();
        buildIntervals();
        said("intervals");
        scan();
        said("scanned");
        giveCells();
        makeCode(out);
        said("code");
    }

private:
    Graph& g_;
    const Region& r_;
    bool checking_ = true;  // (the intervals checked for meeting in one register: WW_SSA_CHECK)
    std::vector<int> layout_, layoutPlace_;
    std::vector<int> beginPos_, endPos_, pos_;
    size_t words_ = 0;
    std::vector<std::vector<uint64_t>> liveIn_, liveOut_;
    std::vector<std::pair<int, int>> ties_;  // (operand, answer): one interval
    std::vector<int> webOf_;
    std::vector<int> webCls_;
    std::vector<std::vector<int>> children_;  // by web: its intervals, by where they start
    std::vector<Interval> iv_;
    std::vector<int> fixed_;
    std::vector<std::set<int>> hints_;  // by web: webs it would be well in the same register as
    std::vector<int> cellOf_;           // by web
    int cells_ = 0;

    int nregs(int cls) const { return cls == Float ? r_.floatRegisters : r_.intRegisters; }
    int clsOf(int v) const { return g_.values[static_cast<size_t>(v)].reg.cls; }
    bool isFlag(int v) const { return g_.values[static_cast<size_t>(v)].reg.slot == r_.flagSlot && clsOf(v) == Int; }

    // ---- Moves left out: a value moved to another register read where it is (copy propagation) ----

    // Each move of one value to another (movi, movf) left out of its block, every read of what it
    // made reading what it moved instead: in SSA they are the same value, so no move is needed,
    // and no register is given to the copy (the first tier, where both ends get one register,
    // makes the move nothing; given two, it is a move each time round). Not the flag's.
    bool propagateCopies() {
        constexpr int kOut = INT_MAX;  // (read past its block)
        // The last of block b's nodes (its place there) that reads v; kOut where v leaves the block.
        auto lastRead = [&](int v, int b) {
            if (liveOutHas(b, v)) return kOut;
            const std::vector<int>& nodes = g_.blocks[static_cast<size_t>(b)].nodes;
            int last = -1;
            for (size_t j = 0; j < nodes.size(); j++) {
                const Node& n = g_.nodes[static_cast<size_t>(nodes[j])];
                if (n.kind == NodeKind::Phi) continue;  // (its reads are its predecessors')
                bool reads = false;
                earlyReads(n, [&](int x) { reads = reads || x == v; });
                lateReads(n, [&](int x) { reads = reads || x == v; });
                if (reads) last = static_cast<int>(j);
            }
            return last;
        };
        std::vector<int> same(g_.values.size());
        for (size_t v = 0; v < same.size(); v++) same[v] = static_cast<int>(v);
        std::vector<char> gone(g_.nodes.size(), 0);
        bool any = false;
        for (int b : layout_)
            for (int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind != NodeKind::Step) continue;
                const Step& s = *n.step;
                if ((s.stem != "movi" && s.stem != "movf") || n.uses.size() != 1 || n.defs.size() != 1 || n.exitState >= 0 || n.jumpState >= 0) continue;
                const int from = n.uses[0], to = n.defs[0];
                if (isFlag(from) || isFlag(to) || clsOf(from) != clsOf(to) || same[static_cast<size_t>(from)] != from) continue;
                // Only where what is moved is live as long as the copy is read: reading it there in
                // place of the copy keeps nothing live longer than it was.
                const int copyLast = lastRead(to, b);
                if (copyLast == kOut || lastRead(from, b) < copyLast) continue;  // (a copy read past its block: kept)
                same[static_cast<size_t>(to)] = from;
                gone[static_cast<size_t>(id)] = 1;
                any = true;
            }
        if (!any) return false;
        for (Node& n : g_.nodes)
            for (int& u : n.uses) u = same[static_cast<size_t>(u)];
        for (FrameState& fs : g_.states)
            for (auto& list : fs.uses)
                for (int& u : list) u = same[static_cast<size_t>(u)];
        for (Block& b : g_.blocks) std::erase_if(b.nodes, [&](int id) { return gone[static_cast<size_t>(id)] != 0; });
        g_.copiesPropagated = true;
        return true;
    }

    // ---- The layout, and places ----

    void layoutBlocks() {
        auto reached = [&](int b) { return g_.blocks[static_cast<size_t>(b)].order >= 0; };
        layout_.push_back(g_.entryBlocks[0]);
        for (size_t b = 0; b < g_.blocks.size(); b++) {
            const Block& bl = g_.blocks[b];
            if (reached(static_cast<int>(b)) && (bl.kind == BlockKind::Code || (bl.kind == BlockKind::Reentry && bl.onFall))) layout_.push_back(static_cast<int>(b));
        }
        for (size_t b = 0; b < g_.blocks.size(); b++) {
            const Block& bl = g_.blocks[b];
            if (reached(static_cast<int>(b)) && bl.kind == BlockKind::Reentry && !bl.onFall) layout_.push_back(static_cast<int>(b));
        }
        for (size_t e = 1; e < g_.entryBlocks.size(); e++)
            if (reached(g_.entryBlocks[e])) layout_.push_back(g_.entryBlocks[e]);
        layoutPlace_.assign(g_.blocks.size(), -1);
        for (size_t k = 0; k < layout_.size(); k++) layoutPlace_[static_cast<size_t>(layout_[k])] = static_cast<int>(k);
    }
    void numberPositions() {
        beginPos_.assign(g_.blocks.size(), -1);
        endPos_.assign(g_.blocks.size(), -1);
        pos_.assign(g_.nodes.size(), -1);
        int slot = 0;
        for (int b : layout_) {
            beginPos_[static_cast<size_t>(b)] = 2 * slot++;
            for (int n : g_.blocks[static_cast<size_t>(b)].nodes) {
                if (g_.nodes[static_cast<size_t>(n)].kind == NodeKind::Phi) pos_[static_cast<size_t>(n)] = beginPos_[static_cast<size_t>(b)];
                else pos_[static_cast<size_t>(n)] = 2 * slot++;
            }
            endPos_[static_cast<size_t>(b)] = 2 * slot - 1;
        }
    }

    // ---- What each node reads: early (before it writes) and late (after) ----

    template <class F>
    void stateReads(int st, F f) const {
        if (st < 0) return;
        for (const auto& u : g_.states[static_cast<size_t>(st)].uses)
            for (int v : u) f(v);
    }
    // Whether v is an operand node n changes in place (a register its step both reads and writes).
    static bool tiedOperand(const Node& n, int v) {
        if (n.kind != NodeKind::Step) return false;
        const Step& s = *n.step;
        for (size_t j = 0; j < n.uses.size() && j < s.uses.size(); j++)
            if (n.uses[j] == v && std::find(s.defs.begin(), s.defs.end(), s.uses[j]) != s.defs.end()) return true;
        return false;
    }
    // Reads after the node's writes: its jump to a way out's state; a way out's, where its step
    // writes before it may leave (so kept past that write), but for an operand it changes in
    // place, which the step puts back before it leaves (steps_x64.cpp's checked steps).
    template <class F>
    void lateReads(const Node& n, F f) const {
        if (n.kind != NodeKind::Step) return;
        stateReads(n.jumpState, f);
        if (writesFirst(n))
            stateReads(n.exitState, [&](int v) {
                if (!tiedOperand(n, v)) f(v);
            });
    }
    // And before them: its operands, its way out's state (where its step leaves before writing;
    // and an operand changed in place, which is as it was where it leaves), a WriteBack's state.
    template <class F>
    void earlyReads(const Node& n, F f) const {
        if (n.kind == NodeKind::WriteBack) {
            stateReads(n.jumpState, f);
            return;
        }
        if (n.kind == NodeKind::Step)
            stateReads(n.exitState, [&](int v) {
                if (!writesFirst(n) || tiedOperand(n, v)) f(v);
            });
        if (n.kind == NodeKind::Step || n.kind == NodeKind::Copy)
            for (int v : n.uses) f(v);
    }

    // ---- Where each value is live as each block starts and ends ----

    void liveness() {
        const size_t nb = g_.blocks.size(), nv = g_.values.size();
        words_ = (nv + 63) / 64;
        auto on = [](std::vector<uint64_t>& b, int k) { b[static_cast<size_t>(k) / 64] |= uint64_t{1} << (k % 64); };
        auto off = [](std::vector<uint64_t>& b, int k) { b[static_cast<size_t>(k) / 64] &= ~(uint64_t{1} << (k % 64)); };
        std::vector<std::vector<uint64_t>> gen(nb, std::vector<uint64_t>(words_, 0)), kill(nb, std::vector<uint64_t>(words_, 0)), phiOut(nb, std::vector<uint64_t>(words_, 0));
        for (int b : layout_) {
            const Block& bl = g_.blocks[static_cast<size_t>(b)];
            std::vector<uint64_t> live(words_, 0);
            for (auto it = bl.nodes.rbegin(); it != bl.nodes.rend(); ++it) {
                const Node& n = g_.nodes[static_cast<size_t>(*it)];
                if (n.kind == NodeKind::Phi) {
                    off(live, n.defs[0]);
                    on(kill[static_cast<size_t>(b)], n.defs[0]);
                    for (size_t k = 0; k < n.uses.size(); k++) on(phiOut[static_cast<size_t>(bl.preds[k])], n.uses[k]);
                    continue;
                }
                lateReads(n, [&](int v) { on(live, v); });
                for (int d : n.defs) {
                    off(live, d);
                    on(kill[static_cast<size_t>(b)], d);
                }
                earlyReads(n, [&](int v) { on(live, v); });
            }
            gen[static_cast<size_t>(b)] = live;
        }
        liveIn_.assign(nb, std::vector<uint64_t>(words_, 0));
        liveOut_.assign(nb, std::vector<uint64_t>(words_, 0));
        for (bool changed = true; changed;) {
            changed = false;
            for (auto it = layout_.rbegin(); it != layout_.rend(); ++it) {
                const size_t b = static_cast<size_t>(*it);
                std::vector<uint64_t> out = phiOut[b];
                for (int s : g_.blocks[b].succs)
                    for (size_t w = 0; w < words_; w++) out[w] |= liveIn_[static_cast<size_t>(s)][w];
                std::vector<uint64_t> in(words_);
                for (size_t w = 0; w < words_; w++) in[w] = gen[b][w] | (out[w] & ~kill[b][w]);
                if (out != liveOut_[b] || in != liveIn_[b]) {
                    liveOut_[b] = std::move(out);
                    liveIn_[b] = std::move(in);
                    changed = true;
                }
            }
        }
    }
    bool liveOutHas(int b, int v) const { return (liveOut_[static_cast<size_t>(b)][static_cast<size_t>(v) / 64] >> (v % 64)) & 1; }

    // ---- Copies before steps that change a value in place where it is wanted after ----

    // Whether value v is read after node `at` (the k-th of its block's nodes), or leaves its block.
    bool readAfter(int v, int block, size_t k) const {
        const Block& bl = g_.blocks[static_cast<size_t>(block)];
        bool found = false;
        lateReads(g_.nodes[static_cast<size_t>(bl.nodes[k])], [&](int x) { found = found || x == v; });
        for (size_t j = k + 1; j < bl.nodes.size() && !found; j++) {
            const Node& n = g_.nodes[static_cast<size_t>(bl.nodes[j])];
            earlyReads(n, [&](int x) { found = found || x == v; });
            lateReads(n, [&](int x) { found = found || x == v; });
        }
        return found || liveOutHas(block, v);
    }
    bool insertCopies() {
        bool any = false;
        for (int b : layout_) {
            for (size_t k = 0; k < g_.blocks[static_cast<size_t>(b)].nodes.size(); k++) {
                const int id = g_.blocks[static_cast<size_t>(b)].nodes[k];
                if (g_.nodes[static_cast<size_t>(id)].kind != NodeKind::Step) continue;
                const Step& s = *g_.nodes[static_cast<size_t>(id)].step;
                for (size_t dj = 0; dj < s.defs.size(); dj++) {
                    const Reg x = s.defs[dj];
                    if (x.slot == r_.flagSlot) continue;  // (always in its own register)
                    const auto at = std::find(s.uses.begin(), s.uses.end(), x);
                    if (at == s.uses.end()) continue;
                    const int u = g_.nodes[static_cast<size_t>(id)].uses[static_cast<size_t>(at - s.uses.begin())];
                    const int d = g_.nodes[static_cast<size_t>(id)].defs[dj];
                    if (!readAfter(u, b, k)) {
                        ties_.emplace_back(u, d);
                        continue;
                    }
                    // A copy, which the step changes in place: the operand itself is left as it is.
                    g_.nodes.push_back(Node{});
                    const int copy = static_cast<int>(g_.nodes.size()) - 1;
                    g_.values.push_back(Value{g_.values[static_cast<size_t>(u)].reg, copy});
                    const int c = static_cast<int>(g_.values.size()) - 1;
                    Node& cn = g_.nodes[static_cast<size_t>(copy)];
                    cn.kind = NodeKind::Copy;
                    cn.block = b;
                    cn.uses = {u};
                    cn.defs = {c};
                    Node& n = g_.nodes[static_cast<size_t>(id)];
                    for (size_t j = 0; j < s.uses.size(); j++)
                        if (s.uses[j] == x && n.uses[j] == u) n.uses[j] = c;
                    std::vector<int>& nodes = g_.blocks[static_cast<size_t>(b)].nodes;
                    nodes.insert(nodes.begin() + static_cast<std::ptrdiff_t>(k), copy);
                    k++;
                    ties_.emplace_back(c, d);
                    any = true;
                }
            }
        }
        return any;
    }

    // ---- Webs: values that must share a register (a step's operand and the answer it makes of it in place) ----

    void makeWebs() {
        const size_t nv = g_.values.size();
        std::vector<int> parent(nv);
        for (size_t v = 0; v < nv; v++) parent[v] = static_cast<int>(v);
        std::function<int(int)> root = [&](int v) { return parent[static_cast<size_t>(v)] == v ? v : parent[static_cast<size_t>(v)] = root(parent[static_cast<size_t>(v)]); };
        for (const auto& [a, b] : ties_) parent[static_cast<size_t>(root(a))] = root(b);
        std::map<int, int> web;
        webOf_.assign(nv, -1);
        for (size_t v = 0; v < nv; v++) {
            const int rt = root(static_cast<int>(v));
            auto [it, added] = web.emplace(rt, static_cast<int>(web.size()));
            webOf_[v] = it->second;
        }
        webCls_.assign(web.size(), 0);
        for (size_t v = 0; v < nv; v++) webCls_[static_cast<size_t>(webOf_[v])] = clsOf(static_cast<int>(v));
        hints_.assign(web.size(), {});
        auto hint = [&](int a, int b) {
            const int wa = webOf_[static_cast<size_t>(a)], wb = webOf_[static_cast<size_t>(b)];
            if (wa == wb || webCls_[static_cast<size_t>(wa)] != webCls_[static_cast<size_t>(wb)]) return;
            hints_[static_cast<size_t>(wa)].insert(wb);
            hints_[static_cast<size_t>(wb)].insert(wa);
        };
        for (int b : layout_)
            for (int id : g_.blocks[static_cast<size_t>(b)].nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind == NodeKind::Phi)
                    for (int u : n.uses) hint(n.defs[0], u);
                else if (n.kind == NodeKind::Copy) hint(n.defs[0], n.uses[0]);
                else if (n.kind == NodeKind::Step && (n.step->stem == "movi" || n.step->stem == "movf") && n.uses.size() == 1 && n.defs.size() == 1) hint(n.defs[0], n.uses[0]);
            }
    }

    // ---- Intervals ----

    void buildIntervals() {
        const size_t nv = g_.values.size();
        std::vector<std::vector<Range>> rv(nv);
        std::vector<std::vector<Use>> uv(nv);
        auto addRange = [&](int v, int from, int to) {
            std::vector<Range>& rs = rv[static_cast<size_t>(v)];
            if (!rs.empty() && rs.front().from <= to + 1) {
                rs.front().from = std::min(rs.front().from, from);
                rs.front().to = std::max(rs.front().to, to);
            } else {
                rs.insert(rs.begin(), Range{from, to});
            }
        };
        auto setFrom = [&](int v, int p) {
            std::vector<Range>& rs = rv[static_cast<size_t>(v)];
            if (rs.empty() || rs.front().from > p) rs.insert(rs.begin(), Range{p, p});  // (made and never read)
            else rs.front().from = p;
        };
        for (auto bt = layout_.rbegin(); bt != layout_.rend(); ++bt) {
            const int b = *bt;
            const Block& bl = g_.blocks[static_cast<size_t>(b)];
            const int begin = beginPos_[static_cast<size_t>(b)], end = endPos_[static_cast<size_t>(b)];
            for (size_t w = 0; w < words_; w++)
                for (uint64_t bits = liveOut_[static_cast<size_t>(b)][w]; bits != 0; bits &= bits - 1) addRange(static_cast<int>(w * 64 + static_cast<size_t>(std::countr_zero(bits))), begin, end);
            for (auto it = bl.nodes.rbegin(); it != bl.nodes.rend(); ++it) {
                const Node& n = g_.nodes[static_cast<size_t>(*it)];
                if (n.kind == NodeKind::Phi) {
                    setFrom(n.defs[0], begin + 1);
                    uv[static_cast<size_t>(n.defs[0])].push_back(Use{begin + 1, false});
                    continue;
                }
                const int p = pos_[static_cast<size_t>(*it)];
                lateReads(n, [&](int v) {
                    addRange(v, begin, p + 1);
                    uv[static_cast<size_t>(v)].push_back(Use{p + 1, false});
                });
                for (int d : n.defs) {
                    setFrom(d, p + 1);
                    uv[static_cast<size_t>(d)].push_back(Use{p + 1, true});
                }
                // (earlyReads': a way out's state wants its values anywhere, a step's operands in registers.)
                auto anywhere = [&](int v) {
                    addRange(v, begin, p);
                    uv[static_cast<size_t>(v)].push_back(Use{p, false});
                };
                if (n.kind == NodeKind::WriteBack) stateReads(n.jumpState, anywhere);
                if (n.kind == NodeKind::Step)
                    stateReads(n.exitState, [&](int v) {
                        if (!writesFirst(n) || tiedOperand(n, v)) anywhere(v);
                    });
                if (n.kind == NodeKind::Step || n.kind == NodeKind::Copy)
                    for (int v : n.uses) {
                        addRange(v, begin, p);
                        uv[static_cast<size_t>(v)].push_back(Use{p, true});
                    }
            }
        }
        // One interval for each web: its values' ranges together (which never meet: one ends where
        // the step that changes it in place starts the next).
        const size_t nw = webCls_.size();
        iv_.assign(nw, Interval{});
        children_.assign(nw, {});
        std::vector<std::vector<int>> members(nw);
        for (size_t v = 0; v < nv; v++) members[static_cast<size_t>(webOf_[v])].push_back(static_cast<int>(v));
        for (size_t w = 0; w < nw; w++) {
            Interval& it = iv_[w];
            it.web = static_cast<int>(w);
            it.cls = webCls_[w];
            for (int v : members[w]) {
                it.ranges.insert(it.ranges.end(), rv[static_cast<size_t>(v)].begin(), rv[static_cast<size_t>(v)].end());
                it.uses.insert(it.uses.end(), uv[static_cast<size_t>(v)].begin(), uv[static_cast<size_t>(v)].end());
                if (isFlag(v)) it.fixed = true;
            }
            std::sort(it.ranges.begin(), it.ranges.end(), [](const Range& a, const Range& b) { return a.from < b.from; });
            std::vector<Range> merged;
            for (const Range& rg : it.ranges) {
                if (!merged.empty() && rg.from <= merged.back().to) {
                    if (members[w].size() > 1) refuse("values made one interval that are live at once");
                    merged.back().to = std::max(merged.back().to, rg.to);
                } else if (!merged.empty() && rg.from == merged.back().to + 1) {
                    merged.back().to = rg.to;
                } else {
                    merged.push_back(rg);
                }
            }
            it.ranges = std::move(merged);
            std::sort(it.uses.begin(), it.uses.end(), [](const Use& a, const Use& b) { return a.pos != b.pos ? a.pos < b.pos : a.needsReg > b.needsReg; });
            if (it.ranges.empty()) {
                if (!it.uses.empty()) refuse("a value with no place it is live");
                continue;  // (made by a move left out: never read, given nothing)
            }
            children_[w].push_back(static_cast<int>(w));
            if (it.fixed) {
                it.reg = r_.flagRegister;
                fixed_.push_back(static_cast<int>(w));
            }
        }
        // A value carried round a loop (live where it starts and where it goes back) and used there in a
        // register: wished in one at the loop's end, so that the scan sees it is wanted again.
        findLoops();
        for (const auto& [from, to] : loops_)
            for (Interval& it : iv_) {
                if (it.fixed || it.ranges.empty() || !it.covers(from) || !it.covers(to)) continue;
                bool used = false;
                for (const Use& u : it.uses) used = used || (u.needsReg && !u.soft && u.pos >= from && u.pos <= to);
                if (!used) continue;
                Use wish{to, true, true};
                it.uses.insert(std::upper_bound(it.uses.begin(), it.uses.end(), wish, [](const Use& a, const Use& b) { return a.pos < b.pos; }), wish);
            }
        // The flag's values never live at once (the first tier has one flag).
        for (size_t a = 0; a < fixed_.size(); a++)
            for (size_t b = a + 1; b < fixed_.size(); b++)
                if (iv_[static_cast<size_t>(fixed_[a])].intersect(iv_[static_cast<size_t>(fixed_[b])]) != kNever) refuse("two of the flag's values live at once");
    }

    // ---- The scan ----

    std::set<std::pair<int, int>> unhandled_;
    std::vector<int> active_, inactive_;
    int scanAt_ = -1;  // where the scan is: no part is queued to start before it

    // Split interval `id` at place p: the part from p on a new interval (its id), or -1 where
    // there is none.
    int split(int id, int p) {
        Interval child;
        {
            Interval& it = iv_[static_cast<size_t>(id)];
            child.web = it.web;
            child.cls = it.cls;
            std::vector<Range> kept;
            for (const Range& rg : it.ranges) {
                if (rg.to < p) kept.push_back(rg);
                else if (rg.from >= p) child.ranges.push_back(rg);
                else {
                    kept.push_back(Range{rg.from, p - 1});
                    child.ranges.push_back(Range{p, rg.to});
                }
            }
            if (child.ranges.empty()) return -1;
            if (kept.empty()) refuse("an interval split at its start");
            it.ranges = std::move(kept);
            std::vector<Use> keptUses;
            for (const Use& u : it.uses) (u.pos >= p ? child.uses : keptUses).push_back(u);
            it.uses = std::move(keptUses);
        }
        iv_.push_back(std::move(child));
        const int c = static_cast<int>(iv_.size()) - 1;
        std::vector<int>& kids = children_[static_cast<size_t>(iv_[static_cast<size_t>(c)].web)];
        kids.insert(std::find(kids.begin(), kids.end(), id) + 1, c);
        return c;
    }
    void queue(int id) {
        if (id < 0) return;
        // (One behind the scan would be given a register without the intervals already past there: refused
        // in every run, not only where checking, so the first tier's code is run instead of wrong code.)
        if (iv_[static_cast<size_t>(id)].start() < scanAt_) refuse("a part of a value queued behind the scan");
        unhandled_.emplace(iv_[static_cast<size_t>(id)].start(), id);
    }
    // The register a web would best have: its part before's, or one a web it is hinted with has.
    int hintFor(int id) const {
        const Interval& cur = iv_[static_cast<size_t>(id)];
        const std::vector<int>& kids = children_[static_cast<size_t>(cur.web)];
        const auto at = std::find(kids.begin(), kids.end(), id);
        if (at != kids.begin() && iv_[static_cast<size_t>(*(at - 1))].reg >= 0) return iv_[static_cast<size_t>(*(at - 1))].reg;
        int best = -1, bestDistance = kNever;
        for (int w : hints_[static_cast<size_t>(cur.web)])
            for (int k : children_[static_cast<size_t>(w)]) {
                const Interval& o = iv_[static_cast<size_t>(k)];
                if (o.reg < 0) continue;
                const int d = std::min(std::abs(o.end() - cur.start()), std::abs(o.start() - cur.start()));
                if (d < bestDistance) bestDistance = d, best = o.reg;
            }
        return best;
    }

    bool tryFree(int id) {
        const Interval& cur = iv_[static_cast<size_t>(id)];
        const int n = nregs(cur.cls);
        std::vector<int> freeUntil(static_cast<size_t>(n), kNever);
        for (int a : active_)
            if (iv_[static_cast<size_t>(a)].cls == cur.cls) freeUntil[static_cast<size_t>(iv_[static_cast<size_t>(a)].reg)] = 0;
        for (const std::vector<int>* list : {&inactive_, &fixed_})
            for (int i : *list) {
                const Interval& o = iv_[static_cast<size_t>(i)];
                if (o.cls != cur.cls || i == id) continue;
                const int q = o.intersect(cur);
                if (q != kNever) freeUntil[static_cast<size_t>(o.reg)] = std::min(freeUntil[static_cast<size_t>(o.reg)], q);
            }
        const int hint = hintFor(id);
        int best = 0;
        for (int r = 1; r < n; r++)
            if (freeUntil[static_cast<size_t>(r)] > freeUntil[static_cast<size_t>(best)]) best = r;
        if (hint >= 0 && hint < n && (freeUntil[static_cast<size_t>(hint)] > cur.end() || freeUntil[static_cast<size_t>(hint)] == freeUntil[static_cast<size_t>(best)])) best = hint;
        const int until = freeUntil[static_cast<size_t>(best)];
        if (until <= cur.start()) return false;
        if (until > cur.end()) {
            iv_[static_cast<size_t>(id)].reg = best;
            return true;
        }
        const int s = bestSplit(cur.start(), evenAtMost(until));
        if (s <= cur.start()) return false;
        // (A register for a part where nothing wants one, to be taken off it again: none; it is kept in its
        // cell till it is wanted in one, which blocked() decides.)
        if (cur.nextRegUse(cur.start()) >= s) return false;
        iv_[static_cast<size_t>(id)].reg = best;
        queue(split(id, s));
        return true;
    }

    // The part of `id` from p on kept in its cell till just before its next use that wants a
    // register, which goes back to be given one.
    void evict(int id, int p) {
        // (Not live at p, only again further on: its part from there given a register of its own when the scan
        // comes to it, as any other. Kept in its cell from here, a part that starts where the value is made
        // had no place before that to be loaded at, and the whole region was refused: 0.10.00044, `relief` in
        // examples/world, some values loaded again at each way in.)
        if (iv_[static_cast<size_t>(id)].start() < p && !iv_[static_cast<size_t>(id)].covers(p)) {
            queue(split(id, p));
            return;
        }
        int child = id;
        if (iv_[static_cast<size_t>(id)].start() < p) {
            // As early after its last use that wants a register as is best (before a loop it is
            // not used in, rather than inside it: so not written to its cell each time round).
            const Interval& it = iv_[static_cast<size_t>(id)];
            child = split(id, bestSplit(std::max(it.start(), it.lastRegUseBefore(p)), p));
        }
        if (child < 0) return;
        iv_[static_cast<size_t>(child)].reg = -1;
        const int q = iv_[static_cast<size_t>(child)].nextRegUse(iv_[static_cast<size_t>(child)].start());
        if (q == kNever) {
            iv_[static_cast<size_t>(child)].inCell = true;
            return;
        }
        // (Loaded again at p or after, never before: the scan is at p, and a part queued to start behind
        // it would be given a register without the intervals already past there, which may hold it.)
        const int s = bestSplit(std::max(iv_[static_cast<size_t>(child)].start(), p - 1), evenAtMost(q));
        if (s <= iv_[static_cast<size_t>(child)].start() || s < p) refuse("more values wanted in registers at one step than there are registers");
        const int again = split(child, s);
        iv_[static_cast<size_t>(child)].inCell = true;
        queue(again);
    }

    // What keeping interval o in its cell from p costs, roughly: a store where it goes there and a load
    // where it is next wanted in a register, each weighed by the loops it is in.
    double evictCost(const Interval& o, int p) const {
        const int storeAt = bestSplit(std::max(o.start(), o.lastRegUseBefore(p)), p);
        double c = weightOf(splitDepthOf(storeAt));
        const int q = o.nextWant(p);
        if (q != kNever) c += weightOf(splitDepthOf(bestSplit(storeAt, std::max(storeAt, evenAtMost(q)))));
        return c;
    }

    // No register free for `id`: the one whose values cost least to keep in their cells from here
    // given it (theirs so kept), or `id` itself kept in its cell till it is wanted in one, where
    // that costs less (the loops weighed: a value carried round a loop is not the one put out of
    // its register inside it, where one the loop only reads can be).
    void blocked(int id) {
        const Interval cur = iv_[static_cast<size_t>(id)];
        const int n = nregs(cur.cls);
        std::vector<double> cost(static_cast<size_t>(n), 0);
        std::vector<char> barred(static_cast<size_t>(n), 0);
        std::vector<int> nextUse(static_cast<size_t>(n), kNever), blockPos(static_cast<size_t>(n), kNever);
        auto weigh = [&](const Interval& o) {
            const size_t r = static_cast<size_t>(o.reg);
            const int q = o.nextRegUse(cur.start());
            nextUse[r] = std::min(nextUse[r], o.nextWant(cur.start()));
            if (q != kNever && evenAtMost(q) <= cur.start()) {
                barred[r] = 1;  // (wanted in it here)
                return;
            }
            cost[r] += evictCost(o, cur.start());
        };
        for (int a : active_)
            if (iv_[static_cast<size_t>(a)].cls == cur.cls) weigh(iv_[static_cast<size_t>(a)]);
        for (int i : inactive_)
            if (iv_[static_cast<size_t>(i)].cls == cur.cls && iv_[static_cast<size_t>(i)].intersect(cur) != kNever) weigh(iv_[static_cast<size_t>(i)]);
        for (int f : fixed_) {
            const Interval& o = iv_[static_cast<size_t>(f)];
            if (o.cls != cur.cls) continue;
            const int q = o.intersect(cur);
            if (q == kNever) continue;
            blockPos[static_cast<size_t>(o.reg)] = std::min(blockPos[static_cast<size_t>(o.reg)], q);
            nextUse[static_cast<size_t>(o.reg)] = std::min(nextUse[static_cast<size_t>(o.reg)], q);
            if (evenAtMost(q) <= cur.start()) barred[static_cast<size_t>(o.reg)] = 1;
        }
        int best = -1;
        for (int r = 0; r < n; r++) {
            if (barred[static_cast<size_t>(r)]) continue;
            if (best < 0 || cost[static_cast<size_t>(r)] < cost[static_cast<size_t>(best)] ||
                (cost[static_cast<size_t>(r)] == cost[static_cast<size_t>(best)] && nextUse[static_cast<size_t>(r)] > nextUse[static_cast<size_t>(best)]))
                best = r;
        }
        const int first = cur.nextRegUse(cur.start());
        if (first == kNever) {
            iv_[static_cast<size_t>(id)].inCell = true;
            return;
        }
        // Itself kept in its cell till it is wanted in a register, where it can be and that costs less.
        const int spillAt = bestSplit(cur.start(), evenAtMost(first));
        if (spillAt > cur.start()) {
            const double own = weightOf(splitDepthOf(cur.start())) + weightOf(splitDepthOf(spillAt));
            if (best < 0 || own < cost[static_cast<size_t>(best)]) {
                const int child = split(id, spillAt);
                iv_[static_cast<size_t>(id)].inCell = true;
                queue(child);
                return;
            }
        }
        if (best < 0) refuse("more values wanted in registers at one step than there are registers");
        iv_[static_cast<size_t>(id)].reg = best;
        if (blockPos[static_cast<size_t>(best)] <= cur.end()) {
            const int s = bestSplit(cur.start(), evenAtMost(blockPos[static_cast<size_t>(best)]));
            if (s <= cur.start()) refuse("a value wanted in the flag's register where the flag is");
            queue(split(id, s));
        }
        // Those in the register: kept in their cells from here.
        for (auto it = active_.begin(); it != active_.end();) {
            if (iv_[static_cast<size_t>(*it)].cls == cur.cls && iv_[static_cast<size_t>(*it)].reg == best) {
                evict(*it, cur.start());
                it = active_.erase(it);
            } else {
                ++it;
            }
        }
        for (auto it = inactive_.begin(); it != inactive_.end();) {
            if (iv_[static_cast<size_t>(*it)].cls == cur.cls && iv_[static_cast<size_t>(*it)].reg == best && iv_[static_cast<size_t>(*it)].intersect(iv_[static_cast<size_t>(id)]) != kNever) {
                evict(*it, cur.start());
                it = inactive_.erase(it);
            } else {
                ++it;
            }
        }
    }

    // The region's loops, as ranges of places: from each block a jump goes back to (in the code's
    // order, not from a way in laid out after the code) to the end of the block it goes back from.
    std::vector<std::pair<int, int>> loops_;
    void findLoops() {
        loops_.clear();
        for (int b : layout_) {
            const Block& bl = g_.blocks[static_cast<size_t>(b)];
            if (bl.kind == BlockKind::Entry || (bl.kind == BlockKind::Reentry && !bl.onFall)) continue;
            for (int s : bl.succs)
                if (g_.blocks[static_cast<size_t>(s)].kind == BlockKind::Code && layoutPlace_[static_cast<size_t>(s)] <= layoutPlace_[static_cast<size_t>(b)])
                    loops_.emplace_back(beginPos_[static_cast<size_t>(s)], endPos_[static_cast<size_t>(b)]);
        }
    }
    int depth(int p) const {
        int d = 0;
        for (const auto& [from, to] : loops_) d += p >= from && p <= to ? 1 : 0;
        return d;
    }
    // Where to split an interval between minPos (after it) and maxPos: at the start of the block
    // there in the fewest loops, the latest of those (Wimmer and Mössenböck's optimal split
    // position); maxPos where none is in fewer than it.
    // The loops a split at p is in (a loop's head counted outside it: a split there moves on the
    // way into the loop, not round it).
    int splitDepthOf(int p) const {
        int d = depth(p);
        for (const auto& [from, to] : loops_) d -= from == p ? 1 : 0;
        return d;
    }
    int bestSplit(int minPos, int maxPos) const {
        if (maxPos <= minPos) return maxPos;
        auto splitDepth = [&](int p) { return splitDepthOf(p); };
        int best = maxPos, bestDepth = splitDepth(maxPos);
        for (auto it = layout_.rbegin(); it != layout_.rend(); ++it) {
            const int bp = beginPos_[static_cast<size_t>(*it)];
            if (bp <= minPos || bp > maxPos) continue;
            const int d = splitDepth(bp);
            if (d < bestDepth) best = bp, bestDepth = d;
        }
        return best;
    }

    void scan() {
        findLoops();
        for (size_t w = 0; w < iv_.size(); w++)
            if (!iv_[w].fixed && !iv_[w].ranges.empty()) queue(static_cast<int>(w));
        while (!unhandled_.empty()) {
            const auto [position, id] = *unhandled_.begin();
            unhandled_.erase(unhandled_.begin());
            scanAt_ = position;
            for (auto it = active_.begin(); it != active_.end();) {
                const Interval& o = iv_[static_cast<size_t>(*it)];
                if (o.end() < position) it = active_.erase(it);
                else if (!o.covers(position)) {
                    inactive_.push_back(*it);
                    it = active_.erase(it);
                } else ++it;
            }
            for (auto it = inactive_.begin(); it != inactive_.end();) {
                const Interval& o = iv_[static_cast<size_t>(*it)];
                if (o.end() < position) it = inactive_.erase(it);
                else if (o.covers(position)) {
                    active_.push_back(*it);
                    it = inactive_.erase(it);
                } else ++it;
            }
            static const bool trace = std::getenv("WW_SSA_TRACE") != nullptr;
            if (trace) std::fprintf(stderr, "  interval %d (web %d) at %d to %d\n", id, iv_[static_cast<size_t>(id)].web, position, iv_[static_cast<size_t>(id)].end());
            if (!tryFree(id)) blocked(id);
            if (trace) std::fprintf(stderr, "    reg %d cell %d\n", iv_[static_cast<size_t>(id)].reg, iv_[static_cast<size_t>(id)].inCell ? 1 : 0);
            if (iv_[static_cast<size_t>(id)].reg >= 0) active_.push_back(id);
        }
        if (std::getenv("WW_SSA_TRACE") != nullptr)
            for (size_t w = 0; w < children_.size(); w++) {
                std::fprintf(stderr, "  web %zu:", w);
                for (size_t x = 0; x < webOf_.size(); x++)
                    if (webOf_[x] == static_cast<int>(w)) std::fprintf(stderr, " v%zu", x);
                for (int k : children_[w]) {
                    const Interval& it = iv_[static_cast<size_t>(k)];
                    std::fprintf(stderr, " [%d", k);
                    for (const Range& rg : it.ranges) std::fprintf(stderr, " %d-%d", rg.from, rg.to);
                    std::fprintf(stderr, " %s%d]", it.inCell ? "c" : "r", it.reg);
                }
                std::fprintf(stderr, "\n");
            }
        // No two intervals in one register where they meet (WW_SSA_TRACE: which): each register's
        // intervals by where they start, each checked against those that start before its end.
        if (checking_) {
            std::map<int, std::vector<size_t>> byReg;
            for (size_t a = 0; a < iv_.size(); a++)
                if (iv_[a].reg >= 0 && !iv_[a].inCell) byReg[regLoc(iv_[a].cls, iv_[a].reg)].push_back(a);
            for (auto& [r, list] : byReg) {
                std::sort(list.begin(), list.end(), [&](size_t a, size_t b) { return iv_[a].start() < iv_[b].start(); });
                for (size_t i = 0; i < list.size(); i++)
                    for (size_t j = i + 1; j < list.size() && iv_[list[j]].start() <= iv_[list[i]].end(); j++) {
                        const Interval& x = iv_[list[i]];
                        const Interval& y = iv_[list[j]];
                        const int at = x.intersect(y);
                        if (at == kNever) continue;
                        if (std::getenv("WW_SSA_TRACE") != nullptr)
                            std::fprintf(stderr, "  intervals %zu (web %d, %d to %d) and %zu (web %d, %d to %d) both in %d at %d\n", list[i], x.web, x.start(), x.end(), list[j], y.web, y.start(), y.end(), x.reg, at);
                        refuse("two intervals in one register at once");
                    }
            }
        }
        for (const Interval& it : iv_) {
            if (it.reg < 0 && !it.inCell && !it.ranges.empty()) refuse("an interval given no place");
            if (it.inCell)
                for (const Use& u : it.uses)
                    if (u.needsReg && !u.soft) refuse("a value kept in its cell where a step wants it in a register");
        }
    }

    // ---- Cells ----

    void giveCells() {
        const size_t nw = children_.size();
        cellOf_.assign(nw, -1);
        // (A cell is a web's only where the web is live, 0.10.00047: its ranges, not all from its first place to its last, as before. Code
        // seldom run is laid out last, so that what it reads seemed live through all the code between, and GroundBase.riversAt's loop
        // of the world generator wanted more cells than there are. WW_CELLS_THROUGHOUT=1: as before.)
        static const bool throughout = std::getenv("WW_CELLS_THROUGHOUT") != nullptr;
        struct Extent {
            int from, to, web;
            std::vector<Range> live;
        };
        std::vector<Extent> want;
        for (size_t w = 0; w < nw; w++) {
            bool any = false;
            int from = kNever, to = -1;
            for (int k : children_[w]) {
                any = any || iv_[static_cast<size_t>(k)].inCell;
                from = std::min(from, iv_[static_cast<size_t>(k)].start());
                to = std::max(to, iv_[static_cast<size_t>(k)].end());
            }
            if (!any) continue;
            std::vector<Range> live;
            if (throughout) {
                live.push_back(Range{from, to});
            } else {
                for (int k : children_[w]) live.insert(live.end(), iv_[static_cast<size_t>(k)].ranges.begin(), iv_[static_cast<size_t>(k)].ranges.end());
                std::sort(live.begin(), live.end(), [](const Range& a, const Range& b) { return a.from < b.from; });
            }
            want.push_back(Extent{from, to, static_cast<int>(w), std::move(live)});
        }
        std::sort(want.begin(), want.end(), [](const Extent& a, const Extent& b) { return a.from < b.from; });
        std::vector<std::vector<Range>> taken;  // by cell: where it is some web's, in order
        auto free = [](const std::vector<Range>& cell, const std::vector<Range>& live) {
            size_t i = 0;
            for (const Range& r : live) {
                while (i < cell.size() && cell[i].to < r.from) i++;
                if (i < cell.size() && cell[i].from <= r.to) return false;
            }
            return true;
        };
        for (const Extent& e : want) {
            int cell = -1;
            for (size_t c = 0; c < taken.size() && cell < 0; c++)
                if (free(taken[c], e.live)) cell = static_cast<int>(c);
            if (cell < 0) {
                if (static_cast<int>(taken.size()) >= kSwapCell) refuse("more values kept in cells than there are cells");
                taken.emplace_back();
                cell = static_cast<int>(taken.size()) - 1;
            }
            std::vector<Range>& its = taken[static_cast<size_t>(cell)];
            const auto middle = static_cast<std::ptrdiff_t>(its.size());
            its.insert(its.end(), e.live.begin(), e.live.end());
            std::inplace_merge(its.begin(), its.begin() + middle, its.end(), [](const Range& a, const Range& b) { return a.from < b.from; });
            cellOf_[static_cast<size_t>(e.web)] = cell;
        }
        cells_ = static_cast<int>(taken.size());
    }

    // ---- The code ----

    // Where value v is at place p: its register, its cell, or -1 where it is not live there.
    int loc(int v, int p) const {
        const int w = webOf_[static_cast<size_t>(v)];
        for (int k : children_[static_cast<size_t>(w)]) {
            const Interval& it = iv_[static_cast<size_t>(k)];
            if (!it.covers(p)) continue;
            return it.inCell ? cellLoc(cellOf_[static_cast<size_t>(w)]) : regLoc(it.cls, it.reg);
        }
        return -1;
    }
    int must(int v, int p, const char* what) const {
        const int l = loc(v, p);
        if (l < 0) refuse(std::string("v") + std::to_string(v) + " not live where " + what + " reads it");
        return l;
    }
    int regMust(int v, int p, const char* what) const {
        const int l = must(v, p, what);
        if (isCell(l)) refuse(std::string("v") + std::to_string(v) + " in a cell where " + what + " wants it in a register");
        return l;
    }
    int cellOfValue(int v) const { return cellOf_[static_cast<size_t>(webOf_[static_cast<size_t>(v)])]; }

    // Whether the node ends its block with a jump of its own (its answers then written to their
    // cells on each edge, not after it).
    bool jumps(const Node& n) const {
        if (n.kind != NodeKind::Step || n.ins < 0) return false;
        const Instruction& x = r_.ins[static_cast<size_t>(n.ins)];
        const Step& s = *n.step;
        return s.jumpTo >= 0 || (s.jumpExit >= 0 && x.exits[static_cast<size_t>(s.jumpExit)].toEntry >= 0);
    }
    // A plain jump (no operand, no way out): left out, its block going on to its target as by a move.
    bool plainJump(const Node& n) const {
        return n.kind == NodeKind::Step && n.step->stem == "jump" && n.step->jumpTo >= 0 && n.step->exit < 0 && n.uses.empty() && n.defs.empty();
    }
    int lastNode(int b) const {
        const std::vector<int>& nodes = g_.blocks[static_cast<size_t>(b)].nodes;
        return nodes.empty() ? -1 : nodes.back();
    }

    // A value goes into its cell where it moves there (on an edge, or within a block, from a
    // register), or (`atDef_`, where that runs less often, loops weighed) wherever it is made:
    // its cell then holds it from there, and moving there is nothing.
    std::vector<char> atDef_;  // by web
    static double weightOf(int d) { return d >= 6 ? 1e6 : std::pow(10.0, d); }
    bool storedAtDef(int v) const { return atDef_[static_cast<size_t>(webOf_[static_cast<size_t>(v)])] != 0; }
    void chooseStores() {
        const size_t nw = children_.size();
        std::vector<double> atDefs(nw, 0), atMoves(nw, 0);
        // Made: each value, where it is made (a phi's, on each edge to it).
        for (size_t v = 0; v < g_.values.size(); v++) {
            const size_t w = static_cast<size_t>(webOf_[v]);
            if (cellOf_[w] < 0) continue;
            const Node& n = g_.nodes[static_cast<size_t>(g_.values[v].def)];
            if (n.kind == NodeKind::Phi)
                for (int p : g_.blocks[static_cast<size_t>(n.block)].preds) atDefs[w] += weightOf(depth(endPos_[static_cast<size_t>(p)]));
            else
                atDefs[w] += weightOf(depth(pos_[static_cast<size_t>(g_.values[v].def)]));
        }
        // Moved there: within blocks, and on edges.
        std::set<int> begins(beginPos_.begin(), beginPos_.end());
        for (size_t w = 0; w < nw; w++) {
            if (cellOf_[w] < 0) continue;
            const std::vector<int>& kids = children_[w];
            for (size_t k = 1; k < kids.size(); k++) {
                const Interval& a = iv_[static_cast<size_t>(kids[k - 1])];
                const Interval& b = iv_[static_cast<size_t>(kids[k])];
                const int s = b.start();
                if (!begins.count(evenAtMost(s)) && a.covers(s - 1) && !a.inCell && b.inCell) atMoves[w] += weightOf(depth(s));
            }
        }
        for (int b : layout_) {
            const Block& bb = g_.blocks[static_cast<size_t>(b)];
            for (int p : bb.preds) {
                const int endP = endPos_[static_cast<size_t>(p)], beginB = beginPos_[static_cast<size_t>(b)];
                const double wt = weightOf(depth(endP));
                for (size_t x = 0; x < words_; x++)
                    for (uint64_t bits = liveIn_[static_cast<size_t>(b)][x]; bits != 0; bits &= bits - 1) {
                        const int v = static_cast<int>(x * 64 + static_cast<size_t>(std::countr_zero(bits)));
                        const size_t w = static_cast<size_t>(webOf_[static_cast<size_t>(v)]);
                        if (cellOf_[w] >= 0 && !isCell(loc(v, endP)) && isCell(loc(v, beginB + 1))) atMoves[w] += wt;
                    }
                const auto slot = std::find(bb.preds.begin(), bb.preds.end(), p) - bb.preds.begin();
                for (int id : bb.nodes) {
                    const Node& phi = g_.nodes[static_cast<size_t>(id)];
                    if (phi.kind != NodeKind::Phi) break;
                    const size_t w = static_cast<size_t>(webOf_[static_cast<size_t>(phi.defs[0])]);
                    if (cellOf_[w] >= 0 && isCell(loc(phi.defs[0], beginB + 1)) && !isCell(loc(phi.uses[static_cast<size_t>(slot)], endP))) atMoves[w] += wt;
                }
            }
        }
        atDef_.assign(nw, 0);
        for (size_t w = 0; w < nw; w++) atDef_[w] = cellOf_[w] >= 0 && atDefs[w] < atMoves[w];
    }
    // The value made by the last node of block p, where that node jumps: written to its cell (where
    // it is at its making) on each edge from p, not after the node.
    bool madeByJumper(int v, int p) const {
        const int last = lastNode(p);
        return last >= 0 && jumps(g_.nodes[static_cast<size_t>(last)]) && g_.values[static_cast<size_t>(v)].def == last;
    }
    std::vector<PMove> edgeMoves(int p, int b) const {
        std::vector<PMove> out;
        const int endP = endPos_[static_cast<size_t>(p)], beginB = beginPos_[static_cast<size_t>(b)];
        for (size_t w = 0; w < words_; w++)
            for (uint64_t bits = liveIn_[static_cast<size_t>(b)][w]; bits != 0; bits &= bits - 1) {
                const int v = static_cast<int>(w * 64 + static_cast<size_t>(std::countr_zero(bits)));
                const int from = must(v, endP, "an edge"), to = must(v, beginB + 1, "an edge's end");  // (where it is once the block has started: as its phis are)
                const bool held = storedAtDef(v);
                if (from != to && !(held && isCell(to))) out.push_back(PMove{from, to, v, v});
                if (held && madeByJumper(v, p) && from != cellLoc(cellOfValue(v))) out.push_back(PMove{from, cellLoc(cellOfValue(v)), v, v});
            }
        const Block& bb = g_.blocks[static_cast<size_t>(b)];
        const auto slot = std::find(bb.preds.begin(), bb.preds.end(), p) - bb.preds.begin();
        for (int id : bb.nodes) {
            const Node& phi = g_.nodes[static_cast<size_t>(id)];
            if (phi.kind != NodeKind::Phi) break;
            const int u = phi.uses[static_cast<size_t>(slot)], d = phi.defs[0];
            const int from = must(u, endP, "a phi's edge"), to = must(d, beginB + 1, "a phi");
            out.push_back(PMove{from, to, u, d});  // (where the two are in one place, a move of nothing, which the check reads as the phi made there)
            if (storedAtDef(d)) {
                const int cell = cellLoc(cellOfValue(d));
                if (to != cell) out.push_back(PMove{from, cell, u, d});
            }
        }
        return out;
    }

    static MOp move(int src, int dst, int value, int asValue) {
        MOp m;
        m.kind = MOp::Kind::Move;
        m.src = src;
        m.dst = dst;
        m.value = value;
        m.asValue = asValue;
        return m;
    }
    // Moves done as if at once.
    void sequence(std::vector<PMove> moves, Many<MOp>& out, Code& code) {
        std::erase_if(moves, [](const PMove& m) { return m.src == m.dst && m.value == m.asValue; });
        Many<MOp> renames;
        for (auto it = moves.begin(); it != moves.end();) {
            if (it->src != it->dst) {
                ++it;
                continue;
            }
            renames.push_back(move(it->src, it->dst, it->value, it->asValue));
            it = moves.erase(it);
        }
        code.moves += moves.size();
        // (From a cell to a cell, one move like any other: ssa_code.cpp's homecopy, through the step's
        // own scratch register. Once done first through a register of the region's, it could write a
        // cell another move had still to read.)
        while (!moves.empty()) {
            bool done = false;
            for (auto it = moves.begin(); it != moves.end(); ++it) {
                const int dst = it->dst;
                if (std::any_of(moves.begin(), moves.end(), [&](const PMove& o) { return &o != &*it && o.src == dst; })) continue;
                out.push_back(move(it->src, it->dst, it->value, it->asValue));
                moves.erase(it);
                done = true;
                break;
            }
            if (done) continue;
            // A circle: one register's value kept in the circle's cell, and read from there.
            const int r = moves.front().src;
            out.push_back(move(r, cellLoc(kSwapCell), -2, -2));
            for (PMove& m : moves)
                if (m.src == r) m.src = cellLoc(kSwapCell);
        }
        // A value become a phi's where it is (a move of nothing), last: every other move read it as it was.
        out.insert(out.end(), renames.begin(), renames.end());
    }

    // ---- Code laid out ----

    std::vector<int> blockLabel_;
    std::map<int, int> exitLabel_;  // by frame state
    std::map<int, int> leaveLabel_; // by way in
    Many<Piece> outOfLine_;

    int exitPiece(int st, int at, Code& code) {
        if (auto f = exitLabel_.find(st); f != exitLabel_.end()) return f->second;
        const int label = code.labels++;
        exitLabel_[st] = label;
        Piece pc;
        pc.label = label;
        frameStores(st, at, pc.ops);
        const FrameState& fs = g_.states[static_cast<size_t>(st)];
        const Exit& e = *fs.exit;
        int vmCall = -1;
        // A call the region makes itself (emitter plan part 6): where the instruction's first way out
        // would leave for the VM to make it, written back, the call made here, on into the way in
        // after the call where the callee returns; the way out as before where it cannot be made.
        if (fs.ins >= 0 && fs.exitIndex == 0 && r_.ins[static_cast<size_t>(fs.ins)].call != nullptr) {
            const Instruction& x = r_.ins[static_cast<size_t>(fs.ins)];
            // (Its callee's body put in place, emitter plan part 7: on into the body's way in where the call's
            // check holds; else part 6's call. A method call met by more than one class (7.3): each class's
            // in turn, another class going on to the next.)
            auto entryLabel = [&](int ins) {
                for (size_t b = 0; b < g_.blocks.size(); b++)
                    if (g_.blocks[b].kind == BlockKind::Entry && g_.blocks[b].entry >= 0 &&
                        r_.entries[static_cast<size_t>(g_.blocks[b].entry)].ins == ins && blockLabel_[b] >= 0)
                        return blockLabel_[b];
                return -1;
            };
            auto add = [&](const void* info, int inlineIns) {
                const int after = entryLabel(inlineIns >= 0 ? inlineIns : x.resumeIns);
                if (after < 0) return;
                MOp call;
                call.kind = inlineIns >= 0 ? MOp::Kind::Inline : MOp::Kind::Call;
                call.call = info;
                call.jump = after;
                call.exit = vmCall;
                pc.ops.push_back(call);
            };
            // (In a chain, the VM's call where a class's check holds but its call cannot be made here (no code yet,
            // no room, a poll): the Ret's piece, past the other classes' checks, which would miss: 2026-12-03,
            // toww's `op.kind` of a Normal, its getter no code, missed at Branch's check till the region dropped.)
            if (!x.more.empty()) vmCall = code.labels++;
            add(x.call, x.inlineIns);
            for (const auto& [info, inlineIns] : x.more) add(info, inlineIns);
        }
        if (vmCall >= 0) {
            outOfLine_.push_back(std::move(pc));
            pc = Piece{};
            pc.label = vmCall;
        }
        MOp ret;
        ret.kind = MOp::Kind::Ret;
        ret.ret = static_cast<int64_t>(e.at) | (static_cast<int64_t>(e.top) << 32) | (e.miss ? (int64_t{1} << 48) : 0) |
                  (e.returns ? (int64_t{1} << native::kOutReturns) : 0) | (e.classMiss ? (int64_t{1} << native::kOutClassMiss) : 0) | (e.again ? (int64_t{1} << native::kOutAgain) : 0);
        if (e.leaves != nullptr) leaving(e.leaves, ret.ret, pc);
        pc.ops.push_back(ret);
        outOfLine_.push_back(std::move(pc));
        return label;
    }
    // A way out of a body put in place (emitter plan part 7), where it would leave to `out` in the callee:
    // the callee's frame kept for the VM (step nleft), and the caller leaving at its call as part 6's
    // caller does where its callee left, a miss of the caller's region's where the body's is a miss.
    static void leaving(const void* call, int64_t& out, Piece& pc) {
        const native::CallInfo& c = *static_cast<const native::CallInfo*>(call);
        MOp keep;
        keep.kind = MOp::Kind::Leave;
        keep.call = call;
        keep.ret = out;
        pc.ops.push_back(keep);
        out = static_cast<int64_t>(c.left) | (out & (int64_t{1} << 48));
    }
    int leavePiece(int entry, Code& code) {
        if (auto f = leaveLabel_.find(entry); f != leaveLabel_.end()) return f->second;
        const int label = code.labels++;
        leaveLabel_[entry] = label;
        Piece pc;
        pc.label = label;
        const Entry& en = r_.entries[static_cast<size_t>(entry)];
        MOp ret;
        ret.kind = MOp::Kind::Ret;
        ret.ret = static_cast<int64_t>(en.at) | (static_cast<int64_t>(en.top) << 32) | (int64_t{1} << 48);
        if (en.leaves != nullptr) leaving(en.leaves, ret.ret, pc);
        pc.ops.push_back(ret);
        outOfLine_.push_back(std::move(pc));
        return label;
    }
    // A way out's stores, each value where it is at place p (one in a cell loaded first into a
    // register no later store of the way reads).
    void frameStores(int st, int p, Many<MOp>& out) {
        const FrameState& fs = g_.states[static_cast<size_t>(st)];
        for (size_t k = 0; k < fs.exit->stores.size(); k++) {
            const Step& s = fs.exit->stores[k];
            std::set<int> wanted;
            for (size_t j = k; j < fs.exit->stores.size(); j++)
                for (int v : fs.uses[j]) {
                    const int l = must(v, p, "a way out");
                    if (!isCell(l)) wanted.insert(l);
                }
            MOp m;
            m.kind = MOp::Kind::FrameStore;
            m.state = st;
            m.store = static_cast<int>(k);
            std::map<Reg, int> placeOf;
            int saved = -1;  // a register a later store reads, kept in the circle's cell about this one
            for (size_t u = 0; u < s.uses.size(); u++) {
                const int v = fs.uses[k][u];
                int l = must(v, p, "a way out");
                if (isCell(l)) {
                    int r = -1;
                    for (int c = 0; c < nregs(clsOf(v)) && r < 0; c++)
                        if (!wanted.count(regLoc(clsOf(v), c))) r = regLoc(clsOf(v), c);
                    if (r < 0) {
                        // Every register held for a store: one this store does not read lent, and put back after.
                        if (saved >= 0) refuse("no register free at a way out for two values in cells");
                        for (int c = 0; c < nregs(clsOf(v)) && r < 0; c++) {
                            const int cand = regLoc(clsOf(v), c);
                            bool mine = false;
                            for (int w : fs.uses[k]) mine = mine || must(w, p, "a way out") == cand;
                            if (!mine) r = cand;
                        }
                        if (r < 0) refuse("no register free at a way out for a value in a cell");
                        saved = r;
                        out.push_back(move(r, cellLoc(kSwapCell), -2, -2));
                    }
                    out.push_back(move(l, r, v, v));
                    wanted.insert(r);
                    l = r;
                }
                placeOf[s.uses[u]] = l;
                m.reads.emplace_back(l, v);
            }
            for (const Reg& x : s.named) {
                auto f = placeOf.find(x);
                if (f == placeOf.end()) refuse("a way out's store names a register it does not read");
                m.regs.push_back(locIndex(f->second));
            }
            out.push_back(std::move(m));
            if (saved >= 0) out.push_back(move(cellLoc(kSwapCell), saved, -2, -2));
        }
    }

    // Where a jump from block p to block b goes: b itself, where nothing moves on the way (values
    // only becoming phis where they are, `renames`) or b is come to from p alone (its moves at its
    // start); otherwise a piece of its own, the moves then a jump to b.
    int jumpLabel(int p, int b, Code& code, std::vector<std::pair<int, int>>& renames) {
        std::vector<PMove> moves = edgeMoves(p, b);
        const bool moving = std::any_of(moves.begin(), moves.end(), [](const PMove& m) { return m.src != m.dst; });
        if (!moving) {
            for (const PMove& m : moves) renames.emplace_back(m.dst, m.asValue);
            return blockLabel_[static_cast<size_t>(b)];
        }
        if (g_.blocks[static_cast<size_t>(b)].preds.size() == 1) return blockLabel_[static_cast<size_t>(b)];
        Piece pc;
        pc.label = code.labels++;
        sequence(std::move(moves), pc.ops, code);
        MOp j;
        j.kind = MOp::Kind::Jump;
        j.jump = blockLabel_[static_cast<size_t>(b)];
        pc.ops.push_back(j);
        const int label = pc.label;
        outOfLine_.push_back(std::move(pc));
        return label;
    }

    // Where a web's place changes within a block: a move before the node there, into a register or
    // into its cell, all as at once (`before`); or into its cell where the change comes between the
    // node's reads and its writes (`between`), after those moves, from the register it was in there.
    // None into its cell where its cell holds it already: written where it was made (atDef_), or
    // read from there just before, nothing made between.
    struct InteriorMoves {
        std::map<int, std::vector<PMove>> before, between;
    };
    InteriorMoves interiorMoves() const {
        InteriorMoves out;
        std::set<int> begins(beginPos_.begin(), beginPos_.end());
        std::vector<std::set<int>> made(children_.size());  // by web: where its values are made
        for (size_t v = 0; v < g_.values.size(); v++) {
            const Node& n = g_.nodes[static_cast<size_t>(g_.values[v].def)];
            made[static_cast<size_t>(webOf_[v])].insert(n.kind == NodeKind::Phi ? beginPos_[static_cast<size_t>(n.block)] + 1 : pos_[static_cast<size_t>(g_.values[v].def)] + 1);
        }
        auto anyIn = [](const std::set<int>& s, int from, int to) {  // from < x <= to
            auto it = s.upper_bound(from);
            return it != s.end() && *it <= to;
        };
        for (size_t w = 0; w < children_.size(); w++) {
            const std::vector<int>& kids = children_[w];
            for (size_t k = 1; k < kids.size(); k++) {
                const Interval& a = iv_[static_cast<size_t>(kids[k - 1])];
                const Interval& b = iv_[static_cast<size_t>(kids[k])];
                const int s = b.start(), at = evenAtMost(s);
                if (begins.count(at) || !a.covers(s - 1)) continue;  // (between blocks, on the edges; or where it is made again)
                const int from = a.inCell ? cellLoc(cellOf_[w]) : regLoc(a.cls, a.reg);
                const int to = b.inCell ? cellLoc(cellOf_[w]) : regLoc(b.cls, b.reg);
                if (from == to) continue;
                if (b.inCell && atDef_[w]) continue;  // (its cell holds it from where it was made)
                if (b.inCell && k >= 2) {
                    const Interval& c = iv_[static_cast<size_t>(kids[k - 2])];
                    if (c.inCell && c.covers(a.start() - 1) && !begins.count(evenAtMost(a.start())) && !anyIn(begins, a.start(), s) && !anyIn(made[w], a.start() - 1, s - 1))
                        continue;  // (loaded from its cell just before, nothing made since)
                }
                if (s % 2 != 0 && !b.inCell) refuse("a value moved into a register inside a step");
                // (Any of the web's values: the one live there.)
                int v = -1;
                for (size_t x = 0; x < webOf_.size() && v < 0; x++)
                    if (webOf_[x] == static_cast<int>(w) && liveAt(static_cast<int>(x), s - 1)) v = static_cast<int>(x);
                if (v < 0) refuse("a move of a value not live there");
                (s % 2 != 0 ? out.between : out.before)[at].push_back(PMove{from, to, v, v});
            }
        }
        return out;
    }
    // Whether value v (not just its web) is the web's value at place s: made in s's block before it,
    // or live into that block; and no other of the web's values made in the block since. (Not by
    // places alone: a value made in a block laid out before s's, which never comes to it, is not it.)
    bool liveAt(int v, int s) const {
        int at = -1;
        for (int b : layout_)
            if (beginPos_[static_cast<size_t>(b)] <= s && s <= endPos_[static_cast<size_t>(b)]) at = b;
        if (at < 0) return false;
        auto madeAt = [&](int x) {
            const Node& d = g_.nodes[static_cast<size_t>(g_.values[static_cast<size_t>(x)].def)];
            return d.kind == NodeKind::Phi ? beginPos_[static_cast<size_t>(d.block)] + 1 : pos_[static_cast<size_t>(g_.values[static_cast<size_t>(x)].def)] + 1;
        };
        auto madeHere = [&](int x) { return g_.nodes[static_cast<size_t>(g_.values[static_cast<size_t>(x)].def)].block == at; };
        int since = beginPos_[static_cast<size_t>(at)];
        if (madeHere(v)) {
            since = madeAt(v);
            if (since > s) return false;
        } else if (((liveIn_[static_cast<size_t>(at)][static_cast<size_t>(v) / 64] >> (v % 64)) & 1) == 0) {
            return false;
        }
        // No value of the web made in the block after it, by s.
        const int w = webOf_[static_cast<size_t>(v)];
        for (size_t x = 0; x < webOf_.size(); x++) {
            if (webOf_[x] != w || static_cast<int>(x) == v || !madeHere(static_cast<int>(x))) continue;
            const int om = madeAt(static_cast<int>(x));
            if (om > since && om <= s) return false;
        }
        return true;
    }

    void makeCode(Code& code) {
        code.labels = 0;
        blockLabel_.assign(g_.blocks.size(), -1);
        for (int b : layout_) blockLabel_[static_cast<size_t>(b)] = code.labels++;
        chooseStores();
        const InteriorMoves interior = interiorMoves();
        for (size_t li = 0; li < layout_.size(); li++) {
            const int b = layout_[li];
            const Block& bl = g_.blocks[static_cast<size_t>(b)];
            Piece pc;
            pc.label = blockLabel_[static_cast<size_t>(b)];
            // A jump's moves, where this block is the only one it is come to from.
            if (bl.preds.size() == 1 && g_.blocks[static_cast<size_t>(bl.preds[0])].jumpTo == b && g_.blocks[static_cast<size_t>(bl.preds[0])].fallTo != b) {
                const int last = lastNode(bl.preds[0]);
                if (last < 0 || !plainJump(g_.nodes[static_cast<size_t>(last)])) sequence(edgeMoves(bl.preds[0], b), pc.ops, code);
            }
            int goTo = bl.fallTo;
            for (int id : bl.nodes) {
                const Node& n = g_.nodes[static_cast<size_t>(id)];
                if (n.kind == NodeKind::Phi) continue;
                const int p = pos_[static_cast<size_t>(id)];
                if (auto f = interior.before.find(p); f != interior.before.end()) sequence(f->second, pc.ops, code);
                if (auto f = interior.between.find(p); f != interior.between.end())
                    for (const PMove& m : f->second) pc.ops.push_back(move(m.src, m.dst, m.value, m.asValue));
                switch (n.kind) {
                    case NodeKind::Phi: break;
                    case NodeKind::Load: {
                        if (!checkOf(g_, n).empty()) {
                            MOp c;
                            c.kind = MOp::Kind::Check;
                            c.node = id;
                            c.exit = leavePiece(n.entry, code);
                            pc.ops.push_back(c);
                        }
                        MOp l;
                        l.kind = MOp::Kind::SlotLoad;
                        l.node = id;
                        l.dst = regMust(n.defs[0], p + 1, "a way in's load");
                        l.value = n.defs[0];
                        pc.ops.push_back(l);
                        break;
                    }
                    case NodeKind::WriteBack: frameStores(n.jumpState, p, pc.ops); break;
                    case NodeKind::Copy: pc.ops.push_back(move(regMust(n.uses[0], p, "a copy"), regMust(n.defs[0], p + 1, "a copy"), n.uses[0], n.defs[0])); break;
                    case NodeKind::Step: {
                        if (plainJump(n)) {
                            goTo = bl.jumpTo;
                            break;
                        }
                        const Step& s = *n.step;
                        MOp m;
                        m.kind = MOp::Kind::Step;
                        m.node = id;
                        std::map<Reg, int> placeOf;
                        for (size_t j = 0; j < s.uses.size(); j++) {
                            const int l = regMust(n.uses[j], p, s.stem.c_str());
                            m.reads.emplace_back(l, n.uses[j]);
                            placeOf[s.uses[j]] = l;
                        }
                        for (size_t j = 0; j < s.defs.size(); j++) {
                            const int l = regMust(n.defs[j], p + 1, s.stem.c_str());
                            m.writes.emplace_back(l, n.defs[j]);
                            placeOf[s.defs[j]] = l;  // (an answer's place over its operand's: the same, where it is changed in place)
                        }
                        for (const Reg& x : s.named) m.regs.push_back(locIndex(placeOf.at(x)));
                        // The flag's register, which none names, the flag's always.
                        for (const auto* list : {&m.reads, &m.writes})
                            for (const auto& [l, v] : *list)
                                if (isFlag(v) && l != regLoc(Int, r_.flagRegister)) refuse("the flag given another register");
                        if (n.exitState >= 0) m.exit = exitPiece(n.exitState, writesFirst(n) ? p + 1 : p, code);
                        if (jumps(n)) m.jump = jumpLabel(b, bl.jumpTo, code, m.jumpRenames);
                        else if (n.jumpState >= 0) m.jump = exitPiece(n.jumpState, p + 1, code);
                        if (n.ins >= 0) {
                            const Instruction& x = r_.ins[static_cast<size_t>(n.ins)];
                            m.goesOn = !(static_cast<size_t>(n.at) + 1 == x.steps.size() && !x.fallsThrough);
                        }
                        pc.ops.push_back(std::move(m));
                        break;
                    }
                }
                // Each value it makes that is written to its cell where it is made (on its block's edges
                // where it jumps).
                if (!jumps(n))
                    for (int d : n.defs)
                        if (storedAtDef(d)) pc.ops.push_back(move(regMust(d, p + 1, "a value written to its cell"), cellLoc(cellOfValue(d)), d, d));
            }
            if (goTo >= 0) {
                sequence(edgeMoves(b, goTo), pc.ops, code);
                if (li + 1 >= layout_.size() || layout_[li + 1] != goTo) {
                    MOp j;
                    j.kind = MOp::Kind::Jump;
                    j.jump = blockLabel_[static_cast<size_t>(goTo)];
                    pc.ops.push_back(j);
                }
            }
            code.pieces.push_back(std::move(pc));
        }
        for (Piece& pc : outOfLine_) code.pieces.push_back(std::move(pc));
        code.entryLabels.clear();
        for (int e : g_.entryBlocks) code.entryLabels.push_back(blockLabel_[static_cast<size_t>(e)]);
        code.cells = cells_ + 1;
        for (size_t w = 0; w < cellOf_.size(); w++) code.spilled += cellOf_[w] >= 0 ? 1 : 0;
    }
};

std::string locText(int l) {
    if (l < 0) return "?";
    if (isCell(l)) return "c" + std::to_string(locIndex(l));
    return (locCls(l) == Float ? "f" : "i") + std::to_string(locIndex(l));
}

}  // namespace

std::string giveRegisters(Graph& g, Code& out, bool checking) {
    try {
        Allocator a(g, checking);
        a.run(out);
        return "";
    } catch (const std::exception& e) {
        return e.what();
    }
}

std::string verify(const Graph& g, const Code& c) {
    std::map<int, size_t> pieceAt;
    for (size_t k = 0; k < c.pieces.size(); k++) pieceAt[c.pieces[k].label] = k;
    constexpr size_t kPlaces = kCellLoc + kRegionHomes;
    std::vector<std::vector<int>> in(c.pieces.size());
    std::vector<size_t> work;
    auto meet = [&](int label, const std::vector<int>& st) -> std::string {
        auto f = pieceAt.find(label);
        if (f == pieceAt.end()) return "a jump to a label with no code";
        std::vector<int>& to = in[f->second];
        if (to.empty()) {
            to = st;
            work.push_back(f->second);
            return "";
        }
        bool changed = false;
        for (size_t k = 0; k < kPlaces; k++)
            if (to[k] != st[k] && to[k] != -1) to[k] = -1, changed = true;
        if (changed) work.push_back(f->second);
        return "";
    };
    for (int label : c.entryLabels) {
        std::string w = meet(label, std::vector<int>(kPlaces, -1));
        if (!w.empty()) return w;
    }
    auto where = [&](size_t piece, size_t op) { return "piece " + std::to_string(c.pieces[piece].label) + " op " + std::to_string(op); };
    while (!work.empty()) {
        const size_t k = work.back();
        work.pop_back();
        std::vector<int> st = in[k];
        bool goesOn = true;
        const Piece& pc = c.pieces[k];
        for (size_t o = 0; o < pc.ops.size() && goesOn; o++) {
            const MOp& m = pc.ops[o];
            auto reads = [&](const std::vector<std::pair<int, int>>& rs) -> std::string {
                for (const auto& [l, v] : rs)
                    if (st[static_cast<size_t>(l)] != v)
                        return where(k, o) + ": reads v" + std::to_string(v) + " in " + locText(l) + ", which holds " + (st[static_cast<size_t>(l)] < 0 ? std::string("nothing known") : "v" + std::to_string(st[static_cast<size_t>(l)]));
                return "";
            };
            std::string w;
            switch (m.kind) {
                case MOp::Kind::Step: {
                    w = reads(m.reads);
                    if (!w.empty()) return w + " (" + g.nodes[static_cast<size_t>(m.node)].step->stem + ")";
                    if (m.exit >= 0) {
                        std::vector<int> leaving = st;
                        if (writesBeforeLeaving(g.nodes[static_cast<size_t>(m.node)].step->stem))
                            for (const auto& [l, v] : m.writes)
                                if (std::none_of(m.reads.begin(), m.reads.end(), [&](const std::pair<int, int>& rd) { return rd.first == l; })) leaving[static_cast<size_t>(l)] = -1;  // (changed in place: put back as it leaves)
                        w = meet(m.exit, leaving);
                    }
                    for (const auto& [l, v] : m.writes) st[static_cast<size_t>(l)] = v;
                    if (w.empty() && m.jump >= 0) {
                        std::vector<int> jumping = st;
                        for (const auto& [l, v] : m.jumpRenames) jumping[static_cast<size_t>(l)] = v;
                        w = meet(m.jump, jumping);
                    }
                    goesOn = m.goesOn;
                    break;
                }
                case MOp::Kind::Move:
                    if (m.value == -2) {
                        st[static_cast<size_t>(m.dst)] = st[static_cast<size_t>(m.src)];
                        break;
                    }
                    if (st[static_cast<size_t>(m.src)] != m.value)
                        return where(k, o) + ": moves v" + std::to_string(m.value) + " from " + locText(m.src) + ", which holds " + (st[static_cast<size_t>(m.src)] < 0 ? std::string("nothing known") : "v" + std::to_string(st[static_cast<size_t>(m.src)]));
                    st[static_cast<size_t>(m.dst)] = m.asValue >= 0 ? m.asValue : m.value;
                    break;
                case MOp::Kind::SlotLoad: st[static_cast<size_t>(m.dst)] = m.value; break;
                case MOp::Kind::Check: w = meet(m.exit, st); break;
                case MOp::Kind::FrameStore: w = reads(m.reads); break;
                case MOp::Kind::Jump:
                    w = meet(m.jump, st);
                    goesOn = false;
                    break;
                case MOp::Kind::Call:
                case MOp::Kind::Inline:
                    // (The callee may change every register: on into the way in after the call, which loads what
                    // it reads, or on to the way out the VM makes the call by, which reads only memory. A body
                    // put in place (part 7): its check uses registers of its own, then on into the body's way
                    // in, which loads what it reads.)
                    std::fill(st.begin(), st.end(), -1);
                    w = meet(m.jump, st);
                    if (w.empty() && m.exit >= 0) w = meet(m.exit, st);  // (a chain's VM call: its Ret's piece)
                    break;
                case MOp::Kind::Leave:
                    std::fill(st.begin(), st.end(), -1);  // (in a way out's piece, before its Ret)
                    break;
                case MOp::Kind::Ret: goesOn = false; break;
            }
            if (!w.empty()) return w;
        }
        if (goesOn) {
            if (k + 1 >= c.pieces.size()) return "code going on past its end";
            std::string w = meet(c.pieces[k + 1].label, st);
            if (!w.empty()) return w;
        }
    }
    return "";
}

std::string listCode(const Graph& g, const Code& c) {
    std::string out;
    for (const Piece& pc : c.pieces) {
        out += "  L" + std::to_string(pc.label) + ":\n";
        for (const MOp& m : pc.ops) {
            out += "    ";
            switch (m.kind) {
                case MOp::Kind::Step: {
                    const Step& s = *g.nodes[static_cast<size_t>(m.node)].step;
                    out += s.stem;
                    for (int r : m.regs) out += "_" + std::to_string(r);
                    if (s.slot != 0 || s.slot2 != 0) out += " [" + std::to_string(s.slot) + "," + std::to_string(s.slot2) + "]";
                    if (m.exit >= 0) out += " exit L" + std::to_string(m.exit);
                    if (m.jump >= 0) out += " jump L" + std::to_string(m.jump);
                    if (!m.goesOn) out += " (ends)";
                    break;
                }
                case MOp::Kind::Move: out += "move " + locText(m.src) + " -> " + locText(m.dst) + (m.value >= 0 ? " (v" + std::to_string(m.value) + ")" : ""); break;
                case MOp::Kind::SlotLoad:
                    out += "load " + locText(m.dst) + " from slot " + std::to_string(g.nodes[static_cast<size_t>(m.node)].load->reg.slot) + " (v" + std::to_string(m.value) + ")";
                    break;
                case MOp::Kind::Check:
                    out += checkOf(g, g.nodes[static_cast<size_t>(m.node)]) + " slot " + std::to_string(g.nodes[static_cast<size_t>(m.node)].load->reg.slot) + " exit L" + std::to_string(m.exit);
                    break;
                case MOp::Kind::FrameStore: {
                    const Step& s = g.states[static_cast<size_t>(m.state)].exit->stores[static_cast<size_t>(m.store)];
                    out += s.stem;
                    for (int r : m.regs) out += "_" + std::to_string(r);
                    out += " @" + std::to_string(s.slot);
                    break;
                }
                case MOp::Kind::Jump: out += "jump L" + std::to_string(m.jump); break;
                case MOp::Kind::Call: out += "call, on to L" + std::to_string(m.jump) + " where it returns"; break;
                case MOp::Kind::Inline: out += "the call checked, on into its body at L" + std::to_string(m.jump); break;
                case MOp::Kind::Leave: out += "the callee's frame kept, left at " + std::to_string(m.ret & 0xFFFFFFFF) + " top " + std::to_string((m.ret >> 32) & 0xFFFF); break;
                case MOp::Kind::Ret: out += "ret " + std::to_string(m.ret & 0xFFFFFFFF) + " top " + std::to_string((m.ret >> 32) & 0xFFFF) + ((m.ret >> 48) & 1 ? " (miss)" : ""); break;
            }
            out += "\n";
        }
    }
    return out;
}

}  // namespace ww::native::ssa
