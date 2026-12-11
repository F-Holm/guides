#!/usr/bin/env bash
# Checks the behavior of the fixed programs.  Usage: tests/run.sh <build-dir>
set -u
B=${1:?usage: run.sh <build-dir>}
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT

check "shout"                 "HELLO WORLD" "$("$B/shout" hello world)"
check "shout empty argument"  "" "$("$B/shout" "")"
check "history"               "first value: 5, last value: 9, count: 3" "$("$B/history" 5 7 9)"
check "history many values"   "first value: 1, last value: 100, count: 100" "$("$B/history" $(seq 100))"
check "history bad number"    "1" "$("$B/history" 5 x 2>/dev/null; echo $?)"
check "words"                 "2 1 0 3" "$(printf 'a b\nc\n\n x  y z \n' | "$B/words")"
check "stats"                 "sum 6, mean 2.00, hash 0x30" "$("$B/stats" 1 2 3)"
check "stats large"           "sum 4000000000, mean 2000000000.00" "$("$B/stats" 2000000000 2000000000 | cut -d, -f1,2)"
check "stats out of range"    "1" "$("$B/stats" 99999999999 2>/dev/null; echo $?)"
check "counter"               "total 4000000 (expected 4000000)" "$("$B/counter")"
check "options defaults"      "1 repetitions" "$("$B/options")"
check "options -v -n 3"       "verbose, 3 repetitions" "$("$B/options" -v -n 3)"
check "options bad -n"        "1" "$("$B/options" -n x 2>/dev/null; echo $?)"
printf 'hello\nsecond\n' > "$tmp/a"; printf '!shout\n' > "$tmp/b"; : > "$tmp/empty"
head -c 400 /dev/zero | tr '\0' x > "$tmp/long"
check "config first line"     "hello" "$("$B/config" "$tmp/a")"
check "config upper-cases"    "!SHOUT" "$("$B/config" "$tmp/b")"
check "config empty file"     "1" "$("$B/config" "$tmp/empty" 2>/dev/null; echo $?)"
check "config long line"      "1" "$("$B/config" "$tmp/long" 2>/dev/null; echo $?)"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
