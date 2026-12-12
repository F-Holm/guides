#!/usr/bin/env bats
# Tests disk-alert.sh without any full disk, network, or waiting.
# $SCRIPT is the script to test. mutate.sh changes it.
# shellcheck disable=SC2016      # the code of the mocks is for another shell

bats_require_minimum_version 1.5.0

setup() {
    load mocks
    SCRIPT=${SCRIPT:-$BATS_TEST_DIRNAME/../starter/disk-alert.sh}
    export STATE_DIR=$BATS_TEST_TMPDIR/state TODAY=2030-01-31
    URL=https://chat.example/hook
    mocks_setup
    mock hostname 'echo box'
    mock date 'echo "$TODAY"'
    mock sleep
    # The message is what comes after --data-raw.
    mock curl 'while [ "$1" != --data-raw ]; do shift; done; echo "$2" >> "$MOCKS/sent"'
    disks "50% /"
}

disks() { # disks "PERCENT PATH"...: what df says
    printf '%s\n' "Use% Mounted on" "${@/#/ }" > "$BATS_TEST_TMPDIR/df"
    mock df 'cat "$BATS_TEST_TMPDIR/df"'
}

assert_sent() { # assert_sent TEXT...: these messages, and no other
    local expected=""
    (($# == 0)) || expected=$(printf '%s\n' "$@")
    diff <(echo "$expected") <(cat "$MOCKS/sent" 2> /dev/null || echo)
}

@test "nothing is full: no messages" {
    disks "0% /" "89% /data"
    run "$SCRIPT" "$URL"
    [ "$status" -eq 0 ]
    [ -z "$output" ]
    [ "$(calls curl)" -eq 0 ]
}

@test "one message for each full disk, in any order" {
    disks "95% /" "10% /home" "- /proc" "90% /mnt/my disk" "100% /data"
    run "$SCRIPT" "$URL"
    [ "$status" -eq 0 ]
    assert_sent "box: / is at 95%" "box: /mnt/my disk is at 90%" "box: /data is at 100%"
}

@test "-l changes the limit" {
    disks "49% /" "50% /data"
    "$SCRIPT" -l 50 "$URL"
    assert_sent "box: /data is at 50%"
}

@test "the messages go to the URL, and HTTP errors are failures" {
    disks "95% /"
    "$SCRIPT" "$URL"
    grep -qF "'$URL'" "$MOCKS/curl.calls"
    grep -qE -- "'(-[a-zA-Z]*f[a-zA-Z]*|--fail)'" "$MOCKS/curl.calls"
}

@test "each disk, only once a day" {
    disks "95% /data2" "95% /aXb"
    "$SCRIPT" "$URL"
    "$SCRIPT" "$URL"
    assert_sent "box: /data2 is at 95%" "box: /aXb is at 95%"
    # Names that are similar, but not the same
    disks "96% /data2" "95% /data" "95% /a.b"
    "$SCRIPT" "$URL"
    assert_sent "box: /data2 is at 95%" "box: /aXb is at 95%" \
        "box: /data is at 95%" "box: /a.b is at 95%"
}

@test "the next day, again" {
    disks "95% /"
    "$SCRIPT" "$URL"
    TODAY=2030-02-01 "$SCRIPT" "$URL"
    assert_sent "box: / is at 95%" "box: / is at 95%"
}

@test "a temporary failure: it tries again, and waits" {
    disks "95% /"
    mock curl '[ "$n" -eq 3 ]'
    run "$SCRIPT" "$URL"
    [ "$status" -eq 0 ]
    [ "$(calls curl)" -eq 3 ]
    [ "$(cat "$MOCKS/sleep.calls")" = "'1'
'2'" ]
}

@test "a permanent failure: three times, the code 1, and the rest continues" {
    disks "95% /" "96% /data"
    mock curl '[[ $* == */data* ]]'
    run --separate-stderr "$SCRIPT" "$URL"
    [ "$status" -eq 1 ]
    [ -z "$output" ]
    [[ $stderr == *"could not report /" ]]
    [ "$(calls curl)" -eq 4 ]
    [ "$(calls sleep)" -eq 2 ]
}

@test "what could not be sent is sent the next time" {
    disks "95% /"
    mock curl 'exit 7'
    run "$SCRIPT" "$URL"
    mock curl
    rm "$MOCKS/curl.calls"
    "$SCRIPT" "$URL"
    [ "$(calls curl)" -eq 1 ]
}

@test "wrong uses" {
    wrong() {
        run "$SCRIPT" "$@"
        [ "$status" -eq 2 ] && [[ $output == usage:* ]] && [ "$(calls df)" -eq 0 ]
    }
    wrong
    wrong "$URL" more
    wrong -x "$URL"
    wrong -l
    wrong -l many "$URL"
}
