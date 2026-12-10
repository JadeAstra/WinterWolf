# re's pattern syntax against CPython's: for each pattern, what compiling it gives (its error's
# type, words and place; or its groups, names and flags) and what it finds in a few texts. The
# patterns are written out for each of re.error's messages, then made by a generator of our own
# (a fixed linear congruential sequence, not the random module) from pieces of the syntax.
import re
import warnings

warnings.simplefilter("ignore", FutureWarning)  # Snippy's re gives none of CPython's "Possible nested set" warnings

texts = ["", "ab", "aAbB12 x\n_éÉ", "aaa(b)c[d]-^$\\", "KkK sSſß 1١ \t\n"]


def show(pattern, flags=0):
    try:
        p = re.compile(pattern, flags)
    except re.error as e:
        print(repr(pattern), flags, "error", e.msg, e.pos)
        return
    except (OverflowError, ValueError, RecursionError) as e:
        print(repr(pattern), flags, type(e).__name__, e)
        return
    found = []
    for t in texts:
        if isinstance(pattern, bytes):
            t = t.encode("utf-8")
        found.append([(m.span(), m.regs[1:], m.lastindex) for m in p.finditer(t)])
    print(repr(pattern), flags, p.groups, sorted(p.groupindex.items()), p.flags, found)


written = [
    "(", ")", "a)", "a**", "a*+*", "a{2}{3}", "*", "+a", "?", "{1}", "a{", "a{1", "a{1,", "a{,", "a{}", "a{,}", "a{x}", "a{3,2}", "a{4294967295}",
    "a{2,4294967295}", "^*", "$*", "\\b*", "\\A+", "(?=a)*", "(?<=a)*", "x|*", "(*)",
    "[", "[a", "[]", "[]a", "[]a]", "[^]a]", "[^", "[a-", "[a-]", "[-a]", "[z-a]", "[a-\\d]", "[\\d-z]", "[\\w-]", "[a-b-c]", "[\\", "[\\q]", "[\\8]",
    "[\\400]", "[\\377]", "[\\0]", "[\\x4]", "[\\x41-\\x5a]", "[\\u00e9]", "[\\U0001F600]", "[\\N{LATIN SMALL LETTER A}]", "[\\b]", "[\\A]", "[\\Z]",
    "\\", "a\\", "\\q", "\\Q", "\\e", "\\8", "\\9", "\\0", "\\00", "\\000", "\\0000", "\\07", "\\08", "\\400", "\\377", "\\378", "\\777", "\\1", "\\10",
    "(a)\\1", "(a)\\2", "(a)\\11", "(a)\\01", "(a)\\10", "(a\\1)", "\\x", "\\x4", "\\x41", "\\xg1", "\\u", "\\u12", "\\u12345", "\\U", "\\U0010FFFF",
    "\\U00110000", "\\U0001F60", "\\N", "\\N{", "\\N{}", "\\N{LATIN SMALL LETTER A}", "\\N{latin small letter a}", "\\N{NO SUCH NAME}", "\\N{LATIN",
    "\\N{LATIN SMALL LETTER A", "\\Nx", "(?", "(?P", "(?Px)", "(?P<", "(?P<a", "(?P<a>", "(?P<a>x", "(?P<a>x)", "(?P<>x)", "(?P<1>x)", "(?P<a b>x)",
    "(?P<é>x)", "(?P<a>x)(?P<a>y)", "(?P<a>x)(?P=a)", "(?P=a)", "(?P=", "(?P=a", "(?P=1)", "(?P<a>(?P=a))", "(?P<a>x)(?P=b)", "(?<a>x)",
    "(?<a>x)\\g<a>", "(?<", "(?<x", "(?<=", "(?<=a", "(?<=a)", "(?<!a)", "(?<=a|bc)", "(?<=a*)", "(?<=a{3})", "(?<=a{2,3})", "(?<=(a))", "(?<=(?P<n>a))",
    "(a)(?<=\\1)", "(?<=(a)\\1)", "(?<=(a))(?<=\\1)", "(?<=a(?<=b))", "(?=", "(?=a", "(?=a)", "(?!a)", "(?:", "(?:a", "(?:a)", "(?#", "(?#x", "(?#x)",
    "(?#x)*", "a(?#x)*", "(?>", "(?>a)", "(?>a)*", "(?z)", "(?i", "(?i)", "(?i)a", "a(?i)", "(?i)(?m)a", "((?i)a)", "(?ia", "(?i-", "(?i-)", "(?i-m)",
    "(?i-m:a)", "(?-i:a)", "(?-:a)", "(?-", "(?-i", "(?-i)", "(?-z:a)", "(?-ii:a)", "(?i-i:a)", "(?L)", "(?u)", "(?a)", "(?au)", "(?ua:a)", "(?a-a:x)",
    "(?-a:x)", "(?-u:x)", "(?-L:x)", "(?x)a b", "(?x) a b # c\nd", "(?x)a\\ b", "(?x)[ a]", "(?x)a{ 2}", "(?x)(?# x )a", "(?s).", "(?m)^a$",
    "(?", "(?(", "(?(1", "(?(1)", "(?(1)a", "(?(1)a)", "(a)(?(1)b)", "(a)(?(1)b|c)", "(a)(?(1)b|c|d)", "(?(0)a)", "(?(a)b)", "(?P<a>x)(?(a)y)",
    "(?(1a)b)", "(?(-1)b)", "(?(4294967296)b)", "(?(1073741823)b)", "(?(1)a)(b)", "(?(2)a)(b)", "(?(١)a)", "(?<=(a)(?(1)b))", "(?<=(a)(?(1)b|c))",
    "a|", "|a", "|", "a||b", "(|)", "()", "(()", "())", "((a)", "a(?i)b", "(?i)a(?i)b", "(?x)(?i)a", "x(?x)", "a(?#c)(?i)", "(?#c)(?i)a",
    "\\d\\D\\s\\S\\w\\W", "[\\d\\D]", "\\b\\B\\A\\Z", "\\z", "\\G", "\\p{L}", "\\K", "\\h", "\\c", "\\g<1>", "a{,2}", "a{2,}", "a{,}", "a{0}", "a{0,0}",
    "a{1,1}?", "a{1,2}+", "a??", "a+?", "a*?", "a?+", "a++", "a*+", "a{2}?", "x*{2}", "x{2}*", "(?:x*)*", "(x*)*", "(x?)+", "\\w+?", ".{1,3}",
    "é", "(?i)É", "(?i)k", "(?i)K", "(?i)s", "(?i)ſ", "(?i)ß", "(?i)[k]", "(?i)[a-z]", "(?i)[ -℀]", "(?ia)k",
    "(?a)\\w+", "(?a)\\d", "(?a)\\s", "(?a)\\b", "[^a]", "[^\\W]", "[a^]", "[\\^]", "[$]", "[.]", "[*+?]", "[(|)]", "[[]", "[a[b]", "[a]]", "[&&]",
    "[--a]", "[a--]", "[\\--a]", "[0-9a-fA-F]+", "[\\x00-\\x7f]", "[\\s\\S]", "[^\\s\\S]", "[\\w&&\\d]", "(?<=\\b)a", "(?<=^)a",
    "(?<=$)a", "(?<=.)a", "(?<=[ab])a", "(?<=\\d\\d)", "(?<=(?:ab|cd))x", "(?<=(?:ab|c))x", "(?<=a(?=b))", "(?<=a(?!b)c)", "(?<=(?<!a)b)",
    # Which of two mistakes is reported.
    "(?(5)a))", "(?<=a*))", "(?(5)a)(?<=a*)", "(?<=a*)(?(5)a)", "(?<=(?:a{65536}){65536})", "(?<=(?:a{65535}){65537}|b)",
    "(?<=a(?<=bc*))", "(?<=a(?<=b*)c*)", "a{1\\", "a{\\", "[a\\", "[a-\\", "(?#\\", "(?x)a#\\", "(?P<a\\", "\\x\\", "(?i\\", "(?(1)a|b|",
    "(?<=(a(?(1)b)))", "(a(?(1)b))", "(?<=(?(2)a))(b)", "(?(0004294967296)b)", "(?(01)b)(c)", "(a)(?P=\\1)", "(?P<a>x)(?<=(?P=a))",
    "(?<=(?P<a>x)(?P=a))", "(?<=(?P<a>x(?P=a)))", "(?:(?x)a)", "(?i)(?x)a b|c d", "(?x)a b|c d", "(?<=a|\\b)", "(?<=a{2}?)", "(?<=a{2}+)",
    "(?<=(?>ab))", "(?<=(?>ab|c))", "a{,2}{3}", "(?x)a {2}", "(?x)a # c\n*", "(?x)a # c\\\n*", "a(?#c)*", "(?<=(?<=a)\\1)", "(?<=(a)|(b))",
    "\\N{LATIN SMALL LETTER A WITH GRAVE}", "\\N{BYZANTINE MUSICAL SYMBOL FHTORA SKLIRON CHROMA VASIS}", "\\N{NULL}", "\\N{CJK UNIFIED IDEOGRAPH-4E00}",
    "\\N{HANGUL SYLLABLE GA}", "\\N{TANGUT IDEOGRAPH-17000}", "\\N{LATIN CAPITAL LETTER A WITH MACRON AND GRAVE}", "\\N{" + "A" * 300 + "}",
    "[\\N{LATIN SMALL LETTER A}-\\N{LATIN SMALL LETTER C}]", "(?x)[ ]", "(?x)\\ ", "(?x)a\\#b", "(?x)(?#a b) c", "(?x: a )b ", "(?-x: a )b ",
    "(?x)(?-x: a )b ", "(?i:a)A", "(?i)(?-i:a)A", "(?a:\\w)\\w", "(?u:\\w)", "(?ai:K)\u212a", "(?s:.)\n.",
]
for p in written:
    show(p)
for p in ["(?i)k", "[a-z]", "\\w", "a", "é", "(?L)a", "a(?u)", "(?a)a"]:
    show(p, re.IGNORECASE)
    show(p, re.ASCII)
    show(p, re.ASCII | re.UNICODE)
    show(p, re.LOCALE)
    show(p, re.VERBOSE)
for p in [b"(?L)a", b"(?u)a", b"(?a)a", b"(?La)a", b"\\u0041", b"\\U00000041", b"\\N{LATIN SMALL LETTER A}", b"(?P<\xe9>x)", b"(?P<a>x)(?P=\xe9)",
          b"[\\u0041]", b"(?i)a", b"\\w", b"(?a)\\w", b"\xe9", b"[\\x80-\\xff]", b"(?P<1>x)", b"(?(\xe9)a)", b"\\q", b"(?i)\xe9", b"[z-a]"]:
    show(p)
    show(p, re.LOCALE)
    show(p, re.UNICODE)
    show(p, re.ASCII | re.LOCALE)

# Made by the generator: pieces put together at random (a fixed sequence), as str and as bytes.
pieces = ["a", "b", "x", "é", "K", "(", ")", "(", ")", "[", "]", "]", "-", "^", "$", ".", "*", "+", "?", "{", "}", ",", "|", "|", "\\", "\\1",
          "\\2", "\\0", "\\7", "\\8", "\\d", "\\w", "\\s", "\\b", "\\B", "\\A", "\\Z", "\\x4", "\\x41", "\\u00e9", "\\N{", "?:", "?P<n>", "?P=n", "?=",
          "?!", "?<=", "?<!", "?(1)", "?(n)", "?#", "?i", "?x", "?a", "?-i:", "?>", "(?i)", "(?x)", "{1,2}", "{2}", "{,3}", "{3,1}", "{0}", " ", "#",
          "\n", "1", "0", "2", "++", "*+", "?+", "*?", "<", ">", "=", ":", "!", "P", "-"]
seed = 20261209


def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n


for k in range(2500):
    p = "".join(pieces[draw(len(pieces))] for _ in range(1 + draw(8)))
    show(p)
    if k % 5 == 0:
        try:
            b = p.encode("latin-1")
        except UnicodeEncodeError:
            continue
        show(b)
