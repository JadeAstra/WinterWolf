// The steps native code writes itself on x86-64 (emitter plan part 2): whole number arithmetic,
// slots, moves, comparisons and jumps, each a function writing the instructions its stencil's
// Clang code came to. They keep the stencils' conventions, as stencils run beside them in the same
// regions (question 3): the frame in r12; i0 to i10 in r13, r14, r15, rdi, rsi, rdx, rcx, r8, r9,
// r11, rax (preserve_none's order); a comparison's answer in i9; floats in xmm0 to xmm7 (none
// written here yet); r10, rbx and xmm8 to xmm15 free for a step's own work. A step leaves every
// register it does not write as it found it, and the flags are nobody's between steps.
//
// Each step does what its stencil does, to the bit: the check (ww --native-check) runs every one
// beside its stencil, for every choice of registers, and compares all the registers after.

#include <cstddef>
#include <cstring>
#include <stdexcept>
#include <string>

#include "native.h"
#include "layout.h"
#include "x64.h"

namespace ww::native {

namespace {

using namespace x64;
namespace Lay = layout;

constexpr Reg kBase = r12;
constexpr Reg kInts[11] = {r13, r14, r15, rdi, rsi, rdx, rcx, r8, r9, r11, rax};
constexpr Reg kFlag = r11;  // i9
constexpr Reg kScratch = r10, kScratch2 = rbx;

Reg I(const Step& st, int k) { return kInts[st.regs[k]]; }

// A slot's place in the frame (its payload 8 bytes on), as the stencils' ww_slotat builds it in.
Mem slotAt(int64_t slot, int part = 0) {
    const int64_t v = slot * 16 + part;
    if (slot < 0 || v > INT32_MAX) throw std::runtime_error("native code: a slot too far for an instruction to reach");
    return at(kBase, static_cast<int32_t>(v));
}
// A word of the region's context, laid in the frame past the function's slots.
Mem contextAt(const EmitPlace& p, size_t offset) {
    const int64_t v = p.contextSlot * 16 + static_cast<int64_t>(offset);
    if (p.contextSlot < 0 || v > INT32_MAX) throw std::runtime_error("native code: a region with no room for its context");
    return at(kBase, static_cast<int32_t>(v));
}
bool fits32(int64_t v) { return v >= INT32_MIN && v <= INT32_MAX; }

// op d, k: with the constant in the instruction where it fits 32 bits, through r10 where not.
void aluK(Encoder& e, Encoder::Alu op, Reg d, int64_t k) {
    if (fits32(k)) {
        e.aluImm(op, d, static_cast<int32_t>(k));
    } else {
        e.movImm(kScratch, k);
        e.alu(op, d, kScratch);
    }
}

// A slot written whole, its kind and payload in one store (as the stencils' storeSlotAt).
void storeSlot(Encoder& e, const Mem& m, uint8_t kind, Reg payload) {
    uint8_t k[16] = {};
    k[0] = kind;
    e.movqToXmm(xmm(15), payload);
    e.loadapdK(xmm(14), k);
    e.punpcklqdq(xmm(14), xmm(15));
    e.storeupd(m, xmm(14));
}

// The VM's flag: leaving where it is set (a collection, or a thread waiting on this one).
void attention(Encoder& e, const EmitPlace& p) {
    e.load(kScratch, contextAt(p, offsetof(RegionContext, attention)));
    e.cmpByteImm(at(kScratch), 0);
    e.jump(NE, exit());
}

// a = a / b or a % b (or by the constant k where `byK`), as idiv gives them: the dividend in rax
// and rdx, which are i10 and i5, kept in xmm15 and xmm14 about it.
void divide(Encoder& e, Reg a, Reg b, bool byK, int64_t k, bool remainder) {
    e.movqToXmm(xmm(15), rax);
    e.movqToXmm(xmm(14), rdx);
    Reg divisor;
    if (byK) {
        e.movImm(kScratch, k);
        divisor = kScratch;
    } else if (b == rax || b == rdx) {
        e.mov(kScratch, b);
        divisor = kScratch;
    } else {
        divisor = b;
    }
    if (a != rax) e.mov(rax, a);
    e.cqo();
    e.idiv(divisor);
    const Reg result = remainder ? rdx : rax;
    if (a != result) e.mov(a, result);
    if (a != rax) e.movqFromXmm(rax, xmm(15));
    if (a != rdx) e.movqFromXmm(rdx, xmm(14));
}

// a = a shifted by (b & 63), the count in cl (rcx is i6), kept in r10 about it.
void shiftBy(Encoder& e, Encoder::Shift op, Reg a, Reg b) {
    if (b == rcx) {
        e.shiftCl(op, a);
        return;
    }
    e.mov(kScratch, rcx);
    e.mov(rcx, b);
    if (a == rcx) {
        e.shiftCl(op, kScratch);
        e.mov(rcx, kScratch);
    } else {
        e.shiftCl(op, a);
        e.mov(rcx, kScratch);
    }
}

// i9 = whether the comparison last made holds: the register cleared before the comparison where
// the comparison does not read it, made from r10 after where it does.
template <typename Compare>
void flagOf(Encoder& e, Cond c, bool readsFlag, Compare compare) {
    if (!readsFlag) {
        e.alu32(Encoder::Xor, kFlag, kFlag);
        compare();
        e.set(c, kFlag);
    } else {
        compare();
        e.set(c, kScratch);
        e.movzxByte(kFlag, kScratch);
    }
}

// cmp a, k: the constant in the instruction where it fits, through r10 where not.
void cmpK(Encoder& e, Reg a, int64_t k) { aluK(e, Encoder::Cmp, a, k); }

// A range's count (rcnt...): from `from` to `to`, at most INT64_MAX, 0 where `empty` holds.
void rangeCount(Encoder& e, Reg c, Reg s, bool ascending, bool inclusive) {
    const Reg hi = ascending ? c : s, lo = ascending ? s : c;
    e.mov(kScratch, hi);
    e.alu(Encoder::Sub, kScratch, lo);
    if (inclusive) e.aluImm(Encoder::Add, kScratch, 1);
    e.movImm64(kScratch2, INT64_MAX);
    e.alu(Encoder::Cmp, kScratch, kScratch2);
    e.cmov(A, kScratch, kScratch2);
    e.alu32(Encoder::Xor, kScratch2, kScratch2);
    e.alu(Encoder::Cmp, c, s);
    e.cmov(ascending ? L : G, kScratch, kScratch2);
    e.mov(c, kScratch);
}

using Enc = Encoder;
#define STEP(name) bool name(Encoder& e, const Step& st, const EmitPlace& p)
#define UNUSED (void)p, (void)st

// ---- Whole numbers ----

STEP(setik) { (void)p; e.movImm(I(st, 0), st.ki); return true; }
STEP(deci) { (void)p; e.dec(I(st, 0)); return true; }
STEP(movi) {
    (void)p;
    if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    return true;
}
STEP(addwi) { (void)p; e.alu(Enc::Add, I(st, 0), I(st, 1)); return true; }
STEP(addwik) { (void)p; aluK(e, Enc::Add, I(st, 0), st.ki); return true; }

// Checked: worked out in r10, left for the VM on an overflow before the register changes.
template <Enc::Alu op>
bool checked3(Encoder& e, const Step& st) {
    e.mov(kScratch, I(st, 1));
    e.alu(op, kScratch, I(st, 2));
    e.jump(O, exit());
    e.mov(I(st, 0), kScratch);
    return true;
}
STEP(addi) { (void)p; return checked3<Enc::Add>(e, st); }
STEP(subi) { (void)p; return checked3<Enc::Sub>(e, st); }
STEP(muli) {
    (void)p;
    e.mov(kScratch, I(st, 1));
    e.imul(kScratch, I(st, 2));
    e.jump(O, exit());
    e.mov(I(st, 0), kScratch);
    return true;
}
template <Enc::Alu op>
bool checkedK(Encoder& e, const Step& st, bool reversed) {
    if (reversed && op == Enc::Sub) {
        e.movImm(kScratch, st.ki);
        e.alu(Enc::Sub, kScratch, I(st, 1));
    } else {
        e.mov(kScratch, I(st, 1));
        if (fits32(st.ki)) {
            e.aluImm(op, kScratch, static_cast<int32_t>(st.ki));
        } else {
            e.movImm(kScratch2, st.ki);
            e.alu(op, kScratch, kScratch2);
        }
    }
    e.jump(O, exit());
    e.mov(I(st, 0), kScratch);
    return true;
}
STEP(addik) { (void)p; return checkedK<Enc::Add>(e, st, false); }
STEP(addikr) { (void)p; return checkedK<Enc::Add>(e, st, true); }
STEP(subik) { (void)p; return checkedK<Enc::Sub>(e, st, false); }
STEP(subikr) { (void)p; return checkedK<Enc::Sub>(e, st, true); }
STEP(mulik) {
    (void)p;
    if (fits32(st.ki)) {
        e.imulImm(kScratch, I(st, 1), static_cast<int32_t>(st.ki));
    } else {
        e.movImm(kScratch, st.ki);
        e.imul(kScratch, I(st, 1));
    }
    e.jump(O, exit());
    e.mov(I(st, 0), kScratch);
    return true;
}
STEP(mulikr) { return mulik(e, st, p); }
STEP(inci) {
    (void)p;
    e.mov(kScratch, I(st, 0));
    e.aluImm(Enc::Add, kScratch, 1);
    e.jump(O, exit());
    e.mov(I(st, 0), kScratch);
    return true;
}

STEP(divi) { (void)p; divide(e, I(st, 0), I(st, 1), false, 0, false); return true; }
STEP(modi) { (void)p; divide(e, I(st, 0), I(st, 1), false, 0, true); return true; }
STEP(divik) {
    (void)p;
    if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    divide(e, I(st, 0), noReg, true, st.ki, false);
    return true;
}
STEP(modik) {
    (void)p;
    if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    divide(e, I(st, 0), noReg, true, st.ki, true);
    return true;
}
STEP(andi) { (void)p; e.alu(Enc::And, I(st, 0), I(st, 1)); return true; }
STEP(ori) { (void)p; e.alu(Enc::Or, I(st, 0), I(st, 1)); return true; }
STEP(xori) { (void)p; e.alu(Enc::Xor, I(st, 0), I(st, 1)); return true; }
STEP(waddi) { (void)p; e.alu(Enc::Add, I(st, 0), I(st, 1)); return true; }
STEP(wsubi) { (void)p; e.alu(Enc::Sub, I(st, 0), I(st, 1)); return true; }
STEP(wmuli) { (void)p; e.imul(I(st, 0), I(st, 1)); return true; }
STEP(shli) { (void)p; shiftBy(e, Enc::Shl, I(st, 0), I(st, 1)); return true; }
STEP(shri) { (void)p; shiftBy(e, Enc::Sar, I(st, 0), I(st, 1)); return true; }
STEP(ushri) { (void)p; shiftBy(e, Enc::Shr, I(st, 0), I(st, 1)); return true; }
STEP(negi) {
    (void)p;
    e.mov(kScratch, I(st, 1));
    e.neg(kScratch);
    e.jump(O, exit());
    e.mov(I(st, 0), kScratch);
    return true;
}
STEP(mini) {
    (void)p;
    e.alu(Enc::Cmp, I(st, 1), I(st, 0));
    e.cmov(L, I(st, 0), I(st, 1));
    return true;
}
STEP(maxi) {
    (void)p;
    e.alu(Enc::Cmp, I(st, 1), I(st, 0));
    e.cmov(G, I(st, 0), I(st, 1));
    return true;
}
// a = b op K.
template <Enc::Alu op>
bool withK(Encoder& e, const Step& st) {
    const Reg a = I(st, 0), b = I(st, 1);
    if (fits32(st.ki)) {
        if (a != b) e.mov(a, b);
        e.aluImm(op, a, static_cast<int32_t>(st.ki));
    } else {
        e.movImm(kScratch, st.ki);
        if (a != b) e.mov(a, b);
        e.alu(op, a, kScratch);
    }
    return true;
}
STEP(andik) { (void)p; return withK<Enc::And>(e, st); }
STEP(orik) { (void)p; return withK<Enc::Or>(e, st); }
STEP(xorik) { (void)p; return withK<Enc::Xor>(e, st); }
STEP(waddik) { (void)p; return withK<Enc::Add>(e, st); }
STEP(wsubik) { (void)p; return withK<Enc::Sub>(e, st); }
STEP(wmulik) {
    (void)p;
    if (fits32(st.ki)) {
        e.imulImm(I(st, 0), I(st, 1), static_cast<int32_t>(st.ki));
    } else {
        e.movImm(kScratch, st.ki);
        if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
        e.imul(I(st, 0), kScratch);
    }
    return true;
}
template <Enc::Shift op>
bool shiftK(Encoder& e, const Step& st, int64_t k) {
    if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    if ((k & 63) != 0) e.shiftImm(op, I(st, 0), static_cast<uint8_t>(k & 63));
    return true;
}
STEP(shlik) { (void)p; return shiftK<Enc::Shl>(e, st, st.ki); }
STEP(shrik) { (void)p; return shiftK<Enc::Sar>(e, st, st.ki); }
STEP(ushrik) { (void)p; return shiftK<Enc::Shr>(e, st, st.ki); }
STEP(ushr32) { (void)p; return shiftK<Enc::Shr>(e, st, 32); }

// ---- Checks of one int ----

STEP(chkdivi) {
    (void)p;
    e.lea(kScratch, at(I(st, 0), 1));
    e.aluImm(Enc::Cmp, kScratch, 1);
    e.jump(BE, exit());
    return true;
}
STEP(chkshift) {
    (void)p;
    e.aluImm(Enc::Cmp, I(st, 0), 63);
    e.jump(A, exit());
    return true;
}
STEP(chkbyte) {
    (void)p;
    cmpK(e, I(st, 0), 255);
    e.jump(A, exit());
    return true;
}
STEP(absi) {
    (void)p;
    e.mov(kScratch, I(st, 0));
    e.neg(kScratch);
    e.jump(O, exit());
    e.cmov(NS, I(st, 0), kScratch);
    return true;
}
STEP(rcntae) { (void)p; rangeCount(e, I(st, 0), I(st, 1), true, false); return true; }
STEP(rcntai) { (void)p; rangeCount(e, I(st, 0), I(st, 1), true, true); return true; }
STEP(rcntde) { (void)p; rangeCount(e, I(st, 0), I(st, 1), false, false); return true; }
STEP(rcntdi) { (void)p; rangeCount(e, I(st, 0), I(st, 1), false, true); return true; }

// ---- Jumps and comparisons ----

// To the step's target where the comparison of two ints (or an int and K) gives `c`.
template <Cond c>
bool jumpII(Encoder& e, const Step& st) {
    e.alu(Enc::Cmp, I(st, 0), I(st, 1));
    e.jump(c, region(st.jump));
    return true;
}
template <Cond c>
bool jumpIK(Encoder& e, const Step& st) {
    cmpK(e, I(st, 0), st.ki);
    e.jump(c, region(st.jump));
    return true;
}
STEP(jgeii) { (void)p; return jumpII<GE>(e, st); }
STEP(jneii) { (void)p; return jumpII<NE>(e, st); }
STEP(jnltii) { (void)p; return jumpII<GE>(e, st); }
STEP(jnleii) { (void)p; return jumpII<G>(e, st); }
STEP(jngtii) { (void)p; return jumpII<LE>(e, st); }
STEP(jngeii) { (void)p; return jumpII<L>(e, st); }
STEP(jneqii) { (void)p; return jumpII<NE>(e, st); }
STEP(jeqii) { (void)p; return jumpII<E>(e, st); }
STEP(jnltik) { (void)p; return jumpIK<GE>(e, st); }
STEP(jnleik) { (void)p; return jumpIK<G>(e, st); }
STEP(jngtik) { (void)p; return jumpIK<LE>(e, st); }
STEP(jngeik) { (void)p; return jumpIK<L>(e, st); }
STEP(jneqik) { (void)p; return jumpIK<NE>(e, st); }
STEP(jeqik) { (void)p; return jumpIK<E>(e, st); }

template <Cond c>
bool compareII(Encoder& e, const Step& st) {
    const Reg a = I(st, 0), b = I(st, 1);
    flagOf(e, c, a == kFlag || b == kFlag, [&] { e.alu(Enc::Cmp, a, b); });
    return true;
}
template <Cond c>
bool compareIK(Encoder& e, const Step& st) {
    const Reg a = I(st, 0);
    flagOf(e, c, a == kFlag, [&] { cmpK(e, a, st.ki); });
    return true;
}
STEP(ltii) { (void)p; return compareII<L>(e, st); }
STEP(leii) { (void)p; return compareII<LE>(e, st); }
STEP(gtii) { (void)p; return compareII<G>(e, st); }
STEP(geii) { (void)p; return compareII<GE>(e, st); }
STEP(eqii) { (void)p; return compareII<E>(e, st); }
STEP(ltik) { (void)p; return compareIK<L>(e, st); }
STEP(leik) { (void)p; return compareIK<LE>(e, st); }
STEP(gtik) { (void)p; return compareIK<G>(e, st); }
STEP(geik) { (void)p; return compareIK<GE>(e, st); }
STEP(eqik) { (void)p; return compareIK<E>(e, st); }

STEP(jfalse) {
    (void)p;
    e.test(kFlag, kFlag);
    e.jump(E, region(st.jump));
    return true;
}
STEP(jtrue) {
    (void)p;
    e.test(kFlag, kFlag);
    e.jump(NE, region(st.jump));
    return true;
}
STEP(notflag) {
    UNUSED;
    e.test(kFlag, kFlag);
    e.set(E, kScratch);
    e.movzxByte(kFlag, kScratch);
    return true;
}
STEP(noflag) {
    UNUSED;
    e.alu32(Enc::Xor, kFlag, kFlag);
    return true;
}
STEP(isnull) {
    (void)p;
    e.alu32(Enc::Xor, kFlag, kFlag);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindNull);
    e.set(E, kFlag);
    return true;
}
STEP(loadflag) {
    (void)p;
    e.cmpByteImm(slotAt(st.slot), Lay::kKindBool);
    e.jump(NE, exit());
    e.alu32(Enc::Xor, kFlag, kFlag);
    e.cmpByteImm(slotAt(st.slot, 8), 0);
    e.set(NE, kFlag);
    return true;
}

// ---- Slots ----

STEP(loadi) { (void)p; e.load(I(st, 0), slotAt(st.slot, 8)); return true; }
STEP(storei) { (void)p; storeSlot(e, slotAt(st.slot), Lay::kKindInt, I(st, 0)); return true; }
STEP(storeby) { (void)p; storeSlot(e, slotAt(st.slot), Lay::kKindByte, I(st, 0)); return true; }
STEP(storeb) {
    (void)p;
    e.test(kFlag, kFlag);
    e.set(NE, kScratch);
    e.movzxByte(kScratch, kScratch);
    storeSlot(e, slotAt(st.slot), Lay::kKindBool, kScratch);
    return true;
}
STEP(nullslot) {
    (void)p;
    e.pxor(xmm(14), xmm(14));
    e.storeupd(slotAt(st.slot), xmm(14));
    return true;
}
STEP(poisonslot) {
    (void)p;
    uint8_t k[16] = {Lay::kKindUndefined};
    e.loadapdK(xmm(14), k);
    e.storeupd(slotAt(st.slot), xmm(14));
    return true;
}
STEP(copyslot) {
    (void)p;
    e.loadupd(xmm(14), slotAt(st.slot2));
    e.storeupd(slotAt(st.slot), xmm(14));
    return true;
}
STEP(chki) {
    (void)p;
    const int ok = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindInt);
    e.jump(E, local(ok));
    e.cmpByteImm(slotAt(st.slot), Lay::kKindByte);
    e.jump(NE, exit());
    e.bind(ok);
    return true;
}
// A slot's kind checked to be `kind`, the region left where it is not.
bool kindIs(Encoder& e, const Step& st, uint8_t kind) {
    e.cmpByteImm(slotAt(st.slot), kind);
    e.jump(NE, exit());
    return true;
}
STEP(chkf) { (void)p; return kindIs(e, st, Lay::kKindFloat); }
STEP(chkint) { (void)p; return kindIs(e, st, Lay::kKindInt); }
STEP(chkbyk) { (void)p; return kindIs(e, st, Lay::kKindByte); }
STEP(homesi) {
    e.store(contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 8), I(st, 0));
    return true;
}
STEP(homeli) {
    e.load(I(st, 0), contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 8));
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
// A region made first's loops' ends (registers-plan.html part B): the times round counted at the
// word named; the region's own loop's (loopbackc) leaving once for the counts, past
// kCountedRounds, while the word after is 0 (see the stencils').
STEP(loopbackc) {
    attention(e, p);
    e.movRef(kScratch, Ref{RefKind::RegionRounds, static_cast<uint64_t>(st.ki)});
    e.incMem(at(kScratch));
    e.aluMemImm(Enc::Cmp, at(kScratch), static_cast<int32_t>(Lay::kCountedRounds));
    e.jump(B, region(st.jump));
    e.aluMemImm(Enc::Cmp, at(kScratch, 8), 0);
    e.jump(NE, region(st.jump));
    e.storeImm32(at(kScratch, 8), 2);
    e.jump(exit());
    return false;
}
STEP(loopbackn) {
    e.movRef(kScratch, Ref{RefKind::RegionRounds, static_cast<uint64_t>(st.ki)});
    e.incMem(at(kScratch));
    attention(e, p);
    e.jump(region(st.jump));
    return false;
}
STEP(count) {
    (void)p;
    e.movRef(kScratch, Ref{RefKind::Counter, static_cast<uint64_t>(st.ki)});
    e.incMem(at(kScratch));
    return true;
}
STEP(ret) {
    (void)p;
    e.movImm(rax, st.ret);
    e.ret();
    return false;
}

#undef STEP
#undef UNUSED

struct Family {
    const char* name;
    StepEmitter emit;
    uint8_t regs;  // how many registers its name gives
};
// In name order, for the binary search.
constexpr Family kFamilies[] = {
    {"absi", absi, 1},      {"addi", addi, 3},       {"addik", addik, 2},     {"addikr", addikr, 2},   {"addwi", addwi, 2},
    {"addwik", addwik, 1},  {"andi", andi, 2},       {"andik", andik, 2},     {"chkbyk", chkbyk, 0},   {"chkbyte", chkbyte, 1},
    {"chkdivi", chkdivi, 1}, {"chkf", chkf, 0},      {"chki", chki, 0},       {"chkint", chkint, 0},   {"chkshift", chkshift, 1},
    {"copyslot", copyslot, 0}, {"count", count, 0},  {"deci", deci, 1},       {"divi", divi, 2},       {"divik", divik, 2},
    {"eqii", eqii, 2},      {"eqik", eqik, 1},       {"geii", geii, 2},       {"geik", geik, 1},       {"gtii", gtii, 2},
    {"gtik", gtik, 1},      {"homeli", homeli, 1},   {"homesi", homesi, 1},   {"inci", inci, 1},       {"isnull", isnull, 0},
    {"jeqii", jeqii, 2},    {"jeqik", jeqik, 1},     {"jfalse", jfalse, 0},   {"jgeii", jgeii, 2},     {"jneii", jneii, 2},
    {"jneqii", jneqii, 2},  {"jneqik", jneqik, 1},   {"jngeii", jngeii, 2},   {"jngeik", jngeik, 1},   {"jngtii", jngtii, 2},
    {"jngtik", jngtik, 1},  {"jnleii", jnleii, 2},   {"jnleik", jnleik, 1},   {"jnltii", jnltii, 2},   {"jnltik", jnltik, 1},
    {"jtrue", jtrue, 0},    {"jump", jump, 0},       {"leii", leii, 2},       {"leik", leik, 1},       {"loadflag", loadflag, 0},
    {"loadi", loadi, 1},    {"loopback", loopback, 0}, {"loopbackc", loopbackc, 0}, {"loopbackn", loopbackn, 0}, {"ltii", ltii, 2},
    {"ltik", ltik, 1},      {"maxi", maxi, 2},       {"mini", mini, 2},       {"modi", modi, 2},       {"modik", modik, 2},
    {"movi", movi, 2},      {"muli", muli, 3},       {"mulik", mulik, 2},     {"mulikr", mulikr, 2},   {"negi", negi, 2},
    {"noflag", noflag, 0},  {"notflag", notflag, 0}, {"nullslot", nullslot, 0}, {"ori", ori, 2},       {"orik", orik, 2},
    {"poisonslot", poisonslot, 0}, {"rcntae", rcntae, 2}, {"rcntai", rcntai, 2}, {"rcntde", rcntde, 2}, {"rcntdi", rcntdi, 2},
    {"ret", ret, 0},        {"safepoint", safepoint, 0}, {"setik", setik, 1}, {"shli", shli, 2},       {"shlik", shlik, 2},
    {"shri", shri, 2},      {"shrik", shrik, 2},     {"storeb", storeb, 0},   {"storeby", storeby, 1}, {"storei", storei, 1},
    {"subi", subi, 3},      {"subik", subik, 2},     {"subikr", subikr, 2},   {"ushr32", ushr32, 2},   {"ushri", ushri, 2},
    {"ushrik", ushrik, 2},  {"waddi", waddi, 2},     {"waddik", waddik, 2},   {"wmuli", wmuli, 2},     {"wmulik", wmulik, 2},
    {"wsubi", wsubi, 2},    {"wsubik", wsubik, 2},   {"xori", xori, 2},       {"xorik", xorik, 2},
};

}  // namespace

bool emittedStep(std::string_view name, Step& st) {
    // The family: the name up to its registers (addik_3_4: addik, then 3 and 4).
    size_t cut = name.size();
    for (size_t k = 1; k + 1 < name.size(); k++)
        if (name[k] == '_' && name[k + 1] >= '0' && name[k + 1] <= '9') {
            cut = k;
            break;
        }
    const std::string_view family = name.substr(0, cut);
    size_t lo = 0, hi = std::size(kFamilies);
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (std::string_view(kFamilies[mid].name) < family) lo = mid + 1;
        else hi = mid;
    }
    if (lo == std::size(kFamilies) || std::string_view(kFamilies[lo].name) != family) return false;
    const Family& f = kFamilies[lo];
    // Its registers: whole number registers 0 to 10, as many as the family's name gives.
    uint8_t regs[3] = {};
    int n = 0;
    size_t k = cut;
    while (k < name.size()) {
        if (name[k] != '_' || n == 3) return false;
        k++;
        int v = 0, digits = 0;
        while (k < name.size() && name[k] >= '0' && name[k] <= '9') v = v * 10 + (name[k++] - '0'), digits++;
        if (digits == 0 || v > 10) return false;
        regs[n++] = static_cast<uint8_t>(v);
    }
    if (n != f.regs) return false;
    st.emit = f.emit;
    std::memcpy(st.regs, regs, sizeof regs);
    return true;
}

std::vector<std::string_view> emittedFamilies() {
    std::vector<std::string_view> out;
    for (const Family& f : kFamilies) out.emplace_back(f.name);
    return out;
}
int emittedRegisters(std::string_view family) {
    for (const Family& f : kFamilies)
        if (family == f.name) return f.regs;
    return -1;
}

}  // namespace ww::native
