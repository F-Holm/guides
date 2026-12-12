#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
#
# By hand, you would edit the list of `git rebase -i` in your editor. A script
# cannot, so here GIT_SEQUENCE_EDITOR copies a list that is already written.
set -euo pipefail
cd "${1:-wordcount}"
find_commit() { git log --format=%h --grep="^$1\$" -1 parser; }

# 1. The forgotten line belongs to the printer's commit.
git commit --quiet --all --fixup "$(find_commit 'Add the printer')"

# 2. One rebase does the rest. In an editor, the first commit would be `reword`.
cat > .git/todo <<TODO
pick $(find_commit 'Add the paser')
fixup $(find_commit 'fix')
exec git commit --quiet --amend -m 'Add the parser'
pick $(find_commit 'Add the printer')
fixup $(find_commit 'fixup! Add the printer')
drop $(find_commit 'debug, delete me')
edit $(find_commit 'Tests and docs')
TODO
GIT_SEQUENCE_EDITOR='cp .git/todo' git rebase -i published
rm .git/todo

# ...which stops after applying "Tests and docs". Undo the commit, but not its
# changes, and commit them in two parts.
git reset --quiet HEAD~1
git add tests.txt
git commit --quiet -m "Add the tests"
git add usage.txt
git commit --quiet -m "Document the usage"
git rebase --continue

# 3. Copy one commit from another branch.
git cherry-pick "empty-files~1"

# 4. This commit is published: undo it with a new one.
git switch --quiet main
git revert --no-edit "published~1"

git log --graph --oneline --all
