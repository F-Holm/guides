#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./site)
set -u
cd "${1:-site}" || exit 1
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

subjects() { git log --reverse --format=%s "$1" 2> /dev/null | paste -sd ';' -; }
base="Add the home page;Add the contact page;Add a style sheet"

check "the branches" "blog dark-theme experiment fix-title main" \
    "$(git for-each-ref --format='%(refname:short)' refs/heads | xargs)"
check "main did not change" "$base" "$(subjects main)"
check "dark-theme has the rescued commit" "$base;Try a dark theme" "$(subjects dark-theme)"
check "blog has both posts" "$base;Add the first post;Add the second post" "$(subjects blog)"
check "second.html is in the second post's commit" second.html \
    "$(git show --format= --name-only blog 2> /dev/null)"
check "fix-title starts at the first commit" "Add the home page" "$(subjects fix-title)"
check "experiment is at main" "$(git rev-parse main)" "$(git rev-parse experiment)"
check "you are on main" main "$(git branch --show-current)"
check "nothing is pending" "" "$(git status --porcelain)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
