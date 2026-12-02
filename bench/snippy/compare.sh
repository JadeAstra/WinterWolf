#!/bin/bash
# Snippy's speed beside CPython's, section by section, each in a process of its own:
#   bash bench/snippy/compare.sh <ww> [<another ww>]   (from Git Bash; CPython 3.14 through WSL)
cd "$(dirname "$0")"
names=$(grep -oE '\("[a-z][a-z -]*", [a-z_]+\)' sections.py | sed -E 's/\("([^"]+)".*/\1/')
printf "%-16s %9s" section CPython; for w in "$@"; do printf " %9s" "$(basename "$(dirname "$w")")"; done; echo
while IFS= read -r n; do
  py=$(MSYS_NO_PATHCONV=1 wsl -e python3 sections.py "$n" < /dev/null | awk '{print $NF}')
  printf "%-16s %9s" "$n" "$py"
  for w in "$@"; do t=$("$w" sections.py "$n" 2>&1 < /dev/null | tr -d '\r' | awk '{print $NF}'); printf " %9s %4.0fx" "$t" "$(echo "$t $py" | awk '{print $1/$2}')"; done
  echo
done <<< "$names"
