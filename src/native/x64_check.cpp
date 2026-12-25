// The x86-64 encoder's test: each form it writes beside what Clang's assembler made of it
// (x64_forms.h; ww --native-check, which the build runs). On the side of ww a built program is
// made without (D161), the table being 150 KB.

#include "x64.h"
#include "native.h"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <string>
#include <vector>

#include "x64_forms.h"

namespace ww::native::x64 {

// An instruction of three registers by its place in forms.ww's lists, its first left to the encoder.
static void three(Encoder& e, const forms::Row& row, const Mem& m) {
    using E = Encoder;
    const Xmm d = xmm(row.a), s = xmm(row.b);
    if (row.form == forms::Form::ThreeLoad) {
        constexpr E::Sse kLoads[] = {E::AddF, E::SubF, E::MulF, E::DivF, E::MinF, E::MaxF, E::Sqrt};
        if (row.op < 7) e.sdLoad(kLoads[row.op], d, m);
        else if (row.op == 7) e.andpdLoad(d, m);
        else if (row.op == 8) e.xorpdLoad(d, m);
        else if (row.op == 9) e.movlpdLoad(d, m);
        else e.movhpdLoad(d, m);
        return;
    }
    switch (row.op) {
        case 0: e.ps(E::AddF, d, s); break;
        case 1: e.ps(E::SubF, d, s); break;
        case 2: e.ps(E::MulF, d, s); break;
        case 3: e.ps(E::DivF, d, s); break;
        case 4: e.ps(E::MinF, d, s); break;
        case 5: e.ps(E::MaxF, d, s); break;
        case 6: e.pd(E::AddF, d, s); break;
        case 7: e.pd(E::SubF, d, s); break;
        case 8: e.pd(E::MulF, d, s); break;
        case 9: e.pd(E::DivF, d, s); break;
        case 10: e.sd(E::AddF, d, s); break;
        case 11: e.sd(E::SubF, d, s); break;
        case 12: e.sd(E::MulF, d, s); break;
        case 13: e.sd(E::DivF, d, s); break;
        case 14: e.sd(E::MinF, d, s); break;
        case 15: e.sd(E::MaxF, d, s); break;
        case 16: e.sd(E::Sqrt, d, s); break;
        case 17: e.xorpd(d, s); break;
        case 18: e.andpd(d, s); break;
        case 19: e.unpcklps(d, s); break;
        case 20: e.unpckhps(d, s); break;
        case 21: e.unpcklpd(d, s); break;
        case 22: e.unpckhpd(d, s); break;
        case 23: e.movhlps(d, s); break;
        case 24: e.movlhps(d, s); break;
        case 25: e.punpcklqdq(d, s); break;
        case 26: e.punpckldq(d, s); break;
        case 27: e.punpcklwd(d, s); break;
        case 28: e.punpcklbw(d, s); break;
        case 29: e.packssdw(d, s); break;
        case 30: e.packsswb(d, s); break;
        case 31: e.pcmpgtd(d, s); break;
        case 32: e.pand(d, s); break;
        case 33: e.pandn(d, s); break;
        case 34: e.por(d, s); break;
        case 35: e.movsd(d, s); break;
        case 36: e.shufps(d, s, 1); break;
        case 37: e.shufpd(d, s, 1); break;
        case 38: e.cmpps(d, s, 1); break;
        case 39: e.cmppd(d, s, 1); break;
        default: e.cmpsd(d, s, 1); break;
    }
}

std::string checkForms() {
    using forms::Form;
    int wrong = 0;
    std::string first;
    for (const forms::Row& row : forms::kRows) {
        Encoder e;
        const Reg a = static_cast<Reg>(row.a), b = static_cast<Reg>(row.b);
        const Xmm xa = xmm(row.a), xb = xmm(row.b);
        const Mem m{static_cast<Reg>(row.base), static_cast<Reg>(row.index), row.scale, row.disp};
        const auto alu = static_cast<Encoder::Alu>(row.op);
        const auto sse = static_cast<Encoder::Sse>(row.op);
        const auto cond = static_cast<Cond>(row.op);
        const auto shift = static_cast<Encoder::Shift>(row.op);
        const int32_t imm = static_cast<int32_t>(row.imm);
        switch (row.form) {
            case Form::Mov: e.mov(a, b); break;
            case Form::Mov32: e.mov32(a, b); break;
            case Form::MovzxByte: e.movzxByte(a, b); break;
            case Form::Imul: e.imul(a, b); break;
            case Form::Test: e.test(a, b); break;
            case Form::Test32: e.test32(a, b); break;
            case Form::TestByte: e.testByte(a, b); break;
            case Form::Popcnt: e.popcnt(a, b); break;
            case Form::Lzcnt: e.lzcnt(a, b); break;
            case Form::Tzcnt: e.tzcnt(a, b); break;
            case Form::Alu: e.alu(alu, a, b); break;
            case Form::Alu32: e.alu32(alu, a, b); break;
            case Form::Cmov: e.cmov(cond, a, b); break;
            case Form::Set: e.set(cond, a); break;
            case Form::MovImm32: e.movImm32(a, imm); break;
            case Form::MovImmU32: e.movImmU32(a, static_cast<uint32_t>(row.imm)); break;
            case Form::MovImm64: e.movImm64(a, row.imm); break;
            case Form::Neg: e.neg(a); break;
            case Form::Not: e.notReg(a); break;
            case Form::Inc: e.inc(a); break;
            case Form::Dec: e.dec(a); break;
            case Form::Idiv: e.idiv(a); break;
            case Form::ImulWide: e.imulWide(a); break;
            case Form::Div32: e.div32(a); break;
            case Form::Div: e.div(a); break;
            case Form::Bswap: e.bswap(a); break;
            case Form::CallReg: e.callReg(a); break;
            case Form::Push: e.push(a); break;
            case Form::Pop: e.pop(a); break;
            case Form::TestImm: e.testImm(a, imm); break;
            case Form::AluImm: e.aluImm(alu, a, imm); break;
            case Form::ImulImm: e.imulImm(a, b, imm); break;
            case Form::ShiftCl: e.shiftCl(shift, a); break;
            case Form::ShiftImm: e.shiftImm(shift, a, static_cast<uint8_t>(row.imm)); break;
            case Form::Load: e.load(a, m); break;
            case Form::Load32: e.load32(a, m); break;
            case Form::LoadByte: e.loadByte(a, m); break;
            case Form::LoadSByte: e.loadSByte(a, m); break;
            case Form::LoadWord16: e.loadWord16(a, m); break;
            case Form::LoadSWord16: e.loadSWord16(a, m); break;
            case Form::LoadSDword: e.loadSDword(a, m); break;
            case Form::Store: e.store(m, a); break;
            case Form::Store32: e.store32(m, a); break;
            case Form::Store16: e.store16(m, a); break;
            case Form::StoreByte: e.storeByte(m, a); break;
            case Form::Lea: e.lea(a, m); break;
            case Form::AluLoad: e.aluLoad(alu, a, m); break;
            case Form::AluStore: e.aluStore(alu, m, a); break;
            case Form::StoreImm32: e.storeImm32(m, imm); break;
            case Form::IncMem: e.incMem(m); break;
            case Form::StoreByteImm: e.storeByteImm(m, static_cast<uint8_t>(row.imm)); break;
            case Form::CmpByteImm: e.cmpByteImm(m, static_cast<uint8_t>(row.imm)); break;
            case Form::TestByteMemImm: e.testByteMemImm(m, static_cast<uint8_t>(row.imm)); break;
            case Form::AluMemImm: e.aluMemImm(alu, m, imm); break;
            case Form::Movsd: e.movsd(xa, xb); break;
            case Form::Movapd: e.movapd(xa, xb); break;
            case Form::Ucomisd: e.ucomisd(xa, xb); break;
            case Form::Cvtsd2ss: e.cvtsd2ss(xa, xb); break;
            case Form::Cvtss2sd: e.cvtss2sd(xa, xb); break;
            case Form::Xorpd: e.xorpd(xa, xb); break;
            case Form::Andpd: e.andpd(xa, xb); break;
            case Form::Unpcklpd: e.unpcklpd(xa, xb); break;
            case Form::Unpckhpd: e.unpckhpd(xa, xb); break;
            case Form::Punpcklqdq: e.punpcklqdq(xa, xb); break;
            case Form::Movhlps: e.movhlps(xa, xb); break;
            case Form::Movlhps: e.movlhps(xa, xb); break;
            case Form::Shufpd: e.shufpd(xa, xb, static_cast<uint8_t>(row.imm)); break;
            case Form::Pxor: e.pxor(xa, xb); break;
            case Form::Cmpsd: e.cmpsd(xa, xb, row.op); break;
            case Form::Roundsd: e.roundsd(xa, xb, static_cast<uint8_t>(row.imm)); break;
            case Form::Sd: e.sd(sse, xa, xb); break;
            case Form::Pd: e.pd(sse, xa, xb); break;
            case Form::Ps: e.ps(sse, xa, xb); break;
            case Form::Cvtps2pd: e.cvtps2pd(xa, xb); break;
            case Form::Unpcklps: e.unpcklps(xa, xb); break;
            case Form::Unpckhps: e.unpckhps(xa, xb); break;
            case Form::Packssdw: e.packssdw(xa, xb); break;
            case Form::Packsswb: e.packsswb(xa, xb); break;
            case Form::Punpcklbw: e.punpcklbw(xa, xb); break;
            case Form::Punpcklwd: e.punpcklwd(xa, xb); break;
            case Form::Punpckldq: e.punpckldq(xa, xb); break;
            case Form::Pcmpgtd: e.pcmpgtd(xa, xb); break;
            case Form::Pand: e.pand(xa, xb); break;
            case Form::Pandn: e.pandn(xa, xb); break;
            case Form::Por: e.por(xa, xb); break;
            case Form::Cmpps: e.cmpps(xa, xb, static_cast<uint8_t>(row.imm)); break;
            case Form::Cmppd: e.cmppd(xa, xb, static_cast<uint8_t>(row.imm)); break;
            case Form::Shufps: e.shufps(xa, xb, static_cast<uint8_t>(row.imm)); break;
            case Form::Pshufd: e.pshufd(xa, xb, static_cast<uint8_t>(row.imm)); break;
            case Form::MovqToXmm: e.movqToXmm(xa, b); break;
            case Form::MovqFromXmm: e.movqFromXmm(a, xb); break;
            case Form::Cvtsi2sd: e.cvtsi2sd(xa, b); break;
            case Form::Cvttsd2si: e.cvttsd2si(a, xb); break;
            case Form::Movmskps: e.movmskps(a, xb); break;
            case Form::Movmskpd: e.movmskpd(a, xb); break;
            case Form::SdLoad: e.sdLoad(sse, xa, m); break;
            case Form::Loadsd: e.loadsd(xa, m); break;
            case Form::Storesd: e.storesd(m, xa); break;
            case Form::MovlpdLoad: e.movlpdLoad(xa, m); break;
            case Form::MovhpdLoad: e.movhpdLoad(xa, m); break;
            case Form::MovhpdStore: e.movhpdStore(m, xa); break;
            case Form::Loadupd: e.loadupd(xa, m); break;
            case Form::Storeupd: e.storeupd(m, xa); break;
            case Form::Loadapd: e.loadapd(xa, m); break;
            case Form::UcomisdLoad: e.ucomisdLoad(xa, m); break;
            case Form::AndpdLoad: e.andpdLoad(xa, m); break;
            case Form::XorpdLoad: e.xorpdLoad(xa, m); break;
            case Form::Cqo: e.cqo(); break;
            case Form::Ret: e.ret(); break;
            case Form::Ud2: e.ud2(); break;
            case Form::Nop: e.nop(static_cast<int>(row.imm)); break;
            case Form::Three: case Form::ThreeLoad: {  // (told its register; and as a copy taken back, below)
                const ProcessorAs as([] { Processor p; p.avx = true; return p; }());
                const Xmm from = xmm(static_cast<int>(row.imm));
                (void)e.first(from);
                three(e, row, m);
                if (row.form == Form::Three && (row.b == row.a) != (row.imm == row.a)) break;
                Encoder copied;
                copied.movapd(xa, from);
                three(copied, row, m);
                if (copied.flat() != e.flat()) e.ud2();  // (which the bytes below then are not)
                break;
            }
        }
        const std::vector<uint8_t> made = e.flat();
        if (made.size() == row.size && std::memcmp(made.data(), row.bytes, row.size) == 0) continue;
        if (wrong++ == 0) {
            char text[200];
            std::snprintf(text, sizeof text, "form %d (row %td) gave", static_cast<int>(row.form), &row - forms::kRows);
            first = text;
            for (uint8_t x : made) {
                std::snprintf(text, sizeof text, " %02x", x);
                first += text;
            }
            first += ", the assembler";
            for (int k = 0; k < row.size; k++) {
                std::snprintf(text, sizeof text, " %02x", row.bytes[k]);
                first += text;
            }
        }
    }
    if (wrong == 0) return "";
    return std::to_string(wrong) + " of " + std::to_string(std::size(forms::kRows)) + " instruction forms wrong; the first: " + first;
}

size_t formCount() { return std::size(forms::kRows); }
}  // namespace ww::native::x64

namespace ww::native::x64 {
// No barrier yet (the collector is not generational): the store alone, whole, in one instruction.
void Encoder::storeValueInto(const Mem& m, Xmm value) { storeupd(m, value); }
}  // namespace ww::native::x64
