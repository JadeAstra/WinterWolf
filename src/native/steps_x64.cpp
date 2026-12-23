#include <array>
// The steps native code writes itself on x86-64 (emitter plan parts 2 and 3): each a function
// writing a step's instructions, or its commonest case and a call of the step's C++ (steps.cpp)
// for the rest; a step not here is a call of its C++ alone. The conventions (emitter plan part 4):
// the frame in r12; i0 to i11 in r13, r14, r15, rdi, rsi, rdx, rcx, r8, r9, r11, rax, rbx; a
// comparison's answer in i9; floats f0 to f11 in xmm0 to xmm11, each whole; r10, rbp and xmm12 to
// xmm15 free for a step's own work. A step leaves every register it does not write as it found it,
// and the flags are nobody's between steps.
//
// Each step does what its C++ does, to the bit: the check (ww --native-check) runs every one beside
// its C++, for every choice of registers, and compares all the registers, slots and objects after.

#include <cstddef>
#include <algorithm>
#include <cstring>
#include <functional>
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
constexpr Reg kInts[kIntRegisterCount] = {r13, r14, r15, rdi, rsi, rdx, rcx, r8, r9, r11, rax, rbx};
constexpr Reg kFlag = r11;  // i9
constexpr Reg kScratch = r10, kScratch2 = rbp;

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

// A step done by its C++ function (below): what an emitted step does where it does not do the work.
void callStep(Encoder& e, const Step& st, const EmitPlace& p);

// The receiver of a method of a value type (CallInfo::valueClass, 2026-12-07): a Ref, none deep, to an item of a list
// holding the class's values (a for loop's variable over them), or to a frame's place of the class; or a box of it.
// Else to `other`. The item's index and the list's core are the callee's steps' to check, as the VM's R_INVOKE leaves
// them to the method's reads. (rcx, r8, r9.)
void valueReceiver(Encoder& e, const CallInfo& c, int other) {
    const int ok = e.label(), notRef = e.label(), notList = e.label();
    e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
    e.load32(r8, slotAt(c.f));
    e.aluImm(Enc::Cmp, r8, Lay::kKindRef);
    e.jump(NE, local(notRef));
    e.load(r9, slotAt(c.f, 8));
    e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(notList));
    e.load(r9, at(r9, Lay::kListPack));
    e.test(r9, r9);
    e.jump(E, local(other));
    e.cmpByteImm(at(r9, Lay::kPackStore), Lay::kStoreItems);
    e.jump(NE, local(other));
    e.aluLoad(Enc::Cmp, rcx, at(r9, Lay::kPackItemClass));
    e.jump(NE, local(other));
    e.jump(local(ok));
    e.bind(notList);
    e.load(r8, slotAt(c.f));  // (a frame's place: the whole Ref, its offset 0)
    e.aluImm(Enc::Cmp, r8, Lay::kKindRef);
    e.jump(NE, local(other));
    e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypePlaces);
    e.jump(NE, local(other));
    e.aluLoad(Enc::Cmp, rcx, at(r9, Lay::kPlaceClass));
    e.jump(NE, local(other));
    e.jump(local(ok));
    e.bind(notRef);
    if (c.smallId != 0) {  // (a value kept in the value itself: its kind Small, its class's number the class's)
        const int notSmall = e.label();
        e.cmpByteImm(slotAt(c.f), Lay::kKindSmall);
        e.jump(NE, local(notSmall));
        e.load(r8, slotAt(c.f));
        e.shiftImm(Enc::Shr, r8, 32);
        e.aluImm(Enc::Cmp, r8, static_cast<int32_t>(c.smallId));
        e.jump(NE, local(other));
        e.jump(local(ok));
        e.bind(notSmall);
    }
    e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
    e.jump(NE, local(other));
    e.load(r9, slotAt(c.f, 8));
    e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeValue);
    e.jump(NE, local(other));
    e.aluLoad(Enc::Cmp, rcx, at(r9, Lay::kPlaceClass));
    e.jump(NE, local(other));
    e.bind(ok);
}

// Each argument in a slot of the class its parameter's check asks (CallInfo::classes, CHECK_PARAM, 2026-12-03): null
// where the type allows it, or an object of that very class; or of the ObjType a built-in type's asks
// (CallInfo::objTypes); else to `slow`, the call the VM's. (r8 and r9.)
void argClasses(Encoder& e, const CallInfo& c, int slow) {
    for (int k = 0; k < c.argc && k < kNativeCallArgs; k++) {
        if (c.classes[k] == nullptr && c.objTypes[k] == 0 && c.smalls[k] == 0) continue;
        const int fine = e.label();
        if ((c.nullable & (1 << k)) != 0) {
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindNull);
            e.jump(E, local(fine));
        }
        if (c.smalls[k] != 0) {  // (a value kept in the value itself: kind Small, its type's number in the high 32 bits)
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindSmall);
            e.jump(NE, local(slow));
            e.load(r8, slotAt(c.x[k]));
            e.shiftImm(Enc::Shr, r8, 32);
            e.aluImm(Enc::Cmp, r8, static_cast<int32_t>(c.smalls[k]));
            e.jump(NE, local(slow));
            e.bind(fine);
            continue;
        }
        if ((c.valueArgs & (1 << k)) != 0 && c.classes[k] != nullptr) {  // (a value type's: CallInfo::valueArgs)
            const int notRef = e.label();
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.classes[k])));
            e.load(r8, slotAt(c.x[k]));  // (a frame's place: the whole Ref, none deep, its offset 0)
            e.aluImm(Enc::Cmp, r8, Lay::kKindRef);
            e.jump(NE, local(notRef));
            e.load(r8, slotAt(c.x[k], 8));
            e.cmpByteImm(at(r8, Lay::kObjType), Lay::kTypePlaces);
            e.jump(NE, local(slow));
            e.aluLoad(Enc::Cmp, r9, at(r8, Lay::kPlaceClass));
            e.jump(NE, local(slow));
            e.jump(local(fine));
            e.bind(notRef);
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindObj);
            e.jump(NE, local(slow));
            e.load(r8, slotAt(c.x[k], 8));
            e.cmpByteImm(at(r8, Lay::kObjType), Lay::kTypeValue);
            e.jump(NE, local(slow));
            e.aluLoad(Enc::Cmp, r9, at(r8, Lay::kPlaceClass));
            e.jump(NE, local(slow));
            e.bind(fine);
            continue;
        }
        e.cmpByteImm(slotAt(c.x[k]), Lay::kKindObj);
        e.jump(NE, local(slow));
        e.load(r8, slotAt(c.x[k], 8));
        e.cmpByteImm(at(r8, Lay::kObjType), c.classes[k] != nullptr ? Lay::kTypeInstance : c.objTypes[k] - 1);
        e.jump(NE, local(slow));
        if (c.classes[k] != nullptr) {
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.classes[k])));
            if (exactArgClasses()) {
                e.aluLoad(Enc::Cmp, r9, at(r8, Lay::kInstClass));
                e.jump(NE, local(slow));
            } else {
                // The class or one under it, as CHECK_PARAM takes (2026-12-06: toww's executeOp(op : Instruction, ..), each
                // op an enum class's case, Instruction.Normal or .Branch, a class under Instruction: the call the VM's at
                // every guest instruction). Its parents up to kArgClassLevels; deeper the VM's call.
                e.load(r8, at(r8, Lay::kInstClass));
                for (int level = 0; level < kArgClassLevels; level++) {
                    e.alu(Enc::Cmp, r8, r9);
                    e.jump(E, local(fine));
                    e.load(r8, at(r8, Lay::kClassSuper));
                    e.test(r8, r8);
                    e.jump(E, local(slow));
                }
                e.alu(Enc::Cmp, r8, r9);
                e.jump(NE, local(slow));
            }
        }
        e.bind(fine);
    }
}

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

// a op= v (add or sub) in a's own register, checked: on an overflow, undone out of the way (cold),
// so that the VM finds a as it was, and left for it. Exact: the wrapped answer less (more) v is a.
void inPlaceChecked(Encoder& e, Enc::Alu op, Reg a, Reg v) {
    const int undo = e.label();
    e.alu(op, a, v);
    e.jump(O, local(undo));
    e.jump(next());
    e.cold();
    e.bind(undo);
    e.alu(op == Enc::Add ? Enc::Sub : Enc::Add, a, v);
    e.jump(exit());
}
void inPlaceCheckedK(Encoder& e, Enc::Alu op, Reg a, int32_t k) {
    const int undo = e.label();
    e.aluImm(op, a, k);
    e.jump(O, local(undo));
    e.jump(next());
    e.cold();
    e.bind(undo);
    e.aluImm(op == Enc::Add ? Enc::Sub : Enc::Add, a, k);
    e.jump(exit());
}

// The checked steps (part 4). Where the answer's register is none of the operands', the answer is
// written there and then the overflow leaves for the VM (writesBeforeLeaving: the region gives
// that register to nothing the way out reads). Where it is an operand's, that is the value the way
// out writes back for the VM to do the step again: an add or a sub undone out of the way, else
// the answer worked out in r10 and moved there only once it has not overflowed.
template <Enc::Alu op>
bool checked3(Encoder& e, const Step& st) {
    const Reg a = I(st, 0), b = I(st, 1), c = I(st, 2);
    if (a != b && a != c) {
        e.mov(a, b);
        e.alu(op, a, c);
        e.jump(O, exit());
        return true;
    }
    if (a == b && a != c) {
        inPlaceChecked(e, op, a, c);
        return false;
    }
    if (op == Enc::Add && a == c && a != b) {  // a = b + a
        inPlaceChecked(e, op, a, b);
        return false;
    }
    e.mov(kScratch, b);
    e.alu(op, kScratch, c);
    e.jump(O, exit());
    e.mov(a, kScratch);
    return true;
}
STEP(addi) { (void)p; return checked3<Enc::Add>(e, st); }
STEP(subi) { (void)p; return checked3<Enc::Sub>(e, st); }
STEP(muli) {
    (void)p;
    const Reg a = I(st, 0), b = I(st, 1), c = I(st, 2);
    if (a != b && a != c) {
        e.mov(a, b);
        e.imul(a, c);
        e.jump(O, exit());
        return true;
    }
    e.mov(kScratch, b);
    e.imul(kScratch, c);
    e.jump(O, exit());
    e.mov(a, kScratch);
    return true;
}
template <Enc::Alu op>
bool checkedK(Encoder& e, const Step& st, bool reversed) {
    const Reg a = I(st, 0), b = I(st, 1);
    if (!(reversed && op == Enc::Sub) && fits32(st.ki)) {
        if (a == b) {
            inPlaceCheckedK(e, op, a, static_cast<int32_t>(st.ki));
            return false;
        }
        e.mov(a, b);
        e.aluImm(op, a, static_cast<int32_t>(st.ki));
        e.jump(O, exit());
        return true;
    }
    if (reversed && op == Enc::Sub) {
        e.movImm(kScratch, st.ki);
        e.alu(Enc::Sub, kScratch, b);
    } else {
        e.mov(kScratch, b);
        e.movImm(kScratch2, st.ki);
        e.alu(op, kScratch, kScratch2);
    }
    e.jump(O, exit());
    e.mov(a, kScratch);
    return true;
}
STEP(addik) { (void)p; return checkedK<Enc::Add>(e, st, false); }
STEP(addikr) { (void)p; return checkedK<Enc::Add>(e, st, true); }
STEP(subik) { (void)p; return checkedK<Enc::Sub>(e, st, false); }
STEP(subikr) { (void)p; return checkedK<Enc::Sub>(e, st, true); }
STEP(mulik) {
    (void)p;
    const Reg a = I(st, 0), b = I(st, 1);
    if (a != b && fits32(st.ki)) {
        e.imulImm(a, b, static_cast<int32_t>(st.ki));
        e.jump(O, exit());
        return true;
    }
    if (fits32(st.ki)) {
        e.imulImm(kScratch, b, static_cast<int32_t>(st.ki));
    } else {
        e.movImm(kScratch, st.ki);
        e.imul(kScratch, b);
    }
    e.jump(O, exit());
    e.mov(a, kScratch);
    return true;
}
STEP(mulikr) { return mulik(e, st, p); }
STEP(inci) {
    (void)p;
    inPlaceCheckedK(e, Enc::Add, I(st, 0), 1);
    return false;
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
// A loop's end with its test (part 4): out where the VM's flag is set, then back into the loop
// where the comparison holds, on past it where not (the test the loop's head made, at its end).
template <Cond c>
bool loopII(Encoder& e, const Step& st, const EmitPlace& p) {
    attention(e, p);
    e.alu(Enc::Cmp, I(st, 0), I(st, 1));
    e.jump(c, region(st.jump));
    return true;
}
template <Cond c>
bool loopIK(Encoder& e, const Step& st, const EmitPlace& p) {
    attention(e, p);
    cmpK(e, I(st, 0), st.ki);
    e.jump(c, region(st.jump));
    return true;
}
STEP(loopltii) { return loopII<L>(e, st, p); }
STEP(loopleii) { return loopII<LE>(e, st, p); }
STEP(loopgtii) { return loopII<G>(e, st, p); }
STEP(loopgeii) { return loopII<GE>(e, st, p); }
STEP(loopeqii) { return loopII<E>(e, st, p); }
STEP(loopneii) { return loopII<NE>(e, st, p); }
STEP(loopltik) { return loopIK<L>(e, st, p); }
STEP(loopleik) { return loopIK<LE>(e, st, p); }
STEP(loopgtik) { return loopIK<G>(e, st, p); }
STEP(loopgeik) { return loopIK<GE>(e, st, p); }
STEP(loopeqik) { return loopIK<E>(e, st, p); }
STEP(loopneik) { return loopIK<NE>(e, st, p); }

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
// The first character of the string whose address is in `s`, into `d` (which may be `s`): where it is a string of
// one-byte characters (whose order is their bytes') with at least one; else on to `other`. Its characters where
// layout.h's stringUnits finds them (MSVC's std::string keeps up to 15 bytes in itself; the build's check says so).
template <class T>
void firstByte(Encoder& e, Reg s, Reg d, T other) {
    e.cmpByteImm(at(s, Lay::kStringWidth), 1);
    e.jump(NE, other);
    e.aluMemImm(Enc::Cmp, at(s, Lay::kStringLength), 0);
    e.jump(E, other);
#if defined(_MSC_VER)
    const int inPlace = e.label(), done = e.label();
    e.aluMemImm(Enc::Cmp, at(s, Lay::kStringUnits + 24), 16);
    e.jump(B, local(inPlace));
    e.load(d, at(s, Lay::kStringUnits));
    e.loadByte(d, at(d));
    e.jump(local(done));
    e.bind(inPlace);
    e.loadByte(d, at(s, Lay::kStringUnits));
    e.bind(done);
#else
    e.load(d, at(s, Lay::kStringUnits));
    e.loadByte(d, at(d));
#endif
}
// Two strings compared (emitter plan part 11.4), in the code where it can be told there: the same string on both
// sides (equal, and as little or as much as itself); for ==, strings of different lengths, or whose hashes are both
// known and differ (not equal). Anything else the C++ step's (the VM's comparison).
STEP(cmpstr) {
    const int slow = e.label(), other = e.label(), unequal = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.load(kScratch2, slotAt(st.slot2, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
    e.jump(NE, local(slow));
    e.cmpByteImm(at(kScratch2, Lay::kObjType), Lay::kTypeString);
    e.jump(NE, local(slow));
    e.alu(Enc::Cmp, kScratch, kScratch2);
    e.jump(NE, local(other));
    e.movImm(kFlag, st.ki == 'l' || st.ki == 'g' ? 0 : 1);
    e.jump(next());
    e.bind(other);
    if (st.ki != '=') {
        // (The order where the first characters of two strings of one-byte characters differ.)
        firstByte(e, kScratch, kScratch, local(slow));
        e.movqToXmm(xmm(15), kScratch);
        firstByte(e, kScratch2, kScratch2, local(slow));
        e.movqFromXmm(kScratch, xmm(15));
        e.alu32(Enc::Xor, kFlag, kFlag);
        e.alu(Enc::Cmp, kScratch, kScratch2);
        e.jump(E, local(slow));
        e.set(st.ki == 'l' || st.ki == 'e' ? B : A, kFlag);
        e.jump(next());
    } else {
        e.load(kScratch2, at(kScratch2, Lay::kStringLength));
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kStringLength));
        e.jump(NE, local(unequal));
        // (The same length: different first characters, not equal.)
        const int hashes = e.label();
        e.load(kScratch2, slotAt(st.slot2, 8));
        firstByte(e, kScratch, kScratch, local(hashes));
        e.movqToXmm(xmm(15), kScratch);
        firstByte(e, kScratch2, kScratch2, local(hashes));
        e.movqFromXmm(kScratch, xmm(15));
        e.alu(Enc::Cmp, kScratch, kScratch2);
        e.jump(NE, local(unequal));
        e.bind(hashes);
        e.load(kScratch, slotAt(st.slot, 8));
        // (Both hashes known, and different: not equal. A string's hash word is 0 until worked out, its bit 32 set after.)
        e.load(kScratch2, slotAt(st.slot2, 8));
        e.load(kScratch, at(kScratch, Lay::kStringHash));
        e.load(kScratch2, at(kScratch2, Lay::kStringHash));
        e.test(kScratch, kScratch);
        e.jump(E, local(slow));
        e.test(kScratch2, kScratch2);
        e.jump(E, local(slow));
        e.alu(Enc::Cmp, kScratch, kScratch2);
        e.jump(E, local(slow));
        e.bind(unequal);
        e.movImm(kFlag, 0);
        e.jump(next());
    }
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// A string against a constant string (ww_slot2), as cmpstr: the same string, or for == another length or both hashes
// known and different, in the code; the rest the C++ step's.
STEP(cmpstrk) {
    const int slow = e.label(), other = e.label(), unequal = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
    e.jump(NE, local(slow));
    e.movImm(kScratch2, st.slot2);
    e.alu(Enc::Cmp, kScratch, kScratch2);
    e.jump(NE, local(other));
    e.movImm(kFlag, st.ki == 'l' || st.ki == 'g' ? 0 : 1);
    e.jump(next());
    e.bind(other);
    const uint8_t* const k = reinterpret_cast<const uint8_t*>(static_cast<intptr_t>(st.slot2));
    uint64_t kLength;
    std::memcpy(&kLength, k + Lay::kStringLength, 8);
    if (st.ki != '=' && (k[Lay::kStringWidth] != 1 || kLength == 0)) {
        e.jump(local(slow));
    } else if (st.ki != '=') {
        // (The order where the first characters differ, the constant's known now.)
        firstByte(e, kScratch, kScratch, local(slow));
        e.alu32(Enc::Xor, kFlag, kFlag);
        cmpK(e, kScratch, Lay::stringUnits(k + Lay::kStringUnits)[0]);
        e.jump(E, local(slow));
        e.set(st.ki == 'l' || st.ki == 'e' ? B : A, kFlag);
        e.jump(next());
    } else {
        e.load(kScratch2, at(kScratch2, Lay::kStringLength));
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kStringLength));
        e.jump(NE, local(unequal));
        if (k[Lay::kStringWidth] == 1 && kLength > 0) {
            // (The same length: a first character other than the constant's, not equal.)
            const int hashes = e.label();
            firstByte(e, kScratch, kScratch2, local(hashes));
            cmpK(e, kScratch2, Lay::stringUnits(k + Lay::kStringUnits)[0]);
            e.jump(NE, local(unequal));
            e.bind(hashes);
        }
        e.movImm(kScratch2, st.slot2);
        e.load(kScratch, at(kScratch, Lay::kStringHash));
        e.load(kScratch2, at(kScratch2, Lay::kStringHash));
        e.test(kScratch, kScratch);
        e.jump(E, local(slow));
        e.test(kScratch2, kScratch2);
        e.jump(E, local(slow));
        e.alu(Enc::Cmp, kScratch, kScratch2);
        e.jump(E, local(slow));
        e.bind(unequal);
        e.movImm(kFlag, 0);
        e.jump(next());
    }
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// ia = the hashCode() of the string in slot ww_slot (part 11.4): its hash where already worked out (the word's bit 32
// set; the hash its low 32 bits, an int as hashCode gives it); else the C++ step's (the VM's).
STEP(hashstr) {
    const int slow = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
    e.jump(NE, local(slow));
    e.aluMemImm(Enc::Cmp, at(kScratch, Lay::kStringHash), 0);
    e.jump(E, local(slow));
    e.loadSDword(I(st, 0), at(kScratch, Lay::kStringHash));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
STEP(isnull) {
    (void)p;
    e.alu32(Enc::Xor, kFlag, kFlag);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindNull);
    e.set(E, kFlag);
    return true;
}
// A char against a constant one (0.9.50297, strings' read's `t[i] == " "`, Snippy's lexer's `c >= 'a'`): the flag = slot ww_slot holds a
// char that is ww_slot2 (= l e g G) the char ww_ki; anything but a char the C++ step's, which leaves.
STEP(eqchk) {
    const int slow = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindChar);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.alu32(Enc::Xor, kFlag, kFlag);
    cmpK(e, kScratch, st.ki);
    e.set(st.slot2 == 'l' ? L : st.slot2 == 'e' ? LE : st.slot2 == 'g' ? G : st.slot2 == 'G' ? GE : E, kFlag);
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// IDENTICAL of two objects: the flag = the very same object, or both null; a string, a value in its box, anything
// else the VM's (as steps.cpp's sameobj).
STEP(sameobj) {
    (void)p;
    for (const int64_t slot : {static_cast<int64_t>(st.slot), static_cast<int64_t>(st.slot2)}) {
        const int fine = e.label();
        e.cmpByteImm(slotAt(slot), Lay::kKindNull);
        e.jump(E, local(fine));
        e.cmpByteImm(slotAt(slot), Lay::kKindObj);
        e.jump(NE, exit());
        e.load(kScratch, slotAt(slot, 8));
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
        e.jump(E, exit());
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeValue);
        e.jump(E, exit());
        e.bind(fine);
    }
    const int done = e.label(), nulls = e.label();
    e.alu32(Enc::Xor, kFlag, kFlag);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindNull);
    e.jump(E, local(nulls));
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch, slotAt(st.slot, 8));
    e.aluLoad(Enc::Cmp, kScratch, slotAt(st.slot2, 8));
    e.set(E, kFlag);
    e.jump(local(done));
    e.bind(nulls);
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindNull);
    e.set(E, kFlag);
    e.bind(done);
    return true;
}
// `x == y` of an enum's entries, the enum with no == of its own: as steps.cpp's isent.
STEP(isent) {
    (void)p;
    const int done = e.label();
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(st.slot2, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, exit());
    e.movImm64(kScratch2, st.ret);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kInstClass));
    e.jump(NE, exit());
    e.alu32(Enc::Xor, kFlag, kFlag);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindNull);
    e.jump(E, local(done));
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, exit());
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kInstClass));
    e.jump(NE, exit());
    e.aluLoad(Enc::Cmp, kScratch, slotAt(st.slot2, 8));
    e.set(E, kFlag);
    e.bind(done);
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
// The object a whole number was read from checked to be no bytes (the number an int, not a byte):
// out where the slot holds bytes, on where it holds anything else (part 4: a call before, the
// registers laid out and read back about it, in the LZW loop each time round).
STEP(chklist) {
    (void)p;
    const int done = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeBytes);
    e.jump(E, exit());
    e.bind(done);
    return true;
}
STEP(homesi) {
    e.store(contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16), I(st, 0));
    return true;
}
STEP(homeli) {
    e.load(I(st, 0), contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16));
    return true;
}
// Cell ww_slot = cell ww_slot2 (the SSA tier's move from one cell to another): its two words apart (not sixteen bytes read where eight
// were just written: callStep).
STEP(homecopy) {
    for (size_t k = 0; k < 16; k += 8) {
        e.load(kScratch, contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot2) * 16 + k));
        e.store(contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16 + k), kScratch);
    }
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
// A call from native code to native code (emitter plan part 6; regions.cpp's planCall, the SSA tier's
// Call): in a way out's piece, after its stores, where the VM would make the call, nothing kept in a
// register. Where the call can be made as the VM's quick call would (the function the region saw,
// its region's code in its slot, each argument of its parameter's kind, native levels left, room on
// the VM's stack, nothing asked of native code), the function and the arguments put in the callee's
// frame as the VM's call puts them (R_CALL_PUT), the callee's context's words set from the caller's
// (its own captured variables), and the callee's code called with its frame's slots in the frame
// register: no VM frame pushed. The callee's frame is past the caller's context (where the VM's call
// would put it, at slot S, it would be over the caller's context, which the caller reads again after
// the call). Where it returns (its way out marked so, its result on top), the result where the VM's
// RETURN and the call put it (slot S, and A), and on to `jump`, the way in after the call. Where it
// leaves for the VM, its frame kept in the VM's list (S in its way out's top byte, for VM::
// pushLeftFrames to move it to slot S), and this region leaves too (CallInfo::left). Where the call
// cannot be made, on to the way out after, the VM making it. (The callee runs on the caller's stack
// less 16 bytes, so that a call of C++ in it still finds the stack on 16; what walks the stack from
// inside a callee does not find the caller.)
// Right after `cmp byte [rdx - 16], Ref` on the callee's result: a Ref leaves for the VM (its RETURN would not take one
// quickly), but where the call gave the callee this region's own place for its result (CallInfo::passesDest) and the Ref
// is to that place, as the VM's RETURN keeps it (madeAsAsked): taken as any result (0.9.5235: bench/bounce_moved.ww's
// replaceAll lambda calling Ball.moved, which makes its Ball in that place and returned through the VM's frames, rebuilt
// at each call). WW_DEST_REF_LEFT=1: left, as before.
// Right after a WITH_REF_RESULT left out (CallInfo::keptDest, 0.9.50277): any Ref but one to a frame's own place, as the
// VM's RETURN keeps it for a caller that keeps it where it is (keptAsItIs): jade_layout's `sizes()`, its cached Sizes in
// the node. WW_KEPT_REF_LEFT=1: left.
void refTaken(Encoder& e, const EmitPlace& p, const CallInfo& c, Target left) {
    static const bool asBefore = std::getenv("WW_DEST_REF_LEFT") != nullptr;
    static const bool keptLeft = std::getenv("WW_KEPT_REF_LEFT") != nullptr;
    if (c.keptDest != nullptr && !keptLeft) {
        const int plain = e.label();
        e.jump(NE, local(plain));
        e.load(r8, at(rdx, -Lay::kValueSize + 8));
        e.cmpByteImm(at(r8, Lay::kObjType), Lay::kTypePlaces);
        e.jump(E, left);
        e.bind(plain);
        return;
    }
    if ((!c.passesDest && c.destSlot < 0) || asBefore) {
        e.jump(E, left);
        return;
    }
    const int plain = e.label();
    e.jump(NE, local(plain));
    if (c.destSlot >= 0) {
        e.lea(r9, slotAt(c.destSlot));  // (the place in the caller's slot, CallInfo::destSlot)
    } else {
        e.load(r9, contextAt(p, offsetof(RegionContext, dest)));
        e.test(r9, r9);
        e.jump(E, left);
    }
    e.load(r8, at(rdx, -Lay::kValueSize));
    e.aluLoad(Enc::Cmp, r8, at(r9));
    e.jump(NE, left);
    e.load(r8, at(rdx, -Lay::kValueSize + 8));
    e.aluLoad(Enc::Cmp, r8, at(r9, 8));
    e.jump(NE, left);
    e.bind(plain);
}
STEP(ncall) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label(), left = e.label(), missed = e.label(), none = e.label();
    const int next = e.label();  // (the next class's call in a chain: 7.3)
    const int other = c.chained ? next : missed;  // (another function or class: a chained call goes on to the next, 7.3)
    const int64_t to = c.calleeAt;  // the callee's frame, in the caller's slots
    auto ctx = [&](size_t offset) { return contextAt(p, offset); };
    auto callee = [&](size_t offset) { return slotAt(to + c.calleeContext, static_cast<int>(offset)); };
    // The function the region saw; or for a method, the object an instance of the class the region
    // saw, shared or this core's (as the VM's RInvoke takes it): a miss where not. Then the callee's
    // code: where there is none, a miss where it was taken away for good, else the VM's call.
    if (c.valueClass) {
        valueReceiver(e, c, other);  // (a value of the class where it is kept, 2026-12-07)
    } else {
        e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
        e.jump(NE, local(other));
    }
    if (c.valueClass) {
    } else if (c.cls == nullptr && c.byProto) {
        // (A function a captured variable held: any made of its prototype, each time its maker runs, its own
        // captured cells given to the callee below.)
        e.load(r9, slotAt(c.f, 8));
        e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeClosure);
        e.jump(NE, local(other));
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.proto)));
        e.aluLoad(Enc::Cmp, rcx, at(r9, Lay::kClosureProto));
        e.jump(NE, local(other));
    } else if (c.cls == nullptr) {
        // (A static through its class, 0.9.50277: the very class, CallInfo::staticOf; the VM's call where one was ever assigned over.)
        // (An object made and its initializer called, 0.9.50277: the very class, CallInfo::makes.)
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.makes != nullptr ? c.makes : c.staticOf != nullptr ? c.staticOf : c.closure)));
        e.aluLoad(Enc::Cmp, rcx, slotAt(c.f, 8));
        e.jump(NE, local(other));
        if (c.staticOf != nullptr) {
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(&staticFunReplaced)));
            e.cmpByteImm(at(r9), 0);
            e.jump(NE, local(slow));
        }
    } else {
        const int shared = e.label();
        e.load(r9, slotAt(c.f, 8));
        e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeInstance);
        e.jump(NE, local(other));
        e.loadByte(r8, at(r9, Lay::kObjCore));
        e.test(r8, r8);
        e.jump(E, local(shared));
        e.aluLoad(Enc::Cmp, r8, ctx(offsetof(RegionContext, core)));
        e.jump(NE, local(slow));
        e.bind(shared);
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
        e.aluLoad(Enc::Cmp, rcx, at(r9, Lay::kInstClass));
        e.jump(NE, local(other));
    }
    e.movImm64(rax, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.code)));
    e.load(rax, at(rax));
    e.test(rax, rax);
    e.jump(E, local(none));
    // Each argument in a slot of the kind its parameter's check takes (CHECK_LOCAL's quick way); for an int, a byte
    // too, made an int in the callee's frame below, as CHECK_LOCAL's rare way widens it (VM::widenedByte). (2026-12-07:
    // toww's writeChanged, `vm.onWatchedWrite(idx, oldByte, value)` of `val oldByte = ram[idx]`, the VM's call at
    // every byte written, writeChanged dropped as a callee for it. WW_NCALL_BYTES_AS_BEFORE=1: a byte the VM's call.)
    static const bool bytesAsBefore = std::getenv("WW_NCALL_BYTES_AS_BEFORE") != nullptr;
    for (int k = 0; k < c.argc; k++)
        if (c.kinds[k] == Lay::kKindInt && !bytesAsBefore) {
            const int ok = e.label();
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindInt);
            e.jump(E, local(ok));
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindByte);
            e.jump(NE, local(slow));
            e.bind(ok);
        } else if (c.kinds[k] == kKindNumber) {  // (Number, 0.9.50277: an int or a float; a byte the VM's, which widens it)
            const int ok = e.label();
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindInt);
            e.jump(E, local(ok));
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindFloat);
            e.jump(NE, local(slow));
            e.bind(ok);
        } else if (c.kinds[k] != 0) {
            e.cmpByteImm(slotAt(c.x[k]), c.kinds[k]);
            e.jump(NE, local(slow));
        }
    argClasses(e, c, slow);
    // Native levels left, room for the callee's frame and context, nothing asked (the poll).
    e.load(rdx, ctx(offsetof(RegionContext, callsLeft)));
    e.test(rdx, rdx);
    e.jump(LE, local(slow));
    e.lea(r8, slotAt(to + c.calleeEnd));
    e.aluLoad(Enc::Cmp, r8, ctx(offsetof(RegionContext, stackEnd)));
    e.jump(A, local(slow));
    // A callee with places (0.9.50277, CallInfo::placeCount): room for them in the line's arena past the caller's (placesNext, which
    // plcnext found); none, the VM's call, which gives them as ENTER_PLACES does.
    if (c.placeCount > 0) {
        e.load(r9, ctx(offsetof(RegionContext, placesNext)));
        e.test(r9, r9);
        e.jump(E, local(slow));
        e.lea(r9, at(r9, c.placeCount * Lay::kPlaceStride));
        e.aluLoad(Enc::Cmp, r9, ctx(offsetof(RegionContext, placesEnd)));
        e.jump(A, local(slow));
    }
    e.load(r8, ctx(offsetof(RegionContext, attention)));
    e.cmpByteImm(at(r8), 0);
    e.jump(NE, local(slow));
    // The function and the arguments, each copied whole (R_CALL_PUT).
    // (Of a call that makes an object, 0.9.50277: the object mkblank made in the callee's slot 0, as VM::construct puts it there; null
    // there where it made none, the VM's call.)
    if (c.makes != nullptr) {
        e.cmpByteImm(slotAt(to), Lay::kKindObj);
        e.jump(NE, local(slow));
    } else {
        e.loadupd(xmm(14), slotAt(c.f));
        e.storeupd(slotAt(to), xmm(14));
    }
    if (c.staticOf != nullptr) {  // (the function itself in the callee's slot 0, not its class, as the VM's call puts it: 0.9.50277)
        e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
        e.store(slotAt(to, 8), r9);
    }
    for (int k = 1; k <= c.argc; k++) {
        const int xk = c.x[k - 1];
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(xk) * Lay::kValueSize)));
            e.loadupd(xmm(14), at(r9));
        } else {
            e.loadupd(xmm(14), slotAt(xk));
        }
        e.storeupd(slotAt(to + k), xmm(14));
        if (c.kinds[k - 1] == Lay::kKindInt && !bytesAsBefore) e.storeByteImm(slotAt(to + k), Lay::kKindInt);  // (a byte widened)
    }
    // The callee's context: what every frame shares, the caller's; its own captured variables, no
    // places, one level fewer left.
    for (const size_t word : kSharedContextWords) {
        e.load(r9, ctx(word));
        e.store(callee(word), r9);
    }
    if (c.byProto) {  // (the closure's own, CallInfo::byProto)
        e.load(r9, slotAt(c.f, 8));
        e.load(r9, at(r9, Lay::kClosureUpvalues));
    } else {
        e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.upvalues)));
    }
    e.store(callee(offsetof(RegionContext, upvalues)), r9);
    // Counted (how often a callee leaves is weighed against it: VM::pushLeftFrames), in the callee's word by core 0 alone
    // (2026-12-07: every core of a parallel section counting in the one word took it from each other at each call); another
    // core counts in the callee's context's own `tries`, zeroed just below, chosen by a cmov: a branch here cost toww 1.5%.
    // WW_COUNT_ALL_CORES=1: every core in the callee's word, as before.
    static const bool allCores = std::getenv("WW_COUNT_ALL_CORES") != nullptr;
    e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.made)));
    if (!allCores) {
        e.lea(r8, callee(offsetof(RegionContext, tries)));
        e.aluMemImm(Enc::Cmp, ctx(offsetof(RegionContext, core)), 0);
        e.cmov(NE, r9, r8);
    }
    e.incMem(at(r9));
    e.alu32(Enc::Xor, r9, r9);
    e.store(callee(offsetof(RegionContext, tries)), r9);
    // Its places (0.9.50277): its first, place 0, the last of its run (place k k strides down, as VM::placeOf finds them), and where a
    // callee of its own starts past them; none, none (and the caller's placesNext, copied with the shared words, passed on).
    if (c.placeCount > 0) {
        e.load(r8, ctx(offsetof(RegionContext, placesNext)));
        e.lea(r9, at(r8, (c.placeCount - 1) * Lay::kPlaceStride));
        e.store(callee(offsetof(RegionContext, places)), r9);
        e.lea(r9, at(r8, c.placeCount * Lay::kPlaceStride));
        e.store(callee(offsetof(RegionContext, placesNext)), r9);
        e.alu32(Enc::Xor, r9, r9);
    } else {
        e.store(callee(offsetof(RegionContext, places)), r9);
    }
    // Where its result is made: the caller's, right after a WITH_FRAME_DESTINATION left out (CallInfo::passesDest), else none.
    if (c.destSlot >= 0) e.lea(r9, slotAt(c.destSlot));  // (right after a WITH_DESTINATION_AT: the place in that slot, CallInfo::destSlot)
    else if (c.passesDest) e.load(r9, ctx(offsetof(RegionContext, dest)));
    else if (c.keptDest != nullptr) e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.keptDest)));  // (an undefined Value)
    e.store(callee(offsetof(RegionContext, dest)), r9);
    e.dec(rdx);
    e.store(callee(offsetof(RegionContext, callsLeft)), rdx);
    // Called, its frame's slots in the frame register.
    e.lea(kBase, slotAt(to));
    e.aluImm(Enc::Sub, rsp, 8);
    e.callReg(rax);
    e.aluImm(Enc::Add, rsp, 8);
    e.lea(kBase, at(kBase, -static_cast<int32_t>(to * Lay::kValueSize)));
    // Its return: its result (on top of its frame, not a Ref, which the VM's RETURN would not take
    // quickly) where the VM's RETURN puts it (slot S) and the call after it (slot A).
    e.mov(rcx, rax);
    e.shiftImm(Enc::Shr, rcx, kOutReturns);
    e.testImm(rcx, 1);
    e.jump(E, local(left));
    e.mov(rcx, rax);
    e.shiftImm(Enc::Shr, rcx, 32);
    e.aluImm(Enc::And, rcx, 0xFFFF);
    e.shiftImm(Enc::Shl, rcx, 4);
    e.lea(rdx, slotAt(to));
    e.alu(Enc::Add, rdx, rcx);
    e.cmpByteImm(at(rdx, -Lay::kValueSize), Lay::kKindRef);
    refTaken(e, p, c, local(left));
    e.loadupd(xmm(14), at(rdx, -Lay::kValueSize));
    e.storeupd(slotAt(c.s), xmm(14));
    if (c.a != c.s) e.storeupd(slotAt(c.a), xmm(14));
    // (Of a call that made an object, 0.9.50277: the object made no longer being made, as RETURN_INIT leaves it; the one in the callee's
    // slot 0, which its code never writes.)
    if (c.makes != nullptr) {
        e.load(r8, slotAt(to, 8));
        e.storeByteImm(at(r8, Lay::kInstConstructing), 0);
    }
    e.jump(region(st.jump));
    // It left for the VM: its frame kept (S in its way out's top byte), and this region leaves too.
    e.bind(left);
    e.load(rcx, ctx(offsetof(RegionContext, leftCount)));
    e.load(rdx, at(rcx));
    e.imulImm(r8, rdx, static_cast<int32_t>(sizeof(NativeLeft)));
    e.aluLoad(Enc::Add, r8, ctx(offsetof(RegionContext, left)));
    if (c.byProto) e.load(r9, slotAt(c.f, 8));  // (the closure called, CallInfo::byProto)
    else e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, closure))), r9);
    e.lea(r9, slotAt(to));
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, base))), r9);
    e.movImm64(r9, static_cast<int64_t>((static_cast<uint64_t>(c.s) << kOutCallSlot) | (uint64_t{c.dropsResult} << kOutDropResult)));
    e.alu(Enc::Or, r9, rax);
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, out))), r9);
    e.inc(rdx);
    e.store(at(rcx), rdx);
    e.movImm64(rax, static_cast<int64_t>(c.left));
    e.ret();
    // No code for the callee: a miss where it was taken away for good (so that a region that keeps
    // finding it so is dropped, as one whose guess keeps failing), the VM's call where not made yet.
    e.bind(none);
    if (c.droppedNoMiss) {  // (of a call that met more than one class: the VM's call either way, 0.9.50277)
        e.jump(local(slow));
    } else {
        e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.dropped)));
        e.cmpByteImm(at(r9), 0);
        e.jump(E, local(slow));
    }
    // Another function or class than the region saw, or its callee dropped: the VM makes the call, a miss.
    e.bind(missed);
    e.movImm64(rax, static_cast<int64_t>(c.missed));
    e.ret();
    e.bind(slow);
    // (In a chain, where this class's call cannot be made here, the VM's call: past the others' checks, which would miss.)
    if (c.chained && st.exit >= 0) e.jump(exit());
    e.bind(next);
    return true;
}
// A method call met by more than four classes (emitter plan part 7.4), after a call island's stores: ncall's
// call, its callee found by the object's class's number in the call's table (CallInfo::table, a place each:
// CallTableEntry), its code, its arguments' kinds, its frame's room and its context's place read there. An
// object of a class not in the table (or another's place) a miss; no object of a class this core may use,
// the VM's call. (r11: the table's place; r10: the callee's context; the rest as ncall's.)
STEP(ncallv) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label(), left = e.label(), missed = e.label(), none = e.label(), shared = e.label();
    const int64_t to = c.calleeAt;
    auto ctx = [&](size_t offset) { return contextAt(p, offset); };
    auto place = [&](size_t offset) { return at(r11, static_cast<int32_t>(offset)); };
    const int other = e.label();  // (a class with no place of its own: tableClassMisses, fillCallTable)
    const int otherTo = tableClassMisses() ? missed : other;
    // The place of the class of the object in slot f (r8 its number): r11.
    auto placeOf = [&] {
        e.load(r9, slotAt(c.f, 8));
        e.load(r9, at(r9, Lay::kInstClass));
        e.loadWord16(r8, at(r9, Lay::kClassCallId));
        e.mov(r11, r8);
        e.aluImm(Enc::And, r11, static_cast<int32_t>(c.tableMask));
        e.imulImm(r11, r11, static_cast<int32_t>(sizeof(CallTableEntry)));
        e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.table)));
        e.alu(Enc::Add, r11, r9);
    };
    // (WW_COUNT_SLOW_CALLS=1: each way to the VM's call counted, by why, 2026-12-06: slowCallWhy.)
    std::vector<std::pair<int, int>> counted;
    auto why = [&](int k) {
        if (!countSlowCalls()) return slow;
        counted.emplace_back(e.label(), k);
        return counted.back().first;
    };
    e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
    e.jump(NE, local(why(1)));
    e.load(r9, slotAt(c.f, 8));
    e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, local(why(2)));
    e.loadByte(r8, at(r9, Lay::kObjCore));
    e.test(r8, r8);
    e.jump(E, local(shared));
    e.aluLoad(Enc::Cmp, r8, ctx(offsetof(RegionContext, core)));
    e.jump(NE, local(why(3)));
    e.bind(shared);
    placeOf();
    e.test(r8, r8);
    e.jump(E, local(why(4)));
    e.aluLoad(Enc::Cmp, r8, place(offsetof(CallTableEntry, id)));
    e.jump(NE, local(countSlowCalls() ? why(11) : otherTo));  // (another class: tableClassMisses)
    e.load(rax, place(offsetof(CallTableEntry, code)));
    e.load(rax, at(rax));
    e.test(rax, rax);
    e.jump(E, local(none));
    for (int k = 0; k < c.argc; k++) {
        if ((c.flags & (1 << k)) != 0) continue;  // (a constant: its kind the table's place was made for)
        const int any = e.label();
        e.loadByte(r8, place(offsetof(CallTableEntry, kinds) + static_cast<size_t>(k)));
        e.test(r8, r8);
        e.jump(E, local(any));
        e.loadByte(r9, slotAt(c.x[k]));
        e.alu(Enc::Cmp, r9, r8);
        e.jump(NE, local(why(5)));
        e.bind(any);
    }
    argClasses(e, c, why(6));
    e.load(rdx, ctx(offsetof(RegionContext, callsLeft)));
    e.test(rdx, rdx);
    e.jump(LE, local(why(7)));
    e.load(r8, place(offsetof(CallTableEntry, end)));
    e.shiftImm(Enc::Shl, r8, 4);
    e.lea(r9, slotAt(to));
    e.alu(Enc::Add, r8, r9);
    e.aluLoad(Enc::Cmp, r8, ctx(offsetof(RegionContext, stackEnd)));
    e.jump(A, local(why(8)));
    e.load(r8, ctx(offsetof(RegionContext, attention)));
    e.cmpByteImm(at(r8), 0);
    e.jump(NE, local(why(9)));
    e.loadupd(xmm(14), slotAt(c.f));
    e.storeupd(slotAt(to), xmm(14));
    for (int k = 1; k <= c.argc; k++) {
        const int xk = c.x[k - 1];
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(xk) * Lay::kValueSize)));
            e.loadupd(xmm(14), at(r9));
        } else {
            e.loadupd(xmm(14), slotAt(xk));
        }
        e.storeupd(slotAt(to + k), xmm(14));
    }
    e.load(r10, place(offsetof(CallTableEntry, context)));
    e.shiftImm(Enc::Shl, r10, 4);
    e.lea(r9, slotAt(to));
    e.alu(Enc::Add, r10, r9);
    for (const size_t word : kSharedContextWords) {
        e.load(r9, ctx(word));
        e.store(at(r10, static_cast<int32_t>(word)), r9);
    }
    e.load(r9, place(offsetof(CallTableEntry, upvalues)));
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, upvalues))), r9);
    {
        static const bool allCores = std::getenv("WW_COUNT_ALL_CORES") != nullptr;  // (as ncall's: core 0 counts in the callee's word)
        e.load(r9, place(offsetof(CallTableEntry, made)));
        if (!allCores) {
            e.lea(r8, at(r10, static_cast<int32_t>(offsetof(RegionContext, tries))));
            e.aluMemImm(Enc::Cmp, ctx(offsetof(RegionContext, core)), 0);
            e.cmov(NE, r9, r8);
        }
        e.incMem(at(r9));
    }
    e.alu32(Enc::Xor, r9, r9);
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, places))), r9);
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, tries))), r9);
    if (c.destSlot >= 0) e.lea(r9, slotAt(c.destSlot));  // (as ncall's)
    else if (c.passesDest) e.load(r9, ctx(offsetof(RegionContext, dest)));
    else if (c.keptDest != nullptr) e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.keptDest)));
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, dest))), r9);
    e.dec(rdx);
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, callsLeft))), rdx);
    e.lea(kBase, slotAt(to));
    e.aluImm(Enc::Sub, rsp, 8);
    e.callReg(rax);
    e.aluImm(Enc::Add, rsp, 8);
    e.lea(kBase, at(kBase, -static_cast<int32_t>(to * Lay::kValueSize)));
    // Its return, as ncall's.
    e.mov(rcx, rax);
    e.shiftImm(Enc::Shr, rcx, kOutReturns);
    e.testImm(rcx, 1);
    e.jump(E, local(left));
    e.mov(rcx, rax);
    e.shiftImm(Enc::Shr, rcx, 32);
    e.aluImm(Enc::And, rcx, 0xFFFF);
    e.shiftImm(Enc::Shl, rcx, 4);
    e.lea(rdx, slotAt(to));
    e.alu(Enc::Add, rdx, rcx);
    e.cmpByteImm(at(rdx, -Lay::kValueSize), Lay::kKindRef);
    refTaken(e, p, c, local(left));
    e.loadupd(xmm(14), at(rdx, -Lay::kValueSize));
    e.storeupd(slotAt(c.s), xmm(14));
    if (c.a != c.s) e.storeupd(slotAt(c.a), xmm(14));
    e.jump(region(st.jump));
    // It left, as ncall's, its function the table's place's (found again: the callee may change every register).
    e.bind(left);
    placeOf();
    e.load(rcx, ctx(offsetof(RegionContext, leftCount)));
    e.load(rdx, at(rcx));
    e.imulImm(r8, rdx, static_cast<int32_t>(sizeof(NativeLeft)));
    e.aluLoad(Enc::Add, r8, ctx(offsetof(RegionContext, left)));
    e.load(r9, place(offsetof(CallTableEntry, closure)));
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, closure))), r9);
    e.lea(r9, slotAt(to));
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, base))), r9);
    e.movImm64(r9, static_cast<int64_t>((static_cast<uint64_t>(c.s) << kOutCallSlot) | (uint64_t{c.dropsResult} << kOutDropResult)));
    e.alu(Enc::Or, r9, rax);
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, out))), r9);
    e.inc(rdx);
    e.store(at(rcx), rdx);
    e.movImm64(rax, static_cast<int64_t>(c.left));
    e.ret();
    // No code for it: the VM's call, where not made yet or taken away for good (one class's callee dropped is no
    // miss of the call's region, which goes on making the others' calls: tableDroppedMisses).
    e.bind(none);
    e.load(r9, place(offsetof(CallTableEntry, dropped)));
    e.cmpByteImm(at(r9), 0);
    e.jump(E, local(why(10)));
    if (countSlowCalls()) {  // (12: dropped)
        e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(&slowCallWhy[12])));
        e.incMem(at(r9));
    }
    if (!tableDroppedMisses()) e.jump(local(slow));
    e.bind(missed);
    e.movImm64(rax, static_cast<int64_t>(c.missed));
    e.ret();
    for (const auto& [label, k] : counted) {
        e.bind(label);
        e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(&slowCallWhy[k])));
        e.incMem(at(r9));
        e.jump(local(k == 11 ? otherTo : slow));
    }
    // A class with no place of its own (r8 its number): the call and the class said in the VM's two words
    // (RegionShared::tableMissed), which gives it a place as native code next comes back to it; the VM's call meanwhile.
    e.bind(other);
    if (!tableFixed()) {
        e.load(r9, ctx(offsetof(RegionContext, shared)));
        e.load(r9, at(r9, static_cast<int32_t>(offsetof(RegionShared, tableMissed))));
        e.store(at(r9, 8), r8);
        e.movImm64(r8, static_cast<int64_t>(reinterpret_cast<intptr_t>(&c)));
        e.store(at(r9), r8);
    }
    e.bind(slow);
    return true;
}
// A callee's body put in place at the call (emitter plan part 7), after a call island's stores, as
// ncall is: the same checks of the function or the object's class (a miss where another came), the
// callee taken out for good (a miss: its body's guesses keep failing), each argument's kind, a VM
// frame's room for it should it leave (native levels left, the VM's stack); the function and the
// arguments put in the callee's frame past the caller's context, where the body reads them; then on
// into the body's way in. Where it cannot, on to what follows: the way out by which the VM calls.
STEP(inl) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label(), missed = e.label();
    const int next = e.label();  // (the next class's call in a chain: 7.3)
    const int other = c.chained ? next : missed;  // (another function or class: a chained call goes on to the next, 7.3)
    const int64_t to = c.calleeAt;
    auto ctx = [&](size_t offset) { return contextAt(p, offset); };
    if (c.valueClass) {
        valueReceiver(e, c, other);  // (a value of the class where it is kept, 2026-12-07)
    } else {
        e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
        e.jump(NE, local(other));
    }
    if (c.valueClass) {
    } else if (c.cls == nullptr && c.byProto) {
        // (A body that captures nothing, of any function of its prototype: CallInfo::byProto.)
        e.load(r9, slotAt(c.f, 8));
        e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeClosure);
        e.jump(NE, local(other));
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.proto)));
        e.aluLoad(Enc::Cmp, rcx, at(r9, Lay::kClosureProto));
        e.jump(NE, local(other));
    } else if (c.cls == nullptr) {
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
        e.aluLoad(Enc::Cmp, rcx, slotAt(c.f, 8));
        e.jump(NE, local(other));
    } else {
        const int shared = e.label();
        e.load(r9, slotAt(c.f, 8));
        e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeInstance);
        e.jump(NE, local(other));
        e.loadByte(r8, at(r9, Lay::kObjCore));
        e.test(r8, r8);
        e.jump(E, local(shared));
        e.aluLoad(Enc::Cmp, r8, ctx(offsetof(RegionContext, core)));
        e.jump(NE, local(slow));
        e.bind(shared);
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
        e.aluLoad(Enc::Cmp, rcx, at(r9, Lay::kInstClass));
        e.jump(NE, local(other));
    }
    e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.dropped)));
    e.cmpByteImm(at(r9), 0);
    e.jump(NE, local(missed));
    for (int k = 0; k < c.argc; k++)
        if (c.kinds[k] == kKindNumber) {  // (Number, 0.9.50277: as ncall's)
            const int ok = e.label();
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindInt);
            e.jump(E, local(ok));
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindFloat);
            e.jump(NE, local(slow));
            e.bind(ok);
        } else if (c.kinds[k] != 0) {
            e.cmpByteImm(slotAt(c.x[k]), c.kinds[k]);
            e.jump(NE, local(slow));
        }
    argClasses(e, c, slow);
    e.load(rdx, ctx(offsetof(RegionContext, callsLeft)));
    e.test(rdx, rdx);
    e.jump(LE, local(slow));
    e.lea(r8, slotAt(to + c.calleeEnd));
    e.aluLoad(Enc::Cmp, r8, ctx(offsetof(RegionContext, stackEnd)));
    e.jump(A, local(slow));
    // (Where the body reads its receiver and arguments where the caller has them, only its constants.)
    if (!c.paramsInPlace) {
        e.loadupd(xmm(14), slotAt(c.f));
        e.storeupd(slotAt(to), xmm(14));
    }
    for (int k = 1; k <= c.argc; k++) {
        const int xk = c.x[k - 1];
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(xk) * Lay::kValueSize)));
            e.loadupd(xmm(14), at(r9));
        } else if (!c.paramsInPlace) {
            e.loadupd(xmm(14), slotAt(xk));
        } else {
            continue;
        }
        e.storeupd(slotAt(to + k), xmm(14));
    }
    e.jump(region(st.jump));
    e.bind(missed);
    e.movImm64(rax, static_cast<int64_t>(c.missed));
    e.ret();
    e.bind(slow);
    // (In a chain, where this class's call cannot be made here, the VM's call: past the others' checks, which would miss.)
    if (c.chained && st.exit >= 0) e.jump(exit());
    e.bind(next);
    return true;
}
// A way out of a body put in place (emitter plan part 7), after its stores: the callee's frame kept in
// the VM's list as part 6's callee's that leaves is (its function, its frame, where it goes on: st.slot2,
// marked as a body's, with the call's S), for VM::pushLeftFrames; the caller's Ret follows.
STEP(nleft) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    auto ctx = [&](size_t offset) { return contextAt(p, offset); };
    // (A body that read its receiver and arguments where the caller has them: put in its frame now; and its
    // constant arguments, which a body put in place as the caller's code itself had in registers alone.)
    if (c.paramsInPlace) {
        e.loadupd(xmm(14), slotAt(c.f));
        e.storeupd(slotAt(c.calleeAt), xmm(14));
        for (int k = 1; k <= c.argc; k++)
            if ((c.flags & (1 << (k - 1))) == 0) {
                e.loadupd(xmm(14), slotAt(c.x[k - 1]));
                e.storeupd(slotAt(c.calleeAt + k), xmm(14));
            }
    }
    for (int k = 1; k <= c.argc; k++)
        if ((c.flags & (1 << (k - 1))) != 0) {
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(static_cast<const uint8_t*>(c.constants) + static_cast<size_t>(c.x[k - 1]) * Lay::kValueSize)));
            e.loadupd(xmm(14), at(r9));
            e.storeupd(slotAt(c.calleeAt + k), xmm(14));
        }
    e.load(rcx, ctx(offsetof(RegionContext, leftCount)));
    e.load(rdx, at(rcx));
    e.imulImm(r8, rdx, static_cast<int32_t>(sizeof(NativeLeft)));
    e.aluLoad(Enc::Add, r8, ctx(offsetof(RegionContext, left)));
    if (c.byProto) e.load(r9, slotAt(c.f, 8));  // (the function called, CallInfo::byProto)
    else e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, closure))), r9);
    e.lea(r9, slotAt(c.calleeAt));
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, base))), r9);
    const uint64_t out = static_cast<uint64_t>(st.slot2) | (uint64_t{1} << kOutInlined) | (static_cast<uint64_t>(c.s) << kOutCallSlot) |
                         (uint64_t{c.dropsResult} << kOutDropResult);
    e.movImm64(r9, static_cast<int64_t>(out));
    e.store(at(r8, static_cast<int32_t>(offsetof(NativeLeft, out))), r9);
    e.inc(rdx);
    e.store(at(rcx), rdx);
    return true;
}
// Bodies put in place as the caller's code itself (emitter plan part 7.2), where its values go on in
// their registers: steps among the region's, using its scratch registers alone.
// Room for the VM's frame of a callee should a body leave: native levels left, and the VM's stack past
// the bodies' frames (their end, st.slot); where not, the way out by which the VM makes the call.
STEP(inroom) {
    e.aluMemImm(Enc::Cmp, contextAt(p, offsetof(RegionContext, callsLeft)), 0);
    e.jump(LE, exit());
    e.lea(kScratch, slotAt(st.slot));
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, stackEnd)));
    e.jump(A, exit());
    return true;
}
// On to st.jump where the call's function is not the one its region saw, or its object not of the
// class (shared or this core's): the next class's check, or a miss.
// On to st.jump where the method call's receiver is no object of a class this core may use (no object, no
// instance, or another core's): each class's check after it then only compares its class (jnseen, st.slot2 1).
STEP(jninst) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int shared = e.label();
    e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
    e.jump(NE, region(st.jump));
    e.load(kScratch, slotAt(c.f, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, region(st.jump));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.test(kScratch2, kScratch2);
    e.jump(E, local(shared));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, region(st.jump));
    e.bind(shared);
    return true;
}
// On to st.jump where a method of a value type's receiver is not a value of its class where it is kept (0.9.50277: its body put
// in place, map_moved's `it.moved(..)`), as valueReceiver checks it for the call, with the two scratch registers alone.
STEP(jnval) {
    (void)p;
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int ok = e.label(), notRef = e.label(), notList = e.label();
    const int64_t cls = static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls));
    e.load32(kScratch2, slotAt(c.f));
    e.aluImm(Enc::Cmp, kScratch2, Lay::kKindRef);
    e.jump(NE, local(notRef));
    e.load(kScratch, slotAt(c.f, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(notList));
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, region(st.jump));
    e.cmpByteImm(at(kScratch, Lay::kPackStore), Lay::kStoreItems);
    e.jump(NE, region(st.jump));
    e.movImm64(kScratch2, cls);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPackItemClass));
    e.jump(NE, region(st.jump));
    e.jump(local(ok));
    e.bind(notList);
    e.load(kScratch2, slotAt(c.f));  // (a frame's place: the whole Ref, its offset 0)
    e.aluImm(Enc::Cmp, kScratch2, Lay::kKindRef);
    e.jump(NE, region(st.jump));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
    e.jump(NE, region(st.jump));
    e.movImm64(kScratch2, cls);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPlaceClass));
    e.jump(NE, region(st.jump));
    e.jump(local(ok));
    e.bind(notRef);
    if (c.smallId != 0) {
        const int notSmall = e.label();
        e.cmpByteImm(slotAt(c.f), Lay::kKindSmall);
        e.jump(NE, local(notSmall));
        e.load(kScratch, slotAt(c.f));
        e.shiftImm(Enc::Shr, kScratch, 32);
        e.aluImm(Enc::Cmp, kScratch, static_cast<int32_t>(c.smallId));
        e.jump(NE, region(st.jump));
        e.jump(local(ok));
        e.bind(notSmall);
    }
    e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
    e.jump(NE, region(st.jump));
    e.load(kScratch, slotAt(c.f, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeValue);
    e.jump(NE, region(st.jump));
    e.movImm64(kScratch2, cls);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPlaceClass));
    e.jump(NE, region(st.jump));
    e.bind(ok);
    return true;
}
STEP(jnseen) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    if (st.slot2 == 1 && c.cls != nullptr) {  // (after jninst: its class alone)
        e.load(kScratch, slotAt(c.f, 8));
        e.movImm64(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kInstClass));
        e.jump(NE, region(st.jump));
        return true;
    }
    e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
    e.jump(NE, region(st.jump));
    e.load(kScratch, slotAt(c.f, 8));
    // (A body that captures nothing, of any function of its prototype, as inl checks it (CallInfo::byProto), unless
    // WW_SEEN_CLOSURE_ONLY=1, 2026-12-08: a parallel stream's `map { ... }` made afresh each frame, the lambda's body put
    // in place in __parallelMap's loop, missed at every item after the first frame, the VM's call each time.)
    static const bool closureOnly = std::getenv("WW_SEEN_CLOSURE_ONLY") != nullptr;
    if (c.cls == nullptr && c.byProto && !closureOnly) {
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeClosure);
        e.jump(NE, region(st.jump));
        e.movImm64(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.proto)));
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kClosureProto));
        e.jump(NE, region(st.jump));
        return true;
    }
    if (c.cls == nullptr) {
        e.movImm64(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
        e.alu(Enc::Cmp, kScratch2, kScratch);
        e.jump(NE, region(st.jump));
        return true;
    }
    const int shared = e.label();
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, region(st.jump));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.test(kScratch2, kScratch2);
    e.jump(E, local(shared));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, region(st.jump));
    e.bind(shared);
    e.movImm64(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.cls)));
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kInstClass));
    e.jump(NE, region(st.jump));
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
    const int ask = e.label();
    attention(e, p);
    e.movRef(kScratch, Ref{RefKind::RegionRounds, static_cast<uint64_t>(st.ki)});
    e.incMem(at(kScratch));
    e.aluMemImm(Enc::Cmp, at(kScratch), static_cast<int32_t>(Lay::kCountedRounds));
    e.jump(B, region(st.jump));
    e.aluMemImm(Enc::Cmp, at(kScratch, 8), 0);
    e.jump(E, local(ask));
    e.aluMemImm(Enc::Cmp, at(kScratch, 8), 3);  // (made again: every core still here leaves, as steps.cpp's)
    e.jump(E, exit());
    e.jump(region(st.jump));
    e.bind(ask);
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

// ---- Floats (part 3; whole registers since part 4) ----

// Float register n: the whole XMM register n (f0 to f11 in xmm0 to xmm11; xmm12 to xmm15 a step's
// own). A step that writes one writes it whole, so nothing waits on what it held before.
Xmm fx(int n) { return xmm(n); }
int Fn(const Step& st, int k) { return st.regs[k]; }
Xmm F(const Step& st, int k) { return fx(st.regs[k]); }
// `v` copied to float register n, where it is not there already.
void writeF(Encoder& e, int n, Xmm v) {
    if (v.n != n) e.movapd(fx(n), v);
}
// Float register n from memory (8 bytes: movsd, the rest of the register cleared), and to memory.
void loadF(Encoder& e, int n, const Mem& m) { e.loadsd(fx(n), m); }
void storeF(Encoder& e, const Mem& m, int n) { e.storesd(m, fx(n)); }
// A float's slot written whole: its kind and its bits, in one store.
void storeFloatSlot(Encoder& e, const Mem& m, int n) {
    uint8_t k[16] = {};
    k[0] = Lay::kKindFloat;
    e.loadapdK(xmm(14), k);
    e.unpcklpd(xmm(14), fx(n));
    e.storeupd(m, xmm(14));
}

bool commutes(Enc::Sse op) { return op == Enc::AddF || op == Enc::MulF; }

// a = b op c: in a's own register, b moved there first where it is not, or (c being there) worked
// out in xmm15 and moved.
bool floatOp(Encoder& e, Enc::Sse op, int a, int b, int c) {
    const Xmm ra = fx(a), vb = fx(b), vc = fx(c);
    if (b == a) {
        e.sd(op, ra, vc);
    } else if (c == a && commutes(op)) {  // b op c = c op b
        e.sd(op, ra, vb);
    } else if (c != a) {
        e.movapd(ra, vb);
        e.sd(op, ra, vc);
    } else {
        e.movapd(xmm(15), vb);
        e.sd(op, xmm(15), vc);
        e.movapd(ra, xmm(15));
    }
    return true;
}
template <Enc::Sse op>
bool floatBin(Encoder& e, const Step& st) { return floatOp(e, op, Fn(st, 0), Fn(st, 1), Fn(st, 2)); }
// a = b op K.
template <Enc::Sse op>
bool floatBinK(Encoder& e, const Step& st) {
    writeF(e, Fn(st, 0), F(st, 1));
    e.sdK(op, F(st, 0), st.kf);
    return true;
}
// a = K op b: in a's register where b is not there, else in xmm15 and moved.
template <Enc::Sse op>
bool floatBinKr(Encoder& e, const Step& st) {
    const int a = Fn(st, 0);
    const Xmm vb = F(st, 1);
    if (Fn(st, 1) != a) {
        e.loadsdK(fx(a), st.kf);
        e.sd(op, fx(a), vb);
        return true;
    }
    e.loadsdK(xmm(15), st.kf);
    e.sd(op, xmm(15), vb);
    writeF(e, a, xmm(15));
    return true;
}
STEP(addf) { (void)p; return floatBin<Enc::AddF>(e, st); }
STEP(subf) { (void)p; return floatBin<Enc::SubF>(e, st); }
STEP(mulf) { (void)p; return floatBin<Enc::MulF>(e, st); }
STEP(divf) { (void)p; return floatBin<Enc::DivF>(e, st); }
STEP(addfk) { (void)p; return floatBinK<Enc::AddF>(e, st); }
STEP(subfk) { (void)p; return floatBinK<Enc::SubF>(e, st); }
STEP(mulfk) { (void)p; return floatBinK<Enc::MulF>(e, st); }
STEP(divfk) { (void)p; return floatBinK<Enc::DivF>(e, st); }
STEP(addfkr) { (void)p; return floatBinKr<Enc::AddF>(e, st); }
STEP(subfkr) { (void)p; return floatBinKr<Enc::SubF>(e, st); }
STEP(mulfkr) { (void)p; return floatBinKr<Enc::MulF>(e, st); }
STEP(divfkr) { (void)p; return floatBinKr<Enc::DivF>(e, st); }

STEP(movf) {
    (void)p;
    writeF(e, Fn(st, 0), F(st, 1));
    return true;
}
constexpr uint8_t kSignBit[16] = {0, 0, 0, 0, 0, 0, 0, 0x80, 0, 0, 0, 0, 0, 0, 0, 0x80};
constexpr uint8_t kAllButSign[16] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F};
// a = b with its sign bit changed (cleared), in a's register.
bool signOp(Encoder& e, const Step& st, bool abs) {
    writeF(e, Fn(st, 0), F(st, 1));
    if (abs) e.andpdK(F(st, 0), kAllButSign);
    else e.xorpdK(F(st, 0), kSignBit);
    return true;
}
STEP(negf) { (void)p; return signOp(e, st, false); }
STEP(absf) { (void)p; return signOp(e, st, true); }
STEP(sqrtf) {
    (void)p;
    writeF(e, Fn(st, 0), F(st, 1));
    e.sd(Enc::Sqrt, F(st, 0), F(st, 0));
    return true;
}
// fa = fb where fb is less (more) than fa, else fa: minsd's (maxsd's) answer with fb first, which
// gives its second where they are equal or either is NaN.
template <Enc::Sse op>
bool floatPick(Encoder& e, const Step& st) {
    e.movapd(xmm(15), F(st, 1));
    e.sd(op, xmm(15), F(st, 0));
    writeF(e, Fn(st, 0), xmm(15));
    return true;
}
STEP(minf) { (void)p; return floatPick<Enc::MinF>(e, st); }
STEP(maxf) { (void)p; return floatPick<Enc::MaxF>(e, st); }
STEP(setfk) {
    (void)p;
    e.loadsdK(F(st, 0), st.kf);
    return true;
}
// fa = ib (cvtsi2sd into a register cleared first: it keeps the rest of the register, and would
// wait on it).
STEP(cvtif) {
    (void)p;
    const Xmm x = F(st, 0);
    e.xorpd(x, x);
    e.cvtsi2sd(x, I(st, 1));
    return true;
}
// ia = fb made an int as the VM's toInt, floor, ceil and round: fb inside the range a float may
// have (FITS_INT: more than -9.2e18 and less than 9.2e18, not NaN), else the VM's.
Xmm fitsInt(Encoder& e, int b) {
    // (One comparison: |fb| less than 9.2e18, which NaN is not.)
    const Xmm vb = fx(b);
    e.loadapdK(xmm(14), kAllButSign);
    e.andpd(xmm(14), vb);
    e.loadsdK(xmm(13), 9.2e18);
    e.ucomisd(xmm(13), xmm(14));
    e.jump(BE, exit());
    return vb;
}
// toInt() alone: converted first, and the VM's where that gives what cvttsd2si gives for NaN and
// for whatever is out of range, -2^63 (the only int from which taking 1 overflows); the VM
// converts the rest as this does (floatToInt), so the step takes all below 2^63, not FITS_INT.
STEP(cvtfi) {
    (void)p;
    e.cvttsd2si(I(st, 0), F(st, 1));  // (into its register before leaving: writesBeforeLeaving)
    e.aluImm(Enc::Cmp, I(st, 0), 1);
    e.jump(O, exit());
    return true;
}
// With SSE4.1, fb rounded down (up) by roundsd, then converted, which is exact; else the whole
// part t, then t less 1 where t is more than fb (floor), more 1 where less (ceil).
bool floatToInt(Encoder& e, const Step& st, bool floor) {
    const Xmm vb = fitsInt(e, Fn(st, 1));
    const Reg a = I(st, 0);
    if (processor().sse41) {
        e.roundsd(xmm(14), vb, floor ? 0x9 : 0xA);  // (down or up, the inexact exception kept quiet)
        e.cvttsd2si(a, xmm(14));
        return true;
    }
    e.cvttsd2si(a, vb);
    e.xorpd(xmm(14), xmm(14));
    e.cvtsi2sd(xmm(14), a);
    if (floor) e.ucomisd(xmm(14), vb);
    else e.ucomisd(vb, xmm(14));
    e.set(A, kScratch);
    e.movzxByte(kScratch, kScratch);
    e.alu(floor ? Enc::Sub : Enc::Add, a, kScratch);
    return true;
}
STEP(floori) { (void)p; return floatToInt(e, st, true); }
STEP(ceili) { (void)p; return floatToInt(e, st, false); }
// The nearest, half away from 0: t, then the part left (fb - t) at least 0.5 adds 1, at most
// -0.5 takes 1.
STEP(roundi) {
    (void)p;
    const Xmm vb = fitsInt(e, Fn(st, 1));
    const Reg a = I(st, 0);
    e.cvttsd2si(a, vb);
    e.xorpd(xmm(14), xmm(14));
    e.cvtsi2sd(xmm(14), a);
    e.movapd(xmm(13), vb);
    e.sd(Enc::SubF, xmm(13), xmm(14));
    e.ucomisdK(xmm(13), 0.5);
    e.set(AE, kScratch);
    e.movzxByte(kScratch, kScratch);
    e.alu(Enc::Add, a, kScratch);
    e.loadsdK(xmm(12), -0.5);
    e.ucomisd(xmm(12), xmm(13));
    e.set(AE, kScratch);
    e.movzxByte(kScratch, kScratch);
    e.alu(Enc::Sub, a, kScratch);
    return true;
}

// The comparisons, by ucomisd: x > y "above" (no NaN), x >= y "above or equal" (no NaN); x < y as
// y > x. `ab` true: compared as (a, b); false: as (b, a).
enum class FCmp : uint8_t { Lt, Le, Gt, Ge, Eq };
// ucomisd made so that the comparison holds where the condition returned does (Eq: E and NP).
Cond compareFloats(Encoder& e, FCmp c, Xmm va, Xmm vb) {
    switch (c) {
        case FCmp::Lt: e.ucomisd(vb, va); return A;
        case FCmp::Le: e.ucomisd(vb, va); return AE;
        case FCmp::Gt: e.ucomisd(va, vb); return A;
        case FCmp::Ge: e.ucomisd(va, vb); return AE;
        case FCmp::Eq: e.ucomisd(va, vb); return E;
    }
    return E;
}
Cond compareFloatK(Encoder& e, FCmp c, Xmm va, double k) {
    if (c == FCmp::Lt || c == FCmp::Le) {
        e.loadsdK(xmm(13), k);
        return compareFloats(e, c, va, xmm(13));
    }
    e.ucomisdK(va, k);
    return c == FCmp::Gt ? A : c == FCmp::Ge ? AE : E;
}
// i9 = the comparison.
void floatFlag(Encoder& e, FCmp c, const std::function<Cond()>& compare) {
    if (c != FCmp::Eq) {
        e.alu32(Enc::Xor, kFlag, kFlag);
        e.set(compare(), kFlag);
        return;
    }
    compare();
    e.set(E, kScratch);
    e.set(NP, kScratch2);
    e.alu32(Enc::And, kScratch, kScratch2);
    e.movzxByte(kFlag, kScratch);
}
template <FCmp c>
bool flagFF(Encoder& e, const Step& st) {
    const Xmm va = F(st, 0), vb = F(st, 1);
    floatFlag(e, c, [&] { return compareFloats(e, c, va, vb); });
    return true;
}
template <FCmp c>
bool flagFK(Encoder& e, const Step& st) {
    const Xmm va = F(st, 0);
    floatFlag(e, c, [&] { return compareFloatK(e, c, va, st.kf); });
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
// To the target where the comparison holds (`holds`), or where it does not.
void jumpOnFloats(Encoder& e, FCmp c, Cond cond, bool holds, int label) {
    if (c != FCmp::Eq) {
        e.jump(holds ? cond : opposite(cond), region(label));
        return;
    }
    if (holds) {
        const int no = e.label();
        e.jump(P, local(no));
        e.jump(E, region(label));
        e.bind(no);
    } else {
        e.jump(P, region(label));
        e.jump(NE, region(label));
    }
}
template <FCmp c>
bool jumpNotFF(Encoder& e, const Step& st) {
    const Xmm va = F(st, 0), vb = F(st, 1);
    jumpOnFloats(e, c, compareFloats(e, c, va, vb), false, st.jump);
    return true;
}
template <FCmp c, bool holds>
bool jumpFK(Encoder& e, const Step& st) {
    const Xmm va = F(st, 0);
    jumpOnFloats(e, c, compareFloatK(e, c, va, st.kf), holds, st.jump);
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

// Slots, homes and a loop template's words.
STEP(loadf) { (void)p; loadF(e, Fn(st, 0), slotAt(st.slot, 8)); return true; }
STEP(storef) { (void)p; storeFloatSlot(e, slotAt(st.slot), Fn(st, 0)); return true; }
STEP(homesf) {
    e.storeupd(contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16), F(st, 0));  // (whole: it may be a Float4's four)
    return true;
}
STEP(homelf) {
    e.loadupd(F(st, 0), contextAt(p, offsetof(RegionContext, homes) + static_cast<size_t>(st.slot) * 16));
    return true;
}
STEP(ctxsf) {
    storeF(e, contextAt(p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8), Fn(st, 0));
    return true;
}
STEP(ctxlf) {
    loadF(e, Fn(st, 0), contextAt(p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8));
    return true;
}
STEP(ctxsi) {
    e.store(contextAt(p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8), I(st, 0));
    return true;
}
STEP(ctxli) {
    e.load(I(st, 0), contextAt(p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8));
    return true;
}
// fa = the number slot holds: a float's bits, or an int made a float; anything else the VM's.
STEP(numf) {
    (void)p;
    const int isInt = e.label(), done = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindFloat);
    e.jump(NE, local(isInt));
    loadF(e, Fn(st, 0), slotAt(st.slot, 8));
    e.jump(local(done));
    e.bind(isInt);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindInt);
    e.jump(NE, exit());
    e.xorpd(xmm(15), xmm(15));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cvtsi2sd(xmm(15), kScratch);
    writeF(e, Fn(st, 0), xmm(15));
    e.bind(done);
    return true;
}

// ---- Lists looked at once (part 3: the hidx and hset steps) ----

// The context's words for the list a step goes through (lists + 4 * ww_slot): its items' address
// (0), how many may be read (1) and changed (2), and what they are (3).
Mem heldWord(const EmitPlace& p, const Step& st, int w) {
    if (st.slot < 0 || st.slot >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.slot * 4 + w) * 8);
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
// Leaving for the VM where the index is not under `count` (unsigned: a negative one never is).
void indexUnder(Encoder& e, const Mem& count, const Index& ix) {
    if (ix.proven) return;
    if (!ix.isK) {
        e.aluLoad(Enc::Cmp, ix.r, count);
        e.jump(AE, exit());
    } else if (ix.k < 0) {
        e.jump(exit());
    } else if (ix.k <= INT32_MAX) {
        e.aluMemImm(Enc::Cmp, count, static_cast<int32_t>(ix.k));
        e.jump(BE, exit());
    } else {
        e.movImm(kScratch, ix.k);
        e.aluLoad(Enc::Cmp, kScratch, count);
        e.jump(AE, exit());
    }
}
// The same against a count in a register.
void indexUnderReg(Encoder& e, Reg count, const Index& ix) {
    if (ix.proven) return;
    if (!ix.isK) {
        e.alu(Enc::Cmp, ix.r, count);
        e.jump(AE, exit());
    } else if (ix.k < 0) {
        e.jump(exit());
    } else if (ix.k <= INT32_MAX) {
        e.aluImm(Enc::Cmp, count, static_cast<int32_t>(ix.k));
        e.jump(BE, exit());
    } else {
        e.movImm(kScratch2, ix.k);
        e.alu(Enc::Cmp, kScratch2, count);
        e.jump(AE, exit());
    }
}
// Item `ix` of `width` bytes from the items' address in `from`.
Mem itemAt(Encoder& e, Reg from, const Index& ix, int width) {
    if (!ix.isK) return at(from, ix.r, static_cast<uint8_t>(width));
    if (ix.k >= 0 && ix.k <= INT32_MAX / 8) return at(from, static_cast<int32_t>(ix.k * width));
    e.movImm(kScratch2, ix.k);
    return at(from, kScratch2, static_cast<uint8_t>(width));
}

// The context's words read where they are (part 4: no lea of their place first, an instruction
// more on each read for shorter displacements).
bool heldFloat(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix, bool set) {
    indexUnder(e, heldWord(p, st, set ? 2 : 1), ix);
    e.load(kScratch, heldWord(p, st, 0));
    const Mem m = itemAt(e, kScratch, ix, 8);
    if (set) storeF(e, m, Fn(st, 0));
    else loadF(e, Fn(st, 0), m);
    return true;
}
STEP(hidxf) { return heldFloat(e, st, p, checked(st, byReg(I(st, 1))), false); }
STEP(hidxfk) { return heldFloat(e, st, p, byK(st.ki), false); }
STEP(hsetf) { return heldFloat(e, st, p, checked(st, byReg(I(st, 1))), true); }
// ia = the item: a byte where word 3 is 3 (bytes), an int otherwise.
bool heldWhole(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    const int bytes = e.label(), done = e.label();
    indexUnder(e, heldWord(p, st, 1), ix);
    e.load(kScratch, heldWord(p, st, 0));
    e.aluMemImm(Enc::Cmp, heldWord(p, st, 3), 3);
    e.jump(E, local(bytes));
    e.load(I(st, 0), itemAt(e, kScratch, ix, 8));
    e.jump(local(done));
    e.bind(bytes);
    e.loadByte(I(st, 0), itemAt(e, kScratch, ix, 1));
    e.bind(done);
    return true;
}
STEP(hidxw) { return heldWhole(e, st, p, checked(st, byReg(I(st, 1)))); }
STEP(hidxwk) { return heldWhole(e, st, p, byK(st.ki)); }
// Items at a register plus a constant (0.9.50382): the addition in the item's address. Checked by the sum in a
// scratch register, unless proven (a row's, checked by its hchkat steps).
void checkAt(Encoder& e, const Step& st, const EmitPlace& p, Reg r, int word) {
    if (st.ki == 0) {
        e.aluLoad(Enc::Cmp, r, heldWord(p, st, word));
    } else {
        e.lea(kScratch, at(r, static_cast<int32_t>(st.ki)));
        e.aluLoad(Enc::Cmp, kScratch, heldWord(p, st, word));
    }
    e.jump(AE, exit());
}
// r10 = how many items the List<float32> looked at once as ww_slot has; leaving where it is none, or may not be changed where `change`.
void heldFloat32s(Encoder& e, const Step& st, const EmitPlace& p, bool change) {
    e.load(kScratch, heldWord(p, st, 3));
    e.mov(kScratch2, kScratch);
    e.aluImm(Enc::And, kScratch2, change ? 0xFF : 0x7F);
    e.aluImm(Enc::Cmp, kScratch2, Lay::kHeldNarrow + Lay::kNarrowFloat32 + (change ? 0x80 : 0));
    e.jump(NE, exit());
    e.shiftImm(Enc::Shr, kScratch, 8);
}
Mem itemPast(const Step& st, Reg from, Reg r, int width) {
    if (st.ki < -(int64_t{1} << 27) || st.ki > (int64_t{1} << 27)) throw std::runtime_error("native code: an item's constant past its address's reach");
    return at(from, r, static_cast<uint8_t>(width), static_cast<int32_t>(st.ki * width));
}
bool heldFloatAt(Encoder& e, const Step& st, const EmitPlace& p, bool set) {
    const Mem m = itemPast(st, kScratch, I(st, 1), 8);
    if (!st.proven) checkAt(e, st, p, I(st, 1), set ? 2 : 1);
    e.load(kScratch, heldWord(p, st, 0));
    if (set) storeF(e, m, Fn(st, 0));
    else loadF(e, Fn(st, 0), m);
    return true;
}
STEP(hidxof) { return heldFloatAt(e, st, p, false); }
STEP(hsetof) { return heldFloatAt(e, st, p, true); }
STEP(hidxow) {
    const int bytes = e.label(), done = e.label();
    const Mem whole = itemPast(st, kScratch, I(st, 1), 8), byte = itemPast(st, kScratch, I(st, 1), 1);
    if (!st.proven) checkAt(e, st, p, I(st, 1), 1);
    e.load(kScratch, heldWord(p, st, 0));
    e.aluMemImm(Enc::Cmp, heldWord(p, st, 3), 3);
    e.jump(E, local(bytes));
    e.load(I(st, 0), whole);
    e.jump(local(done));
    e.bind(bytes);
    e.loadByte(I(st, 0), byte);
    e.bind(done);
    return true;
}
STEP(hchkat) {
    itemPast(st, kScratch, I(st, 0), 8);
    if (st.slot2 > 2) {  // (a List<float32>'s: 3 how many may be read, 4 changed)
        heldFloat32s(e, st, p, st.slot2 == 4);
        if (st.ki == 0) {
            e.alu(Enc::Cmp, I(st, 0), kScratch);
        } else {
            e.lea(kScratch2, at(I(st, 0), static_cast<int32_t>(st.ki)));
            e.alu(Enc::Cmp, kScratch2, kScratch);
        }
        e.jump(AE, exit());
        return true;
    }
    checkAt(e, st, p, I(st, 0), static_cast<int>(st.slot2));
    return true;
}
// A loop's bounds checked once before it (emitter plan part 10): ia = a held list's size, how many may be read
// (ww_slot2 1) or changed (2); leaving unless ia >= K, or unless ia <= ib.
STEP(hsizew) {
    e.load(I(st, 0), heldWord(p, st, static_cast<int>(st.slot2)));
    return true;
}
STEP(chkgek) {
    (void)p;
    cmpK(e, I(st, 0), st.ki);
    e.jump(L, exit());
    return true;
}
STEP(chkle) {
    (void)p;
    e.alu(Enc::Cmp, I(st, 0), I(st, 1));
    e.jump(G, exit());
    return true;
}
// The item = ia: a byte into bytes (checked to be one where `check`), an int otherwise.
bool heldSetWhole(Encoder& e, const Step& st, const EmitPlace& p, bool check) {
    const Index ix = checked(st, byReg(I(st, 1)));
    const Reg a = I(st, 0);
    const int bytes = e.label(), done = e.label();
    e.lea(kScratch, heldWord(p, st, 0));
    indexUnder(e, at(kScratch, 16), ix);
    e.aluMemImm(Enc::Cmp, at(kScratch, 24), 3);
    e.load(kScratch, at(kScratch));
    e.jump(E, local(bytes));
    e.store(itemAt(e, kScratch, ix, 8), a);
    e.jump(local(done));
    e.bind(bytes);
    if (check) {
        cmpK(e, a, 255);
        e.jump(A, exit());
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
    indexUnder(e, heldWord(p, st, 1), ix);
    e.load(kScratch, heldWord(p, st, 0));
    e.loadByte(kScratch, itemAt(e, kScratch, ix, 1));
    e.test32(kScratch, kScratch);
    e.set(NE, kFlag);
    e.movzxByte(kFlag, kFlag);
    return true;
}
STEP(hsetbool) {
    const Index ix = checked(st, byReg(I(st, 0)));
    indexUnder(e, heldWord(p, st, 2), ix);
    e.load(kScratch, heldWord(p, st, 0));
    e.test(kFlag, kFlag);
    e.set(NE, kScratch2);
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
    e.load(kScratch, heldWord(p, st, 3));
    e.mov(kScratch2, kScratch);
    e.aluImm(Enc::And, kScratch2, change ? 0xFF : 0x7F);
    e.aluImm(Enc::Cmp, kScratch2, Lay::kHeldNarrow + narrowWhich(n) + (change ? 0x80 : 0));
    e.jump(NE, exit());
    e.shiftImm(Enc::Shr, kScratch, 8);
    indexUnderReg(e, kScratch, ix);
    e.load(kScratch, heldWord(p, st, 0));
}
// A 32-bit float read as a float, and a float set as the nearest 32-bit float.
void loadFloat32(Encoder& e, int n, const Mem& m) {
    e.loadss(fx(n), m);
    e.cvtss2sd(fx(n), fx(n));
}
void storeFloat32(Encoder& e, const Mem& m, int n) {
    e.xorpd(xmm(13), xmm(13));  // (cvtsd2ss keeps the rest of its register, and so would wait for what was there)
    e.cvtsd2ss(xmm(13), fx(n));
    e.storess(m, xmm(13));
}
// fa = the 32-bit float item, or the item = fa rounded to the nearest (a List<float32>, 0.9.50381).
bool heldFloat32(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix, bool set) {
    heldNarrowIs(e, st, p, Narrow::F32, ix, set);
    const Mem m = itemAt(e, kScratch, ix, 4);
    if (set) storeFloat32(e, m, Fn(st, 0));
    else loadFloat32(e, Fn(st, 0), m);
    return true;
}
template <Narrow n>
bool heldNarrowRead(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    heldNarrowIs(e, st, p, n, ix, false);
    const Mem m = itemAt(e, kScratch, ix, narrowWidth(n));
    const Reg a = I(st, 0);
    if (n == Narrow::S16) e.loadSWord16(a, m);
    else if (n == Narrow::U16) e.loadWord16(a, m);
    else if (n == Narrow::S32) e.loadSDword(a, m);
    else e.load32(a, m);
    return true;
}
// The item = ia where it fits: the VM's where not (`leave`); else (a byte, which always fits)
// the item left as it was, as the C++ step does.
template <Narrow n>
bool heldNarrowWrite(Encoder& e, const Step& st, const EmitPlace& p, bool leave) {
    const Reg a = I(st, 0);
    const Index ix = byReg(I(st, 1));
    const int skip = e.label();
    {
        if (n == Narrow::S16) {
            e.lea(kScratch, at(a, 32768));
            e.aluImm(Enc::Cmp, kScratch, 65535);
        } else if (n == Narrow::U16) {
            e.aluImm(Enc::Cmp, a, 65535);
        } else if (n == Narrow::S32) {
            e.movImm64(kScratch2, 0x80000000ll);
            e.lea(kScratch, at(a, kScratch2, 1));
            e.movImmU32(kScratch2, 0xFFFFFFFFu);
            e.alu(Enc::Cmp, kScratch, kScratch2);
        } else {
            e.movImmU32(kScratch2, 0xFFFFFFFFu);
            e.alu(Enc::Cmp, a, kScratch2);
        }
        e.set(A, kScratch);
        e.movqToXmm(xmm(13), kScratch);
    }
    heldNarrowIs(e, st, p, n, ix, true);
    e.movqFromXmm(kScratch2, xmm(13));
    e.testByte(kScratch2, kScratch2);
    e.jump(NE, leave ? exit() : local(skip));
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
// A loop template's word = K; a whole number read from a list or bytes written to its slot (a
// byte where the object in ww_slot2 is bytes, an int otherwise).
STEP(ctxk) {
    const Mem m = contextAt(p, offsetof(RegionContext, t) + static_cast<size_t>(st.slot) * 8);
    if (fits32(st.ki)) {
        e.storeImm32(m, static_cast<int32_t>(st.ki));
    } else {
        e.movImm(kScratch, st.ki);
        e.store(m, kScratch);
    }
    return true;
}
STEP(storew) {
    (void)p;
    const int isBytes = e.label(), notBytes = e.label();
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
    e.jump(NE, local(notBytes));
    e.load(kScratch, slotAt(st.slot2, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeBytes);
    e.jump(E, local(isBytes));
    e.bind(notBytes);
    storeSlot(e, slotAt(st.slot), Lay::kKindInt, I(st, 0));
    e.jump(next());
    e.bind(isBytes);
    storeSlot(e, slotAt(st.slot), Lay::kKindByte, I(st, 0));
    return true;
}

// ---- Lists and bytes (part 3): their commonest kinds here, the rest by the step's C++ ----

// r10 = the object of type `type` slot ww_slot holds; to `no` where it holds none.
void objectOf(Encoder& e, const Step& st, uint8_t type, const Target& no) {
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, no);
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), type);
    e.jump(NE, no);
}
// To `no` where the object in r10 may not be read here: the one lent to the section, or another
// core's (0: no core's, any may).
void mayRead(Encoder& e, const EmitPlace& p, const Target& no) {
    const int fine = e.label();
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(E, no);
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.test32(kScratch2, kScratch2);
    e.jump(E, local(fine));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, no);
    e.bind(fine);
}
// To `no` where the object in r10 may not be changed here: not its core's own, or frozen.
void mayChange(Encoder& e, const EmitPlace& p, const Target& no, bool frozen = true) {
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, no);
    if (frozen) {
        e.cmpByteImm(at(kScratch, Lay::kObjFrozen), 0);
        e.jump(NE, no);
    }
}
// r10 = the list in r10's packed items of the kind `store`, none null; to `no` where not.
void packOf(Encoder& e, uint8_t store, const Target& no) {
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, no);
    e.cmpByteImm(at(kScratch, Lay::kPackStore), store);
    e.jump(NE, no);
    e.cmpByteImm(at(kScratch, Lay::kPackNullable), 0);
    e.jump(NE, no);
}

// r10 = the items' address of the List<float32> whose pack r10 has, item `ix` in it; else out (0.9.50381).
void float32Items(Encoder& e, const Index& ix) {
    e.cmpByteImm(at(kScratch, Lay::kPackStore), Lay::kStoreNarrow);
    e.jump(NE, exit());
    e.cmpByteImm(at(kScratch, Lay::kPackNarrow), Lay::kNarrowFloat32);
    e.jump(NE, exit());
    e.cmpByteImm(at(kScratch, Lay::kPackNullable), 0);
    e.jump(NE, exit());
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
}
// fa = float item ic (or K) of a packed list of floats or 32-bit floats, none null; anything else the VM's.
bool listFloat(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    const int narrow = e.label();
    objectOf(e, st, Lay::kTypeList, exit());
    mayRead(e, p, exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, exit());
    e.cmpByteImm(at(kScratch, Lay::kPackStore), Lay::kStoreFloats);
    e.jump(NE, local(narrow));
    e.cmpByteImm(at(kScratch, Lay::kPackNullable), 0);
    e.jump(NE, exit());
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    loadF(e, Fn(st, 0), itemAt(e, kScratch, ix, 8));
    e.jump(next());
    e.bind(narrow);
    float32Items(e, ix);
    loadFloat32(e, Fn(st, 0), itemAt(e, kScratch, ix, 4));
    return true;
}
STEP(idxf) { return listFloat(e, st, p, byReg(I(st, 1))); }
STEP(idxfk) { return listFloat(e, st, p, byK(st.ki)); }
// Float item ic = fa: the list its core's own and not frozen, its items packed floats, none null
// (one that may hold null: the C++ step, which clears the item's bit).
STEP(setf) {
    const int slow = e.label(), narrow = e.label();
    const Index ix = byReg(I(st, 1));
    objectOf(e, st, Lay::kTypeList, exit());
    mayChange(e, p, exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, exit());
    e.cmpByteImm(at(kScratch, Lay::kPackStore), Lay::kStoreFloats);
    e.jump(NE, local(narrow));
    e.cmpByteImm(at(kScratch, Lay::kPackNullable), 0);
    e.jump(NE, local(slow));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    storeF(e, itemAt(e, kScratch, ix, 8), Fn(st, 0));
    e.jump(next());
    e.bind(narrow);  // (a List<float32>)
    float32Items(e, ix);
    storeFloat32(e, itemAt(e, kScratch, ix, 4), Fn(st, 0));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// ia = whole number item ic (or K): a packed list of ints, none null, here; bytes, a List<byte>,
// a list of two- or four-byte whole numbers by the C++ step.
bool listWhole(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    const int slow = e.label();
    objectOf(e, st, Lay::kTypeList, local(slow));
    mayRead(e, p, exit());
    packOf(e, Lay::kStoreInts, local(slow));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.load(I(st, 0), itemAt(e, kScratch, ix, 8));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// ia = one of Bytes' whole-number readers at ic (as steps.cpp's rdbw): bytes, and the position holding st.ki & 15 bytes, or out.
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
    e.alu(Enc::Sub, kScratch2, kScratch);
    e.test(ix, ix);
    e.jump(S, exit());
    e.aluImm(Enc::Sub, kScratch2, static_cast<int32_t>(width));  // (the last position that holds them: below 0 where none does)
    e.alu(Enc::Cmp, ix, kScratch2);
    e.jump(G, exit());
    const Mem m = at(kScratch, ix, 1);
    const Reg a = I(st, 0);
    const bool sign = (st.ki & 16) != 0;
    if (width == 2) sign ? e.loadSWord16(a, m) : e.loadWord16(a, m);
    else if (width == 4) sign ? e.loadSDword(a, m) : e.load32(a, m);
    else e.load(a, m);
    return true;
}
STEP(idxw) { return listWhole(e, st, p, byReg(I(st, 1))); }
STEP(idxwk) { return listWhole(e, st, p, byK(st.ki)); }
// Whole number item ic = ia: into a packed list of ints, none null, its core's own and not frozen,
// here; the rest (bytes, a List<byte>, narrower items, items that may be null) by the C++ step.
bool setWhole(Encoder& e, const Step& st, const EmitPlace& p) {
    const int slow = e.label();
    const Index ix = byReg(I(st, 1));
    objectOf(e, st, Lay::kTypeList, local(slow));
    mayChange(e, p, local(slow));
    packOf(e, Lay::kStoreInts, local(slow));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.store(itemAt(e, kScratch, ix, 8), I(st, 0));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
STEP(setwi) { return setWhole(e, st, p); }
// A byte into bytes, its core's own, here; anything else by the C++ step.
STEP(setwb) {
    const int slow = e.label();
    const Index ix = byReg(I(st, 1));
    objectOf(e, st, Lay::kTypeBytes, local(slow));
    mayChange(e, p, local(slow), false);
    e.load(kScratch2, at(kScratch, Lay::kBytesData + 8));
    e.load(kScratch, at(kScratch, Lay::kBytesData));
    e.alu(Enc::Sub, kScratch2, kScratch);
    indexUnderReg(e, kScratch2, ix);
    e.storeByte(itemAt(e, kScratch, ix, 1), I(st, 0));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// ia = the size of a packed list here; any other list, bytes or a string by the C++ step.
STEP(sizew) {
    const int slow = e.label(), list = e.label();
    // (A string's: its length, which never changes, whoever holds it; 2026-12-01, a C++ call each time before.)
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
    e.jump(NE, local(list));
    e.load(I(st, 0), at(kScratch, Lay::kStringLength));
    e.jump(next());
    e.bind(list);
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(slow));
    mayRead(e, p, exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, local(slow));
    e.load(I(st, 0), at(kScratch, Lay::kPackCount));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// The next item of a for over a packed list of floats (ints), none null, into fa (ia); to the
// jump's target where there are no more. The list not the one lent to the section.
bool iterPacked(Encoder& e, const Step& st, const EmitPlace& p, uint8_t store) {
    // (Ints: or a range's next number, 0.9.50321, as steps.cpp's iteri.)
    const int range = e.label();
    const bool ints = store == Lay::kStoreInts;
    objectOf(e, st, Lay::kTypeIterator, exit());
    e.movqToXmm(xmm(13), kScratch);  // the iterator
    e.cmpByteImm(at(kScratch, Lay::kIterSource), Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, at(kScratch, Lay::kIterSource + 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, ints ? local(range) : exit());
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(E, exit());
    packOf(e, store, exit());
    e.movqFromXmm(kScratch2, xmm(13));
    e.load(kScratch2, at(kScratch2, Lay::kIterIndex));
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPackCount));
    e.jump(AE, region(st.jump));
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    if (store == Lay::kStoreFloats) loadF(e, Fn(st, 0), at(kScratch, kScratch2, 8));
    else e.load(I(st, 0), at(kScratch, kScratch2, 8));
    e.movqFromXmm(kScratch, xmm(13));
    e.incMem(at(kScratch, Lay::kIterIndex));
    if (ints) {
        e.jump(next());
        e.bind(range);
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeRange);
        e.jump(NE, exit());
        e.movqFromXmm(kScratch2, xmm(13));
        e.aluMemImm(Enc::Cmp, at(kScratch2, Lay::kIterRemaining), 0);
        e.jump(LE, region(st.jump));
        e.aluMemImm(Enc::Sub, at(kScratch2, Lay::kIterRemaining), 1);
        e.load(I(st, 0), at(kScratch2, Lay::kIterNextValue));
        e.load(kScratch, at(kScratch, Lay::kRangeStep));
        e.aluStore(Enc::Add, at(kScratch2, Lay::kIterNextValue), kScratch);
    }
    return true;
}
STEP(iterf) { return iterPacked(e, st, p, Lay::kStoreFloats); }
STEP(iteri) { return iterPacked(e, st, p, Lay::kStoreInts); }

// ---- Adding to a list; an object's fields (part 3) ----

// ia (fa) added to a packed list of ints (floats), none null, its core's own, not frozen, not the
// one lent to the section, with room for it; slot ww_slot2 = true. Anything else (no room, items
// that may be null) by the C++ step. `held` (hpushi, hpushf): the list's pack looked at once as the
// region starts (lookadd), in the context's word 4k, and only its room checked here; where the look
// found none (0), the C++ step's (whose checks would fail here as the look's did: kept out of the
// loop's code, 2026-12-08, lineEnds' rare add 6% slower with them in it). The true not written where
// kf is 1 (dropped at once).
bool pushPacked(Encoder& e, const Step& st, const EmitPlace& p, uint8_t store, bool held = false) {
    const int slow = e.label();
    if (held) {
        if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
        e.load(kScratch, contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki) * 32));
        e.test(kScratch, kScratch);
        e.jump(E, local(slow));
    } else {
        objectOf(e, st, Lay::kTypeList, local(slow));
        mayChange(e, p, local(slow));
        e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
        e.jump(E, local(slow));
        packOf(e, store, local(slow));
    }
    e.load(kScratch2, at(kScratch, Lay::kPackBlock + 16));
    e.aluLoad(Enc::Sub, kScratch2, at(kScratch, Lay::kPackBlock + 8));
    const int width = store == Lay::kStoreNarrow ? 4 : 8;  // (kStoreNarrow: a List<float32>)
    e.aluImm(Enc::Cmp, kScratch2, width);
    e.jump(B, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kPackBlock + 8));
    if (store == Lay::kStoreNarrow) storeFloat32(e, at(kScratch2), Fn(st, 0));
    else if (store == Lay::kStoreFloats) storeF(e, at(kScratch2), Fn(st, 0));
    else e.store(at(kScratch2), I(st, 0));
    e.aluImm(Enc::Add, kScratch2, width);
    e.store(at(kScratch, Lay::kPackBlock + 8), kScratch2);
    e.incMem(at(kScratch, Lay::kPackCount));
    // (kf 1: the true dropped at once, a POP next; regions.cpp.)
    if (st.kf == 0) {
        e.movImm(kScratch2, 1);
        storeSlot(e, slotAt(st.slot2), Lay::kKindBool, kScratch2);
    }
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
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

// r10 = the place of the field the cache word at ww_ki says, in the object of a class slot ww_slot
// holds, its layout the one the cache saw, where this core may read it; xmm13 = the cache's word.
// Anything else the VM's; an object of another layout than the cache's, to label `otherShape` where
// one is given (a read the C++ step may answer: the VM's word for this object's class, RegionShared::
// fieldSeen).
void fieldAt(Encoder& e, const Step& st, const EmitPlace& p, bool change = false, int otherShape = -1) {
    const int fine = e.label();
    objectOf(e, st, Lay::kTypeInstance, exit());
    e.movRef(kScratch2, Ref{RefKind::Cache, static_cast<uint64_t>(st.ki)});
    e.load(kScratch2, at(kScratch2));
    e.movqToXmm(xmm(13), kScratch2);
    e.shiftImm(Enc::Shr, kScratch2, 32);
    e.aluLoad(Enc::Xor, kScratch2, at(kScratch, Lay::kInstShape));
    e.test32(kScratch2, kScratch2);
    e.jump(NE, otherShape >= 0 ? local(otherShape) : exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    if (!change) {  // (read: no core's, or this one's; changed: this one's)
        e.test32(kScratch2, kScratch2);
        e.jump(E, local(fine));
    }
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, exit());
    e.bind(fine);
    e.movqFromXmm(kScratch2, xmm(13));
    e.shiftImm(Enc::Shr, kScratch2, 16);
    e.aluImm(Enc::And, kScratch2, 0xFFFF);
    e.alu(Enc::Add, kScratch, kScratch2);
}
// The field's number of kind `kind`, at r10 (kept as its payload alone: the cache's bit 7, its
// kind in bits 0 and 1) or at r10 + 8 (kept as a value, its kind its first byte); else the VM's.
// Leaves r10 at the payload.
void numberField(Encoder& e, uint8_t kind) {
    const int asValue = e.label(), done = e.label();
    e.movqFromXmm(kScratch2, xmm(13));
    e.testImm(kScratch2, 0x80);
    e.jump(E, local(asValue));
    e.aluImm(Enc::And, kScratch2, 3);
    e.aluImm(Enc::Cmp, kScratch2, kind);
    e.jump(NE, exit());
    e.jump(local(done));
    e.bind(asValue);
    e.cmpByteImm(at(kScratch), kind);
    e.jump(NE, exit());
    e.aluImm(Enc::Add, kScratch, 8);
    e.bind(done);
}
// A read whose place saw objects of more than one class (st.ret, the field's name): one of another
// layout than the cache's word by the C++ step, which asks the VM for its class's word (and keeps it
// in the cache), not out of the region.
int otherShapeOf(Encoder& e, const Step& st) { return st.ret != 0 ? e.label() : -1; }
void readOtherShape(Encoder& e, const Step& st, const EmitPlace& p, int otherShape) {
    if (otherShape < 0) return;
    e.jump(next());
    e.bind(otherShape);
    callStep(e, st, p);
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
    loadF(e, Fn(st, 0), at(kScratch));
    readOtherShape(e, st, p, other);
    return true;
}

// The next item of a for over a list kept as values, copied to slot ww_slot2; to the jump's target
// where there are no more. A packed list by the C++ step.
STEP(iterv) {
    const int packed = e.label();
    objectOf(e, st, Lay::kTypeIterator, exit());
    {  // (A piece's band only, none once its section is cancelled, 0.9.50277: ObjIterator::end and ::stop, the VM's IterNext.)
        const int going = e.label();
        e.load(kScratch2, at(kScratch, Lay::kIterIndex));
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kIterEnd));
        e.jump(AE, region(st.jump));
        e.load(kScratch2, at(kScratch, Lay::kIterStop));
        e.test(kScratch2, kScratch2);
        e.jump(E, local(going));
        e.cmpByteImm(at(kScratch2, 0), 0);
        e.jump(NE, region(st.jump));
        e.bind(going);
    }
    e.movqToXmm(xmm(13), kScratch);  // the iterator
    e.cmpByteImm(at(kScratch, Lay::kIterSource), Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, at(kScratch, Lay::kIterSource + 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, exit());
    e.aluMemImm(Enc::Cmp, at(kScratch, Lay::kListPack), 0);
    e.jump(NE, local(packed));
    e.movqFromXmm(kScratch2, xmm(13));
    e.load(kScratch2, at(kScratch2, Lay::kIterIndex));
    e.shiftImm(Enc::Shl, kScratch2, 4);
    e.aluLoad(Enc::Add, kScratch2, at(kScratch, Lay::kListItems));
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kListItems + 8));
    e.jump(AE, region(st.jump));
    e.loadupd(xmm(14), at(kScratch2));
    e.storeupd(slotAt(st.slot2), xmm(14));
    e.movqFromXmm(kScratch, xmm(13));
    e.incMem(at(kScratch, Lay::kIterIndex));
    e.jump(next());
    e.bind(packed);
    callStep(e, st, p);
    return true;
}

// ---- Slots set, globals, held fields, values' fields, boxes (part 3) ----

STEP(setnull) { (void)p; e.pxor(xmm(14), xmm(14)); e.storeupd(slotAt(st.slot), xmm(14)); return true; }
STEP(setobj) { (void)p; e.movImm64(kScratch, st.ret); storeSlot(e, slotAt(st.slot), Lay::kKindObj, kScratch); return true; }
bool setBool(Encoder& e, const Step& st, int v) {
    e.movImm(kScratch, v);
    storeSlot(e, slotAt(st.slot), Lay::kKindBool, kScratch);
    return true;
}
STEP(setraw) {
    (void)p;
    e.movImm64(kScratch, st.ki);
    e.movImm64(kScratch2, st.ret);
    e.movqToXmm(xmm(14), kScratch);
    e.movqToXmm(xmm(15), kScratch2);
    e.punpcklqdq(xmm(14), xmm(15));
    e.storeupd(slotAt(st.slot), xmm(14));
    return true;
}
STEP(settrue) { (void)p; return setBool(e, st, 1); }
STEP(setfalse) { (void)p; return setBool(e, st, 0); }
// `value!!`: the VM's (which throws) where the slot holds null.
STEP(notnull) {
    (void)p;
    e.cmpByteImm(slotAt(st.slot), Lay::kKindNull);
    e.jump(E, exit());
    return true;
}
// KeepLocal: the VM's where the slot holds a Ref to a place of the frame's (which it copies).
STEP(keepl) {
    (void)p;
    const int fine = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindRef);
    e.jump(NE, local(fine));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
    e.jump(E, exit());
    e.bind(fine);
    return true;
}
// Global ww_ki's slot in r10 + the offset returned.
int32_t globalAt(Encoder& e, const Step& st, const EmitPlace& p) {
    if (st.ki < 0 || st.ki > INT32_MAX / 16 - 1) throw std::runtime_error("native code: a global too far for an instruction to reach");
    e.load(kScratch, contextAt(p, offsetof(RegionContext, globals)));
    return static_cast<int32_t>(st.ki * 16);
}
// Slot ww_slot2 = global ww_ki, which is set (an unset one the VM's).
STEP(getg) {
    const int32_t g = globalAt(e, st, p);
    e.cmpByteImm(at(kScratch, g), Lay::kKindUndefined);
    e.jump(E, exit());
    e.loadupd(xmm(14), at(kScratch, g));
    e.storeupd(slotAt(st.slot2), xmm(14));
    return true;
}
// Slot ww_slot2 = the variable the function captures as its upvalue ww_ki (as steps.cpp's getuv; 0.9.50321, a call of the C++ step
// before, four in each round of JadeProbe's scan).
STEP(getuv) {
    if (st.ki < 0 || st.ki > INT32_MAX / 8 - 1) throw std::runtime_error("native code: a captured variable too far for an instruction to reach");
    e.load(kScratch, contextAt(p, offsetof(RegionContext, upvalues)));
    e.load(kScratch, at(kScratch, static_cast<int32_t>(st.ki * 8)));
    e.load(kScratch, at(kScratch, Lay::kUpvalueLocation));
    e.loadupd(xmm(14), at(kScratch, 0));
    e.storeupd(slotAt(st.slot2), xmm(14));
    return true;
}
// `x is int` and its kin (as steps.cpp's iskind): the flag set where slot st.slot's value is of type st.ki.
STEP(iskind) {
    const int64_t type = st.ki & 0x7F;
    if (type < 1 || type > 5) {
        callStep(e, st, p);
        return true;
    }
    const int done = e.label(), yes = e.label();
    e.alu32(Enc::Xor, kFlag, kFlag);
    if ((st.ki & 0x80) != 0) {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindNull);
        e.jump(E, local(yes));
    }
    if (type == 4) {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(NE, local(done));
        e.load(kScratch, slotAt(st.slot, 8));
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
        e.jump(E, local(yes));
    } else {
        if (type == 1 || type == 3) {
            e.cmpByteImm(slotAt(st.slot), Lay::kKindInt);
            e.jump(E, local(yes));
        }
        if (type == 2 || type == 3) {
            e.cmpByteImm(slotAt(st.slot), Lay::kKindFloat);
            e.jump(E, local(yes));
        }
        if (type == 5) {
            e.cmpByteImm(slotAt(st.slot), Lay::kKindBool);
            e.jump(E, local(yes));
        }
    }
    e.jump(local(done));
    e.bind(yes);
    e.movImm32(kFlag, 1);
    e.bind(done);
    return true;
}
// The flag = whether slot ww_slot holds an object of exactly the class global ww_ki holds.
STEP(clsflag) {
    const int done = e.label();
    e.alu32(Enc::Xor, kFlag, kFlag);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch2, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch2, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, local(done));
    const int32_t g = globalAt(e, st, p);
    e.cmpByteImm(at(kScratch, g), Lay::kKindObj);
    e.jump(NE, local(done));
    e.load(kScratch, at(kScratch, g + 8));
    e.aluLoad(Enc::Cmp, kScratch, at(kScratch2, Lay::kInstClass));
    e.set(E, kFlag);
    e.bind(done);
    return true;
}
// Values kept in the region's context (RegionContext::kept, part 8): cell ww_slot = slot ww_slot2 (cellv), the
// value at the address ww_ret (cellk), cell ww_slot2 (cellc); slot ww_slot = cell ww_slot2 (vcell), the value at
// the address ww_ret (slotk); the object in slot ww_slot, (kValueData + ww_ki) bytes into it, = cell ww_slot2 (boxc).
Mem keptCell(const EmitPlace& p, int64_t cell) {
    if (cell < 0 || cell >= kRegionKept) throw std::runtime_error("native code: a value kept past those a region has");
    return contextAt(p, offsetof(RegionContext, kept) + static_cast<size_t>(cell) * 16);
}
STEP(cellv) {
    e.loadupd(xmm(14), slotAt(st.slot2));
    e.storeupd(keptCell(p, st.slot), xmm(14));
    return true;
}
STEP(cellk) {
    e.movImm64(kScratch, st.ret);
    e.loadupd(xmm(14), at(kScratch));
    e.storeupd(keptCell(p, st.slot), xmm(14));
    return true;
}
STEP(cellc) {
    e.loadupd(xmm(14), keptCell(p, st.slot2));
    e.storeupd(keptCell(p, st.slot), xmm(14));
    return true;
}
STEP(vcell) {
    e.loadupd(xmm(14), keptCell(p, st.slot2));
    e.storeupd(slotAt(st.slot), xmm(14));
    return true;
}
STEP(slotk) {
    (void)p;
    e.movImm64(kScratch, st.ret);
    e.loadupd(xmm(14), at(kScratch));
    e.storeupd(slotAt(st.slot), xmm(14));
    return true;
}
STEP(boxc) {
    e.load(kScratch, slotAt(st.slot, 8));
    e.loadupd(xmm(14), keptCell(p, st.slot2));
    e.storeupd(at(kScratch, static_cast<int32_t>(Lay::kValueData + st.ki)), xmm(14));
    return true;
}
// Slot ww_slot's value one the field ww_ki (ObjectPlan::Argument) may be given: the plainest checks here (any value,
// a string, a string or null: ObjectPlan::Argument::quick), the rest by the VM (fitsv's C++, ctx->fitsField).
STEP(fitsv) {
    const ObjectPlan::Argument& a = *reinterpret_cast<const ObjectPlan::Argument*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label();
    if (a.quick == 1) {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(A, local(slow));
        e.jump(next());
    } else if (a.quick == 2 || a.quick == 3) {
        if (a.quick == 3) {
            e.cmpByteImm(slotAt(st.slot), Lay::kKindNull);
            e.jump(E, next());
        }
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(NE, local(slow));
        e.load(kScratch, slotAt(st.slot, 8));
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
        e.jump(E, next());
    }
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// Slot ww_slot the class ww_ki (what is called to make an object the region keeps in registers: part 8).
STEP(objcls) {
    (void)p;
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, exit());
    e.movImm64(kScratch, st.ki);
    e.aluLoad(Enc::Cmp, kScratch, slotAt(st.slot, 8));
    e.jump(NE, exit());
    return true;
}
// The flag = whether global ww_ki holds the class ww_ret (clsflag of an object kept in registers: part 8).
STEP(clsis) {
    const int done = e.label();
    e.alu32(Enc::Xor, kFlag, kFlag);
    const int32_t g = globalAt(e, st, p);
    e.cmpByteImm(at(kScratch, g), Lay::kKindObj);
    e.jump(NE, local(done));
    e.movImm64(kScratch2, st.ret);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, g + 8));
    e.set(E, kFlag);
    e.bind(done);
    return true;
}
// A field held as the region started (the context's held values, ww_slot the one).
Mem heldField(const EmitPlace& p, const Step& st, int part = 0) {
    if (st.slot < 0 || st.slot >= kRegionFields) throw std::runtime_error("native code: a field held past those a region has");
    return contextAt(p, offsetof(RegionContext, held) + static_cast<size_t>(st.slot) * 16 + static_cast<size_t>(part));
}
STEP(hgetpi) {
    e.cmpByteImm(heldField(p, st), Lay::kKindInt);
    e.jump(NE, exit());
    e.load(I(st, 0), heldField(p, st, 8));
    return true;
}
STEP(hgetpf) {
    e.cmpByteImm(heldField(p, st), Lay::kKindFloat);
    e.jump(NE, exit());
    loadF(e, Fn(st, 0), heldField(p, st, 8));
    return true;
}
STEP(hgetpv) {
    e.cmpByteImm(heldField(p, st), Lay::kKindUndefined);
    e.jump(E, exit());
    e.loadupd(xmm(14), heldField(p, st));
    e.storeupd(slotAt(st.slot2), xmm(14));
    return true;
}
// A field of the box just made (slot ww_slot), ww_ki bytes into its data: ia's 8 bytes, its low
// byte, or fa's 8.
Mem boxField(Encoder& e, const Step& st) {
    if (st.ki < 0 || st.ki > INT32_MAX - Lay::kValueData) throw std::runtime_error("native code: a field too far for an instruction to reach");
    e.load(kScratch, slotAt(st.slot, 8));
    return at(kScratch, static_cast<int32_t>(Lay::kValueData + st.ki));
}
STEP(boxi) { (void)p; e.store(boxField(e, st), I(st, 0)); return true; }
STEP(boxb) { (void)p; e.storeByte(boxField(e, st), I(st, 0)); return true; }
STEP(boxf) { (void)p; storeF(e, boxField(e, st), Fn(st, 0)); return true; }
STEP(boxs) { (void)p; storeFloat32(e, boxField(e, st), Fn(st, 0)); return true; }
// fa = fc as a float32 keeps it: the nearest one (0.9.50381).
STEP(tof32) {
    (void)p;
    writeF(e, Fn(st, 0), F(st, 1));
    e.cvtsd2ss(F(st, 0), F(st, 0));
    e.cvtss2sd(F(st, 0), F(st, 0));
    return true;
}
// ia |= (ic & 0xFF) << K (a value of a value type's bytes put together).
STEP(packb) {
    (void)p;
    e.movzxByte(kScratch, I(st, 1));
    if ((st.ki & 63) != 0) e.shiftImm(Enc::Shl, kScratch, static_cast<uint8_t>(st.ki & 63));
    e.alu(Enc::Or, I(st, 0), kScratch);
    return true;
}
// A field of a value of a value type kept in the value itself (a Small value of the type numbered
// ww_slot2 >> 32), (ww_slot2 & 0xFFFFFFFF) bytes into it, here; or of an item of a list of the
// class ww_ki's values, a Ref none deep to it, of this core or shared and not the band lent to it,
// its items never null, here too (2026-12-07: `p.x` in `step` of `for (p in ps) { p.step(...) }`,
// a C++ call at each read before); in a box, a place, the band or a list that may hold null, by
// the C++ step. (WW_VALUE_FIELDS_CALLED=1: list items by the C++ step, as before.)
// For valueField and setValueField: where the list in kScratch is the band lent to this core in a parallel section, on
// to `inBand` if the item's index in slot st.slot is one of the band's (RegionShared::bandFrom, bandTo), else to
// `outside`; any other list on after this. (kScratch kept, kScratch2 and xmm15 used.)
void bandItem(Encoder& e, const Step& st, const EmitPlace& p, int outside, int inBand) {
    const int other = e.label();
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(NE, local(other));
    e.movqToXmm(xmm(15), kScratch);
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load32(kScratch2, slotAt(st.slot, 4));
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, bandFrom))));
    e.jump(B, local(outside));
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, bandTo))));
    e.jump(AE, local(outside));
    e.movqFromXmm(kScratch, xmm(15));
    e.jump(local(inBand));
    e.bind(other);
}
template <int width, bool sign, bool isFloat>
bool valueField(Encoder& e, const Step& st, const EmitPlace& p) {
    const int slow = e.label(), called = e.label(), shared = e.label();
    const uint64_t offset = static_cast<uint32_t>(st.slot2);
    static const bool itemsCalled = std::getenv("WW_VALUE_FIELDS_CALLED") != nullptr;
    auto loadField = [&](const Mem& m) {
        if (isFloat && width == 4) loadFloat32(e, Fn(st, 0), m);
        else if (isFloat) loadF(e, Fn(st, 0), m);
        else if (width == 8) e.load(I(st, 0), m);
        else if (width == 4) e.load32(I(st, 0), m);
        else if (width == 2) e.loadWord16(I(st, 0), m);
        else e.loadByte(I(st, 0), m);
    };
    (void)sign;
    if (offset + width > 8) {
        if (itemsCalled) {
            callStep(e, st, p);
            return true;
        }
    } else {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindSmall);
        e.jump(NE, local(slow));
        e.load(kScratch, slotAt(st.slot));
        e.shiftImm(Enc::Shr, kScratch, 32);
        cmpK(e, kScratch, static_cast<int64_t>(static_cast<uint64_t>(st.slot2) >> 32));
        e.jump(NE, exit());
        loadField(slotAt(st.slot, 8 + static_cast<int>(offset)));
        e.jump(next());
        e.bind(slow);
        if (itemsCalled) {
            callStep(e, st, p);
            return true;
        }
    }
    if (offset > INT32_MAX - 64) {
        callStep(e, st, p);
        return true;
    }
    e.load32(kScratch, slotAt(st.slot));
    e.aluImm(Enc::Cmp, kScratch, Lay::kKindRef);
    e.jump(NE, local(called));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(called));
    bandItem(e, st, p, called, shared);
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.test(kScratch2, kScratch2);
    e.jump(E, local(shared));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, local(called));
    e.bind(shared);
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, local(called));
    e.cmpByteImm(at(kScratch, Lay::kPackStore), Lay::kStoreItems);
    e.jump(NE, local(called));
    e.cmpByteImm(at(kScratch, Lay::kPackNullable), 0);
    e.jump(NE, local(called));
    e.movImm64(kScratch2, st.ki);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPackItemClass));
    e.jump(NE, local(called));
    e.load32(kScratch2, slotAt(st.slot, 4));  // (the item's index)
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPackCount));
    e.jump(AE, local(called));
    e.movqToXmm(xmm(15), kScratch);
    e.load32(kScratch, at(kScratch, Lay::kPackWidth));
    e.imul(kScratch2, kScratch);
    e.movqFromXmm(kScratch, xmm(15));
    e.aluLoad(Enc::Add, kScratch2, at(kScratch, Lay::kPackBlock));
    loadField(at(kScratch2, static_cast<int32_t>(offset)));
    e.jump(next());
    e.bind(called);
    callStep(e, st, p);
    return true;
}
STEP(valpb) { return valueField<1, false, false>(e, st, p); }
STEP(valph) { return valueField<2, false, false>(e, st, p); }
STEP(valpw) { return valueField<4, false, false>(e, st, p); }
STEP(valpi) { return valueField<8, true, false>(e, st, p); }
STEP(valpf) { return valueField<8, true, true>(e, st, p); }
STEP(valps) { return valueField<4, true, true>(e, st, p); }  // (a float32 field, 0.9.50381)

// A field of an item of a list of the class ww_ki's values set (setvpf, setvpi, setvpb: RSetProp's, regions.cpp), the
// value in its register: the item a Ref none deep to it, the list this core's (not shared, the band or frozen) and its
// items never null, here (2026-12-07: `x += dx` in `step` of `for (p in ps) { p.step(...) }`, a C++ call at each write
// before); a frame's place, the band or a list that may hold null by the C++ step. (WW_VALUE_FIELDS_CALLED=1: all by it.)
template <int width, bool isFloat>
bool setValueField(Encoder& e, const Step& st, const EmitPlace& p) {
    const int called = e.label();
    const uint64_t offset = static_cast<uint64_t>(st.slot2);
    static const bool itemsCalled = std::getenv("WW_VALUE_FIELDS_CALLED") != nullptr;
    if (itemsCalled || offset > INT32_MAX - 64) {
        callStep(e, st, p);
        return true;
    }
    e.load32(kScratch, slotAt(st.slot));
    e.aluImm(Enc::Cmp, kScratch, Lay::kKindRef);
    e.jump(NE, local(called));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(called));
    e.cmpByteImm(at(kScratch, Lay::kObjFrozen), 0);
    e.jump(NE, local(called));
    const int own = e.label();
    bandItem(e, st, p, called, own);
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, local(called));
    e.bind(own);
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, local(called));
    e.cmpByteImm(at(kScratch, Lay::kPackStore), Lay::kStoreItems);
    e.jump(NE, local(called));
    e.cmpByteImm(at(kScratch, Lay::kPackNullable), 0);
    e.jump(NE, local(called));
    e.movImm64(kScratch2, st.ki);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPackItemClass));
    e.jump(NE, local(called));
    e.load32(kScratch2, slotAt(st.slot, 4));  // (the item's index)
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPackCount));
    e.jump(AE, local(called));
    e.movqToXmm(xmm(15), kScratch);
    e.load32(kScratch, at(kScratch, Lay::kPackWidth));
    e.imul(kScratch2, kScratch);
    e.movqFromXmm(kScratch, xmm(15));
    e.aluLoad(Enc::Add, kScratch2, at(kScratch, Lay::kPackBlock));
    const Mem m = at(kScratch2, static_cast<int32_t>(offset));
    if (isFloat && width == 4) storeFloat32(e, m, Fn(st, 0));
    else if (isFloat) storeF(e, m, Fn(st, 0));
    else if (width == 8) e.store(m, I(st, 0));
    else e.storeByte(m, I(st, 0));
    e.jump(next());
    e.bind(called);
    callStep(e, st, p);
    return true;
}
// A field of the value mkdest just made in slot ww_slot written (dsti, dstb, dstf: regions.cpp's makeValue), at ww_ki in
// its bytes: in its box, a frame's place or the list's item its Ref says, as steps.cpp's madeBytes, mkdest having checked
// it (2026-12-08: bounce_moved's `return Ball(...)`, five C++ calls a ball, 13% of its time). WW_DST_CALLED=1: the C++ step.
template <int width, bool isFloat>
bool madeField(Encoder& e, const Step& st, const EmitPlace& p) {
    static const bool called = std::getenv("WW_DST_CALLED") != nullptr;
    const int64_t at0 = st.ki;
    if (called || at0 < 0 || at0 > INT32_MAX - 64) {
        callStep(e, st, p);
        return true;
    }
    const int32_t k = static_cast<int32_t>(at0);
    auto put = [&](const Mem& m) {
        if (isFloat && width == 4) storeFloat32(e, m, Fn(st, 0));
        else if (isFloat) storeF(e, m, Fn(st, 0));
        else if (width == 8) e.store(m, I(st, 0));
        else e.storeByte(m, I(st, 0));
    };
    const int notBox = e.label(), item = e.label();
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(notBox));
    put(at(kScratch, Lay::kValueData + k));
    e.jump(next());
    e.bind(notBox);
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
    e.jump(NE, local(item));
    put(at(kScratch, Lay::kPlaceData + k));
    e.jump(next());
    e.bind(item);
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.load32(kScratch2, slotAt(st.slot, 4));  // (the item's index)
    e.movqToXmm(xmm(15), kScratch);
    e.load32(kScratch, at(kScratch, Lay::kPackWidth));
    e.imul(kScratch2, kScratch);
    e.movqFromXmm(kScratch, xmm(15));
    e.aluLoad(Enc::Add, kScratch2, at(kScratch, Lay::kPackBlock));
    put(at(kScratch2, k));
    e.jump(next());
    return true;
}
STEP(dsti) { return madeField<8, false>(e, st, p); }
STEP(dstb) { return madeField<1, false>(e, st, p); }
STEP(dstf) { return madeField<8, true>(e, st, p); }
STEP(dsts) { return madeField<4, true>(e, st, p); }
STEP(setvpf) { return setValueField<8, true>(e, st, p); }
STEP(setvps) { return setValueField<4, true>(e, st, p); }
STEP(setvpi) { return setValueField<8, false>(e, st, p); }
STEP(setvpb) { return setValueField<1, false>(e, st, p); }

// Slot ww_slot2 = a field of any kind, as the VM copies it: kept as its payload alone (its kind in
// the cache's bits 0 and 1), or as a value (not a Ref or unset: the VM's).
STEP(getpv) {
    const int asValue = e.label(), other = otherShapeOf(e, st);
    fieldAt(e, st, p, false, other);
    e.movqFromXmm(kScratch2, xmm(13));
    e.testImm(kScratch2, 0x80);
    e.jump(E, local(asValue));
    e.aluImm(Enc::And, kScratch2, 3);
    e.movqToXmm(xmm(14), kScratch2);
    e.loadsd(xmm(15), at(kScratch));
    e.punpcklqdq(xmm(14), xmm(15));
    e.storeupd(slotAt(st.slot2), xmm(14));
    e.jump(next());
    e.bind(asValue);
    if (st.kf == 0) {  // (else a Ref taken as it is: GET_OWN_REF's, GET_PROP_REF's, 0.9.50277)
        e.cmpByteImm(at(kScratch), Lay::kKindRef);
        e.jump(E, exit());
    }
    e.cmpByteImm(at(kScratch), Lay::kKindUndefined);
    e.jump(E, exit());
    e.loadupd(xmm(14), at(kScratch));
    e.storeupd(slotAt(st.slot2), xmm(14));
    readOtherShape(e, st, p, other);
    return true;
}
// A number written to a field, as the VM's SetProp does at once: kept as its payload alone (its
// kind the field's; set at any time: no bit for whether it is set), or as a value of a field
// declared with no type or that number's type, no other bit in the cache's word; the rest by the
// C++ step, or the VM's.
bool setNumber(Encoder& e, const Step& st, const EmitPlace& p, uint8_t kind, uint8_t typeId) {
    const int slow = e.label(), asValue = e.label();
    fieldAt(e, st, p, true, st.ret != 0 ? slow : -1);  // (of another layout: the C++ step, fieldSet, 0.9.50371)
    e.movqFromXmm(kScratch2, xmm(13));
    e.testImm(kScratch2, 0x80);
    e.jump(E, local(asValue));
    e.testImm(kScratch2, 0x60);
    e.jump(NE, local(slow));
    e.aluImm(Enc::And, kScratch2, 3);
    e.aluImm(Enc::Cmp, kScratch2, kind);
    e.jump(NE, exit());
    if (kind == Lay::kKindFloat) storeF(e, at(kScratch), Fn(st, 0));
    else e.store(at(kScratch), I(st, 0));
    e.jump(next());
    e.bind(asValue);
    e.testImm(kScratch2, 3);
    e.jump(NE, local(slow));
    const int typed = e.label();
    e.shiftImm(Enc::Shr, kScratch2, 8);
    e.aluImm(Enc::And, kScratch2, 0xFF);
    e.jump(E, local(typed));
    e.aluImm(Enc::Cmp, kScratch2, typeId);
    e.jump(E, local(typed));
    e.aluImm(Enc::Cmp, kScratch2, 3);  // (kTypeNumber)
    e.jump(NE, exit());
    e.bind(typed);
    if (kind == Lay::kKindFloat) storeFloatSlot(e, at(kScratch), Fn(st, 0));
    else storeSlot(e, at(kScratch), Lay::kKindInt, I(st, 0));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
STEP(setpi) { return setNumber(e, st, p, Lay::kKindInt, Lay::kTypeIdInt); }
STEP(setpf) { return setNumber(e, st, p, Lay::kKindFloat, Lay::kTypeIdFloat); }
// A value written whole to a field kept as a value with no type (as steps.cpp's setpv).
STEP(setpv) {
    if ((st.ret & 15) == 2) {  // (a field typed a list, a map, bytes or a range, 0.9.50277: steps.cpp's, called)
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();  // (of another layout, or a val: the C++ step, 0.9.50371)
    fieldAt(e, st, p, true, (st.ret & ~int64_t{15}) != 0 ? slow : -1);
    e.movqFromXmm(kScratch2, xmm(13));
    if ((st.ret & 15) == 1) {  // (typed Number, the value an int or a float, 0.9.50277: as steps.cpp's)
        const int plain = e.label(), fine = e.label();
        e.testImm(kScratch2, 0xFFFF);
        e.jump(E, local(plain));
        e.aluImm(Enc::And, kScratch2, 0xFFFF);
        e.aluImm(Enc::Cmp, kScratch2, 0x0300);
        e.jump(NE, local(slow));
        e.cmpByteImm(slotAt(st.slot2), Lay::kKindInt);
        e.jump(E, local(fine));
        e.cmpByteImm(slotAt(st.slot2), Lay::kKindFloat);
        e.jump(NE, exit());
        e.bind(fine);
        e.bind(plain);
    } else {
        e.testImm(kScratch2, 0xFFFF);
        e.jump(NE, exit());
    }
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindRef);
    e.jump(E, exit());
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindUndefined);
    e.jump(E, exit());
    e.loadupd(xmm(14), slotAt(st.slot2));
    e.storeupd(at(kScratch), xmm(14));
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// A field of a class's type written whole, its value's class checked (as steps.cpp's setpc): the value first, then
// the object (r10), its layout and core.
STEP(setpc) {
    const int fine = e.label();
    const uint64_t seen = static_cast<uint64_t>(st.ki);
    if ((st.ret & 1) != 0) {
        e.cmpByteImm(slotAt(st.slot2), Lay::kKindNull);
        e.jump(E, local(fine));
    }
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
    e.jump(NE, exit());
    e.load(kScratch, slotAt(st.slot2, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, exit());
    e.movImm64(kScratch2, st.ret & ~int64_t{1});
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kInstClass));
    e.jump(E, local(fine));
    e.load(kScratch, at(kScratch, Lay::kInstClass));  // (or its parent's)
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kClassSuper));
    e.jump(NE, exit());
    e.bind(fine);
    objectOf(e, st, Lay::kTypeInstance, exit());
    e.movImm64(kScratch2, static_cast<int64_t>(seen >> 32));
    e.aluLoad(Enc::Xor, kScratch2, at(kScratch, Lay::kInstShape));
    e.test32(kScratch2, kScratch2);
    e.jump(NE, exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, exit());
    e.loadupd(xmm(14), slotAt(st.slot2));
    e.storeupd(at(kScratch, static_cast<int32_t>((seen >> 16) & 0xFFFF)), xmm(14));
    return true;
}

// A list or bytes looked at once as a region starts (lookf, lookw; steps.cpp's lookAt): the
// context's words 4k to 4k + 3 (k the step's constant) given its items' address, how many may be
// read, how many changed, and what they are. Here a packed list of ints (floats), none null, and
// bytes; the rest (a List<byte>, narrower items, anything else) by the step's C++.
bool lookList(Encoder& e, const Step& st, const EmitPlace& p, bool floats) {
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    auto h = [&](int w) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + w) * 8); };
    const Mem core = contextAt(p, offsetof(RegionContext, core)), band = contextAt(p, offsetof(RegionContext, band));
    const int slow = e.label(), list = e.label(), same = e.label(), lent = e.label(), done = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(E, local(list));
    if (floats) {
        e.jump(local(slow));
    } else {
        // Bytes: may be changed by its core's own (a Bytes is never frozen).
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeBytes);
        e.jump(NE, local(slow));
        e.load(kScratch2, at(kScratch, Lay::kBytesData));
        e.store(h(0), kScratch2);
        e.load(kScratch2, at(kScratch, Lay::kBytesData + 8));
        e.aluLoad(Enc::Sub, kScratch2, at(kScratch, Lay::kBytesData));
        e.store(h(1), kScratch2);
        e.store(h(2), kScratch2);
        e.storeImm32(h(3), 3);
        e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
        e.aluLoad(Enc::Cmp, kScratch2, core);
        e.jump(E, local(lent));
        e.storeImm32(h(2), 0);
        e.test32(kScratch2, kScratch2);
        e.jump(E, local(lent));
        e.storeImm32(h(1), 0);
        e.jump(local(lent));
    }
    // A packed list of the kind, none null: changed where its core's own and not frozen.
    e.bind(list);
    e.load(kScratch2, at(kScratch, Lay::kListPack));
    e.test(kScratch2, kScratch2);
    e.jump(E, local(slow));
    e.cmpByteImm(at(kScratch2, Lay::kPackStore), floats ? Lay::kStoreFloats : Lay::kStoreInts);
    e.jump(NE, local(slow));
    e.cmpByteImm(at(kScratch2, Lay::kPackNullable), 0);
    e.jump(NE, local(slow));
    e.loadsd(xmm(15), at(kScratch2, Lay::kPackBlock));
    e.storesd(h(0), xmm(15));
    e.loadsd(xmm(15), at(kScratch2, Lay::kPackCount));
    e.storesd(h(1), xmm(15));
    e.storesd(h(2), xmm(15));
    e.storeImm32(h(3), floats ? 2 : 1);
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, core);
    e.jump(E, local(same));
    e.storeImm32(h(2), 0);
    e.test32(kScratch2, kScratch2);
    e.jump(E, local(lent));
    e.storeImm32(h(1), 0);
    e.jump(local(lent));
    e.bind(same);
    e.cmpByteImm(at(kScratch, Lay::kObjFrozen), 0);
    e.jump(E, local(lent));
    e.storeImm32(h(2), 0);
    // The object lent to the section: not read here (its parts are the VM's to check).
    e.bind(lent);
    e.aluLoad(Enc::Cmp, kScratch, band);
    e.jump(NE, local(done));
    e.storeImm32(h(1), 0);
    e.jump(local(done));
    e.bind(slow);
    callStep(e, st, p);
    e.bind(done);
    return true;
}
STEP(lookw) { return lookList(e, st, p, false); }
// A list of values looked at once (part 11): the C++ step's, once as the region starts.
STEP(lookv) {
    callStep(e, st, p);
    return true;
}
// Slot ww_slot2 = item ic of the list of values held as ww_slot: its 16 bytes copied (the index checked against how
// many may be read, unless proven before the loop: part 10).
STEP(hidxv) {
    const Index ix = checked(st, byReg(I(st, 0)));
    indexUnder(e, heldWord(p, st, 1), ix);
    e.load(kScratch, heldWord(p, st, 0));
    e.mov(kScratch2, ix.r);
    e.shiftImm(Enc::Shl, kScratch2, 4);
    e.loadupd(xmm(14), at(kScratch, kScratch2, 1));
    e.storeupd(slotAt(st.slot2), xmm(14));
    return true;
}
STEP(lookf) { return lookList(e, st, p, true); }

// ---- Lists of a value type's items looked at once (part 3) ----

// Through a list of items looked at once (k in ww_slot): ia (fa) = item ic's field, (ww_slot2 &
// 0xFFFFFFFF) bytes into an item (ww_slot2 >> 32) bytes wide; the index checked, nothing else.
enum class Width : uint8_t { B1, B2u, B4u, B8, F8, F4 };
void loadAt(Encoder& e, const Step& st, int to, Width w, const Mem& m) {
    if (w == Width::F8) loadF(e, to, m);
    else if (w == Width::F4) loadFloat32(e, to, m);
    else if (w == Width::B8) e.load(kInts[to], m);
    else if (w == Width::B4u) e.load32(kInts[to], m);
    else if (w == Width::B2u) e.loadWord16(kInts[to], m);
    else e.loadByte(kInts[to], m);
    (void)st;
}
template <Width w>
bool heldItemField(Encoder& e, const Step& st, const EmitPlace& p) {
    const Reg c = I(st, 1);
    const int64_t width = static_cast<int64_t>(static_cast<uint64_t>(st.slot2) >> 32);
    const int64_t offset = static_cast<uint32_t>(st.slot2);
    if (!fits32(width) || offset > INT32_MAX) throw std::runtime_error("native code: an item too wide for an instruction to reach");
    e.lea(kScratch, heldWord(p, st, 0));
    indexUnder(e, at(kScratch, 8), byReg(c));
    e.imulImm(kScratch2, c, static_cast<int32_t>(width));
    e.load(kScratch, at(kScratch));
    loadAt(e, st, st.regs[0], w, at(kScratch, kScratch2, 1, static_cast<int32_t>(offset)));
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
    e.lea(kScratch, heldWord(p, st, 0));
    indexUnder(e, at(kScratch, 8), byReg(c));
    e.lea(kScratch2, at(c, 1));
    indexUnder(e, at(kScratch, 8), byReg(kScratch2));
    e.load(kScratch, at(kScratch));
    const uint8_t scale = w == Width::B8 ? 4 : w == Width::B4u ? 2 : 1;
    loadAt(e, st, st.regs[0], w, at(kScratch, c, scale));
    return true;
}
STEP(hidxp2i) { return heldTwoItems<Width::B8>(e, st, p); }
STEP(hidxp2w) { return heldTwoItems<Width::B4u>(e, st, p); }
STEP(hidxp2h) { return heldTwoItems<Width::B2u>(e, st, p); }
// Slot ww_slot2 = a Ref to item ic (under how many may be read), its kind and index in its
// first word, the list (the fourth word) in its second: each a store of its own, as the VM reads
// them back.
STEP(hiref) {
    const Reg c = I(st, 0);
    e.lea(kScratch, heldWord(p, st, 0));
    indexUnder(e, at(kScratch, 8), byReg(c));
    e.mov(kScratch2, c);
    e.shiftImm(Enc::Shl, kScratch2, 32);
    e.aluImm(Enc::Or, kScratch2, Lay::kKindRef);
    e.store(slotAt(st.slot2), kScratch2);
    e.load(kScratch2, at(kScratch, 24));
    e.store(slotAt(st.slot2, 8), kScratch2);
    return true;
}
// ia (fa) = a field of the value in slot ww_slot: kept in the value itself (a Small value of the
// type numbered ww_slot2 >> 32), or a Ref, none deep, to an item of the list looked at once as k
// (ww_ki); the field (ww_slot2 & 0xFFFF) bytes into an item ((ww_slot2 >> 16) & 0xFFFF) bytes wide.
template <Width w>
bool lookedField(Encoder& e, const Step& st, const EmitPlace& p) {
    const uint64_t what = static_cast<uint64_t>(st.slot2);
    const int32_t offset = static_cast<int32_t>(what & 0xFFFF), itemWidth = static_cast<int32_t>((what >> 16) & 0xFFFF);
    const int bytes = w == Width::B1 ? 1 : w == Width::B2u ? 2 : w == Width::B4u || w == Width::F4 ? 4 : 8;
    if (offset + bytes > 8) {  // (a Small value's field reaching past its 8 bytes: the C++'s reading)
        callStep(e, st, p);
        return true;
    }
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    auto h = [&](int k) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + k) * 8); };
    const int small = e.label(), done = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindSmall);
    e.jump(E, local(small));
    e.load(kScratch, slotAt(st.slot));
    e.mov32(kScratch2, kScratch);
    e.aluImm(Enc::Cmp, kScratch2, Lay::kKindRef);
    e.jump(NE, exit());
    e.load(kScratch2, slotAt(st.slot, 8));
    e.aluLoad(Enc::Cmp, kScratch2, h(3));
    e.jump(NE, exit());
    e.shiftImm(Enc::Shr, kScratch, 32);
    e.aluLoad(Enc::Cmp, kScratch, h(1));
    e.jump(AE, exit());
    e.imulImm(kScratch, kScratch, itemWidth);
    e.aluLoad(Enc::Add, kScratch, h(0));
    loadAt(e, st, st.regs[0], w, at(kScratch, offset));
    e.jump(local(done));
    e.bind(small);
    e.load(kScratch, slotAt(st.slot));
    e.shiftImm(Enc::Shr, kScratch, 32);
    cmpK(e, kScratch, static_cast<int64_t>(what >> 32));
    e.jump(NE, exit());
    loadAt(e, st, st.regs[0], w, slotAt(st.slot, 8 + offset));
    e.bind(done);
    return true;
}
STEP(hvalpb) { return lookedField<Width::B1>(e, st, p); }
STEP(hvalph) { return lookedField<Width::B2u>(e, st, p); }
STEP(hvalpw) { return lookedField<Width::B4u>(e, st, p); }
STEP(hvalpi) { return lookedField<Width::B8>(e, st, p); }
STEP(hvalpf) { return lookedField<Width::F8>(e, st, p); }
STEP(hvalps) { return lookedField<Width::F4>(e, st, p); }

// ---- A step done in C++ (part 3: steps.cpp) ----

// Whether the platform's calls keep int register r, and float register n (its XMM register), as
// they were (Windows x64: rbx, rbp, rdi, rsi, r12 to r15, xmm6 to xmm15; System V: rbx, rbp, r12 to
// r15, no XMM register).
bool keptByCalls(Reg r) {
#if defined(_WIN32)
    return r == rbx || r == rbp || r == rdi || r == rsi || r >= r12;
#else
    return r == rbx || r == rbp || r >= r12;
#endif
}
bool keptByCallsF(int n) {
#if defined(_WIN32)
    return n >= 6;
#else
    (void)n;
    return false;
#endif
}

// The registers laid in the context that the step's function reads or may change: those its name
// gives (its operands and answers: each of the three taken as an int's and a float's, which costs a
// store and a load where it is not) and those the platform's calls do not keep, i9 among them (part
// 4: every register before, 24 stores and 24 loads about a call, which cost the LZW loop 5%); the
// step's function called with the frame and its constants (kept after the region's code); those
// registers read back; then on where the function says: 1 to the step's jump, 2 out, else the next
// step. The arguments as the platform passes them (Windows x64: rcx and rdx; System V: rdi and
// rsi), the call through code.cpp's thunk (callThunk), which makes the room the call wants: the
// region never moves the stack. r12, the frame, both platforms keep.
// (The floats' registers whole only in a region that may hold a Float4 in one, 0.9.50408: a float the function writes, eight bytes, read
// back as sixteen waits till the write is done, which made a million particles drawn a quarter slower.)
void callStep(Encoder& e, const Step& st, const EmitPlace& p) {
    const size_t regs = offsetof(RegionContext, regs);
    auto named = [&](int k) { return st.regs[0] == k || st.regs[1] == k || st.regs[2] == k; };
    auto layI = [&](int k) { return named(k) || !keptByCalls(kInts[k]); };
    auto layF = [&](int k) { return named(k) || !keptByCallsF(k); };
    for (int k = 0; k < kIntRegisterCount; k++)
        if (layI(k)) e.store(contextAt(p, regs + offsetof(StepRegisters, i) + 8 * static_cast<size_t>(k)), kInts[k]);
    for (int k = 0; k < kFloatRegisterCount; k++)
        if (layF(k)) {
            const Mem m = contextAt(p, regs + offsetof(StepRegisters, f) + 16 * static_cast<size_t>(k));
            if (p.wide) e.storeupd(m, fx(k));
            else e.storesd(m, fx(k));
        }
    StepArgs a{};
    a.ki = st.ki;
    a.kf = st.kf;
    a.slot = st.slot;
    a.slot2 = st.slot2;
    a.ret = st.ret;
    a.context = p.contextSlot * 16;
    std::memcpy(a.reg, st.levels, sizeof a.reg);
#if defined(_WIN32)
    constexpr Reg first = rcx, second = rdx;
#else
    constexpr Reg first = rdi, second = rsi;
#endif
    e.mov(first, kBase);
    e.leaK(second, &a, sizeof a);
    e.movRef(rax, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(st.call))});
    e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(callThunk()))});
    e.callReg(kScratch);
    e.mov(kScratch, rax);
    for (int k = 0; k < kIntRegisterCount; k++)
        if (layI(k)) e.load(kInts[k], contextAt(p, regs + offsetof(StepRegisters, i) + 8 * static_cast<size_t>(k)));
    for (int k = 0; k < kFloatRegisterCount; k++)
        if (layF(k)) {
            const Mem m = contextAt(p, regs + offsetof(StepRegisters, f) + 16 * static_cast<size_t>(k));
            if (p.wide) e.loadupd(fx(k), m);
            else e.loadsd(fx(k), m);
        }
    if (st.jump >= 0) {
        e.aluImm(Enc::Cmp, kScratch, 1);
        e.jump(E, region(st.jump));
        e.jump(A, exit());
    } else {
        e.test(kScratch, kScratch);
        e.jump(NE, exit());
    }
}
// An object the region kept in registers, made where it leaves (part 8's mkobjat) in the code itself (emitter
// plan part 11): a block of its size from the thread's pool (its list of free ones, else cut from its chunk), the
// plan's ready object copied into it (16 bytes at a time, from the region's constants), its core, at the head of
// the VM's list of objects, its bytes counted (past the count the VM collects at, the VM's flag set: the region
// leaves at its next safe point, where it collects); slot ww_slot = it. The VM's maker (the C++ step) where the
// pool has none at hand, or the class's shape is not the plan's any more.
STEP(mkobjq) {
    const ObjectPlan& plan = *reinterpret_cast<const ObjectPlan*>(static_cast<intptr_t>(st.ki));
    const size_t bytes = plan.ready.size() * 8;
    if (bytes == 0 || bytes > static_cast<size_t>(Lay::kPoolLargest) || bytes % 16 != 0 || plan.shapeAt == nullptr) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label(), cut = e.label(), have = e.label(), counted = e.label();
    const int32_t freeAt = static_cast<int32_t>(Lay::kPoolFree + (bytes / 16) * 8);
    const int32_t cutAt = Lay::kPoolCut, endAt = Lay::kPoolCutEnd;
    e.movImm(kScratch, static_cast<int64_t>(reinterpret_cast<intptr_t>(plan.shapeAt)));
    e.load32(kScratch, at(kScratch));
    cmpK(e, kScratch, static_cast<int64_t>(plan.shape));
    e.jump(NE, local(slow));
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, pool))));
    e.test(kScratch, kScratch);
    e.jump(E, local(slow));
    e.load(kScratch2, at(kScratch, freeAt));
    e.test(kScratch2, kScratch2);
    e.jump(E, local(cut));
    e.movqToXmm(xmm(15), kScratch2);
    e.load(kScratch2, at(kScratch2));
    e.store(at(kScratch, freeAt), kScratch2);
    e.movqFromXmm(kScratch2, xmm(15));
    e.jump(local(have));
    e.bind(cut);
    e.load(kScratch2, at(kScratch, cutAt));
    e.movqToXmm(xmm(15), kScratch2);
    e.lea(kScratch2, at(kScratch2, static_cast<int32_t>(bytes)));
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, endAt));
    e.jump(A, local(slow));
    e.store(at(kScratch, cutAt), kScratch2);
    e.movqFromXmm(kScratch2, xmm(15));
    e.bind(have);
    e.leaK(kScratch, plan.ready.data(), bytes);
    for (size_t o = 0; o < bytes; o += 16) {
        e.loadupd(xmm(14), at(kScratch, static_cast<int32_t>(o)));
        e.storeupd(at(kScratch2, static_cast<int32_t>(o)), xmm(14));
    }
    e.load(kScratch, contextAt(p, offsetof(RegionContext, core)));
    e.storeByte(at(kScratch2, 16 + plan.coreAt), kScratch);
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, objects))));
    e.load(kScratch, at(kScratch));
    e.store(at(kScratch2, 16 + plan.nextAt), kScratch);
    e.lea(kScratch2, at(kScratch2, 16));
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, objects))));
    e.store(at(kScratch), kScratch2);
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, made))));
    e.aluMemImm(Enc::Add, at(kScratch), static_cast<int32_t>(plan.counted));
    e.load(kScratch, at(kScratch));
    e.movqToXmm(xmm(15), kScratch2);
    e.load(kScratch2, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch2, at(kScratch2, static_cast<int32_t>(offsetof(RegionShared, collectAt))));
    e.aluLoad(Enc::Cmp, kScratch, at(kScratch2));
    e.jump(BE, local(counted));
    e.load(kScratch, contextAt(p, offsetof(RegionContext, attention)));
    e.storeByteImm(at(kScratch), 1);
    e.bind(counted);
    e.movqFromXmm(kScratch2, xmm(15));
    e.storeImm32(slotAt(st.slot), Lay::kKindObj);  // (the kind and its 7 bytes of nothing, then the object: two stores)
    e.store(slotAt(st.slot, 8), kScratch2);
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// Whether a std::vector is three words, its first item's address, its end's and its room's end, as both
// standard libraries ww is built with keep it (part 11.2 adds to a list's values in the code where so).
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
// An object added to a list (part 8's pusho) in the code itself (emitter plan part 11.2): the list in slot ww_slot
// one of values (not packed), its core's outside any parallel section, not frozen, no enum being made; the value in
// slot (ww_slot2 & 0xFFFFFF) an object of a class; the list's values with room for one more: the value copied in,
// their end moved on, its 16 bytes counted as the VM's add counts them; true to slot (ww_slot2 >> 24 & 0xFFFF).
// Anything else the C++ step's (the VM's add; where that will not, the VM's own, no miss: its jump).
STEP(pusho) {
    if (!vectorAsWords()) {
        callStep(e, st, p);
        return true;
    }
    const int64_t value = st.slot2 & 0xFFFFFF, answer = (st.slot2 >> 24) & 0xFFFF;
    const int slow = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(slow));
    e.aluMemImm(Enc::Cmp, at(kScratch, Lay::kListPack), 0);
    e.jump(NE, local(slow));
    e.cmpByteImm(at(kScratch, Lay::kObjCore), 0);
    e.jump(NE, local(slow));
    e.cmpByteImm(at(kScratch, Lay::kObjFrozen), 0);
    e.jump(NE, local(slow));
    e.aluMemImm(Enc::Cmp, contextAt(p, offsetof(RegionContext, core)), 0);
    e.jump(NE, local(slow));
    e.load(kScratch2, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch2, at(kScratch2, static_cast<int32_t>(offsetof(RegionShared, pendingEnums))));
    e.load32(kScratch2, at(kScratch2));
    e.test(kScratch2, kScratch2);
    e.jump(NE, local(slow));
    e.cmpByteImm(slotAt(value), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch2, slotAt(value, 8));
    e.cmpByteImm(at(kScratch2, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kListItems + 8));
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kListItems + 16));
    e.jump(AE, local(slow));
    e.loadupd(xmm(14), slotAt(value));
    e.storeupd(at(kScratch2), xmm(14));
    e.lea(kScratch2, at(kScratch2, 16));
    e.store(at(kScratch, Lay::kListItems + 8), kScratch2);
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, made))));
    e.aluMemImm(Enc::Add, at(kScratch), 16);
    e.storeImm32(slotAt(answer), Lay::kKindBool);
    e.storeImm32(slotAt(answer, 8), 1);
    e.jump(next());
    e.bind(slow);
    callStep(e, st, p);
    return true;
}
// An int's bit counts in its own register (emitter plan part 11.3): POPCNT, LZCNT, TZCNT where the processor has
// them (asked once, as part 4 asks); the C++ step where it does not (WW_CPU=baseline).
STEP(popcnti) {
    if (!processor().popcnt) {
        callStep(e, st, p);
        return true;
    }
    e.popcnt(I(st, 0), I(st, 0));
    return true;
}
STEP(lzcnti) {
    if (!processor().lzcnt) {
        callStep(e, st, p);
        return true;
    }
    e.lzcnt(I(st, 0), I(st, 0));
    return true;
}
STEP(tzcnti) {
    if (!processor().bmi1) {
        callStep(e, st, p);
        return true;
    }
    e.tzcnt(I(st, 0), I(st, 0));
    return true;
}
STEP(called) {
    callStep(e, st, p);
    return true;
}

#include "wide_x64.inc"

#undef STEP
#undef UNUSED

struct Family {
    const char* name;
    StepEmitter emit;
};
// In name order, for the binary search (each family's registers are its C++ step's: steps.cpp).
constexpr Family kFamilies[] = {
    {"absf", absf}, {"absi", absi}, {"addf", addf}, {"addfk", addfk}, {"addfkr", addfkr}, {"addi", addi}, {"addik", addik}, {"addikr", addikr},
    {"addwi", addwi}, {"addwik", addwik}, {"andi", andi}, {"andik", andik}, {"boxb", boxb}, {"boxc", boxc}, {"boxf", boxf}, {"boxi", boxi},
    {"boxm", boxm}, {"boxn", boxn}, {"boxq", boxq}, {"boxs", boxs}, {"ceili", ceili}, {"cellc", cellc}, {"cellk", cellk}, {"cellv", cellv},
    {"chkbyk", chkbyk}, {"chkbyte", chkbyte}, {"chkdivi", chkdivi}, {"chkf", chkf}, {"chkgek", chkgek}, {"chki", chki}, {"chkint", chkint},
    {"chkle", chkle}, {"chklist", chklist}, {"chkshift", chkshift}, {"clsflag", clsflag}, {"clsis", clsis}, {"cmpstr", cmpstr}, {"cmpstrk", cmpstrk},
    {"copyslot", copyslot}, {"count", count}, {"ctxk", ctxk}, {"ctxlf", ctxlf}, {"ctxli", ctxli}, {"ctxsf", ctxsf}, {"ctxsi", ctxsi},
    {"cvtfi", cvtfi}, {"cvtif", cvtif}, {"deci", deci}, {"divf", divf}, {"divfk", divfk}, {"divfkr", divfkr}, {"divi", divi}, {"divik", divik},
    {"dstb", dstb}, {"dstf", dstf}, {"dsti", dsti}, {"dstm", dstm}, {"dstn", dstn}, {"dstq", dstq}, {"dsts", dsts}, {"eqchk", eqchk}, {"eqff", eqff},
    {"eqfk", eqfk}, {"eqii", eqii}, {"eqik", eqik}, {"fitsv", fitsv}, {"floori", floori}, {"geff", geff}, {"gefk", gefk}, {"geii", geii},
    {"geik", geik}, {"getg", getg}, {"getpf", getpf}, {"getpi", getpi}, {"getpv", getpv}, {"getuv", getuv}, {"gtff", gtff}, {"gtfk", gtfk},
    {"gtii", gtii}, {"gtik", gtik}, {"hashstr", hashstr}, {"hchkat", hchkat}, {"hgetpf", hgetpf}, {"hgetpi", hgetpi}, {"hgetpv", hgetpv},
    {"hidxbool", hidxbool}, {"hidxf", hidxf}, {"hidxfk", hidxfk}, {"hidxn16s", hidxn16s}, {"hidxn16u", hidxn16u}, {"hidxn32f", hidxn32f},
    {"hidxn32s", hidxn32s}, {"hidxn32u", hidxn32u}, {"hidxnk16s", hidxnk16s}, {"hidxnk16u", hidxnk16u}, {"hidxnk32f", hidxnk32f},
    {"hidxnk32s", hidxnk32s}, {"hidxnk32u", hidxnk32u}, {"hidxof", hidxof}, {"hidxow", hidxow}, {"hidxp2h", hidxp2h}, {"hidxp2i", hidxp2i},
    {"hidxp2w", hidxp2w}, {"hidxpb", hidxpb}, {"hidxpf", hidxpf}, {"hidxpi", hidxpi}, {"hidxps", hidxps}, {"hidxv", hidxv}, {"hidxv2", hidxv2},
    {"hidxv4", hidxv4}, {"hidxw", hidxw}, {"hidxwk", hidxwk}, {"hiref", hiref}, {"homecopy", homecopy}, {"homelf", homelf}, {"homeli", homeli},
    {"homesf", homesf}, {"homesi", homesi}, {"hpushf", hpushf}, {"hpushi", hpushi}, {"hpushn32f", hpushn32f}, {"hsetbool", hsetbool},
    {"hsetf", hsetf}, {"hsetn32f", hsetn32f}, {"hsetnb16s", hsetnb16s}, {"hsetnb16u", hsetnb16u}, {"hsetnb32s", hsetnb32s}, {"hsetnb32u", hsetnb32u},
    {"hsetni16s", hsetni16s}, {"hsetni16u", hsetni16u}, {"hsetni32s", hsetni32s}, {"hsetni32u", hsetni32u}, {"hsetof", hsetof}, {"hsetv2", hsetv2},
    {"hsetv4", hsetv4}, {"hsetwb", hsetwb}, {"hsetwi", hsetwi}, {"hsizew", hsizew}, {"hvalpb", hvalpb}, {"hvalpf", hvalpf}, {"hvalph", hvalph},
    {"hvalpi", hvalpi}, {"hvalps", hvalps}, {"hvalpw", hvalpw}, {"idxf", idxf}, {"idxfk", idxfk}, {"idxw", idxw}, {"idxwk", idxwk}, {"inci", inci},
    {"inl", inl}, {"inroom", inroom}, {"isent", isent}, {"iskind", iskind}, {"isnull", isnull}, {"iterf", iterf}, {"iteri", iteri}, {"iterv", iterv},
    {"jeqii", jeqii}, {"jeqik", jeqik}, {"jfalse", jfalse}, {"jgeii", jgeii}, {"jgtfk", jgtfk}, {"jlefk", jlefk}, {"jneii", jneii},
    {"jneqff", jneqff}, {"jneqfk", jneqfk}, {"jneqii", jneqii}, {"jneqik", jneqik}, {"jngeff", jngeff}, {"jngefk", jngefk}, {"jngeii", jngeii},
    {"jngeik", jngeik}, {"jngtff", jngtff}, {"jngtfk", jngtfk}, {"jngtii", jngtii}, {"jngtik", jngtik}, {"jninst", jninst}, {"jnleff", jnleff},
    {"jnlefk", jnlefk}, {"jnleii", jnleii}, {"jnleik", jnleik}, {"jnltff", jnltff}, {"jnltfk", jnltfk}, {"jnltii", jnltii}, {"jnltik", jnltik},
    {"jnseen", jnseen}, {"jnval", jnval}, {"jtrue", jtrue}, {"jump", jump}, {"keepl", keepl}, {"leff", leff}, {"lefk", lefk}, {"leii", leii},
    {"leik", leik}, {"loadf", loadf}, {"loadflag", loadflag}, {"loadi", loadi}, {"lookadd", lookadd}, {"lookf", lookf}, {"lookv", lookv},
    {"lookw", lookw}, {"loopback", loopback}, {"loopbackc", loopbackc}, {"loopbackn", loopbackn}, {"loopeqii", loopeqii}, {"loopeqik", loopeqik},
    {"loopgeii", loopgeii}, {"loopgeik", loopgeik}, {"loopgtii", loopgtii}, {"loopgtik", loopgtik}, {"loopleii", loopleii}, {"loopleik", loopleik},
    {"loopltii", loopltii}, {"loopltik", loopltik}, {"loopneii", loopneii}, {"loopneik", loopneik}, {"ltff", ltff}, {"ltfk", ltfk}, {"ltii", ltii},
    {"ltik", ltik}, {"lzcnti", lzcnti}, {"m2bits", m2bits}, {"m4bits", m4bits}, {"maxf", maxf}, {"maxi", maxi}, {"minf", minf}, {"mini", mini},
    {"mkobjq", mkobjq}, {"modi", modi}, {"modik", modik}, {"movf", movf}, {"movi", movi}, {"mulf", mulf}, {"mulfk", mulfk}, {"mulfkr", mulfkr},
    {"muli", muli}, {"mulik", mulik}, {"mulikr", mulikr}, {"ncall", ncall}, {"ncallv", ncallv}, {"negf", negf}, {"negi", negi}, {"nleft", nleft},
    {"noflag", noflag}, {"notflag", notflag}, {"notnull", notnull}, {"nullslot", nullslot}, {"numf", numf}, {"objcls", objcls}, {"ori", ori},
    {"orik", orik}, {"packb", packb}, {"poisonslot", poisonslot}, {"popcnti", popcnti}, {"pushf", pushf}, {"pushi", pushi}, {"pusho", pusho},
    {"rcntae", rcntae}, {"rcntai", rcntai}, {"rcntde", rcntde}, {"rcntdi", rcntdi}, {"rdbw", rdbw}, {"ret", ret}, {"roundi", roundi},
    {"safepoint", safepoint}, {"sameobj", sameobj}, {"setf", setf}, {"setfalse", setfalse}, {"setfk", setfk}, {"setik", setik}, {"setnull", setnull},
    {"setobj", setobj}, {"setpc", setpc}, {"setpf", setpf}, {"setpi", setpi}, {"setpv", setpv}, {"setraw", setraw}, {"settrue", settrue},
    {"setvpb", setvpb}, {"setvpf", setvpf}, {"setvpi", setvpi}, {"setvps", setvps}, {"setwb", setwb}, {"setwi", setwi}, {"shli", shli},
    {"shlik", shlik}, {"shri", shri}, {"shrik", shrik}, {"sizew", sizew}, {"slotk", slotk}, {"sqrtf", sqrtf}, {"storeb", storeb},
    {"storeby", storeby}, {"storef", storef}, {"storei", storei}, {"storew", storew}, {"subf", subf}, {"subfk", subfk}, {"subfkr", subfkr},
    {"subi", subi}, {"subik", subik}, {"subikr", subikr}, {"tof32", tof32}, {"tzcnti", tzcnti}, {"ushr32", ushr32}, {"ushri", ushri},
    {"ushrik", ushrik}, {"v2abs", v2abs}, {"v2add", v2add}, {"v2all", v2all}, {"v2div", v2div}, {"v2eq", v2eq}, {"v2lane", v2lane}, {"v2le", v2le},
    {"v2lt", v2lt}, {"v2max", v2max}, {"v2min", v2min}, {"v2mul", v2mul}, {"v2neg", v2neg}, {"v2sqrt", v2sqrt}, {"v2sub", v2sub}, {"v2sum", v2sum},
    {"v4abs", v4abs}, {"v4add", v4add}, {"v4all", v4all}, {"v4div", v4div}, {"v4eq", v4eq}, {"v4high", v4high}, {"v4lane", v4lane}, {"v4le", v4le},
    {"v4low", v4low}, {"v4lt", v4lt}, {"v4max", v4max}, {"v4min", v4min}, {"v4mul", v4mul}, {"v4neg", v4neg}, {"v4of", v4of}, {"v4sqrt", v4sqrt},
    {"v4sub", v4sub}, {"v4sum", v4sum}, {"valpb", valpb}, {"valpf", valpf}, {"valph", valph}, {"valpi", valpi}, {"valpm", valpm}, {"valpn", valpn},
    {"valpq", valpq}, {"valps", valps}, {"valpw", valpw}, {"vand", vand}, {"vandn", vandn}, {"vcell", vcell}, {"vfirsts", vfirsts},
    {"vlasts", vlasts}, {"vnot", vnot}, {"vor", vor}, {"waddi", waddi}, {"waddik", waddik}, {"wmuli", wmuli}, {"wmulik", wmulik}, {"wsubi", wsubi},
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
    // Its registers, in its name's order, each of the kind its C++ step's is.
    // (ret has no C++ step: what it gives is where the VM goes on, not a way on. It has no registers.)
    const CalledFamily* kinds = calledFamily(family);
    if (kinds == nullptr) {
        if (cut != name.size()) return false;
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
    static constexpr std::string_view kWriters[] = {"addi", "subi", "muli", "addik", "addikr", "subik", "subikr", "mulik", "mulikr", "cvtfi"};
    for (const std::string_view w : kWriters)
        if (w == family) return true;
    return false;
}
int emittedRegisters(std::string_view family) {
    const CalledFamily* f = calledFamily(family);
    return f != nullptr ? f->count : family == "ret" ? 0 : -1;
}

}  // namespace ww::native
