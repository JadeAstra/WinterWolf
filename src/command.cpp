// The `ww` command: runs, compiles and disassembles WinterWolf programs, and hosts the shell.
// What a built program runs is in run.cpp; this, with the compiler, is in a part of the
// executable that `ww build` leaves out of what it writes (M6.5 part 5).

#include <algorithm>
#include <cstdio>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <condition_variable>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <thread>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

#include "cache.h"
#include "checker.h"
#include "compiler.h"
#include "run.h"
#include "vm.h"
#include "profile.h"
#include "debug.h"
#include "native/native.h"
#include "native/arm64.h"
#include "native/x64.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <fcntl.h>
#include <io.h>
#include <windows.h>
#else
#include <unistd.h>
#endif
#if defined(__linux__)
#include <elf.h>
#include <link.h>
#endif

#include "section_compiler.h"  // last: this file's own code goes in its section (D161)

#ifdef _WIN32
// The C runtime's tables of what runs as the program starts: the
// initializers of C++ globals and of C globals. Those of thread_local variables, run as each
// thread starts, are not public: they lie between two marks of this file's own.
extern "C" {
using StartFunction = void(__cdecl*)();
extern StartFunction __xc_a[], __xc_z[];
extern StartFunction __xi_a[], __xi_z[];
}
#pragma section(".CRT$XDB", long, read)
#pragma section(".CRT$XDY", long, read)
extern "C" __declspec(allocate(".CRT$XDB")) StartFunction const wwThreadStartFirst[] = {nullptr};
extern "C" __declspec(allocate(".CRT$XDY")) StartFunction const wwThreadStartLast[] = {nullptr};
#elif defined(__linux__)
// What runs as the program starts (GNU ld's marks of them). A thread_local is made on first use on
// Linux: no table runs as a thread starts.
extern "C" {
using StartFunction = void (*)();
extern StartFunction const __preinit_array_start[] __attribute__((weak, visibility("hidden")));
extern StartFunction const __preinit_array_end[] __attribute__((weak, visibility("hidden")));
extern StartFunction const __init_array_start[] __attribute__((weak, visibility("hidden")));
extern StartFunction const __init_array_end[] __attribute__((weak, visibility("hidden")));
}
#endif

using namespace ww;

namespace ww {
int docCommand(const std::vector<std::string>& args);  // src/doc.cpp
// The libraries ww.exe carries (lib/, packed by cmake/embed_lib.cmake, 2026-11-18).
extern const unsigned char kLibSource[];
extern const size_t kLibFileEnds[];
extern const char* const kLibFileNames[];
extern const size_t kLibFileCount;
extern const char kLibHash[];
// The standard library's sources ww.exe carries (cmake/embed.cmake), for `ww lib --std`.
extern const unsigned char kStdSource[];
extern const size_t kStdFileEnds[];
extern const size_t kStdFileCount;
extern const char* const kStdFileNames[];
}

namespace {

// Reads a whole file as bytes; false if it cannot be opened.
bool readBytes(const std::filesystem::path& path, std::string& out) { return readWholeFile(path, out); }

// A path as text, as the program sees paths (host.cpp's fromPath): UTF-8, a lone surrogate or a
// byte that is not UTF-8 kept.
std::string pathText(const std::filesystem::path& path) {
#ifdef _WIN32
    const std::wstring& wide = path.native();
    return utf8Keeping(reinterpret_cast<const char16_t*>(wide.data()), wide.size());
#else
    return utf8KeepingBytes(path.native());
#endif
}

// What of the start-up code of this executable is in one of the named sections, or nothing.
// A built program has them left out of its file, so nothing in them may run before main, nor
// as a thread starts (D161): each file of theirs makes its globals on first use.
std::string startupCodeIn(const std::vector<std::string>& names) {
#ifdef _WIN32
    const auto* base = reinterpret_cast<const unsigned char*>(GetModuleHandleW(nullptr));
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
    const IMAGE_SECTION_HEADER* sections = IMAGE_FIRST_SECTION(nt);
    auto inNamed = [&](const void* code) -> std::string {
        const uintptr_t rva = reinterpret_cast<uintptr_t>(code) - reinterpret_cast<uintptr_t>(base);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; i++) {
            const IMAGE_SECTION_HEADER& s = sections[i];
            if (rva < s.VirtualAddress || rva >= s.VirtualAddress + s.Misc.VirtualSize) continue;
            char name[9] = {};
            std::memcpy(name, s.Name, 8);
            return std::find(names.begin(), names.end(), std::string(name)) != names.end() ? std::string(name) : std::string();
        }
        return {};
    };
    const std::pair<const StartFunction*, const StartFunction*> tables[] = {
        {__xc_a, __xc_z}, {__xi_a, __xi_z}, {wwThreadStartFirst, wwThreadStartLast}};
    for (const auto& table : tables) {
        for (const StartFunction* entry = table.first; entry < table.second; entry++) {
            if (*entry == nullptr) continue;
            std::string section = inNamed(reinterpret_cast<const void*>(*entry));
            if (!section.empty()) {
                char at[32];
                std::snprintf(at, sizeof at, "0x%llx", static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(*entry) - reinterpret_cast<uintptr_t>(base)));
                return "start-up code at " + std::string(at) + " in the image" + " (in the section " + section + ")" +
                       " (a global of a file there made as the program starts: make it on first use)";
            }
        }
    }
#elif defined(__linux__)
    // Any of the parts (cmake/left_out.ld puts them together, the compiler side's last).
    (void)names;
    const char* first = nullptr;
    for (const char* name : {".wwt", ".wwp", ".wwq", ".wwa", ".wwy", ".wwm", ".wwn", ".wwf", ".wwg", ".wwh", ".wwr", ".wwc"}) {
        const char* start = partStart(name);
        if (start != nullptr && (first == nullptr || start < first)) first = start;
    }
    if (first == nullptr || partsEnd() == nullptr) return {};
    const std::pair<const StartFunction*, const StartFunction*> tables[] = {
        {__preinit_array_start, __preinit_array_end}, {__init_array_start, __init_array_end}};
    for (const auto& table : tables) {
        if (table.first == nullptr) continue;
        for (const StartFunction* entry = table.first; entry < table.second; entry++) {
            const char* code = reinterpret_cast<const char*>(*entry);
            if (code < first || code >= partsEnd()) continue;
            char at[64];
            std::snprintf(at, sizeof at, "%p", static_cast<const void*>(code));
            return "start-up code at " + std::string(at) + " in the parts a built program may be without" +
                   " (a global of a file there made as the program starts: make it on first use)";
        }
    }
#else
    (void)names;
#endif
    return {};
}

#if defined(__linux__)
// Where ww build cuts the parts (cmake/left_out.ld): they are the last of the segment of the code,
// the compiler side's the last of them. What is wrong, or nothing.
std::string partsPlacedRight() {
    const char* end = partsEnd();
    if (end == nullptr) return {};
    if (!addressInFile(end - 1)) return "the parts a built program may be without are not where ww build looks for them";
    std::string wrong;
    dl_iterate_phdr([](dl_phdr_info* info, size_t, void* data) -> int {
        auto& out = *static_cast<std::string*>(data);
        const auto end = reinterpret_cast<uintptr_t>(partsEnd());
        for (int i = 0; i < info->dlpi_phnum; i++) {
            const ElfW(Phdr)& p = info->dlpi_phdr[i];
            const uintptr_t start = info->dlpi_addr + p.p_vaddr;
            if (p.p_type != PT_LOAD || end <= start || end > start + p.p_memsz) continue;
            if (start + p.p_filesz != end)
                out = "the parts a built program may be without do not end the segment of the code (cmake/left_out.ld)";
            return 1;
        }
        return 0;
    }, &wrong);
    return wrong;
}
#endif

// The build's check of the sections a built program leaves out (D161), on the link maps of
// ww.exe, of all but the compiler side linked alone, and of the core alone: every function
// those need is in ww.exe in a section they keep, not one left out. A template or inline
// function that files on both sides use is made once, from either; this catches the one made
// on the side left out. What is wrong, or nothing.
std::string checkMaps(const std::string& wwMap, const std::string& withPartsMap, const std::string& plainMap) {
    // A map's sections by their number, and its symbols with the number of the section each is in.
    struct Map {
        std::unordered_map<std::string, std::string> sectionNamed;  // "0003" -> ".wwc"
        std::unordered_map<std::string, std::string> sectionOf;     // symbol -> "0003"
    };
    auto read = [](const std::string& path, Map& map) {
        std::ifstream file(path);
        if (!file) return false;
        std::string line;
        bool symbols = false;
        while (std::getline(file, line)) {
            if (line.find("Publics by Value") != std::string::npos) symbols = true;
            if (line.find("Static symbols") != std::string::npos) break;  // each file's own, of any name
            std::istringstream words(line);
            std::string place, second, third;
            if (!(words >> place) || place.size() != 13 || place[4] != ':') continue;
            if (!(words >> second)) continue;
            const std::string number = place.substr(0, 4);
            if (!symbols) {
                // " 0003:00000000 000e5720H .wwc   CODE": the first part of a section names it
                if (words >> third && third[0] == '.' && place.substr(5) == "00000000") {
                    const std::string name = third.substr(0, third.find('$'));
                    if (!map.sectionNamed.count(number)) map.sectionNamed[number] = name;
                }
                continue;
            }
            if (second[0] == '$') continue;  // labels inside functions
            map.sectionOf.emplace(second, number);
        }
        return true;
    };
    Map ww, withParts, plain;
    if (!read(wwMap, ww) || !read(withPartsMap, withParts) || !read(plainMap, plain)) return "a link map cannot be read";
    auto check = [&](const Map& needs, const std::vector<std::string>& leftOut, const std::vector<std::string>& allowed) -> std::string {
        for (const auto& [symbol, number] : needs.sectionOf) {
            if (std::find(allowed.begin(), allowed.end(), symbol) != allowed.end()) continue;
            // What the proof itself has in a section left out (the disassembler, in bytecode.cpp's
            // own) is there, not needed.
            if (auto own = needs.sectionNamed.find(number); own != needs.sectionNamed.end() &&
                std::find(leftOut.begin(), leftOut.end(), own->second) != leftOut.end())
                continue;
            auto where = ww.sectionOf.find(symbol);
            if (where == ww.sectionOf.end()) continue;
            auto name = ww.sectionNamed.find(where->second);
            if (name == ww.sectionNamed.end()) continue;
            if (std::find(leftOut.begin(), leftOut.end(), name->second) != leftOut.end())
                return symbol + " is needed by what a built program keeps, but ww.exe has it in " + name->second;
        }
        return {};
    };
    // The core calls these parts' entry points only when their sections are there.
    std::vector<std::string> entries = {"?registerTensor@ww@@YAXAEAVVM@1@@Z", "?registerWebp@ww@@YAXAEAVVM@1@@Z", "?registerCrypto@ww@@YAXAEAVVM@1@@Z"};
    for (const auto& [symbol, number] : ww.sectionOf)
        for (const char* name : {"?name@unicode@ww@@", "?codeNamed@unicode@ww@@", "?namedSequence@unicode@ww@@"})
            if (symbol.compare(0, std::strlen(name), name) == 0) entries.push_back(symbol);
    entries.insert(entries.end(), {"?registerJade@ww@@YAXAEAVVM@1@@Z", "?registerFrostfang@ww@@YAXAEAVVM@1@@Z", "?registerFrostfangSound@ww@@YAXAEAVVM@1@@Z", "?registerFrostfangServe@ww@@YAXAEAVVM@1@@Z", "?registerText@ww@@YAXAEAVVM@1@@Z", "?foreignSlots1@ww@@YAXPEAPEBX@Z", "?foreignSlots2@ww@@YAXPEAPEBX@Z", "?foreignSlots3@ww@@YAXPEAPEBX@Z"});
    if (std::string wrong = check(withParts, {".wwc", ".wws"}, {}); !wrong.empty()) return wrong;
    return check(plain, {".wwc", ".wws", ".wwm", ".wwp", ".wwn", ".wwf", ".wwg", ".wwh", ".wwy", ".wwt", ".wwq", ".wwa", ".wwr"}, entries);
}

// Leaves the bytes of the named sections out of an executable's image (M6.5 part 5, D161):
// each keeps its place in memory, empty, so no address moves; the sections after it in the
// file move up, and the debug directory's places in the file with them. On x86-64 the unwind
// table's entries for their functions go too, the table's section ending sooner (2026-12-02: a
// tenth of a built print("hi")'s 280 KB of it). False if the image is not one this can read.
bool leaveOutSections(std::string& image, const std::vector<std::string>& names) {
#ifdef _WIN32
    if (image.size() < sizeof(IMAGE_DOS_HEADER)) return false;
    auto* bytes = reinterpret_cast<unsigned char*>(image.data());
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(bytes);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || static_cast<size_t>(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS64) > image.size())
        return false;
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS64*>(bytes + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC) return false;
    const unsigned count = nt->FileHeader.NumberOfSections;
    auto* sections = IMAGE_FIRST_SECTION(nt);
    if (reinterpret_cast<unsigned char*>(sections + count) > bytes + image.size()) return false;
    // A signed file's signature would no longer fit it; none is made here.
    if (nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_SECURITY].Size != 0) return false;

    // Where the debug directory's entries are in the file, before anything moves.
    std::vector<IMAGE_DEBUG_DIRECTORY*> debug;
    const IMAGE_DATA_DIRECTORY& debugDir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    for (unsigned i = 0; i < count && debugDir.Size != 0; i++) {
        const IMAGE_SECTION_HEADER& s = sections[i];
        if (debugDir.VirtualAddress < s.VirtualAddress || debugDir.VirtualAddress + debugDir.Size > s.VirtualAddress + s.SizeOfRawData)
            continue;
        const size_t at = s.PointerToRawData + (debugDir.VirtualAddress - s.VirtualAddress);
        for (size_t e = 0; e + sizeof(IMAGE_DEBUG_DIRECTORY) <= debugDir.Size; e += sizeof(IMAGE_DEBUG_DIRECTORY))
            debug.push_back(reinterpret_cast<IMAGE_DEBUG_DIRECTORY*>(bytes + at + e));
    }
    std::vector<uint32_t> debugAt;  // their places in the file, kept apart while the bytes move
    for (const IMAGE_DEBUG_DIRECTORY* entry : debug) debugAt.push_back(entry->PointerToRawData);

    // The sections to leave out: of each, the bytes kept from its start (none, or the unwind
    // table's section up to its new end).
    struct Cut {
        unsigned section;
        uint32_t keep;
    };
    std::vector<Cut> cut;
    std::vector<char> leftOut(count, 0);
    for (unsigned i = 0; i < count; i++) {
        char name[9] = {};
        std::memcpy(name, sections[i].Name, 8);
        if (std::find(names.begin(), names.end(), std::string(name)) != names.end() && sections[i].SizeOfRawData != 0) {
            cut.push_back({i, 0});
            leftOut[i] = 1;
        }
    }
    IMAGE_DATA_DIRECTORY& unwind = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if (nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 && !cut.empty() && unwind.Size >= sizeof(RUNTIME_FUNCTION)) {
        auto leftOutAt = [&](uint32_t rva) {
            for (const Cut& c : cut) {
                const IMAGE_SECTION_HEADER& s = sections[c.section];
                if (rva >= s.VirtualAddress && rva < s.VirtualAddress + std::max(s.Misc.VirtualSize, s.SizeOfRawData)) return true;
            }
            return false;
        };
        for (unsigned i = 0; i < count; i++) {
            IMAGE_SECTION_HEADER& s = sections[i];
            if (leftOut[i] || unwind.VirtualAddress < s.VirtualAddress || unwind.VirtualAddress + unwind.Size > s.VirtualAddress + s.SizeOfRawData)
                continue;
            if (static_cast<size_t>(s.PointerToRawData) + s.SizeOfRawData > image.size()) return false;
            // The entries kept in their order (each a function's start, end and unwind data; sorted
            // by its start, as the system's search of them needs), what follows them cleared.
            const uint32_t at = unwind.VirtualAddress - s.VirtualAddress;
            auto* entries = reinterpret_cast<RUNTIME_FUNCTION*>(bytes + s.PointerToRawData + at);
            const size_t n = unwind.Size / sizeof(RUNTIME_FUNCTION);
            size_t kept = 0;
            for (size_t e = 0; e < n; e++)
                if (!leftOutAt(entries[e].BeginAddress)) entries[kept++] = entries[e];
            std::memset(entries + kept, 0, (n - kept) * sizeof(RUNTIME_FUNCTION));
            const uint32_t oldEnd = at + unwind.Size;
            unwind.Size = static_cast<DWORD>(kept * sizeof(RUNTIME_FUNCTION));
            // Where the table ended its section's bytes, they end with it now.
            const uint32_t align = nt->OptionalHeader.FileAlignment;
            const uint32_t keep = (at + unwind.Size + align - 1) / align * align;
            if ((oldEnd + align - 1) / align * align == s.SizeOfRawData && keep < s.SizeOfRawData) cut.push_back({i, keep});
            break;
        }
    }
    // Last in the file first, so that each cut leaves the earlier ones where they are.
    std::sort(cut.begin(), cut.end(), [&](const Cut& a, const Cut& b) {
        return sections[a.section].PointerToRawData + a.keep > sections[b.section].PointerToRawData + b.keep;
    });

    std::vector<uint32_t> placed(count);
    for (unsigned i = 0; i < count; i++) placed[i] = sections[i].PointerToRawData;
    std::vector<std::pair<uint32_t, uint32_t>> cuts;  // in the file as it was: where, and how much
    for (const Cut& c : cut) {
        const uint32_t from = sections[c.section].PointerToRawData + c.keep, size = sections[c.section].SizeOfRawData - c.keep;
        if (static_cast<size_t>(from) + size > image.size()) return false;
        cuts.emplace_back(from, size);
        for (unsigned j = 0; j < count; j++)
            if (placed[j] > from) placed[j] -= size;
        for (uint32_t& at : debugAt)
            if (at > from) at -= size;
        if (c.keep == 0) placed[c.section] = 0;
    }
    // The headers first, while they are where they were; then the bytes.
    for (unsigned i = 0; i < count; i++) sections[i].PointerToRawData = placed[i];
    for (const Cut& c : cut) sections[c.section].SizeOfRawData = c.keep;
    for (size_t e = 0; e < debug.size(); e++) debug[e]->PointerToRawData = debugAt[e];
    for (const auto& [from, size] : cuts) image.erase(from, size);
    return true;
#elif defined(__linux__)
    const std::vector<std::string>& leaving = names;
    // An ELF program (2026-12-02): what no segment loads, its symbols for whoever looks into the
    // file (1.4 MB of a built print("hi")), from the last segment's end to the section headers'
    // end, left out, and the headers with it (a program needs none to run). What follows them
    // (the compiled standard library, where it is kept) stays. The named sections are not yet
    // left out first, where ww was linked with cmake/left_out.ld.
    if (image.size() < sizeof(Elf64_Ehdr)) return false;
    auto* header = reinterpret_cast<Elf64_Ehdr*>(image.data());
    if (std::memcmp(header->e_ident, ELFMAG, SELFMAG) != 0 || header->e_ident[EI_CLASS] != ELFCLASS64 ||
        header->e_phentsize != sizeof(Elf64_Phdr) || header->e_phoff + header->e_phnum * sizeof(Elf64_Phdr) > image.size())
        return false;
    if (header->e_shoff == 0 || header->e_shnum == 0) return true;  // none to leave out
    auto* segments = reinterpret_cast<Elf64_Phdr*>(image.data() + header->e_phoff);
    if (header->e_shentsize == sizeof(Elf64_Shdr) && header->e_shoff + header->e_shnum * sizeof(Elf64_Shdr) <= image.size() &&
        header->e_shstrndx < header->e_shnum) {
        // The parts (cmake/left_out.ld) end the segment of the code, in the order programs keep
        // them: from the first that this program needs none of, as all after it, to that segment's
        // end, as many whole pages as there are, are left out of the file. The segment keeps its
        // place and size in memory, its end not read from the file; the segments after it move up
        // in the file by whole pages, so that each stays at its place within a page.
        const auto* sections = reinterpret_cast<const Elf64_Shdr*>(image.data() + header->e_shoff);
        const Elf64_Shdr& names = sections[header->e_shstrndx];
        struct Part {
            uint64_t offset, end;
            bool unneeded;
        };
        std::vector<Part> parts;
        for (unsigned i = 0; i < header->e_shnum; i++) {
            if (names.sh_offset + sections[i].sh_name >= image.size()) continue;
            const std::string name = image.c_str() + names.sh_offset + sections[i].sh_name;
            if (name != ".wwt" && name != ".wwp" && name != ".wwq" && name != ".wwa" && name != ".wwr" && name != ".wwy" && name != ".wwm" && name != ".wwn" && name != ".wwf" && name != ".wwg" && name != ".wwh" && name != ".wwc") continue;
            const bool unneeded = std::find(leaving.begin(), leaving.end(), name) != leaving.end();
            parts.push_back({sections[i].sh_offset, sections[i].sh_offset + sections[i].sh_size, unneeded});
        }
        std::sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.offset < b.offset; });
        size_t from = parts.size();
        while (from > 0 && parts[from - 1].unneeded) from--;
        if (from < parts.size()) {
            const uint64_t cutAt = parts[from].offset, partsEnd = parts.back().end;
            for (unsigned i = 0; i < header->e_phnum; i++) {
                Elf64_Phdr& p = segments[i];
                if (p.p_type != PT_LOAD || p.p_offset + p.p_filesz != partsEnd || cutAt < p.p_offset || p.p_align == 0) continue;
                const uint64_t page = p.p_align;
                const uint64_t start = (cutAt + page - 1) / page * page;  // a part starts a page; this is where
                const uint64_t cut = partsEnd > start ? (partsEnd - start) / page * page : 0;
                if (cut == 0) break;
                p.p_filesz = start - p.p_offset;
                for (unsigned j = 0; j < header->e_phnum; j++)
                    if (j != i && segments[j].p_offset >= partsEnd) segments[j].p_offset -= cut;
                header->e_shoff -= cut;
                image.erase(static_cast<size_t>(start), static_cast<size_t>(cut));
                header = reinterpret_cast<Elf64_Ehdr*>(image.data());
                segments = reinterpret_cast<Elf64_Phdr*>(image.data() + header->e_phoff);
                break;
            }
        }
    }
    uint64_t loaded = header->e_phoff + header->e_phnum * sizeof(Elf64_Phdr);
    for (unsigned i = 0; i < header->e_phnum; i++) loaded = std::max<uint64_t>(loaded, segments[i].p_offset + segments[i].p_filesz);
    const uint64_t headersEnd = header->e_shoff + static_cast<uint64_t>(header->e_shnum) * header->e_shentsize;
    if (header->e_shoff < loaded || headersEnd > image.size()) return true;  // laid out otherwise: kept as it is
    header->e_shoff = 0;
    header->e_shnum = 0;
    header->e_shstrndx = SHN_UNDEF;
    image.erase(static_cast<size_t>(loaded), static_cast<size_t>(headersEnd - loaded));
    return true;
#else
    (void)image;
    (void)names;
    return true;
#endif
}


// ---- Help (2026-11-18) ----
//
// Every command and option, each once, with what `ww --help` lists of it and what
// `ww --help <name>` says of it, so that the two never differ. `of` is the command an option
// belongs to ("" for a command, or for an option taken before any command); `section` groups the
// list: 0 commands, 1 their options, 2 before any command, 3 for building ww itself, 4 settings.
struct HelpEntry {
    const char* name;
    const char* of;
    int section;
    const char* usage;
    const char* brief;  // the list's form of a command: its usage, shortened
    const char* summary;
    const char* details;
};

const HelpEntry kHelp[] = {
    // -- Commands --
    {"shell", "", 0, "ww   (or ww shell)", "ww", "start the interactive shell",
     "Starts the shell: each line is WinterWolf, run as it is entered, its value shown. What a line declares (a val, a\n"
     "function, a class) is kept for the lines after it, and an import brings a library in as in a file."},
    {"run", "", 0, "ww <file> [args...]   (or ww run <file> [args...])", "ww <file> [args...]", "run a source (.ww), Snippy (.snippy, .py) or bytecode (.wwc) file",
     "Runs the file: a source file (.ww) is compiled first, with what it imports, and the program compiled is kept\n"
     "in this machine's cache, so that its next run, with nothing changed, starts at once. A Snippy file (.snippy or\n"
     ".py; Snippy is a Python-like scripting language) is made into WinterWolf first, then compiled and kept the\n"
     "same way, the Snippy files it imports with it. A bytecode file (.wwc,\n"
     "made by ww build) is run as it is. What follows the file is the program's, in Program.arguments.\n"
     "An import is looked for next to the file, then in a lib folder beside ww.exe, then among the libraries\n"
     "ww.exe carries (Jade); one that cannot be found is said at once."},
    {"drive", "", 0, "ww drive <file> (<steps file> | -e <steps>) [args...]", "ww drive <file> <steps>", "run a program with its windows hidden, worked by steps",
     "Runs the program with every window it opens hidden, and once its code has run and a window is open, does the\n"
     "steps one after another, as a user would: click \"Get a Hint\", click #id, click Kind[n], click at x y, type \"text\",\n"
     "key ctrl+a, wait 500ms, show (what the window holds), windows, window \"Title\", expect \"text\", expect no \"text\"\n"
     "and picture out.png. They are one to a line in the file, or between semicolons after -e. Each is written out\n"
     "with what it found; one that cannot be done says why and ends the program with exit code 1. Jade's Driver\n"
     "does them (lib/Jade/Drive.ww), and a test can use one itself."},
    {"serve", "", 0, "ff serve <file> [--port <n>] [--host <address>] [--plain] [args...]", "ff serve <file> [options]", "play a game (ff alone) in browsers: the game runs here, the browser shows it",
     "ff alone. Serves a page at http://127.0.0.1:8080/ (or --port, --host): each browser that opens it starts the\n"
     "game in a process of its own here, with no window, or joins the one game where the game takes its viewers\n"
     "(Game.served). What the game draws is sent to the browser as drawing calls, which its WebGL2 makes; its keys,\n"
     "pointer and controllers come back, and its sound goes as samples. Off this machine it is served over HTTPS with\n"
     "a certificate made the first time, unless --plain. What follows the options is the game's, in Program.arguments.\n"
     "See docs/frostfang.md, \"In a browser\"."},
    {"dap", "", 0, "ww dap", "ww dap", "the debugger, for an editor: the Debug Adapter Protocol on standard input and output",
     "Speaks the Debug Adapter Protocol on standard input and output, as an editor (VS Code) starts a debugger: its\n"
     "launch runs a program with ww debug, stopping at breakpoints, stepping, and showing the stack and the values of\n"
     "its variables (lib/Debugger, docs/debugger.md). A launch names the program (\"program\") and may give it\n"
     "arguments (\"args\"), a folder to run in (\"cwd\"), environment variables (\"env\") and stop at its start\n"
     "(\"stopOnEntry\")."},
    {"debug", "", 0, "ww debug --connect <socket> <file> [args...]", "ww debug --connect <socket> <file>", "run a program under the debugger (ww dap starts it)",
     "Runs the file under the debugger that listens at the Unix domain socket named: it waits for its breakpoints,\n"
     "then runs with no native code, every instruction looked at first, stopping where it is told to. ww dap starts\n"
     "it, and is what an editor talks to."},
    {"build", "", 0, "ww build <file> [-o <out>] [--exe] [--windowed] [--icon <file.ico>]", "ww build <file> [options]", "compile a source file to a bytecode file or a program",
     "Compiles the file and what it imports. By itself, into a bytecode file (<file>.wwc), which ww runs; with --exe,\n"
     "--windowed or --icon, or -o naming an .exe, into a program of its own, which runs with no ww: it carries what\n"
     "it needs of ww and leaves the rest out (the compiler, the libraries' sources, the window code where the program\n"
     "opens none). See ww --help --exe, --windowed, --icon and -o."},
    {"check", "", 0, "ww check [--std] [--explain-frozen] <file>", "ww check [--std] [--explain-frozen] <file>", "check a source file's types, running nothing",
     "Compiles the file and what it imports and checks their types, running nothing, and lists every problem\n"
     "found, each as a compile error is said (file:line:column: error: ...). The exit code is 0 where there is none."},
    {"test", "", 0, "ww test [<file or folder>...]", "ww test [<file or folder>...]", "run the tests (@Test) of the files or folders",
     "Runs the functions and methods written @Test in the files named, or in the .ww files of the folders named (the\n"
     "current folder where none is named), with @BeforeTest, @AfterTest, @BeforeAll and @AfterAll around them and\n"
     "@Timeout stopping one that runs too long; says how each went, and how many passed and failed."},
    {"dis", "", 0, "ww dis <file>", "ww dis <file>", "list the bytecode of a source or bytecode file",
     "Lists the bytecode of every function of the file, compiled first where it is a source file: for looking at what\n"
     "the compiler made."},
    {"lib", "", 0, "ww lib [<folder>] [--replace]   or   ww lib --std <folder> [--replace]", "ww lib [<folder>] [options]",
     "write the libraries ww carries (Jade) out as files, to change them",
     "ww lib writes the libraries ww.exe carries (Jade) as files into the lib folder beside ww.exe, or into the folder\n"
     "named. In the lib folder beside ww.exe they are used in place of those inside it, whole, so someone with only\n"
     "ww.exe may change them; ww --version then says so, and deleting the folder goes back to those inside. In\n"
     "another folder they are only to be read. A library already there is left as it is, its files perhaps changed,\n"
     "unless --replace. ww lib --std <folder> writes the standard library's files instead, into <folder>/std, to be\n"
     "read only: ww.exe can't and won't use them. See ww --help --replace and --std."},
    {"doc", "", 0, "ww doc <file>... [-o <page.html>] [--template <page.html>] [--title <text>] [--missing]", "ww doc <file>... [options]",
     "a reference page of the files' declarations, from their comments",
     "Makes an HTML page of the files' declarations (classes, functions, fields), each described by the comment\n"
     "written above it, and writes it to standard output, or to the file -o names. See ww --help --template,\n"
     "--title, --missing and -o."},
    {"--version", "", 0, "ww --version   (or -v)", "ww --version", "the version, and where each library comes from",
     "Says ww's version, and for each library ww.exe carries (Jade) whether a program takes it from inside ww.exe\n"
     "(\"built in\") or from a lib folder beside it, which is used in its place (see ww --help lib)."},
    {"--licenses", "", 0, "ww --licenses [<program>]", "ww --licenses [<program>]", "the licences of ww, or of a program it built",
     "Says ww's own licence, and prints whole the one licence of others whose data ww carries: Unicode's, for the\n"
     "tables made from its files. A program made with ww build --exe carries those tables and that text too, so it\n"
     "may be passed on as it is, with no file to add. What a program carries is shown by:\n"
     "  ww --licenses <program>      read out of its file, the program not run\n"
     "  WW_LICENSES=1                set as the program is started: it says them, and does nothing else\n"
     "  Program.licenses             the text in the program itself, for its About window or an option of its own"},
    {"--help", "", 0, "ww --help [<command or option>]   (or -h, or help)", "ww --help [<command or option>]", "this list, or more on one command or option",
     "With nothing after it, lists every command and option, one line each. With a command or an option after it,\n"
     "says more of that one: ww --help build, ww --help --exe, ww --help settings."},
    // -- Options of commands --
    {"-o", "build", 1, "ww build <file> -o <out>", "", "where the bytecode file or the program is written",
     "The file written. Without -o, beside the source, named as it is with .wwc (or the system's program extension,\n"
     ".exe on Windows, for a program). Naming an .exe asks for a program, as --exe does."},
    {"--exe", "build", 1, "ww build <file> --exe", "", "a program of its own, which runs with no ww",
     "Compiles the file into a program of its own (an .exe on Windows), which runs on a machine with no ww: it carries\n"
     "the part of ww it needs, the standard library compiled, and leaves out the compiler, the libraries' sources and,\n"
     "where the program opens no window, the window code. The licence of the data it carries (Unicode's) is inside it:\n"
     "ww --licenses <program> shows it, and so does the program started with WW_LICENSES=1 set."},
    {"--windowed", "build", 1, "ww build <file> --windowed", "", "a program that opens no console window (Windows)",
     "As --exe, marked as a windowed program, so that starting it opens no console window beside its own: for a\n"
     "program that imports Jade and opens a window. Its standard output goes nowhere."},
    {"--icon", "build", 1, "ww build <file> --icon <file.ico>", "", "the program's icon (Windows)",
     "As --exe, with the icon in the .ico file as the program's, as Explorer and the task bar show it."},
    {"--std", "check", 1, "ww check --std <file>", "", "the standard library's own problems listed too",
     "Lists what the check finds in the standard library as well as in the program: for working on the standard\n"
     "library itself."},
    {"--explain-frozen", "check", 1, "ww check --explain-frozen <file>", "", "what each frozen() on a list, map or set does",
     "Lists each frozen() called on a list, a map or a set after the problems: whether it freezes it where it is,\n"
     "with nothing copied, or copies it, and then the first thing that kept it from freezing it where it is. One\n"
     "is frozen where it is when it was just made (`[1, 2].frozen()`, `xs.map { }.frozen()`, `xs.toSet().frozen()`),\n"
     "or when it is a function's local variable given one just made, used only to add to, change and read it, and\n"
     "frozen() is the last use of it. A map's keys, values and entries are views of the map that live on: a use of\n"
     "them counts as giving the map out."},
    {"--std", "lib", 1, "ww lib --std <folder> [--replace]", "", "the standard library's files, to be read only",
     "Writes the standard library's files, as they were when ww.exe was built, into <folder>/std, with a README.txt\n"
     "saying what this says: they are for reading only, and ww.exe can't and won't use them. It uses the copy\n"
     "compiled into it whatever is changed there; changing the standard library means building ww.exe again. Never\n"
     "into the lib folder beside ww.exe."},
    {"--replace", "lib", 1, "ww lib [<folder>] --replace", "", "write over a library already there",
     "Writes ww's own files over those of a library already in the folder (ww lib leaves one there as it is, its\n"
     "files perhaps changed). Files added to the library, which ww does not carry, are kept."},
    {"-o", "doc", 1, "ww doc <file>... -o <page.html>", "", "where the page is written",
     "The file the page is written to; without -o, standard output."},
    {"--template", "doc", 1, "ww doc <file>... --template <page.html>", "", "the page put into another, where it says",
     "Puts the reference where the page named says <!-- ww doc -->, the rest of that page as it is: for a page with\n"
     "a style and a story of its own around the reference."},
    {"--title", "doc", 1, "ww doc <file>... --title <text>", "", "the page's title",
     "The title of the page made (\"WinterWolf reference\" where none is given)."},
    {"--missing", "doc", 1, "ww doc <file>... --missing", "", "list the declarations with no comment",
     "Lists each declaration that has no comment above it (file:line and its name), and how many of all have one."},
    // -- Before any command --
    {"--interpret", "", 2, "ww --interpret <any command>", "", "run by the VM alone, with no native code",
     "Written before any command (ww --interpret <file>, ww --interpret test ...): the program is run by the VM alone,\n"
     "with no native code made for its loops and functions. For comparing, and for finding whether a problem is\n"
     "native code's. WW_NATIVE=0 does the same (ww --help settings)."},
    {"--profile", "", 2, "ww --profile[=<file>] <file> [args...]", "", "where the program spends its time, sampled",
     "Written before the command (ww --profile game.ww, ww --profile=out.txt test ...): every millisecond the program\n"
     "is asked where it is, and at its next loop turn or call the calls under way are counted. As the program ends\n"
     "the report is written to the file (ww-profile.txt where none is named): the functions by their own time (the\n"
     "code in them) and by their total time (with what they call), and the lines by their own time. The stacks are\n"
     "written beside it (<file>.folded) for a flame graph, which speedscope.app or flamegraph.pl draw. Only code\n"
     "running counts, on any of the program's threads; a thread asleep or waiting is not counted. A sample waits for\n"
     "the next loop turn or call, so a short function that does neither has its time counted mostly in its caller.\n"
     "WW_PROFILE=<file> does the same; WW_PROFILE_INTERVAL=<microseconds> samples more or less often."},
    // -- For building ww itself --
    {"--native-check", "", 3, "ww --native-check", "", "check native code (the build runs it)",
     "Checks the stencils native code is made of, rebuilt from the table ww.exe carries, against the hash taken when\n"
     "it was built, shapes each, and runs regions made of them beside C++'s answers. The build runs it."},
    {"--check-sections", "", 3, "ww --check-sections <exe> <map> <map>", "", "check what a built program leaves out (the build runs it)",
     "Checks that nothing a built program leaves out runs as it starts, and that the link maps of ww.exe and of the\n"
     "build's proof programs put every part in the section a built program keeps or leaves out as it should."},
    {"--attach-prelude", "", 3, "ww --attach-prelude <copy.exe>", "", "attach the compiled standard library (the build runs it)",
     "Writes a copy of ww.exe with the standard library compiled and attached, so that no program compiles it again.\n"
     "The build's last step, which then puts the copy in ww.exe's place."},
    // -- Settings --
    {"settings", "", 4, "WW_... environment variables", "", "WW_CACHE, WW_NATIVE, WW_CORES, WW_TIMES and the rest",
     "Read as ww starts, from environment variables:\n"
     "  WW_CACHE=<folder>            where compiled programs and the libraries' files are kept (otherwise\n"
     "                               %LOCALAPPDATA%\\WinterWolf\\cache on Windows, ~/.cache/ww elsewhere)\n"
     "  WW_NATIVE=0                  no native code, as ww --interpret\n"
     "  WW_NATIVE_BACKGROUND=0       native code made on the program's own thread, not on another core\n"
     "  WW_LOOP_ROUNDS=<n>           how often a loop goes round before native code is made for it (100)\n"
     "  WW_FUNCTION_CALLS=<n>        how many times a function is called before native code is made for it (1000)\n"
     "  WW_CORES=<n>                 how many cores a parallel section uses\n"
     "  WW_TIMES=1                   how long the program took to be ready to run, and its parts, on standard error\n"
     "  WW_PROFILE=<file>            where the program spends its time, written to the file, as ww --profile=<file>\n"
     "  WW_PROFILE_INTERVAL=<us>     how often --profile samples, in microseconds (1000)\n"
     "Read by a program made with ww build --exe:\n"
     "  WW_LICENSES=1                it says the licences of what it carries, and does nothing else (see --licenses)\n"
     "For testing ww itself: WW_GC_STRESS=1 (a collection at every safe point), WW_THREAD_STRESS=1 (threads change\n"
     "at every safe point), WW_CHECK_NATIVE_RESULTS=1 (every C++ function's result checked against its declaration),\n"
     "WW_COPY_READS=1 (every read from a list of values a copy), WW_CRASH_STACK=1 (on Windows, a crash writes the\n"
     "calls the crashing thread was in to standard error, for cdb's ln to name). Others, for working on native code,\n"
     "are described where src/ reads them."},
};

std::string helpOverview() {
    std::ostringstream out;
    out << "WinterWolf " WW_VERSION " - an object-oriented scripting language\n";
    auto line = [&](const std::string& left, const char* summary) {
        out << left << std::string(left.size() < 38 ? 38 - left.size() : 1, ' ') << summary << "\n";
    };
    // Each command, with the options it takes under it (2026-11-18, the user's way round).
    const char* const titles[] = {"Commands", "", "Before any command", "For building ww itself", "Settings"};
    for (int section = 0; section <= 4; section++) {
        if (section == 1) continue;
        out << "\n" << titles[section] << ":\n";
        for (const HelpEntry& e : kHelp) {
            if (e.section != section) continue;
            line("  " + std::string(section == 0 ? e.brief : section == 4 ? "ww --help settings" : e.name), e.summary);
            if (section != 0) continue;
            for (const HelpEntry& option : kHelp)
                if (option.section == 1 && std::string(option.of) == e.name) line("      " + std::string(option.name), option.summary);
        }
    }
    out << "\nMore on any of them: ww --help <command or option>, as in ww --help build, ww --help --exe.\n";
    return out.str();
}

// `ww --help <name>`: each entry of that name (an option two commands take is said of each).
int helpOn(const std::string& asked) {
    std::string name = asked;
    if (name == "-h" || name == "help") name = "--help";
    if (name == "-v") name = "--version";
    if (name == "ww") name = "shell";
    if (name.rfind("WW_", 0) == 0) name = "settings";
    bool found = false;
    for (const HelpEntry& e : kHelp) {
        if (name != e.name) continue;
        if (found) std::cout << "\n";
        found = true;
        std::cout << e.usage << "\n";
        if (*e.of != '\0') std::cout << "(an option of ww " << e.of << ")\n";
        std::cout << "\n" << e.details << "\n";
    }
    if (found) return 0;
    std::cerr << "ww: there is no command or option '" << asked << "'; ww --help lists them all\n";
    return kExitUsage;
}

// The libraries this executable carries: lib/'s own, and in ff.exe Frostfang's beside them
// (plans/frostfang-plan.html, part F0; run.h, extraLibrary).
static std::vector<LibraryPack> libraryPacks() {
    std::vector<LibraryPack> packs{LibraryPack{kLibSource, kLibFileEnds, kLibFileNames, kLibFileCount, kLibHash}};
    LibraryPack extra;
    if (extraLibrary(extra)) packs.push_back(extra);
    return packs;
}

// The files of the libraries ww.exe carries written under `folder` (Jade/Block.ww and so on),
// each as it was in lib/ when ww was built; false where one could not be written.
bool writeLibraryFiles(const std::filesystem::path& folder) {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const LibraryPack& pack : libraryPacks()) {
        size_t from = 0;
        for (size_t i = 0; i < pack.count; i++) {
            const fs::path file = folder / fs::u8path(pack.names[i]);
            fs::create_directories(file.parent_path(), ec);
            std::ofstream out(file, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(pack.source + from), static_cast<std::streamsize>(pack.ends[i] - from));
            if (!out) return false;
            from = pack.ends[i];
        }
    }
    return true;
}

// The names of the libraries ww.exe carries: the folders directly inside lib/ (Jade).
std::vector<std::string> builtInLibraryNames() {
    std::vector<std::string> names;
    for (const LibraryPack& pack : libraryPacks())
        for (size_t i = 0; i < pack.count; i++) {
            const std::string path = pack.names[i];
            const std::string top = path.substr(0, path.find('/'));
            if (std::find(names.begin(), names.end(), top) == names.end()) names.push_back(top);
        }
    return names;
}

// Said wherever the standard library's files are written out (2026-11-18, the user's words: that
// they are just for reading, and that ww.exe can't and won't use them).
const char* const kStdReadOnly =
    "these files of the standard library are for reading only: ww.exe can't and won't use them. It uses the copy "
    "compiled into it when it was built, whatever is changed here; changing the standard library means building "
    "ww.exe again.";

// The standard library's files, as they were in src/std when ww was built, written into
// `folder`, with a README.txt saying they are only to be read; false where one could not be.
bool writeStdFiles(const std::filesystem::path& folder) {
    namespace fs = std::filesystem;
    std::error_code ec;
    fs::create_directories(folder, ec);
    size_t from = 0;
    for (size_t i = 0; i < kStdFileCount; i++) {
        // Each file is followed by a line end of the packing's own (embed.cmake), not the file's.
        std::ofstream out(folder / fs::u8path(kStdFileNames[i]), std::ios::binary | std::ios::trunc);
        out.write(reinterpret_cast<const char*>(kStdSource + from), static_cast<std::streamsize>(kStdFileEnds[i] - 1 - from));
        if (!out) return false;
        from = kStdFileEnds[i];
    }
    std::ofstream readme(folder / "README.txt", std::ios::binary | std::ios::trunc);
    readme << "WinterWolf " WW_VERSION ": " << kStdReadOnly << "\n";
    return static_cast<bool>(readme);
}

// `ww lib --std <folder> [--replace]`: the standard library's files written into <folder>/std,
// to be read; never where ww looks for libraries, and ww never uses them (kStdReadOnly).
int libStdCommand(const std::string& named, bool replace) {
    namespace fs = std::filesystem;
    if (named.empty()) {
        std::cerr << "ww: usage: ww lib --std <folder> [--replace]: the standard library's files, written into <folder>/std to be read\n";
        return kExitUsage;
    }
    std::error_code ec;
    const fs::path to = fs::path(named) / "std";
    if (fs::equivalent(fs::path(named), executablePath().parent_path() / "lib", ec)) {
        std::cerr << "ww: the lib folder beside ww.exe is where ww looks for libraries; write the standard library's files somewhere else\n";
        return kExitUsage;
    }
    if (!replace && fs::exists(to, ec)) {
        std::cerr << "ww: " << to.string() << " is there already, and is left as it is; ww lib --std " << named << " --replace writes ww's own over it\n";
        return kExitCannotWrite;
    }
    if (!writeStdFiles(to)) {
        std::cerr << "ww: cannot write the standard library's files into " << to.string() << "\n";
        return kExitCannotWrite;
    }
    std::cout << "the standard library written to " << to.string() << "\n";
    std::cerr << "ww: warning: " << kStdReadOnly << "\n";
    return 0;
}

// `ww lib [<folder>] [--replace]` (2026-11-18): the libraries ww.exe carries written out as files,
// into the lib folder beside ww.exe unless another is named, so that someone who has only
// ww.exe may change them: a lib folder beside ww.exe is used in place of what it carries
// (libraryPaths). A library already there is left as it is, its files someone may have changed,
// unless --replace says to write ww's over them (files added to it are kept either way).
int libCommand(const std::vector<std::string>& args) {
    namespace fs = std::filesystem;
    bool replace = false, standard = false;
    std::string named;
    for (size_t i = 1; i < args.size(); i++) {
        if (args[i] == "--replace") replace = true;
        else if (args[i] == "--std") standard = true;
        else if (named.empty() && args[i].rfind("--", 0) != 0) named = args[i];
        else {
            std::cerr << "ww: usage: ww lib [<folder>] [--replace], or ww lib --std <folder> [--replace]\n";
            return kExitUsage;
        }
    }
    if (standard) return libStdCommand(named, replace);
    const fs::path beside = executablePath().parent_path() / "lib";
    const fs::path to = named.empty() ? beside : fs::path(named);
    std::error_code ec;
    if (!replace) {
        std::vector<std::string> there;
        for (const std::string& library : builtInLibraryNames())
            if (fs::exists(to / library, ec)) there.push_back((to / library).string());
        if (!there.empty()) {
            std::cerr << "ww: " << there[0] << (there.size() > 1 ? " and others are" : " is")
                      << " there already, and is left as it is (its files may have been changed); "
                      << "ww lib --replace writes ww's own over them\n";
            return kExitCannotWrite;
        }
    }
    if (!writeLibraryFiles(to)) {
        std::cerr << "ww: cannot write the libraries into " << to.string() << "\n";
        return kExitCannotWrite;
    }
    const bool inEffect = fs::equivalent(to, beside, ec);
    for (const std::string& library : builtInLibraryNames())
        std::cout << library << " written to " << (to / library).string() << "\n";
    if (inEffect)
        std::cout << "a program now takes them from there, in place of those built into ww.exe (ww --version says so); "
                  << "delete the folder to go back to those\n";
    else
        std::cout << "a program takes them from there only once they are in a lib folder beside ww.exe\n";
    return 0;
}

// The folder of ww's libraries `dir` made whole where it is not: each file ww carries that is gone from it, or of another size,
// written again beside its place and moved into it, so that a ww reading there never sees half of one, and several finding the same
// file gone at once each put the same in place. The files that are right are left alone. False where one cannot be written, said
// once on standard error. (Found 2026-12-23: with .whole there, the folder was taken as whole whatever else had gone from it, by
// something that cleans old files one at a time or the folder being deleted as a program started. `import Jade` then failed until
// the cache was cleared, and a Snippy program's exec compiled everything again each time and kept it, 3 GB in 20 s.)
bool mendLibraries(const std::filesystem::path& dir) {
    namespace fs = std::filesystem;
    std::error_code ec;
    // What is there, by its path in the folder: from the listing, which on Windows gives the sizes too.
    std::unordered_map<std::string, uintmax_t> there;
    const auto look = [&] {
        there.clear();
        for (fs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            std::error_code of;
            if (!it->is_regular_file(of) || of) continue;
            const auto name = it->path().lexically_relative(dir).generic_u8string();
            const uintmax_t size = it->file_size(of);
            if (!of) there[std::string(name.begin(), name.end())] = size;
        }
        size_t hashes = 0;
        for (const LibraryPack& pack : libraryPacks()) {
            hashes += std::string(pack.hash).size();
            for (size_t i = 0; i < pack.count; i++) {
                const auto at = there.find(pack.names[i]);
                if (at == there.end() || at->second != pack.ends[i] - (i == 0 ? 0 : pack.ends[i - 1])) return false;
            }
        }
        const auto mark = there.find(".whole");
        return mark != there.end() && mark->second == hashes;
    };
    if (look()) return true;
#ifdef _WIN32
    const unsigned long pid = GetCurrentProcessId();
    // One process at a time here, the folder looked at again once it is this one's turn: a file put right is never put in place a
    // second time. Windows refuses a file to a reader for the moment another is moved onto it, and a program just past this, its
    // library read without that file, did not compile (about 1 start in 2,000 of twelve at once). Elsewhere a move onto a file is one step.
    struct Turn {
        HANDLE mutex;
        bool mine = false;
        explicit Turn(const std::wstring& name) : mutex(CreateMutexW(nullptr, FALSE, name.c_str())) {
            if (mutex == nullptr) return;
            const DWORD got = WaitForSingleObject(mutex, 60000);
            mine = got == WAIT_OBJECT_0 || got == WAIT_ABANDONED;
        }
        ~Turn() {
            if (mine) ReleaseMutex(mutex);
            if (mutex != nullptr) CloseHandle(mutex);
        }
    };
    const Turn turn(L"Local\\WinterWolf-libraries-" + std::to_wstring(std::hash<std::wstring>{}(dir.wstring())));
    if (look()) return true;
#else
    const unsigned long pid = static_cast<unsigned long>(getpid());
#endif
    const auto put = [&](const std::string& name, const char* data, size_t size) {
        const fs::path file = dir / fs::u8path(name);
        fs::path temporary = file;
        temporary += "." + std::to_string(pid) + ".tmp";
        std::error_code of;
        fs::create_directories(file.parent_path(), of);
        bool written = false;
        {
            std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
            out.write(data, static_cast<std::streamsize>(size));
            out.close();
            written = !out.fail();
        }
        // (Tried for a while, as the whole folder is: on Windows something reading the old one may hold it a moment.)
        for (int attempt = 0; written && attempt < 20; attempt++) {
            fs::rename(temporary, file, of);
            if (!of) return true;
            std::error_code asked;
            if (fs::file_size(file, asked) == size && !asked) break;  // another ww's, the same
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        fs::remove(temporary, of);
        std::error_code asked;
        return fs::file_size(file, asked) == size && !asked;
    };
    std::string hash;
    for (const LibraryPack& pack : libraryPacks()) {
        hash += pack.hash;
        size_t from = 0;
        for (size_t i = 0; i < pack.count; i++) {
            const size_t size = pack.ends[i] - from;
            const auto at = there.find(pack.names[i]);
            if ((at == there.end() || at->second != size) && !put(pack.names[i], reinterpret_cast<const char*>(pack.source + from), size)) {
                std::cerr << "ww: a file of its libraries is gone and cannot be written again: " << (dir / fs::u8path(pack.names[i])).string() << "\n";
                return false;
            }
            from = pack.ends[i];
        }
    }
    // Last, as it says that the others are there.
    const auto mark = there.find(".whole");
    return (mark != there.end() && mark->second == hash.size()) || put(".whole", hash.data(), hash.size());
}

// The libraries ww.exe carries, written out once into a folder of this machine's cache named by
// their hash (lib-<hash>), so that everything that reads a library's files (an import, a
// folder's files, a kept program's look at what it was made from) reads them there as it would
// any others. Written to a folder of this process's own and moved into place whole, so that two
// ww's starting at once never see half of one. Empty where there is no cache folder or it cannot
// be written; a folder of another hash, from another ww, is let go a month after it was made.
std::string builtInLibraries() {
    static const std::string folder = []() -> std::string {
        namespace fs = std::filesystem;
        std::error_code ec;
        const fs::path root = cacheRootFolder();
        if (root.empty() || kLibFileCount == 0) return {};
        // Named by the hash of all it holds: ff.exe's, with Frostfang's too, is not ww.exe's.
        std::string hash;
        for (const LibraryPack& pack : libraryPacks()) hash += pack.hash;
        const std::string name = "lib-" + (hash.size() > 64 ? hash.substr(0, 8) + hash.substr(64, 8) : hash.substr(0, 16));
        const fs::path dir = root / name;
        if (fs::exists(dir / ".whole", ec)) return dir.string();
        // There without it (it alone gone, or the folder half deleted): the rest put back where it is, as it could not be moved over.
        if (fs::exists(dir, ec) && mendLibraries(dir)) return dir.string();
#ifdef _WIN32
        const unsigned long pid = GetCurrentProcessId();
#else
        const unsigned long pid = static_cast<unsigned long>(getpid());
#endif
        const fs::path temporary = root / (name + "." + std::to_string(pid) + ".tmp");
        fs::remove_all(temporary, ec);
        fs::create_directories(temporary, ec);
        bool written = !ec && writeLibraryFiles(temporary);
        if (written) written = static_cast<bool>(std::ofstream(temporary / ".whole", std::ios::binary) << hash);
        // (Tried again for a while: on Windows a scanner looking at the files just written may
        // hold the folder a moment, and the move fails though nothing is wrong.)
        for (int attempt = 0; written && attempt < 40; ++attempt) {
            fs::rename(temporary, dir, ec);
            if (!ec || fs::exists(dir / ".whole")) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        if (!written || ec) {
            fs::remove_all(temporary, ec);
            if (!fs::exists(dir / ".whole", ec)) return {};  // another ww may have put the same in place meanwhile
        }
        // The folders other ww's wrote, of other hashes, a month old; and any left half written.
        const auto now = fs::file_time_type::clock::now();
        for (const fs::directory_entry& e : fs::directory_iterator(root, ec)) {
            const std::string entry = e.path().filename().string();
            if (entry.rfind("lib-", 0) != 0 || entry == name || !e.is_directory(ec)) continue;
            const bool half = entry.size() > 4 && entry.compare(entry.size() - 4, 4, ".tmp") == 0;
            const auto made = fs::last_write_time(half ? e.path() : e.path() / ".whole", ec);
            if (!ec && now - made <= (half ? std::chrono::hours(1) : std::chrono::hours(24 * 30))) continue;
            // Moved away whole before its files go, one after another: a ww of that hash may be using it (on Windows a file it
            // reads keeps the folder where it is, and it is left), and would take what is left of it as whole.
            fs::path going = e.path();
            if (!half) {
                going += "." + std::to_string(pid) + ".tmp";
                fs::rename(e.path(), going, ec);
                if (ec) continue;
            }
            fs::remove_all(going, ec);
        }
        return dir.string();
    }();
    return folder;
}

// The same folder, looked at once in this process, before anything is compiled from it, and what has gone from it put back; `again`:
// looked at now all the same (a translator about to be read from it, maybe long after). Not where a kept program starts, which reads
// nothing there.
std::string wholeLibraries(bool again) {
    static std::mutex one;
    static bool looked = false;
    const std::string folder = builtInLibraries();
    if (folder.empty()) return folder;
    std::lock_guard<std::mutex> hold(one);
    if (looked && !again) return folder;
    looked = true;
    if (!mendLibraries(folder)) return folder;
    // In use: not let go of by another ww as a month old (above).
    std::error_code ec;
    const std::filesystem::path mark = std::filesystem::path(folder) / ".whole";
    const auto now = std::filesystem::file_time_type::clock::now();
    if (const auto made = std::filesystem::last_write_time(mark, ec); !ec && now - made > std::chrono::hours(24)) std::filesystem::last_write_time(mark, now, ec);
    return folder;
}

// Where the libraries that come with WinterWolf, such as Jade, are looked for: a "lib" folder
// beside the executable first, where there is one, whose libraries take the place of those ww
// carries (a newer Jade without building ww again; `ww --version` says so); then those ww carries
// (builtInLibraries). Nowhere else, so that a folder someone else can write to is never searched.
static std::vector<std::string> libraryPathsWith(const std::string& inside) {
    std::filesystem::path exe = executablePath();
    std::vector<std::string> paths;
    std::error_code ec;
    if (!exe.empty() && std::filesystem::is_directory(exe.parent_path() / "lib", ec)) paths.push_back((exe.parent_path() / "lib").string());
    if (!inside.empty()) paths.push_back(inside);
    return paths;
}
// (To compile from: the folder whole.)
std::vector<std::string> libraryPaths() { return libraryPathsWith(wholeLibraries(false)); }

// Where imports look for libraries, as one line, for the cache: a kept program holds while it is
// the same (a lib folder put beside ww.exe, or taken away, makes it again).
static std::string librariesKey() {
    std::string key;
    for (const std::string& p : libraryPathsWith(builtInLibraries())) key += (key.empty() ? "" : "|") + p;
    return key;
}

bool stdinIsTerminal() {
#ifdef _WIN32
    return _isatty(_fileno(stdin)) != 0;
#else
    return isatty(fileno(stdin)) != 0;
#endif
}


#ifdef _WIN32
// Marks a Windows executable image as a windowed program, so that starting it opens no console.
bool makeWindowed(std::string& image) {
    if (image.size() < 0x40 || image[0] != 'M' || image[1] != 'Z') return false;
    uint32_t peOffset = 0;
    std::memcpy(&peOffset, image.data() + 0x3C, sizeof peOffset);
    const size_t subsystemAt = static_cast<size_t>(peOffset) + 4 + 20 + 68;  // signature, file header, into the optional header
    if (subsystemAt + 2 > image.size() || std::memcmp(image.data() + peOffset, "PE\0\0", 4) != 0) return false;
    image[subsystemAt] = 2;  // IMAGE_SUBSYSTEM_WINDOWS_GUI
    image[subsystemAt + 1] = 0;
    return true;
}

// The pictures of an .ico file in the form an executable stores them: each picture as a
// resource of its own, and a directory that lists them.
struct IconResources {
    std::string directory;
    std::vector<std::string> pictures;
};

// Takes an .ico file apart; false if `ico` is not one.
bool readIcon(const std::string& ico, IconResources& out) {
    auto u16 = [&](size_t at) {
        return static_cast<uint32_t>(static_cast<unsigned char>(ico[at])) |
               static_cast<uint32_t>(static_cast<unsigned char>(ico[at + 1])) << 8;
    };
    auto u32 = [&](size_t at) { return u16(at) | u16(at + 2) << 16; };

    // The file starts with a reserved zero, the type (1 for icons, 2 for cursors) and the
    // number of pictures, followed by a 16-byte entry for each picture.
    const size_t kHeader = 6, kEntry = 16;
    if (ico.size() < kHeader || u16(0) != 0 || u16(2) != 1) return false;
    const size_t count = u16(4);
    if (count == 0 || ico.size() < kHeader + count * kEntry) return false;

    out.directory.assign(ico, 0, kHeader);
    for (size_t i = 0; i < count; i++) {
        const size_t entry = kHeader + i * kEntry;
        const uint64_t size = u32(entry + 8), offset = u32(entry + 12);
        if (size == 0 || offset + size > ico.size()) return false;
        out.pictures.push_back(ico.substr(static_cast<size_t>(offset), static_cast<size_t>(size)));

        // An entry in an executable is the one from the file with the picture's position in
        // the file replaced by the number of its resource.
        const size_t id = i + 1;
        out.directory.append(ico, entry, 12);
        out.directory.push_back(static_cast<char>(id & 0xFF));
        out.directory.push_back(static_cast<char>(id >> 8));
    }
    return true;
}

// Stores the icon in the executable at `exe`, as the icon Windows shows for the file. This
// rewrites the file, so it has to happen before the compiled program is attached.
bool storeIcon(const std::filesystem::path& exe, const IconResources& icon) {
    HANDLE update = BeginUpdateResourceW(exe.c_str(), FALSE);
    if (update == nullptr) return false;

    const WORD language = MAKELANGID(LANG_ENGLISH, SUBLANG_ENGLISH_US);
    auto store = [&](const wchar_t* type, size_t id, const std::string& data) {
        return UpdateResourceW(update, type, MAKEINTRESOURCEW(id), language, const_cast<char*>(data.data()),
                               static_cast<DWORD>(data.size())) != 0;
    };
    const wchar_t* const pictureType = MAKEINTRESOURCEW(3);     // RT_ICON
    const wchar_t* const directoryType = MAKEINTRESOURCEW(14);  // RT_GROUP_ICON
    bool stored = store(directoryType, 1, icon.directory);
    for (size_t i = 0; stored && i < icon.pictures.size(); i++) stored = store(pictureType, i + 1, icon.pictures[i]);

    return EndUpdateResourceW(update, stored ? FALSE : TRUE) != 0 && stored;
}
#endif

// Loads `path` into `program`, compiling it unless it is already bytecode.
// Returns 0 on success, otherwise the exit code after reporting the problem.
// Runs `work`, adding the time it takes to `total`.
template <typename Work>
static bool timed(double& total, Work work) {
    const auto start = std::chrono::steady_clock::now();
    const bool result = work();
    total += std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    return result;
}

// A kept program, read as a bytecode file is; one that cannot be read counts as not kept.
static bool loadKept(VM& vm, std::string& bytecode, std::unique_ptr<Program>& owner) {
    auto kept = std::make_unique<Program>();
    try {
        // Its functions' bodies are read from it as they are first called: moved, not copied.
        readProgram(*kept, vm, std::make_shared<const std::string>(std::move(bytecode)), true);
    } catch (const std::exception&) {
        return false;
    }
    owner = std::move(kept);
    return true;
}

int loadProgram(const std::string& path, VM& vm, CompilerSession*& session, Program*& program,
                std::unique_ptr<CompilerSession>& sessionOwner, std::unique_ptr<Program>& programOwner) {
    std::string data;
    if (!readFile(path, data)) {
        std::cerr << "ww: cannot read '" << path << "'\n";
        return kExitNoInput;
    }

    try {
        if (looksLikeBytecode(data)) {
            programOwner = std::make_unique<Program>();
            readProgram(*programOwner, vm, data);
            program = programOwner.get();
            session = nullptr;
        } else if (std::string kept; !debugging && timed(compileTimes.cacheCheck, [&] { return cachedProgram(path, kept, builtInLibraries(), librariesKey()); }) &&
                                      timed(compileTimes.cacheRead, [&] { return loadKept(vm, kept, programOwner); })) {
            // Nothing it was made from has changed since it was kept: it starts at once (D145).
            program = programOwner.get();
            session = nullptr;
        }
        if (program != nullptr && session == nullptr && !looksLikeBytecode(data) && program->compiledFrom.empty() &&
            namesGlobal(*program, {"Compiler"}, true)) {
            // It compiles code into itself as it runs (Compiler.compile), which needs the compiler's
            // session that made it, and was kept without what it was compiled from: compiled from its
            // source again, the units kept put back. (Kept with it, below, it starts at once, and that
            // session is made again from it at its first Compiler.compile, as a built program's is:
            // a Lykos or Snippy script that names eval or new Function, lodash's 17,000 lines
            // 0.8 s to start where they were made again each time.)
            programOwner.reset();
            program = nullptr;
            compileTimes.cacheRead = 0;  // (WW_TIMES: not started from the program kept)
        }
        if (program == nullptr) {
            sessionOwner = std::make_unique<CompilerSession>(vm);
            sessionOwner->libraryPaths = libraryPaths();
            sessionOwner->compileFile(path);
            session = sessionOwner.get();
            program = &sessionOwner->program;
            const Program* made = program;
            // One that compiles code into itself is kept with what it was compiled from (above).
            if (namesGlobal(*made, {"Compiler"}, true)) session->keepSourcesIn(session->program);
            // (Not one compiled for the debugger, its own files compiled again for it.)
            if (!debugging) keepProgram(path, session->sourcesRead(), session->foldersRead(), [made] {
                std::ostringstream image;
                writeProgram(*made, image);
                return image.str();
            }, librariesKey());
        }
    } catch (const CompileError& e) {
        std::cerr << e.format() << "\n";
        return kExitCompileError;
    } catch (const std::runtime_error& e) {
        std::cerr << "ww: " << path << ": " << e.what() << "\n";
        return kExitCompileError;
    }
    return 0;
}

// `ww check`: compiles the file and what it imports, then checks their types (M6.5).
// Each problem is printed as a compile error is; nothing runs.
// With `explainFrozen`, each frozen() on a list as well: frozen where it is, or copied and why
// (the freeze-in-place plan, Q5).
int checkFile(const std::string& path, bool standardLibrary, bool explainFrozen) {
    std::string data;
    if (!readFile(path, data)) {
        std::cerr << "ww: cannot read '" << path << "'\n";
        return kExitNoInput;
    }
    VM vm;
    Checker checker;
    checker.reportStandardLibrary = standardLibrary;
    CompilerSession session(vm, &checker);
    session.stopAtTypeErrors = false;  // every one is listed below
    session.libraryPaths = libraryPaths();
    try {
        session.compileFile(path);
    } catch (const CompileError& e) {
        std::cerr << e.format() << "\n";
        return kExitCompileError;
    }
    checker.run();
    for (const CheckDiagnostic& d : checker.diagnostics)
        std::cout << d.file << ":" << d.line << ":" << d.col << ": error: " << d.message << "\n";
    if (explainFrozen) {
        std::vector<FrozenVerdict> verdicts;
        for (const FrozenVerdict& v : checker.frozenVerdicts())
            if (!v.standardLibrary || standardLibrary) verdicts.push_back(v);
        std::sort(verdicts.begin(), verdicts.end(), [](const FrozenVerdict& a, const FrozenVerdict& b) {
            return std::tie(a.file, a.line, a.col) < std::tie(b.file, b.line, b.col);
        });
        for (const FrozenVerdict& v : verdicts)
            std::cout << v.file << ":" << v.line << ":" << v.col << ": frozen() "
                      << (v.here ? "freezes the " + v.what + " where it is" : "copies the " + v.what + ": " + v.why) << "\n";
    }
    return checker.diagnostics.empty() ? 0 : kExitCompileError;
}

// With WW_TIMES set: how long the program took to be ready to run, and its parts (D145).
static void showTimes(const char* what) {
    if (std::getenv("WW_TIMES") == nullptr) return;
    const double ready = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - executableStarted).count();
#ifdef _WIN32
    // From when the system made the process, its loading included: the start a user waits for.
    FILETIME created, exited, kernel, user, now;
    if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)) {
        GetSystemTimePreciseAsFileTime(&now);
        auto ticks = [](const FILETIME& t) { return (static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime; };
        std::fprintf(stderr, "ww: %s %.1f ms after the process was made\n", what, (ticks(now) - ticks(created)) / 10000.0);
    }
#endif
    if (compileTimes.cacheRead > 0)
        std::fprintf(stderr, "ww: %s %.1f ms after ww.exe started its work, from the program kept: its files looked at %.1f, "
                     "it read in %.1f\n", what, ready, compileTimes.cacheCheck, compileTimes.cacheRead);
    else
        std::fprintf(stderr, "ww: %s %.1f ms after ww.exe started its work: parsing %.1f, checking %.1f, compiling %.1f "
                     "(units put back %d, compiled %d; the standard library %s)\n",
                     what, ready, compileTimes.parse, compileTimes.check, compileTimes.compile, compileTimes.unitsReused,
                     compileTimes.unitsCompiled, compileTimes.preludeAttached ? "attached" : "compiled");
    if (compileTimes.cacheRead <= 0)
        std::fprintf(stderr, "ww: and besides: the kept program looked at %.1f, the kept units read %.1f, loading %.1f; "
                     "of compiling, putting back %.1f\n",
                     compileTimes.cacheCheck, compileTimes.unitsRead, compileTimes.load, compileTimes.putBack);
}

int runFile(const std::string& path, std::vector<std::string> scriptArgs) {
    VM vm;
    vm.scriptArgs = std::move(scriptArgs);

    CompilerSession* session = nullptr;
    Program* program = nullptr;
    std::unique_ptr<CompilerSession> sessionOwner;
    std::unique_ptr<Program> programOwner;
    if (int failed = loadProgram(path, vm, session, program, sessionOwner, programOwner)) return failed;
    if (!program->resourcesPacked) vm.resourceFolder = pathText(std::filesystem::absolute(path).parent_path() / "resources");

    {
        const auto loading = std::chrono::steady_clock::now();
        vm.load(*program);
        compileTimes.load = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - loading).count();
    }
    vm.liveSession = session;
    showTimes("ready to run");
    // WW_TIMES=compile stops here: the budgets are timed on programs that are not run.
    if (const char* times = std::getenv("WW_TIMES"); times != nullptr && std::strcmp(times, "compile") == 0) {
        // What is kept is written as a program runs; here, with nothing to run, it is waited for.
        const auto waited = std::chrono::steady_clock::now();
        finishKeeping();
        std::fprintf(stderr, "ww: waited %.1f ms for the cache to be written\n",
                     std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - waited).count());
        return 0;
    }
    setSelfCommand({executablePath().string(), std::filesystem::absolute(path).string()});
    const int code = runProgram(vm, *program, program->entry);
    stopNativeBuilds();  // (now, before anything waits for one: ~VM does)
    finishKeeping();
    // The process ends as this returns: the program, the compiler's session and the VM's objects
    // are left to it rather than freed a piece at a time, which took 3 to 5 ms of every run (the
    // Snippy speed plan, part 1). Not under the address sanitizer, which would count them lost.
    bool sanitized = false;
#if defined(__SANITIZE_ADDRESS__)
    sanitized = true;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
    sanitized = true;
#endif
#endif
    if (!sanitized) {
        vm.leftAsTheProcessEnds = true;
        (void)programOwner.release();
        (void)sessionOwner.release();
    } else {
        stopNativeBuilds();  // before the program is freed, as where one built ends (run.cpp, runBundled)
    }
    return code;
}

int buildFile(const std::string& path, std::string outPath, bool asExecutable, bool windowed,
              const std::string& iconPath) {
    std::string data;
    if (!readFile(path, data)) {
        std::cerr << "ww: cannot read '" << path << "'\n";
        return kExitNoInput;
    }
    if (looksLikeBytecode(data)) {
        std::cerr << "ww: '" << path << "' is already a bytecode file\n";
        return kExitUsage;
    }

#ifdef _WIN32
    IconResources icon;
    if (!iconPath.empty()) {
        std::string ico;
        if (!readBytes(iconPath, ico)) {
            std::cerr << "ww: cannot read '" << iconPath << "'\n";
            return kExitNoInput;
        }
        if (!readIcon(ico, icon)) {
            std::cerr << "ww: '" << iconPath << "' is not an icon file; --icon takes an .ico file\n";
            return kExitUsage;
        }
    }
#else
    if (!iconPath.empty()) {
        std::cerr << "ww: --icon is only available on Windows\n";
        return kExitUsage;
    }
#endif

#ifdef _WIN32
    const char* executableExtension = ".exe";
#else
    const char* executableExtension = "";
#endif
    if (outPath.empty())
        outPath = std::filesystem::path(path).replace_extension(asExecutable ? executableExtension : ".wwc").string();
    if (asExecutable && std::filesystem::path(outPath) == std::filesystem::path(path)) outPath += ".out";

    VM vm;
    CompilerSession session(vm);
    // The cache's writer waited for before this returns, starting nothing more (the session's own
    // units are not kept: what the build leaves out goes from them). Snippy's translator, compiled
    // fresh as a .py file is built, sets the writer going; its thread, still to be joined as the
    // process ended, was std::terminate (0xC0000409, `ww build app.py` with nothing kept yet,
    // 2026-11-25).
    struct WriterDone {
        ~WriterDone() { waitForKeeping(); }
    } writerDone;
    session.libraryPaths = libraryPaths();
    try {
        session.compileFile(path);
    } catch (const CompileError& e) {
        std::cerr << e.format() << "\n";
        return kExitCompileError;
    }
    showTimes("compiled");

    // The data files of the folder `resources` beside the main file, packed into the program
    // (Program.resource): every file under it, by its path in it, sorted; none where there is no
    // such folder, and the program then reads none from the disk either.
    session.program.resourcesPacked = true;
    if (const std::filesystem::path folder = std::filesystem::absolute(path).parent_path() / "resources"; std::filesystem::is_directory(folder)) {
        std::error_code error;
        std::filesystem::recursive_directory_iterator walk(folder, error), end;
        for (; !error && walk != end; walk.increment(error)) {
            if (!walk->is_regular_file()) continue;
            Program::Resource resource;
            resource.name = pathText(walk->path().lexically_relative(folder));
            std::replace(resource.name.begin(), resource.name.end(), '\\', '/');
            if (!readBytes(walk->path().string(), resource.data) || resource.data.size() > 0xFFFFFFFFu) {
                std::cerr << "ww: cannot read '" << pathText(walk->path()) << "' to pack it"
                          << (resource.data.size() > 0xFFFFFFFFu ? ": a data file is at most 4 GB" : "") << "\n";
                return kExitNoInput;
            }
            session.program.resources.push_back(std::move(resource));
        }
        if (error) {
            std::cerr << "ww: cannot read the folder '" << pathText(folder) << "': " << error.message() << "\n";
            return kExitNoInput;
        }
        std::sort(session.program.resources.begin(), session.program.resources.end(),
                  [](const Program::Resource& a, const Program::Resource& b) { return a.name < b.name; });
    }

    // A program that compiles code into itself as it runs (Compiler.compile) carries what it was
    // compiled from, for the compiler's view of it to be made again, and keeps all of itself:
    // that code may name anything.
    const bool compilesItself = namesGlobal(session.program, {"Compiler"}, true);
    if (compilesItself) {
        session.keepSourcesIn(session.program);
    } else {
        // What the program can never reach is left out of it (M6.5 part 5).
        const LeftOut leftOut = leaveOutUnreachable(session.program, VM::globalsFoundByName(), vm.membersFoundByName());
        if (std::getenv("WW_TIMES") != nullptr)
            std::cerr << "ww: left out " << leftOut.declarations << " declarations; the modules' own code "
                      << leftOut.codeBefore << " bytes, now " << leftOut.codeAfter << "\n";
    }

    if (!asExecutable) {
        std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
        if (out) writeProgram(session.program, out);
        out.flush();
        if (!out) {
            std::cerr << "ww: cannot write '" << outPath << "'\n";
            return kExitCannotWrite;
        }
        return 0;
    }

    // A program of its own: this executable, with the compiled program attached.
    std::ostringstream compiled;
    writeProgram(session.program, compiled);
    std::string bytecode = compiled.str();

    std::string image;
    if (!readBytes(executablePath(), image)) {
        std::cerr << "ww: cannot read the ww executable to build from\n";
        return kExitCannotWrite;
    }
    int64_t existing = bundledProgramSize(image);
    if (existing >= 0) image.resize(image.size() - kBundleTrailer - static_cast<size_t>(existing));
    // What a built program never needs is left out of it: the compiler side and the standard
    // library's source, and Jade's window with the text engine when nothing left in the program
    // names them (M6.5 part 5, D161). A program that compiles scripts as it runs (Script) keeps
    // all of it, and the compiled standard library its scripts are compiled against (the
    // scripting plan, part 1): a script may use anything.
    const bool scripts = namesGlobal(session.program, {"__script"}) || compilesItself;
    if (!scripts) stripPrelude(image);  // the program carries its own compiled copy of what it uses
    std::vector<std::string> unneeded;
    if (!scripts) unneeded = {".wwc", ".wws"};
    // Frostfang's C++ draws through Jade's (src/frostfang/draw.cpp), so a program that keeps it keeps
    // Jade's too (cmake/leave_out.cpp lets .wwq use .wwt alone).
    if (!scripts && !namesGlobal(session.program, {"__jade", "__text", "__frostfang"})) unneeded.push_back(".wwt");
    // Tensor's code, WebP's, Crypto's and the names of characters, the same way.
    if (!scripts && !namesGlobal(session.program, {"__tensor"})) unneeded.push_back(".wwm");
    if (!scripts && !namesGlobal(session.program, {"__webp"})) unneeded.push_back(".wwp");
    if (!scripts && !namesGlobal(session.program, {"__crypto"})) unneeded.push_back(".wwy");
    // Frostfang's C++, in a program ff builds (plans/frostfang-plan.html, part F0); ww.exe has none.
    if (!scripts && !namesGlobal(session.program, {"__frostfang"})) unneeded.push_back(".wwq");
    // Its sound (jadegate-plan.html, part E6), a part of its own: a game that plays none is without it.
    if (!scripts && !namesGlobal(session.program, {"__ffsound"})) unneeded.push_back(".wwa");
    // Its serving to browsers (plans/browser-plan.html, part W1): ff serve runs a game from its source, so
    // no program built keeps it.
    unneeded.push_back(".wwr");
    if (!scripts && !namesGlobal(session.program, {"charNamed", "unicodeNamedSequence"}) && !usesText(session.program, "unicodeName"))
        unneeded.push_back(".wwn");
    // ForeignCallback's slots: none where the program makes no callback, else the first 256, and
    // the rest its own code asks for with ForeignCallback.slots = 512 (or 1024), which ww run
    // obeys the same way (the projects-needs plan, question 11).
    if (!scripts) {
        const int slots = namesGlobal(session.program, {"__foreignCallbacks"}) ? std::max(256, foreignCallbackSlotsAsked(session.program)) : 0;
        if (slots < 1024) unneeded.push_back(".wwh");
        if (slots < 512) unneeded.push_back(".wwg");
        if (slots < 256) unneeded.push_back(".wwf");
    }
    if (const std::string inside = startupCodeIn(unneeded); !inside.empty()) {
        std::cerr << "ww: internal error: " << inside << "\n";
        return kExitCannotWrite;
    }
    if (!leaveOutSections(image, unneeded)) {
        std::cerr << "ww: cannot make a program from this executable (its file is not as expected)\n";
        return kExitCannotWrite;
    }

    if (windowed) {
#ifdef _WIN32
        if (!makeWindowed(image)) {
            std::cerr << "ww: cannot make a windowed program from this executable\n";
            return kExitCannotWrite;
        }
#endif
    }

    char sizeBytes[8];
    for (int i = 0; i < 8; i++) sizeBytes[i] = static_cast<char>((static_cast<uint64_t>(bytecode.size()) >> (8 * i)) & 0xFF);

    auto writeRuntime = [&] {
        std::ofstream out(outPath, std::ios::binary | std::ios::trunc);
        out.write(image.data(), static_cast<std::streamsize>(image.size()));
        out.flush();
        return static_cast<bool>(out);
    };
    if (!writeRuntime()) {
        std::cerr << "ww: cannot write '" << outPath << "' (is that program still running?)\n";
        return kExitCannotWrite;
    }

#ifdef _WIN32
    if (!iconPath.empty()) {
        // A virus scanner looking at the file just written can make this fail for a moment,
        // so it is tried a few times, each time on a fresh copy.
        bool stored = storeIcon(outPath, icon);
        for (int attempt = 0; !stored && attempt < 5; attempt++) {
            Sleep(200);
            stored = writeRuntime() && storeIcon(outPath, icon);
        }
        if (!stored) {
            std::error_code ignored;
            std::filesystem::remove(outPath, ignored);
            std::cerr << "ww: cannot put the icon into '" << outPath << "'\n";
            return kExitCannotWrite;
        }
    }
#endif

    std::ofstream out(outPath, std::ios::binary | std::ios::app);
    out.write(bytecode.data(), static_cast<std::streamsize>(bytecode.size()));
    out.write(sizeBytes, sizeof sizeBytes);
    out.write(kBundleMarker, sizeof kBundleMarker);
    out.flush();
    if (!out) {
        std::error_code ignored;
        std::filesystem::remove(outPath, ignored);
        std::cerr << "ww: cannot write '" << outPath << "'\n";
        return kExitCannotWrite;
    }
    out.close();

#ifndef _WIN32
    std::error_code ec;
    std::filesystem::permissions(outPath, std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec |
                                              std::filesystem::perms::others_exec, std::filesystem::perm_options::add, ec);
#endif
    return 0;
}

int disassembleFile(const std::string& path) {
    VM vm;
    CompilerSession* session = nullptr;
    Program* program = nullptr;
    std::unique_ptr<CompilerSession> sessionOwner;
    std::unique_ptr<Program> programOwner;
    if (int failed = loadProgram(path, vm, session, program, sessionOwner, programOwner)) return failed;

    disassemble(*program, std::cout);
    finishKeeping();  // the cache, if it is being written, before the program ends
    return 0;
}

bool isBlank(const std::string& s) { return s.find_first_not_of(" \t\r\n") == std::string::npos; }

int shell() {
    VM vm;
    CompilerSession session(vm);
    session.libraryPaths = libraryPaths();
    bool interactive = stdinIsTerminal();
    if (interactive) std::cout << "WinterWolf " WW_VERSION " - type .exit to quit\n";

    std::string buffer;
    for (;;) {
        if (interactive) std::cout << (buffer.empty() ? "> " : ". ") << std::flush;

        std::string line;
        if (!std::getline(std::cin, line)) break;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);  // byte order mark from a pipe
        if (buffer.empty() && (line == ".exit" || line == ".quit")) break;

        buffer += line;
        buffer += '\n';
        if (isBlank(buffer)) {
            buffer.clear();
            continue;
        }

        int module;
        try {
            module = session.compileSource(buffer, "<shell>", ".", true);
        } catch (const CompileError& e) {
            // Input that merely stops too early continues on the next line; a blank line gives up.
            if (e.atEof && !isBlank(line)) continue;
            std::cerr << e.format() << "\n";
            buffer.clear();
            continue;
        }
        buffer.clear();

        vm.load(session.program);
        try {
            Value result = vm.runModule(module);
            if (!result.isNull()) std::cout << vm.repr(result) << "\n";
            vm.runEventLoop(false, 50);  // whatever has been posted and is ready, without waiting
        } catch (WwThrow& thrown) {
            reportUncaught(vm, thrown);
        } catch (const WwExit& exit) {
            return exit.code;
        }
        std::cout.flush();
    }
    return 0;
}

// ---- ww test (D153) ----
//
// Each file is compiled and run as a program of its own; then its functions written @Test are
// called, each with those written @BeforeTest before it and @AfterTest after it, and those
// written @BeforeAll and @AfterAll before and after them all. A class with methods written
// @Test is made anew for each of them, with no arguments, and its own such methods run on it;
// its static @BeforeAll and @AfterAll methods run once. A test passes unless it throws.
//
// Each test, with what runs around it, runs in a sandbox of its own (M6.6.2), made empty for
// it; @BeforeAll and @AfterAll run in one of the file's. @RealHost on a test or a class runs it
// on the real system instead, and @Sandboxed says what its sandbox is to be like. The file's own
// code runs on the real system, as a program's does.

const Annotation* annotationNamed(const Annotations& written, const char* name) {
    for (const Annotation& a : written)
        if (a.name == name) return &a;
    return nullptr;
}

// The functions of a file's top level, or the methods of a class, that ww test runs.
struct TestGroup {
    const ClassStmt* cls = nullptr;
    std::vector<const FunctionDecl*> tests, beforeTest, afterTest, beforeAll, afterAll;
    bool any() const { return !tests.empty(); }
    void note(const FunctionDecl& fn) {
        if (annotationNamed(fn.annotations, "Test")) tests.push_back(&fn);
        if (annotationNamed(fn.annotations, "BeforeTest")) beforeTest.push_back(&fn);
        if (annotationNamed(fn.annotations, "AfterTest")) afterTest.push_back(&fn);
        if (annotationNamed(fn.annotations, "BeforeAll")) beforeAll.push_back(&fn);
        if (annotationNamed(fn.annotations, "AfterAll")) afterAll.push_back(&fn);
    }
};

class TestRun {
public:
    TestRun(VM& vm, CompilerSession& session, Checker& checker, const std::string& path)
        : vm_(vm), session_(session), checker_(checker), path_(path) {}
    int passed = 0, failed = 0;

    void run(int entry) {
        const std::vector<StmtPtr>* statements = session_.statementsOf(path_);
        if (statements == nullptr) return;
        TestGroup top;
        std::vector<TestGroup> classes;
        for (const StmtPtr& s : *statements) {
            if (s->kind == StmtKind::Function) top.note(*static_cast<const FunctionStmt&>(*s).fn);
            if (s->kind != StmtKind::Class) continue;
            TestGroup group;
            group.cls = static_cast<const ClassStmt*>(s.get());
            for (const auto& method : group.cls->methods) group.note(*method);
            if (group.any()) classes.push_back(std::move(group));
        }
        std::cout << path_ << "\n";
        try {
            vm_.runModule(entry);
        } catch (WwThrow& thrown) {
            std::cout << "  FAIL  the file's own code, before its tests\n" << describe(thrown);
            failed++;
            return;
        }
        // What runs around the tests, in the file's sandbox.
        Value fileBox;
        std::string failure;
        if (!enter(HostChoice(), fileBox, failure)) {
            std::cout << "  FAIL  the file's sandbox\n" << failure;
            failed++;
            return;
        }
        TempRoot keepFileBox(vm_, fileBox);
        if (all(top.beforeAll, Value::null(), "@BeforeAll")) {
            for (const FunctionDecl* test : top.tests) one(top, *test, Value::null(), nullptr);
            for (TestGroup& group : classes) {
                const Value cls = vm_.globalAt(session_.globalOf(path_, group.cls->name));
                TempRoot keep(vm_, cls);
                // A class written @RealHost has its own run on the real system too.
                const bool real = annotationNamed(group.cls->annotations, "RealHost") != nullptr;
                Value classBox;
                if (real) enter(choiceOf(group.cls->annotations, nullptr), classBox, failure);
                if (all(group.beforeAll, cls, "@BeforeAll")) {
                    for (const FunctionDecl* test : group.tests) one(group, *test, cls, &top);
                    all(group.afterAll, cls, "@AfterAll");
                }
                if (real) leave(classBox);
            }
            all(top.afterAll, Value::null(), "@AfterAll");
        }
        leave(fileBox);
    }

private:
    VM& vm_;
    CompilerSession& session_;
    Checker& checker_;
    std::string path_;

    // What a test that failed threw, and where.
    std::string describe(WwThrow& thrown) {
        std::string text;
        try {
            text = vm_.stringify(thrown.value);
        } catch (const WwThrow&) {
            text = "an exception whose toString() failed";
        }
        // Where in the program: the standard library's own lines, as assertEquals's, left out.
        std::string out = "        " + text + "\n";
        int shown = 0;
        for (const std::string& line : thrown.trace)
            if (line.find("(<std>:") == std::string::npos && shown++ < 6) out += "          " + line + "\n";
        return out;
    }

    // The function or method itself: a global, or the member of the object or class.
    Value callee(const FunctionDecl& fn, Value on) {
        if (on.isNull()) return vm_.globalAt(session_.globalOf(path_, fn.name));
        return vm_.memberGet(on, vm_.intern(fn.name));
    }

    // Calls one, stopped at a safe point once `timeout` ms have passed; false, and what it
    // threw in `failure`, where it throws.
    bool call(Value fn, const std::vector<Value>& args, int64_t timeout, std::string& failure) {
        std::mutex mutex;
        std::condition_variable wake;
        bool done = false;
        std::thread watch;
        if (timeout > 0) vm_.armTimeLimit(timeout);
        if (timeout > 0)
            watch = std::thread([&] {
                std::unique_lock<std::mutex> hold(mutex);
                if (!wake.wait_for(hold, std::chrono::milliseconds(timeout), [&] { return done; })) vm_.timeLimitPassed(timeout);
            });
        bool ok = true;
        try {
            TempRoot keep(vm_, fn);
            vm_.call(fn, static_cast<int>(args.size()), args.data());
        } catch (WwThrow& thrown) {
            failure = describe(thrown);
            ok = false;
        } catch (const WwExit& exit) {
            failure = "        exit(" + std::to_string(exit.code) + ") was called\n";
            ok = false;
        }
        if (watch.joinable()) {
            {
                std::lock_guard<std::mutex> hold(mutex);
                done = true;
            }
            wake.notify_all();
            watch.join();
        }
        vm_.clearTimeLimit();
        return ok;
    }

    // Where a test runs (M6.6.2): the test's own @RealHost or @Sandboxed, else its class's;
    // without either, a sandbox of Linux's paths and the system's fonts.
    struct HostChoice {
        bool real = false;
        bool windows = false;
        std::string fontsFrom;  // a folder of fonts, relative to the test's file
    };

    HostChoice choiceOf(const Annotations& onTest, const ClassStmt* cls) {
        HostChoice choice;
        for (const Annotations* written : {&onTest, cls != nullptr ? &cls->annotations : nullptr}) {
            if (written == nullptr) continue;
            if (annotationNamed(*written, "RealHost") != nullptr) {
                choice.real = true;
                return choice;
            }
            const Annotation* asked = annotationNamed(*written, "Sandboxed");
            if (asked == nullptr) continue;
            const auto& call = static_cast<const CallExpr&>(*asked->call);
            for (size_t i = 0; i < call.args.size(); i++) {
                const std::string name = i < call.names.size() && !call.names[i].empty() ? call.names[i] : (i == 0 ? "paths" : "fontsFrom");
                const Expr& arg = *call.args[i];
                ConstValue value;
                if (name == "paths" && arg.kind == ExprKind::Member) choice.windows = static_cast<const MemberExpr&>(arg).name == "windows";
                if (name == "fontsFrom" && checker_.folded(arg, value) && value.kind == ConstValue::String && !value.s.empty()) {
                    std::filesystem::path folder(std::u8string(value.s.begin(), value.s.end()));
                    if (folder.is_relative()) folder = std::filesystem::path(std::u8string(path_.begin(), path_.end())).parent_path() / folder;
                    const std::u8string text = folder.lexically_normal().u8string();
                    choice.fontsFrom.assign(text.begin(), text.end());
                }
            }
            return choice;
        }
        return choice;
    }

    // Enters where a test, or what runs around tests, runs: a new sandbox, given in `box`, or
    // the real system, with null there. False, with `failure`, where the sandbox cannot be made.
    bool enter(const HostChoice& choice, Value& box, std::string& failure) {
        box = Value::null();
        if (choice.real) {
            vm_.enterHost(vm_.host);
            return true;
        }
        const Value start = vm_.globalAt(session_.globalOf(path_, "__startTestSandbox"));
        Value args[2] = {Value::boolean(choice.windows), choice.fontsFrom.empty() ? Value::null() : vm_.str(choice.fontsFrom)};
        TempRoot keep(vm_, args[1]);
        try {
            box = vm_.call(start, 2, args);
        } catch (WwThrow& thrown) {
            failure = describe(thrown);
            return false;
        }
        return true;
    }

    // Leaves what enter entered, which ends a sandbox.
    void leave(Value box) {
        if (box.isNull()) {
            vm_.leaveHost();
            return;
        }
        TempRoot keep(vm_, box);
        try {
            vm_.call(vm_.globalAt(session_.globalOf(path_, "__endTestSandbox")), 1, &box);
        } catch (WwThrow&) {
        }
    }

    // The functions run around tests; false where one fails, which is reported.
    bool all(const std::vector<const FunctionDecl*>& fns, Value on, const char* what) {
        for (const FunctionDecl* fn : fns) {
            std::string failure;
            if (!call(callee(*fn, on), {}, 0, failure)) {
                std::cout << "  FAIL  " << what << " " << fn->name << "\n" << failure;
                failed++;
                return false;
            }
        }
        return true;
    }

    // A test's @Timeout, in milliseconds, at least 1: `@Timeout(2.seconds)` (G52). 0 for none.
    int64_t timeoutOf(const FunctionDecl& test) {
        const Annotation* limit = annotationNamed(test.annotations, "Timeout");
        if (limit == nullptr) return 0;
        const auto& call = static_cast<const CallExpr&>(*limit->call);
        if (call.args.empty() || call.args[0]->kind != ExprKind::Member) return 0;
        const auto& written = static_cast<const MemberExpr&>(*call.args[0]);
        const int64_t unit = durationUnit(written.name);
        ConstValue amount;
        const Expr& object = *written.object;
        double count = 0;
        if (object.kind == ExprKind::Literal && static_cast<const LiteralExpr&>(object).type == LiteralExpr::Type::Int) count = static_cast<double>(static_cast<const LiteralExpr&>(object).intValue);
        else if (object.kind == ExprKind::Literal && static_cast<const LiteralExpr&>(object).type == LiteralExpr::Type::Float) count = static_cast<const LiteralExpr&>(object).floatValue;
        else if (checker_.folded(object, amount) && amount.kind == ConstValue::Int) count = static_cast<double>(amount.i);
        else if (checker_.folded(object, amount) && amount.kind == ConstValue::Float) count = amount.d;
        if (unit == 0 || count <= 0) return 0;
        return std::max<int64_t>(1, static_cast<int64_t>(count * static_cast<double>(unit) / 1e6 + 0.5));
    }

    // One test, with what runs around it: the file's @BeforeTest functions, then for a test of
    // a class an object of it and its own, and after it the same the other way round.
    void one(const TestGroup& group, const FunctionDecl& test, Value cls, const TestGroup* top) {
        std::string failure;
        std::vector<std::filesystem::path> made;
        std::vector<Value> args;
        const HostChoice choice = choiceOf(test.annotations, group.cls);
        Value box;
        bool ok = enter(choice, box, failure);
        const bool entered = ok;
        TempRoot keepBox(vm_, box);
        for (size_t i = 0; ok && i < test.params.size(); i++) {
            if (i >= test.paramAnnotations.size() || annotationNamed(test.paramAnnotations[i], "TempDir") == nullptr) {
                failure = "        a test takes no parameters but those written @TempDir\n";
                ok = false;
                break;
            }
            if (!choice.real) {
                // In the sandbox: a directory of its own there, which goes with it.
                try {
                    args.push_back(vm_.call(vm_.globalAt(session_.globalOf(path_, "__testTempDir")), 0, nullptr));
                } catch (WwThrow& thrown) {
                    failure = describe(thrown);
                    ok = false;
                }
                continue;
            }
            std::error_code ec;
            std::filesystem::path dir = std::filesystem::temp_directory_path(ec) /
                                        ("ww-test-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "-" + std::to_string(i));
            std::filesystem::create_directories(dir, ec);
            made.push_back(dir);
            const Value text = vm_.str(dir.string());
            TempRoot keepText(vm_, text);
            const Value pathClass = vm_.globalAt(session_.globalOf(path_, "FilePath"));
            try {
                args.push_back(vm_.call(pathClass, 1, &text));
            } catch (WwThrow& thrown) {
                failure = describe(thrown);
                ok = false;
            }
        }
        std::vector<std::unique_ptr<TempRoot>> keepArgs;
        for (const Value& arg : args) keepArgs.push_back(std::make_unique<TempRoot>(vm_, arg));

        Value object = Value::null();
        auto around = [&](const std::vector<const FunctionDecl*>& fns, Value on) {
            for (const FunctionDecl* fn : fns) {
                if (!ok) return;
                ok = call(callee(*fn, on), {}, 0, failure);
            }
        };
        if (ok && top != nullptr) around(top->beforeTest, Value::null());
        if (ok && group.cls != nullptr) {
            try {
                object = vm_.call(cls, 0, nullptr);
            } catch (WwThrow& thrown) {
                failure = describe(thrown);
                ok = false;
            }
        }
        TempRoot keepObject(vm_, object);
        if (ok) around(group.beforeTest, object);
        if (ok) ok = call(callee(test, object), args, timeoutOf(test), failure);
        // What comes after runs even where the test failed, as long as it began.
        std::string after;
        bool afterOk = true;
        for (const FunctionDecl* fn : group.afterTest)
            if (afterOk) afterOk = call(callee(*fn, object), {}, 0, after);
        if (top != nullptr)
            for (const FunctionDecl* fn : top->afterTest)
                if (afterOk) afterOk = call(callee(*fn, Value::null()), {}, 0, after);
        if (ok && !afterOk) {
            ok = false;
            failure = after;
        }
        if (entered) leave(box);
        for (const std::filesystem::path& dir : made) {
            std::error_code ec;
            std::filesystem::remove_all(dir, ec);
        }
        const std::string name = group.cls != nullptr ? group.cls->name + "." + test.name : test.name;
        if (ok) {
            passed++;
            std::cout << "  ok    " << name << "\n";
        } else {
            failed++;
            std::cout << "  FAIL  " << name << "\n" << failure;
        }
    }
};

// The files `ww test` is given, and those in the folders it is given whose text has @Test.
std::vector<std::string> testFiles(std::vector<std::string> given) {
    if (given.empty()) given.push_back(".");
    std::vector<std::string> files;
    for (const std::string& path : given) {
        std::error_code ec;
        if (!std::filesystem::is_directory(path, ec)) {
            files.push_back(path);
            continue;
        }
        std::vector<std::string> found;
        for (auto it = std::filesystem::recursive_directory_iterator(path, ec); !ec && it != std::filesystem::recursive_directory_iterator(); it.increment(ec)) {
            if (!it->is_regular_file(ec) || it->path().extension() != ".ww") continue;
            std::string text;
            if (readFile(it->path().string(), text) && text.find("@Test") != std::string::npos) found.push_back(it->path().string());
        }
        std::sort(found.begin(), found.end());
        files.insert(files.end(), found.begin(), found.end());
    }
    return files;
}

int testFilesCommand(const std::vector<std::string>& given) {
    int passed = 0, failed = 0, broken = 0;
    auto counts = [&] {
        std::cout << passed + failed << (passed + failed == 1 ? " test: " : " tests: ") << passed << " passed, " << failed << " failed";
        if (broken > 0) std::cout << "; " << broken << (broken == 1 ? " file" : " files") << " could not be compiled";
        std::cout << "\n";
        return failed == 0 && broken == 0 ? 0 : 1;
    };
    const std::vector<std::string> files = testFiles(given);
    // ww itself, for a test that starts another program (@RealHost).
    setSelfCommand({executablePath().string()});
    for (const std::string& path : files) {
        std::string data;
        if (!readFile(path, data)) {
            std::cerr << "ww: cannot read '" << path << "'\n";
            broken++;
            continue;
        }
        VM vm;
        Checker checker;
        CompilerSession session(vm, &checker);
        session.libraryPaths = libraryPaths();
        int entry;
        try {
            entry = session.compileFile(path);
        } catch (const CompileError& e) {
            std::cerr << e.format() << "\n";
            broken++;
            continue;
        }
        vm.load(session.program);
        vm.liveSession = &session;  // Compiler.compile, as in a run from source
        // A worker a test starts loads its own copy of the program from these bytes, as in a run.
        vm.programImage = [image = std::make_shared<ProgramImage>(vm)](int entry) { return image->of(entry); };
        TestRun run(vm, session, checker, path);
        try {
            run.run(entry);
        } catch (const WwExit& exit) {
            std::cout << "  FAIL  exit(" << exit.code << ") was called\n";
            run.failed++;
        }
        passed += run.passed;
        failed += run.failed;
        finishKeeping();
        // One told to stop by the last test (a ScriptVM's, a worker's) may be ending still: it was
        // taken for one left running, and the files after this one were not tested (2026-12-23).
        const auto patience = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (vm.threadsAlive() && std::chrono::steady_clock::now() < patience) {
            LockReleased released(vm);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (vm.threadsAlive()) {
            // A thread a test left running cannot have its VM taken apart under it: the run ends
            // here, as a program's does (runProgram).
            const bool more = &path != &files.back();
            if (more) std::cout << "  a thread is still running: the files after this one are not tested\n";
            const int code = counts();
            profile::finish();
            std::cout.flush();
            std::cerr.flush();
            std::_Exit(more ? 1 : code);
        }
    }
    return counts();
}

int dispatch(const std::vector<std::string>& given) {
    // `ww --interpret ...`: everything the VM's own way, no native code made (M9.5).
    std::vector<std::string> args = given;
    // `ww --profile[=file] ...`, or WW_PROFILE=file: where the program spends its time, sampled.
    std::string profileTo;
    if (const char* set = std::getenv("WW_PROFILE"); set != nullptr && *set != '\0' && std::string(set) != "0")
        profileTo = std::string(set) == "1" ? "ww-profile.txt" : set;
    while (!args.empty() && (args[0] == "--interpret" || args[0] == "--profile" || args[0].rfind("--profile=", 0) == 0)) {
        if (args[0] == "--interpret") ww::native::setEnabled(false);
        else profileTo = args[0] == "--profile" ? "ww-profile.txt" : args[0].substr(10);
        args.erase(args.begin());
    }
    if (!profileTo.empty()) {
        int every = 1000;
        if (const char* set = std::getenv("WW_PROFILE_INTERVAL"); set != nullptr && std::atoi(set) > 0) every = std::atoi(set);
        ww::profile::start(profileTo, every);
    }
    if (args.empty()) return shell();

    const std::string& command = args[0];
    if (command == "--help" || command == "-h" || command == "help") {
        if (args.size() == 1) {
            std::cout << helpOverview();
            return 0;
        }
        if (args.size() == 2) return helpOn(args[1]);
        std::cerr << "ww: usage: ww --help [<command or option>]\n";
        return kExitUsage;
    }
    if (command == "--version" || command == "-v") {
        // ff.exe says ff (plans/frostfang-plan.html, part F0), and Frostfang among its libraries.
        std::cout << (kFrostfangLinked ? "ff " : "ww ") << WW_VERSION "\n";
        // Each library ww carries, and where a program takes it from: a lib folder beside ww
        // that has one is used in its place (libraryPaths), which is said, so that a copy left
        // there is never used unawares.
        const std::filesystem::path beside = executablePath().parent_path() / "lib";
        for (const std::string& library : builtInLibraryNames()) {
            std::error_code ec;
            if (std::filesystem::is_directory(beside / library, ec))
                std::cout << library << ": from " << (beside / library).string() << ", in place of the one built in\n";
            else
                std::cout << library << ": built in\n";
        }
        return 0;
    }
    if (command == "--licenses") {
        // The text itself is in the core (cmake/embed_text.cmake), so that built programs have it.
        const std::string own = reinterpret_cast<const char*>(kNotices);
        if (args.size() == 1) {
            std::cout << (kFrostfangLinked ? "ff" : "ww") << " " WW_VERSION ", Copyright 2026 Jade: Apache License 2.0, with the Runtime Library Exception.\n\n"
                         "It carries what follows, and so does each program made with ww build --exe, whose notices are shown by\n"
                         "ww --licenses <program>, or by the program itself where it is started with WW_LICENSES=1 set.\n\n"
                      << own;
            return 0;
        }
        if (args.size() != 2) {
            std::cerr << "ww: usage: ww --licenses [<program>]\n";
            return kExitUsage;
        }
        // Those of a program ww built, read out of its file, which is not run: what follows the first line of this ww's own, to the 0 after it.
        std::string image;
        if (!readFile(args[1], image)) {
            std::cerr << "ww: cannot read '" << args[1] << "'\n";
            return kExitNoInput;
        }
        const size_t at = image.find(own.substr(0, own.find('\n') + 1));
        const size_t end = at == std::string::npos ? at : image.find('\0', at);
        if (end == std::string::npos) {
            std::cerr << "ww: " << args[1]
                      << (bundledProgramSize(image) >= 0 ? " was made by a ww older than 0.10.00048, which cannot show a program's notices: build it again\n"
                                                         : " is not a program made with ww build --exe\n");
            return kExitCompileError;
        }
        std::cout << image.substr(at, end - at);
        return 0;
    }
    if (command == "shell") return shell();
    if (command == "lib") return libCommand(args);

    if (command == "run") {
        if (args.size() < 2) {
            std::cerr << "ww: 'run' needs a file\n";
            return kExitUsage;
        }
        return runFile(args[1], std::vector<std::string>(args.begin() + 2, args.end()));
    }

    if (command == "debug") {
        // ww debug --connect <socket> <file> [args...]: started by ww dap, which listens at the
        // socket (src/debug.cpp). The program waits there for its breakpoints, then runs.
        if (args.size() < 4 || args[1] != "--connect") {
            std::cerr << "ww: usage: ww debug --connect <socket> <file> [args...] (ww dap starts it)\n";
            return kExitUsage;
        }
#if !WW_TAIL_CALLS
        // (The debugger goes by each instruction's word, VM::debugStep: a build without tail calls
        // has none to go by.)
        std::cerr << "ww: debug: this build of ww has no debugger (it is made with tail calls, as Clang builds ww)\n";
        return kExitUsage;
#endif
        debugging = true;
        std::string why;
        if (!debug::connect(args[2], why)) {
            std::cerr << "ww: debug: " << why << "\n";
            return kExitUsage;
        }
        const int code = runFile(args[3], std::vector<std::string>(args.begin() + 4, args.end()));
        debug::ended(code);
        return code;
    }

    if (command == "dap") {
        // The Debug Adapter Protocol's side, on standard input and output, for an editor
        // (lib/Debugger): a program of the libraries ww carries, compiled as it starts.
        VM vm;
        vm.scriptArgs = std::vector<std::string>(args.begin() + 1, args.end());
        CompilerSession session(vm);
        session.libraryPaths = libraryPaths();
        int module;
        try {
            module = session.compileSource("import Debugger.*\nDebugAdapter.serve()\n", "<dap>", ".");
        } catch (const CompileError& e) {
            std::cerr << e.format() << "\n";
            return kExitCompileError;
        }
#ifdef _WIN32
        // The protocol counts bytes: its line ends go out as written, not made \r\n.
        std::cout.flush();
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        vm.load(session.program);
        setSelfCommand({executablePath().string(), "dap"});
        return runProgram(vm, session.program, module);
    }

    if (command == "serve") {
        // ff serve <file> [options] [args...]: a program of the libraries ff carries (lib/Frostfang/Serve.ww),
        // compiled as it starts, as ww dap is (plans/browser-plan.html, part W1).
        if (!kFrostfangLinked) {
            std::cerr << "ww: serve is ff's: run the game with ff serve (ff.exe, beside ww.exe)\n";
            return kExitUsage;
        }
        if (args.size() < 2) {
            std::cerr << "ff: usage: ff serve <file> [--port <n>] [--host <address>] [--plain] [args...]\n";
            return kExitUsage;
        }
        VM vm;
        vm.scriptArgs = std::vector<std::string>(args.begin() + 1, args.end());
        CompilerSession session(vm);
        session.libraryPaths = libraryPaths();
        int module;
        try {
            module = session.compileSource("import Frostfang.Serve.*\nServe.main()\n", "<serve>", ".");
        } catch (const CompileError& e) {
            std::cerr << e.format() << "\n";
            return kExitCompileError;
        }
        vm.load(session.program);
        setSelfCommand({executablePath().string(), "serve"});
        return runProgram(vm, session.program, module);
    }

    if (command == "drive") {
        // The steps go to Jade's Driver in WW_DRIVE, which it reads once and removes.
        if (args.size() < 3 || (args[2] == "-e" && args.size() < 4)) {
            std::cerr << "ww: usage: ww drive <file> (<steps file> | -e <steps>) [args...]\n";
            return kExitUsage;
        }
        const bool inline_ = args[2] == "-e";
        if (!inline_ && !std::filesystem::is_regular_file(args[2])) {
            std::cerr << "ww: no steps file " << args[2] << "\n";
            return kExitUsage;
        }
        const std::string given = inline_ ? "text:" + args[3] : "file:" + std::filesystem::absolute(args[2]).string();
#ifdef _WIN32
        const int size = MultiByteToWideChar(CP_UTF8, 0, given.data(), static_cast<int>(given.size()), nullptr, 0);
        std::wstring wide(static_cast<size_t>(size), L'\0');
        if (size > 0) MultiByteToWideChar(CP_UTF8, 0, given.data(), static_cast<int>(given.size()), wide.data(), size);
        SetEnvironmentVariableW(L"WW_DRIVE", wide.c_str());
        _wputenv_s(L"WW_DRIVE", wide.c_str());
#else
        ::setenv("WW_DRIVE", given.c_str(), 1);
#endif
        return runFile(args[1], std::vector<std::string>(args.begin() + (inline_ ? 4 : 3), args.end()));
    }

    if (command == "build") {
        std::string input, output, icon;
        bool asExecutable = false, windowed = false;
        for (size_t i = 1; i < args.size(); i++) {
            if (args[i] == "-o" && i + 1 < args.size()) {
                output = args[++i];
            } else if (args[i] == "--icon" && i + 1 < args.size()) {
                icon = args[++i];
                asExecutable = true;
            } else if (args[i] == "--exe") {
                asExecutable = true;
            } else if (args[i] == "--windowed") {
                asExecutable = windowed = true;
            } else if (input.empty() && !args[i].empty() && args[i][0] != '-') {
                input = args[i];
            } else {
                std::cerr << "ww: usage: ww build <file> [-o <out>] [--exe] [--windowed] [--icon <file.ico>]\n";
                return kExitUsage;
            }
        }
        if (input.empty()) {
            std::cerr << "ww: 'build' needs a file\n";
            return kExitUsage;
        }
        // Asking for an .exe by name is asking for a program.
        if (std::filesystem::path(output).extension() == ".exe") asExecutable = true;
        return buildFile(input, output, asExecutable, windowed, icon);
    }

#if defined(__linux__)
    if (command == "--check-sections" && args.size() == 1) {
        // On Linux (2026-12-02): nothing of the parts runs as the program starts, and they are where
        // ww build cuts them.
        std::string wrong = startupCodeIn({});
        if (wrong.empty()) wrong = partsPlacedRight();
        if (wrong.empty()) return 0;
        std::cerr << "ww: " << wrong << "\n";
        return 1;
    }
#endif
    if (command == "--check-sections" && args.size() == 4) {
        // The build's check of what a built program leaves out (D161): nothing of it runs as the
        // program starts, and nothing a built program keeps is made there (the link maps).
        std::string wrong = startupCodeIn({".wwc", ".wws", ".wwm", ".wwp", ".wwn", ".wwf", ".wwg", ".wwh", ".wwy", ".wwt", ".wwq", ".wwa", ".wwr"});
        if (wrong.empty()) wrong = checkMaps(args[1], args[2], args[3]);
        if (wrong.empty()) return 0;
        std::cerr << "ww: " << wrong << "\n";
        return 1;
    }

    if (command == "--native-check" && args.size() == 1) {
        // The build's check of native code (M9.5, the emitter plan): the encoder's forms, every
        // emitted step beside its C++, and regions put together and run, their answers beside C++'s.
        if (!ww::native::available()) {
            std::cout << "ww: no native code in this build\n";
            return 0;
        }
        std::string wrong;
        try {
            // The encoders, form by form (emitter plan part 2; here, their tables being left out
            // of a built program), then the rest.
            if (std::string forms = ww::native::x64::checkForms(); !forms.empty()) wrong = "the x86-64 encoder: " + forms;
            else if (std::string arm = ww::native::arm64::checkForms(); !arm.empty()) wrong = "the ARM64 encoder: " + arm;
            else wrong = ww::native::check();
        } catch (const std::exception& e) {
            wrong = e.what();
        }
        if (!wrong.empty()) {
            std::cerr << "ww: native code: " << wrong << "\n";
            return 1;
        }
        std::cout << "ww: native code: " << ww::native::x64::formCount() << " x86-64 and " << ww::native::arm64::formCount() << " ARM64 instruction forms, " << ww::native::emittedChecked()
                  << " runs of emitted steps beside their C++, checked\n";
        return 0;
    }

    if (command == "--attach-prelude" && args.size() == 2) {
        // The build's last step: a copy of this executable with the standard library compiled
        // and attached (D145, point 3), which the build then puts in its place.
        compilingPrelude = true;
        VM vm;
        std::string image;
        try {
            CompilerSession session(vm);
            image = session.preludeImage();
        } catch (const CompileError& e) {
            std::cerr << e.format() << "\n";
            return kExitCompileError;
        }
        if (image.empty() || !attachPrelude(args[1], image)) {
            std::cerr << "ww: cannot attach the standard library to " << args[1] << "\n";
            return kExitCannotWrite;
        }
        return 0;
    }

    if (command == "check") {
        // `--std` reports what is found in the standard library as well, for working on it.
        bool standardLibrary = false, explainFrozen = false;
        size_t at = 1;
        for (; at + 1 < args.size(); at++) {
            if (args[at] == "--std") standardLibrary = true;
            else if (args[at] == "--explain-frozen") explainFrozen = true;
            else break;
        }
        if (at + 1 != args.size()) {
            std::cerr << "ww: usage: ww check [--std] [--explain-frozen] <file>\n";
            return kExitUsage;
        }
        return checkFile(args.back(), standardLibrary, explainFrozen);
    }

    if (command == "test") return testFilesCommand(std::vector<std::string>(args.begin() + 1, args.end()));

    if (command == "doc") return docCommand(std::vector<std::string>(args.begin() + 1, args.end()));

    if (command == "dis") {
        if (args.size() != 2) {
            std::cerr << "ww: usage: ww dis <file>\n";
            return kExitUsage;
        }
        return disassembleFile(args[1]);
    }

    if (command.size() > 1 && command[0] == '-') {
        std::cerr << "ww: unknown option '" << command << "'; ww --help lists them all\n";
        return kExitUsage;
    }

    return runFile(command, std::vector<std::string>(args.begin() + 1, args.end()));
}

}  // namespace

namespace ww {

int wwCommandMain(const std::vector<std::string>& args) { return dispatch(args); }

// For scripts compiled as a program runs (script.cpp): where their imports of the libraries
// ww carries are looked for, as for the program's own.
std::vector<std::string> commandLibraryPaths() { return libraryPaths(); }
std::vector<std::string> commandLibraryPathsNow() { return libraryPathsWith(wholeLibraries(true)); }

// For Snippy's translator (snippy.cpp): its program loaded as `ww` loads any, kept and all.
int commandLoadProgram(const std::string& path, VM& vm, CompilerSession*& session, Program*& program,
                       std::unique_ptr<CompilerSession>& sessionOwner, std::unique_ptr<Program>& programOwner) {
    return loadProgram(path, vm, session, program, sessionOwner, programOwner);
}

}  // namespace ww
