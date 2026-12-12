#!/usr/bin/env bash
# Solves the repository that starter/setup.sh creates: solution/solve.sh [DIR]
set -euo pipefail
cd "${1:-greeter}"
top=$(pwd)

# 1. Put the work away: -u includes the new file.
git stash push -u -m "search, half done"
git switch --quiet main
echo "Hello, %s!" > greeting.txt
git commit --quiet -am "Fix the greeting"
git switch --quiet search
# --index also restores what was staged and what was not.
git stash pop --index

# 2. Without touching this folder: another one, at v1, in a new branch.
release=$(mktemp -d)/greeter-release
git worktree add -b release-1 "$release" v1
cd "$release"
git cherry-pick main
cd "$top"
git worktree remove "$release"          # the branch and its commit stay

# 3. The old idea conflicts with today's colors. `stash branch` goes back to
#    the commit where it was made, where it always applies. But it needs a clean
#    working tree, so it gets a worktree too: the stash is shared by all of them.
idea=$(mktemp -d)/greeter-idea
git worktree add --detach "$idea" main
cd "$idea"
git stash branch old-idea "stash@{0}"
git commit --quiet -am "Add more colors"
cd "$top"
git worktree remove "$idea"

git log --graph --oneline --all
git status --short
