// The SSA tier's graph (emitter plan part S; ssa.h), as its parts share it: made in ssa.cpp,
// given registers in ssa_registers.cpp, made code in ssa_code.cpp.
#pragma once

#include <cstdint>
#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "ssa.h"

namespace ww::native::ssa {

// What a block's node is: a step of the region's, a load at a way in, a phi, or the writing back
// of a way out's frame state (at the start of a block on the way to an instruction the VM comes
// back in at).
// (And a copy, which the registers put before a step that changes a value in place where the
// value is wanted after it: ssa_registers.cpp.)
enum class NodeKind : uint8_t { Step, Load, Phi, WriteBack, Copy };

struct Node {
    NodeKind kind = NodeKind::Step;
    int block = -1;
    const Step* step = nullptr;  // a Step's (and the prologue's, the head's)
    int ins = -1, at = -1;       // where the step is: its instruction and its place there (-1: a way in's)
    const Load* load = nullptr;  // a Load's
    int entry = -1;              // a Load's way in (an index into Region::entries)
    // The values read and written, in the order of the step's uses and defs; a phi's, one for each
    // of its block's predecessors, and the one it makes; a load's, the one it makes.
    std::vector<int> uses, defs;
    // The frame state written back where the step leaves where it cannot do its part (`exit`),
    // and where it jumps to a way out (`jumpExit`); a WriteBack's, the one it writes.
    int exitState = -1, jumpState = -1;
};

struct Value {
    Reg reg;       // the first tier's register it is a value of
    int def = -1;  // the node that makes it
};

// What a way out writes back where it leaves from one place: each of its stores, and the value of
// each register the store reads, there.
struct FrameState {
    const Exit* exit = nullptr;
    int ins = -1, exitIndex = -1;  // its instruction and which of that one's ways out
    int node = -1;                 // where it leaves from
    std::vector<std::vector<int>> uses;
};

enum class BlockKind : uint8_t { Code, Entry, Reentry };

struct Block {
    BlockKind kind = BlockKind::Code;
    int ins = -1, from = 0;  // a Code block's start: its instruction, its first step
    int entry = -1;          // an Entry's way in; a Reentry's way in it loads for
    std::vector<int> nodes;  // its phis first, then the rest in order
    std::vector<int> preds, succs;
    int idom = -1;           // -1 for the ways in (and the root)
    int order = -1;          // its place in reverse postorder (-1: not reached)
    // Where it goes: by its last step's jump (`jumpTo`), and on past it, or its only way on (`fallTo`); -1 none.
    int jumpTo = -1, fallTo = -1;
    bool onFall = false;     // a Reentry on the way on from an instruction (not a jump's)
};

struct Graph {
    const Region* region = nullptr;
    std::vector<Block> blocks;
    Many<Node> nodes;
    std::vector<Value> values;
    std::vector<FrameState> states;
    std::vector<int> entryBlocks;  // each way in's block, by Region::entries
    std::vector<int> rpo;          // the blocks reached, in reverse postorder
    std::vector<int> pre, post;    // each block's place walking the dominator tree, in and out
    // Moves left out, their reads reading what was moved (ssa_registers.cpp): a value read may since
    // be of another of the first tier's registers than the one read (the check says nothing of it).
    bool copiesPropagated = false;
    // Steps of the graph's own (part 9.3: a constant worked out), which its nodes point at as at the region's.
    std::deque<Step> ownSteps;
    // And ways out of its own (part 9.4: a step done before its loop leaving as the way in's checks do).
    std::deque<Exit> ownExits;
};

// Whether block a dominates block b (both reached).
// The check a way in's load makes: the VM's way in (`check`), or the region's own way back in (`within`).
inline const std::string& checkOf(const Graph& g, const Node& n) {
    return g.blocks[static_cast<size_t>(n.block)].kind == BlockKind::Reentry ? n.load->within : n.load->check;
}
inline bool dominates(const Graph& g, int a, int b) {
    return g.pre[static_cast<size_t>(a)] <= g.pre[static_cast<size_t>(b)] && g.post[static_cast<size_t>(b)] <= g.post[static_cast<size_t>(a)];
}

// ---- The code made of a graph, with its registers (ssa_registers.cpp) ----

// Where a value is: a register of its class (int or float) or one of the region's cells
// (RegionContext::homes), as one number: a register cls * 64 + r, a cell 128 + c.
constexpr int kCellLoc = 128;
inline int regLoc(int cls, int r) { return cls * 64 + r; }
inline int cellLoc(int c) { return kCellLoc + c; }
inline bool isCell(int loc) { return loc >= kCellLoc; }
inline int locCls(int loc) { return loc >> 6; }
inline int locIndex(int loc) { return isCell(loc) ? loc - kCellLoc : loc & 63; }

// One thing the code does, in order: a step of the graph's (its registers by its name), a move of
// a value from one place to another, a slot loaded at a way in (checked first, `Check`), one of a
// way out's stores, a jump, a return to the VM.
struct MOp {
    enum class Kind : uint8_t { Step, Move, SlotLoad, Check, FrameStore, Jump, Ret, Call, Inline, Leave } kind = Kind::Step;
    int node = -1;              // Step, SlotLoad, Check: the graph's node
    int state = -1, store = -1;  // FrameStore: the frame state, and which of its way out's stores
    std::vector<int> regs;       // Step, FrameStore: the registers its name gives, in order
    int src = -1, dst = -1;      // Move: from and to (places, as regLoc and cellLoc make them); SlotLoad: dst
    int jump = -1;               // Step (its jump, or its jump to a way out), Jump: a label
    int exit = -1;               // Step (where it cannot do its part), Check: a label
    bool goesOn = true;          // Step: whether it may go on to what follows
    int64_t ret = 0;             // Ret: where the VM goes on, its top, whether it is a miss
    // Call (emitter plan part 6): the call the region makes itself (native::CallInfo), in a way out's piece
    // after its stores; on to `jump` (the way in after the call) where the callee returns, and on to
    // what follows (its Ret, the VM making the call) where the call cannot be made.
    const void* call = nullptr;
    // Inline (part 7): the call checked and its arguments put in the callee's frame, on to `jump` (the way
    // in of the body put in place); a miss where another class came; on to what follows where it cannot.
    // Leave (part 7): from a body put in place, the callee's frame kept for the VM, its way out `ret`; the
    // caller's Ret follows.
    // What the check of the code follows: a Step's reads and writes (a place and the value there:
    // its name's registers, and the flag), a Move's value moved (and the value it is there, a
    // phi's, where the two differ), a SlotLoad's value.
    std::vector<std::pair<int, int>> reads, writes;
    int value = -1, asValue = -1;
    // A Step's jump: values become phis' where they are, on the way it jumps (no code: what the check follows).
    std::vector<std::pair<int, int>> jumpRenames;
};
// A run of the code at a label, going on into the next unless its last does not.
struct Piece {
    int label = -1;
    Many<MOp> ops;
};
struct Code {
    Many<Piece> pieces;
    std::vector<int> entryLabels;  // each way in's (Region::entries)
    int labels = 0;
    int cells = 0;                 // the cells it keeps values in (the last of them for moves in a circle)
    size_t spilled = 0, moves = 0; // (WW_SSA_STATS: values kept in cells, moves made)
};

// Repeated work done once, constants worked out and steps nothing reads left out (emitter plan part 9.3,
// ssa_clean.cpp): how many nodes left out. WW_CLEAN=0: none.
int cleanGraph(Graph& g);
// The graph's blocks put in order again, and which dominate which, after some were left out (0.10.00049).
void orderAgain(Graph& g);

// The graph's values given registers, and its code laid out with them: "" where done, or why
// not. Copies are put into the graph where a step changes a value in place that is wanted after.
std::string giveRegisters(Graph& g, Code& out, bool checking = true);
// What is wrong with the code: a step reading a register that does not hold the value it names,
// on some way there; "" where nothing is.
std::string verify(const Graph& g, const Code& c);
std::string listCode(const Graph& g, const Code& c);
// The code written as the encoders' steps (ssa_code.cpp): each way in the VM goes in by (Entry::way),
// the first first, with its address in the code; none where the code memory could not be had.
std::vector<std::pair<uint32_t, void*>> emit(const Graph& g, const Code& c, std::vector<std::string>* names);

}  // namespace ww::native::ssa
