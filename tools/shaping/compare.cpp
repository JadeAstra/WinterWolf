// Shapes random text with WinterWolf's text engine and with HarfBuzz, and says where they differ.
// HarfBuzz is what the rest of the world shapes text with, and so what WinterWolf's results are
// held against; it is not part of WinterWolf, and is looked for where this runs (Linux, WSL).
//
//   compare font index Script rtl(0/1) count seed [maxlen] [show]    random text of a script
//   compare font index Script rtl =hex,hex,...                       one text
//   DUMP=1 compare font index Script rtl count seed [maxlen]         HarfBuzz's answers, for
//                                                                    tests/data/shaping*.txt
// Built by build.sh; the font for the scripts no installed font has is made by make_font.py.
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include "text/shape.h"
using namespace ww::text;
struct Info { uint32_t cp, mask, cluster, v1, v2; };
struct Pos { int32_t xa, ya, xo, yo; uint32_t v; };
template <class T> T sym(void* h, const char* n) { T p = (T)dlsym(h, n); if (!p) { printf("no %s\n", n); exit(2);} return p; }
static uint64_t rs;
static uint32_t rnd(uint32_t n) { rs ^= rs << 13; rs ^= rs >> 7; rs ^= rs << 17; return (uint32_t)((rs >> 20) % n); }
int main(int argc, char** argv) {
    void* h = dlopen("libharfbuzz.so.0", RTLD_NOW);
    auto blobFile = sym<void* (*)(const char*)>(h, "hb_blob_create_from_file");
    auto faceCreate = sym<void* (*)(void*, unsigned)>(h, "hb_face_create");
    auto fontCreate = sym<void* (*)(void*)>(h, "hb_font_create");
    auto setVar = sym<void (*)(void*, const void*, unsigned)>(h, "hb_font_set_variations");
    auto bufCreate = sym<void* (*)()>(h, "hb_buffer_create");
    auto bufReset = sym<void (*)(void*)>(h, "hb_buffer_reset");
    auto bufAdd = sym<void (*)(void*, const uint32_t*, int, unsigned, int)>(h, "hb_buffer_add_utf32");
    auto bufDir = sym<void (*)(void*, int)>(h, "hb_buffer_set_direction");
    auto bufScript = sym<void (*)(void*, uint32_t)>(h, "hb_buffer_set_script");
    auto bufLang = sym<void (*)(void*, void*)>(h, "hb_buffer_set_language");
    auto langOf = sym<void* (*)(const char*, int)>(h, "hb_language_from_string");
    auto bufFlags = sym<void (*)(void*, int)>(h, "hb_buffer_set_flags");
    auto doShape = sym<void (*)(void*, void*, const void*, unsigned)>(h, "hb_shape");
    auto infos = sym<Info* (*)(void*, unsigned*)>(h, "hb_buffer_get_glyph_infos");
    auto poss = sym<Pos* (*)(void*, unsigned*)>(h, "hb_buffer_get_glyph_positions");
    const char* path = argv[1]; int index = atoi(argv[2]);
    uint32_t script = (uint32_t(uint8_t(argv[3][0])) << 24) | (uint32_t(uint8_t(argv[3][1])) << 16) | (uint32_t(uint8_t(argv[3][2])) << 8) | uint8_t(argv[3][3]);
    bool rtl = atoi(argv[4]);
    void* font = fontCreate(faceCreate(blobFile(path), index));
    (void)setVar;
    std::string error;
    auto face = Face::load(path, index, error);
    if (!face) { printf("load: %s\n", error.c_str()); return 2; }
    Coords coords;
    Shaping s{*face, face->layout(), coords};
    auto plan = ShapePlan::make(s, script, rtl);
    void* buf = bufCreate();
    void* lang = langOf("und", -1);
    long bad = 0, badGlyph = 0, badCluster = 0, badPlace = 0; int shown = 0, show = argc > 8 ? atoi(argv[8]) : 3;
    const bool dump = getenv("DUMP") != nullptr;
    // Whether a line of this text alone is shaped as one piece of this script and direction.
    const auto onePiece = [&](const std::vector<uint32_t>& t) {
        bool own = false;
        for (uint32_t c : t) {
            const Bidi b = kindOf(c).bidi;
            if (!face->has(c) || (scriptOf(c) != 0 && scriptOf(c) != script)) return false;
            own = own || scriptOf(c) != 0;
            if (rtl ? (b == Bidi::L || b == Bidi::EN || b == Bidi::AN) : (b == Bidi::R || b == Bidi::AL)) return false;
        }
        return own;
    };
    auto run = [&](const std::vector<uint32_t>& t, bool print) {
        bufReset(buf); bufFlags(buf, 8); bufAdd(buf, t.data(), (int)t.size(), 0, (int)t.size());
        bufDir(buf, rtl ? 5 : 4); bufScript(buf, script); bufLang(buf, lang);
        doShape(font, buf, nullptr, 0);
        unsigned n = 0; Info* in = infos(buf, &n); Pos* po = poss(buf, &n);
        std::vector<Info> in8(in, in + n); std::vector<Pos> po8(po, po + n);
        // The places as they are when what is unseen is left out only after (hb leaves its width in otherwise).
        bufReset(buf); bufFlags(buf, 0); bufAdd(buf, t.data(), (int)t.size(), 0, (int)t.size());
        bufDir(buf, rtl ? 5 : 4); bufScript(buf, script); bufLang(buf, lang); doShape(font, buf, nullptr, 0);
        unsigned n0 = 0; Info* i0 = infos(buf, &n0); Pos* p0 = poss(buf, &n0); std::vector<Pos> kept;
        uint32_t space = face->glyphIndex(0x20);
        if (n0 != n) { for (unsigned i = 0; i < n0; i++) if (!(i0[i].cp == space && p0[i].xa == 0)) kept.push_back(p0[i]); if (kept.size() == n) po8 = kept; } else po8.assign(p0, p0 + n);
        in = in8.data(); po = po8.data();
        if (dump) {
            int pen = 0;
            for (uint32_t u : t) printf("%X ", u);
            printf(";");
            for (unsigned i = 0; i < n; i++) {
                printf(" %u,%d,%d,%d,%u", in[i].cp, pen + po[i].xo, po[i].yo, po[i].xa, in[i].cluster);
                pen += po[i].xa;
            }
            printf("\n");
            return 0;
        }
        std::u32string text(t.begin(), t.end());
        std::vector<ShapedGlyph> out;
        shape(*plan, s, text, 0, text.size(), out);
        bool g = out.size() != n, c = false, p = false;
        for (unsigned i = 0; !g && i < n; i++) {
            g = g || in[i].cp != (uint32_t)out[i].glyph;
            c = c || in[i].cluster != out[i].cluster;
            p = p || po[i].xa != out[i].advance || po[i].xo != out[i].x || po[i].yo != out[i].y;
        }
        if (print && (g || c || p)) {
            printf("  %s%s%s ", g ? "GLYPHS " : "", c ? "CLUSTERS " : "", p ? "PLACES " : "");
            for (uint32_t u : t) printf("%04X ", u);
            printf("\n    hb  "); for (unsigned i = 0; i < n; i++) printf("%u=%u%+d(%d,%d) ", in[i].cp, in[i].cluster, po[i].xa, po[i].xo, po[i].yo);
            printf("\n    own "); for (auto& o : out) printf("%d=%u%+d(%d,%d) ", o.glyph, o.cluster, o.advance, o.x, o.y);
            printf("\n");
        }
        return (g ? 1 : 0) | (c ? 2 : 0) | (p ? 4 : 0);
    };
    if (argc > 5 && argv[5][0] == '=') {
        std::vector<uint32_t> t; char* q = argv[5] + 1;
        while (*q) { t.push_back((uint32_t)strtoul(q, &q, 16)); if (*q) q++; }
        printf(run(t, true) ? "" : "same\n"); return 0;
    }
    long count = atol(argv[5]); rs = 88172645463325252ull ^ (uint64_t(atol(argv[6])) << 20); int maxLen = argc > 7 ? atoi(argv[7]) : 8;
    std::vector<uint32_t> cons, vir, marks, other;
    for (uint32_t c = 0x20; c < 0x1F000; c++) {
        if (scriptOf(c) != script && !(script == tag("Hira") && scriptOf(c) == tag("Kana"))) continue;
        if ((!face->has(c) && rnd(4)) || c == 0x180F) continue;
        auto k = kindOf(c).syllabic; auto cat = ww::unicode::category(c);
        if (k == Syllabic::Virama || k == Syllabic::InvisibleStacker || k == Syllabic::PureKiller) vir.push_back(c);
        else if (ww::unicode::major(cat) == 'M') marks.push_back(c);
        else if (ww::unicode::major(cat) == 'L') cons.push_back(c);
        else other.push_back(c);
    }
    for (uint32_t c : {0x20u, 0x25CCu, 0x28u, 0x29u, 0x2Eu, 0x31u, 0x32u, 0x2044u, 0xA0u, 0x2009u, 0x34Fu, 0x301u, 0x308u, 0x323u, 0x640u, 0x2011u}) other.push_back(c);
    if (cons.empty()) cons.push_back(0x25CC);
    std::map<std::string, int> kinds;
    long passed = 0;
    for (long i = 0; i < count; i++) {
        std::vector<uint32_t> t; int len = 1 + rnd(maxLen);
        while ((int)t.size() < len) {
            uint32_t r = rnd(100);
            if (r < 48) t.push_back(cons[rnd(cons.size())]);
            else if (r < 64 && !vir.empty()) t.push_back(vir[rnd(vir.size())]);
            else if (r < 88 && !marks.empty()) t.push_back(marks[rnd(marks.size())]);
            else if (r < 91) t.push_back(0x200D);
            else if (r < 94) t.push_back(0x200C);
            else t.push_back(other[rnd(other.size())]);
        }
        if (!dump && !strstr(path, "shaping") ? false : [&] { for (size_t k = 0; k + 1 < t.size(); k++) if (t[k + 1] == 0x25CC && std::find(vir.begin(), vir.end(), t[k]) != vir.end()) return true; return false; }()) continue;
        if (dump && !onePiece(t)) {
            if (++passed > 100000) { fprintf(stderr, "no text of %s in the font\n", argv[3]); return 1; }
            i--;
            continue;
        }
        int d = run(t, false);
        if (!d) continue;
        bad++; if (d & 1) badGlyph++; if (d & 2) badCluster++; if (d & 4) badPlace++;
        if (shown < show) {
            // The shortest that still differs.
            for (bool again = true; again;) { again = false;
                for (size_t k = 0; k < t.size() && t.size() > 1; k++) { auto u = t; u.erase(u.begin() + k); if (run(u, false)) { t = u; again = true; break; } } }
            std::string key; for (auto c : t) { char b[16]; snprintf(b, 16, "%X,", c); key += b; }
            if (kinds[key]++ == 0) { run(t, true); shown++; }
        }
    }
    if (dump) return 0;
    const char* base = strrchr(path, '/');
    printf("%-14s %d %s: %ld of %ld differ (glyphs %ld, clusters %ld, places %ld)\n", base ? base + 1 : path, index, argv[3], bad, count, badGlyph, badCluster, badPlace);
}
