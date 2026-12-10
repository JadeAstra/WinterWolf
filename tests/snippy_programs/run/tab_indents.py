# Indentation made of spaces, tabs and form feeds, mixed at random: what compile() makes of each
# program (accepted, or the error, its message and place). A tab counts to the next multiple of 8;
# where the meaning would depend on a tab's width the program is refused with TabError.
seed = 20261210

def draw(n):
    global seed
    seed = (seed * 6364136223846793005 + 1442695040888963407) % (1 << 64)
    return (seed >> 33) % n

used = [""]

def fresh():
    k = draw(10)
    if k == 0:
        return ""
    pieces = []
    for _ in range(draw(6) + 1):
        c = draw(9)
        if c < 4:
            pieces.append(" " * (draw(9) + 1))
        elif c < 8:
            pieces.append("\t" * (draw(2) + 1))
        else:
            pieces.append("\f")
    return "".join(pieces)

# Most lines reuse an earlier line's indentation, as it is or with more after it, or the same
# width spelled otherwise (a tab for 8 spaces); some are new.
def indent():
    k = draw(10)
    if k < 4:
        s = used[draw(len(used))]
    elif k < 7:
        s = used[draw(len(used))] + fresh()
    elif k < 8:
        s = used[draw(len(used))].replace("        ", "\t", 1) if draw(2) else used[draw(len(used))].replace("\t", "        ", 1)
    else:
        s = fresh()
    used.append(s)
    return s

def program():
    used[:] = [""]
    lines = []
    opens = False
    for _ in range(draw(6) + 2):
        k = draw(12)
        lead = indent()
        if k < 4:
            lines.append(lead + "if x:")
            opens = True
        elif k < 9:
            lines.append(lead + "y = 1")
            opens = False
        elif k == 9:
            lines.append(lead + "# note")
        elif k == 10:
            lines.append(lead)
        else:
            lines.append(lead + "z = (1,")
            lines.append(indent() + "2)")
    if opens:
        lines.append(indent() + "pass")
    return "\n".join(lines) + "\n"

def show(src):
    try:
        compile(src, "<case>", "exec")
        return "ok"
    except SyntaxError as e:
        return f"{type(e).__name__}: {e.msg} line {e.lineno} at {e.offset}"

# Some by hand: the same width either way, or not.
by_hand = [
    "if x:\n\ty = 1\n        y = 2\n",
    "if x:\n        y = 1\n\ty = 2\n",
    "if x:\n    \ty = 1\n\ty = 2\n",
    "if x:\n\t    y = 1\n\t    y = 2\n",
    "if x:\n  \ty = 1\n \ty = 2\n",
    "if x:\n\tif x:\n\t\ty = 1\n        y = 2\n",
    "if x:\n\tif x:\n\t\ty = 1\n\ty = 2\n",
    "if x:\n\tif x:\n\t\ty = 1\n \ty = 2\n",
    "if x:\n\f\ty = 1\n\ty = 2\n",
    "if x:\n \f\ty = 1\n\ty = 2\n",
    "if x:\n\t\f y = 1\n y = 2\n",
    "if x:\n\ty = 1\n# a\n    \t# b\ny = 2\n",
    "if x:\n\ty = (1,\n  2)\n\ty = 3\n",
    "if x:\n" + " " * 8 + "if x:\n\t\ty = 1\n",
    "if x:\n" + " " * 7 + "\tif x:\n\t\ty = 1\n",
    "if x:\n\t" + " " * 7 + "y = 1\n" + " " * 15 + "y = 2\n",
    # A block missing: at the next line, the line going back out, the end of the text.
    "if x:\ny = 1\n", "if a:\n    if x:\n    y = 1\n", "if a:\n    if x:\ny = 1\n", "if x:\n", "if x:",
    "if x:\n# c\n", "if a:\n    if x:\n", "def f():\n    '''d'''\n    class C:\n    pass\n",
    "while x:\n  \n\n  y = 2\n", "if x:\n    y\nelse:\nz\n", "for a in b:\n  if x: pass\n  elif y:\n  z\n",
    "try:\nx\n", "if a:\n  if x:\n y\n", "with a:\n  pass\n  if b:\n  # c\n  w\n", "if x:  # c\n", "if x:\n\n\n",
    "if x:\n   \n", "if a:\n  if x:\n  # c\n", "if a:\n    if x:\n# c\ny=1\n", "if a:\n    if x:\n\n  # c\n\ny=1\n",
    "if x:\n  # c", "if x: # a\n# b\n   # c\n", "if a:\n    if x:\n    # c\n    y\n", "if a:\n\tif x:\n\ty\n",
    "if x:\n\f\n", "if x:\n  \f# c\n", "if a:\n    if x:\r\ny = 1\r\n", "if x:\r\n\r\n",
]
for i, src in enumerate(by_hand):
    print(i, repr(src), show(src))

for i in range(1500):
    src = program()
    print(i, repr(src), show(src))
