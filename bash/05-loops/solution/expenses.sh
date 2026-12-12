#!/usr/bin/env bash
# expenses.sh FILE...: adds up the amounts. With no files, it reads stdin.
# Each line is DATE AMOUNT DESCRIPTION. Blank lines and comments are ignored.

total=0 count=0 bad=0
max=0 max_text=""

add_file() { # add_file NAME: reads stdin. A function only to avoid writing it twice
    local number=0 date amount text cents
    # read splits at the spaces, and the last variable takes the rest of the line.
    # -r keeps the backslashes. At the end of a file without a final newline, read
    # fails, but date has something.
    while read -r date amount text || [[ -n $date ]]; do
        ((number += 1))
        [[ -z $date || $date == '#'* ]] && continue

        if [[ ! $amount =~ ^(-?)([0-9]+)(\.([0-9][0-9]))?$ ]]; then
            echo "expenses.sh: $1:$number: bad amount: $amount" >&2
            ((bad += 1))
            continue
        fi
        # In cents, because there are no decimals. 10# because of 0.08.
        cents=$((10#${BASH_REMATCH[2]} * 100 + 10#${BASH_REMATCH[4]:-0}))
        [[ -n ${BASH_REMATCH[1]} ]] && cents=$((-cents))

        ((total += cents))
        ((count += 1))
        if ((cents > max)); then
            max=$cents
            max_text="$text, $date"
        fi
    done
}

money() { # money CENTS
    local sign="" cents=$1
    ((cents < 0)) && sign="-" cents=$((-cents))
    printf '%s%d.%02d' "$sign" $((cents / 100)) $((cents % 100))
}

if (($# == 0)); then
    add_file stdin
fi
for file in "$@"; do
    if [[ ! -r $file ]]; then
        echo "expenses.sh: $file: cannot read it" >&2
        ((bad += 1))
        continue
    fi
    # Not `cat | add_file`: the totals would be lost in a subshell.
    # shellcheck disable=SC2094      # "$file" is only a name for the messages
    add_file "$file" < "$file"
done

echo "Expenses: $count"
echo "Total: $(money "$total")"
[[ -n $max_text ]] && echo "Largest: $(money "$max") ($max_text)"
((bad == 0))
