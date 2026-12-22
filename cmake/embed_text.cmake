# Turns a text file into a C++ file holding its text, as a string of one name in namespace ww, for
# what every ww, and every program ww builds, carries inside itself (LICENSE-Unicode.txt,
# LICENSE-Lucide.txt).
#   cmake -DOUT=<file.cpp> -DFILE=<file.txt> -DNAME=<kName> -P embed_text.cmake
cmake_minimum_required(VERSION 3.20)

get_filename_component(name "${FILE}" NAME)
file(READ "${FILE}" hex HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
# "\n" alone between lines, whatever the checkout has.
string(REPLACE "0x0d,0x0a," "0x0a," bytes "${bytes}")
# In no section of its own: the core's, which a built program keeps (D161).
file(WRITE "${OUT}" "// Generated from ${name} by cmake/embed_text.cmake. Do not edit.\nnamespace ww {\nextern const unsigned char ${NAME}[];\nconst unsigned char ${NAME}[] = {${bytes}0x00};\n}  // namespace ww\n")
