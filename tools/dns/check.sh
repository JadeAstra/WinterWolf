#!/bin/bash
# Compares WinterWolf's DNS messages with JadesDomain's (its jar, built with ./gradlew installDist in
# C:\Users\sciss\IdeaProjects\JadesDomain): each captured message read by both; ww's writing read by
# JadesDomain; JadesDomain's writing (uncompressed) read by ww. Every one of the four must print the
# same. Usage: bash tools/dns/check.sh <ww.exe> <messages file, "label hex" a line>
set -e
WW=${1:?ww.exe}; IN=${2:?messages}
HERE=$(cd "$(dirname "$0")" && pwd)
JD=${JADESDOMAIN:-/c/Users/sciss/IdeaProjects/JadesDomain/build/install/jadesdomain/lib}
T=$(mktemp -d)
CP="$(cygpath -w "$JD")/*"
javac -cp "$CP" -d "$T" "$HERE/DnsOracle.java"
"$WW" "$HERE/dnsread.ww" "$IN" "$T/ww_wrote.txt" > "$T/ww.txt"
java -cp "$CP;$(cygpath -w "$T")" DnsOracle "$(cygpath -w "$IN")" x "$(cygpath -w "$T/jd_wrote.txt")" > "$T/jd.txt"
java -cp "$CP;$(cygpath -w "$T")" DnsOracle "$(cygpath -w "$T/ww_wrote.txt")" > "$T/jd_of_ww.txt"
"$WW" "$HERE/dnsread.ww" "$T/jd_wrote.txt" > "$T/ww_of_jd.txt"
# JadesDomain writes a record of a type its RecordType does not name with type 255 (ANY): it writes
# RecordType.fromCode(raw) ?: ANY, not the type it read (RData.Unknown). What ww reads back of
# JadesDomain's writing differs from ww by that alone; the other ways must be the same.
awk '$1 != "question" && $1 != "==" && $6 == "\\#" && index(" 1 2 5 6 12 15 16 28 33 41 43 46 47 48 52 250 251 252 255 257 ", " " $5 " ") == 0 { $5 = 255 } { print }' "$T/ww.txt" > "$T/ww_as_jd_writes.txt"
n=0
for f in jd jd_of_ww ww_of_jd; do
  mine="$T/ww.txt"; [ $f = ww_of_jd ] && mine="$T/ww_as_jd_writes.txt"
  if diff -q --strip-trailing-cr "$mine" "$T/$f.txt" > /dev/null; then echo "ww and $f: the same ($(wc -l < "$mine") lines)"; else echo "ww and $f differ:"; diff --strip-trailing-cr "$mine" "$T/$f.txt" | head -20; n=$((n + 1)); fi
done
rm -rf "$T"
exit $n
