# What CPython's unicodedata.category gives for every code point, folded into one number, for
# tests/category_python.ww: WinterWolf's char.category() must give Python's, so that Snippy can
# use it (its own table is gone, the Snippy speed plan, part 1). Run in WSL:
#
#   python3.14 tools/unicode/python_category.py
#
# The number: h = (h * 1000003 + x + 1) mod 1000000007 for each letter x of each category, then
# once more with x = -1 to end it, as tools/unicode/python_case.py folds. Lone surrogates are
# left out (a char cannot hold one; Snippy answers "Cs" for them itself). The quick number (the
# test under GC stress) is of every 401st code point only.
import sys
import unicodedata

M = 1000000007


def fold(h, text):
    for ch in text:
        h = (h * 1000003 + ord(ch) + 1) % M
    return (h * 1000003) % M


def number(step):
    h = 0
    for cp in range(0, 0x110000, step):
        if 0xD800 <= cp <= 0xDFFF:
            continue
        h = fold(h, unicodedata.category(chr(cp)))
    return h


print("// CPython %s, Unicode %s" % (sys.version.split()[0], unicodedata.unidata_version))
print("val python = %d" % number(1))
print("val pythonQuick = %d" % number(401))
