#!/bin/bash
# Builds compare.cpp and damaged.cpp with the engine's own code: build.sh [out] ; SAN="-fsanitize=address,undefined"
# to look for faults with it. Needs clang and, to run, libharfbuzz.so.0.
set -e
cd "$(dirname "$0")/../.."
out=${1:-$HOME/ww-shaping}; mkdir -p "$out"
flags="-std=c++20 -O1 -g ${SAN:-} -ffunction-sections -fdata-sections -w -Isrc"
objects=""
for f in unicode text/face text/variation text/layout text/grammar text/shape text/shape_arabic text/shape_indic text/shape_universal text/characters text/cff text/color text/bitmaps text/system; do
  o="$out/$(basename $f).o"; objects="$objects $o"
  if [ ! -e "$o" ] || [ -n "$(find src/$f.cpp src/unicode.h src/text/*.h src/text/*.inc -newer "$o")" ]; then clang++ $flags -c src/$f.cpp -o "$o" & fi
done
wait
clang++ $flags tools/shaping/compare.cpp $objects -Wl,--gc-sections -ldl -o "$out/compare"
clang++ $flags tools/shaping/damaged.cpp $objects -Wl,--gc-sections -o "$out/damaged"
echo "$out/compare"
