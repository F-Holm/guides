#!/usr/bin/env bash
# Usage: tests/cli.sh <build-dir>
set -u
B=${1:?usage: cli.sh <build-dir>}
fails=0
out=$(printf '# a comment\ncircle 1\nrect 2 3\n\npolygon 0 0 4 0 4 3\n' | "$B/shapes")
expected='circle     area      3.142  perimeter      6.283
rectangle  area      6.000  perimeter     10.000
polygon    area      6.000  perimeter     12.000
total      area     15.142'
[ "$out" = "$expected" ] && echo "ok   three shapes" || { echo "FAIL three shapes:"; echo "$out"; fails=$((fails + 1)); }

err=$(printf 'circle 1\nrect 2\n' | "$B/shapes" 2>&1 >/dev/null); status=$?
[ "$err" = "shapes: line 2: unknown shape or wrong number of values: rect 2" ] && [ $status -eq 1 ] \
    && echo "ok   bad line reported, exit 1" || { echo "FAIL bad line: '$err' (exit $status)"; fails=$((fails + 1)); }

"$B/shapes" --version | grep -qE '^shapes [0-9a-zA-Z.-]+' && echo "ok   --version" \
    || { echo "FAIL --version: $("$B/shapes" --version)"; fails=$((fails + 1)); }

[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
