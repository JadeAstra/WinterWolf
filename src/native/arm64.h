// The AArch64 encoder (emitter plan part 5, plans/emitter-plan.html): the instructions native code
// writes itself on ARM64, as their words, beside the x86-64 encoder (x64.h) under the same steps'
// names. Plain C++ of no compiler's: what it writes is checked, form by form, against the words an
// assembler made once (arm64_forms.h, written by tools/emitter/forms_arm64.ww; ww --native-check,
// on every processor, since the encoder only writes bytes).
//
// As x64.h's, an encoder writes a step's code as pieces: instructions, then a jump that may go to
// a label of its own or to one the region places; the region's assembler (native.cpp) lays the
// pieces out and gives each jump its form (b.cond reaches a megabyte, tbz 32 KB: past that, the
// opposite test over a b). What is known only as the program runs reaches it by name (encoding.h).
//
// Every instruction is four bytes. Register 31 is the zero register (xzr) in most instructions
// and the stack pointer (sp) where an instruction says so: each function below says which.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "encoding.h"

namespace ww::native::arm64 {

using native::Ref;
using native::RefKind;
using native::refName;
using native::Target;
using native::local;
using native::next;
using native::region;
using native::exit;

enum Reg : uint8_t {
    x0, x1, x2, x3, x4, x5, x6, x7, x8, x9, x10, x11, x12, x13, x14, x15,
    x16, x17, x18, x19, x20, x21, x22, x23, x24, x25, x26, x27, x28, fp, lr,
    zr = 31,  // xzr: where an instruction reads or writes the zero register
    sp = 31,  // where an instruction takes register 31 as the stack pointer
    noReg = 0xFF
};
// A SIMD and float register: its low 64 bits a double (d), its low 32 a float (s), all 128 (q).
struct VReg {
    uint8_t n;
};
constexpr VReg v(int n) { return VReg{static_cast<uint8_t>(n)}; }

// The processor's conditions, in its own order (a condition's opposite is it with bit 0 turned).
// After a comparison of whole numbers: EQ NE, signed LT GE GT LE, unsigned LO HS HI LS, overflow VS
// VC. After fcmp: EQ, NE (also where unordered), MI (less), LS (less or equal), GT, GE; VS where
// either is a NaN; HI (greater or unordered), LT (less or unordered).
enum Cond : uint8_t { EQ, NE, HS, LO, MI, PL, VS, VC, HI, LS, GE, LT, GT, LE, AL, NV, Always = 0xFF };
constexpr Cond opposite(Cond c) { return static_cast<Cond>(c ^ 1); }

// A place in memory: base + disp, or base + (index << shift) (shift 0, or the size's log 2). Base
// 31 is sp. A displacement an instruction cannot hold is the step's to make otherwise (the encoder
// throws: it takes no register of its own).
struct Mem {
    Reg base = noReg;
    Reg index = noReg;
    uint8_t shift = 0;
    int32_t disp = 0;
};
constexpr Mem at(Reg base, int32_t disp = 0) { return Mem{base, noReg, 0, disp}; }
constexpr Mem at(Reg base, Reg index, uint8_t shift) { return Mem{base, index, shift, 0}; }

// The encoder's forms against the words an assembler made of each (arm64_forms.h): what is wrong, or "".
std::string checkForms();
size_t formCount();
// The 13-bit field (N, immr, imms) of a logical instruction's immediate where `v` has one at
// `bits` (32 or 64); -1 where not.
int logicalImmediate(uint64_t v, int bits);
// Whether `v` is a constant fmov takes (imm8).
bool floatImmediate(double v, uint8_t* imm8 = nullptr);

// How a jump tests: on the flags (b.cond, or b where `cond` is Always), or a register (cbz and cbnz
// on the whole of it, or its low 32 bits; tbz and tbnz on one bit).
enum class Test : uint8_t { Flags, Cbz, Cbnz, Tbz, Tbnz };

struct Piece {
    std::vector<uint8_t> code;  // whole instructions
    // A constant (8 bytes, 16, or a called step's 64) kept after the code and read relative to the
    // instruction at `at`: by ldr (literal) where `adr` is false, its address made by adr where true.
    struct Constant {
        uint32_t at;
        bool adr;
        std::vector<uint8_t> data;
    };
    std::vector<Constant> constants;
    // A named reference's 64 bits, made at `at` by movz and three movk.
    struct Use {
        uint32_t at;
        Ref ref;
    };
    std::vector<Use> refs;
    int label = -1;
    Cond cond = Always;
    Test test = Test::Flags;
    Reg testReg = zr;
    uint8_t testBit = 0;   // tbz and tbnz: the bit; cbz and cbnz: 32 where the low 32 bits alone
    bool jumps = false;
    Target target{Target::Next, -1};
    bool cold = false;
};

// A piece's jump, as the region's assembler lays it out (native.cpp): what it tests, and whether
// it is a b alone (goes always).
struct Jump {
    Cond cond = Always;
    Test test = Test::Flags;
    Reg reg = zr;
    uint8_t bit = 0;
};
inline Jump jumpOf(const Piece& p) { return Jump{p.cond, p.test, p.testReg, p.testBit}; }
inline bool always(const Jump& j) { return j.test == Test::Flags && j.cond == Always; }
// Its bytes: 4 where it reaches, 8 (the opposite test over a b) where a test's does not.
inline size_t jumpBytes(const Jump& j, bool wide) { return wide && !always(j) ? 8 : 4; }
// Whether its short form, at `from`, reaches `to`.
bool reaches(const Jump& j, size_t from, size_t to);
void writeJump(uint8_t* mem, size_t place, const Jump& j, bool wide, size_t to);
// A constant's place written into the instruction that reads it (the piece's at `piece`).
void writeConstant(uint8_t* mem, size_t piece, const Piece::Constant& c, size_t constantAt);
// A named reference's number written into its four instructions.
void writeRef(uint8_t* mem, size_t at, uint64_t value);
// No-ops filling `bytes` (a multiple of 4).
void fill(uint8_t* mem, size_t bytes);
// What fills the room no code is in: udf, which stops whatever runs into it.
constexpr uint8_t kFillByte = 0x00;

class Encoder {
public:
    Encoder() { pieces_.emplace_back(); }

    // ---- What was written ----
    const std::vector<Piece>& pieces() const { return pieces_; }
    std::vector<Piece>& pieces() { return pieces_; }  // (to be taken, as the region is laid out)
    // The words alone, every jump short and to a target 0 bytes on, its own labels resolved.
    std::vector<uint8_t> flat() const;
    int label() { return nextLabel_++; }
    void bind(int label);
    int labels() const { return nextLabel_; }
    void cold();  // as x64.h's

    // Raw: one instruction's word.
    void word(uint32_t w) {
        for (int i = 0; i < 4; i++) code().push_back(static_cast<uint8_t>(w >> (8 * i)));
    }

    // ---- Moves ----
    void mov(Reg d, Reg s);                   // orr d, xzr, s
    void mov32(Reg d, Reg s);                 // orr wd, wzr, ws (the upper half cleared)
    void movSp(Reg d, Reg s);                 // add d, s, #0 (either may be sp)
    void movImm(Reg d, int64_t v);            // the fewest instructions (1 to 4)
    void movz(Reg d, uint16_t v, int hw);     // movz d, #v, lsl 16 hw
    void movn(Reg d, uint16_t v, int hw);
    void movk(Reg d, uint16_t v, int hw);
    void movRef(Reg d, const Ref& r);         // movz and three movk: a named reference
    // Loads and stores; a byte's, a half's and a word's loads zero-extended unless signed (to 64).
    void load(Reg d, const Mem& m);           // ldr x
    void loadAcquire(Reg d, Reg base);        // ldar x (an acquire: no later load of this thread seen before it)
    void load32(Reg d, const Mem& m);         // ldr w
    void loadByte(Reg d, const Mem& m);       // ldrb
    void loadSByte(Reg d, const Mem& m);      // ldrsb x
    void loadHalf(Reg d, const Mem& m);       // ldrh
    void loadSHalf(Reg d, const Mem& m);      // ldrsh x
    void loadSWord(Reg d, const Mem& m);      // ldrsw
    void store(const Mem& m, Reg s);          // str x
    void store32(const Mem& m, Reg s);        // str w
    void store16(const Mem& m, Reg s);        // strh
    void storeByte(const Mem& m, Reg s);      // strb
    // Two registers at once (disp a multiple of 8 from -512 to 504).
    void loadPair(Reg a, Reg b, const Mem& m);   // ldp
    void storePair(const Mem& m, Reg a, Reg b);  // stp
    void storePairPre(Reg base, int32_t disp, Reg a, Reg b);  // stp a, b, [base, #disp]!
    void loadPairPost(Reg a, Reg b, Reg base, int32_t disp);  // ldp a, b, [base], #disp
    // A value (16 bytes, in a q register) stored into an object, a list or a map: as x64.h's
    // storeValueInto, the place a collector of young objects puts its write barrier.
    void storeValueInto(const Mem& m, VReg value);
    void adr(Reg d, int32_t bytes);           // adr d, . + bytes

    // ---- Whole numbers (64 bits; the 32 forms on the low halves, the upper half cleared) ----
    enum Alu : uint8_t { Add, Adds, Sub, Subs, And, Ands, Orr, Eor, Bic, Orn };
    // d = n op (m shifted): shift 0 lsl, 1 lsr, 2 asr (and, orr, eor, bic, orn also 3 ror).
    void alu(Alu op, Reg d, Reg n, Reg m, int shift = 0, int amount = 0);
    void alu32(Alu op, Reg d, Reg n, Reg m, int shift = 0, int amount = 0);
    // d = n + or - an immediate of 12 bits, or of 12 bits shifted 12; n (and d, but for adds and
    // subs) may be sp. False where `v` fits neither (nothing written).
    bool addImm(Alu op, Reg d, Reg n, int64_t v);
    // d = n and, orr, eor or ands a logical immediate. False where `v` is none (nothing written).
    bool logicImm(Alu op, Reg d, Reg n, uint64_t v);
    bool logicImm32(Alu op, Reg d, Reg n, uint32_t v);
    void cmp(Reg n, Reg m) { alu(Subs, zr, n, m); }
    void cmn(Reg n, Reg m) { alu(Adds, zr, n, m); }
    void tst(Reg n, Reg m) { alu(Ands, zr, n, m); }
    void neg(Reg d, Reg m) { alu(Sub, d, zr, m); }
    void negs(Reg d, Reg m) { alu(Subs, d, zr, m); }
    void mvn(Reg d, Reg m) { alu(Orn, d, zr, m); }
    void madd(Reg d, Reg n, Reg m, Reg a);    // d = a + n * m
    void msub(Reg d, Reg n, Reg m, Reg a);    // d = a - n * m
    void mul(Reg d, Reg n, Reg m) { madd(d, n, m, zr); }
    void smulh(Reg d, Reg n, Reg m);          // the high 64 bits of the signed product
    void umulh(Reg d, Reg n, Reg m);
    void sdiv(Reg d, Reg n, Reg m);           // 0 for a division by 0; INT64_MIN / -1 is INT64_MIN
    void udiv(Reg d, Reg n, Reg m);
    enum Shift : uint8_t { Lsl, Lsr, Asr, Ror };
    void shiftBy(Shift op, Reg d, Reg n, Reg m);  // lslv, lsrv, asrv, rorv: by m & 63
    void shiftImm(Shift op, Reg d, Reg n, int s); // lsl, lsr, asr, ror by s (0 to 63)
    void ubfm(Reg d, Reg n, int immr, int imms);
    void sbfm(Reg d, Reg n, int immr, int imms);
    void ubfm32(Reg d, Reg n, int immr, int imms);
    void sxtb(Reg d, Reg n) { sbfm(d, n, 0, 7); }
    void sxth(Reg d, Reg n) { sbfm(d, n, 0, 15); }
    void sxtw(Reg d, Reg n) { sbfm(d, n, 0, 31); }
    void uxtb(Reg d, Reg n) { ubfm32(d, n, 0, 7); }
    void uxth(Reg d, Reg n) { ubfm32(d, n, 0, 15); }
    void csel(Cond c, Reg d, Reg n, Reg m);   // d = c ? n : m
    void csinc(Cond c, Reg d, Reg n, Reg m);  // d = c ? n : m + 1
    void csinv(Cond c, Reg d, Reg n, Reg m);
    void csneg(Cond c, Reg d, Reg n, Reg m);
    void cset(Cond c, Reg d) { csinc(opposite(c), d, zr, zr); }
    void csetm(Cond c, Reg d) { csinv(opposite(c), d, zr, zr); }
    void clz(Reg d, Reg n);
    void rbit(Reg d, Reg n);
    void rev(Reg d, Reg n);

    // ---- Floats (doubles in d registers; s the 32-bit floats) ----
    void fmov(VReg d, VReg s);                // fmov dd, dn
    void fmovToX(Reg d, VReg s);              // fmov xd, dn
    void fmovFromX(VReg d, Reg s);            // fmov dd, xn
    void fmovImm(VReg d, uint8_t imm8);       // fmov dd, #imm (floatImmediate's)
    void loadD(VReg d, const Mem& m);         // ldr d
    void storeD(const Mem& m, VReg s);        // str d
    void loadS(VReg d, const Mem& m);         // ldr s
    void storeS(const Mem& m, VReg s);        // str s
    void loadQ(VReg d, const Mem& m);         // ldr q
    void storeQ(const Mem& m, VReg s);        // str q
    void loadPairD(VReg a, VReg b, const Mem& m);
    void storePairD(const Mem& m, VReg a, VReg b);
    void loadPairQ(VReg a, VReg b, const Mem& m);
    void storePairQ(const Mem& m, VReg a, VReg b);
    enum Fop : uint8_t { Fmul, Fdiv, Fadd, Fsub, Fmax, Fmin, Fmaxnm, Fminnm };
    void fop(Fop op, VReg d, VReg n, VReg m);  // d = n op m
    enum Funary : uint8_t { Fabs, Fneg, Fsqrt, Frintn, Frintp, Frintm, Frintz, Frinta };
    void funary(Funary op, VReg d, VReg n);
    void fcmp(VReg n, VReg m);
    void fcmpZero(VReg n);
    void fcsel(Cond c, VReg d, VReg n, VReg m);
    void scvtf(VReg d, Reg n);                // a whole number to a double
    void fcvtzs(Reg d, VReg n);               // a double to a whole number, toward 0, saturating (a NaN 0)
    void fcvtms(Reg d, VReg n);               // toward minus infinity, likewise
    void fcvtps(Reg d, VReg n);               // toward plus infinity
    void fcvtSD(VReg d, VReg n);              // fcvt sd, dn: a double made a 32-bit float
    void fcvtDS(VReg d, VReg n);              // fcvt dd, sn
    // The whole 128 bits: moved, zeroed, an element moved in or out.
    void movV(VReg d, VReg s);                // mov vd.16b, vn.16b
    void zeroV(VReg d);                       // movi vd.2d, #0
    void insX(VReg d, int element, Reg s);    // mov vd.d[element], xn
    void umovX(Reg d, VReg s, int element);   // mov xd, vn.d[element]
    void insV(VReg d, int element, VReg s, int from);  // mov vd.d[element], vn.d[from]
    void cnt8(VReg d, VReg s);                // cnt vd.8b, vn.8b
    void addv8(VReg d, VReg s);               // addv bd, vn.8b
    // Several numbers at once, in a whole register (0.9.50408): 4 32-bit floats, 2 floats, or bits.
    enum Vop : uint8_t { Fadd4, Fadd2, Fsub4, Fsub2, Fmul4, Fmul2, Fdiv4, Fdiv2, Fcmeq4, Fcmeq2, Fcmgt4, Fcmgt2, Fcmge4, Fcmge2, Vand, Vbic, Vorr, Bsl, Zip1s, Zip2s, Zip1d, Zip2d, Cmtst4, Cmtst2 };
    void vop(Vop op, VReg d, VReg n, VReg m);  // d = n op m (Bsl: d = d ? n : m, bit by bit; Vbic: n and not m)
    enum Vunary : uint8_t { Fneg4, Fneg2, Fabs4, Fabs2, Fsqrt4, Fsqrt2, Vmvn, Addv4, Addp2, Uxtl8, Uxtl4, Uxtl2, Xtn2, Xtn4, Xtn8, TopBits };
    void vunary(Vunary op, VReg d, VReg n);   // (Uxtl8: 8 bytes made 8 of 16 bits; Xtn8 back; TopBits: each byte's top bit alone)
    void dupS(VReg d, VReg n, int element);    // dup vd.4s, vn.s[element]
    void dupD(VReg d, VReg n, int element);    // dup vd.2d, vn.d[element]

    // ---- Constants kept after the code (read relative to the instruction) ----
    void loadK(Reg d, int64_t v);                     // ldr x, (literal)
    void loadDK(VReg d, double v);                    // ldr d, (literal)
    void loadQK(VReg d, const uint8_t (&data)[16]);   // ldr q, (literal)
    void adrK(Reg d, const void* data, size_t bytes); // adr: a constant's address (bytes a multiple of 16)

    // ---- Jumps and calls ----
    void jump(const Target& t);                       // b
    void jump(Cond c, const Target& t);               // b.cond
    void cbz(Reg r, const Target& t, bool low32 = false);
    void cbnz(Reg r, const Target& t, bool low32 = false);
    void tbz(Reg r, int bit, const Target& t);
    void tbnz(Reg r, int bit, const Target& t);
    void br(Reg r);
    void blr(Reg r);
    void ret(Reg r = lr);
    void nop();
    void isb();
    void dmbIsh();
    void brk(uint16_t v = 0);
    void udf();

private:
    std::vector<Piece> pieces_;
    int nextLabel_ = 0;
    bool cold_ = false;

    std::vector<uint8_t>& code() { return pieces_.back().code; }
    uint32_t here() const { return static_cast<uint32_t>(pieces_.back().code.size()); }
    // A load or store of `size` bytes (1, 2, 4, 8, 16): the unscaled form's word `unscaled` (ldur,
    // stur), from which the scaled and the register forms are made.
    void memory(uint32_t unscaled, int size, uint8_t t, const Mem& m);
    void pair(uint32_t op, int size, uint8_t a, uint8_t b, const Mem& m);
    void testJump(Test test, Reg r, uint8_t bit, const Target& t);
};

}  // namespace ww::native::arm64
