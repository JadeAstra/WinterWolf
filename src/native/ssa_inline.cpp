// A callee's body put in place at a call (emitter plan part 7, step 7.2; ssa.h's putInPlace).
//
// A region reaches the SSA tier as a plain description (ssa::Region); so does a function's whole
// region, the one part 6's calls enter. Put in place, the callee's description is joined to its
// caller's at the call, before the graph is made:
//   - its frame where part 6's call puts the callee's, past the caller's context: each slot it names
//     `calleeAt` on, the receiver and the arguments put there by the call's check (step inl);
//   - its own registers (below slot 0: an instruction's scratch, values it renamed) numbers of their
//     own, the flag's register the caller's;
//   - its return the caller's way in after the call, its result written to slots S and A first;
//   - every other way out, and every way in that leaves at once, leaving as part 6's callee that
//     leaves does: what it writes back written, its frame kept for the VM (NativeLeft, step nleft),
//     the caller leaving at its call; so that the VM goes on in the callee with its frame as its call
//     would have pushed it, a stack trace and all.
// The graph, the registers and the code are then the caller's, made as any region's.
//
// Only steps whose slots are known to be the frame's (or that name none) are taken: a step that
// names a list looked at, a field held, the context's words or a call of its own keeps the body out.
#include "ssa.h"

#include "../value.h"
#include "native.h"

#include <algorithm>
#include <set>
#include <string_view>
#include <string>
#include <utility>

namespace ww::native::ssa {

namespace {

// Steps that name no slot (their `slot` and `slot2` unused; a `ki` that is a constant).
const std::set<std::string, std::less<>>& noSlots() {
    static const std::set<std::string, std::less<>> stems = {
        "deci",   "movi",   "addwi",  "inci",   "divi",   "modi",   "andi",   "ori",    "xori",   "waddi",  "wsubi",  "wmuli",  "shli",
        "shri",   "ushri",  "negi",   "mini",   "maxi",   "chkdivi", "chkshift", "chkbyte", "absi", "jfalse", "jtrue",  "notflag", "noflag",
        "jump",   "movf",   "sqrtf",  "setfk",  "cvtif",  "cvtfi",  "roundi", "setik",  "addwik", "muli",   "mulik",  "divik",  "modik",
        "wmulik", "addi",   "subi",   "addik",  "addikr", "subik",  "subikr", "mulikr", "andik",  "orik",   "xorik",  "waddik", "wsubik",
        "shlik",  "shrik",  "ushrik", "ushr32", "jgeii",  "jneii",  "jnltii", "jnleii", "jngtii", "jngeii", "jneqii", "jeqii",  "jnltik",
        "jnleik", "jngtik", "jngeik", "jneqik", "jeqik",  "ltii",   "leii",   "gtii",   "geii",   "eqii",   "ltik",   "leik",   "gtik",
        "geik",   "eqik",   "addf",   "subf",   "mulf",   "divf",   "addfk",  "subfk",  "mulfk",  "divfk",  "addfkr", "subfkr", "mulfkr",
        "divfkr", "modf", "modfk", "modfkr", "mathf", "mathff", "negf",   "absf",   "minf",   "maxf",   "floori", "ceili",  "ltff",   "leff",   "gtff",   "geff",   "eqff",   "ltfk",
        "lefk",   "gtfk",   "gefk",   "eqfk",   "jnltff", "jnleff", "jngtff", "jngeff", "jneqff", "jnltfk", "jnlefk", "jngtfk", "jngefk",
        "jneqfk", "jgtfk",  "jlefk", "jltff", "jleff", "jgtff", "jgeff", "jeqff", "jltfk", "jgefk", "jeqfk",
        "vand", "vandn", "vor", "vnot", "vfirsts", "vlasts", "v4low", "v4high", "v4of", "m4bits", "m2bits", "v4add", "v4sub", "v4mul", "v4div", "v4min", "v4max", "v4neg", "v4abs", "v4sqrt", "v4lt", "v4le", "v4eq", "v4all", "v4lane", "v4sum", "v2add", "v2sub", "v2mul", "v2div", "v2min", "v2max", "v2neg", "v2abs", "v2sqrt", "v2lt", "v2le", "v2eq", "v2all", "v2lane", "v2sum"};
    return stems;
}
// Steps whose `slot` (and `slot2`, where it has one) is a slot of the frame. getpi and getpf read a
// field of the object in their slot through the address of its cache word (`ki`), the callee's own. getpv copies
// one of any kind into its slot2, a slot of the frame too. setpi, setpf, setpv and setpb write a field the same way
// (setpv and setpb the value in their slot2); idxw, idxwk, idxf, idxfk, setwi and setf read or write an item of the
// list in their slot (2026-12-04, toww's `gpr[r]` in Regs.read32, `pending = v` in Flags.note); setpc writes a field of a
// class's type, by the layout its object had, the value in its slot2 (toww's `lazyType = type` in EFlags.setArith): each
// only reads the frame.
const std::set<std::string, std::less<>>& frameSlots() {
    static const std::set<std::string, std::less<>> stems = [] {
        std::set<std::string, std::less<>> s = {"isnull", "loadflag", "loadi",  "storei", "storeby", "storeb", "nullslot", "poisonslot",
                                                "copyslot", "chki",  "chklist", "fitot", "loadf",  "storef", "setnull", "notnull", "chkf",
                                                "chkint", "chkbyk", "getpi",  "getpf",  "settrue", "setfalse", "getpv",
                                                "setpi",  "setpf",  "setpv",  "setpb",  "idxw",    "idxwk",    "idxf",
                                                "idxfk",  "setwi",  "setf",   "setpc",  "isplace"};
        // (WW_SSA_VALP_OFF=1: the valp steps not known, as before 2026-12-08.)
        if (std::getenv("WW_SSA_VALP_OFF") == nullptr) s.insert({"valpb", "valpi", "valph", "valpw", "valpf", "valps", "valpq", "valpm", "valpn"});
        s.insert({"idxv4", "idxv2", "setv4", "setv2"});
        s.insert("getpath");  // (0.10.00044: a number in a value kept inside an object, into its slot2, by its cache's address, as getpv)
        s.insert({"inlpi", "inlpb", "inlpf", "inlps", "inlsi", "inlsb", "inlsf", "inlss"});
        // (0.9.50371: a list's size, a class checked, a number of either kind and two values compared, each reading its slots alone; and
        // constants written. Drift's `fun held() : int => boosts.size`, too small for code of its own and never put in place, the VM's
        // call at every item of `ships.sortedByDescending { it.held() }`. WW_INLINE_READS=0: not known, as before.)
        if (const char* asked = std::getenv("WW_INLINE_READS"); asked == nullptr || std::string(asked) != "0")
            s.insert({"sizew", "objcls", "numf", "eitherf", "eqv", "eqbb", "numcmp", "isent", "mapgetv", "setobj", "setraw", "setch"});
        return s;
    }();
    return stems;
}
// (valpb, valpi, valph, valpw and valpf read a field of the value their slot holds, kept where it is (a Ref to a list's
// item, a box, a Small value), into a register: their slot2 the field's place in the value, not a slot, ki its class.
// 2026-12-08: a parallel stream's `map { it.x * 0.5 + it.dx }`, the lambda's body not put in place in __parallelMap for
// them, and the lambda only a body, the VM's call at every item.)

// Steps that make a value of a value type, or read the global its class is in, or check a result's class (0.9.50277: a callee's
// `return Ball(nx, ny, ..)`, map_moved's Ball.moved, put in place so that what it makes may be kept in registers, ssa_objects.cpp):
// getg writes its slot2 (its slot unused); mkdest and mkbox read the class in their slot and write the value to their slot2;
// dsti, dstf, dstb, boxi, boxf and boxb write a field of the value in their slot; fitst reads its slot and the class in its slot2.
// Put in place, mkdest is mkbox and dst* box*: the place a function is given for its result is the caller's, not the call's.
// WW_INLINE_VALUES=0: none of them taken, as before.
bool valueStep(std::string_view stem) {
    static const bool on = [] {
        const char* asked = std::getenv("WW_INLINE_VALUES");
        return asked == nullptr || std::string(asked) != "0";
    }();
    return on && (stem == "getg" || stem == "mkdest" || stem == "mkbox" || stem == "dsti" || stem == "dstf" || stem == "dstb" || stem == "boxi" ||
                  stem == "boxf" || stem == "boxb" || stem == "boxs" || stem == "dsts" || stem == "fitst" || stem == "boxq" || stem == "boxm" ||
                  stem == "boxn" || stem == "dstq" || stem == "dstm" || stem == "dstn");
}
// Those of them that write their slot2, a slot of the frame.
bool writesSlot2(std::string_view stem) { return stem == "getg" || stem == "mkdest" || stem == "mkbox"; }

// Of those, the ones that only read their slot.
bool readsSlotOnly(std::string_view stem) {
    return stem == "isnull" || stem == "loadflag" || stem == "loadi" || stem == "loadf" || stem == "chki" || stem == "chklist" || stem == "fitot" || stem == "chkf" ||
           stem == "chkint" || stem == "chkbyk" || stem == "getpi" || stem == "getpf" || stem == "notnull" || stem == "setpi" || stem == "setpf" ||
           stem == "setpv" || stem == "setpb" || stem == "idxw" || stem == "idxwk" || stem == "idxf" || stem == "idxfk" || stem == "setwi" ||
           stem == "setf" || stem == "setpc" || stem == "isplace" || stem == "valpb" || stem == "valpi" || stem == "valph" || stem == "valpw" ||
           stem == "valpf" || stem == "valps" || stem == "valpq" || stem == "valpm" || stem == "valpn" || stem == "idxv4" || stem == "idxv2" ||
           stem == "setv4" || stem == "setv2" || stem.substr(0, 4) == "inlp" || stem.substr(0, 4) == "inls" || stem == "sizew" || stem == "objcls" || stem == "numf" || stem == "eitherf" || stem == "eqv" || stem == "eqbb" || stem == "numcmp" || stem == "isent";
}
// Of those, the ones that read a second slot of the frame, slot2 (getpv writes its slot2).
bool readsSlot2(std::string_view stem) { return stem == "copyslot" || stem == "setpv" || stem == "setpb" || stem == "setpc" || stem == "eqv" || stem == "eqbb" || stem == "numcmp" || stem == "eitherf" || stem == "isent"; }

struct Renamer {
    int64_t calleeAt = 0;
    int ownFrom = 0;
    int bodyFlag = 0, callerFlag = 0;
    std::vector<int> params;  // where the caller has each of the callee's first slots in memory (-1: in the callee's frame)
    // And in a register: the same but where the body is put in place as the caller's code itself and the
    // caller has an argument only in memory (the body loading it there as it starts: -1).
    std::vector<int> regParams;
    std::string why;

    int64_t slot(int64_t s) const {
        if (s >= 0 && static_cast<size_t>(s) < params.size() && params[static_cast<size_t>(s)] >= 0) return params[static_cast<size_t>(s)];
        return s + calleeAt;
    }
    Reg reg(Reg g) const {
        if (g.slot == bodyFlag) {
            g.slot = callerFlag;
        } else if (g.slot >= 0) {
            const size_t k = static_cast<size_t>(g.slot);
            g.slot = k < regParams.size() && regParams[k] >= 0 ? regParams[k] : static_cast<int>(g.slot + calleeAt);
        } else {
            g.slot = ownFrom + g.slot;
        }
        return g;
    }
    void regs(Few<Reg>& v) const {
        for (Reg& g : v) g = reg(g);
    }
    // A step renamed; false where its stem is not one whose slots are known.
    bool step(Step& s) {
        const bool frame = frameSlots().count(s.stem) != 0;
        if (!frame && valueStep(s.stem)) {
            regs(s.named);
            regs(s.uses);
            regs(s.defs);
            if (s.stem != "getg") s.slot = slot(s.slot);
            if (writesSlot2(s.stem) || s.stem == "fitst") s.slot2 = slot(s.slot2);
            if (s.stem == "mkdest") {
                s.stem = "mkbox";
                s.ret = -1;
            } else if (s.stem.size() == 4 && s.stem.compare(0, 3, "dst") == 0 && s.stem != "dstv") {
                s.stem = "box" + s.stem.substr(3);
            }
            return true;
        }
        if (!frame && noSlots().count(s.stem) == 0) {
            why = "a step whose slots are not known: " + s.stem;
            return false;
        }
        regs(s.named);
        regs(s.uses);
        regs(s.defs);
        if (frame) {
            if (s.slot >= 0) s.slot = slot(s.slot);
            if ((readsSlot2(s.stem) || s.stem == "getpv" || s.stem == "getpath" || s.stem == "mapgetv") && s.slot2 >= 0) s.slot2 = slot(s.slot2);
            if (s.stem == "mapgetv") s.ki = slot(s.ki);  // (its key's slot)
        }
        return true;
    }
};

// Whether the body writes any of its first `n` slots (the receiver or function, and the arguments): a
// register of one written, or a step or a way out writing one.
bool writesParams(const Region& body, int n) {
    auto writes = [&](const Step& s) {
        for (const Reg& g : s.defs)
            if (g.slot >= 0 && g.slot < n) return true;
        if (s.stem == "getpv" || s.stem == "getpath" || s.stem == "mapgetv") return s.slot2 >= 0 && s.slot2 < n;  // (a field read into slot2: 2026-12-03, a getter's `op.code`)
        if (valueStep(s.stem)) return writesSlot2(s.stem) && s.slot2 >= 0 && s.slot2 < n;  // (a value's field written: the value's, no slot)
        return frameSlots().count(s.stem) != 0 && !readsSlotOnly(s.stem) && s.slot >= 0 && s.slot < n;
    };
    for (const Instruction& x : body.ins) {
        for (const Step& s : x.steps)
            if (writes(s)) return true;
        for (const Exit& e : x.exits)
            for (const Step& s : e.stores)
                if (s.slot >= 0 && s.slot < n && !e.returns) return true;
    }
    return false;
}

// Whether a check of a slot's kind (`check`) holds of whatever a write-back (`written`, its stem) puts there.
bool checkSettled(std::string_view check, std::string_view written) {
    if (written == "storei") return check == "chki" || check == "chkint";
    if (written == "storef") return check == "chkf";
    if (written == "storeby") return check == "chki" || check == "chkbyk";
    return false;
}
// A return's way out: not a miss, not on into a way in, the VM's quick RETURN's.
bool isReturn(const Exit& e) { return e.returns && !e.miss && e.toEntry < 0; }
// The step writing a return's result back (its top's slot) from a register: storei or storef; null for any other.
const Step* resultStore(const Exit& e) {
    for (const Step& st : e.stores)
        if (st.slot == e.top - 1 && (st.stem == "storei" || st.stem == "storef") && !st.uses.empty()) return &st;
    return nullptr;
}
// Whether a return's result is in its slot in memory already, nothing writing it back there (0.9.50277: a value made by mkdest, `return
// Ball(..)`): put in place as the caller's code, copied into the caller's slots S and A. WW_INLINE_VALUES=0: not taken.
bool resultInMemory(const Exit& e) {
    if (!valueStep("mkbox")) return false;
    for (const Step& st : e.stores)
        if (st.slot == e.top - 1 || (st.stem == "copyslot" && st.slot2 == e.top - 1)) return false;
    return e.top >= 1;
}

}  // namespace

// A region's description as text (WW_DUMP_DESCRIPTION, regions.cpp): each instruction's steps (their
// registers read and written, where they jump or leave) and ways out (what each writes back), and the ways in.
std::string describe(const Region& r) {
    auto reg = [](const Reg& g) { return std::to_string(g.slot) + (g.cls == Float ? "f" : "i"); };
    auto step = [&](const Step& s) {
        std::string t = s.stem;
        if (!s.uses.empty()) {
            t += " <";
            for (const Reg& g : s.uses) t += " " + reg(g);
        }
        if (!s.defs.empty()) {
            t += " >";
            for (const Reg& g : s.defs) t += " " + reg(g);
        }
        if (s.slot != 0 || s.slot2 != 0) t += " @" + std::to_string(s.slot) + (s.slot2 != 0 ? "," + std::to_string(s.slot2) : "");
        if (s.jumpTo >= 0) t += " ->i" + std::to_string(s.jumpTo);
        if (s.jumpExit >= 0) t += " ->e" + std::to_string(s.jumpExit);
        if (s.exit >= 0) t += " !e" + std::to_string(s.exit);
        return t;
    };
    std::string out = r.name + "\n";
    if (!r.prologue.empty() || !r.headOps.empty()) {
        out += "  prologue" + std::string(r.relookAtWays ? " (at every way in)" : "") + ":";
        for (const Step& s : r.prologue) out += " [" + step(s) + "]";
        if (!r.headOps.empty()) out += "; head:";
        for (const Step& s : r.headOps) out += " [" + step(s) + "]";
        out += "\n";
    }
    for (size_t i = 0; i < r.ins.size(); i++) {
        const Instruction& x = r.ins[i];
        if (!x.known) continue;
        out += "  i" + std::to_string(i) + " at " + std::to_string(x.at) + (x.fallsThrough ? "" : " (no fall)") + ":";
        for (const Step& s : x.steps) out += " [" + step(s) + "]";
        out += "\n";
        for (size_t e = 0; e < x.exits.size(); e++) {
            const Exit& ex = x.exits[e];
            out += "    e" + std::to_string(e) + " to " + std::to_string(ex.at) + " top " + std::to_string(ex.top) + (ex.miss ? " miss" : "") +
                   (ex.toEntry >= 0 ? " into i" + std::to_string(ex.toEntry) : "") + (ex.leaves != nullptr ? " leaves" : "") + ":";
            for (const Step& s : ex.stores) out += " [" + step(s) + "]";
            out += "\n";
        }
    }
    for (const Entry& en : r.entries) {
        out += "  way in i" + std::to_string(en.ins) + (en.way ? "" : " (own)") + ":";
        for (const Load& l : en.loads) out += " " + reg(l.reg) + (l.check.empty() ? "" : "(" + l.check + ")");
        out += "\n";
    }
    return out;
}

thread_local std::string flowRefused;
// Whether a body makes its result where its caller's call says (mkdest) and the call passes a place on for it (CallInfo::passesDest,
// destSlot): not put in place, as it would make a box there (0.9.50277: bounce_moved's `replaceAll { it.moved(..) }`, each Ball made in
// the list's item by the call, boxed and given back once moved's body was the lambda's, the lambda then never __parallelReplace's).
bool makesIntoGivenPlace(const Region& body, const native::CallInfo& c) {
    if (!c.passesDest && c.destSlot < 0) return false;
    for (const Instruction& x : body.ins)
        for (const Step& st : x.steps)
            if (st.stem == "mkdest") return true;
    return false;
}

bool canFlow(const Region& r, int callIns, const Region& body, const void* call) {
    auto no = [](std::string why) {
        flowRefused = std::move(why);
        return false;
    };
    if (callIns < 0 || static_cast<size_t>(callIns) >= r.ins.size() || r.ins[static_cast<size_t>(callIns)].exits.empty()) return no("no call there");
    const native::CallInfo& c = *static_cast<const native::CallInfo*>(call);
    if (writesParams(body, c.argc + 1) || !body.prologue.empty() || !body.headOps.empty() || body.relookAtWays || body.entries.empty()) return no("it writes its receiver or an argument, or looks at lists or fields once");
    if (makesIntoGivenPlace(body, c)) return no("it makes its value in the place the call is given");
    // (Every step one whose slots are known, and no call of its own: putInPlace then cannot fail.)
    auto known = [](const Step& st) { return frameSlots().count(st.stem) != 0 || noSlots().count(st.stem) != 0 || valueStep(st.stem); };
    for (const Instruction& x : body.ins) {
        if (x.call != nullptr || x.inlineIns >= 0) return no("a call of its own");
        for (const Step& st : x.steps)
            if (!known(st)) return no("a step whose slots are not known: " + st.stem);
        for (const Exit& e : x.exits)
            for (const Step& st : e.stores)
                if (!isReturn(e) && !known(st)) return no("a way out writing back what is not known: " + st.stem);
    }
    // Each return reached only by a jump to it, its result written back from a register.
    for (const Instruction& x : body.ins) {
        for (size_t e = 0; e < x.exits.size(); e++) {
            if (!isReturn(x.exits[e])) continue;
            if ((resultStore(x.exits[e]) == nullptr && !resultInMemory(x.exits[e])) || x.fallExit == static_cast<int>(e))
                return no("a return not written back from a register");
            for (const Step& st : x.steps)
                if (st.exit == static_cast<int>(e) || (st.jumpExit == static_cast<int>(e) && st.stem != "jump")) return no("a return reached other than by a jump");
        }
    }
    // The call's way out: no bool in the flag written back (the body has the flag), and no receiver or
    // argument it writes back that the body reads in memory (a copy made only there, a number only in a register).
    const Exit& out = r.ins[static_cast<size_t>(callIns)].exits[0];
    std::vector<int> params(static_cast<size_t>(c.argc) + 1, -1);
    params[0] = c.f;
    for (int k = 1; k <= c.argc; k++)
        if ((c.flags & (1 << (k - 1))) == 0) params[static_cast<size_t>(k)] = c.x[k - 1];
    // (A check of a kind the call's own write-back settles, `written` its stem, is no read: put in place as the
    // caller's code, it is left out, checkSettled.)
    auto bodyReadsInMemory = [&](int k, std::string_view written = {}) {
        for (const Instruction& x : body.ins)
            for (const Step& st : x.steps)
                if (frameSlots().count(st.stem) != 0 && (st.slot == k || (readsSlot2(st.stem) && st.slot2 == k)) && !checkSettled(st.stem, written)) return true;
        return false;
    };
    // And read in memory by a way out's stores (a copy of it, `copyslot`, a GET_LOCAL's push of it at a way out to the VM):
    // put in place as the caller's code, the constant is in a register alone until nleft writes it in the callee's frame,
    // which comes after the stores, so the copy took what the slot held before (2026-12-19: Drift's `o.hum?.fadeOut(0.05)`,
    // Voice.fadeOut leaving at `seconds.toFloat()` with seconds null). Not put in place so: the call's step (inl) writes it first.
    auto exitsReadInMemory = [&](int k) {
        for (const Instruction& x : body.ins)
            for (const Exit& e : x.exits)
                for (const Step& st : e.stores)
                    if ((st.stem == "storew" || readsSlot2(st.stem)) && st.slot2 == k) return true;
        return false;
    };
    // A constant argument: an int or a float, its register set where the body starts, its slot not read in memory.
    for (int k = 1; k <= c.argc; k++) {
        if ((c.flags & (1 << (k - 1))) == 0) continue;
        const Value& v = static_cast<const Value*>(c.constants)[c.x[k - 1]];
        if ((!v.isFloat() && !v.isInt()) || bodyReadsInMemory(k) || exitsReadInMemory(k))
            return no("a constant argument neither an int nor a float, or read in memory");
    }
    for (const Step& st : out.stores) {
        for (const Reg& g : st.uses)
            if (g.slot == r.flagSlot) return no("a bool in the flag across the call");
        for (size_t k = 0; k < params.size(); k++) {
            if (params[k] < 0 || st.slot != params[k]) continue;
            const bool fromRegister = (st.stem == "storei" || st.stem == "storef" || st.stem == "storeby") && !st.uses.empty();
            // (Or a copy of another slot, 0.9.50277: the receiver a GET_LOCAL pushed, `it.moved(..)`, a Ref the body reads in memory:
            // copied first where the body starts, putInPlace, as the way out would. WW_INLINE_VALUES=0: not.)
            if (st.stem == "copyslot" && valueStep("mkbox") && st.slot2 >= 0 && st.slot2 != st.slot) continue;
            if (!fromRegister || bodyReadsInMemory(static_cast<int>(k), st.stem)) return no("an argument the call writes back first, read in memory");
        }
    }
    return true;
}

bool putInPlace(Region& r, int callIns, int resumeIns, const Region& body, int64_t calleeAt, int s, int a, const void* call, int ownFrom, int& at, std::string& why,
                const Exit* flowFrom, Many<Step>* checks) {
    if (callIns < 0 || static_cast<size_t>(callIns) >= r.ins.size() || resumeIns < 0 || static_cast<size_t>(resumeIns) >= r.ins.size()) {
        why = "no call there";
        return false;
    }
    if (!body.prologue.empty() || !body.headOps.empty() || body.relookAtWays) {
        why = "the body looks at lists or fields once";
        return false;
    }
    if (body.entries.empty() || body.ins.empty()) {
        why = "no body";
        return false;
    }
    if (makesIntoGivenPlace(body, *static_cast<const native::CallInfo*>(call))) {
        why = "it makes its value in the place the call is given";
        return false;
    }
    Renamer rn;
    rn.calleeAt = calleeAt;
    rn.ownFrom = ownFrom;
    rn.bodyFlag = body.flagSlot;
    rn.callerFlag = r.flagSlot;
    // The receiver (or function) and each argument in a slot: read where the caller has it, where the body
    // writes none of them (put in the callee's frame only where it leaves); else all in its frame.
    native::CallInfo& c = *static_cast<native::CallInfo*>(const_cast<void*>(call));
    c.paramsInPlace = !writesParams(body, c.argc + 1);
    if (c.paramsInPlace) {
        rn.params.assign(static_cast<size_t>(c.argc) + 1, -1);
        rn.params[0] = c.f;
        for (int k = 1; k <= c.argc; k++)
            if ((c.flags & (1 << (k - 1))) == 0) rn.params[static_cast<size_t>(k)] = c.x[k - 1];
    }
    // (As the caller's code itself: each argument's slot as the call's own way out writes it back, whose kind
    // checks of it settle, and so left out: memory there holds the caller's only once a way out has written it.)
    std::vector<std::string> written(rn.params.size());
    if (flowFrom != nullptr)
        for (size_t k = 0; k < rn.params.size(); k++)
            for (const Step& st : flowFrom->stores)
                if (rn.params[k] >= 0 && st.slot == rn.params[k]) written[k] = st.stem;
    // An argument in a register: the caller's (one its way out writes back from a register: it has it in one at
    // the call); any other, as the caller's code itself, loaded from the caller's slot as the body starts.
    rn.regParams = rn.params;
    if (flowFrom != nullptr)
        for (size_t k = 0; k < rn.regParams.size(); k++)
            if (written[k] != "storei" && written[k] != "storef" && written[k] != "storeby") rn.regParams[k] = -1;
    const int offset = static_cast<int>(r.ins.size());
    Many<Instruction> added;
    added.reserve(body.ins.size());
    for (const Instruction& x0 : body.ins) {
        Instruction x = x0;
        if (x.call != nullptr || x.inlineIns >= 0) {
            why = "a call of its own";
            return false;
        }
        if (flowFrom != nullptr)
            std::erase_if(x.steps, [&](const Step& st) {
                return st.slot >= 0 && static_cast<size_t>(st.slot) < written.size() && !written[static_cast<size_t>(st.slot)].empty() &&
                       checkSettled(st.stem, written[static_cast<size_t>(st.slot)]);
            });
        for (Step& st : x.steps) {
            if (!rn.step(st)) {
                why = rn.why;
                return false;
            }
            if (st.jumpTo >= 0) st.jumpTo += offset;
        }
        // Put in place as the caller's code itself (canFlow): each jump to a return, its result into the
        // caller's registers for slots S and A and written back there; then what the caller's way in after the
        // call takes as entered (a kind the first tier guessed there: Load::within) checked and loaded, as that
        // way in would, the VM going on there where it is not (2026-11-29, fuzz --methods: a slot an int was held
        // in elsewhere, guessed an int, written back over the list it held); then on to the instruction after the
        // call, every other value of the caller's in its register (the call's own way out wrote each back first).
        int resumeLeave = -1;
        const Entry* resumed = nullptr;
        for (const Entry& en : r.entries)
            if (en.ins == resumeIns) resumed = &en;
        if (flowFrom != nullptr && resumed != nullptr) {
            Many<Step> steps;
            for (const Step& st : x.steps) {
                if (st.jumpExit < 0 || !isReturn(x0.exits[static_cast<size_t>(st.jumpExit)])) {
                    steps.push_back(st);
                    continue;
                }
                const Exit& returned = x0.exits[static_cast<size_t>(st.jumpExit)];
                const Step* stored = resultStore(returned);
                const bool inMemory = stored == nullptr;  // (resultInMemory: copied, no register)
                const Reg result = inMemory ? Reg{} : rn.reg(stored->uses[0]);
                std::vector<int> into{s};
                if (a != s) into.push_back(a);
                for (const int to : into) {
                    if (inMemory) {
                        Step copy;
                        copy.stem = "copyslot";
                        copy.slot = to;
                        copy.slot2 = rn.slot(returned.top - 1);
                        if (copy.slot != copy.slot2) steps.push_back(copy);
                        continue;
                    }
                    Step put = *stored;
                    put.named = {result};
                    put.uses = {result};
                    put.defs.clear();
                    put.slot = to;
                    steps.push_back(put);
                    Step move;
                    move.stem = result.cls == Float ? "movf" : "movi";
                    const Reg into{to, result.cls};
                    move.named = {into, result};
                    move.uses = {result};
                    move.defs = {into};
                    steps.push_back(move);
                }
                for (const Load& l : resumed->loads) {
                    // (Every one the way in loads, checked or not: a slot written in memory alone before the call, as
                    // copyslot writes one, has its register as it was before; 2026-12-01, tools/fuzz/fuzz.ww --objects,
                    // `i3 = i1` in a branch before `i1 = h0(..)`, i3's old value read the next time round. Not where the
                    // register is the slot's value already: the result, just put there; or one the call's own way out
                    // wrote back from that very register, which the body has not touched.)
                    if (!inMemory && (l.reg.slot == s || l.reg.slot == a) && l.reg.cls == result.cls) continue;
                    if (std::any_of(flowFrom->stores.begin(), flowFrom->stores.end(), [&](const Step& w) {
                            return w.slot == l.reg.slot && w.uses.size() == 1 && w.uses[0] == l.reg &&
                                   (w.stem == "storei" || w.stem == "storef" || w.stem == "storeby");
                        }))
                        continue;
                    if (resumeLeave < 0 && !l.within.empty()) {
                        Exit leave;  // (the caller's, at its way in after the call: its frame written back, the result too)
                        leave.at = resumed->at;
                        leave.top = resumed->top;
                        leave.miss = true;
                        x.exits.push_back(leave);
                        resumeLeave = static_cast<int>(x.exits.size()) - 1;
                    }
                    if (!l.within.empty()) {
                        Step check;
                        check.stem = l.within;
                        check.slot = l.reg.slot;
                        check.exit = resumeLeave;
                        steps.push_back(check);
                    }
                    Step load;
                    load.stem = l.reg.cls == Float ? "loadf" : "loadi";
                    load.named = {l.reg};
                    load.defs = {l.reg};
                    load.slot = l.reg.slot;
                    steps.push_back(load);
                }
                Step on = st;
                on.jumpExit = -1;
                on.jumpTo = resumeIns;
                steps.push_back(on);
            }
            x.steps = std::move(steps);
        }
        for (size_t k = 0; k < x.exits.size(); k++) {
            Exit& e = x.exits[k];
            if (static_cast<int>(k) == resumeLeave) continue;  // (the caller's own, made above)
            if (e.toEntry >= 0) {
                e.toEntry += offset;
            } else if (e.returns && !e.miss) {
                // Its return: the result (its top's slot) where the VM's RETURN and the call after it
                // put it, slots S and A, then on into the caller's way in after the call.
                const int result = e.top - 1;
                // (An item read as the list held it too, storew, 0.9.50408: `m = up(m)`, the lambda's body `ring[it]` put in place, whose item
                // is read into its list's own slot; not known here, the slot was taken to hold the result, and the list was given. And a
                // result written back by a step not known here is no longer taken for one in memory: not put in place.)
                Many<Step> stores;
                for (const Step& st : e.stores) {
                    if (st.slot != result) continue;
                    if (st.stem != "storew" && frameSlots().count(st.stem) == 0) {
                        why = "its result written back by " + st.stem;
                        return false;
                    }
                    stores.push_back(st);
                }
                if (stores.size() > 1) stores.resize(1);
                if (stores.empty()) {
                    Step copy;
                    copy.stem = "copyslot";
                    copy.slot2 = result;
                    stores.push_back(copy);
                }
                Step put = stores[0];
                rn.regs(put.named);
                rn.regs(put.uses);
                rn.regs(put.defs);
                if (put.stem == "copyslot" || put.stem == "storew") put.slot2 = rn.slot(put.slot2);
                if (put.stem == "storew" && (put.slot2 == s || put.slot2 == a)) {
                    why = "its result an item of the list where the result goes";
                    return false;
                }
                put.slot = s;
                e.stores = {put};
                if (a != s) {
                    put.slot = a;
                    e.stores.push_back(put);
                }
                e.toEntry = resumeIns;
                e.returns = false;
                continue;
            }
            for (Step& st : e.stores)
                if (!rn.step(st)) {
                    why = rn.why;
                    return false;
                }
            if (e.toEntry < 0) {
                e.leaves = call;
                // (As the caller's code itself: the caller's frame written back too, as the call's way out would.)
                if (flowFrom != nullptr) e.stores.insert(e.stores.end(), flowFrom->stores.begin(), flowFrom->stores.end());
            }
        }
        // As the caller's code itself: each constant argument's register set where the body starts (its way
        // in, which would have loaded it, gone; canFlow takes only ints and floats the body reads so).
        if (flowFrom != nullptr && added.size() == static_cast<size_t>(body.entries[0].ins)) {
            Many<Step> set;
            // (The receiver's or an argument's slot that the call's way out copies from another first, canFlow: copied here.)
            for (const Step& w : flowFrom->stores)
                if (w.stem == "copyslot" && std::find(rn.params.begin(), rn.params.end(), static_cast<int>(w.slot)) != rn.params.end()) set.push_back(w);
            for (int k = 1; k <= c.argc; k++) {
                if ((c.flags & (1 << (k - 1))) == 0) continue;
                const Value& v = static_cast<const Value*>(c.constants)[c.x[k - 1]];
                Step st;
                const Reg into{static_cast<int>(calleeAt) + k, static_cast<uint8_t>(v.isFloat() ? Float : Int)};
                st.stem = v.isFloat() ? "setfk" : "setik";
                if (v.isFloat()) st.kf = v.as.d;
                else st.ki = v.as.i;
                st.named = {into};
                st.defs = {into};
                set.push_back(st);
            }
            // And each argument the caller has only in memory, which its first way in loaded: loaded from the
            // caller's slot, where memory holds it at the call; its check made by the call (`checks`).
            for (const Load& l : body.entries[0].loads) {
                const int k = l.reg.slot;
                if (k < 1 || k > c.argc || (c.flags & (1 << (k - 1))) != 0 || rn.regParams[static_cast<size_t>(k)] >= 0) continue;
                Step load;
                const Reg into = rn.reg(l.reg);
                load.stem = l.reg.cls == Float ? "loadf" : "loadi";
                load.named = {into};
                load.defs = {into};
                load.slot = rn.params[static_cast<size_t>(k)];
                set.push_back(load);
                if (!l.check.empty() && checks != nullptr) {
                    Step check;
                    check.stem = l.check;
                    check.slot = rn.params[static_cast<size_t>(k)];
                    checks->push_back(check);
                }
            }
            x.steps.insert(x.steps.begin(), set.begin(), set.end());
        }
        added.push_back(std::move(x));
    }
    Many<Entry> entries;
    for (const Entry& en0 : body.entries) {
        if (flowFrom != nullptr && &en0 == &body.entries[0]) continue;  // (gone into by a jump, the caller's values in its registers)
        Entry en = en0;
        en.ins += offset;
        for (Load& l : en.loads) {
            // (An argument's kind the call's check made sure of, as the body's first way in would: not again.)
            const int k = l.reg.slot;
            if (&en0 == &body.entries[0] && k >= 1 && k <= c.argc && c.kinds[k - 1] != 0) {
                const bool isInt = c.kinds[k - 1] == static_cast<uint8_t>(ValueKind::Int), isFloat = c.kinds[k - 1] == static_cast<uint8_t>(ValueKind::Float);
                if ((isInt && l.reg.cls == Int && (l.check == "chkint" || l.check == "chki")) || (isFloat && l.reg.cls == Float && l.check == "chkf"))
                    l.check.clear();
            }
            l.reg = rn.reg(l.reg);
        }
        en.way = false;
        en.leaves = call;
        entries.push_back(std::move(en));
    }
    for (Instruction& x : added) r.ins.push_back(std::move(x));
    for (size_t k = 0; k < body.ins.size(); k++) r.perRound.push_back(k < body.perRound.size() ? body.perRound[k] : -1);
    for (Entry& en : entries) r.entries.push_back(std::move(en));
    at = offset + body.entries[0].ins;
    return true;
}

}  // namespace ww::native::ssa
