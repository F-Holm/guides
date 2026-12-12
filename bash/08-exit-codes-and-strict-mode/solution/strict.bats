#!/usr/bin/env bats
# Tests publish.sh, and the answers to the quiz (quiz-answers.txt), from the
# folder in $DIR, or from this one.
# shellcheck disable=SC2016      # some $ are meant to stay as they are

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
    mkdir src site
    echo "hello" > src/index.txt
    echo "TODO: write it" > "src/about us.txt"
    echo "old" > site/index.html
    printf '#!/bin/sh\ngrep -v BOOM "$1"\n' > convert # fails if nothing is left
    chmod +x convert
}

untouched() { [ "$(ls site)" = index.html ] && [ "$(cat site/index.html)" = old ]; }

@test "the quiz" {
    quiz=$BATS_TEST_DIRNAME/../starter/quiz.txt
    grep -E '^[0-9]' "$quiz" | while read -r number code; do
        if (bash -euo pipefail -c "$code" 2> /dev/null || true) | grep -qx end; then
            echo "$number yes"
        else
            echo "$number no"
        fi
    done > right
    diff right "$DIR/quiz-answers.txt"
}

@test "publishing" {
    run "$DIR/publish.sh" src site
    [ "$status" -eq 0 ]
    [ "$output" = "Published 2 pages, with 1 TODO" ]
    [ "$(cat site/index.html)" = "<p>hello" ]
    [ "$(ls site)" = "about us.html
index.html" ]
    [ "$(ls)" = "convert
site
src" ]
}

@test "publishing for the first time, with no TODO" {
    rm "src/about us.txt"
    run "$DIR/publish.sh" src new-site
    [ "$status" -eq 0 ]
    [ "$output" = "Published 1 pages, with 0 TODO" ]
}

@test "absolute paths, from another folder" {
    here=$PWD
    cd / || return
    run "$DIR/publish.sh" "$here/src" "$here/site/"
    [ "$status" -eq 0 ]
    [ "$(cat "$here/site/index.html")" = "<p>hello" ]
}

@test "a page that cannot be converted" {
    echo BOOM > src/last.txt
    CONVERT=./convert run "$DIR/publish.sh" src site
    [ "$status" -ne 0 ]
    [[ $output != *Published* ]]
    untouched
}

@test "a converter that cannot be executed" {
    chmod -x convert
    CONVERT=./convert run --separate-stderr "$DIR/publish.sh" src site
    [ "$status" -ne 0 ]
    [ -n "$stderr" ]
    untouched
}

@test "a converter with options" {
    CONVERT="cat -n" run "$DIR/publish.sh" src site
    [ "$status" -eq 0 ]
    [[ $(cat site/index.html) == "<p>"*1*hello ]]
}

@test "there are no pages" {
    rm src/*
    run "$DIR/publish.sh" src site
    [ "$status" -eq 1 ]
    untouched
}

@test "wrong arguments never delete anything" {
    for arguments in "" "src" "nosuch site" "src site extra"; do
        # shellcheck disable=SC2086      # split on purpose
        run "$DIR/publish.sh" $arguments
        [ "$status" -eq 2 ]
        untouched
    done
    run "$DIR/publish.sh" src ""
    [ "$status" -eq 2 ]
}
