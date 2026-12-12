#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./plumbing)
set -u
cd "${1:-plumbing}" || exit 1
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
id() { git rev-parse --verify --quiet "$1" | cut -c1-7; }

check "hello.txt" ce01362 "$(id main:hello.txt)"
check "the tree of the first commit" aaa96ce "$(id 'main~1^{tree}')"
check "the tree of the second commit" a6fd335 "$(id 'main^{tree}')"
check "bin/hi.sh can be executed" 100755 "$(git ls-tree -r main | awk '/hi.sh/ {print $1}')"
check "the first commit" 70285ed "$(id main~1)"
check "the second commit" dec6cd6 "$(id main)"
check "the tag is an object" tag "$(git cat-file -t v1 2> /dev/null)"
check "the tag points to the first commit" 70285ed "$(id 'v1^{commit}')"
check "HEAD is on main" refs/heads/main "$(git symbolic-ref HEAD)"
check "the working tree matches" "" "$(git status --porcelain)"
check "the repository is sound" "" "$(git fsck --strict 2>&1 | grep -v '^notice' | grep -v '^Checking')"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
