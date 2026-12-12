#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
cd "${1:-shop}"

# 1. Three commits without value become one. A squash is not a merge for Git, so
#    it does not know that the branch is merged, and -d would refuse to delete it.
git merge --squash feature/coupons
git commit --quiet -m "feat(cart): add coupons"
git branch -D feature/coupons

# 2. One good commit: move it on top of main, and fast-forward.
git rebase --quiet main fix/rounding
git switch --quiet main
git merge --ff-only fix/rounding
git branch -d fix/rounding

# 3. The hotfix: production has 1.2.0, so start from there, and copy only the fix.
git switch --quiet -c release/1.2 v1.2.0
git cherry-pick -x main
git tag -a v1.2.1 -m "v1.2.1"
git switch --quiet main

# 4. The tools, and the new version with its changelog as the message of the tag.
#    Git deletes lines that start with # from messages: hence --cleanup.
cp "$here/next-version.sh" "$here/changelog.sh" .
git add next-version.sh changelog.sh
git commit --quiet -m "build: compute the version and the changelog"
version=$(./next-version.sh)
{ printf '%s\n\n' "$version"; ./changelog.sh v1.2.0..main; } | git tag -a "$version" --cleanup=whitespace -F -

git log --graph --oneline --all
git for-each-ref refs/tags/"$version" --format='%(contents)'
