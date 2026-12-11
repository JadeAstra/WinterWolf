# unicodedata's names as CPython 3.14 has them (Unicode 16.0; Snippy's are 17.0 since 2026-12-11, at
# the user's word, so the .out's unidata_version is 17.0.0 by hand, the rest CPython's): name() of characters named in
# UnicodeData.txt and of those whose names are worked out (CJK, Hangul, Khitan, Nushu, Egyptian
# hieroglyphs...), none for controls, unassigned and private use ones and the Tangut ideographs;
# lookup() of names, aliases (any case) and named sequences; \N{...} in strings, aliases too; and
# the errors CPython gives (a bad \N's SyntaxErrors are tests/snippy_errors.ww's).
import unicodedata as u


def err(f):
    try:
        r = f()
        print("no error:", ascii(r))
    except Exception as e:
        print(type(e).__name__ + ":", e)


for c in ["a", "A", " ", "é", "Ω", "一", "가", "힣", "\U00017000", "︘", "", "\U000e0001",
          "\U00018b00", "\U0001f600", "͸", "豈", "\U00013460", "\U0001b170", "\U00020000", "‍", "­", "\x7f"]:
    print(ascii(c), u.name(c, None))
for n in ["latin small letter a", "LATIN SMALL LETTER A", "BEL", "LINE FEED", "lf", "NBSP", "zwj", "BYTE ORDER MARK", "hangul syllable gag",
          "CJK UNIFIED IDEOGRAPH-4E00", "cjk unified ideograph-4e00", "TANGUT IDEOGRAPH-17000", "NUSHU CHARACTER-1B170",
          "LATIN CAPITAL LETTER A WITH MACRON AND GRAVE", "KEYCAP NUMBER SIGN",
          "PRESENTATION FORM FOR VERTICAL RIGHT WHITE LENTICULAR BRAKCET", "PRESENTATION FORM FOR VERTICAL RIGHT WHITE LENTICULAR BRACKET",
          "GRINNING FACE", "EGYPTIAN HIEROGLYPH-13460", "CJK UNIFIED IDEOGRAPH-04E00", "CJK UNIFIED IDEOGRAPH-A000"]:
    err(lambda: u.lookup(n))
err(lambda: u.lookup("nope"))
err(lambda: u.lookup(" LATIN SMALL LETTER A"))
err(lambda: u.lookup("x" * 300))
err(lambda: u.lookup(5))
err(lambda: u.name("\n"))
err(lambda: u.name("ab"))
err(lambda: u.name(""))
err(lambda: u.name(5))
print(u.unidata_version, u.category("a"), u.category("一"), u.category("\n"), u.category("\U000fffff"))
print("\N{bel}" == "\x07", "\N{latin small letter a}", ascii("\N{GRINNING FACE}"), ascii("\N{LINE FEED}"), "\N{EM DASH}" == "—")
print(ascii("caf\N{LATIN SMALL LETTER E WITH ACUTE}"), ascii(f"{1}\N{BULLET}{2}"), r"\N{BEL}")
