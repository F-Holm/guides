#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
cd "${1:-atlas}"
cp -R work work-before                              # rule number one: work on a copy
cd work

echo "=== 1. The repair"
# An empty HEAD: Git does not even recognize the repository.
echo "ref: refs/heads/main" > .git/HEAD
git rev-parse --git-dir

# The index is only a cache of what the next commit would be: build it again.
# The lock was left by a Git that no longer runs.
rm .git/index.lock .git/index
git reset --quiet

# The branch is full of zeros, but its reflog is text. The second field of the
# last line is where it was.
tail -1 .git/logs/refs/heads/maps
maps=$(tail -1 .git/logs/refs/heads/maps | cut -d' ' -f2)
rm .git/refs/heads/maps
git update-ref refs/heads/maps "$maps"

# The objects. One is missing: it is the current version of a file, and the file
# is there. The name of an object is the hash of its contents, so adding the
# same contents creates the same object.
git fsck --full 2>&1 || true
git hash-object -w rivers.csv

# The other is damaged, and the backup has it. Delete the bad file first: Git does
# not write an object that it believes it has.
bad=$(git rev-parse "main~7:countries.csv")
rm -f ".git/objects/${bad:0:2}/${bad:2}"
git -C ../backup cat-file blob "$bad" | git hash-object -w --stdin
git fsck --full
git status --short

echo "=== 2. The history"
# Everything that affects both branches, in one pass: the secret, the addresses
# and the message. `git filter-repo` is better and faster for real projects, but
# it is not part of Git.
git config user.email "ana@example.com"
export FILTER_BRANCH_SQUELCH_WARNING=1
# shellcheck disable=SC2016      # git filter-branch evaluates these variables
git filter-branch \
    --index-filter 'git rm --quiet --cached --ignore-unmatch deploy.env' \
    --env-filter 'export GIT_AUTHOR_EMAIL=ana@example.com GIT_COMMITTER_EMAIL=ana@example.com' \
    --msg-filter 'sed "s/^asdf\$/feat: add Chile/"' \
    --prune-empty -- --branches

# Join "wip" with the commit after it. -C keeps the message of the second one. In
# an editor, you would write this in the second line of the list.
GIT_SEQUENCE_EDITOR="sed -i.bak '2s/^pick/fixup -C/'" git rebase --quiet -i main~3

echo "=== 3. The secret"
# The old commits are still reachable: from the copy that filter-branch leaves in
# refs/original, and from the reflogs.
git for-each-ref --format='delete %(refname)' refs/original | git update-ref --stdin
rm -f .git/ORIG_HEAD
git reflog expire --expire=now --all
git gc --quiet --prune=now

echo "=== 4. The release"
git tag -a v1.0.0 -m "v1.0.0"
git remote add origin ../server.git
git push origin main maps v1.0.0
rm -rf ../work-before                               # it also has the token
git log --graph --oneline --all
