#!/usr/bin/env bash
# End-to-end tests of securechatd with real TLS clients.
# Usage: tests/chat_test.sh <build-dir containing securechatd and securechat>
#
# Each interactive client runs in the background with named pipes for stdin and
# stdout, because bash's /dev/tcp (used in exercise 19) cannot speak TLS.
set -u
BIN=$(cd "${1:?usage: chat_test.sh <build-dir>}" && pwd)
HERE=$(cd "$(dirname "$0")" && pwd)
PORT=${PORT:-9719}
W=$(mktemp -d)
C=$W/pki
pids=()
cleanup() { kill "${pids[@]}" 2>/dev/null; wait 2>/dev/null; rm -rf "$W"; }
trap cleanup EXIT
"$HERE/gen-certs.sh" "$C" > /dev/null
fails=0
pass() { echo "ok   $1"; }
fail() { echo "FAIL $1"; fails=$((fails + 1)); }

declare -A IN OUT
# client <name> [securechat options...]: starts an interactive client
client() {
    local name=$1; shift
    mkfifo "$W/$name.in" "$W/$name.out"
    "$BIN/securechat" -C "$C/ca.pem" "$@" localhost "$PORT" < "$W/$name.in" > "$W/$name.out" 2> "$W/$name.err" &
    pids+=($!)
    local i o
    exec {i}> "$W/$name.in"
    exec {o}< "$W/$name.out"
    IN[$name]=$i
    OUT[$name]=$o
}
say() { printf '%s\n' "$2" >&"${IN[$1]}"; }
bye() { exec {IN[$1]}>&-; }                       # close stdin: the client sends close_notify
expect() {                                        # expect <name> <exact line>
    local line
    if IFS= read -r -t 3 -u "${OUT[$1]}" line && [ "$line" = "$2" ]; then pass "$1 <- $2"; else
        fail "$1: expected '$2', got '${line:-<nothing>}'"; fi
}
log_has() {                                       # log_has <description> <regex>: waits up to 3 s
    for _ in $(seq 30); do grep -qE "$2" "$W/server.log" && { pass "$1"; return; }; sleep 0.1; done
    fail "$1: no log line matching '$2'"
}
start_server() {
    "$BIN/securechatd" -p "$PORT" -T 1000 "$@" "$C/server.pem" "$C/server.key" 2> "$W/server.log" &
    SERVER=$!
    pids+=($SERVER)
    sleep 0.5
}
stop_server() {
    kill -TERM "$SERVER"
    wait "$SERVER"; local status=$?
    [ "$status" -eq 0 ] && pass "server exit status 0" || fail "server exit status $status"
}

echo "# --- server authentication only ---"
start_server
client A; expect A "* welcome, guest1! commands: /nick /who /msg /quit"
client B; expect B "* welcome, guest2! commands: /nick /who /msg /quit"
expect A "* guest2 joined"
say A "/nick ana";            expect A "* guest1 is now ana"; expect B "* guest1 is now ana"
say B "hi all";               expect A "guest2: hi all"
say A "/msg guest2 psst";     expect B "[private] ana: psst"
say A "/who";                 expect A "* online: ana, guest2"
say B "/nick ana";            expect B "* nick ana is taken"
printf 'split ' >&"${IN[B]}"; sleep 0.2; printf 'line\r\n' >&"${IN[B]}"
                              expect A "guest2: split line"
say B "/quit";                expect B "* bye"; expect A "* guest2 left"

client L; expect L "* welcome, guest3! commands: /nick /who /msg /quit"; expect A "* guest3 joined"
head -c 600 /dev/zero | tr '\0' x >&"${IN[L]}"
expect L "* line too long";   expect A "* guest3 left"

# -brief (unlike -quiet, which implies -ign_eof) ends the session at the end of stdin.
out=$( (printf '/who\n'; sleep 0.5) | openssl s_client -brief -connect "127.0.0.1:$PORT" -CAfile "$C/ca.pem" \
       -verify_return_error -verify_hostname localhost 2>/dev/null)
grep -qx '\* online: ana, guest4' <<< "$out" && pass "openssl s_client works as a chat client" \
    || fail "s_client: got '$out'"
expect A "* guest4 joined";   expect A "* guest4 left"

printf 'hello\n' | nc -q 1 127.0.0.1 "$PORT" > /dev/null 2>&1
log_has "plain TCP client: handshake fails" "handshake failed: .*(wrong version number|packet length too long|http request|record layer failure)"
exec {idle}<>"/dev/tcp/127.0.0.1/$PORT"           # connects, never starts TLS
log_has "idle connection: handshake timeout" "handshake timeout"
exec {idle}>&-
echo hi | "$BIN/securechat" -C "$C/other-ca.pem" localhost "$PORT" > /dev/null 2> "$W/wrongca.err"
grep -q "certificate verification failed" "$W/wrongca.err" && pass "client rejects a server from another CA" \
    || fail "wrong CA: $(cat "$W/wrongca.err")"
say A "/who";                 expect A "* online: ana"

# A client that stops reading: its queue fills up and the server drops it,
# without blocking anyone else (exercise 19's backpressure, through TLS).
mkfifo "$W/slow.in" "$W/slow.out"
openssl s_client -quiet -connect "127.0.0.1:$PORT" -CAfile "$C/ca.pem" < "$W/slow.in" > "$W/slow.out" 2>/dev/null &
pids+=($!)
exec {slow_in}> "$W/slow.in"; exec {slow_out}< "$W/slow.out"   # opened, never read
expect A "* guest5 joined"
line=$(head -c 400 /dev/zero | tr '\0' y)
for _ in $(seq 20000); do printf '%s\n' "$line"; done >&"${IN[A]}"
log_has "slow client dropped" "guest5 disconnected: too slow"
expect A "* guest5 left"
exec {slow_in}>&- {slow_out}<&-

stop_server
expect A "* server shutting down"
bye A

echo "# --- mutual TLS: client certificates, nick = certificate CN ---"
unset IN OUT; declare -A IN OUT
rm -f "$W"/*.in "$W"/*.out
start_server -a "$C/ca.pem"
client alice -c "$C/alice.pem" -k "$C/alice.key"; expect alice "* welcome, alice! commands: /nick /who /msg /quit"
client bob   -c "$C/bob.pem"   -k "$C/bob.key";   expect bob   "* welcome, bob! commands: /nick /who /msg /quit"
expect alice "* bob joined"
say alice "/nick mallory";    expect alice "* your nick comes from your certificate"
client alice2 -c "$C/alice.pem" -k "$C/alice.key"; expect alice2 "* alice is already connected"
log_has "second alice rejected" "alice is already connected"
echo hi | "$BIN/securechat" -C "$C/ca.pem" localhost "$PORT" > /dev/null 2>&1
log_has "no client certificate: rejected" "handshake failed: peer did not return a certificate"
echo hi | "$BIN/securechat" -C "$C/ca.pem" -c "$C/mallory.pem" -k "$C/mallory.key" localhost "$PORT" > /dev/null 2>&1
log_has "certificate from another CA: rejected" "handshake failed: certificate verify failed"
echo hi | "$BIN/securechat" -C "$C/ca.pem" -c "$C/badnick.pem" -k "$C/badnick.key" localhost "$PORT" > /dev/null 2>&1
log_has "invalid CN: rejected" "certificate CN is not a valid nick"
say bob "hello alice";        expect alice "bob: hello alice"   # nobody else joined or left in between
stop_server

[ -n "${KEEP_LOG:-}" ] && cp "$W/server.log" "$KEEP_LOG"
[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; echo "--- server log:"; cat "$W/server.log"; exit 1; }
