// Shapes text with damaged fonts: bytes of a font's tables changed at random, to find a fault in
// the reading of them (built with SAN by build.sh), and text that takes far too long.
//
//   damaged font index Script rtl(0/1) count seed
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "text/shape.h"
using namespace ww::text;
static uint64_t state;
static uint32_t rnd(uint32_t n) { state ^= state << 13; state ^= state >> 7; state ^= state << 17; return (uint32_t)((state >> 20) % n); }
int main(int argc, char** argv) {
    if (argc < 7) return 2;
    std::ifstream in(argv[1], std::ios::binary);
    const std::vector<uint8_t> whole{std::istreambuf_iterator<char>(in), {}};
    const uint32_t script = (uint32_t(uint8_t(argv[3][0])) << 24) | (uint32_t(uint8_t(argv[3][1])) << 16) | (uint32_t(uint8_t(argv[3][2])) << 8) | uint8_t(argv[3][3]);
    const bool rtl = atoi(argv[4]) != 0;
    const long count = atol(argv[5]);
    state = 88172645463325252ull ^ (uint64_t(atol(argv[6])) << 20);
    const auto u32 = [&](size_t at) { return at + 4 <= whole.size() ? uint32_t(whole[at]) << 24 | uint32_t(whole[at + 1]) << 16 | uint32_t(whole[at + 2]) << 8 | whole[at + 3] : 0u; };
    size_t font = 0;
    if (u32(0) == 0x74746366) font = u32(12 + 4 * size_t(atoi(argv[2])));
    struct Table { size_t at, size; };
    std::vector<Table> tables;
    for (size_t i = 0; i < size_t(whole[font + 4]) * 256 + whole[font + 5]; i++) {
        const uint32_t tag = u32(font + 12 + 16 * i);
        for (const char* t : {"GSUB", "GPOS", "GDEF", "kern", "GSUB", "GPOS"})
            if (tag == (uint32_t(t[0]) << 24 | uint32_t(t[1]) << 16 | uint32_t(t[2]) << 8 | uint32_t(t[3]))) tables.push_back({u32(font + 12 + 16 * i + 8), u32(font + 12 + 16 * i + 12)});
    }
    if (tables.empty()) { printf("no tables\n"); return 0; }
    std::vector<uint32_t> letters;
    for (uint32_t c = 0x20; c < 0x1F000; c++) if (scriptOf(c) == script) letters.push_back(c);
    for (uint32_t c : {0x20u, 0x200Du, 0x200Cu, 0x301u, 0x323u, 0x31u}) letters.push_back(c);
    long read = 0; double slowest = 0;
    for (long i = 0; i < count; i++) {
        std::vector<uint8_t> bytes = whole;
        const Table t = tables[rnd(uint32_t(tables.size()))];
        // Mostly near the start, where the lists of scripts, features and lookups are, or in one place.
        const uint32_t span = rnd(3) == 0 ? uint32_t(t.size) : std::min<uint32_t>(uint32_t(t.size), 2000);
        const uint32_t base = rnd(2) ? 0 : rnd(uint32_t(t.size));
        for (uint32_t k = 1 + rnd(12); k > 0; k--) {
            const size_t at = t.at + std::min<size_t>(t.size - 1, base + rnd(span));
            switch (rnd(4)) {
                case 0: bytes[at] = uint8_t(rnd(256)); break;
                case 1: bytes[at] = 0xFF; break;
                case 2: bytes[at] = 0; break;
                default: bytes[at] = uint8_t(bytes[at] + (rnd(2) ? 1 : -1)); break;
            }
        }
        if (rnd(20) == 0) bytes.resize(t.at + rnd(uint32_t(t.size)));
        using Clock = std::chrono::steady_clock;
        const auto since = [](Clock::time_point t) { return std::chrono::duration<double>(Clock::now() - t).count(); };
        const auto start = Clock::now();
        std::string error;
        auto face = Face::fromBytes(bytes, atoi(argv[2]), "damaged", error);
        if (!face) continue;
        read++;
        Coords coords;
        const Shaping s{*face, face->layout(), coords};
        const double reading = since(start);
        const auto plan = ShapePlan::make(s, script, rtl);
        const double planning = since(start) - reading;
        for (int k = 0; k < 20; k++) {
            std::u32string text;
            for (uint32_t n = 1 + rnd(30); n > 0; n--) text.push_back(char32_t(letters[rnd(uint32_t(letters.size()))]));
            std::vector<ShapedGlyph> out;
            shape(*plan, s, text, 0, text.size(), out);
        }
        const double took = since(start);
        if (took > slowest) slowest = took;
        if (took > 1) printf("slow at %ld: read in %.2f s, planned in %.2f, 20 texts in %.2f\n", i, reading, planning, took - reading - planning);
    }
    printf("%s %s: %ld damaged, %ld read, slowest %.3f s\n", strrchr(argv[1], '/') + 1, argv[3], count, read, slowest);
}
