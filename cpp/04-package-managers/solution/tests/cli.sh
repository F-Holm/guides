#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with jsonstat>
set -u
B=${1:?usage: cli.sh <build-dir>}
HERE=$(cd "$(dirname "$0")" && pwd)
fails=0
expect() {  # expect <description> <expected output> <command...>
    local desc=$1 want=$2; shift 2
    local got; got=$("$@" 2>&1 </dev/null)   # never wait for a terminal: fail fast instead
    if [ "$got" = "$want" ]; then echo "ok   $desc"; else echo "FAIL $desc:"; echo "$got"; fails=$((fails + 1)); fi
}
expect "table" "field         count        min        max       mean
discount          1       0.10       0.10       0.10
price             4       8.25      99.90      32.41
units             4       1.00      30.00      12.50" "$B/jsonstat" "$HERE/sales.json"

expect "selected fields from stdin" "field         count        min        max       mean
units             4       1.00      30.00      12.50" sh -c "'$B/jsonstat' --field units < '$HERE/sales.json'"

expect "JSON output" '{
  "units": {
    "count": 4,
    "max": 30.0,
    "mean": 12.5,
    "min": 1.0
  }
}' "$B/jsonstat" --json -f units "$HERE/sales.json"

expect "invalid JSON" "jsonstat: invalid JSON: byte 10" sh -c "echo '[{\"a\": 1,}]' | '$B/jsonstat'"
expect "not an array" "jsonstat: expected a JSON array of objects" sh -c "echo '{\"a\": 1}' | '$B/jsonstat'"
expect "missing file" "jsonstat: cannot open /nonexistent" "$B/jsonstat" /nonexistent
expect "version" "jsonstat 1.0.0" "$B/jsonstat" --version
"$B/jsonstat" --bogus >/dev/null 2>&1 </dev/null; status=$?
[ $status -ne 0 ] && echo "ok   unknown option fails (exit $status)" || { echo "FAIL unknown option accepted"; fails=$((fails + 1)); }
"$B/jsonstat" --help | grep -q -- '--field' && echo "ok   --help lists the options" || { echo "FAIL --help"; fails=$((fails + 1)); }

[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
