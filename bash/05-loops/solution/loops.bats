#!/usr/bin/env bats
# Tests the two scripts, from the folder in $DIR, or from this one.
# shellcheck disable=SC2016      # some $ are meant to stay as they are

bats_require_minimum_version 1.5.0

setup() {
    DIR=${DIR:-$BATS_TEST_DIRNAME}
    cd "$BATS_TEST_TMPDIR" || return
}

@test "expenses: the example" {
    run --separate-stderr "$DIR/expenses.sh" "$BATS_TEST_DIRNAME/../starter/expenses.txt"
    [ "$output" = "Expenses: 6
Total: 375.54
Largest: 340.00 (rent, first half, 2026-01-04)" ]
    [[ ${stderr_lines[0]} == *"expenses.txt:8: bad amount: a" ]]
    [ "$status" -eq 1 ]
}

@test "expenses: two files, and stdin" {
    echo "2026-01-01 1.10 a" > one
    echo "2026-01-02 2.08 b" > "file two"
    run "$DIR/expenses.sh" one "file two"
    [ "$output" = "Expenses: 2
Total: 3.18
Largest: 2.08 (b, 2026-01-02)" ]
    run "$DIR/expenses.sh" < one
    [ "${lines[1]}" = "Total: 1.10" ]
}

@test "expenses: the description is printed as it is" {
    printf '%s\n' '2026-01-01 5 C:\temp * $HOME' > f
    run "$DIR/expenses.sh" f
    [ "${lines[2]}" = 'Largest: 5.00 (C:\temp * $HOME, 2026-01-01)' ]
}

@test "expenses: negative totals, and nothing at all" {
    echo "2026-01-01 -0.05 refund" > f
    run "$DIR/expenses.sh" f
    [ "${lines[1]}" = "Total: -0.05" ]
    run "$DIR/expenses.sh" /dev/null
    [ "$status" -eq 0 ]
    [ "$output" = "Expenses: 0
Total: 0.00" ]
}

@test "expenses: a file that is missing does not stop the others" {
    echo "2026-01-01 1 a" > f
    run --separate-stderr "$DIR/expenses.sh" nosuch f
    [ "$status" -eq 1 ]
    [ "${lines[1]}" = "Total: 1.00" ]
}

# A command that fails until it has been called $1 times.
flaky() {
    cat > flaky << EOF2
#!/bin/sh
echo x >> calls
[ "\$(wc -l < calls)" -ge $1 ] || exit 7
echo "done: \$1"
EOF2
    chmod +x flaky
}

@test "retry: it stops after the first success" {
    flaky 3
    DELAY=0 run --separate-stderr "$DIR/retry.sh" 5 ./flaky "a  b"
    [ "$status" -eq 0 ]
    [ "$output" = "done: a  b" ]
    [ "$(wc -l < calls)" -eq 3 ]
    [ "${#stderr_lines[@]}" -eq 2 ]
}

@test "retry: it gives up, with the exit code of the command" {
    flaky 9
    DELAY=0 run "$DIR/retry.sh" 2 ./flaky
    [ "$status" -eq 7 ]
    [ "$(wc -l < calls)" -eq 2 ]
}

@test "retry: the waits are 1, 2 and 4" {
    mkdir bin
    printf '#!/bin/sh\necho "$1" >> waits\n' > bin/sleep
    chmod +x bin/sleep
    PATH=$PWD/bin:$PATH run "$DIR/retry.sh" 4 false
    [ "$(paste -sd ' ' waits)" = "1 2 4" ]
}

@test "retry: wrong uses" {
    run "$DIR/retry.sh" 3
    [ "$status" -eq 2 ]
    run "$DIR/retry.sh" many true
    [ "$status" -eq 2 ]
}
