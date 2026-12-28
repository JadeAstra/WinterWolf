#include <cmath>
#include <array>
// The steps native code writes itself on ARM64 (emitter plan part 5): each a function writing a
// step's instructions, or its commonest case and a call of the step's C++ (steps.cpp) for the
// rest; a step not here is a call of its C++ alone. The conventions: the frame in x28; i0 to i23
// in x19 to x27 (kept by calls), then x0 to x14; a comparison's answer in i9 (x0); floats f0 to
// f27 in d8 to d15 (their low halves kept by calls), d0 to d7, d16 to d27; x15, x16, x17 and v28
// to v31 free for a step's own work (x15 for addresses a load or store cannot hold); x18 the
// platform's, never touched; x29 the way in's frame, kept; lr changed by a call, the way back read
// from sp + kWayBackAt. A step leaves every register it does not write as it found it, and the
// flags are nobody's between steps. sp is never moved: a call of C++ finds it on 16.
//
// Each step does what its C++ does, to the bit: the check (ww --native-check) runs every one beside
// its C++, for registers in every place, and compares all the registers, slots and objects after.

#include <cstddef>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string>

#include "native.h"
#include "layout.h"
#include "arm64.h"

namespace ww::native {

namespace {

using namespace arm64;
namespace Lay = layout;

constexpr Reg kBase = x28;
constexpr Reg kInts[kIntRegisterCount] = {x19, x20, x21, x22, x23, x24, x25, x26, x27, x0, x1, x2,
                                          x3,  x4,  x5,  x6,  x7,  x8,  x9,  x10, x11, x12, x13, x14};
constexpr int kKeptInts = 9;  // i0 to i8: kept by the platform's calls
constexpr Reg kFlag = x0;     // i9
constexpr Reg kAddr = x15, kScratch = x16, kScratch2 = x17;
constexpr uint8_t kFloats[kFloatRegisterCount] = {8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27};
constexpr int kKeptFloats = 8;  // f0 to f7: their low halves kept by calls
constexpr VReg kF1 = v(31), kF2 = v(30);  // (v28 and v29 free too)
static_assert(kInts[9] == kFlag, "the comparisons' answer is i9");

Reg I(const Step& st, int k) { return kInts[st.regs[k]]; }
VReg F(const Step& st, int k) { return v(kFloats[st.regs[k]]); }
VReg fv(int n) { return v(kFloats[n]); }

// ---- Places ----

// A place `off` bytes from `base` for an access of `size` bytes: the instruction's own where it can
// hold it, else through kAddr.
Mem placeAt(Encoder& e, Reg base, int64_t off, int size) {
    if ((off >= 0 && off % size == 0 && off / size < 4096) || (off >= -256 && off < 256)) return at(base, static_cast<int32_t>(off));
    e.movImm(kAddr, off);
    return at(base, kAddr, 0);
}
// For a pair of 8-byte registers (stp, ldp: -512 to 504 on 8).
Mem pairAt(Encoder& e, Reg base, int64_t off) {
    if (off >= -512 && off <= 504 && off % 8 == 0) return at(base, static_cast<int32_t>(off));
    if (!e.addImm(Encoder::Add, kAddr, base, off)) {
        e.movImm(kAddr, off);
        e.alu(Encoder::Add, kAddr, base, kAddr);
    }
    return at(kAddr, 0);
}
// kAddr made `base + off`.
void addressOf(Encoder& e, Reg d, Reg base, int64_t off) {
    if (off == 0) {
        e.mov(d, base);
        return;
    }
    if (e.addImm(Encoder::Add, d, base, off)) return;
    if (off < 0 && e.addImm(Encoder::Sub, d, base, -off)) return;
    // (Through kAddr where `d` is `base`: the base itself moved, as a native call moves x28 past its
    // caller's context, more than 4095 bytes on where the caller's frame is large; 2026-11-29, found
    // by tools/fuzz/fuzz.ww --calls under QEMU, x28 made twice the offset.)
    const Reg t = d == base ? kAddr : d;
    if (t == base) throw std::runtime_error("native code: an address made from kAddr into itself");
    e.movImm(t, off);
    e.alu(Encoder::Add, d, base, t);
}
int64_t slotOffset(int64_t slot, int part = 0) {
    if (slot < 0) throw std::runtime_error("native code: a slot before the frame");
    return slot * 16 + part;
}
int64_t contextOffset(const EmitPlace& p, size_t offset) {
    if (p.contextSlot < 0) throw std::runtime_error("native code: a region with no room for its context");
    return p.contextSlot * 16 + static_cast<int64_t>(offset);
}

// A slot written whole, its kind and payload in one store (as x64's storeSlot).
void storeSlot(Encoder& e, int64_t slot, uint8_t kind, Reg payload) {
    e.movz(kScratch2, kind, 0);
    e.storePair(pairAt(e, kBase, slotOffset(slot)), kScratch2, payload);
}
void storeFloatSlot(Encoder& e, int64_t slot, VReg f) {
    e.fmovToX(kScratch, f);
    storeSlot(e, slot, Lay::kKindFloat, kScratch);
}

using Enc = Encoder;
#define STEP(name) bool name(Encoder& e, const Step& st, const EmitPlace& p)

// A step done by its C++ function (below): what an emitted step does where it does not do the work.
void callStep(Encoder& e, const Step& st, const EmitPlace& p);
// The same at a label of a step that has done what it does most often: out of the way (cold, 0.10.00002). A few hundred bytes, the
// registers laid out and taken back, in the middle of the code before: a step's fields and lists read by checks were ten times the code
// that ran, more than what the processor keeps at hand (Frostfang's physics on a core with 256 KB of second cache: a third of its time).
// WW_SLOW_INLINE=1: as before.
void slowPart(Encoder& e, int slow, const Step& st, const EmitPlace& p) {
    static const bool inPlace = std::getenv("WW_SLOW_INLINE") != nullptr;
    e.jump(next());
    if (!inPlace) e.cold();
    e.bind(slow);
    callStep(e, st, p);
    if (!inPlace) e.jump(next());
}

// A slot's place (its payload 8 bytes on) for an access of `size` bytes; a word of the context.
Mem slotAt(Encoder& e, int64_t slot, int part, int size) { return placeAt(e, kBase, slotOffset(slot, part), size); }
Mem ctxAt(Encoder& e, const EmitPlace& p, size_t offset, int size = 8) { return placeAt(e, kBase, contextOffset(p, offset), size); }
// Whether add and sub take `v` as their immediate (12 bits, or 12 shifted 12).
bool addable(int64_t v) { return (v >= 0 && v < 4096) || (v > 0 && (v & 0xFFF) == 0 && (v >> 12) < 4096); }
// cmp a, k: for any condition (unsigned ones too).
void cmpK(Encoder& e, Reg a, int64_t k) {
    if (e.addImm(Enc::Subs, zr, a, k)) return;
    e.movImm(kScratch2, k);
    e.cmp(a, kScratch2);
}
// cmp a, k for the signed conditions and EQ, NE alone: cmn where -k is an immediate.
void cmpKs(Encoder& e, Reg a, int64_t k) {
    if (k < 0 && k != INT64_MIN && addable(-k)) {
        e.addImm(Enc::Adds, zr, a, -k);
        return;
    }
    cmpK(e, a, k);
}
// d = n + k, wrapping.
void addK(Encoder& e, Reg d, Reg n, int64_t k) {
    if (e.addImm(Enc::Add, d, n, k)) return;
    if (k < 0 && k != INT64_MIN && e.addImm(Enc::Sub, d, n, -k)) return;
    e.movImm(kScratch, k);
    e.alu(Enc::Add, d, n, kScratch);
}
// The kind byte of a slot, into r.
void kindOf(Encoder& e, Reg r, int64_t slot) { e.loadByte(r, slotAt(e, slot, 0, 1)); }

// The VM's flag: leaving where it is set (a collection, or a thread waiting on this one).
void attention(Encoder& e, const EmitPlace& p) {
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, attention)));
    e.loadByte(kScratch, at(kScratch));
    e.cbnz(kScratch, exit(), true);
}

// A float constant into d: fmov's immediate where it holds it, movi for +0.0, else read from the
// region's constants.
void loadFK(Encoder& e, VReg d, double k) {
    uint64_t bits;
    std::memcpy(&bits, &k, 8);
    uint8_t imm = 0;
    if (bits == 0) e.zeroV(d);
    else if (floatImmediate(k, &imm)) e.fmovImm(d, imm);
    else e.loadDK(d, k);
}

// ---- Whole numbers ----

STEP(setik) { (void)p; e.movImm(I(st, 0), st.ki); return true; }
STEP(deci) { (void)p; e.addImm(Enc::Sub, I(st, 0), I(st, 0), 1); return true; }
STEP(movi) {
    (void)p;
    if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    return true;
}
STEP(addwi) { (void)p; e.alu(Enc::Add, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(addwik) { (void)p; addK(e, I(st, 0), I(st, 0), st.ki); return true; }

// a op= v (adds or subs) in a's own register, checked: on an overflow, undone out of the way
// (cold), so that the VM finds a as it was, and left for it. Exact: the wrapped answer less (more)
// v is a.
void inPlaceChecked(Encoder& e, Enc::Alu op, Reg a, Reg v) {
    const int undo = e.label();
    e.alu(op, a, a, v);
    e.jump(VS, local(undo));
    e.jump(next());
    e.cold();
    e.bind(undo);
    e.alu(op == Enc::Adds ? Enc::Sub : Enc::Add, a, a, v);
    e.jump(exit());
}
void inPlaceCheckedK(Encoder& e, Enc::Alu op, Reg a, int64_t k) {
    const int undo = e.label();
    e.addImm(op, a, a, k);
    e.jump(VS, local(undo));
    e.jump(next());
    e.cold();
    e.bind(undo);
    e.addImm(op == Enc::Adds ? Enc::Sub : Enc::Add, a, a, k);
    e.jump(exit());
}

// The checked steps, as x86-64's (part 4): where the answer's register is none of the operands',
// the answer is written there and then the overflow leaves for the VM (writesBeforeLeaving); where
// it is an operand's, an add or a sub is undone out of the way, else worked out in x16 and moved
// once it has not overflowed.
template <Enc::Alu op>
bool checked3(Encoder& e, const Step& st) {
    const Reg a = I(st, 0), b = I(st, 1), c = I(st, 2);
    if (st.proven) {
        e.alu(op, a, b, c);
        return true;
    }
    if (a != b && a != c) {
        e.alu(op, a, b, c);
        e.jump(VS, exit());
        return true;
    }
    if (a == b && a != c) {
        inPlaceChecked(e, op, a, c);
        return false;
    }
    if (op == Enc::Adds && a == c && a != b) {  // a = b + a
        inPlaceChecked(e, op, a, b);
        return false;
    }
    e.alu(op, kScratch, b, c);
    e.jump(VS, exit());
    e.mov(a, kScratch);
    return true;
}
STEP(addi) { (void)p; return checked3<Enc::Adds>(e, st); }
STEP(subi) { (void)p; return checked3<Enc::Subs>(e, st); }
// d = n * m, out where it overflows: the high half of the product (smulh) not the low half's sign.
void mulChecked(Encoder& e, Reg d, Reg n, Reg m) {
    e.smulh(kScratch2, n, m);
    e.mul(d, n, m);
    e.alu(Enc::Subs, zr, kScratch2, d, 2, 63);  // cmp hi, lo asr 63
    e.jump(NE, exit());
}
STEP(muli) {
    (void)p;
    const Reg a = I(st, 0), b = I(st, 1), c = I(st, 2);
    if (st.proven) {
        e.mul(a, b, c);
        return true;
    }
    if (a != b && a != c) {
        mulChecked(e, a, b, c);
        return true;
    }
    mulChecked(e, kScratch, b, c);
    e.mov(a, kScratch);
    return true;
}
// a = b op K (addik, subik), K op b (addikr, subikr).
template <Enc::Alu op>
bool checkedK(Encoder& e, const Step& st, bool reversed) {
    const Reg a = I(st, 0), b = I(st, 1);
    const int64_t k = st.ki;
    if (reversed && op == Enc::Subs) {  // a = K - b
        e.movImm(kScratch, k);
        if (a != b) {
            e.alu(Enc::Subs, a, kScratch, b);
            e.jump(VS, exit());
            return true;
        }
        e.alu(Enc::Subs, kScratch, kScratch, b);
        e.jump(VS, exit());
        e.mov(a, kScratch);
        return true;
    }
    // b + K or b - K: by an immediate where K or -K is one (an add of -K is a sub of K, and
    // overflows where it does).
    Enc::Alu useOp = op;
    int64_t useK = k;
    if (!addable(k) && k < 0 && k != INT64_MIN && addable(-k)) useOp = op == Enc::Adds ? Enc::Subs : Enc::Adds, useK = -k;
    if (addable(useK)) {
        if (a == b) {
            inPlaceCheckedK(e, useOp, a, useK);
            return false;
        }
        e.addImm(useOp, a, b, useK);
        e.jump(VS, exit());
        return true;
    }
    e.movImm(kScratch2, k);
    if (a == b) {
        inPlaceChecked(e, op, a, kScratch2);
        return false;
    }
    e.alu(op, a, b, kScratch2);
    e.jump(VS, exit());
    return true;
}
STEP(addik) { (void)p; return checkedK<Enc::Adds>(e, st, false); }
STEP(addikr) { (void)p; return checkedK<Enc::Adds>(e, st, true); }
STEP(subik) { (void)p; return checkedK<Enc::Subs>(e, st, false); }
STEP(subikr) { (void)p; return checkedK<Enc::Subs>(e, st, true); }
STEP(mulik) {
    (void)p;
    const Reg a = I(st, 0), b = I(st, 1);
    e.movImm(kScratch, st.ki);
    if (a != b) {
        e.smulh(kScratch2, b, kScratch);
        e.mul(a, b, kScratch);
        e.alu(Enc::Subs, zr, kScratch2, a, 2, 63);
        e.jump(NE, exit());
        return true;
    }
    e.smulh(kScratch2, b, kScratch);
    e.mul(kScratch, b, kScratch);
    e.alu(Enc::Subs, zr, kScratch2, kScratch, 2, 63);
    e.jump(NE, exit());
    e.mov(a, kScratch);
    return true;
}
STEP(mulikr) { return mulik(e, st, p); }
STEP(inci) {
    (void)p;
    inPlaceCheckedK(e, Enc::Adds, I(st, 0), 1);
    return false;
}

// a = a / b, a % b (the region has checked b is neither 0 nor -1: chkdivi), truncating as the VM.
STEP(divi) { (void)p; e.sdiv(I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(modi) {
    (void)p;
    e.sdiv(kScratch, I(st, 0), I(st, 1));
    e.msub(I(st, 0), kScratch, I(st, 1), I(st, 0));
    return true;
}
STEP(divik) {
    (void)p;
    e.movImm(kScratch, st.ki);
    e.sdiv(I(st, 0), I(st, 1), kScratch);
    return true;
}
STEP(modik) {
    (void)p;
    e.movImm(kScratch, st.ki);
    e.sdiv(kScratch2, I(st, 1), kScratch);
    e.msub(I(st, 0), kScratch2, kScratch, I(st, 1));
    return true;
}
STEP(andi) { (void)p; e.alu(Enc::And, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(ori) { (void)p; e.alu(Enc::Orr, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(xori) { (void)p; e.alu(Enc::Eor, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(waddi) { (void)p; e.alu(Enc::Add, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(wsubi) { (void)p; e.alu(Enc::Sub, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(wmuli) { (void)p; e.mul(I(st, 0), I(st, 0), I(st, 1)); return true; }
// Shifts by b & 63, as x86's and the VM's.
STEP(shli) { (void)p; e.shiftBy(Enc::Lsl, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(shri) { (void)p; e.shiftBy(Enc::Asr, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(ushri) { (void)p; e.shiftBy(Enc::Lsr, I(st, 0), I(st, 0), I(st, 1)); return true; }
STEP(negi) {
    (void)p;
    e.negs(kScratch, I(st, 1));
    e.jump(VS, exit());
    e.mov(I(st, 0), kScratch);
    return true;
}
STEP(wnegi) { (void)p; e.negs(I(st, 0), I(st, 1)); return true; }
STEP(pickltk) { (void)p; cmpKs(e, I(st, 2), st.ki); e.csel(LT, I(st, 0), I(st, 1), I(st, 0)); return true; }
STEP(pickeqk) { (void)p; cmpKs(e, I(st, 2), st.ki); e.csel(EQ, I(st, 0), I(st, 1), I(st, 0)); return true; }
STEP(mini) {
    (void)p;
    e.cmp(I(st, 1), I(st, 0));
    e.csel(LT, I(st, 0), I(st, 1), I(st, 0));
    return true;
}
STEP(maxi) {
    (void)p;
    e.cmp(I(st, 1), I(st, 0));
    e.csel(GT, I(st, 0), I(st, 1), I(st, 0));
    return true;
}
// a = b op K, as a logical immediate where K is one.
template <Enc::Alu op>
bool logicK(Encoder& e, const Step& st) {
    if (e.logicImm(op, I(st, 0), I(st, 1), static_cast<uint64_t>(st.ki))) return true;
    e.movImm(kScratch, st.ki);
    e.alu(op, I(st, 0), I(st, 1), kScratch);
    return true;
}
STEP(andik) { (void)p; return logicK<Enc::And>(e, st); }
STEP(orik) { (void)p; return logicK<Enc::Orr>(e, st); }
STEP(xorik) { (void)p; return logicK<Enc::Eor>(e, st); }
STEP(waddik) { (void)p; addK(e, I(st, 0), I(st, 1), st.ki); return true; }
STEP(wsubik) {
    (void)p;
    if (st.ki == INT64_MIN) {
        e.movImm(kScratch, st.ki);
        e.alu(Enc::Sub, I(st, 0), I(st, 1), kScratch);
        return true;
    }
    addK(e, I(st, 0), I(st, 1), -st.ki);
    return true;
}
STEP(wmulik) {
    (void)p;
    e.movImm(kScratch, st.ki);
    e.mul(I(st, 0), I(st, 1), kScratch);
    return true;
}
template <Enc::Shift op>
bool shiftK(Encoder& e, const Step& st, int64_t k) {
    if ((k & 63) != 0) e.shiftImm(op, I(st, 0), I(st, 1), static_cast<int>(k & 63));
    else if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    return true;
}
STEP(shlik) { (void)p; return shiftK<Enc::Lsl>(e, st, st.ki); }
STEP(shrik) { (void)p; return shiftK<Enc::Asr>(e, st, st.ki); }
STEP(ushrik) { (void)p; return shiftK<Enc::Lsr>(e, st, st.ki); }
STEP(ushr32) { (void)p; return shiftK<Enc::Lsr>(e, st, 32); }

// ---- Checks of one int ----

STEP(chkdivi) {  // out where a is 0 or -1
    (void)p;
    e.addImm(Enc::Add, kScratch, I(st, 0), 1);
    e.addImm(Enc::Subs, zr, kScratch, 1);
    e.jump(LS, exit());
    return true;
}
STEP(chkshift) {
    (void)p;
    e.addImm(Enc::Subs, zr, I(st, 0), 63);
    e.jump(HI, exit());
    return true;
}
STEP(chkbyte) {
    (void)p;
    e.addImm(Enc::Subs, zr, I(st, 0), 255);
    e.jump(HI, exit());
    return true;
}
STEP(absi) {
    (void)p;
    e.negs(kScratch, I(st, 0));
    e.jump(VS, exit());
    e.csel(PL, I(st, 0), kScratch, I(st, 0));
    return true;
}
// A range's count (rcnt...): from `from` to `to`, at most INT64_MAX, 0 where it is empty.
void rangeCount(Encoder& e, Reg c, Reg s, bool ascending, bool inclusive) {
    const Reg hi = ascending ? c : s, lo = ascending ? s : c;
    e.alu(Enc::Sub, kScratch, hi, lo);
    if (inclusive) e.addImm(Enc::Add, kScratch, kScratch, 1);
    e.movImm(kScratch2, INT64_MAX);
    e.cmp(kScratch, kScratch2);
    e.csel(HI, kScratch, kScratch2, kScratch);
    e.cmp(c, s);
    e.csel(ascending ? LT : GT, c, zr, kScratch);
}
STEP(rcntae) { (void)p; rangeCount(e, I(st, 0), I(st, 1), true, false); return true; }
STEP(rcntai) { (void)p; rangeCount(e, I(st, 0), I(st, 1), true, true); return true; }
STEP(rcntde) { (void)p; rangeCount(e, I(st, 0), I(st, 1), false, false); return true; }
STEP(rcntdi) { (void)p; rangeCount(e, I(st, 0), I(st, 1), false, true); return true; }

// ---- Jumps and comparisons ----

template <Cond c>
bool jumpII(Encoder& e, const Step& st) {
    e.cmp(I(st, 0), I(st, 1));
    e.jump(c, region(st.jump));
    return true;
}
template <Cond c>
bool jumpIK(Encoder& e, const Step& st) {
    cmpKs(e, I(st, 0), st.ki);
    e.jump(c, region(st.jump));
    return true;
}
STEP(jgeii) { (void)p; return jumpII<GE>(e, st); }
STEP(jneii) { (void)p; return jumpII<NE>(e, st); }
STEP(jnltii) { (void)p; return jumpII<GE>(e, st); }
STEP(jnleii) { (void)p; return jumpII<GT>(e, st); }
STEP(jngtii) { (void)p; return jumpII<LE>(e, st); }
STEP(jngeii) { (void)p; return jumpII<LT>(e, st); }
STEP(jneqii) { (void)p; return jumpII<NE>(e, st); }
STEP(jeqii) { (void)p; return jumpII<EQ>(e, st); }
STEP(jnltik) { (void)p; return jumpIK<GE>(e, st); }
STEP(jnleik) { (void)p; return jumpIK<GT>(e, st); }
STEP(jngtik) { (void)p; return jumpIK<LE>(e, st); }
STEP(jngeik) { (void)p; return jumpIK<LT>(e, st); }
STEP(jneqik) { (void)p; return jumpIK<NE>(e, st); }
STEP(jeqik) { (void)p; return jumpIK<EQ>(e, st); }
// A loop's end with its test (part 4): out where the VM's flag is set, then back into the loop
// where the comparison holds, on past it where not.
template <Cond c>
bool loopII(Encoder& e, const Step& st, const EmitPlace& p) {
    attention(e, p);
    e.cmp(I(st, 0), I(st, 1));
    e.jump(c, region(st.jump));
    return true;
}
template <Cond c>
bool loopIK(Encoder& e, const Step& st, const EmitPlace& p) {
    attention(e, p);
    cmpKs(e, I(st, 0), st.ki);
    e.jump(c, region(st.jump));
    return true;
}
STEP(loopltii) { return loopII<LT>(e, st, p); }
STEP(loopleii) { return loopII<LE>(e, st, p); }
STEP(loopgtii) { return loopII<GT>(e, st, p); }
STEP(loopgeii) { return loopII<GE>(e, st, p); }
STEP(loopeqii) { return loopII<EQ>(e, st, p); }
STEP(loopneii) { return loopII<NE>(e, st, p); }
STEP(loopltik) { return loopIK<LT>(e, st, p); }
STEP(loopleik) { return loopIK<LE>(e, st, p); }
STEP(loopgtik) { return loopIK<GT>(e, st, p); }
STEP(loopgeik) { return loopIK<GE>(e, st, p); }
STEP(loopeqik) { return loopIK<EQ>(e, st, p); }
STEP(loopneik) { return loopIK<NE>(e, st, p); }

// i9 = whether the comparison holds.
template <Cond c>
bool compareII(Encoder& e, const Step& st) {
    e.cmp(I(st, 0), I(st, 1));
    e.cset(c, kFlag);
    return true;
}
template <Cond c>
bool compareIK(Encoder& e, const Step& st) {
    cmpKs(e, I(st, 0), st.ki);
    e.cset(c, kFlag);
    return true;
}
STEP(ltii) { (void)p; return compareII<LT>(e, st); }
STEP(leii) { (void)p; return compareII<LE>(e, st); }
STEP(gtii) { (void)p; return compareII<GT>(e, st); }
STEP(geii) { (void)p; return compareII<GE>(e, st); }
STEP(eqii) { (void)p; return compareII<EQ>(e, st); }
STEP(ltik) { (void)p; return compareIK<LT>(e, st); }
STEP(leik) { (void)p; return compareIK<LE>(e, st); }
STEP(gtik) { (void)p; return compareIK<GT>(e, st); }
STEP(geik) { (void)p; return compareIK<GE>(e, st); }
STEP(eqik) { (void)p; return compareIK<EQ>(e, st); }

STEP(jfalse) {
    (void)p;
    e.cbz(kFlag, region(st.jump));
    return true;
}
STEP(jtrue) {
    (void)p;
    e.cbnz(kFlag, region(st.jump));
    return true;
}
STEP(notflag) {
    (void)p, (void)st;
    e.addImm(Enc::Subs, zr, kFlag, 0);
    e.cset(EQ, kFlag);
    return true;
}
STEP(noflag) {
    (void)p, (void)st;
    e.movz(kFlag, 0, 0);
    return true;
}
STEP(isnull) {
    (void)p;
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindNull);
    e.cset(EQ, kFlag);
    return true;
}
// IDENTICAL of two objects: as steps_x64.cpp's.
STEP(sameobj) {
    (void)p;
    for (const int64_t slot : {static_cast<int64_t>(st.slot), static_cast<int64_t>(st.slot2)}) {
        const int fine = e.label();
        kindOf(e, kScratch, slot);
        cmpK(e, kScratch, Lay::kKindNull);
        e.jump(EQ, local(fine));
        cmpK(e, kScratch, Lay::kKindObj);
        e.jump(NE, exit());
        e.load(kScratch, slotAt(e, slot, 8, 8));
        e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
        cmpK(e, kScratch2, Lay::kTypeString);
        e.jump(EQ, exit());
        cmpK(e, kScratch2, Lay::kTypeValue);
        e.jump(EQ, exit());
        e.bind(fine);
    }
    const int done = e.label(), nulls = e.label();
    e.movz(kFlag, 0, 0);
    kindOf(e, kScratch, st.slot);
    cmpK(e, kScratch, Lay::kKindNull);
    e.jump(EQ, local(nulls));
    kindOf(e, kScratch, st.slot2);
    cmpK(e, kScratch, Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.load(kScratch2, slotAt(e, st.slot2, 8, 8));
    e.cmp(kScratch, kScratch2);
    e.cset(EQ, kFlag);
    e.jump(local(done));
    e.bind(nulls);
    kindOf(e, kScratch, st.slot2);
    cmpK(e, kScratch, Lay::kKindNull);
    e.cset(EQ, kFlag);
    e.bind(done);
    return true;
}
// `x == y` of an enum's entries, the enum with no == of its own: as steps.cpp's isent. (kFlag, the answer, holds
// the class until then; kAddr only between places read, which may take it.)
STEP(isent) {
    (void)p;
    const int done = e.label(), none = e.label();
    kindOf(e, kScratch, st.slot2);
    cmpK(e, kScratch, Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch2, slotAt(e, st.slot2, 8, 8));
    e.loadByte(kScratch, at(kScratch2, Lay::kObjType));
    cmpK(e, kScratch, Lay::kTypeInstance);
    e.jump(NE, exit());
    e.load(kScratch, at(kScratch2, Lay::kInstClass));
    e.movImm(kFlag, st.ret);
    e.cmp(kScratch, kFlag);
    e.jump(NE, exit());
    kindOf(e, kScratch, st.slot);
    cmpK(e, kScratch, Lay::kKindNull);
    e.jump(EQ, local(none));
    cmpK(e, kScratch, Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kAddr, at(kScratch, Lay::kObjType));
    cmpK(e, kAddr, Lay::kTypeInstance);
    e.jump(NE, exit());
    e.load(kAddr, at(kScratch, Lay::kInstClass));
    e.cmp(kAddr, kFlag);
    e.jump(NE, exit());
    e.cmp(kScratch, kScratch2);
    e.cset(EQ, kFlag);
    e.jump(local(done));
    e.bind(none);
    e.movz(kFlag, 0, 0);
    e.bind(done);
    return true;
}
STEP(loadflag) {
    (void)p;
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindBool);
    e.jump(NE, exit());
    e.loadByte(kScratch, slotAt(e, st.slot, 8, 1));
    e.addImm(Enc::Subs, zr, kScratch, 0);
    e.cset(NE, kFlag);
    return true;
}

// ---- Slots ----

STEP(storeby) { (void)p; storeSlot(e, st.slot, Lay::kKindByte, I(st, 0)); return true; }
STEP(storeb) {
    (void)p;
    e.addImm(Enc::Subs, zr, kFlag, 0);
    e.cset(NE, kScratch);
    storeSlot(e, st.slot, Lay::kKindBool, kScratch);
    return true;
}
STEP(nullslot) {
    (void)p;
    e.storePair(pairAt(e, kBase, slotOffset(st.slot)), zr, zr);
    return true;
}
STEP(setnull) { return nullslot(e, st, p); }
STEP(setobj) { (void)p; e.movImm(kScratch, st.ret); storeSlot(e, st.slot, Lay::kKindObj, kScratch); return true; }
STEP(poisonslot) {
    (void)p;
    e.movz(kScratch2, Lay::kKindUndefined, 0);
    e.storePair(pairAt(e, kBase, slotOffset(st.slot)), kScratch2, zr);
    return true;
}
STEP(copyslot) {
    (void)p;
    e.loadQ(kF2, slotAt(e, st.slot2, 0, 16));
    e.storeQ(slotAt(e, st.slot, 0, 16), kF2);
    return true;
}
STEP(chki) {
    (void)p;
    const int ok = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindInt);
    e.jump(EQ, local(ok));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindByte);
    e.jump(NE, exit());
    e.bind(ok);
    return true;
}
bool kindIs(Encoder& e, const Step& st, uint8_t kind) {
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, kind);
    e.jump(NE, exit());
    return true;
}
STEP(chkf) { (void)p; return kindIs(e, st, Lay::kKindFloat); }
STEP(chkint) { (void)p; return kindIs(e, st, Lay::kKindInt); }
STEP(chkbyk) { (void)p; return kindIs(e, st, Lay::kKindByte); }
// The object a whole number was read from checked to be no bytes: out where the slot holds bytes.
STEP(chklist) {
    (void)p;
    const int done = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kTypeBytes);
    e.jump(EQ, exit());
    e.bind(done);
    return true;
}
STEP(homesi) {
    e.store(ctxAt(e, p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16), I(st, 0));
    return true;
}
STEP(homeli) {
    e.load(I(st, 0), ctxAt(e, p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16));
    return true;
}
// Cell ww_slot = cell ww_slot2 (the SSA tier's move from one cell to another), through kF2 as copyslot.
STEP(homecopy) {
    for (size_t k = 0; k < 16; k += 8) {
        e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot2) * 16 + k));
        e.store(ctxAt(e, p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16 + k), kScratch);
    }
    return true;
}
// A call from native code to native code (emitter plan part 6), as steps_x64.cpp's ncall: the same
// checks, the function (or the object, of the class the region saw) and the arguments put in the
// callee's frame past the caller's context, the callee's context's words set, its code entered with
// its frame's slots in x28. A region goes back to where sp + kWayBackAt says (the way in keeps it
// there; a call of C++ inside changes lr): the callee is given room of its own below the caller's
// (sp less kCallRoom), where it goes back to after the call kept at its sp + kWayBackAt, and it
// gives where the VM goes on in x0. Its return, its leaving and the call that cannot be made as
// x86-64's. (Every register a region gives values is free here, in a way out's piece after its
// stores; x15 to x17 are the places' and the constants' own, as everywhere.)
constexpr int32_t kCallRoom = 176;
static_assert(kCallRoom % 16 == 0 && kWayBackAt + 8 <= kCallRoom, "a callee's room: on 16, its way back in it");
// The receiver of a method of a value type (CallInfo::valueClass, 2026-12-07), as steps_x64.cpp's valueReceiver: a Ref,
// none deep, to an item of a list holding the class's values or to a frame's place of the class; or a box of it. Else
// to `other`. (x1, x2 the receiver's payload, x3.)
void valueReceiver(Encoder& e, const CallInfo& c, int other) {
    const int ok = e.label(), notRef = e.label(), notList = e.label();
    e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
    e.load(x2, slotAt(e, c.f, 8, 8));
    e.load32(x1, slotAt(e, c.f, 0, 4));
    cmpK(e, x1, Lay::kKindRef);
    e.jump(NE, local(notRef));
    e.loadByte(x1, at(x2, Lay::kObjType));
    cmpK(e, x1, Lay::kTypeList);
    e.jump(NE, local(notList));
    e.load(x1, at(x2, Lay::kListPack));
    e.cbz(x1, local(other));
    e.loadByte(kScratch2, at(x1, Lay::kPackStore));
    cmpK(e, kScratch2, Lay::kStoreItems);
    e.jump(NE, local(other));
    e.load(x1, at(x1, Lay::kPackItemClass));
    e.cmp(x1, x3);
    e.jump(NE, local(other));
    e.jump(local(ok));
    e.bind(notList);
    e.load(x1, slotAt(e, c.f, 0, 8));  // (a frame's place: the whole Ref, its offset 0)
    cmpK(e, x1, Lay::kKindRef);
    e.jump(NE, local(other));
    e.loadByte(x1, at(x2, Lay::kObjType));
    cmpK(e, x1, Lay::kTypePlaces);
    e.jump(NE, local(other));
    e.load(x1, at(x2, Lay::kPlaceClass));
    e.cmp(x1, x3);
    e.jump(NE, local(other));
    e.jump(local(ok));
    e.bind(notRef);
    kindOf(e, x1, c.f);
    if (c.smallId != 0) {  // (a value kept in the value itself, as x86-64's valueReceiver)
        const int notSmall = e.label();
        cmpK(e, x1, Lay::kKindSmall);
        e.jump(NE, local(notSmall));
        e.load(x1, slotAt(e, c.f, 0, 8));
        e.shiftImm(Enc::Lsr, x1, x1, 32);
        cmpK(e, x1, static_cast<int64_t>(c.smallId));
        e.jump(NE, local(other));
        e.jump(local(ok));
        e.bind(notSmall);
        kindOf(e, x1, c.f);
    }
    cmpK(e, x1, Lay::kKindObj);
    e.jump(NE, local(other));
    e.loadByte(x1, at(x2, Lay::kObjType));
    cmpK(e, x1, Lay::kTypeValue);
    e.jump(NE, local(other));
    e.load(x1, at(x2, Lay::kPlaceClass));
    e.cmp(x1, x3);
    e.jump(NE, local(other));
    e.bind(ok);
}

// Each argument in a slot of the class its parameter's check asks (CallInfo::classes), as x86-64's argClasses. (x1, x3.)
void argClasses(Encoder& e, const CallInfo& c, int slow) {
    for (int k = 0; k < c.argc && k < kNativeCallArgs; k++) {
        if (c.classes[k] == nullptr && c.objTypes[k] == 0 && c.smalls[k] == 0) continue;
        const int fine = e.label();
        kindOf(e, x1, c.x[k]);
        if ((c.nullable & (1 << k)) != 0) {
            cmpK(e, x1, Lay::kKindNull);
            e.jump(EQ, local(fine));
        }
        if (c.smalls[k] != 0) {  // (a value kept in the value itself, as x86-64's argClasses)
            const int boxed = e.label();
            cmpK(e, x1, Lay::kKindSmall);
            e.jump(NE, local(boxed));
            e.load(x1, slotAt(e, c.x[k], 0, 8));
            e.shiftImm(Enc::Lsr, x1, x1, 32);
            cmpK(e, x1, static_cast<int64_t>(c.smalls[k]));
            e.jump(NE, local(slow));
            e.jump(local(fine));
            e.bind(boxed);  // (or in a box of its class)
            if (c.smallOf[k] == nullptr) {
                e.jump(local(slow));
            } else {
                cmpK(e, x1, Lay::kKindObj);
                e.jump(NE, local(slow));
                e.load(x3, slotAt(e, c.x[k], 8, 8));
                e.loadByte(x1, at(x3, Lay::kObjType));
                cmpK(e, x1, Lay::kTypeValue);
                e.jump(NE, local(slow));
                e.load(x1, at(x3, Lay::kPlaceClass));
                e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.smallOf[k])));
                e.cmp(x1, x3);
                e.jump(NE, local(slow));
            }
            e.bind(fine);
            continue;
        }
        if ((c.valueArgs & (1 << k)) != 0 && c.classes[k] != nullptr) {  // (a value type's, as x86-64's argClasses)
            const int notRef = e.label();
            e.load(x1, slotAt(e, c.x[k], 0, 8));  // (a frame's place: the whole Ref, none deep, its offset 0)
            cmpK(e, x1, Lay::kKindRef);
            e.jump(NE, local(notRef));
            e.load(x3, slotAt(e, c.x[k], 8, 8));
            e.loadByte(x1, at(x3, Lay::kObjType));
            cmpK(e, x1, Lay::kTypePlaces);
            e.jump(NE, local(slow));
            e.load(x1, at(x3, Lay::kPlaceClass));
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.classes[k])));
            e.cmp(x1, x3);
            e.jump(NE, local(slow));
            e.jump(local(fine));
            e.bind(notRef);
            kindOf(e, x1, c.x[k]);
            cmpK(e, x1, Lay::kKindObj);
            e.jump(NE, local(slow));
            e.load(x3, slotAt(e, c.x[k], 8, 8));
            e.loadByte(x1, at(x3, Lay::kObjType));
            cmpK(e, x1, Lay::kTypeValue);
            e.jump(NE, local(slow));
            e.load(x1, at(x3, Lay::kPlaceClass));
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.classes[k])));
            e.cmp(x1, x3);
            e.jump(NE, local(slow));
            e.bind(fine);
            continue;
        }
        cmpK(e, x1, Lay::kKindObj);
        e.jump(NE, local(slow));
        e.load(x3, slotAt(e, c.x[k], 8, 8));
        e.loadByte(x1, at(x3, Lay::kObjType));
        cmpK(e, x1, c.classes[k] != nullptr ? Lay::kTypeInstance : c.objTypes[k] - 1);
        e.jump(NE, local(slow));
        if (c.classes[k] != nullptr) {
            e.load(x1, at(x3, Lay::kInstClass));
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.classes[k])));
            if (!exactArgClasses()) {
                // The class or one under it, as CHECK_PARAM takes (as the x86-64 step's, 2026-12-06).
                for (int level = 0; level < kArgClassLevels; level++) {
                    e.cmp(x1, x3);
                    e.jump(EQ, local(fine));
                    e.load(x1, at(x1, Lay::kClassSuper));
                    cmpK(e, x1, 0);
                    e.jump(EQ, local(slow));
                }
            }
            e.cmp(x1, x3);
            e.jump(NE, local(slow));
        }
        e.bind(fine);
    }
}
STEP(ncall) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label(), left = e.label(), missed = e.label(), none = e.label();
    const int next = e.label();  // (the next class's call in a chain: 7.3)
    const int other = c.chained ? next : missed;  // (another function or class: a chained call goes on to the next, 7.3)
    const int64_t to = c.calleeAt;
    auto ctx = [&](size_t offset) { return ctxAt(e, p, offset); };
    auto callee = [&](size_t offset) { return slotAt(e, to + c.calleeContext, static_cast<int>(offset), 8); };
    // The function the region saw; or for a method, the object an instance of the class the region
    // saw, shared or this core's. Then the callee's code.
    if (c.valueClass) {
        valueReceiver(e, c, other);  // (a value of the class where it is kept, 2026-12-07)
    } else {
        kindOf(e, x1, c.f);
        cmpK(e, x1, Lay::kKindObj);
        e.jump(NE, local(other));
        e.load(x2, slotAt(e, c.f, 8, 8));
    }
    if (c.valueClass) {
    } else if (c.cls == nullptr && c.byProto) {  // (any function of its prototype, its own captured cells given below)
        e.loadByte(x1, at(x2, Lay::kObjType));
        cmpK(e, x1, Lay::kTypeClosure);
        e.jump(NE, local(other));
        e.load(x1, at(x2, Lay::kClosureProto));
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.proto)));
        e.cmp(x1, x3);
        e.jump(NE, local(other));
    } else if (c.cls == nullptr) {
        // (A static through its class, 0.9.50277: the very class, CallInfo::staticOf; the VM's call where one was ever assigned over.)
        e.movImm(x1, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.staticOf != nullptr ? c.staticOf : c.closure)));
        e.cmp(x1, x2);
        e.jump(NE, local(other));
        if (c.staticOf != nullptr) {
            e.movImm(x1, static_cast<int64_t>(reinterpret_cast<intptr_t>(&staticFunReplaced)));
            e.loadByte(x1, at(x1));
            e.cbnz(x1, local(slow), true);
        }
    } else {
        const int shared = e.label();
        e.loadByte(x1, at(x2, Lay::kObjType));
        cmpK(e, x1, Lay::kTypeInstance);
        e.jump(NE, local(other));
        e.loadByte(x1, at(x2, Lay::kObjCore));
        e.cbz(x1, local(shared));
        e.load(x3, ctx(offsetof(RegionContext, core)));
        e.cmp(x1, x3);
        e.jump(NE, local(slow));
        e.bind(shared);
        e.load(x1, at(x2, Lay::kInstClass));
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
        e.cmp(x1, x3);
        e.jump(NE, local(other));
    }
    e.movImm(x9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.code)));
    e.loadAcquire(x9, x9);  // (as the VM reads it: the code and its constants, written before the address by the thread that made them, seen whole)
    e.cbz(x9, local(none));
    // Each argument in a slot of the kind its parameter's check takes; for an int, a byte too, made an int in the
    // callee's frame below (as steps_x64.cpp's ncall, 2026-12-07).
    static const bool bytesAsBefore = std::getenv("WW_NCALL_BYTES_AS_BEFORE") != nullptr;
    for (int k = 0; k < c.argc; k++)
        if (c.kinds[k] == Lay::kKindInt && !bytesAsBefore) {
            const int ok = e.label();
            kindOf(e, x1, c.x[k]);
            cmpK(e, x1, Lay::kKindInt);
            e.jump(EQ, local(ok));
            cmpK(e, x1, Lay::kKindByte);
            e.jump(NE, local(slow));
            e.bind(ok);
        } else if (c.kinds[k] == kKindNumber) {  // (Number, 0.9.50277: as x86-64's)
            const int ok = e.label();
            kindOf(e, x1, c.x[k]);
            cmpK(e, x1, Lay::kKindInt);
            e.jump(EQ, local(ok));
            cmpK(e, x1, Lay::kKindFloat);
            e.jump(NE, local(slow));
            e.bind(ok);
        } else if (c.kinds[k] != 0) {
            kindOf(e, x1, c.x[k]);
            cmpK(e, x1, c.kinds[k]);
            e.jump(NE, local(slow));
        }
    argClasses(e, c, slow);
    // Native levels left, room for the callee's frame and context, nothing asked (the poll).
    e.load(x10, ctx(offsetof(RegionContext, callsLeft)));
    cmpK(e, x10, 0);
    e.jump(LE, local(slow));
    addressOf(e, x3, kBase, slotOffset(to + c.calleeEnd));
    e.load(x4, ctx(offsetof(RegionContext, stackEnd)));
    e.cmp(x3, x4);
    e.jump(HI, local(slow));
    // A callee with places (0.9.50277, as x86-64's ncall): room for them past the caller's; none, the VM's call.
    if (c.placeCount > 0) {
        e.load(x3, ctx(offsetof(RegionContext, placesNext)));
        cmpK(e, x3, 0);
        e.jump(EQ, local(slow));
        addK(e, x3, x3, c.placeCount * Lay::kPlaceStride);
        e.load(x4, ctx(offsetof(RegionContext, placesEnd)));
        e.cmp(x3, x4);
        e.jump(HI, local(slow));
    }
    e.load(x3, ctx(offsetof(RegionContext, attention)));
    e.loadByte(x3, at(x3));
    e.cbnz(x3, local(slow), true);
    // The function and the arguments, each copied whole (R_CALL_PUT).
    e.loadQ(kF2, slotAt(e, c.f, 0, 16));
    e.storeQ(slotAt(e, to, 0, 16), kF2);
    if (c.staticOf != nullptr) {  // (the function itself in the callee's slot 0, not its class: 0.9.50277, as x86-64's)
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
        e.store(slotAt(e, to, 8, 8), x3);
    }
    for (int k = 1; k <= c.argc; k++) {
        const int xk = c.x[k - 1];
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(xk) * Lay::kValueSize)));
            e.loadQ(kF2, at(x3));
        } else {
            e.loadQ(kF2, slotAt(e, xk, 0, 16));
        }
        e.storeQ(slotAt(e, to + k, 0, 16), kF2);
        if (c.kinds[k - 1] == Lay::kKindInt && !bytesAsBefore) {  // (a byte widened)
            e.movImm(x3, Lay::kKindInt);
            e.storeByte(slotAt(e, to + k, 0, 1), x3);
        }
    }
    // The callee's context: what every frame shares, the caller's; its own captured variables, no
    // places, one level fewer left.
    for (const size_t word : kSharedContextWords) {
        e.load(x3, ctx(word));
        e.store(callee(word), x3);
    }
    if (c.byProto) {  // (the closure's own, CallInfo::byProto)
        e.load(x3, slotAt(e, c.f, 8, 8));
        e.load(x3, at(x3, Lay::kClosureUpvalues));
    } else {
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.upvalues)));
    }
    e.store(callee(offsetof(RegionContext, upvalues)), x3);
    if (c.placeCount > 0) {  // (its places, 0.9.50277: as x86-64's ncall)
        e.load(x3, ctx(offsetof(RegionContext, placesNext)));
        addK(e, x4, x3, (c.placeCount - 1) * Lay::kPlaceStride);
        e.store(callee(offsetof(RegionContext, places)), x4);
        addK(e, x4, x3, c.placeCount * Lay::kPlaceStride);
        e.store(callee(offsetof(RegionContext, placesNext)), x4);
    } else {
        e.store(callee(offsetof(RegionContext, places)), zr);
    }
    e.store(callee(offsetof(RegionContext, tries)), zr);
    e.store(callee(offsetof(RegionContext, linked)), zr);
    // Where its result is made (CallInfo::passesDest, destSlot, as x86-64's ncall): the caller's, the place in a slot of its,
    // else none.
    if (c.destSlot >= 0) {
        addK(e, x3, kBase, slotOffset(c.destSlot));
        e.store(callee(offsetof(RegionContext, dest)), x3);
    } else if (c.passesDest) {
        e.load(x3, ctx(offsetof(RegionContext, dest)));
        e.store(callee(offsetof(RegionContext, dest)), x3);
    } else if (c.keptDest != nullptr) {  // (an undefined Value, CallInfo::keptDest; a Ref given back still leaves here)
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.keptDest)));
        e.store(callee(offsetof(RegionContext, dest)), x3);
    } else {
        e.store(callee(offsetof(RegionContext, dest)), zr);
    }
    addK(e, x10, x10, -1);
    e.store(callee(offsetof(RegionContext, callsLeft)), x10);
    // Counted (how often a callee leaves is weighed against it: VM::pushLeftFrames).
    // (By core 0 alone, as x86-64's ncall: WW_COUNT_ALL_CORES=1, every core.)
    static const bool allCores = std::getenv("WW_COUNT_ALL_CORES") != nullptr;
    const int uncounted = e.label();
    if (!allCores) {
        e.load(x4, ctx(offsetof(RegionContext, core)));
        e.cbnz(x4, local(uncounted));
    }
    e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.made)));
    e.load(x4, at(x3));
    addK(e, x4, x4, 1);
    e.store(at(x3), x4);
    e.bind(uncounted);
    // Called: its frame's slots in x28, its room below, where it goes back to (just past the br) kept there.
    addressOf(e, kBase, kBase, slotOffset(to));
    e.addImm(Enc::Sub, sp, sp, kCallRoom);
    e.adr(x3, 12);
    e.store(at(sp, kWayBackAt), x3);
    e.br(x9);
    e.addImm(Enc::Add, sp, sp, kCallRoom);
    addressOf(e, kBase, kBase, -slotOffset(to));
    // Its return: its result (on top of its frame, not a Ref) where the VM's RETURN puts it (slot S)
    // and the call after it (slot A).
    e.tbz(x0, kOutReturns, local(left));
    e.ubfm(x1, x0, 32, 47);
    e.shiftImm(Enc::Lsl, x1, x1, 4);
    addressOf(e, x2, kBase, slotOffset(to) - Lay::kValueSize);
    e.alu(Enc::Add, x2, x2, x1);
    e.loadByte(x1, at(x2));
    cmpK(e, x1, Lay::kKindRef);
    e.jump(EQ, local(left));
    e.loadQ(kF2, at(x2));
    e.storeQ(slotAt(e, c.s, 0, 16), kF2);
    if (c.a != c.s) e.storeQ(slotAt(e, c.a, 0, 16), kF2);
    e.jump(region(st.jump));
    // It left for the VM: its frame kept (S in its way out's top byte), and this region leaves too.
    e.bind(left);
    e.load(x1, ctx(offsetof(RegionContext, leftCount)));
    e.load(x2, at(x1));
    e.movImm(x3, static_cast<int64_t>(sizeof(NativeLeft)));
    e.mul(x4, x2, x3);
    e.load(x5, ctx(offsetof(RegionContext, left)));
    e.alu(Enc::Add, x4, x4, x5);
    if (c.byProto) e.load(x3, slotAt(e, c.f, 8, 8));  // (the closure called, CallInfo::byProto)
    else e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, closure))), x3);
    addressOf(e, x3, kBase, slotOffset(to));
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, base))), x3);
    e.movImm(x3, static_cast<int64_t>((static_cast<uint64_t>(c.s) << kOutCallSlot) | (uint64_t{c.dropsResult} << kOutDropResult)));
    e.alu(Enc::Orr, x3, x3, x0);
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, out))), x3);
    addK(e, x2, x2, 1);
    e.store(at(x1), x2);
    e.movImm(x0, static_cast<int64_t>(c.left));
    e.load(lr, at(sp, kWayBackAt));
    e.ret();
    // No code for the callee: a miss where it was taken away for good, the VM's call where not made yet.
    e.bind(none);
    if (c.droppedNoMiss) {  // (of a call that met more than one class: the VM's call either way, 0.9.50277)
        e.jump(local(slow));
    } else {
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.dropped)));
        e.loadByte(x3, at(x3));
        e.cbz(x3, local(slow));
    }
    // Another function or class than the region saw, or its callee dropped: the VM makes the call, a miss.
    e.bind(missed);
    e.movImm(x0, static_cast<int64_t>(c.missed));
    e.load(lr, at(sp, kWayBackAt));
    e.ret();
    e.bind(slow);
    // (In a chain, where this class's call cannot be made here, the VM's call: past the others' checks, which would miss.)
    if (c.chained && st.exit >= 0) e.jump(exit());
    e.bind(next);
    return true;
}
// A method call met by more than four classes (emitter plan part 7.4), as steps_x64.cpp's ncallv: the callee
// found by the object's class's number in the call's table (x11 its place; x12 the callee's context).
STEP(ncallv) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label(), left = e.label(), missed = e.label(), none = e.label(), shared = e.label();
    const int other = e.label();  // (a class with no place of its own, as x64's)
    const int64_t to = c.calleeAt;
    auto ctx = [&](size_t offset) { return ctxAt(e, p, offset); };
    auto place = [&](size_t offset) { return at(x11, static_cast<int32_t>(offset)); };
    auto placeOf = [&] {
        e.load(x2, slotAt(e, c.f, 8, 8));
        e.load(x2, at(x2, Lay::kInstClass));
        e.loadHalf(x8, at(x2, Lay::kClassCallId));
        if (!e.logicImm(Enc::And, x11, x8, c.tableMask)) {
            e.movImm(x3, c.tableMask);
            e.alu(Enc::And, x11, x8, x3);
        }
        e.movImm(x3, static_cast<int64_t>(sizeof(CallTableEntry)));
        e.mul(x11, x11, x3);
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.table)));
        e.alu(Enc::Add, x11, x11, x3);
    };
    kindOf(e, x1, c.f);
    cmpK(e, x1, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(x2, slotAt(e, c.f, 8, 8));
    e.loadByte(x1, at(x2, Lay::kObjType));
    cmpK(e, x1, Lay::kTypeInstance);
    e.jump(NE, local(slow));
    e.loadByte(x1, at(x2, Lay::kObjCore));
    e.cbz(x1, local(shared));
    e.load(x3, ctx(offsetof(RegionContext, core)));
    e.cmp(x1, x3);
    e.jump(NE, local(slow));
    e.bind(shared);
    placeOf();
    e.cbz(x8, local(slow));
    // (Read with an acquire where the VM may give a class its place while the call runs: what the place holds after
    // its number, which the VM writes last, read as written. fillCallTable.)
    static_assert(offsetof(CallTableEntry, id) == 0, "a table place's number first");
    if (tableFixed()) e.load(x3, place(offsetof(CallTableEntry, id)));
    else e.loadAcquire(x3, x11);
    e.cmp(x8, x3);
    e.jump(NE, local(tableClassMisses() ? missed : other));
    e.load(x9, place(offsetof(CallTableEntry, code)));
    e.loadAcquire(x9, x9);  // (as ncall's)
    e.cbz(x9, local(none));
    for (int k = 0; k < c.argc; k++) {
        if ((c.flags & (1 << k)) != 0) continue;
        const int any = e.label();
        e.loadByte(x3, place(offsetof(CallTableEntry, kinds) + static_cast<size_t>(k)));
        e.cbz(x3, local(any));
        kindOf(e, x1, c.x[k]);
        e.cmp(x1, x3);
        e.jump(NE, local(slow));
        e.bind(any);
    }
    argClasses(e, c, slow);
    e.load(x10, ctx(offsetof(RegionContext, callsLeft)));
    cmpK(e, x10, 0);
    e.jump(LE, local(slow));
    e.load(x3, place(offsetof(CallTableEntry, end)));
    e.shiftImm(Enc::Lsl, x3, x3, 4);
    addressOf(e, x4, kBase, slotOffset(to));
    e.alu(Enc::Add, x3, x3, x4);
    e.load(x4, ctx(offsetof(RegionContext, stackEnd)));
    e.cmp(x3, x4);
    e.jump(HI, local(slow));
    e.load(x3, ctx(offsetof(RegionContext, attention)));
    e.loadByte(x3, at(x3));
    e.cbnz(x3, local(slow), true);
    e.loadQ(kF2, slotAt(e, c.f, 0, 16));
    e.storeQ(slotAt(e, to, 0, 16), kF2);
    for (int k = 1; k <= c.argc; k++) {
        const int xk = c.x[k - 1];
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(xk) * Lay::kValueSize)));
            e.loadQ(kF2, at(x3));
        } else {
            e.loadQ(kF2, slotAt(e, xk, 0, 16));
        }
        e.storeQ(slotAt(e, to + k, 0, 16), kF2);
    }
    e.load(x12, place(offsetof(CallTableEntry, context)));
    e.shiftImm(Enc::Lsl, x12, x12, 4);
    addressOf(e, x4, kBase, slotOffset(to));
    e.alu(Enc::Add, x12, x12, x4);
    for (const size_t word : kSharedContextWords) {
        e.load(x3, ctx(word));
        e.store(at(x12, static_cast<int32_t>(word)), x3);
    }
    e.load(x3, place(offsetof(CallTableEntry, upvalues)));
    e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, upvalues))), x3);
    e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, places))), zr);
    e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, tries))), zr);
    e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, linked))), zr);
    if (c.destSlot >= 0) {  // (as ncall's)
        addK(e, x3, kBase, slotOffset(c.destSlot));
        e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, dest))), x3);
    } else if (c.passesDest) {
        e.load(x3, ctx(offsetof(RegionContext, dest)));
        e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, dest))), x3);
    } else if (c.keptDest != nullptr) {
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.keptDest)));
        e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, dest))), x3);
    } else {
        e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, dest))), zr);
    }
    addK(e, x10, x10, -1);
    e.store(at(x12, static_cast<int32_t>(offsetof(RegionContext, callsLeft))), x10);
    {
        static const bool allCores = std::getenv("WW_COUNT_ALL_CORES") != nullptr;  // (core 0 alone, as ncall's)
        const int uncounted = e.label();
        if (!allCores) {
            e.load(x4, ctx(offsetof(RegionContext, core)));
            e.cbnz(x4, local(uncounted));
        }
        e.load(x3, place(offsetof(CallTableEntry, made)));
        e.load(x4, at(x3));
        addK(e, x4, x4, 1);
        e.store(at(x3), x4);
        e.bind(uncounted);
    }
    addressOf(e, kBase, kBase, slotOffset(to));
    e.addImm(Enc::Sub, sp, sp, kCallRoom);
    e.adr(x3, 12);
    e.store(at(sp, kWayBackAt), x3);
    e.br(x9);
    e.addImm(Enc::Add, sp, sp, kCallRoom);
    addressOf(e, kBase, kBase, -slotOffset(to));
    // Its return, as ncall's.
    e.tbz(x0, kOutReturns, local(left));
    e.ubfm(x1, x0, 32, 47);
    e.shiftImm(Enc::Lsl, x1, x1, 4);
    addressOf(e, x2, kBase, slotOffset(to) - Lay::kValueSize);
    e.alu(Enc::Add, x2, x2, x1);
    e.loadByte(x1, at(x2));
    cmpK(e, x1, Lay::kKindRef);
    e.jump(EQ, local(left));
    e.loadQ(kF2, at(x2));
    e.storeQ(slotAt(e, c.s, 0, 16), kF2);
    if (c.a != c.s) e.storeQ(slotAt(e, c.a, 0, 16), kF2);
    e.jump(region(st.jump));
    // It left, as ncall's, its function the table's place's (found again).
    e.bind(left);
    placeOf();
    e.load(x1, ctx(offsetof(RegionContext, leftCount)));
    e.load(x2, at(x1));
    e.movImm(x3, static_cast<int64_t>(sizeof(NativeLeft)));
    e.mul(x4, x2, x3);
    e.load(x5, ctx(offsetof(RegionContext, left)));
    e.alu(Enc::Add, x4, x4, x5);
    e.load(x3, place(offsetof(CallTableEntry, closure)));
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, closure))), x3);
    addressOf(e, x3, kBase, slotOffset(to));
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, base))), x3);
    e.movImm(x3, static_cast<int64_t>((static_cast<uint64_t>(c.s) << kOutCallSlot) | (uint64_t{c.dropsResult} << kOutDropResult)));
    e.alu(Enc::Orr, x3, x3, x0);
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, out))), x3);
    addK(e, x2, x2, 1);
    e.store(at(x1), x2);
    e.movImm(x0, static_cast<int64_t>(c.left));
    e.load(lr, at(sp, kWayBackAt));
    e.ret();
    // No code for it: the VM's call, where not made yet or taken away for good (tableDroppedMisses, as x64's).
    e.bind(none);
    if (tableDroppedMisses()) {
        e.load(x3, place(offsetof(CallTableEntry, dropped)));
        e.loadByte(x3, at(x3));
        e.cbz(x3, local(slow));
    } else {
        e.jump(local(slow));
    }
    e.bind(missed);
    e.movImm(x0, static_cast<int64_t>(c.missed));
    e.load(lr, at(sp, kWayBackAt));
    e.ret();
    // A class with no place of its own (x8 its number): said in the VM's two words, as x64's; the VM's call meanwhile.
    e.bind(other);
    if (!tableFixed()) {
        e.load(x9, ctx(offsetof(RegionContext, shared)));
        e.load(x9, at(x9, static_cast<int32_t>(offsetof(RegionShared, tableMissed))));
        e.store(at(x9, 8), x8);
        e.movImm(x8, static_cast<int64_t>(reinterpret_cast<intptr_t>(&c)));
        e.store(at(x9), x8);
    }
    e.bind(slow);
    return true;
}
// A callee's body put in place at the call (emitter plan part 7), as steps_x64.cpp's inl: ncall's checks,
// the function and the arguments put in the callee's frame, on into the body's way in.
STEP(inl) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label(), missed = e.label();
    const int next = e.label();  // (the next class's call in a chain: 7.3)
    const int other = c.chained ? next : missed;  // (another function or class: a chained call goes on to the next, 7.3)
    const int64_t to = c.calleeAt;
    auto ctx = [&](size_t offset) { return ctxAt(e, p, offset); };
    if (c.valueClass) {
        valueReceiver(e, c, other);  // (a value of the class where it is kept, 2026-12-07)
    } else {
        kindOf(e, x1, c.f);
        cmpK(e, x1, Lay::kKindObj);
        e.jump(NE, local(other));
        e.load(x2, slotAt(e, c.f, 8, 8));
    }
    if (c.valueClass) {
    } else if (c.cls == nullptr && c.byProto) {  // (a body that captures nothing, of any function of its prototype)
        e.loadByte(x1, at(x2, Lay::kObjType));
        cmpK(e, x1, Lay::kTypeClosure);
        e.jump(NE, local(other));
        e.load(x1, at(x2, Lay::kClosureProto));
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.proto)));
        e.cmp(x1, x3);
        e.jump(NE, local(other));
    } else if (c.cls == nullptr) {
        e.movImm(x1, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.staticOf != nullptr ? c.staticOf : c.closure)));  // (a static's class: 0.10.00031)
        e.cmp(x1, x2);
        e.jump(NE, local(other));
    } else {
        const int shared = e.label();
        e.loadByte(x1, at(x2, Lay::kObjType));
        cmpK(e, x1, Lay::kTypeInstance);
        e.jump(NE, local(other));
        e.loadByte(x1, at(x2, Lay::kObjCore));
        e.cbz(x1, local(shared));
        e.load(x3, ctx(offsetof(RegionContext, core)));
        e.cmp(x1, x3);
        e.jump(NE, local(slow));
        e.bind(shared);
        e.load(x1, at(x2, Lay::kInstClass));
        e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
        e.cmp(x1, x3);
        e.jump(NE, local(other));
    }
    e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.dropped)));
    e.loadByte(x3, at(x3));
    e.cbnz(x3, local(missed));
    for (int k = 0; k < c.argc; k++)
        if (c.kinds[k] == kKindNumber) {  // (Number, 0.9.50277: as ncall's)
            const int ok = e.label();
            kindOf(e, x1, c.x[k]);
            cmpK(e, x1, Lay::kKindInt);
            e.jump(EQ, local(ok));
            cmpK(e, x1, Lay::kKindFloat);
            e.jump(NE, local(slow));
            e.bind(ok);
        } else
        if (c.kinds[k] != 0) {
            kindOf(e, x1, c.x[k]);
            cmpK(e, x1, c.kinds[k]);
            e.jump(NE, local(slow));
        }
    argClasses(e, c, slow);
    e.load(x10, ctx(offsetof(RegionContext, callsLeft)));
    cmpK(e, x10, 0);
    e.jump(LE, local(slow));
    addressOf(e, x3, kBase, slotOffset(to + c.calleeEnd));
    e.load(x4, ctx(offsetof(RegionContext, stackEnd)));
    e.cmp(x3, x4);
    e.jump(HI, local(slow));
    if (!c.paramsInPlace) {
        e.loadQ(kF2, slotAt(e, c.f, 0, 16));
        e.storeQ(slotAt(e, to, 0, 16), kF2);
        if (c.staticOf != nullptr) {  // (a static's: the function itself, not its class, as ncall's)
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
            e.store(slotAt(e, to, 8, 8), x3);
        }
    }
    for (int k = 1; k <= c.argc; k++) {
        const int xk = c.x[k - 1];
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(xk) * Lay::kValueSize)));
            e.loadQ(kF2, at(x3));
        } else if (!c.paramsInPlace) {
            e.loadQ(kF2, slotAt(e, xk, 0, 16));
        } else {
            continue;
        }
        e.storeQ(slotAt(e, to + k, 0, 16), kF2);
    }
    e.jump(region(st.jump));
    e.bind(missed);
    e.movImm(x0, static_cast<int64_t>(c.missed));
    e.load(lr, at(sp, kWayBackAt));
    e.ret();
    e.bind(slow);
    // (In a chain, where this class's call cannot be made here, the VM's call: past the others' checks, which would miss.)
    if (c.chained && st.exit >= 0) e.jump(exit());
    e.bind(next);
    return true;
}
// A way out of a body put in place (emitter plan part 7), as steps_x64.cpp's nleft.
STEP(nleft) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    auto ctx = [&](size_t offset) { return ctxAt(e, p, offset); };
    if (c.paramsInPlace) {
        e.loadQ(kF2, slotAt(e, c.f, 0, 16));
        e.storeQ(slotAt(e, c.calleeAt, 0, 16), kF2);
        if (c.staticOf != nullptr) {
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
            e.store(slotAt(e, c.calleeAt, 8, 8), x3);
        }
        for (int k = 1; k <= c.argc; k++)
            if ((c.flags & (1 << (k - 1))) == 0) {
                e.loadQ(kF2, slotAt(e, c.x[k - 1], 0, 16));
                e.storeQ(slotAt(e, c.calleeAt + k, 0, 16), kF2);
            }
    }
    for (int k = 1; k <= c.argc; k++)
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(c.x[k - 1]) * Lay::kValueSize)));
            e.loadQ(kF2, at(x3));
            e.storeQ(slotAt(e, c.calleeAt + k, 0, 16), kF2);
        }
    e.load(x1, ctx(offsetof(RegionContext, leftCount)));
    e.load(x2, at(x1));
    e.movImm(x3, static_cast<int64_t>(sizeof(NativeLeft)));
    e.mul(x4, x2, x3);
    e.load(x5, ctx(offsetof(RegionContext, left)));
    e.alu(Enc::Add, x4, x4, x5);
    if (c.byProto) e.load(x3, slotAt(e, c.f, 8, 8));  // (the function called, CallInfo::byProto)
    else e.movImm(x3, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, closure))), x3);
    addressOf(e, x3, kBase, slotOffset(c.calleeAt));
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, base))), x3);
    const uint64_t out = static_cast<uint64_t>(st.slot2) | (uint64_t{1} << kOutInlined) | (static_cast<uint64_t>(c.s) << kOutCallSlot) |
                         (uint64_t{c.dropsResult} << kOutDropResult);
    e.movImm(x3, static_cast<int64_t>(out));
    e.store(at(x4, static_cast<int32_t>(offsetof(NativeLeft, out))), x3);
    addK(e, x2, x2, 1);
    e.store(at(x1), x2);
    return true;
}

// Bodies put in place as the caller's code itself (emitter plan part 7.2), as steps_x64.cpp's: the
// scratch registers alone (kAddr, kScratch, kScratch2).
STEP(inroom) {
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, callsLeft)));
    cmpK(e, kScratch, 0);
    e.jump(LE, exit());
    addressOf(e, kScratch, kBase, slotOffset(st.slot));
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, stackEnd)));
    e.cmp(kScratch, kScratch2);
    e.jump(HI, exit());
    return true;
}
STEP(jninst) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int shared = e.label();
    kindOf(e, kScratch, c.f);
    cmpK(e, kScratch, Lay::kKindObj);
    e.jump(NE, region(st.jump));
    e.load(kScratch, slotAt(e, c.f, 8, 8));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    cmpK(e, kScratch2, Lay::kTypeInstance);
    e.jump(NE, region(st.jump));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.cbz(kScratch2, local(shared));
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, region(st.jump));
    e.bind(shared);
    return true;
}
// On to st.jump where a method of a value type's receiver is not a value of its class where it is kept, as x86-64's jnval.
// (kScratch, kScratch2, kAddr.)
STEP(jnval) {
    (void)p;
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int ok = e.label(), notRef = e.label(), notList = e.label();
    e.movImm(kAddr, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
    e.load(kScratch, slotAt(e, c.f, 8, 8));
    e.load32(kScratch2, slotAt(e, c.f, 0, 4));
    cmpK(e, kScratch2, Lay::kKindRef);
    e.jump(NE, local(notRef));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    cmpK(e, kScratch2, Lay::kTypeList);
    e.jump(NE, local(notList));
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.cbz(kScratch, region(st.jump));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackStore));
    cmpK(e, kScratch2, Lay::kStoreItems);
    e.jump(NE, region(st.jump));
    e.load(kScratch2, at(kScratch, Lay::kPackItemClass));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, region(st.jump));
    e.jump(local(ok));
    e.bind(notList);
    e.load(kScratch2, slotAt(e, c.f, 0, 8));  // (a frame's place: the whole Ref, its offset 0)
    cmpK(e, kScratch2, Lay::kKindRef);
    e.jump(NE, region(st.jump));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    cmpK(e, kScratch2, Lay::kTypePlaces);
    e.jump(NE, region(st.jump));
    e.load(kScratch2, at(kScratch, Lay::kPlaceClass));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, region(st.jump));
    e.jump(local(ok));
    e.bind(notRef);
    kindOf(e, kScratch2, c.f);
    if (c.smallId != 0) {
        const int notSmall = e.label();
        cmpK(e, kScratch2, Lay::kKindSmall);
        e.jump(NE, local(notSmall));
        e.load(kScratch2, slotAt(e, c.f, 0, 8));
        e.shiftImm(Enc::Lsr, kScratch2, kScratch2, 32);
        cmpK(e, kScratch2, static_cast<int64_t>(c.smallId));
        e.jump(NE, region(st.jump));
        e.jump(local(ok));
        e.bind(notSmall);
        kindOf(e, kScratch2, c.f);
    }
    cmpK(e, kScratch2, Lay::kKindObj);
    e.jump(NE, region(st.jump));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    cmpK(e, kScratch2, Lay::kTypeValue);
    e.jump(NE, region(st.jump));
    e.load(kScratch2, at(kScratch, Lay::kPlaceClass));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, region(st.jump));
    e.bind(ok);
    return true;
}
STEP(jnseen) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    if (st.slot2 == 1 && c.cls != nullptr) {  // (after jninst: its class alone)
        e.load(kScratch, slotAt(e, c.f, 8, 8));
        e.load(kScratch, at(kScratch, Lay::kInstClass));
        e.movImm(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
        e.cmp(kScratch, kScratch2);
        e.jump(NE, region(st.jump));
        return true;
    }
    kindOf(e, kScratch, c.f);
    cmpK(e, kScratch, Lay::kKindObj);
    e.jump(NE, region(st.jump));
    e.load(kScratch, slotAt(e, c.f, 8, 8));
    // (Any function of its prototype, where CallInfo::byProto: as x86-64's jnseen, WW_SEEN_CLOSURE_ONLY=1 as before.)
    static const bool closureOnly = std::getenv("WW_SEEN_CLOSURE_ONLY") != nullptr;
    if (c.cls == nullptr && c.byProto && !closureOnly) {
        e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
        cmpK(e, kScratch2, Lay::kTypeClosure);
        e.jump(NE, region(st.jump));
        e.load(kScratch, at(kScratch, Lay::kClosureProto));
        e.movImm(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.proto)));
        e.cmp(kScratch, kScratch2);
        e.jump(NE, region(st.jump));
        return true;
    }
    if (c.cls == nullptr) {
        e.movImm(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.staticOf != nullptr ? c.staticOf : c.closure)));
        e.cmp(kScratch, kScratch2);
        e.jump(NE, region(st.jump));
        return true;
    }
    const int shared = e.label();
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    cmpK(e, kScratch2, Lay::kTypeInstance);
    e.jump(NE, region(st.jump));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.cbz(kScratch2, local(shared));
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, region(st.jump));
    e.bind(shared);
    e.load(kScratch, at(kScratch, Lay::kInstClass));
    e.movImm(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
    e.cmp(kScratch, kScratch2);
    e.jump(NE, region(st.jump));
    return true;
}

// ---- Going on ----

STEP(jump) {
    (void)p;
    e.jump(region(st.jump));
    return false;
}
STEP(safepoint) {
    (void)st;
    attention(e, p);
    return true;
}
STEP(loopback) {
    attention(e, p);
    e.jump(region(st.jump));
    return false;
}
// The word at x16 counted one more (into x17).
void countAt(Encoder& e, Reg word) {
    e.load(kScratch2, at(word));
    e.addImm(Enc::Add, kScratch2, kScratch2, 1);
    e.store(at(word), kScratch2);
}
STEP(loopbackc) {
    const int ask = e.label();
    attention(e, p);
    e.movRef(kScratch, Ref{RefKind::RegionRounds, static_cast<uint64_t>(st.ki)});
    countAt(e, kScratch);
    cmpK(e, kScratch2, static_cast<int64_t>(Lay::kCountedRounds));
    e.jump(LO, region(st.jump));
    e.load(kScratch2, at(kScratch, 8));
    e.cbz(kScratch2, local(ask));
    cmpK(e, kScratch2, 3);  // (made again: every core still here leaves, as steps.cpp's)
    e.jump(EQ, exit());
    e.jump(region(st.jump));
    e.bind(ask);
    e.movz(kScratch2, 2, 0);
    e.store(at(kScratch, 8), kScratch2);
    e.jump(exit());
    return false;
}
STEP(loopbackn) {
    e.movRef(kScratch, Ref{RefKind::RegionRounds, static_cast<uint64_t>(st.ki)});
    countAt(e, kScratch);
    attention(e, p);
    e.jump(region(st.jump));
    return false;
}
STEP(count) {
    (void)p;
    e.movRef(kScratch, Ref{RefKind::Counter, static_cast<uint64_t>(st.ki)});
    countAt(e, kScratch);
    return true;
}

// ---- Floats ----

// a = b op c: three registers, none moved first.
template <Enc::Fop op>
bool floatBin(Encoder& e, const Step& st) {
    e.fop(op, F(st, 0), F(st, 1), F(st, 2));
    return true;
}
template <Enc::Fop op>
bool floatBinK(Encoder& e, const Step& st) {
    loadFK(e, kF1, st.kf);
    e.fop(op, F(st, 0), F(st, 1), kF1);
    return true;
}
template <Enc::Fop op>
bool floatBinKr(Encoder& e, const Step& st) {
    loadFK(e, kF1, st.kf);
    e.fop(op, F(st, 0), kF1, F(st, 1));
    return true;
}
STEP(addf) { (void)p; return floatBin<Enc::Fadd>(e, st); }
STEP(subf) { (void)p; return floatBin<Enc::Fsub>(e, st); }
STEP(mulf) { (void)p; return floatBin<Enc::Fmul>(e, st); }
STEP(divf) { (void)p; return floatBin<Enc::Fdiv>(e, st); }
STEP(addfk) { (void)p; return floatBinK<Enc::Fadd>(e, st); }
STEP(subfk) { (void)p; return floatBinK<Enc::Fsub>(e, st); }
STEP(mulfk) { (void)p; return floatBinK<Enc::Fmul>(e, st); }
STEP(divfk) { (void)p; return floatBinK<Enc::Fdiv>(e, st); }
STEP(addfkr) { (void)p; return floatBinKr<Enc::Fadd>(e, st); }
STEP(subfkr) { (void)p; return floatBinKr<Enc::Fsub>(e, st); }
STEP(mulfkr) { (void)p; return floatBinKr<Enc::Fmul>(e, st); }
STEP(divfkr) { (void)p; return floatBinKr<Enc::Fdiv>(e, st); }
STEP(movf) {
    (void)p;
    if (st.regs[0] != st.regs[1]) e.movV(F(st, 0), F(st, 1));
    return true;
}
STEP(negf) { (void)p; e.funary(Enc::Fneg, F(st, 0), F(st, 1)); return true; }
STEP(absf) { (void)p; e.funary(Enc::Fabs, F(st, 0), F(st, 1)); return true; }
STEP(tof32) {  // (fa = fb as a float32 keeps it, 0.9.50381)
    (void)p;
    e.fcvtSD(F(st, 0), F(st, 1));
    e.fcvtDS(F(st, 0), F(st, 0));
    return true;
}
STEP(sqrtf) { (void)p; e.funary(Enc::Fsqrt, F(st, 0), F(st, 1)); return true; }
// fa = fb % k, as fmod gives it. Where k is a power of 2, of 1 or more, by the quotient cut toward 0, all of it exact (0 with fb's sign);
// else, or where fb is past what an int holds, the C++.
STEP(modfk) {
    int power = 0;
    const double k = std::fabs(st.kf);
    if (!(k >= 1.0 && k <= 0x1p1000) || std::frexp(k, &power) != 0.5) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    const VReg b = F(st, 1);
    e.funary(Enc::Fabs, kF1, b);
    loadFK(e, kF2, 9.2e18);
    e.fcmp(kF1, kF2);
    e.jump(PL, local(slow));
    loadFK(e, kF2, 1.0 / k);
    e.fop(Enc::Fmul, kF1, b, kF2);
    e.funary(Enc::Frintz, kF1, kF1);
    loadFK(e, kF2, k);
    e.fop(Enc::Fmul, kF1, kF1, kF2);
    e.fop(Enc::Fsub, kF1, b, kF1);
    e.funary(Enc::Fabs, kF1, kF1);
    e.fmovToX(kScratch, b);
    e.shiftImm(Enc::Lsr, kScratch, kScratch, 63);
    e.shiftImm(Enc::Lsl, kScratch, kScratch, 63);
    e.fmovToX(kScratch2, kF1);
    e.alu(Enc::Orr, kScratch, kScratch, kScratch2);
    e.fmovFromX(F(st, 0), kScratch);
    slowPart(e, slow, st, p);
    return true;
}
// fa = fb where fb is less (more) than fa, else fa (equal, or either NaN: fa kept).
STEP(minf) {
    (void)p;
    e.fcmp(F(st, 1), F(st, 0));
    e.fcsel(MI, F(st, 0), F(st, 1), F(st, 0));
    return true;
}
STEP(maxf) {
    (void)p;
    e.fcmp(F(st, 1), F(st, 0));
    e.fcsel(GT, F(st, 0), F(st, 1), F(st, 0));
    return true;
}
STEP(pickf) {
    (void)p;
    cmpKs(e, kFlag, 0);
    e.fcsel(NE, F(st, 0), F(st, 1), F(st, 0));
    return true;
}
STEP(setfk) { (void)p; loadFK(e, F(st, 0), st.kf); return true; }
STEP(cvtif) { (void)p; e.scvtf(F(st, 0), I(st, 1)); return true; }
// Out unless |fb| is less than `bound` (a NaN never is).
void boundedBy(Encoder& e, VReg b, double bound) {
    e.funary(Enc::Fabs, kF1, b);
    loadFK(e, kF2, bound);
    e.fcmp(kF1, kF2);
    e.jump(PL, exit());
}
// ia = fb cut toward 0, where -2^63 < fb < 2^63 (the C++'s test; fcvtzs saturates, and gives 0
// for a NaN, where the VM's own conversion is wanted).
STEP(cvtfi) {
    (void)p;
    boundedBy(e, F(st, 1), 9223372036854775808.0);
    e.fcvtzs(I(st, 0), F(st, 1));
    return true;
}
// floor, ceil, round half away from 0: fb rounded so (frintm, frintp, frinta), then converted,
// which is exact; inside FITS_INT (|fb| below 9.2e18), else the VM's.
template <Enc::Funary round>
bool roundToInt(Encoder& e, const Step& st) {
    boundedBy(e, F(st, 1), 9.2e18);
    e.funary(round, kF1, F(st, 1));
    e.fcvtzs(I(st, 0), kF1);
    return true;
}
STEP(floori) { (void)p; return roundToInt<Enc::Frintm>(e, st); }
STEP(ceili) { (void)p; return roundToInt<Enc::Frintp>(e, st); }
STEP(roundi) { (void)p; return roundToInt<Enc::Frinta>(e, st); }

// The comparisons, after fcmp a, b: less MI, at most LS, more GT, at least GE, equal EQ (each
// false where either is NaN); their opposites PL, HI, LE, LT, NE true there.
enum class FCmp : uint8_t { Lt, Le, Gt, Ge, Eq };
Cond holds(FCmp c) {
    switch (c) {
        case FCmp::Lt: return MI;
        case FCmp::Le: return LS;
        case FCmp::Gt: return GT;
        case FCmp::Ge: return GE;
        case FCmp::Eq: return EQ;
    }
    return EQ;
}
void compareFK(Encoder& e, VReg a, double k) {
    if (k == 0.0) {  // (-0.0 too: equal to 0.0)
        e.fcmpZero(a);
        return;
    }
    loadFK(e, kF1, k);
    e.fcmp(a, kF1);
}
template <FCmp c>
bool flagFF(Encoder& e, const Step& st) {
    e.fcmp(F(st, 0), F(st, 1));
    e.cset(holds(c), kFlag);
    return true;
}
template <FCmp c>
bool flagFK(Encoder& e, const Step& st) {
    compareFK(e, F(st, 0), st.kf);
    e.cset(holds(c), kFlag);
    return true;
}
STEP(ltff) { (void)p; return flagFF<FCmp::Lt>(e, st); }
STEP(leff) { (void)p; return flagFF<FCmp::Le>(e, st); }
STEP(gtff) { (void)p; return flagFF<FCmp::Gt>(e, st); }
STEP(geff) { (void)p; return flagFF<FCmp::Ge>(e, st); }
STEP(eqff) { (void)p; return flagFF<FCmp::Eq>(e, st); }
STEP(ltfk) { (void)p; return flagFK<FCmp::Lt>(e, st); }
STEP(lefk) { (void)p; return flagFK<FCmp::Le>(e, st); }
STEP(gtfk) { (void)p; return flagFK<FCmp::Gt>(e, st); }
STEP(gefk) { (void)p; return flagFK<FCmp::Ge>(e, st); }
STEP(eqfk) { (void)p; return flagFK<FCmp::Eq>(e, st); }
template <FCmp c>
bool jumpNotFF(Encoder& e, const Step& st) {
    e.fcmp(F(st, 0), F(st, 1));
    e.jump(opposite(holds(c)), region(st.jump));
    return true;
}
template <FCmp c, bool hold>
bool jumpFK(Encoder& e, const Step& st) {
    compareFK(e, F(st, 0), st.kf);
    e.jump(hold ? holds(c) : opposite(holds(c)), region(st.jump));
    return true;
}
STEP(jnltff) { (void)p; return jumpNotFF<FCmp::Lt>(e, st); }
STEP(jnleff) { (void)p; return jumpNotFF<FCmp::Le>(e, st); }
STEP(jngtff) { (void)p; return jumpNotFF<FCmp::Gt>(e, st); }
STEP(jngeff) { (void)p; return jumpNotFF<FCmp::Ge>(e, st); }
STEP(jneqff) { (void)p; return jumpNotFF<FCmp::Eq>(e, st); }
STEP(jnltfk) { (void)p; return jumpFK<FCmp::Lt, false>(e, st); }
STEP(jnlefk) { (void)p; return jumpFK<FCmp::Le, false>(e, st); }
STEP(jngtfk) { (void)p; return jumpFK<FCmp::Gt, false>(e, st); }
STEP(jngefk) { (void)p; return jumpFK<FCmp::Ge, false>(e, st); }
STEP(jneqfk) { (void)p; return jumpFK<FCmp::Eq, false>(e, st); }
STEP(jgtfk) { (void)p; return jumpFK<FCmp::Gt, true>(e, st); }
STEP(jlefk) { (void)p; return jumpFK<FCmp::Le, true>(e, st); }
// Where it holds (0.10.00002).
template <FCmp c>
bool jumpOnFF(Encoder& e, const Step& st) {
    e.fcmp(F(st, 0), F(st, 1));
    e.jump(holds(c), region(st.jump));
    return true;
}
STEP(jltff) { (void)p; return jumpOnFF<FCmp::Lt>(e, st); }
STEP(jleff) { (void)p; return jumpOnFF<FCmp::Le>(e, st); }
STEP(jgtff) { (void)p; return jumpOnFF<FCmp::Gt>(e, st); }
STEP(jgeff) { (void)p; return jumpOnFF<FCmp::Ge>(e, st); }
STEP(jeqff) { (void)p; return jumpOnFF<FCmp::Eq>(e, st); }
STEP(jltfk) { (void)p; return jumpFK<FCmp::Lt, true>(e, st); }
STEP(jgefk) { (void)p; return jumpFK<FCmp::Ge, true>(e, st); }
STEP(jeqfk) { (void)p; return jumpFK<FCmp::Eq, true>(e, st); }

STEP(homesf) {
    e.storeQ(ctxAt(e, p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16, 16), F(st, 0));  // (whole: it may be a Float4's four)
    return true;
}
STEP(homelf) {
    e.loadQ(F(st, 0), ctxAt(e, p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16, 16));
    return true;
}
STEP(ctxsf) {
    e.storeD(ctxAt(e, p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8), F(st, 0));
    return true;
}
STEP(ctxlf) {
    e.loadD(F(st, 0), ctxAt(e, p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8));
    return true;
}
STEP(ctxsi) {
    e.store(ctxAt(e, p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8), I(st, 0));
    return true;
}
STEP(ctxli) {
    e.load(I(st, 0), ctxAt(e, p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8));
    return true;
}
STEP(ctxk) {
    if (st.ki == 0) {
        e.store(ctxAt(e, p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8), zr);
        return true;
    }
    e.movImm(kScratch, st.ki);
    e.store(ctxAt(e, p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8), kScratch);
    return true;
}
// fa = the number slot holds: a float's bits, or an int made a float; anything else the VM's.
STEP(numf) {
    (void)p;
    const int isInt = e.label(), done = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindFloat);
    e.jump(NE, local(isInt));
    e.loadD(F(st, 0), slotAt(e, st.slot, 8, 8));
    e.jump(local(done));
    e.bind(isInt);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindInt);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.scvtf(F(st, 0), kScratch);
    e.bind(done);
    return true;
}

// Two slots of an int or a float each, one of them a float (steps.cpp's eitherf).
STEP(eitherf) {
    (void)p;
    const int other = e.label(), done = e.label();
    const auto isKind = [&](int64_t slot, int kind) {
        kindOf(e, kScratch, slot);
        e.addImm(Enc::Subs, zr, kScratch, kind);
    };
    isKind(st.slot, Lay::kKindFloat);
    e.jump(NE, local(other));
    isKind(st.slot2, Lay::kKindFloat);
    e.jump(EQ, local(done));
    isKind(st.slot2, Lay::kKindInt);
    e.jump(NE, exit());
    e.jump(local(done));
    e.bind(other);
    isKind(st.slot, Lay::kKindInt);
    e.jump(NE, exit());
    isKind(st.slot2, Lay::kKindFloat);
    e.jump(NE, exit());
    e.bind(done);
    return true;
}

// ---- Lists looked at once (the hidx and hset steps) ----

// The context's words for the list a step goes through (lists + 4 * ww_slot): its items' address
// (0), how many may be read (1) and changed (2), and what they are (3).
Mem heldWord(Encoder& e, const EmitPlace& p, const Step& st, int w) {
    if (st.slot < 0 || st.slot >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    return ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>(st.slot * 4 + w) * 8);
}
// An item's index: a register, or the step's constant.
struct Index {
    Reg r;
    int64_t k;
    bool isK;
    bool proven = false;  // within the list, proven before its loop (emitter plan part 10): not checked
};
Index byReg(Reg r) { return Index{r, 0, false}; }
Index byK(int64_t k) { return Index{noReg, k, true}; }
// The step's index, not checked where the step says it was proven within the list (Step::proven).
Index checked(const Step& st, Index ix) {
    ix.proven = st.proven;
    return ix;
}
// Out where the index is not under the count in `count` (unsigned: a negative one never is).
void indexUnderReg(Encoder& e, Reg count, const Index& ix) {
    if (ix.proven) return;
    if (!ix.isK) {
        e.cmp(ix.r, count);
        e.jump(HS, exit());
    } else if (ix.k < 0) {
        e.jump(exit());
    } else if (addable(ix.k)) {
        e.addImm(Enc::Subs, zr, count, ix.k);
        e.jump(LS, exit());
    } else {
        e.movImm(kAddr, ix.k);
        e.cmp(count, kAddr);
        e.jump(LS, exit());
    }
}
// The same against a count in memory (read into x17).
void indexUnder(Encoder& e, const Mem& count, const Index& ix) {
    if (ix.proven) return;
    if (ix.isK && ix.k < 0) {
        e.jump(exit());
        return;
    }
    e.load(kScratch2, count);
    indexUnderReg(e, kScratch2, ix);
}
// (16, a value in memory, since 0.10.00035: taken for 8 before, so that hidxv was refused, and with it any region that reads a list of strings,
// of objects or of an enum's entries, looked at once, by an index in a register.)
int log2Of(int width) { return width == 1 ? 0 : width == 2 ? 1 : width == 4 ? 2 : width == 16 ? 4 : 3; }
// Item `ix` of `width` bytes from the items' address in `from` (x15 for a constant past reach).
Mem itemAt(Encoder& e, Reg from, const Index& ix, int width) {
    if (!ix.isK) return at(from, ix.r, static_cast<uint8_t>(log2Of(width)));
    if (ix.k >= 0 && ix.k < 4096) return at(from, static_cast<int32_t>(ix.k * width));
    e.movImm(kAddr, ix.k);
    return at(from, kAddr, static_cast<uint8_t>(log2Of(width)));
}

bool heldFloat(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix, bool set) {
    indexUnder(e, heldWord(e, p, st, set ? 2 : 1), ix);
    e.load(kScratch, heldWord(e, p, st, 0));
    const Mem m = itemAt(e, kScratch, ix, 8);
    if (set) e.storeD(m, F(st, 0));
    else e.loadD(F(st, 0), m);
    return true;
}
STEP(hidxf) { return heldFloat(e, st, p, checked(st, byReg(I(st, 1))), false); }
STEP(hidxfk) { return heldFloat(e, st, p, byK(st.ki), false); }
STEP(hsetf) { return heldFloat(e, st, p, checked(st, byReg(I(st, 1))), true); }
// ia = the item: a byte where word 3 is 3 (bytes), an int otherwise.
bool heldWhole(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    indexUnder(e, heldWord(e, p, st, 1), ix);
    if (st.slot2 == kIntsAlone) {
        e.load(kScratch, heldWord(e, p, st, 0));
        e.load(I(st, 0), itemAt(e, kScratch, ix, 8));
        return true;
    }
    const int bytes = e.label(), done = e.label();
    e.load(kScratch2, heldWord(e, p, st, 3));
    e.load(kScratch, heldWord(e, p, st, 0));
    e.addImm(Enc::Subs, zr, kScratch2, 3);
    e.jump(EQ, local(bytes));
    e.load(I(st, 0), itemAt(e, kScratch, ix, 8));
    e.jump(local(done));
    e.bind(bytes);
    e.loadByte(I(st, 0), itemAt(e, kScratch, ix, 1));
    e.bind(done);
    return true;
}
STEP(hidxw) { return heldWhole(e, st, p, checked(st, byReg(I(st, 1)))); }
STEP(hidxwk) { return heldWhole(e, st, p, byK(st.ki)); }
// Items at a register plus a constant (steps_x64.cpp's, 0.9.50382). A context word past an instruction's reach is read
// through x15 (placeAt), and a constant past one's through x16 (addK): each sum is made after the words it is used with.
// Leaving unless the item is under how many may be read (`word` 1) or changed (2).
void checkPast(Encoder& e, const Step& st, const EmitPlace& p, Reg r, int word) {
    if (st.ki < -(int64_t{1} << 27) || st.ki > (int64_t{1} << 27)) throw std::runtime_error("native code: an item's constant past its address's reach");
    e.load(kScratch2, heldWord(e, p, st, word));
    if (st.ki == 0) {
        e.cmp(r, kScratch2);
    } else {
        addK(e, kAddr, r, st.ki);
        e.cmp(kAddr, kScratch2);
    }
    e.jump(HS, exit());
}
// The items' address in x16; gives the register the item's place is in.
Reg placePast(Encoder& e, const Step& st, const EmitPlace& p, Reg r) {
    if (st.ki != 0) addK(e, kScratch2, r, st.ki);
    e.load(kScratch, heldWord(e, p, st, 0));
    return st.ki != 0 ? kScratch2 : r;
}
bool heldFloatAt(Encoder& e, const Step& st, const EmitPlace& p, bool set) {
    if (!st.proven) checkPast(e, st, p, I(st, 1), set ? 2 : 1);
    const Reg ix = placePast(e, st, p, I(st, 1));
    if (set) e.storeD(at(kScratch, ix, 3), F(st, 0));
    else e.loadD(F(st, 0), at(kScratch, ix, 3));
    return true;
}
// The same in a List<float32> (0.10.00002). Leaving unless r + ww_ki is under what it has (native.h, RegionContext::lists): `word` 0 how
// many may be read, 1 changed, 2 and 3 where the first of four may be.
Mem singleWord(Encoder& e, const EmitPlace& p, const Step& st, int w) {
    if (st.slot < 0 || st.slot >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    return ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>((kRegionLists + st.slot) * 4 + w) * 8);
}
void checkSingles(Encoder& e, const Step& st, const EmitPlace& p, Reg r, int word) {
    e.load(kScratch, singleWord(e, p, st, word));
    Reg index = r;
    if (st.ki != 0) addK(e, index = kScratch2, r, st.ki);
    e.cmp(index, kScratch);
    e.jump(HS, exit());
}
void loadFloat32(Encoder& e, VReg v, const Mem& m);
void storeFloat32(Encoder& e, const Mem& m, VReg v);
bool heldFloat32At(Encoder& e, const Step& st, const EmitPlace& p, bool set) {
    if (!st.proven) checkSingles(e, st, p, I(st, 1), set ? 1 : 0);
    const Reg ix = placePast(e, st, p, I(st, 1));
    if (set) storeFloat32(e, at(kScratch, ix, 2), F(st, 0));
    else loadFloat32(e, F(st, 0), at(kScratch, ix, 2));
    return true;
}
STEP(hidxos) { return heldFloat32At(e, st, p, false); }
STEP(hsetos) { return heldFloat32At(e, st, p, true); }
STEP(hidxof) { return heldFloatAt(e, st, p, false); }
STEP(hsetof) { return heldFloatAt(e, st, p, true); }
// The same in a List<int32> (0.10.00002): one set to more than it holds is the VM's, which says so, whatever proved its place.
STEP(hidxo32) {
    if (!st.proven) checkSingles(e, st, p, I(st, 1), 0);
    const Reg ix = placePast(e, st, p, I(st, 1));
    e.loadSWord(I(st, 0), at(kScratch, ix, 2));
    return true;
}
STEP(hseto32) {
    if (!st.proven) checkSingles(e, st, p, I(st, 1), 1);
    e.sxtw(kScratch2, I(st, 0));
    e.cmp(kScratch2, I(st, 0));
    e.jump(NE, exit());
    const Reg ix = placePast(e, st, p, I(st, 1));
    e.store32(at(kScratch, ix, 2), I(st, 0));
    return true;
}
STEP(hidxow) {
    if (!st.proven) checkPast(e, st, p, I(st, 1), 1);
    if (st.slot2 == kIntsAlone) {
        const Reg one = placePast(e, st, p, I(st, 1));
        e.load(I(st, 0), at(kScratch, one, 3));
        return true;
    }
    const int bytes = e.label(), done = e.label();
    e.load(kScratch2, heldWord(e, p, st, 3));
    e.addImm(Enc::Subs, zr, kScratch2, 3);  // (the flags kept: neither an add nor a load sets them)
    const Reg ix = placePast(e, st, p, I(st, 1));
    e.jump(EQ, local(bytes));
    e.load(I(st, 0), at(kScratch, ix, 3));
    e.jump(local(done));
    e.bind(bytes);
    e.loadByte(I(st, 0), at(kScratch, ix, 0));
    e.bind(done);
    return true;
}
// The other way: into ints of eight bytes alone (kIntsAlone).
STEP(hsetow) {
    if (!st.proven) checkPast(e, st, p, I(st, 1), 2);
    const Reg ix = placePast(e, st, p, I(st, 1));
    e.store(at(kScratch, ix, 3), I(st, 0));
    return true;
}
STEP(hchkat) {
    if (st.slot2 > 2) {  // (a List<float32>'s: 3 how many may be read, 4 changed, 5 and 6 where the first of four may be)
        checkSingles(e, st, p, I(st, 0), static_cast<int>(st.slot2) - 3);
        return true;
    }
    checkPast(e, st, p, I(st, 0), static_cast<int>(st.slot2));
    return true;
}
// (As steps_x64.cpp's.)
STEP(hchkall) {
    const int each = e.label(), fine = e.label();
    e.load(kScratch, st.slot2 > 2 ? singleWord(e, p, st, static_cast<int>(st.slot2) - 3) : heldWord(e, p, st, static_cast<int>(st.slot2)));
    e.alu(Enc::Orr, kScratch2, I(st, 0), I(st, 1));
    e.alu(Enc::Orr, kScratch2, kScratch2, I(st, 2));
    e.alu(Enc::Orr, kScratch2, kScratch2, I(st, 3));
    cmpK(e, kScratch2, 0);
    e.jump(LT, local(each));  // (one is below 0: K past it might not be)
    addK(e, kScratch2, kScratch2, st.ki);
    e.cmp(kScratch2, kScratch);
    e.jump(LO, local(fine));
    e.bind(each);
    for (int k = 0; k < 4; k++) {
        cmpK(e, I(st, k), 0);
        e.jump(LT, exit());
        addK(e, kScratch2, I(st, k), st.ki);
        e.cmp(kScratch2, kScratch);
        e.jump(HS, exit());
    }
    e.bind(fine);
    return true;
}
// A loop's bounds checked once before it (emitter plan part 10): ia = a held list's size, how many may be read
// (ww_slot2 1) or changed (2); leaving unless ia >= K, or unless ia <= ib.
// An int's bit counts in its own register (emitter plan part 11.3): CLZ, and RBIT then CLZ, ARMv8.0's own; the ones
// counted by NEON's CNT a byte at a time and ADDV summing the eight.
STEP(popcnti) {
    (void)p;
    e.fmovFromX(kF1, I(st, 0));
    e.cnt8(kF1, kF1);
    e.addv8(kF1, kF1);
    e.fmovToX(I(st, 0), kF1);
    return true;
}
STEP(lzcnti) {
    (void)p;
    e.clz(I(st, 0), I(st, 0));
    return true;
}
STEP(tzcnti) {
    (void)p;
    e.rbit(I(st, 0), I(st, 0));
    e.clz(I(st, 0), I(st, 0));
    return true;
}
// ia = a string's hashCode() (steps_x64.cpp's hashstr): its hash where worked out, else the C++ step's.
STEP(hashstr) {
    const int slow = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch2, placeAt(e, kScratch, Lay::kObjType, 1));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeString);
    e.jump(NE, local(slow));
    e.load(kScratch2, placeAt(e, kScratch, Lay::kStringHash, 8));
    e.cbz(kScratch2, local(slow));
    e.loadSWord(I(st, 0), placeAt(e, kScratch, Lay::kStringHash, 4));
    slowPart(e, slow, st, p);
    return true;
}
// A list of values looked at once (part 11): the C++ step's.
STEP(lookv) {
    callStep(e, st, p);
    return true;
}
// Slot ww_slot2 = item ic of the list of values held as ww_slot (steps_x64.cpp's hidxv).
STEP(hidxv) {
    const Index ix = checked(st, byReg(I(st, 0)));
    indexUnder(e, heldWord(e, p, st, 1), ix);
    e.load(kScratch, heldWord(e, p, st, 0));
    e.loadQ(kF1, itemAt(e, kScratch, ix, 16));
    e.storeQ(slotAt(e, st.slot2, 0, 16), kF1);
    return true;
}
// A char against a constant one (steps_x64.cpp's eqchk): the C++ step's here.
STEP(eqchk) {
    callStep(e, st, p);
    return true;
}
// Part 11.4's strings compared (steps_x64.cpp's cmpstr, cmpstrk): the C++ steps' here.
STEP(cmpstrk) {
    callStep(e, st, p);
    return true;
}
STEP(cmpstr) {
    callStep(e, st, p);
    return true;
}
// Whether a std::vector is three words (its first item's address, its end's and its room's end), as both standard
// libraries ww is built with keep it (part 11.2 adds to a list's values in the code where so).
bool vectorAsWords() {
    static const bool same = [] {
        std::vector<std::array<uint64_t, 2>> v;
        v.reserve(3);
        v.push_back({});
        uint64_t words[3];
        std::memcpy(words, &v, sizeof words);
        return sizeof v == sizeof words && words[0] == reinterpret_cast<uint64_t>(v.data()) && words[1] == reinterpret_cast<uint64_t>(v.data() + 1) &&
               words[2] == reinterpret_cast<uint64_t>(v.data() + v.capacity());
    }();
    return same;
}
// An object added to a list in the code itself (emitter plan part 11.2), as steps_x64.cpp's pusho: the list in slot
// ww_slot one of values, its core's outside any parallel section, not frozen, no enum being made; the value an object
// of a class; room for one more: the value copied in, the end moved on, 16 bytes counted; true to the answer's slot.
STEP(pusho) {
    if (!vectorAsWords()) {
        callStep(e, st, p);
        return true;
    }
    const int64_t value = st.slot2 & 0xFFFFFF, answer = (st.slot2 >> 24) & 0xFFFF;
    const int slow = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch2, placeAt(e, kScratch, Lay::kObjType, 1));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeList);
    e.jump(NE, local(slow));
    e.load(kScratch2, placeAt(e, kScratch, Lay::kListPack, 8));
    e.cbnz(kScratch2, local(slow));
    e.loadByte(kScratch2, placeAt(e, kScratch, Lay::kObjCore, 1));
    e.cbnz(kScratch2, local(slow));
    e.loadByte(kScratch2, placeAt(e, kScratch, Lay::kObjFrozen, 1));
    e.cbnz(kScratch2, local(slow));
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cbnz(kScratch2, local(slow));
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, shared)));
    e.load(kScratch2, placeAt(e, kScratch2, static_cast<int64_t>(offsetof(RegionShared, pendingEnums)), 8));
    e.load32(kScratch2, placeAt(e, kScratch2, 0, 4));
    e.cbnz(kScratch2, local(slow));
    kindOf(e, kScratch2, value);
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch2, slotAt(e, value, 8, 8));
    e.loadByte(kScratch2, placeAt(e, kScratch2, Lay::kObjType, 1));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeInstance);
    e.jump(NE, local(slow));
    e.load(kScratch2, placeAt(e, kScratch, Lay::kListItems + 8, 8));
    e.load(kAddr, placeAt(e, kScratch, Lay::kListItems + 16, 8));
    e.cmp(kScratch2, kAddr);
    e.jump(HS, local(slow));
    e.loadQ(kF1, slotAt(e, value, 0, 16));
    e.storeQ(placeAt(e, kScratch2, 0, 16), kF1);
    e.addImm(Enc::Add, kScratch2, kScratch2, 16);
    e.store(placeAt(e, kScratch, Lay::kListItems + 8, 8), kScratch2);
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, shared)));
    e.load(kScratch, placeAt(e, kScratch, static_cast<int64_t>(offsetof(RegionShared, made)), 8));
    e.load(kScratch2, placeAt(e, kScratch, 0, 8));
    e.addImm(Enc::Add, kScratch2, kScratch2, 16);
    e.store(placeAt(e, kScratch, 0, 8), kScratch2);
    e.movz(kScratch, 1, 0);
    storeSlot(e, answer, Lay::kKindBool, kScratch);
    slowPart(e, slow, st, p);
    return true;
}
// An object made in the code (emitter plan part 11), as steps_x64.cpp's mkobjq: a block of its size from the thread's
// pool (its list of free ones, else cut from its chunk), the plan's ready object copied in 16 bytes at a time, its
// core, the VM's list and count (past the collection's count, the VM's flag); slot ww_slot = it. The VM's maker where
// the pool has none at hand, or the class's shape is not the plan's any more.
bool madeInCode(const ObjectPlan& plan) {
    const size_t bytes = plan.ready.size() * 8;
    return bytes != 0 && bytes <= static_cast<size_t>(Lay::kPoolLargest) && bytes % 16 == 0 && plan.shapeAt != nullptr;
}
void makeInCode(Encoder& e, const EmitPlace& p, const ObjectPlan& plan, int64_t to, int slow) {
    const size_t bytes = plan.ready.size() * 8;
    const int cut = e.label(), have = e.label(), counted = e.label();
    const int64_t freeAt = Lay::kPoolFree + static_cast<int64_t>(bytes / 16) * 8;
    e.movImm(kScratch, static_cast<int64_t>(reinterpret_cast<intptr_t>(plan.shapeAt)));
    e.load32(kScratch, placeAt(e, kScratch, 0, 4));
    cmpK(e, kScratch, static_cast<int64_t>(plan.shape));
    e.jump(NE, local(slow));
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, shared)));
    e.load(kScratch, placeAt(e, kScratch, static_cast<int64_t>(offsetof(RegionShared, pool)), 8));
    e.cbz(kScratch, local(slow));
    e.load(kScratch2, placeAt(e, kScratch, freeAt, 8));
    e.cbz(kScratch2, local(cut));
    e.load(kAddr, placeAt(e, kScratch2, 0, 8));
    e.store(placeAt(e, kScratch, freeAt, 8), kAddr);
    e.jump(local(have));
    e.bind(cut);
    e.load(kScratch2, placeAt(e, kScratch, Lay::kPoolCut, 8));
    e.addImm(Enc::Add, kAddr, kScratch2, static_cast<int64_t>(bytes));
    e.fmovFromX(kF1, kScratch2);
    e.load(kScratch2, placeAt(e, kScratch, Lay::kPoolCutEnd, 8));
    e.cmp(kAddr, kScratch2);
    e.jump(HI, local(slow));
    e.store(placeAt(e, kScratch, Lay::kPoolCut, 8), kAddr);
    e.fmovToX(kScratch2, kF1);
    e.bind(have);
    for (size_t o = 0; o < bytes; o += 16) {
        e.loadQK(kF1, *reinterpret_cast<const uint8_t(*)[16]>(reinterpret_cast<const uint8_t*>(plan.ready.data()) + o));
        e.storeQ(placeAt(e, kScratch2, static_cast<int64_t>(o), 16), kF1);
    }
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, core)));
    e.storeByte(placeAt(e, kScratch2, 16 + plan.coreAt, 1), kScratch);
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, shared)));
    e.load(kScratch, placeAt(e, kScratch, static_cast<int64_t>(offsetof(RegionShared, objects)), 8));
    e.load(kAddr, placeAt(e, kScratch, 0, 8));
    e.store(placeAt(e, kScratch2, 16 + plan.nextAt, 8), kAddr);
    e.addImm(Enc::Add, kScratch2, kScratch2, 16);
    e.store(placeAt(e, kScratch, 0, 8), kScratch2);
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, shared)));
    e.load(kScratch, placeAt(e, kScratch, static_cast<int64_t>(offsetof(RegionShared, made)), 8));
    e.load(kAddr, placeAt(e, kScratch, 0, 8));
    e.addImm(Enc::Add, kAddr, kAddr, static_cast<int64_t>(plan.counted));
    e.store(placeAt(e, kScratch, 0, 8), kAddr);
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, shared)));
    e.load(kScratch, placeAt(e, kScratch, static_cast<int64_t>(offsetof(RegionShared, collectAt)), 8));
    e.load(kScratch, placeAt(e, kScratch, 0, 8));
    e.cmp(kAddr, kScratch);
    e.jump(LS, local(counted));
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, attention)));
    e.movz(kAddr, 1, 0);
    e.storeByte(placeAt(e, kScratch, 0, 1), kAddr);
    e.bind(counted);
    e.mov(kScratch, kScratch2);
    storeSlot(e, to, Lay::kKindObj, kScratch);
}
STEP(mkobjq) {
    const ObjectPlan& plan = *reinterpret_cast<const ObjectPlan*>(static_cast<intptr_t>(st.ki));
    if (!madeInCode(plan)) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    makeInCode(e, p, plan, st.slot, slow);
    slowPart(e, slow, st, p);
    return true;
}
// (As steps_x64.cpp's mkobj, 0.10.00049.)
STEP(mkobj) {
    static const bool called = std::getenv("WW_OBJECTS_CALLED") != nullptr;
    const ObjectPlan& plan = *reinterpret_cast<const ObjectPlan*>(static_cast<intptr_t>(st.ki));
    if (called || !madeInCode(plan)) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.movImm(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(plan.cls)));
    e.cmp(kScratch, kScratch2);
    e.jump(NE, local(slow));
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, shared)));
    e.load(kScratch2, placeAt(e, kScratch, static_cast<int64_t>(offsetof(RegionShared, pendingEnums)), 8));
    e.load32(kScratch2, placeAt(e, kScratch2, 0, 4));
    e.cbnz(kScratch2, local(slow));
    e.load(kScratch2, placeAt(e, kScratch, static_cast<int64_t>(offsetof(RegionShared, pendingTypeArgs)), 8));
    e.load(kScratch2, placeAt(e, kScratch2, 0, 8));
    e.cbnz(kScratch2, local(slow));
    makeInCode(e, p, plan, st.slot2, slow);
    slowPart(e, slow, st, p);
    return true;
}
STEP(hsizew) {
    e.load(I(st, 0), heldWord(e, p, st, static_cast<int>(st.slot2)));
    return true;
}
STEP(chkgek) {
    (void)p;
    cmpKs(e, I(st, 0), st.ki);
    e.jump(LT, exit());
    return true;
}
STEP(chkle) {
    (void)p;
    e.cmp(I(st, 0), I(st, 1));
    e.jump(GT, exit());
    return true;
}
// The item = ia: a byte into bytes (checked to be one where `check`), an int otherwise.
bool heldSetWhole(Encoder& e, const Step& st, const EmitPlace& p, bool check) {
    const Index ix = checked(st, byReg(I(st, 1)));
    const Reg a = I(st, 0);
    indexUnder(e, heldWord(e, p, st, 2), ix);
    if (st.slot2 == kIntsAlone) {
        e.load(kScratch, heldWord(e, p, st, 0));
        e.store(itemAt(e, kScratch, ix, 8), a);
        return true;
    }
    const int bytes = e.label(), done = e.label();
    e.load(kScratch2, heldWord(e, p, st, 3));
    e.load(kScratch, heldWord(e, p, st, 0));
    e.addImm(Enc::Subs, zr, kScratch2, 3);
    e.jump(EQ, local(bytes));
    e.store(itemAt(e, kScratch, ix, 8), a);
    e.jump(local(done));
    e.bind(bytes);
    if (check) {
        e.addImm(Enc::Subs, zr, a, 255);
        e.jump(HI, exit());
    }
    e.storeByte(itemAt(e, kScratch, ix, 1), a);
    e.bind(done);
    return true;
}
STEP(hsetwi) { return heldSetWhole(e, st, p, true); }
STEP(hsetwb) { return heldSetWhole(e, st, p, false); }
// The flag = a bool item (a byte, 0 or 1); a bool item = the flag.
STEP(hidxbool) {
    const Index ix = checked(st, byReg(I(st, 0)));
    indexUnder(e, heldWord(e, p, st, 1), ix);
    e.load(kScratch, heldWord(e, p, st, 0));
    e.loadByte(kScratch, itemAt(e, kScratch, ix, 1));
    e.addImm(Enc::Subs, zr, kScratch, 0);
    e.cset(NE, kFlag);
    return true;
}
STEP(hsetbool) {
    const Index ix = checked(st, byReg(I(st, 0)));
    indexUnder(e, heldWord(e, p, st, 2), ix);
    e.load(kScratch, heldWord(e, p, st, 0));
    e.addImm(Enc::Subs, zr, kFlag, 0);
    e.cset(NE, kScratch2);
    e.storeByte(itemAt(e, kScratch, ix, 1), kScratch2);
    return true;
}
// Lists of two- or four-byte whole numbers looked at once: word 3 kHeldNarrow + which (bit 7 set
// where it may be changed), how many may be read from bit 8.
enum class Narrow : uint8_t { S16, U16, S32, U32, F32 };  // (F32: a List<float32>'s, 0.9.50381)
uint8_t narrowWhich(Narrow n) {
    return n == Narrow::S16 ? Lay::kNarrowInt16 : n == Narrow::U16 ? Lay::kNarrowUint16 : n == Narrow::S32 ? Lay::kNarrowInt32 : n == Narrow::U32 ? Lay::kNarrowUint32 : Lay::kNarrowFloat32;
}
int narrowWidth(Narrow n) { return n == Narrow::S16 || n == Narrow::U16 ? 2 : 4; }
void heldNarrowIs(Encoder& e, const Step& st, const EmitPlace& p, Narrow n, const Index& ix, bool change) {
    e.load(kScratch, heldWord(e, p, st, 3));
    e.logicImm(Enc::And, kScratch2, kScratch, change ? 0xFF : 0x7F);
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kHeldNarrow + narrowWhich(n) + (change ? 0x80 : 0));
    e.jump(NE, exit());
    e.shiftImm(Enc::Lsr, kScratch, kScratch, 8);
    indexUnderReg(e, kScratch, ix);
    e.load(kScratch, heldWord(e, p, st, 0));
}
// A 32-bit float read as a float, and a float set as the nearest 32-bit float.
void loadFloat32(Encoder& e, VReg v, const Mem& m) {
    e.loadS(v, m);
    e.fcvtDS(v, v);
}
void storeFloat32(Encoder& e, const Mem& m, VReg v) {
    e.fcvtSD(kF1, v);
    e.storeS(m, kF1);
}
// fa = the 32-bit float item, or the item = fa rounded to the nearest (a List<float32>, 0.9.50381).
bool heldFloat32(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix, bool set) {
    indexUnder(e, singleWord(e, p, st, set ? 1 : 0), ix);
    e.load(kScratch, heldWord(e, p, st, 0));
    const Mem m = itemAt(e, kScratch, ix, 4);
    if (set) storeFloat32(e, m, F(st, 0));
    else loadFloat32(e, F(st, 0), m);
    return true;
}
template <Narrow n>
bool heldNarrowRead(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    heldNarrowIs(e, st, p, n, ix, false);
    const Mem m = itemAt(e, kScratch, ix, narrowWidth(n));
    const Reg a = I(st, 0);
    if (n == Narrow::S16) e.loadSHalf(a, m);
    else if (n == Narrow::U16) e.loadHalf(a, m);
    else if (n == Narrow::S32) e.loadSWord(a, m);
    else e.load32(a, m);
    return true;
}
// The item = ia where it fits: the VM's where not (`leave`); else the item left as it was, as the
// C++ step does. Whether it fits (ia the same cut to the width and widened again) kept in v31.
template <Narrow n>
bool heldNarrowWrite(Encoder& e, const Step& st, const EmitPlace& p, bool leave) {
    const Reg a = I(st, 0);
    const Index ix = byReg(I(st, 1));
    const int skip = e.label();
    if (n == Narrow::S16) e.sxth(kScratch, a);
    else if (n == Narrow::U16) e.uxth(kScratch, a);
    else if (n == Narrow::S32) e.sxtw(kScratch, a);
    else e.mov32(kScratch, a);
    e.cmp(kScratch, a);
    e.cset(NE, kScratch);
    e.fmovFromX(kF1, kScratch);
    heldNarrowIs(e, st, p, n, ix, true);
    e.fmovToX(kScratch2, kF1);
    e.cbnz(kScratch2, leave ? exit() : local(skip));
    const Mem m = itemAt(e, kScratch, ix, narrowWidth(n));
    if (narrowWidth(n) == 2) e.store16(m, a);
    else e.store32(m, a);
    e.bind(skip);
    return true;
}
STEP(hidxn32f) { return heldFloat32(e, st, p, byReg(I(st, 1)), false); }
STEP(hidxnk32f) { return heldFloat32(e, st, p, byK(st.ki), false); }
STEP(hsetn32f) { return heldFloat32(e, st, p, byReg(I(st, 1)), true); }
STEP(hidxn16s) { return heldNarrowRead<Narrow::S16>(e, st, p, byReg(I(st, 1))); }
STEP(hidxn16u) { return heldNarrowRead<Narrow::U16>(e, st, p, byReg(I(st, 1))); }
STEP(hidxn32s) { return heldNarrowRead<Narrow::S32>(e, st, p, byReg(I(st, 1))); }
STEP(hidxn32u) { return heldNarrowRead<Narrow::U32>(e, st, p, byReg(I(st, 1))); }
STEP(hidxnk16s) { return heldNarrowRead<Narrow::S16>(e, st, p, byK(st.ki)); }
STEP(hidxnk16u) { return heldNarrowRead<Narrow::U16>(e, st, p, byK(st.ki)); }
STEP(hidxnk32s) { return heldNarrowRead<Narrow::S32>(e, st, p, byK(st.ki)); }
STEP(hidxnk32u) { return heldNarrowRead<Narrow::U32>(e, st, p, byK(st.ki)); }
STEP(hsetni16s) { return heldNarrowWrite<Narrow::S16>(e, st, p, true); }
STEP(hsetni16u) { return heldNarrowWrite<Narrow::U16>(e, st, p, true); }
STEP(hsetni32s) { return heldNarrowWrite<Narrow::S32>(e, st, p, true); }
STEP(hsetni32u) { return heldNarrowWrite<Narrow::U32>(e, st, p, true); }
STEP(hsetnb16s) { return heldNarrowWrite<Narrow::S16>(e, st, p, false); }
STEP(hsetnb16u) { return heldNarrowWrite<Narrow::U16>(e, st, p, false); }
STEP(hsetnb32s) { return heldNarrowWrite<Narrow::S32>(e, st, p, false); }
STEP(hsetnb32u) { return heldNarrowWrite<Narrow::U32>(e, st, p, false); }
// A whole number read from a list or bytes written to its slot: a byte where the object in
// ww_slot2 is bytes, an int otherwise.
STEP(storew) {
    (void)p;
    const int isBytes = e.label(), notBytes = e.label();
    kindOf(e, kScratch, st.slot2);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(notBytes));
    e.load(kScratch, slotAt(e, st.slot2, 8, 8));
    e.loadByte(kScratch, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kTypeBytes);
    e.jump(EQ, local(isBytes));
    e.bind(notBytes);
    storeSlot(e, st.slot, Lay::kKindInt, I(st, 0));
    e.jump(next());
    e.bind(isBytes);
    storeSlot(e, st.slot, Lay::kKindByte, I(st, 0));
    return true;
}

// ---- Lists and bytes: their commonest kinds here, the rest by the step's C++ ----

// x16 = the object of type `type` slot `slot` holds; to `no` where it holds none.
void objectIn(Encoder& e, int64_t slot, uint8_t type, const Target& no) {
    kindOf(e, kScratch, slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, no);
    e.load(kScratch, slotAt(e, slot, 8, 8));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch2, type);
    e.jump(NE, no);
}
void objectOf(Encoder& e, const Step& st, uint8_t type, const Target& no) { objectIn(e, st.slot, type, no); }
// To `no` where the object in x16 may not be read here: the one lent to the section, or another
// core's (0: no core's, any may).
void mayRead(Encoder& e, const EmitPlace& p, const Target& no) {
    const int fine = e.label();
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, band)));
    e.cmp(kScratch, kScratch2);
    e.jump(EQ, no);
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.cbz(kScratch2, local(fine));
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, no);
    e.bind(fine);
}
// To `no` where the object in x16 may not be changed here: not its core's own, or frozen.
void mayChange(Encoder& e, const EmitPlace& p, const Target& no, bool frozen = true) {
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, no);
    if (frozen) {
        e.loadByte(kScratch2, at(kScratch, Lay::kObjFrozen));
        e.cbnz(kScratch2, no);
    }
}
// To `no` where the object in x16 is the one lent to the section.
void notLent(Encoder& e, const EmitPlace& p, const Target& no) {
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, band)));
    e.cmp(kScratch, kScratch2);
    e.jump(EQ, no);
}
// x16 = the list in x16's packed items of the kind `store`, none null; to `no` where not.
void packOf(Encoder& e, uint8_t store, const Target& no) {
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.cbz(kScratch, no);
    e.loadByte(kScratch2, at(kScratch, Lay::kPackStore));
    e.addImm(Enc::Subs, zr, kScratch2, store);
    e.jump(NE, no);
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNullable));
    e.cbnz(kScratch2, no);
}

// x16 = the items' address of the List<float32> whose pack x16 has, item `ix` in it; else out (0.9.50381).
void float32Items(Encoder& e, const Index& ix) {
    e.loadByte(kScratch2, at(kScratch, Lay::kPackStore));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kStoreNarrow);
    e.jump(NE, exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNarrow));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kNarrowFloat32);
    e.jump(NE, exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNullable));
    e.cbnz(kScratch2, exit());
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
}
// fa = float item ic (or K) of a packed list of floats or 32-bit floats, none null; anything else the VM's.
bool listFloat(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    const int narrow = e.label();
    objectOf(e, st, Lay::kTypeList, exit());
    mayRead(e, p, exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.cbz(kScratch, exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kPackStore));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kStoreFloats);
    e.jump(NE, local(narrow));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNullable));
    e.cbnz(kScratch2, exit());
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.loadD(F(st, 0), itemAt(e, kScratch, ix, 8));
    e.jump(next());
    e.bind(narrow);
    float32Items(e, ix);
    loadFloat32(e, F(st, 0), itemAt(e, kScratch, ix, 4));
    return true;
}
STEP(idxf) { return listFloat(e, st, p, byReg(I(st, 1))); }
STEP(idxfk) { return listFloat(e, st, p, byK(st.ki)); }
// Float item ic = fa: the list its core's own and not frozen, packed floats, none null (one that
// may hold null: the C++ step, which clears the item's bit).
STEP(setf) {
    const int slow = e.label(), narrow = e.label();
    const Index ix = byReg(I(st, 1));
    objectOf(e, st, Lay::kTypeList, exit());
    mayChange(e, p, exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.cbz(kScratch, exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kPackStore));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kStoreFloats);
    e.jump(NE, local(narrow));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNullable));
    e.cbnz(kScratch2, local(slow));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.storeD(itemAt(e, kScratch, ix, 8), F(st, 0));
    e.jump(next());
    e.bind(narrow);  // (a List<float32>)
    float32Items(e, ix);
    storeFloat32(e, itemAt(e, kScratch, ix, 4), F(st, 0));
    slowPart(e, slow, st, p);
    return true;
}
// ia = whole number item ic (or K): a packed list of ints, none null, here; the rest by the C++.
bool listWhole(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    const int slow = e.label();
    objectOf(e, st, Lay::kTypeList, local(slow));
    mayRead(e, p, exit());
    packOf(e, Lay::kStoreInts, local(slow));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.load(I(st, 0), itemAt(e, kScratch, ix, 8));
    slowPart(e, slow, st, p);
    return true;
}
// ia = one of Bytes' whole-number readers at ic (as x86-64's rdbw).
STEP(rdbw) {
    const int64_t width = st.ki & 15;
    if (width != 2 && width != 4 && width != 8) {
        callStep(e, st, p);
        return true;
    }
    const Reg ix = I(st, 1);
    objectOf(e, st, Lay::kTypeBytes, exit());
    e.load(kScratch2, at(kScratch, Lay::kBytesData + 8));
    e.load(kScratch, at(kScratch, Lay::kBytesData));
    e.alu(Enc::Sub, kScratch2, kScratch2, kScratch);
    e.addImm(Enc::Subs, zr, ix, 0);
    e.jump(LT, exit());
    e.addImm(Enc::Sub, kScratch2, kScratch2, width);  // (the last position that holds them: below 0 where none does)
    e.cmp(ix, kScratch2);
    e.jump(GT, exit());
    const Mem m = at(kScratch, ix, 0);
    const Reg a = I(st, 0);
    const bool sign = (st.ki & 16) != 0;
    if (width == 2) sign ? e.loadSHalf(a, m) : e.loadHalf(a, m);
    else if (width == 4) sign ? e.loadSWord(a, m) : e.load32(a, m);
    else e.load(a, m);
    return true;
}
// ic's place in the bytes of slot st.slot = ia, one of Bytes' whole-number writers (as steps.cpp's wrbw): bytes its core's own, holding st.ki & 15
// more from there, and the number one that fits, or out.
STEP(wrbw) {
    const int64_t width = st.ki & 15;
    if (width != 2 && width != 4 && width != 8) {
        callStep(e, st, p);
        return true;
    }
    const Reg v = I(st, 0), ix = I(st, 1);
    const bool sign = (st.ki & 16) != 0;
    if (width != 8) {
        if (width == 4) sign ? e.sxtw(kScratch, v) : e.mov32(kScratch, v);
        else sign ? e.sxth(kScratch, v) : e.uxth(kScratch, v);
        e.cmp(kScratch, v);
        e.jump(NE, exit());
    }
    objectOf(e, st, Lay::kTypeBytes, exit());
    mayChange(e, p, exit(), false);
    e.load(kScratch2, at(kScratch, Lay::kBytesData + 8));
    e.load(kScratch, at(kScratch, Lay::kBytesData));
    e.alu(Enc::Sub, kScratch2, kScratch2, kScratch);
    e.addImm(Enc::Subs, zr, ix, 0);
    e.jump(LT, exit());
    e.addImm(Enc::Sub, kScratch2, kScratch2, width);
    e.cmp(ix, kScratch2);
    e.jump(GT, exit());
    const Mem m = at(kScratch, ix, 0);
    if (width == 2) e.store16(m, v);
    else if (width == 4) e.store32(m, v);
    else e.store(m, v);
    return true;
}
STEP(idxw) { return listWhole(e, st, p, byReg(I(st, 1))); }
STEP(idxwk) { return listWhole(e, st, p, byK(st.ki)); }
STEP(setwi) {
    const int slow = e.label();
    const Index ix = byReg(I(st, 1));
    objectOf(e, st, Lay::kTypeList, local(slow));
    mayChange(e, p, local(slow));
    packOf(e, Lay::kStoreInts, local(slow));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.store(itemAt(e, kScratch, ix, 8), I(st, 0));
    slowPart(e, slow, st, p);
    return true;
}
// A byte into bytes, its core's own, here; anything else by the C++ step.
STEP(setwb) {
    const int slow = e.label();
    const Index ix = byReg(I(st, 1));
    objectOf(e, st, Lay::kTypeBytes, local(slow));
    mayChange(e, p, local(slow), false);
    e.load(kScratch2, at(kScratch, Lay::kBytesData + 8));
    e.load(kScratch, at(kScratch, Lay::kBytesData));
    e.alu(Enc::Sub, kScratch2, kScratch2, kScratch);
    indexUnderReg(e, kScratch2, ix);
    e.storeByte(itemAt(e, kScratch, ix, 1), I(st, 0));
    slowPart(e, slow, st, p);
    return true;
}
// ia = the size of a packed list here; any other list, bytes or a string by the C++ step.
STEP(sizew) {
    const int slow = e.label(), list = e.label();
    // (A string's: its length, as steps_x64.cpp's.)
    kindOf(e, kScratch, st.slot);
    cmpK(e, kScratch, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    cmpK(e, kScratch2, Lay::kTypeString);
    e.jump(NE, local(list));
    e.load(I(st, 0), at(kScratch, Lay::kStringLength));
    e.jump(next());
    e.bind(list);
    cmpK(e, kScratch2, Lay::kTypeList);
    e.jump(NE, local(slow));
    mayRead(e, p, exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.cbz(kScratch, local(slow));
    e.load(I(st, 0), at(kScratch, Lay::kPackCount));
    slowPart(e, slow, st, p);
    return true;
}
// x16 = the list an iterator in x16 goes over (the iterator kept in v31); out where it goes over
// none, or the one lent to the section.
void iteratorList(Encoder& e, const EmitPlace& p, Target notList = exit()) {
    e.fmovFromX(kF1, kScratch);
    e.loadByte(kScratch2, at(kScratch, Lay::kIterSource));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, at(kScratch, Lay::kIterSource + 8));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeList);
    e.jump(NE, notList);  // (kScratch the source: iterPacked's ints look for a range there, 0.9.50321)
    (void)p;
}
// The next item of a for over a packed list of floats (ints), none null, into fa (ia); to the
// jump's target where there are no more.
bool iterPacked(Encoder& e, const Step& st, const EmitPlace& p, uint8_t store) {
    // (Ints: or a range's next number, 0.9.50321, as steps.cpp's iteri.)
    const int range = e.label();
    const bool ints = store == Lay::kStoreInts;
    objectOf(e, st, Lay::kTypeIterator, exit());
    iteratorList(e, p, ints ? local(range) : exit());
    notLent(e, p, exit());
    packOf(e, store, exit());
    e.fmovToX(kScratch2, kF1);
    e.load(kScratch2, at(kScratch2, Lay::kIterIndex));
    e.load(kAddr, at(kScratch, Lay::kPackCount));
    e.cmp(kScratch2, kAddr);
    e.jump(HS, region(st.jump));
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    if (store == Lay::kStoreFloats) e.loadD(F(st, 0), at(kScratch, kScratch2, 3));
    else e.load(I(st, 0), at(kScratch, kScratch2, 3));
    e.fmovToX(kScratch, kF1);
    e.load(kScratch2, at(kScratch, Lay::kIterIndex));
    e.addImm(Enc::Add, kScratch2, kScratch2, 1);
    e.store(at(kScratch, Lay::kIterIndex), kScratch2);
    if (ints) {
        e.jump(next());
        e.bind(range);
        e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeRange);  // (kScratch2 the source's type, as iteratorList left it)
        e.jump(NE, exit());
        e.fmovToX(kAddr, kF1);
        e.load(kScratch2, at(kAddr, Lay::kIterRemaining));
        cmpKs(e, kScratch2, 0);
        e.jump(LE, region(st.jump));
        e.addImm(Enc::Sub, kScratch2, kScratch2, 1);
        e.store(at(kAddr, Lay::kIterRemaining), kScratch2);
        e.load(I(st, 0), at(kAddr, Lay::kIterNextValue));
        e.load(kScratch, at(kScratch, Lay::kRangeStep));
        e.alu(Enc::Add, kScratch, kScratch, I(st, 0));
        e.store(at(kAddr, Lay::kIterNextValue), kScratch);
    }
    return true;
}
STEP(iterf) { return iterPacked(e, st, p, Lay::kStoreFloats); }
// Slot ww_slot2 = item ix of the list in slot ww_slot, of a list kept as values, here, as steps_x64.cpp's listValue; a packed list's by the
// C++ step. (WW_ITEMS_CALLED=1: all by it.)
bool listValue(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    static const bool called = std::getenv("WW_ITEMS_CALLED") != nullptr;
    if (called || (ix.isK && ix.k > 2000)) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    objectOf(e, st, Lay::kTypeList, local(slow));
    mayRead(e, p, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kListPack));
    e.cbnz(kScratch2, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kListItems + 8));
    e.load(kScratch, at(kScratch, Lay::kListItems));
    e.alu(Enc::Sub, kScratch2, kScratch2, kScratch);
    e.shiftImm(Enc::Lsr, kScratch2, kScratch2, 4);
    indexUnderReg(e, kScratch2, ix);
    if (ix.isK) {
        e.loadQ(kF2, at(kScratch, static_cast<int>(ix.k < 0 ? 0 : ix.k * 16)));
    } else {
        e.shiftImm(Enc::Lsl, kScratch2, ix.r, 4);
        e.alu(Enc::Add, kScratch, kScratch, kScratch2);
        e.loadQ(kF2, at(kScratch));
    }
    e.storeQ(slotAt(e, st.slot2, 0, 16), kF2);
    slowPart(e, slow, st, p);
    return true;
}
STEP(idxv) { return listValue(e, st, p, byReg(I(st, 0))); }
STEP(idxvk) { return listValue(e, st, p, byK(st.ki)); }
// (As steps_x64.cpp's setv, 0.10.00049.)
STEP(setv) {
    static const bool called = std::getenv("WW_ITEMS_CALLED") != nullptr;
    if (called) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    objectOf(e, st, Lay::kTypeList, local(slow));
    e.load(kScratch2, placeAt(e, kScratch, Lay::kListPack, 8));
    e.cbnz(kScratch2, local(slow));
    e.loadByte(kScratch2, placeAt(e, kScratch, Lay::kObjCore, 1));
    e.cbnz(kScratch2, local(slow));
    e.loadByte(kScratch2, placeAt(e, kScratch, Lay::kObjFrozen, 1));
    e.cbnz(kScratch2, local(slow));
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cbnz(kScratch2, local(slow));
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, band)));
    e.cmp(kScratch, kScratch2);
    e.jump(EQ, local(slow));
    kindOf(e, kScratch2, st.slot2);
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindRef);
    e.jump(EQ, local(slow));
    e.load(kScratch2, placeAt(e, kScratch, Lay::kListItems + 8, 8));
    e.load(kScratch, placeAt(e, kScratch, Lay::kListItems, 8));
    e.alu(Enc::Sub, kScratch2, kScratch2, kScratch);
    e.shiftImm(Enc::Lsr, kScratch2, kScratch2, 4);
    e.cmp(I(st, 0), kScratch2);
    e.jump(HS, local(slow));
    e.shiftImm(Enc::Lsl, kScratch2, I(st, 0), 4);
    e.alu(Enc::Add, kScratch, kScratch, kScratch2);
    e.loadQ(kF1, slotAt(e, st.slot2, 0, 16));
    e.storeQ(placeAt(e, kScratch, 0, 16), kF1);
    slowPart(e, slow, st, p);
    return true;
}
STEP(iteri) { return iterPacked(e, st, p, Lay::kStoreInts); }
// The next item of a for over a list kept as values, copied to slot ww_slot2; to the jump's target
// where there are no more. A packed list by the C++ step.
STEP(iterv) {
    const int packed = e.label();
    objectOf(e, st, Lay::kTypeIterator, exit());
    {  // (A piece's band only, none once its section is cancelled, as x86-64's iterv.)
        const int going = e.label();
        e.load(kScratch2, at(kScratch, Lay::kIterIndex));
        e.load(kAddr, at(kScratch, Lay::kIterEnd));
        e.cmp(kScratch2, kAddr);
        e.jump(HS, region(st.jump));
        e.load(kScratch2, at(kScratch, Lay::kIterStop));
        e.cbz(kScratch2, local(going));
        e.loadByte(kScratch2, at(kScratch2, 0));
        cmpK(e, kScratch2, 0);
        e.jump(NE, region(st.jump));
        e.bind(going);
    }
    iteratorList(e, p);
    e.load(kScratch2, at(kScratch, Lay::kListPack));
    e.cbnz(kScratch2, local(packed));
    e.fmovToX(kScratch2, kF1);
    e.load(kScratch2, at(kScratch2, Lay::kIterIndex));
    e.shiftImm(Enc::Lsl, kScratch2, kScratch2, 4);
    e.load(kAddr, at(kScratch, Lay::kListItems));
    e.alu(Enc::Add, kScratch2, kScratch2, kAddr);
    e.load(kAddr, at(kScratch, Lay::kListItems + 8));
    e.cmp(kScratch2, kAddr);
    e.jump(HS, region(st.jump));
    e.loadQ(kF2, at(kScratch2));
    e.storeQ(slotAt(e, st.slot2, 0, 16), kF2);
    e.fmovToX(kScratch, kF1);
    e.load(kScratch2, at(kScratch, Lay::kIterIndex));
    e.addImm(Enc::Add, kScratch2, kScratch2, 1);
    e.store(at(kScratch, Lay::kIterIndex), kScratch2);
    slowPart(e, packed, st, p);
    return true;
}

// ia (fa) added to a packed list of ints (floats), none null, its core's own, not frozen, not the
// one lent to the section, with room for it; slot ww_slot2 = true. Anything else by the C++ step.
// `held` (hpushi, hpushf): the pack looked at once (lookadd), only its room checked; steps_x64.cpp's pushPacked.
bool pushPacked(Encoder& e, const Step& st, const EmitPlace& p, uint8_t store, bool held = false) {
    const int slow = e.label();
    if (held) {
        if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
        e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki) * 32));
        e.cbz(kScratch, local(slow));
    } else {
        objectOf(e, st, Lay::kTypeList, local(slow));
        mayChange(e, p, local(slow));
        notLent(e, p, local(slow));
        packOf(e, store, local(slow));
    }
    e.load(kScratch2, at(kScratch, Lay::kPackBlock + 16));
    e.load(kAddr, at(kScratch, Lay::kPackBlock + 8));
    e.alu(Enc::Sub, kScratch2, kScratch2, kAddr);
    const int width = store == Lay::kStoreNarrow ? 4 : 8;  // (kStoreNarrow: a List<float32>)
    e.addImm(Enc::Subs, zr, kScratch2, width);
    e.jump(LO, local(slow));
    if (store == Lay::kStoreNarrow) storeFloat32(e, at(kAddr), F(st, 0));
    else if (store == Lay::kStoreFloats) e.storeD(at(kAddr), F(st, 0));
    else e.store(at(kAddr), I(st, 0));
    e.addImm(Enc::Add, kAddr, kAddr, width);
    e.store(at(kScratch, Lay::kPackBlock + 8), kAddr);
    e.load(kScratch2, at(kScratch, Lay::kPackCount));
    e.addImm(Enc::Add, kScratch2, kScratch2, 1);
    e.store(at(kScratch, Lay::kPackCount), kScratch2);
    if (st.kf == 0) {  // (kf 1: the true dropped at once; steps_x64.cpp's pushPacked)
        e.movz(kScratch, 1, 0);
        storeSlot(e, st.slot2, Lay::kKindBool, kScratch);
    }
    slowPart(e, slow, st, p);
    return true;
}
STEP(pushi) { return pushPacked(e, st, p, Lay::kStoreInts); }
STEP(pushf) { return pushPacked(e, st, p, Lay::kStoreFloats); }
STEP(hpushi) { return pushPacked(e, st, p, Lay::kStoreInts, true); }
STEP(hpushf) { return pushPacked(e, st, p, Lay::kStoreFloats, true); }
STEP(hpushn32f) { return pushPacked(e, st, p, Lay::kStoreNarrow, true); }  // (a List<float32>, as lookadd looked for)
// A list added to looked at once (steps.cpp's lookadd): its C++, once as the region starts.
STEP(lookadd) {
    callStep(e, st, p);
    return true;
}

// ---- An object's fields ----

// x16 = the place of the field the cache word at ww_ki says, in the object of a class slot ww_slot
// holds, its layout the one the cache saw, where this core may read (change) it; v31 = the cache's
// word. Anything else the VM's.
// (Of another layout than the cache's, to label `otherShape` where one is given, 0.9.50371: the C++ step, as steps_x64.cpp's.)
void fieldAt(Encoder& e, const Step& st, const EmitPlace& p, bool change = false, int otherShape = -1) {
    const int fine = e.label();
    objectOf(e, st, Lay::kTypeInstance, exit());
    e.movRef(kScratch2, Ref{RefKind::Cache, static_cast<uint64_t>(st.ki)});
    e.load(kScratch2, at(kScratch2));
    e.fmovFromX(kF1, kScratch2);
    e.shiftImm(Enc::Lsr, kScratch2, kScratch2, 32);
    e.load32(kAddr, at(kScratch, Lay::kInstShape));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, otherShape >= 0 ? local(otherShape) : exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    if (!change) e.cbz(kScratch2, local(fine));  // (read: no core's, or this one's; changed: this one's)
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, exit());
    e.bind(fine);
    e.fmovToX(kScratch2, kF1);
    e.ubfm(kScratch2, kScratch2, 16, 31);  // (bits 16 to 31)
    e.alu(Enc::Add, kScratch, kScratch, kScratch2);
}
// The field's number of kind `kind`, at x16 (kept as its payload alone: the cache's bit 7, its kind
// in bits 0 and 1) or at x16 + 8 (kept as a value, its kind its first byte); else the VM's. Leaves
// x16 at the payload.
void numberField(Encoder& e, uint8_t kind) {
    const int asValue = e.label(), done = e.label();
    e.fmovToX(kScratch2, kF1);
    e.tbz(kScratch2, 7, local(asValue));
    e.logicImm(Enc::And, kScratch2, kScratch2, 3);
    e.addImm(Enc::Subs, zr, kScratch2, kind);
    e.jump(NE, exit());
    e.jump(local(done));
    e.bind(asValue);
    e.loadByte(kScratch2, at(kScratch));
    e.addImm(Enc::Subs, zr, kScratch2, kind);
    e.jump(NE, exit());
    e.addImm(Enc::Add, kScratch, kScratch, 8);
    e.bind(done);
}
int otherShapeOf(Encoder& e, const Step& st) { return st.ret != 0 ? e.label() : -1; }
void readOtherShape(Encoder& e, const Step& st, const EmitPlace& p, int otherShape) {
    if (otherShape < 0) return;
    slowPart(e, otherShape, st, p);
}
STEP(getpi) {
    const int other = otherShapeOf(e, st);
    fieldAt(e, st, p, false, other);
    numberField(e, Lay::kKindInt);
    e.load(I(st, 0), at(kScratch));
    readOtherShape(e, st, p, other);
    return true;
}
STEP(getpf) {
    const int other = otherShapeOf(e, st);
    fieldAt(e, st, p, false, other);
    numberField(e, Lay::kKindFloat);
    e.loadD(F(st, 0), at(kScratch));
    readOtherShape(e, st, p, other);
    return true;
}
// Slot ww_slot2 = a field of any kind, as the VM copies it: kept as its payload alone (its kind in
// the cache's bits 0 and 1), or as a value (not a Ref or unset: the VM's).
STEP(getpv) {
    const int asValue = e.label(), other = otherShapeOf(e, st);
    fieldAt(e, st, p, false, other);
    e.fmovToX(kScratch2, kF1);
    e.tbz(kScratch2, 7, local(asValue));
    e.logicImm(Enc::And, kScratch2, kScratch2, 3);
    e.load(kScratch, at(kScratch));
    e.storePair(pairAt(e, kBase, slotOffset(st.slot2)), kScratch2, kScratch);
    e.jump(next());
    e.bind(asValue);
    e.loadByte(kScratch2, at(kScratch));
    if (st.kf == 0) {  // (else a Ref taken as it is: GET_OWN_REF's, GET_PROP_REF's, 0.9.50277)
        e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindRef);
        e.jump(EQ, exit());
    }
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindUndefined);
    e.jump(EQ, exit());
    e.loadQ(kF2, at(kScratch));
    e.storeQ(slotAt(e, st.slot2, 0, 16), kF2);
    readOtherShape(e, st, p, other);
    return true;
}
// A number written to a field, as the VM's SetProp does at once: kept as its payload alone (its
// kind the field's; no bit for whether it is set), or as a value of a field declared with no type
// or that number's type, no other bit in the cache's word; the rest by the C++ step, or the VM's.
bool setNumber(Encoder& e, const Step& st, const EmitPlace& p, uint8_t kind, uint8_t typeId) {
    const int slow = e.label(), asValue = e.label(), typed = e.label();
    fieldAt(e, st, p, true, st.ret != 0 ? slow : -1);
    e.fmovToX(kScratch2, kF1);
    e.tbz(kScratch2, 7, local(asValue));
    e.logicImm(Enc::Ands, zr, kScratch2, 0x60);
    e.jump(NE, local(slow));
    e.logicImm(Enc::And, kScratch2, kScratch2, 3);
    e.addImm(Enc::Subs, zr, kScratch2, kind);
    e.jump(NE, exit());
    if (kind == Lay::kKindFloat) e.storeD(at(kScratch), F(st, 0));
    else e.store(at(kScratch), I(st, 0));
    e.jump(next());
    e.bind(asValue);
    e.logicImm(Enc::Ands, zr, kScratch2, 3);
    e.jump(NE, local(slow));
    e.ubfm(kScratch2, kScratch2, 8, 15);  // (bits 8 to 15: the type)
    e.cbz(kScratch2, local(typed));
    e.addImm(Enc::Subs, zr, kScratch2, typeId);
    e.jump(EQ, local(typed));
    e.addImm(Enc::Subs, zr, kScratch2, 3);  // (kTypeNumber)
    e.jump(NE, exit());
    e.bind(typed);
    if (kind == Lay::kKindFloat) e.fmovToX(kAddr, F(st, 0));
    e.movz(kScratch2, kind, 0);
    e.storePair(at(kScratch), kScratch2, kind == Lay::kKindFloat ? kAddr : I(st, 0));
    slowPart(e, slow, st, p);
    return true;
}
STEP(setpi) { return setNumber(e, st, p, Lay::kKindInt, Lay::kTypeIdInt); }
STEP(setpf) { return setNumber(e, st, p, Lay::kKindFloat, Lay::kTypeIdFloat); }

// ---- Slots set, globals, held fields, values' fields, boxes ----

bool setBool(Encoder& e, const Step& st, int v) {
    e.movz(kScratch, static_cast<uint16_t>(v), 0);
    storeSlot(e, st.slot, Lay::kKindBool, kScratch);
    return true;
}
STEP(setraw) {
    (void)p;
    e.movImm(kScratch2, st.ki);
    e.movImm(kScratch, st.ret);
    e.storePair(pairAt(e, kBase, slotOffset(st.slot)), kScratch2, kScratch);
    return true;
}
STEP(settrue) { (void)p; return setBool(e, st, 1); }
STEP(setfalse) { (void)p; return setBool(e, st, 0); }
STEP(notnull) {
    (void)p;
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindNull);
    e.jump(EQ, exit());
    return true;
}
// KeepLocal: the VM's where the slot holds a Ref to a place of the frame's (which it copies).
STEP(keepl) {
    (void)p;
    const int fine = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindRef);
    e.jump(NE, local(fine));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kTypePlaces);
    e.jump(EQ, exit());
    e.bind(fine);
    return true;
}
// Global ww_ki's slot: the globals in x16, its place's offset returned.
int64_t globalAt(Encoder& e, const Step& st, const EmitPlace& p) {
    if (st.ki < 0 || st.ki > INT32_MAX / 16 - 1) throw std::runtime_error("native code: a global too far for an instruction to reach");
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, globals)));
    return st.ki * 16;
}
STEP(getg) {
    const int64_t g = globalAt(e, st, p);
    e.loadByte(kScratch2, placeAt(e, kScratch, g, 1));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindUndefined);
    e.jump(EQ, exit());
    e.loadQ(kF2, placeAt(e, kScratch, g, 16));
    e.storeQ(slotAt(e, st.slot2, 0, 16), kF2);
    return true;
}
// Slot ww_slot2 = the variable the function captures as its upvalue ww_ki (as x86-64's getuv).
STEP(getuv) {
    if (st.ki < 0 || st.ki > INT32_MAX / 8 - 1) throw std::runtime_error("native code: a captured variable too far for an instruction to reach");
    e.load(kScratch, ctxAt(e, p, offsetof(RegionContext, upvalues)));
    e.load(kScratch, placeAt(e, kScratch, st.ki * 8, 8));
    e.load(kScratch, at(kScratch, Lay::kUpvalueLocation));
    e.loadQ(kF2, at(kScratch, 0));
    e.storeQ(slotAt(e, st.slot2, 0, 16), kF2);
    return true;
}
// The flag = whether slot ww_slot holds an object of exactly the class global ww_ki holds.
STEP(clsflag) {
    const int done = e.label();
    e.movz(kFlag, 0, 0);
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch2, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch, at(kScratch2, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kTypeInstance);
    e.jump(NE, local(done));
    e.fmovFromX(kF1, kScratch2);
    const int64_t g = globalAt(e, st, p);
    e.loadByte(kScratch2, placeAt(e, kScratch, g, 1));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch, placeAt(e, kScratch, g + 8, 8));
    e.fmovToX(kScratch2, kF1);
    e.load(kScratch2, at(kScratch2, Lay::kInstClass));
    e.cmp(kScratch, kScratch2);
    e.cset(EQ, kFlag);
    e.bind(done);
    return true;
}
// Values kept in the region's context (RegionContext::kept, part 8): as steps_x64.cpp's.
Mem keptCell(Encoder& e, const EmitPlace& p, int64_t cell) {
    if (cell < 0 || cell >= kRegionKept) throw std::runtime_error("native code: a value kept past those a region has");
    return ctxAt(e, p, offsetof(RegionContext, kept) + static_cast<size_t>(cell) * 16, 16);
}
STEP(cellv) {
    e.loadQ(kF2, slotAt(e, st.slot2, 0, 16));
    e.storeQ(keptCell(e, p, st.slot), kF2);
    return true;
}
STEP(cellk) {
    e.movImm(kScratch, st.ret);
    e.loadQ(kF2, at(kScratch));
    e.storeQ(keptCell(e, p, st.slot), kF2);
    return true;
}
STEP(cellc) {
    e.loadQ(kF2, keptCell(e, p, st.slot2));
    e.storeQ(keptCell(e, p, st.slot), kF2);
    return true;
}
STEP(vcell) {
    e.loadQ(kF2, keptCell(e, p, st.slot2));
    e.storeQ(slotAt(e, st.slot, 0, 16), kF2);
    return true;
}
STEP(slotk) {
    (void)p;
    e.movImm(kScratch, st.ret);
    e.loadQ(kF2, at(kScratch));
    e.storeQ(slotAt(e, st.slot, 0, 16), kF2);
    return true;
}
STEP(boxc) {
    if (st.ret == 1) {  // (a bool's one byte: ObjectPlan::Argument::asByte)
        e.loadByte(kScratch2, ctxAt(e, p, offsetof(RegionContext, kept) + static_cast<size_t>(st.slot2) * 16 + 8, 1));
        e.load(kScratch, slotAt(e, st.slot, 8, 8));
        e.storeByte(placeAt(e, kScratch, Lay::kValueData + st.ki, 1), kScratch2);
        return true;
    }
    e.loadQ(kF2, keptCell(e, p, st.slot2));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.storeQ(placeAt(e, kScratch, Lay::kValueData + st.ki, 16), kF2);
    return true;
}
// Slot ww_slot's value one the field ww_ki may be given: as steps_x64.cpp's.
STEP(fitsv) {
    const ObjectPlan::Argument& a = *reinterpret_cast<const ObjectPlan::Argument*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label();
    if (a.quick == 1) {
        kindOf(e, kScratch, st.slot);
        cmpK(e, kScratch, Lay::kKindObj);
        e.jump(HI, local(slow));
        e.jump(next());
    } else if (a.quick == 2 || a.quick == 3) {
        kindOf(e, kScratch, st.slot);
        if (a.quick == 3) e.cbz(kScratch, next());
        cmpK(e, kScratch, Lay::kKindObj);
        e.jump(NE, local(slow));
        e.load(kScratch, slotAt(e, st.slot, 8, 8));
        e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
        cmpK(e, kScratch2, Lay::kTypeString);
        e.jump(EQ, next());
    } else if (a.quick == 4) {
        kindOf(e, kScratch, st.slot);
        cmpK(e, kScratch, Lay::kKindBool);
        e.jump(EQ, next());
        e.jump(exit());
    }
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// Slot ww_slot the class ww_ki (what is called to make an object the region keeps in registers: part 8).
STEP(objcls) {
    (void)p;
    kindOf(e, kScratch, st.slot);
    cmpK(e, kScratch, Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.movImm(kScratch2, st.ki);
    e.cmp(kScratch, kScratch2);
    e.jump(NE, exit());
    return true;
}
// The flag = whether global ww_ki holds the class ww_ret (clsflag of an object kept in registers: part 8).
STEP(clsis) {
    const int done = e.label();
    e.movz(kFlag, 0, 0);
    const int64_t g = globalAt(e, st, p);
    e.loadByte(kScratch2, placeAt(e, kScratch, g, 1));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch, placeAt(e, kScratch, g + 8, 8));
    e.movImm(kScratch2, st.ret);
    e.cmp(kScratch, kScratch2);
    e.cset(EQ, kFlag);
    e.bind(done);
    return true;
}
// A field held as the region started (the context's held values, ww_slot the one).
Mem heldField(Encoder& e, const EmitPlace& p, const Step& st, int part, int size) {
    if (st.slot < 0 || st.slot >= kRegionFields) throw std::runtime_error("native code: a field held past those a region has");
    return ctxAt(e, p, offsetof(RegionContext, held) + static_cast<size_t>(st.slot) * 16 + static_cast<size_t>(part), size);
}
STEP(hgetpi) {
    e.loadByte(kScratch, heldField(e, p, st, 0, 1));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindInt);
    e.jump(NE, exit());
    e.load(I(st, 0), heldField(e, p, st, 8, 8));
    return true;
}
STEP(hgetpf) {
    e.loadByte(kScratch, heldField(e, p, st, 0, 1));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindFloat);
    e.jump(NE, exit());
    e.loadD(F(st, 0), heldField(e, p, st, 8, 8));
    return true;
}
STEP(hgetpv) {
    e.loadByte(kScratch, heldField(e, p, st, 0, 1));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindUndefined);
    e.jump(EQ, exit());
    e.loadQ(kF2, heldField(e, p, st, 0, 16));
    e.storeQ(slotAt(e, st.slot2, 0, 16), kF2);
    return true;
}
// A field of the box just made (slot ww_slot), ww_ki bytes into its data.
Mem boxField(Encoder& e, const Step& st, int size) {
    if (st.ki < 0 || st.ki > INT32_MAX - Lay::kValueData) throw std::runtime_error("native code: a field too far for an instruction to reach");
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    return placeAt(e, kScratch, Lay::kValueData + st.ki, size);
}
STEP(boxi) { (void)p; e.store(boxField(e, st, 8), I(st, 0)); return true; }
STEP(boxb) { (void)p; e.storeByte(boxField(e, st, 1), I(st, 0)); return true; }
STEP(boxf) { (void)p; e.storeD(boxField(e, st, 8), F(st, 0)); return true; }
STEP(boxs) { (void)p; storeFloat32(e, boxField(e, st, 4), F(st, 0)); return true; }
// ia |= (ic & 0xFF) << K.
STEP(packb) {
    (void)p;
    e.uxtb(kScratch, I(st, 1));
    if ((st.ki & 63) != 0) e.shiftImm(Enc::Lsl, kScratch, kScratch, static_cast<int>(st.ki & 63));
    e.alu(Enc::Orr, I(st, 0), I(st, 0), kScratch);
    return true;
}
// A load of a field `width` bytes wide (unsigned), or a float.
enum class Width : uint8_t { B1, B2u, B4u, B8, F8, F4 };
int widthBytes(Width w) { return w == Width::B1 ? 1 : w == Width::B2u ? 2 : w == Width::B4u || w == Width::F4 ? 4 : 8; }
void loadAt(Encoder& e, int to, Width w, bool isFloat, const Mem& m) {
    if (w == Width::F4) loadFloat32(e, fv(to), m);
    else if (isFloat || w == Width::F8) e.loadD(fv(to), m);
    else if (w == Width::B8) e.load(kInts[to], m);
    else if (w == Width::B4u) e.load32(kInts[to], m);
    else if (w == Width::B2u) e.loadHalf(kInts[to], m);
    else e.loadByte(kInts[to], m);
}
// A field of a value of a value type kept in the value itself (a Small value of the type numbered
// ww_slot2 >> 32), (ww_slot2 & 0xFFFFFFFF) bytes into it, here; in a box, a place or a list's
// item by the C++ step.
template <Width w, bool isFloat>
bool valueField(Encoder& e, const Step& st, const EmitPlace& p) {
    const int slow = e.label(), notSmall = e.label(), box = e.label();
    const uint64_t offset = static_cast<uint32_t>(st.slot2);
    // (In a frame's place or a box, as steps_x64.cpp's, in kScratch the slot's kind; anything else the C++ step. WW_VALUE_PLACES_CALLED=1: these too.)
    static const bool placesCalled = std::getenv("WW_VALUE_PLACES_CALLED") != nullptr;
    auto placed = [&] {
        auto ofClass = [&](int data) {
            e.load(kScratch2, at(kScratch, Lay::kPlaceClass));
            e.movImm(kAddr, st.ki);
            e.cmp(kScratch2, kAddr);
            e.jump(NE, local(slow));
            loadAt(e, st.regs[0], w, isFloat, at(kScratch, data + static_cast<int>(offset)));
        };
        e.load(kScratch, slotAt(e, st.slot, 0, 8));
        e.addImm(Enc::Subs, zr, kScratch, Lay::kKindRef);  // (none deep, its index 0: a frame's place)
        e.jump(NE, local(box));
        e.load(kScratch, slotAt(e, st.slot, 8, 8));
        e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
        e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypePlaces);
        e.jump(NE, local(slow));
        ofClass(Lay::kPlaceData);
        e.jump(next());
        e.bind(box);
        kindOf(e, kScratch, st.slot);
        e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
        e.jump(NE, local(slow));
        e.load(kScratch, slotAt(e, st.slot, 8, 8));
        e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
        e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeValue);
        e.jump(NE, local(slow));
        ofClass(Lay::kValueData);
        slowPart(e, slow, st, p);
    };
    const bool here = !placesCalled && offset <= 2048 && offset % static_cast<uint64_t>(widthBytes(w)) == 0;
    if (st.sure && offset + static_cast<uint64_t>(widthBytes(w)) <= 8) {
        loadAt(e, st.regs[0], w, isFloat, slotAt(e, st.slot, 8 + static_cast<int>(offset), widthBytes(w)));
        return true;
    }
    if (offset + static_cast<uint64_t>(widthBytes(w)) > 8) {
        if (here) placed();
        else callStep(e, st, p);
        return true;
    }
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindSmall);
    e.jump(NE, local(here ? notSmall : slow));
    e.load(kScratch, slotAt(e, st.slot, 0, 8));
    e.shiftImm(Enc::Lsr, kScratch, kScratch, 32);
    cmpK(e, kScratch, static_cast<int64_t>(static_cast<uint64_t>(st.slot2) >> 32));
    e.jump(NE, exit());
    loadAt(e, st.regs[0], w, isFloat, slotAt(e, st.slot, 8 + static_cast<int>(offset), widthBytes(w)));
    if (here) {
        e.jump(next());
        e.bind(notSmall);
        placed();
    } else {
        slowPart(e, slow, st, p);
    }
    return true;
}
STEP(valpb) { return valueField<Width::B1, false>(e, st, p); }
STEP(valph) { return valueField<Width::B2u, false>(e, st, p); }
STEP(valpw) { return valueField<Width::B4u, false>(e, st, p); }
STEP(valpi) { return valueField<Width::B8, false>(e, st, p); }
STEP(valpf) { return valueField<Width::B8, true>(e, st, p); }
STEP(valps) { return valueField<Width::F4, true>(e, st, p); }  // (a float32 field, 0.9.50381)

// A list or bytes looked at once as a region starts (lookf, lookw; steps.cpp's lookAt): the
// context's words 4k to 4k + 3 (k the step's constant) given its items' address, how many may be
// read, how many changed, and what they are. Here a packed list of ints (floats), none null, and
// bytes; the rest by the step's C++.
bool lookList(Encoder& e, const Step& st, const EmitPlace& p, bool floats) {
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    auto h = [&](int w) { return ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + w) * 8); };
    auto setH = [&](int w, Reg v) { e.store(h(w), v); };
    auto setSingle = [&](int w, Reg v) { e.store(ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>((kRegionLists + st.ki) * 4 + w) * 8), v); };
    const int slow = e.label(), list = e.label(), same = e.label(), lent = e.label(), done = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeList);
    e.jump(EQ, local(list));
    if (floats) {
        e.jump(local(slow));
    } else {
        // Bytes: may be changed by its core's own (a Bytes is never frozen).
        e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeBytes);
        e.jump(NE, local(slow));
        e.load(kScratch2, at(kScratch, Lay::kBytesData));
        setH(0, kScratch2);
        e.load(kScratch2, at(kScratch, Lay::kBytesData + 8));
        e.load(kAddr, at(kScratch, Lay::kBytesData));
        e.alu(Enc::Sub, kScratch2, kScratch2, kAddr);
        setH(1, kScratch2);
        setH(2, kScratch2);
        e.movz(kScratch2, 3, 0);
        setH(3, kScratch2);
        e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
        e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
        e.cmp(kScratch2, kAddr);
        e.jump(EQ, local(lent));
        setH(2, zr);
        e.cbz(kScratch2, local(lent));
        setH(1, zr);
        e.jump(local(lent));
    }
    // A packed list of the kind, none null: changed where its core's own and not frozen.
    e.bind(list);
    e.load(kScratch2, at(kScratch, Lay::kListPack));
    e.cbz(kScratch2, local(slow));
    // (A List<float32> too, 0.10.00002, as steps_x64.cpp.)
    static const bool narrowCalled = std::getenv("WW_LOOK_FLOAT32_CALLED") != nullptr;
    const int narrow = floats && !narrowCalled ? e.label() : slow;
    e.loadByte(kAddr, at(kScratch2, Lay::kPackStore));
    e.addImm(Enc::Subs, zr, kAddr, floats ? Lay::kStoreFloats : Lay::kStoreInts);
    e.jump(NE, local(narrow));
    e.loadByte(kAddr, at(kScratch2, Lay::kPackNullable));
    e.cbnz(kAddr, local(slow));
    e.load(kAddr, at(kScratch2, Lay::kPackBlock));
    e.fmovFromX(kF1, kAddr);
    e.load(kScratch2, at(kScratch2, Lay::kPackCount));
    e.fmovFromX(kF2, kScratch2);
    e.storeD(h(0), kF1);
    e.storeD(h(1), kF2);
    e.storeD(h(2), kF2);
    e.movz(kScratch2, floats ? 2 : 1, 0);
    setH(3, kScratch2);
    for (int w = 0; floats && w < 4; w++) setSingle(w, zr);
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cmp(kScratch2, kAddr);
    e.jump(EQ, local(same));
    setH(2, zr);
    e.cbz(kScratch2, local(lent));
    setH(1, zr);
    e.jump(local(lent));
    e.bind(same);
    e.loadByte(kScratch2, at(kScratch, Lay::kObjFrozen));
    e.cbz(kScratch2, local(lent));
    setH(2, zr);
    // The object lent to the section: not read here (its parts are the VM's to check).
    e.bind(lent);
    e.load(kScratch2, ctxAt(e, p, offsetof(RegionContext, band)));
    e.cmp(kScratch, kScratch2);
    e.jump(NE, local(done));
    setH(1, zr);
    if (narrow != slow) {
        e.jump(next());
        e.bind(narrow);
        e.addImm(Enc::Subs, zr, kAddr, Lay::kStoreNarrow);
        e.jump(NE, local(slow));
        e.loadByte(kAddr, at(kScratch2, Lay::kPackNarrow));
        e.addImm(Enc::Subs, zr, kAddr, Lay::kNarrowFloat32);
        e.jump(NE, local(slow));
        e.loadByte(kAddr, at(kScratch2, Lay::kPackNullable));
        e.cbnz(kAddr, local(slow));
        e.loadByte(kAddr, at(kScratch, Lay::kObjFrozen));
        e.cbnz(kAddr, local(slow));
        e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, band)));
        e.cmp(kScratch, kAddr);
        e.jump(EQ, local(slow));
        e.loadByte(kScratch, at(kScratch, Lay::kObjCore));
        e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
        e.cmp(kScratch, kAddr);
        e.jump(NE, local(slow));
        e.load(kScratch, at(kScratch2, Lay::kPackBlock));
        setH(0, kScratch);
        e.load(kScratch2, at(kScratch2, Lay::kPackCount));
        setSingle(0, kScratch2);
        setSingle(1, kScratch2);
        e.shiftImm(Enc::Lsl, kScratch2, kScratch2, 8);
        e.movz(kScratch, Lay::kHeldNarrow + Lay::kNarrowFloat32 | 0x80, 0);
        e.alu(Enc::Orr, kScratch2, kScratch2, kScratch);
        setH(3, kScratch2);
        setH(1, zr);
        setH(2, zr);
        e.shiftImm(Enc::Lsr, kScratch2, kScratch2, 8);
        e.addImm(Enc::Subs, kScratch2, kScratch2, 3);
        e.csel(HS, kScratch2, kScratch2, zr);
        setSingle(2, kScratch2);
        setSingle(3, kScratch2);
    }
    e.bind(done);
    slowPart(e, slow, st, p);
    return true;
}
STEP(lookw) { return lookList(e, st, p, false); }
STEP(lookf) { return lookList(e, st, p, true); }
// A list looked at once whose items are 32-bit floats, for the steps through them alone (0.10.00002), as steps_x64.cpp's.
// Where a list's steps go through ints of eight bytes alone: bytes are as no items (kIntsAlone).
STEP(lookints) {
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    const auto h = [&](int w) { return ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + w) * 8); };
    e.load(kScratch, h(3));
    e.addImm(Enc::Subs, zr, kScratch, 3);
    e.jump(NE, next());
    e.store(h(1), zr);
    e.store(h(2), zr);
    return true;
}
// (lookns, 0.10.00002: 32-bit whole numbers.)
bool lookNarrow(Encoder& e, const Step& st, const EmitPlace& p, bool whole) {
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    auto set = [&](int w, Reg v) { e.store(ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>(w) * 8), v); };
    const int h = static_cast<int>(st.ki) * 4, single = (kRegionLists + static_cast<int>(st.ki)) * 4, slow = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeList);
    e.jump(NE, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjFrozen));
    e.cbnz(kScratch2, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, core)));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, local(slow));
    e.load(kAddr, ctxAt(e, p, offsetof(RegionContext, band)));
    e.cmp(kScratch, kAddr);
    e.jump(EQ, local(slow));
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.cbz(kScratch, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackStore));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kStoreNarrow);
    e.jump(NE, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNullable));
    e.cbnz(kScratch2, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNarrow));
    e.addImm(Enc::Subs, zr, kScratch2, whole ? Lay::kNarrowInt32 : Lay::kNarrowFloat32);
    e.jump(NE, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kPackBlock));
    e.load(kScratch, at(kScratch, Lay::kPackCount));
    set(h, kScratch2);
    set(h + 1, zr);
    set(h + 2, zr);
    if (whole) {
        e.shiftImm(Enc::Lsl, kScratch2, kScratch, 8);
        e.addImm(Enc::Add, kScratch2, kScratch2, (Lay::kHeldNarrow + Lay::kNarrowInt32) | 0x80);
        set(h + 3, kScratch2);
    } else {
        set(h + 3, zr);
    }
    set(single, kScratch);
    set(single + 1, kScratch);
    e.addImm(Enc::Subs, kScratch, kScratch, 3);
    e.csel(HS, kScratch, kScratch, zr);
    set(single + 2, kScratch);
    set(single + 3, kScratch);
    slowPart(e, slow, st, p);
    return true;
}
STEP(lookfs) { return lookNarrow(e, st, p, false); }
STEP(lookns) { return lookNarrow(e, st, p, true); }

// ---- Lists of a value type's items looked at once ----

// Through a list of items looked at once (k in ww_slot): ia (fa) = item ic's field, (ww_slot2 &
// 0xFFFFFFFF) bytes into an item (ww_slot2 >> 32) bytes wide; the index checked, nothing else.
template <Width w>
bool heldItemField(Encoder& e, const Step& st, const EmitPlace& p) {
    const Reg c = I(st, 1);
    const int64_t width = static_cast<int64_t>(static_cast<uint64_t>(st.slot2) >> 32);
    const int64_t offset = static_cast<uint32_t>(st.slot2);
    if (width > INT32_MAX || offset > INT32_MAX) throw std::runtime_error("native code: an item too wide for an instruction to reach");
    if (!st.proven) indexUnder(e, heldWord(e, p, st, 1), byReg(c));
    e.movImm(kScratch2, width);
    e.mul(kScratch2, c, kScratch2);
    e.load(kScratch, heldWord(e, p, st, 0));
    e.alu(Enc::Add, kScratch, kScratch, kScratch2);
    loadAt(e, st.regs[0], w, false, placeAt(e, kScratch, offset, widthBytes(w)));
    return true;
}
STEP(hidxpb) { return heldItemField<Width::B1>(e, st, p); }
STEP(hidxpi) { return heldItemField<Width::B8>(e, st, p); }
STEP(hidxpf) { return heldItemField<Width::F8>(e, st, p); }
STEP(hidxps) { return heldItemField<Width::F4>(e, st, p); }
// ia = items ic and ic + 1, 4, 2 or 1 bytes wide, read as one 8, 4 or 2-byte int: both in range.
template <Width w>
bool heldTwoItems(Encoder& e, const Step& st, const EmitPlace& p) {
    const Reg c = I(st, 1);
    e.load(kAddr, heldWord(e, p, st, 1));
    e.cmp(c, kAddr);
    e.jump(HS, exit());
    e.addImm(Enc::Add, kScratch2, c, 1);
    e.cmp(kScratch2, kAddr);
    e.jump(HS, exit());
    e.load(kScratch, heldWord(e, p, st, 0));
    const int shift = w == Width::B8 ? 2 : w == Width::B4u ? 1 : 0;
    e.alu(Enc::Add, kScratch, kScratch, c, 0, shift);
    loadAt(e, st.regs[0], w, false, at(kScratch));
    return true;
}
STEP(hidxp2i) { return heldTwoItems<Width::B8>(e, st, p); }
STEP(hidxp2w) { return heldTwoItems<Width::B4u>(e, st, p); }
STEP(hidxp2h) { return heldTwoItems<Width::B2u>(e, st, p); }
// Slot ww_slot2 = a Ref to item ic (under how many may be read), its kind and index in its first
// word, the list (the fourth word) in its second: each a store of its own, as the VM reads them.
STEP(hiref) {
    const Reg c = I(st, 0);
    if (!st.proven) indexUnder(e, heldWord(e, p, st, 1), byReg(c));
    e.shiftImm(Enc::Lsl, kScratch2, c, 32);
    e.logicImm(Enc::Orr, kScratch2, kScratch2, Lay::kKindRef);
    e.store(slotAt(e, st.slot2, 0, 8), kScratch2);
    e.load(kScratch2, heldWord(e, p, st, 3));
    e.store(slotAt(e, st.slot2, 8, 8), kScratch2);
    return true;
}
// A value of a value type kept in the value itself, of the type numbered `id`, its bytes `payload` (not x17): written whole.
void storeSmall(Encoder& e, int64_t slot, uint64_t id, Reg payload) {
    e.movImm(kScratch2, static_cast<int64_t>(Lay::kKindSmall | id << 32));
    e.storePair(pairAt(e, kBase, slotOffset(slot)), kScratch2, payload);
}
bool smallSize(uint64_t size) { return size == 1 || size == 2 || size == 4 || size == 8; }
// kScratch = where item c is, of a list looked at once (k in ww_slot) whose items are ww_ki bytes wide.
void smallItemAt(Encoder& e, const Step& st, const EmitPlace& p, Reg c) {
    if (smallSize(static_cast<uint64_t>(st.ki))) {
        e.load(kScratch, heldWord(e, p, st, 0));
        e.alu(Enc::Add, kScratch, kScratch, c, 0, st.ki == 8 ? 3 : st.ki == 4 ? 2 : st.ki == 2 ? 1 : 0);
        return;
    }
    e.movImm(kScratch2, st.ki);
    e.mul(kScratch2, c, kScratch2);
    e.load(kScratch, heldWord(e, p, st, 0));
    e.alu(Enc::Add, kScratch, kScratch, kScratch2);
}
// Items of a value type kept in the value itself (a Color) through a list looked at once: copied out into a slot
// (hidxsm), set from one (hsetsm) and made a place for one to be made in (hplacei), and one made of its bytes (mksm):
// calls of C++ before, four to a pixel painted.
STEP(hidxsm) {
    const uint64_t what = static_cast<uint64_t>(st.slot2), size = what & 0xFF;
    if (!smallSize(size)) {
        callStep(e, st, p);
        return true;
    }
    const Reg c = I(st, 0);
    if (!st.proven) indexUnder(e, heldWord(e, p, st, 1), byReg(c));
    smallItemAt(e, st, p, c);
    if (size == 8) e.load(kScratch, at(kScratch));
    else if (size == 4) e.load32(kScratch, at(kScratch));
    else if (size == 2) e.loadHalf(kScratch, at(kScratch));
    else e.loadByte(kScratch, at(kScratch));
    storeSmall(e, static_cast<int64_t>((what >> 8) & 0xFFFFFF), what >> 32, kScratch);
    return true;
}
STEP(hsetsm) {
    const uint64_t what = static_cast<uint64_t>(st.slot2), size = (what >> 24) & 0xFF;
    if (!smallSize(size)) {
        callStep(e, st, p);
        return true;
    }
    const int64_t v = static_cast<int64_t>(what & 0xFFFFFF);
    const int other = e.label(), slow = e.label();
    const Reg c = I(st, 0);
    indexUnder(e, heldWord(e, p, st, 2), byReg(c));
    if (!st.sure) {
        kindOf(e, kScratch, v);
        e.addImm(Enc::Subs, zr, kScratch, Lay::kKindSmall);
        e.jump(NE, local(other));
        e.load(kScratch, slotAt(e, v, 0, 8));
        e.shiftImm(Enc::Lsr, kScratch, kScratch, 32);
        cmpK(e, kScratch, static_cast<int64_t>(what >> 32));
        e.jump(NE, local(slow));
    }
    smallItemAt(e, st, p, c);
    e.load(kScratch2, slotAt(e, v, 8, 8));
    if (size == 8) e.store(at(kScratch), kScratch2);
    else if (size == 4) e.store32(at(kScratch), kScratch2);
    else if (size == 2) e.store16(at(kScratch), kScratch2);
    else e.storeByte(at(kScratch), kScratch2);
    if (st.sure) return true;
    e.jump(next());
    // (The item itself: made where it is, hplacei.)
    e.bind(other);
    e.load32(kScratch, slotAt(e, v, 0, 4));
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindRef);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, v, 8, 8));
    e.load(kScratch2, heldWord(e, p, st, 3));
    e.cmp(kScratch, kScratch2);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(e, v, 0, 8));
    e.shiftImm(Enc::Lsr, kScratch, kScratch, 32);
    e.cmp(kScratch, c);
    e.jump(NE, local(slow));
    slowPart(e, slow, st, p);
    return true;
}
// A small value in a register: read from an item, stored in one, put in a slot (as steps.cpp's hldsm, hstsm and putsm), and the class of one
// about to be made (chkcl).
template <bool set>
bool smallInRegister(Encoder& e, const Step& st, const EmitPlace& p) {
    const Reg v = I(st, 0), c = I(st, 1);
    if (!smallSize(static_cast<uint64_t>(st.slot2))) throw std::runtime_error("native code: a small value of a size no register is moved by");
    if (!st.proven) indexUnder(e, heldWord(e, p, st, set ? 2 : 1), byReg(c));
    smallItemAt(e, st, p, c);
    const Mem m = at(kScratch);
    if (set) {
        if (st.slot2 == 8) e.store(m, v);
        else if (st.slot2 == 4) e.store32(m, v);
        else if (st.slot2 == 2) e.store16(m, v);
        else e.storeByte(m, v);
    } else if (st.slot2 == 8) e.load(v, m);
    else if (st.slot2 == 4) e.load32(v, m);
    else if (st.slot2 == 2) e.loadHalf(v, m);
    else e.loadByte(v, m);
    return true;
}
STEP(hldsm) { return smallInRegister<false>(e, st, p); }
STEP(hstsm) { return smallInRegister<true>(e, st, p); }
STEP(putsm) {
    (void)p;
    const uint64_t what = static_cast<uint64_t>(st.slot2);
    storeSmall(e, static_cast<int64_t>(what & 0xFFFFFFFF), what >> 32, I(st, 0));
    return true;
}
STEP(chkcl) {
    (void)p;
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.movImm(kScratch2, st.ki);
    e.cmp(kScratch, kScratch2);
    e.jump(NE, exit());
    return true;
}
STEP(hplacei) {
    const int slow = e.label();
    const Reg c = I(st, 0);
    if (!st.proven) {
        e.load(kScratch2, heldWord(e, p, st, 2));
        e.cmp(c, kScratch2);
        e.jump(HS, local(slow));
    }
    e.shiftImm(Enc::Lsl, kScratch2, c, 32);
    e.logicImm(Enc::Orr, kScratch2, kScratch2, Lay::kKindRef);
    e.store(slotAt(e, st.slot2, 0, 8), kScratch2);
    e.load(kScratch2, heldWord(e, p, st, 3));
    e.store(slotAt(e, st.slot2, 8, 8), kScratch2);
    if (!st.proven) slowPart(e, slow, st, p);
    return true;
}
STEP(mksm) {
    (void)p;
    const uint64_t what = static_cast<uint64_t>(st.slot2);
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.movImm(kScratch2, st.ki);
    e.cmp(kScratch, kScratch2);
    e.jump(NE, exit());
    storeSmall(e, static_cast<int64_t>(what & 0xFFFFFFFF), what >> 32, I(st, 0));
    return true;
}
// ia (fa) = a field of the value in slot ww_slot: kept in the value itself (a Small value of the
// type numbered ww_slot2 >> 32), or a Ref, none deep, to an item of the list looked at once as k
// (ww_ki); the field (ww_slot2 & 0xFFFF) bytes into an item ((ww_slot2 >> 16) & 0xFFFF) bytes wide.
template <Width w>
bool lookedField(Encoder& e, const Step& st, const EmitPlace& p) {
    const uint64_t what = static_cast<uint64_t>(st.slot2);
    const int32_t offset = static_cast<int32_t>(what & 0xFFFF), itemWidth = static_cast<int32_t>((what >> 16) & 0xFFFF);
    if (offset + widthBytes(w) > 8) {
        callStep(e, st, p);
        return true;
    }
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    auto h = [&](int k) { return ctxAt(e, p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + k) * 8); };
    if (st.sure) {
        e.load32(kScratch, slotAt(e, st.slot, 4, 4));
        e.movImm(kScratch2, itemWidth);
        e.mul(kScratch, kScratch, kScratch2);
        e.load(kAddr, h(0));
        e.alu(Enc::Add, kScratch, kScratch, kAddr);
        loadAt(e, st.regs[0], w, false, placeAt(e, kScratch, offset, widthBytes(w)));
        return true;
    }
    const int small = e.label(), done = e.label();
    kindOf(e, kScratch, st.slot);
    e.addImm(Enc::Subs, zr, kScratch, Lay::kKindSmall);
    e.jump(EQ, local(small));
    e.load(kScratch, slotAt(e, st.slot, 0, 8));
    e.mov32(kScratch2, kScratch);
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindRef);
    e.jump(NE, exit());
    e.load(kScratch2, slotAt(e, st.slot, 8, 8));
    e.load(kAddr, h(3));
    e.cmp(kScratch2, kAddr);
    e.jump(NE, exit());
    e.shiftImm(Enc::Lsr, kScratch, kScratch, 32);
    e.load(kAddr, h(1));
    e.cmp(kScratch, kAddr);
    e.jump(HS, exit());
    e.movImm(kScratch2, itemWidth);
    e.mul(kScratch, kScratch, kScratch2);
    e.load(kAddr, h(0));
    e.alu(Enc::Add, kScratch, kScratch, kAddr);
    loadAt(e, st.regs[0], w, false, placeAt(e, kScratch, offset, widthBytes(w)));
    e.jump(local(done));
    e.bind(small);
    e.load(kScratch, slotAt(e, st.slot, 0, 8));
    e.shiftImm(Enc::Lsr, kScratch, kScratch, 32);
    cmpK(e, kScratch, static_cast<int64_t>(what >> 32));
    e.jump(NE, exit());
    loadAt(e, st.regs[0], w, false, slotAt(e, st.slot, 8 + offset, widthBytes(w)));
    e.bind(done);
    return true;
}
STEP(hvalpb) { return lookedField<Width::B1>(e, st, p); }
STEP(hvalph) { return lookedField<Width::B2u>(e, st, p); }
STEP(hvalpw) { return lookedField<Width::B4u>(e, st, p); }
STEP(hvalpi) { return lookedField<Width::B8>(e, st, p); }
STEP(hvalpf) { return lookedField<Width::F8>(e, st, p); }
STEP(hvalps) { return lookedField<Width::F4>(e, st, p); }

// ---- Slots ----

STEP(loadi) {
    (void)p;
    e.load(I(st, 0), placeAt(e, kBase, slotOffset(st.slot, 8), 8));
    return true;
}
STEP(storei) {
    (void)p;
    storeSlot(e, st.slot, Lay::kKindInt, I(st, 0));
    return true;
}
STEP(loadf) {
    (void)p;
    e.loadD(F(st, 0), placeAt(e, kBase, slotOffset(st.slot, 8), 8));
    return true;
}
STEP(storef) {
    (void)p;
    storeFloatSlot(e, st.slot, F(st, 0));
    return true;
}

// ---- Leaving ----

// What the VM goes on at (st.ret), given back to the way in.
// On into another of the function's regions (as x86-64's link).
STEP(link) {
    const int out = e.label(), counts = e.label(), counted = e.label(), clear = e.label();
    const auto rest = [](size_t at_) { return at(x5, static_cast<int32_t>(at_)); };
    if (st.ret != 0) {  // (this region's own ask to be made again)
        e.movImm(x4, st.ret);
        e.load(x4, at(x4));
        cmpK(e, x4, 2);
        e.jump(EQ, local(out));
    }
    e.movImm(x6, st.ki);
    e.loadAcquire(x9, x6);
    e.cbz(x9, local(out));
    e.load(x3, ctxAt(e, p, offsetof(RegionContext, attention)));
    e.loadByte(x3, at(x3));
    e.cbnz(x3, local(out), true);
    e.logicImm(Enc::And, x4, x9, NativeLink::kCounts);
    e.cbnz(x4, local(counts), true);
    e.bind(counted);
    e.store(ctxAt(e, p, offsetof(RegionContext, linked)), x9);
    e.logicImm(Enc::And, x4, x9, NativeLink::kClears);
    e.cbz(x4, local(clear));
    for (size_t k = 0; k < sizeof(RegionContext::heldAt); k += 8) e.store(ctxAt(e, p, offsetof(RegionContext, heldAt) + k), zr);
    e.jump(local(clear));
    e.bind(counts);
    // (The link itself: of the same code, else set anew in between.)
    e.load(x6, at(x6, 8));
    e.cbz(x6, local(out));
    e.load(x4, at(x6, static_cast<int32_t>(offsetof(NativeLink, code))));
    e.shiftImm(Enc::Lsr, x5, x9, NativeLink::kCodeAt);
    e.cmp(x4, x5);
    e.jump(NE, local(out));
    e.load(x3, at(x6, static_cast<int32_t>(offsetof(NativeLink, how))));
    e.logicImm(Enc::And, x5, x3, ~NativeLink::kHow);
    e.load(x4, rest(offsetof(NativeLinkRest, asks)));
    e.load(x4, at(x4));
    cmpK(e, x4, 2);
    e.jump(EQ, local(out));
    e.load(x3, rest(offsetof(NativeLinkRest, entries)));
    e.load(x4, at(x3));
    addK(e, x4, x4, 1);
    e.load(x5, rest(offsetof(NativeLinkRest, entriesNext)));
    e.load(x5, at(x5));
    e.cmp(x4, x5);
    e.jump(HS, local(out));
    e.store(at(x3), x4);
    e.jump(local(counted));
    e.bind(clear);
    e.shiftImm(Enc::Lsr, x9, x9, NativeLink::kCodeAt);
    e.br(x9);
    e.bind(out);
    return true;
}
STEP(ret) {
    (void)p;
    e.movImm(x0, st.ret);
    e.load(lr, at(sp, kWayBackAt));
    e.ret();
    return false;
}

// ---- A step done in C++ (steps.cpp) ----

// The registers laid in the context that the step's function reads or may change: those its name
// gives (its operands and answers, each of the three taken as an int's and a float's) and those
// the platform's calls do not keep (AAPCS64: x0 to x15 and the floats' but for d8 to d15's low
// halves), and all the floats' where one may hold a Float4; the step's function called with the frame and its constants (kept after the region's
// code); those registers read back; then on where the function says: 1 to the step's jump, 2 out,
// else the next step.
void callStep(Encoder& e, const Step& st, const EmitPlace& p) {
    const int64_t regs = contextOffset(p, offsetof(RegionContext, regs));
    const int64_t fAt = static_cast<int64_t>(offsetof(StepRegisters, f));
    auto named = [&](int k) { return st.regs[0] == k || st.regs[1] == k || st.regs[2] == k; };
    auto layI = [&](int k) { return named(k) || k >= kKeptInts; };
    auto layF = [&](int k) { return named(k) || k >= kKeptFloats || p.wide; };
    auto each = [&](bool store) {
        addressOf(e, kAddr, kBase, regs);
        for (int k = 0; k < kIntRegisterCount; k++) {
            if (!layI(k)) continue;
            if (k + 1 < kIntRegisterCount && layI(k + 1)) {
                if (store) e.storePair(at(kAddr, 8 * k), kInts[k], kInts[k + 1]);
                else e.loadPair(kInts[k], kInts[k + 1], at(kAddr, 8 * k));
                k++;
            } else if (store) {
                e.store(at(kAddr, 8 * k), kInts[k]);
            } else {
                e.load(kInts[k], at(kAddr, 8 * k));
            }
        }
        for (int k = 0; k < kFloatRegisterCount; k++) {
            if (!layF(k)) continue;
            const int32_t o = static_cast<int32_t>(fAt + 16 * k);
            if (k + 1 < kFloatRegisterCount && layF(k + 1)) {
                if (p.wide) {
                    if (store) e.storePairQ(at(kAddr, o), fv(k), fv(k + 1));
                    else e.loadPairQ(fv(k), fv(k + 1), at(kAddr, o));
                    k++;
                    continue;
                }
            }
            // (Eight bytes of each where none may be a Float4's: as x86-64's, no sixteen read where the function wrote eight.)
            if (p.wide) {
                if (store) e.storeQ(at(kAddr, o), fv(k));
                else e.loadQ(fv(k), at(kAddr, o));
            } else {
                if (store) e.storeD(at(kAddr, o), fv(k));
                else e.loadD(fv(k), at(kAddr, o));
            }
        }
    };
    each(true);
    StepArgs a{};
    a.ki = st.ki;
    a.kf = st.kf;
    a.slot = st.slot;
    a.slot2 = st.slot2;
    a.ret = st.ret;
    a.context = p.contextSlot * 16;
    std::memcpy(a.reg, st.levels, sizeof a.reg);
    e.mov(x0, kBase);
    e.adrK(x1, &a, sizeof a);
    e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(st.call))});
    e.blr(kScratch);
    e.mov(kScratch, x0);
    each(false);
    if (st.jump >= 0) {
        e.addImm(Enc::Subs, zr, kScratch, 1);
        e.jump(EQ, region(st.jump));
        e.jump(HI, exit());
    } else {
        e.cbnz(kScratch, exit());
    }
}
STEP(called) {
    callStep(e, st, p);
    return true;
}

#include "wide_arm64.inc"

#undef STEP

struct Family {
    const char* name;
    StepEmitter emit;
};
// In name order, for the binary search (each family's registers are its C++ step's: steps.cpp).
constexpr Family kFamilies[] = {
    {"absf", absf}, {"absi", absi}, {"addf", addf}, {"addfk", addfk}, {"addfkr", addfkr}, {"addi", addi}, {"addik", addik}, {"addikr", addikr},
    {"addwi", addwi}, {"addwik", addwik}, {"andi", andi}, {"andik", andik}, {"boxb", boxb}, {"boxc", boxc}, {"boxf", boxf}, {"boxi", boxi},
    {"boxm", boxm}, {"boxn", boxn}, {"boxq", boxq}, {"boxs", boxs}, {"ceili", ceili}, {"cellc", cellc}, {"cellk", cellk}, {"cellv", cellv},
    {"chkbyk", chkbyk}, {"chkbyte", chkbyte}, {"chkcl", chkcl}, {"chkdivi", chkdivi}, {"chkf", chkf}, {"chkgek", chkgek}, {"chki", chki}, {"chkint", chkint},
    {"chkle", chkle}, {"chklist", chklist}, {"chkshift", chkshift}, {"clsflag", clsflag}, {"clsis", clsis}, {"cmpstr", cmpstr}, {"cmpstrk", cmpstrk},
    {"copyslot", copyslot}, {"count", count}, {"ctxk", ctxk}, {"ctxlf", ctxlf}, {"ctxli", ctxli}, {"ctxsf", ctxsf}, {"ctxsi", ctxsi},
    {"cvtfi", cvtfi}, {"cvtif", cvtif}, {"deci", deci}, {"divf", divf}, {"divfk", divfk}, {"divfkr", divfkr}, {"divi", divi}, {"divik", divik},
    {"dstm", dstm}, {"dstn", dstn}, {"dstq", dstq}, {"eitherf", eitherf}, {"eqchk", eqchk}, {"eqff", eqff}, {"eqfk", eqfk}, {"eqii", eqii}, {"eqik", eqik},
    {"fitsv", fitsv}, {"floori", floori}, {"geff", geff}, {"gefk", gefk}, {"geii", geii}, {"geik", geik}, {"getg", getg}, {"getpf", getpf},
    {"getpi", getpi}, {"getpv", getpv}, {"getuv", getuv}, {"gtff", gtff}, {"gtfk", gtfk}, {"gtii", gtii}, {"gtik", gtik}, {"hashstr", hashstr},
    {"hchkall", hchkall}, {"hchkat", hchkat}, {"hgetpf", hgetpf}, {"hgetpi", hgetpi}, {"hgetpv", hgetpv}, {"hidxbool", hidxbool}, {"hidxf", hidxf}, {"hidxfk", hidxfk},
    {"hidxn16s", hidxn16s}, {"hidxn16u", hidxn16u}, {"hidxn32f", hidxn32f}, {"hidxn32s", hidxn32s}, {"hidxn32u", hidxn32u}, {"hidxnk16s", hidxnk16s},
    {"hidxnk16u", hidxnk16u}, {"hidxnk32f", hidxnk32f}, {"hidxnk32s", hidxnk32s}, {"hidxnk32u", hidxnk32u}, {"hidxo32", hidxo32}, {"hidxof", hidxof}, {"hidxos", hidxos}, {"hidxow", hidxow},
    {"hidxp2h", hidxp2h}, {"hidxp2i", hidxp2i}, {"hidxp2w", hidxp2w}, {"hidxpb", hidxpb}, {"hidxpf", hidxpf}, {"hidxpi", hidxpi}, {"hidxps", hidxps},
    {"hidxsm", hidxsm}, {"hidxv", hidxv}, {"hidxv2", hidxv2}, {"hidxv4", hidxv4}, {"hidxw", hidxw}, {"hidxwk", hidxwk}, {"hiref", hiref}, {"hldsm", hldsm}, {"homecopy", homecopy},
    {"homelf", homelf}, {"homeli", homeli}, {"homesf", homesf}, {"homesi", homesi}, {"hplacei", hplacei}, {"hpushf", hpushf}, {"hpushi", hpushi}, {"hpushn32f", hpushn32f},
    {"hsetbool", hsetbool}, {"hsetf", hsetf}, {"hsetn32f", hsetn32f}, {"hsetnb16s", hsetnb16s}, {"hsetnb16u", hsetnb16u}, {"hsetnb32s", hsetnb32s},
    {"hsetnb32u", hsetnb32u}, {"hsetni16s", hsetni16s}, {"hsetni16u", hsetni16u}, {"hsetni32s", hsetni32s}, {"hsetni32u", hsetni32u},
    {"hseto32", hseto32}, {"hsetof", hsetof}, {"hsetos", hsetos}, {"hsetow", hsetow}, {"hsetsm", hsetsm}, {"hsetv2", hsetv2}, {"hsetv4", hsetv4}, {"hsetwb", hsetwb}, {"hsetwi", hsetwi}, {"hsizew", hsizew}, {"hstsm", hstsm}, {"hvalpb", hvalpb},
    {"hvalpf", hvalpf}, {"hvalph", hvalph}, {"hvalpi", hvalpi}, {"hvalps", hvalps}, {"hvalpw", hvalpw}, {"idxf", idxf}, {"idxfk", idxfk},
    {"idxv", idxv}, {"idxv2", idxv2}, {"idxv4", idxv4}, {"idxvk", idxvk}, {"idxw", idxw}, {"idxwk", idxwk}, {"inci", inci}, {"inl", inl}, {"inroom", inroom}, {"isent", isent}, {"isnull", isnull}, {"iterf", iterf},
    {"iteri", iteri}, {"iterv", iterv}, {"jeqff", jeqff}, {"jeqfk", jeqfk}, {"jeqii", jeqii}, {"jeqik", jeqik}, {"jfalse", jfalse}, {"jgeff", jgeff}, {"jgefk", jgefk}, {"jgeii", jgeii}, {"jgtff", jgtff}, {"jgtfk", jgtfk}, {"jleff", jleff}, {"jlefk", jlefk}, {"jltff", jltff}, {"jltfk", jltfk},
    {"jneii", jneii}, {"jneqff", jneqff}, {"jneqfk", jneqfk}, {"jneqii", jneqii}, {"jneqik", jneqik}, {"jngeff", jngeff}, {"jngefk", jngefk},
    {"jngeii", jngeii}, {"jngeik", jngeik}, {"jngtff", jngtff}, {"jngtfk", jngtfk}, {"jngtii", jngtii}, {"jngtik", jngtik}, {"jninst", jninst},
    {"jnleff", jnleff}, {"jnlefk", jnlefk}, {"jnleii", jnleii}, {"jnleik", jnleik}, {"jnltff", jnltff}, {"jnltfk", jnltfk}, {"jnltii", jnltii},
    {"jnltik", jnltik}, {"jnseen", jnseen}, {"jnval", jnval}, {"jtrue", jtrue}, {"jump", jump}, {"keepl", keepl}, {"leff", leff}, {"lefk", lefk},
    {"leii", leii}, {"leik", leik}, {"link", link}, {"loadf", loadf}, {"loadflag", loadflag}, {"loadi", loadi}, {"lookadd", lookadd}, {"lookf", lookf}, {"lookfs", lookfs}, {"lookints", lookints}, {"lookns", lookns},
    {"lookv", lookv}, {"lookw", lookw}, {"loopback", loopback}, {"loopbackc", loopbackc}, {"loopbackn", loopbackn}, {"loopeqii", loopeqii},
    {"loopeqik", loopeqik}, {"loopgeii", loopgeii}, {"loopgeik", loopgeik}, {"loopgtii", loopgtii}, {"loopgtik", loopgtik}, {"loopleii", loopleii},
    {"loopleik", loopleik}, {"loopltii", loopltii}, {"loopltik", loopltik}, {"loopneii", loopneii}, {"loopneik", loopneik}, {"ltff", ltff},
    {"ltfk", ltfk}, {"ltii", ltii}, {"ltik", ltik}, {"lzcnti", lzcnti}, {"m2bits", m2bits}, {"m4bits", m4bits}, {"maxf", maxf}, {"maxi", maxi},
    {"minf", minf}, {"mini", mini}, {"mkobj", mkobj}, {"mkobjq", mkobjq}, {"mksm", mksm}, {"modfk", modfk}, {"modi", modi}, {"modik", modik}, {"movf", movf}, {"movi", movi}, {"mulf", mulf},
    {"mulfk", mulfk}, {"mulfkr", mulfkr}, {"muli", muli}, {"mulik", mulik}, {"mulikr", mulikr}, {"ncall", ncall}, {"ncallv", ncallv}, {"negf", negf},
    {"negi", negi}, {"nleft", nleft}, {"noflag", noflag}, {"notflag", notflag}, {"notnull", notnull}, {"nullslot", nullslot}, {"numf", numf},
    {"objcls", objcls}, {"ori", ori}, {"orik", orik}, {"packb", packb}, {"pickeqk", pickeqk}, {"pickf", pickf}, {"pickltk", pickltk}, {"poisonslot", poisonslot}, {"popcnti", popcnti}, {"pushf", pushf},
    {"pushi", pushi}, {"pusho", pusho}, {"putsm", putsm}, {"rcntae", rcntae}, {"rcntai", rcntai}, {"rcntde", rcntde}, {"rcntdi", rcntdi}, {"rdbw", rdbw}, {"ret", ret},
    {"roundi", roundi}, {"safepoint", safepoint}, {"sameobj", sameobj}, {"setf", setf}, {"setfalse", setfalse}, {"setfk", setfk}, {"setik", setik},
    {"setnull", setnull}, {"setobj", setobj}, {"setpf", setpf}, {"setpi", setpi}, {"setraw", setraw}, {"settrue", settrue}, {"setv", setv}, {"setv2", setv2},
    {"setv4", setv4}, {"setwb", setwb}, {"setwi", setwi}, {"shli", shli}, {"shlik", shlik}, {"shri", shri}, {"shrik", shrik}, {"sizew", sizew}, {"slotk", slotk}, {"sqrtf", sqrtf},
    {"storeb", storeb}, {"storeby", storeby}, {"storef", storef}, {"storei", storei}, {"storew", storew}, {"subf", subf}, {"subfk", subfk},
    {"subfkr", subfkr}, {"subi", subi}, {"subik", subik}, {"subikr", subikr}, {"tof32", tof32}, {"tzcnti", tzcnti}, {"ushr32", ushr32},
    {"ushri", ushri}, {"ushrik", ushrik}, {"v2abs", v2abs}, {"v2add", v2add}, {"v2all", v2all}, {"v2div", v2div}, {"v2eq", v2eq}, {"v2lane", v2lane},
    {"v2le", v2le}, {"v2lt", v2lt}, {"v2max", v2max}, {"v2min", v2min}, {"v2mul", v2mul}, {"v2neg", v2neg}, {"v2sqrt", v2sqrt}, {"v2sub", v2sub},
    {"v2sum", v2sum}, {"v4abs", v4abs}, {"v4add", v4add}, {"v4all", v4all}, {"v4div", v4div}, {"v4eq", v4eq}, {"v4high", v4high}, {"v4lane", v4lane},
    {"v4le", v4le}, {"v4low", v4low}, {"v4lt", v4lt}, {"v4max", v4max}, {"v4min", v4min}, {"v4mul", v4mul}, {"v4neg", v4neg}, {"v4of", v4of},
    {"v4sqrt", v4sqrt}, {"v4sub", v4sub}, {"v4sum", v4sum}, {"valpb", valpb}, {"valpf", valpf}, {"valph", valph}, {"valpi", valpi}, {"valpm", valpm},
    {"valpn", valpn}, {"valpq", valpq}, {"valps", valps}, {"valpw", valpw}, {"vand", vand}, {"vandn", vandn}, {"vcell", vcell}, {"vfirsts", vfirsts},
    {"vlasts", vlasts}, {"vnot", vnot}, {"vor", vor}, {"waddi", waddi}, {"waddik", waddik}, {"wmuli", wmuli}, {"wmulik", wmulik}, {"wnegi", wnegi}, {"wrbw", wrbw}, {"wsubi", wsubi},
    {"wsubik", wsubik}, {"xori", xori}, {"xorik", xorik},
};

}  // namespace

namespace {
// The step named, as its C++ function (steps.cpp) called: false where no family is so named, or the
// registers are not those it takes.
bool calledStep(std::string_view family, std::string_view registers, Step& st) {
    const CalledFamily* f = calledFamily(family);
    if (f == nullptr) return false;
    uint8_t regs[3] = {}, levels[3] = {};
    int n = 0;
    size_t k = 0;
    while (k < registers.size()) {
        if (registers[k] != '_' || n == f->count) return false;
        k++;
        int v = 0, digits = 0;
        while (k < registers.size() && registers[k] >= '0' && registers[k] <= '9' && digits < 3) v = v * 10 + (registers[k++] - '0'), digits++;
        const int most = (f->kind[n] == 'i' ? kIntRegisterCount : kFloatRegisterCount) - 1;
        if (digits == 0 || v > most) return false;
        regs[n] = static_cast<uint8_t>(v);
        levels[f->level[n]] = static_cast<uint8_t>(v);
        n++;
    }
    if (n != f->count) return false;
    st.emit = called;
    st.call = f->call;
    st.callOnly = true;
    std::memcpy(st.regs, regs, sizeof regs);
    std::memcpy(st.levels, levels, sizeof levels);
    return true;
}
}  // namespace

bool emittedStep(std::string_view name, Step& st, bool calledOnly) {
    // The family: the name up to its registers (addik_3_4: addik, then 3 and 4).
    size_t cut = name.size();
    for (size_t k = 1; k + 1 < name.size(); k++)
        if (name[k] == '_' && name[k + 1] >= '0' && name[k + 1] <= '9') {
            cut = k;
            break;
        }
    const std::string_view family = name.substr(0, cut);
    if (calledOnly) return calledStep(family, name.substr(cut), st);
    size_t lo = 0, hi = std::size(kFamilies);
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (std::string_view(kFamilies[mid].name) < family) lo = mid + 1;
        else hi = mid;
    }
    if (lo == std::size(kFamilies) || std::string_view(kFamilies[lo].name) != family) return calledStep(family, name.substr(cut), st);
    const Family& f = kFamilies[lo];
    // (ret has no C++ step: what it gives is where the VM goes on, not a way on. It has no registers.)
    const CalledFamily* kinds = calledFamily(family);
    if (kinds == nullptr) {
        // (hchkall: four int registers, one more than a C++ step takes. tests/native_four_rows.ww checks it.)
        int named = 0;
        size_t k = cut;
        while (family == "hchkall" && k < name.size() && name[k] == '_' && named < 4) {
            int v = 0, digits = 0;
            for (k++; k < name.size() && name[k] >= '0' && name[k] <= '9' && digits < 3; k++, digits++) v = v * 10 + (name[k] - '0');
            if (digits == 0 || v >= kIntRegisterCount) return false;
            st.regs[named++] = static_cast<uint8_t>(v);
        }
        if (k != name.size() || (family == "hchkall") != (named == 4)) return false;
        st.emit = f.emit;
        return true;
    }
    uint8_t regs[3] = {};
    int n = 0;
    size_t k = cut;
    while (k < name.size()) {
        if (name[k] != '_' || n == kinds->count) return false;
        k++;
        int v = 0, digits = 0;
        while (k < name.size() && name[k] >= '0' && name[k] <= '9' && digits < 3) v = v * 10 + (name[k++] - '0'), digits++;
        const int most = (kinds->kind[n] == 'i' ? kIntRegisterCount : kFloatRegisterCount) - 1;
        if (digits == 0 || v > most) return false;
        regs[n] = static_cast<uint8_t>(v);
        st.levels[kinds->level[n]] = static_cast<uint8_t>(v);
        n++;
    }
    if (n != kinds->count) return false;
    st.emit = f.emit;
    st.call = kinds->call;  // (where the emitted step leaves the work to C++)
    std::memcpy(st.regs, regs, sizeof regs);
    return true;
}

std::vector<std::string_view> emittedFamilies() {
    std::vector<std::string_view> out;
    for (const Family& f : kFamilies) out.emplace_back(f.name);
    return out;
}
bool writesBeforeLeaving(std::string_view family) {
    static constexpr std::string_view kWriters[] = {"addi", "subi", "muli", "addik", "addikr", "subik", "subikr", "mulik", "mulikr"};
    for (const std::string_view w : kWriters)
        if (w == family) return true;
    return false;
}
int emittedRegisters(std::string_view family) {
    const CalledFamily* f = calledFamily(family);
    return f != nullptr ? f->count : family == "ret" ? 0 : -1;
}

}  // namespace ww::native
