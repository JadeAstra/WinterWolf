// What the encoders share (emitter plan parts 2 and 5): the named references a step's code takes
// of what is known only as the program runs, and where a jump goes. Each encoder (x64.h, arm64.h)
// writes its own instructions with these; the region's assembler (native.cpp) lays them out.
#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

namespace ww::native {

// What a named reference names: kinds of thing known only as the program runs. `value` is what
// it is in this run (an address, made as the program runs); `what` the name it is shown by.
enum class RefKind : uint8_t {
    Counter,      // a word a step counts in (WW_PROFILE_NATIVE's, a region's counts)
    RegionRounds, // a region made first's times round (registers-plan.html part B)
    Function,     // a C++ function of ww's a step calls (steps.cpp)
    Cache         // a field's cache word, which the VM fills (a GET_PROP's place)
};
struct Ref {
    RefKind kind;
    uint64_t value;
};
inline std::string refName(const Ref& r) {
    char text[64];
    const char* kind = r.kind == RefKind::Counter ? "counter" : r.kind == RefKind::RegionRounds ? "region rounds" : r.kind == RefKind::Function ? "function" : "cache";
    std::snprintf(text, sizeof text, "%s %llx", kind, static_cast<unsigned long long>(r.value));
    return text;
}

// Where a jump goes: a label of the encoder's own, the step after this one, a label the region
// places (a step's instruction, a way out), or this step's way out.
struct Target {
    enum Kind : uint8_t { Local, Next, Region, Exit } kind;
    int label;
};
constexpr Target local(int label) { return Target{Target::Local, label}; }
constexpr Target next() { return Target{Target::Next, -1}; }
constexpr Target region(int label) { return Target{Target::Region, label}; }
constexpr Target exit() { return Target{Target::Exit, -1}; }

}  // namespace ww::native
