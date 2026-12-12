#!/usr/bin/env bats
# Tests the two scripts, from the folder in $DIR, or from this one.
# shellcheck disable=SC2016      # the programs after sh -c

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
    mkdir -p w/queue
}

teardown() {
    [ -z "${pid-}" ] || kill -KILL "$pid" 2> /dev/null || true
}

start() { # starts a worker, and waits until it is ready. 3 belongs to bats
    "$DIR/worker.sh" w 2>> log 3>&- &
    pid=$!
    until_true 'grep -q configuration log'
}

until_true() { # until_true CODE: waits for it, 5 seconds at most
    for _ in {1..100}; do
        if eval "$1"; then return 0; fi
        sleep 0.05
    done
    echo "never: $1"
    cat log
    return 1
}

stopped() { # it ended, with the code $1, and left nothing behind
    code=0
    wait "$pid" || code=$?
    pid=""
    [ "$code" -eq "$1" ]
    [ -z "$(find w -name 'tmp.*')" ]
}

@test "worker: processes the queue, and stops with TERM" {
    echo one > w/queue/a
    echo two > "w/queue/b c"
    start
    until_true '[ -e "w/done/b c" ]'
    [ "$(cat w/done/a "w/done/b c")" = "ONE
TWO" ]
    [ -z "$(ls w/queue)" ]
    kill -TERM "$pid"
    stopped 0
    grep -q "bye (0)" log
}

@test "worker: while it waits, it stops at once" {
    start
    sleep 0.3
    SECONDS=0
    kill -TERM "$pid"
    stopped 0
    [ "$SECONDS" -le 1 ]
}

@test "worker: TERM in the middle of a file finishes it, and no other" {
    echo "PAUSE=0.5" > w/config
    echo one > w/queue/a
    echo two > w/queue/b
    start
    sleep 0.1
    kill -TERM "$pid"
    stopped 0
    [ "$(cat w/done/a)" = ONE ]
    [ -e w/queue/b ]
    [ ! -e w/done/b ]
}

@test "worker: HUP reads the configuration" {
    start
    echo "PREFIX=new-" > w/config
    kill -HUP "$pid"
    until_true 'grep -q PREFIX=new- log'
    echo one > w/queue/a
    kill -HUP "$pid" # so that it does not wait for the end of its nap
    until_true '[ -e w/done/new-a ]'
    kill -TERM "$pid"
    stopped 0
}

@test "worker: only one for each folder, also after a kill -9" {
    start
    run "$DIR/worker.sh" w
    [ "$status" -eq 1 ]
    kill -KILL "$pid"
    wait "$pid" || true
    : > log
    start
    kill -TERM "$pid"
    code=0
    wait "$pid" || code=$?
    pid=""
    [ "$code" -eq 0 ]
}

@test "edit: changes the file, and keeps its permissions" {
    printf 'b\na\n' > f
    chmod 640 f
    "$DIR/edit.sh" f sort
    [ "$(cat f)" = "a
b" ]
    [ "$(stat -c %a f)" = 640 ]
}

@test "edit: a failure does not change anything" {
    echo precious > f
    run "$DIR/edit.sh" f sh -c 'echo half; exit 1'
    [ "$status" -eq 1 ]
    [ "$(cat f)" = precious ]
    [ "$(ls)" = "f
w" ]
}

@test "edit: nor does a signal" {
    echo precious > f
    "$DIR/edit.sh" f sh -c 'echo half; sleep 0.5' 3>&- &
    sleep 0.2
    kill -TERM $!
    wait $! || true
    [ "$(cat f)" = precious ]
    [ "$(ls)" = "f
w" ]
}
