#!/usr/bin/env bash
# Fault-injection tests for safecp.  Usage: tests/run.sh path/to/safecp
set -u
BIN=$(realpath "${1:?usage: run.sh path/to/safecp}")
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT
cd "$WORK"

head -c 200000 /dev/urandom > src.bin     # 4 reads of 64 KiB
fails=0

# expect <SAFECP_FAIL spec> <expected exit status>
expect() {
    local spec=$1 want=$2
    rm -f dst.bin dst.bin.tmp
    SAFECP_FAIL=$spec "$BIN" src.bin dst.bin 2> err.txt
    local got=$?
    local problem=""
    [ "$got" -eq "$want" ] || problem="exit $got, expected $want"
    [ -e dst.bin.tmp ] && problem="$problem; dst.bin.tmp left behind"
    if [ "$want" -eq 0 ]; then
        cmp -s src.bin dst.bin || problem="$problem; copy differs"
    else
        [ -s err.txt ] || problem="$problem; no error message"
        [ -e dst.bin ] && problem="$problem; dst.bin created"
    fi
    if [ -n "$problem" ]; then
        echo "FAIL $spec: $problem"; fails=$((fails + 1))
    else
        echo "ok   $spec ($(head -c 70 err.txt | tr -d '\n'))"
    fi
}

expect "none:1"          0
expect "open:1"          66   # EX_NOINPUT
expect "open:2"          73   # EX_CANTCREAT
expect "malloc:1"        71   # EX_OSERR
expect "read:1"          74   # EX_IOERR
expect "read:3"          74
expect "write:1:ENOSPC"  74
expect "write:4"         74
expect "fsync:1"         74
expect "close:1"         74
expect "rename:1"        74
expect "read:2:EINTR"    0    # retried transparently
expect "write:3:EINTR"   0

"$BIN" /etc dst.bin 2>/dev/null; [ $? -eq 66 ] && echo "ok   directory source" || { echo "FAIL directory source"; fails=$((fails + 1)); }
"$BIN" 2>/dev/null;              [ $? -eq 64 ] && echo "ok   usage"            || { echo "FAIL usage"; fails=$((fails + 1)); }

[ "$fails" -eq 0 ] && echo "all tests passed" || { echo "$fails test(s) failed"; exit 1; }
