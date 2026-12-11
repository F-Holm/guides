#!/usr/bin/env bash
# End-to-end tests: chatd with chat clients, and with openssl s_client as a
# client.   Usage: tests/cli.sh <build-dir> <certs-dir>
set -u
B=$(cd "${1:?usage: cli.sh <build-dir> <certs-dir>}" && pwd)
C=$(cd "${2:?usage: cli.sh <build-dir> <certs-dir>}" && pwd)
W=$(mktemp -d)
PIDS=()
cleanup() { for p in "${PIDS[@]}"; do kill "$p" 2>/dev/null; done; rm -rf "$W"; }
trap cleanup EXIT
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }
wait_for() {  # wait_for FILE PATTERN: up to 5 s
    for _ in $(seq 50); do grep -q -- "$2" "$1" 2>/dev/null && return 0; sleep 0.1; done
    echo "FAIL timed out waiting for '$2' in $(basename "$1")"; fails=$((fails + 1)); return 1
}
chat() { "$B/chat" -C "$C/ca.pem" -c "$C/$1.pem" -K "$C/$1.key" localhost "$PORT"; }

"$B/chatd" -c "$C/server.pem" -k "$C/server.key" -a "$C/ca.pem" -H 127.0.0.1 -p 0 > "$W/out" 2> "$W/log" &
SERVER=$!
PIDS+=("$SERVER")
wait_for "$W/out" '^listening on'
PORT=$(sed -n 's/^listening on 127\.0\.0\.1:\([0-9]*\)$/\1/p' "$W/out")

# bob reads his input from a FIFO, so the test decides when he speaks.
mkfifo "$W/bob.in"
chat bob < "$W/bob.in" > "$W/bob.out" 2>&1 &
BOB=$!
PIDS+=("$BOB")
exec 3> "$W/bob.in"
wait_for "$W/bob.out" '^\* welcome'

check "alice (stdin is a pipe)" $'* welcome, alice; you are in #lobby\n<alice> hello\n[private to bob] psst\n* bye' \
      "$(printf 'hello\n/msg bob psst\n' | chat alice)"
wait_for "$W/bob.out" '^\* alice left'
printf 'hello\n/join #dev\n' > "$W/carol.in"
check "carol (stdin is a file)" $'* welcome, carol; you are in #lobby\n<carol> hello\n* carol joined #dev\n* bye' \
      "$(chat carol < "$W/carol.in")"
wait_for "$W/bob.out" '^\* carol left'
echo /rooms >&3
wait_for "$W/bob.out" '^\* rooms'

# openssl s_client as a client, with carol's certificate.
check "s_client with a certificate" "* in #lobby: bob carol" \
      "$({ printf '/who\n'; sleep 1; } | timeout 5 openssl s_client -connect "127.0.0.1:$PORT" -CAfile "$C/ca.pem" \
           -cert "$C/carol.pem" -key "$C/carol.key" -verify_return_error -quiet -no_ign_eof 2>/dev/null | grep '^\* in')"
check "s_client without one" 1 \
      "$({ sleep 1; } | timeout 5 openssl s_client -connect "127.0.0.1:$PORT" -CAfile "$C/ca.pem" -quiet -no_ign_eof 2>&1 \
           | grep -c 'alert certificate required')"
check "mallory refused"     "chat: tlsv1 alert unknown ca (SSL routines)" "$(echo hi | chat mallory 2>&1)"
check "mallory exit status" 1 "$(echo hi | chat mallory > /dev/null 2>&1; echo $?)"

check "bob saw" $'* welcome, bob; you are in #lobby\n* alice joined #lobby\n<alice> hello\n[private] <alice> psst\n* alice left #lobby\n* carol joined #lobby\n<carol> hello\n* carol left #lobby\n* rooms: #lobby(1)\n* carol joined #lobby\n* carol left #lobby' \
      "$(cat "$W/bob.out")"

# Stopping the server: bob is told, and his client exits.
kill -TERM "$SERVER"
wait "$SERVER"
check "chatd exit status" 0 $?
wait "$BOB"
check "bob exits"  0 $?
check "bob told"   $'* server shutting down\nchat: connection closed by the server' "$(tail -2 "$W/bob.out")"
exec 3>&-
check "server log" "chatd: stopped: 7 connection(s), 4 login(s), 3 refused, 0 too slow, 8 line(s)" "$(tail -1 "$W/log")"
grep -q '(alice): logged in$' "$W/log" && echo "ok   log names the user" || { echo "FAIL log"; fails=$((fails + 1)); }

check "bad certificate file" 1 "$("$B/chatd" -c "$C/nope.pem" -k "$C/server.key" -a "$C/ca.pem" > /dev/null 2>&1; echo $?)"
check "usage"                2 "$("$B/chatd" -c x > /dev/null 2>&1; echo $?)"
check "client usage"         2 "$("$B/chat" localhost 1 > /dev/null 2>&1; echo $?)"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
