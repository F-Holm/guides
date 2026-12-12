#!/usr/bin/env bash
# pool.sh N COMMAND [ARGUMENT]... < ITEMS: runs the command once for each line of
# stdin, which is its last argument, with N processes at the same time at most. The
# output of each one is printed in a block, in the order of the items.
set -u

if [[ ! ${1-} =~ ^[1-9][0-9]*$ ]] || (($# < 2)); then
    echo "usage: pool.sh N COMMAND [ARGUMENT]... < ITEMS" >&2
    exit 2
fi
limit=$1
shift

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
mapfile -t items
declare -A index_of=() # PID -> index
codes=()
running=0 printed=0

# Waits for any process to end, and prints the results that are next in order.
collect() {
    local pid code index
    wait -n -p pid # -p stores which one it was
    code=$?
    index=${index_of[$pid]}
    codes[index]=$code
    ((running -= 1))
    while ((printed < ${#items[@]})) && [[ -v codes[printed] ]]; do
        cat "$tmp/$printed.out"
        cat "$tmp/$printed.err" >&2
        ((printed += 1))
    done
}

for i in "${!items[@]}"; do
    ((running < limit)) || collect
    # Without the < /dev/null, they would share the stdin of this script.
    "$@" "${items[i]}" < /dev/null > "$tmp/$i.out" 2> "$tmp/$i.err" &
    index_of[$!]=$i
    ((running += 1))
done
while ((running > 0)); do
    collect
done

failed=0
for i in "${!items[@]}"; do
    if ((codes[i] != 0)); then
        echo "pool.sh: failed (${codes[i]}): ${items[i]}" >&2
        failed=1
    fi
done
exit "$failed"
