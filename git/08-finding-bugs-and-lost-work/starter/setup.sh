#!/usr/bin/env bash
# Creates the repository of the exercise: starter/setup.sh [DIR]
set -euo pipefail
dir=${1:-vat}
[ ! -e "$dir" ] || { echo "$dir already exists: delete it first" >&2; exit 1; }

git init --quiet --initial-branch=main "$dir"
cd "$dir"
git config user.name "Ana"
git config user.email "ana@example.com"
git config core.logAllRefUpdates true

write() { # write FORMULA [EXTRA]
    printf '%s\n' '#!/bin/sh' '# net.sh CENTS: the price without the VAT (21 %)' "$1" "${@:2}" > net.sh
    chmod +x net.sh
}
commit() { git add . && git commit --quiet -m "$@"; }

# shellcheck disable=SC2016      # the $1 is for net.sh
good='echo $(( $1 * 100 / 121 ))' bad='echo $(( $1 / 121 * 100 ))'
formula=$good
for i in $(seq 1 60); do
    message="Update the diary, day $i"
    case $i in
        1)  write "$formula"; message="Compute net prices" ;;
        30) write "$formula" 'if then'; message="Start the new output format" ;;
        32) write "$formula"; message="Leave the new output format for later" ;;
        38) formula=$bad; write "$formula"; message="Make the formula easier to read" ;;
        *)  echo "Day $i: $((i * 7 % 50)) customers" >> diary.txt ;;
    esac
    if [ "$i" = 38 ]; then
        commit "$message" --author "Luis <luis@example.com>"
    else
        commit "$message"
    fi
    if [ "$i" = 1 ]; then git tag v1.0; fi
done

# Accident 1: a branch deleted before merging it.
git switch --quiet -c discounts
echo "10 % from 5 units" > discounts.txt
commit "Add a discount for quantity"
echo "5 % on Mondays" >> discounts.txt
commit "Add a discount for Mondays"
git switch --quiet main
git branch --quiet -D discounts

# Accident 2: a commit thrown away with a reset.
echo "books" > exempt.txt
commit "List the products without VAT"
git reset --quiet --hard HEAD~1

# Accident 3: a file that was added, but never committed, and then deleted.
printf '%s\n' "general 21" "reduced 10" "super-reduced 4" > rates.txt
git add rates.txt
git rm --quiet --force rates.txt

echo "Created $dir."
