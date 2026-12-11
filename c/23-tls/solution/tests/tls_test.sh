#!/usr/bin/env bash
# Usage: tests/tls_test.sh <build-dir containing tls-server and tls-client>
set -u
BIN=$(realpath "${1:?usage: tls_test.sh <build-dir>}")
HERE=$(cd "$(dirname "$0")" && pwd)
PORT=${PORT:-8743}
PORT2=$((PORT + 1))
WORK=$(mktemp -d)
pids=()
trap 'kill "${pids[@]}" 2>/dev/null; rm -rf "$WORK"' EXIT
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

"$HERE/gen-certs.sh" "$WORK" > /dev/null
C=$WORK
check "private key mode 600" "600" "$(stat -c %a "$C/server.key")"

"$BIN/tls-server" -p "$PORT" "$C/server.pem" "$C/server.key" 2> "$WORK/server.log" &
pids+=($!)
sleep 0.3
client() { "$BIN/tls-client" "$@" 2> "$WORK/client.err"; }

# --- happy paths ---
check "client <-> server echo"     "hello" "$(echo hello | client -C "$C/ca.pem" localhost "$PORT")"
check "client reports TLS 1.3"     "connected: TLSv1.3" "$(grep -o 'connected: TLSv1.3' "$WORK/client.err")"
check "multi-line echo"            "3" "$(printf 'a\nb\nc\n' | client -C "$C/ca.pem" localhost "$PORT" | wc -l | tr -d ' ')"
check "IP address SAN"             "hello" "$(echo hello | client -C "$C/ca.pem" 127.0.0.1 "$PORT")"
check "large transfer"             "$(head -c 200000 /dev/zero | tr '\0' x | sha256sum)" \
      "$(head -c 200000 /dev/zero | tr '\0' x | client -C "$C/ca.pem" localhost "$PORT" | sha256sum)"
out=$( (echo ping; sleep 0.5) | openssl s_client -connect "127.0.0.1:$PORT" -CAfile "$C/ca.pem" \
       -verify_return_error -verify_hostname localhost 2>&1)
check "s_client verifies server"   "Verify return code: 0 (ok)" "$(grep -o 'Verify return code: 0 (ok)' <<< "$out" | head -1)"
check "s_client gets echo"         "ping" "$(grep -x ping <<< "$out")"

openssl s_server -accept "$PORT2" -cert "$C/server.pem" -key "$C/server.key" -rev -naccept 1 \
    > /dev/null 2>&1 &
pids+=($!)
sleep 0.5
check "client -> s_server -rev"    "olleh" "$(echo hello | client -C "$C/ca.pem" localhost "$PORT2" | grep -x olleh)"

# --- the client must refuse untrusted servers ---
echo hi | client -C "$C/other-ca.pem" localhost "$PORT" > /dev/null
check "wrong CA rejected"          "1 unable to get local issuer certificate" \
      "$? $(grep -o 'unable to get local issuer certificate' "$WORK/client.err")"
echo hi | client localhost "$PORT" > /dev/null
check "system trust store rejects" "1" "$?"
echo hi | client -C "$C/ca.pem" -n example.com localhost "$PORT" > /dev/null
check "hostname mismatch rejected" "1 hostname mismatch" "$? $(grep -o 'hostname mismatch' "$WORK/client.err")"

# --- protocol versions ---
sc() { openssl s_client -connect "127.0.0.1:$PORT" -CAfile "$C/ca.pem" "$@" < /dev/null 2>&1; }
check "TLS 1.3 accepted"           "TLSv1.3" "$(sc -tls1_3 | grep -o 'TLSv1.3' | head -1)"
check "TLS 1.2 accepted"           "TLSv1.2" "$(sc -tls1_2 | grep -o 'TLSv1.2' | head -1)"
sc -tls1_1 -cipher 'DEFAULT@SECLEVEL=0' > /dev/null    # the client is willing; the server must refuse
check "TLS 1.1 refused"            "1 unsupported protocol" "$? $(grep -o 'unsupported protocol' "$WORK/server.log")"

# --- robustness ---
printf 'GET / HTTP/1.0\r\n\r\n' | nc -q 1 127.0.0.1 "$PORT" > /dev/null 2>&1
sleep 0.2
check "plain HTTP detected"        "http request" "$(grep -o 'http request' "$WORK/server.log")"
check "server alive after garbage" "still here" "$(echo 'still here' | client -C "$C/ca.pem" localhost "$PORT")"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; cat "$WORK/server.log"; exit 1; }
