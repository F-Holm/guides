#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with pathtree and smartdemo>
set -u
B=${1:?usage: cli.sh <build-dir>}
T=$(dirname "$0")
fails=0
ok() { echo "ok   $1"; }
ko() { echo "FAIL $1"; fails=$((fails + 1)); }

diff -u "$T/expected_tree.txt" <("$B/pathtree" <"$T/paths.txt") && ok "tree" || ko "tree"
[ "$("$B/pathtree" --find socket.hpp <"$T/paths.txt")" = "/src/net/socket.hpp" ] && ok "--find" || ko "--find"
"$B/pathtree" --find nope <"$T/paths.txt" 2>/dev/null && ko "--find missing" || ok "--find missing"
[ "$("$B/pathtree" </dev/null)" = "/
0 nodes" ] && ok "empty input" || ko "empty input"
# smartdemo leaks on purpose (the reference cycle): tell LeakSanitizer, in ASan builds.
out=$(ASAN_OPTIONS=detect_leaks=0 "$B/smartdemo")
grep -q '^shared_ptr partners, out of scope: 2 people alive (leaked)$' <<<"$out" && ok "smartdemo cycle" || ko "smartdemo cycle"
grep -q '^emit(100) called 1$' <<<"$out" && ok "smartdemo signal" || ko "smartdemo signal"
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
