# Turns the libraries that come with WinterWolf (lib/, Jade) into a C++ file holding each file's
# path and bytes, so that ww.exe carries them inside itself (2026-11-18): a lone ww.exe runs and
# builds a program that imports Jade. Each file's bytes are kept as they are, and a hash of all of
# them names the folder ww writes them out to (src/command.cpp, builtInLibraries).
#   cmake -DOUT=<file.cpp> -DROOT=<lib folder> -DFILES=<Jade/a.ww|Jade/b.ww|...> [-DEXTRA=ON] -P embed_lib.cmake
# EXTRA: the libraries carried beside lib/'s own, by ff.exe alone (Frostfang: plans/frostfang-plan.html,
# part F0), named kExtraLib... (src/frostfang/linked.cpp). On Linux their bytes go in .wwc, which a
# built program leaves out with the compiler side (cmake/left_out.ld), as cmake/leave_out.cpp
# names those of lib/'s own there.
cmake_minimum_required(VERSION 3.20)

set(p "kLib")
set(place "")
if(EXTRA)
  set(p "kExtraLib")
  set(place "#if defined(__ELF__)\n__attribute__((section(\".wwc\")))\n#endif\n")
endif()
string(REPLACE "|" ";" files "${FILES}")
list(SORT files)
set(out "// Generated from lib/ by cmake/embed_lib.cmake. Do not edit.\n#include <cstddef>\n// For the compiler alone: in a section of its own, which a built program leaves out (D161).\n#if defined(_MSC_VER)\n#pragma const_seg(\".wws\")\n#endif\nnamespace ww {\nextern const unsigned char ${p}Source[];\nextern const size_t ${p}FileEnds[];\nextern const char* const ${p}FileNames[];\nextern const size_t ${p}FileCount;\nextern const char ${p}Hash[];\n${place}const unsigned char ${p}Source[] = {\n")
set(ends "")
set(names "")
set(hashes "")
set(offset 0)
list(LENGTH files count)
foreach(file ${files})
  file(READ "${ROOT}/${file}" hex HEX)
  string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
  string(APPEND out "${bytes}\n")
  string(LENGTH "${hex}" digits)
  math(EXPR offset "${offset} + ${digits} / 2")
  string(APPEND ends "${offset},")
  string(APPEND names "\"${file}\",")
  file(SHA256 "${ROOT}/${file}" one)
  string(APPEND hashes "${file}:${one};")
endforeach()
string(SHA256 all "${hashes}")
string(APPEND out "0x00};\n")
string(APPEND out "const size_t ${p}FileEnds[] = {${ends}};\nconst char* const ${p}FileNames[] = {${names}};\nconst size_t ${p}FileCount = ${count};\n")
string(APPEND out "const char ${p}Hash[] = \"${all}\";\n}  // namespace ww\n")
file(WRITE "${OUT}" "${out}")
