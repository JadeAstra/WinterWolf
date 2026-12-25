// The x86-64 encoder (emitter plan part 2, plans/emitter-plan.html): the instructions native code
// writes itself, as their bytes, where a step's stencil was copied before. Plain C++, of no
// compiler's: what it writes is checked, form by form, against the bytes an assembler made once
// (x64_forms.h, written by tools/emitter/forms.ww; ww --native-check).
//
// An encoder writes one step's code, or a region's, as pieces: bytes, then a jump that may go to
// a label of its own, or to one the region places (a step, a way out). Where such a jump lands is
// known only as the region is laid out, and so is whether it reaches in 8 bits; the region's
// assembler (native.cpp) lays the pieces out and gives each jump its size.
//
// What is known only as the program runs (a counter's word, a class, a C++ function of ww's)
// reaches the encoder as a named reference, never as a bare number (the plan's rule): the encoder
// records it with what it names, and the region's last step decides how it is reached (made as
// the program runs, its number written into the instruction).
#pragma once

#include <cstdint>
#include <functional>
#include <cstring>
#include <string>
#include <vector>

#include "encoding.h"

namespace ww::native::x64 {

enum Reg : uint8_t { rax, rcx, rdx, rbx, rsp, rbp, rsi, rdi, r8, r9, r10, r11, r12, r13, r14, r15, noReg = 0xFF };
struct Xmm {
    uint8_t n;
};
constexpr Xmm xmm(int n) { return Xmm{static_cast<uint8_t>(n)}; }

// The processor's conditions, in its own order (a condition's opposite is it with bit 0 turned).
enum Cond : uint8_t { O, NO, B, AE, E, NE, BE, A, S, NS, P, NP, L, GE, LE, G, Always = 0xFF };
constexpr Cond opposite(Cond c) { return static_cast<Cond>(c ^ 1); }

// A place in memory: base + index * scale + disp; or, with rip set, a constant of the region's
// (16 bytes, kept after its code, read relative to the instruction).
struct Mem {
    Reg base = noReg;
    Reg index = noReg;
    uint8_t scale = 1;
    int32_t disp = 0;
};
constexpr Mem at(Reg base, int32_t disp = 0) { return Mem{base, noReg, 1, disp}; }
constexpr Mem at(Reg base, Reg index, uint8_t scale, int32_t disp = 0) { return Mem{base, index, scale, disp}; }

// The named references and jumps' targets, as both encoders have them (encoding.h).
using native::Ref;
using native::RefKind;
using native::refName;
using native::Target;
using native::local;
using native::next;
using native::region;
using native::exit;

// The encoder against the bytes an assembler made of each form (x64_forms.h): what is wrong, or "".
std::string checkForms();
size_t formCount();

// A run of bytes with no jump in it, then (where `cond` is set) a jump; a label of the encoder's
// own placed at its start, where `label` is not -1.
struct Piece {
    std::vector<uint8_t> code;
    // A constant of 16 bytes (or more) the code reads relative to itself: the 32 bits at `at`, the
    // instruction's bytes after them `after`.
    struct Constant {
        uint32_t at;
        uint8_t after;
        std::vector<uint8_t> data;  // 16 bytes, or a multiple of 16 (a called step's constants)
    };
    std::vector<Constant> constants;
    // A named reference's 64 bits at `at`.
    struct Use {
        uint32_t at;
        Ref ref;
    };
    std::vector<Use> refs;
    int label = -1;
    Cond cond = Always;
    bool jumps = false;
    Target target{Target::Next, -1};
    // Code seldom run (part 4): laid after the region's other code, out of the way of what runs.
    bool cold = false;
};

// A piece's jump, as the region's assembler lays it out (native.cpp, as arm64.h's): its condition,
// whether it goes always, its bytes short (8 bits) or wide (32), and whether the short form at
// `from` reaches `to`.
struct Jump {
    Cond cond = Always;
};
inline Jump jumpOf(const Piece& p) { return Jump{p.cond}; }
inline bool always(const Jump& j) { return j.cond == Always; }
inline size_t jumpBytes(const Jump& j, bool wide) { return !wide ? 2 : j.cond == Always ? 5 : 6; }
inline bool reaches(const Jump&, size_t from, size_t to) {
    const int64_t d = static_cast<int64_t>(to) - static_cast<int64_t>(from + 2);
    return d >= -128 && d <= 127;
}
void writeJump(uint8_t* mem, size_t place, const Jump& j, bool wide, size_t to);
// A constant's place written into the instruction that reads it (the piece's at `piece`).
void writeConstant(uint8_t* mem, size_t piece, const Piece::Constant& c, size_t constantAt);
// A named reference's number written into its instruction.
inline void writeRef(uint8_t* mem, size_t at, uint64_t value) { std::memcpy(mem + at, &value, 8); }
// No-ops filling `bytes`.
void fill(uint8_t* mem, size_t bytes);
// What fills the room no code is in: int3.
constexpr uint8_t kFillByte = 0xCC;

class Encoder {
public:
    Encoder() { pieces_.emplace_back(); }

    // ---- What was written ----
    const std::vector<Piece>& pieces() const { return pieces_; }
    std::vector<Piece>& pieces() { return pieces_; }  // (to be taken, as the region is laid out)
    // The bytes alone, every jump written in 32 bits to a target 0 bytes on, and labels of the
    // encoder's own resolved (the test of the forms; a step's code is laid out by the region).
    std::vector<uint8_t> flat() const;
    int label() { return nextLabel_++; }
    void bind(int label);
    int labels() const { return nextLabel_; }
    // Whether an instruction written names r10 (or xmm10, as numbers go), or calls anything.
    bool namesScratch() const { return namesScratch_; }
    // What follows is seldom run (an overflow undone, say), laid out of the way after the region's
    // code: reached only by jumps, each of its pieces ending in a jump of its own. The code before
    // it ends in a jump too (to next(): nothing, where the next step follows).
    void cold();
    // Code to be written cold once the step's own is (from what is written before the step's end; each piece ends in a jump).
    void later(std::function<void()> write) { later_.push_back(std::move(write)); }
    // The step's own written: that code now, after a jump to the next step where the step goes on to it (`through`). Whether there was any.
    bool laid(bool through) {
        if (later_.empty()) return false;
        if (through) jump(next());
        if (!cold_) cold();
        for (size_t i = 0; i < later_.size(); i++) later_[i]();
        later_.clear();
        return true;
    }
    // Where a jump to the next step goes instead, a label of the step's own (-1: to the next step).
    int nextIs = -1;
    // The next instruction, d = d op s, reads `a` in d's place and leaves it as it is: AVX's form of three registers, where the
    // processor has it (false where not: nothing is said). A copy of `a` to d right before such an instruction is taken back and
    // the two written as this one by themselves (three, x64.cpp); this is for where s is d.
    bool first(Xmm a);
    // The last thing written, where it loads a float register from memory: the register, the place, how many bytes, and where the
    // load is written (0.10.00002). Given to the next step's encoder where nothing after that step's instruction reads the register,
    // d = a op s with s that register, AVX's form reads the memory itself; the load is then taken back (native.cpp, finish).
    struct Loaded {
        int n = -1;
        Mem from;
        int bytes = 0;
        size_t piece = 0, start = 0, end = 0;
    };
    const Loaded* loadedLast() const { return loaded_.n >= 0 && loaded_.piece == pieces_.size() && loaded_.end == pieces_.back().code.size() ? &loaded_ : nullptr; }
    void give(const Loaded& l) { given_ = l; }
    bool given(Xmm x) const { return given_.n == x.n; }
    bool took() const { return took_; }  // (the memory read in place of the register)

    // ---- Moves ----
    void mov(Reg d, Reg s);                    // mov r64, r64
    void mov32(Reg d, Reg s);                  // mov r32, r32 (the upper half cleared)
    void movImm(Reg d, int64_t v);             // the shortest of the three below (none clears flags)
    void movImm32(Reg d, int32_t v);           // mov r64, imm32 (sign-extended)
    void movImmU32(Reg d, uint32_t v);         // mov r32, imm32 (zero-extended)
    void movImm64(Reg d, int64_t v);           // movabs r64, imm64
    void movRef(Reg d, const Ref& r);          // movabs r64, a named reference
    void load(Reg d, const Mem& m);            // mov r64, [m]
    void load32(Reg d, const Mem& m);          // mov r32, [m]
    void loadByte(Reg d, const Mem& m);        // movzx r32, byte [m]
    void loadSByte(Reg d, const Mem& m);       // movsx r64, byte [m]
    void loadWord16(Reg d, const Mem& m);      // movzx r32, word [m]
    void loadSWord16(Reg d, const Mem& m);     // movsx r64, word [m]
    void loadSDword(Reg d, const Mem& m);      // movsxd r64, dword [m]
    void store(const Mem& m, Reg s);           // mov [m], r64
    void store32(const Mem& m, Reg s);         // mov [m], r32
    void store16(const Mem& m, Reg s);         // mov [m], r16
    void storeByte(const Mem& m, Reg s);       // mov [m], r8
    void storeImm32(const Mem& m, int32_t v);  // mov qword [m], imm32
    // A value (16 bytes, in an XMM register) stored into an object, a list or a map: every such
    // store a step writes comes here, the place a collector of young objects puts its write
    // barrier (emitter plan part 2). A frame's slot is no object's: its stores are plain.
    void storeValueInto(const Mem& m, Xmm value);
    void storeByteImm(const Mem& m, uint8_t v);  // mov byte [m], imm8
    void lea(Reg d, const Mem& m);
    void movzxByte(Reg d, Reg s);              // movzx r32, r8
    void cmov(Cond c, Reg d, Reg s);
    void set(Cond c, Reg d);                   // setcc r8

    // ---- Whole numbers ----
    // ALU operations on two registers, a register and an immediate, a register and memory.
    enum Alu : uint8_t { Add = 0, Or = 1, Adc = 2, Sbb = 3, And = 4, Sub = 5, Xor = 6, Cmp = 7 };
    void alu(Alu op, Reg d, Reg s);              // op r64, r64
    void alu32(Alu op, Reg d, Reg s);            // op r32, r32
    void aluImm(Alu op, Reg d, int32_t v);       // op r64, imm8 / imm32
    void aluLoad(Alu op, Reg d, const Mem& m);   // op r64, [m]
    void aluStore(Alu op, const Mem& m, Reg s);  // op [m], r64
    void cmp32MemImm(const Mem& m, int32_t v);         // cmp dword [m], imm32
    void aluMemImm(Alu op, const Mem& m, int32_t v);  // op qword [m], imm8 / imm32
    void cmpByteImm(const Mem& m, uint8_t v);    // cmp byte [m], imm8
    void test(Reg a, Reg b);                     // test r64, r64
    void test32(Reg a, Reg b);                   // test r32, r32
    void testByte(Reg a, Reg b);                 // test r8, r8
    void testImm(Reg a, int32_t v);              // test r64, imm32
    void testByteMemImm(const Mem& m, uint8_t v);  // test byte [m], imm8
    void imul(Reg d, Reg s);                     // imul r64, r64
    void imulImm(Reg d, Reg s, int32_t v);       // imul r64, r64, imm8 / imm32
    void neg(Reg d);
    void notReg(Reg d);
    void inc(Reg d);
    void dec(Reg d);
    void incMem(const Mem& m);                   // inc qword [m]
    void cqo();
    void idiv(Reg s);
    void imulWide(Reg s);                        // imul r64: rdx:rax = rax * s
    void div32(Reg s);                           // div r32: eax = edx:eax / s, edx what is left (the upper halves cleared)
    void div(Reg s);
    enum Shift : uint8_t { Rol = 0, Ror = 1, Shl = 4, Shr = 5, Sar = 7 };
    void shiftCl(Shift op, Reg d);               // op r64, cl
    void shiftImm(Shift op, Reg d, uint8_t n);   // op r64, n (D1 for 1)
    void bswap(Reg d);
    void popcnt(Reg d, Reg s);
    void lzcnt(Reg d, Reg s);
    void tzcnt(Reg d, Reg s);

    // ---- Floats (SSE2) ----
    void movsd(Xmm d, Xmm s);                    // the low half moved, the high one kept
    void movapd(Xmm d, Xmm s);
    void loadsd(Xmm d, const Mem& m);            // movsd xmm, [m] (the high half cleared)
    void storesd(const Mem& m, Xmm s);
    void loadss(Xmm d, const Mem& m);            // movss xmm, [m] (the rest cleared)
    void storess(const Mem& m, Xmm s);
    void movlpdLoad(Xmm d, const Mem& m);        // movlpd xmm, [m]: the low half, the high kept
    void movhpdLoad(Xmm d, const Mem& m);        // movhpd xmm, [m]: the high half, the low kept
    void movhpdStore(const Mem& m, Xmm s);       // movhpd [m], xmm
    void loadupd(Xmm d, const Mem& m);           // movdqu xmm, [m]
    void storeupd(const Mem& m, Xmm s);          // movdqu [m], xmm
    void loadapd(Xmm d, const Mem& m);           // movdqa xmm, [m]
    void movqToXmm(Xmm d, Reg s);                // movq xmm, r64
    void movqFromXmm(Reg d, Xmm s);              // movq r64, xmm
    enum Sse : uint8_t { Sqrt = 0x51, AddF = 0x58, MulF = 0x59, SubF = 0x5C, MinF = 0x5D, DivF = 0x5E, MaxF = 0x5F };
    void sd(Sse op, Xmm d, Xmm s);               // op sd xmm, xmm
    void sdLoad(Sse op, Xmm d, const Mem& m);    // op sd xmm, [m]
    void pd(Sse op, Xmm d, Xmm s);               // op pd xmm, xmm
    void ucomisd(Xmm a, Xmm b);
    void ucomisdLoad(Xmm a, const Mem& m);
    void cvtsi2sd(Xmm d, Reg s);                 // cvtsi2sd xmm, r64
    void cvttsd2si(Reg d, Xmm s);                // cvttsd2si r64, xmm
    void cvtsd2ss(Xmm d, Xmm s);
    void cvtss2sd(Xmm d, Xmm s);
    void xorpd(Xmm d, Xmm s);
    void andpd(Xmm d, Xmm s);
    void andpdLoad(Xmm d, const Mem& m);
    void xorpdLoad(Xmm d, const Mem& m);
    void unpcklpd(Xmm d, Xmm s);                 // d = {d.low, s.low}
    void unpckhpd(Xmm d, Xmm s);                 // d = {d.high, s.high}
    void punpcklqdq(Xmm d, Xmm s);
    void movhlps(Xmm d, Xmm s);                  // d.low = s.high
    void movlhps(Xmm d, Xmm s);                  // d.high = s.low
    void shufpd(Xmm d, Xmm s, uint8_t imm);
    void pxor(Xmm d, Xmm s);
    void cmpsd(Xmm d, Xmm s, uint8_t pred);      // cmpsd xmm, xmm, pred (0 eq, 1 lt, 2 le, 4 neq, ...)
    void roundsd(Xmm d, Xmm s, uint8_t mode);    // SSE4.1: only where the processor has it
    // Four 32-bit floats, or two floats, at once (0.9.50408: Float4 and Float2, wide_x64.inc).
    void ps(Sse op, Xmm d, Xmm s);               // op ps xmm, xmm
    void cvtps2pd(Xmm d, Xmm s);                 // the two low 32-bit floats as two floats
    void unpcklps(Xmm d, Xmm s);                 // d.x, s.x, d.y, s.y
    void unpckhps(Xmm d, Xmm s);                 // d.z, s.z, d.w, s.w
    void packssdw(Xmm d, Xmm s);                 // eight 16-bit numbers of two times four of 32
    void packsswb(Xmm d, Xmm s);                 // sixteen bytes of two times eight of 16
    void punpcklbw(Xmm d, Xmm s);                // the low bytes of both by turns
    void punpcklwd(Xmm d, Xmm s);                // the low 16-bit numbers of both by turns
    void punpckldq(Xmm d, Xmm s);                // the low 32-bit numbers of both by turns
    void pcmpgtd(Xmm d, Xmm s);                  // each 32-bit number all ones where d > s, else 0
    void pand(Xmm d, Xmm s);
    void pandn(Xmm d, Xmm s);                    // ~d & s
    void por(Xmm d, Xmm s);
    void cmpps(Xmm d, Xmm s, uint8_t pred);
    void cmppd(Xmm d, Xmm s, uint8_t pred);
    void shufps(Xmm d, Xmm s, uint8_t imm);
    void pshufd(Xmm d, Xmm s, uint8_t imm);
    void movmskps(Reg d, Xmm s);                 // the sign bits of the four, bits 0 to 3
    void movmskpd(Reg d, Xmm s);                 // and of the two

    // ---- Constants kept after the code (16 bytes, read relative to the instruction) ----
    // The address operand of a constant: written by the instruction functions given `k`.
    void loadupdK(Xmm d, const uint8_t (&data)[16]);  // movdqu xmm, [rip + constant]
    void loadapdK(Xmm d, const uint8_t (&data)[16]);  // movdqa xmm, [rip + constant]
    void loadsdK(Xmm d, double v);                    // movsd xmm, [rip + constant]
    void sdK(Sse op, Xmm d, double v);                // op sd xmm, [rip + constant]
    void ucomisdK(Xmm a, double v);
    void loadK(Reg d, int64_t v);                     // mov r64, [rip + constant]
    void andpdK(Xmm d, const uint8_t (&data)[16]);  // andpd xmm, [rip + constant]
    void xorpdK(Xmm d, const uint8_t (&data)[16]);  // xorpd xmm, [rip + constant]
    void leaK(Reg d, const void* data, size_t bytes);   // lea r64, [rip + constant] (bytes a multiple of 16)

    // ---- Jumps and calls ----
    void jump(const Target& t);                       // jmp, its size decided as the region is laid out
    void jump(Cond c, const Target& t);               // jcc
    void ret();
    void callReg(Reg r);                              // call r64
    void jumpReg(Reg r);                              // jmp r64
    void push(Reg r);
    void pop(Reg r);
    void nop(int bytes);                              // the fewest no-ops that fill `bytes`
    void ud2();

    // Raw bytes (the forms' test, and the steps' rarest instructions).
    void bytes(std::initializer_list<uint8_t> b) {
        for (uint8_t x : b) byte(x);
    }

private:
    std::vector<Piece> pieces_;
    bool shares_ = true;  // (constants of the one table, x64.cpp's constantPlace)
    int nextLabel_ = 0;
    bool namesScratch_ = false;
    std::vector<std::function<void()>> later_;
    bool cold_ = false;  // what is written now is cold()
    // The last copy of one float register to another (movapd): its registers, and where it is written.
    struct Copied {
        int d = -1, a = -1;
        size_t piece = 0, from = 0, to = 0;
    } copied_;
    int first_ = -1;  // first()'s register
    Loaded loaded_, given_;
    bool took_ = false;
    void loaded(Xmm d, const Mem& m, int bytes, size_t start) { loaded_ = Loaded{d.n, m, bytes, pieces_.size(), start, code().size()}; }
    static bool threeForm(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, bool memory);
    int three(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t d, bool memory);
    void vex(uint8_t opPrefix, uint8_t op, uint8_t reg, uint8_t index, uint8_t base, uint8_t a);

    std::vector<uint8_t>& code() { return pieces_.back().code; }
    void byte(uint8_t b) { code().push_back(b); }
    void dword(uint32_t v) {
        for (int i = 0; i < 4; i++) byte(static_cast<uint8_t>(v >> (8 * i)));
    }
    void qword(uint64_t v) {
        for (int i = 0; i < 8; i++) byte(static_cast<uint8_t>(v >> (8 * i)));
    }
    // REX: W, the reg field's register, the memory's index and base (or the rm register); `byteReg`
    // where an 8-bit register of 4 to 7 is named (spl, bpl, sil, dil need a REX).
    void rex(bool w, uint8_t reg, uint8_t index, uint8_t base, bool byteReg = false);
    void rr(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t reg, uint8_t rm, bool byteRegs = false);
    void rm(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t reg, const Mem& m, uint8_t immBytes = 0, bool byteReg = false);
    void modrmMem(uint8_t reg, const Mem& m);
    // An instruction whose memory operand is a constant: its rel32 left to fill.
    void ripConstant(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t reg, const uint8_t* data, uint8_t immBytes = 0);
};

}  // namespace ww::native::x64
