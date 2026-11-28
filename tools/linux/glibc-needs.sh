#!/bin/sh
# The newest glibc a Linux ww asks for, and each function that asks for it; fails where that is
# newer than the most it may ask (2.38 unless given: the Fedora VM has 2.42, Ubuntu 24.04 2.39).
# The remote test plan, part 5: the ww built in WSL is sent to the VM as it is.
#   sh tools/linux/glibc-needs.sh <ww> [most]
ww=${1:?give the ww to look at}
most=${2:-2.38}
newest=$(objdump -T "$ww" | grep -o 'GLIBC_[0-9][0-9.]*' | sed 's/GLIBC_//' | sort -Vu | tail -1)
echo "$ww asks for glibc $newest at most (it may ask for $most)"
if [ "$(printf '%s\n%s\n' "$newest" "$most" | sort -V | tail -1)" != "$most" ]; then
  echo "newer than $most, for:"
  objdump -T "$ww" | awk -v most="$most" '{ for (i = 1; i <= NF; i++) if ($i ~ /^\(?GLIBC_/) { v = $i; gsub(/[()]|GLIBC_/, "", v); print v, $NF } }' |
    sort -V | awk -v most="$most" '{ split($1, a, "."); split(most, b, "."); if (a[1] > b[1] || (a[1] == b[1] && a[2] > b[2])) print "  " $2 " (" $1 ")" }'
  exit 1
fi
