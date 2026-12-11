# lib/Snippy/Text/Classes.ww as the CPython that runs this answers it (CPython 3.14: Unicode 16.0):
# for every code point, the classes Python's str methods ask about that the general category does
# not settle. It made that file until Unicode 17, which CPython 3.14 does not have; now
# tools/snippy/classes.ww makes it from the Unicode Character Database's files, and this checks
# that one: from ucd-16.0.0 it gives what this gives. From the repository's top, in WSL:
#
#   python3.14 tools/snippy/classes.py > classes-16.ww
#
# Each code point gets five bits, from CPython's own methods, not worked out again here:
#   1  decimal      c.isdecimal()                  Numeric_Type=Decimal
#   2  digit        c.isdigit()                    Numeric_Type=Decimal or Digit
#   4  numeric      c.isnumeric()                  any Numeric_Type
#   8  id start     c.isidentifier()               XID_Start, or '_'
#   16 id continue  ("a" + c).isidentifier()       XID_Continue
# The table is the runs of one value, each one number: where it starts times 32, plus the value.
# A list literal, so nothing is decoded when it is first used (the Snippy speed plan, part 1).
import sys


def classes(cp):
    c = chr(cp)
    return ((1 if c.isdecimal() else 0) | (2 if c.isdigit() else 0) | (4 if c.isnumeric() else 0) |
            (8 if c.isidentifier() else 0) | (16 if ("a" + c).isidentifier() else 0))


runs = []
prev_value = None
for cp in range(0x110000):
    v = classes(cp)
    if v != prev_value:
        runs.append(cp * 32 + v)
        prev_value = v

out = sys.stdout
out.write("// The classes of every code point that Python's str methods ask about and the general category\n")
out.write("// does not settle: isdecimal, isdigit and isnumeric (Numeric_Type), and isidentifier's XID_Start\n")
out.write("// and XID_Continue. Unicode %s, made by tools/snippy/classes.py from the CPython it ran on\n" %
          __import__("unicodedata").unidata_version)
out.write("// (%d.%d), asking its own methods. Do not edit. Read by pyCharClasses in Text/Repr.ww.\n\n" %
          sys.version_info[:2])
out.write("// The %d runs, each where it starts times 32 plus its classes.\n" % len(runs))
out.write("internal lazy val __pyClassRuns : List<int> = [\n")
line = "  "
for i, r in enumerate(runs):
    item = str(r) + ("," if i + 1 < len(runs) else "")
    if len(line) + len(item) + 1 > 100:
        out.write(line.rstrip() + "\n")
        line = "  "
    line += item + " "
out.write(line.rstrip() + "\n]\n")
