#!/usr/bin/env bash
# End-to-end tests: tlsecho and tlsget against each other and against the
# openssl command line tool.   Usage: tests/cli.sh <build-dir> <certs-dir>
set -u
B=$(cd "${1:?usage: cli.sh <build-dir> <certs-dir>}" && pwd)
C=$(cd "${2:?usage: cli.sh <build-dir> <certs-dir>}" && pwd)
WORK=$(mktemp -d)
PIDS=()
cleanup() { for p in "${PIDS[@]}"; do kill "$p" 2>/dev/null; done; rm -rf "$WORK"; }
trap cleanup EXIT
fails=0
check() { if [ "$2" = "$3" ]; then echo "ok   $1"; else echo "FAIL $1: expected '$2', got '$3'"; fails=$((fails + 1)); fi; }

start_server() {  # start_server NAME [extra options...]: sets PORT and SERVER
    local name=$1
    shift
    "$B/tlsecho" -c "$C/$name.pem" -k "$C/$name.key" -H 127.0.0.1 -p 0 "$@" > "$WORK/out" 2> "$WORK/err" &
    SERVER=$!
    PIDS+=("$SERVER")
    for _ in $(seq 50); do grep -q '^listening on' "$WORK/out" && break; sleep 0.1; done
    PORT=$(sed -n 's/^listening on 127\.0\.0\.1:\([0-9]*\).*$/\1/p' "$WORK/out")
}
stop_server() { kill -TERM "$SERVER"; wait "$SERVER"; }

start_server server
check "tlsget"            "hello" "$("$B/tlsget" -C "$C/ca.pem" localhost "$PORT" hello 2>/dev/null)"
check "tlsget summary"    "tlsget: TLSv1.3 TLS_AES_256_GCM_SHA384, server CN=localhost (verified)" \
                          "$("$B/tlsget" -C "$C/ca.pem" localhost "$PORT" x 2>&1 > /dev/null)"
check "stdin lines"       $'one\ntwo' "$(printf 'one\ntwo\n' | "$B/tlsget" -C "$C/ca.pem" localhost "$PORT" 2>/dev/null)"
check "system CAs refuse a private CA" 1 "$("$B/tlsget" localhost "$PORT" x > /dev/null 2>&1; echo $?)"

# openssl s_client as the client: chain and name verified by OpenSSL's own tool.
brief=$(timeout 5 openssl s_client -connect "127.0.0.1:$PORT" -CAfile "$C/ca.pem" -verify_return_error \
        -servername localhost -verify_hostname localhost -brief < /dev/null 2>&1)
check "s_client: verification" "Verification: OK" "$(grep '^Verification' <<< "$brief")"
check "s_client: TLS 1.3"      "Protocol version: TLSv1.3" "$(grep '^Protocol version' <<< "$brief")"
check "s_client: echo"    "hello" "$({ echo hello; sleep 1; } | timeout 5 openssl s_client -connect "127.0.0.1:$PORT" \
                                     -CAfile "$C/ca.pem" -verify_return_error -quiet -no_ign_eof 2>/dev/null)"
check "s_client -tls1_2 refused" 1 "$(timeout 5 openssl s_client -connect "127.0.0.1:$PORT" -tls1_2 < /dev/null > /dev/null 2>&1; echo $?)"
stop_server
check "server log"        "tlsecho: 5 handshake(s), 2 failed, 5 line(s)" "$(tail -1 "$WORK/err")"

# openssl s_server as the server: -rev sends each line back reversed.
P2=$((20000 + RANDOM % 20000))
openssl s_server -accept "127.0.0.1:$P2" -cert "$C/server.pem" -key "$C/server.key" -rev -naccept 1 > "$WORK/s_server" 2>&1 &
PIDS+=($!)
for _ in $(seq 50); do grep -q '^ACCEPT' "$WORK/s_server" && break; sleep 0.1; done
check "tlsget -> s_server" $'olleh\nstressed' "$("$B/tlsget" -C "$C/ca.pem" localhost "$P2" hello desserts 2>/dev/null)"

for name in other wronghost expired; do
    start_server "$name"
    out=$("$B/tlsget" -C "$C/ca.pem" localhost "$PORT" x 2>&1)
    case $name in
        other)     want="tlsget: certificate verification failed: unable to get local issuer certificate (depth 0)" ;;
        wronghost) want="tlsget: certificate verification failed: hostname mismatch (depth 0)" ;;
        expired)   want="tlsget: certificate verification failed: certificate has expired (depth 0)" ;;
    esac
    check "refuses $name" "$want" "$out"
    stop_server
done
start_server other
check "-k skips verification" "tlsget: TLSv1.3 TLS_AES_256_GCM_SHA384, server CN=localhost (NOT verified: -k)" \
                              "$("$B/tlsget" -k localhost "$PORT" x 2>&1 > /dev/null)"
stop_server

# Client certificates.
start_server server -a "$C/ca.pem"
check "mTLS: no certificate"  "tlsget: read: tlsv13 alert certificate required (SSL routines)" \
                              "$("$B/tlsget" -C "$C/ca.pem" localhost "$PORT" x 2>&1 | tail -1)"
check "mTLS: alice"           "x" "$("$B/tlsget" -C "$C/ca.pem" -c "$C/client.pem" -K "$C/client.key" localhost "$PORT" x 2>/dev/null)"
stop_server
grep -q ', client CN=alice$' "$WORK/err" && echo "ok   server logs the client" || { echo "FAIL client not logged"; fails=$((fails + 1)); }

check "missing certificate file" 1 "$("$B/tlsecho" -c "$C/nope.pem" -k "$C/server.key" > /dev/null 2>&1; echo $?)"
check "usage"                    2 "$("$B/tlsecho" > /dev/null 2>&1; echo $?)"

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
