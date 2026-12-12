#!/usr/bin/env bats
# Tests words.sh and deal.sh, from the folder in $DIR, or from this one.
# shellcheck disable=SC2016      # some $ are meant to stay as they are

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
}

@test "words: counts, sorted by count and then by word" {
    echo "the cat, the dog. THE END; a cat" > f
    run "$DIR/words.sh" f
    [ "$status" -eq 0 ]
    [ "$output" = "    3 the
    2 cat
    1 a
    1 dog
    1 end" ]
}

@test "words: -n and -x, also repeated" {
    echo "the cat the dog the end a cat" > f
    run "$DIR/words.sh" -n 2 -x The -x a f
    [ "$output" = "    2 cat
    1 dog" ]
}

@test "words: several files, names with spaces, and stdin" {
    echo "a b" > "one file"
    echo "b c" > two
    run "$DIR/words.sh" -n 1 "one file" two
    [ "$output" = "    2 b" ]
    run "$DIR/words.sh" < two
    [ "${#lines[@]}" -eq 2 ]
}

@test "words: no globs, and no strange subscripts" {
    touch a b c
    printf '%s\n' "* * don't x[0] \$(touch hacked)" > "f f"
    run "$DIR/words.sh" "f f"
    [ "$output" = "    1 0
    1 don't
    1 hacked
    1 touch
    1 x" ]
    [ ! -e hacked ]
}

@test "words: accents, if the locale is UTF-8" {
    [[ ${LC_ALL:-${LC_CTYPE:-$LANG}} == *[Uu][Tt][Ff]* ]] || skip "not a UTF-8 locale"
    echo "Ñandú ñandú" > f
    run "$DIR/words.sh" f
    [ "$output" = "    2 ñandú" ]
}

@test "words: wrong limits" {
    run "$DIR/words.sh" -n many
    [ "$status" -eq 2 ]
    run "$DIR/words.sh" -n
    [ "$status" -eq 2 ]
}

@test "deal: everybody gets different cards" {
    run "$DIR/deal.sh" 4 10
    [ "$status" -eq 0 ]
    [ "${#lines[@]}" -eq 4 ]
    [[ ${lines[0]} == "Player 1: "* ]]
    cards=$(printf '%s\n' "${lines[@]#*: }" | sed 's/, /\n/g')
    [ "$(sort -u <<< "$cards" | wc -l)" -eq 40 ]
    [ "$(grep -cxE '([1-7]|1[0-2]) of (Coins|Cups|Swords|Clubs)' <<< "$cards")" -eq 40 ]
}

@test "deal: the same seed gives the same cards" {
    first=$(SEED=7 "$DIR/deal.sh" 2 3)
    [ "$(SEED=7 "$DIR/deal.sh" 2 3)" = "$first" ]
    [ "$(SEED=8 "$DIR/deal.sh" 2 3)" != "$first" ]
}

@test "deal: one card, and wrong uses" {
    run "$DIR/deal.sh" 1 1
    [[ $output != *,* ]]
    run "$DIR/deal.sh" 5 9
    [ "$status" -eq 2 ]
    run "$DIR/deal.sh"
    [ "$status" -eq 2 ]
}
