#!/usr/bin/env bash
# Replays every documented session in batch mode against the buggy programs
# in ../starter, and saves each transcript in target/sessions/.
#   Usage: sessions/run.sh [gdb|lldb|all] [N]
set -u
cd "$(dirname "$0")/.."
which=${1:-all}
only=${2:-}
STARTER=$(cd ../starter && pwd)
BIN=$STARTER/target/debug
OUT=target/sessions
mkdir -p "$OUT"
export DEBUGINFOD_URLS=       # no symbol downloads: they can hang without network
T=60

(cd "$STARTER" && cargo build -q && cargo build -q --profile crash) || exit 1
TEST_BIN=$(cd "$STARTER" && cargo test --no-run 2>&1 | sed -n 's/.*unittests src\/lib.rs (\(.*\))/\1/p')
TEST_BIN=$STARTER/$TEST_BIN

# stdin must not be a terminal or a pipe that stays open: lldb waits on it.
run_gdb()  { timeout $T rust-gdb -q -batch -nx -x "$@" < /dev/null 2>&1; }
run_lldb() { timeout $T rust-lldb -b -x -s "$@" < /dev/null 2>&1; }
want()     { [ -z "$only" ] || [ "$only" = "$1" ]; }
use()      { [ "$which" = all ] || [ "$which" = "$1" ]; }

session() {   # session <N> <name> <program> [args...]
    local n=$1 name=$2; shift 2
    want "$n" || return 0
    if use gdb; then run_gdb "sessions/$n-$name.gdb" --args "$@" > "$OUT/$n-$name.gdb.txt"; echo "$OUT/$n-$name.gdb.txt"; fi
    if use lldb; then run_lldb "sessions/$n-$name.lldb" -- "$@" > "$OUT/$n-$name.lldb.txt"; echo "$OUT/$n-$name.lldb.txt"; fi
}

# Sends SIGINT to the debugged program once it has had time to hang: what
# Ctrl-C does in an interactive session. Only our own `relay` processes.
interrupt_relay() {
    sleep 2
    pgrep -x -u "$(id -u)" relay | while read -r pid; do kill -INT "$pid"; done
}

session 1 orders "$BIN/orders" "$STARTER/data/orders.txt"
session 2 stock "$BIN/stock"
session 3 graph "$BIN/graph" "$STARTER/data/plan.txt"
if want 4; then
    for dbg in gdb lldb; do
        use $dbg || continue
        interrupt_relay &
        "run_$dbg" "sessions/4-relay.$dbg" $([ $dbg = gdb ] && echo --args || echo --) "$BIN/relay" > "$OUT/4-relay.$dbg.txt"
        wait
        echo "$OUT/4-relay.$dbg.txt"
    done
fi
session 5 stats "$TEST_BIN" tests::averages_each_window --exact

if want 6; then
    dir=$(mktemp -d)
    (cd "$dir" && ulimit -c unlimited && "$STARTER/target/crash/orders" "$STARTER/data/orders.txt" > /dev/null 2>&1)
    core=$(ls "$dir"/core* 2> /dev/null | head -1)    # core, or core.PID
    if [ -n "$core" ]; then
        use gdb && { timeout $T rust-gdb -q -batch -nx -x sessions/6-core.gdb "$STARTER/target/crash/orders" "$core" < /dev/null > "$OUT/6-core.gdb.txt" 2>&1; echo "$OUT/6-core.gdb.txt"; }
        use lldb && { timeout $T rust-lldb -b -x -c "$core" -s sessions/6-core.lldb "$STARTER/target/crash/orders" < /dev/null > "$OUT/6-core.lldb.txt" 2>&1; echo "$OUT/6-core.lldb.txt"; }
    else
        echo "no core file: check /proc/sys/kernel/core_pattern ($(cat /proc/sys/kernel/core_pattern))" >&2
    fi
    rm -rf "$dir"
fi
