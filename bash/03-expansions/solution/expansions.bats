#!/usr/bin/env bats
# Tests the three scripts, from the folder in $DIR, or from this one.

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    bash=$(command -v bash)
}

@test "rename: folders, numbers and extensions" {
    run "$DIR/rename.sh" IMG_1.JPG "a b/c.d/x.y.Png" /y.jpeg
    [ "$status" -eq 0 ]
    [ "${lines[0]}" = "IMG_1.JPG -> photo-001.jpg" ]
    [ "${lines[1]}" = "a b/c.d/x.y.Png -> a b/c.d/photo-002.png" ]
    [ "${lines[2]}" = "/y.jpeg -> /photo-003.jpg" ]
}

@test "rename: PREFIX" {
    PREFIX="my trip" run "$DIR/rename.sh" a.jpg
    [ "$output" = "a.jpg -> my trip-001.jpg" ]
    PREFIX="" run "$DIR/rename.sh" a.jpg
    [ "$output" = "a.jpg -> photo-001.jpg" ]
}

@test "rename: names without an extension do not use a number" {
    run --separate-stderr "$DIR/rename.sh" a.jpg dir.d/README .hidden b.gif
    [ "${#lines[@]}" -eq 2 ]
    [ "${lines[1]}" = "b.gif -> photo-002.gif" ]
    [ "${#stderr_lines[@]}" -eq 2 ]
}

@test "the scripts do not need any program" {
    PATH=/nonexistent run "$bash" "$DIR/rename.sh" a.jpg
    [ "$output" = "a.jpg -> photo-001.jpg" ]
    PATH=/nonexistent run "$bash" "$DIR/duration.sh" 61
    [ "$output" = "1m 01s" ]
    PATH=/nonexistent run "$bash" "$DIR/size.sh" 1024
    [ "$output" = "1.0 KiB" ]
}

@test "duration" {
    [ "$("$DIR/duration.sh" 0)" = "0s" ]
    [ "$("$DIR/duration.sh" 59)" = "59s" ]
    [ "$("$DIR/duration.sh" 60)" = "1m 00s" ]
    [ "$("$DIR/duration.sh" 3723)" = "1h 02m 03s" ]
    [ "$("$DIR/duration.sh" 360000)" = "100h 00m 00s" ]
}

@test "duration: zeros at the start do not mean octal" {
    [ "$("$DIR/duration.sh" 0090)" = "1m 30s" ]
}

@test "size" {
    [ "$("$DIR/size.sh" 0)" = "0 B" ]
    [ "$("$DIR/size.sh" 1023)" = "1023 B" ]
    [ "$("$DIR/size.sh" 1536)" = "1.5 KiB" ]
    [ "$("$DIR/size.sh" 1048575)" = "1023.9 KiB" ]
    [ "$("$DIR/size.sh" 5368709120)" = "5.0 GiB" ]
}

@test "without an argument, they explain how to use them" {
    for script in duration.sh size.sh; do
        run "$DIR/$script"
        [ "$status" -ne 0 ]
        [[ $output == *"usage: $script"* ]]
    done
}
