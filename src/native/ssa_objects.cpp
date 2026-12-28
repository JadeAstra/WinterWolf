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
#include "flat.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <unordered_map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace ww::native::ssa {

namespace {

enum Holds : uint8_t { Is = 1, May = 2 };  // (a slot not there: holds something else)
using State = FlatMap<int, Holds>;

// What a step does with the frame's slots: those it reads, those it writes; `known` false where it may
// touch any.
struct Touch {
    struct Slots {  // (three at most, kept here: this is asked of every step for every value looked at)
        int n = 0, slot[3] = {};
        Slots& operator=(std::initializer_list<int> all) {
            n = 0;
            for (const int s : all) slot[n++] = s;
            return *this;
        }
        void push_back(int s) { slot[n++] = s; }
        size_t size() const { return static_cast<size_t>(n); }
        int operator[](size_t k) const { return slot[k]; }
        const int* begin() const { return slot; }
        const int* end() const { return slot + n; }
    };
    bool known = true;
    Slots reads, writes;
};

bool startsWith(const std::string& s, const char* with) { return s.compare(0, std::strlen(with), with) == 0; }

// A number for each of some stems, all of at most sixteen letters: 0 for any other.
struct StemTable {
    struct Entry {
        uint64_t a = 0, b = 0;
        int kind = 0;
    };
    static constexpr size_t kSize = 2048;
    Many<Entry> at = Many<Entry>(kSize);
    static bool key(const std::string& s, uint64_t& a, uint64_t& b) {
        const size_t n = s.size();
        const char* const p = s.data();
        a = b = 0;
        if (n > 16) return false;
        if (n >= 8) {
            std::memcpy(&a, p, 8);
            std::memcpy(&b, p + n - 8, 8);
        } else {
            for (size_t k = 0; k < n; k++) a |= static_cast<uint64_t>(static_cast<unsigned char>(p[k])) << (8 * k);
        }
        b += n * 0x9E3779B97F4A7C15u;  // (all of the name, and its length)
        return true;
    }
    static size_t place(uint64_t a, uint64_t b) { return static_cast<size_t>(((a ^ (b >> 7)) * 0x9E3779B97F4A7C15u + b) >> 40) & (kSize - 1); }
    // (The first kind put stays.)
    void put(const std::string& s, int kind) {
        uint64_t a, b;
        if (!key(s, a, b)) throw std::runtime_error("native code: a step's name too long for the table: " + s);
        size_t k = place(a, b);
        while (at[k].kind != 0 && (at[k].a != a || at[k].b != b)) k = (k + 1) & (kSize - 1);
        if (at[k].kind == 0) at[k] = Entry{a, b, kind};
    }
    int of(const std::string& s) const {
        uint64_t a, b;
        if (!key(s, a, b)) return 0;
        for (size_t k = place(a, b);; k = (k + 1) & (kSize - 1)) {
            if (at[k].kind == 0) return 0;
            if (at[k].a == a && at[k].b == b) return at[k].kind;
        }
    }
};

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
        "jneqff", "jnltfk", "jnlefk", "jngtfk", "jngefk", "jneqfk", "jgtfk",  "jlefk", "jltff", "jleff", "jgtff", "jgeff", "jeqff", "jltfk", "jgefk", "jeqfk",  "safepoint", "loopback", "inroom", "packb", "clsis", "cellk", "cellc",
        "hidxf", "hidxfk", "hidxw", "hidxwk", "hidxbool", "hidxn16s", "hidxn16u", "hidxn32s", "hidxn32u", "hidxnk16s", "hidxnk16u", "hidxnk32s",
        "hidxnk32u", "hidxn32f", "hidxnk32f", "hsetn32f", "hidxpb", "hidxpi", "hidxpf", "hidxps", "tof32", "hidxp2i", "hidxp2w", "hidxp2h", "hsetf", "hsetwi", "hsetwb", "hsetni16s", "hsetni16u", "hsetni32s", "hsetni32u", "hsetnb16s", "hsetnb16u", "hsetnb32s", "hsetnb32u", "hsetbool", "hgetpi", "hgetpf",
        "hsetpi", "hsetpf", "putp", "rcntae", "rcntai", "rcntde", "rcntdi", "ctxsi", "ctxli", "ctxsf", "ctxlf", "homesi", "homeli", "homesf",
        "homelf", "link", "ret",
        "vand", "vandn", "vor", "vnot", "vfirsts", "vlasts", "v4low", "v4high", "v4of", "m4bits", "m2bits", "v4add", "v4sub", "v4mul", "v4div", "v4min", "v4max", "v4neg", "v4abs", "v4sqrt", "v4lt", "v4le", "v4eq", "v4all", "v4lane", "v4sum", "v2add", "v2sub", "v2mul", "v2div", "v2min", "v2max", "v2neg", "v2abs", "v2sqrt", "v2lt", "v2le", "v2eq", "v2all", "v2lane", "v2sum",
        "hidxv4", "hidxv2", "hsetv4", "hsetv2", "hidxof", "hidxow", "hsetof", "hidxos", "hsetos", "hidxo32", "hseto32", "hsetow", "lookints", "hchkat", "hchkall", "hsizew", "chkgek", "chkle"
};
    static const std::set<std::string> reads = {"isnull", "loadflag", "loadi", "loadf", "chki", "chklist", "fitot", "chkf", "chkint", "chkbyk",
                                                "getpi",  "getpf",    "notnull", "clsflag", "setpi", "setpf", "boxi", "boxf", "boxc", "objcls", "fitsv", "sizew", "idxf", "idxfk", "idxw", "idxwk", "isplace",
                                                "boxb", "boxs", "valpb", "valpi", "valph", "valpw", "valpf", "valps", "valpq", "valpm", "valpn", "boxq", "boxm", "boxn", "dsti", "dstf", "dstb", "dsts", "dstq", "dstm", "dstn", "itmsq", "itmsm", "itmsn", "idxv4", "idxv2", "setv4", "setv2", "setf", "setwi", "setwb", "setbool", "keepl",
                                                "inlpi", "inlpb", "inlpf", "inlps", "inlsi", "inlsb", "inlsf", "inlss",
                                                "itmsi", "itmsb", "itmsf", "itmss", "idxpb", "idxpi", "idxpf", "idxps", "lookf", "lookfs", "lookns", "lookw", "lookbool", "lookv"};
    static const std::set<std::string> writes = {"storei", "storeby", "storeb", "storef", "nullslot", "poisonslot", "setnull", "settrue", "setfalse", "mkobjat", "mkobjq", "vcell", "slotk", "mkvalat", "plcat", "plcmk", "setobj", "setch", "setraw"};
    const int slot = static_cast<int>(s.slot), slot2 = static_cast<int>(s.slot2);
    // (Found by the name's bytes as two numbers, 0.9.50408: this is asked of every step for every value looked at, and a hash of the
    // name and its comparison were a tenth of the time Frostfang's physics spent making native code.)
    static const StemTable kinds = [] {
        StemTable all;
        for (const std::string& n : none) all.put(n, 1);
        for (const std::string& n : reads) all.put(n, 2);
        for (const std::string& n : writes) all.put(n, 3);
        // (Those below, each as the branch it is told apart by.)
        all.put("copyslot", 10);
        all.put("cmpstr", 11);
        all.put("eqv", 11);
        all.put("eqbb", 11);
        all.put("numcmp", 11);
        all.put("eitherf", 11);
        all.put("cmpstrk", 12);
        all.put("hashstr", 12);
        all.put("cellv", 13);
        all.put("getpv", 14);
        all.put("storew", 15);
        all.put("setplacev", 15);
        all.put("idxv", 16);
        all.put("idxvk", 16);
        all.put("iterv", 16);
        all.put("iterref", 16);
        all.put("iterkey", 16);
        all.put("iterpair", 17);
        all.put("iterinit", 18);
        all.put("iteri", 19);
        all.put("iterf", 19);
        all.put("pushi", 20);
        all.put("pushb", 20);
        all.put("pushf", 20);
        all.put("hpushi", 20);
        all.put("hpushf", 20);
        all.put("hpushn32f", 20);
        all.put("lookadd", 21);
        all.put("pusho", 22);
        all.put("hidxv", 23);
        all.put("hgetpv", 24);
        all.put("fitst", 25);
        all.put("getg", 26);
        all.put("mkobj", 27);
        all.put("mkbox", 27);
        all.put("mksm", 27);
        all.put("putsm", 27);  // (slot -1: it reads none)
        all.put("chkcl", 2);
        all.put("hldsm", 1);
        all.put("hstsm", 1);
        all.put("setitem", 28);
        all.put("hiref", 29);
        all.put("hplacei", 29);
        all.put("placei", 30);
        all.put("idxsm", 31);
        all.put("hidxsm", 31);
        all.put("setsm", 32);
        all.put("hsetsm", 32);
        all.put("iref", 33);
        all.put("setplaceref", 33);
        all.put("jninst", 34);
        all.put("jnseen", 34);
        all.put("jnval", 34);
        return all;
    }();
    const int kind = kinds.of(s.stem);
    // (A number set into a list, setf and its like, touches the list's slot alone, its number and place in registers, 0.10.00002: until
    // then no Float4 was kept in registers past one. WW_SET_ITEM_UNKNOWN=1: as before.)
    static const bool setsUnknown = std::getenv("WW_SET_ITEM_UNKNOWN") != nullptr;
    if (setsUnknown && kind == 2 && (s.stem == "setf" || s.stem == "setwi" || s.stem == "setwb" || s.stem == "setbool")) {
        Touch any;
        any.known = false;
        return any;
    }
    Touch t;
    if (kind == 1) return t;
    // (The loops' jumps back: a comparison of registers.)
    if (kind == 0 && (startsWith(s.stem, "loopgt") || startsWith(s.stem, "looplt") || startsWith(s.stem, "loople") || startsWith(s.stem, "loopge") ||
        startsWith(s.stem, "loopeq") || startsWith(s.stem, "loopne")))
        return t;
    if (kind == 2) {
        t.reads = {slot};
    } else if (kind == 3) {
        t.writes = {slot};
    } else if (kind == 10) {
        t.reads = {slot2};
        t.writes = {slot};
    } else if (kind == 11) {  // (two strings compared, part 11.4)
        t.reads = {slot, slot2};
    } else if (kind == 12) {  // (a string against a constant one; a string's hash)
        t.reads = {slot};
    } else if (kind == 13) {
        t.reads = {slot2};
    } else if (kind == 14) {
        t.reads = {slot};
        t.writes = {slot2};
    } else if (kind == 15) {  // (setplacev: the value in slot2 copied into a frame's place, slot a Ref to it)
        t.reads = {slot2};
        t.writes = {slot};
    } else if (kind == 16) {
        t.reads = {slot};
        t.writes = {slot2};
    } else if (kind == 17) {
        t.reads = {slot};
        t.writes = {slot2, static_cast<int>(s.ki)};
    } else if (kind == 18) {
        t.reads = {slot};
        t.writes = {slot};
    } else if (kind == 19) {  // (0.9.50408: `for (g in bouncing)` around Float4s)
        t.reads = {slot};
    } else if (kind == 20) {
        // (A number added to a list, by itself or by a pack looked at once: slot2 what add gives, always true.)
        t.reads = {slot};
        t.writes = {slot2};
    } else if (kind == 21) {
        t.reads = {slot};
    } else if (kind == 22) {
        t.reads = {slot, static_cast<int>(s.slot2 & 0xFFFFFF)};
        t.writes = {static_cast<int>((s.slot2 >> 24) & 0xFFFF)};
    } else if (kind == 23) {  // (an item of a list of values held for the region, part 11)
        t.writes = {slot2};
    } else if (kind == 24) {
        t.writes = {slot2};
    } else if (kind == 25) {  // (a value's class checked; slot2 the class: Float4 or Float2 itself may be what is made here, classItself, and
        // was left out for this, so that the check missed at each return of a Float4)
        t.reads = {slot, slot2};
    } else if (kind == 26) {
        t.writes = {slot2};
    } else if (kind == 27) {
        if (slot >= 0) t.reads = {slot};  // (a list's item copied, mkbox with none)
        t.writes = {slot2};
    } else if (kind == 28) {
        t.reads = {slot, slot2};
    } else if (kind == 29) {  // (a Ref to an item of a list held for the region)
        t.writes = {slot2};
    } else if (kind == 30) {
        t.reads = {slot};
        t.writes = {slot2};
    } else if (startsWith(s.stem, "hvalp")) {  // (a field of the item the Ref in slot is of)
        t.reads = {slot};
    } else if (kind == 31) {
        if (s.stem == "idxsm") t.reads = {slot};
        t.writes = {static_cast<int>((static_cast<uint64_t>(s.slot2) >> 8) & 0xFFFFFF)};
    } else if (kind == 32) {
        t.reads = {static_cast<int>(s.slot2 & 0xFFFFFF)};
        if (s.stem == "setsm") t.reads.push_back(slot);
    } else if (kind == 33) {
        t.reads = {s.stem == "iref" ? slot : slot2};
        t.writes = {s.stem == "iref" ? slot2 : slot};
    } else if (kind == 34) {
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

// The way through a region, for every object looked at in it (0.9.50408): which instructions each goes on to, and which slots may be
// read from each on before they are written. Kept as the region is rewritten, only what changed looked at anew: a loop with several
// hundred values made in it (Frostfang's Solver2D.push, 400 Float4s in 800 instructions) was gone through, and copied, whole for each of
// them, several times, 9.3 s to make its code; now 0.2.
struct Flow {
    using Bits = std::vector<uint64_t>;
    struct On {  // a way on to another instruction, and what is written before it is taken
        int to;
        Bits kill;
    };
    struct Part {
        Bits gen, kill;
        std::vector<On> on;
    };
    Region& r;
    size_t words = 1;
    // Twice: [0] as a way out taken sees them, before what its step writes: what is not live there is read by nothing. [1] a step's writes
    // taken as made before its ways out (where split asks whether an object is wanted, as it always asked).
    std::vector<Part> parts[2];
    std::vector<uint64_t> live[2];
    std::vector<std::vector<int>> next, before;
    std::vector<bool> reach, start, vmStart;  // (vmStart: the VM comes in there, and nothing else but the ways within the region)
    std::set<int> stale;
    // What each way out writes back, taken together: the slots it reads as they were before it, and those it writes. (A way out of a
    // large loop writes back hundreds, and every value looked at was followed through each of them, step by step.)
    struct WayOut {
        Bits reads, writes;
    };
    std::vector<Many<WayOut>> outs;  // (by instruction; none yet where empty)
    void changed(int i) {
        stale.insert(i);
        if (static_cast<size_t>(i) < outs.size()) outs[static_cast<size_t>(i)].clear();
    }
    const WayOut& wayOut(int i, int e) {
        if (outs.size() < r.ins.size()) outs.resize(r.ins.size());
        Many<WayOut>& of = outs[static_cast<size_t>(i)];
        const Many<Exit>& exits = r.ins[static_cast<size_t>(i)].exits;
        if (of.size() < exits.size()) of.resize(exits.size());
        WayOut& w = of[static_cast<size_t>(e)];
        if (!w.reads.empty()) return w;
        w.reads.assign(words, 0);
        w.writes.assign(words, 0);
        for (const Step& s : exits[static_cast<size_t>(e)].stores) {
            const Touch t = touches(s);
            if (!t.known) {
                for (size_t k = 0; k < words; k++) w.reads[k] |= ~w.writes[k];
                continue;
            }
            for (const int slot : t.reads)
                if (slot >= 0 && static_cast<size_t>(slot) < words * 64) w.reads[static_cast<size_t>(slot) / 64] |= uint64_t{1} << (slot % 64) & ~w.writes[static_cast<size_t>(slot) / 64];
            for (const int slot : t.writes)
                if (slot >= 0 && static_cast<size_t>(slot) < words * 64) w.writes[static_cast<size_t>(slot) / 64] |= uint64_t{1} << (slot % 64);
        }
        return w;
    }
    // Whether a slot is read (which 0) or written (1) by a way out; past those counted, both.
    bool inWay(const WayOut& w, int which, int slot) const {
        if (slot < 0 || static_cast<size_t>(slot) >= words * 64) return true;
        return ((which == 0 ? w.reads : w.writes)[static_cast<size_t>(slot) / 64] >> (slot % 64) & 1) != 0;
    }

    static int64_t seenTop(const Exit& e) {
        static const bool everyAtLeaves = std::getenv("WW_LIVE_LEAVES_ALL") != nullptr;
        if (e.leaves == nullptr) return e.top;
        if (everyAtLeaves) return INT64_MAX;
        return static_cast<const CallInfo*>(e.leaves)->calleeAt + e.top;
    }
    explicit Flow(Region& region) : r(region) {
        int64_t most = 64;
        auto look = [&](const Step& s) {
            const Touch t = touches(s);
            for (const int slot : t.reads) most = std::max<int64_t>(most, slot + 1);
            for (const int slot : t.writes) most = std::max<int64_t>(most, slot + 1);
        };
        for (const Instruction& x : r.ins) {
            for (const Step& s : x.steps) look(s);
            for (const Exit& e : x.exits)
                for (const Step& s : e.stores) look(s);
        }
        words = static_cast<size_t>((std::min<int64_t>(most, 4096) + 63) / 64);  // (a slot past them: always live)
        for (size_t i = 0; i < r.ins.size(); i++) stale.insert(static_cast<int>(i));
    }
    bool has(int which, int at, int slot) const {
        if (slot < 0 || static_cast<size_t>(slot) >= words * 64) return true;
        return (live[which][static_cast<size_t>(at) * words + static_cast<size_t>(slot) / 64] >> (slot % 64) & 1) != 0;
    }
    void look(int which, int i) {
        Part& p = parts[which][static_cast<size_t>(i)];
        p.gen.assign(words, 0);
        p.kill.assign(words, 0);
        p.on.clear();
        const Instruction& x = r.ins[static_cast<size_t>(i)];
        if (!x.known) return;
        auto reads = [&](int slot, const Bits& kill) {
            if (slot < 0 || static_cast<size_t>(slot) >= words * 64) return;
            const size_t w = static_cast<size_t>(slot) / 64;
            p.gen[w] |= uint64_t{1} << (slot % 64) & ~kill[w];
        };
        auto writes = [&](int slot, Bits& kill) {
            if (slot >= 0 && static_cast<size_t>(slot) < words * 64) kill[static_cast<size_t>(slot) / 64] |= uint64_t{1} << (slot % 64);
        };
        auto below = [&](int64_t top, const Bits& kill) {
            for (size_t w = 0; w < words; w++) {
                const int64_t from = static_cast<int64_t>(w) * 64;
                if (top <= from) break;
                p.gen[w] |= (top - from >= 64 ? ~uint64_t{0} : (uint64_t{1} << (top - from)) - 1) & ~kill[w];
            }
        };
        auto touched = [&](const Step& s, Bits& kill) {
            const Touch t = touches(s);
            if (!t.known) return below(INT64_MAX, kill);
            for (const int slot : t.reads) reads(slot, kill);
            for (const int slot : t.writes) writes(slot, kill);
        };
        auto on = [&](int to, const Bits& kill) {
            if (to < 0) return;
            for (const On& o : p.on)
                if (o.to == to && o.kill == kill) return;
            p.on.push_back(On{to, kill});
        };
        auto leaves = [&](int number, Bits kill) {
            const Exit& e = x.exits[static_cast<size_t>(number)];
            const WayOut& w = wayOut(i, number);
            for (size_t k = 0; k < words; k++) p.gen[k] |= w.reads[k] & ~kill[k], kill[k] |= w.writes[k];
            if (e.toEntry >= 0) on(e.toEntry, kill);
            else below(seenTop(e), kill);
        };
        for (const Step& s : x.steps) {
            if (s.jumpTo < 0 && s.exit < 0 && s.jumpExit < 0) {  // (goes on: no copy of what was written before it)
                touched(s, p.kill);
                continue;
            }
            Bits after = p.kill;
            touched(s, after);
            const Bits& taken = which == 0 ? p.kill : after;
            on(s.jumpTo, taken);
            for (const int e : {s.exit, s.jumpExit})
                if (e >= 0) leaves(e, taken);
            p.kill = std::move(after);
        }
        if (x.call != nullptr) {
            if (!x.exits.empty()) below(seenTop(x.exits[0]), p.kill);
            if (which == 0) {
                on(x.resumeIns, p.kill);
                on(x.inlineIns, p.kill);
                for (const auto& more : x.more) on(more.second, p.kill);
            }
        }
        if (x.fallExit >= 0) leaves(x.fallExit, p.kill);
        else if (x.fallsThrough && i + 1 < static_cast<int>(r.ins.size())) on(i + 1, p.kill);
    }
    // What changed since looked at anew; nothing to do where nothing did.
    void refresh() {
        if (stale.empty()) return;
        const size_t n = r.ins.size();
        bool ways = next.size() != n;
        next.resize(n);
        for (int which = 0; which < 2; which++) parts[which].resize(n);
        Bits changed_(words);  // (the slots whose reading or writing changed, by their words: only those worked out anew)
        auto differ = [&](const Part& a, const Part& b) {
            const Bits none(words);
            for (size_t w = 0; w < words; w++) changed_[w] |= (a.gen.empty() ? none : a.gen)[w] ^ (b.gen.empty() ? none : b.gen)[w];
            bool same = a.on.size() == b.on.size();
            for (size_t k = 0; same && k < a.on.size(); k++) same = a.on[k].to == b.on[k].to;
            if (!same) {
                for (uint64_t& w : changed_) w = ~uint64_t{0};
                return;
            }
            for (size_t k = 0; k < a.on.size(); k++)
                for (size_t w = 0; w < words; w++) changed_[w] |= a.on[k].kill[w] ^ b.on[k].kill[w];
        };
        for (const int i : stale) {
            if (static_cast<size_t>(i) >= n) continue;
            for (int which = 0; which < 2; which++) {
                const Part was = parts[which][static_cast<size_t>(i)];
                look(which, i);
                differ(was, parts[which][static_cast<size_t>(i)]);
            }
            // (Where it goes on to within the region, a call's coming back not among them: a start.)
            std::vector<int> to;
            const Instruction& x = r.ins[static_cast<size_t>(i)];
            if (x.known) {
                auto goes = [&](int t) {
                    if (t >= 0) to.push_back(t);
                };
                for (const Step& s : x.steps) {
                    goes(s.jumpTo);
                    for (const int e : {s.exit, s.jumpExit})
                        if (e >= 0) goes(x.exits[static_cast<size_t>(e)].toEntry);
                }
                if (x.fallExit >= 0) goes(x.exits[static_cast<size_t>(x.fallExit)].toEntry);
                else if (x.fallsThrough && static_cast<size_t>(i) + 1 < n) goes(i + 1);
            }
            std::sort(to.begin(), to.end());
            to.erase(std::unique(to.begin(), to.end()), to.end());
            if (to != next[static_cast<size_t>(i)]) {
                next[static_cast<size_t>(i)] = std::move(to);
                ways = true;
            }
        }
        stale.clear();
        if (ways) {
            before.assign(n, {});
            reach.assign(n, false);
            start.assign(n, false);
            vmStart.assign(n, false);
            // The VM's ways in, and where a call it makes, or one of the region's own, comes back.
            std::vector<int> todo;
            auto starts = [&](int i) {
                if (i < 0) return;
                start[static_cast<size_t>(i)] = true;
                if (!reach[static_cast<size_t>(i)]) reach[static_cast<size_t>(i)] = true, todo.push_back(i);
            };
            auto backs = [&](int i) {
                starts(i);
                if (i >= 0) vmStart[static_cast<size_t>(i)] = false;
            };
            starts(0);
            for (const Entry& e : r.entries)
                if (e.way) starts(e.ins), vmStart[static_cast<size_t>(e.ins)] = true;
            for (const Instruction& x : r.ins) {
                if (x.call == nullptr) continue;
                for (const int to : {x.resumeIns, x.inlineIns}) backs(to);
                for (const auto& more : x.more) backs(more.second);
            }
            while (!todo.empty()) {
                const int i = todo.back();
                todo.pop_back();
                for (const int to : next[static_cast<size_t>(i)]) {
                    before[static_cast<size_t>(to)].push_back(i);
                    if (!reach[static_cast<size_t>(to)]) reach[static_cast<size_t>(to)] = true, todo.push_back(to);
                }
            }
        }
        std::vector<size_t> anew;
        for (size_t w = 0; w < words; w++)
            if (changed_[w] != 0) anew.push_back(w);
        if (anew.empty()) return;
        for (int which = 0; which < 2; which++) {
            std::vector<uint64_t>& at = live[which];
            if (at.size() < n * words) at.resize(n * words, 0);
            for (const size_t w : anew)
                for (size_t i = 0; i < at.size() / words; i++) at[i * words + w] = 0;
            for (bool changed = true; changed;) {
                changed = false;
                for (size_t i = n; i-- > 0;) {
                    const Part& p = parts[which][i];
                    for (const size_t w : anew) {
                        uint64_t now = p.gen[w];
                        for (const On& o : p.on) now |= at[static_cast<size_t>(o.to) * words + w] & ~o.kill[w];
                        if (now != at[i * words + w]) at[i * words + w] = now, changed = true;
                    }
                }
            }
        }
    }
};

// One object a region makes, followed through it.
struct Making {
    Region& r;
    Flow& flow;
    const int ins, step;  // where mkobj is
    const ObjectPlan* const plan;
    // Where it is made: the one mkobj; or each mkbox of several values of one class that meet in one variable (0.9.50408, `out = out + more`
    // in a loop, `if (soft) { now = a } else { now = b }`): one set of registers, holding the value the last of them made.
    struct Maker {
        int ins, step;
        int slot;       // the slot it is made into
        int parts = 0;  // the steps after it that write its fields (and set the constants they write)
    };
    std::vector<Maker> makers;
    std::set<int> met;  // the slots that may hold it or not, where ways meet and it is read on (follow's)
    std::map<uint32_t, Reg> fields;  // each of its numbers kept as its payload alone, by its place: its register
    std::map<uint32_t, int> cells;   // each of its arguments kept as a value, by its place: its cell (RegionContext::kept)
    std::string why;
    std::vector<State> in;
    std::vector<bool> reached, again;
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
    std::set<int> held;    // the instructions it may be held in as they start, the one that makes it among them (follow's; the others: not)
    std::map<int, Instruction> before;  // each instruction split changed, as it was
    size_t many = 0;       // how many the region had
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

    // Or std's class Float4 or Float2 itself (0.9.50408), read into a slot to ask it for one, `Float4.read(..)`: nothing made, but the slot
    // not written, where all that reads it checks that it is that class; written on a way out that the VM sees it on.
    const void* classItself = nullptr;
    static bool isClassItself(const Step& s) {
        if (s.stem != "setobj" || s.ret == 0) return false;
        const Obj* const o = reinterpret_cast<const Obj*>(static_cast<intptr_t>(s.ret));
        return o->type == ObjType::Class && static_cast<const ObjClass*>(o)->several != 0;
    }

    static bool isValueMaking(const Step& s) { return s.stem == "mkbox" || isClassItself(s); }
    static int64_t slotMade(const Step& s) { return isClassItself(s) ? s.slot : s.slot2; }
    Making(Region& region, Flow& way, int i, int k, int firstRegister, int& firstCell)
        : r(region), flow(way), ins(i), step(k),
          plan(isValueMaking(region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)])
                   ? nullptr
                   : reinterpret_cast<const ObjectPlan*>(static_cast<intptr_t>(region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)].ki))) {
        makers.push_back(Maker{i, k, static_cast<int>(slotMade(region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)]))});
        own = firstRegister;
        if (const Step& s = region.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)]; isClassItself(s)) {
            classItself = reinterpret_cast<const void*>(static_cast<intptr_t>(s.ret));
            return;
        }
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
    const Maker* makerOf(int i, int k) const {
        for (const Maker& m : makers)
            if (i == m.ins && k >= m.step && k <= m.step + m.parts) return &m;
        return nullptr;
    }
    bool mine(int i, int k) const { return makerOf(i, k) != nullptr; }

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
        const char want = s.stem == "valpf" ? 'f' : s.stem == "valps" ? 's' : s.stem == "valpi" ? 'i' : s.stem == "valpb" ? 'b' : isWholeRead(s.stem) ? s.stem[4] : 0;
        return want != 0 && want == w->second ? &f->second : nullptr;
    }
    static bool isFieldWrite(const std::string& stem) { return stem.size() == 4 && startsWith(stem, "box") && std::strchr("ifbsqmn", stem[3]) != nullptr; }
    // (A Float4, a Float2 or a mask read whole: 'q', 'm' or 'n', 0.9.50408.)
    static uint32_t bytesOf(char kind) { return kind == 'b' ? 1 : kind == 'n' ? 2 : kind == 's' || kind == 'm' ? 4 : kind == 'q' ? 16 : 8; }
    static bool isWholeRead(const std::string& stem) { return stem == "valpq" || stem == "valpm" || stem == "valpn"; }
    static bool isValueRead(const std::string& stem) { return isWholeRead(stem) || stem == "valpf" || stem == "valps" || stem == "valpi" || stem == "valpb" || stem == "valph" || stem == "valpw"; }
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
            else if (classItself != nullptr) {
                // (Asked whether it is that class, or called for one, `Float2(x, y)`: mkbox's own asking, 0.10.00002.)
                if ((s.stem != "objcls" && (s.stem != "mkbox" || from != static_cast<int>(s.slot))) || reinterpret_cast<const void*>(static_cast<intptr_t>(s.ki)) != classItself) return no("a step on it: " + s.stem);
            }
            else if (isValueRead(s.stem)) {
                if (valueFieldOf(s) == nullptr) return no("a field not known: " + s.stem);
            } else if (s.stem == "getpi" || s.stem == "getpf" || s.stem == "setpi" || s.stem == "setpf" || s.stem == "getpv") {
                int cell = -1;
                const uint64_t* constant = nullptr;
                if (fieldOf(s) == nullptr && !valueOf(s, cell, constant)) return no("a field not known: " + s.stem);
            } else if (s.stem == "fitst") {
                // (Its class checked, of the very class the step says, where it is known: it fits, null it is not.)
                if (s.ret == 0 || s.ret != static_cast<int64_t>(reinterpret_cast<intptr_t>(madeClass()))) return no("its class checked against another");
            } else if (s.stem == "keepl" && plan == nullptr) {  // (a variable's value made its own: it is)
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
                    for (const auto& [offset, kind] : widths) end = std::max(end, offset + bytesOf(kind));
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
            // (Not held on this way, or in no slot anything reads from there on: gone on to only once another way holds it there.)
            State first;
            for (const auto& [slot_, h] : st)
                if (flow.has(0, to, slot_)) first.emplace(slot_, h);
            if (first.empty()) return;
            reached[k] = true;
            in[k] = std::move(first);
            again[k] = true;
            held.insert(to);
            changed = true;
            return;
        }
        for (const auto& [slot_, h] : st) {
            if (!flow.has(0, to, slot_)) continue;
            const auto was = in[k].find(slot_);
            if (was == in[k].end()) {
                in[k][slot_] = May;
                changed = again[k] = true;
            } else if (was->second != h && was->second != May) {
                was->second = May;
                changed = again[k] = true;
            }
        }
        for (auto& [slot_, h] : in[k])
            if (h == Is && st.count(slot_) == 0) {
                h = May;
                changed = again[k] = true;
            }
    }
    // Through a way out on to a way in of the region's own: what it writes back, then on.
    bool through(int i, int number, State st, bool& changed) {
        const Exit& e = at(i).exits[static_cast<size_t>(number)];
        const Flow::WayOut& w = flow.wayOut(i, number);
        if (std::none_of(st.begin(), st.end(), [&](const auto& h) { return flow.inWay(w, 0, h.first); })) {
            for (auto h = st.begin(); h != st.end();) h = flow.inWay(w, 1, h->first) ? st.erase(h) : std::next(h);
            meet(e.toEntry, st, changed);
            return true;
        }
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
            if (const Maker* const made = makerOf(i, k); made != nullptr) {
                if (k == made->step) {
                    // (Another made a time round before, in some other slot: not this one's registers any more.)
                    for (auto& [slot_, h] : st) h = May;
                    st[made->slot] = Is;
                }
                continue;
            }
            if (!transfer(x.steps[static_cast<size_t>(k)], st, false)) return false;
        }
        return each(-1, st);
    }
    // Which slots hold it, everywhere; false where it must be made.
    bool follow() {
        flow.refresh();
        in.assign(r.ins.size(), State{});
        madeAt.clear();
        reached.assign(r.ins.size(), false);
        bool changed = false;
        std::string failed;
        held.clear();
        again.assign(r.ins.size(), false);
        for (const Maker& m : makers) held.insert(m.ins), again[static_cast<size_t>(m.ins)] = true;
        // (Until it settles only what something new has come to, 0.10.00058; then each once, its ways kept: they were kept anew for each
        // instruction each time round, a tenth of the time making the world generator's code took.)
        auto each = [&](bool keeping) {
            for (const int i : held) {  // (in order, one found on the way too)
                Instruction& x = at(i);
                if (!x.known || (!keeping && !again[static_cast<size_t>(i)])) continue;
                again[static_cast<size_t>(i)] = false;
                const bool ok = walk(i, [&](int k, State& st) {
                    if (k >= 0) {
                        const Step& s = x.steps[static_cast<size_t>(k)];
                        for (const int e : {s.exit, s.jumpExit})
                            if (e >= 0 && x.exits[static_cast<size_t>(e)].toEntry >= 0 && !through(i, e, st, changed)) return false;
                        if (s.jumpTo >= 0) {
                            meet(s.jumpTo, st, changed);
                            if (keeping) ways.push_back(Way{i, k, s.jumpTo, s.pastTest, st});
                        }
                        return true;
                    }
                    if (x.fallExit >= 0) {
                        if (x.exits[static_cast<size_t>(x.fallExit)].toEntry >= 0) return through(i, x.fallExit, st, changed);
                    } else if (x.fallsThrough && i + 1 < static_cast<int>(r.ins.size())) {
                        meet(i + 1, st, changed);
                        if (keeping) ways.push_back(Way{i, -1, i + 1, false, st});
                    }
                    return true;
                });
                // (An instruction it cannot be followed through: the others still followed, for the ways split looks at, 0.9.50277:
                // a read where it may be, after the ways that meet there were followed, copied or made on by split.)
                if (!ok && failed.empty()) failed = why;
            }
        };
        for (int round = 0; round < 256; round++) {
            changed = false;
            each(false);
            // Settled, going along the ways that hold it: then those that come in from where it is not held (the VM's ways in, and where a
            // call it makes, or one of the region's own, comes back, too).
            if (!changed) {
                for (const int i : held) {
                    if (in[static_cast<size_t>(i)].empty()) continue;
                    // (Where the VM comes in, one variable alone holding it: loaded there, for a value in several places; see enter.)
                    bool without = flow.start[static_cast<size_t>(i)] && !(together && flow.vmStart[static_cast<size_t>(i)] && in[static_cast<size_t>(i)].size() == 1);
                    for (const int from : flow.before[static_cast<size_t>(i)]) without = without || held.count(from) == 0;
                    if (without) meet(i, State{}, changed);
                }
            }
            if (!changed) {
                ways.clear();
                failed.clear();
                each(true);
                for (const int i : held)
                    for (const auto& [slot_, h] : in[static_cast<size_t>(i)])
                        if (h == May) met.insert(slot_);
                if (failed.empty()) return true;
                why = failed;
                return false;
            }
        }
        return no("which slots hold it does not settle");
    }
    bool makes(int i) const {
        for (const Maker& m : makers)
            if (m.ins == i) return true;
        return false;
    }
    void changing(int i) {
        if (static_cast<size_t>(i) < many) before.emplace(i, r.ins[static_cast<size_t>(i)]);
        flow.changed(i);
    }
    // Made on each way where it is in a slot that may be read on where the way meets one it is not in (8.5,
    // partial escape: made only on the paths where it is seen); false where there is none.
    bool split() {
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
                needed = needed || (met != there.end() && met->second == May && flow.has(1, w.to, slot_));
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
            bool can = copying && flow.start[static_cast<size_t>(c.to)] && !makes(c.to) && !c.pastTest && to.known && to.call == nullptr && to.inlineIns < 0 &&
                       to.more.empty() && copies < 8;
            for (const Step& s : to.steps) can = can && s.stem != "mkobj" && !isValueMaking(s) && s.stem != "pusho";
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
            changing(c.from);
            flow.changed(at);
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
            changing(c.from);
            flow.changed(at);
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
    static int64_t seenTop(const Exit& e) { return Flow::seenTop(e); }
    bool leaves(int i, int number, const State& before, std::vector<int>& slots) {
        slots.clear();
        if (before.empty()) return true;
        const Exit& e = at(i).exits[static_cast<size_t>(number)];
        const int64_t top = seenTop(e);
        const Flow::WayOut& w = flow.wayOut(i, number);
        if (std::none_of(before.begin(), before.end(), [&](const auto& h) { return flow.inWay(w, 0, h.first); })) {
            bool seen = false;
            for (const auto& [slot_, h] : before) {
                if (slot_ >= top || flow.inWay(w, 1, slot_)) continue;
                if (h == May) return no("a slot the VM would see that may hold it, at " + std::to_string(e.at));
                seen = true;
            }
            if (seen)
                for (const auto& [slot_, h] : before)
                    if (h == Is) slots.push_back(slot_);
            return true;
        }
        State st = before;
        bool read = false;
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
    // `leaving`: on a way out to the VM, where a variable's is made in its place (0.9.50408).
    Many<Step> making(const std::vector<int>& all, bool leaving = false) {
        Many<Step> out;
        std::vector<int> slots = all;
        auto inFields = [&](int64_t slot) {
            for (const auto& [offset, reg] : fields) {
                Step w;
                const char kind = widths.at(offset);
                w.stem = std::string("box") + kind;
                w.named = w.uses = {reg};
                w.slot = slot;
                w.ki = static_cast<int64_t>(offset);
                out.push_back(w);
            }
        };
        if (plan == nullptr && classItself == nullptr && leaving) {
            std::erase_if(slots, [&](int slot) {
                const auto place = placeAt.find(slot);
                if (place == placeAt.end() || place->second < 0) return false;
                Step make;
                make.stem = "plcat";
                make.slot = slot;
                make.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(valueCls));
                make.ret = place->second;
                out.push_back(make);
                inFields(slot);
                return true;
            });
            static const bool traced = std::getenv("WW_TRACE_OBJECTS") != nullptr;
            if (traced && !slots.empty()) {
                std::fprintf(stderr, "boxed as it leaves %s, made @%u:", r.name.c_str(), at(ins).at);
                for (const int slot : slots) std::fprintf(stderr, " slot %d%s", slot, placeAt.count(slot) != 0 ? " (written otherwise too)" : "");
                std::fprintf(stderr, "\n");
            }
            if (slots.empty()) return out;
        }
        if (plan == nullptr) {  // (a value: in a box, made in any case, its fields from their registers)
            Step make;
            make.stem = classItself != nullptr ? "setobj" : "mkvalat";
            make.slot = slots[0];
            if (classItself != nullptr) make.ret = static_cast<int64_t>(reinterpret_cast<intptr_t>(classItself));
            make.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(valueCls));
            out.push_back(make);
            inFields(slots[0]);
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
    // A value's: each boxi, boxf or boxb of its slot right after it, constants set between; the same fields wherever it is made.
    bool partsOf(Maker& m) {
        const Instruction& x = at(m.ins);
        const Maker* const first = &makers[0];
        std::set<uint32_t> mine;
        int k = m.step + 1;
        for (; k < static_cast<int>(x.steps.size()); k++) {
            const Step& s = x.steps[static_cast<size_t>(k)];
            if (s.stem == "setik" || s.stem == "setfk") continue;
            if (!isFieldWrite(s.stem) || s.slot != m.slot || s.uses.size() != 1 || s.ki < 0 || s.ki > INT32_MAX) break;
            const uint32_t at_ = static_cast<uint32_t>(s.ki);
            if (!mine.insert(at_).second) return no("a field written twice");
            const char kind = s.stem[3];
            if (const auto was = widths.find(at_); was != widths.end() || first != &m) {
                if (was == widths.end() || was->second != kind) return no("made of other fields in one place than in another");
                continue;
            }
            fields[at_] = Reg{own--, kind == 'i' || kind == 'b' ? Int : Float};
            widths[at_] = kind;
        }
        // (Constants set after its last field are not its own.)
        while (k - 1 > m.step && (x.steps[static_cast<size_t>(k) - 1].stem == "setik" || x.steps[static_cast<size_t>(k) - 1].stem == "setfk")) k--;
        m.parts = k - m.step - 1;
        return mine.size() == fields.size() || no("made of other fields in one place than in another");
    }
    // The steps after mkobj that write its fields: each its argument's, in order (and a constant set before it).
    bool findParts() {
        if (classItself != nullptr) return true;
        if (plan == nullptr) {
            for (Maker& m : makers)
                if (!partsOf(m)) return false;
            return true;
        }
        const Instruction& x = at(ins);
        const int slot = makers[0].slot;
        int& parts = makers[0].parts;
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
    // The place of each variable it is kept in (0.9.50408), by the variable's slot: where all that puts it in that slot is SET_PLACE of
    // one place, or is given to SET_PLACE of it next; -1 where not. A variable in scope has its place to itself, and a slot below the
    // stack's top is one's in scope or a temporary, so written there on a way out it is where the VM would have it. (Before, a box was
    // made for each on every way out: a dozen each time one of the physics' loops was left. WW_BOX_AT_EXIT=1: as before.)
    std::map<int, int> placeAt;
    void findPlaces() {
        placeAt.clear();
        static const bool boxed = std::getenv("WW_BOX_AT_EXIT") != nullptr;
        if (boxed || plan != nullptr || classItself != nullptr) return;
        auto meets = [&](int slot, int64_t place) {
            const auto [at, fresh] = placeAt.emplace(slot, static_cast<int>(place));
            if (!fresh && at->second != place) at->second = -1;
        };
        auto givenNext = [&](int i, int slot) {
            if (static_cast<size_t>(i) + 1 < r.ins.size())
                for (const Step& s : at(i + 1).steps)
                    if (s.stem == "setplacev" && s.slot == slot && s.slot2 == slot) return meets(slot, s.ret);
            meets(slot, -1);
        };
        for (const int i : held) {
            if (!at(i).known) continue;
            const Many<Step>& steps = at(i).steps;
            for (const Step& s : steps) {
                if (s.stem == "setplacev") meets(static_cast<int>(s.slot), s.ret);
                else if (s.stem == "copyslot") givenNext(i, static_cast<int>(s.slot));
            }
        }
        for (const Maker& m : makers) givenNext(m.ins, m.slot);
    }
    // The region rewritten, the object its registers.
    bool rewrite() {
        findPlaces();
        // Every way out first (that none has to be refused once steps are changed).
        struct Cloned {
            int ins, exit;
            std::vector<int> slots;
            int at;
        };
        std::vector<Cloned> clones;
        std::vector<Many<Step>> firsts;  // (each clone's making of it, before what the way out writes back)
        std::vector<int> exitsNow(r.ins.size());
        for (size_t i = 0; i < r.ins.size(); i++) exitsNow[i] = static_cast<int>(r.ins[i].exits.size());
        auto cloneOf = [&](int i, int e, const std::vector<int>& slots) {
            for (const Cloned& c : clones)
                if (c.ins == i && c.exit == e && c.slots == slots) return c.at;
            firsts.push_back(making(slots, true));
            clones.push_back(Cloned{i, e, slots, exitsNow[static_cast<size_t>(i)]++});
            return clones.back().at;
        };
        struct Rewritten {
            Many<Step> steps;
            bool changed = false;  // (steps: those it is to have)
            int fallExit = -1;
        };
        std::map<int, Rewritten> now;
        for (const int i : held) {
            Instruction& x = at(i);
            if (!x.known) continue;
            Rewritten& to = now[i];
            to.fallExit = x.fallExit;
            const bool ok = walk(i, [&](int k, State& st) {
                std::vector<int> slots;
                if (k < 0) {
                    if (x.fallExit >= 0 && x.exits[static_cast<size_t>(x.fallExit)].toEntry < 0) {
                        if (!leaves(i, x.fallExit, st, slots)) return false;
                        if (!slots.empty()) to.fallExit = cloneOf(i, x.fallExit, slots);
                    }
                    // (A call the region makes itself: what its way out writes back, the callee reads.)
                    if (x.call != nullptr && !x.exits.empty()) {
                        if (!leaves(i, 0, st, slots)) return false;
                        if (!slots.empty()) return no("a call it is given to, at " + std::to_string(x.at));
                    }
                    return true;
                }
                // (A step that has nothing to do with it stays as it is; the instruction's steps are copied from the first that has.)
                {
                    const Step& as = x.steps[static_cast<size_t>(k)];
                    bool plain = !mine(i, k) && madeAt.find({i, k}) == madeAt.end();
                    if (plain) {
                        const Touch t = touches(as);
                        for (const int slot_ : t.reads) plain = plain && st.count(slot_) == 0;
                    }
                    for (const int e : {as.exit, as.jumpExit}) {
                        if (!plain || e < 0 || x.exits[static_cast<size_t>(e)].toEntry >= 0) continue;
                        if (!leaves(i, e, st, slots)) return false;
                        plain = slots.empty();
                    }
                    if (plain) {
                        if (to.changed) to.steps.push_back(as);
                        return true;
                    }
                    if (!to.changed) {
                        to.changed = true;
                        to.steps.assign(x.steps.begin(), x.steps.begin() + k);
                    }
                }
                Step s = x.steps[static_cast<size_t>(k)];
                // (A variable given it as it is kept: no step, so no way out, 0.9.50408.)
                if (s.stem == "setplacev" && inVariable && !mine(i, k))
                    if (const auto h = st.find(static_cast<int>(s.slot2)); h != st.end() && h->second == Is) return true;
                for (int* const e : {&s.exit, &s.jumpExit}) {
                    if (*e < 0 || x.exits[static_cast<size_t>(*e)].toEntry >= 0) continue;
                    if (!leaves(i, *e, st, slots)) return false;
                    if (!slots.empty()) *e = cloneOf(i, *e, slots);
                }
                return change(i, k, s, st, to.steps);
            });
            if (!ok) return false;
        }
        // (Nothing refused: done.)
        // (A way out no step takes any more as it was is the changed one itself, not a copy of it: a loop of several hundred values had
        // hundreds of copies of each of its ways out, and each value kept copied them again.)
        auto takes = [&](const Instruction& x, const Rewritten& w, int e) {
            if (w.fallExit == e) return true;
            for (const Step& s : w.changed ? w.steps : x.steps)
                if (s.exit == e || s.jumpExit == e) return true;
            return false;
        };
        for (size_t c = 0; c < clones.size();) {
            const int i = clones[c].ins;
            Instruction& x = at(i);
            Rewritten& w = now.at(i);
            size_t end = c;
            while (end < clones.size() && clones[end].ins == i) end++;
            std::map<int, int> moved_;  // (each clone's number as it was given, and as it is)
            std::set<int> taken;
            for (size_t k = c; k < end; k++) {
                bool last = x.call == nullptr && taken.count(clones[k].exit) == 0 && !takes(x, w, clones[k].exit);
                for (size_t more = k + 1; more < end && last; more++) last = clones[more].exit != clones[k].exit;
                int is = clones[k].exit;
                if (last) taken.insert(is);
                else is = static_cast<int>(x.exits.size()), x.exits.push_back(Exit(x.exits[static_cast<size_t>(clones[k].exit)]));
                Many<Step>& stores = x.exits[static_cast<size_t>(is)].stores;
                stores.insert(stores.begin(), std::make_move_iterator(firsts[k].begin()), std::make_move_iterator(firsts[k].end()));
                if (Many<Flow::WayOut>& of = flow.outs[static_cast<size_t>(i)]; static_cast<size_t>(is) < of.size()) of[static_cast<size_t>(is)] = {};
                moved_[clones[k].at] = is;
            }
            auto now_ = [&](int& e) {
                if (const auto m = moved_.find(e); m != moved_.end()) e = m->second;
            };
            if (w.changed)
                for (Step& s : w.steps) now_(s.exit), now_(s.jumpExit);
            now_(w.fallExit);
            c = end;
        }
        if (together) enter();
        for (auto& [i, w] : now) {
            if (!w.changed && at(i).fallExit == w.fallExit) continue;
            if (w.changed) at(i).steps = std::move(w.steps);
            at(i).fallExit = w.fallExit;
            flow.stale.insert(i);  // (its ways out as they were, but those above)
        }
        return true;
    }
    // Where the VM comes in with it in a variable: its registers loaded from there, its class checked (a miss where it is of another).
    void enter() {
        for (Entry& e : r.entries) {
            if (!e.way || in[static_cast<size_t>(e.ins)].empty()) continue;
            for (const auto& [offset, reg] : fields) {
                Step s;
                s.stem = std::string("valp") + widths.at(offset);
                s.named = s.defs = {reg};
                s.slot = in[static_cast<size_t>(e.ins)].begin()->first;
                s.slot2 = static_cast<int64_t>(offset);
                s.ki = static_cast<int64_t>(reinterpret_cast<intptr_t>(valueCls));
                e.steps.push_back(s);
            }
        }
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
    bool change(int i, int k, Step& s, const State& st, Many<Step>& out) {
        if (const auto made = madeAt.find({i, k}); made != madeAt.end()) {
            const Many<Step> making_ = making(made->second);
            out.insert(out.end(), making_.begin(), making_.end());
        }
        if (const Maker* const made = makerOf(i, k); made != nullptr) {
            if (classItself != nullptr) return true;
            if (k == made->step && plan == nullptr) {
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
                if (s.stem != "boxs" && isFieldWrite(s.stem)) out.push_back(moved(fields.at(static_cast<uint32_t>(s.ki)), s.uses[0]));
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
                w.stem = std::string("itms") + kind;
                w.named = w.uses = {reg, s.uses[0]};
                w.slot = s.slot;
                w.slot2 = static_cast<int64_t>(offset);
                w.ki = s.ki;
                w.exit = s.exit;  // (only the first can leave: the others ask the same)
                out.push_back(w);
            }
            return true;
        }
        const bool onIt = t.known && (t.reads.size() == 1 || s.stem == "fitst") && st.count(t.reads[0]) != 0 && st.at(t.reads[0]) == Is;
        if (!onIt) {
            out.push_back(s);
            return true;
        }
        if (classItself != nullptr && s.stem == "objcls") return true;  // (it is)
        if (classItself != nullptr && s.stem == "mkbox") {
            s.slot = -1;  // (none to ask)
            out.push_back(s);
            return true;
        }
        if (isValueRead(s.stem)) {
            const Reg* const f = valueFieldOf(s);
            if (f == nullptr || s.defs.size() != 1) return no("a field not known");
            out.push_back(moved(s.defs[0], *f));
        } else if (s.stem == "keepl" && plan == nullptr) {
            return true;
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
                w.stem = std::string("dst") + kind;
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
            changing(p->from);
            flow.changed(p->at);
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
    bool together = false;  // the values made in several places (runTogether)
    // Kept in registers in its variables too, or left as it is: a Float4 or the like, the ones that meet in a variable looked at together after.
    bool runInVariable() {
        if (!findParts()) return false;
        inVariable = true;
        return tryOnce();
    }
    // Those made at `others` too, all in the same registers.
    bool runTogether(const std::vector<Maker>& others) {
        makers.insert(makers.end(), others.begin(), others.end());
        together = true;
        return runInVariable();
    }
    bool run() {
        if (!findParts()) return false;
        static const bool places = std::getenv("WW_VALUES_IN_PLACES") != nullptr;
        if (plan == nullptr && !places) {
            inVariable = true;
            if (tryOnce()) return true;
            if (!metPlace) return false;
            static const bool traced = std::getenv("WW_TRACE_OBJECTS") != nullptr;
            if (traced) std::fprintf(stderr, "object not kept in its variable at %s @%u: %s\n", r.name.c_str(), at(ins).at, why.c_str());
            inVariable = false;
            why.clear();
            madeAt.clear();
        }
        return tryOnce();
    }
    bool tryOnce() {
        many = r.ins.size();
        const size_t rounds = r.perRound.size();
        before.clear();
        for (int round = 0; round < 8; round++) {
            if (follow()) {
                if (unplaceStale()) continue;
                if (rewrite()) return true;
            }
            if (!split() || (inVariable && metPlace && !placed.empty())) break;
            why.clear();
        }
        for (size_t i = many; i < r.ins.size(); i++) flow.changed(static_cast<int>(i));
        r.ins.resize(many);
        r.perRound.resize(rounds);
        for (auto& [i, x] : before) r.ins[static_cast<size_t>(i)] = std::move(x), flow.changed(i);
        before.clear();
        splits = 0;
        copies = 0;
        placed.clear();
        return no("made on too many ways");
    }
};

}  // namespace

bool slotsOf(const Step& s, std::vector<int>& reads, std::vector<int>& writes) {
    const Touch t = touches(s);
    reads.assign(t.reads.begin(), t.reads.end());
    writes.assign(t.writes.begin(), t.writes.end());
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
    static const bool redo = std::getenv("WW_TRACE_REDONE") != nullptr;
    for (const Instruction& x : r.ins) {
        if (!redo || !x.known) continue;
        std::map<Reg, std::string> made;
        for (const Step& s : x.steps) {
            for (const int e : {s.exit, s.jumpExit})
                if (e >= 0 && x.exits[static_cast<size_t>(e)].at == x.at && x.exits[static_cast<size_t>(e)].toEntry < 0)
                    for (const Step& w : x.exits[static_cast<size_t>(e)].stores)
                        for (const Reg& u : w.uses)
                            if (made.count(u) != 0) std::fprintf(stderr, "redone with what it wrote: %s %u, %s then %s, register %d\n", r.name.c_str(), x.at, made[u].c_str(), s.stem.c_str(), u.slot);
            for (const Reg& d : s.defs)
                if (s.stem != "loadi" && s.stem != "loadf") made[d] = s.stem;
        }
    }
    for (Instruction& x : r.ins) {
        if (!x.known) continue;
        Many<Step> steps;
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

// The Float4s, Float2s and masks a region makes (0.9.50408), before any other object: each kept in a register, the variable it is given to too; then
// those that meet others in a variable, `out = out + more` in a loop, in one register together, the VM's value of it loaded where it comes in.
// What is left is made, or put in its variable's place, as any value (keepInRegisters). WW_VALUES_APART=1: none so.
static int keepTogether(Region& r, Flow& flow, int& own) {
    static const bool traced = std::getenv("WW_TRACE_OBJECTS") != nullptr;
    struct Left {
        int ins, making;
        const void* cls;
        std::set<int> met;
    };
    std::vector<Left> left;
    int kept = 0, making = 0;
    auto whole = [&](const Step& s) { return s.stem == "mkbox" && s.slot < 0 && reinterpret_cast<const ObjClass*>(static_cast<intptr_t>(s.ki))->several != 0; };
    auto stepOf = [&](const Left& l) {
        const Many<Step>& steps = r.ins[static_cast<size_t>(l.ins)].steps;
        for (size_t k = 0; k < steps.size(); k++)
            if (steps[k].making == l.making) return static_cast<int>(k);
        return -1;
    };
    int none = 0;
    for (int i = 0; i < static_cast<int>(r.ins.size()); i++) {
        for (int k = 0; k < static_cast<int>(r.ins[static_cast<size_t>(i)].steps.size()); k++) {
            if (!r.ins[static_cast<size_t>(i)].known) break;
            Step& s = r.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)];
            if (!whole(s) || s.making != 0) continue;
            s.making = ++making;
            const void* const cls = reinterpret_cast<const void*>(static_cast<intptr_t>(s.ki));
            Making m(r, flow, i, k, own, none);
            own -= 64;
            if (m.runInVariable()) kept++;
            else left.push_back(Left{i, making, cls, std::move(m.met)});
        }
    }
    // Those with a slot in common where they meet: one after another, each with every one it is joined to.
    std::vector<bool> done(left.size(), false);
    for (size_t a = 0; a < left.size(); a++) {
        if (done[a]) continue;
        done[a] = true;
        std::vector<size_t> group{a};
        std::set<int> slots = left[a].met;
        for (bool more = true; more;) {
            more = false;
            for (size_t b = 0; b < left.size(); b++) {
                if (done[b] || left[b].cls != left[a].cls) continue;
                if (std::none_of(left[b].met.begin(), left[b].met.end(), [&](int slot) { return slots.count(slot) != 0; })) continue;
                done[b] = true;
                group.push_back(b);
                slots.insert(left[b].met.begin(), left[b].met.end());
                more = true;
            }
        }
        std::vector<Making::Maker> others;
        const int first = stepOf(left[a]);
        for (size_t g = 1; g < group.size(); g++) {
            const Left& l = left[group[g]];
            const int k = stepOf(l);
            if (k >= 0) others.push_back(Making::Maker{l.ins, k, static_cast<int>(r.ins[static_cast<size_t>(l.ins)].steps[static_cast<size_t>(k)].slot2)});
        }
        if (first < 0) continue;
        Making m(r, flow, left[a].ins, first, own, none);
        own -= 64;
        const bool all = m.runTogether(others);
        if (all) kept += static_cast<int>(group.size());
        if (traced) {
            std::fprintf(stderr, "%zu values together %s at %s:", group.size(), all ? "in a register" : "left", r.name.c_str());
            for (const size_t g : group) std::fprintf(stderr, " %u", r.ins[static_cast<size_t>(left[g].ins)].at);
            std::fprintf(stderr, ", slots");
            for (const int slot : slots) std::fprintf(stderr, " %d", slot);
            std::fprintf(stderr, "%s%s\n", all ? "" : ": ", all ? "" : m.why.c_str());
        }
    }
    return kept;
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
    Flow flow(r);
    int own = -5000000;  // (below the first tier's own registers, above those of the first body put in place)
    int cell = kRegionKeptMaking;
    static const bool together = std::getenv("WW_VALUES_APART") == nullptr && std::getenv("WW_VALUES_IN_PLACES") == nullptr;
    if (together) kept += keepTogether(r, flow, own);
    for (int i = 0; i < static_cast<int>(r.ins.size()); i++) {
        for (int k = 0; k < static_cast<int>(r.ins[static_cast<size_t>(i)].steps.size()); k++) {
            static const bool valuesToo = [] {  // (WW_ESCAPE_VALUES=0: values made in a box kept as they were, 0.9.50277)
                const char* asked = std::getenv("WW_ESCAPE_VALUES");
                return asked == nullptr || std::string(asked) != "0";
            }();
            const std::string& stem = r.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)].stem;
            if (!r.ins[static_cast<size_t>(i)].known || (stem != "mkobj" && !(valuesToo && Making::isValueMaking(r.ins[static_cast<size_t>(i)].steps[static_cast<size_t>(k)])))) continue;
            // (The instruction's other steps after a step that always goes elsewhere: none here.)
            int next = cell;
            Making m(r, flow, i, k, own, next);
            own -= 64;
            bool inlined = false;  // (0.9.50277: a value of a value type copied into it, boxiv: made)
            if (m.plan != nullptr)
                for (const ObjectPlan::Argument& a : m.plan->arguments) inlined = inlined || a.inlined != nullptr || a.asByte;
            const bool done = inlined ? m.no("a value or a bool kept inside it") : next <= kRegionKept ? m.run() : m.no("more values kept than a region may");
            if (done) cell = next;
            if (traced) std::fprintf(stderr, "object %s at %s %u%s%s\n", done ? "in registers" : "made", r.name.c_str(), r.ins[static_cast<size_t>(i)].at, done ? (m.splits > 0 ? ", made on ways where it meets others" : "") : ": ", m.why.c_str());
            if (done) kept++;
        }
    }
    return kept;
}

}  // namespace ww::native::ssa
