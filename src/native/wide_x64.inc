// The steps of Float4, Mask4, Float2 and Mask2 as the x86-64 encoder writes them (0.9.50408): included by
// steps_x64.cpp. What each does is said by its C++, wide_steps.inc. (SSE2 alone; xmm13 to xmm15 a step's own.)

// d = a op b, `op` changing its first register: in d where it may be, else in xmm15 first. `swaps`: a op b the same as
// b op a (but for which of two that are not numbers it gives, which nothing tells apart: a Float4's are all alike).
template <class Op>
bool wideTwo(Encoder& e, const Step& st, bool swaps, Op op) {
    const Xmm d = F(st, 0), a = F(st, 1), b = F(st, 2);
    if (d.n == a.n) {
        op(d, b);
    } else if (d.n != b.n) {
        e.movapd(d, a);
        op(d, b);
    } else if (swaps) {
        op(d, a);
    } else {
        e.movapd(xmm(15), a);
        op(xmm(15), b);
        e.movapd(d, xmm(15));
    }
    return true;
}
#define WIDE_SSE(name, which, swaps)                                                                                                       \
    STEP(v4##name) { (void)p; return wideTwo(e, st, swaps, [&](Xmm d, Xmm s) { e.ps(Enc::which, d, s); }); }                              \
    STEP(v2##name) { (void)p; return wideTwo(e, st, swaps, [&](Xmm d, Xmm s) { e.pd(Enc::which, d, s); }); }
WIDE_SSE(add, AddF, true)
WIDE_SSE(sub, SubF, false)
WIDE_SSE(mul, MulF, true)
WIDE_SSE(div, DivF, false)
WIDE_SSE(min, MinF, false)
WIDE_SSE(max, MaxF, false)
#undef WIDE_SSE
#define WIDE_CMP(name, pred, swaps)                                                                                                        \
    STEP(v4##name) { (void)p; return wideTwo(e, st, swaps, [&](Xmm d, Xmm s) { e.cmpps(d, s, pred); }); }                                 \
    STEP(v2##name) { (void)p; return wideTwo(e, st, swaps, [&](Xmm d, Xmm s) { e.cmppd(d, s, pred); }); }
WIDE_CMP(eq, 0, true)
WIDE_CMP(lt, 1, false)
WIDE_CMP(le, 2, false)
#undef WIDE_CMP
STEP(vand) { (void)p; return wideTwo(e, st, true, [&](Xmm d, Xmm s) { e.pand(d, s); }); }
STEP(vandn) { (void)p; return wideTwo(e, st, false, [&](Xmm d, Xmm s) { e.pandn(d, s); }); }
STEP(vor) { (void)p; return wideTwo(e, st, true, [&](Xmm d, Xmm s) { e.por(d, s); }); }
STEP(v4low) { (void)p; return wideTwo(e, st, false, [&](Xmm d, Xmm s) { e.unpcklps(d, s); }); }
STEP(v4high) { (void)p; return wideTwo(e, st, false, [&](Xmm d, Xmm s) { e.unpckhps(d, s); }); }
STEP(vfirsts) { (void)p; return wideTwo(e, st, false, [&](Xmm d, Xmm s) { e.unpcklpd(d, s); }); }
STEP(vlasts) { (void)p; return wideTwo(e, st, false, [&](Xmm d, Xmm s) { e.unpckhpd(d, s); }); }

constexpr uint8_t kSigns4[16] = {0, 0, 0, 0x80, 0, 0, 0, 0x80, 0, 0, 0, 0x80, 0, 0, 0, 0x80};
constexpr uint8_t kAllButSigns4[16] = {0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x7F, 0xFF, 0xFF, 0xFF, 0x7F};
constexpr uint8_t kAllOnes[16] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
constexpr uint8_t kByteOnes[16] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
STEP(v4neg) { (void)p; writeF(e, Fn(st, 0), F(st, 1)); e.xorpdK(F(st, 0), kSigns4); return true; }
STEP(v2neg) { (void)p; writeF(e, Fn(st, 0), F(st, 1)); e.xorpdK(F(st, 0), kSignBit); return true; }
STEP(v4abs) { (void)p; writeF(e, Fn(st, 0), F(st, 1)); e.andpdK(F(st, 0), kAllButSigns4); return true; }
STEP(v2abs) { (void)p; writeF(e, Fn(st, 0), F(st, 1)); e.andpdK(F(st, 0), kAllButSign); return true; }
STEP(vnot) { (void)p; writeF(e, Fn(st, 0), F(st, 1)); e.xorpdK(F(st, 0), kAllOnes); return true; }
STEP(v4sqrt) { (void)p; e.ps(Enc::Sqrt, F(st, 0), F(st, 1)); return true; }
STEP(v2sqrt) { (void)p; e.pd(Enc::Sqrt, F(st, 0), F(st, 1)); return true; }

// `to` = f as a 32-bit float, the rest of it 0.
void narrowed(Encoder& e, Xmm to, Xmm f) {
    e.xorpd(to, to);
    e.cvtsd2ss(to, f);
}
STEP(v4all) {
    (void)p;
    narrowed(e, xmm(15), F(st, 1));
    e.shufps(xmm(15), xmm(15), 0);
    e.movapd(F(st, 0), xmm(15));
    return true;
}
STEP(v2all) {
    (void)p;
    writeF(e, Fn(st, 0), F(st, 1));
    e.unpcklpd(F(st, 0), F(st, 0));
    return true;
}
STEP(v4of) {
    (void)p;
    narrowed(e, xmm(15), F(st, 1));
    narrowed(e, xmm(14), F(st, 2));
    e.unpcklps(xmm(15), xmm(14));
    e.movapd(F(st, 0), xmm(15));
    return true;
}
// Float register 0 = xmm`from`'s low float, the rest 0.
bool aloneF(Encoder& e, const Step& st, int from) {
    e.xorpd(F(st, 0), F(st, 0));
    e.movsd(F(st, 0), xmm(from));
    return true;
}
STEP(v4lane) {
    (void)p;
    e.pshufd(xmm(15), F(st, 1), static_cast<uint8_t>(st.ki & 3));
    e.xorpd(F(st, 0), F(st, 0));
    e.cvtss2sd(F(st, 0), xmm(15));
    return true;
}
STEP(v2lane) {
    (void)p;
    e.movapd(xmm(15), F(st, 1));
    if ((st.ki & 1) != 0) e.unpckhpd(xmm(15), xmm(15));
    return aloneF(e, st, 15);
}
STEP(v4sum) {
    (void)p;
    e.cvtps2pd(xmm(14), F(st, 1));  // x, y
    e.pshufd(xmm(15), F(st, 1), 0x0E);
    e.cvtps2pd(xmm(15), xmm(15));  // z, w
    e.movapd(xmm(13), xmm(14));
    e.unpckhpd(xmm(13), xmm(13));
    e.sd(Enc::AddF, xmm(14), xmm(13));
    e.sd(Enc::AddF, xmm(14), xmm(15));
    e.unpckhpd(xmm(15), xmm(15));
    e.sd(Enc::AddF, xmm(14), xmm(15));
    return aloneF(e, st, 14);
}
STEP(v2sum) {
    (void)p;
    e.movapd(xmm(14), F(st, 1));
    e.movapd(xmm(15), xmm(14));
    e.unpckhpd(xmm(15), xmm(15));
    e.sd(Enc::AddF, xmm(14), xmm(15));
    return aloneF(e, st, 14);
}
STEP(m4bits) { (void)p; e.movmskps(I(st, 0), F(st, 1)); return true; }
STEP(m2bits) { (void)p; e.movmskpd(I(st, 0), F(st, 1)); return true; }

// What a value keeps in memory: sixteen bytes as they are, or a mask's answers, a byte each.
enum class WideKind { Q, M, N };
// A mask's bytes in xmm15 (each 1 or 0) made as wide as what they answer for, in d.
void widened(Encoder& e, WideKind kind, Xmm d) {
    e.punpcklbw(xmm(15), xmm(15));
    e.punpcklwd(xmm(15), xmm(15));
    if (kind == WideKind::N) e.punpckldq(xmm(15), xmm(15));
    e.pxor(xmm(14), xmm(14));
    e.pcmpgtd(xmm(15), xmm(14));
    e.movapd(d, xmm(15));
}
void loadWide(Encoder& e, WideKind kind, Xmm d, const Mem& m) {
    if (kind == WideKind::Q) {
        e.loadupd(d, m);
    } else if (kind == WideKind::M) {
        e.loadss(xmm(15), m);
        widened(e, kind, d);
    } else {
        e.loadWord16(kScratch2, m);
        e.movqToXmm(xmm(15), kScratch2);
        widened(e, kind, d);
    }
}
void storeWide(Encoder& e, WideKind kind, const Mem& m, Xmm s) {
    if (kind == WideKind::Q) {
        e.storeupd(m, s);
        return;
    }
    if (kind == WideKind::M) e.movapd(xmm(15), s);
    else e.pshufd(xmm(15), s, 0x08);
    e.packssdw(xmm(15), xmm(15));
    e.packsswb(xmm(15), xmm(15));
    e.andpdK(xmm(15), kByteOnes);
    if (kind == WideKind::M) {
        e.storess(m, xmm(15));
    } else {
        e.movqFromXmm(kScratch2, xmm(15));
        e.store16(m, kScratch2);
    }
}
int wideBytes(WideKind kind) { return kind == WideKind::Q ? 16 : kind == WideKind::M ? 4 : 2; }
// A value read: where slot ww_slot holds one of the class in a box, or a Ref to a frame's place holding one (its class and its
// bytes in the same places in both), here; an item of a list, one inside an object or another value, and anything else by the C++.
bool wideField(Encoder& e, const Step& st, const EmitPlace& p, WideKind kind) {
    static_assert(Lay::kPlaceData == Lay::kValueData);
    const int64_t offset = static_cast<uint32_t>(st.slot2);
    if (offset > INT32_MAX - 64) {
        callStep(e, st, p);
        return true;
    }
    const int ref = e.label(), known = e.label(), called = e.label();
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(NE, local(ref));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypeValue);
    e.jump(NE, local(called));
    e.bind(known);
    e.movImm64(kScratch2, st.ki);
    e.aluLoad(Enc::Cmp, kScratch2, at(kScratch, Lay::kPlaceClass));
    e.jump(NE, local(called));
    loadWide(e, kind, F(st, 0), at(kScratch, static_cast<int32_t>(Lay::kValueData + offset)));
    e.jump(next());
    e.bind(ref);
    e.aluMemImm(Enc::Cmp, slotAt(st.slot), Lay::kKindRef);
    e.jump(NE, local(called));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
    e.jump(E, local(known));
    e.bind(called);
    callStep(e, st, p);
    return true;
}
STEP(valpq) { return wideField(e, st, p, WideKind::Q); }
STEP(valpm) { return wideField(e, st, p, WideKind::M); }
STEP(valpn) { return wideField(e, st, p, WideKind::N); }
STEP(boxq) { (void)p; storeWide(e, WideKind::Q, boxField(e, st), F(st, 0)); return true; }
STEP(boxm) { (void)p; storeWide(e, WideKind::M, boxField(e, st), F(st, 0)); return true; }
STEP(boxn) { (void)p; storeWide(e, WideKind::N, boxField(e, st), F(st, 0)); return true; }
// (Of what mkdest or plcmk has just made and checked, as madeField.)
bool wideMade(Encoder& e, const Step& st, const EmitPlace& p, WideKind kind) {
    if (st.ki < 0 || st.ki > INT32_MAX - 64) {
        callStep(e, st, p);
        return true;
    }
    const int here = e.label(), called = e.label();
    e.load(kScratch, slotAt(st.slot, 8));
    e.cmpByteImm(slotAt(st.slot), Lay::kKindObj);
    e.jump(E, local(here));
    e.cmpByteImm(at(kScratch, Lay::kObjType), Lay::kTypePlaces);
    e.jump(NE, local(called));
    e.bind(here);
    storeWide(e, kind, at(kScratch, static_cast<int32_t>(Lay::kValueData + st.ki)), F(st, 0));
    e.jump(next());
    e.bind(called);
    callStep(e, st, p);
    return true;
}
STEP(dstq) { return wideMade(e, st, p, WideKind::Q); }
STEP(dstm) { return wideMade(e, st, p, WideKind::M); }
STEP(dstn) { return wideMade(e, st, p, WideKind::N); }

// Several items of the list looked at once as ww_slot, from ib + ww_ki on: that it is of their kind and the first and the last of
// them within it (unless proven), its items' address in r10.
Mem wideItems(Encoder& e, const Step& st, const EmitPlace& p, bool four, bool change) {
    const Reg index = I(st, 1);
    const int64_t k = st.ki;
    const int many = four ? 4 : 2;
    if (k < -(int64_t{1} << 27) || k > (int64_t{1} << 27)) throw std::runtime_error("native code: an item's constant past its address's reach");
    if (!st.proven) {
        if (four) {
            heldFloat32s(e, st, p, change);
        } else {
            e.load(kScratch, heldWord(p, st, change ? 2 : 1));
        }
        e.aluImm(Enc::Sub, kScratch, many - 1);
        e.jump(LE, exit());
        if (k == 0) {
            e.alu(Enc::Cmp, index, kScratch);
        } else {
            e.lea(kScratch2, at(index, static_cast<int32_t>(k)));
            e.alu(Enc::Cmp, kScratch2, kScratch);
        }
        e.jump(AE, exit());
    }
    e.load(kScratch, heldWord(p, st, 0));
    const int width = four ? 4 : 8;
    return at(kScratch, index, static_cast<uint8_t>(width), static_cast<int32_t>(k * width));
}
STEP(hidxv4) { const Mem m = wideItems(e, st, p, true, false); e.loadupd(F(st, 0), m); return true; }
STEP(hidxv2) { const Mem m = wideItems(e, st, p, false, false); e.loadupd(F(st, 0), m); return true; }
STEP(hsetv4) { const Mem m = wideItems(e, st, p, true, true); e.storeupd(m, F(st, 0)); return true; }
STEP(hsetv2) { const Mem m = wideItems(e, st, p, false, true); e.storeupd(m, F(st, 0)); return true; }
