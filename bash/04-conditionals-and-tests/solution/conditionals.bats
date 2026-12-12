#!/usr/bin/env bats
# Tests the two scripts, from the folder in $DIR, or from this one.

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
}

valid() { # valid KIND VALUE...: all of them are valid
    for value in "${@:2}"; do
        run "$DIR/valid.sh" "$1" "$value"
        [ "$status" -eq 0 ] || { echo "$1 '$value' should be valid" && return 1; }
    done
}
invalid() { # and none of these is, without any error message
    for value in "${@:2}"; do
        run "$DIR/valid.sh" "$1" "$value"
        [ "$status" -eq 1 ] || { echo "$1 '$value' should be invalid" && return 1; }
        [ -z "$output" ] || { echo "$1 '$value' printed: $output" && return 1; }
    done
}

@test "numbers" {
    valid number 0 42 -7 0042
    invalid number "" 1.5 4a "4 2" - " 4" "*" $'4\n2'
}

@test "ports" {
    valid port 1 80 65535 0080
    invalid port "" 0 65536 -1 http 99999999999999999999
}

@test "a port is never executed" {
    invalid port "a[\$(touch $BATS_TEST_TMPDIR/hacked)]"
    [ ! -e "$BATS_TEST_TMPDIR/hacked" ]
}

@test "dates" {
    valid date 2026-12-12 2024-02-29 2000-02-29 2026-08-09
    invalid date "" 2026-13-01 2026-00-10 2026-04-31 2026-01-00 2026-02-29 1900-02-29 26-1-1 2026/01/01 "2026-01-01 "
}

@test "IPv4 addresses" {
    valid ipv4 0.0.0.0 127.0.0.1 255.255.255.255 192.168.1.10
    invalid ipv4 "" 1.2.3 1.2.3.4.5 256.1.1.1 1.2.3.04 1a2a3a4 a.b.c.d
}

@test "wrong uses of valid.sh have the code 2, and a message" {
    run "$DIR/valid.sh"
    [ "$status" -eq 2 ] && [ -n "$output" ]
    run "$DIR/valid.sh" number
    [ "$status" -eq 2 ] && [ -n "$output" ]
    run "$DIR/valid.sh" color red
    [ "$status" -eq 2 ] && [ -n "$output" ]
}

@test "describe" {
    cd "$BATS_TEST_TMPDIR" || return
    mkdir empty "full one"
    touch "full one/.hidden" empty.txt
    echo x | tee photo.jpg a.tar.gz notes run.sh > /dev/null
    chmod +x run.sh
    ln -s notes good
    ln -s nowhere bad
    run "$DIR/describe.sh" empty "full one" empty.txt photo.jpg a.tar.gz notes run.sh good bad /dev/null
    [ "$status" -eq 0 ]
    [ "$output" = "empty: empty folder
full one: folder
empty.txt: file, empty
photo.jpg: picture
a.tar.gz: archive
notes: file
run.sh: script, executable
good: link to notes
bad: broken link to nowhere
/dev/null: something special" ]
}

@test "describe: a path that does not exist" {
    run "$DIR/describe.sh" /nowhere /
    [ "$status" -eq 1 ]
    [ "$output" = "/nowhere: does not exist
/: folder" ]
}
