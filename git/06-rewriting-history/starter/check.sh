#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./wordcount)
set -u
cd "${1:-wordcount}" || exit 1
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
files() { git show --format= --name-only "$(git log --format=%H --grep="^$1\$" -1 parser)" | xargs; }

check "the commits of parser" "Add the parser
Add the printer
Add the tests
Document the usage
Handle empty files" "$(log published..parser)"
check "parser starts at published" "$(git rev-parse published)" "$(git merge-base published parser)"
for pair in "Add the parser:parser.txt" "Add the printer:printer.txt" "Add the tests:tests.txt" \
    "Document the usage:usage.txt" "Handle empty files:empty.txt"; do
    check "'${pair%:*}' changes only ${pair#*:}" "${pair#*:}" "$(files "${pair%:*}")"
done
check "the parser is right from its first commit" "read a line" \
    "$(git show "$(git log --format=%H --grep='^Add the parser$' -1 parser):parser.txt" 2> /dev/null | head -1)"
check "the printer has both lines" 2 "$(git show parser:printer.txt | wc -l | tr -d ' ')"
check "main adds one commit to published" 'Revert "Add a license"' "$(log published..main)"
check "main has no LICENSE" "README.md" "$(git ls-tree --name-only main)"
check "the branch empty-files did not change" "Handle empty files
Print in colors" "$(log published..empty-files)"
check "nothing is pending" "" "$(git status --porcelain)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
