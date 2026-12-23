// The steps of Float4, Mask4, Float2 and Mask2 (0.9.50408, src/std/numbers4.ww): included by steps.cpp.
// Each such value is kept in one float register, all sixteen bytes of it: a Float4 four 32-bit floats, a
// Float2 two floats, a mask an answer for each, all ones or 0, as wide as what it answers for (a Mask4's
// four of 32 bits, a Mask2's two of 64; in memory a byte each, 1 or 0). What a step's answer does not fill
// is 0. The encoders' are wide_x64.inc and, for ARM64, wide_arm64.inc.

struct Of4 { float v[4]; };
struct Of2 { double v[2]; };
struct Bits4 { uint32_t v[4]; };
struct Bits2 { uint64_t v[2]; };
template <class T>
INLINE T wholeIn(Frame base, int level) {
    static_assert(sizeof(T) == 16);
    T t;
    std::memcpy(&t, base.r->f[base.g->reg[level]], 16);
    return t;
}
template <class T>
INLINE void wholeOut(Frame base, const T& t) {
    static_assert(sizeof(T) == 16);
    std::memcpy(base.r->f[base.g->reg[0]], &t, 16);
}
// (The masks' answers as wide as what they answer for.)
template <class T> struct AnswersOf;
template <> struct AnswersOf<Of4> { using Type = Bits4; };
template <> struct AnswersOf<Of2> { using Type = Bits2; };

// d = a op b, each by itself.
#define WIDE_TWO(name, T, answer)                                               \
    STENCIL(name##_RWA_RFB_RFC) {                                               \
        const T a = wholeIn<T>(base, 1), b = wholeIn<T>(base, 2);               \
        T d;                                                                    \
        for (size_t k = 0; k < std::size(d.v); k++) {                           \
            const auto x = a.v[k], y = b.v[k];                                  \
            d.v[k] = (answer);                                                  \
        }                                                                       \
        wholeOut(base, d);                                                      \
        NEXT;                                                                   \
    }
#define WIDE_BOTH(name, answer) WIDE_TWO(v4##name, Of4, answer) WIDE_TWO(v2##name, Of2, answer)
WIDE_BOTH(add, x + y)
WIDE_BOTH(sub, x - y)
WIDE_BOTH(mul, x * y)
WIDE_BOTH(div, x / y)
WIDE_BOTH(min, x < y ? x : y)  // (b where either is not a number, or both are 0)
WIDE_BOTH(max, x > y ? x : y)
WIDE_TWO(vand, Bits2, x & y)
WIDE_TWO(vandn, Bits2, ~x & y)
WIDE_TWO(vor, Bits2, x | y)
#define WIDE_ONE(name, T, answer)                                               \
    STENCIL(name##_RWA_RFB) {                                                   \
        const T a = wholeIn<T>(base, 1);                                        \
        T d;                                                                    \
        for (size_t k = 0; k < std::size(d.v); k++) {                           \
            const auto x = a.v[k];                                              \
            d.v[k] = (answer);                                                  \
        }                                                                       \
        wholeOut(base, d);                                                      \
        NEXT;                                                                   \
    }
WIDE_ONE(v4neg, Bits4, x ^ 0x80000000u)
WIDE_ONE(v2neg, Bits2, x ^ 0x8000000000000000ull)
WIDE_ONE(v4abs, Bits4, x & 0x7FFFFFFFu)
WIDE_ONE(v2abs, Bits2, x & 0x7FFFFFFFFFFFFFFFull)
WIDE_ONE(v4sqrt, Of4, std::sqrt(x))
WIDE_ONE(v2sqrt, Of2, std::sqrt(x))
WIDE_ONE(vnot, Bits2, ~x)
// d = whether a op b, each by itself.
#define WIDE_ASK(name, T, answer)                                               \
    STENCIL(name##_RWA_RFB_RFC) {                                               \
        const T a = wholeIn<T>(base, 1), b = wholeIn<T>(base, 2);               \
        AnswersOf<T>::Type d;                                                   \
        for (size_t k = 0; k < std::size(d.v); k++) {                           \
            const auto x = a.v[k], y = b.v[k];                                  \
            d.v[k] = static_cast<std::remove_reference_t<decltype(d.v[0])>>((answer) ? -1 : 0); \
        }                                                                       \
        wholeOut(base, d);                                                      \
        NEXT;                                                                   \
    }
#define WIDE_ASKS(name, answer) WIDE_ASK(v4##name, Of4, answer) WIDE_ASK(v2##name, Of2, answer)
WIDE_ASKS(lt, x < y)
WIDE_ASKS(le, x <= y)
WIDE_ASKS(eq, x == y)

// Numbers put in new places: low is a.x, b.x, a.y, b.y; high a.z, b.z, a.w, b.w; firsts the first halves
// of a and b, lasts the last ones (of a Float4 two numbers each, of a Float2 one).
STENCIL(v4low_RWA_RFB_RFC) {
    const Bits4 a = wholeIn<Bits4>(base, 1), b = wholeIn<Bits4>(base, 2);
    wholeOut(base, Bits4{{a.v[0], b.v[0], a.v[1], b.v[1]}});
    NEXT;
}
STENCIL(v4high_RWA_RFB_RFC) {
    const Bits4 a = wholeIn<Bits4>(base, 1), b = wholeIn<Bits4>(base, 2);
    wholeOut(base, Bits4{{a.v[2], b.v[2], a.v[3], b.v[3]}});
    NEXT;
}
STENCIL(vfirsts_RWA_RFB_RFC) {
    const Bits2 a = wholeIn<Bits2>(base, 1), b = wholeIn<Bits2>(base, 2);
    wholeOut(base, Bits2{{a.v[0], b.v[0]}});
    NEXT;
}
STENCIL(vlasts_RWA_RFB_RFC) {
    const Bits2 a = wholeIn<Bits2>(base, 1), b = wholeIn<Bits2>(base, 2);
    wholeOut(base, Bits2{{a.v[1], b.v[1]}});
    NEXT;
}
// Made of floats: the same one for each, and two of a Float4's numbers (the other two 0; vfirsts puts two such
// together). (A Float2 of two floats is vfirsts of them.)
STENCIL(v4all_RWA_RFB) {
    const float x = static_cast<float>(fRFB);
    wholeOut(base, Of4{{x, x, x, x}});
    NEXT;
}
STENCIL(v2all_RWA_RFB) {
    const double x = fRFB;
    wholeOut(base, Of2{{x, x}});
    NEXT;
}
STENCIL(v4of_RWA_RFB_RFC) {
    const float x = static_cast<float>(fRFB), y = static_cast<float>(fRFC);
    wholeOut(base, Of4{{x, y, 0.0f, 0.0f}});
    NEXT;
}
// One of them (ww_ki) as a float, and all added up, one after another.
STENCIL(v4lane_RWA_RFB) {
    wholeOut(base, Of2{{static_cast<double>(wholeIn<Of4>(base, 1).v[ww_ki & 3]), 0.0}});
    NEXT;
}
STENCIL(v2lane_RWA_RFB) {
    wholeOut(base, Of2{{wholeIn<Of2>(base, 1).v[ww_ki & 1], 0.0}});
    NEXT;
}
STENCIL(v4sum_RWA_RFB) {
    const Of4 a = wholeIn<Of4>(base, 1);
    double sum = a.v[0];
    for (int k = 1; k < 4; k++) sum += static_cast<double>(a.v[k]);
    wholeOut(base, Of2{{sum, 0.0}});
    NEXT;
}
STENCIL(v2sum_RWA_RFB) {
    const Of2 a = wholeIn<Of2>(base, 1);
    wholeOut(base, Of2{{a.v[0] + a.v[1], 0.0}});
    NEXT;
}
// A mask's answers as bits of a whole number, the first the lowest.
STENCIL(m4bits_RIA_RFB) {
    const Bits4 a = wholeIn<Bits4>(base, 1);
    iRIA = 0;
    for (int k = 0; k < 4; k++) iRIA |= static_cast<int64_t>(a.v[k] >> 31) << k;
    NEXT;
}
STENCIL(m2bits_RIA_RFB) {
    const Bits2 a = wholeIn<Bits2>(base, 1);
    iRIA = static_cast<int64_t>(a.v[0] >> 63 | a.v[1] >> 63 << 1);
    NEXT;
}

// Read of a value's bytes and written to them (as valps, boxs, dsts and itmss a float32 field): q a Float4's
// or a Float2's sixteen, m a Mask4's four, n a Mask2's two.
INLINE Bits4 four4(const uint8_t* at) {
    Bits4 m;
    for (int k = 0; k < 4; k++) m.v[k] = at[k] != 0 ? 0xFFFFFFFFu : 0;
    return m;
}
INLINE Bits2 two2(const uint8_t* at) {
    Bits2 m;
    for (int k = 0; k < 2; k++) m.v[k] = at[k] != 0 ? ~uint64_t{0} : 0;
    return m;
}
INLINE void putQ(uint8_t* at, Frame base) {
    const Bits2 a = wholeIn<Bits2>(base, 0);
    std::memcpy(at, &a, 16);
}
INLINE void putM(uint8_t* at, Frame base) {
    const Bits4 a = wholeIn<Bits4>(base, 0);
    for (int k = 0; k < 4; k++) at[k] = static_cast<uint8_t>(a.v[k] >> 31);
}
INLINE void putN(uint8_t* at, Frame base) {
    const Bits2 a = wholeIn<Bits2>(base, 0);
    for (int k = 0; k < 2; k++) at[k] = static_cast<uint8_t>(a.v[k] >> 63);
}
STENCIL(valpq_RWA) {
    const uint8_t* const at = valueField((*slotAt(base)), base);
    if (at == nullptr) EXIT;
    Bits2 a;
    std::memcpy(&a, at, 16);
    wholeOut(base, a);
    NEXT;
}
STENCIL(valpm_RWA) {
    const uint8_t* const at = valueField((*slotAt(base)), base);
    if (at == nullptr) EXIT;
    wholeOut(base, four4(at));
    NEXT;
}
STENCIL(valpn_RWA) {
    const uint8_t* const at = valueField((*slotAt(base)), base);
    if (at == nullptr) EXIT;
    wholeOut(base, two2(at));
    NEXT;
}
#define WIDE_PUT(k, put)                                                        \
    STENCIL(box##k##_RFA) {                                                     \
        put(const_cast<uint8_t*>((*slotAt(base)).p) + kValueData + ww_ki, base); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(dst##k##_RFA) {                                                     \
        put(madeBytes(*slotAt(base)) + ww_ki, base);                            \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(itms##k##_RFA_RIB) {                                                \
        uint8_t* const at = itemFieldToSet((*slotAt(base)), iRIB, base);        \
        if (at == nullptr) EXIT;                                                \
        put(at, base);                                                          \
        NEXT;                                                                   \
    }
WIDE_PUT(q, putQ)
WIDE_PUT(m, putM)
WIDE_PUT(n, putN)

// Four of a List<float32>'s items, or two of a List<float>'s, from item ib + ww_ki on, all in the list: from its
// slot, or through what was looked at.
STENCIL(idxv4_RWA_RIB) {
    const uint8_t* const list = objectIn((*slotAt(base)), kTypeList);
    if (list == nullptr || !mayRead(list, base)) EXIT;
    const uint8_t* const pack = float32sPack(list);
    if (pack == nullptr) EXIT;
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki), count = word<uint64_t>(pack + kPackCount);
    if (count < 4 || at > count - 4) EXIT;
    Bits2 a;
    std::memcpy(&a, word<const uint8_t*>(pack + kPackBlock) + at * 4, 16);
    wholeOut(base, a);
    NEXT;
}
STENCIL(idxv2_RWA_RIB) {
    const uint8_t* const list = objectIn((*slotAt(base)), kTypeList);
    if (list == nullptr || !mayRead(list, base)) EXIT;
    const uint8_t* const pack = packOf(list, kStoreFloats);
    if (pack == nullptr) EXIT;
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki), count = word<uint64_t>(pack + kPackCount);
    if (count < 2 || at > count - 2) EXIT;
    Bits2 a;
    std::memcpy(&a, word<const uint8_t*>(pack + kPackBlock) + at * 8, 16);
    wholeOut(base, a);
    NEXT;
}
STENCIL(setv4_RFA_RIB) {
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki);
    if (at >= uint64_t{1} << 60) EXIT;
    uint8_t* const block = float32sToChange((*slotAt(base)), at + 3, base);
    if (block == nullptr) EXIT;
    putQ(block + at * 4, base);
    NEXT;
}
STENCIL(setv2_RFA_RIB) {
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki);
    if (at >= uint64_t{1} << 60) EXIT;
    if (const Slot& s = (*slotAt(base)); s.kind != kKindObj || s.p[kObjType] != kTypeList || packOf(s.p, kStoreFloats) == nullptr) EXIT;  // (one that may hold null: the VM's)
    uint8_t* const last = listToChange((*slotAt(base)), static_cast<int64_t>(at + 1), kStoreFloats, base);
    if (last == nullptr) EXIT;
    putQ(last - 8, base);
    NEXT;
}
// (How many may be read, or changed: a List<float32>'s in its word 3, a List<float>'s in words 1 and 2.)
STENCIL(hidxv4_RWA_RIB) {
    const uint64_t* const h = heldList(base);
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki);
    if ((h[3] & 0x7F) != kHeldNarrow + kNarrowFloat32 || (h[3] >> 8) < 4 || at > (h[3] >> 8) - 4) EXIT;
    Bits2 a;
    std::memcpy(&a, reinterpret_cast<const uint8_t*>(h[0]) + at * 4, 16);
    wholeOut(base, a);
    NEXT;
}
STENCIL(hsetv4_RFA_RIB) {
    const uint64_t* const h = heldList(base);
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki);
    if ((h[3] & 0xFF) != ((kHeldNarrow + kNarrowFloat32) | 0x80) || (h[3] >> 8) < 4 || at > (h[3] >> 8) - 4) EXIT;
    putQ(reinterpret_cast<uint8_t*>(h[0]) + at * 4, base);
    NEXT;
}
STENCIL(hidxv2_RWA_RIB) {
    const uint64_t* const h = heldList(base);
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki);
    if (h[1] < 2 || at > h[1] - 2) EXIT;
    Bits2 a;
    std::memcpy(&a, reinterpret_cast<const uint8_t*>(h[0]) + at * 8, 16);
    wholeOut(base, a);
    NEXT;
}
STENCIL(hsetv2_RFA_RIB) {
    const uint64_t* const h = heldList(base);
    const uint64_t at = static_cast<uint64_t>(iRIB) + static_cast<uint64_t>(ww_ki);
    if (h[2] < 2 || at > h[2] - 2) EXIT;
    putQ(reinterpret_cast<uint8_t*>(h[0]) + at * 8, base);
    NEXT;
}
