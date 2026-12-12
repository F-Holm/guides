#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./shop)
set -u
cd "${1:-shop}" || exit 1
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

echo "# the branches"
check "the branches" "main release/1.2" "$(git for-each-ref --format='%(refname:short)' refs/heads | xargs)"
check "the history of main" "feat: add the cart
feat(payment): accept cards
docs: write the manual
feat(search): search by name
fix(search): ignore the case
feat(cart): add coupons
fix(price): round to the nearest cent
build: compute the version and the changelog" "$(git log --reverse --format=%s main)"
check "main has no merge commits" 0 "$(git rev-list --merges --count main)"
check "release/1.2 is 1.2.0 and the fix" "fix(price): round to the nearest cent" "$(git log --format=%s v1.2.0..release/1.2)"
check "...which says where it comes from" 1 "$(git log -1 --format=%b release/1.2 | grep -c '^(cherry picked from commit')"
check "v1.2.1 is release/1.2" "$(git rev-parse release/1.2)" "$(git rev-parse --verify --quiet 'v1.2.1^{commit}')"
check "v1.3.0 is main" "$(git rev-parse main)" "$(git rev-parse --verify --quiet 'v1.3.0^{commit}')"

echo "# next-version.sh"
next=$PWD/next-version.sh changelog=$PWD/changelog.sh
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cd "$tmp" && git init --quiet --initial-branch=main . || exit 1
git config user.name Ana
git config user.email ana@example.com
history() { # history TAG MESSAGE...: starts again, with these commits after the tag
    git update-ref -d HEAD
    git tag --list | xargs -r git tag -d > /dev/null
    git commit --quiet --allow-empty -m "feat: start"
    [ -z "$1" ] || git tag -a "$1" -m "$1"
    for message in "${@:2}"; do git commit --quiet --allow-empty -m "$message"; done
}
history v1.9.9 "fix: a" "docs: b"
check "only fixes" v1.9.10 "$("$next")"
history v1.9.9 "feat(x): a" "fix: b"
check "a feature" v1.10.0 "$("$next")"
history v1.9.9 "fix!: a" "feat: b"
check "a breaking change, with !" v2.0.0 "$("$next")"
history v1.9.9 $'feat: a\n\nText.\n\nBREAKING CHANGE: b' "fix: c"
check "a breaking change, in the footer" v2.0.0 "$("$next")"
history v1.9.9 "docs: about the feat: prefix, and fix: too" "chore: a"
check "nothing to release" "1 " "$("$next" > out 2> /dev/null; echo "$? $(cat out)")"
history "" "fix: a"
check "no version yet" v0.1.0 "$("$next")"

echo "# changelog.sh"
history v1.0.0 "feat(cart): add coupons" "docs: a" "fix: b" "feat: c" "refactor(api)!: d"
h() { git log --format=%h --grep="$1" -1; }
check "the changelog" "## Breaking changes

- **api:** d ($(h ': d'))

## Features

- **cart:** add coupons ($(h coupons))
- c ($(h ': c'))

## Fixes

- b ($(h ': b'))" "$("$changelog" v1.0.0..main)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
