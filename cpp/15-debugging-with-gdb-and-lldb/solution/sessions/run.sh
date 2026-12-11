#!/usr/bin/env bash
# Replays every documented session in batch mode, against the buggy programs in
# ../starter: gdb with the g++ build, lldb with the clang++ build.
#   Usage: sessions/run.sh [gdb|lldb|all] [N]
set -u
cd "$(dirname "$0")/.."
which=${1:-all}
only=${2:-}
STARTER=../starter
GBIN=$STARTER/build/debug
LBIN=$STARTER/build/clang-debug
OUT=build/sessions
mkdir -p "$OUT"
export DEBUGINFOD_URLS=       # no symbol downloads: they can hang without network
T=60

make -s -C "$STARTER" debug clang > /dev/null

run_gdb()  { timeout $T gdb -q -batch -nx -x "$@" < /dev/null 2>&1; }
run_lldb() { timeout $T lldb -b -x -s "$@" < /dev/null 2>&1; }
want()     { [ -z "$only" ] || [ "$only" = "$1" ]; }
use()      { [ "$which" = all ] || [ "$which" = "$1" ]; }

session() {   # session <N> <name> <program>: runs the program under each debugger
    local n=$1 name=$2 prog=$3
    want "$n" || return 0
    if use gdb; then run_gdb "sessions/$n-$name.gdb" "$GBIN/$prog" > "$OUT/$n-$name.gdb.txt"; echo "$OUT/$n-$name.gdb.txt"; fi
    if use lldb; then run_lldb "sessions/$n-$name.lldb" -- "$LBIN/$prog" > "$OUT/$n-$name.lldb.txt"; echo "$OUT/$n-$name.lldb.txt"; fi
}

session 1 orders orders
session 2 sessions sessions
session 3 shapes shapes

if want 4; then
    for dbg in gdb lldb; do
        use $dbg || continue
        bin=$GBIN; [ $dbg = lldb ] && bin=$LBIN
        "$bin/ledger" > /dev/null 2>&1 &
        pid=$!
        sleep 0.5
        if [ $dbg = gdb ]; then run_gdb sessions/4-ledger.gdb -p "$pid"; else run_lldb sessions/4-ledger.lldb -p "$pid"; fi \
            > "$OUT/4-ledger.$dbg.txt"
        kill "$pid"
        echo "$OUT/4-ledger.$dbg.txt"
    done
fi

session 5 stats stats

if want 6; then
    for dbg in gdb lldb; do
        use $dbg || continue
        bin=$GBIN; [ $dbg = lldb ] && bin=$LBIN
        work=$(mktemp -d)
        # Aborts on purpose; the outer redirection also hides the shell's "Aborted" notice.
        { (cd "$work" && ulimit -c unlimited && "$OLDPWD/$bin/orders" > /dev/null 2>&1); } 2> /dev/null
        core=$(ls -t "$work"/core* 2>/dev/null | head -1)
        if [ -z "$core" ]; then
            echo "no core file: check 'ulimit -c' and /proc/sys/kernel/core_pattern" >&2
        elif [ $dbg = gdb ]; then
            run_gdb sessions/6-core.gdb "$bin/orders" "$core" > "$OUT/6-core.gdb.txt"
            echo "$OUT/6-core.gdb.txt"
        else
            run_lldb sessions/6-core.lldb -c "$core" "$bin/orders" > "$OUT/6-core.lldb.txt"
            echo "$OUT/6-core.lldb.txt"
        fi
        rm -rf "$work"
    done
fi
