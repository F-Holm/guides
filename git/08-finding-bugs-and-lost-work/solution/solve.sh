#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "${1:-vat}"

# 1. The script is outside of the repository, so that it does not change with the commits.
git bisect start main v1.0
git bisect run "$here/test-net.sh"
git tag culprit refs/bisect/bad
git bisect reset

# 2. The commit is shared history, so undo it with a new one.
git revert --no-edit culprit

# 3. The last commit of the deleted branch is in the reflog of HEAD, as the
#    commit that we left to return to main.
in_reflog() { git reflog --format='%h %gs' | awk -v text="commit: $1" '$0 ~ text {print $1; exit}'; }
git branch discounts "$(in_reflog 'Add a discount for Mondays')"

# 4. The same for the commit that the reset removed from main.
git cherry-pick "$(in_reflog 'List the products without VAT')"

# 5. A file that was only staged is in no commit, and in no reflog. But
#    `git add` stored its contents, and nothing points to that blob.
for blob in $(git fsck --no-reflogs 2> /dev/null | awk '/dangling blob/ {print $3}'); do
    contents=$(git cat-file -p "$blob")
    if [[ $contents == *reduced* ]]; then
        printf '%s\n' "$contents" > rates.txt
    fi
done
git add rates.txt
git commit --quiet -m "Add the rates"

git log --oneline -4
