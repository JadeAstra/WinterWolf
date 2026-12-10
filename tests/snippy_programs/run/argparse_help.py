# argparse, help: the five formatters at several widths, usage lines and their wrapping (long
# option lists, long program names, mutually exclusive groups, metavar tuples, positionals that
# do not fit), help strings with %-fields, suppressed arguments and groups, subcommands' help,
# description and epilog, format_usage and format_help, print_usage and print_help, the help
# an error gives, and a formatter of the program's own.
import argparse
import io
import os
import sys

os.environ.pop("COLUMNS", None)
os.environ.pop("FORCE_COLOR", None)
os.environ.pop("PYTHON_COLORS", None)

def show(p, title):
    print("----", title)
    print(p.format_help(), end="")
    print("[usage]", repr(p.format_usage()))

def build(formatter, columns):
    if columns is None:
        os.environ.pop("COLUMNS", None)
    else:
        os.environ["COLUMNS"] = str(columns)
    p = argparse.ArgumentParser(prog="tool", formatter_class=formatter,
                                description="""Process the given files in one of several ways.  The text of this
description is long enough to wrap,   and has    odd spacing.

    An indented paragraph
    that keeps its lines in the raw formatters.""",
                                epilog="Epilog: %(prog)s ends here. A second sentence that makes the epilog long enough to wrap at the narrow widths.")
    p.add_argument("files", nargs="+", type=str, help="the files to read, of which there are %(nargs)s")
    p.add_argument("out", nargs="?", default="-", help="where to write (default %(default)r)")
    p.add_argument("-n", "--number", type=int, default=3, metavar="N", help="how many, %(type)s, default %(default)s")
    p.add_argument("-r", "--ratio", type=float, default=0.5, help="a ratio\nwith a line break")
    p.add_argument("--mode", choices=["fast", "slow"], default="fast", help="mode in %(choices)s")
    p.add_argument("-q", action="store_true", help="quiet, %(const)s when given")
    p.add_argument("--keys", nargs="*", default=[], help="keys")
    p.add_argument("--pair", nargs=2, metavar=("K", "V"), help="a pair")
    p.add_argument("--opt", nargs="?", const="c", help="optional value")
    p.add_argument("--no-help-text")
    p.add_argument("--hidden", help=argparse.SUPPRESS)
    p.add_argument("--percent", help="100%% sure, %(dest)s and %(option_strings)s and %(metavar)s and %(required)s")
    p.add_argument("--a-very-long-option-name-that-will-not-fit", metavar="VALUE_TOO", help="short help")
    g = p.add_argument_group("output", "Options about the output.\n  Indented second line.")
    g.add_argument("--color", action=argparse.BooleanOptionalAction, default=True, help="colour it")
    g.add_argument("-v", "--verbose", action="count", default=0, help="more, default %(default)s")
    g2 = p.add_argument_group("empty group", "this group has nothing shown")
    g2.add_argument("--secret", help=argparse.SUPPRESS)
    return p

for formatter in [argparse.HelpFormatter, argparse.RawDescriptionHelpFormatter, argparse.RawTextHelpFormatter,
                  argparse.ArgumentDefaultsHelpFormatter, argparse.MetavarTypeHelpFormatter]:
    for columns in [None, 50, 120]:
        try:
            show(build(formatter, columns), "%s COLUMNS=%s" % (formatter.__name__, columns))
        except Exception as e:
            print("----", formatter.__name__, columns, type(e).__name__, e)
for columns in [10, 22, 33, 1, 0, -5, "x"]:
    os.environ["COLUMNS"] = str(columns)
    p = argparse.ArgumentParser(prog="small", description="A description of a few words.")
    p.add_argument("--long-option", "-l", metavar="VAL", help="a help text of a few words")
    p.add_argument("pos", help="positional help")
    show(p, "small COLUMNS=%s" % columns)
os.environ.pop("COLUMNS", None)
for columns in [None, 40]:
    if columns is None:
        os.environ.pop("COLUMNS", None)
    else:
        os.environ["COLUMNS"] = str(columns)
    p = argparse.ArgumentParser(prog="mt", formatter_class=argparse.MetavarTypeHelpFormatter, description="Types as metavars.")
    p.add_argument("--count", type=int, default=1, help="a count of things, %(default)s")
    p.add_argument("--ratio", "-r", type=float, nargs=2)
    p.add_argument("--maybe", type=str, nargs="?", help="maybe a string")
    p.add_argument("--flag", action="store_true", help="a flag")
    p.add_argument("names", type=str, nargs="*")
    p.add_argument("first", type=int, help="the first")
    show(p, "MetavarType COLUMNS=%s" % columns)
os.environ.pop("COLUMNS", None)

# ---- usage wrapping ----
print("==== usage")
def usage_of(prog, adder, **kw):
    p = argparse.ArgumentParser(prog=prog, **kw)
    adder(p)
    print(p.format_usage(), end="")
    return p
def many_options(p):
    for i in range(10):
        p.add_argument("--option-%d" % i, metavar="VALUE%d" % i)
    p.add_argument("first_input")
    p.add_argument("second_input", nargs="+")
    p.add_argument("third", nargs="*")
usage_of("prog", many_options)
usage_of("a_rather_long_program_name_of_forty_letters_ok", many_options)
usage_of("p" * 60, many_options)
usage_of("p" * 80, many_options)
def long_positionals(p):
    p.add_argument("-x")
    for i in range(8):
        p.add_argument("positional_argument_%d" % i)
usage_of("lp", long_positionals)
usage_of("l" * 50, long_positionals)
def only_long_positionals(p):
    for i in range(8):
        p.add_argument("positional_argument_%d" % i)
usage_of("olp", only_long_positionals, add_help=False)
def only_options(p):
    for i in range(12):
        p.add_argument("--opt%d" % i)
usage_of("oo", only_options)
usage_of("o" * 70, only_options)
def mutex(p):
    m = p.add_mutually_exclusive_group()
    m.add_argument("--aaa", action="store_true")
    m.add_argument("--bbb", metavar="B")
    m.add_argument("-c", nargs="?")
    r = p.add_mutually_exclusive_group(required=True)
    r.add_argument("--xx", action="store_true")
    r.add_argument("--yy", nargs="*")
    r.add_argument("zz", nargs="?")
    one = p.add_mutually_exclusive_group(required=True)
    one.add_argument("--single")
    lone = p.add_mutually_exclusive_group()
    lone.add_argument("--lone")
    sup = p.add_mutually_exclusive_group()
    sup.add_argument("--s1", help=argparse.SUPPRESS)
    sup.add_argument("--s2")
    p.add_argument("--after", nargs="+")
    p.add_argument("last", nargs=2)
    for i in range(4):
        p.add_argument("--more-%d" % i, nargs=argparse.REMAINDER)
usage_of("mx", mutex)
os.environ["COLUMNS"] = "60"
usage_of("mx", mutex)
os.environ.pop("COLUMNS")
def mutex_with_positional(p):
    m = p.add_mutually_exclusive_group()
    m.add_argument("pos", nargs="?", metavar="P")
    m.add_argument("--o")
    p.add_argument("--p")
usage_of("mp", mutex_with_positional)
def metavars(p):
    p.add_argument("--t2", nargs=2, metavar=("A", "B"))
    p.add_argument("--t3", nargs=3)
    p.add_argument("--star", nargs="*", metavar=("S1", "S2"))
    p.add_argument("--plus", nargs="+", metavar=("P1", "P2"))
    p.add_argument("--q", nargs="?", metavar=("Q",))
    p.add_argument("--rem", nargs="...")
    p.add_argument("--choice", choices=["a", "b", 3])
    p.add_argument("--rchoice", choices=range(3))
    p.add_argument("--dchoice", choices={"k1": 1, "k2": 2})
    p.add_argument("--brackets", metavar="[X]")
    p.add_argument("--parens", metavar="(Y)")
    p.add_argument("--spaced", metavar="A B")
    p.add_argument("--empty", metavar="")
    p.add_argument("--zero", nargs=0, action="store_const" if False else argparse.Action)
    p.add_argument("pos1", nargs="*", metavar="PS")
    p.add_argument("pos2", nargs="+", choices=["x", "y"])
    p.add_argument("pos3", nargs=argparse.REMAINDER)
p = usage_of("mv", metavars)
print(p.format_help())
def subs(p):
    p.add_argument("--top")
    s = p.add_subparsers(title="commands", description="pick one", dest="cmd", help="the command", metavar="COMMAND")
    a = s.add_parser("alpha", help="the first", aliases=["al"])
    a.add_argument("--aa", help="alpha's option")
    s.add_parser("beta", help="the second")
    s.add_parser("gamma")
    s.add_parser("delta", help=argparse.SUPPRESS)
p = usage_of("sb", subs)
print(p.format_help())
p._subparsers._group_actions[0].choices["alpha"].print_help()
def subs2(p):
    s = p.add_subparsers()
    s.add_parser("one", help="1")
    s.add_parser("two", aliases=["2", "deux"], help="2")
    s2 = p.add_subparsers if False else None
p = usage_of("sb2", subs2)
print(p.format_help())
p = argparse.ArgumentParser(prog="sb3")
s = p.add_subparsers(title="T", dest="d", required=True)
s.add_parser("x", help="xx")
p.add_argument("after")
print(p.format_help())

# ---- usage given, %(prog)s, prog of subcommands, empty parser ----
print("==== given usage")
p = argparse.ArgumentParser(prog="given", usage="%(prog)s [opts] FILE\n  second line", description="d")
p.add_argument("--x")
print(p.format_help())
p = argparse.ArgumentParser(prog="supu", usage=argparse.SUPPRESS, description="no usage shown")
p.add_argument("--x")
print(repr(p.format_help()), repr(p.format_usage()))
p = argparse.ArgumentParser(prog="bare", add_help=False)
print(repr(p.format_help()), repr(p.format_usage()))
p = argparse.ArgumentParser(prog="bare2", add_help=False, description="only a description", epilog="and an epilog")
print(repr(p.format_help()))
p = argparse.ArgumentParser(prog="has %% percent")
p.add_argument("--x", help="the %(prog)s")
print(p.format_help())
p = argparse.ArgumentParser(prog="parent")
p.add_argument("pos1")
p.add_argument("--opt", required=True)
p.add_argument("--notreq")
m = p.add_mutually_exclusive_group(required=True)
m.add_argument("--m1")
m.add_argument("--m2")
s = p.add_subparsers()
c = s.add_parser("child")
c.add_argument("--cc")
print(c.prog)
c.print_usage()

# ---- print_usage, print_help, errors' usage ----
print("==== printing")
p = argparse.ArgumentParser(prog="pr", description="a description")
p.add_argument("x")
buf = io.StringIO()
p.print_usage(buf)
p.print_help(buf)
print(repr(buf.getvalue()))
old = sys.stdout
sys.stdout = io.StringIO()
p.print_usage()
p.print_help()
got = sys.stdout.getvalue()
sys.stdout = old
print(repr(got))
old = sys.stderr
sys.stderr = io.StringIO()
try:
    p.parse_args([])
except SystemExit as e:
    got = sys.stderr.getvalue()
    sys.stderr = old
    print(e.code, repr(got))
sys.stderr = old
p.print_usage(None)

# ---- formatter hooks ----
print("==== own formatters")
class Upper(argparse.HelpFormatter):
    def _split_lines(self, text, width):
        return [s.upper() for s in super()._split_lines(text, width)]
    def _fill_text(self, text, width, indent):
        return "<" + super()._fill_text(text, width, indent) + ">"
class Narrow(argparse.HelpFormatter):
    def __init__(self, prog):
        super().__init__(prog, indent_increment=4, max_help_position=12, width=44)
class Wide(argparse.RawTextHelpFormatter, argparse.ArgumentDefaultsHelpFormatter):
    pass
class NoMeta(argparse.HelpFormatter):
    def _format_action_invocation(self, action):
        if action.option_strings:
            return ", ".join(action.option_strings)
        return super()._format_action_invocation(action)
class HelpStr(argparse.HelpFormatter):
    def _get_help_string(self, action):
        return (action.help or "") + " [dest=%(dest)s]"
for cls in [Upper, Narrow, Wide, NoMeta, HelpStr]:
    p = argparse.ArgumentParser(prog="own", formatter_class=cls, description="Some description text that runs on for a while.")
    p.add_argument("--alpha", "-a", default=1, type=int, help="the alpha value\n  with an indented line")
    p.add_argument("beta", nargs="?", default="b", help="the beta")
    p.add_argument("--gamma-option-long", help="a help long enough to be wrapped over more than one line here")
    print("----", cls.__name__)
    print(p.format_help())
f = argparse.HelpFormatter("fmt")
f.add_usage(None, [], [])
f.add_text("Some text")
f.start_section("A section")
f.add_text("inside")
f.end_section()
print(repr(f.format_help()))
f = argparse.HelpFormatter("fmt", width=30)
f.add_text("A text much longer than thirty characters, to wrap")
f.add_usage("use %(prog)s", None, None, "USE: ")
print(repr(f.format_help()))

# ---- colour ----
print("==== colour")
os.environ["FORCE_COLOR"] = "1"
p = argparse.ArgumentParser(prog="col", description="In colour.")
p.add_argument("-v", "--verbose", action="store_true", help="say more")
p.add_argument("--level", type=int, metavar="L", help="a level")
m = p.add_mutually_exclusive_group()
m.add_argument("--aa", action="store_true")
m.add_argument("--bb", nargs="?")
p.add_argument("name", help="a name")
p.add_argument("more", nargs="*")
print(repr(p.format_help()))
print(repr(p.format_usage()))
old = sys.stderr
sys.stderr = io.StringIO()
try:
    p.parse_args([])
except SystemExit as e:
    got = sys.stderr.getvalue()
    sys.stderr = old
    print(e.code, repr(got))
sys.stderr = old
p = argparse.ArgumentParser(prog="nocol", description="Not in colour.", color=False)
p.add_argument("-v", action="store_true")
print(repr(p.format_help()))
os.environ["NO_COLOR"] = "1"
p = argparse.ArgumentParser(prog="nocol2")
print(repr(p.format_usage()))
os.environ["PYTHON_COLORS"] = "1"
p = argparse.ArgumentParser(prog="col3")
p.add_argument("--x", action=argparse.BooleanOptionalAction)
print(repr(p.format_help()))
del os.environ["PYTHON_COLORS"], os.environ["NO_COLOR"], os.environ["FORCE_COLOR"]
