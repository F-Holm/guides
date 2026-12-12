#!/usr/bin/env bats
# The rotation is only text, so it needs no files.
# shellcheck source-path=SCRIPTDIR/../lib

setup() {
    LIB=$BATS_TEST_DIRNAME/../lib
    source "$LIB/common.bash"
    source "$LIB/rotation.bash"
}

names() { # names FIRST LAST: one for each day, at 02:00
    local day=$1
    while [[ ! $day > $2 ]]; do
        echo "backup-${day}T020000Z"
        day=$(date -u -d "$day + 1 day" +%F)
    done
}
kept() { # kept D W M < NAMES: the days that stay
    local all
    all=$(cat)
    comm -23 <(sort <<< "$all") <(rotation_expired "$@" <<< "$all" | sort) | cut -c8-17 | paste -sd ' ' -
}

@test "rotation: nothing, and one" {
    [ -z "$(rotation_expired 7 4 12 < /dev/null)" ]
    [ -z "$(names 2030-01-01 2030-01-01 | rotation_expired 0 0 1)" ]
}

@test "rotation: days" {
    [ "$(names 2030-01-01 2030-01-10 | kept 3 0 0)" = "2030-01-08 2030-01-09 2030-01-10" ]
}

@test "rotation: the last one of each day" {
    result=$(printf 'backup-2030-01-0%s\n' 1T020000Z 1T230000Z 2T010000Z 2T090000Z | rotation_expired 2 0 0)
    [ "$result" = "backup-2030-01-02T010000Z
backup-2030-01-01T020000Z" ]
}

@test "rotation: weeks, from Monday to Sunday" {
    # 2030-01-06 is a Sunday
    [ "$(names 2030-01-01 2030-01-16 | kept 0 3 0)" = "2030-01-06 2030-01-13 2030-01-16" ]
}

@test "rotation: months" {
    [ "$(names 2029-11-15 2030-02-10 | kept 0 0 3)" = "2029-12-31 2030-01-31 2030-02-10" ]
}

@test "rotation: all together, and one can serve for two" {
    # 2030-02-10 is a Sunday: it is the last one of its day, its week and its month
    [ "$(names 2029-11-15 2030-02-10 | kept 2 2 2)" = "2030-01-31 2030-02-03 2030-02-09 2030-02-10" ]
}

@test "rotation: gaps do not count" {
    result=$({ names 2029-01-01 2029-01-02 && names 2030-01-01 2030-01-01; } | kept 3 0 0)
    [ "$result" = "2029-01-01 2029-01-02 2030-01-01" ]
}

@test "rotation: the newest always stays" {
    [ "$(names 2030-01-01 2030-01-03 | kept 0 0 0)" = "2030-01-03" ]
}
