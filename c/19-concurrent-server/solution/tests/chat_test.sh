#!/usr/bin/env bash
# Scripted multi-client test using bash's /dev/tcp.  Usage: tests/chat_test.sh path/to/chatd
set -u
BIN=${1:?usage: chat_test.sh path/to/chatd}
PORT=${PORT:-9519}
fails=0

"$BIN" "$PORT" 2>/dev/null &
SERVER=$!
sleep 0.3

connect() { exec {fd}<>"/dev/tcp/127.0.0.1/$PORT"; eval "$1=$fd"; }
say()     { printf '%s\n' "$2" >&"$1"; }
# expect <fd> <exact line>: reads one line (1 s timeout) and compares
expect() {
    local line
    if IFS= read -r -t 1 -u "$1" line && [ "$line" = "$2" ]; then
        echo "ok   $2"
    else
        echo "FAIL expected '$2', got '${line:-<nothing>}'"; fails=$((fails + 1))
    fi
}

connect A; expect "$A" "* welcome, guest1! commands: /nick /who /msg /quit"
connect B; expect "$B" "* welcome, guest2! commands: /nick /who /msg /quit"
expect "$A" "* guest2 joined"

say "$A" "/nick ana";           expect "$A" "* guest1 is now ana"; expect "$B" "* guest1 is now ana"
say "$B" "hi all";              expect "$A" "guest2: hi all"
say "$A" "/msg guest2 psst";    expect "$B" "[private] ana: psst"
say "$A" "/who";                expect "$A" "* online: ana, guest2"
say "$B" "/nick ana";           expect "$B" "* nick ana is taken"
printf 'split ' >&"$B"; sleep 0.2; printf 'line\r\n' >&"$B"
                                expect "$A" "guest2: split line"
say "$B" "/quit";               expect "$B" "* bye"; expect "$A" "* guest2 left"

connect C; expect "$C" "* welcome, guest3! commands: /nick /who /msg /quit"
expect "$A" "* guest3 joined"
head -c 600 /dev/zero | tr '\0' x >&"$C"
expect "$C" "* line too long"; expect "$A" "* guest3 left"

kill -TERM "$SERVER"
expect "$A" "* server shutting down"
wait "$SERVER"; status=$?
[ "$status" -eq 0 ] && echo "ok   exit status 0" || { echo "FAIL exit status $status"; fails=$((fails + 1)); }

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails failure(s)"; exit 1; }
