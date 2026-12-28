// Every step of native code in C++ (emitter plan part 3, plans/emitter-plan.html): ordinary
// functions any compiler builds, which a region calls where a step is large (a map's key, a field
// read with all its checks, a list looked at once, a loop template) and which are what an emitted
// step is checked against (ww --native-check). Made from the stencils these steps were once
// (M9.5's src/native/stencils.cpp), their bodies kept: each reads and writes the region's
// registers where the emitted code before the call laid them (RegionContext::regs) and gives back
// where the region goes on: 0 the next step, 1 the step's jump, 2 its way out.
//
// A step's name says what it does and to which registers: addf_4_4_5 is f4 = f4 + f5. Its function
// is its family's, the registers named by level (A, B, C: the order the macros below nest in), each
// a whole number register or a float register (native.h's counts; since part 4 each float a whole
// XMM register of its own: the halves and the low halves written whole, f16 to f23, are gone).
// The jumps are named as the VM's typed jumps work, jumping where the comparison does NOT hold
// (jnlt: not less; with a NaN every float comparison fails, so they jump), and the comparisons
// put their answer in i9. A step that reads an object (a list's item, say) does what the VM
// does at once where it can, and leaves for the VM, which does the rest as it always does,
// where it cannot: what it reads of an object is in layout.h.

#include <algorithm>
#include <bit>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "native.h"
#include "layout.h"

#if WW_NATIVE
#if WW_ARM64
#include "sse_portable.h"  // (the loop templates' SSE2, lane by lane: emitter plan part 5)
#else
#include <emmintrin.h>
#endif
#if defined(_MSC_VER)
#include <intrin.h>
#endif

#if defined(_MSC_VER) && !defined(__clang__)
#define WW_ALWAYS_INLINE __forceinline
#else
#define WW_ALWAYS_INLINE __attribute__((always_inline))
#endif
#define INLINE static inline

namespace ww::native {
namespace {
using namespace layout;
struct Slot {  // a frame's slot, as the VM keeps it: a kind and an 8-byte payload
    uint8_t kind;
    uint8_t pad[7];
    union {
        int64_t i;
        double d;
        const uint8_t* p;
    };
};
static_assert(sizeof(Slot) == kValueSize, "a slot is a value");
struct Shared {  // native.h's RegionShared
    const double* units;
    void* (*makeBox)(void* vm, const void* cls) noexcept;
    const uint64_t* keys;
    bool (*makeRoom)(void* vm, const void* list) noexcept;
    int (*findKey)(const void* table, const void* key, void* out) noexcept;
    int (*setKey)(void* vm, const void* table, const void* key, const void* value) noexcept;
    void* (*makeObject)(void* vm, const void* plan) noexcept;
    bool (*fitsField)(void* vm, const void* field, const void* value) noexcept;
    bool (*addToList)(void* vm, void* list, const void* value) noexcept;
    void* pool;  // (part 11: objects made in the code, steps_x64.cpp's mkobjq)
    void* objects;
    uint64_t* made;
    const uint64_t* collectAt;
    const int32_t* pendingEnums;
    int (*textOrder)(const void* a, const void* b, int64_t op) noexcept;
    int64_t (*textHash)(const void* s) noexcept;
    uint64_t (*fieldSeen)(void* vm, const void* object, const void* name, void* cache) noexcept;
    bool (*fitsType)(void* vm, const void* value, int64_t type, const void* cls) noexcept;
    bool (*tryBegin)(void* vm, const void* base, int64_t top, int64_t target) noexcept;
    bool (*tryEnd)(void* vm, const void* base) noexcept;
    uint64_t* tableMissed;
    uint64_t bandFrom, bandTo;
    const void* (*destination)(void* vm, const void* base) noexcept;
    bool (*setPlace)(void* vm, const void* value, void* slot, void* place) noexcept;
    bool (*refClassIs)(const void* value, const void* cls) noexcept;
    void (*fieldDestination)(const void* obj, const void* name, void* out) noexcept;
    void (*placesNext)(void* vm, void* ctx) noexcept;
    bool (*callNative)(void* vm, const void* call, void* base) noexcept;
    bool (*writeField)(void* vm, const void* made, const void* field, const void* cls, const void* value) noexcept;
    bool (*setInline)(void* vm, const void* obj, const void* cache, const void* given) noexcept;
    int (*iterNext)(void* vm, const void* slot, void* out, int64_t ref) noexcept;
    bool (*readInline)(void* vm, const void* obj, const void* cache, void* out) noexcept;
    bool (*readPath)(void* vm, const void* obj, const void* cache, void* out) noexcept;
    void (*writeInline)(void* vm, const void* obj, const void* field, const void* value) noexcept;
    bool (*iterInit)(void* vm, void* slot) noexcept;
    bool (*makeList)(void* vm, void* slot, const void* type) noexcept;
    bool (*makeListOf)(void* vm, void* slot, const void* type, const void* items, int64_t count) noexcept;
    bool (*listPlus)(void* vm, const void* a, const void* b, void* out) noexcept;
    bool (*ownRef)(void* vm, void* slot) noexcept;
    bool (*makeBlank)(void* vm, const void* cls, void* slot) noexcept;
    bool (*listSum)(void* vm, const void* list, const void* name, int64_t want, void* out) noexcept;
    bool (*copyList)(void* vm, const void* list, const void* name, const void* type, void* out) noexcept;
    uint64_t (*fieldSet)(void* vm, const void* object, const void* name, void* cache) noexcept;
    const uint8_t* (*valueInside)(void* vm, const void* value, const void* cls) noexcept;
    int (*sameNow)(void* vm, const void* a, const void* b) noexcept;
    const void* const* pendingTypeArgs;  // (0.10.00049: read by the emitted mkobj alone)
};
struct Ctx {  // native.h's RegionContext, its words typed as the steps read them
    const volatile uint8_t* attention;
    uint64_t core;
    const void* band;
    uint64_t lists[80];
    uint64_t t[256];
    const uint8_t* globals;
    uint64_t held[32];
    uint64_t heldAt[16];
    uint64_t homes[64][2];
    const uint8_t* const* upvalues;
    void* vm;
    uint8_t* places;
    int64_t callsLeft;
    const void* stackEnd;
    NativeLeft* left;
    uint64_t* leftCount;
    const Shared* shared;
    StepRegisters regs;
    uint64_t kept[32];
    uint64_t tries;
    uint64_t tryAt[4];
    const void* dest;
    uint8_t* placesNext;
    const uint8_t* placesEnd;
    const void* linked;
    uint64_t ownList;
};
static_assert(sizeof(Ctx) == sizeof(RegionContext) && offsetof(Ctx, t) == offsetof(RegionContext, t) &&
                  offsetof(Ctx, globals) == offsetof(RegionContext, globals) && offsetof(Ctx, upvalues) == offsetof(RegionContext, upvalues) &&
                  offsetof(Ctx, leftCount) == offsetof(RegionContext, leftCount) && offsetof(Shared, fitsField) == offsetof(RegionShared, fitsField) && offsetof(Shared, units) == offsetof(RegionShared, units) && offsetof(Ctx, regs) == offsetof(RegionContext, regs) && offsetof(Ctx, kept) == offsetof(RegionContext, kept) &&
                  offsetof(Ctx, shared) == offsetof(RegionContext, shared) && sizeof(Shared) == sizeof(RegionShared) &&
                  offsetof(Shared, textHash) == offsetof(RegionShared, textHash) && offsetof(Shared, fieldSeen) == offsetof(RegionShared, fieldSeen) &&
                      offsetof(Shared, fitsType) == offsetof(RegionShared, fitsType) && offsetof(Shared, tryEnd) == offsetof(RegionShared, tryEnd) &&
                      offsetof(Ctx, tries) == offsetof(RegionContext, tries) && kRegionTries == 4 && offsetof(Ctx, dest) == offsetof(RegionContext, dest) &&
                      offsetof(Ctx, placesNext) == offsetof(RegionContext, placesNext),
              "steps.cpp's Ctx is native.h's RegionContext");

// The frame a step runs on: its slots, its own constants, and the registers as the region left
// them. A step's helpers take it as `base`, as the stencils took the frame.
struct Frame {
    Slot* s;
    const StepArgs* g;
    StepRegisters* r;
    Slot& operator[](int64_t k) const { return s[k]; }
    operator Slot*() const { return s; }
};
INLINE Ctx* contextOf(Frame base) { return reinterpret_cast<Ctx*>(reinterpret_cast<uint8_t*>(base.s) + base.g->context); }
#define ctx (contextOf(base))

// Float register n's place among the registers laid out: its own (part 4: each a whole XMM register).
INLINE double& floatAt(StepRegisters* r, int n) { return r->f[n][0]; }
#define iRIA (base.r->i[base.g->reg[0]])
#define iRIB (base.r->i[base.g->reg[1]])
#define iRIC (base.r->i[base.g->reg[2]])
#define fRFA (floatAt(base.r, base.g->reg[0]))
#define fRWA (floatAt(base.r, base.g->reg[0]))
#define fRFB (floatAt(base.r, base.g->reg[1]))
#define fRFC (floatAt(base.r, base.g->reg[2]))
#define i9 (base.r->i[9])
#define ww_ki (base.g->ki)
#define ww_kf (base.g->kf)
#define ww_slot (base.g->slot)
#define ww_slot2 (base.g->slot2)
#define ww_ret (base.g->ret)

// The registers by level, for the families: each family is one function (its registers chosen as
// it runs), its name made with the level's name where a stencil's had a register's number.
#define F_A(M, ...) M(RFA, __VA_ARGS__)
#define F_W(M, ...) M(RWA, __VA_ARGS__)
#define F_B(M, ...) M(RFB, __VA_ARGS__)
#define F_C(M, ...) M(RFC, __VA_ARGS__)
#define I_A(M, ...) M(RIA, __VA_ARGS__)
#define I_B(M, ...) M(RIB, __VA_ARGS__)
#define I_C(M, ...) M(RIC, __VA_ARGS__)

// The steps, each registered under its family's name made so (addf_RWA_RFB_RFC): a function, and
// whatever it throws caught (the region leaves; the VM does the step again and throws where it
// throws).
struct Registered {
    Registered(const char* name, StepCall call);
};
template <int64_t (*F)(Frame)>
int64_t called(void* slots, const StepArgs* g) noexcept {
    try {
        Frame f{static_cast<Slot*>(slots), g, nullptr};
        f.r = &contextOf(f)->regs;
        return F(f);
    } catch (...) {
        return 2;
    }
}
#define STENCIL(name)                                                         \
    int64_t st_##name(Frame base);                                            \
    const Registered reg_##name{#name, &called<&st_##name>};                  \
    int64_t st_##name(Frame base)
#define NEXT return 0
#define JUMP return 1
#define EXIT return 2

// Whole number arithmetic that says whether it overflowed, as the VM's checks have it.
INLINE bool addOverflow(int64_t a, int64_t b, int64_t* out) {
#if defined(_MSC_VER) && !defined(__clang__)
    const uint64_t r = static_cast<uint64_t>(a) + static_cast<uint64_t>(b);
    *out = static_cast<int64_t>(r);
    return ((a ^ *out) & (b ^ *out)) < 0;
#else
    return __builtin_add_overflow(a, b, out);
#endif
}
INLINE bool subOverflow(int64_t a, int64_t b, int64_t* out) {
#if defined(_MSC_VER) && !defined(__clang__)
    const uint64_t r = static_cast<uint64_t>(a) - static_cast<uint64_t>(b);
    *out = static_cast<int64_t>(r);
    return ((a ^ b) & (a ^ *out)) < 0;
#else
    return __builtin_sub_overflow(a, b, out);
#endif
}
INLINE bool mulOverflow(int64_t a, int64_t b, int64_t* out) {
#if defined(_MSC_VER) && !defined(__clang__)
    int64_t high;
    *out = _mul128(a, b, &high);
    return high != (*out >> 63);
#else
    return __builtin_mul_overflow(a, b, out);
#endif
}
INLINE uint64_t bitsOf(double d) {
    uint64_t b;
    std::memcpy(&b, &d, 8);
    return b;
}
INLINE int leadingZeros(uint64_t v) {
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long at;
    return _BitScanReverse64(&at, v) ? 63 - static_cast<int>(at) : 64;
#else
    return __builtin_clzll(v);
#endif
}
INLINE int trailingZeros(uint64_t v) {
#if defined(_MSC_VER) && !defined(__clang__)
    unsigned long at;
    return _BitScanForward64(&at, v) ? static_cast<int>(at) : 64;
#else
    return __builtin_ctzll(v);
#endif
}
// n bytes copied forward, a byte at a time as far as anything reading them can tell (where the
// two overlap, o past x, what was copied is copied again, as a loop of the items would).
INLINE void forwardCopy(uint8_t* o, const uint8_t* x, uint64_t n) {
#if WW_ARM64
    // (A byte at a time: where o is past x by less than n, each byte read is one written before.)
    if (o >= x + n || o + n <= x || o <= x) {
        std::memmove(o, x, n);
        return;
    }
    for (uint64_t k = 0; k < n; k++) o[k] = x[k];
#elif defined(_MSC_VER)
    __movsb(o, x, n);
#else
    __asm__ volatile("rep movsb" : "+D"(o), "+S"(x), "+c"(n) : : "memory");
#endif
}

// What the VM's fast ways ask of an object: a list or bytes it may read (owned by the core it
// runs on, or by none, and not the object lent to the section), or change (owned by its core).
INLINE const uint8_t* objectIn(const Slot& s, uint8_t type) {
    if (s.kind != kKindObj || s.p[kObjType] != type) return nullptr;
    return s.p;
}
INLINE const volatile uint8_t* ctxAttention(Frame base) { return ctx->attention; }
INLINE uint64_t ctxCore(Frame base) { return ctx->core; }
INLINE const void* ctxBand(Frame base) { return ctx->band; }
INLINE bool mayRead(const uint8_t* o, Frame base) {
    return o != ctxBand(base) && (o[kObjCore] == ctxCore(base) || o[kObjCore] == 0);
}
// Whether item `index` of the list o is one of the band lent to this core in a parallel section, which it may read and
// change (0.9.5234: a parallel stream's `it.step(...)`, `this` a Ref to its item; the VM's refQuickly).
INLINE bool bandItem(const uint8_t* o, uint64_t index, Frame base) {
    return o == ctxBand(base) && index >= ctx->shared->bandFrom && index < ctx->shared->bandTo;
}
template <typename T>
INLINE T word(const uint8_t* at) {
    T v;
    std::memcpy(&v, at, sizeof v);
    return v;
}
// A packed list's block of items of the kind `store`, none of them null, or null.
INLINE const uint8_t* packOf(const uint8_t* list, uint8_t store) {
    const uint8_t* pack = word<const uint8_t*>(list + kListPack);
    if (pack == nullptr || pack[kPackStore] != store || pack[kPackNullable] != 0) return nullptr;
    return pack;
}
// The frame's slot ww_slot (ww_slot2).
INLINE Slot* slotAt(Frame base) { return base.s + base.g->slot; }
INLINE Slot* slot2At(Frame base) { return base.s + base.g->slot2; }
// The context's four words for the list ww_slot looks at once (ctx->lists + 4 * ww_slot).
INLINE uint64_t* heldList(Frame base) { return ctx->lists + 4 * base.g->slot; }
// A slot written whole, in one store: what reads it whole after (the VM's copies of a value) is
// given it at once, where stores of its parts had the read wait for them all to reach memory.
INLINE void storeSlot(Slot* base, int64_t slot, uint8_t kind, uint64_t bits) {
    _mm_storeu_si128(reinterpret_cast<__m128i*>(&base[slot]), _mm_set_epi64x(static_cast<int64_t>(bits), kind));
}
INLINE void storeSlotAt(Frame base, uint8_t kind, uint64_t bits) { storeSlot(base.s, base.g->slot, kind, bits); }
INLINE void storeSlot2At(Frame base, uint8_t kind, uint64_t bits) { storeSlot(base.s, base.g->slot2, kind, bits); }
}  // namespace

namespace {
// The range a float may have to be made an int, as the VM's toInt, floor, ceil and round ask.
#define FITS_INT(x) ((x) > -9.2e18 && (x) < 9.2e18)

// ---- Floats ----

// fa = fb op fc
#define FBIN_C(c, a, b, name, op) STENCIL(name##_##a##_##b##_##c) { f##a = f##b op f##c; NEXT; }
#define FBIN_B(b, a, name, op) F_C(FBIN_C, a, b, name, op)
#define FBIN_A(a, name, op) F_B(FBIN_B, a, name, op)
F_W(FBIN_A, addf, +)
F_W(FBIN_A, subf, -)
F_W(FBIN_A, mulf, *)
F_W(FBIN_A, divf, /)
// fa = one of Math's functions of fb, or of fb and fc (mathf, mathff, 0.9.50384: ww_ki the C++ function, ObjNative::ofFloat).
// fa = fb % fc, fb % K, K % fb (modf, modfk, modfkr, 0.9.50381): fmod, as the VM's.
#define FMOD_C(c, a, b) STENCIL(modf_##a##_##b##_##c) { f##a = std::fmod(f##b, f##c); NEXT; } \
    STENCIL(mathff_##a##_##b##_##c) { f##a = reinterpret_cast<double (*)(double, double)>(ww_ki)(f##b, f##c); NEXT; }
#define FMOD_B(b, a) F_C(FMOD_C, a, b)                                                \
    STENCIL(modfk_##a##_##b) { f##a = std::fmod(f##b, ww_kf); NEXT; }                 \
    STENCIL(modfkr_##a##_##b) { f##a = std::fmod(ww_kf, f##b); NEXT; }                \
    STENCIL(mathf_##a##_##b) { f##a = reinterpret_cast<double (*)(double)>(ww_ki)(f##b); NEXT; }
#define FMOD_A(a, ...) F_B(FMOD_B, a)
F_W(FMOD_A, x)

// fa = fb op K, fa = K op fb
#define FBINK_B(b, a, name, op) STENCIL(name##k_##a##_##b) { f##a = f##b op ww_kf; NEXT; } \
                                STENCIL(name##kr_##a##_##b) { f##a = ww_kf op f##b; NEXT; }
#define FBINK_A(a, name, op) F_B(FBINK_B, a, name, op)
F_W(FBINK_A, addf, +)
F_W(FBINK_A, subf, -)
F_W(FBINK_A, mulf, *)
F_W(FBINK_A, divf, /)

// fa = fb; fa = K; fa = -fb, |fb|, the square root of fb; fa = the less or the more of fa and
// fb, fa kept unless fb is less (more), as the VM's Math.min and max keep the first; fa = fb as a float32 keeps it (tof32, for a
// value whose float32 fields are kept in registers, ssa_objects.cpp, 0.9.50381).
#define FUN_B(b, a)                                                             \
    STENCIL(movf_##a##_##b) { f##a = f##b; NEXT; }                              \
    STENCIL(negf_##a##_##b) { f##a = -f##b; NEXT; }                             \
    STENCIL(absf_##a##_##b) { f##a = std::fabs(f##b); NEXT; }              \
    STENCIL(tof32_##a##_##b) { const volatile float v_ = static_cast<float>(f##b); f##a = v_; NEXT; } \
    STENCIL(sqrtf_##a##_##b) { f##a = _mm_cvtsd_f64(_mm_sqrt_sd(_mm_setzero_pd(), _mm_set_sd(f##b))); NEXT; } \
    STENCIL(minf_##a##_##b) { if (f##b < f##a) f##a = f##b; NEXT; }             \
    STENCIL(maxf_##a##_##b) { if (f##b > f##a) f##a = f##b; NEXT; }             \
    STENCIL(pickf_##a##_##b) { if (i9 != 0) f##a = f##b; NEXT; }
#define FUN_A(a, ...) F_B(FUN_B, a)
F_W(FUN_A, x)
#define FSETK(a, ...) STENCIL(setfk_##a) { f##a = ww_kf; NEXT; }
F_W(FSETK, x)

// fa = ib, an int made a float; ia = fb made an int, its whole part, or its floor, ceiling or
// nearest (half away from 0), leaving for the VM where it does not fit (or is NaN).
// (Into a register cleared first: cvtsi2sd keeps the register's upper half, and so would wait
// for whatever last wrote it, a chain of the loop's float work perhaps. Written out, as the
// compiler drops a clearing it sees no use for.)
#define CVT_B(b, a)                                                             \
    STENCIL(cvtif_##a##_##b) {                                                  \
        f##a = static_cast<double>(i##b);  \
        NEXT;                                                                   \
    }
#define CVT_A(a, ...) I_B(CVT_B, a)
F_W(CVT_A, x)
#define TOINT_B(b, a)                                                           \
    STENCIL(cvtfi_##a##_##b) {                                                  \
        if (!(f##b > -9223372036854775808.0 && f##b < 9223372036854775808.0)) EXIT; \
        i##a = static_cast<int64_t>(f##b);                                      \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(floori_##a##_##b) {                                                 \
        if (!FITS_INT(f##b)) EXIT;                                              \
        const int64_t t = static_cast<int64_t>(f##b);                           \
        i##a = t - (static_cast<double>(t) > f##b);                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(ceili_##a##_##b) {                                                  \
        if (!FITS_INT(f##b)) EXIT;                                              \
        const int64_t t = static_cast<int64_t>(f##b);                           \
        i##a = t + (static_cast<double>(t) < f##b);                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(roundi_##a##_##b) {                                                 \
        if (!FITS_INT(f##b)) EXIT;                                              \
        const int64_t t = static_cast<int64_t>(f##b);                           \
        const double part = f##b - static_cast<double>(t);                      \
        i##a = t + (part >= 0.5) - (part <= -0.5);                              \
        NEXT;                                                                   \
    }
#define TOINT_A(a, ...) F_B(TOINT_B, a)
I_A(TOINT_A, x)

// Jumps on a float and a constant, where `fa op K` holds (as the build's check uses them).
#define FJUMPK(a, ...)                                                          \
    STENCIL(jgtfk_##a) { if (f##a > ww_kf) JUMP; NEXT; }                      \
    STENCIL(jltfk_##a) { if (f##a < ww_kf) JUMP; NEXT; }                      \
    STENCIL(jgefk_##a) { if (f##a >= ww_kf) JUMP; NEXT; }                     \
    STENCIL(jeqfk_##a) { if (f##a == ww_kf) JUMP; NEXT; }                     \
    STENCIL(jlefk_##a) { if (f##a <= ww_kf) JUMP; NEXT; }
F_A(FJUMPK, x)

// The VM's typed jumps on floats: to the target where `fa op fb` (or `fa op K`) does not hold.
#define FJN_B(b, a)                                                             \
    STENCIL(jnltff_##a##_##b) { if (!(f##a < f##b)) JUMP; NEXT; }               \
    STENCIL(jnleff_##a##_##b) { if (!(f##a <= f##b)) JUMP; NEXT; }              \
    STENCIL(jngtff_##a##_##b) { if (!(f##a > f##b)) JUMP; NEXT; }               \
    STENCIL(jngeff_##a##_##b) { if (!(f##a >= f##b)) JUMP; NEXT; }              \
    STENCIL(jltff_##a##_##b) { if (f##a < f##b) JUMP; NEXT; }                 \
    STENCIL(jleff_##a##_##b) { if (f##a <= f##b) JUMP; NEXT; }                \
    STENCIL(jgtff_##a##_##b) { if (f##a > f##b) JUMP; NEXT; }                 \
    STENCIL(jgeff_##a##_##b) { if (f##a >= f##b) JUMP; NEXT; }                \
    STENCIL(jeqff_##a##_##b) { if (f##a == f##b) JUMP; NEXT; }                \
    STENCIL(jneqff_##a##_##b) { if (!(f##a == f##b)) JUMP; NEXT; }
#define FJN_A(a, ...) F_B(FJN_B, a)
F_A(FJN_A, x)
#define FJNK(a, ...)                                                            \
    STENCIL(jnltfk_##a) { if (!(f##a < ww_kf)) JUMP; NEXT; }                  \
    STENCIL(jnlefk_##a) { if (!(f##a <= ww_kf)) JUMP; NEXT; }                 \
    STENCIL(jngtfk_##a) { if (!(f##a > ww_kf)) JUMP; NEXT; }                  \
    STENCIL(jngefk_##a) { if (!(f##a >= ww_kf)) JUMP; NEXT; }                 \
    STENCIL(jneqfk_##a) { if (!(f##a == ww_kf)) JUMP; NEXT; }
F_A(FJNK, x)

// The VM's typed comparisons of floats, their answer in i9.
#define FCMP_B(b, a)                                                            \
    STENCIL(ltff_##a##_##b) { i9 = f##a < f##b; NEXT; }                         \
    STENCIL(leff_##a##_##b) { i9 = f##a <= f##b; NEXT; }                        \
    STENCIL(gtff_##a##_##b) { i9 = f##a > f##b; NEXT; }                         \
    STENCIL(geff_##a##_##b) { i9 = f##a >= f##b; NEXT; }                        \
    STENCIL(eqff_##a##_##b) { i9 = f##a == f##b; NEXT; }
#define FCMP_A(a, ...) F_B(FCMP_B, a)
F_A(FCMP_A, x)
#define FCMPK(a, ...)                                                           \
    STENCIL(ltfk_##a) { i9 = f##a < ww_kf; NEXT; }                            \
    STENCIL(lefk_##a) { i9 = f##a <= ww_kf; NEXT; }                           \
    STENCIL(gtfk_##a) { i9 = f##a > ww_kf; NEXT; }                            \
    STENCIL(gefk_##a) { i9 = f##a >= ww_kf; NEXT; }                           \
    STENCIL(eqfk_##a) { i9 = f##a == ww_kf; NEXT; }
F_A(FCMPK, x)

// ---- Ints ----

// ia = K; ia = ib; ia = ia - 1 (a range's count, never below 0); ia = ia + ib wrapping round (a
// range's next value, as the VM steps it).
#define ISETK(a, ...)                                                           \
    STENCIL(setik_##a) { i##a = ww_ki; NEXT; }                                \
    STENCIL(deci_##a) { i##a = i##a - 1; NEXT; }
I_A(ISETK, x)
#define IMOV_B(b, a)                                                            \
    STENCIL(movi_##a##_##b) { i##a = i##b; NEXT; }                              \
    STENCIL(addwi_##a##_##b) {                                                  \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##a) + static_cast<uint64_t>(i##b)); \
        NEXT;                                                                   \
    }
#define IMOV_A(a, ...) I_B(IMOV_B, a)
I_A(IMOV_A, x)

// ia = ib op ic, an overflow leaving for the VM (before ia changes), which reports it.
#define IBIN_C(c, a, b, name, builtin)                                          \
    STENCIL(name##_##a##_##b##_##c) {                                           \
        int64_t z;                                                              \
        if (builtin(i##b, i##c, &z)) EXIT;                                      \
        i##a = z;                                                               \
        NEXT;                                                                   \
    }
// A choice of two values by a comparison, with no jump for the processor to guess (0.10.00049; ssa_clean.cpp's choose): ia = ic < K ? ib : ia, and
// ic == K.
#define IPICK_C(c, a, b)                                                        \
    STENCIL(pickltk_##a##_##b##_##c) { if (i##c < ww_ki) i##a = i##b; NEXT; }   \
    STENCIL(pickeqk_##a##_##b##_##c) { if (i##c == ww_ki) i##a = i##b; NEXT; }
#define IPICK_B(b, a) I_C(IPICK_C, a, b)
#define IPICK_A(a, ...) I_B(IPICK_B, a)
I_A(IPICK_A, x)
#define IBIN_B(b, a, name, builtin) I_C(IBIN_C, a, b, name, builtin)
#define IBIN_A(a, name, builtin) I_B(IBIN_B, a, name, builtin)
I_A(IBIN_A, addi, addOverflow)
I_A(IBIN_A, subi, subOverflow)
I_A(IBIN_A, muli, mulOverflow)
// ia = ib op K, ia = K op ib
#define IBINK_B(b, a, name, builtin)                                            \
    STENCIL(name##k_##a##_##b) {                                                \
        int64_t z;                                                              \
        if (builtin(i##b, ww_ki, &z)) EXIT;                                   \
        i##a = z;                                                               \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(name##kr_##a##_##b) {                                               \
        int64_t z;                                                              \
        if (builtin(ww_ki, i##b, &z)) EXIT;                                   \
        i##a = z;                                                               \
        NEXT;                                                                   \
    }
#define IBINK_A(a, name, builtin) I_B(IBINK_B, a, name, builtin)
I_A(IBINK_A, addi, addOverflow)
I_A(IBINK_A, subi, subOverflow)
I_A(IBINK_A, muli, mulOverflow)

// ia = ia + 1, the commonest: an increment, with no constant to read.
#define IINC(a, ...)                                                            \
    STENCIL(inci_##a) {                                                         \
        int64_t z;                                                              \
        if (addOverflow(i##a, int64_t{1}, &z)) EXIT;                 \
        i##a = z;                                                               \
        NEXT;                                                                   \
    }
I_A(IINC, x)

// Two operands, the first changed: ia = ia / ib and ia % ib (the divisor checked before, by
// chkdivi), ia = ia & ib and ia | ib, ia << ib and ia >> ib (the count checked before, by chkshift),
// ia = -ib (leaving where it does not fit), the less or the more of ia and ib (as the floats'). With
// a constant: ia = ib / K, ib % K (K neither 0 nor -1),
// ib & K, ib | K, ib << K, ib >> K (K from 0 to 63).
#define ITWO_B(b, a)                                                            \
    STENCIL(divi_##a##_##b) { i##a = i##a / i##b; NEXT; }                       \
    STENCIL(modi_##a##_##b) { i##a = i##a % i##b; NEXT; }                       \
    STENCIL(andi_##a##_##b) { i##a = i##a & i##b; NEXT; }                       \
    STENCIL(ori_##a##_##b) { i##a = i##a | i##b; NEXT; }                        \
    STENCIL(shli_##a##_##b) {                                                   \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##a) << (i##b & 63)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(shri_##a##_##b) { i##a = i##a >> (i##b & 63); NEXT; }               \
    STENCIL(ushri_##a##_##b) {                                                  \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##a) >> (i##b & 63)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(xori_##a##_##b) { i##a = i##a ^ i##b; NEXT; }                       \
    STENCIL(waddi_##a##_##b) {                                                  \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##a) + static_cast<uint64_t>(i##b)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(wsubi_##a##_##b) {                                                  \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##a) - static_cast<uint64_t>(i##b)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(wmuli_##a##_##b) {                                                  \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##a) * static_cast<uint64_t>(i##b)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(negi_##a##_##b) {                                                   \
        if (i##b == INT64_MIN) EXIT;                                            \
        i##a = -i##b;                                                           \
        NEXT;                                                                   \
    }                                                                           \
    /* (One known not to be the least there is, 0.10.00049.)                 */ \
    STENCIL(wnegi_##a##_##b) { i##a = static_cast<int64_t>(0 - static_cast<uint64_t>(i##b)); NEXT; } \
    STENCIL(mini_##a##_##b) { if (i##b < i##a) i##a = i##b; NEXT; }             \
    STENCIL(maxi_##a##_##b) { if (i##b > i##a) i##a = i##b; NEXT; }             \
    STENCIL(divik_##a##_##b) { i##a = i##b / ww_ki; NEXT; }                   \
    STENCIL(modik_##a##_##b) { i##a = i##b % ww_ki; NEXT; }                   \
    STENCIL(andik_##a##_##b) { i##a = i##b & ww_ki; NEXT; }                   \
    STENCIL(orik_##a##_##b) { i##a = i##b | ww_ki; NEXT; }                    \
    STENCIL(shlik_##a##_##b) {                                                  \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##b) << ww_ki);    \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(shrik_##a##_##b) { i##a = i##b >> ww_ki; NEXT; }                    \
    STENCIL(ushrik_##a##_##b) {                                                 \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##b) >> ww_ki);    \
        NEXT;                                                                   \
    }                                                                           \
    /* By 32 (a hash's mix): a shift by an immediate, where ushrik's count  */ \
    /* is patched in and shifts by cl (2026-11-15).                         */ \
    STENCIL(ushr32_##a##_##b) {                                                 \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##b) >> 32);       \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(xorik_##a##_##b) { i##a = i##b ^ ww_ki; NEXT; }                   \
    STENCIL(waddik_##a##_##b) {                                                 \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##b) + static_cast<uint64_t>(ww_ki)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(wsubik_##a##_##b) {                                                 \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##b) - static_cast<uint64_t>(ww_ki)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(wmulik_##a##_##b) {                                                 \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##b) * static_cast<uint64_t>(ww_ki)); \
        NEXT;                                                                   \
    }
#define ITWO_A(a, ...) I_B(ITWO_B, a)
I_A(ITWO_A, x)

// Checks of one int, leaving for the VM where they fail: a divisor that is 0 or -1 (which the
// VM's division has rules for), a shift's count outside 0 to 63, an int's toByte() outside 0 to
// 255, |ia| that does not fit.
#define ICHECK(a, ...)                                                          \
    STENCIL(chkdivi_##a) {                                                      \
        if (static_cast<uint64_t>(i##a) + 1 <= 1) EXIT;                         \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(popcnti_##a) {                                                      \
        i##a = std::popcount(static_cast<uint64_t>(i##a));                      \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(lzcnti_##a) {                                                       \
        i##a = std::countl_zero(static_cast<uint64_t>(i##a));                   \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(tzcnti_##a) {                                                       \
        i##a = std::countr_zero(static_cast<uint64_t>(i##a));                   \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(chkgek_##a) {                                                       \
        if (i##a < ww_ki) EXIT;                                                 \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsizew_##a) {                                                       \
        i##a = static_cast<int64_t>(heldList(base)[ww_slot2]);                  \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(chkshift_##a) {                                                     \
        if (static_cast<uint64_t>(i##a) > 63) EXIT;                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(chkbyte_##a) {                                                      \
        if (static_cast<uint64_t>(i##a) > 255) EXIT;                            \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(absi_##a) {                                                         \
        if (i##a == INT64_MIN) EXIT;                                            \
        if (i##a < 0) i##a = -i##a;                                             \
        NEXT;                                                                   \
    }
I_A(ICHECK, x)

// Jumps on two ints where `ia op ib` holds (as the build's check uses them).
#define IJUMP_B(b, a)                                                           \
    STENCIL(jgeii_##a##_##b) { if (i##a >= i##b) JUMP; NEXT; }                  \
    STENCIL(jneii_##a##_##b) { if (i##a != i##b) JUMP; NEXT; }
#define IJUMP_A(a, ...) I_B(IJUMP_B, a)
I_A(IJUMP_A, x)

// The VM's typed jumps on ints: to the target where `ia op ib` (or `ia op K`) does not hold; and
// jeq, where they are equal (`a != b` jumped on, a comparison, its answer turned round and a jump
// where false made one: Region::jumpsOnNot, 2026-11-18).
#define IJN_B(b, a)                                                             \
    STENCIL(jnltii_##a##_##b) { if (!(i##a < i##b)) JUMP; NEXT; }               \
    STENCIL(jnleii_##a##_##b) { if (!(i##a <= i##b)) JUMP; NEXT; }              \
    STENCIL(jngtii_##a##_##b) { if (!(i##a > i##b)) JUMP; NEXT; }               \
    STENCIL(jngeii_##a##_##b) { if (!(i##a >= i##b)) JUMP; NEXT; }              \
    STENCIL(jneqii_##a##_##b) { if (!(i##a == i##b)) JUMP; NEXT; }              \
    STENCIL(jeqii_##a##_##b) { if (i##a == i##b) JUMP; NEXT; }
#define IJN_A(a, ...) I_B(IJN_B, a)
I_A(IJN_A, x)
#define IJNK(a, ...)                                                            \
    STENCIL(jnltik_##a) { if (!(i##a < ww_ki)) JUMP; NEXT; }                  \
    STENCIL(jnleik_##a) { if (!(i##a <= ww_ki)) JUMP; NEXT; }                 \
    STENCIL(jngtik_##a) { if (!(i##a > ww_ki)) JUMP; NEXT; }                  \
    STENCIL(jngeik_##a) { if (!(i##a >= ww_ki)) JUMP; NEXT; }                 \
    STENCIL(jneqik_##a) { if (!(i##a == ww_ki)) JUMP; NEXT; }                 \
    STENCIL(jeqik_##a) { if (i##a == ww_ki) JUMP; NEXT; }
I_A(IJNK, x)

// A loop's end with its test (emitter plan part 4: the test at its head moved to its end, where
// the loop goes on): out for the VM where its flag is set, as loopback; then back to the loop's
// body where `ia op ib` (`ia op K`) holds, on past the loop where it does not.
#define ILOOP_B(b, a)                                                                           \
    STENCIL(loopltii_##a##_##b) { if (*ctxAttention(base) != 0) EXIT; if (i##a < i##b) JUMP; NEXT; }  \
    STENCIL(loopleii_##a##_##b) { if (*ctxAttention(base) != 0) EXIT; if (i##a <= i##b) JUMP; NEXT; } \
    STENCIL(loopgtii_##a##_##b) { if (*ctxAttention(base) != 0) EXIT; if (i##a > i##b) JUMP; NEXT; }  \
    STENCIL(loopgeii_##a##_##b) { if (*ctxAttention(base) != 0) EXIT; if (i##a >= i##b) JUMP; NEXT; } \
    STENCIL(loopeqii_##a##_##b) { if (*ctxAttention(base) != 0) EXIT; if (i##a == i##b) JUMP; NEXT; } \
    STENCIL(loopneii_##a##_##b) { if (*ctxAttention(base) != 0) EXIT; if (i##a != i##b) JUMP; NEXT; }
#define ILOOP_A(a, ...) I_B(ILOOP_B, a)
I_A(ILOOP_A, x)
#define ILOOPK(a, ...)                                                                    \
    STENCIL(loopltik_##a) { if (*ctxAttention(base) != 0) EXIT; if (i##a < ww_ki) JUMP; NEXT; }  \
    STENCIL(loopleik_##a) { if (*ctxAttention(base) != 0) EXIT; if (i##a <= ww_ki) JUMP; NEXT; } \
    STENCIL(loopgtik_##a) { if (*ctxAttention(base) != 0) EXIT; if (i##a > ww_ki) JUMP; NEXT; }  \
    STENCIL(loopgeik_##a) { if (*ctxAttention(base) != 0) EXIT; if (i##a >= ww_ki) JUMP; NEXT; } \
    STENCIL(loopeqik_##a) { if (*ctxAttention(base) != 0) EXIT; if (i##a == ww_ki) JUMP; NEXT; } \
    STENCIL(loopneik_##a) { if (*ctxAttention(base) != 0) EXIT; if (i##a != ww_ki) JUMP; NEXT; }
I_A(ILOOPK, x)

// The VM's typed comparisons of ints, their answer in i9.
#define ICMP_B(b, a)                                                            \
    STENCIL(ltii_##a##_##b) { i9 = i##a < i##b; NEXT; }                         \
    STENCIL(leii_##a##_##b) { i9 = i##a <= i##b; NEXT; }                        \
    STENCIL(gtii_##a##_##b) { i9 = i##a > i##b; NEXT; }                         \
    STENCIL(geii_##a##_##b) { i9 = i##a >= i##b; NEXT; }                        \
    STENCIL(eqii_##a##_##b) { i9 = i##a == i##b; NEXT; }
#define ICMP_A(a, ...) I_B(ICMP_B, a)
I_A(ICMP_A, x)
#define ICMPK(a, ...)                                                           \
    STENCIL(ltik_##a) { i9 = i##a < ww_ki; NEXT; }                            \
    STENCIL(leik_##a) { i9 = i##a <= ww_ki; NEXT; }                           \
    STENCIL(gtik_##a) { i9 = i##a > ww_ki; NEXT; }                            \
    STENCIL(geik_##a) { i9 = i##a >= ww_ki; NEXT; }                           \
    STENCIL(eqik_##a) { i9 = i##a == ww_ki; NEXT; }
I_A(ICMPK, x)

// On the flag register: to the target where it is false, or true (JumpIfFalse, And, Or).
STENCIL(jfalse) {
    if (i9 == 0) JUMP;
    NEXT;
}
// The flag register's bool turned round (RNot of a comparison's answer).
STENCIL(notflag) {
    i9 = i9 == 0;
    NEXT;
}
STENCIL(jtrue) {
    if (i9 != 0) JUMP;
    NEXT;
}
// A bool slot read into the flag register, leaving for the VM where it holds no bool.
// The flag = whether slot ww_slot holds null (2026-11-16: `c != null`, == and a not).
// Two strings compared (emitter plan part 11.4): the flag = whether slot ww_slot's string and slot ww_slot2's hold
// `a op b` (op ww_ki: '=', 'l' <, 'e' <=, 'g' >, 'G' >=), as the VM compares them (ctx->textOrder); a slot that holds
// no string, the VM's.
STENCIL(cmpstr) {
    const Slot& a = (*slotAt(base));
    const Slot& b = (*slot2At(base));
    if (a.kind != kKindObj || b.kind != kKindObj || a.p[kObjType] != kTypeString || b.p[kObjType] != kTypeString) EXIT;
    i9 = ctx->shared->textOrder(a.p, b.p, ww_ki);
    NEXT;
}
// Two values of kinds not known as the region was made, in slots ww_slot and ww_slot2 (0.9.50371: Font's `size == other.size`, each an
// int or a float; Jade's `sentColor != color`): the flag = whether they are equal, as the VM's == tells; what it must tell itself, the VM's.
STENCIL(eqbb) {
    const Slot& a = (*slotAt(base));
    const Slot& b = (*slot2At(base));
    if (a.kind != kKindBool || b.kind != kKindBool) EXIT;
    i9 = (a.i != 0) == (b.i != 0);
    NEXT;
}
STENCIL(eqv) {
    const int same = ctx->shared->sameNow(ctx->vm, &(*slotAt(base)), &(*slot2At(base)));
    if (same < 0) EXIT;
    i9 = same;
    NEXT;
}
// Two numbers in slots ww_slot and ww_slot2 (or, ww_ret given, a constant's value there), each an int or a float whichever it is
// (0.10.00006: `x < radius` of fields that are Numbers): the flag = whether the first is less (ww_ki 'l'), at most ('e'), greater ('g') or
// at least ('G') the second, as the VM's compareSlow tells; anything but an int or a float, the VM's.
STENCIL(numcmp) {
    const Slot& a = (*slotAt(base));
    const Slot& b = ww_ret != 0 ? *reinterpret_cast<const Slot*>(ww_ret) : (*slot2At(base));
    const int64_t op = ww_ki;
    const auto compared = [op](auto x, auto y) {
        return op == 'l' ? x < y : op == 'e' ? x <= y : op == 'g' ? x > y : x >= y;
    };
    if (a.kind == kKindInt && b.kind == kKindInt) {
        i9 = compared(a.i, b.i);
    } else {
        if ((a.kind != kKindInt && a.kind != kKindFloat) || (b.kind != kKindInt && b.kind != kKindFloat)) EXIT;
        i9 = compared(a.kind == kKindFloat ? a.d : static_cast<double>(a.i), b.kind == kKindFloat ? b.d : static_cast<double>(b.i));
    }
    NEXT;
}
// ia = the hashCode() of the string in slot ww_slot (emitter plan part 11.4), as the VM gives it (ctx->textHash);
// anything else the VM's.
#define HASHSTR(a, ...)                                                         \
    STENCIL(hashstr_##a) {                                                      \
        const Slot& s = (*slotAt(base));                                        \
        if (s.kind != kKindObj || s.p[kObjType] != kTypeString) EXIT;           \
        i##a = ctx->shared->textHash(s.p);                                              \
        NEXT;                                                                   \
    }
I_A(HASHSTR, x)
// The same against a constant string (ww_slot2: the ObjString).
STENCIL(cmpstrk) {
    const Slot& a = (*slotAt(base));
    if (a.kind != kKindObj || a.p[kObjType] != kTypeString) EXIT;
    i9 = ctx->shared->textOrder(a.p, reinterpret_cast<const uint8_t*>(ww_slot2), ww_ki);
    NEXT;
}
STENCIL(isnull) {
    i9 = (*slotAt(base)).kind == kKindNull;
    NEXT;
}
// A char against a constant one (0.9.50297, strings' read's `t[i] == " "`, Snippy's lexer's `c >= 'a'`): the flag = slot ww_slot holds a char
// that is ww_slot2 (= l < e <= g > G >=) the char ww_ki; anything else the VM's.
// Two chars compared (0.9.50297, Snippy's lexer's `c == f.quote`): the flag = the char in slot ww_slot is ww_ki (= l e g G) the char in slot
// ww_slot2; anything but two chars the VM's.
STENCIL(eqchs) {
    const Slot& a = *slotAt(base);
    const Slot& b = *slot2At(base);
    if (a.kind != kKindChar || b.kind != kKindChar) EXIT;
    i9 = ww_ki == 'l' ? a.i < b.i : ww_ki == 'e' ? a.i <= b.i : ww_ki == 'g' ? a.i > b.i : ww_ki == 'G' ? a.i >= b.i : a.i == b.i;
    NEXT;
}
STENCIL(eqchk) {
    const Slot& v = *slotAt(base);
    if (v.kind != kKindChar) EXIT;
    const int64_t c = v.i;
    i9 = ww_slot2 == 'l' ? c < ww_ki : ww_slot2 == 'e' ? c <= ww_ki : ww_slot2 == 'g' ? c > ww_ki : ww_slot2 == 'G' ? c >= ww_ki : c == ww_ki;
    NEXT;
}
// IDENTICAL of two objects (2026-12-03, toww's `prev.succ !== op`): the flag = the very same object, or both null;
// a string, a value in its box (the same by their fields) or anything but an object or null the VM's.
STENCIL(sameobj) {
    const Slot& a = *slotAt(base);
    const Slot& b = *slot2At(base);
    if (a.kind != kKindNull && (a.kind != kKindObj || a.p[kObjType] == kTypeString || a.p[kObjType] == kTypeValue)) EXIT;
    if (b.kind != kKindNull && (b.kind != kKindObj || b.p[kObjType] == kTypeString || b.p[kObjType] == kTypeValue)) EXIT;
    i9 = a.kind == b.kind && (a.kind == kKindNull || a.p == b.p);
    NEXT;
}
// `x == y` of an enum's entries (2026-12-03, toww's `m == Mode.long`, and `mode != m` with neither known): an enum with
// no == of its own (its class ww_ret); the flag = slot ww_slot's value is the entry in slot ww_slot2 (the very same
// object). That in ww_slot2 an entry of that class, the other null or one too; anything else the VM's. (Before, the
// entry in ww_slot2 was the one seen as the region was made, ww_ki: a field's entry, another in each object, missed.)
STENCIL(isent) {
    const Slot& e = *slot2At(base);
    if (e.kind != kKindObj || e.p[kObjType] != kTypeInstance || word<int64_t>(e.p + kInstClass) != ww_ret) EXIT;
    const Slot& v = *slotAt(base);
    if (v.kind == kKindNull) {
        i9 = 0;
        NEXT;
    }
    if (v.kind != kKindObj || v.p[kObjType] != kTypeInstance || word<int64_t>(v.p + kInstClass) != ww_ret) EXIT;
    i9 = v.p == e.p;
    NEXT;
}
// ---- Maps and sets (2026-11-16, sets-maps-plan part 1) ----

// The key looked up in the map or set in slot ww_slot, which is of the kind ww_ret (ObjType: a
// map, or a set), by the VM's way (ctx->shared->findKey, which runs no WinterWolf code): 1 found (a map's
// value copied to `out`, where given), 0 not, -1 the VM's (anything else, a key of another
// kind, a stored key that may have an == of its own).
INLINE int findKey(Frame base, const Slot& key, Slot* out) {
    const Slot& table = (*slotAt(base));
    if (table.kind != kKindObj || table.p[kObjType] != static_cast<uint8_t>(ww_ret)) return -1;
    return ctx->shared->findKey(table.p, &key, out);
}
// An int key looked up in the step itself (the spike's second way, 2026-11-16): the table of the
// map or set in slot ww_slot, of the kind ww_ret (a set no view of a map), probed as ValueMap's
// lookup does, an int's hash its own bits (keyHash). 1 found (`value` its entry's value), 0 not,
// -1 where the step cannot say: no such table, or a stored key met with the same hash that may be
// equal to an int another way (a float, an object), where the VM's way decides (findKey).
INLINE int probeInt(Frame base, const Slot& table, int64_t key, const uint8_t*& value) {
    if (table.kind != kKindObj) return -1;
    const uint8_t* const o = table.p;
    if (o[kObjType] != static_cast<uint8_t>(ww_ret)) return -1;
    if (o[kObjType] != kTypeMapObj && word<const void*>(o + kSetViewOf) != nullptr) return -1;
    const uint8_t* const m = o + kTableAt;
    if (word<uint32_t>(m + kTableLive) == 0) return 0;
    const uint32_t hash = static_cast<uint32_t>((static_cast<uint64_t>(key) * 0x9E3779B97F4A7C15ULL) >> 32);
    const uint32_t* const slots = word<const uint32_t*>(m + kTableSlots);
    const uint64_t mask = static_cast<uint64_t>(word<const uint32_t*>(m + kTableSlots + 8) - slots) - 1;
    const uint8_t* const entries = word<const uint8_t*>(m + kTableEntries);
    for (uint64_t at = hash >> word<uint32_t>(m + kTableShift);; at = (at + 1) & mask) {
        const uint32_t slot = slots[at];
        if (slot == 0) return 0;
        if (slot == 0xFFFFFFFFu) continue;
        const uint8_t* const e = entries + static_cast<uint64_t>(slot - 1) * kEntrySize;
        if (word<uint32_t>(e + kEntryHash) != hash) continue;
        const uint8_t kind = e[0];
        if (kind == kKindInt || kind == kKindByte) {
            if (word<int64_t>(e + 8) != key) continue;
            value = e + kEntryValue;
            return 1;
        }
        if (kind == kKindFloat || kind == kKindObj || kind == kKindSmall || kind == kKindRef) return -1;
    }
}
// Whether two strings (ObjString) hold the same characters, as sameText: kept at the narrowest
// width that holds them, so the same width and the same bytes.
INLINE bool sameUnits(const uint8_t* a, const uint8_t* b) {
    if (a == b) return true;
    const uint64_t n = word<uint64_t>(a + kStringLength);
    if (n != word<uint64_t>(b + kStringLength) || a[kStringWidth] != b[kStringWidth]) return false;
    const uint64_t bytes = n * a[kStringWidth];
    const uint8_t* const x = stringUnits(a + kStringUnits);
    const uint8_t* const y = stringUnits(b + kStringUnits);
    uint64_t k = 0;
    for (; k + 8 <= bytes; k += 8)
        if (word<uint64_t>(x + k) != word<uint64_t>(y + k)) return false;
    for (; k < bytes; k++)
        if (x[k] != y[k]) return false;
    return true;
}
// A string key looked up in the step itself (2026-11-16), as probeInt: its hash its kept one
// (ObjString::hash, folded as ValueMap::hashOf folds it), where worked out; a stored string the
// same where it holds the same characters (its hash worked out here where it is not yet). -1 where
// the step cannot say: a stored key met with the same hash that may be equal to a string another
// way (a char, a value, an object of a class).
INLINE int probeString(Frame base, const Slot& table, const uint8_t* key, const uint8_t*& value) {
    if (table.kind != kKindObj) return -1;
    const uint8_t* const o = table.p;
    if (o[kObjType] != static_cast<uint8_t>(ww_ret)) return -1;
    if (o[kObjType] != kTypeMapObj && word<const void*>(o + kSetViewOf) != nullptr) return -1;
    const uint8_t* const m = o + kTableAt;
    if (word<uint32_t>(m + kTableLive) == 0) return 0;
    uint64_t known = word<uint64_t>(key + kStringHash);
    if ((known >> 32) == 0) {
        // Not worked out yet: here, as ObjString::makeHash does (FNV-1a over the characters), and
        // kept with bit 32 set (any core may, each to the same number).
        const uint64_t n = word<uint64_t>(key + kStringLength);
        const uint8_t width = key[kStringWidth];
        const uint8_t* const units = stringUnits(key + kStringUnits);
        uint32_t h = 2166136261u;
        for (uint64_t k = 0; k < n; k++) {
            const uint32_t c = width == 1 ? units[k] : width == 2 ? word<uint16_t>(units + 2 * k) : word<uint32_t>(units + 4 * k);
            h = (h ^ c) * 16777619u;
        }
        known = (uint64_t{1} << 32) | h;
        std::memcpy(const_cast<uint8_t*>(key) + kStringHash, &known, 8);
    }
    const uint32_t hash = static_cast<uint32_t>((static_cast<uint64_t>(static_cast<uint32_t>(known)) * 0x9E3779B97F4A7C15ULL) >> 32);
    const uint32_t* const slots = word<const uint32_t*>(m + kTableSlots);
    const uint64_t mask = static_cast<uint64_t>(word<const uint32_t*>(m + kTableSlots + 8) - slots) - 1;
    const uint8_t* const entries = word<const uint8_t*>(m + kTableEntries);
    for (uint64_t at = hash >> word<uint32_t>(m + kTableShift);; at = (at + 1) & mask) {
        const uint32_t slot = slots[at];
        if (slot == 0) return 0;
        if (slot == 0xFFFFFFFFu) continue;
        const uint8_t* const e = entries + static_cast<uint64_t>(slot - 1) * kEntrySize;
        if (word<uint32_t>(e + kEntryHash) != hash) continue;
        const uint8_t kind = e[0];
        if (kind == kKindObj) {
            const uint8_t* const stored = word<const uint8_t*>(e + 8);
            const uint8_t type = stored[kObjType];
            if (type == kTypeString) {
                if (!sameUnits(stored, key)) continue;
                value = e + kEntryValue;
                return 1;
            }
            if (type == kTypeInstance || type == kTypeValue) return -1;
            continue;
        }
        if (kind == kKindSmall || kind == kKindRef || kind == kKindChar) return -1;
    }
}
// A key in a slot probed in the step where it is an int or a string (probeInt, probeString);
// -1 for any other.
INLINE int probeKey(Frame base, const Slot& table, const Slot& key, const uint8_t*& value) {
    if (key.kind == kKindInt) return probeInt(base, table, key.i, value);
    if (key.kind == kKindObj && key.p[kObjType] == kTypeString) return probeString(base, table, key.p, value);
    return -1;
}
// Slot ww_slot2 = the map's value for the key (null where it has none): int register c
// (mapgeti, probed here, the VM's way where it cannot say), the value in slot ww_ki (mapgetv), or
// the constant whose address is ww_ki (mapgetk).
#define MAPGETI(c, ...)                                                         \
    STENCIL(mapgeti_##c) {                                                      \
        const uint8_t* value;                                                   \
        int r = probeInt(base, (*slotAt(base)), i##c, value);                         \
        if (r == 1) {                                                           \
            std::memcpy(&(*slot2At(base)), value, sizeof(Slot));           \
            NEXT;                                                               \
        }                                                                       \
        if (r < 0) {                                                            \
            Slot key;                                                           \
            storeSlot(&key, 0, kKindInt, static_cast<uint64_t>(i##c));          \
            r = findKey(base, key, &(*slot2At(base)));                     \
            if (r < 0) EXIT;                                                    \
            if (r == 1) NEXT;                                                   \
        }                                                                       \
        storeSlot(&(*slot2At(base)), 0, kKindNull, 0);                          \
        NEXT;                                                                   \
    }
I_A(MAPGETI, x)
// The key probed in the step where it is an int or a string (probeKey), else by the VM's way.
INLINE int lookUp(Frame base, const Slot& key, Slot* out) {
    const uint8_t* value;
    const int r = probeKey(base, (*slotAt(base)), key, value);
    if (r == 1 && out != nullptr) std::memcpy(out, value, sizeof(Slot));
    if (r >= 0) return r;
    return findKey(base, key, out);
}
STENCIL(mapgetv) {
    const int r = lookUp(base, base[ww_ki], &(*slot2At(base)));
    if (r < 0) EXIT;
    if (r == 0) storeSlot(&(*slot2At(base)), 0, kKindNull, 0);
    NEXT;
}
// GET_INDEX_OR (0.9.50277, `grid[key, default = []]`): the map in slot ww_slot's value for the key in slot ww_ki, or the value in slot
// ww_slot2 where it has none, into the slot whose number is kf's bits.
STENCIL(mapgetor) {
    Slot found;
    const int r = lookUp(base, base[ww_ki], &found);
    if (r < 0) EXIT;
    int64_t to;
    const double kf = ww_kf;
    std::memcpy(&to, &kf, 8);
    if (r == 0) std::memcpy(&found, &(*slot2At(base)), sizeof(Slot));
    std::memcpy(&base[to], &found, sizeof(Slot));
    NEXT;
}
STENCIL(mapgetk) {
    const int r = lookUp(base, *reinterpret_cast<const Slot*>(ww_ki), &(*slot2At(base)));
    if (r < 0) EXIT;
    if (r == 0) storeSlot(&(*slot2At(base)), 0, kKindNull, 0);
    NEXT;
}
// The flag = whether the key is in the set (a map's keys): int register c (hasi), the value in
// slot ww_ki (hasv), or the constant whose address is ww_ki (hask).
#define HASI(c, ...)                                                            \
    STENCIL(hasi_##c) {                                                         \
        const uint8_t* value;                                                   \
        int r = probeInt(base, (*slotAt(base)), i##c, value);                         \
        if (r < 0) {                                                            \
            Slot key;                                                           \
            storeSlot(&key, 0, kKindInt, static_cast<uint64_t>(i##c));          \
            r = findKey(base, key, nullptr);                               \
            if (r < 0) EXIT;                                                    \
        }                                                                       \
        i9 = r;                                                                 \
        NEXT;                                                                   \
    }
I_A(HASI, x)
STENCIL(hasv) {
    const int r = lookUp(base, base[ww_ki], nullptr);
    if (r < 0) EXIT;
    i9 = r;
    NEXT;
}
STENCIL(hask) {
    const int r = lookUp(base, *reinterpret_cast<const Slot*>(ww_ki), nullptr);
    if (r < 0) EXIT;
    i9 = r;
    NEXT;
}
// The map in slot ww_slot (ww_ret: ObjType::Map) given the value in slot ww_slot2 for the key in
// slot ww_ki (part 2: `map[k] = v`): an int or string key already there, the map this core's and not frozen,
// the value no Ref: written in its entry here; anything else by the VM's way (ctx->shared->setKey: a new
// key added), or the VM's.
STENCIL(mapset) {
    const Slot& table = (*slotAt(base));
    const Slot& key = base[ww_ki];
    const Slot& value = (*slot2At(base));
    if (value.kind != kKindRef) {
        const uint8_t* at;
        if (probeKey(base, table, key, at) == 1 && table.p[kObjCore] == ctxCore(base) && table.p[kObjFrozen] == 0) {
            std::memcpy(const_cast<uint8_t*>(at), &value, sizeof(Slot));
            NEXT;
        }
    }
    if (table.kind != kKindObj || table.p[kObjType] != static_cast<uint8_t>(ww_ret)) EXIT;
    if (ctx->shared->setKey(ctx->vm, table.p, &key, &value) < 0) EXIT;
    NEXT;
}
// The key in slot ww_ki added to the set in slot ww_slot (ww_ret: ObjType::Set; part 2,
// `set.add(k)`), by the VM's way: the flag = whether it was added (it was not there).
STENCIL(setadd) {
    const Slot& table = (*slotAt(base));
    if (table.kind != kKindObj || table.p[kObjType] != static_cast<uint8_t>(ww_ret)) EXIT;
    const int r = ctx->shared->setKey(ctx->vm, table.p, &base[ww_ki], nullptr);
    if (r < 0) EXIT;
    i9 = r;
    NEXT;
}
// The table a for over a set goes through (its own, or the map's where it is a view of a map's
// keys), with the iterator in slot ww_slot; null for anything else (a view of a map's entries or
// values, which the VM makes; a map itself, whose items are entries; part 3).
static const bool mapValuesVm = std::getenv("WW_MAP_VALUES_VM") != nullptr;  // (WW_MAP_VALUES_VM=1: a map's values the VM's)
// (`values`, where not null: set where it is a view of a map's values, 0.9.50277, whose entries' values are its items.)
INLINE const uint8_t* iteratedTable(Frame base, uint8_t*& it, bool pairs, bool* values = nullptr) {
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj || s.p[kObjType] != kTypeIterator) return nullptr;
    const Slot& source = *reinterpret_cast<const Slot*>(s.p + kIterSource);
    if (source.kind != kKindObj) return nullptr;
    it = const_cast<uint8_t*>(s.p);
    const uint8_t* const o = source.p;
    if (pairs) return o[kObjType] == kTypeMapObj ? o + kTableAt : nullptr;
    if (o[kObjType] != kTypeSetObj) return nullptr;
    const uint8_t* const viewOf = word<const uint8_t*>(o + kSetViewOf);
    if (viewOf == nullptr) return o + kTableAt;
    if (o[kSetEntries] != 0) return nullptr;
    if (o[kSetValues] != 0) {
        if (values == nullptr || mapValuesVm) return nullptr;
        *values = true;
    }
    return viewOf + kTableAt;
}
// The next live entry of that table, its place moved on past it; null at the end. The table's
// version the one the for began with (anything else the VM's, which stops with its error).
INLINE const uint8_t* nextEntry(const uint8_t* m, uint8_t* it, bool& changed) {
    changed = word<uint64_t>(m + kTableVersion) != word<uint64_t>(it + kIterVersion);
    if (changed) return nullptr;
    const uint8_t* const first = word<const uint8_t*>(m + kTableEntries);
    const uint64_t count = static_cast<uint64_t>(word<const uint8_t*>(m + kTableEntries + 8) - first) / kEntrySize;
    uint64_t index = word<uint64_t>(it + kIterIndex);
    while (index < count && first[index * kEntrySize + kEntryLive] == 0) index++;
    if (index >= count) {
        std::memcpy(it + kIterIndex, &index, 8);
        return nullptr;
    }
    const uint64_t next = index + 1;
    std::memcpy(it + kIterIndex, &next, 8);
    return first + index * kEntrySize;
}
// A for over a set, or a map's keys (part 3), or its values (0.9.50277: simulation's `for here in grid.values`, which left at
// once, its inner loop's region leaving at each cell): the next key, or value, to slot ww_slot2; to the jump's target where there
// are no more. WW_MAP_VALUES_VM=1: a map's values the VM's, as before.
STENCIL(iterkey) {
    uint8_t* it;
    bool values = false;
    const uint8_t* const m = iteratedTable(base, it, false, &values);
    if (m == nullptr) EXIT;
    bool changed;
    const uint8_t* const e = nextEntry(m, it, changed);
    if (changed) EXIT;
    if (e == nullptr) JUMP;
    std::memcpy(&(*slot2At(base)), values ? e + kEntryValue : e, sizeof(Slot));
    NEXT;
}
// A for over a map's keys and values (`for ((k, v) in map)`, IterNextPair; part 3): the next key to
// slot ww_slot2, its value to slot ww_ki; to the jump's target where there are no more.
STENCIL(iterpair) {
    uint8_t* it;
    const uint8_t* const m = iteratedTable(base, it, true);
    if (m == nullptr) EXIT;
    bool changed;
    const uint8_t* const e = nextEntry(m, it, changed);
    if (changed) EXIT;
    if (e == nullptr) JUMP;
    std::memcpy(&(*slot2At(base)), e, sizeof(Slot));
    std::memcpy(&base[ww_ki], e + kEntryValue, sizeof(Slot));
    NEXT;
}
// The flag register false: whether a number the region holds in a register is null (2026-11-16).
STENCIL(noflag) {
    i9 = 0;
    NEXT;
}
STENCIL(loadflag) {
    if ((*slotAt(base)).kind != kKindBool) EXIT;
    i9 = static_cast<uint8_t>((*slotAt(base)).i) != 0;
    NEXT;
}

// ---- Lists and bytes ----

// A List<float32>'s items (0.9.50381), four bytes each, read as floats: its pack, or null.
INLINE const uint8_t* float32sPack(const uint8_t* list) {
    const uint8_t* pack = packOf(list, kStoreNarrow);
    return pack != nullptr && pack[kPackNarrow] == kNarrowFloat32 ? pack : nullptr;
}
INLINE double float32At(const uint8_t* block, uint64_t index) {
    float v;
    std::memcpy(&v, block + index * 4, 4);
    return v;
}
INLINE void setFloat32(uint8_t* block, uint64_t index, double v) {
    const float f = static_cast<float>(v);
    std::memcpy(block + index * 4, &f, 4);
}
// Item `index` of a packed list of floats or 32-bit floats, none null; false for anything else.
INLINE bool floatItem(const uint8_t* list, uint64_t index, double& v) {
    const uint8_t* pack = packOf(list, kStoreFloats);
    const bool wide = pack != nullptr;
    if (!wide) pack = float32sPack(list);
    if (pack == nullptr || index >= word<uint64_t>(pack + kPackCount)) return false;
    const uint8_t* const block = word<const uint8_t*>(pack + kPackBlock);
    v = wide ? word<double>(block + index * 8) : float32At(block, index);
    return true;
}
// fa = list's float item ic (or item K): a packed list of floats or 32-bit floats, none null,
// the item in range; anything else the VM's.
#define IDXF_B(c, a)                                                            \
    STENCIL(idxf_##a##_##c) {                                                   \
        const uint8_t* list = objectIn((*slotAt(base)), kTypeList);             \
        if (list == nullptr || !mayRead(list, base)) EXIT;                       \
        double v_;                                                              \
        if (!floatItem(list, static_cast<uint64_t>(i##c), v_)) EXIT;            \
        f##a = v_;                                                              \
        NEXT;                                                                   \
    }
#define IDXF_A(a, ...) I_B(IDXF_B, a)
F_W(IDXF_A, x)
#define IDXFK(a, ...)                                                           \
    STENCIL(idxfk_##a) {                                                        \
        const uint8_t* list = objectIn((*slotAt(base)), kTypeList);             \
        if (list == nullptr || !mayRead(list, base)) EXIT;                       \
        double v_;                                                              \
        if (!floatItem(list, static_cast<uint64_t>(ww_ki), v_)) EXIT;           \
        f##a = v_;                                                              \
        NEXT;                                                                   \
    }
F_W(IDXFK, x)

// ia = item ic of a whole number's list: a packed list of ints, none null, or bytes; the item in
// range. Which it was the region tells by the object, where it writes the item to its slot
// (storew: a byte from bytes, an int from a list).
// A List<byte>'s items, kept as a Bytes keeps them (one byte each, 2026-11-13): its pack, or null.
INLINE const uint8_t* bytesPack(const uint8_t* list) {
    const uint8_t* pack = packOf(list, kStoreNarrow);
    return pack != nullptr && pack[kPackNarrow] == kNarrowByte ? pack : nullptr;
}
// A List<int16>, List<int32>, List<uint16> or List<uint32>'s items (2026-11-18), two or four bytes
// each, read and set as ints are: its pack, and which (`narrow`), or null.
INLINE const uint8_t* wholesPack(const uint8_t* list, uint8_t& narrow) {
    const uint8_t* pack = packOf(list, kStoreNarrow);
    if (pack == nullptr) return nullptr;
    narrow = pack[kPackNarrow];
    return narrow >= kNarrowInt16 && narrow <= kNarrowUint32 ? pack : nullptr;
}
INLINE int64_t narrowRead(const uint8_t* block, uint64_t narrow, uint64_t index) {
    if (narrow == kNarrowUint16) {
        uint16_t v;
        std::memcpy(&v, block + index * 2, 2);
        return v;
    }
    if (narrow == kNarrowInt16) {
        int16_t v;
        std::memcpy(&v, block + index * 2, 2);
        return v;
    }
    if (narrow == kNarrowInt32) {
        int32_t v;
        std::memcpy(&v, block + index * 4, 4);
        return v;
    }
    uint32_t v;
    std::memcpy(&v, block + index * 4, 4);
    return v;
}
// An int set into such a list: false where it does not fit (the VM's, which says so).
INLINE bool narrowWrite(uint8_t* block, uint64_t narrow, uint64_t index, int64_t v) {
    if (narrow == kNarrowUint16 || narrow == kNarrowInt16) {
        if (narrow == kNarrowUint16 ? static_cast<uint64_t>(v) > 65535 : (v < -32768 || v > 32767)) return false;
        const uint16_t w = static_cast<uint16_t>(v);
        std::memcpy(block + index * 2, &w, 2);
        return true;
    }
    if (narrow == kNarrowInt32 ? (v < -2147483648LL || v > 2147483647) : static_cast<uint64_t>(v) > 4294967295ULL) return false;
    const uint32_t w = static_cast<uint32_t>(v);
    std::memcpy(block + index * 4, &w, 4);
    return true;
}
// Such a list's block, to change item `index`: its core's own, not frozen, the item in range.
INLINE uint8_t* wholesToChange(const Slot& s, int64_t index, Frame base, uint8_t& narrow) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0) return nullptr;
    const uint8_t* pack = wholesPack(o, narrow);
    if (pack == nullptr || static_cast<uint64_t>(index) >= word<uint64_t>(pack + kPackCount)) return nullptr;
    return word<uint8_t*>(pack + kPackBlock);
}
INLINE bool wholeItem(const Slot& s, int64_t index, Frame base, int64_t& out) {
    if (s.kind != kKindObj) return false;
    const uint8_t* o = s.p;
    if (!mayRead(o, base)) return false;
    if (o[kObjType] == kTypeBytes) {
        const uint8_t* first = word<const uint8_t*>(o + kBytesData);
        const uint8_t* end = word<const uint8_t*>(o + kBytesData + 8);
        if (static_cast<uint64_t>(index) >= static_cast<uint64_t>(end - first)) return false;
        out = first[index];
        return true;
    }
    if (o[kObjType] != kTypeList) return false;
    if (const uint8_t* bytes = bytesPack(o)) {
        if (static_cast<uint64_t>(index) >= word<uint64_t>(bytes + kPackCount)) return false;
        out = word<const uint8_t*>(bytes + kPackBlock)[index];
        return true;
    }
    const uint8_t* pack = packOf(o, kStoreInts);
    if (pack == nullptr) {
        // (After ints: a list of two- or four-byte whole numbers, 2026-11-18.)
        uint8_t narrow;
        const uint8_t* wholes = wholesPack(o, narrow);
        if (wholes == nullptr || static_cast<uint64_t>(index) >= word<uint64_t>(wholes + kPackCount)) return false;
        out = narrowRead(word<const uint8_t*>(wholes + kPackBlock), narrow, static_cast<uint64_t>(index));
        return true;
    }
    if (static_cast<uint64_t>(index) >= word<uint64_t>(pack + kPackCount)) return false;
    out = word<int64_t>(word<const uint8_t*>(pack + kPackBlock) + index * 8);
    return true;
}
#define IDXW_B(c, a)                                                            \
    STENCIL(idxw_##a##_##c) {                                                   \
        int64_t v;                                                              \
        if (!wholeItem((*slotAt(base)), i##c, base, v)) EXIT;                    \
        i##a = v;                                                               \
        NEXT;                                                                   \
    }
#define IDXW_A(a, ...) I_B(IDXW_B, a)
I_A(IDXW_A, x)
// One of Bytes' whole-number readers in place (0.9.50321, JadeProbe's `bytes.uint32(i)`): ia = the ww_ki & 15 bytes (2, 4 or 8) at ic, least
// significant first, signed where ww_ki & 16, as the VM's readNumber reads them. Anything but bytes, or a position they do not hold so
// many bytes at, the VM's call, which throws. Read on any core, as the VM's own call reads (bytes never change their size).
INLINE bool bytesWhole(const Slot& s, int64_t index, int64_t how, int64_t& out) {
    if (s.kind != kKindObj || s.p[kObjType] != kTypeBytes) return false;
    const uint8_t* const first = word<const uint8_t*>(s.p + kBytesData);
    const int64_t size = word<const uint8_t*>(s.p + kBytesData + 8) - first;
    const int64_t width = how & 15;
    if (index < 0 || index > size - width) return false;
    const uint8_t* const at = first + index;
    if (width == 2) out = (how & 16) != 0 ? static_cast<int64_t>(word<int16_t>(at)) : static_cast<int64_t>(word<uint16_t>(at));
    else if (width == 4) out = (how & 16) != 0 ? static_cast<int64_t>(word<int32_t>(at)) : static_cast<int64_t>(word<uint32_t>(at));
    else if (width == 8) out = word<int64_t>(at);
    else return false;
    return true;
}
#define RDBW_B(c, a)                                                            \
    STENCIL(rdbw_##a##_##c) {                                                   \
        int64_t v;                                                              \
        if (!bytesWhole((*slotAt(base)), i##c, ww_ki, v)) EXIT;                 \
        i##a = v;                                                               \
        NEXT;                                                                   \
    }
#define RDBW_A(a, ...) I_B(RDBW_B, a)
I_A(RDBW_A, x)
// One of Bytes' whole-number writers in place (0.10.00014, GIF's strings eight bytes at a time): the ww_ki & 15 bytes (2, 4 or 8) at ic = ia,
// least significant first, a signed number's where ww_ki & 16, as the VM's writeNumber writes them. Anything but bytes of its core's own, a
// position they do not hold so many bytes at, or a number that does not fit: the VM's call.
INLINE bool bytesPut(const Slot& s, int64_t index, int64_t how, int64_t v, Frame base) {
    if (s.kind != kKindObj || s.p[kObjType] != kTypeBytes || s.p[kObjCore] != ctxCore(base)) return false;
    uint8_t* const first = word<uint8_t*>(s.p + kBytesData);
    const int64_t size = word<const uint8_t*>(s.p + kBytesData + 8) - first;
    const int64_t width = how & 15;
    if (index < 0 || index > size - width) return false;
    uint8_t* const at = first + index;
    const bool sign = (how & 16) != 0;
    if (width == 2) {
        if (sign ? v != static_cast<int16_t>(v) : v != static_cast<uint16_t>(v)) return false;
        std::memcpy(at, &v, 2);
    } else if (width == 4) {
        if (sign ? v != static_cast<int32_t>(v) : v != static_cast<int64_t>(static_cast<uint32_t>(v))) return false;
        std::memcpy(at, &v, 4);
    } else if (width == 8) {
        std::memcpy(at, &v, 8);
    } else return false;
    return true;
}
#define WRBW_B(c, a)                                                            \
    STENCIL(wrbw_##a##_##c) {                                                   \
        if (!bytesPut((*slotAt(base)), i##c, ww_ki, i##a, base)) EXIT;          \
        NEXT;                                                                   \
    }
#define WRBW_A(a, ...) I_B(WRBW_B, a)
I_A(WRBW_A, x)
#define IDXWK(a, ...)                                                           \
    STENCIL(idxwk_##a) {                                                        \
        int64_t v;                                                              \
        if (!wholeItem((*slotAt(base)), ww_ki, base, v)) EXIT;                 \
        i##a = v;                                                               \
        NEXT;                                                                   \
    }
I_A(IDXWK, x)

// Item ic of a list (or bytes) in slot ww_slot set to a value, as the VM's SetIndex does at
// once: a float into a packed list of floats, none null; an int into a packed list of ints, or
// one from 0 to 255 into bytes; a byte into bytes. The object its core's own, a list not frozen,
// the item in range; anything else the VM's.
// Whether a packed list's items are ints, floats or bools (any of them null where it is nullable).
INLINE bool plainStore(const uint8_t* pack) {
    const uint8_t store = pack[kPackStore];
    return store == kStoreInts || store == kStoreFloats || store == kStoreBools;
}
INLINE uint8_t* listToChange(const Slot& s, int64_t index, uint8_t store, Frame base) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0) return nullptr;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);
    if (pack == nullptr || pack[kPackStore] != store || static_cast<uint64_t>(index) >= word<uint64_t>(pack + kPackCount)) return nullptr;
    // A list whose items may be null (2026-11-16): the item's bit cleared, as the VM's writeItem
    // does (the value is written next, by every caller).
    if (pack[kPackNullable] != 0) word<uint64_t*>(pack + kPackNulls)[index / 64] &= ~(uint64_t{1} << (index % 64));
    return word<uint8_t*>(pack + kPackBlock) + index * 8;
}
// Item ic of the list in slot ww_slot set to null (`ints[i] = null`, 2026-11-16): a packed list
// of ints, floats or bools that may hold null, its core's own, not frozen, the item in range;
// its bit set and its bytes zeroed, as the VM's writeItem does. Anything else the VM's.
#define SETNULLAT(c, ...)                                                       \
    STENCIL(setnullat_##c) {                                                    \
        const Slot& s = (*slotAt(base));                                        \
        if (s.kind != kKindObj) EXIT;                                           \
        const uint8_t* o = s.p;                                                 \
        if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0) EXIT; \
        const uint8_t* pack = word<const uint8_t*>(o + kListPack);              \
        if (pack == nullptr || !plainStore(pack) || pack[kPackNullable] == 0) EXIT; \
        const uint64_t index = static_cast<uint64_t>(i##c);                     \
        if (index >= word<uint64_t>(pack + kPackCount)) EXIT;                   \
        word<uint64_t*>(pack + kPackNulls)[index / 64] |= uint64_t{1} << (index % 64); \
        uint8_t* const at = word<uint8_t*>(pack + kPackBlock);                  \
        if (pack[kPackStore] == kStoreBools) at[index] = 0;                     \
        else std::memset(at + index * 8, 0, 8);                            \
        NEXT;                                                                   \
    }
I_A(SETNULLAT, x)
// A List<bool>'s item (2026-11-15: a Mask's pixels, a flood's marks): a packed list of bools, a
// byte each (0 or 1), none null, the item in range; to read (its core's or none's) or to change
// (its core's own, not frozen). Null where not: the VM's.
INLINE uint8_t* boolItem(const Slot& s, int64_t index, Frame base, bool change) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList) return nullptr;
    if (change ? (o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0) : !mayRead(o, base)) return nullptr;
    const uint8_t* pack = packOf(o, kStoreBools);
    if (pack == nullptr || static_cast<uint64_t>(index) >= word<uint64_t>(pack + kPackCount)) return nullptr;
    return word<uint8_t*>(pack + kPackBlock) + index;
}
// The flag register = item ic of a List<bool>; item ic = the flag register.
#define IDXBOOL(c, ...)                                                         \
    STENCIL(idxbool_##c) {                                                      \
        const uint8_t* at = boolItem((*slotAt(base)), i##c, base, false);        \
        if (at == nullptr) EXIT;                                                \
        i9 = *at != 0;                                                          \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(setbool_##c) {                                                      \
        uint8_t* at = boolItem((*slotAt(base)), i##c, base, true);               \
        if (at == nullptr) EXIT;                                                \
        *at = i9 != 0;                                                          \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hidxbool_##c) {                                                     \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        i9 = reinterpret_cast<const uint8_t*>(h[0])[i##c] != 0;                 \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetbool_##c) {                                                     \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[2]) EXIT;                          \
        reinterpret_cast<uint8_t*>(h[0])[i##c] = i9 != 0;                       \
        NEXT;                                                                   \
    }
I_A(IDXBOOL, x)
INLINE uint8_t* byteToChange(const Slot& s, int64_t index, Frame base) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] == kTypeList) {
        // A List<byte>: its core's own and not frozen, as a list to change is.
        if (o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0) return nullptr;
        const uint8_t* bytes = bytesPack(o);
        if (bytes == nullptr || static_cast<uint64_t>(index) >= word<uint64_t>(bytes + kPackCount)) return nullptr;
        return word<uint8_t*>(bytes + kPackBlock) + index;
    }
    if (o[kObjType] != kTypeBytes || o[kObjCore] != ctxCore(base)) return nullptr;
    uint8_t* first = word<uint8_t*>(o + kBytesData);
    const uint8_t* end = word<const uint8_t*>(o + kBytesData + 8);
    if (static_cast<uint64_t>(index) >= static_cast<uint64_t>(end - first)) return nullptr;
    return first + index;
}
// A List<float32>'s block, to change item `index`: its core's own, not frozen, none null, the item in range.
INLINE uint8_t* float32sToChange(const Slot& s, uint64_t index, Frame base) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0) return nullptr;
    const uint8_t* pack = float32sPack(o);
    return pack == nullptr || index >= word<uint64_t>(pack + kPackCount) ? nullptr : word<uint8_t*>(pack + kPackBlock);
}
#define SETF_B(c, v)                                                            \
    STENCIL(setf_##v##_##c) {                                                   \
        if (uint8_t* const block = float32sToChange((*slotAt(base)), static_cast<uint64_t>(i##c), base); block != nullptr) { \
            setFloat32(block, static_cast<uint64_t>(i##c), f##v);               \
            NEXT;                                                               \
        }                                                                       \
        uint8_t* at = listToChange((*slotAt(base)), i##c, kStoreFloats, base);   \
        if (at == nullptr) EXIT;                                                \
        { const double d_ = f##v; std::memcpy(at, &d_, 8); }                                              \
        NEXT;                                                                   \
    }
#define SETF_A(v, ...) I_B(SETF_B, v)
F_A(SETF_A, x)
#define SETW_B(c, v)                                                            \
    STENCIL(setwi_##v##_##c) {                                                  \
        const Slot& s = (*slotAt(base));                                        \
        if (s.kind == kKindObj && (s.p[kObjType] == kTypeBytes || (s.p[kObjType] == kTypeList && bytesPack(s.p) != nullptr))) { \
            uint8_t* at = byteToChange(s, i##c, base);                           \
            if (at == nullptr || static_cast<uint64_t>(i##v) > 255) EXIT;       \
            *at = static_cast<uint8_t>(i##v);                                   \
            NEXT;                                                               \
        }                                                                       \
        uint8_t* at = listToChange(s, i##c, kStoreInts, base);                   \
        if (at == nullptr) {                                                    \
            /* a list of two- or four-byte whole numbers: one that fits */      \
            uint8_t narrow;                                                     \
            uint8_t* block = wholesToChange(s, i##c, base, narrow);              \
            if (block == nullptr || !narrowWrite(block, narrow, static_cast<uint64_t>(i##c), i##v)) EXIT; \
            NEXT;                                                               \
        }                                                                       \
        std::memcpy(at, &i##v, 8);                                              \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(setwb_##v##_##c) {                                                  \
        uint8_t* at = byteToChange((*slotAt(base)), i##c, base);                 \
        if (at == nullptr) {                                                    \
            /* a byte into a list of ints: the int it is */                     \
            uint8_t* item = listToChange((*slotAt(base)), i##c, kStoreInts, base); \
            if (item == nullptr) {                                              \
                uint8_t narrow;                                                 \
                uint8_t* block = wholesToChange((*slotAt(base)), i##c, base, narrow); \
                if (block == nullptr || !narrowWrite(block, narrow, static_cast<uint64_t>(i##c), i##v)) EXIT; \
                NEXT;                                                           \
            }                                                                   \
            std::memcpy(item, &i##v, 8);                                   \
            NEXT;                                                               \
        }                                                                       \
        *at = static_cast<uint8_t>(i##v);                                       \
        NEXT;                                                                   \
    }
#define SETW_A(v, ...) I_B(SETW_B, v)
I_A(SETW_A, x)

// ia (or fa) = a field of item ic of a list of a value type's items, in slot ww_slot, read where
// it is (`items[i].x`, M9.5 B1): the list's items of the class ww_ki, none null, the item in
// range, the field ww_slot2 bytes into it; a byte (idxpb), an int (idxpi) or a float (idxpf).
// Anything else the VM's.
INLINE const uint8_t* itemField(const Slot& s, int64_t index, Frame base) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || !mayRead(o, base)) return nullptr;
    const uint8_t* pack = packOf(o, kStoreItems);
    if (pack == nullptr || word<int64_t>(pack + kPackItemClass) != ww_ki) return nullptr;
    if (static_cast<uint64_t>(index) >= word<uint64_t>(pack + kPackCount)) return nullptr;
    return word<const uint8_t*>(pack + kPackBlock) + index * static_cast<int64_t>(word<uint32_t>(pack + kPackWidth)) + ww_slot2;
}
#define IDXP_B(c, a)                                                            \
    STENCIL(idxpb_##a##_##c) {                                                  \
        const uint8_t* at = itemField((*slotAt(base)), i##c, base);              \
        if (at == nullptr) EXIT;                                                \
        i##a = *at;                                                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(idxpi_##a##_##c) {                                                  \
        const uint8_t* at = itemField((*slotAt(base)), i##c, base);              \
        if (at == nullptr) EXIT;                                                \
        i##a = word<int64_t>(at);                                               \
        NEXT;                                                                   \
    }
#define IDXP_A(a, ...) I_B(IDXP_B, a)
I_A(IDXP_A, x)
#define IDXPF_B(c, a)                                                           \
    STENCIL(idxpf_##a##_##c) {                                                  \
        const uint8_t* at = itemField((*slotAt(base)), i##c, base);              \
        if (at == nullptr) EXIT;                                                \
        f##a = word<double>(at);                                                \
        NEXT;                                                                   \
    }
#define IDXPF_A(a, ...) I_B(IDXPF_B, a)
F_W(IDXPF_A, x)
// (A float32 field, 0.9.50381: its four bytes, as the float it is.)
#define IDXPS_B(c, a)                                                           \
    STENCIL(idxps_##a##_##c) {                                                  \
        const uint8_t* at = itemField((*slotAt(base)), i##c, base);              \
        if (at == nullptr) EXIT;                                                \
        f##a = word<float>(at);                                                 \
        NEXT;                                                                   \
    }
#define IDXPS_A(a, ...) I_B(IDXPS_B, a)
F_W(IDXPS_A, x)

// The field of an item written (itms*, 0.9.50381: `items[i] = V3(..)`, its fields in registers, each set where it goes; a value of
// numbers alone, all of them set one after another): the list as setitem asks, the field ww_slot2 bytes into item ic.
INLINE uint8_t* itemFieldToSet(const Slot& s, int64_t index, Frame base) {
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList || s.p[kObjCore] != ctxCore(base) || s.p[kObjFrozen] != 0 || s.p == ctxBand(base)) return nullptr;
    const uint8_t* const pack = packOf(s.p, kStoreItems);
    if (pack == nullptr || word<int64_t>(pack + kPackItemClass) != ww_ki || word<const void*>(pack + kPackItemType) != nullptr ||
        word<uint32_t>(pack + kPackTypeSlot) != 0 || static_cast<uint64_t>(index) >= word<uint64_t>(pack + kPackCount))
        return nullptr;
    return word<uint8_t*>(pack + kPackBlock) + index * static_cast<int64_t>(word<uint32_t>(pack + kPackWidth)) + ww_slot2;
}
#define ITMS_B(c, a)                                                            \
    STENCIL(itmsb_##a##_##c) {                                                  \
        uint8_t* const at = itemFieldToSet((*slotAt(base)), i##c, base);        \
        if (at == nullptr) EXIT;                                                \
        *at = static_cast<uint8_t>(i##a);                                       \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(itmsi_##a##_##c) {                                                  \
        uint8_t* const at = itemFieldToSet((*slotAt(base)), i##c, base);        \
        if (at == nullptr) EXIT;                                                \
        { const int64_t v_ = i##a; std::memcpy(at, &v_, 8); }                   \
        NEXT;                                                                   \
    }
#define ITMS_A(a, ...) I_B(ITMS_B, a)
I_A(ITMS_A, x)
#define ITMSF_B(c, a)                                                           \
    STENCIL(itmsf_##a##_##c) {                                                  \
        uint8_t* const at = itemFieldToSet((*slotAt(base)), i##c, base);        \
        if (at == nullptr) EXIT;                                                \
        { const double v_ = f##a; std::memcpy(at, &v_, 8); }                    \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(itmss_##a##_##c) {                                                  \
        uint8_t* const at = itemFieldToSet((*slotAt(base)), i##c, base);        \
        if (at == nullptr) EXIT;                                                \
        { const float v_ = static_cast<float>(f##a); std::memcpy(at, &v_, 4); } \
        NEXT;                                                                   \
    }
#define ITMSF_A(a, ...) I_B(ITMSF_B, a)
F_W(ITMSF_A, x)

// Slot ww_slot2 = a Ref to item ic of the list of a value type's items in slot ww_slot, none
// null, the item in range: the item where it is, as GetIndexRef gives it. Anything else the VM's.
// A value written as two words, its kind and the rest first and its payload after, and read back
// the same way: what the processor hands on from a store to a load of the same place and size,
// where a load of part of one 16-byte store waits for the store to reach the cache.
INLINE void putValue(Slot* at, uint64_t head, uint64_t payload) {
    uint8_t* const p = reinterpret_cast<uint8_t*>(at);
    std::memcpy(p, &head, 8);
    std::atomic_signal_fence(std::memory_order_seq_cst);
    std::memcpy(p + 8, &payload, 8);
}
// A 16-byte value the compiler may not take for a constant: made in a register where it is used.
// A constant would be read from the stencil's data (`pand (%rip)`), which a copied stencil does
// not keep on a 16-byte boundary, as an SSE instruction's memory operand must be.
INLINE __m128i made128(__m128i v) { return v; }
// n bytes moved forward from x to o (a loop template's items moved at once). Where it is more
// than the caches would keep (1 MB on) and the two do not overlap, the stores go past the cache
// (non-temporal), 64 bytes at a time: the place written is not read into the cache first, a
// third of the memory's traffic saved (2026-11-15: a picture's copy, 48 MB in 3.8 ms by rep
// movsb). Otherwise rep movsb, as the steps would go.
INLINE void moveBytes(uint8_t* o, const uint8_t* x, uint64_t n) {
    if (n >= (1u << 20) && (o + n <= x || x + n <= o)) {
        uint64_t head = (64 - (reinterpret_cast<uintptr_t>(o) & 63)) & 63;
        n -= head;
        forwardCopy(o, x, head);
        o += head, x += head;
        for (; n >= 64; n -= 64, o += 64, x += 64) {
            const __m128i a = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x));
            const __m128i b = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x + 16));
            const __m128i c = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x + 32));
            const __m128i d = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x + 48));
            _mm_stream_si128(reinterpret_cast<__m128i*>(o), a);
            _mm_stream_si128(reinterpret_cast<__m128i*>(o + 16), b);
            _mm_stream_si128(reinterpret_cast<__m128i*>(o + 32), c);
            _mm_stream_si128(reinterpret_cast<__m128i*>(o + 48), d);
        }
        _mm_sfence();
    }
    forwardCopy(o, x, n);
}
INLINE const uint8_t* itemsList(const Slot& s, Frame base) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || !mayRead(o, base)) return nullptr;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);
    return pack != nullptr && pack[kPackStore] == kStoreItems ? o : nullptr;
}
// Whether item `index` of a packed list is null: where it may be, its bit set (2026-11-16).
INLINE bool nullItem(const uint8_t* pack, uint64_t index) {
    return pack[kPackNullable] != 0 && (word<const uint64_t*>(pack + kPackNulls)[index / 64] >> (index % 64) & 1) != 0;
}
// (The list's items may be null: null for a null item, as the VM's GetIndexRef gives it.)
#define IREF(c, ...)                                                            \
    STENCIL(iref_##c) {                                                         \
        const uint8_t* list = itemsList((*slotAt(base)), base);                  \
        if (list == nullptr) EXIT;                                              \
        const uint8_t* pack = word<const uint8_t*>(list + kListPack);           \
        if (static_cast<uint64_t>(i##c) >= word<uint64_t>(pack + kPackCount)) EXIT; \
        if (nullItem(pack, static_cast<uint64_t>(i##c))) {                      \
            storeSlot(&(*slot2At(base)), 0, kKindNull, 0);                      \
            NEXT;                                                               \
        }                                                                       \
        putValue(&(*slot2At(base)), kKindRef | static_cast<uint64_t>(i##c) << 32, reinterpret_cast<uint64_t>(list)); \
        NEXT;                                                                   \
    }
I_A(IREF, x)
// Slot (ww_slot2 >> 8 & 0xFFFFFF) = a copy of item ic of the list in slot ww_slot, a value kept
// in the value itself (a Color): the list's items of the class ww_ki, kept with no type of their
// own, none null, the item in range; the item's first (ww_slot2 & 0xFF) bytes, and the type's
// number (ww_slot2 >> 32). Anything else the VM's.
#define IDXSM(c, ...)                                                           \
    STENCIL(idxsm_##c) {                                                        \
        const uint8_t* list = itemsList((*slotAt(base)), base);                  \
        if (list == nullptr) EXIT;                                              \
        const uint8_t* pack = word<const uint8_t*>(list + kListPack);           \
        if (word<int64_t>(pack + kPackItemClass) != ww_ki || word<const void*>(pack + kPackItemType) != nullptr || \
            word<uint32_t>(pack + kPackTypeSlot) != 0 || static_cast<uint64_t>(i##c) >= word<uint64_t>(pack + kPackCount)) \
            EXIT;                                                               \
        const uint64_t what = static_cast<uint64_t>(ww_slot2);                \
        if (nullItem(pack, static_cast<uint64_t>(i##c))) { /* null: the VM's read too */ \
            storeSlot(base, static_cast<int64_t>((what >> 8) & 0xFFFFFF), kKindNull, 0); \
            NEXT;                                                               \
        }                                                                       \
        const uint32_t size = static_cast<uint32_t>(what & 0xFF), id = static_cast<uint32_t>(what >> 32); \
        const uint8_t* from = word<const uint8_t*>(pack + kPackBlock) + i##c *static_cast<int64_t>(word<uint32_t>(pack + kPackWidth)); \
        uint64_t bits = 0;                                                      \
        for (uint32_t k = 0; k < size; k++) bits |= static_cast<uint64_t>(from[k]) << (8 * k); \
        putValue(&base[(what >> 8) & 0xFFFFFF], kKindSmall | static_cast<uint64_t>(id) << 32, bits); \
        NEXT;                                                                   \
    }
I_A(IDXSM, x)
// Slot ww_slot2 = global ww_ki, as the VM reads it (B3); one not worked out yet the VM's.
STENCIL(getg) {
    const Slot* g = reinterpret_cast<const Slot*>(ctx->globals) + ww_ki;
    if (g->kind == kKindUndefined) EXIT;
    std::memcpy(&(*slot2At(base)), g, sizeof(Slot));
    NEXT;
}
// Global ww_ki = slot ww_slot, an int, a float or a bool, where the global holds one of the same kind, on core 0, as the
// VM's SET_GLOBAL writes it (2026-12-07; its declared type one that takes any of the kind, seen as the region was made).
STENCIL(setg) {
    Slot* g = reinterpret_cast<Slot*>(const_cast<uint8_t*>(reinterpret_cast<const uint8_t*>(ctx->globals))) + ww_ki;
    const Slot& v = (*slotAt(base));
    if (ctxCore(base) != 0 || v.kind != g->kind || (v.kind != kKindInt && v.kind != kKindFloat && v.kind != kKindBool)) EXIT;
    std::memcpy(g, &v, sizeof(Slot));
    NEXT;
}
// Making a value of a value type kept in the value itself, from its header's byte fields (B3:
// `Color(r, g, b, a)`): ia |= the byte in ic, ww_ki bits up; then slot (ww_slot2 &
// 0xFFFFFFFF) = a value of the type numbered (ww_slot2 >> 32) holding ia, where slot ww_slot
// holds the class ww_ki (what is called); anything else the VM's.
#define PACKB_B(c, a) STENCIL(packb_##a##_##c) { i##a |= (static_cast<uint64_t>(i##c) & 0xFF) << ww_ki; NEXT; }
#define PACKB_A(a, ...) I_B(PACKB_B, a)
I_A(PACKB_A, x)
#define MKSM(a, ...)                                                            \
    STENCIL(mksm_##a) {                                                         \
        const Slot& f = (*slotAt(base));                                        \
        if (f.kind != kKindObj || reinterpret_cast<int64_t>(f.p) != ww_ki) EXIT; \
        const uint64_t what = static_cast<uint64_t>(ww_slot2);                \
        putValue(&base[what & 0xFFFFFFFF], kKindSmall | (what >> 32) << 32, static_cast<uint64_t>(i##a)); \
        NEXT;                                                                   \
    }
I_A(MKSM, x)
// Its two halves (0.10.00014): whether slot ww_slot holds the class ww_ki, and a value kept in itself put in a slot, which never leaves.
STENCIL(chkcl) {
    const Slot& f = (*slotAt(base));
    if (f.kind != kKindObj || reinterpret_cast<int64_t>(f.p) != ww_ki) EXIT;
    NEXT;
}
#define PUTSM(a, ...)                                                           \
    STENCIL(putsm_##a) {                                                        \
        const uint64_t what = static_cast<uint64_t>(ww_slot2);                  \
        putValue(&base[what & 0xFFFFFFFF], kKindSmall | (what >> 32) << 32, static_cast<uint64_t>(i##a)); \
        NEXT;                                                                   \
    }
I_A(PUTSM, x)
// Making a value of a value type in a box (2026-11-15: `Rect(x, y, w, h)`, its fields ints,
// floats or bytes, made from its header alone): where slot ww_slot holds the class ww_ki (what is
// called), the box made by the VM (ctx->shared->makeBox, its bytes zero; null where a collection is due,
// and then the VM makes the call), and slot ww_slot2 = it. Its fields are written next (boxi,
// boxf, boxb), which nothing between reads.
STENCIL(mkbox) {
    // (No slot, 0.9.50381: a copy of a list's item, no class called.)
    if (base.g->slot >= 0) {
        const Slot& f = (*slotAt(base));
        if (f.kind != kKindObj || reinterpret_cast<int64_t>(f.p) != ww_ki) EXIT;
    }
    void* const box = ctx->shared->makeBox(ctx->vm, reinterpret_cast<const void*>(ww_ki));
    if (box == nullptr) EXIT;
    putValue(&(*slot2At(base)), kKindObj, reinterpret_cast<uint64_t>(box));
    NEXT;
}
// Where the frame's place for its result, the Value d, may take a value of the class ww_ki (as the VM's makeFromHeader
// writes one there): a Ref, none deep, to a list's item of the class, not null, with no type kept beside it, that this
// core may change (its own list, not frozen, or the band lent to it); or to a frame's place, empty (then given the
// class, as the VM gives it) or holding the class, the value no larger than a place (ww_ret). Null where not.
INLINE uint8_t* destinationBytes(const Slot& d, Frame base) {
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&d));
    if ((head & 0xFFFFFFFF) != kKindRef) return nullptr;
    uint8_t* const o = const_cast<uint8_t*>(d.p);
    if (o[kObjType] == kTypePlaces) {
        if (head != kKindRef || ww_ret > 64) return nullptr;
        const int64_t had = word<int64_t>(o + kPlaceClass);
        if (had != 0 && had != ww_ki) return nullptr;
        const int64_t cls = ww_ki, none = 0;
        std::memcpy(o + kPlaceClass, &cls, 8);
        std::memcpy(o + kPlaceType, &none, 8);
        return o + kPlaceData;
    }
    if (o[kObjType] != kTypeList || o[kObjFrozen] != 0) return nullptr;
    const uint64_t index = head >> 32;
    if (o[kObjCore] != ctxCore(base) && !bandItem(o, index, base)) return nullptr;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);
    if (pack == nullptr || pack[kPackStore] != kStoreItems || word<int64_t>(pack + kPackItemClass) != ww_ki || word<uint32_t>(pack + kPackTypeSlot) != 0)
        return nullptr;
    if (index >= word<uint64_t>(pack + kPackCount) || nullItem(pack, index)) return nullptr;
    return word<uint8_t*>(pack + kPackBlock) + index * word<uint32_t>(pack + kPackWidth);
}
// Making a value of a value type where the place given for the function's result is (0.9.5234: WITH_FRAME_DESTINATION
// left out of native code, `return Ball(nx, ny, ndx, ndy, radius)` made in the list's item replaceAll gives, as the
// VM makes it; in a box, Ball.moved took twice as long): where slot ww_slot holds the class ww_ki, slot ww_slot2 = a
// Ref to that place where it may take it (destinationBytes), else a box made as mkbox makes one. Its fields are
// written next (dsti, dstf, dstb), which nothing between reads.
STENCIL(mkdest) {
    const Slot& f = (*slotAt(base));
    if (f.kind != kKindObj || reinterpret_cast<int64_t>(f.p) != ww_ki) EXIT;
    // (Its frame's destination as the region was entered, or the one its caller passed on: RegionContext::dest; the VM asked
    // where neither is known.)
    const Slot* const d = ctx->dest != nullptr ? static_cast<const Slot*>(ctx->dest) : static_cast<const Slot*>(ctx->shared->destination(ctx->vm, base.s));
    if (d != nullptr && destinationBytes(*d, base) != nullptr) {
        std::memcpy(&(*slot2At(base)), d, sizeof(Slot));
        NEXT;
    }
    void* const box = ctx->shared->makeBox(ctx->vm, reinterpret_cast<const void*>(ww_ki));
    if (box == nullptr) EXIT;
    putValue(&(*slot2At(base)), kKindObj, reinterpret_cast<uint64_t>(box));
    NEXT;
}
// A field kept inside the object in slot ww_slot (an inline value, 0.9.50277) given the value in slot ww_slot2, as the VM's quick way
// writes it (RegionShared::setInline; ww_ki the place's cache); where the VM is to write it, its.
STENCIL(setinl) {
    if (!ctx->shared->setInline(ctx->vm, &(*slotAt(base)), reinterpret_cast<const void*>(ww_ki), &(*slot2At(base)))) EXIT;
    NEXT;
}
// R_GET_PATH (0.9.50277): the field of a value kept inside the object (or a Ref) in slot ww_slot read into slot ww_slot2, as the VM's quick
// way reads it (RegionShared::readPath; ww_ki the place's cache); where the VM is to read it, its.
STENCIL(getinl) {
    if (!ctx->shared->readInline(ctx->vm, &(*slotAt(base)), reinterpret_cast<const void*>(ww_ki), &(*slot2At(base)))) EXIT;
    NEXT;
}
STENCIL(getpath) {
    if (!ctx->shared->readPath(ctx->vm, &(*slotAt(base)), reinterpret_cast<const void*>(ww_ki), &(*slot2At(base)))) EXIT;
    NEXT;
}
// A field of another value type of the value made in slot ww_slot (0.9.50277): the value in slot ww_slot2 copied in by the VM's code
// (RegionShared::writeField; ww_ki the ValueField, ww_ret the class); where the VM is to make it, its.
STENCIL(dstv) {
    if (!ctx->shared->writeField(ctx->vm, &(*slotAt(base)), reinterpret_cast<const void*>(ww_ki), reinterpret_cast<const void*>(ww_ret), &(*slot2At(base)))) EXIT;
    NEXT;
}
// The bytes of the value mkdest just made in slot ww_slot: in its box, or where its Ref says (checked by mkdest).
INLINE uint8_t* madeBytes(const Slot& s) {
    uint8_t* const o = const_cast<uint8_t*>(s.p);
    if (s.kind == kKindObj) return o + kValueData;
    if (o[kObjType] == kTypePlaces) return o + kPlaceData;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);
    return word<uint8_t*>(pack + kPackBlock) + (word<uint64_t>(reinterpret_cast<const uint8_t*>(&s)) >> 32) * word<uint32_t>(pack + kPackWidth);
}
#define DSTI(a, ...)                                                            \
    STENCIL(dsti_##a) {                                                         \
        { const int64_t v_ = i##a; std::memcpy(madeBytes(*slotAt(base)) + ww_ki, &v_, 8); } \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(dstb_##a) {                                                         \
        madeBytes(*slotAt(base))[ww_ki] = static_cast<uint8_t>(i##a);           \
        NEXT;                                                                   \
    }
I_A(DSTI, x)
#define DSTF(a, ...)                                                            \
    STENCIL(dstf_##a) {                                                         \
        { const double d_ = f##a; std::memcpy(madeBytes(*slotAt(base)) + ww_ki, &d_, 8); } \
        NEXT;                                                                   \
    }
F_A(DSTF, x)
#define DSTS(a, ...)                                                            \
    STENCIL(dsts_##a) {                                                         \
        { const float d_ = static_cast<float>(f##a); std::memcpy(madeBytes(*slotAt(base)) + ww_ki, &d_, 4); } \
        NEXT;                                                                   \
    }
F_A(DSTS, x)
// Making an object of a class (emitter plan part 8): where slot ww_slot holds the class of the plan ww_ki
// (what is called), the object made by the VM (ctx->shared->makeObject; null where a collection is due, and then
// the VM makes the call), and slot ww_slot2 = it. The fields its arguments give are written next (boxi,
// boxf), which nothing between reads.
STENCIL(mkobj) {
    const Slot& f = (*slotAt(base));
    if (f.kind != kKindObj || f.p != *reinterpret_cast<uint8_t* const*>(ww_ki)) EXIT;
    void* const made = ctx->shared->makeObject(ctx->vm, reinterpret_cast<const void*>(ww_ki));
    if (made == nullptr) EXIT;
    putValue(&(*slot2At(base)), kKindObj, reinterpret_cast<uint64_t>(made));
    NEXT;
}
// An object the region kept in registers, made where it leaves (emitter plan part 8): slot ww_slot = an
// object of the plan ww_ki, made whether a collection is due or not (the plan's lowest bit, given to the
// VM's maker), its fields written next. Memory that cannot be had ends the program, as nothing can be left here.
STENCIL(mkobjat) {
    void* const made = ctx->shared->makeObject(ctx->vm, reinterpret_cast<const void*>(ww_ki | 1));
    if (made == nullptr) std::abort();
    putValue(&(*slotAt(base)), kKindObj, reinterpret_cast<uint64_t>(made));
    NEXT;
}
// A value of a value type the region kept in registers, made where it leaves (0.9.50277, ssa_objects.cpp's value making): slot ww_slot =
// a box of the class ww_ki, made whether a collection is due or not (the lowest bit, given to the VM's maker), its fields written next
// (boxi, boxf, boxb). Memory that cannot be had ends the program, as nothing can be left here.
STENCIL(mkvalat) {
    void* const box = ctx->shared->makeBox(ctx->vm, reinterpret_cast<const void*>(ww_ki | 1));
    if (box == nullptr) std::abort();
    putValue(&(*slotAt(base)), kKindObj, reinterpret_cast<uint64_t>(box));
    NEXT;
}
// The same for a variable (0.9.50408): made in its place of the frame, ww_ret, as SET_PLACE leaves it there, slot ww_slot a Ref to it, its
// fields written next as a box's (the place laid out as a box is); in a box where the frame was given no places.
STENCIL(plcat) {
    const int64_t cls = ww_ki;
    if (ctx->places == nullptr) {
        void* const box = ctx->shared->makeBox(ctx->vm, reinterpret_cast<const void*>(cls | 1));
        if (box == nullptr) std::abort();
        putValue(&(*slotAt(base)), kKindObj, reinterpret_cast<uint64_t>(box));
        NEXT;
    }
    uint8_t* const place = ctx->places - ww_ret * kPlaceStride;
    std::memcpy(place + kPlaceClass, &cls, 8);
    std::memset(place + kPlaceType, 0, 8);
    std::memset(place + kPlaceData, 0, kPlaceBytes);
    putValue(&(*slotAt(base)), kKindRef, reinterpret_cast<uint64_t>(place));
    NEXT;
}
static_assert(kPlaceData == kValueData);
// The same, made in the code where it can be (emitter plan part 11, steps_x64.cpp's mkobjq): here the VM's maker.
STENCIL(mkobjq) {
    void* const made = ctx->shared->makeObject(ctx->vm, reinterpret_cast<const void*>(ww_ki | 1));
    if (made == nullptr) std::abort();
    putValue(&(*slotAt(base)), kKindObj, reinterpret_cast<uint64_t>(made));
    NEXT;
}
// Slot ww_slot's value one the field ww_ki (an ObjectPlan::Argument) may be given, else the VM's.
STENCIL(fitsv) {
    if (!ctx->shared->fitsField(ctx->vm, reinterpret_cast<const void*>(ww_ki), &(*slotAt(base)))) EXIT;
    NEXT;
}
// A value of a value type copied into the object a region made in slot ww_slot (0.9.50277): the field ww_ki (an ObjectPlan::Argument
// with `inlined`), the value kept in cell ww_slot2 (fitsv took it).
STENCIL(boxiv) {
    ctx->shared->writeInline(ctx->vm, &(*slotAt(base)), reinterpret_cast<const void*>(ww_ki), &ctx->kept[2 * ww_slot2]);
    NEXT;
}
// ITER_INIT (0.9.50277): slot ww_slot's list, string or bytes made an iterator over it there (RegionShared::iterInit); else the VM's.
STENCIL(iterinit) {
    if (!ctx->shared->iterInit(ctx->vm, &(*slotAt(base)))) EXIT;
    NEXT;
}
// BUILD_LIST 0 with its TAG_COLLECTION (0.9.50277): an empty list of the type ww_ki (an ObjTypeInfo) made in slot ww_slot
// (RegionShared::makeList); else the VM's.
STENCIL(mklistt) {
    if (!ctx->shared->makeList(ctx->vm, &(*slotAt(base)), reinterpret_cast<const void*>(ww_ki))) EXIT;
    NEXT;
}
// BUILD_LIST of ww_slot2 items, those in the slots from ww_slot on, with its TAG_COLLECTION (0.9.50277): slot ww_slot = the list, typed as
// the ObjTypeInfo at ww_ki (RegionShared::makeListOf).
STENCIL(mklistn) {
    if (!ctx->shared->makeListOf(ctx->vm, &(*slotAt(base)), reinterpret_cast<const void*>(ww_ki), &(*slotAt(base)), ww_slot2)) EXIT;
    NEXT;
}
// `a + b` of a list (0.9.50277): slot ww_ki = the list in slot ww_slot + the value in slot ww_slot2, as the VM's + (RegionShared::listPlus);
// anything else (no list on the left) a miss, the VM's.
STENCIL(listplus) {
    const Slot& a = (*slotAt(base));
    if (a.kind != kKindObj || a.p[kObjType] != kTypeList) EXIT;
    Slot made;
    if (!ctx->shared->listPlus(ctx->vm, &a, &(*slot2At(base)), &made)) EXIT;
    std::memcpy(&base[ww_ki], &made, sizeof(Slot));
    NEXT;
}
// The region left here now and then, each ww_ki-th time any is asked (WW_NATIVE_LEAVE, emitter plan part 8.4:
// put before each step that may leave where it cannot do its part, so that each way out is taken).
STENCIL(leavenow) {
    // (Which times, scrambled: in step with a loop it would be the same way out each time round.)
    static std::atomic<uint32_t> asked{0};
    uint32_t h = asked.fetch_add(1, std::memory_order_relaxed) * 2654435761u;
    h ^= h >> 15;
    h *= 2246822519u;
    h ^= h >> 13;
    if (h % static_cast<uint32_t>(ww_ki) == 0) EXIT;
    NEXT;
}
// The object the function runs on (slot 0) an object of the class ww_ki, or a value of it in a
// box, and no key gone into or out of any Table since the region was made (*ctx->shared->keys ==
// ww_ret): a bare name found then to be no member of it is still none, and is the global
// (INVOKE_IMPLICIT, 2026-11-15). Anything else the VM's.
STENCIL(nomember) {
    const Slot& self = base[0];
    if (self.kind != kKindObj || (self.p[kObjType] != kTypeInstance && self.p[kObjType] != kTypeValue) ||
        word<int64_t>(self.p + kInstClass) != ww_ki || *ctx->shared->keys != static_cast<uint64_t>(ww_ret))
        EXIT;
    NEXT;
}
// The same made in the frame's place ww_ret, for a variable (WithPlace before the call, `val r =
// Rect(...)`): the place given the class and no type, its bytes zero, and slot ww_slot2 = a Ref
// to it, as the VM makes it there; the frame given no places, the VM's. Its fields are written
// next as a box's (the place laid out as a box is).
STENCIL(mkplace) {
    const Slot& f = (*slotAt(base));
    if (f.kind != kKindObj || reinterpret_cast<int64_t>(f.p) != ww_ki || ctx->places == nullptr) EXIT;
    uint8_t* const place = ctx->places - ww_ret * kPlaceStride;
    const int64_t cls = ww_ki;
    std::memcpy(place + kPlaceClass, &cls, 8);
    std::memset(place + kPlaceType, 0, 8);
    std::memset(place + kPlaceData, 0, kPlaceBytes);
    putValue(&(*slot2At(base)), kKindRef, reinterpret_cast<uint64_t>(place));
    NEXT;
}
// A variable given a value the region keeps in registers (0.9.50277, ssa_objects.cpp: `val m = b.moved(..)`, setplacev's copy):
// the frame's place ww_ret given the class ww_ki and no type, its bytes zero, and slot ww_slot = a Ref to it, its fields written
// next (dsti, dstf, dstb); the frame given no places, the VM's.
STENCIL(plcmk) {
    if (ctx->places == nullptr) EXIT;
    uint8_t* const place = ctx->places - ww_ret * kPlaceStride;
    const int64_t cls = ww_ki;
    std::memcpy(place + kPlaceClass, &cls, 8);
    std::memset(place + kPlaceType, 0, 8);
    std::memset(place + kPlaceData, 0, kPlaceBytes);
    putValue(&(*slotAt(base)), kKindRef, reinterpret_cast<uint64_t>(place));
    NEXT;
}
// A variable given a value made in a place (SetPlace after mkplace's call): the value in the
// place slot ww_slot2 refers to copied into the frame's place ww_ret (its class, its type and
// its bytes; the same place, nothing), and slot ww_slot = a Ref to that place, as the VM's
// setPlace does it. The value is made in another place where the variable may be read as it
// is made (`p = Point(p.y, p.x)`).
STENCIL(setplace) {
    uint8_t* const to = ctx->places - ww_ret * kPlaceStride;
    const uint8_t* const from = (*slot2At(base)).p;
    if (from != to) {
        std::memcpy(to + kPlaceClass, from + kPlaceClass, 16);
        std::memcpy(to + kPlaceData, from + kPlaceData, kPlaceBytes);
    }
    putValue(&(*slotAt(base)), kKindRef, reinterpret_cast<uint64_t>(to));
    NEXT;
}
// A variable given an item of a list where it is (SET_PLACE after GetIndexRef: `val c =
// colors[i]` of a List<Color?>, 2026-11-16), as the VM's setPlace does: the value in slot
// ww_slot2 a Ref, none deep, to an item of a list of a value type's items with no type of their
// own, at most a place's bytes each: the item copied into the frame's place ww_ret, its class the
// list's items', its type as refType gives it, and slot ww_slot = a Ref to the place. Null or a Small value, or a frame with no places: slot ww_slot = the value. Anything
// else the VM's.
STENCIL(setplaceref) {
    const Slot& v = (*slot2At(base));
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v));
    const uint8_t kind = static_cast<uint8_t>(head & 0xFF);
    if (kind == kKindNull || kind == kKindSmall || (kind == kKindRef && ctx->places == nullptr)) {
        std::memcpy(&(*slotAt(base)), &v, sizeof(Slot));
        NEXT;
    }
    if ((head & 0xFFFFFFFF) != kKindRef) EXIT;
    const uint8_t* o = v.p;
    if (o[kObjType] != kTypeList || !mayRead(o, base)) EXIT;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);
    if (pack == nullptr || pack[kPackStore] != kStoreItems || word<const void*>(pack + kPackItemType) != nullptr ||
        word<uint32_t>(pack + kPackTypeSlot) != 0)
        EXIT;
    const uint64_t index = head >> 32;
    const uint32_t width = word<uint32_t>(pack + kPackWidth);
    if (index >= word<uint64_t>(pack + kPackCount) || nullItem(pack, index) || width > kPlaceBytes) EXIT;
    uint8_t* const to = ctx->places - ww_ret * kPlaceStride;
    const uint8_t* const from = word<const uint8_t*>(pack + kPackBlock) + index * width;
    for (uint32_t k = 0; k < width; k++) to[kPlaceData + k] = from[k];
    const int64_t cls = word<int64_t>(pack + kPackItemClass);
    std::memcpy(to + kPlaceClass, &cls, 8);
    // Its type, as refType gives it: what the list was made to hold, where that is of the items' class.
    uint64_t type = 0;
    if (const uint8_t* const made = word<const uint8_t*>(o + kListType)) {
        const uint8_t* const first = word<const uint8_t*>(made + kTypeInfoArgs);
        const uint8_t* const end = word<const uint8_t*>(made + kTypeInfoArgs + 8);
        if (end - first == 8) {
            const uint8_t* const arg = word<const uint8_t*>(first);
            if (word<int64_t>(arg + kTypeInfoCls) == cls) type = reinterpret_cast<uint64_t>(arg);
        }
    }
    std::memcpy(to + kPlaceType, &type, 8);
    putValue(&(*slotAt(base)), kKindRef, reinterpret_cast<uint64_t>(to));
    NEXT;
}
// A variable given what a call native code made gave back, given no place (SET_PLACE after WITH_PLACE and the call, 0.9.50277:
// jade_layout's `val p = cell.component.prefSize()`): the value in slot ww_slot2 copied into the frame's place ww_ret and slot
// ww_slot a Ref to it, as the VM's setPlace does (RegionShared::setPlace); the frame given no places, or what the VM is to do
// (an item no longer in its list), the VM's.
STENCIL(setplacev) {
    if (ctx->places == nullptr) EXIT;
    uint8_t* const to = ctx->places - ww_ret * kPlaceStride;
    if (!ctx->shared->setPlace(ctx->vm, &(*slot2At(base)), &(*slotAt(base)), to)) EXIT;
    NEXT;
}
// A call of a class's static that is C++ (0.9.50277: `__text.width(handle, s)` in TextFont.width): made by the VM's code
// (RegionShared::callNative; ww_ret its NativeStaticCall, slot 0 the frame's first), its result in its slot; where the VM is to make it, its.
STENCIL(callnat) {
    if (!ctx->shared->callNative(ctx->vm, reinterpret_cast<const void*>(ww_ret), &(*slotAt(base)))) EXIT;
    NEXT;
}
// The place a field keeps a value in, inside the object in slot ww_slot (FIELD_DESTINATION, 0.9.50277: Component.sizes's `sizesCache =
// content.sizes()`, the call after given it to make its value in): into slot ww_slot2, as the VM finds it (RegionShared::fieldDestination;
// ww_ret the field's name); null where it keeps none.
STENCIL(fielddst) {
    ctx->shared->fieldDestination(&(*slotAt(base)), reinterpret_cast<const void*>(ww_ret), &(*slot2At(base)));
    NEXT;
}
// A value's field that is a value itself, where it is (GET_PROP_REF, GET_OWN_REF of a nested field, 0.9.50277: jade_layout's
// `sizes().max`, a Sizes kept inside a Component): slot ww_slot2 = a Ref one deeper, ww_ki bytes further, to what the Ref in
// slot ww_slot points at, or to the value in the box in slot ww_slot; as the VM's refField makes it. What it points at checked
// to be of the class ww_ret (the region's guess): a box's, a frame's place's or a list's items' class here, any other (a Ref
// into an object, or deeper than an item) by RegionShared::refClassIs; an item still in its list. Anything else (a Small value,
// a value too far into its item for a Ref, another class) the VM's.
STENCIL(refsub) {
    const Slot& s = (*slotAt(base));
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&s));
    const uint8_t kind = static_cast<uint8_t>(head & 0xFF);
    if (kind == kKindObj && s.p[kObjType] == kTypeValue) {
        if (ww_ki > 0xFFFF || word<int64_t>(s.p + kPlaceClass) != ww_ret) EXIT;
        putValue(&(*slot2At(base)), kKindRef | uint64_t{1} << 8 | static_cast<uint64_t>(ww_ki) << 16, reinterpret_cast<uint64_t>(s.p));
        NEXT;
    }
    if (kind != kKindRef) EXIT;
    const uint64_t depth = (head >> 8) & 0xFF, offset = ((head >> 16) & 0xFFFF) + static_cast<uint64_t>(ww_ki);
    if (depth >= 0xFF || offset > 0xFFFF) EXIT;
    const uint8_t type = s.p[kObjType];
    if (type == kTypeList) {
        const uint8_t* const pack = word<const uint8_t*>(s.p + kListPack);
        if (pack == nullptr || (head >> 32) >= word<uint64_t>(pack + kPackCount)) EXIT;
        if (depth == 0 && (head & 0xFFFF0000) == 0) {
            if (pack[kPackStore] != kStoreItems || word<int64_t>(pack + kPackItemClass) != ww_ret) EXIT;
        } else if (!ctx->shared->refClassIs(&s, reinterpret_cast<const void*>(ww_ret))) {
            EXIT;
        }
    } else if (type == kTypePlaces && (head & 0xFFFFFF00) == 0) {
        if (word<int64_t>(s.p + kPlaceClass) != ww_ret) EXIT;
    } else if (!ctx->shared->refClassIs(&s, reinterpret_cast<const void*>(ww_ret))) {
        EXIT;
    }
    putValue(&(*slot2At(base)), kKindRef | (depth + 1) << 8 | offset << 16 | (head & 0xFFFFFFFF00000000ull), reinterpret_cast<uint64_t>(s.p));
    NEXT;
}
// A field of the box in slot ww_slot (mkbox's, mkplace's), ww_ki bytes into its data: int register a's 8
// bytes (boxi), a byte (boxb), float register a's 8 (boxf).
#define BOXI(a, ...)                                                            \
    STENCIL(boxi_##a) {                                                         \
        uint8_t* const at = const_cast<uint8_t*>((*slotAt(base)).p) + kValueData + ww_ki; \
        std::memcpy(at, &i##a, 8);                                         \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(boxb_##a) {                                                         \
        uint8_t* const at = const_cast<uint8_t*>((*slotAt(base)).p) + kValueData + ww_ki; \
        *at = static_cast<uint8_t>(i##a);                                       \
        NEXT;                                                                   \
    }
I_A(BOXI, x)
#define BOXF(a, ...)                                                            \
    STENCIL(boxf_##a) {                                                         \
        uint8_t* const at = const_cast<uint8_t*>((*slotAt(base)).p) + kValueData + ww_ki; \
        { const double d_ = f##a; std::memcpy(at, &d_, 8); }               \
        NEXT;                                                                   \
    }
F_A(BOXF, x)
// (A float32 field's four bytes, 0.9.50381.)
#define BOXS(a, ...)                                                            \
    STENCIL(boxs_##a) {                                                         \
        uint8_t* const at = const_cast<uint8_t*>((*slotAt(base)).p) + kValueData + ww_ki; \
        { const float d_ = static_cast<float>(f##a); std::memcpy(at, &d_, 4); } \
        NEXT;                                                                   \
    }
F_A(BOXS, x)
// Slot ww_slot2 = a Ref to item ic of the list of a value type's items in slot ww_slot, to be
// changed there (PlaceIndex, B3): the list its core's own (or the item one of the band lent to the core, 0.9.5235: std's
// __parallelReplace) and not frozen, none null, the item in range. Anything else the VM's.
#define PLACEI(c, ...)                                                          \
    STENCIL(placei_##c) {                                                       \
        const Slot& s = (*slotAt(base));                                        \
        if (s.kind != kKindObj || s.p[kObjType] != kTypeList || s.p[kObjFrozen] != 0 ||                                   \
            (s.p == ctxBand(base) ? !bandItem(s.p, static_cast<uint64_t>(i##c), base) : s.p[kObjCore] != ctxCore(base))) \
            EXIT;                                                               \
        const uint8_t* pack = packOf(s.p, kStoreItems);                         \
        if (pack == nullptr || static_cast<uint64_t>(i##c) >= word<uint64_t>(pack + kPackCount)) EXIT; \
        putValue(&(*slot2At(base)), kKindRef | static_cast<uint64_t>(i##c) << 32, reinterpret_cast<uint64_t>(s.p)); \
        NEXT;                                                                   \
    }
I_A(PLACEI, x)
// Item ic of the list in slot ww_slot set to the value in slot (ww_slot2 & 0xFFFFFF) (B3): the
// list its core's own and not frozen, of the class ww_ki's items kept in the value itself, none
// null and none with a type of its own, the item in range; the value a Small one of the type
// numbered (ww_slot2 >> 32), its first ((ww_slot2 >> 24) & 0xFF) bytes copied; or a Ref to
// that item itself (made there already). Anything else the VM's.
#define SETSM(c, ...)                                                           \
    STENCIL(setsm_##c) {                                                        \
        const Slot& s = (*slotAt(base));                                        \
        if (s.kind != kKindObj || s.p[kObjType] != kTypeList || s.p[kObjCore] != ctxCore(base) || s.p[kObjFrozen] != 0 || s.p == ctxBand(base)) EXIT; \
        const uint8_t* pack = packOf(s.p, kStoreItems);                         \
        if (pack == nullptr || word<int64_t>(pack + kPackItemClass) != ww_ki || word<const void*>(pack + kPackItemType) != nullptr || \
            word<uint32_t>(pack + kPackTypeSlot) != 0 || static_cast<uint64_t>(i##c) >= word<uint64_t>(pack + kPackCount)) \
            EXIT;                                                               \
        const uint64_t what = static_cast<uint64_t>(ww_slot2);                \
        const Slot& v = base[what & 0xFFFFFF];                                  \
        const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v)); \
        if ((head & 0xFFFFFFFF) == kKindRef && v.p == s.p && (head >> 32) == static_cast<uint64_t>(i##c)) NEXT; \
        if ((head & 0xFF) != kKindSmall || (head >> 32) != what >> 32) EXIT;    \
        uint8_t* to = word<uint8_t*>(pack + kPackBlock) + i##c * static_cast<int64_t>(word<uint32_t>(pack + kPackWidth)); \
        const uint64_t bits = static_cast<uint64_t>(v.i);                       \
        for (uint32_t k = 0; k < ((what >> 24) & 0xFF); k++) to[k] = static_cast<uint8_t>(bits >> (8 * k)); \
        NEXT;                                                                   \
    }
I_A(SETSM, x)

// ---- A list's add (2026-11-15) ----

// Where list.add(x) puts its item without the VM: the list in slot ww_slot, packed as `store`
// (and, for narrow items, as bytes), none null, its core's own, not frozen, not the object lent
// to the section; `width` bytes left in its block's room past its end. The item is then written
// there and the end moved on (added), as the VM's add does where its vector has room; a list
// with none is the VM's, which makes room (and counts the memory it takes). Null for anything
// else. The VM's add gives true, written to slot ww_slot2.
// Whether a list whose items may be null has the word for item `index`'s bit (coverNulls keeps
// one for every item its block has room for; 2026-11-16).
INLINE bool nullWordAt(const uint8_t* pack, uint64_t index) {
    const uint8_t* const first = word<const uint8_t*>(pack + kPackNulls);
    const uint8_t* const end = word<const uint8_t*>(pack + kPackNulls + 8);
    return index / 64 < static_cast<uint64_t>(end - first) / 8;
}
// (nullsToo: a list whose items may be null too, for a step adding one item, which added() clears
// the bit of, where the bit's word is there; never a template, which writes many.)
// (full: set where the list is one to add to but has no room, its block's or its bits': the VM's
// add makes it, which a step takes as no miss.)
INLINE uint8_t* roomToAdd(const Slot& s, Frame base, uint8_t store, uint8_t*& pack, bool nullsToo = false, bool* full = nullptr, uint8_t narrow = kNarrowByte) {
    if (s.kind != kKindObj) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0 || o == ctxBand(base)) return nullptr;
    pack = word<uint8_t*>(o + kListPack);
    if (pack == nullptr || pack[kPackStore] != store) return nullptr;
    if (pack[kPackNullable] != 0 && !nullsToo) return nullptr;
    if (store == kStoreNarrow && pack[kPackNarrow] != narrow) return nullptr;
    uint8_t* const end = word<uint8_t*>(pack + kPackBlock + 8);
    const uint8_t* const room = word<uint8_t*>(pack + kPackBlock + 16);
    if (static_cast<uint64_t>(room - end) < word<uint32_t>(pack + kPackWidth) || (pack[kPackNullable] != 0 && !nullWordAt(pack, word<uint64_t>(pack + kPackCount)))) {
        if (full != nullptr) *full = true;
        return nullptr;
    }
    return end;
}
// Whether a step adding to the list with this pack may have room made in it: ww_ret 1, the region
// keeps no list's block address (2026-11-16); 2, it keeps some (lists looked at once), where the
// list's block is none of theirs (2026-12-05: BigInt's digits, `out.add(...)` in a loop reading
// `a[i]`, left for the VM's at every add as the list grew, and a region made again after a thousand
// rounds then left after each add, its way on never counted). A list with no block yet has nothing
// a look keeps (a look at it keeps no address and lets nothing be read).
INLINE bool roomMayBeMade(Frame base, const uint8_t* pack) {
    if (ww_ret == 1) return true;
    if (ww_ret != 2) return false;
    const uint64_t block = word<uint64_t>(pack + kPackBlock);
    if (block == 0) return true;
    for (int k = 0; k < kRegionLists; k++)
        if (ctx->lists[4 * k] == block) return false;
    return true;
}
// roomToAdd for a step adding one item, a list whose items may be null too; where the list has
// no room and the step may have room made (roomMayBeMade), made by the VM (ctx->shared->makeRoom:
// twice the items, at least 8), and looked for again. Without it each add to a list made afresh, as
// it grows, left for the VM's.
INLINE uint8_t* roomMade(const Slot& s, Frame base, uint8_t store, uint8_t*& pack, bool& full, uint8_t narrow = kNarrowByte) {
    uint8_t* at = roomToAdd(s, base, store, pack, true, &full, narrow);
    if (at == nullptr && full && roomMayBeMade(base, pack) && ctx->shared->makeRoom(ctx->vm, s.p)) {
        full = false;
        at = roomToAdd(s, base, store, pack, true, &full, narrow);
    }
    return at;
}
INLINE void added(uint8_t* pack) {
    const uint32_t width = word<uint32_t>(pack + kPackWidth);
    uint8_t* const end = word<uint8_t*>(pack + kPackBlock + 8) + width;
    std::memcpy(pack + kPackBlock + 8, &end, 8);
    const uint64_t index = word<uint64_t>(pack + kPackCount);
    // Where items may be null (roomToAdd found the bit's word): this one is not.
    if (pack[kPackNullable] != 0) word<uint64_t*>(pack + kPackNulls)[index / 64] &= ~(uint64_t{1} << (index % 64));
    const uint64_t count = index + 1;
    std::memcpy(pack + kPackCount, &count, 8);
}
// A value of a value type kept in the value itself, made of its header's bytes (ia: as mksm
// packs them), added at the end of the list in slot ww_slot (ADD_NEW, `out.add(Color(g, g, g,
// a))`, 2026-11-15): where slot ww_slot2 holds the class ww_ki (what is called), the list is of
// that class's items, none with a type of its own, its core's own (the true ADD_NEW leaves, a
// step of its own). A list with no room left: to the VM by the jump (it makes room, which is no
// miss); anything else the VM's (a miss).
#define ADDSM(a, ...)                                                           \
    STENCIL(addsm_##a) {                                                        \
        const Slot& f = (*slot2At(base));                                       \
        if (f.kind != kKindObj || reinterpret_cast<int64_t>(f.p) != ww_ki) EXIT; \
        const Slot& s = (*slotAt(base));                                        \
        if (s.kind != kKindObj) EXIT;                                           \
        const uint8_t* o = s.p;                                                 \
        if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0 || o == ctxBand(base)) EXIT; \
        uint8_t* const pack = word<uint8_t*>(o + kListPack);                    \
        if (pack == nullptr || pack[kPackStore] != kStoreItems || word<int64_t>(pack + kPackItemClass) != ww_ki || \
            word<const void*>(pack + kPackItemType) != nullptr || word<uint32_t>(pack + kPackTypeSlot) != 0) \
            EXIT;                                                               \
        const uint32_t width = word<uint32_t>(pack + kPackWidth);               \
        if (width > 8) EXIT;                                                    \
        uint8_t* end = word<uint8_t*>(pack + kPackBlock + 8);                   \
        /* no room (the block's, or the bits' where items may be null): made by the VM where   \
           the step may (roomMade), or the VM's add (no miss) */                \
        if (static_cast<uint64_t>(word<uint8_t*>(pack + kPackBlock + 16) - end) < width || \
            (pack[kPackNullable] != 0 && !nullWordAt(pack, word<uint64_t>(pack + kPackCount)))) { \
            if (!roomMayBeMade(base, pack) || !ctx->shared->makeRoom(ctx->vm, o)) JUMP; \
            end = word<uint8_t*>(pack + kPackBlock + 8);                        \
            if (static_cast<uint64_t>(word<uint8_t*>(pack + kPackBlock + 16) - end) < width || \
                (pack[kPackNullable] != 0 && !nullWordAt(pack, word<uint64_t>(pack + kPackCount)))) \
                JUMP;                                                           \
        }                                                                       \
        const uint64_t bits = static_cast<uint64_t>(i##a);                      \
        for (uint32_t k = 0; k < width; k++) end[k] = static_cast<uint8_t>(bits >> (8 * k)); \
        added(pack);                                                            \
        NEXT;                                                                   \
    }
I_A(ADDSM, x)
// A value of a value type made from its header, any width, added at the end of the list in slot ww_slot (ADD_NEW,
// `pts.add(Point(x, y))`, 2026-12-07), in three parts with no way out after the first: addroom checks what addsm does
// (but the width) and zeroes the new item's bytes past the list's end, as the VM's addNew starts from zeros; the
// item_ steps write its fields there from registers, ww_ki bytes in; itemdone counts it. A list with no room the VM
// cannot make here: to the VM by the jump (it makes room, which is no miss); anything else the VM's.
INLINE uint8_t* listEnd(Frame base) { return word<uint8_t*>(word<uint8_t*>((*slotAt(base)).p + kListPack) + kPackBlock + 8); }
STENCIL(addroom) {
    const Slot& f = (*slot2At(base));
    if (f.kind != kKindObj || reinterpret_cast<int64_t>(f.p) != ww_ki) EXIT;
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj) EXIT;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0 || o == ctxBand(base)) EXIT;
    uint8_t* const pack = word<uint8_t*>(o + kListPack);
    if (pack == nullptr || pack[kPackStore] != kStoreItems || word<int64_t>(pack + kPackItemClass) != ww_ki ||
        word<const void*>(pack + kPackItemType) != nullptr || word<uint32_t>(pack + kPackTypeSlot) != 0)
        EXIT;
    const uint32_t width = word<uint32_t>(pack + kPackWidth);
    uint8_t* end = word<uint8_t*>(pack + kPackBlock + 8);
    if (static_cast<uint64_t>(word<uint8_t*>(pack + kPackBlock + 16) - end) < width ||
        (pack[kPackNullable] != 0 && !nullWordAt(pack, word<uint64_t>(pack + kPackCount)))) {
        if (!roomMayBeMade(base, pack) || !ctx->shared->makeRoom(ctx->vm, o)) JUMP;
        end = word<uint8_t*>(pack + kPackBlock + 8);
        if (static_cast<uint64_t>(word<uint8_t*>(pack + kPackBlock + 16) - end) < width ||
            (pack[kPackNullable] != 0 && !nullWordAt(pack, word<uint64_t>(pack + kPackCount))))
            JUMP;
    }
    std::memset(end, 0, width);
    NEXT;
}
#define ITEMI(a, ...)                                                           \
    STENCIL(itemi_##a) {                                                        \
        std::memcpy(listEnd(base) + ww_ki, &i##a, 8);                           \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(itemb_##a) {                                                        \
        listEnd(base)[ww_ki] = static_cast<uint8_t>(i##a);                      \
        NEXT;                                                                   \
    }
I_A(ITEMI, x)
#define ITEMF(a, ...)                                                           \
    STENCIL(itemf_##a) {                                                        \
        { const double d_ = f##a; std::memcpy(listEnd(base) + ww_ki, &d_, 8); } \
        NEXT;                                                                   \
    }
F_A(ITEMF, x)
#define ITEMF32(a, ...)                                                         \
    STENCIL(itemf32_##a) {                                                      \
        { const float d_ = static_cast<float>(f##a); std::memcpy(listEnd(base) + ww_ki, &d_, 4); } \
        NEXT;                                                                   \
    }
F_A(ITEMF32, x)
STENCIL(itemdone) {
    added(word<uint8_t*>((*slotAt(base)).p + kListPack));
    NEXT;
}
// An int (ia) added to a List<int>, or to a List<int32> where it fits one (0.10.00002; the VM says so where it does not). `full`: no room.
INLINE bool intAdded(int64_t v, const Slot& s, Frame base, bool& full) {
    uint8_t* pack;
    uint8_t* at = roomMade(s, base, kStoreInts, pack, full);
    if (at != nullptr) {
        std::memcpy(at, &v, 8);
    } else {
        if (full || v < -2147483648LL || v > 2147483647) return false;
        at = roomMade(s, base, kStoreNarrow, pack, full, kNarrowInt32);
        if (at == nullptr) return false;
        const int32_t w = static_cast<int32_t>(v);
        std::memcpy(at, &w, 4);
    }
    added(pack);
    return true;
}
// An int (ia) added to a List<int>.
#define ADDLI(a, ...)                                                           \
    STENCIL(pushi_##a) {                                                        \
        bool full = false;                                                      \
        if (!intAdded(i##a, (*slotAt(base)), base, full)) {                     \
            if (full) JUMP; /* no room: the VM's add makes it (no miss) */      \
            EXIT;                                                               \
        }                                                                       \
        storeSlot2At(base, kKindBool, 1);                                       \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(pushb_##a) {                                                        \
        uint8_t* pack;                                                          \
        bool full = false;                                                      \
        uint8_t* at = roomMade((*slotAt(base)), base, kStoreInts, pack, full); \
        if (full) JUMP;                                                         \
        if (at != nullptr) {                                                    \
            std::memcpy(at, &i##a, 8);                                     \
        } else {                                                                \
            at = roomMade((*slotAt(base)), base, kStoreNarrow, pack, full); \
            if (at == nullptr) {                                                \
                if (full) JUMP;                                                 \
                EXIT;                                                           \
            }                                                                   \
            *at = static_cast<uint8_t>(i##a);                                   \
        }                                                                       \
        added(pack);                                                            \
        storeSlot2At(base, kKindBool, 1);                                       \
        NEXT;                                                                   \
    }
I_A(ADDLI, x)
// A float (fa) added to a List<float>, or to a List<float32> as the nearest 32-bit float (0.9.50381). `full`: no room.
INLINE bool floatAdded(double v, const Slot& s, Frame base, bool& full) {
    uint8_t* pack;
    uint8_t* at = roomMade(s, base, kStoreFloats, pack, full);
    if (at != nullptr) {
        std::memcpy(at, &v, 8);
    } else {
        if (full) return false;
        at = roomMade(s, base, kStoreNarrow, pack, full, kNarrowFloat32);
        if (at == nullptr) return false;
        setFloat32(at, 0, v);
    }
    added(pack);
    return true;
}
#define ADDLF_AS(stem, a)                                                       \
    STENCIL(stem##_##a) {                                                       \
        bool full = false;                                                      \
        if (!floatAdded(f##a, (*slotAt(base)), base, full)) {                   \
            if (full) JUMP; /* no room: the VM's add makes it (no miss) */      \
            EXIT;                                                               \
        }                                                                       \
        storeSlot2At(base, kKindBool, 1);                                       \
        NEXT;                                                                   \
    }
// (hpushf: as pushf; emitted, the pack looked at once, lookadd; hpushn32f: the same of a List<float32>.)
#define ADDLF(a, ...)                                                           \
    ADDLF_AS(pushf, a)                                                          \
    ADDLF_AS(hpushf, a)                                                         \
    ADDLF_AS(hpushn32f, a)
F_A(ADDLF, x)
// An int added to a List<int> whose pack was looked at once (lookadd): as pushi here; emitted, only the room checked
// where the look found the list (steps_x64.cpp's pushPacked).
#define HADDLI(a, ...)                                                          \
    STENCIL(hpushi_##a) {                                                       \
        bool full = false;                                                      \
        if (!intAdded(i##a, (*slotAt(base)), base, full)) {                     \
            if (full) JUMP;                                                     \
            EXIT;                                                               \
        }                                                                       \
        storeSlot2At(base, kKindBool, 1);                                       \
        NEXT;                                                                   \
    }
I_A(HADDLI, x)
// A list added to looked at once as a region starts (2026-12-08): the context's word 4k (k ww_ki) given its pack, where
// slot ww_slot holds a list packed as ww_slot2 says (ints, floats, or kStoreNarrow: 32-bit floats), none null, its core's own, not frozen, not the
// object lent to the section; 0 for anything else (each add then checks all, as pushi does).
STENCIL(lookadd) {
    uint64_t* h = ctx->lists + 4 * ww_ki;
    h[0] = h[1] = h[2] = h[3] = 0;
    const Slot& s = (*slotAt(base));
    if (s.kind == kKindObj) {
        const uint8_t* o = s.p;
        if (o[kObjType] == kTypeList && o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0 && o != ctxBand(base)) {
            const uint8_t* pack = word<const uint8_t*>(o + kListPack);
            if (pack != nullptr && pack[kPackStore] == static_cast<uint8_t>(ww_slot2) && pack[kPackNullable] == 0 &&
                (ww_slot2 != kStoreNarrow || pack[kPackNarrow] == kNarrowFloat32))
                h[0] = reinterpret_cast<uint64_t>(pack);
        }
    }
    NEXT;
}
// A value of the class ww_ki in a box, or in a frame's place a Ref (none deep) is to (2026-11-15:
// made by mkbox or mkplace, `val r = Rect(...)`): its bytes; null for anything else. `head` is
// the slot's first word.
INLINE const uint8_t* boxedBytes(Frame base, const Slot& s, uint64_t head) {
    const uint8_t* o = s.p;
    if ((head & 0xFF) == kKindObj) return o[kObjType] == kTypeValue && word<int64_t>(o + kPlaceClass) == ww_ki ? o + kValueData : nullptr;
    if (head != kKindRef || o[kObjType] != kTypePlaces || word<int64_t>(o + kPlaceClass) != ww_ki) return nullptr;
    return o + kPlaceData;
}
// The value in slot (ww_slot2 & 0xFFFFFF) added to a packed list of ints, floats or bools in slot
// ww_slot whose items may be null (2026-11-16: `ints.add(x)`, x an int?): an int (or a byte, as
// its int) into ints, a float into floats, a bool into bools, null with its bit set; true to slot
// (ww_slot2 >> 24 & 0xFFFF). Anything else the VM's.
STENCIL(pushv) {
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList) EXIT;
    const uint8_t* const p = word<const uint8_t*>(s.p + kListPack);
    if (p == nullptr || !plainStore(p)) EXIT;
    uint8_t* pack;
    bool full = false;
    uint8_t* const at = roomMade(s, base, p[kPackStore], pack, full);
    if (at == nullptr) {
        if (full) JUMP;  // no room: the VM's add makes it (no miss)
        EXIT;
    }
    const uint64_t what = static_cast<uint64_t>(ww_slot2);
    const Slot& v = base[what & 0xFFFFFF];
    const uint8_t store = pack[kPackStore];
    const uint64_t index = word<uint64_t>(pack + kPackCount);
    bool null = false;
    if (v.kind == kKindNull) {
        if (pack[kPackNullable] == 0) EXIT;
        if (store == kStoreBools) *at = 0;
        else std::memset(at, 0, 8);
        null = true;
    } else if (store == kStoreInts && (v.kind == kKindInt || v.kind == kKindByte)) {
        std::memcpy(at, &v.i, 8);
    } else if (store == kStoreFloats && v.kind == kKindFloat) {
        std::memcpy(at, &v.d, 8);
    } else if (store == kStoreBools && v.kind == kKindBool) {
        *at = static_cast<uint8_t>(v.i) != 0;
    } else {
        EXIT;
    }
    added(pack);
    if (null) word<uint64_t*>(pack + kPackNulls)[index / 64] |= uint64_t{1} << (index % 64);
    storeSlot(base, static_cast<int64_t>((what >> 24) & 0xFFFF), kKindBool, 1);
    NEXT;
}
// Whether the VM's add of one item to this list leaves its items where they are, or may move them (roomMayBeMade), 0.10.00051: a list read
// under one name and added to under another (`sum += a[i].x; b.add(w)`, a and b one list), grown by pusho, left the reads the block it had
// outgrown: wrong numbers, of a value type's items (since 0.10.00047) as of objects.
INLINE bool mayBeAddedTo(Frame base, const uint8_t* list) {
    const uint8_t* const pack = word<const uint8_t*>(list + kListPack);
    const uint8_t* const block = pack != nullptr ? pack + kPackBlock : list + kListItems;
    const uint64_t first = word<uint64_t>(block), end = word<uint64_t>(block + 8), room = word<uint64_t>(block + 16);
    if (first == 0 || ww_ret == 1) return true;
    if (room - end >= (pack != nullptr ? word<uint32_t>(pack + kPackWidth) : sizeof(Slot))) return true;
    if (ww_ret != 2) return false;
    for (int k = 0; k < kRegionLists; k++)
        if (ctx->lists[4 * k] == first) return false;
    return true;
}
// The value in slot (ww_slot2 & 0xFFFFFF) added to the list in slot ww_slot, one that keeps its items as values
// (emitter plan part 8: `kept.add(p)`, p an object), as the VM's add (ctx->addToList); true to slot
// (ww_slot2 >> 24 & 0xFFFF). Anything else the VM's.
STENCIL(pusho) {
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList) EXIT;
    const uint64_t what = static_cast<uint64_t>(ww_slot2);
    if (!mayBeAddedTo(base, s.p) || !ctx->shared->addToList(ctx->vm, const_cast<uint8_t*>(s.p), &base[what & 0xFFFFFF])) JUMP;  // (the VM's add, no miss)
    storeSlot(base, static_cast<int64_t>((what >> 24) & 0xFFFF), kKindBool, 1);
    NEXT;
}
// The value in slot (ww_slot2 & 0xFFFFFF) added to a list of the class ww_ki's items, kept in
// the value itself (at most 8 bytes an item), none with a type of its own; true to slot
// (ww_slot2 >> 24 & 0xFFFF). The value a Small one of the type numbered (ww_slot2 >> 40); or a
// Ref, none deep, to an item of a list of the same class's items, which may be read here
// (to.add(from[i])): its bytes copied. Anything else the VM's.
STENCIL(pushsm) {
    uint8_t* pack;
    bool full = false;
    uint8_t* at = roomMade((*slotAt(base)), base, kStoreItems, pack, full);
    if (at == nullptr && full) JUMP;  // no room: the VM's add makes it (no miss)
    if (at == nullptr || word<int64_t>(pack + kPackItemClass) != ww_ki || word<const void*>(pack + kPackItemType) != nullptr ||
        word<uint32_t>(pack + kPackTypeSlot) != 0)
        EXIT;
    const uint32_t width = word<uint32_t>(pack + kPackWidth);
    if (width > 8) EXIT;
    const uint64_t what = static_cast<uint64_t>(ww_slot2);
    const Slot& v = base[what & 0xFFFFFF];
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v));
    uint64_t bits = 0;
    if ((head & 0xFF) == kKindNull && pack[kPackNullable] != 0) {
        // null into a list whose items may be null (2026-11-16): zeros, the bit set, as the VM's
        // writeItem leaves them.
        for (uint32_t k = 0; k < width; k++) at[k] = 0;
        const uint64_t index = word<uint64_t>(pack + kPackCount);
        added(pack);
        word<uint64_t*>(pack + kPackNulls)[index / 64] |= uint64_t{1} << (index % 64);
        storeSlot(base, static_cast<int64_t>((what >> 24) & 0xFFFF), kKindBool, 1);
        NEXT;
    }
    if ((head & 0xFF) == kKindSmall) {
        if ((head >> 32) != what >> 40) EXIT;
        bits = static_cast<uint64_t>(v.i);
    } else if (const uint8_t* const boxed = boxedBytes(base, v, head)) {
        // One in a box or a frame's place (2026-11-16: `out.add(Color(...))` to a List<Color?>,
        // made in a place by mkplace): its bytes.
        for (uint32_t k = 0; k < width; k++) bits |= static_cast<uint64_t>(boxed[k]) << (8 * k);
    } else {
        if ((head & 0xFFFFFFFF) != kKindRef) EXIT;
        const uint8_t* from = v.p;
        if (from[kObjType] != kTypeList || !mayRead(from, base)) EXIT;
        const uint8_t* fromPack = word<const uint8_t*>(from + kListPack);  // its items may be null; this one not
        if (fromPack == nullptr || fromPack[kPackStore] != kStoreItems || word<int64_t>(fromPack + kPackItemClass) != ww_ki ||
            word<const void*>(fromPack + kPackItemType) != nullptr || word<uint32_t>(fromPack + kPackTypeSlot) != 0 ||
            (head >> 32) >= word<uint64_t>(fromPack + kPackCount) || nullItem(fromPack, head >> 32))
            EXIT;
        const uint8_t* item = word<const uint8_t*>(fromPack + kPackBlock) + (head >> 32) * width;
        for (uint32_t k = 0; k < width; k++) bits |= static_cast<uint64_t>(item[k]) << (8 * k);
    }
    for (uint32_t k = 0; k < width; k++) at[k] = static_cast<uint8_t>(bits >> (8 * k));
    added(pack);
    storeSlot(base, static_cast<int64_t>((what >> 24) & 0xFFFF), kKindBool, 1);
    NEXT;
}
// OwnLocal where slot ww_slot is in memory (B2): a Ref, none deep, to an item of a list of the
// class ww_ki's items kept in the value itself, none with a type of its own, made a copy of its
// first (ww_slot2 & 0xFF) bytes, of the type numbered (ww_slot2 >> 32); anything but a Ref
// as it is. Any other Ref the VM's (a box, or a frame's place, which stays).
STENCIL(ownsm) {
    Slot& s = (*slotAt(base));
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&s));
    if ((head & 0xFF) != kKindRef) NEXT;
    if ((head & 0xFFFFFFFF) != kKindRef) EXIT;
    const uint8_t* o = s.p;
    if (o[kObjType] == kTypePlaces) {
        // A value in a place of a frame's, of the class and with no type of its own (2026-11-13:
        // one made where a call leaves it): its bytes copied out.
        if (word<int64_t>(o + kPlaceClass) != ww_ki || word<const void*>(o + kPlaceType) != nullptr) EXIT;
        const uint64_t what = static_cast<uint64_t>(ww_slot2);
        uint64_t bits = 0;
        for (uint32_t k = 0; k < (what & 0xFF); k++) bits |= static_cast<uint64_t>(o[kPlaceData + k]) << (8 * k);
        putValue(&s, kKindSmall | (what >> 32) << 32, bits);
        NEXT;
    }
    if (o[kObjType] != kTypeList || !mayRead(o, base)) EXIT;
    const uint8_t* pack = packOf(o, kStoreItems);
    if (pack == nullptr || word<int64_t>(pack + kPackItemClass) != ww_ki || word<const void*>(pack + kPackItemType) != nullptr ||
        word<uint32_t>(pack + kPackTypeSlot) != 0 || (head >> 32) >= word<uint64_t>(pack + kPackCount))
        EXIT;
    const uint64_t what = static_cast<uint64_t>(ww_slot2);
    const uint8_t* from = word<const uint8_t*>(pack + kPackBlock) + (head >> 32) * word<uint32_t>(pack + kPackWidth);
    uint64_t bits = 0;
    for (uint32_t k = 0; k < (what & 0xFF); k++) bits |= static_cast<uint64_t>(from[k]) << (8 * k);
    putValue(&s, kKindSmall | (what >> 32) << 32, bits);
    NEXT;
}
// OWN_LOCAL of slot ww_slot where it may hold any Ref (0.9.50277): anything but a Ref as it is; a Ref made the variable's own value
// as the VM's OwnLocal makes it (RegionShared::ownRef: a copy, in a box where the value is not small; a frame's place's stays).
STENCIL(ownref) {
    Slot& s = (*slotAt(base));
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&s));
    if ((head & 0xFF) != kKindRef) NEXT;
    if (!ctx->shared->ownRef(ctx->vm, &s)) EXIT;
    NEXT;
}
// Slot ww_slot2 = the variable the function captures as its upvalue ww_ki, as the VM's
// R_GET_UPVALUE reads it (2026-11-13: a loop in a lambda reading a variable around it).
STENCIL(getuv) {
    const uint8_t* cell = ctx->upvalues[ww_ki];
    std::memcpy(&(*slot2At(base)), word<const Slot*>(cell + kUpvalueLocation), sizeof(Slot));
    NEXT;
}
// The variable the function captures as its upvalue ww_ki = slot ww_slot, as the VM's SET_UPVALUE writes it (0.10.00047): not one of the
// code around a parallel section, nor a place (Ref), which is copied as it is kept.
STENCIL(setuv) {
    const uint8_t* cell = ctx->upvalues[ww_ki];
    if (cell[kObjCore] != ctxCore(base)) EXIT;
    const Slot& v = (*slotAt(base));
    if (v.kind == kKindRef) EXIT;
    std::memcpy(const_cast<Slot*>(word<const Slot*>(cell + kUpvalueLocation)), &v, sizeof(Slot));
    NEXT;
}
// The flag register = whether slot ww_slot holds an object of exactly the class global ww_ki
// holds (JumpIfNotClass: a method put in place behind the check, 2026-11-13).
STENCIL(clsflag) {
    const Slot& s = (*slotAt(base));
    const Slot* g = reinterpret_cast<const Slot*>(ctx->globals) + ww_ki;
    i9 = s.kind == kKindObj && s.p[kObjType] == kTypeInstance && g->kind == kKindObj && word<const uint8_t*>(s.p + kInstClass) == g->p;
    NEXT;
}
// `value!!` where slot ww_slot is in memory: nothing, unless it is null, which the VM throws for.
STENCIL(notnull) {
    if ((*slotAt(base)).kind == kKindNull) EXIT;
    NEXT;
}
// PLACE_LOCAL's quick way (2026-12-07): on where slot ww_slot holds a Ref into a list or an object,
// which the region then copies; anything else the VM's, which works out the place.
STENCIL(isplace) {
    const Slot& v = *slotAt(base);
    if (v.kind != kKindRef || (v.p[kObjType] != kTypeList && v.p[kObjType] != kTypeInstance)) EXIT;
    NEXT;
}
// CHECK_TYPE of a class type (2026-12-03, toww's `var op : Instruction?`): slot ww_slot's value null where the type
// takes it (ww_ki, a TypeId: kTypeNullable 0x80), or an object of the class slot ww_slot2 holds; else the VM's
// check (RegionShared::fitsType: a subclass's object), and where that says no, the VM's, which throws.
// The value in slot ww_slot checked to be an object of the ObjType ww_ret, or null where ww_ki (a type) is nullable; anything
// else the VM's, which throws (0.9.50277: CHECK_RETURN of a String, List, Map, Range or Bytes, GridPane.positions's `: List<int>`, whose whole
// region left at its return each time and was dropped as a callee).
STENCIL(fitot) {
    const Slot& v = *slotAt(base);
    if (v.kind == kKindNull && (ww_ki & 0x80) != 0) NEXT;
    if (ww_ret >= 0x100) {  // (an int, a float or a bool: its kind there)
        if (v.kind != static_cast<uint8_t>(ww_ret - 0x100)) EXIT;
        NEXT;
    }
    if (v.kind != kKindObj || v.p[kObjType] != static_cast<uint8_t>(ww_ret)) EXIT;
    NEXT;
}
STENCIL(fitst) {
    const Slot& v = *slotAt(base);
    const Slot& cls = *slot2At(base);
    if (v.kind == kKindNull && (ww_ki & 0x80) != 0) NEXT;
    if (cls.kind != kKindObj) EXIT;
    if (v.kind == kKindObj && v.p[kObjType] == kTypeInstance && word<const uint8_t*>(v.p + kInstClass) == cls.p) NEXT;
    // A small value (0.9.5234: `return Rgba(...)` checked at CHECK_RETURN, which missed each time): of the class
    // when its number is the class's; of another, the VM's (a value class fits no other class).
    if (v.kind == kKindSmall) {
        const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v));
        const uint32_t id = word<uint32_t>(cls.p + kClassSmallId);
        if (id != 0 && (head >> 32) == id) NEXT;
        EXIT;
    }
    // A value in a box of the class itself (0.9.5234: `return Ball(...)`, five floats, made by mkbox): fits.
    if (v.kind == kKindObj && v.p[kObjType] == kTypeValue && word<const uint8_t*>(v.p + kPlaceClass) == cls.p) NEXT;
    // Or made where the function's place for its result is (mkdest): a Ref, none deep, to a frame's place or a list's
    // item holding the class.
    if (const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v)); (head & 0xFFFFFFFF) == kKindRef) {
        const uint8_t* const o = v.p;
        if (o[kObjType] == kTypePlaces && head == kKindRef && word<const uint8_t*>(o + kPlaceClass) == cls.p) NEXT;
        if (o[kObjType] == kTypeList) {
            const uint8_t* const pack = word<const uint8_t*>(o + kListPack);
            if (pack != nullptr && pack[kPackStore] == kStoreItems && word<const uint8_t*>(pack + kPackItemClass) == cls.p &&
                (head >> 32) < word<uint64_t>(pack + kPackCount) && !nullItem(pack, head >> 32))
                NEXT;
        }
    }
    if (!ctx->shared->fitsType(ctx->vm, &v, ww_ki, cls.p)) EXIT;
    NEXT;
}
// IS_TYPE of a class (2026-12-03, toww's `when (op) { is CallNearOp, ... }`): the flag = slot ww_slot's value is an object of
// the class slot ww_slot2 holds, or of one that class fits (RegionShared::fitsType, the VM's matchesType); null as the
// type ww_ki takes it (kTypeNullable 0x80); a value of no class not of it where the class is ww_ret. Anything else (no
// class above it, another kind of object, which a built-in value may fit, G30) the VM's.
STENCIL(istyp) {
    const Slot& v = *slotAt(base);
    const Slot& cls = *slot2At(base);
    if (cls.kind != kKindObj || cls.p[kObjType] != 7) EXIT;  // (ObjType::Class)
    if (v.kind == kKindNull) {
        i9 = (ww_ki & 0x80) != 0;
        NEXT;
    }
    // (A value of no class (a number, a string), where the class is the one the region saw, no interface (ww_ret): not
    // of it, as matchesType finds, a built-in value fitting an interface alone, G30.)
    const bool plain = v.kind == kKindBool || v.kind == kKindInt || v.kind == kKindFloat || v.kind == kKindChar || v.kind == kKindByte ||
                       (v.kind == kKindObj && v.p[kObjType] != kTypeInstance && v.p[kObjType] != kTypeValue);
    if (plain && ww_ret != 0 && reinterpret_cast<int64_t>(cls.p) == ww_ret) {
        i9 = 0;
        NEXT;
    }
    if (v.kind != kKindObj || v.p[kObjType] != kTypeInstance) EXIT;
    i9 = word<const uint8_t*>(v.p + kInstClass) == cls.p || ctx->shared->fitsType(ctx->vm, &v, ww_ki, cls.p);
    NEXT;
}
// `x is int` and its kin (2026-12-03, Snippy's `v_a is int and v_b is int ? v_a + v_b : ...`, which left each time): the
// flag = slot ww_slot's value is of type ww_ki, as the VM's matchesType finds: int (1), float (2), number (3), string
// (4), bool (5); null where the type takes it (bit 0x80). Any other built-in type but null alone (2026-12-04: Snippy's
// `o is open List<any?>`, a FrozenList's IS_TYPE and a List's IS_FULL) as matchesType finds it, of a value of a kind
// read as it is (RegionShared::fitsType); a value kept in its box or a place the VM's.
INLINE bool readAsItIs(const Slot& v) {
    return v.kind == kKindBool || v.kind == kKindInt || v.kind == kKindFloat || v.kind == kKindChar || v.kind == kKindByte || v.kind == kKindObj;
}
STENCIL(iskind) {
    const Slot& v = *slotAt(base);
    if (v.kind == kKindNull) {
        i9 = (ww_ki & 0x80) != 0;
        NEXT;
    }
    switch (ww_ki & 0x7F) {
        case 1: i9 = v.kind == kKindInt; break;
        case 2: i9 = v.kind == kKindFloat; break;
        case 3: i9 = v.kind == kKindInt || v.kind == kKindFloat; break;
        case 4: i9 = v.kind == kKindObj && v.p[kObjType] == kTypeString; break;
        case 5: i9 = v.kind == kKindBool; break;
        default:
            // (TypeIds 6 to 25 but 12, a class's: bytecode.h's kTypeList to kTypeValues.)
            if ((ww_ki & 0x7F) < 6 || (ww_ki & 0x7F) > 25 || (ww_ki & 0x7F) == 12 || !readAsItIs(v)) EXIT;
            i9 = ctx->shared->fitsType(ctx->vm, &v, ww_ki, nullptr);
            break;
    }
    NEXT;
}
// `x as T` and `x as? T` of a built-in type but null alone (2026-12-04): slot ww_slot's value as it is where it is of
// type ww_ki (with null where the type takes it, bit 0x80), as matchesType finds it; where not, null written there for
// `as?` (ww_ret 1), the VM's (which throws) for `as`. A value kept in its box or a place the VM's.
STENCIL(castk) {
    const Slot& v = *slotAt(base);
    if (v.kind == kKindNull) {
        if ((ww_ki & 0x80) != 0 || ww_ret != 0) NEXT;
        EXIT;
    }
    if (!readAsItIs(v)) EXIT;
    if (ctx->shared->fitsType(ctx->vm, &v, ww_ki, nullptr)) NEXT;
    if (ww_ret == 0) EXIT;
    storeSlotAt(base, 0, 0);
    NEXT;
}
// `x as? C` of a class (2026-12-04, Snippy's pyCallM1 put in place: `o as? PyObject` at each method call, which left
// its loop's region each time round): slot ww_slot's value as it is where it is null or an object of the class slot
// ww_slot2 holds, or of one that class fits (RegionShared::fitsType, the VM's matchesType); null written there for an
// object of another class, or a value of no class where the class is ww_ret (no interface, as istyp). Anything else
// (no class above it, another kind of object, which a built-in value may fit, G30) the VM's.
STENCIL(castnul) {
    const Slot& v = *slotAt(base);
    const Slot& cls = *slot2At(base);
    if (cls.kind != kKindObj || cls.p[kObjType] != 7) EXIT;  // (ObjType::Class)
    if (v.kind == kKindNull) NEXT;
    if (v.kind == kKindObj && v.p[kObjType] == kTypeInstance) {
        if (word<const uint8_t*>(v.p + kInstClass) == cls.p || ctx->shared->fitsType(ctx->vm, &v, ww_ki, cls.p)) NEXT;
        storeSlotAt(base, 0, 0);
        NEXT;
    }
    const bool plain = v.kind == kKindBool || v.kind == kKindInt || v.kind == kKindFloat || v.kind == kKindChar || v.kind == kKindByte ||
                       (v.kind == kKindObj && v.p[kObjType] != kTypeValue);
    if (!plain || ww_ret == 0 || reinterpret_cast<int64_t>(cls.p) != ww_ret) EXIT;
    storeSlotAt(base, 0, 0);
    NEXT;
}
// TRY_BEGIN (2026-12-03): the VM's catch block pushed (RegionShared::tryBegin), its stack's top ww_slot slots past the
// frame's start, its code at ww_ki in the run code, where the VM's top frame is the region's; else (a call native code made)
// noted in the context.
STENCIL(trybeg) {
    if (ctx->shared->tryBegin(ctx->vm, base.s, ww_slot, ww_ki)) NEXT;
    // (A whole function's region run as a call native code made, 2026-12-03: noted in its context, for VM::pushLeftFrames
    // to push as the VM's catch block where it leaves inside; past four, the VM's, which it leaves for.)
    const uint64_t open = ctx->tries;
    if (open >= 4 || ww_slot < 0 || ww_slot > 0xFFFF) EXIT;
    ctx->tryAt[open] = (static_cast<uint64_t>(ww_slot) << 32) | static_cast<uint32_t>(ww_ki);
    ctx->tries = open + 1;
    NEXT;
}
// TRY_END: the frame's last catch block taken off (RegionShared::tryEnd), as trybeg's.
STENCIL(tryend) {
    if (ctx->shared->tryEnd(ctx->vm, base.s)) NEXT;
    if (ctx->tries == 0) EXIT;  // (none noted: the VM's)
    ctx->tries--;
    NEXT;
}
// KeepLocal where slot ww_slot is in memory: nothing, unless it holds a Ref to a place of the
// frame's, which the VM copies.
STENCIL(keepl) {
    const Slot& s = (*slotAt(base));
    if ((word<uint64_t>(reinterpret_cast<const uint8_t*>(&s)) & 0xFF) == kKindRef && s.p[kObjType] == kTypePlaces) EXIT;
    NEXT;
}
// ia (or fa) = a field of the value of a value type in slot ww_slot: a Small value of the type
// numbered (ww_slot2 >> 32), or a Ref, none deep, to an item of a list of the class ww_ki's
// items, or one in a box or a place (boxedBytes); the field (ww_slot2 & 0xFFFFFFFF) bytes into
// it. Anything else the VM's.
INLINE const uint8_t* valueField(const Slot& s, Frame base, int64_t what) {
    // Its kind, how deep, where in the item and the index or type number, in one word.
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&s));
    const uint32_t offset = static_cast<uint32_t>(what);
    if ((head & 0xFF) == kKindSmall) {
        if ((head >> 32) != static_cast<uint64_t>(what) >> 32) return nullptr;
        return reinterpret_cast<const uint8_t*>(&s.i) + offset;
    }
    if (const uint8_t* const boxed = boxedBytes(base, s, head)) return boxed + offset;
    if ((head & 0xFF) != kKindRef) return nullptr;
    const uint8_t* o = s.p;
    if ((head & 0xFFFFFFFF) != kKindRef || o[kObjType] == kTypeInstance) {
        // One inside an object, or inside another value (0.9.50371).
        const uint8_t* const in = ctx->shared->valueInside(ctx->vm, &s, reinterpret_cast<const void*>(ww_ki));
        return in != nullptr ? in + offset : nullptr;
    }
    if (o[kObjType] != kTypeList || !(mayRead(o, base) || bandItem(o, head >> 32, base))) return nullptr;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);  // its items may be null; this one not (2026-11-16)
    if (pack == nullptr || pack[kPackStore] != kStoreItems || word<int64_t>(pack + kPackItemClass) != ww_ki) return nullptr;
    const uint64_t index = head >> 32;
    if (index >= word<uint64_t>(pack + kPackCount) || nullItem(pack, index)) return nullptr;
    return word<const uint8_t*>(pack + kPackBlock) + index * word<uint32_t>(pack + kPackWidth) + offset;
}
INLINE const uint8_t* valueField(const Slot& s, Frame base) { return valueField(s, base, ww_slot2); }
// Slot ww_slot2 = a field, of a value type kept in the value itself, of the value in slot ww_slot (as valpi's; its class ww_ki): a copy, as
// the VM gives (0.10.00006: `ball.color`, the balls values in a list). ww_ret: the class's number, the field's offset, its class's number
// and its bytes, sixteen bits each from the lowest.
STENCIL(valsm) {
    const uint64_t what = static_cast<uint64_t>(ww_ret);
    const uint8_t* const at = valueField((*slotAt(base)), base, static_cast<int64_t>((what & 0xFFFF) << 32 | ((what >> 16) & 0xFFFF)));
    if (at == nullptr) EXIT;
    uint64_t bits = 0;
    for (uint64_t k = 0; k < (what >> 48); k++) bits |= static_cast<uint64_t>(at[k]) << (8 * k);
    putValue(&(*slot2At(base)), kKindSmall | ((what >> 32) & 0xFFFF) << 32, bits);
    NEXT;
}
// A field, of a type its value must say itself (`any`, a type parameter: a Pair's `first`), of the value in slot ww_slot, as valpi's: an int's
// or a float's payload, where it holds one (0.10.00006: sudoku's `cell.first`, a miss each time and its loops dropped); anyfv: copied to
// slot ww_slot2 whatever it holds, or an object's (null for none), or a bool's. ww_ret there: the class's number, the field's offset and
// which of the three, sixteen bits each from the lowest.
#define ANYFI(a, ...)                                                           \
    STENCIL(anyfi_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr || at[0] != kKindInt) EXIT;                            \
        i##a = word<int64_t>(at + 8);                                           \
        NEXT;                                                                   \
    }
I_A(ANYFI, x)
#define ANYFF(a, ...)                                                           \
    STENCIL(anyff_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr || at[0] != kKindFloat) EXIT;                          \
        f##a = word<double>(at + 8);                                            \
        NEXT;                                                                   \
    }
F_W(ANYFF, x)
STENCIL(anyfv) {
    const uint64_t what = static_cast<uint64_t>(ww_ret);
    const uint8_t* const at = valueField((*slotAt(base)), base, static_cast<int64_t>((what & 0xFFFF) << 32 | ((what >> 16) & 0xFFFF)));
    if (at == nullptr) EXIT;
    if ((what >> 32) == 1) {
        const uint64_t object = word<uint64_t>(at);
        storeSlot2At(base, object != 0 ? kKindObj : kKindNull, object);
        NEXT;
    }
    if ((what >> 32) == 2) {
        storeSlot2At(base, kKindBool, at[0] != 0);
        NEXT;
    }
    if (at[0] == kKindRef || at[0] == kKindUndefined) EXIT;
    std::memcpy(&(*slot2At(base)), at, sizeof(Slot));
    NEXT;
}
// i9 = whether the values in slots ww_slot and ww_slot2 are the same, byte for byte (2026-11-14:
// a value type whose == is its bytes', regions.cpp's bytesCompared): each a Small value of the
// type numbered (ww_kf's bits >> 32), or a Ref, none deep, to an item of a list of the class
// ww_ki's items; (ww_kf's bits & 0xFF) bytes. Anything else the VM's.
INLINE const uint8_t* valueBytes(const Slot& s, Frame base, uint64_t id) {
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&s));
    if ((head & 0xFF) == kKindSmall) return (head >> 32) == id ? reinterpret_cast<const uint8_t*>(&s.i) : nullptr;
    if (const uint8_t* const boxed = boxedBytes(base, s, head)) return boxed;
    if ((head & 0xFFFFFFFF) != kKindRef) return nullptr;
    const uint8_t* o = s.p;
    if (o[kObjType] != kTypeList || !(mayRead(o, base) || bandItem(o, head >> 32, base))) return nullptr;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);  // its items may be null; this one not (2026-11-16)
    if (pack == nullptr || pack[kPackStore] != kStoreItems || word<int64_t>(pack + kPackItemClass) != ww_ki) return nullptr;
    const uint64_t index = head >> 32;
    if (index >= word<uint64_t>(pack + kPackCount) || nullItem(pack, index)) return nullptr;
    return word<const uint8_t*>(pack + kPackBlock) + index * word<uint32_t>(pack + kPackWidth);
}
STENCIL(eqsm) {
    const uint64_t what = word<uint64_t>(reinterpret_cast<const uint8_t*>(&ww_kf));
    const uint8_t* x = valueBytes((*slotAt(base)), base, what >> 32);
    const uint8_t* y = valueBytes((*slot2At(base)), base, what >> 32);
    if (x == nullptr || y == nullptr) EXIT;
    bool same = true;
    for (uint64_t k = 0; k < (what & 0xFF); k++) same &= x[k] == y[k];
    i9 = same;
    NEXT;
}
#define VALP(a, ...)                                                            \
    STENCIL(valpb_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr) EXIT;                                                \
        i##a = *at;                                                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(valpi_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr) EXIT;                                                \
        i##a = word<int64_t>(at);                                               \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(valph_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr) EXIT;                                                \
        i##a = word<uint16_t>(at);                                              \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(valpw_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr) EXIT;                                                \
        i##a = word<uint32_t>(at);                                              \
        NEXT;                                                                   \
    }
I_A(VALP, x)
#define VALPF(a, ...)                                                           \
    STENCIL(valpf_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr) EXIT;                                                \
        f##a = word<double>(at);                                                \
        NEXT;                                                                   \
    }
F_W(VALPF, x)
#define VALPS(a, ...)                                                           \
    STENCIL(valps_##a) {                                                        \
        const uint8_t* at = valueField((*slotAt(base)), base);                   \
        if (at == nullptr) EXIT;                                                \
        f##a = word<float>(at);                                                 \
        NEXT;                                                                   \
    }
F_W(VALPS, x)
// A field of a value of a value type written in place through the Ref in slot ww_slot (0.9.5234: `x += dx` in a value
// type's mutating method, `this` a Ref; the VM's refAt with `write`): a Ref, none deep, to an item of a list of the class
// ww_ki's items that its core may change (its own, not frozen) or of the band lent to this core in a parallel section, or
// to a frame's place holding one (always open to change); the field ww_slot2 bytes into it. Anything else (a Small value,
// a box, another core's item) the VM's.
INLINE uint8_t* valueFieldToSet(const Slot& s, Frame base) {
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&s));
    if ((head & 0xFFFFFFFF) != kKindRef) return nullptr;
    uint8_t* const o = const_cast<uint8_t*>(s.p);
    const uint64_t offset = static_cast<uint64_t>(ww_slot2);
    if (o[kObjType] == kTypePlaces) return head == kKindRef && word<int64_t>(o + kPlaceClass) == ww_ki ? o + kPlaceData + offset : nullptr;
    if (o[kObjType] != kTypeList || o[kObjFrozen] != 0) return nullptr;
    const uint64_t index = head >> 32;
    if (o[kObjCore] != ctxCore(base) && !bandItem(o, index, base)) return nullptr;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);
    if (pack == nullptr || pack[kPackStore] != kStoreItems || word<int64_t>(pack + kPackItemClass) != ww_ki) return nullptr;
    if (index >= word<uint64_t>(pack + kPackCount) || nullItem(pack, index)) return nullptr;
    return word<uint8_t*>(pack + kPackBlock) + index * word<uint32_t>(pack + kPackWidth) + offset;
}
#define SETVPI(a, ...)                                                          \
    STENCIL(setvpi_##a) {                                                       \
        uint8_t* at = valueFieldToSet((*slotAt(base)), base);                    \
        if (at == nullptr) EXIT;                                                \
        { const int64_t v_ = i##a; std::memcpy(at, &v_, 8); }                   \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(setvpb_##a) {                                                       \
        uint8_t* at = valueFieldToSet((*slotAt(base)), base);                    \
        if (at == nullptr) EXIT;                                                \
        *at = static_cast<uint8_t>(i##a);                                       \
        NEXT;                                                                   \
    }
I_A(SETVPI, x)
#define SETVPF(a, ...)                                                          \
    STENCIL(setvpf_##a) {                                                       \
        uint8_t* at = valueFieldToSet((*slotAt(base)), base);                    \
        if (at == nullptr) EXIT;                                                \
        { const double d_ = f##a; std::memcpy(at, &d_, 8); }                    \
        NEXT;                                                                   \
    }
F_A(SETVPF, x)
#define SETVPS(a, ...)                                                          \
    STENCIL(setvps_##a) {                                                       \
        uint8_t* at = valueFieldToSet((*slotAt(base)), base);                    \
        if (at == nullptr) EXIT;                                                \
        { const float d_ = static_cast<float>(f##a); std::memcpy(at, &d_, 4); } \
        NEXT;                                                                   \
    }
F_A(SETVPS, x)

// ---- Slots, and going on ----

// A register read from its slot, as a region begins; written back as it leaves (kind and
// payload in one store, as the VM writes a slot): an int, a byte, a float, the flag register's
// bool; a whole number read from a list or bytes (storew: a byte where the object in ww_slot2
// is bytes, an int otherwise); a slot copied whole from another (copyslot: what a pushed object
// stands for).
#define ILOAD(a, ...)                                                           \
    STENCIL(loadi_##a) {                                                        \
        i##a = (*slotAt(base)).i; \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(storei_##a) {                                                       \
        storeSlotAt(base, kKindInt, static_cast<uint64_t>(i##a));      \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(storeby_##a) {                                                      \
        storeSlotAt(base, kKindByte, static_cast<uint64_t>(i##a));     \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(storew_##a) {                                                       \
        const Slot& o = (*slot2At(base));                                       \
        const bool bytes = o.kind == kKindObj && o.p[kObjType] == kTypeBytes;   \
        storeSlotAt(base, bytes ? kKindByte : kKindInt, static_cast<uint64_t>(i##a)); \
        NEXT;                                                                   \
    }
I_A(ILOAD, x)
#define FLOAD(a, ...)                                                           \
    STENCIL(loadf_##a) {                                                        \
        f##a = (*slotAt(base)).d; \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(storef_##a) {                                                       \
        uint64_t bits;                                                          \
        { const double d_ = f##a; std::memcpy(&bits, &d_, 8); }                                           \
        storeSlotAt(base, kKindFloat, bits);                           \
        NEXT;                                                                   \
    }
F_W(FLOAD, x)
STENCIL(storeb) {
    storeSlotAt(base, kKindBool, i9 != 0);
    NEXT;
}
// A slot the VM never reads again, at a way out, given a value no instruction takes (an
// undefined, as an unset global is: one holding an object is a lazy value's, which the collector
// follows): WW_CHECK_LIVE's check of what Region::stores leaves out.
// A slot the region wrote and the VM never reads again, at a way out: null, so that the collector,
// which looks at every slot under the top, finds no word an older frame left there.
STENCIL(nullslot) {
    storeSlotAt(base, kKindNull, 0);
    NEXT;
}
STENCIL(poisonslot) {
    storeSlotAt(base, kKindUndefined, 0);
    NEXT;
}
STENCIL(copyslot) {
    std::memcpy(&(*slotAt(base)), &(*slot2At(base)), sizeof(Slot));
    NEXT;
}

// The next step run once more (WW_PROFILE_NATIVE, 2026-11-15: regions.cpp puts one before each
// step): one added to the count at the address ww_ki holds. Not atomic: where two threads run
// one region at once, a count may come out a little low.
STENCIL(count) {
    ++*reinterpret_cast<uint64_t*>(ww_ki);
    NEXT;
}
// A jump; a look at the VM's flag; a loop's end (the flag looked at, then back to its start);
// the region's end, giving where the VM goes on.
STENCIL(jump) {
    (void)base;
    JUMP;
}
STENCIL(safepoint) {
    if (*ctxAttention(base) != 0) EXIT;
    NEXT;
}
STENCIL(loopback) {
    if (*ctxAttention(base) != 0) EXIT;
    JUMP;
}
// Before a call of a callee with places (0.9.50277, CallInfo::placeCount): where they start, past the VM's running frame's, found
// the first time (RegionShared::placesNext) where the context has it not yet: a region entered from the VM, or a callee of one.
STENCIL(plcnext) {
    if (ctx->placesNext == nullptr) ctx->shared->placesNext(ctx->vm, ctx);
    NEXT;
}
// Before a call that makes an object of class ww_ki and calls its initializer on it (0.9.50277, CallInfo::makes): the object made in the
// callee's slot 0 (ww_slot), as VM::construct makes it (RegionShared::makeBlank), null there where the VM is to make it. Nothing where
// the callee's frame (to slot ww_slot2) has no room on the stack: ncall finds so too, before it reads the slot, and leaves the call to
// the VM.
// WITH_TYPES and the R_INVOKE of `sum` after it (0.9.50277): the total of the list in slot ww_slot into slot ww_slot2 (RegionShared::listSum,
// ww_ret the call's name, ww_ki the type it sums to); anything else the VM's, at WITH_TYPES.
STENCIL(sumlist) {
    const Slot& s = *slotAt(base);
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList) EXIT;
    if (!ctx->shared->listSum(ctx->vm, s.p, reinterpret_cast<const void*>(ww_ret), ww_ki, slot2At(base))) EXIT;
    NEXT;
}
// R_INVOKE of `toList` (and the TAG_COLLECTION after it) (0.9.50277): the copy of the list in slot ww_slot into slot ww_slot2
// (RegionShared::copyList, ww_ret the call's name, ww_ki the type kept, or 0); anything else the VM's.
STENCIL(copylist) {
    const Slot& s = *slotAt(base);
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList) EXIT;
    if (!ctx->shared->copyList(ctx->vm, s.p, reinterpret_cast<const void*>(ww_ret), reinterpret_cast<const void*>(ww_ki), slot2At(base))) EXIT;
    NEXT;
}
STENCIL(mkblank) {
    if (reinterpret_cast<const uint8_t*>(base.s + ww_slot2) <= static_cast<const uint8_t*>(ctx->stackEnd))
        ctx->shared->makeBlank(ctx->vm, reinterpret_cast<const void*>(ww_ki), base.s + ww_slot);
    NEXT;
}
// A loop made a template in a region made first (0.9.50277): its times round, the count of a range's that slot ww_slot holds as
// the template starts (RANGE_NEXT's "how many are left"), added to the word at ww_ki, as loopbackc counts each; so that a whole
// function's region may keep a short loop in (GridPane.spanSize's `for (i in start..<start + span)`, left out and entered
// three times each call, as its rounds were not known).
STENCIL(cntadd) {
    const Slot& s = (*slotAt(base));
    if (s.kind == kKindInt && s.i > 0) *reinterpret_cast<uint64_t*>(ww_ki) += static_cast<uint64_t>(s.i);
    NEXT;
}
// The same as loopback, in a region made first (registers-plan.html part B), counting each time round of
// any of its loops at the address ww_ki holds: an inner loop's end (loopbackn) only counts; the
// region's own loop's (loopbackc), past kCountedRounds in all, leaves for the VM while the word
// after the count is 0, which the VM sets as it has the region made again from what it counted
// (so that it leaves once: at the end of a time round of its own, after one whole one at least).
// The builder sets it 0 again as the region made again is put in, so that where this one runs on
// (a long loop) it leaves once more, and the VM goes on in that one.
STENCIL(loopbackc) {
    uint64_t* const rounds = reinterpret_cast<uint64_t*>(ww_ki);
    if (*ctxAttention(base) != 0) EXIT;
    if (++rounds[0] >= kCountedRounds) {
        if (rounds[1] == 0) {
            rounds[1] = 2;  // (left for the counts: the VM has it made again)
            EXIT;
        }
        // (Made again, 0.9.50321: every core still here leaves, to go into the new region. Before, only the first to come by did, and a
        // parallel section's other pieces counted on, each step a write to the same words from every core: JadeProbe's scan.)
        if (rounds[1] == 3) EXIT;
    }
    JUMP;
}
STENCIL(loopbackn) {
    ++*reinterpret_cast<uint64_t*>(ww_ki);
    if (*ctxAttention(base) != 0) EXIT;
    JUMP;
}

// A slot the region has not written, checked to hold what an untyped instruction is taken to
// read in it: a whole number, or a float. Where it does not, the VM does the instruction.
STENCIL(chki) {
    const uint8_t k = (*slotAt(base)).kind;
    if (k != kKindInt && k != kKindByte) EXIT;
    NEXT;
}
STENCIL(chkf) {
    if ((*slotAt(base)).kind != kKindFloat) EXIT;
    NEXT;
}

// A range's count, as rangeCount gives it for a step of 1 or -1 (ascending or descending,
// without or with its end): ic = how many from is to ic, at most INT64_MAX. And ia = ia + K
// wrapping round (a range's next value, by a step known).
#define RCNT_B(s, c)                                                            \
    STENCIL(rcntae_##c##_##s) {                                                 \
        const uint64_t n = i##c < i##s ? 0 : static_cast<uint64_t>(i##c) - static_cast<uint64_t>(i##s); \
        i##c = n > static_cast<uint64_t>(INT64_MAX) ? INT64_MAX : static_cast<int64_t>(n); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(rcntai_##c##_##s) {                                                 \
        const uint64_t n = i##c < i##s ? 0 : static_cast<uint64_t>(i##c) - static_cast<uint64_t>(i##s) + 1; \
        i##c = n > static_cast<uint64_t>(INT64_MAX) ? INT64_MAX : static_cast<int64_t>(n); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(rcntde_##c##_##s) {                                                 \
        const uint64_t n = i##c > i##s ? 0 : static_cast<uint64_t>(i##s) - static_cast<uint64_t>(i##c); \
        i##c = n > static_cast<uint64_t>(INT64_MAX) ? INT64_MAX : static_cast<int64_t>(n); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(rcntdi_##c##_##s) {                                                 \
        const uint64_t n = i##c > i##s ? 0 : static_cast<uint64_t>(i##s) - static_cast<uint64_t>(i##c) + 1; \
        i##c = n > static_cast<uint64_t>(INT64_MAX) ? INT64_MAX : static_cast<int64_t>(n); \
        NEXT;                                                                   \
    }
#define RCNT_A(c, ...) I_B(RCNT_B, c)
I_A(RCNT_A, x)
#define IADDWK(a, ...)                                                          \
    STENCIL(addwik_##a) {                                                       \
        i##a = static_cast<int64_t>(static_cast<uint64_t>(i##a) + static_cast<uint64_t>(ww_ki)); \
        NEXT;                                                                   \
    }
I_A(IADDWK, x)
// A slot checked to hold an int (not a byte): what the VM's range asks of its bounds.
STENCIL(chkint) {
    if ((*slotAt(base)).kind != kKindInt) EXIT;
    NEXT;
}
// The object a whole number was read from checked to be no bytes: the number an int, not a byte.
STENCIL(chklist) {
    const Slot& o = (*slotAt(base));
    if (o.kind == kKindObj && o.p[kObjType] == kTypeBytes) EXIT;
    NEXT;
}

// A list frozen where it is (the freeze-in-place plan: `v.frozen()` the checker marked, __frozenHere):
// the list in slot ww_slot2, packed with plain items none null (ints, floats, bools, narrow ones), its
// core's own: frozen (where it is not already), and slot ww_slot given it. Such a list's type is the
// one a frozen copy has (VM::frozenArgs changes only lists, maps and sets among its items' types,
// and a list of those is never packed so). Anything else the VM's call, which looks at its items.
STENCIL(frzh) {
    const Slot& v = (*slot2At(base));
    if (v.kind != kKindObj || v.p[kObjType] != kTypeList || v.p[kObjCore] != ctxCore(base)) EXIT;
    const uint8_t* const pack = word<const uint8_t*>(v.p + kListPack);
    if (pack == nullptr || pack[kPackNullable] != 0) EXIT;
    const uint8_t store = pack[kPackStore];
    if (store != kStoreInts && store != kStoreFloats && store != kStoreBools && store != kStoreNarrow) EXIT;
    const_cast<uint8_t*>(v.p)[kObjFrozen] = 1;
    std::memcpy(&(*slotAt(base)), &v, sizeof(Slot));
    NEXT;
}

// TAG_COLLECTION on a list given by a call (a frozen() and the like, whose result the compiler tags with the type the
// checker worked out): the list in slot ww_slot already of that type, ww_ki (the place's cache, made the first
// time), so nothing to do; anything else the VM's, which gives it the type.
STENCIL(tagsame) {
    const Slot& v = (*slotAt(base));
    if (v.kind != kKindObj || v.p[kObjType] != kTypeList || word<uint64_t>(v.p + kListType) != static_cast<uint64_t>(ww_ki)) EXIT;
    NEXT;
}
// CHECK_RETURN of a list's type: the result in slot ww_slot a list, a frozen one where ww_ki's bit 1 is set, or
// null where its bit 2 is (`List<T>?`); anything else the VM's, which throws where it does not fit.
STENCIL(chkretl) {
    const Slot& v = (*slotAt(base));
    if (v.kind == kKindNull) {
        if ((ww_ki & 2) == 0) EXIT;
        NEXT;
    }
    if (v.kind != kKindObj || v.p[kObjType] != kTypeList || ((ww_ki & 1) != 0 && v.p[kObjFrozen] == 0)) EXIT;
    NEXT;
}

// fa = a number read from a slot, an int made a float: the other operand of a float's
// arithmetic, whatever it is (an int beside a float makes a float); anything else the VM's.
#define NUMF(a, ...)                                                            \
    STENCIL(numf_##a) {                                                         \
        const Slot& v = (*slotAt(base));                                        \
        if (v.kind == kKindFloat) f##a = v.d;                                   \
        else if (v.kind == kKindInt) f##a = static_cast<double>(v.i);           \
        else EXIT;                                                              \
        NEXT;                                                                   \
    }
F_W(NUMF, x)
// Two slots each checked to hold an int or a float, at least one of them a float (0.10.00006): what +, -, * and / of them give is a float's.
STENCIL(eitherf) {
    const uint8_t a = (*slotAt(base)).kind, b = (*slot2At(base)).kind;
    if (!((a == kKindFloat && (b == kKindFloat || b == kKindInt)) || (a == kKindInt && b == kKindFloat))) EXIT;
    NEXT;
}
// A slot checked to hold a byte (what the region takes a slot entered as a byte to hold).
STENCIL(chkbyk) {
    if ((*slotAt(base)).kind != kKindByte) EXIT;
    NEXT;
}

// ---- Fields ----

// A field of the object of a class in slot ww_slot, where the cache word at ww_ki (an
// address: the place's cache, which the VM fills) says it is, its layout the one the cache
// saw; read where the object's core may read it (or change it, `change`: its own core's).
// Null where not: the VM's.
INLINE uint8_t* fieldAt(const Slot& s, Frame base, bool change, uint64_t& seen) {
    if (s.kind != kKindObj || s.p[kObjType] != kTypeInstance) return nullptr;
    seen = *reinterpret_cast<const volatile uint64_t*>(ww_ki);
    if (static_cast<uint32_t>(seen >> 32) != word<uint32_t>(s.p + kInstShape)) {
        // Another layout than the cache saw (an object of another class, a subclass): where the step knows the
        // field's name (ww_ret), a read finds it in this one as the VM would, the cache made for it (fieldSeen). A
        // narrow field's word (the top bit) the VM's each time.
        // (A write too, 0.9.50371: fieldSet's word; its name with setpv's way in its low bits, none for its way 2.)
        const int64_t name = (ww_ret & 15) == 2 ? 0 : ww_ret & ~int64_t{15};
        if (name == 0 || (seen >> 63) != 0 || ctx->shared->fieldSeen == nullptr) return nullptr;
        seen = (change ? ctx->shared->fieldSet : ctx->shared->fieldSeen)(ctx->vm, s.p, reinterpret_cast<const void*>(name), reinterpret_cast<void*>(ww_ki));
        if (seen == 0 || static_cast<uint32_t>(seen >> 32) != word<uint32_t>(s.p + kInstShape)) return nullptr;
    }
    const uint8_t core = s.p[kObjCore];
    if (change ? core != ctxCore(base) : (core != 0 && core != ctxCore(base))) return nullptr;
    return const_cast<uint8_t*>(s.p) + ((seen >> 16) & 0xFFFF);
}
// A field read as a number of kind `kind`: kept as its payload alone, or as a value.
INLINE bool numberField(const uint8_t* at, uint64_t seen, uint8_t kind, uint64_t& bits) {
    if ((seen & 0x80) != 0) {
        if ((seen & 3) != kind) return false;
    } else {
        if (at[0] != kind) return false;
        at += 8;
    }
    std::memcpy(&bits, at, 8);
    return true;
}
// A number written to a field, as the VM's SetProp does at once: kept as its payload alone (its
// kind the field's, the field not one set only once and set already), or as a value of a field
// declared with no type or that number's type; anything else the VM's.
INLINE bool setNumberField(const Slot& s, Frame base, uint8_t kind, uint8_t typeId, uint64_t bits) {
    uint64_t seen;
    uint8_t* at = fieldAt(s, base, true, seen);
    if (at == nullptr) return false;
    if ((seen & 0x80) != 0) {
        if ((seen & 3) != kind) return false;
        const uint32_t bit = (seen >> 8) & 0xFF;
        uint8_t* data = const_cast<uint8_t*>(s.p) + kInstData;
        const bool hasOne = (seen & 0x20) != 0 && (data[bit / 8] >> (bit % 8) & 1) != 0;
        if ((seen & 0x40) != 0 && hasOne) return false;
        std::memcpy(at, &bits, 8);
        if ((seen & 0x20) != 0) data[bit / 8] |= static_cast<uint8_t>(1u << (bit % 8));
        return true;
    }
    if ((seen & 2) != 0 || ((seen & 1) != 0 && at[0] != kKindUndefined)) return false;
    const uint8_t type = static_cast<uint8_t>(seen >> 8);
    if (type != 0 && type != typeId && !(type == 3 /* kTypeNumber */ && kind != kKindBool)) return false;
    Slot v;
    std::memset(&v, 0, sizeof v);
    v.kind = kind;
    std::memcpy(&v.i, &bits, 8);
    std::memcpy(at, &v, sizeof v);
    return true;
}
#define GETPF(a, ...)                                                           \
    STENCIL(getpf_##a) {                                                        \
        uint64_t seen, bits;                                                    \
        const uint8_t* at = fieldAt((*slotAt(base)), base, false, seen);         \
        if (at == nullptr || !numberField(at, seen, kKindFloat, bits)) EXIT;    \
        { double d_; std::memcpy(&d_, &bits, 8); f##a = d_; }                                           \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(setpf_##a) {                                                        \
        uint64_t bits;                                                          \
        { const double d_ = f##a; std::memcpy(&bits, &d_, 8); }                                           \
        if (!setNumberField((*slotAt(base)), base, kKindFloat, kTypeIdFloat, bits)) EXIT; \
        NEXT;                                                                   \
    }
F_W(GETPF, x)
#define GETPI(a, ...)                                                           \
    STENCIL(getpi_##a) {                                                        \
        uint64_t seen, bits;                                                    \
        const uint8_t* at = fieldAt((*slotAt(base)), base, false, seen);         \
        if (at == nullptr || !numberField(at, seen, kKindInt, bits)) EXIT;      \
        i##a = static_cast<int64_t>(bits);                                      \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(setpi_##a) {                                                        \
        if (!setNumberField((*slotAt(base)), base, kKindInt, kTypeIdInt, static_cast<uint64_t>(i##a))) EXIT; \
        NEXT;                                                                   \
    }
I_A(GETPI, x)
// A value written whole to a field kept as a value with no type, no other bit in the cache's word (2026-12-03,
// `h.mode = m`, an enum's entry), as the VM's quick SetProp writes one: slot ww_slot's object's field = slot
// ww_slot2's value; anything else the VM's.
STENCIL(setpv) {
    uint64_t seen;
    uint8_t* at = fieldAt((*slotAt(base)), base, true, seen);
    const Slot& v = *slot2At(base);
    if (at == nullptr || v.kind == kKindRef || v.kind == kKindUndefined) EXIT;
    // (ww_ret 2 in its low byte, 0.9.50277: a field typed a list, a map, bytes or a range, as matchesType takes one: the cache's
    // type word (bits 0 to 15) as bits 8 to 23 say, the value null where bit 32 says it may be, else an object of the ObjType
    // in bits 24 to 31 (0xFF: any value, a val with no type); a val (the word's bit 0) only while it has no value yet, as
    // checkFieldAssignment and the VM's quick way say. Jade's GridPane.Tracks' `val colPref = List(nc) { 0 }`.)
    if ((ww_ret & 15) == 2) {
        const uint64_t want = (static_cast<uint64_t>(ww_ret) >> 8) & 0xFFFF;
        const uint64_t objType = (static_cast<uint64_t>(ww_ret) >> 24) & 0xFF;
        if ((seen & 0xFFFF) != want || ((seen & 1) != 0 && at[0] != kKindUndefined)) EXIT;
        if (objType != 0xFF && (v.kind == kKindNull ? ((static_cast<uint64_t>(ww_ret) >> 32) & 1) == 0 : v.kind != kKindObj || v.p[kObjType] != objType))
            EXIT;
        std::memcpy(at, &v, sizeof(Slot));
        NEXT;
    }
    // (ww_ret 1: or typed Number, 3 /* kTypeNumber */ in bits 8 to 15, the value an int or a float, 0.9.50277.)
    // (A val typed so too, while it has no value yet, 0.9.50371: Jade's Canvas's `val scale : Number`.)
    if ((seen & 0xFFFF) != 0 && !((ww_ret & 15) == 1 && (seen & 0xFFFE) == 0x0300 && ((seen & 1) == 0 || at[0] == kKindUndefined) &&
                                  (v.kind == kKindInt || v.kind == kKindFloat)))
        EXIT;
    std::memcpy(at, &v, sizeof(Slot));
    NEXT;
}
// A bool written to a field (2026-12-03, toww's `jumped = false`), as the VM's quick SetProp writes one: kept as its
// payload alone (1 or 0) or as a value typed bool, as setpi writes an int; slot ww_slot2's value a bool, else the VM's.
STENCIL(setpb) {
    const Slot& v = *slot2At(base);
    if (v.kind != kKindBool) EXIT;
    uint8_t b;
    std::memcpy(&b, &v.i, 1);
    if (!setNumberField((*slotAt(base)), base, kKindBool, 5 /* kTypeBool */, b != 0 ? 1 : 0)) EXIT;
    NEXT;
}
// A field of a class's type written whole (2026-12-03, toww's `prevOp = op`), which the VM checks each time (no
// quick way): ww_ki the layout of the object the region saw (bits 32 up) and the field's place in it (bits 16 to
// 31); ww_ret the field's class, bit 0 set where it may be null, bit 1 a val. Slot ww_slot's object of that layout, this core's;
// slot ww_slot2's value null where the type allows it, else an object of that class or of one whose parent it is
// (toww's `Instruction`, an enum class whose objects are its cases'; one further down the VM's). Anything else the
// VM's.
STENCIL(setpc) {
    const Slot& o = *slotAt(base);
    const uint64_t seen = static_cast<uint64_t>(ww_ki);
    if (o.kind != kKindObj || o.p[kObjType] != kTypeInstance || word<uint32_t>(o.p + kInstShape) != static_cast<uint32_t>(seen >> 32) ||
        o.p[kObjCore] != ctxCore(base))
        EXIT;
    const Slot& v = *slot2At(base);
    const int64_t type = ww_ret & ~int64_t{3};
    if (v.kind == kKindNull) {
        if ((ww_ret & 1) == 0) EXIT;
    } else if (const uint32_t small = static_cast<uint32_t>(seen & 0xFFFF); small != 0) {
        // (A value type's, 0.10.00006, its number in bits 0 to 15: a value kept in itself, or one in a box.)
        if (v.kind == kKindSmall) {
            uint64_t head;
            std::memcpy(&head, &v, 8);
            if (static_cast<uint32_t>(head >> 32) != small) EXIT;
        } else if (v.kind != kKindObj || v.p[kObjType] != kTypeValue || word<int64_t>(v.p + kPlaceClass) != type) {
            EXIT;
        }
    } else {
        if (v.kind != kKindObj || v.p[kObjType] != kTypeInstance) EXIT;
        const uint8_t* const cls = word<const uint8_t*>(v.p + kInstClass);
        if (reinterpret_cast<int64_t>(cls) != type && word<int64_t>(cls + kClassSuper) != type) EXIT;
    }
    uint8_t* const to = const_cast<uint8_t*>(o.p) + ((seen >> 16) & 0xFFFF);
    if ((ww_ret & 2) != 0 && to[0] != kKindUndefined) EXIT;  // (a val: its first value alone)
    std::memcpy(to, &v, sizeof(Slot));
    NEXT;
}
// ia = the size of the list or bytes in slot ww_slot, as `size` gives it (a while loop's
// `i < items.size`); anything else the VM's.
INLINE bool sizeOf(const Slot& s, Frame base, int64_t& out) {
    if (s.kind != kKindObj) return false;
    const uint8_t* o = s.p;
    if (o[kObjType] == kTypeString) {  // its characters (2026-11-16): a string never changes, whoever holds it
        out = word<int64_t>(o + kStringLength);
        return true;
    }
    if (!mayRead(o, base)) return false;
    if (o[kObjType] == kTypeBytes) {
        out = word<const uint8_t*>(o + kBytesData + 8) - word<const uint8_t*>(o + kBytesData);
        return true;
    }
    // A map's or a set's live entries (2026-12-05, `isEmpty()` of toww's `memWatches`); a set that is a view of a map's
    // keys, values or entries has as many as the map.
    if (o[kObjType] == kTypeMapObj || o[kObjType] == kTypeSetObj) {
        const uint8_t* const viewOf = o[kObjType] == kTypeSetObj ? word<const uint8_t*>(o + kSetViewOf) : nullptr;
        out = word<uint32_t>((viewOf != nullptr ? viewOf : o) + kTableAt + kTableLive);
        return true;
    }
    if (o[kObjType] != kTypeList) return false;
    const uint8_t* pack = word<const uint8_t*>(o + kListPack);
    if (pack != nullptr) {
        out = static_cast<int64_t>(word<uint64_t>(pack + kPackCount));
        return true;
    }
    out = (word<const uint8_t*>(o + kListItems + 8) - word<const uint8_t*>(o + kListItems)) / kValueSize;
    return true;
}
#define SIZEW(a, ...)                                                           \
    STENCIL(sizew_##a) {                                                        \
        int64_t v;                                                              \
        if (!sizeOf((*slotAt(base)), base, v)) EXIT;                             \
        i##a = v;                                                               \
        NEXT;                                                                   \
    }
I_A(SIZEW, x)

// A field of any kind copied to slot ww_slot2, as the VM copies it (no value held elsewhere). A Ref (a value kept
// inside the object) where ww_kf is not 0: GET_OWN_REF's and GET_PROP_REF's, which the VM copies so (0.9.50277).
STENCIL(getpv) {
    uint64_t seen;
    const uint8_t* at = fieldAt((*slotAt(base)), base, false, seen);
    if (at == nullptr) EXIT;
    if ((seen & 0x80) != 0) {
        uint64_t bits;
        std::memcpy(&bits, at, 8);
        storeSlot2At(base, static_cast<uint8_t>(seen & 3), bits);
        NEXT;
    }
    if ((at[0] == kKindRef && ww_kf == 0) || at[0] == kKindUndefined) EXIT;
    std::memcpy(&(*slot2At(base)), at, sizeof(Slot));
    NEXT;
}
// A narrow field (a char, a byte, a storage width: G20) copied to slot ww_slot2 as the VM's narrowRead reads it (0.9.50297: Snippy's
// lexer's `c == f.quote`, a char field, which every other step left to the VM): the place's cache (ww_ki) holding the object's class's
// shape with the top bit set (VM::narrowEntry), its payload's place and what it keeps; an object of another class, or another core's, the VM's.
STENCIL(getpn) {
    const Slot& s = *slotAt(base);
    if (s.kind != kKindObj || s.p[kObjType] != kTypeInstance) EXIT;
    const uint64_t seen = *reinterpret_cast<const volatile uint64_t*>(ww_ki);
    if ((seen >> 63) == 0 || static_cast<uint32_t>(seen >> 32) != (word<uint32_t>(s.p + kInstShape) | 0x80000000u)) EXIT;
    if (s.p[kObjCore] != 0 && s.p[kObjCore] != ctxCore(base)) EXIT;
    const uint8_t* const at = s.p + ((seen >> 16) & 0xFFFF);
    switch (seen & 7) {  // (Narrow's order: None, Byte, Char, Int16, Int32, Uint16, Uint32, Float32)
        case 1: storeSlot2At(base, kKindByte, *at); break;
        case 2: storeSlot2At(base, kKindChar, word<uint32_t>(at)); break;
        case 3: storeSlot2At(base, kKindInt, static_cast<uint64_t>(static_cast<int64_t>(word<int16_t>(at)))); break;
        case 4: storeSlot2At(base, kKindInt, static_cast<uint64_t>(static_cast<int64_t>(word<int32_t>(at)))); break;
        case 5: storeSlot2At(base, kKindInt, word<uint16_t>(at)); break;
        case 6: storeSlot2At(base, kKindInt, word<uint32_t>(at)); break;
        case 7: {
            const double d = word<float>(at);
            uint64_t bits;
            std::memcpy(&bits, &d, 8);
            storeSlot2At(base, kKindFloat, bits);
            break;
        }
        default: EXIT;
    }
    NEXT;
}

// ---- A for over a list ----

// The iterator in slot ww_slot over a list: the iterator, and the list in `list`.
INLINE uint8_t* listIterator(const Slot& s, const uint8_t*& list) {
    if (s.kind != kKindObj || s.p[kObjType] != kTypeIterator) return nullptr;
    const Slot& source = *reinterpret_cast<const Slot*>(s.p + kIterSource);
    if (source.kind != kKindObj || source.p[kObjType] != kTypeList) return nullptr;
    list = source.p;
    return const_cast<uint8_t*>(s.p);
}
// Item `index` of such a list (plainStore, the index in range) as the VM reads it, a value in
// slot `to`: null where its bit says so (2026-11-16).
INLINE void plainItem(Slot* to, const uint8_t* pack, uint64_t index) {
    if (pack[kPackNullable] != 0 && (word<const uint64_t*>(pack + kPackNulls)[index / 64] >> (index % 64) & 1) != 0) {
        storeSlot(to, 0, kKindNull, 0);
        return;
    }
    const uint8_t* const at = word<const uint8_t*>(pack + kPackBlock);
    const uint8_t store = pack[kPackStore];
    if (store == kStoreBools) storeSlot(to, 0, kKindBool, at[index] != 0);
    else storeSlot(to, 0, store == kStoreInts ? kKindInt : kKindFloat, word<uint64_t>(at + index * 8));
}
// Slot ww_slot2 = item ic (or item K) of the list in slot ww_slot, as a value: of a list kept as
// values, a copy; of packed ints, floats or bools, any of them null, the item or null
// (2026-11-16: `val n = ints[i]` of a List<int?>). The item in range; anything else the VM's.
INLINE bool valueItem(Frame base, int64_t index) {
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList || !mayRead(s.p, base)) return false;
    const uint8_t* const list = s.p;
    if (const uint8_t* pack = word<const uint8_t*>(list + kListPack)) {
        if (!plainStore(pack) || static_cast<uint64_t>(index) >= word<uint64_t>(pack + kPackCount)) return false;
        plainItem(&(*slot2At(base)), pack, static_cast<uint64_t>(index));
        return true;
    }
    const Slot* first = word<const Slot*>(list + kListItems);
    const Slot* last = word<const Slot*>(list + kListItems + 8);
    if (static_cast<uint64_t>(index) >= static_cast<uint64_t>(last - first)) return false;
    std::memcpy(&(*slot2At(base)), first + index, sizeof(Slot));
    return true;
}
#define IDXV(c, ...)                                                            \
    STENCIL(idxv_##c) {                                                         \
        if (!valueItem(base, i##c)) EXIT;                                  \
        NEXT;                                                                   \
    }
I_A(IDXV, x)
STENCIL(idxvk) {
    if (!valueItem(base, ww_ki)) EXIT;
    NEXT;
}
// Item ic of the list kept as values in slot ww_slot = the value in slot ww_slot2, whole, as the VM's listSet writes
// it (2026-12-07): the list its core's own, not frozen, not the one lent to the section, the item in range, the value
// no Ref (which the VM's own() makes a value of). Anything else the VM's.
INLINE bool setValueItem(Frame base, int64_t index) {
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj) return false;
    const uint8_t* const o = s.p;
    if (o[kObjType] != kTypeList || o[kObjCore] != ctxCore(base) || o[kObjFrozen] != 0 || o == ctxBand(base)) return false;
    if (word<const uint8_t*>(o + kListPack) != nullptr) return false;
    Slot* const first = word<Slot*>(o + kListItems);
    const Slot* const last = word<const Slot*>(o + kListItems + 8);
    if (static_cast<uint64_t>(index) >= static_cast<uint64_t>(last - first)) return false;
    const Slot& v = (*slot2At(base));
    if (v.kind == kKindRef) return false;
    std::memcpy(first + index, &v, sizeof(Slot));
    return true;
}
#define SETV(c, ...)                                                            \
    STENCIL(setv_##c) {                                                         \
        if (!setValueItem(base, i##c)) EXIT;                                    \
        NEXT;                                                                   \
    }
I_A(SETV, x)
// The item of the list in slot ww_slot at the int in slot ww_ki given the value in slot ww_slot2 where that is a Ref to the
// item itself (0.9.5235: the in-place form, `items[i] = f(items[i])`, its result made in the item, std's
// __parallelReplace): nothing to write. The list not frozen, its core's own or the item one of the band lent to the core,
// as the VM's SET_INDEX asks. Anything else the VM's.
STENCIL(setsame) {
    const Slot& at = base[ww_ki];
    if (at.kind != kKindInt) EXIT;
    const int64_t index = at.i;
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj || index < 0) EXIT;
    const uint8_t* const o = s.p;
    if (o[kObjType] != kTypeList || o[kObjFrozen] != 0) EXIT;
    if (o == ctxBand(base) ? !bandItem(o, static_cast<uint64_t>(index), base) : o[kObjCore] != ctxCore(base)) EXIT;
    const Slot& v = (*slot2At(base));
    uint64_t head;
    std::memcpy(&head, &v, 8);
    if (head != (static_cast<uint64_t>(kKindRef) | static_cast<uint64_t>(index) << 32) || v.p != o) EXIT;
    NEXT;
}
// The next item of a list kept as values, to slot ww_slot2; to the jump's target where there
// are no more.
STENCIL(iterv) {
    const uint8_t* list;
    uint8_t* it = listIterator((*slotAt(base)), list);
    if (it == nullptr) EXIT;
    // (A piece's band only, none once its section is cancelled, 0.9.50277: ObjIterator::end and ::stop, the VM's IterNext.)
    if (word<uint64_t>(it + kIterIndex) >= word<uint64_t>(it + kIterEnd)) JUMP;
    if (const uint8_t* const stop = word<const uint8_t*>(it + kIterStop); stop != nullptr && *stop != 0) JUMP;
    if (const uint8_t* pack = word<const uint8_t*>(list + kListPack)) {
        if (pack[kPackStore] == kStoreItems) {
            // A value type's items kept in the value itself (a Color), any of them null: a Small
            // value of each, as the VM's smallFrom makes it (2026-11-16: a List<any?> given a
            // List<Color?> after a List<int?>). Not where the items keep a type of their own, or
            // the list's item type has type arguments (the VM numbers those).
            if (!mayRead(list, base) || word<const void*>(pack + kPackItemType) != nullptr || word<uint32_t>(pack + kPackTypeSlot) != 0) EXIT;
            const uint8_t* const cls = word<const uint8_t*>(pack + kPackItemClass);
            const uint32_t id = word<uint32_t>(cls + kClassSmallId);
            const uint32_t width = word<uint32_t>(pack + kPackWidth);
            if (id == 0 || width > 8) EXIT;
            if (const uint8_t* const made = word<const uint8_t*>(list + kListType)) {
                const uint8_t* const first = word<const uint8_t*>(made + kTypeInfoArgs);
                if (word<const uint8_t*>(made + kTypeInfoArgs + 8) - first == 8) {
                    const uint8_t* const arg = word<const uint8_t*>(first);
                    if (word<const uint8_t*>(arg + kTypeInfoCls) == cls && word<const uint8_t*>(arg + kTypeInfoArgs + 8) != word<const uint8_t*>(arg + kTypeInfoArgs))
                        EXIT;
                }
            }
            const uint64_t index = word<uint64_t>(it + kIterIndex);
            if (index >= word<uint64_t>(pack + kPackCount)) JUMP;
            if (nullItem(pack, index)) {
                storeSlot(&(*slot2At(base)), 0, kKindNull, 0);
            } else {
                const uint8_t* const from = word<const uint8_t*>(pack + kPackBlock) + index * width;
                uint64_t bits = 0;
                for (uint32_t k = 0; k < width; k++) bits |= static_cast<uint64_t>(from[k]) << (8 * k);
                putValue(&(*slot2At(base)), kKindSmall | static_cast<uint64_t>(id) << 32, bits);
            }
            const uint64_t next = index + 1;
            std::memcpy(it + kIterIndex, &next, 8);
            NEXT;
        }
        // Packed ints, floats or bools, any of them null (2026-11-16: a for over a List<int?>).
        if (!plainStore(pack) || !mayRead(list, base)) EXIT;
        const uint64_t index = word<uint64_t>(it + kIterIndex);
        if (index >= word<uint64_t>(pack + kPackCount)) JUMP;
        plainItem(&(*slot2At(base)), pack, index);
        const uint64_t next = index + 1;
        std::memcpy(it + kIterIndex, &next, 8);
        NEXT;
    }
    const Slot* first = word<const Slot*>(list + kListItems);
    const Slot* last = word<const Slot*>(list + kListItems + 8);
    const uint64_t index = word<uint64_t>(it + kIterIndex);
    if (index >= static_cast<uint64_t>(last - first)) JUMP;
    std::memcpy(&(*slot2At(base)), first + index, sizeof(Slot));
    const uint64_t next = index + 1;
    std::memcpy(it + kIterIndex, &next, 8);
    NEXT;
}
// The next item of what the iterator in slot ww_slot goes through, whatever that is, to slot ww_slot2 (ww_ki 1: ITER_NEXT_REF, a Ref to a value
// type's item); to the jump's target where there are no more. A list kept as values here, any other by the VM's code (RegionShared::iterNext).
STENCIL(iternext) {
    const uint8_t* list;
    if (uint8_t* const it = listIterator((*slotAt(base)), list); it != nullptr && word<const uint8_t*>(list + kListPack) == nullptr) {
        const uint64_t index = word<uint64_t>(it + kIterIndex);
        if (index >= word<uint64_t>(it + kIterEnd)) JUMP;
        if (const uint8_t* const stop = word<const uint8_t*>(it + kIterStop); stop != nullptr && *stop != 0) JUMP;
        const Slot* const first = word<const Slot*>(list + kListItems);
        const Slot* const last = word<const Slot*>(list + kListItems + 8);
        if (index >= static_cast<uint64_t>(last - first)) JUMP;
        std::memcpy(&(*slot2At(base)), first + index, sizeof(Slot));
        const uint64_t next = index + 1;
        std::memcpy(it + kIterIndex, &next, 8);
        NEXT;
    }
    const int more = ctx->shared->iterNext(ctx->vm, &(*slotAt(base)), &(*slot2At(base)), ww_ki);
    if (more < 0) EXIT;
    if (more == 0) JUMP;
    NEXT;
}
// The next item of a packed list of floats (ints), none null, into fa (ia), where the list is
// not the one lent to a parallel section's core.
INLINE const uint8_t* packedIterator(const Slot& s, uint8_t store, Frame base, uint8_t*& it) {
    const uint8_t* list;
    it = listIterator(s, list);
    if (it == nullptr || list == ctxBand(base)) return nullptr;
    return packOf(list, store);
}
#define ITERF(a, ...)                                                           \
    STENCIL(iterf_##a) {                                                        \
        uint8_t* it;                                                            \
        const uint8_t* pack = packedIterator((*slotAt(base)), kStoreFloats, base, it); \
        if (pack == nullptr) EXIT;                                              \
        const uint64_t index = word<uint64_t>(it + kIterIndex);                 \
        if (index >= word<uint64_t>(pack + kPackCount)) JUMP;                   \
        f##a = word<double>(word<const uint8_t*>(pack + kPackBlock) + index * 8); \
        const uint64_t next = index + 1;                                        \
        std::memcpy(it + kIterIndex, &next, 8);                                 \
        NEXT;                                                                   \
    }
F_W(ITERF, x)
// (Or a range's next number, 0.9.50321, as the VM's IterNext gives it: JadeProbe's `for i in positions` of a parallelChunks piece, the VM's
// each time round before. WW_RANGE_ITEMS_VM=1: the VM's, as before, regions.cpp choosing iterv.)
INLINE uint8_t* rangeIterator(const Slot& s) {
    if (s.kind != kKindObj || s.p[kObjType] != kTypeIterator) return nullptr;
    const Slot& source = *reinterpret_cast<const Slot*>(s.p + kIterSource);
    return source.kind == kKindObj && source.p[kObjType] == kTypeRange ? const_cast<uint8_t*>(s.p) : nullptr;
}
#define ITERI(a, ...)                                                           \
    STENCIL(iteri_##a) {                                                        \
        uint8_t* it;                                                            \
        const uint8_t* pack = packedIterator((*slotAt(base)), kStoreInts, base, it); \
        if (pack == nullptr) {                                                  \
            uint8_t* const r = rangeIterator((*slotAt(base)));                  \
            if (r == nullptr) EXIT;                                             \
            const int64_t left = word<int64_t>(r + kIterRemaining);             \
            if (left <= 0) JUMP;                                                \
            const int64_t at = word<int64_t>(r + kIterNextValue);               \
            const uint8_t* const range = word<const uint8_t*>(r + kIterSource + 8); \
            const int64_t then = static_cast<int64_t>(static_cast<uint64_t>(at) + word<uint64_t>(range + kRangeStep)); \
            const int64_t fewer = left - 1;                                     \
            std::memcpy(r + kIterRemaining, &fewer, 8);                         \
            std::memcpy(r + kIterNextValue, &then, 8);                          \
            i##a = at;                                                          \
            NEXT;                                                               \
        }                                                                       \
        const uint64_t index = word<uint64_t>(it + kIterIndex);                 \
        if (index >= word<uint64_t>(pack + kPackCount)) JUMP;                   \
        i##a = word<int64_t>(word<const uint8_t*>(pack + kPackBlock) + index * 8); \
        const uint64_t next = index + 1;                                        \
        std::memcpy(it + kIterIndex, &next, 8);                                 \
        NEXT;                                                                   \
    }
I_A(ITERI, x)
// The next item of a list of a value type's items, none null, where it is: a Ref to it in slot
// ww_slot2, as IterNextRef gives it (M9.5 B1).
STENCIL(iterref) {
    const uint8_t* list;
    uint8_t* it = listIterator((*slotAt(base)), list);
    if (it == nullptr) EXIT;
    const uint64_t index = word<uint64_t>(it + kIterIndex), end = word<uint64_t>(it + kIterEnd);
    // (The band lent to this core, where the iterator goes through no more of it than that: __parallelEach's, ObjIterator::end,
    // 2026-12-07. Once its section is cancelled, ObjIterator::stop, no more.)
    if (list == ctxBand(base) && (index < ctx->shared->bandFrom || end > ctx->shared->bandTo)) EXIT;
    const uint8_t* const pack = word<const uint8_t*>(list + kListPack);
    if (pack == nullptr || pack[kPackStore] != kStoreItems) EXIT;
    if (index >= word<uint64_t>(pack + kPackCount) || index >= end) JUMP;
    if (const volatile uint8_t* const stop = word<const volatile uint8_t*>(it + kIterStop); stop != nullptr && *stop != 0) JUMP;
    if (nullItem(pack, index)) {
        // A list whose items may be null (2026-11-16): null, as the VM's IterNextRef gives it.
        storeSlot(&(*slot2At(base)), 0, kKindNull, 0);
        const uint64_t next = index + 1;
        std::memcpy(it + kIterIndex, &next, 8);
        NEXT;
    }
    putValue(&(*slot2At(base)), kKindRef | index << 32, reinterpret_cast<uint64_t>(list));
    const uint64_t next = index + 1;
    std::memcpy(it + kIterIndex, &next, 8);
    NEXT;
}
// The next item of a list of the class ww_ki's items kept in the value itself (a Color), none
// null and none with a type of its own: a copy of its first (ww_slot2 & 0xFF) bytes, of the
// type numbered (ww_slot2 >> 32), to slot (ww_slot2 >> 8 & 0xFFFFFF) (M9.5 B1).
STENCIL(itersm) {
    uint8_t* it;
    const uint8_t* pack = packedIterator((*slotAt(base)), kStoreItems, base, it);
    if (pack == nullptr || word<int64_t>(pack + kPackItemClass) != ww_ki || word<const void*>(pack + kPackItemType) != nullptr ||
        word<uint32_t>(pack + kPackTypeSlot) != 0)
        EXIT;
    const uint64_t index = word<uint64_t>(it + kIterIndex);
    if (index >= word<uint64_t>(pack + kPackCount)) JUMP;
    const uint64_t what = static_cast<uint64_t>(ww_slot2);
    const uint8_t* from = word<const uint8_t*>(pack + kPackBlock) + index * word<uint32_t>(pack + kPackWidth);
    uint64_t bits = 0;
    for (uint32_t k = 0; k < (what & 0xFF); k++) bits |= static_cast<uint64_t>(from[k]) << (8 * k);
    putValue(&base[(what >> 8) & 0xFFFFFF], kKindSmall | (what >> 32) << 32, bits);
    const uint64_t next = index + 1;
    std::memcpy(it + kIterIndex, &next, 8);
    NEXT;
}

// null, true or false pushed: written to slot ww_slot as the VM writes them.
STENCIL(setnull) {
    storeSlotAt(base, 0, 0);
    NEXT;
}
// Slot ww_slot = the object ww_ret, which the region knows never changes (an enum's entry, kept by its class).
STENCIL(setobj) {
    storeSlotAt(base, kKindObj, static_cast<uint64_t>(ww_ret));
    NEXT;
}
// Slot ww_slot = the value whose two words are ww_ki and ww_ret (0.9.50371: a class's static val kept in the value itself, `Color.black`).
STENCIL(setraw) {
    putValue(slotAt(base), static_cast<uint64_t>(ww_ki), static_cast<uint64_t>(ww_ret));
    NEXT;
}
STENCIL(settrue) {
    storeSlotAt(base, kKindBool, 1);
    NEXT;
}
// Slot ww_slot = the char ww_ki (0.9.50297: Snippy's lexer's peekChar, `... : '\0'`, a char constant the VM's before).
STENCIL(setch) {
    storeSlotAt(base, kKindChar, static_cast<uint64_t>(ww_ki));
    NEXT;
}
STENCIL(setfalse) {
    storeSlotAt(base, kKindBool, 0);
    NEXT;
}

// ---- Lists looked at once, as a region starts ----

// A list's or bytes' items, looked at once where nothing in the region can change where they are
// or how many (no instruction the VM's in it; and the region is entered afresh after each way
// out): in the context's words 4k to 4k+3, its items' address, how many may be read, how many
// changed (0 where the object may not be, or is not what the region reads as), and what they are
// (1 ints, 2 floats, 3 bytes: a Bytes, or a List<byte>, whose items are kept as a Bytes keeps
// them, 2026-11-13). slot: the object; ww_ki: k.
INLINE void lookAt(const Slot& s, Frame base, int64_t k, bool floats) {
    uint64_t* h = ctx->lists + 4 * k;
    h[0] = h[1] = h[2] = h[3] = 0;
    uint64_t* const singles = h + 4 * kRegionLists;  // (native.h: 32-bit floats' counts)
    if (floats) singles[0] = singles[1] = singles[2] = singles[3] = 0;
    if (s.kind != kKindObj) return;
    const uint8_t* o = s.p;
    if (o[kObjType] == kTypeList) {
        const uint8_t* pack = packOf(o, floats ? kStoreFloats : kStoreInts);
        if (pack == nullptr && !floats) {
            const uint8_t* narrow = packOf(o, kStoreNarrow);
            const uint8_t which = narrow == nullptr ? 0 : narrow[kPackNarrow];
            if (which == kNarrowByte) {
                const uint64_t count = word<uint64_t>(narrow + kPackCount);
                h[0] = word<uint64_t>(narrow + kPackBlock);
                if (mayRead(o, base)) h[1] = count;
                if (o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0) h[2] = count;
                h[3] = 3;
            } else if (which >= kNarrowInt16 && which <= kNarrowUint32 && mayRead(o, base)) {
                // Two- or four-byte whole numbers: their counts 0 here, and in the fourth word
                // what hidxn and the others read (heldNarrow).
                h[0] = word<uint64_t>(narrow + kPackBlock);
                h[3] = kHeldNarrow + which | (o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0 ? 0x80 : 0) | word<uint64_t>(narrow + kPackCount) << 8;
            }
            return;
        }
        if (pack == nullptr) {
            // (Floats: a List<float32>'s, 0.9.50381, as the narrow whole numbers above: hidxn32f and the others.)
            if (const uint8_t* const narrow = float32sPack(o); narrow != nullptr && mayRead(o, base)) {
                h[0] = word<uint64_t>(narrow + kPackBlock);
                const uint64_t count = word<uint64_t>(narrow + kPackCount), changed = o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0 ? count : 0;
                h[3] = kHeldNarrow + kNarrowFloat32 | (o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0 ? 0x80 : 0) | count << 8;
                singles[0] = count, singles[1] = changed;
                singles[2] = count < 3 ? 0 : count - 3, singles[3] = changed < 3 ? 0 : changed - 3;
            }
            return;
        }
        const uint64_t count = word<uint64_t>(pack + kPackCount);
        h[0] = word<uint64_t>(pack + kPackBlock);
        if (mayRead(o, base)) h[1] = count;
        if (o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0) h[2] = count;
        h[3] = floats ? 2 : 1;
    } else if (!floats && o[kObjType] == kTypeBytes) {
        const uint8_t* first = word<const uint8_t*>(o + kBytesData);
        const uint8_t* end = word<const uint8_t*>(o + kBytesData + 8);
        const uint64_t count = static_cast<uint64_t>(end - first);
        h[0] = reinterpret_cast<uint64_t>(first);
        if (mayRead(o, base)) h[1] = count;
        if (o[kObjCore] == ctxCore(base)) h[2] = count;
        h[3] = 3;
    }
}
// A list of values looked at once (emitter plan part 11): its items' address and, where its core may read it, how many;
// nothing to be changed through it. Anything else nothing (each read through it then the VM's).
STENCIL(lookv) {
    uint64_t* h = ctx->lists + 4 * ww_ki;
    h[0] = h[1] = h[2] = h[3] = 0;
    const Slot& s = (*slotAt(base));
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList || word<const uint8_t*>(s.p + kListPack) != nullptr) {
        NEXT;
    }
    const Slot* first = word<const Slot*>(s.p + kListItems);
    const Slot* last = word<const Slot*>(s.p + kListItems + 8);
    h[0] = reinterpret_cast<uint64_t>(first);
    if (mayRead(s.p, base)) h[1] = static_cast<uint64_t>(last - first);
    h[3] = 5;
    NEXT;
}
// Slot ww_slot2 = item ic of the list of values held as ww_slot (lookv): its 16 bytes copied; out of range the VM's.
#define HIDXV(c, ...)                                                           \
    STENCIL(hidxv_##c) {                                                        \
        const uint64_t* h = heldList(base);                                     \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        std::memcpy(&(*slot2At(base)), reinterpret_cast<const Slot*>(h[0]) + i##c, sizeof(Slot)); \
        NEXT;                                                                   \
    }
I_A(HIDXV, x)
STENCIL(lookf) {
    lookAt((*slotAt(base)), base, ww_ki, true);
    NEXT;
}
// For the steps through 32-bit floats alone (0.10.00002): where they are and how many; nothing for any other list.
INLINE void lookAtSingles(const Slot& s, Frame base, int64_t k) {
    uint64_t* const h = ctx->lists + 4 * k;
    uint64_t* const singles = h + 4 * kRegionLists;
    h[0] = h[1] = h[2] = h[3] = singles[0] = singles[1] = singles[2] = singles[3] = 0;
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList) return;
    const uint8_t* const narrow = float32sPack(s.p);
    if (narrow == nullptr || !mayRead(s.p, base)) return;
    const uint64_t count = word<uint64_t>(narrow + kPackCount), changed = s.p[kObjCore] == ctxCore(base) && s.p[kObjFrozen] == 0 ? count : 0;
    h[0] = word<uint64_t>(narrow + kPackBlock);
    singles[0] = count, singles[1] = changed;
    singles[2] = count < 3 ? 0 : count - 3, singles[3] = changed < 3 ? 0 : changed - 3;
}
STENCIL(lookfs) {
    lookAtSingles((*slotAt(base)), base, ww_ki);
    NEXT;
}
// The same through 32-bit whole numbers alone (0.10.00002), a List<int32>'s: and word 3 as lookAt says it, for the steps that ask it.
INLINE void lookAtInt32s(const Slot& s, Frame base, int64_t k) {
    uint64_t* const h = ctx->lists + 4 * k;
    uint64_t* const singles = h + 4 * kRegionLists;
    h[0] = h[1] = h[2] = h[3] = singles[0] = singles[1] = singles[2] = singles[3] = 0;
    if (s.kind != kKindObj || s.p[kObjType] != kTypeList) return;
    const uint8_t* const narrow = packOf(s.p, kStoreNarrow);
    if (narrow == nullptr || narrow[kPackNarrow] != kNarrowInt32 || !mayRead(s.p, base)) return;
    const bool own = s.p[kObjCore] == ctxCore(base) && s.p[kObjFrozen] == 0;
    const uint64_t count = word<uint64_t>(narrow + kPackCount), changed = own ? count : 0;
    h[0] = word<uint64_t>(narrow + kPackBlock);
    h[3] = kHeldNarrow + kNarrowInt32 | (own ? 0x80 : 0) | count << 8;
    singles[0] = count, singles[1] = changed;
    singles[2] = count < 3 ? 0 : count - 3, singles[3] = changed < 3 ? 0 : changed - 3;
}
STENCIL(lookns) {
    lookAtInt32s((*slotAt(base)), base, ww_ki);
    NEXT;
}
STENCIL(lookw) {
    lookAt((*slotAt(base)), base, ww_ki, false);
    NEXT;
}
// A list looked at once (ww_ki) whose steps go through ints of eight bytes alone (0.10.00002): bytes are as no items.
STENCIL(lookints) {
    uint64_t* const h = ctx->lists + 4 * ww_ki;
    if (h[3] == 3) h[1] = h[2] = 0;
    NEXT;
}
// A List<bool> looked at once (2026-11-15): its bytes, how many may be read and changed, 4.
STENCIL(lookbool) {
    uint64_t* h = ctx->lists + 4 * ww_ki;
    h[0] = h[1] = h[2] = h[3] = 0;
    const Slot& s = (*slotAt(base));
    if (s.kind == kKindObj && s.p[kObjType] == kTypeList) {
        const uint8_t* o = s.p;
        if (const uint8_t* pack = packOf(o, kStoreBools)) {
            const uint64_t count = word<uint64_t>(pack + kPackCount);
            h[0] = word<uint64_t>(pack + kPackBlock);
            if (mayRead(o, base)) h[1] = count;
            if (o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0) h[2] = count;
            h[3] = 4;
        }
    }
    NEXT;
}
// Items read and written through what was looked at (k in ww_slot): the index checked
// against the count, nothing else.
#define HIDXF_B(c, a)                                                           \
    STENCIL(hidxf_##a##_##c) {                                                  \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        f##a = reinterpret_cast<const double*>(h[0])[i##c];                     \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetf_##a##_##c) {                                                  \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[2]) EXIT;                          \
        reinterpret_cast<double*>(h[0])[i##c] = f##a;                           \
        NEXT;                                                                   \
    }
#define HIDXF_A(a, ...) I_B(HIDXF_B, a)
F_W(HIDXF_A, x)
#define HIDXFK(a, ...)                                                          \
    STENCIL(hidxfk_##a) {                                                       \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(ww_ki) >= h[1]) EXIT;                       \
        f##a = reinterpret_cast<const double*>(h[0])[ww_ki];                  \
        NEXT;                                                                   \
    }
F_W(HIDXFK, x)
// Items at a register plus a constant (0.9.50382): `v[r + K]`, the addition in the item's address, with nothing
// kept of it. hchkat: leaving unless ia + K is within the list's items, how many may be read (ww_slot2 1) or
// changed (2): a row's lowest and highest checked once (ssa_clean.cpp's checkRows), its reads and writes then nothing.
#define HIDXOF_B(c, a)                                                          \
    STENCIL(hidxof_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[1]) EXIT;                                                   \
        f##a = reinterpret_cast<const double*>(h[0])[at];                       \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetof_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[2]) EXIT;                                                   \
        reinterpret_cast<double*>(h[0])[at] = f##a;                             \
        NEXT;                                                                   \
    }
#define HIDXOF_A(a, ...) I_B(HIDXOF_B, a)
F_W(HIDXOF_A, x)
#define HIDXOW_B(c, a)                                                          \
    STENCIL(hidxow_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[1]) EXIT;                                                   \
        i##a = h[3] == 3 ? reinterpret_cast<const uint8_t*>(h[0])[at] : reinterpret_cast<const int64_t*>(h[0])[at]; \
        NEXT;                                                                   \
    }
#define HIDXOW_A(a, ...) I_B(HIDXOW_B, a)
I_A(HIDXOW_A, x)
#define HSETOW_B(c, a)                                                          \
    STENCIL(hsetow_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                                     \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[2]) EXIT;                                                   \
        reinterpret_cast<int64_t*>(h[0])[at] = i##a;                            \
        NEXT;                                                                   \
    }
#define HSETOW_A(a, ...) I_B(HSETOW_B, a)
I_A(HSETOW_A, x)
#define HCHKAT(a, ...)                                                          \
    STENCIL(hchkat_##a) {                                                       \
        const uint64_t* const h = heldList(base);                               \
        const uint64_t at = static_cast<uint64_t>(i##a) + static_cast<uint64_t>(ww_ki); \
        if (ww_slot2 <= 2) {                                                    \
            if (at >= h[ww_slot2]) EXIT;                                        \
        } else {  /* a List<float32> (0.10.00002): 3 read, 4 changed; 5 and 6: the first of four */ \
            if (at >= h[4 * kRegionLists + ww_slot2 - 3]) EXIT;                 \
        }                                                                       \
        NEXT;                                                                   \
    }
I_A(HCHKAT, x)
#define HIDXW_B(c, a)                                                           \
    STENCIL(hidxw_##a##_##c) {                                                  \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        i##a = h[3] == 3 ? reinterpret_cast<const uint8_t*>(h[0])[i##c] : reinterpret_cast<const int64_t*>(h[0])[i##c]; \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetwi_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[2]) EXIT;                          \
        if (h[3] == 3) {                                                        \
            if (static_cast<uint64_t>(i##a) > 255) EXIT;                        \
            reinterpret_cast<uint8_t*>(h[0])[i##c] = static_cast<uint8_t>(i##a); \
        } else {                                                                \
            reinterpret_cast<int64_t*>(h[0])[i##c] = i##a;                      \
        }                                                                       \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetwb_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[2]) EXIT;                          \
        if (h[3] == 3) reinterpret_cast<uint8_t*>(h[0])[i##c] = static_cast<uint8_t>(i##a); \
        else reinterpret_cast<int64_t*>(h[0])[i##c] = i##a; /* a byte into ints: the int it is */ \
        NEXT;                                                                   \
    }
#define HIDXW_A(a, ...) I_B(HIDXW_B, a)
// Part 10: leaving unless ia <= ib (a loop's highest index against a list's size, before the loop).
#define CHKLE_B(b, a)                                                           \
    STENCIL(chkle_##a##_##b) {                                                  \
        if (i##a > i##b) EXIT;                                                  \
        NEXT;                                                                   \
    }
#define CHKLE_A(a, ...) I_B(CHKLE_B, a)
I_A(CHKLE_A, x)
I_A(HIDXW_A, x)
#define HIDXWK(a, ...)                                                          \
    STENCIL(hidxwk_##a) {                                                       \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(ww_ki) >= h[1]) EXIT;                       \
        i##a = h[3] == 3 ? reinterpret_cast<const uint8_t*>(h[0])[ww_ki] : reinterpret_cast<const int64_t*>(h[0])[ww_ki]; \
        NEXT;                                                                   \
    }
I_A(HIDXWK, x)
// A list of two- or four-byte whole numbers looked at once (2026-11-18), through steps of their
// own, so that the steps above stay as they were: lookAt leaves its counts 0 (where the steps
// above leave, should one meet it), and keeps in the fourth word kHeldNarrow + which, bit 7 set
// where it may be changed, and from bit 8 how many items may be read. A set of steps for each kind
// of item, the region's guess as it is made (hidxn16u reads a List<uint16>), so that each is a
// check and a load: one for every kind, choosing as it ran, read a word to choose by, compared
// three times, and had too few registers for it (the LZW loop's table, 2026-11-18). A list of
// another kind leaves for the VM.
INLINE bool heldNarrow(const uint64_t* h, uint64_t index, uint64_t which) {
    const uint64_t w = h[3];
    return (w & 0x7F) == kHeldNarrow + which && index < (w >> 8);
}
INLINE bool heldNarrowToChange(const uint64_t* h, uint64_t index, uint64_t which) {
    const uint64_t w = h[3];
    return (w & 0xFF) == (kHeldNarrow + which | 0x80) && index < (w >> 8);
}
template <class T>
INLINE int64_t heldItem(const uint64_t* h, uint64_t index) {
    T v;
    std::memcpy(&v, reinterpret_cast<const uint8_t*>(h[0]) + index * sizeof(T), sizeof(T));
    return v;
}
// An int set as such an item: false where it does not fit (the VM's, which says so).
template <class T>
INLINE bool setHeldItem(const uint64_t* h, uint64_t index, int64_t v) {
    const T t = static_cast<T>(v);
    if (static_cast<int64_t>(t) != v) return false;
    std::memcpy(reinterpret_cast<uint8_t*>(h[0]) + index * sizeof(T), &t, sizeof(T));
    return true;
}
#define HIDXN_KIND(c, a, n, which, T)                                           \
    STENCIL(hidxn##n##_##a##_##c) {                                             \
        const uint64_t* h = heldList(base);                         \
        if (!heldNarrow(h, static_cast<uint64_t>(i##c), which)) EXIT;           \
        i##a = heldItem<T>(h, static_cast<uint64_t>(i##c));                     \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetni##n##_##a##_##c) {                                            \
        const uint64_t* h = heldList(base);                         \
        if (!heldNarrowToChange(h, static_cast<uint64_t>(i##c), which) ||       \
            !setHeldItem<T>(h, static_cast<uint64_t>(i##c), i##a)) EXIT;        \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetnb##n##_##a##_##c) {                                            \
        const uint64_t* h = heldList(base);                         \
        if (!heldNarrowToChange(h, static_cast<uint64_t>(i##c), which)) EXIT;   \
        setHeldItem<T>(h, static_cast<uint64_t>(i##c), i##a); /* a byte fits */ \
        NEXT;                                                                   \
    }
#define HIDXN_B(c, a)                                                           \
    HIDXN_KIND(c, a, 16s, kNarrowInt16, int16_t)                                \
    HIDXN_KIND(c, a, 16u, kNarrowUint16, uint16_t)                              \
    HIDXN_KIND(c, a, 32s, kNarrowInt32, int32_t)                                \
    HIDXN_KIND(c, a, 32u, kNarrowUint32, uint32_t)
#define HIDXN_A(a, ...) I_B(HIDXN_B, a)
I_A(HIDXN_A, x)
#define HIDXNK_KIND(a, n, which, T)                                             \
    STENCIL(hidxnk##n##_##a) {                                                  \
        const uint64_t* h = heldList(base);                         \
        if (!heldNarrow(h, static_cast<uint64_t>(ww_ki), which)) EXIT;        \
        i##a = heldItem<T>(h, static_cast<uint64_t>(ww_ki));                  \
        NEXT;                                                                   \
    }
#define HIDXNK(a, ...)                                                          \
    HIDXNK_KIND(a, 16s, kNarrowInt16, int16_t)                                  \
    HIDXNK_KIND(a, 16u, kNarrowUint16, uint16_t)                                \
    HIDXNK_KIND(a, 32s, kNarrowInt32, int32_t)                                  \
    HIDXNK_KIND(a, 32u, kNarrowUint32, uint32_t)
I_A(HIDXNK, x)
// The same for a List<float32>'s 32-bit floats (0.9.50381): read as floats, set rounded to the nearest.
#define HIDXNF_B(c, a)                                                          \
    STENCIL(hidxn32f_##a##_##c) {                                               \
        const uint64_t* h = heldList(base);                                     \
        if (static_cast<uint64_t>(i##c) >= h[4 * kRegionLists]) EXIT;           \
        f##a = float32At(reinterpret_cast<const uint8_t*>(h[0]), static_cast<uint64_t>(i##c)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetn32f_##a##_##c) {                                               \
        const uint64_t* h = heldList(base);                                     \
        if (static_cast<uint64_t>(i##c) >= h[4 * kRegionLists + 1]) EXIT;       \
        setFloat32(reinterpret_cast<uint8_t*>(h[0]), static_cast<uint64_t>(i##c), f##a); \
        NEXT;                                                                   \
    }
#define HIDXNF_A(a, ...) I_B(HIDXNF_B, a)
F_W(HIDXNF_A, x)
// And at a register plus a constant, as hidxof and hsetof (0.10.00002).
#define HIDXOS_B(c, a)                                                          \
    STENCIL(hidxos_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                                     \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[4 * kRegionLists]) EXIT;                                    \
        f##a = float32At(reinterpret_cast<const uint8_t*>(h[0]), at);           \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetos_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                                     \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[4 * kRegionLists + 1]) EXIT;                                \
        setFloat32(reinterpret_cast<uint8_t*>(h[0]), at, f##a);                 \
        NEXT;                                                                   \
    }
#define HIDXOS_A(a, ...) I_B(HIDXOS_B, a)
F_W(HIDXOS_A, x)
// And a List<int32>'s (0.10.00002), as hidxos and hsetos: one set to more than it holds is the VM's, which says so.
#define HIDXO32_B(c, a)                                                         \
    STENCIL(hidxo32_##a##_##c) {                                                \
        const uint64_t* h = heldList(base);                                     \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[4 * kRegionLists]) EXIT;                                    \
        i##a = narrowRead(reinterpret_cast<const uint8_t*>(h[0]), kNarrowInt32, at); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hseto32_##a##_##c) {                                                \
        const uint64_t* h = heldList(base);                                     \
        const uint64_t at = static_cast<uint64_t>(i##c) + static_cast<uint64_t>(ww_ki); \
        if (at >= h[4 * kRegionLists + 1]) EXIT;                                \
        if (!narrowWrite(reinterpret_cast<uint8_t*>(h[0]), kNarrowInt32, at, i##a)) EXIT; \
        NEXT;                                                                   \
    }
#define HIDXO32_A(a, ...) I_B(HIDXO32_B, a)
I_A(HIDXO32_A, x)
#define HIDXNFK(a, ...)                                                         \
    STENCIL(hidxnk32f_##a) {                                                    \
        const uint64_t* h = heldList(base);                                     \
        if (static_cast<uint64_t>(ww_ki) >= h[4 * kRegionLists]) EXIT;          \
        f##a = float32At(reinterpret_cast<const uint8_t*>(h[0]), static_cast<uint64_t>(ww_ki)); \
        NEXT;                                                                   \
    }
F_W(HIDXNFK, x)

// A list of a value type's items looked at once (M9.5 B1), as lookAt: in the context's words 4k
// to 4k+3, its items' address, how many may be read, how many changed, and the list itself (what
// a Ref read later must be into). Only a list of the class ww_ki's items, none null, each
// (ww_slot2 >> 32) bytes wide, and with ww_slot2's bit 8, none with a type of its own (items
// copied out or set as the bytes they are); anything else leaves all four 0, and every step
// through them leaves for the VM. How many changed: 0 for the object lent to a parallel section,
// whose parts are the VM's to check. ww_slot: the list; ww_slot2 & 0xFF: k.
INLINE void lookAtItems(const Slot& s, Frame base) {
    uint64_t* h = ctx->lists + 4 * (static_cast<uint64_t>(ww_slot2) & 0xFF);
    h[0] = h[1] = h[2] = h[3] = 0;
    if (s.kind == kKindObj && s.p[kObjType] == kTypeList) {
        const uint8_t* o = s.p;
        const uint8_t* pack = packOf(o, kStoreItems);
        if (pack != nullptr && word<int64_t>(pack + kPackItemClass) == ww_ki &&
            word<uint32_t>(pack + kPackWidth) == static_cast<uint64_t>(ww_slot2) >> 32 &&
            ((static_cast<uint64_t>(ww_slot2) & 0x100) == 0 ||
             (word<const void*>(pack + kPackItemType) == nullptr && word<uint32_t>(pack + kPackTypeSlot) == 0))) {
            const uint64_t count = word<uint64_t>(pack + kPackCount);
            h[0] = word<uint64_t>(pack + kPackBlock);
            if (mayRead(o, base)) h[1] = count;
            if (o[kObjCore] == ctxCore(base) && o[kObjFrozen] == 0 && o != ctxBand(base)) h[2] = count;
            h[3] = reinterpret_cast<uint64_t>(o);
        }
    }
}
// A field looked at once (of an object the region never changes, a field none of its steps
// writes): as getpv reads it, into the context's held words 2k and 2k+1 (k: ww_slot2), from the
// object in slot ww_slot (lookp) or held as ww_slot (lookph), where the place's cache at
// ww_ki says. One it cannot read so is held as Undefined, and each read of it is the VM's.
INLINE const Slot& heldSlot(Frame base, int64_t k) { return reinterpret_cast<const Slot*>(ctx->held)[k]; }
INLINE void lookAtField(const Slot& s, Frame base) {
    Slot* const held = reinterpret_cast<Slot*>(ctx->held);
    storeSlot(held, ww_slot2, kKindUndefined, 0);
    uint64_t seen;
    const uint8_t* at = fieldAt(s, base, false, seen);
    if (at == nullptr) return;
    if ((seen & 0x80) != 0) {
        uint64_t bits;
        std::memcpy(&bits, at, 8);
        storeSlot(held, ww_slot2, static_cast<uint8_t>(seen & 3), bits);
        return;
    }
    if (at[0] == kKindRef || at[0] == kKindUndefined) return;
    std::memcpy(&held[ww_slot2], at, sizeof(Slot));
}
STENCIL(lookp) {
    lookAtField((*slotAt(base)), base);
    NEXT;
}
STENCIL(lookph) {
    const Slot from = heldSlot(base, ww_slot);
    lookAtField(from, base);
    NEXT;
}
// A field the region writes, looked at once (lookpw, lookpwh): held as lookp holds it, where it
// may be written back as SET_PROP's setp writes it (the object its core's own; a number kept as
// its payload alone, set any number of times; or kept as a value, an int or a float of a field
// of no type or that number's, not one set only once), and its address in heldAt[k] (bit 0: kept
// as its payload alone). One that may not is held as Undefined, and each read and write of it is
// the VM's.
INLINE void lookAtFieldToChange(const Slot& s, Frame base) {
    Slot* const held = reinterpret_cast<Slot*>(ctx->held);
    storeSlot(held, ww_slot2, kKindUndefined, 0);
    ctx->heldAt[ww_slot2] = 0;
    uint64_t seen;
    uint8_t* at = fieldAt(s, base, true, seen);
    if (at == nullptr) return;
    if ((seen & 0x80) != 0) {
        const uint8_t kind = static_cast<uint8_t>(seen & 3);
        if ((seen & 0x60) != 0 || (kind != kKindInt && kind != kKindFloat)) return;
        uint64_t bits;
        std::memcpy(&bits, at, 8);
        storeSlot(held, ww_slot2, kind, bits);
        ctx->heldAt[ww_slot2] = reinterpret_cast<uint64_t>(at) | 1;
        return;
    }
    if ((seen & 3) != 0) return;
    const uint8_t type = static_cast<uint8_t>(seen >> 8);
    if (at[0] == kKindInt) {
        if (type != 0 && type != kTypeIdInt) return;
    } else if (at[0] == kKindFloat) {
        if (type != 0 && type != kTypeIdFloat) return;
    } else {
        return;
    }
    std::memcpy(&held[ww_slot2], at, sizeof(Slot));
    ctx->heldAt[ww_slot2] = reinterpret_cast<uint64_t>(at);
}
STENCIL(lookpw) {
    lookAtFieldToChange((*slotAt(base)), base);
    NEXT;
}
STENCIL(lookpwh) {
    const Slot from = heldSlot(base, ww_slot);
    lookAtFieldToChange(from, base);
    NEXT;
}
// A field held so written back to its object (a way out): where it may be.
STENCIL(putp) {
    const uint64_t at = ctx->heldAt[ww_slot];
    if (at != 0) {
        const Slot& h = heldSlot(base, ww_slot);
        if ((at & 1) != 0) std::memcpy(reinterpret_cast<uint8_t*>(at & ~uint64_t{1}), &h.i, 8);
        else std::memcpy(reinterpret_cast<uint8_t*>(at), &h, sizeof(Slot));
    }
    NEXT;
}
// Writes of a field held so (held as ww_slot): the number it holds, of its kind.
#define HSETPI(a, ...)                                                          \
    STENCIL(hsetpi_##a) {                                                       \
        Slot& h = reinterpret_cast<Slot*>(ctx->held)[ww_slot];                \
        if (h.kind != kKindInt) EXIT;                                           \
        h.i = i##a;                                                             \
        NEXT;                                                                   \
    }
I_A(HSETPI, x)
#define HSETPF(a, ...)                                                          \
    STENCIL(hsetpf_##a) {                                                       \
        Slot& h = reinterpret_cast<Slot*>(ctx->held)[ww_slot];                \
        if (h.kind != kKindFloat) EXIT;                                         \
        h.d = f##a;                                                             \
        NEXT;                                                                   \
    }
F_A(HSETPF, x)
// Reads of a field looked at once (held as ww_slot): its kind checked, nothing else.
#define HGETPI(a, ...)                                                          \
    STENCIL(hgetpi_##a) {                                                       \
        const Slot& h = heldSlot(base, ww_slot);                               \
        if (h.kind != kKindInt) EXIT;                                           \
        i##a = h.i;                                                             \
        NEXT;                                                                   \
    }
I_A(HGETPI, x)
#define HGETPF(a, ...)                                                          \
    STENCIL(hgetpf_##a) {                                                       \
        const Slot& h = heldSlot(base, ww_slot);                               \
        if (h.kind != kKindFloat) EXIT;                                         \
        f##a = h.d;                                                             \
        NEXT;                                                                   \
    }
F_W(HGETPF, x)
STENCIL(hgetpv) {
    const Slot& h = heldSlot(base, ww_slot);
    if (h.kind == kKindUndefined) EXIT;
    std::memcpy(&(*slot2At(base)), &h, sizeof(Slot));
    NEXT;
}
// Lists a field looked at once holds (held as ww_slot), looked at as a slot's are.
STENCIL(lookfh) {
    const Slot from = heldSlot(base, ww_slot);
    lookAt(from, base, ww_ki, true);
    NEXT;
}
STENCIL(lookfsh) {
    const Slot from = heldSlot(base, ww_slot);
    lookAtSingles(from, base, ww_ki);
    NEXT;
}
STENCIL(looknsh) {
    const Slot from = heldSlot(base, ww_slot);
    lookAtInt32s(from, base, ww_ki);
    NEXT;
}
STENCIL(lookwh) {
    const Slot from = heldSlot(base, ww_slot);
    lookAt(from, base, ww_ki, false);
    NEXT;
}
STENCIL(lookih) {
    const Slot from = heldSlot(base, ww_slot);
    lookAtItems(from, base);
    NEXT;
}
STENCIL(looki) {
    lookAtItems((*slotAt(base)), base);
    NEXT;
}
// The same for the list the iterator in slot ww_slot goes through (a for over it).
STENCIL(lookit) {
    const Slot& s = (*slotAt(base));
    if (s.kind == kKindObj && s.p[kObjType] == kTypeIterator) {
        lookAtItems(*reinterpret_cast<const Slot*>(s.p + kIterSource), base);
    } else {
        uint64_t* h = ctx->lists + 4 * (static_cast<uint64_t>(ww_slot2) & 0xFF);
        h[0] = h[1] = h[2] = h[3] = 0;
    }
    NEXT;
}
// Through a list of items looked at once (k in ww_slot): ia (or fa) = item ic's field, the
// field (ww_slot2 & 0xFFFFFFFF) bytes into an item (ww_slot2 >> 32) bytes wide; the index
// checked against the count, nothing else.
#define HIDXP_B(c, a)                                                           \
    STENCIL(hidxpb_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        i##a = reinterpret_cast<const uint8_t*>(h[0])[i##c * (static_cast<uint64_t>(ww_slot2) >> 32) + static_cast<uint32_t>(ww_slot2)]; \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hidxpi_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        i##a = word<int64_t>(reinterpret_cast<const uint8_t*>(h[0]) + i##c * (static_cast<uint64_t>(ww_slot2) >> 32) + static_cast<uint32_t>(ww_slot2)); \
        NEXT;                                                                   \
    }
#define HIDXP_A(a, ...) I_B(HIDXP_B, a)
I_A(HIDXP_A, x)
// ia = items ic and ic + 1 of a list of items looked at once (k in ww_slot), 4, 2 or 1 bytes
// wide, read as one 8, 4 or 2-byte int, item ic's bytes the low ones (regions.cpp's
// twoItemsAtOnce): both indexes checked against the count.
#define HIDXP2_B(c, a)                                                          \
    STENCIL(hidxp2i_##a##_##c) {                                                \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1] || static_cast<uint64_t>(i##c) + 1 >= h[1]) EXIT; \
        i##a = word<int64_t>(reinterpret_cast<const uint8_t*>(h[0]) + i##c * 4); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hidxp2w_##a##_##c) {                                                \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1] || static_cast<uint64_t>(i##c) + 1 >= h[1]) EXIT; \
        i##a = word<uint32_t>(reinterpret_cast<const uint8_t*>(h[0]) + i##c * 2); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hidxp2h_##a##_##c) {                                                \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1] || static_cast<uint64_t>(i##c) + 1 >= h[1]) EXIT; \
        i##a = word<uint16_t>(reinterpret_cast<const uint8_t*>(h[0]) + i##c); \
        NEXT;                                                                   \
    }
#define HIDXP2_A(a, ...) I_B(HIDXP2_B, a)
I_A(HIDXP2_A, x)
#define HIDXPF_B(c, a)                                                          \
    STENCIL(hidxpf_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        f##a = word<double>(reinterpret_cast<const uint8_t*>(h[0]) + i##c * (static_cast<uint64_t>(ww_slot2) >> 32) + static_cast<uint32_t>(ww_slot2)); \
        NEXT;                                                                   \
    }
#define HIDXPF_A(a, ...) I_B(HIDXPF_B, a)
F_W(HIDXPF_A, x)
#define HIDXPS_B(c, a)                                                          \
    STENCIL(hidxps_##a##_##c) {                                                 \
        const uint64_t* h = heldList(base);                                     \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        f##a = word<float>(reinterpret_cast<const uint8_t*>(h[0]) + i##c * (static_cast<uint64_t>(ww_slot2) >> 32) + static_cast<uint32_t>(ww_slot2)); \
        NEXT;                                                                   \
    }
#define HIDXPS_A(a, ...) I_B(HIDXPS_B, a)
F_W(HIDXPS_A, x)
// Slot ww_slot2 = a Ref to item ic of a list of items looked at once (k in ww_slot).
#define HIREF(c, ...)                                                           \
    STENCIL(hiref_##c) {                                                        \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        putValue(&(*slot2At(base)), kKindRef | static_cast<uint64_t>(i##c) << 32, h[3]); \
        NEXT;                                                                   \
    }
I_A(HIREF, x)
// The first `size` bytes of a value of the class `cls` kept in the value itself (its type number
// `id`): a Small one; a Ref, none deep, to an item of a list of that class's items, none with a
// type of its own (2026-11-16: `grid[x, y] = c`, c given as `colors[100]`); or one in a frame's
// place or in a box of that class, with no type of its own. False for anything else.
INLINE bool valueBits(const Slot& v, int64_t cls, uint64_t id, uint64_t size, Frame base, uint64_t& bits) {
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v));
    if ((head & 0xFF) == kKindSmall) {
        if ((head >> 32) != id) return false;
        bits = static_cast<uint64_t>(v.i);
        return true;
    }
    const uint8_t* from = nullptr;
    const uint8_t* o = v.p;
    if ((head & 0xFF) == kKindObj) {
        if (o[kObjType] == kTypeValue && word<int64_t>(o + kPlaceClass) == cls && word<const void*>(o + kPlaceType) == nullptr) from = o + kValueData;
    } else if ((head & 0xFFFFFFFF) == kKindRef) {
        if (o[kObjType] == kTypePlaces) {
            if ((head >> 32) == 0 && word<int64_t>(o + kPlaceClass) == cls && word<const void*>(o + kPlaceType) == nullptr) from = o + kPlaceData;
        } else if (o[kObjType] == kTypeList && mayRead(o, base)) {
            const uint8_t* pack = packOf(o, kStoreItems);
            if (pack != nullptr && word<int64_t>(pack + kPackItemClass) == cls && word<const void*>(pack + kPackItemType) == nullptr &&
                word<uint32_t>(pack + kPackTypeSlot) == 0 && (head >> 32) < word<uint64_t>(pack + kPackCount))
                from = word<const uint8_t*>(pack + kPackBlock) + (head >> 32) * word<uint32_t>(pack + kPackWidth);
        }
    }
    if (from == nullptr) return false;
    bits = 0;
    for (uint64_t k = 0; k < size; k++) bits |= static_cast<uint64_t>(from[k]) << (8 * k);
    return true;
}
// The bytes of the value in slot v where it is one of the class `cls` with no type of its own: in a frame's place, in a box, or a
// list's item (a Ref, none deep), as valueBits reads a small one. Null for anything else.
INLINE const uint8_t* valueBytes(const Slot& v, int64_t cls, Frame base) {
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v));
    const uint8_t* const o = v.p;
    // (A type kept beside it that says no more than its class does, as a variable given an item of a List<V3> has: as none.)
    const auto plain = [](const uint8_t* type) { return type == nullptr || word<const uint8_t*>(type + kTypeInfoArgs + 8) == word<const uint8_t*>(type + kTypeInfoArgs); };
    if ((head & 0xFF) == kKindObj)
        return o[kObjType] == kTypeValue && word<int64_t>(o + kPlaceClass) == cls && plain(word<const uint8_t*>(o + kPlaceType)) ? o + kValueData : nullptr;
    if ((head & 0xFFFFFFFF) != kKindRef) return nullptr;
    if (o[kObjType] == kTypePlaces)
        return (head >> 32) == 0 && word<int64_t>(o + kPlaceClass) == cls && plain(word<const uint8_t*>(o + kPlaceType)) ? o + kPlaceData : nullptr;
    if (o[kObjType] != kTypeList || !mayRead(o, base)) return nullptr;
    const uint8_t* const pack = packOf(o, kStoreItems);
    if (pack == nullptr || word<int64_t>(pack + kPackItemClass) != cls || word<const void*>(pack + kPackItemType) != nullptr ||
        word<uint32_t>(pack + kPackTypeSlot) != 0 || (head >> 32) >= word<uint64_t>(pack + kPackCount))
        return nullptr;
    return word<const uint8_t*>(pack + kPackBlock) + (head >> 32) * word<uint32_t>(pack + kPackWidth);
}
// A field of a value kept inside the object in slot ww_slot (0.9.50381: `pos.x` of a Body's `pos : V3`), read (inlp*) or written
// (inls*): an object of the shape in ww_slot2's top half, laid out as the one the region saw (ww_ki's top 48 bits: its captures,
// whether it keeps a type, where its slots are), the field's slot (ww_ki's low 16 bits, its place) a Ref into the object itself;
// its core's own to write, not frozen; ww_slot2's low half the place. Anything else the VM's.
INLINE uint8_t* insideAt(const Slot& s, Frame base, bool write) {
    if (s.kind != kKindObj || s.p[kObjType] != kTypeInstance || word<uint32_t>(s.p + kInstShape) != static_cast<uint64_t>(ww_slot2) >> 32) return nullptr;
    if ((word<uint64_t>(s.p + kInstConstructing) ^ static_cast<uint64_t>(ww_ki)) >> 16 != 0) return nullptr;
    if (write ? s.p[kObjCore] != ctxCore(base) || s.p[kObjFrozen] != 0 || s.p == ctxBand(base) : !mayRead(s.p, base)) return nullptr;
    const Slot& at = *reinterpret_cast<const Slot*>(s.p + (ww_ki & 0xFFFF));
    if (at.kind != kKindRef || at.p != s.p) return nullptr;
    return const_cast<uint8_t*>(s.p) + (ww_slot2 & 0xFFFFFFFF);
}
#define INLP(a, ...)                                                            \
    STENCIL(inlpi_##a) {                                                        \
        const uint8_t* const at = insideAt((*slotAt(base)), base, false);       \
        if (at == nullptr) EXIT;                                                \
        i##a = word<int64_t>(at);                                               \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(inlpb_##a) {                                                        \
        const uint8_t* const at = insideAt((*slotAt(base)), base, false);       \
        if (at == nullptr) EXIT;                                                \
        i##a = *at;                                                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(inlsi_##a) {                                                        \
        uint8_t* const at = insideAt((*slotAt(base)), base, true);              \
        if (at == nullptr) EXIT;                                                \
        { const int64_t v_ = i##a; std::memcpy(at, &v_, 8); }                   \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(inlsb_##a) {                                                        \
        uint8_t* const at = insideAt((*slotAt(base)), base, true);              \
        if (at == nullptr) EXIT;                                                \
        *at = static_cast<uint8_t>(i##a);                                       \
        NEXT;                                                                   \
    }
I_A(INLP, x)
#define INLPF(a, ...)                                                           \
    STENCIL(inlpf_##a) {                                                        \
        const uint8_t* const at = insideAt((*slotAt(base)), base, false);       \
        if (at == nullptr) EXIT;                                                \
        f##a = word<double>(at);                                                \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(inlps_##a) {                                                        \
        const uint8_t* const at = insideAt((*slotAt(base)), base, false);       \
        if (at == nullptr) EXIT;                                                \
        f##a = word<float>(at);                                                 \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(inlsf_##a) {                                                        \
        uint8_t* const at = insideAt((*slotAt(base)), base, true);              \
        if (at == nullptr) EXIT;                                                \
        { const double v_ = f##a; std::memcpy(at, &v_, 8); }                    \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(inlss_##a) {                                                        \
        uint8_t* const at = insideAt((*slotAt(base)), base, true);              \
        if (at == nullptr) EXIT;                                                \
        { const float v_ = static_cast<float>(f##a); std::memcpy(at, &v_, 4); } \
        NEXT;                                                                   \
    }
F_W(INLPF, x)
// Item ic of the list in slot ww_slot, one of a value type wider than eight bytes, set to the value in slot ww_slot2 (0.9.50381:
// `items[i] = items[j]`, `items[i] = V3(..)`): the list as setsm asks, its items' class ww_ki, and the value of that class
// (valueBytes): its ww_ret bytes copied, which may be the item's own. Anything else the VM's.
#define SETITEM(c, ...)                                                         \
    STENCIL(setitem_##c) {                                                      \
        const Slot& s = (*slotAt(base));                                        \
        if (s.kind != kKindObj || s.p[kObjType] != kTypeList || s.p[kObjCore] != ctxCore(base) || s.p[kObjFrozen] != 0 || s.p == ctxBand(base)) EXIT; \
        const uint8_t* const pack = packOf(s.p, kStoreItems);                   \
        if (pack == nullptr || word<int64_t>(pack + kPackItemClass) != ww_ki || word<const void*>(pack + kPackItemType) != nullptr || \
            word<uint32_t>(pack + kPackTypeSlot) != 0 || static_cast<uint64_t>(i##c) >= word<uint64_t>(pack + kPackCount)) \
            EXIT;                                                               \
        const uint8_t* const from = valueBytes((*slot2At(base)), ww_ki, base);  \
        if (from == nullptr) EXIT;                                              \
        uint8_t* const to = word<uint8_t*>(pack + kPackBlock) + i##c * static_cast<int64_t>(word<uint32_t>(pack + kPackWidth)); \
        if (to != from) std::memmove(to, from, static_cast<size_t>(ww_ret));    \
        NEXT;                                                                   \
    }
I_A(SETITEM, x)

// Items copied out, set, and made a place to be set (idxsm, setsm, placei) through a list of
// items looked at once (k in ww_slot), each ww_ki bytes wide: the index checked against the
// count, and a value set its type's; nothing else (the list's class, and that its items have no
// type of their own, checked as it was looked at).
#define HIDXSM(c, ...)                                                          \
    STENCIL(hidxsm_##c) {                                                       \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        const uint64_t what = static_cast<uint64_t>(ww_slot2);                \
        const uint32_t size = static_cast<uint32_t>(what & 0xFF), id = static_cast<uint32_t>(what >> 32); \
        const uint8_t* from = reinterpret_cast<const uint8_t*>(h[0]) + i##c * ww_ki; \
        uint64_t bits = 0;                                                      \
        for (uint32_t k = 0; k < size; k++) bits |= static_cast<uint64_t>(from[k]) << (8 * k); \
        putValue(&base[(what >> 8) & 0xFFFFFF], kKindSmall | static_cast<uint64_t>(id) << 32, bits); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hsetsm_##c) {                                                       \
        const uint64_t* h = heldList(base);                         \
        if (static_cast<uint64_t>(i##c) >= h[2]) EXIT;                          \
        const uint64_t what = static_cast<uint64_t>(ww_slot2);                \
        const Slot& v = base[what & 0xFFFFFF];                                  \
        const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&v)); \
        if ((head & 0xFFFFFFFF) == kKindRef && v.p == reinterpret_cast<const uint8_t*>(h[3]) && (head >> 32) == static_cast<uint64_t>(i##c)) NEXT; \
        const uint64_t size = (what >> 24) & 0xFF;                              \
        uint64_t bits;                                                          \
        if ((head & 0xFF) == kKindSmall && (head >> 32) == what >> 32) {        \
            bits = static_cast<uint64_t>(v.i);                                  \
        } else {                                                                \
            /* Of the class of the list's items (2026-11-16): an item of another list, a value in a place or a box. */ \
            const uint8_t* const pack = word<const uint8_t*>(reinterpret_cast<const uint8_t*>(h[3]) + kListPack); \
            if (pack == nullptr || !valueBits(v, word<int64_t>(pack + kPackItemClass), what >> 32, size, base, bits)) EXIT; \
        }                                                                       \
        uint8_t* to = reinterpret_cast<uint8_t*>(h[0]) + i##c * ww_ki;        \
        for (uint32_t k = 0; k < size; k++) to[k] = static_cast<uint8_t>(bits >> (8 * k)); \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hplacei_##c) {                                                      \
        const uint64_t* h = heldList(base);                         \
        /* (Or an item of the band lent to this core, 0.9.5235: std's __parallelReplace.) */ \
        if (static_cast<uint64_t>(i##c) >= h[2] &&                              \
            (h[3] == 0 || !bandItem(reinterpret_cast<const uint8_t*>(h[3]), static_cast<uint64_t>(i##c), base) || \
             reinterpret_cast<const uint8_t*>(h[3])[kObjFrozen] != 0))           \
            EXIT;                                                               \
        putValue(&(*slot2At(base)), kKindRef | static_cast<uint64_t>(i##c) << 32, h[3]); \
        NEXT;                                                                   \
    }
I_A(HIDXSM, x)
// A small value in a register (0.10.00014, ssa_clean.cpp's keepSmall): ia = the ww_slot2 bytes of item ic of a list looked at once, its items
// ww_ki bytes wide (hldsm); that item = the bytes of ia (hstsm).
#define HLDSM_B(c, a)                                                           \
    STENCIL(hldsm_##a##_##c) {                                                  \
        const uint64_t* h = heldList(base);                                     \
        if (static_cast<uint64_t>(i##c) >= h[1]) EXIT;                          \
        const uint8_t* from = reinterpret_cast<const uint8_t*>(h[0]) + i##c * ww_ki; \
        uint64_t bits = 0;                                                      \
        for (uint32_t k = 0; k < static_cast<uint32_t>(ww_slot2); k++) bits |= static_cast<uint64_t>(from[k]) << (8 * k); \
        i##a = static_cast<int64_t>(bits);                                      \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hstsm_##a##_##c) {                                                  \
        const uint64_t* h = heldList(base);                                     \
        if (static_cast<uint64_t>(i##c) >= h[2]) EXIT;                          \
        uint8_t* to = reinterpret_cast<uint8_t*>(h[0]) + i##c * ww_ki;          \
        for (uint32_t k = 0; k < static_cast<uint32_t>(ww_slot2); k++) to[k] = static_cast<uint8_t>(static_cast<uint64_t>(i##a) >> (8 * k)); \
        NEXT;                                                                   \
    }
#define HLDSM_A(a, ...) I_B(HLDSM_B, a)
I_A(HLDSM_A, x)
// ia (or fa) = a field of the value in slot ww_slot, as valp: a Small value of the type numbered
// (ww_slot2 >> 32), or a Ref, none deep, to an item of the list looked at once as k (ww_ki);
// the field (ww_slot2 & 0xFFFF) bytes into an item ((ww_slot2 >> 16) & 0xFFFF) bytes wide.
INLINE const uint8_t* lookedField(const Slot& s, Frame base) {
    const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(&s));
    const uint64_t what = static_cast<uint64_t>(ww_slot2);
    if ((head & 0xFF) == kKindSmall) {
        if ((head >> 32) != what >> 32) return nullptr;
        return reinterpret_cast<const uint8_t*>(&s.i) + (what & 0xFFFF);
    }
    const uint64_t* h = ctx->lists + 4 * ww_ki;
    if ((head & 0xFFFFFFFF) != kKindRef || s.p != reinterpret_cast<const uint8_t*>(h[3]) || (head >> 32) >= h[1]) return nullptr;
    return reinterpret_cast<const uint8_t*>(h[0]) + (head >> 32) * ((what >> 16) & 0xFFFF) + (what & 0xFFFF);
}
#define HVALP(a, ...)                                                           \
    STENCIL(hvalpb_##a) {                                                       \
        const uint8_t* at = lookedField((*slotAt(base)), base);                  \
        if (at == nullptr) EXIT;                                                \
        i##a = *at;                                                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hvalpi_##a) {                                                       \
        const uint8_t* at = lookedField((*slotAt(base)), base);                  \
        if (at == nullptr) EXIT;                                                \
        i##a = word<int64_t>(at);                                               \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hvalph_##a) {                                                       \
        const uint8_t* at = lookedField((*slotAt(base)), base);                  \
        if (at == nullptr) EXIT;                                                \
        i##a = word<uint16_t>(at);                                              \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(hvalpw_##a) {                                                       \
        const uint8_t* at = lookedField((*slotAt(base)), base);                  \
        if (at == nullptr) EXIT;                                                \
        i##a = word<uint32_t>(at);                                              \
        NEXT;                                                                   \
    }
I_A(HVALP, x)
#define HVALPF(a, ...)                                                          \
    STENCIL(hvalpf_##a) {                                                       \
        const uint8_t* at = lookedField((*slotAt(base)), base);                  \
        if (at == nullptr) EXIT;                                                \
        f##a = word<double>(at);                                                \
        NEXT;                                                                   \
    }
F_W(HVALPF, x)
#define HVALPS(a, ...)                                                          \
    STENCIL(hvalps_##a) {                                                       \
        const uint8_t* at = lookedField((*slotAt(base)), base);                  \
        if (at == nullptr) EXIT;                                                \
        f##a = word<float>(at);                                                 \
        NEXT;                                                                   \
    }
F_W(HVALPS, x)

// ---- Whole loops made ahead (loop templates) ----

// A loop of the region recognised as one of the shapes below (regions.cpp, Region::makeAhead) is
// run here, every item, before its own steps: its words in the context's t, set by the steps
// before (ctxk, ctxs*): 0 its shape, 1 the counter's next value, 2 how many are left, 3 an
// accumulator, 4 to 6 the lists it writes and reads (k, as looked at once; -1 for none), 7 to 11
// its parameters. Where anything is not as the shape wants (a list of another kind, an index
// out of range, storage shared in part), it does nothing, and the loop's own steps run as they
// would. Where an item fails (an int's overflow, a byte out of range), it stops before that item:
// the loop's own steps do it, and leave for the VM there. Each item is worked out with the same
// operations, in the same order, as the steps would: the same answer to the bit.
enum : uint64_t {
    kLoopFCopy = 1, kLoopFFill, kLoopFOpK, kLoopFKOp, kLoopFOp, kLoopFAffine, kLoopFBlend, kLoopFSum,
    kLoopWCopy, kLoopWFill, kLoopWSum, kLoopWMap, kLoopWLookup, kLoopWMix, kLoopWSumField, kLoopWIterSumField, kLoopWField, kLoopWFillItems, kLoopWMixItems,
    kLoopWCopyItems, kLoopWSameItems, kLoopWAddItems, kLoopFMulAdd, kLoopWToFloats, kLoopWFromFloats,
    kLoopWCountItems, kLoopFGather4, kLoopWBlendNormal, kLoopWSampleBilinear, kLoopWApartItems, kLoopWGatherPixels, kLoopFMulAdd4, kLoopWFindWord,
};
// Parameters: an operator is '+', '-', '*' or '/'. kLoopWMap: v = sign * a + c, then up to two
// of min (1) or max (2) with a constant, then stored (into bytes, from 0 to 255).

INLINE double bitsF(uint64_t b) {
    double d;
    std::memcpy(&d, &b, 8);
    return d;
}
// A list looked at once: its items as doubles, int64s or bytes; its count read and changed.
struct Items {
    uint64_t* h;
    bool ok() const { return h != nullptr; }
    uint64_t kind() const { return h[3]; }
    uint8_t* bytes() const { return reinterpret_cast<uint8_t*>(h[0]); }
    int64_t* ints() const { return reinterpret_cast<int64_t*>(h[0]); }
    double* floats() const { return reinterpret_cast<double*>(h[0]); }
    uint64_t width() const { return h[3] == 3 ? 1 : 8; }
    int64_t whole(int64_t j) const { return h[3] == 3 ? bytes()[j] : ints()[j]; }
};
// The second's storage shared with the first's in part: not the same items, and not apart.
INLINE bool sharedInPart(const Items& a, const Items& b, int64_t end) {
    if (!a.ok() || !b.ok() || a.h[0] == b.h[0]) return false;
    // A list of a value type's items (h[3] the list itself, lookAtItems) keeps a block of its own,
    // never part of another's (2026-11-13: measured as 8 bytes an item, a list of colours seemed to
    // reach into the next one's block, and a template refused wherever the two lay end to end).
    if (a.h[3] > 3 || b.h[3] > 3) return false;
    const uint64_t a0 = a.h[0], a1 = a0 + static_cast<uint64_t>(end) * a.width();
    const uint64_t b0 = b.h[0], b1 = b0 + static_cast<uint64_t>(end) * b.width();
    return a0 < b1 && b0 < a1;
}
// An int's value stored where a whole number goes: into bytes, from 0 to 255 only.
INLINE bool storeWhole(const Items& out, int64_t j, int64_t v) {
    if (out.kind() == 3) {
        if (static_cast<uint64_t>(v) > 255) return false;
        out.bytes()[j] = static_cast<uint8_t>(v);
    } else {
        out.ints()[j] = v;
    }
    return true;
}
INLINE int64_t wholeMap(Frame base, int64_t v, bool& fine) {
    const uint64_t* t = ctx->t;
    int64_t r;
    if (mulOverflow(v, static_cast<int64_t>(t[7]), &r) || addOverflow(r, static_cast<int64_t>(t[8]), &r)) {
        fine = false;
        return 0;
    }
    for (int s = 0; s < 2; s++) {
        const uint64_t op = t[9 + 2 * s];
        const int64_t k = static_cast<int64_t>(t[10 + 2 * s]);
        if (op == 1 && k < r) r = k;
        else if (op == 2 && k > r) r = k;
    }
    return r;
}

INLINE Items itemsOf(Frame base, int which) {
    const int64_t k = static_cast<int64_t>(ctx->t[4 + which]);
    return Items{k < 0 || k >= kRegionLists ? nullptr : ctx->lists + 4 * k};
}
// Of the kind (0: a whole number's, ints or bytes), with `end` items to be read (changed).
INLINE bool itemsFit(const Items& x, uint64_t kind, int64_t end, int count) {
    return x.ok() && (kind == 0 ? (x.kind() == 1 || x.kind() == 3) : x.kind() == kind) && static_cast<uint64_t>(end) <= x.h[count];
}
#define reads(x, kind) itemsFit(x, kind, end, 1)
#define writes(x, kind) itemsFit(x, kind, end, 2)

INLINE bool small(uint64_t w) { return static_cast<int64_t>(w) > -(1 << 20) && static_cast<int64_t>(w) < (1 << 20); }

// A template's operand (2026-11-13): words d and v, d's low byte its kind: 0 the constant v, 1
// the counter plus v, 2 v itself (a register stored there by the steps before), 3 the int field
// held as v, 4 the bool field held as v (1 or 0); for 2 and 3, d's bits from 16 a constant added.
INLINE bool operand(Frame base, uint64_t d, uint64_t v, int64_t counter, int64_t& out) {
    const int64_t plus = static_cast<int64_t>(d) >> 16;
    switch (d & 0xFF) {
        case 0: out = static_cast<int64_t>(v); return true;
        case 1: return !addOverflow(counter, static_cast<int64_t>(v), &out);
        case 2: return !addOverflow(static_cast<int64_t>(v), plus, &out);
        case 3:
        case 4: {
            if (v >= 16) return false;
            const Slot& h = reinterpret_cast<const Slot*>(ctx->held)[v];
            if ((d & 0xFF) == 4) {
                if (h.kind != kKindBool) return false;
                out = static_cast<uint8_t>(h.i) != 0;
                return true;
            }
            if (h.kind != kKindInt) return false;
            return !addOverflow(h.i, plus, &out);
        }
        default: return false;
    }
}
// Held int fields the loop changes each time round (2026-11-13: an image's changed rectangle and
// its count of changes), word 70 how many, each four words from 71: the field, how (1 its min
// with an operand, 2 its max, 3 a constant added), the operand (or the constant). Worked out for
// `rounds` times round from `first` at once: a min of the counter plus a constant takes the
// first, a max the last, the rest the same each time; an add the constant times the rounds.
INLINE bool heldUpdates(Frame base, int64_t first, int64_t rounds, bool apply) {
    const uint64_t* t = ctx->t;
    if (t[70] > 6) return false;
    Slot* held = reinterpret_cast<Slot*>(ctx->held);
    for (uint64_t u = 0; u < t[70]; u++) {
        const uint64_t* w = t + 71 + 4 * u;
        const uint64_t k = w[0];
        if (k >= 16 || held[k].kind != kKindInt) return false;
        int64_t v = held[k].i;
        if (w[1] == 3) {
            int64_t by;
            if (mulOverflow(static_cast<int64_t>(w[3]), rounds, &by) || addOverflow(v, by, &v)) return false;
        } else if (w[1] == 1 || w[1] == 2) {
            int64_t o;
            const int64_t at = w[1] == 1 ? first : first + rounds - 1;  // the counter rising: the least first, the most last
            if (!operand(base, w[2], w[3], at, o)) return false;
            v = w[1] == 1 ? (o < v ? o : v) : (o > v ? o : v);
        } else {
            return false;
        }
        if (apply) held[k].i = v;
    }
    return true;
}
// Where items of a list looked at once start: base from words 50 to 54 (0 none, 1 an operand, 2
// one times another, each two words), plus the counter.
INLINE bool itemBase(Frame base, int64_t& at, int w = 50) {
    const uint64_t* t = ctx->t;
    at = 0;
    if (t[w] == 0) return true;
    if (t[w] != 1 && t[w] != 2) return false;
    if (!operand(base, t[w + 1], t[w + 2], 0, at)) return false;
    if (t[w] == 2) {
        int64_t by;
        if (!operand(base, t[w + 3], t[w + 4], 0, by) || mulOverflow(at, by, &at)) return false;
    }
    return true;
}
// Whether no guard of the loop fires for any counter from `first` to `last` (word 16 how many,
// each five words from 17: its comparison, then its operands). A guard is the condition of a
// way to a throw or a return; each side of it the counter plus a constant or the same each time
// round, so that where it holds at neither end it holds nowhere between.
INLINE bool guardsHold(Frame base, int64_t first, int64_t last) {
    const uint64_t* t = ctx->t;
    if (t[16] > 12) return false;
    for (uint64_t g = 0; g < t[16]; g++) {
        const uint64_t* w = t + (g < 6 ? 17 + 5 * g : 192 + 5 * (g - 6));  // the first six from 17, the rest from 192
        const int64_t ends[2] = {first, last};
        for (const int64_t c : ends) {
            int64_t a, b;
            if (!operand(base, w[1], w[2], c, a) || !operand(base, w[3], w[4], c, b)) return false;
            bool fires;
            switch (w[0]) {
                case 1: fires = a < b; break;
                case 2: fires = a <= b; break;
                case 3: fires = a > b; break;
                case 4: fires = a >= b; break;
                case 5: fires = a == b; break;
                case 6: fires = a != b; break;
                default: return false;
            }
            if (fires) return false;
        }
    }
    return true;
}

// How a mix ends (kLoopWMix, kLoopWMixItems; 2026-11-13): `>> shift`, `/ divisor` (truncating toward
// zero, as WinterWolf's int division does), or both, divided first or shifted first. Where every number
// divided is from 0 to 65535, by a multiply instead (exact there; a division by a number known only
// as the loop runs is slow).
struct MixEnd {
    int32_t shift = 0, divisor = 1;
    bool divideFirst = false, quick = false;
    uint64_t magic = 0;
    WW_ALWAYS_INLINE int32_t divide(int32_t x) const {
        return quick ? static_cast<int32_t>((static_cast<uint64_t>(static_cast<uint32_t>(x)) * magic) >> 32) : x / divisor;
    }
    WW_ALWAYS_INLINE int32_t operator()(int32_t v) const {
        if (divisor == 1) return v >> shift;
        return divideFirst ? divide(v) >> shift : divide(v >> shift);
    }
    // Set up for sums from least to most.
    void prepare(int32_t least, int32_t most) {
        const int32_t lo = divideFirst ? least : least >> shift, hi = divideFirst ? most : most >> shift;
        quick = divisor > 1 && divisor < 65536 && lo >= 0 && hi <= 65535;
        magic = quick ? ((uint64_t{1} << 32) + static_cast<uint64_t>(divisor) - 1) / static_cast<uint64_t>(divisor) : 0;
    }
};

// A float mix of bytes of an item (kLoopWMixItems' kinds 0x60 + j; regions.cpp, floatLane): n
// weights, each times a byte of the item as a float, added in order, a constant added last where
// there is one, held between lo and hi, and cut to a whole number: as the steps work it out,
// double by double in the same order (no multiply and add fused), so the same bytes. Words: n |
// a constant << 8; the bytes' offsets; the weights; the constant, lo and hi, as doubles' bits.
struct FloatMix {
    int n = 0;
    bool hasC = false;
    uint64_t at[4] = {};
    double w[4] = {}, c = 0, lo = 0, hi = 0;
    WW_ALWAYS_INLINE bool read(const uint64_t* q, uint64_t width) {
        n = static_cast<int>(q[0] & 0xFF);
        hasC = ((q[0] >> 8) & 1) != 0;
        if (n < 1 || n > 4) return false;
        for (int k = 0; k < n; k++) {
            at[k] = q[1 + k];
            w[k] = bitsF(q[5 + k]);
            if (at[k] >= width || !std::isfinite(w[k])) return false;
        }
        c = bitsF(q[9]), lo = bitsF(q[10]), hi = bitsF(q[11]);
        // Every sum finite, and anything between lo and hi a byte once cut: then min and max in
        // either order, and the check of the byte, are as the steps have them.
        return std::isfinite(c) && lo > -1.0 && hi < 256.0 && lo <= hi;
    }
    WW_ALWAYS_INLINE uint8_t held(double s) const {
#pragma clang fp contract(off)
        s = s + c;  // 0 where there is none: s + 0 is s but for -0, which is cut to 0 as well
        const double m = s > lo ? s : lo;
        return static_cast<uint8_t>(static_cast<int64_t>(m < hi ? m : hi));
    }
    WW_ALWAYS_INLINE uint8_t operator()(const uint8_t* p) const {
#pragma clang fp contract(off)
        double s = w[0] * static_cast<double>(p[at[0]]);
        for (int k = 1; k < n; k++) {
            const double term = w[k] * static_cast<double>(p[at[k]]);
            s = s + term;
        }
        return held(s);
    }
    WW_ALWAYS_INLINE uint8_t of3(const uint8_t* p) const {
#pragma clang fp contract(off)
        const double t0 = w[0] * static_cast<double>(p[at[0]]), t1 = w[1] * static_cast<double>(p[at[1]]), t2 = w[2] * static_cast<double>(p[at[2]]);
        double s = t0 + t1;
        s = s + t2;
        return held(s);
    }
};

INLINE void runLoop(Frame base) {
    uint64_t* t = ctx->t;
    // A variable the loop reads and never writes, checked as its steps check it each time round
    // (14: its slot, or all ones; 15: 1 a float, 2 an int, 3 an int or a byte).
    if (t[14] != ~uint64_t{0}) {
        const uint8_t k = base[t[14]].kind;
        if (t[15] == 1 ? k != kKindFloat : t[15] == 2 ? k != kKindInt : (k != kKindInt && k != kKindByte)) return;
    }
    // And a second (47 and 48, 2026-11-15).
    if (t[47] != ~uint64_t{0}) {
        const uint8_t k = base[t[47]].kind;
        if (t[48] == 1 ? k != kKindFloat : t[48] == 2 ? k != kKindInt : (k != kKindInt && k != kKindByte)) return;
    }
    // Objects as the loop entered them, each of exactly a class (112: how many; 113 on: the slot
    // and the global holding the class, two words each), as clsflag checks; where one is not, the
    // loop's own steps leave the region (2026-11-13: an extension's bare call of a global).
    for (uint64_t k = 0; k < t[112]; k++) {
        const Slot& s = base[t[113 + 2 * k]];
        const Slot* g = reinterpret_cast<const Slot*>(ctx->globals) + t[114 + 2 * k];
        if (s.kind != kKindObj || s.p[kObjType] != kTypeInstance || g->kind != kKindObj || word<const uint8_t*>(s.p + kInstClass) != g->p) return;
    }
    // A for over a list of items (word 60 the iterator's slot): from the iterator's index to the
    // list's end, the list the one looked at once as word 5's; the iterator left after the last
    // item done (2026-11-13). Word 242 says it is one (2026-11-15: kLoopWMixItems added at a list's end).
    uint8_t* iterator = nullptr;
    if (t[0] == kLoopWIterSumField || t[242] == 1) {
        const uint8_t* list;
        iterator = listIterator(base[t[60]], list);
        const Items items = itemsOf(base, 1);
        if (iterator == nullptr || list == ctxBand(base) || !items.ok() || reinterpret_cast<const uint8_t*>(items.h[3]) != list) return;
        const uint64_t index = word<uint64_t>(iterator + kIterIndex);
        if (index >= items.h[1]) return;
        t[1] = index;
        t[2] = items.h[1] - index;
    }
    // kLoopWMixItems added at a list's end (2026-11-15): the list in slot 240 of the class's items
    // (word 98), none with a type of its own, its core's own, with room; as many done as it has
    // room for (the rest left to the steps, whose add leaves for the VM's, which makes room), its
    // end and count moved on after the switch by what was done.
    uint8_t* addPack = nullptr;
    uint8_t* addAt = nullptr;
    if (t[0] == kLoopWMixItems && (t[96] & 2) != 0) {
        const uint64_t width = t[100] >> 32;
        addAt = roomToAdd(base[t[240]], base, kStoreItems, addPack);
        if (addAt == nullptr || width == 0 || width > 8 || word<int64_t>(addPack + kPackItemClass) != static_cast<int64_t>(t[98]) ||
            word<const void*>(addPack + kPackItemType) != nullptr || word<uint32_t>(addPack + kPackTypeSlot) != 0 || word<uint32_t>(addPack + kPackWidth) != width)
            return;
        const uint64_t room = static_cast<uint64_t>(word<const uint8_t*>(addPack + kPackBlock + 16) - addAt) / width;
        if (room == 0) return;
        if (t[2] > room) t[2] = room;
    }
    const int64_t next = static_cast<int64_t>(t[1]), left = static_cast<int64_t>(t[2]);
    if (next < 0 || left <= 0 || next > INT64_MAX - left) return;
    const int64_t end = next + left;
    if (!guardsHold(base, next, end - 1)) return;
    if (t[70] != 0 && !heldUpdates(base, next, left, false)) return;
    const Items out = itemsOf(base, 0), a = itemsOf(base, 1), b = itemsOf(base, 2);
    if (t[13] != 0 && (!out.ok() || out.kind() != 3)) return;  // a byte's value: into bytes alone
    if (sharedInPart(out, a, end) || sharedInPart(out, b, end)) return;
    const double c1 = bitsF(t[7]), c2 = bitsF(t[8]);
    const uint64_t op = t[9];
    int64_t done = left;
    switch (t[0]) {
        case kLoopFCopy: {
            if (!reads(a, 2) || !writes(out, 2)) return;
            double* o = out.floats();
            const double* x = a.floats();
            for (int64_t j = next; j < end; j++) o[j] = x[j];
            break;
        }
        case kLoopFFill: {
            if (!writes(out, 2)) return;
            double* o = out.floats();
            for (int64_t j = next; j < end; j++) o[j] = c1;
            break;
        }
        case kLoopFOpK:
        case kLoopFKOp: {
            if (!reads(a, 2) || !writes(out, 2)) return;
            double* o = out.floats();
            const double* x = a.floats();
            const bool kFirst = t[0] == kLoopFKOp;
            if (op == '+') for (int64_t j = next; j < end; j++) o[j] = kFirst ? c1 + x[j] : x[j] + c1;
            else if (op == '-') for (int64_t j = next; j < end; j++) o[j] = kFirst ? c1 - x[j] : x[j] - c1;
            else if (op == '*') for (int64_t j = next; j < end; j++) o[j] = kFirst ? c1 * x[j] : x[j] * c1;
            else if (op == '/') for (int64_t j = next; j < end; j++) o[j] = kFirst ? c1 / x[j] : x[j] / c1;
            else return;
            break;
        }
        case kLoopFOp: {
            if (!reads(a, 2) || !reads(b, 2) || !writes(out, 2)) return;
            double* o = out.floats();
            const double *x = a.floats(), *y = b.floats();
            if (op == '+') for (int64_t j = next; j < end; j++) o[j] = x[j] + y[j];
            else if (op == '-') for (int64_t j = next; j < end; j++) o[j] = x[j] - y[j];
            else if (op == '*') for (int64_t j = next; j < end; j++) o[j] = x[j] * y[j];
            else if (op == '/') for (int64_t j = next; j < end; j++) o[j] = x[j] / y[j];
            else return;
            break;
        }
        case kLoopFAffine: {  // a * c1 + c2
            if (!reads(a, 2) || !writes(out, 2)) return;
            double* o = out.floats();
            const double* x = a.floats();
            for (int64_t j = next; j < end; j++) {
                const double m = x[j] * c1;
                o[j] = m + c2;
            }
            break;
        }
        case kLoopFBlend: {  // a * c1 + b * c2
            if (!reads(a, 2) || !reads(b, 2) || !writes(out, 2)) return;
            double* o = out.floats();
            const double *x = a.floats(), *y = b.floats();
            for (int64_t j = next; j < end; j++) {
                const double m = x[j] * c1;
                const double n = y[j] * c2;
                o[j] = m + n;
            }
            break;
        }
        case kLoopFSum: {  // in order, as the steps add
            if (!reads(a, 2)) return;
            double acc = bitsF(t[3]);
            const double* x = a.floats();
            for (int64_t j = next; j < end; j++) acc += x[j];
            std::memcpy(&t[3], &acc, 8);
            break;
        }
        case kLoopWCopy: {
            if (!reads(a, 0) || !writes(out, 0)) return;
            if (a.kind() == 3 && out.kind() == 3) {
                uint8_t* o = out.bytes();
                const uint8_t* x = a.bytes();
                for (int64_t j = next; j < end; j++) o[j] = x[j];
            } else if (a.kind() == 1 && out.kind() == 1) {
                int64_t* o = out.ints();
                const int64_t* x = a.ints();
                for (int64_t j = next; j < end; j++) o[j] = x[j];
            } else {
                for (int64_t j = next; j < end; j++)
                    if (!storeWhole(out, j, a.whole(j))) {
                        done = j - next;
                        break;
                    }
            }
            break;
        }
        case kLoopWFill: {
            if (!writes(out, 0)) return;
            const int64_t v = static_cast<int64_t>(t[7]);
            if (out.kind() == 3) {
                if (static_cast<uint64_t>(v) > 255) return;
                uint8_t* o = out.bytes();
                for (int64_t j = next; j < end; j++) o[j] = static_cast<uint8_t>(v);
            } else {
                int64_t* o = out.ints();
                for (int64_t j = next; j < end; j++) o[j] = v;
            }
            break;
        }
        case kLoopWSum: {  // an overflow stops it before the item
            // The items at j * stride + offset (words 7 and 8, 2026-11-13: a stride of 0 is 1), the
            // last of them one that may be read.
            const int64_t stride = t[7] == 0 ? 1 : static_cast<int64_t>(t[7]), offset = static_cast<int64_t>(t[8]);
            int64_t last;
            if (stride < 1 || offset < 0 || mulOverflow(end - 1, stride, &last) || addOverflow(last, offset, &last)) return;
            if (!a.ok() || (a.kind() != 1 && a.kind() != 3) || static_cast<uint64_t>(last) >= a.h[1]) return;
            int64_t acc = static_cast<int64_t>(t[3]);
            if (a.kind() == 3) {
                const uint8_t* x = a.bytes() + offset;
                if (left <= INT64_MAX / 255 && acc <= INT64_MAX - 255 * left) {
                    // No byte can take the total past the largest int: summed with no check of each,
                    // which Clang does several at a time.
                    int64_t s = 0;
                    if (stride == 1) for (int64_t j = next; j < end; j++) s += x[j];
                    else if (stride == 4) for (int64_t j = next; j < end; j++) s += x[j * 4];
                    else for (int64_t j = next; j < end; j++) s += x[j * stride];
                    acc += s;
                } else {
                    // The sum kept apart until it fits: an overflow leaves the total as it was before
                    // the item, for the loop's own steps to throw at it (2026-11-13: it was left
                    // wrapped round, and the steps went on from there).
                    for (int64_t j = next; j < end; j++) {
                        int64_t s;
                        if (addOverflow(acc, static_cast<int64_t>(x[j * stride]), &s)) {
                            done = j - next;
                            break;
                        }
                        acc = s;
                    }
                }
            } else {
                const int64_t* x = a.ints() + offset;
                for (int64_t j = next; j < end; j++) {
                    int64_t s;
                    if (addOverflow(acc, x[j * stride], &s)) {
                        done = j - next;
                        break;
                    }
                    acc = s;
                }
            }
            t[3] = static_cast<uint64_t>(acc);
            break;
        }
        case kLoopWMap: {
            if (!reads(a, 0) || !writes(out, 0)) return;
            if (a.kind() == 3 && out.kind() == 3 && small(t[7]) && small(t[8]) && small(t[10]) && small(t[12])) {
                // Bytes to bytes, a block at a time: worked out whole, stored where every item
                // of it fits; the block an item does not fit in done an item at a time, to it.
                const uint8_t* x = a.bytes();
                uint8_t* o = out.bytes();
                // Each clamp a min and a max of constants (a bound of no effect where it has none),
                // so that no branch is left in the block's loop.
                const int32_t sign = static_cast<int32_t>(t[7]), c = static_cast<int32_t>(t[8]);
                int32_t lo[2], hi[2];
                for (int s = 0; s < 2; s++) {
                    const uint64_t op = t[9 + 2 * s];
                    const int32_t k = static_cast<int32_t>(t[10 + 2 * s]);
                    hi[s] = op == 1 ? k : INT32_MAX;
                    lo[s] = op == 2 ? k : INT32_MIN;
                }
                int64_t j = next;
                while (j < end) {
                    const int64_t n = end - j < 64 ? end - j : 64;
                    int32_t v[64];
                    int32_t bad = 0;
                    for (int64_t q = 0; q < n; q++) {
                        int32_t r = sign * static_cast<int32_t>(x[j + q]) + c;
                        r = r < hi[0] ? r : hi[0];
                        r = r > lo[0] ? r : lo[0];
                        r = r < hi[1] ? r : hi[1];
                        r = r > lo[1] ? r : lo[1];
                        v[q] = r;
                        bad |= static_cast<int32_t>(static_cast<uint32_t>(r) > 255u);
                    }
                    if (bad != 0) {
                        int64_t q = 0;
                        while (static_cast<uint32_t>(v[q]) <= 255u) {
                            o[j + q] = static_cast<uint8_t>(v[q]);
                            q++;
                        }
                        done = j + q - next;
                        break;
                    }
                    for (int64_t q = 0; q < n; q++) o[j + q] = static_cast<uint8_t>(v[q]);
                    j += n;
                }
                break;
            }
            for (int64_t j = next; j < end; j++) {
                bool fine = true;
                const int64_t v = wholeMap(base, a.whole(j), fine);
                if (!fine || !storeWhole(out, j, v)) {
                    done = j - next;
                    break;
                }
            }
            break;
        }
        case kLoopWLookup: {  // out = table b at a's item
            if (!reads(a, 0) || !b.ok() || (b.kind() != 1 && b.kind() != 3) || !writes(out, 0)) return;
            for (int64_t j = next; j < end; j++) {
                const int64_t at = a.whole(j);
                if (static_cast<uint64_t>(at) >= b.h[1] || !storeWhole(out, j, b.whole(at))) {
                    done = j - next;
                    break;
                }
            }
            break;
        }
        case kLoopWMixItems: {
            // Each item set to a value made of bytes: one mix of byte fields of the item read, a
            // byte field of it, or a constant (regions.cpp, mixItems, says the words from 96).
            // Or (bit 1 of word 96, 2026-11-15: `out.add(Color(g, g, g, c.alpha))`) added at the
            // end of the list in slot 240, as many as it has room for (the rest left to the steps,
            // whose add leaves for the VM's, which makes room), true to slot 241 as the steps
            // write it.
            const bool add = (t[96] & 2) != 0;
            if (!a.ok() || (!add && !out.ok())) return;
            const Slot* g = reinterpret_cast<const Slot*>(ctx->globals) + t[97];
            if (g->kind != kKindObj || reinterpret_cast<uint64_t>(g->p) != t[98]) return;  // the class mksm checks
            const bool into = (t[96] & 1) != 0;
            const uint64_t size = t[100] & 0xFF, rw = (t[100] >> 8) & 0xFFFFFF, ww = t[100] >> 32;
            const uint64_t constant = t[101], kinds = t[102];
            const int64_t shift = static_cast<int64_t>(t[103] & 0xFF);
            const int nr = static_cast<int>((t[103] >> 8) & 0xFF);
            const int32_t c = static_cast<int32_t>(static_cast<int64_t>(t[104]));
            MixEnd mixEnd;
            mixEnd.shift = static_cast<int32_t>(shift);
            mixEnd.divisor = static_cast<int32_t>(t[109] == 0 ? 1 : t[109]);
            mixEnd.divideFirst = t[110] != 0;
            if (mixEnd.divisor < 1) return;
            if (size == 0 || size > 8 || rw == 0 || ww < size || nr > 4 || shift > 31) return;
            int32_t weight[4] = {0, 0, 0, 0};
            uint64_t from[4] = {0, 0, 0, 0};
            for (int k = 0; k < nr; k++) {
                weight[k] = static_cast<int32_t>(static_cast<int64_t>(t[105 + k]) >> 32);
                from[k] = t[105 + k] & 0xFFFFFF;
                if (from[k] >= rw) return;
            }
            // Float mixes (kinds 0x60 + j, 2026-11-13: greyscale and saturation with float weights):
            // lane j's words from 128 + 16 j.
            const uint64_t floats = t[111];
            if (floats > 4) return;
            FloatMix fm[4];
            for (uint64_t j = 0; j < floats; j++)
                if (!fm[j].read(t + 128 + 16 * j, rw)) return;
            int64_t at = 0, first, last;
            // Read at its base plus the counter; written there too, or (into another list) at
            // that list's own base plus the counter (2026-11-15: words 56 to 60).
            int64_t outAt = 0, oFirst, oLast;
            if (!itemBase(base, at)) return;
            if (addOverflow(at, next, &first) || addOverflow(at, end - 1, &last) || first < 0 || static_cast<uint64_t>(last) >= a.h[1])
                return;
            const uint8_t* x = reinterpret_cast<const uint8_t*>(a.h[0]) + static_cast<uint64_t>(first) * rw;
            uint8_t* o;
            if (add) {
                // At the end of the list added to (made ready before the switch, the count cut
                // to its room; its end and count moved on after it, by what was done), not the
                // list read.
                if (addAt == nullptr || base[t[240]].p == reinterpret_cast<const uint8_t*>(a.h[3])) return;
                o = addAt;
            } else {
                if (!into) outAt = at;
                else if (!itemBase(base, outAt, 56)) return;
                if (addOverflow(outAt, next, &oFirst) || addOverflow(outAt, end - 1, &oLast) || oFirst < 0 ||
                    static_cast<uint64_t>(oLast) >= out.h[2])
                    return;
                if (into && a.h[0] == out.h[0]) return;  // another list: not the same one
                o = reinterpret_cast<uint8_t*>(out.h[0]) + static_cast<uint64_t>(oFirst) * ww;
            }
            int32_t least = c, most = c;
            for (int k = 0; k < nr; k++) (weight[k] < 0 ? least : most) += weight[k] * 255;
            mixEnd.prepare(least, most);
            const bool alwaysByte = nr == 0 || (mixEnd(least) >= 0 && mixEnd(most) <= 255);
            // Bytes of tables at bytes of the item (kinds from 0x80: the table's list, the byte's
            // offset): each table bytes with 256 of them at least, so that any byte is a place in it.
            const uint8_t* table[8] = {};
            bool tables = false;
            for (uint64_t lane = 0; lane < size; lane++) {
                const uint64_t kind = (kinds >> (8 * lane)) & 0xFF;
                if (kind < 0x80) continue;
                const uint64_t k = (kind >> 3) & 0xF;
                if (k >= kRegionLists || (kind & 7) >= rw) return;
                const uint64_t* h = ctx->lists + 4 * k;
                if (h[3] != 3 || h[1] < 256) return;
                table[lane] = reinterpret_cast<const uint8_t*>(h[0]);
                tables = true;
            }
            if (tables && size == 4 && rw == 4 && ww == 4 && constant == 0 && ((kinds & 0x80808080u) == 0x80808080u) && (kinds >> 32) == 0) {
                // Every byte a table's: its own loop.
                const uint8_t *t0 = table[0], *t1 = table[1], *t2 = table[2], *t3 = table[3];
                const uint64_t o0 = kinds & 7, o1 = (kinds >> 8) & 7, o2 = (kinds >> 16) & 7, o3 = (kinds >> 24) & 7;
                for (int64_t j = 0; j < left; j++) {
                    const uint8_t* p = x + j * 4;
                    uint8_t* d = o + j * 4;
                    const uint8_t v0 = t0[p[o0]], v1 = t1[p[o1]], v2 = t2[p[o2]], v3 = t3[p[o3]];
                    d[0] = v0;
                    d[1] = v1;
                    d[2] = v2;
                    d[3] = v3;
                }
                break;
            }
            // A greyscale's: three bytes read with weights, the mix three times and the fourth byte kept.
            // The mix three times and the fourth byte the item's own or a constant (a greyscale).
            const uint64_t k0 = kinds & 0xFF, k1 = (kinds >> 8) & 0xFF, k2 = (kinds >> 16) & 0xFF;
            if (floats == 3 && size == 4 && rw == 4 && ww == 4 && (k0 & 0xFC) == 0x60 && (k1 & 0xFC) == 0x60 && (k2 & 0xFC) == 0x60 && (kinds >> 24) == 5 &&
                fm[k0 & 3].n == 3 && fm[k1 & 3].n == 3 && fm[k2 & 3].n == 3) {
                // Three float mixes of three bytes each, the fourth byte the item's own (a colour
                // matrix): its own loop, each mix's words held apart (in registers).
                const FloatMix m0 = fm[k0 & 3], m1 = fm[k1 & 3], m2 = fm[k2 & 3];
                auto rgb = [](const FloatMix& m) { return m.at[0] == 0 && m.at[1] == 1 && m.at[2] == 2; };
                if (rgb(m0) && rgb(m1) && rgb(m2) && m0.c == m1.c && m1.c == m2.c && m0.lo == m1.lo && m1.lo == m2.lo && m0.hi == m1.hi && m1.hi == m2.hi) {
                    // Each lane a sum of the first three bytes, the same constant and bounds (a
                    // colour matrix: greyscale, saturation): each byte made a float once.
#pragma clang fp contract(off)
                    const double a0 = m0.w[0], a1 = m0.w[1], a2 = m0.w[2], b0 = m1.w[0], b1 = m1.w[1], b2 = m1.w[2], c0 = m2.w[0], c1 = m2.w[1], c2 = m2.w[2];
                    const double add = m0.c, lo = m0.lo, hi = m0.hi;
                    auto held = [&](double s) {
                        s = s + add;
                        const double m = s > lo ? s : lo;
                        return static_cast<uint8_t>(static_cast<int64_t>(m < hi ? m : hi));
                    };
                    int64_t j = 0;
                    // Two pixels at a time (2026-11-15), one in each half of a register: each
                    // sum in the same order, held the same way (maxpd and minpd pick as the
                    // comparisons do, NaN included), cut to a whole number in 32 bits, which the
                    // bounds keep it in.
                    if (lo > -2147483648.0 && lo < 2147483647.0 && hi > -2147483648.0 && hi < 2147483647.0) {
                        const __m128d va0 = _mm_set1_pd(a0), va1 = _mm_set1_pd(a1), va2 = _mm_set1_pd(a2), vb0 = _mm_set1_pd(b0), vb1 = _mm_set1_pd(b1),
                                      vb2 = _mm_set1_pd(b2), vc0 = _mm_set1_pd(c0), vc1 = _mm_set1_pd(c1), vc2 = _mm_set1_pd(c2);
                        const __m128d vadd = _mm_set1_pd(add), vlo = _mm_set1_pd(lo), vhi = _mm_set1_pd(hi);
                        const __m128i zero = _mm_setzero_si128(), ones = made128(_mm_cmpeq_epi32(zero, zero));
                        const __m128i low = _mm_srli_epi32(ones, 24), top = _mm_slli_epi32(ones, 24);
#define HELD_TWO(s) _mm_cvttpd_epi32(_mm_min_pd(_mm_max_pd(_mm_add_pd((s), vadd), vlo), vhi))
                        auto bits = [](double d) { return bitsOf(d); };
                        if (bits(a0) == bits(b0) && bits(b0) == bits(c0) && bits(a1) == bits(b1) && bits(b1) == bits(c1) && bits(a2) == bits(b2) &&
                            bits(b2) == bits(c2)) {
                            // The three the same sum (a greyscale): worked out once, four pixels at a
                            // time, and the grey written three times.
                            for (; j + 4 <= left; j += 4) {
                                const __m128i px = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x + j * 4));
                                const __m128i wideLo = _mm_unpacklo_epi8(px, zero), wideHi = _mm_unpackhi_epi8(px, zero);
                                const __m128i p0 = _mm_unpacklo_epi16(wideLo, zero), p1 = _mm_unpackhi_epi16(wideLo, zero);
                                const __m128i p2 = _mm_unpacklo_epi16(wideHi, zero), p3 = _mm_unpackhi_epi16(wideHi, zero);
                                const __m128i rg01 = _mm_unpacklo_epi32(p0, p1), ba01 = _mm_unpackhi_epi32(p0, p1);
                                const __m128i rg23 = _mm_unpacklo_epi32(p2, p3), ba23 = _mm_unpackhi_epi32(p2, p3);
                                __m128d s01 = _mm_mul_pd(va0, _mm_cvtepi32_pd(rg01)), s23 = _mm_mul_pd(va0, _mm_cvtepi32_pd(rg23));
                                s01 = _mm_add_pd(s01, _mm_mul_pd(va1, _mm_cvtepi32_pd(_mm_srli_si128(rg01, 8))));
                                s23 = _mm_add_pd(s23, _mm_mul_pd(va1, _mm_cvtepi32_pd(_mm_srli_si128(rg23, 8))));
                                s01 = _mm_add_pd(s01, _mm_mul_pd(va2, _mm_cvtepi32_pd(ba01)));
                                s23 = _mm_add_pd(s23, _mm_mul_pd(va2, _mm_cvtepi32_pd(ba23)));
                                const __m128i v = _mm_and_si128(_mm_unpacklo_epi64(HELD_TWO(s01), HELD_TWO(s23)), low);
                                const __m128i grey = _mm_or_si128(_mm_or_si128(v, _mm_slli_epi32(v, 8)), _mm_slli_epi32(v, 16));
                                _mm_storeu_si128(reinterpret_cast<__m128i*>(o + j * 4), _mm_or_si128(grey, _mm_and_si128(px, top)));
                            }
                        }
                        for (; j + 2 <= left; j += 2) {
                            const __m128i px = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(x + j * 4));
                            const __m128i wide = _mm_unpacklo_epi8(px, zero);
                            const __m128i first = _mm_unpacklo_epi16(wide, zero), second = _mm_unpackhi_epi16(wide, zero);
                            const __m128i rg = _mm_unpacklo_epi32(first, second), ba = _mm_unpackhi_epi32(first, second);
                            const __m128d r = _mm_cvtepi32_pd(rg), g = _mm_cvtepi32_pd(_mm_srli_si128(rg, 8)), b = _mm_cvtepi32_pd(ba);
                            __m128d s0 = _mm_mul_pd(va0, r), s1 = _mm_mul_pd(vb0, r), s2 = _mm_mul_pd(vc0, r);
                            s0 = _mm_add_pd(s0, _mm_mul_pd(va1, g)), s1 = _mm_add_pd(s1, _mm_mul_pd(vb1, g)), s2 = _mm_add_pd(s2, _mm_mul_pd(vc1, g));
                            s0 = _mm_add_pd(s0, _mm_mul_pd(va2, b)), s1 = _mm_add_pd(s1, _mm_mul_pd(vb2, b)), s2 = _mm_add_pd(s2, _mm_mul_pd(vc2, b));
                            const __m128i v0 = _mm_and_si128(HELD_TWO(s0), low), v1 = _mm_and_si128(HELD_TWO(s1), low), v2 = _mm_and_si128(HELD_TWO(s2), low);
                            const __m128i made = _mm_or_si128(_mm_or_si128(v0, _mm_slli_epi32(v1, 8)), _mm_or_si128(_mm_slli_epi32(v2, 16), _mm_and_si128(px, top)));
                            _mm_storel_epi64(reinterpret_cast<__m128i*>(o + j * 4), made);
                        }
                    }
                    for (; j < left; j++) {
                        const uint8_t* p = x + j * 4;
                        uint8_t* d = o + j * 4;
                        const double r = p[0], g = p[1], b = p[2];
                        const uint8_t keep = p[3];
                        double s0 = a0 * r, s1 = b0 * r, s2 = c0 * r;
                        const double t0 = a1 * g, t1 = b1 * g, t2 = c1 * g;
                        s0 = s0 + t0, s1 = s1 + t1, s2 = s2 + t2;
                        const double u0 = a2 * b, u1 = b2 * b, u2 = c2 * b;
                        s0 = s0 + u0, s1 = s1 + u1, s2 = s2 + u2;
                        const uint32_t v = static_cast<uint32_t>(held(s0)) | static_cast<uint32_t>(held(s1)) << 8 | static_cast<uint32_t>(held(s2)) << 16 |
                                           static_cast<uint32_t>(keep) << 24;
                        std::memcpy(d, &v, 4);
                    }
                    break;
                }
                for (int64_t j = 0; j < left; j++) {
                    const uint8_t* p = x + j * 4;
                    uint8_t* d = o + j * 4;
                    const uint8_t keep = p[3];
                    const uint8_t v0 = m0.of3(p), v1 = m1.of3(p), v2 = m2.of3(p);
                    d[0] = v0;
                    d[1] = v1;
                    d[2] = v2;
                    d[3] = keep;
                }
                break;
            }
            const uint64_t fourth = kinds >> 24;
            const bool grey = (constant & 0xFFFFFF) == 0 && rw == 4 && ww == 4 && size == 4 && nr >= 1 && nr <= 3 && (kinds & 0xFFFFFF) == (1u | 1u << 8 | 1u << 16) &&
                              (fourth == 5 || (fourth == 0)) && from[0] < 4 && from[1] < 4 && from[2] < 4;
            const uint8_t fixedFourth = static_cast<uint8_t>(constant >> 24);
            if (grey && alwaysByte) {
                // Its own loop, nothing to decide in it, which Clang does several at a time.
                const int32_t w0 = weight[0], w1 = nr > 1 ? weight[1] : 0, w2 = nr > 2 ? weight[2] : 0;
                const uint64_t r0 = from[0], r1 = nr > 1 ? from[1] : 0, r2 = nr > 2 ? from[2] : 0;
                const bool keepFourth = fourth == 5;
                int64_t j = 0;
                // Four pixels at a time (2026-11-15), where the mix ends in a shift alone: each
                // pixel's bytes made 16-bit, times the weight at each byte (the weights of a byte
                // read twice added), pairs added (pmaddwd) and the two halves of each pixel added,
                // shifted; the grey three times and the fourth byte the pixel's own or the
                // constant. The same sums as one at a time, in 32 bits.
                int32_t at[4] = {0, 0, 0, 0};
                at[r0] += w0, at[r1] += w1, at[r2] += w2;
                // A division too where it is a multiply (MixEnd's quick: what is divided from 0 to
                // 65535): the high 32 bits of each lane times the magic number, two lanes at a time.
                const bool divides = mixEnd.divisor != 1;
                bool wide = !divides || mixEnd.quick;
                for (int k = 0; k < 4; k++) wide = wide && at[k] >= -32768 && at[k] <= 32767;
                if (wide) {
                    const __m128i weights = _mm_setr_epi16(static_cast<int16_t>(at[0]), static_cast<int16_t>(at[1]), static_cast<int16_t>(at[2]),
                                                           static_cast<int16_t>(at[3]), static_cast<int16_t>(at[0]), static_cast<int16_t>(at[1]),
                                                           static_cast<int16_t>(at[2]), static_cast<int16_t>(at[3]));
                    const __m128i zero = _mm_setzero_si128(), added = _mm_set1_epi32(c), count = _mm_cvtsi32_si128(mixEnd.shift);
                    const __m128i magic = _mm_set1_epi32(static_cast<int32_t>(static_cast<uint32_t>(mixEnd.magic)));
                    const __m128i highs = _mm_slli_epi64(made128(_mm_cmpeq_epi32(zero, zero)), 32);
                    const __m128i fourthMask = _mm_set1_epi32(keepFourth ? static_cast<int32_t>(0xFF000000u) : 0);
                    const __m128i fourthFixed = _mm_set1_epi32(keepFourth ? 0 : static_cast<int32_t>(static_cast<uint32_t>(fixedFourth) << 24));
                    for (; j + 4 <= left; j += 4) {
                        const __m128i px = _mm_loadu_si128(reinterpret_cast<const __m128i*>(x + j * 4));
                        const __m128i lo = _mm_madd_epi16(_mm_unpacklo_epi8(px, zero), weights);
                        const __m128i hi = _mm_madd_epi16(_mm_unpackhi_epi8(px, zero), weights);
                        const __m128 lf = _mm_castsi128_ps(lo), hf = _mm_castsi128_ps(hi);
                        const __m128i firsts = _mm_castps_si128(_mm_shuffle_ps(lf, hf, _MM_SHUFFLE(2, 0, 2, 0)));
                        const __m128i seconds = _mm_castps_si128(_mm_shuffle_ps(lf, hf, _MM_SHUFFLE(3, 1, 3, 1)));
                        const __m128i sum = _mm_add_epi32(_mm_add_epi32(firsts, seconds), added);
                        __m128i v;
                        if (!divides) {
                            v = _mm_sra_epi32(sum, count);
                        } else {
                            const __m128i n = mixEnd.divideFirst ? sum : _mm_sra_epi32(sum, count);
                            const __m128i even = _mm_srli_epi64(_mm_mul_epu32(n, magic), 32);
                            const __m128i odd = _mm_and_si128(_mm_mul_epu32(_mm_srli_epi64(n, 32), magic), highs);
                            const __m128i q = _mm_or_si128(even, odd);
                            v = mixEnd.divideFirst ? _mm_sra_epi32(q, count) : q;
                        }
                        const __m128i grey = _mm_or_si128(_mm_or_si128(v, _mm_slli_epi32(v, 8)), _mm_slli_epi32(v, 16));
                        const __m128i out = _mm_or_si128(_mm_or_si128(grey, _mm_and_si128(px, fourthMask)), fourthFixed);
                        _mm_storeu_si128(reinterpret_cast<__m128i*>(o + j * 4), out);
                    }
                }
                for (; j < left; j++) {
                    const uint8_t* p = x + j * 4;
                    uint8_t* d = o + j * 4;
                    const uint8_t keep = keepFourth ? p[3] : fixedFourth;
                    const uint8_t v = static_cast<uint8_t>(mixEnd(w0 * p[r0] + w1 * p[r1] + w2 * p[r2] + c));
                    d[0] = v;
                    d[1] = v;
                    d[2] = v;
                    d[3] = keep;
                }
                break;
            }
            for (int64_t j = 0; j < left; j++) {
                const uint8_t* p = x + static_cast<uint64_t>(j) * rw;
                int32_t v = c;
                for (int k = 0; k < nr; k++) v += weight[k] * p[from[k]];
                v = mixEnd(v);
                if (!alwaysByte && static_cast<uint32_t>(v) > 255u) {
                    done = j;
                    break;
                }
                uint8_t* d = o + static_cast<uint64_t>(j) * ww;
                if (grey) {
                    const uint8_t keep = fourth == 5 ? p[3] : fixedFourth;
                    d[0] = d[1] = d[2] = static_cast<uint8_t>(v);
                    d[3] = keep;
                    continue;
                }
                uint64_t bits = constant;
                for (uint64_t b = 0; b < size; b++) {
                    const uint64_t kind = (kinds >> (8 * b)) & 0xFF;
                    if (kind == 0) continue;
                    const uint64_t byte = kind == 1 ? static_cast<uint64_t>(v) & 0xFF : kind >= 0x80 ? table[b][p[kind & 7]] : kind >= 0x60 ? fm[kind & 3](p) : p[kind - 2];
                    bits |= byte << (8 * b);  // as packb lays it on the constant
                }
                for (uint64_t b = 0; b < size; b++) d[b] = static_cast<uint8_t>(bits >> (8 * b));
            }
            break;
        }
        case kLoopWCopyItems: {
            // Items of a value type copied from one list looked at once to another, or along the
            // same one, each at a base plus the counter (2026-11-14: copy, crop, a grid's part):
            // words 50 to 52 the base written at, 63 to 65 the base read at (50, 63: 0 none, 1 an
            // operand), 55 the items' width, 56 what hidxsm is given (the bytes it reads, the
            // value's type number from bit 32), 57 what hsetsm is given (the bytes it stores in
            // bits 24 to 31, the type number). Moved at once: the bytes the steps would move.
            if (!a.ok() || !out.ok()) return;
            int64_t to = 0, from = 0, toFirst, toLast, fromFirst, fromLast;
            if (t[50] == 1 && !operand(base, t[51], t[52], 0, to)) return;
            if (t[63] == 1 && !operand(base, t[64], t[65], 0, from)) return;
            if (addOverflow(to, next, &toFirst) || addOverflow(to, end - 1, &toLast) || addOverflow(from, next, &fromFirst) ||
                addOverflow(from, end - 1, &fromLast) || toFirst < 0 || fromFirst < 0 || static_cast<uint64_t>(toLast) >= out.h[2] ||
                static_cast<uint64_t>(fromLast) >= a.h[1])
                return;
            const uint64_t width = t[55], read = t[56], stored = t[57];
            const uint64_t size = (stored >> 24) & 0xFF;
            // The value hidxsm makes is the type hsetsm stores (where not, the steps leave for the
            // VM at the first item), and every byte stored is one read.
            if ((read >> 32) != (stored >> 32) || size == 0 || size > (read & 0xFF) || size > width) return;
            uint8_t* o = reinterpret_cast<uint8_t*>(out.h[0]) + static_cast<uint64_t>(toFirst) * width;
            const uint8_t* x = reinterpret_cast<const uint8_t*>(a.h[0]) + static_cast<uint64_t>(fromFirst) * width;
            const uint64_t bytes = static_cast<uint64_t>(left) * width;
            // Along the same list, the items written after those read and among them: the steps
            // copy each over one still to be read, which one move would not.
            if (o > x && o < x + bytes) return;
            if (size == width) {
                // Forward, as the steps go (from a place after the one written, where they overlap).
                uint64_t n = bytes;
                moveBytes(o, x, n);
            } else {
                for (int64_t j = 0; j < left; j++)
                    for (uint64_t k = 0; k < size; k++) o[static_cast<uint64_t>(j) * width + k] = x[static_cast<uint64_t>(j) * width + k];
            }
            break;
        }
        case kLoopWAddItems: {
            // Items of a value type added one by one at the end of a list, from a list looked at
            // once at a base plus the counter (2026-11-15: to.add(from[i]), a grid's part and copy):
            // words 63 to 65 the base read at (63: 0 none, 1 an operand), 55 the slot of the list
            // added to, 56 the items' class, 57 the slot pushsm writes its true to. As many as the
            // list has room for moved at once, and its end moved on; the rest left to the steps
            // (pushsm leaves for the VM's add, which makes room). The list added to is no list
            // looked at once (regions.cpp, lookAtListsOnce): its items are never those read here
            // but where the same list is read through another name, and then only those it had.
            if (!a.ok()) return;
            int64_t from = 0, fromFirst, fromLast;
            if (t[63] == 1 && !operand(base, t[64], t[65], 0, from)) return;
            if (addOverflow(from, next, &fromFirst) || addOverflow(from, end - 1, &fromLast) || fromFirst < 0 ||
                static_cast<uint64_t>(fromLast) >= a.h[1])
                return;
            const uint8_t* fromList = reinterpret_cast<const uint8_t*>(a.h[3]);
            const uint8_t* fromPack = packOf(fromList, kStoreItems);
            uint8_t* pack;
            uint8_t* at = roomToAdd(base[t[55]], base, kStoreItems, pack);
            if (at == nullptr || fromPack == nullptr) return;
            const int64_t cls = static_cast<int64_t>(t[56]);
            if (word<int64_t>(pack + kPackItemClass) != cls || word<const void*>(pack + kPackItemType) != nullptr || word<uint32_t>(pack + kPackTypeSlot) != 0 ||
                word<int64_t>(fromPack + kPackItemClass) != cls || word<const void*>(fromPack + kPackItemType) != nullptr ||
                word<uint32_t>(fromPack + kPackTypeSlot) != 0)
                return;
            const uint64_t width = word<uint32_t>(pack + kPackWidth);
            if (width == 0 || width > 8 || word<uint32_t>(fromPack + kPackWidth) != width) return;
            const uint64_t room = static_cast<uint64_t>(word<const uint8_t*>(pack + kPackBlock + 16) - at) / width;
            done = static_cast<uint64_t>(left) < room ? left : static_cast<int64_t>(room);
            if (done == 0) return;
            const uint8_t* x = reinterpret_cast<const uint8_t*>(a.h[0]) + static_cast<uint64_t>(fromFirst) * width;
            uint8_t* o = at;
            uint64_t n = static_cast<uint64_t>(done) * width;
            moveBytes(o, x, n);
            uint8_t* const newEnd = at + static_cast<uint64_t>(done) * width;
            std::memcpy(pack + kPackBlock + 8, &newEnd, 8);
            const uint64_t count = word<uint64_t>(pack + kPackCount) + static_cast<uint64_t>(done);
            std::memcpy(pack + kPackCount, &count, 8);
            storeSlot(base, static_cast<int64_t>(t[57]), kKindBool, 1);
            break;
        }
        case kLoopWCountItems: {
            // Byte fields of each item counted into a list of ints (regions.cpp, countItems: a
            // histogram, a palette's bins): `counts[K + key] += v` for each store in order, the
            // key a byte field of the item or the key the stores share (fields shifted and or'd),
            // v a constant or a byte field; an item skipped where its skip's comparison holds.
            // Words: 50 to 54 where the items are read; 128 how many stores, 129 the items' width,
            // 130 how many terms the shared key has, three each from 131 (offset, right, left);
            // 143 to 145 the skip (comparison, offset, constant); from 146 four a store (K, its own
            // field or -1, 0 a constant v or 1 a field, v or the field). Every place any key can
            // reach within the counts, and no count able to leave an int's range however the
            // items fall.
            static_assert(kLoopWCountItems == 26, "regions.cpp's ah.shape 26");
            if (!a.ok() || !out.ok() || out.kind() != 1) return;
            const uint64_t n = t[128], width = t[129], nt = t[130];
            if (n == 0 || n > 8 || width == 0 || width > 0xFFFF || nt > 4) return;
            int64_t at = 0, first, last;
            if (!itemBase(base, at) || addOverflow(at, next, &first) || addOverflow(at, end - 1, &last) || first < 0 ||
                static_cast<uint64_t>(last) >= a.h[1])
                return;
            uint64_t toff[4] = {0, 0, 0, 0}, tshr[4] = {0, 0, 0, 0}, tshl[4] = {0, 0, 0, 0};
            uint64_t keyMost = 0;  // the largest the shared key can be
            for (uint64_t k = 0; k < nt; k++) {
                toff[k] = t[131 + 3 * k], tshr[k] = t[132 + 3 * k], tshl[k] = t[133 + 3 * k];
                if (toff[k] >= width || tshr[k] > 7 || tshl[k] > 31) return;
                keyMost |= (uint64_t{255} >> tshr[k]) << tshl[k];
            }
            const uint64_t skipOp = t[143], skipOff = t[144];
            const int64_t skipK = static_cast<int64_t>(t[145]);
            if (skipOp > 6 || (skipOp != 0 && skipOff >= width)) return;
            int64_t* counts = out.ints();
            int64_t K[8], v[8];
            int64_t own[8], kind[8];
            int64_t most = 0, least = 0;
            int64_t step = 0;  // how far one item may move a count, all stores together
            uint64_t from = ~uint64_t{0}, to = 0;  // every place a store can reach lies between
            for (uint64_t s = 0; s < n; s++) {
                const uint64_t* w = t + 146 + 4 * s;
                K[s] = static_cast<int64_t>(w[0]), own[s] = static_cast<int64_t>(w[1]), kind[s] = static_cast<int64_t>(w[2]), v[s] = static_cast<int64_t>(w[3]);
                if (own[s] < 0 && nt == 0) return;
                if (own[s] >= static_cast<int64_t>(width) || (kind[s] == 1 && (v[s] < 0 || v[s] >= static_cast<int64_t>(width))) || kind[s] < 0 || kind[s] > 1) return;
                const uint64_t reach = own[s] >= 0 ? 255 : keyMost;
                if (K[s] < 0 || static_cast<uint64_t>(K[s]) + reach >= out.h[1] || static_cast<uint64_t>(K[s]) + reach >= out.h[2]) return;
                step += kind[s] == 1 ? 255 : v[s] < 0 ? -v[s] : v[s];
                from = static_cast<uint64_t>(K[s]) < from ? static_cast<uint64_t>(K[s]) : from;
                to = static_cast<uint64_t>(K[s]) + reach > to ? static_cast<uint64_t>(K[s]) + reach : to;
            }
            // The counts there, once (the stores' ranges overlap: a palette's four, all of them).
            for (uint64_t k = from; k <= to; k++) {
                const int64_t now = counts[k];
                most = now > most ? now : most, least = now < least ? now : least;
            }
            int64_t reachAll;
            if (mulOverflow(step, left, &reachAll) || addOverflow(most, reachAll, &most) || subOverflow(least, reachAll, &least)) return;
            const uint8_t* x = a.bytes() + static_cast<uint64_t>(first) * width;
            if (n == 4 && nt == 0 && skipOp == 0 && kind[0] == 0 && kind[1] == 0 && kind[2] == 0 && kind[3] == 0 && v[0] == 1 && v[1] == 1 && v[2] == 1 &&
                v[3] == 1) {
                // Four ones, each at its own field (a histogram): their places held apart.
                int64_t *q0 = counts + K[0], *q1 = counts + K[1], *q2 = counts + K[2], *q3 = counts + K[3];
                const uint64_t o0 = static_cast<uint64_t>(own[0]), o1 = static_cast<uint64_t>(own[1]), o2 = static_cast<uint64_t>(own[2]),
                               o3 = static_cast<uint64_t>(own[3]);
                for (int64_t j = 0; j < left; j++) {
                    const uint8_t* p = x + static_cast<uint64_t>(j) * width;
                    q0[p[o0]]++;
                    q1[p[o1]]++;
                    q2[p[o2]]++;
                    q3[p[o3]]++;
                }
                break;
            }
            // The tables hold the key shifted down by its terms' least shift left (a key times four: 2).
            uint64_t low = 31;
            for (uint64_t k = 0; k < nt; k++) low = tshl[k] < low ? tshl[k] : low;
            if (n == 4 && nt >= 1 && nt <= 3 && own[0] < 0 && own[1] < 0 && own[2] < 0 && own[3] < 0 && (keyMost >> low) < 65536) {
                // As below, each term's part of the key and the skip read from tables of the
                // byte's 256 values (a stencil's stack holds them: under 2 KB), no shift or
                // comparison for each pixel.
                uint16_t part[3][256];
                uint8_t skipped[256];
                for (uint64_t k = 0; k < 3; k++)
                    for (uint64_t b = 0; b < 256; b++) part[k][b] = k < nt ? static_cast<uint16_t>((b >> tshr[k]) << (tshl[k] - low)) : 0;
                for (int64_t b = 0; b < 256; b++)
                    skipped[b] = skipOp == 0 ? 0 : skipOp == 1 ? b < skipK : skipOp == 2 ? b <= skipK : skipOp == 3 ? b > skipK : skipOp == 4 ? b >= skipK : skipOp == 5 ? b == skipK : b != skipK;
                const uint64_t o0 = toff[0], o1 = nt > 1 ? toff[1] : 0, o2 = nt > 2 ? toff[2] : 0, so = skipOp != 0 ? skipOff : 0;
                if (K[1] == K[0] + 1 && K[2] == K[0] + 2 && K[3] == K[0] + 3 && kind[0] == 1 && kind[1] == 1 && kind[2] == 1 && kind[3] == 0 && v[3] == 1) {
                    // A palette's bins exactly (2026-11-15): three fields summed and a count, side
                    // by side, through one place a pixel (the general loop below took twice the
                    // time a plain C++ loop does).
                    int64_t* q = counts + K[0];
                    const uint64_t va = static_cast<uint64_t>(v[0]), vb = static_cast<uint64_t>(v[1]), vc = static_cast<uint64_t>(v[2]);
                    const uint8_t* p = x;
                    if (nt == 3 && tshr[0] == 3 && tshr[1] == 3 && tshr[2] == 3 && tshl[0] == 12 && tshl[1] == 7 && tshl[2] == 2 && (skipOp == 0 || skipOp == 1)) {
                        // numeric.ww's key itself, (r >> 3) << 12 | (g >> 3) << 7 | (b >> 3) << 2, its
                        // shifts constants, and the see-through skip a comparison: no table read.
                        const int64_t below = skipOp == 1 ? skipK : -1;
                        if (width == 4 && o0 == 0 && o1 == 1 && o2 == 2 && va == 0 && vb == 1 && vc == 2 && (skipOp == 0 || so == 3)) {
                            // A Color's red, green, blue and alpha: the pixel read once, as a word.
                            int64_t* q = counts + K[0];
                            for (int64_t j = 0; j < left; j++, p += 4) {
                                uint32_t c;
                                std::memcpy(&c, p, 4);
                                if (static_cast<int64_t>(c >> 24) < below) continue;
                                const uint32_t r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255;
                                int64_t* bin = q + ((r >> 3) << 12 | (g >> 3) << 7 | (b >> 3) << 2);
                                bin[0] += r;
                                bin[1] += g;
                                bin[2] += b;
                                bin[3] += 1;
                            }
                            break;
                        }
                        for (int64_t j = 0; j < left; j++, p += width) {
                            if (static_cast<int64_t>(p[so]) < below) continue;
                            int64_t* bin = counts + K[0] +
                                           ((static_cast<uint64_t>(p[o0]) >> 3) << 12 | (static_cast<uint64_t>(p[o1]) >> 3) << 7 | (static_cast<uint64_t>(p[o2]) >> 3) << 2);
                            bin[0] += p[va];
                            bin[1] += p[vb];
                            bin[2] += p[vc];
                            bin[3] += 1;
                        }
                        break;
                    }
                    for (int64_t j = 0; j < left; j++, p += width) {
                        if (skipped[p[so]]) continue;
                        int64_t* bin = q + ((static_cast<uint64_t>(part[0][p[o0]]) | part[1][p[o1]] | part[2][p[o2]]) << low);
                        bin[0] += p[va];
                        bin[1] += p[vb];
                        bin[2] += p[vc];
                        bin[3] += 1;
                    }
                    break;
                }
                int64_t *q0 = counts + K[0], *q1 = counts + K[1], *q2 = counts + K[2], *q3 = counts + K[3];
                const uint64_t fo0 = kind[0] == 1 ? static_cast<uint64_t>(v[0]) : 0, fo1 = kind[1] == 1 ? static_cast<uint64_t>(v[1]) : 0;
                const uint64_t fo2 = kind[2] == 1 ? static_cast<uint64_t>(v[2]) : 0, fo3 = kind[3] == 1 ? static_cast<uint64_t>(v[3]) : 0;
                const int64_t mk0 = kind[0] == 1 ? 0xFF : 0, mk1 = kind[1] == 1 ? 0xFF : 0, mk2 = kind[2] == 1 ? 0xFF : 0, mk3 = kind[3] == 1 ? 0xFF : 0;
                const int64_t ck0 = kind[0] == 1 ? 0 : v[0], ck1 = kind[1] == 1 ? 0 : v[1], ck2 = kind[2] == 1 ? 0 : v[2], ck3 = kind[3] == 1 ? 0 : v[3];
                for (int64_t j = 0; j < left; j++) {
                    const uint8_t* p = x + static_cast<uint64_t>(j) * width;
                    if (skipped[p[so]]) continue;
                    const uint64_t key = (static_cast<uint64_t>(part[0][p[o0]]) | part[1][p[o1]] | part[2][p[o2]]) << low;
                    q0[key] += (static_cast<int64_t>(p[fo0]) & mk0) + ck0;
                    q1[key] += (static_cast<int64_t>(p[fo1]) & mk1) + ck1;
                    q2[key] += (static_cast<int64_t>(p[fo2]) & mk2) + ck2;
                    q3[key] += (static_cast<int64_t>(p[fo3]) & mk3) + ck3;
                }
                break;
            }
            if (n == 4 && nt >= 1 && nt <= 3 && own[0] < 0 && own[1] < 0 && own[2] < 0 && own[3] < 0) {
                // Four stores at the one shared key (a palette's sums and count): no loop over
                // them. A term past the key's own ones reads byte 0 and adds nothing (shifted out).
                const uint64_t o0 = toff[0], o1 = nt > 1 ? toff[1] : 0, o2 = nt > 2 ? toff[2] : 0;
                const uint64_t r0 = tshr[0], r1 = nt > 1 ? tshr[1] : 8, r2 = nt > 2 ? tshr[2] : 8;
                const uint64_t l0 = tshl[0], l1 = nt > 1 ? tshl[1] : 0, l2 = nt > 2 ? tshl[2] : 0;
                int64_t *q0 = counts + K[0], *q1 = counts + K[1], *q2 = counts + K[2], *q3 = counts + K[3];
                // A store's v: the byte at its offset where it is a field (mask 0xFF), else the constant.
                const uint64_t fo0 = kind[0] == 1 ? static_cast<uint64_t>(v[0]) : 0, fo1 = kind[1] == 1 ? static_cast<uint64_t>(v[1]) : 0;
                const uint64_t fo2 = kind[2] == 1 ? static_cast<uint64_t>(v[2]) : 0, fo3 = kind[3] == 1 ? static_cast<uint64_t>(v[3]) : 0;
                const int64_t mk0 = kind[0] == 1 ? 0xFF : 0, mk1 = kind[1] == 1 ? 0xFF : 0, mk2 = kind[2] == 1 ? 0xFF : 0, mk3 = kind[3] == 1 ? 0xFF : 0;
                const int64_t ck0 = kind[0] == 1 ? 0 : v[0], ck1 = kind[1] == 1 ? 0 : v[1], ck2 = kind[2] == 1 ? 0 : v[2], ck3 = kind[3] == 1 ? 0 : v[3];
                for (int64_t j = 0; j < left; j++) {
                    const uint8_t* p = x + static_cast<uint64_t>(j) * width;
                    if (skipOp != 0) {
                        const int64_t f = p[skipOff];
                        const bool holds = skipOp == 1 ? f < skipK : skipOp == 2 ? f <= skipK : skipOp == 3 ? f > skipK : skipOp == 4 ? f >= skipK : skipOp == 5 ? f == skipK : f != skipK;
                        if (holds) continue;
                    }
                    const uint64_t key = (static_cast<uint64_t>(p[o0]) >> r0) << l0 | (static_cast<uint64_t>(p[o1]) >> r1) << l1 | (static_cast<uint64_t>(p[o2]) >> r2) << l2;
                    q0[key] += (static_cast<int64_t>(p[fo0]) & mk0) + ck0;
                    q1[key] += (static_cast<int64_t>(p[fo1]) & mk1) + ck1;
                    q2[key] += (static_cast<int64_t>(p[fo2]) & mk2) + ck2;
                    q3[key] += (static_cast<int64_t>(p[fo3]) & mk3) + ck3;
                }
                break;
            }
            for (int64_t j = 0; j < left; j++) {
                const uint8_t* p = x + static_cast<uint64_t>(j) * width;
                if (skipOp != 0) {
                    const int64_t f = p[skipOff];
                    const bool holds = skipOp == 1 ? f < skipK : skipOp == 2 ? f <= skipK : skipOp == 3 ? f > skipK : skipOp == 4 ? f >= skipK : skipOp == 5 ? f == skipK : f != skipK;
                    if (holds) continue;
                }
                uint64_t key = 0;
                for (uint64_t k = 0; k < nt; k++) key |= (static_cast<uint64_t>(p[toff[k]]) >> tshr[k]) << tshl[k];
                for (uint64_t s = 0; s < n; s++)
                    counts[K[s] + static_cast<int64_t>(own[s] >= 0 ? p[own[s]] : key)] += kind[s] == 1 ? static_cast<int64_t>(p[v[s]]) : v[s];
            }
            break;
        }
        case kLoopWBlendNormal: {
            // The normal blend of a row (regions.cpp, blendNormal, says the formula and the
            // words): each backdrop pixel set from its source pixel, a see-through source's left;
            // every operation in the steps' order, so the same pixels. Refused for a NaN opacity
            // (min and max then not the same either way round).
            static_assert(kLoopWBlendNormal == 28, "regions.cpp's ah.shape 28");
            if (!a.ok() || !out.ok() || a.h[0] == out.h[0]) return;
            const Slot* g = reinterpret_cast<const Slot*>(ctx->globals) + t[97];
            if (g->kind != kKindObj || reinterpret_cast<uint64_t>(g->p) != t[98]) return;  // the class mksm checks
            const uint64_t tk = t[130];
            if (tk >= kRegionLists) return;
            const uint64_t* ht = ctx->lists + 4 * tk;
            if (ht[3] != 2 || ht[1] < 256) return;
            const double* u = reinterpret_cast<const double*>(ht[0]);
            const double op = bitsF(t[129]);
            if (op != op) return;
            int64_t sb = 0, db = 0, sFirst, sLast, dFirst, dLast;
            if (!itemBase(base, sb) || !itemBase(base, db, 56)) return;
            if (addOverflow(sb, next, &sFirst) || addOverflow(sb, end - 1, &sLast) || addOverflow(db, next, &dFirst) ||
                addOverflow(db, end - 1, &dLast) || sFirst < 0 || dFirst < 0 || static_cast<uint64_t>(sLast) >= a.h[1] ||
                static_cast<uint64_t>(dLast) >= out.h[1] || static_cast<uint64_t>(dLast) >= out.h[2])
                return;
            const uint8_t* sp = a.bytes() + static_cast<uint64_t>(sFirst) * 4;
            uint8_t* dp = out.bytes() + static_cast<uint64_t>(dFirst) * 4;
            {
#pragma clang fp contract(off)
                auto held = [](double v) {
                    const double m = 0.0 > v ? 0.0 : v;  // max(0, v), then min(1, m): as minf and maxf
                    const double c = 1.0 < m ? 1.0 : m;
                    return static_cast<uint8_t>(static_cast<int64_t>(c * 255.0 + 0.5));
                };
                for (int64_t j = 0; j < left; j++, sp += 4, dp += 4) {
                    const double sa = u[sp[3]] * op;
                    if (sa <= 0.0) continue;
                    const double ba = u[dp[3]];
                    const double ao = sa + ba * (1.0 - sa);
                    uint8_t made[4];
                    for (int c = 0; c < 3; c++) {
                        const double cs = u[sp[c]], cb = u[dp[c]];
                        const double cr = (1.0 - ba) * cs + ba * cs;
                        made[c] = held((sa * cr + ba * (1.0 - sa) * cb) / ao);
                    }
                    made[3] = held(ao);
                    dp[0] = made[0], dp[1] = made[1], dp[2] = made[2], dp[3] = made[3];
                }
            }
            break;
        }
        case kLoopWSampleBilinear: {
            // Bilinear sampling of a row (regions.cpp, sampleBilinear, says the formula and the
            // words): x and y each a float of `a`, the pixels read from `b`'s (w by h), the colour
            // set in `out`'s; every operation in the steps' order, so the same pixels. x and y
            // past an int's range stop it there, for floori's steps to leave by. No side of a min
            // or a max is ever NaN: x and y are numbers there, and the rest is made from them and
            // bytes.
            static_assert(kLoopWSampleBilinear == 29, "regions.cpp's ah.shape 29");
            if (!a.ok() || a.kind() != 2 || !b.ok() || b.kind() <= 3 || !out.ok() || out.kind() <= 3 || b.h[0] == out.h[0]) return;
            const Slot* g = reinterpret_cast<const Slot*>(ctx->globals) + t[97];
            if (g->kind != kKindObj || reinterpret_cast<uint64_t>(g->p) != t[98]) return;  // the class mksm checks
            int64_t xb = 0, yb = 0, ob = 0, w = 0, h = 0;
            if (!itemBase(base, xb) || !itemBase(base, yb, 63) || !itemBase(base, ob, 56) || !operand(base, t[130], t[131], 0, w) ||
                !operand(base, t[132], t[133], 0, h))
                return;
            // Every place held to the picture is in it.
            if (w < 1 || h < 1 || w > (int64_t{1} << 31) || h > (int64_t{1} << 31) || static_cast<uint64_t>(w * h) > b.h[1]) return;
            int64_t xFirst, xLast, yFirst, yLast, oFirst, oLast;
            if (addOverflow(xb, next, &xFirst) || addOverflow(xb, end - 1, &xLast) || addOverflow(yb, next, &yFirst) ||
                addOverflow(yb, end - 1, &yLast) || addOverflow(ob, next, &oFirst) || addOverflow(ob, end - 1, &oLast) ||
                xFirst < 0 || yFirst < 0 || oFirst < 0 || static_cast<uint64_t>(xLast) >= a.h[1] || static_cast<uint64_t>(yLast) >= a.h[1] ||
                static_cast<uint64_t>(oLast) >= out.h[1] || static_cast<uint64_t>(oLast) >= out.h[2])
                return;
            const double* xs = a.floats() + xFirst;
            const double* ys = a.floats() + yFirst;
            const uint8_t* px = b.bytes();
            uint8_t* dp = out.bytes() + static_cast<uint64_t>(oFirst) * 4;
            const double skipBelow = c1;
            {
#pragma clang fp contract(off)
                auto floored = [](double v) {  // as floori
                    const int64_t c = static_cast<int64_t>(v);
                    return c - (static_cast<double>(c) > v);
                };
                auto heldAt = [](int64_t v, int64_t top) {  // min(max(v, 0), top)
                    const int64_t m = v < 0 ? 0 : v;
                    return m > top ? top : m;
                };
                auto part = [](double v) {  // min(255, max(0, v + 0.5)) cut, as a byte
                    const double s = v + 0.5;
                    const double m = 0.0 > s ? 0.0 : s;
                    return static_cast<uint8_t>(static_cast<int64_t>(255.0 < m ? 255.0 : m));
                };
                for (int64_t j = 0; j < left; j++, dp += 4) {
                    const double x = xs[j];
                    if (x < skipBelow) continue;
                    const double y = ys[j];
                    if (!FITS_INT(x) || !FITS_INT(y)) {
                        done = j;
                        break;
                    }
                    const int64_t ix = floored(x), iy = floored(y);
                    const double u = x - static_cast<double>(ix), tt = y - static_cast<double>(iy);
                    const int64_t x0 = heldAt(ix, w - 1), x1 = heldAt(ix + 1, w - 1);
                    const int64_t y0 = heldAt(iy, h - 1) * w, y1 = heldAt(iy + 1, h - 1) * w;
                    const uint8_t* q0 = px + static_cast<uint64_t>(y0 + x0) * 4;
                    const uint8_t* q1 = px + static_cast<uint64_t>(y0 + x1) * 4;
                    const uint8_t* q2 = px + static_cast<uint64_t>(y1 + x0) * 4;
                    const uint8_t* q3 = px + static_cast<uint64_t>(y1 + x1) * 4;
                    const double su = 1.0 - u, st = 1.0 - tt;
                    const double a0 = q0[3], a1 = q1[3], a2 = q2[3], a3 = q3[3];
                    const double k0 = a0 / 255.0, k1 = a1 / 255.0, k2 = a2 / 255.0, k3 = a3 / 255.0;
                    double c[3];
                    for (int p = 0; p < 3; p++)
                        c[p] = (static_cast<double>(q0[p]) * k0 * su + static_cast<double>(q1[p]) * k1 * u) * st +
                               (static_cast<double>(q2[p]) * k2 * su + static_cast<double>(q3[p]) * k3 * u) * tt;
                    const double al = (a0 * su + a1 * u) * st + (a2 * su + a3 * u) * tt;
                    const double am = 0.0 > al ? 0.0 : al;
                    const double ac = 255.0 < am ? 255.0 : am;
                    const int64_t ab = static_cast<int64_t>(ac + 0.5);
                    const double mul = static_cast<double>(ab < 1 ? ab : 1) * (255.0 / (ac < 1.0e-300 ? 1.0e-300 : ac));
                    dp[0] = part(c[0] * mul), dp[1] = part(c[1] * mul), dp[2] = part(c[2] * mul), dp[3] = static_cast<uint8_t>(ab);
                }
            }
            break;
        }
        case kLoopWFindWord: {
            // Items four bytes wide, each read as one word, until one is not `want` (regions.cpp,
            // recognise, kLoopWFindWord: inkBox's scans): item first + dir (next + j), dir 1 or -1.
            // It stops before that one, for the loop's own steps to find it. Words 50 to 53 the
            // first (the base), 54 dir, 130 and 131 the word. Four items a compare.
            static_assert(kLoopWFindWord == 33, "regions.cpp's ah.shape 33");
            if (!a.ok() || a.kind() <= 3) return;
            const int64_t lim = int64_t{1} << 50, dir = static_cast<int64_t>(t[54]);
            int64_t first = 0, want = 0;
            if ((t[50] == 1 && !operand(base, t[51], t[52], 0, first)) || !operand(base, t[130], t[131], 0, want)) return;
            if ((dir != 1 && dir != -1) || !small(t[53]) || first < -lim || first > lim || next > lim || end > lim) return;
            first += static_cast<int64_t>(t[53]);
            const int64_t i0 = first + dir * next, i1 = first + dir * (end - 1);
            if (i0 < 0 || i1 < 0 || static_cast<uint64_t>(i0) >= a.h[1] || static_cast<uint64_t>(i1) >= a.h[1]) return;
            if (want < 0 || want > 0xFFFFFFFF) {  // no item's word is it: the steps from the first
                done = 0;
                break;
            }
            const uint32_t w32 = static_cast<uint32_t>(want);
            const __m128i wv = _mm_set1_epi32(static_cast<int>(w32));
            const uint8_t* p = a.bytes() + static_cast<uint64_t>(i0) * 4;
            int64_t j = 0;
            bool found = false;
            if (dir == 1) {
                for (; j + 4 <= left; j += 4, p += 16) {
                    const int same = _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p)), wv)));
                    if (same != 0xF) {
                        done = j + trailingZeros(static_cast<uint64_t>(~same & 0xF));
                        found = true;
                        break;
                    }
                }
            } else {
                // Items i0 - j - 3 to i0 - j, the last of them the first in the loop's order.
                for (; j + 4 <= left; j += 4, p -= 16) {
                    const int same = _mm_movemask_ps(_mm_castsi128_ps(_mm_cmpeq_epi32(_mm_loadu_si128(reinterpret_cast<const __m128i*>(p - 12)), wv)));
                    if (same != 0xF) {
                        done = j + 3 - (63 - leadingZeros(static_cast<uint64_t>(~same & 0xF)));
                        found = true;
                        break;
                    }
                }
            }
            if (found) break;
            for (; j < left; j++, p += 4 * dir) {
                uint32_t c;
                std::memcpy(&c, p, 4);
                if (c != w32) {
                    done = j;
                    break;
                }
            }
            break;
        }
        case kLoopFMulAdd4: {
            // Four multiply-adds of a row in one pass (regions.cpp, mulAdd4, says the words):
            // o[j] = (((o[j] + x0[j] * w0) + x1[j] * w1) + x2[j] * w2) + x3[j] * w3, or the first
            // product to start; two floats at a time, each lane the same operations in the same
            // order. `out` and `a` two lists (what matched it says so; checked again here).
            static_assert(kLoopFMulAdd4 == 32, "regions.cpp's ah.shape 32");
            if (!out.ok() || out.kind() != 2 || !a.ok() || a.kind() != 2 || out.h[0] == a.h[0]) return;
            const int64_t lim = int64_t{1} << 50;
            int64_t ob = 0, xb[4] = {0, 0, 0, 0};
            if (t[50] == 1 && !operand(base, t[51], t[52], 0, ob)) return;
            if (!small(t[53]) || ob < -lim || ob > lim || next > lim || end > lim) return;
            ob += static_cast<int64_t>(t[53]);
            if (ob + next < 0 || static_cast<uint64_t>(ob + end - 1) >= out.h[1] || static_cast<uint64_t>(ob + end - 1) >= out.h[2]) return;
            for (int q = 0; q < 4; q++) {
                const uint64_t* w4 = t + 130 + 4 * q;
                if (w4[0] == 1 && !operand(base, w4[1], w4[2], 0, xb[q])) return;
                if (!small(w4[3]) || xb[q] < -lim || xb[q] > lim) return;
                xb[q] += static_cast<int64_t>(w4[3]);
                if (xb[q] + next < 0 || static_cast<uint64_t>(xb[q] + end - 1) >= a.h[1]) return;
            }
            double* o = out.floats() + ob + next;
            const double* x0 = a.floats() + xb[0] + next;
            const double* x1 = a.floats() + xb[1] + next;
            const double* x2 = a.floats() + xb[2] + next;
            const double* x3 = a.floats() + xb[3] + next;
            const double w0 = bitsF(t[146]), w1 = bitsF(t[147]), w2 = bitsF(t[148]), w3 = bitsF(t[149]);
            const bool start = t[7] == 1;
            const __m128d v0 = _mm_set1_pd(w0), v1 = _mm_set1_pd(w1), v2 = _mm_set1_pd(w2), v3 = _mm_set1_pd(w3);
            int64_t j = 0;
            for (; j + 2 <= left; j += 2) {
                const __m128d p0 = _mm_mul_pd(_mm_loadu_pd(x0 + j), v0);
                __m128d s = start ? p0 : _mm_add_pd(_mm_loadu_pd(o + j), p0);
                s = _mm_add_pd(s, _mm_mul_pd(_mm_loadu_pd(x1 + j), v1));
                s = _mm_add_pd(s, _mm_mul_pd(_mm_loadu_pd(x2 + j), v2));
                s = _mm_add_pd(s, _mm_mul_pd(_mm_loadu_pd(x3 + j), v3));
                _mm_storeu_pd(o + j, s);
            }
            {
#pragma clang fp contract(off)
                for (; j < left; j++) {
                    const double p0 = x0[j] * w0;
                    double s = start ? p0 : o[j] + p0;
                    s = s + x1[j] * w1;
                    s = s + x2[j] * w2;
                    s = s + x3[j] * w3;
                    o[j] = s;
                }
            }
            break;
        }
        case kLoopWGatherPixels: {
            // Pixels gathered and made four floats as they are added (regions.cpp, gatherPixels,
            // says the words): out[o + p] += c[p] * m * w, c = a's item from + idx[i + x], m its
            // alpha / 255.0 (the context's table of them, the same number), w the weight list's
            // float at i + x; alpha times (m, 1.0) for the fourth, the same as alpha. An index
            // whose pixel is not in `a` stops it there, for the steps to throw.
            static_assert(kLoopWGatherPixels == 31, "regions.cpp's ah.shape 31");
            const uint64_t wk = t[129];
            if (wk >= kRegionLists || !out.ok() || out.kind() != 2 || !a.ok() || a.kind() <= 3 || !b.ok() || b.kind() != 1) return;
            const uint64_t* hw = ctx->lists + 4 * wk;
            if (hw[3] != 2 || hw[0] == out.h[0]) return;
            int64_t ob = 0, ib = 0, from = 0;
            if ((t[50] == 1 && !operand(base, t[51], t[52], 0, ob)) || (t[63] == 1 && !operand(base, t[64], t[65], 0, ib)) ||
                (t[130] == 1 && !operand(base, t[131], t[132], 0, from)))
                return;
            const int64_t lim = int64_t{1} << 50;
            if (!small(t[53]) || !small(t[66]) || ob < -lim || ob > lim || ib < -lim || ib > lim || from < -lim || from > lim || next > lim || end > lim) return;
            ob += static_cast<int64_t>(t[53]), ib += static_cast<int64_t>(t[66]);
            const int64_t oFirst = ob + 4 * next, oLast = ob + 4 * (end - 1) + 3, iFirst = ib + next, iLast = ib + end - 1;
            if (oFirst < 0 || iFirst < 0 || static_cast<uint64_t>(oLast) >= out.h[1] || static_cast<uint64_t>(oLast) >= out.h[2] ||
                static_cast<uint64_t>(iLast) >= b.h[1] || static_cast<uint64_t>(iLast) >= hw[1])
                return;
            double* o = out.floats() + oFirst;
            const uint8_t* items = a.bytes();
            const uint64_t count = a.h[1];
            const int64_t* idx = b.ints() + iFirst;
            const double* w = reinterpret_cast<const double*>(hw[0]) + iFirst;
            const double* units = ctx->shared->units;
            const __m128i none = _mm_setzero_si128();
            const bool first = t[7] == 1;  // 0.0 plus each, not the float there plus it
            for (int64_t j = 0; j < left; j++, o += 4) {
                const int64_t c = idx[j];
                if (c < -lim || c > lim || from + c < 0 || static_cast<uint64_t>(from + c) >= count) {
                    done = j;
                    break;
                }
                uint32_t px;
                std::memcpy(&px, items + static_cast<uint64_t>(from + c) * 4, 4);
                const __m128i v = _mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(static_cast<int>(px)), none), none);
                const double m = units[px >> 24];
                const __m128d wt = _mm_set1_pd(w[j]);
                const __m128d rg = _mm_mul_pd(_mm_mul_pd(_mm_cvtepi32_pd(v), _mm_set1_pd(m)), wt);
                const __m128d ba = _mm_mul_pd(_mm_mul_pd(_mm_cvtepi32_pd(_mm_shuffle_epi32(v, 0x0E)), _mm_set_pd(1.0, m)), wt);
                const __m128d o01 = first ? _mm_setzero_pd() : _mm_loadu_pd(o), o23 = first ? _mm_setzero_pd() : _mm_loadu_pd(o + 2);
                _mm_storeu_pd(o, _mm_add_pd(o01, rg));
                _mm_storeu_pd(o + 2, _mm_add_pd(o23, ba));
            }
            break;
        }
        case kLoopWApartItems: {
            // How far apart two pixels are (regions.cpp, apartItems, says the words): out[o + j]
            // = the most |p[c] - q[c]| of the four bytes c, p item i + j of `a`, q item k + j of
            // `b`, each four bytes wide; `out` a list of ints.
            static_assert(kLoopWApartItems == 30, "regions.cpp's ah.shape 30");
            if (!out.ok() || out.kind() != 1 || !a.ok() || a.kind() <= 3 || !b.ok() || b.kind() <= 3) return;
            int64_t ob = 0, pb = 0, qb = 0;
            if ((t[50] == 1 && !operand(base, t[51], t[52], 0, ob)) || (t[63] == 1 && !operand(base, t[64], t[65], 0, pb)) ||
                (t[130] == 1 && !operand(base, t[131], t[132], 0, qb)))
                return;
            const int64_t lim = int64_t{1} << 50;
            if (!small(t[53]) || !small(t[66]) || !small(t[133]) || ob < -lim || ob > lim || pb < -lim || pb > lim || qb < -lim || qb > lim || next > lim ||
                end > lim)
                return;
            ob += static_cast<int64_t>(t[53]), pb += static_cast<int64_t>(t[66]), qb += static_cast<int64_t>(t[133]);
            if (ob + next < 0 || pb + next < 0 || qb + next < 0 || static_cast<uint64_t>(ob + end - 1) >= out.h[1] || static_cast<uint64_t>(ob + end - 1) >= out.h[2] ||
                static_cast<uint64_t>(pb + end - 1) >= a.h[1] || static_cast<uint64_t>(qb + end - 1) >= b.h[1])
                return;
            const uint8_t* p = a.bytes() + static_cast<uint64_t>(pb + next) * 4;
            const uint8_t* q = b.bytes() + static_cast<uint64_t>(qb + next) * 4;
            int64_t* o = out.ints() + ob + next;
            // Four pixels at a time: each byte's distance (the two ways' saturated differences
            // or'd), the most of each pixel's four bytes, widened to ints.
            const __m128i low = made128(_mm_set1_epi32(0xFF));
            const __m128i zero = _mm_setzero_si128();
            int64_t j = 0;
            for (; j + 4 <= left; j += 4, p += 16, q += 16) {
                const __m128i pv = _mm_loadu_si128(reinterpret_cast<const __m128i*>(p));
                const __m128i qv = _mm_loadu_si128(reinterpret_cast<const __m128i*>(q));
                __m128i d = _mm_or_si128(_mm_subs_epu8(pv, qv), _mm_subs_epu8(qv, pv));
                d = _mm_max_epu8(d, _mm_srli_epi32(d, 16));
                d = _mm_and_si128(_mm_max_epu8(d, _mm_srli_epi32(d, 8)), low);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(o + j), _mm_unpacklo_epi32(d, zero));
                _mm_storeu_si128(reinterpret_cast<__m128i*>(o + j + 2), _mm_unpackhi_epi32(d, zero));
            }
            for (; j < left; j++, p += 4, q += 4) {
                int64_t most = 0;
                for (int c = 0; c < 4; c++) {
                    const int64_t d = p[c] > q[c] ? p[c] - q[c] : q[c] - p[c];
                    most = d > most ? d : most;
                }
                o[j] = most;
            }
            break;
        }
        case kLoopFGather4: {
            // Four floats a pixel each plus a gathered float times a weight (regions.cpp,
            // gather4: scaling's across pass): out[o + p] = out[o + p] + line[4 idx[i] + p] * w[i]
            // for p from 0 to 3, o the out base plus four times the counter, i the index and
            // weight lists' base plus the counter. Words 50 to 52 the out base, 63 to 66 the other
            // base, 129 the weight list. An index whose four floats are not in the line stops it
            // there, for the steps to throw.
            static_assert(kLoopFGather4 == 27, "regions.cpp's ah.shape 27");
            const uint64_t wk = t[129];
            if (wk >= kRegionLists || !out.ok() || out.kind() != 2 || !a.ok() || a.kind() != 2 || !b.ok() || b.kind() != 1) return;
            const uint64_t* hw = ctx->lists + 4 * wk;
            if (hw[3] != 2 || hw[0] == out.h[0] || a.h[0] == out.h[0]) return;
            int64_t ob = 0, ib = 0;
            if (t[50] == 1 && !operand(base, t[51], t[52], 0, ob)) return;
            if (t[63] == 1 && !operand(base, t[64], t[65], 0, ib)) return;
            if (!small(t[66]) || ob < -(int64_t{1} << 50) || ob > (int64_t{1} << 50) || ib < -(int64_t{1} << 50) || ib > (int64_t{1} << 50) ||
                next > (int64_t{1} << 50) || end > (int64_t{1} << 50))
                return;
            ib += static_cast<int64_t>(t[66]);
            const int64_t oFirst = ob + 4 * next, oLast = ob + 4 * (end - 1) + 3, iFirst = ib + next, iLast = ib + end - 1;
            if (oFirst < 0 || iFirst < 0 || static_cast<uint64_t>(oLast) >= out.h[1] || static_cast<uint64_t>(oLast) >= out.h[2] ||
                static_cast<uint64_t>(iLast) >= b.h[1] || static_cast<uint64_t>(iLast) >= hw[1])
                return;
            double* o = out.floats() + oFirst;
            const double* line = a.floats();
            const uint64_t lineCount = a.h[1];
            const int64_t* idx = b.ints() + iFirst;
            const double* w = reinterpret_cast<const double*>(hw[0]) + iFirst;
            {
#pragma clang fp contract(off)
                for (int64_t j = 0; j < left; j++, o += 4) {
                    const int64_t c = idx[j];
                    if (c < 0 || c > (int64_t{1} << 58) || static_cast<uint64_t>(4 * c + 3) >= lineCount) {
                        done = j;
                        break;
                    }
                    // Two floats at a time, each lane the steps' multiply and then add.
                    const __m128d wt = _mm_set1_pd(w[j]);
                    const double* q = line + 4 * c;
                    _mm_storeu_pd(o, _mm_add_pd(_mm_loadu_pd(o), _mm_mul_pd(_mm_loadu_pd(q), wt)));
                    _mm_storeu_pd(o + 2, _mm_add_pd(_mm_loadu_pd(o + 2), _mm_mul_pd(_mm_loadu_pd(q + 2), wt)));
                }
            }
            break;
        }
        case kLoopWToFloats:
        case kLoopWFromFloats: {
            // Colours made four floats a pixel, or back (2026-11-15: numeric.ww's __premultiplied
            // and __unpremultiplied; regions.cpp, colorFloats, says what each works out and the
            // words). Each base the counter (times four for the floats) plus an operand and a
            // constant: words 50 to 53 the list written's, 63 to 66 the list read's.
            const bool to = t[0] == kLoopWToFloats;
            const Items& floats = to ? out : a;
            const Items& items = to ? a : out;
            if (!floats.ok() || floats.kind() != 2 || !items.ok() || items.kind() <= 3) return;
            int64_t ob = 0, ab = 0;
            if (t[50] == 1 && !operand(base, t[51], t[52], 0, ob)) return;
            if (t[63] == 1 && !operand(base, t[64], t[65], 0, ab)) return;
            if (!small(t[53]) || !small(t[66]) || ob < -(int64_t{1} << 50) || ob > (int64_t{1} << 50) || ab < -(int64_t{1} << 50) || ab > (int64_t{1} << 50) ||
                next > (int64_t{1} << 50) || end > (int64_t{1} << 50))
                return;
            ob += static_cast<int64_t>(t[53]), ab += static_cast<int64_t>(t[66]);
            const int64_t fb = to ? ob : ab, ib = to ? ab : ob;
            const int64_t fFirst = fb + 4 * next, fLast = fb + 4 * (end - 1) + 3, iFirst = ib + next, iLast = ib + end - 1;
            if (fFirst < 0 || iFirst < 0 || static_cast<uint64_t>(fLast) >= floats.h[to ? 2 : 1] || static_cast<uint64_t>(iLast) >= items.h[to ? 1 : 2]) return;
            double* f = floats.floats() + fFirst;
            uint8_t* p = items.bytes() + static_cast<uint64_t>(iFirst) * 4;
            if (to) {
                // alpha / 255.0 read from the context's table of them (2026-11-15: a division a
                // pixel was most of a big picture's scaling); red and green multiplied together.
                // The pixel's four bytes widened to ints and made doubles two at a time; blue and
                // alpha times (m, 1.0): alpha, a whole number, the same times 1.
                const double* units = ctx->shared->units;
                const __m128i none = _mm_setzero_si128();
                for (int64_t j = 0; j < left; j++, p += 4, f += 4) {
                    uint32_t c;
                    std::memcpy(&c, p, 4);
                    const __m128i v = _mm_unpacklo_epi16(_mm_unpacklo_epi8(_mm_cvtsi32_si128(static_cast<int>(c)), none), none);
                    const double m = units[c >> 24];
                    _mm_storeu_pd(f, _mm_mul_pd(_mm_cvtepi32_pd(v), _mm_set1_pd(m)));
                    _mm_storeu_pd(f + 2, _mm_mul_pd(_mm_cvtepi32_pd(_mm_shuffle_epi32(v, 0x0E)), _mm_set_pd(1.0, m)));
                }
                break;
            }
            const Slot* g = reinterpret_cast<const Slot*>(ctx->globals) + t[97];
            if (g->kind != kKindObj || reinterpret_cast<uint64_t>(g->p) != t[98]) return;  // the class mksm checks
            auto part = [](double v) {
                v = v + 0.5;
                v = v > 0.0 ? v : 0.0;
                return static_cast<uint8_t>(static_cast<int64_t>(v < 255.0 ? v : 255.0));
            };
            // Two pixels at a time (2026-11-15: a division a pixel, one after another, was a fifth
            // of a big picture's scaling): each lane a pixel, every operation the one below, max
            // and min given the bound as their second side (that side where the two are equal,
            // as below); a pair with a NaN left to the loop below, which stops there.
            int64_t j = 0;
            {
                const __m128d zero = _mm_setzero_pd(), half = _mm_set1_pd(0.5), one = _mm_set1_pd(1.0), top = _mm_set1_pd(255.0);
                for (; j + 2 <= left; j += 2, p += 8, f += 8) {
                    const __m128d a01 = _mm_loadu_pd(f), a23 = _mm_loadu_pd(f + 2), b01 = _mm_loadu_pd(f + 4), b23 = _mm_loadu_pd(f + 6);
                    const __m128d nan = _mm_or_pd(_mm_or_pd(_mm_cmpunord_pd(a01, a01), _mm_cmpunord_pd(a23, a23)),
                                                  _mm_or_pd(_mm_cmpunord_pd(b01, b01), _mm_cmpunord_pd(b23, b23)));
                    if (_mm_movemask_pd(nan) != 0) break;
                    const __m128d r = _mm_unpacklo_pd(a01, b01), gr = _mm_unpackhi_pd(a01, b01), bl = _mm_unpacklo_pd(a23, b23), al0 = _mm_unpackhi_pd(a23, b23);
                    const __m128d al = _mm_min_pd(_mm_max_pd(al0, zero), top);
                    const __m128d up = _mm_add_pd(al, half);
                    const __m128d gate = _mm_and_pd(_mm_cmpge_pd(up, one), one);  // min(1, (al + 0.5) cut): al + 0.5 is at least 0
                    const __m128d m = _mm_mul_pd(gate, _mm_div_pd(top, _mm_max_pd(al, half)));
                    auto parts = [&](__m128d v) {  // part(), each lane
                        return _mm_cvttpd_epi32(_mm_min_pd(_mm_max_pd(_mm_add_pd(v, half), zero), top));
                    };
                    alignas(16) int32_t pr[4], pg[4], pb[4], pa[4];
                    _mm_store_si128(reinterpret_cast<__m128i*>(pr), parts(_mm_mul_pd(r, m)));
                    _mm_store_si128(reinterpret_cast<__m128i*>(pg), parts(_mm_mul_pd(gr, m)));
                    _mm_store_si128(reinterpret_cast<__m128i*>(pb), parts(_mm_mul_pd(bl, m)));
                    _mm_store_si128(reinterpret_cast<__m128i*>(pa), parts(al));
                    p[0] = static_cast<uint8_t>(pr[0]), p[1] = static_cast<uint8_t>(pg[0]), p[2] = static_cast<uint8_t>(pb[0]), p[3] = static_cast<uint8_t>(pa[0]);
                    p[4] = static_cast<uint8_t>(pr[1]), p[5] = static_cast<uint8_t>(pg[1]), p[6] = static_cast<uint8_t>(pb[1]), p[7] = static_cast<uint8_t>(pa[1]);
                }
            }
            for (; j < left; j++, p += 4, f += 4) {
                // Where any is NaN, the steps from there (as the VM's min and max have it).
                if (f[0] != f[0] || f[1] != f[1] || f[2] != f[2] || f[3] != f[3]) {
                    done = j;
                    break;
                }
                double al = f[3] > 0.0 ? f[3] : 0.0;
                al = al < 255.0 ? al : 255.0;
                const int64_t cut = static_cast<int64_t>(al + 0.5);
                const double gate = static_cast<double>(cut < 1 ? cut : 1);
                const double m = gate * (255.0 / (al > 0.5 ? al : 0.5));
                const uint8_t r = part(f[0] * m), gr = part(f[1] * m), b = part(f[2] * m), alpha = part(al);
                p[0] = r, p[1] = gr, p[2] = b, p[3] = alpha;
            }
            break;
        }
        case kLoopFMulAdd: {
            // A tap of a convolution (2026-11-15: __mulAdd): out[ob + j] = a[ab + j] * c1, or
            // out[ob + j] + that where word 55 says, each base the counter plus an operand (words
            // 50 to 52 out's, 63 to 65 a's; 50, 63: 0 none, 1 an operand). Forward, one item at a
            // time, as the steps go: the same where the two are one list.
            if (!out.ok() || !a.ok() || out.kind() != 2 || a.kind() != 2) return;
            int64_t ob = 0, ab = 0, oFirst, oLast, aFirst, aLast;
            if (t[50] == 1 && !operand(base, t[51], t[52], 0, ob)) return;
            if (t[63] == 1 && !operand(base, t[64], t[65], 0, ab)) return;
            if (addOverflow(ob, next, &oFirst) || addOverflow(ob, end - 1, &oLast) || addOverflow(ab, next, &aFirst) ||
                addOverflow(ab, end - 1, &aLast) || oFirst < 0 || aFirst < 0 || static_cast<uint64_t>(oLast) >= out.h[2] ||
                static_cast<uint64_t>(oLast) >= out.h[1] || static_cast<uint64_t>(aLast) >= a.h[1])
                return;
            double* o = out.floats() + oFirst;
            const double* x = a.floats() + aFirst;
            // Two at a time where that reads nothing the one at a time would have written
            // first: x at o or after it, or two or more before it (2026-11-15: a blur's
            // 150 multiply-adds a pixel). Each lane the same multiply, then add.
            int64_t j = 0;
            if (x >= o || x + 2 <= o) {
                const __m128d c = _mm_set1_pd(c1);
                if (t[55] != 0) {
                    for (; j + 2 <= left; j += 2) _mm_storeu_pd(o + j, _mm_add_pd(_mm_loadu_pd(o + j), _mm_mul_pd(_mm_loadu_pd(x + j), c)));
                } else {
                    for (; j + 2 <= left; j += 2) _mm_storeu_pd(o + j, _mm_mul_pd(_mm_loadu_pd(x + j), c));
                }
            }
            if (t[55] != 0) {
#pragma clang fp contract(off)
                for (; j < left; j++) {
                    const double m = x[j] * c1;
                    o[j] = o[j] + m;
                }
            } else {
                for (; j < left; j++) o[j] = x[j] * c1;
            }
            break;
        }
        case kLoopWSameItems: {
            // Items of two lists looked at once compared, each at a base plus the counter, until
            // two are not the same (2026-11-14: an Image's ==): words 50 to 52 the first's base, 63
            // to 65 the second's (50, 63: 0 none, 1 an operand), 55 how many bytes of each. Those
            // the same moved past; the first two that differ left to the loop's own steps.
            if (!a.ok() || !b.ok()) return;
            int64_t atA = 0, atB = 0, firstA, lastA, firstB, lastB;
            if (t[50] == 1 && !operand(base, t[51], t[52], 0, atA)) return;
            if (t[63] == 1 && !operand(base, t[64], t[65], 0, atB)) return;
            if (addOverflow(atA, next, &firstA) || addOverflow(atA, end - 1, &lastA) || addOverflow(atB, next, &firstB) ||
                addOverflow(atB, end - 1, &lastB) || firstA < 0 || firstB < 0 || static_cast<uint64_t>(lastA) >= a.h[1] ||
                static_cast<uint64_t>(lastB) >= b.h[1])
                return;
            const uint8_t* packA = packOf(reinterpret_cast<const uint8_t*>(a.h[3]), kStoreItems);
            const uint8_t* packB = packOf(reinterpret_cast<const uint8_t*>(b.h[3]), kStoreItems);
            if (packA == nullptr || packB == nullptr) return;
            const uint64_t width = word<uint32_t>(packA + kPackWidth), size = t[55];
            if (width == 0 || width != word<uint32_t>(packB + kPackWidth) || size == 0 || size > width) return;
            const uint8_t* x = reinterpret_cast<const uint8_t*>(a.h[0]) + static_cast<uint64_t>(firstA) * width;
            const uint8_t* y = reinterpret_cast<const uint8_t*>(b.h[0]) + static_cast<uint64_t>(firstB) * width;
            int64_t j = 0;
            if (size == width) {
                // Whole items one after another: eight bytes at a time to the first that differ.
                const uint64_t bytes = static_cast<uint64_t>(left) * width;
                uint64_t k = 0;
                while (k + 8 <= bytes && word<uint64_t>(x + k) == word<uint64_t>(y + k)) k += 8;
                while (k < bytes && x[k] == y[k]) k++;
                j = static_cast<int64_t>(k / width);
            } else {
                for (; j < left; j++) {
                    bool same = true;
                    for (uint64_t k = 0; k < size; k++) same &= x[static_cast<uint64_t>(j) * width + k] == y[static_cast<uint64_t>(j) * width + k];
                    if (!same) break;
                }
            }
            done = j;
            break;
        }
        case kLoopWFillItems: {
            // Items of a list looked at once at base + counter set to one value (2026-11-13:
            // image[x, y] = c): word 55 the items' width, 56 and 57 where the value is (1 a slot,
            // 2 a captured variable, and which), 58 what hsetsm is given (the value's type number
            // in the high half, how many of its bytes in bits 24 to 31).
            if (!out.ok()) return;
            int64_t at, first, last;
            if (!itemBase(base, at) || addOverflow(at, next, &first) || addOverflow(at, end - 1, &last) || first < 0 ||
                static_cast<uint64_t>(last) >= out.h[2])
                return;
            const Slot* from = t[56] == 1 ? &base[t[57]] : t[56] == 2 ? word<const Slot*>(ctx->upvalues[t[57]] + kUpvalueLocation) : nullptr;
            if (from == nullptr) return;
            const uint64_t head = word<uint64_t>(reinterpret_cast<const uint8_t*>(from)), what = t[58], width = t[55];
            const uint64_t size = (what >> 24) & 0xFF;
            if (size == 0 || size > 8 || size > width) return;
            uint64_t bits;
            if ((head & 0xFF) == kKindSmall && (head >> 32) == (what >> 32)) {
                bits = static_cast<uint64_t>(from->i);
            } else if ((head & 0xFFFFFFFF) == kKindRef && from->p[kObjType] == kTypePlaces && t[59] != 0 &&
                       word<uint64_t>(from->p + kPlaceClass) == t[59] && word<const void*>(from->p + kPlaceType) == nullptr) {
                // A value in a place of a frame's, of the class the loop's ownsm takes (word 59).
                bits = 0;
                for (uint64_t k = 0; k < size; k++) bits |= static_cast<uint64_t>(from->p[kPlaceData + k]) << (8 * k);
            } else {
                // An item of another list of the class of the items set, or a value in a box of it
                // (2026-11-16: `fill(grid, colors[100])`).
                const uint8_t* const outPack = word<const uint8_t*>(reinterpret_cast<const uint8_t*>(out.h[3]) + kListPack);
                if (out.h[3] == 0 || outPack == nullptr || !valueBits(*from, word<int64_t>(outPack + kPackItemClass), what >> 32, size, base, bits)) return;
            }
            uint8_t* o = reinterpret_cast<uint8_t*>(out.h[0]) + static_cast<uint64_t>(first) * width;
            if (width == 4 && size == 4) {
                const uint32_t v = static_cast<uint32_t>(bits);
                for (int64_t j = 0; j < left; j++) std::memcpy(o + j * 4, &v, 4);
            } else {
                for (int64_t j = 0; j < left; j++)
                    for (uint64_t k = 0; k < size; k++) o[static_cast<uint64_t>(j) * width + k] = static_cast<uint8_t>(bits >> (8 * k));
            }
            break;
        }
        case kLoopWField: {
            // A byte field of each item into bytes or ints at the same index (pixels.map { it.red }).
            if (!a.ok() || !out.ok() || (out.kind() != 1 && out.kind() != 3)) return;
            const uint64_t f = t[55], width = f >> 32, offset = (f >> 8) & 0xFFFFFF;
            if ((f & 0xFF) != 1 || width == 0 || offset >= width || static_cast<uint64_t>(end) > a.h[1] || static_cast<uint64_t>(end) > out.h[2]) return;
            const uint8_t* x = reinterpret_cast<const uint8_t*>(a.h[0]) + offset;
            if (out.kind() == 3) {
                uint8_t* o = out.bytes();
                if (width == 4) for (int64_t j = next; j < end; j++) o[j] = x[j * 4];
                else for (int64_t j = next; j < end; j++) o[j] = x[static_cast<uint64_t>(j) * width];
            } else {
                int64_t* o = out.ints();
                for (int64_t j = next; j < end; j++) o[j] = x[static_cast<uint64_t>(j) * width];
            }
            break;
        }
        case kLoopWIterSumField:
        case kLoopWSumField: {
            // A total of a field of items of a list looked at once (2026-11-13: image[x, y].red), the
            // items at base + counter: base from words 50 to 54 (0 none, 1 an operand, 2 one times
            // another, each two words); words 55 to 58 each field's item width (high half), offset
            // (bits 8 on) and size (1 a byte, 8 an int); word 59 how many fields, more than one
            // bytes alone, added together for each item. An overflow stops it before the item.
            if (!a.ok()) return;
            int64_t at;
            if (!itemBase(base, at)) return;
            int64_t first, last;
            if (addOverflow(at, next, &first) || addOverflow(at, end - 1, &last) || first < 0 || static_cast<uint64_t>(last) >= a.h[1]) return;
            const uint64_t width = t[55] >> 32, offset = (t[55] >> 8) & 0xFFFFFF, size = t[55] & 0xFF;
            if (width == 0 || offset + size > width) return;
            const uint8_t* x = reinterpret_cast<const uint8_t*>(a.h[0]) + static_cast<uint64_t>(first) * width + offset;
            int64_t acc = static_cast<int64_t>(t[3]);
            const uint64_t fields = t[59];
            if (fields > 1) {
                // Bytes of each item added together, then to the total.
                if (fields > 4) return;
                uint64_t at[4] = {0, 0, 0, 0};
                for (uint64_t k = 0; k < fields; k++) {
                    const uint64_t f = t[55 + k];
                    if ((f >> 32) != width || (f & 0xFF) != 1 || ((f >> 8) & 0xFFFFFF) >= width) return;
                    at[k] = (f >> 8) & 0xFFFFFF;
                }
                const uint8_t* p = reinterpret_cast<const uint8_t*>(a.h[0]) + static_cast<uint64_t>(first) * width;
                const int64_t most = 255 * static_cast<int64_t>(fields);
                if (left <= INT64_MAX / most && acc <= INT64_MAX - most * left) {
                    int64_t s = 0;
                    if (width == 4 && fields == 4 && at[0] + at[1] + at[2] + at[3] == 6 && at[0] != at[1] && at[0] != at[2] && at[0] != at[3] &&
                        at[1] != at[2] && at[1] != at[3] && at[2] != at[3])
                        for (int64_t j = 0; j < left * 4; j++) s += p[j];  // every byte of every item, once
                    else
                        for (int64_t j = 0; j < left; j++)
                            for (uint64_t k = 0; k < fields; k++) s += p[static_cast<uint64_t>(j) * width + at[k]];
                    acc += s;
                } else {
                    for (int64_t j = 0; j < left; j++) {
                        int64_t item = 0;
                        for (uint64_t k = 0; k < fields; k++) item += p[static_cast<uint64_t>(j) * width + at[k]];
                        int64_t s;
                        if (addOverflow(acc, item, &s)) {
                            done = j;
                            break;
                        }
                        acc = s;
                    }
                }
                t[3] = static_cast<uint64_t>(acc);
                break;
            }
            if (size == 1) {
                if (left <= INT64_MAX / 255 && acc <= INT64_MAX - 255 * left) {
                    int64_t s = 0;
                    if (width == 4) for (int64_t j = 0; j < left; j++) s += x[j * 4];
                    else for (int64_t j = 0; j < left; j++) s += x[static_cast<uint64_t>(j) * width];
                    acc += s;
                } else {
                    for (int64_t j = 0; j < left; j++) {
                        int64_t s;
                        if (addOverflow(acc, static_cast<int64_t>(x[static_cast<uint64_t>(j) * width]), &s)) {
                            done = j;
                            break;
                        }
                        acc = s;
                    }
                }
            } else if (size == 8) {
                for (int64_t j = 0; j < left; j++) {
                    int64_t s;
                    if (addOverflow(acc, word<int64_t>(x + static_cast<uint64_t>(j) * width), &s)) {
                        done = j;
                        break;
                    }
                    acc = s;
                }
            } else {
                return;
            }
            t[3] = static_cast<uint64_t>(acc);
            break;
        }
        case kLoopWMix: {
            // Bytes of an item of K bytes set to a mix of bytes of it (2026-11-13: a greyscale):
            // out[j*K + w_m] = (sum of weight_k * a[j*K + r_k], + c) >> shift, each a byte. Word 7:
            // K, shift, how many read, how many written (a byte each), then the four written
            // offsets; word 8: c; words 9 to 12: each read's weight (high half) and offset. Every
            // offset below K, so that no item reads what another writes; weights and c small
            // enough that nothing can overflow 32 bits (the loop's steps check 64). A block of
            // items worked out whole, then stored; one holding a mix that is no byte done an item
            // at a time to it, for the loop's own steps to throw at it.
            if (!a.ok() || a.kind() != 3 || !out.ok() || out.kind() != 3) return;
            const uint64_t w7 = t[7];
            const int64_t K = static_cast<int64_t>(w7 & 0xFF), shift = static_cast<int64_t>((w7 >> 8) & 0xFF);
            const int nr = static_cast<int>((w7 >> 16) & 0xFF), nw = static_cast<int>((w7 >> 24) & 0xFF);
            if (K < 1 || shift > 31 || nr < 1 || nr > 4 || nw < 1 || nw > 4) return;
            int32_t weight[4] = {0, 0, 0, 0};
            int64_t from[4] = {0, 0, 0, 0}, to[4] = {0, 0, 0, 0};
            for (int k = 0; k < nr; k++) {
                weight[k] = static_cast<int32_t>(static_cast<int64_t>(t[9 + k]) >> 32);
                from[k] = static_cast<int64_t>(t[9 + k] & 0xFF);
                if (from[k] >= K) return;
            }
            for (int m = 0; m < nw; m++) {
                to[m] = static_cast<int64_t>((w7 >> (32 + 8 * m)) & 0xFF);
                if (to[m] >= K) return;
            }
            const int32_t c = static_cast<int32_t>(static_cast<int64_t>(t[8]));
            MixEnd mixEnd;
            mixEnd.shift = static_cast<int32_t>(shift);
            mixEnd.divisor = static_cast<int32_t>(t[61] == 0 ? 1 : t[61]);
            mixEnd.divideFirst = t[62] != 0;
            if (mixEnd.divisor < 1) return;
            int64_t rows;
            if (mulOverflow(end, K, &rows) || static_cast<uint64_t>(rows) > a.h[1] || static_cast<uint64_t>(rows) > out.h[2]) return;
            if (a.h[0] != out.h[0]) {  // two lists: none of one in the other
                const uint64_t a0 = a.h[0], o0 = out.h[0];
                if (a0 < o0 + static_cast<uint64_t>(rows) && o0 < a0 + static_cast<uint64_t>(rows)) return;
            }
            const uint8_t* x = a.bytes();
            uint8_t* o = out.bytes();
            // Three bytes read of four, written to three (a greyscale): written out for Clang.
            const bool rgb = K == 4 && nr == 3 && from[0] == 0 && from[1] == 1 && from[2] == 2 && nw == 3 && to[0] == 0 && to[1] == 1 && to[2] == 2;
            // Where every mix is a byte whatever the bytes (the least and the most it can be, each
            // a byte), each item worked out and stored in one pass, with no check.
            int32_t least = c, most = c;
            for (int k = 0; k < nr; k++) (weight[k] < 0 ? least : most) += weight[k] * 255;
            mixEnd.prepare(least, most);
            if (mixEnd(least) >= 0 && mixEnd(most) <= 255) {
                if (rgb) {
                    const int32_t w0 = weight[0], w1 = weight[1], w2 = weight[2];
                    for (int64_t q = next; q < end; q++) {
                        const uint8_t* p = x + q * 4;
                        const uint8_t g = static_cast<uint8_t>(mixEnd(w0 * p[0] + w1 * p[1] + w2 * p[2] + c));
                        uint8_t* d = o + q * 4;
                        d[0] = g;
                        d[1] = g;
                        d[2] = g;
                    }
                } else {
                    for (int64_t q = next; q < end; q++) {
                        const uint8_t* p = x + q * K;
                        int32_t s = c;
                        for (int k = 0; k < nr; k++) s += weight[k] * p[from[k]];
                        const uint8_t g = static_cast<uint8_t>(mixEnd(s));
                        for (int m = 0; m < nw; m++) o[q * K + to[m]] = g;
                    }
                }
                break;
            }
            int64_t j = next;
            while (j < end) {
                const int64_t n = end - j < 64 ? end - j : 64;
                int32_t v[64];
                int32_t bad = 0;
                if (rgb) {
                    const int32_t w0 = weight[0], w1 = weight[1], w2 = weight[2];
                    const uint8_t* p = x + j * 4;
                    for (int64_t q = 0; q < n; q++) {
                        const int32_t s = mixEnd(w0 * p[q * 4] + w1 * p[q * 4 + 1] + w2 * p[q * 4 + 2] + c);
                        v[q] = s;
                        bad |= static_cast<int32_t>(static_cast<uint32_t>(s) > 255u);
                    }
                } else {
                    for (int64_t q = 0; q < n; q++) {
                        const uint8_t* p = x + (j + q) * K;
                        int32_t s = c;
                        for (int k = 0; k < nr; k++) s += weight[k] * p[from[k]];
                        s = mixEnd(s);
                        v[q] = s;
                        bad |= static_cast<int32_t>(static_cast<uint32_t>(s) > 255u);
                    }
                }
                int64_t good = n;
                if (bad != 0)
                    for (int64_t q = 0; q < n; q++)
                        if (static_cast<uint32_t>(v[q]) > 255u) {
                            good = q;
                            break;
                        }
                if (rgb) {
                    uint8_t* d = o + j * 4;
                    for (int64_t q = 0; q < good; q++) {
                        const uint8_t g = static_cast<uint8_t>(v[q]);
                        d[q * 4] = g;
                        d[q * 4 + 1] = g;
                        d[q * 4 + 2] = g;
                    }
                } else {
                    for (int64_t q = 0; q < good; q++)
                        for (int m = 0; m < nw; m++) o[(j + q) * K + to[m]] = static_cast<uint8_t>(v[q]);
                }
                if (good < n) {
                    done = j + good - next;
                    break;
                }
                j += n;
            }
            break;
        }
        default: return;
    }
    if (addPack != nullptr && done > 0) {
        const uint64_t width = t[100] >> 32;
        uint8_t* const newEnd = addAt + static_cast<uint64_t>(done) * width;
        std::memcpy(addPack + kPackBlock + 8, &newEnd, 8);
        const uint64_t items = word<uint64_t>(addPack + kPackCount) + static_cast<uint64_t>(done);
        std::memcpy(addPack + kPackCount, &items, 8);
        if (static_cast<int64_t>(t[241]) >= 0) storeSlot(base, static_cast<int64_t>(t[241]), kKindBool, 1);
    }
    if (t[70] != 0 && done > 0) heldUpdates(base, next, done, true);
    t[1] = static_cast<uint64_t>(next + done);
    t[2] = static_cast<uint64_t>(left - done);
    if (iterator != nullptr) {
        const uint64_t at = static_cast<uint64_t>(next + done);
        std::memcpy(iterator + kIterIndex, &at, 8);
    }
}
#undef reads
#undef writes
STENCIL(tloop) {
    runLoop(base);
    NEXT;
}
// The template's words set: a constant (word ww_slot = ww_ki), a register stored, or loaded.
STENCIL(ctxk) {
    ctx->t[ww_slot] = static_cast<uint64_t>(ww_ki);
    NEXT;
}
// Word ww_slot of a loop template's = the float slot ww_slot2 holds, a slot the loop never writes
// (a float mix's weight: no register kept for it); a NaN where it holds no float, which the
// template refuses (FloatMix).
STENCIL(ctxslot) {
    const Slot& s = (*slot2At(base));
    ctx->t[ww_slot] = s.kind == kKindFloat ? static_cast<uint64_t>(s.i) : 0x7FF8000000000000ull;
    NEXT;
}
// An int operand's value (2026-11-15), the same from a slot the loop never writes: an int or a
// byte there, or else its first word (operand's kind) one operand refuses.
STENCIL(ctxsloti) {
    const Slot& s = (*slot2At(base));
    if (s.kind == kKindInt || s.kind == kKindByte) ctx->t[ww_slot] = static_cast<uint64_t>(s.i);
    else ctx->t[ww_slot - 1] = 0xFF;
    NEXT;
}
#define CTXI(a, ...)                                                            \
    STENCIL(ctxsi_##a) {                                                        \
        ctx->t[ww_slot] = static_cast<uint64_t>(i##a);                        \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(ctxli_##a) {                                                        \
        i##a = static_cast<int64_t>(ctx->t[ww_slot]);                         \
        NEXT;                                                                   \
    }
I_A(CTXI, x)
#define CTXF(a, ...)                                                            \
    STENCIL(ctxsf_##a) {                                                        \
        { const double d_ = f##a; std::memcpy(&ctx->t[ww_slot], &d_, 8); }                              \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(ctxlf_##a) {                                                        \
        { double d_; std::memcpy(&d_, &ctx->t[ww_slot], 8); f##a = d_; }                              \
        NEXT;                                                                   \
    }
F_W(CTXF, x)
// A value kept in cell ww_slot of the region's own (regions.cpp, spillOne): stored, and loaded
// again where it is wanted.
#define HOMEI(a, ...)                                                           \
    STENCIL(homesi_##a) {                                                       \
        ctx->homes[ww_slot][0] = static_cast<uint64_t>(i##a);                 \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(homeli_##a) {                                                       \
        i##a = static_cast<int64_t>(ctx->homes[ww_slot][0]);                  \
        NEXT;                                                                   \
    }
I_A(HOMEI, x)
#define HOMEF(a, ...)                                                           \
    STENCIL(homesf_##a) {                                                       \
        std::memcpy(ctx->homes[ww_slot], &f##a, 16);                             \
        NEXT;                                                                   \
    }                                                                           \
    STENCIL(homelf_##a) {                                                       \
        std::memcpy(&f##a, ctx->homes[ww_slot], 16);                             \
        NEXT;                                                                   \
    }
F_W(HOMEF, x)
// Cell ww_slot = cell ww_slot2: the SSA tier's move from one cell to another (ssa_code.cpp).
STENCIL(homecopy) {
    const uint64_t a = ctx->homes[ww_slot2][0], b = ctx->homes[ww_slot2][1];
    ctx->homes[ww_slot][0] = a, ctx->homes[ww_slot][1] = b;
    NEXT;
}

#include "wide_steps.inc"

// ---- The families, found by name ----

std::vector<CalledFamily>& families() {
    static std::vector<CalledFamily> made;
    return made;
}
std::vector<std::string>& familyNames() {
    static std::vector<std::string> made;
    return made;
}

// A step registered as its family's name and the levels its registers are named by
// (addf_RWA_RFB_RFC): each a kind (I a whole number register, F a float's, W a float written
// whole) and a level (A, B, C).
Registered::Registered(const char* name, StepCall call) {
    const std::string_view n(name);
    const size_t cut = n.find("_R");
    CalledFamily f{};
    f.call = call;
    std::string_view rest = cut == std::string_view::npos ? std::string_view() : n.substr(cut);
    while (!rest.empty()) {
        // "_R" then the kind and the level.
        if (rest.size() < 4 || rest[0] != '_' || rest[1] != 'R' || f.count == 3) {
            f.call = nullptr;  // (a name the macros did not make: never found)
            break;
        }
        f.kind[f.count] = rest[2] == 'I' ? 'i' : rest[2] == 'F' ? 'f' : 'w';
        f.level[f.count] = static_cast<uint8_t>(rest[3] - 'A');
        f.count++;
        rest = rest.substr(4);
    }
    familyNames().emplace_back(n.substr(0, cut));
    families().push_back(f);
}

std::vector<size_t> familyOrder() {
    std::vector<size_t> order(families().size());
    for (size_t i = 0; i < order.size(); i++) order[i] = i;
    std::sort(order.begin(), order.end(), [](size_t a, size_t b) { return familyNames()[a] < familyNames()[b]; });
    return order;
}
const std::vector<size_t>& sortedFamilies() {
    static const std::vector<size_t> order = familyOrder();
    return order;
}

}  // namespace

const CalledFamily* calledFamily(std::string_view family) {
    const std::vector<size_t>& order = sortedFamilies();
    size_t lo = 0, hi = order.size();
    while (lo < hi) {
        const size_t mid = (lo + hi) / 2;
        if (familyNames()[order[mid]] < family) lo = mid + 1;
        else hi = mid;
    }
    if (lo == order.size() || familyNames()[order[lo]] != family) return nullptr;
    const CalledFamily& f = families()[order[lo]];
    return f.call != nullptr ? &f : nullptr;
}

std::vector<std::string_view> calledFamilies() {
    std::vector<std::string_view> out;
    for (const size_t i : sortedFamilies()) out.emplace_back(familyNames()[i]);
    return out;
}

std::string checkCalledFamilies() {
    const std::vector<size_t>& order = sortedFamilies();
    for (size_t k = 0; k < order.size(); k++) {
        if (families()[order[k]].call == nullptr) return "a step registered under a name no family makes: " + familyNames()[order[k]];
        if (k > 0 && familyNames()[order[k]] == familyNames()[order[k - 1]]) return "two steps of the family " + familyNames()[order[k]];
    }
    return "";
}

}  // namespace ww::native

#else

namespace ww::native {
const CalledFamily* calledFamily(std::string_view) { return nullptr; }
std::vector<std::string_view> calledFamilies() { return {}; }
std::string checkCalledFamilies() { return ""; }
}  // namespace ww::native

#endif
