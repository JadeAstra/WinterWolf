// The x86-64 encoder (emitter plan part 2). See x64.h.

#include "x64.h"

#include "layout.h"
#include "native.h"
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <mutex>
#include <stdexcept>
#include <utility>

namespace ww::native::x64 {

namespace {
bool fits8(int64_t v) { return v >= -128 && v <= 127; }
bool byteNeedsRex(uint8_t r) { return r >= 4 && r <= 7; }  // spl, bpl, sil, dil
}  // namespace

void writeJump(uint8_t* mem, size_t place, const Jump& j, bool wide, size_t to) {
    auto rel32 = [&](size_t at) {
        const int32_t v = static_cast<int32_t>(static_cast<int64_t>(to) - static_cast<int64_t>(at + 4));
        std::memcpy(mem + at, &v, 4);
    };
    if (!wide) {
        mem[place] = j.cond == Always ? 0xEB : static_cast<uint8_t>(0x70 | j.cond);
        mem[place + 1] = static_cast<uint8_t>(static_cast<int8_t>(static_cast<int64_t>(to) - static_cast<int64_t>(place + 2)));
    } else if (j.cond == Always) {
        mem[place] = 0xE9;
        rel32(place + 1);
    } else {
        mem[place] = 0x0F, mem[place + 1] = static_cast<uint8_t>(0x80 | j.cond);
        rel32(place + 2);
    }
}
void writeConstant(uint8_t* mem, size_t piece, const Piece::Constant& c, size_t constantAt) {
    const size_t place = piece + c.at;
    const int32_t v = static_cast<int32_t>(static_cast<int64_t>(constantAt) - static_cast<int64_t>(place + 4 + c.after));
    std::memcpy(mem + place, &v, 4);
}
void fill(uint8_t* mem, size_t bytes) {
    Encoder e;
    e.nop(static_cast<int>(bytes));
    const std::vector<uint8_t> nops = e.flat();
    std::memcpy(mem, nops.data(), nops.size());
}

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
    // Each piece's place, every jump 32 bits (6 bytes a conditional one, 5 a jmp).
    std::vector<size_t> start(pieces_.size() + 1);
    std::vector<size_t> labelAt(static_cast<size_t>(nextLabel_), SIZE_MAX);
    size_t at = 0;
    for (size_t i = 0; i < pieces_.size(); i++) {
        start[i] = at;
        if (pieces_[i].label >= 0) labelAt[static_cast<size_t>(pieces_[i].label)] = at;
        at += pieces_[i].code.size();
        if (pieces_[i].jumps) at += pieces_[i].cond == Always ? 5 : 6;
    }
    std::vector<uint8_t> out;
    for (size_t i = 0; i < pieces_.size(); i++) {
        const Piece& p = pieces_[i];
        const size_t base = out.size();
        out.insert(out.end(), p.code.begin(), p.code.end());
        for (const Piece::Use& u : p.refs) std::memcpy(&out[base + u.at], &u.ref.value, 8);
        if (!p.jumps) continue;
        if (p.cond == Always) out.push_back(0xE9);
        else out.push_back(0x0F), out.push_back(static_cast<uint8_t>(0x80 | p.cond));
        int32_t rel = 0;
        if (p.target.kind == Target::Local) {
            const size_t to = labelAt.at(static_cast<size_t>(p.target.label));
            if (to == SIZE_MAX) throw std::runtime_error("x64: a jump to a label never placed");
            rel = static_cast<int32_t>(static_cast<int64_t>(to) - static_cast<int64_t>(out.size() + 4));
        }
        for (int k = 0; k < 4; k++) out.push_back(static_cast<uint8_t>(static_cast<uint32_t>(rel) >> (8 * k)));
    }
    return out;
}

// ---- Encoding ----

void Encoder::rex(bool w, uint8_t reg, uint8_t index, uint8_t base, bool byteReg) {
    if (reg == r10 || index == r10 || base == r10) namesScratch_ = true;
    const uint8_t r = static_cast<uint8_t>(0x40 | (w ? 8 : 0) | ((reg >> 3) & 1) << 2 | ((index >> 3) & 1) << 1 | ((base >> 3) & 1));
    if (r != 0x40 || byteReg) byte(r);
}

// Float instructions change their first register, d = d op s, so that a value still needed is copied first. AVX's forms name
// another register the result goes to, d = a op s, and neither copy nor reading it costs anything then. So where the last thing
// written is a copy of a to d and such an instruction on d follows, both are one. (Its 128-bit forms clear a register above its 16
// bytes, where SSE's keep what is there; nothing of ours or, by the calling conventions, of a C++ function's is there.)
// The register to read in d's place, or -1: the instruction is written as it always was.
bool Encoder::threeForm(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, bool memory) {
    const uint8_t which = op.size() == 2 && op.begin()[0] == 0x0F && !w ? op.begin()[1] : 0;
    const bool whole = opPrefix == 0 || opPrefix == 0x66;
    switch (which) {
        case 0x58: case 0x59: case 0x5C: case 0x5D: case 0x5E: case 0x5F: case 0xC2: return true;
        case 0x51: return !whole;                // (a whole register's root reads only s)
        case 0x10: return opPrefix == 0xF2 && !memory;
        case 0x12: case 0x16: case 0x14: case 0x15: case 0x54: case 0x55: case 0x56: case 0x57: case 0xC6: return whole;
        case 0x60: case 0x61: case 0x62: case 0x63: case 0x66: case 0x6B: case 0x6C: case 0xDB: case 0xDF: case 0xEB: return opPrefix == 0x66;
        default: return false;
    }
}
int Encoder::three(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t d, bool memory) {
    const bool has = threeForm(opPrefix, w, op, memory);
    if (first_ >= 0) {
        if (!has) throw std::runtime_error("x64: first() before an instruction with no form of three registers");
        return std::exchange(first_, -1);
    }
    const Copied c = copied_;
    if (!has || c.d != d || c.piece != pieces_.size() || c.to != code().size() || !processor().avx) return -1;
    code().resize(c.from);
    copied_.d = -1;
    return c.a;
}
bool Encoder::first(Xmm a) {
    if (!processor().avx) return false;
    first_ = a.n;
    return true;
}
// AVX's prefix (128 bits, W 0) and the operation: of two bytes where it can be, or three.
void Encoder::vex(uint8_t opPrefix, uint8_t op, uint8_t reg, uint8_t index, uint8_t base, uint8_t a) {
    if (index == r10 || base == r10) namesScratch_ = true;
    const uint8_t pp = opPrefix == 0 ? 0 : opPrefix == 0x66 ? 1 : opPrefix == 0xF3 ? 2 : 3;
    const uint8_t low = static_cast<uint8_t>((~a & 15) << 3 | pp), r = reg < 8 ? 0x80 : 0;
    if (index < 8 && base < 8) {
        byte(0xC5), byte(static_cast<uint8_t>(r | low));
    } else {
        byte(0xC4), byte(static_cast<uint8_t>(r | (index < 8 ? 0x40 : 0) | (base < 8 ? 0x20 : 0) | 1)), byte(low);
    }
    byte(op);
}

void Encoder::rr(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t reg, uint8_t rmReg, bool byteRegs) {
    const bool own = first_ >= 0;
    if (given_.n == rmReg && given_.n >= 0 && (own || rmReg != reg) && threeForm(opPrefix, w, op, false) && op.begin()[1] != 0x10 && op.begin()[1] != 0x12 &&
        op.begin()[1] != 0x16 && given_.bytes >= (opPrefix == 0xF2 ? 8 : opPrefix == 0xF3 ? 4 : 16) && processor().avx) {
        const int a = three(opPrefix, w, op, reg, false);
        const Mem m = given_.from;
        vex(opPrefix, op.begin()[1], reg, m.index == noReg ? 0 : m.index, m.base, a >= 0 ? static_cast<uint8_t>(a) : reg);
        modrmMem(reg, m);
        given_.n = -1;
        took_ = true;
        return;
    }
    if (const int a = three(opPrefix, w, op, reg, false); a >= 0) {
        const uint8_t s = !own && rmReg == reg ? static_cast<uint8_t>(a) : rmReg;  // (d op d, d a copy of a)
        vex(opPrefix, op.begin()[1], reg, 0, s, static_cast<uint8_t>(a));
        byte(static_cast<uint8_t>(0xC0 | (reg & 7) << 3 | (s & 7)));
        return;
    }
    if (opPrefix != 0) byte(opPrefix);
    rex(w, reg, 0, rmReg, byteRegs && (byteNeedsRex(reg) || byteNeedsRex(rmReg)));
    for (uint8_t b : op) byte(b);
    byte(static_cast<uint8_t>(0xC0 | (reg & 7) << 3 | (rmReg & 7)));
}

void Encoder::modrmMem(uint8_t reg, const Mem& m) {
    if (m.base == noReg) throw std::runtime_error("x64: a memory operand with no base");
    if (m.index == rsp) throw std::runtime_error("x64: rsp as an index");
    const uint8_t base = m.base & 7;
    const bool sib = base == 4 || m.index != noReg;
    const uint8_t mod = m.disp == 0 && base != 5 ? 0 : fits8(m.disp) ? 1 : 2;
    if (!sib) {
        byte(static_cast<uint8_t>(mod << 6 | (reg & 7) << 3 | base));
    } else {
        const uint8_t ss = m.scale == 1 ? 0 : m.scale == 2 ? 1 : m.scale == 4 ? 2 : m.scale == 8 ? 3 : 0xFF;
        if (ss == 0xFF) throw std::runtime_error("x64: a scale other than 1, 2, 4 or 8");
        const uint8_t index = m.index == noReg ? 4 : (m.index & 7);
        byte(static_cast<uint8_t>(mod << 6 | (reg & 7) << 3 | 4));
        byte(static_cast<uint8_t>(ss << 6 | index << 3 | base));
    }
    if (mod == 1) byte(static_cast<uint8_t>(static_cast<int8_t>(m.disp)));
    else if (mod == 2) dword(static_cast<uint32_t>(m.disp));
}

void Encoder::rm(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t reg, const Mem& m, uint8_t, bool byteReg) {
    if (const int a = three(opPrefix, w, op, reg, true); a >= 0) {
        vex(opPrefix, op.begin()[1], reg, m.index == noReg ? 0 : m.index, m.base, static_cast<uint8_t>(a));
        modrmMem(reg, m);
        return;
    }
    if (opPrefix != 0) byte(opPrefix);
    rex(w, reg, m.index == noReg ? 0 : m.index, m.base, byteReg && byteNeedsRex(reg));
    for (uint8_t b : op) byte(b);
    modrmMem(reg, m);
}

// The constants of sixteen bytes every region reads, one of each (0.10.00002): a table in the first two gigabytes, where an instruction can name
// a place by itself. In each region's own code before: a value's kind, laid beside its number as a slot is written, was in the cache once for
// every region that writes one, each time a line of 64 bytes for sixteen. 0: no such memory to be had, or the table full, and the region
// keeps the constant. WW_CONSTANTS_EACH=1: each its own, as before.
static uint32_t constantPlace(const uint8_t* data) {
    struct Table {
        std::mutex lock;
        uint8_t* base = nullptr;
        size_t used = 0;
        std::map<std::array<uint8_t, 16>, uint32_t> at;
    };
    static constexpr size_t kBytes = 65536;
    static Table* const table = [] {
        auto* const t = new Table();
        if (std::getenv("WW_CONSTANTS_EACH") == nullptr) t->base = static_cast<uint8_t*>(lowMemory(kBytes));
        return t;
    }();
    if (table->base == nullptr) return 0;
    std::array<uint8_t, 16> key;
    std::memcpy(key.data(), data, 16);
    std::lock_guard<std::mutex> hold(table->lock);
    if (const auto found = table->at.find(key); found != table->at.end()) return found->second;
    if (table->used + 16 > kBytes) return 0;
    uint8_t* const place = table->base + table->used;
    table->used += 16;
    std::memcpy(place, data, 16);
    const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(place));
    table->at.emplace(key, address);
    return address;
}

void Encoder::ripConstant(uint8_t opPrefix, bool w, std::initializer_list<uint8_t> op, uint8_t reg, const uint8_t* data, uint8_t immBytes) {
    if (const int a = three(opPrefix, w, op, reg, true); a >= 0) {
        vex(opPrefix, op.begin()[1], reg, 0, 0, static_cast<uint8_t>(a));
    } else {
        if (opPrefix != 0) byte(opPrefix);
        rex(w, reg, 0, 0);
        for (uint8_t b : op) byte(b);
    }
    if (const uint32_t place = shares_ ? constantPlace(data) : 0; place != 0) {  // ([an address of 32 bits]: a SIB byte with no base)
        byte(static_cast<uint8_t>((reg & 7) << 3 | 4));
        byte(0x25);
        dword(place);
        return;
    }
    byte(static_cast<uint8_t>((reg & 7) << 3 | 5));
    Piece::Constant k{static_cast<uint32_t>(code().size()), immBytes, std::vector<uint8_t>(data, data + 16)};
    pieces_.back().constants.push_back(k);
    dword(0);
}

// ---- Moves ----

void Encoder::mov(Reg d, Reg s) { rr(0, true, {0x89}, s, d); }
void Encoder::mov32(Reg d, Reg s) { rr(0, false, {0x89}, s, d); }
void Encoder::movImm(Reg d, int64_t v) {
    if (v >= 0 && v <= 0xFFFFFFFFll) movImmU32(d, static_cast<uint32_t>(v));
    else if (v >= INT32_MIN && v <= INT32_MAX) movImm32(d, static_cast<int32_t>(v));
    else movImm64(d, v);
}
void Encoder::movImm32(Reg d, int32_t v) {
    rex(true, 0, 0, d);
    byte(0xC7);
    byte(static_cast<uint8_t>(0xC0 | (d & 7)));
    dword(static_cast<uint32_t>(v));
}
void Encoder::movImmU32(Reg d, uint32_t v) {
    rex(false, 0, 0, d);
    byte(static_cast<uint8_t>(0xB8 | (d & 7)));
    dword(v);
}
void Encoder::movImm64(Reg d, int64_t v) {
    rex(true, 0, 0, d);
    byte(static_cast<uint8_t>(0xB8 | (d & 7)));
    qword(static_cast<uint64_t>(v));
}
void Encoder::movRef(Reg d, const Ref& r) {
    if (r.value != 0 && r.value <= 0xFFFFFFFFull) {  // (known already, and in the first four gigabytes: layout.h's lowMemory)
        movImmU32(d, static_cast<uint32_t>(r.value));
        return;
    }
    rex(true, 0, 0, d);
    byte(static_cast<uint8_t>(0xB8 | (d & 7)));
    pieces_.back().refs.push_back(Piece::Use{static_cast<uint32_t>(code().size()), r});
    qword(0);
}
void Encoder::load(Reg d, const Mem& m) { rm(0, true, {0x8B}, d, m); }
void Encoder::load32(Reg d, const Mem& m) { rm(0, false, {0x8B}, d, m); }
void Encoder::loadByte(Reg d, const Mem& m) { rm(0, false, {0x0F, 0xB6}, d, m); }
void Encoder::loadSByte(Reg d, const Mem& m) { rm(0, true, {0x0F, 0xBE}, d, m); }
void Encoder::loadWord16(Reg d, const Mem& m) { rm(0, false, {0x0F, 0xB7}, d, m); }
void Encoder::loadSWord16(Reg d, const Mem& m) { rm(0, true, {0x0F, 0xBF}, d, m); }
void Encoder::loadSDword(Reg d, const Mem& m) { rm(0, true, {0x63}, d, m); }
void Encoder::store(const Mem& m, Reg s) { rm(0, true, {0x89}, s, m); }
void Encoder::store32(const Mem& m, Reg s) { rm(0, false, {0x89}, s, m); }
void Encoder::store16(const Mem& m, Reg s) { rm(0x66, false, {0x89}, s, m); }
void Encoder::storeByte(const Mem& m, Reg s) { rm(0, false, {0x88}, s, m, 0, true); }
void Encoder::storeImm32(const Mem& m, int32_t v) {
    rm(0, true, {0xC7}, 0, m);
    dword(static_cast<uint32_t>(v));
}
void Encoder::storeByteImm(const Mem& m, uint8_t v) {
    rm(0, false, {0xC6}, 0, m);
    byte(v);
}
void Encoder::lea(Reg d, const Mem& m) { rm(0, true, {0x8D}, d, m); }
void Encoder::movzxByte(Reg d, Reg s) {
    if (byteNeedsRex(s)) {
        rex(false, d, 0, s, true);
        byte(0x0F), byte(0xB6);
        byte(static_cast<uint8_t>(0xC0 | (d & 7) << 3 | (s & 7)));
    } else {
        rr(0, false, {0x0F, 0xB6}, d, s);
    }
}
void Encoder::cmov(Cond c, Reg d, Reg s) { rr(0, true, {0x0F, static_cast<uint8_t>(0x40 | c)}, d, s); }
void Encoder::set(Cond c, Reg d) {
    rex(false, 0, 0, d, byteNeedsRex(d));
    byte(0x0F), byte(static_cast<uint8_t>(0x90 | c));
    byte(static_cast<uint8_t>(0xC0 | (d & 7)));
}

// ---- Whole numbers ----

void Encoder::alu(Alu op, Reg d, Reg s) { rr(0, true, {static_cast<uint8_t>(op * 8 + 1)}, s, d); }
void Encoder::alu32(Alu op, Reg d, Reg s) { rr(0, false, {static_cast<uint8_t>(op * 8 + 1)}, s, d); }
void Encoder::aluImm(Alu op, Reg d, int32_t v) {
    if (fits8(v)) {
        rr(0, true, {0x83}, op, d);
        byte(static_cast<uint8_t>(static_cast<int8_t>(v)));
    } else if (d == rax) {
        // The short form an assembler picks for rax: op rax, imm32.
        rex(true, 0, 0, 0);
        byte(static_cast<uint8_t>(op * 8 + 5));
        dword(static_cast<uint32_t>(v));
    } else {
        rr(0, true, {0x81}, op, d);
        dword(static_cast<uint32_t>(v));
    }
}
void Encoder::aluLoad(Alu op, Reg d, const Mem& m) { rm(0, true, {static_cast<uint8_t>(op * 8 + 3)}, d, m); }
void Encoder::aluStore(Alu op, const Mem& m, Reg s) { rm(0, true, {static_cast<uint8_t>(op * 8 + 1)}, s, m); }
void Encoder::aluMemImm(Alu op, const Mem& m, int32_t v) {
    if (fits8(v)) {
        rm(0, true, {0x83}, op, m);
        byte(static_cast<uint8_t>(static_cast<int8_t>(v)));
    } else {
        rm(0, true, {0x81}, op, m);
        dword(static_cast<uint32_t>(v));
    }
}
void Encoder::cmp32MemImm(const Mem& m, int32_t v) {
    if (fits8(v)) {
        rm(0, false, {0x83}, 7, m);
        byte(static_cast<uint8_t>(static_cast<int8_t>(v)));
    } else {
        rm(0, false, {0x81}, 7, m);
        dword(static_cast<uint32_t>(v));
    }
}
void Encoder::cmpByteImm(const Mem& m, uint8_t v) {
    rm(0, false, {0x80}, 7, m);
    byte(v);
}
void Encoder::test(Reg a, Reg b) { rr(0, true, {0x85}, b, a); }
void Encoder::test32(Reg a, Reg b) { rr(0, false, {0x85}, b, a); }
void Encoder::testByte(Reg a, Reg b) { rr(0, false, {0x84}, b, a, true); }
void Encoder::testImm(Reg a, int32_t v) {
    if (a == rax) {
        rex(true, 0, 0, 0);
        byte(0xA9);
    } else {
        rr(0, true, {0xF7}, 0, a);
    }
    dword(static_cast<uint32_t>(v));
}
void Encoder::testByteMemImm(const Mem& m, uint8_t v) {
    rm(0, false, {0xF6}, 0, m);
    byte(v);
}
void Encoder::imul(Reg d, Reg s) { rr(0, true, {0x0F, 0xAF}, d, s); }
void Encoder::imulImm(Reg d, Reg s, int32_t v) {
    if (fits8(v)) {
        rr(0, true, {0x6B}, d, s);
        byte(static_cast<uint8_t>(static_cast<int8_t>(v)));
    } else {
        rr(0, true, {0x69}, d, s);
        dword(static_cast<uint32_t>(v));
    }
}
void Encoder::neg(Reg d) { rr(0, true, {0xF7}, 3, d); }
void Encoder::notReg(Reg d) { rr(0, true, {0xF7}, 2, d); }
void Encoder::inc(Reg d) { rr(0, true, {0xFF}, 0, d); }
void Encoder::dec(Reg d) { rr(0, true, {0xFF}, 1, d); }
void Encoder::incMem(const Mem& m) { rm(0, true, {0xFF}, 0, m); }
void Encoder::cqo() { byte(0x48), byte(0x99); }
void Encoder::idiv(Reg s) { rr(0, true, {0xF7}, 7, s); }
void Encoder::imulWide(Reg s) { rr(0, true, {0xF7}, 5, s); }
void Encoder::div32(Reg s) { rr(0, false, {0xF7}, 6, s); }
void Encoder::div(Reg s) { rr(0, true, {0xF7}, 6, s); }
void Encoder::shiftCl(Shift op, Reg d) { rr(0, true, {0xD3}, op, d); }
void Encoder::shiftImm(Shift op, Reg d, uint8_t n) {
    if (n == 1) {
        rr(0, true, {0xD1}, op, d);
    } else {
        rr(0, true, {0xC1}, op, d);
        byte(n);
    }
}
void Encoder::bswap(Reg d) {
    rex(true, 0, 0, d);
    byte(0x0F), byte(static_cast<uint8_t>(0xC8 | (d & 7)));
}
void Encoder::popcnt(Reg d, Reg s) { rr(0xF3, true, {0x0F, 0xB8}, d, s); }
void Encoder::lzcnt(Reg d, Reg s) { rr(0xF3, true, {0x0F, 0xBD}, d, s); }
void Encoder::tzcnt(Reg d, Reg s) { rr(0xF3, true, {0x0F, 0xBC}, d, s); }

// ---- Floats ----

void Encoder::movsd(Xmm d, Xmm s) { rr(0xF2, false, {0x0F, 0x10}, d.n, s.n); }
void Encoder::movapd(Xmm d, Xmm s) {
    const size_t from = code().size();
    rr(0, false, {0x0F, 0x28}, d.n, s.n);
    copied_ = Copied{d.n, s.n, pieces_.size(), from, code().size()};
}
void Encoder::loadsd(Xmm d, const Mem& m) {
    const size_t start = code().size();
    rm(0xF2, false, {0x0F, 0x10}, d.n, m);
    loaded(d, m, 8, start);
}
void Encoder::storesd(const Mem& m, Xmm s) { rm(0xF2, false, {0x0F, 0x11}, s.n, m); }
void Encoder::loadss(Xmm d, const Mem& m) { rm(0xF3, false, {0x0F, 0x10}, d.n, m); }
void Encoder::storess(const Mem& m, Xmm s) { rm(0xF3, false, {0x0F, 0x11}, s.n, m); }
void Encoder::movlpdLoad(Xmm d, const Mem& m) { rm(0x66, false, {0x0F, 0x12}, d.n, m); }
void Encoder::movhpdLoad(Xmm d, const Mem& m) { rm(0x66, false, {0x0F, 0x16}, d.n, m); }
void Encoder::movhpdStore(const Mem& m, Xmm s) { rm(0x66, false, {0x0F, 0x17}, s.n, m); }
void Encoder::loadupd(Xmm d, const Mem& m) {
    const size_t start = code().size();
    rm(0, false, {0x0F, 0x10}, d.n, m);
    loaded(d, m, 16, start);
}
void Encoder::storeupd(const Mem& m, Xmm s) { rm(0, false, {0x0F, 0x11}, s.n, m); }
void Encoder::loadapd(Xmm d, const Mem& m) { rm(0, false, {0x0F, 0x28}, d.n, m); }
void Encoder::movqToXmm(Xmm d, Reg s) { rr(0x66, true, {0x0F, 0x6E}, d.n, s); }
void Encoder::movqFromXmm(Reg d, Xmm s) { rr(0x66, true, {0x0F, 0x7E}, s.n, d); }
void Encoder::sd(Sse op, Xmm d, Xmm s) { rr(0xF2, false, {0x0F, op}, d.n, s.n); }
void Encoder::sdLoad(Sse op, Xmm d, const Mem& m) { rm(0xF2, false, {0x0F, op}, d.n, m); }
void Encoder::pd(Sse op, Xmm d, Xmm s) { rr(0x66, false, {0x0F, op}, d.n, s.n); }
void Encoder::ucomisd(Xmm a, Xmm b) { rr(0x66, false, {0x0F, 0x2E}, a.n, b.n); }
void Encoder::ucomisdLoad(Xmm a, const Mem& m) { rm(0x66, false, {0x0F, 0x2E}, a.n, m); }
void Encoder::cvtsi2sd(Xmm d, Reg s) { rr(0xF2, true, {0x0F, 0x2A}, d.n, s); }
void Encoder::cvttsd2si(Reg d, Xmm s) { rr(0xF2, true, {0x0F, 0x2C}, d, s.n); }
void Encoder::cvtsd2ss(Xmm d, Xmm s) { rr(0xF2, false, {0x0F, 0x5A}, d.n, s.n); }
void Encoder::cvtss2sd(Xmm d, Xmm s) { rr(0xF3, false, {0x0F, 0x5A}, d.n, s.n); }
void Encoder::xorpd(Xmm d, Xmm s) { rr(0, false, {0x0F, 0x57}, d.n, s.n); }
void Encoder::andpd(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x54}, d.n, s.n); }
void Encoder::andpdLoad(Xmm d, const Mem& m) { rm(0x66, false, {0x0F, 0x54}, d.n, m); }
void Encoder::xorpdLoad(Xmm d, const Mem& m) { rm(0, false, {0x0F, 0x57}, d.n, m); }
void Encoder::andpdK(Xmm d, const uint8_t (&data)[16]) { ripConstant(0x66, false, {0x0F, 0x54}, d.n, data); }
void Encoder::xorpdK(Xmm d, const uint8_t (&data)[16]) { ripConstant(0, false, {0x0F, 0x57}, d.n, data); }
void Encoder::unpcklpd(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x14}, d.n, s.n); }
void Encoder::unpckhpd(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x15}, d.n, s.n); }
void Encoder::punpcklqdq(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x6C}, d.n, s.n); }
void Encoder::movhlps(Xmm d, Xmm s) { rr(0, false, {0x0F, 0x12}, d.n, s.n); }
void Encoder::movlhps(Xmm d, Xmm s) { rr(0, false, {0x0F, 0x16}, d.n, s.n); }
void Encoder::shufpd(Xmm d, Xmm s, uint8_t imm) {
    rr(0x66, false, {0x0F, 0xC6}, d.n, s.n);
    byte(imm);
}
void Encoder::pxor(Xmm d, Xmm s) { rr(0, false, {0x0F, 0x57}, d.n, s.n); }
void Encoder::cmpsd(Xmm d, Xmm s, uint8_t pred) {
    rr(0xF2, false, {0x0F, 0xC2}, d.n, s.n);
    byte(pred);
}
void Encoder::roundsd(Xmm d, Xmm s, uint8_t mode) {
    rr(0x66, false, {0x0F, 0x3A, 0x0B}, d.n, s.n);
    byte(mode);
}
void Encoder::ps(Sse op, Xmm d, Xmm s) { rr(0, false, {0x0F, op}, d.n, s.n); }
void Encoder::cvtps2pd(Xmm d, Xmm s) { rr(0, false, {0x0F, 0x5A}, d.n, s.n); }
void Encoder::unpcklps(Xmm d, Xmm s) { rr(0, false, {0x0F, 0x14}, d.n, s.n); }
void Encoder::unpckhps(Xmm d, Xmm s) { rr(0, false, {0x0F, 0x15}, d.n, s.n); }
void Encoder::packssdw(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x6B}, d.n, s.n); }
void Encoder::packsswb(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x63}, d.n, s.n); }
void Encoder::punpcklbw(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x60}, d.n, s.n); }
void Encoder::punpcklwd(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x61}, d.n, s.n); }
void Encoder::punpckldq(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x62}, d.n, s.n); }
void Encoder::pcmpgtd(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0x66}, d.n, s.n); }
void Encoder::pand(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0xDB}, d.n, s.n); }
void Encoder::pandn(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0xDF}, d.n, s.n); }
void Encoder::por(Xmm d, Xmm s) { rr(0x66, false, {0x0F, 0xEB}, d.n, s.n); }
void Encoder::cmpps(Xmm d, Xmm s, uint8_t pred) {
    rr(0, false, {0x0F, 0xC2}, d.n, s.n);
    byte(pred);
}
void Encoder::cmppd(Xmm d, Xmm s, uint8_t pred) {
    rr(0x66, false, {0x0F, 0xC2}, d.n, s.n);
    byte(pred);
}
void Encoder::shufps(Xmm d, Xmm s, uint8_t imm) {
    rr(0, false, {0x0F, 0xC6}, d.n, s.n);
    byte(imm);
}
void Encoder::pshufd(Xmm d, Xmm s, uint8_t imm) {
    rr(0x66, false, {0x0F, 0x70}, d.n, s.n);
    byte(imm);
}
void Encoder::movmskps(Reg d, Xmm s) { rr(0, false, {0x0F, 0x50}, d, s.n); }
void Encoder::movmskpd(Reg d, Xmm s) { rr(0x66, false, {0x0F, 0x50}, d, s.n); }

// ---- Constants ----

void Encoder::loadupdK(Xmm d, const uint8_t (&data)[16]) { ripConstant(0, false, {0x0F, 0x10}, d.n, data); }
void Encoder::loadapdK(Xmm d, const uint8_t (&data)[16]) { ripConstant(0, false, {0x0F, 0x28}, d.n, data); }
namespace {
void doubleBytes(uint8_t (&k)[16], double v) {
    std::memset(k, 0, 16);
    std::memcpy(k, &v, 8);
}
}  // namespace
void Encoder::loadsdK(Xmm d, double v) {
    uint8_t k[16];
    doubleBytes(k, v);
    ripConstant(0xF2, false, {0x0F, 0x10}, d.n, k);
}
void Encoder::sdK(Sse op, Xmm d, double v) {
    uint8_t k[16];
    doubleBytes(k, v);
    ripConstant(0xF2, false, {0x0F, op}, d.n, k);
}
void Encoder::ucomisdK(Xmm a, double v) {
    uint8_t k[16];
    doubleBytes(k, v);
    ripConstant(0x66, false, {0x0F, 0x2E}, a.n, k);
}
void Encoder::loadK(Reg d, int64_t v) {
    uint8_t k[16] = {};
    std::memcpy(k, &v, 8);
    ripConstant(0, true, {0x8B}, d, k);
}
void Encoder::leaK(Reg d, const void* data, size_t bytes) {
    if (bytes == 0 || bytes % 16 != 0) throw std::runtime_error("x64: a constant not a multiple of 16 bytes");
    const uint8_t zero[16] = {};
    const bool shared = std::exchange(shares_, false);
    ripConstant(0, true, {0x8D}, d, zero);
    shares_ = shared;
    const uint8_t* const from = static_cast<const uint8_t*>(data);
    pieces_.back().constants.back().data.assign(from, from + bytes);
}

// ---- Jumps and calls ----

void Encoder::jump(const Target& t) { jump(Always, t); }
void Encoder::jump(Cond c, const Target& t) {
    Piece& p = pieces_.back();
    p.jumps = true;
    p.cond = c;
    p.target = t.kind == Target::Next && nextIs >= 0 ? local(nextIs) : t;
    pieces_.emplace_back();
    pieces_.back().cold = cold_;
}
void Encoder::ret() { byte(0xC3); }
void Encoder::callReg(Reg r) { namesScratch_ = true, rr(0, false, {0xFF}, 2, r); }
void Encoder::jumpReg(Reg r) { namesScratch_ = true, rr(0, false, {0xFF}, 4, r); }
void Encoder::push(Reg r) {
    rex(false, 0, 0, r);
    byte(static_cast<uint8_t>(0x50 | (r & 7)));
}
void Encoder::pop(Reg r) {
    rex(false, 0, 0, r);
    byte(static_cast<uint8_t>(0x58 | (r & 7)));
}
void Encoder::nop(int n) {
    static const uint8_t forms[10][9] = {{},
                                         {0x90},
                                         {0x66, 0x90},
                                         {0x0F, 0x1F, 0x00},
                                         {0x0F, 0x1F, 0x40, 0x00},
                                         {0x0F, 0x1F, 0x44, 0x00, 0x00},
                                         {0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00},
                                         {0x0F, 0x1F, 0x80, 0x00, 0x00, 0x00, 0x00},
                                         {0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00},
                                         {0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00}};
    while (n > 0) {
        const int k = n > 9 ? 9 : n;
        for (int i = 0; i < k; i++) byte(forms[k][i]);
        n -= k;
    }
}
void Encoder::ud2() { byte(0x0F), byte(0x0B); }

}  // namespace ww::native::x64
