# What CPython's unicodedata gives for names, written for tools/unicode/names_check.ww to compare
# WinterWolf's own names with (run in WSL, where CPython 3.14 is, from the repository's top):
#   python3.14 tools/unicode/names_oracle.py > <file>
# Each line: "N <hex> <name>" for every code point unicodedata.name() names, then "L <name>|<hex
# of each character lookup() gives>" for every alias and named sequence of the UCD files and a
# derived name at each end of every range that has them, then a few lookups that fail.
import unicodedata as u

for cp in range(0x110000):
    n = u.name(chr(cp), None)
    if n is not None:
        print("N %X %s" % (cp, n))

names = []
for line in open("tools/unicode/ucd-16.0.0/NameAliases.txt", encoding="utf-8"):
    line = line.split("#")[0].strip()
    if line:
        names.append(line.split(";")[1])
for line in open("tools/unicode/ucd-16.0.0/NamedSequences.txt", encoding="utf-8"):
    line = line.split("#")[0].strip()
    if line:
        names.append(line.split(";")[0])
for start, end, prefix in [(0x3400, 0x4DBF, "CJK UNIFIED IDEOGRAPH-"), (0x4E00, 0x9FFF, "CJK UNIFIED IDEOGRAPH-"),
                           (0x17000, 0x187F7, "TANGUT IDEOGRAPH-"), (0x18D00, 0x18D08, "TANGUT IDEOGRAPH-"),
                           (0x18B00, 0x18CD5, "KHITAN SMALL SCRIPT CHARACTER-"), (0x1B170, 0x1B2FB, "NUSHU CHARACTER-"),
                           (0xF900, 0xFAD9, "CJK COMPATIBILITY IDEOGRAPH-"), (0x2F800, 0x2FA1D, "CJK COMPATIBILITY IDEOGRAPH-"),
                           (0x13460, 0x143FA, "EGYPTIAN HIEROGLYPH-"), (0x20000, 0x2A6DF, "CJK UNIFIED IDEOGRAPH-")]:
    for cp in (start, end, end + 1):
        names.append("%s%X" % (prefix, cp))
for n in ["HANGUL SYLLABLE GA", "HANGUL SYLLABLE HIH", "hangul syllable gag", "latin small letter a", "Latin Small Letter A",
          "nope", "", " LATIN SMALL LETTER A", "LATIN SMALL LETTER A ", "LATIN  SMALL LETTER A", "CJK UNIFIED IDEOGRAPH-4e00",
          "CJK UNIFIED IDEOGRAPH-04E00", "HANGUL SYLLABLE", "CJK UNIFIED IDEOGRAPH-"]:
    names.append(n)
for n in names:
    try:
        r = u.lookup(n)
        print("L %s|%s" % (n, " ".join("%X" % ord(c) for c in r)))
    except KeyError:
        print("L %s|-" % n)
