// Frostfang, as ww.exe has it: not at all (plans/frostfang-plan.html, part F0). ff.exe links
// src/frostfang/api.cpp and src/frostfang/linked.cpp in place of this file. Also linked into the
// build's plain proof (D161), which has no Frostfang either.

#include <cstdlib>

#include "run.h"
#include "vm.h"

namespace ww {

const bool kFrostfangLinked = false;
void registerFrostfang(VM&) { std::abort(); }  // never called: frostfangCodePresent() is false
void registerFrostfangSound(VM&) { std::abort(); }  // nor this: frostfangSoundPresent() is false
void registerFrostfangServe(VM&) { std::abort(); }  // nor this: frostfangServePresent() is false
bool extraLibrary(LibraryPack&) { return false; }

}  // namespace ww
