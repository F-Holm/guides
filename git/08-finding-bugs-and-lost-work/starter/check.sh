#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./vat)
set -u
cd "${1:-vat}" || exit 1
fails=0
check() { # check DESCRIPTION EXPECTED ACTUAL
    if [ "$2" = "$3" ]; then
        echo "ok    $1"
    else
        printf 'FAIL  %s\n      expected: %s\n      actual:   %s\n' "$1" "$2" "$3"
        fails=$((fails + 1))
    fi
}
git rev-parse --git-dir > /dev/null || exit 1

log() { git log --reverse --format=%s "$1" 2> /dev/null; }

check "the tag culprit is on the first bad commit" "Luis: Make the formula easier to read" \
    "$(git log -1 --format='%an: %s' culprit 2> /dev/null)"
check "no bisect is running" "" "$([ -e "$(git rev-parse --git-path BISECT_START)" ] && echo running)"
check "the new commits of main" 'Revert "Make the formula easier to read"
List the products without VAT
Add the rates' "$(git log --reverse --format=%s main | tail -n +61)"
check "net.sh works" "1000 165 0" "$(./net.sh 1210) $(./net.sh 200) $(./net.sh 0)"
check "the branch discounts is back" "Add a discount for quantity
Add a discount for Mondays" "$(log main..discounts)"
check "exempt.txt is back" books "$(git show main:exempt.txt 2> /dev/null)"
check "rates.txt is back" "general 21
reduced 10
super-reduced 4" "$(git show main:rates.txt 2> /dev/null)"
check "nothing is pending" "" "$(git status --porcelain)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
