#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./cafe)
set -u
cd "${1:-cafe}" || exit 1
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

parents() { git show --no-patch --format=%p "$1" 2> /dev/null | wc -w | tr -d ' '; }

check "the first-parent history of main" "Open the cafe
Raise the price of the coffee
Fix a typo
Merge branch 'currency'
Add juice to the menu
Add the summer hours
Merge branch 'contact'" "$(git log --first-parent --reverse --format=%s main)"
check "there are exactly two merge commits" 2 "$(git rev-list --merges --count main)"
check "contact was merged with a merge commit" 2 "$(parents main)"
check "...although a fast-forward was possible" "$(git rev-parse main^1)" "$(git merge-base main^1 main^2)"
check "the menu has all the changes" "Coffee 2.20 EUR
Tea 1.50 EUR
Cake 3.00 EUR
Juice 2.80 EUR" "$(git show main:menu.txt)"
check "no conflict markers are left" "" "$(git grep -nE '^(<<<<<<<|=======|>>>>>>>)' main)"
check "everything is merged" "" "$(git branch --no-merged main)"
check "you are on main" main "$(git branch --show-current)"
check "nothing is pending" "" "$(git status --porcelain)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
