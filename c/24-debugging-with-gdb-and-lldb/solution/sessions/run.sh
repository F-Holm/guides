#!/usr/bin/env bash
# Replays every documented session in batch mode, against the buggy programs in
# ../starter, with gdb and lldb.   Usage: sessions/run.sh [gdb|lldb|all] [N]
set -u
cd "$(dirname "$0")/.."
which=${1:-all}
only=${2:-}
STARTER=../starter
BIN=$STARTER/build/debug
OUT=build/sessions
mkdir -p "$OUT"
export DEBUGINFOD_URLS=       # no symbol downloads: they can hang without network
T=60

make -s -C "$STARTER" debug release > /dev/null

run_gdb()  { timeout $T gdb -q -batch -nx -x "$@" < /dev/null 2>&1; }
run_lldb() { timeout $T lldb -b -x -s "$@" < /dev/null 2>&1; }

session() {   # session <N> <name> <args after the script...>
    local n=$1 name=$2; shift 2
    [ -n "$only" ] && [ "$only" != "$n" ] && return
    for dbg in gdb lldb; do
        [ "$which" != all ] && [ "$which" != "$dbg" ] && continue
        local script=sessions/$n-$name.$dbg
        if [ "$dbg" = gdb ]; then
            run_gdb "$script" "$@" > "$OUT/$n-$name.$dbg.txt"
        else
            [ "$1" = --args ] && set -- -- "${@:2}"
            run_lldb "$script" "$@" > "$OUT/$n-$name.$dbg.txt"
            [ "$1" = -- ] && set -- --args "${@:2}"
        fi
        echo "$OUT/$n-$name.$dbg.txt"
    done
}

session 1 inventory --args "$BIN/inventory" banana kiwi
session 2 scores    --args "$BIN/scores"
session 3 primes    --args "$BIN/primes"

if [ -z "$only" ] || [ "$only" = 4 ]; then
    "$BIN/bank" > /dev/null & pid=$!
    sleep 0.5
    for dbg in gdb lldb; do
        [ "$which" != all ] && [ "$which" != "$dbg" ] && continue
        if [ $dbg = gdb ]; then run_gdb sessions/4-bank.gdb -p "$pid"; else run_lldb sessions/4-bank.lldb -p "$pid"; fi \
            > "$OUT/4-bank.$dbg.txt"
        echo "$OUT/4-bank.$dbg.txt"
    done
    kill "$pid"
fi

session 5 spawner --args "$BIN/spawner"

if [ -z "$only" ] || [ "$only" = 6 ]; then
    work=$(mktemp -d)
    # Crashes on purpose; the outer redirection also hides the shell's "Segmentation fault" notice.
    { (cd "$work" && ulimit -c unlimited && "$OLDPWD/$BIN/inventory" banana kiwi > /dev/null); } 2> /dev/null
    core=$(ls "$work"/core* 2>/dev/null | head -1)
    if [ -z "$core" ]; then
        echo "no core file: check 'ulimit -c' and /proc/sys/kernel/core_pattern" >&2
    else
        for dbg in gdb lldb; do
            [ "$which" != all ] && [ "$which" != "$dbg" ] && continue
            if [ $dbg = gdb ]; then run_gdb sessions/6-core.gdb "$BIN/inventory" "$core"
            else run_lldb sessions/6-core.lldb -c "$core" "$BIN/inventory"; fi > "$OUT/6-core.$dbg.txt"
            echo "$OUT/6-core.$dbg.txt"
        done
    fi
    rm -rf "$work"
fi

session 7 optimized --args "$STARTER/build/release/primes"
