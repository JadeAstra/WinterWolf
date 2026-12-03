# Makes lib/Snippy/Runtime/ErrnoTable.ww from CPython 3.14 on Linux (5.3 step 6): every name of
# the errno module with its number, and os.strerror's message for each number, so that Snippy's
# errno and its OSErrors say what CPython on Linux says, on every system.
#   python3.14 tools/snippy/errno_table.py > lib/Snippy/Runtime/ErrnoTable.ww
import errno
import os

names = sorted(((n, getattr(errno, n)) for n in dir(errno) if n.startswith("E") and isinstance(getattr(errno, n), int)),
               key=lambda p: (p[1], p[0]))
codes = sorted(set(v for _, v in names))
out = []
out.append("// Made by tools/snippy/errno_table.py from CPython 3.14 on Linux: do not edit.")
out.append("// errno's names and their numbers, in order of number; errno.errorcode keeps the first of")
out.append("// each number's names as CPython's does.")
out.append("internal lazy val __pyErrnoNames : List<string> = [" + ", ".join('"%s"' % n for n, _ in names) + "]")
out.append("internal lazy val __pyErrnoValues : List<int> = [" + ", ".join(str(v) for _, v in names) + "]")
out.append("// errno.errorcode's name for each number.")
out.append("internal lazy val __pyErrorCodeNames : List<Pair<int, string>> = [" +
           ", ".join('Pair(%d, "%s")' % (c, errno.errorcode[c]) for c in sorted(errno.errorcode)) + "]")
out.append("// os.strerror(n) for n from 0 to " + str(max(codes)) + ".")
msgs = [os.strerror(i) for i in range(max(codes) + 1)]
out.append("internal lazy val __pyStrerrors : List<string> = [" + ", ".join('"%s"' % m.replace("\\", "\\\\").replace('"', '\\"') for m in msgs) + "]")
print("\n".join(out))
