// The build's own tool: puts all that some object files define in sections a built program can be
// made without (D161). Copies the files of one or more parts of ww into a folder, everything named
// .text, .rdata or .xdata in them (the code, templates and inline functions included, the
// constants and the unwind data) given the part's name. On Linux (ELF, 2026-12-02) .text and
// .rodata and the sections named after them (but .text.startup, what runs as the program starts),
// cmake/left_out.ld putting each part's at the end of the code's segment; the unwind data stays.
//
// What the headers made in a part and in the core both is the core's in ww.exe, its files coming
// first in the link. Of what else a header made, two things could be needed where the part is
// not: what another of the parts makes too, and what the C++ library's own objects do, which are
// linked last. So of the parts' own COMDATs (what a header makes in each file that needs it), only
// those that name something of ww's and are one part's alone are given its name. The compiler
// side, with which every part is there, comes after them in the link, and is a run of its own:
// --kept gives it the link map of all the rest linked alone, and only what is in that keeps its
// name. No part may need what only another makes (said here), nor the rest anything of the
// compiler side (that link's own check); ww --check-sections checks it all again in ww.exe.
//
//   leave_out [--kept <map>] <folder> <name> <object file>... [-- <name> <object file>...]...
//
// The copies are named as the objects are, without their folders, after their part and number in
// it (.wwc-0-lexer.cpp.obj).

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

namespace {

uint32_t u16(const std::string& d, size_t at) {
    return static_cast<unsigned char>(d[at]) | static_cast<uint32_t>(static_cast<unsigned char>(d[at + 1])) << 8;
}
uint32_t u32(const std::string& d, size_t at) { return u16(d, at) | u16(d, at + 2) << 16; }

constexpr uint32_t kComdat = 0x1000;       // a section made in each file that needs it, kept once
constexpr unsigned kExternal = 2;          // a symbol other files know
constexpr unsigned kWithAnother = 5;       // kept where another section is (its unwind data)

struct Section {
    size_t header = 0;        // where its 40 (ELF: 64) bytes are
    bool movable = false;     // .text, .rdata or .xdata
    bool comdat = false;
    size_t with = 0;          // the section it is kept with, from 1; 0 for none
    std::string name;         // what a COMDAT is known by
};

struct Object {
    std::filesystem::path from;
    size_t part = 0, number = 0;
    std::string data;
    bool elf = false;
    std::vector<Section> sections;
    std::vector<std::string> makes, needs;  // the names other files know
};

// The symbols of a link map, those of the C++ library's objects among them.
bool readMap(const char* path, std::set<std::string>& symbols) {
    std::ifstream in(path);
    if (!in) return false;
    std::string line, place, symbol;
    bool there = false;
    while (std::getline(in, line)) {
        if (line.find("Publics by Value") != std::string::npos) there = true;
        if (line.find("Static symbols") != std::string::npos) break;
        std::istringstream words(line);
        if (there && words >> place >> symbol && place.size() == 13 && place[4] == ':') symbols.insert(symbol);
    }
    return there;
}

uint64_t u64(const std::string& d, size_t at) { return u32(d, at) | static_cast<uint64_t>(u32(d, at + 4)) << 32; }
void put32(std::string& d, size_t at, uint32_t v) {
    for (int i = 0; i < 4; i++) d[at + i] = static_cast<char>((v >> (8 * i)) & 0xFF);
}
void put64(std::string& d, size_t at, uint64_t v) {
    for (int i = 0; i < 8; i++) d[at + i] = static_cast<char>((v >> (8 * i)) & 0xFF);
}

// An ELF object (64 bits, little-endian): its sections by their names, its COMDAT groups (each
// member known by the group's signature), the symbols it makes and needs.
bool readElf(Object& o) {
    const std::string& d = o.data;
    if (d.size() < 64 || d[4] != 2 || d[5] != 1 || u16(d, 16) != 1) return false;  // ELFCLASS64, little-endian, ET_REL
    const uint64_t shoff = u64(d, 0x28);
    const size_t count = u16(d, 0x3C), names = u16(d, 0x3E);
    if (u16(d, 0x3A) != 64 || shoff + count * 64 > d.size() || names >= count) return false;
    auto header = [&](size_t i) { return static_cast<size_t>(shoff + i * 64); };
    const size_t nameTable = static_cast<size_t>(u64(d, header(names) + 24));
    o.elf = true;
    o.sections.resize(count);
    std::vector<std::string> sectionNames(count);
    for (size_t i = 0; i < count; i++) {
        Section& section = o.sections[i];
        section.header = header(i);
        sectionNames[i] = d.c_str() + nameTable + u32(d, section.header);
        const std::string& n = sectionNames[i];
        const bool text = n == ".text" || (n.rfind(".text.", 0) == 0 && n != ".text.startup" && n.rfind(".text.startup.", 0) != 0);
        const bool rodata = n == ".rodata" || n.rfind(".rodata.", 0) == 0;
        section.movable = text || rodata;
    }
    for (size_t i = 0; i < count; i++) {
        const size_t h = header(i);
        const uint32_t type = u32(d, h + 4);
        if (type == 17) {  // SHT_GROUP: a flag word, then its members' numbers
            const size_t at = static_cast<size_t>(u64(d, h + 24)), size = static_cast<size_t>(u64(d, h + 32));
            if ((u32(d, at) & 1) == 0) continue;  // GRP_COMDAT
            const size_t table = u32(d, h + 40), symbol = u32(d, h + 44);
            const size_t symbols = static_cast<size_t>(u64(d, header(table) + 24));
            const size_t strings = static_cast<size_t>(u64(d, header(u32(d, header(table) + 40)) + 24));
            const std::string signature = d.c_str() + strings + u32(d, symbols + symbol * 24);
            for (size_t m = at + 4; m + 4 <= at + size; m += 4) {
                const size_t member = u32(d, m);
                if (member < count) {
                    o.sections[member].comdat = true;
                    o.sections[member].name = signature;
                }
            }
        } else if (type == 2) {  // SHT_SYMTAB
            const size_t at = static_cast<size_t>(u64(d, h + 24)), n = static_cast<size_t>(u64(d, h + 32)) / 24;
            const size_t strings = static_cast<size_t>(u64(d, header(u32(d, h + 40)) + 24));
            for (size_t k = 1; k < n; k++) {
                const size_t sym = at + k * 24;
                const unsigned bind = static_cast<unsigned char>(d[sym + 4]) >> 4;
                if (bind != 1 && bind != 2) continue;  // global or weak
                const uint32_t of = u16(d, sym + 6);
                const std::string name = d.c_str() + strings + u32(d, sym);
                if (of == 0) o.needs.push_back(name);
                else if (of < 0xFF00) o.makes.push_back(name);
            }
        }
    }
    return true;
}

// The sections that go given `name` in an ELF object's copy: the name added to its table of
// section names, which is written again at the file's end.
void renameElf(Object& o, const std::string& name, const std::vector<bool>& going) {
    std::string& d = o.data;
    const uint64_t shoff = u64(d, 0x28);
    const size_t names = u16(d, 0x3E);
    const size_t h = static_cast<size_t>(shoff + names * 64);
    const size_t at = static_cast<size_t>(u64(d, h + 24)), size = static_cast<size_t>(u64(d, h + 32));
    std::string table = d.substr(at, size);
    const uint32_t given = static_cast<uint32_t>(table.size());
    table += name;
    table.push_back('\0');
    const size_t placed = d.size();
    d += table;
    put64(d, h + 24, placed);
    put64(d, h + 32, table.size());
    for (size_t i = 0; i < o.sections.size(); i++)
        if (going[i]) put32(d, o.sections[i].header, given);
}

// A big object (/bigobj) has a header of its own (ANON_OBJECT_HEADER_BIGOBJ), and symbols of 20
// bytes in place of 18, their section's number of 4 in place of 2.
bool read(Object& o) {
    std::ifstream in(o.from, std::ios::binary);
    o.data.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string& d = o.data;
    if (!in) return false;
    if (d.size() >= 4 && d.compare(0, 4, "\x7F" "ELF") == 0) return readElf(o);
    if (d.size() < 56) return false;
    const bool big = u16(d, 0) == 0 && u16(d, 2) == 0xFFFF;
    if (big && u16(d, 4) < 2) return false;  // an import, or what link-time code generation makes
    const size_t count = big ? u32(d, 44) : u16(d, 2), start = big ? 56 : 20 + u16(d, 16);
    const size_t symbols = big ? u32(d, 48) : u32(d, 8), symbolCount = big ? u32(d, 52) : u32(d, 12), size = big ? 20 : 18;
    const size_t strings = symbols + symbolCount * size;
    if (start + count * 40 > d.size() || strings + 4 > d.size()) return false;
    o.sections.resize(count);
    for (size_t s = 0; s < count; s++) {
        Section& section = o.sections[s];
        section.header = start + s * 40;
        for (const char* of : {".text", ".rdata", ".xdata"}) {
            char padded[9] = {};
            std::strncpy(padded, of, 8);
            if (std::memcmp(d.data() + section.header, padded, 8) == 0) section.movable = true;
        }
        section.comdat = (u32(d, section.header + 36) & kComdat) != 0;
    }
    auto named = [&](size_t symbol) -> std::string {
        if (u32(d, symbol) == 0) return d.c_str() + strings + u32(d, symbol + 4);
        return std::string(d.data() + symbol, strnlen(d.data() + symbol, 8));
    };
    std::vector<char> described(count, 0);
    for (size_t i = 0; i < symbolCount; i++) {
        const size_t at = symbols + i * size, after = at + 12 + (big ? 4 : 2);
        const size_t extra = static_cast<unsigned char>(d[after + 3]);
        const uint32_t of = big ? u32(d, at + 12) : u16(d, at + 12);
        if (of >= 1 && of <= count) {
            Section& section = o.sections[of - 1];
            if (section.comdat && !described[of - 1]) {
                // A COMDAT's first symbol is its section's own, what is said of it after it; its
                // second is what it is known by.
                described[of - 1] = 1;
                if (extra > 0 && static_cast<unsigned char>(d[at + size + 14]) == kWithAnother)
                    section.with = u16(d, at + size + 12) | (big ? u16(d, at + size + 16) << 16 : 0);
            } else if (section.comdat && section.name.empty() && section.with == 0) {
                section.name = named(at);
            }
        }
        if (static_cast<unsigned char>(d[after + 2]) == kExternal && of <= count) {
            if (of != 0) o.makes.push_back(named(at));
            else if (u32(d, at + 8) == 0) o.needs.push_back(named(at));  // (else a common block)
        }
        i += extra;
    }
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 4) {
        std::fprintf(stderr, "leave_out <folder> <name> <object file>... [-- <name> <object file>...]...\n");
        return 2;
    }
    std::set<std::string> kept;
    const bool afterTheRest = std::strcmp(argv[1], "--kept") == 0;
    if (afterTheRest) {
        if (!readMap(argv[2], kept)) {
            std::fprintf(stderr, "leave_out: '%s' is not a link map\n", argv[2]);
            return 1;
        }
        argv += 2, argc -= 2;
    }
    const std::filesystem::path folder = argv[1];
    std::error_code ignored;
    std::filesystem::create_directories(folder, ignored);
    std::vector<std::string> parts;
    std::vector<Object> objects;
    size_t number = 0;
    for (int i = 2; i < argc; i++) {
        if (std::strcmp(argv[i], "--") == 0) continue;
        if (i == 2 || std::strcmp(argv[i - 1], "--") == 0) {
            if (std::strlen(argv[i]) > 8) {
                std::fprintf(stderr, "leave_out: '%s' is more than 8 characters\n", argv[i]);
                return 2;
            }
            parts.push_back(argv[i]);
            number = 0;
            continue;
        }
        Object o;
        o.from = argv[i];
        o.part = parts.size() - 1;
        o.number = number++;
        if (!read(o)) {
            std::fprintf(stderr, "leave_out: '%s' is not an object file\n", argv[i]);
            return 1;
        }
        objects.push_back(std::move(o));
    }

    // Which part makes what is known by a name, and what more than one makes.
    std::map<std::string, size_t> madeIn;
    constexpr size_t kMany = static_cast<size_t>(-1);
    for (const Object& o : objects)
        for (const Section& s : o.sections)
            if (s.comdat && !s.name.empty()) {
                auto [found, added] = madeIn.emplace(s.name, o.part);
                if (!added && found->second != o.part) found->second = kMany;
            }

    std::map<std::string, size_t> definedIn;
    for (const Object& o : objects)
        for (const std::string& symbol : o.makes) definedIn.emplace(symbol, o.part);
    for (const Object& o : objects) {
        std::set<std::string> own;
        for (const Object& other : objects)
            if (other.part == o.part) own.insert(other.makes.begin(), other.makes.end());
        for (const std::string& symbol : o.needs) {
            auto found = definedIn.find(symbol);
            if (own.count(symbol) || found == definedIn.end() || found->second == o.part) continue;
            // Frostfang's C++ draws through Jade's (src/frostfang/draw.cpp): a program keeps Jade's
            // window and text engine whenever it keeps Frostfang (command.cpp, as it builds one).
            if (parts[o.part] == ".wwq" && parts[found->second] == ".wwt") continue;
            // Frostfang's serving to browsers (src/frostfang/serve) is kept by no built program: it runs
            // in ff.exe alone, which has every part, and reaches into Jade's, Frostfang's and its sound.
            if (parts[o.part] == ".wwr") continue;
            std::fprintf(stderr, "leave_out: %s (%s) needs %s of %s, which a built program may be without\n", o.from.filename().string().c_str(),
                         parts[o.part].c_str(), symbol.c_str(), parts[found->second].c_str());
            return 1;
        }
    }

    // Whether what a header made goes to its part with it (above). On Linux the C++ library is a
    // shared one, none of its objects in the link: what one part alone makes goes.
    auto goes = [&](const Section& s, bool elf) {
        if (s.name.empty() || madeIn[s.name] == kMany) return false;
        if (elf) return true;
        return afterTheRest ? kept.count(s.name) == 0 : s.name.find("@ww@@") != std::string::npos;
    };
    for (Object& o : objects) {
        std::string name = parts[o.part];
        std::vector<bool> going(o.sections.size(), false);
        for (size_t i = 0; i < o.sections.size(); i++) {
            const Section& s = o.sections[i];
            const Section& decides = s.with >= 1 && s.with <= o.sections.size() ? o.sections[s.with - 1] : s;
            if (!s.movable) continue;
            if (decides.comdat && !goes(decides, o.elf)) continue;
            going[i] = true;
        }
        if (o.elf) {
            renameElf(o, name, going);
        } else {
            name.resize(8, '\0');
            for (size_t i = 0; i < o.sections.size(); i++)
                if (going[i]) std::memcpy(o.data.data() + o.sections[i].header, name.data(), 8);
        }
        const std::filesystem::path to = folder / (parts[o.part] + "-" + std::to_string(o.number) + "-" + o.from.filename().string());
        std::ofstream out(to, std::ios::binary | std::ios::trunc);
        out.write(o.data.data(), static_cast<std::streamsize>(o.data.size()));
        out.flush();
        if (!out) {
            std::fprintf(stderr, "leave_out: cannot write '%s'\n", to.string().c_str());
            return 1;
        }
    }
    return 0;
}
