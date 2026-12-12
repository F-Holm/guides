#!/usr/bin/env bats
# Tests lib.bash and greet.sh, from the folder in $DIR, or from this one.
# shellcheck disable=SC2016      # the programs after bash -c

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    # shellcheck source=lib.bash
    source "$DIR/lib.bash"
}

@test "loading the library prints nothing, also twice, and with set -eu" {
    run bash -euc 'source "$1"; source "$1"' _ "$DIR/lib.bash"
    [ "$status" -eq 0 ]
    [ -z "$output" ]
}

@test "log: to stderr, with the time and the level" {
    run --separate-stderr log info "two  spaces" and more
    [ -z "$output" ]
    [[ $stderr =~ ^[0-9]{2}:[0-9]{2}:[0-9]{2}\ INFO\ \ two\ \ spaces\ and\ more$ ]]
}

@test "log: LOG_LEVEL" {
    run log debug hidden
    [ "$status" -eq 0 ] && [ -z "$output" ]
    LOG_LEVEL=debug run log debug visible
    [[ $output == *"DEBUG visible" ]]
    LOG_LEVEL=error run log info hidden
    [ -z "$output" ]
}

@test "die ends the script" {
    run bash -c 'source "$1"; die "no more"; echo "still here"' _ "$DIR/lib.bash"
    [ "$status" -eq 1 ]
    [[ $output == *"ERROR no more" ]]
}

@test "require" {
    run require ls bash
    [ "$status" -eq 0 ]
    run require ls nosuch1 nosuch2
    [ "$status" -eq 1 ]
    [[ $output == *"not installed: nosuch1 nosuch2" ]]
}

@test "trim" {
    [ "$(trim "  a  b  ")" = "a  b" ]
    [ "$(trim $'\t*\n')" = "*" ]
    [ "$(trim "a")" = "a" ]
    [ "$(trim "   ")" = "" ]
    [ "$(trim "-n")" = "-n" ]
}

@test "join" {
    [ "$(join , a "b c" d)" = "a,b c,d" ]
    [ "$(join ", " a b)" = "a, b" ]
    [ "$(join , a)" = "a" ]
    [ "$(join ,)" = "" ]
    [ "$(join / "%s" '*')" = "%s/*" ]
}

@test "contains" {
    contains b a b c
    run contains "b c" a b c
    [ "$status" -eq 1 ]
    run contains "*" a b c
    [ "$status" -eq 1 ]
    run contains a
    [ "$status" -eq 1 ]
}

@test "split_path stores its results in variables" {
    local d n
    split_path /a/b.txt d n
    [ "$d $n" = "/a b.txt" ]
    split_path b.txt d n
    [ "$d $n" = ". b.txt" ]
    split_path /b.txt d n
    [ "$d $n" = "/ b.txt" ]
}

@test "the functions do not leave variables behind" {
    local before after
    before=$(compgen -v | sort)
    trim " a " > /dev/null
    join , a b > /dev/null
    contains a b a
    log debug x
    after=$(compgen -v | sort)
    [ "$(comm -13 <(echo "$before") <(echo "$after") | grep -vE '^(before|BASH_|PIPESTATUS|_$)')" = "" ]
}

@test "greet" {
    run "$DIR/greet.sh" Ana " José  María "
    [ "$output" = "Hello, Ana
Hello, José  María" ]
    run "$DIR/greet.sh" -s Ana
    [ "$output" = "HELLO, ANA!" ]
    run "$DIR/greet.sh" --help
    [ "$status" -eq 0 ] && [[ $output == usage* ]]
}

@test "greet: errors" {
    run "$DIR/greet.sh"
    [ "$status" -eq 1 ]
    run --separate-stderr "$DIR/greet.sh" Ana "  " Luis
    [ "$status" -eq 1 ]
    [ "$output" = "Hello, Ana" ]
}

@test "greet works from another folder, and can be loaded without running" {
    cd / || return
    run "$DIR/greet.sh" Ana
    [ "$output" = "Hello, Ana" ]
    run bash -c 'source "$1/greet.sh"; greeting Luis' _ "$DIR"
    [ "$output" = "Hello, Luis" ]
}
