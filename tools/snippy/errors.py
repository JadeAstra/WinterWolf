# What CPython says of each case of a file of broken programs (cases between lines of ===): its
# error's kind, message, and where it is, from its start to its end (line and column from 1, in
# characters, as SyntaxError's lineno, offset, end_lineno and end_offset give them), one line a
# case, for tests/snippy_errors.ww to compare Snippy's with, as ast.parse raises them. In WSL:
#
#   python3.14 tools/snippy/errors.py tests/snippy_programs/errors.txt
import ast
import sys
import warnings

warnings.simplefilter("ignore")
text = open(sys.argv[1], encoding="utf-8").read()
cases = text.split("\n===\n")
for case in cases:
    try:
        ast.parse(case, "<case>")   # the parser's errors: the compiler's own (return outside a function) are part 5.2's
        print("no error")
    except SyntaxError as e:
        print("%s: %s (%s:%s-%s:%s)" % (type(e).__name__, e.msg, e.lineno, e.offset, e.end_lineno, e.end_offset))
