# re.sub's and Match.expand's templates against CPython's: for each template, what it gives
# (or its error's type, words and place), as str and as bytes, written out for each rule and then
# made by a generator of our own (a fixed linear congruential sequence) from pieces of the syntax.
import re

p = re.compile("(?P<first>a)(b)?(c)(d)(e)(f)(g)(h)(i)(j)(?P<k>k)(l)")
pb = re.compile(b"(?P<first>a)(b)?(c)(d)(e)(f)(g)(h)(i)(j)(?P<k>k)(l)")
m = p.match("acdefghijkl")
mb = pb.match(b"acdefghijkl")


def show(template):
    for pattern, match, t in [(p, m, template), (pb, mb, template.encode("latin-1") if max(map(ord, template), default=0) < 256 else None)]:
        if t is None:
            continue
        try:
            print(repr(t), repr(pattern.sub(t, "xacdefghijkly" if pattern is p else b"xacdefghijkly")), repr(match.expand(t)))
        except re.error as e:
            print(repr(t), "error", e.msg, e.pos)
        except Exception as e:
            print(repr(t), type(e).__name__, e)


written = [
    "", "x", "\\", "x\\", "\\\\", "\\n\\t\\r\\f\\v\\a\\b", "\\q", "\\Q", "\\e", "\\(", "\\.", "\\\u00e9", "\\ ", "\\-",
    "\\0", "\\00", "\\000", "\\0000", "\\07", "\\08", "\\077", "\\0777", "\\1", "\\2", "\\9", "\\10", "\\12", "\\13", "\\99", "\\100", "\\123",
    "\\177", "\\377", "\\400", "\\777", "\\128", "\\1a", "\\11x", "\\8", "\\80", "\\800",
    "\\g", "\\gx", "\\g<", "\\g<1", "\\g<>", "\\g<0>", "\\g<1>", "\\g<2>", "\\g<12>", "\\g<13>", "\\g<99>", "\\g<00>", "\\g<01>", "\\g<1073741823>",
    "\\g<99999999999999999999>", "\\g<first>", "\\g<k>", "\\g<nope>", "\\g<a b>", "\\g<1a>", "\\g<-1>", "\\g<+1>", "\\g< 1>", "\\g<\u0663>",
    "\\g<\u00e9>", "\\g<first", "\\g<first>\\g<k>\\1\\12", "[\\1]", "\\g<0>-\\g<0>", "\\x41", "\\u0041", "\\U00000041", "\\N{LATIN SMALL LETTER A}",
    "\\g<\\>", "\\g<a\\>", "\\1\\", "\\g<x>\\q",
]
for t in written:
    show(t)

pieces = ["a", "x", "\u00e9", "\\", "\\", "\\\\", "0", "1", "2", "3", "7", "8", "9", "g", "<", ">", "first", "k", "n", "q", "N", "{", "}", " ", "-", "\n"]
seed = 20261210


def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n


for k in range(1500):
    show("".join(pieces[draw(len(pieces))] for _ in range(1 + draw(7))))
