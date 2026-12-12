#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./atlas)
set -u
cd "${1:-atlas}" || exit 1
fails=0
check() { # check DESCRIPTION EXPECTED ACTUAL
    if [ "$2" = "$3" ]; then
        echo "ok    $1"
    else
        printf 'FAIL  %s\n      expected: %s\n      actual:   %s\n' "$1" "$2" "$3"
        fails=$((fails + 1))
    fi
}

cd work || exit 1
git rev-parse --git-dir > /dev/null || exit 1
log() { git log --reverse --format=%s "$1" 2> /dev/null; }
secrets() { # secrets REPOSITORY: how many objects contain the token, reachable or not
    git -C "$1" cat-file --batch-all-objects --batch 2> /dev/null | grep -a -c 'do-not-share'
}

echo "# the repair"
check "git fsck finds nothing wrong" "" "$(git fsck --full 2>&1 | grep -vE '^(dangling|notice|Checking)')"
check "you are on main" main "$(git branch --show-current)"
check "the branches" "main maps" "$(git for-each-ref --format='%(refname:short)' refs/heads | xargs)"
check "nothing is pending" "" "$(git status --porcelain)"

echo "# the history"
check "main" "feat: start the atlas
feat: add the cities
feat: add Chile
docs: explain the format
feat: add the rivers
fix: correct the population of Chile" "$(log main)"
check "maps" "feat: add the maps
feat: add the map of Chile" "$(log main..maps)"
check "maps starts at the same commit as before" "docs: explain the format" \
    "$(git log -1 --format=%s "$(git merge-base main maps)")"
check "everybody has the right address" "ana@example.com" \
    "$(git log --format='%ae%n%ce' main maps | sort -u | xargs)"
check "the files" "README.md cities.csv countries.csv rivers.csv" "$(git ls-tree --name-only main | xargs)"
check "the rivers" "Parana Uruguay" "$(git show main:rivers.csv | xargs)"
check "the first version of the countries" "Argentina,46" "$(git show "$(git rev-list --max-parents=0 main):countries.csv")"

echo "# the secret"
check "no object contains the token" 0 "$(secrets .)"
check "nor on the server" 0 "$(secrets ../server.git)"

echo "# the release"
check "main is on the server" "$(git rev-parse main)" "$(git -C ../server.git rev-parse --verify --quiet main)"
check "maps is on the server" "$(git rev-parse maps)" "$(git -C ../server.git rev-parse --verify --quiet maps)"
check "v1.0.0 is an annotated tag there" tag "$(git -C ../server.git cat-file -t v1.0.0 2> /dev/null)"
check "...at main" "$(git rev-parse main)" "$(git -C ../server.git rev-parse --verify --quiet 'v1.0.0^{commit}')"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
