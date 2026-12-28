#include <cmath>
#include <bit>
#include <array>
// The steps native code writes itself on x86-64 (emitter plan parts 2 and 3): each a function
// writing a step's instructions, or its commonest case and a call of the step's C++ (steps.cpp)
// for the rest; a step not here is a call of its C++ alone. The conventions (emitter plan part 4):
// the frame in rbx (0.10.00002: r12 before, which every instruction that names it as an address takes a byte more for, or two); i0 to i11 in
// r13, r14, r15, rdi, rsi, rdx, rcx, r8, r9, r11, rax, r12; a
// comparison's answer in i9; floats f0 to f12 in xmm0 to xmm12, each whole; r10, rbp and xmm13 to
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
#include <utility>

#include "native.h"
#include "layout.h"
#include "x64.h"

namespace ww::native {

namespace {

using namespace x64;
namespace Lay = layout;

constexpr Reg kBase = rbx;  // (kBaseAhead bytes past its first slot, code.cpp's entry())
constexpr int32_t kAhead = kBaseAhead;
constexpr Reg kInts[kIntRegisterCount] = {r13, r14, r15, rdi, rsi, rdx, rcx, r8, r9, r11, rax, r12};
constexpr Reg kFlag = r11;  // i9
constexpr Reg kScratch = r10, kScratch2 = rbp;

Reg I(const Step& st, int k) { return kInts[st.regs[k]]; }

// A slot's place in the frame (its payload 8 bytes on), as the stencils' ww_slotat builds it in.
Mem slotAt(int64_t slot, int part = 0) {
    const int64_t v = slot * 16 + part;
    if (slot < 0 || v > INT32_MAX) throw std::runtime_error("native code: a slot too far for an instruction to reach");
    return at(kBase, static_cast<int32_t>(v - kAhead));
}
// A word of the region's context, laid in the frame past the function's slots.
Mem contextAt(const EmitPlace& p, size_t offset) {
    const int64_t v = p.contextSlot * 16 + static_cast<int64_t>(offset);
    if (p.contextSlot < 0 || v > INT32_MAX) throw std::runtime_error("native code: a region with no room for its context");
    return at(kBase, static_cast<int32_t>(v - kAhead));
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
    // (Both of 32 bits and neither negative, as nearly all are: divided so, a third of the time or less where a processor's 64-bit
    // division is slow, Intel's before 2019: 26 cycles for 42 to 95. 0.10.00002.)
    const int wide = e.label(), done = e.label();
    if (!byK) {
        e.mov(kScratch2, rax);
        e.alu(Encoder::Or, kScratch2, divisor);
        e.shiftImm(Encoder::Shr, kScratch2, 32);
        e.jump(NE, local(wide));
        e.alu32(Encoder::Xor, rdx, rdx);
        e.div32(divisor);
        e.jump(local(done));
        e.bind(wide);
    }
    e.cqo();
    e.idiv(divisor);
    e.bind(done);
    const Reg result = remainder ? rdx : rax;
    if (a != result) e.mov(a, result);
    if (a != rax) e.movqFromXmm(rax, xmm(15));
    if (a != rdx) e.movqFromXmm(rdx, xmm(14));
}

// a = b divided by K, 2 or more (or what is left): by shifts where K is a power of two, by a multiplication otherwise, no division (0.10.00002;
// a 64-bit division takes 42 to 95 cycles on Intel's processors before 2019, 10 to 18 on newer ones). The multiplier and the shift as Hacker's
// Delight finds them (chapter 10, signed). WW_DIVIDE_IDIV=1: by division, as before.
bool dividedByK(Encoder& e, Reg a, Reg b, int64_t k, bool remainder) {
    static const bool off = std::getenv("WW_DIVIDE_IDIV") != nullptr;
    if (off || k < 2) return false;
    if ((k & (k - 1)) == 0) {
        const uint8_t n = static_cast<uint8_t>(std::countr_zero(static_cast<uint64_t>(k)));
        // (What is below 0 rounded up, towards 0.)
        if (k - 1 <= INT32_MAX) {
            e.lea(kScratch, at(b, static_cast<int32_t>(k - 1)));
        } else {
            e.movImm(kScratch, k - 1);
            e.alu(Encoder::Add, kScratch, b);
        }
        e.test(b, b);
        e.cmov(GE, kScratch, b);
        if (!remainder) {
            e.shiftImm(Encoder::Sar, kScratch, n);
            e.mov(a, kScratch);
            return true;
        }
        if (-k >= INT32_MIN) {
            e.aluImm(Encoder::And, kScratch, static_cast<int32_t>(-k));
        } else {
            e.movImm(kScratch2, -k);
            e.alu(Encoder::And, kScratch, kScratch2);
        }
        if (a != b) e.mov(a, b);
        e.alu(Encoder::Sub, a, kScratch);
        return true;
    }
    const uint64_t d = static_cast<uint64_t>(k), two63 = uint64_t{1} << 63, most = two63 - 1 - two63 % d;
    int p = 63;
    uint64_t q1 = two63 / most, r1 = two63 - q1 * most, q2 = two63 / d, r2 = two63 - q2 * d, delta = 0;
    do {
        p++;
        q1 *= 2, r1 *= 2;
        if (r1 >= most) q1++, r1 -= most;
        q2 *= 2, r2 *= 2;
        if (r2 >= d) q2++, r2 -= d;
        delta = d - r2;
    } while (q1 < delta || (q1 == delta && r1 == 0));
    const int64_t by = static_cast<int64_t>(q2 + 1);
    const int shift = p - 64;
    if (a != rax) e.movqToXmm(xmm(15), rax);
    if (a != rdx) e.movqToXmm(xmm(14), rdx);
    e.mov(kScratch, b);
    e.movImm(rax, by);
    e.imulWide(kScratch);
    if (by < 0) e.alu(Encoder::Add, rdx, kScratch);
    if (shift > 0) e.shiftImm(Encoder::Sar, rdx, static_cast<uint8_t>(shift));
    e.mov(kScratch2, kScratch);
    e.shiftImm(Encoder::Shr, kScratch2, 63);
    e.alu(Encoder::Add, kScratch2, rdx);
    if (remainder) {
        if (k <= INT32_MAX) {
            e.imulImm(kScratch2, kScratch2, static_cast<int32_t>(k));
        } else {
            e.movImm(rax, k);
            e.imul(kScratch2, rax);
        }
        e.alu(Encoder::Sub, kScratch, kScratch2);
    }
    if (a != rax) e.movqFromXmm(rax, xmm(15));
    if (a != rdx) e.movqFromXmm(rdx, xmm(14));
    e.mov(a, remainder ? kScratch : kScratch2);
    return true;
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
// Whether the object in r10 is of a type and may be read here (below, by the lists' steps).
void readableHead(Encoder& e, const EmitPlace& p, uint8_t type, const Target& other, const Target& no);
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
            const int boxed = e.label();
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindSmall);
            e.jump(NE, local(boxed));
            e.load(r8, slotAt(c.x[k]));
            e.shiftImm(Enc::Shr, r8, 32);
            e.aluImm(Enc::Cmp, r8, static_cast<int32_t>(c.smalls[k]));
            e.jump(NE, local(slow));
            e.jump(local(fine));
            e.bind(boxed);  // (or in a box of its class)
            if (c.smallOf[k] == nullptr) {
                e.jump(local(slow));
            } else {
                e.cmpByteImm(slotAt(c.x[k]), Lay::kKindObj);
                e.jump(NE, local(slow));
                e.load(r8, slotAt(c.x[k], 8));
                e.cmpByteImm(at(r8, Lay::kObjType), Lay::kTypeValue);
                e.jump(NE, local(slow));
                e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.smallOf[k])));
                e.aluLoad(Enc::Cmp, r9, at(r8, Lay::kPlaceClass));
                e.jump(NE, local(slow));
            }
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
    if (st.proven) {
        if (a == b) {
            e.alu(op, a, c);
        } else if (op == Enc::Add) {
            if (a == c) e.alu(op, a, b);
            else e.lea(a, at(b, c, 1));
        } else if (a != c) {
            e.mov(a, b);
            e.alu(op, a, c);
        } else {
            e.mov(kScratch, b);
            e.alu(op, kScratch, c);
            e.mov(a, kScratch);
        }
        return true;
    }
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
    if (st.proven) {
        if (a != b && a != c) e.mov(a, b);
        e.imul(a, a == c ? b : c);
        return true;
    }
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
// ia = ib / k (or what is left of it), ib known to be from 0 to 2^31 - 1 (Step::proven) and k from 1 to as much: times the least whole number
// not below 2^(31 + l) / k, l the bits k - 1 has, which is at most 2^32, and shifted right by 31 + l (exact for every such ib: that number is
// less than 2^l / 2^(31 + l) of itself too large).
bool dividedSmall(Encoder& e, Reg a, Reg b, int64_t k, bool remainder) {
    if (k < 1 || k > INT32_MAX) return false;
    if ((k & (k - 1)) == 0) {
        if (a != b) e.mov(a, b);
        if (remainder) e.aluImm(Enc::And, a, static_cast<int32_t>(k - 1));
        else if (k > 1) e.shiftImm(Enc::Shr, a, static_cast<uint8_t>(std::countr_zero(static_cast<uint64_t>(k))));
        return true;
    }
    const int bits = 31 + std::bit_width(static_cast<uint64_t>(k - 1));
    const uint64_t by = ((uint64_t{1} << bits) + static_cast<uint64_t>(k) - 1) / static_cast<uint64_t>(k);
    e.movImm(kScratch, static_cast<int64_t>(by));
    e.imul(kScratch, b);
    e.shiftImm(Enc::Shr, kScratch, static_cast<uint8_t>(bits));
    if (!remainder) {
        e.mov(a, kScratch);
        return true;
    }
    e.imulImm(kScratch, kScratch, static_cast<int32_t>(k));
    if (a != b) e.mov(a, b);
    e.alu(Enc::Sub, a, kScratch);
    return true;
}
STEP(divik) {
    (void)p;
    if (st.proven && dividedSmall(e, I(st, 0), I(st, 1), st.ki, false)) return true;
    if (dividedByK(e, I(st, 0), I(st, 1), st.ki, false)) return true;
    if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    divide(e, I(st, 0), noReg, true, st.ki, false);
    return true;
}
STEP(modik) {
    (void)p;
    if (st.proven && dividedSmall(e, I(st, 0), I(st, 1), st.ki, true)) return true;
    if (dividedByK(e, I(st, 0), I(st, 1), st.ki, true)) return true;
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
STEP(wnegi) {
    (void)p;
    if (I(st, 0) != I(st, 1)) e.mov(I(st, 0), I(st, 1));
    e.neg(I(st, 0));
    return true;
}
STEP(pickltk) { (void)p; cmpK(e, I(st, 2), st.ki); e.cmov(L, I(st, 0), I(st, 1)); return true; }
STEP(pickeqk) { (void)p; cmpK(e, I(st, 2), st.ki); e.cmov(E, I(st, 0), I(st, 1)); return true; }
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
    if ((op == Enc::Add || op == Enc::Sub) && a != b && fits32(st.ki) && fits32(-st.ki)) {  // (one instruction, 0.10.00002)
        e.lea(a, at(b, static_cast<int32_t>(op == Enc::Add ? st.ki : -st.ki)));
    } else if (fits32(st.ki)) {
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
    slowPart(e, slow, st, p);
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
    slowPart(e, slow, st, p);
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
    slowPart(e, slow, st, p);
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
    slowPart(e, slow, st, p);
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
    if (!st.based) e.pxor(xmm(14), xmm(14));  // (else nothing is in it still, from the step before)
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
// Where a call's slots and contexts are, said in its CallInfo for the shared way into it: false where said otherwise already.
bool saysWhere(const CallInfo& c, int64_t contextSlot) {
    const int32_t f = c.f * Lay::kValueSize, to = static_cast<int32_t>(c.calleeAt * Lay::kValueSize), context = static_cast<int32_t>(contextSlot * Lay::kValueSize);
    const int32_t callee = static_cast<int32_t>((c.calleeAt + c.calleeContext) * Lay::kValueSize);
    if (c.calleeContextAt == 0) c.fAt = f, c.toAt = to, c.contextAt = context, c.calleeContextAt = callee;
    return c.fAt == f && c.toAt == to && c.contextAt == context && c.calleeContextAt == callee;
}
STEP(ncall) {
    const CallInfo& c = *reinterpret_cast<const CallInfo*>(static_cast<intptr_t>(st.ki));
    const int slow = e.label(), left = e.label(), missed = e.label(), none = e.label();
    const Target onward = ww::native::next();
    const int next = e.label();  // (the next class's call in a chain: 7.3)
    const int other = c.chained ? next : missed;  // (another function or class: a chained call goes on to the next, 7.3)
    const int64_t to = c.calleeAt;  // the callee's frame, in the caller's slots
    auto ctx = [&](size_t offset) { return contextAt(p, offset); };
    auto callee = [&](size_t offset) { return slotAt(to + c.calleeContext, static_cast<int>(offset)); };
    // (By the shared way into a call, Shared::Method, but for the few it does not know: WW_CALLS_WRITTEN_OUT=1, all written out.)
    static const bool writtenOut = std::getenv("WW_CALLS_WRITTEN_OUT") != nullptr;
    const void* const method = !writtenOut && !c.valueClass && !c.byProto && c.staticOf == nullptr && c.makes == nullptr && c.calleeEnd - c.calleeContext == contextSlots() &&
                                       saysWhere(c, p.contextSlot)
                                   ? sharedStep(Shared::Method)
                                   : nullptr;
    const int bad = e.label();
    if (method != nullptr) {
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(&c)));
        e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(method))});
        e.callReg(kScratch);
        e.jump(NE, local(bad));
    }
    // The function the region saw; or for a method, the object an instance of the class the region
    // saw, shared or this core's (as the VM's RInvoke takes it): a miss where not. Then the callee's
    // code: where there is none, a miss where it was taken away for good, else the VM's call.
    if (method != nullptr) {
    } else if (c.valueClass) {
        valueReceiver(e, c, other);  // (a value of the class where it is kept, 2026-12-07)
    } else {
        e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
        e.jump(NE, local(other));
    }
    if (method != nullptr || c.valueClass) {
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
    if (method == nullptr) {
        e.movImm64(rax, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.code)));
        e.load(rax, at(rax));
        e.test(rax, rax);
        e.jump(E, local(none));
    }
    // Each argument in a slot of the kind its parameter's check takes (CHECK_LOCAL's quick way); for an int, a byte
    // too, made an int in the callee's frame below, as CHECK_LOCAL's rare way widens it (VM::widenedByte). (2026-12-07:
    // toww's writeChanged, `vm.onWatchedWrite(idx, oldByte, value)` of `val oldByte = ram[idx]`, the VM's call at
    // every byte written, writeChanged dropped as a callee for it. WW_NCALL_BYTES_AS_BEFORE=1: a byte the VM's call.)
    static const bool bytesAsBefore = std::getenv("WW_NCALL_BYTES_AS_BEFORE") != nullptr;
    std::vector<std::pair<int, int>> widened;  // (an int's argument that is a byte, out of the way: where to, and back)
    for (int k = 0; k < c.argc; k++)
        if (c.kinds[k] == Lay::kKindInt && !bytesAsBefore) {
            const int ok = e.label();
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindInt);
            if (method != nullptr) {
                widened.emplace_back(e.label(), ok);
                e.jump(NE, local(widened.back().first));
                e.bind(ok);
                continue;
            }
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
    // (An object made: mkblank's in the callee's slot 0, or none and the VM's call.)
    if (c.makes != nullptr) {
        e.cmpByteImm(slotAt(to), Lay::kKindObj);
        e.jump(NE, local(slow));
    }
    // By the shared way into a callee (0.10.00002, native.h: Shared::Enter): its checks, and the callee's context filled, but for what the
    // call itself says of its places and its result's below.
    const void* const shared = method != nullptr ? method : c.calleeEnd - c.calleeContext == contextSlots() ? sharedStep(Shared::Enter) : nullptr;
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
    if (method != nullptr) {
    } else if (shared != nullptr) {
        if (c.byProto) {
            e.load(r8, slotAt(c.f, 8));
            e.load(r8, at(r8, Lay::kClosureUpvalues));
        } else {
            e.movImm64(r8, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.upvalues)));
        }
        e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.made)));
        e.lea(kScratch2, ctx(0));
        e.lea(r11, callee(0));
        e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(shared))});
        e.callReg(kScratch);
        e.jump(NE, local(slow));
    } else {
        // Native levels left, room for the callee's frame and context, nothing asked (the poll).
        e.load(rdx, ctx(offsetof(RegionContext, callsLeft)));
        e.test(rdx, rdx);
        e.jump(LE, local(slow));
        e.lea(r8, slotAt(to + c.calleeEnd));
        e.aluLoad(Enc::Cmp, r8, ctx(offsetof(RegionContext, stackEnd)));
        e.jump(A, local(slow));
        e.load(r8, ctx(offsetof(RegionContext, attention)));
        e.cmpByteImm(at(r8), 0);
        e.jump(NE, local(slow));
    }
    // The function and the arguments, each copied whole (R_CALL_PUT).
    // (Of a call that makes an object, 0.9.50277: the object mkblank made in the callee's slot 0, as VM::construct puts it there; null
    // there where it made none, the VM's call.)
    if (c.makes == nullptr && method == nullptr) {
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
    if (shared == nullptr) {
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
        e.store(callee(offsetof(RegionContext, linked)), r9);
    }
    // Its places (0.9.50277): its first, place 0, the last of its run (place k k strides down, as VM::placeOf finds them), and where a
    // callee of its own starts past them; none, none (and the caller's placesNext, copied with the shared words, passed on).
    if (c.placeCount > 0) {
        e.load(r8, ctx(offsetof(RegionContext, placesNext)));
        e.lea(r9, at(r8, (c.placeCount - 1) * Lay::kPlaceStride));
        e.store(callee(offsetof(RegionContext, places)), r9);
        e.lea(r9, at(r8, c.placeCount * Lay::kPlaceStride));
        e.store(callee(offsetof(RegionContext, placesNext)), r9);
        e.alu32(Enc::Xor, r9, r9);
    } else if (shared == nullptr) {
        e.store(callee(offsetof(RegionContext, places)), r9);
    }
    // Where its result is made: the caller's, right after a WITH_FRAME_DESTINATION left out (CallInfo::passesDest), else none.
    if (c.destSlot >= 0) e.lea(r9, slotAt(c.destSlot));  // (right after a WITH_DESTINATION_AT: the place in that slot, CallInfo::destSlot)
    else if (c.passesDest) e.load(r9, ctx(offsetof(RegionContext, dest)));
    else if (c.keptDest != nullptr) e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.keptDest)));  // (an undefined Value)
    if (shared == nullptr || c.destSlot >= 0 || c.passesDest || c.keptDest != nullptr) e.store(callee(offsetof(RegionContext, dest)), r9);
    if (shared == nullptr) {
        e.dec(rdx);
        e.store(callee(offsetof(RegionContext, callsLeft)), rdx);
    }
    // Called, its frame's slots in the frame register.
    e.lea(kBase, at(kBase, static_cast<int32_t>(to * Lay::kValueSize)));
    if (const void* const go = method != nullptr && c.keptDest == nullptr && !c.passesDest && c.destSlot < 0 ? sharedStep(Shared::Go) : nullptr; go != nullptr) {
        e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(go))});
        e.callReg(kScratch);
        e.lea(kBase, at(kBase, -static_cast<int32_t>(to * Lay::kValueSize)));  // (the flags as they were)
        e.jump(NE, local(left));
    } else {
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
    }
    e.storeupd(slotAt(c.s), xmm(14));
    if (c.a != c.s) e.storeupd(slotAt(c.a), xmm(14));
    // (Of a call that made an object, 0.9.50277: the object made no longer being made, as RETURN_INIT leaves it; the one in the callee's
    // slot 0, which its code never writes.)
    if (c.makes != nullptr) {
        e.load(r8, slotAt(to, 8));
        e.storeByteImm(at(r8, Lay::kInstConstructing), 0);
    }
    e.jump(region(st.jump));
    // The rest, seldom come to, out of the way (0.10.00002). In a chain the next class's call follows.
    e.bind(next);
    e.jump(onward);
    e.cold();
    if (method != nullptr) {
        e.bind(bad);
        e.aluImm(Enc::Cmp, kScratch, 2);
        e.jump(E, local(none));
        e.jump(A, local(slow));
        e.jump(local(other));
        for (size_t k = 0, n = 0; k < static_cast<size_t>(c.argc) && n < widened.size(); k++) {
            if (c.kinds[k] != Lay::kKindInt) continue;
            e.bind(widened[n].first);
            e.cmpByteImm(slotAt(c.x[k]), Lay::kKindByte);
            e.jump(NE, local(slow));
            e.jump(local(widened[n].second));
            n++;
        }
    }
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
    e.jump(c.chained && st.exit >= 0 ? exit() : onward);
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
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, linked))), r9);
    if (c.destSlot >= 0) e.lea(r9, slotAt(c.destSlot));  // (as ncall's)
    else if (c.passesDest) e.load(r9, ctx(offsetof(RegionContext, dest)));
    else if (c.keptDest != nullptr) e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.keptDest)));
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, dest))), r9);
    e.dec(rdx);
    e.store(at(r10, static_cast<int32_t>(offsetof(RegionContext, callsLeft))), rdx);
    e.lea(kBase, at(kBase, static_cast<int32_t>(to * Lay::kValueSize)));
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
        e.movImm64(rcx, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.staticOf != nullptr ? c.staticOf : c.closure)));  // (a static's class: 0.10.00031)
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
        if (c.staticOf != nullptr) {  // (a static's: the function itself, not its class, as ncall's)
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
            e.store(slotAt(to, 8), r9);
        }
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
        if (c.staticOf != nullptr) {
            e.movImm64(r9, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.closure)));
            e.store(slotAt(c.calleeAt, 8), r9);
        }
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
    e.cmpByteImm(slotAt(c.f), Lay::kKindObj);
    e.jump(NE, region(st.jump));
    e.load(kScratch, slotAt(c.f, 8));
    readableHead(e, p, Lay::kTypeInstance, region(st.jump), region(st.jump));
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
        e.movImm64(kScratch2, static_cast<int64_t>(reinterpret_cast<intptr_t>(c.staticOf != nullptr ? c.staticOf : c.closure)));
        e.alu(Enc::Cmp, kScratch2, kScratch);
        e.jump(NE, region(st.jump));
        return true;
    }
    readableHead(e, p, Lay::kTypeInstance, region(st.jump), region(st.jump));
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
// A way out at a place another region of the function has a way in at: on into that one, no VM between, where the cell (ww_ki, a
// FunctionProto::NativeLinkCell's word) says which (0.10.00002); else the `ret` after it. Not while the VM is asked for, so that a loop of
// regions, each the way out of another, is left as any is. What VM::nativeEnter does for a region it goes into, done here: its context's
// lists and held fields nothing where it looks at any, and one that counts what it runs counted, out to the VM where that is to look.
// (The cell's word read, NativeLink::word(), its code's address left in rax: `out` where there is none, the VM is asked for, or one that counts is to be looked at.
// `context`: a word of the region's context. rcx, rdx, r8, r9, xmm14 gone.)
template <class Context>
void followLink(Encoder& e, Context context, int out) {
    const int counts = e.label(), counted = e.label(), done = e.label();
    e.load(rax, at(r9));
    e.test(rax, rax);
    e.jump(E, local(out));
    e.load(r8, context(offsetof(RegionContext, attention)));
    e.cmpByteImm(at(r8), 0);
    e.jump(NE, local(out));
    e.testImm(rax, static_cast<int32_t>(NativeLink::kCounts));
    e.jump(NE, local(counts));
    e.bind(counted);
    e.store(context(offsetof(RegionContext, linked)), rax);
    e.testImm(rax, static_cast<int32_t>(NativeLink::kClears));
    e.jump(E, local(done));
    e.xorpd(xmm(14), xmm(14));
    for (size_t k = 0; k < sizeof(RegionContext::heldAt); k += 16) e.storeupd(context(offsetof(RegionContext, heldAt) + k), xmm(14));
    e.jump(local(done));
    e.bind(counts);
    const auto rest = [](size_t o) { return at(r8, static_cast<int32_t>(o)); };
    e.load(r9, at(r9, 8));  // (the link itself: of the same code, else set anew in between)
    e.test(r9, r9);
    e.jump(E, local(out));
    e.mov(rcx, rax);
    e.shiftImm(Enc::Shr, rcx, NativeLink::kCodeAt);
    e.aluLoad(Enc::Cmp, rcx, at(r9, static_cast<int32_t>(offsetof(NativeLink, code))));
    e.jump(NE, local(out));
    e.load(r8, at(r9, static_cast<int32_t>(offsetof(NativeLink, how))));
    e.aluImm(Enc::And, r8, -static_cast<int32_t>(NativeLink::kHow) - 1);
    e.load(rdx, rest(offsetof(NativeLinkRest, asks)));
    e.aluMemImm(Enc::Cmp, at(rdx), 2);
    e.jump(E, local(out));
    e.load(rdx, rest(offsetof(NativeLinkRest, entries)));
    e.load(rcx, at(rdx));
    e.inc(rcx);
    e.load(r8, rest(offsetof(NativeLinkRest, entriesNext)));
    e.aluLoad(Enc::Cmp, rcx, at(r8));
    e.jump(AE, local(out));
    e.store(at(rdx), rcx);
    e.jump(local(counted));
    e.bind(done);
    e.shiftImm(Enc::Shr, rax, NativeLink::kCodeAt);
}
STEP(link) {
    if (const void* const shared = sharedStep(Shared::Link)) {
        const int none = e.label();
        if (st.ret != 0) e.movImm64(rdx, st.ret);
        else e.alu32(Enc::Xor, rdx, rdx);
        e.movImm64(r9, st.ki);
        e.lea(kScratch2, contextAt(p, 0));
        e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(shared))});
        e.callReg(kScratch);
        e.test(rax, rax);
        e.jump(E, local(none));
        e.jumpReg(rax);
        e.bind(none);
        return true;
    }
    const int out = e.label();
    if (st.ret != 0) {  // (this region's own ask to be made again)
        e.movImm64(rcx, st.ret);
        e.aluMemImm(Enc::Cmp, at(rcx), 2);
        e.jump(E, local(out));
    }
    e.movImm64(r9, st.ki);
    followLink(e, [&](size_t o) { return contextAt(p, o); }, out);
    e.jumpReg(rax);
    e.bind(out);
    return true;
}
STEP(ret) {
    (void)p;
    e.movImm(rax, st.ret);
    e.ret();
    return false;
}

// ---- Floats (part 3; whole registers since part 4) ----

// Float register n: the whole XMM register n (f0 to f12 in xmm0 to xmm12; xmm13 to xmm15 a step's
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
    } else if (c == a && commutes(op) && !e.given(vc)) {  // b op c = c op b
        e.sd(op, ra, vb);
    } else if (c != a) {
        e.movapd(ra, vb);
        e.sd(op, ra, vc);
    } else if (e.first(vb)) {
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
    if (e.first(xmm(15))) {
        e.sd(op, fx(a), vb);
        return true;
    }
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
// fa = the flag ? fb : fa, with no jump (0.10.00058): the bits they differ in, all or none of them.
STEP(pickf) {
    (void)p;
    e.mov(kScratch, kFlag);
    e.neg(kScratch);  // (a borrow where it is not 0)
    e.alu(Encoder::Sbb, kScratch, kScratch);
    e.movqToXmm(xmm(15), kScratch);
    e.movapd(xmm(14), F(st, 0));
    e.xorpd(xmm(14), F(st, 1));
    e.andpd(xmm(14), xmm(15));
    e.xorpd(F(st, 0), xmm(14));
    return true;
}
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
// fa = fb % k, as fmod gives it. Where k is a power of 2, of 1 or more, by the quotient cut toward 0, all of it exact (0 with fb's sign);
// else, or where that is past what an int holds, the C++.
STEP(modfk) {
    int power = 0;
    const double k = std::fabs(st.kf);
    if (!(k >= 1.0 && k <= 0x1p1000) || std::frexp(k, &power) != 0.5) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    const Xmm b = F(st, 1);
    e.movapd(xmm(15), b);
    e.sdK(Enc::MulF, xmm(15), 1.0 / k);
    e.cvttsd2si(kScratch, xmm(15));
    e.aluImm(Enc::Cmp, kScratch, 1);
    e.jump(O, local(slow));
    e.xorpd(xmm(14), xmm(14));
    e.cvtsi2sd(xmm(14), kScratch);
    e.sdK(Enc::MulF, xmm(14), k);
    e.movapd(xmm(13), b);
    e.movapd(xmm(15), b);
    e.sd(Enc::SubF, xmm(13), xmm(14));
    e.andpdK(xmm(15), kSignBit);
    e.andpdK(xmm(13), kAllButSign);
    e.xorpd(xmm(13), xmm(15));
    e.movapd(F(st, 0), xmm(13));
    slowPart(e, slow, st, p);
    return true;
}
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
    e.loadsdK(xmm(14), -0.5);
    e.ucomisd(xmm(14), xmm(13));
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
// Where it holds (0.10.00002).
template <FCmp c>
bool jumpOnFF(Encoder& e, const Step& st) {
    const Xmm va = F(st, 0), vb = F(st, 1);
    jumpOnFloats(e, c, compareFloats(e, c, va, vb), true, st.jump);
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

// Two slots of an int or a float each, one of them a float (steps.cpp's eitherf).
STEP(eitherf) {
    (void)p;
    const int other = e.label(), done = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindFloat);
    e.jump(NE, local(other));
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindFloat);
    e.jump(E, local(done));
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindInt);
    e.jump(NE, exit());
    e.jump(local(done));
    e.bind(other);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindInt);
    e.jump(NE, exit());
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindFloat);
    e.jump(NE, exit());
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
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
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
    indexUnder(e, heldWord(p, st, 1), ix);
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    if (st.slot2 == kIntsAlone) {
        e.load(I(st, 0), itemAt(e, kScratch, ix, 8));
        return true;
    }
    const int bytes = e.label(), done = e.label();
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
        e.lea(kScratch2, at(r, static_cast<int32_t>(st.ki)));
        e.aluLoad(Enc::Cmp, kScratch2, heldWord(p, st, word));
    }
    e.jump(AE, exit());
}
// Leaving unless r + ww_ki is under what the List<float32> looked at once as ww_slot has (native.h, RegionContext::lists): `word` 0 how many
// may be read, 1 changed, 2 and 3 where the first of four may be.
Mem singleWord(const EmitPlace& p, const Step& st, int w) {
    if (st.slot < 0 || st.slot >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>((kRegionLists + st.slot) * 4 + w) * 8);
}
void checkSingles(Encoder& e, const Step& st, const EmitPlace& p, Reg r, int word) {
    if (st.ki == 0) {
        e.aluLoad(Enc::Cmp, r, singleWord(p, st, word));
    } else {
        e.lea(kScratch2, at(r, static_cast<int32_t>(st.ki)));  // (kScratch left as it is: Step::based)
        e.aluLoad(Enc::Cmp, kScratch2, singleWord(p, st, word));
    }
    e.jump(AE, exit());
}
Mem itemPast(const Step& st, Reg from, Reg r, int width) {
    if (st.ki < -(int64_t{1} << 27) || st.ki > (int64_t{1} << 27)) throw std::runtime_error("native code: an item's constant past its address's reach");
    return at(from, r, static_cast<uint8_t>(width), static_cast<int32_t>(st.ki * width));
}
bool heldFloatAt(Encoder& e, const Step& st, const EmitPlace& p, bool set) {
    const Mem m = itemPast(st, kScratch, I(st, 1), 8);
    if (!st.proven) checkAt(e, st, p, I(st, 1), set ? 2 : 1);
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    if (set) storeF(e, m, Fn(st, 0));
    else loadF(e, Fn(st, 0), m);
    return true;
}
// The same in a List<float32> (0.10.00002).
void loadFloat32(Encoder& e, int n, const Mem& m);
void storeFloat32(Encoder& e, const Mem& m, int n);
bool heldFloat32At(Encoder& e, const Step& st, const EmitPlace& p, bool set) {
    const Mem m = itemPast(st, kScratch, I(st, 1), 4);
    if (!st.proven) checkSingles(e, st, p, I(st, 1), set ? 1 : 0);
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    if (set) storeFloat32(e, m, Fn(st, 0));
    else loadFloat32(e, Fn(st, 0), m);
    return true;
}
STEP(hidxos) { return heldFloat32At(e, st, p, false); }
STEP(hsetos) { return heldFloat32At(e, st, p, true); }
STEP(hidxof) { return heldFloatAt(e, st, p, false); }
STEP(hsetof) { return heldFloatAt(e, st, p, true); }
// The same in a List<int32> (0.10.00002): one set to more than it holds is the VM's, which says so, whatever proved its place.
void fitsInt32(Encoder& e, Reg r);
STEP(hidxo32) {
    const Mem m = itemPast(st, kScratch, I(st, 1), 4);
    if (!st.proven) checkSingles(e, st, p, I(st, 1), 0);
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    e.loadSDword(I(st, 0), m);
    return true;
}
STEP(hseto32) {
    const Mem m = itemPast(st, kScratch, I(st, 1), 4);
    if (!st.proven) checkSingles(e, st, p, I(st, 1), 1);
    fitsInt32(e, I(st, 0));
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    e.store32(m, I(st, 0));
    return true;
}
STEP(hidxow) {
    const Mem whole = itemPast(st, kScratch, I(st, 1), 8), byte = itemPast(st, kScratch, I(st, 1), 1);
    if (!st.proven) checkAt(e, st, p, I(st, 1), 1);
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    if (st.slot2 == kIntsAlone) {
        e.load(I(st, 0), whole);
        return true;
    }
    const int bytes = e.label(), done = e.label();
    e.aluMemImm(Enc::Cmp, heldWord(p, st, 3), 3);
    e.jump(E, local(bytes));
    e.load(I(st, 0), whole);
    e.jump(local(done));
    e.bind(bytes);
    e.loadByte(I(st, 0), byte);
    e.bind(done);
    return true;
}
// The other way: into ints of eight bytes alone (kIntsAlone).
STEP(hsetow) {
    const Mem whole = itemPast(st, kScratch, I(st, 1), 8);
    if (!st.proven) checkAt(e, st, p, I(st, 1), 2);
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    e.store(whole, I(st, 0));
    return true;
}
STEP(hchkat) {
    itemPast(st, kScratch, I(st, 0), 8);
    if (st.slot2 > 2) {  // (a List<float32>'s: 3 how many may be read, 4 changed, 5 and 6 where the first of four may be)
        checkSingles(e, st, p, I(st, 0), static_cast<int>(st.slot2) - 3);
        return true;
    }
    checkAt(e, st, p, I(st, 0), static_cast<int>(st.slot2));
    return true;
}
// Leaving unless four indexes and all up to K past each are within the list's items: at once where all four or-ed together are, none of them being
// more than that or below 0 then; else, as they may be yet, each by itself.
STEP(hchkall) {
    const int each = e.label();
    const auto word = [&] { return st.slot2 > 2 ? singleWord(p, st, static_cast<int>(st.slot2) - 3) : heldWord(p, st, static_cast<int>(st.slot2)); };
    e.mov(kScratch2, I(st, 0));
    for (int k = 1; k < 4; k++) e.alu(Enc::Or, kScratch2, I(st, k));
    e.jump(S, local(each));  // (one is below 0: K past it might not be)
    e.aluImm(Enc::Add, kScratch2, static_cast<int32_t>(st.ki));
    e.aluLoad(Enc::Cmp, kScratch2, word());
    e.jump(AE, local(each));
    e.later([&e, &st, each, word] {
        e.bind(each);
        for (int k = 0; k < 4; k++) {
            e.test(I(st, k), I(st, k));
            e.jump(S, exit());
            e.lea(kScratch2, at(I(st, k), static_cast<int32_t>(st.ki)));
            e.aluLoad(Enc::Cmp, kScratch2, word());
            e.jump(AE, exit());
        }
        e.jump(next());
    });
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
    if (st.slot2 == kIntsAlone) {
        indexUnder(e, heldWord(p, st, 2), ix);
        if (!st.based) e.load(kScratch, heldWord(p, st, 0));
        e.store(itemAt(e, kScratch, ix, 8), a);
        return true;
    }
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
    indexUnder(e, singleWord(p, st, set ? 1 : 0), ix);
    e.load(kScratch, heldWord(p, st, 0));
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
// To `other` where the object in r10 is not of `type`, to `no` where another core's. Its type, its core, whether it is frozen and whether a
// worker's compared at once (0.10.00002, value.h: Obj): one of no core's, neither frozen nor a worker's, as nearly every one is; the rest
// told apart out of the way. (Three jumps, and a third of a field read's bytes, before.)
void readableHead(Encoder& e, const EmitPlace& p, uint8_t type, const Target& other, const Target& no) {
    static_assert(Lay::kObjCore == Lay::kObjType + 1 && Lay::kObjFrozen == Lay::kObjType + 2 && Lay::kObjOutside == Lay::kObjType + 3);
    const int rare = e.label(), fine = e.label();
    e.cmp32MemImm(at(kScratch, Lay::kObjType), type);
    e.jump(NE, local(rare));
    e.bind(fine);
    const Mem core = contextAt(p, offsetof(RegionContext, core));
    e.later([&e, rare, fine, type, other, no, core] {
        e.bind(rare);
        e.cmpByteImm(at(kScratch, Lay::kObjType), type);
        e.jump(NE, other);
        e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
        e.test32(kScratch2, kScratch2);
        e.jump(E, local(fine));
        e.aluLoad(Enc::Cmp, kScratch2, core);
        e.jump(E, local(fine));
        e.jump(no);
    });
}
// r10 = the list in slot ww_slot, which may be read here (not the one lent to the section, nor another core's: to `no`); to `other` where
// it holds no list.
void readableList(Encoder& e, const Step& st, const EmitPlace& p, const Target& other, const Target& no) {
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, other);
    e.load(kScratch, slotAt(st.slot, 8));
    readableHead(e, p, Lay::kTypeList, other, no);
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(E, no);
}
// r10 = the list in slot ww_slot, which may be changed here (its core's own, not frozen: RegionContext::ownList); else to `no`.
void ownList(Encoder& e, const Step& st, const EmitPlace& p, const Target& no) {
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, no);
    e.load(kScratch, slotAt(st.slot, 8));
    e.load32(kScratch2, at(kScratch, Lay::kObjType));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, ownList)));
    e.jump(NE, no);
}
// A call of a built-in done in C++, but a list's clear() (0.10.00002): its count nothing and its items' end their start, as VM::listClear leaves
// them, where this core may change it. Most lists cleared so are empty already or hold numbers, and the way through C++ is a page of code
// and data nothing else in a loop needs. WW_LIST_CLEAR_CALLED=1: called, as before.
STEP(callnat) {
    const NativeStaticCall& c = *reinterpret_cast<const NativeStaticCall*>(static_cast<intptr_t>(st.ret));
    static const bool called = std::getenv("WW_LIST_CLEAR_CALLED") != nullptr;
    if (!c.clears || called) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label(), values = e.label(), done = e.label();
    Step list = st;
    list.slot = st.slot + c.receiver;
    ownList(e, list, p, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kListPack));
    e.test(kScratch2, kScratch2);
    e.jump(E, local(values));
    e.storeImm32(at(kScratch2, Lay::kPackCount), 0);
    e.load(kScratch, at(kScratch2, Lay::kPackBlock));
    e.store(at(kScratch2, Lay::kPackBlock + 8), kScratch);
    e.jump(local(done));
    e.bind(values);
    e.load(kScratch2, at(kScratch, Lay::kListItems));
    e.store(at(kScratch, Lay::kListItems + 8), kScratch2);
    e.bind(done);
    e.xorpd(xmm(14), xmm(14));
    e.storeupd(slotAt(st.slot + c.result), xmm(14));
    slowPart(e, slow, st, p);
    return true;
}
// A list added to looked at once (as steps.cpp's): its pack, where it is packed as ww_slot2 says, none null, and this core may change it;
// else the C++ step, which says there is none.
STEP(lookadd) {
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    const auto h = [&](int w) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + w) * 8); };
    const int slow = e.label();
    ownList(e, st, p, local(slow));
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(E, local(slow));
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, local(slow));
    // (Its store, whether nullable, what its narrow items are and nothing: four bytes at once.)
    const int32_t head = st.slot2 == Lay::kStoreNarrow ? Lay::kStoreNarrow | Lay::kNarrowFloat32 << 16 : static_cast<int32_t>(st.slot2 & 0xFF);
    e.cmp32MemImm(at(kScratch, Lay::kPackStore), head);
    e.jump(NE, local(slow));
    e.xorpd(xmm(14), xmm(14));
    e.store(h(0), kScratch);
    e.storesd(h(1), xmm(14));
    e.storeupd(h(2), xmm(14));
    slowPart(e, slow, st, p);
    return true;
}
// Where a callee's places start, found once a region's frame (as steps.cpp's).
STEP(plcnext) {
    const int slow = e.label();
    e.aluMemImm(Enc::Cmp, contextAt(p, offsetof(RegionContext, placesNext)), 0);
    e.jump(E, local(slow));
    slowPart(e, slow, st, p);
    return true;
}
// A value made in its place of the frame (as steps.cpp's), its fields written next: the class, no type of its own, and nothing in it.
STEP(plcat) {
    const int slow = e.label();
    e.load(kScratch, contextAt(p, offsetof(RegionContext, places)));
    e.test(kScratch, kScratch);
    e.jump(E, local(slow));
    if (st.ret != 0) e.lea(kScratch, at(kScratch, static_cast<int32_t>(-st.ret * Lay::kPlaceStride)));
    e.movImm(kScratch2, st.ki);
    e.store(at(kScratch, Lay::kPlaceClass), kScratch2);
    e.xorpd(xmm(14), xmm(14));
    e.storesd(at(kScratch, Lay::kPlaceType), xmm(14));
    static_assert(Lay::kPlaceBytes % 16 == 0);
    for (int k = 0; k < Lay::kPlaceBytes; k += 16) e.storeupd(at(kScratch, Lay::kPlaceData + k), xmm(14));
    storeSlot(e, slotAt(st.slot), Lay::kKindRef, kScratch);
    slowPart(e, slow, st, p);
    return true;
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
// (Whether the pack in r10 is of the kind, none of its items null: what it holds, whether any may be null and which narrow items, at once.
// Of kStoreNarrow: 32-bit floats.)
void packHead(Encoder& e, uint8_t store, uint8_t narrow = Lay::kNarrowFloat32) {
    static_assert(Lay::kPackStore == 0 && Lay::kPackNullable == 1 && Lay::kPackNarrow == 2);
    e.cmp32MemImm(at(kScratch, Lay::kPackStore), store | (store == Lay::kStoreNarrow ? narrow << 16 : 0));
}
void packOf(Encoder& e, uint8_t store, const Target& no) {
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, no);
    packHead(e, store);
    e.jump(NE, no);
}

// r10 = the items' address of the List<float32> whose pack r10 has, item `ix` in it; else to `no` (0.9.50381).
void float32Items(Encoder& e, const Index& ix, const Target& no) {
    packHead(e, Lay::kStoreNarrow);
    e.jump(NE, no);
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
}
// fa = float item ic (or K) of a packed list of floats or 32-bit floats, none null; anything else the VM's.
bool listFloat(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    const int narrow = e.label();
    readableList(e, st, p, exit(), exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, exit());
    packHead(e, Lay::kStoreFloats);
    e.jump(NE, local(narrow));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    loadF(e, Fn(st, 0), itemAt(e, kScratch, ix, 8));
    e.jump(next());
    e.bind(narrow);
    float32Items(e, ix, exit());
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
    ownList(e, st, p, exit());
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
    float32Items(e, ix, local(slow));
    storeFloat32(e, itemAt(e, kScratch, ix, 4), Fn(st, 0));
    slowPart(e, slow, st, p);
    return true;
}
// Out of the way, at `other`, the pack in r10 (or 0) not one of ints: r10 = a List<int32>'s items' address, item `ix` in it (0.10.00002, the C++ step's
// before); else to `slow`.
void int32Items(Encoder& e, const Index& ix, const Target& slow) {
    e.test(kScratch, kScratch);
    e.jump(E, slow);
    e.cmp32MemImm(at(kScratch, Lay::kPackStore), Lay::kStoreNarrow | Lay::kNarrowInt32 << 16);
    e.jump(NE, slow);
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
}
// Leaving unless `r` is one of 32 bits.
void fitsInt32(Encoder& e, Reg r) {
    e.mov(kScratch2, r);
    e.shiftImm(Enc::Shl, kScratch2, 32);
    e.shiftImm(Enc::Sar, kScratch2, 32);
    e.alu(Enc::Cmp, kScratch2, r);
    e.jump(NE, exit());
}
// ia = whole number item ic (or K): a packed list of ints or of 32-bit ones, none null, here; bytes, a List<byte>,
// a list of other narrow whole numbers by the C++ step.
bool listWhole(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    const int slow = e.label();
    const int other = e.label();
    e.later([&e, &st, ix, other, slow] {
        e.bind(other);
        int32Items(e, ix, local(slow));
        e.loadSDword(I(st, 0), itemAt(e, kScratch, ix, 4));
        e.jump(next());
    });
    readableList(e, st, p, local(slow), exit());
    packOf(e, Lay::kStoreInts, local(other));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.load(I(st, 0), itemAt(e, kScratch, ix, 8));
    slowPart(e, slow, st, p);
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
    if (width == 4) {
        if (sign) {
            fitsInt32(e, v);
        } else {
            e.mov32(kScratch, v);
            e.alu(Enc::Cmp, kScratch, v);
            e.jump(NE, exit());
        }
    } else if (width == 2) {
        e.lea(kScratch, at(v, sign ? 32768 : 0));
        e.aluImm(Enc::Cmp, kScratch, 65535);
        e.jump(A, exit());
    }
    objectOf(e, st, Lay::kTypeBytes, exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, exit());
    e.load(kScratch2, at(kScratch, Lay::kBytesData + 8));
    e.load(kScratch, at(kScratch, Lay::kBytesData));
    e.alu(Enc::Sub, kScratch2, kScratch);
    e.test(ix, ix);
    e.jump(S, exit());
    e.aluImm(Enc::Sub, kScratch2, static_cast<int32_t>(width));
    e.alu(Enc::Cmp, ix, kScratch2);
    e.jump(G, exit());
    const Mem m = at(kScratch, ix, 1);
    if (width == 2) e.store16(m, v);
    else if (width == 4) e.store32(m, v);
    else e.store(m, v);
    return true;
}
// Slot ww_slot2 = item ix of the list in slot ww_slot, of a list kept as values, here: its sixteen bytes copied; a packed list's by the
// C++ step. (land.ww's `near.forms[i]`, a C++ call at each.) WW_ITEMS_CALLED=1: all by it.
bool itemsCalled() {
    static const bool called = std::getenv("WW_ITEMS_CALLED") != nullptr;
    return called;
}
bool listValue(Encoder& e, const Step& st, const EmitPlace& p, const Index& ix) {
    if (itemsCalled() || (ix.isK && ix.k > INT32_MAX / 16)) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    readableList(e, st, p, local(slow), local(slow));
    e.load(kScratch2, at(kScratch, Lay::kListPack));
    e.test(kScratch2, kScratch2);
    e.jump(NE, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kListItems + 8));
    e.aluLoad(Enc::Sub, kScratch2, at(kScratch, Lay::kListItems));
    e.shiftImm(Enc::Shr, kScratch2, 4);
    indexUnderReg(e, kScratch2, ix);
    e.load(kScratch, at(kScratch, Lay::kListItems));
    if (ix.isK) {
        e.loadupd(xmm(14), at(kScratch, static_cast<int32_t>(ix.k < 0 ? 0 : ix.k * 16)));
    } else {
        e.mov(kScratch2, ix.r);
        e.shiftImm(Enc::Shl, kScratch2, 4);
        e.alu(Enc::Add, kScratch, kScratch2);
        e.loadupd(xmm(14), at(kScratch));
    }
    e.storeupd(slotAt(st.slot2), xmm(14));
    slowPart(e, slow, st, p);
    return true;
}
STEP(idxv) { return listValue(e, st, p, byReg(I(st, 0))); }
STEP(idxvk) { return listValue(e, st, p, byK(st.ki)); }
// The value in slot ww_slot checked to be of the class in slot ww_slot2, here where it is a value of it in a frame's place, in a box or in
// the slot itself, or an object of the very class; anything else (null, a list's item, a subclass's object) by the C++ step.
STEP(fitst) {
    if (itemsCalled()) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label(), notRef = e.label(), small = e.label(), same = e.label();
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch2, slotAt(st.slot));
    e.aluImm(Enc::Cmp, kScratch2, Lay::kKindRef);  // (none deep, its index 0)
    e.jump(NE, local(notRef));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
    e.jump(NE, local(slow));
    e.bind(same);
    e.load(kScratch2, at(kScratch, Lay::kPlaceClass));
    e.aluLoad(Enc::Cmp, kScratch2, slotAt(st.slot2, 8));
    e.jump(NE, local(slow));
    e.jump(next());
    e.bind(notRef);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindSmall);
    e.jump(E, local(small));
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeValue);
    e.jump(E, local(same));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kInstClass));
    e.aluLoad(Enc::Cmp, kScratch2, slotAt(st.slot2, 8));
    e.jump(NE, local(slow));
    e.jump(next());
    e.bind(small);
    e.shiftImm(Enc::Shr, kScratch2, 32);
    e.test(kScratch2, kScratch2);
    e.jump(E, local(slow));
    e.load(kScratch, slotAt(st.slot2, 8));
    e.load32(kScratch, at(kScratch, Lay::kClassSmallId));
    e.alu(Enc::Cmp, kScratch2, kScratch);
    e.jump(NE, local(slow));
    slowPart(e, slow, st, p);
    return true;
}
STEP(idxw) { return listWhole(e, st, p, byReg(I(st, 1))); }
STEP(idxwk) { return listWhole(e, st, p, byK(st.ki)); }
// Whole number item ic = ia: into a packed list of ints, none null, its core's own and not frozen,
// here; the rest (bytes, a List<byte>, narrower items, items that may be null) by the C++ step.
bool setWhole(Encoder& e, const Step& st, const EmitPlace& p) {
    const int slow = e.label();
    const Index ix = byReg(I(st, 1));
    const int other = e.label();
    e.later([&e, &st, ix, other, slow] {
        e.bind(other);
        int32Items(e, ix, local(slow));
        fitsInt32(e, I(st, 0));
        e.store32(itemAt(e, kScratch, ix, 4), I(st, 0));
        e.jump(next());
    });
    ownList(e, st, p, local(slow));
    packOf(e, Lay::kStoreInts, local(other));
    indexUnder(e, at(kScratch, Lay::kPackCount), ix);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    e.store(itemAt(e, kScratch, ix, 8), I(st, 0));
    slowPart(e, slow, st, p);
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
    slowPart(e, slow, st, p);
    return true;
}
// ia = the size of a packed list here; any other list, bytes or a string by the C++ step.
STEP(sizew) {
    const int slow = e.label(), text = e.label(), values = e.label();
    e.later([&e, &st, text, slow, values] {
        e.bind(text);
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeString);
        e.jump(NE, local(slow));
        e.load(I(st, 0), at(kScratch, Lay::kStringLength));
        e.jump(next());
        // A list kept as values (0.10.00002, a C++ call each time before): its items' first and end, sixteen bytes each.
        e.bind(values);
        e.load(kScratch, slotAt(st.slot, 8));
        e.load(kScratch2, at(kScratch, Lay::kListItems + 8));
        e.aluLoad(Enc::Sub, kScratch2, at(kScratch, Lay::kListItems));
        e.shiftImm(Enc::Shr, kScratch2, 4);
        e.mov(I(st, 0), kScratch2);
        e.jump(next());
    });
    // (A string's: its length, which never changes, whoever holds it; 2026-12-01, a C++ call each time before.)
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(st.slot, 8));
    readableHead(e, p, Lay::kTypeList, local(text), exit());
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(E, exit());
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, local(values));
    e.load(I(st, 0), at(kScratch, Lay::kPackCount));
    slowPart(e, slow, st, p);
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
    const int slow = e.label(), other = !held && store != Lay::kStoreNarrow ? e.label() : slow;
    if (held) {
        if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
        e.load(kScratch, contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki) * 32));
        e.test(kScratch, kScratch);
        e.jump(E, local(slow));
    } else {
        ownList(e, st, p, local(slow));
        e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
        e.jump(E, local(slow));
        e.load(kScratch, at(kScratch, Lay::kListPack));
        e.test(kScratch, kScratch);
        e.jump(E, local(slow));
        packHead(e, store);
        e.jump(NE, local(other));
    }
    const bool whole = store == Lay::kStoreInts;
    auto push = [&e, &st, slow, whole](uint8_t kept) {
        if (whole && kept == Lay::kStoreNarrow) fitsInt32(e, I(st, 0));
        e.load(kScratch2, at(kScratch, Lay::kPackBlock + 16));
        e.aluLoad(Enc::Sub, kScratch2, at(kScratch, Lay::kPackBlock + 8));
        const int width = kept == Lay::kStoreNarrow ? 4 : 8;  // (kStoreNarrow: a List<float32>, or of int32)
        e.aluImm(Enc::Cmp, kScratch2, width);
        e.jump(B, local(slow));
        e.load(kScratch2, at(kScratch, Lay::kPackBlock + 8));
        if (whole && kept == Lay::kStoreNarrow) e.store32(at(kScratch2), I(st, 0));
        else if (kept == Lay::kStoreNarrow) storeFloat32(e, at(kScratch2), Fn(st, 0));
        else if (kept == Lay::kStoreFloats) storeF(e, at(kScratch2), Fn(st, 0));
        else e.store(at(kScratch2), I(st, 0));
        e.aluImm(Enc::Add, kScratch2, width);
        e.store(at(kScratch, Lay::kPackBlock + 8), kScratch2);
        e.incMem(at(kScratch, Lay::kPackCount));
        // (kf 1: the true dropped at once, a POP next; regions.cpp.)
        if (st.kf == 0) {
            e.movImm(kScratch2, 1);
            storeSlot(e, slotAt(st.slot2), Lay::kKindBool, kScratch2);
        }
    };
    push(store);
    // (A float added to a List<float32>, 0.10.00002: where the loop's code was made before the list was seen. An int to a List<int32>, 0.10.00002.)
    if (other != slow) {
        e.later([&e, push, other, slow, whole] {
            e.bind(other);
            packHead(e, Lay::kStoreNarrow, whole ? Lay::kNarrowInt32 : Lay::kNarrowFloat32);
            e.jump(NE, local(slow));
            push(Lay::kStoreNarrow);
            e.jump(next());
        });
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
    slowPart(e, otherShape, st, p);
}
// A field read (into f0 or i0, or the slot ww_slot2) of an object of the very layout the cache's word was as the region was written (Step::
// seen): the layout and the place in the code itself, a quarter of the bytes. False where the word says nothing of use. Anything else to
// `general`, which is laid out of the way: the step as it is without this.
bool seenField(Encoder& e, const Step& st, const EmitPlace& p, char kind, int general) {
    const uint64_t w = st.seen;
    const int32_t shape = static_cast<int32_t>(w >> 32), offset = static_cast<int32_t>((w >> 16) & 0xFFFF);
    const bool payload = (w & 0x80) != 0;
    if (shape == 0) return false;
    const uint8_t wanted = kind == 'i' ? Lay::kKindInt : Lay::kKindFloat;
    if (kind != 'v' && payload && (w & 3) != wanted) return false;
    if (!st.readable && !st.one) {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(NE, local(general));
    }
    if (!st.held) e.load(kScratch, slotAt(st.slot, 8));
    if (!st.readable) {
        readableHead(e, p, Lay::kTypeInstance, local(general), local(general));
    }
    if (!st.shaped) {
        e.cmp32MemImm(at(kScratch, Lay::kInstShape), shape);
        e.jump(NE, local(general));
    }
    // (Any other way: an object of another layout is the VM's, where a step after this one goes by what this finds.)
    const auto ofThis = [&] {
        if (!st.pins) return;
        const int mine = e.label();
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(NE, exit());
        e.load(kScratch, slotAt(st.slot, 8));
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
        e.jump(NE, exit());
        e.cmp32MemImm(at(kScratch, Lay::kInstShape), shape);
        e.jump(E, local(mine));
        e.movImm64(kScratch, static_cast<int64_t>(reinterpret_cast<intptr_t>(&mixedPlace(reinterpret_cast<const void*>(static_cast<intptr_t>(st.ki))))));
        e.incMem(at(kScratch));  // (this place no more, as the region is made again)
        e.jump(exit());
        e.bind(mine);
    };
    const Mem at0 = at(kScratch, offset);
    if (kind != 'v') {
        if (!payload) {
            e.cmpByteImm(at0, wanted);
            e.jump(NE, local(general));
        }
        const Mem m = at(kScratch, payload ? offset : offset + 8);
        if (kind == 'i') e.load(I(st, 0), m);
        else loadF(e, Fn(st, 0), m);
    } else if (payload) {
        e.movImm(kScratch2, static_cast<int64_t>(w & 3));
        e.movqToXmm(xmm(14), kScratch2);
        e.loadsd(xmm(15), at0);
        e.punpcklqdq(xmm(14), xmm(15));
        e.storeupd(slotAt(st.slot2), xmm(14));
    } else {
        // (Null, a bool, a number or an object, the kinds before undefined, first; the rest out of the way.)
        static_assert(Lay::kKindUndefined == 5 && Lay::kKindObj == 4);
        const int rare = e.label(), copy = e.label();
        e.cmpByteImm(at0, Lay::kKindUndefined);
        e.jump(AE, local(rare));
        e.bind(copy);
        e.loadupd(xmm(14), at0);
        e.storeupd(slotAt(st.slot2), xmm(14));
        e.jump(next());
        e.cold();
        e.bind(rare);
        e.jump(E, local(general));
        if (st.kf == 0) {
            e.cmpByteImm(at0, Lay::kKindRef);
            e.jump(E, local(general));
        }
        e.jump(local(copy));
        e.bind(general);
        e.nextIs = e.label();
        ofThis();
        return true;
    }
    e.jump(next());
    e.cold();
    e.nextIs = e.label();
    e.bind(general);
    ofThis();
    return true;
}
bool seenAs(Encoder& e, const Step& st, const EmitPlace& p, char kind) {
    if ((st.seen >> 32) == 0 || (st.seen >> 63) != 0) return false;
    return seenField(e, st, p, kind, e.label());
}
// A read's end where seenField() came before it: what was laid out of the way goes back.
// (The object again in the step's own register, where the next step may want it: Step::held.)
bool fieldReadEnds(Encoder& e, const Step& st, bool seen) {
    if (!seen) return true;
    e.bind(std::exchange(e.nextIs, -1));
    e.load(kScratch, slotAt(st.slot, 8));
    e.jump(next());
    return true;
}
STEP(getpi) {
    const bool seen = seenAs(e, st, p, 'i');
    const int other = otherShapeOf(e, st);
    fieldAt(e, st, p, false, other);
    numberField(e, Lay::kKindInt);
    e.load(I(st, 0), at(kScratch));
    readOtherShape(e, st, p, other);
    return fieldReadEnds(e, st, seen);
}
STEP(getpf) {
    const bool seen = seenAs(e, st, p, 'f');
    const int other = otherShapeOf(e, st);
    fieldAt(e, st, p, false, other);
    numberField(e, Lay::kKindFloat);
    loadF(e, Fn(st, 0), at(kScratch));
    readOtherShape(e, st, p, other);
    return fieldReadEnds(e, st, seen);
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
    slowPart(e, packed, st, p);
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
// The variable captured as upvalue ww_ki = slot ww_slot (as steps.cpp's setuv, 0.10.00047): two halves, as the slot was most often written.
STEP(setuv) {
    if (st.ki < 0 || st.ki > INT32_MAX / 8 - 1) throw std::runtime_error("native code: a captured variable too far for an instruction to reach");
    e.load(kScratch, contextAt(p, offsetof(RegionContext, upvalues)));
    e.load(kScratch, at(kScratch, static_cast<int32_t>(st.ki * 8)));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, exit());
    e.cmpByteImm(slotAt(st.slot), Lay::kKindRef);
    e.jump(E, exit());
    e.load(kScratch, at(kScratch, Lay::kUpvalueLocation));
    e.load(kScratch2, slotAt(st.slot));
    e.store(at(kScratch, 0), kScratch2);
    e.load(kScratch2, slotAt(st.slot, 8));
    e.store(at(kScratch, 8), kScratch2);
    return true;
}
// `x is int` and its kin (as steps.cpp's iskind): the flag set where slot st.slot's value is of type st.ki.
STEP(iskind) {
    const int64_t type = st.ki & 0x7F;
    if (type < 1 || type > 5) {
        if (st.exit < 0) throw std::runtime_error("native code: iskind of a type C++ is asked for, and no way out");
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
    if (st.ret == 1) {  // (a bool's one byte: ObjectPlan::Argument::asByte)
        e.loadByte(kScratch2, contextAt(p, offsetof(RegionContext, kept) + static_cast<size_t>(st.slot2) * 16 + 8));
        e.storeByte(at(kScratch, static_cast<int32_t>(Lay::kValueData + st.ki)), kScratch2);
        return true;
    }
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
    } else if (a.quick == 4) {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindBool);
        e.jump(E, next());
        e.jump(exit());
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
// a C++ call at each read before); in a box or a frame's place, here too (land.ww's Points, twenty-four bytes each, a C++
// call at each read, a twentieth of the time its ground took to make); the band or a list that may hold null, by
// the C++ step. (WW_VALUE_FIELDS_CALLED=1: list items by the C++ step, as before; WW_VALUE_PLACES_CALLED=1: boxes and places.)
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
    if (st.sure && offset + width <= 8) {
        loadField(slotAt(st.slot, 8 + static_cast<int>(offset)));
        return true;
    }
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
    static const bool placesCalled = std::getenv("WW_VALUE_PLACES_CALLED") != nullptr;
    const int notRef = placesCalled ? called : e.label(), notList = placesCalled ? called : e.label();
    e.load32(kScratch, slotAt(st.slot));
    e.aluImm(Enc::Cmp, kScratch, Lay::kKindRef);
    e.jump(NE, local(notRef));
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(notList));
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
    if (!placesCalled) {
        // (Its class and its bytes, a place's or a box's: boxedBytes in steps.cpp.)
        auto ofClass = [&](int data) {
            e.movImm64(kScratch2, st.ki);
            e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPlaceClass));
            e.jump(NE, local(called));
            loadField(at(kScratch, data + static_cast<int32_t>(offset)));
        };
        e.jump(next());
        e.bind(notList);
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
        e.jump(NE, local(called));
        e.load32(kScratch2, slotAt(st.slot, 4));
        e.test(kScratch2, kScratch2);
        e.jump(NE, local(called));
        ofClass(Lay::kPlaceData);
        e.jump(next());
        e.bind(notRef);
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(NE, local(called));
        e.load(kScratch, slotAt(st.slot, 8));
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeValue);
        e.jump(NE, local(called));
        ofClass(Lay::kValueData);
    }
    slowPart(e, called, st, p);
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
// before), or a Ref to a frame's place; the band or a list that may hold null by the C++ step. (WW_VALUE_FIELDS_CALLED=1: all by it.)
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
    static const bool placesCalled = std::getenv("WW_VALUE_PLACES_CALLED") != nullptr;
    const int notList = placesCalled ? called : e.label();
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(notList));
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
    auto storeField = [&](const Mem& m) {
        if (isFloat && width == 4) storeFloat32(e, m, Fn(st, 0));
        else if (isFloat) storeF(e, m, Fn(st, 0));
        else if (width == 8) e.store(m, I(st, 0));
        else e.storeByte(m, I(st, 0));
    };
    storeField(at(kScratch2, static_cast<int32_t>(offset)));
    if (!placesCalled) {
        e.jump(next());
        e.bind(notList);
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
        e.jump(NE, local(called));
        e.load32(kScratch2, slotAt(st.slot, 4));
        e.test(kScratch2, kScratch2);
        e.jump(NE, local(called));
        e.movImm64(kScratch2, st.ki);
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPlaceClass));
        e.jump(NE, local(called));
        storeField(at(kScratch, Lay::kPlaceData + static_cast<int32_t>(offset)));
    }
    slowPart(e, called, st, p);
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
    const bool seen = seenAs(e, st, p, 'v');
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
    return fieldReadEnds(e, st, seen);
}
// A number or a bool written to a field of an object of the very layout its place's word was (Step::seen), as seenField() reads one: the layout
// and the place in the code. False where the word says it is not to be written so at once. The rest out of the way, the step as it is without
// this; fieldSetEnds() goes on from it. (0.10.00002: 140 bytes at each write before, some forty with nothing known. WW_SET_FIELD_LONG=1: so.)
bool seenSet(Encoder& e, const Step& st, const EmitPlace& p, uint8_t kind, uint8_t typeId) {
    const uint64_t w = st.seen;
    const int32_t shape = static_cast<int32_t>(w >> 32), offset = static_cast<int32_t>((w >> 16) & 0xFFFF);
    if (shape == 0 || (w >> 63) != 0) return false;
    const bool payload = (w & 0x80) != 0;
    const uint8_t type = static_cast<uint8_t>(w >> 8);
    // (One set once, or with a bit for whether it has a value yet, 0.10.00058: every val an initializer gives a number, C++'s at each before. Its bit
    // asked and set here; a val that has its value, the C++ step's, which says so. WW_SET_ONCE_CALLED=1: as before.)
    static const bool onceCalled = std::getenv("WW_SET_ONCE_CALLED") != nullptr;
    const bool tracked = payload && (w & 0x20) != 0, once = (payload && tracked && (w & 0x40) != 0) || (!payload && (w & 1) != 0);
    if (onceCalled && (w & (payload ? 0x60 : 1)) != 0) return false;
    if (payload ? (w & 3) != kind || (!tracked && (w & 0x40) != 0) : (w & 2) != 0 || (type != 0 && type != typeId && !(type == 3 && kind != Lay::kKindBool))) return false;
    const int general = e.label();
    if (!st.readable && !st.one) {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(NE, local(general));
    }
    e.load(kScratch, slotAt(st.slot, 8));
    if (!st.readable && !st.one) {
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
        e.jump(NE, local(general));
    }
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));  // (this core's own alone)
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, local(general));
    if (!st.shaped) {
        e.cmp32MemImm(at(kScratch, Lay::kInstShape), shape);
        e.jump(NE, local(general));
    }
    const Mem to = at(kScratch, offset);
    if (tracked) {
        const Mem bits = at(kScratch, Lay::kInstData + static_cast<int32_t>(type / 8));  // (its bit's number where a value's type would be)
        e.loadByte(kScratch2, bits);
        if (once) {
            e.testImm(kScratch2, 1 << (type % 8));
            e.jump(NE, local(general));
        }
        e.aluImm(Enc::Or, kScratch2, 1 << (type % 8));
        e.storeByte(bits, kScratch2);
    } else if (once) {
        e.cmpByteImm(to, Lay::kKindUndefined);
        e.jump(NE, local(general));
    }
    if (kind == Lay::kKindBool) {
        if (payload) {
            e.loadByte(kScratch2, slotAt(st.slot2, 8));
            e.store(to, kScratch2);
        } else {
            e.loadupd(xmm(14), slotAt(st.slot2));
            e.storeupd(to, xmm(14));
        }
    } else if (payload) {
        if (kind == Lay::kKindFloat) storeF(e, to, Fn(st, 0));
        else e.store(to, I(st, 0));
    } else {
        if (kind == Lay::kKindFloat) storeFloatSlot(e, to, Fn(st, 0));
        else storeSlot(e, to, Lay::kKindInt, I(st, 0));
    }
    e.jump(next());
    e.cold();
    e.nextIs = e.label();
    e.bind(general);
    return true;
}
bool fieldSetEnds(Encoder& e, bool seen) {
    if (!seen) return true;
    e.bind(std::exchange(e.nextIs, -1));
    e.jump(next());
    return true;
}
// A number written to a field, as the VM's SetProp does at once: kept as its payload alone (its
// kind the field's; set at any time: no bit for whether it is set), or as a value of a field
// declared with no type or that number's type, no other bit in the cache's word; the rest by the
// C++ step, or the VM's.
bool setNumber(Encoder& e, const Step& st, const EmitPlace& p, uint8_t kind, uint8_t typeId) {
    const bool seen = seenSet(e, st, p, kind, typeId);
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
    slowPart(e, slow, st, p);
    return fieldSetEnds(e, seen);
}
// A bool written to a field, kept as its payload alone or as a value with no type or its own (as steps.cpp's setNumberField for one); any
// other, one set only once or with a bit for whether it is set, the C++ step's.
STEP(setpb) {
    const int slow = e.label(), typed = e.label(), payload = e.label();
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindBool);
    e.jump(NE, exit());
    const bool seen = seenSet(e, st, p, Lay::kKindBool, 5);  // (kTypeBool)
    fieldAt(e, st, p, true, slow);
    e.movqFromXmm(kScratch2, xmm(13));
    e.testImm(kScratch2, 0x80);
    e.jump(NE, local(payload));
    e.testImm(kScratch2, 3);
    e.jump(NE, local(slow));
    e.shiftImm(Enc::Shr, kScratch2, 8);
    e.aluImm(Enc::And, kScratch2, 0xFF);
    e.jump(E, local(typed));
    e.aluImm(Enc::Cmp, kScratch2, 5);  // (kTypeBool)
    e.jump(NE, local(slow));
    e.bind(typed);
    e.loadupd(xmm(14), slotAt(st.slot2));
    e.storeupd(at(kScratch), xmm(14));
    e.jump(next());
    e.bind(payload);
    e.aluImm(Enc::And, kScratch2, 0x63);
    e.aluImm(Enc::Cmp, kScratch2, Lay::kKindBool);
    e.jump(NE, local(slow));
    e.loadByte(kScratch2, slotAt(st.slot2, 8));
    e.store(at(kScratch), kScratch2);
    slowPart(e, slow, st, p);
    return fieldSetEnds(e, seen);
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
    slowPart(e, slow, st, p);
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
    if (const int32_t small = static_cast<int32_t>(seen & 0xFFFF); small != 0) {  // (a value type's: kept in itself, or in a box)
        const int boxed = e.label();
        e.cmpByteImm(slotAt(st.slot2), Lay::kKindSmall);
        e.jump(NE, local(boxed));
        e.load(kScratch, slotAt(st.slot2));
        e.shiftImm(Enc::Shr, kScratch, 32);
        e.aluImm(Enc::Cmp, kScratch, small);
        e.jump(NE, exit());
        e.jump(local(fine));
        e.bind(boxed);
        e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
        e.jump(NE, exit());
        e.load(kScratch, slotAt(st.slot2, 8));
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeValue);
        e.jump(NE, exit());
        e.movImm64(kScratch2, st.ret & ~int64_t{3});
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPlaceClass));
        e.jump(NE, exit());
    } else {
        e.cmpByteImm(slotAt(st.slot2), Lay::kKindObj);
        e.jump(NE, exit());
        e.load(kScratch, slotAt(st.slot2, 8));
        e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeInstance);
        e.jump(NE, exit());
        e.movImm64(kScratch2, st.ret & ~int64_t{3});
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kInstClass));
        e.jump(E, local(fine));
        e.load(kScratch, at(kScratch, Lay::kInstClass));  // (or its parent's)
        e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kClassSuper));
        e.jump(NE, exit());
    }
    e.bind(fine);
    objectOf(e, st, Lay::kTypeInstance, exit());
    e.movImm64(kScratch2, static_cast<int64_t>(seen >> 32));
    e.aluLoad(Enc::Xor, kScratch2, at(kScratch, Lay::kInstShape));
    e.test32(kScratch2, kScratch2);
    e.jump(NE, exit());
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, exit());
    if ((st.ret & 2) != 0) {  // (a val: its first value alone)
        e.cmpByteImm(at(kScratch, static_cast<int32_t>((seen >> 16) & 0xFFFF)), Lay::kKindUndefined);
        e.jump(NE, exit());
    }
    e.loadupd(xmm(14), slotAt(st.slot2));
    e.storeupd(at(kScratch, static_cast<int32_t>((seen >> 16) & 0xFFFF)), xmm(14));
    return true;
}

// A list or bytes looked at once as a region starts (lookf, lookw; steps.cpp's lookAt): the
// context's words 4k to 4k + 3 (k the step's constant) given its items' address, how many may be
// read, how many changed, and what they are. Here a packed list of ints (floats), none null, and
// bytes; the rest (a List<byte>, narrower items, anything else) by the step's C++.
// A field looked at once, by its number (RegionContext::held): its sixteen bytes.
Mem heldField(const EmitPlace& p, int64_t k, int off) { return contextAt(p, offsetof(RegionContext, held) + static_cast<size_t>(k) * 16 + static_cast<size_t>(off)); }
bool lookList(Encoder& e, const Step& st, const EmitPlace& p, bool floats, bool field = false) {
    const auto from = [&](int off) { return field ? heldField(p, st.slot, off) : slotAt(st.slot, off); };
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    if (const void* const shared = sharedStep(floats ? Shared::LookFloats : Shared::LookInts, static_cast<int>(st.ki))) {
        const int slow = e.label();
        e.loadupd(xmm(14), from(0));
        e.lea(kScratch2, contextAt(p, 0));
        e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(shared))});
        e.callReg(kScratch);
        e.jump(NE, local(slow));
        slowPart(e, slow, st, p);
        return true;
    }
    auto h = [&](int w) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + w) * 8); };
    auto single = [&](int w) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>((kRegionLists + st.ki) * 4 + w) * 8); };
    auto noSingles = [&] {
        if (!floats) return;
        e.xorpd(xmm(14), xmm(14));
        e.storeupd(single(0), xmm(14));
        e.storeupd(single(2), xmm(14));
    };
    const Mem core = contextAt(p, offsetof(RegionContext, core)), band = contextAt(p, offsetof(RegionContext, band));
    const int slow = e.label(), list = e.label(), same = e.label(), lent = e.label(), done = e.label();
    e.cmpByteImm(from(0), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, from(8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    // (What it nearly always is first, 0.10.00002: a list of its core's own, neither frozen nor lent, of the kind, or of 32-bit floats; the
    // rest laid out of the way. WW_SLOW_INLINE=1: as before.)
    static const bool allInPlace = std::getenv("WW_SLOW_INLINE") != nullptr;
    static const bool narrowCalled = std::getenv("WW_LOOK_FLOAT32_CALLED") != nullptr;
    if (!allInPlace) {
        const int bytes = e.label(), shared = e.label(), narrow = floats && !narrowCalled ? e.label() : slow;
        e.jump(NE, local(bytes));
        e.load(kScratch2, at(kScratch, Lay::kListPack));
        e.test(kScratch2, kScratch2);
        e.jump(E, local(slow));
        e.cmpByteImm(at(kScratch2, Lay::kPackNullable), 0);
        e.jump(NE, local(slow));
        e.cmpByteImm(at(kScratch, Lay::kObjFrozen), 0);
        e.jump(NE, local(shared));
        e.aluLoad(Enc::Cmp, kScratch, band);
        e.jump(E, local(shared));
        e.loadByte(kScratch, at(kScratch, Lay::kObjCore));
        e.aluLoad(Enc::Cmp, kScratch, core);
        e.jump(NE, local(shared));
        e.load(kScratch, at(kScratch2, Lay::kPackBlock));
        e.cmpByteImm(at(kScratch2, Lay::kPackStore), floats ? Lay::kStoreFloats : Lay::kStoreInts);
        e.load(kScratch2, at(kScratch2, Lay::kPackCount));
        e.jump(NE, local(narrow));
        e.store(h(0), kScratch);
        e.store(h(1), kScratch2);
        e.store(h(2), kScratch2);
        e.storeImm32(h(3), floats ? 2 : 1);
        noSingles();
        e.jump(next());
        if (narrow != slow) {
            e.bind(narrow);
            e.movqToXmm(xmm(14), kScratch2);
            e.punpcklqdq(xmm(14), xmm(14));
            e.storeupd(single(0), xmm(14));
            e.shiftImm(Enc::Shl, kScratch2, 8);
            e.store(h(0), kScratch);
            e.load(kScratch, from(8));
            e.load(kScratch, at(kScratch, Lay::kListPack));
            e.cmpByteImm(at(kScratch, Lay::kPackStore), Lay::kStoreNarrow);
            e.jump(NE, local(slow));
            e.cmpByteImm(at(kScratch, Lay::kPackNarrow), Lay::kNarrowFloat32);
            e.jump(NE, local(slow));
            e.aluImm(Enc::Or, kScratch2, Lay::kHeldNarrow + Lay::kNarrowFloat32 | 0x80);
            e.store(h(3), kScratch2);
            e.alu32(Enc::Xor, kScratch, kScratch);
            e.store(h(1), kScratch);
            e.store(h(2), kScratch);
            e.shiftImm(Enc::Shr, kScratch2, 8);
            e.aluImm(Enc::Sub, kScratch2, 3);
            e.cmov(B, kScratch2, kScratch);
            e.movqToXmm(xmm(14), kScratch2);
            e.punpcklqdq(xmm(14), xmm(14));
            e.storeupd(single(2), xmm(14));
            e.jump(next());
        }
        e.cold();
        e.bind(shared);
        e.load(kScratch, from(8));
        e.jump(local(list));
        e.bind(bytes);
    } else {
        e.jump(E, local(list));
    }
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
    noSingles();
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
    e.bind(done);
    slowPart(e, slow, st, p);
    return true;
}
STEP(lookw) { return lookList(e, st, p, false); }
// Where a list's steps go through ints of eight bytes alone: bytes are as no items (kIntsAlone).
STEP(lookints) {
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    const auto h = [&](int w) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + w) * 8); };
    const int bytes = e.label();
    e.aluMemImm(Enc::Cmp, h(3), 3);
    e.jump(E, local(bytes));
    e.jump(next());
    e.cold();
    e.bind(bytes);
    e.storeImm32(h(1), 0);
    e.storeImm32(h(2), 0);
    e.jump(next());
    return true;
}
// The same of the list a field looked at once holds (0.10.00002, a C++ call each before: a loop begins with some of them, a function's with many).
STEP(lookwh) { return lookList(e, st, p, false, true); }
STEP(lookfh) { return lookList(e, st, p, true, true); }
// A field looked at once, held as ww_slot2: where the object is one this core may read, laid out as the cache saw as this was made, and what
// the field holds is a plain value; anything else by the C++ step.
STEP(lookp) {
    const uint64_t w = st.seen;
    const int32_t shape = static_cast<int32_t>(w >> 32), offset = static_cast<int32_t>((w >> 16) & 0xFFFF);
    static const bool called = std::getenv("WW_LOOK_FIELD_CALLED") != nullptr;
    if (shape == 0 || (w >> 63) != 0 || called) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    if (!st.readable && !st.one) {
        e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
        e.jump(NE, local(slow));
    }
    e.load(kScratch, slotAt(st.slot, 8));
    if (!st.readable) readableHead(e, p, Lay::kTypeInstance, local(slow), local(slow));
    if (!st.shaped) {
        e.cmp32MemImm(at(kScratch, Lay::kInstShape), shape);
        e.jump(NE, local(slow));
    }
    if ((w & 0x80) != 0) {
        e.movImm(kScratch2, static_cast<int64_t>(w & 3));
        e.movqToXmm(xmm(14), kScratch2);
        e.loadsd(xmm(15), at(kScratch, offset));
        e.punpcklqdq(xmm(14), xmm(15));
    } else {
        // (Null, a bool, a number or an object: the kinds before undefined.)
        static_assert(Lay::kKindUndefined == 5 && Lay::kKindObj == 4);
        e.cmpByteImm(at(kScratch, offset), Lay::kKindUndefined);
        e.jump(AE, local(slow));
        e.loadupd(xmm(14), at(kScratch, offset));
    }
    e.storeupd(heldField(p, st.slot2, 0), xmm(14));
    slowPart(e, slow, st, p);
    return true;
}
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
// A list looked at once whose items are 32-bit floats, for the steps through them alone (0.10.00002): a List<float32> its core's own, neither
// frozen nor lent, here; anything else by the C++ step.
// ... or 32-bit whole numbers (lookns, 0.10.00002).
bool lookNarrow(Encoder& e, const Step& st, const EmitPlace& p, bool whole, bool field = false) {
    const auto from = [&](int off) { return field ? heldField(p, st.slot, off) : slotAt(st.slot, off); };
    if (st.ki < 0 || st.ki >= kRegionLists) throw std::runtime_error("native code: a list looked at past those a region has");
    if (const void* const shared = sharedStep(whole ? Shared::LookInt32s : Shared::LookSingles, static_cast<int>(st.ki))) {
        const int slow = e.label();
        e.loadupd(xmm(14), from(0));
        e.lea(kScratch2, contextAt(p, 0));
        e.movRef(kScratch, Ref{RefKind::Function, static_cast<uint64_t>(reinterpret_cast<uintptr_t>(shared))});
        e.callReg(kScratch);
        e.jump(NE, local(slow));
        slowPart(e, slow, st, p);
        return true;
    }
    auto h = [&](int w) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>(st.ki * 4 + w) * 8); };
    auto single = [&](int w) { return contextAt(p, offsetof(RegionContext, lists) + static_cast<size_t>((kRegionLists + st.ki) * 4 + w) * 8); };
    const int slow = e.label();
    e.cmpByteImm(from(0), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.load(kScratch, from(8));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeList);
    e.jump(NE, local(slow));
    e.cmpByteImm(at(kScratch, Lay::kObjFrozen), 0);
    e.jump(NE, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, kScratch2, contextAt(p, offsetof(RegionContext, core)));
    e.jump(NE, local(slow));
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(E, local(slow));
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.test(kScratch, kScratch);
    e.jump(E, local(slow));
    static_assert(Lay::kPackStore == 0 && Lay::kPackNullable == 1);
    e.loadWord16(kScratch2, at(kScratch, Lay::kPackStore));  // (narrow items, none null)
    e.aluImm(Enc::Cmp, kScratch2, Lay::kStoreNarrow);
    e.jump(NE, local(slow));
    e.cmpByteImm(at(kScratch, Lay::kPackNarrow), whole ? Lay::kNarrowInt32 : Lay::kNarrowFloat32);
    e.jump(NE, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kPackBlock));
    e.load(kScratch, at(kScratch, Lay::kPackCount));
    e.store(h(0), kScratch2);
    e.store(single(0), kScratch);
    e.store(single(1), kScratch);
    e.xorpd(xmm(14), xmm(14));
    e.storeupd(h(1), xmm(14));
    if (whole) {
        e.mov(kScratch2, kScratch);
        e.shiftImm(Enc::Shl, kScratch2, 8);
        e.aluImm(Enc::Or, kScratch2, (Lay::kHeldNarrow + Lay::kNarrowInt32) | 0x80);
        e.store(h(3), kScratch2);
    } else {
        e.storesd(h(3), xmm(14));
    }
    e.alu32(Enc::Xor, kScratch2, kScratch2);
    e.aluImm(Enc::Sub, kScratch, 3);
    e.cmov(B, kScratch, kScratch2);
    e.store(single(2), kScratch);
    e.store(single(3), kScratch);
    slowPart(e, slow, st, p);
    return true;
}
STEP(lookfs) { return lookNarrow(e, st, p, false); }
STEP(lookns) { return lookNarrow(e, st, p, true); }
STEP(lookfsh) { return lookNarrow(e, st, p, false, true); }
STEP(looknsh) { return lookNarrow(e, st, p, true, true); }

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
    // (The items' address left in kScratch: Step::based. A Color's four parts read one after another are a load each.)
    if (!st.proven) indexUnder(e, heldWord(p, st, 1), byReg(c));
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    if (width == 1 || width == 2 || width == 4 || width == 8) {
        loadAt(e, st, st.regs[0], w, at(kScratch, c, static_cast<uint8_t>(width), static_cast<int32_t>(offset)));
        return true;
    }
    e.imulImm(kScratch2, c, static_cast<int32_t>(width));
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
    if (!st.proven) indexUnder(e, at(kScratch, 8), byReg(c));
    e.mov(kScratch2, c);
    e.shiftImm(Enc::Shl, kScratch2, 32);
    e.aluImm(Enc::Or, kScratch2, Lay::kKindRef);
    e.store(slotAt(st.slot2), kScratch2);
    e.load(kScratch2, at(kScratch, 24));
    e.store(slotAt(st.slot2, 8), kScratch2);
    return true;
}
// A value of a value type kept in the value itself, of the type numbered `id`, its bytes `payload`: written whole.
void storeSmall(Encoder& e, const Mem& m, uint64_t id, Reg payload) {
    const uint64_t head = Lay::kKindSmall | id << 32;
    uint8_t k[16] = {};
    std::memcpy(k, &head, 8);
    e.movqToXmm(xmm(15), payload);
    e.loadapdK(xmm(14), k);
    e.punpcklqdq(xmm(14), xmm(15));
    e.storeupd(m, xmm(14));
}
bool smallSize(uint64_t size) { return size == 1 || size == 2 || size == 4 || size == 8; }
// kScratch = where item c is, of a list looked at once (k in ww_slot) whose items are ww_ki bytes wide.
void smallItemAt(Encoder& e, const Step& st, const EmitPlace& p, Reg c) {
    e.imulImm(kScratch, c, static_cast<int32_t>(st.ki));
    e.aluLoad(Enc::Add, kScratch, heldWord(p, st, 0));
}
// Items of a value type kept in the value itself (a Color) through a list looked at once: copied out into a slot
// (hidxsm), set from one (hsetsm) and made a place for one to be made in (hplacei), and one made of its bytes (mksm):
// calls of C++ before, four to a pixel painted.
STEP(hidxsm) {
    const uint64_t what = static_cast<uint64_t>(st.slot2), size = what & 0xFF;
    if (!smallSize(size) || !fits32(st.ki)) {
        callStep(e, st, p);
        return true;
    }
    const Reg c = I(st, 0);
    if (!st.proven) indexUnder(e, heldWord(p, st, 1), byReg(c));
    if (smallSize(static_cast<uint64_t>(st.ki))) {
        e.load(kScratch, heldWord(p, st, 0));
        const Mem m = at(kScratch, c, static_cast<uint8_t>(st.ki));
        if (size == 8) e.load(kScratch, m);
        else if (size == 4) e.load32(kScratch, m);
        else if (size == 2) e.loadWord16(kScratch, m);
        else e.loadByte(kScratch, m);
    } else {
        smallItemAt(e, st, p, c);
        if (size == 8) e.load(kScratch, at(kScratch));
        else if (size == 4) e.load32(kScratch, at(kScratch));
        else if (size == 2) e.loadWord16(kScratch, at(kScratch));
        else e.loadByte(kScratch, at(kScratch));
    }
    storeSmall(e, slotAt(static_cast<int64_t>((what >> 8) & 0xFFFFFF)), what >> 32, kScratch);
    return true;
}
STEP(hsetsm) {
    const uint64_t what = static_cast<uint64_t>(st.slot2), size = (what >> 24) & 0xFF;
    if (!smallSize(size) || !fits32(st.ki)) {
        callStep(e, st, p);
        return true;
    }
    const int64_t v = static_cast<int64_t>(what & 0xFFFFFF);
    const int other = e.label(), slow = e.label();
    const Reg c = I(st, 0);
    indexUnder(e, heldWord(p, st, 2), byReg(c));
    if (!st.sure) {
        e.cmpByteImm(slotAt(v), Lay::kKindSmall);
        e.jump(NE, local(other));
        e.load(kScratch2, slotAt(v));
        e.shiftImm(Enc::Shr, kScratch2, 32);
        cmpK(e, kScratch2, static_cast<int64_t>(what >> 32));
        e.jump(NE, local(slow));
    }
    smallItemAt(e, st, p, c);
    e.load(kScratch2, slotAt(v, 8));
    if (size == 8) e.store(at(kScratch), kScratch2);
    else if (size == 4) e.store32(at(kScratch), kScratch2);
    else if (size == 2) e.store16(at(kScratch), kScratch2);
    else e.storeByte(at(kScratch), kScratch2);
    if (st.sure) return true;
    e.jump(next());
    // (The item itself: made where it is, hplacei.)
    e.bind(other);
    e.load32(kScratch, slotAt(v));
    e.aluImm(Enc::Cmp, kScratch, Lay::kKindRef);
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(v, 8));
    e.aluLoad(Enc::Cmp, kScratch, heldWord(p, st, 3));
    e.jump(NE, local(slow));
    e.load(kScratch, slotAt(v));
    e.shiftImm(Enc::Shr, kScratch, 32);
    e.alu(Enc::Cmp, kScratch, c);
    e.jump(NE, local(slow));
    slowPart(e, slow, st, p);
    return true;
}
// A small value in a register: read from an item, stored in one, put in a slot (as steps.cpp's hldsm, hstsm and putsm), and the class of one
// about to be made (chkcl).
template <bool set>
bool smallInRegister(Encoder& e, const Step& st, const EmitPlace& p) {
    const Reg v = I(st, 0), c = I(st, 1);
    if (!smallSize(static_cast<uint64_t>(st.slot2)) || !fits32(st.ki)) throw std::runtime_error("native code: a small value of a size no register is moved by");
    if (!st.proven) indexUnder(e, heldWord(p, st, set ? 2 : 1), byReg(c));
    if (!st.based) e.load(kScratch, heldWord(p, st, 0));
    const bool scaled = smallSize(static_cast<uint64_t>(st.ki));
    if (!scaled) e.imulImm(kScratch2, c, static_cast<int32_t>(st.ki));
    const Mem m = scaled ? at(kScratch, c, static_cast<uint8_t>(st.ki)) : at(kScratch, kScratch2, 1);
    if (set) {
        if (st.slot2 == 8) e.store(m, v);
        else if (st.slot2 == 4) e.store32(m, v);
        else if (st.slot2 == 2) e.store16(m, v);
        else e.storeByte(m, v);
    } else if (st.slot2 == 8) e.load(v, m);
    else if (st.slot2 == 4) e.load32(v, m);
    else if (st.slot2 == 2) e.loadWord16(v, m);
    else e.loadByte(v, m);
    return true;
}
STEP(hldsm) { return smallInRegister<false>(e, st, p); }
STEP(hstsm) { return smallInRegister<true>(e, st, p); }
STEP(putsm) {
    (void)p;
    const uint64_t what = static_cast<uint64_t>(st.slot2);
    storeSmall(e, slotAt(static_cast<int64_t>(what & 0xFFFFFFFF)), what >> 32, I(st, 0));
    return true;
}
STEP(chkcl) {
    (void)p;
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, exit());
    e.movImm64(kScratch, st.ki);
    e.aluLoad(Enc::Cmp, kScratch, slotAt(st.slot, 8));
    e.jump(NE, exit());
    return true;
}
STEP(hplacei) {
    const int slow = e.label();
    const Reg c = I(st, 0);
    if (!st.proven) {
        e.aluLoad(Enc::Cmp, c, heldWord(p, st, 2));
        e.jump(AE, local(slow));
    }
    e.mov(kScratch, c);
    e.shiftImm(Enc::Shl, kScratch, 32);
    e.aluImm(Enc::Or, kScratch, Lay::kKindRef);
    e.store(slotAt(st.slot2), kScratch);
    e.load(kScratch, heldWord(p, st, 3));
    e.store(slotAt(st.slot2, 8), kScratch);
    if (!st.proven) slowPart(e, slow, st, p);
    return true;
}
STEP(mksm) {
    (void)p;
    const uint64_t what = static_cast<uint64_t>(st.slot2);
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, exit());
    e.movImm64(kScratch, st.ki);
    e.aluLoad(Enc::Cmp, kScratch, slotAt(st.slot, 8));
    e.jump(NE, exit());
    storeSmall(e, slotAt(static_cast<int64_t>(what & 0xFFFFFFFF)), what >> 32, I(st, 0));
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
    if (st.sure) {
        e.load32(kScratch, slotAt(st.slot, 4));
        e.load(kScratch2, h(0));
        if (smallSize(static_cast<uint64_t>(itemWidth))) {
            loadAt(e, st, st.regs[0], w, at(kScratch2, kScratch, static_cast<uint8_t>(itemWidth), offset));
        } else {
            e.imulImm(kScratch, kScratch, itemWidth);
            loadAt(e, st, st.regs[0], w, at(kScratch2, kScratch, 1, offset));
        }
        return true;
    }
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
// region never moves the stack. rbx, the frame, both platforms keep.
// (The floats' registers whole only in a region that may hold a Float4 in one, 0.10.00002: a float the function writes, eight bytes, read
// back as sixteen waits till the write is done, which made a million particles drawn a quarter slower.)
// Where a called step's answer (r10) goes on: 1 to the step's jump, 2 out, else the next step.
void wentOn(Encoder& e, const Step& st) {
    if (st.jump >= 0) {
        e.aluImm(Enc::Cmp, kScratch, 1);
        e.jump(E, region(st.jump));
        e.jump(A, exit());
    } else {
        e.test(kScratch, kScratch);
        e.jump(NE, exit());
    }
}
void callStep(Encoder& e, const Step& st, const EmitPlace& p) {
    const size_t regs = offsetof(RegionContext, regs);
    auto named = [&](int k) { return st.regs[0] == k || st.regs[1] == k || st.regs[2] == k; };
    auto layI = [&](int k) { return named(k) || !keptByCalls(kInts[k]); };
    auto layF = [&](int k) { return named(k) || !keptByCallsF(k); };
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
    for (int k = 0; k < kIntRegisterCount; k++)
        if (layI(k)) e.store(contextAt(p, regs + offsetof(StepRegisters, i) + 8 * static_cast<size_t>(k)), kInts[k]);
    for (int k = 0; k < kFloatRegisterCount; k++)
        if (layF(k)) {
            const Mem m = contextAt(p, regs + offsetof(StepRegisters, f) + 16 * static_cast<size_t>(k));
            if (p.wide) e.storeupd(m, fx(k));
            else e.storesd(m, fx(k));
        }
    e.lea(first, at(kBase, -kAhead));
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
    wentOn(e, st);
}
// A list looked at (native.h, Shared::LookInts, LookFloats, LookSingles), as lookw, lookf and lookfs write it out: its value in xmm14, the
// region's context in rbp, and which of the region's lists it is said by the way in (r10, kSharedEntry apart from a whole 128). The zero
// flag set where it was done; else the C++ step's to do. rax kept on the stack, rcx in xmm13, a step's own.
SharedCode sharedLook(Shared which) {
    const bool floats = which == Shared::LookFloats, wholes = which == Shared::LookInt32s, singlesOnly = which == Shared::LookSingles || wholes;
    Encoder e;
    const Reg h = rax, pack = rcx, o = kScratch;
    const int no = e.label(), yes = e.label(), lent = e.label(), list = e.label(), common = e.label();
    std::vector<uint8_t> ways;
    auto word = [&](int w) { return at(h, w * 8); };
    auto single = [&](int w) { return at(h, (kRegionLists * 4 + w) * 8); };
    const Mem core = at(kScratch2, static_cast<int32_t>(offsetof(RegionContext, core))), band = at(kScratch2, static_cast<int32_t>(offsetof(RegionContext, band)));
    // The ways in: each a jump (five bytes as written here), filled up to its eight.
    static_assert(kRegionLists * kSharedEntry <= 128);
    for (int k = 0; k < kRegionLists; k++) {
        e.jump(local(common));
        e.nop(3);
    }
    e.bind(common);
    e.push(rax);
    e.movqToXmm(xmm(13), rcx);
    e.mov(h, kScratch);
    e.aluImm(Enc::And, h, 127);
    static_assert(kSharedEntry * 4 == 4 * 8);
    e.shiftImm(Enc::Shl, h, 2);
    e.lea(h, at(kScratch2, h, 1, static_cast<int32_t>(offsetof(RegionContext, lists))));
    e.movqFromXmm(o, xmm(14));
    e.movzxByte(pack, o);
    e.aluImm(Enc::Cmp, pack, Lay::kKindObj);
    e.jump(NE, local(no));
    e.unpckhpd(xmm(14), xmm(14));
    e.movqFromXmm(o, xmm(14));
    e.cmpByteImm(at(o, Lay::kObjType), Lay::kTypeList);
    const int bytes = e.label(), narrow = floats ? e.label() : no;
    e.jump(NE, local(floats || singlesOnly ? no : bytes));
    e.load(pack, at(o, Lay::kListPack));
    e.test(pack, pack);
    e.jump(E, local(no));
    e.cmpByteImm(at(pack, Lay::kPackNullable), 0);
    e.jump(NE, local(no));
    const int shared = singlesOnly ? no : list;
    e.cmpByteImm(at(o, Lay::kObjFrozen), 0);
    e.jump(NE, local(shared));
    e.aluLoad(Enc::Cmp, o, band);
    e.jump(E, local(shared));
    e.loadByte(o, at(o, Lay::kObjCore));
    e.aluLoad(Enc::Cmp, o, core);
    e.jump(NE, local(shared));
    e.load(o, at(pack, Lay::kPackBlock));
    auto noSingles = [&] {
        if (!floats) return;
        e.xorpd(xmm(14), xmm(14));
        e.storeupd(single(0), xmm(14));
        e.storeupd(single(2), xmm(14));
    };
    // A List<float32>'s: how many may be read and changed of it alone, and each less three.
    auto asSingles = [&] {
        e.cmpByteImm(at(pack, Lay::kPackStore), Lay::kStoreNarrow);
        e.jump(NE, local(no));
        e.cmpByteImm(at(pack, Lay::kPackNarrow), wholes ? Lay::kNarrowInt32 : Lay::kNarrowFloat32);
        e.jump(NE, local(no));
        e.load(pack, at(pack, Lay::kPackCount));
        e.store(word(0), o);
        e.store(single(0), pack);
        e.store(single(1), pack);
        e.xorpd(xmm(14), xmm(14));
        e.storeupd(word(1), xmm(14));
        if (singlesOnly && !wholes) {
            e.storesd(word(3), xmm(14));
        } else {
            e.mov(o, pack);
            e.shiftImm(Enc::Shl, o, 8);
            e.aluImm(Enc::Or, o, (Lay::kHeldNarrow + (wholes ? Lay::kNarrowInt32 : Lay::kNarrowFloat32)) | 0x80);
            e.store(word(3), o);
        }
        e.alu32(Enc::Xor, o, o);
        e.aluImm(Enc::Sub, pack, 3);
        e.cmov(B, pack, o);
        e.store(single(2), pack);
        e.store(single(3), pack);
        e.jump(local(yes));
    };
    if (singlesOnly) {
        asSingles();
    } else {
        e.cmpByteImm(at(pack, Lay::kPackStore), floats ? Lay::kStoreFloats : Lay::kStoreInts);
        e.jump(NE, local(narrow));
        e.load(pack, at(pack, Lay::kPackCount));
        e.store(word(0), o);
        e.store(word(1), pack);
        e.store(word(2), pack);
        e.storeImm32(word(3), floats ? 2 : 1);
        noSingles();
    }
    e.bind(yes);
    e.movqFromXmm(rcx, xmm(13));
    e.pop(rax);
    e.alu32(Enc::Xor, kScratch, kScratch);
    e.ret();
    if (floats) {
        e.bind(narrow);
        asSingles();
    }
    if (!singlesOnly) {
        // Frozen, another core's or lent to a section: what may be changed, and read, less.
        e.bind(list);
        e.movqFromXmm(o, xmm(14));
        e.cmpByteImm(at(pack, Lay::kPackStore), floats ? Lay::kStoreFloats : Lay::kStoreInts);
        e.jump(NE, local(no));
        e.loadsd(xmm(15), at(pack, Lay::kPackBlock));
        e.storesd(word(0), xmm(15));
        e.loadsd(xmm(15), at(pack, Lay::kPackCount));
        e.storesd(word(1), xmm(15));
        e.storesd(word(2), xmm(15));
        e.storeImm32(word(3), floats ? 2 : 1);
        noSingles();
        e.movqToXmm(xmm(14), o);  // (cleared by noSingles)
        const int same = e.label();
        e.loadByte(pack, at(o, Lay::kObjCore));
        e.aluLoad(Enc::Cmp, pack, core);
        e.jump(E, local(same));
        e.storeImm32(word(2), 0);
        e.test32(pack, pack);
        e.jump(E, local(lent));
        e.storeImm32(word(1), 0);
        e.jump(local(lent));
        e.bind(same);
        e.cmpByteImm(at(o, Lay::kObjFrozen), 0);
        e.jump(E, local(lent));
        e.storeImm32(word(2), 0);
        e.bind(lent);
        e.aluLoad(Enc::Cmp, o, band);
        e.jump(NE, local(yes));
        e.storeImm32(word(1), 0);
        e.jump(local(yes));
        if (!floats) {
            // Bytes: may be changed by its core's own (a Bytes is never frozen).
            e.bind(bytes);
            e.cmpByteImm(at(o, Lay::kObjType), Lay::kTypeBytes);
            e.jump(NE, local(no));
            e.load(pack, at(o, Lay::kBytesData));
            e.store(word(0), pack);
            e.load(pack, at(o, Lay::kBytesData + 8));
            e.aluLoad(Enc::Sub, pack, at(o, Lay::kBytesData));
            e.store(word(1), pack);
            e.store(word(2), pack);
            e.storeImm32(word(3), 3);
            e.loadByte(pack, at(o, Lay::kObjCore));
            e.aluLoad(Enc::Cmp, pack, core);
            e.jump(E, local(lent));
            e.storeImm32(word(2), 0);
            e.test32(pack, pack);
            e.jump(E, local(lent));
            e.storeImm32(word(1), 0);
            e.jump(local(lent));
        }
    }
    e.bind(no);
    e.movqFromXmm(rcx, xmm(13));
    e.pop(rax);
    e.test(kBase, kBase);  // (never zero)
    e.ret();
    return {floats ? "(shared look, floats)" : wholes ? "(shared look, int32s)" : singlesOnly ? "(shared look, float32s)" : "(shared look, ints)", e.flat()};
}

// The callee's context filled (r11 its, rbp the caller's, r8 the callee's captured variables, r9 where its calls are counted): `no` where no
// level or room is left, `out` with the flags unequal where something was asked of this thread. `t`: a register to work with; rdx, r8, r9 gone.
void enterBody(Encoder& e, Reg t, int no, int out) {
    const auto from = [](size_t o) { return at(kScratch2, static_cast<int32_t>(o)); };
    const auto to = [](size_t o) { return at(r11, static_cast<int32_t>(o)); };
    e.load(rdx, from(offsetof(RegionContext, callsLeft)));
    e.test(rdx, rdx);
    e.jump(LE, local(no));
    e.lea(t, to(static_cast<size_t>(contextSlots()) * Lay::kValueSize));
    e.aluLoad(Enc::Cmp, t, from(offsetof(RegionContext, stackEnd)));
    e.jump(A, local(no));
    e.load(t, from(offsetof(RegionContext, attention)));
    e.cmpByteImm(at(t), 0);
    e.jump(NE, local(out));
    for (const size_t word : kSharedContextWords) {
        e.load(t, from(word));
        e.store(to(word), t);
    }
    e.store(to(offsetof(RegionContext, upvalues)), r8);
    if (std::getenv("WW_COUNT_ALL_CORES") == nullptr) {
        e.lea(r8, to(offsetof(RegionContext, tries)));
        e.aluMemImm(Enc::Cmp, from(offsetof(RegionContext, core)), 0);
        e.cmov(NE, r9, r8);
    }
    e.incMem(at(r9));
    e.dec(rdx);
    e.store(to(offsetof(RegionContext, callsLeft)), rdx);
    e.alu32(Enc::Xor, r9, r9);
    for (const size_t word : {offsetof(RegionContext, tries), offsetof(RegionContext, linked), offsetof(RegionContext, places), offsetof(RegionContext, dest)}) e.store(to(word), r9);
}
// Into a callee (native.h, Shared::Enter), as `ncall` writes it out: the caller's context in rbp and the callee's in r11, the callee's
// captured variables in r8, where the call is counted in r9; rax, the callee's code, kept. The zero flag set where it may be called: levels
// left, room for its frame, nothing asked; and its context filled, with no places of its own and nowhere given for its result.
SharedCode sharedEnter() {
    Encoder e;
    const int no = e.label(), out = e.label();
    enterBody(e, rcx, no, out);
    e.bind(out);  // (the flags of the comparison with 0, or of the xor)
    e.ret();
    e.bind(no);
    e.test(kBase, kBase);  // (never zero)
    e.ret();
    return {"(shared way into a callee)", e.flat()};
}

// What a call of a function or a method asks before its arguments (native.h, Shared::Method), as `ncall` wrote it out: its CallInfo in rcx,
// which is kept. The function seen, or an object of the class seen that this core may use; its code, in rax; levels and room left; the callee's
// context filled, and the function or object put in its slot 0. r10: 0 and equal; else 1 another function or class, 2 no code, 3 the VM's call.
SharedCode sharedMethod() {
    Encoder e;
    const int other = e.label(), none = e.label(), slow = e.label(), method = e.label(), enter = e.label(), own = e.label(), said = e.label();
    const auto info = [](size_t o) { return at(rcx, static_cast<int32_t>(o)); };
    e.loadSDword(rdx, info(offsetof(CallInfo, fAt)));
    e.loadSDword(kScratch2, info(offsetof(CallInfo, contextAt)));
    e.lea(kScratch2, at(kScratch2, kBase, 1, -kAhead));
    e.cmpByteImm(at(kBase, rdx, 1, -kAhead), Lay::kKindObj);
    e.jump(NE, local(other));
    e.load(r9, at(kBase, rdx, 1, 8 - kAhead));
    e.load(r8, info(offsetof(CallInfo, cls)));
    e.test(r8, r8);
    e.jump(NE, local(method));
    e.aluLoad(Enc::Cmp, r9, info(offsetof(CallInfo, closure)));
    e.jump(NE, local(other));
    e.bind(enter);
    e.load(rax, info(offsetof(CallInfo, code)));
    e.load(rax, at(rax));
    e.test(rax, rax);
    e.jump(E, local(none));
    e.loadupd(xmm(14), at(kBase, rdx, 1, -kAhead));
    e.loadSDword(r11, info(offsetof(CallInfo, calleeContextAt)));
    e.lea(r11, at(r11, kBase, 1, -kAhead));
    e.load(r8, info(offsetof(CallInfo, upvalues)));
    e.load(r9, info(offsetof(CallInfo, made)));
    enterBody(e, kScratch, slow, slow);
    e.loadSDword(rdx, info(offsetof(CallInfo, toAt)));
    e.storeupd(at(kBase, rdx, 1, -kAhead), xmm(14));
    e.alu32(Enc::Xor, kScratch, kScratch);
    e.ret();
    e.bind(method);
    e.cmpByteImm(at(r9, Lay::kObjType), Lay::kTypeInstance);
    e.jump(NE, local(other));
    e.aluLoad(Enc::Cmp, r8, at(r9, Lay::kInstClass));
    e.loadByte(r8, at(r9, Lay::kObjCore));
    e.jump(NE, local(other));
    e.test(r8, r8);
    e.jump(E, local(enter));
    e.aluLoad(Enc::Cmp, r8, at(kScratch2, static_cast<int32_t>(offsetof(RegionContext, core))));
    e.jump(E, local(enter));
    e.bind(slow);
    e.movImm(kScratch, 3);
    e.jump(local(said));
    e.bind(other);
    e.movImm(kScratch, 1);
    e.jump(local(said));
    e.bind(none);
    e.movImm(kScratch, 2);
    e.bind(said);
    e.test(kScratch, kScratch);
    e.ret();
    (void)own;
    return {"(shared way into a call)", e.flat()};
}
// The callee's code run (native.h, Shared::Go): it in rax, its frame's first slot in the frame register. Its result in xmm14, and equal, where
// it returned one the VM's RETURN takes quickly (no Ref); else unequal, its way out in rax.
SharedCode sharedGo() {
    Encoder e;
    const int left = e.label();
    e.callReg(rax);
    e.mov(rcx, rax);
    e.shiftImm(Enc::Shr, rcx, kOutReturns);
    e.testImm(rcx, 1);
    e.jump(E, local(left));
    e.mov(rcx, rax);
    e.shiftImm(Enc::Shr, rcx, 32);
    e.aluImm(Enc::And, rcx, 0xFFFF);
    e.shiftImm(Enc::Shl, rcx, 4);
    e.cmpByteImm(at(kBase, rcx, 1, -Lay::kValueSize - kAhead), Lay::kKindRef);
    e.jump(E, local(left));
    e.loadupd(xmm(14), at(kBase, rcx, 1, -Lay::kValueSize - kAhead));
    e.alu32(Enc::Xor, rcx, rcx);
    e.ret();
    e.bind(left);
    e.test(kBase, kBase);  // (never zero)
    e.ret();
    return {"(shared call of a callee)", e.flat()};
}

// The way from one region into another (native.h, Shared::Link), as `link` writes it out: the cell in r9, the word this region asks to be
// made again by in rdx (0: none), the context in rbp; rax the code to go on in, 0 for the VM.
SharedCode sharedLink() {
    Encoder e;
    const int no = e.label(), unasked = e.label();
    e.test(rdx, rdx);
    e.jump(E, local(unasked));
    e.aluMemImm(Enc::Cmp, at(rdx), 2);
    e.jump(E, local(no));
    e.bind(unasked);
    followLink(e, [](size_t o) { return at(kScratch2, static_cast<int32_t>(o)); }, no);
    e.ret();
    e.bind(no);
    e.alu32(Enc::Xor, rax, rax);
    e.ret();
    return {"(shared link)", e.flat()};
}
// An object the region kept in registers, made where it leaves (part 8's mkobjat) in the code itself (emitter
// plan part 11): a block of its size from the thread's pool (its list of free ones, else cut from its chunk), the
// plan's ready object copied into it (16 bytes at a time, from the region's constants), its core, at the head of
// the VM's list of objects, its bytes counted (past the count the VM collects at, the VM's flag set: the region
// leaves at its next safe point, where it collects); slot ww_slot = it. The VM's maker (the C++ step) where the
// pool has none at hand, or the class's shape is not the plan's any more.
// (Whether a plan's object is made in the code.)
bool madeInCode(const ObjectPlan& plan) {
    const size_t bytes = plan.ready.size() * 8;
    return bytes != 0 && bytes <= static_cast<size_t>(Lay::kPoolLargest) && bytes % 16 == 0 && plan.shapeAt != nullptr;
}
// It made, to slot `to`; to `slow`, nothing changed, where the class's shape is another now or the thread's pool has no block at hand.
void makeInCode(Encoder& e, const EmitPlace& p, const ObjectPlan& plan, int64_t to, int slow) {
    const size_t bytes = plan.ready.size() * 8;
    const int cut = e.label(), have = e.label(), counted = e.label();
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
    e.storeImm32(slotAt(to), Lay::kKindObj);  // (the kind and its 7 bytes of nothing, then the object: two stores)
    e.store(slotAt(to, 8), kScratch2);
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
// An object made where the code calls its class (0.10.00049: five C++ calls for each before): the class in slot ww_slot the plan's, nothing
// waiting that only the VM's call takes (type arguments, enums being made), then as mkobjq, to slot ww_slot2. Anything else the C++ step's.
// WW_OBJECTS_CALLED=1: all by it.
STEP(mkobj) {
    static const bool called = std::getenv("WW_OBJECTS_CALLED") != nullptr;
    const ObjectPlan& plan = *reinterpret_cast<const ObjectPlan*>(static_cast<intptr_t>(st.ki));
    if (called || !madeInCode(plan)) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(slow));
    e.movImm(kScratch, static_cast<int64_t>(reinterpret_cast<intptr_t>(plan.cls)));
    e.aluLoad(Enc::Cmp, kScratch, slotAt(st.slot, 8));
    e.jump(NE, local(slow));
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch2, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, pendingEnums))));
    e.load32(kScratch2, at(kScratch2));
    e.test(kScratch2, kScratch2);
    e.jump(NE, local(slow));
    e.load(kScratch2, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, pendingTypeArgs))));
    e.aluMemImm(Enc::Cmp, at(kScratch2), 0);
    e.jump(NE, local(slow));
    makeInCode(e, p, plan, st.slot2, slow);
    slowPart(e, slow, st, p);
    return true;
}
// An object of the class in ww_ki with its fields' constants alone, its initializer called on it next (0.10.00058: C++ at each before), where a plan
// of it came with the call (ww_ret), as mkobjq makes one; nothing made where the stack has no room for that call. WW_BLANKS_CALLED=1: C++'s.
STEP(mkblank) {
    static const bool called = std::getenv("WW_BLANKS_CALLED") != nullptr;
    const ObjectPlan* const plan = reinterpret_cast<const ObjectPlan*>(static_cast<intptr_t>(st.ret));
    if (called || plan == nullptr || !madeInCode(*plan)) {
        callStep(e, st, p);
        return true;
    }
    const int slow = e.label();
    e.lea(kScratch, slotAt(st.slot2));
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, stackEnd)));
    e.jump(A, local(slow));
    e.load(kScratch, contextAt(p, offsetof(RegionContext, shared)));
    e.load(kScratch2, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, pendingEnums))));
    e.load32(kScratch2, at(kScratch2));
    e.test(kScratch2, kScratch2);
    e.jump(NE, local(slow));
    e.load(kScratch2, at(kScratch, static_cast<int32_t>(offsetof(RegionShared, pendingTypeArgs))));
    e.aluMemImm(Enc::Cmp, at(kScratch2), 0);
    e.jump(NE, local(slow));
    makeInCode(e, p, *plan, st.slot, slow);
    slowPart(e, slow, st, p);
    return true;
}
// Item I0 of the list kept as values in slot ww_slot = the value in slot ww_slot2 (0.10.00049: a C++ call at each before), as the C++ step
// checks it, here for a list of its core's outside any parallel section; the rest the C++ step's. WW_ITEMS_CALLED=1: all by it.
STEP(setv) {
    if (itemsCalled()) {
        callStep(e, st, p);
        return true;
    }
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
    e.aluLoad(Enc::Cmp, kScratch, contextAt(p, offsetof(RegionContext, band)));
    e.jump(E, local(slow));
    e.cmpByteImm(slotAt(st.slot2), Lay::kKindRef);
    e.jump(E, local(slow));
    e.load(kScratch2, at(kScratch, Lay::kListItems + 8));
    e.aluLoad(Enc::Sub, kScratch2, at(kScratch, Lay::kListItems));
    e.shiftImm(Enc::Shr, kScratch2, 4);
    e.alu(Enc::Cmp, I(st, 0), kScratch2);
    e.jump(AE, local(slow));
    e.load(kScratch, at(kScratch, Lay::kListItems));
    e.mov(kScratch2, I(st, 0));
    e.shiftImm(Enc::Shl, kScratch2, 4);
    e.alu(Enc::Add, kScratch, kScratch2);
    e.loadupd(xmm(14), slotAt(st.slot2));
    e.storeupd(at(kScratch), xmm(14));
    slowPart(e, slow, st, p);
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
    slowPart(e, slow, st, p);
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
    {"boxm", boxm}, {"boxn", boxn}, {"boxq", boxq}, {"boxs", boxs}, {"callnat", callnat}, {"ceili", ceili}, {"cellc", cellc}, {"cellk", cellk}, {"cellv", cellv},
    {"chkbyk", chkbyk}, {"chkbyte", chkbyte}, {"chkcl", chkcl}, {"chkdivi", chkdivi}, {"chkf", chkf}, {"chkgek", chkgek}, {"chki", chki}, {"chkint", chkint},
    {"chkle", chkle}, {"chklist", chklist}, {"chkshift", chkshift}, {"clsflag", clsflag}, {"clsis", clsis}, {"cmpstr", cmpstr}, {"cmpstrk", cmpstrk},
    {"copyslot", copyslot}, {"count", count}, {"ctxk", ctxk}, {"ctxlf", ctxlf}, {"ctxli", ctxli}, {"ctxsf", ctxsf}, {"ctxsi", ctxsi},
    {"cvtfi", cvtfi}, {"cvtif", cvtif}, {"deci", deci}, {"divf", divf}, {"divfk", divfk}, {"divfkr", divfkr}, {"divi", divi}, {"divik", divik},
    {"dstb", dstb}, {"dstf", dstf}, {"dsti", dsti}, {"dstm", dstm}, {"dstn", dstn}, {"dstq", dstq}, {"dsts", dsts}, {"eitherf", eitherf}, {"eqchk", eqchk}, {"eqff", eqff},
    {"eqfk", eqfk}, {"eqii", eqii}, {"eqik", eqik}, {"fitst", fitst}, {"fitsv", fitsv}, {"floori", floori}, {"geff", geff}, {"gefk", gefk}, {"geii", geii},
    {"geik", geik}, {"getg", getg}, {"getpf", getpf}, {"getpi", getpi}, {"getpv", getpv}, {"getuv", getuv}, {"gtff", gtff}, {"gtfk", gtfk},
    {"gtii", gtii}, {"gtik", gtik}, {"hashstr", hashstr}, {"hchkall", hchkall}, {"hchkat", hchkat}, {"hgetpf", hgetpf}, {"hgetpi", hgetpi}, {"hgetpv", hgetpv},
    {"hidxbool", hidxbool}, {"hidxf", hidxf}, {"hidxfk", hidxfk}, {"hidxn16s", hidxn16s}, {"hidxn16u", hidxn16u}, {"hidxn32f", hidxn32f},
    {"hidxn32s", hidxn32s}, {"hidxn32u", hidxn32u}, {"hidxnk16s", hidxnk16s}, {"hidxnk16u", hidxnk16u}, {"hidxnk32f", hidxnk32f},
    {"hidxnk32s", hidxnk32s}, {"hidxnk32u", hidxnk32u}, {"hidxo32", hidxo32}, {"hidxof", hidxof}, {"hidxos", hidxos}, {"hidxow", hidxow}, {"hidxp2h", hidxp2h}, {"hidxp2i", hidxp2i},
    {"hidxp2w", hidxp2w}, {"hidxpb", hidxpb}, {"hidxpf", hidxpf}, {"hidxpi", hidxpi}, {"hidxps", hidxps}, {"hidxsm", hidxsm}, {"hidxv", hidxv}, {"hidxv2", hidxv2},
    {"hidxv4", hidxv4}, {"hidxw", hidxw}, {"hidxwk", hidxwk}, {"hiref", hiref}, {"hldsm", hldsm}, {"homecopy", homecopy}, {"homelf", homelf}, {"homeli", homeli},
    {"homesf", homesf}, {"homesi", homesi}, {"hplacei", hplacei}, {"hpushf", hpushf}, {"hpushi", hpushi}, {"hpushn32f", hpushn32f}, {"hsetbool", hsetbool},
    {"hsetf", hsetf}, {"hsetn32f", hsetn32f}, {"hsetnb16s", hsetnb16s}, {"hsetnb16u", hsetnb16u}, {"hsetnb32s", hsetnb32s}, {"hsetnb32u", hsetnb32u},
    {"hsetni16s", hsetni16s}, {"hsetni16u", hsetni16u}, {"hsetni32s", hsetni32s}, {"hsetni32u", hsetni32u}, {"hseto32", hseto32}, {"hsetof", hsetof}, {"hsetos", hsetos}, {"hsetow", hsetow}, {"hsetsm", hsetsm}, {"hsetv2", hsetv2},
    {"hsetv4", hsetv4}, {"hsetwb", hsetwb}, {"hsetwi", hsetwi}, {"hsizew", hsizew}, {"hstsm", hstsm}, {"hvalpb", hvalpb}, {"hvalpf", hvalpf}, {"hvalph", hvalph},
    {"hvalpi", hvalpi}, {"hvalps", hvalps}, {"hvalpw", hvalpw}, {"idxf", idxf}, {"idxfk", idxfk}, {"idxv", idxv}, {"idxv2", idxv2}, {"idxv4", idxv4}, {"idxvk", idxvk}, {"idxw", idxw}, {"idxwk", idxwk}, {"inci", inci},
    {"inl", inl}, {"inroom", inroom}, {"isent", isent}, {"iskind", iskind}, {"isnull", isnull}, {"iterf", iterf}, {"iteri", iteri}, {"iterv", iterv}, {"jeqff", jeqff}, {"jeqfk", jeqfk},
    {"jeqii", jeqii}, {"jeqik", jeqik}, {"jfalse", jfalse}, {"jgeff", jgeff}, {"jgefk", jgefk}, {"jgeii", jgeii}, {"jgtff", jgtff}, {"jgtfk", jgtfk}, {"jleff", jleff}, {"jlefk", jlefk}, {"jltff", jltff}, {"jltfk", jltfk}, {"jneii", jneii},
    {"jneqff", jneqff}, {"jneqfk", jneqfk}, {"jneqii", jneqii}, {"jneqik", jneqik}, {"jngeff", jngeff}, {"jngefk", jngefk}, {"jngeii", jngeii},
    {"jngeik", jngeik}, {"jngtff", jngtff}, {"jngtfk", jngtfk}, {"jngtii", jngtii}, {"jngtik", jngtik}, {"jninst", jninst}, {"jnleff", jnleff},
    {"jnlefk", jnlefk}, {"jnleii", jnleii}, {"jnleik", jnleik}, {"jnltff", jnltff}, {"jnltfk", jnltfk}, {"jnltii", jnltii}, {"jnltik", jnltik},
    {"jnseen", jnseen}, {"jnval", jnval}, {"jtrue", jtrue}, {"jump", jump}, {"keepl", keepl}, {"leff", leff}, {"lefk", lefk}, {"leii", leii},
    {"leik", leik}, {"link", link}, {"loadf", loadf}, {"loadflag", loadflag}, {"loadi", loadi}, {"lookadd", lookadd}, {"lookf", lookf}, {"lookfh", lookfh}, {"lookfs", lookfs}, {"lookfsh", lookfsh}, {"lookints", lookints}, {"lookns", lookns}, {"looknsh", looknsh}, {"lookp", lookp}, {"lookv", lookv},
    {"lookw", lookw}, {"lookwh", lookwh}, {"loopback", loopback}, {"loopbackc", loopbackc}, {"loopbackn", loopbackn}, {"loopeqii", loopeqii}, {"loopeqik", loopeqik},
    {"loopgeii", loopgeii}, {"loopgeik", loopgeik}, {"loopgtii", loopgtii}, {"loopgtik", loopgtik}, {"loopleii", loopleii}, {"loopleik", loopleik},
    {"loopltii", loopltii}, {"loopltik", loopltik}, {"loopneii", loopneii}, {"loopneik", loopneik}, {"ltff", ltff}, {"ltfk", ltfk}, {"ltii", ltii},
    {"ltik", ltik}, {"lzcnti", lzcnti}, {"m2bits", m2bits}, {"m4bits", m4bits}, {"maxf", maxf}, {"maxi", maxi}, {"minf", minf}, {"mini", mini},
    {"mkblank", mkblank}, {"mkobj", mkobj}, {"mkobjq", mkobjq}, {"mksm", mksm}, {"modfk", modfk}, {"modi", modi}, {"modik", modik}, {"movf", movf}, {"movi", movi}, {"mulf", mulf}, {"mulfk", mulfk}, {"mulfkr", mulfkr},
    {"muli", muli}, {"mulik", mulik}, {"mulikr", mulikr}, {"ncall", ncall}, {"ncallv", ncallv}, {"negf", negf}, {"negi", negi}, {"nleft", nleft},
    {"noflag", noflag}, {"notflag", notflag}, {"notnull", notnull}, {"nullslot", nullslot}, {"numf", numf}, {"objcls", objcls}, {"ori", ori},
    {"orik", orik}, {"packb", packb}, {"pickeqk", pickeqk}, {"pickf", pickf}, {"pickltk", pickltk}, {"plcat", plcat}, {"plcnext", plcnext}, {"poisonslot", poisonslot}, {"popcnti", popcnti}, {"pushf", pushf}, {"pushi", pushi}, {"pusho", pusho},
    {"putsm", putsm}, {"rcntae", rcntae}, {"rcntai", rcntai}, {"rcntde", rcntde}, {"rcntdi", rcntdi}, {"rdbw", rdbw}, {"ret", ret}, {"roundi", roundi},
    {"safepoint", safepoint}, {"sameobj", sameobj}, {"setf", setf}, {"setfalse", setfalse}, {"setfk", setfk}, {"setik", setik}, {"setnull", setnull},
    {"setobj", setobj}, {"setpb", setpb}, {"setpc", setpc}, {"setpf", setpf}, {"setpi", setpi}, {"setpv", setpv}, {"setraw", setraw}, {"settrue", settrue}, {"setuv", setuv}, {"setv", setv},
    {"setv2", setv2}, {"setv4", setv4}, {"setvpb", setvpb}, {"setvpf", setvpf}, {"setvpi", setvpi}, {"setvps", setvps}, {"setwb", setwb}, {"setwi", setwi}, {"shli", shli},
    {"shlik", shlik}, {"shri", shri}, {"shrik", shrik}, {"sizew", sizew}, {"slotk", slotk}, {"sqrtf", sqrtf}, {"storeb", storeb},
    {"storeby", storeby}, {"storef", storef}, {"storei", storei}, {"storew", storew}, {"subf", subf}, {"subfk", subfk}, {"subfkr", subfkr},
    {"subi", subi}, {"subik", subik}, {"subikr", subikr}, {"tof32", tof32}, {"tzcnti", tzcnti}, {"ushr32", ushr32}, {"ushri", ushri},
    {"ushrik", ushrik}, {"v2abs", v2abs}, {"v2add", v2add}, {"v2all", v2all}, {"v2div", v2div}, {"v2eq", v2eq}, {"v2lane", v2lane}, {"v2le", v2le},
    {"v2lt", v2lt}, {"v2max", v2max}, {"v2min", v2min}, {"v2mul", v2mul}, {"v2neg", v2neg}, {"v2sqrt", v2sqrt}, {"v2sub", v2sub}, {"v2sum", v2sum},
    {"v4abs", v4abs}, {"v4add", v4add}, {"v4all", v4all}, {"v4div", v4div}, {"v4eq", v4eq}, {"v4high", v4high}, {"v4lane", v4lane}, {"v4le", v4le},
    {"v4low", v4low}, {"v4lt", v4lt}, {"v4max", v4max}, {"v4min", v4min}, {"v4mul", v4mul}, {"v4neg", v4neg}, {"v4of", v4of}, {"v4sqrt", v4sqrt},
    {"v4sub", v4sub}, {"v4sum", v4sum}, {"valpb", valpb}, {"valpf", valpf}, {"valph", valph}, {"valpi", valpi}, {"valpm", valpm}, {"valpn", valpn},
    {"valpq", valpq}, {"valps", valps}, {"valpw", valpw}, {"vand", vand}, {"vandn", vandn}, {"vcell", vcell}, {"vfirsts", vfirsts},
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
    // Its registers, in its name's order, each of the kind its C++ step's is.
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
    static constexpr std::string_view kWriters[] = {"addi", "subi", "muli", "addik", "addikr", "subik", "subikr", "mulik", "mulikr", "cvtfi"};
    for (const std::string_view w : kWriters)
        if (w == family) return true;
    return false;
}
// The steps' shared code, in the order of native.h's Shared.
std::vector<SharedCode> sharedCode() {
    return {sharedLook(Shared::LookInts), sharedLook(Shared::LookFloats), sharedLook(Shared::LookSingles), sharedLook(Shared::LookInt32s), sharedLink(), sharedEnter(), sharedMethod(), sharedGo()};
}
int emittedRegisters(std::string_view family) {
    const CalledFamily* f = calledFamily(family);
    return f != nullptr ? f->count : family == "ret" ? 0 : -1;
}

}  // namespace ww::native
