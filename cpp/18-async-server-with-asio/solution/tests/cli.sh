#!/usr/bin/env bash
# End-to-end tests for kvasync, kvbench and tick.  Usage: tests/cli.sh <build-dir>
set -u
B=${1:?usage: cli.sh <build-dir>}
WORK=$(mktemp -d)
SERVER_PID=
cleanup() { [ -n "$SERVER_PID" ] && kill "$SERVER_PID" 2>/dev/null; rm -rf "$WORK"; }
trap cleanup EXIT
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

# tick: the order of events (the times vary a little).
expected=$'main: nothing has run yet
posted function: runs first, then cancels the 1 s timer
callback: 1 s timer, Operation aborted.
coroutine A: 3
coroutine B: 2
coroutine A: 2
callback: 200 ms timer, Success
coroutine A: 1
coroutine A: done
coroutine B: 1
coroutine B: done
main: run() returned: no work left'
check "tick order" "$expected" "$("$B/tick" | cut -d'|' -f2- | sed 's/^ //')"

"$B/kvasync" -H 127.0.0.1 -p 0 -t 1 -j 2 > "$WORK/out" 2> "$WORK/err" &
SERVER_PID=$!
for _ in $(seq 50); do grep -q '^listening on' "$WORK/out" && break; sleep 0.1; done
PORT=$(sed -n 's/^listening on 127\.0\.0\.1:\([0-9]*\)$/\1/p' "$WORK/out")
[ -n "$PORT" ] || { echo "FAIL: the server did not start"; cat "$WORK/err"; exit 1; }

# bash can open TCP connections itself: /dev/tcp/HOST/PORT.
exec 3<>"/dev/tcp/127.0.0.1/$PORT"
printf 'SET greeting hello world\nGET greeting\nKEYS\nQUIT\n' >&3
check "protocol" $'OK\nVALUE hello world\nKEYS greeting\nBYE' "$(cat <&3)"   # cat ends when the server closes
exec 3<&-

out=$("$B/kvbench" -H 127.0.0.1 -p "$PORT" -c 100 -n 50); rc=$?
check "kvbench exit code" 0 "$rc"
[[ $out =~ ^100\ connections\ x\ 50\ rounds:\ 10000\ requests\ in ]] && echo "ok   kvbench: $out" || { echo "FAIL kvbench: $out"; fails=$((fails + 1)); }

exec 3<>"/dev/tcp/127.0.0.1/$PORT"
start=$(date +%s%N)
cat <&3 > /dev/null   # returns when the server closes the idle connection
ms=$(( ($(date +%s%N) - start) / 1000000 ))
exec 3<&-
[ "$ms" -ge 800 ] && [ "$ms" -lt 3000 ] && echo "ok   idle timeout after ${ms} ms" || { echo "FAIL idle timeout after ${ms} ms"; fails=$((fails + 1)); }
grep -q ' idle timeout$' "$WORK/err" && echo "ok   timeout logged" || { echo "FAIL timeout not logged"; fails=$((fails + 1)); }

check "kvbench refused" "kvbench: 1 error(s); first: Connection refused" "$("$B/kvbench" -H 127.0.0.1 -p 1 -c 1 2>&1)"
check "port in use"     "kvasync: bind: Address already in use" "$("$B/kvasync" -H 127.0.0.1 -p "$PORT" 2>&1)"
check "bad usage"       2 "$("$B/kvasync" -j 0 > /dev/null 2>&1; echo $?)"

# SIGTERM with a client connected: exit 0 at once; the session is destroyed.
# Connections so far: 1 (protocol) + 100 (kvbench) + 1 (idle) + this one = 103.
exec 3<>"/dev/tcp/127.0.0.1/$PORT"
sleep 0.2
start=$(date +%s%N)
kill -TERM "$SERVER_PID"
wait "$SERVER_PID"; rc=$?
SERVER_PID=
ms=$(( ($(date +%s%N) - start) / 1000000 ))
check "SIGTERM exit code" 0 "$rc"
[ "$ms" -lt 1000 ] && echo "ok   shutdown took ${ms} ms" || { echo "FAIL shutdown took ${ms} ms"; fails=$((fails + 1)); }
check "shutdown log" "kvasync: stopped after 103 connection(s); closing 1 still open" "$(tail -1 "$WORK/err")"
check "client sees the close" "" "$(timeout 2 cat <&3)"
exec 3<&-

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
