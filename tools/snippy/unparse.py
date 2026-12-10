# What CPython 3.14's ast.unparse makes of every expression in each .py file of a folder, written
# beside it as name.py.unparse: one line each, in the order of a walk that visits a node before
# its fields, its fields in their order (the order tools/snippy/unparse.ww walks Snippy's tree in).
# A line break inside one is written \n.
#
#   python3.14 tools/snippy/unparse.py <folder>
import ast, os, sys

def walk(node, out):
    if isinstance(node, ast.expr):
        out.append(ast.unparse(node).replace("\\", "\\\\").replace("\n", "\\n"))
    for name in node._fields:
        v = getattr(node, name, None)
        if isinstance(v, ast.AST):
            walk(v, out)
        elif isinstance(v, list):
            for x in v:
                if isinstance(x, ast.AST):
                    walk(x, out)

for root, dirs, files in os.walk(sys.argv[1]):
    dirs.sort()
    for f in sorted(files):
        if not f.endswith(".py"):
            continue
        p = os.path.join(root, f)
        try:
            tree = ast.parse(open(p, encoding="utf-8").read())
        except Exception:
            continue
        out = []
        walk(tree, out)
        with open(p + ".unparse", "w", encoding="utf-8", newline="\n") as w:
            w.write("\n".join(out) + "\n")
