#!/usr/bin/env bash
# Tries your hooks in a temporary repository: starter/check.sh [HOOKS_DIR]   (default: ./hooks)
set -u
hooks=$(cd "${1:-hooks}" && pwd) || exit 1
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
fails=0

expect() { # expect accepted|refused DESCRIPTION COMMAND...
    local wanted=$1 what=$2 actual=accepted
    shift 2
    "$@" > "$tmp/output" 2>&1 < /dev/null || actual=refused
    if [ "$wanted" = "$actual" ]; then
        echo "ok    $wanted: $what"
    else
        echo "FAIL  $what: expected $wanted, but it was $actual"
        sed 's/^/      /' "$tmp/output"
        fails=$((fails + 1))
    fi
}

git init --quiet --bare --initial-branch=main "$tmp/server.git"
git init --quiet --initial-branch=main "$tmp/work"
cd "$tmp/work" || exit 1
git config user.name Ana
git config user.email ana@example.com
git config core.hooksPath "$hooks"
git remote add origin "$tmp/server.git"

commit() { git commit -m "$1"; }
clean() { git reset --quiet --hard && git clean --quiet -fd; }

echo "# pre-commit"
echo "hello" > README.md; git add .
expect accepted "the first commit" commit "docs: add a README"
echo "spaces   " > a.txt; git add .
expect refused "spaces at the end of a line" commit "feat: add a"
clean
printf '%s\n' "<<<<<<< HEAD" a "=======" b ">>>>>>> x" > a.txt; git add .
expect refused "conflict markers" commit "feat: add a"
clean
head -c 2000000 /dev/zero > big.bin; git add .
expect refused "a file of 2 MB" commit "feat: add a big file"
clean
printf -- '-----BEGIN %s KEY-----\nabc\n' "PRIVATE" > "my key.pem"; git add .
expect refused "a private key, in a file with a space in its name" commit "feat: add the key"
clean
echo 'if true; then' > run.sh; git add .
expect refused "a script with a syntax error" commit "feat: add a script"
echo 'echo hi' > run.sh                     # correct now, but not added
expect refused "...also if the file was corrected, but not added" commit "feat: add a script"
git add .; echo 'if true; then' > run.sh    # the opposite
expect accepted "a correct script, with a later error that is not added" commit "feat: add a script"
clean
git rm --quiet run.sh
expect accepted "deleting a file" commit "chore: delete the script"

echo "# commit-msg"
try() { expect "$1" "${2%%$'\n'*}" git commit --allow-empty -m "$2"; }
try accepted "feat: add the search"
try accepted "fix(parser): accept empty files"
try accepted "refactor(api)!: rename the fields"
try accepted $'docs: explain the search\n\nIt was not obvious.'
try refused "Add the search"
try refused "feature: add the search"
try refused "feat:add the search"
try refused "feat: $(printf 'x%.0s' {1..80})"
try refused $'fix: accept empty files\nand also long ones'
try accepted "Merge branch 'search'"
try accepted 'Revert "feat: add the search"'

echo "# pre-push"
expect accepted "normal commits" git push origin main
git commit --quiet --allow-empty --no-verify -m "wip"
expect refused "a WIP commit" git push origin main
expect refused "a WIP commit, in a new branch" git push origin main:refs/heads/new
git reset --quiet --hard HEAD~1
expect accepted "a new branch without new commits" git push origin main:refs/heads/new
git commit --quiet --allow-empty -m "fixup! docs: add a README"
expect refused "a fixup" git push origin main
expect accepted "deleting a branch" git push origin --delete new

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
