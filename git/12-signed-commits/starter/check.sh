#!/usr/bin/env bash
# Checks your repository: starter/check.sh [DIR]   (default: ./release)
set -u
cd "${1:-release}" || exit 1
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

echo "# your key"
check "the format of the signatures is ssh" ssh "$(git config gpg.format)"
check "there is a signing key" yes "$(git config user.signingKey > /dev/null && echo yes)"
check "commits and tags are signed by default" "true true" "$(git config commit.gpgSign) $(git config tag.gpgSign)"
check "no private key is in the repository" "" "$(git grep -l 'PRIVATE KEY' main)"

echo "# the team"
signers=$(git config --path gpg.ssh.allowedSignersFile)
check "the allowed signers" "ana@example.com luis@example.com marta@example.com" \
    "$(grep -v '^#' "$signers" 2> /dev/null | cut -d' ' -f1 | LC_ALL=C sort | xargs)"
check "the file is committed" yes "$(git ls-files --error-unmatch "$signers" > /dev/null 2>&1 && echo yes)"
verdict() { git log -1 --format='%G? %GS' --grep="^$1\$"; }
check "Luis's signature in March is good" "G luis@example.com" "$(verdict 'Write the program')"
check "Luis's signature in July is not" "U" "$(verdict 'Send a copy of everything to a server' | xargs)"

echo "# audit.sh"
check "the suspicious commits" "Fix a small thing
Add a donation button
Change the price
Send a copy of everything to a server" "$(./audit.sh main 2> /dev/null | cut -d' ' -f1 | xargs -n1 git log -1 --format=%s 2> /dev/null | tac)"
./audit.sh main > /dev/null 2>&1
check "the exit code, with suspicious commits" 1 "$?"
./audit.sh "main~1..main" > /dev/null 2>&1
check "the exit code, without them" 0 "$?"

echo "# the release"
check "v1.0 is a signed tag" "tag yes" \
    "$(git cat-file -t v1.0 2> /dev/null) $(git verify-tag v1.0 2>&1 | grep -q 'Good "git" signature for marta@example.com' && echo yes)"
check "v1.0 is main" "$(git rev-parse main)" "$(git rev-parse --verify --quiet 'v1.0^{commit}')"
check "nothing is pending" "" "$(git status --porcelain)"

if [ "$fails" -eq 0 ]; then echo "All correct."; else echo "$fails problem(s)."; exit 1; fi
