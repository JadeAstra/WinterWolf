// Objects a region makes and nothing keeps (emitter plan part 8, step 8.2; ssa.h's keepInRegisters).
//
// A region makes an object itself where its class's initializer only gives fields its arguments and
// constants (regions.cpp's objectMade: steps mkobj, then boxi and boxf writing the fields). Here, on
// the region's description before its graph is made, with the bodies part 7 put in place, such an
// object is not made where every step that has it is one of a few known ones:
//   - its fields are registers of the region's own: a field read (getpi, getpf) is a move from one, a
//     field written (setpi, setpf) a move to one;
//   - what asks its class knows the answer, but for what a global holds (clsflag: clsis);
//   - a copy of the slot it is in (copyslot) is another slot it is in, nothing copied;
//   - where the region leaves and the VM would see it, it is made then, from its registers, into each
//     slot it is in, before what that way out writes back (mkobjat, which never leaves).
// Which slots hold it is followed through the region, for each making apart: `Is` where they hold it on
// every way there, `May` where they do on some (or hold one made a time round before), which nothing may
// read. Any step not known, or a slot read that may hold it, and it is made as it was (why: WW_TRACE_OBJECTS).
#include "ssa.h"

#include "../value.h"
#include "native.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ww::native::ssa {

namespace {

enum Holds : uint8_t { Is = 1, May = 2 };  // (a slot not there: holds something else)
using State = std::map<int, Holds>;

// What a step does with the frame's slots: those it reads, those it writes; `known` false where it may
// touch any.
struct Touch {
    bool known = true;
    std::vector<int> reads, writes;
};

bool startsWith(const std::string& s, const char* with) { return s.compare(0, std::strlen(with), with) == 0; }

Touch touches(const Step& s) {
    static const std::set<std::string> none = {
        "deci",   "movi",   "addwi",  "inci",   "divi",   "modi",   "andi",   "ori",    "xori",   "waddi",  "wsubi",  "wmuli",  "shli",   "shri",
        "ushri",  "negi",   "mini",   "maxi",   "chkdivi", "chkshift", "chkbyte", "absi", "jfalse", "jtrue",  "notflag", "noflag", "jump",   "movf",
        "sqrtf",  "setfk",  "cvtif",  "cvtfi",  "roundi", "setik",  "addwik", "muli",   "mulik",  "divik",  "modik",  "wmulik", "addi",   "subi",
        "addik",  "addikr", "subik",  "subikr", "mulikr", "andik",  "orik",   "xorik",  "waddik", "wsubik", "shlik",  "shrik",  "ushrik", "ushr32",
        "jgeii",  "jneii",  "jnltii", "jnleii", "jngtii", "jngeii", "jneqii", "jeqii",  "jnltik", "jnleik", "jngtik", "jngeik", "jneqik", "jeqik",
        "ltii",   "leii",   "gtii",   "geii",   "eqii",   "ltik",   "leik",   "gtik",   "geik",   "eqik",   "addf",   "subf",   "mulf",   "divf",
        "addfk",  "subfk",  "mulfk",  "divfk",  "addfkr", "subfkr", "mulfkr", "divfkr", "modf", "modfk", "modfkr", "mathf", "mathff", "negf",   "absf",   "minf",   "maxf",   "floori", "ceili",
        "ltff",   "leff",   "gtff",   "geff",   "eqff",   "ltfk",   "lefk",   "gtfk",   "gefk",   "eqfk",   "jnltff", "jnleff", "jngtff", "jngeff",
        "jneqff", "jnltfk", "jnlefk", "jngtfk", "jngefk", "jneqfk", "jgtfk",  "jlefk",  "safepoint", "loopback", "inroom", "packb", "clsis", "cellk", "cellc",
        "hidxf", "hidxfk", "hidxw", "hidxwk", "hidxbool", "hidxn16s", "hidxn16u", "hidxn32s", "hidxn32u", "hidxnk16s", "hidxnk16u", "hidxnk32s",
        "hidxnk32u", "hidxn32f", "hidxnk32f", "hsetn32f", "hidxpb", "hidxpi", "hidxpf", "hidxps", "tof32", "hidxp2i", "hidxp2w", "hidxp2h", "hsetf", "hsetwi", "hsetwb", "hsetbool", "hgetpi", "hgetpf",
        "hsetpi", "hsetpf", "putp", "rcntae", "rcntai", "rcntde", "rcntdi", "ctxsi", "ctxli", "ctxsf", "ctxlf", "homesi", "homeli", "homesf",
        "homelf", "ret"
};
    static const std::set<std::string> reads = {"isnull", "loadflag", "loadi", "loadf", "chki", "chklist", "fitot", "chkf", "chkint", "chkbyk",
                                                "getpi",  "getpf",    "notnull", "clsflag", "setpi", "setpf", "boxi", "boxf", "boxc", "objcls", "fitsv", "sizew", "idxf", "idxfk", "idxw", "idxwk", "isplace",
                                                "boxb", "boxs", "valpb", "valpi", "valph", "valpw", "valpf", "valps",
                                                "inlpi", "inlpb", "inlpf", "inlps", "inlsi", "inlsb", "inlsf", "inlss",
                                                "itmsi", "itmsb", "itmsf", "itmss", "idxpb", "idxpi", "idxpf", "idxps"};
    static const std::set<std::string> writes = {"storei", "storeby", "storeb", "storef", "nullslot", "poisonslot", "setnull", "settrue", "setfalse", "mkobjat", "mkobjq", "vcell", "slotk", "mkvalat"};
    const int slot = static_cast<int>(s.slot), slot2 = static_cast<int>(s.slot2);
    Touch t;
    if (none.count(s.stem) != 0) return t;
    // (The loops' jumps back: a comparison of registers.)
    if (startsWith(s.stem, "loopgt") || startsWith(s.stem, "looplt") || startsWith(s.stem, "loople") || startsWith(s.stem, "loopge") ||
        startsWith(s.stem, "loopeq") || startsWith(s.stem, "loopne"))
        return t;
    if (reads.count(s.stem) != 0) {
        t.reads = {slot};
    } else if (writes.count(s.stem) != 0) {
        t.writes = {slot};
    } else if (s.stem == "copyslot") {
        t.reads = {slot2};
        t.writes = {slot};
    } else if (s.stem == "cmpstr" || s.stem == "eqv") {  // (two strings compared, part 11.4)
        t.reads = {slot, slot2};
    } else if (s.stem == "cmpstrk" || s.stem == "hashstr") {  // (a string against a constant one; a string's hash)
        t.reads = {slot};
    } else if (s.stem == "cellv") {
        t.reads = {slot2};
    } else if (s.stem == "getpv") {
        t.reads = {slot};
        t.writes = {slot2};
    } else if (s.stem == "storew" || s.stem == "setplacev") {  // (setplacev: the value in slot2 copied into a frame's place, slot a Ref to it)
        t.reads = {slot2};
        t.writes = {slot};
    } else if (s.stem == "idxv" || s.stem == "idxvk" || s.stem == "iterv" || s.stem == "iterref") {
        t.reads = {slot};
        t.writes = {slot2};
    } else if (s.stem == "pusho") {
        t.reads = {slot, static_cast<int>(s.slot2 & 0xFFFFFF)};
        t.writes = {static_cast<int>((s.slot2 >> 24) & 0xFFFF)};
    } else if (s.stem == "hidxv") {  // (an item of a list of values held for the region, part 11)
        t.writes = {slot2};
    } else if (s.stem == "hgetpv") {
        t.writes = {slot2};
    } else if (s.stem == "fitst") {  // (a value's class checked; slot2 the class, never an object made here)
        t.reads = {slot};
    } else if (s.stem == "getg") {
        t.writes = {slot2};
    } else if (s.stem == "mkobj" || s.stem == "mkbox") {
        if (slot >= 0) t.reads = {slot};  // (a list's item copied, mkbox with none)
        t.writes = {slot2};
    } else if (s.stem == "setitem") {
        t.reads = {slot, slot2};
    } else if (s.stem == "hiref" || s.stem == "hplacei") {  // (a Ref to an item of a list held for the region)
        t.writes = {slot2};
    } else if (s.stem == "placei") {
        t.reads = {slot};
        t.writes = {slot2};
    } else if (startsWith(s.stem, "hvalp")) {  // (a field of the item the Ref in slot is of)
        t.reads = {slot};
    } else if (s.stem == "idxsm" || s.stem == "hidxsm") {
        if (s.stem == "idxsm") t.reads = {slot};
        t.writes = {static_cast<int>((static_cast<uint64_t>(s.slot2) >> 8) & 0xFFFFFF)};
    } else if (s.stem == "setsm" || s.stem == "hsetsm") {
        t.reads = {static_cast<int>(s.slot2 & 0xFFFFFF)};
        if (s.stem == "setsm") t.reads.push_back(slot);
    } else if (s.stem == "iref" || s.stem == "setplaceref") {
        t.reads = {s.stem == "iref" ? slot : slot2};
        t.writes = {s.stem == "iref" ? slot2 : slot};
    } else if (s.stem == "jninst" || s.stem == "jnseen" || s.stem == "jnval") {
        t.reads = {static_cast<int>(reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(s.ki))->f)};
    } else {
        t.known = false;
    }
    return t;
}

Step moved(const Reg& to, const Reg& from) {
    Step m;
    m.stem = to.cls == Float ? "movf" : "movi";
    m.named = {to, from};
    m.uses = {from};
    m.defs = {to};
    return m;
}

// One object a region makes, followed through it.
struct Making {
    Region& r;
    const int ins, step;  // where mkobj is
    const ObjectPlan* const plan;
    const int slot;       // the slot it is made into
    int parts = 0;        // the steps after it that write its fields (and set the constants they write)
    std::map<uint32_t, Reg> fields;  // each of its numbers kept as its payload alone, by its place: its register
    std::map<uint32_t, int> cells;   // each of its arguments kept as a value, by its place: its cell (RegionContext::kept)
    std::string why;
    std::vector<State> in;
    std::vector<bool> reached;
    // Each way from one instruction to another the object was followed along (not a way in, nor through a way
    // out of the region's own): from where (a step's jump, or -1 on past the last), to where, what held there.
    struct Way {
        int from, step, to;
        bool pastTest;
        State st;
    };
    std::vector<Way> ways;
    int splits = 0;  // the ways it was made on (8.5)
    struct Placed {
        int from, step, to;
        bool pastTest;
        int at;
        std::vector<int> slots;
    };
    std::vector<Placed> placed;
    std::set<int> starts;  // the instructions followed from holding nothing of it (follow's)
    int copies = 0;        // the instructions copied for it (split)
    // Where it is made in place for a step that needs it itself (pusho): the instruction and step, the slots it is in.
    std::map<std::pair<int, int>, std::vector<int>> madeAt;

    // Or a value of a value type made in a box (0.9.50277: mkbox, its fields written by boxi, boxf and boxb after it; a callee's
    // `return Ball(nx, ny, ..)` put in place, its mkdest made mkbox there, the caller reading `.x` of it, map_moved's lambda):
    // `valueCls` its class, its fields each a register (findParts), read by valpi, valpf and valpb; made where it leaves by
    // mkvalat. `plan` null.
    const void* valueCls = nullptr;
    std::map<uint32_t, char> widths;  // each field's kind, by its place: 'i' 8 bytes, 'f' a float, 'b' a byte
    int own = 0;                      // the next register of its own

    static bool isValueMaking(const Step& s) { return s.stem == "mkbox"; }
    Making(Region& region, int i, int k, int firstRegister, int& firstCell)
        : r(region), ins(i), step(k),
          plan(isValueMaking(region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)])
                   ? nullptr
                   : reinterpret_cast<const ObjectPlan*>(static_cast<intptr_t>(region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)].ki))),
          slot(static_cast<int>(region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)].slot2)) {
        own = firstRegister;
        if (plan == nullptr) {
            valueCls = reinterpret_cast<const void*>(static_cast<intptr_t>(region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)].ki));
            return;
        }
        for (const ObjectPlan::Argument& a : plan->arguments) {
            if (a.declared != nullptr) cells[a.offset] = firstCell++;
            else fields[a.offset] = Reg{own--, a.isFloat ? Float : Int};
        }
        for (const ObjectPlan::Constant& c : plan->constants)
            if (c.payload && c.number) fields[c.offset] = Reg{own--, c.isFloat ? Float : Int};
    }
    bool no(std::string reason) {
        if (why.empty()) why = std::move(reason);
        return false;
    }
    Instruction& at(int i) { return r.ins[static_cast<size_t>(i)]; }
    bool mine(int i, int k) const { return i == ins && k >= step && k <= step + parts; }

    // A field read into a slot that is no number in a register (getpv): the cell it is in, or the constant the
    // plan gives it; false where it is neither.
    bool valueOf(const Step& s, int& cell, const uint64_t*& constant) const {
        cell = -1;
        constant = nullptr;
        if (plan == nullptr) return false;
        const uint64_t seen = reinterpret_cast<const std::atomic<uint64_t>*>(static_cast<intptr_t>(s.ki))->load(std::memory_order_relaxed);
        if (s.stem != "getpv" || seen == 0 || static_cast<uint32_t>(seen >> 32) != plan->shape || (seen & 0x80) != 0 || (seen & 2) != 0) return false;
        const uint32_t at = static_cast<uint32_t>((seen >> 16) & 0xFFFF);
        if (const auto c = cells.find(at); c != cells.end()) {
            cell = c->second;
            return true;
        }
        for (const ObjectPlan::Constant& c : plan->constants)
            if (!c.payload && c.offset == at) {
                constant = c.words;
                return true;
            }
        return false;
    }
    // A value's field a valp step reads (its place in slot2's low half, its class ki): its register, of the kind the step reads.
    const Reg* valueFieldOf(const Step& s) const {
        if (plan != nullptr || reinterpret_cast<const void*>(static_cast<intptr_t>(s.ki)) != valueCls) return nullptr;
        const uint32_t at = static_cast<uint32_t>(static_cast<uint64_t>(s.slot2) & 0xFFFFFFFFu);
        const auto f = fields.find(at);
        const auto w = widths.find(at);
        if (f == fields.end() || w == widths.end()) return nullptr;
        const char want = s.stem == "valpf" ? 'f' : s.stem == "valps" ? 's' : s.stem == "valpi" ? 'i' : s.stem == "valpb" ? 'b' : 0;
        return want != 0 && want == w->second ? &f->second : nullptr;
    }
    static bool isValueRead(const std::string& stem) { return stem == "valpf" || stem == "valps" || stem == "valpi" || stem == "valpb" || stem == "valph" || stem == "valpw"; }
    const void* madeClass() const { return plan != nullptr ? plan->cls : valueCls; }
    // The field a step's cache word says (its place in an object of this plan's layout): its register, or none.
    const Reg* fieldOf(const Step& s) const {
        if (plan == nullptr) return nullptr;
        const uint64_t seen = reinterpret_cast<const std::atomic<uint64_t>*>(static_cast<intptr_t>(s.ki))->load(std::memory_order_relaxed);
        if (seen == 0 || static_cast<uint32_t>(seen >> 32) != plan->shape || (seen & 0x80) == 0) return nullptr;
        const auto f = fields.find(static_cast<uint32_t>((seen >> 16) & 0xFFFF));
        if (f == fields.end()) return nullptr;
                const bool any = s.stem == "getpv";  // (into a slot: whichever it is)
const bool isFloat = s.stem == "getpf" || s.stem == "setpf";
        return (any || (f->second.cls == Float) == isFloat) && (seen & 3) == static_cast<uint64_t>(f->second.cls == Float ? ValueKind::Float : ValueKind::Int) ? &f->second : nullptr;
    }
    // A step's part in which slots hold it; false where the object must be made for it.
    bool transfer(const Step& s, State& st, bool inStores) {
        const Touch t = touches(s);
        if (!t.known) {
            for (const auto& [slot_, h] : st)
                if (h == Is || h == May) return no("a step whose slots are not known: " + s.stem);
            return true;
        }
        Holds copied = Holds(0);
        for (const int from : t.reads) {
            const auto held = st.find(from);
            if (held == st.end()) continue;
            if (held->second == May) return no("a slot read that may hold it: " + s.stem);
            if (s.stem == "copyslot") copied = Is;
            else if (inStores) return no("a way out's step: " + s.stem);
            else if (isValueRead(s.stem)) {
                if (valueFieldOf(s) == nullptr) return no("a field not known: " + s.stem);
            } else if (s.stem == "getpi" || s.stem == "getpf" || s.stem == "setpi" || s.stem == "setpf" || s.stem == "getpv") {
                int cell = -1;
                const uint64_t* constant = nullptr;
                if (fieldOf(s) == nullptr && !valueOf(s, cell, constant)) return no("a field not known: " + s.stem);
            } else if (s.stem == "fitst") {
                // (Its class checked, of the very class the step says, where it is known: it fits, null it is not.)
                if (s.ret == 0 || s.ret != static_cast<int64_t>(reinterpret_cast<intptr_t>(madeClass()))) return no("its class checked against another");
            } else if (s.stem == "setitem") {
                // (Set into a list's item, 0.9.50381: written there from the registers.)
                if (plan != nullptr || from != static_cast<int>(s.slot2) || from == static_cast<int>(s.slot)) return no("a step on it: " + s.stem);
            } else if (s.stem == "setplacev") {
                // (A value given to a variable: written into its place from the registers, 0.9.50277.)
                if (plan == nullptr) {
                    // (Or kept in them, the variable's slot holding it as a copy does, 0.9.50381; where the region leaves, made in a box,
                    // as the VM keeps a variable's value in a frame with no places. See run.)
                    metPlace = true;
                    if (inVariable) copied = Is;
                    uint32_t end = 0;
                    for (const auto& [offset, kind] : widths) end = std::max(end, offset + (kind == 'b' ? 1u : kind == 's' ? 4u : 8u));
                    if (end > ObjPlace::kBytes) return no("a value too large for a place");
                } else {
                    return no("a step on it: " + s.stem);
                }
            } else if (s.stem != "clsflag" && s.stem != "notnull" && s.stem != "jninst" && s.stem != "jnseen")
                return no("a step on it: " + s.stem);
        }
        for (const int to : t.writes) {
            st.erase(to);
            if (copied == Is) st[to] = Is;
        }
        return true;
    }
    void meet(int to, const State& st, bool& changed) {
        const size_t k = static_cast<size_t>(to);
        if (!reached[k]) {
            reached[k] = true;
            in[k] = st;
            changed = true;
            return;
        }
        for (const auto& [slot_, h] : st) {
            const auto held = in[k].find(slot_);
            if (held == in[k].end()) {
                in[k][slot_] = May;
                changed = true;
            } else if (held->second != h && held->second != May) {
                held->second = May;
                changed = true;
            }
        }
        for (auto& [slot_, h] : in[k])
            if (h == Is && st.count(slot_) == 0) {
                h = May;
                changed = true;
            }
    }
    // Through a way out on to a way in of the region's own: what it writes back, then on.
    bool through(const Exit& e, State st, bool& changed) {
        for (const Step& s : e.stores)
            if (!transfer(s, st, true)) return false;
        meet(e.toEntry, st, changed);
        return true;
    }
    // Walks the instruction from what holds where it starts, each step given to `each` (with what holds before it).
    template <typename Each>
    bool walk(int i, Each each) {
        State st = in[static_cast<size_t>(i)];
        Instruction& x = at(i);
        for (int k = 0; k < static_cast<int>(x.steps.size()); k++) {
            if (!mine(i, k) && x.steps[static_cast<size_t>(k)].stem == "pusho") {
                const int value = static_cast<int>(x.steps[static_cast<size_t>(k)].slot2 & 0xFFFFFF);
                if (const auto held = st.find(value); held != st.end() && held->second == Is) {
                    std::vector<int> slots{value};
                    for (const auto& [slot_, h] : st)
                        if (h == Is && slot_ != value) slots.push_back(slot_);
                    for (const int made : slots) st.erase(made);
                    madeAt[{i, k}] = slots;
                }
            }
            if (!each(k, st)) return false;
            if (mine(i, k)) {
                if (k == step) {
                    // (Another made a time round before, in some other slot: not this one's registers any more.)
                    for (auto& [slot_, h] : st) h = May;
                    st[slot] = Is;
                }
                continue;
            }
            if (!transfer(x.steps[static_cast<size_t>(k)], st, false)) return false;
        }
        return each(-1, st);
    }
    // Which slots hold it, everywhere; false where it must be made.
    bool follow() {
        in.assign(r.ins.size(), State{});
        madeAt.clear();
        reached.assign(r.ins.size(), false);
        bool changed = false;
        std::string failed;
        // The VM's ways in, and where a call it makes, or one of the region's own, comes back: it holds nothing of this.
        std::vector<int> starts{0};
        for (const Entry& e : r.entries)
            if (e.way) starts.push_back(e.ins);
        for (const Instruction& x : r.ins) {
            if (x.call == nullptr) continue;
            if (x.resumeIns >= 0) starts.push_back(x.resumeIns);
            if (x.inlineIns >= 0) starts.push_back(x.inlineIns);
            for (const auto& more : x.more)
                if (more.second >= 0) starts.push_back(more.second);
        }
        for (const int e : starts) meet(e, State{}, changed);
        this->starts = std::set<int>(starts.begin(), starts.end());
        for (int round = 0; round < 64; round++) {
            changed = false;
            ways.clear();
            failed.clear();
            for (int i = 0; i < static_cast<int>(r.ins.size()); i++) {
                Instruction& x = at(i);
                if (!x.known || !reached[static_cast<size_t>(i)]) continue;
                const bool ok = walk(i, [&](int k, State& st) {
                    if (k >= 0) {
                        const Step& s = x.steps[static_cast<size_t>(k)];
                        for (const int e : {s.exit, s.jumpExit})
                            if (e >= 0 && x.exits[static_cast<size_t>(e)].toEntry >= 0 && !through(x.exits[static_cast<size_t>(e)], st, changed)) return false;
                        if (s.jumpTo >= 0) {
                            meet(s.jumpTo, st, changed);
                            ways.push_back(Way{i, k, s.jumpTo, s.pastTest, st});
                        }
                        return true;
                    }
                    if (x.fallExit >= 0) {
                        if (x.exits[static_cast<size_t>(x.fallExit)].toEntry >= 0) return through(x.exits[static_cast<size_t>(x.fallExit)], st, changed);
                    } else if (x.fallsThrough && i + 1 < static_cast<int>(r.ins.size())) {
                        meet(i + 1, st, changed);
                        ways.push_back(Way{i, -1, i + 1, false, st});
                    }
                    return true;
                });
                // (An instruction it cannot be followed through: the others still followed, for the ways split looks at, 0.9.50277:
                // a read where it may be, after the ways that meet there were followed, copied or made on by split.)
                if (!ok) {
                    if (failed.empty()) failed = why;
                    continue;
                }
            }
            if (!changed) {
                if (failed.empty()) return true;
                why = failed;
                return false;
            }
        }
        return no("which slots hold it does not settle");
    }
    // Which slots a way from instruction `i` on may read before writing (or the VM see, at a way out): in each
    // instruction's start, `all` where a step's slots are not known.
    // (`all`: every slot but those in `dead`, written before anything that may read any (0.9.50277: a call's way out on, the slot a
    // field read wrote first, xs's `b.moved(..).x`, the loop's next call reading everything).)
    struct Live {
        std::set<int> slots;
        bool all = false;
        std::set<int> dead;
        bool has(int s) const { return all ? dead.count(s) == 0 : slots.count(s) != 0; }
        void everything() {
            all = true;
            slots.clear();
            dead.clear();
        }
        void write(int s) {
            if (all) dead.insert(s);
            else slots.erase(s);
        }
        void read(int s) {
            if (all) dead.erase(s);
            else slots.insert(s);
        }
        void join(const Live& o) {
            if (!all && !o.all) {
                slots.insert(o.slots.begin(), o.slots.end());
            } else if (all && o.all) {
                std::set<int> both;
                for (const int s : dead)
                    if (o.dead.count(s) != 0) both.insert(s);
                dead = std::move(both);
            } else {
                const Live& every = all ? *this : o;
                const Live& some = all ? o : *this;
                std::set<int> d;
                for (const int s : every.dead)
                    if (some.slots.count(s) == 0) d.insert(s);
                dead = std::move(d);
                all = true;
                slots.clear();
            }
        }
        bool operator!=(const Live& o) const { return all != o.all || slots != o.slots || dead != o.dead; }
    };
    std::vector<Live> liveness() {
        std::vector<Live> at(r.ins.size());
        auto leaving = [](const Exit& e, Live& l) {
            // (Leaving in a body put in place: the caller's frame and the callee's, its top the callee's, the VM going on in the
            // callee; nothing above (0.9.50277: before, every slot, the body's own slots the VM never sees there among them).
            // WW_LIVE_LEAVES_ALL=1: every slot, as before.)
            const int64_t top = seenTop(e);
            if (top == INT64_MAX) {
                l.everything();
                return;
            }
            for (int64_t s = 0; s < top; s++) l.read(static_cast<int>(s));
        };
        // What a way out reads: what it goes on to read, less what its write-back writes (0.9.50277: a field read into the slot the
        // value was in, `b.moved(..).x`, written back there as a float, the value not seen by the VM there), plus what that reads.
        auto through = [&](const Exit& out, const std::vector<Live>& at) {
            Live l;
            if (out.toEntry >= 0) l = at[static_cast<size_t>(out.toEntry)];
            else leaving(out, l);
            for (auto st = out.stores.rbegin(); st != out.stores.rend(); ++st) {
                const Touch t = touches(*st);
                if (!t.known) {
                    l.everything();
                    continue;
                }
                for (const int w : t.writes) l.write(w);
                for (const int read : t.reads) l.read(read);
            }
            return l;
        };
        for (bool changed = true; changed;) {
            changed = false;
            for (int i = static_cast<int>(r.ins.size()) - 1; i >= 0; i--) {
                const Instruction& x = r.ins[static_cast<size_t>(i)];
                if (!x.known) continue;
                Live l;
                if (x.fallExit >= 0) {
                    l = through(x.exits[static_cast<size_t>(x.fallExit)], at);
                } else if (x.fallsThrough && i + 1 < static_cast<int>(r.ins.size())) {
                    l = at[static_cast<size_t>(i) + 1];
                }
                if (x.call != nullptr && !x.exits.empty()) leaving(x.exits[0], l);
                for (int k = static_cast<int>(x.steps.size()) - 1; k >= 0; k--) {
                    const Step& s = x.steps[static_cast<size_t>(k)];
                    if (s.jumpTo >= 0) l.join(at[static_cast<size_t>(s.jumpTo)]);
                    for (const int e : {s.exit, s.jumpExit})
                        if (e >= 0) l.join(through(x.exits[static_cast<size_t>(e)], at));
                    const Touch t = touches(s);
                    if (!t.known) {
                        l.everything();
                        continue;
                    }
                    for (const int w : t.writes) l.write(w);
                    for (const int rd : t.reads) l.read(rd);
                }
                Live& now = at[static_cast<size_t>(i)];
                if (now != l) {
                    now = std::move(l);
                    changed = true;
                }
            }
        }
        return at;
    }
    // Made on each way where it is in a slot that may be read on where the way meets one it is not in (8.5,
    // partial escape: made only on the paths where it is seen); false where there is none.
    bool split() {
        const std::vector<Live> live = liveness();
        struct Cut {
            int from, step, to;
            bool pastTest;
            std::vector<int> slots;
        };
        std::vector<Cut> cuts;
        for (const Way& w : ways) {
            const State& there = in[static_cast<size_t>(w.to)];
            bool needed = false;
            std::vector<int> slots;
            for (const auto& [slot_, h] : w.st) {
                if (h != Is) continue;
                slots.push_back(slot_);
                const auto met = there.find(slot_);
                needed = needed || (met != there.end() && met->second == May && live[static_cast<size_t>(w.to)].has(slot_));
            }
            if (!needed) continue;
            bool same = false;
            for (const Cut& c : cuts) same = same || (c.from == w.from && c.step == w.step);
            if (!same) cuts.push_back(Cut{w.from, w.step, w.to, w.pastTest, slots});
        }
        if (cuts.empty()) return false;
        // Where the way goes on to an instruction the VM comes in at too (0.9.50277: the one after a call whose body was put in
        // place, xs's `s += b.moved(..).x`, the VM's way back in there after the call it makes): that instruction copied for
        // this way alone, on to where the first goes, rather than the object made on the way. WW_ESCAPE_COPIES=0: not.
        static const bool copying = [] {
            const char* asked = std::getenv("WW_ESCAPE_COPIES");
            return asked == nullptr || std::string(asked) != "0";
        }();
        std::vector<Cut> rest;
        for (const Cut& c : cuts) {
            const Instruction& to = r.ins[static_cast<size_t>(c.to)];
            bool can = copying && starts.count(c.to) != 0 && c.to != ins && !c.pastTest && to.known && to.call == nullptr && to.inlineIns < 0 &&
                       to.more.empty() && copies < 8;
            for (const Step& s : to.steps) can = can && s.stem != "mkobj" && s.stem != "mkbox" && s.stem != "pusho";
            if (!can) {
                rest.push_back(c);
                continue;
            }
            Instruction copy = to;
            if (copy.fallsThrough && copy.fallExit < 0) {
                Step on;
                on.stem = "jump";
                on.jumpTo = c.to + 1;
                copy.steps.push_back(on);
                copy.fallsThrough = false;
            }
            const int at = static_cast<int>(r.ins.size());
            r.ins.push_back(std::move(copy));
            r.perRound.push_back(-1);
            copies++;
            Instruction& x = r.ins[static_cast<size_t>(c.from)];
            if (c.step >= 0) {
                x.steps[static_cast<size_t>(c.step)].jumpTo = at;
            } else {
                Step jump;
                jump.stem = "jump";
                jump.jumpTo = at;
                x.steps.push_back(jump);
                x.fallsThrough = false;
            }
        }
        if (rest.empty()) return true;
        cuts = std::move(rest);
        if (splits + static_cast<int>(cuts.size()) > 8) return false;
        for (const Cut& c : cuts) {
            Instruction made;
            made.at = r.ins[static_cast<size_t>(c.to)].at;
            made.known = true;
            made.steps = making(c.slots);
            Step on;
            on.stem = "jump";
            on.jumpTo = c.to;
            on.pastTest = c.pastTest;
            made.steps.push_back(on);
            made.fallsThrough = false;
            const int at = static_cast<int>(r.ins.size());
            r.ins.push_back(std::move(made));
            r.perRound.push_back(-1);
            placed.push_back(Placed{c.from, c.step, c.to, c.pastTest, at, c.slots});
            Instruction& x = r.ins[static_cast<size_t>(c.from)];
            if (c.step >= 0) {
                x.steps[static_cast<size_t>(c.step)].jumpTo = at;
                x.steps[static_cast<size_t>(c.step)].pastTest = false;
            } else {
                Step jump;
                jump.stem = "jump";
                jump.jumpTo = at;
                x.steps.push_back(jump);
                x.fallsThrough = false;
            }
        }
        splits += static_cast<int>(cuts.size());
        return true;
    }
    // What a way out that leaves must make: the slots that hold it as it starts, in `slots`, where the VM would
    // see it (or its own write-back reads it); none where not.
    // The slots the VM sees where the region leaves by `e`: those below its top; leaving in a body put in place, the caller's and
    // the callee's below the callee's top (0.9.50277: before, every slot; the body's own above its top, which the VM never reads
    // there, xs's Ball made a time round before in one, kept it from being kept). WW_LIVE_LEAVES_ALL=1: every slot there.
    static int64_t seenTop(const Exit& e) {
        static const bool everyAtLeaves = std::getenv("WW_LIVE_LEAVES_ALL") != nullptr;
        if (e.leaves == nullptr) return e.top;
        if (everyAtLeaves) return INT64_MAX;
        return static_cast<const CallInfo*>(e.leaves)->calleeAt + e.top;
    }
    bool leaves(const Exit& e, const State& before, std::vector<int>& slots) {
        slots.clear();
        State st = before;
        bool read = false;
        const int64_t top = seenTop(e);
        for (const Step& s : e.stores) {
            for (const int from : touches(s).reads) {
                const auto held = st.find(from);
                read = read || (held != st.end() && held->second == Is && s.stem == "copyslot" && s.slot < top);
            }
            if (!transfer(s, st, true)) return false;
        }
        bool seen = read;
        for (const auto& [slot_, h] : st) {
            if (slot_ >= top) continue;  // (past the stack's top: nothing there)
            if (h == May) return no("a slot the VM would see that may hold it, at " + std::to_string(e.at));
            seen = true;
        }
        if (!seen) return true;
        for (const auto& [slot_, h] : before)
            if (h == Is) slots.push_back(slot_);
        return true;
    }
    // The steps that make it into `slots` from its registers.
    std::vector<Step> making(const std::vector<int>& slots) {
        std::vector<Step> out;
        if (plan == nullptr) {  // (a value: in a box, made in any case, its fields from their registers)
            Step make;
            make.stem = "mkvalat";
            make.slot = slots[0];
            make.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(valueCls));
            out.push_back(make);
            for (const auto& [offset, reg] : fields) {
                Step w;
                const char kind = widths.at(offset);
                w.stem = kind == 'f' ? "boxf" : kind == 's' ? "boxs" : kind == 'b' ? "boxb" : "boxi";
                w.named = w.uses = {reg};
                w.slot = slots[0];
                w.ki = static_cast<int64_t>(offset);
                out.push_back(w);
            }
            for (size_t k = 1; k < slots.size(); k++) {
                Step c;
                c.stem = "copyslot";
                c.slot = slots[k];
                c.slot2 = slots[0];
                out.push_back(c);
            }
            return out;
        }
        Step make;
        make.stem = plan->ready.empty() ? "mkobjat" : "mkobjq";  // (made in the code where it can be: part 11)
        make.slot = slots[0];
        make.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(plan));
        out.push_back(make);
        for (const auto& [offset, reg] : fields) {
            Step w;
            w.stem = reg.cls == Float ? "boxf" : "boxi";
            w.named = w.uses = {reg};
            w.slot = slots[0];
            w.ki = static_cast<int64_t>(offset) - ObjectPlan::kBoxData;
            out.push_back(w);
        }
        for (const auto& [offset, cell] : cells) {
            Step w;
            w.stem = "boxc";
            w.slot = slots[0];
            w.slot2 = cell;
            w.ki = static_cast<int64_t>(offset) - ObjectPlan::kBoxData;
            out.push_back(w);
        }
        for (size_t k = 1; k < slots.size(); k++) {
            Step c;
            c.stem = "copyslot";
            c.slot = slots[k];
            c.slot2 = slots[0];
            out.push_back(c);
        }
        return out;
    }
    // The steps after mkobj that write its fields: each its argument's, in order (and a constant set before it).
    bool findParts() {
        const Instruction& x = at(ins);
        if (plan == nullptr) {
            // (A value's: each boxi, boxf or boxb of its slot right after it, constants set between.)
            int k = step + 1;
            for (; k < static_cast<int>(x.steps.size()); k++) {
                const Step& s = x.steps[static_cast<size_t>(k)];
                if (s.stem == "setik" || s.stem == "setfk") continue;
                if ((s.stem != "boxi" && s.stem != "boxf" && s.stem != "boxb" && s.stem != "boxs") || s.slot != slot || s.uses.size() != 1 || s.ki < 0 || s.ki > INT32_MAX) break;
                const uint32_t at_ = static_cast<uint32_t>(s.ki);
                if (fields.count(at_) != 0) return no("a field written twice");
                const char kind = s.stem == "boxf" ? 'f' : s.stem == "boxs" ? 's' : s.stem == "boxb" ? 'b' : 'i';
                fields[at_] = Reg{own--, kind == 'f' || kind == 's' ? Float : Int};
                widths[at_] = kind;
            }
            // (Constants set after its last field are not its own.)
            while (k - 1 > step && (x.steps[static_cast<size_t>(k) - 1].stem == "setik" || x.steps[static_cast<size_t>(k) - 1].stem == "setfk")) k--;
            parts = k - step - 1;
            return true;
        }
        std::vector<const ObjectPlan::Argument*> order;
        for (const ObjectPlan::Argument& a : plan->arguments)
            if (a.declared == nullptr) order.push_back(&a);
        for (const ObjectPlan::Argument& a : plan->arguments)
            if (a.declared != nullptr) order.push_back(&a);
        size_t given = 0;
        int k = step + 1;
        while (given < order.size()) {
            if (k >= static_cast<int>(x.steps.size())) return no("its fields not written after it");
            const Step& s = x.steps[static_cast<size_t>(k)];
            if (s.stem == "setik" || s.stem == "setfk") {
                k++;
                continue;
            }
            const ObjectPlan::Argument& a = *order[given];
            if (a.declared != nullptr) {
                if (s.stem != "boxc" || s.slot != slot || s.slot2 != a.cell || s.ki != static_cast<int64_t>(a.offset) - ObjectPlan::kBoxData)
                    return no("its fields not written after it");
                given++;
                k++;
                continue;
            }
            if (s.stem != (a.isFloat ? "boxf" : "boxi") || s.slot != slot || s.ki != static_cast<int64_t>(a.offset) - ObjectPlan::kBoxData || s.uses.size() != 1)
                return no("its fields not written after it");
            given++;
            k++;
        }
        parts = k - step - 1;
        return true;
    }
    // The region rewritten, the object its registers.
    bool rewrite() {
        // Every way out first (that none has to be refused once steps are changed).
        struct Cloned {
            int ins, exit;
            std::vector<int> slots;
            int at;
        };
        std::vector<Cloned> clones;
        std::vector<std::pair<int, Exit>> added;
        std::vector<int> exitsNow(r.ins.size());
        for (size_t i = 0; i < r.ins.size(); i++) exitsNow[i] = static_cast<int>(r.ins[i].exits.size());
        auto cloneOf = [&](int i, int e, const std::vector<int>& slots) {
            for (const Cloned& c : clones)
                if (c.ins == i && c.exit == e && c.slots == slots) return c.at;
            Exit copy = at(i).exits[static_cast<size_t>(e)];
            std::vector<Step> first = making(slots);
            copy.stores.insert(copy.stores.begin(), first.begin(), first.end());
            added.emplace_back(i, std::move(copy));
            clones.push_back(Cloned{i, e, slots, exitsNow[static_cast<size_t>(i)]++});
            return clones.back().at;
        };
        struct Rewritten {
            std::vector<Step> steps;
            int fallExit = -1;
        };
        std::map<int, Rewritten> now;
        for (int i = 0; i < static_cast<int>(r.ins.size()); i++) {
            Instruction& x = at(i);
            if (!x.known || !reached[static_cast<size_t>(i)]) continue;
            Rewritten& to = now[i];
            to.fallExit = x.fallExit;
            const bool ok = walk(i, [&](int k, State& st) {
                std::vector<int> slots;
                if (k < 0) {
                    if (x.fallExit >= 0 && x.exits[static_cast<size_t>(x.fallExit)].toEntry < 0) {
                        if (!leaves(x.exits[static_cast<size_t>(x.fallExit)], st, slots)) return false;
                        if (!slots.empty()) to.fallExit = cloneOf(i, x.fallExit, slots);
                    }
                    // (A call the region makes itself: what its way out writes back, the callee reads.)
                    if (x.call != nullptr && !x.exits.empty()) {
                        if (!leaves(x.exits[0], st, slots)) return false;
                        if (!slots.empty()) return no("a call it is given to, at " + std::to_string(x.at));
                    }
                    return true;
                }
                Step s = x.steps[static_cast<size_t>(k)];
                for (int* const e : {&s.exit, &s.jumpExit}) {
                    if (*e < 0 || x.exits[static_cast<size_t>(*e)].toEntry >= 0) continue;
                    if (!leaves(x.exits[static_cast<size_t>(*e)], st, slots)) return false;
                    if (!slots.empty()) *e = cloneOf(i, *e, slots);
                }
                return change(i, k, s, st, to.steps);
            });
            if (!ok) return false;
        }
        // (Nothing refused: done.)
        for (auto& [i, e] : added) at(i).exits.push_back(std::move(e));
        for (auto& [i, w] : now) {
            at(i).steps = std::move(w.steps);
            at(i).fallExit = w.fallExit;
        }
        return true;
    }
    // Whether the register holds what a float32 was read as in the same instruction, before step k: no rounding left to do.
    bool float32Read(int i, int k, const Reg& of) const {
        const Instruction& x = r.ins[static_cast<size_t>(i)];
        for (int j = k - 1; j >= 0; j--) {
            const Step& s = x.steps[static_cast<size_t>(j)];
            for (const Reg& d : s.defs)
                if (d == of) return s.stem == "valps" || s.stem == "inlps" || s.stem == "idxps" || s.stem == "hidxps";
        }
        return false;
    }
    // A step as it is with the object in registers, put after `out`.
    bool change(int i, int k, Step& s, const State& st, std::vector<Step>& out) {
        if (const auto made = madeAt.find({i, k}); made != madeAt.end()) {
            const std::vector<Step> making_ = making(made->second);
            out.insert(out.end(), making_.begin(), making_.end());
        }
        if (mine(i, k)) {
            if (k == step && plan == nullptr) {
                if (s.slot < 0) return true;  // (a list's item copied: no class called)
                // (mkbox's own check, that what is called is the class; the box not made.)
                Step check;
                check.stem = "objcls";
                check.slot = s.slot;
                check.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(valueCls));
                check.exit = s.exit;
                out.push_back(check);
                return true;
            }
            if (plan == nullptr) {
                if (s.stem == "boxi" || s.stem == "boxf" || s.stem == "boxb") out.push_back(moved(fields.at(static_cast<uint32_t>(s.ki)), s.uses[0]));
                else if (s.stem == "boxs" && float32Read(i, k, s.uses[0])) out.push_back(moved(fields.at(static_cast<uint32_t>(s.ki)), s.uses[0]));
                else if (s.stem == "boxs") {  // (as the float32 field would keep it: 0.9.50381)
                    Step round = moved(fields.at(static_cast<uint32_t>(s.ki)), s.uses[0]);
                    round.stem = "tof32";
                    out.push_back(round);
                } else out.push_back(s);
                return true;
            }
            if (k == step) {
                Step check;
                check.stem = "objcls";
                check.slot = s.slot;
                check.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(plan->cls));
                check.exit = s.exit;
                out.push_back(check);
                for (const ObjectPlan::Constant& c : plan->constants) {
                    if (!c.payload || !c.number) continue;
                    Step set;
                    set.stem = c.isFloat ? "setfk" : "setik";
                    if (c.isFloat) std::memcpy(&set.kf, c.words, 8);
                    else std::memcpy(&set.ki, c.words, 8);
                    set.named = set.defs = {fields.at(c.offset)};
                    out.push_back(set);
                }
                return true;
            }
            if (s.stem == "boxi" || s.stem == "boxf")
                out.push_back(moved(fields.at(static_cast<uint32_t>(s.ki + ObjectPlan::kBoxData)), s.uses[0]));
            else if (s.stem == "boxc") {
                Step keep;
                keep.stem = "cellc";
                keep.slot = cells.at(static_cast<uint32_t>(s.ki + ObjectPlan::kBoxData));
                keep.slot2 = s.slot2;
                out.push_back(keep);
            }
            else
                out.push_back(s);
            return true;
        }
        const Touch t = touches(s);
        if (s.stem == "setitem" && plan == nullptr && st.count(static_cast<int>(s.slot2)) != 0 && st.at(static_cast<int>(s.slot2)) == Is) {
            for (const auto& [offset, reg] : fields) {
                Step w;
                const char kind = widths.at(offset);
                w.stem = kind == 'f' ? "itmsf" : kind == 's' ? "itmss" : kind == 'b' ? "itmsb" : "itmsi";
                w.named = w.uses = {reg, s.uses[0]};
                w.slot = s.slot;
                w.slot2 = static_cast<int64_t>(offset);
                w.ki = s.ki;
                w.exit = s.exit;  // (only the first can leave: the others ask the same)
                out.push_back(w);
            }
            return true;
        }
        const bool onIt = t.known && t.reads.size() == 1 && st.count(t.reads[0]) != 0 && st.at(t.reads[0]) == Is;
        if (!onIt) {
            out.push_back(s);
            return true;
        }
        if (isValueRead(s.stem)) {
            const Reg* const f = valueFieldOf(s);
            if (f == nullptr || s.defs.size() != 1) return no("a field not known");
            out.push_back(moved(s.defs[0], *f));
        } else if (s.stem == "setplacev" && inVariable) {
            return true;
        } else if (s.stem == "setplacev") {
            // (The variable's place given the class, its fields from their registers (dsti, dstf, dstb on its Ref), slot `slot` a
            // Ref to it, as setplacev's copy would leave it; a frame with no places the VM's, the value made on that way out.)
            Step place;
            place.stem = "plcmk";
            place.slot = s.slot;
            place.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(valueCls));
            place.ret = s.ret;
            place.exit = s.exit;
            out.push_back(place);
            for (const auto& [offset, reg] : fields) {
                Step w;
                const char kind = widths.at(offset);
                w.stem = kind == 'f' ? "dstf" : kind == 's' ? "dsts" : kind == 'b' ? "dstb" : "dsti";
                w.named = w.uses = {reg};
                w.slot = s.slot;
                w.ki = static_cast<int64_t>(offset);
                out.push_back(w);
            }
        } else if (s.stem == "getpi" || s.stem == "getpf") {
            const Reg* const f = fieldOf(s);
            if (f == nullptr || s.defs.size() != 1) return no("a field not known");
            out.push_back(moved(s.defs[0], *f));
        } else if (s.stem == "setpi" || s.stem == "setpf") {
            const Reg* const f = fieldOf(s);
            if (f == nullptr || s.uses.size() != 1) return no("a field not known");
            out.push_back(moved(*f, s.uses[0]));
        } else if (s.stem == "getpv") {
            const Reg* const f = fieldOf(s);
            int cell = -1;
            const uint64_t* constant = nullptr;
            if (f == nullptr) {
                if (!valueOf(s, cell, constant)) return no("a field not known");
                Step read;
                read.stem = cell >= 0 ? "vcell" : "slotk";
                read.slot = s.slot2;
                if (cell >= 0) read.slot2 = cell;
                else read.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(constant));
                out.push_back(read);
                return true;
            }
            Step store;
            store.stem = f->cls == Float ? "storef" : "storei";
            store.named = store.uses = {*f};
            store.slot = s.slot2;
            out.push_back(store);
        } else if (plan == nullptr && (s.stem == "clsflag" || s.stem == "jnseen")) {
            return no("a step on it: " + s.stem);
        } else if (s.stem == "clsflag") {
            Step known = s;
            known.stem = "clsis";
            known.slot = known.slot2 = 0;
            known.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(plan->cls));
            out.push_back(known);
        } else if (s.stem == "jnseen") {
            // (Its class asked: known. Another's, on to where that goes.)
            if (reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(s.ki))->cls != plan->cls) {
                s.stem = "jump";
                s.ki = s.slot2 = 0;
                out.push_back(s);
            }
        } else if (s.stem == "fitst") {
            // (A result or a variable of its class checked, 2026-12-03, colors_classes' `return Rgba(...)`: made first
            // for the check, it was made by C++, not where it leaves, 8% slower. Nothing to check.)
            if (s.ret != static_cast<int64_t>(reinterpret_cast<intptr_t>(madeClass()))) return no("its class checked against another");
        } else if (s.stem != "notnull" && s.stem != "jninst" && s.stem != "copyslot") {
            return no("a step on it: " + s.stem);
        }
        return true;
    }
    // (Where it meets a way it is not on, it is made on its own way first, and followed again: at most a few times.
    // Given up, the region as it was: made on a way, it would be made twice.)
    // A making put on a way where the object is no longer unmade (made on a way before it since: it would be made
    // again from its registers, as they were, over the one made; 2026-12-01, tools/fuzz/fuzz.ww --objects, seed
    // 9005480, an inner loop's way back made it each time round): taken out, the way as it was. True where one was.
    bool unplaceStale() {
        bool any = false;
        for (auto p = placed.begin(); p != placed.end();) {
            const State& there = in[static_cast<size_t>(p->at)];
            bool held = reached[static_cast<size_t>(p->at)];
            for (const int slot_ : p->slots) {
                const auto h = there.find(slot_);
                held = held && h != there.end() && h->second == Is;
            }
            if (held) {
                ++p;
                continue;
            }
            Instruction& x = r.ins[static_cast<size_t>(p->from)];
            if (p->step >= 0) {
                x.steps[static_cast<size_t>(p->step)].jumpTo = p->to;
                x.steps[static_cast<size_t>(p->step)].pastTest = p->pastTest;
            } else {
                for (auto s = x.steps.end(); s != x.steps.begin();) {
                    --s;
                    if (s->stem == "jump" && s->jumpTo == p->at) {
                        x.steps.erase(s);
                        break;
                    }
                }
                x.fallsThrough = true;
            }
            r.ins[static_cast<size_t>(p->at)].known = false;
            r.ins[static_cast<size_t>(p->at)].steps.clear();
            p = placed.erase(p);
            any = true;
        }
        return any;
    }
    // (0.9.50381) A value given to a variable kept in its registers there too, `val d = a - b`, where it need not be made on any
    // way: tried first; else written into the variable's place, as before. WW_VALUES_IN_PLACES=1: always so.
    bool inVariable = false, metPlace = false;
    bool run() {
        if (!findParts()) return false;
        static const bool places = std::getenv("WW_VALUES_IN_PLACES") != nullptr;
        if (plan == nullptr && !places) {
            inVariable = true;
            if (tryOnce()) return true;
            if (!metPlace) return false;
            inVariable = false;
            why.clear();
            madeAt.clear();
        }
        return tryOnce();
    }
    bool tryOnce() {
        const std::vector<Instruction> before = r.ins;
        const std::vector<double> perRound = r.perRound;
        for (int round = 0; round < 8; round++) {
            if (follow()) {
                if (unplaceStale()) continue;
                if (rewrite()) return true;
            }
            if (!split() || (inVariable && metPlace && !placed.empty())) break;
            why.clear();
        }
        r.ins = before;
        r.perRound = perRound;
        splits = 0;
        copies = 0;
        placed.clear();
        return no("made on too many ways");
    }
};

}  // namespace

bool slotsOf(const Step& s, std::vector<int>& reads, std::vector<int>& writes) {
    Touch t = touches(s);
    reads = std::move(t.reads);
    writes = std::move(t.writes);
    return t.known;
}

void leaveNowAndThen(Region& r) {
    static const int every = [] {
        const char* asked = std::getenv("WW_NATIVE_LEAVE");
        const int n = asked != nullptr ? std::atoi(asked) : 0;
        return n == 1 ? 7 : n;  // (1: the runner's setting)
    }();
    if (every <= 0) return;
    // (Not where the tiers are compared as they run: the first tier, which has none, leaves elsewhere.)
    if (mode() == Mode::Compare) return;
    for (Instruction& x : r.ins) {
        if (!x.known) continue;
        std::vector<Step> steps;
        std::map<int, int> forced;  // each way out's copy that is no miss
        for (const Step& s : x.steps) {
            if (s.exit >= 0 && x.exits[static_cast<size_t>(s.exit)].toEntry < 0) {
                auto at = forced.find(s.exit);
                if (at == forced.end()) {
                    Exit copy = x.exits[static_cast<size_t>(s.exit)];
                    copy.miss = copy.classMiss = false;
                    x.exits.push_back(std::move(copy));
                    at = forced.emplace(s.exit, static_cast<int>(x.exits.size()) - 1).first;
                }
                Step leave;
                leave.stem = "leavenow";
                leave.ki = every;
                leave.exit = at->second;
                steps.push_back(leave);
            }
            steps.push_back(s);
        }
        x.steps = std::move(steps);
    }
}

// Ways back in that no way out of the region takes any more (0.9.50277: where a call's body was put in place as the caller's
// own code, the way back in after it, which only the call's way out took): dropped, as nothing comes in there, so that what
// the region keeps in registers there (an object the body made) is not asked of them (ssa.cpp: a register read at a way in
// before it is loaded).
void dropUnused(Region& r) {
    std::set<int> taken;
    for (const Instruction& x : r.ins) {
        auto take = [&](int e) {
            if (e >= 0 && static_cast<size_t>(e) < x.exits.size() && x.exits[static_cast<size_t>(e)].toEntry >= 0) taken.insert(x.exits[static_cast<size_t>(e)].toEntry);
        };
        for (const Step& s : x.steps) {
            take(s.exit);
            take(s.jumpExit);
        }
        take(x.fallExit);
        // (And where a call the region makes itself comes back, and each body's way in: taken by the call, not a way out.)
        if (x.call != nullptr && x.resumeIns >= 0) taken.insert(x.resumeIns);
        if (x.inlineIns >= 0) taken.insert(x.inlineIns);
        for (const auto& more : x.more)
            if (more.second >= 0) taken.insert(more.second);
    }
    r.entries.erase(std::remove_if(r.entries.begin() + 1, r.entries.end(), [&](const Entry& en) { return !en.way && taken.count(en.ins) == 0; }),
                    r.entries.end());
}

int keepInRegisters(Region& r) {
    static const bool traced = std::getenv("WW_TRACE_OBJECTS") != nullptr;
    static const bool on = [] {
        const char* asked = std::getenv("WW_ESCAPE");
        return asked == nullptr || std::string(asked) != "0";
    }();
    if (!on) return 0;
    if (!r.entries.empty()) dropUnused(r);
    int kept = 0;
    int own = -5000000;  // (below the first tier's own registers, above those of the first body put in place)
    int cell = kRegionKeptMaking;
    for (int i = 0; i < static_cast<int>(r.ins.size()); i++) {
        for (int k = 0; k < static_cast<int>(r.ins[static_cast<size_t>(i)].steps.size()); k++) {
            static const bool valuesToo = [] {  // (WW_ESCAPE_VALUES=0: values made in a box kept as they were, 0.9.50277)
                const char* asked = std::getenv("WW_ESCAPE_VALUES");
                return asked == nullptr || std::string(asked) != "0";
            }();
            const std::string& stem = r.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)].stem;
            if (!r.ins[static_cast<size_t>(i)].known || (stem != "mkobj" && !(valuesToo && stem == "mkbox"))) continue;
            // (The instruction's other steps after a step that always goes elsewhere: none here.)
            int next = cell;
            Making m(r, i, k, own, next);
            own -= 64;
            bool inlined = false;  // (0.9.50277: a value of a value type copied into it, boxiv: made)
            if (m.plan != nullptr)
                for (const ObjectPlan::Argument& a : m.plan->arguments) inlined = inlined || a.inlined != nullptr;
            const bool done = inlined ? m.no("a value kept inside it") : next <= kRegionKept ? m.run() : m.no("more values kept than a region may");
            if (done) cell = next;
            if (traced) std::fprintf(stderr, "object %s at %s %u%s%s\n", done ? "in registers" : "made", r.name.c_str(), r.ins[static_cast<size_t>(i)].at, done ? (m.splits > 0 ? ", made on ways where it meets others" : "") : ": ", m.why.c_str());
            if (done) kept++;
        }
    }
    return kept;
}

}  // namespace ww::native::ssa
