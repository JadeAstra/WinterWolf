// The addresses a ForeignCallback hands to foreign code (projects-needs plan, part 5; question 11):
// a fixed table of trampolines compiled into ww.exe, each a C++ function that passes its slot's
// number and eight words on to the dispatcher in foreign.cpp. No code is made at run time, and
// the same source serves x86-64 and ARM64: a C function is called with its integers and pointers
// in the same registers and stack places whatever it declares, so a trampoline taking eight
// reads those the caller passed and words of no meaning after them, which the dispatcher leaves.
//
// Compiled three times, WW_SLOTS_PART 1, 2 and 3: slots 0-255, 256-511 and 512-1023, each in a
// section of its own (.wwf, .wwg, .wwh: CMakeLists), so that `ww build` leaves out those a program
// does not use. The core reaches each only through its fill function, and only when its section
// is there (foreign.cpp).

#include <cstdint>
#include <utility>

#ifndef WW_SLOTS_PART
#error "WW_SLOTS_PART is 1, 2 or 3"
#endif

namespace ww {

uint64_t foreignCallbackCalled(int slot, uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g,
                               uint64_t h);  // foreign.cpp

namespace {

constexpr int kFirst = WW_SLOTS_PART == 1 ? 0 : WW_SLOTS_PART == 2 ? 256 : 512;
constexpr int kCount = WW_SLOTS_PART == 3 ? 512 : 256;

// The slot's number is in each one's name, so that no two parts make a function of the same name.
template <int Slot>
uint64_t trampoline(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g, uint64_t h) {
    return foreignCallbackCalled(Slot, a, b, c, d, e, f, g, h);
}

// 256 at a time: Clang folds no more at once.
template <int From, int... N>
void fill(const void** into, std::integer_sequence<int, N...>) {
    ((into[From + N] = reinterpret_cast<const void*>(&trampoline<From + N>)), ...);
}

}  // namespace

// Writes this part's trampolines' addresses into the core's table, at their slots. (A name of ww's,
// so that ww's build puts it in the part's section with them: cmake/leave_out.cpp.)
#define WW_SLOTS_FILL_NAME(part) foreignSlots##part
#define WW_SLOTS_FILL(part) WW_SLOTS_FILL_NAME(part)
void WW_SLOTS_FILL(WW_SLOTS_PART)(const void** table) {
    fill<kFirst>(table, std::make_integer_sequence<int, 256>{});
    if constexpr (kCount > 256) fill<kFirst + 256>(table, std::make_integer_sequence<int, 256>{});
}

}  // namespace ww
