#!/usr/bin/env bash
# INCR a counter 200 times through a server that drops 30% of datagrams in each
# direction. With deduplication, the final value must be exactly 200.
# Usage: tests/loss.sh <dir containing udpkv and udpkv-server>
set -u
BIN=${1:?usage: loss.sh <build dir>}
PORT=${PORT:-9318}
N=200

"$BIN/udpkv-server" -l 30 "$PORT" 2>/dev/null &
SERVER=$!
trap 'kill $SERVER 2>/dev/null' EXIT
sleep 0.3

# Short timeouts and many attempts: localhost answers in microseconds.
client() { "$BIN/udpkv" -n 20 -t 20 localhost "$PORT" "$@"; }

for _ in $(seq $N); do
    client INCR counter > /dev/null || { echo "INCR failed (timeout?)"; exit 1; }
done

value=$(client GET counter)
if [ "$value" = "$N" ]; then
    echo "counter = $value after $N INCRs with 30% loss: OK"
else
    echo "counter = $value after $N INCRs with 30% loss: FAIL (expected $N)"
    exit 1
fi
