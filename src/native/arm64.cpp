// The AArch64 encoder (emitter plan part 5). See arm64.h.

#include "arm64.h"

#include <bit>
#include <cmath>
#include <stdexcept>

namespace ww::native::arm64 {

namespace {
[[noreturn]] void wrong(const char* what) { throw std::runtime_error(std::string("arm64: ") + what); }
uint32_t r5(uint8_t r) {
    if (r > 31) wrong("no such register");
    return r;
}
bool isMask(uint64_t v) { return v != 0 && ((v + 1) & v) == 0; }
bool isShiftedMask(uint64_t v) { return v != 0 && isMask((v - 1) | v); }
uint32_t readWord(const uint8_t* at) {
    uint32_t w;
    std::memcpy(&w, at, 4);
    return w;
}
void putWord(uint8_t* at, uint32_t w) { std::memcpy(at, &w, 4); }
}  // namespace

int logicalImmediate(uint64_t imm, int bits) {
    // As LLVM's AArch64_AM::processLogicalImmediate: the element's size, then the rotation that
    // makes it 0..01..1.
    if (bits == 32) {
        if ((imm >> 32) != 0) return -1;
        imm |= imm << 32;
    }
    if (imm == 0 || imm == ~uint64_t{0}) return -1;
    unsigned size = 64;
    do {
        size /= 2;
        const uint64_t mask = (uint64_t{1} << size) - 1;
        if ((imm & mask) != ((imm >> size) & mask)) {
            size *= 2;
            break;
        }
    } while (size > 2);
    unsigned cto, ctz;
    const uint64_t mask = ~uint64_t{0} >> (64 - size);
    imm &= mask;
    if (isShiftedMask(imm)) {
        ctz = static_cast<unsigned>(std::countr_zero(imm));
        cto = static_cast<unsigned>(std::countr_one(imm >> ctz));
    } else {
        imm |= ~mask;
        if (!isShiftedMask(~imm)) return -1;
        const unsigned clo = static_cast<unsigned>(std::countl_one(imm));
        ctz = 64 - clo;
        cto = clo + static_cast<unsigned>(std::countr_one(imm)) - (64 - size);
    }
    const unsigned immr = (size - ctz) & (size - 1);
    uint64_t nimms = ~uint64_t{size - 1} << 1;
    nimms |= cto - 1;
    const unsigned n = ((nimms >> 6) & 1) ^ 1;
    if (bits == 32 && n != 0) return -1;
    return static_cast<int>(n << 12 | immr << 6 | (nimms & 0x3F));
}

bool floatImmediate(double v, uint8_t* imm8) {
    // fmov's: +-(16..31)/16 * 2^(-3..4), as abcdefgh: the sign a; the exponent not-b, then b eight
    // times, then c and d; the fraction efgh and zeros.
    uint64_t bits;
    std::memcpy(&bits, &v, 8);
    if ((bits & 0x0000FFFFFFFFFFFFull) != 0) return false;
    const uint64_t exp = (bits >> 52) & 0x7FF;
    const uint64_t b = (exp >> 9) & 1;
    if (((exp >> 10) & 1) == b || ((exp >> 2) & 0xFF) != (b != 0 ? 0xFFu : 0u)) return false;
    const uint8_t out = static_cast<uint8_t>((bits >> 63) << 7 | b << 6 | (exp & 3) << 4 | ((bits >> 48) & 0xF));
    if (imm8 != nullptr) *imm8 = out;
    return true;
}

// ---- Layout (native.cpp's) ----

namespace {
int64_t rangeOf(const Jump& j) {
    if (always(j)) return int64_t{1} << 27;            // b: 26 bits of words
    if (j.test == Test::Tbz || j.test == Test::Tbnz) return int64_t{1} << 15;  // 14 bits of words
    return int64_t{1} << 20;                           // b.cond, cbz: 19 bits of words
}
// The jump's own instruction (short), to `d` bytes from it.
uint32_t jumpWord(const Jump& j, int64_t d, bool opposite) {
    const uint32_t w19 = static_cast<uint32_t>((d / 4) & 0x7FFFF) << 5;
    switch (j.test) {
        case Test::Flags:
            if (j.cond == Always) return 0x14000000u | static_cast<uint32_t>((d / 4) & 0x3FFFFFF);
            return 0x54000000u | w19 | (opposite ? (j.cond ^ 1u) : j.cond);
        case Test::Cbz:
        case Test::Cbnz: {
            const bool nz = (j.test == Test::Cbnz) != opposite;
            return (j.bit == 32 ? 0x34000000u : 0xB4000000u) | (nz ? 0x01000000u : 0) | w19 | j.reg;
        }
        case Test::Tbz:
        case Test::Tbnz: {
            const bool nz = (j.test == Test::Tbnz) != opposite;
            return 0x36000000u | (nz ? 0x01000000u : 0) | static_cast<uint32_t>(j.bit >> 5) << 31 | static_cast<uint32_t>(j.bit & 31) << 19 |
                   static_cast<uint32_t>((d / 4) & 0x3FFF) << 5 | j.reg;
        }
    }
    return 0;
}
}  // namespace

bool reaches(const Jump& j, size_t from, size_t to) {
    const int64_t d = static_cast<int64_t>(to) - static_cast<int64_t>(from);
    return d >= -rangeOf(j) && d < rangeOf(j);
}

void writeJump(uint8_t* mem, size_t place, const Jump& j, bool wide, size_t to) {
    if (!wide || always(j)) {
        if (!reaches(j, place, to)) wrong("a jump that does not reach");
        putWord(mem + place, jumpWord(j, static_cast<int64_t>(to) - static_cast<int64_t>(place), false));
        return;
    }
    // The opposite test over a b.
    putWord(mem + place, jumpWord(j, 8, true));
    const Jump b{};
    if (!reaches(b, place + 4, to)) wrong("a jump that does not reach");
    putWord(mem + place + 4, jumpWord(b, static_cast<int64_t>(to) - static_cast<int64_t>(place + 4), false));
}

void writeConstant(uint8_t* mem, size_t piece, const Piece::Constant& c, size_t constantAt) {
    const size_t instruction = piece + c.at;
    const int64_t d = static_cast<int64_t>(constantAt) - static_cast<int64_t>(instruction);
    uint32_t w = readWord(mem + instruction);
    if (c.adr) {
        if (d < -(int64_t{1} << 20) || d >= (int64_t{1} << 20)) wrong("a constant too far for adr");
        w = (w & 0x9F00001Fu) | static_cast<uint32_t>(d & 3) << 29 | static_cast<uint32_t>((d >> 2) & 0x7FFFF) << 5;
    } else {
        if ((d & 3) != 0 || d < -(int64_t{1} << 20) || d >= (int64_t{1} << 20)) wrong("a constant too far for ldr");
        w = (w & 0xFF00001Fu) | static_cast<uint32_t>((d / 4) & 0x7FFFF) << 5;
    }
    putWord(mem + instruction, w);
}

void writeRef(uint8_t* mem, size_t at, uint64_t value) {
    for (int k = 0; k < 4; k++) {
        uint32_t w = readWord(mem + at + 4 * static_cast<size_t>(k));
        w = (w & 0xFFE0001Fu) | static_cast<uint32_t>((value >> (16 * k)) & 0xFFFF) << 5;
        putWord(mem + at + 4 * static_cast<size_t>(k), w);
    }
}

void fill(uint8_t* mem, size_t bytes) {
    for (size_t k = 0; k + 4 <= bytes; k += 4) putWord(mem + k, 0xD503201Fu);
}

// ---- Pieces ----

void Encoder::bind(int label) {
    Piece& p = pieces_.back();
    if (p.code.empty() && !p.jumps && p.label == -1) {
        p.label = label;
        return;
    }
    pieces_.emplace_back();
    pieces_.back().label = label;
    pieces_.back().cold = cold_;
}
void Encoder::cold() {
    cold_ = true;
    Piece& p = pieces_.back();
    if (p.code.empty() && !p.jumps && p.label == -1) {
        p.cold = true;
        return;
    }
    pieces_.emplace_back();
    pieces_.back().cold = true;
}

std::vector<uint8_t> Encoder::flat() const {
    std::vector<size_t> labelAt(static_cast<size_t>(nextLabel_), SIZE_MAX);
    size_t at = 0;
    for (const Piece& p : pieces_) {
        if (p.label >= 0) labelAt[static_cast<size_t>(p.label)] = at;
        at += p.code.size() + (p.jumps ? 4 : 0);
    }
    std::vector<uint8_t> out;
    for (const Piece& p : pieces_) {
        const size_t base = out.size();
        out.insert(out.end(), p.code.begin(), p.code.end());
        for (const Piece::Use& u : p.refs) writeRef(out.data(), base + u.at, u.ref.value);
        if (!p.jumps) continue;
        const size_t place = out.size();
        out.resize(place + 4);
        size_t to = place;
        if (p.target.kind == Target::Local) {
            to = labelAt.at(static_cast<size_t>(p.target.label));
            if (to == SIZE_MAX) wrong("a jump to a label never placed");
        }
        putWord(out.data() + place, jumpWord(jumpOf(p), static_cast<int64_t>(to) - static_cast<int64_t>(place), false));
    }
    return out;
}

// ---- Moves ----

void Encoder::mov(Reg d, Reg s) { alu(Orr, d, zr, s); }
void Encoder::mov32(Reg d, Reg s) { alu32(Orr, d, zr, s); }
void Encoder::movSp(Reg d, Reg s) { word(0x91000000u | r5(s) << 5 | r5(d)); }
void Encoder::movz(Reg d, uint16_t v, int hw) { word(0xD2800000u | static_cast<uint32_t>(hw & 3) << 21 | uint32_t{v} << 5 | r5(d)); }
void Encoder::movn(Reg d, uint16_t v, int hw) { word(0x92800000u | static_cast<uint32_t>(hw & 3) << 21 | uint32_t{v} << 5 | r5(d)); }
void Encoder::movk(Reg d, uint16_t v, int hw) { word(0xF2800000u | static_cast<uint32_t>(hw & 3) << 21 | uint32_t{v} << 5 | r5(d)); }
void Encoder::movImm(Reg d, int64_t value) {
    const uint64_t v = static_cast<uint64_t>(value);
    int zeros = 0, ones = 0;
    for (int k = 0; k < 4; k++) {
        const uint16_t h = static_cast<uint16_t>(v >> (16 * k));
        zeros += h == 0;
        ones += h == 0xFFFF;
    }
    // One instruction where a logical immediate makes it and movz or movn would need more.
    if (zeros < 3 && ones < 3) {
        if (logicImm(Orr, d, zr, v)) return;
    }
    const bool negative = ones > zeros;
    bool first = true;
    for (int k = 0; k < 4; k++) {
        const uint16_t h = static_cast<uint16_t>(v >> (16 * k));
        if (h == (negative ? 0xFFFF : 0)) continue;
        if (first) {
            if (negative) movn(d, static_cast<uint16_t>(~h), k);
            else movz(d, h, k);
            first = false;
        } else {
            movk(d, h, k);
        }
    }
    if (first) {
        if (negative) movn(d, 0, 0);
        else movz(d, 0, 0);
    }
}
void Encoder::movRef(Reg d, const Ref& r) {
    pieces_.back().refs.push_back(Piece::Use{here(), r});
    movz(d, static_cast<uint16_t>(r.value), 0);
    for (int k = 1; k < 4; k++) movk(d, static_cast<uint16_t>(r.value >> (16 * k)), k);
}

void Encoder::memory(uint32_t unscaled, int size, uint8_t t, const Mem& m) {
    const uint32_t rt = r5(t), rn = r5(m.base);
    if (m.index != noReg) {
        if (m.disp != 0) wrong("a memory operand with an index and a displacement");
        const int log = std::countr_zero(static_cast<unsigned>(size));
        if (m.shift != 0 && m.shift != log) wrong("an index shifted by other than the size");
        word(unscaled | 0x00200800u | r5(m.index) << 16 | 3u << 13 | (m.shift != 0 ? 1u << 12 : 0) | rn << 5 | rt);
        return;
    }
    if (m.disp >= 0 && m.disp % size == 0 && m.disp / size < 4096) {
        word(unscaled | 0x01000000u | static_cast<uint32_t>(m.disp / size) << 10 | rn << 5 | rt);
        return;
    }
    if (m.disp >= -256 && m.disp < 256) {
        word(unscaled | static_cast<uint32_t>(m.disp & 0x1FF) << 12 | rn << 5 | rt);
        return;
    }
    wrong("a displacement no load or store holds");
}
void Encoder::load(Reg d, const Mem& m) { memory(0xF8400000u, 8, d, m); }
void Encoder::loadAcquire(Reg d, Reg base) { word(0xC8DFFC00u | r5(base) << 5 | r5(d)); }
void Encoder::load32(Reg d, const Mem& m) { memory(0xB8400000u, 4, d, m); }
void Encoder::loadByte(Reg d, const Mem& m) { memory(0x38400000u, 1, d, m); }
void Encoder::loadSByte(Reg d, const Mem& m) { memory(0x38800000u, 1, d, m); }
void Encoder::loadHalf(Reg d, const Mem& m) { memory(0x78400000u, 2, d, m); }
void Encoder::loadSHalf(Reg d, const Mem& m) { memory(0x78800000u, 2, d, m); }
void Encoder::loadSWord(Reg d, const Mem& m) { memory(0xB8800000u, 4, d, m); }
void Encoder::store(const Mem& m, Reg s) { memory(0xF8000000u, 8, s, m); }
void Encoder::store32(const Mem& m, Reg s) { memory(0xB8000000u, 4, s, m); }
void Encoder::store16(const Mem& m, Reg s) { memory(0x78000000u, 2, s, m); }
void Encoder::storeByte(const Mem& m, Reg s) { memory(0x38000000u, 1, s, m); }
void Encoder::loadD(VReg d, const Mem& m) { memory(0xFC400000u, 8, d.n, m); }
void Encoder::storeD(const Mem& m, VReg s) { memory(0xFC000000u, 8, s.n, m); }
void Encoder::loadS(VReg d, const Mem& m) { memory(0xBC400000u, 4, d.n, m); }
void Encoder::storeS(const Mem& m, VReg s) { memory(0xBC000000u, 4, s.n, m); }
void Encoder::loadQ(VReg d, const Mem& m) { memory(0x3CC00000u, 16, d.n, m); }
void Encoder::storeQ(const Mem& m, VReg s) { memory(0x3C800000u, 16, s.n, m); }
void Encoder::storeValueInto(const Mem& m, VReg value) { storeQ(m, value); }

void Encoder::pair(uint32_t op, int size, uint8_t a, uint8_t b, const Mem& m) {
    if (m.index != noReg || m.disp % size != 0 || m.disp / size < -64 || m.disp / size > 63) wrong("a pair's displacement out of reach");
    word(op | static_cast<uint32_t>((m.disp / size) & 0x7F) << 15 | r5(b) << 10 | r5(m.base) << 5 | r5(a));
}
void Encoder::loadPair(Reg a, Reg b, const Mem& m) { pair(0xA9400000u, 8, a, b, m); }
void Encoder::storePair(const Mem& m, Reg a, Reg b) { pair(0xA9000000u, 8, a, b, m); }
void Encoder::storePairPre(Reg base, int32_t disp, Reg a, Reg b) { pair(0xA9800000u, 8, a, b, at(base, disp)); }
void Encoder::loadPairPost(Reg a, Reg b, Reg base, int32_t disp) { pair(0xA8C00000u, 8, a, b, at(base, disp)); }
void Encoder::loadPairD(VReg a, VReg b, const Mem& m) { pair(0x6D400000u, 8, a.n, b.n, m); }
void Encoder::storePairD(const Mem& m, VReg a, VReg b) { pair(0x6D000000u, 8, a.n, b.n, m); }
void Encoder::loadPairQ(VReg a, VReg b, const Mem& m) { pair(0xAD400000u, 16, a.n, b.n, m); }
void Encoder::storePairQ(const Mem& m, VReg a, VReg b) { pair(0xAD000000u, 16, a.n, b.n, m); }
void Encoder::adr(Reg d, int32_t bytes) {
    word(0x10000000u | static_cast<uint32_t>(bytes & 3) << 29 | static_cast<uint32_t>((bytes >> 2) & 0x7FFFF) << 5 | r5(d));
}

// ---- Whole numbers ----

namespace {
uint32_t aluWord(Encoder::Alu op) {
    switch (op) {
        case Encoder::Add: return 0x0B000000u;
        case Encoder::Adds: return 0x2B000000u;
        case Encoder::Sub: return 0x4B000000u;
        case Encoder::Subs: return 0x6B000000u;
        case Encoder::And: return 0x0A000000u;
        case Encoder::Ands: return 0x6A000000u;
        case Encoder::Orr: return 0x2A000000u;
        case Encoder::Eor: return 0x4A000000u;
        case Encoder::Bic: return 0x0A200000u;
        case Encoder::Orn: return 0x2A200000u;
    }
    return 0;
}
bool logical(Encoder::Alu op) { return op == Encoder::And || op == Encoder::Ands || op == Encoder::Orr || op == Encoder::Eor || op == Encoder::Bic || op == Encoder::Orn; }
}  // namespace
void Encoder::alu(Alu op, Reg d, Reg n, Reg m, int shift, int amount) {
    if ((shift == 3 && !logical(op)) || amount < 0 || amount > 63) wrong("a shift the operation does not take");
    word(0x80000000u | aluWord(op) | static_cast<uint32_t>(shift) << 22 | r5(m) << 16 | static_cast<uint32_t>(amount) << 10 | r5(n) << 5 | r5(d));
}
void Encoder::alu32(Alu op, Reg d, Reg n, Reg m, int shift, int amount) {
    if ((shift == 3 && !logical(op)) || amount < 0 || amount > 31) wrong("a shift the operation does not take");
    word(aluWord(op) | static_cast<uint32_t>(shift) << 22 | r5(m) << 16 | static_cast<uint32_t>(amount) << 10 | r5(n) << 5 | r5(d));
}
bool Encoder::addImm(Alu op, Reg d, Reg n, int64_t v) {
    uint32_t base;
    switch (op) {
        case Add: base = 0x91000000u; break;
        case Adds: base = 0xB1000000u; break;
        case Sub: base = 0xD1000000u; break;
        case Subs: base = 0xF1000000u; break;
        default: wrong("addImm of an operation not add or sub");
    }
    if (v >= 0 && v < 4096) {
        word(base | static_cast<uint32_t>(v) << 10 | r5(n) << 5 | r5(d));
        return true;
    }
    if (v >= 0 && (v & 0xFFF) == 0 && (v >> 12) < 4096) {
        word(base | 1u << 22 | static_cast<uint32_t>(v >> 12) << 10 | r5(n) << 5 | r5(d));
        return true;
    }
    return false;
}
bool Encoder::logicImm(Alu op, Reg d, Reg n, uint64_t v) {
    uint32_t base;
    switch (op) {
        case And: base = 0x92000000u; break;
        case Orr: base = 0xB2000000u; break;
        case Eor: base = 0xD2000000u; break;
        case Ands: base = 0xF2000000u; break;
        default: wrong("logicImm of an operation not and, orr, eor or ands");
    }
    const int f = logicalImmediate(v, 64);
    if (f < 0) return false;
    word(base | static_cast<uint32_t>(f) << 10 | r5(n) << 5 | r5(d));
    return true;
}
bool Encoder::logicImm32(Alu op, Reg d, Reg n, uint32_t v) {
    uint32_t base;
    switch (op) {
        case And: base = 0x12000000u; break;
        case Orr: base = 0x32000000u; break;
        case Eor: base = 0x52000000u; break;
        case Ands: base = 0x72000000u; break;
        default: wrong("logicImm32 of an operation not and, orr, eor or ands");
    }
    const int f = logicalImmediate(v, 32);
    if (f < 0) return false;
    word(base | static_cast<uint32_t>(f) << 10 | r5(n) << 5 | r5(d));
    return true;
}
void Encoder::madd(Reg d, Reg n, Reg m, Reg a) { word(0x9B000000u | r5(m) << 16 | r5(a) << 10 | r5(n) << 5 | r5(d)); }
void Encoder::msub(Reg d, Reg n, Reg m, Reg a) { word(0x9B008000u | r5(m) << 16 | r5(a) << 10 | r5(n) << 5 | r5(d)); }
void Encoder::smulh(Reg d, Reg n, Reg m) { word(0x9B407C00u | r5(m) << 16 | r5(n) << 5 | r5(d)); }
void Encoder::umulh(Reg d, Reg n, Reg m) { word(0x9BC07C00u | r5(m) << 16 | r5(n) << 5 | r5(d)); }
void Encoder::sdiv(Reg d, Reg n, Reg m) { word(0x9AC00C00u | r5(m) << 16 | r5(n) << 5 | r5(d)); }
void Encoder::udiv(Reg d, Reg n, Reg m) { word(0x9AC00800u | r5(m) << 16 | r5(n) << 5 | r5(d)); }
void Encoder::shiftBy(Shift op, Reg d, Reg n, Reg m) { word(0x9AC02000u | static_cast<uint32_t>(op) << 10 | r5(m) << 16 | r5(n) << 5 | r5(d)); }
void Encoder::ubfm(Reg d, Reg n, int immr, int imms) { word(0xD3400000u | static_cast<uint32_t>(immr & 63) << 16 | static_cast<uint32_t>(imms & 63) << 10 | r5(n) << 5 | r5(d)); }
void Encoder::sbfm(Reg d, Reg n, int immr, int imms) { word(0x93400000u | static_cast<uint32_t>(immr & 63) << 16 | static_cast<uint32_t>(imms & 63) << 10 | r5(n) << 5 | r5(d)); }
void Encoder::ubfm32(Reg d, Reg n, int immr, int imms) { word(0x53000000u | static_cast<uint32_t>(immr & 31) << 16 | static_cast<uint32_t>(imms & 31) << 10 | r5(n) << 5 | r5(d)); }
void Encoder::shiftImm(Shift op, Reg d, Reg n, int s) {
    if (s < 0 || s > 63) wrong("a shift past 63");
    switch (op) {
        case Lsl: ubfm(d, n, (64 - s) & 63, 63 - s); break;
        case Lsr: ubfm(d, n, s, 63); break;
        case Asr: sbfm(d, n, s, 63); break;
        case Ror: word(0x93C00000u | r5(n) << 16 | static_cast<uint32_t>(s) << 10 | r5(n) << 5 | r5(d)); break;  // extr d, n, n, #s
    }
}
void Encoder::csel(Cond c, Reg d, Reg n, Reg m) { word(0x9A800000u | r5(m) << 16 | static_cast<uint32_t>(c) << 12 | r5(n) << 5 | r5(d)); }
void Encoder::csinc(Cond c, Reg d, Reg n, Reg m) { word(0x9A800400u | r5(m) << 16 | static_cast<uint32_t>(c) << 12 | r5(n) << 5 | r5(d)); }
void Encoder::csinv(Cond c, Reg d, Reg n, Reg m) { word(0xDA800000u | r5(m) << 16 | static_cast<uint32_t>(c) << 12 | r5(n) << 5 | r5(d)); }
void Encoder::csneg(Cond c, Reg d, Reg n, Reg m) { word(0xDA800400u | r5(m) << 16 | static_cast<uint32_t>(c) << 12 | r5(n) << 5 | r5(d)); }
void Encoder::clz(Reg d, Reg n) { word(0xDAC01000u | r5(n) << 5 | r5(d)); }
void Encoder::rbit(Reg d, Reg n) { word(0xDAC00000u | r5(n) << 5 | r5(d)); }
void Encoder::rev(Reg d, Reg n) { word(0xDAC00C00u | r5(n) << 5 | r5(d)); }

// ---- Floats ----

void Encoder::fmov(VReg d, VReg s) { word(0x1E604000u | r5(s.n) << 5 | r5(d.n)); }
void Encoder::fmovToX(Reg d, VReg s) { word(0x9E660000u | r5(s.n) << 5 | r5(d)); }
void Encoder::fmovFromX(VReg d, Reg s) { word(0x9E670000u | r5(s) << 5 | r5(d.n)); }
void Encoder::fmovImm(VReg d, uint8_t imm8) { word(0x1E601000u | uint32_t{imm8} << 13 | r5(d.n)); }
void Encoder::fop(Fop op, VReg d, VReg n, VReg m) {
    static const uint32_t ops[] = {0x0800, 0x1800, 0x2800, 0x3800, 0x4800, 0x5800, 0x6800, 0x7800};
    word(0x1E600000u | ops[op] | r5(m.n) << 16 | r5(n.n) << 5 | r5(d.n));
}
void Encoder::funary(Funary op, VReg d, VReg n) {
    static const uint32_t ops[] = {0x1E60C000u, 0x1E614000u, 0x1E61C000u, 0x1E644000u, 0x1E64C000u, 0x1E654000u, 0x1E65C000u, 0x1E664000u};
    word(ops[op] | r5(n.n) << 5 | r5(d.n));
}
void Encoder::fcmp(VReg n, VReg m) { word(0x1E602000u | r5(m.n) << 16 | r5(n.n) << 5); }
void Encoder::fcmpZero(VReg n) { word(0x1E602008u | r5(n.n) << 5); }
void Encoder::fcsel(Cond c, VReg d, VReg n, VReg m) { word(0x1E600C00u | r5(m.n) << 16 | static_cast<uint32_t>(c) << 12 | r5(n.n) << 5 | r5(d.n)); }
void Encoder::scvtf(VReg d, Reg n) { word(0x9E620000u | r5(n) << 5 | r5(d.n)); }
void Encoder::fcvtzs(Reg d, VReg n) { word(0x9E780000u | r5(n.n) << 5 | r5(d)); }
void Encoder::fcvtms(Reg d, VReg n) { word(0x9E700000u | r5(n.n) << 5 | r5(d)); }
void Encoder::fcvtps(Reg d, VReg n) { word(0x9E680000u | r5(n.n) << 5 | r5(d)); }
void Encoder::fcvtSD(VReg d, VReg n) { word(0x1E624000u | r5(n.n) << 5 | r5(d.n)); }
void Encoder::fcvtDS(VReg d, VReg n) { word(0x1E22C000u | r5(n.n) << 5 | r5(d.n)); }
void Encoder::movV(VReg d, VReg s) { word(0x4EA01C00u | r5(s.n) << 16 | r5(s.n) << 5 | r5(d.n)); }
void Encoder::zeroV(VReg d) { word(0x6F00E400u | r5(d.n)); }
void Encoder::insX(VReg d, int element, Reg s) { word(0x4E081C00u | static_cast<uint32_t>(element & 1) << 20 | r5(s) << 5 | r5(d.n)); }
void Encoder::umovX(Reg d, VReg s, int element) { word(0x4E083C00u | static_cast<uint32_t>(element & 1) << 20 | r5(s.n) << 5 | r5(d)); }
void Encoder::insV(VReg d, int element, VReg s, int from) {
    word(0x6E080400u | static_cast<uint32_t>(element & 1) << 20 | static_cast<uint32_t>(from & 1) << 14 | r5(s.n) << 5 | r5(d.n));
}
void Encoder::cnt8(VReg d, VReg s) { word(0x0E205800u | r5(s.n) << 5 | r5(d.n)); }
void Encoder::addv8(VReg d, VReg s) { word(0x0E31B800u | r5(s.n) << 5 | r5(d.n)); }
void Encoder::vop(Vop op, VReg d, VReg n, VReg m) {
    static constexpr uint32_t kWords[] = {0x4E20D400u, 0x4E60D400u, 0x4EA0D400u, 0x4EE0D400u, 0x6E20DC00u, 0x6E60DC00u, 0x6E20FC00u, 0x6E60FC00u, 0x4E20E400u, 0x4E60E400u, 0x6EA0E400u, 0x6EE0E400u, 0x6E20E400u, 0x6E60E400u, 0x4E201C00u, 0x4E601C00u, 0x4EA01C00u, 0x6E601C00u, 0x4E803800u, 0x4E807800u, 0x4EC03800u, 0x4EC07800u, 0x4EA08C00u, 0x4EE08C00u};
    word(kWords[op] | r5(m.n) << 16 | r5(n.n) << 5 | r5(d.n));
}
void Encoder::vunary(Vunary op, VReg d, VReg n) {
    static constexpr uint32_t kWords[] = {0x6EA0F800u, 0x6EE0F800u, 0x4EA0F800u, 0x4EE0F800u, 0x6EA1F800u, 0x6EE1F800u, 0x6E205800u, 0x4EB1B800u, 0x5EF1B800u, 0x2F08A400u, 0x2F10A400u, 0x2F20A400u, 0x0EA12800u, 0x0E612800u, 0x0E212800u, 0x2F090400u};
    word(kWords[op] | r5(n.n) << 5 | r5(d.n));
}
void Encoder::dupS(VReg d, VReg n, int element) { word(0x4E040400u | static_cast<uint32_t>(element) << 19 | r5(n.n) << 5 | r5(d.n)); }
void Encoder::dupD(VReg d, VReg n, int element) { word(0x4E080400u | static_cast<uint32_t>(element) << 20 | r5(n.n) << 5 | r5(d.n)); }

// ---- Constants ----

void Encoder::loadK(Reg d, int64_t v) {
    std::vector<uint8_t> data(8);
    std::memcpy(data.data(), &v, 8);
    pieces_.back().constants.push_back(Piece::Constant{here(), false, std::move(data)});
    word(0x58000000u | r5(d));
}
void Encoder::loadDK(VReg d, double v) {
    std::vector<uint8_t> data(8);
    std::memcpy(data.data(), &v, 8);
    pieces_.back().constants.push_back(Piece::Constant{here(), false, std::move(data)});
    word(0x5C000000u | r5(d.n));
}
void Encoder::loadQK(VReg d, const uint8_t (&data)[16]) {
    pieces_.back().constants.push_back(Piece::Constant{here(), false, std::vector<uint8_t>(data, data + 16)});
    word(0x9C000000u | r5(d.n));
}
void Encoder::adrK(Reg d, const void* data, size_t bytes) {
    if (bytes == 0 || bytes % 16 != 0) wrong("a constant not a multiple of 16 bytes");
    const uint8_t* b = static_cast<const uint8_t*>(data);
    pieces_.back().constants.push_back(Piece::Constant{here(), true, std::vector<uint8_t>(b, b + bytes)});
    word(0x10000000u | r5(d));
}

// ---- Jumps and calls ----

void Encoder::jump(const Target& t) { jump(Always, t); }
void Encoder::jump(Cond c, const Target& t) {
    if (c == AL) c = Always;
    if (c == NV) wrong("a jump on NV");
    Piece& p = pieces_.back();
    p.jumps = true;
    p.cond = c;
    p.test = Test::Flags;
    p.target = t;
    pieces_.emplace_back();
    pieces_.back().cold = cold_;
}
void Encoder::testJump(Test test, Reg r, uint8_t bit, const Target& t) {
    Piece& p = pieces_.back();
    p.jumps = true;
    p.cond = NV;  // (not Always: a test)
    p.test = test;
    p.testReg = static_cast<Reg>(r5(r));
    p.testBit = bit;
    p.target = t;
    pieces_.emplace_back();
    pieces_.back().cold = cold_;
}
void Encoder::cbz(Reg r, const Target& t, bool low32) { testJump(Test::Cbz, r, low32 ? 32 : 0, t); }
void Encoder::cbnz(Reg r, const Target& t, bool low32) { testJump(Test::Cbnz, r, low32 ? 32 : 0, t); }
void Encoder::tbz(Reg r, int bit, const Target& t) { testJump(Test::Tbz, r, static_cast<uint8_t>(bit & 63), t); }
void Encoder::tbnz(Reg r, int bit, const Target& t) { testJump(Test::Tbnz, r, static_cast<uint8_t>(bit & 63), t); }
void Encoder::br(Reg r) { word(0xD61F0000u | r5(r) << 5); }
void Encoder::blr(Reg r) { word(0xD63F0000u | r5(r) << 5); }
void Encoder::ret(Reg r) { word(0xD65F0000u | r5(r) << 5); }
void Encoder::nop() { word(0xD503201Fu); }
void Encoder::isb() { word(0xD5033FDFu); }
void Encoder::dmbIsh() { word(0xD5033BBFu); }
void Encoder::brk(uint16_t v) { word(0xD4200000u | uint32_t{v} << 5); }
void Encoder::udf() { word(0x00000000u); }

}  // namespace ww::native::arm64

// ---- The forms' test ----

#if __has_include("arm64_forms.h")
#include "arm64_forms.h"
#define WW_ARM64_FORMS 1
#endif

namespace ww::native::arm64 {

#ifdef WW_ARM64_FORMS
size_t formCount() { return std::size(forms::kRows); }

std::string checkForms() {
    using forms::Form;
    int wrongCount = 0;
    std::string first;
    for (const forms::Row& row : forms::kRows) {
        Encoder e;
        const Reg a = static_cast<Reg>(row.a), b = static_cast<Reg>(row.b), c = static_cast<Reg>(row.c);
        const VReg va = v(row.a), vb = v(row.b), vc = v(row.c);
        const Mem m{static_cast<Reg>(row.base), static_cast<Reg>(row.index), row.shift, row.disp};
        const auto cond = static_cast<Cond>(row.op);
        const auto alu = static_cast<Encoder::Alu>(row.op);
        const Target here = local(0);
        auto bindHere = [&] {
            const int l = e.label();
            e.bind(l);
        };
        switch (row.form) {
            case Form::Mov: e.mov(a, b); break;
            case Form::Mov32: e.mov32(a, b); break;
            case Form::MovSp: e.movSp(a, b); break;
            case Form::Madd: e.madd(a, b, c, x11); break;
            case Form::Msub: e.msub(a, b, c, x11); break;
            case Form::Smulh: e.smulh(a, b, c); break;
            case Form::Umulh: e.umulh(a, b, c); break;
            case Form::Sdiv: e.sdiv(a, b, c); break;
            case Form::Udiv: e.udiv(a, b, c); break;
            case Form::Alu: e.alu(alu, a, b, c, static_cast<int>(row.imm & 3), static_cast<int>(row.imm >> 2)); break;
            case Form::Alu32: e.alu32(alu, a, b, c, static_cast<int>(row.imm & 3), static_cast<int>(row.imm >> 2)); break;
            case Form::Csel: e.csel(cond, a, b, c); break;
            case Form::Csinc: e.csinc(cond, a, b, c); break;
            case Form::Csinv: e.csinv(cond, a, b, c); break;
            case Form::Csneg: e.csneg(cond, a, b, c); break;
            case Form::Clz: e.clz(a, b); break;
            case Form::Rbit: e.rbit(a, b); break;
            case Form::Rev: e.rev(a, b); break;
            case Form::Fop: e.fop(static_cast<Encoder::Fop>(row.op), va, vb, vc); break;
            case Form::Funary: e.funary(static_cast<Encoder::Funary>(row.op), va, vb); break;
            case Form::Fmov: e.fmov(va, vb); break;
            case Form::FmovToX: e.fmovToX(a, vb); break;
            case Form::FmovFromX: e.fmovFromX(va, b); break;
            case Form::FmovImm: e.fmovImm(va, static_cast<uint8_t>(row.imm)); break;
            case Form::Fcsel: e.fcsel(cond, va, vb, vc); break;
            case Form::Scvtf: e.scvtf(va, b); break;
            case Form::Fcvtzs: e.fcvtzs(a, vb); break;
            case Form::Fcvtms: e.fcvtms(a, vb); break;
            case Form::Fcvtps: e.fcvtps(a, vb); break;
            case Form::FcvtSD: e.fcvtSD(va, vb); break;
            case Form::FcvtDS: e.fcvtDS(va, vb); break;
            case Form::Fcmp: e.fcmp(va, vb); break;
            case Form::FcmpZero: e.fcmpZero(va); break;
            case Form::MovV: e.movV(va, vb); break;
            case Form::ZeroV: e.zeroV(va); break;
            case Form::InsX: e.insX(va, static_cast<int>(row.imm), b); break;
            case Form::UmovX: e.umovX(a, vb, static_cast<int>(row.imm)); break;
            case Form::InsV: e.insV(va, static_cast<int>(row.imm), vb, row.c); break;
            case Form::Cnt8: e.cnt8(va, vb); break;
            case Form::Addv8: e.addv8(va, vb); break;
            case Form::Vop: e.vop(static_cast<Encoder::Vop>(row.op), va, vb, vc); break;
            case Form::Vunary: e.vunary(static_cast<Encoder::Vunary>(row.op), va, vb); break;
            case Form::DupS: e.dupS(va, vb, static_cast<int>(row.imm)); break;
            case Form::DupD: e.dupD(va, vb, static_cast<int>(row.imm)); break;
            case Form::Movz: e.movz(a, static_cast<uint16_t>(row.imm), static_cast<int>(row.imm >> 16)); break;
            case Form::Movn: e.movn(a, static_cast<uint16_t>(row.imm), static_cast<int>(row.imm >> 16)); break;
            case Form::Movk: e.movk(a, static_cast<uint16_t>(row.imm), static_cast<int>(row.imm >> 16)); break;
            case Form::MovRef: e.movRef(a, Ref{RefKind::Function, static_cast<uint64_t>(row.imm)}); break;
            case Form::Adr: e.adr(a, 0); break;
            case Form::LoadK: e.loadK(a, 0x1234); break;
            case Form::LoadDK: e.loadDK(va, 2.5); break;
            case Form::LoadQK: {
                static const uint8_t k[16] = {1};
                e.loadQK(va, k);
                break;
            }
            case Form::AdrK: {
                static const uint8_t k[16] = {2};
                e.adrK(a, k, 16);
                break;
            }
            case Form::Br: e.br(a); break;
            case Form::Blr: e.blr(a); break;
            case Form::Ret: e.ret(a); break;
            case Form::Cbz: bindHere(); e.cbz(a, here); break;
            case Form::Cbnz: bindHere(); e.cbnz(a, here); break;
            case Form::Cbz32: bindHere(); e.cbz(a, here, true); break;
            case Form::Cbnz32: bindHere(); e.cbnz(a, here, true); break;
            case Form::Tbz: bindHere(); e.tbz(a, static_cast<int>(row.imm), here); break;
            case Form::Tbnz: bindHere(); e.tbnz(a, static_cast<int>(row.imm), here); break;
            case Form::BCond: bindHere(); e.jump(cond, here); break;
            case Form::B: bindHere(); e.jump(here); break;
            case Form::AddImm: e.addImm(alu, a, b, row.imm); break;
            case Form::LogicImm: e.logicImm(alu, a, b, static_cast<uint64_t>(row.imm)); break;
            case Form::LogicImm32: e.logicImm32(alu, a, b, static_cast<uint32_t>(row.imm)); break;
            case Form::ShiftBy: e.shiftBy(static_cast<Encoder::Shift>(row.op), a, b, c); break;
            case Form::ShiftImm: e.shiftImm(static_cast<Encoder::Shift>(row.op), a, b, static_cast<int>(row.imm)); break;
            case Form::Ubfm: e.ubfm(a, b, static_cast<int>(row.imm / 64), static_cast<int>(row.imm % 64)); break;
            case Form::Sbfm: e.sbfm(a, b, static_cast<int>(row.imm / 64), static_cast<int>(row.imm % 64)); break;
            case Form::Ubfm32: e.ubfm32(a, b, static_cast<int>(row.imm / 64), static_cast<int>(row.imm % 64)); break;
            case Form::Load: e.load(a, m); break;
            case Form::Load32: e.load32(a, m); break;
            case Form::LoadByte: e.loadByte(a, m); break;
            case Form::LoadSByte: e.loadSByte(a, m); break;
            case Form::LoadHalf: e.loadHalf(a, m); break;
            case Form::LoadSHalf: e.loadSHalf(a, m); break;
            case Form::LoadSWord: e.loadSWord(a, m); break;
            case Form::Store: e.store(m, a); break;
            case Form::Store32: e.store32(m, a); break;
            case Form::Store16: e.store16(m, a); break;
            case Form::StoreByte: e.storeByte(m, a); break;
            case Form::LoadD: e.loadD(va, m); break;
            case Form::StoreD: e.storeD(m, va); break;
            case Form::LoadS: e.loadS(va, m); break;
            case Form::StoreS: e.storeS(m, va); break;
            case Form::LoadQ: e.loadQ(va, m); break;
            case Form::StoreQ: e.storeQ(m, va); break;
            case Form::LoadPair: e.loadPair(a, b, m); break;
            case Form::StorePair: e.storePair(m, a, b); break;
            case Form::LoadPairD: e.loadPairD(va, vb, m); break;
            case Form::StorePairD: e.storePairD(m, va, vb); break;
            case Form::LoadPairQ: e.loadPairQ(va, vb, m); break;
            case Form::StorePairQ: e.storePairQ(m, va, vb); break;
            case Form::StorePairPre: e.storePairPre(m.base, m.disp, a, b); break;
            case Form::LoadPairPost: e.loadPairPost(a, b, m.base, m.disp); break;
            case Form::Nop: e.nop(); break;
            case Form::Isb: e.isb(); break;
            case Form::DmbIsh: e.dmbIsh(); break;
            case Form::Brk: e.brk(static_cast<uint16_t>(row.imm)); break;
            case Form::Udf: e.udf(); break;
        }
        const std::vector<uint8_t> got = e.flat();
        if (got.size() == row.size && std::memcmp(got.data(), row.bytes, row.size) == 0) continue;
        if (wrongCount++ == 0) {
            char text[200];
            uint32_t want = 0, made = 0;
            std::memcpy(&want, row.bytes, 4);
            if (got.size() >= 4) std::memcpy(&made, got.data(), 4);
            std::snprintf(text, sizeof text, "form %d (op %d, registers %d %d %d, imm %lld): %08x, the assembler's %08x (%zu bytes, %u)",
                          static_cast<int>(row.form), row.op, row.a, row.b, row.c, static_cast<long long>(row.imm), made, want, got.size(),
                          static_cast<unsigned>(row.size));
            first = text;
        }
    }
    if (wrongCount == 0) return "";
    return std::to_string(wrongCount) + " of " + std::to_string(std::size(forms::kRows)) + " forms wrong; the first: " + first;
}
#else
size_t formCount() { return 0; }
std::string checkForms() { return "arm64_forms.h is missing: tools/emitter/forms_arm64.ww makes it"; }
#endif

}  // namespace ww::native::arm64
