#!/bin/bash
# What Node gives each real script of the JSnip plan's J5 (tests/remote/javascript-algorithms'
# tests, made ready by tools/jsnip/scripts.ww), written to tests/jsnip_scripts/expected as
# <name>.out. Run in WSL, from the repository, where Node is; it makes the scripts ready with the
# ww named (a Windows ww.exe runs from WSL as well):
#   wsl -e bash tools/jsnip/scripts-expect.sh build/clang/ww.exe
# NODE names Node where it is not ~/node-v26.15.0/bin/node.
node="${NODE:-$HOME/node-v26.15.0/bin/node}"
ww="$1"
here="$(pwd)"
work="$(mktemp -d)"
trap 'rm -rf "$work"' EXIT
# (ww.exe given Windows paths: the work folder by its Windows name.)
out="$work"
case "$ww" in *.exe) out="$(wslpath -w "$work")" ;; esac
"$ww" tools/jsnip/scripts.ww tests/remote/javascript-algorithms "$out" > "$work/names.txt" || exit 1
mkdir -p tests/jsnip_scripts/expected
cd "$work" || exit 1
for name in $(tr -d '\r' < names.txt); do
  timeout 60 "$node" "$name.mjs" > "$here/tests/jsnip_scripts/expected/$name.out" 2>&1 < /dev/null
done
echo "$(wc -l < names.txt) scripts' output written to tests/jsnip_scripts/expected"
