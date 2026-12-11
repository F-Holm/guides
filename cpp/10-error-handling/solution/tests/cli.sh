#!/usr/bin/env bash
# Usage: tests/cli.sh <directory with confcheck>
set -u
B=${1:?usage: cli.sh <build-dir>}
C=$(dirname "$0")/configs
fails=0
ok() { echo "ok   $1"; }
ko() { echo "FAIL $1"; fails=$((fails + 1)); }
expect() {  # expect <name> <status> <stdout+stderr> -- command...
    local name=$1 want_status=$2 want_out=$3
    shift 4
    local out status
    out=$(cd "$C" && "$@" 2>&1)
    status=$?
    [ "$status" -eq "$want_status" ] && [ "$out" = "$want_out" ] && ok "$name" || ko "$name: status $status, output: $out"
}
X=$(cd "$B" && pwd)/confcheck

expect "good" 0 "good.conf: ok: example.org:8443 tls=true workers=8" -- "$X" good.conf
expect "minimal" 0 "minimal.conf: ok: localhost:8080 tls=false workers=1" -- "$X" minimal.conf
expect "syntax" 1 "syntax.conf: line 3: syntax error: expected 'key = value'" -- "$X" syntax.conf
expect "duplicate" 1 "duplicate.conf: line 5: duplicate key: 'server.host' is already set" -- "$X" duplicate.conf
expect "range" 1 "range.conf: bad value: server.port: 70000 is not in [1, 65535]" -- "$X" range.conf
expect "no host" 1 "nohost.conf: missing key: server.host" -- "$X" nohost.conf
expect "missing file" 2 "nope.conf: I/O error: nope.conf: No such file or directory" -- "$X" nope.conf
expect "override" 0 "minimal.conf: ok: localhost:9000 tls=true workers=1" -- "$X" -o server.port=9000 -o server.tls=on minimal.conf
expect "bad override" 1 "minimal.conf: bad value: server.port: 'x' is not an integer" -- "$X" -o server.port=x minimal.conf
out=$(cd "$C" && "$X" good.conf syntax.conf nope.conf 2>/dev/null); status=$?
[ $status -eq 2 ] && [ "$out" = "good.conf: ok: example.org:8443 tls=true workers=8" ] && ok "worst status wins" || ko "worst status: $status"
[ "$fails" -eq 0 ] && echo "all CLI tests passed" || exit 1
