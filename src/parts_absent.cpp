// For the build's proofs (D161) that a built program without Tensor's code, WebP's, Crypto's, the
// names of characters or ForeignCallback's slots needs none of them: what the core names of each,
// which it calls only when its section is there (run.h). Linked into no executable that is shipped.

#include <cstdlib>

#include "unicode.h"
#include "vm.h"

namespace ww {

void registerTensor(VM&) { std::abort(); }
void registerWebp(VM&) { std::abort(); }
void registerCrypto(VM&) { std::abort(); }
void foreignSlots1(const void**) { std::abort(); }
void foreignSlots2(const void**) { std::abort(); }
void foreignSlots3(const void**) { std::abort(); }

namespace unicode {

std::string name(uint32_t) { std::abort(); }
int64_t codeNamed(std::string_view, bool) { std::abort(); }
std::vector<uint32_t> namedSequence(std::string_view) { std::abort(); }

}  // namespace unicode

}  // namespace ww
