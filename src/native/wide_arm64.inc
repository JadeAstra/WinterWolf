// The steps of Float4, Mask4, Float2 and Mask2 as the ARM64 encoder writes them (0.9.50408): included by
// steps_arm64.cpp. What each does is said by its C++, wide_steps.inc. (NEON; v28, v30 and v31 a step's own.)

constexpr VReg kF3 = v(28);

// d = a op b, one instruction with three registers.
#define WIDE_VOP(name, four, two)                                                                                       \
    STEP(v4##name) { (void)p; e.vop(Enc::four, F(st, 0), F(st, 1), F(st, 2)); return true; }                            \
    STEP(v2##name) { (void)p; e.vop(Enc::two, F(st, 0), F(st, 1), F(st, 2)); return true; }
WIDE_VOP(add, Fadd4, Fadd2)
WIDE_VOP(sub, Fsub4, Fsub2)
WIDE_VOP(mul, Fmul4, Fmul2)
WIDE_VOP(div, Fdiv4, Fdiv2)
WIDE_VOP(eq, Fcmeq4, Fcmeq2)
#undef WIDE_VOP
// a < b as b > a.
#define WIDE_TURNED(name, four, two)                                                                                    \
    STEP(v4##name) { (void)p; e.vop(Enc::four, F(st, 0), F(st, 2), F(st, 1)); return true; }                            \
    STEP(v2##name) { (void)p; e.vop(Enc::two, F(st, 0), F(st, 2), F(st, 1)); return true; }
WIDE_TURNED(lt, Fcmgt4, Fcmgt2)
WIDE_TURNED(le, Fcmge4, Fcmge2)
#undef WIDE_TURNED
// The smaller of each two, b's where neither is (NEON's own fmin gives what is not a number, and -0 of 0 and -0): asked, then picked.
bool wideChosen(Encoder& e, const Step& st, Enc::Vop ask, VReg x, VReg y) {
    e.vop(ask, kF1, x, y);
    e.vop(Enc::Bsl, kF1, F(st, 1), F(st, 2));
    e.movV(F(st, 0), kF1);
    return true;
}
STEP(v4min) { (void)p; return wideChosen(e, st, Enc::Fcmgt4, F(st, 2), F(st, 1)); }
STEP(v2min) { (void)p; return wideChosen(e, st, Enc::Fcmgt2, F(st, 2), F(st, 1)); }
STEP(v4max) { (void)p; return wideChosen(e, st, Enc::Fcmgt4, F(st, 1), F(st, 2)); }
STEP(v2max) { (void)p; return wideChosen(e, st, Enc::Fcmgt2, F(st, 1), F(st, 2)); }
STEP(vand) { (void)p; e.vop(Enc::Vand, F(st, 0), F(st, 1), F(st, 2)); return true; }
STEP(vandn) { (void)p; e.vop(Enc::Vbic, F(st, 0), F(st, 2), F(st, 1)); return true; }  // (~a & b)
STEP(vor) { (void)p; e.vop(Enc::Vorr, F(st, 0), F(st, 1), F(st, 2)); return true; }
STEP(v4low) { (void)p; e.vop(Enc::Zip1s, F(st, 0), F(st, 1), F(st, 2)); return true; }
STEP(v4high) { (void)p; e.vop(Enc::Zip2s, F(st, 0), F(st, 1), F(st, 2)); return true; }
STEP(vfirsts) { (void)p; e.vop(Enc::Zip1d, F(st, 0), F(st, 1), F(st, 2)); return true; }
STEP(vlasts) { (void)p; e.vop(Enc::Zip2d, F(st, 0), F(st, 1), F(st, 2)); return true; }

STEP(v4neg) { (void)p; e.vunary(Enc::Fneg4, F(st, 0), F(st, 1)); return true; }
STEP(v2neg) { (void)p; e.vunary(Enc::Fneg2, F(st, 0), F(st, 1)); return true; }
STEP(v4abs) { (void)p; e.vunary(Enc::Fabs4, F(st, 0), F(st, 1)); return true; }
STEP(v2abs) { (void)p; e.vunary(Enc::Fabs2, F(st, 0), F(st, 1)); return true; }
STEP(v4sqrt) { (void)p; e.vunary(Enc::Fsqrt4, F(st, 0), F(st, 1)); return true; }
STEP(v2sqrt) { (void)p; e.vunary(Enc::Fsqrt2, F(st, 0), F(st, 1)); return true; }
STEP(vnot) { (void)p; e.vunary(Enc::Vmvn, F(st, 0), F(st, 1)); return true; }

STEP(v4all) {
    (void)p;
    e.fcvtSD(kF1, F(st, 1));
    e.dupS(F(st, 0), kF1, 0);
    return true;
}
STEP(v2all) { (void)p; e.dupD(F(st, 0), F(st, 1), 0); return true; }
STEP(v4of) {
    (void)p;
    e.fcvtSD(kF1, F(st, 1));  // (a scalar's write leaves the rest of its register 0)
    e.fcvtSD(kF2, F(st, 2));
    e.vop(Enc::Zip1s, F(st, 0), kF1, kF2);
    return true;
}
// Float register 0 = `from`'s low float, the rest 0.
bool aloneF(Encoder& e, const Step& st, VReg from) {
    e.fmov(F(st, 0), from);
    return true;
}
STEP(v4lane) {
    (void)p;
    e.dupS(kF1, F(st, 1), static_cast<int>(st.ki & 3));
    e.fcvtDS(F(st, 0), kF1);
    return true;
}
STEP(v2lane) {
    (void)p;
    e.dupD(kF1, F(st, 1), static_cast<int>(st.ki & 1));
    return aloneF(e, st, kF1);
}
STEP(v4sum) {
    (void)p;
    const VReg a = F(st, 1);
    e.dupS(kF1, a, 0);
    e.fcvtDS(kF1, kF1);
    e.dupS(kF2, a, 1);
    e.dupS(kF3, a, 2);
    e.dupS(v(29), a, 3);
    for (const VReg one : {kF2, kF3, v(29)}) {
        e.fcvtDS(one, one);
        e.fop(Enc::Fadd, kF1, kF1, one);
    }
    return aloneF(e, st, kF1);
}
STEP(v2sum) {
    (void)p;
    e.dupD(kF1, F(st, 1), 1);
    e.fop(Enc::Fadd, F(st, 0), F(st, 1), kF1);
    return true;
}
// (Each answer, all ones or 0, cut to its own bit, and the bits added up.)
constexpr uint8_t kBitOfEach4[16] = {1, 0, 0, 0, 2, 0, 0, 0, 4, 0, 0, 0, 8, 0, 0, 0};
constexpr uint8_t kBitOfEach2[16] = {1, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0};
STEP(m4bits) {
    (void)p;
    e.loadQK(kF1, kBitOfEach4);
    e.vop(Enc::Vand, kF1, kF1, F(st, 1));
    e.vunary(Enc::Addv4, kF1, kF1);
    e.fmovToX(I(st, 0), kF1);
    return true;
}
STEP(m2bits) {
    (void)p;
    e.loadQK(kF1, kBitOfEach2);
    e.vop(Enc::Vand, kF1, kF1, F(st, 1));
    e.vunary(Enc::Addp2, kF1, kF1);
    e.fmovToX(I(st, 0), kF1);
    return true;
}

// What a value keeps in memory: sixteen bytes as they are, or a mask's answers, a byte each.
enum class WideKind { Q, M, N };
int wideBytes(WideKind kind) { return kind == WideKind::Q ? 16 : kind == WideKind::M ? 4 : 2; }
void loadWide(Encoder& e, WideKind kind, VReg d, const Mem& m) {
    if (kind == WideKind::Q) return e.loadQ(d, m);
    if (kind == WideKind::M) {
        e.loadS(kF1, m);
    } else {
        e.loadHalf(kScratch2, m);
        e.fmovFromX(kF1, kScratch2);
    }
    e.vunary(Enc::Uxtl8, kF1, kF1);
    e.vunary(Enc::Uxtl4, kF1, kF1);
    if (kind == WideKind::N) e.vunary(Enc::Uxtl2, kF1, kF1);
    e.vop(kind == WideKind::N ? Enc::Cmtst2 : Enc::Cmtst4, d, kF1, kF1);
}
void storeWide(Encoder& e, WideKind kind, const Mem& m, VReg s) {
    if (kind == WideKind::Q) return e.storeQ(m, s);
    if (kind == WideKind::N) {
        e.vunary(Enc::Xtn2, kF1, s);
        e.vunary(Enc::Xtn4, kF1, kF1);
    } else {
        e.vunary(Enc::Xtn4, kF1, s);
    }
    e.vunary(Enc::Xtn8, kF1, kF1);
    e.vunary(Enc::TopBits, kF1, kF1);  // (each byte its top bit: 1 or 0)
    if (kind == WideKind::M) {
        e.storeS(m, kF1);
    } else {
        e.fmovToX(kScratch2, kF1);
        e.store16(m, kScratch2);
    }
}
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
    e.load(kScratch, slotAt(e, st.slot, 0, 8));
    e.uxtb(kScratch2, kScratch);
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindObj);
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.jump(NE, local(ref));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypeValue);
    e.jump(NE, local(called));
    e.bind(known);
    e.movImm(kScratch2, st.ki);
    e.load(kAddr, at(kScratch, Lay::kPlaceClass));
    e.cmp(kAddr, kScratch2);
    e.jump(NE, local(called));
    loadWide(e, kind, F(st, 0), placeAt(e, kScratch, Lay::kValueData + offset, wideBytes(kind)));
    e.jump(next());
    e.bind(ref);
    e.load(kScratch2, slotAt(e, st.slot, 0, 8));  // (a Ref of depth 0 to a place: nothing beside its kind, as x64 asks)
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindRef);
    e.jump(NE, local(called));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypePlaces);
    e.jump(EQ, local(known));
    e.bind(called);
    callStep(e, st, p);
    return true;
}
STEP(valpq) { return wideField(e, st, p, WideKind::Q); }
STEP(valpm) { return wideField(e, st, p, WideKind::M); }
STEP(valpn) { return wideField(e, st, p, WideKind::N); }
STEP(boxq) { (void)p; storeWide(e, WideKind::Q, boxField(e, st, 16), F(st, 0)); return true; }
STEP(boxm) { (void)p; storeWide(e, WideKind::M, boxField(e, st, 4), F(st, 0)); return true; }
STEP(boxn) { (void)p; storeWide(e, WideKind::N, boxField(e, st, 2), F(st, 0)); return true; }
// (Of what mkdest or plcmk has just made and checked.)
bool wideMade(Encoder& e, const Step& st, const EmitPlace& p, WideKind kind) {
    if (st.ki < 0 || st.ki > INT32_MAX - 64) {
        callStep(e, st, p);
        return true;
    }
    const int here = e.label(), called = e.label();
    kindOf(e, kScratch2, st.slot);
    e.load(kScratch, slotAt(e, st.slot, 8, 8));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kKindObj);
    e.jump(EQ, local(here));
    e.loadByte(kScratch2, at(kScratch, Lay::kObjType));
    e.addImm(Enc::Subs, zr, kScratch2, Lay::kTypePlaces);
    e.jump(NE, local(called));
    e.bind(here);
    storeWide(e, kind, placeAt(e, kScratch, Lay::kValueData + st.ki, wideBytes(kind)), F(st, 0));
    e.jump(next());
    e.bind(called);
    callStep(e, st, p);
    return true;
}
STEP(dstq) { return wideMade(e, st, p, WideKind::Q); }
STEP(dstm) { return wideMade(e, st, p, WideKind::M); }
STEP(dstn) { return wideMade(e, st, p, WideKind::N); }

// Several items of the list looked at once as ww_slot, from ib + ww_ki on: that it is of their kind and the first and the last of
// them within it (unless proven); then where they are, its items' address in x16.
Mem wideItems(Encoder& e, const Step& st, const EmitPlace& p, bool four, bool change) {
    if (st.ki < -(int64_t{1} << 27) || st.ki > (int64_t{1} << 27)) throw std::runtime_error("native code: an item's constant past its address's reach");
    if (four && !st.proven) {
        checkSingles(e, st, p, I(st, 1), change ? 3 : 2);
    } else if (!st.proven) {
        e.load(kScratch, heldWord(e, p, st, change ? 2 : 1));
        e.addImm(Enc::Subs, kScratch, kScratch, 1);
        e.jump(LE, exit());
        Reg index = I(st, 1);
        if (st.ki != 0) addK(e, index = kScratch2, I(st, 1), st.ki);
        e.cmp(index, kScratch);
        e.jump(HS, exit());
    }
    Reg index = I(st, 1);
    if (st.ki != 0) addK(e, index = kScratch2, I(st, 1), st.ki);
    e.shiftImm(Enc::Lsl, kScratch2, index, four ? 2 : 3);
    e.load(kScratch, heldWord(e, p, st, 0));
    return at(kScratch, kScratch2, 0);
}
STEP(hidxv4) { const Mem m = wideItems(e, st, p, true, false); e.loadQ(F(st, 0), m); return true; }
STEP(hidxv2) { const Mem m = wideItems(e, st, p, false, false); e.loadQ(F(st, 0), m); return true; }
STEP(hsetv4) { const Mem m = wideItems(e, st, p, true, true); e.storeQ(m, F(st, 0)); return true; }
STEP(hsetv2) { const Mem m = wideItems(e, st, p, false, true); e.storeQ(m, F(st, 0)); return true; }

// Four of a List<float32>'s items, or two of a List<float>'s, the list in slot ww_slot (0.10.00002), as wide_x64.inc's.
Mem wideOf(Encoder& e, const Step& st, const EmitPlace& p, bool four, bool change, int slow) {
    if (st.ki < -(int64_t{1} << 27) || st.ki > (int64_t{1} << 27)) throw std::runtime_error("native code: an item's constant past its address's reach");
    objectOf(e, st, Lay::kTypeList, local(slow));
    notLent(e, p, local(slow));
    mayChange(e, p, local(slow), change);
    e.load(kScratch, at(kScratch, Lay::kListPack));
    e.cbz(kScratch, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackStore));
    e.addImm(Enc::Subs, zr, kScratch2, four ? Lay::kStoreNarrow : Lay::kStoreFloats);
    e.jump(NE, local(slow));
    e.loadByte(kScratch2, at(kScratch, Lay::kPackNullable));
    e.cbnz(kScratch2, local(slow));
    if (four) {
        e.loadByte(kScratch2, at(kScratch, Lay::kPackNarrow));
        e.addImm(Enc::Subs, zr, kScratch2, Lay::kNarrowFloat32);
        e.jump(NE, local(slow));
    }
    e.load(kScratch2, at(kScratch, Lay::kPackCount));
    e.addImm(Enc::Subs, kScratch2, kScratch2, four ? 3 : 1);
    e.jump(LE, local(slow));
    Reg index = I(st, 1);
    if (st.ki != 0) addK(e, index = kAddr, I(st, 1), st.ki);
    e.cmp(index, kScratch2);
    e.jump(HS, local(slow));
    e.shiftImm(Enc::Lsl, kScratch2, index, four ? 2 : 3);
    e.load(kScratch, at(kScratch, Lay::kPackBlock));
    return at(kScratch, kScratch2, 0);
}
bool wideRead(Encoder& e, const Step& st, const EmitPlace& p, bool four) {
    const int slow = e.label();
    const Mem m = wideOf(e, st, p, four, false, slow);
    e.loadQ(F(st, 0), m);
    slowPart(e, slow, st, p);
    return true;
}
bool wideSet(Encoder& e, const Step& st, const EmitPlace& p, bool four) {
    const int slow = e.label();
    const Mem m = wideOf(e, st, p, four, true, slow);
    e.storeQ(m, F(st, 0));
    slowPart(e, slow, st, p);
    return true;
}
STEP(idxv4) { return wideRead(e, st, p, true); }
STEP(idxv2) { return wideRead(e, st, p, false); }
STEP(setv4) { return wideSet(e, st, p, true); }
STEP(setv2) { return wideSet(e, st, p, false); }
