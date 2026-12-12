#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./greeter)
set -u
cd "${1:-greeter}" || exit 1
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

check "main has the fix" "Greet people
Change the colors
Add the help
Fix the greeting" "$(log main)"
check "main's fix changes only the greeting" greeting.txt "$(git show --format= --name-only main)"
check "you are on search" search "$(git branch --show-current)"
check "search has no new commits" "Start the search" "$(git log -1 --format=%s search)"
check "the work in progress is as it was" " M help.txt;M  search.txt;?? ideas.txt" \
    "$(git status --porcelain | paste -sd ';' -)"
check "release-1 is v1 and the fix" "Greet people
Fix the greeting" "$(log release-1)"
check "release-1 has the right greeting" "Hello, %s!" "$(git show release-1:greeting.txt 2> /dev/null)"
check "only one working tree is left" 1 "$(git worktree list | wc -l | tr -d ' ')"
check "old-idea starts at v1" "Greet people
Add more colors" "$(log old-idea)"
check "old-idea has both colors" "red green" "$(git show old-idea:colors.txt 2> /dev/null | xargs)"
check "the stash is empty" "" "$(git stash list)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
