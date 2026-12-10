#!/bin/bash
# What Node gives for each JSnip test program (the JSnip plan, J2's gate), written beside it:
# <name>.js.out its output, <name>.js.err its exit code. Each is run as a classic script
# (tools/jsnip/script.cjs), as JSnip runs a .js, not as CommonJS. Run in WSL, where Node is:
#   wsl -e bash tools/jsnip/expect.sh tests/jsnip_programs/run [name.js...]
# NODE names Node where it is not ~/node-v26.15.0/bin/node.
node="${NODE:-$HOME/node-v26.15.0/bin/node}"
here="$(cd "$(dirname "$0")" && pwd)"
dir="$1"
shift
cd "$dir" || exit 1
files="$@"
if [ -z "$files" ]; then files=$(ls *.js | grep -v "^_"); fi
for f in $files; do
  timeout 60 "$node" "$here/script.cjs" "$f" > "$f.out" 2> /dev/null < /dev/null
  echo "$?" > "$f.err"
done
