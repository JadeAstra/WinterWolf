# argparse, parsing: every action, every nargs, defaults, type and choices and their messages,
# required options, other prefix characters, abbreviations, arguments from files, groups and
# mutually exclusive groups, subcommands, parse_known_args and the intermixed parse, set_defaults
# and get_default, conflicts, exit_on_error, suggestions, and the errors in building a parser.
# What would go to stdout or stderr is caught, and SystemExit's code shown.
import argparse
import io
import os
import sys

os.environ.pop("COLUMNS", None)

def run(parser, args, how="parse_args"):
    old_out, old_err = sys.stdout, sys.stderr
    sys.stdout, sys.stderr = io.StringIO(), io.StringIO()
    code = None
    result = None
    try:
        result = getattr(parser, how)(args)
    except SystemExit as e:
        code = e.code
    except (TypeError, ValueError, AttributeError) as e:
        code = type(e).__name__ + ": " + str(e)
    finally:
        out, err = sys.stdout.getvalue(), sys.stderr.getvalue()
        sys.stdout, sys.stderr = old_out, old_err
    print(" ".join(repr(a) for a in args) or "(nothing)", "->")
    if code is not None:
        print("  exit", repr(code))
    for line in out.splitlines():
        print("  out:", line)
    for line in err.splitlines():
        print("  err:", line)
    if result is not None:
        print("  ", result)

def err(f):
    try:
        r = f()
        print("ok", r)
    except (TypeError, ValueError, KeyError, AttributeError, argparse.ArgumentError) as e:
        print(type(e).__name__ + ":", e)

# ---- store, store_const, store_true, store_false ----
print("==== store family")
p = argparse.ArgumentParser(prog="st")
p.add_argument("--a")
p.add_argument("-b", "--bee", dest="b2")
p.add_argument("--c", action="store_const", const=42)
p.add_argument("--d", action="store_const", const=[1], default="none")
p.add_argument("--t", action="store_true")
p.add_argument("--f", action="store_false")
p.add_argument("--t2", action="store_true", default="x")
for args in [[], ["--a", "1"], ["--a=1", "--a", "2"], ["-b", "x"], ["-bx"], ["-b=x"], ["--bee", "y"], ["--bee=", "--c"],
             ["--c", "--d", "--t", "--f", "--t2"], ["--a"], ["--a", "--c"], ["--c=1"], ["--t=1"], ["--a", "-x"],
             ["--a", "-1"], ["--a", "-1x"], ["--a=-x"], ["--a", ""], [""], ["-"], ["--"], ["--", "--a"]]:
    run(p, args)

# ---- append, append_const, extend, count ----
print("==== append family")
p = argparse.ArgumentParser(prog="ap")
p.add_argument("--a", action="append")
p.add_argument("--b", action="append", default=["d"])
p.add_argument("--c", action="append_const", const=1, dest="cs")
p.add_argument("--e", action="append_const", const=2, dest="cs")
p.add_argument("--x", action="extend", nargs="+", type=int)
p.add_argument("--y", action="extend")
p.add_argument("-v", action="count")
p.add_argument("-w", "--w", action="count", default=10)
p.add_argument("--n", action="append", nargs=2)
for args in [[], ["--a", "1", "--a", "2"], ["--b", "x", "--b", "y"], ["--c", "--e", "--c"], ["--x", "1", "2", "--x", "3"],
             ["--y", "ab", "--y", "cd"], ["-vvv", "-v"], ["-w", "--w", "-ww"], ["--n", "1", "2", "--n", "3", "4"],
             ["--x"], ["--x", "a"], ["--n", "1"], ["-v3"], ["-vx"], ["--c=2"]]:
    run(p, args)
ns1 = p.parse_args(["--b", "z"])
ns2 = p.parse_args([])
print(ns2.b, ns1.b)   # the default list not changed

# ---- nargs ----
print("==== nargs")
for nargs in [None, "?", "*", "+", 1, 2, 3, argparse.REMAINDER]:
    p = argparse.ArgumentParser(prog="n")
    p.add_argument("--o", nargs=nargs, const="C" if nargs == "?" else None, default="D")
    p.add_argument("pos", nargs="*")
    print("-- nargs", repr(nargs))
    for args in [["--o"], ["--o", "a"], ["--o", "a", "b"], ["--o", "a", "b", "c", "d"], ["--o", "a", "--o", "b"], ["x", "--o", "a", "b"],
                 ["--o", "-1"], ["--o", "--", "a"], ["--o=a"]]:
        run(p, args)
for nargs in [None, "?", "*", "+", 1, 2, argparse.REMAINDER]:
    p = argparse.ArgumentParser(prog="pn")
    p.add_argument("first", nargs=nargs, default="D")
    p.add_argument("-z", action="store_true")
    print("-- positional nargs", repr(nargs))
    for args in [[], ["a"], ["a", "b"], ["a", "b", "c"], ["-z", "a"], ["a", "-z", "b"], ["--", "-z"], ["a", "--", "-z"]]:
        run(p, args)
print("-- positionals together")
for spec in [["?", "?"], ["*", "?"], ["?", "*"], ["+", "?"], ["?", "+"], ["*", "+"], ["+", "+"], [2, "*"], ["*", 2], ["?", 1, "?"],
             ["+", 1, "+"], [None, "...", ]]:
    p = argparse.ArgumentParser(prog="pp")
    for i, n in enumerate(spec):
        p.add_argument("p%d" % i, nargs=n)
    p.add_argument("--k", action="store_true")
    print("-- spec", spec)
    for args in [[], ["a"], ["a", "b"], ["a", "b", "c"], ["a", "b", "c", "d"], ["a", "--k", "b", "c"], ["--k", "a", "b"]]:
        run(p, args)

# ---- defaults ----
print("==== defaults")
p = argparse.ArgumentParser(prog="def")
p.add_argument("--i", type=int, default="7")
p.add_argument("--j", type=int, default=7.5)
p.add_argument("--l", type=int, nargs="*", default=["1", "2"])
p.add_argument("--s", default=argparse.SUPPRESS)
p.add_argument("pos", nargs="?", type=int, default="3")
p.add_argument("many", nargs="*", type=int, default="9")
p.add_argument("--e", type=int, nargs="?", const="5", default=None)
run(p, [])
run(p, ["--i", "1", "--s", "x"])
run(p, ["--e", "8", "--l"])
run(p, ["--e"])
p = argparse.ArgumentParser(prog="def2", argument_default=12)
p.add_argument("--a")
p.add_argument("--b", default=None)
p.add_argument("--c", action="store_true")
p.add_argument("--d", action="count")
p.add_argument("p", nargs="?")
run(p, [])
p.set_defaults(a="sd", z=[1])
run(p, [])
print(p.get_default("a"), p.get_default("b"), p.get_default("c"), p.get_default("z"), p.get_default("zz"))
p.add_argument("--z", default="later")
print(p.get_default("z"))
run(p, [])
p = argparse.ArgumentParser(prog="def3")
p.set_defaults(foo="before")
p.add_argument("--foo")
run(p, [])
ns = argparse.Namespace(foo="ns")
print(p.parse_args([], namespace=ns))
ns = argparse.Namespace(foo="ns")
print(p.parse_args(["--foo", "given"], namespace=ns))

# ---- type and choices ----
print("==== type and choices")
def hexnum(s):
    return int(s, 16)
def picky(s):
    if s == "bad":
        raise argparse.ArgumentTypeError("picky does not like %r" % s)
    if s == "worse":
        raise ValueError("ignored text")
    if s == "worst":
        raise TypeError("ignored too")
    if s == "key":
        raise KeyError("not caught")
    return s.upper()
class Typed:
    def __init__(self, s):
        self.s = int(s)
    def __repr__(self):
        return "Typed(%d)" % self.s
p = argparse.ArgumentParser(prog="ty")
p.add_argument("--i", type=int)
p.add_argument("--f", type=float)
p.add_argument("--h", type=hexnum)
p.add_argument("--p", type=picky)
p.add_argument("--k", type=Typed)
p.add_argument("--c", choices=["x", "y", "zed"])
p.add_argument("--n", type=int, choices=[1, 2, 3])
p.add_argument("--r", type=int, choices=range(5, 8))
p.add_argument("--s", choices="abc")
p.add_argument("--m", nargs="+", choices=["u", "v"])
p.add_argument("--l", type=lambda s: s * 2)
for args in [["--i", "12"], ["--i", "1.5"], ["--i", " 7 "], ["--f", "1e3"], ["--f", "x"], ["--h", "ff"], ["--h", "zz"], ["--p", "ok"],
             ["--p", "bad"], ["--p", "worse"], ["--p", "worst"], ["--k", "4"], ["--k", "four"], ["--c", "y"], ["--c", "w"],
             ["--n", "2"], ["--n", "4"], ["--n", "x"], ["--r", "6"], ["--r", "9"], ["--s", "b"], ["--s", "ab"], ["--m", "u", "v", "u"],
             ["--m", "u", "w"], ["--l", "ab"], ["--c", "ze"]]:
    run(p, args)
try:
    p.parse_args(["--p", "key"])
except KeyError as e:
    print("KeyError", e)
p = argparse.ArgumentParser(prog="ty2")
p.add_argument("pos", type=int, choices=[1, 2])
p.add_argument("rest", nargs="*", choices=["a", "b"])
for args in [["1"], ["3"], ["x"], ["1", "a", "c"], ["2", "a", "b"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="ty3")
p.register("type", "hex", hexnum)
p.add_argument("--h", type="hex")
run(p, ["--h", "10"])
run(p, ["--h", "q"])

# ---- required ----
print("==== required")
p = argparse.ArgumentParser(prog="req")
p.add_argument("--a", required=True)
p.add_argument("-b", required=True, action="append")
p.add_argument("pos")
p.add_argument("pos2", nargs="+")
for args in [[], ["x"], ["x", "y"], ["--a", "1", "x", "y"], ["--a", "1", "-b", "2", "x", "y"], ["-b", "1", "x"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="req2")
p.add_argument("--s", required=True, default=argparse.SUPPRESS, help=argparse.SUPPRESS)
p.add_argument("--m", required=True, metavar="M")
run(p, [])

# ---- prefix characters ----
print("==== prefix chars")
p = argparse.ArgumentParser(prog="pc", prefix_chars="+/")
p.add_argument("+a", action="store_true")
p.add_argument("++bee")
p.add_argument("/c", type=int)
p.add_argument("//dd", action="count")
p.add_argument("rest", nargs="*")
for args in [["+a"], ["++bee", "x", "/c", "3"], ["+h"], ["/c3"], ["//d", "//dd"], ["-a", "-b"], ["+a", "++", "+a"], ["++b=q"], ["+x"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="pc2", prefix_chars="-+")
p.add_argument("-x", action="store_true")
p.add_argument("+x", action="store_true", dest="plus")
p.add_argument("--yes", "++yes", dest="yes", action="store_true")
run(p, ["-x", "+x", "++ye"])
run(p, ["+h"])
err(lambda: argparse.ArgumentParser(prefix_chars="+").add_argument("-z"))

# ---- short options together, negative numbers ----
print("==== short clusters and negatives")
p = argparse.ArgumentParser(prog="sc")
p.add_argument("-a", action="store_true")
p.add_argument("-b", action="count", default=0)
p.add_argument("-c")
p.add_argument("-d", nargs="?", const="D")
p.add_argument("-xy", action="store_true")
p.add_argument("nums", nargs="*")
for args in [["-ab"], ["-abb", "-ba"], ["-acfoo"], ["-ac", "foo"], ["-ad"], ["-adval"], ["-xy"], ["-xya"], ["-abz"], ["-c-1"],
             ["-1", "-2.5", "-1e3"], ["-a", "-1"], ["-c", "-1"], ["-d", "-1"], ["-x"], ["-cab"], ["-c=a"], ["-a=b"], ["-ba=x"],
             ["-1x"], ["-.5"], ["-inf"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="neg")
p.add_argument("-1", dest="one")
p.add_argument("-f")
p.add_argument("nums", nargs="*")
for args in [["-1", "x"], ["-12"], ["-f", "-1"], ["-f", "-2"], ["5", "-2"], ["-1", "-2"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="neg2")
p.add_argument("--n", type=float)
p.add_argument("v", nargs="?", type=float)
for args in [["--n", "-3"], ["-3"], ["--n", "-3", "-4"], ["--n=-1e5"], ["-1_0"], ["-0x1"]]:
    run(p, args)

# ---- abbreviations ----
print("==== abbreviations")
p = argparse.ArgumentParser(prog="ab")
p.add_argument("--foobar", action="store_true")
p.add_argument("--foonly", action="store_true")
p.add_argument("--zed")
p.add_argument("-q", "--quiet", action="store_true")
p.add_argument("-qq", action="store_true", dest="qq")
for args in [["--foob"], ["--foo"], ["--fo"], ["--z", "1"], ["--z=1"], ["--ze=2"], ["--qu"], ["-qq"], ["-q"], ["--f"],
             ["--foobarx"], ["--zed2", "x"], ["-qqq"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="ab2", allow_abbrev=False)
p.add_argument("--foobar", action="store_true")
p.add_argument("-a", action="store_true")
p.add_argument("-b", action="store_true")
p.add_argument("-c")
for args in [["--foob"], ["--foobar"], ["-ab"], ["-cx"], ["-ac", "y"], ["--foobar=1"]]:
    run(p, args)

# ---- arguments from files ----
print("==== fromfile")
with open("argparse_cases_1.tmp", "w") as f:
    f.write("--a\nfrom file\n@argparse_cases_2.tmp\nlast\n")
with open("argparse_cases_2.tmp", "w") as f:
    f.write("nested\n\n--b=2\n")
p = argparse.ArgumentParser(prog="ff", fromfile_prefix_chars="@%")
p.add_argument("--a")
p.add_argument("--b")
p.add_argument("rest", nargs="*")
run(p, ["first", "@argparse_cases_1.tmp", "end"])
run(p, ["%argparse_cases_2.tmp"])
run(p, ["--", "@argparse_cases_2.tmp"])
run(p, ["@"])
run(p, ["@missing.tmp"])
class Words(argparse.ArgumentParser):
    def convert_arg_line_to_args(self, line):
        return line.split()
p = Words(prog="words", fromfile_prefix_chars="@")
p.add_argument("--a")
p.add_argument("rest", nargs="*")
run(p, ["@argparse_cases_1.tmp"])
os.remove("argparse_cases_1.tmp")
os.remove("argparse_cases_2.tmp")

# ---- argument groups, mutually exclusive groups ----
print("==== groups")
p = argparse.ArgumentParser(prog="gr")
g = p.add_argument_group("first", "the first group")
g.add_argument("--a", default=1)
g2 = p.add_argument_group("second", argument_default="G")
g2.add_argument("--b")
m = p.add_mutually_exclusive_group()
m.add_argument("--x", action="store_true")
m.add_argument("--y", action="store_true")
m.add_argument("--z", nargs="?", const="Z")
m2 = g.add_mutually_exclusive_group(required=True)
m2.add_argument("--u", action="store_const", const=1)
m2.add_argument("w", nargs="?", default="W")
for args in [["--u"], ["q"], [], ["--u", "q"], ["--x", "--y", "--u"], ["--x", "--x", "--u"], ["--z", "--x", "--u"], ["--u", "--b", "2"],
             ["--y", "q"], ["--u", "--u"]]:
    run(p, args)
print([a.title for a in p._action_groups])
print([[act.dest for act in grp._group_actions] for grp in p._mutually_exclusive_groups])
err(lambda: m.add_argument("pos"))
err(lambda: m.add_argument("--r", required=True))
err(lambda: p.add_mutually_exclusive_group().add_argument("pp", nargs="+"))
err(lambda: g.add_argument_group("nest"))
p = argparse.ArgumentParser(prog="gr2")
m = p.add_mutually_exclusive_group()
m.add_argument("--a", default="A")
m.add_argument("--b", default="B")
run(p, ["--a", "A", "--b", "B"])
run(p, ["--a", "x", "--b", "y"])
m = p.add_mutually_exclusive_group()
m.add_argument("--c", type=int, default=5)
m.add_argument("--d", action="store_true")
run(p, ["--c", "5", "--d"])
run(p, ["--d", "--c", "05"])

# ---- subparsers ----
print("==== subparsers")
p = argparse.ArgumentParser(prog="top")
p.add_argument("--v", action="store_true")
sub = p.add_subparsers(dest="cmd", help="what to do")
a = sub.add_parser("add", aliases=["a", "plus"], help="add things")
a.add_argument("nums", nargs="+", type=int)
a.add_argument("--v", action="count", default=0)
r = sub.add_parser("rm", help="remove")
r.add_argument("-f", action="store_true")
r.set_defaults(fn="remove")
for args in [["add", "1", "2"], ["a", "3"], ["plus", "4", "--v"], ["--v", "add", "1", "--v", "--v"], ["rm"], ["rm", "-f", "extra"],
             [], ["nope"], ["add"], ["--v"], ["ad", "1"], ["rm", "--", "x"]]:
    run(p, args)
print(sorted(sub.choices), sub.dest, sub.metavar, type(sub).__name__)
p = argparse.ArgumentParser(prog="top2")
sub = p.add_subparsers(dest="cmd", required=True)
sub.add_parser("one")
sub.add_parser("two", aliases=["2"])
run(p, [])
p = argparse.ArgumentParser(prog="top3")
sub = p.add_subparsers(required=True)
sub.add_parser("one")
run(p, [])
p = argparse.ArgumentParser(prog="top4")
sub = p.add_subparsers(title="cmds", dest="c", metavar="{things}", required=True)
sub.add_parser("one")
run(p, [])
run(p, ["x"])
p = argparse.ArgumentParser(prog="top5")
p.add_argument("pre")
sub = p.add_subparsers(dest="cmd")
s1 = sub.add_parser("go")
s1.add_argument("pre")
s1.add_argument("--deep", default="d")
sub2 = s1.add_subparsers(dest="deeper")
s2 = sub2.add_parser("in")
s2.add_argument("x", type=int)
for args in [["P", "go", "Q", "in", "5"], ["P", "go", "Q"], ["P", "go", "Q", "in", "x"], ["P"], ["P", "go"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="top6")
sub = p.add_subparsers(dest="cmd", parser_class=argparse.ArgumentParser, prog="custom prog")
s = sub.add_parser("x", prog="explicit", description="desc", add_help=False)
s.add_argument("y")
s2 = sub.add_parser("z")
s2.add_argument("w")
run(p, ["x"])
run(p, ["z"])
print(s.prog, s2.prog)
p = argparse.ArgumentParser(prog="top7")
p.add_argument("--o", default="parent")
sub = p.add_subparsers()
s = sub.add_parser("c")
s.add_argument("--o", default="child")
s.set_defaults(extra=1)
run(p, ["--o", "P", "c"])
run(p, ["c", "--o", "C"])
run(p, ["c"])
p = argparse.ArgumentParser(prog="top8")
sub = p.add_subparsers(dest="cmd")
s = sub.add_parser("k")
s.add_argument("--kk")
print(p.parse_known_args(["k", "--kk", "1", "--unknown", "u"]))
run(p, ["k", "--unknown"])
err(lambda: sub.add_parser("k"))
err(lambda: sub.add_parser("new", aliases=["k"]))
err(lambda: p.add_subparsers())

# ---- parse_known_args ----
print("==== parse_known_args")
p = argparse.ArgumentParser(prog="kn")
p.add_argument("--a")
p.add_argument("-b", action="store_true")
p.add_argument("pos", nargs="?")
for args in [["--a", "1", "--c", "x", "y", "z"], ["-bq"], ["-qb"], ["--c=3", "--a=2"], ["-b", "--", "--c"], ["--ab"], ["x", "y", "--zz", "-1"]]:
    run(p, args, "parse_known_args")
p = argparse.ArgumentParser(prog="kn2")
p.add_argument("--opt", nargs=2)
run(p, ["--opt", "a", "--x"], "parse_known_args")

# ---- intermixed ----
print("==== intermixed")
p = argparse.ArgumentParser(prog="im")
p.add_argument("--a")
p.add_argument("-b", action="store_true")
p.add_argument("cmd")
p.add_argument("rest", nargs="*", type=int)
for args in [["c", "1", "--a", "x", "2", "-b", "3"], ["--a", "x", "c"], ["c", "1", "--zz", "2"], [], ["c", "x"]]:
    run(p, args, "parse_intermixed_args")
run(p, ["c", "1", "--zz", "2"], "parse_known_intermixed_args")
p = argparse.ArgumentParser(prog="im2")
p.add_argument("x", nargs=argparse.REMAINDER)
run(p, ["a"], "parse_intermixed_args")
p = argparse.ArgumentParser(prog="im3")
p.add_subparsers().add_parser("s")
run(p, ["s"], "parse_intermixed_args")
p = argparse.ArgumentParser(prog="im4")
m = p.add_mutually_exclusive_group()
m.add_argument("--a", action="store_true")
m.add_argument("pos", nargs="?")
run(p, ["x"], "parse_intermixed_args")
run(p, ["--a", "x"], "parse_intermixed_args")
p = argparse.ArgumentParser(prog="im5")
p.add_argument("first")
p.add_argument("second", nargs="?", default="S")
p.add_argument("--o", nargs="?")
run(p, ["1", "--o", "2"], "parse_intermixed_args")
run(p, ["1", "--o", "--", "2"], "parse_intermixed_args")

# ---- conflicts ----
print("==== conflicts")
p = argparse.ArgumentParser(prog="cf")
p.add_argument("-x", "--ex")
err(lambda: p.add_argument("-x"))
err(lambda: p.add_argument("--ex", "-y"))
err(lambda: p.add_argument("-h"))
p = argparse.ArgumentParser(prog="cf2", conflict_handler="resolve")
p.add_argument("-x", "--ex", help="first")
p.add_argument("--ex", help="second")
p.add_argument("-x", help="third")
p.add_argument("-h", "--help", action="store_true", help="my help")
run(p, ["-x", "1", "--ex", "2", "-h"])
print([a.option_strings for a in p._actions])
parent = argparse.ArgumentParser(add_help=False)
parent.add_argument("--p", default="parent")
g = parent.add_argument_group("pg")
g.add_argument("--q")
m = parent.add_mutually_exclusive_group()
m.add_argument("--m1", action="store_true")
m.add_argument("--m2", action="store_true")
parent.set_defaults(pd=1)
child = argparse.ArgumentParser(prog="child", parents=[parent])
child.add_argument("--c")
run(child, ["--p", "x", "--m1", "--q", "y"])
run(child, ["--m1", "--m2"])
err(lambda: argparse.ArgumentParser(parents=[parent, parent]))
err(lambda: argparse.ArgumentParser(parents=[argparse.ArgumentParser()]))
child2 = argparse.ArgumentParser(prog="child2", parents=[parent, argparse.ArgumentParser(add_help=False)], conflict_handler="resolve")
run(child2, [])

# ---- exit_on_error and ArgumentError ----
print("==== exit_on_error")
p = argparse.ArgumentParser(prog="ne", exit_on_error=False)
p.add_argument("--i", type=int)
p.add_argument("--c", choices=["a"])
p.add_argument("--r", required=True)
p.add_argument("pos", nargs="?")
m = p.add_mutually_exclusive_group()
m.add_argument("--m", action="store_true")
m.add_argument("--n", action="store_true")
for args in [["--i", "x"], ["--c", "b"], [], ["--r", "1", "a", "b"], ["--r", "1", "--m", "--n"], ["--r", "1", "--nope"], ["--r"],
             ["--r", "1", "--i"]]:
    try:
        print(args, p.parse_args(args))
    except argparse.ArgumentError as e:
        print(args, "ArgumentError:", e, "|", e.argument_name, "|", e.message)
sub = p.add_subparsers(dest="s")
sub.add_parser("one")
try:
    p.parse_args(["--r", "1", "two"])
except argparse.ArgumentError as e:
    print("ArgumentError:", e)
e = argparse.ArgumentError(None, "plain")
print(e, repr(e.argument_name), e.args)
act = argparse.ArgumentParser().add_argument("--who", "-w", metavar="W")
print(argparse.ArgumentError(act, "msg"))
act = argparse.ArgumentParser().add_argument("pos")
print(argparse.ArgumentError(act, "msg"))
act = argparse.ArgumentParser().add_argument("pos", metavar="PM")
print(argparse.ArgumentError(act, "msg"))
print(isinstance(argparse.ArgumentError(None, "x"), Exception), argparse.ArgumentTypeError.__mro__[1].__name__)

# ---- suggest_on_error ----
print("==== suggestions")
p = argparse.ArgumentParser(prog="sg", suggest_on_error=True)
p.add_argument("--color", choices=["red", "green", "blue"])
p.add_argument("--n", type=int, choices=[10, 20])
sub = p.add_subparsers(dest="cmd")
sub.add_parser("commit")
sub.add_parser("checkout")
for args in [["--color", "gren"], ["--color", "Red"], ["--color", "zzzz"], ["--n", "21"], ["comit"], ["chekout"], ["xyz"]]:
    run(p, args)
p = argparse.ArgumentParser(prog="sg2")
p.add_argument("--color", choices=["red", "green"])
run(p, ["--color", "gren"])
p.suggest_on_error = True
run(p, ["--color", "gren"])

# ---- custom actions ----
print("==== custom actions")
class Store2(argparse.Action):
    def __init__(self, option_strings, dest, nargs=None, **kwargs):
        if nargs is not None:
            raise ValueError("nargs not allowed")
        super().__init__(option_strings, dest, **kwargs)
    def __call__(self, parser, namespace, values, option_string=None):
        print("  call", self.dest, repr(values), repr(option_string))
        setattr(namespace, self.dest, (values, option_string))
class Collect(argparse.Action):
    def __call__(self, parser, namespace, values, option_string=None):
        items = getattr(namespace, self.dest) or []
        setattr(namespace, self.dest, items + [values])
class Bad(argparse.Action):
    def __call__(self, parser, namespace, values, option_string=None):
        raise argparse.ArgumentError(self, "this is bad: %s" % values)
class Fmt(argparse.Action):
    def format_usage(self):
        return "FMT"
    def __call__(self, parser, namespace, values, option_string=None):
        setattr(namespace, self.dest, "fmt")
p = argparse.ArgumentParser(prog="ca")
p.add_argument("--s", action=Store2)
p.add_argument("pos", action=Store2, nargs=None)
p.add_argument("--c", action=Collect, nargs="*")
p.add_argument("--b", action=Bad)
p.add_argument("--fmt", "-F", action=Fmt, nargs=0)
for args in [["--s", "x", "P"], ["P", "--c", "1", "2", "--c"], ["P", "--b", "zz"], ["P", "-F"]]:
    run(p, args)
err(lambda: p.add_argument("--q", action=Store2, nargs=2))
print(repr(p._actions[1]))
print(p._actions[-1].format_usage(), p._actions[1].format_usage())
print(argparse.Action(["-a", "--all"], "all").format_usage())

# ---- BooleanOptionalAction ----
print("==== BooleanOptionalAction")
p = argparse.ArgumentParser(prog="bo")
p.add_argument("--feature", action=argparse.BooleanOptionalAction)
p.add_argument("--x", "-X", action=argparse.BooleanOptionalAction, default=True, help="xx")
p.add_argument("--quiet-mode", action=argparse.BooleanOptionalAction, default=False, help="q %(default)s")
for args in [[], ["--feature"], ["--no-feature"], ["--no-x", "-X"], ["--no-quiet"], ["--no-feature=1"], ["--feat"], ["--no-fe"]]:
    run(p, args)
print(p.format_help())
print(repr(p._actions[1]))
err(lambda: p.add_argument("--no-y", action=argparse.BooleanOptionalAction))
err(lambda: p.add_argument("pos", action=argparse.BooleanOptionalAction))
p2 = argparse.ArgumentParser(prog="bo2", prefix_chars="+")
p2.add_argument("+f", "++flag", action=argparse.BooleanOptionalAction)
run(p2, ["++no-flag"])
run(p2, ["++flag"])

# ---- help and version actions ----
print("==== help and version")
p = argparse.ArgumentParser(prog="hv")
p.add_argument("-V", "--version", action="version", version="%(prog)s 1.0 (%(prog)s)")
p.add_argument("--ver2", action="version")
p.add_argument("--x")
run(p, ["-V"])
run(p, ["--x", "1", "--version", "--nope"])
run(p, ["--ver2"])
run(p, ["-h", "--x"])
run(p, ["--he"])
run(p, ["--help=1"])
p = argparse.ArgumentParser(prog="hv2", add_help=False)
p.add_argument("-?", action="help", help="show help")
run(p, ["-?"])
run(p, ["-h"])

# ---- Namespace ----
print("==== Namespace")
ns = argparse.Namespace(a=1, b=[2])
print(ns, repr(ns), ns == argparse.Namespace(b=[2], a=1), ns != argparse.Namespace(a=1), ns == 1, "a" in ns, "z" in ns)
print(vars(ns), argparse.Namespace(), argparse.Namespace(**{"x y": 1, "_z": 2, "k": 3}))
print(type(argparse.Namespace.__hash__))

# ---- building errors ----
print("==== building")
p = argparse.ArgumentParser(prog="bld")
for kwargs in [dict(nargs=0), dict(nargs=-1), dict(nargs="x"), dict(action="nope"), dict(action="store_true", nargs=1),
               dict(action="store_const"), dict(action="append", nargs=0), dict(const=1), dict(const=1, nargs="*"),
               dict(type="notcallable"), dict(type=list), dict(help="%(nope)s"), dict(help="%(default)d"), dict(foo=1),
               dict(nargs=2, metavar=("A",)), dict(nargs="+", metavar=("A", "B", "C")), dict(nargs="*", metavar=("A", "B", "C")),
               dict(action="count", nargs=1), dict(action="help", nargs=1), dict(action="extend", nargs=0), dict(action="version", nargs=1),
               dict(choices=1), dict(nargs=argparse.PARSER), dict(nargs="..."), dict(action="append_const"), dict(required=True, action="help")]:
    err(lambda: p.add_argument("--opt", **kwargs))
err(lambda: p.add_argument("pos", required=True))
err(lambda: p.add_argument("pos", required=False))
err(lambda: p.add_argument("pos", dest="d"))
err(lambda: p.add_argument("pos", "other"))
err(lambda: p.add_argument("x", action="store_true"))
err(lambda: p.add_argument("bad", "--worse"))
err(lambda: p.add_argument("--good", "bad"))
err(lambda: p.add_argument())
err(lambda: p.add_argument(dest="d"))
err(lambda: p.add_argument("-", dest="d"))
err(lambda: p.add_argument("--", dest="d"))
err(lambda: p.add_argument("---x"))
err(lambda: p.add_argument("-x-y"))
err(lambda: p.add_argument("--with-dash", "-w"))
err(lambda: p.add_argument(1))
err(lambda: argparse.ArgumentParser(conflict_handler="other").add_argument("--a"))
err(lambda: argparse.ArgumentParser(parents=[1]))
err(lambda: argparse.ArgumentParser(formatter_class=1).format_help())
err(lambda: argparse.ArgumentParser(1, 2, 3))
err(lambda: argparse.ArgumentParser(nope=1))
err(lambda: argparse.ArgumentParser().add_argument_group(1, 2, 3, 4))
err(lambda: argparse.ArgumentParser().add_mutually_exclusive_group(nope=1))
act = p.add_argument("--with-dash3", "-W", "--with-dash-2")
print(act.dest, act.option_strings, act.metavar, act.nargs, act.required)
act = p.add_argument("-a", "-b")
print(act.dest)
act = p.add_argument("-c", "--cc", dest="seen.dot")
print(act.dest)
run(p, ["--cc", "x"])
print(repr(p.add_argument("posit", nargs="+", type=int, help="h", metavar="P")))
print(repr(p.add_argument("--flag", action="store_true")))
print(repr(p.add_argument("--app", action="append_const", const=3, dest="apps")))
print(repr(p.add_argument("--cnt", action="count")))
print(repr(p.add_argument("--ver", action="version", version="1")))
print(repr(p.add_argument("--ext", action="extend", nargs="+")))
print(repr(p._actions[0]))
print(repr(argparse.ArgumentParser(prog="R", usage="u", description="d", epilog="e")))
print(argparse.SUPPRESS, argparse.OPTIONAL, argparse.ZERO_OR_MORE, argparse.ONE_OR_MORE, argparse.PARSER, argparse.REMAINDER)

# ---- the parser's own error, exit and _print_message ----
print("==== error and exit")
class Watch(argparse.ArgumentParser):
    def error(self, message):
        print("  error():", message)
        raise RuntimeError(message)
    def exit(self, status=0, message=None):
        print("  exit():", status, repr(message))
        raise RuntimeError("exit")
p = Watch(prog="watch")
p.add_argument("--n", type=int)
p.add_argument("--v", action="version", version="V")
for args in [["--n", "x"], ["--v"], ["-h"], ["extra"]]:
    try:
        old = sys.stdout
        sys.stdout = io.StringIO()
        try:
            p.parse_args(args)
        finally:
            got = sys.stdout.getvalue()
            sys.stdout = old
        print(" got", repr(got[:40]))
    except RuntimeError as e:
        sys.stdout = old
        print(" RuntimeError", e)
p = argparse.ArgumentParser(prog="ex")
old_err = sys.stderr
sys.stderr = io.StringIO()
for status, message in [(0, None), (3, "three\n"), ("text", None), (None, "msg")]:
    try:
        p.exit(status, message)
    except SystemExit as e:
        print("exit", repr(e.code), repr(sys.stderr.getvalue()))
try:
    p.error("my problem")
except SystemExit as e:
    print("error", repr(e.code), repr(sys.stderr.getvalue()))
sys.stderr = old_err
buf = io.StringIO()
p.print_usage(buf)
p.print_help(buf)
print(repr(buf.getvalue()))
p.add_argument("--dep", deprecated=True)
p.add_argument("dpos", nargs="?", deprecated=True)
p.add_argument("--dep2", action="store_true", deprecated=True)
sub = p.add_subparsers(dest="s")
sub.add_parser("old", deprecated=True)
sub.add_parser("new")
for args in [["--dep", "1", "--dep", "2"], ["--dep2", "x"], ["old"], ["x", "new"]]:
    run(p, args)
