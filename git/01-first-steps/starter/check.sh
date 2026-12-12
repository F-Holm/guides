#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./recipes)
set -u
cd "${1:-recipes}" || exit 1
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

check "the branch is main" main "$(git branch --show-current)"
check "the identity is set in this repository" yes \
    "$(git config --local user.name > /dev/null && git config --local user.email > /dev/null && echo yes)"
check "the history" "Add a README
Add the soup and bread recipes
Fix the amount of salt in the soup
Add pepper to the soup
Ignore the private notes
Rename bread.txt to focaccia.txt
Remove the README" "$(git log --reverse --format=%s)"
commit() { git log --format=%H --grep="$1" -1; } # the commit with this subject
changes() { git show --format= --numstat "$(commit "$1")"; }
check "the salt and the pepper are in separate commits" "1	1	soup.txt / 1	0	soup.txt" \
    "$(changes 'Fix the amount') / $(changes 'Add pepper')"
check "both recipes are in one commit" 2 "$(changes 'Add the soup' | wc -l | tr -d ' ')"
check "the rename is seen as a rename" R100 \
    "$(git show --format= --name-status "$(commit 'Rename bread')" | cut -f1)"
check "the final files" ".gitignore focaccia.txt soup.txt" "$(git ls-files | xargs)"
check "notes.txt exists and is ignored" notes.txt "$([ -f notes.txt ] && git check-ignore notes.txt)"
check "nothing is pending" "" "$(git status --porcelain)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
