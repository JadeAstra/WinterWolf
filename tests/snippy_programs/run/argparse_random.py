# argparse over random parsers and random command lines, checked against CPython: optionals of
# every action with short and long names, nargs of every kind, types and choices, positionals of
# every nargs, mutually exclusive groups, sometimes subcommands, prefix characters and
# allow_abbrev; command lines of the parser's options whole, abbreviated, run together and with
# "=", values, negative numbers, "--" and unknown options; each parsed by parse_args,
# parse_known_args and the intermixed parse, and the parser's usage and help at random widths.
import argparse
import io
import os
import random
import sys

rng = random.Random(int(sys.argv[1]) if len(sys.argv) > 1 else 5)
os.environ.pop("FORCE_COLOR", None)

WORDS = ["alpha", "beta", "gamma", "delta", "eps", "zeta", "eta", "theta", "iota", "kappa", "lam", "mu"]

def run(parser, args, how):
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
    line = how[:7] + " " + " ".join(repr(a) for a in args) + " ->"
    if code is not None:
        line += " exit " + repr(code)
    if out:
        line += " out " + repr(out[:60])
    if err:
        line += " err " + repr(err.splitlines()[-1])
    if result is not None:
        line += " " + str(result)
    print(line)

def make_parser(k):
    prefix = rng.choice(["-", "-", "-", "-+", "+"])
    p = argparse.ArgumentParser(prog="r%d" % k, prefix_chars=prefix, allow_abbrev=rng.random() < 0.8,
                                add_help=rng.random() < 0.7)
    c = prefix[0]
    used_short = set()
    names = rng.sample(WORDS, rng.randint(1, 6))
    options = []
    mutex = p.add_mutually_exclusive_group(required=rng.random() < 0.2) if rng.random() < 0.3 else None
    for i, name in enumerate(names):
        strings = []
        if rng.random() < 0.6 and name[0] not in used_short and name[0] != "h":
            used_short.add(name[0])
            strings.append(c + name[0])
        if rng.random() < 0.8 or not strings:
            strings.append(c + c + name)
        rng.shuffle(strings)
        action = rng.choice(["store", "store", "store", "store_const", "store_true", "store_false", "append", "append_const",
                             "count", "extend", "bool"])
        kw = {}
        if action == "store" or action == "append" or action == "extend":
            nargs = rng.choice([None, None, "?", "*", "+", 1, 2])
            if action == "extend" and nargs is None:
                nargs = "+"
            if nargs is not None:
                kw["nargs"] = nargs
            if nargs == "?":
                kw["const"] = "K"
            if rng.random() < 0.3:
                kw["type"] = int
            elif rng.random() < 0.2:
                kw["choices"] = ["x", "y", "-1"]
            if rng.random() < 0.3:
                kw["default"] = rng.choice(["5", 5, None, [], "d"])
        elif action in ("store_const", "append_const"):
            kw["const"] = name.upper()
        elif action == "bool":
            action = argparse.BooleanOptionalAction
            strings = [s for s in strings if s.startswith(c + c)] or [c + c + name]
        if action != "bool":
            kw["action"] = action
        if rng.random() < 0.04:
            kw["required"] = True
        if rng.random() < 0.15:
            kw["dest"] = "shared"
        if rng.random() < 0.3:
            kw["help"] = "help for %s, default %%(default)s" % name
        target = p
        if mutex is not None and rng.random() < 0.5 and not kw.get("required"):
            target = mutex
        try:
            target.add_argument(*strings, **kw)
            options.append(strings)
        except (ValueError, TypeError, argparse.ArgumentError) as e:
            print("add", strings, kw, type(e).__name__, e)
    positionals = []
    for i in range(rng.choice([0, 1, 1, 2, 2, 3])):
        nargs = rng.choice([None, "?", "?", "*", "*", "+", 1, 2, argparse.REMAINDER])
        kw = {}
        if nargs is not None:
            kw["nargs"] = nargs
        if rng.random() < 0.2:
            kw["type"] = int
        if nargs in ("?", "*") and rng.random() < 0.5:
            kw["default"] = "D"
        p.add_argument("p%d" % i, **kw)
        positionals.append(nargs)
    subs = None
    if rng.random() < 0.2:
        subs = p.add_subparsers(dest="cmd", required=rng.random() < 0.5)
        for name in ["run", "stop"]:
            s = subs.add_parser(name, prefix_chars=prefix, aliases=["r" + name[0] * 2] if rng.random() < 0.5 else [])
            s.add_argument(c + c + "flag", action="store_true")
            s.add_argument("rest", nargs="*")
    return p, c, options, subs is not None

def make_line(c, options, has_subs):
    out = [rng.choice(["v", "1", "x", "23"]) for i in range(rng.choice([0, 0, 1, 2, 3]))]
    for i in range(rng.randint(0, 6)):
        k = rng.random()
        if k < 0.45 and options:
            s = rng.choice(rng.choice(options))
            if s.startswith(c + c) and rng.random() < 0.25 and len(s) > 4:
                s = s[:rng.randint(3, len(s) - 1)]
            if rng.random() < 0.15:
                s += "=" + rng.choice(["v", "1", "", "-2"])
            elif len(s) == 2 and rng.random() < 0.2:
                s += rng.choice(["v", "7", "x", s[1]])
            out.append(s)
        elif k < 0.75:
            out.append(rng.choice(["v", "w", "1", "23", "x", "y", "-1", "-2.5", "abc"]))
        elif k < 0.82:
            out.append("--")
        elif k < 0.88:
            out.append(c + c + "unknown")
        elif k < 0.92:
            out.append(c + "Z")
        elif has_subs:
            out.append(rng.choice(["run", "stop", "rrr", "rss", "ru"]))
        else:
            out.append(c)
    return out

for k in range(130):
    p, c, options, has_subs = make_parser(k)
    print("==== parser", k, p.prefix_chars, p.allow_abbrev, options)
    columns = rng.choice([None, 40, 60, 90])
    if columns is None:
        os.environ.pop("COLUMNS", None)
    else:
        os.environ["COLUMNS"] = str(columns)
    print(p.format_usage(), end="")
    if k % 5 == 0:
        print(p.format_help(), end="")
    for j in range(8):
        line = make_line(c, options, has_subs)
        how = rng.choice(["parse_args", "parse_args", "parse_known_args", "parse_intermixed_args"])
        run(p, line, how)
