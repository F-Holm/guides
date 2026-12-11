#!/usr/bin/env bash
# Checks that every bug is fixed.  Usage: tests/run.sh <dir with the fixed programs>
set -u
B=${1:?usage: run.sh <build-dir>}
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

check "inventory: found items"    $'banana: 12\ncherry: 7' "$("$B/inventory" banana cherry)"
check "inventory: missing item"   "banana: 12" "$("$B/inventory" banana kiwi 2>/dev/null)"
check "inventory: reports it"     "inventory: kiwi: no such item" "$("$B/inventory" banana kiwi 2>&1 >/dev/null)"
check "inventory: exit status"    "1" "$("$B/inventory" kiwi > /dev/null 2>&1; echo $?)"
check "scores: up to the limit"   "3 scores, average 84.00" "$("$B/scores" "90 85 77")"
check "scores: over the limit"    "5 scores, average 80.80" "$("$B/scores" 2>/dev/null)"
check "scores: warns"             "scores: more than 5 scores, ignoring the rest" "$("$B/scores" 2>&1 >/dev/null)"
check "primes below 100"          "25 primes below 100" "$("$B/primes" 100)"
check "primes below 10000"        "1229 primes below 10000" "$("$B/primes" 10000)"
check "bank finishes"             "alice 90, bob 110" "$(timeout 5 "$B/bank")"
check "spawner with a name"       "worker w1 (2 chars) handled 3 jobs" "$(WORKER_NAME=w1 "$B/spawner")"
check "spawner without a name"    "worker anonymous (9 chars) handled 3 jobs" "$(env -u WORKER_NAME "$B/spawner")"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
