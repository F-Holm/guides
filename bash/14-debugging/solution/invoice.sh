#!/usr/bin/env bash
# invoice.sh FILE: prints an invoice. Each line is UNITS CENTS NAME.

money() { # money CENTS: 1250 -> 12.50
    printf '%d.%02d' $(($1 / 100)) $(($1 % 100))
}

dots() { # dots N: a line of N dots
    # Bug 3: without local, this i was the one of the main loop. After the first
    # line, it jumped to 14, and the loop ended.
    local i
    for ((i = 0; i < $1; i++)); do
        printf '.'
    done
}

total=0
units=()
cents=()
names=()
# Bug 1: `cat | while` filled the arrays of a subshell. These ones stayed empty.
# Bug 2: the last line has no newline, so read fails, after storing it.
while read -r u c name || [[ -n $u ]]; do
    units+=("$u")
    cents+=("$c")
    names+=("$name")
done < "$1"

for ((i = 0; i < ${#names[@]}; i++)); do
    # Bug 4: 08 is not a valid octal number.
    amount=$((10#${units[i]} * 10#${cents[i]}))
    total=$((total + amount))
    printf '%s %s ' "${units[i]}" "${names[i]}"
    dots $((20 - ${#names[i]}))
    printf ' %s\n' "$(money "$amount")"
done
echo "Total: $(money "$total")"
