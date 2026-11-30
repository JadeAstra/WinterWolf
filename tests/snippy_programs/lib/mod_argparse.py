# argparse: positionals and options of every action and nargs, types, choices, defaults, short
# options run together, abbreviations, negative numbers, "--", groups (plain, mutually exclusive,
# required), subcommands, parents, conflicts resolved, the help formatters, help wrapped to the
# width (COLUMNS), long usage lines wrapped, BooleanOptionalAction, a program's own Action and
# type, version, parse_known_args, parse_intermixed_args, Namespace, arguments read from a file,
# deprecated arguments, suggestions, and the errors in CPython's words (what would go to stderr
# caught, SystemExit's code shown).
import argparse
import io
import os
import sys

os.environ.pop("COLUMNS", None)

def run(parser, args):
    old_out, old_err = sys.stdout, sys.stderr
    sys.stdout, sys.stderr = io.StringIO(), io.StringIO()
    code = None
    result = None
    try:
        result = parser.parse_args(args)
    except SystemExit as e:
        code = e.code
    finally:
        out, err = sys.stdout.getvalue(), sys.stderr.getvalue()
        sys.stdout, sys.stderr = old_out, old_err
    if code is not None:
        print("exit", code)
    if out:
        print("out:", out, end="")
    if err:
        print("err:", err, end="")
    if result is not None:
        print(result)

def err(f):
    try:
        f()
    except (TypeError, ValueError, argparse.ArgumentError) as e:
        print(type(e).__name__ + ":", e)

# ---- The basics ----
p = argparse.ArgumentParser(prog="tool", description="Does things with files.", epilog="See the manual for more.")
p.add_argument("source", help="where to read from")
p.add_argument("dest", nargs="?", default="out.txt", help="where to write (default: %(default)s)")
p.add_argument("-n", "--count", type=int, default=1, help="how many times")
p.add_argument("-v", "--verbose", action="count", default=0, help="say more")
p.add_argument("-q", "--quiet", action="store_true", help="say less")
p.add_argument("--no-color", dest="color", action="store_false", help="plain output")
p.add_argument("--mode", choices=["fast", "slow", "safe"], default="safe", help="one of %(choices)s")
p.add_argument("-I", "--include", action="append", metavar="DIR", help="a folder to search")
p.add_argument("--tag", action="append_const", const="t", dest="tags", help="add a tag")
p.add_argument("--point", nargs=2, type=float, metavar=("X", "Y"), help="a place")
p.add_argument("--names", nargs="*", default=[], help="any number of names")
p.add_argument("--extra", action="extend", nargs="+", help="more items")
p.add_argument("--level", nargs="?", const="high", default="low", help="a level, %(const)s when given alone")
p.add_argument("--hidden", help=argparse.SUPPRESS)
run(p, ["a.txt"])
run(p, ["a.txt", "b.txt", "-n", "3", "-vvv", "--quiet", "--no-color", "--mode=fast"])
run(p, ["-I", "x", "-Iy", "--include=z", "--tag", "--tag", "--point", "1.5", "-2", "src"])
run(p, ["src", "--names", "a", "b", "--extra", "1", "2", "--extra", "3", "--level"])
run(p, ["src", "--level", "mid", "--names", "--count=7", "--verb", "--hidden", "h"])
run(p, ["-h"])
print(repr(p.format_usage()))
run(p, [])
run(p, ["a", "b", "c"])
run(p, ["a", "-n", "x"])
run(p, ["a", "--mode", "medium"])
run(p, ["a", "--point", "1"])
run(p, ["a", "--nope"])
run(p, ["a", "-n"])
run(p, ["a", "--quiet=yes"])
run(p, ["a", "-qz"])

# ---- Short options run together, negative numbers, -- ----
p = argparse.ArgumentParser(prog="short")
p.add_argument("-a", action="store_true")
p.add_argument("-b", action="store_true")
p.add_argument("-c", type=int)
p.add_argument("nums", nargs="*", type=float)
run(p, ["-abc5", "1", "-2", "-3.5"])
run(p, ["-ac", "-4", "--", "-a", "7"])
run(p, ["-ab", "-c=9"])
p2 = argparse.ArgumentParser(prog="neg")
p2.add_argument("-1", dest="one", action="store_true")
p2.add_argument("x", nargs="?")
run(p2, ["-1"])
run(p2, ["-2"])

# ---- Abbreviations ----
p = argparse.ArgumentParser(prog="abbrev")
p.add_argument("--verbose", action="store_true")
p.add_argument("--version-file")
run(p, ["--verb", "--version-f", "v"])
run(p, ["--ver"])
p = argparse.ArgumentParser(prog="noabbrev", allow_abbrev=False)
p.add_argument("--verbose", action="store_true")
run(p, ["--verb"])

# ---- Groups ----
p = argparse.ArgumentParser(prog="groups")
g = p.add_argument_group("network", "How to connect.")
g.add_argument("--host", default="localhost")
g.add_argument("--port", type=int, default=80)
m = p.add_mutually_exclusive_group()
m.add_argument("--json", action="store_true", help="JSON out")
m.add_argument("--xml", action="store_true", help="XML out")
r = p.add_mutually_exclusive_group(required=True)
r.add_argument("--read", action="store_true")
r.add_argument("--write", action="store_true")
run(p, ["--read", "--json", "--port", "8080"])
run(p, ["--read", "--json", "--xml"])
run(p, ["--json"])
run(p, ["--help"])
err(lambda: m.add_argument("--required-one", required=True))
err(lambda: g.add_argument_group("inner"))
err(lambda: m.add_mutually_exclusive_group())

# ---- Subcommands ----
p = argparse.ArgumentParser(prog="git")
p.add_argument("--debug", action="store_true")
sub = p.add_subparsers(dest="command", title="commands", description="What to do.", help="the command to run")
c = sub.add_parser("commit", help="record changes", aliases=["ci"])
c.add_argument("-m", "--message", required=True)
c.add_argument("--amend", action="store_true")
c.set_defaults(func="do_commit")
s = sub.add_parser("status", help="show the state")
s.add_argument("paths", nargs="*")
s.set_defaults(func="do_status")
run(p, ["commit", "-m", "first"])
run(p, ["--debug", "ci", "--amend", "-m", "x"])
run(p, ["status", "a", "b"])
run(p, [])
run(p, ["push"])
run(p, ["commit"])
run(p, ["-h"])
run(p, ["commit", "-h"])
err(lambda: p.add_subparsers())
err(lambda: sub.add_parser("status"))
p = argparse.ArgumentParser(prog="req")
sub = p.add_subparsers(dest="cmd", required=True, metavar="CMD")
sub.add_parser("go")
run(p, [])
run(p, ["go"])

# ---- Parents and conflicts ----
base = argparse.ArgumentParser(add_help=False)
base.add_argument("--config", default="cfg.ini")
base.set_defaults(loaded=True)
p = argparse.ArgumentParser(prog="child", parents=[base])
p.add_argument("--fast", action="store_true")
run(p, ["--fast"])
p = argparse.ArgumentParser(prog="resolve", conflict_handler="resolve")
p.add_argument("-x", "--ex", help="first")
p.add_argument("-x", help="second")
run(p, ["-h"])
p = argparse.ArgumentParser(prog="conflict")
p.add_argument("-x")
err(lambda: p.add_argument("-x"))
err(lambda: p.add_argument("--y", "-x"))

# ---- The help formatters, and the width ----
text = """First line of a description
  that is indented by hand.

A second paragraph."""
for cls in [argparse.HelpFormatter, argparse.RawDescriptionHelpFormatter, argparse.RawTextHelpFormatter, argparse.ArgumentDefaultsHelpFormatter,
            argparse.MetavarTypeHelpFormatter]:
    p = argparse.ArgumentParser(prog="fmt", description=text, formatter_class=cls)
    p.add_argument("--size", type=int, default=10, help="the size\n  in units")
    p.add_argument("--name", type=str, help="a name")
    p.add_argument("files", nargs="*", type=str, help="the files")
    print("----", cls.__name__)
    print(p.format_help(), end="")
long_help = "This option has a rather long help text which must be wrapped onto several lines, because it does not fit in the width that the formatter has."
for columns in ["60", "100", "30"]:
    os.environ["COLUMNS"] = columns
    p = argparse.ArgumentParser(prog="wrap", description=long_help)
    p.add_argument("--a-very-long-option-name-indeed", metavar="SOME_VALUE", help=long_help)
    p.add_argument("-s", help=long_help)
    print("---- COLUMNS", columns)
    print(p.format_help(), end="")
del os.environ["COLUMNS"]
p = argparse.ArgumentParser(prog="a_program_with_a_long_name")
for i in range(12):
    p.add_argument("--option-%d" % i, metavar="VALUE%d" % i)
p.add_argument("first_input")
p.add_argument("second_input", nargs="+")
print(p.format_usage(), end="")
p = argparse.ArgumentParser(prog="a" * 70)
p.add_argument("--one")
p.add_argument("--two")
p.add_argument("pos")
print(p.format_usage(), end="")
p = argparse.ArgumentParser(prog="custom", usage="%(prog)s [options] FILE")
p.add_argument("file")
print(p.format_help(), end="")

# ---- BooleanOptionalAction, a program's own Action and type, version ----
class Upper(argparse.Action):
    def __init__(self, option_strings, dest, **kwargs):
        super().__init__(option_strings, dest, **kwargs)
    def __call__(self, parser, namespace, values, option_string=None):
        setattr(namespace, self.dest, values.upper() + " via " + str(option_string))

def even(s):
    n = int(s)
    if n % 2:
        raise argparse.ArgumentTypeError("%r is not even" % s)
    return n

p = argparse.ArgumentParser(prog="own")
p.add_argument("--feature", action=argparse.BooleanOptionalAction, default=True, help="use the feature")
p.add_argument("--shout", action=Upper)
p.add_argument("--even", type=even)
p.add_argument("--version", action="version", version="%(prog)s 2.5")
run(p, ["--no-feature", "--shout", "hi", "--even", "4"])
run(p, ["--feature"])
run(p, ["--even", "3"])
run(p, ["--version"])
run(p, ["-h"])
print(repr(p._actions[1]))
err(lambda: argparse.ArgumentParser().add_argument("--no-x", action=argparse.BooleanOptionalAction))

# ---- parse_known_args, parse_intermixed_args ----
p = argparse.ArgumentParser(prog="known")
p.add_argument("--a")
p.add_argument("files", nargs="*")
print(p.parse_known_args(["--a", "1", "--b", "2", "f"]))
run(p, ["x", "--a", "1", "y"])
print(p.parse_intermixed_args(["x", "--a", "1", "y"]))
print(p.parse_known_intermixed_args(["x", "--z", "--a", "1", "y"]))

# ---- Namespace ----
ns = argparse.Namespace(a=1, b="two")
print(ns, ns == argparse.Namespace(a=1, b="two"), ns == argparse.Namespace(a=1), "a" in ns, "c" in ns, vars(ns))
ns.c = [3]
print(repr(ns), argparse.Namespace(**{"not valid": 1, "ok": 2}))
p = argparse.ArgumentParser(prog="into")
p.add_argument("--x", default="d")
target = argparse.Namespace(x="kept", y=0)
print(p.parse_args([], namespace=target) is target, target)
p.set_defaults(x="changed", z=5)
print(p.get_default("x"), p.get_default("z"), p.get_default("nope"), p.parse_args([]))

# ---- Arguments from a file ----
with open("mod_argparse_args.txt", "w") as f:
    f.write("--a\nfrom file\nlast\n")
p = argparse.ArgumentParser(prog="fromfile", fromfile_prefix_chars="@")
p.add_argument("--a")
p.add_argument("rest", nargs="*")
run(p, ["first", "@mod_argparse_args.txt"])
os.remove("mod_argparse_args.txt")
run(p, ["@no_such_file.txt"])

# ---- Other prefix characters, deprecated, suggestions, exit_on_error ----
p = argparse.ArgumentParser(prog="plus", prefix_chars="-+")
p.add_argument("+f", action="store_true")
p.add_argument("++bar")
run(p, ["+f", "++bar", "B"])
run(p, ["-h"])
p = argparse.ArgumentParser(prog="old")
p.add_argument("--old", deprecated=True)
p.add_argument("pos", nargs="?", deprecated=True)
run(p, ["--old", "1", "--old", "2", "p"])
p = argparse.ArgumentParser(prog="suggest", suggest_on_error=True)
p.add_argument("--color", choices=["red", "green", "blue"])
run(p, ["--color", "gren"])
run(p, ["--color", "zzz"])
p = argparse.ArgumentParser(prog="noexit", exit_on_error=False)
p.add_argument("--n", type=int)
p.add_argument("--req", required=True)
err(lambda: p.parse_args(["--n", "x"]))
err(lambda: p.parse_args([]))
err(lambda: p.parse_args(["--req", "1", "extra"]))

# ---- The parser's own error and exit, overridden ----
class Quiet(argparse.ArgumentParser):
    def error(self, message):
        raise RuntimeError("bad: " + message)
p = Quiet(prog="quiet")
p.add_argument("x", type=int)
try:
    p.parse_args(["y"])
except RuntimeError as e:
    print(e)

# ---- Errors in building a parser ----
p = argparse.ArgumentParser(prog="build")
err(lambda: p.add_argument("--x", nargs=0))
err(lambda: p.add_argument("--x", action="nope"))
err(lambda: p.add_argument("pos", required=True))
err(lambda: p.add_argument("pos", dest="d"))
err(lambda: p.add_argument("x", action="store_true"))
err(lambda: p.add_argument("--x", const=1))
err(lambda: p.add_argument("bad", "--worse"))
err(lambda: p.add_argument("--p", nargs=2, metavar=("A", "B", "C")))
err(lambda: p.add_argument("--q", type="notcallable"))
err(lambda: p.add_argument("--h2", help="%(nope)s"))
err(lambda: p.add_argument("--z", foo=1))
err(lambda: argparse.ArgumentParser(conflict_handler="other"))
err(lambda: argparse.ArgumentParser(parents=[1]))
print(argparse.ArgumentParser().prog, repr(argparse.ArgumentParser(prog="r", description="d")))
print(argparse.SUPPRESS, argparse.OPTIONAL, argparse.ZERO_OR_MORE, argparse.ONE_OR_MORE, argparse.PARSER, argparse.REMAINDER)
e = argparse.ArgumentError(None, "plain")
print(e, e.argument_name, e.message, str(argparse.ArgumentTypeError("t")))

# ---- More: REMAINDER, A... by hand, string defaults through the type, range and dict choices,
# argument_default, a formatter of the program's own, FileType, colours ----
p = argparse.ArgumentParser(prog="rem")
p.add_argument("--x", type=int, default="5")
p.add_argument("cmd")
p.add_argument("rest", nargs=argparse.REMAINDER)
run(p, ["ls", "-l", "--x", "3"])
run(p, ["--x", "2", "ls"])
p = argparse.ArgumentParser(prog="choices")
p.add_argument("--n", type=int, choices=range(1, 4))
p.add_argument("--k", choices={"a": 1, "b": 2})
p.add_argument("--m", nargs="*", metavar=("FIRST", "MORE"))
run(p, ["--n", "2", "--k", "b", "--m", "x", "y", "z"])
run(p, ["--n", "7"])
run(p, ["-h"])
p = argparse.ArgumentParser(prog="sup", argument_default=argparse.SUPPRESS)
p.add_argument("--a")
p.add_argument("--b", default=1)
run(p, ["--a", "x"])
run(p, [])
class Narrow(argparse.HelpFormatter):
    def __init__(self, prog):
        super().__init__(prog, max_help_position=10, width=40)
    def _split_lines(self, text, width):
        return [line.upper() for line in super()._split_lines(text, width)]
p = argparse.ArgumentParser(prog="narrow", formatter_class=Narrow, description="a description of some length for the narrow formatter")
p.add_argument("--opt", help="help that is long enough to be wrapped by the formatter")
print(p.format_help(), end="")
p = argparse.ArgumentParser(prog="files")
p.add_argument("out", type=argparse.FileType("w"))
ns = p.parse_args(["-"])
print(ns.out is sys.stdout, repr(argparse.FileType("rb", 0, encoding="utf-8")))
os.environ["FORCE_COLOR"] = "1"
p = argparse.ArgumentParser(prog="colors", description="In colour.")
p.add_argument("-v", "--verbose", action="store_true", help="say more")
p.add_argument("--level", type=int, help="a level")
p.add_argument("name", help="a name")
print(repr(p.format_help()))
print(repr(p.format_usage()))
del os.environ["FORCE_COLOR"]
p = argparse.ArgumentParser(prog="nodest")
sub = p.add_subparsers()
sub.add_parser("one")
run(p, ["two"])
print(p.parse_args(["one"]))
# gc stress: leave out (argparse is a large library of Python classes: under GC stress each forced collection walks them all, one parser taking 19 s and this program past 600 s; nothing more for the collector than the other programs)
