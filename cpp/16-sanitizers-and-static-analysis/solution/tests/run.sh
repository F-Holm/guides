#!/usr/bin/env bash
# Checks that the fixed programs behave as documented.  Usage: tests/run.sh <build-dir>
set -u
B=${1:?usage: run.sh <build-dir>}
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

check "greet"              "hello, Augusta Ada King-Noel" "$("$B/greet")"
check "greet (args)"       "hello, Grace Hopper" "$("$B/greet" Grace Hopper)"
check "team"               $'added ana with 2 roles\nadded bo with 2 roles\n2 members' "$("$B/team")"
check "average"            "sum 4000000001, mean 1.33333e+09" "$("$B/average")"
check "average (args)"     "sum 6, mean 2" "$("$B/average" 1 2 3)"
check "podium (2 scores)"  $'1. 93\n2. 71' "$("$B/podium")"
check "podium (4 scores)"  $'1. 9\n2. 7\n3. 5' "$("$B/podium" 5 9 1 7)"
check "ready"              "prepared by the worker" "$(timeout 5 "$B/ready")"
check "import"             "total 65" "$("$B/import" 2>/dev/null)"
check "import (stderr)"    "import: skipping 'nuts:abc'" "$("$B/import" 2>&1 >/dev/null)"
check "meter"              "2 readings, mean 10" "$("$B/meter")"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
