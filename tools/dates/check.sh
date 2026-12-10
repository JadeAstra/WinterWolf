#!/bin/bash
# LocalDate, LocalTime and LocalDateTime moved and read, against Java's java.time (21 or later):
#   tools/dates/check.sh [path to ww]
# DateOracle.java and dates.ww make the same 37,600 moves (plusDays to minusNanoseconds, withYear,
# the adjusters, the days, months and years between); ParseOracle.java and parses.ww read 55 texts
# by 21 patterns as a date, a time and both. Every line must agree but four parses: Java's
# patterns take 2026-02-29, 2026-02-30 and 2023-02-29 as the month's last day and 24:00 as
# midnight, where ww refuses them (LocalDateTime.parse says so).
WW=${1:-ww}
cd "$(dirname "$0")" || exit 1
OUT=$(mktemp -d)
java DateOracle.java > "$OUT/java_dates.txt" && "$WW" dates.ww > "$OUT/ww_dates.txt" || exit 1
java ParseOracle.java > "$OUT/java_parse.txt" && "$WW" parses.ww > "$OUT/ww_parse.txt" || exit 1
moves=$(diff --strip-trailing-cr "$OUT/java_dates.txt" "$OUT/ww_dates.txt" | grep -c '^<')
parses=$(diff --strip-trailing-cr "$OUT/java_parse.txt" "$OUT/ww_parse.txt" | grep -c '^<')
echo "moves: $(wc -l < "$OUT/java_dates.txt") lines, $moves differ; parses: $(wc -l < "$OUT/java_parse.txt") lines, $parses differ (4 expected)"
rm -rf "$OUT"
[ "$moves" = 0 ] && [ "$parses" = 4 ]
