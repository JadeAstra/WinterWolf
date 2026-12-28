// The SSA tier's graph (emitter plan part S, step S.1; ssa.h): a region's steps, as the first tier
// made them, in blocks, each value defined once.
//
// How it is made:
//   1. Blocks. The steps in their order, cut where a jump goes (an instruction a step jumps to, the
//      step after a loop head's test), where a way in comes in, and after each step that jumps.
//      Each way in is a block of its own, before the code: its steps on slots, then what it loads.
//      A way out to an instruction the VM comes back in at (Exit::toEntry) is a block too: what it
//      writes back, then what that instruction loads, then on to it.
//   2. Where each of the first tier's registers is live as each block starts, worked out over the
//      blocks; and which block comes before each on every way to it (its immediate dominator, by
//      Cooper, Harvey and Kennedy's way).
//   3. Phis: where a register written in two blocks meets itself, at the blocks in their dominance
//      frontiers where it is live (Cytron and others; pruned by liveness).
//   4. Each register's values named, walking the blocks as they dominate each other: each step's
//      uses the value written last on the way there, each write a new value. A way out's frame
//      state is the value each of its stores reads where it leaves: before the step's writes, for
//      a step that leaves where it cannot do its part (as the first tier's liveness has it); after
//      them, for a jump to a way out.
#include "native.h"
#include "ssa.h"
#include "ssa_graph.h"

#include <algorithm>
#include <bit>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace ww::native::ssa {


void GraphDeleter::operator()(Graph* g) const { delete g; }

namespace {

[[noreturn]] void refuse(const std::string& why) { throw std::runtime_error(why); }

std::string regName(const Reg& r) {
    std::string s = r.slot <= -1000000 ? "r" + std::to_string(-1000000 - r.slot) : r.slot <= -100 ? "t" + std::to_string(-100 - r.slot) : std::to_string(r.slot);
    return s + (r.cls == Float ? "f" : "i");
}

// ---- 1. Blocks ----

class Builder {
public:
    explicit Builder(const Region& r) : r_(r) {
        g_ = new Graph;
        g_->region = &r;
    }
    Builder(const Region& r, Graph& made) : r_(r), g_(&made) {
        for (Block& b : g_->blocks) b.order = b.idom = -1;
        reach();
        dominators();
        dominatorWalk();
    }
    ~Builder() { delete g_; }
    Graph* take() {
        Graph* g = g_;
        g_ = nullptr;
        return g;
    }

    void make() {
        cutBlocks();
        reach();
        dominators();
        numberRegs();
        liveness();
        placePhis();
        rename();
        forgetUnreached();
        dominatorWalk();
    }

    // A way back in's write-back is made for every edge, also from a block no way in reaches; renaming
    // never comes to it, and its frame state's values stayed -1: the passes that go over every state
    // (the cleaner's numbering and its count of reads, the registers' copies) read and wrote before
    // the start of their tables with them (2026-12-03: tests/complex_python.ww's Complex./, a crash
    // now and then in the thread making regions, the heap overwritten). Such a state reads nothing;
    // one reached with a value not read is refused.
    void forgetUnreached() {
        for (FrameState& fs : g_->states) {
            const Node& nd = g_->nodes[static_cast<size_t>(fs.node)];
            if (nd.block < 0 || g_->blocks[static_cast<size_t>(nd.block)].order < 0) {
                fs.uses.clear();
                continue;
            }
            for (const auto& list : fs.uses)
                for (const int u : list)
                    if (u < 0) refuse("a way out's value never read");
        }
    }

private:
    const Region& r_;
    Graph* g_;

    int newBlock(BlockKind kind) {
        g_->blocks.push_back(Block{});
        g_->blocks.back().kind = kind;
        return static_cast<int>(g_->blocks.size()) - 1;
    }
    int newNode(int block, NodeKind kind) {
        g_->nodes.push_back(Node{});
        Node& n = g_->nodes.back();
        n.kind = kind;
        n.block = block;
        const int id = static_cast<int>(g_->nodes.size()) - 1;
        g_->blocks[static_cast<size_t>(block)].nodes.push_back(id);
        return id;
    }
    void edge(int from, int to) {
        g_->blocks[static_cast<size_t>(from)].succs.push_back(to);
        g_->blocks[static_cast<size_t>(to)].preds.push_back(from);
    }

    // Where each instruction's code block starts (at its first step), and where its second step's
    // does (a loop head's, past its test); -1 none.
    std::vector<int> startOf_, pastOf_;
    // Edges to code made before the block they go to: (from block, instruction, past the test,
    // whether it is the block's way on rather than its last step's jump).
    struct Pending {
        int from, ins;
        bool past, fall;
    };
    std::vector<Pending> pending_;

    void stepNode(int block, const Step& s, int ins, int at) {
        // Every register a step reads or writes one its name gives, but the flag, which none
        // names (its register is always the same one); and every one its name gives read or
        // written: the registers are given to the values its name gives.
        for (const auto* list : {&s.uses, &s.defs})
            for (const Reg& x : *list)
                if (x.slot != r_.flagSlot && std::find(s.named.begin(), s.named.end(), x) == s.named.end())
                    refuse("step " + s.stem + " reads or writes a register its name does not give");
        for (const Reg& x : s.named)
            if (std::find(s.uses.begin(), s.uses.end(), x) == s.uses.end() && std::find(s.defs.begin(), s.defs.end(), x) == s.defs.end())
                refuse("step " + s.stem + " names a register it neither reads nor writes");
        const int id = newNode(block, NodeKind::Step);
        Node& n = g_->nodes[static_cast<size_t>(id)];
        n.step = &s;
        n.ins = ins;
        n.at = at;
    }
    // A way in's loads into `block`.
    void loads(int block, int entry) {
        for (const Load& l : r_.entries[static_cast<size_t>(entry)].loads) {
            const int id = newNode(block, NodeKind::Load);
            g_->nodes[static_cast<size_t>(id)].load = &l;
            g_->nodes[static_cast<size_t>(id)].entry = entry;
        }
    }
    int entryIndexAt(int ins) const {
        for (size_t e = 0; e < r_.entries.size(); e++)
            if (r_.entries[e].ins == ins) return static_cast<int>(e);
        return -1;
    }
    // A block on the way to instruction `to`, which the VM would come back in at: exit `exit` of
    // instruction `ins` written back, then what `to` loads.
    int reentry(int from, int ins, int exit, int to, bool onFall) {
        const int e = entryIndexAt(to);
        if (e < 0) refuse("a way back in at instruction " + std::to_string(to) + " with nothing said of what it loads");
        const int b = newBlock(BlockKind::Reentry);
        g_->blocks[static_cast<size_t>(b)].entry = e;
        const int wb = newNode(b, NodeKind::WriteBack);
        g_->nodes[static_cast<size_t>(wb)].jumpState = state(ins, exit, wb);
        // (Its caller's fields, held since before the body wrote one of them, 0.10.00002: read as they were before the call.)
        if (r_.relookAtWays && r_.ins[static_cast<size_t>(ins)].exits[static_cast<size_t>(exit)].relook)
            for (const Step& s : r_.prologue) stepNode(b, s, -1, -1);
        loads(b, e);
        edge(from, b);
        g_->blocks[static_cast<size_t>(b)].onFall = onFall;
        (onFall ? g_->blocks[static_cast<size_t>(from)].fallTo : g_->blocks[static_cast<size_t>(from)].jumpTo) = b;
        pending_.push_back(Pending{b, to, false, true});
        return b;
    }
    int state(int ins, int exit, int node) {
        const Instruction& x = r_.ins[static_cast<size_t>(ins)];
        if (exit < 0 || static_cast<size_t>(exit) >= x.exits.size()) refuse("a way out that is not one");
        FrameState fs;
        fs.exit = &x.exits[static_cast<size_t>(exit)];
        fs.ins = ins;
        fs.exitIndex = exit;
        fs.node = node;
        for (const Step& st : fs.exit->stores) {
            if (!st.defs.empty()) refuse("a way out's store that writes a register");
            fs.uses.emplace_back(st.uses.size(), -1);
        }
        g_->states.push_back(std::move(fs));
        return static_cast<int>(g_->states.size()) - 1;
    }

    void cutBlocks() {
        const size_t n = r_.ins.size();
        if (r_.entries.empty() || r_.entries[0].ins != 0) refuse("no first way in at the region's first instruction");
        // Where blocks must start: each instruction a jump goes to, or a way in comes in at, or a
        // way back in goes to; past each loop head's test.
        std::vector<char> lead(n + 1, 0), past(n, 0);
        for (const Entry& e : r_.entries) {
            if (e.ins < 0 || static_cast<size_t>(e.ins) >= n) refuse("a way in outside the region");
            lead[static_cast<size_t>(e.ins)] = 1;
        }
        for (size_t i = 0; i < n; i++) {
            const Instruction& x = r_.ins[i];
            if (!x.known) continue;
            for (const Step& s : x.steps) {
                if (s.jumpTo >= 0) {
                    if (static_cast<size_t>(s.jumpTo) >= n || !r_.ins[static_cast<size_t>(s.jumpTo)].known) refuse("a jump to an instruction the region has no code for");
                    (s.pastTest ? past : lead)[static_cast<size_t>(s.jumpTo)] = 1;
                }
                if (s.jumpExit >= 0 && static_cast<size_t>(s.jumpExit) < x.exits.size() && x.exits[static_cast<size_t>(s.jumpExit)].toEntry >= 0)
                    lead[static_cast<size_t>(x.exits[static_cast<size_t>(s.jumpExit)].toEntry)] = 1;
                if (s.exit >= 0 && (static_cast<size_t>(s.exit) >= x.exits.size() || x.exits[static_cast<size_t>(s.exit)].toEntry >= 0))
                    refuse("a step leaving by a way back in");
            }
            if (x.fallExit >= 0) {
                if (static_cast<size_t>(x.fallExit) >= x.exits.size() || x.exits[static_cast<size_t>(x.fallExit)].toEntry != static_cast<int>(i) + 1)
                    refuse("a way on to the next instruction that goes elsewhere");
                lead[i + 1] = 1;
            }
        }
        for (size_t i = 0; i < n; i++)
            if (past[i] && r_.ins[i].steps.empty()) refuse("a jump past the test of an instruction with no steps");
        startOf_.assign(n, -1);
        pastOf_.assign(n, -1);
        int open = -1, fallFrom = -1;
        auto start = [&](int i, int k) {
            const int b = newBlock(BlockKind::Code);
            g_->blocks[static_cast<size_t>(b)].ins = i;
            g_->blocks[static_cast<size_t>(b)].from = k;
            if (open >= 0) fallFrom = open;
            if (fallFrom >= 0) {
                edge(fallFrom, b);
                g_->blocks[static_cast<size_t>(fallFrom)].fallTo = b;
            }
            open = b;
            fallFrom = -1;
            return b;
        };
        for (size_t i = 0; i < n; i++) {
            const Instruction& x = r_.ins[i];
            if (!x.known) {
                if (open >= 0 || fallFrom >= 0) refuse("an instruction going on to one the region has no code for");
                continue;
            }
            const int ii = static_cast<int>(i);
            if (lead[i] || open < 0) startOf_[i] = start(ii, 0);
            else startOf_[i] = open;
            const size_t count = x.steps.size();
            for (size_t k = 0; k < count; k++) {
                if (k == 1 && past[i]) pastOf_[i] = start(ii, 1);
                if (open < 0) start(ii, static_cast<int>(k));
                const Step& s = x.steps[k];
                stepNode(open, s, ii, static_cast<int>(k));
                const bool last = k + 1 == count;
                const bool goesOn = !(last && !x.fallsThrough);
                const bool toEntry = s.jumpExit >= 0 && static_cast<size_t>(s.jumpExit) < x.exits.size() && x.exits[static_cast<size_t>(s.jumpExit)].toEntry >= 0;
                if (s.jumpTo >= 0 || toEntry) {
                    if (s.jumpTo >= 0) pending_.push_back(Pending{open, s.jumpTo, s.pastTest, false});
                    else reentry(open, ii, s.jumpExit, x.exits[static_cast<size_t>(s.jumpExit)].toEntry, false);
                    fallFrom = goesOn ? open : -1;
                    open = -1;
                } else if (!goesOn) {
                    open = -1;
                    fallFrom = -1;
                }
            }
            if (count == 1 && past[i]) pastOf_[i] = start(ii, 1);
            if (!x.fallsThrough) {
                open = -1;
                fallFrom = -1;
                continue;
            }
            if (x.fallExit >= 0) {
                if (open < 0) start(ii, static_cast<int>(count));
                reentry(open, ii, x.fallExit, ii + 1, true);
                open = -1;
                fallFrom = -1;
            }
        }
        if (open >= 0 || fallFrom >= 0) refuse("the region's last instruction going on past its end");
        for (const Pending& p : pending_) {
            const int to = p.past ? pastOf_[static_cast<size_t>(p.ins)] : startOf_[static_cast<size_t>(p.ins)];
            if (to < 0) refuse("a jump to a place no block starts at");
            edge(p.from, to);
            (p.fall ? g_->blocks[static_cast<size_t>(p.from)].fallTo : g_->blocks[static_cast<size_t>(p.from)].jumpTo) = to;
        }
        // The ways in, each a block of its own: its steps on slots (the first's prologue; the
        // others' where they look again), its loads, the first's head steps; then on.
        g_->entryBlocks.assign(r_.entries.size(), -1);
        for (size_t e = 0; e < r_.entries.size(); e++) {
            const Entry& en = r_.entries[e];
            if (!r_.ins[static_cast<size_t>(en.ins)].known) refuse("a way in at an instruction the region has no code for");
            const int b = newBlock(BlockKind::Entry);
            g_->blocks[static_cast<size_t>(b)].entry = static_cast<int>(e);
            g_->entryBlocks[e] = b;
            if (e == 0 || r_.relookAtWays)
                for (const Step& s : r_.prologue) {
                    if (!s.named.empty() || !s.uses.empty() || !s.defs.empty()) refuse("a step before the region's start that names a register");
                    stepNode(b, s, -1, -1);
                }
            loads(b, static_cast<int>(e));
            for (const Step& s : en.steps) {
                stepNode(b, s, -1, -1);
                const int id = static_cast<int>(g_->nodes.size()) - 1;
                Exit out;
                out.at = en.at;
                out.top = en.top;
                out.miss = true;
                out.leaves = en.leaves;
                g_->ownExits.push_back(std::move(out));
                FrameState fs;
                fs.exit = &g_->ownExits.back();
                fs.node = id;
                g_->states.push_back(std::move(fs));
                g_->nodes[static_cast<size_t>(id)].exitState = static_cast<int>(g_->states.size()) - 1;
            }
            if (e == 0)
                for (const Step& s : r_.headOps) {
                    if (s.jumpTo >= 0 || s.jumpExit >= 0 || s.exit >= 0) refuse("a head step that jumps or leaves");
                    stepNode(b, s, -1, -1);
                }
            edge(b, startOf_[static_cast<size_t>(en.ins)]);
            g_->blocks[static_cast<size_t>(b)].fallTo = startOf_[static_cast<size_t>(en.ins)];
        }
    }

    // ---- 2. What is reached, and what dominates it ----

    void reach() {
        // Depth first from each way in, in their order: each block's postorder place.
        const size_t n = g_->blocks.size();
        std::vector<char> seen(n, 0);
        std::vector<int> post;
        for (int e : g_->entryBlocks) {
            if (seen[static_cast<size_t>(e)]) continue;
            std::vector<std::pair<int, size_t>> stack{{e, 0}};
            seen[static_cast<size_t>(e)] = 1;
            while (!stack.empty()) {
                auto& [b, k] = stack.back();
                const Block& bl = g_->blocks[static_cast<size_t>(b)];
                if (k < bl.succs.size()) {
                    const int s = bl.succs[k++];
                    if (!seen[static_cast<size_t>(s)]) {
                        seen[static_cast<size_t>(s)] = 1;
                        stack.emplace_back(s, 0);
                    }
                } else {
                    post.push_back(b);
                    stack.pop_back();
                }
            }
        }
        g_->rpo.assign(post.rbegin(), post.rend());
        for (size_t k = 0; k < g_->rpo.size(); k++) g_->blocks[static_cast<size_t>(g_->rpo[k])].order = static_cast<int>(k);
        // A block reached from no way in has no code: its edges dropped.
        for (size_t b = 0; b < n; b++) {
            Block& bl = g_->blocks[b];
            if (bl.order >= 0) {
                std::erase_if(bl.preds, [&](int p) { return g_->blocks[static_cast<size_t>(p)].order < 0; });
                continue;
            }
            bl.preds.clear();
            bl.succs.clear();
        }
    }

    // Cooper, Harvey and Kennedy's: each block's immediate dominator, over reverse postorder, the
    // ways in all under one root above them (-1 here).
    void dominators() {
        std::vector<Block>& bs = g_->blocks;
        constexpr int kRoot = -2;
        std::vector<int> idom(bs.size(), -1);
        for (int e : g_->entryBlocks) idom[static_cast<size_t>(e)] = kRoot;
        auto intersect = [&](int a, int b) {
            while (a != b) {
                if (a == kRoot || b == kRoot) return kRoot;
                if (bs[static_cast<size_t>(a)].order > bs[static_cast<size_t>(b)].order) a = idom[static_cast<size_t>(a)];
                else b = idom[static_cast<size_t>(b)];
            }
            return a;
        };
        for (bool changed = true; changed;) {
            changed = false;
            for (int b : g_->rpo) {
                if (bs[static_cast<size_t>(b)].kind == BlockKind::Entry) continue;
                int now = -1;
                for (int p : bs[static_cast<size_t>(b)].preds) {
                    if (idom[static_cast<size_t>(p)] == -1) continue;  // (not yet processed)
                    now = now == -1 ? p : intersect(p, now);
                }
                if (now != -1 && idom[static_cast<size_t>(b)] != now) {
                    idom[static_cast<size_t>(b)] = now;
                    changed = true;
                }
            }
        }
        // (A block reached from two ways in is under the root alone: its own tree's root, as they are.)
        for (size_t b = 0; b < bs.size(); b++) bs[b].idom = idom[b] == kRoot ? -1 : idom[b];
        for (int b : g_->rpo)
            if (idom[static_cast<size_t>(b)] == -1) refuse("a block reached with no dominator worked out");
        for (int b : g_->rpo)
            if (bs[static_cast<size_t>(b)].idom < 0) roots_.push_back(b);
    }
    std::vector<int> roots_;  // the dominator trees' roots, in reverse postorder: the ways in, and blocks two of them reach

    // ---- The first tier's registers, numbered; where each is live ----

    std::vector<Reg> regs_;
    std::map<Reg, int> regIndex_;
    size_t words_ = 0;
    std::vector<std::vector<uint64_t>> liveIn_;  // by block, over regs_

    int regOf(const Reg& r) const { return regIndex_.at(r); }
    void numberRegs() {
        std::set<Reg> all;
        auto take = [&](const Step& s) {
            all.insert(s.uses.begin(), s.uses.end());
            all.insert(s.defs.begin(), s.defs.end());
            all.insert(s.named.begin(), s.named.end());
        };
        for (const Node& n : g_->nodes) {
            if (n.step != nullptr) take(*n.step);
            if (n.load != nullptr) all.insert(n.load->reg);
        }
        for (const FrameState& fs : g_->states)
            for (const Step& s : fs.exit->stores) take(s);
        for (const Instruction& x : r_.ins)
            if (x.known)
                for (const Exit& e : x.exits)
                    for (const Step& s : e.stores) take(s);
        regs_.assign(all.begin(), all.end());
        for (size_t k = 0; k < regs_.size(); k++) regIndex_[regs_[k]] = static_cast<int>(k);
        words_ = (regs_.size() + 63) / 64;
    }

    // What a step reads where it leaves for its way out, and where its jump leaves.
    std::vector<int> storeUses(const Instruction& x, int exit) const {
        std::vector<int> out;
        if (exit < 0 || static_cast<size_t>(exit) >= x.exits.size()) return out;
        for (const Step& s : x.exits[static_cast<size_t>(exit)].stores)
            for (const Reg& u : s.uses) out.push_back(regOf(u));
        return out;
    }

    void liveness() {
        const size_t n = g_->blocks.size();
        std::vector<std::vector<uint64_t>> gen(n, std::vector<uint64_t>(words_, 0)), kill(n, std::vector<uint64_t>(words_, 0));
        auto on = [](std::vector<uint64_t>& b, int k) { b[static_cast<size_t>(k) / 64] |= uint64_t{1} << (k % 64); };
        auto off = [](std::vector<uint64_t>& b, int k) { b[static_cast<size_t>(k) / 64] &= ~(uint64_t{1} << (k % 64)); };
        auto has = [](const std::vector<uint64_t>& b, int k) { return (b[static_cast<size_t>(k) / 64] >> (k % 64)) & 1; };
        // Backwards through each block: what it reads before it writes it (gen), what it writes (kill).
        for (size_t b = 0; b < n; b++) {
            const Block& bl = g_->blocks[b];
            if (bl.order < 0) continue;
            std::vector<uint64_t> live(words_, 0), written(words_, 0);
            for (auto it = bl.nodes.rbegin(); it != bl.nodes.rend(); ++it) {
                const Node& nd = g_->nodes[static_cast<size_t>(*it)];
                if (nd.kind == NodeKind::Load) {
                    const int k = regOf(nd.load->reg);
                    off(live, k);
                    on(written, k);
                    continue;
                }
                if (nd.kind == NodeKind::WriteBack) {
                    const FrameState& fs = g_->states[static_cast<size_t>(nd.jumpState)];
                    for (const Step& s : fs.exit->stores)
                        for (const Reg& u : s.uses) on(live, regOf(u));
                    continue;
                }
                const Step& s = *nd.step;
                const Instruction* x = nd.ins >= 0 ? &r_.ins[static_cast<size_t>(nd.ins)] : nullptr;
                // As the first tier's findLive: a jump to a way out reads after the writes; a way
                // out where the step cannot do its part, before them.
                if (x != nullptr && s.jumpExit >= 0 && x->exits[static_cast<size_t>(s.jumpExit)].toEntry < 0)
                    for (int k : storeUses(*x, s.jumpExit)) on(live, k);
                for (const Reg& d : s.defs) {
                    off(live, regOf(d));
                    on(written, regOf(d));
                }
                if (x != nullptr && s.exit >= 0)
                    for (int k : storeUses(*x, s.exit)) on(live, k);
                for (const Reg& u : s.uses) on(live, regOf(u));
            }
            gen[b] = live;
            kill[b] = written;
        }
        liveIn_.assign(n, std::vector<uint64_t>(words_, 0));
        std::vector<uint64_t> out(words_, 0);
        for (bool changed = true; changed;) {
            changed = false;
            for (auto it = g_->rpo.rbegin(); it != g_->rpo.rend(); ++it) {
                const size_t b = static_cast<size_t>(*it);
                std::fill(out.begin(), out.end(), 0);
                for (int s : g_->blocks[b].succs)
                    for (size_t w = 0; w < words_; w++) out[w] |= liveIn_[static_cast<size_t>(s)][w];
                for (size_t w = 0; w < words_; w++) out[w] = gen[b][w] | (out[w] & ~kill[b][w]);
                if (out != liveIn_[b]) {
                    liveIn_[b] = out;
                    changed = true;
                }
            }
        }
        // Nothing is live where a way in starts: what it reads it loads.
        for (size_t e = 0; e < g_->entryBlocks.size(); e++) {
            const std::vector<uint64_t>& live = liveIn_[static_cast<size_t>(g_->entryBlocks[e])];
            for (size_t k = 0; k < regs_.size(); k++)
                if (has(live, static_cast<int>(k)))
                    refuse("register " + regName(regs_[k]) + " read at the way in at instruction " + std::to_string(r_.entries[e].ins) + " before it is loaded or written");
        }
    }

    // ---- 3. Phis ----

    // For each block, a phi for each register it starts with: the index into regs_ (by node).
    std::map<int, int> phiReg_;

    void placePhis() {
        const size_t n = g_->blocks.size();
        // Dominance frontiers (Cooper, Harvey and Kennedy's way: from each join, up from each of its
        // predecessors to the join's dominator).
        std::vector<std::set<int>> frontier(n);
        for (int b : g_->rpo) {
            const Block& bl = g_->blocks[static_cast<size_t>(b)];
            if (bl.preds.size() < 2) continue;
            for (int p : bl.preds) {
                for (int runner = p; runner != -1 && runner != bl.idom; runner = g_->blocks[static_cast<size_t>(runner)].idom) frontier[static_cast<size_t>(runner)].insert(b);
            }
        }
        // Where each register is written.
        std::vector<std::set<int>> writtenIn(regs_.size());
        for (const Node& nd : g_->nodes) {
            if (g_->blocks[static_cast<size_t>(nd.block)].order < 0) continue;
            if (nd.kind == NodeKind::Load) writtenIn[static_cast<size_t>(regOf(nd.load->reg))].insert(nd.block);
            if (nd.kind == NodeKind::Step)
                for (const Reg& d : nd.step->defs) writtenIn[static_cast<size_t>(regOf(d))].insert(nd.block);
        }
        std::vector<std::vector<int>> phisAt(n);
        for (size_t k = 0; k < regs_.size(); k++) {
            std::vector<int> work(writtenIn[k].begin(), writtenIn[k].end());
            std::set<int> placed, queued(writtenIn[k].begin(), writtenIn[k].end());
            while (!work.empty()) {
                const int b = work.back();
                work.pop_back();
                for (int y : frontier[static_cast<size_t>(b)]) {
                    if (placed.count(y)) continue;
                    if (!((liveIn_[static_cast<size_t>(y)][k / 64] >> (k % 64)) & 1)) continue;  // (pruned: not live there)
                    placed.insert(y);
                    phisAt[static_cast<size_t>(y)].push_back(static_cast<int>(k));
                    if (queued.insert(y).second) work.push_back(y);
                }
            }
        }
        // Each block's phis put first among its nodes.
        for (size_t b = 0; b < n; b++) {
            if (phisAt[b].empty()) continue;
            std::vector<int> phis;
            for (int k : phisAt[b]) {
                g_->nodes.push_back(Node{});
                Node& p = g_->nodes.back();
                p.kind = NodeKind::Phi;
                p.block = static_cast<int>(b);
                p.uses.assign(g_->blocks[b].preds.size(), -1);
                const int id = static_cast<int>(g_->nodes.size()) - 1;
                phiReg_[id] = k;
                phis.push_back(id);
            }
            std::vector<int>& nodes = g_->blocks[b].nodes;
            nodes.insert(nodes.begin(), phis.begin(), phis.end());
        }
    }

    // ---- 4. Values named ----

    std::vector<std::vector<int>> stack_;  // by register: its values, the latest last

    int newValue(int reg, int node) {
        g_->values.push_back(Value{regs_[static_cast<size_t>(reg)], node});
        const int v = static_cast<int>(g_->values.size()) - 1;
        stack_[static_cast<size_t>(reg)].push_back(v);
        return v;
    }
    int current(int reg, const char* what) const {
        const std::vector<int>& s = stack_[static_cast<size_t>(reg)];
        if (s.empty()) refuse(std::string("register ") + regName(regs_[static_cast<size_t>(reg)]) + " read by " + what + " before it is written");
        return s.back();
    }
    void readState(int st) {
        FrameState& fs = g_->states[static_cast<size_t>(st)];
        for (size_t k = 0; k < fs.exit->stores.size(); k++) {
            const Step& s = fs.exit->stores[k];
            for (size_t u = 0; u < s.uses.size(); u++) fs.uses[k][u] = current(regOf(s.uses[u]), "a way out");
        }
    }

    void rename() {
        stack_.assign(regs_.size(), {});
        const size_t n = g_->blocks.size();
        std::vector<std::vector<int>> kids(n);
        for (int b : g_->rpo)
            if (g_->blocks[static_cast<size_t>(b)].idom >= 0) kids[static_cast<size_t>(g_->blocks[static_cast<size_t>(b)].idom)].push_back(b);
        // Depth first over the dominator tree from each way in: entering a block names its values;
        // leaving it, they are taken off the stacks again.
        struct Visit {
            int block;
            bool leaving;
        };
        for (int e : roots_) {
            std::vector<Visit> work{{e, false}};
            std::vector<std::vector<int>> pushed(n);
            while (!work.empty()) {
                const Visit v = work.back();
                work.pop_back();
                const size_t b = static_cast<size_t>(v.block);
                if (v.leaving) {
                    for (auto it = pushed[b].rbegin(); it != pushed[b].rend(); ++it) stack_[static_cast<size_t>(*it)].pop_back();
                    continue;
                }
                work.push_back(Visit{v.block, true});
                for (int id : g_->blocks[b].nodes) {
                    Node& nd = g_->nodes[static_cast<size_t>(id)];
                    switch (nd.kind) {
                        case NodeKind::Phi: {
                            const int k = phiReg_.at(id);
                            nd.defs = {newValue(k, id)};
                            pushed[b].push_back(k);
                            break;
                        }
                        case NodeKind::Load: {
                            const int k = regOf(nd.load->reg);
                            nd.defs = {newValue(k, id)};
                            pushed[b].push_back(k);
                            break;
                        }
                        case NodeKind::WriteBack: readState(nd.jumpState); break;
                        case NodeKind::Copy: break;  // (made later)
                        case NodeKind::Step: {
                            const Step& s = *nd.step;
                            nd.uses.clear();
                            for (const Reg& u : s.uses) nd.uses.push_back(current(regOf(u), s.stem.c_str()));
                            const Instruction* x = nd.ins >= 0 ? &r_.ins[static_cast<size_t>(nd.ins)] : nullptr;
                            if (x != nullptr && s.exit >= 0) {
                                nd.exitState = state(nd.ins, s.exit, id);
                                readState(nd.exitState);
                            }
                            nd.defs.clear();
                            for (const Reg& d : s.defs) {
                                const int k = regOf(d);
                                nd.defs.push_back(newValue(k, id));
                                pushed[b].push_back(k);
                            }
                            if (x != nullptr && s.jumpExit >= 0 && x->exits[static_cast<size_t>(s.jumpExit)].toEntry < 0) {
                                nd.jumpState = state(nd.ins, s.jumpExit, id);
                                readState(nd.jumpState);
                            }
                            break;
                        }
                    }
                }
                // Each successor's phis, for the way from here.
                // (Every place it has among their predecessors: a jump to the block it falls into too.)
                for (int s : g_->blocks[b].succs) {
                    const Block& sb = g_->blocks[static_cast<size_t>(s)];
                    for (size_t slot = 0; slot < sb.preds.size(); slot++) {
                        if (sb.preds[slot] != v.block) continue;
                        for (int id : sb.nodes) {
                            Node& p = g_->nodes[static_cast<size_t>(id)];
                            if (p.kind != NodeKind::Phi) break;
                            p.uses[slot] = current(phiReg_.at(id), "a phi");
                        }
                    }
                }
                const std::vector<int>& under = kids[b];
                for (auto it = under.rbegin(); it != under.rend(); ++it) work.push_back(Visit{*it, false});
            }
        }
    }

    // Each block's place in a walk of the dominator tree, in and out, for dominance by numbers.
    void dominatorWalk() {
        const size_t n = g_->blocks.size();
        std::vector<std::vector<int>> kids(n);
        for (int b : g_->rpo)
            if (g_->blocks[static_cast<size_t>(b)].idom >= 0) kids[static_cast<size_t>(g_->blocks[static_cast<size_t>(b)].idom)].push_back(b);
        g_->pre.assign(n, -1);
        g_->post.assign(n, -1);
        int clock = 0;
        for (int e : roots_) {
            std::vector<std::pair<int, size_t>> stack{{e, 0}};
            g_->pre[static_cast<size_t>(e)] = clock++;
            while (!stack.empty()) {
                auto& [b, k] = stack.back();
                if (k < kids[static_cast<size_t>(b)].size()) {
                    const int c = kids[static_cast<size_t>(b)][k++];
                    g_->pre[static_cast<size_t>(c)] = clock++;
                    stack.emplace_back(c, 0);
                } else {
                    g_->post[static_cast<size_t>(b)] = clock++;
                    stack.pop_back();
                }
            }
        }
    }
};


std::string nodeText(const Graph& g, int id) {
    const Node& n = g.nodes[static_cast<size_t>(id)];
    auto vals = [](const std::vector<int>& vs) {
        std::string s;
        for (int v : vs) s += " v" + std::to_string(v);
        return s;
    };
    std::string s = "    ";
    if (!n.defs.empty()) {
        for (size_t k = 0; k < n.defs.size(); k++) s += (k ? ", v" : "v") + std::to_string(n.defs[k]);
        s += " =";
    }
    switch (n.kind) {
        case NodeKind::Phi: {
            s += " phi";
            const Block& b = g.blocks[static_cast<size_t>(n.block)];
            for (size_t k = 0; k < n.uses.size(); k++) s += " v" + std::to_string(n.uses[k]) + "@b" + std::to_string(b.preds[k]);
            s += "   ; " + regName(g.values[static_cast<size_t>(n.defs[0])].reg);
            return s;
        }
        case NodeKind::Load:
            s += " load " + std::to_string(n.load->reg.slot) + (n.load->check.empty() ? "" : " (" + n.load->check + ")");
            s += "   ; " + regName(n.load->reg);
            return s;
        case NodeKind::WriteBack: s += " write back s" + std::to_string(n.jumpState); return s;
        case NodeKind::Copy: s += " copy v" + std::to_string(n.uses.empty() ? -1 : n.uses[0]); return s;
        case NodeKind::Step: break;
    }
    const Step& st = *n.step;
    s += " " + st.stem + vals(n.uses);
    if (st.slot != 0 || st.slot2 != 0) s += " [" + std::to_string(st.slot) + "," + std::to_string(st.slot2) + "]";
    if (n.exitState >= 0) s += " leaves s" + std::to_string(n.exitState);
    if (n.jumpState >= 0) s += " jumps out s" + std::to_string(n.jumpState);
    if (st.jumpTo >= 0) s += std::string(" jumps to ") + std::to_string(st.jumpTo) + (st.pastTest ? " past its test" : "");
    return s;
}

}  // namespace

GraphPtr build(const Region& r, std::string& why) {
    try {
        Builder b(r);
        b.make();
        return GraphPtr(b.take());
    } catch (const std::exception& e) {
        why = e.what();
        return nullptr;
    }
}

void orderAgain(Graph& g) {
    Builder b(*g.region, g);
    b.take();
}

std::string check(const Graph& g) {
    auto bad = [](const std::string& s) { return s; };
    const size_t nb = g.blocks.size();
    for (size_t b = 0; b < nb; b++) {
        const Block& bl = g.blocks[b];
        if (bl.order < 0) continue;
        for (int s : bl.succs) {
            const auto& p = g.blocks[static_cast<size_t>(s)].preds;
            if (std::count(p.begin(), p.end(), static_cast<int>(b)) != std::count(bl.succs.begin(), bl.succs.end(), s))
                return bad("b" + std::to_string(b) + " goes to b" + std::to_string(s) + ", which does not have it before it as often");
        }
        for (int p : bl.preds) {
            const auto& s = g.blocks[static_cast<size_t>(p)].succs;
            if (std::find(s.begin(), s.end(), static_cast<int>(b)) == s.end()) return bad("b" + std::to_string(b) + " has b" + std::to_string(p) + " before it, which does not go to it");
        }
        if (bl.kind == BlockKind::Entry && !bl.preds.empty()) return bad("way in b" + std::to_string(b) + " has blocks before it");
        if (bl.kind != BlockKind::Entry && bl.preds.empty()) return bad("b" + std::to_string(b) + " has no block before it");
    }
    // Every value made once, by the node it says; every use made where it is read, on every way there.
    std::vector<int> madeBy(g.values.size(), -1);
    for (size_t id = 0; id < g.nodes.size(); id++) {
        const Node& n = g.nodes[id];
        if (g.blocks[static_cast<size_t>(n.block)].order < 0) continue;
        for (int v : n.defs) {
            if (v < 0 || static_cast<size_t>(v) >= g.values.size()) return bad("node " + std::to_string(id) + " makes a value that is not one");
            if (madeBy[static_cast<size_t>(v)] >= 0) return bad("v" + std::to_string(v) + " made twice");
            madeBy[static_cast<size_t>(v)] = static_cast<int>(id);
            if (g.values[static_cast<size_t>(v)].def != static_cast<int>(id)) return bad("v" + std::to_string(v) + " says another node makes it");
        }
    }
    // Where a node is among its block's nodes.
    std::vector<int> place(g.nodes.size(), -1);
    for (const Block& bl : g.blocks)
        for (size_t k = 0; k < bl.nodes.size(); k++) place[static_cast<size_t>(bl.nodes[k])] = static_cast<int>(k);
    // Whether value v is made before the node `id` reads it: in a block that dominates the reader's,
    // or earlier in the same one (at the end of block `atEnd`, for a phi's).
    auto before = [&](int v, int id, int atEnd) -> std::string {
        if (v < 0 || static_cast<size_t>(v) >= g.values.size() || madeBy[static_cast<size_t>(v)] < 0) return "reads a value no node makes";
        const Node& def = g.nodes[static_cast<size_t>(madeBy[static_cast<size_t>(v)])];
        const int useBlock = atEnd >= 0 ? atEnd : g.nodes[static_cast<size_t>(id)].block;
        if (def.block == useBlock) {
            if (atEnd < 0 && place[static_cast<size_t>(madeBy[static_cast<size_t>(v)])] >= place[static_cast<size_t>(id)]) return "reads v" + std::to_string(v) + " before it is made";
            return "";
        }
        if (!dominates(g, def.block, useBlock)) return "reads v" + std::to_string(v) + ", made in b" + std::to_string(def.block) + ", which is not on every way to it";
        return "";
    };
    for (size_t b = 0; b < nb; b++) {
        const Block& bl = g.blocks[b];
        if (bl.order < 0) continue;
        bool phis = true;
        for (int id : bl.nodes) {
            const Node& n = g.nodes[static_cast<size_t>(id)];
            if (n.kind == NodeKind::Phi) {
                if (!phis) return bad("a phi after other nodes in b" + std::to_string(b));
                if (n.uses.size() != bl.preds.size()) return bad("a phi in b" + std::to_string(b) + " with " + std::to_string(n.uses.size()) + " values for " + std::to_string(bl.preds.size()) + " ways in");
                for (size_t k = 0; k < n.uses.size(); k++) {
                    const std::string w = before(n.uses[k], id, bl.preds[k]);
                    if (!w.empty()) return bad("phi v" + std::to_string(n.defs[0]) + " in b" + std::to_string(b) + " " + w);
                    if (!g.copiesPropagated && !(g.values[static_cast<size_t>(n.uses[k])].reg == g.values[static_cast<size_t>(n.defs[0])].reg))
                        return bad("phi v" + std::to_string(n.defs[0]) + " meets a value of another register");
                }
                continue;
            }
            phis = false;
            for (int u : n.uses) {
                const std::string w = before(u, id, -1);
                if (!w.empty()) return bad(nodeText(g, id) + " in b" + std::to_string(b) + " " + w);
            }
            if (n.kind == NodeKind::Step) {
                if (n.uses.size() != n.step->uses.size() || n.defs.size() != n.step->defs.size()) return bad(nodeText(g, id) + ": its values not its step's");
                for (size_t k = 0; k < n.uses.size(); k++)
                    if (!g.copiesPropagated && !(g.values[static_cast<size_t>(n.uses[k])].reg == n.step->uses[k])) return bad(nodeText(g, id) + ": reads a value of another register");
                if (n.step->exit >= 0 && n.ins >= 0 && n.exitState < 0) return bad(nodeText(g, id) + ": leaves with no frame state");
                if (n.step->jumpExit >= 0 && n.ins >= 0 && n.jumpState < 0 && g.region->ins[static_cast<size_t>(n.ins)].exits[static_cast<size_t>(n.step->jumpExit)].toEntry < 0)
                    return bad(nodeText(g, id) + ": jumps out with no frame state");
            }
            for (int st : {n.exitState, n.jumpState}) {
                if (st < 0) continue;
                const FrameState& fs = g.states[static_cast<size_t>(st)];
                if (fs.node != id) return bad("s" + std::to_string(st) + " says it leaves from another node");
                for (size_t k = 0; k < fs.uses.size(); k++)
                    for (size_t u = 0; u < fs.uses[k].size(); u++) {
                        const int v = fs.uses[k][u];
                        const std::string w = before(v, id, -1);
                        // (A way out where the step cannot do its part reads the values before the step's
                        // own writes: one the step makes is not one it reads.)
                        if (!w.empty() && !(st == n.jumpState && madeBy[static_cast<size_t>(v)] == id)) return bad("s" + std::to_string(st) + " " + w);
                        if (st == n.exitState && madeBy[static_cast<size_t>(v)] == id) return bad("s" + std::to_string(st) + " reads what its step makes, as it leaves before making it");
                        if (!g.copiesPropagated && !(g.values[static_cast<size_t>(v)].reg == fs.exit->stores[k].uses[u])) return bad("s" + std::to_string(st) + " writes back a value of another register");
                    }
            }
        }
    }
    return "";
}

std::string list(const Graph& g) {
    std::string out = "ssa " + g.region->name + ": " + std::to_string(g.rpo.size()) + " blocks, " + std::to_string(g.values.size()) + " values\n";
    for (int b : g.rpo) {
        const Block& bl = g.blocks[static_cast<size_t>(b)];
        out += "  b" + std::to_string(b);
        if (bl.kind == BlockKind::Entry) out += " (way in at " + std::to_string(g.region->entries[static_cast<size_t>(bl.entry)].ins) + ")";
        else if (bl.kind == BlockKind::Reentry) out += " (back in at " + std::to_string(g.region->entries[static_cast<size_t>(bl.entry)].ins) + ")";
        else out += " (" + std::to_string(bl.ins) + "." + std::to_string(bl.from) + " at " + std::to_string(g.region->ins[static_cast<size_t>(bl.ins)].at) + ")";
        out += " from";
        for (int p : bl.preds) out += " b" + std::to_string(p);
        out += ", to";
        for (int s : bl.succs) out += " b" + std::to_string(s);
        if (bl.idom >= 0) out += ", under b" + std::to_string(bl.idom);
        out += "\n";
        for (int id : bl.nodes) out += nodeText(g, id) + "\n";
    }
    for (size_t s = 0; s < g.states.size(); s++) {
        const FrameState& fs = g.states[s];
        out += "  s" + std::to_string(s) + ": to " + std::to_string(fs.exit->at) + " top " + std::to_string(fs.exit->top) + (fs.exit->miss ? " (a miss)" : "") + ":";
        for (size_t k = 0; k < fs.uses.size(); k++) {
            out += " " + fs.exit->stores[k].stem + "@" + std::to_string(fs.exit->stores[k].slot) +
                   (fs.exit->stores[k].stem == "copyslot" ? "<" + std::to_string(fs.exit->stores[k].slot2) : std::string());
            for (int v : fs.uses[k]) out += " v" + std::to_string(v);
        }
        out += "\n";
    }
    return out;
}

Size sizeOf(const Graph& g) {
    Size s;
    s.blocks = g.rpo.size();
    s.values = g.values.size();
    s.states = g.states.size();
    for (const Node& n : g.nodes)
        if (n.kind == NodeKind::Phi && g.blocks[static_cast<size_t>(n.block)].order >= 0) s.phis++;
    return s;
}

Mode mode() {
    static const Mode m = [] {
        const char* asked = std::getenv("WW_SSA");
        // (Two tiers unless asked otherwise, since part S's gate was met: WW_SSA=0 or off, the first alone.)
        if (asked == nullptr) return Mode::On;
        const std::string a(asked);
        return a == "0" || a == "off" ? Mode::Off
             : a == "graph"           ? Mode::Graph
             : a == "registers"       ? Mode::Registers
             : a == "only"            ? Mode::Only
             : a == "compare"         ? Mode::Compare
                                      : Mode::On;
    }();
    return m;
}

namespace {
// What WW_SSA_STATS tells as the program ends: the graphs made, their sizes, and why the rest were not.
struct Tally {
    long made = 0, refused = 0, wrong = 0, allocated = 0, unallocated = 0, wrongCode = 0, emitted = 0, unwritten = 0;
    size_t spilled = 0, moves = 0;
    Size size;
    std::map<std::string, long> why;
    // (WW_SSA_STATS a file's name, not 1: added to the end of that file, so that a test run's
    // programs, each of them, leave theirs in one place and their output is not changed.)
    ~Tally() {
        const char* asked = std::getenv("WW_SSA_STATS");
        if (asked == nullptr || (made == 0 && refused == 0)) return;
        const bool toFile = std::strcmp(asked, "1") != 0;
        std::FILE* out = toFile ? std::fopen(asked, "a") : stderr;
        if (out == nullptr) return;
        std::fprintf(out, "ssa: %ld graphs made (%zu blocks, %zu values, %zu phis, %zu frame states), %ld refused, %ld wrong\n", made, size.blocks, size.values,
                     size.phis, size.states, refused, wrong);
        if (allocated + unallocated > 0)
            std::fprintf(out, "  registers given %ld (%zu values in cells, %zu moves), refused %ld, code wrong %ld; %ld regions made, %ld not written\n", allocated, spilled, moves, unallocated, wrongCode, emitted, unwritten);
        for (const auto& [w, count] : why) std::fprintf(out, "  %ld: %s\n", count, w.c_str());
        if (toFile) std::fclose(out);
    }
} tally;
std::mutex tallyLock;  // (each thread making regions adds to it)
template <class Add>
void added(Add add) {
    std::lock_guard<std::mutex> hold(tallyLock);
    add();
}
}  // namespace

namespace {
bool showing(const Region& r, bool dumping) {
    static const char* const dump = std::getenv("WW_DUMP_SSA");
    return dumping || (dump != nullptr && (std::strcmp(dump, "*") == 0 || r.name.rfind(std::string(dump) + "@", 0) == 0));
}
void counted(const std::string& why) {
    // (The reason without the register or instruction it names, so that like ones are counted together.)
    std::string kind = why;
    for (char& c : kind)
        if (c >= '0' && c <= '9') c = '#';
    std::lock_guard<std::mutex> hold(tallyLock);
    tally.why[kind]++;
}
// The region's graph made and checked, and (`registers`) its registers given and its code laid out
// and checked (`checking`): true where all that was done.
bool prepare(const Region& r, bool show, bool registers, bool checking, GraphPtr& g, Code& code) {
    std::string why;
    g = build(r, why);
    if (g == nullptr) {
        added([&] { tally.refused++; });
        counted(why);
        if (show) std::fprintf(stderr, "ssa %s: no graph: %s\n", r.name.c_str(), why.c_str());
        return false;
    }
    mayGiveUp();
    const Size s = sizeOf(*g);
    added([&] {
        tally.made++;
        tally.size.blocks += s.blocks;
        tally.size.values += s.values;
        tally.size.phis += s.phis;
        tally.size.states += s.states;
    });
    if (checking) {
        const std::string wrong = check(*g);
        if (!wrong.empty()) {
            added([&] { tally.wrong++; });
            std::fprintf(stderr, "ssa %s: the graph is wrong: %s\n%s", r.name.c_str(), wrong.c_str(), list(*g).c_str());
            return false;
        }
    }
    if (cleanGraph(*g) > 0 && checking) {
        const std::string wrong = check(*g);
        if (!wrong.empty()) {
            added([&] { tally.wrong++; });
            std::fprintf(stderr, "ssa %s: the graph cleaned up is wrong: %s\n%s", r.name.c_str(), wrong.c_str(), list(*g).c_str());
            return false;
        }
    }
    if (show) std::fprintf(stderr, "%s", list(*g).c_str());
    if (!registers) return true;
    mayGiveUp();
    const std::string not_ = giveRegisters(*g, code, checking);
    if (!not_.empty()) {
        added([&] { tally.unallocated++; });
        counted("registers: " + not_);
        if (show) std::fprintf(stderr, "ssa %s: no registers: %s\n", r.name.c_str(), not_.c_str());
        return false;
    }
    added([&] { tally.allocated++, tally.spilled += code.spilled, tally.moves += code.moves; });
    if (checking) {
        std::string bad = check(*g);
        if (bad.empty()) bad = verify(*g, code);
        if (!bad.empty()) {
            added([&] { tally.wrongCode++; });
            std::fprintf(stderr, "ssa %s: its code is wrong: %s\n%s%s", r.name.c_str(), bad.c_str(), list(*g).c_str(), listCode(*g, code).c_str());
            return false;
        }
    }
    if (show) std::fprintf(stderr, "%s", listCode(*g, code).c_str());
    return true;
}
}  // namespace

void take(const Region& r, bool dumping) {
    if (mode() != Mode::Graph && mode() != Mode::Registers) return;
    GraphPtr g;
    Code code;
    prepare(r, showing(r, dumping), mode() == Mode::Registers, true, g, code);
}

std::vector<std::pair<uint32_t, void*>> make(const Region& r, bool dumping, std::vector<std::string>* names) {
    if (mode() != Mode::On && mode() != Mode::Only && mode() != Mode::Compare) return {};
    // Its graph, registers and code checked as they are made where WW_SSA_CHECK=1 asks, and always
    // where the tiers are compared (the checks are the testing's, not the running's).
    static const bool checking = [] {
        const char* asked = std::getenv("WW_SSA_CHECK");
        return mode() == Mode::Compare ? asked == nullptr || std::string(asked) != "0" : asked != nullptr && std::string(asked) == "1";
    }();
    GraphPtr g;
    Code code;
    const bool show = showing(r, dumping);
    if (!prepare(r, show, true, checking, g, code)) return {};
    mayGiveUp();
    std::vector<std::string> steps;
    auto ways = emit(*g, code, show || names != nullptr ? &steps : nullptr);
    if (names != nullptr) *names = steps;
    if (show) {
        std::fprintf(stderr, "ssa %s: %zu ways in, %zu steps:\n  ", r.name.c_str(), ways.size(), steps.size());
        for (const std::string& s : steps) std::fprintf(stderr, "%s ", s.c_str());
        std::fprintf(stderr, "\n");
    }
    if (!ways.empty()) {
        added([&] { tally.emitted++; });
    } else {
        // (Its code not written: a step no encoder knows by the name it was given, or no code memory. The first tier's
        // then runs, slower and with nothing said: part 10's first try named a step's registers wrong, three
        // regions three times slower. Said where the code is checked.)
        added([&] { tally.unwritten++; });
        if (checking || show) std::fprintf(stderr, "ssa %s: its code could not be written\n", r.name.c_str());
    }
    return ways;
}

}  // namespace ww::native::ssa
