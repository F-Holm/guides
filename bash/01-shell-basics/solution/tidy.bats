#!/usr/bin/env bats
# Tests tidy.sh, from the folder in $DIR, or from this one.

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
    "$BATS_TEST_DIRNAME/../starter/make-mess.sh" downloads
    "$DIR/tidy.sh" downloads
    cd downloads || return
}

# The files in a folder, sorted, and separated by |.
files() { find "$1" -mindepth 1 -maxdepth 1 -printf '%f\n' | LC_ALL=C sort | paste -sd '|' -; }

@test "the four pictures are in photos" {
    [ "$(files photos)" = "IMG1.JPG|beach.jpg|logo.png|two dogs.jpg" ]
}

@test "the reports are in their folders" {
    [ "$(files archive)" = "report-2021.txt|report-2022.txt|report-2023.txt" ]
    [ "$(files documents)" = "report-2024.txt|report-2025.txt|report-final.txt" ]
}

@test "the strange files are gone, and what1.txt is not" {
    [ ! -e ./-v.txt ]
    [ ! -e "what?.txt" ]
    [ -e what1.txt ]
}

@test "no .log is left, at any depth" {
    [ -z "$(find . -name '*.log')" ]
    [ -e old/deep/er/keep.txt ]
}

@test "the cache is gone" {
    [ ! -e .cache ]
}

@test "the projects have their folders" {
    [ "$(find projects -type d | LC_ALL=C sort | paste -sd ' ' -)" = \
        "projects projects/alpha projects/alpha/docs projects/alpha/src projects/beta projects/beta/docs projects/beta/src" ]
}

@test "the permissions" {
    [ "$(stat -c %A run.sh)" = "-rwxr--r--" ]
    [ "$(stat -c %A private.txt)" = "-rw-------" ]
}

@test "listing.txt does not list itself" {
    [ "$(paste -sd ' ' listing.txt)" = \
        "archive/ documents/ old/ photos/ private.txt projects/ run.sh what1.txt" ]
}
