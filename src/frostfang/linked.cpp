// What makes ff.exe ff (plans/frostfang-plan.html, part F0): Frostfang linked in, and its library
// carried beside lib/'s own (ff_lib_source.cpp, made by cmake/embed_lib.cmake with EXTRA). Not in
// a part of its own: the core asks kFrostfangLinked as every program starts, ff built or not.
// ww.exe links src/frostfang_absent.cpp in its place.

#include <cstddef>

#include "../run.h"

namespace ww {

extern const unsigned char kExtraLibSource[];
extern const size_t kExtraLibFileEnds[];
extern const char* const kExtraLibFileNames[];
extern const size_t kExtraLibFileCount;
extern const char kExtraLibHash[];

const bool kFrostfangLinked = true;

bool extraLibrary(LibraryPack& pack) {
    pack.source = kExtraLibSource;
    pack.ends = kExtraLibFileEnds;
    pack.names = kExtraLibFileNames;
    pack.count = kExtraLibFileCount;
    pack.hash = kExtraLibHash;
    return true;
}

}  // namespace ww
