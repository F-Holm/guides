#!/usr/bin/env bash
# Poor man's mutation testing: introduce one small bug at a time into
# src/semver.c and check that the unit tests notice. A "surviving" mutant
# means a behavior no test pins down.     Usage: tests/mutate.sh [CC]
set -u
cd "$(dirname "$0")/.."
CC=${1:-${CC:-cc}}
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
total=0 caught=0

while IFS='|' read -r from to; do
    [[ -z "$from" || "$from" == \#* ]] && continue
    total=$((total + 1))
    if ! python3 - "$from" "$to" "$WORK/semver.c" <<'PY'
import sys
src = open("src/semver.c").read()
old, new = (a.replace("\\n", "\n") for a in sys.argv[1:3])
if old not in src:
    sys.exit(1)
open(sys.argv[3], "w").write(src.replace(old, new, 1))
PY
    then
        echo "STALE    $from   (not found in src/semver.c)"
        continue
    fi
    if ! $CC -std=c17 -Iinclude -Itests "$WORK/semver.c" tests/test_semver.c -o "$WORK/t" 2> "$WORK/cc.log"; then
        echo "BROKEN   $from -> $to   (does not compile)"
        continue
    fi
    if "$WORK/t" > "$WORK/out" 2>&1; then
        echo "SURVIVED $from -> $to"
    else
        caught=$((caught + 1))
        echo "caught   $from -> $to   [$(grep -m1 '^not ok' "$WORK/out" | cut -d' ' -f4-)]"
    fi
done < tests/mutants.txt

echo "$caught of $total mutants caught"
[ "$caught" -eq "$total" ]
