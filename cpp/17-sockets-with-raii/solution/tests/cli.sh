#!/usr/bin/env bash
# End-to-end tests: a real kvserver on a free port, real kvclient processes.
#   tests/cli.sh <build-dir>
set -u
B=${1:?usage: cli.sh <build-dir>}
WORK=$(mktemp -d)
SERVER_PID=
cleanup() { [ -n "$SERVER_PID" ] && kill "$SERVER_PID" 2>/dev/null; rm -rf "$WORK"; }
trap cleanup EXIT
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

# Port 0: the kernel picks a free port, and the server prints it.
"$B/kvserver" -H 127.0.0.1 -p 0 -t 1 > "$WORK/out" 2> "$WORK/err" &
SERVER_PID=$!
for _ in $(seq 50); do grep -q '^listening on' "$WORK/out" && break; sleep 0.1; done
PORT=$(sed -n 's/^listening on 127\.0\.0\.1:\([0-9]*\)$/\1/p' "$WORK/out")
[ -n "$PORT" ] || { echo "FAIL: the server did not start"; cat "$WORK/err"; exit 1; }
C=("$B/kvclient" -H 127.0.0.1 -p "$PORT")

check "set and get"    $'OK\nVALUE 1\nNOT_FOUND' "$("${C[@]}" 'SET a 1' 'GET a' 'GET b')"
check "stdin commands" $'OK\nVALUE two words\nKEYS a b' "$(printf 'SET b two words\nGET b\nKEYS\n' | "${C[@]}")"
check "errors"         $'ERR unknown command \'get\'\nERR usage: SET key value' "$("${C[@]}" 'get a' 'SET a')"
check "shared store"   "VALUE 1" "$("${C[@]}" 'GET a')"

out=$("${C[@]}" QUIT 'GET a' 2>&1); rc=$?
check "QUIT closes"    $'BYE\nkvclient: the server closed the connection' "$out"
check "QUIT exit code" 1 "$rc"

# 20 clients at once, 50 commands each.
for i in $(seq 20); do
    (for j in $(seq 50); do echo "SET c$i-$j $j"; done | "${C[@]}" > "$WORK/c$i") &
done
wait $(jobs -p | grep -v "^$SERVER_PID$")
check "concurrent clients" 1000 "$(cat "$WORK"/c* | grep -c '^OK$')"
check "concurrent keys"    1003 "$("${C[@]}" KEYS | wc -w)"   # the word KEYS, a, b and 1000 keys

# An idle client is disconnected after -t 1 second.
out=$( { echo 'GET a'; sleep 2; echo 'GET a'; } | "${C[@]}" 2>&1)
check "idle timeout"   $'VALUE 1\nkvclient: the server closed the connection' "$out"
grep -q 'Resource temporarily unavailable' "$WORK/err" && echo "ok   timeout logged" || { echo "FAIL timeout not logged"; fails=$((fails + 1)); }

check "connection refused" "kvclient: connect 127.0.0.1:1: Connection refused" "$("$B/kvclient" -H 127.0.0.1 -p 1 KEYS 2>&1)"
check "bad usage"          2 "$("$B/kvclient" -p x > /dev/null 2>&1; echo $?)"
check "port in use"        "kvserver: bind 127.0.0.1:$PORT: Address already in use" "$("$B/kvserver" -H 127.0.0.1 -p "$PORT" 2>&1)"

# SIGTERM with a client connected: the server disconnects it and exits 0 at once.
{ echo 'GET a'; sleep 5; } | "${C[@]}" > "$WORK/held" 2>&1 &
HELD=$!
sleep 0.5
start=$(date +%s%N)
kill -TERM "$SERVER_PID"
wait "$SERVER_PID"; rc=$?
SERVER_PID=
ms=$(( ($(date +%s%N) - start) / 1000000 ))
check "SIGTERM exit code" 0 "$rc"
[ "$ms" -lt 1000 ] && echo "ok   shutdown took ${ms} ms" || { echo "FAIL shutdown took ${ms} ms"; fails=$((fails + 1)); }
grep -q 'SIGTERM, shutting down' "$WORK/err" && grep -q '^kvserver: stopped after [0-9]* connection(s)$' "$WORK/err" \
    && echo "ok   shutdown logged" || { echo "FAIL shutdown log"; cat "$WORK/err"; fails=$((fails + 1)); }
kill "$HELD" 2>/dev/null; wait "$HELD" 2>/dev/null

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
