#!/bin/bash
# Dns.query against the real network, by hand (it needs the network, so it is no test): the
# questions of capture.py asked by Python's sockets in WSL of WSL's resolver and read by JadesDomain
# (DnsOracle.java), and asked by ww's Dns.query of Windows' name servers; the records, without
# their TTLs, sorted, must be the same. Where a name's records differ by where they are asked
# from (a CDN's addresses), the difference is printed for a look.
# Usage: bash tools/dns/real.sh <ww.exe>
set -e
WW=${1:?ww.exe}
HERE=$(cd "$(dirname "$0")" && pwd)
JD=${JADESDOMAIN:-/c/Users/sciss/IdeaProjects/JadesDomain/build/install/jadesdomain/lib}
T=$(mktemp -d)
CP="$(cygpath -w "$JD")/*"
javac -cp "$CP" -d "$T" "$HERE/DnsOracle.java"
MSYS_NO_PATHCONV=1 wsl -e python3 "$(wslpath -a "$(cygpath -w "$HERE/capture.py")" 2>/dev/null || echo "/mnt/c${HERE#/c}/capture.py")" > "$T/captured.txt"
java -cp "$CP;$(cygpath -w "$T")" DnsOracle "$(cygpath -w "$T/captured.txt")" > "$T/jd.txt"
# DnsOracle's lines to "name type answer owner class type data", TTL left out.
awk '/^== / { name = $2; type = $3; next } $1 == "answer" { $3 = ""; print name, type, $0 }' "$T/jd.txt" | sed 's/  */ /g' | sort > "$T/jd_sorted.txt"
"$WW" "$HERE/real.ww" "$T/captured.txt" | tr -d '\r' | sed 's/  */ /g' | sort > "$T/ww_sorted.txt"
echo "$(wc -l < "$T/ww_sorted.txt") records from ww, $(wc -l < "$T/jd_sorted.txt") from JadesDomain's reading"
diff "$T/jd_sorted.txt" "$T/ww_sorted.txt" && echo "the same" || true
rm -rf "$T"
