#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with sales>
set -u
B=${1:?usage: cli.sh <build-dir>}
T=$(dirname "$0")
fails=0
ok() { echo "ok   $1"; }
ko() { echo "FAIL $1"; fails=$((fails + 1)); }

diff -u "$T/expected.txt" <("$B/sales" "$T/sales.csv") && ok "report" || ko "report"
diff -q "$T/expected.txt" <("$B/sales" <"$T/sales.csv") >/dev/null && ok "stdin" || ko "stdin"
out=$(printf 'header only\n' | "$B/sales")
[ "$out" = "0 sales, 0 malformed lines
by region:
by month:
daily:
top products: []" ] && ok "empty" || ko "empty: $out"
"$B/sales" /nonexistent 2>/dev/null && ko "missing file accepted" || ok "missing file"
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
