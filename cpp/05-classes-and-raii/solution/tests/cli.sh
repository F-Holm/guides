#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with wcmap>. Compares wcmap with wc.
set -u
B=${1:?usage: cli.sh <build-dir>}
W=$(mktemp -d); trap 'rm -rf "$W"' EXIT
fails=0
printf 'one two\n  three\tfour  \n\nfive' > "$W/text"
: > "$W/empty"
seq 1 20000 | sed 's/$/\tword  x/' > "$W/big"   # 20000 lines, tabs and repeated spaces
for f in "$W/text" "$W/empty" "$W/big" /etc/passwd; do
    want=$(LC_ALL=C wc < "$f" | awk '{print $1, $2, $3}')
    got=$("$B/wcmap" "$f" | awk '{print $1, $2, $3}')
    [ "$want" = "$got" ] && echo "ok   $(basename "$f"): $got" || { echo "FAIL $f: wc says '$want', wcmap '$got'"; fails=$((fails + 1)); }
done
out=$("$B/wcmap" "$W/text" "$W/empty" | tail -1 | awk '{print $1, $2, $3, $4}')
[ "$out" = "3 5 28 total" ] && echo "ok   total line" || { echo "FAIL total: $out"; fails=$((fails + 1)); }
err=$("$B/wcmap" "$W/missing" "$W" 2>&1 >/dev/null); status=$?
[ "$err" = "wcmap: $W/missing: No such file or directory
wcmap: $W: not a regular file: Invalid argument" ] && [ $status -eq 1 ] && echo "ok   errors reported, exit 1" \
    || { echo "FAIL errors (exit $status): $err"; fails=$((fails + 1)); }
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
