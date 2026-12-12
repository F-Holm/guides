#!/usr/bin/env bash
# mutate.sh TESTS.bats: checks your tests. They have to pass with disk-alert.sh, and to
# fail with each one of the bugs of mutants.txt. Your tests must run "$SCRIPT".
set -uo pipefail

tests=$(realpath -- "${1:?usage: mutate.sh TESTS.bats}") || exit 2
here=$(dirname -- "$(realpath -- "${BASH_SOURCE[0]}")")
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# Not in our stdin, which is the list of mutants. At most 60 seconds, in case one is
# an endless loop.
run_tests() { SCRIPT=$1 timeout 60 bats "$tests" < /dev/null > "$tmp/output" 2>&1; }

if ! run_tests "$here/disk-alert.sh"; then
    echo "The tests fail with the correct script:"
    cat "$tmp/output"
    exit 1
fi

total=0 survived=0
while IFS=$'\t' read -r description command; do
    [[ $description != "#"* ]] || continue
    ((total += 1))
    sed -E "$command" "$here/disk-alert.sh" > "$tmp/disk-alert.sh"
    chmod +x "$tmp/disk-alert.sh"
    if cmp -s "$here/disk-alert.sh" "$tmp/disk-alert.sh"; then
        echo "mutate.sh: this mutant changes nothing: $description" >&2
        exit 2
    fi
    if run_tests "$tmp/disk-alert.sh"; then
        echo "not found  $description"
        ((survived += 1))
    else
        echo "found      $description"
    fi
done < "$here/mutants.txt"

echo "$((total - survived)) of $total bugs found"
((survived == 0))
