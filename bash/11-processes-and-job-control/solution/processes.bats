#!/usr/bin/env bats
# Tests the three scripts, from the folder in $DIR, or from this one.
# shellcheck disable=SC2016      # the programs after sh -c

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
}

# Milliseconds since a moment that does not matter.
now() { echo $((${EPOCHREALTIME/[.,]/} / 1000)); }

@test "pool: the results are in order, although the processes are not" {
    run "$DIR/pool.sh" 3 sh -c 'sleep "0.$1"; echo "$1 a"; echo "$1 b"' _ < <(printf '3\n1\n2\n')
    [ "$status" -eq 0 ]
    [ "$output" = "3 a
3 b
1 a
1 b
2 a
2 b" ]
}

@test "pool: the items are one argument, whatever they contain" {
    run "$DIR/pool.sh" 2 printf '<%s>' < <(printf '%s\n' 'a  b' '*' '$(touch hacked)')
    [ "$output" = '<a  b><*><$(touch hacked)>' ]
    [ ! -e hacked ]
}

@test "pool: at most N at the same time, and N when possible" {
    cat > worker << 'END'
#!/bin/sh
mkdir "running.$1"
ls -d running.* | wc -l >> counts
sleep 0.2
rmdir "running.$1"
END
    chmod +x worker
    seq 9 | "$DIR/pool.sh" 3 ./worker
    [ "$(sort -n counts | tail -1)" -eq 3 ]
    [ "$(wc -l < counts)" -eq 9 ]
}

@test "pool: a slow one does not stop the others" {
    start=$(now)
    printf '%s\n' 0.8 0.2 0.2 0.2 | "$DIR/pool.sh" 2 sleep
    (($(now) - start < 1300)) # and not 0.8 + 0.2 + 0.2, by groups of two
}

@test "pool: failures" {
    run --separate-stderr "$DIR/pool.sh" 2 sh -c 'echo "$1"; exit "$1"' _ < <(printf '0\n5\n0\n7\n')
    [ "$status" -eq 1 ]
    [ "${#lines[@]}" -eq 4 ]
    [ "$stderr" = "pool.sh: failed (5): 5
pool.sh: failed (7): 7" ]
}

@test "pool: no items, and wrong uses" {
    run "$DIR/pool.sh" 2 echo < /dev/null
    [ "$status" -eq 0 ] && [ -z "$output" ]
    run "$DIR/pool.sh" 0 echo < /dev/null
    [ "$status" -eq 2 ]
}

@test "limit: a fast command" {
    start=$(now)
    run "$DIR/limit.sh" 5 sh -c 'echo "$1"; exit 3' _ "a  b"
    [ "$status" -eq 3 ]
    [ "$output" = "a  b" ]
    (($(now) - start < 1000))
    [ "$(echo hello | "$DIR/limit.sh" 5 cat)" = hello ]
}

@test "limit: a slow command" {
    start=$(now)
    run "$DIR/limit.sh" 0.3 sleep 10
    [ "$status" -eq 124 ]
    (($(now) - start < 2000))
}

@test "limit: one that ignores TERM" {
    run "$DIR/limit.sh" 0.2 bash -c 'echo $$ > pid; trap "" TERM; while :; do sleep 0.1; done'
    [ "$status" -eq 124 ]
    sleep 0.2
    run kill -0 "$(cat pid)"
    [ "$status" -ne 0 ]
}

@test "counter: many at the same time" {
    for _ in {1..60}; do "$DIR/counter.sh" n >> results & done
    wait
    [ "$(cat n)" -eq 60 ]
    [ "$(sort -n results)" = "$(seq 60)" ]
}
