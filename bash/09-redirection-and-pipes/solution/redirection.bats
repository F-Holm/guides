#!/usr/bin/env bats
# Tests the three scripts, from the folder in $DIR, or from this one.
# shellcheck disable=SC2016      # some $ are meant to stay as they are

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
}

@test "logged: each output goes to its place, and the log has both" {
    run --separate-stderr "$DIR/logged.sh" log sh -c 'echo "  a \ b"; echo c >&2; echo d'
    [ "$status" -eq 0 ]
    [ "$output" = '  a \ b
d' ]
    [ "$stderr" = c ]
    [ "$(sort log)" = '[err] c
[out]   a \ b
[out] d' ]
}

@test "logged: the exit code is that of the command" {
    run "$DIR/logged.sh" log sh -c 'echo bye; exit 42'
    [ "$status" -eq 42 ]
    [ "$(cat log)" = "[out] bye" ]
}

@test "logged: arguments with spaces, and stdin" {
    run "$DIR/logged.sh" log printf '%s|' "a  b" "*"
    [ "$output" = "a  b|*|" ]
    output=$(echo hello | "$DIR/logged.sh" log tr a-z A-Z)
    [ "$output" = HELLO ]
}

@test "logged: when it ends, the log is complete" {
    for _ in 1 2 3 4 5; do
        "$DIR/logged.sh" log sh -c 'seq 200; seq 200 >&2' > /dev/null 2>&1
        [ "$(grep -c out log)" -eq 200 ]
        [ "$(grep -c err log)" -eq 200 ]
    done
}

@test "logged: a log that cannot be written" {
    run "$DIR/logged.sh" /nosuch/log touch executed
    [ "$status" -eq 2 ]
    [ ! -e executed ]
}

@test "dirdiff" {
    mkdir -p a/sub b/sub "b/new folder"
    echo 1 | tee a/same b/same a/sub/changed "a/only a" > /dev/null
    echo 2 | tee b/sub/changed "b/new folder/x" > /dev/null
    run "$DIR/dirdiff.sh" a b
    [ "$status" -eq 1 ]
    [ "$output" = "+ new folder/x
- only a
! sub/changed" ]
    run "$DIR/dirdiff.sh" a a
    [ "$status" -eq 0 ]
    [ -z "$output" ]
    run "$DIR/dirdiff.sh" a nosuch
    [ "$status" -eq 2 ]
}

@test "dirdiff leaves no temporary files" {
    mkdir a b
    touch a/x
    run "$DIR/dirdiff.sh" a b
    [ "$(find . | LC_ALL=C sort | xargs)" = ". ./a ./a/x ./b" ]
}

@test "new-script: a script that works" {
    USER=ana run "$DIR/new-script.sh" hello.sh 'says "hello" for $5'
    [ "$status" -eq 0 ]
    [ "$(sed -n 2,3p hello.sh)" = "# hello.sh: says \"hello\" for \$5
# Created by ana on $(date +%F)" ]
    run ./hello.sh "a b" c
    [ "$output" = "./hello.sh: 2 arguments" ]
}

@test "new-script never overwrites" {
    echo precious > old.sh
    run "$DIR/new-script.sh" old.sh "another"
    [ "$status" -eq 1 ]
    [ "$(cat old.sh)" = precious ]
}
