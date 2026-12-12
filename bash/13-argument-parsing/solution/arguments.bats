#!/usr/bin/env bats
# Tests the two scripts, from the folder in $DIR, or from this one.

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
    export NOTES_FILE=$PWD/notes
    mkdir d
    echo 1 | tee d/a d/b.log "my file" ./-dash > /dev/null
}

contents() { tar tzf "$1" | LC_ALL=C sort | paste -sd '|' -; }
pack() { run --separate-stderr "$DIR/pack.sh" "$@"; }

@test "pack: the defaults" {
    pack d "my file"
    [ "$status" -eq 0 ]
    [ -z "$output$stderr" ]
    [ "$(contents archive.tar.gz)" = "d/|d/a|d/b.log|my file" ]
}

@test "pack: all the ways of writing an option" {
    for options in "-o x.tgz" "-ox.tgz" "--output x.tgz" "--output=x.tgz"; do
        rm -f x.tgz
        # shellcheck disable=SC2086      # split on purpose
        pack $options d
        [ "$status" -eq 0 ]
        [ -e x.tgz ]
    done
}

@test "pack: options after the files, repeated ones, and values with =" {
    pack d -x "*.log" "my file" --exclude=a -o "a=b.tgz"
    [ "$(contents "a=b.tgz")" = "d/|my file" ]
}

@test "pack: short options together" {
    pack -vvl9 -vox.tgz d
    [ "$status" -eq 0 ]
    [ "$(contents x.tgz)" = "d/|d/a|d/b.log" ]
    [ -n "$stderr" ]
}

@test "pack: --dry-run does nothing, and prints a command that can be pasted" {
    pack -n -o "my archive.tgz" d "my file"
    [ "$status" -eq 0 ]
    [ ! -e "my archive.tgz" ]
    eval "$output"
    [ "$(contents "my archive.tgz")" = "d/|d/a|d/b.log|my file" ]
}

@test "pack: -- ends the options" {
    pack -- -dash
    [ "$(contents archive.tar.gz)" = "-dash" ]
}

@test "pack: help goes to stdout" {
    for option in -h --help; do
        pack "$option" --whatever
        [ "$status" -eq 0 ]
        [[ $output == usage:* ]]
        [ -z "$stderr" ]
    done
}

@test "pack: wrong uses have the code 2, a message on stderr, and no archive" {
    wrong() {
        pack "$@"
        [ "$status" -eq 2 ] && [ -z "$output" ] && [[ $stderr == "pack.sh: "* ]] && [ ! -e archive.tar.gz ]
    }
    wrong
    wrong --color d
    wrong -z d
    wrong -vz d
    wrong d -o
    wrong d --output
    wrong --level=0 d
    wrong -l many d
    wrong --verbose=yes d
    wrong --output= d
}

@test "notes: add, list and rm" {
    "$DIR/notes.sh" add buy milk
    "$DIR/notes.sh" add -t work "call   Ana"
    "$DIR/notes.sh" add -twork -- -t is an option
    run "$DIR/notes.sh" list
    [ "$output" = "  1 buy milk
  2 call   Ana [work]
  3 -t is an option [work]" ]
    "$DIR/notes.sh" rm 2
    run "$DIR/notes.sh" list -t work
    [ "$output" = "  2 -t is an option [work]" ]
}

@test "notes: list -n and -r" {
    for n in one two three; do "$DIR/notes.sh" add "$n"; done
    run "$DIR/notes.sh" list -rn 2
    [ "$output" = "  3 three
  2 two" ]
}

@test "notes: no notes yet" {
    run "$DIR/notes.sh" list
    [ "$status" -eq 0 ] && [ -z "$output" ]
    run "$DIR/notes.sh" rm 1
    [ "$status" -eq 1 ]
}

@test "notes: wrong uses" {
    for arguments in "" "sing" "add" "add -t" "add -z x" "list -n x" "list more" "rm" "rm x"; do
        # shellcheck disable=SC2086      # split on purpose
        run --separate-stderr "$DIR/notes.sh" $arguments
        [ "$status" -eq 2 ]
        [[ -z $output && $stderr == "notes.sh: "* ]]
    done
    run "$DIR/notes.sh" --help
    [ "$status" -eq 0 ]
}
