#!/bin/bash
# Every test that needs no window, server or process of its own, on ARM64 (under QEMU) beside x86-64 Linux: the same output, or named.
# To be run for each commit that touches ww's math or native code (plans/outstanding.html, "ARM64 beside x86-64").
# Through the test hub instead, where it can be watched and stopped (the user, 2026-12-22): each test against what it
# expects, on WSL's test server under QEMU: run.ww --remote wsl --ww <ww for ARM64> --windowless. Run this script only
# after telling the Hub session, with its process id noted.
#
#   tools/linux/arm64_beside.sh <ww for x86-64 Linux> <ww for ARM64> [how many at once, 14]
#
# The ARM64 one is cmake/aarch64-linux.cmake's. About an hour on 24 threads. Ends with 1 where a test DIFFERS.
#   DIFFERS  another output on ARM64
#   CHANGES  another output on x86-64 itself the second time: nothing to compare (a time, a random number, an address)
#   SLOW     over 300 s on x86-64, or 3,000 on ARM64 (the longest, Snippy's programs, take most of that under QEMU)
export X86=$(realpath "$1") ARM=$(realpath "$2") QEMU_LD_PREFIX=${QEMU_LD_PREFIX:-/usr/aarch64-linux-gnu}
cd "$(dirname "$0")/../../tests" || exit 2
export OUT=$(mktemp -d)
trap 'rm -rf "$OUT"' EXIT
one() {
  local n=$OUT/${1//\//_}
  timeout 300 "$X86" "$1" > "$n.x" 2>&1 < /dev/null; [ $? = 124 ] && { echo "SLOW $1"; return; }
  timeout 3000 "$ARM" "$1" > "$n.a" 2>&1 < /dev/null; [ $? = 124 ] && { echo "SLOW $1 (ARM64)"; return; }
  if cmp -s "$n.x" "$n.a"; then echo "SAME $1"
  elif timeout 300 "$X86" "$1" 2>&1 < /dev/null | cmp -s - "$n.x"; then echo "DIFFERS $1"; diff "$n.x" "$n.a" | head -4 | cut -c1-200
  else echo "CHANGES $1"; fi
}
export -f one
grep -L 'import Jade\|import Frostfang\|import Web\|Process\.\|Window\|TcpServer\|TcpSocket\|UdpSocket\|clock()\|Dns\.' ./*.ww check/*.ww |
  sed 's|^\./||' | grep -v 'gc_stress\|^tls\|budget' | nice xargs -P "${3:-14}" -I{} bash -c 'one {}' > "$OUT/all"
grep -v '^SAME' "$OUT/all"
echo "$(grep -c '^SAME' "$OUT/all") the same, $(grep -c '^DIFFERS' "$OUT/all") differ, $(grep -c '^CHANGES' "$OUT/all") change by themselves, $(grep -c '^SLOW' "$OUT/all") too slow"
! grep -q '^DIFFERS' "$OUT/all"
