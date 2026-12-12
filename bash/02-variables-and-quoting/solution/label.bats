#!/usr/bin/env bats
# Tests label.sh, from the folder in $DIR, or from this one.

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
    mkdir in
    echo one > in/a.txt
    echo two > "in/my file.txt"
    echo three > "in/*.txt"
}

@test "a simple case" {
    run "$DIR/label.sh" out summer in/a.txt
    [ "$status" -eq 0 ]
    [ "$(cat out/summer_a.txt)" = one ]
    [ "${lines[0]}" = "summer: 1 files" ]
}

@test "the last line of the output" {
    run "$DIR/label.sh" out summer in/a.txt
    [ "${lines[1]}" = "It's done. The price is \$5 for each." ]
}

@test "a name with a space" {
    "$DIR/label.sh" out summer "in/my file.txt"
    [ "$(cat "out/summer_my file.txt")" = two ]
}

@test "a name that looks like a pattern" {
    "$DIR/label.sh" out summer "in/*.txt"
    [ "$(cat "out/summer_*.txt")" = three ]
    [ "$(find out -name 'summer*' | wc -l)" -eq 1 ]
}

@test "a folder and a title with several spaces" {
    run "$DIR/label.sh" "my  out" "two   words" in/a.txt
    [ -f "my  out/two   words_a.txt" ]
    [ "$(head -1 "my  out/index.txt")" = "two   words" ]
    [ "${lines[0]}" = "two   words: 1 files" ]
}

@test "a title with a star" {
    run "$DIR/label.sh" out "*" in/a.txt
    [ -f "out/*_a.txt" ]
    [ "${lines[0]}" = "*: 1 files" ]
}

@test "the index has the title and the files, and not itself" {
    "$DIR/label.sh" out summer in/a.txt "in/my file.txt"
    [ "$(cat out/index.txt)" = "summer
summer_a.txt
summer_my file.txt" ]
}
