#!/usr/bin/env bash
# Checks that every bug is fixed.  Usage: tests/run.sh <dir with the fixed programs>
set -u
B=${1:?usage: run.sh <build-dir>}
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

check "orders: totals"          $'apple 7\npear 3' "$("$B/orders" 2>/dev/null)"
check "orders: reports"         "orders: line 4: bad quantity 'x2'" "$("$B/orders" 2>&1 >/dev/null)"
check "orders: exit status"     "1" "$("$B/orders" >/dev/null 2>&1; echo $?)"
check "orders: clean input"     "0" "$(printf 'a 1\nb 2\n' > "$B/clean.txt"; "$B/orders" "$B/clean.txt" >/dev/null; echo $?)"
check "sessions"                $'cy until 120\nflo until 200' "$("$B/sessions")"
check "shapes"                  $'  circle      3.14\n    rect      6.00\n  circle      0.79\n   total      9.93' "$("$B/shapes")"
check "ledger finishes"         "balance 175" "$(timeout 5 "$B/ledger" 2>/dev/null)"
check "ledger audits"           "audit: balance 175" "$(timeout 5 "$B/ledger" 2>&1 >/dev/null)"
check "stats"                   $'mean temperature 20.75\nmean age 33.5\nmean size 1500.5' "$("$B/stats")"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
