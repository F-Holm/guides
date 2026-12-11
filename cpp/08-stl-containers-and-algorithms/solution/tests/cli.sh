#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with logstat>
set -u
B=${1:?usage: cli.sh <build-dir>}
T=$(dirname "$0")
fails=0
ok() { echo "ok   $1"; }
ko() { echo "FAIL $1"; fails=$((fails + 1)); }

diff -u "$T/expected.txt" <("$B/logstat" "$T/access.log") && ok "full report" || ko "full report"
diff -q <("$B/logstat" "$T/access.log") <("$B/logstat" - <"$T/access.log") >/dev/null && ok "stdin same as file" || ko "stdin"
out=$("$B/logstat" -n 1 "$T/access.log" | sed -n '/^top paths/,/^top clients/p')
[ "$out" = "top paths:
      4  /index.html
top clients:" ] && ok "-n 1" || ko "-n 1: $out"
out=$("$B/logstat" </dev/null | head -1)
[ "$out" = "requests 0  malformed 0  bytes 0" ] && ok "empty input" || ko "empty input: $out"
"$B/logstat" /nonexistent 2>/dev/null && ko "missing file accepted" || ok "missing file"
"$B/logstat" -x </dev/null 2>/dev/null && ko "bad option accepted" || ok "bad option"
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
