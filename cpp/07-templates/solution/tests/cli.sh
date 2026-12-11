#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with movavg>
set -u
B=${1:?usage: cli.sh <build-dir>}
fails=0
out=$(echo "1 2 3 4 5" | "$B/movavg" -w 3 | awk '{print $3}')
[ "$out" = "1.000
1.500
2.000
3.000
4.000" ] && echo "ok   window 3 averages" || { echo "FAIL window 3: $out"; fails=$((fails + 1)); }
out=$(seq 1 12 | "$B/movavg" -w 10 | tail -1)
[ "$out" = "    12.000  avg(10)      7.500  min      3.000  max     12.000" ] && echo "ok   window 10, full" \
    || { echo "FAIL window 10: '$out'"; fails=$((fails + 1)); }
out=$(echo "1 x" | "$B/movavg" 2>&1 >/dev/null); status=$?
[ "$out" = "movavg: not a number: x" ] && [ $status -eq 1 ] && echo "ok   bad number" || { echo "FAIL bad number: $out"; fails=$((fails + 1)); }
"$B/movavg" -w 4 </dev/null >/dev/null 2>&1 && { echo "FAIL -w 4 accepted"; fails=$((fails + 1)); } || echo "ok   unsupported window rejected"
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
